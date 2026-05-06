#include "hola/ui/workbench_report.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <chrono>
#include <string>
#include <vector>

namespace hola::ui {

namespace {

using Token = JsonReader::Token;

static i64 workbench_report_now_ms() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

static Status parse_stable_id(std::string_view text,
                              StableId& out,
                              std::string_view domain) {
    if (text.empty()) {
        out = {};
        return {};
    }
    auto parsed = StableId::parse(text, domain);
    if (!parsed.ok()) {
        return parsed.error();
    }
    out = parsed.value();
    return {};
}

static Result<void> try_parse_stable_id(std::string_view text,
                                        StableId& out,
                                        std::string_view domain) {
    const auto status = parse_stable_id(text, out, domain);
    if (!status.ok()) {
        return status;
    }
    return {};
}

static Result<std::string> read_string(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::String) {
        return Status::parse_error(std::string(message), "ui.workbench_report");
    }
    return std::string(reader.string_value());
}

static Result<i64> read_i64(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Number) {
        return Status::parse_error(std::string(message), "ui.workbench_report");
    }
    return reader.integer_value();
}

static Result<bool> read_bool(JsonReader& reader, std::string_view message) {
    if (reader.next() != Token::Bool) {
        return Status::parse_error(std::string(message), "ui.workbench_report");
    }
    return reader.bool_value();
}

static std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

static void write_id_array(JsonWriter& writer, const std::vector<StableId>& ids) {
    writer.begin_array();
    for (const auto& id : ids) {
        writer.value_string(stable_id_to_string(id));
    }
    writer.end_array();
}

static Result<std::vector<StableId>> parse_id_array(JsonReader& reader,
                                                    std::string_view message) {
    if (reader.next() != Token::ArrayBegin) {
        return Status::parse_error(std::string(message), "ui.workbench_report");
    }

    std::vector<StableId> ids;
    while (true) {
        const auto item = reader.next();
        if (item == Token::ArrayEnd) {
            break;
        }
        if (item != Token::String) {
            return Status::parse_error("stable id array must contain strings",
                                       "ui.workbench_report");
        }
        StableId id;
        HOLA_TRY(try_parse_stable_id(reader.string_value(), id, "ui.workbench_report"));
        ids.push_back(id);
    }
    return ids;
}

static void write_diagnostic_issue(JsonWriter& writer, const WorkbenchDiagnosticIssue& issue) {
    writer.begin_object();
    writer.write("issue_id", issue.issue_id.to_string());
    writer.write("severity", static_cast<i64>(issue.severity));
    writer.write("suggested_action", static_cast<i64>(issue.suggested_action));
    writer.write("object_kind", static_cast<i64>(issue.object_kind));
    writer.write("object_id", issue.object_id.to_string());
    writer.write("code", issue.code);
    writer.write("message", issue.message);
    writer.end_object();
}

static void write_recovery_action(JsonWriter& writer, const WorkbenchRecoveryAction& action) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(action.kind));
    writer.write("subject_id", action.subject_id.to_string());
    writer.write("note", action.note);
    writer.end_object();
}

static void write_dock_tree_structure_stats(JsonWriter& writer,
                                            const WorkbenchDockTreeStructureStats& stats) {
    writer.begin_object();
    writer.write("root_dock_node_id", stable_id_to_string(stats.root_dock_node_id));
    writer.write("dock_node_count", static_cast<i64>(stats.dock_node_count));
    writer.write("docked_panel_count", static_cast<i64>(stats.docked_panel_count));
    writer.write("floating_panel_count", static_cast<i64>(stats.floating_panel_count));
    writer.write("suspended_panel_count", static_cast<i64>(stats.suspended_panel_count));
    writer.end_object();
}

