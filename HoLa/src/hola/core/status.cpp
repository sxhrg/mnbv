// hola/core/status.cpp - status implementation
#include "hola/core/status.h"

namespace hola {

const char* status_code_name(StatusCode code) {
    switch (code) {
    case StatusCode::Ok:
        return "ok";
    case StatusCode::Cancelled:
        return "cancelled";
    case StatusCode::InvalidArgument:
        return "invalid_argument";
    case StatusCode::NotFound:
        return "not_found";
    case StatusCode::AlreadyExists:
        return "already_exists";
    case StatusCode::FailedPrecondition:
        return "failed_precondition";
    case StatusCode::ResourceExhausted:
        return "resource_exhausted";
    case StatusCode::Unsupported:
        return "unsupported";
    case StatusCode::ParseError:
        return "parse_error";
    case StatusCode::SerializationError:
        return "serialization_error";
    case StatusCode::IoError:
        return "io_error";
    case StatusCode::Timeout:
        return "timeout";
    case StatusCode::Unimplemented:
        return "unimplemented";
    case StatusCode::Internal:
        return "internal";
    case StatusCode::DeadlineExceeded:
        return "deadline_exceeded";
    case StatusCode::DataLoss:
        return "data_loss";
    case StatusCode::PermissionDenied:
        return "permission_denied";
    default:
        return "unknown";
    }
}

Status::Status(StatusCode code, std::string message, std::string domain)
    : code_(code), message_(std::move(message)), domain_(std::move(domain)) {}

Status::Status(const Status& other)
    : code_(other.code_), message_(other.message_), domain_(other.domain_) {
    if (other.cause_) {
        cause_ = std::make_unique<Status>(*other.cause_);
    }
}

Status& Status::operator=(const Status& other) {
    if (this == &other) {
        return *this;
    }
    code_ = other.code_;
    message_ = other.message_;
    domain_ = other.domain_;
    cause_.reset();
    if (other.cause_) {
        cause_ = std::make_unique<Status>(*other.cause_);
    }
    return *this;
}

Status Status::cancelled(std::string message, std::string domain) {
    return {StatusCode::Cancelled, std::move(message), std::move(domain)};
}

Status Status::invalid_argument(std::string message, std::string domain) {
    return {StatusCode::InvalidArgument, std::move(message), std::move(domain)};
}

Status Status::not_found(std::string message, std::string domain) {
    return {StatusCode::NotFound, std::move(message), std::move(domain)};
}

Status Status::already_exists(std::string message, std::string domain) {
    return {StatusCode::AlreadyExists, std::move(message), std::move(domain)};
}

Status Status::failed_precondition(std::string message, std::string domain) {
    return {StatusCode::FailedPrecondition, std::move(message), std::move(domain)};
}

Status Status::resource_exhausted(std::string message, std::string domain) {
    return {StatusCode::ResourceExhausted, std::move(message), std::move(domain)};
}

Status Status::parse_error(std::string message, std::string domain) {
    return {StatusCode::ParseError, std::move(message), std::move(domain)};
}

Status Status::serialization_error(std::string message, std::string domain) {
    return {StatusCode::SerializationError, std::move(message), std::move(domain)};
}

Status Status::io_error(std::string message, std::string domain) {
    return {StatusCode::IoError, std::move(message), std::move(domain)};
}

Status Status::timeout(std::string message, std::string domain) {
    return {StatusCode::Timeout, std::move(message), std::move(domain)};
}

Status Status::unsupported(std::string message, std::string domain) {
    return {StatusCode::Unsupported, std::move(message), std::move(domain)};
}

Status Status::unimplemented(std::string message, std::string domain) {
    return {StatusCode::Unimplemented, std::move(message), std::move(domain)};
}

Status Status::internal(std::string message, std::string domain) {
    return {StatusCode::Internal, std::move(message), std::move(domain)};
}

Status Status::deadline_exceeded(std::string message, std::string domain) {
    return {StatusCode::DeadlineExceeded, std::move(message), std::move(domain)};
}

Status Status::data_loss(std::string message, std::string domain) {
    return {StatusCode::DataLoss, std::move(message), std::move(domain)};
}

Status Status::permission_denied(std::string message, std::string domain) {
    return {StatusCode::PermissionDenied, std::move(message), std::move(domain)};
}

Status Status::with_context(std::string context) const {
    if (context.empty() || ok()) {
        return *this;
    }

    Status contextual(code_, context + ": " + message_, domain_);
    contextual.cause_ = std::make_unique<Status>(*this);
    return contextual;
}

const Status* Status::cause() const {
    return cause_.get();
}

bool Status::has_cause() const {
    return static_cast<bool>(cause_);
}

std::string Status::to_string() const {
    std::string text;
    if (!domain_.empty()) {
        text += domain_;
        text += ": ";
    }
    text += status_code_name(code_);
    if (!message_.empty()) {
        text += ": ";
        text += message_;
    }
    if (cause_) {
        text += " <- ";
        text += cause_->to_string();
    }
    return text;
}

} // namespace hola
