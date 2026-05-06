/**
 * release_train_registry.cpp - Topic 20 release-train registry implementation
 */

#include "hala/shell/release_train_registry.h"

#include <array>
#include <sstream>
#include <utility>

namespace hala::shell {

namespace {

struct ReleaseGateAlias { ReleaseGateKind gate; StringView alias; };
struct ReleaseStateAlias { ReleaseGateState state; StringView alias; };
struct ParsedReleaseTrainBundle {
    String release_candidate_id;
    std::vector<DirectionConvergenceRecord> directions;
    std::vector<IntegrationCalendarEntry> calendar_entries;
    std::vector<ReleaseBatch> batches;
    std::vector<ReleaseTrainSchedule> schedules;
};

constexpr std::array<ReleaseGateAlias, 10> kReleaseGateAliases{{
    {ReleaseGateKind::DirectionFreeze, "direction_freeze"},
    {ReleaseGateKind::DirectionFreeze, "direction_gate"},
    {ReleaseGateKind::AlgorithmLibraryFreeze, "algorithm_library_freeze"},
    {ReleaseGateKind::AlgorithmLibraryFreeze, "algorithm_freeze"},
    {ReleaseGateKind::InstallationFreeze, "installation_freeze"},
    {ReleaseGateKind::InstallationFreeze, "install_freeze"},
    {ReleaseGateKind::HelpFreeze, "help_freeze"},
    {ReleaseGateKind::HelpFreeze, "template_freeze"},
    {ReleaseGateKind::RegressionFreeze, "regression_freeze"},
    {ReleaseGateKind::RegressionFreeze, "regression_gate"},
}};

constexpr std::array<ReleaseStateAlias, 5> kReleaseStateAliases{{
    {ReleaseGateState::Pending, "pending"},
    {ReleaseGateState::Passed, "passed"},
    {ReleaseGateState::Passed, "ready"},
    {ReleaseGateState::Failed, "failed"},
    {ReleaseGateState::Failed, "blocked"},
}};

String json_escape(StringView sv) {
    String out;
    out.reserve(sv.size() + 8u);
    for (char c : sv) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += static_cast<unsigned char>(c) < 0x20u ? '?' : c; break;
        }
    }
    return out;
}

void append_json_string_array(std::ostringstream& stream, const std::vector<String>& values) {
    stream << '[';
    for (size_t i = 0u; i < values.size(); ++i) {
        if (i) stream << ',';
        stream << '"' << json_escape(values[i]) << '"';
    }
    stream << ']';
}

bool contains_string(const std::vector<String>& values, StringView needle) {
    for (const String& value : values) if (value == needle) return true;
    return false;
}

void push_unique(std::vector<String>& values, String value) {
    if (!contains_string(values, value)) values.push_back(std::move(value));
}

size_t gate_index(ReleaseGateKind gate) noexcept { return static_cast<size_t>(gate); }

bool gate_present_and_passed(const ReleaseBatch& batch, ReleaseGateKind gate) {
    for (const ReleaseGateRecord& item : batch.gates) {
        if (item.gate == gate) return item.state == ReleaseGateState::Passed;
    }
    return false;
}

bool has_duplicate_gate_kind(const ReleaseBatch& batch) {
    std::array<bool, HALA_RELEASE_GATE_COUNT> seen{};
    for (const ReleaseGateRecord& gate : batch.gates) {
        const size_t idx = gate_index(gate.gate);
        if (idx >= seen.size() || seen[idx]) return true;
        seen[idx] = true;
    }
    return false;
}

size_t skip_ws(StringView text, size_t pos) noexcept {
    while (pos < text.size()) {
        const char c = text[pos];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
        ++pos;
    }
    return pos;
}

String extract_json_string(StringView text, size_t& pos) {
    if (pos >= text.size() || text[pos] != '"') return {};
    ++pos;
    String result;
    while (pos < text.size()) {
        const char c = text[pos];
        if (c == '"') { ++pos; break; }
        if (c == '\\' && pos + 1u < text.size()) {
            ++pos;
            result += text[pos];
        } else {
            result += c;
        }
        ++pos;
    }
    return result;
}

