/**
 * crash_recovery.cpp - CrashRecoveryManager full implementation
 *
 * Snapshot persistence, unsaved document backup, auto-save thread,
 * clean-shutdown detection. Win32 file I/O with POSIX fallback.
 */

#include "hala/shell/crash_recovery.h"
#include "hala/shell/active_context.h"
#include "hala/shell/workspace_session.h"
#include "hala/shell/panel_layout.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <limits>
#include <sstream>
#include <fstream>
#include <cstdio>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <Windows.h>
#else
#  include <sys/stat.h>
#  include <dirent.h>
#  include <unistd.h>
#endif

namespace hala::shell {

// =================================================================
//  Minimal JSON helpers (internal)
// =================================================================

namespace {

String json_esc(StringView sv) {
    String out;
    out.reserve(sv.size() + 8);
    for (char c : sv) {
        switch (c) {
            case '"':  out.append("\\\""); break;
            case '\\': out.append("\\\\"); break;
            case '\b': out.append("\\b");  break;
            case '\f': out.append("\\f");  break;
            case '\n': out.append("\\n");  break;
            case '\r': out.append("\\r");  break;
            case '\t': out.append("\\t");  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x",
                                  static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

size_t skip_ws(StringView s, size_t p) {
    while (p < s.size() && (s[p]==' '||s[p]=='\t'||s[p]=='\n'||s[p]=='\r')) ++p;
    return p;
}

bool expect_char(StringView s, size_t& p, char ch) {
    p = skip_ws(s, p);
    if (p >= s.size() || s[p] != ch) return false;
    ++p;
    return true;
}

bool parse_json_string(StringView s, size_t& p, String& out) {
    p = skip_ws(s, p);
    if (p >= s.size() || s[p] != '"') return false;
    ++p;
    out.clear();
    while (p < s.size()) {
        char c = s[p++];
        if (c == '"') return true;
        if (c == '\\' && p < s.size()) {
            const char esc = s[p++];
            switch (esc) {
                case '"':  out.push_back('"');  break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/');  break;
                case 'b':  out.push_back('\b'); break;
                case 'f':  out.push_back('\f'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 't':  out.push_back('\t'); break;
                default:   out.push_back(esc);  break;
            }
        } else {
            out.push_back(c);
        }
    }
    return false;
}

bool parse_json_int64(StringView s, size_t& p, int64_t& out) {
    p = skip_ws(s, p);
    if (p >= s.size()) return false;
    const size_t start = p;
    if (s[p] == '-') ++p;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
    if (p == start || (p == start + 1 && s[start] == '-')) return false;
    const auto [ptr, ec] = std::from_chars(s.data() + start, s.data() + p, out);
    return ec == std::errc{} && ptr == s.data() + p;
}

bool parse_json_bool(StringView s, size_t& p, bool& out) {
    p = skip_ws(s, p);
    if (p + 4 <= s.size() && s.substr(p, 4) == "true") {
        out = true;
        p += 4;
        return true;
    }
    if (p + 5 <= s.size() && s.substr(p, 5) == "false") {
        out = false;
        p += 5;
        return true;
    }
    return false;
}

bool skip_json_value(StringView s, size_t& p) {
    p = skip_ws(s, p);
    if (p >= s.size()) return false;
    if (s[p] == '"') {
        String tmp;
        return parse_json_string(s, p, tmp);
    }
    if (s[p] == '{') {
        int depth = 1;
        bool in_string = false;
        ++p;
        while (p < s.size() && depth > 0) {
            const char ch = s[p++];
            if (in_string) {
                if (ch == '\\') {
                    if (p < s.size()) ++p;
                } else if (ch == '"') {
                    in_string = false;
                }
            } else {
                if (ch == '"') in_string = true;
                else if (ch == '{') ++depth;
                else if (ch == '}') --depth;
            }
        }
        return depth == 0;
    }
    if (s[p] == '[') {
        int depth = 1;
        bool in_string = false;
        ++p;
        while (p < s.size() && depth > 0) {
            const char ch = s[p++];
            if (in_string) {
                if (ch == '\\') {
                    if (p < s.size()) ++p;
                } else if (ch == '"') {
                    in_string = false;
                }
            } else {
                if (ch == '"') in_string = true;
                else if (ch == '[') ++depth;
                else if (ch == ']') --depth;
            }
        }
        return depth == 0;
    }

    const size_t start = p;
    while (p < s.size() && s[p] != ',' && s[p] != '}' && s[p] != ']'
           && s[p] != ' ' && s[p] != '\n' && s[p] != '\r' && s[p] != '\t') {
        ++p;
    }
    return p > start;
}

String extract_str(StringView s, size_t& p) {
    if (p >= s.size() || s[p] != '"') return {};
    ++p;
    String r;
    while (p < s.size() && s[p] != '"') {
        if (s[p] == '\\' && p+1 < s.size()) {
            ++p;
            switch (s[p]) {
                case '"':  r += '"';  break;
                case '\\': r += '\\'; break;
                case 'b':  r += '\b'; break;
                case 'f':  r += '\f'; break;
                case 'n':  r += '\n'; break;
                case 'r':  r += '\r'; break;
                case 't':  r += '\t'; break;
                default:   r += s[p]; break;
            }
        } else { r += s[p]; }
        ++p;
    }
    if (p < s.size()) ++p;
    return r;
}

int64_t extract_int(StringView s, size_t& p) {
    size_t st = p;
    if (p < s.size() && s[p] == '-') ++p;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
    String ns{s.substr(st, p - st)};
    if (ns.empty()) return 0;
    return std::stoll(ns);
}

bool extract_bool(StringView s, size_t& p) {
    if (p+4 <= s.size() && s.substr(p,4) == "true")  { p += 4; return true; }
    if (p+5 <= s.size() && s.substr(p,5) == "false") { p += 5; return false; }
    return false;
}

void skip_val(StringView s, size_t& p) {
    p = skip_ws(s, p);
    if (p >= s.size()) return;
    if (s[p] == '"') { extract_str(s, p); return; }
    if (s[p] == '{') {
        int d = 1; ++p;
        while (p < s.size() && d > 0) {
            if (s[p]=='{') ++d; else if (s[p]=='}') --d;
            else if (s[p]=='"') { extract_str(s, p); continue; }
            ++p;
        }
        return;
    }
    if (s[p] == '[') {
        int d = 1; ++p;
        while (p < s.size() && d > 0) {
            if (s[p]=='[') ++d; else if (s[p]==']') --d;
            else if (s[p]=='"') { extract_str(s, p); continue; }
            ++p;
        }
        return;
    }
    while (p < s.size() && s[p]!=',' && s[p]!='}' && s[p]!=']'
           && s[p]!=' ' && s[p]!='\n' && s[p]!='\r' && s[p]!='\t') ++p;
}

String extract_obj(StringView s, size_t& p) {
    if (p >= s.size() || s[p] != '{') return {};
    size_t st = p; int d = 1; ++p;
    while (p < s.size() && d > 0) {
        if (s[p]=='{') ++d; else if (s[p]=='}') --d;
        else if (s[p]=='"') { extract_str(s, p); continue; }
        ++p;
    }
    return String{s.substr(st, p - st)};
}

bool extract_json_object(StringView s, size_t& p, String& out) {
    p = skip_ws(s, p);
    if (p >= s.size() || s[p] != '{') return false;
    const size_t start = p;
    int depth = 0;
    bool in_string = false;
    while (p < s.size()) {
        const char c = s[p];
        if (in_string) {
            if (c == '\\') {
                p += 2;
                continue;
            }
            if (c == '"') in_string = false;
        } else {
            if (c == '"') in_string = true;
            else if (c == '{') ++depth;
            else if (c == '}') {
                --depth;
                if (depth == 0) {
                    ++p;
                    out = String{s.substr(start, p - start)};
                    return true;
                }
            }
        }
        ++p;
    }
    return false;
}

bool extract_embedded_shell_json(
    StringView json,
    StringView field_name,
    String& payload)
{
    size_t pos = 0;
    if (!expect_char(json, pos, '{')) {
        return false;
    }

    while (true) {
        pos = skip_ws(json, pos);
        if (pos >= json.size() || json[pos] == '}') {
            return false;
        }

        String key;
        if (!parse_json_string(json, pos, key) || !expect_char(json, pos, ':')) {
            return false;
        }

        if (key == field_name) {
            payload.clear();
            return parse_json_string(json, pos, payload);
        }

        if (!skip_json_value(json, pos)) {
            return false;
        }

        pos = skip_ws(json, pos);
        if (pos < json.size() && json[pos] == ',') {
            ++pos;
            continue;
        }
    }
}

template <typename T, typename Parser>
bool parse_json_object_array(StringView s, size_t& p, std::vector<T>& out, Parser&& parser) {
    if (!expect_char(s, p, '[')) return false;
    p = skip_ws(s, p);
    if (p < s.size() && s[p] == ']') {
        ++p;
        return true;
    }

    while (true) {
        String object_json;
        if (!extract_json_object(s, p, object_json)) return false;
        auto parsed = parser(object_json);
        if (!parsed.ok()) return false;
        out.push_back(std::move(parsed.value()));

        p = skip_ws(s, p);
        if (p < s.size() && s[p] == ',') {
            ++p;
            continue;
        }
        break;
    }

    return expect_char(s, p, ']');
}

// -- File I/O --

String read_file(const String& path) {
#ifdef _WIN32
    int wl = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wl <= 0) return {};
    std::vector<wchar_t> wp(static_cast<size_t>(wl));
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wp.data(), wl);
    HANDLE h = CreateFileW(wp.data(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz)) { CloseHandle(h); return {}; }
    String c; c.resize(static_cast<size_t>(sz.QuadPart));
    DWORD rd = 0;
    ReadFile(h, c.data(), static_cast<DWORD>(c.size()), &rd, nullptr);
    CloseHandle(h);
    c.resize(rd);
    return c;
#else
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return {};
    std::ostringstream os; os << ifs.rdbuf();
    return os.str();
#endif
}

ShellStatus write_file(const String& path, StringView content) {
#ifdef _WIN32
    int wl = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wl <= 0) return ShellStatus::IoError;
    std::vector<wchar_t> wp(static_cast<size_t>(wl));
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wp.data(), wl);
    HANDLE h = CreateFileW(wp.data(), GENERIC_WRITE, 0,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return ShellStatus::IoError;
    DWORD wr = 0;
    BOOL ok = WriteFile(h, content.data(), static_cast<DWORD>(content.size()), &wr, nullptr);
    CloseHandle(h);
    if (!ok || wr != content.size()) return ShellStatus::IoError;
    return ShellStatus::Ok;
#else
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) return ShellStatus::IoError;
    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    return ofs.good() ? ShellStatus::Ok : ShellStatus::IoError;
#endif
}

bool file_exists(const String& path) {
#ifdef _WIN32
    int wl = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wl <= 0) return false;
    std::vector<wchar_t> wp(static_cast<size_t>(wl));
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wp.data(), wl);
    return GetFileAttributesW(wp.data()) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return ::stat(path.c_str(), &st) == 0;
#endif
}

