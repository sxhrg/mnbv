#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::diag {

struct CrashReport {
    std::string app_version;
    std::string os_info;
    std::string cpu_info;
    i64 timestamp = 0;
    std::string crash_reason;
    std::string crash_location;
    std::vector<std::string> stack_trace;
    std::string active_surface;
    bool playing = false;
    std::string last_action;
    i64 memory_usage = 0;
    i64 uptime_seconds = 0;
    std::string project_name;
    i32 timeline_track_count = 0;
    i32 effect_count = 0;
    std::vector<std::string> recent_logs;

    std::string to_json() const;
    std::string to_text() const;
};

CrashReport generate_crash_report(std::string_view reason, std::string_view location);
Result<void> save_crash_report(const CrashReport& report, std::string_view crash_dir);
Result<std::vector<CrashReport>> load_crash_reports(std::string_view crash_dir);
Result<u32> clear_crash_reports(const std::vector<std::string>& report_paths);

void install_crash_handlers(std::string_view crash_dir);
void set_crash_context_fact(std::string_view key, std::string_view value);
void clear_crash_context();

} // namespace hola::diag
