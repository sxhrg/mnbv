/**
 * hala/shell/types.h - Unified shell base types
 *
 * Foundation types for the HaLa desktop shell infrastructure.
 * C++20, no external dependencies.
 */
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <variant>
#include <type_traits>
#include <functional>
#include <vector>

#include "hala_runtime.h"

namespace hala::shell {

// ── Type aliases ──────────────────────────────────────────────────

using String     = std::string;
using StringView = std::string_view;

// ── ShellStatus ───────────────────────────────────────────────────

enum class ShellStatus : uint32_t {
    Ok               = 0,
    Error            = 1,
    NotFound         = 2,
    InvalidState     = 3,
    PermissionDenied = 4,
    IoError          = 5,
    Timeout          = 6,
    OutOfMemory      = 7,
};

/// Human-readable status description.
constexpr StringView status_to_string(ShellStatus s) noexcept {
    switch (s) {
        case ShellStatus::Ok:               return "Ok";
        case ShellStatus::Error:            return "Error";
        case ShellStatus::NotFound:         return "NotFound";
        case ShellStatus::InvalidState:     return "InvalidState";
        case ShellStatus::PermissionDenied: return "PermissionDenied";
        case ShellStatus::IoError:          return "IoError";
        case ShellStatus::Timeout:          return "Timeout";
        case ShellStatus::OutOfMemory:      return "OutOfMemory";
    }
    return "Unknown";
}

/// Convert shell status to the shared C runtime status space.
[[nodiscard]] constexpr hala_status_t to_runtime_status(ShellStatus s) noexcept {
    switch (s) {
        case ShellStatus::Ok:               return HALA_OK;
        case ShellStatus::NotFound:         return HALA_STATUS_MAKE(HALA_DOMAIN_CORE, 2);
        case ShellStatus::InvalidState:     return HALA_ERR_STATE;
        case ShellStatus::PermissionDenied: return HALA_ERR_PERMISSION;
        case ShellStatus::IoError:          return HALA_ERR_IO;
        case ShellStatus::Timeout:          return HALA_ERR_TIMEOUT;
        case ShellStatus::OutOfMemory:      return HALA_ERR_OUT_OF_MEMORY;
        case ShellStatus::Error:            return HALA_ERR_INTERNAL;
    }
    return HALA_ERR_INTERNAL;
}

/// Convert shared C runtime status to the nearest shell status.
[[nodiscard]] constexpr ShellStatus from_runtime_status(hala_status_t status) noexcept {
    if (status == HALA_OK) {
        return ShellStatus::Ok;
    }
    switch (status) {
        case HALA_ERR_STATE:         return ShellStatus::InvalidState;
        case HALA_ERR_PERMISSION:    return ShellStatus::PermissionDenied;
        case HALA_ERR_IO:            return ShellStatus::IoError;
        case HALA_ERR_TIMEOUT:       return ShellStatus::Timeout;
        case HALA_ERR_OUT_OF_MEMORY: return ShellStatus::OutOfMemory;
        case HALA_ERR_ALLOC:         return ShellStatus::OutOfMemory;
        default:                     break;
    }
    if (HALA_STATUS_DOMAIN(status) == HALA_DOMAIN_CORE && HALA_STATUS_CODE(status) == 2) {
        return ShellStatus::NotFound;
    }
    return ShellStatus::Error;
}

// ── ShellResult<T> ────────────────────────────────────────────────

/// Lightweight result type: holds either a value of type T or a ShellStatus error.
/// Modeled after std::expected (C++23) but self-contained for C++20.
template <typename T>
class ShellResult {
public:
    /// Construct a success result.
    ShellResult(const T& value) : storage_(value) {}
    ShellResult(T&& value) : storage_(std::move(value)) {}

    /// Construct an error result.
    ShellResult(ShellStatus status) : storage_(status) {
        // Ok is not a valid error code for an error result.
        if (status == ShellStatus::Ok) {
            storage_ = ShellStatus::Error;
        }
    }

    [[nodiscard]] bool ok() const noexcept {
        return std::holds_alternative<T>(storage_);
    }

    [[nodiscard]] explicit operator bool() const noexcept { return ok(); }

    [[nodiscard]] ShellStatus status() const noexcept {
        if (ok()) return ShellStatus::Ok;
        return std::get<ShellStatus>(storage_);
    }

    /// Access the value. Undefined behavior if !ok().
    [[nodiscard]] const T& value() const& { return std::get<T>(storage_); }
    [[nodiscard]] T&       value() &      { return std::get<T>(storage_); }
    [[nodiscard]] T&&      value() &&     { return std::get<T>(std::move(storage_)); }

    /// Access value with a fallback.
    [[nodiscard]] T value_or(T fallback) const& {
        return ok() ? value() : std::move(fallback);
    }

