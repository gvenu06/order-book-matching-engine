#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

#include "ob/engine.hpp"
#include "ob/feed_gen.hpp"

int main() {
    ob::FeedConfig cfg;
    cfg.messages = 2'000'000;
    auto feed = ob::generate_feed(cfg);
    std::vector<ob::proto::Event> events;
    events.reserve(cfg.messages);
    ob::proto::Decoder(feed.bytes()).for_each([&](const ob::proto::Event& e) { events.push_back(e); });

    ob::Engine engine;
    std::vector<std::uint32_t> ns(events.size());
    for (std::size_t i = 0; i < events.size(); ++i) {
        auto t0 = std::chrono::steady_clock::now();
        engine.on_event(events[i]);
        auto t1 = std::chrono::steady_clock::now();
        ns[i] = static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    }
    std::sort(ns.begin(), ns.end());
    auto pct = [&](double p) { return ns[static_cast<std::size_t>(p * (ns.size() - 1))]; };
    std::printf("events=%zu p50=%uns p90=%uns p99=%uns p99.9=%uns max=%uns\n", ns.size(), pct(0.5), pct(0.9),
                pct(0.99), pct(0.999), ns.back());
}
