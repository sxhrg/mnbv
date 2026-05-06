#pragma once

#include "hola/core/asset_id.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/metadata_db.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/types.h"
#include "hola/core/units.h"
#include "hola/node/object_model.h"

#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::img {

struct ImageDocumentIdTag {};
using ImageDocumentId = TypedId<ImageDocumentIdTag>;

struct CanvasRegionIdTag {};
using CanvasRegionId = TypedId<CanvasRegionIdTag>;

struct SourceFrameIdTag {};
using SourceFrameId = TypedId<SourceFrameIdTag>;

struct SourceVersionIdTag {};
using SourceVersionId = TypedId<SourceVersionIdTag>;

struct OutputVersionIdTag {};
using OutputVersionId = TypedId<OutputVersionIdTag>;

struct RecoverySnapshotIdTag {};
using RecoverySnapshotId = TypedId<RecoverySnapshotIdTag>;

struct DocumentJournalIdTag {};
using DocumentJournalId = TypedId<DocumentJournalIdTag>;

enum class DocumentExtentKind : i32 {
    Canvas = 0,
    Crop,
    Visible,
    Export,
};

enum class DocumentState : i32 {
    Draft = 0,
    Review,
    Approved,
    Locked,
    Archived,
    Invalidated,
};

enum class DependencyKind : i32 {
    Asset = 0,
    SourceFrame,
    SourceVersion,
    OutputVersion,
    ExternalObject,
};

enum class RecoveryReason : i32 {
    Checkpoint = 0,
    AutoSave,
    BeforeStateChange,
    BeforeExport,
    ManualRestore,
};

enum class RecoveryState : i32 {
    Pending = 0,
    Captured,
    Restored,
    Discarded,
    Corrupted,
};

enum class SearchSort : i32 {
    ModifiedDesc = 0,
    CreatedAsc,
    NameAsc,
};

enum class PixelGeometry : i32 {
    Stored = 0,
    Display,
};

enum class BoundaryProvenance : i32 {
    Unknown = 0,
    Explicit,
    Inherited,
    Intersected,
    Derived,
};

enum class DependencyState : i32 {
    Resolved = 0,
    MissingRequired,
    MissingOptional,
    ExternalLocator,
};

enum class GovernanceTier : i32 {
    Lightweight = 0,
    Managed,
    Elevated,
    Strict,
};

enum class GovernanceHealth : i32 {
    Nominal = 0,
    AttentionNeeded,
    Blocked,
};

enum class LineageNodeKind : i32 {
    Document = 0,
    Asset,
    SourceFrame,
    SourceVersion,
    OutputVersion,
    CanvasRegion,
    ExternalObject,
};

enum class LineageEdgeKind : i32 {
    ParentDocument = 0,
    AncestorDocument,
    SourceAsset,
    SourceFrame,
    SourceVersion,
    OutputVersion,
    VersionParent,
    CanvasSourceAsset,
    CanvasSourceFrame,
    CanvasSourceVersion,
    DocumentCanvas,
    CanvasParent,
    DocumentDependency,
    CanvasDependency,
};

enum class CanvasLayerRole : i32 {
    Content = 0,
    Group,
    Mask,
    Reference,
    Output,
};

enum class DocumentVersionScope : i32 {
    Source = 0,
    OutputCurrent,
    OutputArchived,
};

const char* document_state_name(DocumentState state);
const char* dependency_kind_name(DependencyKind kind);
const char* recovery_reason_name(RecoveryReason reason);
const char* recovery_state_name(RecoveryState state);
const char* boundary_provenance_name(BoundaryProvenance provenance);
const char* dependency_state_name(DependencyState state);
const char* governance_tier_name(GovernanceTier tier);
const char* governance_health_name(GovernanceHealth health);
const char* lineage_node_kind_name(LineageNodeKind kind);
const char* lineage_edge_kind_name(LineageEdgeKind kind);
const char* canvas_layer_role_name(CanvasLayerRole role);
const char* document_version_scope_name(DocumentVersionScope scope);

struct PixelRect {
    i32 x = 0;
    i32 y = 0;
    i32 width = 0;
    i32 height = 0;

    bool is_valid() const;
    bool is_empty() const;
    i32 right() const;
    i32 bottom() const;
    i64 area() const;

    Status serialize(JsonWriter& w) const;
    static Result<PixelRect> deserialize(JsonReader& r);
};

