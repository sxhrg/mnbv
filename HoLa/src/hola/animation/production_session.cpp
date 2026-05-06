#include "hola/animation/production_session.h"

#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

#include <algorithm>
#include <chrono>
#include <tuple>
#include <utility>

namespace hola::animation {

namespace {

constexpr std::string_view kAnimationProductionDomain = "animation.production_session";
constexpr std::string_view kWorkspaceRestoreFactPrefixRoot = "workspace.restore.entries.";
constexpr std::string_view kDefaultFactPrefix = "animation.document";

constexpr std::string_view kSessionFactSuffixes[] = {
    "document_id",
    "binding_key",
    "surface",
    "kind",
    "display_name",
    "name",
    "schema_version",
    "revision",
    "object_count",
    "channel_count",
    "audit_count",
    "version_count",
    "recovery_point_count",
    "last_recovered",
    "lifecycle_bound_objects",
    "bridge_total",
    "bridge_resolved",
    "bridge_unresolved",
    "motion_graphics_instance_count",
    "motion_graphics_object_count",
    "motion_graphics_parameter_count",
    "motion_graphics_parameter_channel_count",
    "motion_graphics_parameter_schema_channel_count",
    "motion_graphics_parameter_component_channel_count",
    "motion_graphics_instances_json",
    "time_property_total_channels",
    "time_property_timed_channels",
    "time_property_bridgeable_channels",
    "time_property_blocked_channels",
    "time_property_fully_bridgeable",
    "time_properties_json",
    "time_bridge_total_entries",
    "time_bridge_ready_entries",
    "time_bridge_blocked_entries",
    "time_bridge_fully_resolved",
    "time_bridge_entries_json",
    "pending_background_tasks",
    "completed_background_tasks",
    "failed_background_tasks",
    "cancelled_background_tasks",
    "background_task_count",
    "background_tasks_json",
    "latest_background_task_id",
    "latest_background_task_name",
    "latest_background_task_label",
    "latest_background_task_state",
    "latest_background_task_processed_targets",
    "latest_background_task_total_targets",
    "latest_background_task_evaluated_count",
    "latest_background_task_recovered_count",
    "latest_background_task_created_at_ms",
    "latest_background_task_started_at_ms",
    "latest_background_task_finished_at_ms",
    "latest_background_task_has_report",
    "latest_background_task_report_ok",
    "latest_background_task_error",
    "runtime_total_bindings",
    "runtime_compiled_bindings",
    "runtime_disabled_bindings",
    "runtime_bindings_json",
    "runtime_bindings_needing_recovery",
    "runtime_failed_bindings",
    "runtime_recovered_bindings",
    "runtime_diagnostics_json",
    "runtime_last_summary_json",
    "runtime_status_ok",
    "runtime_status",
    "runtime_total_recovery_count",
    "runtime_has_errors",
    "runtime_recovery_required",
    "has_blockers",
    "non_destructive_ready",
    "batch_ready",
    "delivery_ready",
    "modified",
    "restore_on_launch",
    "module_state",
    "summary",
    "primary_path",
    "recovery_path",
    "last_workflow_id",
    "last_workflow_key",
    "last_workflow_actor",
    "last_workflow_kind",
    "last_workflow_baseline_revision",
    "last_workflow_committed_revision",
    "last_workflow_baseline_recovery_id",
    "last_version_id",
    "last_workflow_started_at_ms",
    "last_workflow_subject_count",
    "last_workflow_subject_ids_json",
    "last_workflow_subject_address_count",
    "last_workflow_subject_addresses_json",
};

Status first_error(Status current, const Status& candidate) {
    if (!current.ok()) {
        return current;
    }
    return candidate;
}

std::string to_string_or_empty(const StableId& id) {
    return id.is_nil() ? std::string() : id.to_string();
}

bool is_workspace_restore_fact_prefix(std::string_view fact_prefix) {
    return fact_prefix.starts_with(kWorkspaceRestoreFactPrefixRoot);
}

AnimationWorkflowRequest make_recovery_workflow_request(
    const AnimationRecoveryWorkflowRequest& request,
    std::vector<StableId> subject_ids,
    std::vector<expr::ParameterAddress> subject_addresses) {
    AnimationWorkflowRequest workflow;
    workflow.workflow_key = request.workflow_key;
    workflow.actor = request.actor;
    workflow.kind = AnimationWorkflowKind::DiagnosticsRecovery;
    workflow.non_destructive = request.non_destructive;
    workflow.create_version_snapshot = request.create_version_snapshot;
    workflow.validate_before_commit = request.validate_before_commit;
    workflow.sync_workspace_entry_on_commit = request.sync_workspace_entry_on_commit;
    workflow.sync_session_facts_on_commit = request.sync_session_facts_on_commit;
    workflow.publish_component_state_on_commit = request.publish_component_state_on_commit;
    workflow.required_component = request.required_component;
    workflow.version_label = request.version_label;
    workflow.summary = request.summary;
    workflow.fact_prefix = request.fact_prefix;
    workflow.workspace = request.workspace;
    workflow.subject_ids = std::move(subject_ids);
    workflow.subject_addresses = std::move(subject_addresses);
    return workflow;
}

std::vector<expr::ParameterAddress> normalize_workflow_subject_addresses(
    std::vector<expr::ParameterAddress> addresses) {
    std::sort(addresses.begin(),
              addresses.end(),
              [](const expr::ParameterAddress& lhs, const expr::ParameterAddress& rhs) {
                  return expr::address_to_string(lhs) < expr::address_to_string(rhs);
              });
    addresses.erase(std::unique(addresses.begin(), addresses.end()), addresses.end());
    return addresses;
}

std::vector<StableId> finalize_workflow_subject_ids(std::vector<StableId> ids,
                                                    const std::vector<expr::ParameterAddress>& addresses) {
    ids.reserve(ids.size() + addresses.size());
    for (const auto& address : addresses) {
        if (!address.owner_id.is_nil()) {
            ids.push_back(address.owner_id);
        }
    }

    std::sort(ids.begin(), ids.end(), [](const StableId& lhs, const StableId& rhs) {
        return lhs.to_string() < rhs.to_string();
    });
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

void assign_batch_workflow_subjects(AnimationWorkflowSession& session,
                                    std::vector<StableId> subject_ids,
                                    std::vector<expr::ParameterAddress> subject_addresses) {
    session.subject_addresses =
        normalize_workflow_subject_addresses(std::move(subject_addresses));
    session.subject_ids =
        finalize_workflow_subject_ids(std::move(subject_ids), session.subject_addresses);
}

AnimationWorkflowRequest make_batch_workflow_request(std::string actor,
                                                     std::string summary) {
    AnimationWorkflowRequest workflow;
    workflow.actor = std::move(actor);
    workflow.kind = AnimationWorkflowKind::BatchEvaluation;
    workflow.non_destructive = false;
    workflow.create_version_snapshot = false;
    workflow.validate_before_commit = false;
    workflow.summary = std::move(summary);
    return workflow;
}

Status batch_workflow_side_effect_status(const AnimationWorkflowCommitReport& report) {
    Status status;
    status = first_error(std::move(status), report.workspace_status);
    status = first_error(std::move(status), report.facts_status);
    status = first_error(std::move(status), report.component_status);
    return status;
}

std::string resolve_batch_workflow_summary(std::string_view label,
                                           std::string_view fallback) {
    if (!label.empty()) {
        return std::string(label);
    }
    if (!fallback.empty()) {
        return std::string(fallback);
    }
    return "batch_evaluation";
}

void seed_workflow_commit_report(AnimationWorkflowCommitReport& report,
                                 const AnimationWorkflowSession& session) {
    report.workflow_id = session.workflow_id;
    report.workflow_key = session.workflow_key;
    report.actor = session.actor;
    report.kind = session.kind;
    report.baseline_revision = session.baseline_revision;
    report.baseline_recovery_id = session.baseline_recovery_id;
    report.started_at_ms = session.started_at_ms;
    report.subject_ids = session.subject_ids;
    report.subject_addresses = session.subject_addresses;
}

std::optional<bool> sticky_modified_override(const std::optional<bool>& modified) {
    if (!modified.value_or(false)) {
        return std::nullopt;
    }
    return modified;
}

AnimationBackgroundTaskSummary summarize_background_task(const BackgroundTask& task) {
    AnimationBackgroundTaskSummary summary;
    summary.task_id = task.task_id;
    summary.name = task.name;
    summary.label = task.request.label.empty() ? task.name : task.request.label;
    summary.state = task.state;
    summary.processed_targets = task.processed_targets;
    summary.total_targets = task.total_targets;
    summary.created_at_ms = task.created_at_ms;
    summary.started_at_ms = task.started_at_ms;
    summary.finished_at_ms = task.finished_at_ms;
    summary.has_report = task.report.has_value();
    summary.report_ok = task.report.has_value() && task.report->status.ok();
    summary.last_error = task.last_error;
    if (task.report.has_value()) {
        summary.evaluated_count = task.report->evaluated_count;
        summary.recovered_count = task.report->recovered_count;
        if (summary.processed_targets == 0) {
            summary.processed_targets = task.report->evaluated_count;
        }
        if (summary.total_targets == 0) {
            summary.total_targets = static_cast<u32>(task.report->targets.size());
        }
    }
    if (summary.total_targets == 0) {
        summary.total_targets = static_cast<u32>(task.request.targets.size());
    }
    return summary;
}

template <typename TaskCollection>
void append_background_task_summaries(const TaskCollection& tasks,
                                      std::vector<AnimationBackgroundTaskSummary>& summaries) {
    for (const auto& task : tasks) {
        summaries.push_back(summarize_background_task(task));
    }
}

i64 background_task_activity_time(const AnimationBackgroundTaskSummary& task) {
    return std::max({task.finished_at_ms, task.started_at_ms, task.created_at_ms});
}

auto background_task_order_key(const AnimationBackgroundTaskSummary& task) {
    return std::make_tuple(background_task_activity_time(task),
                           task.created_at_ms,
                           task.started_at_ms,
                           task.finished_at_ms,
                           static_cast<i32>(task.state),
                           task.task_id.to_string());
}

std::vector<AnimationBackgroundTaskSummary> collect_background_task_summaries(
    const BackgroundQueue& queue) {
    std::vector<AnimationBackgroundTaskSummary> summaries;
    const auto pending = queue.pending_tasks();
    const size_t total_count =
        pending.size() +
        queue.completed_tasks().size() +
        queue.failed_tasks().size() +
        queue.cancelled_tasks().size();
    summaries.reserve(total_count);
    append_background_task_summaries(pending, summaries);
    append_background_task_summaries(queue.completed_tasks(), summaries);
    append_background_task_summaries(queue.failed_tasks(), summaries);
    append_background_task_summaries(queue.cancelled_tasks(), summaries);
    std::sort(
        summaries.begin(),
        summaries.end(),
        [](const AnimationBackgroundTaskSummary& lhs,
           const AnimationBackgroundTaskSummary& rhs) {
            return background_task_order_key(rhs) < background_task_order_key(lhs);
        });
    return summaries;
}

const AnimationBackgroundTaskSummary* latest_background_task_summary(
    const std::vector<AnimationBackgroundTaskSummary>& tasks) {
    if (tasks.empty()) {
        return nullptr;
    }

    return &*std::max_element(
        tasks.begin(),
        tasks.end(),
        [](const AnimationBackgroundTaskSummary& lhs,
           const AnimationBackgroundTaskSummary& rhs) {
            return background_task_order_key(lhs) < background_task_order_key(rhs);
        });
}

const AnimationBackgroundTaskSummary* resolve_latest_background_task_summary(
    const std::vector<AnimationBackgroundTaskSummary>& tasks,
    const std::optional<AnimationBackgroundTaskSummary>& preferred) {
    if (preferred.has_value()) {
        const auto it = std::find_if(
            tasks.begin(),
            tasks.end(),
            [&](const AnimationBackgroundTaskSummary& task) {
                return task.task_id == preferred->task_id;
            });
        if (it != tasks.end()) {
            return &(*it);
        }
    }
    return latest_background_task_summary(tasks);
}

void write_background_task_summary_json(JsonWriter& writer,
                                        const AnimationBackgroundTaskSummary& task) {
    writer.begin_object();
    writer.write("task_id", task.task_id.to_string());
    writer.write("name", task.name);
    writer.write("label", task.label);
    writer.write("state", animation_background_task_state_name(task.state));
    writer.write("processed_targets", static_cast<i64>(task.processed_targets));
    writer.write("total_targets", static_cast<i64>(task.total_targets));
    writer.write("evaluated_count", static_cast<i64>(task.evaluated_count));
    writer.write("recovered_count", static_cast<i64>(task.recovered_count));
    writer.write("created_at_ms", task.created_at_ms);
    writer.write("started_at_ms", task.started_at_ms);
    writer.write("finished_at_ms", task.finished_at_ms);
    writer.write("has_report", task.has_report);
    writer.write("report_ok", task.report_ok);
    writer.write("last_error", task.last_error);
    writer.end_object();
}

void write_background_task_summary_array_json(
    JsonWriter& writer,
    const std::vector<AnimationBackgroundTaskSummary>& tasks) {
    writer.begin_array();
    for (const auto& task : tasks) {
        write_background_task_summary_json(writer, task);
    }
    writer.end_array();
}

std::string build_background_task_summaries_json(
    const std::vector<AnimationBackgroundTaskSummary>& tasks) {
    JsonWriter writer;
    write_background_task_summary_array_json(writer, tasks);
    return writer.to_string();
}

const char* source_kind_name(SourceKind kind) {
    switch (kind) {
    case SourceKind::Static: return "static";
    case SourceKind::Curve: return "curve";
    case SourceKind::Expression: return "expression";
    }
    return "unknown";
}

const char* bridge_kind_name(BridgeDescriptor::Kind kind) {
    switch (kind) {
    case BridgeDescriptor::Kind::Generic: return "generic";
    case BridgeDescriptor::Kind::Project: return "project";
    case BridgeDescriptor::Kind::TimelineNode: return "timeline_node";
    case BridgeDescriptor::Kind::TimelineTrack: return "timeline_track";
    case BridgeDescriptor::Kind::TimelineClip: return "timeline_clip";
    case BridgeDescriptor::Kind::EffectNode: return "effect_node";
    case BridgeDescriptor::Kind::EffectProcessor: return "effect_processor";
    case BridgeDescriptor::Kind::HistoryRecord: return "history_record";
    case BridgeDescriptor::Kind::DeliveryPackage: return "delivery_package";
    }
    return "unknown";
}

const char* channel_time_wrap_mode_name(TimeWrapMode wrap) {
    switch (wrap) {
    case TimeWrapMode::Clamp: return "clamp";
    case TimeWrapMode::Loop: return "loop";
    case TimeWrapMode::PingPong: return "ping_pong";
    }
    return "unknown";
}

const char* nested_time_wrap_contract_name(node::TimeWrapContract wrap) {
    switch (wrap) {
    case node::TimeWrapContract::Clamp: return "clamp";
    case node::TimeWrapContract::Loop: return "loop";
    case node::TimeWrapContract::PingPong: return "ping_pong";
    }
    return "unknown";
}

void write_rational_json(JsonWriter& writer, const Rational& value) {
    writer.begin_object();
    writer.write("num", value.num());
    writer.write("den", value.den());
    writer.end_object();
}

void write_channel_time_model_json(JsonWriter& writer, const ChannelTimeModel& model) {
    writer.begin_object();
    writer.write("enabled", model.enabled);
    writer.write("offset", model.offset);
    writer.write("scale", model.scale);
    writer.write("range_start", model.range_start);
    writer.write("range_end", model.range_end);
    writer.write("wrap", channel_time_wrap_mode_name(model.wrap));
    writer.end_object();
}

void write_nested_time_map_json(JsonWriter& writer, const node::NestedTimeMap& map) {
    writer.begin_object();
    writer.key("container_in");
    write_rational_json(writer, map.container_in);
    writer.key("source_in");
    write_rational_json(writer, map.source_in);
    writer.key("duration");
    write_rational_json(writer, map.duration);
    writer.key("source_duration");
    write_rational_json(writer, map.source_duration);
    writer.write("speed", map.speed);
    writer.write("wrap", nested_time_wrap_contract_name(map.wrap));
    writer.end_object();
}

void write_time_property_entry_json(JsonWriter& writer, const TimePropertyBridgeEntry& entry) {
    writer.begin_object();
    writer.write("object_id", to_string_or_empty(entry.object_id));
    writer.write("channel_id", to_string_or_empty(entry.channel_id));
    writer.write("object_name", entry.object_name);
    writer.write("address", expr::address_to_string(entry.address));
    writer.write("alias", entry.alias);
    writer.write("source_kind", source_kind_name(entry.source_kind));
    writer.write("value_type", expr::type_name(entry.value_type));
    writer.write("recoverable", entry.recoverable);
    writer.write("object_revision", static_cast<i64>(entry.object_revision));
    writer.write("channel_revision", static_cast<i64>(entry.channel_revision));
    writer.write("lifecycle_bound", entry.lifecycle_bound);
    writer.write("bridge_time_context_bound", entry.bridge_time_context_bound);
    writer.write("bridge_kind", bridge_kind_name(entry.bridge_kind));
    writer.write("bridge_display_name", entry.bridge_display_name);
    writer.key("resolved_container_duration");
    write_rational_json(writer, entry.resolved_container_duration);
    writer.key("resolved_source_duration");
    write_rational_json(writer, entry.resolved_source_duration);
    writer.write("timed", entry.timed);
    writer.write("bridgeable", entry.bridgeable);
    writer.write("status_ok", entry.status.ok());
    writer.write("status", entry.status.to_string());
    writer.key("time_model");
    write_channel_time_model_json(writer, entry.time_model);
    writer.key("nested_time_map");
    if (entry.nested_time_map.has_value()) {
        write_nested_time_map_json(writer, *entry.nested_time_map);
    } else {
        writer.value_null();
    }
    writer.end_object();
}

void write_time_property_entry_array_json(
    JsonWriter& writer,
    const std::vector<TimePropertyBridgeEntry>& entries) {
    writer.begin_array();
    for (const auto& entry : entries) {
        write_time_property_entry_json(writer, entry);
    }
    writer.end_array();
}

std::string build_time_property_entries_json(
    const std::vector<TimePropertyBridgeEntry>& entries) {
    JsonWriter writer;
    write_time_property_entry_array_json(writer, entries);
    return writer.to_string();
}

void write_time_bridge_application_entry_json(JsonWriter& writer,
                                              const TimeBridgeApplicationEntry& entry) {
    writer.begin_object();
    writer.key("property");
    write_time_property_entry_json(writer, entry.property);
    writer.key("bridge");
    if (entry.bridge.has_value()) {
        const auto target = entry.bridge->target_ref();
        writer.begin_object();
        writer.write("object_id", to_string_or_empty(entry.bridge->object_id));
        writer.write("kind", bridge_kind_name(entry.bridge->kind));
        writer.write("display_name", entry.bridge->display_name);
        writer.write("core_route", entry.bridge->core_route);
        writer.write("type_id", entry.bridge->type_id);
        writer.write("external_key", entry.bridge->external_key);
        writer.write("target", target.external_locator);
        writer.write("target_type", target.type_name);
        writer.end_object();
    } else {
        writer.value_null();
    }
    writer.write("bridge_status_ok", entry.bridge_status.ok());
    writer.write("bridge_status", entry.bridge_status.to_string());
    writer.write("status_ok", entry.status.ok());
    writer.write("status", entry.status.to_string());
    writer.write("ready", entry.ready);
    writer.end_object();
}

void write_time_bridge_application_entry_array_json(
    JsonWriter& writer,
    const std::vector<TimeBridgeApplicationEntry>& entries) {
    writer.begin_array();
    for (const auto& entry : entries) {
        write_time_bridge_application_entry_json(writer, entry);
    }
    writer.end_array();
}

std::string build_time_bridge_application_entries_json(
    const std::vector<TimeBridgeApplicationEntry>& entries) {
    JsonWriter writer;
    write_time_bridge_application_entry_array_json(writer, entries);
    return writer.to_string();
}

void write_motion_graphics_governance_entry_json(
    JsonWriter& writer,
    const MotionGraphicsGovernanceEntry& entry) {
    writer.begin_object();
    writer.write("root_object_id", entry.root_object_id.to_string());
    writer.write("template_name", entry.template_name);
    writer.write("category", entry.category);
    writer.write("duration", entry.duration);
    writer.write("object_count", static_cast<i64>(entry.object_count));
    writer.write("parameter_count", static_cast<i64>(entry.parameter_count));
    writer.write("parameter_channel_count", static_cast<i64>(entry.parameter_channel_count));
    writer.write("parameter_schema_channel_count",
                 static_cast<i64>(entry.parameter_schema_channel_count));
    writer.write("parameter_component_channel_count",
                 static_cast<i64>(entry.parameter_component_channel_count));
    writer.end_object();
}

void write_motion_graphics_governance_entry_array_json(
    JsonWriter& writer,
    const std::vector<MotionGraphicsGovernanceEntry>& entries) {
    writer.begin_array();
    for (const auto& entry : entries) {
        write_motion_graphics_governance_entry_json(writer, entry);
    }
    writer.end_array();
}

std::string build_motion_graphics_governance_entries_json(
    const std::vector<MotionGraphicsGovernanceEntry>& entries) {
    JsonWriter writer;
    write_motion_graphics_governance_entry_array_json(writer, entries);
    return writer.to_string();
}

const char* runtime_diagnostic_severity_name(expr::DiagnosticSeverity severity) {
    switch (severity) {
    case expr::DiagnosticSeverity::Info: return "info";
    case expr::DiagnosticSeverity::Warning: return "warning";
    case expr::DiagnosticSeverity::Error: return "error";
    }
    return "unknown";
}

void write_runtime_binding_health_json(JsonWriter& writer,
                                       const expr::RuntimeBindingHealth& binding) {
    writer.begin_object();
    writer.write("address", expr::address_to_string(binding.address));
    writer.write("alias", binding.alias);
    writer.write("status_ok", binding.status.ok());
    writer.write("status", binding.status.to_string());
    writer.write("last_failure_reason",
                 expr::binding_failure_reason_name(binding.last_failure_reason));
    writer.write("enabled", binding.enabled);
    writer.write("compiled", binding.compiled);
    writer.write("needs_recovery", binding.needs_recovery);
    writer.write("recoverable", binding.recoverable);
    writer.write("has_last_context", binding.has_last_context);
    writer.write("evaluation_count", static_cast<i64>(binding.evaluation_count));
    writer.write("recovery_count", static_cast<i64>(binding.recovery_count));
    writer.end_object();
}

void write_runtime_binding_health_array_json(
    JsonWriter& writer,
    const std::vector<expr::RuntimeBindingHealth>& bindings) {
    writer.begin_array();
    for (const auto& binding : bindings) {
        write_runtime_binding_health_json(writer, binding);
    }
    writer.end_array();
}

std::string build_runtime_binding_health_json(
    const std::vector<expr::RuntimeBindingHealth>& bindings) {
    JsonWriter writer;
    write_runtime_binding_health_array_json(writer, bindings);
    return writer.to_string();
}

void write_runtime_diagnostic_json(JsonWriter& writer,
                                   const expr::RuntimeDiagnostic& diagnostic) {
    writer.begin_object();
    writer.write("severity", runtime_diagnostic_severity_name(diagnostic.severity));
    writer.write("status_ok", diagnostic.status.ok());
    writer.write("status", diagnostic.status.to_string());
    writer.write("address", expr::address_to_string(diagnostic.address));
    writer.write("alias", diagnostic.alias);
    writer.write("stage", diagnostic.stage);
    writer.write("message", diagnostic.message);
    writer.write("recoverable", diagnostic.recoverable);
    writer.write("recovered", diagnostic.recovered);
    writer.write("timestamp_ms", diagnostic.timestamp_ms);
    writer.end_object();
}

void write_runtime_diagnostic_array_json(
    JsonWriter& writer,
    const std::vector<expr::RuntimeDiagnostic>& diagnostics) {
    writer.begin_array();
    for (const auto& diagnostic : diagnostics) {
        write_runtime_diagnostic_json(writer, diagnostic);
    }
    writer.end_array();
}

std::string build_runtime_diagnostics_json(
    const std::vector<expr::RuntimeDiagnostic>& diagnostics) {
    JsonWriter writer;
    write_runtime_diagnostic_array_json(writer, diagnostics);
    return writer.to_string();
}

void write_stable_id_array_json(JsonWriter& writer,
                                const std::vector<StableId>& ids) {
    writer.begin_array();
    for (const auto& id : ids) {
        writer.value_string(to_string_or_empty(id));
    }
    writer.end_array();
}

std::string build_stable_id_array_json(const std::vector<StableId>& ids) {
    JsonWriter writer;
    write_stable_id_array_json(writer, ids);
    return writer.to_string();
}

void write_parameter_address_array_json(JsonWriter& writer,
                                        const std::vector<expr::ParameterAddress>& addresses) {
    writer.begin_array();
    for (const auto& address : addresses) {
        writer.value_string(expr::address_to_string(address));
    }
    writer.end_array();
}

std::string build_parameter_address_array_json(
    const std::vector<expr::ParameterAddress>& addresses) {
    JsonWriter writer;
    write_parameter_address_array_json(writer, addresses);
    return writer.to_string();
}

void write_runtime_evaluation_order_json(
    JsonWriter& writer,
    const std::vector<expr::ParameterAddress>& order) {
    writer.begin_array();
    for (const auto& address : order) {
        writer.value_string(expr::address_to_string(address));
    }
    writer.end_array();
}

void write_runtime_evaluation_summary_json(
    JsonWriter& writer,
    const expr::RuntimeEvaluationSummary& summary) {
    writer.begin_object();
    writer.write("total_bindings", static_cast<i64>(summary.total_bindings));
    writer.write("evaluated_bindings", static_cast<i64>(summary.evaluated_bindings));
    writer.write("disabled_bindings", static_cast<i64>(summary.disabled_bindings));
    writer.write("failed_bindings", static_cast<i64>(summary.failed_bindings));
    writer.write("recovered_bindings", static_cast<i64>(summary.recovered_bindings));
    writer.write("started_at_ms", summary.started_at_ms);
    writer.write("finished_at_ms", summary.finished_at_ms);
    writer.write("status_ok", summary.status.ok());
    writer.write("status", summary.status.to_string());
    writer.key("order");
    write_runtime_evaluation_order_json(writer, summary.order);
    writer.end_object();
}

std::string build_runtime_evaluation_summary_json(
    const expr::RuntimeEvaluationSummary& summary) {
    JsonWriter writer;
    write_runtime_evaluation_summary_json(writer, summary);
    return writer.to_string();
}

Result<void> clear_session_facts(core::LifecycleKernel* lifecycle, std::string_view fact_prefix) {
    if (lifecycle == nullptr || fact_prefix.empty()) {
        return {};
    }

    core::LifecycleBridge bridge(lifecycle);
    for (const auto suffix : kSessionFactSuffixes) {
        HOLA_TRY(bridge.clear_session_fact(
            std::string(fact_prefix) + "." + std::string(suffix)));
    }
    return {};
}

} // namespace

const char* animation_workflow_kind_name(AnimationWorkflowKind kind) {
    switch (kind) {
    case AnimationWorkflowKind::ObjectMutation: return "object_mutation";
    case AnimationWorkflowKind::BridgeMutation: return "bridge_mutation";
    case AnimationWorkflowKind::BatchEvaluation: return "batch_evaluation";
    case AnimationWorkflowKind::DiagnosticsRecovery: return "diagnostics_recovery";
    case AnimationWorkflowKind::DeliveryHandoff: return "delivery_handoff";
    }
    return "unknown";
}

const char* animation_module_state_name(core::ModuleAssemblyState state) {
    switch (state) {
    case core::ModuleAssemblyState::Planned: return "planned";
    case core::ModuleAssemblyState::Starting: return "starting";
    case core::ModuleAssemblyState::Ready: return "ready";
    case core::ModuleAssemblyState::Degraded: return "degraded";
    case core::ModuleAssemblyState::Failed: return "failed";
    case core::ModuleAssemblyState::Stopped: return "stopped";
    case core::ModuleAssemblyState::Disabled: return "disabled";
    }
    return "unknown";
}

const char* animation_background_task_state_name(BackgroundTaskState state) {
    switch (state) {
    case BackgroundTaskState::Pending: return "pending";
    case BackgroundTaskState::Running: return "running";
    case BackgroundTaskState::Completed: return "completed";
    case BackgroundTaskState::Failed: return "failed";
    case BackgroundTaskState::Cancelled: return "cancelled";
    }
    return "unknown";
}

std::string animation_workspace_restore_fact_prefix(std::string_view binding_key,
                                                    const StableId& entry_id) {
    std::string prefix(kWorkspaceRestoreFactPrefixRoot);
    if (!binding_key.empty()) {
        prefix += binding_key;
        return prefix;
    }

    prefix += "animation";
    if (!entry_id.is_nil()) {
        prefix += '.';
        prefix += entry_id.to_string();
    }
    return prefix;
}

AnimationProductionSession::AnimationProductionSession(
    AnimationDocument* document,
    core::LifecycleKernel* lifecycle,
    AnimationProductionSessionOptions options)
    : bridge_(lifecycle)
    , options_(std::move(options)) {
    register_animation_production_types();
    attach_document(document);
}

AnimationProductionSession::~AnimationProductionSession() {
    disconnect_document_signals();
}

void AnimationProductionSession::attach_document(AnimationDocument* document) {
    if (document_ == document) {
        return;
    }

    disconnect_document_signals();
    document_ = document;
    last_background_task_summary_.reset();
    connect_document_signals();
}

void AnimationProductionSession::connect_document_signals() {
    if (document_ == nullptr ||
        document_batch_executed_connection_ != 0 ||
        document_task_updated_connection_ != 0 ||
        document_version_created_connection_ != 0 ||
        document_recovery_point_created_connection_ != 0) {
        return;
    }

    document_batch_executed_connection_ =
        document_->on_batch_executed.connect([this](const BatchReport& report) {
            handle_batch_executed(report);
        });
    document_task_updated_connection_ =
        document_->on_task_updated.connect([this](const BackgroundTask& task) {
            handle_background_task_update(task);
        });
    document_version_created_connection_ =
        document_->on_version_created.connect([this](const VersionSnapshot& snapshot) {
            handle_version_created(snapshot);
        });
    document_recovery_point_created_connection_ =
        document_->on_recovery_point_created.connect([this](const RecoveryPoint& point) {
            handle_recovery_point_created(point);
        });
}

void AnimationProductionSession::disconnect_document_signals() {
    if (document_ != nullptr && document_batch_executed_connection_ != 0) {
        document_->on_batch_executed.disconnect(document_batch_executed_connection_);
        document_batch_executed_connection_ = 0;
    }
    if (document_ != nullptr && document_task_updated_connection_ != 0) {
        document_->on_task_updated.disconnect(document_task_updated_connection_);
        document_task_updated_connection_ = 0;
    }
    if (document_ != nullptr && document_version_created_connection_ != 0) {
        document_->on_version_created.disconnect(document_version_created_connection_);
        document_version_created_connection_ = 0;
    }
    if (document_ != nullptr && document_recovery_point_created_connection_ != 0) {
        document_->on_recovery_point_created.disconnect(document_recovery_point_created_connection_);
        document_recovery_point_created_connection_ = 0;
    }
}

bool AnimationProductionSession::has_runtime_lifecycle_sync_context() const {
    return bridge_.lifecycle() != nullptr &&
           (!runtime_lifecycle_sync_.binding_key.empty() ||
            !runtime_lifecycle_sync_.fact_prefix.empty() ||
            !runtime_lifecycle_sync_.surface.empty() ||
            !runtime_lifecycle_sync_.kind.empty() ||
            !runtime_lifecycle_sync_.primary_path.empty() ||
            !runtime_lifecycle_sync_.recovery_path.empty() ||
            !runtime_lifecycle_sync_.display_name.empty() ||
            runtime_lifecycle_sync_.modified.has_value() ||
           runtime_lifecycle_sync_.restore_on_launch.has_value());
}

void AnimationProductionSession::sync_runtime_lifecycle_state(std::string_view detail) {
    if (document_ == nullptr || !has_runtime_lifecycle_sync_context()) {
        return;
    }

    if (options_.auto_sync_workspace_entry) {
        (void)sync_workspace_entry();
    }
    if (options_.auto_sync_session_facts) {
        (void)sync_session_facts();
    }
    if (options_.auto_publish_component_state) {
        (void)publish_state(detail, false);
    }
}

void AnimationProductionSession::handle_batch_executed(const BatchReport& report) {
    (void)report;
    sync_runtime_lifecycle_state("batch_executed");
}

void AnimationProductionSession::handle_background_task_update(const BackgroundTask& task) {
    last_background_task_summary_ = summarize_background_task(task);
    sync_runtime_lifecycle_state("background_task_update");
}

void AnimationProductionSession::handle_version_created(const VersionSnapshot& snapshot) {
    (void)snapshot;
    sync_runtime_lifecycle_state("version_created");
}

void AnimationProductionSession::handle_recovery_point_created(const RecoveryPoint& point) {
    (void)point;
    sync_runtime_lifecycle_state("recovery_point_created");
}

void AnimationProductionSession::bind_runtime_lifecycle_sync(RuntimeLifecycleSyncContext context) {
    runtime_lifecycle_sync_ = std::move(context);
}

void AnimationProductionSession::clear_runtime_lifecycle_sync() {
    runtime_lifecycle_sync_ = {};
}

AnimationWorkspaceBindingContext AnimationProductionSession::resolve_workspace_context(
    AnimationWorkspaceBindingContext context) const {
    if (context.binding_key.empty()) {
        context.binding_key = runtime_lifecycle_sync_.binding_key;
    }
    if (context.surface.empty()) {
        context.surface = runtime_lifecycle_sync_.surface;
    }
    if (context.kind.empty()) {
        context.kind = runtime_lifecycle_sync_.kind;
    }
    if (context.primary_path.empty()) {
        context.primary_path = runtime_lifecycle_sync_.primary_path;
    }
    if (context.recovery_path.empty()) {
        context.recovery_path = runtime_lifecycle_sync_.recovery_path;
    }
    if (context.display_name.empty()) {
        context.display_name = runtime_lifecycle_sync_.display_name;
    }
    if (!context.modified.has_value()) {
        context.modified = runtime_lifecycle_sync_.modified;
    }
    if (!context.restore_on_launch.has_value()) {
        context.restore_on_launch = runtime_lifecycle_sync_.restore_on_launch;
    }
    return context;
}

std::string AnimationProductionSession::resolve_fact_prefix(std::string_view fact_prefix) const {
    if (fact_prefix.empty()) {
        return runtime_lifecycle_sync_.fact_prefix.empty()
            ? std::string(kDefaultFactPrefix)
            : runtime_lifecycle_sync_.fact_prefix;
    }
    if (fact_prefix == kDefaultFactPrefix && !runtime_lifecycle_sync_.fact_prefix.empty()) {
        return runtime_lifecycle_sync_.fact_prefix;
    }
    return std::string(fact_prefix);
}

AnimationWorkspaceEntryView AnimationProductionSession::describe_workspace_entry(
    AnimationWorkspaceBindingContext context) const {
    AnimationWorkspaceEntryView view;
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return view;
    }

