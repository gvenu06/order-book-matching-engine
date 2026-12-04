#pragma once
#include <atomic>
#include <cstdint>
#include <span>
#include <thread>

#include "ob/order_book.hpp"
#include "ob/protocol.hpp"
#include "ob/spsc_queue.hpp"

namespace ob {

struct EngineStats {
    std::uint64_t events = 0;
    std::uint64_t trades = 0;
    std::uint64_t traded_qty = 0;
};

class Engine {
public:
    explicit Engine(Price max_price = 1u << 16) : book_(max_price) {}

    void on_event(const proto::Event& e) {
        auto on_trade = [this](const Trade& t) {
            ++stats_.trades;
            stats_.traded_qty += t.qty;
        };
        switch (e.type) {
            case proto::MsgType::Add: book_.add(e.id, e.side, e.price, e.qty, on_trade); break;
            case proto::MsgType::Cancel: book_.cancel(e.id); break;
            case proto::MsgType::Execute: book_.execute(e.id, e.side, e.qty, on_trade); break;
        }
        ++stats_.events;
    }

    EngineStats run_inline(std::span<const std::byte> feed) {
        proto::Decoder dec(feed);
        dec.for_each([this](const proto::Event& e) { on_event(e); });
        return stats_;
    }

    EngineStats run_pipelined(std::span<const std::byte> feed, std::size_t queue_cap = 1u << 16) {
        SpscQueue<proto::Event> q(queue_cap);
        std::atomic<bool> done{false};
        std::thread decoder([&] {
            proto::Decoder dec(feed);
            dec.for_each([&](const proto::Event& e) { q.push(e); });
            done.store(true, std::memory_order_release);
        });
        proto::Event e;
        while (true) {
            if (q.try_pop(e)) {
                on_event(e);
            } else if (done.load(std::memory_order_acquire)) {
                while (q.try_pop(e)) on_event(e);
                break;
            }
        }
        decoder.join();
        return stats_;
    }

    const OrderBook& book() const { return book_; }
    const EngineStats& stats() const { return stats_; }

private:
    OrderBook book_;
    EngineStats stats_;
};

}
