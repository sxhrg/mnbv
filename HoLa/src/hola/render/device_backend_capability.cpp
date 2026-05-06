#include "hola/render/device_backend_capability.h"

#include <utility>

namespace hola::render {

namespace {

constexpr char kDeviceBackendCapabilityDomain[] = "render.device_backend.capability";

std::string normalize_actor(std::string actor) {
    return actor.empty() ? "system" : actor;
}

StableId resolve_governance_profile_id(
    const DeviceBackendDocumentSnapshot& snapshot,
    const std::optional<DeviceBackendSelection>& active_selection) {
    if (active_selection.has_value()) {
        return active_selection->profile_id;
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

StableId resolve_runtime_profile_id(
    const DeviceBackendDocumentSnapshot& snapshot,
    const StableId& requested_profile_id) {
    if (!requested_profile_id.is_nil()) {
        return requested_profile_id;
    }
    return resolve_governance_profile_id(
        snapshot,
        snapshot.workspace.active_selection);
}

std::string normalize_fact_prefix(std::string_view fact_prefix) {
    return fact_prefix.empty()
        ? std::string("render.device_backend")
        : std::string(fact_prefix);
}

} // namespace

Result<DeviceBackendProductionRuntime> DeviceBackendProductionRuntime::create(
    std::string document_name,
    DeviceBackendCapabilityConfig config,
    Config* project_config) {
    auto document = DeviceBackendDocument::create(document_name, project_config);
    if (!document.ok()) {
        return document.error();
    }

    DeviceBackendProductionRuntime runtime(document.value(), std::move(config));
    HOLA_TRY(runtime.apply_config("system", true));
    return std::move(runtime);
}

Result<DeviceBackendProductionRuntime>
DeviceBackendProductionRuntime::restore_from_workspace_entry(
    const core::SessionWorkspaceEntry& entry,
    DeviceBackendCapabilityConfig config,
    Config* project_config,
    bool prefer_recovery) {
    auto document = DeviceBackendProductionCoordinator::restore_from_workspace_entry(
        entry,
        prefer_recovery,
        project_config);
    if (!document.ok()) {
        return document.error();
    }

    DeviceBackendProductionRuntime runtime(document.value(), std::move(config));
    HOLA_TRY(runtime.apply_config("system", true));
    return std::move(runtime);
}

DeviceBackendProductionRuntime::DeviceBackendProductionRuntime(
    std::shared_ptr<DeviceBackendDocument> document,
    DeviceBackendCapabilityConfig config)
    : document_(std::move(document))
    , config_(std::move(config)) {
    if (document_) {
        document_->set_governance_rules(config_.governance);
        coordinator_ = std::make_unique<DeviceBackendProductionCoordinator>(
            document_,
            config_.lifecycle);
    }
}

DeviceBackendProductionCoordinator* DeviceBackendProductionRuntime::coordinator() {
    return coordinator_.get();
}

const DeviceBackendProductionCoordinator* DeviceBackendProductionRuntime::coordinator() const {
    return coordinator_.get();
}

void DeviceBackendProductionRuntime::attach_lifecycle(core::LifecycleKernel* lifecycle_value) {
    config_.lifecycle = lifecycle_value;
    if (coordinator_) {
        coordinator_->attach_lifecycle(lifecycle_value);
    }
}

core::LifecycleKernel* DeviceBackendProductionRuntime::lifecycle() const {
    return coordinator_ ? coordinator_->lifecycle() : config_.lifecycle;
}

Result<void> DeviceBackendProductionRuntime::reconfigure(
    DeviceBackendCapabilityConfig config,
    std::string actor) {
    config_ = std::move(config);
    return apply_config(normalize_actor(std::move(actor)), true);
}

Result<DeviceBackendProfile> DeviceBackendProductionRuntime::create_profile(
    std::string_view name,
    const DeviceBackendIntent& intent,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_document());

    auto created = document_->create_profile(name, intent, actor, summary);
    if (!created.ok()) {
        return created.error();
    }

    HOLA_TRY(ensure_profile_lifecycle(
        created.value().profile_id,
        config_.default_lifecycle_route,
        actor,
        summary.empty() ? "configured default lifecycle route" : summary));
    HOLA_TRY(sync_workspace(actor));
    return created.value();
}

Result<Scene3DDeviceBackendBinding> DeviceBackendProductionRuntime::bind_scene3d_profile(
    const DeviceBackendScene3DBindingRequest& request) {
    HOLA_TRY(ensure_document());

    node::ObjectLifecycleRoute route = resolve_lifecycle_route(request.route);
    if (route.is_bound()) {
        HOLA_TRY(route.validate());
    }

    auto binding = coordinator_->bind_scene3d_profile(
        request.name,
        request.settings,
        route,
        request.profile_id,
        request.scene_object_id,
        request.actor,
        request.summary,
        request.stage_update,
        request.background_batch,
        request.require_compute,
        request.project_id,
        request.timeline_id,
        request.history_id,
        request.delivery_id,
        request.bridge_key,
        request.source_route,
        request.target_route,
        sync_options(request.actor),
        request.time,
        request.execution_mode);
    if (!binding.ok()) {
        return binding.error();
    }
    return binding.value();
}

Result<DeviceBackendSelection> DeviceBackendProductionRuntime::preview_profile(
    const StableId& profile_id,
    bool use_draft,
    bool validate,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_document());
    return coordinator_->preview_profile(
        profile_id,
        use_draft,
        validate,
        actor,
        summary,
        sync_options(actor));
}

Result<DeviceBackendSelection> DeviceBackendProductionRuntime::activate_profile(
    const StableId& profile_id,
    bool use_draft,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_document());
    return coordinator_->activate_profile(
        profile_id,
        use_draft,
        actor,
        summary,
        sync_options(actor));
}

