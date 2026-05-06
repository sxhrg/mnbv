#include "hola/render/device_backend_document.h"

#include "hola/core/object_registry.h"
#include "hola/node/object_model.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>

namespace hola::render {

namespace {

constexpr std::string_view kDomain = "render.device_backend.document";

enum class RecoverySelectionAuditState : i32 {
    Missing = 0,
    Hit = 1,
    Mismatch = 2,
};

i64 now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string normalize_actor(std::string_view actor) {
    return actor.empty() ? "system" : std::string(actor);
}

std::string normalize_summary(std::string_view summary, std::string_view fallback) {
    return summary.empty() ? std::string(fallback) : std::string(summary);
}

const char* gpu_backend_audit_name(GpuBackend backend) {
    switch (backend) {
        case GpuBackend::None: return "CPU";
        case GpuBackend::Vulkan: return "Vulkan";
        case GpuBackend::D3D12: return "D3D12";
        case GpuBackend::Metal: return "Metal";
    }
    return "Unknown";
}

const char* recovery_selection_audit_state_name(RecoverySelectionAuditState state) {
    switch (state) {
        case RecoverySelectionAuditState::Missing: return "missing";
        case RecoverySelectionAuditState::Hit: return "hit";
        case RecoverySelectionAuditState::Mismatch: return "mismatch";
    }
    return "unknown";
}

bool selection_matches_snapshot(
    const DeviceBackendSelection& snapshot,
    const DeviceBackendSelection& observed) {
    return snapshot.profile_id == observed.profile_id
        && snapshot.backend == observed.backend
        && snapshot.device_name == observed.device_name
        && snapshot.device_vram_bytes == observed.device_vram_bytes
        && snapshot.degraded == observed.degraded
        && snapshot.validated == observed.validated;
}

std::optional<DeviceBackendSelection> selection_for_profile(
    std::optional<DeviceBackendSelection> selection,
    const StableId& profile_id) {
    if (!selection.has_value() || selection->profile_id != profile_id) {
        return std::nullopt;
    }
    return selection;
}

RecoverySelectionAuditState classify_recovery_selection_audit_state(
    const std::optional<DeviceBackendSelection>& snapshot,
    const std::optional<DeviceBackendSelection>& observed) {
    if (!snapshot.has_value() || !observed.has_value()) {
        return RecoverySelectionAuditState::Missing;
    }
    return selection_matches_snapshot(*snapshot, *observed)
        ? RecoverySelectionAuditState::Hit
        : RecoverySelectionAuditState::Mismatch;
}

void append_recovery_audit_fact(
    std::string& detail,
    std::string_view key,
    std::string_view value) {
    if (!detail.empty()) {
        detail += ' ';
    }
    detail += key;
    detail += '=';
    detail += value;
}

void append_recovery_selection_identity(
    std::string& detail,
    std::string_view prefix,
    const DeviceBackendSelection& selection) {
    append_recovery_audit_fact(
        detail,
        std::string(prefix) + "_backend",
        gpu_backend_audit_name(selection.backend));
    append_recovery_audit_fact(
        detail,
        std::string(prefix) + "_device_name",
        "'" + selection.device_name + "'");
    append_recovery_audit_fact(
        detail,
        std::string(prefix) + "_degraded",
        selection.degraded ? "true" : "false");
    append_recovery_audit_fact(
        detail,
        std::string(prefix) + "_validated",
        selection.validated ? "true" : "false");
}

std::string make_recovery_selection_audit_detail(
    const std::optional<DeviceBackendSelection>& selection_snapshot,
    const DeviceBackendSelection& restored_selection,
    const std::optional<DeviceBackendSelection>& current_selection) {
    const std::optional<DeviceBackendSelection> restored_selection_view{restored_selection};
    const auto restored_state = classify_recovery_selection_audit_state(
        selection_snapshot,
        restored_selection_view);
    const auto current_state = classify_recovery_selection_audit_state(
        selection_snapshot,
        current_selection);

    std::string detail;
    append_recovery_audit_fact(
        detail,
        "selection_snapshot_restored",
        recovery_selection_audit_state_name(restored_state));
    append_recovery_audit_fact(
        detail,
        "selection_snapshot_current",
        recovery_selection_audit_state_name(current_state));
    append_recovery_audit_fact(
        detail,
        "selection_snapshot_governance",
        restored_state == RecoverySelectionAuditState::Hit
                && current_state == RecoverySelectionAuditState::Hit
            ? "consistent"
            : "degraded");

    if (selection_snapshot.has_value()) {
        append_recovery_selection_identity(
            detail,
            "selection_snapshot",
            *selection_snapshot);
    }
    append_recovery_selection_identity(
        detail,
        "restored_selection",
        restored_selection);
    if (current_selection.has_value()) {
        append_recovery_selection_identity(
            detail,
            "current_selection",
            *current_selection);
    }
    return detail;
}

} // namespace

const char* device_backend_version_state_name(DeviceBackendVersionState state) {
    switch (state) {
        case DeviceBackendVersionState::Draft: return "draft";
        case DeviceBackendVersionState::Active: return "active";
        case DeviceBackendVersionState::Archived: return "archived";
    }
    return "unknown";
}

const char* device_backend_audit_action_name(DeviceBackendAuditAction action) {
    switch (action) {
        case DeviceBackendAuditAction::DocumentCreated: return "document_created";
        case DeviceBackendAuditAction::ProfileCreated: return "profile_created";
        case DeviceBackendAuditAction::ProfileUpserted: return "profile_upserted";
        case DeviceBackendAuditAction::ProfileErased: return "profile_erased";
        case DeviceBackendAuditAction::DraftStaged: return "draft_staged";
        case DeviceBackendAuditAction::DraftDiscarded: return "draft_discarded";
        case DeviceBackendAuditAction::ProfilePreviewed: return "profile_previewed";
        case DeviceBackendAuditAction::ProfileActivated: return "profile_activated";
        case DeviceBackendAuditAction::LifecycleAttached: return "lifecycle_attached";
        case DeviceBackendAuditAction::BridgeAttached: return "bridge_attached";
        case DeviceBackendAuditAction::DiagnosticsCaptured: return "diagnostics_captured";
        case DeviceBackendAuditAction::RecoveryPlanned: return "recovery_planned";
        case DeviceBackendAuditAction::RecoveryCheckpointCreated: return "recovery_checkpoint_created";
        case DeviceBackendAuditAction::RecoveryApplied: return "recovery_applied";
        case DeviceBackendAuditAction::BackgroundTaskQueued: return "background_task_queued";
        case DeviceBackendAuditAction::BackgroundTaskStarted: return "background_task_started";
        case DeviceBackendAuditAction::BackgroundTaskCompleted: return "background_task_completed";
        case DeviceBackendAuditAction::BackgroundTaskFailed: return "background_task_failed";
        case DeviceBackendAuditAction::BatchQueued: return "batch_queued";
        case DeviceBackendAuditAction::LifecycleDetached: return "lifecycle_detached";
        case DeviceBackendAuditAction::BridgeErased: return "bridge_erased";
        case DeviceBackendAuditAction::BackgroundTaskCancelled: return "background_task_cancelled";
    }
    return "unknown";
}

const char* device_backend_recovery_reason_name(DeviceBackendRecoveryReason reason) {
    switch (reason) {
        case DeviceBackendRecoveryReason::OperatorCheckpoint: return "operator_checkpoint";
        case DeviceBackendRecoveryReason::BeforeActivation: return "before_activation";
        case DeviceBackendRecoveryReason::DiagnosticsFailure: return "diagnostics_failure";
        case DeviceBackendRecoveryReason::RuntimeFailure: return "runtime_failure";
        case DeviceBackendRecoveryReason::BatchPromotion: return "batch_promotion";
    }
    return "unknown";
}

const char* device_backend_task_kind_name(DeviceBackendTaskKind kind) {
    switch (kind) {
        case DeviceBackendTaskKind::Diagnostics: return "diagnostics";
        case DeviceBackendTaskKind::Recovery: return "recovery";
        case DeviceBackendTaskKind::Batch: return "batch";
    }
    return "unknown";
}

const char* device_backend_task_state_name(DeviceBackendTaskState state) {
    switch (state) {
        case DeviceBackendTaskState::Pending: return "pending";
        case DeviceBackendTaskState::Running: return "running";
        case DeviceBackendTaskState::Completed: return "completed";
        case DeviceBackendTaskState::Failed: return "failed";
        case DeviceBackendTaskState::Cancelled: return "cancelled";
    }
    return "unknown";
}

const char* device_backend_governance_health_name(DeviceBackendGovernanceHealth health) {
    switch (health) {
        case DeviceBackendGovernanceHealth::Unknown: return "unknown";
        case DeviceBackendGovernanceHealth::Nominal: return "nominal";
        case DeviceBackendGovernanceHealth::AttentionNeeded: return "attention_needed";
        case DeviceBackendGovernanceHealth::Blocked: return "blocked";
    }
    return "unknown";
}

Result<std::shared_ptr<DeviceBackendDocument>> DeviceBackendDocument::create(
    std::string_view name,
    Config* project_config) {
    auto workspace = DeviceBackendWorkspace::create(
        name.empty() ? "Device Backend Workspace" : std::string(name) + " Workspace",
        project_config);
    if (!workspace.ok()) {
        return workspace.error();
    }

    auto document = std::shared_ptr<DeviceBackendDocument>(
        new DeviceBackendDocument(
            name.empty() ? "Device Backend" : std::string(name),
            workspace.value()));
    ObjectRegistry::instance().register_object(document->id().raw(), document);
    document->append_audit(
        {},
        {},
        DeviceBackendAuditAction::DocumentCreated,
        "system",
        "device backend document created");
    return document;
}

SemanticVersion DeviceBackendDocument::document_schema_version() {
    return SemanticVersion{1, 1, 0};
}

DeviceBackendDocument::DeviceBackendDocument(
    std::string name,
    std::shared_ptr<DeviceBackendWorkspace> workspace)
    : schema_version_(document_schema_version())
    , name_(std::move(name))
    , workspace_(std::move(workspace)) {
    governance_rules_.schema_version = schema_version_;
}

StableId DeviceBackendDocument::workspace_id() const {
    return workspace_ ? workspace_->workspace_id() : StableId{};
}

Result<void> DeviceBackendDocument::ensure_profile_exists(const StableId& profile_id) const {
    if (profile_id.is_nil()) {
        return Status::invalid_argument("Device backend profile id cannot be nil", std::string(kDomain));
    }
    if (!workspace_ || !workspace_->profile(profile_id).has_value()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }
    return {};
}

std::optional<DeviceBackendProfile> DeviceBackendDocument::profile(const StableId& profile_id) const {
    return workspace_ ? workspace_->profile(profile_id) : std::nullopt;
}

std::vector<DeviceBackendProfile> DeviceBackendDocument::profiles() const {
    return workspace_ ? workspace_->profiles() : std::vector<DeviceBackendProfile>{};
}

Result<DeviceBackendProfile> DeviceBackendDocument::create_profile(
    std::string_view name,
    const DeviceBackendIntent& intent,
    std::string_view actor,
    std::string_view description) {
    if (!workspace_) {
        return Status::failed_precondition("Device backend workspace is unavailable", std::string(kDomain));
    }

    auto created = workspace_->create_profile(name, intent, description);
    if (!created.ok()) {
        return created.error();
    }

    auto committed = commit_version(
        created.value(),
        DeviceBackendVersionState::Draft,
        actor,
        description.empty() ? "created device backend profile" : description);
    if (!committed.ok()) {
        return committed.error();
    }

    append_audit(
        created.value().profile_id,
        committed.value().id,
        DeviceBackendAuditAction::ProfileCreated,
        normalize_actor(actor),
        normalize_summary(description, "device backend profile created"));
    return created.value();
}

Result<void> DeviceBackendDocument::upsert_profile(
    const DeviceBackendProfile& profile,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile.profile_id));
    HOLA_TRY(workspace_->upsert_profile(profile));

    const auto stored = workspace_->profile(profile.profile_id);
    if (!stored.has_value()) {
        return Status::internal("Updated device backend profile disappeared", std::string(kDomain));
    }

    auto committed = commit_version(
        *stored,
        DeviceBackendVersionState::Draft,
        actor,
        normalize_summary(summary, "updated device backend profile"));
    if (!committed.ok()) {
        return committed.error();
    }

    append_audit(
        profile.profile_id,
        committed.value().id,
        DeviceBackendAuditAction::ProfileUpserted,
        normalize_actor(actor),
        normalize_summary(summary, "device backend profile updated"));
    return {};
}