bool extract_json_bool(StringView text, size_t& pos, bool& value) {
    pos = skip_ws(text, pos);
    if (text.substr(pos, 4u) == "true") { value = true; pos += 4u; return true; }
    if (text.substr(pos, 5u) == "false") { value = false; pos += 5u; return true; }
    return false;
}

void skip_json_value(StringView text, size_t& pos) {
    pos = skip_ws(text, pos);
    if (pos >= text.size()) return;
    if (text[pos] == '"') { extract_json_string(text, pos); return; }
    if (text[pos] == '{' || text[pos] == '[') {
        const char open = text[pos];
        const char close = open == '{' ? '}' : ']';
        int depth = 0;
        while (pos < text.size()) {
            if (text[pos] == '"') { extract_json_string(text, pos); continue; }
            if (text[pos] == open) ++depth;
            else if (text[pos] == close) {
                --depth;
                ++pos;
                if (depth == 0) break;
                continue;
            }
            ++pos;
        }
        return;
    }
    while (pos < text.size()) {
        const char c = text[pos];
        if (c == ',' || c == '}' || c == ']' || c == ' ' || c == '\t' || c == '\n' || c == '\r') break;
        ++pos;
    }
}

std::vector<String> extract_json_string_array(StringView text, size_t& pos) {
    std::vector<String> result;
    pos = skip_ws(text, pos);
    if (pos >= text.size() || text[pos] != '[') return result;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != ']') {
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == '"') result.push_back(extract_json_string(text, pos));
        else skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    if (pos < text.size() && text[pos] == ']') ++pos;
    return result;
}

std::vector<String> extract_json_object_array(StringView text, size_t& pos) {
    std::vector<String> result;
    pos = skip_ws(text, pos);
    if (pos >= text.size() || text[pos] != '[') return result;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != ']') {
        pos = skip_ws(text, pos);
        if (pos >= text.size()) break;
        if (text[pos] != '{') {
            skip_json_value(text, pos);
        } else {
            const size_t start = pos;
            int brace_depth = 0;
            int bracket_depth = 0;
            while (pos < text.size()) {
                if (text[pos] == '"') { extract_json_string(text, pos); continue; }
                if (text[pos] == '{') ++brace_depth;
                else if (text[pos] == '}') {
                    --brace_depth;
                    ++pos;
                    if (brace_depth == 0 && bracket_depth == 0) break;
                    continue;
                } else if (text[pos] == '[') ++bracket_depth;
                else if (text[pos] == ']') --bracket_depth;
                ++pos;
            }
            result.emplace_back(text.substr(start, pos - start));
        }
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    if (pos < text.size() && text[pos] == ']') ++pos;
    return result;
}

ShellResult<DirectionConvergenceRecord> parse_direction_record(StringView text) {
    DirectionConvergenceRecord record;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') return ShellStatus::InvalidState;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != '}') {
        pos = skip_ws(text, pos);
        if (text[pos] != '"') return ShellStatus::InvalidState;
        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') return ShellStatus::InvalidState;
        ++pos;
        pos = skip_ws(text, pos);
        if (key == "direction_id") record.direction_id = extract_json_string(text, pos);
        else if (key == "workspace_entry_id") record.workspace_entry_id = extract_json_string(text, pos);
        else if (key == "freeze_tag") record.freeze_tag = extract_json_string(text, pos);
        else if (key == "summary") record.summary = extract_json_string(text, pos);
        else if (key == "integrated") {
            bool integrated = true;
            if (!extract_json_bool(text, pos, integrated)) return ShellStatus::InvalidState;
            record.integrated = integrated;
        } else skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    if (record.direction_id.empty() || record.workspace_entry_id.empty() || record.freeze_tag.empty()) return ShellStatus::InvalidState;
    return record;
}

