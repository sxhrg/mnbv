/**
 * recent_projects.cpp - RecentProjects full implementation
 *
 * JSON persistence, path validation (Win32), pinning, eviction.
 */

#include "hala/shell/recent_projects.h"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <fstream>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <Windows.h>
#endif

namespace hala::shell {

// ═══════════════════════════════════════════════════════════════════
//  Minimal JSON helpers (no external deps)
// ═══════════════════════════════════════════════════════════════════

namespace {

/// Escape a string for JSON output.
String json_escape(StringView sv) {
    String out;
    out.reserve(sv.size() + 8);
    for (char c : sv) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

/// Skip whitespace in a JSON string starting at pos.
size_t skip_ws(StringView s, size_t pos) {
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' ||
                              s[pos] == '\n' || s[pos] == '\r'))
        ++pos;
    return pos;
}

/// Extract a JSON string value starting at pos (pos should point to the opening '"').
/// Returns the unescaped string and advances pos past the closing '"'.
String extract_json_string(StringView s, size_t& pos) {
    if (pos >= s.size() || s[pos] != '"') return {};
    ++pos; // skip opening quote
    String result;
    while (pos < s.size() && s[pos] != '"') {
        if (s[pos] == '\\' && pos + 1 < s.size()) {
            ++pos;
            switch (s[pos]) {
                case '"':  result += '"';  break;
                case '\\': result += '\\'; break;
                case '/':  result += '/';  break;
                case 'b':  result += '\b'; break;
                case 'f':  result += '\f'; break;
                case 'n':  result += '\n'; break;
                case 'r':  result += '\r'; break;
                case 't':  result += '\t'; break;
                default:   result += s[pos]; break;
            }
        } else {
            result += s[pos];
        }
        ++pos;
    }
    if (pos < s.size()) ++pos; // skip closing quote
    return result;
}

/// Extract a JSON number (integer) starting at pos.
int64_t extract_json_int(StringView s, size_t& pos) {
    size_t start = pos;
    if (pos < s.size() && s[pos] == '-') ++pos;
    while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') ++pos;
    String num_str{s.substr(start, pos - start)};
    if (num_str.empty()) return 0;
    return std::stoll(num_str);
}

/// Extract a JSON boolean starting at pos.
bool extract_json_bool(StringView s, size_t& pos) {
    if (pos + 4 <= s.size() && s.substr(pos, 4) == "true") {
        pos += 4;
        return true;
    }
    if (pos + 5 <= s.size() && s.substr(pos, 5) == "false") {
        pos += 5;
        return false;
    }
    return false;
}

/// Skip a JSON value (string, number, object, array, bool, null) at pos.
void skip_json_value(StringView s, size_t& pos) {
    pos = skip_ws(s, pos);
    if (pos >= s.size()) return;
    if (s[pos] == '"') {
        extract_json_string(s, pos);
    } else if (s[pos] == '{') {
        int depth = 1; ++pos;
        while (pos < s.size() && depth > 0) {
            if (s[pos] == '{') ++depth;
            else if (s[pos] == '}') --depth;
            else if (s[pos] == '"') { extract_json_string(s, pos); continue; }
            ++pos;
        }
    } else if (s[pos] == '[') {
        int depth = 1; ++pos;
        while (pos < s.size() && depth > 0) {
            if (s[pos] == '[') ++depth;
            else if (s[pos] == ']') --depth;
            else if (s[pos] == '"') { extract_json_string(s, pos); continue; }
            ++pos;
        }
    } else {
        // number, bool, null
        while (pos < s.size() && s[pos] != ',' && s[pos] != '}' && s[pos] != ']'
               && s[pos] != ' ' && s[pos] != '\n' && s[pos] != '\r' && s[pos] != '\t')
            ++pos;
    }
}

/// Extract a JSON array of strings starting at pos (pos should point to '[').
std::vector<String> extract_json_string_array(StringView s, size_t& pos) {
    std::vector<String> result;
    if (pos >= s.size() || s[pos] != '[') return result;
    ++pos; // skip '['
    pos = skip_ws(s, pos);
    while (pos < s.size() && s[pos] != ']') {
        pos = skip_ws(s, pos);
        if (s[pos] == '"') {
            result.push_back(extract_json_string(s, pos));
        } else {
            skip_json_value(s, pos);
        }
        pos = skip_ws(s, pos);
        if (pos < s.size() && s[pos] == ',') ++pos;
    }
    if (pos < s.size()) ++pos; // skip ']'
    return result;
}

/// Read an entire file into a string. Returns empty on failure.
String read_file_to_string(const String& path) {
#ifdef _WIN32
    // Convert UTF-8 path to wide string
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return {};
    std::vector<wchar_t> wpath(static_cast<size_t>(wlen));
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen);