    context = resolve_workspace_context(std::move(context));

    const AnimationDocument& document = *document_result.value();
    const auto state = snapshot();

    view.entry_id = document.document_id();
    view.document_id = document.document_id();
    view.binding_key = context.binding_key.empty()
        ? default_binding_key(document)
        : context.binding_key;
    view.surface = context.surface.empty()
        ? options_.workspace_surface
        : context.surface;
    view.kind = context.kind.empty()
        ? options_.workspace_kind
        : context.kind;
    view.display_name = context.display_name.empty()
        ? default_display_name(document)
        : context.display_name;
    view.primary_path = path::normalize(
        context.primary_path.empty()
            ? default_surface_path(document)
            : context.primary_path);
    view.recovery_path = context.recovery_path.empty()
        ? default_recovery_path(document)
        : path::normalize(context.recovery_path);
    view.modified = context.modified.value_or(state.modified);
    view.restore_on_launch = context.restore_on_launch.value_or(
        view.modified ||
        !view.primary_path.empty() ||
        !view.recovery_path.empty());
    view.revision = document.revision();
    view.object_count = state.governance.object_count;
    view.channel_count = state.governance.channel_count;
    view.audit_entry_count = static_cast<u32>(document.audit_log().size());
    view.version_count = static_cast<u32>(document.versions().size());
    view.recovery_point_count = static_cast<u32>(document.recovery_points().size());
    view.last_recovered = state.last_recovered;
    view.lifecycle_bound_objects = state.governance.lifecycle_bound_objects;
    view.bridge_total = state.governance.bridge_manifest.total_entries;
    view.bridge_resolved = state.governance.bridge_manifest.resolved_entries;
    view.bridge_unresolved = state.governance.bridge_manifest.unresolved_entries;
    view.motion_graphics_instance_count =
        state.governance.motion_graphics_manifest.total_instances;
    view.motion_graphics_object_count =
        state.governance.motion_graphics_manifest.total_objects;
    view.motion_graphics_parameter_count =
        state.governance.motion_graphics_manifest.total_parameters;
    view.motion_graphics_parameter_channel_count =
        state.governance.motion_graphics_manifest.total_parameter_channels;
    view.motion_graphics_parameter_schema_channel_count =
        state.governance.motion_graphics_manifest.total_parameter_schema_channels;
    view.motion_graphics_parameter_component_channel_count =
        state.governance.motion_graphics_manifest.total_parameter_component_channels;
    view.motion_graphics_instances = state.governance.motion_graphics_manifest.instances;
    view.time_property_total_channels = state.governance.time_property_manifest.total_channels;
    view.time_property_timed_channels = state.governance.time_property_manifest.timed_channels;
    view.time_property_bridgeable_channels =
        state.governance.time_property_manifest.bridgeable_channels;
    view.time_property_blocked_channels = state.governance.time_property_manifest.blocked_channels;
    view.time_property_fully_bridgeable =
        state.governance.time_property_manifest.fully_bridgeable;
    view.time_properties = state.governance.time_property_manifest.channels;
    view.time_bridge_total_entries =
        state.governance.time_bridge_application_manifest.total_entries;
    view.time_bridge_ready_entries =
        state.governance.time_bridge_application_manifest.ready_entries;
    view.time_bridge_blocked_entries =
        state.governance.time_bridge_application_manifest.blocked_entries;
    view.time_bridge_fully_resolved =
        state.governance.time_bridge_application_manifest.fully_resolved;
    view.time_bridge_entries = state.governance.time_bridge_application_manifest.entries;
    view.pending_background_tasks = static_cast<u32>(document.background_queue().pending_count());
    view.completed_background_tasks = static_cast<u32>(document.background_queue().completed_tasks().size());
    view.failed_background_tasks = static_cast<u32>(document.background_queue().failed_tasks().size());
    view.cancelled_background_tasks = static_cast<u32>(document.background_queue().cancelled_tasks().size());
    view.background_tasks = state.background_tasks;
    view.runtime_total_bindings = state.governance.runtime_health.total_bindings;
    view.runtime_compiled_bindings = state.governance.runtime_health.compiled_bindings;
    view.runtime_disabled_bindings = state.governance.runtime_health.disabled_bindings;
    view.runtime_bindings_needing_recovery = state.governance.runtime_health.bindings_needing_recovery;
    view.runtime_failed_bindings = state.governance.runtime_health.failed_bindings;
    view.runtime_recovered_bindings = state.governance.runtime_health.recovered_bindings;
    view.runtime_total_recovery_count = state.governance.runtime_health.total_recovery_count;
    view.runtime_has_errors = state.governance.runtime_health.has_errors;
    view.runtime_recovery_required = state.governance.runtime_health.recovery_required;
    view.runtime_bindings = state.governance.runtime_health.bindings;
    view.runtime_diagnostics = state.governance.runtime_health.diagnostics;
    view.runtime_last_summary = state.governance.runtime_health.last_summary;
    view.runtime_status = state.governance.runtime_health.status;
    view.has_blockers = state.governance.has_blockers;
    view.non_destructive_ready = state.governance.non_destructive_ready;
    view.batch_ready = state.governance.batch_ready;
    view.delivery_ready = state.governance.delivery_ready;
    view.module_state = state.module_state;
    view.summary = state.summary;
    if (last_commit_.has_value()) {
        view.last_workflow_id = last_commit_->workflow_id;
        view.last_workflow_key = last_commit_->workflow_key;
        view.last_workflow_actor = last_commit_->actor;
        view.last_workflow_kind = last_commit_->kind;
        view.last_workflow_baseline_revision = last_commit_->baseline_revision;
        view.last_workflow_committed_revision = last_commit_->committed_revision;
        view.last_workflow_baseline_recovery_id = last_commit_->baseline_recovery_id;
        view.last_version_id = last_commit_->version_id;
        view.last_workflow_started_at_ms = last_commit_->started_at_ms;
        view.last_workflow_subject_ids = last_commit_->subject_ids;
        view.last_workflow_subject_addresses = last_commit_->subject_addresses;
    }
    view.metadata_json = context.metadata_json.empty()
        ? build_workspace_metadata_json(document, state, view)
        : std::move(context.metadata_json);
    return view;
}

Result<void> AnimationProductionSession::sync_workspace_entry(AnimationWorkspaceBindingContext context) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    AnimationDocument& document = *document_result.value();
    context = resolve_workspace_context(std::move(context));
    auto view = describe_workspace_entry(context);
    if (!context.modified.has_value()) {
        const bool synced_modified =
            document.background_queue().pending_count() != 0 ||
            !document.background_queue().failed_tasks().empty();
        if (view.modified != synced_modified) {
            view.modified = synced_modified;
            if (!context.restore_on_launch.has_value()) {
                view.restore_on_launch =
                    view.modified ||
                    !view.primary_path.empty() ||
                    !view.recovery_path.empty();
            }
            if (context.metadata_json.empty()) {
                auto state = snapshot();
                state.modified = synced_modified;
                view.metadata_json = build_workspace_metadata_json(document, state, view);
            }
        }
    }

