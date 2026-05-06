// hola/diag/health.cpp - System health checks implementation
#include "hola/diag/health.h"
#include "hola/core/json_writer.h"

#include <thread>
#include <filesystem>
#include <chrono>

#ifdef HOLA_PLATFORM_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace hola::diag {

// ============================================================
// DiagnosticsReport
// ============================================================

i32 DiagnosticsReport::ok_count() const {
    i32 n = 0;
    for (auto& c : checks) {
        if (c.status == HealthCheck::Status::Ok) ++n;
    }
    return n;
}

i32 DiagnosticsReport::warning_count() const {
    i32 n = 0;
    for (auto& c : checks) {
        if (c.status == HealthCheck::Status::Warning) ++n;
    }
    return n;
}

i32 DiagnosticsReport::error_count() const {
    i32 n = 0;
    for (auto& c : checks) {
        if (c.status == HealthCheck::Status::Error) ++n;
    }
    return n;
}

static std::string_view health_status_string(HealthCheck::Status s) {
    switch (s) {
        case HealthCheck::Status::Ok:      return "ok";
        case HealthCheck::Status::Warning: return "warning";
        case HealthCheck::Status::Error:   return "error";
        case HealthCheck::Status::Unknown: return "unknown";
    }
    return "unknown";
}

std::string DiagnosticsReport::to_json() const {
    JsonWriter jw;
    jw.begin_object();
    jw.write("app_version", app_version);
    jw.write("os_info", os_info);
    jw.write("timestamp", timestamp);

    jw.key("checks");
    jw.begin_array();
    for (auto& c : checks) {
        jw.begin_object();
        jw.write("name", c.name);
        jw.write("category", c.category);
        jw.write("status", health_status_string(c.status));
        jw.write("message", c.message);
        jw.write("value", c.value);
        jw.write("unit", c.unit);
        jw.end_object();
    }
    jw.end_array();

    jw.end_object();
    return jw.to_string();
}

// ============================================================
// HealthChecker
// ============================================================

void HealthChecker::register_check(std::string name, std::string category, CheckFunc func) {
    checks_.push_back({std::move(name), std::move(category), std::move(func)});
}

DiagnosticsReport HealthChecker::run_all() const {
    DiagnosticsReport report;
    auto now = std::chrono::system_clock::now();
    report.timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        now.time_since_epoch()).count();

    for (auto& rc : checks_) {
        HealthCheck check = rc.func();
        check.name = rc.name;
        check.category = rc.category;
        report.checks.push_back(std::move(check));
    }
    return report;
}

DiagnosticsReport HealthChecker::run_category(std::string_view category) const {
    DiagnosticsReport report;
    auto now = std::chrono::system_clock::now();
    report.timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        now.time_since_epoch()).count();

    for (auto& rc : checks_) {
        if (rc.category == category) {
            HealthCheck check = rc.func();
            check.name = rc.name;
            check.category = rc.category;
            report.checks.push_back(std::move(check));
        }
    }
    return report;
}

HealthCheck HealthChecker::check_memory_usage() {
    HealthCheck hc;
    hc.name = "memory_usage";
    hc.category = "memory";
    hc.unit = "MB";

#ifdef HOLA_PLATFORM_WINDOWS
    MEMORYSTATUSEX mem_info{};
    mem_info.dwLength = sizeof(mem_info);
    if (GlobalMemoryStatusEx(&mem_info)) {
        f64 total_mb = static_cast<f64>(mem_info.ullTotalPhys) / (1024.0 * 1024.0);
        f64 avail_mb = static_cast<f64>(mem_info.ullAvailPhys) / (1024.0 * 1024.0);
        f64 used_mb = total_mb - avail_mb;
        f64 usage_pct = (used_mb / total_mb) * 100.0;

        hc.value = used_mb;
        hc.message = "Used " + std::to_string(static_cast<i64>(used_mb)) + " MB / "
                   + std::to_string(static_cast<i64>(total_mb)) + " MB ("
                   + std::to_string(static_cast<i32>(usage_pct)) + "%)";

        if (usage_pct > 90.0) {
            hc.status = HealthCheck::Status::Error;
        } else if (usage_pct > 75.0) {
            hc.status = HealthCheck::Status::Warning;
        } else {
            hc.status = HealthCheck::Status::Ok;
        }
    } else {
        hc.status = HealthCheck::Status::Unknown;
        hc.message = "Failed to query memory status";
    }
#else
    // Fallback for non-Windows platforms
    hc.status = HealthCheck::Status::Unknown;
    hc.message = "Memory check not implemented on this platform";
#endif

    return hc;
}

HealthCheck HealthChecker::check_disk_space(std::string_view path) {
    HealthCheck hc;
    hc.name = "disk_space";
    hc.category = "disk";
    hc.unit = "MB";

    std::error_code ec;
    auto si = std::filesystem::space(std::filesystem::path(std::string(path)), ec);
    if (ec) {
        hc.status = HealthCheck::Status::Unknown;
        hc.message = "Failed to query disk space: " + ec.message();
        return hc;
    }

    f64 avail_mb = static_cast<f64>(si.available) / (1024.0 * 1024.0);
    f64 capacity_mb = static_cast<f64>(si.capacity) / (1024.0 * 1024.0);
    f64 usage_pct = ((capacity_mb - avail_mb) / capacity_mb) * 100.0;

    hc.value = avail_mb;
    hc.message = "Available " + std::to_string(static_cast<i64>(avail_mb)) + " MB / "
               + std::to_string(static_cast<i64>(capacity_mb)) + " MB ("
               + std::to_string(static_cast<i32>(usage_pct)) + "% used)";

    if (avail_mb < 1024.0) {
        hc.status = HealthCheck::Status::Error;
    } else if (avail_mb < 5120.0) {
        hc.status = HealthCheck::Status::Warning;
    } else {
        hc.status = HealthCheck::Status::Ok;
    }

    return hc;
}

HealthCheck HealthChecker::check_cpu_count() {
    HealthCheck hc;
    hc.name = "cpu_count";
    hc.category = "cpu";
    hc.unit = "cores";

    i32 count = static_cast<i32>(std::thread::hardware_concurrency());
    hc.value = static_cast<f64>(count);

    if (count > 0) {
        hc.status = HealthCheck::Status::Ok;
        hc.message = std::to_string(count) + " logical cores detected";
    } else {
        hc.status = HealthCheck::Status::Unknown;
        hc.message = "Unable to detect CPU core count";
    }

    return hc;
}

i32 HealthChecker::check_count() const {
    return static_cast<i32>(checks_.size());
}

} // namespace hola::diag