static void write_dock_tree_recovery_diff(JsonWriter& writer,
                                          const WorkbenchDockTreeRecoveryDiff& diff) {
    writer.begin_object();
    writer.write("rebuild_planned", diff.rebuild_planned);
    writer.write("rebuild_executed", diff.rebuild_executed);
    writer.key("before");
    write_dock_tree_structure_stats(writer, diff.before);
    writer.key("after");
    write_dock_tree_structure_stats(writer, diff.after);
    writer.write("stale_node_count", static_cast<i64>(diff.stale_node_count));
    writer.write("repaired_stale_panel_binding_count",
                 static_cast<i64>(diff.repaired_stale_panel_binding_count));
    writer.write("focused_panel_id_before", stable_id_to_string(diff.focused_panel_id_before));
    writer.write("focused_panel_id_after", stable_id_to_string(diff.focused_panel_id_after));
    writer.write("focused_panel_changed", diff.focused_panel_changed);
    writer.key("reattached_root_panel_ids");
    write_id_array(writer, diff.reattached_root_panel_ids);
    writer.key("policy_floating_panel_ids");
    write_id_array(writer, diff.policy_floating_panel_ids);
    writer.key("policy_suspended_panel_ids");
    write_id_array(writer, diff.policy_suspended_panel_ids);
    writer.end_object();
}

static void write_audit_record(JsonWriter& writer, const WorkbenchAuditRecord& audit) {
    writer.begin_object();
    writer.write("sequence", audit.sequence);
    writer.write("timestamp_ms", audit.timestamp_ms);
    writer.write("severity", static_cast<i64>(audit.severity));
    writer.write("object_kind", static_cast<i64>(audit.object_kind));
    writer.write("object_id", audit.object_id.to_string());
    writer.write("category", audit.category);
    writer.write("action", audit.action);
    writer.write("message", audit.message);
    writer.end_object();
}

static void write_task(JsonWriter& writer, const WorkbenchTaskStateInfo& task) {
    writer.begin_object();
    writer.write("id", task.id.to_string());
    writer.write("name", task.name);
    writer.write("batch_key", task.batch_key);
    writer.write("state", static_cast<i64>(task.state));
    writer.write("progress", static_cast<f64>(task.progress));
    writer.write("created_at_ms", task.created_at_ms);
    writer.write("updated_at_ms", task.updated_at_ms);
    writer.write("completed_at_ms", task.completed_at_ms);
    writer.write("retryable", task.retryable);
    writer.write("detail", task.detail);
    writer.write("last_error", task.last_error);
    writer.key("scope_panel_ids");
    writer.begin_array();
    for (const auto& panel_id : task.scope_panel_ids) {
        writer.value_string(panel_id.to_string());
    }
    writer.end_array();
    writer.end_object();
}