    core::LifecycleWorkspaceEntryDescriptor descriptor;
    descriptor.entry_id = view.entry_id;
    descriptor.binding_key = view.binding_key;
    descriptor.module = options_.workspace_module;
    descriptor.surface = view.surface;
    descriptor.kind = view.kind;
    descriptor.display_name = view.display_name;
    descriptor.primary_path = view.primary_path;
    descriptor.recovery_path = view.recovery_path;
    descriptor.modified = view.modified;
    descriptor.restore_on_launch = view.restore_on_launch;
    descriptor.last_recovered = view.last_recovered;
    descriptor.metadata_json = view.metadata_json;
    HOLA_TRY(bridge_.sync_workspace_entry(descriptor));

    auto runtime_context = runtime_lifecycle_sync_;
    runtime_context.lifecycle = bridge_.lifecycle();
    runtime_context.binding_key = view.binding_key;
    runtime_context.surface = view.surface;
    runtime_context.kind = view.kind;
    runtime_context.primary_path = view.primary_path;
    runtime_context.recovery_path = view.recovery_path;
    runtime_context.display_name = view.display_name;
    runtime_context.modified = sticky_modified_override(context.modified);
    runtime_context.restore_on_launch = view.restore_on_launch;

    if (is_workspace_restore_fact_prefix(runtime_context.fact_prefix)) {
        const std::string next_prefix =
            animation_workspace_restore_fact_prefix(view.binding_key, view.entry_id);
        if (runtime_context.fact_prefix != next_prefix) {
            HOLA_TRY(clear_session_facts(runtime_lifecycle_sync_.lifecycle,
                                         runtime_lifecycle_sync_.fact_prefix));
            runtime_context.fact_prefix = next_prefix;
            bind_runtime_lifecycle_sync(std::move(runtime_context));
            HOLA_TRY(sync_session_facts(next_prefix, context));

            last_synced_workspace_revision_ = document.revision();
            on_workspace_synced.emit(view);
            return {};
        }
    }

