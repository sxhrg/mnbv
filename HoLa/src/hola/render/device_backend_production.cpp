#include "hola/render/device_backend_production.h"

#include "hola/core/file_io.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"
#include "hola/render/device_backend_catalog.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace hola::render {

namespace {

constexpr char kDeviceBackendProductionDomain[] = "render.device_backend.production";

i64 now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(
        system_clock::now().time_since_epoch()).count();
}

bool is_virtual_workspace_path(std::string_view path_value) {
    return path_value.find("://") != std::string_view::npos;
}

bool is_persistable_workspace_path(std::string_view path_value) {
    return !path_value.empty() && !is_virtual_workspace_path(path_value);
}

bool has_persistable_target(const DeviceBackendWorkspaceBindingOptions& options) {
    return (options.write_primary_copy && is_persistable_workspace_path(options.primary_path))
        || (options.write_recovery_copy && is_persistable_workspace_path(options.recovery_path));
}

std::string truncated_module_detail(std::string_view text, size_t max_chars = 96) {
    if (text.size() <= max_chars) {
        return std::string(text);
    }
    if (max_chars <= 3) {
        return std::string(text.substr(0, max_chars));
    }
    return std::string(text.substr(0, max_chars - 3)) + "...";
}

Result<void> ensure_parent_directory(std::string_view file_path) {
    if (!is_persistable_workspace_path(file_path)) {
        return {};
    }

    const std::string normalized = path::normalize(file_path);
    const std::string parent_dir(path::parent(normalized));
    if (parent_dir.empty()) {
        return {};
    }
    return path::create_directories(parent_dir);
}

DeviceBackendProductionSyncOptions apply_actor(
    DeviceBackendProductionSyncOptions options,
    std::string_view actor) {
    if (!actor.empty()) {
        options.workspace.actor = std::string(actor);
    } else if (options.workspace.actor.empty()) {
        options.workspace.actor = "system";
    }
    return options;
}

std::optional<DeviceBackendBackgroundTask> find_background_task(
    const DeviceBackendDocument& document,
    const DeviceBackendTaskId& task_id) {
    if (task_id.is_nil()) {
        return {};
    }

    const auto pending = document.pending_tasks();
    auto find_task = [&](const auto& tasks) -> std::optional<DeviceBackendBackgroundTask> {
        const auto it = std::find_if(
            tasks.begin(),
            tasks.end(),
            [&](const auto& task) { return task.id == task_id; });
        if (it == tasks.end()) {
            return {};
        }
        return *it;
    };

    if (auto task = find_task(pending); task.has_value()) {
        return task;
    }
    if (auto task = find_task(document.running_tasks()); task.has_value()) {
        return task;
    }
    if (auto task = find_task(document.completed_tasks()); task.has_value()) {
        return task;
    }
    if (auto task = find_task(document.failed_tasks()); task.has_value()) {
        return task;
    }
    return find_task(document.cancelled_tasks());
}

bool diagnostics_is_healthy(const DeviceBackendDiagnostics& diagnostics) {
    return diagnostics.health == DeviceBackendHealth::Healthy
        || diagnostics.health == DeviceBackendHealth::Degraded;
}

bool diagnostics_is_degraded(const DeviceBackendDiagnostics& diagnostics) {
    return diagnostics.health == DeviceBackendHealth::Degraded;
}

i64 background_task_sort_timestamp(const DeviceBackendBackgroundTask& task) {
    if (task.finished_at_ms > 0) {
        return task.finished_at_ms;
    }
    if (task.started_at_ms > 0) {
        return task.started_at_ms;
    }
    return task.created_at_ms;
}

bool is_newer_background_task(
    const DeviceBackendBackgroundTask& candidate,
    const DeviceBackendBackgroundTask& current) {
    const i64 candidate_time = background_task_sort_timestamp(candidate);
    const i64 current_time = background_task_sort_timestamp(current);
    if (candidate_time != current_time) {
        return candidate_time > current_time;
    }
    return candidate.id.to_string() > current.id.to_string();
}

void remember_latest_background_task(
    std::unordered_map<StableId, DeviceBackendBackgroundTask, StableIdHash>& latest_by_profile,
    const DeviceBackendBackgroundTask& task) {
    if (task.profile_id.is_nil()) {
        return;
    }
    const auto it = latest_by_profile.find(task.profile_id);
    if (it == latest_by_profile.end() || is_newer_background_task(task, it->second)) {
        latest_by_profile[task.profile_id] = task;
    }
}

const char* gpu_backend_name(GpuBackend backend) {
    switch (backend) {
        case GpuBackend::None: return "CPU";
        case GpuBackend::Vulkan: return "Vulkan";
        case GpuBackend::D3D12: return "D3D12";
        case GpuBackend::Metal: return "Metal";
    }
    return "Unknown";
}

StableId resolve_runtime_profile_id(
    const DeviceBackendDocumentSnapshot& snapshot,
    const StableId& requested_profile_id) {
    if (!requested_profile_id.is_nil()) {
        return requested_profile_id;
    }
    if (snapshot.workspace.active_selection.has_value()) {
        return snapshot.workspace.active_selection->profile_id;
    }
    for (const auto& version : snapshot.version_records) {
        if (version.state == DeviceBackendVersionState::Active) {
            return version.profile_id;
        }
    }
    if (snapshot.workspace.profiles.size() == 1) {
        return snapshot.workspace.profiles.front().profile_id;
    }
    return {};
}

void write_string_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<std::string>& values) {
    writer.key(key);
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

void write_object_ref(JsonWriter& writer, const node::ObjectRef& ref) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(ref.kind));
    writer.write("object_id", ref.object_id.to_string());
    writer.write("version_id", ref.version_id.to_string());
    writer.write("type_name", ref.type_name);
    writer.write("interface_name", ref.interface_name);
    writer.write("external_locator", ref.external_locator);
    writer.end_object();
}

