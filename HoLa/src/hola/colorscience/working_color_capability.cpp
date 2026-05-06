#include "hola/colorscience/working_color_capability.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"
#include "hola/core/type_meta.h"

#include <array>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <mutex>
#include <utility>

namespace hola::color {

namespace {

constexpr char kWorkingColorCapabilityDomain[] = "working_color_capability";

i64 capability_now_us() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::microseconds>(now).count();
}

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Best-effort type metadata registration.
    }
}

std::string normalize_actor(std::string actor) {
    return actor.empty() ? "system" : actor;
}

bool is_blank_text(std::string_view text) {
    for (const unsigned char ch : text) {
        if (!std::isspace(ch)) {
            return false;
        }
    }
    return true;
}

bool looks_like_working_color_restore_metadata(std::string_view metadata_json) {
    return metadata_json.find("\"workspace_descriptor_json\"") != std::string_view::npos ||
           metadata_json.find("\"workspace_summary\"") != std::string_view::npos ||
           metadata_json.find("\"session_state_json\"") != std::string_view::npos ||
           metadata_json.find("\"document_json\"") != std::string_view::npos;
}

i32 count_unresolved_capability_bindings(const WorkingColorBridgeManifest& manifest) {
    i32 count = 0;
    for (const auto& binding : manifest.bindings) {
        if (!binding.resolved) {
            ++count;
        }
    }
    return count;
}

std::string capability_governance_status_message(const WorkingColorGovernanceReport& report) {
    if (report.publish_ready) {
        return "publish_ready";
    }
    if (!report.compile_status.ok()) {
        return report.compile_status.message();
    }
    if (!report.bridge_contracts_valid) {
        return "bridge_contract_invalid";
    }
    if (!report.bridge_manifest_resolved) {
        return "bridge_manifest_unresolved";
    }
    if (!report.lifecycle_bound) {
        return "lifecycle_route_unbound";
    }
    if (report.layout.requires_reflow) {
        return "layout_requires_reflow";
    }
    if (report.validation.has_errors()) {
        return "validation_failed";
    }
    return "governance_blocked";
}

i32 count_capability_tasks(
    const std::vector<WorkingColorBackgroundTask>& tasks,
    WorkingColorBackgroundTaskState state) {
    return static_cast<i32>(std::count_if(
        tasks.begin(),
        tasks.end(),
        [state](const WorkingColorBackgroundTask& task) {
            return task.state == state;
        }));
}

i32 count_capability_diagnostic_errors(
    const std::vector<WorkingColorDiagnosticRecord>& records) {
    i32 count = 0;
    for (const auto& record : records) {
        if (record.subject_kind == WorkingColorDiagnosticSubjectKind::Task) {
            continue;
        }
        count += record.validation_error_count;
    }
    return count;
}

i32 count_capability_validation_errors(const WorkingColorValidationReport& validation) {
    i32 count = 0;
    for (const auto& issue : validation.issues) {
        if (issue.severity == WorkingColorIssueSeverity::Error) {
            ++count;
        }
    }
    return count;
}

i32 count_dirty_capability_sessions(
    const std::vector<WorkingColorSessionRecord>& records) {
    return static_cast<i32>(std::count_if(
        records.begin(),
        records.end(),
        [](const WorkingColorSessionRecord& record) {
            return record.dirty;
        }));
}

i32 count_recoverable_capability_sessions(
    const std::vector<WorkingColorSessionRecord>& records) {
    return static_cast<i32>(std::count_if(
        records.begin(),
        records.end(),
        [](const WorkingColorSessionRecord& record) {
            return record.recoverable;
        }));
}

i32 count_capability_task_records(
    const std::vector<WorkingColorTaskRecord>& records,
    WorkingColorBackgroundTaskState state) {
    return static_cast<i32>(std::count_if(
        records.begin(),
        records.end(),
        [state](const WorkingColorTaskRecord& record) {
            return record.state == state;
        }));
}

WorkingColorBackgroundTask background_task_from_record(const WorkingColorTaskRecord& record) {
    WorkingColorBackgroundTask task;
    task.id = record.task_id;
    task.name = record.name;
    task.state = record.state;
    task.version_id = record.version_id;
    task.created_at_us = record.created_at_us;
    task.started_at_us = record.started_at_us;
    task.finished_at_us = record.finished_at_us;
    task.progress = record.progress;
    task.last_error = record.last_error;
    return task;
}

std::vector<WorkingColorBackgroundTask> background_tasks_from_records(
    const std::vector<WorkingColorTaskRecord>& records) {
    std::vector<WorkingColorBackgroundTask> tasks;
    tasks.reserve(records.size());
    for (const auto& record : records) {
        tasks.push_back(background_task_from_record(record));
    }
    return tasks;
}

void apply_capability_bridge_summary(
    const WorkingColorBridgeManifest& manifest,
    WorkingColorCapabilitySnapshot& snapshot) {
    snapshot.unresolved_bridge_count = count_unresolved_capability_bindings(manifest);
    snapshot.active_bridge_contracts_valid = manifest.contracts_valid;
    snapshot.active_bridge_manifest_resolved =
        manifest.fully_resolved && manifest.contracts_valid;
}

void apply_capability_session_summary(
    const std::vector<WorkingColorSessionRecord>& records,
    WorkingColorCapabilitySnapshot& snapshot) {
    snapshot.dirty_session_count = count_dirty_capability_sessions(records);
    snapshot.recoverable_session_count = count_recoverable_capability_sessions(records);
}

void apply_capability_task_summary(
    const std::vector<WorkingColorTaskRecord>& records,
    WorkingColorCapabilitySnapshot& snapshot) {
    snapshot.pending_task_count = static_cast<i32>(std::count_if(
        records.begin(),
        records.end(),
        [](const WorkingColorTaskRecord& record) {
            return record.state == WorkingColorBackgroundTaskState::Pending ||
                   record.state == WorkingColorBackgroundTaskState::Running;
        }));
    snapshot.failed_task_count = count_capability_task_records(
        records,
        WorkingColorBackgroundTaskState::Failed);
    snapshot.completed_task_count = count_capability_task_records(
        records,
        WorkingColorBackgroundTaskState::Completed);
    snapshot.cancelled_task_count = count_capability_task_records(
        records,
        WorkingColorBackgroundTaskState::Cancelled);
}

template <typename Fn>
auto invoke_runtime_coordinator(
    const WorkingColorProductionRuntime& runtime,
    Fn&& fn)
    -> decltype(std::declval<Fn&>()(std::declval<const WorkingColorProductionCoordinator&>())) {
    using ReturnType =
        decltype(std::declval<Fn&>()(std::declval<const WorkingColorProductionCoordinator&>()));

    if (const auto* coordinator = runtime.coordinator(); coordinator != nullptr) {
        return fn(*coordinator);
    }

    auto document = runtime.document();
    if (!document) {
        return ReturnType(Status::failed_precondition(
            "Working color production runtime is detached from a document",
            kWorkingColorCapabilityDomain));
    }

    // Keep read-only capability surfaces aligned with production snapshot fallback behavior.
    WorkingColorProductionCoordinator transient(
        std::move(document),
        nullptr,
        runtime.automation_queue());
    return fn(transient);
}

void apply_production_snapshot_to_capability(
    const WorkingColorProductionSnapshot& production,
    WorkingColorCapabilitySnapshot& snapshot) {
    snapshot.production = production;
    snapshot.document_ref = production.document_ref;
    snapshot.active_version_ref = production.active_version_ref;
    snapshot.workspace = production.workspace;
    snapshot.audit_summary = production.audit_summary;
    snapshot.active_layout = production.active_layout.diagnostics;
    snapshot.active_layout_snapshot = production.active_layout;
    snapshot.active_reference_semantics = production.active_reference_semantics;
    snapshot.active_bridge_manifest = production.active_bridge_manifest;
    snapshot.publish_ready = production.active_publish_ready;
    snapshot.active_governance_status = production.active_governance_status;
    snapshot.dirty_session_count = production.dirty_session_count;
    snapshot.recoverable_session_count = production.recoverable_session_count;
    snapshot.pending_task_count = production.pending_task_count;
    snapshot.failed_task_count = production.failed_task_count;
    snapshot.completed_task_count = production.completed_task_count;
    snapshot.cancelled_task_count = production.cancelled_task_count;
    snapshot.unresolved_bridge_count = production.unresolved_bridge_count;
    snapshot.diagnostic_error_count = production.diagnostic_error_count;
    snapshot.audit_count = production.audit_count;
    snapshot.recovery_point_count = production.recovery_point_count;
    snapshot.captured_at_us = production.captured_at_us;
    snapshot.automation_queue_attached = production.queue_attached;
    snapshot.lifecycle_attached = production.lifecycle_attached;
    snapshot.active_bridge_manifest_resolved =
        production.active_bridge_manifest_resolved;
    snapshot.active_bridge_contracts_valid =
        production.active_bridge_contracts_valid;
    snapshot.session_records = production.sessions;
    snapshot.session_layout_snapshots = production.session_layouts;
    snapshot.version_records = production.versions;
    snapshot.diagnostic_records = production.diagnostics;
    snapshot.recovery_records = production.recoveries;
    snapshot.background_tasks = background_tasks_from_records(production.tasks);
    snapshot.task_records = production.tasks;
}

Result<WorkingColorProductionSnapshot> capture_runtime_production_snapshot(
    const WorkingColorProductionRuntime& runtime,
    WorkingColorWorkspaceBindingOptions workspace) {
    WorkingColorProductionSyncOptions options;
    options.workspace = std::move(workspace);

    return invoke_runtime_coordinator(
        runtime,
        [options = std::move(options)](
            const WorkingColorProductionCoordinator& coordinator) mutable {
            return coordinator.snapshot(std::move(options));
        });
}

