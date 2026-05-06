// hola/core/cancel_token.h - cancellation, timeout, and progress reporting
#pragma once

#include "hola/core/semantic_version.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace hola {

class JsonReader;
class JsonWriter;

class CancelToken {
public:
    struct RecoveryToken {
        SemanticVersion version{1, 0, 0};
        std::string checkpoint_key;
        std::string detail;
        std::string cancel_reason;
        float progress = 0.0f;
        u64 sequence = 0;

        Status serialize(JsonWriter& writer) const;
        static Result<RecoveryToken> deserialize(JsonReader& reader);

        bool empty() const {
            return checkpoint_key.empty() &&
                   detail.empty() &&
                   cancel_reason.empty() &&
                   progress <= 0.0f &&
                   sequence == 0;
        }
    };

    CancelToken() = default;
    virtual ~CancelToken() = default;

    void cancel();
    void cancel_with_reason(std::string reason);

    [[nodiscard]] bool is_cancelled() const;
    std::string cancel_reason() const;

    // Progress reporting (0.0 to 1.0)
    void report_progress(float fraction);
    float progress() const;

    // Checkpoint and recovery support for resumable background work.
    void set_recovery_point(std::string checkpoint_key, std::string detail = {});
    void clear_recovery_point();
    std::optional<RecoveryToken> recovery_token() const;
    Status restore_from_recovery_token(const RecoveryToken& token);

    // Callback when cancelled
    using CancelCallback = std::function<void()>;
    void on_cancel(CancelCallback cb);

private:
    std::atomic<bool> cancelled_{false};
    std::atomic<float> progress_{0.0f};
    mutable std::mutex mutex_;
    std::string reason_;
    RecoveryToken recovery_;
    bool has_recovery_point_ = false;
    std::vector<CancelCallback> callbacks_;
};

using CancelTokenPtr = std::shared_ptr<CancelToken>;

// RAII scope that cancels the token on destruction (unless released)
class CancelScope {
public:
    explicit CancelScope(CancelTokenPtr token);
    ~CancelScope();

    CancelScope(const CancelScope&) = delete;
    CancelScope& operator=(const CancelScope&) = delete;

    void release(); // prevent cancel on destruction

private:
    CancelTokenPtr token_;
    bool released_ = false;
};

// Token that auto-cancels after a timeout
class TimeoutToken : public CancelToken {
public:
    explicit TimeoutToken(std::chrono::milliseconds timeout);
    ~TimeoutToken() override;

    TimeoutToken(const TimeoutToken&) = delete;
    TimeoutToken& operator=(const TimeoutToken&) = delete;

private:
    std::atomic<bool> stopped_{false};
    std::thread timer_thread_;
};

} // namespace hola
