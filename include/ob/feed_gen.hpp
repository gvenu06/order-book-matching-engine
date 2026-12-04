#pragma once
#include <cstdint>
#include <random>
#include <vector>

#include "ob/protocol.hpp"

namespace ob {

struct FeedConfig {
    std::size_t messages = 10'000'000;
    Price mid = 30'000;
    Price spread_ticks = 50;
    double cancel_ratio = 0.35;
    double execute_ratio = 0.10;
    std::uint64_t seed = 42;
};

inline proto::Encoder generate_feed(const FeedConfig& cfg) {
    proto::Encoder enc;
    std::mt19937_64 rng(cfg.seed);
    std::uniform_real_distribution<double> u(0.0, 1.0);
    std::uniform_int_distribution<Qty> qty(1, 500);
    std::normal_distribution<double> offset(0.0, cfg.spread_ticks);
    std::vector<OrderId> live;
    live.reserve(cfg.messages);
    OrderId next = 1;
    for (std::size_t i = 0; i < cfg.messages; ++i) {
        double r = u(rng);
        if (r < cfg.cancel_ratio && !live.empty()) {
            std::size_t k = rng() % live.size();
            enc.cancel(live[k]);
            live[k] = live.back();
            live.pop_back();
        } else if (r < cfg.cancel_ratio + cfg.execute_ratio) {
            enc.execute(next++, rng() & 1 ? Side::Buy : Side::Sell, qty(rng));
        } else {
            Side s = rng() & 1 ? Side::Buy : Side::Sell;
            double off = std::abs(offset(rng)) + 1;
            Price p = s == Side::Buy ? cfg.mid - static_cast<Price>(off) + 3 : cfg.mid + static_cast<Price>(off) - 3;
            enc.add(next, s, p, qty(rng));
            live.push_back(next++);
        }
    }
    return enc;
}

}