void write_probe_summary(JsonWriter& writer, const DeviceBackendProbe& probe) {
    writer.begin_object();
    writer.write("backend", static_cast<i64>(probe.backend));
    writer.write("backend_name", std::string(gpu_backend_name(probe.backend)));
    writer.write("device_name", probe.device_name);
    writer.write("device_vram_bytes", static_cast<i64>(probe.device_vram_bytes));
    writer.write("available", probe.available);
    writer.write("meets_requirements", probe.meets_requirements);
    writer.write("preferred", probe.preferred);
    writer.write("preference_rank", static_cast<i64>(probe.preference_rank));
    writer.write("supports_compute", probe.supports_compute);
    writer.write("supports_video_decode", probe.supports_video_decode);
    writer.write("supports_video_encode", probe.supports_video_encode);
    writer.write("runtime_validation_attempted", probe.runtime_validation_attempted);
    writer.write("runtime_ready", probe.runtime_ready);
    writer.write("selected", probe.selected);
    writer.write("message", probe.message);
    writer.end_object();
}

void write_selection_summary(JsonWriter& writer, const DeviceBackendSelection& selection) {
    writer.begin_object();
    writer.write("selection_id", selection.selection_id.to_string());
    writer.write("profile_id", selection.profile_id.to_string());
    writer.write("workspace_id", selection.workspace_id.to_string());
    writer.write("backend", static_cast<i64>(selection.backend));
    writer.write("backend_name", std::string(gpu_backend_name(selection.backend)));
    writer.write("device_name", selection.device_name);
    writer.write("device_vram_bytes", static_cast<i64>(selection.device_vram_bytes));
    writer.write("degraded", selection.degraded);
    writer.write("validated", selection.validated);
    writer.write("revision", selection.revision);
    writer.write("timestamp", selection.timestamp);
    writer.write("rationale", selection.rationale);
    writer.end_object();
}

void write_diagnostics_summary(JsonWriter& writer, const DeviceBackendDiagnostics& diagnostics) {
    writer.begin_object();
    writer.write("profile_id", diagnostics.profile_id.to_string());
    writer.write("workspace_id", diagnostics.workspace_id.to_string());
    writer.write("timestamp", diagnostics.timestamp);
    writer.write("health", static_cast<i64>(diagnostics.health));
    writer.write(
        "health_name",
        std::string(device_backend_health_name(diagnostics.health)));
    writer.write("probe_count", static_cast<i64>(diagnostics.probes.size()));
    writer.write("issue_count", static_cast<i64>(diagnostics.issues.size()));
    writer.write("rhi_command_count", static_cast<i64>(diagnostics.rhi_command_count));
    writer.write(
        "render_graph_pass_count",
        static_cast<i64>(diagnostics.render_graph_pass_count));
    writer.key("recommended_selection");
    write_selection_summary(writer, diagnostics.recommended_selection);
    writer.key("probes");
    writer.begin_array();
    for (const auto& probe : diagnostics.probes) {
        write_probe_summary(writer, probe);
    }
    writer.end_array();
    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : diagnostics.issues) {
        writer.begin_object();
        writer.write("severity", static_cast<i64>(issue.severity));
        writer.write(
            "severity_name",
            std::string(device_backend_issue_severity_name(issue.severity)));
        writer.write("code", issue.code);
        writer.write("message", issue.message);
        writer.write("suggested_action", issue.suggested_action);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
}

void write_recovery_plan_summary(JsonWriter& writer, const DeviceBackendRecoveryPlan& plan) {
    writer.begin_object();
    writer.write("profile_id", plan.profile_id.to_string());
    writer.write("workspace_id", plan.workspace_id.to_string());
    writer.write("timestamp", plan.timestamp);
    writer.write("action", static_cast<i64>(plan.action));
    writer.write(
        "action_name",
        std::string(device_backend_recovery_action_name(plan.action)));
    writer.write("target_backend", static_cast<i64>(plan.target_backend));
    writer.write("target_backend_name", std::string(gpu_backend_name(plan.target_backend)));
    writer.write("requires_operator_review", plan.requires_operator_review);
    writer.write("message", plan.message);
    writer.end_object();
}

void write_background_task(JsonWriter& writer, const DeviceBackendBackgroundTask& task);

void write_profile_state(JsonWriter& writer, const DeviceBackendProfileState& state) {
    writer.begin_object();
    writer.write("profile_id", state.profile_id.to_string());
    writer.write("name", state.name);
    writer.write("mode", static_cast<i64>(state.mode));
    writer.write("mode_name", std::string(device_backend_mode_name(state.mode)));
    writer.write("revision", state.revision);
    writer.write("version_count", state.version_count);
    writer.write("bridge_count", state.bridge_count);
    writer.write("recovery_point_count", state.recovery_point_count);
    writer.write("pending_task_count", state.pending_task_count);
    writer.write("running_task_count", state.running_task_count);
    writer.write("completed_task_count", state.completed_task_count);
    writer.write("failed_task_count", state.failed_task_count);
    writer.write("cancelled_task_count", state.cancelled_task_count);
    if (state.latest_task.has_value()) {
        writer.key("latest_task");
        write_background_task(writer, *state.latest_task);
    } else {
        writer.write_null("latest_task");
    }
    writer.write("active_backend", state.active_backend);
    writer.write("active_device_name", state.active_device_name);
    if (state.active_selection.has_value()) {
        writer.key("active_selection");
        write_selection_summary(writer, *state.active_selection);
    } else {
        writer.write_null("active_selection");
    }
    if (state.diagnostics.has_value()) {
        writer.key("diagnostics");
        write_diagnostics_summary(writer, *state.diagnostics);
    } else {
        writer.write_null("diagnostics");
    }
    if (state.recovery_plan.has_value()) {
        writer.key("recovery_plan");
        write_recovery_plan_summary(writer, *state.recovery_plan);
    } else {
        writer.write_null("recovery_plan");
    }
    writer.write("draft_staged", state.draft_staged);
    writer.write("lifecycle_bound", state.lifecycle_bound);
    writer.write("bridge_attached", state.bridge_attached);
    writer.write("diagnostics_available", state.diagnostics_available);
    writer.write("diagnostics_healthy", state.diagnostics_healthy);
    writer.write("runtime_state", static_cast<i64>(state.runtime_state));
    writer.write(
        "runtime_state_name",
        std::string(device_backend_runtime_state_name(state.runtime_state)));
    writer.write("runtime_device_ready", state.runtime_device_ready);
    writer.write("runtime_cpu_fallback", state.runtime_cpu_fallback);
    writer.write("has_active_version", state.has_active_version);
    writer.write("has_active_selection", state.has_active_selection);
    writer.write("active_selection_validated", state.active_selection_validated);
    writer.write("background_safe", state.background_safe);
    writer.write("runtime_summary", state.runtime_summary);
    writer.write("governance_health", static_cast<i64>(state.governance_health));
    writer.write(
        "governance_health_name",
        std::string(device_backend_governance_health_name(state.governance_health)));
    write_string_array(writer, "warnings", state.warnings);
    write_string_array(writer, "blockers", state.blockers);
    writer.end_object();
}

