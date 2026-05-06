#include "hola/ui/workbench_script_api.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/ui/workbench_batch_catalog.h"
#include "hola/ui/workbench_control_plane.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <string>
#include <utility>
#include <vector>

namespace hola::ui {

namespace {

constexpr std::string_view kScriptDomain = "ui.workbench_script_api";
using Token = JsonReader::Token;

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

Result<std::string> read_string(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::String) {
        return Status::parse_error(std::string(message), kScriptDomain.data());
    }
    return std::string(reader.string_value());
}

Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), kScriptDomain.data());
    }
    return reader.integer_value();
}

Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), kScriptDomain.data());
    }
    return reader.bool_value();
}

std::string trim_copy(std::string_view text) {
    size_t first = 0;
    while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) {
        ++first;
    }

    size_t last = text.size();
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) {
        --last;
    }

    return std::string(text.substr(first, last - first));
}

std::vector<std::string> split_csv_values(std::string_view text) {
    std::vector<std::string> values;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t comma = text.find(',', start);
        const size_t end = comma == std::string_view::npos ? text.size() : comma;
        auto token = trim_copy(text.substr(start, end - start));
        if (!token.empty()) {
            values.push_back(std::move(token));
        }
        if (comma == std::string_view::npos) {
            break;
        }
        start = comma + 1;
    }
    return values;
}

std::vector<std::string> split_csv_tokens(std::string_view text) {
    auto values = split_csv_values(text);
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    return values;
}

std::string task_state_name(WorkbenchTaskState state) {
    switch (state) {
        case WorkbenchTaskState::Queued:
            return "queued";
        case WorkbenchTaskState::Running:
            return "running";
        case WorkbenchTaskState::Completed:
            return "completed";
        case WorkbenchTaskState::Failed:
            return "failed";
        case WorkbenchTaskState::Cancelled:
            return "cancelled";
        default:
            return "queued";
    }
}

std::string batch_template_source_name(WorkbenchBatchTemplateSource source) {
    switch (source) {
        case WorkbenchBatchTemplateSource::BuiltIn:
            return "built_in";
        case WorkbenchBatchTemplateSource::TemplateFile:
            return "template_file";
        default:
            return "built_in";
    }
}

std::string panel_lifecycle_name(WorkbenchPanelLifecycle lifecycle) {
    switch (lifecycle) {
        case WorkbenchPanelLifecycle::Docked:
            return "docked";
        case WorkbenchPanelLifecycle::Floating:
            return "floating";
        case WorkbenchPanelLifecycle::Suspended:
            return "suspended";
        case WorkbenchPanelLifecycle::Closed:
            return "closed";
        default:
            return "docked";
    }
}

std::string surface_layout_mutation_kind_name(WorkbenchSurfaceLayoutMutationKind kind) {
    switch (kind) {
        case WorkbenchSurfaceLayoutMutationKind::Dock:
            return "dock";
        case WorkbenchSurfaceLayoutMutationKind::Float:
            return "float";
        case WorkbenchSurfaceLayoutMutationKind::Suspend:
            return "suspend";
        case WorkbenchSurfaceLayoutMutationKind::Resume:
            return "resume";
        case WorkbenchSurfaceLayoutMutationKind::Focus:
            return "focus";
        default:
            return "dock";
    }
}

std::string template_var_type_name(automation::TemplateVar::Type type) {
    switch (type) {
        case automation::TemplateVar::Type::String:
            return "string";
        case automation::TemplateVar::Type::Int:
            return "int";
        case automation::TemplateVar::Type::Float:
            return "float";
        case automation::TemplateVar::Type::Bool:
            return "bool";
        case automation::TemplateVar::Type::FilePath:
            return "filepath";
        case automation::TemplateVar::Type::Choice:
            return "choice";
        default:
            return "string";
    }
}

Result<WorkbenchBatchTemplateSource> parse_batch_template_source_name(std::string_view name) {
    if (name.empty() || name == "built_in") {
        return WorkbenchBatchTemplateSource::BuiltIn;
    }
    if (name == "template_file") {
        return WorkbenchBatchTemplateSource::TemplateFile;
    }
    return Status::parse_error("unknown batch template source: " + std::string(name),
                               kScriptDomain.data());
}

Result<WorkbenchDockPlacement> parse_dock_placement_name(std::string_view name) {
    if (name.empty() || name == "root") {
        return WorkbenchDockPlacement::Root;
    }
    if (name == "left") {
        return WorkbenchDockPlacement::Left;
    }
    if (name == "right") {
        return WorkbenchDockPlacement::Right;
    }
    if (name == "top") {
        return WorkbenchDockPlacement::Top;
    }
    if (name == "bottom") {
        return WorkbenchDockPlacement::Bottom;
    }
    if (name == "center") {
        return WorkbenchDockPlacement::Center;
    }
    if (name == "tab") {
        return WorkbenchDockPlacement::Tab;
    }
    if (name == "floating") {
        return WorkbenchDockPlacement::Floating;
    }
    return Status::parse_error("unknown dock placement: " + std::string(name),
                               kScriptDomain.data());
}

Result<WorkbenchReviewState> parse_review_state_name(std::string_view name) {
    if (name == "draft") return WorkbenchReviewState::Draft;
    if (name == "pending") return WorkbenchReviewState::Pending;
    if (name == "changes_requested") return WorkbenchReviewState::ChangesRequested;
    if (name == "approved") return WorkbenchReviewState::Approved;
    if (name == "archived") return WorkbenchReviewState::Archived;
    return Status::parse_error("unknown review state: " + std::string(name), kScriptDomain.data());
}

WorkbenchDeliveryRequest parse_delivery_request(const std::vector<automation::ScriptValue>& args,
                                                size_t label_index,
                                                size_t first_flag_index) {
    WorkbenchDeliveryRequest request;
    request.label =
        args.size() > label_index ? automation::script_to_string(args[label_index]) : std::string{};
    request.include_bindings =
        args.size() > first_flag_index ? automation::script_to_bool(args[first_flag_index], true) : true;
    request.include_revisions =
        args.size() > first_flag_index + 1 ? automation::script_to_bool(args[first_flag_index + 1], true)
                                           : true;
    request.include_bridge_contracts =
        args.size() > first_flag_index + 2 ? automation::script_to_bool(args[first_flag_index + 2], true)
                                           : true;
    request.include_runner_snapshot =
        args.size() > first_flag_index + 3 ? automation::script_to_bool(args[first_flag_index + 3], true)
                                           : true;
    return request;
}

std::string task_runner_state_name(automation::TaskRunnerState state) {
    switch (state) {
        case automation::TaskRunnerState::Stopped:
            return "stopped";
        case automation::TaskRunnerState::Starting:
            return "starting";
        case automation::TaskRunnerState::Idle:
            return "idle";
        case automation::TaskRunnerState::Busy:
            return "busy";
        case automation::TaskRunnerState::Stopping:
            return "stopping";
        case automation::TaskRunnerState::Faulted:
            return "faulted";
        default:
            return "stopped";
    }
}

Result<std::vector<std::string>> parse_string_array_argument(std::string_view text,
                                                             std::string_view field_name) {
    const auto trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return std::vector<std::string>{};
    }
    if (trimmed.front() != '[') {
        return split_csv_values(trimmed);
    }

    JsonReader reader(trimmed);
    if (reader.next() != JsonReader::Token::ArrayBegin) {
        return Status::parse_error(std::string(field_name) + " must be a JSON array",
                                   kScriptDomain.data());
    }

    std::vector<std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            break;
        }
        if (token != JsonReader::Token::String) {
            return Status::parse_error(std::string(field_name) + " array items must be strings",
                                       kScriptDomain.data());
        }
        values.emplace_back(reader.string_value());
    }
    if (reader.has_error()) {
        return Status::parse_error(reader.error_message(), kScriptDomain.data());
    }
    return values;
}

Result<std::unordered_map<std::string, std::string>> parse_string_map_argument(
    std::string_view text,
    std::string_view field_name) {
    const auto trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return std::unordered_map<std::string, std::string>{};
    }
    if (trimmed.front() != '{') {
        std::unordered_map<std::string, std::string> values;
        for (const auto& entry : split_csv_values(trimmed)) {
            const auto separator = entry.find('=');
            if (separator == std::string::npos) {
                return Status::parse_error(std::string(field_name) +
                                               " csv entries must use key=value syntax",
                                           kScriptDomain.data());
            }
            auto key = trim_copy(std::string_view(entry).substr(0, separator));
            auto value = trim_copy(std::string_view(entry).substr(separator + 1));
            if (key.empty()) {
                return Status::parse_error(std::string(field_name) +
                                               " csv entries cannot use an empty key",
                                           kScriptDomain.data());
            }
            values[std::move(key)] = std::move(value);
        }
        return values;
    }

    JsonReader reader(trimmed);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error(std::string(field_name) + " must be a JSON object",
                                   kScriptDomain.data());
    }

    std::unordered_map<std::string, std::string> values;
    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error(std::string(field_name) + " object keys must be strings",
                                       kScriptDomain.data());
        }
        const std::string key(reader.string_value());
        if (reader.next() != JsonReader::Token::String) {
            return Status::parse_error(std::string(field_name) +
                                           " object values must be strings",
                                       kScriptDomain.data());
        }
        values[key] = std::string(reader.string_value());
    }
    if (reader.has_error()) {
        return Status::parse_error(reader.error_message(), kScriptDomain.data());
    }
    return values;
}

