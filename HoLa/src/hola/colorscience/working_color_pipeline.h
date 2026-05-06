#pragma once

#include "hola/color/grading_engine.h"
#include "hola/core/cancel_token.h"
#include "hola/core/semantic_version.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/core/types.h"
#include "hola/colorscience/grading.h"
#include "hola/colorscience/lut.h"
#include "hola/colorscience/tonemap.h"
#include "hola/img/image.h"
#include "hola/node/object_model.h"

#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace hola::color {

struct WorkingColorNodeIdTag {};
using WorkingColorNodeId = TypedId<WorkingColorNodeIdTag>;

enum class WorkingColorNodeKind : i32 {
    InputEndpoint = 0,
    ColorTransform = 1,
    Grade = 2,
    Lut1D = 3,
    Lut3D = 4,
    ToneMap = 5,
    DisplayTransform = 6,
    OutputEndpoint = 7,
    Bridge = 8,
};

enum class WorkingColorIssueSeverity : i32 {
    Info = 0,
    Warning = 1,
    Error = 2,
};

enum class WorkingColorNodePlacementMode : i32 {
    Auto = 0,
    Manual = 1,
};

struct WorkingColorNodePlacement {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 width = 240.0f;
    f32 height = 120.0f;
    i32 column = 0;
    i32 row = 0;
    i32 sort_key = 0;
    WorkingColorNodePlacementMode mode = WorkingColorNodePlacementMode::Auto;
    bool mode_explicit = false;
};

struct WorkingColorNodePlacementUpdate {
    WorkingColorNodeId node_id;
    WorkingColorNodePlacement placement;
};

struct WorkingColorEndpointSettings {
    std::string label;
    ColorSpace color_space = ColorSpace::sRGB;
    TransferFunction transfer = TransferFunction::sRGB;
    bool clamp_to_unit = false;
};

struct WorkingColorTransformSettings {
    ColorSpace src_color_space = ColorSpace::sRGB;
    TransferFunction src_transfer = TransferFunction::sRGB;
    ColorSpace dst_color_space = ColorSpace::ACEScg;
    TransferFunction dst_transfer = TransferFunction::Linear;
    bool clamp_output = false;
};

struct WorkingColorGradeSettings {
    bool enable_cdl = false;
    CDL cdl;

    bool enable_lift_gamma_gain = false;
    LiftGammaGain lift_gamma_gain;

    bool enable_color_balance = false;
    ColorBalance color_balance;

    bool enable_white_balance = false;
    f32 temperature_k = 6500.0f;
    f32 tint = 0.0f;

    f32 exposure_ev = 0.0f;
    f32 contrast = 1.0f;
    f32 contrast_pivot = 0.18f;
    f32 saturation = 1.0f;
    f32 hue_shift_degrees = 0.0f;
    bool clamp_output = false;
};

struct WorkingColorLut1DSettings {
    std::string asset_ref;
    bool bypass_if_missing = true;
};

struct WorkingColorLut3DSettings {
    std::string asset_ref;
    bool bypass_if_missing = true;
};

struct WorkingColorDisplaySettings {
    std::string profile_name = "SDR sRGB";
    ColorSpace color_space = ColorSpace::sRGB;
    TransferFunction transfer = TransferFunction::sRGB;
    f32 peak_luminance = 100.0f;
    f32 min_luminance = 0.05f;
    f32 white_point_x = 0.3127f;
    f32 white_point_y = 0.3290f;
    bool is_hdr = false;
    bool apply_calibration_lut = true;
    bool apply_tone_map = false;
    ToneMapParams tone_map;
    std::string calibration_lut_asset_ref;
};

struct WorkingColorBridgeSettings {
    std::string bridge_key;
    std::string source_route;
    std::string target_route;
    std::string payload;
};

enum class WorkingColorReferenceSource : i32 {
    Unknown = 0,
    InputEndpoint = 1,
    ColorTransform = 2,
    DisplayTransform = 3,
    OutputEndpoint = 4,
};

enum class WorkingColorReferenceMode : i32 {
    Auto = 0,
    Explicit = 1,
};