bool remove_file(const String& path) {
#ifdef _WIN32
    int wl = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wl <= 0) return false;
    std::vector<wchar_t> wp(static_cast<size_t>(wl));
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wp.data(), wl);
    return DeleteFileW(wp.data()) != 0;
#else
    return ::unlink(path.c_str()) == 0;
#endif
}

ShellStatus mkdir_recursive(const String& dir) {
    if (file_exists(dir)) return ShellStatus::Ok;
#ifdef _WIN32
    for (size_t i = 0; i < dir.size(); ++i) {
        if (dir[i] == '/' || dir[i] == '\\') {
            String sub = dir.substr(0, i + 1);
            if (sub.size() > 3) {
                int wl = MultiByteToWideChar(CP_UTF8, 0, sub.c_str(), -1, nullptr, 0);
                if (wl > 0) {
                    std::vector<wchar_t> ws(static_cast<size_t>(wl));
                    MultiByteToWideChar(CP_UTF8, 0, sub.c_str(), -1, ws.data(), wl);
                    CreateDirectoryW(ws.data(), nullptr);
                }
            }
        }
    }
    {
        int wl = MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, nullptr, 0);
        if (wl > 0) {
            std::vector<wchar_t> ws(static_cast<size_t>(wl));
            MultiByteToWideChar(CP_UTF8, 0, dir.c_str(), -1, ws.data(), wl);
            CreateDirectoryW(ws.data(), nullptr);
        }
    }
