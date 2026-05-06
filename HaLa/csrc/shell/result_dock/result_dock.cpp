/**
 * result_dock.cpp - ResultDock implementation
 *
 * Full result management with LRU eviction, pinning, capacity
 * enforcement, and hand-rolled JSON serialization (no external deps).
 */

#include "hala/shell/result_dock.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <sstream>

namespace hala::shell {

// ── ResultType string round-trip ─────────────────────────────────

ResultType result_type_from_string(StringView sv) noexcept {
    if (sv == "Scalar")  return ResultType::Scalar;
    if (sv == "Array")   return ResultType::Array;
    if (sv == "Table")   return ResultType::Table;
    if (sv == "Plot")    return ResultType::Plot;
    if (sv == "Image")   return ResultType::Image;
    if (sv == "Model3D") return ResultType::Model3D;
    if (sv == "Report")  return ResultType::Report;
    if (sv == "Log")     return ResultType::Log;
    return ResultType::Custom;
}

// ── JSON helpers (internal) ──────────────────────────────────────

namespace {

String json_escape(StringView sv) {
    String out;
    out.reserve(sv.size() + 2);
    out.push_back('"');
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
                    out.push_back(c);
                }
                break;
        }
    }
    out.push_back('"');
    return out;
}

void skip_ws(StringView sv, size_t& pos) {
    while (pos < sv.size() && (sv[pos] == ' ' || sv[pos] == '\t' ||
                                sv[pos] == '\n' || sv[pos] == '\r')) {
        ++pos;
    }
}

bool expect_char(StringView sv, size_t& pos, char ch) {
    skip_ws(sv, pos);
    if (pos >= sv.size() || sv[pos] != ch) return false;
    ++pos;
    return true;
}