void apply_document_record_fallback(
    const WorkingColorProductionRuntime& runtime,
    WorkingColorCapabilitySnapshot& snapshot) {
    auto document = runtime.document();
    if (!document) {
        return;
    }

    WorkingColorProductionCoordinator transient(
        std::move(document),
        nullptr,
        runtime.automation_queue());
    snapshot.audit_summary = transient.audit_summary();
    snapshot.session_records = transient.session_records();
    snapshot.session_layout_snapshots = transient.session_layout_snapshots();
    apply_capability_session_summary(snapshot.session_records, snapshot);
    snapshot.version_records = transient.version_records();
    auto diagnostics = transient.diagnostic_records();
    if (diagnostics.ok()) {
        snapshot.diagnostic_records = diagnostics.value();
        snapshot.diagnostic_error_count =
            count_capability_diagnostic_errors(snapshot.diagnostic_records);
    }
    snapshot.recovery_records = transient.recovery_records();
    snapshot.task_records = transient.task_records();
    snapshot.background_tasks = background_tasks_from_records(snapshot.task_records);
    apply_capability_task_summary(snapshot.task_records, snapshot);
}

WorkingColorCapabilityBlocker make_capability_blocker(
    WorkingColorCapabilityBlockerKind kind,
    WorkingColorIssueSeverity severity,
    std::string code,
    std::string message,
    i32 count = 1,
    bool publish_blocking = false,
    bool recoverable = false,
    bool session_related = false,
    bool bridge_related = false,
    bool background_related = false) {
    WorkingColorCapabilityBlocker blocker;
    blocker.kind = kind;
    blocker.severity = severity;
    blocker.code = std::move(code);
    blocker.message = std::move(message);
    blocker.count = count;
    blocker.publish_blocking = publish_blocking;
    blocker.recoverable = recoverable;
    blocker.session_related = session_related;
    blocker.bridge_related = bridge_related;
    blocker.background_related = background_related;
    return blocker;
}

void add_capability_blocker(
    WorkingColorCapabilityHealth& health,
    WorkingColorCapabilityBlocker blocker) {
    if (blocker.count <= 0) {
        blocker.count = 1;
    }
    if (blocker.severity == WorkingColorIssueSeverity::Error) {
        ++health.error_count;
    } else if (blocker.severity == WorkingColorIssueSeverity::Warning) {
        ++health.warning_count;
    }
    health.requires_operator_action =
        health.requires_operator_action ||
        blocker.publish_blocking ||
        blocker.severity == WorkingColorIssueSeverity::Error;
    health.has_recoverable_work = health.has_recoverable_work || blocker.recoverable;
    health.blockers.push_back(std::move(blocker));
    health.blocker_count = static_cast<i32>(health.blockers.size());
}

bool has_capability_blocker(
    const WorkingColorCapabilityHealth& health,
    WorkingColorCapabilityBlockerKind kind) {
    return std::any_of(
        health.blockers.begin(),
        health.blockers.end(),
        [kind](const WorkingColorCapabilityBlocker& blocker) {
            return blocker.kind == kind;
        });
}

std::string capability_health_summary(const WorkingColorCapabilityHealth& health) {
    if (health.blocker_count == 0) {
        return "ready";
    }
    if (health.has_recoverable_work) {
        return "recoverable_work";
    }
    if (health.error_count > 0) {
        return "blocked";
    }
    return "degraded";
}

bool is_specific_capability_governance_status(std::string_view status) {
    return status == "lifecycle_route_unbound" ||
           status == "layout_requires_reflow" ||
           status == "validation_failed" ||
           status == "bridge_contract_invalid" ||
           status == "bridge_manifest_unresolved";
}

WorkingColorLayoutSnapshot make_layout_snapshot(
    WorkingColorLayoutSubjectKind subject_kind,
    WorkingColorVersionId version_id,
    WorkingColorSessionId session_id,
    std::string fingerprint,
    const WorkingColorGraph& graph) {
    WorkingColorLayoutSnapshot snapshot;
    snapshot.subject_kind = subject_kind;
    snapshot.version_id = version_id;
    snapshot.session_id = session_id;
    snapshot.fingerprint = std::move(fingerprint);
    snapshot.diagnostics = diagnose_working_color_layout(graph);
    snapshot.nodes.reserve(graph.nodes.size());

    for (const auto& node : graph.nodes) {
        WorkingColorNodePositionRecord record;
        record.node_id = node.id;
        record.name = node.name;
        record.kind = node.kind;
        record.placement = node.placement;
        record.enabled = node.enabled;
        record.incoming_edge_count = static_cast<i32>(std::count_if(
            graph.edges.begin(),
            graph.edges.end(),
            [&node](const WorkingColorEdge& edge) {
                return edge.enabled && edge.to == node.id;
            }));
        record.outgoing_edge_count = static_cast<i32>(std::count_if(
            graph.edges.begin(),
            graph.edges.end(),
            [&node](const WorkingColorEdge& edge) {
                return edge.enabled && edge.from == node.id;
            }));
        snapshot.nodes.push_back(std::move(record));
    }

    std::sort(snapshot.nodes.begin(), snapshot.nodes.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.placement.column != rhs.placement.column) {
            return lhs.placement.column < rhs.placement.column;
        }
        if (lhs.placement.row != rhs.placement.row) {
            return lhs.placement.row < rhs.placement.row;
        }
        if (lhs.placement.sort_key != rhs.placement.sort_key) {
            return lhs.placement.sort_key < rhs.placement.sort_key;
        }
        return lhs.node_id.to_string() < rhs.node_id.to_string();
    });
    return snapshot;
}

WorkingColorWorkspaceBindingOptions merge_workspace_options(
    const WorkingColorWorkspaceBindingOptions& base,
    WorkingColorWorkspaceBindingOptions override_value) {
    const WorkingColorWorkspaceBindingOptions defaults;
    WorkingColorWorkspaceBindingOptions merged = base;

    if (!override_value.binding_key.empty()) merged.binding_key = std::move(override_value.binding_key);
    if (!override_value.display_name.empty()) merged.display_name = std::move(override_value.display_name);
    if (!override_value.primary_path.empty()) merged.primary_path = std::move(override_value.primary_path);
    if (!override_value.recovery_path.empty()) merged.recovery_path = std::move(override_value.recovery_path);
    if (!override_value.module.empty()) merged.module = std::move(override_value.module);
    if (!override_value.surface.empty()) merged.surface = std::move(override_value.surface);
    if (!override_value.kind.empty()) merged.kind = std::move(override_value.kind);
    if (!override_value.actor.empty()) merged.actor = std::move(override_value.actor);

    if (override_value.modified != defaults.modified) merged.modified = override_value.modified;
    if (override_value.restore_on_launch != defaults.restore_on_launch) {
        merged.restore_on_launch = override_value.restore_on_launch;
    }
    if (override_value.write_primary_copy != defaults.write_primary_copy) {
        merged.write_primary_copy = override_value.write_primary_copy;
    }
    if (override_value.write_recovery_copy != defaults.write_recovery_copy) {
        merged.write_recovery_copy = override_value.write_recovery_copy;
    }
    return WorkingColorWorkspaceBridge::normalize_binding_options(std::move(merged));
}

struct PersistedWorkingColorSessionState {
    WorkingColorDocumentId document_id;
    WorkingColorVersionId base_version_id;
    WorkingColorSessionState state = WorkingColorSessionState::Clean;
    std::string fingerprint;
    std::string graph_json;
    std::string diagnostics_json;
    i64 captured_at_us = 0;
    bool has_session = false;
    bool dirty = false;
};

struct PersistedWorkingColorSessionPaths {
    std::string primary_path;
    std::string recovery_path;
    bool write_primary = false;
    bool write_recovery = false;
};

Result<std::string> serialize_persisted_working_color_session_state_json(
    const PersistedWorkingColorSessionState& state);

std::string make_working_color_session_state_path(std::string_view workspace_path) {
    if (workspace_path.empty() || workspace_path.find("://") != std::string_view::npos) {
        return {};
    }

    const std::string_view parent = path::parent(workspace_path);
    const std::string_view stem = path::stem(workspace_path);
    const std::string_view extension = path::extension(workspace_path);

    std::string filename = stem.empty() ? "working_color" : std::string(stem);
    filename += ".session";
    filename += extension.empty() ? ".json" : std::string(extension);
    return parent.empty() ? filename : path::join(parent, filename);
}

PersistedWorkingColorSessionPaths resolve_persisted_working_color_session_paths(
    WorkingColorWorkspaceBindingOptions options) {
    options = WorkingColorWorkspaceBridge::normalize_binding_options(std::move(options));

    PersistedWorkingColorSessionPaths paths;
    if (options.write_primary_copy && !options.primary_path.empty()) {
        paths.primary_path = make_working_color_session_state_path(options.primary_path);
        paths.write_primary = !paths.primary_path.empty();
    }
    if (options.write_recovery_copy && !options.recovery_path.empty()) {
        paths.recovery_path = make_working_color_session_state_path(options.recovery_path);
        paths.write_recovery = !paths.recovery_path.empty();
    }
    return paths;
}

Result<void> ensure_session_state_parent_directory(std::string_view file_path) {
    if (file_path.empty()) {
        return {};
    }
    const std::string parent_dir(path::parent(file_path));
    if (parent_dir.empty()) {
        return {};
    }
    return path::create_directories(parent_dir);
}

template <typename Id>
Result<Id> parse_typed_id_or_nil(std::string_view text, std::string_view field_name) {
    if (text.empty() || is_blank_text(text)) {
        return Id{};
    }

    auto parsed = Id::parse(text);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid typed id for ") + std::string(field_name),
            kWorkingColorCapabilityDomain);
    }
    return parsed.value();
}