PixelRect intersect_pixel_rects(const PixelRect& a, const PixelRect& b);
PixelRect unite_pixel_rects(const PixelRect& a, const PixelRect& b);
bool contains_pixel_rect(const PixelRect& outer, const PixelRect& inner);

struct DocumentSizeSemantics {
    units::LengthUnit default_length_unit = units::LengthUnit::Inch;
    PixelGeometry default_measurement_geometry = PixelGeometry::Stored;

    bool is_valid() const;

    Status serialize(JsonWriter& w) const;
    static Result<DocumentSizeSemantics> deserialize(JsonReader& r);
};

struct DocumentResolution {
    i32 dpi_x = 72;
    i32 dpi_y = 72;
    i32 bit_depth = 8;
    i32 pixel_aspect_num = 1;
    i32 pixel_aspect_den = 1;
    PixelFormat pixel_format = PixelFormat::RGBA8;
    ColorSpace color_space = ColorSpace::sRGB;
    TransferFunction transfer = TransferFunction::sRGB;
    i32 tile_width = 0;
    i32 tile_height = 0;
    bool tiled_storage = false;
    bool premultiplied_alpha = true;

    bool is_valid() const;
    i64 bytes_per_pixel_estimate() const;

    Status serialize(JsonWriter& w) const;
    static Result<DocumentResolution> deserialize(JsonReader& r);
};

struct BoundaryProvenanceSet {
    BoundaryProvenance canvas = BoundaryProvenance::Unknown;
    BoundaryProvenance crop = BoundaryProvenance::Unknown;
    BoundaryProvenance visible = BoundaryProvenance::Unknown;
    BoundaryProvenance export_region = BoundaryProvenance::Unknown;

    bool is_valid() const;
    void mark_all(BoundaryProvenance provenance);

    Status serialize(JsonWriter& w) const;
    static Result<BoundaryProvenanceSet> deserialize(JsonReader& r);
};

struct CanvasBoundaries {
    PixelRect canvas;
    PixelRect crop;
    PixelRect visible;
    PixelRect export_region;
    BoundaryProvenanceSet provenance;

    Result<void> validate_and_normalize();
    Result<PixelRect> extent_bounds(DocumentExtentKind kind) const;

    Status serialize(JsonWriter& w) const;
    static Result<CanvasBoundaries> deserialize(JsonReader& r);
};

struct CanvasRegion {
    CanvasRegionId id;
    CanvasRegionId parent_canvas_id;
    std::string name;
    CanvasBoundaries boundaries;
    i32 order = 0;
    bool enabled = true;
    bool locked = false;
    CanvasLayerRole layer_role = CanvasLayerRole::Content;
    std::string usage;
    StableId source_asset_id;
    std::string source_asset_name;
    std::string source_asset_path;
    SourceFrameId source_frame_id;
    SourceVersionId source_version_id;
    StableId source_version_lineage_id;
    StableId source_version_parent_version_id;
    std::string source_version_label;
    std::vector<StableId> dependency_ids;

    Status serialize(JsonWriter& w) const;
    static Result<CanvasRegion> deserialize(JsonReader& r);
};

Result<PixelRect> aggregate_canvas_extent_bounds(const std::vector<CanvasRegion>& canvases,
                                                 DocumentExtentKind kind,
                                                 bool enabled_only = true,
                                                 bool fallback_to_all = true);

struct DocumentDependency {
    StableId object_id;
    DependencyKind kind = DependencyKind::Asset;
    std::string role;
    std::string locator;
    std::string version_label;
    std::string checksum;
    bool required = true;
    i64 estimated_bytes = 0;

    Status serialize(JsonWriter& w) const;
    static Result<DocumentDependency> deserialize(JsonReader& r);
};

struct DocumentVersionDescriptor {
    StableId version_id;
    StableId lineage_id;
    StableId parent_version_id;
    u32 revision = 1;
    i64 generation = 0;
    bool locked = false;
    i64 created_at_us = 0;
    std::string label;

    bool is_empty() const;
    bool is_valid() const;
    node::VersionBoundary to_boundary() const;

    Status serialize(JsonWriter& w) const;
    static Result<DocumentVersionDescriptor> deserialize(JsonReader& r);
    static DocumentVersionDescriptor from_boundary(
        const node::VersionBoundary& boundary,
        i64 created_at_us = 0);
};

