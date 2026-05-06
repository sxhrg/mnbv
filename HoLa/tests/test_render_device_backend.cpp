#include "test_framework.h"

#include "hola/core/file_io.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/object_registry.h"
#include "hola/core/path_utils.h"
#include "hola/node/object_model.h"
#include "hola/render/device_backend_catalog.h"
#include "hola/render/device_backend_production.h"
#include "hola/render/device_backend_session.h"
#include "hola/render/scene3d_backend_bridge.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>

using namespace hola;
using namespace hola::render;

namespace {

namespace fs = std::filesystem;

DeviceBackendIntent make_test_intent(std::string_view name) {
    DeviceBackendIntent intent;
    intent.name = std::string(name);
    intent.audit_subject = "render.device_backend.tests";
    intent.mode = DeviceBackendMode::ScenePlayback;
    intent.preferred_backends = {
        GpuBackend::D3D12,
        GpuBackend::Vulkan,
        GpuBackend::Metal,
    };
    intent.allow_degraded_mode = true;
    intent.preserve_active_backend = true;
    return intent;
}

node::ObjectLifecycleRoute make_test_route(const StableId& project_id,
                                           const StableId& timeline_id,
                                           const StableId& history_id,
                                           const StableId& delivery_id) {
    node::ObjectLifecycleRoute route;
    route.project = node::make_internal_anchor(
        node::ObjectKind::Project,
        project_id,
        "hola.project");
    route.timeline = node::make_internal_anchor(
        node::ObjectKind::Timeline,
        timeline_id,
        "hola.timeline");
    route.history = node::make_internal_anchor(
        node::ObjectKind::HistoryRecord,
        history_id,
        "hola.history");
    route.delivery = node::make_internal_anchor(
        node::ObjectKind::DeliveryPackage,
        delivery_id,
        "hola.delivery");
    return route;
}

std::string default_workspace_binding_key(const DeviceBackendDocument& document) {
    return "render.device_backend." + document.id().to_string();
}

fs::path make_temp_root(std::string_view prefix) {
    const fs::path root = fs::temp_directory_path()
        / (std::string(prefix) + "_" + StableId::generate().to_string());
    fs::create_directories(root);
    return root;
}

core::SessionWorkspaceEntry make_legacy_workspace_entry(
    const DeviceBackendDocument& document,
    const fs::path& primary_path,
    std::string_view display_name = "Legacy Device Backend") {
    core::SessionWorkspaceEntry entry;
    entry.entry_id = StableId::generate();
    entry.binding_key = default_workspace_binding_key(document);
    entry.module = "render";
    entry.surface = "render.device_backend";
    entry.kind = "device-backend";
    entry.display_name = std::string(display_name);
    entry.primary_path = primary_path.string();
    entry.modified = false;
    entry.restore_on_launch = true;
    entry.metadata_json = "{}";
    return entry;
}

Result<std::shared_ptr<DeviceBackendDocument>> create_persisted_document_with_pending_task(
    std::string_view name,
    const fs::path& primary_path,
    StableId* profile_id = nullptr,
    DeviceBackendTaskId* task_id = nullptr,
    bool save_after_create = true) {
    auto created = DeviceBackendDocument::create(name);
    if (!created.ok()) {
        return created.error();
    }

    auto document = created.value();
    auto profile = document->create_profile(
        "Pending Diagnostics Profile",
        make_test_intent("Pending Diagnostics Profile"),
        "tester",
        "create pending task");
    if (!profile.ok()) {
        return profile.error();
    }
    if (profile_id != nullptr) {
        *profile_id = profile.value().profile_id;
    }

    auto queued = document->enqueue_diagnostics_task(
        profile.value().profile_id,
        true,
        "tester",
        "queue pending diagnostics");
    if (!queued.ok()) {
        return queued.error();
    }
    if (task_id != nullptr) {
        *task_id = queued.value();
    }

    if (save_after_create) {
        auto saved = document->save(primary_path.string());
        if (!saved.ok()) {
            return saved.error();
        }
    }
    return document;
}

const DeviceBackendAuditEntry* find_last_audit_entry(
    const DeviceBackendDocument& document,
    DeviceBackendAuditAction action) {
    const auto& audit_log = document.audit_log();
    const auto it = std::find_if(
        audit_log.rbegin(),
        audit_log.rend(),
        [action](const DeviceBackendAuditEntry& entry) {
            return entry.action == action;
        });
    return it == audit_log.rend() ? nullptr : std::addressof(*it);
}

const DeviceBackendAuditEntry* find_last_recovery_applied_audit(
    const DeviceBackendDocument& document) {
    return find_last_audit_entry(document, DeviceBackendAuditAction::RecoveryApplied);
}

} // namespace

TEST(render_device_backend_catalog_tracks_identity_after_restore) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    DeviceBackendCatalog catalog;
    auto created = catalog.create_document("Device Backend Catalog");
    ASSERT_TRUE(created.ok());

    auto document = created.value();
    const auto old_id = document->id();

    auto snapshot = document->snapshot();
    snapshot.document_id = DeviceBackendDocumentId::generate();

    ASSERT_TRUE(snapshot.document_id != old_id);
    ASSERT_TRUE(document->restore_snapshot(snapshot, true, true).ok());
    ASSERT_EQ(document->id(), snapshot.document_id);
    ASSERT_TRUE(catalog.find(document->id()) == document);
    ASSERT_TRUE(catalog.find(old_id) == nullptr);
    ASSERT_TRUE(registry.find<DeviceBackendDocument>(document->id().raw()) == document);

    registry.clear();
    return true;
}