void write_background_task(JsonWriter& writer, const DeviceBackendBackgroundTask& task) {
    writer.begin_object();
    writer.write("id", task.id.to_string());
    writer.write("profile_id", task.profile_id.to_string());
    writer.write("kind", static_cast<i64>(task.kind));
    writer.write("kind_name", std::string(device_backend_task_kind_name(task.kind)));
    writer.write("name", task.name);
    writer.write("state", static_cast<i64>(task.state));
    writer.write("state_name", std::string(device_backend_task_state_name(task.state)));
    writer.write("created_at_ms", task.created_at_ms);
    writer.write("started_at_ms", task.started_at_ms);
    writer.write("finished_at_ms", task.finished_at_ms);
    writer.write("actor", task.actor);
    writer.write("summary", task.summary);
    writer.write("last_error", task.last_error);
    if (task.batch_id.has_value()) {
        writer.write("batch_id", task.batch_id->to_string());
    } else {
        writer.write_null("batch_id");
    }
    writer.end_object();
}

} // namespace

void register_device_backend_production_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_device_backend_types();
    });
}

DeviceBackendProductionCoordinator::DeviceBackendProductionCoordinator(
    std::shared_ptr<DeviceBackendDocument> document,
    core::LifecycleKernel* lifecycle)
    : document_(std::move(document))
    , lifecycle_(lifecycle) {
    register_device_backend_production_types();
    if (document_) {
        background_task_connection_id_ =
            document_->on_background_task_updated.connect(
                [this](const DeviceBackendBackgroundTask& task) {
                    handle_background_task_updated(task);
                });
    }
}

DeviceBackendProductionCoordinator::~DeviceBackendProductionCoordinator() {
    if (document_ && background_task_connection_id_ != 0) {
        document_->on_background_task_updated.disconnect(background_task_connection_id_);
    }
}

void DeviceBackendProductionCoordinator::attach_lifecycle(core::LifecycleKernel* lifecycle) {
    lifecycle_ = lifecycle;
}

core::LifecycleKernel* DeviceBackendProductionCoordinator::lifecycle() const {
    return lifecycle_;
}

void DeviceBackendProductionCoordinator::remember_sync_options(
    const DeviceBackendProductionSyncOptions& options) {
    std::lock_guard<std::mutex> lock(background_task_options_mutex_);
    last_sync_options_ = options;
}

void DeviceBackendProductionCoordinator::track_background_task(
    const DeviceBackendTaskId& task_id,
    const DeviceBackendProductionSyncOptions& options) {
    remember_sync_options(options);
    if (task_id.is_nil()) {
        return;
    }

    std::lock_guard<std::mutex> lock(background_task_options_mutex_);
    background_task_options_[task_id] = options;
}

void DeviceBackendProductionCoordinator::handle_background_task_updated(
    const DeviceBackendBackgroundTask& task) {
    if (task.state == DeviceBackendTaskState::Pending || task.id.is_nil()) {
        return;
    }

    std::optional<DeviceBackendProductionSyncOptions> options;
    {
        std::lock_guard<std::mutex> lock(background_task_options_mutex_);
        const auto it = background_task_options_.find(task.id);
        if (it == background_task_options_.end()) {
            // Restored tasks may resume without an enqueue-time mapping in this process.
            options = last_sync_options_;
        } else {
            options = it->second;
            if (task.state == DeviceBackendTaskState::Completed
                || task.state == DeviceBackendTaskState::Failed
                || task.state == DeviceBackendTaskState::Cancelled) {
                background_task_options_.erase(it);
            }
        }
    }

    if (!options.has_value()) {
        return;
    }

    (void)sync_workspace(options.value());
}

Result<void> DeviceBackendProductionCoordinator::bind_lifecycle_route(
    const StableId& profile_id,
    const node::ObjectLifecycleRoute& route,
    std::string_view actor,
    std::string_view summary,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);
    HOLA_TRY(document_->attach_lifecycle_route(profile_id, route, actor, summary));
    return sync_workspace(std::move(options));
}

Result<void> DeviceBackendProductionCoordinator::attach_bridge(
    const StableId& profile_id,
    DeviceBackendBridgeRecord bridge,
    std::string_view actor,
    std::string_view summary,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);
    HOLA_TRY(document_->attach_bridge(profile_id, std::move(bridge), actor, summary));
    return sync_workspace(std::move(options));
}