bool parse_json_string(StringView sv, size_t& pos, String& out) {
    skip_ws(sv, pos);
    if (pos >= sv.size() || sv[pos] != '"') return false;
    ++pos;
    out.clear();
    while (pos < sv.size()) {
        char c = sv[pos++];
        if (c == '"') return true;
        if (c == '\\' && pos < sv.size()) {
            char esc = sv[pos++];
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

bool parse_json_int64(StringView sv, size_t& pos, int64_t& out) {
    skip_ws(sv, pos);
    if (pos >= sv.size()) return false;
    size_t start = pos;
    if (sv[pos] == '-') ++pos;
    while (pos < sv.size() && sv[pos] >= '0' && sv[pos] <= '9') ++pos;
    if (pos == start) return false;
    auto [ptr, ec] = std::from_chars(sv.data() + start, sv.data() + pos, out);
    return ec == std::errc{};
}

bool parse_json_uint64(StringView sv, size_t& pos, uint64_t& out) {
    skip_ws(sv, pos);
    if (pos >= sv.size()) return false;
    size_t start = pos;
    while (pos < sv.size() && sv[pos] >= '0' && sv[pos] <= '9') ++pos;
    if (pos == start) return false;
    auto [ptr, ec] = std::from_chars(sv.data() + start, sv.data() + pos, out);
    return ec == std::errc{};
}

bool parse_json_bool(StringView sv, size_t& pos, bool& out) {
    skip_ws(sv, pos);
    if (sv.substr(pos, 4) == "true")  { out = true;  pos += 4; return true; }
    if (sv.substr(pos, 5) == "false") { out = false; pos += 5; return true; }
    return false;
}

bool skip_json_value(StringView sv, size_t& pos) {
    skip_ws(sv, pos);
    if (pos >= sv.size()) return false;
    char c = sv[pos];
    if (c == '"') {
        String tmp;
        return parse_json_string(sv, pos, tmp);
    }
    if (c == '{') {
        ++pos;
        int depth = 1;
        bool in_str = false;
        while (pos < sv.size() && depth > 0) {
            char ch = sv[pos++];
            if (in_str) { if (ch == '\\') ++pos; else if (ch == '"') in_str = false; }
            else { if (ch == '"') in_str = true; else if (ch == '{') ++depth; else if (ch == '}') --depth; }
        }
        return depth == 0;
    }
    if (c == '[') {
        ++pos;
        int depth = 1;
        bool in_str = false;
        while (pos < sv.size() && depth > 0) {
            char ch = sv[pos++];
            if (in_str) { if (ch == '\\') ++pos; else if (ch == '"') in_str = false; }
            else { if (ch == '"') in_str = true; else if (ch == '[') ++depth; else if (ch == ']') --depth; }
        }
        return depth == 0;
    }
    while (pos < sv.size() && sv[pos] != ',' && sv[pos] != '}' && sv[pos] != ']'
           && sv[pos] != ' ' && sv[pos] != '\n' && sv[pos] != '\r' && sv[pos] != '\t') {
        ++pos;
    }
    return true;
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
        skip_ws(json, pos);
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

        skip_ws(json, pos);
        if (pos < json.size() && json[pos] == ',') {
            ++pos;
            continue;
        }
    }
}

/// Parse a JSON object as unordered_map<String,String>.
bool parse_string_map(StringView sv, size_t& pos,
                      std::unordered_map<String, String>& out) {
    if (!expect_char(sv, pos, '{')) return false;
    skip_ws(sv, pos);
    if (pos < sv.size() && sv[pos] == '}') { ++pos; return true; }

    while (true) {
        String key, val;
        if (!parse_json_string(sv, pos, key)) return false;
        if (!expect_char(sv, pos, ':')) return false;
        if (!parse_json_string(sv, pos, val)) return false;
        out[std::move(key)] = std::move(val);
        skip_ws(sv, pos);
        if (pos < sv.size() && sv[pos] == ',') { ++pos; continue; }
        break;
    }
    return expect_char(sv, pos, '}');
}

String string_map_to_json(const std::unordered_map<String, String>& m) {
    std::ostringstream os;
    os << '{';
    bool first = true;
    for (const auto& [k, v] : m) {
        if (!first) os << ',';
        first = false;
        os << json_escape(k) << ':' << json_escape(v);
    }
    os << '}';
    return os.str();
}

String result_entry_to_json(const ResultEntry& e) {
    std::ostringstream os;
    os << "{\"result_id\":" << json_escape(e.result_id.to_string())
       << ",\"source_task_id\":" << json_escape(e.source_task_id.to_string())
       << ",\"result_type\":" << json_escape(result_type_to_string(e.result_type))
       << ",\"title\":" << json_escape(e.title)
       << ",\"summary\":" << json_escape(e.summary)
       << ",\"created_at\":" << e.created_at.nanos
       << ",\"pinned\":" << (e.pinned ? "true" : "false")
       << ",\"data_size_bytes\":" << e.data_size_bytes
       << ",\"metadata\":" << string_map_to_json(e.metadata)
       << "}";
    return os.str();
}

bool parse_result_entry(StringView sv, size_t& pos, ResultEntry& entry) {
    if (!expect_char(sv, pos, '{')) return false;
    skip_ws(sv, pos);
    if (pos < sv.size() && sv[pos] == '}') { ++pos; return true; }

    bool got_result_id = false;
    bool got_source_task_id = false;
    bool got_result_type = false;
    bool got_title = false;
    bool got_summary = false;
    bool got_created_at = false;
    bool got_pinned = false;
    bool got_data_size_bytes = false;
    bool got_metadata = false;

    while (true) {
        String key;
        if (!parse_json_string(sv, pos, key)) return false;
        if (!expect_char(sv, pos, ':')) return false;

        if (key == "result_id") {
            String val;
            if (!parse_json_string(sv, pos, val)) return false;
            entry.result_id = UniqueId::from_string(val);
            if (entry.result_id.is_null()) return false;
            got_result_id = true;
        } else if (key == "source_task_id") {
            String val;
            if (!parse_json_string(sv, pos, val)) return false;
            entry.source_task_id = UniqueId::from_string(val);
            if (entry.source_task_id.is_null()) return false;
            got_source_task_id = true;
        } else if (key == "result_type") {
            String val;
            if (!parse_json_string(sv, pos, val)) return false;
            entry.result_type = result_type_from_string(val);
            if (entry.result_type == ResultType::Custom && val != "Custom") return false;
            got_result_type = true;
        } else if (key == "title") {
            if (!parse_json_string(sv, pos, entry.title)) return false;
            got_title = true;
        } else if (key == "summary") {
            if (!parse_json_string(sv, pos, entry.summary)) return false;
            got_summary = true;
        } else if (key == "created_at") {
            int64_t n = 0;
            if (!parse_json_int64(sv, pos, n)) return false;
            if (n < 0) return false;
            entry.created_at.nanos = n;
            got_created_at = true;
        } else if (key == "pinned") {
            if (!parse_json_bool(sv, pos, entry.pinned)) return false;
            got_pinned = true;
        } else if (key == "data_size_bytes") {
            uint64_t n = 0;
            if (!parse_json_uint64(sv, pos, n)) return false;
            entry.data_size_bytes = static_cast<size_t>(n);
            got_data_size_bytes = true;
        } else if (key == "metadata") {
            if (!parse_string_map(sv, pos, entry.metadata)) return false;
            got_metadata = true;
        } else {
            if (!skip_json_value(sv, pos)) return false;
        }

        skip_ws(sv, pos);
        if (pos < sv.size() && sv[pos] == ',') { ++pos; continue; }
        break;
    }
    return expect_char(sv, pos, '}') &&
           got_result_id &&
           got_source_task_id &&
           got_result_type &&
           got_title &&
           got_summary &&
           got_created_at &&
           got_pinned &&
           got_data_size_bytes &&
           got_metadata;
}

bool parse_result_entry_array(StringView sv, size_t& pos,
                              std::vector<ResultEntry>& out) {
    if (!expect_char(sv, pos, '[')) return false;
    skip_ws(sv, pos);
    if (pos < sv.size() && sv[pos] == ']') { ++pos; return true; }

    while (true) {
        ResultEntry entry;
        if (!parse_result_entry(sv, pos, entry)) return false;
        out.push_back(std::move(entry));
        skip_ws(sv, pos);
        if (pos < sv.size() && sv[pos] == ',') { ++pos; continue; }
        break;
    }
    return expect_char(sv, pos, ']');
}

} // anonymous namespace

// ── ResultDock construction ──────────────────────────────────────

ResultDock::ResultDock()
    : dock_id_(generate_unique_id())
{}

ResultDock::ResultDock(UniqueId dock_id)
    : dock_id_(dock_id)
{}

// ── CRUD operations ──────────────────────────────────────────────

ShellStatus ResultDock::add_result(ResultEntry entry) {
    if (entry.result_id.is_null()) {
        return ShellStatus::InvalidState;
    }
    // Reject duplicates.
    if (find_index(entry.result_id) != entries_.size()) {
        return ShellStatus::InvalidState;
    }
    // Stamp creation time if not set.
    if (entry.created_at.nanos == 0) {
        entry.created_at = current_timestamp();
    }

    total_bytes_ += entry.data_size_bytes;
    entries_.push_back(std::move(entry));

    // Enforce capacity limits after insertion.
    enforce_limits();

    return ShellStatus::Ok;
}

ShellStatus ResultDock::remove_result(UniqueId result_id) {
    size_t idx = find_index(result_id);
    if (idx == entries_.size()) {
        return ShellStatus::NotFound;
    }
    total_bytes_ -= entries_[idx].data_size_bytes;
    entries_.erase(entries_.begin() + static_cast<ptrdiff_t>(idx));
    return ShellStatus::Ok;
}

ShellStatus ResultDock::pin_result(UniqueId result_id) {
    size_t idx = find_index(result_id);
    if (idx == entries_.size()) {
        return ShellStatus::NotFound;
    }
    entries_[idx].pinned = true;
    return ShellStatus::Ok;
}

ShellStatus ResultDock::unpin_result(UniqueId result_id) {
    size_t idx = find_index(result_id);
    if (idx == entries_.size()) {
        return ShellStatus::NotFound;
    }
    entries_[idx].pinned = false;
    return ShellStatus::Ok;
}

// ── Lookup ───────────────────────────────────────────────────────

const ResultEntry* ResultDock::find_result(UniqueId result_id) const {
    size_t idx = find_index(result_id);
    if (idx == entries_.size()) return nullptr;
    return &entries_[idx];
}

std::vector<const ResultEntry*> ResultDock::find_by_task(UniqueId task_id) const {
    std::vector<const ResultEntry*> out;
    for (const auto& e : entries_) {
        if (e.source_task_id == task_id) {
            out.push_back(&e);
        }
    }
    return out;
}

std::vector<const ResultEntry*> ResultDock::find_by_type(ResultType type) const {
    std::vector<const ResultEntry*> out;
    for (const auto& e : entries_) {
        if (e.result_type == type) {
            out.push_back(&e);
        }
    }
    return out;
}

std::vector<const ResultEntry*> ResultDock::get_recent(size_t count) const {
    std::vector<const ResultEntry*> out;
    if (entries_.empty() || count == 0) return out;

    // entries_ is in insertion order; newest are at the back.
    size_t start = (entries_.size() > count) ? entries_.size() - count : 0;
    out.reserve(entries_.size() - start);
    // Return newest first.
    for (size_t i = entries_.size(); i > start; --i) {
        out.push_back(&entries_[i - 1]);
    }
    return out;
}

std::vector<const ResultEntry*> ResultDock::get_pinned() const {
    std::vector<const ResultEntry*> out;
    for (const auto& e : entries_) {
        if (e.pinned) {
            out.push_back(&e);
        }
    }
    return out;
}

// ── Eviction / cleanup ──────────────────────────────────────────

size_t ResultDock::clear_unpinned() {
    size_t removed = 0;
    auto it = entries_.begin();
    while (it != entries_.end()) {
        if (!it->pinned) {
            total_bytes_ -= it->data_size_bytes;
            it = entries_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

size_t ResultDock::evict_oldest(size_t target_bytes) {
    size_t evicted = 0;
    // Scan from the front (oldest) and remove unpinned entries
    // until we are at or below the target.
    auto it = entries_.begin();
    while (it != entries_.end() && total_bytes_ > target_bytes) {
        if (!it->pinned) {
            total_bytes_ -= it->data_size_bytes;
            it = entries_.erase(it);
            ++evicted;
        } else {
            ++it;
        }
    }
    return evicted;
}

// ── Private helpers ──────────────────────────────────────────────

void ResultDock::enforce_limits() {
    // Evict oldest unpinned entries while over the entry count limit.
    while (entries_.size() > max_entries_) {
        bool found = false;
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (!it->pinned) {
                total_bytes_ -= it->data_size_bytes;
                entries_.erase(it);
                found = true;
                break;
            }
        }
        if (!found) break; // only pinned entries remain
    }

    // Evict oldest unpinned entries while over the byte limit.
    if (total_bytes_ > max_total_bytes_) {
        const size_t evicted = evict_oldest(max_total_bytes_);
        (void)evicted;
    }
}

size_t ResultDock::find_index(UniqueId result_id) const {
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].result_id == result_id) return i;
    }
    return entries_.size();
}