ShellResult<IntegrationCalendarEntry> parse_calendar_entry(StringView text) {
    IntegrationCalendarEntry entry;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') return ShellStatus::InvalidState;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != '}') {
        pos = skip_ws(text, pos);
        if (text[pos] != '"') return ShellStatus::InvalidState;
        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') return ShellStatus::InvalidState;
        ++pos;
        pos = skip_ws(text, pos);
        if (key == "milestone_id") entry.milestone_id = extract_json_string(text, pos);
        else if (key == "scheduled_date") entry.scheduled_date = extract_json_string(text, pos);
        else if (key == "workflow_id") entry.workflow_id = extract_json_string(text, pos);
        else if (key == "direction_ids") entry.direction_ids = extract_json_string_array(text, pos);
        else skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    if (entry.milestone_id.empty() || entry.scheduled_date.empty() || entry.workflow_id.empty()) return ShellStatus::InvalidState;
    return entry;
}

ShellResult<ReleaseGateRecord> parse_gate_record(StringView text) {
    ReleaseGateRecord record;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') return ShellStatus::InvalidState;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != '}') {
        pos = skip_ws(text, pos);
        if (text[pos] != '"') return ShellStatus::InvalidState;
        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') return ShellStatus::InvalidState;
        ++pos;
        pos = skip_ws(text, pos);
        if (key == "gate") {
            const auto gate = release_gate_kind_from_string(extract_json_string(text, pos));
            if (!gate.has_value()) return ShellStatus::NotFound;
            record.gate = *gate;
        } else if (key == "state") {
            const auto state = release_gate_state_from_string(extract_json_string(text, pos));
            if (!state.has_value()) return ShellStatus::NotFound;
            record.state = *state;
        } else if (key == "evidence_ref") record.evidence_ref = extract_json_string(text, pos);
        else if (key == "summary") record.summary = extract_json_string(text, pos);
        else skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    return record.evidence_ref.empty() ? ShellStatus::InvalidState : ShellResult<ReleaseGateRecord>(std::move(record));
}

ShellResult<ReleaseBatch> parse_release_batch(StringView text) {
    ReleaseBatch batch;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') return ShellStatus::InvalidState;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != '}') {
        pos = skip_ws(text, pos);
        if (text[pos] != '"') return ShellStatus::InvalidState;
        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') return ShellStatus::InvalidState;
        ++pos;
        pos = skip_ws(text, pos);
        if (key == "batch_id") batch.batch_id = extract_json_string(text, pos);
        else if (key == "package_id") batch.package_id = extract_json_string(text, pos);
        else if (key == "release_candidate_id") batch.release_candidate_id = extract_json_string(text, pos);
        else if (key == "version_line") batch.version_line = extract_json_string(text, pos);
        else if (key == "direction_ids") batch.direction_ids = extract_json_string_array(text, pos);
        else if (key == "milestone_ids") batch.milestone_ids = extract_json_string_array(text, pos);
        else if (key == "gates") {
            for (const String& object_text : extract_json_object_array(text, pos)) {
                auto gate = parse_gate_record(object_text);
                if (!gate.ok()) return gate.status();
                batch.gates.push_back(std::move(gate).value());
            }
        } else skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    if (batch.batch_id.empty() || batch.package_id.empty() || batch.release_candidate_id.empty() || batch.version_line.empty() || batch.direction_ids.empty() || batch.gates.empty()) return ShellStatus::InvalidState;
    return batch;
}

ShellResult<ReleaseTrainSchedule> parse_release_schedule(StringView text) {
    ReleaseTrainSchedule schedule;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') return ShellStatus::InvalidState;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != '}') {
        pos = skip_ws(text, pos);
        if (text[pos] != '"') return ShellStatus::InvalidState;
        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') return ShellStatus::InvalidState;
        ++pos;
        pos = skip_ws(text, pos);
        if (key == "train_id") schedule.train_id = extract_json_string(text, pos);
        else if (key == "release_candidate_id") schedule.release_candidate_id = extract_json_string(text, pos);
        else if (key == "dispatch_window") schedule.dispatch_window = extract_json_string(text, pos);
        else if (key == "batch_ids") schedule.batch_ids = extract_json_string_array(text, pos);
        else if (key == "milestone_ids") schedule.milestone_ids = extract_json_string_array(text, pos);
        else skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    if (schedule.train_id.empty() || schedule.release_candidate_id.empty() || schedule.dispatch_window.empty() || schedule.batch_ids.empty()) return ShellStatus::InvalidState;
    return schedule;
}

