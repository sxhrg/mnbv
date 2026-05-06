#include "hola/automation/script_api.h"
#include "hola/automation/task_queue.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/ui/workbench_control_plane.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <variant>

using namespace hola;
using namespace hola::automation;
using namespace hola::ui;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_contains(std::string_view text,
                      std::string_view needle,
                      const std::string& message) {
    if (text.find(needle) == std::string_view::npos) {
        fail(message + " | missing: " + std::string(needle));
    }
}

void require_ok(const Status& status, const std::string& message) {
    if (!status.ok()) {
        fail(message + ": " + status.to_string());
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

std::string require_string(Result<ScriptValue> result, const std::string& message) {
    auto value = require_ok(std::move(result), message);
    if (!std::holds_alternative<std::string>(value)) {
        fail(message + ": expected string result");
    }
    return std::get<std::string>(std::move(value));
}

bool require_bool(Result<ScriptValue> result, const std::string& message) {
    auto value = require_ok(std::move(result), message);
    if (!std::holds_alternative<bool>(value)) {
        fail(message + ": expected bool result");
    }
    return std::get<bool>(value);
}

i64 require_metadata_i64(IMetadataStore& store,
                         const StableId& object_id,
                         std::string_view key,
                         const std::string& message) {
    auto value = require_ok(store.get(object_id, key), message);
    if (!std::holds_alternative<i64>(value)) {
        fail(message + ": expected i64 metadata value");
    }
    return std::get<i64>(value);
}

std::string require_metadata_string(IMetadataStore& store,
                                    const StableId& object_id,
                                    std::string_view key,
                                    const std::string& message) {
    auto value = require_ok(store.get(object_id, key), message);
    if (!std::holds_alternative<std::string>(value)) {
        fail(message + ": expected string metadata value");
    }
    return std::get<std::string>(std::move(value));
}

std::string json_string_array(std::initializer_list<std::string_view> values) {
    std::string json = "[";
    bool first = true;
    for (const auto value : values) {
        if (!first) {
            json += ",";
        }
        first = false;
        json += "\"";
        json += std::string(value);
        json += "\"";
    }
    json += "]";
    return json;
}

std::string json_string_map(
    std::initializer_list<std::pair<std::string_view, std::string_view>> values) {
    std::string json = "{";
    bool first = true;
    for (const auto& [key, value] : values) {
        if (!first) {
            json += ",";
        }
        first = false;
        json += "\"";
        json += std::string(key);
        json += "\":\"";
        json += std::string(value);
        json += "\"";
    }
    json += "}";
    return json;
}

std::string make_stale_binding_metadata_json(const StableId& entry_id,
                                             std::string_view workspace_key,
                                             std::string_view binding_key,
                                             std::string_view panel_key) {
    return std::string("{\"workspace_key\":\"") + std::string(workspace_key) +
        "\",\"entry_id\":\"" + entry_id.to_string() +
        "\",\"binding_key\":\"" + std::string(binding_key) +
        "\",\"module\":\"ui\",\"surface\":\"hola.workbench.panel\",\"kind\":\"panel\"" +
        ",\"primary_path\":\"workbench/stale.hola\"" +
        ",\"recovery_path\":\"recovery/stale.hola.autosave\"" +
        ",\"modified\":false,\"restore_on_launch\":true,\"last_sync_ms\":1,\"layout_revision\":1" +
        ",\"panel_key\":\"" + std::string(panel_key) + "\"}";
}

WorkbenchSurfaceDescriptor make_surface(std::string_view panel_key,
                                        std::string_view title,
                                        std::string_view binding_key,
                                        std::string_view primary_path,
                                        std::string_view recovery_path) {
    WorkbenchSurfaceDescriptor descriptor;
    descriptor.panel.panel_key = std::string(panel_key);
    descriptor.panel.title = std::string(title);
    descriptor.binding_key = std::string(binding_key);
    descriptor.primary_path = std::string(primary_path);
    descriptor.recovery_path = std::string(recovery_path);
    descriptor.tags = {"smoke", "script_api", std::string(panel_key)};
    return descriptor;
}

WorkbenchSurfaceDescriptor make_surface() {
    return make_surface("primary",
                        "Primary",
                        "primary.panel",
                        "workbench/primary.hola",
                        "recovery/primary.hola.autosave");
}

WorkbenchManifest make_manifest() {
    WorkbenchManifest manifest;
    manifest.manifest_key = "script.layout";
    manifest.display_name = "Script Layout";
    manifest.workspace_key = "script_api_batch_smoke";
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;
    manifest.tags = {"smoke", "script_api", "manifest"};

    WorkbenchManifestSurface surface;
    surface.panel.panel_key = "manifest.panel";
    surface.panel.title = "Manifest Panel";
    surface.panel.workspace_key = manifest.workspace_key;
    surface.initial_placement = WorkbenchDockPlacement::Floating;
    surface.binding_key = "manifest.panel.binding";
    surface.primary_path = "workbench/manifest.panel.hola";
    surface.recovery_path = "recovery/manifest.panel.hola.autosave";
    surface.tags = {"smoke", "script_api", "manifest.panel"};
    manifest.surfaces.push_back(std::move(surface));
    return manifest;
}

} // namespace

int main() {
    ObjectRegistry& registry = ObjectRegistry::instance();
    registry.clear();

    WorkbenchOptions workbench_options;
    workbench_options.workspace_key = "script_api_batch_smoke";
    auto workbench = std::make_shared<Workbench>(workbench_options);

    WorkbenchControlPlaneOptions control_plane_options;
    control_plane_options.workbench_options = workbench_options;
    control_plane_options.session_options.workspace_key = workbench_options.workspace_key;

    WorkbenchControlPlane control_plane(workbench, control_plane_options);

    InMemoryMetadataStore metadata_store;
    core::LifecycleKernel lifecycle;
    TaskQueue queue;

    control_plane.attach_registry(&registry);
    control_plane.attach_metadata_store(&metadata_store);
    control_plane.attach_lifecycle_kernel(&lifecycle);
    control_plane.attach_task_queue(&queue);

    const StableId panel_id =
        require_ok(control_plane.register_surface(make_surface()),
                   "register primary surface");

    ScriptAPI& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();
    control_plane.register_script_api(api);

    require(api.has("workbench.list_batch_templates"),
            "script api should expose list_batch_templates");
    require(api.has("workbench.enqueue_batch"),
            "script api should expose enqueue_batch");
    require(api.has("workbench.runner_snapshot"),
            "script api should expose runner_snapshot");
    require(api.has("workbench.list_tasks"),
            "script api should expose list_tasks");
    require(api.has("workbench.get_task"),
            "script api should expose get_task");
    require(api.has("workbench.wait_task"),
            "script api should expose wait_task");
    require(api.has("workbench.forget_task"),
            "script api should expose forget_task");
    require(api.has("workbench.start_background_processing"),
            "script api should expose start_background_processing");
    require(api.has("workbench.stop_background_processing"),
            "script api should expose stop_background_processing");
    require(api.has("workbench.wait_background_idle"),
            "script api should expose wait_background_idle");
    require(api.has("workbench.cancel_active_background_task"),
            "script api should expose cancel_active_background_task");
    require(api.has("workbench.capture_scene"),
            "script api should expose capture_scene");
    require(api.has("workbench.switch_scene"),
            "script api should expose switch_scene");
    require(api.has("workbench.active_scene"),
            "script api should expose active_scene");
    require(api.has("workbench.active_scene_key"),
            "script api should expose active_scene_key");
    require(api.has("workbench.restore_active_scene"),
            "script api should expose restore_active_scene");
    require(api.has("workbench.list_bindings"),
            "script api should expose list_bindings");
    require(api.has("workbench.get_binding"),
            "script api should expose get_binding");
    require(api.has("workbench.import_lifecycle_bindings"),
            "script api should expose import_lifecycle_bindings");
    require(api.has("workbench.list_revisions"),
            "script api should expose list_revisions");
    require(api.has("workbench.latest_revision"),
            "script api should expose latest_revision");
    require(api.has("workbench.list_manifests"),
            "script api should expose list_manifests");
    require(api.has("workbench.get_manifest"),
            "script api should expose get_manifest");
    require(api.has("workbench.upsert_manifest"),
            "script api should expose upsert_manifest");
    require(api.has("workbench.remove_manifest"),
            "script api should expose remove_manifest");
    require(api.has("workbench.deploy_manifest"),
            "script api should expose deploy_manifest");
    require(api.has("workbench.list_deployments"),
            "script api should expose list_deployments");
    require(api.has("workbench.latest_deployment"),
            "script api should expose latest_deployment");

    const auto template_catalog =
        require_string(api.call("workbench.list_batch_templates", {}),
                       "list_batch_templates");
    require_contains(template_catalog,
                     "\"template_count\":4",
                     "template catalog should expose built-in template count");
    require_contains(template_catalog,
                     "\"template_key\":\"rename_sequence\"",
                     "template catalog should expose rename_sequence");
    require_contains(template_catalog,
                     "\"name\":\"start_number\"",
                     "template catalog should expose variable metadata");

    const auto primary_binding_list =
        require_string(api.call("workbench.list_bindings", {}),
                       "list_bindings after primary register");
    require_contains(primary_binding_list,
                     "\"binding_count\":1",
                     "binding list should expose the primary binding");
    require_contains(primary_binding_list,
                     "\"binding_key\":\"primary.panel\"",
                     "binding list should include the primary binding key");
    require_contains(primary_binding_list,
                     "\"panel_key\":\"primary\"",
                     "binding list should include the primary panel key");

    const auto primary_binding_json =
        require_string(api.call("workbench.get_binding", {std::string("primary.panel")}),
                       "get_binding primary");
    require_contains(primary_binding_json,
                     "\"panel_id\":\"" + panel_id.to_string() + "\"",
                     "get_binding should expose the primary panel id");
    require_contains(primary_binding_json,
                     "\"primary_path\":\"workbench/primary.hola\"",
                     "get_binding should expose the primary path");
    require_contains(primary_binding_json,
                     "\"workspace_key\":\"script_api_batch_smoke\"",
                     "get_binding should expose the binding cache workspace");

    const auto initial_tasks =
        require_string(api.call("workbench.list_tasks", {}),
                       "list_tasks before enqueue");
    require_contains(initial_tasks,
                     "\"task_count\":0",
                     "task list should start empty");

    const auto initial_runner =
        require_string(api.call("workbench.runner_snapshot", {}),
                       "runner_snapshot before start");
    require_contains(initial_runner,
                     "\"state\":\"stopped\"",
                     "runner should start stopped");
    require_contains(initial_runner,
                     "\"running\":false",
                     "runner should start not running");

    require(require_bool(api.call("workbench.start_background_processing", {}),
                         "start_background_processing"),
            "start_background_processing should return true");
    std::this_thread::sleep_for(std::chrono::milliseconds(30));

    const auto started_runner =
        require_string(api.call("workbench.runner_snapshot", {}),
                       "runner_snapshot after start");
    require_contains(started_runner,
                     "\"running\":true",
                     "runner should report running after start");

    const std::string scope_panel_keys = json_string_array({"primary"});
    const std::string input_files = json_string_array({"shots/a.exr", "shots/b.exr"});
    const std::string variables = json_string_map({
        {"prefix", "plate_"},
        {"start_number", "1001"},
    });

    const std::string task_id_text =
        require_string(api.call("workbench.enqueue_batch",
                                {std::string("rename_sequence"),
                                 std::string("Script Batch Task"),
                                 std::string("script.batch"),
                                 scope_panel_keys,
                                 input_files,
                                 variables,
                                 true,
                                 std::string("script.batch.workflow")}),
                       "enqueue_batch");
    const StableId task_id =
        require_ok(StableId::parse(task_id_text, "workbench_script_api_batch_runtime_smoke"),
                   "parse enqueued task id");

    const auto queued_tasks =
        require_string(api.call("workbench.list_tasks", {}),
                       "list_tasks after enqueue");
    require_contains(queued_tasks,
                     task_id_text,
                     "task list should expose the enqueued task id");
    require_contains(queued_tasks,
                     "\"batch_key\":\"script.batch\"",
                     "task list should expose the batch key");

    const auto task_after_enqueue =
        require_string(api.call("workbench.get_task", {task_id_text}),
                       "get_task after enqueue");
    require_contains(task_after_enqueue,
                     task_id_text,
                     "get_task should expose the enqueued task id");
    require_contains(task_after_enqueue,
                     "\"name\":\"Script Batch Task\"",
                     "get_task should expose the task name");

    require(require_bool(api.call("workbench.wait_background_idle", {2000}),
                         "wait_background_idle"),
            "wait_background_idle should return true");

    const auto completed_runner =
        require_string(api.call("workbench.runner_snapshot", {}),
                       "runner_snapshot after wait");
    require_contains(completed_runner,
                     "\"state\":\"idle\"",
                     "runner should settle to idle after completion");
    require_contains(completed_runner,
                     "\"pending_count\":0",
                     "runner should drain all pending tasks");
    require_contains(completed_runner,
                     "\"completed_count\":1",
                     "runner should report one completed task");
    require_contains(completed_runner,
                     "\"busy\":false",
                     "runner should not stay busy after completion");

    const auto completed_tasks =
        require_string(api.call("workbench.list_tasks", {}),
                       "list_tasks after completion");
    require_contains(completed_tasks,
                     "\"name\":\"Script Batch Task\"",
                     "completed task list should preserve the task name");
    require_contains(completed_tasks,
                     "\"state\":\"completed\"",
                     "completed task list should expose completed state");

    const auto waited_task =
        require_string(api.call("workbench.wait_task", {task_id_text, 0}),
                       "wait_task after completion");
    require_contains(waited_task,
                     "\"state\":\"completed\"",
                     "wait_task should return the terminal task state");
    require_contains(waited_task,
                     "\"batch_key\":\"script.batch\"",
                     "wait_task should preserve the batch key");

    const auto* completed_task = workbench->task(task_id);
    require(completed_task != nullptr, "workbench should retain the completed task");
    require(completed_task->state == WorkbenchTaskState::Completed,
            "completed task should reach completed state");
    require(completed_task->scope_panel_ids.size() == 1 &&
                completed_task->scope_panel_ids.front() == panel_id,
            "completed task should preserve the scoped panel id");

    require_metadata_string(metadata_store,
                            task_id,
                            "ui.workbench.batch_key",
                            "task batch_key metadata");
    require(require_metadata_string(metadata_store,
                                    task_id,
                                    "ui.workbench.batch_key",
                                    "task batch_key metadata should exist") == "script.batch",
            "task metadata should mirror the batch key");
    require(require_metadata_i64(metadata_store,
                                 task_id,
                                 "ui.workbench.state",
                                 "task state metadata should exist") ==
                static_cast<i64>(WorkbenchTaskState::Completed),
            "task metadata should mirror completed state");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.control_plane.runner_state",
                                    "runner state metadata should exist") == "idle",
            "workbench metadata should mirror idle runner state");
    require(require_metadata_i64(metadata_store,
                                 workbench->id(),
                                 "ui.workbench.control_plane.task_count",
                                 "control plane task count metadata should exist") == 1,
            "workbench metadata should mirror task count");
    require(lifecycle.session_fact("ui.workbench.control_plane.runner_state") == "idle",
            "lifecycle should mirror idle runner state");

    auto cancel_idle = api.call("workbench.cancel_active_background_task",
                                {std::string("smoke cancel idle")});
    require(!cancel_idle.ok(),
            "cancel_active_background_task should fail when no task is active");
    require(cancel_idle.error().code() == StatusCode::FailedPrecondition,
            "cancel_active_background_task should fail with failed_precondition when idle");

    require(require_bool(api.call("workbench.forget_task", {task_id_text}),
                         "forget_task on completed task"),
            "forget_task should return true for a completed task");
    require(workbench->task(task_id) == nullptr,
            "forget_task should remove the completed task from the workbench");

    auto missing_task = api.call("workbench.get_task", {task_id_text});
    require(!missing_task.ok(),
            "get_task should fail after a task is forgotten");
    require(missing_task.error().code() == StatusCode::NotFound,
            "get_task after forget should return not_found");

    const auto tasks_after_forget =
        require_string(api.call("workbench.list_tasks", {}),
                       "list_tasks after forget");
    require_contains(tasks_after_forget,
                     "\"task_count\":0",
                     "forget_task should remove the task from list_tasks");

    require(require_bool(api.call("workbench.stop_background_processing", {true}),
                         "stop_background_processing"),
            "stop_background_processing should return true");
    std::this_thread::sleep_for(std::chrono::milliseconds(30));

    const std::string queued_task_id_text =
        require_string(api.call("workbench.enqueue_batch",
                                {std::string("rename_sequence"),
                                 std::string("Queued Task"),
                                 std::string("script.batch.queued"),
                                 scope_panel_keys,
                                 input_files,
                                 variables,
                                 true,
                                 std::string("script.batch.queued.workflow")}),
                       "enqueue_batch while runner is stopped");

    auto wait_queued = api.call("workbench.wait_task", {queued_task_id_text, 0});
    require(!wait_queued.ok(),
            "wait_task should time out immediately for a queued task");
    require(wait_queued.error().code() == StatusCode::DeadlineExceeded,
            "wait_task queued timeout should return deadline_exceeded");

    auto forget_queued = api.call("workbench.forget_task", {queued_task_id_text});
    require(!forget_queued.ok(),
            "forget_task should reject non-terminal tasks");
    require(forget_queued.error().code() == StatusCode::FailedPrecondition,
            "forget_task should protect queued tasks from being orphaned");

    const auto queued_task_after_guard =
        require_string(api.call("workbench.get_task", {queued_task_id_text}),
                       "get_task for queued task");
    require_contains(queued_task_after_guard,
                     "\"state\":\"queued\"",
                     "queued task should remain visible after forget guard");

    require(require_bool(api.call("workbench.start_background_processing", {}),
                         "restart background processing"),
            "restart background processing should return true");
    require(require_bool(api.call("workbench.wait_background_idle", {2000}),
                         "wait_background_idle for queued task"),
            "restarted runner should drain the queued task");
    require(require_bool(api.call("workbench.forget_task", {queued_task_id_text}),
                         "forget queued task after completion"),
            "forget_task should succeed after the queued task completes");
    require(require_bool(api.call("workbench.stop_background_processing", {true}),
                         "stop_background_processing after restart"),
            "stop_background_processing after restart should return true");
    std::this_thread::sleep_for(std::chrono::milliseconds(30));

    const auto stopped_runner =
        require_string(api.call("workbench.runner_snapshot", {}),
                       "runner_snapshot after stop");
    require_contains(stopped_runner,
                     "\"state\":\"stopped\"",
                     "runner should stop cleanly");
    require_contains(stopped_runner,
                     "\"running\":false",
                     "runner should report not running after stop");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.control_plane.runner_state",
                                    "runner state metadata after stop should exist") == "stopped",
            "workbench metadata should mirror stopped runner state");

    auto secondary_surface = make_surface("secondary",
                                          "Secondary",
                                          "secondary.panel",
                                          "workbench/secondary.hola",
                                          "recovery/secondary.hola.autosave");
    secondary_surface.initial_placement = WorkbenchDockPlacement::Right;
    secondary_surface.relative_panel_key = "primary";
    secondary_surface.split_ratio = 0.35f;
    const StableId secondary_panel_id =
        require_ok(control_plane.register_surface(secondary_surface),
                   "register secondary surface with runtime right-dock placement");

    const auto dual_binding_list =
        require_string(api.call("workbench.list_bindings", {}),
                       "list_bindings after secondary register");
    require_contains(dual_binding_list,
                     "\"binding_count\":2",
                     "binding list should expose both registered bindings");
    require_contains(dual_binding_list,
                     "\"binding_key\":\"secondary.panel\"",
                     "binding list should include the secondary binding key");

    const auto focus_secondary =
        require_string(api.call("workbench.focus_panel",
                                {std::string("secondary"),
                                 std::string("Focus secondary for revision smoke"),
                                 std::string("script.focus.secondary"),
                                 std::string("script")}),
                       "focus_panel secondary for revision smoke");
    require_contains(focus_secondary,
                     "\"panel_key\":\"secondary\"",
                     "focus_panel should target the secondary panel");
    require_contains(focus_secondary,
                     "\"workflow_key\":\"script.focus.secondary\"",
                     "focus_panel should preserve the custom workflow key");

    const auto revisions_json =
        require_string(api.call("workbench.list_revisions", {}),
                       "list_revisions after focus_panel");
    require_contains(revisions_json,
                     "\"revision_count\":1",
                     "list_revisions should expose the focused layout revision");
    require_contains(revisions_json,
                     "\"workflow_key\":\"script.focus.secondary\"",
                     "list_revisions should include the custom workflow key");

    const auto latest_revision_json =
        require_string(api.call("workbench.latest_revision", {}),
                       "latest_revision after focus_panel");
    require_contains(latest_revision_json,
                     "\"workflow_key\":\"script.focus.secondary\"",
                     "latest_revision should return the focused layout workflow");
    require_contains(latest_revision_json,
                     "\"actor\":\"script\"",
                     "latest_revision should preserve the workflow actor");

    const auto initial_scene_key =
        require_string(api.call("workbench.active_scene_key", {}),
                       "active_scene_key before scene switch");
    require(initial_scene_key.empty(),
            "active_scene_key should start empty before any scene switch");
    const auto initial_active_scene =
        require_string(api.call("workbench.active_scene", {}),
                       "active_scene before scene switch");
    require(initial_active_scene == "null",
            "active_scene should serialize to null before any scene switch");

    const auto edit_scene_json =
        require_string(api.call("workbench.capture_scene",
                                {std::string("scene.edit"), std::string("Edit Scene")}),
                       "capture_scene edit");
    require_contains(edit_scene_json,
                     "\"scene_key\":\"scene.edit\"",
                     "capture_scene should keep the edit scene key");
    require_contains(edit_scene_json,
                     "\"binding_count\":2",
                     "capture_scene should report both registered bindings");
    require_contains(edit_scene_json,
                     "\"panel_key\":\"secondary\"",
                     "capture_scene should serialize the secondary binding");

    secondary_surface.initial_placement = WorkbenchDockPlacement::Floating;
    secondary_surface.relative_panel_key.clear();
    secondary_surface.panel.lifecycle = WorkbenchPanelLifecycle::Floating;
    secondary_surface.panel.focused = true;
    secondary_surface.panel.bounds = {0.58f, 0.08f, 0.34f, 0.78f};
    const StableId review_surface_id =
        require_ok(control_plane.register_surface(secondary_surface),
                   "re-register secondary surface with floating review placement");
    require(review_surface_id == secondary_panel_id,
            "runtime surface re-registration should preserve the panel id");

    const auto review_scene_json =
        require_string(api.call("workbench.capture_scene",
                                {std::string("scene.review"), std::string("Review Scene")}),
                       "capture_scene review");
    require_contains(review_scene_json,
                     "\"scene_key\":\"scene.review\"",
                     "capture_scene should keep the review scene key");
    require_contains(review_scene_json,
                     "\"binding_count\":2",
                     "review capture should keep both bindings");

    const auto switched_edit =
        require_string(api.call("workbench.switch_scene", {edit_scene_json}),
                       "switch_scene edit");
    require_contains(switched_edit,
                     "\"scene_key\":\"scene.edit\"",
                     "switch_scene should return the restored edit scene key");
    require_contains(switched_edit,
                     "\"binding_count\":2",
                     "switch_scene edit should report the binding count");
    require(control_plane.session().active_scene_key() == "scene.edit",
            "session should track the restored edit scene");
    const auto* edit_secondary_panel = workbench->panel_by_key("secondary");
    require(edit_secondary_panel != nullptr,
            "switch_scene edit should keep the secondary panel alive");
    require(edit_secondary_panel->lifecycle == WorkbenchPanelLifecycle::Docked,
            "switch_scene edit should re-dock the secondary panel");

    const auto switched_review =
        require_string(api.call("workbench.switch_scene", {review_scene_json}),
                       "switch_scene review");
    require_contains(switched_review,
                     "\"scene_key\":\"scene.review\"",
                     "switch_scene should return the restored review scene key");
    require_contains(switched_review,
                     "\"binding_count\":2",
                     "switch_scene review should report the binding count");
    const auto active_scene_key =
        require_string(api.call("workbench.active_scene_key", {}),
                       "active_scene_key after review switch");
    require(active_scene_key == "scene.review",
            "active_scene_key should mirror the switched review scene");
    const auto active_scene_json =
        require_string(api.call("workbench.active_scene", {}),
                       "active_scene after review switch");
    require_contains(active_scene_json,
                     "\"scene_key\":\"scene.review\"",
                     "active_scene should expose the switched review scene key");
    require_contains(active_scene_json,
                     "\"display_name\":\"Review Scene\"",
                     "active_scene should expose the switched review scene display name");
    require_contains(active_scene_json,
                     "\"workspace_key\":\"script_api_batch_smoke\"",
                     "active_scene should expose the session workspace");
    const auto* review_secondary_panel = workbench->panel_by_key("secondary");
    require(review_secondary_panel != nullptr,
            "switch_scene review should keep the secondary panel alive");
    require(review_secondary_panel->lifecycle == WorkbenchPanelLifecycle::Floating,
            "switch_scene review should restore the floating panel lifecycle");
    require(review_secondary_panel->focused,
            "switch_scene review should restore the focused panel");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.scene_key",
                                    "scene key metadata after review switch should exist") ==
                "scene.review",
            "metadata should mirror the active review scene");
    require(lifecycle.session_fact("ui.workbench.scene_key") == "scene.review",
            "lifecycle should mirror the active review scene");

    WorkbenchControlPlane restored_control_plane(workbench, control_plane_options);
    restored_control_plane.attach_registry(&registry);
    restored_control_plane.attach_metadata_store(&metadata_store);
    restored_control_plane.attach_lifecycle_kernel(&lifecycle);
    restored_control_plane.attach_task_queue(&queue);

    api.clear();
    api.register_builtins();
    restored_control_plane.register_script_api(api);

    SessionWorkspaceEntry stale_entry;
    stale_entry.entry_id = StableId::generate();
    stale_entry.binding_key = "stale.panel";
    stale_entry.module = "ui";
    stale_entry.surface = "hola.workbench.panel";
    stale_entry.kind = "panel";
    stale_entry.display_name = "Stale Panel";
    stale_entry.primary_path = "workbench/stale.hola";
    stale_entry.recovery_path = "recovery/stale.hola.autosave";
    stale_entry.metadata_json = make_stale_binding_metadata_json(stale_entry.entry_id,
                                                                 workbench_options.workspace_key,
                                                                 stale_entry.binding_key,
                                                                 "missing.panel");
    require_ok(lifecycle.upsert_workspace_entry(std::move(stale_entry)),
               "upsert stale lifecycle binding entry");

    const auto imported_bindings =
        require_string(api.call("workbench.import_lifecycle_bindings", {}),
                       "import_lifecycle_bindings from lifecycle");
    require_contains(imported_bindings,
                     "\"imported_count\":2",
                     "import_lifecycle_bindings should report both persisted bindings");
    require_contains(imported_bindings,
                     "\"binding_count\":2",
                     "import_lifecycle_bindings should restore both bindings into the fresh session");
    require_contains(imported_bindings,
                     "\"skipped_stale_entry_count\":1",
                     "import_lifecycle_bindings should report skipped stale lifecycle entries");
    require_contains(imported_bindings,
                     "\"active_scene_key\":\"scene.review\"",
                     "import_lifecycle_bindings should keep the active scene key in the result");
    require_contains(imported_bindings,
                     "\"active_scene\":{\"scene_id\":\"",
                     "import_lifecycle_bindings should expose the active scene payload");
    require_contains(imported_bindings,
                     "\"display_name\":\"Review Scene\"",
                     "import_lifecycle_bindings should expose the active scene display name");
    require_contains(imported_bindings,
                     "\"binding_key\":\"secondary.panel\"",
                     "import_lifecycle_bindings should restore the secondary binding");
    require(restored_control_plane.session().binding_by_key("secondary.panel").has_value(),
            "fresh session should import the secondary binding from lifecycle");
    require(!restored_control_plane.session().binding_by_key("stale.panel").has_value(),
            "fresh session should skip the stale lifecycle binding");

    const auto restored_scene_key =
        require_string(api.call("workbench.active_scene_key", {}),
                       "active_scene_key after lifecycle import");
    require(restored_scene_key == "scene.review",
            "import_lifecycle_bindings should restore the persisted active scene key");
    const auto restored_active_scene =
        require_string(api.call("workbench.active_scene", {}),
                       "active_scene after lifecycle import");
    require_contains(restored_active_scene,
                     "\"scene_key\":\"scene.review\"",
                     "active_scene should expose the imported review scene key");
    require_contains(restored_active_scene,
                     "\"display_name\":\"Review Scene\"",
                     "active_scene should expose the imported review scene display name");
    require_contains(restored_active_scene,
                     "\"workspace_key\":\"script_api_batch_smoke\"",
                     "active_scene should expose the imported workspace");
    const auto cleared_active_scene =
        require_string(api.call("workbench.restore_active_scene", {std::string("null")}),
                       "restore_active_scene clear");
    require(cleared_active_scene == "null",
            "restore_active_scene should clear the active scene when passed null");
    const auto cleared_scene_key =
        require_string(api.call("workbench.active_scene_key", {}),
                       "active_scene_key after clear");
    require(cleared_scene_key.empty(),
            "restore_active_scene clear should blank the active scene key");
    const auto restored_again_active_scene =
        require_string(api.call("workbench.restore_active_scene", {restored_active_scene}),
                       "restore_active_scene restore");
    require_contains(restored_again_active_scene,
                     "\"scene_key\":\"scene.review\"",
                     "restore_active_scene should restore the review scene key");
    require_contains(restored_again_active_scene,
                     "\"display_name\":\"Review Scene\"",
                     "restore_active_scene should restore the review scene display name");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.scene_key",
                                    "scene key metadata after lifecycle import should exist") ==
                "scene.review",
            "metadata should keep the restored active review scene");
    require(lifecycle.session_fact("ui.workbench.scene_key") == "scene.review",
            "lifecycle should keep the restored active review scene");

    require_ok(restored_control_plane.unregister_surface_by_key("secondary.panel"),
               "unregister secondary surface by binding key");
    require(workbench->panel_by_key("secondary") == nullptr,
            "unregister_surface_by_key should remove the backing panel as well");
    require(!restored_control_plane.session().binding_by_key("secondary.panel").has_value(),
            "unregister_surface_by_key should clear the binding entry");
    const auto final_binding_list =
        require_string(api.call("workbench.list_bindings", {}),
                       "list_bindings after secondary unregister");
    require_contains(final_binding_list,
                     "\"binding_count\":1",
                     "binding list should shrink after unregistering the secondary surface");
    auto removed_binding = api.call("workbench.get_binding", {std::string("secondary.panel")});
    require(!removed_binding.ok(),
            "get_binding should fail after the secondary binding is removed");
    require(removed_binding.error().code() == StatusCode::NotFound,
            "get_binding after unregister should report not_found");

    std::cout << "task_id=" << task_id_text << std::endl;
    std::cout << "runner_after_wait=" << completed_runner << std::endl;
    std::cout << "task_list_after_completion=" << completed_tasks << std::endl;
    std::cout << "active_scene_key=" << restored_scene_key << std::endl;
    std::cout << "review_scene=" << switched_review << std::endl;
    std::cout << "lifecycle_import=" << imported_bindings << std::endl;
    std::cout << "workbench_script_api_batch_runtime_smoke_ok" << std::endl;

    api.clear();
    registry.clear();
    return 0;
}
