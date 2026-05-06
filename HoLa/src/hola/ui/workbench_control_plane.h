// hola/ui/workbench_control_plane.h - Unified workbench control plane
#pragma once

#include "hola/core/exchange_package.h"
#include "hola/ui/workbench_collaboration.h"
#include "hola/ui/workbench_manifest.h"
#include "hola/ui/workbench_session.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ui {

struct WorkbenchControlPlaneOptions {
    WorkbenchOptions workbench_options;
    WorkbenchSessionOptions session_options;
    std::string delivery_dir;
    bool mirror_state_to_metadata = true;
    bool mirror_state_to_lifecycle = true;
};

struct WorkbenchDeliveryRequest {
    std::string label;
    bool include_bindings = true;
    bool include_revisions = true;
    bool include_bridge_contracts = true;
    bool include_runner_snapshot = true;
    std::optional<WorkbenchManifest> manifest;
    std::optional<WorkbenchManifestDeployment> deployment;
};

struct WorkbenchDeliveryBundle {
    StableId bundle_id;
    std::string label;
    std::string workspace_key = "default";
    i64 exported_at_ms = 0;
    i64 layout_revision = 0;
    SemanticVersion schema_version{1, 0, 0};
    WorkbenchGovernanceBundle governance;
    vis::ResultCard result_card;
    std::vector<WorkbenchWorkspaceBinding> bindings;
    std::vector<WorkbenchGovernanceRevision> revisions;
    std::vector<WorkbenchBridgeContract> bridge_contracts;
    std::optional<WorkbenchActiveSceneState> active_scene;
    std::optional<WorkbenchManifest> manifest;
    std::optional<WorkbenchManifestDeployment> deployment;
    std::optional<WorkbenchCollaborationSnapshot> collaboration;
    automation::TaskRunnerSnapshot runner_snapshot;
};

struct WorkbenchControlPlaneSnapshot {
    StableId control_plane_id;
    std::string workspace_key = "default";
    i64 layout_revision = 0;
    i64 manifest_count = 0;
    i64 deployment_count = 0;
    i64 binding_count = 0;
    i64 revision_count = 0;
    i64 bridge_count = 0;
    i64 task_count = 0;
    i64 collaboration_thread_count = 0;
    i64 collaboration_pending_review_count = 0;
    i64 collaboration_entry_count = 0;
    bool background_running = false;
    bool background_busy = false;
    std::string last_runner_error;
    std::optional<WorkbenchManifestDeployment> latest_deployment;
    std::optional<WorkbenchGovernanceRevision> latest_revision;
    automation::TaskRunnerSnapshot runner_snapshot;
};

Status validate_workbench_delivery_bundle(const WorkbenchDeliveryBundle& bundle);
Result<std::string> serialize_workbench_delivery_bundle(const Workbench& workbench,
                                                        const WorkbenchDeliveryBundle& bundle);
Result<WorkbenchDeliveryBundle> deserialize_workbench_delivery_bundle(const Workbench& workbench,
                                                                      std::string_view json);
Result<media::ExchangePackage> build_workbench_delivery_package(
    const Workbench& workbench,
    const WorkbenchDeliveryBundle& bundle);
Result<WorkbenchDeliveryBundle> load_workbench_delivery_package(
    const Workbench& workbench,
    const media::ExchangePackage& package);

class WorkbenchControlPlane final {
public:
    explicit WorkbenchControlPlane(std::shared_ptr<Workbench> workbench = nullptr,
                                   WorkbenchControlPlaneOptions options = {});
    ~WorkbenchControlPlane();

    WorkbenchControlPlane(const WorkbenchControlPlane&) = delete;
    WorkbenchControlPlane& operator=(const WorkbenchControlPlane&) = delete;

    const StableId& id() const;
    const WorkbenchControlPlaneOptions& options() const;
    std::shared_ptr<Workbench> workbench() const;

    WorkbenchSession& session();
    const WorkbenchSession& session() const;
    WorkbenchManifestController& manifest_controller();
    const WorkbenchManifestController& manifest_controller() const;
    WorkbenchCollaborationController& collaboration();
    const WorkbenchCollaborationController& collaboration() const;

    void attach_registry(ObjectRegistry* registry);
    void attach_metadata_store(IMetadataStore* metadata_store);
    void attach_undo_stack(UndoStack* undo_stack);
    void attach_lifecycle_kernel(core::LifecycleKernel* lifecycle);
    void attach_task_queue(automation::TaskQueue* queue);
    void register_script_api(automation::ScriptAPI& api);

