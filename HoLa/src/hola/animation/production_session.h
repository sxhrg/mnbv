#pragma once

#include "hola/animation/document.h"
#include "hola/core/lifecycle_bridge.h"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hola::animation {

enum class AnimationWorkflowKind : i32 {
    ObjectMutation = 0,
    BridgeMutation,
    BatchEvaluation,
    DiagnosticsRecovery,
    DeliveryHandoff,
};

struct AnimationBackgroundTaskSummary {
    StableId task_id;
    std::string name;
    std::string label;
    BackgroundTaskState state = BackgroundTaskState::Pending;
    u32 processed_targets = 0;
    u32 total_targets = 0;
    u32 evaluated_count = 0;
    u32 recovered_count = 0;
    i64 created_at_ms = 0;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    bool has_report = false;
    bool report_ok = false;
    std::string last_error;
};

struct AnimationProductionSessionOptions {
    std::string binding_key_prefix = "animation.document";
    std::string workspace_module = "animation";
    std::string workspace_surface = "hola.animation";
    std::string workspace_kind = "animation_document";
    std::string component_key = "animation.document";
    std::string component_name = "animation_production_session";
    std::string service_name = "animation.production";
    bool auto_create_workflow_checkpoint = true;
    bool auto_sync_workspace_entry = true;
    bool auto_sync_session_facts = true;
    bool auto_publish_component_state = true;
};

struct AnimationWorkspaceBindingContext {
    std::string binding_key;
    std::string surface;
    std::string kind;
    std::string primary_path;
    std::string recovery_path;
    std::string display_name;
    std::optional<bool> modified;
    std::optional<bool> restore_on_launch;
    std::string metadata_json;
};

struct AnimationWorkspaceEntryView {
    StableId entry_id;
    StableId document_id;
    std::string binding_key;
    std::string surface;
    std::string kind;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    u64 revision = 0;
    u32 object_count = 0;
    u32 channel_count = 0;
    u32 audit_entry_count = 0;
    u32 version_count = 0;
    u32 recovery_point_count = 0;
    u32 last_recovered = 0;
    u32 lifecycle_bound_objects = 0;
    u32 bridge_total = 0;
    u32 bridge_resolved = 0;
    u32 bridge_unresolved = 0;
    u32 motion_graphics_instance_count = 0;
    u32 motion_graphics_object_count = 0;
    u32 motion_graphics_parameter_count = 0;
    u32 motion_graphics_parameter_channel_count = 0;
    u32 motion_graphics_parameter_schema_channel_count = 0;
    u32 motion_graphics_parameter_component_channel_count = 0;
    std::vector<MotionGraphicsGovernanceEntry> motion_graphics_instances;
    u32 time_property_total_channels = 0;
    u32 time_property_timed_channels = 0;
    u32 time_property_bridgeable_channels = 0;
    u32 time_property_blocked_channels = 0;
    bool time_property_fully_bridgeable = false;
    std::vector<TimePropertyBridgeEntry> time_properties;
    u32 time_bridge_total_entries = 0;
    u32 time_bridge_ready_entries = 0;
    u32 time_bridge_blocked_entries = 0;
    bool time_bridge_fully_resolved = false;
    std::vector<TimeBridgeApplicationEntry> time_bridge_entries;
    u32 pending_background_tasks = 0;
    u32 completed_background_tasks = 0;
    u32 failed_background_tasks = 0;
    u32 cancelled_background_tasks = 0;
    std::vector<AnimationBackgroundTaskSummary> background_tasks;
    i32 runtime_total_bindings = 0;
    i32 runtime_compiled_bindings = 0;
    i32 runtime_disabled_bindings = 0;
    i32 runtime_bindings_needing_recovery = 0;
    i32 runtime_failed_bindings = 0;
    i32 runtime_recovered_bindings = 0;
    u32 runtime_total_recovery_count = 0;
    bool runtime_has_errors = false;
    bool runtime_recovery_required = false;
    std::vector<expr::RuntimeBindingHealth> runtime_bindings;
    std::vector<expr::RuntimeDiagnostic> runtime_diagnostics;
    expr::RuntimeEvaluationSummary runtime_last_summary;
    Status runtime_status;
    bool has_blockers = false;
    bool non_destructive_ready = false;
    bool batch_ready = false;
    bool delivery_ready = false;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    std::string summary;
    StableId last_workflow_id;
    std::string last_workflow_key;
    std::string last_workflow_actor;
    AnimationWorkflowKind last_workflow_kind = AnimationWorkflowKind::ObjectMutation;
    u64 last_workflow_baseline_revision = 0;
    u64 last_workflow_committed_revision = 0;
    StableId last_workflow_baseline_recovery_id;
    StableId last_version_id;
    i64 last_workflow_started_at_ms = 0;
    std::vector<StableId> last_workflow_subject_ids;
    std::vector<expr::ParameterAddress> last_workflow_subject_addresses;
    std::string metadata_json;
};