Result<void> DeviceBackendDocument::erase_profile(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    HOLA_TRY(workspace_->erase_profile(profile_id));

    std::lock_guard<std::mutex> lock(mutex_);
    const auto erased_version_id = current_audit_anchor_version_id_locked(profile_id);
    lifecycle_routes_.erase(profile_id);
    bridge_records_.erase(profile_id);
    version_records_.erase(profile_id);
    active_versions_.erase(profile_id);
    recovery_points_.erase(profile_id);
    append_audit(
        profile_id,
        erased_version_id,
        DeviceBackendAuditAction::ProfileErased,
        normalize_actor(actor),
        normalize_summary(summary, "device backend profile erased"));
    return {};
}

Result<DeviceBackendDraft> DeviceBackendDocument::stage_profile_update(
    const StableId& profile_id,
    const DeviceBackendIntent& intent,
    std::string_view reason,
    std::string_view actor) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    auto staged = workspace_->stage_profile_update(profile_id, intent, reason);
    if (!staged.ok()) {
        return staged.error();
    }

    append_audit(
        profile_id,
        current_audit_anchor_version_id(profile_id),
        DeviceBackendAuditAction::DraftStaged,
        normalize_actor(actor),
        normalize_summary(reason, "device backend draft staged"));
    return staged.value();
}