Result<WorkingColorSessionState> parse_persisted_session_state(
    i64 value,
    std::string_view field_name) {
    const auto state = static_cast<WorkingColorSessionState>(value);
    switch (state) {
    case WorkingColorSessionState::Clean:
    case WorkingColorSessionState::Dirty:
    case WorkingColorSessionState::Diagnosed:
    case WorkingColorSessionState::Recoverable:
    case WorkingColorSessionState::Failed:
        return state;
    }

    return Status::parse_error(
        std::string("invalid session state for ") + std::string(field_name),
        kWorkingColorCapabilityDomain);
}

Result<PersistedWorkingColorSessionState> build_persisted_working_color_session_state(
    const WorkingColorSessionSnapshot& snapshot) {
    auto graph_json = serialize_working_color_graph_json(snapshot.graph);
    if (!graph_json.ok()) {
        return graph_json.error();
    }

    std::string diagnostics_json;
    if (snapshot.diagnostics.has_value()) {
        auto serialized_diagnostics = serialize_working_color_diagnostics_snapshot_json(
            snapshot.diagnostics.value());
        if (!serialized_diagnostics.ok()) {
            return serialized_diagnostics.error();
        }
        diagnostics_json = std::move(serialized_diagnostics.value());
    }

    PersistedWorkingColorSessionState state;
    state.document_id = snapshot.document_id;
    state.base_version_id = snapshot.base_version_id;
    state.state = snapshot.state;
    state.fingerprint = snapshot.fingerprint;
    state.graph_json = std::move(graph_json.value());
    state.diagnostics_json = std::move(diagnostics_json);
    state.captured_at_us = capability_now_us();
    state.has_session = true;
    state.dirty = snapshot.dirty;
    return state;
}

Result<std::string> serialize_working_color_session_state_json(
    const std::optional<WorkingColorSessionSnapshot>& snapshot) {
    PersistedWorkingColorSessionState state;
    state.captured_at_us = capability_now_us();
    if (snapshot.has_value()) {
        auto built = build_persisted_working_color_session_state(snapshot.value());
        if (!built.ok()) {
            return built.error();
        }
        state = std::move(built.value());
    }
    return serialize_persisted_working_color_session_state_json(state);
}

Result<std::string> serialize_persisted_working_color_session_state_json(
    const PersistedWorkingColorSessionState& state) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("has_session", state.has_session);
    writer.write("document_id", state.document_id.to_string());
    writer.write("base_version_id", state.base_version_id.to_string());
    writer.write("state", static_cast<i64>(state.state));
    writer.write("fingerprint", state.fingerprint);
    writer.write("graph_json", state.graph_json);
    writer.write("diagnostics_json", state.diagnostics_json);
    writer.write("captured_at_us", state.captured_at_us);
    writer.write("dirty", state.dirty);
    writer.end_object();
    return writer.to_string();
}

Result<PersistedWorkingColorSessionState> deserialize_persisted_working_color_session_state_json(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error(
            "working color persisted session state expected object",
            kWorkingColorCapabilityDomain);
    }

    PersistedWorkingColorSessionState state;
    while (true) {
        auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color persisted session state expected key",
                kWorkingColorCapabilityDomain);
        }

        std::string key(reader.string_value());
        token = reader.next();
        if (key == "has_session" && token == JsonReader::Token::Bool) {
            state.has_session = reader.bool_value();
        } else if (key == "document_id" && token == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            state.document_id = parsed.value();
        } else if (key == "base_version_id" && token == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            state.base_version_id = parsed.value();
        } else if (key == "state" && token == JsonReader::Token::Number) {
            auto parsed = parse_persisted_session_state(reader.integer_value(), key);
            if (!parsed.ok()) return parsed.error();
            state.state = parsed.value();
        } else if (key == "fingerprint" && token == JsonReader::Token::String) {
            state.fingerprint = std::string(reader.string_value());
        } else if (key == "graph_json" && token == JsonReader::Token::String) {
            state.graph_json = std::string(reader.string_value());
        } else if (key == "diagnostics_json" && token == JsonReader::Token::String) {
            state.diagnostics_json = std::string(reader.string_value());
        } else if (key == "captured_at_us" && token == JsonReader::Token::Number) {
            state.captured_at_us = reader.integer_value();
        } else if (key == "dirty" && token == JsonReader::Token::Bool) {
            state.dirty = reader.bool_value();
        } else if (token == JsonReader::Token::ObjectBegin ||
                   token == JsonReader::Token::ArrayBegin) {
            auto skipped = reader.skip_value();
            if (!skipped.ok()) {
                return skipped.error();
            }
        }
    }

    if (state.has_session && state.graph_json.empty()) {
        return Status::parse_error(
            "working color persisted session state is missing graph_json",
            kWorkingColorCapabilityDomain);
    }
    return state;
}

Result<std::optional<PersistedWorkingColorSessionState>>
load_working_color_session_state_from_metadata(std::string_view metadata_json) {
    if (metadata_json.empty() || is_blank_text(metadata_json)) {
        return std::optional<PersistedWorkingColorSessionState>{};
    }
    if (!looks_like_working_color_restore_metadata(metadata_json)) {
        return std::optional<PersistedWorkingColorSessionState>{};
    }

    auto metadata =
        deserialize_working_color_workspace_restore_metadata_record_json(metadata_json);
    if (!metadata.ok()) {
        return metadata.error();
    }

    const std::string_view session_json = metadata.value().session_state_json;
    if (session_json.empty() || is_blank_text(session_json)) {
        return std::optional<PersistedWorkingColorSessionState>{};
    }
    auto parsed = deserialize_persisted_working_color_session_state_json(session_json);
    if (!parsed.ok()) {
        return parsed.error();
    }
    return std::optional<PersistedWorkingColorSessionState>(std::move(parsed.value()));
}

std::optional<PersistedWorkingColorSessionState> select_preferred_persisted_session_state(
    std::optional<PersistedWorkingColorSessionState> sidecar_state,
    std::optional<PersistedWorkingColorSessionState> metadata_state) {
    if (!sidecar_state.has_value()) {
        return metadata_state;
    }
    if (!metadata_state.has_value()) {
        return sidecar_state;
    }
    if (metadata_state->captured_at_us > sidecar_state->captured_at_us) {
        return metadata_state;
    }
    return sidecar_state;
}

Result<std::optional<WorkingColorSessionSnapshot>> capture_persisted_session_snapshot(
    const WorkingColorProductionRuntime& runtime) {
    const auto* open_session = runtime.session();
    if (open_session == nullptr) {
        return std::optional<WorkingColorSessionSnapshot>{};
    }

    auto snapshot = open_session->snapshot();
    if (!snapshot.ok()) {
        return snapshot.error();
    }
    return std::optional<WorkingColorSessionSnapshot>(std::move(snapshot.value()));
}

Result<WorkingColorPipelineDocument> build_runtime_session_document(
    const WorkingColorSessionSnapshot& snapshot,
    const WorkingColorPipelineDocument& source_document,
    std::string summary) {
    WorkingColorPipelineDocument staged_document("Working Color Runtime Session");
    staged_document.set_lifecycle_route(source_document.lifecycle_route());
    staged_document.set_governance_rules(source_document.governance_rules());

    const auto version_id = staged_document.active_version_id();
    auto replaced = staged_document.replace_version_graph(
        version_id,
        snapshot.graph,
        "system",
        std::move(summary));
    if (!replaced.ok()) {
        return replaced.error();
    }
    return staged_document;
}

Result<void> persist_working_color_session_state(
    WorkingColorWorkspaceBindingOptions options,
    const std::optional<WorkingColorSessionSnapshot>& snapshot) {
    const auto paths = resolve_persisted_working_color_session_paths(std::move(options));
    if (!paths.write_primary && !paths.write_recovery) {
        return {};
    }

    PersistedWorkingColorSessionState state;
    state.captured_at_us = capability_now_us();
    if (snapshot.has_value()) {
        auto built = build_persisted_working_color_session_state(snapshot.value());
        if (!built.ok()) {
            return built.error();
        }
        state = std::move(built.value());
    }

    auto json = serialize_persisted_working_color_session_state_json(state);
    if (!json.ok()) {
        return json.error();
    }
    const std::string serialized = std::move(json.value());

    if (paths.write_primary) {
        HOLA_TRY(ensure_session_state_parent_directory(paths.primary_path));
        HOLA_TRY(io::write_text_file(paths.primary_path, serialized));
    }
    if (paths.write_recovery &&
        (!paths.write_primary || paths.recovery_path != paths.primary_path)) {
        HOLA_TRY(ensure_session_state_parent_directory(paths.recovery_path));
        HOLA_TRY(io::write_text_file(paths.recovery_path, serialized));
    }
    return {};
}

Result<void> sync_working_color_session_restore_metadata(
    const WorkingColorProductionRuntime& runtime,
    const std::optional<WorkingColorSessionSnapshot>& snapshot) {
    const auto* coordinator = runtime.coordinator();
    if (coordinator == nullptr) {
        return {};
    }

    auto* lifecycle = coordinator->lifecycle();
    if (lifecycle == nullptr) {
        return {};
    }

    auto descriptor = runtime.workspace_descriptor();
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    auto session_state_json = serialize_working_color_session_state_json(snapshot);
    if (!session_state_json.ok()) {
        return session_state_json.error();
    }
    auto document_json = runtime.document()->serialize_json();
    if (!document_json.ok()) {
        return document_json.error();
    }

    WorkingColorWorkspaceRestoreMetadata metadata;
    metadata.descriptor = descriptor.value();
    metadata.document_json = std::move(document_json.value());
    metadata.session_state_json = std::move(session_state_json.value());

    auto entry = WorkingColorWorkspaceBridge::make_workspace_entry(metadata);
    if (!entry.ok()) {
        return entry.error();
    }
    return lifecycle->upsert_workspace_entry(std::move(entry.value()));
}

