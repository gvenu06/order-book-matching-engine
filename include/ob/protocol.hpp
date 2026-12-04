#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

#include "ob/types.hpp"

namespace ob::proto {

enum class MsgType : char { Add = 'A', Cancel = 'X', Execute = 'E' };

inline constexpr std::size_t kAddLen = 1 + 8 + 1 + 4 + 4;
inline constexpr std::size_t kCancelLen = 1 + 8;
inline constexpr std::size_t kExecuteLen = 1 + 8 + 1 + 4;

inline std::uint64_t load_be64(const std::byte* p) {
    std::uint64_t v;
    std::memcpy(&v, p, 8);
    return __builtin_bswap64(v);
}

inline std::uint32_t load_be32(const std::byte* p) {
    std::uint32_t v;
    std::memcpy(&v, p, 4);
    return __builtin_bswap32(v);
}

inline void store_be64(std::byte* p, std::uint64_t v) {
    v = __builtin_bswap64(v);
    std::memcpy(p, &v, 8);
}

inline void store_be32(std::byte* p, std::uint32_t v) {
    v = __builtin_bswap32(v);
    std::memcpy(p, &v, 4);
}

struct Event {
    MsgType type;
    Side side;
    OrderId id;
    Price price;
    Qty qty;
};

class AddView {
public:
    explicit AddView(const std::byte* p) : p_(p) {}
    OrderId id() const { return load_be64(p_ + 1); }
    Side side() const { return static_cast<Side>(p_[9]); }
    Price price() const { return load_be32(p_ + 10); }
    Qty qty() const { return load_be32(p_ + 14); }

private:
    const std::byte* p_;
};

class CancelView {
public:
    explicit CancelView(const std::byte* p) : p_(p) {}
    OrderId id() const { return load_be64(p_ + 1); }

private:
    const std::byte* p_;
};

class ExecuteView {
public:
    explicit ExecuteView(const std::byte* p) : p_(p) {}
    OrderId id() const { return load_be64(p_ + 1); }
    Side side() const { return static_cast<Side>(p_[9]); }
    Qty qty() const { return load_be32(p_ + 10); }

private:
    const std::byte* p_;
};

inline std::size_t message_length(MsgType t) {
    switch (t) {
        case MsgType::Add: return kAddLen;
        case MsgType::Cancel: return kCancelLen;
        case MsgType::Execute: return kExecuteLen;
    }
    return 0;
}

class Decoder {
public:
    explicit Decoder(std::span<const std::byte> buf) : buf_(buf) {}

    template <typename Fn>
    std::size_t for_each(Fn&& fn) {
        std::size_t n = 0;
        while (pos_ < buf_.size()) {
            const std::byte* p = buf_.data() + pos_;
            auto t = static_cast<MsgType>(p[0]);
            std::size_t len = message_length(t);
            if (len == 0 || pos_ + len > buf_.size()) break;
            switch (t) {
                case MsgType::Add: {
                    AddView v(p);
                    fn(Event{t, v.side(), v.id(), v.price(), v.qty()});
                    break;
                }
                case MsgType::Cancel: {
                    CancelView v(p);
                    fn(Event{t, Side::Buy, v.id(), 0, 0});
                    break;
                }
                case MsgType::Execute: {
                    ExecuteView v(p);
                    fn(Event{t, v.side(), v.id(), 0, v.qty()});
                    break;
                }
            }
            pos_ += len;
            ++n;
        }
        return n;
    }

    std::size_t consumed() const { return pos_; }

private:
    std::span<const std::byte> buf_;
    std::size_t pos_ = 0;
};

class Encoder {
public:
    void add(OrderId id, Side side, Price price, Qty qty) {
        std::byte* p = grow(kAddLen);
        p[0] = std::byte{'A'};
        store_be64(p + 1, id);
        p[9] = static_cast<std::byte>(side);
        store_be32(p + 10, price);
        store_be32(p + 14, qty);
    }

    void cancel(OrderId id) {
        std::byte* p = grow(kCancelLen);
        p[0] = std::byte{'X'};
        store_be64(p + 1, id);
    }

    void execute(OrderId id, Side side, Qty qty) {
        std::byte* p = grow(kExecuteLen);
        p[0] = std::byte{'E'};
        store_be64(p + 1, id);
        p[9] = static_cast<std::byte>(side);
        store_be32(p + 10, qty);
    }

    std::span<const std::byte> bytes() const { return {buf_.data(), buf_.size()}; }
    void clear() { buf_.clear(); }

private:
    std::byte* grow(std::size_t n) {
        std::size_t old = buf_.size();
        buf_.resize(old + n);
        return buf_.data() + old;
    }

    std::vector<std::byte> buf_;
};

}