Result<void> DeviceBackendDocument::discard_draft(
    const StableId& profile_id,
    std::string_view actor) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    HOLA_TRY(workspace_->discard_draft(profile_id));
    append_audit(
        profile_id,
        current_audit_anchor_version_id(profile_id),
        DeviceBackendAuditAction::DraftDiscarded,
        normalize_actor(actor),
        "device backend draft discarded");
    return {};
}

std::optional<DeviceBackendDraft> DeviceBackendDocument::draft(const StableId& profile_id) const {
    return workspace_ ? workspace_->draft(profile_id) : std::nullopt;
}

Result<DeviceBackendSelection> DeviceBackendDocument::preview_profile(
    const StableId& profile_id,
    bool use_draft,
    bool validate,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));

    DeviceBackendIntent intent;
    if (use_draft) {
        const auto staged = draft(profile_id);
        if (!staged.has_value()) {
            return Status::not_found("Device backend draft not found", std::string(kDomain));
        }
        intent = staged->staged_profile.intent;
    } else {
        intent = profile(profile_id)->intent;
    }

    auto selection = workspace_->select_backend(intent, profile_id, validate);
    if (!selection.ok()) {
        return selection.error();
    }

    append_audit(
        profile_id,
        current_audit_anchor_version_id(profile_id),
        DeviceBackendAuditAction::ProfilePreviewed,
        normalize_actor(actor),
        normalize_summary(summary, "device backend profile previewed"),
        selection.value().rationale);
    return selection.value();
}

Result<DeviceBackendSelection> DeviceBackendDocument::activate_profile(
    const StableId& profile_id,
    bool use_draft,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    if (governance_rules_.require_recovery_points_for_activation) {
        (void)create_recovery_point(
            profile_id,
            DeviceBackendRecoveryReason::BeforeActivation,
            actor,
            "automatic activation checkpoint");
    }

    Result<DeviceBackendSelection> activated = use_draft
        ? workspace_->apply_draft(profile_id)
        : workspace_->apply_profile(profile_id);
    if (!activated.ok()) {
        return activated.error();
    }

    const auto stored = profile(profile_id);
    if (!stored.has_value()) {
        return Status::internal("Activated device backend profile disappeared", std::string(kDomain));
    }

    auto committed = commit_version(
        *stored,
        DeviceBackendVersionState::Active,
        actor,
        normalize_summary(summary, "activated device backend profile"));
    if (!committed.ok()) {
        return committed.error();
    }

    append_audit(
        profile_id,
        committed.value().id,
        DeviceBackendAuditAction::ProfileActivated,
        normalize_actor(actor),
        normalize_summary(summary, "device backend profile activated"),
        activated.value().rationale);
    return activated.value();
}

Result<DeviceBackendDiagnostics> DeviceBackendDocument::diagnose_profile(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    auto diagnostics = workspace_->diagnose(profile_id, deep_probe);
    if (!diagnostics.ok()) {
        return diagnostics.error();
    }
    append_audit(
        profile_id,
        current_audit_anchor_version_id(profile_id),
        DeviceBackendAuditAction::DiagnosticsCaptured,
        normalize_actor(actor),
        normalize_summary(summary, "device backend diagnostics captured"));
    return diagnostics.value();
}

Result<DeviceBackendRecoveryPlan> DeviceBackendDocument::plan_profile_recovery(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));

    auto diagnostics = workspace_->last_diagnostics(profile_id);
    if (!diagnostics.has_value()) {
        auto captured = diagnose_profile(profile_id, deep_probe, actor, "recovery planning diagnostics");
        if (!captured.ok()) {
            return captured.error();
        }
        diagnostics = captured.value();
    }

    auto plan = workspace_->plan_recovery(*diagnostics);
    if (!plan.ok()) {
        return plan.error();
    }

    append_audit(
        profile_id,
        current_audit_anchor_version_id(profile_id),
        DeviceBackendAuditAction::RecoveryPlanned,
        normalize_actor(actor),
        normalize_summary(summary, "device backend recovery planned"),
        plan.value().message);
    return plan.value();
}