#else
    String tmp = dir;
    for (size_t i = 1; i < tmp.size(); ++i) {
        if (tmp[i] == '/') { tmp[i] = '\0'; ::mkdir(tmp.c_str(), 0755); tmp[i] = '/'; }
    }
    ::mkdir(tmp.c_str(), 0755);
#endif
    return file_exists(dir) ? ShellStatus::Ok : ShellStatus::IoError;
}

String path_join(const String& a, const String& b) {
    if (a.empty()) return b;
    char last = a.back();
    if (last == '/' || last == '\\') return a + b;
    return a + "/" + b;
}

std::vector<String> list_files(const String& dir, const String& suffix) {
    std::vector<String> res;
#ifdef _WIN32
    String pat = path_join(dir, "*" + suffix);
    int wl = MultiByteToWideChar(CP_UTF8, 0, pat.c_str(), -1, nullptr, 0);
    if (wl <= 0) return res;
    std::vector<wchar_t> wp(static_cast<size_t>(wl));
    MultiByteToWideChar(CP_UTF8, 0, pat.c_str(), -1, wp.data(), wl);
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(wp.data(), &fd);
    if (hf == INVALID_HANDLE_VALUE) return res;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            int len = WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1,
                                          nullptr, 0, nullptr, nullptr);
            if (len > 0) {
                String nm(static_cast<size_t>(len - 1), '\0');
                WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1,
                                    nm.data(), len, nullptr, nullptr);
                res.push_back(std::move(nm));
            }
        }
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
#else
    DIR* d = opendir(dir.c_str());
    if (!d) return res;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        String nm = ent->d_name;
        if (nm.size() >= suffix.size() &&
            nm.compare(nm.size()-suffix.size(), suffix.size(), suffix) == 0)
            res.push_back(std::move(nm));
    }
    closedir(d);
