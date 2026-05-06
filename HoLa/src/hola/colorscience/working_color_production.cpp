#include "hola/colorscience/working_color_production.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"
#include "hola/core/type_meta.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <mutex>
#include <shared_mutex>
#include <utility>

namespace hola::color {

namespace {

constexpr char kWorkingColorProductionDomain[] = "working_color_production";

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Best-effort type metadata registration.
    }
}

i64 now_us() {
    using namespace std::chrono;
    return duration_cast<microseconds>(
        system_clock::now().time_since_epoch()).count();
}

bool is_blank_text(std::string_view text) {
    for (const unsigned char ch : text) {
        if (!std::isspace(ch)) {
            return false;
        }
    }
    return true;
}

std::string normalize_actor(std::string actor) {
    return actor.empty() ? "system" : actor;
}

bool is_zero_semantic_version(const SemanticVersion& version) {
    return version.major == 0 &&
           version.minor == 0 &&
           version.patch == 0;
}

bool has_reference_semantics_payload(const WorkingColorReferenceSemantics& semantics) {
    return semantics.scene.source != WorkingColorReferenceSource::Unknown ||
           semantics.display.source != WorkingColorReferenceSource::Unknown;
}

std::string normalize_workspace_summary_path(std::string_view path_value) {
    if (path_value.empty() || path_value.find("://") != std::string_view::npos) {
        return std::string(path_value);
    }
    return path::normalize(path_value);
}

void write_reference_semantics_summary(JsonWriter& writer,
                                       const WorkingColorReferenceSemantics& semantics);
Result<WorkingColorReferenceSemantics> read_reference_semantics_summary(JsonReader& reader);
void write_workspace_summary(JsonWriter& writer,
                             const WorkingColorWorkspaceDescriptor& descriptor);
Result<WorkingColorWorkspaceDescriptor> read_workspace_summary(JsonReader& reader);
const WorkingColorVersionRecord* find_active_version_record(
    const WorkingColorProductionSnapshot& snapshot);
const WorkingColorDiagnosticRecord* find_active_version_diagnostic_record(
    const WorkingColorProductionSnapshot& snapshot);
bool has_layout_snapshot_payload(const WorkingColorLayoutSnapshot& snapshot);
void write_layout_snapshot(JsonWriter& writer, const WorkingColorLayoutSnapshot& snapshot);
i32 count_non_task_diagnostic_errors(
    const std::vector<WorkingColorDiagnosticRecord>& diagnostics);

template <typename T>
void merge_defaulted_value(T& target, const T& source, const T& default_value) {
    if (target == default_value && source != default_value) {
        target = source;
    }
}

template <typename Id>
void merge_nil_id(Id& target, const Id& source) {
    if (target.is_nil() && !source.is_nil()) {
        target = source;
    }
}

void merge_workspace_reference_semantics(
    WorkingColorReferenceSemantics& target,
    const WorkingColorReferenceSemantics& source) {
    if (target.scene.source == WorkingColorReferenceSource::Unknown &&
        source.scene.source != WorkingColorReferenceSource::Unknown) {
        target.scene = source.scene;
    }
    if (target.display.source == WorkingColorReferenceSource::Unknown &&
        source.display.source != WorkingColorReferenceSource::Unknown) {
        target.display = source.display;
    }
    if (is_zero_semantic_version(target.schema_version) &&
        !is_zero_semantic_version(source.schema_version)) {
        target.schema_version = source.schema_version;
    }
}

void merge_workspace_descriptor_defaults(
    WorkingColorWorkspaceDescriptor& target,
    const WorkingColorWorkspaceDescriptor& source) {
    const WorkingColorWorkspaceDescriptor defaults;

    merge_nil_id(target.document_id, source.document_id);
    merge_nil_id(target.active_version_id, source.active_version_id);
    merge_defaulted_value(target.schema_version, source.schema_version, defaults.schema_version);
    merge_workspace_reference_semantics(
        target.active_reference_semantics,
        source.active_reference_semantics);
    merge_nil_id(target.project_id, source.project_id);
    merge_nil_id(target.timeline_id, source.timeline_id);
    merge_nil_id(target.history_id, source.history_id);
    merge_nil_id(target.delivery_id, source.delivery_id);
    merge_defaulted_value(target.binding_key, source.binding_key, defaults.binding_key);
    if (target.display_name.empty() && !source.display_name.empty()) {
        target.display_name = source.display_name;
    }
    if (target.primary_path.empty() && !source.primary_path.empty()) {
        target.primary_path = source.primary_path;
    }
    if (target.recovery_path.empty() && !source.recovery_path.empty()) {
        target.recovery_path = source.recovery_path;
    }
    merge_defaulted_value(target.module, source.module, defaults.module);
    merge_defaulted_value(target.surface, source.surface, defaults.surface);
    merge_defaulted_value(target.kind, source.kind, defaults.kind);
    merge_defaulted_value(target.actor, source.actor, defaults.actor);
    if (target.active_fingerprint.empty() && !source.active_fingerprint.empty()) {
        target.active_fingerprint = source.active_fingerprint;
    }
    if (target.version_count == 0 && source.version_count != 0) {
        target.version_count = source.version_count;
    }
    if (target.audit_count == 0 && source.audit_count != 0) {
        target.audit_count = source.audit_count;
    }
    if (target.recovery_point_count == 0 && source.recovery_point_count != 0) {
        target.recovery_point_count = source.recovery_point_count;
    }
    if (target.active_updated_at_us == 0 && source.active_updated_at_us != 0) {
        target.active_updated_at_us = source.active_updated_at_us;
    }
    if (target.session_count == 0 && source.session_count != 0) {
        target.session_count = source.session_count;
    }
    if (target.dirty_session_count == 0 && source.dirty_session_count != 0) {
        target.dirty_session_count = source.dirty_session_count;
    }
    if (target.recoverable_session_count == 0 &&
        source.recoverable_session_count != 0) {
        target.recoverable_session_count = source.recoverable_session_count;
    }
    if (target.pending_task_count == 0 && source.pending_task_count != 0) {
        target.pending_task_count = source.pending_task_count;
    }
    if (target.failed_task_count == 0 && source.failed_task_count != 0) {
        target.failed_task_count = source.failed_task_count;
    }
    if (target.completed_task_count == 0 && source.completed_task_count != 0) {
        target.completed_task_count = source.completed_task_count;
    }
    if (target.cancelled_task_count == 0 && source.cancelled_task_count != 0) {
        target.cancelled_task_count = source.cancelled_task_count;
    }
    if (target.diagnostic_error_count == 0 && source.diagnostic_error_count != 0) {
        target.diagnostic_error_count = source.diagnostic_error_count;
    }
    if (target.unresolved_bridge_count == 0 && source.unresolved_bridge_count != 0) {
        target.unresolved_bridge_count = source.unresolved_bridge_count;
    }
    if (target.layout_explicit_node_count == 0 &&
        source.layout_explicit_node_count != 0) {
        target.layout_explicit_node_count = source.layout_explicit_node_count;
    }
    if (target.layout_auto_candidate_count == 0 &&
        source.layout_auto_candidate_count != 0) {
        target.layout_auto_candidate_count = source.layout_auto_candidate_count;
    }
    if (target.layout_duplicate_slot_count == 0 &&
        source.layout_duplicate_slot_count != 0) {
        target.layout_duplicate_slot_count = source.layout_duplicate_slot_count;
    }
    if (target.layout_overlap_count == 0 && source.layout_overlap_count != 0) {
        target.layout_overlap_count = source.layout_overlap_count;
    }
    if (target.layout_backflow_edge_count == 0 &&
        source.layout_backflow_edge_count != 0) {
        target.layout_backflow_edge_count = source.layout_backflow_edge_count;
    }
    if (target.layout_undersized_node_count == 0 &&
        source.layout_undersized_node_count != 0) {
        target.layout_undersized_node_count = source.layout_undersized_node_count;
    }
    if (target.active_governance_status.empty() &&
        !source.active_governance_status.empty()) {
        target.active_governance_status = source.active_governance_status;
    }
    if (target.modified == defaults.modified && source.modified != defaults.modified) {
        target.modified = source.modified;
    }
    if (target.restore_on_launch == defaults.restore_on_launch &&
        source.restore_on_launch != defaults.restore_on_launch) {
        target.restore_on_launch = source.restore_on_launch;
    }
    if (target.write_primary_copy == defaults.write_primary_copy &&
        source.write_primary_copy != defaults.write_primary_copy) {
        target.write_primary_copy = source.write_primary_copy;
    }
    if (target.write_recovery_copy == defaults.write_recovery_copy &&
        source.write_recovery_copy != defaults.write_recovery_copy) {
        target.write_recovery_copy = source.write_recovery_copy;
    }
    if (target.lifecycle_bound == defaults.lifecycle_bound &&
        source.lifecycle_bound != defaults.lifecycle_bound) {
        target.lifecycle_bound = source.lifecycle_bound;
    }
    if (target.publish_ready == defaults.publish_ready &&
        source.publish_ready != defaults.publish_ready) {
        target.publish_ready = source.publish_ready;
    }
    if (target.active_bridge_manifest_resolved ==
            defaults.active_bridge_manifest_resolved &&
        source.active_bridge_manifest_resolved !=
            defaults.active_bridge_manifest_resolved) {
        target.active_bridge_manifest_resolved = source.active_bridge_manifest_resolved;
    }
    if (target.active_bridge_contracts_valid ==
            defaults.active_bridge_contracts_valid &&
        source.active_bridge_contracts_valid !=
            defaults.active_bridge_contracts_valid) {
        target.active_bridge_contracts_valid = source.active_bridge_contracts_valid;
    }
    if (target.has_recovery_points == defaults.has_recovery_points &&
        source.has_recovery_points != defaults.has_recovery_points) {
        target.has_recovery_points = source.has_recovery_points;
    }
    if (target.layout_requires_reflow == defaults.layout_requires_reflow &&
        source.layout_requires_reflow != defaults.layout_requires_reflow) {
        target.layout_requires_reflow = source.layout_requires_reflow;
    }
}

void synchronize_version_record_reference_semantics(WorkingColorVersionRecord& record) {
    if (record.reference_semantics.scene.source == WorkingColorReferenceSource::Unknown) {
        record.reference_semantics.scene = record.scene;
    }
    if (record.reference_semantics.display.source == WorkingColorReferenceSource::Unknown) {
        record.reference_semantics.display = record.display;
    }
    if (is_zero_semantic_version(record.reference_semantics.schema_version) &&
        has_reference_semantics_payload(record.reference_semantics)) {
        record.reference_semantics.schema_version = SemanticVersion{1, 0, 0};
    }

    record.scene = record.reference_semantics.scene;
    record.display = record.reference_semantics.display;
}

void synchronize_snapshot_reference_semantics(WorkingColorProductionSnapshot& snapshot) {
    for (auto& version : snapshot.versions) {
        synchronize_version_record_reference_semantics(version);
    }

    const auto active_it = std::find_if(
        snapshot.versions.begin(),
        snapshot.versions.end(),
        [&snapshot](const WorkingColorVersionRecord& version) {
            return version.version_id == snapshot.active_version_id;
        });
    if (active_it != snapshot.versions.end()) {
        if (snapshot.active_reference_semantics.scene.source ==
            WorkingColorReferenceSource::Unknown) {
            snapshot.active_reference_semantics.scene = active_it->reference_semantics.scene;
        }
        if (snapshot.active_reference_semantics.display.source ==
            WorkingColorReferenceSource::Unknown) {
            snapshot.active_reference_semantics.display =
                active_it->reference_semantics.display;
        }
    }
    if (is_zero_semantic_version(snapshot.active_reference_semantics.schema_version) &&
        has_reference_semantics_payload(snapshot.active_reference_semantics)) {
        snapshot.active_reference_semantics.schema_version = SemanticVersion{1, 0, 0};
    }
}

void synchronize_snapshot_workspace(WorkingColorProductionSnapshot& snapshot) {
    const auto* active_version = find_active_version_record(snapshot);
    const auto* active_diagnostic = find_active_version_diagnostic_record(snapshot);
    if (snapshot.workspace.document_id.is_nil()) {
        snapshot.workspace.document_id = snapshot.document_id;
    }
    if (snapshot.workspace.active_version_id.is_nil()) {
        snapshot.workspace.active_version_id = snapshot.active_version_id;
    }
    if (snapshot.workspace.version_count == 0 && !snapshot.versions.empty()) {
        snapshot.workspace.version_count = static_cast<i64>(snapshot.versions.size());
    }
    if (snapshot.workspace.audit_count == 0) {
        snapshot.workspace.audit_count = snapshot.audit_count;
    }
    if (snapshot.workspace.recovery_point_count == 0) {
        snapshot.workspace.recovery_point_count = snapshot.recovery_point_count;
    }
    if (!snapshot.sessions.empty()) {
        snapshot.workspace.session_count = static_cast<i32>(snapshot.sessions.size());
        snapshot.workspace.dirty_session_count = snapshot.dirty_session_count;
        snapshot.workspace.recoverable_session_count =
            snapshot.recoverable_session_count;
    } else {
        if (snapshot.workspace.session_count == 0) {
            snapshot.workspace.session_count = static_cast<i32>(snapshot.sessions.size());
        }
        if (snapshot.workspace.dirty_session_count == 0) {
            snapshot.workspace.dirty_session_count = snapshot.dirty_session_count;
        }
        if (snapshot.workspace.recoverable_session_count == 0) {
            snapshot.workspace.recoverable_session_count =
                snapshot.recoverable_session_count;
        }
    }
    if (!snapshot.tasks.empty()) {
        snapshot.workspace.pending_task_count = snapshot.pending_task_count;
        snapshot.workspace.failed_task_count = snapshot.failed_task_count;
        snapshot.workspace.completed_task_count = snapshot.completed_task_count;
        snapshot.workspace.cancelled_task_count = snapshot.cancelled_task_count;
    } else {
        if (snapshot.workspace.pending_task_count == 0) {
            snapshot.workspace.pending_task_count = snapshot.pending_task_count;
        }
        if (snapshot.workspace.failed_task_count == 0) {
            snapshot.workspace.failed_task_count = snapshot.failed_task_count;
        }
        if (snapshot.workspace.completed_task_count == 0) {
            snapshot.workspace.completed_task_count = snapshot.completed_task_count;
        }
        if (snapshot.workspace.cancelled_task_count == 0) {
            snapshot.workspace.cancelled_task_count = snapshot.cancelled_task_count;
        }
    }
    if (snapshot.workspace.diagnostic_error_count == 0) {
        snapshot.workspace.diagnostic_error_count = snapshot.diagnostic_error_count;
    }
    if (snapshot.workspace.unresolved_bridge_count == 0) {
        snapshot.workspace.unresolved_bridge_count = snapshot.unresolved_bridge_count;
    }
    if (!snapshot.workspace.has_recovery_points) {
        snapshot.workspace.has_recovery_points = snapshot.recovery_point_count > 0;
    }
    if (active_version != nullptr) {
        if (snapshot.workspace.active_updated_at_us == 0) {
            snapshot.workspace.active_updated_at_us = active_version->updated_at_us;
        }
        if (snapshot.workspace.active_fingerprint.empty()) {
            snapshot.workspace.active_fingerprint = active_version->fingerprint;
        }
        snapshot.workspace.publish_ready = active_version->publish_ready;
        snapshot.workspace.active_bridge_contracts_valid =
            active_version->bridge_contracts_valid;
        snapshot.workspace.active_bridge_manifest_resolved =
            active_version->bridge_manifest_resolved &&
            snapshot.workspace.active_bridge_contracts_valid;
    } else {
        snapshot.workspace.publish_ready = snapshot.active_publish_ready;
        snapshot.workspace.active_bridge_contracts_valid =
            snapshot.active_bridge_contracts_valid;
        snapshot.workspace.active_bridge_manifest_resolved =
            snapshot.active_bridge_manifest_resolved &&
            snapshot.workspace.active_bridge_contracts_valid;
    }
    if (snapshot.workspace.active_governance_status.empty()) {
        if (!snapshot.active_governance_status.empty()) {
            snapshot.workspace.active_governance_status =
                snapshot.active_governance_status;
        } else if (active_diagnostic != nullptr &&
                   !active_diagnostic->status_message.empty()) {
            snapshot.workspace.active_governance_status =
                active_diagnostic->status_message;
        }
    }
    if (has_layout_snapshot_payload(snapshot.active_layout)) {
        snapshot.workspace.layout_explicit_node_count =
            snapshot.active_layout.diagnostics.explicitly_positioned_nodes;
        snapshot.workspace.layout_auto_candidate_count =
            snapshot.active_layout.diagnostics.auto_layout_candidates;
        snapshot.workspace.layout_duplicate_slot_count =
            snapshot.active_layout.diagnostics.duplicate_grid_slots;
        snapshot.workspace.layout_overlap_count =
            snapshot.active_layout.diagnostics.overlapping_node_pairs;
        snapshot.workspace.layout_backflow_edge_count =
            snapshot.active_layout.diagnostics.backflow_edges;
        snapshot.workspace.layout_undersized_node_count =
            snapshot.active_layout.diagnostics.undersized_nodes;
        snapshot.workspace.layout_requires_reflow =
            snapshot.active_layout.diagnostics.requires_reflow;
        if (snapshot.workspace.active_fingerprint.empty()) {
            snapshot.workspace.active_fingerprint = snapshot.active_layout.fingerprint;
        }
    }

    WorkingColorWorkspaceBindingOptions binding;
    binding.binding_key = snapshot.workspace.binding_key;
    binding.display_name = snapshot.workspace.display_name;
    binding.primary_path = snapshot.workspace.primary_path;
    binding.recovery_path = snapshot.workspace.recovery_path;
    binding.module = snapshot.workspace.module;
    binding.surface = snapshot.workspace.surface;
    binding.kind = snapshot.workspace.kind;
    binding.actor = snapshot.workspace.actor;
    binding.modified = snapshot.workspace.modified;
    binding.restore_on_launch = snapshot.workspace.restore_on_launch;
    binding.write_primary_copy = snapshot.workspace.write_primary_copy;
    binding.write_recovery_copy = snapshot.workspace.write_recovery_copy;
    binding = WorkingColorWorkspaceBridge::normalize_binding_options(std::move(binding));
    snapshot.workspace.binding_key = std::move(binding.binding_key);
    snapshot.workspace.display_name = std::move(binding.display_name);
    snapshot.workspace.primary_path = std::move(binding.primary_path);
    snapshot.workspace.recovery_path = std::move(binding.recovery_path);
    snapshot.workspace.module = std::move(binding.module);
    snapshot.workspace.surface = std::move(binding.surface);
    snapshot.workspace.kind = std::move(binding.kind);
    snapshot.workspace.actor = std::move(binding.actor);
    snapshot.workspace.modified = binding.modified;
    snapshot.workspace.restore_on_launch = binding.restore_on_launch;
    snapshot.workspace.write_primary_copy = binding.write_primary_copy;
    snapshot.workspace.write_recovery_copy = binding.write_recovery_copy;
    snapshot.workspace.modified =
        snapshot.workspace.modified || snapshot.workspace.dirty_session_count > 0;

    if (snapshot.workspace.active_reference_semantics.scene.source ==
        WorkingColorReferenceSource::Unknown) {
        snapshot.workspace.active_reference_semantics.scene =
            snapshot.active_reference_semantics.scene;
    }
    if (snapshot.workspace.active_reference_semantics.display.source ==
        WorkingColorReferenceSource::Unknown) {
        snapshot.workspace.active_reference_semantics.display =
            snapshot.active_reference_semantics.display;
    }
    if (is_zero_semantic_version(snapshot.workspace.active_reference_semantics.schema_version) &&
        has_reference_semantics_payload(snapshot.workspace.active_reference_semantics)) {
        snapshot.workspace.active_reference_semantics.schema_version =
            SemanticVersion{1, 0, 0};
    }
    snapshot.workspace.active_bridge_manifest_resolved =
        snapshot.workspace.active_bridge_manifest_resolved &&
        snapshot.workspace.active_bridge_contracts_valid;
}

bool has_persistable_target(const WorkingColorWorkspaceBindingOptions& options) {
    return (options.write_primary_copy && !options.primary_path.empty()) ||
           (options.write_recovery_copy && !options.recovery_path.empty());
}

Result<void> ensure_parent_directory(std::string_view file_path) {
    if (file_path.empty()) {
        return {};
    }
    const std::string normalized = path::normalize(file_path);
    const std::string parent_dir(path::parent(normalized));
    if (parent_dir.empty()) {
        return {};
    }
    return path::create_directories(parent_dir);
}

WorkingColorProductionSyncOptions apply_actor(WorkingColorProductionSyncOptions options,
                                              std::string_view actor) {
    if (!actor.empty()) {
        options.workspace.actor = std::string(actor);
    } else if (options.workspace.actor.empty()) {
        options.workspace.actor = "system";
    }
    options.workspace = WorkingColorWorkspaceBridge::normalize_binding_options(
        std::move(options.workspace));
    return options;
}