Result<DeviceBackendSelection> DeviceBackendDocument::recover_profile(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    (void)create_recovery_point(
        profile_id,
        DeviceBackendRecoveryReason::RuntimeFailure,
        actor,
        "automatic recovery checkpoint");

    auto recovered = workspace_->recover(profile_id);
    if (!recovered.ok()) {
        return recovered.error();
    }

    auto applied_version_id = [&]() {
        if (const auto stored = profile(profile_id); stored.has_value()) {
            auto committed = commit_version(
                *stored,
                DeviceBackendVersionState::Active,
                actor,
                normalize_summary(summary, "recovered device backend profile"));
            if (committed.ok()) {
                return committed.value().id;
            }
        }

        if (const auto active = active_version(profile_id); active.has_value()) {
            return active->id;
        }
        return DeviceBackendVersionId{};
    }();

    append_audit(
        profile_id,
        applied_version_id,
        DeviceBackendAuditAction::RecoveryApplied,
        normalize_actor(actor),
        normalize_summary(summary, "device backend recovery applied"),
        recovered.value().rationale);
    return recovered.value();
}

Result<void> DeviceBackendDocument::attach_lifecycle_route(
    const StableId& profile_id,
    const node::ObjectLifecycleRoute& route,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    if (route.is_bound()) {
        HOLA_TRY(route.validate());
    }

    std::lock_guard<std::mutex> lock(mutex_);
    lifecycle_routes_[profile_id] = route;
    sync_latest_version_metadata_locked(profile_id);
    append_audit(
        profile_id,
        current_audit_anchor_version_id_locked(profile_id),
        DeviceBackendAuditAction::LifecycleAttached,
        normalize_actor(actor),
        normalize_summary(summary, "device backend lifecycle route attached"));
    return {};
}

Result<void> DeviceBackendDocument::detach_lifecycle_route(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));

    std::lock_guard<std::mutex> lock(mutex_);
    lifecycle_routes_.erase(profile_id);
    sync_latest_version_metadata_locked(profile_id);
    append_audit(
        profile_id,
        current_audit_anchor_version_id_locked(profile_id),
        DeviceBackendAuditAction::LifecycleDetached,
        normalize_actor(actor),
        normalize_summary(summary, "device backend lifecycle route detached"));
    return {};
}

std::optional<node::ObjectLifecycleRoute> DeviceBackendDocument::lifecycle_route(
    const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = lifecycle_routes_.find(profile_id);
    if (it == lifecycle_routes_.end()) {
        return std::nullopt;
    }
    return it->second;
}

Result<void> DeviceBackendDocument::attach_bridge(
    const StableId& profile_id,
    DeviceBackendBridgeRecord bridge,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    bridge.profile_id = profile_id;

    std::lock_guard<std::mutex> lock(mutex_);
    auto& bridges = bridge_records_[profile_id];
    if (!bridge.bridge_key.empty()) {
        bridges.erase(
            std::remove_if(
                bridges.begin(),
                bridges.end(),
                [&](const DeviceBackendBridgeRecord& existing) {
                    return existing.bridge_key == bridge.bridge_key;
                }),
            bridges.end());
    }
    bridges.push_back(bridge);
    sync_latest_version_metadata_locked(profile_id);
    append_audit(
        profile_id,
        current_audit_anchor_version_id_locked(profile_id),
        DeviceBackendAuditAction::BridgeAttached,
        normalize_actor(actor),
        normalize_summary(summary, "device backend bridge attached"));
    on_bridge_attached.emit(bridge);
    return {};
}

Result<void> DeviceBackendDocument::erase_bridge(
    const StableId& profile_id,
    std::string_view bridge_key,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = bridge_records_.find(profile_id);
    if (it == bridge_records_.end()) {
        return Status::not_found("Device backend bridge not found", std::string(kDomain));
    }

    const auto before = it->second.size();
    it->second.erase(
        std::remove_if(
            it->second.begin(),
            it->second.end(),
            [&](const DeviceBackendBridgeRecord& bridge) {
                return bridge.bridge_key == bridge_key;
            }),
        it->second.end());
    if (it->second.size() == before) {
        return Status::not_found("Device backend bridge not found", std::string(kDomain));
    }

    sync_latest_version_metadata_locked(profile_id);
    append_audit(
        profile_id,
        current_audit_anchor_version_id_locked(profile_id),
        DeviceBackendAuditAction::BridgeErased,
        normalize_actor(actor),
        normalize_summary(summary, "device backend bridge erased"));
    return {};
}

std::vector<DeviceBackendBridgeRecord> DeviceBackendDocument::bridges(const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return bridges_locked(profile_id);
}

std::vector<DeviceBackendVersionRecord> DeviceBackendDocument::versions(const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = version_records_.find(profile_id);
    if (it == version_records_.end()) {
        return {};
    }
    return it->second;
}

std::optional<DeviceBackendVersionRecord> DeviceBackendDocument::active_version(
    const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto active_it = active_versions_.find(profile_id);
    if (active_it == active_versions_.end()) {
        return std::nullopt;
    }
    const auto* version = find_version_locked(profile_id, active_it->second);
    if (!version) {
        return std::nullopt;
    }
    return *version;
}

Result<DeviceBackendRecoverySnapshot> DeviceBackendDocument::create_recovery_point(
    const StableId& profile_id,
    DeviceBackendRecoveryReason reason,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    return create_recovery_point_impl(
        profile_id,
        reason,
        actor,
        summary,
        workspace_->last_diagnostics(profile_id),
        workspace_->last_recovery_plan(profile_id));
}

std::vector<DeviceBackendRecoverySnapshot> DeviceBackendDocument::recovery_points(
    const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = recovery_points_.find(profile_id);
    if (it == recovery_points_.end()) {
        return {};
    }
    return it->second;
}