    bind_runtime_lifecycle_sync(std::move(runtime_context));
    last_synced_workspace_revision_ = document.revision();
    on_workspace_synced.emit(view);
    return {};
}

Result<void> AnimationProductionSession::remove_workspace_entry(std::string_view binding_key) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    const std::string resolved_key = binding_key.empty()
        ? (runtime_lifecycle_sync_.binding_key.empty()
            ? default_binding_key(*document_result.value())
            : runtime_lifecycle_sync_.binding_key)
        : std::string(binding_key);
    HOLA_TRY(bridge_.remove_workspace_entry(resolved_key));
    HOLA_TRY(clear_session_facts(runtime_lifecycle_sync_.lifecycle,
                                 runtime_lifecycle_sync_.fact_prefix));
    clear_runtime_lifecycle_sync();
    return {};
}

AnimationGovernanceSnapshot AnimationProductionSession::snapshot() const {
    AnimationGovernanceSnapshot state;
    const auto document_result = require_document();
    if (!document_result.ok()) {
        state.module_state = core::ModuleAssemblyState::Disabled;
        state.status = document_result.error();
        state.summary = "document=unavailable state=disabled";
        return state;
    }

    const AnimationDocument& document = *document_result.value();
    state.document_id = document.document_id();
    state.document_name = document.name();
    state.schema_version = document.schema_version();
    state.revision = document.revision();
    state.audit_entry_count = static_cast<u32>(document.audit_log().size());
    state.pending_background_tasks = static_cast<u32>(document.background_queue().pending_count());
    state.completed_background_tasks = static_cast<u32>(document.background_queue().completed_tasks().size());
    state.failed_background_tasks = static_cast<u32>(document.background_queue().failed_tasks().size());
    state.cancelled_background_tasks = static_cast<u32>(document.background_queue().cancelled_tasks().size());
    state.background_tasks = collect_background_task_summaries(document.background_queue());
    state.governance = document.governance_report();
    state.last_recovered = state.governance.last_recovered_binding_count;
    state.modified = is_modified(document);
    state.module_state = resolve_module_state(state);
    state.status = state.governance.status;
    state.summary = make_summary(state);
    return state;
}

AnimationGovernanceSnapshot AnimationProductionSession::publish_state(std::string_view detail,
                                                                     bool required) {
    AnimationGovernanceSnapshot state = snapshot();
    core::LifecycleComponentDescriptor descriptor;
    descriptor.key = options_.component_key.empty()
        ? "animation.document"
        : options_.component_key;
    descriptor.module = options_.workspace_module.empty()
        ? "animation"
        : options_.workspace_module;
    descriptor.component = options_.component_name.empty()
        ? "animation_production_session"
        : options_.component_name;
    descriptor.required = required;
    descriptor.service_name = options_.service_name;

    const std::string resolved_detail = detail.empty() ? state.summary : std::string(detail);
    const auto publish_result = bridge_.set_component_state(
        descriptor,
        state.module_state,
        resolved_detail);
    state.publish_status = publish_result.ok() ? Status{} : publish_result.error();
    on_state_published.emit(state);
    return state;
}