std::string diagnostic_severity_name(WorkbenchDiagnosticSeverity severity) {
    switch (severity) {
        case WorkbenchDiagnosticSeverity::Info:
            return "info";
        case WorkbenchDiagnosticSeverity::Warning:
            return "warning";
        case WorkbenchDiagnosticSeverity::Error:
            return "error";
        case WorkbenchDiagnosticSeverity::Critical:
            return "critical";
        default:
            return "info";
    }
}

std::string recovery_action_kind_name(WorkbenchRecoveryActionKind kind) {
    switch (kind) {
        case WorkbenchRecoveryActionKind::None:
            return "none";
        case WorkbenchRecoveryActionKind::DropBrokenBridge:
            return "drop_broken_bridge";
        case WorkbenchRecoveryActionKind::RetryTask:
            return "retry_task";
        case WorkbenchRecoveryActionKind::RedockPanel:
            return "redock_panel";
        case WorkbenchRecoveryActionKind::RebuildDockTree:
            return "rebuild_dock_tree";
        default:
            return "none";
    }
}

void write_status(JsonWriter& writer, const Status& status) {
    writer.begin_object();
    writer.write("ok", status.ok());
    writer.write("code", status_code_name(status.code()));
    writer.write("message", status.message());
    writer.write("domain", status.domain());
    writer.end_object();
}

void write_diagnostic_summary(JsonWriter& writer, const WorkbenchDiagnosticReport& report) {
    i64 info = 0;
    i64 warnings = 0;
    i64 errors = 0;
    i64 critical = 0;

    writer.begin_object();
    writer.write("report_id", report.report_id.to_string());
    writer.write("generated_at_ms", report.generated_at_ms);
    writer.write("layout_revision", report.layout_revision);
    writer.write("healthy", report.healthy());
    writer.write("issue_count", static_cast<i64>(report.issues.size()));
    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : report.issues) {
        switch (issue.severity) {
            case WorkbenchDiagnosticSeverity::Info:
                ++info;
                break;
            case WorkbenchDiagnosticSeverity::Warning:
                ++warnings;
                break;
            case WorkbenchDiagnosticSeverity::Error:
                ++errors;
                break;
            case WorkbenchDiagnosticSeverity::Critical:
                ++critical;
                break;
        }

        writer.begin_object();
        writer.write("issue_id", issue.issue_id.to_string());
        writer.write("severity", diagnostic_severity_name(issue.severity));
        writer.write("suggested_action", recovery_action_kind_name(issue.suggested_action));
        writer.write("object_id", issue.object_id.to_string());
        writer.write("code", issue.code);
        writer.write("message", issue.message);
        writer.end_object();
    }
    writer.end_array();
    writer.write("info_count", info);
    writer.write("warning_count", warnings);
    writer.write("error_count", errors);
    writer.write("critical_count", critical);
    writer.end_object();
}

void write_recovery_plan(JsonWriter& writer, const WorkbenchRecoveryPlan& plan) {
    writer.begin_object();
    writer.write("plan_id", plan.plan_id.to_string());
    writer.write("report_id", plan.report_id.to_string());
    writer.write("action_count", static_cast<i64>(plan.actions.size()));
    writer.key("actions");
    writer.begin_array();
    for (const auto& action : plan.actions) {
        writer.begin_object();
        writer.write("kind", recovery_action_kind_name(action.kind));
        writer.write("subject_id", action.subject_id.to_string());
        writer.write("note", action.note);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
}

void write_dock_tree_recovery(JsonWriter& writer, const WorkbenchDockTreeRecoveryDiff& diff) {
    writer.begin_object();
    writer.write("rebuild_planned", diff.rebuild_planned);
    writer.write("rebuild_executed", diff.rebuild_executed);
    writer.write("stale_node_count", static_cast<i64>(diff.stale_node_count));
    writer.write("repaired_stale_panel_binding_count",
                 static_cast<i64>(diff.repaired_stale_panel_binding_count));
    writer.write("focused_panel_id_before", diff.focused_panel_id_before.to_string());
    writer.write("focused_panel_id_after", diff.focused_panel_id_after.to_string());
    writer.write("focused_panel_changed", diff.focused_panel_changed);
    writer.write("before_dock_node_count", static_cast<i64>(diff.before.dock_node_count));
    writer.write("after_dock_node_count", static_cast<i64>(diff.after.dock_node_count));
    writer.write("before_docked_panel_count", static_cast<i64>(diff.before.docked_panel_count));
    writer.write("after_docked_panel_count", static_cast<i64>(diff.after.docked_panel_count));
    writer.write("before_floating_panel_count", static_cast<i64>(diff.before.floating_panel_count));
    writer.write("after_floating_panel_count", static_cast<i64>(diff.after.floating_panel_count));
    writer.write("before_suspended_panel_count", static_cast<i64>(diff.before.suspended_panel_count));
    writer.write("after_suspended_panel_count", static_cast<i64>(diff.after.suspended_panel_count));
    writer.end_object();
}

std::string serialize_recovery_cycle_json(const WorkbenchRecoveryCycle& cycle) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("cycle_id", cycle.cycle_id.to_string());
    writer.write("started_at_ms", cycle.started_at_ms);
    writer.write("finished_at_ms", cycle.finished_at_ms);
    writer.write("apply_requested", cycle.apply_requested);
    writer.write("recovery_applied", cycle.recovery_applied);
    writer.write("bundle_path", cycle.bundle_path);
    writer.key("apply_status");
    write_status(writer, cycle.apply_status);
    writer.key("diagnostic");
    write_diagnostic_summary(writer, cycle.diagnostic);
    writer.key("recovery");
    write_recovery_plan(writer, cycle.recovery);
    writer.key("dock_tree_recovery");
    if (cycle.dock_tree_recovery.has_value()) {
        write_dock_tree_recovery(writer, cycle.dock_tree_recovery.value());
    } else {
        writer.value_null();
    }
    writer.key("governance");
    writer.begin_object();
    writer.write("label", cycle.governance.label);
    writer.write("exported_at_ms", cycle.governance.exported_at_ms);
    writer.write("snapshot_id", cycle.governance.snapshot.snapshot_id.to_string());
    writer.write("workspace_key", cycle.governance.snapshot.workspace_key);
    writer.write("layout_revision", cycle.governance.snapshot.revision);
    writer.write("audit_count", static_cast<i64>(cycle.governance.audits.size()));
    writer.write("task_count", static_cast<i64>(cycle.governance.tasks.size()));
    writer.end_object();
    writer.end_object();
    return writer.to_string();
}

void write_revision(JsonWriter& writer, const WorkbenchGovernanceRevision& revision) {
    writer.begin_object();
    writer.write("revision_id", revision.revision_id.to_string());
    writer.write("workflow_session_id", revision.workflow_session_id.to_string());
    writer.write("revision", revision.revision);
    writer.write("created_at_ms", revision.created_at_ms);
    writer.write("layout_revision", revision.layout_revision);
    writer.write("workflow_key", revision.workflow_key);
    writer.write("actor", revision.actor);
    writer.write("kind", static_cast<i64>(revision.kind));
    writer.write("non_destructive", revision.non_destructive);
    writer.write("rolled_back", revision.rolled_back);
    writer.write("recovery_applied", revision.recovery_applied);
    writer.write("bundle_path", revision.bundle_path);
    writer.write("note", revision.note);
    writer.end_object();
}

void write_string_array(JsonWriter& writer, const std::vector<std::string>& values);

WorkbenchSurfaceCacheState binding_cache_for_json(const WorkbenchWorkspaceBinding& binding) {
    WorkbenchSurfaceCacheState cache = binding.cache;
    if (cache.panel_id.is_nil()) {
        cache.panel_id = binding.panel_id;
    }
    if (cache.binding_entry_id.is_nil()) {
        cache.binding_entry_id = binding.entry_id;
    }
    if (cache.primary_path.empty()) {
        cache.primary_path = binding.primary_path;
    }
    if (cache.recovery_path.empty()) {
        cache.recovery_path = binding.recovery_path;
    }
    if (!cache.modified.has_value()) {
        cache.modified = binding.modified;
    }
    if (!cache.restore_on_launch.has_value()) {
        cache.restore_on_launch = binding.restore_on_launch;
    }
    if (cache.layout_revision <= 0) {
        cache.layout_revision = binding.layout_revision;
    }
    if (cache.last_sync_ms <= 0) {
        cache.last_sync_ms = binding.last_sync_ms;
    }
    return cache;
}

void write_surface_cache(JsonWriter& writer, const WorkbenchSurfaceCacheState& cache) {
    writer.begin_object();
    writer.write("panel_id", stable_id_to_string(cache.panel_id));
    writer.write("binding_entry_id", stable_id_to_string(cache.binding_entry_id));
    writer.write("cache_key", cache.cache_key);
    writer.write("workspace_key", cache.workspace_key);
    writer.write("kind", cache.kind);
    writer.write("primary_path", cache.primary_path);
    writer.write("recovery_path", cache.recovery_path);
    writer.write("last_sync_ms", cache.last_sync_ms);
    writer.write("layout_revision", cache.layout_revision);
    writer.write("modified", cache.modified.value_or(false));
    writer.write("restore_on_launch", cache.restore_on_launch.value_or(true));
    writer.end_object();
}