std::string typed_id_to_string(const WorkingColorNodeId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

std::string reference_mode_name(WorkingColorReferenceMode mode) {
    switch (mode) {
    case WorkingColorReferenceMode::Auto:
        return "auto";
    case WorkingColorReferenceMode::Explicit:
        return "explicit";
    }
    return "auto";
}

std::string reference_source_name(WorkingColorReferenceSource source) {
    switch (source) {
    case WorkingColorReferenceSource::Unknown:
        return "unknown";
    case WorkingColorReferenceSource::InputEndpoint:
        return "input_endpoint";
    case WorkingColorReferenceSource::ColorTransform:
        return "color_transform";
    case WorkingColorReferenceSource::DisplayTransform:
        return "display_transform";
    case WorkingColorReferenceSource::OutputEndpoint:
        return "output_endpoint";
    }
    return "unknown";
}

std::string color_space_name(ColorSpace color_space) {
    switch (color_space) {
    case ColorSpace::None:
        return "none";
    case ColorSpace::Linear:
        return "linear";
    case ColorSpace::sRGB:
        return "srgb";
    case ColorSpace::Rec709:
        return "rec709";
    case ColorSpace::Rec2020:
        return "rec2020";
    case ColorSpace::ACEScg:
        return "acescg";
    case ColorSpace::ACES2065_1:
        return "aces2065_1";
    case ColorSpace::DCI_P3:
        return "dci_p3";
    case ColorSpace::Log_C:
        return "log_c";
    case ColorSpace::S_Log3:
        return "s_log3";
    case ColorSpace::V_Log:
        return "v_log";
    case ColorSpace::Custom:
        return "custom";
    case ColorSpace::Count:
        break;
    }
    return "none";
}

std::string transfer_function_name(TransferFunction transfer) {
    switch (transfer) {
    case TransferFunction::None:
        return "none";
    case TransferFunction::Linear:
        return "linear";
    case TransferFunction::sRGB:
        return "srgb";
    case TransferFunction::Gamma22:
        return "gamma22";
    case TransferFunction::Gamma26:
        return "gamma26";
    case TransferFunction::PQ:
        return "pq";
    case TransferFunction::HLG:
        return "hlg";
    case TransferFunction::Log:
        return "log";
    case TransferFunction::Count:
        break;
    }
    return "none";
}

void write_reference_semantics_session_facts(
    core::LifecycleKernel& lifecycle_kernel,
    std::string_view prefix,
    const WorkingColorReferenceSemantics& semantics) {
    const std::string fact_prefix = std::string(prefix) + ".active_reference_semantics";
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".schema_version",
        semantics.schema_version.to_string());

    lifecycle_kernel.set_session_fact(
        fact_prefix + ".scene.mode",
        reference_mode_name(semantics.scene.mode));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".scene.source",
        reference_source_name(semantics.scene.source));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".scene.source_node",
        typed_id_to_string(semantics.scene.source_node));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".scene.color_space",
        color_space_name(semantics.scene.color_space));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".scene.transfer",
        transfer_function_name(semantics.scene.transfer));

    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.mode",
        reference_mode_name(semantics.display.mode));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.source",
        reference_source_name(semantics.display.source));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.source_node",
        typed_id_to_string(semantics.display.source_node));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.profile_name",
        semantics.display.profile_name);
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.color_space",
        color_space_name(semantics.display.color_space));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.transfer",
        transfer_function_name(semantics.display.transfer));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.peak_luminance",
        std::to_string(semantics.display.peak_luminance));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.min_luminance",
        std::to_string(semantics.display.min_luminance));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.white_point_x",
        std::to_string(semantics.display.white_point_x));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.white_point_y",
        std::to_string(semantics.display.white_point_y));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".display.is_hdr",
        semantics.display.is_hdr ? "true" : "false");
}

void write_audit_summary_session_facts(
    core::LifecycleKernel& lifecycle_kernel,
    std::string_view prefix,
    const WorkingColorAuditSummary& summary) {
    const std::string fact_prefix = std::string(prefix) + ".audit_summary";
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".event_count",
        std::to_string(summary.event_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".last_timestamp_us",
        std::to_string(summary.last_timestamp_us));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".last_action",
        std::to_string(static_cast<i64>(summary.last_action)));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".last_version_id",
        summary.last_version_id.to_string());
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".last_actor",
        summary.last_actor);
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".layout_update_count",
        std::to_string(summary.layout_update_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".queued_task_count",
        std::to_string(summary.queued_task_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".completed_task_count",
        std::to_string(summary.completed_task_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".failed_task_count",
        std::to_string(summary.failed_task_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".batch_render_count",
        std::to_string(summary.batch_render_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".recovery_created_count",
        std::to_string(summary.recovery_created_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".recovery_restored_count",
        std::to_string(summary.recovery_restored_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".publish_count",
        std::to_string(summary.publish_count));
    lifecycle_kernel.set_session_fact(
        fact_prefix + ".workspace_sync_count",
        std::to_string(summary.workspace_sync_count));
}

struct WorkingColorLayoutAggregateSummary {
    i32 count = 0;
    i32 reflow_count = 0;
    i32 explicit_node_count = 0;
    i32 auto_candidate_count = 0;
    i32 duplicate_slot_count = 0;
    i32 overlap_count = 0;
    i32 backflow_edge_count = 0;
    i32 undersized_node_count = 0;
};

WorkingColorLayoutAggregateSummary summarize_layout_snapshots(
    const std::vector<WorkingColorLayoutSnapshot>& snapshots) {
    WorkingColorLayoutAggregateSummary summary;
    summary.count = static_cast<i32>(snapshots.size());
    for (const auto& snapshot : snapshots) {
        summary.reflow_count += snapshot.diagnostics.requires_reflow ? 1 : 0;
        summary.explicit_node_count += snapshot.diagnostics.explicitly_positioned_nodes;
        summary.auto_candidate_count += snapshot.diagnostics.auto_layout_candidates;
        summary.duplicate_slot_count += snapshot.diagnostics.duplicate_grid_slots;
        summary.overlap_count += snapshot.diagnostics.overlapping_node_pairs;
        summary.backflow_edge_count += snapshot.diagnostics.backflow_edges;
        summary.undersized_node_count += snapshot.diagnostics.undersized_nodes;
    }
    return summary;
}

Result<std::string> serialize_layout_snapshot_fact_json(
    const WorkingColorLayoutSnapshot& snapshot) {
    JsonWriter writer;
    write_layout_snapshot(writer, snapshot);
    return writer.to_string();
}

Result<std::string> serialize_layout_snapshot_collection_fact_json(
    const std::vector<WorkingColorLayoutSnapshot>& snapshots) {
    JsonWriter writer;
    writer.begin_array();
    for (const auto& snapshot : snapshots) {
        write_layout_snapshot(writer, snapshot);
    }
    writer.end_array();
    return writer.to_string();
}

Result<void> write_layout_session_facts(
    core::LifecycleKernel& lifecycle_kernel,
    std::string_view prefix,
    const WorkingColorLayoutSnapshot& active_layout,
    const std::vector<WorkingColorLayoutSnapshot>& session_layouts) {
    const std::string active_prefix = std::string(prefix) + ".active_layout";
    lifecycle_kernel.set_session_fact(
        active_prefix + ".fingerprint",
        active_layout.fingerprint);
    lifecycle_kernel.set_session_fact(
        active_prefix + ".requires_reflow",
        active_layout.diagnostics.requires_reflow ? "true" : "false");
    lifecycle_kernel.set_session_fact(
        active_prefix + ".explicit_node_count",
        std::to_string(active_layout.diagnostics.explicitly_positioned_nodes));
    lifecycle_kernel.set_session_fact(
        active_prefix + ".auto_candidate_count",
        std::to_string(active_layout.diagnostics.auto_layout_candidates));
    lifecycle_kernel.set_session_fact(
        active_prefix + ".duplicate_slot_count",
        std::to_string(active_layout.diagnostics.duplicate_grid_slots));
    lifecycle_kernel.set_session_fact(
        active_prefix + ".overlap_count",
        std::to_string(active_layout.diagnostics.overlapping_node_pairs));
    lifecycle_kernel.set_session_fact(
        active_prefix + ".backflow_edge_count",
        std::to_string(active_layout.diagnostics.backflow_edges));
    lifecycle_kernel.set_session_fact(
        active_prefix + ".undersized_node_count",
        std::to_string(active_layout.diagnostics.undersized_nodes));
    lifecycle_kernel.set_session_fact(
        active_prefix + ".node_count",
        std::to_string(active_layout.nodes.size()));
    auto active_layout_json = serialize_layout_snapshot_fact_json(active_layout);
    if (!active_layout_json.ok()) {
        return active_layout_json.error();
    }
    lifecycle_kernel.set_session_fact(
        active_prefix + ".json",
        active_layout_json.value());

    const auto session_summary = summarize_layout_snapshots(session_layouts);
    const std::string session_prefix = std::string(prefix) + ".session_layouts";
    lifecycle_kernel.set_session_fact(
        session_prefix + ".count",
        std::to_string(session_summary.count));
    lifecycle_kernel.set_session_fact(
        session_prefix + ".reflow_count",
        std::to_string(session_summary.reflow_count));
    lifecycle_kernel.set_session_fact(
        session_prefix + ".explicit_node_count",
        std::to_string(session_summary.explicit_node_count));
    lifecycle_kernel.set_session_fact(
        session_prefix + ".auto_candidate_count",
        std::to_string(session_summary.auto_candidate_count));
    lifecycle_kernel.set_session_fact(
        session_prefix + ".duplicate_slot_count",
        std::to_string(session_summary.duplicate_slot_count));
    lifecycle_kernel.set_session_fact(
        session_prefix + ".overlap_count",
        std::to_string(session_summary.overlap_count));
    lifecycle_kernel.set_session_fact(
        session_prefix + ".backflow_edge_count",
        std::to_string(session_summary.backflow_edge_count));
    lifecycle_kernel.set_session_fact(
        session_prefix + ".undersized_node_count",
        std::to_string(session_summary.undersized_node_count));
    i32 session_node_count = 0;
    for (const auto& snapshot : session_layouts) {
        session_node_count += static_cast<i32>(snapshot.nodes.size());
    }
    lifecycle_kernel.set_session_fact(
        session_prefix + ".node_count",
        std::to_string(session_node_count));
    auto session_layouts_json =
        serialize_layout_snapshot_collection_fact_json(session_layouts);
    if (!session_layouts_json.ok()) {
        return session_layouts_json.error();
    }
    lifecycle_kernel.set_session_fact(
        session_prefix + ".json",
        session_layouts_json.value());
    return {};
}

i32 count_issues(const WorkingColorValidationReport& report,
                 WorkingColorIssueSeverity severity) {
    return static_cast<i32>(std::count_if(
        report.issues.begin(),
        report.issues.end(),
        [severity](const WorkingColorIssue& issue) {
            return issue.severity == severity;
        }));
}

i32 count_unresolved_bindings(const WorkingColorBridgeManifest& manifest) {
    return static_cast<i32>(std::count_if(
        manifest.bindings.begin(),
        manifest.bindings.end(),
        [](const WorkingColorBridgeBinding& binding) {
            return !binding.resolved;
        }));
}

std::string governance_status_message(const WorkingColorGovernanceReport& report) {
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

struct ProductionSnapshotSummaryLoadState {
    bool audit_count = false;
    bool recovery_point_count = false;
    bool active_publish_ready = false;
    bool active_bridge_manifest_resolved = false;
    bool active_bridge_contracts_valid = false;
    bool unresolved_bridge_count = false;
    bool versions = false;
    bool diagnostics = false;
    bool recoveries = false;
    bool sessions = false;
    bool tasks = false;
    bool active_bridge_manifest = false;
};

const WorkingColorVersionRecord* find_active_version_record(
    const WorkingColorProductionSnapshot& snapshot) {
    const auto it = std::find_if(
        snapshot.versions.begin(),
        snapshot.versions.end(),
        [&snapshot](const WorkingColorVersionRecord& version) {
            return version.version_id == snapshot.active_version_id;
        });
    return it == snapshot.versions.end() ? nullptr : &(*it);
}

bool has_layout_snapshot_payload(const WorkingColorLayoutSnapshot& snapshot) {
    return !snapshot.version_id.is_nil() ||
           !snapshot.session_id.is_nil() ||
           !snapshot.fingerprint.empty() ||
           snapshot.diagnostics.node_count > 0 ||
           !snapshot.nodes.empty();
}

const WorkingColorLayoutSnapshot* find_active_version_layout_snapshot(
    const WorkingColorProductionSnapshot& snapshot) {
    const auto* active_version = find_active_version_record(snapshot);
    if (active_version == nullptr || !active_version->layout.has_value()) {
        return nullptr;
    }
    return &active_version->layout.value();
}

const WorkingColorDiagnosticRecord* find_active_version_diagnostic_record(
    const WorkingColorProductionSnapshot& snapshot) {
    const auto it = std::find_if(
        snapshot.diagnostics.begin(),
        snapshot.diagnostics.end(),
        [&snapshot](const WorkingColorDiagnosticRecord& diagnostic) {
            return diagnostic.subject_kind == WorkingColorDiagnosticSubjectKind::Version &&
                   diagnostic.version_id == snapshot.active_version_id;
        });
    return it == snapshot.diagnostics.end() ? nullptr : &(*it);
}

std::string infer_snapshot_governance_status(
    const WorkingColorProductionSnapshot& snapshot) {
    const auto* active_diagnostic = find_active_version_diagnostic_record(snapshot);
    if (active_diagnostic != nullptr && !active_diagnostic->status_message.empty()) {
        return active_diagnostic->status_message;
    }

    const auto* active_version = find_active_version_record(snapshot);
    if (active_version != nullptr) {
        if (active_version->publish_ready) {
            return "publish_ready";
        }
        if (!active_version->bridge_contracts_valid) {
            return "bridge_contract_invalid";
        }
        if (!active_version->bridge_manifest_resolved) {
            return "bridge_manifest_unresolved";
        }
        if (!snapshot.workspace.lifecycle_bound) {
            return "lifecycle_route_unbound";
        }
        if (active_version->layout_requires_reflow) {
            return "layout_requires_reflow";
        }
    }

    if (snapshot.active_publish_ready) {
        return "publish_ready";
    }
    if (!snapshot.active_bridge_contracts_valid) {
        return "bridge_contract_invalid";
    }
    if (!snapshot.active_bridge_manifest_resolved) {
        return "bridge_manifest_unresolved";
    }
    if (!snapshot.workspace.lifecycle_bound) {
        return "lifecycle_route_unbound";
    }
    if (snapshot.active_layout.diagnostics.requires_reflow) {
        return "layout_requires_reflow";
    }
    if ((active_diagnostic != nullptr && active_diagnostic->validation_error_count > 0) ||
        snapshot.diagnostic_error_count > 0) {
        return "validation_failed";
    }
    return "governance_blocked";
}

void normalize_snapshot_summary(
    WorkingColorProductionSnapshot& snapshot,
    const ProductionSnapshotSummaryLoadState& loaded) {
    if (loaded.sessions) {
        snapshot.dirty_session_count = static_cast<i32>(std::count_if(
            snapshot.sessions.begin(),
            snapshot.sessions.end(),
            [](const WorkingColorSessionRecord& record) {
                return record.dirty;
            }));
        snapshot.recoverable_session_count = static_cast<i32>(std::count_if(
            snapshot.sessions.begin(),
            snapshot.sessions.end(),
            [](const WorkingColorSessionRecord& record) {
                return record.recoverable;
            }));
    }

    if (loaded.tasks) {
        snapshot.pending_task_count = static_cast<i32>(std::count_if(
            snapshot.tasks.begin(),
            snapshot.tasks.end(),
            [](const WorkingColorTaskRecord& record) {
                return record.state == WorkingColorBackgroundTaskState::Pending ||
                       record.state == WorkingColorBackgroundTaskState::Running;
            }));
        snapshot.failed_task_count = static_cast<i32>(std::count_if(
            snapshot.tasks.begin(),
            snapshot.tasks.end(),
            [](const WorkingColorTaskRecord& record) {
                return record.state == WorkingColorBackgroundTaskState::Failed;
            }));
        snapshot.completed_task_count = static_cast<i32>(std::count_if(
            snapshot.tasks.begin(),
            snapshot.tasks.end(),
            [](const WorkingColorTaskRecord& record) {
                return record.state == WorkingColorBackgroundTaskState::Completed;
            }));
        snapshot.cancelled_task_count = static_cast<i32>(std::count_if(
            snapshot.tasks.begin(),
            snapshot.tasks.end(),
            [](const WorkingColorTaskRecord& record) {
                return record.state == WorkingColorBackgroundTaskState::Cancelled;
            }));
    }

    if (loaded.diagnostics) {
        snapshot.diagnostic_error_count =
            count_non_task_diagnostic_errors(snapshot.diagnostics);
    }

    if (!loaded.audit_count) {
        snapshot.audit_count = snapshot.audit_summary.event_count != 0
            ? snapshot.audit_summary.event_count
            : snapshot.workspace.audit_count;
    }

    if (loaded.recoveries) {
        snapshot.recovery_point_count = static_cast<i64>(snapshot.recoveries.size());
    } else if (!loaded.recovery_point_count) {
        snapshot.recovery_point_count = snapshot.workspace.recovery_point_count;
    }

    const auto* active_version = loaded.versions
        ? find_active_version_record(snapshot)
        : nullptr;
    const auto* active_layout = loaded.versions
        ? find_active_version_layout_snapshot(snapshot)
        : nullptr;
    if (loaded.active_bridge_manifest) {
        snapshot.active_bridge_contracts_valid =
            snapshot.active_bridge_manifest.contracts_valid;
        snapshot.active_bridge_manifest_resolved =
            snapshot.active_bridge_manifest.fully_resolved &&
            snapshot.active_bridge_contracts_valid;
        snapshot.unresolved_bridge_count =
            count_unresolved_bindings(snapshot.active_bridge_manifest);
    } else {
        if (!loaded.active_bridge_manifest_resolved) {
            snapshot.active_bridge_manifest_resolved =
                snapshot.active_bridge_manifest_resolved &&
                snapshot.active_bridge_contracts_valid;
        }
        if (!loaded.unresolved_bridge_count &&
            active_version != nullptr) {
            snapshot.unresolved_bridge_count =
                active_version->unresolved_bridge_count;
        }
    }

    if (active_version != nullptr) {
        if (!loaded.active_publish_ready) {
            snapshot.active_publish_ready = active_version->publish_ready;
        }
        if (!loaded.active_bridge_contracts_valid && !loaded.active_bridge_manifest) {
            snapshot.active_bridge_contracts_valid =
                active_version->bridge_contracts_valid;
        }
        if (!loaded.active_bridge_manifest_resolved && !loaded.active_bridge_manifest) {
            snapshot.active_bridge_manifest_resolved =
                active_version->bridge_manifest_resolved;
        }
    }
    if (!has_layout_snapshot_payload(snapshot.active_layout) &&
        active_layout != nullptr) {
        snapshot.active_layout = *active_layout;
    }
    if (snapshot.active_layout.subject_kind == WorkingColorLayoutSubjectKind::Version &&
        snapshot.active_layout.version_id.is_nil()) {
        snapshot.active_layout.version_id = snapshot.active_version_id;
    }
    if (snapshot.active_layout.fingerprint.empty()) {
        if (active_layout != nullptr && !active_layout->fingerprint.empty()) {
            snapshot.active_layout.fingerprint = active_layout->fingerprint;
        } else if (active_version != nullptr) {
            snapshot.active_layout.fingerprint = active_version->fingerprint;
        }
    }

    if (snapshot.active_governance_status.empty()) {
        snapshot.active_governance_status = infer_snapshot_governance_status(snapshot);
    }
}

core::ModuleAssemblyState module_state_for_snapshot(
    const WorkingColorProductionSnapshot& snapshot) {
    if (snapshot.failed_task_count > 0 || snapshot.diagnostic_error_count > 0) {
        return core::ModuleAssemblyState::Failed;
    }
    if (snapshot.pending_task_count > 0) {
        return core::ModuleAssemblyState::Starting;
    }
    if (snapshot.cancelled_task_count > 0) {
        return core::ModuleAssemblyState::Degraded;
    }
    if (snapshot.active_publish_ready && snapshot.active_bridge_manifest_resolved) {
        return core::ModuleAssemblyState::Ready;
    }
    if (!snapshot.versions.empty()) {
        return core::ModuleAssemblyState::Degraded;
    }
    return core::ModuleAssemblyState::Planned;
}

const char* session_state_name(WorkingColorSessionState state) {
    switch (state) {
    case WorkingColorSessionState::Clean: return "clean";
    case WorkingColorSessionState::Dirty: return "dirty";
    case WorkingColorSessionState::Diagnosed: return "diagnosed";
    case WorkingColorSessionState::Recoverable: return "recoverable";
    case WorkingColorSessionState::Failed: return "failed";
    }
    return "unknown";
}

Result<WorkingColorLayoutSubjectKind> parse_layout_subject_kind(
    i64 value,
    std::string_view field_name) {
    if (value < static_cast<i64>(WorkingColorLayoutSubjectKind::Version) ||
        value > static_cast<i64>(WorkingColorLayoutSubjectKind::Session)) {
        return Status::parse_error(
            std::string("invalid working color layout subject kind for ") +
                std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return static_cast<WorkingColorLayoutSubjectKind>(value);
}

const char* task_state_name(WorkingColorBackgroundTaskState state) {
    switch (state) {
    case WorkingColorBackgroundTaskState::Pending: return "pending";
    case WorkingColorBackgroundTaskState::Running: return "running";
    case WorkingColorBackgroundTaskState::Completed: return "completed";
    case WorkingColorBackgroundTaskState::Failed: return "failed";
    case WorkingColorBackgroundTaskState::Cancelled: return "cancelled";
    }
    return "unknown";
}

bool task_state_is_terminal(WorkingColorBackgroundTaskState state) {
    return state == WorkingColorBackgroundTaskState::Completed ||
           state == WorkingColorBackgroundTaskState::Failed ||
           state == WorkingColorBackgroundTaskState::Cancelled;
}

i32 count_non_task_diagnostic_errors(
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

Result<WorkingColorPipelineDocument> build_staged_document_from_session_snapshot(
    const WorkingColorSessionSnapshot& snapshot,
    const WorkingColorPipelineDocument& source_document,
    std::string summary);

WorkingColorTaskRecord make_task_record(const WorkingColorBackgroundTask& meta,
                                        const WorkingColorPipelineDocument* document,
                                        std::string actor,
                                        bool batch_task,
                                        const std::shared_ptr<WorkingColorBatchReport>& batch_report,
                                        const std::shared_ptr<WorkingColorDiagnosticsSnapshot>& diagnostics);

Result<WorkingColorDiagnosticRecord> make_session_diagnostic_record(
    const WorkingColorWorkflowSession& session);

} // namespace

void register_working_color_production_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_working_color_workflow_types();
        register_working_color_workspace_types();
        register_named_type<WorkingColorSessionRecord>("hola.color.WorkingColorSessionRecord");
        register_named_type<WorkingColorTaskRecord>("hola.color.WorkingColorTaskRecord");
        register_named_type<WorkingColorVersionRecord>("hola.color.WorkingColorVersionRecord");
        register_named_type<WorkingColorDiagnosticRecord>(
            "hola.color.WorkingColorDiagnosticRecord");
        register_named_type<WorkingColorRecoveryRecord>(
            "hola.color.WorkingColorRecoveryRecord");
        register_named_type<WorkingColorAuditSummary>("hola.color.WorkingColorAuditSummary");
        register_named_type<WorkingColorNodePositionRecord>(
            "hola.color.WorkingColorNodePositionRecord");
        register_named_type<WorkingColorLayoutSnapshot>(
            "hola.color.WorkingColorLayoutSnapshot");
        register_named_type<WorkingColorProductionSyncOptions>(
            "hola.color.WorkingColorProductionSyncOptions");
        register_named_type<WorkingColorProductionSnapshot>(
            "hola.color.WorkingColorProductionSnapshot");
        register_named_type<WorkingColorProductionCoordinator>(
            "hola.color.WorkingColorProductionCoordinator");
    });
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

WorkingColorLayoutSnapshot make_layout_snapshot(const WorkingColorVersion& version) {
    return make_layout_snapshot(
        WorkingColorLayoutSubjectKind::Version,
        version.id,
        {},
        version.fingerprint,
        version.graph);
}

std::optional<WorkingColorLayoutSnapshot> make_version_layout_snapshot(
    const WorkingColorVersion* version) {
    if (version == nullptr) {
        return std::nullopt;
    }
    return make_layout_snapshot(*version);
}

WorkingColorProductionCoordinator::WorkingColorProductionCoordinator(
    std::shared_ptr<WorkingColorPipelineDocument> document,
    core::LifecycleKernel* lifecycle,
    automation::TaskQueue* queue)
    : document_(std::move(document))
    , lifecycle_(lifecycle)
    , automation_bridge_(document_, queue) {
    register_working_color_production_types();
    automation_bridge_.set_task_state_callback([this]() {
        on_automation_task_state_changed();
    });
}

void WorkingColorProductionCoordinator::attach_lifecycle(core::LifecycleKernel* lifecycle) {
    std::unique_lock lock(mutex_);
    lifecycle_ = lifecycle;
}

core::LifecycleKernel* WorkingColorProductionCoordinator::lifecycle() const {
    std::shared_lock lock(mutex_);
    return lifecycle_;
}

void WorkingColorProductionCoordinator::attach_queue(automation::TaskQueue* queue) {
    std::unique_lock lock(mutex_);
    automation_bridge_.attach_queue(queue);
}

automation::TaskQueue* WorkingColorProductionCoordinator::queue() const {
    return automation_bridge_.queue();
}

Result<void> WorkingColorProductionCoordinator::bind_lifecycle_route(
    node::ObjectLifecycleRoute route,
    std::string actor,
    std::string summary) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));
    HOLA_TRY(document_->bind_lifecycle_route(std::move(route), actor, std::move(summary)));
    return sync_workspace(sync_options_for_actor(actor));
}

Result<void> WorkingColorProductionCoordinator::update_governance(
    WorkingColorGovernanceRules rules,
    std::string actor,
    std::string summary) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));
    HOLA_TRY(document_->update_governance_rules(std::move(rules), actor, std::move(summary)));
    return sync_workspace(sync_options_for_actor(actor));
}

