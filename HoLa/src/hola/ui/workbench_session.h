// hola/ui/workbench_session.h - Formal workbench governance and lifecycle session
#pragma once

#include "hola/automation/script_api.h"
#include "hola/automation/task_runner.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/ui/workbench.h"
#include "hola/ui/workbench_automation.h"
#include "hola/ui/workbench_bridge.h"
#include "hola/ui/workbench_report.h"
#include "hola/ui/workbench_script_api.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ui {

enum class WorkbenchWorkflowKind : i32 {
    LayoutMutation = 0,
    BridgeMutation,
    AutomationDispatch,
    DeliveryHandoff,
    DiagnosticsRecovery,
    PluginLifecycle,
    SceneSwitch,
};

struct WorkbenchSessionOptions {
    std::string workspace_key = "default";
    SemanticVersion schema_version{1, 0, 0};
    std::string lifecycle_surface = "hola.workbench";
    std::string governance_dir;
    bool auto_sync_workspace_entries = true;
    bool mirror_revision_to_metadata = true;
    i32 max_revision_records = 128;
};

struct WorkbenchSurfaceCacheState {
    StableId panel_id;
    StableId binding_entry_id;
    std::string cache_key;
    std::string workspace_key = "default";
    std::string kind = "recovery";
    std::string primary_path;
    std::string recovery_path;
    i64 last_sync_ms = 0;
    i64 layout_revision = 0;
    std::optional<bool> modified;
    std::optional<bool> restore_on_launch;

    bool present() const;
};

struct WorkbenchSurfaceBridgeSpec {
    StableId target_object_id;
    WorkbenchBridgeContract contract;
};

struct WorkbenchSurfaceDescriptor {
    WorkbenchPanelState panel;
    std::string binding_key;
    std::string module = "ui";
    std::string surface = "hola.workbench.panel";
    std::string kind = "panel";
    WorkbenchDockPlacement initial_placement = WorkbenchDockPlacement::Root;
    std::string relative_panel_key;
    f32 split_ratio = 0.5f;
    i32 tab_index = -1;
    bool apply_layout_on_register = true;
    WorkbenchSurfaceCacheState cache;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    std::vector<std::string> tags;
    std::vector<WorkbenchSurfaceBridgeSpec> bridges;
};

struct WorkbenchWorkspaceBinding {
    StableId entry_id;
    StableId panel_id;
    std::string binding_key;
    std::string module = "ui";
    std::string surface = "hola.workbench.panel";
    std::string kind = "panel";
    WorkbenchSurfaceCacheState cache;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    i64 last_sync_ms = 0;
    i64 layout_revision = 0;
    std::vector<std::string> tags;
};

struct WorkbenchSceneBindingState {
    StableId entry_id;
    std::string panel_key;
    std::string binding_key;
    std::string module = "ui";
    std::string surface = "hola.workbench.panel";
    std::string kind = "panel";
    WorkbenchSurfaceCacheState cache;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    std::vector<std::string> tags;
};

struct WorkbenchSceneState {
    StableId scene_id;
    std::string scene_key;
    std::string display_name;
    std::string workspace_key = "default";
    i64 captured_at_ms = 0;
    WorkbenchLayoutSnapshot snapshot;
    std::vector<WorkbenchSceneBindingState> bindings;
};

struct WorkbenchSceneSwitchResult {
    StableId scene_id;
    std::string scene_key;
    std::string display_name;
    std::string workspace_key = "default";
    i64 switched_at_ms = 0;
    i64 layout_revision = 0;
    i32 binding_count = 0;
};

struct WorkbenchActiveSceneState {
    StableId scene_id;
    std::string scene_key;
    std::string display_name;
    std::string workspace_key = "default";
};

struct WorkbenchLifecycleBindingImportResult {
    i32 imported_count = 0;
    i32 skipped_stale_entry_count = 0;
    std::optional<WorkbenchActiveSceneState> active_scene;
};

enum class WorkbenchSurfaceLayoutMutationKind : i32 {
    Dock = 0,
    Float,
    Suspend,
    Resume,
    Focus,
    Close,
    Reopen,
};

struct WorkbenchSurfaceLayoutMutationRequest {
    std::string panel_key;
    WorkbenchSurfaceLayoutMutationKind kind = WorkbenchSurfaceLayoutMutationKind::Dock;
    std::string workflow_key;
    std::string actor = "system";
    WorkbenchDockPlacement placement = WorkbenchDockPlacement::Root;
    std::string relative_panel_key;
    f32 split_ratio = 0.5f;
    i32 tab_index = -1;
    WorkbenchRect bounds;
    bool capture_governance_bundle = true;
    bool persist_governance_bundle = false;
    std::vector<std::string> tags;
};