Result<Scene3DDeviceBackendBinding> DeviceBackendProductionCoordinator::bind_scene3d_profile(
    std::string_view name,
    const scene3d::RenderSettings& settings,
    const node::ObjectLifecycleRoute& route,
    StableId profile_id,
    StableId scene_object_id,
    std::string_view actor,
    std::string_view summary,
    bool stage_update,
    bool background_batch,
    bool require_compute,
    StableId project_id,
    StableId timeline_id,
    StableId history_id,
    StableId delivery_id,
    std::string_view bridge_key,
    std::string_view source_route,
    std::string_view target_route,
    DeviceBackendProductionSyncOptions options,
    Rational time,
    std::string_view execution_mode) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto binding = bind_scene3d_device_backend(
        *document_,
        name,
        settings,
        route,
        profile_id,
        scene_object_id,
        actor,
        summary,
        stage_update,
        background_batch,
        require_compute,
        project_id,
        timeline_id,
        history_id,
        delivery_id,
        bridge_key,
        source_route,
        target_route,
        time,
        execution_mode);
    if (!binding.ok()) {
        return binding.error();
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return binding.value();
}

Result<DeviceBackendSelection> DeviceBackendProductionCoordinator::preview_profile(
    const StableId& profile_id,
    bool use_draft,
    bool validate,
    std::string_view actor,
    std::string_view summary,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto selection = document_->preview_profile(
        profile_id,
        use_draft,
        validate,
        actor,
        summary);
    if (!selection.ok()) {
        return selection.error();
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return selection.value();
}

Result<DeviceBackendSelection> DeviceBackendProductionCoordinator::activate_profile(
    const StableId& profile_id,
    bool use_draft,
    std::string_view actor,
    std::string_view summary,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto selection = document_->activate_profile(
        profile_id,
        use_draft,
        actor,
        summary);
    if (!selection.ok()) {
        return selection.error();
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return selection.value();
}

Result<DeviceBackendDiagnostics> DeviceBackendProductionCoordinator::diagnose_profile(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto diagnostics = document_->diagnose_profile(
        profile_id,
        deep_probe,
        actor,
        summary);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return diagnostics.value();
}

Result<DeviceBackendRecoveryPlan> DeviceBackendProductionCoordinator::plan_profile_recovery(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto plan = document_->plan_profile_recovery(
        profile_id,
        deep_probe,
        actor,
        summary);
    if (!plan.ok()) {
        return plan.error();
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return plan.value();
}

Result<DeviceBackendSelection> DeviceBackendProductionCoordinator::recover_profile(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto selection = document_->recover_profile(profile_id, actor, summary);
    if (!selection.ok()) {
        return selection.error();
    }

    HOLA_TRY(sync_workspace(std::move(options)));
    return selection.value();
}

Result<DeviceBackendTaskId> DeviceBackendProductionCoordinator::enqueue_diagnostics(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendDiagnostics> sink,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto task_id = document_->enqueue_diagnostics_task(
        profile_id,
        deep_probe,
        actor,
        summary,
        std::move(sink));
    if (!task_id.ok()) {
        return task_id.error();
    }

    track_background_task(task_id.value(), options);
    HOLA_TRY(sync_workspace(std::move(options)));
    return task_id.value();
}

Result<DeviceBackendTaskId> DeviceBackendProductionCoordinator::enqueue_recovery(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendSelection> sink,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto task_id = document_->enqueue_recovery_task(
        profile_id,
        actor,
        summary,
        std::move(sink));
    if (!task_id.ok()) {
        return task_id.error();
    }

    track_background_task(task_id.value(), options);
    HOLA_TRY(sync_workspace(std::move(options)));
    return task_id.value();
}

Result<DeviceBackendTaskId> DeviceBackendProductionCoordinator::enqueue_batch(
    const DeviceBackendBatchRequest& request,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendBatchRecord> sink,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), actor);

    auto task_id = document_->enqueue_batch_task(
        request,
        actor,
        summary,
        std::move(sink));
    if (!task_id.ok()) {
        return task_id.error();
    }

    track_background_task(task_id.value(), options);
    HOLA_TRY(sync_workspace(std::move(options)));
    return task_id.value();
}

Result<void> DeviceBackendProductionCoordinator::process_background_tasks(
    CancelTokenPtr cancel,
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), {});

    auto processed = document_->process_background_tasks(std::move(cancel));
    auto synced = sync_workspace(std::move(options));
    if (!processed.ok()) {
        return processed.error();
    }
    if (!synced.ok()) {
        return synced.error();
    }
    return {};
}

std::optional<DeviceBackendBatchRecord> DeviceBackendProductionCoordinator::batch_record(
    const StableId& batch_id) const {
    if (batch_id.is_nil() || !document_ || !document_->runtime_workspace()) {
        return {};
    }
    return document_->runtime_workspace()->batch(batch_id);
}

std::optional<DeviceBackendBackgroundTask> DeviceBackendProductionCoordinator::background_task(
    const DeviceBackendTaskId& task_id) const {
    if (!document_) {
        return {};
    }
    return find_background_task(*document_, task_id);
}

Result<DeviceBackendRuntimeActivation> DeviceBackendProductionCoordinator::runtime_activation(
    const StableId& profile_id) const {
    HOLA_TRY(ensure_document());
    auto workspace = document_->runtime_workspace();
    if (!workspace) {
        return Status::failed_precondition(
            "Device backend runtime workspace is unavailable",
            kDeviceBackendProductionDomain);
    }

    const auto snapshot = document_->snapshot();
    const StableId resolved_profile_id =
        resolve_runtime_profile_id(snapshot, profile_id);
    if (resolved_profile_id.is_nil()) {
        return Status::not_found(
            "Device backend runtime activation target is unavailable",
            kDeviceBackendProductionDomain);
    }

    return workspace->resolve_runtime_activation(resolved_profile_id, true);
}

