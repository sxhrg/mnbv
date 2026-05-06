#pragma once

#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/core/undo_system.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ui {

struct WorkbenchRect {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 w = 0.0f;
    f32 h = 0.0f;
};

enum class WorkbenchDockPlacement : i32 {
    Root = 0,
    Left,
    Right,
    Top,
    Bottom,
    Center,
    Tab,
    Floating,
};

enum class WorkbenchPanelLifecycle : i32 {
    Docked = 0,
    Floating,
    Suspended,
    Closed,
};

enum class WorkbenchBridgeChannel : i32 {
    Project = 0,
    Timeline,
    History,
    Automation,
    Diagnostics,
    Delivery,
    Plugin,
};

enum class WorkbenchTaskState : i32 {
    Queued = 0,
    Running,
    Completed,
    Failed,
    Cancelled,
};

enum class WorkbenchObjectKind : i32 {
    Workbench = 0,
    DockNode,
    Panel,
    Bridge,
    Task,
};

enum class WorkbenchAuditSeverity : i32 {
    Info = 0,
    Warning,
    Error,
    Critical,
};

enum class WorkbenchDiagnosticSeverity : i32 {
    Info = 0,
    Warning,
    Error,
    Critical,
};

enum class WorkbenchRecoveryActionKind : i32 {
    None = 0,
    DropBrokenBridge,
    RetryTask,
    RedockPanel,
    RebuildDockTree,
};

enum class WorkbenchDockNodeKind : i32 {
    Stack = 0,
    Split,
};

enum class WorkbenchDockSplitAxis : i32 {
    Horizontal = 0,
    Vertical,
};

struct WorkbenchPanelPolicy {
    bool closable = true;
    bool dockable = true;
    bool floatable = true;
    bool singleton = true;
    bool restorable = true;
    bool allow_plugin_bridge = true;
};

struct WorkbenchPanelGovernanceStamp {
    StableId manifest_id;
    StableId deployment_id;
    StableId revision_id;
    StableId recovery_cycle_id;
    std::string manifest_key;
    std::string manifest_version;
    std::string governance_bundle_path;
    i64 applied_at_ms = 0;
};

struct WorkbenchPanelState {
    StableId id;
    StableId dock_node_id;
    StableId bridge_id;
    std::string panel_key;
    std::string title;
    std::string workspace_key = "default";
    std::string plugin_key;
    WorkbenchPanelLifecycle lifecycle = WorkbenchPanelLifecycle::Docked;
    bool visible = true;
    bool focused = false;
    bool dirty = false;
    bool pinned = false;
    WorkbenchPanelPolicy policy;
    WorkbenchPanelGovernanceStamp governance;
    WorkbenchRect bounds;
};

struct WorkbenchDockNodeState {
    StableId id;
    StableId parent_id;
    WorkbenchDockNodeKind kind = WorkbenchDockNodeKind::Stack;
    WorkbenchDockSplitAxis split_axis = WorkbenchDockSplitAxis::Horizontal;
    f32 split_ratio = 0.5f;
    StableId first_child_id;
    StableId second_child_id;
    std::vector<StableId> panel_ids;
    StableId active_panel_id;
    WorkbenchRect bounds;
};

struct WorkbenchBridgeState {
    StableId id;
    StableId source_panel_id;
    StableId target_object_id;
    WorkbenchBridgeChannel channel = WorkbenchBridgeChannel::Project;
    std::string endpoint;
    std::string descriptor;
    bool healthy = true;
    i64 revision = 0;
    i64 created_at_ms = 0;
    i64 updated_at_ms = 0;
    std::string last_error;
};

struct WorkbenchTaskStateInfo {
    StableId id;
    std::string name;
    std::string batch_key;
    WorkbenchTaskState state = WorkbenchTaskState::Queued;
    f32 progress = 0.0f;
    i64 created_at_ms = 0;
    i64 updated_at_ms = 0;
    i64 completed_at_ms = 0;
    bool retryable = true;
    std::string detail;
    std::string last_error;
    std::vector<StableId> scope_panel_ids;
};

struct WorkbenchAuditRecord {
    i64 sequence = 0;
    i64 timestamp_ms = 0;
    WorkbenchAuditSeverity severity = WorkbenchAuditSeverity::Info;
    WorkbenchObjectKind object_kind = WorkbenchObjectKind::Workbench;
    StableId object_id;
    std::string category;
    std::string action;
    std::string message;
};

struct WorkbenchDiagnosticIssue {
    StableId issue_id;
    WorkbenchDiagnosticSeverity severity = WorkbenchDiagnosticSeverity::Info;
    WorkbenchRecoveryActionKind suggested_action = WorkbenchRecoveryActionKind::None;
    WorkbenchObjectKind object_kind = WorkbenchObjectKind::Workbench;
    StableId object_id;
    std::string code;
    std::string message;
};

