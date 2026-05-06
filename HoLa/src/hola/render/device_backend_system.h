#pragma once

#include "hola/automation/task_queue.h"
#include "hola/core/config.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/thread_pool.h"
#include "hola/core/types.h"
#include "hola/gpu/gpu_device.h"

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::render {

enum class DeviceBackendMode : i32 {
    InteractivePreview = 0,
    ScenePlayback,
    BatchCompute,
    Delivery,
    Recovery,
};

enum class DeviceBackendHealth : i32 {
    Unknown = 0,
    Healthy,
    Degraded,
    Failed,
};

enum class DeviceBackendIssueSeverity : i32 {
    Info = 0,
    Warning,
    Error,
    Critical,
};

enum class DeviceBackendRecoveryAction : i32 {
    None = 0,
    RetryCurrent,
    SwitchBackend,
    DisableCompute,
    CpuFallback,
};

enum class DeviceBackendBatchState : i32 {
    Pending = 0,
    Running,
    Completed,
    Failed,
    Cancelled,
};

enum class DeviceBackendRuntimeState : i32 {
    Unknown = 0,
    Ready,
    CpuFallback,
    Degraded,
    Failed,
};

enum class DeviceBackendSelectionDecisionKind : i32 {
    Unknown = 0,
    PreservedActive,
    PreferredMatch,
    DegradedFallback,
    CpuFallback,
};

const char* device_backend_mode_name(DeviceBackendMode mode);
const char* device_backend_health_name(DeviceBackendHealth health);
const char* device_backend_issue_severity_name(DeviceBackendIssueSeverity severity);
const char* device_backend_recovery_action_name(DeviceBackendRecoveryAction action);
const char* device_backend_batch_state_name(DeviceBackendBatchState state);
const char* device_backend_runtime_state_name(DeviceBackendRuntimeState state);
const char* device_backend_selection_decision_kind_name(
    DeviceBackendSelectionDecisionKind kind);

struct DeviceBackendCapabilities {
    bool require_graphics = true;
    bool require_compute = false;
    bool require_video_decode = false;
    bool require_video_encode = false;
    u64 minimum_vram_bytes = 0;
};

struct DeviceBackendIntent {
    StableId project_id;
    StableId timeline_id;
    StableId history_id;
    StableId delivery_id;
    std::string name;
    std::string audit_subject;
    DeviceBackendMode mode = DeviceBackendMode::ScenePlayback;
    std::vector<GpuBackend> preferred_backends;
    DeviceBackendCapabilities capabilities;
    i32 target_width = 1920;
    i32 target_height = 1080;
    bool allow_degraded_mode = true;
    bool preserve_active_backend = true;
    bool background_safe = false;
};

struct DeviceBackendProfile {
    StableId profile_id;
    StableId workspace_id;
    SemanticVersion schema_version{1, 0, 0};
    i64 revision = 1;
    i64 created_timestamp = 0;
    i64 updated_timestamp = 0;
    std::string name;
    std::string description;
    DeviceBackendIntent intent;
};

struct DeviceBackendDraft {
    StableId draft_id;
    StableId profile_id;
    StableId workspace_id;
    i64 base_revision = 0;
    i64 created_timestamp = 0;
    std::string reason;
    DeviceBackendProfile staged_profile;
};

struct DeviceBackendSelection {
    StableId selection_id;
    StableId profile_id;
    StableId workspace_id;
    GpuBackend backend = GpuBackend::None;
    std::string device_name;
    u64 device_vram_bytes = 0;
    bool degraded = false;
    bool validated = false;
    i64 revision = 0;
    i64 timestamp = 0;
    std::string rationale;
};

struct DeviceBackendProbe {
    GpuBackend backend = GpuBackend::None;
    std::string device_name;
    u64 device_vram_bytes = 0;
    bool available = false;
    bool meets_requirements = false;
    bool preferred = false;
    i32 preference_rank = -1;
    bool supports_compute = false;
    bool supports_video_decode = false;
    bool supports_video_encode = false;
    bool runtime_validation_attempted = false;
    bool runtime_ready = false;
    bool selected = false;
    std::string message;
};

struct DeviceBackendSelectionDecision {
    StableId decision_id = StableId::generate();
    StableId profile_id;
    StableId workspace_id;
    i64 timestamp = 0;
    DeviceBackendSelectionDecisionKind kind = DeviceBackendSelectionDecisionKind::Unknown;
    bool validate_runtime = false;
    bool preserve_active_requested = false;
    bool preserved_active = false;
    bool allow_degraded_mode = true;
    bool used_cpu_fallback = false;
    bool selected_degraded = false;
    bool selected_validated = false;
    GpuBackend selected_backend = GpuBackend::None;
    std::string selected_device_name;
    i32 selected_probe_index = -1;
    i32 preferred_candidate_count = 0;
    i32 probe_count = 0;
    i32 gpu_candidate_count = 0;
    i32 available_gpu_candidate_count = 0;
    i32 matching_gpu_candidate_count = 0;
    i32 degraded_gpu_candidate_count = 0;
    i32 runtime_blocked_gpu_candidate_count = 0;
    std::string rationale;
};

struct DeviceBackendIssue {
    DeviceBackendIssueSeverity severity = DeviceBackendIssueSeverity::Info;
    std::string code;
    std::string message;
    std::string suggested_action;
};

struct DeviceBackendDiagnostics {
    StableId profile_id;
    StableId workspace_id;
    i64 timestamp = 0;
    DeviceBackendHealth health = DeviceBackendHealth::Unknown;
    DeviceBackendSelection recommended_selection;
    DeviceBackendSelectionDecision selection_decision;
    std::vector<DeviceBackendProbe> probes;
    std::vector<DeviceBackendIssue> issues;
    i32 rhi_command_count = 0;
    i32 render_graph_pass_count = 0;
};

struct DeviceBackendRecoveryPlan {
    StableId profile_id;
    StableId workspace_id;
    i64 timestamp = 0;
    DeviceBackendRecoveryAction action = DeviceBackendRecoveryAction::None;
    GpuBackend target_backend = GpuBackend::None;
    bool requires_operator_review = false;
    std::string message;
};

struct DeviceBackendBatchRequest {
    std::string name;
    std::vector<StableId> profile_ids;
    StableId requested_batch_id;
    bool run_diagnostics = true;
    bool auto_recover = true;
    bool stop_on_failure = false;
};

struct DeviceBackendBatchRecord {
    StableId batch_id;
    StableId workspace_id;
    std::string name;
    std::vector<StableId> profile_ids;
    i64 created_timestamp = 0;
    i64 completed_timestamp = 0;
    DeviceBackendBatchState state = DeviceBackendBatchState::Pending;
    i32 completed_profiles = 0;
    i32 failed_profiles = 0;
    std::vector<DeviceBackendSelection> selections;
    std::vector<std::string> errors;
    bool run_diagnostics = true;
    bool auto_recover = true;
    bool stop_on_failure = false;
};

struct DeviceBackendBatchExecutionHooks {
    std::function<Result<DeviceBackendDiagnostics>(const StableId& profile_id)> diagnose;
    std::function<Result<DeviceBackendSelection>(const StableId& profile_id)> recover;
    std::function<Result<DeviceBackendSelection>(const StableId& profile_id)> activate;
};

struct DeviceBackendRuntimeActivation {
    StableId profile_id;
    StableId workspace_id;
    DeviceBackendSelection selection;
    std::optional<DeviceBackendDiagnostics> diagnostics;
    std::optional<DeviceBackendRecoveryPlan> recovery_plan;
    DeviceBackendRuntimeState state = DeviceBackendRuntimeState::Unknown;
    bool used_active_selection = false;
    bool device_ready = false;
    bool cpu_fallback = false;
    std::string summary;
};

struct DeviceBackendWorkspaceSnapshot {
    StableId workspace_id;
    std::string name;
    std::vector<DeviceBackendProfile> profiles;
    std::vector<DeviceBackendDraft> drafts;
    std::vector<DeviceBackendDiagnostics> diagnostics;
    std::vector<DeviceBackendRecoveryPlan> recovery_plans;
    std::vector<DeviceBackendBatchRecord> batches;
    std::optional<DeviceBackendSelection> active_selection;
};

class DeviceBackendBatchTask;

class DeviceBackendWorkspace : public std::enable_shared_from_this<DeviceBackendWorkspace> {
public:
    static Result<std::shared_ptr<DeviceBackendWorkspace>> create(
        std::string_view name,
        Config* project_config = nullptr);

    ~DeviceBackendWorkspace();

    StableId workspace_id() const { return workspace_id_; }
    const std::string& name() const { return name_; }

    void attach_config(Config* project_config);

    Result<DeviceBackendProfile> create_profile(
        std::string_view name,
        const DeviceBackendIntent& intent,
        std::string_view description = {});

    Result<void> upsert_profile(const DeviceBackendProfile& profile);
    Result<void> erase_profile(const StableId& profile_id);

    std::optional<DeviceBackendProfile> profile(const StableId& profile_id) const;
    std::vector<DeviceBackendProfile> profiles() const;

    Result<DeviceBackendDraft> stage_profile_update(
        const StableId& profile_id,
        const DeviceBackendIntent& intent,
        std::string_view reason);

    Result<void> discard_draft(const StableId& profile_id);
    std::optional<DeviceBackendDraft> draft(const StableId& profile_id) const;

    Result<DeviceBackendSelection> apply_draft(const StableId& profile_id);
    Result<DeviceBackendSelection> apply_profile(const StableId& profile_id);

    Result<DeviceBackendSelection> select_backend(
        const DeviceBackendIntent& intent,
        const StableId& profile_id = {},
        bool validate = false) const;

    Result<DeviceBackendRuntimeActivation> resolve_runtime_activation(
        const StableId& profile_id,
        bool allow_preview_selection = true) const;
    Result<DeviceBackendRuntimeActivation> resolve_active_runtime_activation(
        bool allow_preview_selection = true) const;

    std::optional<DeviceBackendSelection> active_selection() const;
    Result<std::unique_ptr<GpuDevice>> create_profile_device(
        const StableId& profile_id,
        bool allow_preview_selection = true) const;
    Result<std::unique_ptr<GpuDevice>> create_device(const DeviceBackendSelection& selection) const;
    Result<std::unique_ptr<GpuDevice>> create_active_device() const;

    Result<DeviceBackendDiagnostics> diagnose(
        const StableId& profile_id,
        bool deep_probe = true);

    std::optional<DeviceBackendDiagnostics> last_diagnostics(const StableId& profile_id) const;
    Result<DeviceBackendRecoveryPlan> plan_recovery(const DeviceBackendDiagnostics& diagnostics);
    std::optional<DeviceBackendRecoveryPlan> last_recovery_plan(const StableId& profile_id) const;
    Result<DeviceBackendSelection> recover(const StableId& profile_id);
    Result<void> restore_profile_runtime_state(
        const StableId& profile_id,
        std::optional<DeviceBackendDiagnostics> diagnostics,
        std::optional<DeviceBackendRecoveryPlan> recovery_plan);

    Result<void> export_profile(const StableId& profile_id, std::string_view path) const;
    Result<DeviceBackendProfile> import_profile(std::string_view path);

    Result<StableId> submit_batch(const DeviceBackendBatchRequest& request);
    Result<void> wait_batch(
        const StableId& batch_id,
        CancelTokenPtr cancel = nullptr,
        DeviceBackendBatchExecutionHooks hooks = {});
    void enqueue_background_task(automation::AutoTaskPtr task);
    std::optional<DeviceBackendBatchRecord> batch(const StableId& batch_id) const;
    std::vector<DeviceBackendBatchRecord> batches() const;
    DeviceBackendWorkspaceSnapshot snapshot() const;
    Result<void> restore_snapshot(
        const DeviceBackendWorkspaceSnapshot& snapshot,
        bool adopt_workspace_identity = true);

    automation::TaskQueue& task_queue() { return task_queue_; }

    Signal<DeviceBackendSelection> on_selection_changed;
    Signal<DeviceBackendDiagnostics> on_diagnostics_ready;
    Signal<DeviceBackendRecoveryPlan> on_recovery_planned;
    Signal<DeviceBackendBatchRecord> on_batch_updated;

private:
    explicit DeviceBackendWorkspace(std::string name, Config* project_config);

    Result<void> execute_batch(
        const StableId& batch_id,
        CancelTokenPtr cancel,
        const DeviceBackendBatchExecutionHooks& hooks);
    Result<void> process_task_queue_background();
    void run_background_worker();
    void ensure_background_worker();
    void persist_active_selection_locked() const;

    std::string name_;
    StableId workspace_id_;
    Config* project_config_ = nullptr;

    std::unordered_map<StableId, DeviceBackendProfile, StableIdHash> profiles_;
    std::unordered_map<StableId, DeviceBackendDraft, StableIdHash> drafts_;
    std::unordered_map<StableId, DeviceBackendDiagnostics, StableIdHash> diagnostics_;
    std::unordered_map<StableId, DeviceBackendRecoveryPlan, StableIdHash> recovery_plans_;
    std::unordered_map<StableId, DeviceBackendBatchRecord, StableIdHash> batches_;

    std::optional<DeviceBackendSelection> active_selection_;

    automation::TaskQueue task_queue_;
    ThreadPool background_pool_{1};

    mutable std::mutex mutex_;
    std::condition_variable batch_cv_;
    bool worker_running_ = false;
    bool shutting_down_ = false;

    friend class DeviceBackendBatchTask;
};

} // namespace hola::render