Result<std::unique_ptr<GpuDevice>> DeviceBackendProductionCoordinator::create_profile_device(
    const StableId& profile_id) const {
    HOLA_TRY(ensure_document());
    auto workspace = document_->runtime_workspace();
    if (!workspace) {
        return Status::failed_precondition(
            "Device backend runtime workspace is unavailable",
            kDeviceBackendProductionDomain);
    }
    return workspace->create_profile_device(profile_id, true);
}

Result<std::unique_ptr<GpuDevice>> DeviceBackendProductionCoordinator::create_active_device() const {
    HOLA_TRY(ensure_document());
    auto workspace = document_->runtime_workspace();
    if (!workspace) {
        return Status::failed_precondition(
            "Device backend runtime workspace is unavailable",
            kDeviceBackendProductionDomain);
    }
    return workspace->create_active_device();
}

Result<DeviceBackendProductionSnapshot> DeviceBackendProductionCoordinator::snapshot(
    DeviceBackendProductionSyncOptions options) const {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), {});

    auto workspace = describe_workspace_entry(options.workspace);
    if (!workspace.ok()) {
        return workspace.error();
    }

    const auto document_snapshot = document_->snapshot();
    auto runtime_workspace = document_->runtime_workspace();
    if (!runtime_workspace) {
        return Status::failed_precondition(
            "Device backend runtime workspace is unavailable",
            kDeviceBackendProductionDomain);
    }
    const auto bridge_views = document_->bridge_bindings();

    std::unordered_map<StableId, node::ObjectLifecycleRoute, StableIdHash> routes_by_profile;
    for (const auto& binding : document_snapshot.lifecycle_bindings) {
        routes_by_profile[binding.profile_id] = binding.route;
    }

    std::unordered_map<StableId, std::vector<DeviceBackendBridgeBindingView>, StableIdHash>
        bridge_views_by_profile;
    for (const auto& view : bridge_views) {
        bridge_views_by_profile[view.profile_id].push_back(view);
    }

    std::unordered_map<StableId, i64, StableIdHash> version_count_by_profile;
    std::unordered_map<StableId, i64, StableIdHash> bridge_count_by_profile;
    std::unordered_map<StableId, i64, StableIdHash> recovery_count_by_profile;
    std::unordered_map<StableId, i64, StableIdHash> pending_count_by_profile;
    std::unordered_map<StableId, i64, StableIdHash> running_count_by_profile;
    std::unordered_map<StableId, i64, StableIdHash> completed_count_by_profile;
    std::unordered_map<StableId, i64, StableIdHash> failed_count_by_profile;
    std::unordered_map<StableId, i64, StableIdHash> cancelled_count_by_profile;
    std::unordered_map<StableId, bool, StableIdHash> active_version_by_profile;
    std::unordered_map<StableId, DeviceBackendDiagnostics, StableIdHash> diagnostics_by_profile;
    std::unordered_map<StableId, DeviceBackendRecoveryPlan, StableIdHash> recovery_by_profile;
    std::unordered_map<StableId, bool, StableIdHash> draft_by_profile;
    std::unordered_map<StableId, bool, StableIdHash> audit_by_profile;
    std::unordered_map<StableId, DeviceBackendBackgroundTask, StableIdHash> latest_task_by_profile;

    for (const auto& version : document_snapshot.version_records) {
        ++version_count_by_profile[version.profile_id];
        if (version.state == DeviceBackendVersionState::Active) {
            active_version_by_profile[version.profile_id] = true;
        }
    }
    for (const auto& bridge : document_snapshot.bridge_records) {
        ++bridge_count_by_profile[bridge.profile_id];
    }
    for (const auto& recovery : document_snapshot.recovery_points) {
        ++recovery_count_by_profile[recovery.profile_id];
    }
    for (const auto& task : document_snapshot.pending_tasks) {
        ++pending_count_by_profile[task.profile_id];
        remember_latest_background_task(latest_task_by_profile, task);
    }
    for (const auto& task : document_snapshot.running_tasks) {
        ++running_count_by_profile[task.profile_id];
        remember_latest_background_task(latest_task_by_profile, task);
    }
    for (const auto& task : document_snapshot.completed_tasks) {
        ++completed_count_by_profile[task.profile_id];
        remember_latest_background_task(latest_task_by_profile, task);
    }
    for (const auto& task : document_snapshot.failed_tasks) {
        ++failed_count_by_profile[task.profile_id];
        remember_latest_background_task(latest_task_by_profile, task);
    }
    for (const auto& task : document_snapshot.cancelled_tasks) {
        ++cancelled_count_by_profile[task.profile_id];
        remember_latest_background_task(latest_task_by_profile, task);
    }
    for (const auto& diagnostics : document_snapshot.workspace.diagnostics) {
        const auto it = diagnostics_by_profile.find(diagnostics.profile_id);
        if (it == diagnostics_by_profile.end() || diagnostics.timestamp >= it->second.timestamp) {
            diagnostics_by_profile[diagnostics.profile_id] = diagnostics;
        }
    }
    for (const auto& recovery_plan : document_snapshot.workspace.recovery_plans) {
        const auto it = recovery_by_profile.find(recovery_plan.profile_id);
        if (it == recovery_by_profile.end() || recovery_plan.timestamp >= it->second.timestamp) {
            recovery_by_profile[recovery_plan.profile_id] = recovery_plan;
        }
    }
    for (const auto& draft : document_snapshot.workspace.drafts) {
        draft_by_profile[draft.profile_id] = true;
    }
    for (const auto& audit : document_snapshot.audit_log) {
        if (!audit.profile_id.is_nil()) {
            audit_by_profile[audit.profile_id] = true;
        }
    }

    std::vector<DeviceBackendProfile> profiles = document_snapshot.workspace.profiles;
    std::sort(profiles.begin(), profiles.end(), [](const auto& lhs, const auto& rhs) {
        if (lhs.name != rhs.name) {
            return lhs.name < rhs.name;
        }
        return lhs.profile_id.to_string() < rhs.profile_id.to_string();
    });

    DeviceBackendProductionSnapshot snapshot_value;
    snapshot_value.document_id = document_->id();
    snapshot_value.workspace_id = document_->workspace_id();
    snapshot_value.document_ref = document_->to_ref();
    snapshot_value.workspace = workspace.value().descriptor;
    snapshot_value.governance_health = workspace.value().governance.governance_health;
    snapshot_value.audit_count = static_cast<i64>(document_snapshot.audit_log.size());
    snapshot_value.recovery_point_count = static_cast<i64>(document_snapshot.recovery_points.size());
    snapshot_value.bridge_count = static_cast<i64>(document_snapshot.bridge_records.size());
    snapshot_value.version_count = static_cast<i64>(document_snapshot.version_records.size());
    snapshot_value.captured_at_ms = now_ms();
    snapshot_value.lifecycle_attached = lifecycle() != nullptr;
    snapshot_value.pending_tasks = document_snapshot.pending_tasks;
    snapshot_value.running_tasks = document_snapshot.running_tasks;
    snapshot_value.completed_tasks = document_snapshot.completed_tasks;
    snapshot_value.failed_tasks = document_snapshot.failed_tasks;
    snapshot_value.cancelled_tasks = document_snapshot.cancelled_tasks;

    const auto active_selection = document_snapshot.workspace.active_selection;
    const auto& rules = document_snapshot.governance_rules;

    snapshot_value.profiles.reserve(profiles.size());
    for (const auto& profile : profiles) {
        DeviceBackendProfileState state;
        state.profile_id = profile.profile_id;
        state.name = profile.name;
        state.mode = profile.intent.mode;
        state.revision = profile.revision;
        state.version_count = version_count_by_profile[profile.profile_id];
        state.bridge_count = bridge_count_by_profile[profile.profile_id];
        state.recovery_point_count = recovery_count_by_profile[profile.profile_id];
        state.pending_task_count = pending_count_by_profile[profile.profile_id];
        state.running_task_count = running_count_by_profile[profile.profile_id];
        state.completed_task_count = completed_count_by_profile[profile.profile_id];
        state.failed_task_count = failed_count_by_profile[profile.profile_id];
        state.cancelled_task_count = cancelled_count_by_profile[profile.profile_id];
        if (const auto latest_task_it = latest_task_by_profile.find(profile.profile_id);
            latest_task_it != latest_task_by_profile.end()) {
            state.latest_task = latest_task_it->second;
        }
        state.draft_staged = draft_by_profile[profile.profile_id];
        state.bridge_attached = state.bridge_count > 0;
        state.background_safe = profile.intent.background_safe;
        state.has_active_version = active_version_by_profile[profile.profile_id];

        const auto route_it = routes_by_profile.find(profile.profile_id);
        state.lifecycle_bound =
            route_it != routes_by_profile.end()
            && route_it->second.is_bound()
            && route_it->second.validate().ok();

        const auto diagnostics_it = diagnostics_by_profile.find(profile.profile_id);
        if (diagnostics_it != diagnostics_by_profile.end()) {
            state.diagnostics = diagnostics_it->second;
            state.diagnostics_available = true;
            state.diagnostics_healthy = diagnostics_is_healthy(diagnostics_it->second);
        }
        if (const auto recovery_it = recovery_by_profile.find(profile.profile_id);
            recovery_it != recovery_by_profile.end()) {
            state.recovery_plan = recovery_it->second;
        }

        state.has_active_selection =
            active_selection.has_value()
            && active_selection->profile_id == profile.profile_id;
        state.active_selection_validated =
            state.has_active_selection && active_selection->validated;
        if (state.has_active_selection) {
            state.active_selection = active_selection;
            state.active_backend = gpu_backend_name(active_selection->backend);
            state.active_device_name = active_selection->device_name;
        }

        auto runtime_activation =
            runtime_workspace->resolve_runtime_activation(profile.profile_id, true);
        if (runtime_activation.ok()) {
            state.runtime_state = runtime_activation.value().state;
            state.runtime_device_ready = runtime_activation.value().device_ready;
            state.runtime_cpu_fallback = runtime_activation.value().cpu_fallback;
            state.runtime_summary = runtime_activation.value().summary;
        } else {
            state.runtime_state = DeviceBackendRuntimeState::Failed;
            state.runtime_summary = runtime_activation.error().message();
        }

        const bool has_recovery_points = state.recovery_point_count > 0;
        const bool has_audit_log = audit_by_profile[profile.profile_id];
        const bool diagnostics_degraded =
            diagnostics_it != diagnostics_by_profile.end()
            && diagnostics_is_degraded(diagnostics_it->second);
        const bool batch_like_mode =
            profile.intent.mode == DeviceBackendMode::BatchCompute
            || profile.intent.mode == DeviceBackendMode::Delivery;
        const bool batch_ready =
            !batch_like_mode
            || !rules.require_background_safe_batches
            || profile.intent.background_safe;

        if (rules.require_lifecycle_route && !state.lifecycle_bound) {
            state.blockers.push_back("Lifecycle route is not fully bound.");
        }
        if (rules.require_bridge_attachment && !state.bridge_attached) {
            state.blockers.push_back("No cross-direction bridge is attached.");
        }
        if (rules.require_recent_diagnostics && !state.diagnostics_available) {
            state.blockers.push_back("Diagnostics have not been captured for this profile.");
        } else if (state.diagnostics_available && !state.diagnostics_healthy) {
            state.blockers.push_back(
                "Diagnostics health is "
                + std::string(device_backend_health_name(diagnostics_it->second.health))
                + ".");
        } else if (diagnostics_degraded) {
            state.warnings.push_back("Diagnostics are degraded and require operator review.");
        }
        if (rules.require_valid_active_selection && state.has_active_version) {
            if (!state.has_active_selection) {
                state.blockers.push_back(
                    "The active version is not backed by a live device selection.");
            } else if (!state.active_selection_validated) {
                state.blockers.push_back("The active device selection has not been validated.");
            }
        }
        if (rules.require_recovery_points_for_activation && !has_recovery_points) {
            state.warnings.push_back("No recovery checkpoint has been recorded for this profile.");
        }
        if (rules.require_audit_log && !has_audit_log) {
            state.warnings.push_back("No document audit entries were recorded for this profile.");
        }
        if (rules.require_background_safe_batches && !batch_ready) {
            state.blockers.push_back("Batch or delivery mode requires background-safe execution.");
        }
        if (state.latest_task.has_value()) {
            if (state.latest_task->state == DeviceBackendTaskState::Failed) {
                state.blockers.push_back(
                    "Latest background task failed: " + state.latest_task->last_error);
            } else if (state.latest_task->state == DeviceBackendTaskState::Cancelled) {
                state.warnings.push_back("Latest background task was cancelled.");
            } else if (state.latest_task->state == DeviceBackendTaskState::Running) {
                state.warnings.push_back("Background task is still running.");
            }
        }

        const auto bridge_view_it = bridge_views_by_profile.find(profile.profile_id);
        if (bridge_view_it != bridge_views_by_profile.end()) {
            for (const auto& bridge_view : bridge_view_it->second) {
                if (!bridge_view.enabled) {
                    state.warnings.push_back(
                        "Bridge '" + bridge_view.bridge_key + "' is disabled.");
                }
                if (bridge_view.object_ids.empty()) {
                    state.warnings.push_back(
                        "Bridge '" + bridge_view.bridge_key
                        + "' does not expose a bound object id in its payload.");
                }
            }
        }

        if (!state.blockers.empty()) {
            state.governance_health = DeviceBackendGovernanceHealth::Blocked;
        } else if (!state.warnings.empty()) {
            state.governance_health = DeviceBackendGovernanceHealth::AttentionNeeded;
        } else {
            state.governance_health = DeviceBackendGovernanceHealth::Nominal;
        }

        snapshot_value.profiles.push_back(std::move(state));
    }

    return snapshot_value;
}

