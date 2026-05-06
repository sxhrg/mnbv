#include "hola/ui/workbench_manifest.h"
#include "hola/ui/workbench_session.h"

#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <variant>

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

const WorkbenchAuditRecord* find_audit(const std::vector<WorkbenchAuditRecord>& audits,
                                       std::string_view category,
                                       std::string_view action) {
    for (auto it = audits.rbegin(); it != audits.rend(); ++it) {
        if (it->category == category && it->action == action) {
            return &(*it);
        }
    }
    return nullptr;
}

const WorkbenchDockNodeState* find_node(const WorkbenchLayoutSnapshot& snapshot,
                                        const StableId& node_id) {
    for (const auto& node : snapshot.dock_nodes) {
        if (node.id == node_id) {
            return &node;
        }
    }
    return nullptr;
}

const WorkbenchPanelState* find_panel(const WorkbenchLayoutSnapshot& snapshot,
                                      const StableId& panel_id) {
    for (const auto& panel : snapshot.panels) {
        if (panel.id == panel_id) {
            return &panel;
        }
    }
    return nullptr;
}

std::vector<std::string> panel_keys_for_node(const WorkbenchLayoutSnapshot& snapshot,
                                             const StableId& node_id) {
    std::vector<std::string> keys;
    const auto* node = find_node(snapshot, node_id);
    if (node == nullptr) {
        return keys;
    }

    keys.reserve(node->panel_ids.size());
    for (const auto& panel_id : node->panel_ids) {
        const auto* panel = find_panel(snapshot, panel_id);
        if (panel != nullptr) {
            keys.push_back(panel->panel_key);
        }
    }
    return keys;
}

WorkbenchManifestSurface make_surface(std::string_view panel_key,
                                      std::string_view title,
                                      WorkbenchDockPlacement placement,
                                      std::string_view relative_panel_key = {}) {
    WorkbenchManifestSurface surface;
    surface.panel.panel_key = std::string(panel_key);
    surface.panel.title = std::string(title);
    surface.binding_key = std::string(panel_key);
    surface.initial_placement = placement;
    surface.relative_panel_key = std::string(relative_panel_key);
    return surface;
}

WorkbenchManifest make_manifest_v1() {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.non_destructive";
    manifest.display_name = "Smoke Non Destructive";
    manifest.workspace_key = "manifest_smoke";
    manifest.manifest_version = SemanticVersion{1, 0, 0};
    manifest.policy.non_destructive = true;
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;
    manifest.surfaces.push_back(make_surface("alpha", "Alpha", WorkbenchDockPlacement::Root));
    manifest.surfaces.push_back(make_surface("beta",
                                             "Beta",
                                             WorkbenchDockPlacement::Right,
                                             "alpha"));
    return manifest;
}

WorkbenchManifest make_manifest_v2() {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.non_destructive";
    manifest.display_name = "Smoke Non Destructive";
    manifest.workspace_key = "manifest_smoke";
    manifest.manifest_version = SemanticVersion{1, 1, 0};
    manifest.policy.non_destructive = true;
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;
    manifest.surfaces.push_back(make_surface("beta", "Beta", WorkbenchDockPlacement::Root));
    manifest.surfaces.push_back(make_surface("gamma",
                                             "Gamma",
                                             WorkbenchDockPlacement::Right,
                                             "beta"));
    return manifest;
}

WorkbenchSurfaceBridgeSpec make_plugin_bridge_spec(std::string_view endpoint_key) {
    WorkbenchSurfaceBridgeSpec bridge;
    bridge.contract.endpoint_key = std::string(endpoint_key);
    bridge.contract.channel = WorkbenchBridgeChannel::Plugin;
    bridge.contract.capabilities =
        WorkbenchBridgeCapability::PluginHost | WorkbenchBridgeCapability::AuditMirror;
    return bridge;
}

const WorkbenchBridgeState* find_bridge_by_endpoint(const std::vector<WorkbenchBridgeState>& bridges,
                                                    std::string_view endpoint) {
    for (const auto& bridge : bridges) {
        if (bridge.endpoint == endpoint) {
            return &bridge;
        }
    }
    return nullptr;
}