struct AnimationGovernanceSnapshot {
    StableId document_id;
    std::string document_name;
    SemanticVersion schema_version;
    u64 revision = 0;
    u32 audit_entry_count = 0;
    u32 last_recovered = 0;
    u32 pending_background_tasks = 0;
    u32 completed_background_tasks = 0;
    u32 failed_background_tasks = 0;
    u32 cancelled_background_tasks = 0;
    std::vector<AnimationBackgroundTaskSummary> background_tasks;
    bool modified = false;
    GovernanceReport governance;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    std::string summary;
    Status status;
    Status publish_status;
};

struct AnimationWorkflowRequest {
    std::string workflow_key;
    std::string actor = "system";
    AnimationWorkflowKind kind = AnimationWorkflowKind::ObjectMutation;
    bool non_destructive = true;
    bool create_version_snapshot = true;
    bool validate_before_commit = true;
    bool sync_workspace_entry_on_commit = true;
    bool sync_session_facts_on_commit = true;
    bool publish_component_state_on_commit = true;
    bool required_component = true;
    std::string version_label;
    std::string summary;
    std::string fact_prefix;
    AnimationWorkspaceBindingContext workspace;
    std::vector<StableId> subject_ids;
    std::vector<expr::ParameterAddress> subject_addresses;
};

struct AnimationRecoveryWorkflowRequest {
    std::string workflow_key;
    std::string actor = "system";
    bool non_destructive = true;
    bool create_version_snapshot = true;
    bool validate_before_commit = false;
    bool sync_workspace_entry_on_commit = true;
    bool sync_session_facts_on_commit = true;
    bool publish_component_state_on_commit = true;
    bool required_component = true;
    std::string version_label;
    std::string summary;
    std::string fact_prefix;
    AnimationWorkspaceBindingContext workspace;
};

struct AnimationWorkflowSession {
    StableId workflow_id = StableId::generate();
    std::string workflow_key;
    std::string actor = "system";
    AnimationWorkflowKind kind = AnimationWorkflowKind::ObjectMutation;
    bool non_destructive = true;
    bool create_version_snapshot = true;
    bool validate_before_commit = true;
    bool sync_workspace_entry_on_commit = true;
    bool sync_session_facts_on_commit = true;
    bool publish_component_state_on_commit = true;
    bool required_component = true;
    bool active = false;
    i64 started_at_ms = 0;
    u64 baseline_revision = 0;
    StableId baseline_recovery_id;
    std::string version_label;
    std::string summary;
    std::string fact_prefix;
    AnimationWorkspaceBindingContext workspace;
    std::vector<StableId> subject_ids;
    std::vector<expr::ParameterAddress> subject_addresses;
};

