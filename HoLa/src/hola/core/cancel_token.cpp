// hola/core/cancel_token.cpp - cancellation, timeout, and progress reporting
#include "hola/core/cancel_token.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

namespace hola {

namespace {

constexpr std::string_view kDomain = "core.cancel_token";

float clamp_progress(float fraction) {
    return std::clamp(fraction, 0.0f, 1.0f);
}

Result<u64> parse_u64_string(std::string_view text, std::string_view field_name) {
    if (text.empty()) {
        return Status::parse_error("recovery token field '" + std::string(field_name) +
                                       "' must not be empty",
                                   std::string(kDomain));
    }

    u64 value = 0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end) {
        return Status::parse_error("recovery token field '" + std::string(field_name) +
                                       "' must be an unsigned integer string",
                                   std::string(kDomain));
    }
    return value;
}

Status validate_recovery_token(const CancelToken::RecoveryToken& token) {
    if (token.empty()) {
        return Status::invalid_argument("recovery token is empty", std::string(kDomain));
    }
    if (token.version.major == 0 && token.version.minor == 0 && token.version.patch == 0) {
        return Status::invalid_argument("recovery token version must be non-zero",
                                        std::string(kDomain));
    }
    if (token.checkpoint_key.empty()) {
        return Status::invalid_argument("recovery token checkpoint_key must be non-empty",
                                        std::string(kDomain));
    }
    if (!std::isfinite(token.progress) || token.progress < 0.0f || token.progress > 1.0f) {
        return Status::invalid_argument(
            "recovery token progress must be finite and within [0,1]",
            std::string(kDomain));
    }
    if (token.sequence == 0) {
        return Status::invalid_argument("recovery token sequence must be greater than zero",
                                        std::string(kDomain));
    }
    return {};
}

Status skip_unknown_value(JsonReader& reader,
                          JsonReader::Token token,
                          std::string_view field_name) {
    switch (token) {
        case JsonReader::Token::ObjectBegin:
        case JsonReader::Token::ArrayBegin: {
            const auto skipped = reader.skip_value();
            if (!skipped.ok()) {
                return skipped.error().with_context(
                    "failed to skip cancel token field '" + std::string(field_name) + "'");
            }
            return {};
        }
        case JsonReader::Token::String:
        case JsonReader::Token::Number:
        case JsonReader::Token::Bool:
        case JsonReader::Token::Null:
            return {};
        default:
            return Status::parse_error(
                "unexpected token while skipping cancel token field '" + std::string(field_name) + "'",
                std::string(kDomain));
    }
}

} // namespace

Status CancelToken::RecoveryToken::serialize(JsonWriter& writer) const {
    HOLA_TRY(validate_recovery_token(*this));

    writer.begin_object();
    writer.write("version", version.to_string());
    writer.write("checkpoint_key", checkpoint_key);
    writer.write("detail", detail);
    writer.write("cancel_reason", cancel_reason);
    writer.write("progress", static_cast<f64>(progress));
    writer.write("sequence", std::to_string(sequence));
    writer.end_object();
    return {};
}

Result<CancelToken::RecoveryToken> CancelToken::RecoveryToken::deserialize(JsonReader& reader) {
    using Token = JsonReader::Token;

    if (reader.next() != Token::ObjectBegin) {
        if (reader.has_error()) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        return Status::parse_error("recovery token must begin with an object",
                                   std::string(kDomain));
    }

    RecoveryToken token;
    bool saw_version = false;
    bool saw_checkpoint_key = false;
    bool saw_detail = false;
    bool saw_cancel_reason = false;
    bool saw_progress = false;
    bool saw_sequence = false;

    while (true) {
        const auto key_token = reader.next();
        if (key_token == Token::ObjectEnd) {
            break;
        }
        if (key_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }
        if (key_token != Token::Key) {
            return Status::parse_error("recovery token expected key", std::string(kDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kDomain));
        }

        if (key == "version") {
            if (value_token != Token::String) {
                return Status::parse_error("recovery token version must be a string",
                                           std::string(kDomain));
            }
            auto parsed = SemanticVersion::parse(reader.string_value(), kDomain);
            if (!parsed.ok()) {
                return parsed.error();
            }
            token.version = parsed.value();
            saw_version = true;
        } else if (key == "checkpoint_key") {
            if (value_token != Token::String) {
                return Status::parse_error("recovery token checkpoint_key must be a string",
                                           std::string(kDomain));
            }
            token.checkpoint_key = std::string(reader.string_value());
            saw_checkpoint_key = true;
        } else if (key == "detail") {
            if (value_token == Token::Null) {
                token.detail.clear();
            } else if (value_token == Token::String) {
                token.detail = std::string(reader.string_value());
            } else {
                return Status::parse_error("recovery token detail must be a string or null",
                                           std::string(kDomain));
            }
            saw_detail = true;
        } else if (key == "cancel_reason") {
            if (value_token == Token::Null) {
                token.cancel_reason.clear();
            } else if (value_token == Token::String) {
                token.cancel_reason = std::string(reader.string_value());
            } else {
                return Status::parse_error(
                    "recovery token cancel_reason must be a string or null",
                    std::string(kDomain));
            }
            saw_cancel_reason = true;
        } else if (key == "progress") {
            if (value_token != Token::Number) {
                return Status::parse_error("recovery token progress must be a number",
                                           std::string(kDomain));
            }
            token.progress = static_cast<float>(reader.number_value());
            saw_progress = true;
        } else if (key == "sequence") {
            if (value_token == Token::String) {
                auto parsed = parse_u64_string(reader.string_value(), "sequence");
                if (!parsed.ok()) {
                    return parsed.error();
                }
                token.sequence = parsed.value();
                saw_sequence = true;
            } else if (value_token == Token::Number) {
                const f64 value = reader.number_value();
                if (!std::isfinite(value) || std::floor(value) != value || value < 0.0 ||
                    value > static_cast<f64>(std::numeric_limits<u64>::max())) {
                    return Status::parse_error(
                        "recovery token sequence must be an integer within u64 range",
                        std::string(kDomain));
                }
                token.sequence = static_cast<u64>(value);
                saw_sequence = true;
            } else {
                return Status::parse_error("recovery token sequence must be a string or number",
                                           std::string(kDomain));
            }
        } else {
            HOLA_TRY(skip_unknown_value(reader, value_token, key));
        }
    }

    if (!saw_version) {
        return Status::parse_error("recovery token missing required field 'version'",
                                   std::string(kDomain));
    }
    if (!saw_checkpoint_key) {
        return Status::parse_error("recovery token missing required field 'checkpoint_key'",
                                   std::string(kDomain));
    }
    if (!saw_detail) {
        return Status::parse_error("recovery token missing required field 'detail'",
                                   std::string(kDomain));
    }
    if (!saw_cancel_reason) {
        return Status::parse_error("recovery token missing required field 'cancel_reason'",
                                   std::string(kDomain));
    }
    if (!saw_progress) {
        return Status::parse_error("recovery token missing required field 'progress'",
                                   std::string(kDomain));
    }
    if (!saw_sequence) {
        return Status::parse_error("recovery token missing required field 'sequence'",
                                   std::string(kDomain));
    }

    HOLA_TRY(validate_recovery_token(token));
    if (token.version.major != 1) {
        return Status::unsupported("unsupported recovery token version: " +
                                       token.version.to_string(),
                                   std::string(kDomain));
    }
    return token;
}