    Result<StableId> upsert_manifest(WorkbenchManifest manifest);
    Status remove_manifest(const StableId& manifest_id);
    Status remove_manifest_by_key(std::string_view manifest_key);

    std::optional<WorkbenchManifest> manifest(const StableId& manifest_id) const;
    std::optional<WorkbenchManifest> manifest_by_key(std::string_view manifest_key) const;
    std::vector<WorkbenchManifest> manifests() const;

    Result<WorkbenchManifestDeployment> deploy_manifest(
        const WorkbenchManifest& manifest,
        std::string_view note = {},
        std::string_view governance_bundle_path = {});
    Result<WorkbenchManifestDeployment> deploy_manifest_by_key(
        std::string_view manifest_key,
        std::string_view note = {},
        std::string_view governance_bundle_path = {});

    Result<StableId> register_surface(const WorkbenchSurfaceDescriptor& descriptor);
    Status unregister_surface(const StableId& panel_id);
    Status unregister_surface_by_key(std::string_view panel_key);

    Result<StableId> enqueue_batch(const automation::BatchTemplate& tmpl,
                                   WorkbenchBatchRequest request,
                                   std::string_view workflow_key = {});

    Status start_background_processing();
    Status stop_background_processing(bool drain = true);

    Result<WorkbenchRecoveryCycle> run_recovery_cycle(bool apply_recovery,
                                                      std::string_view label = {},
                                                      std::string_view bundle_path = {});

    Result<WorkbenchDeliveryBundle> capture_delivery_bundle(
        const WorkbenchDeliveryRequest& request = {}) const;
    Result<std::string> serialize_delivery_bundle(const WorkbenchDeliveryBundle& bundle) const;
    Result<media::ExchangePackage> build_delivery_package(const WorkbenchDeliveryBundle& bundle) const;
    Result<std::string> save_delivery_package(const WorkbenchDeliveryBundle& bundle,
                                              std::string_view path = {});
    Result<WorkbenchDeliveryBundle> load_delivery_package(std::string_view path,
                                                          bool restore_snapshot = true,
                                                          bool apply_manifest = false);

    WorkbenchControlPlaneSnapshot snapshot() const;

    Signal<const WorkbenchManifest&> on_manifest_changed;
    Signal<const WorkbenchManifestDeployment&> on_manifest_deployed;
    Signal<const WorkbenchRecoveryCycle&> on_recovery_cycle_completed;
    Signal<const automation::TaskRunnerSnapshot&> on_runner_state_changed;
    Signal<const WorkbenchDeliveryBundle&> on_delivery_bundle_captured;
    Signal<const WorkbenchDeliveryBundle&> on_delivery_bundle_loaded;

private:
    void mirror_task_collaboration(const WorkbenchTaskStateInfo& task);
    Result<std::string> resolve_delivery_path_locked(std::string_view preferred_path,
                                                     std::string_view label) const;
    Result<void> restore_bindings_from_bundle(const WorkbenchDeliveryBundle& bundle);
    void mirror_metadata_locked(const WorkbenchManifest* manifest = nullptr,
                                const WorkbenchManifestDeployment* deployment = nullptr,
                                const WorkbenchDeliveryBundle* bundle = nullptr) const;
    void note_lifecycle_fact_locked(std::string_view key, std::string_view value) const;
    static i64 now_ms();

    StableId id_ = StableId::generate();
    std::shared_ptr<Workbench> workbench_;
    WorkbenchControlPlaneOptions options_;
    WorkbenchSession session_;
    WorkbenchManifestController manifest_controller_;
    WorkbenchCollaborationController collaboration_;
    core::LifecycleKernel* lifecycle_ = nullptr;

    mutable std::mutex mutex_;
    std::unordered_map<StableId, WorkbenchManifest, StableIdHash> manifests_;
    std::unordered_map<std::string, StableId> manifest_keys_;

    ConnectionId manifest_applied_conn_ = 0;
    ConnectionId recovery_cycle_conn_ = 0;
    ConnectionId runner_state_conn_ = 0;
    ConnectionId task_changed_conn_ = 0;
    ConnectionId collaboration_thread_conn_ = 0;
    ConnectionId collaboration_entry_conn_ = 0;
    std::unordered_map<StableId, std::string, StableIdHash> published_task_collaboration_fingerprints_;
};

} // namespace hola::ui
