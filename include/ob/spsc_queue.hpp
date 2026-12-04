#pragma once
#include <atomic>
#include <cstddef>
#include <memory>
#include <new>
#include <optional>

namespace ob {

template <typename T>
class SpscQueue {
public:
    explicit SpscQueue(std::size_t capacity_pow2)
        : mask_(capacity_pow2 - 1), buf_(std::make_unique<T[]>(capacity_pow2)) {}

    bool try_push(const T& v) {
        std::size_t h = head_.load(std::memory_order_relaxed);
        if (h - tail_cache_ > mask_) {
            tail_cache_ = tail_.load(std::memory_order_acquire);
            if (h - tail_cache_ > mask_) return false;
        }
        buf_[h & mask_] = v;
        head_.store(h + 1, std::memory_order_release);
        return true;
    }

    void push(const T& v) {
        while (!try_push(v)) {
        }
    }

    bool try_pop(T& out) {
        std::size_t t = tail_.load(std::memory_order_relaxed);
        if (t == head_cache_) {
            head_cache_ = head_.load(std::memory_order_acquire);
            if (t == head_cache_) return false;
        }
        out = buf_[t & mask_];
        tail_.store(t + 1, std::memory_order_release);
        return true;
    }

private:
    static constexpr std::size_t kLine = 64;
    const std::size_t mask_;
    std::unique_ptr<T[]> buf_;
    alignas(kLine) std::atomic<std::size_t> head_{0};
    alignas(kLine) std::size_t tail_cache_ = 0;
    alignas(kLine) std::atomic<std::size_t> tail_{0};
    alignas(kLine) std::size_t head_cache_ = 0;
};

}