Result<void> DeviceBackendProductionCoordinator::sync_workspace(
    DeviceBackendProductionSyncOptions options) {
    HOLA_TRY(ensure_document());
    options = apply_actor(std::move(options), {});
    remember_sync_options(options);

    auto workspace = describe_workspace_entry(options.workspace);
    if (!workspace.ok()) {
        return workspace.error();
    }

    auto* lifecycle_kernel = lifecycle();
    DeviceBackendSessionBridge session_bridge(document_, lifecycle_kernel);
    if (has_persistable_target(options.workspace)) {
        HOLA_TRY(DeviceBackendWorkspaceBridge::persist_workspace(*document_, options.workspace));
    }
    if (lifecycle_kernel != nullptr && options.write_workspace_entry) {
        HOLA_TRY(session_bridge.sync_workspace_entry(workspace.value(), false, options.fact_prefix));
    }
    if (lifecycle_kernel != nullptr && options.update_session_facts) {
        HOLA_TRY(session_bridge.sync_session_facts(workspace.value(), options.fact_prefix));
    }
    HOLA_TRY(refresh_module_record(options, workspace.value()));
    return {};
}

Result<void> DeviceBackendProductionCoordinator::export_audit_log(
    std::string_view path_value) const {
    HOLA_TRY(ensure_document());
    HOLA_TRY(ensure_parent_directory(path_value));
    return document_->export_audit_log(path::normalize(path_value));
}

