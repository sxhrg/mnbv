#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/config.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/node/object_model.h"
#include "hola/render/device_backend_system.h"

#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola::render {

struct DeviceBackendDocumentIdTag {};
using DeviceBackendDocumentId = TypedId<DeviceBackendDocumentIdTag>;

struct DeviceBackendVersionIdTag {};
using DeviceBackendVersionId = TypedId<DeviceBackendVersionIdTag>;

struct DeviceBackendAuditIdTag {};
using DeviceBackendAuditId = TypedId<DeviceBackendAuditIdTag>;

struct DeviceBackendRecoveryIdTag {};
using DeviceBackendRecoveryId = TypedId<DeviceBackendRecoveryIdTag>;

struct DeviceBackendTaskIdTag {};
using DeviceBackendTaskId = TypedId<DeviceBackendTaskIdTag>;

enum class DeviceBackendVersionState : i32 {
    Draft = 0,
    Active = 1,
    Archived = 2,
};

enum class DeviceBackendAuditAction : i32 {
    DocumentCreated = 0,
    ProfileCreated = 1,
    ProfileUpserted = 2,
    ProfileErased = 3,
    DraftStaged = 4,
    DraftDiscarded = 5,
    ProfilePreviewed = 6,
    ProfileActivated = 7,
    LifecycleAttached = 8,
    BridgeAttached = 9,
    DiagnosticsCaptured = 10,
    RecoveryPlanned = 11,
    RecoveryCheckpointCreated = 12,
    RecoveryApplied = 13,
    BackgroundTaskQueued = 14,
    BackgroundTaskStarted = 15,
    BackgroundTaskCompleted = 16,
    BackgroundTaskFailed = 17,
    BatchQueued = 18,
    LifecycleDetached = 19,
    BridgeErased = 20,
    BackgroundTaskCancelled = 21,
};

enum class DeviceBackendRecoveryReason : i32 {
    OperatorCheckpoint = 0,
    BeforeActivation = 1,
    DiagnosticsFailure = 2,
    RuntimeFailure = 3,
    BatchPromotion = 4,
};

enum class DeviceBackendTaskKind : i32 {
    Diagnostics = 0,
    Recovery = 1,
    Batch = 2,
};

enum class DeviceBackendTaskState : i32 {
    Pending = 0,
    Running = 1,
    Completed = 2,
    Failed = 3,
    Cancelled = 4,
};

enum class DeviceBackendGovernanceHealth : i32 {
    Unknown = 0,
    Nominal = 1,
    AttentionNeeded = 2,
    Blocked = 3,
};

const char* device_backend_version_state_name(DeviceBackendVersionState state);
const char* device_backend_audit_action_name(DeviceBackendAuditAction action);
const char* device_backend_recovery_reason_name(DeviceBackendRecoveryReason reason);
const char* device_backend_task_kind_name(DeviceBackendTaskKind kind);
const char* device_backend_task_state_name(DeviceBackendTaskState state);
const char* device_backend_governance_health_name(DeviceBackendGovernanceHealth health);

struct DeviceBackendBridgeRecord {
    StableId bridge_id = StableId::generate();
    StableId profile_id;
    std::string bridge_key;
    std::string source_route;
    std::string target_route;
    std::string payload;
    bool enabled = true;
};

struct DeviceBackendLifecycleBinding {
    StableId profile_id;
    node::ObjectLifecycleRoute route;
};

struct DeviceBackendVersionRecord {
    DeviceBackendVersionId id = DeviceBackendVersionId::generate();
    StableId profile_id;
    node::VersionBoundary boundary;
    DeviceBackendProfile profile;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<DeviceBackendBridgeRecord> bridges;
    DeviceBackendVersionState state = DeviceBackendVersionState::Draft;
    i64 created_at_ms = 0;
    i64 updated_at_ms = 0;
    std::string actor;
    std::string summary;
};

struct DeviceBackendAuditEntry {
    DeviceBackendAuditId id = DeviceBackendAuditId::generate();
    StableId profile_id;
    DeviceBackendVersionId version_id;
    DeviceBackendAuditAction action = DeviceBackendAuditAction::ProfileCreated;
    std::string actor;
    std::string summary;
    i64 timestamp_ms = 0;
    std::string detail;
};

