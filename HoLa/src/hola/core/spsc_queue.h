// hola/core/spsc_queue.h - lock-free single-producer single-consumer queue
#pragma once

#include "hola/core/types.h"
#include <atomic>
#include <vector>
#include <cassert>
#include <new>
#include <optional>

namespace hola {

// Lock-free SPSC queue. One thread pushes, one thread pops.
// Capacity is rounded up to next power of 2 for fast modulo.
template <typename T>
class SpscQueue {
public:
    explicit SpscQueue(i32 min_capacity) {
        assert(min_capacity > 0);
        // Round up to power of 2
        i32 cap = 1;
        while (cap < min_capacity) cap *= 2;
        capacity_ = cap;
        mask_ = cap - 1;
        buffer_.resize(static_cast<size_t>(cap));
    }

    // Producer thread only
    bool try_push(const T& item) {
        i64 head = head_.load(std::memory_order_relaxed);
        i64 tail = tail_.load(std::memory_order_acquire);
        if (static_cast<i32>(head - tail) >= capacity_) return false;
        buffer_[static_cast<size_t>(head & mask_)] = item;
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    bool try_push(T&& item) {
        i64 head = head_.load(std::memory_order_relaxed);
        i64 tail = tail_.load(std::memory_order_acquire);
        if (static_cast<i32>(head - tail) >= capacity_) return false;
        buffer_[static_cast<size_t>(head & mask_)] = std::move(item);
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    // Consumer thread only
    bool try_pop(T& out) {
        i64 tail = tail_.load(std::memory_order_relaxed);
        i64 head = head_.load(std::memory_order_acquire);
        if (tail >= head) return false;
        out = std::move(buffer_[static_cast<size_t>(tail & mask_)]);
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    std::optional<T> try_pop() {
        T val;
        if (try_pop(val)) return val;
        return std::nullopt;
    }

    bool empty() const {
        return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
    }

    i32 size_approx() const {
        i64 h = head_.load(std::memory_order_acquire);
        i64 t = tail_.load(std::memory_order_acquire);
        return static_cast<i32>(h - t);
    }

private:
    // Cache-line padding to prevent false sharing
    alignas(64) std::atomic<i64> head_{0};
    alignas(64) std::atomic<i64> tail_{0};
    std::vector<T> buffer_;
    i32 capacity_;
    i32 mask_;
};

} // namespace hola
