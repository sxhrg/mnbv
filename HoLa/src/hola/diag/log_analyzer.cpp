// hola/diag/log_analyzer.cpp - Log analysis tools implementation
#include "hola/diag/log_analyzer.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <cstdlib>

namespace hola::diag {

// ============================================================================
// LogAnalyzer - parsing
// ============================================================================

void LogAnalyzer::set_format(std::string_view format) {
    format_ = std::string(format);
}

// Parse a single line using the default format: [timestamp] [LEVEL] [category] message
static bool parse_line(std::string_view line, LogEntry& entry) {
    // Expected: [<timestamp>] [<level>] [<category>] <message>
    if (line.empty() || line[0] != '[') return false;

    // Find first bracket pair: timestamp
    auto end1 = line.find(']', 1);
    if (end1 == std::string_view::npos) return false;
    std::string ts_str(line.substr(1, end1 - 1));

    // Try to parse timestamp as integer
    char* endptr = nullptr;
    i64 ts = std::strtoll(ts_str.c_str(), &endptr, 10);
    if (endptr == ts_str.c_str()) {
        // Not a number, store 0
        ts = 0;
    }
    entry.timestamp = ts;

    // Skip whitespace and find second bracket pair: level
    auto pos = end1 + 1;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size() || line[pos] != '[') return false;
    ++pos;
    auto end2 = line.find(']', pos);
    if (end2 == std::string_view::npos) return false;
    entry.level = std::string(line.substr(pos, end2 - pos));

    // Skip whitespace and find third bracket pair: category
    pos = end2 + 1;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size() || line[pos] != '[') return false;
    ++pos;
    auto end3 = line.find(']', pos);
    if (end3 == std::string_view::npos) return false;
    entry.category = std::string(line.substr(pos, end3 - pos));

    // Rest is message
    pos = end3 + 1;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    entry.message = std::string(line.substr(pos));

    return true;
}

Result<std::vector<LogEntry>> LogAnalyzer::parse(std::string_view log_text) {
    std::vector<LogEntry> entries;
    std::istringstream stream{std::string(log_text)};
    std::string line;
    i32 line_num = 0;

    while (std::getline(stream, line)) {
        ++line_num;
        if (line.empty()) continue;

        LogEntry entry;
        if (parse_line(line, entry)) {
            entry.line_number = line_num;
            entries.push_back(std::move(entry));
        }
        // Skip unparseable lines silently
    }

    return entries;
}

Result<std::vector<LogEntry>> LogAnalyzer::parse_file(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::in);
    if (!file.is_open()) {
        return Status::io_error("Failed to open log file: " + std::string(path), "diag");
    }

    std::ostringstream ss;
    ss << file.rdbuf();
    return parse(ss.str());
}

// ============================================================================
// LogAnalyzer - statistics
// ============================================================================

LogStats LogAnalyzer::compute_stats(const std::vector<LogEntry>& entries) const {
    LogStats stats;
    stats.total_entries = static_cast<i64>(entries.size());

    if (entries.empty()) return stats;

    i64 min_ts = entries.front().timestamp;
    i64 max_ts = entries.front().timestamp;

    for (const auto& e : entries) {
        stats.by_level[e.level]++;
        stats.by_category[e.category]++;

        if (e.level == "ERROR" || e.level == "FATAL") {
            stats.error_count++;
            if (stats.first_error.empty()) {
                stats.first_error = e.message;
            }
            stats.last_error = e.message;
        }
        if (e.level == "WARN") {
            stats.warning_count++;
        }

        if (e.timestamp < min_ts) min_ts = e.timestamp;
        if (e.timestamp > max_ts) max_ts = e.timestamp;
    }

    stats.time_span_seconds = static_cast<f64>(max_ts - min_ts);

    return stats;
}

// ============================================================================
// LogAnalyzer - filters
// ============================================================================

std::vector<LogEntry> LogAnalyzer::filter_by_level(
    const std::vector<LogEntry>& entries, std::string_view level) const
{
    std::vector<LogEntry> result;
    for (const auto& e : entries) {
        if (e.level == level) {
            result.push_back(e);
        }
    }
    return result;
}