ShellResult<ParsedReleaseTrainBundle> parse_release_train_bundle(StringView text) {
    ParsedReleaseTrainBundle bundle;
    size_t pos = skip_ws(text, 0u);
    if (pos >= text.size() || text[pos] != '{') return ShellStatus::InvalidState;
    ++pos;
    pos = skip_ws(text, pos);
    while (pos < text.size() && text[pos] != '}') {
        pos = skip_ws(text, pos);
        if (text[pos] != '"') return ShellStatus::InvalidState;
        const String key = extract_json_string(text, pos);
        pos = skip_ws(text, pos);
        if (pos >= text.size() || text[pos] != ':') return ShellStatus::InvalidState;
        ++pos;
        pos = skip_ws(text, pos);
        if (key == "release_candidate_id") bundle.release_candidate_id = extract_json_string(text, pos);
        else if (key == "direction_convergence") {
            for (const String& object_text : extract_json_object_array(text, pos)) {
                auto direction = parse_direction_record(object_text);
                if (!direction.ok()) return direction.status();
                bundle.directions.push_back(std::move(direction).value());
            }
        } else if (key == "integration_calendar") {
            for (const String& object_text : extract_json_object_array(text, pos)) {
                auto entry = parse_calendar_entry(object_text);
                if (!entry.ok()) return entry.status();
                bundle.calendar_entries.push_back(std::move(entry).value());
            }
        } else if (key == "release_batches") {
            for (const String& object_text : extract_json_object_array(text, pos)) {
                auto batch = parse_release_batch(object_text);
                if (!batch.ok()) return batch.status();
                bundle.batches.push_back(std::move(batch).value());
            }
        } else if (key == "release_train_schedules") {
            for (const String& object_text : extract_json_object_array(text, pos)) {
                auto schedule = parse_release_schedule(object_text);
                if (!schedule.ok()) return schedule.status();
                bundle.schedules.push_back(std::move(schedule).value());
            }
        } else skip_json_value(text, pos);
        pos = skip_ws(text, pos);
        if (pos < text.size() && text[pos] == ',') ++pos;
    }
    if (bundle.release_candidate_id.empty() || bundle.directions.empty() || bundle.calendar_entries.empty() || bundle.batches.empty() || bundle.schedules.empty()) return ShellStatus::InvalidState;
    return bundle;
}

} // namespace

StringView release_gate_kind_canonical_name(ReleaseGateKind kind) noexcept {
    switch (kind) {
        case ReleaseGateKind::DirectionFreeze: return "direction_freeze";
        case ReleaseGateKind::AlgorithmLibraryFreeze: return "algorithm_library_freeze";
        case ReleaseGateKind::InstallationFreeze: return "installation_freeze";
        case ReleaseGateKind::HelpFreeze: return "help_freeze";
        case ReleaseGateKind::RegressionFreeze: return "regression_freeze";
    }
    return "unknown_release_gate";
}

std::optional<ReleaseGateKind> release_gate_kind_from_string(StringView name) noexcept {
    for (const ReleaseGateAlias& alias : kReleaseGateAliases) if (alias.alias == name) return alias.gate;
    return std::nullopt;
}

StringView release_gate_state_canonical_name(ReleaseGateState state) noexcept {
    switch (state) {
        case ReleaseGateState::Pending: return "pending";
        case ReleaseGateState::Passed: return "passed";
        case ReleaseGateState::Failed: return "failed";
    }
    return "unknown_release_gate_state";
}

std::optional<ReleaseGateState> release_gate_state_from_string(StringView name) noexcept {
    for (const ReleaseStateAlias& alias : kReleaseStateAliases) if (alias.alias == name) return alias.state;
    return std::nullopt;
}

String DirectionConvergenceRecord::to_json() const {
    std::ostringstream s;
    s << '{'
      << "\"direction_id\":\"" << json_escape(direction_id) << "\","
      << "\"workspace_entry_id\":\"" << json_escape(workspace_entry_id) << "\","
      << "\"freeze_tag\":\"" << json_escape(freeze_tag) << "\","
      << "\"integrated\":" << (integrated ? "true" : "false") << ','
      << "\"summary\":\"" << json_escape(summary) << "\""
      << '}';
    return s.str();
}

