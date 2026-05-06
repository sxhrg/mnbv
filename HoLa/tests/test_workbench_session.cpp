#include "test_framework.h"

#include "hola/automation/task_queue.h"
#include "hola/automation/task_runner.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/ui/workbench_bridge.h"
#include "hola/ui/workbench_control_plane.h"
#include "hola/ui/workbench_session.h"

#include <filesystem>
#include <string>

using namespace hola;

TEST(automation_task_runner_processes_queued_task) {
    automation::TaskQueue queue;
    automation::TaskRunner runner(&queue);

    bool ran = false;
    bool saw_busy = false;

    runner.on_state_changed.connect([&](const automation::TaskRunnerSnapshot& snapshot) {
        if (snapshot.busy || snapshot.state == automation::TaskRunnerState::Busy) {
            saw_busy = true;
        }
    });

    ASSERT_TRUE(runner.start().ok());

    queue.enqueue(std::make_shared<automation::LambdaTask>(
        "proxy_task",
        [&](CancelTokenPtr cancel) -> Result<void> {
            (void)cancel;
            ran = true;
            return {};
        }));

    auto idle = runner.wait_until_idle(5000);
    ASSERT_TRUE(idle.ok());

    const auto snapshot = runner.snapshot();
    ASSERT_TRUE(ran);
    ASSERT_EQ(snapshot.pending_count, 0);
    ASSERT_EQ(snapshot.completed_count, 1);
    ASSERT_EQ(snapshot.failed_count, 0);
    ASSERT_TRUE(!snapshot.busy);
    ASSERT_TRUE(saw_busy);

    ASSERT_TRUE(runner.stop(true).ok());
    ASSERT_TRUE(!runner.running());
    return true;
}

TEST(workbench_session_registers_surface_and_commits_revision) {
    auto workbench = std::make_shared<ui::Workbench>();
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    InMemoryMetadataStore metadata;
    core::LifecycleKernel lifecycle;

    const auto temp_root = std::filesystem::temp_directory_path() / "hola_workbench_session_test";
    std::filesystem::remove_all(temp_root);
    std::filesystem::create_directories(temp_root);

    ui::WorkbenchSessionOptions options;
    options.workspace_key = "suite";
    options.governance_dir = (temp_root / "governance").string();

    ui::WorkbenchSession session(workbench, options);
    session.attach_registry(&registry);
    session.attach_metadata_store(&metadata);
    session.attach_lifecycle_kernel(&lifecycle);

    ui::WorkbenchBridgeContract contract;
    contract.contract_key = "browser.project_sync";
    contract.display_name = "Browser Project Sync";
    contract.endpoint_key = "project://browser";
    contract.target_module = "project";
    contract.workspace_key = options.workspace_key;
    contract.channel = ui::WorkbenchBridgeChannel::Project;
    contract.capabilities = ui::WorkbenchBridgeCapability::ReadProject |
                            ui::WorkbenchBridgeCapability::AuditMirror;

    ui::WorkbenchSurfaceDescriptor surface;
    surface.binding_key = "browser.surface";
    surface.module = "ui";
    surface.surface = "hola.workbench.browser";
    surface.kind = "panel";
    surface.primary_path = (temp_root / "browser.surface").string();
    surface.recovery_path = (temp_root / "browser.recovery").string();
    surface.tags = {"browser", "review"};
    surface.panel.panel_key = "browser";
    surface.panel.title = "Browser";
    surface.bridges.push_back({StableId::generate(), contract});

    auto panel_id = session.register_surface(surface);
    ASSERT_TRUE(panel_id.ok());

    auto binding = session.binding_for_panel(panel_id.value());
    ASSERT_TRUE(binding.has_value());
    ASSERT_EQ(binding->binding_key, "browser.surface");
    ASSERT_TRUE(metadata.has(panel_id.value(), "ui.workbench.session.binding_key"));
    ASSERT_TRUE(metadata.has(workbench->id(), "ui.workbench.session.binding_count"));

    const auto* panel = workbench->panel(panel_id.value());
    ASSERT_TRUE(panel != nullptr);
    ASSERT_EQ(panel->workspace_key, "suite");
    auto snapshot = workbench->capture_snapshot("session_workspace");
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(snapshot.value().workspace_key, "suite");

    ASSERT_EQ(lifecycle.session_fact("ui.workbench.surface"), "hola.workbench");
    ASSERT_EQ(lifecycle.session_fact("ui.workbench.workspace_key"), "suite");
    ASSERT_EQ(static_cast<i32>(lifecycle.session().workspace_entries.size()), 1);
    ASSERT_EQ(lifecycle.session().workspace_entries[0].binding_key, "browser.surface");

    const auto bridges = workbench->bridges_for_panel(panel_id.value());
    ASSERT_EQ(static_cast<i32>(bridges.size()), 1);

    ui::WorkbenchWorkflowRequest request;
    request.workflow_key = "register_browser";
    request.actor = "test";
    request.capture_governance_bundle = true;
    request.persist_governance_bundle = true;
    request.subject_ids.push_back(panel_id.value());

    auto workflow = session.begin_workflow(request);
    ASSERT_TRUE(workflow.ok());
    ASSERT_TRUE(workflow.value().active);

    auto revision = session.commit_workflow(workflow.value(), "registered browser surface");
    ASSERT_TRUE(revision.ok());
    ASSERT_EQ(revision.value().revision, 1);
    ASSERT_EQ(revision.value().workflow_key, "register_browser");
    ASSERT_EQ(revision.value().actor, "test");
    ASSERT_TRUE(!revision.value().bundle_path.empty());
    ASSERT_TRUE(std::filesystem::exists(revision.value().bundle_path));

    auto latest = session.latest_revision();
    ASSERT_TRUE(latest.has_value());
    ASSERT_EQ(latest->revision_id, revision.value().revision_id);
    ASSERT_TRUE(metadata.has(workbench->id(), "ui.workbench.session.revision_id"));

    ASSERT_TRUE(session.unregister_surface(panel_id.value()).ok());
    ASSERT_TRUE(!session.binding_for_panel(panel_id.value()).has_value());
    ASSERT_EQ(static_cast<i32>(lifecycle.session().workspace_entries.size()), 0);

    std::filesystem::remove_all(temp_root);
    registry.clear();
    return true;
}