struct DeviceBackendRecoverySnapshot {
    DeviceBackendRecoveryId id = DeviceBackendRecoveryId::generate();
    StableId profile_id;
    DeviceBackendVersionId source_version_id;
    DeviceBackendRecoveryReason reason = DeviceBackendRecoveryReason::OperatorCheckpoint;
    std::string actor;
    std::string summary;
    i64 created_at_ms = 0;
    DeviceBackendProfile profile_snapshot;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<DeviceBackendBridgeRecord> bridges;
    std::optional<DeviceBackendSelection> selection_snapshot;
    std::optional<DeviceBackendDiagnostics> diagnostics_snapshot;
    std::optional<DeviceBackendRecoveryPlan> recovery_plan;
};

struct DeviceBackendBackgroundTask {
    DeviceBackendTaskId id = DeviceBackendTaskId::generate();
    StableId profile_id;
    DeviceBackendTaskKind kind = DeviceBackendTaskKind::Diagnostics;
    std::string name;
    DeviceBackendTaskState state = DeviceBackendTaskState::Pending;
    bool deep_probe = true;
    i64 created_at_ms = 0;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    std::string actor;
    std::string summary;
    std::string last_error;
    std::optional<StableId> batch_id;
};

struct DeviceBackendBridgeBindingView {
    StableId profile_id;
    StableId bridge_id;
    std::string bridge_key;
    std::string source_route;
    std::string target_route;
    std::string payload;
    bool enabled = true;
    std::vector<StableId> object_ids;
};

struct DeviceBackendGovernanceRules {
    SemanticVersion schema_version{1, 1, 0};
    bool require_lifecycle_route = true;
    bool require_bridge_attachment = false;
    bool require_recent_diagnostics = true;
    bool require_recovery_points_for_activation = true;
    bool require_audit_log = true;
    bool require_valid_active_selection = true;
    bool require_background_safe_batches = true;
};

struct DeviceBackendGovernanceReport {
    StableId profile_id;
    DeviceBackendGovernanceHealth health = DeviceBackendGovernanceHealth::Unknown;
    bool lifecycle_bound = false;
    bool bridges_attached = false;
    bool diagnostics_available = false;
    bool diagnostics_healthy = false;
    bool recovery_points_available = false;
    bool audit_log_available = false;
    bool active_selection_available = false;
    bool active_selection_validated = false;
    bool batch_ready = false;
    bool background_tasks_idle = true;
    i64 pending_task_count = 0;
    i64 running_task_count = 0;
    i64 completed_task_count = 0;
    i64 failed_task_count = 0;
    i64 cancelled_task_count = 0;
    std::optional<DeviceBackendBackgroundTask> latest_task;
    std::optional<DeviceBackendDiagnostics> diagnostics;
    std::optional<DeviceBackendRecoveryPlan> recovery_plan;
    std::optional<DeviceBackendSelection> active_selection;
    std::vector<DeviceBackendBridgeBindingView> bridges;
    std::vector<std::string> warnings;
    std::vector<std::string> blockers;
};

struct DeviceBackendDocumentSnapshot {
    DeviceBackendDocumentId document_id;
    SemanticVersion schema_version{1, 1, 0};
    std::string name;
    DeviceBackendGovernanceRules governance_rules;
    DeviceBackendWorkspaceSnapshot workspace;
    std::vector<DeviceBackendLifecycleBinding> lifecycle_bindings;
    std::vector<DeviceBackendBridgeRecord> bridge_records;
    std::vector<DeviceBackendVersionRecord> version_records;
    std::vector<DeviceBackendRecoverySnapshot> recovery_points;
    std::vector<DeviceBackendAuditEntry> audit_log;
    std::vector<DeviceBackendBackgroundTask> pending_tasks;
    std::vector<DeviceBackendBackgroundTask> running_tasks;
    std::vector<DeviceBackendBackgroundTask> completed_tasks;
    std::vector<DeviceBackendBackgroundTask> failed_tasks;
    std::vector<DeviceBackendBackgroundTask> cancelled_tasks;
};

class DeviceBackendDocument : public std::enable_shared_from_this<DeviceBackendDocument> {
public:
    static Result<std::shared_ptr<DeviceBackendDocument>> create(
        std::string_view name,
        Config* project_config = nullptr);
    static SemanticVersion document_schema_version();

    DeviceBackendDocument(const DeviceBackendDocument&) = delete;
    DeviceBackendDocument& operator=(const DeviceBackendDocument&) = delete;

    DeviceBackendDocumentId id() const { return id_; }
    const SemanticVersion& schema_version() const { return schema_version_; }
    const std::string& name() const { return name_; }
    node::ObjectRef to_ref() const;
    StableId workspace_id() const;

    const std::shared_ptr<DeviceBackendWorkspace>& runtime_workspace() const { return workspace_; }
    const DeviceBackendGovernanceRules& governance_rules() const { return governance_rules_; }
    void set_governance_rules(DeviceBackendGovernanceRules rules) {
        rules.schema_version = schema_version_;
        governance_rules_ = std::move(rules);
    }

