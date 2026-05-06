// hola/diag/health.h - System health checks and diagnostics
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <functional>

namespace hola::diag {

struct HealthCheck {
    std::string name;
    std::string category;   // "memory", "disk", "gpu", "codec", etc.
    enum class Status { Ok, Warning, Error, Unknown };
    Status status = Status::Unknown;
    std::string message;
    f64 value = 0.0;        // optional numeric value
    std::string unit;        // optional unit ("MB", "ms", "%")
};

// System diagnostics report
struct DiagnosticsReport {
    std::string app_version;
    std::string os_info;
    i64 timestamp = 0;
    std::vector<HealthCheck> checks;

    i32 ok_count() const;
    i32 warning_count() const;
    i32 error_count() const;

    // Export as JSON
    std::string to_json() const;
};

// Health check runner
class HealthChecker {
public:
    using CheckFunc = std::function<HealthCheck()>;

    // Register a health check
    void register_check(std::string name, std::string category, CheckFunc func);

    // Run all checks
    DiagnosticsReport run_all() const;

    // Run checks in a specific category
    DiagnosticsReport run_category(std::string_view category) const;

    // Built-in checks
    static HealthCheck check_memory_usage();
    static HealthCheck check_disk_space(std::string_view path);
    static HealthCheck check_cpu_count();

    i32 check_count() const;

private:
    struct RegisteredCheck {
        std::string name;
        std::string category;
        CheckFunc func;
    };
    std::vector<RegisteredCheck> checks_;
};

} // namespace hola::diag