String IntegrationCalendarEntry::to_json() const {
    std::ostringstream s;
    s << '{'
      << "\"milestone_id\":\"" << json_escape(milestone_id) << "\","
      << "\"scheduled_date\":\"" << json_escape(scheduled_date) << "\","
      << "\"workflow_id\":\"" << json_escape(workflow_id) << "\","
      << "\"direction_ids\":";
    append_json_string_array(s, direction_ids);
    s << '}';
    return s.str();
}

String ReleaseGateRecord::to_json() const {
    std::ostringstream s;
    s << '{'
      << "\"gate\":\"" << json_escape(release_gate_kind_canonical_name(gate)) << "\","
      << "\"state\":\"" << json_escape(release_gate_state_canonical_name(state)) << "\","
      << "\"evidence_ref\":\"" << json_escape(evidence_ref) << "\","
      << "\"summary\":\"" << json_escape(summary) << "\""
      << '}';
    return s.str();
}

String ReleaseBatch::to_json() const {
    std::ostringstream s;
    s << '{'
      << "\"batch_id\":\"" << json_escape(batch_id) << "\","
      << "\"package_id\":\"" << json_escape(package_id) << "\","
      << "\"release_candidate_id\":\"" << json_escape(release_candidate_id) << "\","
      << "\"version_line\":\"" << json_escape(version_line) << "\","
      << "\"direction_ids\":";
    append_json_string_array(s, direction_ids);
    s << ",\"milestone_ids\":";
    append_json_string_array(s, milestone_ids);
    s << ",\"gates\":[";
    for (size_t i = 0u; i < gates.size(); ++i) {
        if (i) s << ',';
        s << gates[i].to_json();
    }
    s << "]}";
    return s.str();
}

String ReleaseTrainSchedule::to_json() const {
    std::ostringstream s;
    s << '{'
      << "\"train_id\":\"" << json_escape(train_id) << "\","
      << "\"release_candidate_id\":\"" << json_escape(release_candidate_id) << "\","
      << "\"dispatch_window\":\"" << json_escape(dispatch_window) << "\","
      << "\"batch_ids\":";
    append_json_string_array(s, batch_ids);
    s << ",\"milestone_ids\":";
    append_json_string_array(s, milestone_ids);
    s << '}';
    return s.str();
}

String ReleaseCandidateReport::to_json() const {
    std::ostringstream s;
    s << '{'
      << "\"release_candidate_id\":\"" << json_escape(release_candidate_id) << "\","
      << "\"direction_count\":" << direction_count << ','
      << "\"milestone_count\":" << milestone_count << ','
      << "\"batch_count\":" << batch_count << ','
      << "\"has_direction_convergence_list\":" << (has_direction_convergence_list ? "true" : "false") << ','
      << "\"has_integration_calendar\":" << (has_integration_calendar ? "true" : "false") << ','
      << "\"has_batch_switches\":" << (has_batch_switches ? "true" : "false") << ','
      << "\"has_release_train_timetable\":" << (has_release_train_timetable ? "true" : "false") << ','
      << "\"has_direction_freeze\":" << (has_direction_freeze ? "true" : "false") << ','
      << "\"has_algorithm_library_freeze\":" << (has_algorithm_library_freeze ? "true" : "false") << ','
      << "\"has_installation_freeze\":" << (has_installation_freeze ? "true" : "false") << ','
      << "\"has_help_freeze\":" << (has_help_freeze ? "true" : "false") << ','
      << "\"has_regression_freeze\":" << (has_regression_freeze ? "true" : "false") << ','
      << "\"has_delivery_readiness\":" << (has_delivery_readiness ? "true" : "false") << ','
      << "\"has_data_directory_backflow\":" << (has_data_directory_backflow ? "true" : "false") << ','
      << "\"has_report_backflow\":" << (has_report_backflow ? "true" : "false") << ','
      << "\"has_diagnostic_backflow\":" << (has_diagnostic_backflow ? "true" : "false") << ','
      << "\"has_result_backflow_set\":" << (has_result_backflow_set ? "true" : "false") << ','
      << "\"ready_for_release_candidate\":" << (ready_for_release_candidate ? "true" : "false") << ','
      << "\"missing_components\":";
    append_json_string_array(s, missing_components);
    s << ",\"missing_result_surfaces\":";
    append_json_string_array(s, missing_result_surfaces);
    s << '}';
    return s.str();
}