Result<DeviceBackendSelection> DeviceBackendDocument::restore_recovery_point(
    const StableId& profile_id,
    DeviceBackendRecoveryId recovery_id,
    std::string_view actor,
    std::string_view summary) {
    HOLA_TRY(ensure_profile_exists(profile_id));

    DeviceBackendRecoverySnapshot snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = recovery_points_.find(profile_id);
        if (it == recovery_points_.end()) {
            return Status::not_found("Device backend recovery point not found", std::string(kDomain));
        }
        const auto recovery_it = std::find_if(
            it->second.begin(),
            it->second.end(),
            [&](const DeviceBackendRecoverySnapshot& entry) {
                return entry.id == recovery_id;
            });
        if (recovery_it == it->second.end()) {
            return Status::not_found("Device backend recovery point not found", std::string(kDomain));
        }
        snapshot = *recovery_it;
    }

    HOLA_TRY(workspace_->upsert_profile(snapshot.profile_snapshot));
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lifecycle_routes_[profile_id] = snapshot.lifecycle_route;
        bridge_records_[profile_id] = snapshot.bridges;
    }

    auto selection = workspace_->apply_profile(profile_id);
    if (!selection.ok()) {
        return selection.error();
    }
    HOLA_TRY(workspace_->restore_profile_runtime_state(
        profile_id,
        snapshot.diagnostics_snapshot,
        snapshot.recovery_plan));
    const auto current_selection = selection_for_profile(
        workspace_->active_selection(),
        profile_id);

    auto applied_version_id = [&]() {
        if (const auto stored = profile(profile_id); stored.has_value()) {
            auto committed = commit_version(
                *stored,
                DeviceBackendVersionState::Active,
                actor,
                normalize_summary(summary, "restored device backend recovery point"));
            if (committed.ok()) {
                return committed.value().id;
            }
        }

        if (!snapshot.source_version_id.is_nil()) {
            return snapshot.source_version_id;
        }
        if (const auto active = active_version(profile_id); active.has_value()) {
            return active->id;
        }
        return DeviceBackendVersionId{};
    }();

    append_audit(
        profile_id,
        applied_version_id,
        DeviceBackendAuditAction::RecoveryApplied,
        normalize_actor(actor),
        normalize_summary(summary, "device backend recovery point restored"),
        make_recovery_selection_audit_detail(
            snapshot.selection_snapshot,
            selection.value(),
            current_selection));
    return selection.value();
}

std::vector<DeviceBackendBackgroundTask> DeviceBackendDocument::pending_tasks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<DeviceBackendBackgroundTask> result;
    result.reserve(pending_.size());
    for (const auto& task : pending_) {
        result.push_back(task.meta);
    }
    return result;
}

std::vector<DeviceBackendBackgroundTask> DeviceBackendDocument::running_tasks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_;
}

DeviceBackendDocumentSnapshot DeviceBackendDocument::snapshot() const {
    DeviceBackendDocumentSnapshot snapshot;
    snapshot.document_id = id_;
    snapshot.schema_version = schema_version_;
    snapshot.name = name_;
    snapshot.governance_rules = governance_rules_;
    snapshot.workspace = workspace_ ? workspace_->snapshot() : DeviceBackendWorkspaceSnapshot{};

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [profile_id, route] : lifecycle_routes_) {
        DeviceBackendLifecycleBinding binding;
        binding.profile_id = profile_id;
        binding.route = route;
        snapshot.lifecycle_bindings.push_back(std::move(binding));
    }
    for (const auto& [profile_id, bridges] : bridge_records_) {
        (void)profile_id;
        snapshot.bridge_records.insert(
            snapshot.bridge_records.end(),
            bridges.begin(),
            bridges.end());
    }
    for (const auto& [profile_id, versions] : version_records_) {
        (void)profile_id;
        snapshot.version_records.insert(
            snapshot.version_records.end(),
            versions.begin(),
            versions.end());
    }
    for (const auto& [profile_id, recoveries] : recovery_points_) {
        (void)profile_id;
        snapshot.recovery_points.insert(
            snapshot.recovery_points.end(),
            recoveries.begin(),
            recoveries.end());
    }
    snapshot.audit_log = audit_log_;
    snapshot.pending_tasks.reserve(pending_.size());
    for (const auto& task : pending_) {
        snapshot.pending_tasks.push_back(task.meta);
    }
    snapshot.running_tasks = running_;
    snapshot.completed_tasks = completed_;
    snapshot.failed_tasks = failed_;
    snapshot.cancelled_tasks = cancelled_;
    return snapshot;
}

Result<void> DeviceBackendDocument::restore_snapshot(
    const DeviceBackendDocumentSnapshot& snapshot,
    bool adopt_document_identity,
    bool adopt_workspace_identity) {
    const StableId old_id = id_.raw();
    if (adopt_document_identity && !snapshot.document_id.is_nil()) {
        id_ = snapshot.document_id;
    }
    schema_version_ = snapshot.schema_version;
    governance_rules_ = snapshot.governance_rules;
    governance_rules_.schema_version = schema_version_;
    name_ = snapshot.name.empty() ? name_ : snapshot.name;

    if (workspace_) {
        HOLA_TRY(workspace_->restore_snapshot(snapshot.workspace, adopt_workspace_identity));
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        lifecycle_routes_.clear();
        bridge_records_.clear();
        version_records_.clear();
        active_versions_.clear();
        recovery_points_.clear();
        audit_log_ = snapshot.audit_log;
        running_.clear();
        completed_ = snapshot.completed_tasks;
        failed_ = snapshot.failed_tasks;
        cancelled_ = snapshot.cancelled_tasks;
        pending_.clear();

        for (const auto& binding : snapshot.lifecycle_bindings) {
            lifecycle_routes_[binding.profile_id] = binding.route;
        }
        for (const auto& bridge : snapshot.bridge_records) {
            bridge_records_[bridge.profile_id].push_back(bridge);
        }
        for (const auto& version : snapshot.version_records) {
            version_records_[version.profile_id].push_back(version);
            if (version.state == DeviceBackendVersionState::Active) {
                active_versions_[version.profile_id] = version.id;
            }
        }
        for (const auto& recovery : snapshot.recovery_points) {
            recovery_points_[recovery.profile_id].push_back(recovery);
        }
        for (const auto& task : snapshot.pending_tasks) {
            auto pending = restore_pending_task(task);
            if (!pending.ok()) {
                return pending.error();
            }
            pending_.push_back(std::move(pending.value()));
        }
        for (const auto& task : snapshot.running_tasks) {
            auto pending = restore_pending_task(task);
            if (!pending.ok()) {
                return pending.error();
            }
            pending_.push_back(std::move(pending.value()));
        }
    }

    if (adopt_document_identity && old_id != id_.raw()) {
        ObjectRegistry::instance().unregister(old_id);
        ObjectRegistry::instance().register_object(id_.raw(), shared_from_this());
    }
    schedule_background_processing(
        snapshot.pending_tasks.size() + snapshot.running_tasks.size());
    return {};
}

