#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ob/engine.hpp"
#include "ob/feed_gen.hpp"

int main(int argc, char** argv) {
    ob::FeedConfig cfg;
    bool pipelined = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--messages") && i + 1 < argc) cfg.messages = std::strtoull(argv[++i], nullptr, 10);
        else if (!std::strcmp(argv[i], "--pipelined")) pipelined = true;
    }
    auto feed = ob::generate_feed(cfg);
    ob::Engine engine;
    auto t0 = std::chrono::steady_clock::now();
    auto s = pipelined ? engine.run_pipelined(feed.bytes()) : engine.run_inline(feed.bytes());
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("mode=%s events=%llu trades=%llu bytes=%zu time=%.3fs rate=%.2fM events/s\n",
                pipelined ? "pipelined" : "inline", (unsigned long long)s.events, (unsigned long long)s.trades,
                feed.bytes().size(), secs, s.events / secs / 1e6);
    std::printf("best_bid=%u best_ask=%u live_orders=%zu\n", engine.book().best_bid(), engine.book().best_ask(),
                engine.book().live_orders());
}