struct WorkingColorSceneReferenceConfig {
    WorkingColorReferenceMode mode = WorkingColorReferenceMode::Auto;
    WorkingColorReferenceSource source = WorkingColorReferenceSource::Unknown;
    WorkingColorNodeId source_node;
    ColorSpace color_space = ColorSpace::ACEScg;
    TransferFunction transfer = TransferFunction::Linear;
};

struct WorkingColorDisplayReferenceConfig {
    WorkingColorReferenceMode mode = WorkingColorReferenceMode::Auto;
    WorkingColorReferenceSource source = WorkingColorReferenceSource::Unknown;
    WorkingColorNodeId source_node;
    std::string profile_name = "SDR sRGB";
    ColorSpace color_space = ColorSpace::sRGB;
    TransferFunction transfer = TransferFunction::sRGB;
    f32 peak_luminance = 100.0f;
    f32 min_luminance = 0.05f;
    f32 white_point_x = 0.3127f;
    f32 white_point_y = 0.3290f;
    bool is_hdr = false;
};

struct WorkingColorReferenceSemantics {
    SemanticVersion schema_version;
    WorkingColorSceneReferenceConfig scene;
    WorkingColorDisplayReferenceConfig display;
};

using WorkingColorNodeSettings = std::variant<
    std::monostate,
    WorkingColorEndpointSettings,
    WorkingColorTransformSettings,
    WorkingColorGradeSettings,
    WorkingColorLut1DSettings,
    WorkingColorLut3DSettings,
    ToneMapParams,
    WorkingColorDisplaySettings,
    WorkingColorBridgeSettings>;

struct WorkingColorNode {
    WorkingColorNodeId id = WorkingColorNodeId::generate();
    std::string name;
    WorkingColorNodeKind kind = WorkingColorNodeKind::ColorTransform;
    bool enabled = true;
    f32 mix = 1.0f;
    WorkingColorNodePlacement placement;
    WorkingColorNodeSettings settings;
    std::string notes;
};

struct WorkingColorEdge {
    WorkingColorNodeId from;
    WorkingColorNodeId to;
    bool enabled = true;
};

struct WorkingColorGraph {
    WorkingColorNodeId input_node;
    WorkingColorNodeId output_node;
    WorkingColorReferenceSemantics reference_semantics;
    std::vector<WorkingColorNode> nodes;
    std::vector<WorkingColorEdge> edges;
};

struct WorkingColorIssue {
    WorkingColorIssueSeverity severity = WorkingColorIssueSeverity::Info;
    std::string code;
    std::string message;
    std::string context;
    std::optional<WorkingColorNodeId> node_id;
};

struct WorkingColorValidationReport {
    std::vector<WorkingColorIssue> issues;
    std::vector<WorkingColorNodeId> active_order;
    i32 node_count = 0;
    i32 edge_count = 0;

    bool has_errors() const;
    bool has_warnings() const;
};

struct WorkingColorLayoutConfig {
    f32 origin_x = 80.0f;
    f32 origin_y = 80.0f;
    f32 column_gap = 320.0f;
    f32 row_gap = 180.0f;
    f32 node_width = 240.0f;
    f32 node_height = 120.0f;
};

struct WorkingColorLayoutDiagnostics {
    i32 node_count = 0;
    i32 explicitly_positioned_nodes = 0;
    i32 auto_layout_candidates = 0;
    i32 duplicate_grid_slots = 0;
    i32 overlapping_node_pairs = 0;
    i32 backflow_edges = 0;
    i32 undersized_nodes = 0;
    bool requires_reflow = false;
};

struct WorkingColorLayoutNormalizationResult {
    WorkingColorGraph graph;
    WorkingColorLayoutDiagnostics original_layout;
    WorkingColorLayoutDiagnostics normalized_layout;
    std::vector<WorkingColorIssue> repairs;
    std::string fingerprint;
    bool changed = false;
    bool reflowed = false;
    bool formalized_placement_modes = false;
};