Result<DeviceBackendDiagnostics> DeviceBackendProductionRuntime::diagnose_profile(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_document());
    return coordinator_->diagnose_profile(
        profile_id,
        deep_probe,
        actor,
        summary,
        sync_options(actor));
}

Result<DeviceBackendRecoveryPlan> DeviceBackendProductionRuntime::plan_profile_recovery(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_document());
    return coordinator_->plan_profile_recovery(
        profile_id,
        deep_probe,
        actor,
        summary,
        sync_options(actor));
}

Result<DeviceBackendSelection> DeviceBackendProductionRuntime::recover_profile(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_document());
    return coordinator_->recover_profile(
        profile_id,
        actor,
        summary,
        sync_options(actor));
}

Result<DeviceBackendTaskId> DeviceBackendProductionRuntime::enqueue_diagnostics(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendDiagnostics> sink) {
    HOLA_TRY(ensure_document());
    return coordinator_->enqueue_diagnostics(
        profile_id,
        deep_probe,
        actor,
        summary,
        std::move(sink),
        sync_options(actor));
}

Result<DeviceBackendTaskId> DeviceBackendProductionRuntime::enqueue_recovery(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendSelection> sink) {
    HOLA_TRY(ensure_document());
    return coordinator_->enqueue_recovery(
        profile_id,
        actor,
        summary,
        std::move(sink),
        sync_options(actor));
}

Result<DeviceBackendTaskId> DeviceBackendProductionRuntime::enqueue_batch(
    const DeviceBackendBatchRequest& request,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendBatchRecord> sink) {
    HOLA_TRY(ensure_document());
    return coordinator_->enqueue_batch(
        request,
        actor,
        summary,
        std::move(sink),
        sync_options(actor));
}

Result<void> DeviceBackendProductionRuntime::process_background_tasks(CancelTokenPtr cancel) {
    HOLA_TRY(ensure_document());
    return coordinator_->process_background_tasks(std::move(cancel), sync_options({}));
}

std::optional<DeviceBackendBatchRecord> DeviceBackendProductionRuntime::batch_record(
    const StableId& batch_id) const {
    if (!coordinator_) {
        return {};
    }
    return coordinator_->batch_record(batch_id);
}

std::optional<DeviceBackendBackgroundTask> DeviceBackendProductionRuntime::background_task(
    const DeviceBackendTaskId& task_id) const {
    if (!coordinator_) {
        return {};
    }
    return coordinator_->background_task(task_id);
}

Result<DeviceBackendWorkspaceEntry> DeviceBackendProductionRuntime::workspace_entry() const {
    HOLA_TRY(ensure_document());
    DeviceBackendSessionBridge session_bridge(document_, lifecycle());
    return session_bridge.describe_workspace(workspace_options({}));
}