#endif
    return res;
}

ShellStatus clear_clean_shutdown_marker(const String& recovery_dir) {
    const String marker_path = path_join(recovery_dir, ".clean_shutdown");
    if (!file_exists(marker_path)) {
        return ShellStatus::Ok;
    }
    return remove_file(marker_path) ? ShellStatus::Ok : ShellStatus::IoError;
}

bool is_valid_document_state(const DocumentState& document) {
    return DocumentState::from_json(document.to_json()).ok();
}

bool is_valid_unsaved_change(const UnsavedChange& change) {
    return UnsavedChange::from_json(change.to_json()).ok();
}

ShellResult<CrashRecoverySnapshot> normalize_snapshot_for_persistence(
    const CrashRecoverySnapshot& snapshot)
{
    if (snapshot.snapshot_id.is_null() || snapshot.created_at.nanos < 0) {
        return ShellStatus::Error;
    }

    CrashRecoverySnapshot normalized = snapshot;
    if (normalized.active_context_json.empty()) {
        normalized.active_context_json = ActiveContext{}.to_json();
    }

    if (!WorkspaceSession::from_json(normalized.session_state_json).ok()) {
        return ShellStatus::Error;
    }
    if (!PanelLayout::from_json(normalized.layout_state_json).ok()) {
        return ShellStatus::Error;
    }
    if (!ActiveContext::from_json(normalized.active_context_json).ok()) {
        return ShellStatus::Error;
    }

    for (const auto& document : normalized.open_documents) {
        if (!is_valid_document_state(document)) {
            return ShellStatus::Error;
        }
    }
    for (const auto& change : normalized.unsaved_changes) {
        if (!is_valid_unsaved_change(change)) {
            return ShellStatus::Error;
        }
    }

    return normalized;
}

} // anonymous namespace

// =================================================================
//  DocumentState
// =================================================================

String DocumentState::to_json() const {
    String j = "{";
    j += "\"document_id\":\"" + json_esc(document_id.to_string()) + "\"";
    j += ",\"file_path\":\"" + json_esc(file_path) + "\"";
    j += ",\"cursor_line\":" + std::to_string(cursor_line);
    j += ",\"cursor_column\":" + std::to_string(cursor_column);
    j += ",\"scroll_position\":" + std::to_string(scroll_position);
    j += ",\"is_modified\":" + String(is_modified ? "true" : "false");
    j += "}";
    return j;
}

ShellResult<DocumentState> DocumentState::from_json(StringView json) {
    DocumentState ds;
    size_t p = 0;
    if (!expect_char(json, p, '{')) return ShellStatus::Error;

    bool got_document_id = false;
    bool got_file_path = false;
    bool got_cursor_line = false;
    bool got_cursor_column = false;
    bool got_scroll_position = false;
    bool got_is_modified = false;

    while (true) {
        p = skip_ws(json, p);
        if (p >= json.size()) return ShellStatus::Error;
        if (json[p] == '}') {
            ++p;
            break;
        }

        String key;
        if (!parse_json_string(json, p, key)) return ShellStatus::Error;
        if (!expect_char(json, p, ':')) return ShellStatus::Error;

        if (key == "document_id") {
            String id;
            if (!parse_json_string(json, p, id)) return ShellStatus::Error;
            ds.document_id = UniqueId::from_string(id);
            if (ds.document_id.is_null()) return ShellStatus::Error;
            got_document_id = true;
        } else if (key == "file_path") {
            if (!parse_json_string(json, p, ds.file_path)) return ShellStatus::Error;
            got_file_path = true;
        } else if (key == "cursor_line") {
            int64_t value = 0;
            if (!parse_json_int64(json, p, value) ||
                value < 0 ||
                value > std::numeric_limits<int32_t>::max()) {
                return ShellStatus::Error;
            }
            ds.cursor_line = static_cast<int32_t>(value);
            got_cursor_line = true;
        } else if (key == "cursor_column") {
            int64_t value = 0;
            if (!parse_json_int64(json, p, value) ||
                value < 0 ||
                value > std::numeric_limits<int32_t>::max()) {
                return ShellStatus::Error;
            }
            ds.cursor_column = static_cast<int32_t>(value);
            got_cursor_column = true;
        } else if (key == "scroll_position") {
            int64_t value = 0;
            if (!parse_json_int64(json, p, value) ||
                value < 0 ||
                value > std::numeric_limits<int32_t>::max()) {
                return ShellStatus::Error;
            }
            ds.scroll_position = static_cast<int32_t>(value);
            got_scroll_position = true;
        } else if (key == "is_modified") {
            if (!parse_json_bool(json, p, ds.is_modified)) return ShellStatus::Error;
            got_is_modified = true;
        } else {
            if (!skip_json_value(json, p)) return ShellStatus::Error;
        }

        p = skip_ws(json, p);
        if (p < json.size() && json[p] == ',') ++p;
    }

    p = skip_ws(json, p);
    if (p != json.size()) return ShellStatus::Error;
    if (!got_document_id || !got_file_path || !got_cursor_line ||
        !got_cursor_column || !got_scroll_position || !got_is_modified) {
        return ShellStatus::Error;
    }

    return ds;
}