struct WorkbenchWorkflowRequest {
    std::string workflow_key;
    std::string actor = "system";
    WorkbenchWorkflowKind kind = WorkbenchWorkflowKind::LayoutMutation;
    bool non_destructive = true;
    bool capture_governance_bundle = true;
    bool persist_governance_bundle = false;
    std::vector<StableId> subject_ids;
    std::vector<std::string> tags;
};

struct WorkbenchWorkflowSession {
    StableId session_id;
    std::string workflow_key;
    std::string actor = "system";
    WorkbenchWorkflowKind kind = WorkbenchWorkflowKind::LayoutMutation;
    bool non_destructive = true;
    bool capture_governance_bundle = true;
    bool persist_governance_bundle = false;
    bool active = false;
    i64 started_at_ms = 0;
    std::vector<StableId> subject_ids;
    std::vector<std::string> tags;
    WorkbenchLayoutSnapshot baseline_snapshot;
};

struct WorkbenchGovernanceRevision {
    StableId revision_id;
    StableId workflow_session_id;
    i64 revision = 0;
    i64 created_at_ms = 0;
    i64 layout_revision = 0;
    std::string workflow_key;
    std::string actor = "system";
    WorkbenchWorkflowKind kind = WorkbenchWorkflowKind::LayoutMutation;
    bool non_destructive = true;
    bool rolled_back = false;
    bool recovery_applied = false;
    std::string bundle_path;
    std::string note;
};

struct WorkbenchSurfaceLayoutMutationResult {
    StableId panel_id;
    StableId dock_node_id;
    std::string panel_key;
    WorkbenchSurfaceLayoutMutationKind kind = WorkbenchSurfaceLayoutMutationKind::Dock;
    i64 layout_revision = 0;
    WorkbenchPanelLifecycle lifecycle = WorkbenchPanelLifecycle::Docked;
    bool visible = true;
    bool focused = false;
    std::vector<StableId> tab_group_panel_ids;
    WorkbenchGovernanceRevision revision;
};

struct WorkbenchRecoveryCycle {
    StableId cycle_id;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    bool apply_requested = false;
    bool recovery_applied = false;
    Status apply_status;
    std::string bundle_path;
    WorkbenchDiagnosticReport diagnostic;
    WorkbenchRecoveryPlan recovery;
    std::optional<WorkbenchDockTreeRecoveryDiff> dock_tree_recovery;
    WorkbenchGovernanceBundle governance;
};

class WorkbenchSession final {
public:
    explicit WorkbenchSession(std::shared_ptr<Workbench> workbench,
                              WorkbenchSessionOptions options = {});

    WorkbenchSession(const WorkbenchSession&) = delete;
    WorkbenchSession& operator=(const WorkbenchSession&) = delete;

    const WorkbenchSessionOptions& options() const;
    std::shared_ptr<Workbench> workbench() const;

    void attach_registry(ObjectRegistry* registry);
    void attach_metadata_store(IMetadataStore* metadata_store);
    void attach_undo_stack(UndoStack* undo_stack);
    void attach_lifecycle_kernel(core::LifecycleKernel* lifecycle);
    void attach_task_queue(automation::TaskQueue* queue);
    void attach_script_control_plane(WorkbenchControlPlane* control_plane);
    void register_script_api(automation::ScriptAPI& api);

    automation::TaskRunner& task_runner();
    const automation::TaskRunner& task_runner() const;
    WorkbenchAutomationBridge& automation_bridge();
    const WorkbenchAutomationBridge& automation_bridge() const;

    Status start_background_processing();
    Status stop_background_processing(bool drain = true);

    Result<StableId> register_surface(const WorkbenchSurfaceDescriptor& descriptor);
    Status unregister_surface(const StableId& panel_id);
    Status unregister_surface_by_key(std::string_view panel_key);