// ── Serialization ────────────────────────────────────────────────

String ResultDock::to_json() const {
    std::ostringstream os;
    os << "{\"dock_id\":" << json_escape(dock_id_.to_string())
       << ",\"max_entries\":" << max_entries_
       << ",\"max_total_bytes\":" << max_total_bytes_
       << ",\"entries\":[";
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (i > 0) os << ',';
        os << result_entry_to_json(entries_[i]);
    }
    os << "]}";
    return os.str();
}

ShellResult<ResultDock> ResultDock::from_json(StringView json) {
    String embedded_payload;
    if (extract_embedded_shell_json(json, "result_dock_json", embedded_payload)) {
        return ResultDock::from_json(embedded_payload);
    }

    size_t pos = 0;
    if (!expect_char(json, pos, '{')) return ShellStatus::IoError;

    ResultDock dock;
    bool got_id = false;

    while (true) {
        skip_ws(json, pos);
        if (pos >= json.size()) return ShellStatus::IoError;
        if (json[pos] == '}') break;

        String key;
        if (!parse_json_string(json, pos, key)) return ShellStatus::IoError;
        if (!expect_char(json, pos, ':')) return ShellStatus::IoError;

        if (key == "dock_id") {
            String val;
            if (!parse_json_string(json, pos, val)) return ShellStatus::IoError;
            dock.dock_id_ = UniqueId::from_string(val);
            got_id = !dock.dock_id_.is_null();
        } else if (key == "max_entries") {
            uint64_t n = 0;
            if (!parse_json_uint64(json, pos, n)) return ShellStatus::IoError;
            dock.max_entries_ = static_cast<size_t>(n);
        } else if (key == "max_total_bytes") {
            uint64_t n = 0;
            if (!parse_json_uint64(json, pos, n)) return ShellStatus::IoError;
            dock.max_total_bytes_ = static_cast<size_t>(n);
        } else if (key == "entries") {
            std::vector<ResultEntry> entries;
            if (!parse_result_entry_array(json, pos, entries)) return ShellStatus::IoError;
            // Rebuild total_bytes_ from the parsed entries.
            dock.total_bytes_ = 0;
            for (auto& e : entries) {
                dock.total_bytes_ += e.data_size_bytes;
            }
            std::unordered_map<String, size_t> seen_result_ids;
            for (const auto& entry : entries) {
                const String id = entry.result_id.to_string();
                if (!seen_result_ids.emplace(id, 1).second) {
                    return ShellStatus::IoError;
                }
            }
            dock.entries_ = std::move(entries);
        } else {
            if (!skip_json_value(json, pos)) return ShellStatus::IoError;
        }

        skip_ws(json, pos);
        if (pos < json.size() && json[pos] == ',') { ++pos; continue; }
        break;
    }

    if (!expect_char(json, pos, '}')) return ShellStatus::IoError;
    if (!got_id) return ShellStatus::IoError;

    return dock;
}

} // namespace hala::shell
