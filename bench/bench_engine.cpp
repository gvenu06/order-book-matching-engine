#include <benchmark/benchmark.h>

#include "ob/engine.hpp"
#include "ob/feed_gen.hpp"

namespace {

const ob::proto::Encoder& feed() {
    static ob::proto::Encoder f = [] {
        ob::FeedConfig cfg;
        cfg.messages = 5'000'000;
        return ob::generate_feed(cfg);
    }();
    return f;
}

void BM_Decode(benchmark::State& state) {
    auto bytes = feed().bytes();
    for (auto _ : state) {
        ob::proto::Decoder dec(bytes);
        std::uint64_t sum = 0;
        std::size_t n = dec.for_each([&](const ob::proto::Event& e) { sum += e.id; });
        benchmark::DoNotOptimize(sum);
        state.SetItemsProcessed(state.items_processed() + n);
    }
    state.SetBytesProcessed(state.iterations() * bytes.size());
}

void BM_EngineInline(benchmark::State& state) {
    auto bytes = feed().bytes();
    for (auto _ : state) {
        ob::Engine e;
        auto s = e.run_inline(bytes);
        state.SetItemsProcessed(state.items_processed() + s.events);
    }
}

void BM_EnginePipelined(benchmark::State& state) {
    auto bytes = feed().bytes();
    for (auto _ : state) {
        ob::Engine e;
        auto s = e.run_pipelined(bytes);
        state.SetItemsProcessed(state.items_processed() + s.events);
    }
}

void BM_AddCancel(benchmark::State& state) {
    ob::OrderBook book;
    ob::OrderId id = 1;
    auto noop = [](const ob::Trade&) {};
    for (auto _ : state) {
        book.add(id, ob::Side::Buy, 29'990, 100, noop);
        book.cancel(id);
        ++id;
    }
    state.SetItemsProcessed(state.iterations() * 2);
}

}

BENCHMARK(BM_Decode)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_EngineInline)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_EnginePipelined)->Unit(benchmark::kMillisecond)->UseRealTime();
BENCHMARK(BM_AddCancel);