Result<DeviceBackendTaskId> DeviceBackendDocument::enqueue_diagnostics_task(
    const StableId& profile_id,
    bool deep_probe,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendDiagnostics> sink) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    return enqueue_background_task(
        profile_id,
        DeviceBackendTaskKind::Diagnostics,
        "device backend diagnostics",
        normalize_actor(actor),
        normalize_summary(summary, "queued diagnostics"),
        deep_probe,
        [this, profile_id, deep_probe, sink](CancelTokenPtr) -> Result<void> {
            auto diagnostics = diagnose_profile(profile_id, deep_probe, "system", "background diagnostics");
            if (!diagnostics.ok()) {
                return diagnostics.error();
            }
            if (sink) {
                *sink = diagnostics.value();
            }
            return {};
        },
        std::nullopt,
        DeviceBackendAuditAction::BackgroundTaskQueued);
}

Result<DeviceBackendTaskId> DeviceBackendDocument::enqueue_recovery_task(
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendSelection> sink) {
    HOLA_TRY(ensure_profile_exists(profile_id));
    return enqueue_background_task(
        profile_id,
        DeviceBackendTaskKind::Recovery,
        "device backend recovery",
        normalize_actor(actor),
        normalize_summary(summary, "queued recovery"),
        true,
        [this, profile_id, sink](CancelTokenPtr) -> Result<void> {
            auto recovered = recover_profile(profile_id, "system", "background recovery");
            if (!recovered.ok()) {
                return recovered.error();
            }
            if (sink) {
                *sink = recovered.value();
            }
            return {};
        },
        std::nullopt,
        DeviceBackendAuditAction::BackgroundTaskQueued);
}

Result<DeviceBackendTaskId> DeviceBackendDocument::enqueue_batch_task(
    const DeviceBackendBatchRequest& request,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<DeviceBackendBatchRecord> sink) {
    auto batch_id = workspace_->submit_batch(request);
    if (!batch_id.ok()) {
        return batch_id.error();
    }
    const std::string normalized_actor = normalize_actor(actor);
    const std::string normalized_summary = normalize_summary(summary, "queued batch");
    return enqueue_background_task(
        request.profile_ids.empty() ? StableId{} : request.profile_ids.front(),
        DeviceBackendTaskKind::Batch,
        request.name.empty() ? "device backend batch" : request.name,
        normalized_actor,
        normalized_summary,
        true,
        [this,
         batch = batch_id.value(),
         sink,
         actor = normalized_actor,
         summary = normalized_summary](CancelTokenPtr cancel) -> Result<void> {
            auto executed = workspace_->wait_batch(
                batch,
                cancel,
                make_batch_execution_hooks(actor, summary));
            if (!executed.ok()) {
                return executed.error();
            }
            if (sink) {
                const auto record = workspace_->batch(batch);
                if (record.has_value()) {
                    *sink = *record;
                }
            }
            return {};
        },
        batch_id.value(),
        DeviceBackendAuditAction::BatchQueued);
}

Result<void> DeviceBackendDocument::process_next_background_task(CancelTokenPtr cancel) {
    PendingTask task;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (pending_.empty()) {
            return {};
        }
        task = std::move(pending_.front());
        pending_.pop_front();
        task.meta.state = DeviceBackendTaskState::Running;
        task.meta.started_at_ms = now_ms();
        running_.push_back(task.meta);
        append_audit(
            task.meta.profile_id,
            current_audit_anchor_version_id_locked(task.meta.profile_id),
            DeviceBackendAuditAction::BackgroundTaskStarted,
            task.meta.actor,
            task.meta.summary,
            task.meta.name);
    }
    on_background_task_updated.emit(task.meta);

    auto result = task.fn(std::move(cancel));
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_.erase(
            std::remove_if(
                running_.begin(),
                running_.end(),
                [&](const DeviceBackendBackgroundTask& running_task) {
                    return running_task.id == task.meta.id;
                }),
            running_.end());
        task.meta.finished_at_ms = now_ms();
        if (result.ok()) {
            task.meta.state = DeviceBackendTaskState::Completed;
            completed_.push_back(task.meta);
            append_audit(
                task.meta.profile_id,
                current_audit_anchor_version_id_locked(task.meta.profile_id),
                DeviceBackendAuditAction::BackgroundTaskCompleted,
                task.meta.actor,
                task.meta.summary,
                task.meta.name);
        } else if (result.error().code() == StatusCode::Cancelled) {
            task.meta.state = DeviceBackendTaskState::Cancelled;
            task.meta.last_error = result.error().message();
            cancelled_.push_back(task.meta);
            append_audit(
                task.meta.profile_id,
                current_audit_anchor_version_id_locked(task.meta.profile_id),
                DeviceBackendAuditAction::BackgroundTaskCancelled,
                task.meta.actor,
                task.meta.summary,
                task.meta.last_error);
        } else {
            task.meta.state = DeviceBackendTaskState::Failed;
            task.meta.last_error = result.error().message();
            failed_.push_back(task.meta);
            append_audit(
                task.meta.profile_id,
                current_audit_anchor_version_id_locked(task.meta.profile_id),
                DeviceBackendAuditAction::BackgroundTaskFailed,
                task.meta.actor,
                task.meta.summary,
                task.meta.last_error);
        }
    }
    on_background_task_updated.emit(task.meta);
    return result.ok() ? Result<void>{} : Result<void>{result.error()};
}

Result<void> DeviceBackendDocument::process_background_tasks(CancelTokenPtr cancel) {
    for (;;) {
        bool has_pending = false;
        bool has_running = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            has_pending = !pending_.empty();
            has_running = !running_.empty();
        }

        if (!has_pending && !has_running) {
            return {};
        }
        if (!has_pending) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled(
                    "Device backend background task processing cancelled",
                    std::string(kDomain));
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }

        auto result = process_next_background_task(cancel);
        if (!result.ok()) {
            return result.error();
        }
    }
}

i32 DeviceBackendDocument::pending_task_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(pending_.size());
}