Result<void> DeviceBackendProductionCoordinator::export_recovery_log(
    std::string_view path_value) const {
    HOLA_TRY(ensure_document());
    HOLA_TRY(ensure_parent_directory(path_value));

    const auto document_snapshot = document_->snapshot();

    JsonWriter writer;
    writer.begin_object();
    writer.write("type", "hola.render.DeviceBackendRecoveryLog");
    writer.write("document_id", document_->id().to_string());
    writer.write("workspace_id", document_->workspace_id().to_string());
    writer.write("name", document_->name());
    writer.write(
        "recovery_point_count",
        static_cast<i64>(document_snapshot.recovery_points.size()));
    writer.key("recovery_points");
    writer.begin_array();
    for (const auto& recovery : document_snapshot.recovery_points) {
        writer.begin_object();
        writer.write("id", recovery.id.to_string());
        writer.write("profile_id", recovery.profile_id.to_string());
        writer.write("source_version_id", recovery.source_version_id.to_string());
        writer.write("reason", static_cast<i64>(recovery.reason));
        writer.write(
            "reason_name",
            std::string(device_backend_recovery_reason_name(recovery.reason)));
        writer.write("actor", recovery.actor);
        writer.write("summary", recovery.summary);
        writer.write("created_at_ms", recovery.created_at_ms);
        writer.write("bridge_count", static_cast<i64>(recovery.bridges.size()));
        writer.write("has_selection_snapshot", recovery.selection_snapshot.has_value());
        writer.write("has_diagnostics_snapshot", recovery.diagnostics_snapshot.has_value());
        writer.write("has_recovery_plan", recovery.recovery_plan.has_value());
        if (recovery.selection_snapshot.has_value()) {
            writer.write(
                "selection_backend",
                std::string(gpu_backend_name(recovery.selection_snapshot->backend)));
            writer.write("selection_device_name", recovery.selection_snapshot->device_name);
        } else {
            writer.write("selection_backend", std::string{});
            writer.write("selection_device_name", std::string{});
        }
        if (recovery.diagnostics_snapshot.has_value()) {
            writer.write(
                "diagnostics_health",
                std::string(device_backend_health_name(
                    recovery.diagnostics_snapshot->health)));
        } else {
            writer.write("diagnostics_health", std::string{});
        }
        if (recovery.recovery_plan.has_value()) {
            writer.write(
                "planned_action",
                std::string(device_backend_recovery_action_name(
                    recovery.recovery_plan->action)));
            writer.write(
                "planned_backend",
                std::string(gpu_backend_name(recovery.recovery_plan->target_backend)));
            writer.write(
                "requires_operator_review",
                recovery.recovery_plan->requires_operator_review);
        } else {
            writer.write("planned_action", std::string{});
            writer.write("planned_backend", std::string{});
            writer.write("requires_operator_review", false);
        }
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();

    return io::write_text_file(path::normalize(path_value), writer.to_string());
}

Result<void> DeviceBackendProductionCoordinator::export_snapshot(
    std::string_view path_value,
    DeviceBackendProductionSyncOptions options) const {
    HOLA_TRY(ensure_document());
    HOLA_TRY(ensure_parent_directory(path_value));

    auto production_snapshot = snapshot(std::move(options));
    if (!production_snapshot.ok()) {
        return production_snapshot.error();
    }

    auto json = serialize_device_backend_production_snapshot_json(
        production_snapshot.value());
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path::normalize(path_value), json.value());
}