struct AnimationWorkflowCommitReport {
    StableId workflow_id;
    std::string workflow_key;
    std::string actor = "system";
    AnimationWorkflowKind kind = AnimationWorkflowKind::ObjectMutation;
    u64 baseline_revision = 0;
    u64 committed_revision = 0;
    StableId baseline_recovery_id;
    StableId version_id;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    std::vector<StableId> subject_ids;
    std::vector<expr::ParameterAddress> subject_addresses;
    std::vector<AuditEntry> audit_entries;
    AnimationGovernanceSnapshot snapshot;
    bool synced_workspace_entry = false;
    bool synced_session_facts = false;
    bool published_component_state = false;
    Status workspace_status;
    Status facts_status;
    Status component_status;
    Status status;
};

const char* animation_workflow_kind_name(AnimationWorkflowKind kind);
const char* animation_module_state_name(core::ModuleAssemblyState state);
const char* animation_background_task_state_name(BackgroundTaskState state);
std::string animation_workspace_restore_fact_prefix(std::string_view binding_key,
                                                    const StableId& entry_id);

class AnimationProductionSession {
public:
    explicit AnimationProductionSession(
        AnimationDocument* document = nullptr,
        core::LifecycleKernel* lifecycle = nullptr,
        AnimationProductionSessionOptions options = {});
    ~AnimationProductionSession();

    void attach_document(AnimationDocument* document);
    void attach_lifecycle(core::LifecycleKernel* lifecycle) { bridge_.attach(lifecycle); }

    AnimationDocument* document() const { return document_; }
    core::LifecycleKernel* lifecycle() const { return bridge_.lifecycle(); }

    const AnimationProductionSessionOptions& options() const { return options_; }
    void set_options(AnimationProductionSessionOptions options) { options_ = std::move(options); }

    AnimationWorkspaceEntryView describe_workspace_entry(
        AnimationWorkspaceBindingContext context = {}) const;
    Result<void> sync_workspace_entry(AnimationWorkspaceBindingContext context = {});
    Result<void> remove_workspace_entry(std::string_view binding_key = {});

    AnimationGovernanceSnapshot snapshot() const;
    AnimationGovernanceSnapshot publish_state(std::string_view detail = {}, bool required = true);
    Result<void> sync_session_facts(std::string_view fact_prefix = {},
                                    AnimationWorkspaceBindingContext context = {});