    HANDLE hFile = CreateFileW(wpath.data(), GENERIC_READ, FILE_SHARE_READ,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return {};

    LARGE_INTEGER file_size;
    if (!GetFileSizeEx(hFile, &file_size)) {
        CloseHandle(hFile);
        return {};
    }

    String content;
    content.resize(static_cast<size_t>(file_size.QuadPart));

    DWORD bytes_read = 0;
    BOOL ok = ReadFile(hFile, content.data(), static_cast<DWORD>(content.size()),
                       &bytes_read, nullptr);
    CloseHandle(hFile);

    if (!ok || bytes_read != content.size()) {
        content.resize(bytes_read);
    }
    return content;
#else
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return {};
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
#endif
}

/// Write a string to a file. Returns ShellStatus.
ShellStatus write_string_to_file(const String& path, StringView content) {
#ifdef _WIN32
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return ShellStatus::IoError;
    std::vector<wchar_t> wpath(static_cast<size_t>(wlen));
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen);

    HANDLE hFile = CreateFileW(wpath.data(), GENERIC_WRITE, 0,
                               nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return ShellStatus::IoError;

    DWORD written = 0;
    BOOL ok = WriteFile(hFile, content.data(), static_cast<DWORD>(content.size()),
                        &written, nullptr);
    CloseHandle(hFile);

    if (!ok || written != content.size()) return ShellStatus::IoError;
    return ShellStatus::Ok;
#else
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) return ShellStatus::IoError;
    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    return ofs.good() ? ShellStatus::Ok : ShellStatus::IoError;
#endif
}

/// Check if a filesystem path exists.
bool path_exists(const String& path) {
#ifdef _WIN32
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return false;
    std::vector<wchar_t> wpath(static_cast<size_t>(wlen));
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen);
    DWORD attrs = GetFileAttributesW(wpath.data());
    return attrs != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return ::stat(path.c_str(), &st) == 0;
#endif
}

/// Case-insensitive string comparison (for Windows path matching).
bool paths_equal(StringView a, StringView b) {
#ifdef _WIN32
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        // Normalize slashes
        if (ca == '/') ca = '\\';
        if (cb == '/') cb = '\\';
        // Case-insensitive
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
#else
    return a == b;
#endif
}

/// Ensure parent directory of a file path exists.
ShellStatus ensure_parent_directory(const String& file_path) {
    // Find last separator
    size_t sep = file_path.find_last_of("/\\");
    if (sep == String::npos || sep == 0) return ShellStatus::Ok;

    String dir = file_path.substr(0, sep);
    if (path_exists(dir)) return ShellStatus::Ok;

#ifdef _WIN32
    // Recursively create directories
    // Try creating from the root down
    for (size_t i = 0; i < dir.size(); ++i) {
        if (dir[i] == '/' || dir[i] == '\\') {
            String sub = dir.substr(0, i + 1);
            if (sub.size() > 3) { // skip "C:\"
                int wlen = MultiByteToWideChar(CP_UTF8, 0, sub.c_str(), -1, nullptr, 0);
                if (wlen > 0) {
                    std::vector<wchar_t> wsub(static_cast<size_t>(wlen));
                    MultiByteToWideChar(CP_UTF8, 0, sub.c_str(), -1, wsub.data(), wlen);
                    CreateDirectoryW(wsub.data(), nullptr);
                }
            }
        }
    }
    int wlen = MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, nullptr, 0);
    if (wlen > 0) {
        std::vector<wchar_t> wdir(static_cast<size_t>(wlen));
        MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, wdir.data(), wlen);
        CreateDirectoryW(wdir.data(), nullptr);
    }
    return path_exists(dir) ? ShellStatus::Ok : ShellStatus::IoError;