Result<std::optional<PersistedWorkingColorSessionState>> load_working_color_session_state(
    WorkingColorWorkspaceBindingOptions options,
    bool prefer_recovery) {
    const auto paths = resolve_persisted_working_color_session_paths(std::move(options));
    const std::array<std::string, 2> ordered_paths = prefer_recovery
        ? std::array<std::string, 2>{paths.recovery_path, paths.primary_path}
        : std::array<std::string, 2>{paths.primary_path, paths.recovery_path};

    Status last_error;
    for (const auto& candidate_path : ordered_paths) {
        if (candidate_path.empty() || !path::is_file(candidate_path)) {
            continue;
        }

        auto content = io::read_text_file(candidate_path);
        if (!content.ok()) {
            last_error = content.error();
            continue;
        }

        auto restored =
            deserialize_persisted_working_color_session_state_json(content.value());
        if (restored.ok()) {
            return std::optional<PersistedWorkingColorSessionState>(
                std::move(restored.value()));
        }
        last_error = restored.error();
    }

    if (!last_error.ok()) {
        return last_error;
    }
    return std::optional<PersistedWorkingColorSessionState>{};
}

Result<bool> restore_persisted_working_color_session_state(
    WorkingColorProductionRuntime& runtime,
    const PersistedWorkingColorSessionState& session_state) {
    auto* restored = runtime.session();
    if (restored == nullptr) {
        return Status::failed_precondition(
            "Working color session restore opened no session",
            kWorkingColorCapabilityDomain);
    }

    bool restored_state = false;
    if (session_state.dirty) {
        auto restored_graph = deserialize_working_color_graph_json(session_state.graph_json);
        if (!restored_graph.ok()) {
            return restored_graph.error();
        }

        HOLA_TRY(restored->replace_staged_graph(std::move(restored_graph.value())));
        restored_state = true;
    }

    if (!session_state.diagnostics_json.empty()) {
        auto diagnostics = deserialize_working_color_diagnostics_snapshot_json(
            session_state.diagnostics_json);
        if (!diagnostics.ok()) {
            return diagnostics.error();
        }
        HOLA_TRY(restored->restore_persisted_state(
            session_state.state,
            session_state.dirty,
            session_state.fingerprint,
            std::move(diagnostics.value())));
        restored_state = true;
    } else if (session_state.state == WorkingColorSessionState::Diagnosed ||
               session_state.state == WorkingColorSessionState::Recoverable ||
               session_state.state == WorkingColorSessionState::Failed) {
        auto diagnostics = restored->diagnose();
        if (!diagnostics.ok()) {
            return diagnostics.error();
        }
        restored_state = true;
    } else {
        HOLA_TRY(restored->restore_persisted_state(
            session_state.state,
            session_state.dirty,
            session_state.fingerprint));
        restored_state = true;
    }

    return restored_state;
}

} // namespace

WorkingColorCapabilityHealth evaluate_working_color_capability_health(
    const WorkingColorCapabilitySnapshot& snapshot) {
    WorkingColorCapabilityHealth health;
    health.can_render = snapshot.active_execution_plan.has_value();
    health.can_publish = snapshot.publish_ready;
    health.can_queue_background = snapshot.automation_queue_attached;
    health.can_restore =
        snapshot.recovery_point_count > 0 ||
        snapshot.recoverable_session_count > 0 ||
        (snapshot.diagnostics.has_value() && snapshot.diagnostics->recovered) ||
        (snapshot.session.has_value() &&
         snapshot.session->state == WorkingColorSessionState::Recoverable);
    health.has_open_work = snapshot.dirty_session_count > 0 ||
                           snapshot.pending_task_count > 0 ||
                           snapshot.failed_task_count > 0 ||
                           snapshot.cancelled_task_count > 0;
    health.has_recoverable_work = snapshot.recoverable_session_count > 0;
    health.layout_ready = !snapshot.active_layout.requires_reflow;
    health.bridge_ready = snapshot.active_bridge_manifest_resolved &&
                          snapshot.active_bridge_contracts_valid &&
                          snapshot.unresolved_bridge_count == 0;
    health.diagnostics_clean = snapshot.diagnostic_error_count == 0;
    health.background_idle = snapshot.pending_task_count == 0;
    health.lifecycle_ready = snapshot.lifecycle_attached;

    if (snapshot.governance.has_value()) {
        const auto& governance = snapshot.governance.value();
        if (!governance.compile_status.ok()) {
            add_capability_blocker(
                health,
                make_capability_blocker(
                    WorkingColorCapabilityBlockerKind::GovernanceBlocked,
                    WorkingColorIssueSeverity::Error,
                    "governance_compile_failed",
                    governance.compile_status.message(),
                    1,
                    true));
        } else if (!snapshot.publish_ready &&
                   !snapshot.active_governance_status.empty() &&
                   snapshot.active_governance_status != "publish_ready" &&
                   !is_specific_capability_governance_status(
                       snapshot.active_governance_status)) {
            add_capability_blocker(
                health,
                make_capability_blocker(
                    WorkingColorCapabilityBlockerKind::GovernanceBlocked,
                    WorkingColorIssueSeverity::Warning,
                    snapshot.active_governance_status,
                    snapshot.active_governance_status,
                    1,
                    true));
        }
    } else if (!snapshot.active_governance_status.empty() &&
               snapshot.active_governance_status != "publish_ready") {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::GovernanceUnavailable,
                WorkingColorIssueSeverity::Warning,
                "governance_unavailable",
                snapshot.active_governance_status,
                1,
                true));
    }

    if (!snapshot.lifecycle_attached) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::LifecycleRouteUnbound,
                snapshot.publish_ready ? WorkingColorIssueSeverity::Warning
                                       : WorkingColorIssueSeverity::Error,
                "lifecycle_route_unbound",
                "Working color production runtime is not attached to the lifecycle route",
                1,
                true));
    }

    if (!snapshot.active_execution_plan.has_value()) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::ExecutionPlanUnavailable,
                WorkingColorIssueSeverity::Error,
                "execution_plan_unavailable",
                "Active working color graph cannot be compiled into an execution plan",
                1,
                true));
    }

    if (snapshot.active_layout.requires_reflow) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::LayoutRequiresReflow,
                WorkingColorIssueSeverity::Warning,
                "layout_requires_reflow",
                "Active working color node layout requires reflow",
                1,
                true));
    }

    if (snapshot.diagnostics.has_value() &&
        snapshot.diagnostics->validation.has_errors()) {
        const i32 validation_error_count =
            count_capability_validation_errors(snapshot.diagnostics->validation);
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::ValidationErrors,
                WorkingColorIssueSeverity::Error,
                "validation_failed",
                "Active working color graph has validation errors",
                validation_error_count,
                true,
                true));
    }

    if (!snapshot.active_bridge_contracts_valid) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::BridgeContractInvalid,
                WorkingColorIssueSeverity::Error,
                "bridge_contract_invalid",
                "Working color bridge contracts are invalid",
                1,
                true,
                true,
                false,
                true));
    }

    if (snapshot.unresolved_bridge_count > 0 ||
        (snapshot.active_bridge_manifest.has_value() &&
         !snapshot.active_bridge_manifest->fully_resolved)) {
        const i32 unresolved = snapshot.unresolved_bridge_count > 0
            ? snapshot.unresolved_bridge_count
            : 1;
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::BridgeManifestUnresolved,
                WorkingColorIssueSeverity::Warning,
                "bridge_manifest_unresolved",
                "Working color bridge manifest has unresolved bindings",
                unresolved,
                true,
                true,
                false,
                true));
    }

    if (snapshot.dirty_session_count > 0) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::DirtySession,
                WorkingColorIssueSeverity::Warning,
                "dirty_session",
                "Working color has dirty non-destructive session edits",
                snapshot.dirty_session_count,
                false,
                true,
                true));
    }

    if (snapshot.recoverable_session_count > 0) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::RecoverableSession,
                WorkingColorIssueSeverity::Warning,
                "recoverable_session",
                "Working color has recoverable session state",
                snapshot.recoverable_session_count,
                false,
                true,
                true));
    }

    if (snapshot.diagnostic_error_count > 0) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::DiagnosticErrors,
                WorkingColorIssueSeverity::Error,
                "diagnostic_errors",
                "Working color diagnostics reported errors",
                snapshot.diagnostic_error_count,
                true,
                true));
    }

    if (snapshot.failed_task_count > 0) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::BackgroundTaskFailed,
                WorkingColorIssueSeverity::Error,
                "background_task_failed",
                "Working color background tasks failed",
                snapshot.failed_task_count,
                false,
                true,
                false,
                false,
                true));
    }

    if (snapshot.pending_task_count > 0) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::BackgroundTaskPending,
                WorkingColorIssueSeverity::Info,
                "background_task_pending",
                "Working color background tasks are pending or running",
                snapshot.pending_task_count,
                false,
                false,
                false,
                false,
                true));
    }

    if (!snapshot.automation_queue_attached &&
        (snapshot.pending_task_count > 0 || !snapshot.background_tasks.empty())) {
        add_capability_blocker(
            health,
            make_capability_blocker(
                WorkingColorCapabilityBlockerKind::AutomationQueueDetached,
                WorkingColorIssueSeverity::Warning,
                "automation_queue_detached",
                "Working color background tasks exist without an attached automation queue",
                static_cast<i32>(snapshot.background_tasks.size()),
                false,
                true,
                false,
                false,
                true));
    }

    health.layout_ready =
        !has_capability_blocker(health, WorkingColorCapabilityBlockerKind::LayoutRequiresReflow);
    health.bridge_ready =
        !has_capability_blocker(health, WorkingColorCapabilityBlockerKind::BridgeContractInvalid) &&
        !has_capability_blocker(health, WorkingColorCapabilityBlockerKind::BridgeManifestUnresolved);
    health.diagnostics_clean =
        !has_capability_blocker(health, WorkingColorCapabilityBlockerKind::ValidationErrors) &&
        !has_capability_blocker(health, WorkingColorCapabilityBlockerKind::DiagnosticErrors);
    health.background_idle =
        !has_capability_blocker(health, WorkingColorCapabilityBlockerKind::BackgroundTaskPending);
    health.can_publish =
        snapshot.publish_ready &&
        health.layout_ready &&
        health.bridge_ready &&
        health.diagnostics_clean &&
        health.lifecycle_ready &&
        health.error_count == 0;
    health.can_render =
        snapshot.active_execution_plan.has_value() &&
        !has_capability_blocker(
            health,
            WorkingColorCapabilityBlockerKind::ExecutionPlanUnavailable);
    health.requires_operator_action =
        health.requires_operator_action ||
        !health.can_publish ||
        health.has_recoverable_work ||
        snapshot.failed_task_count > 0;

    if (health.error_count > 0) {
        health.state = health.has_recoverable_work
            ? WorkingColorCapabilityHealthState::Recoverable
            : WorkingColorCapabilityHealthState::Blocked;
    } else if (health.has_recoverable_work) {
        health.state = WorkingColorCapabilityHealthState::Recoverable;
    } else if (health.blocker_count > 0 || !health.can_publish) {
        health.state = WorkingColorCapabilityHealthState::Degraded;
    } else {
        health.state = WorkingColorCapabilityHealthState::Ready;
    }

    health.summary = capability_health_summary(health);
    return health;
}