struct WorkingColorAssetResolver {
    std::function<std::shared_ptr<Lut1D>(std::string_view)> resolve_lut1d;
    std::function<std::shared_ptr<Lut3D>(std::string_view)> resolve_lut3d;
};

struct WorkingColorExecutionStep {
    WorkingColorNodeId source_node;
    WorkingColorNodeKind kind = WorkingColorNodeKind::ColorTransform;
    f32 mix = 1.0f;
    ColorSpace input_color_space = ColorSpace::Linear;
    TransferFunction input_transfer = TransferFunction::Linear;
    ColorSpace output_color_space = ColorSpace::Linear;
    TransferFunction output_transfer = TransferFunction::Linear;
    WorkingColorNodeSettings settings;
};

struct WorkingColorBridgeRecord {
    WorkingColorNodeId source_node;
    std::string bridge_key;
    std::string source_route;
    std::string target_route;
    std::string payload;
};

struct WorkingColorExecutionPlan {
    SemanticVersion schema_version{1, 0, 0};
    WorkingColorNodeId input_node;
    WorkingColorNodeId output_node;
    ColorSpace initial_color_space = ColorSpace::Linear;
    TransferFunction initial_transfer = TransferFunction::Linear;
    ColorSpace final_color_space = ColorSpace::Linear;
    TransferFunction final_transfer = TransferFunction::Linear;
    std::vector<WorkingColorExecutionStep> steps;
    std::vector<WorkingColorBridgeRecord> bridges;
    std::string fingerprint;
};

struct WorkingColorBufferStats {
    i32 pixel_count = 0;
    i32 nan_pixels = 0;
    i32 inf_pixels = 0;
    i32 negative_pixels = 0;
    i32 above_unit_pixels = 0;
    std::array<f32, 3> min_rgb{0.0f, 0.0f, 0.0f};
    std::array<f32, 3> max_rgb{0.0f, 0.0f, 0.0f};
    std::array<f32, 3> mean_rgb{0.0f, 0.0f, 0.0f};
};

struct WorkingColorSanitizeResult {
    WorkingColorGraph graph;
    std::vector<WorkingColorIssue> repairs;
};

WorkingColorNodeSettings make_default_working_color_node_settings(
    WorkingColorNodeKind kind);

WorkingColorGraph make_default_working_color_graph(
    ColorSpace input_color_space = ColorSpace::sRGB,
    TransferFunction input_transfer = TransferFunction::sRGB,
    ColorSpace working_color_space = ColorSpace::ACEScg,
    TransferFunction working_transfer = TransferFunction::Linear,
    ColorSpace output_color_space = ColorSpace::sRGB,
    TransferFunction output_transfer = TransferFunction::sRGB);

WorkingColorNode* find_working_color_node(WorkingColorGraph& graph, WorkingColorNodeId id);
const WorkingColorNode* find_working_color_node(const WorkingColorGraph& graph, WorkingColorNodeId id);

WorkingColorNodePlacement suggest_working_color_node_placement(
    const WorkingColorGraph& graph,
    WorkingColorNodeKind kind,
    const WorkingColorLayoutConfig& config = {});

Result<WorkingColorNodeId> add_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeKind kind,
    WorkingColorNodePlacement placement = {},
    std::string name = {});

Result<WorkingColorNodeId> insert_working_color_node_between(
    WorkingColorGraph& graph,
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    WorkingColorNodeKind kind,
    std::string name = {});

Result<void> remove_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    bool reconnect_neighbors = true);

Result<void> connect_working_color_nodes(
    WorkingColorGraph& graph,
    WorkingColorNodeId from,
    WorkingColorNodeId to,
    bool enabled = true);

Result<void> disconnect_working_color_nodes(
    WorkingColorGraph& graph,
    WorkingColorNodeId from,
    WorkingColorNodeId to);

Result<void> move_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    WorkingColorNodePlacement placement);

Result<void> apply_working_color_node_placements(
    WorkingColorGraph& graph,
    const std::vector<WorkingColorNodePlacementUpdate>& updates);

Result<void> rename_working_color_node(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    std::string name);

