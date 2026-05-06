#include "hola/automation/script_api.h"
#include "hola/automation/task_queue.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/metadata_db.h"
#include "hola/core/json_writer.h"
#include "hola/core/object_registry.h"
#include "hola/ui/workbench_batch_catalog.h"
#include "hola/ui/workbench_control_plane.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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

std::string json_string_literal(std::string_view value) {
    JsonWriter writer;
    writer.begin_array();
    writer.value_string(value);
    writer.end_array();

    auto wrapped = writer.to_string();
    return wrapped.substr(1, wrapped.size() - 2);
}

void replace_once_or_fail(std::string& text,
                          std::string_view from,
                          std::string_view to,
                          const std::string& message) {
    const auto pos = text.find(from);
    if (pos == std::string::npos) {
        fail(message + " | missing: " + std::string(from));
    }
    text.replace(pos, from.size(), to);
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_ok(Result<void> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

void require_ok(const Status& status, const std::string& message) {
    if (!status.ok()) {
        fail(message + ": " + status.to_string());
    }
}

std::string require_string(Result<ScriptValue> result, const std::string& message) {
    auto value = require_ok(std::move(result), message);
    if (!std::holds_alternative<std::string>(value)) {
        fail(message + ": expected string result");
    }
    return std::get<std::string>(std::move(value));
}

std::string_view recovery_action_kind_name(WorkbenchRecoveryActionKind kind) {
    switch (kind) {
        case WorkbenchRecoveryActionKind::None:
            return "none";
        case WorkbenchRecoveryActionKind::DropBrokenBridge:
            return "drop_broken_bridge";
        case WorkbenchRecoveryActionKind::RetryTask:
            return "retry_task";
        case WorkbenchRecoveryActionKind::RedockPanel:
            return "redock_panel";
        case WorkbenchRecoveryActionKind::RebuildDockTree:
            return "rebuild_dock_tree";
        default:
            return "unknown";
    }
}

void print_recovery_bridge_trace(std::string_view label,
                                 const std::vector<WorkbenchBridgeState>& bridges,
                                 const ObjectRegistry& registry) {
    for (const auto& bridge : bridges) {
        std::string descriptor_workspace_key = "<empty>";
        std::string descriptor_status = "empty";
        if (!bridge.descriptor.empty()) {
            const auto descriptor = deserialize_workbench_bridge_contract(bridge.descriptor);
            if (descriptor.ok()) {
                descriptor_status = "ok";
                if (!descriptor.value().workspace_key.empty()) {
                    descriptor_workspace_key = descriptor.value().workspace_key;
                }
            } else {
                descriptor_status = descriptor.error().to_string();
            }
        }
        std::cout << label
                  << " subject_id=" << bridge.id.to_string()
                  << " source_panel_id=" << bridge.source_panel_id.to_string()
                  << " endpoint=" << bridge.endpoint
                  << " descriptor_workspace_key=" << descriptor_workspace_key
                  << " descriptor_status=" << descriptor_status
                  << " target_object_id=" << bridge.target_object_id.to_string()
                  << " target_registered="
                  << (registry.contains(bridge.target_object_id) ? "true" : "false")
                  << std::endl;
    }
}

void print_recovery_plan_trace(std::string_view label, const WorkbenchRecoveryPlan& plan) {
    std::cout << label << "_count=" << plan.actions.size() << std::endl;
    for (const auto& action : plan.actions) {
        std::cout << label
                  << " kind=" << recovery_action_kind_name(action.kind)
                  << " subject_id=" << action.subject_id.to_string()
                  << " note=" << action.note
                  << std::endl;
    }
}

void require_single_drop_broken_bridge_action(const WorkbenchRecoveryPlan& plan,
                                              const StableId& expected_subject_id,
                                              const std::string& message) {
    require(plan.actions.size() == 1,
            message + ": expected exactly one recovery action, saw " +
                std::to_string(plan.actions.size()));
    const auto& action = plan.actions.front();
    require(action.kind == WorkbenchRecoveryActionKind::DropBrokenBridge,
            message + ": expected the only recovery action to be DropBrokenBridge");
    require(action.subject_id == expected_subject_id,
            message + ": expected DropBrokenBridge subject_id=" +
                expected_subject_id.to_string() + ", saw " + action.subject_id.to_string());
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

void require_workspace_rejection_preserves_state(
    WorkbenchControlPlane& control_plane,
    const std::shared_ptr<Workbench>& workbench,
    const StableId& expected_manifest_id,
    const SemanticVersion& expected_manifest_version,
    const WorkbenchManifestDeployment& expected_deployment,
    const WorkbenchWorkspaceBinding& expected_binding,
    const WorkbenchPanelState& expected_panel,
    const WorkbenchBridgeState& expected_bridge,
    const WorkbenchControlPlaneSnapshot& expected_snapshot,
    const std::string& context) {
    const auto stored_manifest = control_plane.manifest_by_key("smoke.layout");
    require(stored_manifest.has_value(), context + ": manifest lookup should still succeed");
    require(stored_manifest->manifest_id == expected_manifest_id,
            context + ": manifest id should remain unchanged");
    require(stored_manifest->manifest_version.to_string() == expected_manifest_version.to_string(),
            context + ": manifest version should remain unchanged");

    const auto latest_deployment = control_plane.manifest_controller().latest_deployment();
    require(latest_deployment.has_value(), context + ": deployment should still exist");
    require(latest_deployment->deployment_id == expected_deployment.deployment_id,
            context + ": deployment id should remain unchanged");
    require(latest_deployment->manifest_id == expected_deployment.manifest_id,
            context + ": deployment manifest id should remain unchanged");
    require(latest_deployment->manifest_version.to_string() ==
                expected_deployment.manifest_version.to_string(),
            context + ": deployment version should remain unchanged");

    const auto binding = control_plane.session().binding_by_key(expected_binding.binding_key);
    require(binding.has_value(), context + ": binding should still exist");
    require(binding->entry_id == expected_binding.entry_id,
            context + ": binding entry id should remain unchanged");
    require(binding->panel_id == expected_binding.panel_id,
            context + ": binding panel id should remain unchanged");
    require(binding->cache.workspace_key == expected_binding.cache.workspace_key,
            context + ": binding cache workspace should remain unchanged");
    require(binding->primary_path == expected_binding.primary_path,
            context + ": binding primary_path should remain unchanged");
    require(binding->recovery_path == expected_binding.recovery_path,
            context + ": binding recovery_path should remain unchanged");

    const auto* panel = workbench->panel_by_key(expected_panel.panel_key);
    require(panel != nullptr, context + ": panel should still exist");
    require(panel->id == expected_panel.id, context + ": panel id should remain unchanged");
    require(panel->workspace_key == expected_panel.workspace_key,
            context + ": panel workspace should remain unchanged");
    require(panel->title == expected_panel.title, context + ": panel title should remain unchanged");

    const auto* bridge = workbench->bridge(expected_bridge.id);
    require(bridge != nullptr, context + ": bridge should still exist");
    require(bridge->id == expected_bridge.id, context + ": bridge id should remain unchanged");
    require(bridge->source_panel_id == expected_bridge.source_panel_id,
            context + ": bridge source_panel_id should remain unchanged");
    require(bridge->target_object_id == expected_bridge.target_object_id,
            context + ": bridge target_object_id should remain unchanged");
    require(bridge->channel == expected_bridge.channel,
            context + ": bridge channel should remain unchanged");
    require(bridge->endpoint == expected_bridge.endpoint,
            context + ": bridge endpoint should remain unchanged");
    require(bridge->descriptor == expected_bridge.descriptor,
            context + ": bridge descriptor should remain unchanged");
    require(bridge->healthy == expected_bridge.healthy,
            context + ": bridge health should remain unchanged");
    require(bridge->revision == expected_bridge.revision,
            context + ": bridge revision should remain unchanged");
    require(bridge->created_at_ms == expected_bridge.created_at_ms,
            context + ": bridge created_at_ms should remain unchanged");
    require(bridge->updated_at_ms == expected_bridge.updated_at_ms,
            context + ": bridge updated_at_ms should remain unchanged");
    require(bridge->last_error == expected_bridge.last_error,
            context + ": bridge last_error should remain unchanged");

    require(workbench->layout_revision() == expected_snapshot.layout_revision,
            context + ": layout_revision should remain unchanged");

    const auto snapshot = control_plane.snapshot();
    require(snapshot.manifest_count == expected_snapshot.manifest_count,
            context + ": manifest_count should remain unchanged");
    require(snapshot.deployment_count == expected_snapshot.deployment_count,
            context + ": deployment_count should remain unchanged");
    require(snapshot.binding_count == expected_snapshot.binding_count,
            context + ": binding_count should remain unchanged");
    require(snapshot.bridge_count == expected_snapshot.bridge_count,
            context + ": bridge_count should remain unchanged");
    require(snapshot.revision_count == expected_snapshot.revision_count,
            context + ": revision_count should remain unchanged");
    require(snapshot.layout_revision == expected_snapshot.layout_revision,
            context + ": layout_revision should remain unchanged");
}

const WorkbenchCollaborationThread* find_thread_by_delivery_path(
    const WorkbenchCollaborationSnapshot& snapshot,
    std::string_view delivery_path) {
    for (const auto& thread : snapshot.threads) {
        if (thread.delivery_path == delivery_path) {
            return &thread;
        }
    }
    return nullptr;
}

const WorkbenchCollaborationThread* find_thread_by_key(
    const WorkbenchCollaborationSnapshot& snapshot,
    std::string_view thread_key) {
    for (const auto& thread : snapshot.threads) {
        if (thread.thread_key == thread_key) {
            return &thread;
        }
    }
    return nullptr;
}

const WorkbenchCollaborationEntry* find_thread_entry(
    const WorkbenchCollaborationSnapshot& snapshot,
    const StableId& thread_id,
    WorkbenchCollaborationEntryKind kind) {
    for (const auto& entry : snapshot.entries) {
        if (entry.thread_id == thread_id && entry.kind == kind) {
            return &entry;
        }
    }
    return nullptr;
}

const WorkbenchCollaborationEntry* find_thread_entry_with_summary(
    const WorkbenchCollaborationSnapshot& snapshot,
    const StableId& thread_id,
    WorkbenchCollaborationEntryKind kind,
    std::string_view summary) {
    for (const auto& entry : snapshot.entries) {
        if (entry.thread_id == thread_id &&
            entry.kind == kind &&
            entry.summary == summary) {
            return &entry;
        }
    }
    return nullptr;
}

std::string imported_thread_collision_key(const WorkbenchCollaborationThread& thread) {
    std::string suffix = "snapshot";
    if (!thread.bundle_id.is_nil()) {
        suffix = thread.bundle_id.to_string();
    } else if (!thread.deployment_id.is_nil()) {
        suffix = thread.deployment_id.to_string();
    } else if (!thread.thread_id.is_nil()) {
        suffix = thread.thread_id.to_string();
    }
    return thread.thread_key + ".imported." + suffix;
}

std::string_view collaboration_entry_kind_name(WorkbenchCollaborationEntryKind kind) {
    switch (kind) {
        case WorkbenchCollaborationEntryKind::Comment:
            return "comment";
        case WorkbenchCollaborationEntryKind::Automation:
            return "automation";
        case WorkbenchCollaborationEntryKind::ReviewDecision:
            return "review_decision";
        case WorkbenchCollaborationEntryKind::Handoff:
            return "handoff";
        default:
            return "unknown";
    }
}

void require_entry_refs(const WorkbenchCollaborationSnapshot& snapshot,
                        const StableId& thread_id,
                        WorkbenchCollaborationEntryKind kind,
                        const StableId& expected_manifest_id,
                        const StableId& expected_deployment_id,
                        const StableId& expected_revision_id,
                        std::string_view context) {
    const auto* entry = find_thread_entry(snapshot, thread_id, kind);
    require(entry != nullptr,
            std::string(context) + " should expose the " +
                std::string(collaboration_entry_kind_name(kind)) + " entry");
    require(entry->manifest_id == expected_manifest_id,
            std::string(context) + " should keep the " +
                std::string(collaboration_entry_kind_name(kind)) +
                " entry bound to the expected manifest");
    require(entry->deployment_id == expected_deployment_id,
            std::string(context) + " should keep the " +
                std::string(collaboration_entry_kind_name(kind)) +
                " entry bound to the expected deployment");
    require(entry->revision_id == expected_revision_id,
            std::string(context) + " should keep the " +
                std::string(collaboration_entry_kind_name(kind)) +
                " entry bound to the expected deployment revision");
}

WorkbenchManifest make_manifest(const SemanticVersion& version = {1, 0, 0}) {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.layout";
    manifest.display_name = "Smoke Layout";
    manifest.actor = "smoke";
    manifest.manifest_version = version;

    WorkbenchManifestSurface surface;
    surface.panel.id = StableId::generate();
    surface.panel.panel_key = "primary";
    surface.panel.title = "Primary";
    surface.binding_key = "primary.panel";
    surface.primary_path = "workbench/primary.json";
    surface.tags = {"smoke", "primary"};
    manifest.surfaces.push_back(std::move(surface));

    return manifest;
}

WorkbenchSurfaceBridgeSpec make_bridge(std::string_view endpoint_key = "smoke.bridge") {
    WorkbenchSurfaceBridgeSpec bridge;
    bridge.target_object_id = StableId::generate();
    bridge.contract.contract_key = std::string(endpoint_key);
    bridge.contract.display_name = "Smoke Bridge";
    bridge.contract.endpoint_key = std::string(endpoint_key);
    return bridge;
}

i64 count_version_regression_audits(const std::shared_ptr<Workbench>& workbench,
                                    std::string_view manifest_key,
                                    const SemanticVersion& incoming_version,
                                    const SemanticVersion& latest_version) {
    const std::string version_label =
        std::string(manifest_key) + "@" + incoming_version.to_string();
    const std::string latest_version_label =
        "latest deployed version is " + latest_version.to_string();

    i64 matches = 0;
    for (const auto& audit : workbench->audit_records()) {
        if (audit.severity != WorkbenchAuditSeverity::Warning) {
            continue;
        }
        if (audit.action != "reject_version_regression") {
            continue;
        }
        if (audit.message.find(version_label) == std::string::npos) {
            continue;
        }
        if (audit.message.find(latest_version_label) == std::string::npos) {
            continue;
        }
        ++matches;
    }
    return matches;
}

} // namespace

int main() {
    {
        auto manifest_workbench = std::make_shared<Workbench>();
        WorkbenchControlPlane manifest_control_plane(manifest_workbench);

        auto& manifest_registry = ObjectRegistry::instance();
        manifest_registry.clear();
        InMemoryMetadataStore manifest_metadata_store;
        manifest_control_plane.attach_registry(&manifest_registry);
        manifest_control_plane.attach_metadata_store(&manifest_metadata_store);

        auto manifest = make_manifest({1, 0, 0});
        const StableId manifest_id =
            require_ok(manifest_control_plane.upsert_manifest(manifest),
                       "manifest object-model upsert failed");

        const auto manifest_object = manifest_registry.find<WorkbenchManifest>(manifest_id);
        require(manifest_object != nullptr,
                "manifest should be registered as a first-class runtime object");
        require(manifest_object->manifest_key == "smoke.layout",
                "manifest runtime object should preserve manifest_key");
        require(manifest_object->manifest_version == SemanticVersion{1, 0, 0},
                "manifest runtime object should preserve manifest_version");
        require(require_metadata_string(manifest_metadata_store,
                                        manifest_id,
                                        "ui.workbench.manifest.object_kind",
                                        "manifest object kind metadata") == "manifest",
                "manifest metadata should expose object kind");
        require(require_metadata_string(manifest_metadata_store,
                                        manifest_id,
                                        "ui.workbench.manifest.manifest_key",
                                        "manifest key metadata") == "smoke.layout",
                "manifest metadata should expose manifest key");
        require(require_metadata_string(manifest_metadata_store,
                                        manifest_id,
                                        "ui.workbench.manifest.actor",
                                        "manifest actor metadata") == "smoke",
                "manifest metadata should expose actor");
        require(require_metadata_string(manifest_metadata_store,
                                        manifest_id,
                                        "ui.workbench.manifest.version",
                                        "manifest version metadata") == "1.0.0",
                "manifest metadata should expose version");
        require(require_metadata_i64(manifest_metadata_store,
                                     manifest_id,
                                     "ui.workbench.manifest.surface_count",
                                     "manifest surface count metadata") == 1,
                "manifest metadata should expose surface count");

        require_ok(manifest_control_plane.remove_manifest(manifest_id),
                   "manifest object-model remove failed");
        require(!manifest_registry.contains(manifest_id),
                "manifest removal should unregister the runtime object");
        require(!manifest_metadata_store.has(manifest_id, "ui.workbench.manifest.object_kind"),
                "manifest removal should clear manifest metadata");
    }

    {
        auto manifest_workbench = std::make_shared<Workbench>();
        WorkbenchControlPlane manifest_control_plane(manifest_workbench);

        auto& manifest_registry = ObjectRegistry::instance();
        manifest_registry.clear();
        InMemoryMetadataStore manifest_metadata_store;
        manifest_control_plane.attach_registry(&manifest_registry);
        manifest_control_plane.attach_metadata_store(&manifest_metadata_store);

        auto manifest_v1 = make_manifest({1, 0, 0});
        const StableId manifest_id =
            require_ok(manifest_control_plane.upsert_manifest(manifest_v1),
                       "manifest latest-deployment metadata v1 upsert failed");
        const auto deployment_v1 =
            require_ok(manifest_control_plane.deploy_manifest_by_key("smoke.layout",
                                                                    "manifest metadata deploy v1"),
                       "manifest latest-deployment metadata v1 deploy failed");

        require(require_metadata_string(manifest_metadata_store,
                                        manifest_id,
                                        "ui.workbench.manifest.latest_deployment_id",
                                        "manifest latest deployment id metadata after v1 deploy") ==
                    deployment_v1.deployment_id.to_string(),
                "manifest metadata should mirror the first deployment id");
        require(require_metadata_string(
                    manifest_metadata_store,
                    manifest_id,
                    "ui.workbench.manifest.latest_deployment_manifest_id",
                    "manifest latest deployment manifest id metadata after v1 deploy") ==
                    deployment_v1.manifest_id.to_string(),
                "manifest metadata should mirror the first deployment manifest id");
        require(require_metadata_string(
                    manifest_metadata_store,
                    manifest_id,
                    "ui.workbench.manifest.latest_deployment_revision_id",
                    "manifest latest deployment revision id metadata after v1 deploy") ==
                    deployment_v1.revision_id.to_string(),
                "manifest metadata should mirror the first deployment revision id");
        require(require_metadata_string(
                    manifest_metadata_store,
                    manifest_id,
                    "ui.workbench.manifest.latest_deployment_manifest_key",
                    "manifest latest deployment manifest key metadata after v1 deploy") ==
                    deployment_v1.manifest_key,
                "manifest metadata should mirror the first deployment manifest key");

        auto manifest_v2 = make_manifest({2, 0, 0});
        const StableId manifest_v2_id =
            require_ok(manifest_control_plane.upsert_manifest(manifest_v2),
                       "manifest latest-deployment metadata v2 upsert failed");
        require(manifest_v2_id == manifest_id,
                "manifest latest-deployment metadata refresh should preserve manifest identity");
        const auto deployment_v2 =
            require_ok(manifest_control_plane.deploy_manifest_by_key("smoke.layout",
                                                                    "manifest metadata deploy v2"),
                       "manifest latest-deployment metadata v2 deploy failed");

        require(require_metadata_string(manifest_metadata_store,
                                        manifest_id,
                                        "ui.workbench.manifest.latest_deployment_id",
                                        "manifest latest deployment id metadata after v2 deploy") ==
                    deployment_v2.deployment_id.to_string(),
                "manifest metadata should refresh to the latest deployment id");
        require(require_metadata_string(
                    manifest_metadata_store,
                    manifest_id,
                    "ui.workbench.manifest.latest_deployment_manifest_id",
                    "manifest latest deployment manifest id metadata after v2 deploy") ==
                    deployment_v2.manifest_id.to_string(),
                "manifest metadata should refresh to the latest deployment manifest id");
        require(require_metadata_string(
                    manifest_metadata_store,
                    manifest_id,
                    "ui.workbench.manifest.latest_deployment_revision_id",
                    "manifest latest deployment revision id metadata after v2 deploy") ==
                    deployment_v2.revision_id.to_string(),
                "manifest metadata should refresh to the latest deployment revision id");
        require(require_metadata_string(
                    manifest_metadata_store,
                    manifest_id,
                    "ui.workbench.manifest.latest_deployment_manifest_key",
                    "manifest latest deployment manifest key metadata after v2 deploy") ==
                    deployment_v2.manifest_key,
                "manifest metadata should refresh to the latest deployment manifest key");
    }

    {
        auto lifecycle_only_workbench = std::make_shared<Workbench>();
        WorkbenchControlPlane lifecycle_only_control_plane(lifecycle_only_workbench);

        auto& lifecycle_only_registry = ObjectRegistry::instance();
        lifecycle_only_registry.clear();
        core::LifecycleKernel lifecycle_only;
        lifecycle_only_control_plane.attach_registry(&lifecycle_only_registry);
        lifecycle_only_control_plane.attach_lifecycle_kernel(&lifecycle_only);

        auto lifecycle_only_manifest = make_manifest({1, 1, 0});
        lifecycle_only_manifest.manifest_key = "lifecycle.only.layout";
        lifecycle_only_manifest.display_name = "Lifecycle Only Layout";
        lifecycle_only_manifest.surfaces.front().panel.panel_key = "lifecycle_primary";
        lifecycle_only_manifest.surfaces.front().panel.title = "Lifecycle Primary";
        lifecycle_only_manifest.surfaces.front().binding_key = "lifecycle.primary.panel";
        lifecycle_only_manifest.surfaces.front().primary_path = "workbench/lifecycle_primary.json";

        const StableId lifecycle_only_manifest_id =
            require_ok(lifecycle_only_control_plane.upsert_manifest(lifecycle_only_manifest),
                       "lifecycle-only manifest upsert failed");
        const auto lifecycle_only_deployment =
            require_ok(lifecycle_only_control_plane.deploy_manifest_by_key(
                           lifecycle_only_manifest.manifest_key,
                           "lifecycle-only deploy"),
                       "lifecycle-only manifest deploy failed");
        WorkbenchDeliveryRequest lifecycle_only_request;
        lifecycle_only_request.label = "Lifecycle Only Bundle";
        const auto lifecycle_only_bundle =
            require_ok(lifecycle_only_control_plane.capture_delivery_bundle(lifecycle_only_request),
                       "lifecycle-only delivery capture failed");
        const auto lifecycle_only_snapshot = lifecycle_only_control_plane.snapshot();
        require(lifecycle_only_snapshot.latest_revision.has_value(),
                "lifecycle-only snapshot should expose the latest revision");

        require(lifecycle_only.session_fact("ui.workbench.control_plane.manifest_count") == "1",
                "lifecycle-only control plane should mirror manifest_count without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.deployment_count") == "1",
                "lifecycle-only control plane should mirror deployment_count without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.binding_count") == "1",
                "lifecycle-only control plane should mirror binding_count without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.bridge_count") == "0",
                "lifecycle-only control plane should mirror bridge_count without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.task_count") == "0",
                "lifecycle-only control plane should mirror task_count without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.runner_state") == "stopped",
                "lifecycle-only control plane should mirror runner_state without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.background_running") ==
                    "false",
                "lifecycle-only control plane should mirror background_running without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.background_busy") ==
                    "false",
                "lifecycle-only control plane should mirror background_busy without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.runner_last_error").empty(),
                "lifecycle-only control plane should mirror runner_last_error without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.latest_deployment_id") ==
                    lifecycle_only_deployment.deployment_id.to_string(),
                "lifecycle-only control plane should mirror latest_deployment_id without metadata");
        require(lifecycle_only.session_fact(
                    "ui.workbench.control_plane.latest_deployment_manifest_id") ==
                    lifecycle_only_deployment.manifest_id.to_string(),
                "lifecycle-only control plane should mirror latest_deployment_manifest_id without metadata");
        require(lifecycle_only.session_fact(
                    "ui.workbench.control_plane.latest_deployment_revision_id") ==
                    lifecycle_only_deployment.revision_id.to_string(),
                "lifecycle-only control plane should mirror latest_deployment_revision_id without metadata");
        require(lifecycle_only.session_fact(
                    "ui.workbench.control_plane.latest_deployment_manifest_key") ==
                    lifecycle_only_deployment.manifest_key,
                "lifecycle-only control plane should mirror latest_deployment_manifest_key without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.latest_revision_id") ==
                    lifecycle_only_snapshot.latest_revision->revision_id.to_string(),
                "lifecycle-only control plane should mirror latest_revision_id without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.latest_layout_revision") ==
                    std::to_string(lifecycle_only_snapshot.latest_revision->layout_revision),
                "lifecycle-only control plane should mirror latest_layout_revision without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.last_manifest_id") ==
                    lifecycle_only_manifest_id.to_string(),
                "lifecycle-only control plane should mirror last_manifest_id without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.last_manifest_key") ==
                    lifecycle_only_manifest.manifest_key,
                "lifecycle-only control plane should mirror last_manifest_key without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.last_deployment_id") ==
                    lifecycle_only_deployment.deployment_id.to_string(),
                "lifecycle-only control plane should mirror last_deployment_id without metadata");
        require(lifecycle_only.session_fact(
                    "ui.workbench.control_plane.last_deployment_manifest_key") ==
                    lifecycle_only_deployment.manifest_key,
                "lifecycle-only control plane should mirror last_deployment_manifest_key without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.last_bundle_id") ==
                    lifecycle_only_bundle.bundle_id.to_string(),
                "lifecycle-only control plane should mirror last_bundle_id without metadata");
        require(lifecycle_only.session_fact("ui.workbench.control_plane.last_bundle_label") ==
                    lifecycle_only_bundle.label,
                "lifecycle-only control plane should mirror last_bundle_label without metadata");
    }

    auto workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane control_plane(workbench);

    auto& registry = ObjectRegistry::instance();
    registry.clear();
    InMemoryMetadataStore metadata_store;
    core::LifecycleKernel lifecycle;
    control_plane.attach_registry(&registry);
    control_plane.attach_metadata_store(&metadata_store);

    const SemanticVersion latest_version{2, 0, 0};
    const SemanticVersion stale_version{1, 0, 0};

    auto manifest = make_manifest(latest_version);
    const StableId manifest_id = require_ok(control_plane.upsert_manifest(manifest),
                                            "manifest upsert failed");
    require(!manifest_id.is_nil(), "manifest id should not be nil");

    auto stored_manifest = control_plane.manifest_by_key("smoke.layout");
    require(stored_manifest.has_value(), "manifest lookup by key failed");
    require(stored_manifest->surfaces.size() == 1, "stored manifest surface count mismatch");
    require(stored_manifest->manifest_version.to_string() == latest_version.to_string(),
            "stored manifest should keep the latest version");
    const auto manifest_object = registry.find<WorkbenchManifest>(manifest_id);
    require(manifest_object != nullptr,
            "control plane manifest upsert should register the manifest runtime object");
    require(manifest_object->manifest_id == manifest_id,
            "registered manifest runtime object should preserve manifest id");
    require(require_metadata_string(metadata_store,
                                    manifest_id,
                                    "ui.workbench.manifest.object_kind",
                                    "control-plane manifest object kind metadata") == "manifest",
            "control plane manifest metadata should expose object kind");
    require(require_metadata_string(metadata_store,
                                    manifest_id,
                                    "ui.workbench.manifest.version",
                                    "control-plane manifest version metadata") ==
                latest_version.to_string(),
            "control plane manifest metadata should expose the latest version");

    const i64 manifest_count_before_workspace_rejection = control_plane.snapshot().manifest_count;
    auto foreign_panel_manifest = make_manifest({3, 0, 0});
    foreign_panel_manifest.surfaces.front().panel.workspace_key = "foreign_workspace";
    auto foreign_panel_upsert = control_plane.upsert_manifest(foreign_panel_manifest);
    require(!foreign_panel_upsert.ok(), "foreign panel workspace manifest upsert should fail");
    require(foreign_panel_upsert.error().code() == StatusCode::FailedPrecondition,
            "foreign panel workspace manifest upsert should fail with failed_precondition");
    require_contains(foreign_panel_upsert.error().message(),
                     "primary",
                     "foreign panel workspace rejection should report the offending panel_key");
    require_contains(foreign_panel_upsert.error().message(),
                     "panel.workspace_key",
                     "foreign panel workspace rejection should report the offending field");

    stored_manifest = control_plane.manifest_by_key("smoke.layout");
    require(stored_manifest.has_value(), "catalog should retain the previous manifest after panel rejection");
    require(stored_manifest->manifest_id == manifest_id,
            "foreign panel workspace rejection should preserve the stored manifest id");
    require(stored_manifest->manifest_version.to_string() == latest_version.to_string(),
            "foreign panel workspace rejection should not replace the stored manifest");
    require(control_plane.snapshot().manifest_count == manifest_count_before_workspace_rejection,
            "foreign panel workspace rejection should not change manifest_count");

    auto foreign_bridge_manifest = make_manifest({4, 0, 0});
    foreign_bridge_manifest.surfaces.front().bridges.push_back(make_bridge());
    foreign_bridge_manifest.surfaces.front().bridges.front().contract.workspace_key = "foreign_workspace";
    auto foreign_bridge_upsert = control_plane.upsert_manifest(foreign_bridge_manifest);
    require(!foreign_bridge_upsert.ok(), "foreign bridge workspace manifest upsert should fail");
    require(foreign_bridge_upsert.error().code() == StatusCode::FailedPrecondition,
            "foreign bridge workspace manifest upsert should fail with failed_precondition");
    require_contains(foreign_bridge_upsert.error().message(),
                     "primary",
                     "foreign bridge workspace rejection should report the offending panel_key");
    require_contains(foreign_bridge_upsert.error().message(),
                     "bridges[*].contract.workspace_key",
                     "foreign bridge workspace rejection should report the offending field");

    stored_manifest = control_plane.manifest_by_key("smoke.layout");
    require(stored_manifest.has_value(), "catalog should retain the previous manifest after bridge rejection");
    require(stored_manifest->manifest_id == manifest_id,
            "foreign bridge workspace rejection should preserve the stored manifest id");
    require(stored_manifest->manifest_version.to_string() == latest_version.to_string(),
            "foreign bridge workspace rejection should not replace the stored manifest");
    require(stored_manifest->surfaces.front().bridges.empty(),
            "foreign bridge workspace rejection should keep the prior manifest content");
    require(control_plane.snapshot().manifest_count == manifest_count_before_workspace_rejection,
            "foreign bridge workspace rejection should not change manifest_count");

    const auto deployment =
        require_ok(control_plane.deploy_manifest_by_key("smoke.layout", "smoke deploy"),
                   "manifest deploy failed");
    require(deployment.manifest_id == manifest_id, "deployment manifest id mismatch");
    require(deployment.manifest_version.to_string() == latest_version.to_string(),
            "deployment manifest version mismatch");
    require(deployment.layout_revision >= 1, "deployment should advance layout revision");
    control_plane.attach_lifecycle_kernel(&lifecycle);

    automation::TaskQueue task_queue;
    control_plane.attach_task_queue(&task_queue);

    auto queued_template =
        require_ok(load_workbench_batch_template("rename_sequence"),
                   "load queued automation batch template");
    const auto* queued_panel = workbench->panel_by_key("primary");
    require(queued_panel != nullptr, "queued automation batch should target the primary panel");

    WorkbenchBatchRequest queued_request;
    queued_request.task_name = "Smoke Auto Batch";
    queued_request.batch_key = "smoke.auto.batch";
    queued_request.scope_panel_ids = {queued_panel->id};
    const auto queued_task_id =
        require_ok(control_plane.enqueue_batch(queued_template, queued_request),
                   "enqueue queued automation batch");

    const auto queued_snapshot = control_plane.collaboration().snapshot();
    const auto queued_thread_key =
        std::string("automation.smoke_auto_batch.") + queued_task_id.to_string();
    const auto* queued_thread = find_thread_by_key(queued_snapshot, queued_thread_key);
    require(queued_thread != nullptr,
            "queued automation batch should create a collaboration thread automatically");
    const auto* queued_entry = find_thread_entry(queued_snapshot,
                                                 queued_thread->thread_id,
                                                 WorkbenchCollaborationEntryKind::Automation);
    require(queued_entry != nullptr,
            "queued automation batch should create an automation collaboration entry");
    require(queued_entry->task_id == queued_task_id,
            "queued automation entry should point at the enqueued task");
    require_contains(queued_entry->summary,
                     "Queued automation task Smoke Auto Batch",
                     "queued automation entry should summarize the queued task");
    require_contains(queued_entry->detail,
                     "batch_key=smoke.auto.batch",
                     "queued automation entry should preserve the batch key in detail");
    control_plane.attach_task_queue(nullptr);

    {
        auto seeded_workbench = std::make_shared<Workbench>();
        WorkbenchTaskStateInfo seeded_task;
        seeded_task.name = "Seeded Auto Batch";
        seeded_task.batch_key = "seeded.auto.batch";
        seeded_task.state = WorkbenchTaskState::Failed;
        seeded_task.detail = "seeded task detail";
        seeded_task.last_error = "seeded task error";
        const auto seeded_task_id =
            require_ok(seeded_workbench->register_task(seeded_task),
                       "register seeded automation task");

        WorkbenchControlPlane seeded_control_plane(seeded_workbench);
        const auto seeded_snapshot = seeded_control_plane.collaboration().snapshot();
        const auto seeded_thread_key =
            std::string("automation.seeded_auto_batch.") + seeded_task_id.to_string();
        const auto* seeded_thread = find_thread_by_key(seeded_snapshot, seeded_thread_key);
        require(seeded_thread != nullptr,
                "preexisting automation task should be mirrored when the control plane starts");
        const auto* seeded_entry = find_thread_entry(seeded_snapshot,
                                                     seeded_thread->thread_id,
                                                     WorkbenchCollaborationEntryKind::Automation);
        require(seeded_entry != nullptr,
                "preexisting automation task should seed an automation collaboration entry");
        require(seeded_entry->task_id == seeded_task_id,
                "seeded automation entry should point at the preexisting task");
        require_contains(seeded_entry->summary,
                         "Failed automation task Seeded Auto Batch",
                         "seeded automation entry should preserve the existing task state");
        require_contains(seeded_entry->detail,
                         "batch_key=seeded.auto.batch",
                         "seeded automation entry should preserve the batch key");
        require_contains(seeded_entry->detail,
                         "seeded task detail",
                         "seeded automation entry should preserve the task detail");
        require_contains(seeded_entry->detail,
                         "last_error=seeded task error",
                         "seeded automation entry should preserve the task error");
        require_ok(seeded_workbench->update_task_state(seeded_task_id,
                                                       WorkbenchTaskState::Failed,
                                                       1.0f,
                                                       "seeded task detail refined",
                                                       "seeded task error refined"),
                   "refine seeded automation task");
        const auto seeded_updated_entries =
            seeded_control_plane.collaboration().entries_for_thread(seeded_thread->thread_id);
        i32 seeded_automation_entry_count = 0;
        bool found_seeded_original_entry = false;
        bool found_seeded_refined_entry = false;
        for (const auto& entry : seeded_updated_entries) {
            if (entry.kind != WorkbenchCollaborationEntryKind::Automation) {
                continue;
            }
            ++seeded_automation_entry_count;
            if (entry.detail.find("seeded task detail; last_error=seeded task error") != std::string::npos) {
                found_seeded_original_entry = true;
            }
            if (entry.detail.find("seeded task detail refined; last_error=seeded task error refined") !=
                std::string::npos) {
                found_seeded_refined_entry = true;
            }
        }
        require(seeded_automation_entry_count == 2,
                "same-state seeded automation task update should append a second automation entry");
        require(found_seeded_original_entry,
                "same-state seeded automation task update should preserve the original automation entry");
        require(found_seeded_refined_entry,
                "same-state seeded automation task update should append the refined automation entry");
        require(seeded_control_plane.snapshot().task_count == 1,
                "seeded control plane snapshot should report the preexisting task");
        require(seeded_control_plane.snapshot().collaboration_thread_count == 1,
                "seeded control plane snapshot should report the seeded automation thread");
        require(seeded_control_plane.snapshot().collaboration_entry_count == 2,
                "seeded control plane snapshot should report both seeded automation entries");
    }

    const auto stale_manifest = make_manifest(stale_version);
    auto stale_upsert = control_plane.upsert_manifest(stale_manifest);
    require(!stale_upsert.ok(), "stale manifest upsert should fail");
    require(stale_upsert.error().code() == StatusCode::FailedPrecondition,
            "stale manifest upsert should fail with failed_precondition");
    require_contains(stale_upsert.error().message(),
                     "incoming 1.0.0 is older than latest deployed 2.0.0",
                     "stale manifest upsert should report deployed version floor");

    stored_manifest = control_plane.manifest_by_key("smoke.layout");
    require(stored_manifest.has_value(), "latest manifest should remain in the catalog");
    require(stored_manifest->manifest_version.to_string() == latest_version.to_string(),
            "catalog should not roll back after stale upsert rejection");
    require(count_version_regression_audits(workbench, "smoke.layout", stale_version, latest_version) == 1,
            "stale manifest upsert should record one warning audit");

    namespace fs = std::filesystem;
    const fs::path temp_root =
        fs::temp_directory_path() / "hola_workbench_control_plane_script_api_smoke";
    std::error_code ec;
    fs::remove_all(temp_root, ec);

    auto stale_bundle =
        require_ok(control_plane.capture_delivery_bundle(), "capture delivery bundle failed");
    stale_bundle.label = "stale_manifest_bundle";
    stale_bundle.manifest = stale_manifest;
    stale_bundle.deployment.reset();

    const auto package_path = temp_root / "stale_manifest_bundle.hwbundle";
    const auto saved_path =
        require_ok(control_plane.save_delivery_package(stale_bundle, package_path.string()),
                   "save stale delivery package failed");
    auto stale_bundle_load = control_plane.load_delivery_package(saved_path, false, false);
    require(!stale_bundle_load.ok(), "stale delivery package load should fail");
    require(stale_bundle_load.error().code() == StatusCode::FailedPrecondition,
            "stale delivery package load should fail with failed_precondition");
    require_contains(stale_bundle_load.error().message(),
                     "incoming 1.0.0 is older than latest deployed 2.0.0",
                     "stale delivery package load should report deployed version floor");

    stored_manifest = control_plane.manifest_by_key("smoke.layout");
    require(stored_manifest.has_value(),
            "latest manifest should remain in the catalog after stale bundle load");
    require(stored_manifest->manifest_version.to_string() == latest_version.to_string(),
            "catalog should not roll back after stale bundle rejection");
    require(count_version_regression_audits(workbench, "smoke.layout", stale_version, latest_version) == 2,
            "stale delivery package load should record one additional warning audit");

    const auto* capture_bridge_panel = workbench->panel_by_key("primary");
    require(capture_bridge_panel != nullptr,
            "workspace rejection bridge setup should include the primary panel");

    WorkbenchBridgeContract captured_bridge_contract;
    captured_bridge_contract.contract_key = "smoke.delivery.bridge";
    captured_bridge_contract.display_name = "Smoke Delivery Bridge";
    captured_bridge_contract.endpoint_key = "smoke.delivery.bridge";
    captured_bridge_contract.channel = WorkbenchBridgeChannel::Delivery;
    captured_bridge_contract.workspace_key = capture_bridge_panel->workspace_key;

    const StableId captured_bridge_target_id = capture_bridge_panel->id;
    require(registry.contains(captured_bridge_target_id),
            "captured delivery bridge target should already be registered");
    const StableId captured_bridge_id =
        require_ok(upsert_workbench_bridge_contract(*workbench,
                                                    capture_bridge_panel->id,
                                                    captured_bridge_target_id,
                                                    captured_bridge_contract),
                   "upsert captured delivery bridge failed");

    const auto captured_delivery_scene =
        require_ok(control_plane.session().capture_scene("delivery.capture.primary",
                                                         "Delivery Capture Primary"),
                   "capture delivery primary scene failed");
    const auto switched_delivery_scene =
        require_ok(control_plane.session().switch_scene(captured_delivery_scene),
                   "switch delivery primary scene failed");
    require(switched_delivery_scene.scene_key == "delivery.capture.primary",
            "delivery primary scene switch should keep the scene key");
    require(control_plane.session().active_scene_key() == "delivery.capture.primary",
            "delivery primary scene should be active before bundle capture");

    const auto snapshot_before_bundle_workspace_rejection = control_plane.snapshot();
    const auto deployment_before_bundle_workspace_rejection =
        control_plane.manifest_controller().latest_deployment();
    require(deployment_before_bundle_workspace_rejection.has_value(),
            "bundle workspace rejection baseline should include a deployment");
    const auto binding_before_bundle_workspace_rejection =
        control_plane.session().binding_by_key("primary.panel");
    require(binding_before_bundle_workspace_rejection.has_value(),
            "bundle workspace rejection baseline should include the primary binding");
    const auto* panel_before_bundle_workspace_rejection = workbench->panel_by_key("primary");
    require(panel_before_bundle_workspace_rejection != nullptr,
            "bundle workspace rejection baseline should include the primary panel");
    const auto* bridge_before_bundle_workspace_rejection = workbench->bridge(captured_bridge_id);
    require(bridge_before_bundle_workspace_rejection != nullptr,
            "bundle workspace rejection baseline should include the captured bridge");

    const auto captured_bundle_for_workspace_rejection =
        require_ok(control_plane.capture_delivery_bundle(), "capture workspace rejection bundle failed");
    require(captured_bundle_for_workspace_rejection.governance.snapshot.panels.size() == 1,
            "captured bundle should include exactly one governance panel");
    require(captured_bundle_for_workspace_rejection.governance.snapshot.bridges.size() == 1,
            "captured bundle should include exactly one governance bridge");
    require(captured_bundle_for_workspace_rejection.bindings.size() == 1,
            "captured bundle should include exactly one binding");
    require(captured_bundle_for_workspace_rejection.active_scene.has_value(),
            "captured bundle should include the active scene state");
    require(captured_bundle_for_workspace_rejection.active_scene->scene_key == "delivery.capture.primary",
            "captured bundle should keep the active scene key");
    require(captured_bundle_for_workspace_rejection.active_scene->display_name ==
                "Delivery Capture Primary",
            "captured bundle should keep the active scene display name");

    const auto& captured_panel = captured_bundle_for_workspace_rejection.governance.snapshot.panels.front();
    const auto& captured_bridge = captured_bundle_for_workspace_rejection.governance.snapshot.bridges.front();
    const std::string captured_bridge_identifier = captured_bridge.endpoint.empty()
        ? (captured_bridge.source_panel_id.is_nil()
               ? std::string("<unknown>")
               : captured_bridge.source_panel_id.to_string())
        : captured_bridge.endpoint;

    {
        auto foreign_panel_snapshot = captured_bundle_for_workspace_rejection.governance.snapshot;
        foreign_panel_snapshot.panels.front().workspace_key = "foreign_workspace";

        const auto snapshot_before_foreign_panel_restore_rejection = control_plane.snapshot();
        const auto deployment_before_foreign_panel_restore_rejection =
            control_plane.manifest_controller().latest_deployment();
        require(deployment_before_foreign_panel_restore_rejection.has_value(),
                "foreign panel restore rejection baseline should include a deployment");
        const auto binding_before_foreign_panel_restore_rejection =
            control_plane.session().binding_by_key("primary.panel");
        require(binding_before_foreign_panel_restore_rejection.has_value(),
                "foreign panel restore rejection baseline should include the primary binding");
        const auto* panel_before_foreign_panel_restore_rejection = workbench->panel_by_key("primary");
        require(panel_before_foreign_panel_restore_rejection != nullptr,
                "foreign panel restore rejection baseline should include the primary panel");
        const auto* bridge_before_foreign_panel_restore_rejection = workbench->bridge(captured_bridge_id);
        require(bridge_before_foreign_panel_restore_rejection != nullptr,
                "foreign panel restore rejection baseline should include the captured bridge");

        const auto foreign_panel_restore = workbench->restore_snapshot(foreign_panel_snapshot, false);
        require(!foreign_panel_restore.ok(),
                "foreign snapshot panel workspace restore should fail before mutating state");
        require(foreign_panel_restore.code() == StatusCode::FailedPrecondition,
                "foreign snapshot panel workspace restore should fail with failed_precondition");
        require_contains(
            foreign_panel_restore.message(),
            captured_panel.panel_key,
            "foreign snapshot panel workspace restore rejection should report the offending panel_key");
        require_contains(
            foreign_panel_restore.message(),
            "snapshot.panels[*].workspace_key",
            "foreign snapshot panel workspace restore rejection should report the offending field");

        require_workspace_rejection_preserves_state(
            control_plane,
            workbench,
            manifest_id,
            latest_version,
            deployment_before_foreign_panel_restore_rejection.value(),
            binding_before_foreign_panel_restore_rejection.value(),
            *panel_before_foreign_panel_restore_rejection,
            *bridge_before_foreign_panel_restore_rejection,
            snapshot_before_foreign_panel_restore_rejection,
            "foreign snapshot panel workspace restore rejection");
    }

    {
        auto foreign_bridge_snapshot = captured_bundle_for_workspace_rejection.governance.snapshot;
        auto foreign_bridge_contract =
            require_ok(deserialize_workbench_bridge_contract(foreign_bridge_snapshot.bridges.front().descriptor),
                       "deserialize captured bridge contract for direct restore workspace tamper failed");
        foreign_bridge_contract.workspace_key = "foreign_workspace";
        foreign_bridge_snapshot.bridges.front().descriptor =
            require_ok(serialize_workbench_bridge_contract(foreign_bridge_contract),
                       "serialize foreign bridge descriptor for direct restore failed");

        const auto snapshot_before_foreign_bridge_restore_rejection = control_plane.snapshot();
        const auto deployment_before_foreign_bridge_restore_rejection =
            control_plane.manifest_controller().latest_deployment();
        require(deployment_before_foreign_bridge_restore_rejection.has_value(),
                "foreign bridge restore rejection baseline should include a deployment");
        const auto binding_before_foreign_bridge_restore_rejection =
            control_plane.session().binding_by_key("primary.panel");
        require(binding_before_foreign_bridge_restore_rejection.has_value(),
                "foreign bridge restore rejection baseline should include the primary binding");
        const auto* panel_before_foreign_bridge_restore_rejection = workbench->panel_by_key("primary");
        require(panel_before_foreign_bridge_restore_rejection != nullptr,
                "foreign bridge restore rejection baseline should include the primary panel");
        const auto* bridge_before_foreign_bridge_restore_rejection = workbench->bridge(captured_bridge_id);
        require(bridge_before_foreign_bridge_restore_rejection != nullptr,
                "foreign bridge restore rejection baseline should include the captured bridge");

        const auto foreign_bridge_restore = workbench->restore_snapshot(foreign_bridge_snapshot, false);
        require(!foreign_bridge_restore.ok(),
                "foreign snapshot bridge workspace restore should fail before mutating state");
        require(foreign_bridge_restore.code() == StatusCode::FailedPrecondition,
                "foreign snapshot bridge workspace restore should fail with failed_precondition");
        require_contains(
            foreign_bridge_restore.message(),
            captured_bridge_identifier,
            "foreign snapshot bridge workspace restore rejection should report the offending bridge");
        require_contains(
            foreign_bridge_restore.message(),
            "snapshot.bridges[*].descriptor.workspace_key",
            "foreign snapshot bridge workspace restore rejection should report the offending field");

        require_workspace_rejection_preserves_state(
            control_plane,
            workbench,
            manifest_id,
            latest_version,
            deployment_before_foreign_bridge_restore_rejection.value(),
            binding_before_foreign_bridge_restore_rejection.value(),
            *panel_before_foreign_bridge_restore_rejection,
            *bridge_before_foreign_bridge_restore_rejection,
            snapshot_before_foreign_bridge_restore_rejection,
            "foreign snapshot bridge workspace restore rejection");
    }

    const auto captured_bundle_json =
        require_ok(control_plane.serialize_delivery_bundle(captured_bundle_for_workspace_rejection),
                   "serialize workspace rejection bundle failed");
    const auto captured_governance_json =
        require_ok(serialize_workbench_governance_bundle(
                       *workbench,
                       captured_bundle_for_workspace_rejection.governance),
                   "serialize governance bundle for workspace rejection failed");

    auto foreign_panel_governance = captured_bundle_for_workspace_rejection.governance;
    foreign_panel_governance.snapshot.panels.front().workspace_key = "foreign_workspace";
    const auto foreign_panel_governance_json =
        require_ok(serialize_workbench_governance_bundle(*workbench, foreign_panel_governance),
                   "serialize foreign panel governance bundle for workspace tamper failed");

    std::string foreign_panel_bundle_json = captured_bundle_json;
    replace_once_or_fail(foreign_panel_bundle_json,
                         json_string_literal(captured_governance_json),
                         json_string_literal(foreign_panel_governance_json),
                         "foreign panel workspace tamper should replace governance_json");

    auto foreign_panel_bundle =
        deserialize_workbench_delivery_bundle(*workbench, foreign_panel_bundle_json);
    require(!foreign_panel_bundle.ok(),
            "foreign governance panel workspace delivery bundle deserialize should fail");
    require(foreign_panel_bundle.error().code() == StatusCode::FailedPrecondition,
            "foreign governance panel workspace delivery bundle should fail with failed_precondition");
    require_contains(
        foreign_panel_bundle.error().message(),
        captured_panel.panel_key,
        "foreign governance panel workspace rejection should report the offending panel_key");
    require_contains(
        foreign_panel_bundle.error().message(),
        "governance.snapshot.panels[*].workspace_key",
        "foreign governance panel workspace rejection should report the offending field");

    require_workspace_rejection_preserves_state(control_plane,
                                                workbench,
                                                manifest_id,
                                                latest_version,
                                                deployment_before_bundle_workspace_rejection.value(),
                                                binding_before_bundle_workspace_rejection.value(),
                                                *panel_before_bundle_workspace_rejection,
                                                *bridge_before_bundle_workspace_rejection,
                                                snapshot_before_bundle_workspace_rejection,
                                                "foreign governance panel workspace rejection");

    auto foreign_bridge_governance = captured_bundle_for_workspace_rejection.governance;
    auto foreign_bridge_contract = require_ok(
        deserialize_workbench_bridge_contract(foreign_bridge_governance.snapshot.bridges.front().descriptor),
        "deserialize captured bridge contract for workspace tamper failed");
    foreign_bridge_contract.workspace_key = "foreign_workspace";
    foreign_bridge_governance.snapshot.bridges.front().descriptor =
        require_ok(serialize_workbench_bridge_contract(foreign_bridge_contract),
                   "serialize foreign bridge descriptor failed");
    const auto foreign_bridge_governance_json =
        require_ok(serialize_workbench_governance_bundle(*workbench, foreign_bridge_governance),
                   "serialize foreign bridge governance bundle for workspace tamper failed");

    std::string foreign_bridge_bundle_json = captured_bundle_json;
    replace_once_or_fail(foreign_bridge_bundle_json,
                         json_string_literal(captured_governance_json),
                         json_string_literal(foreign_bridge_governance_json),
                         "foreign bridge descriptor workspace tamper should replace governance_json");

    auto foreign_bridge_bundle =
        deserialize_workbench_delivery_bundle(*workbench, foreign_bridge_bundle_json);
    require(!foreign_bridge_bundle.ok(),
            "foreign governance bridge workspace delivery bundle deserialize should fail");
    require(foreign_bridge_bundle.error().code() == StatusCode::FailedPrecondition,
            "foreign governance bridge workspace delivery bundle should fail with failed_precondition");
    require_contains(
        foreign_bridge_bundle.error().message(),
        captured_bridge.endpoint,
        "foreign governance bridge workspace rejection should report the offending endpoint");
    require_contains(
        foreign_bridge_bundle.error().message(),
        "governance.snapshot.bridges[*].descriptor.workspace_key",
        "foreign governance bridge workspace rejection should report the offending field");

    require_workspace_rejection_preserves_state(control_plane,
                                                workbench,
                                                manifest_id,
                                                latest_version,
                                                deployment_before_bundle_workspace_rejection.value(),
                                                binding_before_bundle_workspace_rejection.value(),
                                                *panel_before_bundle_workspace_rejection,
                                                *bridge_before_bundle_workspace_rejection,
                                                snapshot_before_bundle_workspace_rejection,
                                                "foreign governance bridge workspace rejection");

    const auto& captured_binding = captured_bundle_for_workspace_rejection.bindings.front();
    const std::string cache_primary_path = captured_binding.cache.primary_path.empty()
        ? captured_binding.primary_path
        : captured_binding.cache.primary_path;
    const std::string cache_recovery_path = captured_binding.cache.recovery_path.empty()
        ? captured_binding.recovery_path
        : captured_binding.cache.recovery_path;

    std::string foreign_binding_bundle_json = captured_bundle_json;
    replace_once_or_fail(
        foreign_binding_bundle_json,
        "\"binding_key\":\"" + captured_binding.binding_key + "\",\"module\":\"" +
            captured_binding.module + "\",\"surface\":\"" + captured_binding.surface +
            "\",\"kind\":\"" + captured_binding.kind + "\",\"cache\":{\"primary_path\":\"" +
            cache_primary_path + "\",\"recovery_path\":\"" + cache_recovery_path +
            "\",\"workspace_key\":\"" + captured_binding.cache.workspace_key + "\"",
        "\"binding_key\":\"" + captured_binding.binding_key + "\",\"module\":\"" +
            captured_binding.module + "\",\"surface\":\"" + captured_binding.surface +
            "\",\"kind\":\"" + captured_binding.kind + "\",\"cache\":{\"primary_path\":\"" +
            cache_primary_path + "\",\"recovery_path\":\"" + cache_recovery_path +
            "\",\"workspace_key\":\"foreign_workspace\"",
        "foreign binding cache workspace tamper should target the captured binding");

    auto foreign_binding_bundle =
        deserialize_workbench_delivery_bundle(*workbench, foreign_binding_bundle_json);
    require(!foreign_binding_bundle.ok(),
            "foreign binding cache workspace delivery bundle deserialize should fail");
    require(foreign_binding_bundle.error().code() == StatusCode::FailedPrecondition,
            "foreign binding cache workspace delivery bundle should fail with failed_precondition");
    require_contains(
        foreign_binding_bundle.error().message(),
        captured_binding.binding_key,
        "foreign binding cache workspace rejection should report the offending binding_key");
    require_contains(
        foreign_binding_bundle.error().message(),
        "bindings[*].cache.workspace_key",
        "foreign binding cache workspace rejection should report the offending field");

    require_workspace_rejection_preserves_state(control_plane,
                                                workbench,
                                                manifest_id,
                                                latest_version,
                                                deployment_before_bundle_workspace_rejection.value(),
                                                binding_before_bundle_workspace_rejection.value(),
                                                *panel_before_bundle_workspace_rejection,
                                                *bridge_before_bundle_workspace_rejection,
                                                snapshot_before_bundle_workspace_rejection,
                                                "foreign binding cache workspace rejection");

    WorkbenchSurfaceDescriptor secondary_surface;
    secondary_surface.panel.panel_key = "secondary";
    secondary_surface.panel.title = "Secondary";
    secondary_surface.binding_key = "secondary.panel";
    secondary_surface.primary_path = "workbench/secondary.json";
    secondary_surface.recovery_path = "recovery/secondary.autosave";
    require_ok(control_plane.register_surface(secondary_surface),
               "register secondary restore-sync surface failed");
    require(control_plane.session().binding_by_key("secondary.panel").has_value(),
            "secondary binding should exist before restore-sync delivery load");
    require(control_plane.snapshot().binding_count == 2,
            "secondary binding should increase control-plane binding_count");

    const auto restore_sync_path =
        temp_root / "binding_restore_sync_bundle.hwbundle";
    const auto collaboration_summary_before_save = control_plane.collaboration().summary();
    const auto restore_sync_saved_path =
        require_ok(control_plane.save_delivery_package(captured_bundle_for_workspace_rejection,
                                                       restore_sync_path.string()),
                   "save restore-sync delivery bundle failed");
    const auto auto_handoff_summary_before_load = control_plane.collaboration().summary();
    require(auto_handoff_summary_before_load.thread_count ==
                collaboration_summary_before_save.thread_count + 1,
            "saving the delivery bundle should append one collaboration handoff thread");
    require(auto_handoff_summary_before_load.pending_review_count ==
                collaboration_summary_before_save.pending_review_count + 1,
            "saved delivery handoff should add one pending review thread");
    require(auto_handoff_summary_before_load.entry_count ==
                collaboration_summary_before_save.entry_count + 1,
            "saving the delivery bundle should append one handoff entry");
    const auto auto_handoff_thread_before_load = control_plane.collaboration().latest_thread();
    require(auto_handoff_thread_before_load.has_value(),
            "saved delivery handoff thread should be visible before loading the bundle");
    require(auto_handoff_thread_before_load->bundle_label ==
                captured_bundle_for_workspace_rejection.label,
            "saved delivery handoff should keep the bundle label");
    require(auto_handoff_thread_before_load->delivery_path == restore_sync_saved_path,
            "saved delivery handoff should keep the saved package path");
    require(auto_handoff_thread_before_load->review_state == WorkbenchReviewState::Pending,
            "saved delivery handoff should remain pending review");
    const auto stale_delivery_scene =
        require_ok(control_plane.session().capture_scene("delivery.capture.stale",
                                                         "Delivery Capture Stale"),
                   "capture stale delivery scene failed");
    require_ok(control_plane.session().switch_scene(stale_delivery_scene),
               "switch stale delivery scene failed");
    require(control_plane.session().active_scene_key() == "delivery.capture.stale",
            "stale delivery scene should be active before bundle restore");
    const auto restored_sync_bundle =
        require_ok(control_plane.load_delivery_package(restore_sync_saved_path, true, false),
                   "load restore-sync delivery bundle failed");
    require(restored_sync_bundle.bindings.size() == 1,
            "restore-sync delivery bundle should still describe one binding");
    require(restored_sync_bundle.active_scene.has_value(),
            "restored delivery bundle should keep the active scene state");
    require(restored_sync_bundle.active_scene->scene_key == "delivery.capture.primary",
            "restored delivery bundle should keep the captured scene key");
    require(restored_sync_bundle.collaboration.has_value(),
            "saved delivery bundle should persist collaboration handoff state");
    const auto* restored_auto_handoff_thread =
        find_thread_by_delivery_path(restored_sync_bundle.collaboration.value(),
                                     restore_sync_saved_path);
    require(restored_auto_handoff_thread != nullptr,
            "saved delivery bundle collaboration snapshot should keep the handoff thread");
    require(restored_auto_handoff_thread->bundle_label ==
                captured_bundle_for_workspace_rejection.label,
            "saved delivery bundle collaboration thread should keep the bundle label");
    require(restored_auto_handoff_thread->review_state == WorkbenchReviewState::Pending,
            "saved delivery bundle collaboration thread should stay pending review");
    const auto* restored_auto_handoff_entry =
        find_thread_entry(restored_sync_bundle.collaboration.value(),
                          restored_auto_handoff_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Handoff);
    require(restored_auto_handoff_entry != nullptr,
            "saved delivery bundle collaboration snapshot should keep the handoff entry");
    require(restored_auto_handoff_entry->summary == "Saved delivery bundle is ready for review",
            "saved delivery bundle collaboration entry should keep the generated summary");
    const auto auto_handoff_summary_after_load = control_plane.collaboration().summary();
    require(auto_handoff_summary_after_load.thread_count ==
                auto_handoff_summary_before_load.thread_count,
            "loading the saved delivery bundle should not duplicate the auto handoff thread");
    require(auto_handoff_summary_after_load.entry_count ==
                auto_handoff_summary_before_load.entry_count,
            "loading the saved delivery bundle should not duplicate the auto handoff entry");
    require(control_plane.session().bindings().size() == 1,
            "delivery restore should replace the session binding set");
    require(control_plane.session().binding_by_key("primary.panel").has_value(),
            "primary binding should remain after restore-sync delivery load");
    require(!control_plane.session().binding_by_key("secondary.panel").has_value(),
            "delivery restore should remove stale secondary binding");
    require(control_plane.session().active_scene_key() == "delivery.capture.primary",
            "delivery restore should restore the captured active scene");
    require(lifecycle.session_fact("ui.workbench.scene_key") == "delivery.capture.primary",
            "delivery restore should resync the lifecycle active scene fact");
    require(workbench->panel_by_key("secondary") == nullptr,
            "delivery restore should remove the secondary panel from the restored snapshot");
    require(require_metadata_i64(metadata_store,
                                 workbench->id(),
                                 "ui.workbench.session.binding_count",
                                 "restore-sync binding count metadata") == 1,
            "delivery restore should mirror the replaced binding_count to metadata");

    auto snapshot = control_plane.snapshot();
    require(snapshot.manifest_count == 1, "snapshot manifest count mismatch");
    require(snapshot.deployment_count == 1, "snapshot deployment count mismatch");
    require(snapshot.binding_count == 1, "snapshot should expose the restored binding count");
    require(snapshot.latest_deployment.has_value(),
            "snapshot should expose the latest deployment");
    require(snapshot.latest_revision.has_value(), "snapshot should expose latest revision");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.control_plane.latest_deployment_id",
                                    "latest deployment id metadata") ==
                snapshot.latest_deployment->deployment_id.to_string(),
            "control-plane metadata should expose the latest deployment id");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.control_plane.latest_deployment_manifest_id",
                                    "latest deployment manifest id metadata") ==
                snapshot.latest_deployment->manifest_id.to_string(),
            "control-plane metadata should expose the latest deployment manifest id");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.control_plane.latest_deployment_revision_id",
                                    "latest deployment revision id metadata") ==
                snapshot.latest_deployment->revision_id.to_string(),
            "control-plane metadata should expose the latest deployment revision id");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.control_plane.latest_deployment_manifest_key",
                                    "latest deployment manifest key metadata") ==
                snapshot.latest_deployment->manifest_key,
            "control-plane metadata should expose the latest deployment manifest key");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.control_plane.latest_revision_id",
                                    "latest revision id metadata") ==
                snapshot.latest_revision->revision_id.to_string(),
            "control-plane metadata should expose the latest revision id");
    require(require_metadata_i64(metadata_store,
                                 workbench->id(),
                                 "ui.workbench.control_plane.latest_layout_revision",
                                 "latest layout revision metadata") ==
                snapshot.latest_revision->layout_revision,
            "control-plane metadata should expose the latest layout revision");
    require(lifecycle.session_fact("ui.workbench.control_plane.latest_deployment_id") ==
                snapshot.latest_deployment->deployment_id.to_string(),
            "control-plane lifecycle facts should backfill the latest deployment id");
    require(lifecycle.session_fact("ui.workbench.control_plane.latest_deployment_manifest_id") ==
                snapshot.latest_deployment->manifest_id.to_string(),
            "control-plane lifecycle facts should backfill the latest deployment manifest id");
    require(lifecycle.session_fact("ui.workbench.control_plane.latest_deployment_revision_id") ==
                snapshot.latest_deployment->revision_id.to_string(),
            "control-plane lifecycle facts should backfill the latest deployment revision id");
    require(lifecycle.session_fact("ui.workbench.control_plane.latest_deployment_manifest_key") ==
                snapshot.latest_deployment->manifest_key,
            "control-plane lifecycle facts should backfill the latest deployment manifest key");
    require(lifecycle.session_fact("ui.workbench.control_plane.latest_revision_id") ==
                snapshot.latest_revision->revision_id.to_string(),
            "control-plane lifecycle facts should backfill the latest revision id");
    require(lifecycle.session_fact("ui.workbench.control_plane.latest_layout_revision") ==
                std::to_string(snapshot.latest_revision->layout_revision),
            "control-plane lifecycle facts should backfill the latest layout revision");
    const auto* restored_primary_panel = workbench->panel_by_key("primary");
    require(restored_primary_panel != nullptr,
            "restore-sync delivery load should keep the primary panel");
    const auto* restored_captured_bridge = workbench->bridge(captured_bridge_id);
    require(restored_captured_bridge != nullptr,
            "restore-sync delivery load should keep the captured delivery bridge");
    require(restored_captured_bridge->source_panel_id == restored_primary_panel->id,
            "captured delivery bridge should still source from the primary panel");
    require(restored_captured_bridge->target_object_id == restored_primary_panel->id,
            "captured delivery bridge should still target the primary panel");
    require(registry.contains(restored_captured_bridge->target_object_id),
            "captured delivery bridge target should remain registered after restore-sync");
    const auto baseline_bridges = workbench->bridges();
    require(baseline_bridges.size() == 1,
            "baseline should contain exactly one captured delivery bridge before inserting the broken bridge");
    const auto baseline_diagnostic = workbench->diagnose();
    const auto baseline_recovery = workbench->build_recovery_plan(baseline_diagnostic);
    print_recovery_bridge_trace("baseline_bridge", baseline_bridges, registry);
    print_recovery_plan_trace("baseline_recovery_action", baseline_recovery);
    require(baseline_diagnostic.healthy(),
            "baseline should stay healthy before inserting the explicit broken bridge");
    require(baseline_recovery.actions.empty(),
            "baseline recovery plan should be empty before inserting the explicit broken bridge");

    auto& api = ScriptAPI::instance();
    api.clear();
    api.register_builtins();
    const auto builtins = api.function_names().size();
    control_plane.register_script_api(api);
    const auto registered = api.function_names().size();
    require(registered >= builtins, "control-plane script registration should not remove functions");
    require(api.has("app.version"), "script api builtins should remain registered");
    require(api.has("workbench.run_recovery_cycle"),
            "script api should expose workbench recovery cycle");
    require(api.has("workbench.retry_task"),
            "script api should expose workbench task retry");
    require(api.has("workbench.dock_panel"),
            "script api should expose governed panel docking");
    require(api.has("workbench.float_panel"),
            "script api should expose governed panel floating");
    require(api.has("workbench.suspend_panel"),
            "script api should expose governed panel suspend-resume");
    require(api.has("workbench.focus_panel"),
            "script api should expose governed panel focus");
    require(api.has("workbench.capture_delivery_bundle"),
            "script api should expose delivery bundle capture");
    require(api.has("workbench.save_delivery_package"),
            "script api should expose delivery package saving");
    require(api.has("workbench.load_delivery_package"),
            "script api should expose delivery package loading");
    require(api.has("workbench.record_delivery_handoff"),
            "script api should expose delivery handoff recording");
    require(!api.generate_docs().empty(), "script api docs should not be empty");

    const auto snapshot_json = require_string(
        api.call("workbench.control_plane_snapshot", {}),
        "control_plane_snapshot");
    require_contains(snapshot_json,
                     "\"manifest_count\":1",
                     "control-plane snapshot should report one manifest");
    require_contains(snapshot_json,
                     "\"deployment_count\":1",
                     "control-plane snapshot should report one deployment");
    require_contains(snapshot_json,
                     std::string("\"deployment_id\":\"") +
                         snapshot.latest_deployment->deployment_id.to_string() + "\"",
                     "control-plane snapshot should expose the latest deployment id");
    require_contains(snapshot_json,
                     std::string("\"manifest_key\":\"") +
                         snapshot.latest_deployment->manifest_key + "\"",
                     "control-plane snapshot should expose the latest deployment manifest key");
    require_contains(snapshot_json,
                     std::string("\"revision_id\":\"") +
                         snapshot.latest_deployment->revision_id.to_string() + "\"",
                     "control-plane snapshot should expose the latest deployment revision id");
    require_contains(snapshot_json,
                     std::string("\"latest_revision\":{\"revision_id\":\"") +
                         snapshot.latest_revision->revision_id.to_string() +
                         "\",\"workflow_session_id\":\"" +
                         snapshot.latest_revision->workflow_session_id.to_string() +
                         "\",\"revision\":" +
                         std::to_string(snapshot.latest_revision->revision) +
                         ",\"created_at_ms\":" +
                         std::to_string(snapshot.latest_revision->created_at_ms) +
                         ",\"layout_revision\":" +
                         std::to_string(snapshot.latest_revision->layout_revision),
                     "control-plane snapshot should expose the latest revision identity and layout revision");

    {
        WorkbenchSurfaceDescriptor secondary_surface;
        secondary_surface.panel.panel_key = "secondary";
        secondary_surface.panel.title = "Secondary";
        secondary_surface.binding_key = "secondary.panel";
        secondary_surface.primary_path = "workbench/secondary.script.json";
        secondary_surface.recovery_path = "recovery/secondary.script.autosave";
        require_ok(control_plane.register_surface(secondary_surface),
                   "register script secondary surface failed");
        require(control_plane.session().binding_by_key("secondary.panel").has_value(),
                "script secondary binding should exist before layout mutations");

        const auto float_json = require_string(
            api.call("workbench.float_panel",
                     {std::string("secondary"),
                      96.0,
                      48.0,
                      720.0,
                      420.0,
                      std::string("script float secondary"),
                      std::string("script.float.secondary"),
                      std::string("automation"),
                      false,
                      std::string()}),
            "float_panel");
        require_contains(float_json,
                         "\"kind\":\"float\"",
                         "float_panel should report the float mutation kind");
        require_contains(float_json,
                         "\"workflow_key\":\"script.float.secondary\"",
                         "float_panel should preserve the requested workflow key");

        const auto* floated_secondary = workbench->panel_by_key("secondary");
        require(floated_secondary != nullptr, "secondary panel should exist after float");
        require(floated_secondary->lifecycle == WorkbenchPanelLifecycle::Floating,
                "float_panel should move the secondary panel into floating lifecycle");
        require(floated_secondary->bounds.x == 96.0f &&
                    floated_secondary->bounds.y == 48.0f &&
                    floated_secondary->bounds.w == 720.0f &&
                    floated_secondary->bounds.h == 420.0f,
                "float_panel should preserve the requested bounds");
        const WorkbenchRect floated_bounds = floated_secondary->bounds;

        auto invalid_dock = api.call("workbench.dock_panel",
                                     {std::string("secondary"),
                                      std::string("left"),
                                      std::string("secondary"),
                                      0.30,
                                      -1,
                                      std::string("script invalid dock secondary"),
                                      std::string("script.invalid_dock.secondary"),
                                      std::string("automation"),
                                      false,
                                      std::string()});
        require(!invalid_dock.ok(), "self-relative dock_panel should fail");
        require(invalid_dock.error().code() == StatusCode::InvalidArgument,
                "self-relative dock_panel should fail with invalid_argument");
        require_contains(invalid_dock.error().message(),
                         "panel cannot split relative to itself",
                         "self-relative dock_panel should preserve the core failure reason");

        const auto* rolled_back_secondary = workbench->panel_by_key("secondary");
        require(rolled_back_secondary != nullptr,
                "secondary panel should survive failed dock rollback");
        require(rolled_back_secondary->lifecycle == WorkbenchPanelLifecycle::Floating,
                "failed dock rollback should restore the floating lifecycle");
        require(rolled_back_secondary->bounds.x == floated_bounds.x &&
                    rolled_back_secondary->bounds.y == floated_bounds.y &&
                    rolled_back_secondary->bounds.w == floated_bounds.w &&
                    rolled_back_secondary->bounds.h == floated_bounds.h,
                "failed dock rollback should restore floating bounds");
        const auto invalid_dock_revision = control_plane.session().latest_revision();
        require(invalid_dock_revision.has_value(),
                "failed dock rollback should append a governance revision");
        require(invalid_dock_revision->workflow_key == "script.invalid_dock.secondary",
                "failed dock rollback should keep the rejected workflow key");
        require(invalid_dock_revision->rolled_back,
                "failed dock rollback should record a rolled_back revision");

        const auto dock_json = require_string(
            api.call("workbench.dock_panel",
                     {std::string("secondary"),
                      std::string("right"),
                      std::string("primary"),
                      0.35,
                      -1,
                      std::string("script dock secondary"),
                      std::string("script.dock.secondary"),
                      std::string("automation"),
                      false,
                      std::string()}),
            "dock_panel");
        require_contains(dock_json,
                         "\"kind\":\"dock\"",
                         "dock_panel should report the dock mutation kind");
        require_contains(dock_json,
                         "\"workflow_key\":\"script.dock.secondary\"",
                         "dock_panel should preserve the requested workflow key");

        const auto* docked_secondary = workbench->panel_by_key("secondary");
        const auto* primary_after_dock = workbench->panel_by_key("primary");
        require(docked_secondary != nullptr, "secondary panel should exist after dock");
        require(primary_after_dock != nullptr, "primary panel should exist after dock");
        require(docked_secondary->lifecycle == WorkbenchPanelLifecycle::Docked,
                "dock_panel should restore the secondary panel to docked lifecycle");
        require(!docked_secondary->dock_node_id.is_nil(),
                "dock_panel should attach the secondary panel to a dock node");
        require(docked_secondary->dock_node_id != primary_after_dock->dock_node_id,
                "right dock_panel should split the secondary panel into its own dock node");

        const auto focus_json = require_string(
            api.call("workbench.focus_panel",
                     {std::string("secondary"),
                      std::string("script focus secondary"),
                      std::string("script.focus.secondary"),
                      std::string("automation"),
                      false,
                      std::string()}),
            "focus_panel");
        require_contains(focus_json,
                         "\"kind\":\"focus\"",
                         "focus_panel should report the focus mutation kind");
        require_contains(focus_json,
                         "\"focused\":true",
                         "focus_panel should report the secondary panel as focused");
        require(workbench->panel_by_key("secondary")->focused,
                "focus_panel should focus the secondary panel");
        require(!workbench->panel_by_key("primary")->focused,
                "focus_panel should clear focus from the primary panel");

        const auto suspend_json = require_string(
            api.call("workbench.suspend_panel",
                     {std::string("secondary"),
                      true,
                      std::string("script suspend secondary"),
                      std::string("script.suspend.secondary"),
                      std::string("automation"),
                      false,
                      std::string()}),
            "suspend_panel");
        require_contains(suspend_json,
                         "\"kind\":\"suspend\"",
                         "suspend_panel should report the suspend mutation kind");
        const auto* suspended_secondary = workbench->panel_by_key("secondary");
        require(suspended_secondary != nullptr, "secondary panel should exist after suspend");
        require(suspended_secondary->lifecycle == WorkbenchPanelLifecycle::Suspended,
                "suspend_panel should move the secondary panel into suspended lifecycle");
        require(!suspended_secondary->visible,
                "suspend_panel should hide the suspended panel");

        const auto resume_json = require_string(
            api.call("workbench.suspend_panel",
                     {std::string("secondary"),
                      false,
                      std::string("script resume secondary"),
                      std::string("script.resume.secondary"),
                      std::string("automation"),
                      false,
                      std::string()}),
            "resume_panel");
        require_contains(resume_json,
                         "\"kind\":\"resume\"",
                         "resume_panel should report the resume mutation kind");
        const auto* resumed_secondary = workbench->panel_by_key("secondary");
        require(resumed_secondary != nullptr, "secondary panel should exist after resume");
        require(resumed_secondary->lifecycle == WorkbenchPanelLifecycle::Docked,
                "resume_panel should restore the secondary panel to docked lifecycle");
        require(resumed_secondary->visible,
                "resume_panel should make the secondary panel visible again");

        require_ok(control_plane.unregister_surface_by_key("secondary"),
                   "cleanup script secondary surface");
        require(!control_plane.session().binding_by_key("secondary.panel").has_value(),
                "cleanup should remove the script secondary binding");
        require(workbench->panel_by_key("secondary") == nullptr,
                "cleanup should remove the script secondary panel");
        require(control_plane.snapshot().binding_count == 1,
                "cleanup should restore the script binding count baseline");
    }

    const auto captured_delivery_bundle_json = require_string(
        api.call("workbench.capture_delivery_bundle",
                 {std::string("Script Capture Bundle"), true, true, true, true}),
        "capture_delivery_bundle");
    require_contains(captured_delivery_bundle_json,
                     "\"label\":\"Script Capture Bundle\"",
                     "captured delivery bundle should keep the requested label");
    require_contains(captured_delivery_bundle_json,
                     "\"binding_key\":\"primary.panel\"",
                     "captured delivery bundle should include the primary binding");

    const auto script_handoff_summary_before_save = control_plane.collaboration().summary();
    const auto script_delivery_path = temp_root / "script_delivery_bundle.hwbundle";
    const auto script_saved_path = require_string(
        api.call("workbench.save_delivery_package",
                 {std::string("Script Save Bundle"),
                  script_delivery_path.string(),
                  true,
                  true,
                  true,
                  true}),
        "save_delivery_package");
    require(fs::path(script_saved_path).lexically_normal() ==
                script_delivery_path.lexically_normal(),
            "save_delivery_package should return the explicit saved path after normalization");

    const auto script_handoff_summary_before_load = control_plane.collaboration().summary();
    require(script_handoff_summary_before_load.thread_count ==
                script_handoff_summary_before_save.thread_count + 1,
            "script save should append one collaboration handoff thread");
    require(script_handoff_summary_before_load.pending_review_count ==
                script_handoff_summary_before_save.pending_review_count + 1,
            "script save should add one pending review thread");
    require(script_handoff_summary_before_load.entry_count ==
                script_handoff_summary_before_save.entry_count + 1,
            "script save should append one handoff entry");

    const auto* script_auto_handoff_thread =
        find_thread_by_delivery_path(control_plane.collaboration().snapshot(), script_saved_path);
    require(script_auto_handoff_thread != nullptr,
            "script save should register the saved delivery handoff thread");
    require(!script_auto_handoff_thread->bundle_label.empty(),
            "script save handoff should keep a non-empty bundle label");

    const auto loaded_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {script_saved_path, true, false}),
        "load_delivery_package");
    auto loaded_delivery_bundle =
        require_ok(deserialize_workbench_delivery_bundle(*workbench, loaded_delivery_bundle_json),
                   "deserialize script loaded delivery bundle");
    require(loaded_delivery_bundle.label == "Script Save Bundle",
            "loaded delivery bundle should keep the saved bundle label");
    require(loaded_delivery_bundle.collaboration.has_value(),
            "loaded delivery bundle should keep the collaboration snapshot");
    require(find_thread_by_delivery_path(loaded_delivery_bundle.collaboration.value(),
                                         script_saved_path) != nullptr,
            "loaded delivery bundle should surface the saved delivery handoff thread");

    const auto script_handoff_summary_after_load = control_plane.collaboration().summary();
    require(script_handoff_summary_after_load.thread_count ==
                script_handoff_summary_before_load.thread_count,
            "script load should not duplicate the auto handoff thread");
    require(script_handoff_summary_after_load.entry_count ==
                script_handoff_summary_before_load.entry_count,
            "script load should not duplicate the auto handoff entry");
    require(control_plane.session().binding_by_key("primary.panel").has_value(),
            "script load should keep the primary binding in the restored workspace");

    const auto panels = workbench->panels();
    require(!panels.empty(), "deployed manifest should create at least one panel");

    WorkbenchBridgeState broken_bridge;
    broken_bridge.source_panel_id = panels.front().id;
    broken_bridge.target_object_id = StableId::generate();
    broken_bridge.endpoint = "smoke.bridge";
    const StableId bridge_id =
        require_ok(workbench->upsert_bridge(broken_bridge), "upsert smoke bridge failed");
    require(workbench->bridges().size() == 2,
            "inserting the broken bridge should add exactly one bridge to the healthy baseline");
    const auto diagnostic_before_recovery = workbench->diagnose();
    const auto recovery_before_recovery = workbench->build_recovery_plan(diagnostic_before_recovery);
    print_recovery_bridge_trace("recovery_bridge", workbench->bridges(), registry);
    print_recovery_plan_trace("recovery_preflight_action", recovery_before_recovery);
    require(!diagnostic_before_recovery.healthy(),
            "explicit broken bridge should make the workbench unhealthy before recovery");
    require_single_drop_broken_bridge_action(
        recovery_before_recovery,
        bridge_id,
        "recovery preflight should target only the explicitly inserted broken bridge");

    const auto recovery_json = require_string(
        api.call("workbench.run_recovery_cycle",
                 {true, std::string("script_smoke_recovery"), std::string()}),
        "run_recovery_cycle");
    std::cout << "recovery_json=" << recovery_json << std::endl;
    std::cout << "broken_bridge_removed="
              << (workbench->bridge(bridge_id) == nullptr ? "true" : "false") << std::endl;
    require_contains(recovery_json,
                     "\"apply_requested\":true",
                     "recovery cycle should report apply request");
    require_contains(recovery_json,
                     "\"recovery_applied\":true",
                     "recovery cycle should apply broken-bridge recovery");
    require_contains(recovery_json,
                     "\"action_count\":1",
                     "recovery cycle should expose one recovery action");
    require_contains(recovery_json,
                     "\"subject_id\":\"" + bridge_id.to_string() + "\"",
                     "recovery cycle should target the explicitly inserted broken bridge");
    require_contains(recovery_json,
                     "\"kind\":\"drop_broken_bridge\"",
                     "recovery cycle should expose broken bridge removal");
    require(workbench->bridge(bridge_id) == nullptr,
            "recovery cycle should remove the broken bridge");
    require(workbench->bridge(captured_bridge_id) != nullptr,
            "recovery cycle should keep the captured delivery bridge");

    const auto thread_id = require_string(
        api.call("workbench.open_collaboration_thread",
                 {
                     std::string("smoke.review"),
                     std::string("Smoke Review"),
                     std::string("smoke"),
                     std::string("smoke.layout"),
                     std::string("Smoke Bundle"),
                     std::string("smoke,qa"),
                     std::string("lead"),
                     std::string("smoke,review")
                 }),
        "open_collaboration_thread");
    require(!thread_id.empty(), "collaboration thread id should not be empty");

    const auto comment_id = require_string(
        api.call("workbench.add_collaboration_comment",
                 {
                     std::string("smoke.review"),
                     std::string("qa"),
                     std::string("Smoke validation passed"),
                     std::string("Control plane and script bridge are wired"),
                     std::string("lead"),
                     std::string("qa,smoke")
                 }),
        "add_collaboration_comment");
    require(!comment_id.empty(), "comment id should not be empty");

    const auto automation_id = require_string(
        api.call("workbench.post_automation_update",
                 {
                     std::string("smoke.review"),
                     std::string("automation.bot"),
                     std::string("Smoke automation complete"),
                     std::string("No failed workbench tasks detected"),
                     std::string("lead"),
                     std::string("automation,smoke")
                 }),
        "post_automation_update");
    require(!automation_id.empty(), "automation entry id should not be empty");

    const bool approved = require_bool(
        api.call("workbench.record_review_decision",
                 {
                     std::string("smoke.review"),
                     std::string("lead"),
                     std::string("approved"),
                     std::string("Approved"),
                     std::string("Ready for handoff")
                 }),
        "record_review_decision");
    require(approved, "review decision should return true");

    const auto threads_json = require_string(
        api.call("workbench.list_collaboration_threads", {}),
        "list_collaboration_threads");
    require_contains(threads_json,
                     "\"thread_key\":\"smoke.review\"",
                     "thread list should contain the smoke thread");
    require_contains(threads_json,
                     "\"review_state\":\"approved\"",
                     "thread list should show approved review state");

    const auto entries_json = require_string(
        api.call("workbench.list_collaboration_entries",
                 {std::string("smoke.review")}),
        "list_collaboration_entries");
    require_contains(entries_json,
                     "\"kind\":\"comment\"",
                     "entries should include a comment");
    require_contains(entries_json,
                     "\"kind\":\"automation\"",
                     "entries should include an automation entry");
    require_contains(entries_json,
                     "\"kind\":\"review_decision\"",
                     "entries should include a review decision entry");

    const auto collaboration_json = require_string(
        api.call("workbench.collaboration_snapshot", {}),
        "collaboration_snapshot");
    require_contains(collaboration_json,
                     "\"thread_key\":\"smoke.review\"",
                     "collaboration snapshot should contain the smoke thread");

    const auto handoff_thread_id = require_string(
        api.call("workbench.record_delivery_handoff",
                 {
                     std::string("smoke.layout"),
                     std::string("Restore Sync Bundle"),
                     restore_sync_saved_path,
                     std::string("handoff.bot"),
                     std::string("smoke,qa"),
                     std::string("lead"),
                     std::string("lead"),
                     std::string("handoff,delivery"),
                     std::string("Restore-sync delivery is ready"),
                     std::string("Saved bundle is ready for review")
                 }),
        "record_delivery_handoff");
    require(!handoff_thread_id.empty(), "delivery handoff thread id should not be empty");

    const StableId handoff_thread_stable_id =
        require_ok(StableId::parse(handoff_thread_id, "workbench_control_plane_script_api_smoke"),
                   "parse delivery handoff thread id");
    const auto handoff_thread = control_plane.collaboration().thread(handoff_thread_stable_id);
    require(handoff_thread.has_value(), "handoff collaboration thread should exist after handoff");
    require(handoff_thread->manifest_key == "smoke.layout",
            "handoff thread should link to the smoke manifest");
    require(handoff_thread->bundle_label == "Restore Sync Bundle",
            "handoff thread should keep the bundle label");
    require(handoff_thread->delivery_path == restore_sync_saved_path,
            "handoff thread should keep the saved bundle path");
    require(handoff_thread->review_state == WorkbenchReviewState::Pending,
            "handoff thread should open in pending review state");

    const auto threads_after_handoff_json = require_string(
        api.call("workbench.list_collaboration_threads", {}),
        "list_collaboration_threads after handoff");
    require_contains(threads_after_handoff_json,
                     "\"bundle_label\":\"Restore Sync Bundle\"",
                     "thread list should contain the handoff bundle label");
    require_contains(threads_after_handoff_json,
                     "\"review_state\":\"pending\"",
                     "thread list should contain the handoff pending review state");
    require_contains(threads_after_handoff_json,
                     "\"delivery_path\":" + json_string_literal(restore_sync_saved_path),
                     "thread list should contain the saved delivery path");

    const auto handoff_entries_json = require_string(
        api.call("workbench.list_collaboration_entries",
                 {handoff_thread->thread_key}),
        "list_collaboration_entries for handoff");
    require_contains(handoff_entries_json,
                     "\"kind\":\"handoff\"",
                     "handoff thread entries should include a handoff record");
    require_contains(handoff_entries_json,
                     "\"delivery_path\":" + json_string_literal(restore_sync_saved_path),
                     "handoff entry should keep the saved delivery path");
    require_contains(handoff_entries_json,
                     "\"summary\":\"Restore-sync delivery is ready\"",
                     "handoff entry should keep the submitted summary");

    auto pending_manifest = make_manifest({2, 1, 0});
    pending_manifest.manifest_key = "smoke.pending.layout";
    pending_manifest.display_name = "Pending Layout";
    pending_manifest.surfaces.front().panel.panel_key = "pending_primary";
    pending_manifest.surfaces.front().panel.title = "Pending Primary";
    pending_manifest.surfaces.front().binding_key = "pending.primary.panel";
    pending_manifest.surfaces.front().primary_path = "workbench/pending_primary.json";
    const StableId pending_manifest_id =
        require_ok(control_plane.upsert_manifest(pending_manifest),
                   "pending manifest upsert failed");
    const auto pending_latest_revision = control_plane.snapshot().latest_revision;
    require(pending_latest_revision.has_value(),
            "latest revision should exist before opening undeployed collaboration threads");

    const auto pending_thread_id = require_string(
        api.call("workbench.open_collaboration_thread",
                 {
                     std::string("smoke.pending.review"),
                     std::string("Pending Review"),
                     std::string("smoke"),
                     std::string("smoke.pending.layout"),
                     std::string("Pending Bundle"),
                     std::string("smoke,qa"),
                     std::string("lead"),
                     std::string("pending,review")
                 }),
        "open_collaboration_thread for undeployed manifest");
    require(!pending_thread_id.empty(),
            "undeployed manifest collaboration thread id should not be empty");
    const StableId pending_thread_stable_id =
        require_ok(StableId::parse(pending_thread_id, "workbench_control_plane_script_api_smoke"),
                   "parse undeployed manifest thread id");
    const auto pending_thread = control_plane.collaboration().thread(pending_thread_stable_id);
    require(pending_thread.has_value(),
            "undeployed manifest collaboration thread should exist");
    require(pending_thread->manifest_id == pending_manifest_id,
            "undeployed manifest collaboration thread should bind the manifest id");
    require(pending_thread->deployment_id.is_nil(),
            "undeployed manifest collaboration thread should not invent a deployment id");
    require(pending_thread->revision_id == pending_latest_revision->revision_id,
            "undeployed manifest collaboration thread should inherit the latest revision id");

    const auto pending_threads_json = require_string(
        api.call("workbench.list_collaboration_threads", {}),
        "list_collaboration_threads after undeployed manifest thread");
    require_contains(pending_threads_json,
                     "\"thread_key\":\"smoke.pending.review\"",
                     "thread list should contain the undeployed manifest review thread");
    require_contains(pending_threads_json,
                     std::string("\"revision_id\":\"") +
                         pending_latest_revision->revision_id.to_string() + "\"",
                     "thread list should expose the inherited latest revision id");

    const auto pending_delivery_path =
        (temp_root / "pending_manifest_handoff.hwbundle").string();
    const auto pending_handoff_id = require_string(
        api.call("workbench.record_delivery_handoff",
                 {
                     std::string("smoke.pending.layout"),
                     std::string("Pending Manifest Bundle"),
                     pending_delivery_path,
                     std::string("handoff.bot"),
                     std::string("smoke,qa"),
                     std::string("lead"),
                     std::string("lead"),
                     std::string("handoff,pending"),
                     std::string("Pending manifest delivery is ready"),
                     std::string("Awaiting first deployment")
                 }),
        "record_delivery_handoff for undeployed manifest");
    require(!pending_handoff_id.empty(),
            "undeployed manifest handoff thread id should not be empty");
    const StableId pending_handoff_stable_id =
        require_ok(StableId::parse(pending_handoff_id, "workbench_control_plane_script_api_smoke"),
                   "parse undeployed manifest handoff thread id");
    const auto pending_handoff_thread = control_plane.collaboration().thread(pending_handoff_stable_id);
    require(pending_handoff_thread.has_value(),
            "undeployed manifest handoff thread should exist");
    require(pending_handoff_thread->manifest_id == pending_manifest_id,
            "undeployed manifest handoff thread should bind the manifest id");
    require(pending_handoff_thread->deployment_id.is_nil(),
            "undeployed manifest handoff thread should not invent a deployment id");
    require(pending_handoff_thread->revision_id == pending_latest_revision->revision_id,
            "undeployed manifest handoff thread should inherit the latest revision id");
    require_entry_refs(control_plane.collaboration().snapshot(),
                       pending_handoff_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Handoff,
                       pending_manifest_id,
                       StableId{},
                       pending_latest_revision->revision_id,
                       "undeployed manifest handoff");

    const auto review_apply_path = temp_root / "review_apply_bundle.hwbundle";
    const auto review_apply_saved_path = require_string(
        api.call("workbench.save_delivery_package",
                 {std::string("Review Apply Bundle"),
                  review_apply_path.string(),
                  true,
                  true,
                  true,
                  true}),
        "save review apply delivery package");
    require(fs::path(review_apply_saved_path).lexically_normal() ==
                review_apply_path.lexically_normal(),
            "review apply delivery package should return the explicit saved path after normalization");

    media::ExchangePackage review_apply_package;
    auto review_apply_load_status = review_apply_package.load(review_apply_saved_path);
    if (!review_apply_load_status.ok()) {
        fail("load review apply delivery package: " +
             review_apply_load_status.error().to_string());
    }
    auto saved_review_apply_bundle =
        require_ok(load_workbench_delivery_package(*workbench, review_apply_package),
                   "deserialize review apply delivery package");
    require(saved_review_apply_bundle.label == "Review Apply Bundle",
            "review apply delivery bundle should keep the saved bundle label");
    require(saved_review_apply_bundle.collaboration.has_value(),
            "review apply delivery bundle should preserve the collaboration snapshot");
    const auto* saved_review_thread =
        find_thread_by_key(saved_review_apply_bundle.collaboration.value(), "smoke.review");
    require(saved_review_thread != nullptr,
            "review apply delivery bundle should preserve the saved smoke review thread");
    const auto* saved_review_comment =
        find_thread_entry(saved_review_apply_bundle.collaboration.value(),
                          saved_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Comment);
    require(saved_review_comment != nullptr,
            "review apply delivery bundle should preserve the saved smoke review comment");
    const auto* saved_review_automation =
        find_thread_entry(saved_review_apply_bundle.collaboration.value(),
                          saved_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Automation);
    require(saved_review_automation != nullptr,
            "review apply delivery bundle should preserve the saved smoke review automation entry");
    const auto* saved_review_decision =
        find_thread_entry(saved_review_apply_bundle.collaboration.value(),
                          saved_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::ReviewDecision);
    require(saved_review_decision != nullptr,
            "review apply delivery bundle should preserve the saved smoke review decision entry");
    const auto* saved_review_apply_handoff_thread =
        find_thread_by_delivery_path(saved_review_apply_bundle.collaboration.value(),
                                     review_apply_saved_path);
    require(saved_review_apply_handoff_thread != nullptr,
            "review apply delivery bundle should preserve the saved delivery handoff thread");
    const auto* saved_review_apply_handoff_entry =
        find_thread_entry(saved_review_apply_bundle.collaboration.value(),
                          saved_review_apply_handoff_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Handoff);
    require(saved_review_apply_handoff_entry != nullptr,
            "review apply delivery bundle should preserve the saved delivery handoff entry");

    auto manifestless_apply_bundle = captured_bundle_for_workspace_rejection;
    manifestless_apply_bundle.label = "Manifestless Apply Bundle";
    manifestless_apply_bundle.manifest.reset();
    manifestless_apply_bundle.deployment.reset();
    const auto manifestless_apply_path = temp_root / "manifestless_apply_bundle.hwbundle";
    const auto manifestless_apply_saved_path =
        require_ok(control_plane.save_delivery_package(manifestless_apply_bundle,
                                                       manifestless_apply_path.string()),
                   "save manifestless apply delivery bundle failed");

    registry.clear();

    auto rejected_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane rejected_control_plane(rejected_workbench);
    InMemoryMetadataStore rejected_metadata_store;
    rejected_control_plane.attach_registry(&registry);
    rejected_control_plane.attach_metadata_store(&rejected_metadata_store);

    api.clear();
    api.register_builtins();
    rejected_control_plane.register_script_api(api);

    const auto rejected_snapshot_before_load = rejected_control_plane.snapshot();
    auto manifestless_apply_load = api.call("workbench.load_delivery_package",
                                            {manifestless_apply_saved_path, false, true});
    require(!manifestless_apply_load.ok(),
            "apply-manifest delivery load without manifest should fail");
    require(manifestless_apply_load.error().code() == StatusCode::FailedPrecondition,
            "apply-manifest delivery load without manifest should fail with failed_precondition");
    require_contains(manifestless_apply_load.error().message(),
                     "delivery bundle does not include a manifest",
                     "apply-manifest delivery load without manifest should explain the rejection");

    const auto rejected_snapshot = rejected_control_plane.snapshot();
    require(rejected_snapshot.manifest_count == rejected_snapshot_before_load.manifest_count,
            "missing-manifest apply rejection should not import manifests");
    require(rejected_snapshot.deployment_count == rejected_snapshot_before_load.deployment_count,
            "missing-manifest apply rejection should not import deployments");
    require(rejected_snapshot.binding_count == rejected_snapshot_before_load.binding_count,
            "missing-manifest apply rejection should not create bindings");
    require(rejected_snapshot.revision_count == rejected_snapshot_before_load.revision_count,
            "missing-manifest apply rejection should not import revisions");
    require(rejected_snapshot.collaboration_thread_count ==
                rejected_snapshot_before_load.collaboration_thread_count,
            "missing-manifest apply rejection should not import collaboration threads");
    require(rejected_snapshot.collaboration_entry_count ==
                rejected_snapshot_before_load.collaboration_entry_count,
            "missing-manifest apply rejection should not import collaboration entries");
    require(!rejected_control_plane.manifest_by_key("smoke.layout").has_value(),
            "missing-manifest apply rejection should keep the manifest catalog empty");
    require(!rejected_control_plane.manifest_controller().latest_deployment().has_value(),
            "missing-manifest apply rejection should keep deployments empty");
    require(!rejected_control_plane.session().binding_by_key("primary.panel").has_value(),
            "missing-manifest apply rejection should not restore the primary binding");
    require(rejected_workbench->panel_by_key("primary") == nullptr,
            "missing-manifest apply rejection should not create the primary panel");

    registry.clear();

    auto applied_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane applied_control_plane(applied_workbench);
    InMemoryMetadataStore applied_metadata_store;
    applied_control_plane.attach_registry(&registry);
    applied_control_plane.attach_metadata_store(&applied_metadata_store);

    api.clear();
    api.register_builtins();
    applied_control_plane.register_script_api(api);

    const auto applied_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, true}),
        "load_delivery_package apply_manifest");
    auto applied_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*applied_workbench, applied_delivery_bundle_json),
        "deserialize apply-manifest delivery bundle");
    require(applied_delivery_bundle.manifest.has_value(),
            "apply-manifest delivery load should preserve the saved manifest");
    require(applied_delivery_bundle.deployment.has_value(),
            "apply-manifest delivery load should materialize a deployment on a fresh control plane");
    require(applied_delivery_bundle.deployment->manifest_key == "smoke.layout",
            "apply-manifest delivery load should deploy the saved manifest key");
    require(applied_control_plane.manifest_by_key("smoke.layout").has_value(),
            "apply-manifest delivery load should import the saved manifest into the catalog");
    require(applied_control_plane.manifest_controller().latest_deployment().has_value(),
            "apply-manifest delivery load should record a latest deployment");
    const auto applied_manifest = applied_control_plane.manifest_by_key("smoke.layout");
    require(applied_manifest.has_value(),
            "apply-manifest delivery load should expose the imported manifest");
    const auto applied_deployment = applied_control_plane.manifest_controller().latest_deployment();
    require(applied_deployment.has_value(),
            "apply-manifest delivery load should expose the recreated deployment");
    require(applied_control_plane.session().binding_by_key("primary.panel").has_value(),
            "apply-manifest delivery load should recreate the manifest binding");
    require(applied_workbench->panel_by_key("primary") != nullptr,
            "apply-manifest delivery load should recreate the manifest panel");
    require(require_metadata_i64(applied_metadata_store,
                                 applied_workbench->id(),
                                 "ui.workbench.session.binding_count",
                                 "apply-manifest binding count metadata") == 1,
            "apply-manifest delivery load should mirror the recreated binding count to metadata");
    require(applied_delivery_bundle.collaboration.has_value(),
            "apply-manifest delivery load should preserve collaboration state from the package");
    const auto* applied_review_thread =
        find_thread_by_key(applied_delivery_bundle.collaboration.value(), "smoke.review");
    require(applied_review_thread != nullptr,
            "apply-manifest delivery load should keep the saved smoke review thread");
    require(applied_review_thread->manifest_id == applied_manifest->manifest_id,
            "apply-manifest delivery load should rebind review thread manifest_id to the imported manifest");
    require(applied_review_thread->deployment_id == applied_deployment->deployment_id,
            "apply-manifest delivery load should rebind review thread deployment_id to the recreated deployment");
    require(applied_review_thread->revision_id == applied_deployment->revision_id,
            "apply-manifest delivery load should rebind review thread revision_id to the recreated deployment revision");
    require(applied_review_thread->deployment_id != saved_review_thread->deployment_id,
            "apply-manifest delivery load should not keep the saved deployment_id on the imported review thread");
    const auto* applied_review_comment =
        find_thread_entry(applied_delivery_bundle.collaboration.value(),
                          applied_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Comment);
    require(applied_review_comment != nullptr,
            "apply-manifest delivery load should keep the saved smoke review comment");
    require(applied_review_comment->manifest_id == applied_manifest->manifest_id,
            "apply-manifest delivery load should rebind review comment manifest_id to the imported manifest");
    require(applied_review_comment->deployment_id == applied_deployment->deployment_id,
            "apply-manifest delivery load should rebind review comment deployment_id to the recreated deployment");
    require(applied_review_comment->revision_id == applied_deployment->revision_id,
            "apply-manifest delivery load should rebind review comment revision_id to the recreated deployment revision");
    require(applied_review_comment->deployment_id != saved_review_comment->deployment_id,
            "apply-manifest delivery load should not keep the saved deployment_id on the imported review comment");
    const auto* applied_review_automation =
        find_thread_entry(applied_delivery_bundle.collaboration.value(),
                          applied_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Automation);
    require(applied_review_automation != nullptr,
            "apply-manifest delivery load should keep the saved smoke review automation entry");
    require(applied_review_automation->manifest_id == applied_manifest->manifest_id,
            "apply-manifest delivery load should rebind review automation manifest_id to the imported manifest");
    require(applied_review_automation->deployment_id == applied_deployment->deployment_id,
            "apply-manifest delivery load should rebind review automation deployment_id to the recreated deployment");
    require(applied_review_automation->revision_id == applied_deployment->revision_id,
            "apply-manifest delivery load should rebind review automation revision_id to the recreated deployment revision");
    require(applied_review_automation->deployment_id != saved_review_automation->deployment_id,
            "apply-manifest delivery load should not keep the saved deployment_id on the imported review automation entry");
    const auto* applied_review_decision =
        find_thread_entry(applied_delivery_bundle.collaboration.value(),
                          applied_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::ReviewDecision);
    require(applied_review_decision != nullptr,
            "apply-manifest delivery load should keep the saved smoke review decision entry");
    require(applied_review_decision->manifest_id == applied_manifest->manifest_id,
            "apply-manifest delivery load should rebind review decision manifest_id to the imported manifest");
    require(applied_review_decision->deployment_id == applied_deployment->deployment_id,
            "apply-manifest delivery load should rebind review decision deployment_id to the recreated deployment");
    require(applied_review_decision->revision_id == applied_deployment->revision_id,
            "apply-manifest delivery load should rebind review decision revision_id to the recreated deployment revision");
    require(applied_review_decision->deployment_id != saved_review_decision->deployment_id,
            "apply-manifest delivery load should not keep the saved deployment_id on the imported review decision entry");
    const auto* applied_script_handoff_thread =
        find_thread_by_delivery_path(applied_delivery_bundle.collaboration.value(),
                                     review_apply_saved_path);
    require(applied_script_handoff_thread != nullptr,
            "apply-manifest delivery load should import the saved delivery handoff thread");
    require(applied_script_handoff_thread->manifest_id == applied_manifest->manifest_id,
            "apply-manifest delivery load should rebind handoff thread manifest_id to the imported manifest");
    require(applied_script_handoff_thread->deployment_id == applied_deployment->deployment_id,
            "apply-manifest delivery load should rebind handoff thread deployment_id to the recreated deployment");
    require(applied_script_handoff_thread->revision_id == applied_deployment->revision_id,
            "apply-manifest delivery load should rebind handoff thread revision_id to the recreated deployment revision");
    require(applied_script_handoff_thread->deployment_id !=
                saved_review_apply_handoff_thread->deployment_id,
            "apply-manifest delivery load should not keep the saved deployment_id on the imported handoff thread");
    const auto* applied_script_handoff_entry =
        find_thread_entry(applied_delivery_bundle.collaboration.value(),
                          applied_script_handoff_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Handoff);
    require(applied_script_handoff_entry != nullptr,
            "apply-manifest delivery load should keep the saved delivery handoff entry");
    require(applied_script_handoff_entry->manifest_id == applied_manifest->manifest_id,
            "apply-manifest delivery load should rebind handoff entry manifest_id to the imported manifest");
    require(applied_script_handoff_entry->deployment_id == applied_deployment->deployment_id,
            "apply-manifest delivery load should rebind handoff entry deployment_id to the recreated deployment");
    require(applied_script_handoff_entry->revision_id == applied_deployment->revision_id,
            "apply-manifest delivery load should rebind handoff entry revision_id to the recreated deployment revision");
    const auto applied_snapshot = applied_control_plane.snapshot();
    require(applied_snapshot.manifest_count == 1,
            "apply-manifest delivery load should report one imported manifest");
    require(applied_snapshot.deployment_count == 1,
            "apply-manifest delivery load should report one deployment");
    require(applied_snapshot.binding_count == 1,
            "apply-manifest delivery load should report one recreated binding");
    const auto applied_live_collaboration = applied_control_plane.collaboration().snapshot();
    require(applied_live_collaboration.threads.size() ==
                applied_delivery_bundle.collaboration->threads.size(),
            "apply-manifest delivery load should import the remapped collaboration thread set into the live controller");
    require(applied_live_collaboration.entries.size() ==
                applied_delivery_bundle.collaboration->entries.size(),
            "apply-manifest delivery load should import the remapped collaboration entry set into the live controller");
    const auto* applied_live_review_thread =
        find_thread_by_key(applied_live_collaboration, "smoke.review");
    require(applied_live_review_thread != nullptr,
            "apply-manifest delivery load should expose the remapped smoke review thread in the live controller");
    require(applied_live_review_thread->manifest_id == applied_manifest->manifest_id,
            "apply-manifest delivery load should keep the live review thread bound to the imported manifest");
    require(applied_live_review_thread->deployment_id == applied_deployment->deployment_id,
            "apply-manifest delivery load should keep the live review thread bound to the recreated deployment");
    require(applied_live_review_thread->revision_id == applied_deployment->revision_id,
            "apply-manifest delivery load should keep the live review thread bound to the recreated deployment revision");
    require_entry_refs(applied_live_collaboration,
                       applied_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Comment,
                       applied_manifest->manifest_id,
                       applied_deployment->deployment_id,
                       applied_deployment->revision_id,
                       "apply-manifest delivery load");
    require_entry_refs(applied_live_collaboration,
                       applied_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       applied_manifest->manifest_id,
                       applied_deployment->deployment_id,
                       applied_deployment->revision_id,
                       "apply-manifest delivery load");
    require_entry_refs(applied_live_collaboration,
                       applied_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       applied_manifest->manifest_id,
                       applied_deployment->deployment_id,
                       applied_deployment->revision_id,
                       "apply-manifest delivery load");

    registry.clear();

    auto applied_restore_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane applied_restore_control_plane(applied_restore_workbench);
    InMemoryMetadataStore applied_restore_metadata_store;
    applied_restore_control_plane.attach_registry(&registry);
    applied_restore_control_plane.attach_metadata_store(&applied_restore_metadata_store);

    api.clear();
    api.register_builtins();
    applied_restore_control_plane.register_script_api(api);

    const auto applied_restore_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, true, true}),
        "load_delivery_package apply_manifest restore_snapshot");
    auto applied_restore_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*applied_restore_workbench,
                                              applied_restore_delivery_bundle_json),
        "deserialize apply-manifest restore delivery bundle");
    require(applied_restore_delivery_bundle.label == "Review Apply Bundle",
            "apply-manifest restore delivery load should keep the saved bundle label");
    require(applied_restore_delivery_bundle.manifest.has_value(),
            "apply-manifest restore delivery load should preserve the saved manifest");
    require(applied_restore_delivery_bundle.deployment.has_value(),
            "apply-manifest restore delivery load should materialize a deployment on a fresh control plane");
    require(applied_restore_control_plane.manifest_by_key("smoke.layout").has_value(),
            "apply-manifest restore delivery load should import the saved manifest into the catalog");
    require(applied_restore_control_plane.manifest_controller().latest_deployment().has_value(),
            "apply-manifest restore delivery load should record a latest deployment");
    const auto applied_restore_manifest =
        applied_restore_control_plane.manifest_by_key("smoke.layout");
    require(applied_restore_manifest.has_value(),
            "apply-manifest restore delivery load should expose the imported manifest");
    const auto applied_restore_deployment =
        applied_restore_control_plane.manifest_controller().latest_deployment();
    require(applied_restore_deployment.has_value(),
            "apply-manifest restore delivery load should expose the recreated deployment");
    require(applied_restore_control_plane.session().binding_by_key("primary.panel").has_value(),
            "apply-manifest restore delivery load should recreate the manifest binding");
    require(applied_restore_workbench->panel_by_key("primary") != nullptr,
            "apply-manifest restore delivery load should recreate the manifest panel");
    require(applied_restore_workbench->bridge(captured_bridge_id) != nullptr,
            "apply-manifest restore delivery load should restore the captured delivery bridge from snapshot");
    require(require_metadata_i64(applied_restore_metadata_store,
                                 applied_restore_workbench->id(),
                                 "ui.workbench.session.binding_count",
                                 "apply-manifest restore binding count metadata") == 1,
            "apply-manifest restore delivery load should mirror the recreated binding count to metadata");
    require(applied_restore_delivery_bundle.collaboration.has_value(),
            "apply-manifest restore delivery load should preserve collaboration state from the package");
    const auto* applied_restore_review_thread =
        find_thread_by_key(applied_restore_delivery_bundle.collaboration.value(), "smoke.review");
    require(applied_restore_review_thread != nullptr,
            "apply-manifest restore delivery load should keep the saved smoke review thread");
    require(applied_restore_review_thread->manifest_id ==
                applied_restore_manifest->manifest_id,
            "apply-manifest restore delivery load should rebind review thread manifest_id to the imported manifest");
    require(applied_restore_review_thread->deployment_id ==
                applied_restore_deployment->deployment_id,
            "apply-manifest restore delivery load should rebind review thread deployment_id to the recreated deployment");
    require(applied_restore_review_thread->revision_id ==
                applied_restore_deployment->revision_id,
            "apply-manifest restore delivery load should rebind review thread revision_id to the recreated deployment revision");
    require(applied_restore_review_thread->deployment_id !=
                saved_review_thread->deployment_id,
            "apply-manifest restore delivery load should not keep the saved deployment_id on the imported review thread");
    const auto* applied_restore_review_comment =
        find_thread_entry(applied_restore_delivery_bundle.collaboration.value(),
                          applied_restore_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Comment);
    require(applied_restore_review_comment != nullptr,
            "apply-manifest restore delivery load should keep the saved smoke review comment");
    require(applied_restore_review_comment->manifest_id ==
                applied_restore_manifest->manifest_id,
            "apply-manifest restore delivery load should rebind review comment manifest_id to the imported manifest");
    require(applied_restore_review_comment->deployment_id ==
                applied_restore_deployment->deployment_id,
            "apply-manifest restore delivery load should rebind review comment deployment_id to the recreated deployment");
    require(applied_restore_review_comment->revision_id ==
                applied_restore_deployment->revision_id,
            "apply-manifest restore delivery load should rebind review comment revision_id to the recreated deployment revision");
    require(applied_restore_review_comment->deployment_id !=
                saved_review_comment->deployment_id,
            "apply-manifest restore delivery load should not keep the saved deployment_id on the imported review comment");
    const auto* applied_restore_review_automation =
        find_thread_entry(applied_restore_delivery_bundle.collaboration.value(),
                          applied_restore_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Automation);
    require(applied_restore_review_automation != nullptr,
            "apply-manifest restore delivery load should keep the saved smoke review automation entry");
    require(applied_restore_review_automation->manifest_id ==
                applied_restore_manifest->manifest_id,
            "apply-manifest restore delivery load should rebind review automation manifest_id to the imported manifest");
    require(applied_restore_review_automation->deployment_id ==
                applied_restore_deployment->deployment_id,
            "apply-manifest restore delivery load should rebind review automation deployment_id to the recreated deployment");
    require(applied_restore_review_automation->revision_id ==
                applied_restore_deployment->revision_id,
            "apply-manifest restore delivery load should rebind review automation revision_id to the recreated deployment revision");
    require(applied_restore_review_automation->deployment_id !=
                saved_review_automation->deployment_id,
            "apply-manifest restore delivery load should not keep the saved deployment_id on the imported review automation entry");
    const auto* applied_restore_review_decision =
        find_thread_entry(applied_restore_delivery_bundle.collaboration.value(),
                          applied_restore_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::ReviewDecision);
    require(applied_restore_review_decision != nullptr,
            "apply-manifest restore delivery load should keep the saved smoke review decision entry");
    require(applied_restore_review_decision->manifest_id ==
                applied_restore_manifest->manifest_id,
            "apply-manifest restore delivery load should rebind review decision manifest_id to the imported manifest");
    require(applied_restore_review_decision->deployment_id ==
                applied_restore_deployment->deployment_id,
            "apply-manifest restore delivery load should rebind review decision deployment_id to the recreated deployment");
    require(applied_restore_review_decision->revision_id ==
                applied_restore_deployment->revision_id,
            "apply-manifest restore delivery load should rebind review decision revision_id to the recreated deployment revision");
    require(applied_restore_review_decision->deployment_id !=
                saved_review_decision->deployment_id,
            "apply-manifest restore delivery load should not keep the saved deployment_id on the imported review decision entry");
    const auto* applied_restore_script_handoff_thread =
        find_thread_by_delivery_path(applied_restore_delivery_bundle.collaboration.value(),
                                     review_apply_saved_path);
    require(applied_restore_script_handoff_thread != nullptr,
            "apply-manifest restore delivery load should import the saved delivery handoff thread");
    require(applied_restore_script_handoff_thread->manifest_id ==
                applied_restore_manifest->manifest_id,
            "apply-manifest restore delivery load should rebind handoff thread manifest_id to the imported manifest");
    require(applied_restore_script_handoff_thread->deployment_id ==
                applied_restore_deployment->deployment_id,
            "apply-manifest restore delivery load should rebind handoff thread deployment_id to the recreated deployment");
    require(applied_restore_script_handoff_thread->revision_id ==
                applied_restore_deployment->revision_id,
            "apply-manifest restore delivery load should rebind handoff thread revision_id to the recreated deployment revision");
    require(applied_restore_script_handoff_thread->deployment_id !=
                saved_review_apply_handoff_thread->deployment_id,
            "apply-manifest restore delivery load should not keep the saved deployment_id on the imported handoff thread");
    const auto* applied_restore_script_handoff_entry =
        find_thread_entry(applied_restore_delivery_bundle.collaboration.value(),
                          applied_restore_script_handoff_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Handoff);
    require(applied_restore_script_handoff_entry != nullptr,
            "apply-manifest restore delivery load should keep the saved delivery handoff entry");
    require(applied_restore_script_handoff_entry->manifest_id ==
                applied_restore_manifest->manifest_id,
            "apply-manifest restore delivery load should rebind handoff entry manifest_id to the imported manifest");
    require(applied_restore_script_handoff_entry->deployment_id ==
                applied_restore_deployment->deployment_id,
            "apply-manifest restore delivery load should rebind handoff entry deployment_id to the recreated deployment");
    require(applied_restore_script_handoff_entry->revision_id ==
                applied_restore_deployment->revision_id,
            "apply-manifest restore delivery load should rebind handoff entry revision_id to the recreated deployment revision");
    const auto applied_restore_snapshot = applied_restore_control_plane.snapshot();
    require(applied_restore_snapshot.manifest_count == 1,
            "apply-manifest restore delivery load should report one imported manifest");
    require(applied_restore_snapshot.deployment_count == 1,
            "apply-manifest restore delivery load should report one deployment");
    require(applied_restore_snapshot.binding_count == 1,
            "apply-manifest restore delivery load should report one recreated binding");
    const auto applied_restore_live_collaboration =
        applied_restore_control_plane.collaboration().snapshot();
    require(applied_restore_live_collaboration.threads.size() ==
                applied_restore_delivery_bundle.collaboration->threads.size(),
            "apply-manifest restore delivery load should import the remapped collaboration thread set into the live controller");
    require(applied_restore_live_collaboration.entries.size() ==
                applied_restore_delivery_bundle.collaboration->entries.size(),
            "apply-manifest restore delivery load should import the remapped collaboration entry set into the live controller");
    const auto* applied_restore_live_review_thread =
        find_thread_by_key(applied_restore_live_collaboration, "smoke.review");
    require(applied_restore_live_review_thread != nullptr,
            "apply-manifest restore delivery load should expose the remapped smoke review thread in the live controller");
    require(applied_restore_live_review_thread->manifest_id ==
                applied_restore_manifest->manifest_id,
            "apply-manifest restore delivery load should keep the live review thread bound to the imported manifest");
    require(applied_restore_live_review_thread->deployment_id ==
                applied_restore_deployment->deployment_id,
            "apply-manifest restore delivery load should keep the live review thread bound to the recreated deployment");
    require(applied_restore_live_review_thread->revision_id ==
                applied_restore_deployment->revision_id,
            "apply-manifest restore delivery load should keep the live review thread bound to the recreated deployment revision");
    require_entry_refs(applied_restore_live_collaboration,
                       applied_restore_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Comment,
                       applied_restore_manifest->manifest_id,
                       applied_restore_deployment->deployment_id,
                       applied_restore_deployment->revision_id,
                       "apply-manifest restore delivery load");
    require_entry_refs(applied_restore_live_collaboration,
                       applied_restore_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       applied_restore_manifest->manifest_id,
                       applied_restore_deployment->deployment_id,
                       applied_restore_deployment->revision_id,
                       "apply-manifest restore delivery load");
    require_entry_refs(applied_restore_live_collaboration,
                       applied_restore_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       applied_restore_manifest->manifest_id,
                       applied_restore_deployment->deployment_id,
                       applied_restore_deployment->revision_id,
                       "apply-manifest restore delivery load");

    registry.clear();

    auto imported_restore_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane imported_restore_control_plane(imported_restore_workbench);
    InMemoryMetadataStore imported_restore_metadata_store;
    imported_restore_control_plane.attach_registry(&registry);
    imported_restore_control_plane.attach_metadata_store(&imported_restore_metadata_store);

    api.clear();
    api.register_builtins();
    imported_restore_control_plane.register_script_api(api);

    const auto imported_restore_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, true, false}),
        "load_delivery_package import_deployment restore_snapshot");
    auto imported_restore_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*imported_restore_workbench,
                                             imported_restore_delivery_bundle_json),
        "deserialize import-deployment restore delivery bundle");
    require(imported_restore_delivery_bundle.label == "Review Apply Bundle",
            "import-deployment restore delivery load should keep the saved bundle label");
    require(imported_restore_delivery_bundle.manifest.has_value(),
            "import-deployment restore delivery load should preserve the saved manifest");
    require(imported_restore_delivery_bundle.deployment.has_value(),
            "import-deployment restore delivery load should preserve the saved deployment");
    require(imported_restore_control_plane.manifest_by_key("smoke.layout").has_value(),
            "import-deployment restore delivery load should import the saved manifest into the catalog");
    require(imported_restore_control_plane.manifest_controller().latest_deployment().has_value(),
            "import-deployment restore delivery load should import the saved deployment record");
    const auto imported_restore_manifest =
        imported_restore_control_plane.manifest_by_key("smoke.layout");
    require(imported_restore_manifest.has_value(),
            "import-deployment restore delivery load should expose the imported manifest");
    const auto imported_restore_deployment =
        imported_restore_control_plane.manifest_controller().latest_deployment();
    require(imported_restore_deployment.has_value(),
            "import-deployment restore delivery load should expose the imported deployment");
    require(imported_restore_manifest->manifest_id == saved_review_apply_bundle.manifest->manifest_id,
            "import-deployment restore delivery load should preserve the saved manifest id");
    require(imported_restore_deployment->deployment_id ==
                saved_review_apply_bundle.deployment->deployment_id,
            "import-deployment restore delivery load should preserve the saved deployment id");
    require(imported_restore_deployment->revision_id ==
                saved_review_apply_bundle.deployment->revision_id,
            "import-deployment restore delivery load should preserve the saved deployment revision id");
    require(imported_restore_control_plane.session().binding_by_key("primary.panel").has_value(),
            "import-deployment restore delivery load should recreate the manifest binding");
    require(imported_restore_workbench->panel_by_key("primary") != nullptr,
            "import-deployment restore delivery load should recreate the manifest panel");
    require(imported_restore_workbench->bridge(captured_bridge_id) != nullptr,
            "import-deployment restore delivery load should restore the captured delivery bridge from snapshot");
    require(require_metadata_i64(imported_restore_metadata_store,
                                 imported_restore_workbench->id(),
                                 "ui.workbench.session.binding_count",
                                 "import-deployment restore binding count metadata") == 1,
            "import-deployment restore delivery load should mirror the recreated binding count to metadata");
    require(imported_restore_delivery_bundle.collaboration.has_value(),
            "import-deployment restore delivery load should preserve collaboration state from the package");
    const auto* imported_restore_review_thread =
        find_thread_by_key(imported_restore_delivery_bundle.collaboration.value(), "smoke.review");
    require(imported_restore_review_thread != nullptr,
            "import-deployment restore delivery load should keep the saved smoke review thread");
    require(imported_restore_review_thread->manifest_id == saved_review_thread->manifest_id,
            "import-deployment restore delivery load should preserve the saved review thread manifest_id");
    require(imported_restore_review_thread->deployment_id == saved_review_thread->deployment_id,
            "import-deployment restore delivery load should preserve the saved review thread deployment_id");
    require(imported_restore_review_thread->revision_id == saved_review_thread->revision_id,
            "import-deployment restore delivery load should preserve the saved review thread revision_id");
    const auto* imported_restore_review_comment =
        find_thread_entry(imported_restore_delivery_bundle.collaboration.value(),
                          imported_restore_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Comment);
    require(imported_restore_review_comment != nullptr,
            "import-deployment restore delivery load should keep the saved smoke review comment");
    require(imported_restore_review_comment->deployment_id == saved_review_comment->deployment_id,
            "import-deployment restore delivery load should preserve the saved review comment deployment_id");
    const auto* imported_restore_review_automation =
        find_thread_entry(imported_restore_delivery_bundle.collaboration.value(),
                          imported_restore_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Automation);
    require(imported_restore_review_automation != nullptr,
            "import-deployment restore delivery load should keep the saved smoke review automation entry");
    require(imported_restore_review_automation->deployment_id ==
                saved_review_automation->deployment_id,
            "import-deployment restore delivery load should preserve the saved review automation deployment_id");
    const auto* imported_restore_review_decision =
        find_thread_entry(imported_restore_delivery_bundle.collaboration.value(),
                          imported_restore_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::ReviewDecision);
    require(imported_restore_review_decision != nullptr,
            "import-deployment restore delivery load should keep the saved smoke review decision entry");
    require(imported_restore_review_decision->deployment_id ==
                saved_review_decision->deployment_id,
            "import-deployment restore delivery load should preserve the saved review decision deployment_id");
    const auto* imported_restore_script_handoff_thread =
        find_thread_by_delivery_path(imported_restore_delivery_bundle.collaboration.value(),
                                     review_apply_saved_path);
    require(imported_restore_script_handoff_thread != nullptr,
            "import-deployment restore delivery load should import the saved delivery handoff thread");
    require(imported_restore_script_handoff_thread->manifest_id ==
                saved_review_apply_handoff_thread->manifest_id,
            "import-deployment restore delivery load should preserve the saved handoff thread manifest_id");
    require(imported_restore_script_handoff_thread->deployment_id ==
                saved_review_apply_handoff_thread->deployment_id,
            "import-deployment restore delivery load should preserve the saved handoff thread deployment_id");
    require(imported_restore_script_handoff_thread->revision_id ==
                saved_review_apply_handoff_thread->revision_id,
            "import-deployment restore delivery load should preserve the saved handoff thread revision_id");
    const auto* imported_restore_script_handoff_entry =
        find_thread_entry(imported_restore_delivery_bundle.collaboration.value(),
                          imported_restore_script_handoff_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Handoff);
    require(imported_restore_script_handoff_entry != nullptr,
            "import-deployment restore delivery load should keep the saved delivery handoff entry");
    require(imported_restore_script_handoff_entry->deployment_id ==
                saved_review_apply_handoff_entry->deployment_id,
            "import-deployment restore delivery load should preserve the saved handoff entry deployment_id");
    const auto imported_restore_snapshot = imported_restore_control_plane.snapshot();
    require(imported_restore_snapshot.manifest_count == 1,
            "import-deployment restore delivery load should report one imported manifest");
    require(imported_restore_snapshot.deployment_count == 1,
            "import-deployment restore delivery load should report one imported deployment");
    require(imported_restore_snapshot.binding_count == 1,
            "import-deployment restore delivery load should report one restored binding");
    require(imported_restore_snapshot.bridge_count == 1,
            "import-deployment restore delivery load should report one restored bridge");
    require(imported_restore_snapshot.collaboration_thread_count ==
                static_cast<i64>(imported_restore_delivery_bundle.collaboration->threads.size()),
            "import-deployment restore delivery load should report the imported collaboration thread count");
    require(imported_restore_snapshot.collaboration_entry_count ==
                static_cast<i64>(imported_restore_delivery_bundle.collaboration->entries.size()),
            "import-deployment restore delivery load should report the imported collaboration entry count");
    const auto imported_restore_live_collaboration =
        imported_restore_control_plane.collaboration().snapshot();
    require(imported_restore_live_collaboration.threads.size() ==
                imported_restore_delivery_bundle.collaboration->threads.size(),
            "import-deployment restore delivery load should import the saved collaboration thread set into the live controller");
    require(imported_restore_live_collaboration.entries.size() ==
                imported_restore_delivery_bundle.collaboration->entries.size(),
            "import-deployment restore delivery load should import the saved collaboration entry set into the live controller");
    const auto* imported_restore_live_review_thread =
        find_thread_by_key(imported_restore_live_collaboration, "smoke.review");
    require(imported_restore_live_review_thread != nullptr,
            "import-deployment restore delivery load should expose the saved smoke review thread in the live controller");
    require(imported_restore_live_review_thread->manifest_id == saved_review_thread->manifest_id,
            "import-deployment restore delivery load should keep the live review thread bound to the saved manifest");
    require(imported_restore_live_review_thread->deployment_id == saved_review_thread->deployment_id,
            "import-deployment restore delivery load should keep the live review thread bound to the saved deployment");
    require(imported_restore_live_review_thread->revision_id == saved_review_thread->revision_id,
            "import-deployment restore delivery load should keep the live review thread bound to the saved deployment revision");
    require_entry_refs(imported_restore_live_collaboration,
                       imported_restore_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Comment,
                       saved_review_comment->manifest_id,
                       saved_review_comment->deployment_id,
                       saved_review_comment->revision_id,
                       "import-deployment restore delivery load");
    require_entry_refs(imported_restore_live_collaboration,
                       imported_restore_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "import-deployment restore delivery load");
    require_entry_refs(imported_restore_live_collaboration,
                       imported_restore_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "import-deployment restore delivery load");

    registry.clear();

    auto imported_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane imported_control_plane(imported_workbench);
    InMemoryMetadataStore imported_metadata_store;
    imported_control_plane.attach_registry(&registry);
    imported_control_plane.attach_metadata_store(&imported_metadata_store);

    api.clear();
    api.register_builtins();
    imported_control_plane.register_script_api(api);

    const auto imported_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment");
    auto imported_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*imported_workbench, imported_delivery_bundle_json),
        "deserialize import-deployment delivery bundle");
    require(imported_delivery_bundle.label == "Review Apply Bundle",
            "import-deployment delivery load should keep the saved bundle label");
    require(imported_delivery_bundle.manifest.has_value(),
            "import-deployment delivery load should preserve the saved manifest");
    require(imported_delivery_bundle.deployment.has_value(),
            "import-deployment delivery load should preserve the saved deployment");
    require(imported_control_plane.manifest_by_key("smoke.layout").has_value(),
            "import-deployment delivery load should import the saved manifest into the catalog");
    require(imported_control_plane.manifest_controller().latest_deployment().has_value(),
            "import-deployment delivery load should import the saved deployment record");
    const auto imported_manifest = imported_control_plane.manifest_by_key("smoke.layout");
    require(imported_manifest.has_value(),
            "import-deployment delivery load should expose the imported manifest");
    const auto imported_deployment = imported_control_plane.manifest_controller().latest_deployment();
    require(imported_deployment.has_value(),
            "import-deployment delivery load should expose the imported deployment");
    require(imported_manifest->manifest_id == saved_review_apply_bundle.manifest->manifest_id,
            "import-deployment delivery load should preserve the saved manifest id");
    require(imported_deployment->deployment_id == saved_review_apply_bundle.deployment->deployment_id,
            "import-deployment delivery load should preserve the saved deployment id");
    require(imported_deployment->revision_id == saved_review_apply_bundle.deployment->revision_id,
            "import-deployment delivery load should preserve the saved deployment revision id");
    require(!imported_control_plane.session().binding_by_key("primary.panel").has_value(),
            "import-deployment delivery load should not recreate bindings without restore_snapshot or apply_manifest");
    require(imported_workbench->panel_by_key("primary") == nullptr,
            "import-deployment delivery load should not recreate the manifest panel without restore_snapshot or apply_manifest");
    require(imported_workbench->bridges().empty(),
            "import-deployment delivery load should not recreate workbench bridges without restore_snapshot");
    require(imported_delivery_bundle.collaboration.has_value(),
            "import-deployment delivery load should preserve collaboration state from the package");
    const auto* imported_review_thread =
        find_thread_by_key(imported_delivery_bundle.collaboration.value(), "smoke.review");
    require(imported_review_thread != nullptr,
            "import-deployment delivery load should keep the saved smoke review thread");
    require(imported_review_thread->manifest_id == saved_review_thread->manifest_id,
            "import-deployment delivery load should preserve the saved review thread manifest_id");
    require(imported_review_thread->deployment_id == saved_review_thread->deployment_id,
            "import-deployment delivery load should preserve the saved review thread deployment_id");
    require(imported_review_thread->revision_id == saved_review_thread->revision_id,
            "import-deployment delivery load should preserve the saved review thread revision_id");
    const auto* imported_review_comment =
        find_thread_entry(imported_delivery_bundle.collaboration.value(),
                          imported_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Comment);
    require(imported_review_comment != nullptr,
            "import-deployment delivery load should keep the saved smoke review comment");
    require(imported_review_comment->deployment_id == saved_review_comment->deployment_id,
            "import-deployment delivery load should preserve the saved review comment deployment_id");
    const auto* imported_review_automation =
        find_thread_entry(imported_delivery_bundle.collaboration.value(),
                          imported_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Automation);
    require(imported_review_automation != nullptr,
            "import-deployment delivery load should keep the saved smoke review automation entry");
    require(imported_review_automation->deployment_id == saved_review_automation->deployment_id,
            "import-deployment delivery load should preserve the saved review automation deployment_id");
    const auto* imported_review_decision =
        find_thread_entry(imported_delivery_bundle.collaboration.value(),
                          imported_review_thread->thread_id,
                          WorkbenchCollaborationEntryKind::ReviewDecision);
    require(imported_review_decision != nullptr,
            "import-deployment delivery load should keep the saved smoke review decision entry");
    require(imported_review_decision->deployment_id == saved_review_decision->deployment_id,
            "import-deployment delivery load should preserve the saved review decision deployment_id");
    const auto* imported_script_handoff_thread =
        find_thread_by_delivery_path(imported_delivery_bundle.collaboration.value(),
                                     review_apply_saved_path);
    require(imported_script_handoff_thread != nullptr,
            "import-deployment delivery load should import the saved delivery handoff thread");
    require(imported_script_handoff_thread->manifest_id ==
                saved_review_apply_handoff_thread->manifest_id,
            "import-deployment delivery load should preserve the saved handoff thread manifest_id");
    require(imported_script_handoff_thread->deployment_id ==
                saved_review_apply_handoff_thread->deployment_id,
            "import-deployment delivery load should preserve the saved handoff thread deployment_id");
    require(imported_script_handoff_thread->revision_id ==
                saved_review_apply_handoff_thread->revision_id,
            "import-deployment delivery load should preserve the saved handoff thread revision_id");
    const auto* imported_script_handoff_entry =
        find_thread_entry(imported_delivery_bundle.collaboration.value(),
                          imported_script_handoff_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Handoff);
    require(imported_script_handoff_entry != nullptr,
            "import-deployment delivery load should keep the saved delivery handoff entry");
    require(imported_script_handoff_entry->deployment_id ==
                saved_review_apply_handoff_entry->deployment_id,
            "import-deployment delivery load should preserve the saved handoff entry deployment_id");
    const auto imported_snapshot = imported_control_plane.snapshot();
    require(imported_snapshot.manifest_count == 1,
            "import-deployment delivery load should report one imported manifest");
    require(imported_snapshot.deployment_count == 1,
            "import-deployment delivery load should report one imported deployment");
    require(imported_snapshot.binding_count == 0,
            "import-deployment delivery load should not report recreated bindings");
    require(imported_snapshot.bridge_count == 0,
            "import-deployment delivery load should not report recreated bridges");
    require(imported_snapshot.collaboration_thread_count ==
                static_cast<i64>(imported_delivery_bundle.collaboration->threads.size()),
            "import-deployment delivery load should report the imported collaboration thread count");
    require(imported_snapshot.collaboration_entry_count ==
                static_cast<i64>(imported_delivery_bundle.collaboration->entries.size()),
            "import-deployment delivery load should report the imported collaboration entry count");
    const auto imported_live_collaboration = imported_control_plane.collaboration().snapshot();
    require(imported_live_collaboration.threads.size() ==
                imported_delivery_bundle.collaboration->threads.size(),
            "import-deployment delivery load should import the saved collaboration thread set into the live controller");
    require(imported_live_collaboration.entries.size() ==
                imported_delivery_bundle.collaboration->entries.size(),
            "import-deployment delivery load should import the saved collaboration entry set into the live controller");
    const auto* imported_live_review_thread =
        find_thread_by_key(imported_live_collaboration, "smoke.review");
    require(imported_live_review_thread != nullptr,
            "import-deployment delivery load should expose the saved smoke review thread in the live controller");
    require(imported_live_review_thread->manifest_id == saved_review_thread->manifest_id,
            "import-deployment delivery load should keep the live review thread bound to the saved manifest");
    require(imported_live_review_thread->deployment_id == saved_review_thread->deployment_id,
            "import-deployment delivery load should keep the live review thread bound to the saved deployment");
    require(imported_live_review_thread->revision_id == saved_review_thread->revision_id,
            "import-deployment delivery load should keep the live review thread bound to the saved deployment revision");
    require_entry_refs(imported_live_collaboration,
                       imported_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Comment,
                       saved_review_comment->manifest_id,
                       saved_review_comment->deployment_id,
                       saved_review_comment->revision_id,
                       "import-deployment delivery load");
    require_entry_refs(imported_live_collaboration,
                       imported_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "import-deployment delivery load");
    require_entry_refs(imported_live_collaboration,
                       imported_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "import-deployment delivery load");

    registry.clear();

    auto thread_id_identity_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane thread_id_identity_control_plane(thread_id_identity_workbench);
    InMemoryMetadataStore thread_id_identity_metadata_store;
    thread_id_identity_control_plane.attach_registry(&registry);
    thread_id_identity_control_plane.attach_metadata_store(&thread_id_identity_metadata_store);

    WorkbenchCollaborationThread thread_id_identity_local_thread = *saved_review_thread;
    thread_id_identity_local_thread.manifest_id = {};
    thread_id_identity_local_thread.deployment_id = {};
    thread_id_identity_local_thread.bundle_id = {};
    thread_id_identity_local_thread.revision_id = {};
    thread_id_identity_local_thread.delivery_path.clear();
    thread_id_identity_local_thread.title = "Thread Id Identity Local Smoke Review";
    thread_id_identity_local_thread.latest_summary = "Thread id identity local review stays merged";
    const auto thread_id_identity_local_thread_id = require_ok(
        thread_id_identity_control_plane.collaboration().open_thread(thread_id_identity_local_thread),
        "open thread-id-identity local review thread");
    require(thread_id_identity_local_thread_id == saved_review_thread->thread_id,
            "thread-id-identity setup should reuse the saved package thread id locally");
    require_ok(thread_id_identity_control_plane.collaboration().add_comment(
                   thread_id_identity_local_thread_id,
                   "local.qa",
                   "Thread id identity local review stays merged",
                   "Existing live review should merge with the package review when thread id matches"),
               "add thread-id-identity local review comment");
    const auto thread_id_identity_summary_before_load =
        thread_id_identity_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    thread_id_identity_control_plane.register_script_api(api);

    const auto thread_id_identity_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment thread-id-identity thread");
    auto thread_id_identity_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*thread_id_identity_workbench,
                                              thread_id_identity_delivery_bundle_json),
        "deserialize import-deployment delivery bundle thread-id-identity thread");
    require(thread_id_identity_delivery_bundle.collaboration.has_value(),
            "thread-id-identity import should preserve collaboration state from the package");
    const auto* thread_id_identity_bundle_review_thread =
        find_thread_by_key(thread_id_identity_delivery_bundle.collaboration.value(), "smoke.review");
    require(thread_id_identity_bundle_review_thread != nullptr,
            "thread-id-identity import should keep the package review thread under the original key");
    require(find_thread_by_key(thread_id_identity_delivery_bundle.collaboration.value(),
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "thread-id-identity import should not remap the package review thread to an imported suffix");

    const auto thread_id_identity_live_collaboration =
        thread_id_identity_control_plane.collaboration().snapshot();
    const auto* thread_id_identity_live_review_thread =
        find_thread_by_key(thread_id_identity_live_collaboration, "smoke.review");
    require(thread_id_identity_live_review_thread != nullptr,
            "thread-id-identity import should keep a live smoke.review thread");
    require(thread_id_identity_live_review_thread->thread_id == thread_id_identity_local_thread_id,
            "thread-id-identity import should merge onto the existing local review thread id");
    require(thread_id_identity_live_review_thread->manifest_id == saved_review_thread->manifest_id,
            "thread-id-identity import should restore the saved manifest_id onto the merged review thread");
    require(thread_id_identity_live_review_thread->deployment_id == saved_review_thread->deployment_id,
            "thread-id-identity import should restore the saved deployment_id onto the merged review thread");
    require(thread_id_identity_live_review_thread->revision_id == saved_review_thread->revision_id,
            "thread-id-identity import should restore the saved revision_id onto the merged review thread");
    require(find_thread_by_key(thread_id_identity_live_collaboration,
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "thread-id-identity import should not create a second imported-key review thread");
    const auto* thread_id_identity_local_comment =
        find_thread_entry_with_summary(thread_id_identity_live_collaboration,
                                       thread_id_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Thread id identity local review stays merged");
    require(thread_id_identity_local_comment != nullptr,
            "thread-id-identity import should preserve the pre-existing local review comment");
    const auto* thread_id_identity_imported_comment =
        find_thread_entry_with_summary(thread_id_identity_live_collaboration,
                                       thread_id_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       saved_review_comment->summary);
    require(thread_id_identity_imported_comment != nullptr,
            "thread-id-identity import should also keep the package review comment on the merged thread");
    require(thread_id_identity_imported_comment->manifest_id == saved_review_comment->manifest_id,
            "thread-id-identity import should preserve the package review comment manifest_id");
    require(thread_id_identity_imported_comment->deployment_id == saved_review_comment->deployment_id,
            "thread-id-identity import should preserve the package review comment deployment_id");
    require(thread_id_identity_imported_comment->revision_id == saved_review_comment->revision_id,
            "thread-id-identity import should preserve the package review comment revision_id");
    require_entry_refs(thread_id_identity_live_collaboration,
                       thread_id_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "thread-id-identity import");
    require_entry_refs(thread_id_identity_live_collaboration,
                       thread_id_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "thread-id-identity import");
    require(thread_id_identity_control_plane.collaboration().summary().thread_count ==
                thread_id_identity_summary_before_load.thread_count +
                    static_cast<i64>(thread_id_identity_delivery_bundle.collaboration->threads.size()) - 1,
            "thread-id-identity import should reuse the local review thread instead of adding a duplicate");
    require(thread_id_identity_control_plane.collaboration().summary().entry_count ==
                thread_id_identity_summary_before_load.entry_count +
                    static_cast<i64>(thread_id_identity_delivery_bundle.collaboration->entries.size()),
            "thread-id-identity import should append the package collaboration entries onto the local review thread");

    registry.clear();

    auto keyless_thread_id_identity_bundle = saved_review_apply_bundle;
    require(keyless_thread_id_identity_bundle.collaboration.has_value(),
            "keyless thread-id identity setup should keep collaboration state in the saved delivery bundle");
    WorkbenchCollaborationThread* keyless_thread_id_identity_saved_review_thread = nullptr;
    for (auto& thread : keyless_thread_id_identity_bundle.collaboration->threads) {
        if (thread.thread_id == saved_review_thread->thread_id) {
            keyless_thread_id_identity_saved_review_thread = &thread;
            break;
        }
    }
    require(keyless_thread_id_identity_saved_review_thread != nullptr,
            "keyless thread-id identity setup should find the saved review thread");
    keyless_thread_id_identity_saved_review_thread->thread_key.clear();
    require(keyless_thread_id_identity_saved_review_thread->thread_key.empty(),
            "keyless thread-id identity setup should clear the saved review thread key");
    const auto keyless_thread_id_identity_path =
        temp_root / "review_apply_bundle_thread_id_keyless.hwbundle";
    auto keyless_thread_id_identity_package = require_ok(
        build_workbench_delivery_package(*workbench, keyless_thread_id_identity_bundle),
        "build keyless thread-id identity delivery package");
    require_ok(keyless_thread_id_identity_package.save(keyless_thread_id_identity_path.string()),
               "save keyless thread-id identity delivery package");

    auto keyless_thread_id_identity_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane keyless_thread_id_identity_control_plane(
        keyless_thread_id_identity_workbench);
    InMemoryMetadataStore keyless_thread_id_identity_metadata_store;
    keyless_thread_id_identity_control_plane.attach_registry(&registry);
    keyless_thread_id_identity_control_plane.attach_metadata_store(
        &keyless_thread_id_identity_metadata_store);

    WorkbenchCollaborationThread keyless_thread_id_identity_local_thread = *saved_review_thread;
    keyless_thread_id_identity_local_thread.manifest_id = {};
    keyless_thread_id_identity_local_thread.deployment_id = {};
    keyless_thread_id_identity_local_thread.bundle_id = {};
    keyless_thread_id_identity_local_thread.revision_id = {};
    keyless_thread_id_identity_local_thread.delivery_path.clear();
    keyless_thread_id_identity_local_thread.title = "Keyless Thread Id Identity Local Smoke Review";
    keyless_thread_id_identity_local_thread.latest_summary =
        "Keyless thread id identity local review stays merged";
    const auto keyless_thread_id_identity_local_thread_id = require_ok(
        keyless_thread_id_identity_control_plane.collaboration().open_thread(
            keyless_thread_id_identity_local_thread),
        "open keyless thread-id-identity local review thread");
    require(keyless_thread_id_identity_local_thread_id == saved_review_thread->thread_id,
            "keyless thread-id-identity setup should reuse the saved package thread id locally");
    require_ok(keyless_thread_id_identity_control_plane.collaboration().add_comment(
                   keyless_thread_id_identity_local_thread_id,
                   "local.qa",
                   "Keyless thread id identity local review stays merged",
                   "Existing live review should merge with the keyless package review when thread id matches"),
               "add keyless thread-id-identity local review comment");
    const auto keyless_thread_id_identity_summary_before_load =
        keyless_thread_id_identity_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    keyless_thread_id_identity_control_plane.register_script_api(api);

    const auto keyless_thread_id_identity_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {keyless_thread_id_identity_path.string(), false, false}),
        "load_delivery_package import_deployment keyless-thread-id-identity thread");
    auto keyless_thread_id_identity_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*keyless_thread_id_identity_workbench,
                                              keyless_thread_id_identity_delivery_bundle_json),
        "deserialize import-deployment delivery bundle keyless-thread-id-identity thread");
    require(keyless_thread_id_identity_delivery_bundle.collaboration.has_value(),
            "keyless thread-id-identity import should preserve collaboration state from the package");
    const auto* keyless_thread_id_identity_bundle_review_thread =
        find_thread_by_key(keyless_thread_id_identity_delivery_bundle.collaboration.value(),
                           saved_review_thread->thread_key);
    require(keyless_thread_id_identity_bundle_review_thread != nullptr,
            "keyless thread-id-identity import should retarget the keyless package review thread onto the existing local key");
    require(keyless_thread_id_identity_bundle_review_thread->thread_id ==
                keyless_thread_id_identity_local_thread_id,
            "keyless thread-id-identity import should surface the existing local review thread id in the returned bundle");
    require(find_thread_by_key(keyless_thread_id_identity_delivery_bundle.collaboration.value(),
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "keyless thread-id-identity import should not remap the package review thread to an imported suffix");

    const auto keyless_thread_id_identity_live_collaboration =
        keyless_thread_id_identity_control_plane.collaboration().snapshot();
    const auto* keyless_thread_id_identity_live_review_thread =
        find_thread_by_key(keyless_thread_id_identity_live_collaboration,
                           saved_review_thread->thread_key);
    require(keyless_thread_id_identity_live_review_thread != nullptr,
            "keyless thread-id-identity import should keep a live smoke.review thread");
    require(keyless_thread_id_identity_live_review_thread->thread_id ==
                keyless_thread_id_identity_local_thread_id,
            "keyless thread-id-identity import should merge onto the existing local review thread id");
    require(keyless_thread_id_identity_live_review_thread->manifest_id ==
                saved_review_thread->manifest_id,
            "keyless thread-id-identity import should restore the saved manifest_id onto the merged review thread");
    require(keyless_thread_id_identity_live_review_thread->deployment_id ==
                saved_review_thread->deployment_id,
            "keyless thread-id-identity import should restore the saved deployment_id onto the merged review thread");
    require(keyless_thread_id_identity_live_review_thread->revision_id ==
                saved_review_thread->revision_id,
            "keyless thread-id-identity import should restore the saved revision_id onto the merged review thread");
    require(find_thread_by_key(keyless_thread_id_identity_live_collaboration,
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "keyless thread-id-identity import should not create a second imported-key review thread");
    const auto* keyless_thread_id_identity_local_comment =
        find_thread_entry_with_summary(keyless_thread_id_identity_live_collaboration,
                                       keyless_thread_id_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Keyless thread id identity local review stays merged");
    require(keyless_thread_id_identity_local_comment != nullptr,
            "keyless thread-id-identity import should preserve the pre-existing local review comment");
    const auto* keyless_thread_id_identity_imported_comment =
        find_thread_entry_with_summary(keyless_thread_id_identity_live_collaboration,
                                       keyless_thread_id_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       saved_review_comment->summary);
    require(keyless_thread_id_identity_imported_comment != nullptr,
            "keyless thread-id-identity import should also keep the package review comment on the merged thread");
    require(keyless_thread_id_identity_imported_comment->manifest_id ==
                saved_review_comment->manifest_id,
            "keyless thread-id-identity import should preserve the package review comment manifest_id");
    require(keyless_thread_id_identity_imported_comment->deployment_id ==
                saved_review_comment->deployment_id,
            "keyless thread-id-identity import should preserve the package review comment deployment_id");
    require(keyless_thread_id_identity_imported_comment->revision_id ==
                saved_review_comment->revision_id,
            "keyless thread-id-identity import should preserve the package review comment revision_id");
    require_entry_refs(keyless_thread_id_identity_live_collaboration,
                       keyless_thread_id_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "keyless thread-id-identity import");
    require_entry_refs(keyless_thread_id_identity_live_collaboration,
                       keyless_thread_id_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "keyless thread-id-identity import");
    require(keyless_thread_id_identity_control_plane.collaboration().summary().thread_count ==
                keyless_thread_id_identity_summary_before_load.thread_count +
                    static_cast<i64>(keyless_thread_id_identity_delivery_bundle.collaboration->threads.size()) - 1,
            "keyless thread-id-identity import should reuse the local review thread instead of adding a duplicate");
    require(keyless_thread_id_identity_control_plane.collaboration().summary().entry_count ==
                keyless_thread_id_identity_summary_before_load.entry_count +
                    static_cast<i64>(keyless_thread_id_identity_delivery_bundle.collaboration->entries.size()),
            "keyless thread-id-identity import should append the package collaboration entries onto the local review thread");

    registry.clear();

    auto same_identity_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane same_identity_control_plane(same_identity_workbench);
    InMemoryMetadataStore same_identity_metadata_store;
    same_identity_control_plane.attach_registry(&registry);
    same_identity_control_plane.attach_metadata_store(&same_identity_metadata_store);

    WorkbenchCollaborationThread same_identity_local_thread = *saved_review_thread;
    same_identity_local_thread.thread_id = {};
    same_identity_local_thread.title = "Same Identity Local Smoke Review";
    same_identity_local_thread.latest_summary = "Same identity local review stays merged";
    const auto same_identity_local_thread_id =
        require_ok(same_identity_control_plane.collaboration().open_thread(same_identity_local_thread),
                   "open same-identity local review thread");
    require(same_identity_local_thread_id != saved_review_thread->thread_id,
            "same-identity setup should use a different local thread id than the saved package thread");
    require_ok(same_identity_control_plane.collaboration().add_comment(
                   same_identity_local_thread_id,
                   "local.qa",
                   "Same identity local review stays merged",
                   "Existing live review should merge with the package review when identity matches"),
               "add same-identity local review comment");
    const auto same_identity_summary_before_load =
        same_identity_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    same_identity_control_plane.register_script_api(api);

    const auto same_identity_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment same-identity thread");
    auto same_identity_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*same_identity_workbench,
                                              same_identity_delivery_bundle_json),
        "deserialize import-deployment delivery bundle same-identity thread");
    require(same_identity_delivery_bundle.collaboration.has_value(),
            "same-identity import should preserve collaboration state from the package");
    const auto* same_identity_bundle_review_thread =
        find_thread_by_key(same_identity_delivery_bundle.collaboration.value(), "smoke.review");
    require(same_identity_bundle_review_thread != nullptr,
            "same-identity import should keep the package review thread under the original key");
    require(find_thread_by_key(same_identity_delivery_bundle.collaboration.value(),
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "same-identity import should not remap the package review thread to an imported suffix");

    const auto same_identity_live_collaboration =
        same_identity_control_plane.collaboration().snapshot();
    const auto* same_identity_live_review_thread =
        find_thread_by_key(same_identity_live_collaboration, "smoke.review");
    require(same_identity_live_review_thread != nullptr,
            "same-identity import should keep a live smoke.review thread");
    require(same_identity_live_review_thread->thread_id == same_identity_local_thread_id,
            "same-identity import should merge onto the existing local review thread id");
    require(find_thread_by_key(same_identity_live_collaboration,
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "same-identity import should not create a second imported-key review thread");
    const auto* same_identity_local_comment =
        find_thread_entry_with_summary(same_identity_live_collaboration,
                                       same_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Same identity local review stays merged");
    require(same_identity_local_comment != nullptr,
            "same-identity import should preserve the pre-existing local review comment");
    const auto* same_identity_imported_comment =
        find_thread_entry_with_summary(same_identity_live_collaboration,
                                       same_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       saved_review_comment->summary);
    require(same_identity_imported_comment != nullptr,
            "same-identity import should also keep the package review comment on the merged thread");
    require(same_identity_imported_comment->manifest_id == saved_review_comment->manifest_id,
            "same-identity import should preserve the package review comment manifest_id");
    require(same_identity_imported_comment->deployment_id == saved_review_comment->deployment_id,
            "same-identity import should preserve the package review comment deployment_id");
    require(same_identity_imported_comment->revision_id == saved_review_comment->revision_id,
            "same-identity import should preserve the package review comment revision_id");
    require_entry_refs(same_identity_live_collaboration,
                       same_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "same-identity import");
    require_entry_refs(same_identity_live_collaboration,
                       same_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "same-identity import");
    require(same_identity_control_plane.collaboration().summary().thread_count ==
                same_identity_summary_before_load.thread_count +
                    static_cast<i64>(same_identity_delivery_bundle.collaboration->threads.size()) - 1,
            "same-identity import should reuse the local review thread instead of adding a duplicate");
    require(same_identity_control_plane.collaboration().summary().entry_count ==
                same_identity_summary_before_load.entry_count +
                    static_cast<i64>(same_identity_delivery_bundle.collaboration->entries.size()),
            "same-identity import should append the package collaboration entries onto the local review thread");

    registry.clear();

    auto revision_identity_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane revision_identity_control_plane(revision_identity_workbench);
    InMemoryMetadataStore revision_identity_metadata_store;
    revision_identity_control_plane.attach_registry(&registry);
    revision_identity_control_plane.attach_metadata_store(&revision_identity_metadata_store);

    WorkbenchCollaborationThread revision_identity_local_thread = *saved_review_thread;
    revision_identity_local_thread.thread_id = {};
    revision_identity_local_thread.deployment_id = {};
    revision_identity_local_thread.bundle_id = {};
    revision_identity_local_thread.delivery_path.clear();
    revision_identity_local_thread.title = "Revision Identity Local Smoke Review";
    revision_identity_local_thread.latest_summary = "Revision identity local review stays merged";
    const auto revision_identity_local_thread_id =
        require_ok(revision_identity_control_plane.collaboration().open_thread(
                       revision_identity_local_thread),
                   "open revision-identity local review thread");
    require(revision_identity_local_thread_id != saved_review_thread->thread_id,
            "revision-identity setup should use a different local thread id than the saved package thread");
    require_ok(revision_identity_control_plane.collaboration().add_comment(
                   revision_identity_local_thread_id,
                   "local.qa",
                   "Revision identity local review stays merged",
                   "Existing live review should merge with the package review when manifest and revision identity match"),
               "add revision-identity local review comment");
    const auto revision_identity_summary_before_load =
        revision_identity_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    revision_identity_control_plane.register_script_api(api);

    const auto revision_identity_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment revision-identity thread");
    auto revision_identity_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*revision_identity_workbench,
                                              revision_identity_delivery_bundle_json),
        "deserialize import-deployment delivery bundle revision-identity thread");
    require(revision_identity_delivery_bundle.collaboration.has_value(),
            "revision-identity import should preserve collaboration state from the package");
    const auto* revision_identity_bundle_review_thread =
        find_thread_by_key(revision_identity_delivery_bundle.collaboration.value(), "smoke.review");
    require(revision_identity_bundle_review_thread != nullptr,
            "revision-identity import should keep the package review thread under the original key");
    require(find_thread_by_key(revision_identity_delivery_bundle.collaboration.value(),
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "revision-identity import should not remap the package review thread to an imported suffix");

    const auto revision_identity_live_collaboration =
        revision_identity_control_plane.collaboration().snapshot();
    const auto* revision_identity_live_review_thread =
        find_thread_by_key(revision_identity_live_collaboration, "smoke.review");
    require(revision_identity_live_review_thread != nullptr,
            "revision-identity import should keep a live smoke.review thread");
    require(revision_identity_live_review_thread->thread_id ==
                revision_identity_local_thread_id,
            "revision-identity import should merge onto the existing local review thread id");
    require(find_thread_by_key(revision_identity_live_collaboration,
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "revision-identity import should not create a second imported-key review thread");
    const auto* revision_identity_local_comment =
        find_thread_entry_with_summary(revision_identity_live_collaboration,
                                       revision_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Revision identity local review stays merged");
    require(revision_identity_local_comment != nullptr,
            "revision-identity import should preserve the pre-existing local review comment");
    const auto* revision_identity_imported_comment =
        find_thread_entry_with_summary(revision_identity_live_collaboration,
                                       revision_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       saved_review_comment->summary);
    require(revision_identity_imported_comment != nullptr,
            "revision-identity import should also keep the package review comment on the merged thread");
    require(revision_identity_imported_comment->manifest_id == saved_review_comment->manifest_id,
            "revision-identity import should preserve the package review comment manifest_id");
    require(revision_identity_imported_comment->deployment_id == saved_review_comment->deployment_id,
            "revision-identity import should preserve the package review comment deployment_id");
    require(revision_identity_imported_comment->revision_id == saved_review_comment->revision_id,
            "revision-identity import should preserve the package review comment revision_id");
    require_entry_refs(revision_identity_live_collaboration,
                       revision_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "revision-identity import");
    require_entry_refs(revision_identity_live_collaboration,
                       revision_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "revision-identity import");
    require(revision_identity_control_plane.collaboration().summary().thread_count ==
                revision_identity_summary_before_load.thread_count +
                    static_cast<i64>(revision_identity_delivery_bundle.collaboration->threads.size()) - 1,
            "revision-identity import should reuse the local review thread instead of adding a duplicate");
    require(revision_identity_control_plane.collaboration().summary().entry_count ==
                revision_identity_summary_before_load.entry_count +
                    static_cast<i64>(revision_identity_delivery_bundle.collaboration->entries.size()),
            "revision-identity import should append the package collaboration entries onto the local review thread");

    registry.clear();

    auto deployment_identity_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane deployment_identity_control_plane(deployment_identity_workbench);
    InMemoryMetadataStore deployment_identity_metadata_store;
    deployment_identity_control_plane.attach_registry(&registry);
    deployment_identity_control_plane.attach_metadata_store(&deployment_identity_metadata_store);

    WorkbenchCollaborationThread deployment_identity_local_thread = *saved_review_thread;
    deployment_identity_local_thread.thread_id = {};
    deployment_identity_local_thread.bundle_id = {};
    deployment_identity_local_thread.manifest_id = {};
    deployment_identity_local_thread.revision_id = {};
    deployment_identity_local_thread.delivery_path.clear();
    deployment_identity_local_thread.title = "Deployment Identity Local Smoke Review";
    deployment_identity_local_thread.latest_summary = "Deployment identity local review stays merged";
    const auto deployment_identity_local_thread_id =
        require_ok(deployment_identity_control_plane.collaboration().open_thread(
                       deployment_identity_local_thread),
                   "open deployment-identity local review thread");
    require(deployment_identity_local_thread_id != saved_review_thread->thread_id,
            "deployment-identity setup should use a different local thread id than the saved package thread");
    require_ok(deployment_identity_control_plane.collaboration().add_comment(
                   deployment_identity_local_thread_id,
                   "local.qa",
                   "Deployment identity local review stays merged",
                   "Existing live review should merge with the package review when deployment identity matches"),
               "add deployment-identity local review comment");
    const auto deployment_identity_summary_before_load =
        deployment_identity_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    deployment_identity_control_plane.register_script_api(api);

    const auto deployment_identity_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment deployment-identity thread");
    auto deployment_identity_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*deployment_identity_workbench,
                                              deployment_identity_delivery_bundle_json),
        "deserialize import-deployment delivery bundle deployment-identity thread");
    require(deployment_identity_delivery_bundle.collaboration.has_value(),
            "deployment-identity import should preserve collaboration state from the package");
    const auto* deployment_identity_bundle_review_thread =
        find_thread_by_key(deployment_identity_delivery_bundle.collaboration.value(), "smoke.review");
    require(deployment_identity_bundle_review_thread != nullptr,
            "deployment-identity import should keep the package review thread under the original key");
    require(find_thread_by_key(deployment_identity_delivery_bundle.collaboration.value(),
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "deployment-identity import should not remap the package review thread to an imported suffix");

    const auto deployment_identity_live_collaboration =
        deployment_identity_control_plane.collaboration().snapshot();
    const auto* deployment_identity_live_review_thread =
        find_thread_by_key(deployment_identity_live_collaboration, "smoke.review");
    require(deployment_identity_live_review_thread != nullptr,
            "deployment-identity import should keep a live smoke.review thread");
    require(deployment_identity_live_review_thread->thread_id ==
                deployment_identity_local_thread_id,
            "deployment-identity import should merge onto the existing local review thread id");
    require(find_thread_by_key(deployment_identity_live_collaboration,
                               imported_thread_collision_key(*saved_review_thread)) == nullptr,
            "deployment-identity import should not create a second imported-key review thread");
    const auto* deployment_identity_local_comment =
        find_thread_entry_with_summary(deployment_identity_live_collaboration,
                                       deployment_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Deployment identity local review stays merged");
    require(deployment_identity_local_comment != nullptr,
            "deployment-identity import should preserve the pre-existing local review comment");
    const auto* deployment_identity_imported_comment =
        find_thread_entry_with_summary(deployment_identity_live_collaboration,
                                       deployment_identity_live_review_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       saved_review_comment->summary);
    require(deployment_identity_imported_comment != nullptr,
            "deployment-identity import should also keep the package review comment on the merged thread");
    require(deployment_identity_imported_comment->manifest_id == saved_review_comment->manifest_id,
            "deployment-identity import should preserve the package review comment manifest_id");
    require(deployment_identity_imported_comment->deployment_id == saved_review_comment->deployment_id,
            "deployment-identity import should preserve the package review comment deployment_id");
    require(deployment_identity_imported_comment->revision_id == saved_review_comment->revision_id,
            "deployment-identity import should preserve the package review comment revision_id");
    require_entry_refs(deployment_identity_live_collaboration,
                       deployment_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "deployment-identity import");
    require_entry_refs(deployment_identity_live_collaboration,
                       deployment_identity_live_review_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "deployment-identity import");
    require(deployment_identity_control_plane.collaboration().summary().thread_count ==
                deployment_identity_summary_before_load.thread_count +
                    static_cast<i64>(deployment_identity_delivery_bundle.collaboration->threads.size()) - 1,
            "deployment-identity import should reuse the local review thread instead of adding a duplicate");
    require(deployment_identity_control_plane.collaboration().summary().entry_count ==
                deployment_identity_summary_before_load.entry_count +
                    static_cast<i64>(deployment_identity_delivery_bundle.collaboration->entries.size()),
            "deployment-identity import should append the package collaboration entries onto the local review thread");

    registry.clear();

    auto review_identity_precedence_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane review_identity_precedence_control_plane(
        review_identity_precedence_workbench);
    InMemoryMetadataStore review_identity_precedence_metadata_store;
    review_identity_precedence_control_plane.attach_registry(&registry);
    review_identity_precedence_control_plane.attach_metadata_store(
        &review_identity_precedence_metadata_store);

    WorkbenchCollaborationThread deployment_precedence_local_review_thread = *saved_review_thread;
    require(!deployment_precedence_local_review_thread.deployment_id.is_nil(),
            "review-identity-precedence setup should preserve a deployment_id on the stronger local review thread");
    deployment_precedence_local_review_thread.thread_id = {};
    deployment_precedence_local_review_thread.thread_key = "local.deployment.identity.review";
    deployment_precedence_local_review_thread.bundle_id = {};
    deployment_precedence_local_review_thread.manifest_id = {};
    deployment_precedence_local_review_thread.revision_id = {};
    deployment_precedence_local_review_thread.delivery_path.clear();
    deployment_precedence_local_review_thread.title =
        "Deployment Identity Precedence Local Review";
    deployment_precedence_local_review_thread.latest_summary =
        "Deployment identity precedence local review stays merged";
    const auto deployment_precedence_local_review_thread_id =
        require_ok(review_identity_precedence_control_plane.collaboration().open_thread(
                       deployment_precedence_local_review_thread),
                   "open review-identity-precedence stronger deployment local review thread");
    require_ok(
        review_identity_precedence_control_plane.collaboration().add_comment(
            deployment_precedence_local_review_thread_id,
            "local.qa",
            "Deployment identity precedence local review stays merged",
            "Existing live review should win over weaker manifest-plus-revision matches when deployment identity matches"),
        "add review-identity-precedence stronger deployment local review comment");

    WorkbenchCollaborationThread revision_precedence_local_review_thread = *saved_review_thread;
    require(!revision_precedence_local_review_thread.manifest_id.is_nil() &&
                !revision_precedence_local_review_thread.revision_id.is_nil(),
            "review-identity-precedence setup should preserve manifest and revision identity on the weaker local review thread");
    revision_precedence_local_review_thread.thread_id = {};
    revision_precedence_local_review_thread.thread_key = "local.revision.identity.review";
    revision_precedence_local_review_thread.bundle_id = {};
    revision_precedence_local_review_thread.deployment_id = {};
    revision_precedence_local_review_thread.delivery_path.clear();
    revision_precedence_local_review_thread.title = "Revision Identity Precedence Local Review";
    revision_precedence_local_review_thread.latest_summary =
        "Revision identity precedence local review stays separate";
    const auto revision_precedence_local_review_thread_id =
        require_ok(review_identity_precedence_control_plane.collaboration().open_thread(
                       revision_precedence_local_review_thread),
                   "open review-identity-precedence weaker revision local review thread");
    require_ok(
        review_identity_precedence_control_plane.collaboration().add_comment(
            revision_precedence_local_review_thread_id,
            "local.qa",
            "Revision identity precedence local review stays separate",
            "Weaker manifest-plus-revision identity match should not absorb the imported review when deployment identity also matches elsewhere"),
        "add review-identity-precedence weaker revision local review comment");
    const auto deployment_precedence_local_review_thread_state =
        review_identity_precedence_control_plane.collaboration().thread(
            deployment_precedence_local_review_thread_id);
    require(deployment_precedence_local_review_thread_state.has_value(),
            "review-identity-precedence setup should keep the stronger deployment local review thread");
    const auto revision_precedence_local_review_thread_state =
        review_identity_precedence_control_plane.collaboration().thread(
            revision_precedence_local_review_thread_id);
    require(revision_precedence_local_review_thread_state.has_value(),
            "review-identity-precedence setup should keep the weaker revision local review thread");
    require(revision_precedence_local_review_thread_state->last_activity_ms >=
                deployment_precedence_local_review_thread_state->last_activity_ms,
            "review-identity-precedence setup should keep the weaker revision local review thread at least as recent as the stronger deployment local thread");
    const auto review_identity_precedence_summary_before_load =
        review_identity_precedence_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    review_identity_precedence_control_plane.register_script_api(api);

    const auto review_identity_precedence_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment review-identity-precedence thread");
    auto review_identity_precedence_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*review_identity_precedence_workbench,
                                              review_identity_precedence_delivery_bundle_json),
        "deserialize import-deployment delivery bundle review-identity-precedence thread");
    require(review_identity_precedence_delivery_bundle.collaboration.has_value(),
            "review-identity-precedence import should preserve collaboration state from the package");
    const auto* review_identity_precedence_bundle_review_thread =
        find_thread_by_key(review_identity_precedence_delivery_bundle.collaboration.value(),
                           deployment_precedence_local_review_thread.thread_key);
    require(review_identity_precedence_bundle_review_thread != nullptr,
            "review-identity-precedence import should retarget the package review thread onto the stronger deployment-identity local key");
    require(review_identity_precedence_bundle_review_thread->thread_id ==
                deployment_precedence_local_review_thread_id,
            "review-identity-precedence import should surface the stronger deployment-identity local review thread id in the returned bundle");
    require(find_thread_by_key(review_identity_precedence_delivery_bundle.collaboration.value(),
                               saved_review_thread->thread_key) == nullptr,
            "review-identity-precedence import should not keep the original saved review key when the stronger local identity uses a different key");
    require(find_thread_by_key(review_identity_precedence_delivery_bundle.collaboration.value(),
                               revision_precedence_local_review_thread.thread_key) == nullptr,
            "review-identity-precedence import should not retarget the package review thread onto the weaker revision local key");

    const auto review_identity_precedence_live_collaboration =
        review_identity_precedence_control_plane.collaboration().snapshot();
    const auto* review_identity_precedence_live_deployment_thread =
        find_thread_by_key(review_identity_precedence_live_collaboration,
                           deployment_precedence_local_review_thread.thread_key);
    require(review_identity_precedence_live_deployment_thread != nullptr,
            "review-identity-precedence import should keep the stronger deployment-identity local review thread live");
    require(review_identity_precedence_live_deployment_thread->thread_id ==
                deployment_precedence_local_review_thread_id,
            "review-identity-precedence import should merge onto the stronger deployment-identity local review thread id");
    require(review_identity_precedence_live_deployment_thread->deployment_id ==
                saved_review_thread->deployment_id,
            "review-identity-precedence import should keep the merged review thread bound to the saved deployment");
    require(review_identity_precedence_live_deployment_thread->manifest_id ==
                saved_review_thread->manifest_id,
            "review-identity-precedence import should restore the saved manifest_id onto the stronger merged review thread");
    require(review_identity_precedence_live_deployment_thread->revision_id ==
                saved_review_thread->revision_id,
            "review-identity-precedence import should restore the saved revision_id onto the stronger merged review thread");
    const auto* review_identity_precedence_deployment_local_comment =
        find_thread_entry_with_summary(review_identity_precedence_live_collaboration,
                                       review_identity_precedence_live_deployment_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Deployment identity precedence local review stays merged");
    require(review_identity_precedence_deployment_local_comment != nullptr,
            "review-identity-precedence import should preserve the stronger deployment local review comment");
    require_entry_refs(review_identity_precedence_live_collaboration,
                       review_identity_precedence_live_deployment_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Comment,
                       saved_review_comment->manifest_id,
                       saved_review_comment->deployment_id,
                       saved_review_comment->revision_id,
                       "review-identity-precedence import");
    require_entry_refs(review_identity_precedence_live_collaboration,
                       review_identity_precedence_live_deployment_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "review-identity-precedence import");
    require_entry_refs(review_identity_precedence_live_collaboration,
                       review_identity_precedence_live_deployment_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "review-identity-precedence import");

    const auto* review_identity_precedence_live_revision_thread =
        find_thread_by_key(review_identity_precedence_live_collaboration,
                           revision_precedence_local_review_thread.thread_key);
    require(review_identity_precedence_live_revision_thread != nullptr,
            "review-identity-precedence import should preserve the weaker revision local review thread");
    require(review_identity_precedence_live_revision_thread->thread_id ==
                revision_precedence_local_review_thread_id,
            "review-identity-precedence import should keep the weaker revision local review thread id unchanged");
    const auto* review_identity_precedence_revision_local_comment =
        find_thread_entry_with_summary(review_identity_precedence_live_collaboration,
                                       review_identity_precedence_live_revision_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Revision identity precedence local review stays separate");
    require(review_identity_precedence_revision_local_comment != nullptr,
            "review-identity-precedence import should preserve the weaker revision local review comment");
    require(find_thread_entry(review_identity_precedence_live_collaboration,
                              review_identity_precedence_live_revision_thread->thread_id,
                              WorkbenchCollaborationEntryKind::Automation) == nullptr,
            "review-identity-precedence import should not add the imported automation entry onto the weaker revision local thread");
    require(find_thread_entry(review_identity_precedence_live_collaboration,
                              review_identity_precedence_live_revision_thread->thread_id,
                              WorkbenchCollaborationEntryKind::ReviewDecision) == nullptr,
            "review-identity-precedence import should not add the imported review decision onto the weaker revision local thread");
    require(find_thread_by_key(review_identity_precedence_live_collaboration,
                               saved_review_thread->thread_key) == nullptr,
            "review-identity-precedence import should not leave a third review thread under the original saved key");
    require(review_identity_precedence_control_plane.collaboration().summary().thread_count ==
                review_identity_precedence_summary_before_load.thread_count +
                    static_cast<i64>(review_identity_precedence_delivery_bundle.collaboration->threads.size()) - 1,
            "review-identity-precedence import should reuse the stronger deployment local review thread instead of adding a duplicate");
    require(review_identity_precedence_control_plane.collaboration().summary().entry_count ==
                review_identity_precedence_summary_before_load.entry_count +
                    static_cast<i64>(review_identity_precedence_delivery_bundle.collaboration->entries.size()),
            "review-identity-precedence import should append the package collaboration entries onto the stronger deployment local review thread");

    registry.clear();

    auto bundle_identity_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane bundle_identity_control_plane(bundle_identity_workbench);
    InMemoryMetadataStore bundle_identity_metadata_store;
    bundle_identity_control_plane.attach_registry(&registry);
    bundle_identity_control_plane.attach_metadata_store(&bundle_identity_metadata_store);

    WorkbenchCollaborationThread bundle_identity_local_thread = *saved_review_apply_handoff_thread;
    require(!bundle_identity_local_thread.bundle_id.is_nil(),
            "bundle-identity setup should preserve a bundle_id on the saved handoff thread");
    bundle_identity_local_thread.thread_id = {};
    bundle_identity_local_thread.deployment_id = {};
    bundle_identity_local_thread.manifest_id = {};
    bundle_identity_local_thread.revision_id = {};
    bundle_identity_local_thread.delivery_path.clear();
    bundle_identity_local_thread.title = "Bundle Identity Local Delivery Handoff";
    bundle_identity_local_thread.latest_summary = "Bundle identity local delivery handoff stays merged";
    const auto bundle_identity_local_thread_id =
        require_ok(bundle_identity_control_plane.collaboration().open_thread(
                       bundle_identity_local_thread),
                   "open bundle-identity local handoff thread");
    require(bundle_identity_local_thread_id != saved_review_apply_handoff_thread->thread_id,
            "bundle-identity setup should use a different local thread id than the saved package handoff thread");
    require_ok(bundle_identity_control_plane.collaboration().add_comment(
                   bundle_identity_local_thread_id,
                   "local.qa",
                   "Bundle identity local delivery handoff stays merged",
                   "Existing live delivery handoff should merge with the package handoff when bundle identity matches"),
               "add bundle-identity local handoff comment");
    const auto bundle_identity_summary_before_load =
        bundle_identity_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    bundle_identity_control_plane.register_script_api(api);

    const auto bundle_identity_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment bundle-identity handoff thread");
    auto bundle_identity_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*bundle_identity_workbench,
                                              bundle_identity_delivery_bundle_json),
        "deserialize import-deployment delivery bundle bundle-identity handoff thread");
    require(bundle_identity_delivery_bundle.collaboration.has_value(),
            "bundle-identity import should preserve collaboration state from the package");
    const auto* bundle_identity_bundle_handoff_thread =
        find_thread_by_key(bundle_identity_delivery_bundle.collaboration.value(),
                           saved_review_apply_handoff_thread->thread_key);
    require(bundle_identity_bundle_handoff_thread != nullptr,
            "bundle-identity import should keep the package handoff thread under the original key");
    require(find_thread_by_key(bundle_identity_delivery_bundle.collaboration.value(),
                               imported_thread_collision_key(*saved_review_apply_handoff_thread)) == nullptr,
            "bundle-identity import should not remap the package handoff thread to an imported suffix");

    const auto bundle_identity_live_collaboration =
        bundle_identity_control_plane.collaboration().snapshot();
    const auto* bundle_identity_live_handoff_thread =
        find_thread_by_key(bundle_identity_live_collaboration,
                           saved_review_apply_handoff_thread->thread_key);
    require(bundle_identity_live_handoff_thread != nullptr,
            "bundle-identity import should keep a live handoff thread under the original key");
    require(bundle_identity_live_handoff_thread->thread_id == bundle_identity_local_thread_id,
            "bundle-identity import should merge onto the existing local handoff thread id");
    require(find_thread_by_key(bundle_identity_live_collaboration,
                               imported_thread_collision_key(*saved_review_apply_handoff_thread)) == nullptr,
            "bundle-identity import should not create a second imported-key handoff thread");
    require(bundle_identity_live_handoff_thread->bundle_id ==
                saved_review_apply_handoff_thread->bundle_id,
            "bundle-identity import should keep the live handoff thread bound to the saved bundle");
    require(bundle_identity_live_handoff_thread->delivery_path ==
                saved_review_apply_handoff_thread->delivery_path,
            "bundle-identity import should restore the saved delivery path onto the merged handoff thread");
    const auto* bundle_identity_local_comment =
        find_thread_entry_with_summary(bundle_identity_live_collaboration,
                                       bundle_identity_live_handoff_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Bundle identity local delivery handoff stays merged");
    require(bundle_identity_local_comment != nullptr,
            "bundle-identity import should preserve the pre-existing local handoff comment");
    require_entry_refs(bundle_identity_live_collaboration,
                       bundle_identity_live_handoff_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Handoff,
                       saved_review_apply_handoff_entry->manifest_id,
                       saved_review_apply_handoff_entry->deployment_id,
                       saved_review_apply_handoff_entry->revision_id,
                       "bundle-identity import");
    require(bundle_identity_control_plane.collaboration().summary().thread_count ==
                bundle_identity_summary_before_load.thread_count +
                    static_cast<i64>(bundle_identity_delivery_bundle.collaboration->threads.size()) - 1,
            "bundle-identity import should reuse the local handoff thread instead of adding a duplicate");
    require(bundle_identity_control_plane.collaboration().summary().entry_count ==
                bundle_identity_summary_before_load.entry_count +
                    static_cast<i64>(bundle_identity_delivery_bundle.collaboration->entries.size()),
            "bundle-identity import should append the package collaboration entries onto the local handoff thread");

    registry.clear();

    auto delivery_path_identity_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane delivery_path_identity_control_plane(delivery_path_identity_workbench);
    InMemoryMetadataStore delivery_path_identity_metadata_store;
    delivery_path_identity_control_plane.attach_registry(&registry);
    delivery_path_identity_control_plane.attach_metadata_store(&delivery_path_identity_metadata_store);

    WorkbenchCollaborationThread delivery_path_identity_local_thread =
        *saved_review_apply_handoff_thread;
    require(!delivery_path_identity_local_thread.delivery_path.empty(),
            "delivery-path-identity setup should preserve a delivery_path on the saved handoff thread");
    delivery_path_identity_local_thread.thread_id = {};
    delivery_path_identity_local_thread.bundle_id = {};
    delivery_path_identity_local_thread.deployment_id = {};
    delivery_path_identity_local_thread.manifest_id = {};
    delivery_path_identity_local_thread.revision_id = {};
    delivery_path_identity_local_thread.title = "Delivery Path Identity Local Delivery Handoff";
    delivery_path_identity_local_thread.latest_summary =
        "Delivery path identity local delivery handoff stays merged";
    const auto delivery_path_identity_local_thread_id =
        require_ok(delivery_path_identity_control_plane.collaboration().open_thread(
                       delivery_path_identity_local_thread),
                   "open delivery-path-identity local handoff thread");
    require(delivery_path_identity_local_thread_id != saved_review_apply_handoff_thread->thread_id,
            "delivery-path-identity setup should use a different local thread id than the saved package handoff thread");
    require_ok(
        delivery_path_identity_control_plane.collaboration().add_comment(
            delivery_path_identity_local_thread_id,
            "local.qa",
            "Delivery path identity local delivery handoff stays merged",
            "Existing live delivery handoff should merge with the package handoff when delivery path matches"),
        "add delivery-path-identity local handoff comment");
    const auto delivery_path_identity_summary_before_load =
        delivery_path_identity_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    delivery_path_identity_control_plane.register_script_api(api);

    const auto delivery_path_identity_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment delivery-path-identity handoff thread");
    auto delivery_path_identity_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*delivery_path_identity_workbench,
                                              delivery_path_identity_delivery_bundle_json),
        "deserialize import-deployment delivery bundle delivery-path-identity handoff thread");
    require(delivery_path_identity_delivery_bundle.collaboration.has_value(),
            "delivery-path-identity import should preserve collaboration state from the package");
    const auto* delivery_path_identity_bundle_handoff_thread =
        find_thread_by_key(delivery_path_identity_delivery_bundle.collaboration.value(),
                           saved_review_apply_handoff_thread->thread_key);
    require(delivery_path_identity_bundle_handoff_thread != nullptr,
            "delivery-path-identity import should keep the package handoff thread under the original key");
    require(find_thread_by_key(delivery_path_identity_delivery_bundle.collaboration.value(),
                               imported_thread_collision_key(*saved_review_apply_handoff_thread)) ==
                nullptr,
            "delivery-path-identity import should not remap the package handoff thread to an imported suffix");

    const auto delivery_path_identity_live_collaboration =
        delivery_path_identity_control_plane.collaboration().snapshot();
    const auto* delivery_path_identity_live_handoff_thread =
        find_thread_by_key(delivery_path_identity_live_collaboration,
                           saved_review_apply_handoff_thread->thread_key);
    require(delivery_path_identity_live_handoff_thread != nullptr,
            "delivery-path-identity import should keep a live handoff thread under the original key");
    require(delivery_path_identity_live_handoff_thread->thread_id ==
                delivery_path_identity_local_thread_id,
            "delivery-path-identity import should merge onto the existing local handoff thread id");
    require(find_thread_by_key(delivery_path_identity_live_collaboration,
                               imported_thread_collision_key(*saved_review_apply_handoff_thread)) ==
                nullptr,
            "delivery-path-identity import should not create a second imported-key handoff thread");
    require(delivery_path_identity_live_handoff_thread->delivery_path ==
                saved_review_apply_handoff_thread->delivery_path,
            "delivery-path-identity import should keep the live handoff thread bound to the saved delivery path");
    require(delivery_path_identity_live_handoff_thread->bundle_id ==
                saved_review_apply_handoff_thread->bundle_id,
            "delivery-path-identity import should restore the saved bundle_id onto the merged handoff thread");
    require(delivery_path_identity_live_handoff_thread->manifest_id ==
                saved_review_apply_handoff_thread->manifest_id,
            "delivery-path-identity import should restore the saved manifest_id onto the merged handoff thread");
    require(delivery_path_identity_live_handoff_thread->deployment_id ==
                saved_review_apply_handoff_thread->deployment_id,
            "delivery-path-identity import should restore the saved deployment_id onto the merged handoff thread");
    require(delivery_path_identity_live_handoff_thread->revision_id ==
                saved_review_apply_handoff_thread->revision_id,
            "delivery-path-identity import should restore the saved revision_id onto the merged handoff thread");
    const auto* delivery_path_identity_local_comment =
        find_thread_entry_with_summary(delivery_path_identity_live_collaboration,
                                       delivery_path_identity_live_handoff_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Delivery path identity local delivery handoff stays merged");
    require(delivery_path_identity_local_comment != nullptr,
            "delivery-path-identity import should preserve the pre-existing local handoff comment");
    require_entry_refs(delivery_path_identity_live_collaboration,
                       delivery_path_identity_live_handoff_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Handoff,
                       saved_review_apply_handoff_entry->manifest_id,
                       saved_review_apply_handoff_entry->deployment_id,
                       saved_review_apply_handoff_entry->revision_id,
                       "delivery-path-identity import");
    require(delivery_path_identity_control_plane.collaboration().summary().thread_count ==
                delivery_path_identity_summary_before_load.thread_count +
                    static_cast<i64>(delivery_path_identity_delivery_bundle.collaboration->threads.size()) -
                        1,
            "delivery-path-identity import should reuse the local handoff thread instead of adding a duplicate");
    require(delivery_path_identity_control_plane.collaboration().summary().entry_count ==
                delivery_path_identity_summary_before_load.entry_count +
                    static_cast<i64>(delivery_path_identity_delivery_bundle.collaboration->entries.size()),
            "delivery-path-identity import should append the package collaboration entries onto the local handoff thread");

    registry.clear();

    auto identity_precedence_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane identity_precedence_control_plane(identity_precedence_workbench);
    InMemoryMetadataStore identity_precedence_metadata_store;
    identity_precedence_control_plane.attach_registry(&registry);
    identity_precedence_control_plane.attach_metadata_store(&identity_precedence_metadata_store);

    WorkbenchCollaborationThread bundle_precedence_local_thread =
        *saved_review_apply_handoff_thread;
    require(!bundle_precedence_local_thread.bundle_id.is_nil(),
            "identity-precedence setup should preserve a bundle_id on the stronger local handoff thread");
    bundle_precedence_local_thread.thread_id = {};
    bundle_precedence_local_thread.thread_key = "local.bundle.identity.delivery_handoff";
    bundle_precedence_local_thread.deployment_id = {};
    bundle_precedence_local_thread.manifest_id = {};
    bundle_precedence_local_thread.revision_id = {};
    bundle_precedence_local_thread.delivery_path.clear();
    bundle_precedence_local_thread.title = "Bundle Identity Precedence Local Delivery Handoff";
    bundle_precedence_local_thread.latest_summary =
        "Bundle identity precedence local delivery handoff stays merged";
    const auto bundle_precedence_local_thread_id =
        require_ok(identity_precedence_control_plane.collaboration().open_thread(
                       bundle_precedence_local_thread),
                   "open identity-precedence stronger bundle local handoff thread");
    require_ok(identity_precedence_control_plane.collaboration().add_comment(
                   bundle_precedence_local_thread_id,
                   "local.qa",
                   "Bundle identity precedence local delivery handoff stays merged",
                   "Existing live delivery handoff should win over weaker identity matches when bundle identity matches"),
               "add identity-precedence stronger bundle local handoff comment");

    WorkbenchCollaborationThread delivery_precedence_local_thread =
        *saved_review_apply_handoff_thread;
    require(!delivery_precedence_local_thread.delivery_path.empty(),
            "identity-precedence setup should preserve a delivery_path on the weaker local handoff thread");
    delivery_precedence_local_thread.thread_id = {};
    delivery_precedence_local_thread.thread_key = "local.delivery_path.identity.delivery_handoff";
    delivery_precedence_local_thread.bundle_id = {};
    delivery_precedence_local_thread.deployment_id = {};
    delivery_precedence_local_thread.manifest_id = {};
    delivery_precedence_local_thread.revision_id = {};
    delivery_precedence_local_thread.title = "Delivery Path Identity Precedence Local Delivery Handoff";
    delivery_precedence_local_thread.latest_summary =
        "Delivery path identity precedence local delivery handoff stays separate";
    const auto delivery_precedence_local_thread_id =
        require_ok(identity_precedence_control_plane.collaboration().open_thread(
                       delivery_precedence_local_thread),
                   "open identity-precedence weaker delivery-path local handoff thread");
    require_ok(identity_precedence_control_plane.collaboration().add_comment(
                   delivery_precedence_local_thread_id,
                   "local.qa",
                   "Delivery path identity precedence local delivery handoff stays separate",
                   "Weaker delivery-path identity match should not absorb the imported delivery handoff when bundle identity also matches elsewhere"),
               "add identity-precedence weaker delivery-path local handoff comment");
    const auto identity_precedence_summary_before_load =
        identity_precedence_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    identity_precedence_control_plane.register_script_api(api);

    const auto identity_precedence_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment identity-precedence handoff thread");
    auto identity_precedence_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*identity_precedence_workbench,
                                              identity_precedence_delivery_bundle_json),
        "deserialize import-deployment delivery bundle identity-precedence handoff thread");
    require(identity_precedence_delivery_bundle.collaboration.has_value(),
            "identity-precedence import should preserve collaboration state from the package");
    const auto* identity_precedence_bundle_handoff_thread =
        find_thread_by_key(identity_precedence_delivery_bundle.collaboration.value(),
                           bundle_precedence_local_thread.thread_key);
    require(identity_precedence_bundle_handoff_thread != nullptr,
            "identity-precedence import should retarget the package handoff thread onto the stronger bundle-identity local key");
    require(identity_precedence_bundle_handoff_thread->thread_id == bundle_precedence_local_thread_id,
            "identity-precedence import should surface the stronger bundle-identity local handoff thread id in the returned bundle");
    require(find_thread_by_key(identity_precedence_delivery_bundle.collaboration.value(),
                               saved_review_apply_handoff_thread->thread_key) == nullptr,
            "identity-precedence import should not keep the original saved handoff key when the stronger local identity uses a different key");
    require(find_thread_by_key(identity_precedence_delivery_bundle.collaboration.value(),
                               delivery_precedence_local_thread.thread_key) == nullptr,
            "identity-precedence import should not retarget the package handoff thread onto the weaker delivery-path local key");

    const auto identity_precedence_live_collaboration =
        identity_precedence_control_plane.collaboration().snapshot();
    const auto* identity_precedence_live_bundle_thread =
        find_thread_by_key(identity_precedence_live_collaboration,
                           bundle_precedence_local_thread.thread_key);
    require(identity_precedence_live_bundle_thread != nullptr,
            "identity-precedence import should keep the stronger bundle-identity local handoff thread live");
    require(identity_precedence_live_bundle_thread->thread_id == bundle_precedence_local_thread_id,
            "identity-precedence import should merge onto the stronger bundle-identity local handoff thread id");
    require(identity_precedence_live_bundle_thread->bundle_id ==
                saved_review_apply_handoff_thread->bundle_id,
            "identity-precedence import should keep the merged handoff thread bound to the saved bundle");
    require(identity_precedence_live_bundle_thread->delivery_path ==
                saved_review_apply_handoff_thread->delivery_path,
            "identity-precedence import should restore the saved delivery path onto the stronger merged handoff thread");
    require(identity_precedence_live_bundle_thread->manifest_id ==
                saved_review_apply_handoff_thread->manifest_id,
            "identity-precedence import should restore the saved manifest_id onto the stronger merged handoff thread");
    require(identity_precedence_live_bundle_thread->deployment_id ==
                saved_review_apply_handoff_thread->deployment_id,
            "identity-precedence import should restore the saved deployment_id onto the stronger merged handoff thread");
    require(identity_precedence_live_bundle_thread->revision_id ==
                saved_review_apply_handoff_thread->revision_id,
            "identity-precedence import should restore the saved revision_id onto the stronger merged handoff thread");
    const auto* identity_precedence_bundle_local_comment =
        find_thread_entry_with_summary(identity_precedence_live_collaboration,
                                       identity_precedence_live_bundle_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Bundle identity precedence local delivery handoff stays merged");
    require(identity_precedence_bundle_local_comment != nullptr,
            "identity-precedence import should preserve the stronger local handoff comment");
    require_entry_refs(identity_precedence_live_collaboration,
                       identity_precedence_live_bundle_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Handoff,
                       saved_review_apply_handoff_entry->manifest_id,
                       saved_review_apply_handoff_entry->deployment_id,
                       saved_review_apply_handoff_entry->revision_id,
                       "identity-precedence import");

    const auto* identity_precedence_live_delivery_thread =
        find_thread_by_key(identity_precedence_live_collaboration,
                           delivery_precedence_local_thread.thread_key);
    require(identity_precedence_live_delivery_thread != nullptr,
            "identity-precedence import should preserve the weaker delivery-path local handoff thread");
    require(identity_precedence_live_delivery_thread->thread_id == delivery_precedence_local_thread_id,
            "identity-precedence import should keep the weaker delivery-path local handoff thread id unchanged");
    const auto* identity_precedence_delivery_local_comment =
        find_thread_entry_with_summary(identity_precedence_live_collaboration,
                                       identity_precedence_live_delivery_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Delivery path identity precedence local delivery handoff stays separate");
    require(identity_precedence_delivery_local_comment != nullptr,
            "identity-precedence import should preserve the weaker local delivery-path handoff comment");
    require(find_thread_entry(identity_precedence_live_collaboration,
                              identity_precedence_live_delivery_thread->thread_id,
                              WorkbenchCollaborationEntryKind::Handoff) == nullptr,
            "identity-precedence import should not add the imported handoff entry onto the weaker delivery-path local thread");
    require(find_thread_by_key(identity_precedence_live_collaboration,
                               saved_review_apply_handoff_thread->thread_key) == nullptr,
            "identity-precedence import should not leave a third handoff thread under the original saved key");
    require(identity_precedence_control_plane.collaboration().summary().thread_count ==
                identity_precedence_summary_before_load.thread_count +
                    static_cast<i64>(identity_precedence_delivery_bundle.collaboration->threads.size()) - 1,
            "identity-precedence import should reuse the stronger local handoff thread instead of adding a duplicate");
    require(identity_precedence_control_plane.collaboration().summary().entry_count ==
                identity_precedence_summary_before_load.entry_count +
                    static_cast<i64>(identity_precedence_delivery_bundle.collaboration->entries.size()),
            "identity-precedence import should append the package collaboration entries onto the stronger local handoff thread");

    registry.clear();

    auto same_rank_key_precedence_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane same_rank_key_precedence_control_plane(
        same_rank_key_precedence_workbench);
    InMemoryMetadataStore same_rank_key_precedence_metadata_store;
    same_rank_key_precedence_control_plane.attach_registry(&registry);
    same_rank_key_precedence_control_plane.attach_metadata_store(
        &same_rank_key_precedence_metadata_store);

    WorkbenchCollaborationThread same_key_bundle_local_thread =
        *saved_review_apply_handoff_thread;
    require(!same_key_bundle_local_thread.bundle_id.is_nil(),
            "same-rank-key-precedence setup should preserve a bundle_id on the original-key local handoff thread");
    same_key_bundle_local_thread.thread_id = {};
    same_key_bundle_local_thread.deployment_id = {};
    same_key_bundle_local_thread.manifest_id = {};
    same_key_bundle_local_thread.revision_id = {};
    same_key_bundle_local_thread.delivery_path.clear();
    same_key_bundle_local_thread.title = "Same Key Bundle Identity Local Delivery Handoff";
    same_key_bundle_local_thread.latest_summary =
        "Same-key bundle identity local delivery handoff stays merged";
    const auto same_key_bundle_local_thread_id =
        require_ok(same_rank_key_precedence_control_plane.collaboration().open_thread(
                       same_key_bundle_local_thread),
                   "open same-rank-key-precedence original-key bundle local handoff thread");
    require(same_key_bundle_local_thread_id != saved_review_apply_handoff_thread->thread_id,
            "same-rank-key-precedence setup should use a different local thread id than the saved package handoff thread");
    require_ok(
        same_rank_key_precedence_control_plane.collaboration().add_comment(
            same_key_bundle_local_thread_id,
            "local.qa",
            "Same-key bundle identity local delivery handoff stays merged",
            "Original-key delivery handoff should win when same-rank bundle identity matches multiple local threads"),
        "add same-rank-key-precedence original-key bundle local handoff comment");

    WorkbenchCollaborationThread newer_bundle_local_thread = *saved_review_apply_handoff_thread;
    newer_bundle_local_thread.thread_id = {};
    newer_bundle_local_thread.thread_key = "local.newer.bundle.identity.delivery_handoff";
    newer_bundle_local_thread.deployment_id = {};
    newer_bundle_local_thread.manifest_id = {};
    newer_bundle_local_thread.revision_id = {};
    newer_bundle_local_thread.delivery_path.clear();
    newer_bundle_local_thread.title = "Newer Bundle Identity Local Delivery Handoff";
    newer_bundle_local_thread.latest_summary =
        "Newer bundle identity local delivery handoff stays separate";
    const auto newer_bundle_local_thread_id =
        require_ok(same_rank_key_precedence_control_plane.collaboration().open_thread(
                       newer_bundle_local_thread),
                   "open same-rank-key-precedence newer bundle local handoff thread");
    require_ok(
        same_rank_key_precedence_control_plane.collaboration().add_comment(
            newer_bundle_local_thread_id,
            "local.qa",
            "Newer bundle identity local delivery handoff stays separate",
            "A newer different-key bundle identity match should not absorb the imported delivery handoff"),
        "add same-rank-key-precedence newer bundle local handoff comment");
    const auto same_key_bundle_local_thread_state =
        same_rank_key_precedence_control_plane.collaboration().thread(same_key_bundle_local_thread_id);
    require(same_key_bundle_local_thread_state.has_value(),
            "same-rank-key-precedence setup should keep the original-key local handoff thread");
    const auto newer_bundle_local_thread_state =
        same_rank_key_precedence_control_plane.collaboration().thread(newer_bundle_local_thread_id);
    require(newer_bundle_local_thread_state.has_value(),
            "same-rank-key-precedence setup should keep the newer different-key bundle local handoff thread");
    require(newer_bundle_local_thread_state->last_activity_ms >=
                same_key_bundle_local_thread_state->last_activity_ms,
            "same-rank-key-precedence setup should keep the newer different-key bundle local handoff thread at least as recent as the original-key local thread");
    const auto same_rank_key_precedence_summary_before_load =
        same_rank_key_precedence_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    same_rank_key_precedence_control_plane.register_script_api(api);

    const auto same_rank_key_precedence_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment same-rank-key-precedence handoff thread");
    auto same_rank_key_precedence_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*same_rank_key_precedence_workbench,
                                              same_rank_key_precedence_delivery_bundle_json),
        "deserialize import-deployment delivery bundle same-rank-key-precedence handoff thread");
    require(same_rank_key_precedence_delivery_bundle.collaboration.has_value(),
            "same-rank-key-precedence import should preserve collaboration state from the package");
    const auto* same_rank_key_precedence_bundle_handoff_thread =
        find_thread_by_key(same_rank_key_precedence_delivery_bundle.collaboration.value(),
                           saved_review_apply_handoff_thread->thread_key);
    require(same_rank_key_precedence_bundle_handoff_thread != nullptr,
            "same-rank-key-precedence import should keep the package handoff thread under the original key");
    require(same_rank_key_precedence_bundle_handoff_thread->thread_id ==
                same_key_bundle_local_thread_id,
            "same-rank-key-precedence import should surface the original-key local handoff thread id in the returned bundle");
    require(find_thread_by_key(same_rank_key_precedence_delivery_bundle.collaboration.value(),
                               newer_bundle_local_thread.thread_key) == nullptr,
            "same-rank-key-precedence import should not retarget the package handoff thread onto the newer different-key bundle match");

    const auto same_rank_key_precedence_live_collaboration =
        same_rank_key_precedence_control_plane.collaboration().snapshot();
    const auto* same_rank_key_precedence_live_same_key_thread =
        find_thread_by_key(same_rank_key_precedence_live_collaboration,
                           saved_review_apply_handoff_thread->thread_key);
    require(same_rank_key_precedence_live_same_key_thread != nullptr,
            "same-rank-key-precedence import should keep the original-key local handoff thread live");
    require(same_rank_key_precedence_live_same_key_thread->thread_id ==
                same_key_bundle_local_thread_id,
            "same-rank-key-precedence import should merge onto the original-key local handoff thread id");
    require(same_rank_key_precedence_live_same_key_thread->bundle_id ==
                saved_review_apply_handoff_thread->bundle_id,
            "same-rank-key-precedence import should keep the merged handoff thread bound to the saved bundle");
    require(same_rank_key_precedence_live_same_key_thread->delivery_path ==
                saved_review_apply_handoff_thread->delivery_path,
            "same-rank-key-precedence import should restore the saved delivery path onto the original-key merged handoff thread");
    const auto* same_rank_key_precedence_same_key_local_comment =
        find_thread_entry_with_summary(same_rank_key_precedence_live_collaboration,
                                       same_rank_key_precedence_live_same_key_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Same-key bundle identity local delivery handoff stays merged");
    require(same_rank_key_precedence_same_key_local_comment != nullptr,
            "same-rank-key-precedence import should preserve the original-key local handoff comment");
    require_entry_refs(same_rank_key_precedence_live_collaboration,
                       same_rank_key_precedence_live_same_key_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Handoff,
                       saved_review_apply_handoff_entry->manifest_id,
                       saved_review_apply_handoff_entry->deployment_id,
                       saved_review_apply_handoff_entry->revision_id,
                       "same-rank-key-precedence import");

    const auto* same_rank_key_precedence_live_newer_thread =
        find_thread_by_key(same_rank_key_precedence_live_collaboration,
                           newer_bundle_local_thread.thread_key);
    require(same_rank_key_precedence_live_newer_thread != nullptr,
            "same-rank-key-precedence import should preserve the newer different-key bundle local handoff thread");
    require(same_rank_key_precedence_live_newer_thread->thread_id == newer_bundle_local_thread_id,
            "same-rank-key-precedence import should keep the newer different-key bundle local handoff thread id unchanged");
    const auto* same_rank_key_precedence_newer_local_comment =
        find_thread_entry_with_summary(same_rank_key_precedence_live_collaboration,
                                       same_rank_key_precedence_live_newer_thread->thread_id,
                                       WorkbenchCollaborationEntryKind::Comment,
                                       "Newer bundle identity local delivery handoff stays separate");
    require(same_rank_key_precedence_newer_local_comment != nullptr,
            "same-rank-key-precedence import should preserve the newer different-key local handoff comment");
    require(find_thread_entry(same_rank_key_precedence_live_collaboration,
                              same_rank_key_precedence_live_newer_thread->thread_id,
                              WorkbenchCollaborationEntryKind::Handoff) == nullptr,
            "same-rank-key-precedence import should not add the imported handoff entry onto the newer different-key bundle local thread");
    require(same_rank_key_precedence_control_plane.collaboration().summary().thread_count ==
                same_rank_key_precedence_summary_before_load.thread_count +
                    static_cast<i64>(same_rank_key_precedence_delivery_bundle.collaboration->threads.size()) - 1,
            "same-rank-key-precedence import should reuse the original-key local handoff thread instead of adding a duplicate");
    require(same_rank_key_precedence_control_plane.collaboration().summary().entry_count ==
                same_rank_key_precedence_summary_before_load.entry_count +
                    static_cast<i64>(same_rank_key_precedence_delivery_bundle.collaboration->entries.size()),
            "same-rank-key-precedence import should append the package collaboration entries onto the original-key local handoff thread");

    registry.clear();

    auto collision_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane collision_control_plane(collision_workbench);
    InMemoryMetadataStore collision_metadata_store;
    collision_control_plane.attach_registry(&registry);
    collision_control_plane.attach_metadata_store(&collision_metadata_store);

    WorkbenchCollaborationThread local_collision_thread;
    local_collision_thread.thread_key = "smoke.review";
    local_collision_thread.title = "Local Smoke Review";
    local_collision_thread.actor = "local.qa";
    local_collision_thread.manifest_key = "smoke.layout";
    local_collision_thread.bundle_label = "Local Review Bundle";
    local_collision_thread.review_state = WorkbenchReviewState::Pending;
    local_collision_thread.latest_summary = "Local review stays open";
    const auto local_collision_thread_id =
        require_ok(collision_control_plane.collaboration().open_thread(local_collision_thread),
                   "open local collision review thread");
    require_ok(collision_control_plane.collaboration().add_comment(
                   local_collision_thread_id,
                   "local.qa",
                   "Local review stays open",
                   "Existing live review should survive delivery import"),
               "add local collision review comment");
    const auto collision_summary_before_load =
        collision_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    collision_control_plane.register_script_api(api);

    const auto collision_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment thread collision");
    auto collision_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*collision_workbench,
                                              collision_delivery_bundle_json),
        "deserialize import-deployment delivery bundle thread collision");
    require(collision_delivery_bundle.collaboration.has_value(),
            "thread-collision import should preserve collaboration state from the package");
    require(find_thread_by_key(collision_delivery_bundle.collaboration.value(),
                               "smoke.review") == nullptr,
            "thread-collision import should rename the imported smoke review thread away from the local key");

    const WorkbenchCollaborationThread* collision_imported_review_thread = nullptr;
    for (const auto& thread : collision_delivery_bundle.collaboration->threads) {
        if (thread.thread_key.rfind("smoke.review.imported.", 0) == 0 &&
            thread.manifest_id == saved_review_thread->manifest_id &&
            thread.deployment_id == saved_review_thread->deployment_id &&
            thread.revision_id == saved_review_thread->revision_id) {
            collision_imported_review_thread = &thread;
            break;
        }
    }
    require(collision_imported_review_thread != nullptr,
            "thread-collision import should expose the saved smoke review thread under a remapped key");
    require(collision_imported_review_thread->thread_key.rfind("smoke.review.imported.", 0) == 0,
            "thread-collision import should prefix the remapped review thread key with smoke.review.imported.");

    const auto collision_live_collaboration =
        collision_control_plane.collaboration().snapshot();
    const auto* collision_live_local_thread =
        find_thread_by_key(collision_live_collaboration, "smoke.review");
    require(collision_live_local_thread != nullptr,
            "thread-collision import should preserve the local smoke review thread");
    require(collision_live_local_thread->thread_id == local_collision_thread_id,
            "thread-collision import should keep the local smoke review thread id");
    require(collision_live_local_thread->title == "Local Smoke Review",
            "thread-collision import should keep the local smoke review title");
    require(collision_live_local_thread->review_state == WorkbenchReviewState::Pending,
            "thread-collision import should keep the local smoke review state");
    const auto* collision_live_local_comment =
        find_thread_entry(collision_live_collaboration,
                          collision_live_local_thread->thread_id,
                          WorkbenchCollaborationEntryKind::Comment);
    require(collision_live_local_comment != nullptr,
            "thread-collision import should preserve the local smoke review comment");
    require(collision_live_local_comment->summary == "Local review stays open",
            "thread-collision import should keep the local smoke review summary");

    const auto* collision_live_imported_thread =
        find_thread_by_key(collision_live_collaboration,
                           collision_imported_review_thread->thread_key);
    require(collision_live_imported_thread != nullptr,
            "thread-collision import should add the remapped smoke review thread to the live controller");
    require(collision_live_imported_thread->thread_id != collision_live_local_thread->thread_id,
            "thread-collision import should keep local and imported review threads distinct");
    require(collision_live_imported_thread->manifest_id == saved_review_thread->manifest_id,
            "thread-collision import should preserve the saved review thread manifest_id on the remapped thread");
    require(collision_live_imported_thread->deployment_id == saved_review_thread->deployment_id,
            "thread-collision import should preserve the saved review thread deployment_id on the remapped thread");
    require(collision_live_imported_thread->revision_id == saved_review_thread->revision_id,
            "thread-collision import should preserve the saved review thread revision_id on the remapped thread");
    require_entry_refs(collision_live_collaboration,
                       collision_live_imported_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Comment,
                       saved_review_comment->manifest_id,
                       saved_review_comment->deployment_id,
                       saved_review_comment->revision_id,
                       "thread-collision import");
    require_entry_refs(collision_live_collaboration,
                       collision_live_imported_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "thread-collision import");
    require_entry_refs(collision_live_collaboration,
                       collision_live_imported_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "thread-collision import");
    require(collision_control_plane.collaboration().summary().thread_count ==
                collision_summary_before_load.thread_count +
                    static_cast<i64>(collision_delivery_bundle.collaboration->threads.size()),
            "thread-collision import should add the package collaboration thread count on top of the local thread set");
    require(collision_control_plane.collaboration().summary().entry_count ==
                collision_summary_before_load.entry_count +
                    static_cast<i64>(collision_delivery_bundle.collaboration->entries.size()),
            "thread-collision import should add the package collaboration entry count on top of the local entry set");

    auto ordinal_collision_workbench = std::make_shared<Workbench>();
    WorkbenchControlPlane ordinal_collision_control_plane(ordinal_collision_workbench);
    InMemoryMetadataStore ordinal_collision_metadata_store;
    ordinal_collision_control_plane.attach_registry(&registry);
    ordinal_collision_control_plane.attach_metadata_store(&ordinal_collision_metadata_store);

    WorkbenchCollaborationThread ordinal_local_thread = local_collision_thread;
    ordinal_local_thread.title = "Ordinal Local Smoke Review";
    ordinal_local_thread.latest_summary = "Ordinal local review stays open";
    const auto ordinal_local_thread_id =
        require_ok(ordinal_collision_control_plane.collaboration().open_thread(ordinal_local_thread),
                   "open ordinal local collision review thread");
    require_ok(ordinal_collision_control_plane.collaboration().add_comment(
                   ordinal_local_thread_id,
                   "local.qa",
                   "Ordinal local review stays open",
                   "Existing live review should survive ordinal delivery import"),
               "add ordinal local collision review comment");

    const std::string occupied_imported_key =
        imported_thread_collision_key(*saved_review_thread);
    WorkbenchCollaborationThread occupied_imported_thread;
    occupied_imported_thread.thread_key = occupied_imported_key;
    occupied_imported_thread.title = "Occupied Imported Slot";
    occupied_imported_thread.actor = "local.qa";
    occupied_imported_thread.manifest_key = "smoke.layout";
    occupied_imported_thread.bundle_label = "Occupied Imported Bundle";
    occupied_imported_thread.review_state = WorkbenchReviewState::Pending;
    occupied_imported_thread.latest_summary = "Occupied imported suffix stays local";
    const auto occupied_imported_thread_id =
        require_ok(ordinal_collision_control_plane.collaboration().open_thread(occupied_imported_thread),
                   "open occupied imported collision thread");
    require_ok(ordinal_collision_control_plane.collaboration().add_comment(
                   occupied_imported_thread_id,
                   "local.qa",
                   "Occupied imported suffix stays local",
                   "Pre-existing remap slot should force an ordinal suffix"),
               "add occupied imported collision comment");
    const auto ordinal_collision_summary_before_load =
        ordinal_collision_control_plane.collaboration().summary();

    api.clear();
    api.register_builtins();
    ordinal_collision_control_plane.register_script_api(api);

    const auto ordinal_collision_delivery_bundle_json = require_string(
        api.call("workbench.load_delivery_package",
                 {review_apply_saved_path, false, false}),
        "load_delivery_package import_deployment ordinal thread collision");
    auto ordinal_collision_delivery_bundle = require_ok(
        deserialize_workbench_delivery_bundle(*ordinal_collision_workbench,
                                              ordinal_collision_delivery_bundle_json),
        "deserialize import-deployment delivery bundle ordinal thread collision");
    require(ordinal_collision_delivery_bundle.collaboration.has_value(),
            "ordinal thread-collision import should preserve collaboration state from the package");
    require(find_thread_by_key(ordinal_collision_delivery_bundle.collaboration.value(),
                               occupied_imported_key) == nullptr,
            "ordinal thread-collision import should not reuse the occupied first imported-key candidate");
    const std::string ordinal_imported_key = occupied_imported_key + ".2";
    const auto* ordinal_imported_review_thread =
        find_thread_by_key(ordinal_collision_delivery_bundle.collaboration.value(),
                           ordinal_imported_key);
    require(ordinal_imported_review_thread != nullptr,
            "ordinal thread-collision import should append .2 when the first imported-key candidate is occupied");
    require(ordinal_imported_review_thread->manifest_id == saved_review_thread->manifest_id,
            "ordinal thread-collision import should preserve the saved review thread manifest_id on the remapped thread");
    require(ordinal_imported_review_thread->deployment_id == saved_review_thread->deployment_id,
            "ordinal thread-collision import should preserve the saved review thread deployment_id on the remapped thread");
    require(ordinal_imported_review_thread->revision_id == saved_review_thread->revision_id,
            "ordinal thread-collision import should preserve the saved review thread revision_id on the remapped thread");

    const auto ordinal_live_collaboration =
        ordinal_collision_control_plane.collaboration().snapshot();
    const auto* ordinal_live_local_thread =
        find_thread_by_key(ordinal_live_collaboration, "smoke.review");
    require(ordinal_live_local_thread != nullptr,
            "ordinal thread-collision import should preserve the local smoke review thread");
    require(ordinal_live_local_thread->thread_id == ordinal_local_thread_id,
            "ordinal thread-collision import should keep the local smoke review thread id");
    require(ordinal_live_local_thread->title == "Ordinal Local Smoke Review",
            "ordinal thread-collision import should keep the local smoke review title");
    const auto* ordinal_live_occupied_imported_thread =
        find_thread_by_key(ordinal_live_collaboration, occupied_imported_key);
    require(ordinal_live_occupied_imported_thread != nullptr,
            "ordinal thread-collision import should preserve the occupied imported-key thread");
    require(ordinal_live_occupied_imported_thread->thread_id == occupied_imported_thread_id,
            "ordinal thread-collision import should keep the occupied imported-key thread id");
    require(ordinal_live_occupied_imported_thread->title == "Occupied Imported Slot",
            "ordinal thread-collision import should keep the occupied imported-key thread title");
    const auto* ordinal_live_imported_thread =
        find_thread_by_key(ordinal_live_collaboration, ordinal_imported_key);
    require(ordinal_live_imported_thread != nullptr,
            "ordinal thread-collision import should add the .2 remapped review thread to the live controller");
    require(ordinal_live_imported_thread->thread_id != ordinal_live_local_thread->thread_id,
            "ordinal thread-collision import should keep the .2 remapped review thread distinct from the local thread");
    require(ordinal_live_imported_thread->thread_id != ordinal_live_occupied_imported_thread->thread_id,
            "ordinal thread-collision import should keep the .2 remapped review thread distinct from the occupied imported-key thread");
    require_entry_refs(ordinal_live_collaboration,
                       ordinal_live_imported_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Comment,
                       saved_review_comment->manifest_id,
                       saved_review_comment->deployment_id,
                       saved_review_comment->revision_id,
                       "ordinal thread-collision import");
    require_entry_refs(ordinal_live_collaboration,
                       ordinal_live_imported_thread->thread_id,
                       WorkbenchCollaborationEntryKind::Automation,
                       saved_review_automation->manifest_id,
                       saved_review_automation->deployment_id,
                       saved_review_automation->revision_id,
                       "ordinal thread-collision import");
    require_entry_refs(ordinal_live_collaboration,
                       ordinal_live_imported_thread->thread_id,
                       WorkbenchCollaborationEntryKind::ReviewDecision,
                       saved_review_decision->manifest_id,
                       saved_review_decision->deployment_id,
                       saved_review_decision->revision_id,
                       "ordinal thread-collision import");
    require(ordinal_collision_control_plane.collaboration().summary().thread_count ==
                ordinal_collision_summary_before_load.thread_count +
                    static_cast<i64>(ordinal_collision_delivery_bundle.collaboration->threads.size()),
            "ordinal thread-collision import should add the package collaboration thread count on top of the local thread set");
    require(ordinal_collision_control_plane.collaboration().summary().entry_count ==
                ordinal_collision_summary_before_load.entry_count +
                    static_cast<i64>(ordinal_collision_delivery_bundle.collaboration->entries.size()),
            "ordinal thread-collision import should add the package collaboration entry count on top of the local entry set");

    control_plane.attach_task_queue(&task_queue);
    const bool started_retry_runner = !control_plane.session().task_runner().running();
    if (started_retry_runner) {
        require_ok(control_plane.start_background_processing(),
                   "start background processing for retry_task script smoke");
    }

    auto retry_attempts = std::make_shared<i32>(0);
    const auto make_retry_task = [retry_attempts]() -> AutoTaskPtr {
        return std::make_shared<LambdaTask>(
            "Script Retry Task",
            [retry_attempts](CancelTokenPtr) -> Result<void> {
                ++(*retry_attempts);
                if (*retry_attempts == 1) {
                    return Status::internal("script retry smoke failure",
                                            "workbench_control_plane_script_api_smoke");
                }
                return {};
            });
    };

    WorkbenchTaskStateInfo retry_task_state;
    retry_task_state.name = "Script Retry Task";
    retry_task_state.batch_key = "script.retry.batch";
    retry_task_state.retryable = true;
    const auto retry_task_id =
        require_ok(control_plane.session().automation_bridge().enqueue_task(make_retry_task(),
                                                                            retry_task_state,
                                                                            make_retry_task),
                   "enqueue retryable script automation task");
    require_ok(control_plane.session().task_runner().wait_until_idle(2000),
               "wait for retryable script automation task first attempt");

    const auto failed_retry_task =
        require_ok(control_plane.session().task_state(retry_task_id),
                   "query failed retryable script automation task");
    require(failed_retry_task.state == WorkbenchTaskState::Failed,
            "retryable script automation task should fail on the first attempt");
    require(*retry_attempts == 1,
            "retryable script automation task should execute exactly once before retry");

    const auto retry_thread_key =
        std::string("automation.script_retry_batch.") + retry_task_id.to_string();
    const auto retry_snapshot_before = control_plane.collaboration().snapshot();
    const auto* retry_thread_before = find_thread_by_key(retry_snapshot_before, retry_thread_key);
    require(retry_thread_before != nullptr,
            "retryable script automation task should publish an automation collaboration thread");

    const auto retry_entries_before =
        control_plane.collaboration().entries_for_thread(retry_thread_before->thread_id);
    i32 retry_automation_entries_before = 0;
    for (const auto& entry : retry_entries_before) {
        if (entry.kind == WorkbenchCollaborationEntryKind::Automation) {
            ++retry_automation_entries_before;
        }
    }
    require(retry_automation_entries_before == 3,
            "failed retryable script automation task should publish queued, running, and failed automation entries");

    const auto retry_task_json = require_string(
        api.call("workbench.retry_task", {retry_task_id.to_string()}),
        "retry_task");
    require_contains(retry_task_json,
                     "\"task_id\":\"" + retry_task_id.to_string() + "\"",
                     "retry_task should return the retried task id");
    require_contains(retry_task_json,
                     "\"state\":\"queued\"",
                     "retry_task should immediately requeue the failed task");
    require_contains(retry_task_json,
                     "\"retryable\":true",
                     "retry_task should preserve the retryable flag");

    const auto completed_retry_task_json = require_string(
        api.call("workbench.wait_task", {retry_task_id.to_string(), 2000}),
        "wait_task after retry_task");
    require_contains(completed_retry_task_json,
                     "\"state\":\"completed\"",
                     "wait_task should observe the retried task completion");
    require(*retry_attempts == 2,
            "retry_task should execute the retryable script automation task exactly twice");

    const auto retry_snapshot_after = control_plane.collaboration().snapshot();
    const auto* retry_thread_after = find_thread_by_key(retry_snapshot_after, retry_thread_key);
    require(retry_thread_after != nullptr,
            "retry_task should preserve the automation collaboration thread");
    require(retry_thread_after->thread_id == retry_thread_before->thread_id,
            "retry_task should reuse the existing automation collaboration thread");
    require(retry_thread_after->latest_summary == "Completed automation task Script Retry Task",
            "retry_task should update the automation thread summary to the completed state");

    const auto retry_entries_after =
        control_plane.collaboration().entries_for_thread(retry_thread_after->thread_id);
    i32 retry_automation_entries_after = 0;
    bool found_requeued_entry = false;
    bool found_completed_entry = false;
    for (const auto& entry : retry_entries_after) {
        if (entry.kind != WorkbenchCollaborationEntryKind::Automation) {
            continue;
        }
        ++retry_automation_entries_after;
        if (entry.detail.find("task_requeued") != std::string::npos) {
            found_requeued_entry = true;
        }
        if (entry.summary == "Completed automation task Script Retry Task") {
            found_completed_entry = true;
        }
    }
    require(retry_automation_entries_after == retry_automation_entries_before + 3,
            "retry_task should append queued, running, and completed automation entries");
    require(found_requeued_entry,
            "retry_task should append an automation collaboration entry describing the requeue");
    require(found_completed_entry,
            "retry_task should append an automation collaboration entry describing completion");

    if (started_retry_runner) {
        require_ok(control_plane.stop_background_processing(true),
                   "stop background processing after retry_task script smoke");
    }
    control_plane.attach_task_queue(nullptr);

    fs::remove_all(temp_root, ec);
    registry.clear();

    std::cout << "workbench_control_plane_script_api_smoke_ok" << std::endl;
    return 0;
}