Result<DeviceBackendVersionRecord> DeviceBackendDocument::commit_version(
    const DeviceBackendProfile& profile,
    DeviceBackendVersionState target_state,
    std::string_view actor,
    std::string_view summary) {
    DeviceBackendVersionRecord version;
    version.profile_id = profile.profile_id;
    version.profile = profile;
    version.lifecycle_route = lifecycle_route(profile.profile_id).value_or(node::ObjectLifecycleRoute{});
    version.bridges = bridges(profile.profile_id);
    version.state = target_state;
    version.created_at_ms = now_ms();
    version.updated_at_ms = version.created_at_ms;
    version.actor = normalize_actor(actor);
    version.summary = std::string(summary);

    std::lock_guard<std::mutex> lock(mutex_);
    auto& versions = version_records_[profile.profile_id];
    if (versions.empty()) {
        version.boundary = node::make_initial_version(summary);
        version.boundary.lineage_id = profile.profile_id;
    } else {
        version.boundary = node::make_next_version(versions.back().boundary, summary);
        version.boundary.lineage_id = profile.profile_id;
    }

    if (target_state == DeviceBackendVersionState::Active) {
        for (auto& existing : versions) {
            if (existing.state == DeviceBackendVersionState::Active) {
                existing.state = DeviceBackendVersionState::Archived;
            }
        }
        active_versions_[profile.profile_id] = version.id;
    }

    versions.push_back(version);
    on_version_committed.emit(version);
    return version;
}

Result<DeviceBackendRecoverySnapshot> DeviceBackendDocument::create_recovery_point_impl(
    const StableId& profile_id,
    DeviceBackendRecoveryReason reason,
    std::string_view actor,
    std::string_view summary,
    const std::optional<DeviceBackendDiagnostics>& diagnostics,
    const std::optional<DeviceBackendRecoveryPlan>& recovery_plan) {
    const auto stored = profile(profile_id);
    if (!stored.has_value()) {
        return Status::not_found("Device backend profile not found", std::string(kDomain));
    }

    DeviceBackendRecoverySnapshot snapshot;
    snapshot.profile_id = profile_id;
    snapshot.reason = reason;
    snapshot.actor = normalize_actor(actor);
    snapshot.summary = normalize_summary(summary, "device backend recovery point created");
    snapshot.created_at_ms = now_ms();
    snapshot.profile_snapshot = *stored;
    snapshot.lifecycle_route = lifecycle_route(profile_id).value_or(node::ObjectLifecycleRoute{});
    snapshot.bridges = bridges(profile_id);
    snapshot.selection_snapshot = selection_for_profile(
        workspace_ ? workspace_->active_selection() : std::nullopt,
        profile_id);
    snapshot.diagnostics_snapshot = diagnostics;
    snapshot.recovery_plan = recovery_plan;
    if (const auto active = active_version(profile_id); active.has_value()) {
        snapshot.source_version_id = active->id;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        recovery_points_[profile_id].push_back(snapshot);
    }

    append_audit(
        profile_id,
        snapshot.source_version_id,
        DeviceBackendAuditAction::RecoveryCheckpointCreated,
        snapshot.actor,
        snapshot.summary,
        device_backend_recovery_reason_name(reason));
    on_recovery_point_created.emit(snapshot);
    return snapshot;
}

Result<DeviceBackendSelection> DeviceBackendDocument::apply_recovery_plan(
    const StableId& profile_id,
    const DeviceBackendRecoveryPlan& plan,
    std::string_view actor,
    std::string_view summary) {
    (void)actor;
    (void)summary;
    if (plan.profile_id != profile_id) {
        return Status::invalid_argument(
            "Device backend recovery plan does not target the requested profile",
            std::string(kDomain));
    }
    return workspace_->recover(profile_id);
}

DeviceBackendBatchExecutionHooks DeviceBackendDocument::make_batch_execution_hooks(
    std::string_view actor,
    std::string_view summary) {
    const std::string normalized_actor = normalize_actor(actor);
    const auto stage_summary = [&](std::string_view stage) {
        if (summary.empty()) {
            return std::string("device backend batch ") + std::string(stage);
        }
        return std::string(summary) + " [" + std::string(stage) + "]";
    };

    DeviceBackendBatchExecutionHooks hooks;
    hooks.diagnose =
        [this, actor = normalized_actor, summary = stage_summary("diagnostics")](
            const StableId& profile_id) -> Result<DeviceBackendDiagnostics> {
            return diagnose_profile(profile_id, true, actor, summary);
        };
    hooks.recover =
        [this, actor = normalized_actor, summary = stage_summary("recovery")](
            const StableId& profile_id) -> Result<DeviceBackendSelection> {
            return recover_profile(profile_id, actor, summary);
        };
    hooks.activate =
        [this, actor = normalized_actor, summary = stage_summary("activation")](
            const StableId& profile_id) -> Result<DeviceBackendSelection> {
            return activate_profile(profile_id, false, actor, summary);
        };
    return hooks;
}

void DeviceBackendDocument::schedule_background_processing(size_t task_count) {
    if (!workspace_ || task_count == 0) {
        return;
    }

    const std::weak_ptr<DeviceBackendDocument> weak_self = weak_from_this();
    for (size_t index = 0; index < task_count; ++index) {
        workspace_->enqueue_background_task(std::make_shared<automation::LambdaTask>(
            "device backend background task",
            [weak_self](CancelTokenPtr cancel) -> Result<void> {
                auto self = weak_self.lock();
                if (!self) {
                    return Status::cancelled(
                        "Device backend document is no longer available",
                        std::string(kDomain));
                }
                return self->process_next_background_task(std::move(cancel));
            }));
    }
}

Result<DeviceBackendTaskId> DeviceBackendDocument::enqueue_background_task(
    StableId profile_id,
    DeviceBackendTaskKind kind,
    std::string name,
    std::string actor,
    std::string summary,
    bool deep_probe,
    std::function<Result<void>(CancelTokenPtr)> fn,
    std::optional<StableId> batch_id,
    DeviceBackendAuditAction queued_action) {
    PendingTask task;
    task.meta.profile_id = profile_id;
    task.meta.kind = kind;
    task.meta.name = std::move(name);
    task.meta.created_at_ms = now_ms();
    task.meta.actor = std::move(actor);
    task.meta.summary = std::move(summary);
    task.meta.deep_probe = deep_probe;
    task.meta.batch_id = batch_id;
    task.fn = std::move(fn);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_.push_back(task);
        append_audit(
            profile_id,
            current_audit_anchor_version_id_locked(profile_id),
            queued_action,
            task.meta.actor,
            task.meta.summary,
            task.meta.name);
    }
    on_background_task_updated.emit(task.meta);
    schedule_background_processing();
    return task.meta.id;
}

