// tests/test_queues.cpp - tests for RingBuffer and SpscQueue
#include "test_framework.h"
#include "hola/core/ring_buffer.h"
#include "hola/core/spsc_queue.h"
#include <thread>
#include <vector>
#include <string>

// ============================================================
// RingBuffer tests
// ============================================================

TEST(ringbuf_push_pop_single) {
    hola::RingBuffer<int> rb(4);
    ASSERT_TRUE(rb.push(42));
    int val = 0;
    ASSERT_TRUE(rb.pop(val));
    ASSERT_EQ(val, 42);
    return true;
}

TEST(ringbuf_fill_to_capacity) {
    hola::RingBuffer<int> rb(4);
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(rb.push(i * 10));
    }
    ASSERT_TRUE(rb.full());
    ASSERT_EQ(rb.size(), 4);
    for (int i = 0; i < 4; ++i) {
        int val = -1;
        ASSERT_TRUE(rb.pop(val));
        ASSERT_EQ(val, i * 10);
    }
    ASSERT_TRUE(rb.empty());
    return true;
}

TEST(ringbuf_push_when_full) {
    hola::RingBuffer<int> rb(2);
    ASSERT_TRUE(rb.push(1));
    ASSERT_TRUE(rb.push(2));
    ASSERT_TRUE(!rb.push(3));
    return true;
}

TEST(ringbuf_pop_when_empty) {
    hola::RingBuffer<int> rb(4);
    int val = 0;
    ASSERT_TRUE(!rb.pop(val));
    auto opt = rb.pop();
    ASSERT_TRUE(!opt.has_value());
    return true;
}

TEST(ringbuf_wrap_around) {
    hola::RingBuffer<int> rb(4);
    // Fill and drain
    for (int i = 0; i < 4; ++i) ASSERT_TRUE(rb.push(i));
    for (int i = 0; i < 4; ++i) {
        int val = -1;
        ASSERT_TRUE(rb.pop(val));
        ASSERT_EQ(val, i);
    }
    ASSERT_TRUE(rb.empty());
    // Push again - this wraps around the internal indices
    for (int i = 10; i < 14; ++i) ASSERT_TRUE(rb.push(i));
    ASSERT_TRUE(rb.full());
    for (int i = 10; i < 14; ++i) {
        int val = -1;
        ASSERT_TRUE(rb.pop(val));
        ASSERT_EQ(val, i);
    }
    return true;
}

TEST(ringbuf_clear) {
    hola::RingBuffer<int> rb(4);
    rb.push(1);
    rb.push(2);
    rb.push(3);
    ASSERT_EQ(rb.size(), 3);
    rb.clear();
    ASSERT_TRUE(rb.empty());
    ASSERT_EQ(rb.size(), 0);
    // Can push after clear
    ASSERT_TRUE(rb.push(99));
    int val = -1;
    ASSERT_TRUE(rb.pop(val));
    ASSERT_EQ(val, 99);
    return true;
}

TEST(ringbuf_peek) {
    hola::RingBuffer<int> rb(4);
    int val = -1;
    ASSERT_TRUE(!rb.peek(val));
    rb.push(42);
    ASSERT_TRUE(rb.peek(val));
    ASSERT_EQ(val, 42);
    // Peek does not remove
    ASSERT_EQ(rb.size(), 1);
    return true;
}

TEST(ringbuf_optional_pop) {
    hola::RingBuffer<std::string> rb(4);
    rb.push(std::string("hello"));
    auto opt = rb.pop();
    ASSERT_TRUE(opt.has_value());
    ASSERT_EQ(opt.value(), std::string("hello"));
    auto opt2 = rb.pop();
    ASSERT_TRUE(!opt2.has_value());
    return true;
}

// ============================================================
// SpscQueue tests - single-threaded
// ============================================================

TEST(spsc_push_pop_single) {
    hola::SpscQueue<int> q(4);
    ASSERT_TRUE(q.try_push(42));
    int val = 0;
    ASSERT_TRUE(q.try_pop(val));
    ASSERT_EQ(val, 42);
    return true;
}

TEST(spsc_fill_to_capacity) {
    hola::SpscQueue<int> q(4);
    // Capacity rounds up to 4 (already power of 2)
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(q.try_push(i));
    }
    ASSERT_TRUE(!q.try_push(99)); // full
    ASSERT_EQ(q.size_approx(), 4);
    for (int i = 0; i < 4; ++i) {
        int val = -1;
        ASSERT_TRUE(q.try_pop(val));
        ASSERT_EQ(val, i);
    }
    ASSERT_TRUE(q.empty());
    return true;
}

TEST(spsc_power_of_2_rounding) {
    // Request capacity 5, should round up to 8
    hola::SpscQueue<int> q(5);
    int count = 0;
    while (q.try_push(count)) ++count;
    ASSERT_EQ(count, 8);
    return true;
}

TEST(spsc_empty_and_size) {
    hola::SpscQueue<int> q(8);
    ASSERT_TRUE(q.empty());
    ASSERT_EQ(q.size_approx(), 0);
    q.try_push(1);
    q.try_push(2);
    ASSERT_TRUE(!q.empty());
    ASSERT_EQ(q.size_approx(), 2);
    int val;
    q.try_pop(val);
    ASSERT_EQ(q.size_approx(), 1);
    return true;
}

TEST(spsc_optional_pop) {
    hola::SpscQueue<int> q(4);
    q.try_push(77);
    auto opt = q.try_pop();
    ASSERT_TRUE(opt.has_value());
    ASSERT_EQ(opt.value(), 77);
    auto opt2 = q.try_pop();
    ASSERT_TRUE(!opt2.has_value());
    return true;
}

// ============================================================
// SpscQueue multi-threaded stress test
// ============================================================

TEST(spsc_multithreaded_stress) {
    constexpr int kCount = 10000;
    hola::SpscQueue<int> q(256);
    std::vector<int> received;
    received.reserve(kCount);

    std::thread producer([&]() {
        for (int i = 0; i < kCount; ++i) {
            while (!q.try_push(i)) {
                // spin until space available
            }
        }
    });

    std::thread consumer([&]() {
        int consumed = 0;
        while (consumed < kCount) {
            int val;
            if (q.try_pop(val)) {
                received.push_back(val);
                ++consumed;
            }
        }
    });

    producer.join();
    consumer.join();

    // Verify all values received in order, no data loss
    ASSERT_EQ(static_cast<int>(received.size()), kCount);
    for (int i = 0; i < kCount; ++i) {
        ASSERT_EQ(received[i], i);
    }
    return true;
}
