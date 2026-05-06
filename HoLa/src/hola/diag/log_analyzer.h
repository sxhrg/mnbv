// hola/diag/log_analyzer.h - Log analysis tools
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <regex>

namespace hola::diag {

struct LogEntry {
    i64 timestamp = 0;
    std::string level;          // "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
    std::string category;
    std::string message;
    std::string source;         // file:line
    i32 line_number = 0;        // line in log file
};

struct LogStats {
    i64 total_entries = 0;
    std::unordered_map<std::string, i64> by_level;
    std::unordered_map<std::string, i64> by_category;
    i64 error_count = 0;
    i64 warning_count = 0;
    f64 time_span_seconds = 0;
    std::string first_error;
    std::string last_error;
};

class LogAnalyzer {
public:
    // Parse log entries from text
    Result<std::vector<LogEntry>> parse(std::string_view log_text);

    // Parse from file
    Result<std::vector<LogEntry>> parse_file(std::string_view path);

    // Compute statistics
    LogStats compute_stats(const std::vector<LogEntry>& entries) const;

    // Filter entries
    std::vector<LogEntry> filter_by_level(const std::vector<LogEntry>& entries, std::string_view level) const;
    std::vector<LogEntry> filter_by_category(const std::vector<LogEntry>& entries, std::string_view category) const;
    std::vector<LogEntry> filter_by_pattern(const std::vector<LogEntry>& entries, std::string_view pattern) const;
    std::vector<LogEntry> filter_by_time_range(const std::vector<LogEntry>& entries, i64 start, i64 end) const;

    // Find error patterns (repeated errors)
    struct ErrorPattern {
        std::string message_pattern;
        i32 occurrence_count = 0;
        i64 first_seen = 0;
        i64 last_seen = 0;
    };
    std::vector<ErrorPattern> find_error_patterns(const std::vector<LogEntry>& entries, i32 min_occurrences = 2) const;

    // Generate summary report
    std::string generate_report(const std::vector<LogEntry>& entries) const;

    // Set custom log format pattern
    void set_format(std::string_view format);

private:
    std::string format_ = "[%timestamp%] [%level%] [%category%] %message%";
};

} // namespace hola::diag
