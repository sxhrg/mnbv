/**
 * event_bus.cpp - EventBus implementation
 *
 * Thread-safe publish-subscribe event dispatch with synchronous
 * and asynchronous delivery modes.
 */

#include "hala/shell/event.h"

#include <algorithm>

namespace hala::shell {

// ── Construction / Destruction ────────────────────────────────────

EventBus::EventBus() {
    running_.store(true, std::memory_order_release);
    async_thread_ = std::thread(&EventBus::async_dispatch_loop, this);
}

EventBus::~EventBus() {
    shutdown();
}

// ── subscribe (callback) ─────────────────────────────────────────

SubscriptionId EventBus::subscribe(EventType type, Callback callback) {
    SubscriptionId id = next_id_.fetch_add(1, std::memory_order_relaxed);

    std::lock_guard<std::mutex> lock(mutex_);
    subscribers_[type].push_back(Subscription{id, type, std::move(callback)});
    return id;
}

// ── subscribe (listener) ─────────────────────────────────────────

SubscriptionId EventBus::subscribe(EventType type, EventListener* listener) {
    if (!listener) return 0;

    return subscribe(type, [listener](const Event& event) {
        listener->on_event(event);
    });
}

// ── unsubscribe ──────────────────────────────────────────────────

void EventBus::unsubscribe(SubscriptionId id) {
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto& [type, subs] : subscribers_) {
        auto it = std::remove_if(subs.begin(), subs.end(),
            [id](const Subscription& s) { return s.id == id; });

        if (it != subs.end()) {
            subs.erase(it, subs.end());
            // Clean up empty buckets to keep the map tidy.
            if (subs.empty()) {
                subscribers_.erase(type);
            }
            return;
        }
    }
}

// ── publish (synchronous) ────────────────────────────────────────

void EventBus::publish(const Event& event) {
    dispatch(event);
}

// ── publish_async ────────────────────────────────────────────────

void EventBus::publish_async(std::unique_ptr<Event> event) {
    if (!event) return;

    {
        std::lock_guard<std::mutex> lock(async_mutex_);
        async_queue_.push(std::move(event));
    }
    async_cv_.notify_one();
}

// ── shutdown ─────────────────────────────────────────────────────

void EventBus::shutdown() {
    bool expected = true;
    if (!running_.compare_exchange_strong(expected, false, std::memory_order_acq_rel)) {
        return; // Already shut down.
    }

    async_cv_.notify_all();

    if (async_thread_.joinable()) {
        async_thread_.join();
    }

    // Drain any remaining events in the queue.
    std::queue<std::unique_ptr<Event>> remaining;
    {
        std::lock_guard<std::mutex> lock(async_mutex_);
        std::swap(remaining, async_queue_);
    }

    while (!remaining.empty()) {
        dispatch(*remaining.front());
        remaining.pop();
    }
}

// ── subscription_count ───────────────────────────────────────────

size_t EventBus::subscription_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    size_t count = 0;
    for (const auto& [type, subs] : subscribers_) {
        count += subs.size();
    }
    return count;
}

// ── dispatch (internal) ──────────────────────────────────────────

void EventBus::dispatch(const Event& event) {
    // Take a snapshot of the relevant subscriber list under the lock,
    // then invoke callbacks outside the lock to avoid deadlocks if a
    // callback modifies subscriptions.
    std::vector<Callback> callbacks;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = subscribers_.find(event.type());
        if (it != subscribers_.end()) {
            callbacks.reserve(it->second.size());
            for (const auto& sub : it->second) {
                callbacks.push_back(sub.callback);
            }
        }
    }

    for (const auto& cb : callbacks) {
        if (event.handled()) break;
        cb(event);
    }
}

// ── async_dispatch_loop (background thread) ──────────────────────

void EventBus::async_dispatch_loop() {
    while (true) {
        std::unique_ptr<Event> event;

        {
            std::unique_lock<std::mutex> lock(async_mutex_);
            async_cv_.wait(lock, [this] {
                return !async_queue_.empty() || !running_.load(std::memory_order_acquire);
            });

            if (!running_.load(std::memory_order_acquire) && async_queue_.empty()) {
                return;
            }

            if (!async_queue_.empty()) {
                event = std::move(async_queue_.front());
                async_queue_.pop();
            }
        }

        if (event) {
            dispatch(*event);
        }
    }
}

} // namespace hala::shell