    Result<DeviceBackendProfile> create_profile(
        std::string_view name,
        const DeviceBackendIntent& intent,
        std::string_view actor = {},
        std::string_view description = {});

    Result<void> upsert_profile(
        const DeviceBackendProfile& profile,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<void> erase_profile(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {});

    std::optional<DeviceBackendProfile> profile(const StableId& profile_id) const;
    std::vector<DeviceBackendProfile> profiles() const;

    Result<DeviceBackendDraft> stage_profile_update(
        const StableId& profile_id,
        const DeviceBackendIntent& intent,
        std::string_view reason,
        std::string_view actor = {});

    Result<void> discard_draft(
        const StableId& profile_id,
        std::string_view actor = {});

    std::optional<DeviceBackendDraft> draft(const StableId& profile_id) const;

    Result<DeviceBackendSelection> preview_profile(
        const StableId& profile_id,
        bool use_draft = false,
        bool validate = false,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendSelection> activate_profile(
        const StableId& profile_id,
        bool use_draft = false,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendDiagnostics> diagnose_profile(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendRecoveryPlan> plan_profile_recovery(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendSelection> recover_profile(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<void> attach_lifecycle_route(
        const StableId& profile_id,
        const node::ObjectLifecycleRoute& route,
        std::string_view actor = {},
        std::string_view summary = {});
    Result<void> detach_lifecycle_route(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {});

    std::optional<node::ObjectLifecycleRoute> lifecycle_route(const StableId& profile_id) const;

    Result<void> attach_bridge(
        const StableId& profile_id,
        DeviceBackendBridgeRecord bridge,
        std::string_view actor = {},
        std::string_view summary = {});
    Result<void> erase_bridge(
        const StableId& profile_id,
        std::string_view bridge_key,
        std::string_view actor = {},
        std::string_view summary = {});

    std::vector<DeviceBackendBridgeRecord> bridges(const StableId& profile_id) const;

    std::vector<DeviceBackendVersionRecord> versions(const StableId& profile_id) const;
    std::optional<DeviceBackendVersionRecord> active_version(const StableId& profile_id) const;
    Result<DeviceBackendGovernanceReport> governance_report(
        const StableId& profile_id,
        bool refresh_diagnostics = false,
        bool deep_probe = true);
    std::vector<DeviceBackendBridgeBindingView> bridge_bindings() const;
    std::vector<StableId> find_bridge_profiles(const StableId& object_id) const;

    Result<DeviceBackendRecoverySnapshot> create_recovery_point(
        const StableId& profile_id,
        DeviceBackendRecoveryReason reason,
        std::string_view actor = {},
        std::string_view summary = {});

    std::vector<DeviceBackendRecoverySnapshot> recovery_points(const StableId& profile_id) const;

    Result<DeviceBackendSelection> restore_recovery_point(
        const StableId& profile_id,
        DeviceBackendRecoveryId recovery_id,
        std::string_view actor = {},
        std::string_view summary = {});

    const std::vector<DeviceBackendAuditEntry>& audit_log() const { return audit_log_; }
    std::vector<DeviceBackendBackgroundTask> pending_tasks() const;
    std::vector<DeviceBackendBackgroundTask> running_tasks() const;
    DeviceBackendDocumentSnapshot snapshot() const;
    Result<std::string> serialize_json() const;
    Result<void> save(std::string_view path) const;
    static Result<std::shared_ptr<DeviceBackendDocument>> deserialize_json(
        std::string_view json,
        Config* project_config = nullptr);
    static Result<std::shared_ptr<DeviceBackendDocument>> load(
        std::string_view path,
        Config* project_config = nullptr);
    Result<void> export_audit_log(std::string_view path) const;
    Result<void> restore_snapshot(
        const DeviceBackendDocumentSnapshot& snapshot,
        bool adopt_document_identity = true,
        bool adopt_workspace_identity = true);

    Result<DeviceBackendTaskId> enqueue_diagnostics_task(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendDiagnostics> sink = {});

    Result<DeviceBackendTaskId> enqueue_recovery_task(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendSelection> sink = {});

    Result<DeviceBackendTaskId> enqueue_batch_task(
        const DeviceBackendBatchRequest& request,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendBatchRecord> sink = {});

    Result<void> process_next_background_task(CancelTokenPtr cancel = nullptr);
    Result<void> process_background_tasks(CancelTokenPtr cancel = nullptr);

    i32 pending_task_count() const;
    const std::vector<DeviceBackendBackgroundTask>& completed_tasks() const { return completed_; }
    const std::vector<DeviceBackendBackgroundTask>& failed_tasks() const { return failed_; }
    const std::vector<DeviceBackendBackgroundTask>& cancelled_tasks() const { return cancelled_; }

    Signal<DeviceBackendAuditEntry> on_audit;
    Signal<DeviceBackendVersionRecord> on_version_committed;
    Signal<DeviceBackendRecoverySnapshot> on_recovery_point_created;
    Signal<DeviceBackendBridgeRecord> on_bridge_attached;
    Signal<DeviceBackendBackgroundTask> on_background_task_updated;

private:
    struct PendingTask {
        DeviceBackendBackgroundTask meta;
        std::function<Result<void>(CancelTokenPtr)> fn;
    };

    DeviceBackendDocument(std::string name, std::shared_ptr<DeviceBackendWorkspace> workspace);

    Result<void> ensure_profile_exists(const StableId& profile_id) const;
    Result<DeviceBackendVersionRecord> commit_version(
        const DeviceBackendProfile& profile,
        DeviceBackendVersionState target_state,
        std::string_view actor,
        std::string_view summary);

    Result<DeviceBackendRecoverySnapshot> create_recovery_point_impl(
        const StableId& profile_id,
        DeviceBackendRecoveryReason reason,
        std::string_view actor,
        std::string_view summary,
        const std::optional<DeviceBackendDiagnostics>& diagnostics,
        const std::optional<DeviceBackendRecoveryPlan>& recovery_plan);

    Result<DeviceBackendSelection> apply_recovery_plan(
        const StableId& profile_id,
        const DeviceBackendRecoveryPlan& plan,
        std::string_view actor,
        std::string_view summary);
    DeviceBackendBatchExecutionHooks make_batch_execution_hooks(
        std::string_view actor,
        std::string_view summary);
    void schedule_background_processing(size_t task_count = 1);

    Result<DeviceBackendTaskId> enqueue_background_task(
        StableId profile_id,
        DeviceBackendTaskKind kind,
        std::string name,
        std::string actor,
        std::string summary,
        bool deep_probe,
        std::function<Result<void>(CancelTokenPtr)> fn,
        std::optional<StableId> batch_id,
        DeviceBackendAuditAction queued_action);
    Result<PendingTask> restore_pending_task(const DeviceBackendBackgroundTask& task);

    void append_audit(
        StableId profile_id,
        DeviceBackendVersionId version_id,
        DeviceBackendAuditAction action,
        std::string actor,
        std::string summary,
        std::string detail = {});

    DeviceBackendVersionId current_audit_anchor_version_id(const StableId& profile_id) const;
    DeviceBackendVersionId current_audit_anchor_version_id_locked(
        const StableId& profile_id) const;
    void sync_latest_version_metadata_locked(const StableId& profile_id);
    std::vector<DeviceBackendBridgeRecord> bridges_locked(const StableId& profile_id) const;
    DeviceBackendVersionRecord* find_version_locked(
        const StableId& profile_id,
        DeviceBackendVersionId version_id);
    const DeviceBackendVersionRecord* find_version_locked(
        const StableId& profile_id,
        DeviceBackendVersionId version_id) const;

    DeviceBackendDocumentId id_ = DeviceBackendDocumentId::generate();
    SemanticVersion schema_version_{1, 1, 0};
    std::string name_;
    std::shared_ptr<DeviceBackendWorkspace> workspace_;
    DeviceBackendGovernanceRules governance_rules_;

    mutable std::mutex mutex_;
    std::unordered_map<StableId, node::ObjectLifecycleRoute, StableIdHash> lifecycle_routes_;
    std::unordered_map<StableId, std::vector<DeviceBackendBridgeRecord>, StableIdHash> bridge_records_;
    std::unordered_map<StableId, std::vector<DeviceBackendVersionRecord>, StableIdHash> version_records_;
    std::unordered_map<StableId, DeviceBackendVersionId, StableIdHash> active_versions_;
    std::unordered_map<StableId, std::vector<DeviceBackendRecoverySnapshot>, StableIdHash> recovery_points_;
    std::vector<DeviceBackendAuditEntry> audit_log_;

    std::deque<PendingTask> pending_;
    std::vector<DeviceBackendBackgroundTask> running_;
    std::vector<DeviceBackendBackgroundTask> completed_;
    std::vector<DeviceBackendBackgroundTask> failed_;
    std::vector<DeviceBackendBackgroundTask> cancelled_;
};

} // namespace hola::render