    Result<AnimationWorkflowSession> begin_workflow(const AnimationWorkflowRequest& request);
    AnimationWorkflowCommitReport commit_workflow(AnimationWorkflowSession& session);
    Status rollback_workflow(AnimationWorkflowSession& session,
                             std::string_view note = {});
    AnimationWorkflowCommitReport recover_channel(
        const expr::ParameterAddress& address,
        AnimationRecoveryWorkflowRequest request = {});
    AnimationWorkflowCommitReport recover_object(const StableId& object_id,
                                                 AnimationRecoveryWorkflowRequest request = {});
    AnimationWorkflowCommitReport recover_all(AnimationRecoveryWorkflowRequest request = {});
    AnimationWorkflowCommitReport upsert_object_contract(
        AnimationObjectContract contract,
        AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport attach_bridge(const StableId& object_id,
                                                BridgeDescriptor bridge,
                                                AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport attach_bridge_ref(
        const StableId& object_id,
        node::ObjectRef target,
        BridgeDescriptor::Kind kind = BridgeDescriptor::Kind::Generic,
        std::string display_name = {},
        AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport attach_timeline_bridge(
        const StableId& object_id,
        const ::hola::TimelineNode& timeline,
        AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport attach_track_bridge(const StableId& object_id,
                                                      const ::hola::TrackNode& track,
                                                      AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport attach_clip_bridge(const StableId& object_id,
                                                     const ::hola::ClipNode& clip,
                                                     AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport attach_effect_node_bridge(
        const StableId& object_id,
        const ::hola::EffectNode& effect,
        AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport attach_effect_processor_bridge(
        const StableId& object_id,
        const ::hola::EffectProcessor& processor,
        AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport set_time_model(const expr::ParameterAddress& address,
                                                 ChannelTimeModel model,
                                                 AnimationWorkflowRequest request = {});
    AnimationWorkflowCommitReport set_nested_time_map(const expr::ParameterAddress& address,
                                                      const node::NestedTimeMap& map,
                                                      AnimationWorkflowRequest request = {});
    Result<BatchReport> execute_batch(const BatchRequest& request,
                                      ThreadPool* pool = nullptr);
    Result<StableId> enqueue_batch(std::string name, BatchRequest request);
    Result<void> process_next_batch(ThreadPool* pool = nullptr,
                                    CancelTokenPtr cancel = nullptr);
    Result<void> process_all_batches(ThreadPool* pool = nullptr,
                                     CancelTokenPtr cancel = nullptr);

    u64 last_synced_workspace_revision() const { return last_synced_workspace_revision_; }
    const std::optional<AnimationWorkflowCommitReport>& last_commit() const { return last_commit_; }

    Signal<const AnimationWorkspaceEntryView&> on_workspace_synced;
    Signal<const AnimationGovernanceSnapshot&> on_state_published;
    Signal<const AnimationWorkflowCommitReport&> on_workflow_committed;
    Signal<const AnimationWorkflowSession&> on_workflow_rolled_back;

private:
    struct RuntimeLifecycleSyncContext {
        core::LifecycleKernel* lifecycle = nullptr;
        std::string binding_key;
        std::string surface;
        std::string kind;
        std::string primary_path;
        std::string recovery_path;
        std::string display_name;
        std::optional<bool> modified;
        std::optional<bool> restore_on_launch;
        std::string fact_prefix;
    };

    void connect_document_signals();
    void disconnect_document_signals();
    bool has_runtime_lifecycle_sync_context() const;
    void sync_runtime_lifecycle_state(std::string_view detail);
    void handle_batch_executed(const BatchReport& report);
    void handle_background_task_update(const BackgroundTask& task);
    void handle_version_created(const VersionSnapshot& snapshot);
    void handle_recovery_point_created(const RecoveryPoint& point);
    void bind_runtime_lifecycle_sync(RuntimeLifecycleSyncContext context);
    void clear_runtime_lifecycle_sync();
    AnimationWorkspaceBindingContext resolve_workspace_context(
        AnimationWorkspaceBindingContext context) const;
    std::string resolve_fact_prefix(std::string_view fact_prefix) const;
    Result<AnimationDocument*> require_document() const;
    std::string default_binding_key(const AnimationDocument& document) const;
    std::string default_surface_path(const AnimationDocument& document) const;
    std::string default_recovery_path(const AnimationDocument& document) const;
    static std::string default_display_name(const AnimationDocument& document);
    bool is_modified(const AnimationDocument& document) const;
    std::string build_workspace_metadata_json(
        const AnimationDocument& document,
        const AnimationGovernanceSnapshot& snapshot,
        const AnimationWorkspaceEntryView& view) const;
    std::vector<AuditEntry> collect_audit_since(u64 revision) const;
    static core::ModuleAssemblyState resolve_module_state(
        const AnimationGovernanceSnapshot& snapshot);
    static std::string make_summary(const AnimationGovernanceSnapshot& snapshot);
    static std::string bool_text(bool value);
    static std::string default_workflow_key(AnimationWorkflowKind kind);
    static i64 now_ms();

    AnimationDocument* document_ = nullptr;
    ConnectionId document_batch_executed_connection_ = 0;
    ConnectionId document_task_updated_connection_ = 0;
    ConnectionId document_version_created_connection_ = 0;
    ConnectionId document_recovery_point_created_connection_ = 0;
    core::LifecycleBridge bridge_;
    AnimationProductionSessionOptions options_;
    RuntimeLifecycleSyncContext runtime_lifecycle_sync_;
    u64 last_synced_workspace_revision_ = 0;
    std::optional<AnimationBackgroundTaskSummary> last_background_task_summary_;
    std::optional<AnimationWorkflowCommitReport> last_commit_;
};

} // namespace hola::animation