TEST(render_device_backend_activation_creates_recovery_checkpoint) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Device Backend Activation");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    auto profile = document->create_profile(
        "Playback Profile",
        make_test_intent("Playback Profile"),
        "tester",
        "activation test");
    ASSERT_TRUE(profile.ok());

    auto selection = document->activate_profile(
        profile.value().profile_id,
        false,
        "tester",
        "initial activation");
    ASSERT_TRUE(selection.ok());
    ASSERT_TRUE(document->active_version(profile.value().profile_id).has_value());

    const auto recovery_points = document->recovery_points(profile.value().profile_id);
    ASSERT_EQ(static_cast<i32>(recovery_points.size()), 1);
    ASSERT_EQ(recovery_points.front().reason, DeviceBackendRecoveryReason::BeforeActivation);
    ASSERT_EQ(recovery_points.front().profile_id, profile.value().profile_id);

    registry.clear();
    return true;
}

TEST(render_device_backend_restore_recovery_point_audits_selection_snapshot_hit) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Device Backend Recovery Restore Hit");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    auto profile = document->create_profile(
        "Restore Hit Profile",
        make_test_intent("Restore Hit Profile"),
        "tester",
        "restore hit");
    ASSERT_TRUE(profile.ok());

    auto activated = document->activate_profile(
        profile.value().profile_id,
        false,
        "tester",
        "activate restore hit");
    ASSERT_TRUE(activated.ok());

    auto checkpoint = document->create_recovery_point(
        profile.value().profile_id,
        DeviceBackendRecoveryReason::OperatorCheckpoint,
        "tester",
        "manual restore checkpoint");
    ASSERT_TRUE(checkpoint.ok());
    ASSERT_TRUE(checkpoint.value().selection_snapshot.has_value());

    auto restored = document->restore_recovery_point(
        profile.value().profile_id,
        checkpoint.value().id,
        "tester",
        "restore checkpoint hit");
    ASSERT_TRUE(restored.ok());

    const auto* audit = find_last_recovery_applied_audit(*document);
    ASSERT_TRUE(audit != nullptr);
    ASSERT_TRUE(audit->detail.find("selection_snapshot_restored=hit") != std::string::npos);
    ASSERT_TRUE(audit->detail.find("selection_snapshot_current=hit") != std::string::npos);
    ASSERT_TRUE(audit->detail.find("selection_snapshot_governance=consistent") != std::string::npos);

    registry.clear();
    return true;
}

TEST(render_device_backend_restore_recovery_point_audits_selection_snapshot_missing_and_mismatch) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created_missing = DeviceBackendDocument::create("Device Backend Recovery Restore Missing");
    ASSERT_TRUE(created_missing.ok());
    auto missing_document = created_missing.value();

    auto missing_profile = missing_document->create_profile(
        "Restore Missing Profile",
        make_test_intent("Restore Missing Profile"),
        "tester",
        "restore missing");
    ASSERT_TRUE(missing_profile.ok());

    auto missing_activation = missing_document->activate_profile(
        missing_profile.value().profile_id,
        false,
        "tester",
        "activate restore missing");
    ASSERT_TRUE(missing_activation.ok());

    const auto missing_recovery_points =
        missing_document->recovery_points(missing_profile.value().profile_id);
    ASSERT_EQ(static_cast<i32>(missing_recovery_points.size()), 1);
    ASSERT_TRUE(!missing_recovery_points.front().selection_snapshot.has_value());

    auto missing_restore = missing_document->restore_recovery_point(
        missing_profile.value().profile_id,
        missing_recovery_points.front().id,
        "tester",
        "restore checkpoint missing");
    ASSERT_TRUE(missing_restore.ok());

    const auto* missing_audit = find_last_recovery_applied_audit(*missing_document);
    ASSERT_TRUE(missing_audit != nullptr);
    ASSERT_TRUE(
        missing_audit->detail.find("selection_snapshot_restored=missing") != std::string::npos);
    ASSERT_TRUE(
        missing_audit->detail.find("selection_snapshot_current=missing") != std::string::npos);
    ASSERT_TRUE(
        missing_audit->detail.find("selection_snapshot_governance=degraded") != std::string::npos);

    auto created_mismatch =
        DeviceBackendDocument::create("Device Backend Recovery Restore Mismatch");
    ASSERT_TRUE(created_mismatch.ok());
    auto mismatch_document = created_mismatch.value();

    auto mismatch_profile = mismatch_document->create_profile(
        "Restore Mismatch Profile",
        make_test_intent("Restore Mismatch Profile"),
        "tester",
        "restore mismatch");
    ASSERT_TRUE(mismatch_profile.ok());

    auto mismatch_activation = mismatch_document->activate_profile(
        mismatch_profile.value().profile_id,
        false,
        "tester",
        "activate restore mismatch");
    ASSERT_TRUE(mismatch_activation.ok());

    auto mismatch_checkpoint = mismatch_document->create_recovery_point(
        mismatch_profile.value().profile_id,
        DeviceBackendRecoveryReason::OperatorCheckpoint,
        "tester",
        "manual mismatch checkpoint");
    ASSERT_TRUE(mismatch_checkpoint.ok());
    ASSERT_TRUE(mismatch_checkpoint.value().selection_snapshot.has_value());

    auto mismatch_snapshot = mismatch_document->snapshot();
    const auto mismatch_it = std::find_if(
        mismatch_snapshot.recovery_points.begin(),
        mismatch_snapshot.recovery_points.end(),
        [&](const DeviceBackendRecoverySnapshot& recovery) {
            return recovery.id == mismatch_checkpoint.value().id;
        });
    ASSERT_TRUE(mismatch_it != mismatch_snapshot.recovery_points.end());
    ASSERT_TRUE(mismatch_it->selection_snapshot.has_value());
    mismatch_it->selection_snapshot->device_name = "Unexpected Recovery Adapter";

    ASSERT_TRUE(mismatch_document->restore_snapshot(mismatch_snapshot, true, true).ok());

    auto mismatch_restore = mismatch_document->restore_recovery_point(
        mismatch_profile.value().profile_id,
        mismatch_checkpoint.value().id,
        "tester",
        "restore checkpoint mismatch");
    ASSERT_TRUE(mismatch_restore.ok());

    const auto* mismatch_audit = find_last_recovery_applied_audit(*mismatch_document);
    ASSERT_TRUE(mismatch_audit != nullptr);
    ASSERT_TRUE(
        mismatch_audit->detail.find("selection_snapshot_restored=mismatch") != std::string::npos);
    ASSERT_TRUE(
        mismatch_audit->detail.find("selection_snapshot_current=mismatch") != std::string::npos);
    ASSERT_TRUE(
        mismatch_audit->detail.find("selection_snapshot_governance=degraded")
        != std::string::npos);

    registry.clear();
    return true;
}

