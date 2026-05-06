// hola/core/ring_buffer.h - fixed-capacity ring buffer
#pragma once

#include "hola/core/types.h"
#include <vector>
#include <cassert>
#include <optional>

namespace hola {

// Fixed-capacity ring buffer suitable for audio sample queues, frame queues, etc.
// NOT thread-safe - use SpscQueue for concurrent access.
template <typename T>
class RingBuffer {
public:
    explicit RingBuffer(i32 capacity)
        : buffer_(static_cast<size_t>(capacity)), capacity_(capacity) {
        assert(capacity > 0);
    }

    bool push(const T& item) {
        if (full()) return false;
        buffer_[static_cast<size_t>(write_pos_ % capacity_)] = item;
        ++write_pos_;
        return true;
    }

    bool push(T&& item) {
        if (full()) return false;
        buffer_[static_cast<size_t>(write_pos_ % capacity_)] = std::move(item);
        ++write_pos_;
        return true;
    }

    bool pop(T& out) {
        if (empty()) return false;
        out = std::move(buffer_[static_cast<size_t>(read_pos_ % capacity_)]);
        ++read_pos_;
        return true;
    }

    std::optional<T> pop() {
        if (empty()) return std::nullopt;
        T val = std::move(buffer_[static_cast<size_t>(read_pos_ % capacity_)]);
        ++read_pos_;
        return val;
    }

    bool peek(T& out) const {
        if (empty()) return false;
        out = buffer_[static_cast<size_t>(read_pos_ % capacity_)];
        return true;
    }

    i32 size() const { return static_cast<i32>(write_pos_ - read_pos_); }
    i32 capacity() const { return capacity_; }
    bool empty() const { return write_pos_ == read_pos_; }
    bool full() const { return size() == capacity_; }

    void clear() {
        read_pos_ = 0;
        write_pos_ = 0;
    }

private:
    std::vector<T> buffer_;
    i32 capacity_;
    i64 read_pos_ = 0;
    i64 write_pos_ = 0;
};

} // namespace hola