ShellStatus ReleaseTrainRegistry::register_direction(DirectionConvergenceRecord record) {
    if (record.direction_id.empty() || record.workspace_entry_id.empty() || record.freeze_tag.empty()) return ShellStatus::InvalidState;
    for (const auto& x : directions_) if (x.direction_id == record.direction_id) return ShellStatus::Error;
    directions_.push_back(std::move(record));
    return ShellStatus::Ok;
}

ShellStatus ReleaseTrainRegistry::register_calendar_entry(IntegrationCalendarEntry entry) {
    if (entry.milestone_id.empty() || entry.scheduled_date.empty() || entry.workflow_id.empty()) return ShellStatus::InvalidState;
    for (const auto& x : calendar_entries_) if (x.milestone_id == entry.milestone_id) return ShellStatus::Error;
    calendar_entries_.push_back(std::move(entry));
    return ShellStatus::Ok;
}

ShellStatus ReleaseTrainRegistry::register_batch(ReleaseBatch batch) {
    if (batch.batch_id.empty() || batch.package_id.empty() || batch.release_candidate_id.empty() || batch.version_line.empty() || batch.direction_ids.empty() || batch.gates.empty()) return ShellStatus::InvalidState;
    if (has_duplicate_gate_kind(batch)) return ShellStatus::InvalidState;
    for (const auto& x : batches_) if (x.batch_id == batch.batch_id) return ShellStatus::Error;
    for (const String& id : batch.direction_ids) if (!find_direction(id).has_value()) return ShellStatus::NotFound;
    for (const String& id : batch.milestone_ids) if (!find_calendar_entry(id).has_value()) return ShellStatus::NotFound;
    batches_.push_back(std::move(batch));
    return ShellStatus::Ok;
}

ShellStatus ReleaseTrainRegistry::register_schedule(ReleaseTrainSchedule schedule) {
    if (schedule.train_id.empty() || schedule.release_candidate_id.empty() || schedule.dispatch_window.empty() || schedule.batch_ids.empty()) return ShellStatus::InvalidState;
    for (const auto& x : schedules_) if (x.train_id == schedule.train_id) return ShellStatus::Error;
    for (const String& id : schedule.batch_ids) {
        const auto batch = find_batch(id);
        if (!batch.has_value()) return ShellStatus::NotFound;
        if (batch->release_candidate_id != schedule.release_candidate_id) return ShellStatus::InvalidState;
    }
    for (const String& id : schedule.milestone_ids) if (!find_calendar_entry(id).has_value()) return ShellStatus::NotFound;
    schedules_.push_back(std::move(schedule));
    return ShellStatus::Ok;
}

ShellStatus ReleaseTrainRegistry::register_release_train_bundle_from_json(StringView bundle_json) {
    ShellResult<ParsedReleaseTrainBundle> parsed = parse_release_train_bundle(bundle_json);
    if (!parsed.ok()) return parsed.status();
    ParsedReleaseTrainBundle bundle = std::move(parsed).value();
    ReleaseTrainRegistry scratch = *this;
    for (DirectionConvergenceRecord& direction : bundle.directions) {
        const ShellStatus status = scratch.register_direction(std::move(direction));
        if (status != ShellStatus::Ok) return status;
    }
    for (IntegrationCalendarEntry& entry : bundle.calendar_entries) {
        const ShellStatus status = scratch.register_calendar_entry(std::move(entry));
        if (status != ShellStatus::Ok) return status;
    }
    for (ReleaseBatch& batch : bundle.batches) {
        if (batch.release_candidate_id != bundle.release_candidate_id) return ShellStatus::InvalidState;
        const ShellStatus status = scratch.register_batch(std::move(batch));
        if (status != ShellStatus::Ok) return status;
    }
    for (ReleaseTrainSchedule& schedule : bundle.schedules) {
        if (schedule.release_candidate_id != bundle.release_candidate_id) return ShellStatus::InvalidState;
        const ShellStatus status = scratch.register_schedule(std::move(schedule));
        if (status != ShellStatus::Ok) return status;
    }
    *this = std::move(scratch);
    return ShellStatus::Ok;
}