Result<void> set_working_color_node_enabled(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    bool enabled);

Result<void> set_working_color_node_mix(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    f32 mix);

Result<void> update_working_color_node_settings(
    WorkingColorGraph& graph,
    WorkingColorNodeId id,
    WorkingColorNodeSettings settings);

WorkingColorValidationReport validate_working_color_graph(const WorkingColorGraph& graph);
WorkingColorValidationReport validate_working_color_graph(
    const WorkingColorGraph& graph,
    const WorkingColorAssetResolver& assets);
WorkingColorSanitizeResult sanitize_working_color_graph(const WorkingColorGraph& graph);
WorkingColorLayoutDiagnostics diagnose_working_color_layout(const WorkingColorGraph& graph);
WorkingColorLayoutNormalizationResult normalize_working_color_graph_layout(
    const WorkingColorGraph& graph,
    const WorkingColorLayoutConfig& config = {});
void assign_working_color_layout(
    WorkingColorGraph& graph,
    const WorkingColorLayoutConfig& config = {});
void normalize_working_color_graph_placement_modes(
    WorkingColorGraph& graph,
    const WorkingColorLayoutConfig& config = {});

Result<WorkingColorExecutionPlan> compile_working_color_graph(const WorkingColorGraph& graph);

Result<void> execute_working_color_plan(
    const WorkingColorExecutionPlan& plan,
    f32* data,
    i32 pixel_count,
    i32 channels,
    const WorkingColorAssetResolver& assets = {});

WorkingColorBufferStats analyze_working_color_buffer(
    const f32* data,
    i32 pixel_count,
    i32 channels);

WorkingColorReferenceSemantics effective_working_color_reference_semantics(
    const WorkingColorGraph& graph);

Result<std::string> serialize_working_color_graph_json(const WorkingColorGraph& graph);
Result<WorkingColorGraph> deserialize_working_color_graph_json(std::string_view json);
// Structural hash of the serialized graph payload.
std::string fingerprint_working_color_graph(const WorkingColorGraph& graph);
// Production fingerprint that includes executable semantics and node layout state.
std::string fingerprint_working_color_graph_state(const WorkingColorGraph& graph);

struct WorkingColorDocumentIdTag {};
using WorkingColorDocumentId = TypedId<WorkingColorDocumentIdTag>;

struct WorkingColorVersionIdTag {};
using WorkingColorVersionId = TypedId<WorkingColorVersionIdTag>;

struct WorkingColorAuditIdTag {};
using WorkingColorAuditId = TypedId<WorkingColorAuditIdTag>;

struct WorkingColorRecoveryIdTag {};
using WorkingColorRecoveryId = TypedId<WorkingColorRecoveryIdTag>;

struct WorkingColorTaskIdTag {};
using WorkingColorTaskId = TypedId<WorkingColorTaskIdTag>;

enum class WorkingColorVersionState : i32 {
    Draft = 0,
    Approved = 1,
    Published = 2,
    Archived = 3,
};

enum class WorkingColorAuditAction : i32 {
    DocumentCreated = 0,
    VersionCreated = 1,
    GraphUpdated = 2,
    VersionActivated = 3,
    VersionApproved = 4,
    VersionPublished = 5,
    VersionArchived = 6,
    RecoveryCreated = 7,
    RecoveryRestored = 8,
    BatchRendered = 9,
    BackgroundTaskQueued = 10,
    BackgroundTaskStarted = 11,
    BackgroundTaskCompleted = 12,
    BackgroundTaskFailed = 13,
    LifecycleRouteUpdated = 14,
    GovernanceRulesUpdated = 15,
    WorkspaceSynchronized = 16,
    LayoutUpdated = 17,
};

enum class WorkingColorRecoveryReason : i32 {
    AutoSave = 0,
    OperatorCheckpoint = 1,
    PreBatch = 2,
    CompileFailure = 3,
    RuntimeFailure = 4,
};