Result<WorkingColorGovernanceReport>
WorkingColorProductionCoordinator::active_governance_report() const {
    HOLA_TRY(ensure_document());
    const auto* version = document_->active_version();
    if (version == nullptr) {
        return Status::not_found(
            "Working color document has no active version",
            kWorkingColorProductionDomain);
    }
    return document_->governance_report(version->id);
}

Result<std::shared_ptr<WorkingColorWorkflowSession>>
WorkingColorProductionCoordinator::open_session(WorkingColorVersionId base_version_id) {
    HOLA_TRY(ensure_document());

    if (base_version_id.is_nil()) {
        const auto* active_version = document_->active_version();
        if (active_version == nullptr) {
            return Status::not_found(
                "Working color document has no active version",
                kWorkingColorProductionDomain);
        }
        base_version_id = active_version->id;
    }
    if (document_->find_version(base_version_id) == nullptr) {
        return Status::not_found(
            "Working color session base version not found",
            kWorkingColorProductionDomain);
    }

    auto session = std::make_shared<WorkingColorWorkflowSession>(document_, base_version_id);
    {
        std::unique_lock lock(mutex_);
        sessions_[session->id()] = session;
    }
    HOLA_TRY(sync_workspace(sync_options_for_actor("system")));
    return session;
}

std::shared_ptr<WorkingColorWorkflowSession>
WorkingColorProductionCoordinator::find_session(WorkingColorSessionId id) const {
    std::shared_lock lock(mutex_);
    const auto it = sessions_.find(id);
    return it == sessions_.end() ? nullptr : it->second;
}

Result<void> WorkingColorProductionCoordinator::close_session(
    WorkingColorSessionId id,
    bool discard_dirty) {
    std::unique_lock lock(mutex_);
    const auto it = sessions_.find(id);
    if (it == sessions_.end()) {
        return Status::not_found(
            "Working color session not found",
            kWorkingColorProductionDomain);
    }
    if (it->second && it->second->dirty() && !discard_dirty) {
        return Status::failed_precondition(
            "Working color session has uncommitted changes",
            kWorkingColorProductionDomain);
    }
    sessions_.erase(it);
    lock.unlock();
    HOLA_TRY(sync_workspace(sync_options_for_actor("system")));
    return {};
}

Result<WorkingColorDiagnosticsSnapshot>
WorkingColorProductionCoordinator::diagnose_session(
    WorkingColorSessionId id,
    const WorkingColorAssetResolver& assets) {
    auto session = find_session(id);
    if (!session) {
        return Status::not_found(
            "Working color session not found",
            kWorkingColorProductionDomain);
    }
    auto diagnostics = session->diagnose(assets);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }
    HOLA_TRY(sync_workspace(sync_options_for_actor("system")));
    return diagnostics.value();
}

Result<WorkingColorDiagnosticsSnapshot>
WorkingColorProductionCoordinator::diagnose_session(
    WorkingColorSessionId id,
    const img::Image& probe_image,
    const WorkingColorAssetResolver& assets) {
    auto session = find_session(id);
    if (!session) {
        return Status::not_found(
            "Working color session not found",
            kWorkingColorProductionDomain);
    }
    auto diagnostics = session->diagnose(probe_image, assets);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }
    HOLA_TRY(sync_workspace(sync_options_for_actor("system")));
    return diagnostics.value();
}

Result<WorkingColorRecoveryPlan>
WorkingColorProductionCoordinator::plan_session_recovery(WorkingColorSessionId id) const {
    auto session = find_session(id);
    if (!session) {
        return Status::not_found(
            "Working color session not found",
            kWorkingColorProductionDomain);
    }
    return session->plan_recovery();
}

Result<WorkingColorRecoveryPlan>
WorkingColorProductionCoordinator::apply_session_recovery(WorkingColorSessionId id) {
    auto session = find_session(id);
    if (!session) {
        return Status::not_found(
            "Working color session not found",
            kWorkingColorProductionDomain);
    }

    auto plan = session->plan_recovery();
    if (!plan.ok()) {
        return plan.error();
    }
    HOLA_TRY(session->apply_recovery());
    HOLA_TRY(sync_workspace(sync_options_for_actor("system")));
    return plan.value();
}

Result<WorkingColorVersionId>
WorkingColorProductionCoordinator::commit_session(
    WorkingColorSessionId id,
    std::string actor,
    std::string version_name,
    std::string summary,
    WorkingColorCommitPolicy policy,
    WorkingColorProductionSyncOptions options) {
    auto session = find_session(id);
    if (!session) {
        return Status::not_found(
            "Working color session not found",
            kWorkingColorProductionDomain);
    }

    actor = normalize_actor(std::move(actor));
    options = apply_actor(std::move(options), actor);

    auto committed_version = session->commit(
        actor,
        std::move(version_name),
        std::move(summary),
        policy);
    if (!committed_version.ok()) {
        return committed_version.error();
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return committed_version.value();
}

Result<void> WorkingColorProductionCoordinator::set_active_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary,
    WorkingColorProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));
    options = apply_actor(std::move(options), actor);
    HOLA_TRY(document_->set_active_version(version_id, actor, std::move(summary)));
    return sync_workspace(std::move(options));
}

Result<void> WorkingColorProductionCoordinator::approve_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary,
    WorkingColorProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));
    options = apply_actor(std::move(options), actor);
    HOLA_TRY(document_->approve_version(version_id, actor, std::move(summary)));
    return sync_workspace(std::move(options));
}

Result<void> WorkingColorProductionCoordinator::publish_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary,
    WorkingColorProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));
    options = apply_actor(std::move(options), actor);
    HOLA_TRY(document_->publish_version(version_id, actor, std::move(summary)));
    return sync_workspace(std::move(options));
}

Result<void> WorkingColorProductionCoordinator::archive_version(
    WorkingColorVersionId version_id,
    std::string actor,
    std::string summary,
    WorkingColorProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));
    options = apply_actor(std::move(options), actor);
    HOLA_TRY(document_->archive_version(version_id, actor, std::move(summary)));
    return sync_workspace(std::move(options));
}

std::vector<WorkingColorSessionRecord>
WorkingColorProductionCoordinator::session_records() const {
    std::vector<std::shared_ptr<WorkingColorWorkflowSession>> sessions;
    {
        std::shared_lock lock(mutex_);
        sessions.reserve(sessions_.size());
        for (const auto& [id, session] : sessions_) {
            (void)id;
            sessions.push_back(session);
        }
    }

    std::vector<WorkingColorSessionRecord> result;
    result.reserve(sessions.size());
    for (const auto& session : sessions) {
        if (!session) {
            continue;
        }
        auto record = make_session_record(*session);
        if (record.ok()) {
            result.push_back(record.value());
            continue;
        }

        WorkingColorSessionRecord fallback;
        fallback.session_id = session->id();
        fallback.base_version_id = session->base_version_id();
        fallback.reference_semantics =
            effective_working_color_reference_semantics(session->staged_graph());
        fallback.state = session->state();
        fallback.last_status_message = record.error().message();
        fallback.dirty = session->dirty();
        result.push_back(std::move(fallback));
    }

    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.session_id.to_string() < rhs.session_id.to_string();
    });
    return result;
}

std::vector<WorkingColorLayoutSnapshot>
WorkingColorProductionCoordinator::session_layout_snapshots() const {
    std::vector<std::shared_ptr<WorkingColorWorkflowSession>> sessions;
    {
        std::shared_lock lock(mutex_);
        sessions.reserve(sessions_.size());
        for (const auto& [id, session] : sessions_) {
            (void)id;
            sessions.push_back(session);
        }
    }

    std::vector<WorkingColorLayoutSnapshot> result;
    result.reserve(sessions.size());
    for (const auto& session : sessions) {
        if (!session) {
            continue;
        }

        auto session_snapshot = session->snapshot();
        if (!session_snapshot.ok()) {
            continue;
        }

        result.push_back(make_layout_snapshot(
            WorkingColorLayoutSubjectKind::Session,
            session_snapshot.value().base_version_id,
            session_snapshot.value().session_id,
            session_snapshot.value().fingerprint,
            session_snapshot.value().graph));
    }

    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.session_id != rhs.session_id) {
            return lhs.session_id.to_string() < rhs.session_id.to_string();
        }
        return lhs.version_id.to_string() < rhs.version_id.to_string();
    });
    return result;
}

std::vector<WorkingColorVersionRecord>
WorkingColorProductionCoordinator::version_records() const {
    if (!document_) {
        return {};
    }

    std::vector<WorkingColorVersionRecord> result;
    result.reserve(document_->versions().size());
    for (const auto& version : document_->versions()) {
        auto record = make_version_record(version);
        if (record.ok()) {
            result.push_back(record.value());
            continue;
        }

        WorkingColorVersionRecord fallback;
        fallback.version_id = version.id;
        fallback.lineage_id = version.boundary.lineage_id;
        fallback.object_version_id = version.boundary.version_id;
        fallback.parent_version_id = version.boundary.parent_version_id;
        fallback.schema_version = version.boundary.schema_version;
        fallback.revision = version.boundary.revision;
        fallback.generation = version.boundary.generation;
        fallback.state = version.state;
        fallback.name = version.name;
        fallback.summary = version.summary;
        fallback.fingerprint = version.fingerprint;
        fallback.created_at_us = version.created_at_us;
        fallback.updated_at_us = version.updated_at_us;
        fallback.active = version.id == document_->active_version_id();
        fallback.locked = version.boundary.locked;
        result.push_back(std::move(fallback));
    }

    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.created_at_us != rhs.created_at_us) {
            return lhs.created_at_us < rhs.created_at_us;
        }
        return lhs.version_id.to_string() < rhs.version_id.to_string();
    });
    return result;
}

Result<std::vector<WorkingColorDiagnosticRecord>>
WorkingColorProductionCoordinator::diagnostic_records() const {
    HOLA_TRY(ensure_document());

    std::vector<WorkingColorDiagnosticRecord> result;
    result.reserve(document_->versions().size());

    for (const auto& version : document_->versions()) {
        auto record = make_version_diagnostic_record(
            version.id,
            version.id == document_->active_version_id());
        if (record.ok()) {
            result.push_back(record.value());
        } else {
            WorkingColorDiagnosticRecord fallback;
            fallback.subject_kind = WorkingColorDiagnosticSubjectKind::Version;
            fallback.subject_id = version.id.to_string();
            fallback.version_id = version.id;
            fallback.status_message = record.error().message();
            fallback.recorded_at_us = version.updated_at_us;
            result.push_back(std::move(fallback));
        }
    }

    std::vector<std::shared_ptr<WorkingColorWorkflowSession>> sessions;
    {
        std::shared_lock lock(mutex_);
        sessions.reserve(sessions_.size());
        for (const auto& [id, session] : sessions_) {
            (void)id;
            sessions.push_back(session);
        }
    }
    for (const auto& session : sessions) {
        if (!session) {
            continue;
        }
        auto record = make_session_diagnostic_record(*session);
        if (record.ok()) {
            result.push_back(record.value());
        } else {
            WorkingColorDiagnosticRecord fallback;
            fallback.subject_kind = WorkingColorDiagnosticSubjectKind::Session;
            fallback.subject_id = session->id().to_string();
            fallback.version_id = session->base_version_id();
            fallback.status_message = record.error().message();
            fallback.recorded_at_us = now_us();
            result.push_back(std::move(fallback));
        }
    }

    for (const auto& task : task_records()) {
        result.push_back(make_task_diagnostic_record(task));
    }

    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.recorded_at_us != rhs.recorded_at_us) {
            return lhs.recorded_at_us < rhs.recorded_at_us;
        }
        return lhs.subject_id < rhs.subject_id;
    });
    return result;
}

std::vector<WorkingColorRecoveryRecord>
WorkingColorProductionCoordinator::recovery_records() const {
    if (!document_) {
        return {};
    }

    std::vector<WorkingColorRecoveryRecord> result;
    result.reserve(document_->recovery_points().size());
    for (const auto& recovery_point : document_->recovery_points()) {
        WorkingColorRecoveryRecord record;
        record.recovery_id = recovery_point.id;
        record.source_version_id = recovery_point.source_version_id;
        record.reason = recovery_point.reason;
        record.actor = recovery_point.actor;
        record.summary = recovery_point.summary;
        record.fingerprint = recovery_point.fingerprint;
        record.created_at_us = recovery_point.created_at_us;
        record.source_version_active =
            recovery_point.source_version_id == document_->active_version_id();
        record.restorable =
            document_->find_version(recovery_point.source_version_id) != nullptr ||
            !recovery_point.snapshot_json.empty();
        result.push_back(std::move(record));
    }

    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.created_at_us != rhs.created_at_us) {
            return lhs.created_at_us < rhs.created_at_us;
        }
        return lhs.recovery_id.to_string() < rhs.recovery_id.to_string();
    });
    return result;
}

WorkingColorAuditSummary WorkingColorProductionCoordinator::audit_summary() const {
    WorkingColorAuditSummary summary;
    if (!document_) {
        return summary;
    }

    summary.event_count = static_cast<i64>(document_->audit_log().size());
    if (!document_->audit_log().empty()) {
        const auto& last = document_->audit_log().back();
        summary.last_timestamp_us = last.timestamp_us;
        summary.last_action = last.action;
        summary.last_version_id = last.version_id;
        summary.last_actor = last.actor;
    }

    for (const auto& entry : document_->audit_log()) {
        switch (entry.action) {
        case WorkingColorAuditAction::LayoutUpdated:
            ++summary.layout_update_count;
            break;
        case WorkingColorAuditAction::BackgroundTaskQueued:
            ++summary.queued_task_count;
            break;
        case WorkingColorAuditAction::BackgroundTaskCompleted:
            ++summary.completed_task_count;
            break;
        case WorkingColorAuditAction::BackgroundTaskFailed:
            ++summary.failed_task_count;
            break;
        case WorkingColorAuditAction::BatchRendered:
            ++summary.batch_render_count;
            break;
        case WorkingColorAuditAction::RecoveryCreated:
            ++summary.recovery_created_count;
            break;
        case WorkingColorAuditAction::RecoveryRestored:
            ++summary.recovery_restored_count;
            break;
        case WorkingColorAuditAction::VersionPublished:
            ++summary.publish_count;
            break;
        case WorkingColorAuditAction::WorkspaceSynchronized:
            ++summary.workspace_sync_count;
            break;
        default:
            break;
        }
    }

    return summary;
}

Result<WorkingColorTaskSubmission>
WorkingColorProductionCoordinator::enqueue_batch(
    WorkingColorBatchTaskRequest request,
    WorkingColorProductionSyncOptions options) {
    HOLA_TRY(ensure_document());

    if (request.version_id.is_nil()) {
        const auto* version = document_->active_version();
        if (version == nullptr) {
            return Status::not_found(
                "Working color document has no active version",
                kWorkingColorProductionDomain);
        }
        request.version_id = version->id;
    }
    if (document_->find_version(request.version_id) == nullptr) {
        return Status::not_found(
            "Working color batch version not found",
            kWorkingColorProductionDomain);
    }

    request.actor = normalize_actor(std::move(request.actor));
    options = apply_actor(std::move(options), request.actor);

    if (document_->governance_rules().create_recovery_point_before_batch) {
        HOLA_TRY(document_->create_recovery_point(
            request.version_id,
            WorkingColorRecoveryReason::PreBatch,
            request.actor,
            "Checkpoint before working color batch"));
    }

    auto submission = automation_bridge_.enqueue_batch(request);
    if (!submission.ok()) {
        return submission.error();
    }
    remember_task_context(submission.value(), request.actor, true);

    if (document_->governance_rules().audit_background_tasks ||
        document_->governance_rules().audit_batch_renders) {
        const auto* version = document_->find_version(request.version_id);
        (void)document_->record_audit_event(
            request.version_id,
            WorkingColorAuditAction::BackgroundTaskQueued,
            request.actor,
            request.task_name.empty()
                ? "Queued working color batch task"
                : "Queued " + request.task_name,
            version ? version->fingerprint : std::string{});
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return submission.value();
}

Result<WorkingColorTaskSubmission>
WorkingColorProductionCoordinator::enqueue_diagnostics(
    WorkingColorDiagnosticTaskRequest request,
    WorkingColorProductionSyncOptions options) {
    HOLA_TRY(ensure_document());

    if (request.version_id.is_nil()) {
        const auto* version = document_->active_version();
        if (version == nullptr) {
            return Status::not_found(
                "Working color document has no active version",
                kWorkingColorProductionDomain);
        }
        request.version_id = version->id;
    }
    if (document_->find_version(request.version_id) == nullptr) {
        return Status::not_found(
            "Working color diagnostics version not found",
            kWorkingColorProductionDomain);
    }

    request.actor = normalize_actor(std::move(request.actor));
    options = apply_actor(std::move(options), request.actor);

    auto submission = automation_bridge_.enqueue_diagnostics(request);
    if (!submission.ok()) {
        return submission.error();
    }
    remember_task_context(submission.value(), request.actor, false);

    if (document_->governance_rules().audit_background_tasks) {
        const auto* version = document_->find_version(request.version_id);
        (void)document_->record_audit_event(
            request.version_id,
            WorkingColorAuditAction::BackgroundTaskQueued,
            request.actor,
            request.task_name.empty()
                ? "Queued working color diagnostics task"
                : "Queued " + request.task_name,
            version ? version->fingerprint : std::string{});
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return submission.value();
}

Result<std::optional<WorkingColorTaskRecord>>
WorkingColorProductionCoordinator::find_task_record(WorkingColorTaskId id) const {
    HOLA_TRY(ensure_document());

    const auto meta = automation_bridge_.find_task(id);
    if (!meta.has_value()) {
        return std::optional<WorkingColorTaskRecord>{};
    }

    std::string actor = "system";
    bool batch_task = false;
    std::shared_ptr<WorkingColorBatchReport> batch_report;
    std::shared_ptr<WorkingColorDiagnosticsSnapshot> diagnostics;
    {
        std::shared_lock lock(mutex_);
        const auto it = task_contexts_.find(id);
        if (it != task_contexts_.end()) {
            actor = it->second.actor;
            batch_task = it->second.batch_task;
            batch_report = it->second.batch_report;
            diagnostics = it->second.diagnostics;
        }
    }

    return std::optional<WorkingColorTaskRecord>{
        make_task_record(
            meta.value(),
            document_.get(),
            std::move(actor),
            batch_task,
            batch_report,
            diagnostics)};
}

std::vector<WorkingColorTaskRecord> WorkingColorProductionCoordinator::task_records() const {
    std::unordered_map<WorkingColorTaskId,
                       TaskContextRecord,
                       TypedIdHash<WorkingColorTaskIdTag>> contexts;
    {
        std::shared_lock lock(mutex_);
        contexts = task_contexts_;
    }

    std::vector<WorkingColorTaskRecord> result;
    const auto tasks = automation_bridge_.tasks();
    result.reserve(tasks.size());
    for (const auto& task : tasks) {
        const auto it = contexts.find(task.id);
        const std::string actor = it != contexts.end() ? it->second.actor : "system";
        const bool batch_task = it != contexts.end() ? it->second.batch_task : false;
        const auto batch_report =
            it != contexts.end() ? it->second.batch_report : std::shared_ptr<WorkingColorBatchReport>{};
        const auto diagnostics =
            it != contexts.end() ? it->second.diagnostics : std::shared_ptr<WorkingColorDiagnosticsSnapshot>{};
        result.push_back(make_task_record(
            task,
            document_.get(),
            actor,
            batch_task,
            batch_report,
            diagnostics));
    }

    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.created_at_us != rhs.created_at_us) {
            return lhs.created_at_us < rhs.created_at_us;
        }
        return lhs.task_id.to_string() < rhs.task_id.to_string();
    });
    return result;
}