struct DocumentGenealogy {
    StableId source_asset_id;
    SourceFrameId source_frame_id;
    SourceVersionId source_version_id;
    OutputVersionId output_version_id;
    ImageDocumentId parent_document_id;
    std::vector<ImageDocumentId> ancestor_document_ids;
    std::string source_path;
    std::string source_label;
    std::string source_version_label;
    std::string output_label;
    DocumentVersionDescriptor source_version;
    DocumentVersionDescriptor output_version;

    Status serialize(JsonWriter& w) const;
    static Result<DocumentGenealogy> deserialize(JsonReader& r);
};

struct DocumentJournalEntry {
    DocumentJournalId id;
    ImageDocumentId document_id;
    i64 timestamp_us = 0;
    u64 revision = 0;
    std::string actor;
    std::string action;
    std::string message;
    DocumentState from_state = DocumentState::Draft;
    DocumentState to_state = DocumentState::Draft;

    Status serialize(JsonWriter& w) const;
    static Result<DocumentJournalEntry> deserialize(JsonReader& r);
};

struct DocumentRecoverySnapshot {
    RecoverySnapshotId id;
    ImageDocumentId document_id;
    RecoveryReason reason = RecoveryReason::Checkpoint;
    RecoveryState state = RecoveryState::Pending;
    i64 created_at_us = 0;
    u64 revision = 0;
    DocumentState document_state = DocumentState::Draft;
    OutputVersionId output_version_id;
    SourceVersionId source_version_id;
    std::string name;
    std::string description;
    std::vector<std::string> tags;
    std::string note;
    DocumentSizeSemantics size_semantics;
    DocumentResolution resolution;
    DocumentGenealogy genealogy;
    node::ObjectLifecycleRoute lifecycle_route;
    CanvasBoundaries document_boundaries;
    bool document_boundaries_explicit = false;
    std::vector<CanvasRegion> canvases;
    std::vector<DocumentDependency> dependencies;
    std::vector<DocumentVersionDescriptor> archived_output_versions;

    Status serialize(JsonWriter& w) const;
    static Result<DocumentRecoverySnapshot> deserialize(JsonReader& r);
};

struct ImageDocumentCreateInfo {
    std::string name;
    DocumentSizeSemantics size_semantics;
    DocumentResolution resolution;
    std::optional<CanvasBoundaries> document_boundaries;
    ProjectId project_id;
    StableId source_asset_id;
    SourceFrameId source_frame_id;
    SourceVersionId source_version_id;
    ImageDocumentId parent_document_id;
    std::vector<ImageDocumentId> ancestor_document_ids;
    OutputVersionId output_version_id;
    std::vector<CanvasRegion> canvases;
    std::vector<DocumentDependency> dependencies;
    std::vector<std::string> tags;
    std::string description;
    std::string source_path;
    std::string source_label;
    std::string source_version_label;
    std::string output_label;
    DocumentVersionDescriptor source_version;
    DocumentVersionDescriptor output_version;
    node::ObjectLifecycleRoute lifecycle_route;
};

struct ImageDocumentQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId parent_document_id;
    ImageDocumentId ancestor_document_id;
    ImageDocumentId descendant_document_id;
    std::vector<DocumentState> states;
    std::vector<GovernanceTier> governance_tiers;
    std::vector<GovernanceHealth> governance_health_states;
    std::vector<std::string> required_tags;
    StableId dependency_id;
    StableId source_asset_id;
    SourceFrameId source_frame_id;
    SourceVersionId source_version_id;
    StableId source_version_lineage_id;
    SourceVersionId source_version_parent_version_id;
    OutputVersionId output_version_id;
    StableId output_version_lineage_id;
    OutputVersionId output_version_parent_version_id;
    MetadataNumericRange dpi_x_range;
    MetadataNumericRange dpi_y_range;
    MetadataNumericRange bit_depth_range;
    MetadataNumericRange pixel_aspect_num_range;
    MetadataNumericRange pixel_aspect_den_range;
    std::optional<units::LengthUnit> default_length_unit;
    std::optional<PixelGeometry> default_measurement_geometry;
    std::optional<bool> tiled_storage;
    std::optional<bool> premultiplied_alpha;
    PixelFormat pixel_format = PixelFormat::None;
    ColorSpace color_space = ColorSpace::None;
    TransferFunction transfer = TransferFunction::None;
    MetadataNumericRange tile_width_range;
    MetadataNumericRange tile_height_range;
    MetadataNumericRange canvas_print_width_range;
    MetadataNumericRange canvas_print_height_range;
    MetadataNumericRange crop_print_width_range;
    MetadataNumericRange crop_print_height_range;
    MetadataNumericRange export_print_width_range;
    MetadataNumericRange export_print_height_range;
    StableId canvas_source_asset_id;
    SourceFrameId canvas_source_frame_id;
    SourceVersionId canvas_source_version_id;
    bool include_archived = false;
    bool include_invalidated = false;
    bool require_export_ready = false;
    bool require_heavyweight_governance = false;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    bool require_recovery_snapshots = false;
    SearchSort sort = SearchSort::ModifiedDesc;
    MetadataNumericRange visible_print_width_range;
    MetadataNumericRange visible_print_height_range;
};

