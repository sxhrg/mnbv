#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/core/semantic_version.h"
#include "hola/img/resolution.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace hola::img {

struct ImageDocumentWorkspaceBindingOptions {
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "img";
    std::string surface = "hola.img.document";
    std::string kind = "image_document";
    std::string actor = "system";
    std::optional<bool> modified;
    std::optional<bool> restore_on_launch;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
};

struct ImageDocumentWorkspaceDescriptor {
    ImageDocumentId document_id;
    ProjectId project_id;
    StableId source_asset_id;
    SourceFrameId source_frame_id;
    SourceVersionId source_version_id;
    StableId source_version_lineage_id;
    StableId source_version_parent_version_id;
    OutputVersionId output_version_id;
    StableId output_version_lineage_id;
    StableId output_version_parent_version_id;
    ImageDocumentId parent_document_id;
    SemanticVersion schema_version{1, 10, 0};
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "img";
    std::string surface = "hola.img.document";
    std::string kind = "image_document";
    std::string actor = "system";
    std::string document_name;
    std::string source_label;
    std::string source_version_label;
    std::string output_label;
    std::string source_path;
    DocumentState document_state = DocumentState::Draft;
    GovernanceTier governance_tier = GovernanceTier::Lightweight;
    GovernanceHealth governance_health = GovernanceHealth::Nominal;
    DocumentSizeSemantics size_semantics;
    DocumentResolution resolution;
    node::ObjectLifecycleRoute lifecycle_route;
    CanvasBoundaries document_boundaries;
    bool document_boundaries_explicit = false;
    PixelRect canvas_bounds;
    PixelRect crop_bounds;
    PixelRect visible_bounds;
    PixelRect export_bounds;
    MeasuredSize canvas_semantic_size;
    MeasuredSize crop_semantic_size;
    MeasuredSize visible_semantic_size;
    MeasuredSize export_semantic_size;
    i64 revision = 0;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    i64 ancestor_count = 0;
    i64 archived_output_version_count = 0;
    i64 journal_count = 0;
    i64 recovery_snapshot_count = 0;
    i64 canvas_count = 0;
    i64 active_canvas_count = 0;
    i64 dependency_count = 0;
    i64 unresolved_required_dependencies = 0;
    i64 unresolved_optional_dependencies = 0;
    i64 external_locator_dependencies = 0;
    i64 dangling_canvas_dependency_references = 0;
    i64 estimated_working_set_bytes = 0;
    i64 projected_recovery_bytes = 0;
    i64 projected_export_bytes = 0;
    i64 peak_canvas_area_pixels = 0;
    i64 lineage_node_count = 0;
    i64 lineage_edge_count = 0;
    i64 lineage_depth = 0;
    bool modified = false;
    bool restore_on_launch = true;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
    bool export_ready = false;
    bool heavyweight_governance = false;
    bool lifecycle_bound = false;
    bool project_bound = false;
    bool timeline_bound = false;
    bool history_bound = false;
    bool delivery_bound = false;
};

struct ImageCanvasWorkspaceBindingOptions {
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "img";
    std::string surface = "hola.img.canvas";
    std::string kind = "image_canvas_region";
    std::string actor = "system";
    std::optional<bool> modified;
    std::optional<bool> restore_on_launch;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
};

struct ImageCanvasWorkspaceDescriptor {
    CanvasRegionId canvas_id;
    CanvasRegionId parent_canvas_id;
    ImageDocumentId owner_document_id;
    ImageDocumentId owner_parent_document_id;
    ProjectId project_id;
    StableId owner_source_asset_id;
    SourceFrameId owner_source_frame_id;
    SourceVersionId owner_source_version_id;
    StableId owner_source_version_lineage_id;
    StableId owner_source_version_parent_version_id;
    std::string owner_source_label;
    std::string owner_source_path;
    std::string owner_source_version_label;
    StableId source_asset_id;
    std::string source_asset_name;
    std::string source_asset_path;
    SourceFrameId source_frame_id;
    SourceVersionId source_version_id;
    StableId source_version_lineage_id;
    StableId source_version_parent_version_id;
    OutputVersionId owner_output_version_id;
    StableId owner_output_version_lineage_id;
    StableId owner_output_version_parent_version_id;
    SemanticVersion schema_version{1, 10, 0};
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "img";
    std::string surface = "hola.img.canvas";
    std::string kind = "image_canvas_region";
    std::string actor = "system";
    std::string document_name;
    std::string canvas_name;
    std::string usage;
    std::string source_version_label;
    CanvasLayerRole layer_role = CanvasLayerRole::Content;
    DocumentSizeSemantics owner_size_semantics;
    DocumentResolution owner_resolution;
    CanvasBoundaries owner_document_boundaries;
    bool owner_document_boundaries_explicit = false;
    CanvasBoundaries canvas_boundaries;
    node::ObjectLifecycleRoute lifecycle_route;
    PixelRect canvas_bounds;
    PixelRect crop_bounds;
    PixelRect visible_bounds;
    PixelRect export_bounds;
    MeasuredSize canvas_semantic_size;
    MeasuredSize crop_semantic_size;
    MeasuredSize visible_semantic_size;
    MeasuredSize export_semantic_size;
    i64 order = 0;
    i64 dependency_count = 0;
    i64 revision = 0;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    i64 owner_canvas_count = 0;
    i64 owner_ancestor_count = 0;
    i64 owner_archived_output_version_count = 0;
    bool enabled = true;
    bool locked = false;
    bool root_canvas = true;
    bool modified = false;
    bool restore_on_launch = true;
    bool write_primary_copy = false;
    bool write_recovery_copy = false;
    bool owner_export_ready = false;
    bool owner_heavyweight_governance = false;
    bool lifecycle_bound = false;
    bool project_bound = false;
    bool timeline_bound = false;
    bool history_bound = false;
    bool delivery_bound = false;
    DocumentState owner_document_state = DocumentState::Draft;
    GovernanceTier owner_governance_tier = GovernanceTier::Lightweight;
    GovernanceHealth owner_governance_health = GovernanceHealth::Nominal;
};