Result<WorkingColorProductionSnapshot>
WorkingColorProductionCoordinator::snapshot(WorkingColorProductionSyncOptions options) const {
    HOLA_TRY(ensure_document());
    options.workspace = WorkingColorWorkspaceBridge::normalize_binding_options(
        std::move(options.workspace));

    auto workspace = WorkingColorWorkspaceBridge::describe_document(*document_, options.workspace);
    if (!workspace.ok()) {
        return workspace.error();
    }

    WorkingColorProductionSnapshot snapshot;
    snapshot.document_id = document_->id();
    snapshot.active_version_id = document_->active_version_id();
    snapshot.document_ref = document_->to_ref();
    auto active_version_ref = document_->active_version_ref();
    if (!active_version_ref.ok()) {
        return active_version_ref.error();
    }
    snapshot.active_version_ref = active_version_ref.value();
    snapshot.workspace = workspace.value();
    snapshot.audit_summary = audit_summary();
    snapshot.audit_count = static_cast<i64>(document_->audit_log().size());
    snapshot.recovery_point_count = static_cast<i64>(document_->recovery_points().size());
    snapshot.captured_at_us = now_us();
    snapshot.lifecycle_attached = lifecycle() != nullptr;
    snapshot.queue_attached = queue() != nullptr;
    if (const auto* active_version = document_->active_version(); active_version != nullptr) {
        snapshot.active_layout = make_layout_snapshot(*active_version);
        snapshot.active_reference_semantics =
            effective_working_color_reference_semantics(active_version->graph);
    }

    auto manifest = document_->build_bridge_manifest(snapshot.active_version_id);
    if (manifest.ok()) {
        snapshot.active_bridge_manifest = manifest.value();
        snapshot.active_bridge_contracts_valid = manifest.value().contracts_valid;
        snapshot.active_bridge_manifest_resolved =
            manifest.value().fully_resolved && snapshot.active_bridge_contracts_valid;
        snapshot.unresolved_bridge_count = count_unresolved_bindings(manifest.value());
    } else {
        snapshot.active_bridge_manifest.version_id = snapshot.active_version_id;
        snapshot.active_bridge_manifest.status = manifest.error();
    }

    auto governance = document_->governance_report(snapshot.active_version_id);
    if (governance.ok()) {
        snapshot.active_publish_ready = governance.value().publish_ready;
        snapshot.active_bridge_contracts_valid = governance.value().bridge_contracts_valid;
        snapshot.active_bridge_manifest_resolved = governance.value().bridge_manifest_resolved;
        snapshot.active_governance_status = governance_status_message(governance.value());
    } else {
        snapshot.active_governance_status = governance.error().message();
    }

    snapshot.versions = version_records();
    auto diagnostics = diagnostic_records();
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }
    snapshot.diagnostics = diagnostics.value();
    snapshot.recoveries = recovery_records();
    snapshot.sessions = session_records();
    snapshot.tasks = task_records();

    snapshot.session_layouts = session_layout_snapshots();

    snapshot.dirty_session_count = static_cast<i32>(std::count_if(
        snapshot.sessions.begin(),
        snapshot.sessions.end(),
        [](const WorkingColorSessionRecord& record) {
            return record.dirty;
        }));
    snapshot.recoverable_session_count = static_cast<i32>(std::count_if(
        snapshot.sessions.begin(),
        snapshot.sessions.end(),
        [](const WorkingColorSessionRecord& record) {
            return record.recoverable;
        }));
    snapshot.pending_task_count = static_cast<i32>(std::count_if(
        snapshot.tasks.begin(),
        snapshot.tasks.end(),
        [](const WorkingColorTaskRecord& record) {
            return record.state == WorkingColorBackgroundTaskState::Pending ||
                   record.state == WorkingColorBackgroundTaskState::Running;
        }));
    snapshot.failed_task_count = static_cast<i32>(std::count_if(
        snapshot.tasks.begin(),
        snapshot.tasks.end(),
        [](const WorkingColorTaskRecord& record) {
            return record.state == WorkingColorBackgroundTaskState::Failed;
        }));
    snapshot.completed_task_count = static_cast<i32>(std::count_if(
        snapshot.tasks.begin(),
        snapshot.tasks.end(),
        [](const WorkingColorTaskRecord& record) {
            return record.state == WorkingColorBackgroundTaskState::Completed;
        }));
    snapshot.cancelled_task_count = static_cast<i32>(std::count_if(
        snapshot.tasks.begin(),
        snapshot.tasks.end(),
        [](const WorkingColorTaskRecord& record) {
            return record.state == WorkingColorBackgroundTaskState::Cancelled;
        }));
    snapshot.diagnostic_error_count =
        count_non_task_diagnostic_errors(snapshot.diagnostics);

    synchronize_snapshot_workspace(snapshot);
    return snapshot;
}

Result<void> WorkingColorProductionCoordinator::sync_workspace(
    WorkingColorProductionSyncOptions options) {
    HOLA_TRY(ensure_document());

    options.workspace = WorkingColorWorkspaceBridge::normalize_binding_options(
        std::move(options.workspace));
    remember_sync_options(options);
    auto production_snapshot = snapshot(options);
    if (!production_snapshot.ok()) {
        return production_snapshot.error();
    }

    auto* lifecycle_kernel = lifecycle();
    if (has_persistable_target(options.workspace)) {
        HOLA_TRY(WorkingColorWorkspaceBridge::persist_workspace(*document_, options.workspace));
    }
    if (lifecycle_kernel && options.write_workspace_entry) {
        auto entry = [&]() -> Result<core::SessionWorkspaceEntry> {
            auto document_json = document_->serialize_json();
            if (!document_json.ok()) {
                return document_json.error();
            }
            WorkingColorWorkspaceRestoreMetadata metadata;
            metadata.descriptor = production_snapshot.value().workspace;
            metadata.document_json = std::move(document_json.value());
            metadata.session_state_json = options.session_state_json;
            return WorkingColorWorkspaceBridge::make_workspace_entry(metadata);
        }();
        if (!entry.ok()) {
            return entry.error();
        }
        HOLA_TRY(lifecycle_kernel->upsert_workspace_entry(std::move(entry.value())));
    }

    HOLA_TRY(refresh_session_facts(options));
    if (lifecycle_kernel) {
        HOLA_TRY(refresh_core_module_record(*lifecycle_kernel, production_snapshot.value(), options));
    }
    return {};
}

Result<void> WorkingColorProductionCoordinator::export_audit_log(std::string_view path_value) const {
    HOLA_TRY(ensure_document());
    HOLA_TRY(ensure_parent_directory(path_value));
    auto json = document_->serialize_audit_log_json();
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path::normalize(path_value), json.value());
}

Result<void> WorkingColorProductionCoordinator::export_recovery_log(
    std::string_view path_value) const {
    HOLA_TRY(ensure_document());
    HOLA_TRY(ensure_parent_directory(path_value));
    auto json = document_->serialize_recovery_log_json();
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path::normalize(path_value), json.value());
}

Result<void> WorkingColorProductionCoordinator::export_snapshot(
    std::string_view path_value,
    WorkingColorProductionSyncOptions options) const {
    HOLA_TRY(ensure_document());
    HOLA_TRY(ensure_parent_directory(path_value));

    auto production_snapshot = snapshot(std::move(options));
    if (!production_snapshot.ok()) {
        return production_snapshot.error();
    }
    auto json = serialize_working_color_production_snapshot_json(production_snapshot.value());
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path::normalize(path_value), json.value());
}

Result<WorkingColorPipelineDocument>
WorkingColorProductionCoordinator::restore_from_workspace_entry(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery) {
    return WorkingColorWorkspaceBridge::restore_document(entry, prefer_recovery);
}

Result<void> WorkingColorProductionCoordinator::ensure_document() const {
    std::shared_lock lock(mutex_);
    if (!document_) {
        return Status::failed_precondition(
            "Working color production coordinator is detached from a document",
            kWorkingColorProductionDomain);
    }
    return {};
}

Result<void> WorkingColorProductionCoordinator::refresh_session_facts(
    const WorkingColorProductionSyncOptions& options) {
    auto* lifecycle_kernel = lifecycle();
    if (lifecycle_kernel == nullptr || !options.update_session_facts) {
        return {};
    }

    auto production_snapshot = snapshot(options);
    if (!production_snapshot.ok()) {
        return production_snapshot.error();
    }

    const std::string prefix = options.fact_prefix.empty()
        ? "color.working"
        : options.fact_prefix;
    lifecycle_kernel->set_session_fact(prefix + ".document_id", production_snapshot.value().document_id.to_string());
    lifecycle_kernel->set_session_fact(prefix + ".active_version_id", production_snapshot.value().active_version_id.to_string());
    lifecycle_kernel->set_session_fact(prefix + ".binding_key", production_snapshot.value().workspace.binding_key);
    lifecycle_kernel->set_session_fact(prefix + ".module", production_snapshot.value().workspace.module);
    lifecycle_kernel->set_session_fact(prefix + ".surface", production_snapshot.value().workspace.surface);
    lifecycle_kernel->set_session_fact(prefix + ".kind", production_snapshot.value().workspace.kind);
    lifecycle_kernel->set_session_fact(prefix + ".display_name", production_snapshot.value().workspace.display_name);
    lifecycle_kernel->set_session_fact(prefix + ".primary_path", production_snapshot.value().workspace.primary_path);
    lifecycle_kernel->set_session_fact(prefix + ".recovery_path", production_snapshot.value().workspace.recovery_path);
    lifecycle_kernel->set_session_fact(prefix + ".project_id", production_snapshot.value().workspace.project_id.to_string());
    lifecycle_kernel->set_session_fact(prefix + ".timeline_id", production_snapshot.value().workspace.timeline_id.to_string());
    lifecycle_kernel->set_session_fact(prefix + ".history_id", production_snapshot.value().workspace.history_id.to_string());
    lifecycle_kernel->set_session_fact(prefix + ".delivery_id", production_snapshot.value().workspace.delivery_id.to_string());
    lifecycle_kernel->set_session_fact(prefix + ".version_count", std::to_string(production_snapshot.value().versions.size()));
    lifecycle_kernel->set_session_fact(prefix + ".session_count", std::to_string(production_snapshot.value().sessions.size()));
    lifecycle_kernel->set_session_fact(prefix + ".dirty_session_count", std::to_string(production_snapshot.value().dirty_session_count));
    lifecycle_kernel->set_session_fact(prefix + ".recoverable_session_count", std::to_string(production_snapshot.value().recoverable_session_count));
    lifecycle_kernel->set_session_fact(prefix + ".pending_task_count", std::to_string(production_snapshot.value().pending_task_count));
    lifecycle_kernel->set_session_fact(prefix + ".failed_task_count", std::to_string(production_snapshot.value().failed_task_count));
    lifecycle_kernel->set_session_fact(prefix + ".completed_task_count", std::to_string(production_snapshot.value().completed_task_count));
    lifecycle_kernel->set_session_fact(prefix + ".cancelled_task_count", std::to_string(production_snapshot.value().cancelled_task_count));
    lifecycle_kernel->set_session_fact(prefix + ".audit_count", std::to_string(production_snapshot.value().audit_count));
    lifecycle_kernel->set_session_fact(prefix + ".recovery_point_count", std::to_string(production_snapshot.value().recovery_point_count));
    lifecycle_kernel->set_session_fact(prefix + ".unresolved_bridge_count", std::to_string(production_snapshot.value().unresolved_bridge_count));
    lifecycle_kernel->set_session_fact(prefix + ".diagnostic_error_count", std::to_string(production_snapshot.value().diagnostic_error_count));
    lifecycle_kernel->set_session_fact(prefix + ".publish_ready", production_snapshot.value().active_publish_ready ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".bridge_manifest_resolved",
        production_snapshot.value().active_bridge_manifest_resolved ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".bridge_contracts_valid",
        production_snapshot.value().active_bridge_contracts_valid ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".lifecycle_attached",
        production_snapshot.value().lifecycle_attached ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".queue_attached",
        production_snapshot.value().queue_attached ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".active_governance_status",
        production_snapshot.value().active_governance_status);
    lifecycle_kernel->set_session_fact(
        prefix + ".workspace_modified",
        production_snapshot.value().workspace.modified ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".restore_on_launch",
        production_snapshot.value().workspace.restore_on_launch ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".lifecycle_bound",
        production_snapshot.value().workspace.lifecycle_bound ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".has_recovery_points",
        production_snapshot.value().workspace.has_recovery_points ? "true" : "false");
    lifecycle_kernel->set_session_fact(
        prefix + ".layout_requires_reflow",
        production_snapshot.value().workspace.layout_requires_reflow ? "true" : "false");
    write_audit_summary_session_facts(
        *lifecycle_kernel,
        prefix,
        production_snapshot.value().audit_summary);
    write_reference_semantics_session_facts(
        *lifecycle_kernel,
        prefix,
        production_snapshot.value().active_reference_semantics);
    HOLA_TRY(write_layout_session_facts(
        *lifecycle_kernel,
        prefix,
        production_snapshot.value().active_layout,
        production_snapshot.value().session_layouts));
    return {};
}

void WorkingColorProductionCoordinator::remember_task_context(
    const WorkingColorTaskSubmission& submission,
    std::string actor,
    bool batch_task) {
    std::unique_lock lock(mutex_);
    task_contexts_[submission.task_id] = TaskContextRecord{
        normalize_actor(std::move(actor)),
        batch_task,
        submission.batch_report,
        submission.diagnostics,
    };
}

void WorkingColorProductionCoordinator::remember_sync_options(
    const WorkingColorProductionSyncOptions& options) {
    std::unique_lock lock(mutex_);
    last_sync_options_ = options;
}

WorkingColorProductionSyncOptions
WorkingColorProductionCoordinator::sync_options_for_actor(std::string_view actor) const {
    WorkingColorProductionSyncOptions options;
    {
        std::shared_lock lock(mutex_);
        if (last_sync_options_.has_value()) {
            options = *last_sync_options_;
        }
    }
    return apply_actor(std::move(options), actor);
}

void WorkingColorProductionCoordinator::on_automation_task_state_changed() {
    auto options = sync_options_for_actor();
    if (lifecycle() == nullptr && !has_persistable_target(options.workspace)) {
        return;
    }

    auto sync = sync_workspace(std::move(options));
    if (!sync.ok()) {
        // Best-effort task-state mirroring should not interrupt queue execution.
    }
}

Result<WorkingColorSessionRecord>
WorkingColorProductionCoordinator::make_session_record(
    const WorkingColorWorkflowSession& session) const {
    auto snapshot = session.snapshot();
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    WorkingColorSessionRecord record;
    record.session_id = snapshot.value().session_id;
    record.document_id = snapshot.value().document_id;
    record.base_version_id = snapshot.value().base_version_id;
    record.reference_semantics = snapshot.value().reference_semantics;
    record.state = snapshot.value().state;
    record.fingerprint = snapshot.value().fingerprint;
    record.validation_issue_count =
        static_cast<i32>(snapshot.value().validation.issues.size());
    record.validation_warning_count =
        count_issues(snapshot.value().validation, WorkingColorIssueSeverity::Warning);
    record.validation_error_count =
        count_issues(snapshot.value().validation, WorkingColorIssueSeverity::Error);
    record.dirty = snapshot.value().dirty;
    record.diagnosed = snapshot.value().diagnostics.has_value();
    record.recoverable =
        record.validation_error_count > 0 || snapshot.value().layout.requires_reflow;

    if (snapshot.value().diagnostics.has_value()) {
        const auto& diagnostics = snapshot.value().diagnostics.value();
        record.recovery_repair_count =
            static_cast<i32>(diagnostics.recovery_repairs.size());
        record.last_status_message = diagnostics.status.ok()
            ? std::string{}
            : diagnostics.status.message();
        record.recoverable = record.recoverable || diagnostics.recovered;
    }

    if (record.last_status_message.empty()) {
        if (record.validation_error_count > 0) {
            record.last_status_message = "validation failed";
        } else if (snapshot.value().layout.requires_reflow) {
            record.last_status_message = "layout requires reflow";
        } else {
            record.last_status_message = session_state_name(snapshot.value().state);
        }
    }

    if (auto document = session.document(); document != nullptr) {
        auto staged_document = build_staged_document_from_session_snapshot(
            snapshot.value(),
            *document,
            "Working color production session record");
        if (staged_document.ok()) {
            auto manifest = staged_document.value().build_bridge_manifest(
                staged_document.value().active_version_id());
            if (manifest.ok()) {
                record.unresolved_bridge_count = count_unresolved_bindings(manifest.value());
                record.bridge_contracts_valid = manifest.value().contracts_valid;
                record.bridge_manifest_resolved =
                    manifest.value().fully_resolved &&
                    manifest.value().contracts_valid;
                if (record.validation_error_count == 0 &&
                    !snapshot.value().layout.requires_reflow &&
                    (record.last_status_message.empty() ||
                     record.last_status_message == session_state_name(snapshot.value().state))) {
                    if (!record.bridge_contracts_valid) {
                        record.last_status_message = "bridge_contract_invalid";
                    } else if (record.unresolved_bridge_count > 0) {
                        record.last_status_message = "bridge_manifest_unresolved";
                    }
                }
            }
            auto governance = staged_document.value().governance_report(
                staged_document.value().active_version_id());
            if (governance.ok()) {
                record.publish_ready = governance.value().publish_ready;
            }
        }
    }

    return record;
}

Result<WorkingColorVersionRecord>
WorkingColorProductionCoordinator::make_version_record(
    const WorkingColorVersion& version) const {
    HOLA_TRY(ensure_document());

    WorkingColorVersionRecord record;
    record.version_id = version.id;
    record.lineage_id = version.boundary.lineage_id;
    record.object_version_id = version.boundary.version_id;
    record.parent_version_id = version.boundary.parent_version_id;
    record.schema_version = version.boundary.schema_version;
    record.revision = version.boundary.revision;
    record.generation = version.boundary.generation;
    record.state = version.state;
    record.name = version.name;
    record.summary = version.summary;
    record.fingerprint = version.fingerprint;
    const auto semantics = effective_working_color_reference_semantics(version.graph);
    record.reference_semantics = semantics;
    record.layout = make_layout_snapshot(version);
    record.scene = semantics.scene;
    record.display = semantics.display;
    record.created_at_us = version.created_at_us;
    record.updated_at_us = version.updated_at_us;
    record.audit_count = static_cast<i32>(std::count_if(
        document_->audit_log().begin(),
        document_->audit_log().end(),
        [&version](const WorkingColorAuditEntry& entry) {
            return entry.version_id == version.id;
        }));
    record.recovery_point_count = static_cast<i32>(std::count_if(
        document_->recovery_points().begin(),
        document_->recovery_points().end(),
        [&version](const WorkingColorRecoveryPoint& point) {
            return point.source_version_id == version.id;
        }));
    record.active = version.id == document_->active_version_id();
    record.locked = version.boundary.locked;

    auto manifest = document_->build_bridge_manifest(version.id);
    if (manifest.ok()) {
        record.bridge_count = static_cast<i32>(manifest.value().bindings.size());
        record.unresolved_bridge_count = count_unresolved_bindings(manifest.value());
        record.bridge_contracts_valid = manifest.value().contracts_valid;
        record.bridge_manifest_resolved =
            manifest.value().fully_resolved && manifest.value().contracts_valid;
    }

    auto governance = document_->governance_report(version.id);
    if (governance.ok()) {
        record.bridge_contracts_valid = governance.value().bridge_contracts_valid;
        record.bridge_manifest_resolved = governance.value().bridge_manifest_resolved;
        record.publish_ready = governance.value().publish_ready;
        record.layout_requires_reflow = governance.value().layout.requires_reflow;
        record.compilable = governance.value().compile_status.ok();
    } else {
        auto compiled = compile_working_color_graph(version.graph);
        record.compilable = compiled.ok();
        record.layout_requires_reflow =
            diagnose_working_color_layout(version.graph).requires_reflow;
    }

    return record;
}

Result<WorkingColorDiagnosticRecord>
WorkingColorProductionCoordinator::make_version_diagnostic_record(
    WorkingColorVersionId version_id,
    bool active_version) const {
    HOLA_TRY(ensure_document());

    const auto* version = document_->find_version(version_id);
    if (version == nullptr) {
        return Status::not_found(
            "Working color version not found",
            kWorkingColorProductionDomain);
    }

    WorkingColorDiagnosticRecord record;
    record.subject_kind = WorkingColorDiagnosticSubjectKind::Version;
    record.subject_id = version_id.to_string();
    record.version_id = version_id;
    record.layout = make_layout_snapshot(*version);
    record.recorded_at_us = version->updated_at_us != 0 ? version->updated_at_us : now_us();

    auto diagnostics = document_->diagnose_version(version_id);
    if (!diagnostics.ok()) {
        record.status_message = diagnostics.error().message();
        record.layout_requires_reflow =
            diagnose_working_color_layout(version->graph).requires_reflow;
        auto governance = document_->governance_report(version_id);
        if (governance.ok()) {
            record.unresolved_bridge_count =
                count_unresolved_bindings(governance.value().bridge_manifest);
            record.bridge_contracts_valid = governance.value().bridge_contracts_valid;
            record.bridge_manifest_resolved = governance.value().bridge_manifest_resolved;
            record.publish_ready = governance.value().publish_ready;
        }
        return record;
    }

    record.fingerprint = diagnostics.value().fingerprint;
    record.status_message = diagnostics.value().status.ok()
        ? std::string{}
        : diagnostics.value().status.message();
    record.validation_issue_count =
        static_cast<i32>(diagnostics.value().validation.issues.size());
    record.validation_warning_count =
        count_issues(diagnostics.value().validation, WorkingColorIssueSeverity::Warning);
    record.validation_error_count =
        count_issues(diagnostics.value().validation, WorkingColorIssueSeverity::Error);
    record.recovery_repair_count =
        static_cast<i32>(diagnostics.value().recovery_repairs.size());
    record.compiled = diagnostics.value().compiled;
    record.recovered = diagnostics.value().recovered;
    record.layout_requires_reflow = diagnostics.value().layout.requires_reflow;

    auto governance = document_->governance_report(version_id);
    if (governance.ok()) {
        record.unresolved_bridge_count =
            count_unresolved_bindings(governance.value().bridge_manifest);
        record.bridge_contracts_valid = governance.value().bridge_contracts_valid;
        record.bridge_manifest_resolved = governance.value().bridge_manifest_resolved;
        record.publish_ready = governance.value().publish_ready;
        if (active_version && record.status_message.empty()) {
            record.status_message = governance_status_message(governance.value());
        }
    }

    return record;
}