// ---- CancelToken ----

void CancelToken::cancel() {
    bool expected = false;
    if (!cancelled_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return; // already cancelled
    }

    std::vector<CancelCallback> cbs;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (has_recovery_point_) {
            recovery_.progress = progress_.load(std::memory_order_acquire);
            recovery_.cancel_reason = reason_;
        }
        cbs.swap(callbacks_);
    }
    for (auto& cb : cbs) {
        if (cb) cb();
    }
}

void CancelToken::cancel_with_reason(std::string reason) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (reason_.empty()) {
            reason_ = std::move(reason);
        }
    }
    cancel();
}

bool CancelToken::is_cancelled() const {
    return cancelled_.load(std::memory_order_acquire);
}

std::string CancelToken::cancel_reason() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return reason_;
}

void CancelToken::report_progress(float fraction) {
    progress_.store(clamp_progress(fraction), std::memory_order_release);
}

float CancelToken::progress() const {
    return progress_.load(std::memory_order_acquire);
}

void CancelToken::set_recovery_point(std::string checkpoint_key, std::string detail) {
    if (checkpoint_key.empty()) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    recovery_.version = SemanticVersion{1, 0, 0};
    recovery_.checkpoint_key = std::move(checkpoint_key);
    recovery_.detail = std::move(detail);
    recovery_.cancel_reason = reason_;
    recovery_.progress = progress_.load(std::memory_order_acquire);
    ++recovery_.sequence;
    has_recovery_point_ = true;
}

void CancelToken::clear_recovery_point() {
    std::lock_guard<std::mutex> lock(mutex_);
    recovery_ = {};
    has_recovery_point_ = false;
}

std::optional<CancelToken::RecoveryToken> CancelToken::recovery_token() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!has_recovery_point_) {
        return std::nullopt;
    }
    RecoveryToken snapshot = recovery_;
    snapshot.progress = progress_.load(std::memory_order_acquire);
    snapshot.cancel_reason = reason_;
    return snapshot;
}

Status CancelToken::restore_from_recovery_token(const RecoveryToken& token) {
    HOLA_TRY(validate_recovery_token(token));
    if (token.version.major != 1) {
        return Status::unsupported("unsupported recovery token version: " +
                                       token.version.to_string(),
                                   std::string(kDomain));
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        recovery_ = token;
        recovery_.cancel_reason.clear();
        has_recovery_point_ = true;
        reason_.clear();
        callbacks_.clear();
    }
    progress_.store(clamp_progress(token.progress), std::memory_order_release);
    cancelled_.store(false, std::memory_order_release);
    return {};
}

void CancelToken::on_cancel(CancelCallback cb) {
    if (!cb) return;

    if (is_cancelled()) {
        cb();
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    // Double-check under lock
    if (cancelled_.load(std::memory_order_acquire)) {
        cb();
    } else {
        callbacks_.push_back(std::move(cb));
    }
}

// ---- CancelScope ----

CancelScope::CancelScope(CancelTokenPtr token)
    : token_(std::move(token)) {}

CancelScope::~CancelScope() {
    if (!released_ && token_) {
        token_->cancel();
    }
}

void CancelScope::release() {
    released_ = true;
}

// ---- TimeoutToken ----

TimeoutToken::TimeoutToken(std::chrono::milliseconds timeout) {
    timer_thread_ = std::thread([this, timeout]() {
        auto start = std::chrono::steady_clock::now();
        auto end = start + timeout;

        while (!stopped_.load(std::memory_order_acquire)) {
            auto now = std::chrono::steady_clock::now();
            if (now >= end) {
                cancel_with_reason("timeout");
                return;
            }
            // Sleep in small increments so we can respond to stop quickly
            auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(end - now);
            auto sleep_time = std::min(remaining, std::chrono::milliseconds(10));
            std::this_thread::sleep_for(sleep_time);
        }
    });
}

TimeoutToken::~TimeoutToken() {
    stopped_.store(true, std::memory_order_release);
    if (timer_thread_.joinable()) {
        timer_thread_.join();
    }
}

} // namespace hola
