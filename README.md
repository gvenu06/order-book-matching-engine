# Order Book & Matching Engine

A price-time priority limit order book and matching engine in C++20, fed by a compact big-endian binary protocol.

## Design

- **Book**: one flat array of price levels per side, indexed by tick. Each level is an intrusive FIFO of orders stored in a pooled vector, so adds, cancels and fills never allocate in steady state. Order IDs map straight to pool slots.
- **Best price tracking**: a 64-bit bitmap per side marks non-empty levels. When the best level empties, the next one is found with `countl_zero` / `countr_zero` instead of walking levels one by one.
- **Protocol**: three message types (`A` add, `X` cancel, `E` execute). The decoder reads fields straight out of the input buffer through view types (`AddView`, `CancelView`, `ExecuteView`) without copying messages.
- **Pipeline**: `run_pipelined` decodes on one thread and matches on another, handing events across a bounded lock-free SPSC ring with cached head/tail indices on separate cache lines.

```
include/ob/
  order_book.hpp   price levels, matching, cancel
  protocol.hpp     binary encoder / zero-copy decoder
  spsc_queue.hpp   bounded single-producer single-consumer ring
  engine.hpp       inline and pipelined drivers
  feed_gen.hpp     synthetic feed generator
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/ob_tests
./build/ob_replay [--pipelined] [--messages N]
./build/ob_latency
./build/ob_bench
```

## Results

Measured on a 2-vCPU Intel Xeon @ 2.30GHz cloud VM, synthetic feed (55% adds, 35% cancels, 10% market executes, prices normally distributed around the mid).

| Benchmark | Result |
|---|---|
| Decode only (Google Benchmark, 5M msgs) | 138.8M msgs/s, 1.87 GiB/s |
| Engine inline (Google Benchmark, 5M msgs) | 26.6M events/s |
| Full replay, 10M msgs, inline | 16.7M events/s |
| Full replay, 10M msgs, pipelined | 12.0M events/s |
| Per-event latency (2M events) | p50 45ns, p99 254ns, p99.9 442ns |

On this 2-core box the pipelined mode is slower than inline: decoding is about 5x cheaper than matching, so the cross-thread handoff costs more than it saves. The split pays off when decoding is the expensive side (wider messages, checksums, network framing).