WorkingColorDiagnosticRecord
WorkingColorProductionCoordinator::make_task_diagnostic_record(
    const WorkingColorTaskRecord& task) const {
    WorkingColorDiagnosticRecord record;
    record.subject_kind = WorkingColorDiagnosticSubjectKind::Task;
    record.subject_id = task.task_id.to_string();
    record.version_id = task.version_id;
    record.fingerprint = task.fingerprint;
    record.status_message = task.status_message;
    record.recorded_at_us = task.finished_at_us != 0
        ? task.finished_at_us
        : (task.started_at_us != 0 ? task.started_at_us : task.created_at_us);
    record.validation_issue_count = task.validation_issue_count;
    record.validation_warning_count = task.validation_warning_count;
    record.validation_error_count = task.validation_error_count;
    record.recovery_repair_count = task.recovery_repair_count;
    record.compiled = task.batch_task
        ? (task.compiled ||
           task.state == WorkingColorBackgroundTaskState::Completed)
        : task.compiled;
    record.recovered = task.recovered;
    record.layout_requires_reflow = task.layout_requires_reflow;
    record.unresolved_bridge_count = task.unresolved_bridge_count;
    record.bridge_contracts_valid = task.bridge_contracts_valid;
    record.bridge_manifest_resolved = task.bridge_manifest_resolved;
    record.publish_ready = task.publish_ready;

    if (record.status_message.empty()) {
        record.status_message = task.last_error.empty()
            ? task_state_name(task.state)
            : task.last_error;
    }

    if (!task.batch_task &&
        task.unresolved_bridge_count == 0 &&
        task.bridge_contracts_valid &&
        !task.bridge_manifest_resolved &&
        !task.publish_ready &&
        document_ &&
        !task.version_id.is_nil()) {
        auto governance = document_->governance_report(task.version_id);
        if (governance.ok()) {
            record.unresolved_bridge_count =
                count_unresolved_bindings(governance.value().bridge_manifest);
            record.bridge_contracts_valid = governance.value().bridge_contracts_valid;
            record.bridge_manifest_resolved = governance.value().bridge_manifest_resolved;
            record.publish_ready = governance.value().publish_ready;
        }
    }
    if (document_ && !task.version_id.is_nil()) {
        record.layout = make_version_layout_snapshot(document_->find_version(task.version_id));
    }
    return record;
}

Result<void> WorkingColorProductionCoordinator::refresh_core_module_record(
    core::LifecycleKernel& lifecycle_kernel,
    const WorkingColorProductionSnapshot& snapshot,
    const WorkingColorProductionSyncOptions& options) const {
    if (!options.update_module_record) {
        return {};
    }

    core::ModuleAssemblyRecord record;
    record.key = options.module_record_key.empty()
        ? "color.working.production"
        : options.module_record_key;
    record.module = options.workspace.module.empty()
        ? "color"
        : options.workspace.module;
    record.component = "working_color_production";
    record.state = module_state_for_snapshot(snapshot);
    const auto session_layout_summary = summarize_layout_snapshots(snapshot.session_layouts);
    record.required = false;
    record.detail =
        (snapshot.active_governance_status.empty()
            ? std::string("working_color")
            : snapshot.active_governance_status)
        + " versions=" + std::to_string(snapshot.versions.size())
        + " sessions=" + std::to_string(snapshot.sessions.size())
        + " dirty_sessions=" + std::to_string(snapshot.dirty_session_count)
        + " recoverable_sessions=" + std::to_string(snapshot.recoverable_session_count)
        + " pending=" + std::to_string(snapshot.pending_task_count)
        + " completed=" + std::to_string(snapshot.completed_task_count)
        + " failed=" + std::to_string(snapshot.failed_task_count)
        + " cancelled=" + std::to_string(snapshot.cancelled_task_count)
        + " audit_events=" + std::to_string(snapshot.audit_summary.event_count)
        + " batch_renders=" + std::to_string(snapshot.audit_summary.batch_render_count)
        + " layout_reflow=" + std::string(snapshot.active_layout.diagnostics.requires_reflow ? "true" : "false")
        + " session_layout_reflows=" + std::to_string(session_layout_summary.reflow_count)
        + " active_layout_auto=" + std::to_string(snapshot.active_layout.diagnostics.auto_layout_candidates)
        + " active_layout_overlaps=" + std::to_string(snapshot.active_layout.diagnostics.overlapping_node_pairs)
        + " unresolved_bridges=" + std::to_string(snapshot.unresolved_bridge_count)
        + " bridge_contracts_valid="
        + std::string(snapshot.active_bridge_contracts_valid ? "true" : "false");
    return lifecycle_kernel.upsert_module_record(std::move(record));
}