struct DocumentJournalQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId document_id;
    std::string actor;
    std::string action;
    std::vector<DocumentState> from_states;
    std::vector<DocumentState> to_states;
    i64 timestamp_from_us = 0;
    i64 timestamp_to_us = 0;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    bool newest_first = true;
};

struct DocumentRecoveryQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId document_id;
    std::vector<RecoveryReason> reasons;
    std::vector<RecoveryState> states;
    std::vector<DocumentState> document_states;
    i64 created_from_us = 0;
    i64 created_to_us = 0;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    bool newest_first = true;
};

struct DocumentDependencyQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId owner_document_id;
    StableId object_id;
    std::vector<DependencyKind> kinds;
    std::vector<DependencyState> states;
    std::vector<DocumentState> owner_document_states;
    std::vector<GovernanceTier> owner_governance_tiers;
    std::vector<GovernanceHealth> owner_governance_health_states;
    std::string role;
    std::string locator;
    std::string version_label;
    std::string asset_name;
    std::string asset_path;
    std::optional<bool> required;
    bool include_archived_owner_documents = false;
    bool include_invalidated_owner_documents = false;
    bool require_owner_export_ready = false;
    bool require_owner_heavyweight_governance = false;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    SearchSort sort = SearchSort::ModifiedDesc;
    MetadataNumericRange estimated_bytes_range;
    MetadataNumericRange reference_count_range;
};

struct DocumentLineageNodeQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId owner_document_id;
    StableId object_id;
    std::vector<LineageNodeKind> kinds;
    std::vector<DocumentState> owner_document_states;
    std::vector<GovernanceTier> owner_governance_tiers;
    std::vector<GovernanceHealth> owner_governance_health_states;
    std::string scope;
    std::string label;
    std::optional<bool> primary;
    std::optional<bool> terminal;
    bool include_archived_owner_documents = false;
    bool include_invalidated_owner_documents = false;
    bool require_owner_export_ready = false;
    bool require_owner_heavyweight_governance = false;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    SearchSort sort = SearchSort::ModifiedDesc;
};

struct DocumentLineageEdgeQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId owner_document_id;
    StableId from_node_id;
    StableId to_node_id;
    std::vector<LineageEdgeKind> kinds;
    std::vector<DocumentState> owner_document_states;
    std::vector<GovernanceTier> owner_governance_tiers;
    std::vector<GovernanceHealth> owner_governance_health_states;
    std::string note;
    std::optional<bool> required;
    bool include_archived_owner_documents = false;
    bool include_invalidated_owner_documents = false;
    bool require_owner_export_ready = false;
    bool require_owner_heavyweight_governance = false;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    SearchSort sort = SearchSort::ModifiedDesc;
};

struct DocumentResourceSummary {
    i64 canvas_area_pixels = 0;
    i64 crop_area_pixels = 0;
    i64 visible_area_pixels = 0;
    i64 export_area_pixels = 0;
    i64 active_canvas_surface_area_pixels = 0;
    i64 stored_canvas_surface_area_pixels = 0;
    i32 canvas_count = 0;
    i32 enabled_canvas_count = 0;
    i32 locked_canvas_count = 0;
    i32 dependency_count = 0;
    i32 required_dependency_count = 0;
    i32 canvas_dependency_reference_count = 0;
    i64 dependency_bytes = 0;
    i64 bytes_per_pixel = 0;
    i64 estimated_working_set_bytes = 0;
    i64 estimated_export_bytes = 0;
    i64 estimated_recovery_bytes = 0;
    i64 max_canvas_area_pixels = 0;
    i64 max_export_area_pixels = 0;
    bool tiled_storage = false;
    bool high_bit_depth = false;
    bool large_canvas = false;
    bool heavy_dependency_graph = false;
};