Result<WorkingColorProductionRuntime> WorkingColorProductionRuntime::create(
    std::string document_name,
    WorkingColorCapabilityConfig config) {
    register_working_color_capability_types();

    auto document = std::make_shared<WorkingColorPipelineDocument>(std::move(document_name));
    WorkingColorProductionRuntime runtime(std::move(document), std::move(config));
    HOLA_TRY(runtime.apply_config("system", true));
    if (runtime.config_.open_session_on_create) {
        HOLA_TRY(runtime.open_session());
    }
    return std::move(runtime);
}

Result<WorkingColorProductionRuntime> WorkingColorProductionRuntime::restore_from_workspace_entry(
    const core::SessionWorkspaceEntry& entry,
    WorkingColorCapabilityConfig config,
    bool prefer_recovery) {
    register_working_color_capability_types();

    auto restored = WorkingColorProductionCoordinator::restore_from_workspace_entry(
        entry,
        prefer_recovery);
    if (!restored.ok()) {
        return restored.error();
    }

    config.workspace = merge_workspace_options(
        WorkingColorWorkspaceBridge::restore_binding_options(entry),
        std::move(config.workspace));

    auto document = std::make_shared<WorkingColorPipelineDocument>(std::move(restored.value()));
    WorkingColorProductionRuntime runtime(std::move(document), std::move(config));
    runtime.config_.governance = runtime.document_->governance_rules();
    runtime.config_.lifecycle_route = runtime.document_->lifecycle_route();

    bool restored_session = false;
    bool persisted_absent_session = false;
    const bool restore_session_on_launch =
        runtime.config_.workspace.restore_on_launch;
    const bool allow_fresh_session_on_restore =
        restore_session_on_launch && runtime.config_.open_session_on_create;
    if (restore_session_on_launch) {
        std::optional<PersistedWorkingColorSessionState> sidecar_session_state;
        std::optional<PersistedWorkingColorSessionState> metadata_session_state;
        Status sidecar_session_error;
        Status metadata_session_error;

        auto sidecar_session_state_result =
            load_working_color_session_state(runtime.config_.workspace, prefer_recovery);
        if (sidecar_session_state_result.ok()) {
            sidecar_session_state = std::move(sidecar_session_state_result.value());
        } else {
            sidecar_session_error = sidecar_session_state_result.error();
        }

        auto metadata_session_state_result =
            load_working_color_session_state_from_metadata(entry.metadata_json);
        if (metadata_session_state_result.ok()) {
            metadata_session_state = std::move(metadata_session_state_result.value());
        } else {
            metadata_session_error = metadata_session_state_result.error();
        }

        if (!sidecar_session_state.has_value() &&
            !metadata_session_state.has_value()) {
            if (!sidecar_session_error.ok()) {
                return sidecar_session_error;
            }
            if (!metadata_session_error.ok()) {
                return metadata_session_error;
            }
        }

        auto persisted_session_state = select_preferred_persisted_session_state(
            std::move(sidecar_session_state),
            std::move(metadata_session_state));

        if (persisted_session_state.has_value()) {
            const auto& session_state = persisted_session_state.value();
            persisted_absent_session = !session_state.has_session;
            if (session_state.has_session &&
                session_state.document_id == runtime.document_->id()) {
                WorkingColorVersionId base_version_id = session_state.base_version_id;
                if (!base_version_id.is_nil() &&
                    runtime.document_->find_version(base_version_id) == nullptr) {
                    base_version_id = {};
                }

                HOLA_TRY(runtime.open_session(base_version_id));
                restored_session = true;
                auto restored_state = restore_persisted_working_color_session_state(
                    runtime,
                    session_state);
                if (!restored_state.ok()) {
                    return restored_state.error();
                }
                if (restored_state.value()) {
                    HOLA_TRY(runtime.sync_runtime_state("system"));
                }
            }
        }
    }

    if (!restored_session &&
        !persisted_absent_session &&
        allow_fresh_session_on_restore) {
        HOLA_TRY(runtime.open_session());
    }
    return std::move(runtime);
}

WorkingColorProductionRuntime::WorkingColorProductionRuntime(
    std::shared_ptr<WorkingColorPipelineDocument> document,
    WorkingColorCapabilityConfig config)
    : document_(std::move(document))
    , config_(std::move(config)) {
    register_working_color_capability_types();
    config_.workspace = WorkingColorWorkspaceBridge::normalize_binding_options(
        std::move(config_.workspace));

    if (document_) {
        coordinator_ = std::make_unique<WorkingColorProductionCoordinator>(
            document_,
            nullptr,
            config_.automation_queue);
    }
}

WorkingColorProductionCoordinator* WorkingColorProductionRuntime::coordinator() {
    return coordinator_.get();
}

const WorkingColorProductionCoordinator* WorkingColorProductionRuntime::coordinator() const {
    return coordinator_.get();
}

Result<void> WorkingColorProductionRuntime::reconfigure(
    WorkingColorCapabilityConfig config,
    std::string actor) {
    if (config.lifecycle_route.is_bound()) {
        HOLA_TRY(config.lifecycle_route.validate());
    }
    config.workspace = WorkingColorWorkspaceBridge::normalize_binding_options(
        std::move(config.workspace));
    config_ = std::move(config);
    return apply_config(normalize_actor(std::move(actor)), true);
}

void WorkingColorProductionRuntime::attach_automation_queue(automation::TaskQueue* queue) {
    config_.automation_queue = queue;
    if (coordinator_) {
        coordinator_->attach_queue(queue);
    }
}

automation::TaskQueue* WorkingColorProductionRuntime::automation_queue() const {
    return coordinator_ ? coordinator_->queue() : config_.automation_queue;
}

WorkingColorWorkflowSession* WorkingColorProductionRuntime::session() {
    if (!coordinator_ || !session_id_.has_value()) {
        return nullptr;
    }
    auto session_handle = coordinator_->find_session(*session_id_);
    return session_handle ? session_handle.get() : nullptr;
}

const WorkingColorWorkflowSession* WorkingColorProductionRuntime::session() const {
    if (!coordinator_ || !session_id_.has_value()) {
        return nullptr;
    }
    auto session_handle = coordinator_->find_session(*session_id_);
    return session_handle ? session_handle.get() : nullptr;
}

Result<void> WorkingColorProductionRuntime::open_session(WorkingColorVersionId base_version_id) {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        coordinator_ = std::make_unique<WorkingColorProductionCoordinator>(
            document_,
            nullptr,
            config_.automation_queue);
    }

    if (session_id_.has_value()) {
        auto existing = coordinator_->find_session(*session_id_);
        if (existing && existing->dirty()) {
            return Status::failed_precondition(
                "Working color production runtime already has a dirty open session",
                kWorkingColorCapabilityDomain);
        }
        if (existing) {
            HOLA_TRY(coordinator_->close_session(*session_id_, true));
        }
        session_id_.reset();
    }

    if (base_version_id.is_nil()) {
        auto active_version_id = resolve_active_version_id();
        if (!active_version_id.ok()) {
            return active_version_id.error();
        }
        base_version_id = active_version_id.value();
    } else if (document_->find_version(base_version_id) == nullptr) {
        return Status::not_found(
            "Working color session base version not found",
            kWorkingColorCapabilityDomain);
    }

    auto opened = coordinator_->open_session(base_version_id);
    if (!opened.ok()) {
        return opened.error();
    }
    session_id_ = opened.value()->id();

    const auto validation = validate_working_color_graph(opened.value()->staged_graph());
    const auto layout = diagnose_working_color_layout(opened.value()->staged_graph());
    if (validation.has_errors() || layout.requires_reflow) {
        auto diagnostics = opened.value()->diagnose();
        if (!diagnostics.ok()) {
            return diagnostics.error();
        }
    }
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::discard_session() {
    if (!session_id_.has_value() || !coordinator_) {
        session_id_.reset();
        return {};
    }
    auto close_status = coordinator_->close_session(*session_id_, true);
    session_id_.reset();
    HOLA_TRY(close_status);
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::reset_session_to_active_version() {
    HOLA_TRY(discard_session());
    return open_session();
}

Result<WorkingColorSessionSnapshot> WorkingColorProductionRuntime::session_snapshot() const {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    return session_ptr.value()->snapshot();
}

Result<void> WorkingColorProductionRuntime::replace_session_graph(WorkingColorGraph graph) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->replace_staged_graph(std::move(graph)));
    return sync_runtime_state("system");
}

Result<WorkingColorNodeId> WorkingColorProductionRuntime::add_session_node(
    WorkingColorNodeKind kind,
    WorkingColorNodePlacement placement,
    std::string name) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    auto node_id = session_ptr.value()->add_node(kind, placement, std::move(name));
    if (!node_id.ok()) {
        return node_id.error();
    }
    HOLA_TRY(sync_runtime_state("system"));
    return node_id.value();
}