TEST(render_device_backend_batch_task_carries_batch_identity) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Device Backend Batch");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    auto profile = document->create_profile(
        "Batch Profile",
        make_test_intent("Batch Profile"),
        "tester",
        "batch test");
    ASSERT_TRUE(profile.ok());

    DeviceBackendBatchRequest invalid_request;
    invalid_request.name = "invalid-batch";
    invalid_request.profile_ids = {StableId::generate()};
    auto invalid_submit = document->runtime_workspace()->submit_batch(invalid_request);
    ASSERT_TRUE(!invalid_submit.ok());
    ASSERT_EQ(invalid_submit.error().code(), StatusCode::NotFound);

    DeviceBackendBatchRequest request;
    request.name = "profile-batch";
    request.profile_ids = {profile.value().profile_id};
    request.run_diagnostics = false;

    auto task_id = document->enqueue_batch_task(
        request,
        "tester",
        "queue batch");
    ASSERT_TRUE(task_id.ok());

    const auto pending = document->pending_tasks();
    ASSERT_EQ(static_cast<i32>(pending.size()), 1);
    ASSERT_TRUE(pending.front().batch_id.has_value());
    const StableId expected_batch_id = *pending.front().batch_id;

    ASSERT_TRUE(document->process_background_tasks().ok());
    ASSERT_EQ(document->pending_task_count(), 0);
    ASSERT_TRUE(!document->completed_tasks().empty());

    const auto& completed = document->completed_tasks().back();
    ASSERT_EQ(completed.id, task_id.value());
    ASSERT_TRUE(completed.batch_id.has_value());
    ASSERT_EQ(*completed.batch_id, expected_batch_id);

    const auto record = document->runtime_workspace()->batch(expected_batch_id);
    ASSERT_TRUE(record.has_value());
    ASSERT_EQ(record->batch_id, expected_batch_id);
    ASSERT_EQ(record->state, DeviceBackendBatchState::Completed);
    ASSERT_EQ(record->completed_profiles, 1);
    ASSERT_EQ(record->failed_profiles, 0);

    registry.clear();
    return true;
}