// =================================================================
//  UnsavedChange
// =================================================================

String UnsavedChange::to_json() const {
    String j = "{";
    j += "\"document_id\":\"" + json_esc(document_id.to_string()) + "\"";
    j += ",\"change_type\":" + std::to_string(static_cast<uint32_t>(change_type));
    j += ",\"description\":\"" + json_esc(description) + "\"";
    j += ",\"backup_path\":\"" + json_esc(backup_path) + "\"";
    j += "}";
    return j;
}

ShellResult<UnsavedChange> UnsavedChange::from_json(StringView json) {
    UnsavedChange uc;
    size_t p = 0;
    if (!expect_char(json, p, '{')) return ShellStatus::Error;

    bool got_document_id = false;
    bool got_change_type = false;
    bool got_description = false;
    bool got_backup_path = false;

    while (true) {
        p = skip_ws(json, p);
        if (p >= json.size()) return ShellStatus::Error;
        if (json[p] == '}') {
            ++p;
            break;
        }

        String key;
        if (!parse_json_string(json, p, key)) return ShellStatus::Error;
        if (!expect_char(json, p, ':')) return ShellStatus::Error;

        if (key == "document_id") {
            String id;
            if (!parse_json_string(json, p, id)) return ShellStatus::Error;
            uc.document_id = UniqueId::from_string(id);
            if (uc.document_id.is_null()) return ShellStatus::Error;
            got_document_id = true;
        } else if (key == "change_type") {
            int64_t value = 0;
            if (!parse_json_int64(json, p, value) || value < 0 || value > 3) {
                return ShellStatus::Error;
            }
            uc.change_type = static_cast<ChangeType>(value);
            got_change_type = true;
        } else if (key == "description") {
            if (!parse_json_string(json, p, uc.description)) return ShellStatus::Error;
            got_description = true;
        } else if (key == "backup_path") {
            if (!parse_json_string(json, p, uc.backup_path)) return ShellStatus::Error;
            got_backup_path = true;
        } else {
            if (!skip_json_value(json, p)) return ShellStatus::Error;
        }

        p = skip_ws(json, p);
        if (p < json.size() && json[p] == ',') ++p;
    }

    p = skip_ws(json, p);
    if (p != json.size()) return ShellStatus::Error;
    if (!got_document_id || !got_change_type || !got_description || !got_backup_path) {
        return ShellStatus::Error;
    }

    return uc;
}

// =================================================================
//  CrashRecoverySnapshot
// =================================================================

String CrashRecoverySnapshot::to_json() const {
    String j = "{\n";
    j += "  \"snapshot_id\":\"" + json_esc(snapshot_id.to_string()) + "\",\n";
    j += "  \"created_at\":" + std::to_string(created_at.nanos) + ",\n";
    j += "  \"session_state_json\":\"" + json_esc(session_state_json) + "\",\n";
    j += "  \"layout_state_json\":\"" + json_esc(layout_state_json) + "\",\n";
    j += "  \"active_context_json\":\"" + json_esc(active_context_json) + "\",\n";

    j += "  \"open_documents\":[";
    for (size_t i = 0; i < open_documents.size(); ++i) {
        if (i > 0) j += ",";
        j += open_documents[i].to_json();
    }
    j += "],\n";

    j += "  \"unsaved_changes\":[";
    for (size_t i = 0; i < unsaved_changes.size(); ++i) {
        if (i > 0) j += ",";
        j += unsaved_changes[i].to_json();
    }
    j += "]\n";
    j += "}";
    return j;
}