Result<DeviceBackendWorkspaceDescriptor> DeviceBackendProductionRuntime::workspace_descriptor() const {
    auto workspace = workspace_entry();
    if (!workspace.ok()) {
        return workspace.error();
    }
    return workspace.value().descriptor;
}

Result<DeviceBackendProductionSnapshot> DeviceBackendProductionRuntime::production_snapshot() const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->snapshot(sync_options({}));
}

Result<DeviceBackendRuntimeActivation> DeviceBackendProductionRuntime::runtime_activation(
    const StableId& profile_id) const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->runtime_activation(profile_id);
}

Result<std::unique_ptr<GpuDevice>> DeviceBackendProductionRuntime::create_profile_device(
    const StableId& profile_id) const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->create_profile_device(profile_id);
}

Result<std::unique_ptr<GpuDevice>> DeviceBackendProductionRuntime::create_active_device() const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->create_active_device();
}

Result<DeviceBackendGovernanceReport> DeviceBackendProductionRuntime::governance_report(
    const StableId& profile_id,
    bool refresh_diagnostics,
    bool deep_probe) const {
    HOLA_TRY(ensure_document());

    const auto snapshot = document_->snapshot();
    const StableId resolved_profile_id =
        resolve_runtime_profile_id(snapshot, profile_id);
    if (resolved_profile_id.is_nil()) {
        return Status::not_found(
            "Device backend profile is unavailable for governance reporting",
            kDeviceBackendCapabilityDomain);
    }

    return document_->governance_report(
        resolved_profile_id,
        refresh_diagnostics,
        deep_probe);
}

Result<void> DeviceBackendProductionRuntime::sync_session_facts(
    std::string_view fact_prefix) const {
    auto workspace = workspace_entry();
    if (!workspace.ok()) {
        return workspace.error();
    }

    DeviceBackendSessionBridge session_bridge(document_, lifecycle());
    return session_bridge.sync_session_facts(
        workspace.value(),
        normalize_fact_prefix(fact_prefix));
}

Result<void> DeviceBackendProductionRuntime::sync_workspace_entry(
    bool update_session_facts,
    std::string_view fact_prefix) const {
    auto workspace = workspace_entry();
    if (!workspace.ok()) {
        return workspace.error();
    }

    DeviceBackendSessionBridge session_bridge(document_, lifecycle());
    return session_bridge.sync_workspace_entry(
        workspace.value(),
        update_session_facts,
        normalize_fact_prefix(fact_prefix));
}

Result<void> DeviceBackendProductionRuntime::remove_workspace_entry(
    std::string_view binding_key) {
    HOLA_TRY(ensure_document());
    DeviceBackendSessionBridge session_bridge(document_, lifecycle());
    return session_bridge.remove_workspace_entry(binding_key);
}

Result<void> DeviceBackendProductionRuntime::export_audit_log(std::string_view path) const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->export_audit_log(path);
}

Result<void> DeviceBackendProductionRuntime::export_recovery_log(std::string_view path) const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->export_recovery_log(path);
}

Result<void> DeviceBackendProductionRuntime::export_snapshot(std::string_view path) const {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->export_snapshot(path, sync_options({}));
}

Result<void> DeviceBackendProductionRuntime::persist_workspace(std::string_view actor) const {
    HOLA_TRY(ensure_document());
    return DeviceBackendWorkspaceBridge::persist_workspace(
        *document_,
        workspace_options(actor));
}

Result<void> DeviceBackendProductionRuntime::sync_workspace(std::string_view actor) {
    HOLA_TRY(ensure_document());
    if (!coordinator_) {
        return Status::failed_precondition(
            "Device backend production coordinator is unavailable",
            kDeviceBackendCapabilityDomain);
    }
    return coordinator_->sync_workspace(sync_options(actor));
}