struct WorkingColorVersion {
    WorkingColorVersionId id = WorkingColorVersionId::generate();
    node::VersionBoundary boundary;
    std::string name;
    WorkingColorGraph graph;
    std::string fingerprint;
    WorkingColorVersionState state = WorkingColorVersionState::Draft;
    i64 created_at_us = 0;
    i64 updated_at_us = 0;
    std::string summary;
};

struct WorkingColorAuditEntry {
    WorkingColorAuditId id = WorkingColorAuditId::generate();
    WorkingColorVersionId version_id;
    WorkingColorAuditAction action = WorkingColorAuditAction::GraphUpdated;
    std::string actor;
    std::string summary;
    i64 timestamp_us = 0;
    std::string fingerprint;
};

struct WorkingColorRecoveryPoint {
    WorkingColorRecoveryId id = WorkingColorRecoveryId::generate();
    WorkingColorVersionId source_version_id;
    WorkingColorRecoveryReason reason = WorkingColorRecoveryReason::OperatorCheckpoint;
    std::string actor;
    std::string summary;
    i64 created_at_us = 0;
    std::string snapshot_json;
    std::string fingerprint;
};

struct WorkingColorDiagnosticsSnapshot {
    WorkingColorVersionId version_id;
    WorkingColorValidationReport validation;
    WorkingColorLayoutDiagnostics layout;
    std::optional<WorkingColorBufferStats> buffer_stats;
    std::vector<WorkingColorIssue> recovery_repairs;
    Status status;
    std::string fingerprint;
    bool compiled = false;
    bool recovered = false;
};

Result<std::string> serialize_working_color_diagnostics_snapshot_json(
    const WorkingColorDiagnosticsSnapshot& snapshot);
Result<WorkingColorDiagnosticsSnapshot> deserialize_working_color_diagnostics_snapshot_json(
    std::string_view json);

struct WorkingColorRecoveryPlan {
    WorkingColorVersionId source_version_id;
    WorkingColorRecoveryReason reason = WorkingColorRecoveryReason::CompileFailure;
    WorkingColorValidationReport validation;
    WorkingColorLayoutDiagnostics original_layout;
    WorkingColorLayoutDiagnostics recovered_layout;
    WorkingColorGraph recovered_graph;
    std::vector<WorkingColorIssue> repairs;
    std::string fingerprint;
    std::string summary;
};

enum class WorkingColorBridgeCapability : u64 {
    None = 0,
    ObserveProject = 1ull << 0,
    ObserveTimeline = 1ull << 1,
    AppendHistory = 1ull << 2,
    DeliverySubmit = 1ull << 3,
    DeliveryReview = 1ull << 4,
    DiagnosticsPublish = 1ull << 5,
    DiagnosticsRecover = 1ull << 6,
    BatchRender = 1ull << 7,
    AuditMirror = 1ull << 8,
};

using WorkingColorBridgeCapabilities = u64;

constexpr WorkingColorBridgeCapabilities operator|(WorkingColorBridgeCapability lhs,
                                                   WorkingColorBridgeCapability rhs) {
    return static_cast<WorkingColorBridgeCapabilities>(lhs) |
           static_cast<WorkingColorBridgeCapabilities>(rhs);
}

constexpr WorkingColorBridgeCapabilities operator|(WorkingColorBridgeCapabilities lhs,
                                                   WorkingColorBridgeCapability rhs) {
    return lhs | static_cast<WorkingColorBridgeCapabilities>(rhs);
}

constexpr WorkingColorBridgeCapabilities operator&(WorkingColorBridgeCapabilities lhs,
                                                   WorkingColorBridgeCapability rhs) {
    return lhs & static_cast<WorkingColorBridgeCapabilities>(rhs);
}

constexpr bool working_color_bridge_has_capability(WorkingColorBridgeCapabilities capabilities,
                                                   WorkingColorBridgeCapability capability) {
    return (capabilities & capability) != 0;
}