ShellResult<CrashRecoverySnapshot> CrashRecoverySnapshot::from_json(StringView json) {
    String embedded_payload;
    if (extract_embedded_shell_json(json, "crash_recovery_snapshot_json", embedded_payload)) {
        return CrashRecoverySnapshot::from_json(embedded_payload);
    }

    CrashRecoverySnapshot snap;
    size_t p = 0;
    if (!expect_char(json, p, '{')) return ShellStatus::Error;

    bool got_snapshot_id = false;
    bool got_created_at = false;
    bool got_session_state = false;
    bool got_layout_state = false;
    bool got_active_context = false;
    bool got_open_documents = false;
    bool got_unsaved_changes = false;

    while (true) {
        p = skip_ws(json, p);
        if (p >= json.size()) return ShellStatus::Error;
        if (json[p] == '}') {
            ++p;
            break;
        }

        String key;
        if (!parse_json_string(json, p, key)) return ShellStatus::Error;
        if (!expect_char(json, p, ':')) return ShellStatus::Error;

        if (key == "snapshot_id") {
            String id;
            if (!parse_json_string(json, p, id)) return ShellStatus::Error;
            snap.snapshot_id = UniqueId::from_string(id);
            if (snap.snapshot_id.is_null()) return ShellStatus::Error;
            got_snapshot_id = true;
        } else if (key == "created_at") {
            if (!parse_json_int64(json, p, snap.created_at.nanos)) return ShellStatus::Error;
            got_created_at = true;
        } else if (key == "session_state_json") {
            if (!parse_json_string(json, p, snap.session_state_json)) return ShellStatus::Error;
            got_session_state = true;
        } else if (key == "layout_state_json") {
            if (!parse_json_string(json, p, snap.layout_state_json)) return ShellStatus::Error;
            got_layout_state = true;
        } else if (key == "active_context_json") {
            if (!parse_json_string(json, p, snap.active_context_json)) return ShellStatus::Error;
            got_active_context = true;
        } else if (key == "open_documents") {
            snap.open_documents.clear();
            if (!parse_json_object_array(
                    json,
                    p,
                    snap.open_documents,
                    [](StringView object_json) { return DocumentState::from_json(object_json); })) {
                return ShellStatus::Error;
            }
            got_open_documents = true;
        } else if (key == "unsaved_changes") {
            snap.unsaved_changes.clear();
            if (!parse_json_object_array(
                    json,
                    p,
                    snap.unsaved_changes,
                    [](StringView object_json) { return UnsavedChange::from_json(object_json); })) {
                return ShellStatus::Error;
            }
            got_unsaved_changes = true;
        } else {
            if (!skip_json_value(json, p)) return ShellStatus::Error;
        }

        p = skip_ws(json, p);
        if (p < json.size() && json[p] == ',') ++p;
    }

    p = skip_ws(json, p);
    if (p != json.size()) return ShellStatus::Error;
    if (!got_snapshot_id || !got_created_at || !got_session_state ||
        !got_layout_state || !got_active_context || !got_open_documents ||
        !got_unsaved_changes) {
        return ShellStatus::Error;
    }
    if (!WorkspaceSession::from_json(snap.session_state_json).ok()) return ShellStatus::Error;
    if (!PanelLayout::from_json(snap.layout_state_json).ok()) return ShellStatus::Error;
    if (!ActiveContext::from_json(snap.active_context_json).ok()) return ShellStatus::Error;

    return snap;
}

// =================================================================
//  CrashRecoveryManager
// =================================================================

CrashRecoveryManager::CrashRecoveryManager(String recovery_dir,
                                             uint32_t auto_save_interval_ms,
                                             size_t max_snapshots)
    : recovery_dir_(std::move(recovery_dir))
    , auto_save_interval_ms_(auto_save_interval_ms)
    , max_snapshots_(max_snapshots > 0 ? max_snapshots : 5)
{}

CrashRecoveryManager::~CrashRecoveryManager() {
    const ShellStatus stop_status = stop_auto_save();
    (void)stop_status;
}

// -- Snapshot lifecycle --

ShellResult<UniqueId> CrashRecoveryManager::create_snapshot(
    const WorkspaceSession& session,
    const PanelLayout& layout,
    std::vector<DocumentState> open_documents,
    std::vector<UnsavedChange> unsaved_changes,
    String active_context_json)
{
    CrashRecoverySnapshot snap;
    snap.snapshot_id = generate_unique_id();
    snap.created_at = current_timestamp();
    snap.session_state_json = session.to_json();
    snap.layout_state_json = layout.to_json();
    snap.open_documents = std::move(open_documents);
    snap.unsaved_changes = std::move(unsaved_changes);
    snap.active_context_json = std::move(active_context_json);

    ShellStatus st = save_snapshot_to_disk(snap);
    if (st != ShellStatus::Ok) return st;

    cleanup_old_snapshots();
    return snap.snapshot_id;
}