void write_binding(JsonWriter& writer,
                   const WorkbenchWorkspaceBinding& binding,
                   const Workbench* workbench) {
    const WorkbenchSurfaceCacheState cache = binding_cache_for_json(binding);

    writer.begin_object();
    writer.write("entry_id", stable_id_to_string(binding.entry_id));
    writer.write("panel_id", stable_id_to_string(binding.panel_id));
    if (workbench != nullptr) {
        if (const auto* panel = workbench->panel(binding.panel_id); panel != nullptr) {
            writer.write("panel_key", panel->panel_key);
            writer.write("panel_title", panel->title);
            writer.write("panel_lifecycle", panel_lifecycle_name(panel->lifecycle));
        }
    }
    writer.write("binding_key", binding.binding_key);
    writer.write("module", binding.module);
    writer.write("surface", binding.surface);
    writer.write("kind", binding.kind);
    writer.write("primary_path", cache.primary_path);
    writer.write("recovery_path", cache.recovery_path);
    writer.write("modified", cache.modified.value_or(false));
    writer.write("restore_on_launch", cache.restore_on_launch.value_or(true));
    writer.write("last_sync_ms", binding.last_sync_ms);
    writer.write("layout_revision", binding.layout_revision);
    writer.key("cache");
    write_surface_cache(writer, cache);
    writer.key("tags");
    write_string_array(writer, binding.tags);
    writer.end_object();
}

void write_deployment(JsonWriter& writer, const WorkbenchManifestDeployment& deployment) {
    writer.begin_object();
    writer.write("deployment_id", deployment.deployment_id.to_string());
    writer.write("manifest_id", deployment.manifest_id.to_string());
    writer.write("revision_id", deployment.revision_id.to_string());
    writer.write("recovery_cycle_id", deployment.recovery_cycle_id.to_string());
    writer.write("manifest_key", deployment.manifest_key);
    writer.write("actor", deployment.actor);
    writer.write("workspace_key", deployment.workspace_key);
    writer.write("manifest_version", deployment.manifest_version.to_string());
    writer.write("applied_at_ms", deployment.applied_at_ms);
    writer.write("layout_revision", deployment.layout_revision);
    writer.write("diagnostics_healthy", deployment.diagnostics_healthy);
    writer.write("recovery_applied", deployment.recovery_applied);
    writer.write("governance_bundle_path", deployment.governance_bundle_path);
    writer.end_object();
}

void write_runner_snapshot(JsonWriter& writer, const automation::TaskRunnerSnapshot& snapshot) {
    writer.begin_object();
    writer.write("state", task_runner_state_name(snapshot.state));
    writer.write("running", snapshot.running);
    writer.write("busy", snapshot.busy);
    writer.write("pending_count", static_cast<i64>(snapshot.pending_count));
    writer.write("completed_count", static_cast<i64>(snapshot.completed_count));
    writer.write("failed_count", static_cast<i64>(snapshot.failed_count));
    writer.write("active_task_name", snapshot.active_task_name);
    writer.write("last_error", snapshot.last_error);
    writer.write("last_transition_ms", snapshot.last_transition_ms);
    writer.end_object();
}

void write_string_array(JsonWriter& writer, const std::vector<std::string>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

std::string serialize_scene_switch_result_json(const WorkbenchSceneSwitchResult& result) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("scene_id", stable_id_to_string(result.scene_id));
    writer.write("scene_key", result.scene_key);
    writer.write("display_name", result.display_name);
    writer.write("workspace_key", result.workspace_key);
    writer.write("switched_at_ms", result.switched_at_ms);
    writer.write("layout_revision", result.layout_revision);
    writer.write("binding_count", static_cast<i64>(result.binding_count));
    writer.end_object();
    return writer.to_string();
}

void write_id_array(JsonWriter& writer, const std::vector<StableId>& values) {
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value.to_string());
    }
    writer.end_array();
}

std::string serialize_surface_layout_mutation_result_json(
    const WorkbenchSurfaceLayoutMutationResult& result) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("panel_id", stable_id_to_string(result.panel_id));
    writer.write("dock_node_id", stable_id_to_string(result.dock_node_id));
    writer.write("panel_key", result.panel_key);
    writer.write("kind", surface_layout_mutation_kind_name(result.kind));
    writer.write("layout_revision", result.layout_revision);
    writer.write("lifecycle", panel_lifecycle_name(result.lifecycle));
    writer.write("visible", result.visible);
    writer.write("focused", result.focused);
    writer.key("tab_group_panel_ids");
    write_id_array(writer, result.tab_group_panel_ids);
    writer.key("revision");
    write_revision(writer, result.revision);
    writer.end_object();
    return writer.to_string();
}

void write_task(JsonWriter& writer, const WorkbenchTaskStateInfo& task) {
    writer.begin_object();
    writer.write("task_id", task.id.to_string());
    writer.write("name", task.name);
    writer.write("batch_key", task.batch_key);
    writer.write("state", task_state_name(task.state));
    writer.write("progress", static_cast<f64>(task.progress));
    writer.write("created_at_ms", task.created_at_ms);
    writer.write("updated_at_ms", task.updated_at_ms);
    writer.write("completed_at_ms", task.completed_at_ms);
    writer.write("retryable", task.retryable);
    writer.write("detail", task.detail);
    writer.write("last_error", task.last_error);
    writer.key("scope_panel_ids");
    write_id_array(writer, task.scope_panel_ids);
    writer.end_object();
}

Result<std::string> serialize_manifest_list_json(std::vector<WorkbenchManifest> manifests) {
    std::sort(manifests.begin(), manifests.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.manifest_key != rhs.manifest_key) {
            return lhs.manifest_key < rhs.manifest_key;
        }
        return lhs.manifest_id < rhs.manifest_id;
    });

    std::string json = "{\"manifest_count\":";
    json += std::to_string(manifests.size());
    json += ",\"manifests\":[";
    for (size_t index = 0; index < manifests.size(); ++index) {
        auto manifest_json = serialize_workbench_manifest(manifests[index]);
        if (!manifest_json.ok()) {
            return manifest_json.error();
        }
        if (index > 0) {
            json.push_back(',');
        }
        json += manifest_json.value();
    }
    json += "]}";
    return json;
}