Result<void> AnimationProductionSession::sync_session_facts(std::string_view fact_prefix,
                                                            AnimationWorkspaceBindingContext context) {
    const std::string prefix = resolve_fact_prefix(fact_prefix);
    if (prefix.empty()) {
        return Status::invalid_argument("fact prefix is empty", std::string(kAnimationProductionDomain));
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    context = resolve_workspace_context(std::move(context));
    const AnimationDocument& document = *document_result.value();
    const auto state = snapshot();
    const auto view = describe_workspace_entry(context);

    auto* previous_lifecycle = runtime_lifecycle_sync_.lifecycle;
    const std::string previous_prefix = runtime_lifecycle_sync_.fact_prefix;
    if (!previous_prefix.empty() &&
        (previous_lifecycle != bridge_.lifecycle() || previous_prefix != prefix)) {
        HOLA_TRY(clear_session_facts(previous_lifecycle, previous_prefix));
    }

    RuntimeLifecycleSyncContext runtime_context;
    runtime_context.lifecycle = bridge_.lifecycle();
    runtime_context.binding_key = view.binding_key;
    runtime_context.surface = view.surface;
    runtime_context.kind = view.kind;
    runtime_context.primary_path = view.primary_path;
    runtime_context.recovery_path = view.recovery_path;
    runtime_context.display_name = view.display_name;
    runtime_context.modified = sticky_modified_override(context.modified);
    runtime_context.restore_on_launch = view.restore_on_launch;
    runtime_context.fact_prefix = prefix;
    bind_runtime_lifecycle_sync(std::move(runtime_context));

    auto set_fact = [&](std::string_view key_suffix, const std::string& value) -> Result<void> {
        return bridge_.set_session_fact(prefix + "." + std::string(key_suffix), value);
    };

    HOLA_TRY(set_fact("document_id", document.document_id().to_string()));
    HOLA_TRY(set_fact("binding_key", view.binding_key));
    HOLA_TRY(set_fact("surface", view.surface));
    HOLA_TRY(set_fact("kind", view.kind));
    HOLA_TRY(set_fact("display_name", view.display_name));
    HOLA_TRY(set_fact("name", document.name()));
    HOLA_TRY(set_fact("schema_version", document.schema_version().to_string()));
    HOLA_TRY(set_fact("revision", std::to_string(document.revision())));
    HOLA_TRY(set_fact("object_count", std::to_string(state.governance.object_count)));
    HOLA_TRY(set_fact("channel_count", std::to_string(state.governance.channel_count)));
    HOLA_TRY(set_fact("audit_count", std::to_string(state.audit_entry_count)));
    HOLA_TRY(set_fact("version_count", std::to_string(state.governance.version_count)));
    HOLA_TRY(set_fact("recovery_point_count", std::to_string(state.governance.recovery_point_count)));
    HOLA_TRY(set_fact("last_recovered", std::to_string(state.last_recovered)));
    HOLA_TRY(set_fact("lifecycle_bound_objects", std::to_string(state.governance.lifecycle_bound_objects)));
    HOLA_TRY(set_fact("bridge_total", std::to_string(state.governance.bridge_manifest.total_entries)));
    HOLA_TRY(set_fact("bridge_resolved", std::to_string(state.governance.bridge_manifest.resolved_entries)));
    HOLA_TRY(set_fact("bridge_unresolved", std::to_string(state.governance.bridge_manifest.unresolved_entries)));
    HOLA_TRY(set_fact("motion_graphics_instance_count",
                      std::to_string(state.governance.motion_graphics_manifest.total_instances)));
    HOLA_TRY(set_fact("motion_graphics_object_count",
                      std::to_string(state.governance.motion_graphics_manifest.total_objects)));
    HOLA_TRY(set_fact("motion_graphics_parameter_count",
                      std::to_string(state.governance.motion_graphics_manifest.total_parameters)));
    HOLA_TRY(set_fact("motion_graphics_parameter_channel_count",
                      std::to_string(
                          state.governance.motion_graphics_manifest.total_parameter_channels)));
    HOLA_TRY(set_fact("motion_graphics_parameter_schema_channel_count",
                      std::to_string(
                          state.governance.motion_graphics_manifest
                              .total_parameter_schema_channels)));
    HOLA_TRY(set_fact("motion_graphics_parameter_component_channel_count",
                      std::to_string(
                          state.governance.motion_graphics_manifest
                              .total_parameter_component_channels)));
    HOLA_TRY(set_fact("motion_graphics_instances_json",
                      build_motion_graphics_governance_entries_json(
                          state.governance.motion_graphics_manifest.instances)));
    HOLA_TRY(set_fact("time_property_total_channels",
                      std::to_string(state.governance.time_property_manifest.total_channels)));
    HOLA_TRY(set_fact("time_property_timed_channels",
                      std::to_string(state.governance.time_property_manifest.timed_channels)));
    HOLA_TRY(set_fact("time_property_bridgeable_channels",
                      std::to_string(state.governance.time_property_manifest.bridgeable_channels)));
    HOLA_TRY(set_fact("time_property_blocked_channels",
                      std::to_string(state.governance.time_property_manifest.blocked_channels)));
    HOLA_TRY(set_fact("time_property_fully_bridgeable",
                      bool_text(state.governance.time_property_manifest.fully_bridgeable)));
    HOLA_TRY(set_fact("time_properties_json",
                      build_time_property_entries_json(
                          state.governance.time_property_manifest.channels)));
    HOLA_TRY(set_fact("time_bridge_total_entries",
                      std::to_string(
                          state.governance.time_bridge_application_manifest.total_entries)));
    HOLA_TRY(set_fact("time_bridge_ready_entries",
                      std::to_string(
                          state.governance.time_bridge_application_manifest.ready_entries)));
    HOLA_TRY(set_fact("time_bridge_blocked_entries",
                      std::to_string(
                          state.governance.time_bridge_application_manifest.blocked_entries)));
    HOLA_TRY(set_fact("time_bridge_fully_resolved",
                      bool_text(
                          state.governance.time_bridge_application_manifest.fully_resolved)));
    HOLA_TRY(set_fact("time_bridge_entries_json",
                      build_time_bridge_application_entries_json(
                          state.governance.time_bridge_application_manifest.entries)));
    HOLA_TRY(set_fact("pending_background_tasks", std::to_string(state.pending_background_tasks)));
    HOLA_TRY(set_fact("completed_background_tasks", std::to_string(state.completed_background_tasks)));
    HOLA_TRY(set_fact("failed_background_tasks", std::to_string(state.failed_background_tasks)));
    HOLA_TRY(set_fact("cancelled_background_tasks", std::to_string(state.cancelled_background_tasks)));
    HOLA_TRY(set_fact("background_task_count",
                      std::to_string(state.background_tasks.size())));
    HOLA_TRY(set_fact("background_tasks_json",
                      build_background_task_summaries_json(state.background_tasks)));
    if (const auto* latest_task =
            resolve_latest_background_task_summary(state.background_tasks,
                                                   last_background_task_summary_);
        latest_task != nullptr) {
        HOLA_TRY(set_fact("latest_background_task_id", latest_task->task_id.to_string()));
        HOLA_TRY(set_fact("latest_background_task_name", latest_task->name));
        HOLA_TRY(set_fact("latest_background_task_label", latest_task->label));
        HOLA_TRY(set_fact("latest_background_task_state",
                          animation_background_task_state_name(latest_task->state)));
        HOLA_TRY(set_fact("latest_background_task_processed_targets",
                          std::to_string(latest_task->processed_targets)));
        HOLA_TRY(set_fact("latest_background_task_total_targets",
                          std::to_string(latest_task->total_targets)));
        HOLA_TRY(set_fact("latest_background_task_evaluated_count",
                          std::to_string(latest_task->evaluated_count)));
        HOLA_TRY(set_fact("latest_background_task_recovered_count",
                          std::to_string(latest_task->recovered_count)));
        HOLA_TRY(set_fact("latest_background_task_created_at_ms",
                          std::to_string(latest_task->created_at_ms)));
        HOLA_TRY(set_fact("latest_background_task_started_at_ms",
                          std::to_string(latest_task->started_at_ms)));
        HOLA_TRY(set_fact("latest_background_task_finished_at_ms",
                          std::to_string(latest_task->finished_at_ms)));
        HOLA_TRY(set_fact("latest_background_task_has_report",
                          bool_text(latest_task->has_report)));
        HOLA_TRY(set_fact("latest_background_task_report_ok",
                          bool_text(latest_task->report_ok)));
        HOLA_TRY(set_fact("latest_background_task_error", latest_task->last_error));
    } else {
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_id"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_name"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_label"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_state"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_processed_targets"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_total_targets"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_evaluated_count"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_recovered_count"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_created_at_ms"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_started_at_ms"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_finished_at_ms"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_has_report"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_report_ok"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".latest_background_task_error"));
    }
    HOLA_TRY(set_fact("runtime_bindings_needing_recovery",
                      std::to_string(state.governance.runtime_health.bindings_needing_recovery)));
    HOLA_TRY(set_fact("runtime_total_bindings",
                      std::to_string(state.governance.runtime_health.total_bindings)));
    HOLA_TRY(set_fact("runtime_compiled_bindings",
                      std::to_string(state.governance.runtime_health.compiled_bindings)));
    HOLA_TRY(set_fact("runtime_disabled_bindings",
                      std::to_string(state.governance.runtime_health.disabled_bindings)));
    HOLA_TRY(set_fact("runtime_bindings_json",
                      build_runtime_binding_health_json(state.governance.runtime_health.bindings)));
    HOLA_TRY(set_fact("runtime_failed_bindings",
                      std::to_string(state.governance.runtime_health.failed_bindings)));
    HOLA_TRY(set_fact("runtime_recovered_bindings",
                      std::to_string(state.governance.runtime_health.recovered_bindings)));
    HOLA_TRY(set_fact("runtime_diagnostics_json",
                      build_runtime_diagnostics_json(state.governance.runtime_health.diagnostics)));
    HOLA_TRY(set_fact("runtime_last_summary_json",
                      build_runtime_evaluation_summary_json(
                          state.governance.runtime_health.last_summary)));
    HOLA_TRY(set_fact("runtime_status_ok",
                      bool_text(state.governance.runtime_health.status.ok())));
    HOLA_TRY(set_fact("runtime_status",
                      state.governance.runtime_health.status.to_string()));
    HOLA_TRY(set_fact("runtime_total_recovery_count",
                      std::to_string(state.governance.runtime_health.total_recovery_count)));
    HOLA_TRY(set_fact("runtime_has_errors",
                      bool_text(state.governance.runtime_health.has_errors)));
    HOLA_TRY(set_fact("runtime_recovery_required",
                      bool_text(state.governance.runtime_health.recovery_required)));
    HOLA_TRY(set_fact("has_blockers", bool_text(state.governance.has_blockers)));
    HOLA_TRY(set_fact("non_destructive_ready", bool_text(state.governance.non_destructive_ready)));
    HOLA_TRY(set_fact("batch_ready", bool_text(state.governance.batch_ready)));
    HOLA_TRY(set_fact("delivery_ready", bool_text(state.governance.delivery_ready)));
    HOLA_TRY(set_fact("modified", bool_text(view.modified)));
    HOLA_TRY(set_fact("restore_on_launch", bool_text(view.restore_on_launch)));
    HOLA_TRY(set_fact("module_state", animation_module_state_name(state.module_state)));
    HOLA_TRY(set_fact("summary", state.summary));
    HOLA_TRY(set_fact("primary_path", view.primary_path));
    HOLA_TRY(set_fact("recovery_path", view.recovery_path));

    if (!view.last_workflow_id.is_nil()) {
        HOLA_TRY(set_fact("last_workflow_id", view.last_workflow_id.to_string()));
        HOLA_TRY(set_fact("last_workflow_key", view.last_workflow_key));
        HOLA_TRY(set_fact("last_workflow_actor", view.last_workflow_actor));
        HOLA_TRY(set_fact("last_workflow_kind",
                          animation_workflow_kind_name(view.last_workflow_kind)));
        HOLA_TRY(set_fact("last_workflow_baseline_revision",
                          std::to_string(view.last_workflow_baseline_revision)));
        HOLA_TRY(set_fact("last_workflow_committed_revision",
                          std::to_string(view.last_workflow_committed_revision)));
        HOLA_TRY(set_fact("last_workflow_baseline_recovery_id",
                          to_string_or_empty(view.last_workflow_baseline_recovery_id)));
        HOLA_TRY(set_fact("last_version_id", to_string_or_empty(view.last_version_id)));
        HOLA_TRY(set_fact("last_workflow_started_at_ms",
                          std::to_string(view.last_workflow_started_at_ms)));
        HOLA_TRY(set_fact("last_workflow_subject_count",
                          std::to_string(view.last_workflow_subject_ids.size())));
        HOLA_TRY(set_fact("last_workflow_subject_ids_json",
                          build_stable_id_array_json(view.last_workflow_subject_ids)));
        HOLA_TRY(set_fact("last_workflow_subject_address_count",
                          std::to_string(view.last_workflow_subject_addresses.size())));
        HOLA_TRY(set_fact("last_workflow_subject_addresses_json",
                          build_parameter_address_array_json(
                              view.last_workflow_subject_addresses)));
    } else {
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_id"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_key"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_actor"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_kind"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_baseline_revision"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_committed_revision"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_baseline_recovery_id"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_version_id"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_started_at_ms"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_subject_count"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_subject_ids_json"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_subject_address_count"));
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".last_workflow_subject_addresses_json"));
    }

    return {};
}

Result<AnimationWorkflowSession> AnimationProductionSession::begin_workflow(
    const AnimationWorkflowRequest& request) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    AnimationWorkflowSession session;
    session.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(request.kind)
        : request.workflow_key;
    session.actor = request.actor.empty() ? "system" : request.actor;
    session.kind = request.kind;
    session.non_destructive = request.non_destructive;
    session.create_version_snapshot = request.create_version_snapshot;
    session.validate_before_commit = request.validate_before_commit;
    session.sync_workspace_entry_on_commit = request.sync_workspace_entry_on_commit;
    session.sync_session_facts_on_commit = request.sync_session_facts_on_commit;
    session.publish_component_state_on_commit = request.publish_component_state_on_commit;
    session.required_component = request.required_component;
    session.active = true;
    session.started_at_ms = now_ms();
    session.baseline_revision = document_result.value()->revision();
    session.version_label = request.version_label;
    session.summary = request.summary;
    session.fact_prefix = resolve_fact_prefix(request.fact_prefix);
    session.workspace = resolve_workspace_context(request.workspace);
    session.subject_ids = request.subject_ids;
    session.subject_addresses = request.subject_addresses;

    if (session.non_destructive && options_.auto_create_workflow_checkpoint) {
        auto recovery = document_result.value()->create_recovery_point(
            "workflow_begin:" + session.workflow_key,
            session.actor,
            session.summary.empty() ? session.workflow_key : session.summary,
            true);
        if (!recovery.ok()) {
            return recovery.error();
        }
        session.baseline_recovery_id = recovery.value();
    }

    return session;
}