WorkbenchManifest make_plugin_manifest() {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.plugin_manifest";
    manifest.display_name = "Smoke Plugin Manifest";
    manifest.workspace_key = "manifest_smoke";
    manifest.plugin_key = "plugin.smoke";
    manifest.manifest_version = SemanticVersion{1, 0, 0};
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;

    auto plugin_surface = make_surface("plugin_panel",
                                       "Plugin Panel",
                                       WorkbenchDockPlacement::Root);
    plugin_surface.bridges.push_back(make_plugin_bridge_spec("plugin.host"));
    manifest.surfaces.push_back(std::move(plugin_surface));
    return manifest;
}

WorkbenchManifest make_out_of_order_nested_manifest() {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.out_of_order_nested";
    manifest.display_name = "Smoke Out Of Order Nested";
    manifest.workspace_key = "manifest_smoke";
    manifest.manifest_version = SemanticVersion{1, 0, 0};
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;

    manifest.surfaces.push_back(make_surface("gamma",
                                             "Gamma",
                                             WorkbenchDockPlacement::Right,
                                             "beta"));
    manifest.surfaces.back().split_ratio = 0.4f;
    manifest.surfaces.push_back(make_surface("beta",
                                             "Beta",
                                             WorkbenchDockPlacement::Right,
                                             "alpha"));
    manifest.surfaces.back().split_ratio = 0.4f;
    manifest.surfaces.push_back(make_surface("alpha", "Alpha", WorkbenchDockPlacement::Root));
    return manifest;
}

WorkbenchManifest make_blocked_plugin_manifest() {
    auto manifest = make_plugin_manifest();
    manifest.manifest_key = "smoke.plugin_manifest.blocked";
    manifest.display_name = "Smoke Blocked Plugin Manifest";
    manifest.surfaces.front().panel.panel_key = "blocked_plugin_panel";
    manifest.surfaces.front().panel.title = "Blocked Plugin Panel";
    manifest.surfaces.front().binding_key = "blocked_plugin_panel";
    manifest.surfaces.front().panel.policy.allow_plugin_bridge = false;
    manifest.surfaces.front().bridges.front().contract.endpoint_key = "plugin.blocked";
    return manifest;
}

WorkbenchManifest make_plugin_lower_scope_manifest() {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.plugin_manifest.lower_scope";
    manifest.display_name = "Smoke Plugin Manifest Lower Scope";
    manifest.workspace_key = "manifest_smoke";
    manifest.manifest_version = SemanticVersion{1, 0, 0};
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;

    auto panel_scope_surface = make_surface("plugin_panel_scope_panel",
                                            "Plugin Panel Scope Panel",
                                            WorkbenchDockPlacement::Root);
    panel_scope_surface.panel.plugin_key = "plugin.panel";
    panel_scope_surface.bridges.push_back(make_plugin_bridge_spec("plugin.panel.inherited"));
    manifest.surfaces.push_back(std::move(panel_scope_surface));

    auto bridge_scope_surface = make_surface("plugin_bridge_scope_panel",
                                             "Plugin Bridge Scope Panel",
                                             WorkbenchDockPlacement::Right,
                                             "plugin_panel_scope_panel");
    auto explicit_bridge = make_plugin_bridge_spec("plugin.bridge.explicit");
    explicit_bridge.contract.plugin_key = "plugin.bridge";
    bridge_scope_surface.bridges.push_back(std::move(explicit_bridge));
    manifest.surfaces.push_back(std::move(bridge_scope_surface));
    return manifest;
}

WorkbenchManifest make_tab_order_manifest() {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.tab_order";
    manifest.display_name = "Smoke Tab Order";
    manifest.workspace_key = "manifest_smoke";
    manifest.manifest_version = SemanticVersion{1, 0, 0};
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;

    auto alpha = make_surface("alpha", "Alpha", WorkbenchDockPlacement::Root);
    alpha.panel.focused = true;
    manifest.surfaces.push_back(std::move(alpha));

    auto beta = make_surface("beta", "Beta", WorkbenchDockPlacement::Tab, "alpha");
    beta.tab_index = 0;
    manifest.surfaces.push_back(std::move(beta));

    auto gamma = make_surface("gamma", "Gamma", WorkbenchDockPlacement::Tab, "alpha");
    gamma.tab_index = 1;
    manifest.surfaces.push_back(std::move(gamma));

    return manifest;
}

