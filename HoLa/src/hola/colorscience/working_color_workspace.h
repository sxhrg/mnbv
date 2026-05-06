#pragma once

#include "hola/colorscience/working_color_pipeline.h"
#include "hola/core/lifecycle_kernel.h"

#include <string>
#include <string_view>

namespace hola::color {

struct WorkingColorWorkspaceBindingOptions {
    std::string binding_key = "color.working";
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "color";
    std::string surface = "hola.color.working";
    std::string kind = "working_color_pipeline";
    std::string actor = "system";
    bool modified = false;
    bool restore_on_launch = true;
    bool write_primary_copy = true;
    bool write_recovery_copy = true;
};

struct WorkingColorWorkspaceDescriptor {
    WorkingColorDocumentId document_id;
    WorkingColorVersionId active_version_id;
    SemanticVersion schema_version{1, 2, 0};
    WorkingColorReferenceSemantics active_reference_semantics;
    node::ObjectLifecycleRoute lifecycle_route;
    StableId project_id;
    StableId timeline_id;
    StableId history_id;
    StableId delivery_id;
    std::string binding_key = "color.working";
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "color";
    std::string surface = "hola.color.working";
    std::string kind = "working_color_pipeline";
    std::string actor = "system";
    std::string active_fingerprint;
    i64 version_count = 0;
    i64 audit_count = 0;
    i64 recovery_point_count = 0;
    i64 active_updated_at_us = 0;
    i32 session_count = 0;
    i32 dirty_session_count = 0;
    i32 recoverable_session_count = 0;
    i32 pending_task_count = 0;
    i32 failed_task_count = 0;
    i32 completed_task_count = 0;
    i32 cancelled_task_count = 0;
    i32 diagnostic_error_count = 0;
    i32 unresolved_bridge_count = 0;
    i32 layout_explicit_node_count = 0;
    i32 layout_auto_candidate_count = 0;
    i32 layout_duplicate_slot_count = 0;
    i32 layout_overlap_count = 0;
    i32 layout_backflow_edge_count = 0;
    i32 layout_undersized_node_count = 0;
    std::string active_governance_status;
    bool modified = false;
    bool restore_on_launch = true;
    bool write_primary_copy = true;
    bool write_recovery_copy = true;
    bool lifecycle_bound = false;
    bool publish_ready = false;
    bool active_bridge_manifest_resolved = false;
    bool active_bridge_contracts_valid = true;
    bool has_recovery_points = false;
    bool layout_requires_reflow = false;
};

struct WorkingColorWorkspaceRestoreMetadata {
    WorkingColorWorkspaceDescriptor descriptor;
    std::string document_json;
    std::string session_state_json;
};

class WorkingColorWorkspaceBridge {
public:
    static Result<void> save_document(
        const WorkingColorPipelineDocument& document,
        std::string_view path);

    static Result<WorkingColorPipelineDocument> load_document(
        std::string_view path);

    static Result<WorkingColorWorkspaceDescriptor> describe_document(
        const WorkingColorPipelineDocument& document,
        WorkingColorWorkspaceBindingOptions options = {});

    static WorkingColorWorkspaceBindingOptions normalize_binding_options(
        WorkingColorWorkspaceBindingOptions options);

    static Result<std::string> serialize_descriptor_json(
        const WorkingColorWorkspaceDescriptor& descriptor);

    static Result<WorkingColorWorkspaceDescriptor> deserialize_descriptor_json(
        std::string_view json);

    static Result<core::SessionWorkspaceEntry> make_workspace_entry(
        const WorkingColorPipelineDocument& document,
        WorkingColorWorkspaceBindingOptions options = {});
    static Result<core::SessionWorkspaceEntry> make_workspace_entry(
        const WorkingColorWorkspaceDescriptor& descriptor);
    static Result<core::SessionWorkspaceEntry> make_workspace_entry(
        const WorkingColorWorkspaceRestoreMetadata& metadata);

    static WorkingColorWorkspaceBindingOptions restore_binding_options(
        const core::SessionWorkspaceEntry& entry);

    static Result<void> persist_workspace(
        const WorkingColorPipelineDocument& document,
        WorkingColorWorkspaceBindingOptions options = {});

    static Result<void> sync_workspace(
        core::LifecycleKernel& lifecycle,
        const WorkingColorPipelineDocument& document,
        WorkingColorWorkspaceBindingOptions options = {});

    static Result<WorkingColorPipelineDocument> restore_document(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true);
};

void register_working_color_workspace_types();

} // namespace hola::color
