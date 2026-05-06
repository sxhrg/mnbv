#include "hola/diag/crash_report.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hola::diag {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kCrashContextPrefix = "crash_context.";

std::string g_crash_dir;

struct CrashContextState {
    std::string active_surface;
    bool playing = false;
};

CrashContextState g_crash_context;

std::string escape_json(std::string_view value) {
    std::string out;
    out.reserve(value.size() + 8);
    for (char ch : value) {
        switch (ch) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(ch); break;
        }
    }
    return out;
}

void append_json_array(std::ostringstream& out,
                       std::string_view key,
                       const std::vector<std::string>& values) {
    out << "  \"" << key << "\": [";
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            out << ", ";
        }
        out << '"' << escape_json(values[i]) << '"';
    }
    out << "]";
}

std::string extract_string(std::string_view json, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\": \"";
    const size_t begin = json.find(needle);
    if (begin == std::string_view::npos) {
        return {};
    }
    size_t pos = begin + needle.size();
    std::string out;
    while (pos < json.size()) {
        const char ch = json[pos++];
        if (ch == '\\' && pos < json.size()) {
            const char escaped = json[pos++];
            switch (escaped) {
                case '\\': out.push_back('\\'); break;
                case '"': out.push_back('"'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                default: out.push_back(escaped); break;
            }
            continue;
        }
        if (ch == '"') {
            break;
        }
        out.push_back(ch);
    }
    return out;
}

i64 extract_i64(std::string_view json, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\": ";
    const size_t begin = json.find(needle);
    if (begin == std::string_view::npos) {
        return 0;
    }
    size_t pos = begin + needle.size();
    size_t end = pos;
    while (end < json.size() && (std::isdigit(static_cast<unsigned char>(json[end])) || json[end] == '-')) {
        ++end;
    }
    return end > pos ? std::stoll(std::string(json.substr(pos, end - pos))) : 0;
}

std::vector<std::string> extract_array(std::string_view json, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\": [";
    const size_t begin = json.find(needle);
    if (begin == std::string_view::npos) {
        return {};
    }

    size_t pos = begin + needle.size();
    const size_t end = json.find(']', pos);
    if (end == std::string_view::npos) {
        return {};
    }

    std::vector<std::string> values;
    while (pos < end) {
        pos = json.find('"', pos);
        if (pos == std::string_view::npos || pos >= end) {
            break;
        }
        ++pos;
        std::string value;
        while (pos < end) {
            const char ch = json[pos++];
            if (ch == '\\' && pos < end) {
                value.push_back(json[pos++]);
                continue;
            }
            if (ch == '"') {
                break;
            }
            value.push_back(ch);
        }
        values.push_back(std::move(value));
        pos = json.find(',', pos);
        if (pos == std::string_view::npos || pos >= end) {
            break;
        }
        ++pos;
    }
    return values;
}

bool extract_bool(std::string_view json, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\": ";
    const size_t begin = json.find(needle);
    if (begin == std::string_view::npos) {
        return false;
    }

    const std::string_view value = json.substr(begin + needle.size());
    return value.starts_with("true") || value.starts_with("1");
}

std::string_view normalize_crash_context_key(std::string_view key) {
    if (key.starts_with(kCrashContextPrefix)) {
        return key.substr(kCrashContextPrefix.size());
    }
    return key;
}

std::string default_os_info() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "Unknown OS";
#endif
}

std::string default_cpu_info() {
    return "generic-cpu";
}

} // namespace

std::string CrashReport::to_json() const {
    std::ostringstream out;
    out << "{\n";
    out << "  \"app_version\": \"" << escape_json(app_version) << "\",\n";
    out << "  \"os_info\": \"" << escape_json(os_info) << "\",\n";
    out << "  \"cpu_info\": \"" << escape_json(cpu_info) << "\",\n";
    out << "  \"timestamp\": " << timestamp << ",\n";
    out << "  \"crash_reason\": \"" << escape_json(crash_reason) << "\",\n";
    out << "  \"crash_location\": \"" << escape_json(crash_location) << "\",\n";
    append_json_array(out, "stack_trace", stack_trace);
    out << ",\n";
    out << "  \"active_surface\": \"" << escape_json(active_surface) << "\",\n";
    out << "  \"playing\": " << (playing ? "true" : "false") << ",\n";
    out << "  \"last_action\": \"" << escape_json(last_action) << "\",\n";
    out << "  \"memory_usage\": " << memory_usage << ",\n";
    out << "  \"uptime_seconds\": " << uptime_seconds << ",\n";
    out << "  \"project_name\": \"" << escape_json(project_name) << "\",\n";
    out << "  \"timeline_track_count\": " << timeline_track_count << ",\n";
    out << "  \"effect_count\": " << effect_count << ",\n";
    append_json_array(out, "recent_logs", recent_logs);
    out << "\n}\n";
    return out.str();
}

