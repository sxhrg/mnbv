/**
 * active_context.cpp - ActiveContext implementation
 *
 * Full breadcrumb navigation with back/forward stacks and
 * minimal hand-rolled JSON serialization (no external deps).
 */

#include "hala/shell/active_context.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <sstream>

namespace hala::shell {

// ── ContextType string round-trip ────────────────────────────────

ContextType context_type_from_string(StringView sv) noexcept {
    if (sv == "Editor")     return ContextType::Editor;
    if (sv == "Notebook")   return ContextType::Notebook;
    if (sv == "ModelView")  return ContextType::ModelView;
    if (sv == "ResultView") return ContextType::ResultView;
    if (sv == "Terminal")   return ContextType::Terminal;
    if (sv == "Settings")   return ContextType::Settings;
    if (sv == "Help")       return ContextType::Help;
    return ContextType::Custom;
}

// ── JSON helpers (internal) ──────────────────────────────────────

namespace {

/// Escape a string for JSON output.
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

/// Skip whitespace in a StringView, advancing pos.
void skip_ws(StringView sv, size_t& pos) {
    while (pos < sv.size() && (sv[pos] == ' ' || sv[pos] == '\t' ||
                                sv[pos] == '\n' || sv[pos] == '\r')) {
        ++pos;
    }
}

/// Expect and consume a specific character. Returns false on mismatch.
bool expect_char(StringView sv, size_t& pos, char ch) {
    skip_ws(sv, pos);
    if (pos >= sv.size() || sv[pos] != ch) return false;
    ++pos;
    return true;
}

/// Parse a JSON string value (assumes pos is at the opening '"').
/// Returns the unescaped content and advances pos past the closing '"'.
bool parse_json_string(StringView sv, size_t& pos, String& out) {
    skip_ws(sv, pos);
    if (pos >= sv.size() || sv[pos] != '"') return false;
    ++pos; // skip opening quote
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
    return false; // unterminated string
}

/// Parse a JSON integer (int64_t).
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

/// Parse a JSON boolean.
bool parse_json_bool(StringView sv, size_t& pos, bool& out) {
    skip_ws(sv, pos);
    if (sv.substr(pos, 4) == "true")  { out = true;  pos += 4; return true; }
    if (sv.substr(pos, 5) == "false") { out = false; pos += 5; return true; }
    return false;
}

/// Skip a JSON value (string, number, object, array, bool, null).
/// Used to skip unknown keys during parsing.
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
    // number, bool, null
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

/// Serialize a ContextEntry to JSON.
String context_entry_to_json(const ContextEntry& e) {
    std::ostringstream os;
    os << "{\"context_type\":" << json_escape(context_type_to_string(e.context_type))
       << ",\"label\":" << json_escape(e.label)
       << ",\"target_id\":" << json_escape(e.target_id.to_string())
       << ",\"timestamp\":" << e.timestamp.nanos
       << "}";
    return os.str();
}

/// Parse a ContextEntry from JSON. pos should be at '{'.
bool parse_context_entry(StringView sv, size_t& pos, ContextEntry& entry) {
    if (!expect_char(sv, pos, '{')) return false;
    skip_ws(sv, pos);
    if (pos < sv.size() && sv[pos] == '}') { ++pos; return true; }

    bool got_context_type = false;
    bool got_label = false;
    bool got_target_id = false;
    bool got_timestamp = false;

    while (true) {
        String key;
        if (!parse_json_string(sv, pos, key)) return false;
        if (!expect_char(sv, pos, ':')) return false;

        if (key == "context_type") {
            String val;
            if (!parse_json_string(sv, pos, val)) return false;
            entry.context_type = context_type_from_string(val);
            if (entry.context_type == ContextType::Custom && val != "Custom") return false;
            got_context_type = true;
        } else if (key == "label") {
            if (!parse_json_string(sv, pos, entry.label)) return false;
            got_label = true;
        } else if (key == "target_id") {
            String val;
            if (!parse_json_string(sv, pos, val)) return false;
            entry.target_id = UniqueId::from_string(val);
            if (entry.target_id.is_null()) return false;
            got_target_id = true;
        } else if (key == "timestamp") {
            int64_t n = 0;
            if (!parse_json_int64(sv, pos, n)) return false;
            if (n < 0) return false;
            entry.timestamp.nanos = n;
            got_timestamp = true;
        } else {
            if (!skip_json_value(sv, pos)) return false;
        }

        skip_ws(sv, pos);
        if (pos < sv.size() && sv[pos] == ',') { ++pos; continue; }
        break;
    }
    return expect_char(sv, pos, '}') &&
           got_context_type &&
           got_label &&
           got_target_id &&
           got_timestamp;
}

/// Parse a JSON array of ContextEntry objects.
bool parse_context_entry_array(StringView sv, size_t& pos, std::vector<ContextEntry>& out) {
    if (!expect_char(sv, pos, '[')) return false;
    skip_ws(sv, pos);
    if (pos < sv.size() && sv[pos] == ']') { ++pos; return true; }

    while (true) {
        ContextEntry entry;
        if (!parse_context_entry(sv, pos, entry)) return false;
        out.push_back(std::move(entry));
        skip_ws(sv, pos);
        if (pos < sv.size() && sv[pos] == ',') { ++pos; continue; }
        break;
    }
    return expect_char(sv, pos, ']');
}

/// Parse an optional UniqueId JSON value ("null" or a string).
bool parse_optional_uid(StringView sv, size_t& pos, std::optional<UniqueId>& out) {
    skip_ws(sv, pos);
    if (sv.substr(pos, 4) == "null") {
        pos += 4;
        out.reset();
        return true;
    }
    String val;
    if (!parse_json_string(sv, pos, val)) return false;
    UniqueId uid = UniqueId::from_string(val);
    if (uid.is_null()) {
        out.reset();
    } else {
        out = uid;
    }
    return true;
}

String optional_uid_to_json(const std::optional<UniqueId>& opt) {
    if (!opt.has_value() || opt->is_null()) return "null";
    return json_escape(opt->to_string());
}

} // anonymous namespace

// ── ActiveContext construction ────────────────────────────────────

ActiveContext::ActiveContext()
    : context_id_(generate_unique_id())
{}

ActiveContext::ActiveContext(UniqueId context_id)
    : context_id_(context_id)
{}

// ── Active object setters ────────────────────────────────────────

ShellStatus ActiveContext::set_active_document(UniqueId doc_id) {
    if (doc_id.is_null()) return ShellStatus::InvalidState;
    active_document_id_ = doc_id;
    return ShellStatus::Ok;
}

ShellStatus ActiveContext::set_active_panel(UniqueId panel_id) {
    if (panel_id.is_null()) return ShellStatus::InvalidState;
    active_panel_id_ = panel_id;
    return ShellStatus::Ok;
}

ShellStatus ActiveContext::set_active_project(UniqueId project_id) {
    if (project_id.is_null()) return ShellStatus::InvalidState;
    active_project_id_ = project_id;
    return ShellStatus::Ok;
}

// ── Breadcrumb navigation ────────────────────────────────────────

ShellStatus ActiveContext::push_context(ContextEntry entry) {
    // Stamp with current time if the caller didn't set one.
    if (entry.timestamp.nanos == 0) {
        entry.timestamp = current_timestamp();
    }
    breadcrumb_.push_back(std::move(entry));
    // Pushing a new context invalidates the forward stack (browser model).
    forward_stack_.clear();
    return ShellStatus::Ok;
}

ShellResult<ContextEntry> ActiveContext::pop_context() {
    if (breadcrumb_.empty()) {
        return ShellStatus::NotFound;
    }
    ContextEntry top = std::move(breadcrumb_.back());
    breadcrumb_.pop_back();
    return top;
}

const ContextEntry* ActiveContext::peek_context() const noexcept {
    if (breadcrumb_.empty()) return nullptr;
    return &breadcrumb_.back();
}

ShellStatus ActiveContext::navigate_to(ContextEntry entry) {
    return push_context(std::move(entry));
}

ShellStatus ActiveContext::navigate_back() {
    if (breadcrumb_.empty()) {
        return ShellStatus::NotFound;
    }
    // Move current position onto the forward stack.
    forward_stack_.push_back(std::move(breadcrumb_.back()));
    breadcrumb_.pop_back();
    return ShellStatus::Ok;
}

ShellStatus ActiveContext::navigate_forward() {
    if (forward_stack_.empty()) {
        return ShellStatus::NotFound;
    }
    breadcrumb_.push_back(std::move(forward_stack_.back()));
    forward_stack_.pop_back();
    return ShellStatus::Ok;
}

size_t ActiveContext::back_count() const noexcept {
    // You can go back as many times as there are breadcrumb entries
    // (the last one is the "current" position, going back removes it).
    return breadcrumb_.size();
}

void ActiveContext::clear_history() noexcept {
    breadcrumb_.clear();
    forward_stack_.clear();
}

// ── Serialization ────────────────────────────────────────────────

String ActiveContext::to_json() const {
    std::ostringstream os;
    os << "{\"context_id\":" << json_escape(context_id_.to_string())
       << ",\"context_type\":" << json_escape(context_type_to_string(context_type_))
       << ",\"active_document_id\":" << optional_uid_to_json(active_document_id_)
       << ",\"active_panel_id\":" << optional_uid_to_json(active_panel_id_)
       << ",\"active_project_id\":" << optional_uid_to_json(active_project_id_);

    os << ",\"breadcrumb\":[";
    for (size_t i = 0; i < breadcrumb_.size(); ++i) {
        if (i > 0) os << ',';
        os << context_entry_to_json(breadcrumb_[i]);
    }
    os << "]";

    os << ",\"forward_stack\":[";
    for (size_t i = 0; i < forward_stack_.size(); ++i) {
        if (i > 0) os << ',';
        os << context_entry_to_json(forward_stack_[i]);
    }
    os << "]";

    os << "}";
    return os.str();
}

ShellResult<ActiveContext> ActiveContext::from_json(StringView json) {
    String embedded_payload;
    if (extract_embedded_shell_json(json, "active_context_json", embedded_payload)) {
        return ActiveContext::from_json(embedded_payload);
    }

    size_t pos = 0;
    if (!expect_char(json, pos, '{')) return ShellStatus::IoError;

    ActiveContext ctx;
    bool got_id = false;
    bool got_context_type = false;

    while (true) {
        skip_ws(json, pos);
        if (pos >= json.size()) return ShellStatus::IoError;
        if (json[pos] == '}') break;

        String key;
        if (!parse_json_string(json, pos, key)) return ShellStatus::IoError;
        if (!expect_char(json, pos, ':')) return ShellStatus::IoError;

        if (key == "context_id") {
            String val;
            if (!parse_json_string(json, pos, val)) return ShellStatus::IoError;
            ctx.context_id_ = UniqueId::from_string(val);
            got_id = !ctx.context_id_.is_null();
        } else if (key == "context_type") {
            String val;
            if (!parse_json_string(json, pos, val)) return ShellStatus::IoError;
            ctx.context_type_ = context_type_from_string(val);
            if (ctx.context_type_ == ContextType::Custom && val != "Custom") {
                return ShellStatus::IoError;
            }
            got_context_type = true;
        } else if (key == "active_document_id") {
            if (!parse_optional_uid(json, pos, ctx.active_document_id_)) return ShellStatus::IoError;
        } else if (key == "active_panel_id") {
            if (!parse_optional_uid(json, pos, ctx.active_panel_id_)) return ShellStatus::IoError;
        } else if (key == "active_project_id") {
            if (!parse_optional_uid(json, pos, ctx.active_project_id_)) return ShellStatus::IoError;
        } else if (key == "breadcrumb") {
            if (!parse_context_entry_array(json, pos, ctx.breadcrumb_)) return ShellStatus::IoError;
        } else if (key == "forward_stack") {
            if (!parse_context_entry_array(json, pos, ctx.forward_stack_)) return ShellStatus::IoError;
        } else {
            if (!skip_json_value(json, pos)) return ShellStatus::IoError;
        }

        skip_ws(json, pos);
        if (pos < json.size() && json[pos] == ',') { ++pos; continue; }
        break;
    }

    if (!expect_char(json, pos, '}')) return ShellStatus::IoError;
    if (!got_id || !got_context_type) return ShellStatus::IoError;

    return ctx;
}

} // namespace hala::shell