TEST(render_device_backend_audit_versions_bind_non_creation_events_to_visible_anchor) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Device Backend Audit Versions");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    auto profile = document->create_profile(
        "Audit Profile",
        make_test_intent("Audit Profile"),
        "tester",
        "audit profile");
    ASSERT_TRUE(profile.ok());
    const StableId profile_id = profile.value().profile_id;

    auto draft_intent = make_test_intent("Audit Profile Draft");
    draft_intent.background_safe = true;
    auto staged = document->stage_profile_update(
        profile_id,
        draft_intent,
        "stage audit draft",
        "tester");
    ASSERT_TRUE(staged.ok());

    auto previewed = document->preview_profile(
        profile_id,
        true,
        false,
        "tester",
        "preview audit draft");
    ASSERT_TRUE(previewed.ok());

    ASSERT_TRUE(document->discard_draft(profile_id, "tester").ok());

    const auto route = make_test_route(
        StableId::generate(),
        StableId::generate(),
        StableId::generate(),
        StableId::generate());
    ASSERT_TRUE(route.validate().ok());
    ASSERT_TRUE(document->attach_lifecycle_route(
        profile_id,
        route,
        "tester",
        "attach audit lifecycle").ok());
    ASSERT_TRUE(document->detach_lifecycle_route(
        profile_id,
        "tester",
        "detach audit lifecycle").ok());

    DeviceBackendBridgeRecord bridge;
    bridge.bridge_key = "audit.bridge";
    bridge.source_route = "scene3d://source";
    bridge.target_route = "render://target";
    bridge.payload = "{\"mode\":\"audit\"}";
    ASSERT_TRUE(document->attach_bridge(
        profile_id,
        bridge,
        "tester",
        "attach audit bridge").ok());
    ASSERT_TRUE(document->erase_bridge(
        profile_id,
        bridge.bridge_key,
        "tester",
        "erase audit bridge").ok());

    auto diagnostics_task = document->enqueue_diagnostics_task(
        profile_id,
        true,
        "tester",
        "queue audit diagnostics");
    ASSERT_TRUE(diagnostics_task.ok());

    DeviceBackendBatchRequest request;
    request.name = "audit-batch";
    request.profile_ids = {profile_id};
    request.run_diagnostics = false;

    auto batch_task = document->enqueue_batch_task(
        request,
        "tester",
        "queue audit batch");
    ASSERT_TRUE(batch_task.ok());

    ASSERT_TRUE(document->process_background_tasks().ok());

    const auto versions_before_erase = document->versions(profile_id);
    ASSERT_TRUE(!versions_before_erase.empty());
    const auto active_before_erase = document->active_version(profile_id);
    const DeviceBackendVersionId last_visible_anchor_version_id = active_before_erase.has_value()
        ? active_before_erase->id
        : versions_before_erase.back().id;
    ASSERT_TRUE(!last_visible_anchor_version_id.is_nil());

    ASSERT_TRUE(document->erase_profile(profile_id, "tester", "erase audit profile").ok());
    ASSERT_TRUE(!document->active_version(profile_id).has_value());
    ASSERT_TRUE(document->versions(profile_id).empty());

    const auto& audit_log = document->audit_log();
    ASSERT_TRUE(!audit_log.empty());

    i32 document_created_entries = 0;
    for (const auto& entry : audit_log) {
        if (entry.action == DeviceBackendAuditAction::DocumentCreated) {
            ++document_created_entries;
            ASSERT_TRUE(entry.version_id.is_nil());
            continue;
        }
        ASSERT_TRUE(!entry.version_id.is_nil());
    }
    ASSERT_EQ(document_created_entries, 1);

    const std::array required_actions = {
        DeviceBackendAuditAction::DraftStaged,
        DeviceBackendAuditAction::DraftDiscarded,
        DeviceBackendAuditAction::ProfilePreviewed,
        DeviceBackendAuditAction::DiagnosticsCaptured,
        DeviceBackendAuditAction::LifecycleAttached,
        DeviceBackendAuditAction::LifecycleDetached,
        DeviceBackendAuditAction::BridgeAttached,
        DeviceBackendAuditAction::BridgeErased,
        DeviceBackendAuditAction::BackgroundTaskQueued,
        DeviceBackendAuditAction::BatchQueued,
        DeviceBackendAuditAction::BackgroundTaskStarted,
        DeviceBackendAuditAction::BackgroundTaskCompleted,
        DeviceBackendAuditAction::ProfileErased,
    };

    for (const auto action : required_actions) {
        const auto* entry = find_last_audit_entry(*document, action);
        ASSERT_TRUE(entry != nullptr);
        ASSERT_TRUE(!entry->version_id.is_nil());
    }

    const auto* erased_entry = find_last_audit_entry(*document, DeviceBackendAuditAction::ProfileErased);
    ASSERT_TRUE(erased_entry != nullptr);
    ASSERT_EQ(erased_entry->version_id, last_visible_anchor_version_id);

    registry.clear();
    return true;
}

TEST(render_device_backend_scene3d_binding_syncs_workspace_entry) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Scene3D Device Backend");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    scene3d::RenderSettings settings;
    settings.width = 3840;
    settings.height = 2160;
    settings.wireframe = false;
    settings.ambient_light = 0.25f;

    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    const StableId scene_object_id = StableId::generate();
    const Rational request_time(1001, 24000);
    const auto route = make_test_route(project_id, timeline_id, history_id, delivery_id);

    ASSERT_TRUE(route.validate().ok());

    auto binding = bind_scene3d_device_backend(
        *document,
        "Scene3D Delivery",
        settings,
        route,
        {},
        scene_object_id,
        "tester",
        "scene3d bridge",
        true,
        true,
        true,
        {},
        {},
        {},
        {},
        {},
        {},
        request_time,
        "export");
    ASSERT_TRUE(binding.ok());
    ASSERT_TRUE(binding.value().created_profile);
    ASSERT_EQ(binding.value().name, std::string("Scene3D Delivery"));
    ASSERT_EQ(binding.value().actor, std::string("tester"));
    ASSERT_EQ(binding.value().summary, std::string("scene3d bridge"));
    ASSERT_EQ(binding.value().time, request_time);
    ASSERT_EQ(binding.value().execution_mode, std::string("export"));
    ASSERT_TRUE(binding.value().background_batch);
    ASSERT_TRUE(binding.value().require_compute);

    const auto stored = document->profile(binding.value().profile_id);
    ASSERT_TRUE(stored.has_value());
    ASSERT_EQ(stored->intent.project_id, project_id);
    ASSERT_EQ(stored->intent.timeline_id, timeline_id);
    ASSERT_EQ(stored->intent.delivery_id, delivery_id);
    ASSERT_TRUE(stored->intent.background_safe);
    ASSERT_EQ(stored->intent.mode, DeviceBackendMode::Delivery);

    auto selection = document->activate_profile(
        binding.value().profile_id,
        false,
        "tester",
        "activate scene3d");
    ASSERT_TRUE(selection.ok());

    const auto bridge_views = document->bridge_bindings();
    ASSERT_EQ(static_cast<i32>(bridge_views.size()), 1);
    ASSERT_EQ(bridge_views.front().profile_id, binding.value().profile_id);
    ASSERT_TRUE(std::find(
        bridge_views.front().object_ids.begin(),
        bridge_views.front().object_ids.end(),
        scene_object_id) != bridge_views.front().object_ids.end());
    ASSERT_TRUE(binding.value().bridge.payload.find("\"execution_mode\":\"export\"") != std::string::npos);
    ASSERT_TRUE(binding.value().bridge.payload.find("\"time_num\":1001") != std::string::npos);
    ASSERT_TRUE(binding.value().bridge.payload.find("\"time_den\":24000") != std::string::npos);

    const auto bridge_profiles = document->find_bridge_profiles(scene_object_id);
    ASSERT_EQ(static_cast<i32>(bridge_profiles.size()), 1);
    ASSERT_EQ(bridge_profiles.front(), binding.value().profile_id);

    core::LifecycleKernel lifecycle;
    DeviceBackendSessionBridge session_bridge(document, &lifecycle);
    const auto entry = session_bridge.describe_workspace_entry("scene3d.device_backend.surface");
    ASSERT_EQ(entry.profile_count, 1);
    ASSERT_EQ(entry.bridge_count, 1);
    ASSERT_TRUE(entry.has_active_selection);
    ASSERT_TRUE(entry.metadata_json.find(project_id.to_string()) != std::string::npos);
    ASSERT_TRUE(entry.metadata_json.find(timeline_id.to_string()) != std::string::npos);
    ASSERT_TRUE(entry.metadata_json.find(delivery_id.to_string()) != std::string::npos);

    ASSERT_TRUE(session_bridge.sync_workspace_entry("scene3d.device_backend.surface").ok());
    ASSERT_EQ(static_cast<i32>(lifecycle.session().workspace_entries.size()), 1);
    ASSERT_EQ(lifecycle.session().workspace_entries.front().binding_key, "scene3d.device_backend.surface");

    registry.clear();
    return true;
}