#else
    // POSIX: use mkdir -p equivalent
    for (size_t i = 1; i < dir.size(); ++i) {
        if (dir[i] == '/') {
            dir[i] = '\0';
            ::mkdir(dir.c_str(), 0755);
            dir[i] = '/';
        }
    }
    ::mkdir(dir.c_str(), 0755);
    return path_exists(dir) ? ShellStatus::Ok : ShellStatus::IoError;
#endif
}

} // anonymous namespace

// ═══════════════════════════════════════════════════════════════════
//  RecentProjectEntry
// ═══════════════════════════════════════════════════════════════════

String RecentProjectEntry::to_json() const {
    String j = "{\n";
    j += "  \"project_id\": \""     + json_escape(project_id.to_string()) + "\",\n";
    j += "  \"project_name\": \""   + json_escape(project_name) + "\",\n";
    j += "  \"project_path\": \""   + json_escape(project_path) + "\",\n";
    j += "  \"last_opened_at\": "   + std::to_string(last_opened_at.nanos) + ",\n";
    j += "  \"last_closed_at\": "   + std::to_string(last_closed_at.nanos) + ",\n";
    j += "  \"open_count\": "       + std::to_string(open_count) + ",\n";
    j += "  \"pinned\": "           + String(pinned ? "true" : "false") + ",\n";
    j += "  \"thumbnail_path\": \"" + json_escape(thumbnail_path) + "\",\n";
    j += "  \"tags\": [";
    for (size_t i = 0; i < tags.size(); ++i) {
        if (i > 0) j += ", ";
        j += "\"" + json_escape(tags[i]) + "\"";
    }
    j += "],\n";
    j += "  \"is_valid\": " + String(is_valid ? "true" : "false") + "\n";
    j += "}";
    return j;
}

ShellResult<RecentProjectEntry> RecentProjectEntry::from_json(StringView json) {
    RecentProjectEntry entry;
    size_t pos = 0;

    pos = skip_ws(json, pos);
    if (pos >= json.size() || json[pos] != '{')
        return ShellStatus::Error;

    ++pos; // skip '{'

    while (pos < json.size() && json[pos] != '}') {
        pos = skip_ws(json, pos);
        if (pos >= json.size() || json[pos] == '}') break;

        // Parse key
        String key = extract_json_string(json, pos);
        pos = skip_ws(json, pos);
        if (pos >= json.size() || json[pos] != ':') return ShellStatus::Error;
        ++pos; // skip ':'
        pos = skip_ws(json, pos);

        // Parse value based on key
        if (key == "project_id") {
            String val = extract_json_string(json, pos);
            entry.project_id = UniqueId::from_string(val);
        } else if (key == "project_name") {
            entry.project_name = extract_json_string(json, pos);
        } else if (key == "project_path") {
            entry.project_path = extract_json_string(json, pos);
        } else if (key == "last_opened_at") {
            entry.last_opened_at.nanos = extract_json_int(json, pos);
        } else if (key == "last_closed_at") {
            entry.last_closed_at.nanos = extract_json_int(json, pos);
        } else if (key == "open_count") {
            entry.open_count = static_cast<uint32_t>(extract_json_int(json, pos));
        } else if (key == "pinned") {
            entry.pinned = extract_json_bool(json, pos);
        } else if (key == "thumbnail_path") {
            entry.thumbnail_path = extract_json_string(json, pos);
        } else if (key == "tags") {
            entry.tags = extract_json_string_array(json, pos);
        } else if (key == "is_valid") {
            entry.is_valid = extract_json_bool(json, pos);
        } else {
            skip_json_value(json, pos);
        }

        pos = skip_ws(json, pos);
        if (pos < json.size() && json[pos] == ',') ++pos;
    }

    return entry;
}

// ═══════════════════════════════════════════════════════════════════
//  RecentProjects
// ═══════════════════════════════════════════════════════════════════

RecentProjects::RecentProjects(String storage_path, size_t max_entries)
    : max_entries_(max_entries > 0 ? max_entries : 50)
    , storage_path_(std::move(storage_path))
{}

// ── Mutators ─────────────────────────────────────────────────────