struct DependencyHealthRecord {
    StableId synthetic_id;
    StableId object_id;
    DependencyKind kind = DependencyKind::Asset;
    DependencyState state = DependencyState::Resolved;
    std::string role;
    std::string locator;
    std::string version_label;
    bool required = true;
    i64 estimated_bytes = 0;
    i32 reference_count = 0;
};

struct DocumentDependencySearchResult {
    StableId synthetic_id;
    ImageDocumentId owner_document_id;
    ProjectId project_id;
    StableId object_id;
    std::string document_name;
    std::string asset_name;
    std::string asset_path;
    DependencyKind kind = DependencyKind::Asset;
    DependencyState state = DependencyState::Resolved;
    std::string role;
    std::string locator;
    std::string version_label;
    i64 estimated_bytes = 0;
    i32 reference_count = 0;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    i64 revision = 0;
    bool required = true;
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

struct DocumentLineageNodeSearchResult {
    StableId synthetic_id;
    ImageDocumentId owner_document_id;
    ProjectId project_id;
    StableId object_id;
    LineageNodeKind kind = LineageNodeKind::Document;
    std::string document_name;
    std::string scope;
    std::string label;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    i64 revision = 0;
    bool primary = false;
    bool terminal = false;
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

struct DocumentLineageEdgeSearchResult {
    StableId synthetic_id;
    ImageDocumentId owner_document_id;
    ProjectId project_id;
    StableId from_node_id;
    StableId to_node_id;
    StableId from_object_id;
    StableId to_object_id;
    LineageNodeKind from_kind = LineageNodeKind::Document;
    LineageNodeKind to_kind = LineageNodeKind::Document;
    std::string document_name;
    std::string from_scope;
    std::string to_scope;
    std::string from_label;
    std::string to_label;
    LineageEdgeKind kind = LineageEdgeKind::SourceAsset;
    std::string note;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    i64 revision = 0;
    bool required = true;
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

struct DocumentLineageNode {
    StableId synthetic_id;
    StableId object_id;
    LineageNodeKind kind = LineageNodeKind::Document;
    std::string scope;
    std::string label;
    bool primary = false;
    bool terminal = false;
};

struct DocumentLineageEdge {
    StableId synthetic_id;
    StableId from_node_id;
    StableId to_node_id;
    LineageEdgeKind kind = LineageEdgeKind::SourceAsset;
    bool required = true;
    std::string note;
};

struct DocumentLineageGraph {
    std::vector<DocumentLineageNode> nodes;
    std::vector<DocumentLineageEdge> edges;
    i32 max_depth = 0;
    bool rooted_in_source_asset = false;
    bool has_output_version = false;
};

struct DocumentGovernanceProfile {
    GovernanceTier tier = GovernanceTier::Lightweight;
    GovernanceHealth health = GovernanceHealth::Nominal;
    bool export_ready = false;
    i32 unresolved_required_dependencies = 0;
    i32 unresolved_optional_dependencies = 0;
    i32 external_locator_dependencies = 0;
    i32 dangling_canvas_dependency_references = 0;
    i32 active_canvas_count = 0;
    i32 root_canvas_count = 0;
    i32 nested_canvas_count = 0;
    i32 leaf_canvas_count = 0;
    i32 leaf_export_gap_count = 0;
    i32 lineage_node_count = 0;
    i32 lineage_edge_count = 0;
    i32 ancestry_depth = 0;
    i32 max_canvas_depth = 0;
    i64 peak_canvas_area_pixels = 0;
    i64 projected_export_bytes = 0;
    i64 projected_recovery_bytes = 0;
};

struct ImageCanvasQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId owner_document_id;
    ImageDocumentId owner_parent_document_id;
    CanvasRegionId canvas_id;
    CanvasRegionId parent_canvas_id;
    StableId source_asset_id;
    SourceFrameId source_frame_id;
    SourceVersionId source_version_id;
    StableId source_version_lineage_id;
    StableId source_version_parent_version_id;
    OutputVersionId owner_output_version_id;
    StableId owner_output_version_lineage_id;
    StableId owner_output_version_parent_version_id;
    std::vector<DocumentState> owner_document_states;
    std::vector<GovernanceTier> owner_governance_tiers;
    std::vector<GovernanceHealth> owner_governance_health_states;
    std::string usage;
    std::optional<CanvasLayerRole> layer_role;
    std::optional<bool> enabled;
    std::optional<bool> locked;
    std::optional<bool> root_canvas;
    std::optional<BoundaryProvenance> canvas_boundary_provenance;
    std::optional<BoundaryProvenance> crop_boundary_provenance;
    std::optional<BoundaryProvenance> visible_boundary_provenance;
    std::optional<BoundaryProvenance> export_boundary_provenance;
    MetadataNumericRange canvas_print_width_range;
    MetadataNumericRange canvas_print_height_range;
    MetadataNumericRange crop_print_width_range;
    MetadataNumericRange crop_print_height_range;
    MetadataNumericRange visible_print_width_range;
    MetadataNumericRange visible_print_height_range;
    MetadataNumericRange export_print_width_range;
    MetadataNumericRange export_print_height_range;
    bool include_archived_owner_documents = false;
    bool include_invalidated_owner_documents = false;
    bool require_owner_export_ready = false;
    bool require_owner_heavyweight_governance = false;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    SearchSort sort = SearchSort::ModifiedDesc;
};

struct ImageCanvasSearchResult {
    CanvasRegionId canvas_id;
    CanvasRegionId parent_canvas_id;
    ImageDocumentId owner_document_id;
    ImageDocumentId owner_parent_document_id;
    ProjectId project_id;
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
    std::string document_name;
    std::string canvas_name;
    std::string usage;
    std::string source_version_label;
    CanvasLayerRole layer_role = CanvasLayerRole::Content;
    PixelRect canvas_bounds;
    PixelRect crop_bounds;
    PixelRect visible_bounds;
    PixelRect export_bounds;
    i64 order = 0;
    i64 dependency_count = 0;
    i64 revision = 0;
    i64 created_at_us = 0;
    i64 modified_at_us = 0;
    bool enabled = true;
    bool locked = false;
    bool root_canvas = true;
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

struct ImageDocumentVersionQuery {
    std::string text;
    ProjectId project_id;
    ImageDocumentId owner_document_id;
    StableId version_id;
    StableId lineage_id;
    StableId parent_version_id;
    std::vector<DocumentVersionScope> scopes;
    std::vector<DocumentState> owner_document_states;
    std::vector<GovernanceTier> owner_governance_tiers;
    std::vector<GovernanceHealth> owner_governance_health_states;
    std::optional<bool> current;
    std::optional<bool> locked;
    bool include_archived_owner_documents = false;
    bool include_invalidated_owner_documents = false;
    bool require_owner_export_ready = false;
    bool require_owner_heavyweight_governance = false;
    bool require_lifecycle_bound = false;
    bool require_project_binding = false;
    bool require_timeline_binding = false;
    bool require_history_binding = false;
    bool require_delivery_binding = false;
    SearchSort sort = SearchSort::ModifiedDesc;
};

struct ImageDocumentVersionSearchResult {
    ImageDocumentId owner_document_id;
    ProjectId project_id;
    OutputVersionId owner_output_version_id;
    StableId version_id;
    StableId lineage_id;
    StableId parent_version_id;
    DocumentVersionScope scope = DocumentVersionScope::Source;
    std::string document_name;
    std::string label;
    u32 revision = 1;
    i64 generation = 0;
    i64 created_at_us = 0;
    bool current = false;
    bool locked = false;
    DocumentState owner_document_state = DocumentState::Draft;
    GovernanceTier owner_governance_tier = GovernanceTier::Lightweight;
    GovernanceHealth owner_governance_health = GovernanceHealth::Nominal;
    bool lifecycle_bound = false;
    bool project_bound = false;
    bool timeline_bound = false;
    bool history_bound = false;
    bool delivery_bound = false;
};

class ImageDocument {
public:
    static Result<std::shared_ptr<ImageDocument>> create(const ImageDocumentCreateInfo& info);
    static Result<std::shared_ptr<ImageDocument>> deserialize(JsonReader& r);

