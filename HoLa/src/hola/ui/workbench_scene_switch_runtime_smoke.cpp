#include "hola/core/lifecycle_kernel.h"
#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/core/path_utils.h"
#include "hola/ui/workbench_session.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using namespace hola;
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

void require_status_code(const Status& status,
                         StatusCode expected,
                         const std::string& message) {
    if (status.code() != expected) {
        fail(message + ": unexpected status code " + status.to_string());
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

void require_contains(std::string_view text,
                      std::string_view needle,
                      const std::string& message) {
    if (text.find(needle) == std::string_view::npos) {
        fail(message + " | missing: " + std::string(needle));
    }
}

WorkbenchPanelState* find_panel(WorkbenchLayoutSnapshot& snapshot, std::string_view panel_key) {
    for (auto& panel : snapshot.panels) {
        if (panel.panel_key == panel_key) {
            return &panel;
        }
    }
    return nullptr;
}

const WorkbenchPanelState* find_panel(const WorkbenchLayoutSnapshot& snapshot,
                                      std::string_view panel_key) {
    for (const auto& panel : snapshot.panels) {
        if (panel.panel_key == panel_key) {
            return &panel;
        }
    }
    return nullptr;
}

std::optional<WorkbenchAuditRecord> find_latest_scene_switch_audit(
    const std::shared_ptr<Workbench>& workbench) {
    const auto audits = workbench->audit_records();
    for (auto it = audits.rbegin(); it != audits.rend(); ++it) {
        if (it->severity == WorkbenchAuditSeverity::Info &&
            it->object_kind == WorkbenchObjectKind::Workbench &&
            it->category == "scene" &&
            it->action == "switch") {
            return *it;
        }
    }
    return std::nullopt;
}

i32 count_scene_switch_audits(const std::shared_ptr<Workbench>& workbench) {
    i32 count = 0;
    for (const auto& audit : workbench->audit_records()) {
        if (audit.severity == WorkbenchAuditSeverity::Info &&
            audit.object_kind == WorkbenchObjectKind::Workbench &&
            audit.category == "scene" &&
            audit.action == "switch") {
            ++count;
        }
    }
    return count;
}

std::optional<WorkbenchAuditRecord> find_latest_scene_switch_rollback_audit(
    const std::shared_ptr<Workbench>& workbench) {
    const auto audits = workbench->audit_records();
    for (auto it = audits.rbegin(); it != audits.rend(); ++it) {
        if (it->severity == WorkbenchAuditSeverity::Warning &&
            it->object_kind == WorkbenchObjectKind::Workbench &&
            it->category == "scene" &&
            it->action == "switch_rollback") {
            return *it;
        }
    }
    return std::nullopt;
}

i32 count_scene_switch_rollback_audits(const std::shared_ptr<Workbench>& workbench) {
    i32 count = 0;
    for (const auto& audit : workbench->audit_records()) {
        if (audit.severity == WorkbenchAuditSeverity::Warning &&
            audit.object_kind == WorkbenchObjectKind::Workbench &&
            audit.category == "scene" &&
            audit.action == "switch_rollback") {
            ++count;
        }
    }
    return count;
}

WorkbenchSurfaceBridgeSpec make_bridge_spec(std::string_view panel_key) {
    WorkbenchSurfaceBridgeSpec spec;
    spec.target_object_id = StableId::generate();
    spec.contract.contract_key = std::string(panel_key) + ".contract";
    spec.contract.display_name = std::string(panel_key) + " bridge";
    spec.contract.endpoint_key = std::string(panel_key) + ".endpoint";
    spec.contract.target_module = "project";
    spec.contract.capabilities =
        WorkbenchBridgeCapability::ReadProject | WorkbenchBridgeCapability::AuditMirror;
    spec.contract.tags = {"smoke", std::string(panel_key)};
    return spec;
}

WorkbenchSurfaceDescriptor make_surface(std::string_view panel_key,
                                        std::string_view title,
                                        std::string_view binding_key,
                                        std::string_view primary_path,
                                        std::string_view recovery_path) {
    WorkbenchSurfaceDescriptor descriptor;
    descriptor.binding_key = std::string(binding_key);
    descriptor.primary_path = std::string(primary_path);
    descriptor.recovery_path = std::string(recovery_path);
    descriptor.cache.primary_path = descriptor.primary_path;
    descriptor.cache.recovery_path = descriptor.recovery_path;
    descriptor.cache.modified = false;
    descriptor.cache.restore_on_launch = true;
    descriptor.tags = {"scene", std::string(panel_key)};
    descriptor.panel.panel_key = std::string(panel_key);
    descriptor.panel.title = std::string(title);
    descriptor.bridges.push_back(make_bridge_spec(panel_key));
    return descriptor;
}

} // namespace

int main() {
    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() / "hola_workbench_scene_switch_runtime_smoke";
    const std::filesystem::path bundle_path = temp_root / "scene_switch_bundle.json";
    const std::string expected_bundle_path = path::normalize(bundle_path.string());
    std::filesystem::remove_all(temp_root);
    std::filesystem::create_directories(temp_root);

    ObjectRegistry& registry = ObjectRegistry::instance();
    registry.clear();

    WorkbenchOptions workbench_options;
    workbench_options.workspace_key = "edit_workspace";
    auto workbench = std::make_shared<Workbench>(workbench_options);

    WorkbenchSessionOptions session_options;
    session_options.workspace_key = "edit_workspace";
    session_options.lifecycle_surface = "hola.workbench.scene";
    session_options.governance_dir = (temp_root / "governance").string();

    WorkbenchSession session(workbench, session_options);

    InMemoryMetadataStore metadata_store;
    core::LifecycleKernel lifecycle;

    session.attach_registry(&registry);
    session.attach_metadata_store(&metadata_store);
    session.attach_lifecycle_kernel(&lifecycle);

    auto foreign_panel_surface = make_surface("foreign_panel",
                                              "Foreign Panel",
                                              "foreign.panel",
                                              "scenes/foreign/panel.hola",
                                              "recovery/foreign/panel.hola.autosave");
    foreign_panel_surface.panel.workspace_key = "foreign_workspace";
    auto foreign_panel_result = session.register_surface(foreign_panel_surface);
    require(!foreign_panel_result.ok(),
            "register_surface should reject a panel from another workspace");
    require_status_code(foreign_panel_result.error(),
                        StatusCode::FailedPrecondition,
                        "foreign panel workspace should fail with failed_precondition");
    require(workbench->panel_by_key("foreign_panel") == nullptr,
            "rejected foreign panel should not be created");
    require(!session.binding_by_key("foreign.panel").has_value(),
            "rejected foreign panel should not create a binding");

    auto foreign_cache_surface = make_surface("foreign_cache",
                                              "Foreign Cache",
                                              "foreign.cache",
                                              "scenes/foreign/cache.hola",
                                              "recovery/foreign/cache.hola.autosave");
    foreign_cache_surface.cache.workspace_key = "foreign_workspace";
    auto foreign_cache_result = session.register_surface(foreign_cache_surface);
    require(!foreign_cache_result.ok(),
            "register_surface should reject cache state from another workspace");
    require_status_code(foreign_cache_result.error(),
                        StatusCode::FailedPrecondition,
                        "foreign cache workspace should fail with failed_precondition");
    require(workbench->panel_by_key("foreign_cache") == nullptr,
            "rejected foreign cache surface should not create a panel");

    auto foreign_bridge_surface = make_surface("foreign_bridge",
                                               "Foreign Bridge",
                                               "foreign.bridge",
                                               "scenes/foreign/bridge.hola",
                                               "recovery/foreign/bridge.hola.autosave");
    foreign_bridge_surface.bridges.front().contract.workspace_key = "foreign_workspace";
    auto foreign_bridge_result = session.register_surface(foreign_bridge_surface);
    require(!foreign_bridge_result.ok(),
            "register_surface should reject bridge contracts from another workspace");
    require_status_code(foreign_bridge_result.error(),
                        StatusCode::FailedPrecondition,
                        "foreign bridge workspace should fail with failed_precondition");
    require(workbench->panel_by_key("foreign_bridge") == nullptr,
            "rejected foreign bridge surface should not create a panel");

    auto timeline_surface = make_surface("timeline",
                                         "Timeline",
                                         "timeline.edit",
                                         "scenes/edit/timeline.hola",
                                         "recovery/edit/timeline.hola.autosave");
    auto inspector_surface = make_surface("inspector",
                                          "Inspector",
                                          "inspector.edit",
                                          "scenes/edit/inspector.hola",
                                          "recovery/edit/inspector.hola.autosave");

    const StableId timeline_id =
        require_ok(session.register_surface(timeline_surface), "register timeline surface");
    const StableId inspector_id =
        require_ok(session.register_surface(inspector_surface), "register inspector surface");

    require_ok(workbench->dock_panel(inspector_id,
                                     WorkbenchDockPlacement::Right,
                                     timeline_id,
                                     0.35f),
               "dock inspector to the right of timeline");

    auto scene_edit = require_ok(session.capture_scene("scene.edit", "Edit Scene"),
                                 "capture edit scene");
    require(scene_edit.bindings.size() == 2, "edit scene should capture two bindings");
    for (const auto& binding : scene_edit.bindings) {
        require(binding.cache.primary_path == binding.primary_path,
                "edit scene cache should mirror primary path");
        require(binding.cache.recovery_path == binding.recovery_path,
                "edit scene cache should mirror recovery path");
        require(binding.cache.modified.has_value() && !binding.cache.modified.value(),
                "edit scene cache should record clean state");
        require(binding.cache.restore_on_launch.has_value()
                    && binding.cache.restore_on_launch.value(),
                "edit scene cache should restore on launch");
    }
    const auto scene_edit_json =
        require_ok(session.serialize_scene(scene_edit), "serialize edit scene");
    const auto scene_edit_roundtrip =
        require_ok(session.deserialize_scene(scene_edit_json), "deserialize edit scene");
    require(scene_edit_roundtrip.scene_key == scene_edit.scene_key,
            "edit scene roundtrip key mismatch");
    require(scene_edit_roundtrip.bindings.size() == scene_edit.bindings.size(),
            "edit scene roundtrip binding count mismatch");

    require_ok(workbench->float_panel(inspector_id, {0.58f, 0.08f, 0.34f, 0.78f}),
               "float inspector for review scene");
    require_ok(workbench->focus_panel(inspector_id), "focus inspector for review scene");

    auto scene_review = require_ok(session.capture_scene("scene.review", "Review Scene"),
                                   "capture review scene");
    scene_review.workspace_key = "review_workspace";
    scene_review.snapshot.workspace_key = scene_review.workspace_key;
    for (auto& panel : scene_review.snapshot.panels) {
        panel.workspace_key = scene_review.workspace_key;
    }
    for (auto& binding : scene_review.bindings) {
        if (binding.panel_key == "timeline") {
            binding.binding_key = "timeline.review";
            binding.primary_path.clear();
            binding.recovery_path.clear();
            binding.modified = false;
            binding.restore_on_launch = true;
            binding.cache.primary_path = "scenes/review/timeline.hola";
            binding.cache.recovery_path = "recovery/review/timeline.hola.autosave";
            binding.cache.modified = true;
            binding.cache.restore_on_launch = false;
            binding.tags = {"scene", "review", "timeline"};
        } else if (binding.panel_key == "inspector") {
            binding.binding_key = "inspector.review";
            binding.primary_path.clear();
            binding.recovery_path.clear();
            binding.modified = false;
            binding.restore_on_launch = true;
            binding.cache.primary_path = "scenes/review/inspector.hola";
            binding.cache.recovery_path = "recovery/review/inspector.hola.autosave";
            binding.cache.modified = true;
            binding.cache.restore_on_launch = false;
            binding.tags = {"scene", "review", "inspector"};
        } else {
            fail("unexpected panel captured in review scene: " + binding.panel_key);
        }
    }
    const auto scene_review_json =
        require_ok(session.serialize_scene(scene_review), "serialize review scene");
    scene_review = require_ok(session.deserialize_scene(scene_review_json),
                              "deserialize review scene");
    require(scene_review.workspace_key == "review_workspace",
            "review scene roundtrip workspace mismatch");
    require(scene_review.bindings.size() == 2, "review scene roundtrip binding count mismatch");
    for (const auto& binding : scene_review.bindings) {
        if (binding.panel_key == "timeline") {
            require(binding.cache.primary_path == "scenes/review/timeline.hola",
                    "timeline review cache primary path should survive scene roundtrip");
            require(binding.cache.recovery_path == "recovery/review/timeline.hola.autosave",
                    "timeline review cache recovery path should survive scene roundtrip");
            require(binding.cache.modified.has_value() && binding.cache.modified.value(),
                    "timeline review cache modified flag should survive scene roundtrip");
            require(binding.cache.restore_on_launch.has_value()
                        && !binding.cache.restore_on_launch.value(),
                    "timeline review restore_on_launch should survive scene roundtrip");
        }
    }

    const auto restored_edit =
        require_ok(session.switch_scene(scene_edit_roundtrip), "restore edit scene");
    require(restored_edit.scene_key == "scene.edit", "edit scene switch result mismatch");
    require(session.active_scene_key() == "scene.edit", "active scene should be edit after restore");
    require(workbench->options().workspace_key == "edit_workspace",
            "workbench should restore edit workspace");
    require(session.binding_by_key("timeline.edit").has_value(),
            "edit timeline binding should be restored");
    require(!session.binding_by_key("timeline.review").has_value(),
            "review binding should not exist before the review switch");

    const auto edit_snapshot =
        require_ok(workbench->capture_snapshot("edit_scene_restored"), "capture restored edit snapshot");
    const auto* edit_inspector = find_panel(edit_snapshot, "inspector");
    require(edit_inspector != nullptr, "edit snapshot inspector panel missing");
    require(edit_inspector->lifecycle == WorkbenchPanelLifecycle::Docked,
            "edit scene should keep inspector docked");

    WorkbenchWorkflowRequest request;
    request.workflow_key = "scene_review_switch";
    request.actor = "smoke";
    request.kind = WorkbenchWorkflowKind::SceneSwitch;
    request.capture_governance_bundle = true;
    request.persist_governance_bundle = true;
    request.subject_ids = {timeline_id, inspector_id};

    auto workflow = require_ok(session.begin_workflow(request), "begin scene switch workflow");
    const i32 scene_audit_count_before = count_scene_switch_audits(workbench);

    const auto switched_review =
        require_ok(session.switch_scene(scene_review), "switch to review scene");
    require(switched_review.scene_key == "scene.review", "scene switch key mismatch");
    require(switched_review.workspace_key == "review_workspace", "scene switch workspace mismatch");
    require(switched_review.binding_count == 2, "scene switch binding count mismatch");
    require(switched_review.layout_revision == workbench->layout_revision(),
            "scene switch layout revision mismatch");

    auto revision = require_ok(session.commit_workflow(workflow, "switch review scene", bundle_path.string()),
                               "commit scene switch workflow");
    require(revision.revision == 1, "scene switch revision number mismatch");
    require(revision.kind == WorkbenchWorkflowKind::SceneSwitch,
            "scene switch revision kind mismatch");
    require(revision.bundle_path == expected_bundle_path, "scene switch bundle path mismatch");
    require(std::filesystem::exists(revision.bundle_path),
            "scene switch governance bundle should be persisted");

    const auto latest_revision = session.latest_revision();
    require(latest_revision.has_value(), "latest revision should exist after scene switch");
    require(latest_revision->revision_id == revision.revision_id,
            "latest revision id mismatch");
    require(latest_revision->layout_revision == switched_review.layout_revision,
            "latest revision should use scene switch layout revision");

    auto timeline_review_binding = session.binding_by_key("timeline.review");
    auto inspector_review_binding = session.binding_by_key("inspector.review");
    require(timeline_review_binding.has_value(), "review timeline binding missing");
    require(inspector_review_binding.has_value(), "review inspector binding missing");
    require(!session.binding_by_key("timeline.edit").has_value(),
            "edit timeline binding should be removed after review switch");
    require(timeline_review_binding->layout_revision == latest_revision->layout_revision,
            "timeline review binding layout revision mismatch");
    require(inspector_review_binding->layout_revision == latest_revision->layout_revision,
            "inspector review binding layout revision mismatch");
    require(timeline_review_binding->cache.primary_path == "scenes/review/timeline.hola",
            "timeline review cache primary path mismatch");
    require(timeline_review_binding->cache.recovery_path == "recovery/review/timeline.hola.autosave",
            "timeline review cache recovery path mismatch");
    require(timeline_review_binding->cache.modified.has_value()
                && timeline_review_binding->cache.modified.value(),
            "timeline review cache modified flag mismatch");
    require(timeline_review_binding->cache.restore_on_launch.has_value()
                && !timeline_review_binding->cache.restore_on_launch.value(),
            "timeline review cache restore flag mismatch");
    require(timeline_review_binding->primary_path == timeline_review_binding->cache.primary_path,
            "timeline review legacy primary path should mirror cache");
    require(timeline_review_binding->recovery_path == timeline_review_binding->cache.recovery_path,
            "timeline review legacy recovery path should mirror cache");

    const auto review_snapshot =
        require_ok(workbench->capture_snapshot("review_scene_live"), "capture live review snapshot");
    require(review_snapshot.workspace_key == "review_workspace",
            "live review snapshot workspace mismatch");
    const auto* review_inspector = find_panel(review_snapshot, "inspector");
    require(review_inspector != nullptr, "review snapshot inspector panel missing");
    require(review_inspector->lifecycle == WorkbenchPanelLifecycle::Floating,
            "review scene should float inspector");

    require(session.active_scene_key() == "scene.review",
            "active scene should be review after switch");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.scene_key",
                                    "metadata scene key") == "scene.review",
            "metadata scene key mismatch");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.workspace_key",
                                    "metadata workspace key") == "review_workspace",
            "metadata workspace key mismatch");
    require(require_metadata_i64(metadata_store,
                                 workbench->id(),
                                 "ui.workbench.session.layout_revision",
                                 "metadata layout revision") == latest_revision->layout_revision,
            "metadata layout revision mismatch");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.bundle_path",
                                    "metadata bundle path") == expected_bundle_path,
            "metadata bundle path mismatch");

    const auto timeline_panel =
        workbench->panel_by_key("timeline");
    require(timeline_panel != nullptr, "timeline panel should exist");
    const auto timeline_metadata_json =
        require_metadata_string(metadata_store,
                                timeline_panel->id,
                                "ui.workbench.session.metadata_json",
                                "timeline session metadata json");
    require_contains(timeline_metadata_json,
                     "\"scene_key\":\"scene.review\"",
                     "timeline metadata should mirror scene key");
    require_contains(timeline_metadata_json,
                     "\"binding_key\":\"timeline.review\"",
                     "timeline metadata should mirror review binding key");
    require_contains(timeline_metadata_json,
                     "\"cache\":{\"primary_path\":\"scenes/review/timeline.hola\"",
                     "timeline metadata should mirror cache primary path");
    require_contains(timeline_metadata_json,
                     "\"restore_on_launch\":false",
                     "timeline metadata should mirror cache restore flag");
    require_contains(timeline_metadata_json,
                     "\"layout_revision\":" + std::to_string(latest_revision->layout_revision),
                     "timeline metadata should mirror latest layout revision");

    require(lifecycle.session_fact("ui.workbench.scene_key") == "scene.review",
            "lifecycle scene key fact mismatch");
    require(lifecycle.session_fact("ui.workbench.workspace_key") == "review_workspace",
            "lifecycle workspace key fact mismatch");
    require(lifecycle.session_fact("ui.workbench.revision") == "1",
            "lifecycle revision fact mismatch");

    const auto timeline_entry = lifecycle.workspace_entry("timeline.review");
    require(timeline_entry.has_value(), "review timeline workspace entry missing");
    require(timeline_entry->entry_id == timeline_review_binding->entry_id,
            "review timeline workspace entry id mismatch");
    require(timeline_entry->primary_path == path::normalize("scenes/review/timeline.hola"),
            "review timeline primary path mismatch");
    require_contains(timeline_entry->metadata_json,
                     "\"scene_key\":\"scene.review\"",
                     "review timeline workspace entry should mirror scene key");
    require(!lifecycle.workspace_entry("timeline.edit").has_value(),
            "edit timeline workspace entry should be removed after review switch");

    require(count_scene_switch_audits(workbench) == scene_audit_count_before + 1,
            "review switch should append one scene audit");
    const auto scene_audit = find_latest_scene_switch_audit(workbench);
    require(scene_audit.has_value(), "scene switch audit should exist");
    require_contains(scene_audit->message,
                     "scene.review",
                     "scene switch audit should mention review scene");
    require_contains(scene_audit->message,
                     "workspace=review_workspace",
                     "scene switch audit should mention review workspace");

    const i32 rollback_audit_count_before = count_scene_switch_rollback_audits(workbench);
    auto invalid_scene = scene_edit;
    invalid_scene.scene_id = StableId::generate();
    invalid_scene.scene_key = "scene.invalid";
    invalid_scene.display_name = "Invalid Scene";
    require(invalid_scene.bindings.size() == 2,
            "invalid scene should inherit the two edit bindings");
    invalid_scene.bindings.back().binding_key = invalid_scene.bindings.front().binding_key;

    auto failed_switch = session.switch_scene(invalid_scene);
    require(!failed_switch.ok(), "invalid scene switch should fail");
    require_status_code(failed_switch.error(),
                        StatusCode::AlreadyExists,
                        "invalid scene switch should fail with already_exists");
    require_contains(failed_switch.error().message(),
                     "scene switch rolled back",
                     "invalid scene switch should report rollback context");
    require_contains(failed_switch.error().message(),
                     "timeline.edit",
                     "invalid scene switch should report the duplicate binding key");

    require(session.active_scene_key() == "scene.review",
            "failed scene switch should preserve the active review scene");
    require(workbench->options().workspace_key == "review_workspace",
            "failed scene switch should preserve the review workspace");
    require(session.binding_by_key("timeline.review").has_value(),
            "failed scene switch should preserve the review timeline binding");
    require(session.binding_by_key("inspector.review").has_value(),
            "failed scene switch should preserve the review inspector binding");
    require(!session.binding_by_key("timeline.edit").has_value(),
            "failed scene switch should not resurrect the edit timeline binding");
    require(session.bindings().size() == 2,
            "failed scene switch should preserve the review binding count");

    const auto review_snapshot_after_failed_switch =
        require_ok(workbench->capture_snapshot("review_scene_after_failed_switch"),
                   "capture review snapshot after failed switch");
    require(review_snapshot_after_failed_switch.workspace_key == "review_workspace",
            "failed scene switch should preserve review snapshot workspace");
    const auto* review_inspector_after_failed_switch =
        find_panel(review_snapshot_after_failed_switch, "inspector");
    require(review_inspector_after_failed_switch != nullptr,
            "failed scene switch should keep the inspector panel");
    require(review_inspector_after_failed_switch->lifecycle ==
                WorkbenchPanelLifecycle::Floating,
            "failed scene switch should keep the review floating inspector");

    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.scene_key",
                                    "metadata scene key after failed switch") == "scene.review",
            "failed scene switch should preserve scene metadata");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.workspace_key",
                                    "metadata workspace key after failed switch") ==
                "review_workspace",
            "failed scene switch should preserve workspace metadata");
    require(lifecycle.session_fact("ui.workbench.scene_key") == "scene.review",
            "failed scene switch should preserve lifecycle scene key fact");
    require(lifecycle.session_fact("ui.workbench.workspace_key") == "review_workspace",
            "failed scene switch should preserve lifecycle workspace fact");
    require(count_scene_switch_rollback_audits(workbench) == rollback_audit_count_before + 1,
            "failed scene switch should append one rollback audit");

    const auto rollback_audit = find_latest_scene_switch_rollback_audit(workbench);
    require(rollback_audit.has_value(), "failed scene switch rollback audit should exist");
    require_contains(rollback_audit->message,
                     "scene.invalid",
                     "rollback audit should mention the failed scene key");

    const auto loaded_bundle =
        require_ok(load_workbench_governance_bundle(*workbench, revision.bundle_path),
                   "load persisted scene switch governance bundle");
    require(loaded_bundle.snapshot.workspace_key == "review_workspace",
            "loaded bundle workspace mismatch");
    const auto* loaded_inspector = find_panel(loaded_bundle.snapshot, "inspector");
    require(loaded_inspector != nullptr, "loaded bundle inspector panel missing");
    require(loaded_inspector->lifecycle == WorkbenchPanelLifecycle::Floating,
            "loaded bundle should retain floating inspector layout");

    std::cout << "bundle_path=" << revision.bundle_path << std::endl;
    std::cout << "scene_key=" << switched_review.scene_key << std::endl;
    std::cout << "workspace_key=" << switched_review.workspace_key << std::endl;
    std::cout << "layout_revision=" << switched_review.layout_revision << std::endl;
    std::cout << "binding_count=" << switched_review.binding_count << std::endl;
    std::cout << "scene_audit=" << scene_audit->message << std::endl;
    std::cout << "workbench_scene_switch_runtime_smoke_ok" << std::endl;

    std::filesystem::remove_all(temp_root);
    registry.clear();
    return 0;
}