static Result<WorkbenchDiagnosticIssue> parse_issue(JsonReader& reader) {
    WorkbenchDiagnosticIssue issue;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("diagnostic issue expected key", "ui.workbench_report");
        }
        const std::string key(reader.string_value());
        if (key == "issue_id") {
            auto value = read_string(reader, "issue_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), issue.issue_id, "ui.workbench_report"));
        } else if (key == "severity") {
            auto value = read_i64(reader, "severity must be a number");
            if (!value.ok()) return value.error();
            issue.severity = static_cast<WorkbenchDiagnosticSeverity>(value.value());
        } else if (key == "suggested_action") {
            auto value = read_i64(reader, "suggested_action must be a number");
            if (!value.ok()) return value.error();
            issue.suggested_action = static_cast<WorkbenchRecoveryActionKind>(value.value());
        } else if (key == "object_kind") {
            auto value = read_i64(reader, "object_kind must be a number");
            if (!value.ok()) return value.error();
            issue.object_kind = static_cast<WorkbenchObjectKind>(value.value());
        } else if (key == "object_id") {
            auto value = read_string(reader, "object_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), issue.object_id, "ui.workbench_report"));
        } else if (key == "code") {
            auto value = read_string(reader, "code must be a string");
            if (!value.ok()) return value.error();
            issue.code = std::move(value.value());
        } else if (key == "message") {
            auto value = read_string(reader, "message must be a string");
            if (!value.ok()) return value.error();
            issue.message = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    if (issue.issue_id.is_nil()) {
        issue.issue_id = StableId::generate();
    }
    return issue;
}

static Result<WorkbenchRecoveryAction> parse_action(JsonReader& reader) {
    WorkbenchRecoveryAction action;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("recovery action expected key", "ui.workbench_report");
        }
        const std::string key(reader.string_value());
        if (key == "kind") {
            auto value = read_i64(reader, "kind must be a number");
            if (!value.ok()) return value.error();
            action.kind = static_cast<WorkbenchRecoveryActionKind>(value.value());
        } else if (key == "subject_id") {
            auto value = read_string(reader, "subject_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), action.subject_id, "ui.workbench_report"));
        } else if (key == "note") {
            auto value = read_string(reader, "note must be a string");
            if (!value.ok()) return value.error();
            action.note = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return action;
}

static Result<WorkbenchDockTreeStructureStats> parse_dock_tree_structure_stats(JsonReader& reader) {
    WorkbenchDockTreeStructureStats stats;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("dock tree structure stats expected key",
                                       "ui.workbench_report");
        }
        const std::string key(reader.string_value());
        if (key == "root_dock_node_id") {
            auto value = read_string(reader, "root_dock_node_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), stats.root_dock_node_id, "ui.workbench_report"));
        } else if (key == "dock_node_count") {
            auto value = read_i64(reader, "dock_node_count must be a number");
            if (!value.ok()) return value.error();
            stats.dock_node_count = static_cast<i32>(value.value());
        } else if (key == "docked_panel_count") {
            auto value = read_i64(reader, "docked_panel_count must be a number");
            if (!value.ok()) return value.error();
            stats.docked_panel_count = static_cast<i32>(value.value());
        } else if (key == "floating_panel_count") {
            auto value = read_i64(reader, "floating_panel_count must be a number");
            if (!value.ok()) return value.error();
            stats.floating_panel_count = static_cast<i32>(value.value());
        } else if (key == "suspended_panel_count") {
            auto value = read_i64(reader, "suspended_panel_count must be a number");
            if (!value.ok()) return value.error();
            stats.suspended_panel_count = static_cast<i32>(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return stats;
}

static Result<WorkbenchDockTreeRecoveryDiff> parse_dock_tree_recovery_diff(JsonReader& reader) {
    WorkbenchDockTreeRecoveryDiff diff;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("dock tree recovery diff expected key",
                                       "ui.workbench_report");
        }
        const std::string key(reader.string_value());
        if (key == "rebuild_planned") {
            auto value = read_bool(reader, "rebuild_planned must be a bool");
            if (!value.ok()) return value.error();
            diff.rebuild_planned = value.value();
        } else if (key == "rebuild_executed") {
            auto value = read_bool(reader, "rebuild_executed must be a bool");
            if (!value.ok()) return value.error();
            diff.rebuild_executed = value.value();
        } else if (key == "before") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("before must be an object", "ui.workbench_report");
            }
            auto value = parse_dock_tree_structure_stats(reader);
            if (!value.ok()) return value.error();
            diff.before = value.value();
        } else if (key == "after") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("after must be an object", "ui.workbench_report");
            }
            auto value = parse_dock_tree_structure_stats(reader);
            if (!value.ok()) return value.error();
            diff.after = value.value();
        } else if (key == "stale_node_count") {
            auto value = read_i64(reader, "stale_node_count must be a number");
            if (!value.ok()) return value.error();
            diff.stale_node_count = static_cast<i32>(value.value());
        } else if (key == "repaired_stale_panel_binding_count") {
            auto value = read_i64(reader, "repaired_stale_panel_binding_count must be a number");
            if (!value.ok()) return value.error();
            diff.repaired_stale_panel_binding_count = static_cast<i32>(value.value());
        } else if (key == "focused_panel_id_before") {
            auto value = read_string(reader, "focused_panel_id_before must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), diff.focused_panel_id_before, "ui.workbench_report"));
        } else if (key == "focused_panel_id_after") {
            auto value = read_string(reader, "focused_panel_id_after must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), diff.focused_panel_id_after, "ui.workbench_report"));
        } else if (key == "focused_panel_changed") {
            auto value = read_bool(reader, "focused_panel_changed must be a bool");
            if (!value.ok()) return value.error();
            diff.focused_panel_changed = value.value();
        } else if (key == "reattached_root_panel_ids") {
            auto value = parse_id_array(reader, "reattached_root_panel_ids must be an array");
            if (!value.ok()) return value.error();
            diff.reattached_root_panel_ids = std::move(value.value());
        } else if (key == "policy_floating_panel_ids") {
            auto value = parse_id_array(reader, "policy_floating_panel_ids must be an array");
            if (!value.ok()) return value.error();
            diff.policy_floating_panel_ids = std::move(value.value());
        } else if (key == "policy_suspended_panel_ids") {
            auto value = parse_id_array(reader, "policy_suspended_panel_ids must be an array");
            if (!value.ok()) return value.error();
            diff.policy_suspended_panel_ids = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return diff;
}

static Result<WorkbenchAuditRecord> parse_audit(JsonReader& reader) {
    WorkbenchAuditRecord audit;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("audit record expected key", "ui.workbench_report");
        }
        const std::string key(reader.string_value());
        if (key == "sequence") {
            auto value = read_i64(reader, "sequence must be a number");
            if (!value.ok()) return value.error();
            audit.sequence = value.value();
        } else if (key == "timestamp_ms") {
            auto value = read_i64(reader, "timestamp_ms must be a number");
            if (!value.ok()) return value.error();
            audit.timestamp_ms = value.value();
        } else if (key == "severity") {
            auto value = read_i64(reader, "severity must be a number");
            if (!value.ok()) return value.error();
            audit.severity = static_cast<WorkbenchAuditSeverity>(value.value());
        } else if (key == "object_kind") {
            auto value = read_i64(reader, "object_kind must be a number");
            if (!value.ok()) return value.error();
            audit.object_kind = static_cast<WorkbenchObjectKind>(value.value());
        } else if (key == "object_id") {
            auto value = read_string(reader, "object_id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), audit.object_id, "ui.workbench_report"));
        } else if (key == "category") {
            auto value = read_string(reader, "category must be a string");
            if (!value.ok()) return value.error();
            audit.category = std::move(value.value());
        } else if (key == "action") {
            auto value = read_string(reader, "action must be a string");
            if (!value.ok()) return value.error();
            audit.action = std::move(value.value());
        } else if (key == "message") {
            auto value = read_string(reader, "message must be a string");
            if (!value.ok()) return value.error();
            audit.message = std::move(value.value());
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return audit;
}

static Result<WorkbenchTaskStateInfo> parse_task(JsonReader& reader) {
    WorkbenchTaskStateInfo task;
    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("task expected key", "ui.workbench_report");
        }
        const std::string key(reader.string_value());
        if (key == "id") {
            auto value = read_string(reader, "task id must be a string");
            if (!value.ok()) return value.error();
            HOLA_TRY(try_parse_stable_id(value.value(), task.id, "ui.workbench_report"));
        } else if (key == "name") {
            auto value = read_string(reader, "task name must be a string");
            if (!value.ok()) return value.error();
            task.name = std::move(value.value());
        } else if (key == "batch_key") {
            auto value = read_string(reader, "task batch_key must be a string");
            if (!value.ok()) return value.error();
            task.batch_key = std::move(value.value());
        } else if (key == "state") {
            auto value = read_i64(reader, "task state must be a number");
            if (!value.ok()) return value.error();
            task.state = static_cast<WorkbenchTaskState>(value.value());
        } else if (key == "progress") {
            if (reader.next() != Token::Number) {
                return Status::parse_error("task progress must be a number", "ui.workbench_report");
            }
            task.progress = static_cast<f32>(reader.number_value());
        } else if (key == "created_at_ms") {
            auto value = read_i64(reader, "task created_at_ms must be a number");
            if (!value.ok()) return value.error();
            task.created_at_ms = value.value();
        } else if (key == "updated_at_ms") {
            auto value = read_i64(reader, "task updated_at_ms must be a number");
            if (!value.ok()) return value.error();
            task.updated_at_ms = value.value();
        } else if (key == "completed_at_ms") {
            auto value = read_i64(reader, "task completed_at_ms must be a number");
            if (!value.ok()) return value.error();
            task.completed_at_ms = value.value();
        } else if (key == "retryable") {
            auto value = read_bool(reader, "task retryable must be a bool");
            if (!value.ok()) return value.error();
            task.retryable = value.value();
        } else if (key == "detail") {
            auto value = read_string(reader, "task detail must be a string");
            if (!value.ok()) return value.error();
            task.detail = std::move(value.value());
        } else if (key == "last_error") {
            auto value = read_string(reader, "task last_error must be a string");
            if (!value.ok()) return value.error();
            task.last_error = std::move(value.value());
        } else if (key == "scope_panel_ids") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("task scope_panel_ids must be an array", "ui.workbench_report");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::String) {
                    return Status::parse_error("task scope_panel_ids must contain strings",
                                               "ui.workbench_report");
                }
                StableId panel_id;
                HOLA_TRY(try_parse_stable_id(reader.string_value(), panel_id, "ui.workbench_report"));
                task.scope_panel_ids.push_back(panel_id);
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }
    return task;
}

} // namespace