struct WorkbenchDiagnosticReport {
    StableId report_id;
    i64 generated_at_ms = 0;
    i64 layout_revision = 0;
    std::vector<WorkbenchDiagnosticIssue> issues;

    bool healthy() const;
};

struct WorkbenchRecoveryAction {
    WorkbenchRecoveryActionKind kind = WorkbenchRecoveryActionKind::None;
    StableId subject_id;
    std::string note;
};

struct WorkbenchRecoveryPlan {
    StableId plan_id;
    StableId report_id;
    std::vector<WorkbenchRecoveryAction> actions;
};

struct WorkbenchDockTreeStructureStats {
    StableId root_dock_node_id;
    i32 dock_node_count = 0;
    i32 docked_panel_count = 0;
    i32 floating_panel_count = 0;
    i32 suspended_panel_count = 0;
};

struct WorkbenchDockTreeRecoveryDiff {
    bool rebuild_planned = false;
    bool rebuild_executed = false;
    WorkbenchDockTreeStructureStats before;
    WorkbenchDockTreeStructureStats after;
    i32 stale_node_count = 0;
    i32 repaired_stale_panel_binding_count = 0;
    StableId focused_panel_id_before;
    StableId focused_panel_id_after;
    bool focused_panel_changed = false;
    std::vector<StableId> reattached_root_panel_ids;
    std::vector<StableId> policy_floating_panel_ids;
    std::vector<StableId> policy_suspended_panel_ids;
};

struct WorkbenchLayoutSnapshot {
    StableId snapshot_id;
    SemanticVersion schema_version{1, 0, 0};
    std::string label;
    std::string workspace_key = "default";
    i64 captured_at_ms = 0;
    i64 revision = 0;
    StableId root_dock_node_id;
    StableId focused_panel_id;
    std::vector<WorkbenchPanelState> panels;
    std::vector<WorkbenchDockNodeState> dock_nodes;
    std::vector<WorkbenchBridgeState> bridges;
};

struct WorkbenchOptions {
    std::string workspace_key = "default";
    SemanticVersion schema_version{1, 0, 0};
    i32 max_audit_records = 512;
};

class Workbench final {
public:
    explicit Workbench(WorkbenchOptions options = {});

    Workbench(const Workbench&) = delete;
    Workbench& operator=(const Workbench&) = delete;

    const StableId& id() const;
    const WorkbenchOptions& options() const;
    Status set_workspace_key(std::string_view workspace_key);

    void attach_registry(ObjectRegistry* registry);
    void attach_metadata_store(IMetadataStore* metadata_store);
    void attach_undo_stack(UndoStack* undo_stack);

    ObjectRegistry* registry() const;
    IMetadataStore* metadata_store() const;
    UndoStack* undo_stack() const;

    Result<StableId> register_panel(WorkbenchPanelState panel);
    Status unregister_panel(const StableId& panel_id);

    const WorkbenchPanelState* panel(const StableId& panel_id) const;
    const WorkbenchPanelState* panel_by_key(std::string_view panel_key) const;
    std::vector<WorkbenchPanelState> panels() const;

    const WorkbenchDockNodeState* dock_node(const StableId& dock_node_id) const;
    std::vector<WorkbenchDockNodeState> dock_nodes() const;
    i64 layout_revision() const;

    Result<StableId> dock_panel(const StableId& panel_id,
                                WorkbenchDockPlacement placement,
                                const StableId& relative_panel_id = {},
                                f32 split_ratio = 0.5f);
    Status float_panel(const StableId& panel_id, const WorkbenchRect& bounds);
    Status suspend_panel(const StableId& panel_id, bool suspend);
    Status close_panel(const StableId& panel_id, bool close);
    Status set_panel_visibility(const StableId& panel_id, bool visible);
    Status focus_panel(const StableId& panel_id);
    Status stamp_panel_governance(const StableId& panel_id,
                                  const WorkbenchPanelGovernanceStamp& governance);
    Result<void> attach_panel_to_tab_group(const StableId& panel_id,
                                           const StableId& dock_node_id,
                                           i32 index = -1);
    Status set_active_tab(const StableId& dock_node_id, const StableId& panel_id);
    std::vector<StableId> panels_in_tab_group(const StableId& dock_node_id) const;

    Result<StableId> upsert_bridge(WorkbenchBridgeState bridge);
    Status remove_bridge(const StableId& bridge_id);
    Status mark_bridge_health(const StableId& bridge_id, bool healthy, std::string_view message = {});
    const WorkbenchBridgeState* bridge(const StableId& bridge_id) const;
    std::vector<WorkbenchBridgeState> bridges() const;
    std::vector<WorkbenchBridgeState> bridges_for_panel(const StableId& panel_id) const;

