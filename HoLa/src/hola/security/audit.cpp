// hola/security/audit.cpp - Audit logging
#include "hola/security/audit.h"
#include "hola/core/json_writer.h"
#include <chrono>
#include <fstream>
#include <algorithm>

namespace hola::security {

// ============================================================================
// severity_name
// ============================================================================

const char* severity_name(AuditEvent::Severity s) {
    switch (s) {
        case AuditEvent::Severity::Info:     return "Info";
        case AuditEvent::Severity::Warning:  return "Warning";
        case AuditEvent::Severity::Error:    return "Error";
        case AuditEvent::Severity::Critical: return "Critical";
        default:                             return "Unknown";
    }
}

// ============================================================================
// AuditLog
// ============================================================================

static i64 current_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch());
    return static_cast<i64>(ms.count());
}

AuditLog& AuditLog::instance() {
    static AuditLog log;
    return log;
}

void AuditLog::log(AuditEvent event) {
    if (event.timestamp == 0) {
        event.timestamp = current_timestamp();
    }

    EventCallback cb;
    {
        std::lock_guard lock(mutex_);

        // Evict oldest if at capacity
        if (static_cast<i32>(events_.size()) >= max_events_ && max_events_ > 0) {
            events_.erase(events_.begin());
        }

        events_.push_back(event);
        cb = callback_;
    }

    // Fire callback outside lock
    if (cb) {
        cb(event);
    }
}

void AuditLog::log_info(std::string category, std::string action,
                         std::string subject, std::string object) {
    AuditEvent ev;
    ev.severity = AuditEvent::Severity::Info;
    ev.category = std::move(category);
    ev.action = std::move(action);
    ev.subject = std::move(subject);
    ev.object = std::move(object);
    ev.allowed = true;
    log(std::move(ev));
}

void AuditLog::log_warning(std::string category, std::string action,
                            std::string subject, std::string object) {
    AuditEvent ev;
    ev.severity = AuditEvent::Severity::Warning;
    ev.category = std::move(category);
    ev.action = std::move(action);
    ev.subject = std::move(subject);
    ev.object = std::move(object);
    ev.allowed = true;
    log(std::move(ev));
}

void AuditLog::log_denied(std::string category, std::string action,
                           std::string subject, std::string object) {
    AuditEvent ev;
    ev.severity = AuditEvent::Severity::Warning;
    ev.category = std::move(category);
    ev.action = std::move(action);
    ev.subject = std::move(subject);
    ev.object = std::move(object);
    ev.allowed = false;
    log(std::move(ev));
}

std::vector<AuditEvent> AuditLog::events() const {
    std::lock_guard lock(mutex_);
    return events_;
}

std::vector<AuditEvent> AuditLog::events_by_category(std::string_view category) const {
    std::lock_guard lock(mutex_);
    std::vector<AuditEvent> result;
    for (const auto& ev : events_) {
        if (ev.category == category) {
            result.push_back(ev);
        }
    }
    return result;
}

std::vector<AuditEvent> AuditLog::denied_events() const {
    std::lock_guard lock(mutex_);
    std::vector<AuditEvent> result;
    for (const auto& ev : events_) {
        if (!ev.allowed) {
            result.push_back(ev);
        }
    }
    return result;
}

Result<void> AuditLog::export_json(std::string_view path) const {
    std::lock_guard lock(mutex_);

    JsonWriter w;
    w.begin_array();
    for (const auto& ev : events_) {
        w.begin_object();
        w.write("timestamp", ev.timestamp);
        w.write("severity", severity_name(ev.severity));
        w.write("category", ev.category);
        w.write("action", ev.action);
        w.write("subject", ev.subject);
        w.write("object", ev.object);
        w.write("detail", ev.detail);
        w.write("allowed", ev.allowed);
        w.end_object();
    }
    w.end_array();

    std::ofstream file{std::string(path)};
    if (!file.is_open()) {
        return Status::io_error("Failed to open file for writing: " + std::string(path), "security");
    }
    file << w.to_string();
    if (!file.good()) {
        return Status::io_error("Failed to write audit log: " + std::string(path), "security");
    }
    return {};
}

void AuditLog::set_max_events(i32 max) {
    std::lock_guard lock(mutex_);
    max_events_ = max;
    // Trim if needed
    while (static_cast<i32>(events_.size()) > max_events_ && max_events_ > 0) {
        events_.erase(events_.begin());
    }
}

i32 AuditLog::event_count() const {
    std::lock_guard lock(mutex_);
    return static_cast<i32>(events_.size());
}

void AuditLog::clear() {
    std::lock_guard lock(mutex_);
    events_.clear();
    callback_ = nullptr;
}

void AuditLog::set_callback(EventCallback cb) {
    std::lock_guard lock(mutex_);
    callback_ = std::move(cb);
}

} // namespace hola::security