WorkbenchDiagnosticSummary summarize_workbench_diagnostics(const WorkbenchDiagnosticReport& report) {
    WorkbenchDiagnosticSummary summary;
    for (const auto& issue : report.issues) {
        switch (issue.severity) {
            case WorkbenchDiagnosticSeverity::Info:
                ++summary.info;
                break;
            case WorkbenchDiagnosticSeverity::Warning:
                ++summary.warnings;
                break;
            case WorkbenchDiagnosticSeverity::Error:
                ++summary.errors;
                break;
            case WorkbenchDiagnosticSeverity::Critical:
                ++summary.critical;
                break;
        }
        if (issue.suggested_action != WorkbenchRecoveryActionKind::None) {
            ++summary.actionable;
        }
    }
    return summary;
}

Result<WorkbenchGovernanceBundle> capture_workbench_governance_bundle(const Workbench& workbench,
                                                                      std::string_view label) {
    auto snapshot = workbench.capture_snapshot(label);
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    WorkbenchGovernanceBundle bundle;
    bundle.schema_version = snapshot.value().schema_version;
    bundle.exported_at_ms = workbench_report_now_ms();
    bundle.label = label.empty() ? snapshot.value().label : std::string(label);
    bundle.snapshot = std::move(snapshot.value());
    bundle.diagnostic = workbench.diagnose();
    bundle.recovery = workbench.build_recovery_plan(bundle.diagnostic);
    bundle.audits = workbench.audit_records();
    bundle.tasks = workbench.tasks();
    return bundle;
}