WorkbenchManifest make_closed_lifecycle_manifest(const SemanticVersion& version, bool close_beta) {
    WorkbenchManifest manifest;
    manifest.manifest_key = "smoke.closed_lifecycle";
    manifest.display_name = "Smoke Closed Lifecycle";
    manifest.workspace_key = "manifest_smoke";
    manifest.manifest_version = version;
    manifest.policy.non_destructive = true;
    manifest.policy.auto_run_diagnostics = false;
    manifest.policy.capture_governance_bundle = false;

    manifest.surfaces.push_back(make_surface("alpha", "Alpha", WorkbenchDockPlacement::Root));

    auto beta = make_surface("beta", "Beta", WorkbenchDockPlacement::Right, "alpha");
    beta.panel.lifecycle = close_beta ? WorkbenchPanelLifecycle::Closed
                                      : WorkbenchPanelLifecycle::Docked;
    beta.panel.focused = !close_beta;
    manifest.surfaces.push_back(std::move(beta));
    return manifest;
}

} // namespace

int main() {
    {
        auto workbench =
            std::make_shared<Workbench>(WorkbenchOptions{.workspace_key = "manifest_smoke"});

        WorkbenchSessionOptions session_options;
        session_options.workspace_key = "manifest_smoke";
        WorkbenchSession session(workbench, session_options);
        WorkbenchManifestController controller(&session);

        const auto deployment_v1 =
            require_ok(controller.apply_manifest(make_manifest_v1()), "apply manifest v1");
        require(deployment_v1.manifest_version == SemanticVersion{1, 0, 0},
                "v1 deployment version mismatch");
        require(deployment_v1.panel_ids.size() == 2, "v1 should register two panels");

        const auto* alpha_before = workbench->panel_by_key("alpha");
        const auto* beta_before = workbench->panel_by_key("beta");
        require(alpha_before != nullptr, "alpha should exist after v1");
        require(beta_before != nullptr, "beta should exist after v1");
        const StableId alpha_id = alpha_before->id;
        const StableId beta_id = beta_before->id;

        const auto deployment_v2 =
            require_ok(controller.apply_manifest(make_manifest_v2()), "apply manifest v2");
        require(deployment_v2.manifest_version == SemanticVersion{1, 1, 0},
                "v2 deployment version mismatch");
        require(deployment_v2.panel_ids.size() == 2, "v2 should expose two active panels");

        const auto* alpha_after = workbench->panel_by_key("alpha");
        const auto* beta_after = workbench->panel_by_key("beta");
        const auto* gamma_after = workbench->panel_by_key("gamma");
        require(alpha_after != nullptr, "alpha should be retained after non-destructive reconcile");
        require(beta_after != nullptr, "beta should remain after v2");
        require(gamma_after != nullptr, "gamma should exist after v2");

        require(alpha_after->id == alpha_id, "alpha should retain the same panel id");
        require(beta_after->id == beta_id, "beta should retain the same panel id");
        require(alpha_after->lifecycle == WorkbenchPanelLifecycle::Suspended,
                "alpha should be retired into suspended lifecycle");
        require(!alpha_after->visible, "alpha should be hidden after retirement");
        require(alpha_after->dock_node_id.is_nil(),
                "alpha should be detached from the active dock tree after retirement");
        require(alpha_after->governance.deployment_id == deployment_v1.deployment_id,
                "retired alpha should keep the previous deployment governance stamp");
        require(beta_after->governance.deployment_id == deployment_v2.deployment_id,
                "active beta should receive the latest deployment governance stamp");
        require(gamma_after->governance.deployment_id == deployment_v2.deployment_id,
                "new gamma should receive the latest deployment governance stamp");
        require(beta_after->governance.manifest_version == "1.1.0",
                "active beta should expose the latest manifest version");
        require(gamma_after->governance.revision_id == deployment_v2.revision_id,
                "new gamma should expose the latest revision id");

        const auto alpha_binding = session.binding_by_key("alpha");
        require(alpha_binding.has_value(),
                "alpha binding should remain so non-destructive retirement keeps lifecycle linkage");
        require(alpha_binding->panel_id == alpha_id, "alpha binding should still reference alpha");

        const auto bindings = session.bindings();
        require(bindings.size() == 3,
                "session should keep retired alpha alongside active beta and gamma bindings");

        const auto latest_deployment = controller.latest_deployment();
        require(latest_deployment.has_value(), "latest deployment should exist");
        require(latest_deployment->deployment_id == deployment_v2.deployment_id,
                "latest deployment should match v2");

        const auto audits = workbench->audit_records();
        const auto* reconcile_audit = find_audit(audits, "manifest", "reconcile");
        require(reconcile_audit != nullptr, "non-destructive reconcile audit should be emitted");
        require_contains(reconcile_audit->message,
                         "non-destructively by retiring 1 stale panels",
                         "reconcile audit should describe retirement");

        std::cout << "deployment_v2=" << deployment_v2.deployment_id.to_string() << std::endl;
        std::cout << "bindings=" << bindings.size() << std::endl;
        std::cout << "reconcile_audit=" << reconcile_audit->message << std::endl;
    }

    {
        auto workbench =
            std::make_shared<Workbench>(WorkbenchOptions{.workspace_key = "manifest_smoke"});

        WorkbenchSessionOptions session_options;
        session_options.workspace_key = "manifest_smoke";
        WorkbenchSession session(workbench, session_options);
        WorkbenchManifestController controller(&session);

        const auto deployment_v1 =
            require_ok(controller.apply_manifest(
                           make_closed_lifecycle_manifest(SemanticVersion{1, 0, 0}, false)),
                       "apply closed-lifecycle manifest v1");
        require(deployment_v1.panel_ids.size() == 2,
                "closed-lifecycle manifest v1 should deploy two panels");

        const auto* beta_open = workbench->panel_by_key("beta");
        require(beta_open != nullptr, "closed-lifecycle manifest v1 should create beta");
        const StableId beta_id = beta_open->id;
        require(beta_open->lifecycle == WorkbenchPanelLifecycle::Docked,
                "closed-lifecycle manifest v1 should keep beta docked");
        require(!beta_open->dock_node_id.is_nil(),
                "closed-lifecycle manifest v1 should attach beta to the dock tree");

        const auto deployment_v2 =
            require_ok(controller.apply_manifest(
                           make_closed_lifecycle_manifest(SemanticVersion{1, 1, 0}, true)),
                       "apply closed-lifecycle manifest v2");
        require(deployment_v2.panel_ids.size() == 2,
                "closed-lifecycle manifest v2 should keep two managed panels");

        const auto* alpha_after_close = workbench->panel_by_key("alpha");
        const auto* beta_closed = workbench->panel_by_key("beta");
        require(alpha_after_close != nullptr, "closed-lifecycle manifest should keep alpha");
        require(beta_closed != nullptr, "closed-lifecycle manifest should keep beta");
        require(beta_closed->id == beta_id,
                "closed-lifecycle manifest should preserve beta panel identity");
        require(beta_closed->lifecycle == WorkbenchPanelLifecycle::Closed,
                "closed-lifecycle manifest should close beta");
        require(beta_closed->dock_node_id.is_nil(),
                "closed-lifecycle manifest should detach closed beta from the dock tree");
        require(!beta_closed->visible,
                "closed-lifecycle manifest should hide closed beta");
        require(!beta_closed->focused,
                "closed-lifecycle manifest should clear focus from closed beta");

        const auto closed_snapshot =
            require_ok(workbench->capture_snapshot("closed_lifecycle"),
                       "capture closed-lifecycle snapshot");
        const auto closed_root_panel_keys =
            panel_keys_for_node(closed_snapshot, closed_snapshot.root_dock_node_id);
        require(closed_root_panel_keys.size() == 1 &&
                    closed_root_panel_keys.front() == "alpha",
                "closed-lifecycle manifest should leave only alpha in the active dock tree");

        const auto deployment_v3 =
            require_ok(controller.apply_manifest(
                           make_closed_lifecycle_manifest(SemanticVersion{1, 2, 0}, false)),
                       "apply closed-lifecycle manifest v3");
        require(deployment_v3.panel_ids.size() == 2,
                "closed-lifecycle manifest v3 should redeploy two active panels");

        const auto* beta_reopened = workbench->panel_by_key("beta");
        require(beta_reopened != nullptr, "closed-lifecycle manifest v3 should keep beta");
        require(beta_reopened->id == beta_id,
                "closed-lifecycle manifest should reuse beta panel identity when reopening");
        require(beta_reopened->lifecycle == WorkbenchPanelLifecycle::Docked,
                "closed-lifecycle manifest should reopen beta into docked lifecycle");
        require(beta_reopened->visible,
                "closed-lifecycle manifest should show beta after reopening");
        require(!beta_reopened->dock_node_id.is_nil(),
                "closed-lifecycle manifest should reattach beta to the dock tree");

        const auto reopened_snapshot =
            require_ok(workbench->capture_snapshot("closed_lifecycle_reopened"),
                       "capture reopened closed-lifecycle snapshot");
        const auto* beta_reopened_node = find_node(reopened_snapshot, beta_reopened->dock_node_id);
        require(beta_reopened_node != nullptr,
                "reopened closed-lifecycle snapshot should expose beta node");
        require(beta_reopened_node->parent_id == reopened_snapshot.root_dock_node_id,
                "reopened beta should rejoin the active split under the root");
        require(reopened_snapshot.focused_panel_id == beta_reopened->id,
                "reopened beta should become the focused panel when requested");
    }

    {
        auto invalid_plugin_manifest = make_plugin_manifest();
        invalid_plugin_manifest.plugin_key.clear();
        auto validation = validate_workbench_manifest(invalid_plugin_manifest);
        require(!validation.ok(), "plugin bridge manifest without plugin_key should fail validation");
        require_contains(validation.error().message(),
                         "plugin bridge contract requires plugin_key",
                         "plugin bridge validation should require plugin_key inheritance source");
    }

    {
        auto workbench =
            std::make_shared<Workbench>(WorkbenchOptions{.workspace_key = "manifest_smoke"});

        WorkbenchSessionOptions session_options;
        session_options.workspace_key = "manifest_smoke";
        WorkbenchSession session(workbench, session_options);
        WorkbenchManifestController controller(&session);

        const auto deployment =
            require_ok(controller.apply_manifest(make_out_of_order_nested_manifest()),
                       "apply out-of-order nested manifest");
        require(deployment.panel_ids.size() == 3,
                "out-of-order nested manifest should deploy three panels");

        const auto* alpha = workbench->panel_by_key("alpha");
        const auto* beta = workbench->panel_by_key("beta");
        const auto* gamma = workbench->panel_by_key("gamma");
        require(alpha != nullptr, "out-of-order nested manifest should create alpha");
        require(beta != nullptr, "out-of-order nested manifest should create beta");
        require(gamma != nullptr, "out-of-order nested manifest should create gamma");

        const auto snapshot =
            require_ok(workbench->capture_snapshot("out_of_order_nested"),
                       "capture out-of-order nested snapshot");
        const auto* alpha_node = find_node(snapshot, alpha->dock_node_id);
        const auto* beta_node = find_node(snapshot, beta->dock_node_id);
        const auto* gamma_node = find_node(snapshot, gamma->dock_node_id);
        require(alpha_node != nullptr, "alpha dock node should be present in snapshot");
        require(beta_node != nullptr, "beta dock node should be present in snapshot");
        require(gamma_node != nullptr, "gamma dock node should be present in snapshot");
        require(alpha_node->parent_id == snapshot.root_dock_node_id,
                "alpha should remain attached to the root split");
        require(beta_node->parent_id == gamma_node->parent_id,
                "beta and gamma should share the nested split created from beta-relative docking");
        require(!beta_node->parent_id.is_nil() && beta_node->parent_id != snapshot.root_dock_node_id,
                "beta/gamma nested split should sit below the root split");
    }

    {
        auto workbench =
            std::make_shared<Workbench>(WorkbenchOptions{.workspace_key = "manifest_smoke"});

        WorkbenchSessionOptions session_options;
        session_options.workspace_key = "manifest_smoke";
        WorkbenchSession session(workbench, session_options);
        WorkbenchManifestController controller(&session);

        const auto manifest_json =
            require_ok(serialize_workbench_manifest(make_tab_order_manifest()),
                       "serialize tab-order manifest");
        require_contains(manifest_json,
                         "\"tab_index\":0",
                         "serialized manifest should persist the first tab_index");
        require_contains(manifest_json,
                         "\"tab_index\":1",
                         "serialized manifest should persist the second tab_index");

        const auto parsed_manifest =
            require_ok(deserialize_workbench_manifest(manifest_json),
                       "deserialize tab-order manifest");
        require(parsed_manifest.surfaces.size() == 3,
                "parsed tab-order manifest should keep three surfaces");
        require(parsed_manifest.surfaces[1].tab_index == 0,
                "parsed tab-order manifest should keep beta tab_index");
        require(parsed_manifest.surfaces[2].tab_index == 1,
                "parsed tab-order manifest should keep gamma tab_index");

        const auto deployment =
            require_ok(controller.apply_manifest(parsed_manifest), "apply tab-order manifest");
        require(deployment.panel_ids.size() == 3,
                "tab-order manifest should deploy three panels");

        const auto snapshot =
            require_ok(workbench->capture_snapshot("tab_order"), "capture tab-order snapshot");
        const auto root_panel_keys =
            panel_keys_for_node(snapshot, snapshot.root_dock_node_id);
        require(root_panel_keys.size() == 3,
                "tab-order manifest should keep all panels in the root tab group");
        require(root_panel_keys[0] == "beta",
                "beta should be inserted at tab index 0");
        require(root_panel_keys[1] == "gamma",
                "gamma should be inserted at tab index 1");
        require(root_panel_keys[2] == "alpha",
                "alpha should be shifted to the trailing tab slot");

        const auto* alpha = workbench->panel_by_key("alpha");
        const auto* gamma = workbench->panel_by_key("gamma");
        const auto* root = find_node(snapshot, snapshot.root_dock_node_id);
        require(alpha != nullptr, "tab-order manifest should keep alpha");
        require(gamma != nullptr, "tab-order manifest should keep gamma");
        require(root != nullptr, "tab-order manifest root node should exist");
        require(snapshot.focused_panel_id == alpha->id,
                "explicit tab reordering should preserve the focused root panel");
        require(root->active_panel_id == gamma->id,
                "last tab_index placement should become the active tab in the stack");
    }

    {
        auto workbench =
            std::make_shared<Workbench>(WorkbenchOptions{.workspace_key = "manifest_smoke"});
        auto& registry = ObjectRegistry::instance();
        registry.clear();
        InMemoryMetadataStore metadata_store;

        WorkbenchSessionOptions session_options;
        session_options.workspace_key = "manifest_smoke";
        WorkbenchSession session(workbench, session_options);
        session.attach_registry(&registry);
        session.attach_metadata_store(&metadata_store);
        WorkbenchManifestController controller(&session);

        const auto plugin_deployment =
            require_ok(controller.apply_manifest(make_plugin_manifest()), "apply plugin manifest");
        require(plugin_deployment.bridge_ids.size() == 1,
                "plugin manifest should deploy one plugin bridge");
        require(controller.deployment(plugin_deployment.deployment_id).has_value(),
                "deployment lookup should return the applied deployment");

        const auto* plugin_panel = workbench->panel_by_key("plugin_panel");
        require(plugin_panel != nullptr, "plugin manifest should register the plugin panel");
        require(plugin_panel->plugin_key == "plugin.smoke",
                "plugin manifest should inherit manifest plugin_key onto the panel");
        require(plugin_panel->governance.manifest_id == plugin_deployment.manifest_id,
                "plugin panel governance should reference the manifest id");
        require(plugin_panel->governance.deployment_id == plugin_deployment.deployment_id,
                "plugin panel governance should reference the deployment id");
        require(plugin_panel->governance.revision_id == plugin_deployment.revision_id,
                "plugin panel governance should reference the revision id");
        require(plugin_panel->governance.manifest_key == plugin_deployment.manifest_key,
                "plugin panel governance should expose the manifest key");
        require(plugin_panel->governance.manifest_version ==
                    plugin_deployment.manifest_version.to_string(),
                "plugin panel governance should expose the manifest version");
        require(plugin_panel->governance.applied_at_ms == plugin_deployment.applied_at_ms,
                "plugin panel governance should mirror deployment apply time");

        const auto plugin_binding = session.binding_by_key("plugin_panel");
        require(plugin_binding.has_value(), "plugin manifest should sync the plugin binding");
        require(plugin_binding->panel_id == plugin_panel->id,
                "plugin binding should target the deployed plugin panel");

        const auto plugin_bridges = workbench->bridges_for_panel(plugin_panel->id);
        require(plugin_bridges.size() == 1,
                "plugin manifest should register one bridge for the plugin panel");
        auto plugin_contract = require_ok(decode_workbench_bridge_contract(plugin_bridges.front()),
                                          "decode plugin bridge contract");
        require(plugin_contract.plugin_key == "plugin.smoke",
                "plugin bridge should inherit manifest plugin_key");
        require(plugin_contract.target_module == "plugin",
                "plugin bridge should default target_module to plugin");
        require(plugin_contract.workspace_key == "manifest_smoke",
                "plugin bridge should inherit session workspace key");
        const auto deployment_object =
            registry.find<WorkbenchManifestDeployment>(plugin_deployment.deployment_id);
        require(deployment_object != nullptr,
                "deployment should be registered as a first-class runtime object");
        require(deployment_object->manifest_key == plugin_deployment.manifest_key,
                "deployment runtime object should preserve manifest identity");
        require(deployment_object->revision_id == plugin_deployment.revision_id,
                "deployment runtime object should preserve revision identity");
        require(require_metadata_string(metadata_store,
                                       plugin_deployment.deployment_id,
                                       "ui.workbench.manifest.object_kind",
                                       "deployment object kind metadata") == "deployment",
                "deployment metadata should expose object kind");
        require(require_metadata_string(metadata_store,
                                       plugin_deployment.deployment_id,
                                       "ui.workbench.manifest.manifest_key",
                                       "deployment manifest key metadata") == "smoke.plugin_manifest",
                "deployment metadata should expose manifest key");
        require(require_metadata_string(metadata_store,
                                       plugin_deployment.deployment_id,
                                       "ui.workbench.manifest.version",
                                       "deployment version metadata") == "1.0.0",
                "deployment metadata should expose manifest version");
        require(require_metadata_i64(metadata_store,
                                     plugin_deployment.deployment_id,
                                     "ui.workbench.manifest.panel_count",
                                     "deployment panel count metadata") == 1,
                "deployment metadata should expose panel count");
        require(require_metadata_i64(metadata_store,
                                     plugin_deployment.deployment_id,
                                     "ui.workbench.manifest.bridge_count",
                                     "deployment bridge count metadata") == 1,
                "deployment metadata should expose bridge count");
        require(require_metadata_i64(metadata_store,
                                     plugin_deployment.deployment_id,
                                     "ui.workbench.manifest.task_count",
                                     "deployment task count metadata") == 0,
                "deployment metadata should expose task count");
        require(require_metadata_string(metadata_store,
                                       plugin_panel->id,
                                       "ui.workbench.manifest.manifest_id",
                                       "panel manifest id metadata") ==
                    plugin_deployment.manifest_id.to_string(),
                "panel metadata should mirror the manifest id");
        require(require_metadata_string(metadata_store,
                                       plugin_panel->id,
                                       "ui.workbench.manifest.deployment_id",
                                       "panel deployment id metadata") ==
                    plugin_deployment.deployment_id.to_string(),
                "panel metadata should mirror the deployment id");
        require(require_metadata_string(metadata_store,
                                       plugin_panel->id,
                                       "ui.workbench.manifest.revision_id",
                                       "panel revision id metadata") ==
                    plugin_deployment.revision_id.to_string(),
                "panel metadata should mirror the revision id");
        require(require_metadata_string(metadata_store,
                                       plugin_panel->id,
                                       "ui.workbench.manifest.manifest_key",
                                       "panel manifest key metadata") ==
                    plugin_deployment.manifest_key,
                "panel metadata should mirror the manifest key");
        require(require_metadata_string(metadata_store,
                                       plugin_panel->id,
                                       "ui.workbench.manifest.version",
                                       "panel manifest version metadata") ==
                    plugin_deployment.manifest_version.to_string(),
                "panel metadata should mirror the manifest version");

        std::cout << "plugin_bridge=" << plugin_bridges.front().id.to_string() << std::endl;
        std::cout << "plugin_key=" << plugin_contract.plugin_key << std::endl;
        std::cout << "deployment_object=" << deployment_object->deployment_id.to_string()
                  << std::endl;
    }

    {
        auto workbench =
            std::make_shared<Workbench>(WorkbenchOptions{.workspace_key = "manifest_smoke"});

        WorkbenchSessionOptions session_options;
        session_options.workspace_key = "manifest_smoke";
        WorkbenchSession session(workbench, session_options);
        WorkbenchManifestController controller(&session);

        const auto lower_scope_deployment =
            require_ok(controller.apply_manifest(make_plugin_lower_scope_manifest()),
                       "apply plugin lower-scope manifest");
        require(lower_scope_deployment.bridge_ids.size() == 2,
                "plugin lower-scope manifest should deploy two plugin bridges");

        const auto* panel_scope_panel = workbench->panel_by_key("plugin_panel_scope_panel");
        require(panel_scope_panel != nullptr,
                "plugin lower-scope manifest should register the panel-scope panel");
        require(panel_scope_panel->plugin_key == "plugin.panel",
                "panel-scope plugin_key should apply without a manifest plugin_key");
        const auto panel_scope_bridges = workbench->bridges_for_panel(panel_scope_panel->id);
        require(panel_scope_bridges.size() == 1,
                "panel-scope panel should deploy one inherited plugin bridge");
        const auto* panel_scope_bridge =
            find_bridge_by_endpoint(panel_scope_bridges, "plugin.panel.inherited");
        require(panel_scope_bridge != nullptr,
                "panel-scope bridge should be present after lower-scope deployment");
        auto panel_scope_contract =
            require_ok(decode_workbench_bridge_contract(*panel_scope_bridge),
                       "decode panel-scope plugin bridge contract");
        require(panel_scope_contract.plugin_key == "plugin.panel",
                "plugin bridge should inherit panel-scope plugin_key without manifest scope");

        const auto* bridge_scope_panel = workbench->panel_by_key("plugin_bridge_scope_panel");
        require(bridge_scope_panel != nullptr,
                "plugin lower-scope manifest should register the bridge-scope panel");
        require(bridge_scope_panel->plugin_key.empty(),
                "bridge-scope panel should stay empty when only the bridge defines plugin_key");
        const auto bridge_scope_bridges = workbench->bridges_for_panel(bridge_scope_panel->id);
        require(bridge_scope_bridges.size() == 1,
                "bridge-scope panel should deploy one explicit plugin bridge");
        const auto* bridge_scope_bridge =
            find_bridge_by_endpoint(bridge_scope_bridges, "plugin.bridge.explicit");
        require(bridge_scope_bridge != nullptr,
                "bridge-scope bridge should be present after lower-scope deployment");
        auto bridge_scope_contract =
            require_ok(decode_workbench_bridge_contract(*bridge_scope_bridge),
                       "decode bridge-scope plugin bridge contract");
        require(bridge_scope_contract.plugin_key == "plugin.bridge",
                "explicit bridge plugin_key should validate without manifest or panel scope");
    }

    {
        auto workbench =
            std::make_shared<Workbench>(WorkbenchOptions{.workspace_key = "manifest_smoke"});

        WorkbenchSessionOptions session_options;
        session_options.workspace_key = "manifest_smoke";
        WorkbenchSession session(workbench, session_options);
        WorkbenchManifestController controller(&session);

        auto blocked_status = controller.apply_manifest(make_blocked_plugin_manifest());
        require(!blocked_status.ok(),
                "blocked plugin manifest should fail when panel disallows plugin bridges");
        require(blocked_status.error().code() == StatusCode::FailedPrecondition,
                "blocked plugin manifest should fail with failed_precondition");
        require_contains(blocked_status.error().message(),
                         "panel does not allow plugin bridges",
                         "blocked plugin manifest should report plugin bridge policy failure");
        require(workbench->panel_by_key("blocked_plugin_panel") == nullptr,
                "failed plugin manifest should roll back the blocked panel");
        require(session.binding_by_key("blocked_plugin_panel").has_value() == false,
                "failed plugin manifest should roll back the blocked binding");
        require(workbench->bridges().empty(),
                "failed plugin manifest should not leave behind plugin bridges");
        require(!controller.latest_deployment().has_value(),
                "failed plugin manifest should not publish a deployment");
    }

    std::cout << "workbench_manifest_non_destructive_smoke_ok" << std::endl;
    return 0;
}
