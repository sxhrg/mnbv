// hola/core/status.h - unified recoverable status and result types
#pragma once

#include "hola/core/types.h"

#include <compare>
#include <memory>
#include <string>
#include <utility>
#include <variant>

namespace hola {

enum class StatusCode : i32 {
    Ok = 0,
    Cancelled,
    InvalidArgument,
    NotFound,
    AlreadyExists,
    FailedPrecondition,
    ResourceExhausted,
    Unsupported,
    ParseError,
    SerializationError,
    IoError,
    Timeout,
    Unimplemented,
    Internal,
    DeadlineExceeded,
    DataLoss,
    PermissionDenied,
};

const char* status_code_name(StatusCode code);

class Status {
public:
    Status() = default;
    Status(StatusCode code, std::string message, std::string domain = {});

    Status(const Status& other);
    Status& operator=(const Status& other);
    Status(Status&&) = default;
    Status& operator=(Status&&) = default;

    static Status cancelled(std::string message, std::string domain = {});
    static Status invalid_argument(std::string message, std::string domain = {});
    static Status not_found(std::string message, std::string domain = {});
    static Status already_exists(std::string message, std::string domain = {});
    static Status failed_precondition(std::string message, std::string domain = {});
    static Status resource_exhausted(std::string message, std::string domain = {});
    static Status parse_error(std::string message, std::string domain = {});
    static Status serialization_error(std::string message, std::string domain = {});
    static Status io_error(std::string message, std::string domain = {});
    static Status timeout(std::string message, std::string domain = {});
    static Status unsupported(std::string message, std::string domain = {});
    static Status unimplemented(std::string message, std::string domain = {});
    static Status internal(std::string message, std::string domain = {});
    static Status deadline_exceeded(std::string message, std::string domain = {});
    static Status data_loss(std::string message, std::string domain = {});
    static Status permission_denied(std::string message, std::string domain = {});

    bool ok() const { return code_ == StatusCode::Ok; }
    explicit operator bool() const { return ok(); }

    StatusCode code() const { return code_; }
    const std::string& message() const { return message_; }
    const std::string& domain() const { return domain_; }
    const Status& error() const& { return *this; }
    Status& error() & { return *this; }

    Status with_context(std::string context) const;
    const Status* cause() const;
    bool has_cause() const;

    std::string to_string() const;

    bool operator==(const Status& other) const {
        return code_ == other.code_ && message_ == other.message_ && domain_ == other.domain_;
    }

private:
    StatusCode code_ = StatusCode::Ok;
    std::string message_;
    std::string domain_;
    std::unique_ptr<Status> cause_;
};

template <typename T>
class Result {
public:
    Result(const T& value) : storage_(value) {}
    Result(T&& value) : storage_(std::move(value)) {}
    Result(const Status& status) : storage_(sanitize_status(status)) {}
    Result(Status&& status) : storage_(sanitize_status(std::move(status))) {}

    bool ok() const { return std::holds_alternative<T>(storage_); }
    explicit operator bool() const { return ok(); }

    const T& value() const& { return std::get<T>(storage_); }
    T& value() & { return std::get<T>(storage_); }
    T&& value() && { return std::get<T>(std::move(storage_)); }

    const Status& error() const& { return std::get<Status>(storage_); }
    Status& error() & { return std::get<Status>(storage_); }

private:
    static Status sanitize_status(Status status) {
        if (status.ok()) {
            return Status::internal("Result<T> cannot hold an OK status without a value", "result");
        }
        return status;
    }

    std::variant<T, Status> storage_;
};

template <>
class Result<void> {
public:
    Result() = default;
    Result(const Status& status) : status_(status) {}
    Result(Status&& status) : status_(std::move(status)) {}

    bool ok() const { return status_.ok(); }
    explicit operator bool() const { return ok(); }

    const Status& error() const { return status_; }

private:
    Status status_;
};

} // namespace hola

#define HOLA_TRY(expr) \
    do { \
        auto _hola_try_result_ = (expr); \
        if (!_hola_try_result_.ok()) return _hola_try_result_.error(); \
    } while (0)