namespace {

Result<WorkingColorPipelineDocument> build_staged_document_from_session_snapshot(
    const WorkingColorSessionSnapshot& snapshot,
    const WorkingColorPipelineDocument& source_document,
    std::string summary) {
    WorkingColorPipelineDocument staged_document("Working Color Production Session");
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

WorkingColorTaskRecord make_task_record(
    const WorkingColorBackgroundTask& meta,
    const WorkingColorPipelineDocument* document,
    std::string actor,
    bool batch_task,
    const std::shared_ptr<WorkingColorBatchReport>& batch_report,
    const std::shared_ptr<WorkingColorDiagnosticsSnapshot>& diagnostics) {
    WorkingColorTaskRecord record;
    record.task_id = meta.id;
    record.version_id = meta.version_id;
    record.name = meta.name;
    record.state = meta.state;
    record.actor = normalize_actor(std::move(actor));
    record.created_at_us = meta.created_at_us;
    record.started_at_us = meta.started_at_us;
    record.finished_at_us = meta.finished_at_us;
    record.progress = meta.progress;
    record.batch_task = batch_task;
    record.last_error = meta.last_error;
    record.status_message = meta.last_error.empty()
        ? task_state_name(meta.state)
        : meta.last_error;

    if (task_state_is_terminal(meta.state)) {
        if (diagnostics) {
            record.fingerprint = diagnostics->fingerprint;
            record.status_message = diagnostics->status.ok()
                ? std::string{}
                : diagnostics->status.message();
            record.validation_issue_count =
                static_cast<i32>(diagnostics->validation.issues.size());
            record.validation_warning_count =
                count_issues(diagnostics->validation, WorkingColorIssueSeverity::Warning);
            record.validation_error_count =
                count_issues(diagnostics->validation, WorkingColorIssueSeverity::Error);
            record.recovery_repair_count =
                static_cast<i32>(diagnostics->recovery_repairs.size());
            record.compiled = diagnostics->compiled;
            record.recovered = diagnostics->recovered;
            record.layout_requires_reflow = diagnostics->layout.requires_reflow;
        }

        if (batch_report) {
            record.status_message = batch_report->status.ok()
                ? std::string{}
                : batch_report->status.message();
            record.batch_total_items = batch_report->total_items;
            record.batch_succeeded_items = batch_report->succeeded;
            record.batch_failed_items = batch_report->failed;
        }
    }

    if (document != nullptr && !meta.version_id.is_nil()) {
        if (const auto* version = document->find_version(meta.version_id);
            version != nullptr && record.fingerprint.empty()) {
            record.fingerprint = version->fingerprint;
        }

        auto governance = document->governance_report(meta.version_id);
        if (governance.ok()) {
            record.unresolved_bridge_count =
                count_unresolved_bindings(governance.value().bridge_manifest);
            record.bridge_contracts_valid = governance.value().bridge_contracts_valid;
            record.bridge_manifest_resolved = governance.value().bridge_manifest_resolved;
            record.publish_ready = governance.value().publish_ready;

            if (!diagnostics) {
                record.validation_issue_count =
                    static_cast<i32>(governance.value().validation.issues.size());
                record.validation_warning_count = count_issues(
                    governance.value().validation,
                    WorkingColorIssueSeverity::Warning);
                record.validation_error_count = count_issues(
                    governance.value().validation,
                    WorkingColorIssueSeverity::Error);
                record.layout_requires_reflow = governance.value().layout.requires_reflow;
                record.compiled = governance.value().compile_status.ok();
            }
        }
    }

    if (record.status_message.empty()) {
        record.status_message = meta.last_error.empty()
            ? task_state_name(meta.state)
            : meta.last_error;
    }
    return record;
}

Result<WorkingColorDiagnosticRecord> make_session_diagnostic_record(
    const WorkingColorWorkflowSession& session) {
    auto session_snapshot = session.snapshot();
    if (!session_snapshot.ok()) {
        return session_snapshot.error();
    }

    WorkingColorDiagnosticRecord record;
    record.subject_kind = WorkingColorDiagnosticSubjectKind::Session;
    record.subject_id = session.id().to_string();
    record.version_id = session_snapshot.value().base_version_id;
    record.fingerprint = session_snapshot.value().fingerprint;
    record.layout = make_layout_snapshot(
        WorkingColorLayoutSubjectKind::Session,
        session_snapshot.value().base_version_id,
        session_snapshot.value().session_id,
        session_snapshot.value().fingerprint,
        session_snapshot.value().graph);
    record.recorded_at_us = now_us();
    record.validation_issue_count =
        static_cast<i32>(session_snapshot.value().validation.issues.size());
    record.validation_warning_count =
        count_issues(session_snapshot.value().validation, WorkingColorIssueSeverity::Warning);
    record.validation_error_count =
        count_issues(session_snapshot.value().validation, WorkingColorIssueSeverity::Error);
    record.layout_requires_reflow = session_snapshot.value().layout.requires_reflow;

    if (session_snapshot.value().diagnostics.has_value()) {
        const auto& diagnostics = session_snapshot.value().diagnostics.value();
        record.fingerprint = diagnostics.fingerprint;
        record.status_message = diagnostics.status.ok()
            ? std::string{}
            : diagnostics.status.message();
        record.validation_issue_count = static_cast<i32>(diagnostics.validation.issues.size());
        record.validation_warning_count =
            count_issues(diagnostics.validation, WorkingColorIssueSeverity::Warning);
        record.validation_error_count =
            count_issues(diagnostics.validation, WorkingColorIssueSeverity::Error);
        record.recovery_repair_count =
            static_cast<i32>(diagnostics.recovery_repairs.size());
        record.compiled = diagnostics.compiled;
        record.recovered = diagnostics.recovered;
        record.layout_requires_reflow = diagnostics.layout.requires_reflow;
    } else {
        const auto compiled = compile_working_color_graph(session_snapshot.value().graph);
        record.compiled = compiled.ok();
        if (!compiled.ok()) {
            record.status_message = compiled.error().message();
        } else if (session_snapshot.value().layout.requires_reflow) {
            record.status_message = "layout requires reflow";
        } else if (record.validation_error_count > 0) {
            record.status_message = "validation failed";
        } else {
            record.status_message = session_state_name(session.state());
        }
    }

    if (auto document = session.document(); document != nullptr) {
        auto staged_document = build_staged_document_from_session_snapshot(
            session_snapshot.value(),
            *document,
            "Working color production session diagnostics");
        if (staged_document.ok()) {
            auto governance = staged_document.value().governance_report(
                staged_document.value().active_version_id());
            if (governance.ok()) {
                record.unresolved_bridge_count =
                    count_unresolved_bindings(governance.value().bridge_manifest);
                record.bridge_contracts_valid = governance.value().bridge_contracts_valid;
                record.bridge_manifest_resolved = governance.value().bridge_manifest_resolved;
                record.publish_ready = governance.value().publish_ready;
            }
        }
    }

    return record;
}

bool skip_if_nested(JsonReader& reader, JsonReader::Token tok) {
    if (tok == JsonReader::Token::ObjectBegin || tok == JsonReader::Token::ArrayBegin) {
        return reader.skip_value().ok();
    }
    return false;
}

template <typename Id>
Result<Id> parse_typed_id(std::string_view text, std::string_view field_name) {
    auto parsed = Id::parse(text);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid typed id for ") + std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return parsed.value();
}

Result<StableId> parse_stable_id(std::string_view text, std::string_view field_name) {
    auto parsed = StableId::parse(text, kWorkingColorProductionDomain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid stable id for ") + std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return parsed.value();
}

template <typename Id>
std::string typed_id_to_string(const Id& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

template <typename Id>
Result<Id> parse_typed_id_or_nil(std::string_view text, std::string_view field_name) {
    if (text.empty()) {
        return Id{};
    }
    return parse_typed_id<Id>(text, field_name);
}

Result<StableId> parse_stable_id_or_nil(std::string_view text,
                                        std::string_view field_name) {
    if (text.empty()) {
        return StableId{};
    }
    return parse_stable_id(text, field_name);
}

Result<SemanticVersion> parse_semantic_version(std::string_view text,
                                               std::string_view field_name) {
    auto parsed = SemanticVersion::parse(text, kWorkingColorProductionDomain);
    if (!parsed.ok()) {
        return Status::parse_error(
            std::string("invalid semantic version for ") + std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return parsed.value();
}

Result<WorkingColorReferenceSource> parse_reference_source(i64 value,
                                                           std::string_view field_name) {
    if (value < static_cast<i64>(WorkingColorReferenceSource::Unknown) ||
        value > static_cast<i64>(WorkingColorReferenceSource::OutputEndpoint)) {
        return Status::parse_error(
            std::string("unsupported reference source for ") + std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return static_cast<WorkingColorReferenceSource>(value);
}

Result<WorkingColorReferenceMode> parse_reference_mode(i64 value,
                                                       std::string_view field_name) {
    if (value < static_cast<i64>(WorkingColorReferenceMode::Auto) ||
        value > static_cast<i64>(WorkingColorReferenceMode::Explicit)) {
        return Status::parse_error(
            std::string("unsupported reference mode for ") + std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return static_cast<WorkingColorReferenceMode>(value);
}

Result<WorkingColorNodeKind> parse_node_kind(i64 value,
                                             std::string_view field_name) {
    if (value < static_cast<i64>(WorkingColorNodeKind::InputEndpoint) ||
        value > static_cast<i64>(WorkingColorNodeKind::Bridge)) {
        return Status::parse_error(
            std::string("unsupported node kind for ") + std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return static_cast<WorkingColorNodeKind>(value);
}

Result<WorkingColorNodePlacementMode> parse_placement_mode(
    i64 value,
    std::string_view field_name) {
    if (value < static_cast<i64>(WorkingColorNodePlacementMode::Auto) ||
        value > static_cast<i64>(WorkingColorNodePlacementMode::Manual)) {
        return Status::parse_error(
            std::string("unsupported placement mode for ") + std::string(field_name),
            kWorkingColorProductionDomain);
    }
    return static_cast<WorkingColorNodePlacementMode>(value);
}

template <typename T, typename WriterFn>
void write_object_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<T>& items,
                        WriterFn&& writer_fn) {
    writer.key(std::string(key));
    writer.begin_array();
    for (const auto& item : items) {
        writer_fn(writer, item);
    }
    writer.end_array();
}

template <typename T, typename ReaderFn>
Result<void> read_object_array(JsonReader& reader,
                               std::vector<T>* items,
                               std::string_view field_name,
                               ReaderFn&& reader_fn) {
    if (items == nullptr) {
        return Status::invalid_argument(
            "working color array output cannot be null",
            kWorkingColorProductionDomain);
    }

    items->clear();
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ArrayEnd) {
            break;
        }
        if (tok != JsonReader::Token::ObjectBegin) {
            return Status::parse_error(
                std::string(field_name) + " expected object",
                kWorkingColorProductionDomain);
        }

        auto item = reader_fn(reader);
        if (!item.ok()) {
            return item.error();
        }
        items->push_back(std::move(item.value()));
    }
    return {};
}

void write_node_placement(JsonWriter& writer, const WorkingColorNodePlacement& placement) {
    writer.begin_object();
    writer.write("x", placement.x);
    writer.write("y", placement.y);
    writer.write("width", placement.width);
    writer.write("height", placement.height);
    writer.write("column", static_cast<i64>(placement.column));
    writer.write("row", static_cast<i64>(placement.row));
    writer.write("sort_key", static_cast<i64>(placement.sort_key));
    writer.write("mode", static_cast<i64>(placement.mode));
    writer.write("mode_explicit", placement.mode_explicit);
    writer.end_object();
}

Result<WorkingColorNodePlacement> read_node_placement(JsonReader& reader) {
    WorkingColorNodePlacement placement;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color node placement expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "x" && tok == JsonReader::Token::Number) {
            placement.x = static_cast<f32>(reader.number_value());
        } else if (key == "y" && tok == JsonReader::Token::Number) {
            placement.y = static_cast<f32>(reader.number_value());
        } else if (key == "width" && tok == JsonReader::Token::Number) {
            placement.width = static_cast<f32>(reader.number_value());
        } else if (key == "height" && tok == JsonReader::Token::Number) {
            placement.height = static_cast<f32>(reader.number_value());
        } else if (key == "column" && tok == JsonReader::Token::Number) {
            placement.column = static_cast<i32>(reader.integer_value());
        } else if (key == "row" && tok == JsonReader::Token::Number) {
            placement.row = static_cast<i32>(reader.integer_value());
        } else if (key == "sort_key" && tok == JsonReader::Token::Number) {
            placement.sort_key = static_cast<i32>(reader.integer_value());
        } else if (key == "mode" && tok == JsonReader::Token::Number) {
            auto parsed = parse_placement_mode(reader.integer_value(), key);
            if (!parsed.ok()) {
                return parsed.error();
            }
            placement.mode = parsed.value();
        } else if (key == "mode_explicit" && tok == JsonReader::Token::Bool) {
            placement.mode_explicit = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return placement;
}

void write_layout_diagnostics(JsonWriter& writer,
                              const WorkingColorLayoutDiagnostics& diagnostics) {
    writer.begin_object();
    writer.write("node_count", static_cast<i64>(diagnostics.node_count));
    writer.write("explicitly_positioned_nodes",
                 static_cast<i64>(diagnostics.explicitly_positioned_nodes));
    writer.write("auto_layout_candidates",
                 static_cast<i64>(diagnostics.auto_layout_candidates));
    writer.write("duplicate_grid_slots",
                 static_cast<i64>(diagnostics.duplicate_grid_slots));
    writer.write("overlapping_node_pairs",
                 static_cast<i64>(diagnostics.overlapping_node_pairs));
    writer.write("backflow_edges", static_cast<i64>(diagnostics.backflow_edges));
    writer.write("undersized_nodes", static_cast<i64>(diagnostics.undersized_nodes));
    writer.write("requires_reflow", diagnostics.requires_reflow);
    writer.end_object();
}

Result<WorkingColorLayoutDiagnostics> read_layout_diagnostics(JsonReader& reader) {
    WorkingColorLayoutDiagnostics diagnostics;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color layout diagnostics expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "node_count" && tok == JsonReader::Token::Number) {
            diagnostics.node_count = static_cast<i32>(reader.integer_value());
        } else if (key == "explicitly_positioned_nodes" && tok == JsonReader::Token::Number) {
            diagnostics.explicitly_positioned_nodes = static_cast<i32>(reader.integer_value());
        } else if (key == "auto_layout_candidates" && tok == JsonReader::Token::Number) {
            diagnostics.auto_layout_candidates = static_cast<i32>(reader.integer_value());
        } else if (key == "duplicate_grid_slots" && tok == JsonReader::Token::Number) {
            diagnostics.duplicate_grid_slots = static_cast<i32>(reader.integer_value());
        } else if (key == "overlapping_node_pairs" && tok == JsonReader::Token::Number) {
            diagnostics.overlapping_node_pairs = static_cast<i32>(reader.integer_value());
        } else if (key == "backflow_edges" && tok == JsonReader::Token::Number) {
            diagnostics.backflow_edges = static_cast<i32>(reader.integer_value());
        } else if (key == "undersized_nodes" && tok == JsonReader::Token::Number) {
            diagnostics.undersized_nodes = static_cast<i32>(reader.integer_value());
        } else if (key == "requires_reflow" && tok == JsonReader::Token::Bool) {
            diagnostics.requires_reflow = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return diagnostics;
}

void write_node_position_record(JsonWriter& writer,
                                const WorkingColorNodePositionRecord& record) {
    writer.begin_object();
    writer.write("node_id", typed_id_to_string(record.node_id));
    writer.write("name", record.name);
    writer.write("kind", static_cast<i64>(record.kind));
    writer.key("placement");
    write_node_placement(writer, record.placement);
    writer.write("incoming_edge_count", static_cast<i64>(record.incoming_edge_count));
    writer.write("outgoing_edge_count", static_cast<i64>(record.outgoing_edge_count));
    writer.write("enabled", record.enabled);
    writer.end_object();
}

Result<WorkingColorNodePositionRecord> read_node_position_record(JsonReader& reader) {
    WorkingColorNodePositionRecord record;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color node position record expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "node_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorNodeId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.node_id = parsed.value();
        } else if (key == "name" && tok == JsonReader::Token::String) {
            record.name = std::string(reader.string_value());
        } else if (key == "kind" && tok == JsonReader::Token::Number) {
            auto parsed = parse_node_kind(reader.integer_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.kind = parsed.value();
        } else if (key == "placement" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_node_placement(reader);
            if (!parsed.ok()) return parsed.error();
            record.placement = parsed.value();
        } else if (key == "incoming_edge_count" && tok == JsonReader::Token::Number) {
            record.incoming_edge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "outgoing_edge_count" && tok == JsonReader::Token::Number) {
            record.outgoing_edge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "enabled" && tok == JsonReader::Token::Bool) {
            record.enabled = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return record;
}

void write_layout_snapshot(JsonWriter& writer, const WorkingColorLayoutSnapshot& snapshot) {
    writer.begin_object();
    writer.write("subject_kind", static_cast<i64>(snapshot.subject_kind));
    writer.write("version_id", typed_id_to_string(snapshot.version_id));
    writer.write("session_id", typed_id_to_string(snapshot.session_id));
    writer.write("fingerprint", snapshot.fingerprint);
    writer.key("diagnostics");
    write_layout_diagnostics(writer, snapshot.diagnostics);
    write_object_array(writer, "nodes", snapshot.nodes, write_node_position_record);
    writer.end_object();
}

Result<WorkingColorLayoutSnapshot> read_layout_snapshot(JsonReader& reader) {
    WorkingColorLayoutSnapshot snapshot;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color layout snapshot expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "subject_kind" && tok == JsonReader::Token::Number) {
            auto parsed = parse_layout_subject_kind(reader.integer_value(), key);
            if (!parsed.ok()) return parsed.error();
            snapshot.subject_kind = parsed.value();
        } else if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            snapshot.version_id = parsed.value();
        } else if (key == "session_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorSessionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            snapshot.session_id = parsed.value();
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            snapshot.fingerprint = std::string(reader.string_value());
        } else if (key == "diagnostics" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_layout_diagnostics(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.diagnostics = parsed.value();
        } else if (key == "nodes" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &snapshot.nodes,
                key,
                read_node_position_record);
            if (!parsed.ok()) return parsed.error();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return snapshot;
}

void write_session_record(JsonWriter& writer, const WorkingColorSessionRecord& record) {
    writer.begin_object();
    writer.write("session_id", typed_id_to_string(record.session_id));
    writer.write("document_id", typed_id_to_string(record.document_id));
    writer.write("base_version_id", typed_id_to_string(record.base_version_id));
    writer.key("reference_semantics");
    write_reference_semantics_summary(writer, record.reference_semantics);
    writer.write("state", static_cast<i64>(record.state));
    writer.write("fingerprint", record.fingerprint);
    writer.write("last_status_message", record.last_status_message);
    writer.write("validation_issue_count", static_cast<i64>(record.validation_issue_count));
    writer.write("validation_warning_count", static_cast<i64>(record.validation_warning_count));
    writer.write("validation_error_count", static_cast<i64>(record.validation_error_count));
    writer.write("recovery_repair_count", static_cast<i64>(record.recovery_repair_count));
    writer.write("unresolved_bridge_count", static_cast<i64>(record.unresolved_bridge_count));
    writer.write("dirty", record.dirty);
    writer.write("diagnosed", record.diagnosed);
    writer.write("recoverable", record.recoverable);
    writer.write("bridge_contracts_valid", record.bridge_contracts_valid);
    writer.write("bridge_manifest_resolved", record.bridge_manifest_resolved);
    writer.write("publish_ready", record.publish_ready);
    writer.end_object();
}

Result<WorkingColorSessionRecord> read_session_record(JsonReader& reader) {
    WorkingColorSessionRecord record;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color session record expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "session_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorSessionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.session_id = parsed.value();
        } else if (key == "document_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.document_id = parsed.value();
        } else if (key == "base_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.base_version_id = parsed.value();
        } else if (key == "reference_semantics" && tok == JsonReader::Token::ObjectBegin) {
            auto semantics = read_reference_semantics_summary(reader);
            if (!semantics.ok()) return semantics.error();
            record.reference_semantics = std::move(semantics.value());
        } else if (key == "state" && tok == JsonReader::Token::Number) {
            record.state = static_cast<WorkingColorSessionState>(reader.integer_value());
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            record.fingerprint = std::string(reader.string_value());
        } else if (key == "last_status_message" && tok == JsonReader::Token::String) {
            record.last_status_message = std::string(reader.string_value());
        } else if (key == "validation_issue_count" && tok == JsonReader::Token::Number) {
            record.validation_issue_count = static_cast<i32>(reader.integer_value());
        } else if (key == "validation_warning_count" && tok == JsonReader::Token::Number) {
            record.validation_warning_count = static_cast<i32>(reader.integer_value());
        } else if (key == "validation_error_count" && tok == JsonReader::Token::Number) {
            record.validation_error_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recovery_repair_count" && tok == JsonReader::Token::Number) {
            record.recovery_repair_count = static_cast<i32>(reader.integer_value());
        } else if (key == "unresolved_bridge_count" && tok == JsonReader::Token::Number) {
            record.unresolved_bridge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "dirty" && tok == JsonReader::Token::Bool) {
            record.dirty = reader.bool_value();
        } else if (key == "diagnosed" && tok == JsonReader::Token::Bool) {
            record.diagnosed = reader.bool_value();
        } else if (key == "recoverable" && tok == JsonReader::Token::Bool) {
            record.recoverable = reader.bool_value();
        } else if (key == "bridge_contracts_valid" && tok == JsonReader::Token::Bool) {
            record.bridge_contracts_valid = reader.bool_value();
        } else if (key == "bridge_manifest_resolved" && tok == JsonReader::Token::Bool) {
            record.bridge_manifest_resolved = reader.bool_value();
        } else if (key == "publish_ready" && tok == JsonReader::Token::Bool) {
            record.publish_ready = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return record;
}

void write_task_record(JsonWriter& writer, const WorkingColorTaskRecord& record) {
    writer.begin_object();
    writer.write("task_id", typed_id_to_string(record.task_id));
    writer.write("version_id", typed_id_to_string(record.version_id));
    writer.write("name", record.name);
    writer.write("state", static_cast<i64>(record.state));
    writer.write("actor", record.actor);
    writer.write("created_at_us", record.created_at_us);
    writer.write("started_at_us", record.started_at_us);
    writer.write("finished_at_us", record.finished_at_us);
    writer.write("progress", record.progress);
    writer.write("fingerprint", record.fingerprint);
    writer.write("status_message", record.status_message);
    writer.write("validation_issue_count", static_cast<i64>(record.validation_issue_count));
    writer.write(
        "validation_warning_count",
        static_cast<i64>(record.validation_warning_count));
    writer.write("validation_error_count", static_cast<i64>(record.validation_error_count));
    writer.write("recovery_repair_count", static_cast<i64>(record.recovery_repair_count));
    writer.write("batch_total_items", static_cast<i64>(record.batch_total_items));
    writer.write(
        "batch_succeeded_items",
        static_cast<i64>(record.batch_succeeded_items));
    writer.write("batch_failed_items", static_cast<i64>(record.batch_failed_items));
    writer.write("compiled", record.compiled);
    writer.write("recovered", record.recovered);
    writer.write("layout_requires_reflow", record.layout_requires_reflow);
    writer.write(
        "unresolved_bridge_count",
        static_cast<i64>(record.unresolved_bridge_count));
    writer.write("bridge_contracts_valid", record.bridge_contracts_valid);
    writer.write("bridge_manifest_resolved", record.bridge_manifest_resolved);
    writer.write("publish_ready", record.publish_ready);
    writer.write("batch_task", record.batch_task);
    writer.write("last_error", record.last_error);
    writer.end_object();
}

Result<WorkingColorTaskRecord> read_task_record(JsonReader& reader) {
    WorkingColorTaskRecord record;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color task record expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "task_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorTaskId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.task_id = parsed.value();
        } else if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.version_id = parsed.value();
        } else if (key == "name" && tok == JsonReader::Token::String) {
            record.name = std::string(reader.string_value());
        } else if (key == "state" && tok == JsonReader::Token::Number) {
            record.state = static_cast<WorkingColorBackgroundTaskState>(reader.integer_value());
        } else if (key == "actor" && tok == JsonReader::Token::String) {
            record.actor = std::string(reader.string_value());
        } else if (key == "created_at_us" && tok == JsonReader::Token::Number) {
            record.created_at_us = reader.integer_value();
        } else if (key == "started_at_us" && tok == JsonReader::Token::Number) {
            record.started_at_us = reader.integer_value();
        } else if (key == "finished_at_us" && tok == JsonReader::Token::Number) {
            record.finished_at_us = reader.integer_value();
        } else if (key == "progress" && tok == JsonReader::Token::Number) {
            record.progress = static_cast<f32>(reader.number_value());
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            record.fingerprint = std::string(reader.string_value());
        } else if (key == "status_message" && tok == JsonReader::Token::String) {
            record.status_message = std::string(reader.string_value());
        } else if (key == "validation_issue_count" && tok == JsonReader::Token::Number) {
            record.validation_issue_count = static_cast<i32>(reader.integer_value());
        } else if (key == "validation_warning_count" && tok == JsonReader::Token::Number) {
            record.validation_warning_count = static_cast<i32>(reader.integer_value());
        } else if (key == "validation_error_count" && tok == JsonReader::Token::Number) {
            record.validation_error_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recovery_repair_count" && tok == JsonReader::Token::Number) {
            record.recovery_repair_count = static_cast<i32>(reader.integer_value());
        } else if (key == "batch_total_items" && tok == JsonReader::Token::Number) {
            record.batch_total_items = static_cast<i32>(reader.integer_value());
        } else if (key == "batch_succeeded_items" && tok == JsonReader::Token::Number) {
            record.batch_succeeded_items = static_cast<i32>(reader.integer_value());
        } else if (key == "batch_failed_items" && tok == JsonReader::Token::Number) {
            record.batch_failed_items = static_cast<i32>(reader.integer_value());
        } else if (key == "compiled" && tok == JsonReader::Token::Bool) {
            record.compiled = reader.bool_value();
        } else if (key == "recovered" && tok == JsonReader::Token::Bool) {
            record.recovered = reader.bool_value();
        } else if (key == "layout_requires_reflow" && tok == JsonReader::Token::Bool) {
            record.layout_requires_reflow = reader.bool_value();
        } else if (key == "unresolved_bridge_count" && tok == JsonReader::Token::Number) {
            record.unresolved_bridge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "bridge_contracts_valid" && tok == JsonReader::Token::Bool) {
            record.bridge_contracts_valid = reader.bool_value();
        } else if (key == "bridge_manifest_resolved" && tok == JsonReader::Token::Bool) {
            record.bridge_manifest_resolved = reader.bool_value();
        } else if (key == "publish_ready" && tok == JsonReader::Token::Bool) {
            record.publish_ready = reader.bool_value();
        } else if (key == "batch_task" && tok == JsonReader::Token::Bool) {
            record.batch_task = reader.bool_value();
        } else if (key == "last_error" && tok == JsonReader::Token::String) {
            record.last_error = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return record;
}

void write_scene_reference_summary(JsonWriter& writer,
                                   const WorkingColorSceneReferenceConfig& scene) {
    writer.begin_object();
    writer.write("mode", static_cast<i64>(scene.mode));
    writer.write("source", static_cast<i64>(scene.source));
    writer.write("source_node", typed_id_to_string(scene.source_node));
    writer.write("color_space", static_cast<i64>(scene.color_space));
    writer.write("transfer", static_cast<i64>(scene.transfer));
    writer.end_object();
}

Result<WorkingColorSceneReferenceConfig> read_scene_reference_summary(JsonReader& reader) {
    WorkingColorSceneReferenceConfig scene;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color version scene summary expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "mode" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_mode(reader.integer_value(), "scene.mode");
            if (!parsed.ok()) {
                return parsed.error();
            }
            scene.mode = parsed.value();
        } else if (key == "source" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_source(reader.integer_value(), "scene.source");
            if (!parsed.ok()) {
                return parsed.error();
            }
            scene.source = parsed.value();
        } else if (key == "source_node" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorNodeId>(
                reader.string_value(),
                "scene.source_node");
            if (!parsed.ok()) {
                return parsed.error();
            }
            scene.source_node = parsed.value();
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            scene.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            scene.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return scene;
}

void write_display_reference_summary(JsonWriter& writer,
                                     const WorkingColorDisplayReferenceConfig& display) {
    writer.begin_object();
    writer.write("mode", static_cast<i64>(display.mode));
    writer.write("source", static_cast<i64>(display.source));
    writer.write("source_node", typed_id_to_string(display.source_node));
    writer.write("profile_name", display.profile_name);
    writer.write("color_space", static_cast<i64>(display.color_space));
    writer.write("transfer", static_cast<i64>(display.transfer));
    writer.write("peak_luminance", display.peak_luminance);
    writer.write("min_luminance", display.min_luminance);
    writer.write("white_point_x", display.white_point_x);
    writer.write("white_point_y", display.white_point_y);
    writer.write("is_hdr", display.is_hdr);
    writer.end_object();
}

Result<WorkingColorDisplayReferenceConfig> read_display_reference_summary(JsonReader& reader) {
    WorkingColorDisplayReferenceConfig display;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color version display summary expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "mode" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_mode(reader.integer_value(), "display.mode");
            if (!parsed.ok()) {
                return parsed.error();
            }
            display.mode = parsed.value();
        } else if (key == "source" && tok == JsonReader::Token::Number) {
            auto parsed = parse_reference_source(reader.integer_value(), "display.source");
            if (!parsed.ok()) {
                return parsed.error();
            }
            display.source = parsed.value();
        } else if (key == "source_node" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorNodeId>(
                reader.string_value(),
                "display.source_node");
            if (!parsed.ok()) {
                return parsed.error();
            }
            display.source_node = parsed.value();
        } else if (key == "profile_name" && tok == JsonReader::Token::String) {
            display.profile_name = std::string(reader.string_value());
        } else if (key == "color_space" && tok == JsonReader::Token::Number) {
            display.color_space = static_cast<ColorSpace>(reader.integer_value());
        } else if (key == "transfer" && tok == JsonReader::Token::Number) {
            display.transfer = static_cast<TransferFunction>(reader.integer_value());
        } else if (key == "peak_luminance" && tok == JsonReader::Token::Number) {
            display.peak_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "min_luminance" && tok == JsonReader::Token::Number) {
            display.min_luminance = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_x" && tok == JsonReader::Token::Number) {
            display.white_point_x = static_cast<f32>(reader.number_value());
        } else if (key == "white_point_y" && tok == JsonReader::Token::Number) {
            display.white_point_y = static_cast<f32>(reader.number_value());
        } else if (key == "is_hdr" && tok == JsonReader::Token::Bool) {
            display.is_hdr = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return display;
}

void write_reference_semantics_summary(JsonWriter& writer,
                                       const WorkingColorReferenceSemantics& semantics) {
    writer.begin_object();
    writer.write("schema_version", semantics.schema_version.to_string());
    writer.key("scene");
    write_scene_reference_summary(writer, semantics.scene);
    writer.key("display");
    write_display_reference_summary(writer, semantics.display);
    writer.end_object();
}

Result<WorkingColorReferenceSemantics> read_reference_semantics_summary(JsonReader& reader) {
    WorkingColorReferenceSemantics semantics;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color reference semantics expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            semantics.schema_version = parsed.value();
        } else if (key == "scene" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_scene_reference_summary(reader);
            if (!parsed.ok()) return parsed.error();
            semantics.scene = parsed.value();
        } else if (key == "display" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_display_reference_summary(reader);
            if (!parsed.ok()) return parsed.error();
            semantics.display = parsed.value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return semantics;
}

void write_workspace_summary(JsonWriter& writer,
                             const WorkingColorWorkspaceDescriptor& descriptor) {
    writer.begin_object();
    writer.write("document_id", typed_id_to_string(descriptor.document_id));
    writer.write("active_version_id", typed_id_to_string(descriptor.active_version_id));
    writer.write("schema_version", descriptor.schema_version.to_string());
    writer.key("active_reference_semantics");
    write_reference_semantics_summary(writer, descriptor.active_reference_semantics);
    writer.write("project_id", stable_id_to_string(descriptor.project_id));
    writer.write("timeline_id", stable_id_to_string(descriptor.timeline_id));
    writer.write("history_id", stable_id_to_string(descriptor.history_id));
    writer.write("delivery_id", stable_id_to_string(descriptor.delivery_id));
    writer.write("binding_key", descriptor.binding_key);
    writer.write("display_name", descriptor.display_name);
    writer.write("primary_path", descriptor.primary_path);
    writer.write("recovery_path", descriptor.recovery_path);
    writer.write("module", descriptor.module);
    writer.write("surface", descriptor.surface);
    writer.write("kind", descriptor.kind);
    writer.write("actor", descriptor.actor);
    writer.write("active_fingerprint", descriptor.active_fingerprint);
    writer.write("version_count", descriptor.version_count);
    writer.write("audit_count", descriptor.audit_count);
    writer.write("recovery_point_count", descriptor.recovery_point_count);
    writer.write("active_updated_at_us", descriptor.active_updated_at_us);
    writer.write("session_count", static_cast<i64>(descriptor.session_count));
    writer.write(
        "dirty_session_count",
        static_cast<i64>(descriptor.dirty_session_count));
    writer.write(
        "recoverable_session_count",
        static_cast<i64>(descriptor.recoverable_session_count));
    writer.write(
        "pending_task_count",
        static_cast<i64>(descriptor.pending_task_count));
    writer.write(
        "failed_task_count",
        static_cast<i64>(descriptor.failed_task_count));
    writer.write(
        "completed_task_count",
        static_cast<i64>(descriptor.completed_task_count));
    writer.write(
        "cancelled_task_count",
        static_cast<i64>(descriptor.cancelled_task_count));
    writer.write(
        "diagnostic_error_count",
        static_cast<i64>(descriptor.diagnostic_error_count));
    writer.write(
        "unresolved_bridge_count",
        static_cast<i64>(descriptor.unresolved_bridge_count));
    writer.write(
        "layout_explicit_node_count",
        static_cast<i64>(descriptor.layout_explicit_node_count));
    writer.write(
        "layout_auto_candidate_count",
        static_cast<i64>(descriptor.layout_auto_candidate_count));
    writer.write(
        "layout_duplicate_slot_count",
        static_cast<i64>(descriptor.layout_duplicate_slot_count));
    writer.write(
        "layout_overlap_count",
        static_cast<i64>(descriptor.layout_overlap_count));
    writer.write(
        "layout_backflow_edge_count",
        static_cast<i64>(descriptor.layout_backflow_edge_count));
    writer.write(
        "layout_undersized_node_count",
        static_cast<i64>(descriptor.layout_undersized_node_count));
    writer.write("active_governance_status", descriptor.active_governance_status);
    writer.write("modified", descriptor.modified);
    writer.write("restore_on_launch", descriptor.restore_on_launch);
    writer.write("write_primary_copy", descriptor.write_primary_copy);
    writer.write("write_recovery_copy", descriptor.write_recovery_copy);
    writer.write("lifecycle_bound", descriptor.lifecycle_bound);
    writer.write("publish_ready", descriptor.publish_ready);
    writer.write(
        "active_bridge_manifest_resolved",
        descriptor.active_bridge_manifest_resolved);
    writer.write(
        "active_bridge_contracts_valid",
        descriptor.active_bridge_contracts_valid);
    writer.write("has_recovery_points", descriptor.has_recovery_points);
    writer.write("layout_requires_reflow", descriptor.layout_requires_reflow);
    writer.end_object();
}

Result<WorkingColorWorkspaceDescriptor> read_workspace_summary(JsonReader& reader) {
    WorkingColorWorkspaceDescriptor descriptor;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color workspace summary expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "document_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.document_id = parsed.value();
        } else if (key == "active_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.active_version_id = parsed.value();
        } else if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.schema_version = parsed.value();
        } else if (key == "active_reference_semantics" &&
                   tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_reference_semantics_summary(reader);
            if (!parsed.ok()) return parsed.error();
            descriptor.active_reference_semantics = std::move(parsed.value());
        } else if ((key == "project_id" || key == "project_route_id") &&
                   tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.project_id = parsed.value();
        } else if ((key == "timeline_id" || key == "timeline_route_id") &&
                   tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.timeline_id = parsed.value();
        } else if ((key == "history_id" || key == "history_route_id") &&
                   tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.history_id = parsed.value();
        } else if ((key == "delivery_id" || key == "delivery_route_id") &&
                   tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            descriptor.delivery_id = parsed.value();
        } else if (key == "binding_key" && tok == JsonReader::Token::String) {
            descriptor.binding_key = std::string(reader.string_value());
        } else if (key == "display_name" && tok == JsonReader::Token::String) {
            descriptor.display_name = std::string(reader.string_value());
        } else if (key == "primary_path" && tok == JsonReader::Token::String) {
            descriptor.primary_path = normalize_workspace_summary_path(reader.string_value());
        } else if (key == "recovery_path" && tok == JsonReader::Token::String) {
            descriptor.recovery_path = normalize_workspace_summary_path(reader.string_value());
        } else if (key == "module" && tok == JsonReader::Token::String) {
            descriptor.module = std::string(reader.string_value());
        } else if (key == "surface" && tok == JsonReader::Token::String) {
            descriptor.surface = std::string(reader.string_value());
        } else if (key == "kind" && tok == JsonReader::Token::String) {
            descriptor.kind = std::string(reader.string_value());
        } else if (key == "actor" && tok == JsonReader::Token::String) {
            descriptor.actor = std::string(reader.string_value());
        } else if (key == "active_fingerprint" && tok == JsonReader::Token::String) {
            descriptor.active_fingerprint = std::string(reader.string_value());
        } else if (key == "version_count" && tok == JsonReader::Token::Number) {
            descriptor.version_count = reader.integer_value();
        } else if (key == "audit_count" && tok == JsonReader::Token::Number) {
            descriptor.audit_count = reader.integer_value();
        } else if (key == "recovery_point_count" && tok == JsonReader::Token::Number) {
            descriptor.recovery_point_count = reader.integer_value();
        } else if (key == "active_updated_at_us" && tok == JsonReader::Token::Number) {
            descriptor.active_updated_at_us = reader.integer_value();
        } else if (key == "session_count" && tok == JsonReader::Token::Number) {
            descriptor.session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "dirty_session_count" && tok == JsonReader::Token::Number) {
            descriptor.dirty_session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recoverable_session_count" && tok == JsonReader::Token::Number) {
            descriptor.recoverable_session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "pending_task_count" && tok == JsonReader::Token::Number) {
            descriptor.pending_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "failed_task_count" && tok == JsonReader::Token::Number) {
            descriptor.failed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "completed_task_count" && tok == JsonReader::Token::Number) {
            descriptor.completed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "cancelled_task_count" && tok == JsonReader::Token::Number) {
            descriptor.cancelled_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "diagnostic_error_count" && tok == JsonReader::Token::Number) {
            descriptor.diagnostic_error_count = static_cast<i32>(reader.integer_value());
        } else if (key == "unresolved_bridge_count" && tok == JsonReader::Token::Number) {
            descriptor.unresolved_bridge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_explicit_node_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_explicit_node_count =
                static_cast<i32>(reader.integer_value());
        } else if (key == "layout_auto_candidate_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_auto_candidate_count =
                static_cast<i32>(reader.integer_value());
        } else if (key == "layout_duplicate_slot_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_duplicate_slot_count =
                static_cast<i32>(reader.integer_value());
        } else if (key == "layout_overlap_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_overlap_count = static_cast<i32>(reader.integer_value());
        } else if (key == "layout_backflow_edge_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_backflow_edge_count =
                static_cast<i32>(reader.integer_value());
        } else if (key == "layout_undersized_node_count" && tok == JsonReader::Token::Number) {
            descriptor.layout_undersized_node_count =
                static_cast<i32>(reader.integer_value());
        } else if (key == "active_governance_status" && tok == JsonReader::Token::String) {
            descriptor.active_governance_status = std::string(reader.string_value());
        } else if (key == "modified" && tok == JsonReader::Token::Bool) {
            descriptor.modified = reader.bool_value();
        } else if (key == "restore_on_launch" && tok == JsonReader::Token::Bool) {
            descriptor.restore_on_launch = reader.bool_value();
        } else if (key == "write_primary_copy" && tok == JsonReader::Token::Bool) {
            descriptor.write_primary_copy = reader.bool_value();
        } else if (key == "write_recovery_copy" && tok == JsonReader::Token::Bool) {
            descriptor.write_recovery_copy = reader.bool_value();
        } else if (key == "lifecycle_bound" && tok == JsonReader::Token::Bool) {
            descriptor.lifecycle_bound = reader.bool_value();
        } else if (key == "publish_ready" && tok == JsonReader::Token::Bool) {
            descriptor.publish_ready = reader.bool_value();
        } else if (key == "active_bridge_manifest_resolved" &&
                   tok == JsonReader::Token::Bool) {
            descriptor.active_bridge_manifest_resolved = reader.bool_value();
        } else if (key == "active_bridge_contracts_valid" &&
                   tok == JsonReader::Token::Bool) {
            descriptor.active_bridge_contracts_valid = reader.bool_value();
        } else if (key == "has_recovery_points" && tok == JsonReader::Token::Bool) {
            descriptor.has_recovery_points = reader.bool_value();
        } else if (key == "layout_requires_reflow" && tok == JsonReader::Token::Bool) {
            descriptor.layout_requires_reflow = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return descriptor;
}

void write_version_record(JsonWriter& writer, const WorkingColorVersionRecord& record) {
    writer.begin_object();
    writer.write("version_id", typed_id_to_string(record.version_id));
    writer.write("lineage_id", stable_id_to_string(record.lineage_id));
    writer.write("object_version_id", stable_id_to_string(record.object_version_id));
    writer.write("parent_version_id", stable_id_to_string(record.parent_version_id));
    writer.write("schema_version", record.schema_version.to_string());
    writer.write("revision", static_cast<i64>(record.revision));
    writer.write("generation", record.generation);
    writer.write("state", static_cast<i64>(record.state));
    writer.write("name", record.name);
    writer.write("summary", record.summary);
    writer.write("fingerprint", record.fingerprint);
    writer.key("reference_semantics");
    write_reference_semantics_summary(writer, record.reference_semantics);
    if (record.layout.has_value()) {
        writer.key("layout");
        write_layout_snapshot(writer, record.layout.value());
    }
    writer.write("created_at_us", record.created_at_us);
    writer.write("updated_at_us", record.updated_at_us);
    writer.write("audit_count", static_cast<i64>(record.audit_count));
    writer.write("recovery_point_count", static_cast<i64>(record.recovery_point_count));
    writer.write("bridge_count", static_cast<i64>(record.bridge_count));
    writer.write("unresolved_bridge_count", static_cast<i64>(record.unresolved_bridge_count));
    writer.write("active", record.active);
    writer.write("locked", record.locked);
    writer.write("bridge_contracts_valid", record.bridge_contracts_valid);
    writer.write("bridge_manifest_resolved", record.bridge_manifest_resolved);
    writer.write("publish_ready", record.publish_ready);
    writer.write("layout_requires_reflow", record.layout_requires_reflow);
    writer.write("compilable", record.compilable);
    writer.end_object();
}

Result<WorkingColorVersionRecord> read_version_record(JsonReader& reader) {
    WorkingColorVersionRecord record;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color version record expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.version_id = parsed.value();
        } else if (key == "lineage_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.lineage_id = parsed.value();
        } else if (key == "object_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.object_version_id = parsed.value();
        } else if (key == "parent_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.parent_version_id = parsed.value();
        } else if (key == "schema_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.schema_version = parsed.value();
        } else if (key == "revision" && tok == JsonReader::Token::Number) {
            record.revision = static_cast<u32>(reader.integer_value());
        } else if (key == "generation" && tok == JsonReader::Token::Number) {
            record.generation = reader.integer_value();
        } else if (key == "state" && tok == JsonReader::Token::Number) {
            record.state = static_cast<WorkingColorVersionState>(reader.integer_value());
        } else if (key == "name" && tok == JsonReader::Token::String) {
            record.name = std::string(reader.string_value());
        } else if (key == "summary" && tok == JsonReader::Token::String) {
            record.summary = std::string(reader.string_value());
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            record.fingerprint = std::string(reader.string_value());
        } else if (key == "reference_semantics" && tok == JsonReader::Token::ObjectBegin) {
            auto semantics = read_reference_semantics_summary(reader);
            if (!semantics.ok()) return semantics.error();
            record.reference_semantics = semantics.value();
        } else if (key == "layout" && tok == JsonReader::Token::ObjectBegin) {
            auto layout = read_layout_snapshot(reader);
            if (!layout.ok()) return layout.error();
            record.layout = std::move(layout.value());
        } else if (key == "scene" && tok == JsonReader::Token::ObjectBegin) {
            auto scene = read_scene_reference_summary(reader);
            if (!scene.ok()) return scene.error();
            record.scene = scene.value();
        } else if (key == "display" && tok == JsonReader::Token::ObjectBegin) {
            auto display = read_display_reference_summary(reader);
            if (!display.ok()) return display.error();
            record.display = display.value();
        } else if (key == "created_at_us" && tok == JsonReader::Token::Number) {
            record.created_at_us = reader.integer_value();
        } else if (key == "updated_at_us" && tok == JsonReader::Token::Number) {
            record.updated_at_us = reader.integer_value();
        } else if (key == "audit_count" && tok == JsonReader::Token::Number) {
            record.audit_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recovery_point_count" && tok == JsonReader::Token::Number) {
            record.recovery_point_count = static_cast<i32>(reader.integer_value());
        } else if (key == "bridge_count" && tok == JsonReader::Token::Number) {
            record.bridge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "unresolved_bridge_count" && tok == JsonReader::Token::Number) {
            record.unresolved_bridge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "active" && tok == JsonReader::Token::Bool) {
            record.active = reader.bool_value();
        } else if (key == "locked" && tok == JsonReader::Token::Bool) {
            record.locked = reader.bool_value();
        } else if (key == "bridge_contracts_valid" && tok == JsonReader::Token::Bool) {
            record.bridge_contracts_valid = reader.bool_value();
        } else if (key == "bridge_manifest_resolved" && tok == JsonReader::Token::Bool) {
            record.bridge_manifest_resolved = reader.bool_value();
        } else if (key == "publish_ready" && tok == JsonReader::Token::Bool) {
            record.publish_ready = reader.bool_value();
        } else if (key == "layout_requires_reflow" && tok == JsonReader::Token::Bool) {
            record.layout_requires_reflow = reader.bool_value();
        } else if (key == "compilable" && tok == JsonReader::Token::Bool) {
            record.compilable = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    synchronize_version_record_reference_semantics(record);
    if (record.layout.has_value()) {
        if (record.layout->subject_kind == WorkingColorLayoutSubjectKind::Version &&
            record.layout->version_id.is_nil()) {
            record.layout->version_id = record.version_id;
        }
        if (record.layout->fingerprint.empty()) {
            record.layout->fingerprint = record.fingerprint;
        }
    }
    return record;
}

void write_diagnostic_record(JsonWriter& writer, const WorkingColorDiagnosticRecord& record) {
    writer.begin_object();
    writer.write("subject_kind", static_cast<i64>(record.subject_kind));
    writer.write("subject_id", record.subject_id);
    writer.write("version_id", typed_id_to_string(record.version_id));
    writer.write("fingerprint", record.fingerprint);
    if (record.layout.has_value()) {
        writer.key("layout");
        write_layout_snapshot(writer, record.layout.value());
    }
    writer.write("status_message", record.status_message);
    writer.write("recorded_at_us", record.recorded_at_us);
    writer.write("validation_issue_count", static_cast<i64>(record.validation_issue_count));
    writer.write("validation_warning_count", static_cast<i64>(record.validation_warning_count));
    writer.write("validation_error_count", static_cast<i64>(record.validation_error_count));
    writer.write("recovery_repair_count", static_cast<i64>(record.recovery_repair_count));
    writer.write("unresolved_bridge_count", static_cast<i64>(record.unresolved_bridge_count));
    writer.write("compiled", record.compiled);
    writer.write("recovered", record.recovered);
    writer.write("layout_requires_reflow", record.layout_requires_reflow);
    writer.write("bridge_contracts_valid", record.bridge_contracts_valid);
    writer.write("bridge_manifest_resolved", record.bridge_manifest_resolved);
    writer.write("publish_ready", record.publish_ready);
    writer.end_object();
}

Result<WorkingColorDiagnosticRecord> read_diagnostic_record(JsonReader& reader) {
    WorkingColorDiagnosticRecord record;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color diagnostic record expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "subject_kind" && tok == JsonReader::Token::Number) {
            record.subject_kind =
                static_cast<WorkingColorDiagnosticSubjectKind>(reader.integer_value());
        } else if (key == "subject_id" && tok == JsonReader::Token::String) {
            record.subject_id = std::string(reader.string_value());
        } else if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.version_id = parsed.value();
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            record.fingerprint = std::string(reader.string_value());
        } else if (key == "layout" && tok == JsonReader::Token::ObjectBegin) {
            auto layout = read_layout_snapshot(reader);
            if (!layout.ok()) return layout.error();
            record.layout = std::move(layout.value());
        } else if (key == "status_message" && tok == JsonReader::Token::String) {
            record.status_message = std::string(reader.string_value());
        } else if (key == "recorded_at_us" && tok == JsonReader::Token::Number) {
            record.recorded_at_us = reader.integer_value();
        } else if (key == "validation_issue_count" && tok == JsonReader::Token::Number) {
            record.validation_issue_count = static_cast<i32>(reader.integer_value());
        } else if (key == "validation_warning_count" && tok == JsonReader::Token::Number) {
            record.validation_warning_count = static_cast<i32>(reader.integer_value());
        } else if (key == "validation_error_count" && tok == JsonReader::Token::Number) {
            record.validation_error_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recovery_repair_count" && tok == JsonReader::Token::Number) {
            record.recovery_repair_count = static_cast<i32>(reader.integer_value());
        } else if (key == "unresolved_bridge_count" && tok == JsonReader::Token::Number) {
            record.unresolved_bridge_count = static_cast<i32>(reader.integer_value());
        } else if (key == "compiled" && tok == JsonReader::Token::Bool) {
            record.compiled = reader.bool_value();
        } else if (key == "recovered" && tok == JsonReader::Token::Bool) {
            record.recovered = reader.bool_value();
        } else if (key == "layout_requires_reflow" && tok == JsonReader::Token::Bool) {
            record.layout_requires_reflow = reader.bool_value();
        } else if (key == "bridge_contracts_valid" && tok == JsonReader::Token::Bool) {
            record.bridge_contracts_valid = reader.bool_value();
        } else if (key == "bridge_manifest_resolved" && tok == JsonReader::Token::Bool) {
            record.bridge_manifest_resolved = reader.bool_value();
        } else if (key == "publish_ready" && tok == JsonReader::Token::Bool) {
            record.publish_ready = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    if (record.layout.has_value()) {
        if (record.layout->version_id.is_nil() && !record.version_id.is_nil()) {
            record.layout->version_id = record.version_id;
        }
        if (record.layout->fingerprint.empty()) {
            record.layout->fingerprint = record.fingerprint;
        }
    }
    return record;
}

void write_recovery_record(JsonWriter& writer, const WorkingColorRecoveryRecord& record) {
    writer.begin_object();
    writer.write("recovery_id", typed_id_to_string(record.recovery_id));
    writer.write("source_version_id", typed_id_to_string(record.source_version_id));
    writer.write("reason", static_cast<i64>(record.reason));
    writer.write("actor", record.actor);
    writer.write("summary", record.summary);
    writer.write("fingerprint", record.fingerprint);
    writer.write("created_at_us", record.created_at_us);
    writer.write("source_version_active", record.source_version_active);
    writer.write("restorable", record.restorable);
    writer.end_object();
}

Result<WorkingColorRecoveryRecord> read_recovery_record(JsonReader& reader) {
    WorkingColorRecoveryRecord record;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color recovery record expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "recovery_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorRecoveryId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.recovery_id = parsed.value();
        } else if (key == "source_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            record.source_version_id = parsed.value();
        } else if (key == "reason" && tok == JsonReader::Token::Number) {
            record.reason = static_cast<WorkingColorRecoveryReason>(reader.integer_value());
        } else if (key == "actor" && tok == JsonReader::Token::String) {
            record.actor = std::string(reader.string_value());
        } else if (key == "summary" && tok == JsonReader::Token::String) {
            record.summary = std::string(reader.string_value());
        } else if (key == "fingerprint" && tok == JsonReader::Token::String) {
            record.fingerprint = std::string(reader.string_value());
        } else if (key == "created_at_us" && tok == JsonReader::Token::Number) {
            record.created_at_us = reader.integer_value();
        } else if (key == "source_version_active" && tok == JsonReader::Token::Bool) {
            record.source_version_active = reader.bool_value();
        } else if (key == "restorable" && tok == JsonReader::Token::Bool) {
            record.restorable = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return record;
}

void write_status(JsonWriter& writer, const Status& status) {
    writer.begin_object();
    writer.write("code", static_cast<i64>(status.code()));
    writer.write("message", status.message());
    writer.write("domain", status.domain());
    writer.end_object();
}

Result<void> read_status(JsonReader& reader, Status* status) {
    if (status == nullptr) {
        return Status::invalid_argument(
            "working color status output cannot be null",
            kWorkingColorProductionDomain);
    }

    StatusCode code = StatusCode::Ok;
    std::string message;
    std::string domain;

    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color status expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "code" && tok == JsonReader::Token::Number) {
            code = static_cast<StatusCode>(reader.integer_value());
        } else if (key == "message" && tok == JsonReader::Token::String) {
            message = std::string(reader.string_value());
        } else if (key == "domain" && tok == JsonReader::Token::String) {
            domain = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    if (code == StatusCode::Ok) {
        return Status{};
    }
    *status = Status(code, std::move(message), std::move(domain));
    return {};
}

void write_object_ref(JsonWriter& writer, const node::ObjectRef& ref) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(ref.kind));
    writer.write("object_id", stable_id_to_string(ref.object_id));
    writer.write("version_id", stable_id_to_string(ref.version_id));
    writer.write("type_name", ref.type_name);
    writer.write("interface_name", ref.interface_name);
    writer.write("external_locator", ref.external_locator);
    writer.end_object();
}

Result<node::ObjectRef> read_object_ref(JsonReader& reader) {
    node::ObjectRef ref;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color object ref expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "kind" && tok == JsonReader::Token::Number) {
            ref.kind = static_cast<node::ObjectKind>(reader.integer_value());
        } else if (key == "object_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            ref.object_id = parsed.value();
        } else if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            ref.version_id = parsed.value();
        } else if (key == "type_name" && tok == JsonReader::Token::String) {
            ref.type_name = std::string(reader.string_value());
        } else if (key == "interface_name" && tok == JsonReader::Token::String) {
            ref.interface_name = std::string(reader.string_value());
        } else if (key == "external_locator" && tok == JsonReader::Token::String) {
            ref.external_locator = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return ref;
}

void write_string_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<std::string>& items) {
    writer.key(key);
    writer.begin_array();
    for (const auto& item : items) {
        writer.value_string(item);
    }
    writer.end_array();
}

Result<std::vector<std::string>> read_string_array(JsonReader& reader,
                                                   std::string_view field_name) {
    std::vector<std::string> items;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ArrayEnd) {
            break;
        }
        if (tok != JsonReader::Token::String) {
            return Status::parse_error(
                std::string(field_name) + " expected string",
                kWorkingColorProductionDomain);
        }
        items.emplace_back(reader.string_value());
    }
    return items;
}