Result<std::shared_ptr<DeviceBackendDocument>>
DeviceBackendProductionCoordinator::restore_from_workspace_entry(
    const core::SessionWorkspaceEntry& entry,
    bool prefer_recovery,
    Config* project_config) {
    return DeviceBackendWorkspaceBridge::restore_document(
        entry,
        prefer_recovery,
        project_config);
}

Result<void> DeviceBackendProductionCoordinator::ensure_document() const {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend production coordinator is detached from a document",
            kDeviceBackendProductionDomain);
    }
    return {};
}

Result<DeviceBackendWorkspaceEntry> DeviceBackendProductionCoordinator::describe_workspace_entry(
    DeviceBackendWorkspaceBindingOptions options) const {
    HOLA_TRY(ensure_document());
    DeviceBackendSessionBridge session_bridge(document_, lifecycle_);
    return session_bridge.describe_workspace(std::move(options));
}

Result<void> DeviceBackendProductionCoordinator::refresh_module_record(
    const DeviceBackendProductionSyncOptions& options,
    const DeviceBackendWorkspaceEntry& workspace) const {
    auto* lifecycle_kernel = lifecycle();
    if (lifecycle_kernel == nullptr || !options.update_module_record) {
        return {};
    }

    core::ModuleAssemblyRecord record;
    record.key = options.module_record_key.empty()
        ? "render.device_backend"
        : options.module_record_key;
    record.module = options.module_name.empty()
        ? (workspace.session_entry.module.empty() ? "render" : workspace.session_entry.module)
        : options.module_name;
    record.component = options.component_name.empty()
        ? "device_backend"
        : options.component_name;
    record.state = workspace.governance.module_state;
    record.required = options.module_required;
    record.detail = workspace.governance.summary;
    record.detail += " pending=" + std::to_string(workspace.descriptor.pending_task_count);
    record.detail += " failed=" + std::to_string(workspace.descriptor.failed_task_count);
    if (!workspace.governance.active_device_name.empty()) {
        record.detail += " device=" + workspace.governance.active_device_name;
    }
    if (workspace.governance.has_active_selection
        && !workspace.governance.active_selection_rationale.empty()
        && (workspace.governance.active_selection_degraded
            || !workspace.governance.active_selection_validated)) {
        record.detail +=
            " rationale="
            + truncated_module_detail(workspace.governance.active_selection_rationale);
    }
    return lifecycle_kernel->upsert_module_record(std::move(record));
}

Result<std::string> serialize_device_backend_production_snapshot_json(
    const DeviceBackendProductionSnapshot& snapshot_value) {
    JsonWriter writer;
    writer.begin_object();
    writer.write("type", "hola.render.DeviceBackendProductionSnapshot");
    writer.write("document_id", snapshot_value.document_id.to_string());
    writer.write("workspace_id", snapshot_value.workspace_id.to_string());
    writer.key("document_ref");
    write_object_ref(writer, snapshot_value.document_ref);

    auto workspace_json = DeviceBackendWorkspaceBridge::serialize_descriptor_json(
        snapshot_value.workspace);
    writer.write(
        "workspace_descriptor_json",
        workspace_json.ok() ? workspace_json.value() : std::string{});

    writer.write("governance_health", static_cast<i64>(snapshot_value.governance_health));
    writer.write(
        "governance_health_name",
        std::string(device_backend_governance_health_name(snapshot_value.governance_health)));
    writer.write("audit_count", snapshot_value.audit_count);
    writer.write("recovery_point_count", snapshot_value.recovery_point_count);
    writer.write("bridge_count", snapshot_value.bridge_count);
    writer.write("version_count", snapshot_value.version_count);
    writer.write("captured_at_ms", snapshot_value.captured_at_ms);
    writer.write("lifecycle_attached", snapshot_value.lifecycle_attached);

    writer.key("profiles");
    writer.begin_array();
    for (const auto& profile : snapshot_value.profiles) {
        write_profile_state(writer, profile);
    }
    writer.end_array();

    auto write_task_array =
        [&](std::string_view key, const std::vector<DeviceBackendBackgroundTask>& tasks) {
            writer.key(key);
            writer.begin_array();
            for (const auto& task : tasks) {
                write_background_task(writer, task);
            }
            writer.end_array();
        };
    write_task_array("pending_tasks", snapshot_value.pending_tasks);
    write_task_array("running_tasks", snapshot_value.running_tasks);
    write_task_array("completed_tasks", snapshot_value.completed_tasks);
    write_task_array("failed_tasks", snapshot_value.failed_tasks);
    write_task_array("cancelled_tasks", snapshot_value.cancelled_tasks);

    writer.end_object();
    return writer.to_string();
}

} // namespace hola::render