std::string serialize_deployment_list_json(std::vector<WorkbenchManifestDeployment> deployments) {
    std::sort(deployments.begin(), deployments.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.applied_at_ms != rhs.applied_at_ms) {
            return lhs.applied_at_ms < rhs.applied_at_ms;
        }
        return lhs.deployment_id < rhs.deployment_id;
    });

    JsonWriter writer;
    writer.begin_object();
    writer.write("deployment_count", static_cast<i64>(deployments.size()));
    writer.key("deployments");
    writer.begin_array();
    for (const auto& deployment : deployments) {
        write_deployment(writer, deployment);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

void write_batch_template_variable(JsonWriter& writer, const automation::TemplateVar& var) {
    writer.begin_object();
    writer.write("name", var.name);
    writer.write("description", var.description);
    writer.write("default_value", var.default_value);
    writer.write("type", template_var_type_name(var.type));
    writer.key("choices");
    write_string_array(writer, var.choices);
    writer.end_object();
}

std::string serialize_runner_snapshot_json(const automation::TaskRunnerSnapshot& snapshot) {
    JsonWriter writer;
    write_runner_snapshot(writer, snapshot);
    return writer.to_string();
}

Result<std::string> serialize_batch_template_catalog_json() {
    auto descriptors = list_workbench_batch_templates();
    std::sort(descriptors.begin(), descriptors.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.template_key < rhs.template_key;
    });

    JsonWriter writer;
    writer.begin_object();
    writer.write("template_count", static_cast<i64>(descriptors.size()));
    writer.key("templates");
    writer.begin_array();
    for (const auto& descriptor : descriptors) {
        auto tmpl = load_workbench_batch_template(descriptor.template_key,
                                                  descriptor.source,
                                                  descriptor.template_path);
        if (!tmpl.ok()) {
            return tmpl.error();
        }

        writer.begin_object();
        writer.write("template_key", descriptor.template_key);
        writer.write("display_name", descriptor.display_name);
        writer.write("description", descriptor.description);
        writer.write("template_path", descriptor.template_path);
        writer.write("version", descriptor.version.to_string());
        writer.write("source", batch_template_source_name(descriptor.source));
        writer.write("retryable", descriptor.retryable);
        writer.write("step_count", static_cast<i64>(tmpl.value().step_count()));
        writer.key("variables");
        writer.begin_array();
        for (const auto& var : tmpl.value().variables()) {
            write_batch_template_variable(writer, var);
        }
        writer.end_array();
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

std::string serialize_task_list_json(std::vector<WorkbenchTaskStateInfo> tasks) {
    std::sort(tasks.begin(), tasks.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.created_at_ms != rhs.created_at_ms) {
            return lhs.created_at_ms < rhs.created_at_ms;
        }
        return lhs.id < rhs.id;
    });

    JsonWriter writer;
    writer.begin_object();
    writer.write("task_count", static_cast<i64>(tasks.size()));
    writer.key("tasks");
    writer.begin_array();
    for (const auto& task : tasks) {
        write_task(writer, task);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

std::string serialize_task_json(const WorkbenchTaskStateInfo& task) {
    JsonWriter writer;
    write_task(writer, task);
    return writer.to_string();
}

std::string serialize_binding_json(const WorkbenchWorkspaceBinding& binding,
                                   const Workbench* workbench) {
    JsonWriter writer;
    write_binding(writer, binding, workbench);
    return writer.to_string();
}

void write_active_scene(JsonWriter& writer, const WorkbenchActiveSceneState& scene) {
    writer.begin_object();
    writer.write("scene_id", stable_id_to_string(scene.scene_id));
    writer.write("scene_key", scene.scene_key);
    writer.write("display_name", scene.display_name);
    writer.write("workspace_key", scene.workspace_key);
    writer.end_object();
}

std::string serialize_active_scene_json(
    const std::optional<WorkbenchActiveSceneState>& scene) {
    JsonWriter writer;
    if (scene.has_value()) {
        write_active_scene(writer, scene.value());
    } else {
        writer.value_null();
    }
    return writer.to_string();
}

Result<std::optional<WorkbenchActiveSceneState>> deserialize_active_scene_json(
    std::string_view json) {
    JsonReader reader(json);
    const auto token = reader.next();
    if (token == Token::Null) {
        return std::optional<WorkbenchActiveSceneState>{};
    }
    if (token != Token::ObjectBegin) {
        return Status::parse_error("active_scene JSON must be null or an object",
                                   kScriptDomain.data());
    }

    WorkbenchActiveSceneState scene;
    while (true) {
        const auto item = reader.next();
        if (item == Token::ObjectEnd) {
            break;
        }
        if (item != Token::Key) {
            return Status::parse_error("active_scene expected key", kScriptDomain.data());
        }

        const std::string key(reader.string_value());
        if (key == "scene_id") {
            auto value = read_string(reader, "active_scene.scene_id must be a string");
            if (!value.ok()) {
                return value.error();
            }
            if (!value.value().empty()) {
                auto scene_id = StableId::parse(value.value(), kScriptDomain.data());
                if (!scene_id.ok()) {
                    return scene_id.error();
                }
                scene.scene_id = scene_id.value();
            }
        } else if (key == "scene_key") {
            auto value = read_string(reader, "active_scene.scene_key must be a string");
            if (!value.ok()) {
                return value.error();
            }
            scene.scene_key = std::move(value.value());
        } else if (key == "display_name") {
            auto value = read_string(reader, "active_scene.display_name must be a string");
            if (!value.ok()) {
                return value.error();
            }
            scene.display_name = std::move(value.value());
        } else if (key == "workspace_key") {
            auto value = read_string(reader, "active_scene.workspace_key must be a string");
            if (!value.ok()) {
                return value.error();
            }
            scene.workspace_key = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    return std::optional<WorkbenchActiveSceneState>{std::move(scene)};
}

std::string serialize_binding_list_json(std::vector<WorkbenchWorkspaceBinding> bindings,
                                        const Workbench* workbench) {
    std::sort(bindings.begin(), bindings.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.binding_key != rhs.binding_key) {
            return lhs.binding_key < rhs.binding_key;
        }
        return lhs.entry_id < rhs.entry_id;
    });

    JsonWriter writer;
    writer.begin_object();
    writer.write("binding_count", static_cast<i64>(bindings.size()));
    writer.key("bindings");
    writer.begin_array();
    for (const auto& binding : bindings) {
        write_binding(writer, binding, workbench);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

std::string serialize_binding_import_json(const WorkbenchLifecycleBindingImportResult& result,
                                          std::vector<WorkbenchWorkspaceBinding> bindings,
                                          const Workbench* workbench) {
    std::sort(bindings.begin(), bindings.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.binding_key != rhs.binding_key) {
            return lhs.binding_key < rhs.binding_key;
        }
        return lhs.entry_id < rhs.entry_id;
    });

    JsonWriter writer;
    writer.begin_object();
    writer.write("imported_count", static_cast<i64>(result.imported_count));
    writer.write("skipped_stale_entry_count",
                 static_cast<i64>(result.skipped_stale_entry_count));
    writer.write("binding_count", static_cast<i64>(bindings.size()));
    writer.write("active_scene_key", result.active_scene.has_value() ? result.active_scene->scene_key
                                                                     : std::string{});
    writer.key("active_scene");
    if (result.active_scene.has_value()) {
        write_active_scene(writer, result.active_scene.value());
    } else {
        writer.value_null();
    }
    writer.key("bindings");
    writer.begin_array();
    for (const auto& binding : bindings) {
        write_binding(writer, binding, workbench);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

std::string serialize_revision_list_json(std::vector<WorkbenchGovernanceRevision> revisions) {
    std::sort(revisions.begin(), revisions.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.revision != rhs.revision) {
            return lhs.revision < rhs.revision;
        }
        return lhs.revision_id < rhs.revision_id;
    });

    JsonWriter writer;
    writer.begin_object();
    writer.write("revision_count", static_cast<i64>(revisions.size()));
    writer.key("revisions");
    writer.begin_array();
    for (const auto& revision : revisions) {
        write_revision(writer, revision);
    }
    writer.end_array();
    writer.end_object();
    return writer.to_string();
}

std::string serialize_control_plane_snapshot_json(const WorkbenchControlPlaneSnapshot& snapshot) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("control_plane_id", snapshot.control_plane_id.to_string());
    writer.write("workspace_key", snapshot.workspace_key);
    writer.write("layout_revision", snapshot.layout_revision);
    writer.write("manifest_count", snapshot.manifest_count);
    writer.write("deployment_count", snapshot.deployment_count);
    writer.write("binding_count", snapshot.binding_count);
    writer.write("revision_count", snapshot.revision_count);
    writer.write("bridge_count", snapshot.bridge_count);
    writer.write("task_count", snapshot.task_count);
    writer.write("collaboration_thread_count", snapshot.collaboration_thread_count);
    writer.write("collaboration_pending_review_count",
                 snapshot.collaboration_pending_review_count);
    writer.write("collaboration_entry_count", snapshot.collaboration_entry_count);
    writer.write("background_running", snapshot.background_running);
    writer.write("background_busy", snapshot.background_busy);
    writer.write("last_runner_error", snapshot.last_runner_error);
    writer.key("latest_deployment");
    if (snapshot.latest_deployment.has_value()) {
        write_deployment(writer, snapshot.latest_deployment.value());
    } else {
        writer.value_null();
    }
    writer.key("latest_revision");
    if (snapshot.latest_revision.has_value()) {
        write_revision(writer, snapshot.latest_revision.value());
    } else {
        writer.value_null();
    }
    writer.key("runner_snapshot");
    write_runner_snapshot(writer, snapshot.runner_snapshot);
    writer.end_object();
    return writer.to_string();
}

Result<std::string> serialize_collaboration_view(
    std::string_view workspace_key,
    std::vector<WorkbenchCollaborationThread> threads,
    std::vector<WorkbenchCollaborationEntry> entries) {
    WorkbenchCollaborationSnapshot snapshot;
    snapshot.snapshot_id = StableId::generate();
    snapshot.workspace_key = workspace_key.empty() ? "default" : std::string(workspace_key);
    snapshot.exported_at_ms = 0;
    snapshot.threads = std::move(threads);
    snapshot.entries = std::move(entries);
    return serialize_workbench_collaboration_snapshot(snapshot);
}

Result<StableId> resolve_thread_id(const WorkbenchControlPlane* control_plane,
                                   std::string_view thread_key) {
    if (control_plane == nullptr) {
        return Status::failed_precondition("control plane is not attached", kScriptDomain.data());
    }
    if (thread_key.empty()) {
        return Status::invalid_argument("thread_key cannot be empty", kScriptDomain.data());
    }

    const auto thread = control_plane->collaboration().thread_by_key(thread_key);
    if (!thread.has_value()) {
        return Status::not_found("collaboration thread not found", kScriptDomain.data());
    }
    return thread->thread_id;
}

Result<StableId> resolve_panel_id(const WorkbenchControlPlane* control_plane,
                                  std::string_view panel_key) {
    if (control_plane == nullptr) {
        return Status::failed_precondition("control plane is not attached", kScriptDomain.data());
    }
    if (panel_key.empty()) {
        return Status::invalid_argument("panel_key cannot be empty", kScriptDomain.data());
    }
    auto workbench = control_plane->workbench();
    if (!workbench) {
        return Status::failed_precondition("workbench is not attached", kScriptDomain.data());
    }
    const auto* panel = workbench->panel_by_key(panel_key);
    if (panel == nullptr) {
        return Status::not_found("workbench panel not found: " + std::string(panel_key),
                                 kScriptDomain.data());
    }
    return panel->id;
}

Result<StableId> parse_task_id_argument(const std::vector<automation::ScriptValue>& args,
                                        size_t index,
                                        std::string_view field_name) {
    const std::string task_id_text =
        args.size() > index ? automation::script_to_string(args[index]) : std::string{};
    if (task_id_text.empty()) {
        return Status::invalid_argument(std::string(field_name) + " cannot be empty",
                                        kScriptDomain.data());
    }
    auto task_id = StableId::parse(task_id_text, kScriptDomain.data());
    if (!task_id.ok()) {
        return Status::parse_error(std::string(field_name) + " must be a valid stable id",
                                   kScriptDomain.data());
    }
    return task_id.value();
}

Result<WorkbenchManifest> parse_manifest_argument(
    const std::vector<automation::ScriptValue>& args,
    size_t index,
    std::string_view field_name) {
    const std::string manifest_json =
        args.size() > index ? automation::script_to_string(args[index]) : std::string{};
    if (manifest_json.empty()) {
        return Status::invalid_argument(std::string(field_name) + " cannot be empty",
                                        kScriptDomain.data());
    }

    auto manifest = deserialize_workbench_manifest(manifest_json);
    if (!manifest.ok()) {
        return manifest.error();
    }
    return manifest.value();
}

std::optional<WorkbenchManifestDeployment> latest_deployment_for_manifest_key(
    const WorkbenchControlPlane* control_plane,
    std::string_view manifest_key) {
    if (control_plane == nullptr || manifest_key.empty()) {
        return std::nullopt;
    }

    const auto deployments = control_plane->manifest_controller().deployments();
    for (auto it = deployments.rbegin(); it != deployments.rend(); ++it) {
        if (it->manifest_key == manifest_key) {
            return *it;
        }
    }
    return std::nullopt;
}

std::optional<WorkbenchGovernanceRevision> latest_revision_for_control_plane(
    const WorkbenchControlPlane* control_plane) {
    if (control_plane == nullptr) {
        return std::nullopt;
    }
    return control_plane->session().latest_revision();
}

} // namespace