struct WorkingColorBridgeContract {
    std::string contract_key;
    std::string display_name;
    std::string bridge_key;
    std::string source_route = "core.color.working";
    std::string target_route;
    std::string source_module = "color";
    std::string target_module;
    std::string payload_kind = "json";
    SemanticVersion contract_version{1, 0, 0};
    WorkingColorBridgeCapabilities capabilities =
        static_cast<WorkingColorBridgeCapabilities>(WorkingColorBridgeCapability::AuditMirror);
    std::vector<std::string> metadata_keys;
    std::vector<std::string> tags;
    bool non_destructive = true;
    bool audit_required = true;
    bool recoverable = true;
    bool background_dispatch = false;
};

struct WorkingColorBridgeBinding {
    WorkingColorNodeId source_node;
    std::string bridge_key;
    std::string source_route;
    std::string target_route;
    node::LifecycleAnchor source_anchor;
    node::LifecycleAnchor target_anchor;
    WorkingColorBridgeContract contract;
    Status status;
    std::string payload;
    bool resolved = false;
    bool publish_blocking = false;
    bool audit_required = false;
    bool recoverable = true;
};

struct WorkingColorBridgeManifest {
    WorkingColorVersionId version_id;
    std::vector<WorkingColorBridgeBinding> bindings;
    Status status;
    i32 publish_blocking_count = 0;
    i32 audit_required_count = 0;
    i32 recoverable_count = 0;
    bool fully_resolved = false;
    bool contracts_valid = true;
};

struct WorkingColorGovernanceRules {
    SemanticVersion schema_version{1, 2, 0};
    bool require_lifecycle_route = true;
    bool require_resolved_bridges_for_publish = true;
    bool require_compilable_version_for_publish = true;
    bool require_layout_stability_for_publish = true;
    bool require_non_destructive_sessions = true;
    bool create_recovery_point_before_batch = true;
    bool audit_background_tasks = true;
    bool audit_batch_renders = true;
    bool auto_recovery_on_failure = true;
};

struct WorkingColorGovernanceReport {
    WorkingColorVersionId version_id;
    WorkingColorValidationReport validation;
    WorkingColorLayoutDiagnostics layout;
    Status compile_status;
    WorkingColorBridgeManifest bridge_manifest;
    bool layout_ready = true;
    bool lifecycle_bound = false;
    bool bridge_manifest_resolved = false;
    bool bridge_contracts_valid = false;
    bool publish_ready = false;
};

struct WorkingColorBatchItem {
    std::string item_id;
    std::string label;
    std::shared_ptr<img::Image> image;
};

struct WorkingColorBatchItemResult {
    std::string item_id;
    Status status;
    std::shared_ptr<img::Image> output;
    std::optional<WorkingColorBufferStats> output_stats;
};

struct WorkingColorBatchProgress {
    i32 current_item = 0;
    i32 total_items = 0;
    f32 fraction = 0.0f;
    std::string current_item_id;
};

struct WorkingColorBatchReport {
    WorkingColorVersionId version_id;
    i32 total_items = 0;
    i32 succeeded = 0;
    i32 failed = 0;
    Status status;
    std::vector<WorkingColorBatchItemResult> items;
};

enum class WorkingColorBackgroundTaskState : i32 {
    Pending = 0,
    Running = 1,
    Completed = 2,
    Failed = 3,
    Cancelled = 4,
};

struct WorkingColorBackgroundTask {
    WorkingColorTaskId id = WorkingColorTaskId::generate();
    std::string name;
    WorkingColorBackgroundTaskState state = WorkingColorBackgroundTaskState::Pending;
    WorkingColorVersionId version_id;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    f32 progress = 0.0f;
    std::string last_error;
};

std::string normalize_working_color_core_route(std::string_view route);
std::vector<std::string> working_color_bridge_capability_names(
    WorkingColorBridgeCapabilities capabilities);
WorkingColorBridgeCapabilities default_working_color_bridge_capabilities(
    std::string_view target_route,
    std::string_view bridge_key = {},
    std::string_view payload = {});
Status validate_working_color_bridge_contract(const WorkingColorBridgeContract& contract);
WorkingColorBridgeContract build_working_color_bridge_contract(
    const WorkingColorBridgeRecord& bridge);

