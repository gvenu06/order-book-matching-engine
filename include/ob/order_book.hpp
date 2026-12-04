#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <vector>

#include "ob/types.hpp"

namespace ob {

class OrderBook {
public:
    static constexpr std::uint32_t kNil = std::numeric_limits<std::uint32_t>::max();

    explicit OrderBook(Price max_price = 1u << 16, std::size_t reserve_orders = 1u << 20)
        : max_price_(max_price),
          levels_{std::vector<Level>(max_price), std::vector<Level>(max_price)},
          bitmap_{std::vector<std::uint64_t>((max_price + 63) / 64), std::vector<std::uint64_t>((max_price + 63) / 64)} {
        pool_.reserve(reserve_orders);
        index_.reserve(reserve_orders);
    }

    template <typename OnTrade>
    Qty add(OrderId id, Side side, Price price, Qty qty, OnTrade&& on_trade) {
        if (price >= max_price_ || qty == 0) return 0;
        Qty filled = match(id, side, price, qty, on_trade);
        Qty rest = qty - filled;
        if (rest > 0) insert(id, side, price, rest);
        return filled;
    }

    bool cancel(OrderId id) {
        if (id >= index_.size()) return false;
        std::uint32_t i = index_[id];
        if (i == kNil) return false;
        unlink(i);
        index_[id] = kNil;
        free_.push_back(i);
        return true;
    }

    template <typename OnTrade>
    Qty execute(OrderId taker, Side side, Qty qty, OnTrade&& on_trade) {
        Price limit = side == Side::Buy ? max_price_ - 1 : 0;
        return match(taker, side, limit, qty, on_trade);
    }

    Price best_bid() const { return best_[0]; }
    Price best_ask() const { return best_[1]; }
    bool has_bid() const { return best_[0] != kNoPrice; }
    bool has_ask() const { return best_[1] != kNoPrice; }
    Qty depth(Side side, Price price) const { return levels_[idx(side)][price].total; }
    std::size_t live_orders() const { return pool_.size() - free_.size(); }

private:
    static constexpr Price kNoPrice = std::numeric_limits<Price>::max();

    struct Order {
        OrderId id;
        Price price;
        Qty qty;
        std::uint32_t prev;
        std::uint32_t next;
        Side side;
    };

    struct Level {
        std::uint32_t head = kNil;
        std::uint32_t tail = kNil;
        Qty total = 0;
    };

    static constexpr int idx(Side s) { return static_cast<int>(s); }

    template <typename OnTrade>
    Qty match(OrderId taker, Side side, Price limit, Qty qty, OnTrade& on_trade) {
        int opp = side == Side::Buy ? 1 : 0;
        Qty filled = 0;
        while (qty > 0 && best_[opp] != kNoPrice) {
            Price p = best_[opp];
            if (side == Side::Buy ? p > limit : p < limit) break;
            Level& lv = levels_[opp][p];
            while (qty > 0 && lv.head != kNil) {
                Order& o = pool_[lv.head];
                Qty q = o.qty < qty ? o.qty : qty;
                on_trade(Trade{o.id, taker, p, q});
                o.qty -= q;
                lv.total -= q;
                qty -= q;
                filled += q;
                if (o.qty == 0) {
                    std::uint32_t dead = lv.head;
                    index_[o.id] = kNil;
                    lv.head = o.next;
                    if (lv.head == kNil) lv.tail = kNil;
                    else pool_[lv.head].prev = kNil;
                    free_.push_back(dead);
                }
            }
            if (lv.head == kNil) clear_level(opp, p);
        }
        return filled;
    }

    void insert(OrderId id, Side side, Price price, Qty qty) {
        std::uint32_t i;
        if (!free_.empty()) {
            i = free_.back();
            free_.pop_back();
        } else {
            i = static_cast<std::uint32_t>(pool_.size());
            pool_.emplace_back();
        }
        int s = idx(side);
        Level& lv = levels_[s][price];
        pool_[i] = Order{id, price, qty, lv.tail, kNil, side};
        if (lv.tail != kNil) pool_[lv.tail].next = i;
        else lv.head = i;
        lv.tail = i;
        lv.total += qty;
        if (id >= index_.size()) index_.resize(id + 1 > index_.size() * 2 ? id + 1 : index_.size() * 2, kNil);
        index_[id] = i;
        bitmap_[s][price >> 6] |= 1ull << (price & 63);
        if (best_[s] == kNoPrice || (s == 0 ? price > best_[s] : price < best_[s])) best_[s] = price;
    }

    void unlink(std::uint32_t i) {
        Order& o = pool_[i];
        int s = idx(o.side);
        Level& lv = levels_[s][o.price];
        if (o.prev != kNil) pool_[o.prev].next = o.next;
        else lv.head = o.next;
        if (o.next != kNil) pool_[o.next].prev = o.prev;
        else lv.tail = o.prev;
        lv.total -= o.qty;
        if (lv.head == kNil) clear_level(s, o.price);
    }

    void clear_level(int s, Price p) {
        bitmap_[s][p >> 6] &= ~(1ull << (p & 63));
        if (best_[s] == p) best_[s] = s == 0 ? scan_down(s, p) : scan_up(s, p);
    }

    Price scan_down(int s, Price p) const {
        const auto& bm = bitmap_[s];
        std::int64_t w = p >> 6;
        std::uint64_t bits = bm[w] & ((p & 63) ? ((1ull << (p & 63)) - 1) : 0);
        while (true) {
            if (bits) return static_cast<Price>((w << 6) + 63 - std::countl_zero(bits));
            if (--w < 0) return kNoPrice;
            bits = bm[w];
        }
    }

    Price scan_up(int s, Price p) const {
        const auto& bm = bitmap_[s];
        std::size_t w = p >> 6;
        std::uint64_t bits = (p & 63) == 63 ? 0 : bm[w] & ~((2ull << (p & 63)) - 1);
        while (true) {
            if (bits) return static_cast<Price>((w << 6) + std::countr_zero(bits));
            if (++w >= bm.size()) return kNoPrice;
            bits = bm[w];
        }
    }

    Price max_price_;
    std::array<std::vector<Level>, 2> levels_;
    std::array<std::vector<std::uint64_t>, 2> bitmap_;
    std::array<Price, 2> best_{kNoPrice, kNoPrice};
    std::vector<Order> pool_;
    std::vector<std::uint32_t> free_;
    std::vector<std::uint32_t> index_;
};

}