ShellResult<CrashRecoverySnapshot> CrashRecoveryManager::get_latest_snapshot() const {
    std::lock_guard<std::mutex> lock(data_mutex_);
    auto ids = list_snapshot_ids_on_disk();
    if (ids.empty()) return ShellStatus::NotFound;

    // Load all and find newest
    CrashRecoverySnapshot newest;
    bool found = false;
    for (const auto& id : ids) {
        String content = read_file(snapshot_path(id));
        if (content.empty()) continue;
        auto r = CrashRecoverySnapshot::from_json(content);
        if (!r.ok()) continue;
        if (!found || r.value().created_at.nanos > newest.created_at.nanos) {
            newest = std::move(r.value());
            found = true;
        }
    }
    if (!found) return ShellStatus::NotFound;
    return newest;
}

std::vector<CrashRecoverySnapshot> CrashRecoveryManager::get_all_snapshots() const {
    std::lock_guard<std::mutex> lock(data_mutex_);
    std::vector<CrashRecoverySnapshot> result;
    auto ids = list_snapshot_ids_on_disk();
    for (const auto& id : ids) {
        String content = read_file(snapshot_path(id));
        if (content.empty()) continue;
        auto r = CrashRecoverySnapshot::from_json(content);
        if (r.ok()) result.push_back(std::move(r.value()));
    }
    // Sort newest first
    std::sort(result.begin(), result.end(),
        [](const CrashRecoverySnapshot& a, const CrashRecoverySnapshot& b) {
            return a.created_at.nanos > b.created_at.nanos;
        });
    return result;
}

ShellStatus CrashRecoveryManager::delete_snapshot(UniqueId snapshot_id) {
    std::lock_guard<std::mutex> lock(data_mutex_);
    String path = snapshot_path(snapshot_id);
    if (!file_exists(path)) return ShellStatus::NotFound;

    std::vector<String> backup_paths;
    String content = read_file(path);
    if (!content.empty()) {
        auto snapshot_result = CrashRecoverySnapshot::from_json(content);
        if (snapshot_result.ok()) {
            for (const auto& change : snapshot_result.value().unsaved_changes) {
                if (!change.backup_path.empty()) {
                    backup_paths.push_back(change.backup_path);
                }
            }
        }
    }

    bool backup_cleanup_failed = false;
    for (const auto& backup_path : backup_paths) {
        if (file_exists(backup_path) && !remove_file(backup_path)) {
            backup_cleanup_failed = true;
        }
    }

    if (!remove_file(path)) return ShellStatus::IoError;
    return backup_cleanup_failed ? ShellStatus::IoError : ShellStatus::Ok;
}

size_t CrashRecoveryManager::cleanup_old_snapshots() {
    auto all = get_all_snapshots(); // already sorted newest first
    size_t removed = 0;
    while (all.size() > max_snapshots_) {
        auto& oldest = all.back();
        String path = snapshot_path(oldest.snapshot_id);
        remove_file(path);
        // Also remove associated backup files
        for (const auto& uc : oldest.unsaved_changes) {
            if (!uc.backup_path.empty()) remove_file(uc.backup_path);
        }
        all.pop_back();
        ++removed;
    }
    return removed;
}

bool CrashRecoveryManager::has_recovery_data() const {
    std::lock_guard<std::mutex> lock(data_mutex_);
    auto ids = list_snapshot_ids_on_disk();
    return !ids.empty();
}

// -- Disk I/O --

ShellStatus CrashRecoveryManager::save_snapshot_to_disk(
    const CrashRecoverySnapshot& snapshot) const
{
    auto normalized_snapshot = normalize_snapshot_for_persistence(snapshot);
    if (!normalized_snapshot.ok()) {
        return normalized_snapshot.status();
    }

    ShellStatus st = mkdir_recursive(recovery_dir_);
    if (st != ShellStatus::Ok) return st;

    st = clear_clean_shutdown_marker(recovery_dir_);
    if (st != ShellStatus::Ok) return st;

    const CrashRecoverySnapshot& persisted_snapshot = normalized_snapshot.value();
    String path = snapshot_path(persisted_snapshot.snapshot_id);
    String json = persisted_snapshot.to_json();
    return write_file(path, json);
}

ShellResult<CrashRecoverySnapshot> CrashRecoveryManager::load_snapshot_from_disk(
    UniqueId snapshot_id) const
{
    String path = snapshot_path(snapshot_id);
    String content = read_file(path);
    if (content.empty()) return ShellStatus::NotFound;
    return CrashRecoverySnapshot::from_json(content);
}