AnimationWorkflowCommitReport AnimationProductionSession::commit_workflow(
    AnimationWorkflowSession& session) {
    AnimationWorkflowCommitReport report;
    report.workflow_id = session.workflow_id;
    report.workflow_key = session.workflow_key;
    report.actor = session.actor;
    report.kind = session.kind;
    report.baseline_revision = session.baseline_revision;
    report.baseline_recovery_id = session.baseline_recovery_id;
    report.started_at_ms = session.started_at_ms;
    report.finished_at_ms = now_ms();
    report.subject_ids = session.subject_ids;
    report.subject_addresses = session.subject_addresses;

    if (!session.active) {
        report.status = Status::failed_precondition(
            "workflow session is not active",
            std::string(kAnimationProductionDomain));
        return report;
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    AnimationDocument& document = *document_result.value();
    session.workspace = resolve_workspace_context(std::move(session.workspace));
    session.fact_prefix = resolve_fact_prefix(session.fact_prefix);
    report.snapshot = snapshot();
    if (session.validate_before_commit && report.snapshot.governance.has_blockers) {
        report.status = !report.snapshot.status.ok()
            ? report.snapshot.status
            : Status::failed_precondition(
                "animation workflow commit blocked by governance report",
                std::string(kAnimationProductionDomain));
        report.audit_entries = collect_audit_since(session.baseline_revision);
        return report;
    }

    if (session.create_version_snapshot) {
        const std::string label = session.version_label.empty()
            ? session.workflow_key
            : session.version_label;
        auto version_result = document.create_version_snapshot(
            label,
            session.actor,
            session.summary);
        if (!version_result.ok()) {
            report.status = version_result.error();
            report.audit_entries = collect_audit_since(session.baseline_revision);
            return report;
        }
        report.version_id = version_result.value();
    }

    report.committed_revision = document.revision();
    report.audit_entries = collect_audit_since(session.baseline_revision);
    report.snapshot = snapshot();
    report.status = report.snapshot.status;
    last_commit_ = report;

    if (session.sync_workspace_entry_on_commit && options_.auto_sync_workspace_entry) {
        const auto workspace_result = sync_workspace_entry(session.workspace);
        report.workspace_status = workspace_result.ok() ? Status{} : workspace_result.error();
        report.synced_workspace_entry = report.workspace_status.ok();
        report.status = first_error(report.status, report.workspace_status);
    }

    if (session.sync_session_facts_on_commit && options_.auto_sync_session_facts) {
        const auto facts_result = sync_session_facts(session.fact_prefix, session.workspace);
        report.facts_status = facts_result.ok() ? Status{} : facts_result.error();
        report.synced_session_facts = report.facts_status.ok();
        report.status = first_error(report.status, report.facts_status);
    }

    if (session.publish_component_state_on_commit && options_.auto_publish_component_state) {
        auto publish_snapshot = publish_state({}, session.required_component);
        report.snapshot = std::move(publish_snapshot);
        report.component_status = report.snapshot.publish_status;
        report.published_component_state = report.component_status.ok();
        report.status = first_error(report.status, report.component_status);
    }

    report.finished_at_ms = now_ms();
    session.active = false;
    last_commit_ = report;
    on_workflow_committed.emit(report);
    return report;
}

Status AnimationProductionSession::rollback_workflow(AnimationWorkflowSession& session,
                                                     std::string_view note) {
    if (!session.active) {
        return Status::failed_precondition(
            "workflow session is not active",
            std::string(kAnimationProductionDomain));
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    session.workspace = resolve_workspace_context(std::move(session.workspace));
    session.fact_prefix = resolve_fact_prefix(session.fact_prefix);
    Status status;
    if (!session.baseline_recovery_id.is_nil()) {
        const auto restore = document_result.value()->restore_recovery_point(session.baseline_recovery_id);
        if (!restore.ok()) {
            return restore.error();
        }
    }

    if (options_.auto_sync_workspace_entry && session.sync_workspace_entry_on_commit) {
        const auto workspace_result = sync_workspace_entry(session.workspace);
        status = first_error(
            std::move(status),
            workspace_result.ok() ? Status{} : workspace_result.error());
    }
    if (options_.auto_sync_session_facts && session.sync_session_facts_on_commit) {
        const auto facts_result = sync_session_facts(session.fact_prefix, session.workspace);
        status = first_error(
            std::move(status),
            facts_result.ok() ? Status{} : facts_result.error());
    }
    if (options_.auto_publish_component_state && session.publish_component_state_on_commit) {
        auto publish_snapshot = publish_state(note, session.required_component);
        status = first_error(std::move(status), publish_snapshot.publish_status);
    }

    session.active = false;
    on_workflow_rolled_back.emit(session);
    return status;
}

AnimationWorkflowCommitReport AnimationProductionSession::recover_channel(
    const expr::ParameterAddress& address,
    AnimationRecoveryWorkflowRequest request) {
    AnimationWorkflowCommitReport report;
    report.kind = AnimationWorkflowKind::DiagnosticsRecovery;
    report.actor = request.actor.empty() ? "system" : request.actor;
    report.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(AnimationWorkflowKind::DiagnosticsRecovery)
        : request.workflow_key;
    report.started_at_ms = now_ms();
    report.finished_at_ms = report.started_at_ms;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    auto workflow = begin_workflow(make_recovery_workflow_request(
        request,
        {address.owner_id},
        {address}));
    if (!workflow.ok()) {
        report.status = workflow.error();
        return report;
    }

    auto session = std::move(workflow).value();
    seed_workflow_commit_report(report, session);
    const std::string summary = session.summary.empty() ? session.workflow_key : session.summary;

    const auto recovery_status = document_result.value()->object_model().recover_channel(
        address,
        false,
        session.actor,
        summary);
    if (!recovery_status.ok()) {
        report.status = recovery_status.error();
        report.audit_entries = collect_audit_since(session.baseline_revision);
        if (session.active) {
            report.status = first_error(
                std::move(report.status),
                rollback_workflow(session, "diagnostics_recovery_failed"));
        }
        report.snapshot = snapshot();
        report.finished_at_ms = now_ms();
        return report;
    }

    auto commit_report = commit_workflow(session);
    if (session.active) {
        commit_report.status = first_error(
            std::move(commit_report.status),
            rollback_workflow(session, "diagnostics_recovery_commit_failed"));
        commit_report.snapshot = snapshot();
        commit_report.finished_at_ms = now_ms();
    }
    return commit_report;
}

AnimationWorkflowCommitReport AnimationProductionSession::recover_object(
    const StableId& object_id,
    AnimationRecoveryWorkflowRequest request) {
    AnimationWorkflowCommitReport report;
    report.kind = AnimationWorkflowKind::DiagnosticsRecovery;
    report.actor = request.actor.empty() ? "system" : request.actor;
    report.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(AnimationWorkflowKind::DiagnosticsRecovery)
        : request.workflow_key;
    report.started_at_ms = now_ms();
    report.finished_at_ms = report.started_at_ms;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    auto workflow = begin_workflow(make_recovery_workflow_request(
        request,
        {object_id},
        {}));
    if (!workflow.ok()) {
        report.status = workflow.error();
        return report;
    }

    auto session = std::move(workflow).value();
    seed_workflow_commit_report(report, session);
    const std::string summary = session.summary.empty() ? session.workflow_key : session.summary;

    const auto recovery_status = document_result.value()->object_model().recover_object(
        object_id,
        false,
        session.actor,
        summary);
    if (!recovery_status.ok()) {
        report.status = recovery_status.error();
        report.audit_entries = collect_audit_since(session.baseline_revision);
        if (session.active) {
            report.status = first_error(
                std::move(report.status),
                rollback_workflow(session, "diagnostics_recovery_failed"));
        }
        report.snapshot = snapshot();
        report.finished_at_ms = now_ms();
        return report;
    }

    auto commit_report = commit_workflow(session);
    if (session.active) {
        commit_report.status = first_error(
            std::move(commit_report.status),
            rollback_workflow(session, "diagnostics_recovery_commit_failed"));
        commit_report.snapshot = snapshot();
        commit_report.finished_at_ms = now_ms();
    }
    return commit_report;
}

AnimationWorkflowCommitReport AnimationProductionSession::recover_all(
    AnimationRecoveryWorkflowRequest request) {
    AnimationWorkflowCommitReport report;
    report.kind = AnimationWorkflowKind::DiagnosticsRecovery;
    report.actor = request.actor.empty() ? "system" : request.actor;
    report.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(AnimationWorkflowKind::DiagnosticsRecovery)
        : request.workflow_key;
    report.started_at_ms = now_ms();
    report.finished_at_ms = report.started_at_ms;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    AnimationDocument& document = *document_result.value();
    auto workflow = begin_workflow(make_recovery_workflow_request(
        request,
        document.object_model().object_ids(),
        document.object_model().all_addresses()));
    if (!workflow.ok()) {
        report.status = workflow.error();
        return report;
    }

    auto session = std::move(workflow).value();
    seed_workflow_commit_report(report, session);
    const std::string summary = session.summary.empty() ? session.workflow_key : session.summary;

    const auto recovery_status = document.object_model().recover_all();
    if (!recovery_status.ok()) {
        report.status = recovery_status.error();
        report.audit_entries = collect_audit_since(session.baseline_revision);
        if (session.active) {
            report.status = first_error(
                std::move(report.status),
                rollback_workflow(session, "diagnostics_recovery_failed"));
        }
        report.snapshot = snapshot();
        report.finished_at_ms = now_ms();
        return report;
    }

    document.object_model().record_system_event("recover_all",
                                                {},
                                                "runtime",
                                                {},
                                                std::to_string(document.object_model().last_recovery_count()),
                                                session.actor,
                                                summary);
    auto commit_report = commit_workflow(session);
    if (session.active) {
        commit_report.status = first_error(
            std::move(commit_report.status),
            rollback_workflow(session, "diagnostics_recovery_commit_failed"));
        commit_report.snapshot = snapshot();
        commit_report.finished_at_ms = now_ms();
    }
    return commit_report;
}

AnimationWorkflowCommitReport AnimationProductionSession::upsert_object_contract(
    AnimationObjectContract contract,
    AnimationWorkflowRequest request) {
    AnimationWorkflowCommitReport report;
    report.kind = AnimationWorkflowKind::ObjectMutation;
    report.actor = request.actor.empty() ? "system" : request.actor;
    report.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(AnimationWorkflowKind::ObjectMutation)
        : request.workflow_key;
    report.started_at_ms = now_ms();
    report.finished_at_ms = report.started_at_ms;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    if (contract.object_id.is_nil()) {
        contract.object_id = StableId::generate();
    }

    request.kind = AnimationWorkflowKind::ObjectMutation;
    request.subject_ids = {contract.object_id};
    request.subject_addresses.clear();

    auto workflow = begin_workflow(request);
    if (!workflow.ok()) {
        report.status = workflow.error();
        return report;
    }

    auto session = std::move(workflow).value();
    seed_workflow_commit_report(report, session);
    const auto status = document_result.value()->upsert_object_contract(std::move(contract));
    if (!status.ok()) {
        report.status = status.error();
        report.audit_entries = collect_audit_since(session.baseline_revision);
        if (session.active) {
            report.status = first_error(
                std::move(report.status),
                rollback_workflow(session, "object_mutation_failed"));
        }
        report.snapshot = snapshot();
        report.finished_at_ms = now_ms();
        return report;
    }

    auto commit_report = commit_workflow(session);
    if (session.active) {
        commit_report.status = first_error(
            std::move(commit_report.status),
            rollback_workflow(session, "object_mutation_commit_failed"));
        commit_report.snapshot = snapshot();
        commit_report.finished_at_ms = now_ms();
    }
    return commit_report;
}

AnimationWorkflowCommitReport AnimationProductionSession::attach_bridge(
    const StableId& object_id,
    BridgeDescriptor bridge,
    AnimationWorkflowRequest request) {
    AnimationWorkflowCommitReport report;
    report.kind = AnimationWorkflowKind::BridgeMutation;
    report.actor = request.actor.empty() ? "system" : request.actor;
    report.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(AnimationWorkflowKind::BridgeMutation)
        : request.workflow_key;
    report.started_at_ms = now_ms();
    report.finished_at_ms = report.started_at_ms;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    request.kind = AnimationWorkflowKind::BridgeMutation;
    request.subject_ids = {object_id};
    request.subject_addresses.clear();

    auto workflow = begin_workflow(request);
    if (!workflow.ok()) {
        report.status = workflow.error();
        return report;
    }

    auto session = std::move(workflow).value();
    seed_workflow_commit_report(report, session);
    const auto status = document_result.value()->attach_bridge(object_id, std::move(bridge));
    if (!status.ok()) {
        report.status = status.error();
        report.audit_entries = collect_audit_since(session.baseline_revision);
        if (session.active) {
            report.status = first_error(
                std::move(report.status),
                rollback_workflow(session, "bridge_mutation_failed"));
        }
        report.snapshot = snapshot();
        report.finished_at_ms = now_ms();
        return report;
    }

    auto commit_report = commit_workflow(session);
    if (session.active) {
        commit_report.status = first_error(
            std::move(commit_report.status),
            rollback_workflow(session, "bridge_mutation_commit_failed"));
        commit_report.snapshot = snapshot();
        commit_report.finished_at_ms = now_ms();
    }
    return commit_report;
}

AnimationWorkflowCommitReport AnimationProductionSession::attach_bridge_ref(
    const StableId& object_id,
    node::ObjectRef target,
    BridgeDescriptor::Kind kind,
    std::string display_name,
    AnimationWorkflowRequest request) {
    return attach_bridge(
        object_id,
        bridge_from_object_ref(std::move(target), kind, std::move(display_name)),
        std::move(request));
}

AnimationWorkflowCommitReport AnimationProductionSession::attach_timeline_bridge(
    const StableId& object_id,
    const ::hola::TimelineNode& timeline,
    AnimationWorkflowRequest request) {
    return attach_bridge(object_id, bridge_from_timeline(timeline), std::move(request));
}

AnimationWorkflowCommitReport AnimationProductionSession::attach_track_bridge(
    const StableId& object_id,
    const ::hola::TrackNode& track,
    AnimationWorkflowRequest request) {
    return attach_bridge(object_id, bridge_from_track(track), std::move(request));
}

AnimationWorkflowCommitReport AnimationProductionSession::attach_clip_bridge(
    const StableId& object_id,
    const ::hola::ClipNode& clip,
    AnimationWorkflowRequest request) {
    return attach_bridge(object_id, bridge_from_clip(clip), std::move(request));
}

AnimationWorkflowCommitReport AnimationProductionSession::attach_effect_node_bridge(
    const StableId& object_id,
    const ::hola::EffectNode& effect,
    AnimationWorkflowRequest request) {
    return attach_bridge(object_id, bridge_from_effect_node(effect, object_id), std::move(request));
}

AnimationWorkflowCommitReport AnimationProductionSession::attach_effect_processor_bridge(
    const StableId& object_id,
    const ::hola::EffectProcessor& processor,
    AnimationWorkflowRequest request) {
    return attach_bridge(
        object_id,
        bridge_from_effect_processor(processor, object_id),
        std::move(request));
}

AnimationWorkflowCommitReport AnimationProductionSession::set_time_model(
    const expr::ParameterAddress& address,
    ChannelTimeModel model,
    AnimationWorkflowRequest request) {
    AnimationWorkflowCommitReport report;
    report.kind = AnimationWorkflowKind::BridgeMutation;
    report.actor = request.actor.empty() ? "system" : request.actor;
    report.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(AnimationWorkflowKind::BridgeMutation)
        : request.workflow_key;
    report.started_at_ms = now_ms();
    report.finished_at_ms = report.started_at_ms;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    request.kind = AnimationWorkflowKind::BridgeMutation;
    request.subject_ids = {address.owner_id};
    request.subject_addresses = {address};

    auto workflow = begin_workflow(request);
    if (!workflow.ok()) {
        report.status = workflow.error();
        return report;
    }

    auto session = std::move(workflow).value();
    seed_workflow_commit_report(report, session);
    const auto status = document_result.value()->set_time_model(address, std::move(model));
    if (!status.ok()) {
        report.status = status.error();
        report.audit_entries = collect_audit_since(session.baseline_revision);
        if (session.active) {
            report.status = first_error(
                std::move(report.status),
                rollback_workflow(session, "bridge_mutation_failed"));
        }
        report.snapshot = snapshot();
        report.finished_at_ms = now_ms();
        return report;
    }

    auto commit_report = commit_workflow(session);
    if (session.active) {
        commit_report.status = first_error(
            std::move(commit_report.status),
            rollback_workflow(session, "bridge_mutation_commit_failed"));
        commit_report.snapshot = snapshot();
        commit_report.finished_at_ms = now_ms();
    }
    return commit_report;
}

AnimationWorkflowCommitReport AnimationProductionSession::set_nested_time_map(
    const expr::ParameterAddress& address,
    const node::NestedTimeMap& map,
    AnimationWorkflowRequest request) {
    AnimationWorkflowCommitReport report;
    report.kind = AnimationWorkflowKind::BridgeMutation;
    report.actor = request.actor.empty() ? "system" : request.actor;
    report.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(AnimationWorkflowKind::BridgeMutation)
        : request.workflow_key;
    report.started_at_ms = now_ms();
    report.finished_at_ms = report.started_at_ms;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        report.status = document_result.error();
        return report;
    }

    request.kind = AnimationWorkflowKind::BridgeMutation;
    request.subject_ids = {address.owner_id};
    request.subject_addresses = {address};

    auto workflow = begin_workflow(request);
    if (!workflow.ok()) {
        report.status = workflow.error();
        return report;
    }

    auto session = std::move(workflow).value();
    seed_workflow_commit_report(report, session);
    const auto status = document_result.value()->set_nested_time_map(address, map);
    if (!status.ok()) {
        report.status = status.error();
        report.audit_entries = collect_audit_since(session.baseline_revision);
        if (session.active) {
            report.status = first_error(
                std::move(report.status),
                rollback_workflow(session, "bridge_mutation_failed"));
        }
        report.snapshot = snapshot();
        report.finished_at_ms = now_ms();
        return report;
    }

    auto commit_report = commit_workflow(session);
    if (session.active) {
        commit_report.status = first_error(
            std::move(commit_report.status),
            rollback_workflow(session, "bridge_mutation_commit_failed"));
        commit_report.snapshot = snapshot();
        commit_report.finished_at_ms = now_ms();
    }
    return commit_report;
}

Result<BatchReport> AnimationProductionSession::execute_batch(const BatchRequest& request,
                                                              ThreadPool* pool) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    auto workflow = begin_workflow(make_batch_workflow_request(
        request.actor,
        resolve_batch_workflow_summary(request.label, "execute_batch")));
    if (!workflow.ok()) {
        return workflow.error();
    }

    auto session = std::move(workflow).value();
    auto report = document_result.value()->execute_batch(request, pool);
    if (!report.ok()) {
        return report.error();
    }

    assign_batch_workflow_subjects(session, {}, report.value().targets);
    const auto commit_report = commit_workflow(session);
    const auto workflow_status = batch_workflow_side_effect_status(commit_report);
    if (!workflow_status.ok()) {
        return workflow_status;
    }
    return report.value();
}

