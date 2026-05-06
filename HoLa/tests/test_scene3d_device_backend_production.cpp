#include "test_framework.h"

#include "hola/core/object_registry.h"
#include "hola/node/object_model.h"
#include "hola/render/device_backend_capability.h"
#include "hola/scene3d/device_backend_production.h"

using namespace hola;
using namespace hola::scene3d;

namespace {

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

} // namespace

TEST(scene3d_device_backend_production_commit_syncs_workspace_and_module_state) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    core::LifecycleKernel lifecycle;
    render::DeviceBackendCapabilityConfig config;
    config.lifecycle = &lifecycle;

    auto runtime_created = render::DeviceBackendProductionRuntime::create(
        "Scene3D Device Backend Runtime",
        config);
    ASSERT_TRUE(runtime_created.ok());

    auto runtime = std::move(runtime_created.value());
    DeviceBackendProductionSession session(&runtime, &lifecycle);

    RenderSettings settings;
    settings.width = 2560;
    settings.height = 1440;
    settings.ambient_light = 0.2f;
    settings.wireframe = false;

    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    const StableId scene_object_id = StableId::generate();
    const auto route = make_test_route(project_id, timeline_id, history_id, delivery_id);

    DeviceBackendWorkflowRequest request;
    request.kind = DeviceBackendWorkflowKind::Activation;
    request.actor = "tester";
    request.summary = "scene3d device backend commit";
    request.run_diagnostics_on_commit = true;
    request.activate_on_commit = true;
    request.binding.name = "Scene3D Playback";
    request.binding.settings = settings;
    request.binding.time = Rational(1001, 24000);
    request.binding.execution_mode = "preview";
    request.binding.route = route;
    request.binding.scene_object_id = scene_object_id;

    auto workflow = session.begin_workflow(request);
    ASSERT_TRUE(workflow.ok());

    auto commit = session.commit_workflow(workflow.value());
    ASSERT_TRUE(commit.ok());
    ASSERT_TRUE(commit.value().status.ok());
    ASSERT_EQ(commit.value().profile_id, commit.value().snapshot.profile_id);
    ASSERT_TRUE(commit.value().snapshot.workspace.has_value());
    ASSERT_TRUE(commit.value().snapshot.production.has_value());
    ASSERT_TRUE(commit.value().snapshot.profile.has_value());
    ASSERT_TRUE(commit.value().snapshot.governance.has_value());
    ASSERT_TRUE(commit.value().snapshot.active_selection.has_value());
    ASSERT_TRUE(commit.value().snapshot.lifecycle_route.has_value());
    ASSERT_TRUE(commit.value().binding.has_value());
    ASSERT_EQ(commit.value().binding->name, std::string("Scene3D Playback"));
    ASSERT_EQ(commit.value().binding->actor, std::string("tester"));
    ASSERT_EQ(commit.value().binding->summary, std::string("scene3d device backend commit"));
    ASSERT_EQ(commit.value().binding->time, Rational(1001, 24000));
    ASSERT_EQ(commit.value().binding->execution_mode, std::string("preview"));
    ASSERT_EQ(commit.value().snapshot.lifecycle_route->project.object_id, project_id);
    ASSERT_EQ(commit.value().snapshot.lifecycle_route->timeline.object_id, timeline_id);
    ASSERT_EQ(static_cast<i32>(commit.value().snapshot.bridges.size()), 1);
    ASSERT_TRUE(commit.value().synced_workspace_entry);
    ASSERT_TRUE(commit.value().synced_session_facts);
    ASSERT_TRUE(commit.value().published_module_record);
    ASSERT_TRUE(commit.value().snapshot.module_state == core::ModuleAssemblyState::Ready
                || commit.value().snapshot.module_state == core::ModuleAssemblyState::Degraded);

    const auto entry = session.describe_workspace_entry();
    ASSERT_EQ(entry.profile_count, 1);
    ASSERT_EQ(entry.bridge_count, 1);
    ASSERT_TRUE(entry.has_active_selection);

    ASSERT_EQ(static_cast<i32>(lifecycle.session().workspace_entries.size()), 1);
    ASSERT_EQ(lifecycle.session().workspace_entries.front().module, std::string("scene3d"));
    ASSERT_EQ(lifecycle.session_fact("scene3d.device_backend.profile_count"), std::string("1"));
    ASSERT_EQ(
        lifecycle.session_fact("scene3d.device_backend.profile_id"),
        commit.value().profile_id.to_string());

    const auto module_record = lifecycle.module_record("scene3d.device_backend");
    ASSERT_TRUE(module_record.has_value());
    ASSERT_EQ(module_record->module, std::string("scene3d"));
    ASSERT_EQ(module_record->component, std::string("device_backend"));

    registry.clear();
    return true;
}