// -- Unsaved document backup --

ShellStatus CrashRecoveryManager::backup_unsaved_document(
    UniqueId doc_id, StringView content)
{
    if (doc_id.is_null()) {
        return ShellStatus::InvalidState;
    }

    String backup_dir = path_join(recovery_dir_, "backups");
    ShellStatus st = mkdir_recursive(backup_dir);
    if (st != ShellStatus::Ok) return st;

    st = clear_clean_shutdown_marker(recovery_dir_);
    if (st != ShellStatus::Ok) return st;

    String path = backup_path(doc_id);
    return write_file(path, content);
}

ShellResult<String> CrashRecoveryManager::get_backup_content(UniqueId doc_id) const {
    String path = backup_path(doc_id);
    String content = read_file(path);
    if (content.empty() && !file_exists(path)) return ShellStatus::NotFound;
    return content;
}

// -- Auto-save --

ShellStatus CrashRecoveryManager::start_auto_save(SnapshotProvider provider) {
    if (running_.load()) return ShellStatus::Ok; // already running

    if (!provider) return ShellStatus::Error;

    ShellStatus st = clear_clean_shutdown_marker(recovery_dir_);
    if (st != ShellStatus::Ok) return st;

    snapshot_provider_ = std::move(provider);
    running_.store(true);

    auto_save_thread_ = std::thread([this]() { auto_save_loop(); });
    return ShellStatus::Ok;
}

ShellStatus CrashRecoveryManager::stop_auto_save() {
    if (!running_.load()) return ShellStatus::Ok;

    running_.store(false);
    cv_.notify_all();

    if (auto_save_thread_.joinable()) {
        auto_save_thread_.join();
    }
    return ShellStatus::Ok;
}

void CrashRecoveryManager::auto_save_loop() {
    while (running_.load()) {
        {
            std::unique_lock<std::mutex> lock(cv_mutex_);
            cv_.wait_for(lock,
                std::chrono::milliseconds(auto_save_interval_ms_),
                [this]() { return !running_.load(); });
        }

        if (!running_.load()) break;

        // Obtain snapshot from provider and save
        if (snapshot_provider_) {
            CrashRecoverySnapshot snap = snapshot_provider_();
            if (snap.snapshot_id.is_null()) {
                snap.snapshot_id = generate_unique_id();
            }
            if (snap.created_at.nanos == 0) {
                snap.created_at = current_timestamp();
            }
            const ShellStatus save_status = save_snapshot_to_disk(snap);
            if (save_status == ShellStatus::Ok) {
                cleanup_old_snapshots();
            }
        }
    }
}

// -- Clean shutdown bookkeeping --

ShellStatus CrashRecoveryManager::mark_clean_shutdown() {
    ShellStatus st = mkdir_recursive(recovery_dir_);
    if (st != ShellStatus::Ok) return st;

    String marker = clean_shutdown_marker_path();
    return write_file(marker, "clean");
}

bool CrashRecoveryManager::was_clean_shutdown() const {
    return file_exists(clean_shutdown_marker_path());
}

// -- Private helpers --

String CrashRecoveryManager::snapshot_path(UniqueId id) const {
    return path_join(recovery_dir_, "snapshot_" + id.to_string() + ".json");
}

String CrashRecoveryManager::backup_path(UniqueId doc_id) const {
    return path_join(path_join(recovery_dir_, "backups"),
                     "doc_" + doc_id.to_string() + ".bak");
}

String CrashRecoveryManager::clean_shutdown_marker_path() const {
    return path_join(recovery_dir_, ".clean_shutdown");
}

ShellStatus CrashRecoveryManager::ensure_directory(const String& path) {
    return mkdir_recursive(path);
}

std::vector<UniqueId> CrashRecoveryManager::list_snapshot_ids_on_disk() const {
    std::vector<UniqueId> ids;
    auto files = list_files(recovery_dir_, ".json");
    for (const auto& fname : files) {
        // Expected format: snapshot_<uuid>.json
        const String prefix = "snapshot_";
        const String suffix = ".json";
        if (fname.size() > prefix.size() + suffix.size() &&
            fname.compare(0, prefix.size(), prefix) == 0 &&
            fname.compare(fname.size()-suffix.size(), suffix.size(), suffix) == 0)
        {
            String uuid_str = fname.substr(prefix.size(),
                fname.size() - prefix.size() - suffix.size());
            UniqueId id = UniqueId::from_string(uuid_str);
            if (!id.is_null()) {
                ids.push_back(id);
            }
        }
    }
    return ids;
}

} // namespace hala::shell