TEST(workbench_control_plane_load_delivery_package_restores_history_and_snapshot_state) {
    const auto temp_root = std::filesystem::temp_directory_path() / "hola_workbench_control_plane_test";
    std::filesystem::remove_all(temp_root);
    std::filesystem::create_directories(temp_root);

    auto source_workbench = std::make_shared<ui::Workbench>();
    InMemoryMetadataStore source_metadata;

    ui::WorkbenchControlPlaneOptions source_options;
    source_options.session_options.workspace_key = "suite";
    source_options.session_options.governance_dir = (temp_root / "governance_source").string();
    source_options.delivery_dir = (temp_root / "delivery_source").string();

    ui::WorkbenchControlPlane source_control_plane(source_workbench, source_options);
    source_control_plane.attach_metadata_store(&source_metadata);

    ui::WorkbenchManifest manifest;
    manifest.manifest_key = "review_suite";
    manifest.display_name = "Review Suite";
    manifest.workspace_key = "suite";
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.persist_governance_bundle = true;

    ui::WorkbenchManifestSurface surface;
    surface.binding_key = "browser.surface";
    surface.primary_path = (temp_root / "browser.surface").string();
    surface.recovery_path = (temp_root / "browser.recovery").string();
    surface.panel.panel_key = "browser";
    surface.panel.title = "Browser";
    manifest.surfaces.push_back(surface);

    auto deployment = source_control_plane.deploy_manifest(manifest, "seed package state");
    ASSERT_TRUE(deployment.ok());

    auto bundle = source_control_plane.capture_delivery_bundle();
    ASSERT_TRUE(bundle.ok());
    ASSERT_TRUE(bundle.value().deployment.has_value());
    ASSERT_EQ(static_cast<i32>(bundle.value().revisions.size()), 1);
    ASSERT_EQ(static_cast<i32>(bundle.value().bindings.size()), 1);

    const auto package_path = temp_root / "review_suite_delivery.hola";
    auto saved_path = source_control_plane.save_delivery_package(bundle.value(), package_path.string());
    ASSERT_TRUE(saved_path.ok());
    ASSERT_TRUE(std::filesystem::exists(saved_path.value()));

    auto restored_workbench = std::make_shared<ui::Workbench>();
    InMemoryMetadataStore restored_metadata;

    ui::WorkbenchControlPlaneOptions restored_options;
    restored_options.session_options.workspace_key = "suite";
    restored_options.session_options.governance_dir = (temp_root / "governance_restored").string();
    restored_options.delivery_dir = (temp_root / "delivery_restored").string();

    ui::WorkbenchControlPlane restored_control_plane(restored_workbench, restored_options);
    restored_control_plane.attach_metadata_store(&restored_metadata);

    auto loaded = restored_control_plane.load_delivery_package(saved_path.value(), true, false);
    ASSERT_TRUE(loaded.ok());
    ASSERT_TRUE(loaded.value().deployment.has_value());
    ASSERT_TRUE(loaded.value().manifest.has_value());

    const auto snapshot = restored_control_plane.snapshot();
    ASSERT_EQ(snapshot.manifest_count, 1);
    ASSERT_EQ(snapshot.deployment_count, 1);
    ASSERT_EQ(snapshot.revision_count, 1);
    ASSERT_EQ(snapshot.binding_count, 1);
    ASSERT_EQ(static_cast<i32>(restored_workbench->panels().size()), 1);
    ASSERT_TRUE(restored_control_plane.session().binding_by_key("browser.surface").has_value());
    ASSERT_TRUE(restored_metadata.has(restored_workbench->id(),
                                      "ui.workbench.control_plane.last_deployment_id"));
    ASSERT_TRUE(restored_metadata.has(restored_workbench->id(),
                                      "ui.workbench.session.revision_id"));

    auto latest_revision = restored_control_plane.session().latest_revision();
    ASSERT_TRUE(latest_revision.has_value());
    ASSERT_EQ(latest_revision->revision_id, bundle.value().revisions.back().revision_id);

    auto latest_deployment = restored_control_plane.manifest_controller().latest_deployment();
    ASSERT_TRUE(latest_deployment.has_value());
    ASSERT_EQ(latest_deployment->deployment_id, deployment.value().deployment_id);
    ASSERT_EQ(latest_deployment->manifest_key, manifest.manifest_key);

    auto loaded_again = restored_control_plane.load_delivery_package(saved_path.value(), true, false);
    ASSERT_TRUE(loaded_again.ok());
    const auto snapshot_again = restored_control_plane.snapshot();
    ASSERT_EQ(snapshot_again.manifest_count, 1);
    ASSERT_EQ(snapshot_again.deployment_count, 1);
    ASSERT_EQ(snapshot_again.revision_count, 1);
    ASSERT_EQ(snapshot_again.binding_count, 1);

    std::filesystem::remove_all(temp_root);
    return true;
}
