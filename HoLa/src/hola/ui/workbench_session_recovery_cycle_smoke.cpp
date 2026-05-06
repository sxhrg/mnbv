#include "hola/automation/task_queue.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/core/path_utils.h"
#include "hola/ui/workbench_bridge.h"
#include "hola/ui/workbench_report.h"
#include "hola/ui/workbench_session.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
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

void require_ok(Result<void> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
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

WorkbenchDockNodeState* find_node(WorkbenchLayoutSnapshot& snapshot, const StableId& node_id) {
    for (auto& node : snapshot.dock_nodes) {
        if (node.id == node_id) {
            return &node;
        }
    }
    return nullptr;
}

bool has_rebuild_action(const WorkbenchRecoveryPlan& plan) {
    for (const auto& action : plan.actions) {
        if (action.kind == WorkbenchRecoveryActionKind::RebuildDockTree) {
            return true;
        }
    }
    return false;
}

bool has_retry_action(const WorkbenchRecoveryPlan& plan, const StableId& task_id) {
    for (const auto& action : plan.actions) {
        if (action.kind == WorkbenchRecoveryActionKind::RetryTask &&
            action.subject_id == task_id) {
            return true;
        }
    }
    return false;
}

const WorkbenchAuditRecord* find_audit(const std::vector<WorkbenchAuditRecord>& audits,
                                       WorkbenchAuditSeverity severity,
                                       WorkbenchObjectKind object_kind,
                                       const StableId& object_id,
                                       std::string_view category,
                                       std::string_view action) {
    for (const auto& audit : audits) {
        if (audit.severity != severity || audit.object_kind != object_kind ||
            audit.object_id != object_id || audit.category != category ||
            audit.action != action) {
            continue;
        }
        return &audit;
    }
    return nullptr;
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

WorkbenchSurfaceBridgeSpec make_bridge_spec(std::string_view panel_key) {
    WorkbenchSurfaceBridgeSpec spec;
    spec.target_object_id = StableId::generate();
    spec.contract.contract_key = std::string(panel_key) + ".contract";
    spec.contract.display_name = std::string(panel_key) + " Bridge";
    spec.contract.endpoint_key = std::string(panel_key) + ".bridge";
    spec.contract.capabilities =
        WorkbenchBridgeCapability::AuditMirror | WorkbenchBridgeCapability::DiagnosticsRecover;
    spec.contract.tags = {"smoke", std::string(panel_key)};
    spec.contract.metadata_keys = {"ui.workbench.session.metadata_json"};
    return spec;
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
    descriptor.tags = {"smoke", std::string(panel_key)};
    descriptor.bridges.push_back(make_bridge_spec(panel_key));
    return descriptor;
}

} // namespace

int main() {
    const std::filesystem::path bundle_path = "workbench_session_recovery_cycle_smoke.json";
    const std::string expected_bundle_path = path::normalize(bundle_path.string());
    std::filesystem::remove(std::filesystem::path(expected_bundle_path));

    ObjectRegistry& registry = ObjectRegistry::instance();
    registry.clear();

    WorkbenchOptions workbench_options;
    workbench_options.workspace_key = "session_recovery_smoke";
    auto workbench = std::make_shared<Workbench>(workbench_options);

    WorkbenchSessionOptions session_options;
    session_options.workspace_key = "session_recovery_smoke";
    session_options.lifecycle_surface = "hola.workbench.session";
    WorkbenchSession session(workbench, session_options);

    InMemoryMetadataStore metadata_store;
    core::LifecycleKernel lifecycle;
    TaskQueue queue;
    session.attach_registry(&registry);
    session.attach_metadata_store(&metadata_store);
    session.attach_lifecycle_kernel(&lifecycle);
    session.attach_task_queue(&queue);
    require_ok(session.start_background_processing(), "start recovery smoke background processing");

    auto alpha = make_surface("alpha",
                              "Alpha",
                              "alpha.panel",
                              "projects/alpha.hola",
                              "recovery/alpha.hola.autosave");
    const StableId alpha_id = require_ok(session.register_surface(alpha), "register alpha surface");

    auto beta = make_surface("beta",
                             "Beta",
                             "beta.panel",
                             "projects/beta.hola",
                             "recovery/beta.hola.autosave");
    beta.modified = true;
    const StableId beta_id = require_ok(session.register_surface(beta), "register beta surface");

    auto floating = make_surface("floating_only",
                                 "Floating Only",
                                 "floating.panel",
                                 "projects/floating.hola",
                                 "recovery/floating.hola.autosave");
    floating.panel.focused = true;
    floating.panel.policy.dockable = false;
    floating.panel.policy.floatable = true;
    const StableId floating_id =
        require_ok(session.register_surface(floating), "register floating surface");

    auto suspended = make_surface("suspended_only",
                                  "Suspended Only",
                                  "suspended.panel",
                                  "projects/suspended.hola",
                                  "recovery/suspended.hola.autosave");
    suspended.panel.policy.dockable = false;
    suspended.panel.policy.floatable = false;
    const StableId suspended_id =
        require_ok(session.register_surface(suspended), "register suspended surface");

    auto closed = make_surface("closed_only",
                               "Closed Only",
                               "closed.panel",
                               "projects/closed.hola",
                               "recovery/closed.hola.autosave");
    closed.panel.lifecycle = WorkbenchPanelLifecycle::Closed;
    closed.panel.focused = true;
    const StableId closed_id =
        require_ok(session.register_surface(closed), "register closed surface");

    const auto* floating_registered = workbench->panel(floating_id);
    const auto* suspended_registered = workbench->panel(suspended_id);
    const auto* closed_registered = workbench->panel(closed_id);
    require(floating_registered != nullptr, "registered floating surface should exist");
    require(suspended_registered != nullptr, "registered suspended surface should exist");
    require(closed_registered != nullptr, "registered closed surface should exist");
    require(floating_registered->lifecycle == WorkbenchPanelLifecycle::Floating,
            "session should register non-dockable floatable surface as floating");
    require(floating_registered->dock_node_id.is_nil(),
            "registered floating surface should not attach to dock tree");
    require(suspended_registered->lifecycle == WorkbenchPanelLifecycle::Suspended,
            "session should register non-dockable non-floatable surface as suspended");
    require(suspended_registered->dock_node_id.is_nil(),
            "registered suspended surface should not attach to dock tree");
    require(closed_registered->lifecycle == WorkbenchPanelLifecycle::Closed,
            "session should register closed lifecycle surfaces as closed");
    require(closed_registered->dock_node_id.is_nil(),
            "registered closed surface should not attach to dock tree");
    require(!closed_registered->visible,
            "registered closed surface should start hidden");
    require(!closed_registered->focused,
            "registered closed surface should not keep focus");

    require(registry.contains(workbench->id()), "registry should contain workbench");
    require(registry.contains(alpha_id), "registry should contain alpha panel");
    require(registry.contains(beta_id), "registry should contain beta panel");
    require(registry.contains(floating_id), "registry should contain floating panel");
    require(registry.contains(suspended_id), "registry should contain suspended panel");
    require(registry.contains(closed_id), "registry should contain closed panel");
    require(workbench->bridges().size() == 5, "workbench should register five smoke bridges");

    const auto initial_bindings = session.bindings();
    require(initial_bindings.size() == 5, "session should expose five bindings");
    require(lifecycle.workspace_entries_for_surface("hola.workbench.panel").size() == 5,
            "lifecycle should store five workspace entries");
    require(require_metadata_i64(metadata_store,
                                 workbench->id(),
                                 "ui.workbench.session.binding_count",
                                 "metadata binding count") == 5,
            "metadata binding count mismatch");
    require(lifecycle.session_fact("ui.workbench.binding_count") == "5",
            "lifecycle binding count fact mismatch");
    require(lifecycle.session_fact("ui.workbench.surface") == "hola.workbench.session",
            "lifecycle surface fact mismatch");
    require(lifecycle.session_fact("ui.workbench.workspace_key") == "session_recovery_smoke",
            "lifecycle workspace key fact mismatch");

    auto retry_attempts = std::make_shared<i32>(0);
    const auto make_retry_task = [retry_attempts]() -> AutoTaskPtr {
        return std::make_shared<LambdaTask>(
            "Retry Once Task",
            [retry_attempts](CancelTokenPtr) -> Result<void> {
                ++(*retry_attempts);
                if (*retry_attempts == 1) {
                    return Status::internal("retry-once smoke failure",
                                            "workbench_session_recovery_cycle_smoke");
                }
                return {};
            });
    };

    WorkbenchTaskStateInfo retry_task_state;
    retry_task_state.name = "Retry Once Task";
    retry_task_state.batch_key = "recovery.retry";
    retry_task_state.scope_panel_ids = {alpha_id};
    retry_task_state.retryable = true;
    const StableId retry_task_id = require_ok(
        session.automation_bridge().enqueue_task(make_retry_task(),
                                                 retry_task_state,
                                                 make_retry_task),
        "enqueue retryable automation task");

    require_ok(session.task_runner().wait_until_idle(2000),
               "wait for retryable automation task first attempt");
    const auto failed_task = require_ok(session.task_state(retry_task_id),
                                        "query failed retryable automation task");
    require(failed_task.state == WorkbenchTaskState::Failed,
            "retryable automation task should fail on the first attempt");
    require(*retry_attempts == 1,
            "retryable automation task should execute exactly once before recovery");

    auto snapshot =
        require_ok(workbench->capture_snapshot("session_recovery_corruption"), "capture smoke snapshot");
    auto* root = find_node(snapshot, snapshot.root_dock_node_id);
    require(root != nullptr, "snapshot root node missing");

    auto* alpha_panel = find_panel(snapshot, "alpha");
    auto* beta_panel = find_panel(snapshot, "beta");
    auto* floating_panel = find_panel(snapshot, "floating_only");
    auto* suspended_panel = find_panel(snapshot, "suspended_only");
    auto* closed_panel = find_panel(snapshot, "closed_only");
    require(alpha_panel != nullptr, "alpha panel missing from snapshot");
    require(beta_panel != nullptr, "beta panel missing from snapshot");
    require(floating_panel != nullptr, "floating panel missing from snapshot");
    require(suspended_panel != nullptr, "suspended panel missing from snapshot");
    require(closed_panel != nullptr, "closed panel missing from snapshot");

    const StableId original_root_id = root->id;
    const StableId orphan_node_id = StableId::generate();

    root->panel_ids = {alpha_id, floating_id, suspended_id};
    root->active_panel_id = floating_id;

    floating_panel->lifecycle = WorkbenchPanelLifecycle::Docked;
    beta_panel->dock_node_id = orphan_node_id;
    floating_panel->dock_node_id = StableId::generate();
    suspended_panel->lifecycle = WorkbenchPanelLifecycle::Docked;
    suspended_panel->dock_node_id = original_root_id;
    alpha_panel->dock_node_id = original_root_id;

    WorkbenchDockNodeState orphan_node;
    orphan_node.id = orphan_node_id;
    orphan_node.kind = WorkbenchDockNodeKind::Stack;
    orphan_node.parent_id = StableId::generate();
    snapshot.dock_nodes.push_back(orphan_node);
    snapshot.focused_panel_id = floating_id;

    require_ok(workbench->restore_snapshot(snapshot, false), "restore corrupted snapshot");

    const auto diagnostic_before = workbench->diagnose();
    require(!diagnostic_before.healthy(), "corrupted dock tree should not be healthy");
    const auto recovery_before = workbench->build_recovery_plan(diagnostic_before);
    require(has_rebuild_action(recovery_before), "recovery plan should rebuild dock tree");
    require(has_retry_action(recovery_before, retry_task_id),
            "recovery plan should retry the failed automation task");

    require_ok(session.stop_background_processing(false),
               "pause recovery smoke background processing before preflight failure");
    session.attach_task_queue(nullptr);
    const auto blocked_cycle =
        require_ok(session.run_recovery_cycle(true, "session_recovery_preflight_blocked"),
                   "run blocked recovery cycle");
    require(blocked_cycle.apply_requested, "blocked recovery cycle should record apply request");
    require(!blocked_cycle.apply_status.ok(),
            "blocked recovery cycle should fail when retry preflight fails");
    require(blocked_cycle.apply_status.code() == StatusCode::FailedPrecondition,
            "blocked recovery cycle should fail with failed_precondition");
    require_contains(blocked_cycle.apply_status.message(),
                     "recovery task retry preflight failed",
                     "blocked recovery cycle should report retry preflight failure");
    require(!blocked_cycle.recovery_applied,
            "blocked recovery cycle should not mark recovery applied");
    require(blocked_cycle.dock_tree_recovery.has_value(),
            "blocked recovery cycle should retain planned dock tree diff");
    require(blocked_cycle.dock_tree_recovery->rebuild_planned,
            "blocked recovery cycle should keep rebuild planned");
    require(!blocked_cycle.dock_tree_recovery->rebuild_executed,
            "blocked recovery cycle should not execute dock rebuild");
    require(blocked_cycle.dock_tree_recovery->before.root_dock_node_id == original_root_id,
            "blocked recovery cycle should capture the corrupted root before recovery");
    const auto blocked_snapshot =
        require_ok(workbench->capture_snapshot("session_recovery_preflight_blocked"),
                   "capture blocked recovery snapshot");
    require(blocked_snapshot.root_dock_node_id == original_root_id,
            "blocked recovery cycle must not rebuild the dock root before retry preflight passes");
    require(!workbench->diagnose().healthy(),
            "blocked recovery cycle should leave the corrupted workbench for a later retry");
    require(session.revisions().empty(),
            "blocked recovery cycle should not append a recovery revision");
    require(lifecycle.session_fact("ui.workbench.recovery.last_status").find(
                "failed_precondition") != std::string::npos,
            "blocked recovery cycle should publish failed lifecycle status");

    session.attach_task_queue(&queue);
    require_ok(session.start_background_processing(),
               "restart recovery smoke background processing after preflight failure");

    const i64 stale_layout_revision = workbench->layout_revision();
    require(stale_layout_revision > 0, "layout revision should advance after restore");
    for (const auto& binding : session.bindings()) {
        require(binding.layout_revision < stale_layout_revision,
                "bindings should be stale before recovery sync");
    }
    const auto audit_count_before_recovery = workbench->audit_records().size();

    i32 binding_signal_count = 0;
    i32 revision_signal_count = 0;
    i32 recovery_signal_count = 0;
    std::vector<WorkbenchWorkspaceBinding> binding_events;
    std::vector<WorkbenchGovernanceRevision> revision_events;
    std::vector<WorkbenchRecoveryCycle> recovery_events;

    session.on_binding_changed.connect([&](const WorkbenchWorkspaceBinding& binding) {
        ++binding_signal_count;
        binding_events.push_back(binding);
    });
    session.on_revision_committed.connect([&](const WorkbenchGovernanceRevision& revision) {
        ++revision_signal_count;
        revision_events.push_back(revision);
    });
    session.on_recovery_cycle_completed.connect([&](const WorkbenchRecoveryCycle& cycle) {
        ++recovery_signal_count;
        recovery_events.push_back(cycle);
    });

    const auto cycle = require_ok(
        session.run_recovery_cycle(true, "session_recovery_smoke", bundle_path.string()),
        "run recovery cycle");
    require_ok(cycle.apply_status, "recovery cycle apply status");

    require(cycle.apply_requested, "recovery cycle should record apply request");
    require(cycle.recovery_applied, "recovery cycle should apply recovery");
    require(cycle.bundle_path == expected_bundle_path, "recovery cycle bundle path mismatch");
    require(path::is_file(cycle.bundle_path), "recovery bundle should be persisted");
    require(has_rebuild_action(cycle.recovery), "cycle recovery plan should include rebuild");
    require(has_retry_action(cycle.recovery, retry_task_id),
            "cycle recovery plan should preserve retry-task action");
    require(cycle.dock_tree_recovery.has_value(), "cycle should expose dock tree recovery diff");
    require(binding_signal_count == 5, "recovery cycle should resync all five bindings");
    require(revision_signal_count >= 1, "recovery cycle should emit revision signal");
    require(recovery_signal_count >= 1, "recovery cycle should emit recovery signal");
    require(revision_events.back().recovery_applied, "emitted revision should be marked recovered");
    require(recovery_events.back().cycle_id == cycle.cycle_id,
            "recovery signal should carry the committed cycle");

    require_ok(session.task_runner().wait_until_idle(2000),
               "wait for retried automation task completion");
    const auto retried_task = require_ok(session.wait_for_task(retry_task_id, 2000),
                                         "wait for retried automation task");
    require(retried_task.state == WorkbenchTaskState::Completed,
            "recovery cycle should requeue and complete the failed automation task");
    require(*retry_attempts == 2,
            "recovery cycle should execute the retryable task exactly twice");

    const auto& diff = cycle.dock_tree_recovery.value();
    require(diff.rebuild_planned, "recovery diff should keep rebuild planned");
    require(diff.rebuild_executed, "recovery diff should mark rebuild executed");
    require(diff.before.root_dock_node_id == original_root_id, "recovery diff before root mismatch");
    require(!diff.after.root_dock_node_id.is_nil(), "recovery diff after root should be valid");
    require(diff.after.root_dock_node_id != original_root_id,
            "recovery diff should replace the corrupted root");
    require(diff.before.dock_node_count == 2, "recovery diff before dock node count mismatch");
    require(diff.after.dock_node_count == 1, "recovery diff after dock node count mismatch");
    require(diff.before.docked_panel_count == 4, "recovery diff before docked count mismatch");
    require(diff.after.docked_panel_count == 2, "recovery diff after docked count mismatch");
    require(diff.before.floating_panel_count == 0, "recovery diff before floating count mismatch");
    require(diff.after.floating_panel_count == 1, "recovery diff after floating count mismatch");
    require(diff.before.suspended_panel_count == 0, "recovery diff before suspended count mismatch");
    require(diff.after.suspended_panel_count == 1, "recovery diff after suspended count mismatch");
    require(diff.stale_node_count == 1, "recovery diff stale node count mismatch");
    require(diff.repaired_stale_panel_binding_count == 2,
            "recovery diff repaired stale binding count mismatch");
    require(diff.reattached_root_panel_ids.size() == 1 &&
                diff.reattached_root_panel_ids.front() == beta_id,
            "beta should be reattached to the rebuilt root");
    require(diff.policy_floating_panel_ids.size() == 1 &&
                diff.policy_floating_panel_ids.front() == floating_id,
            "floating-only panel should move to floating lifecycle");
    require(diff.policy_suspended_panel_ids.size() == 1 &&
                diff.policy_suspended_panel_ids.front() == suspended_id,
            "suspended-only panel should move to suspended lifecycle");
    require(diff.focused_panel_id_before == floating_id, "focused panel before recovery mismatch");
    require(diff.focused_panel_changed, "focused panel should change during recovery");
    require(diff.focused_panel_id_after == alpha_id, "focused panel after recovery mismatch");

    require(workbench->diagnose().healthy(), "workbench should be healthy after recovery");
    const auto audits_after_recovery = workbench->audit_records();
    require(audits_after_recovery.size() > audit_count_before_recovery,
            "recovery cycle should append at least one audit record");
    const auto* recovery_audit = find_audit(audits_after_recovery,
                                            WorkbenchAuditSeverity::Info,
                                            WorkbenchObjectKind::Workbench,
                                            workbench->id(),
                                            "recovery",
                                            "apply");
    require(recovery_audit != nullptr, "recovery cycle should record recovery apply audit");
    require_contains(recovery_audit->message,
                     "dock_nodes 2->1",
                     "recovery audit should summarize dock node rebuild");
    require_contains(recovery_audit->message,
                     "focus_changed=true",
                     "recovery audit should summarize focus repair semantics");
    require(cycle.governance.audits.size() == audits_after_recovery.size(),
            "governance bundle should capture the post-recovery audit stream");
    const auto* retry_audit = find_audit(audits_after_recovery,
                                         WorkbenchAuditSeverity::Info,
                                         WorkbenchObjectKind::Task,
                                         retry_task_id,
                                         "automation",
                                         "retry_task");
    require(retry_audit != nullptr,
            "recovery cycle should record an audit for the retried automation task");

    const auto revisions = session.revisions();
    require(revisions.size() == 1, "session should append one recovery revision");
    const auto latest_revision = session.latest_revision();
    require(latest_revision.has_value(), "session should expose latest revision");
    require(latest_revision->revision == 1, "latest revision number mismatch");
    require(latest_revision->kind == WorkbenchWorkflowKind::DiagnosticsRecovery,
            "latest revision kind mismatch");
    require(latest_revision->recovery_applied, "latest revision should record recovery");
    require(latest_revision->bundle_path == expected_bundle_path,
            "latest revision bundle path mismatch");
    require(latest_revision->layout_revision == workbench->layout_revision(),
            "latest revision layout revision mismatch");
    require(revisions.front().revision_id == latest_revision->revision_id,
            "revisions vector should expose the latest revision");
    require(revision_events.back().revision_id == latest_revision->revision_id,
            "revision signal should carry the latest revision");
    require(revision_events.back().bundle_path == expected_bundle_path,
            "revision signal should include the persisted bundle path");

    const auto post_bindings = session.bindings();
    require(post_bindings.size() == 5, "session should keep five bindings after recovery");
    for (const auto& binding : post_bindings) {
        require(binding.layout_revision == latest_revision->layout_revision,
                "binding layout revision should resync to the committed revision");
        require(binding.last_sync_ms > 0, "binding should record last sync time");
    }

    const auto alpha_binding = session.binding_by_key("alpha.panel");
    require(alpha_binding.has_value(), "alpha binding lookup failed");
    require(alpha_binding->layout_revision == latest_revision->layout_revision,
            "alpha binding layout revision mismatch");

    require(require_metadata_i64(metadata_store,
                                 workbench->id(),
                                 "ui.workbench.session.revision",
                                 "metadata revision") == latest_revision->revision,
            "metadata revision mismatch");
    require(require_metadata_string(metadata_store,
                                    workbench->id(),
                                    "ui.workbench.session.revision_id",
                                    "metadata revision id") == latest_revision->revision_id.to_string(),
            "metadata revision id mismatch");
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
    require(require_metadata_i64(metadata_store,
                                 workbench->id(),
                                 "ui.workbench.session.binding_count",
                                 "metadata binding count after recovery") == 5,
            "metadata binding count after recovery mismatch");

    const auto alpha_metadata_json =
        require_metadata_string(metadata_store,
                                alpha_id,
                                "ui.workbench.session.metadata_json",
                                "alpha metadata json");
    require(require_metadata_i64(metadata_store,
                                 alpha_id,
                                 "ui.workbench.session.layout_revision",
                                 "alpha metadata layout revision") == latest_revision->layout_revision,
            "alpha metadata layout revision mismatch");
    require_contains(alpha_metadata_json,
                     "\"binding_key\":\"alpha.panel\"",
                     "alpha metadata should include binding key");
    require_contains(alpha_metadata_json,
                     "\"layout_revision\":" + std::to_string(latest_revision->layout_revision),
                     "alpha metadata should reflect synced layout revision");

    const auto alpha_entry = lifecycle.workspace_entry("alpha.panel");
    require(alpha_entry.has_value(), "lifecycle alpha workspace entry missing");
    require(alpha_entry->entry_id == alpha_binding->entry_id, "alpha workspace entry id mismatch");
    require(alpha_entry->primary_path == path::normalize("projects/alpha.hola"),
            "alpha workspace entry primary path mismatch");
    require_contains(alpha_entry->metadata_json,
                     "\"layout_revision\":" + std::to_string(latest_revision->layout_revision),
                     "alpha workspace entry should reflect synced layout revision");

    require(lifecycle.workspace_entries_for_surface("hola.workbench.panel").size() == 5,
            "lifecycle should keep five workspace entries after recovery");
    require(lifecycle.session_fact("ui.workbench.recovery.last_cycle") == cycle.cycle_id.to_string(),
            "lifecycle recovery cycle fact mismatch");
    require(lifecycle.session_fact("ui.workbench.recovery.last_status") == "applied",
            "lifecycle recovery status fact mismatch");
    require(lifecycle.session_fact("ui.workbench.recovery.last_bundle_path") == expected_bundle_path,
            "lifecycle recovery bundle path fact mismatch");
    require(lifecycle.session_fact("ui.workbench.revision") == "1",
            "lifecycle revision fact mismatch");
    require(lifecycle.session_fact("ui.workbench.revision_id") == latest_revision->revision_id.to_string(),
            "lifecycle revision id fact mismatch");
    require(lifecycle.session_fact("ui.workbench.binding_count") == "5",
            "lifecycle binding count fact mismatch after recovery");

    const auto loaded_bundle =
        require_ok(load_workbench_governance_bundle(*workbench, cycle.bundle_path),
                   "load persisted recovery bundle");
    require(loaded_bundle.label == "session_recovery_smoke", "loaded bundle label mismatch");
    require(loaded_bundle.snapshot.bridges.size() == 5, "loaded bundle should retain bridge state");
    require(loaded_bundle.audits.size() == audits_after_recovery.size(),
            "loaded bundle should retain the post-recovery audit stream");
    const auto* loaded_recovery_audit = find_audit(loaded_bundle.audits,
                                                   WorkbenchAuditSeverity::Info,
                                                   WorkbenchObjectKind::Workbench,
                                                   workbench->id(),
                                                   "recovery",
                                                   "apply");
    require(loaded_recovery_audit != nullptr,
            "loaded bundle should retain the recovery apply audit");
    require(loaded_recovery_audit->message == recovery_audit->message,
            "loaded bundle should preserve recovery audit message semantics");
    require(loaded_bundle.dock_tree_recovery.has_value(),
            "loaded bundle should retain dock tree recovery diff");
    const auto& loaded_diff = loaded_bundle.dock_tree_recovery.value();
    require(loaded_diff.rebuild_planned, "loaded diff should keep planned rebuild");
    require(loaded_diff.rebuild_executed, "loaded diff should keep executed rebuild");
    require(loaded_diff.before.dock_node_count == diff.before.dock_node_count,
            "loaded diff before dock node count mismatch");
    require(loaded_diff.after.dock_node_count == diff.after.dock_node_count,
            "loaded diff after dock node count mismatch");
    require(loaded_diff.reattached_root_panel_ids == diff.reattached_root_panel_ids,
            "loaded diff reattached root panels mismatch");
    require(loaded_diff.policy_floating_panel_ids == diff.policy_floating_panel_ids,
            "loaded diff floating policy mismatch");
    require(loaded_diff.policy_suspended_panel_ids == diff.policy_suspended_panel_ids,
            "loaded diff suspended policy mismatch");
    require(loaded_diff.focused_panel_id_before == diff.focused_panel_id_before,
            "loaded diff focused before mismatch");
    require(loaded_diff.focused_panel_id_after == diff.focused_panel_id_after,
            "loaded diff focused after mismatch");
    require(loaded_diff.repaired_stale_panel_binding_count ==
                diff.repaired_stale_panel_binding_count,
            "loaded diff repaired stale binding count mismatch");

    const auto card = make_workbench_result_card(loaded_bundle);
    require(card.get_parameter("dock_tree_rebuild_executed").value_or("") == "true",
            "result card should expose rebuild execution");
    require(card.get_parameter("dock_node_delta").value_or("") == "-1",
            "result card should expose dock node delta");
    require(card.get_parameter("reattached_root_panels").value_or("") == "1",
            "result card should expose reattached panel count");

    WorkbenchSession imported_session(workbench, session_options);
    imported_session.attach_registry(&registry);
    imported_session.attach_metadata_store(&metadata_store);
    imported_session.attach_lifecycle_kernel(&lifecycle);

    const auto imported_binding_count =
        require_ok(imported_session.import_lifecycle_workspace_bindings(),
                   "import lifecycle workspace bindings");
    require(imported_binding_count.imported_count == 4,
            "lifecycle import should restore the four reusable live bindings, actual=" +
                std::to_string(imported_binding_count.imported_count));
    require(imported_binding_count.skipped_stale_entry_count == 1,
            "lifecycle import should report the one skipped stale closed binding");
    const auto imported_bindings = imported_session.bindings();
    require(imported_bindings.size() == 4,
            "imported session should expose the four restored bindings, actual=" +
                std::to_string(imported_bindings.size()));
    const auto imported_alpha_binding = imported_session.binding_by_key("alpha.panel");
    require(imported_alpha_binding.has_value(),
            "imported session alpha binding lookup failed");
    require(imported_alpha_binding->entry_id == alpha_entry->entry_id,
            "lifecycle import should preserve alpha workspace entry id");
    require(imported_alpha_binding->panel_id == alpha_id,
            "lifecycle import should rebind alpha entry onto the live alpha panel");
    require(imported_alpha_binding->cache.recovery_path ==
                path::normalize("recovery/alpha.hola.autosave"),
            "lifecycle import should preserve alpha recovery path");
    require(!imported_session.binding_by_key("closed.panel").has_value(),
            "lifecycle import should not resurrect the non-reusable closed binding");
    require(lifecycle.workspace_entries_for_surface("hola.workbench.panel").size() == 5,
            "lifecycle import should keep the persisted workspace entry count stable");

    std::cout << "cycle_id=" << cycle.cycle_id.to_string() << std::endl;
    std::cout << "bundle_path=" << cycle.bundle_path << std::endl;
    std::cout << "recovery_actions=" << cycle.recovery.actions.size() << std::endl;
    std::cout << "dock_nodes=" << diff.before.dock_node_count << "->" << diff.after.dock_node_count
              << std::endl;
    std::cout << "docked_panels=" << diff.before.docked_panel_count << "->"
              << diff.after.docked_panel_count << std::endl;
    std::cout << "floating_panels=" << diff.before.floating_panel_count << "->"
              << diff.after.floating_panel_count << std::endl;
    std::cout << "suspended_panels=" << diff.before.suspended_panel_count << "->"
              << diff.after.suspended_panel_count << std::endl;
    std::cout << "repaired_stale_bindings=" << diff.repaired_stale_panel_binding_count
              << std::endl;
    std::cout << "focused_panel_changed=" << std::boolalpha << diff.focused_panel_changed
              << std::noboolalpha << std::endl;
    std::cout << "recovery_audit=" << recovery_audit->message << std::endl;
    std::cout << "result_card.dock_tree_rebuild_executed="
              << card.get_parameter("dock_tree_rebuild_executed").value_or("") << std::endl;
    std::cout << "result_card.dock_node_delta="
              << card.get_parameter("dock_node_delta").value_or("") << std::endl;
    std::cout << "result_card.reattached_root_panels="
              << card.get_parameter("reattached_root_panels").value_or("") << std::endl;

    std::filesystem::remove(std::filesystem::path(expected_bundle_path));
    registry.clear();

    std::cout << "workbench_session_recovery_cycle_smoke_ok" << std::endl;
    return 0;
}