    ImageDocumentId id() const { return id_; }
    ProjectId project_id() const { return project_id_; }
    const std::string& name() const { return name_; }
    const std::string& description() const { return description_; }
    DocumentState state() const { return state_; }
    const CanvasBoundaries& document_boundaries() const { return document_boundaries_; }
    bool document_boundaries_explicit() const { return document_boundaries_explicit_; }
    const DocumentSizeSemantics& size_semantics() const { return size_semantics_; }
    const DocumentResolution& resolution() const { return resolution_; }
    const DocumentGenealogy& genealogy() const { return genealogy_; }
    const node::ObjectLifecycleRoute& lifecycle_route() const { return lifecycle_route_; }
    const std::vector<DocumentVersionDescriptor>& archived_output_versions() const {
        return archived_output_versions_;
    }
    const std::vector<std::string>& tags() const { return tags_; }
    const std::vector<CanvasRegion>& canvases() const { return canvases_; }
    const std::vector<DocumentDependency>& dependencies() const { return dependencies_; }
    const std::vector<DocumentJournalEntry>& journal() const { return journal_; }
    const std::vector<DocumentRecoverySnapshot>& recovery_snapshots() const { return recovery_snapshots_; }
    i64 created_at_us() const { return created_at_us_; }
    i64 modified_at_us() const { return modified_at_us_; }
    u64 revision() const { return revision_; }