    std::optional<WorkbenchWorkspaceBinding> binding_for_panel(const StableId& panel_id) const;
    std::optional<WorkbenchWorkspaceBinding> binding_by_key(std::string_view binding_key) const;
    std::vector<WorkbenchWorkspaceBinding> bindings() const;
    Status replace_bindings(const std::vector<WorkbenchWorkspaceBinding>& bindings);
    Result<WorkbenchLifecycleBindingImportResult> import_lifecycle_workspace_bindings();
    Result<WorkbenchTaskStateInfo> task_state(const StableId& task_id) const;
    Result<WorkbenchTaskStateInfo> wait_for_task(const StableId& task_id, i64 timeout_ms) const;
    Status retry_task(const StableId& task_id);
    Status forget_task(const StableId& task_id);
    std::optional<WorkbenchSurfaceCacheState> cache_for_panel(const StableId& panel_id) const;
    std::optional<WorkbenchSurfaceCacheState> cache_by_key(std::string_view cache_key) const;
    std::vector<WorkbenchSurfaceCacheState> caches() const;
    Result<WorkbenchSceneState> capture_scene(std::string_view scene_key,
                                              std::string_view display_name = {}) const;
    Result<std::string> serialize_scene(const WorkbenchSceneState& scene) const;
    Result<WorkbenchSceneState> deserialize_scene(std::string_view json) const;
    Result<WorkbenchSceneSwitchResult> switch_scene(const WorkbenchSceneState& scene);
    std::optional<WorkbenchActiveSceneState> active_scene() const;
    Status restore_active_scene(const std::optional<WorkbenchActiveSceneState>& scene);
    std::string active_scene_key() const;
    Result<WorkbenchSurfaceLayoutMutationResult> apply_surface_layout_mutation(
        const WorkbenchSurfaceLayoutMutationRequest& request,
        std::string_view note = {},
        std::string_view bundle_path = {});

    Result<WorkbenchWorkflowSession> begin_workflow(const WorkbenchWorkflowRequest& request);
    Result<WorkbenchGovernanceRevision> commit_workflow(WorkbenchWorkflowSession& session,
                                                        std::string_view note = {},
                                                        std::string_view bundle_path = {});
    Status rollback_workflow(WorkbenchWorkflowSession& session,
                             std::string_view note = {});
    Status import_revisions(const std::vector<WorkbenchGovernanceRevision>& revisions);

    Result<StableId> enqueue_batch(const automation::BatchTemplate& tmpl,
                                   WorkbenchBatchRequest request,
                                   std::string_view workflow_key = {});

    Result<WorkbenchGovernanceBundle> export_governance_bundle(std::string_view label = {},
                                                               std::string_view path = {}) const;
    Result<WorkbenchRecoveryCycle> run_recovery_cycle(bool apply_recovery,
                                                      std::string_view label = {},
                                                      std::string_view bundle_path = {});

    std::vector<WorkbenchGovernanceRevision> revisions() const;
    std::optional<WorkbenchGovernanceRevision> latest_revision() const;

    Signal<const WorkbenchWorkspaceBinding&> on_binding_changed;
    Signal<const WorkbenchGovernanceRevision&> on_revision_committed;
    Signal<const WorkbenchRecoveryCycle&> on_recovery_cycle_completed;

private:
    Result<WorkbenchWorkspaceBinding> upsert_binding_locked(const WorkbenchSurfaceDescriptor& descriptor,
                                                            const StableId& panel_id);
    Result<void> sync_binding_locked(const WorkbenchWorkspaceBinding& binding);
    Result<void> sync_all_bindings_locked(std::vector<WorkbenchWorkspaceBinding>* emitted);
    Status remove_binding_locked(const StableId& panel_id, WorkbenchWorkspaceBinding* removed = nullptr);

    Result<std::string> make_binding_metadata_locked(const WorkbenchWorkspaceBinding& binding) const;
    Result<std::string> resolve_bundle_path_locked(std::string_view preferred_path,
                                                   std::string_view label) const;
    void mirror_revision_metadata_locked(const WorkbenchGovernanceRevision& revision);
    void sync_scene_metadata_locked();
    void note_lifecycle_fact_locked(std::string_view key, std::string_view value);
    WorkbenchGovernanceRevision append_revision_locked(WorkbenchGovernanceRevision revision);
    static i64 now_ms();

    std::shared_ptr<Workbench> workbench_;
    WorkbenchSessionOptions options_;
    WorkbenchAutomationBridge automation_bridge_;
    WorkbenchScriptApiBridge script_bridge_;
    automation::TaskRunner task_runner_;
    core::LifecycleKernel* lifecycle_ = nullptr;

    mutable std::mutex mutex_;
    std::unordered_map<StableId, WorkbenchWorkspaceBinding, StableIdHash> bindings_;
    std::unordered_map<std::string, StableId> binding_keys_;
    std::unordered_map<StableId, WorkbenchWorkflowSession, StableIdHash> active_workflows_;
    std::vector<WorkbenchGovernanceRevision> revisions_;
    StableId active_scene_id_;
    std::string active_scene_key_;
    std::string active_scene_display_name_;
    i64 next_revision_ = 1;
};

} // namespace hola::ui