Result<DeviceBackendCapabilitySnapshot> DeviceBackendProductionRuntime::capture_state(
    bool include_active_governance) const {
    HOLA_TRY(ensure_document());

    DeviceBackendCapabilitySnapshot state;
    state.document_id = document_->id();
    state.workspace_id = document_->workspace_id();
    state.lifecycle_attached = lifecycle() != nullptr;
    state.default_lifecycle_bound =
        config_.default_lifecycle_route.is_bound()
        && config_.default_lifecycle_route.validate().ok();

    const auto document_snapshot = document_->snapshot();
    state.active_selection = document_snapshot.workspace.active_selection;
    state.audit_count = static_cast<i64>(document_snapshot.audit_log.size());
    state.recovery_point_count = static_cast<i64>(document_snapshot.recovery_points.size());
    state.bridge_count = static_cast<i64>(document_snapshot.bridge_records.size());
    state.version_count = static_cast<i64>(document_snapshot.version_records.size());

    auto workspace = workspace_entry();
    if (!workspace.ok()) {
        return workspace.error();
    }
    state.workspace_entry = workspace.value();
    state.workspace = workspace.value().descriptor;

    auto production = production_snapshot();
    if (!production.ok()) {
        return production.error();
    }
    state.production = production.value();

    const StableId governance_profile_id = resolve_governance_profile_id(
        document_snapshot,
        state.active_selection);
    if (!governance_profile_id.is_nil()) {
        auto runtime = runtime_activation(governance_profile_id);
        if (!runtime.ok()) {
            return runtime.error();
        }
        state.active_runtime_activation = runtime.value();
    }
    if (include_active_governance && !governance_profile_id.is_nil()) {
        auto governance = governance_report(
            governance_profile_id,
            false,
            false);
        if (!governance.ok()) {
            return governance.error();
        }
        state.active_governance = governance.value();
    }

    return state;
}

Result<void> DeviceBackendProductionRuntime::ensure_document() const {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend production runtime is detached from a document",
            kDeviceBackendCapabilityDomain);
    }
    return {};
}

Result<void> DeviceBackendProductionRuntime::apply_config(
    std::string actor,
    bool sync_workspace_value) {
    HOLA_TRY(ensure_document());
    actor = normalize_actor(std::move(actor));

    if (config_.default_lifecycle_route.is_bound()) {
        HOLA_TRY(config_.default_lifecycle_route.validate());
    }

    document_->set_governance_rules(config_.governance);

    if (!coordinator_) {
        coordinator_ = std::make_unique<DeviceBackendProductionCoordinator>(
            document_,
            config_.lifecycle);
    } else {
        coordinator_->attach_lifecycle(config_.lifecycle);
    }

    if (config_.default_lifecycle_route.is_bound()) {
        for (const auto& profile : document_->profiles()) {
            const auto existing_route = document_->lifecycle_route(profile.profile_id);
            const bool has_valid_route =
                existing_route.has_value()
                && existing_route->is_bound()
                && existing_route->validate().ok();
            if (has_valid_route) {
                continue;
            }

            HOLA_TRY(document_->attach_lifecycle_route(
                profile.profile_id,
                config_.default_lifecycle_route,
                actor,
                "configured default device backend lifecycle route"));
        }
    }

    if (sync_workspace_value) {
        return sync_workspace(actor);
    }
    return {};
}

Result<void> DeviceBackendProductionRuntime::ensure_profile_lifecycle(
    const StableId& profile_id,
    const node::ObjectLifecycleRoute& route,
    std::string_view actor,
    std::string_view summary) {
    if (!route.is_bound()) {
        return {};
    }
    HOLA_TRY(route.validate());

    const auto existing_route = document_->lifecycle_route(profile_id);
    if (existing_route.has_value()
        && existing_route->is_bound()
        && existing_route->validate().ok()) {
        return {};
    }

    return document_->attach_lifecycle_route(
        profile_id,
        route,
        actor,
        summary);
}

DeviceBackendWorkspaceBindingOptions DeviceBackendProductionRuntime::workspace_options(
    std::string_view actor) const {
    DeviceBackendWorkspaceBindingOptions options = config_.workspace;
    options.actor = normalize_actor(
        actor.empty() ? options.actor : std::string(actor));
    return options;
}

DeviceBackendProductionSyncOptions DeviceBackendProductionRuntime::sync_options(
    std::string_view actor) const {
    DeviceBackendProductionSyncOptions options;
    options.workspace = workspace_options(actor);
    return options;
}

node::ObjectLifecycleRoute DeviceBackendProductionRuntime::resolve_lifecycle_route(
    const node::ObjectLifecycleRoute& route) const {
    return route.is_bound() ? route : config_.default_lifecycle_route;
}

} // namespace hola::render