    Result<void> rename(std::string name);
    Result<void> set_description(std::string description);
    Result<void> set_tags(std::vector<std::string> tags);
    Result<void> add_tag(std::string tag);
    Result<void> remove_tag(std::string_view tag);
    Result<void> set_document_boundaries(const CanvasBoundaries& boundaries);
    Result<void> derive_document_boundaries_from_canvases();
    Result<void> set_size_semantics(const DocumentSizeSemantics& size_semantics);
    Result<void> set_resolution(const DocumentResolution& resolution);
    Result<void> set_genealogy(DocumentGenealogy genealogy);
    Result<DocumentVersionDescriptor> fork_output_version(std::string label = {},
                                                          std::string actor = {},
                                                          std::string reason = {});
    Result<DocumentVersionDescriptor> promote_archived_output_version(
        OutputVersionId id,
        std::string actor = {},
        std::string reason = {});
    Result<void> set_lifecycle_route(node::ObjectLifecycleRoute route);
    Result<void> set_canvas_regions(std::vector<CanvasRegion> canvases);
    Result<void> upsert_canvas(CanvasRegion canvas);
    Result<void> remove_canvas(CanvasRegionId id);
    const CanvasRegion* find_canvas(CanvasRegionId id) const;
    Result<void> add_dependency(DocumentDependency dependency);
    Result<void> remove_dependency(const StableId& object_id, DependencyKind kind);
    Result<void> remove_dependency(std::string_view locator, DependencyKind kind);
    bool depends_on(const StableId& object_id) const;
    Result<void> transition_state(DocumentState target,
                                  std::string actor = {},
                                  std::string reason = {});
    Result<DocumentRecoverySnapshot> create_recovery_snapshot(RecoveryReason reason,
                                                             std::string note = {});
    Result<void> set_recovery_snapshot_state(const RecoverySnapshotId& id,
                                             RecoveryState state,
                                             std::string actor = {},
                                             std::string note = {});
    Result<void> restore_recovery_snapshot(const RecoverySnapshotId& id,
                                           std::string actor = {});
    Result<void> restore_recovery_snapshot(const DocumentRecoverySnapshot& snapshot,
                                           std::string actor = {});

    Result<PixelRect> extent_bounds(DocumentExtentKind kind) const;
    PixelRect canvas_bounds() const;
    PixelRect crop_bounds() const;
    PixelRect visible_bounds() const;
    PixelRect export_bounds() const;
    DocumentResourceSummary resource_summary() const;
    std::vector<DependencyHealthRecord> dependency_health(
        const AssetRegistry* asset_registry = nullptr) const;
    DocumentLineageGraph lineage_graph() const;
    DocumentGovernanceProfile governance_profile(
        const AssetRegistry* asset_registry = nullptr) const;
    bool is_export_ready(const AssetRegistry* asset_registry = nullptr) const;
    bool requires_heavyweight_governance() const;
    i64 estimated_working_set_bytes() const;

    Status serialize(JsonWriter& w) const;

private:
    ImageDocument() = default;

    Result<void> validate_invariants() const;
    Result<bool> refresh_document_boundaries_from_canvases_if_derived();
    void touch(bool content_changed);
    void append_journal(std::string action,
                        std::string message,
                        DocumentState from_state,
                        DocumentState to_state,
                        std::string actor = {});
    static OutputVersionId generate_output_version();