struct RestoredImageCanvasWorkspace {
    std::shared_ptr<ImageDocument> document;
    ImageDocumentId owner_document_id;
    CanvasRegionId canvas_id;
    std::string source_asset_name;
    std::string source_asset_path;
    std::string source_version_label;

    const CanvasRegion* canvas() const {
        return document == nullptr ? nullptr : document->find_canvas(canvas_id);
    }

    std::string_view effective_source_asset_name() const {
        const auto* restored_canvas = canvas();
        if (restored_canvas != nullptr && !restored_canvas->source_asset_name.empty()) {
            return restored_canvas->source_asset_name;
        }
        return source_asset_name;
    }

    std::string_view effective_source_asset_path() const {
        const auto* restored_canvas = canvas();
        if (restored_canvas != nullptr && !restored_canvas->source_asset_path.empty()) {
            return restored_canvas->source_asset_path;
        }
        return source_asset_path;
    }

    std::string_view effective_source_version_label() const {
        const auto* restored_canvas = canvas();
        if (restored_canvas != nullptr && !restored_canvas->source_version_label.empty()) {
            return restored_canvas->source_version_label;
        }
        return source_version_label;
    }
};

class ImageDocumentWorkspaceBridge {
public:
    static Result<void> save_document(const ImageDocument& document,
                                      std::string_view path);

    static Result<std::shared_ptr<ImageDocument>> load_document(std::string_view path);

    static Result<ImageDocumentWorkspaceDescriptor> describe_document(
        const ImageDocument& document,
        ImageDocumentWorkspaceBindingOptions options = {},
        const AssetRegistry* asset_registry = nullptr);

    static Result<ImageCanvasWorkspaceDescriptor> describe_canvas(
        const ImageDocument& document,
        CanvasRegionId canvas_id,
        ImageCanvasWorkspaceBindingOptions options = {},
        const AssetRegistry* asset_registry = nullptr);

    static Result<std::string> serialize_descriptor_json(
        const ImageDocumentWorkspaceDescriptor& descriptor);

    static Result<std::string> serialize_canvas_descriptor_json(
        const ImageCanvasWorkspaceDescriptor& descriptor);

    static Result<ImageDocumentWorkspaceDescriptor> deserialize_descriptor_json(
        std::string_view json);

    static Result<ImageCanvasWorkspaceDescriptor> deserialize_canvas_descriptor_json(
        std::string_view json);

    static Result<core::SessionWorkspaceEntry> make_workspace_entry(
        const ImageDocument& document,
        ImageDocumentWorkspaceBindingOptions options = {},
        const AssetRegistry* asset_registry = nullptr);

    static ImageDocumentWorkspaceBindingOptions restore_document_binding_options(
        const core::SessionWorkspaceEntry& entry);

    static Result<core::SessionWorkspaceEntry> make_canvas_workspace_entry(
        const ImageDocument& document,
        CanvasRegionId canvas_id,
        ImageCanvasWorkspaceBindingOptions options = {},
        const AssetRegistry* asset_registry = nullptr);

    static ImageCanvasWorkspaceBindingOptions restore_canvas_binding_options(
        const core::SessionWorkspaceEntry& entry);

    static Result<void> persist_workspace(
        const ImageDocument& document,
        ImageDocumentWorkspaceBindingOptions options = {});

    static Result<void> sync_workspace(
        core::LifecycleKernel& lifecycle,
        const ImageDocument& document,
        ImageDocumentWorkspaceBindingOptions options = {},
        const AssetRegistry* asset_registry = nullptr);

    static Result<void> sync_canvas_workspace(
        core::LifecycleKernel& lifecycle,
        const ImageDocument& document,
        CanvasRegionId canvas_id,
        ImageCanvasWorkspaceBindingOptions options = {},
        const AssetRegistry* asset_registry = nullptr);

    static Result<std::shared_ptr<ImageDocument>> restore_document(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true);

    static Result<RestoredImageCanvasWorkspace> restore_canvas(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true);
};

} // namespace hola::img