    /// Monadic map: transform the value if present.
    template <typename Fn>
    auto map(Fn&& fn) const -> ShellResult<std::invoke_result_t<Fn, const T&>> {
        if (ok()) return ShellResult<std::invoke_result_t<Fn, const T&>>(fn(value()));
        return status();
    }

private:
    std::variant<T, ShellStatus> storage_;
};

/// Specialization for void results (success/failure with no payload).
template <>
class ShellResult<void> {
public:
    ShellResult() : status_(ShellStatus::Ok) {}
    ShellResult(ShellStatus status) : status_(status) {}

    [[nodiscard]] bool ok() const noexcept { return status_ == ShellStatus::Ok; }
    [[nodiscard]] explicit operator bool() const noexcept { return ok(); }
    [[nodiscard]] ShellStatus status() const noexcept { return status_; }

private:
    ShellStatus status_;
};

// ── UniqueId ──────────────────────────────────────────────────────

/// 128-bit UUID for identifying all shell objects.
struct UniqueId {
    uint64_t high = 0;
    uint64_t low  = 0;

    [[nodiscard]] bool is_null() const noexcept { return high == 0 && low == 0; }

    [[nodiscard]] bool operator==(const UniqueId& other) const noexcept {
        return high == other.high && low == other.low;
    }

    [[nodiscard]] bool operator!=(const UniqueId& other) const noexcept {
        return !(*this == other);
    }

    [[nodiscard]] bool operator<(const UniqueId& other) const noexcept {
        return (high < other.high) || (high == other.high && low < other.low);
    }

    /// Format as "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx".
    [[nodiscard]] String to_string() const;

    /// Convert to the shared C runtime object-id representation.
    [[nodiscard]] hala_object_id_t to_runtime_object_id() const noexcept;

    /// Parse from standard UUID string. Returns null id on failure.
    [[nodiscard]] static UniqueId from_string(StringView str);

    /// Convert from the shared C runtime object-id representation.
    [[nodiscard]] static UniqueId from_runtime_object_id(const hala_object_id_t& object_id) noexcept;

    /// A null (zero) id constant.
    [[nodiscard]] static constexpr UniqueId null() noexcept { return {0, 0}; }
};

/// Generate a new random 128-bit unique id (platform-native).
[[nodiscard]] UniqueId generate_unique_id();

// ── Timestamp ─────────────────────────────────────────────────────

/// Nanosecond-precision timestamp (monotonic clock).
struct Timestamp {
    int64_t nanos = 0;

    [[nodiscard]] double to_seconds() const noexcept {
        return static_cast<double>(nanos) / 1'000'000'000.0;
    }

    [[nodiscard]] double to_millis() const noexcept {
        return static_cast<double>(nanos) / 1'000'000.0;
    }

    [[nodiscard]] int64_t to_micros() const noexcept {
        return nanos / 1'000;
    }

    [[nodiscard]] Timestamp operator-(const Timestamp& other) const noexcept {
        return {nanos - other.nanos};
    }

    [[nodiscard]] Timestamp operator+(const Timestamp& other) const noexcept {
        return {nanos + other.nanos};
    }

    [[nodiscard]] bool operator<(const Timestamp& other) const noexcept {
        return nanos < other.nanos;
    }

    [[nodiscard]] bool operator<=(const Timestamp& other) const noexcept {
        return nanos <= other.nanos;
    }

    [[nodiscard]] bool operator==(const Timestamp& other) const noexcept {
        return nanos == other.nanos;
    }

    [[nodiscard]] bool operator!=(const Timestamp& other) const noexcept {
        return nanos != other.nanos;
    }

    /// Construct from seconds.
    [[nodiscard]] static constexpr Timestamp from_seconds(double s) noexcept {
        return {static_cast<int64_t>(s * 1'000'000'000.0)};
    }

    /// Construct from milliseconds.
    [[nodiscard]] static constexpr Timestamp from_millis(int64_t ms) noexcept {
        return {ms * 1'000'000};
    }
};

/// Get the current monotonic timestamp (platform-native, nanosecond precision).
[[nodiscard]] Timestamp current_timestamp();

// ── ISerializable ─────────────────────────────────────────────────

/// Serialization interface for shell objects.
/// Uses a simple byte-buffer model; format is implementation-defined per type.
class ISerializable {
public:
    virtual ~ISerializable() = default;

    /// Serialize this object into a byte buffer.
    /// Returns Ok on success, or an error status.
    [[nodiscard]] virtual ShellResult<std::vector<uint8_t>> serialize() const = 0;

    /// Deserialize from a byte buffer, replacing this object's state.
    /// Returns Ok on success, or an error status.
    [[nodiscard]] virtual ShellResult<void> deserialize(const uint8_t* data, size_t size) = 0;
};

} // namespace hala::shell

// ── std::hash specialization for UniqueId ─────────────────────────

template <>
struct std::hash<hala::shell::UniqueId> {
    size_t operator()(const hala::shell::UniqueId& id) const noexcept {
        // FNV-style combine
        size_t h = std::hash<uint64_t>{}(id.high);
        h ^= std::hash<uint64_t>{}(id.low) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return h;
    }
};