Result<WorkingColorNodeId> WorkingColorProductionRuntime::insert_session_node_between(
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    WorkingColorNodeKind kind,
    std::string name) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    auto node_id =
        session_ptr.value()->insert_node_between(from, to, kind, std::move(name));
    if (!node_id.ok()) {
        return node_id.error();
    }
    HOLA_TRY(sync_runtime_state("system"));
    return node_id.value();
}

Result<void> WorkingColorProductionRuntime::remove_session_node(
    WorkingColorNodeId id,
    bool reconnect_neighbors) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->remove_node(id, reconnect_neighbors));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::connect_session_nodes(
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    bool enabled) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->connect_nodes(from, to, enabled));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::disconnect_session_nodes(
    WorkingColorNodeId from,
    WorkingColorNodeId to) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->disconnect_nodes(from, to));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::move_session_node(
    WorkingColorNodeId id,
    WorkingColorNodePlacement placement) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->move_node(id, placement));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::apply_session_node_placements(
    const std::vector<WorkingColorNodePlacementUpdate>& updates) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->apply_node_placements(updates));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::rename_session_node(
    WorkingColorNodeId id,
    std::string name) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->rename_node(id, std::move(name)));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::set_session_node_enabled(
    WorkingColorNodeId id,
    bool enabled) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->set_node_enabled(id, enabled));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::set_session_node_mix(
    WorkingColorNodeId id,
    f32 mix) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->set_node_mix(id, mix));
    return sync_runtime_state("system");
}

Result<void> WorkingColorProductionRuntime::update_session_node_settings(
    WorkingColorNodeId id,
    WorkingColorNodeSettings settings) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    HOLA_TRY(session_ptr.value()->update_node_settings(id, std::move(settings)));
    return sync_runtime_state("system");
}

Result<WorkingColorExecutionPlan>
WorkingColorProductionRuntime::compile_active_execution_plan() const {
    HOLA_TRY(ensure_document());
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }

    const auto* active_version = document_->find_version(version_id.value());
    if (active_version == nullptr) {
        return Status::not_found(
            "Working color document has no active version",
            kWorkingColorCapabilityDomain);
    }
    return compile_working_color_graph(active_version->graph);
}

Result<WorkingColorExecutionPlan>
WorkingColorProductionRuntime::compile_session_execution_plan() const {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    return compile_working_color_graph(session_ptr.value()->staged_graph());
}

Result<WorkingColorBridgeManifest>
WorkingColorProductionRuntime::build_active_bridge_manifest() const {
    HOLA_TRY(ensure_document());
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }
    return document_->build_bridge_manifest(version_id.value());
}

Result<WorkingColorBridgeManifest>
WorkingColorProductionRuntime::build_session_bridge_manifest() const {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    return session_ptr.value()->build_bridge_manifest();
}

Result<WorkingColorDiagnosticsSnapshot>
WorkingColorProductionRuntime::diagnose_active_version(
    const WorkingColorAssetResolver& assets) const {
    HOLA_TRY(ensure_document());
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }
    return document_->diagnose_version(version_id.value(), assets);
}

Result<WorkingColorDiagnosticsSnapshot>
WorkingColorProductionRuntime::diagnose_active_version(
    const img::Image& probe_image,
    const WorkingColorAssetResolver& assets) const {
    HOLA_TRY(ensure_document());
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }
    return document_->diagnose_version(version_id.value(), probe_image, assets);
}

Result<::hola::GradingStack>
WorkingColorProductionRuntime::build_active_legacy_grading_stack(
    const WorkingColorAssetResolver& assets) const {
    HOLA_TRY(ensure_document());
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }
    return document_->build_legacy_grading_stack(version_id.value(), assets);
}

Result<::hola::GradingStack>
WorkingColorProductionRuntime::build_session_legacy_grading_stack(
    const WorkingColorAssetResolver& assets) const {
    HOLA_TRY(ensure_document());
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }

    auto snapshot = session_ptr.value()->snapshot();
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    auto staged_document = build_runtime_session_document(
        snapshot.value(),
        *document_,
        "Working color runtime session grading stack");
    if (!staged_document.ok()) {
        return staged_document.error();
    }
    return staged_document.value().build_legacy_grading_stack(
        staged_document.value().active_version_id(),
        assets);
}

Result<std::shared_ptr<img::Image>>
WorkingColorProductionRuntime::render_active_image(
    const img::Image& input,
    const WorkingColorAssetResolver& assets,
    CancelTokenPtr cancel) const {
    HOLA_TRY(ensure_document());
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }
    return document_->render_version(version_id.value(), input, assets, std::move(cancel));
}

Result<std::shared_ptr<img::Image>>
WorkingColorProductionRuntime::render_session_image(
    const img::Image& input,
    const WorkingColorAssetResolver& assets,
    CancelTokenPtr cancel) const {
    HOLA_TRY(ensure_document());
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }

    auto snapshot = session_ptr.value()->snapshot();
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    auto staged_document = build_runtime_session_document(
        snapshot.value(),
        *document_,
        "Working color runtime session render");
    if (!staged_document.ok()) {
        return staged_document.error();
    }
    return staged_document.value().render_version(
        staged_document.value().active_version_id(),
        input,
        assets,
        std::move(cancel));
}

Result<WorkingColorLayoutSnapshot> WorkingColorProductionRuntime::describe_active_layout() const {
    HOLA_TRY(ensure_document());
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }

    const auto* active_version = document_->find_version(version_id.value());
    if (active_version == nullptr) {
        return Status::not_found(
            "Working color document has no active version",
            kWorkingColorCapabilityDomain);
    }
    return make_layout_snapshot(
        WorkingColorLayoutSubjectKind::Version,
        active_version->id,
        {},
        active_version->fingerprint,
        active_version->graph);
}

Result<WorkingColorLayoutSnapshot> WorkingColorProductionRuntime::describe_session_layout() const {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }

    auto snapshot = session_ptr.value()->snapshot();
    if (!snapshot.ok()) {
        return snapshot.error();
    }
    return make_layout_snapshot(
        WorkingColorLayoutSubjectKind::Session,
        snapshot.value().base_version_id,
        snapshot.value().session_id,
        snapshot.value().fingerprint,
        snapshot.value().graph);
}

Result<WorkingColorDiagnosticsSnapshot>
WorkingColorProductionRuntime::diagnose_session(
    const WorkingColorAssetResolver& assets) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    auto diagnostics = coordinator_->diagnose_session(session_ptr.value()->id(), assets);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }
    HOLA_TRY(persist_session_state_sidecar(config_.workspace));
    return diagnostics.value();
}

Result<WorkingColorDiagnosticsSnapshot>
WorkingColorProductionRuntime::diagnose_session(
    const img::Image& probe_image,
    const WorkingColorAssetResolver& assets) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    auto diagnostics =
        coordinator_->diagnose_session(session_ptr.value()->id(), probe_image, assets);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }
    HOLA_TRY(persist_session_state_sidecar(config_.workspace));
    return diagnostics.value();
}

Result<WorkingColorRecoveryPlan> WorkingColorProductionRuntime::plan_session_recovery() const {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    return coordinator_->plan_session_recovery(session_ptr.value()->id());
}

Result<void> WorkingColorProductionRuntime::apply_session_recovery() {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }
    auto plan = coordinator_->apply_session_recovery(session_ptr.value()->id());
    if (!plan.ok()) {
        return plan.error();
    }
    return sync_runtime_state("system");
}

Result<WorkingColorVersionId> WorkingColorProductionRuntime::commit_session(
    std::string actor,
    std::string version_name,
    std::string summary,
    WorkingColorCommitPolicy policy) {
    auto session_ptr = require_session();
    if (!session_ptr.ok()) {
        return session_ptr.error();
    }

    WorkingColorProductionSyncOptions options;
    options.workspace = config_.workspace;
    options.workspace.actor = normalize_actor(actor);
    auto committed_version = coordinator_->commit_session(
        session_ptr.value()->id(),
        normalize_actor(std::move(actor)),
        std::move(version_name),
        std::move(summary),
        policy,
        std::move(options));
    if (!committed_version.ok()) {
        return committed_version.error();
    }
    HOLA_TRY(persist_session_state_sidecar(config_.workspace));
    return committed_version.value();
}

Result<void> WorkingColorProductionRuntime::approve_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary) {
    HOLA_TRY(ensure_document());
    const std::string effective_actor = normalize_actor(std::move(actor));
    HOLA_TRY(document_->approve_version(
        version_id,
        effective_actor,
        std::move(summary)));
    return sync_runtime_state(effective_actor);
}

Result<void> WorkingColorProductionRuntime::publish_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string approve_summary,
    std::string publish_summary) {
    HOLA_TRY(ensure_document());

    const auto* version = document_->find_version(version_id);
    if (version == nullptr) {
        return Status::not_found(
            "Working color version not found",
            kWorkingColorCapabilityDomain);
    }

    if (const auto* open_session = session();
        open_session != nullptr &&
        open_session->dirty() &&
        open_session->base_version_id() == version_id) {
        return Status::failed_precondition(
            "Cannot publish a working color version while its session has uncommitted changes",
            kWorkingColorCapabilityDomain);
    }

    const std::string effective_actor = normalize_actor(std::move(actor));
    if (version->state == WorkingColorVersionState::Draft) {
        HOLA_TRY(document_->approve_version(
            version_id,
            effective_actor,
            std::move(approve_summary)));
    }
    HOLA_TRY(document_->publish_version(
        version_id,
        effective_actor,
        std::move(publish_summary)));
    return sync_runtime_state(effective_actor);
}

Result<void> WorkingColorProductionRuntime::approve_active_version(
    std::string actor,
    std::string summary) {
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }
    return approve_version(version_id.value(), std::move(actor), std::move(summary));
}