ShellStatus RecentProjects::add_project(RecentProjectEntry entry) {
    if (entry.project_id.is_null())
        return ShellStatus::Error;

    // Check if already exists — update in place
    for (auto& existing : entries_) {
        if (existing.project_id == entry.project_id) {
            existing.project_name   = std::move(entry.project_name);
            existing.project_path   = std::move(entry.project_path);
            existing.last_opened_at = entry.last_opened_at;
            existing.last_closed_at = entry.last_closed_at;
            existing.open_count     = entry.open_count;
            existing.thumbnail_path = std::move(entry.thumbnail_path);
            existing.tags           = std::move(entry.tags);
            existing.is_valid       = entry.is_valid;
            // Preserve pinned status from existing entry
            sort_entries();
            return ShellStatus::Ok;
        }
    }

    entries_.push_back(std::move(entry));
    sort_entries();
    evict_if_needed();
    return ShellStatus::Ok;
}

ShellStatus RecentProjects::remove_project(UniqueId id) {
    auto it = std::find_if(entries_.begin(), entries_.end(),
        [&](const RecentProjectEntry& e) { return e.project_id == id; });
    if (it == entries_.end()) return ShellStatus::NotFound;
    entries_.erase(it);
    return ShellStatus::Ok;
}

ShellStatus RecentProjects::pin_project(UniqueId id) {
    auto it = std::find_if(entries_.begin(), entries_.end(),
        [&](const RecentProjectEntry& e) { return e.project_id == id; });
    if (it == entries_.end()) return ShellStatus::NotFound;
    it->pinned = true;
    sort_entries();
    return ShellStatus::Ok;
}

ShellStatus RecentProjects::unpin_project(UniqueId id) {
    auto it = std::find_if(entries_.begin(), entries_.end(),
        [&](const RecentProjectEntry& e) { return e.project_id == id; });
    if (it == entries_.end()) return ShellStatus::NotFound;
    it->pinned = false;
    sort_entries();
    return ShellStatus::Ok;
}

size_t RecentProjects::clear_invalid() {
    size_t before = entries_.size();
    entries_.erase(
        std::remove_if(entries_.begin(), entries_.end(),
            [](const RecentProjectEntry& e) { return !e.is_valid; }),
        entries_.end());
    return before - entries_.size();
}

void RecentProjects::clear_all() {
    entries_.clear();
}

// ── Queries ──────────────────────────────────────────────────────

const std::vector<RecentProjectEntry>& RecentProjects::get_all() const noexcept {
    return entries_;
}

std::vector<const RecentProjectEntry*> RecentProjects::get_pinned() const {
    std::vector<const RecentProjectEntry*> result;
    for (const auto& e : entries_) {
        if (e.pinned) result.push_back(&e);
    }
    return result;
}

const RecentProjectEntry* RecentProjects::find_by_path(StringView path) const {
    for (const auto& e : entries_) {
        if (paths_equal(e.project_path, path)) return &e;
    }
    return nullptr;
}

const RecentProjectEntry* RecentProjects::find_by_id(UniqueId id) const {
    for (const auto& e : entries_) {
        if (e.project_id == id) return &e;
    }
    return nullptr;
}

size_t RecentProjects::validate_paths() {
    size_t invalid_count = 0;
    for (auto& e : entries_) {
        e.is_valid = path_exists(e.project_path);
        if (!e.is_valid) ++invalid_count;
    }
    return invalid_count;
}

// ── Persistence ──────────────────────────────────────────────────

ShellStatus RecentProjects::save_to_disk() const {
    ShellStatus dir_status = ensure_parent_directory(storage_path_);
    if (dir_status != ShellStatus::Ok) return dir_status;

    String json = to_json();
    return write_string_to_file(storage_path_, json);
}

ShellStatus RecentProjects::load_from_disk() {
    String content = read_file_to_string(storage_path_);
    if (content.empty()) return ShellStatus::NotFound;

    auto result = RecentProjects::from_json(content);
    if (!result.ok()) return result.status();

    entries_     = std::move(result.value().entries_);
    max_entries_ = result.value().max_entries_;
    // Keep our storage_path_ unchanged
    sort_entries();
    return ShellStatus::Ok;
}