void write_lifecycle_anchor(JsonWriter& writer, const node::LifecycleAnchor& anchor) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(anchor.kind));
    writer.write("object_id", stable_id_to_string(anchor.object_id));
    writer.write("interface_name", anchor.interface_name);
    writer.write("external_locator", anchor.external_locator);
    writer.end_object();
}

Result<node::LifecycleAnchor> read_lifecycle_anchor(JsonReader& reader) {
    node::LifecycleAnchor anchor;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color lifecycle anchor expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "kind" && tok == JsonReader::Token::Number) {
            anchor.kind = static_cast<node::ObjectKind>(reader.integer_value());
        } else if (key == "object_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_stable_id_or_nil(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            anchor.object_id = parsed.value();
        } else if (key == "interface_name" && tok == JsonReader::Token::String) {
            anchor.interface_name = std::string(reader.string_value());
        } else if (key == "external_locator" && tok == JsonReader::Token::String) {
            anchor.external_locator = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return anchor;
}

void write_bridge_contract(JsonWriter& writer, const WorkingColorBridgeContract& contract) {
    writer.begin_object();
    writer.write("contract_key", contract.contract_key);
    writer.write("display_name", contract.display_name);
    writer.write("bridge_key", contract.bridge_key);
    writer.write("source_route", contract.source_route);
    writer.write("target_route", contract.target_route);
    writer.write("source_module", contract.source_module);
    writer.write("target_module", contract.target_module);
    writer.write("payload_kind", contract.payload_kind);
    writer.write("contract_version", contract.contract_version.to_string());
    writer.write("capabilities", static_cast<i64>(contract.capabilities));
    write_string_array(writer, "metadata_keys", contract.metadata_keys);
    write_string_array(writer, "tags", contract.tags);
    writer.write("non_destructive", contract.non_destructive);
    writer.write("audit_required", contract.audit_required);
    writer.write("recoverable", contract.recoverable);
    writer.write("background_dispatch", contract.background_dispatch);
    writer.end_object();
}