    ImageDocumentId id_;
    ProjectId project_id_;
    std::string name_;
    std::string description_;
    DocumentState state_ = DocumentState::Draft;
    DocumentSizeSemantics size_semantics_;
    DocumentResolution resolution_;
    DocumentGenealogy genealogy_;
    node::ObjectLifecycleRoute lifecycle_route_;
    std::vector<DocumentVersionDescriptor> archived_output_versions_;
    std::vector<std::string> tags_;
    std::vector<CanvasRegion> canvases_;
    std::vector<DocumentDependency> dependencies_;
    std::vector<DocumentJournalEntry> journal_;
    std::vector<DocumentRecoverySnapshot> recovery_snapshots_;
    i64 created_at_us_ = 0;
    i64 modified_at_us_ = 0;
    u64 revision_ = 0;
    CanvasBoundaries document_boundaries_;
    bool document_boundaries_explicit_ = false;
};

class ImageDocumentRepository {
public:
    ImageDocumentRepository();
    explicit ImageDocumentRepository(std::shared_ptr<AssetRegistry> asset_registry);
    ImageDocumentRepository(std::shared_ptr<IMetadataStore> metadata_store,
                            std::shared_ptr<AssetRegistry> asset_registry);

    Result<std::shared_ptr<ImageDocument>> create_document(const ImageDocumentCreateInfo& info);
    Result<void> upsert(std::shared_ptr<ImageDocument> document);
    std::shared_ptr<ImageDocument> find(ImageDocumentId id) const;
    std::vector<std::shared_ptr<ImageDocument>> all_documents() const;
    std::vector<std::shared_ptr<ImageDocument>> search(const ImageDocumentQuery& query) const;
    std::vector<ImageCanvasSearchResult> search_canvases(const ImageCanvasQuery& query) const;
    std::vector<ImageDocumentVersionSearchResult> search_versions(
        const ImageDocumentVersionQuery& query) const;
    std::vector<DocumentDependencySearchResult> search_dependencies(
        const DocumentDependencyQuery& query) const;
    std::vector<DocumentLineageNodeSearchResult> search_lineage_nodes(
        const DocumentLineageNodeQuery& query) const;
    std::vector<DocumentLineageEdgeSearchResult> search_lineage_edges(
        const DocumentLineageEdgeQuery& query) const;
    Result<DocumentJournalEntry> find_journal_entry(DocumentJournalId id) const;
    std::vector<DocumentJournalEntry> search_journal(const DocumentJournalQuery& query) const;
    Result<DocumentRecoverySnapshot> find_recovery_snapshot(RecoverySnapshotId id) const;
    std::vector<DocumentRecoverySnapshot> search_recovery_snapshots(
        const DocumentRecoveryQuery& query) const;
    Result<void> erase(ImageDocumentId id);
    Result<void> transition(ImageDocumentId id,
                            DocumentState target,
                            std::string actor = {},
                            std::string reason = {});
    Result<DocumentVersionDescriptor> fork_output_version(ImageDocumentId id,
                                                          std::string label = {},
                                                          std::string actor = {},
                                                          std::string reason = {});
    Result<DocumentVersionDescriptor> promote_archived_output_version(
        ImageDocumentId id,
        OutputVersionId version_id,
        std::string actor = {},
        std::string reason = {});
    Result<DocumentRecoverySnapshot> checkpoint(ImageDocumentId id,
                                                RecoveryReason reason,
                                                std::string note = {});
    Result<void> set_recovery_snapshot_state(ImageDocumentId id,
                                             RecoverySnapshotId snapshot_id,
                                             RecoveryState state,
                                             std::string actor = {},
                                             std::string note = {});
    Result<void> restore(ImageDocumentId id,
                         RecoverySnapshotId snapshot_id,
                         std::string actor = {});
    Result<void> rebuild_index();
    Result<void> load(std::string_view path);
    Result<void> save(std::string_view path) const;

    std::shared_ptr<IMetadataStore> metadata_store() const { return metadata_store_; }
    std::shared_ptr<AssetRegistry> asset_registry() const { return asset_registry_; }

private:
    Result<void> clear_indexed_metadata(ImageDocumentId id);
    Result<void> validate_dependencies(const ImageDocument& document,
                                       bool require_resolved = false) const;
    Result<void> index_document(const ImageDocument& document);

    mutable std::shared_mutex mutex_;
    std::unordered_map<ImageDocumentId, std::shared_ptr<ImageDocument>> documents_;
    std::unordered_map<ImageDocumentId, std::vector<StableId>> indexed_object_ids_;
    std::shared_ptr<IMetadataStore> metadata_store_;
    std::shared_ptr<AssetRegistry> asset_registry_;
};

} // namespace hola::img