    Result<StableId> register_task(WorkbenchTaskStateInfo task);
    Status update_task_state(const StableId& task_id,
                             WorkbenchTaskState state,
                             f32 progress,
                             std::string_view detail = {},
                             std::string_view last_error = {});
    Status remove_task(const StableId& task_id);
    const WorkbenchTaskStateInfo* task(const StableId& task_id) const;
    std::vector<WorkbenchTaskStateInfo> tasks() const;
    std::vector<WorkbenchTaskStateInfo> tasks_for_panel(const StableId& panel_id) const;

    WorkbenchAuditRecord record_audit(WorkbenchAuditSeverity severity,
                                      WorkbenchObjectKind object_kind,
                                      const StableId& object_id,
                                      std::string_view category,
                                      std::string_view action,
                                      std::string_view message);
    std::vector<WorkbenchAuditRecord> audit_records() const;

    WorkbenchDiagnosticReport diagnose() const;
    WorkbenchRecoveryPlan build_recovery_plan(const WorkbenchDiagnosticReport& report) const;
    Status apply_recovery_plan(const WorkbenchRecoveryPlan& plan,
                               WorkbenchDockTreeRecoveryDiff* dock_tree_recovery_diff = nullptr);

    Result<WorkbenchLayoutSnapshot> capture_snapshot(std::string_view label = {}) const;
    Result<std::string> serialize_snapshot(const WorkbenchLayoutSnapshot& snapshot) const;
    Result<WorkbenchLayoutSnapshot> deserialize_snapshot(std::string_view json) const;
    Status restore_snapshot(const WorkbenchLayoutSnapshot& snapshot, bool push_undo_command);

    Signal<const WorkbenchPanelState&> on_panel_changed;
    Signal<const WorkbenchBridgeState&> on_bridge_changed;
    Signal<const WorkbenchTaskStateInfo&> on_task_changed;
    Signal<const WorkbenchAuditRecord&> on_audit_recorded;

private:
    struct RegistryEntry;

    void ensure_root_node_locked();
    StableId first_leaf_locked(const StableId& node_id) const;
    Status detach_panel_from_layout_locked(const StableId& panel_id);
    Result<void> attach_panel_to_leaf_locked(const StableId& panel_id,
                                             const StableId& dock_node_id,
                                             i32 index);
    void collapse_if_empty_locked(const StableId& dock_node_id);
    void recompute_layout_bounds_locked();
    void recompute_layout_bounds_recursive_locked(const StableId& dock_node_id,
                                                  const WorkbenchRect& bounds);
    void bump_layout_revision_locked();
    Status rebuild_dock_tree_locked(std::vector<WorkbenchPanelState>* emitted_panels,
                                    WorkbenchDockTreeRecoveryDiff* recovery_diff);

    void sync_workbench_metadata_locked() const;
    void sync_panel_metadata_locked(const WorkbenchPanelState& panel) const;
    void sync_bridge_metadata_locked(const WorkbenchBridgeState& bridge) const;
    void sync_task_metadata_locked(const WorkbenchTaskStateInfo& task) const;
    void remove_object_metadata_locked(const StableId& object_id) const;

    void register_runtime_object_locked(const StableId& object_id,
                                        WorkbenchObjectKind kind,
                                        std::string_view key) const;
    void unregister_runtime_object_locked(const StableId& object_id) const;
    void sync_runtime_objects_locked() const;

    Status restore_snapshot_locked(const WorkbenchLayoutSnapshot& snapshot);
    static i64 now_ms();

    StableId id_ = StableId::generate();
    WorkbenchOptions options_;
    ObjectRegistry* registry_ = nullptr;
    IMetadataStore* metadata_store_ = nullptr;
    UndoStack* undo_stack_ = nullptr;

    mutable std::mutex mutex_;
    std::unordered_map<StableId, WorkbenchPanelState, StableIdHash> panels_;
    std::unordered_map<std::string, StableId> panel_keys_;
    std::unordered_map<StableId, WorkbenchDockNodeState, StableIdHash> dock_nodes_;
    std::unordered_map<StableId, WorkbenchBridgeState, StableIdHash> bridges_;
    std::unordered_map<StableId, WorkbenchTaskStateInfo, StableIdHash> tasks_;
    std::vector<WorkbenchAuditRecord> audits_;
    StableId root_dock_node_id_;
    StableId focused_panel_id_;
    i64 next_audit_sequence_ = 1;
    i64 layout_revision_ = 0;
};

} // namespace hola::ui
