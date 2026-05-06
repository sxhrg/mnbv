#include "hola/core/lifecycle_kernel.h"
#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/ui/workbench_session.h"

#include <cstdlib>
#include <iostream>
#include <memory>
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

const WorkbenchBridgeState* find_bridge(const std::vector<WorkbenchBridgeState>& bridges,
                                        std::string_view endpoint) {
    for (const auto& bridge : bridges) {
        if (bridge.endpoint == endpoint) {
            return &bridge;
        }
    }
    return nullptr;
}

const core::SessionWorkspaceEntry* find_workspace_entry(
    const std::vector<core::SessionWorkspaceEntry>& entries,
    std::string_view binding_key) {
    for (const auto& entry : entries) {
        if (entry.binding_key == binding_key) {
            return &entry;
        }
    }
    return nullptr;
}

WorkbenchSurfaceBridgeSpec make_bridge_spec(std::string_view endpoint_key) {
    WorkbenchSurfaceBridgeSpec spec;
    spec.contract.contract_key = std::string(endpoint_key) + ".contract";
    spec.contract.display_name = std::string(endpoint_key) + " bridge";
    spec.contract.endpoint_key = std::string(endpoint_key);
    spec.contract.target_module = "project";
    spec.contract.capabilities =
        WorkbenchBridgeCapability::ReadProject | WorkbenchBridgeCapability::AuditMirror;
    return spec;
}

WorkbenchSurfaceDescriptor make_surface(std::string_view panel_key,
                                        std::string_view binding_key,
                                        std::string_view title) {
    WorkbenchSurfaceDescriptor descriptor;
    descriptor.binding_key = std::string(binding_key);
    descriptor.primary_path = "workbench/" + std::string(panel_key) + ".hola";
    descriptor.recovery_path = "recovery/" + std::string(panel_key) + ".hola.autosave";
    descriptor.cache.primary_path = descriptor.primary_path;
    descriptor.cache.recovery_path = descriptor.recovery_path;
    descriptor.cache.modified = false;
    descriptor.cache.restore_on_launch = true;
    descriptor.panel.panel_key = std::string(panel_key);
    descriptor.panel.title = std::string(title);
    return descriptor;
}

} // namespace