Result<StableId> AnimationProductionSession::enqueue_batch(std::string name, BatchRequest request) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    const std::string workflow_summary = resolve_batch_workflow_summary(
        request.label,
        name.empty() ? std::string_view("enqueue_batch") : std::string_view(name));
    auto workflow = begin_workflow(
        make_batch_workflow_request(request.actor, workflow_summary));
    if (!workflow.ok()) {
        return workflow.error();
    }

    auto session = std::move(workflow).value();
    const StableId task_id =
        document_result.value()->enqueue_batch(std::move(name), std::move(request));
    if (const auto* task = document_result.value()->background_queue().find_task(task_id);
        task != nullptr) {
        assign_batch_workflow_subjects(session, {task->task_id}, task->request.targets);
    } else {
        assign_batch_workflow_subjects(session, {task_id}, {});
    }

    const auto commit_report = commit_workflow(session);
    const auto workflow_status = batch_workflow_side_effect_status(commit_report);
    if (!workflow_status.ok()) {
        return workflow_status;
    }
    return task_id;
}

Result<void> AnimationProductionSession::process_next_batch(ThreadPool* pool,
                                                            CancelTokenPtr cancel) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    AnimationDocument& document = *document_result.value();
    const auto pending = document.background_queue().pending_tasks();
    if (pending.empty()) {
        return document.process_next_batch(pool, std::move(cancel));
    }

    const auto& pending_task = pending.front();
    auto workflow = begin_workflow(make_batch_workflow_request(
        pending_task.request.actor,
        resolve_batch_workflow_summary(
            pending_task.request.label,
            pending_task.name.empty()
                ? std::string_view("process_next_batch")
                : std::string_view(pending_task.name))));
    if (!workflow.ok()) {
        return workflow.error();
    }

    auto session = std::move(workflow).value();
    const auto process_status = document.process_next_batch(pool, std::move(cancel));

    if (const auto* task = document.background_queue().find_task(pending_task.task_id);
        task != nullptr) {
        const auto& subject_addresses =
            task->report.has_value() ? task->report->targets : task->request.targets;
        assign_batch_workflow_subjects(session, {task->task_id}, subject_addresses);
    } else {
        assign_batch_workflow_subjects(session, {pending_task.task_id}, pending_task.request.targets);
    }

    const auto commit_report = commit_workflow(session);
    Status status = process_status.ok() ? Status{} : process_status.error();
    status = first_error(std::move(status), batch_workflow_side_effect_status(commit_report));
    if (!status.ok()) {
        return status;
    }
    return {};
}

Result<void> AnimationProductionSession::process_all_batches(ThreadPool* pool,
                                                             CancelTokenPtr cancel) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    AnimationDocument& document = *document_result.value();
    const auto pending = document.background_queue().pending_tasks();
    if (pending.empty()) {
        return document.process_all_batches(pool, std::move(cancel));
    }

    const auto& first_task = pending.front();
    auto workflow = begin_workflow(make_batch_workflow_request(
        first_task.request.actor,
        resolve_batch_workflow_summary(first_task.request.label, "process_all_batches")));
    if (!workflow.ok()) {
        return workflow.error();
    }

    auto session = std::move(workflow).value();
    const auto process_status = document.process_all_batches(pool, std::move(cancel));

    std::vector<StableId> subject_ids;
    std::vector<expr::ParameterAddress> subject_addresses;
    for (const auto& queued_task : pending) {
        const auto* task = document.background_queue().find_task(queued_task.task_id);
        if (task == nullptr || task->state == BackgroundTaskState::Pending) {
            continue;
        }

        subject_ids.push_back(task->task_id);
        const auto& task_addresses =
            task->report.has_value() ? task->report->targets : task->request.targets;
        subject_addresses.insert(subject_addresses.end(),
                                 task_addresses.begin(),
                                 task_addresses.end());
    }
    assign_batch_workflow_subjects(session,
                                   std::move(subject_ids),
                                   std::move(subject_addresses));

    const auto commit_report = commit_workflow(session);
    Status status = process_status.ok() ? Status{} : process_status.error();
    status = first_error(std::move(status), batch_workflow_side_effect_status(commit_report));
    if (!status.ok()) {
        return status;
    }
    return {};
}

Result<AnimationDocument*> AnimationProductionSession::require_document() const {
    if (document_ == nullptr) {
        return Status::failed_precondition(
            "animation document is unavailable",
            std::string(kAnimationProductionDomain));
    }
    return document_;
}

std::string AnimationProductionSession::default_binding_key(const AnimationDocument& document) const {
    const std::string prefix = options_.binding_key_prefix.empty()
        ? "animation.document"
        : options_.binding_key_prefix;
    return prefix + "." + document.document_id().to_string();
}

std::string AnimationProductionSession::default_surface_path(const AnimationDocument& document) const {
    return "animation://document/" + document.document_id().to_string();
}

std::string AnimationProductionSession::default_recovery_path(const AnimationDocument& document) const {
    const auto& recovery_points = document.recovery_points();
    if (recovery_points.empty()) {
        return {};
    }
    return "animation://document/" + document.document_id().to_string() +
           "/recovery/" + recovery_points.back().recovery_id.to_string();
}

std::string AnimationProductionSession::default_display_name(const AnimationDocument& document) {
    return document.name().empty() ? "Animation Document" : document.name();
}

bool AnimationProductionSession::is_modified(const AnimationDocument& document) const {
    return document.revision() != last_synced_workspace_revision_ ||
           document.background_queue().pending_count() != 0 ||
           !document.background_queue().failed_tasks().empty();
}