std::string CrashReport::to_text() const {
    std::ostringstream out;
    out << "HoLa Crash Report\n";
    out << "Version: " << app_version << "\n";
    out << "OS: " << os_info << "\n";
    out << "CPU: " << cpu_info << "\n";
    out << "Reason: " << crash_reason << "\n";
    out << "Location: " << crash_location << "\n";
    out << "Surface: " << active_surface << "\n";
    out << "Playing: " << (playing ? "true" : "false") << "\n";
    out << "Project: " << project_name << "\n";
    out << "Last Action: " << last_action << "\n";
    out << "Stack Trace:\n";
    for (const auto& frame : stack_trace) {
        out << "  - " << frame << "\n";
    }
    return out.str();
}

CrashReport generate_crash_report(std::string_view reason, std::string_view location) {
    CrashReport report;
    report.app_version = "0.1.0";
    report.os_info = default_os_info();
    report.cpu_info = default_cpu_info();
    report.timestamp = static_cast<i64>(std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
    report.crash_reason = std::string(reason);
    report.crash_location = std::string(location);
    report.active_surface = g_crash_context.active_surface;
    report.playing = g_crash_context.playing;
    return report;
}

Result<void> save_crash_report(const CrashReport& report, std::string_view crash_dir) {
    std::error_code ec;
    fs::create_directories(fs::path(crash_dir), ec);
    if (ec) {
        return Status::io_error("Failed to create crash report directory", "diag.crash_report");
    }

    const fs::path file_path = fs::path(crash_dir) / ("crash_" + std::to_string(report.timestamp) + ".json");
    std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return Status::io_error("Failed to open crash report file for writing", "diag.crash_report");
    }
    out << report.to_json();
    if (!out.good()) {
        return Status::io_error("Failed to write crash report file", "diag.crash_report");
    }
    return {};
}

Result<std::vector<CrashReport>> load_crash_reports(std::string_view crash_dir) {
    std::error_code ec;
    if (!fs::exists(fs::path(crash_dir), ec)) {
        return std::vector<CrashReport>{};
    }

    std::vector<fs::path> files;
    for (fs::directory_iterator it(fs::path(crash_dir), fs::directory_options::skip_permission_denied, ec), end;
         it != end;
         it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }
        if (it->is_regular_file(ec) && it->path().extension() == ".json") {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());

    std::vector<CrashReport> reports;
    for (const auto& file_path : files) {
        std::ifstream in(file_path, std::ios::binary);
        if (!in.is_open()) {
            continue;
        }
        std::ostringstream buffer;
        buffer << in.rdbuf();
        const std::string json = buffer.str();

        CrashReport report;
        report.app_version = extract_string(json, "app_version");
        report.os_info = extract_string(json, "os_info");
        report.cpu_info = extract_string(json, "cpu_info");
        report.timestamp = extract_i64(json, "timestamp");
        report.crash_reason = extract_string(json, "crash_reason");
        report.crash_location = extract_string(json, "crash_location");
        report.stack_trace = extract_array(json, "stack_trace");
        report.active_surface = extract_string(json, "active_surface");
        report.playing = extract_bool(json, "playing");
        report.last_action = extract_string(json, "last_action");
        report.memory_usage = extract_i64(json, "memory_usage");
        report.uptime_seconds = extract_i64(json, "uptime_seconds");
        report.project_name = extract_string(json, "project_name");
        report.timeline_track_count = static_cast<i32>(extract_i64(json, "timeline_track_count"));
        report.effect_count = static_cast<i32>(extract_i64(json, "effect_count"));
        report.recent_logs = extract_array(json, "recent_logs");
        reports.push_back(std::move(report));
    }
    return reports;
}

Result<u32> clear_crash_reports(const std::vector<std::string>& report_paths) {
    u32 removed_count = 0;
    for (const auto& report_path : report_paths) {
        if (report_path.empty()) {
            continue;
        }

        std::error_code ec;
        const fs::path path(report_path);
        if (!fs::exists(path, ec)) {
            if (ec) {
                return Status::io_error("Failed to query crash report file: " + report_path,
                                        "diag.crash_report");
            }
            continue;
        }

        if (!fs::remove(path, ec)) {
            if (ec) {
                return Status::io_error("Failed to remove crash report file: " + report_path,
                                        "diag.crash_report");
            }
            continue;
        }
        ++removed_count;
    }
    return removed_count;
}

void install_crash_handlers(std::string_view crash_dir) {
    g_crash_dir = std::string(crash_dir);
    std::error_code ec;
    fs::create_directories(fs::path(g_crash_dir), ec);
}

void set_crash_context_fact(std::string_view key, std::string_view value) {
    const std::string_view normalized = normalize_crash_context_key(key);
    if (normalized == "active_surface") {
        g_crash_context.active_surface = std::string(value);
    } else if (normalized == "playing") {
        g_crash_context.playing = value == "true" || value == "1";
    }
}

void clear_crash_context() {
    g_crash_dir.clear();
    g_crash_context = {};
}

} // namespace hola::diag