Result<DeviceBackendDocument::PendingTask> DeviceBackendDocument::restore_pending_task(
    const DeviceBackendBackgroundTask& task) {
    PendingTask pending;
    pending.meta = task;
    pending.meta.state = DeviceBackendTaskState::Pending;
    pending.meta.started_at_ms = 0;
    pending.meta.finished_at_ms = 0;
    pending.meta.last_error.clear();

    switch (pending.meta.kind) {
        case DeviceBackendTaskKind::Diagnostics:
            HOLA_TRY(ensure_profile_exists(pending.meta.profile_id));
            pending.fn =
                [this, profile_id = pending.meta.profile_id, deep_probe = pending.meta.deep_probe](
                    CancelTokenPtr) -> Result<void> {
                        auto diagnostics = diagnose_profile(
                            profile_id,
                            deep_probe,
                            "system",
                            "background diagnostics");
                        if (!diagnostics.ok()) {
                            return diagnostics.error();
                        }
                        return {};
                    };
            return pending;
        case DeviceBackendTaskKind::Recovery:
            HOLA_TRY(ensure_profile_exists(pending.meta.profile_id));
            pending.fn = [this, profile_id = pending.meta.profile_id](CancelTokenPtr)
                -> Result<void> {
                auto recovered = recover_profile(
                    profile_id,
                    "system",
                    "background recovery");
                if (!recovered.ok()) {
                    return recovered.error();
                }
                return {};
            };
            return pending;
        case DeviceBackendTaskKind::Batch:
            if (!pending.meta.batch_id.has_value() || pending.meta.batch_id->is_nil()) {
                return Status::failed_precondition(
                    "Restored device backend batch task is missing a batch id",
                    std::string(kDomain));
            }
            if (!workspace_) {
                return Status::failed_precondition(
                    "Device backend workspace is unavailable",
                    std::string(kDomain));
            }
            if (!workspace_->batch(*pending.meta.batch_id).has_value()) {
                return Status::not_found(
                    "Restored device backend batch task references an unknown batch",
                    std::string(kDomain));
            }
            pending.fn =
                [this,
                 batch_id = *pending.meta.batch_id,
                 actor = pending.meta.actor,
                 summary = pending.meta.summary](CancelTokenPtr cancel) -> Result<void> {
                    return workspace_->wait_batch(
                        batch_id,
                        std::move(cancel),
                        make_batch_execution_hooks(actor, summary));
                };
            return pending;
    }

    return Status::invalid_argument(
        "Unsupported restored device backend task kind",
        std::string(kDomain));
}

void DeviceBackendDocument::append_audit(
    StableId profile_id,
    DeviceBackendVersionId version_id,
    DeviceBackendAuditAction action,
    std::string actor,
    std::string summary,
    std::string detail) {
    DeviceBackendAuditEntry entry;
    entry.profile_id = profile_id;
    entry.version_id = version_id;
    entry.action = action;
    entry.actor = std::move(actor);
    entry.summary = std::move(summary);
    entry.detail = std::move(detail);
    entry.timestamp_ms = now_ms();
    audit_log_.push_back(entry);
    on_audit.emit(entry);
}

DeviceBackendVersionId DeviceBackendDocument::current_audit_anchor_version_id(
    const StableId& profile_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_audit_anchor_version_id_locked(profile_id);
}

DeviceBackendVersionId DeviceBackendDocument::current_audit_anchor_version_id_locked(
    const StableId& profile_id) const {
    const auto active_it = active_versions_.find(profile_id);
    if (active_it != active_versions_.end()) {
        if (const auto* active = find_version_locked(profile_id, active_it->second)) {
            return active->id;
        }
    }

    const auto version_it = version_records_.find(profile_id);
    if (version_it == version_records_.end() || version_it->second.empty()) {
        return {};
    }
    return version_it->second.back().id;
}

void DeviceBackendDocument::sync_latest_version_metadata_locked(const StableId& profile_id) {
    const auto stored = workspace_ ? workspace_->profile(profile_id) : std::nullopt;
    auto version_it = version_records_.find(profile_id);
    if (version_it == version_records_.end() || version_it->second.empty()) {
        return;
    }

    auto& latest = version_it->second.back();
    if (stored.has_value()) {
        latest.profile = *stored;
    }
    latest.lifecycle_route = lifecycle_routes_[profile_id];
    latest.bridges = bridge_records_[profile_id];
    latest.updated_at_ms = now_ms();
}

std::vector<DeviceBackendBridgeRecord> DeviceBackendDocument::bridges_locked(
    const StableId& profile_id) const {
    const auto it = bridge_records_.find(profile_id);
    if (it == bridge_records_.end()) {
        return {};
    }
    return it->second;
}

DeviceBackendVersionRecord* DeviceBackendDocument::find_version_locked(
    const StableId& profile_id,
    DeviceBackendVersionId version_id) {
    auto it = version_records_.find(profile_id);
    if (it == version_records_.end()) {
        return nullptr;
    }
    auto version_it = std::find_if(
        it->second.begin(),
        it->second.end(),
        [&](DeviceBackendVersionRecord& version) {
            return version.id == version_id;
        });
    return version_it == it->second.end() ? nullptr : &*version_it;
}

const DeviceBackendVersionRecord* DeviceBackendDocument::find_version_locked(
    const StableId& profile_id,
    DeviceBackendVersionId version_id) const {
    auto it = version_records_.find(profile_id);
    if (it == version_records_.end()) {
        return nullptr;
    }
    auto version_it = std::find_if(
        it->second.begin(),
        it->second.end(),
        [&](const DeviceBackendVersionRecord& version) {
            return version.id == version_id;
        });
    return version_it == it->second.end() ? nullptr : &*version_it;
}

} // namespace hola::render