Result<std::string> serialize_workbench_governance_bundle(const Workbench& workbench,
                                                          const WorkbenchGovernanceBundle& bundle) {
    auto snapshot_json = workbench.serialize_snapshot(bundle.snapshot);
    if (!snapshot_json.ok()) {
        return snapshot_json.error();
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("schema_version", bundle.schema_version.to_string());
    writer.write("exported_at_ms", bundle.exported_at_ms);
    writer.write("label", bundle.label);
    writer.write("snapshot_json", snapshot_json.value());

    writer.key("diagnostic");
    writer.begin_object();
    writer.write("report_id", bundle.diagnostic.report_id.to_string());
    writer.write("generated_at_ms", bundle.diagnostic.generated_at_ms);
    writer.write("layout_revision", bundle.diagnostic.layout_revision);
    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : bundle.diagnostic.issues) {
        write_diagnostic_issue(writer, issue);
    }
    writer.end_array();
    writer.end_object();

    writer.key("recovery");
    writer.begin_object();
    writer.write("plan_id", bundle.recovery.plan_id.to_string());
    writer.write("report_id", bundle.recovery.report_id.to_string());
    writer.key("actions");
    writer.begin_array();
    for (const auto& action : bundle.recovery.actions) {
        write_recovery_action(writer, action);
    }
    writer.end_array();
    writer.end_object();

    if (bundle.dock_tree_recovery.has_value()) {
        writer.key("dock_tree_recovery");
        write_dock_tree_recovery_diff(writer, bundle.dock_tree_recovery.value());
    }

    writer.key("audits");
    writer.begin_array();
    for (const auto& audit : bundle.audits) {
        write_audit_record(writer, audit);
    }
    writer.end_array();

    writer.key("tasks");
    writer.begin_array();
    for (const auto& task : bundle.tasks) {
        write_task(writer, task);
    }
    writer.end_array();

    writer.end_object();
    return writer.to_string();
}