class WorkingColorPipelineDocument {
public:
    explicit WorkingColorPipelineDocument(std::string name = "Working Color Pipeline");

    static SemanticVersion document_schema_version();

    WorkingColorDocumentId id() const { return id_; }
    const std::string& name() const { return name_; }
    void set_name(std::string name) { name_ = std::move(name); }

    const SemanticVersion& schema_version() const { return schema_version_; }
    const node::ObjectLifecycleRoute& lifecycle_route() const { return lifecycle_route_; }
    void set_lifecycle_route(node::ObjectLifecycleRoute route) { lifecycle_route_ = std::move(route); }
    const WorkingColorGovernanceRules& governance_rules() const { return governance_rules_; }
    void set_governance_rules(WorkingColorGovernanceRules rules) {
        rules.schema_version = schema_version_;
        governance_rules_ = std::move(rules);
    }
    Result<void> bind_lifecycle_route(
        node::ObjectLifecycleRoute route,
        std::string actor,
        std::string summary = {});
    Result<void> update_governance_rules(
        WorkingColorGovernanceRules rules,
        std::string actor,
        std::string summary = {});
    node::ObjectRef to_ref() const;
    Result<node::ObjectRef> version_ref(WorkingColorVersionId id) const;
    Result<node::ObjectRef> active_version_ref() const;

    const std::vector<WorkingColorVersion>& versions() const { return versions_; }
    const std::vector<WorkingColorAuditEntry>& audit_log() const { return audit_log_; }
    const std::vector<WorkingColorRecoveryPoint>& recovery_points() const { return recovery_points_; }

    WorkingColorVersionId active_version_id() const { return active_version_id_; }
    WorkingColorVersion* find_version(WorkingColorVersionId id);
    const WorkingColorVersion* find_version(WorkingColorVersionId id) const;
    WorkingColorVersion* active_version();
    const WorkingColorVersion* active_version() const;

    Result<WorkingColorVersionId> create_version(
        std::string name,
        std::string actor,
        std::string summary = {});

    Result<void> replace_version_graph(
        WorkingColorVersionId version_id,
        WorkingColorGraph graph,
        std::string actor,
        std::string summary = {});

    Result<void> set_active_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {});

    Result<void> approve_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {});

    Result<void> publish_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {});

    Result<void> archive_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {});

    Result<WorkingColorDiagnosticsSnapshot> diagnose_version(
        WorkingColorVersionId version_id,
        const WorkingColorAssetResolver& assets = {}) const;

    Result<WorkingColorDiagnosticsSnapshot> diagnose_version(
        WorkingColorVersionId version_id,
        const img::Image& probe_image,
        const WorkingColorAssetResolver& assets = {}) const;

    Result<std::shared_ptr<img::Image>> render_version(
        WorkingColorVersionId version_id,
        const img::Image& input,
        const WorkingColorAssetResolver& assets = {},
        CancelTokenPtr cancel = nullptr) const;

    Result<::hola::GradingStack> build_legacy_grading_stack(
        WorkingColorVersionId version_id,
        const WorkingColorAssetResolver& assets = {}) const;

    Result<std::vector<WorkingColorBridgeRecord>> describe_bridge_records(
        WorkingColorVersionId version_id) const;

    Result<WorkingColorBridgeManifest> build_bridge_manifest(
        WorkingColorVersionId version_id) const;

    Result<WorkingColorGovernanceReport> governance_report(
        WorkingColorVersionId version_id) const;

    Result<WorkingColorRecoveryPlan> plan_version_recovery(
        WorkingColorVersionId version_id,
        WorkingColorRecoveryReason reason = WorkingColorRecoveryReason::CompileFailure) const;

    Result<void> record_audit_event(
        WorkingColorVersionId version_id,
        WorkingColorAuditAction action,
        std::string actor,
        std::string summary,
        std::string fingerprint = {});

    Result<WorkingColorRecoveryId> create_recovery_point(
        WorkingColorVersionId version_id,
        WorkingColorRecoveryReason reason,
        std::string actor,
        std::string summary = {});

    Result<WorkingColorVersionId> restore_recovery_point(
        WorkingColorRecoveryId recovery_id,
        std::string actor,
        std::string summary = {});

    Result<WorkingColorVersionId> apply_recovery_plan(
        const WorkingColorRecoveryPlan& plan,
        std::string actor,
        std::string summary = {});

    Result<std::string> serialize_audit_log_json() const;
    Result<std::string> serialize_recovery_log_json() const;
    Result<std::string> serialize_json() const;
    static Result<WorkingColorPipelineDocument> deserialize_json(std::string_view json);

