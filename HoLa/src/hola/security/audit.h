// hola/security/audit.h - Audit logging
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <mutex>
#include <functional>

namespace hola::security {

struct AuditEvent {
    enum class Severity : u8 { Info, Warning, Error, Critical };

    i64 timestamp = 0;
    Severity severity = Severity::Info;
    std::string category;       // "auth", "file", "plugin", "network", etc.
    std::string action;         // "read", "write", "load", "execute", etc.
    std::string subject;        // who (plugin name, user, etc.)
    std::string object;         // what (file path, resource, etc.)
    std::string detail;         // additional info
    bool allowed = true;        // was the action permitted?
};

const char* severity_name(AuditEvent::Severity s);

class AuditLog {
public:
    static AuditLog& instance();

    // Log an event
    void log(AuditEvent event);

    // Convenience methods
    void log_info(std::string category, std::string action, std::string subject, std::string object);
    void log_warning(std::string category, std::string action, std::string subject, std::string object);
    void log_denied(std::string category, std::string action, std::string subject, std::string object);

    // Query events
    std::vector<AuditEvent> events() const;
    std::vector<AuditEvent> events_by_category(std::string_view category) const;
    std::vector<AuditEvent> denied_events() const;

    // Export
    Result<void> export_json(std::string_view path) const;

    // Limits
    void set_max_events(i32 max);
    i32 event_count() const;
    void clear();

    // Callback for real-time monitoring
    using EventCallback = std::function<void(const AuditEvent&)>;
    void set_callback(EventCallback cb);

private:
    AuditLog() = default;
    mutable std::mutex mutex_;
    std::vector<AuditEvent> events_;
    i32 max_events_ = 10000;
    EventCallback callback_;
};

} // namespace hola::security