void ReleaseTrainRegistry::clear() noexcept {
    directions_.clear();
    calendar_entries_.clear();
    batches_.clear();
    schedules_.clear();
}

std::optional<DirectionConvergenceRecord> ReleaseTrainRegistry::find_direction(StringView direction_id) const {
    for (const auto& record : directions_) if (record.direction_id == direction_id) return record;
    return std::nullopt;
}

std::optional<IntegrationCalendarEntry> ReleaseTrainRegistry::find_calendar_entry(StringView milestone_id) const {
    for (const auto& entry : calendar_entries_) if (entry.milestone_id == milestone_id) return entry;
    return std::nullopt;
}

std::optional<ReleaseBatch> ReleaseTrainRegistry::find_batch(StringView batch_id) const {
    for (const auto& batch : batches_) if (batch.batch_id == batch_id) return batch;
    return std::nullopt;
}

std::optional<ReleaseTrainSchedule> ReleaseTrainRegistry::find_schedule(StringView train_id) const {
    for (const auto& schedule : schedules_) if (schedule.train_id == train_id) return schedule;
    return std::nullopt;
}

ReleaseCandidateReport ReleaseTrainRegistry::release_candidate_report(
    StringView release_candidate_id,
    const OfflineDistributionRegistry* offline_registry,
    const RouteRegistry* route_registry) const
{
    ReleaseCandidateReport report;
    report.release_candidate_id = String(release_candidate_id);
    std::vector<String> batch_ids;
    std::vector<String> milestone_ids;
    std::vector<String> direction_ids;
    for (const auto& schedule : schedules_) {
        if (schedule.release_candidate_id != release_candidate_id) continue;
        report.has_release_train_timetable = true;
        for (const String& batch_id : schedule.batch_ids) push_unique(batch_ids, batch_id);
        for (const String& milestone_id : schedule.milestone_ids) push_unique(milestone_ids, milestone_id);
    }
    report.batch_count = batch_ids.size();
    report.has_batch_switches = report.batch_count > 0u;
    std::array<bool, HALA_RELEASE_GATE_COUNT> gate_ok{};
    gate_ok.fill(report.batch_count > 0u);
    bool direction_records_ok = report.batch_count > 0u;
    bool delivery_ok = report.batch_count > 0u && offline_registry != nullptr;
    bool data_backflow_ok = false;
    bool report_backflow_ok = false;
    bool diagnostic_backflow_ok = false;
    for (const String& batch_id : batch_ids) {
        const auto batch = find_batch(batch_id);
        if (!batch.has_value()) { direction_records_ok = false; delivery_ok = false; continue; }
        for (const String& direction_id : batch->direction_ids) {
            push_unique(direction_ids, direction_id);
            const auto direction = find_direction(direction_id);
            if (!direction.has_value() || !direction->integrated || direction->freeze_tag.empty()) {
                direction_records_ok = false;
            }
        }
        for (const String& milestone_id : batch->milestone_ids) push_unique(milestone_ids, milestone_id);
        for (size_t index = 0u; index < HALA_RELEASE_GATE_COUNT; ++index) {
            gate_ok[index] = gate_ok[index] && gate_present_and_passed(*batch, static_cast<ReleaseGateKind>(index));
        }
        if (offline_registry != nullptr) {
            const DeliveryReadinessReport readiness = offline_registry->readiness_for_package(batch->package_id, route_registry);
            delivery_ok = delivery_ok && readiness.ready_for_enterprise_delivery;
        }
    }
    bool calendar_ok = !milestone_ids.empty();
    for (const String& milestone_id : milestone_ids) if (!find_calendar_entry(milestone_id).has_value()) calendar_ok = false;
    report.direction_count = direction_ids.size();
    report.milestone_count = milestone_ids.size();
    report.has_direction_convergence_list = direction_records_ok && report.direction_count > 0u;
    report.has_integration_calendar = calendar_ok && report.milestone_count > 0u;
    report.has_direction_freeze = gate_ok[gate_index(ReleaseGateKind::DirectionFreeze)];
    report.has_algorithm_library_freeze = gate_ok[gate_index(ReleaseGateKind::AlgorithmLibraryFreeze)];
    report.has_installation_freeze = gate_ok[gate_index(ReleaseGateKind::InstallationFreeze)];
    report.has_help_freeze = gate_ok[gate_index(ReleaseGateKind::HelpFreeze)];
    report.has_regression_freeze = gate_ok[gate_index(ReleaseGateKind::RegressionFreeze)];
    report.has_delivery_readiness = delivery_ok;

    const bool can_verify_backflow =
        report.has_delivery_readiness &&
        route_registry != nullptr &&
        direction_records_ok &&
        !direction_ids.empty();
    data_backflow_ok = can_verify_backflow;
    report_backflow_ok = can_verify_backflow;
    diagnostic_backflow_ok = can_verify_backflow;
    if (can_verify_backflow) {
        for (const String& direction_id : direction_ids) {
            const auto direction = find_direction(direction_id);
            if (!direction.has_value()) {
                data_backflow_ok = false;
                report_backflow_ok = false;
                diagnostic_backflow_ok = false;
                continue;
            }

            const RouteCoverageReport coverage =
                route_registry->coverage_for_entry(direction->workspace_entry_id);
            const bool has_data =
                contains_string(coverage.present_surfaces, "data_directory.database");
            const bool has_report =
                contains_string(coverage.present_surfaces, "visualization.report_system");
            const bool has_diagnostic =
                contains_string(coverage.present_surfaces, "diagnostic_center");
            data_backflow_ok = data_backflow_ok && has_data;
            report_backflow_ok = report_backflow_ok && has_report;
            diagnostic_backflow_ok = diagnostic_backflow_ok && has_diagnostic;
            if (!has_data) push_unique(report.missing_result_surfaces, "data_directory.database");
            if (!has_report) push_unique(report.missing_result_surfaces, "visualization.report_system");
            if (!has_diagnostic) push_unique(report.missing_result_surfaces, "diagnostic_center");
        }
    }

    report.has_data_directory_backflow = data_backflow_ok;
    report.has_report_backflow = report_backflow_ok;
    report.has_diagnostic_backflow = diagnostic_backflow_ok;
    report.has_result_backflow_set = report.has_data_directory_backflow && report.has_report_backflow && report.has_diagnostic_backflow;
    report.ready_for_release_candidate =
        report.has_direction_convergence_list &&
        report.has_integration_calendar &&
        report.has_batch_switches &&
        report.has_release_train_timetable &&
        report.has_direction_freeze &&
        report.has_algorithm_library_freeze &&
        report.has_installation_freeze &&
        report.has_help_freeze &&
        report.has_regression_freeze &&
        report.has_delivery_readiness &&
        report.has_result_backflow_set;
    if (!report.has_direction_convergence_list) report.missing_components.push_back("direction_convergence_list");
    if (!report.has_integration_calendar) report.missing_components.push_back("integration_calendar");
    if (!report.has_batch_switches) report.missing_components.push_back("batch_switches");
    if (!report.has_release_train_timetable) report.missing_components.push_back("release_train_timetable");
    if (!report.has_direction_freeze) report.missing_components.push_back("direction_freeze");
    if (!report.has_algorithm_library_freeze) report.missing_components.push_back("algorithm_library_freeze");
    if (!report.has_installation_freeze) report.missing_components.push_back("installation_freeze");
    if (!report.has_help_freeze) report.missing_components.push_back("help_freeze");
    if (!report.has_regression_freeze) report.missing_components.push_back("regression_freeze");
    if (!report.has_delivery_readiness) report.missing_components.push_back("delivery_readiness");
    if (!report.has_result_backflow_set) report.missing_components.push_back("result_backflow_set");
    return report;
}
} // namespace hala::shell