TEST(scene3d_device_backend_production_rollback_restores_checkpointed_profile) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    core::LifecycleKernel lifecycle;
    render::DeviceBackendCapabilityConfig config;
    config.lifecycle = &lifecycle;

    auto runtime_created = render::DeviceBackendProductionRuntime::create(
        "Scene3D Device Backend Rollback",
        config);
    ASSERT_TRUE(runtime_created.ok());

    auto runtime = std::move(runtime_created.value());
    DeviceBackendProductionSession session(&runtime, &lifecycle);

    RenderSettings initial_settings;
    initial_settings.width = 1280;
    initial_settings.height = 720;
    initial_settings.ambient_light = 0.15f;

    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    const StableId scene_object_id = StableId::generate();
    const auto route = make_test_route(project_id, timeline_id, history_id, delivery_id);

    render::DeviceBackendScene3DBindingRequest binding_request;
    binding_request.name = "Scene3D Rollback";
    binding_request.settings = initial_settings;
    binding_request.route = route;
    binding_request.scene_object_id = scene_object_id;
    binding_request.actor = "tester";
    binding_request.summary = "initial bind";

    auto initial_binding = runtime.bind_scene3d_profile(binding_request);
    ASSERT_TRUE(initial_binding.ok());
    ASSERT_TRUE(runtime.activate_profile(
        initial_binding.value().profile_id,
        false,
        "tester",
        "activate baseline").ok());

    DeviceBackendWorkflowRequest workflow_request;
    workflow_request.actor = "tester";
    workflow_request.summary = "scene3d rollback checkpoint";
    workflow_request.binding.profile_id = initial_binding.value().profile_id;
    workflow_request.binding.name = "Scene3D Rollback";
    workflow_request.binding.settings = initial_settings;
    workflow_request.binding.route = route;
    workflow_request.binding.scene_object_id = scene_object_id;

    auto workflow = session.begin_workflow(workflow_request);
    ASSERT_TRUE(workflow.ok());
    ASSERT_TRUE(workflow.value().baseline_recovery_id.has_value());

    RenderSettings mutated_settings = initial_settings;
    mutated_settings.width = 3840;
    mutated_settings.height = 2160;
    mutated_settings.ambient_light = 0.45f;

    binding_request.profile_id = initial_binding.value().profile_id;
    binding_request.settings = mutated_settings;
    binding_request.summary = "mutate profile";
    binding_request.stage_update = false;
    auto mutated = runtime.bind_scene3d_profile(binding_request);
    ASSERT_TRUE(mutated.ok());
    ASSERT_TRUE(runtime.activate_profile(
        initial_binding.value().profile_id,
        false,
        "tester",
        "activate mutation").ok());

    const auto mutated_profile = runtime.document()->profile(initial_binding.value().profile_id);
    ASSERT_TRUE(mutated_profile.has_value());
    ASSERT_EQ(mutated_profile->intent.target_width, 3840);
    ASSERT_EQ(mutated_profile->intent.target_height, 2160);

    auto rollback_status = session.rollback_workflow(workflow.value(), "scene3d rollback");
    ASSERT_TRUE(rollback_status.ok());

    const auto restored_profile = runtime.document()->profile(initial_binding.value().profile_id);
    ASSERT_TRUE(restored_profile.has_value());
    ASSERT_EQ(restored_profile->intent.target_width, 1280);
    ASSERT_EQ(restored_profile->intent.target_height, 720);
    ASSERT_EQ(
        lifecycle.session_fact("scene3d.device_backend.profile_id"),
        initial_binding.value().profile_id.to_string());

    registry.clear();
    return true;
}