String RecentProjects::to_json() const {
    String j = "{\n";
    j += "  \"max_entries\": " + std::to_string(max_entries_) + ",\n";
    j += "  \"entries\": [\n";
    for (size_t i = 0; i < entries_.size(); ++i) {
        // Indent each entry
        String entry_json = entries_[i].to_json();
        // Add indentation to each line
        std::istringstream iss(entry_json);
        String line;
        bool first_line = true;
        while (std::getline(iss, line)) {
            if (!first_line) j += "\n";
            j += "    " + line;
            first_line = false;
        }
        if (i + 1 < entries_.size()) j += ",";
        j += "\n";
    }
    j += "  ]\n";
    j += "}";
    return j;
}

ShellResult<RecentProjects> RecentProjects::from_json(StringView json) {
    size_t pos = 0;
    pos = skip_ws(json, pos);
    if (pos >= json.size() || json[pos] != '{')
        return ShellStatus::Error;
    ++pos;

    size_t max_entries = 50;
    std::vector<RecentProjectEntry> entries;

    while (pos < json.size() && json[pos] != '}') {
        pos = skip_ws(json, pos);
        if (pos >= json.size() || json[pos] == '}') break;

        String key = extract_json_string(json, pos);
        pos = skip_ws(json, pos);
        if (pos >= json.size() || json[pos] != ':') return ShellStatus::Error;
        ++pos;
        pos = skip_ws(json, pos);

        if (key == "max_entries") {
            max_entries = static_cast<size_t>(extract_json_int(json, pos));
        } else if (key == "entries") {
            // Parse array of entry objects
            if (pos >= json.size() || json[pos] != '[') return ShellStatus::Error;
            ++pos; // skip '['
            pos = skip_ws(json, pos);

            while (pos < json.size() && json[pos] != ']') {
                pos = skip_ws(json, pos);
                if (json[pos] == ']') break;

                // Find the extent of this object
                if (json[pos] != '{') return ShellStatus::Error;
                size_t obj_start = pos;
                int depth = 1;
                ++pos;
                while (pos < json.size() && depth > 0) {
                    if (json[pos] == '{') ++depth;
                    else if (json[pos] == '}') --depth;
                    else if (json[pos] == '"') {
                        // Skip string contents to avoid false brace matches
                        ++pos;
                        while (pos < json.size() && json[pos] != '"') {
                            if (json[pos] == '\\') ++pos; // skip escaped char
                            ++pos;
                        }
                    }
                    ++pos;
                }
                StringView obj_sv = json.substr(obj_start, pos - obj_start);
                auto entry_result = RecentProjectEntry::from_json(obj_sv);
                if (entry_result.ok()) {
                    entries.push_back(std::move(entry_result.value()));
                }

                pos = skip_ws(json, pos);
                if (pos < json.size() && json[pos] == ',') ++pos;
            }
            if (pos < json.size()) ++pos; // skip ']'
        } else {
            skip_json_value(json, pos);
        }

        pos = skip_ws(json, pos);
        if (pos < json.size() && json[pos] == ',') ++pos;
    }

    // Construct result with a dummy storage path (caller should set it)
    RecentProjects rp(String{}, max_entries);
    rp.entries_ = std::move(entries);
    rp.sort_entries();
    return rp;
}

// ── Private helpers ──────────────────────────────────────────────

void RecentProjects::sort_entries() {
    std::stable_sort(entries_.begin(), entries_.end(),
        [](const RecentProjectEntry& a, const RecentProjectEntry& b) {
            // Pinned entries come first
            if (a.pinned != b.pinned) return a.pinned;
            // Within same pin group, sort by last_opened_at descending
            return a.last_opened_at.nanos > b.last_opened_at.nanos;
        });
}

void RecentProjects::evict_if_needed() {
    if (entries_.size() <= max_entries_) return;

    // Remove oldest unpinned entries from the back
    // Since entries are sorted (pinned first, then by time desc),
    // unpinned entries are at the end, oldest last.
    while (entries_.size() > max_entries_) {
        // Find the last unpinned entry
        bool found = false;
        for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
            if (!it->pinned) {
                entries_.erase(std::next(it).base());
                found = true;
                break;
            }
        }
        if (!found) break; // All entries are pinned, can't evict
    }
}

} // namespace hala::shell