Result<WorkbenchGovernanceBundle> deserialize_workbench_governance_bundle(const Workbench& workbench,
                                                                          std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("governance bundle JSON must start with an object",
                                   "ui.workbench_report");
    }

    WorkbenchGovernanceBundle bundle;
    bundle.exported_at_ms = workbench_report_now_ms();

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token != Token::Key) {
            return Status::parse_error("governance bundle expected key", "ui.workbench_report");
        }

        const std::string key(reader.string_value());
        if (key == "schema_version") {
            auto value = read_string(reader, "schema_version must be a string");
            if (!value.ok()) return value.error();
            auto version = SemanticVersion::parse(value.value(), "ui.workbench_report");
            if (!version.ok()) return version.error();
            bundle.schema_version = version.value();
        } else if (key == "exported_at_ms") {
            auto value = read_i64(reader, "exported_at_ms must be a number");
            if (!value.ok()) return value.error();
            bundle.exported_at_ms = value.value();
        } else if (key == "label") {
            auto value = read_string(reader, "label must be a string");
            if (!value.ok()) return value.error();
            bundle.label = std::move(value.value());
        } else if (key == "snapshot_json") {
            auto value = read_string(reader, "snapshot_json must be a string");
            if (!value.ok()) return value.error();
            auto snapshot = workbench.deserialize_snapshot(value.value());
            if (!snapshot.ok()) return snapshot.error();
            bundle.snapshot = std::move(snapshot.value());
        } else if (key == "diagnostic") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("diagnostic must be an object", "ui.workbench_report");
            }
            while (true) {
                const auto diagnostic_token = reader.next();
                if (diagnostic_token == Token::ObjectEnd) {
                    break;
                }
                if (diagnostic_token != Token::Key) {
                    return Status::parse_error("diagnostic expected key", "ui.workbench_report");
                }
                const std::string diagnostic_key(reader.string_value());
                if (diagnostic_key == "report_id") {
                    auto value = read_string(reader, "report_id must be a string");
                    if (!value.ok()) return value.error();
                    HOLA_TRY(try_parse_stable_id(value.value(), bundle.diagnostic.report_id, "ui.workbench_report"));
                } else if (diagnostic_key == "generated_at_ms") {
                    auto value = read_i64(reader, "generated_at_ms must be a number");
                    if (!value.ok()) return value.error();
                    bundle.diagnostic.generated_at_ms = value.value();
                } else if (diagnostic_key == "layout_revision") {
                    auto value = read_i64(reader, "layout_revision must be a number");
                    if (!value.ok()) return value.error();
                    bundle.diagnostic.layout_revision = value.value();
                } else if (diagnostic_key == "issues") {
                    if (reader.next() != Token::ArrayBegin) {
                        return Status::parse_error("issues must be an array", "ui.workbench_report");
                    }
                    while (true) {
                        const auto item = reader.next();
                        if (item == Token::ArrayEnd) {
                            break;
                        }
                        if (item != Token::ObjectBegin) {
                            return Status::parse_error("issues entries must be objects",
                                                       "ui.workbench_report");
                        }
                        auto issue = parse_issue(reader);
                        if (!issue.ok()) return issue.error();
                        bundle.diagnostic.issues.push_back(std::move(issue.value()));
                    }
                } else {
                    HOLA_TRY(reader.skip_value());
                }
            }
        } else if (key == "recovery") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("recovery must be an object", "ui.workbench_report");
            }
            while (true) {
                const auto recovery_token = reader.next();
                if (recovery_token == Token::ObjectEnd) {
                    break;
                }
                if (recovery_token != Token::Key) {
                    return Status::parse_error("recovery expected key", "ui.workbench_report");
                }
                const std::string recovery_key(reader.string_value());
                if (recovery_key == "plan_id") {
                    auto value = read_string(reader, "plan_id must be a string");
                    if (!value.ok()) return value.error();
                    HOLA_TRY(try_parse_stable_id(value.value(), bundle.recovery.plan_id, "ui.workbench_report"));
                } else if (recovery_key == "report_id") {
                    auto value = read_string(reader, "report_id must be a string");
                    if (!value.ok()) return value.error();
                    HOLA_TRY(try_parse_stable_id(value.value(), bundle.recovery.report_id, "ui.workbench_report"));
                } else if (recovery_key == "actions") {
                    if (reader.next() != Token::ArrayBegin) {
                        return Status::parse_error("actions must be an array", "ui.workbench_report");
                    }
                    while (true) {
                        const auto item = reader.next();
                        if (item == Token::ArrayEnd) {
                            break;
                        }
                        if (item != Token::ObjectBegin) {
                            return Status::parse_error("actions entries must be objects",
                                                       "ui.workbench_report");
                        }
                        auto action = parse_action(reader);
                        if (!action.ok()) return action.error();
                        bundle.recovery.actions.push_back(std::move(action.value()));
                    }
                } else {
                    HOLA_TRY(reader.skip_value());
                }
            }
        } else if (key == "dock_tree_recovery") {
            if (reader.next() != Token::ObjectBegin) {
                return Status::parse_error("dock_tree_recovery must be an object",
                                           "ui.workbench_report");
            }
            auto value = parse_dock_tree_recovery_diff(reader);
            if (!value.ok()) return value.error();
            bundle.dock_tree_recovery = std::move(value.value());
        } else if (key == "audits") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("audits must be an array", "ui.workbench_report");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("audits entries must be objects",
                                               "ui.workbench_report");
                }
                auto audit = parse_audit(reader);
                if (!audit.ok()) return audit.error();
                bundle.audits.push_back(std::move(audit.value()));
            }
        } else if (key == "tasks") {
            if (reader.next() != Token::ArrayBegin) {
                return Status::parse_error("tasks must be an array", "ui.workbench_report");
            }
            while (true) {
                const auto item = reader.next();
                if (item == Token::ArrayEnd) {
                    break;
                }
                if (item != Token::ObjectBegin) {
                    return Status::parse_error("tasks entries must be objects",
                                               "ui.workbench_report");
                }
                auto task = parse_task(reader);
                if (!task.ok()) return task.error();
                bundle.tasks.push_back(std::move(task.value()));
            }
        } else {
            HOLA_TRY(reader.skip_value());
        }
    }

    return bundle;
}