std::string AnimationProductionSession::build_workspace_metadata_json(
    const AnimationDocument& document,
    const AnimationGovernanceSnapshot& snapshot,
    const AnimationWorkspaceEntryView& view) const {
    JsonWriter metadata;
    metadata.begin_object();
    metadata.write("document_id", document.document_id().to_string());
    metadata.write("binding_key", view.binding_key);
    metadata.write("surface", view.surface);
    metadata.write("kind", view.kind);
    metadata.write("display_name", view.display_name);
    metadata.write("name", document.name());
    metadata.write("schema_version", document.schema_version().to_string());
    metadata.write("primary_path", view.primary_path);
    metadata.write("recovery_path", view.recovery_path);
    metadata.write("restore_on_launch", view.restore_on_launch);
    metadata.write("revision", static_cast<i64>(document.revision()));
    metadata.write("audit_count", static_cast<i64>(snapshot.audit_entry_count));
    metadata.write("object_count", static_cast<i64>(snapshot.governance.object_count));
    metadata.write("channel_count", static_cast<i64>(snapshot.governance.channel_count));
    metadata.write("version_count", static_cast<i64>(snapshot.governance.version_count));
    metadata.write("recovery_point_count", static_cast<i64>(snapshot.governance.recovery_point_count));
    metadata.write("last_recovered", static_cast<i64>(snapshot.last_recovered));
    metadata.write("lifecycle_bound_objects", static_cast<i64>(snapshot.governance.lifecycle_bound_objects));
    metadata.write("bridge_total", static_cast<i64>(snapshot.governance.bridge_manifest.total_entries));
    metadata.write("bridge_resolved", static_cast<i64>(snapshot.governance.bridge_manifest.resolved_entries));
    metadata.write("bridge_unresolved", static_cast<i64>(snapshot.governance.bridge_manifest.unresolved_entries));
    metadata.write("motion_graphics_instance_count",
                   static_cast<i64>(snapshot.governance.motion_graphics_manifest.total_instances));
    metadata.write("motion_graphics_object_count",
                   static_cast<i64>(snapshot.governance.motion_graphics_manifest.total_objects));
    metadata.write("motion_graphics_parameter_count",
                   static_cast<i64>(snapshot.governance.motion_graphics_manifest.total_parameters));
    metadata.write("motion_graphics_parameter_channel_count",
                   static_cast<i64>(
                       snapshot.governance.motion_graphics_manifest.total_parameter_channels));
    metadata.write(
        "motion_graphics_parameter_schema_channel_count",
        static_cast<i64>(
            snapshot.governance.motion_graphics_manifest.total_parameter_schema_channels));
    metadata.write(
        "motion_graphics_parameter_component_channel_count",
        static_cast<i64>(
            snapshot.governance.motion_graphics_manifest.total_parameter_component_channels));
    metadata.key("motion_graphics_instances");
    write_motion_graphics_governance_entry_array_json(metadata, view.motion_graphics_instances);
    metadata.write("time_property_total_channels",
                   static_cast<i64>(snapshot.governance.time_property_manifest.total_channels));
    metadata.write("time_property_timed_channels",
                   static_cast<i64>(snapshot.governance.time_property_manifest.timed_channels));
    metadata.write("time_property_bridgeable_channels",
                   static_cast<i64>(snapshot.governance.time_property_manifest.bridgeable_channels));
    metadata.write("time_property_blocked_channels",
                   static_cast<i64>(snapshot.governance.time_property_manifest.blocked_channels));
    metadata.write("time_property_fully_bridgeable",
                   snapshot.governance.time_property_manifest.fully_bridgeable);
    metadata.key("time_properties");
    write_time_property_entry_array_json(metadata, view.time_properties);
    metadata.write(
        "time_bridge_total_entries",
        static_cast<i64>(snapshot.governance.time_bridge_application_manifest.total_entries));
    metadata.write(
        "time_bridge_ready_entries",
        static_cast<i64>(snapshot.governance.time_bridge_application_manifest.ready_entries));
    metadata.write(
        "time_bridge_blocked_entries",
        static_cast<i64>(snapshot.governance.time_bridge_application_manifest.blocked_entries));
    metadata.write(
        "time_bridge_fully_resolved",
        snapshot.governance.time_bridge_application_manifest.fully_resolved);
    metadata.key("time_bridge_entries");
    write_time_bridge_application_entry_array_json(metadata, view.time_bridge_entries);
    metadata.write("pending_background_tasks", static_cast<i64>(snapshot.pending_background_tasks));
    metadata.write("completed_background_tasks", static_cast<i64>(snapshot.completed_background_tasks));
    metadata.write("failed_background_tasks", static_cast<i64>(snapshot.failed_background_tasks));
    metadata.write("cancelled_background_tasks", static_cast<i64>(snapshot.cancelled_background_tasks));
    metadata.write("background_task_count", static_cast<i64>(snapshot.background_tasks.size()));
    if (const auto* latest_task =
            resolve_latest_background_task_summary(snapshot.background_tasks,
                                                   last_background_task_summary_);
        latest_task != nullptr) {
        metadata.write("latest_background_task_id", latest_task->task_id.to_string());
        metadata.write("latest_background_task_name", latest_task->name);
        metadata.write("latest_background_task_label", latest_task->label);
        metadata.write("latest_background_task_state",
                       animation_background_task_state_name(latest_task->state));
        metadata.write("latest_background_task_processed_targets",
                       static_cast<i64>(latest_task->processed_targets));
        metadata.write("latest_background_task_total_targets",
                       static_cast<i64>(latest_task->total_targets));
        metadata.write("latest_background_task_evaluated_count",
                       static_cast<i64>(latest_task->evaluated_count));
        metadata.write("latest_background_task_recovered_count",
                       static_cast<i64>(latest_task->recovered_count));
        metadata.write("latest_background_task_created_at_ms", latest_task->created_at_ms);
        metadata.write("latest_background_task_started_at_ms", latest_task->started_at_ms);
        metadata.write("latest_background_task_finished_at_ms", latest_task->finished_at_ms);
        metadata.write("latest_background_task_has_report", latest_task->has_report);
        metadata.write("latest_background_task_report_ok", latest_task->report_ok);
        metadata.write("latest_background_task_error", latest_task->last_error);
    }
    metadata.key("background_tasks");
    write_background_task_summary_array_json(metadata, snapshot.background_tasks);
    metadata.write("runtime_total_bindings",
                   static_cast<i64>(snapshot.governance.runtime_health.total_bindings));
    metadata.write("runtime_compiled_bindings",
                   static_cast<i64>(snapshot.governance.runtime_health.compiled_bindings));
    metadata.write("runtime_disabled_bindings",
                   static_cast<i64>(snapshot.governance.runtime_health.disabled_bindings));
    metadata.key("runtime_bindings");
    write_runtime_binding_health_array_json(metadata, snapshot.governance.runtime_health.bindings);
    metadata.write("runtime_bindings_needing_recovery",
                   static_cast<i64>(snapshot.governance.runtime_health.bindings_needing_recovery));
    metadata.write("runtime_failed_bindings",
                   static_cast<i64>(snapshot.governance.runtime_health.failed_bindings));
    metadata.write("runtime_recovered_bindings",
                   static_cast<i64>(snapshot.governance.runtime_health.recovered_bindings));
    metadata.key("runtime_diagnostics");
    write_runtime_diagnostic_array_json(metadata, snapshot.governance.runtime_health.diagnostics);
    metadata.key("runtime_last_summary");
    write_runtime_evaluation_summary_json(metadata, snapshot.governance.runtime_health.last_summary);
    metadata.write("runtime_status_ok", snapshot.governance.runtime_health.status.ok());
    metadata.write("runtime_status", snapshot.governance.runtime_health.status.to_string());
    metadata.write("runtime_total_recovery_count",
                   static_cast<i64>(snapshot.governance.runtime_health.total_recovery_count));
    metadata.write("runtime_has_errors", snapshot.governance.runtime_health.has_errors);
    metadata.write("runtime_recovery_required",
                   snapshot.governance.runtime_health.recovery_required);
    metadata.write("module_state", animation_module_state_name(snapshot.module_state));
    metadata.write("summary", view.summary);
    metadata.write("modified", view.modified);
    metadata.write("has_blockers", snapshot.governance.has_blockers);
    metadata.write("non_destructive_ready", snapshot.governance.non_destructive_ready);
    metadata.write("batch_ready", snapshot.governance.batch_ready);
    metadata.write("delivery_ready", snapshot.governance.delivery_ready);
    if (!view.last_workflow_id.is_nil()) {
        metadata.write("last_workflow_id", view.last_workflow_id.to_string());
        metadata.write("last_workflow_key", view.last_workflow_key);
        metadata.write("last_workflow_actor", view.last_workflow_actor);
        metadata.write("last_workflow_kind",
                       animation_workflow_kind_name(view.last_workflow_kind));
        metadata.write("last_workflow_baseline_revision",
                       static_cast<i64>(view.last_workflow_baseline_revision));
        metadata.write("last_workflow_committed_revision",
                       static_cast<i64>(view.last_workflow_committed_revision));
        metadata.write("last_workflow_baseline_recovery_id",
                       to_string_or_empty(view.last_workflow_baseline_recovery_id));
        metadata.write("last_version_id", to_string_or_empty(view.last_version_id));
        metadata.write("last_workflow_started_at_ms", view.last_workflow_started_at_ms);
        metadata.write("last_workflow_subject_count",
                       static_cast<i64>(view.last_workflow_subject_ids.size()));
        metadata.key("last_workflow_subject_ids");
        write_stable_id_array_json(metadata, view.last_workflow_subject_ids);
        metadata.write("last_workflow_subject_address_count",
                       static_cast<i64>(view.last_workflow_subject_addresses.size()));
        metadata.key("last_workflow_subject_addresses");
        write_parameter_address_array_json(metadata, view.last_workflow_subject_addresses);
    }
    metadata.end_object();
    return metadata.to_string();
}

std::vector<AuditEntry> AnimationProductionSession::collect_audit_since(u64 revision) const {
    std::vector<AuditEntry> entries;
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return entries;
    }

    const auto& audit_log = document_result.value()->audit_log();
    std::copy_if(
        audit_log.begin(),
        audit_log.end(),
        std::back_inserter(entries),
        [revision](const AuditEntry& entry) {
            return entry.revision > revision;
        });
    return entries;
}

core::ModuleAssemblyState AnimationProductionSession::resolve_module_state(
    const AnimationGovernanceSnapshot& snapshot) {
    if (snapshot.document_id.is_nil()) {
        return core::ModuleAssemblyState::Disabled;
    }
    if (snapshot.governance.object_count == 0 && snapshot.governance.channel_count == 0) {
        return core::ModuleAssemblyState::Planned;
    }
    if (snapshot.failed_background_tasks != 0 ||
        snapshot.governance.validation.has_errors() ||
        snapshot.governance.runtime_health.has_errors) {
        return core::ModuleAssemblyState::Failed;
    }
    if (snapshot.pending_background_tasks != 0) {
        return core::ModuleAssemblyState::Starting;
    }
    if (snapshot.governance.runtime_health.recovery_required ||
        snapshot.governance.bridge_manifest.unresolved_entries != 0 ||
        snapshot.governance.time_property_manifest.has_blockers() ||
        !snapshot.governance.non_destructive_ready) {
        return core::ModuleAssemblyState::Degraded;
    }
    return core::ModuleAssemblyState::Ready;
}

std::string AnimationProductionSession::make_summary(const AnimationGovernanceSnapshot& snapshot) {
    return "objects=" + std::to_string(snapshot.governance.object_count) +
           " channels=" + std::to_string(snapshot.governance.channel_count) +
           " versions=" + std::to_string(snapshot.governance.version_count) +
           " recovery=" + std::to_string(snapshot.governance.recovery_point_count) +
           " last_recovered=" + std::to_string(snapshot.last_recovered) +
           " bridges=" + std::to_string(snapshot.governance.bridge_manifest.resolved_entries) +
           "/" + std::to_string(snapshot.governance.bridge_manifest.total_entries) +
           " motion=" +
           std::to_string(snapshot.governance.motion_graphics_manifest.total_instances) +
           "/" + std::to_string(snapshot.governance.motion_graphics_manifest.total_objects) +
           "/" + std::to_string(snapshot.governance.motion_graphics_manifest.total_parameters) +
           " time=" +
           std::to_string(snapshot.governance.time_property_manifest.bridgeable_channels) +
           "/" + std::to_string(snapshot.governance.time_property_manifest.timed_channels) +
           " time_bridge=" +
           std::to_string(snapshot.governance.time_bridge_application_manifest.ready_entries) +
           "/" + std::to_string(snapshot.governance.time_bridge_application_manifest.total_entries) +
           " tasks=" + std::to_string(snapshot.pending_background_tasks) +
           "/" + std::to_string(snapshot.completed_background_tasks) +
           "/" + std::to_string(snapshot.failed_background_tasks) +
           "/" + std::to_string(snapshot.cancelled_background_tasks) +
           " runtime_failures=" +
           std::to_string(snapshot.governance.runtime_health.failed_bindings) +
           " runtime_recovery=" +
           std::to_string(snapshot.governance.runtime_health.bindings_needing_recovery) +
           "/" + std::to_string(snapshot.governance.runtime_health.total_recovery_count) +
           " runtime_status_ok=" +
           bool_text(snapshot.governance.runtime_health.status.ok()) +
           " state=" + animation_module_state_name(snapshot.module_state);
}

std::string AnimationProductionSession::bool_text(bool value) {
    return value ? "true" : "false";
}

std::string AnimationProductionSession::default_workflow_key(AnimationWorkflowKind kind) {
    return std::string(animation_workflow_kind_name(kind));
}

i64 AnimationProductionSession::now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

} // namespace hola::animation