TEST(render_device_backend_production_snapshot_syncs_facts_and_module_record) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Device Backend Production");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    core::LifecycleKernel lifecycle;
    DeviceBackendProductionCoordinator coordinator(document, &lifecycle);

    scene3d::RenderSettings settings;
    settings.width = 1920;
    settings.height = 1080;
    settings.wireframe = false;

    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    const StableId scene_object_id = StableId::generate();
    const auto route = make_test_route(project_id, timeline_id, history_id, delivery_id);

    auto binding = coordinator.bind_scene3d_profile(
        "Playback Profile",
        settings,
        route,
        {},
        scene_object_id,
        "tester",
        "production snapshot");
    ASSERT_TRUE(binding.ok());

    auto activated = coordinator.activate_profile(
        binding.value().profile_id,
        false,
        "tester",
        "activate production");
    ASSERT_TRUE(activated.ok());

    auto diagnostics = coordinator.diagnose_profile(
        binding.value().profile_id,
        true,
        "tester",
        "diagnose production");
    ASSERT_TRUE(diagnostics.ok());

    auto production = coordinator.snapshot();
    ASSERT_TRUE(production.ok());
    ASSERT_EQ(production.value().document_id, document->id());
    ASSERT_EQ(production.value().workspace_id, document->workspace_id());
    ASSERT_TRUE(production.value().lifecycle_attached);
    ASSERT_EQ(static_cast<i32>(production.value().profiles.size()), 1);
    ASSERT_EQ(production.value().profiles.front().profile_id, binding.value().profile_id);
    ASSERT_TRUE(production.value().profiles.front().lifecycle_bound);
    ASSERT_TRUE(production.value().profiles.front().bridge_attached);
    ASSERT_TRUE(production.value().profiles.front().has_active_selection);

    ASSERT_TRUE(coordinator.sync_workspace().ok());

    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.profile_count"),
        std::string("1"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.active_profile_id"),
        binding.value().profile_id.to_string());
    ASSERT_TRUE(!lifecycle.session_fact("render.device_backend.active_backend").empty());

    const auto module_record = lifecycle.module_record("render.device_backend");
    ASSERT_TRUE(module_record.has_value());
    ASSERT_EQ(module_record->module, std::string("render"));
    ASSERT_EQ(module_record->component, std::string("device_backend"));
    ASSERT_TRUE(module_record->state == core::ModuleAssemblyState::Ready
                || module_record->state == core::ModuleAssemblyState::Degraded);

    registry.clear();
    return true;
}