Result<void> WorkingColorProductionRuntime::publish_active_version(
    std::string actor,
    std::string approve_summary,
    std::string publish_summary) {
    auto version_id = resolve_active_version_id();
    if (!version_id.ok()) {
        return version_id.error();
    }
    return publish_version(
        version_id.value(),
        std::move(actor),
        std::move(approve_summary),
        std::move(publish_summary));
}

Result<WorkingColorTaskSubmission> WorkingColorProductionRuntime::enqueue_batch(
    WorkingColorBatchTaskRequest request) {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        coordinator_ = std::make_unique<WorkingColorProductionCoordinator>(
            document_,
            nullptr,
            config_.automation_queue);
    }
    if (coordinator_->queue() == nullptr) {
        return Status::failed_precondition(
            "Working color production runtime has no attached automation queue",
            kWorkingColorCapabilityDomain);
    }

    if (request.version_id.is_nil()) {
        auto version_id = resolve_active_version_id();
        if (!version_id.ok()) {
            return version_id.error();
        }
        request.version_id = version_id.value();
    }
    request.actor = normalize_actor(std::move(request.actor));

    WorkingColorProductionSyncOptions options;
    options.workspace = config_.workspace;
    options.workspace.actor = request.actor;
    return coordinator_->enqueue_batch(std::move(request), std::move(options));
}

Result<WorkingColorTaskSubmission> WorkingColorProductionRuntime::enqueue_diagnostics(
    WorkingColorDiagnosticTaskRequest request) {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        coordinator_ = std::make_unique<WorkingColorProductionCoordinator>(
            document_,
            nullptr,
            config_.automation_queue);
    }
    if (coordinator_->queue() == nullptr) {
        return Status::failed_precondition(
            "Working color production runtime has no attached automation queue",
            kWorkingColorCapabilityDomain);
    }

    if (request.version_id.is_nil()) {
        auto version_id = resolve_active_version_id();
        if (!version_id.ok()) {
            return version_id.error();
        }
        request.version_id = version_id.value();
    }
    request.actor = normalize_actor(std::move(request.actor));

    WorkingColorProductionSyncOptions options;
    options.workspace = config_.workspace;
    options.workspace.actor = request.actor;
    return coordinator_->enqueue_diagnostics(std::move(request), std::move(options));
}

Result<WorkingColorWorkspaceDescriptor>
WorkingColorProductionRuntime::workspace_descriptor() const {
    HOLA_TRY(ensure_document());
    auto production = capture_runtime_production_snapshot(*this, config_.workspace);
    if (production.ok()) {
        return production.value().workspace;
    }
    return WorkingColorWorkspaceBridge::describe_document(*document_, config_.workspace);
}

Result<WorkingColorGovernanceReport>
WorkingColorProductionRuntime::active_governance_report() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return coordinator.active_governance_report();
        });
}

Result<std::vector<WorkingColorSessionRecord>>
WorkingColorProductionRuntime::session_records() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return Result<std::vector<WorkingColorSessionRecord>>(
                coordinator.session_records());
        });
}

Result<std::vector<WorkingColorLayoutSnapshot>>
WorkingColorProductionRuntime::session_layout_snapshots() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return Result<std::vector<WorkingColorLayoutSnapshot>>(
                coordinator.session_layout_snapshots());
        });
}

Result<std::vector<WorkingColorVersionRecord>>
WorkingColorProductionRuntime::version_records() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return Result<std::vector<WorkingColorVersionRecord>>(
                coordinator.version_records());
        });
}

Result<std::vector<WorkingColorDiagnosticRecord>>
WorkingColorProductionRuntime::diagnostic_records() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return coordinator.diagnostic_records();
        });
}

Result<std::vector<WorkingColorRecoveryRecord>>
WorkingColorProductionRuntime::recovery_records() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return Result<std::vector<WorkingColorRecoveryRecord>>(
                coordinator.recovery_records());
        });
}

Result<WorkingColorAuditSummary> WorkingColorProductionRuntime::audit_summary() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return Result<WorkingColorAuditSummary>(coordinator.audit_summary());
        });
}

Result<std::optional<WorkingColorTaskRecord>>
WorkingColorProductionRuntime::find_task_record(WorkingColorTaskId id) const {
    return invoke_runtime_coordinator(
        *this,
        [id](const WorkingColorProductionCoordinator& coordinator) {
            return coordinator.find_task_record(id);
        });
}

Result<std::vector<WorkingColorTaskRecord>>
WorkingColorProductionRuntime::task_records() const {
    return invoke_runtime_coordinator(
        *this,
        [](const WorkingColorProductionCoordinator& coordinator) {
            return Result<std::vector<WorkingColorTaskRecord>>(
                coordinator.task_records());
        });
}

Result<WorkingColorProductionSnapshot> WorkingColorProductionRuntime::production_snapshot(
    WorkingColorProductionSyncOptions options) const {
    options.workspace = merge_workspace_options(config_.workspace, std::move(options.workspace));
    return capture_runtime_production_snapshot(*this, std::move(options.workspace));
}

Result<void> WorkingColorProductionRuntime::export_audit_log(std::string_view path) const {
    return invoke_runtime_coordinator(
        *this,
        [path_value = std::string(path)](
            const WorkingColorProductionCoordinator& coordinator) {
            return coordinator.export_audit_log(path_value);
        });
}

Result<void> WorkingColorProductionRuntime::export_recovery_log(std::string_view path) const {
    return invoke_runtime_coordinator(
        *this,
        [path_value = std::string(path)](
            const WorkingColorProductionCoordinator& coordinator) {
            return coordinator.export_recovery_log(path_value);
        });
}

Result<void> WorkingColorProductionRuntime::export_snapshot(
    std::string_view path,
    WorkingColorProductionSyncOptions options) const {
    options.workspace = merge_workspace_options(config_.workspace, std::move(options.workspace));
    return invoke_runtime_coordinator(
        *this,
        [path_value = std::string(path), options = std::move(options)](
            const WorkingColorProductionCoordinator& coordinator) mutable {
            return coordinator.export_snapshot(path_value, std::move(options));
        });
}

Result<void> WorkingColorProductionRuntime::persist_workspace(
    std::string actor,
    std::string summary) {
    HOLA_TRY(ensure_document());

    WorkingColorWorkspaceBindingOptions options = config_.workspace;
    options.actor = normalize_actor(std::move(actor));
    HOLA_TRY(WorkingColorWorkspaceBridge::persist_workspace(*document_, options));
    HOLA_TRY(persist_session_state_sidecar(options));

    auto version_id = resolve_active_version_id();
    if (version_id.ok()) {
        const auto* active_version = document_->find_version(version_id.value());
        (void)document_->record_audit_event(
            version_id.value(),
            WorkingColorAuditAction::WorkspaceSynchronized,
            options.actor,
            summary.empty()
                ? "Persisted working color workspace"
                : std::move(summary),
            active_version ? active_version->fingerprint : std::string{});
    }
    return {};
}

Result<void> WorkingColorProductionRuntime::sync_workspace(
    core::LifecycleKernel& lifecycle,
    std::string actor,
    std::string summary) {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        coordinator_ = std::make_unique<WorkingColorProductionCoordinator>(
            document_,
            &lifecycle,
            config_.automation_queue);
    }

    coordinator_->attach_lifecycle(&lifecycle);
    auto session_snapshot_value = capture_persisted_session_snapshot(*this);
    if (!session_snapshot_value.ok()) {
        return session_snapshot_value.error();
    }
    auto session_state_json =
        serialize_working_color_session_state_json(session_snapshot_value.value());
    if (!session_state_json.ok()) {
        return session_state_json.error();
    }

    WorkingColorProductionSyncOptions options;
    options.workspace = config_.workspace;
    options.workspace.actor = normalize_actor(std::move(actor));
    options.session_state_json = std::move(session_state_json.value());
    const std::string effective_actor = options.workspace.actor;
    HOLA_TRY(coordinator_->sync_workspace(std::move(options)));
    HOLA_TRY(persist_working_color_session_state(
        WorkingColorWorkspaceBridge::normalize_binding_options(config_.workspace),
        session_snapshot_value.value()));

    if (!summary.empty()) {
        auto version_id = resolve_active_version_id();
        if (version_id.ok()) {
            const auto* active_version = document_->find_version(version_id.value());
            (void)document_->record_audit_event(
                version_id.value(),
                WorkingColorAuditAction::WorkspaceSynchronized,
                effective_actor,
                std::move(summary),
                active_version ? active_version->fingerprint : std::string{});
        }
    }
    return {};
}