private:
    void append_audit(
        WorkingColorVersionId version_id,
        WorkingColorAuditAction action,
        std::string actor,
        std::string summary,
        std::string fingerprint = {});

    WorkingColorDocumentId id_ = WorkingColorDocumentId::generate();
    SemanticVersion schema_version_{1, 3, 0};
    std::string name_;
    WorkingColorVersionId active_version_id_;
    node::ObjectLifecycleRoute lifecycle_route_;
    WorkingColorGovernanceRules governance_rules_;
    std::vector<WorkingColorVersion> versions_;
    std::vector<WorkingColorAuditEntry> audit_log_;
    std::vector<WorkingColorRecoveryPoint> recovery_points_;
};

class WorkingColorBatchProcessor {
public:
    Result<WorkingColorBatchReport> run(
        const WorkingColorPipelineDocument& document,
        WorkingColorVersionId version_id,
        const std::vector<WorkingColorBatchItem>& items,
        const WorkingColorAssetResolver& assets = {},
        CancelTokenPtr cancel = nullptr);

    const WorkingColorBatchProgress& progress() const { return progress_; }

private:
    WorkingColorBatchProgress progress_;
};

class WorkingColorBackgroundQueue {
public:
    WorkingColorTaskId enqueue(
        std::string name,
        WorkingColorVersionId version_id,
        std::function<Result<void>(CancelTokenPtr)> fn);

    Result<void> process_next(CancelTokenPtr cancel = nullptr);
    Result<void> process_all(CancelTokenPtr cancel = nullptr);

    i32 pending_count() const;
    std::vector<WorkingColorBackgroundTask> pending_tasks() const;
    const std::vector<WorkingColorBackgroundTask>& completed_tasks() const { return completed_; }
    const std::vector<WorkingColorBackgroundTask>& failed_tasks() const { return failed_; }
    const std::vector<WorkingColorBackgroundTask>& cancelled_tasks() const { return cancelled_; }

private:
    struct PendingTask {
        WorkingColorBackgroundTask meta;
        std::function<Result<void>(CancelTokenPtr)> fn;
    };

    mutable std::mutex mutex_;
    std::deque<PendingTask> pending_;
    std::vector<WorkingColorBackgroundTask> completed_;
    std::vector<WorkingColorBackgroundTask> failed_;
    std::vector<WorkingColorBackgroundTask> cancelled_;
};

class WorkingColorPipelineCatalog {
public:
    WorkingColorPipelineCatalog() = default;

    std::shared_ptr<WorkingColorPipelineDocument> create_document(
        std::string name = "Working Color Pipeline");
    Result<void> upsert(std::shared_ptr<WorkingColorPipelineDocument> document);
    std::shared_ptr<WorkingColorPipelineDocument> find(WorkingColorDocumentId id) const;
    Result<void> remove(WorkingColorDocumentId id);
    std::vector<std::shared_ptr<WorkingColorPipelineDocument>> all_documents() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<WorkingColorDocumentId,
                       std::shared_ptr<WorkingColorPipelineDocument>,
                       TypedIdHash<WorkingColorDocumentIdTag>> documents_;
};

void register_working_color_pipeline_types();

std::function<Result<void>(CancelTokenPtr)> make_working_color_batch_task(
    WorkingColorPipelineDocument document,
    WorkingColorVersionId version_id,
    std::vector<WorkingColorBatchItem> items,
    WorkingColorAssetResolver assets,
    std::shared_ptr<WorkingColorBatchReport> report_sink = {});

} // namespace hola::color