TEST(render_device_backend_production_sync_migrates_legacy_workspace_entry_to_canonical_entry) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    const fs::path temp_root = make_temp_root("hola_render_device_backend_migration");
    const fs::path primary_path = temp_root / "device_backend.json";

    auto created = DeviceBackendDocument::create("Device Backend Migration");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    auto profile = document->create_profile(
        "Migration Profile",
        make_test_intent("Migration Profile"),
        "tester",
        "legacy migration");
    ASSERT_TRUE(profile.ok());
    ASSERT_TRUE(document->activate_profile(
        profile.value().profile_id,
        false,
        "tester",
        "activate migration").ok());
    ASSERT_TRUE(document->diagnose_profile(
        profile.value().profile_id,
        true,
        "tester",
        "diagnose migration").ok());
    ASSERT_TRUE(document->enqueue_diagnostics_task(
        profile.value().profile_id,
        true,
        "tester",
        "queue pending migration").ok());
    ASSERT_TRUE(document->save(primary_path.string()).ok());

    core::LifecycleKernel lifecycle;
    const auto legacy_entry = make_legacy_workspace_entry(*document, primary_path);
    ASSERT_TRUE(lifecycle.upsert_workspace_entry(legacy_entry).ok());

    DeviceBackendProductionCoordinator coordinator(document, &lifecycle);
    ASSERT_TRUE(coordinator.sync_workspace().ok());

    const auto migrated_entry = lifecycle.workspace_entry(legacy_entry.binding_key);
    ASSERT_TRUE(migrated_entry.has_value());
    ASSERT_EQ(migrated_entry->entry_id, document->id().raw());
    ASSERT_TRUE(migrated_entry->modified);
    ASSERT_TRUE(migrated_entry->metadata_json != legacy_entry.metadata_json);

    DeviceBackendSessionBridge session_bridge(document, &lifecycle);
    auto canonical_entry = session_bridge.describe_workspace(legacy_entry.binding_key, legacy_entry.surface);
    ASSERT_TRUE(canonical_entry.ok());
    ASSERT_EQ(migrated_entry->metadata_json, canonical_entry.value().metadata_json);

    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.binding_key"),
        legacy_entry.binding_key);
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.surface"),
        legacy_entry.surface);
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.kind"),
        legacy_entry.kind);
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.display_name"),
        legacy_entry.display_name);
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.profile_count"),
        std::string("1"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.pending_task_count"),
        std::string("1"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.workspace_modified"),
        std::string("true"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.module_state"),
        std::string("starting"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.metadata_corrected"),
        std::string("true"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.metadata_migrated"),
        std::string("true"));

    const auto module_record = lifecycle.module_record("render.device_backend");
    ASSERT_TRUE(module_record.has_value());
    ASSERT_EQ(module_record->state, core::ModuleAssemblyState::Starting);

    fs::remove_all(temp_root);
    registry.clear();
    return true;
}

TEST(render_device_backend_session_prefers_canonical_descriptor_when_virtual_uri_normalization_conflicts_with_metadata) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Device Backend Virtual Uri Boundary");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    DeviceBackendWorkspaceBindingOptions options;
    options.binding_key = default_workspace_binding_key(*document);
    options.display_name = "Virtual Uri Boundary";

    auto canonical_descriptor = DeviceBackendWorkspaceBridge::describe_document(*document, options);
    ASSERT_TRUE(canonical_descriptor.ok());
    const auto& canonical_descriptor_value = canonical_descriptor.value();
    ASSERT_TRUE(canonical_descriptor_value.primary_path.find("render://") == 0);

    auto canonical_metadata_json =
        DeviceBackendWorkspaceBridge::serialize_descriptor_json(canonical_descriptor_value);
    ASSERT_TRUE(canonical_metadata_json.ok());

    const auto normalized_virtual_uri = path::normalize(canonical_descriptor_value.primary_path);
    ASSERT_TRUE(normalized_virtual_uri != canonical_descriptor_value.primary_path);

    auto poisoned_descriptor = canonical_descriptor_value;
    poisoned_descriptor.primary_path = normalized_virtual_uri;
    auto poisoned_metadata_json =
        DeviceBackendWorkspaceBridge::serialize_descriptor_json(poisoned_descriptor);
    ASSERT_TRUE(poisoned_metadata_json.ok());
    ASSERT_TRUE(poisoned_metadata_json.value() != canonical_metadata_json.value());

    auto legacy_entry = make_legacy_workspace_entry(*document, fs::path{});
    legacy_entry.binding_key = canonical_descriptor_value.binding_key;
    legacy_entry.display_name = canonical_descriptor_value.display_name;
    legacy_entry.primary_path = canonical_descriptor_value.primary_path;
    legacy_entry.metadata_json = poisoned_metadata_json.value();

    core::LifecycleKernel lifecycle;
    ASSERT_TRUE(lifecycle.upsert_workspace_entry(legacy_entry).ok());

    const auto normalized_entry = lifecycle.workspace_entry(legacy_entry.binding_key);
    ASSERT_TRUE(normalized_entry.has_value());
    ASSERT_EQ(normalized_entry->primary_path, normalized_virtual_uri);

    DeviceBackendSessionBridge session_bridge(document, &lifecycle);
    auto workspace = session_bridge.describe_workspace(legacy_entry.binding_key, legacy_entry.surface);
    ASSERT_TRUE(workspace.ok());
    const auto& workspace_value = workspace.value();
    ASSERT_EQ(workspace_value.descriptor.primary_path, canonical_descriptor_value.primary_path);
    ASSERT_EQ(workspace_value.session_entry.primary_path, canonical_descriptor_value.primary_path);
    ASSERT_EQ(workspace_value.metadata_json, canonical_metadata_json.value());
    ASSERT_TRUE(workspace_value.metadata_json != poisoned_metadata_json.value());

    auto migrated_descriptor =
        DeviceBackendWorkspaceBridge::deserialize_descriptor_json(workspace_value.metadata_json);
    ASSERT_TRUE(migrated_descriptor.ok());
    ASSERT_EQ(migrated_descriptor.value().primary_path, canonical_descriptor_value.primary_path);

    ASSERT_TRUE(session_bridge.sync_workspace_entry(workspace_value, false, "render.device_backend").ok());
    const auto migrated_entry = lifecycle.workspace_entry(legacy_entry.binding_key);
    ASSERT_TRUE(migrated_entry.has_value());
    ASSERT_EQ(migrated_entry->primary_path, normalized_virtual_uri);
    ASSERT_EQ(migrated_entry->metadata_json, canonical_metadata_json.value());

    registry.clear();
    return true;
}

TEST(render_device_backend_restore_document_prefers_canonical_descriptor_paths_over_workspace_entry_paths) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    const fs::path temp_root = make_temp_root("hola_render_device_backend_restore_descriptor_priority");
    const fs::path recovery_path = temp_root / "canonical_device_backend.json";
    const fs::path stale_recovery_path = temp_root / "stale_device_backend.json";

    auto created = DeviceBackendDocument::create("Device Backend Restore Descriptor Priority");
    ASSERT_TRUE(created.ok());
    auto document = created.value();
    ASSERT_TRUE(document->save(recovery_path.string()).ok());

    DeviceBackendWorkspaceBindingOptions options;
    options.binding_key = default_workspace_binding_key(*document);
    options.display_name = "Restore Descriptor Priority";
    options.recovery_path = recovery_path.string();

    auto canonical_descriptor = DeviceBackendWorkspaceBridge::describe_document(*document, options);
    ASSERT_TRUE(canonical_descriptor.ok());
    const auto& canonical_descriptor_value = canonical_descriptor.value();
    ASSERT_TRUE(canonical_descriptor_value.primary_path.find("render://") == 0);
    ASSERT_EQ(
        canonical_descriptor_value.recovery_path,
        path::normalize(recovery_path.string()));

    auto canonical_metadata_json =
        DeviceBackendWorkspaceBridge::serialize_descriptor_json(canonical_descriptor_value);
    ASSERT_TRUE(canonical_metadata_json.ok());

    const auto normalized_virtual_uri = path::normalize(canonical_descriptor_value.primary_path);
    ASSERT_TRUE(normalized_virtual_uri != canonical_descriptor_value.primary_path);
    ASSERT_TRUE(!fs::exists(stale_recovery_path));

    core::SessionWorkspaceEntry legacy_entry;
    legacy_entry.entry_id = StableId::generate();
    legacy_entry.binding_key = canonical_descriptor_value.binding_key;
    legacy_entry.module = canonical_descriptor_value.module;
    legacy_entry.surface = canonical_descriptor_value.surface;
    legacy_entry.kind = canonical_descriptor_value.kind;
    legacy_entry.display_name = canonical_descriptor_value.display_name;
    legacy_entry.primary_path = normalized_virtual_uri;
    legacy_entry.recovery_path = stale_recovery_path.string();
    legacy_entry.modified = canonical_descriptor_value.modified;
    legacy_entry.restore_on_launch = canonical_descriptor_value.restore_on_launch;
    legacy_entry.metadata_json = canonical_metadata_json.value();

    auto restored = DeviceBackendWorkspaceBridge::restore_document(
        legacy_entry,
        true);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value()->id(), document->id());
    ASSERT_EQ(restored.value()->name(), document->name());

    fs::remove_all(temp_root);
    registry.clear();
    return true;
}