Result<WorkingColorCapabilitySnapshot> WorkingColorProductionRuntime::capture_state(
    bool include_session,
    bool include_diagnostics) const {
    HOLA_TRY(ensure_document());

    const auto* active_version = document_->active_version();
    if (active_version == nullptr) {
        return Status::not_found(
            "Working color document has no active version",
            kWorkingColorCapabilityDomain);
    }

    WorkingColorCapabilitySnapshot snapshot;
    snapshot.document_id = document_->id();
    snapshot.active_version_id = active_version->id;
    snapshot.document_ref = document_->to_ref();
    auto active_version_ref = document_->active_version_ref();
    if (active_version_ref.ok()) {
        snapshot.active_version_ref = active_version_ref.value();
    }
    snapshot.active_layout = diagnose_working_color_layout(active_version->graph);
    snapshot.active_layout_snapshot = make_layout_snapshot(
        WorkingColorLayoutSubjectKind::Version,
        active_version->id,
        {},
        active_version->fingerprint,
        active_version->graph);
    auto active_execution_plan = compile_working_color_graph(active_version->graph);
    if (active_execution_plan.ok()) {
        snapshot.active_execution_plan = std::move(active_execution_plan.value());
    }
    auto active_bridge_manifest = document_->build_bridge_manifest(active_version->id);
    if (active_bridge_manifest.ok()) {
        snapshot.active_bridge_manifest = std::move(active_bridge_manifest.value());
        apply_capability_bridge_summary(snapshot.active_bridge_manifest.value(), snapshot);
    } else {
        WorkingColorBridgeManifest manifest;
        manifest.version_id = active_version->id;
        manifest.status = active_bridge_manifest.error();
        snapshot.active_bridge_manifest = std::move(manifest);
    }
    snapshot.active_reference_semantics =
        effective_working_color_reference_semantics(active_version->graph);
    snapshot.audit_count = static_cast<i64>(document_->audit_log().size());
    snapshot.recovery_point_count = static_cast<i64>(document_->recovery_points().size());
    snapshot.captured_at_us = capability_now_us();
    snapshot.automation_queue_attached = automation_queue() != nullptr;
    snapshot.lifecycle_attached = coordinator_ != nullptr && coordinator_->lifecycle() != nullptr;

    auto governance = document_->governance_report(active_version->id);
    if (governance.ok()) {
        snapshot.publish_ready = governance.value().publish_ready;
        snapshot.active_governance_status =
            capability_governance_status_message(governance.value());
        snapshot.unresolved_bridge_count =
            count_unresolved_capability_bindings(governance.value().bridge_manifest);
        snapshot.active_bridge_manifest_resolved =
            governance.value().bridge_manifest_resolved;
        snapshot.active_bridge_contracts_valid =
            governance.value().bridge_contracts_valid;
        snapshot.governance = governance.value();
    } else {
        snapshot.active_governance_status = governance.error().message();
    }

    if (include_diagnostics) {
        auto diagnostics = document_->diagnose_version(active_version->id);
        if (!diagnostics.ok()) {
            return diagnostics.error();
        }
        snapshot.diagnostics = diagnostics.value();
    }

    if (include_session && session() != nullptr) {
        auto session_snapshot_value = session()->snapshot();
        if (!session_snapshot_value.ok()) {
            return session_snapshot_value.error();
        }
        snapshot.session = session_snapshot_value.value();
        snapshot.session_layout_snapshot = make_layout_snapshot(
            WorkingColorLayoutSubjectKind::Session,
            session_snapshot_value.value().base_version_id,
            session_snapshot_value.value().session_id,
            snapshot.session->fingerprint,
            snapshot.session->graph);
        auto session_execution_plan =
            compile_working_color_graph(session_snapshot_value.value().graph);
        if (session_execution_plan.ok()) {
            snapshot.session_execution_plan =
                std::move(session_execution_plan.value());
        }
        auto session_bridge_manifest = session()->build_bridge_manifest();
        if (session_bridge_manifest.ok()) {
            snapshot.session_bridge_manifest = std::move(session_bridge_manifest.value());
        } else {
            WorkingColorBridgeManifest manifest;
            manifest.version_id = session_snapshot_value.value().base_version_id;
            manifest.status = session_bridge_manifest.error();
            snapshot.session_bridge_manifest = std::move(manifest);
        }
    }

    auto descriptor = WorkingColorWorkspaceBridge::describe_document(*document_, config_.workspace);
    if (descriptor.ok()) {
        snapshot.workspace = descriptor.value();
    }

    if (coordinator_) {
        snapshot.audit_summary = coordinator_->audit_summary();
        snapshot.background_tasks = coordinator_->automation_bridge().tasks();
        snapshot.session_records = coordinator_->session_records();
        snapshot.session_layout_snapshots = coordinator_->session_layout_snapshots();
        apply_capability_session_summary(snapshot.session_records, snapshot);
        auto diagnostics = coordinator_->diagnostic_records();
        if (diagnostics.ok()) {
            snapshot.diagnostic_records = diagnostics.value();
            snapshot.diagnostic_error_count =
                count_capability_diagnostic_errors(diagnostics.value());
        }
        snapshot.pending_task_count = static_cast<i32>(std::count_if(
            snapshot.background_tasks.begin(),
            snapshot.background_tasks.end(),
            [](const WorkingColorBackgroundTask& task) {
                return task.state == WorkingColorBackgroundTaskState::Pending ||
                       task.state == WorkingColorBackgroundTaskState::Running;
            }));
        snapshot.failed_task_count = count_capability_tasks(
            snapshot.background_tasks,
            WorkingColorBackgroundTaskState::Failed);
        snapshot.completed_task_count = count_capability_tasks(
            snapshot.background_tasks,
            WorkingColorBackgroundTaskState::Completed);
        snapshot.cancelled_task_count = count_capability_tasks(
            snapshot.background_tasks,
            WorkingColorBackgroundTaskState::Cancelled);
    }

    auto production_state = capture_runtime_production_snapshot(*this, config_.workspace);
    if (production_state.ok()) {
        apply_production_snapshot_to_capability(production_state.value(), snapshot);
    } else if (coordinator_) {
        snapshot.version_records = coordinator_->version_records();
        snapshot.recovery_records = coordinator_->recovery_records();
        snapshot.task_records = coordinator_->task_records();
    } else {
        apply_document_record_fallback(*this, snapshot);
    }
    snapshot.health = evaluate_working_color_capability_health(snapshot);
    return snapshot;
}

Result<void> WorkingColorProductionRuntime::ensure_document() const {
    if (!document_) {
        return Status::failed_precondition(
            "Working color production runtime is detached from a document",
            kWorkingColorCapabilityDomain);
    }
    return {};
}

Result<WorkingColorVersionId> WorkingColorProductionRuntime::resolve_active_version_id() const {
    HOLA_TRY(ensure_document());
    const auto* active_version = document_->active_version();
    if (active_version == nullptr) {
        return Status::not_found(
            "Working color document has no active version",
            kWorkingColorCapabilityDomain);
    }
    return active_version->id;
}

Result<WorkingColorProductionCoordinator*> WorkingColorProductionRuntime::require_coordinator() {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Working color production runtime is detached from a production coordinator",
            kWorkingColorCapabilityDomain);
    }
    return coordinator_.get();
}

Result<const WorkingColorProductionCoordinator*>
WorkingColorProductionRuntime::require_coordinator() const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Working color production runtime is detached from a production coordinator",
            kWorkingColorCapabilityDomain);
    }
    return coordinator_.get();
}

Result<WorkingColorWorkflowSession*> WorkingColorProductionRuntime::require_session() {
    auto* open_session = session();
    if (open_session == nullptr) {
        return Status::failed_precondition(
            "Working color production runtime has no open session",
            kWorkingColorCapabilityDomain);
    }
    return open_session;
}

Result<const WorkingColorWorkflowSession*> WorkingColorProductionRuntime::require_session() const {
    const auto* open_session = session();
    if (open_session == nullptr) {
        return Status::failed_precondition(
            "Working color production runtime has no open session",
            kWorkingColorCapabilityDomain);
    }
    return open_session;
}

Result<void> WorkingColorProductionRuntime::persist_session_state_sidecar(
    WorkingColorWorkspaceBindingOptions workspace) const {
    auto session_snapshot_value = capture_persisted_session_snapshot(*this);
    if (!session_snapshot_value.ok()) {
        return session_snapshot_value.error();
    }
    HOLA_TRY(persist_working_color_session_state(
        WorkingColorWorkspaceBridge::normalize_binding_options(std::move(workspace)),
        session_snapshot_value.value()));
    return sync_working_color_session_restore_metadata(
        *this,
        session_snapshot_value.value());
}

Result<void> WorkingColorProductionRuntime::sync_runtime_state(std::string actor) {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        coordinator_ = std::make_unique<WorkingColorProductionCoordinator>(
            document_,
            nullptr,
            config_.automation_queue);
    }

    auto session_snapshot_value = capture_persisted_session_snapshot(*this);
    if (!session_snapshot_value.ok()) {
        return session_snapshot_value.error();
    }
    auto session_state_json =
        serialize_working_color_session_state_json(session_snapshot_value.value());
    if (!session_state_json.ok()) {
        return session_state_json.error();
    }

    WorkingColorProductionSyncOptions options;
    options.workspace = config_.workspace;
    options.workspace.actor = normalize_actor(std::move(actor));
    options.session_state_json = std::move(session_state_json.value());
    HOLA_TRY(coordinator_->sync_workspace(std::move(options)));
    return persist_working_color_session_state(
        WorkingColorWorkspaceBridge::normalize_binding_options(config_.workspace),
        session_snapshot_value.value());
}

Result<void> WorkingColorProductionRuntime::apply_config(
    std::string actor,
    bool audit) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));
    if (config_.lifecycle_route.is_bound()) {
        HOLA_TRY(config_.lifecycle_route.validate());
    }

    if (audit) {
        HOLA_TRY(document_->update_governance_rules(
            config_.governance,
            actor,
            "Configured working color governance rules"));
        HOLA_TRY(document_->bind_lifecycle_route(
            config_.lifecycle_route,
            actor,
            "Configured working color lifecycle route"));
    } else {
        document_->set_governance_rules(config_.governance);
        document_->set_lifecycle_route(config_.lifecycle_route);
    }

    if (!coordinator_) {
        coordinator_ = std::make_unique<WorkingColorProductionCoordinator>(
            document_,
            nullptr,
            config_.automation_queue);
    } else {
        coordinator_->attach_queue(config_.automation_queue);
    }
    return sync_runtime_state(actor);
}

void register_working_color_capability_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_working_color_production_types();
        register_named_type<WorkingColorCapabilityConfig>(
            "hola.color.WorkingColorCapabilityConfig");
        register_named_type<WorkingColorCapabilityBlocker>(
            "hola.color.WorkingColorCapabilityBlocker");
        register_named_type<WorkingColorCapabilityHealth>(
            "hola.color.WorkingColorCapabilityHealth");
        register_named_type<WorkingColorCapabilitySnapshot>(
            "hola.color.WorkingColorCapabilitySnapshot");
        register_named_type<WorkingColorProductionRuntime>(
            "hola.color.WorkingColorProductionRuntime");
    });
}

} // namespace hola::color
