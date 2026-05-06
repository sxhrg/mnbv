// hola/vis/status.h - 可视化模块统一错误模型
// HaLa 方向12：可视化、渲染与报告
#pragma once

#include "hola/core/types.h"
#include <string>
#include <string_view>
#include <variant>
#include <utility>

namespace hola::vis {

// ---- 错误码 ----
enum class VisError : i32 {
    Ok = 0,
    InvalidParam,
    OutOfRange,
    NullPointer,
    AllocationFailed,
    RenderFailed,
    FormatError,
    IoError,
    NotSupported,
    InvalidState,
    DimensionMismatch,
    EmptyData,
    InternalError
};

// ---- 错误码转字符串 ----
inline const char* vis_error_name(VisError e) {
    switch (e) {
        case VisError::Ok:                return "Ok";
        case VisError::InvalidParam:      return "InvalidParam";
        case VisError::OutOfRange:        return "OutOfRange";
        case VisError::NullPointer:       return "NullPointer";
        case VisError::AllocationFailed:  return "AllocationFailed";
        case VisError::RenderFailed:      return "RenderFailed";
        case VisError::FormatError:       return "FormatError";
        case VisError::IoError:           return "IoError";
        case VisError::NotSupported:      return "NotSupported";
        case VisError::InvalidState:      return "InvalidState";
        case VisError::DimensionMismatch: return "DimensionMismatch";
        case VisError::EmptyData:         return "EmptyData";
        case VisError::InternalError:     return "InternalError";
    }
    return "Unknown";
}

// ---- VisStatus: 状态对象 ----
class VisStatus {
public:
    VisStatus() : code_(VisError::Ok) {}

    bool ok()     const { return code_ == VisError::Ok; }
    bool failed() const { return code_ != VisError::Ok; }

    VisError    error_code() const { return code_; }
    const char* error_name() const { return vis_error_name(code_); }

    const std::string& what() const { return message_; }

    // 组合错误信息
    std::string full_message() const {
        if (ok()) return "Ok";
        std::string result = vis_error_name(code_);
        if (!message_.empty()) {
            result += ": ";
            result += message_;
        }
        return result;
    }

    explicit operator bool() const { return ok(); }

    // ---- 工厂方法 ----
    static VisStatus ok_status() { return {}; }
    static VisStatus success()   { return {}; }
    // spec alias
    static VisStatus ok()        { return {}; }

    static VisStatus error(VisError code, std::string_view msg = {}) {
        VisStatus s;
        s.code_ = code;
        if (!msg.empty()) s.message_ = std::string(msg);
        return s;
    }

    static VisStatus invalid_param(std::string_view msg = {}) {
        return error(VisError::InvalidParam, msg);
    }

    static VisStatus out_of_range(std::string_view msg = {}) {
        return error(VisError::OutOfRange, msg);
    }

    static VisStatus null_pointer(std::string_view msg = {}) {
        return error(VisError::NullPointer, msg);
    }

    static VisStatus render_failed(std::string_view msg = {}) {
        return error(VisError::RenderFailed, msg);
    }

    static VisStatus not_supported(std::string_view msg = {}) {
        return error(VisError::NotSupported, msg);
    }

    static VisStatus internal_error(std::string_view msg = {}) {
        return error(VisError::InternalError, msg);
    }

private:
    VisError    code_;
    std::string message_;
};

// ---- VisResult<T>: 带值的结果类型 ----
template <typename T>
class VisResult {
public:
    // 成功构造
    VisResult(T value) : data_(std::move(value)) {}

    // 错误构造
    VisResult(VisStatus status) : data_(std::move(status)) {}

    // 从错误码构造
    VisResult(VisError code, std::string_view msg = {})
        : data_(VisStatus::error(code, msg)) {}

    bool ok()     const { return std::holds_alternative<T>(data_); }
    bool failed() const { return !ok(); }

    explicit operator bool() const { return ok(); }

    // 获取值（调用前必须确认 ok()）
    T&       value()       { return std::get<T>(data_); }
    const T& value() const { return std::get<T>(data_); }

    // 获取状态
    VisStatus status() const {
        if (ok()) return VisStatus::success();
        return std::get<VisStatus>(data_);
    }

    VisError error_code() const {
        return ok() ? VisError::Ok : std::get<VisStatus>(data_).error_code();
    }

    // 获取值或默认值
    T value_or(T default_val) const {
        return ok() ? std::get<T>(data_) : std::move(default_val);
    }

    // 工厂方法
    static VisResult success(T value) { return VisResult(std::move(value)); }

    static VisResult error(VisError code, std::string_view msg = {}) {
        return VisResult(VisStatus::error(code, msg));
    }

private:
    std::variant<T, VisStatus> data_;
};

} // namespace hola::vis