TEST(render_device_backend_production_sync_preserves_restored_pending_task_metadata) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    const fs::path temp_root = make_temp_root("hola_render_device_backend_restore");
    const fs::path primary_path = temp_root / "restored_device_backend.json";

    auto persisted = create_persisted_document_with_pending_task(
        "Device Backend Restore",
        primary_path);
    ASSERT_TRUE(persisted.ok());
    const auto legacy_entry = make_legacy_workspace_entry(*persisted.value(), primary_path, "Restored Device Backend");

    auto restored = DeviceBackendProductionCoordinator::restore_from_workspace_entry(
        legacy_entry,
        false);
    ASSERT_TRUE(restored.ok());
    ASSERT_EQ(restored.value()->pending_task_count(), 1);

    core::LifecycleKernel lifecycle;
    ASSERT_TRUE(lifecycle.upsert_workspace_entry(legacy_entry).ok());

    DeviceBackendProductionCoordinator coordinator(restored.value(), &lifecycle);
    ASSERT_TRUE(coordinator.sync_workspace().ok());
    ASSERT_EQ(restored.value()->pending_task_count(), 1);

    const auto migrated_entry = lifecycle.workspace_entry(legacy_entry.binding_key);
    ASSERT_TRUE(migrated_entry.has_value());
    ASSERT_TRUE(migrated_entry->metadata_json.find("\"pending_task_count\":1") != std::string::npos);
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.pending_task_count"),
        std::string("1"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.metadata_migrated"),
        std::string("true"));

    const auto module_record = lifecycle.module_record("render.device_backend");
    ASSERT_TRUE(module_record.has_value());
    ASSERT_EQ(module_record->state, core::ModuleAssemblyState::Starting);

    fs::remove_all(temp_root);
    registry.clear();
    return true;
}

TEST(render_device_backend_snapshot_roundtrip_preserves_pending_diagnostics_task_metadata) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    const fs::path temp_root = make_temp_root("hola_render_device_backend_snapshot_roundtrip");
    const fs::path primary_path = temp_root / "device_backend_snapshot_roundtrip.json";

    StableId profile_id;
    DeviceBackendTaskId task_id;
    auto created = create_persisted_document_with_pending_task(
        "Device Backend Snapshot Roundtrip",
        primary_path,
        &profile_id,
        &task_id,
        false);
    ASSERT_TRUE(created.ok());

    const auto initial_snapshot = created.value()->snapshot();
    ASSERT_EQ(static_cast<i32>(initial_snapshot.pending_tasks.size()), 1);
    ASSERT_TRUE(initial_snapshot.completed_tasks.empty());
    ASSERT_TRUE(initial_snapshot.failed_tasks.empty());
    ASSERT_TRUE(initial_snapshot.cancelled_tasks.empty());

    const auto initial_task = initial_snapshot.pending_tasks.front();
    ASSERT_EQ(initial_task.id, task_id);
    ASSERT_EQ(initial_task.profile_id, profile_id);
    ASSERT_EQ(initial_task.kind, DeviceBackendTaskKind::Diagnostics);
    ASSERT_EQ(initial_task.state, DeviceBackendTaskState::Pending);
    ASSERT_EQ(initial_task.actor, std::string("tester"));
    ASSERT_EQ(initial_task.summary, std::string("queue pending diagnostics"));
    ASSERT_TRUE(initial_task.deep_probe);

    ASSERT_TRUE(created.value()->save(primary_path.string()).ok());

    auto restored = DeviceBackendDocument::load(primary_path.string());
    ASSERT_TRUE(restored.ok());

    const auto restored_snapshot = restored.value()->snapshot();
    ASSERT_EQ(static_cast<i32>(restored_snapshot.pending_tasks.size()), 1);
    ASSERT_TRUE(restored_snapshot.completed_tasks.empty());
    ASSERT_TRUE(restored_snapshot.failed_tasks.empty());
    ASSERT_TRUE(restored_snapshot.cancelled_tasks.empty());

    const auto restored_task = restored_snapshot.pending_tasks.front();
    ASSERT_EQ(restored_task.id, initial_task.id);
    ASSERT_EQ(restored_task.profile_id, initial_task.profile_id);
    ASSERT_EQ(restored_task.kind, initial_task.kind);
    ASSERT_EQ(restored_task.state, initial_task.state);
    ASSERT_EQ(restored_task.actor, initial_task.actor);
    ASSERT_EQ(restored_task.summary, initial_task.summary);
    ASSERT_EQ(restored_task.deep_probe, initial_task.deep_probe);

    fs::remove_all(temp_root);
    registry.clear();
    return true;
}