WorkbenchScriptApiBridge::WorkbenchScriptApiBridge(std::shared_ptr<Workbench> workbench,
                                                   WorkbenchAutomationBridge* automation_bridge)
    : workbench_(std::move(workbench))
    , automation_bridge_(automation_bridge) {}

void WorkbenchScriptApiBridge::attach_automation_bridge(WorkbenchAutomationBridge* automation_bridge) {
    automation_bridge_ = automation_bridge;
}

void WorkbenchScriptApiBridge::attach_control_plane(WorkbenchControlPlane* control_plane) {
    control_plane_ = control_plane;
}

WorkbenchAutomationBridge* WorkbenchScriptApiBridge::automation_bridge() const {
    return automation_bridge_;
}

WorkbenchControlPlane* WorkbenchScriptApiBridge::control_plane() const {
    return control_plane_;
}

std::shared_ptr<Workbench> WorkbenchScriptApiBridge::workbench() const {
    return workbench_;
}

void WorkbenchScriptApiBridge::register_functions(automation::ScriptAPI& api) const {
    const auto run_layout_mutation =
        [control_plane = control_plane_](WorkbenchSurfaceLayoutMutationRequest request,
                                         std::string_view note,
                                         std::string_view bundle_path)
            -> Result<automation::ScriptValue> {
        if (control_plane == nullptr) {
            return Status::failed_precondition("control plane is not attached",
                                               kScriptDomain.data());
        }

        auto result = control_plane->session().apply_surface_layout_mutation(
            request,
            note,
            bundle_path);
        if (!result.ok()) {
            return result.error();
        }
        return automation::ScriptValue{
            serialize_surface_layout_mutation_result_json(result.value())};
    };

    api.register_function({
        "workbench.list_batch_templates",
        "Serialize the available workbench batch templates",
        "workbench",
        {},
        {},
        "string",
        [](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            auto json = serialize_batch_template_catalog_json();
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.runner_snapshot",
        "Serialize the background task runner snapshot",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            return automation::ScriptValue{serialize_runner_snapshot_json(
                control_plane->session().task_runner().snapshot())};
        }
    });

    api.register_function({
        "workbench.list_tasks",
        "Serialize all registered background workbench tasks",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto workbench = control_plane->workbench();
            if (!workbench) {
                return Status::failed_precondition("workbench is not attached",
                                                   kScriptDomain.data());
            }
            return automation::ScriptValue{serialize_task_list_json(workbench->tasks())};
        }
    });

    api.register_function({
        "workbench.get_task",
        "Serialize one registered background workbench task",
        "workbench",
        {"task_id"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto task_id = parse_task_id_argument(args, 0, "task_id");
            if (!task_id.ok()) {
                return task_id.error();
            }
            auto task = control_plane->session().task_state(task_id.value());
            if (!task.ok()) {
                return task.error();
            }
            return automation::ScriptValue{serialize_task_json(task.value())};
        }
    });

    api.register_function({
        "workbench.wait_task",
        "Wait for one registered background workbench task to reach a terminal state",
        "workbench",
        {"task_id", "timeout_ms"},
        {"string", "int"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto task_id = parse_task_id_argument(args, 0, "task_id");
            if (!task_id.ok()) {
                return task_id.error();
            }
            const i64 timeout_ms =
                args.size() > 1 ? automation::script_to_int(args[1], 0) : 0;
            auto task = control_plane->session().wait_for_task(task_id.value(), timeout_ms);
            if (!task.ok()) {
                return task.error();
            }
            return automation::ScriptValue{serialize_task_json(task.value())};
        }
    });

    api.register_function({
        "workbench.retry_task",
        "Retry one failed or cancelled background workbench task",
        "workbench",
        {"task_id"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto task_id = parse_task_id_argument(args, 0, "task_id");
            if (!task_id.ok()) {
                return task_id.error();
            }
            auto status = control_plane->session().retry_task(task_id.value());
            if (!status.ok()) {
                return status;
            }
            auto task = control_plane->session().task_state(task_id.value());
            if (!task.ok()) {
                return task.error();
            }
            return automation::ScriptValue{serialize_task_json(task.value())};
        }
    });

    api.register_function({
        "workbench.forget_task",
        "Forget a terminal background workbench task",
        "workbench",
        {"task_id"},
        {"string"},
        "bool",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto task_id = parse_task_id_argument(args, 0, "task_id");
            if (!task_id.ok()) {
                return task_id.error();
            }
            auto status = control_plane->session().forget_task(task_id.value());
            if (!status.ok()) {
                return status;
            }
            return automation::ScriptValue{true};
        }
    });

    api.register_function({
        "workbench.enqueue_batch",
        "Queue a background workbench batch task",
        "workbench",
        {"template_key", "task_name", "batch_key", "scope_panel_keys", "input_files",
         "variables", "retryable", "workflow_key", "template_source", "template_path"},
        {"string", "string", "string", "string", "string",
         "string", "bool", "string", "string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            const std::string template_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (template_key.empty()) {
                return Status::invalid_argument("template_key cannot be empty",
                                               kScriptDomain.data());
            }

            const std::string task_name =
                args.size() > 1 ? automation::script_to_string(args[1]) : std::string{};
            const std::string batch_key =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            const std::string scope_panel_keys_text =
                args.size() > 3 ? automation::script_to_string(args[3]) : std::string{};
            const std::string input_files_text =
                args.size() > 4 ? automation::script_to_string(args[4]) : std::string{};
            const std::string variables_text =
                args.size() > 5 ? automation::script_to_string(args[5]) : std::string{};
            const bool retryable =
                args.size() > 6 ? automation::script_to_bool(args[6], true) : true;
            const std::string workflow_key =
                args.size() > 7 ? automation::script_to_string(args[7]) : std::string{};
            const std::string template_source_name =
                args.size() > 8 ? automation::script_to_string(args[8], "built_in")
                                : std::string("built_in");
            const std::string template_path =
                args.size() > 9 ? automation::script_to_string(args[9]) : std::string{};

            auto template_source = parse_batch_template_source_name(template_source_name);
            if (!template_source.ok()) {
                return template_source.error();
            }

            auto scope_panel_keys = parse_string_array_argument(scope_panel_keys_text,
                                                                "scope_panel_keys");
            if (!scope_panel_keys.ok()) {
                return scope_panel_keys.error();
            }

            auto input_files = parse_string_array_argument(input_files_text, "input_files");
            if (!input_files.ok()) {
                return input_files.error();
            }

            auto variables = parse_string_map_argument(variables_text, "variables");
            if (!variables.ok()) {
                return variables.error();
            }

            auto tmpl = load_workbench_batch_template(template_key,
                                                      template_source.value(),
                                                      template_path);
            if (!tmpl.ok()) {
                return tmpl.error();
            }

            WorkbenchBatchRequest request;
            request.task_name = task_name.empty() ? tmpl.value().name() : task_name;
            request.batch_key = batch_key.empty() ? tmpl.value().name() : batch_key;
            request.input_files = std::move(input_files.value());
            request.variables = std::move(variables.value());
            request.retryable = retryable;

            for (const auto& panel_key : scope_panel_keys.value()) {
                auto panel_id = resolve_panel_id(control_plane, panel_key);
                if (!panel_id.ok()) {
                    return panel_id.error();
                }
                request.scope_panel_ids.push_back(panel_id.value());
            }

            auto task_id = control_plane->enqueue_batch(tmpl.value(),
                                                        std::move(request),
                                                        workflow_key);
            if (!task_id.ok()) {
                return task_id.error();
            }
            return automation::ScriptValue{task_id.value().to_string()};
        }
    });

    api.register_function({
        "workbench.start_background_processing",
        "Start the background task runner",
        "workbench",
        {},
        {},
        "bool",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto status = control_plane->start_background_processing();
            if (!status.ok()) {
                return status;
            }
            return automation::ScriptValue{true};
        }
    });

    api.register_function({
        "workbench.stop_background_processing",
        "Stop the background task runner",
        "workbench",
        {"drain"},
        {"bool"},
        "bool",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const bool drain =
                args.empty() ? true : automation::script_to_bool(args[0], true);
            auto status = control_plane->stop_background_processing(drain);
            if (!status.ok()) {
                return status;
            }
            return automation::ScriptValue{true};
        }
    });

    api.register_function({
        "workbench.wait_background_idle",
        "Wait until the background task runner has no pending or active work",
        "workbench",
        {"timeout_ms"},
        {"int"},
        "bool",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const i64 timeout_ms =
                args.empty() ? 0 : automation::script_to_int(args[0], 0);
            auto idle = control_plane->session().task_runner().wait_until_idle(timeout_ms);
            if (!idle.ok()) {
                return idle.error();
            }
            return automation::ScriptValue{true};
        }
    });

    api.register_function({
        "workbench.cancel_active_background_task",
        "Cancel the currently running background task",
        "workbench",
        {"reason"},
        {"string"},
        "bool",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const std::string reason =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            auto status = control_plane->session().task_runner().cancel_active(reason);
            if (!status.ok()) {
                return status;
            }
            return automation::ScriptValue{true};
        }
    });

    api.register_function({
        "workbench.dock_panel",
        "Dock an existing workbench panel through the governed layout workflow",
        "workbench",
        {"panel_key", "placement", "relative_panel_key", "split_ratio", "tab_index",
         "note", "workflow_key", "actor", "persist_governance_bundle", "governance_bundle_path"},
        {"string", "string", "string", "float", "int",
         "string", "string", "string", "bool", "string"},
        "string",
        [run_layout_mutation](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string panel_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (panel_key.empty()) {
                return Status::invalid_argument("panel_key cannot be empty", kScriptDomain.data());
            }

            const std::string placement_name =
                args.size() > 1 ? automation::script_to_string(args[1], "root")
                                : std::string("root");
            auto placement = parse_dock_placement_name(placement_name);
            if (!placement.ok()) {
                return placement.error();
            }

            WorkbenchSurfaceLayoutMutationRequest request;
            request.panel_key = panel_key;
            request.kind = WorkbenchSurfaceLayoutMutationKind::Dock;
            request.placement = placement.value();
            request.relative_panel_key =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            request.split_ratio =
                args.size() > 3 ? static_cast<f32>(automation::script_to_float(args[3], 0.5))
                                : 0.5f;
            request.tab_index =
                args.size() > 4 ? static_cast<i32>(automation::script_to_int(args[4], -1)) : -1;
            const std::string note =
                args.size() > 5 ? automation::script_to_string(args[5]) : std::string{};
            request.workflow_key =
                args.size() > 6 ? automation::script_to_string(args[6]) : std::string{};
            request.actor =
                args.size() > 7 ? automation::script_to_string(args[7], "system")
                                : std::string("system");
            request.persist_governance_bundle =
                args.size() > 8 ? automation::script_to_bool(args[8], false) : false;
            const std::string bundle_path =
                args.size() > 9 ? automation::script_to_string(args[9]) : std::string{};
            return run_layout_mutation(std::move(request), note, bundle_path);
        }
    });

    api.register_function({
        "workbench.float_panel",
        "Float an existing workbench panel through the governed layout workflow",
        "workbench",
        {"panel_key", "x", "y", "w", "h",
         "note", "workflow_key", "actor", "persist_governance_bundle", "governance_bundle_path"},
        {"string", "float", "float", "float", "float",
         "string", "string", "string", "bool", "string"},
        "string",
        [run_layout_mutation](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string panel_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (panel_key.empty()) {
                return Status::invalid_argument("panel_key cannot be empty", kScriptDomain.data());
            }

            WorkbenchSurfaceLayoutMutationRequest request;
            request.panel_key = panel_key;
            request.kind = WorkbenchSurfaceLayoutMutationKind::Float;
            request.bounds.x =
                args.size() > 1 ? static_cast<f32>(automation::script_to_float(args[1], 0.0)) : 0.0f;
            request.bounds.y =
                args.size() > 2 ? static_cast<f32>(automation::script_to_float(args[2], 0.0)) : 0.0f;
            request.bounds.w =
                args.size() > 3 ? static_cast<f32>(automation::script_to_float(args[3], 0.0)) : 0.0f;
            request.bounds.h =
                args.size() > 4 ? static_cast<f32>(automation::script_to_float(args[4], 0.0)) : 0.0f;
            const std::string note =
                args.size() > 5 ? automation::script_to_string(args[5]) : std::string{};
            request.workflow_key =
                args.size() > 6 ? automation::script_to_string(args[6]) : std::string{};
            request.actor =
                args.size() > 7 ? automation::script_to_string(args[7], "system")
                                : std::string("system");
            request.persist_governance_bundle =
                args.size() > 8 ? automation::script_to_bool(args[8], false) : false;
            const std::string bundle_path =
                args.size() > 9 ? automation::script_to_string(args[9]) : std::string{};
            return run_layout_mutation(std::move(request), note, bundle_path);
        }
    });

    api.register_function({
        "workbench.suspend_panel",
        "Suspend or resume an existing workbench panel through the governed layout workflow",
        "workbench",
        {"panel_key", "suspend", "note", "workflow_key", "actor",
         "persist_governance_bundle", "governance_bundle_path"},
        {"string", "bool", "string", "string", "string",
         "bool", "string"},
        "string",
        [run_layout_mutation](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string panel_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (panel_key.empty()) {
                return Status::invalid_argument("panel_key cannot be empty", kScriptDomain.data());
            }

            const bool suspend =
                args.size() > 1 ? automation::script_to_bool(args[1], true) : true;
            WorkbenchSurfaceLayoutMutationRequest request;
            request.panel_key = panel_key;
            request.kind = suspend ? WorkbenchSurfaceLayoutMutationKind::Suspend
                                   : WorkbenchSurfaceLayoutMutationKind::Resume;
            const std::string note =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            request.workflow_key =
                args.size() > 3 ? automation::script_to_string(args[3]) : std::string{};
            request.actor =
                args.size() > 4 ? automation::script_to_string(args[4], "system")
                                : std::string("system");
            request.persist_governance_bundle =
                args.size() > 5 ? automation::script_to_bool(args[5], false) : false;
            const std::string bundle_path =
                args.size() > 6 ? automation::script_to_string(args[6]) : std::string{};
            return run_layout_mutation(std::move(request), note, bundle_path);
        }
    });

    api.register_function({
        "workbench.focus_panel",
        "Focus an existing workbench panel through the governed layout workflow",
        "workbench",
        {"panel_key", "note", "workflow_key", "actor",
         "persist_governance_bundle", "governance_bundle_path"},
        {"string", "string", "string", "string",
         "bool", "string"},
        "string",
        [run_layout_mutation](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string panel_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (panel_key.empty()) {
                return Status::invalid_argument("panel_key cannot be empty", kScriptDomain.data());
            }

            WorkbenchSurfaceLayoutMutationRequest request;
            request.panel_key = panel_key;
            request.kind = WorkbenchSurfaceLayoutMutationKind::Focus;
            const std::string note =
                args.size() > 1 ? automation::script_to_string(args[1]) : std::string{};
            request.workflow_key =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            request.actor =
                args.size() > 3 ? automation::script_to_string(args[3], "system")
                                : std::string("system");
            request.persist_governance_bundle =
                args.size() > 4 ? automation::script_to_bool(args[4], false) : false;
            const std::string bundle_path =
                args.size() > 5 ? automation::script_to_string(args[5]) : std::string{};
            return run_layout_mutation(std::move(request), note, bundle_path);
        }
    });

    api.register_function({
        "workbench.capture_scene",
        "Capture the current workbench layout and bindings into a named scene payload",
        "workbench",
        {"scene_key", "display_name"},
        {"string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            const std::string scene_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            const std::string display_name =
                args.size() > 1 ? automation::script_to_string(args[1]) : std::string{};
            auto scene = control_plane->session().capture_scene(scene_key, display_name);
            if (!scene.ok()) {
                return scene.error();
            }

            auto json = control_plane->session().serialize_scene(scene.value());
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.switch_scene",
        "Restore a previously captured workbench scene payload",
        "workbench",
        {"scene_json"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            const std::string scene_json =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (scene_json.empty()) {
                return Status::invalid_argument("scene_json cannot be empty",
                                               kScriptDomain.data());
            }

            auto scene = control_plane->session().deserialize_scene(scene_json);
            if (!scene.ok()) {
                return scene.error();
            }

            auto result = control_plane->session().switch_scene(scene.value());
            if (!result.ok()) {
                return result.error();
            }
            return automation::ScriptValue{serialize_scene_switch_result_json(result.value())};
        }
    });

    api.register_function({
        "workbench.active_scene",
        "Serialize the active workbench scene state as JSON or null when unset",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            return automation::ScriptValue{
                serialize_active_scene_json(control_plane->session().active_scene())};
        }
    });

    api.register_function({
        "workbench.active_scene_key",
        "Return the active workbench scene key",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            return automation::ScriptValue{control_plane->session().active_scene_key()};
        }
    });

    api.register_function({
        "workbench.restore_active_scene",
        "Restore or clear the active workbench scene state from a JSON object or null",
        "workbench",
        {"active_scene_json"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            const std::string active_scene_json =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            const std::string trimmed = trim_copy(active_scene_json);

            std::optional<WorkbenchActiveSceneState> scene;
            if (!trimmed.empty() && trimmed != "null") {
                auto parsed_scene = deserialize_active_scene_json(trimmed);
                if (!parsed_scene.ok()) {
                    return parsed_scene.error();
                }
                scene = std::move(parsed_scene.value());
            }

            auto restored = control_plane->session().restore_active_scene(scene);
            if (!restored.ok()) {
                return restored;
            }
            return automation::ScriptValue{
                serialize_active_scene_json(control_plane->session().active_scene())};
        }
    });

    api.register_function({
        "workbench.list_bindings",
        "Serialize all active workbench session bindings",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            return automation::ScriptValue{serialize_binding_list_json(
                control_plane->session().bindings(),
                control_plane->workbench().get())};
        }
    });

    api.register_function({
        "workbench.get_binding",
        "Serialize one active workbench session binding by binding key",
        "workbench",
        {"binding_key"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const std::string binding_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (binding_key.empty()) {
                return Status::invalid_argument("binding_key cannot be empty",
                                               kScriptDomain.data());
            }
            const auto binding = control_plane->session().binding_by_key(binding_key);
            if (!binding.has_value()) {
                return Status::not_found("workbench binding not found", kScriptDomain.data());
            }
            return automation::ScriptValue{serialize_binding_json(binding.value(),
                                                                  control_plane->workbench().get())};
        }
    });

    api.register_function({
        "workbench.import_lifecycle_bindings",
        "Import workbench bindings and active scene metadata from lifecycle workspace entries",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto imported = control_plane->session().import_lifecycle_workspace_bindings();
            if (!imported.ok()) {
                return imported.error();
            }
            return automation::ScriptValue{serialize_binding_import_json(
                imported.value(),
                control_plane->session().bindings(),
                control_plane->workbench().get())};
        }
    });

    api.register_function({
        "workbench.list_revisions",
        "Serialize all recorded workbench session revisions",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            return automation::ScriptValue{serialize_revision_list_json(
                control_plane->session().revisions())};
        }
    });

    api.register_function({
        "workbench.latest_revision",
        "Serialize the latest recorded workbench session revision",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const auto revision = control_plane->session().latest_revision();
            if (!revision.has_value()) {
                return Status::not_found("workbench revision not found", kScriptDomain.data());
            }

            JsonWriter writer;
            write_revision(writer, revision.value());
            return automation::ScriptValue{writer.to_string()};
        }
    });

    api.register_function({
        "workbench.control_plane_snapshot",
        "Serialize the current workbench control-plane snapshot",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            return automation::ScriptValue{serialize_control_plane_snapshot_json(
                control_plane->snapshot())};
        }
    });

    api.register_function({
        "workbench.list_manifests",
        "Serialize all stored workbench manifests",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto json = serialize_manifest_list_json(control_plane->manifests());
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.get_manifest",
        "Serialize one stored workbench manifest",
        "workbench",
        {"manifest_key"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const std::string manifest_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (manifest_key.empty()) {
                return Status::invalid_argument("manifest_key cannot be empty",
                                               kScriptDomain.data());
            }
            const auto manifest = control_plane->manifest_by_key(manifest_key);
            if (!manifest.has_value()) {
                return Status::not_found("workbench manifest not found", kScriptDomain.data());
            }
            auto json = serialize_workbench_manifest(manifest.value());
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.upsert_manifest",
        "Store or replace one serialized workbench manifest",
        "workbench",
        {"manifest_json"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto manifest = parse_manifest_argument(args, 0, "manifest_json");
            if (!manifest.ok()) {
                return manifest.error();
            }
            auto manifest_id = control_plane->upsert_manifest(std::move(manifest.value()));
            if (!manifest_id.ok()) {
                return manifest_id.error();
            }
            return automation::ScriptValue{manifest_id.value().to_string()};
        }
    });

    api.register_function({
        "workbench.remove_manifest",
        "Remove one stored workbench manifest by key",
        "workbench",
        {"manifest_key"},
        {"string"},
        "bool",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const std::string manifest_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (manifest_key.empty()) {
                return Status::invalid_argument("manifest_key cannot be empty",
                                               kScriptDomain.data());
            }
            auto status = control_plane->remove_manifest_by_key(manifest_key);
            if (!status.ok()) {
                return status;
            }
            return automation::ScriptValue{true};
        }
    });

    api.register_function({
        "workbench.deploy_manifest",
        "Apply one stored workbench manifest by key and serialize the deployment result",
        "workbench",
        {"manifest_key", "note", "governance_bundle_path"},
        {"string", "string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const std::string manifest_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (manifest_key.empty()) {
                return Status::invalid_argument("manifest_key cannot be empty",
                                               kScriptDomain.data());
            }
            const std::string note =
                args.size() > 1 ? automation::script_to_string(args[1]) : std::string{};
            const std::string governance_bundle_path =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            auto deployment =
                control_plane->deploy_manifest_by_key(manifest_key, note, governance_bundle_path);
            if (!deployment.ok()) {
                return deployment.error();
            }
            JsonWriter writer;
            write_deployment(writer, deployment.value());
            return automation::ScriptValue{writer.to_string()};
        }
    });

    api.register_function({
        "workbench.list_deployments",
        "Serialize workbench manifest deployments, optionally filtered by manifest key",
        "workbench",
        {"manifest_key"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const std::string manifest_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            auto deployments = control_plane->manifest_controller().deployments();
            if (!manifest_key.empty()) {
                deployments.erase(
                    std::remove_if(deployments.begin(),
                                   deployments.end(),
                                   [&manifest_key](const auto& deployment) {
                                       return deployment.manifest_key != manifest_key;
                                   }),
                    deployments.end());
            }
            return automation::ScriptValue{serialize_deployment_list_json(std::move(deployments))};
        }
    });

    api.register_function({
        "workbench.latest_deployment",
        "Serialize the latest workbench manifest deployment, optionally by manifest key",
        "workbench",
        {"manifest_key"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            const std::string manifest_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            const auto deployment = manifest_key.empty()
                ? control_plane->manifest_controller().latest_deployment()
                : latest_deployment_for_manifest_key(control_plane, manifest_key);
            if (!deployment.has_value()) {
                return Status::not_found("workbench deployment not found", kScriptDomain.data());
            }
            JsonWriter writer;
            write_deployment(writer, deployment.value());
            return automation::ScriptValue{writer.to_string()};
        }
    });

    api.register_function({
        "workbench.capture_delivery_bundle",
        "Capture the current workbench delivery bundle and serialize it as JSON",
        "workbench",
        {"label", "include_bindings", "include_revisions", "include_bridge_contracts",
         "include_runner_snapshot"},
        {"string", "bool", "bool", "bool", "bool"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            auto bundle = control_plane->capture_delivery_bundle(parse_delivery_request(args, 0, 1));
            if (!bundle.ok()) {
                return bundle.error();
            }

            auto json = control_plane->serialize_delivery_bundle(bundle.value());
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.save_delivery_package",
        "Capture and save a workbench delivery package, returning the saved path",
        "workbench",
        {"label", "path", "include_bindings", "include_revisions", "include_bridge_contracts",
         "include_runner_snapshot"},
        {"string", "string", "bool", "bool", "bool", "bool"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            auto bundle = control_plane->capture_delivery_bundle(parse_delivery_request(args, 0, 2));
            if (!bundle.ok()) {
                return bundle.error();
            }

            const std::string path =
                args.size() > 1 ? automation::script_to_string(args[1]) : std::string{};
            auto saved_path = control_plane->save_delivery_package(bundle.value(), path);
            if (!saved_path.ok()) {
                return saved_path.error();
            }
            return automation::ScriptValue{saved_path.value()};
        }
    });

    api.register_function({
        "workbench.load_delivery_package",
        "Load a workbench delivery package and serialize the imported bundle as JSON",
        "workbench",
        {"path", "restore_snapshot", "apply_manifest"},
        {"string", "bool", "bool"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            const std::string path =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            const bool restore_snapshot =
                args.size() > 1 ? automation::script_to_bool(args[1], true) : true;
            const bool apply_manifest =
                args.size() > 2 ? automation::script_to_bool(args[2], false) : false;

            auto bundle = control_plane->load_delivery_package(path,
                                                               restore_snapshot,
                                                               apply_manifest);
            if (!bundle.ok()) {
                return bundle.error();
            }

            auto json = control_plane->serialize_delivery_bundle(bundle.value());
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.open_collaboration_thread",
        "Open or update a collaboration thread",
        "workbench",
        {"thread_key", "title", "actor", "manifest_key", "bundle_label",
         "participants_csv", "reviewers_csv", "tags_csv"},
        {"string", "string", "string", "string", "string", "string", "string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            const std::string thread_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            if (thread_key.empty()) {
                return Status::invalid_argument("thread_key cannot be empty", kScriptDomain.data());
            }

            WorkbenchCollaborationThread thread;
            thread.thread_key = thread_key;
            thread.title = args.size() > 1 ? automation::script_to_string(args[1]) : thread_key;
            thread.actor = args.size() > 2 ? automation::script_to_string(args[2], "system")
                                           : std::string("system");
            thread.manifest_key = args.size() > 3 ? automation::script_to_string(args[3]) : std::string{};
            thread.bundle_label = args.size() > 4 ? automation::script_to_string(args[4]) : std::string{};
            thread.participants = args.size() > 5
                ? split_csv_tokens(automation::script_to_string(args[5]))
                : std::vector<std::string>{};
            thread.reviewers = args.size() > 6
                ? split_csv_tokens(automation::script_to_string(args[6]))
                : std::vector<std::string>{};
            thread.tags = args.size() > 7
                ? split_csv_tokens(automation::script_to_string(args[7]))
                : std::vector<std::string>{};
            thread.review_state = WorkbenchReviewState::Pending;
            thread.latest_summary = "Collaboration thread opened";
            thread.participants.push_back(thread.actor);
            thread.participants.insert(thread.participants.end(),
                                       thread.reviewers.begin(),
                                       thread.reviewers.end());
            std::sort(thread.participants.begin(), thread.participants.end());
            thread.participants.erase(std::unique(thread.participants.begin(),
                                                  thread.participants.end()),
                                      thread.participants.end());

            if (!thread.manifest_key.empty()) {
                const auto manifest = control_plane->manifest_by_key(thread.manifest_key);
                if (manifest.has_value()) {
                    thread.manifest_id = manifest->manifest_id;
                    thread.workspace_key = manifest->workspace_key;
                }
                if (const auto deployment =
                        latest_deployment_for_manifest_key(control_plane, thread.manifest_key);
                    deployment.has_value()) {
                    thread.deployment_id = deployment->deployment_id;
                    thread.revision_id = deployment->revision_id;
                    thread.delivery_path = deployment->governance_bundle_path;
                }
            }
            if (thread.revision_id.is_nil()) {
                if (const auto revision = latest_revision_for_control_plane(control_plane);
                    revision.has_value()) {
                    thread.revision_id = revision->revision_id;
                }
            }
            if (thread.workspace_key.empty() || thread.workspace_key == "default") {
                thread.workspace_key = control_plane->snapshot().workspace_key;
            }

            auto thread_id = control_plane->collaboration().open_thread(std::move(thread));
            if (!thread_id.ok()) {
                return thread_id.error();
            }
            return automation::ScriptValue{thread_id.value().to_string()};
        }
    });

    api.register_function({
        "workbench.record_delivery_handoff",
        "Record a delivery handoff and open the associated review thread",
        "workbench",
        {"manifest_key", "bundle_label", "delivery_path", "actor", "participants_csv",
         "reviewers_csv", "mentions_csv", "tags_csv", "summary", "detail"},
        {"string", "string", "string", "string", "string", "string", "string", "string",
         "string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            WorkbenchDeliveryHandoffRecord record;
            record.manifest_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            record.bundle_label =
                args.size() > 1 ? automation::script_to_string(args[1]) : std::string{};
            record.delivery_path =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            record.actor =
                args.size() > 3 ? automation::script_to_string(args[3], "system")
                                : std::string("system");
            record.participants = args.size() > 4
                ? split_csv_tokens(automation::script_to_string(args[4]))
                : std::vector<std::string>{};
            record.reviewers = args.size() > 5
                ? split_csv_tokens(automation::script_to_string(args[5]))
                : std::vector<std::string>{};
            record.mentions = args.size() > 6
                ? split_csv_tokens(automation::script_to_string(args[6]))
                : std::vector<std::string>{};
            record.tags = args.size() > 7
                ? split_csv_tokens(automation::script_to_string(args[7]))
                : std::vector<std::string>{};
            record.summary =
                args.size() > 8 ? automation::script_to_string(args[8]) : std::string{};
            record.detail =
                args.size() > 9 ? automation::script_to_string(args[9]) : std::string{};

            if (!record.manifest_key.empty()) {
                const auto manifest = control_plane->manifest_by_key(record.manifest_key);
                if (manifest.has_value()) {
                    record.manifest_id = manifest->manifest_id;
                }
                if (const auto deployment =
                        latest_deployment_for_manifest_key(control_plane, record.manifest_key);
                    deployment.has_value()) {
                    record.deployment_id = deployment->deployment_id;
                    record.revision_id = deployment->revision_id;
                    if (record.delivery_path.empty()) {
                        record.delivery_path = deployment->governance_bundle_path;
                    }
                }
            }
            if (record.revision_id.is_nil()) {
                if (const auto revision = latest_revision_for_control_plane(control_plane);
                    revision.has_value()) {
                    record.revision_id = revision->revision_id;
                }
            }

            auto thread_id = control_plane->collaboration().record_delivery_handoff(
                std::move(record));
            if (!thread_id.ok()) {
                return thread_id.error();
            }
            return automation::ScriptValue{thread_id.value().to_string()};
        }
    });

    api.register_function({
        "workbench.add_collaboration_comment",
        "Append a comment entry to a collaboration thread",
        "workbench",
        {"thread_key", "actor", "summary", "detail", "mentions_csv", "tags_csv"},
        {"string", "string", "string", "string", "string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string thread_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            auto thread_id = resolve_thread_id(control_plane, thread_key);
            if (!thread_id.ok()) {
                return thread_id.error();
            }
            auto entry_id = control_plane->collaboration().add_comment(
                thread_id.value(),
                args.size() > 1 ? automation::script_to_string(args[1], "system") : std::string("system"),
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{},
                args.size() > 3 ? automation::script_to_string(args[3]) : std::string{},
                args.size() > 4 ? split_csv_tokens(automation::script_to_string(args[4]))
                                : std::vector<std::string>{},
                args.size() > 5 ? split_csv_tokens(automation::script_to_string(args[5]))
                                : std::vector<std::string>{});
            if (!entry_id.ok()) {
                return entry_id.error();
            }
            return automation::ScriptValue{entry_id.value().to_string()};
        }
    });

    api.register_function({
        "workbench.post_automation_update",
        "Append an automation entry to a collaboration thread",
        "workbench",
        {"thread_key", "actor", "summary", "detail", "mentions_csv", "tags_csv"},
        {"string", "string", "string", "string", "string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string thread_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            auto thread_id = resolve_thread_id(control_plane, thread_key);
            if (!thread_id.ok()) {
                return thread_id.error();
            }

            WorkbenchCollaborationEntry entry;
            entry.actor = args.size() > 1 ? automation::script_to_string(args[1], "system")
                                          : std::string("system");
            entry.kind = WorkbenchCollaborationEntryKind::Automation;
            entry.summary = args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            entry.detail = args.size() > 3 ? automation::script_to_string(args[3]) : std::string{};
            entry.mentions = args.size() > 4
                ? split_csv_tokens(automation::script_to_string(args[4]))
                : std::vector<std::string>{};
            entry.tags = args.size() > 5
                ? split_csv_tokens(automation::script_to_string(args[5]))
                : std::vector<std::string>{};

            auto entry_id = control_plane->collaboration().add_entry(thread_id.value(), std::move(entry));
            if (!entry_id.ok()) {
                return entry_id.error();
            }
            return automation::ScriptValue{entry_id.value().to_string()};
        }
    });

    api.register_function({
        "workbench.record_review_decision",
        "Record a review decision for a collaboration thread",
        "workbench",
        {"thread_key", "actor", "decision", "summary", "detail"},
        {"string", "string", "string", "string", "string"},
        "bool",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string thread_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            auto thread_id = resolve_thread_id(control_plane, thread_key);
            if (!thread_id.ok()) {
                return thread_id.error();
            }

            const std::string decision_name =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};
            auto decision = parse_review_state_name(decision_name);
            if (!decision.ok()) {
                return decision.error();
            }

            auto status = control_plane->collaboration().record_review_decision(
                thread_id.value(),
                args.size() > 1 ? automation::script_to_string(args[1], "system") : std::string("system"),
                decision.value(),
                args.size() > 3 ? automation::script_to_string(args[3]) : std::string{},
                args.size() > 4 ? automation::script_to_string(args[4]) : std::string{});
            if (!status.ok()) {
                return status.error();
            }
            return automation::ScriptValue{true};
        }
    });

    api.register_function({
        "workbench.list_collaboration_threads",
        "Serialize all collaboration threads",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto json = serialize_collaboration_view(control_plane->snapshot().workspace_key,
                                                     control_plane->collaboration().threads(),
                                                     {});
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.list_collaboration_entries",
        "Serialize collaboration entries for one thread",
        "workbench",
        {"thread_key"},
        {"string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            const std::string thread_key =
                args.empty() ? std::string{} : automation::script_to_string(args[0]);
            auto thread_id = resolve_thread_id(control_plane, thread_key);
            if (!thread_id.ok()) {
                return thread_id.error();
            }
            const auto thread = control_plane->collaboration().thread_by_key(thread_key);
            auto json = serialize_collaboration_view(
                thread.has_value() ? thread->workspace_key : control_plane->snapshot().workspace_key,
                thread.has_value() ? std::vector<WorkbenchCollaborationThread>{thread.value()}
                                   : std::vector<WorkbenchCollaborationThread>{},
                control_plane->collaboration().entries_for_thread(thread_id.value()));
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.collaboration_snapshot",
        "Serialize the full collaboration snapshot",
        "workbench",
        {},
        {},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>&)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }
            auto json = serialize_workbench_collaboration_snapshot(
                control_plane->collaboration().snapshot());
            if (!json.ok()) {
                return json.error();
            }
            return automation::ScriptValue{json.value()};
        }
    });

    api.register_function({
        "workbench.run_recovery_cycle",
        "Run workbench diagnostics and optional recovery, returning a JSON summary",
        "workbench",
        {"apply_recovery", "label", "bundle_path"},
        {"bool", "string", "string"},
        "string",
        [control_plane = control_plane_](const std::vector<automation::ScriptValue>& args)
            -> Result<automation::ScriptValue> {
            if (control_plane == nullptr) {
                return Status::failed_precondition("control plane is not attached",
                                                   kScriptDomain.data());
            }

            const bool apply_recovery =
                args.empty() ? false : automation::script_to_bool(args[0], false);
            const std::string label =
                args.size() > 1 ? automation::script_to_string(args[1]) : std::string{};
            const std::string bundle_path =
                args.size() > 2 ? automation::script_to_string(args[2]) : std::string{};

            auto cycle = control_plane->run_recovery_cycle(apply_recovery, label, bundle_path);
            if (!cycle.ok()) {
                return cycle.error();
            }
            return automation::ScriptValue{serialize_recovery_cycle_json(cycle.value())};
        }
    });
}

} // namespace hola::ui