Result<void> save_workbench_governance_bundle(const Workbench& workbench,
                                              const WorkbenchGovernanceBundle& bundle,
                                              std::string_view path) {
    if (path.empty()) {
        return Status::invalid_argument("governance bundle path cannot be empty",
                                        "ui.workbench_report");
    }
    auto json = serialize_workbench_governance_bundle(workbench, bundle);
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path, json.value());
}

Result<WorkbenchGovernanceBundle> load_workbench_governance_bundle(const Workbench& workbench,
                                                                   std::string_view path) {
    if (path.empty()) {
        return Status::invalid_argument("governance bundle path cannot be empty",
                                        "ui.workbench_report");
    }
    auto text = io::read_text_file(path);
    if (!text.ok()) {
        return text.error();
    }
    return deserialize_workbench_governance_bundle(workbench, text.value());
}

vis::ResultCard make_workbench_result_card(const WorkbenchGovernanceBundle& bundle) {
    vis::ResultCard card;
    card.id = bundle.diagnostic.report_id.to_string();
    card.title = bundle.snapshot.label.empty()
        ? "Workbench Governance Report"
        : "Workbench Governance Report: " + bundle.snapshot.label;
    card.description = "Unified workbench diagnostic, audit, and recovery export.";
    card.project = bundle.snapshot.workspace_key;
    card.experiment = bundle.label;
    card.category = "ui.workbench";
    card.created_at = std::to_string(bundle.snapshot.captured_at_ms);
    card.modified_at = std::to_string(bundle.exported_at_ms);
    card.rendered_at = std::to_string(bundle.exported_at_ms);
    card.version = bundle.snapshot.revision <= 0 ? 1 : static_cast<u64>(bundle.snapshot.revision);
    card.quality = bundle.diagnostic.healthy()
        ? vis::ResultCard::QualityLevel::Archived
        : vis::ResultCard::QualityLevel::Review;

    const auto summary = summarize_workbench_diagnostics(bundle.diagnostic);
    card.add_tag(summary.healthy() ? "healthy" : "needs_attention");
    card.add_tag("governance");
    card.add_tag("recovery");
    if (!bundle.snapshot.workspace_key.empty()) {
        card.add_tag(bundle.snapshot.workspace_key);
    }

    card.set_parameter("workspace_key", bundle.snapshot.workspace_key);
    card.set_parameter("panel_count", std::to_string(bundle.snapshot.panels.size()));
    card.set_parameter("dock_node_count", std::to_string(bundle.snapshot.dock_nodes.size()));
    card.set_parameter("bridge_count", std::to_string(bundle.snapshot.bridges.size()));
    card.set_parameter("audit_count", std::to_string(bundle.audits.size()));
    card.set_parameter("task_count", std::to_string(bundle.tasks.size()));
    card.set_parameter("issue_count", std::to_string(bundle.diagnostic.issues.size()));
    card.set_parameter("recovery_actions", std::to_string(bundle.recovery.actions.size()));
    card.set_parameter("schema_version", bundle.schema_version.to_string());
    if (bundle.dock_tree_recovery.has_value()) {
        const auto& diff = bundle.dock_tree_recovery.value();
        card.set_parameter("dock_tree_rebuild_executed", diff.rebuild_executed ? "true" : "false");
        if (diff.rebuild_executed) {
            card.set_parameter("dock_node_delta",
                               std::to_string(diff.after.dock_node_count -
                                              diff.before.dock_node_count));
            card.set_parameter("reattached_root_panels",
                               std::to_string(diff.reattached_root_panel_ids.size()));
            card.set_parameter("focused_panel_changed",
                               diff.focused_panel_changed ? "true" : "false");
            card.add_note("dock_tree_rebuild: dock_nodes " +
                          std::to_string(diff.before.dock_node_count) + "->" +
                          std::to_string(diff.after.dock_node_count));
            card.add_note("dock_tree_rebuild: reattached_root_panels=" +
                          std::to_string(diff.reattached_root_panel_ids.size()) +
                          ", stale_nodes=" + std::to_string(diff.stale_node_count));
            if (diff.focused_panel_changed) {
                card.add_note("dock_tree_rebuild: focused_panel changed");
            }
        } else if (diff.rebuild_planned) {
            card.add_note("dock_tree_rebuild: planned but not executed");
        }
    }

    vis::DataSource snapshot_source;
    snapshot_source.name = "layout_snapshot";
    snapshot_source.path = bundle.snapshot.snapshot_id.to_string();
    snapshot_source.format = "workbench_snapshot_json";
    snapshot_source.timestamp = std::to_string(bundle.snapshot.captured_at_ms);
    card.data_sources.push_back(std::move(snapshot_source));

    vis::DataSource audit_source;
    audit_source.name = "audit_log";
    audit_source.path = std::to_string(bundle.audits.size());
    audit_source.format = "workbench_audit_stream";
    audit_source.timestamp = std::to_string(bundle.exported_at_ms);
    card.data_sources.push_back(std::move(audit_source));

    if (!bundle.diagnostic.issues.empty()) {
        std::vector<f64> severities;
        severities.reserve(bundle.diagnostic.issues.size());
        for (const auto& issue : bundle.diagnostic.issues) {
            severities.push_back(static_cast<f64>(static_cast<i32>(issue.severity)));
            card.add_note(issue.code + ": " + issue.message);
        }
        card.series_summaries["diagnostic_severity"] =
            vis::DataSummaryCalculator::compute(severities.data(), severities.size());
    }

    if (!bundle.tasks.empty()) {
        std::vector<f64> progress;
        progress.reserve(bundle.tasks.size());
        for (const auto& task : bundle.tasks) {
            progress.push_back(static_cast<f64>(task.progress));
            if (!task.last_error.empty()) {
                card.add_note("task " + task.name + ": " + task.last_error);
            }
        }
        card.series_summaries["task_progress"] =
            vis::DataSummaryCalculator::compute(progress.data(), progress.size());
    }

    card.render_metrics.memory_bytes = static_cast<i64>(bundle.audits.size() * sizeof(WorkbenchAuditRecord) +
                                                        bundle.tasks.size() * sizeof(WorkbenchTaskStateInfo));
    card.render_metrics.primitives_count = static_cast<i64>(bundle.snapshot.panels.size() +
                                                            bundle.snapshot.dock_nodes.size() +
                                                            bundle.snapshot.bridges.size());
    card.render_metrics.vertices_count = static_cast<i64>(bundle.diagnostic.issues.size() +
                                                          bundle.recovery.actions.size());
    card.render_metrics.backend_name = "ui.workbench";
    card.render_metrics.gpu_accelerated = false;

    return card;
}

} // namespace hola::ui