TEST(render_device_backend_catalog_restore_syncs_pending_task_metadata_through_coordinator) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    const fs::path temp_root = make_temp_root("hola_render_device_backend_catalog");
    const fs::path primary_path = temp_root / "catalog_device_backend.json";

    auto persisted = create_persisted_document_with_pending_task(
        "Device Backend Catalog Restore",
        primary_path);
    ASSERT_TRUE(persisted.ok());
    const auto legacy_entry = make_legacy_workspace_entry(*persisted.value(), primary_path, "Catalog Device Backend");

    DeviceBackendCatalog catalog;
    auto adopted = catalog.restore_from_workspace_entry(legacy_entry, false);
    ASSERT_TRUE(adopted.ok());
    ASSERT_TRUE(catalog.find(adopted.value()->id()) == adopted.value());
    ASSERT_EQ(adopted.value()->pending_task_count(), 1);

    core::LifecycleKernel lifecycle;
    ASSERT_TRUE(lifecycle.upsert_workspace_entry(legacy_entry).ok());

    DeviceBackendProductionCoordinator coordinator(adopted.value(), &lifecycle);
    ASSERT_TRUE(coordinator.sync_workspace().ok());
    ASSERT_EQ(adopted.value()->pending_task_count(), 1);

    const auto migrated_entry = lifecycle.workspace_entry(legacy_entry.binding_key);
    ASSERT_TRUE(migrated_entry.has_value());
    ASSERT_EQ(migrated_entry->entry_id, adopted.value()->id().raw());
    ASSERT_TRUE(migrated_entry->metadata_json.find("\"pending_task_count\":1") != std::string::npos);
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.pending_task_count"),
        std::string("1"));
    ASSERT_EQ(
        lifecycle.session_fact("render.device_backend.module_state"),
        std::string("starting"));

    fs::remove_all(temp_root);
    registry.clear();
    return true;
}

TEST(render_device_backend_production_exports_snapshot_and_recovery_log) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    auto created = DeviceBackendDocument::create("Device Backend Export");
    ASSERT_TRUE(created.ok());
    auto document = created.value();

    DeviceBackendProductionCoordinator coordinator(document, nullptr);

    scene3d::RenderSettings settings;
    settings.width = 1280;
    settings.height = 720;

    const StableId scene_object_id = StableId::generate();
    auto binding = coordinator.bind_scene3d_profile(
        "Delivery Profile",
        settings,
        {},
        {},
        scene_object_id,
        "tester",
        "export production",
        true,
        true,
        true);
    ASSERT_TRUE(binding.ok());

    auto activated = coordinator.activate_profile(
        binding.value().profile_id,
        false,
        "tester",
        "activate export");
    ASSERT_TRUE(activated.ok());

    const auto temp_dir = std::filesystem::temp_directory_path() / "hola_render_device_backend";
    std::filesystem::create_directories(temp_dir);

    const auto snapshot_path = temp_dir / "production_snapshot.json";
    const auto recovery_path = temp_dir / "recovery_log.json";
    const auto audit_path = temp_dir / "audit_log.json";

    ASSERT_TRUE(coordinator.export_snapshot(snapshot_path.string()).ok());
    ASSERT_TRUE(coordinator.export_recovery_log(recovery_path.string()).ok());
    ASSERT_TRUE(coordinator.export_audit_log(audit_path.string()).ok());

    ASSERT_TRUE(std::filesystem::exists(snapshot_path));
    ASSERT_TRUE(std::filesystem::exists(recovery_path));
    ASSERT_TRUE(std::filesystem::exists(audit_path));

    const auto snapshot_json = io::read_text_file(snapshot_path.string());
    ASSERT_TRUE(snapshot_json.ok());
    ASSERT_TRUE(snapshot_json.value().find("hola.render.DeviceBackendProductionSnapshot")
                != std::string::npos);

    const auto recovery_json = io::read_text_file(recovery_path.string());
    ASSERT_TRUE(recovery_json.ok());
    ASSERT_TRUE(recovery_json.value().find("hola.render.DeviceBackendRecoveryLog")
                != std::string::npos);

    const auto audit_json = io::read_text_file(audit_path.string());
    ASSERT_TRUE(audit_json.ok());
    ASSERT_TRUE(audit_json.value().find("hola.render.DeviceBackendAuditLog")
                != std::string::npos);

    std::filesystem::remove_all(temp_dir);
    registry.clear();
    return true;
}