std::vector<LogEntry> LogAnalyzer::filter_by_category(
    const std::vector<LogEntry>& entries, std::string_view category) const
{
    std::vector<LogEntry> result;
    for (const auto& e : entries) {
        if (e.category == category) {
            result.push_back(e);
        }
    }
    return result;
}

std::vector<LogEntry> LogAnalyzer::filter_by_pattern(
    const std::vector<LogEntry>& entries, std::string_view pattern) const
{
    std::vector<LogEntry> result;
    try {
        std::regex re{std::string(pattern)};
        for (const auto& e : entries) {
            if (std::regex_search(e.message, re)) {
                result.push_back(e);
            }
        }
    } catch (const std::regex_error&) {
        // Fallback to simple substring match on regex failure
        for (const auto& e : entries) {
            if (e.message.find(pattern) != std::string::npos) {
                result.push_back(e);
            }
        }
    }
    return result;
}

std::vector<LogEntry> LogAnalyzer::filter_by_time_range(
    const std::vector<LogEntry>& entries, i64 start, i64 end) const
{
    std::vector<LogEntry> result;
    for (const auto& e : entries) {
        if (e.timestamp >= start && e.timestamp <= end) {
            result.push_back(e);
        }
    }
    return result;
}

// ============================================================================
// LogAnalyzer - error patterns
// ============================================================================

std::vector<LogAnalyzer::ErrorPattern> LogAnalyzer::find_error_patterns(
    const std::vector<LogEntry>& entries, i32 min_occurrences) const
{
    // Count occurrences of each error message
    std::unordered_map<std::string, ErrorPattern> pattern_map;

    for (const auto& e : entries) {
        if (e.level != "ERROR" && e.level != "FATAL") continue;

        auto& pat = pattern_map[e.message];
        if (pat.occurrence_count == 0) {
            pat.message_pattern = e.message;
            pat.first_seen = e.timestamp;
        }
        pat.occurrence_count++;
        pat.last_seen = e.timestamp;
    }

    // Filter by minimum occurrences
    std::vector<ErrorPattern> result;
    for (auto& [msg, pat] : pattern_map) {
        if (pat.occurrence_count >= min_occurrences) {
            result.push_back(std::move(pat));
        }
    }

    // Sort by occurrence count descending
    std::sort(result.begin(), result.end(),
        [](const ErrorPattern& a, const ErrorPattern& b) {
            return a.occurrence_count > b.occurrence_count;
        });

    return result;
}

// ============================================================================
// LogAnalyzer - report generation
// ============================================================================

std::string LogAnalyzer::generate_report(const std::vector<LogEntry>& entries) const {
    auto stats = compute_stats(entries);

    std::ostringstream ss;
    ss << "=== Log Analysis Report ===\n";
    ss << "Total entries: " << stats.total_entries << "\n";
    ss << "Time span: " << stats.time_span_seconds << " seconds\n";
    ss << "Errors: " << stats.error_count << "\n";
    ss << "Warnings: " << stats.warning_count << "\n";
    ss << "\n";

    ss << "By level:\n";
    for (const auto& [level, count] : stats.by_level) {
        ss << "  " << level << ": " << count << "\n";
    }
    ss << "\n";

    ss << "By category:\n";
    for (const auto& [cat, count] : stats.by_category) {
        ss << "  " << cat << ": " << count << "\n";
    }
    ss << "\n";

    if (!stats.first_error.empty()) {
        ss << "First error: " << stats.first_error << "\n";
        ss << "Last error: " << stats.last_error << "\n";
        ss << "\n";
    }

    auto patterns = find_error_patterns(entries);
    if (!patterns.empty()) {
        ss << "Repeated error patterns:\n";
        for (const auto& p : patterns) {
            ss << "  [" << p.occurrence_count << "x] " << p.message_pattern << "\n";
        }
        ss << "\n";
    }

    ss << "===========================\n";
    return ss.str();
}

} // namespace hola::diag