Result<WorkingColorBridgeContract> read_bridge_contract(JsonReader& reader) {
    WorkingColorBridgeContract contract;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color bridge contract expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "contract_key" && tok == JsonReader::Token::String) {
            contract.contract_key = std::string(reader.string_value());
        } else if (key == "display_name" && tok == JsonReader::Token::String) {
            contract.display_name = std::string(reader.string_value());
        } else if (key == "bridge_key" && tok == JsonReader::Token::String) {
            contract.bridge_key = std::string(reader.string_value());
        } else if (key == "source_route" && tok == JsonReader::Token::String) {
            contract.source_route = std::string(reader.string_value());
        } else if (key == "target_route" && tok == JsonReader::Token::String) {
            contract.target_route = std::string(reader.string_value());
        } else if (key == "source_module" && tok == JsonReader::Token::String) {
            contract.source_module = std::string(reader.string_value());
        } else if (key == "target_module" && tok == JsonReader::Token::String) {
            contract.target_module = std::string(reader.string_value());
        } else if (key == "payload_kind" && tok == JsonReader::Token::String) {
            contract.payload_kind = std::string(reader.string_value());
        } else if (key == "contract_version" && tok == JsonReader::Token::String) {
            auto parsed = parse_semantic_version(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            contract.contract_version = parsed.value();
        } else if (key == "capabilities" && tok == JsonReader::Token::Number) {
            contract.capabilities =
                static_cast<WorkingColorBridgeCapabilities>(reader.integer_value());
        } else if (key == "metadata_keys" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_string_array(reader, key);
            if (!parsed.ok()) return parsed.error();
            contract.metadata_keys = std::move(parsed.value());
        } else if (key == "tags" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_string_array(reader, key);
            if (!parsed.ok()) return parsed.error();
            contract.tags = std::move(parsed.value());
        } else if (key == "non_destructive" && tok == JsonReader::Token::Bool) {
            contract.non_destructive = reader.bool_value();
        } else if (key == "audit_required" && tok == JsonReader::Token::Bool) {
            contract.audit_required = reader.bool_value();
        } else if (key == "recoverable" && tok == JsonReader::Token::Bool) {
            contract.recoverable = reader.bool_value();
        } else if (key == "background_dispatch" && tok == JsonReader::Token::Bool) {
            contract.background_dispatch = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return contract;
}

void write_bridge_binding(JsonWriter& writer, const WorkingColorBridgeBinding& binding) {
    writer.begin_object();
    writer.write("source_node", typed_id_to_string(binding.source_node));
    writer.write("bridge_key", binding.bridge_key);
    writer.write("source_route", binding.source_route);
    writer.write("target_route", binding.target_route);
    writer.key("source_anchor");
    write_lifecycle_anchor(writer, binding.source_anchor);
    writer.key("target_anchor");
    write_lifecycle_anchor(writer, binding.target_anchor);
    writer.key("contract");
    write_bridge_contract(writer, binding.contract);
    writer.key("status");
    write_status(writer, binding.status);
    writer.write("payload", binding.payload);
    writer.write("resolved", binding.resolved);
    writer.write("publish_blocking", binding.publish_blocking);
    writer.write("audit_required", binding.audit_required);
    writer.write("recoverable", binding.recoverable);
    writer.end_object();
}

Result<WorkingColorBridgeBinding> read_bridge_binding(JsonReader& reader) {
    WorkingColorBridgeBinding binding;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color bridge binding expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "source_node" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorNodeId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            binding.source_node = parsed.value();
        } else if (key == "bridge_key" && tok == JsonReader::Token::String) {
            binding.bridge_key = std::string(reader.string_value());
        } else if (key == "source_route" && tok == JsonReader::Token::String) {
            binding.source_route = std::string(reader.string_value());
        } else if (key == "target_route" && tok == JsonReader::Token::String) {
            binding.target_route = std::string(reader.string_value());
        } else if (key == "source_anchor" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_lifecycle_anchor(reader);
            if (!parsed.ok()) return parsed.error();
            binding.source_anchor = parsed.value();
        } else if (key == "target_anchor" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_lifecycle_anchor(reader);
            if (!parsed.ok()) return parsed.error();
            binding.target_anchor = parsed.value();
        } else if (key == "contract" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_bridge_contract(reader);
            if (!parsed.ok()) return parsed.error();
            binding.contract = std::move(parsed.value());
        } else if (key == "status" && tok == JsonReader::Token::ObjectBegin) {
            Status parsed_status;
            auto parsed = read_status(reader, &parsed_status);
            if (!parsed.ok()) return parsed.error();
            binding.status = std::move(parsed_status);
        } else if (key == "payload" && tok == JsonReader::Token::String) {
            binding.payload = std::string(reader.string_value());
        } else if (key == "resolved" && tok == JsonReader::Token::Bool) {
            binding.resolved = reader.bool_value();
        } else if (key == "publish_blocking" && tok == JsonReader::Token::Bool) {
            binding.publish_blocking = reader.bool_value();
        } else if (key == "audit_required" && tok == JsonReader::Token::Bool) {
            binding.audit_required = reader.bool_value();
        } else if (key == "recoverable" && tok == JsonReader::Token::Bool) {
            binding.recoverable = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return binding;
}

void write_bridge_manifest(JsonWriter& writer, const WorkingColorBridgeManifest& manifest) {
    writer.begin_object();
    writer.write("version_id", typed_id_to_string(manifest.version_id));
    write_object_array(writer, "bindings", manifest.bindings, write_bridge_binding);
    writer.key("status");
    write_status(writer, manifest.status);
    writer.write("publish_blocking_count", static_cast<i64>(manifest.publish_blocking_count));
    writer.write("audit_required_count", static_cast<i64>(manifest.audit_required_count));
    writer.write("recoverable_count", static_cast<i64>(manifest.recoverable_count));
    writer.write("fully_resolved", manifest.fully_resolved);
    writer.write("contracts_valid", manifest.contracts_valid);
    writer.end_object();
}

Result<WorkingColorBridgeManifest> read_bridge_manifest(JsonReader& reader) {
    WorkingColorBridgeManifest manifest;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color bridge manifest expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            manifest.version_id = parsed.value();
        } else if (key == "bindings" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &manifest.bindings,
                key,
                read_bridge_binding);
            if (!parsed.ok()) return parsed.error();
        } else if (key == "status" && tok == JsonReader::Token::ObjectBegin) {
            Status parsed_status;
            auto parsed = read_status(reader, &parsed_status);
            if (!parsed.ok()) return parsed.error();
            manifest.status = std::move(parsed_status);
        } else if (key == "publish_blocking_count" && tok == JsonReader::Token::Number) {
            manifest.publish_blocking_count = static_cast<i32>(reader.integer_value());
        } else if (key == "audit_required_count" && tok == JsonReader::Token::Number) {
            manifest.audit_required_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recoverable_count" && tok == JsonReader::Token::Number) {
            manifest.recoverable_count = static_cast<i32>(reader.integer_value());
        } else if (key == "fully_resolved" && tok == JsonReader::Token::Bool) {
            manifest.fully_resolved = reader.bool_value();
        } else if (key == "contracts_valid" && tok == JsonReader::Token::Bool) {
            manifest.contracts_valid = reader.bool_value();
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return manifest;
}

void write_audit_summary(JsonWriter& writer, const WorkingColorAuditSummary& summary) {
    writer.begin_object();
    writer.write("event_count", summary.event_count);
    writer.write("last_timestamp_us", summary.last_timestamp_us);
    writer.write("last_action", static_cast<i64>(summary.last_action));
    writer.write("last_version_id", typed_id_to_string(summary.last_version_id));
    writer.write("last_actor", summary.last_actor);
    writer.write("layout_update_count", static_cast<i64>(summary.layout_update_count));
    writer.write("queued_task_count", static_cast<i64>(summary.queued_task_count));
    writer.write("completed_task_count", static_cast<i64>(summary.completed_task_count));
    writer.write("failed_task_count", static_cast<i64>(summary.failed_task_count));
    writer.write("batch_render_count", static_cast<i64>(summary.batch_render_count));
    writer.write("recovery_created_count", static_cast<i64>(summary.recovery_created_count));
    writer.write("recovery_restored_count", static_cast<i64>(summary.recovery_restored_count));
    writer.write("publish_count", static_cast<i64>(summary.publish_count));
    writer.write("workspace_sync_count", static_cast<i64>(summary.workspace_sync_count));
    writer.end_object();
}

void write_workspace_descriptor_json(JsonWriter& writer,
                                     const WorkingColorWorkspaceDescriptor& descriptor) {
    auto json = WorkingColorWorkspaceBridge::serialize_descriptor_json(descriptor);
    writer.write("workspace_descriptor_json", json.ok() ? json.value() : std::string{});
}

} // namespace

Result<WorkingColorAuditSummary> read_audit_summary(JsonReader& reader) {
    WorkingColorAuditSummary summary;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color audit summary expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "event_count" && tok == JsonReader::Token::Number) {
            summary.event_count = reader.integer_value();
        } else if (key == "last_timestamp_us" && tok == JsonReader::Token::Number) {
            summary.last_timestamp_us = reader.integer_value();
        } else if (key == "last_action" && tok == JsonReader::Token::Number) {
            summary.last_action = static_cast<WorkingColorAuditAction>(reader.integer_value());
        } else if (key == "last_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id_or_nil<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            summary.last_version_id = parsed.value();
        } else if (key == "last_actor" && tok == JsonReader::Token::String) {
            summary.last_actor = std::string(reader.string_value());
        } else if (key == "layout_update_count" && tok == JsonReader::Token::Number) {
            summary.layout_update_count = static_cast<i32>(reader.integer_value());
        } else if (key == "queued_task_count" && tok == JsonReader::Token::Number) {
            summary.queued_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "completed_task_count" && tok == JsonReader::Token::Number) {
            summary.completed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "failed_task_count" && tok == JsonReader::Token::Number) {
            summary.failed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "batch_render_count" && tok == JsonReader::Token::Number) {
            summary.batch_render_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recovery_created_count" && tok == JsonReader::Token::Number) {
            summary.recovery_created_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recovery_restored_count" && tok == JsonReader::Token::Number) {
            summary.recovery_restored_count = static_cast<i32>(reader.integer_value());
        } else if (key == "publish_count" && tok == JsonReader::Token::Number) {
            summary.publish_count = static_cast<i32>(reader.integer_value());
        } else if (key == "workspace_sync_count" && tok == JsonReader::Token::Number) {
            summary.workspace_sync_count = static_cast<i32>(reader.integer_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }
    return summary;
}

Result<std::string> serialize_working_color_production_snapshot_json(
    const WorkingColorProductionSnapshot& snapshot) {
    auto normalized = snapshot;
    synchronize_snapshot_reference_semantics(normalized);
    synchronize_snapshot_workspace(normalized);

    JsonWriter writer;
    writer.begin_object();
    writer.write("document_id", normalized.document_id.to_string());
    writer.write("active_version_id", normalized.active_version_id.to_string());
    writer.key("document_ref");
    write_object_ref(writer, normalized.document_ref);
    writer.key("active_version_ref");
    write_object_ref(writer, normalized.active_version_ref);
    write_workspace_descriptor_json(writer, normalized.workspace);
    writer.key("workspace_summary");
    write_workspace_summary(writer, normalized.workspace);
    writer.key("active_layout");
    write_layout_snapshot(writer, normalized.active_layout);
    writer.key("active_reference_semantics");
    write_reference_semantics_summary(writer, normalized.active_reference_semantics);
    writer.key("audit_summary");
    write_audit_summary(writer, normalized.audit_summary);
    writer.write("active_governance_status", normalized.active_governance_status);
    writer.write("audit_count", normalized.audit_count);
    writer.write("recovery_point_count", normalized.recovery_point_count);
    writer.write("captured_at_us", normalized.captured_at_us);
    writer.write("active_publish_ready", normalized.active_publish_ready);
    writer.write(
        "active_bridge_manifest_resolved",
        normalized.active_bridge_manifest_resolved);
    writer.write(
        "active_bridge_contracts_valid",
        normalized.active_bridge_contracts_valid);
    writer.write("lifecycle_attached", normalized.lifecycle_attached);
    writer.write("queue_attached", normalized.queue_attached);
    writer.write("dirty_session_count", static_cast<i64>(normalized.dirty_session_count));
    writer.write(
        "recoverable_session_count",
        static_cast<i64>(normalized.recoverable_session_count));
    writer.write("pending_task_count", static_cast<i64>(normalized.pending_task_count));
    writer.write("failed_task_count", static_cast<i64>(normalized.failed_task_count));
    writer.write(
        "completed_task_count",
        static_cast<i64>(normalized.completed_task_count));
    writer.write(
        "cancelled_task_count",
        static_cast<i64>(normalized.cancelled_task_count));
    writer.write(
        "unresolved_bridge_count",
        static_cast<i64>(normalized.unresolved_bridge_count));
    writer.write(
        "diagnostic_error_count",
        static_cast<i64>(normalized.diagnostic_error_count));
    writer.write("version_count", static_cast<i64>(normalized.versions.size()));
    writer.write("diagnostic_count", static_cast<i64>(normalized.diagnostics.size()));
    writer.write("recovery_count", static_cast<i64>(normalized.recoveries.size()));
    writer.write("session_count", static_cast<i64>(normalized.sessions.size()));
    writer.write("session_layout_count", static_cast<i64>(normalized.session_layouts.size()));
    writer.write("task_count", static_cast<i64>(normalized.tasks.size()));
    write_object_array(writer, "versions", normalized.versions, write_version_record);
    write_object_array(
        writer,
        "diagnostics",
        normalized.diagnostics,
        write_diagnostic_record);
    write_object_array(writer, "recoveries", normalized.recoveries, write_recovery_record);
    write_object_array(writer, "sessions", normalized.sessions, write_session_record);
    write_object_array(
        writer,
        "session_layouts",
        normalized.session_layouts,
        write_layout_snapshot);
    write_object_array(writer, "tasks", normalized.tasks, write_task_record);
    writer.key("active_bridge_manifest");
    write_bridge_manifest(writer, normalized.active_bridge_manifest);
    writer.end_object();
    return writer.to_string();
}

Result<std::string> serialize_working_color_workspace_restore_metadata_json(
    const WorkingColorWorkspaceRestoreMetadata& metadata) {
    JsonWriter writer;
    writer.begin_object();
    write_workspace_descriptor_json(writer, metadata.descriptor);
    writer.key("workspace_summary");
    write_workspace_summary(writer, metadata.descriptor);
    if (!metadata.document_json.empty()) {
        writer.write("document_json", metadata.document_json);
    }
    if (!metadata.session_state_json.empty()) {
        writer.write("session_state_json", metadata.session_state_json);
    }
    writer.end_object();
    return writer.to_string();
}

Result<std::string> serialize_working_color_workspace_restore_metadata_json(
    const WorkingColorWorkspaceDescriptor& descriptor,
    std::string_view session_state_json) {
    WorkingColorWorkspaceRestoreMetadata metadata;
    metadata.descriptor = descriptor;
    metadata.session_state_json = std::string(session_state_json);
    return serialize_working_color_workspace_restore_metadata_json(metadata);
}

Result<WorkingColorProductionSnapshot> deserialize_working_color_production_snapshot_json(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error(
            "working color production snapshot expected object",
            kWorkingColorProductionDomain);
    }

    WorkingColorProductionSnapshot snapshot;
    std::optional<WorkingColorWorkspaceDescriptor> workspace_summary;
    ProductionSnapshotSummaryLoadState load_state;
    bool workspace_descriptor_loaded = false;
    Status workspace_descriptor_error;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color production snapshot expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "document_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorDocumentId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            snapshot.document_id = parsed.value();
        } else if (key == "active_version_id" && tok == JsonReader::Token::String) {
            auto parsed = parse_typed_id<WorkingColorVersionId>(reader.string_value(), key);
            if (!parsed.ok()) return parsed.error();
            snapshot.active_version_id = parsed.value();
        } else if (key == "document_ref" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_object_ref(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.document_ref = parsed.value();
        } else if (key == "active_version_ref" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_object_ref(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.active_version_ref = parsed.value();
        } else if (key == "workspace_descriptor_json" && tok == JsonReader::Token::String) {
            const std::string_view descriptor_json = reader.string_value();
            if (!descriptor_json.empty() && !is_blank_text(descriptor_json)) {
                auto parsed = WorkingColorWorkspaceBridge::deserialize_descriptor_json(
                    descriptor_json);
                if (parsed.ok()) {
                    snapshot.workspace = parsed.value();
                    workspace_descriptor_loaded = true;
                } else {
                    workspace_descriptor_error = parsed.error();
                }
            }
        } else if (key == "workspace_summary" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_workspace_summary(reader);
            if (!parsed.ok()) return parsed.error();
            workspace_summary = std::move(parsed.value());
        } else if (key == "active_layout" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_layout_snapshot(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.active_layout = std::move(parsed.value());
        } else if (key == "active_reference_semantics" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_reference_semantics_summary(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.active_reference_semantics = std::move(parsed.value());
        } else if (key == "audit_summary" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_audit_summary(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.audit_summary = parsed.value();
        } else if (key == "active_governance_status" && tok == JsonReader::Token::String) {
            snapshot.active_governance_status = std::string(reader.string_value());
        } else if (key == "audit_count" && tok == JsonReader::Token::Number) {
            snapshot.audit_count = reader.integer_value();
            load_state.audit_count = true;
        } else if (key == "recovery_point_count" && tok == JsonReader::Token::Number) {
            snapshot.recovery_point_count = reader.integer_value();
            load_state.recovery_point_count = true;
        } else if (key == "captured_at_us" && tok == JsonReader::Token::Number) {
            snapshot.captured_at_us = reader.integer_value();
        } else if (key == "active_publish_ready" && tok == JsonReader::Token::Bool) {
            snapshot.active_publish_ready = reader.bool_value();
            load_state.active_publish_ready = true;
        } else if (key == "active_bridge_manifest_resolved" && tok == JsonReader::Token::Bool) {
            snapshot.active_bridge_manifest_resolved = reader.bool_value();
            load_state.active_bridge_manifest_resolved = true;
        } else if (key == "active_bridge_contracts_valid" && tok == JsonReader::Token::Bool) {
            snapshot.active_bridge_contracts_valid = reader.bool_value();
            load_state.active_bridge_contracts_valid = true;
        } else if (key == "lifecycle_attached" && tok == JsonReader::Token::Bool) {
            snapshot.lifecycle_attached = reader.bool_value();
        } else if (key == "queue_attached" && tok == JsonReader::Token::Bool) {
            snapshot.queue_attached = reader.bool_value();
        } else if (key == "dirty_session_count" && tok == JsonReader::Token::Number) {
            snapshot.dirty_session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "recoverable_session_count" && tok == JsonReader::Token::Number) {
            snapshot.recoverable_session_count = static_cast<i32>(reader.integer_value());
        } else if (key == "pending_task_count" && tok == JsonReader::Token::Number) {
            snapshot.pending_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "failed_task_count" && tok == JsonReader::Token::Number) {
            snapshot.failed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "completed_task_count" && tok == JsonReader::Token::Number) {
            snapshot.completed_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "cancelled_task_count" && tok == JsonReader::Token::Number) {
            snapshot.cancelled_task_count = static_cast<i32>(reader.integer_value());
        } else if (key == "unresolved_bridge_count" && tok == JsonReader::Token::Number) {
            snapshot.unresolved_bridge_count = static_cast<i32>(reader.integer_value());
            load_state.unresolved_bridge_count = true;
        } else if (key == "diagnostic_error_count" && tok == JsonReader::Token::Number) {
            snapshot.diagnostic_error_count = static_cast<i32>(reader.integer_value());
        } else if (key == "versions" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &snapshot.versions,
                key,
                read_version_record);
            if (!parsed.ok()) return parsed.error();
            load_state.versions = true;
        } else if (key == "diagnostics" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &snapshot.diagnostics,
                key,
                read_diagnostic_record);
            if (!parsed.ok()) return parsed.error();
            load_state.diagnostics = true;
        } else if (key == "recoveries" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &snapshot.recoveries,
                key,
                read_recovery_record);
            if (!parsed.ok()) return parsed.error();
            load_state.recoveries = true;
        } else if (key == "sessions" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &snapshot.sessions,
                key,
                read_session_record);
            if (!parsed.ok()) return parsed.error();
            load_state.sessions = true;
        } else if (key == "session_layouts" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &snapshot.session_layouts,
                key,
                read_layout_snapshot);
            if (!parsed.ok()) return parsed.error();
        } else if (key == "tasks" && tok == JsonReader::Token::ArrayBegin) {
            auto parsed = read_object_array(
                reader,
                &snapshot.tasks,
                key,
                read_task_record);
            if (!parsed.ok()) return parsed.error();
            load_state.tasks = true;
        } else if (key == "active_bridge_manifest" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_bridge_manifest(reader);
            if (!parsed.ok()) return parsed.error();
            snapshot.active_bridge_manifest = std::move(parsed.value());
            load_state.active_bridge_manifest = true;
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    if (workspace_summary.has_value()) {
        if (workspace_descriptor_loaded) {
            merge_workspace_descriptor_defaults(
                snapshot.workspace,
                workspace_summary.value());
        } else {
            snapshot.workspace = std::move(workspace_summary.value());
        }
    } else if (!workspace_descriptor_loaded && !workspace_descriptor_error.ok()) {
        return workspace_descriptor_error;
    }
    synchronize_snapshot_reference_semantics(snapshot);
    normalize_snapshot_summary(snapshot, load_state);
    synchronize_snapshot_workspace(snapshot);
    return snapshot;
}

Result<WorkingColorWorkspaceRestoreMetadata>
deserialize_working_color_workspace_restore_metadata_record_json(
    std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error(
            "working color workspace restore metadata expected object",
            kWorkingColorProductionDomain);
    }

    std::optional<WorkingColorWorkspaceDescriptor> workspace_summary;
    std::optional<WorkingColorWorkspaceDescriptor> workspace_descriptor;
    bool workspace_descriptor_loaded = false;
    Status workspace_descriptor_error;
    std::string document_json;
    std::string session_state_json;
    while (true) {
        auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            break;
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error(
                "working color workspace restore metadata expected key",
                kWorkingColorProductionDomain);
        }

        std::string key(reader.string_value());
        tok = reader.next();
        if (key == "workspace_descriptor_json" && tok == JsonReader::Token::String) {
            const std::string_view descriptor_json = reader.string_value();
            if (!descriptor_json.empty() && !is_blank_text(descriptor_json)) {
                auto parsed = WorkingColorWorkspaceBridge::deserialize_descriptor_json(
                    descriptor_json);
                if (parsed.ok()) {
                    workspace_descriptor = std::move(parsed.value());
                    workspace_descriptor_loaded = true;
                } else {
                    workspace_descriptor_error = parsed.error();
                }
            }
        } else if (key == "workspace_summary" && tok == JsonReader::Token::ObjectBegin) {
            auto parsed = read_workspace_summary(reader);
            if (!parsed.ok()) {
                return parsed.error();
            }
            workspace_summary = std::move(parsed.value());
        } else if (key == "document_json" && tok == JsonReader::Token::String) {
            document_json = std::string(reader.string_value());
        } else if (key == "session_state_json" && tok == JsonReader::Token::String) {
            session_state_json = std::string(reader.string_value());
        } else if (!skip_if_nested(reader, tok)) {
            continue;
        }
    }

    WorkingColorWorkspaceRestoreMetadata metadata;
    if (workspace_descriptor_loaded) {
        metadata.descriptor = std::move(workspace_descriptor.value());
        if (workspace_summary.has_value()) {
            merge_workspace_descriptor_defaults(
                metadata.descriptor,
                workspace_summary.value());
        }
        metadata.document_json = std::move(document_json);
        metadata.session_state_json = std::move(session_state_json);
        return metadata;
    }
    if (workspace_summary.has_value()) {
        metadata.descriptor = std::move(workspace_summary.value());
        metadata.document_json = std::move(document_json);
        metadata.session_state_json = std::move(session_state_json);
        return metadata;
    }
    if (!workspace_descriptor_error.ok()) {
        return workspace_descriptor_error;
    }
    return Status::parse_error(
        "working color workspace restore metadata is missing workspace payload",
        kWorkingColorProductionDomain);
}

Result<WorkingColorWorkspaceDescriptor> deserialize_working_color_workspace_restore_metadata_json(
    std::string_view json) {
    auto metadata = deserialize_working_color_workspace_restore_metadata_record_json(json);
    if (!metadata.ok()) {
        return metadata.error();
    }
    return metadata.value().descriptor;
}

} // namespace hola::color
