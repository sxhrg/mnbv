#include "hola/rhi/sync.h"

namespace hola::rhi {

// --- Fence ---

Fence::Fence(bool signaled)
    : signaled_(signaled) {}

void Fence::signal() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        signaled_.store(true, std::memory_order_release);
    }
    cv_.notify_all();
}

void Fence::reset() {
    signaled_.store(false, std::memory_order_release);
}

Result<void> Fence::wait(u64 timeout_ms) {
    std::unique_lock<std::mutex> lock(mutex_);
    if (signaled_.load(std::memory_order_acquire)) return {};

    if (timeout_ms == 0) {
        // Wait indefinitely
        cv_.wait(lock, [this]{ return signaled_.load(std::memory_order_acquire); });
        return {};
    }

    bool ok = cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms),
        [this]{ return signaled_.load(std::memory_order_acquire); });
    if (!ok) {
        return Status::deadline_exceeded("Fence wait timed out", "rhi");
    }
    return {};
}

bool Fence::is_signaled() const {
    return signaled_.load(std::memory_order_acquire);
}

Result<void> Fence::wait_all(const std::vector<Fence*>& fences, u64 timeout_ms) {
    auto deadline = std::chrono::steady_clock::now();
    if (timeout_ms > 0) {
        deadline += std::chrono::milliseconds(timeout_ms);
    }

    for (auto* f : fences) {
        if (!f) continue;
        if (f->is_signaled()) continue;

        if (timeout_ms == 0) {
            HOLA_TRY(f->wait(0));
        } else {
            auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                return Status::deadline_exceeded("Fence wait_all timed out", "rhi");
            }
            auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
            HOLA_TRY(f->wait(static_cast<u64>(remaining)));
        }
    }
    return {};
}

Result<i32> Fence::wait_any(const std::vector<Fence*>& fences, u64 timeout_ms) {
    // Quick check for already-signaled fences
    for (i32 i = 0; i < static_cast<i32>(fences.size()); ++i) {
        if (fences[i] && fences[i]->is_signaled()) return i;
    }

    if (fences.empty()) {
        return Status::invalid_argument("Empty fence list for wait_any", "rhi");
    }

    // Spin-poll with backoff
    auto deadline = std::chrono::steady_clock::now();
    if (timeout_ms > 0) {
        deadline += std::chrono::milliseconds(timeout_ms);
    }

    for (;;) {
        for (i32 i = 0; i < static_cast<i32>(fences.size()); ++i) {
            if (fences[i] && fences[i]->is_signaled()) return i;
        }
        if (timeout_ms > 0 && std::chrono::steady_clock::now() >= deadline) {
            return Status::deadline_exceeded("Fence wait_any timed out", "rhi");
        }
        std::this_thread::yield();
    }
}

// --- Semaphore ---

Semaphore::Semaphore() = default;

void Semaphore::signal() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        value_.fetch_add(1, std::memory_order_release);
    }
    cv_.notify_one();
}

Result<void> Semaphore::wait(u64 timeout_ms) {
    std::unique_lock<std::mutex> lock(mutex_);

    auto pred = [this]{ return value_.load(std::memory_order_acquire) > 0; };

    if (timeout_ms == 0) {
        cv_.wait(lock, pred);
    } else {
        bool ok = cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms), pred);
        if (!ok) {
            return Status::deadline_exceeded("Semaphore wait timed out", "rhi");
        }
    }

    value_.fetch_sub(1, std::memory_order_release);
    return {};
}

u64 Semaphore::value() const {
    return value_.load(std::memory_order_acquire);
}

void Semaphore::reset() {
    value_.store(0, std::memory_order_release);
}

} // namespace hola::rhi