int main() {
    ObjectRegistry::instance().clear();

    WorkbenchOptions workbench_options;
    workbench_options.workspace_key = "surface_atomic";
    auto workbench = std::make_shared<Workbench>(workbench_options);

    WorkbenchSessionOptions session_options;
    session_options.workspace_key = "surface_atomic";
    session_options.lifecycle_surface = "hola.workbench.surface.atomic";

    WorkbenchSession session(workbench, session_options);

    InMemoryMetadataStore metadata_store;
    core::LifecycleKernel lifecycle;

    session.attach_metadata_store(&metadata_store);
    session.attach_lifecycle_kernel(&lifecycle);

    auto baseline_surface = make_surface("alpha", "alpha.binding", "Alpha");
    baseline_surface.bridges.push_back(make_bridge_spec("alpha.bridge.original"));

    const StableId alpha_id =
        require_ok(session.register_surface(baseline_surface), "register baseline surface");

    const auto* baseline_panel_ptr = workbench->panel(alpha_id);
    require(baseline_panel_ptr != nullptr, "baseline panel should exist");
    const WorkbenchPanelState baseline_panel = *baseline_panel_ptr;

    const auto baseline_binding_opt = session.binding_by_key("alpha.binding");
    require(baseline_binding_opt.has_value(), "baseline binding should exist");
    const WorkbenchWorkspaceBinding baseline_binding = baseline_binding_opt.value();

    const auto baseline_snapshot =
        require_ok(workbench->capture_snapshot("surface_atomic_baseline"),
                   "capture baseline snapshot");
    const auto baseline_bridges = workbench->bridges();
    require(baseline_bridges.size() == 1, "baseline should contain one bridge");
    require(find_bridge(baseline_bridges, "alpha.bridge.original") != nullptr,
            "baseline original bridge missing");

    require(require_metadata_string(metadata_store,
                                    alpha_id,
                                    "ui.workbench.session.binding_key",
                                    "read baseline binding metadata") == "alpha.binding",
            "baseline binding metadata mismatch");

    const auto baseline_entries = lifecycle.workspace_entries_for_module("ui");
    require(find_workspace_entry(baseline_entries, "alpha.binding") != nullptr,
            "baseline lifecycle entry missing");
    require(find_workspace_entry(baseline_entries, "alpha.binding.updated") == nullptr,
            "baseline should not have updated lifecycle entry");

    auto invalid_update = make_surface("alpha", "alpha.binding.updated", "Alpha Updated");
    invalid_update.initial_placement = WorkbenchDockPlacement::Right;
    invalid_update.relative_panel_key = "alpha";
    invalid_update.bridges.push_back(make_bridge_spec("alpha.bridge.updated"));

    auto update_result = session.register_surface(invalid_update);
    require(!update_result.ok(), "self-relative surface update should fail");
    require_status_code(update_result.error(),
                        StatusCode::InvalidArgument,
                        "self-relative surface update should fail with invalid_argument");
    require_contains(update_result.error().to_string(),
                     "panel cannot split relative to itself",
                     "surface update should preserve original failure reason");

    const auto* restored_panel = workbench->panel(alpha_id);
    require(restored_panel != nullptr, "panel should still exist after rollback");
    require(restored_panel->title == baseline_panel.title,
            "panel title should roll back after failed update");
    require(restored_panel->lifecycle == baseline_panel.lifecycle,
            "panel lifecycle should roll back after failed update");
    require(restored_panel->dock_node_id == baseline_panel.dock_node_id,
            "panel dock node should roll back after failed update");
    require(restored_panel->focused == baseline_panel.focused,
            "panel focus should roll back after failed update");

    auto restored_binding = session.binding_by_key("alpha.binding");
    require(restored_binding.has_value(), "original binding should still exist after rollback");
    require(restored_binding->panel_id == alpha_id, "restored binding panel mismatch");
    require(restored_binding->entry_id == baseline_binding.entry_id,
            "binding entry id should be preserved");
    require(restored_binding->binding_key == baseline_binding.binding_key,
            "binding key should roll back after failed update");
    require(restored_binding->surface == baseline_binding.surface,
            "binding surface should roll back after failed update");
    require(!session.binding_by_key("alpha.binding.updated").has_value(),
            "mutated binding key should not survive rollback");
    require(session.bindings().size() == 1, "rollback should preserve binding count");

    require(require_metadata_string(metadata_store,
                                    alpha_id,
                                    "ui.workbench.session.binding_key",
                                    "read restored binding metadata") == "alpha.binding",
            "binding metadata should roll back after failed update");

    const auto restored_entries = lifecycle.workspace_entries_for_module("ui");
    require(find_workspace_entry(restored_entries, "alpha.binding") != nullptr,
            "original lifecycle entry should survive rollback");
    require(find_workspace_entry(restored_entries, "alpha.binding.updated") == nullptr,
            "mutated lifecycle entry should be removed on rollback");

    const auto restored_bridges = workbench->bridges();
    require(restored_bridges.size() == baseline_bridges.size(),
            "bridge count should roll back after failed update");
    require(find_bridge(restored_bridges, "alpha.bridge.original") != nullptr,
            "original bridge should survive rollback");
    require(find_bridge(restored_bridges, "alpha.bridge.updated") == nullptr,
            "mutated bridge should not survive rollback");

    const auto restored_snapshot =
        require_ok(workbench->capture_snapshot("surface_atomic_restored"),
                   "capture restored snapshot");
    require(restored_snapshot.revision == baseline_snapshot.revision,
            "layout revision should roll back after failed update");
    require(restored_snapshot.root_dock_node_id == baseline_snapshot.root_dock_node_id,
            "root dock node should roll back after failed update");
    require(restored_snapshot.dock_nodes.size() == baseline_snapshot.dock_nodes.size(),
            "dock tree shape should roll back after failed update");

    std::cout << "workbench_surface_registration_atomic_smoke_ok" << std::endl;
    return 0;
}