TEST(scene3d_device_backend_batch_workflow_enqueues_pending_batch) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    core::LifecycleKernel lifecycle;
    render::DeviceBackendCapabilityConfig config;
    config.lifecycle = &lifecycle;

    auto runtime_created = render::DeviceBackendProductionRuntime::create(
        "Scene3D Device Backend Batch Queue",
        config);
    ASSERT_TRUE(runtime_created.ok());

    auto runtime = std::move(runtime_created.value());
    DeviceBackendProductionSession session(&runtime, &lifecycle);

    RenderSettings settings;
    settings.width = 1920;
    settings.height = 1080;
    settings.wireframe = false;

    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    const StableId scene_object_id = StableId::generate();
    const auto route = make_test_route(project_id, timeline_id, history_id, delivery_id);

    DeviceBackendWorkflowRequest request;
    request.kind = DeviceBackendWorkflowKind::BatchSubmission;
    request.actor = "tester";
    request.summary = "scene3d batch queue";
    request.activate_on_commit = false;
    request.batch_name = "scene3d delivery batch";
    request.binding.name = "Scene3D Batch Queue";
    request.binding.settings = settings;
    request.binding.route = route;
    request.binding.scene_object_id = scene_object_id;

    auto workflow = session.begin_workflow(request);
    ASSERT_TRUE(workflow.ok());

    auto commit = session.commit_workflow(workflow.value());
    ASSERT_TRUE(commit.ok());
    ASSERT_TRUE(commit.value().status.ok());
    ASSERT_TRUE(commit.value().batch_task_id.has_value());
    ASSERT_TRUE(commit.value().batch_record.has_value());
    ASSERT_EQ(commit.value().batch_record->name, std::string("scene3d delivery batch"));
    ASSERT_EQ(commit.value().batch_record->state, render::DeviceBackendBatchState::Pending);
    ASSERT_EQ(static_cast<i32>(commit.value().batch_record->profile_ids.size()), 1);
    ASSERT_EQ(commit.value().batch_record->profile_ids.front(), commit.value().profile_id);
    ASSERT_TRUE(!commit.value().processed_background_tasks);
    ASSERT_TRUE(commit.value().snapshot.production.has_value());
    ASSERT_EQ(static_cast<i32>(commit.value().snapshot.production->pending_tasks.size()), 1);
    ASSERT_EQ(static_cast<i32>(commit.value().snapshot.production->completed_tasks.size()), 0);
    ASSERT_EQ(lifecycle.session_fact("scene3d.device_backend.pending_task_count"), std::string("1"));
    ASSERT_EQ(lifecycle.session_fact("scene3d.device_backend.failed_task_count"), std::string("0"));

    registry.clear();
    return true;
}

TEST(scene3d_device_backend_batch_workflow_processes_background_tasks_on_commit) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    core::LifecycleKernel lifecycle;
    render::DeviceBackendCapabilityConfig config;
    config.lifecycle = &lifecycle;

    auto runtime_created = render::DeviceBackendProductionRuntime::create(
        "Scene3D Device Backend Batch Execute",
        config);
    ASSERT_TRUE(runtime_created.ok());

    auto runtime = std::move(runtime_created.value());
    DeviceBackendProductionSession session(&runtime, &lifecycle);

    RenderSettings settings;
    settings.width = 2560;
    settings.height = 1440;
    settings.ambient_light = 0.2f;

    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    const StableId scene_object_id = StableId::generate();
    const auto route = make_test_route(project_id, timeline_id, history_id, delivery_id);

    DeviceBackendWorkflowRequest request;
    request.kind = DeviceBackendWorkflowKind::BatchSubmission;
    request.actor = "tester";
    request.summary = "scene3d batch execute";
    request.activate_on_commit = false;
    request.run_diagnostics_on_commit = true;
    request.process_background_tasks_on_commit = true;
    request.batch_name = "scene3d immediate batch";
    request.binding.name = "Scene3D Batch Execute";
    request.binding.settings = settings;
    request.binding.route = route;
    request.binding.scene_object_id = scene_object_id;

    auto workflow = session.begin_workflow(request);
    ASSERT_TRUE(workflow.ok());

    auto commit = session.commit_workflow(workflow.value());
    ASSERT_TRUE(commit.ok());
    ASSERT_TRUE(commit.value().status.ok());
    ASSERT_TRUE(commit.value().batch_task_id.has_value());
    ASSERT_TRUE(commit.value().batch_record.has_value());
    ASSERT_TRUE(commit.value().processed_background_tasks);
    ASSERT_EQ(commit.value().batch_record->state, render::DeviceBackendBatchState::Completed);
    ASSERT_EQ(commit.value().batch_record->completed_profiles, 1);
    ASSERT_EQ(commit.value().batch_record->failed_profiles, 0);
    ASSERT_TRUE(commit.value().batch_record->run_diagnostics);
    ASSERT_TRUE(commit.value().snapshot.production.has_value());
    ASSERT_EQ(static_cast<i32>(commit.value().snapshot.production->pending_tasks.size()), 0);
    ASSERT_EQ(static_cast<i32>(commit.value().snapshot.production->completed_tasks.size()), 1);
    ASSERT_EQ(lifecycle.session_fact("scene3d.device_backend.pending_task_count"), std::string("0"));
    ASSERT_EQ(lifecycle.session_fact("scene3d.device_backend.profile_count"), std::string("1"));

    registry.clear();
    return true;
}
