#include "hola/ui/workbench.h"
#include "hola/ui/workbench_report.h"
#include "hola/ui/workbench_session.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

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

bool has_issue_code(const WorkbenchDiagnosticReport& report, std::string_view code) {
    for (const auto& issue : report.issues) {
        if (issue.code == code) {
            return true;
        }
    }
    return false;
}

} // namespace

int main() {
    Workbench workbench;

    WorkbenchPanelState alpha;
    alpha.panel_key = "alpha";
    alpha.title = "Alpha";
    alpha.focused = false;
    const StableId alpha_id = require_ok(workbench.register_panel(alpha), "register alpha");

    WorkbenchPanelState beta;
    beta.panel_key = "beta";
    beta.title = "Beta";
    const StableId beta_id = require_ok(workbench.register_panel(beta), "register beta");

    WorkbenchPanelState floating;
    floating.panel_key = "floating_only";
    floating.title = "Floating Only";
    floating.focused = true;
    floating.policy.dockable = false;
    floating.policy.floatable = true;
    const StableId floating_id = require_ok(workbench.register_panel(floating), "register floating");

    WorkbenchPanelState suspended;
    suspended.panel_key = "suspended_only";
    suspended.title = "Suspended Only";
    suspended.policy.dockable = false;
    suspended.policy.floatable = false;
    const StableId suspended_id =
        require_ok(workbench.register_panel(suspended), "register suspended");

    const auto* floating_registered = workbench.panel(floating_id);
    const auto* suspended_registered = workbench.panel(suspended_id);
    require(floating_registered != nullptr, "registered floating panel should exist");
    require(suspended_registered != nullptr, "registered suspended panel should exist");
    require(floating_registered->lifecycle == WorkbenchPanelLifecycle::Floating,
            "non-dockable floatable panel should register as floating");
    require(floating_registered->dock_node_id.is_nil(),
            "registered floating panel should not attach to dock tree");
    require(suspended_registered->lifecycle == WorkbenchPanelLifecycle::Suspended,
            "non-dockable non-floatable panel should register as suspended");
    require(suspended_registered->dock_node_id.is_nil(),
            "registered suspended panel should not attach to dock tree");

    auto snapshot = require_ok(workbench.capture_snapshot("recovery_governance_smoke"),
                               "capture snapshot");
    auto* root = find_node(snapshot, snapshot.root_dock_node_id);
    require(root != nullptr, "root node should be present in snapshot");

    auto* alpha_panel = find_panel(snapshot, "alpha");
    auto* beta_panel = find_panel(snapshot, "beta");
    auto* floating_panel = find_panel(snapshot, "floating_only");
    auto* suspended_panel = find_panel(snapshot, "suspended_only");
    require(alpha_panel != nullptr, "alpha panel missing from snapshot");
    require(beta_panel != nullptr, "beta panel missing from snapshot");
    require(floating_panel != nullptr, "floating panel missing from snapshot");
    require(suspended_panel != nullptr, "suspended panel missing from snapshot");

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
    orphan_node.active_panel_id = {};
    snapshot.dock_nodes.push_back(orphan_node);
    snapshot.focused_panel_id = floating_id;

    require_ok(workbench.restore_snapshot(snapshot, false), "restore corrupted snapshot");

    const auto diagnostic = workbench.diagnose();
    require(!diagnostic.healthy(), "corrupted dock tree should not diagnose as healthy");

    const auto recovery = workbench.build_recovery_plan(diagnostic);
    require(has_rebuild_action(recovery), "recovery plan should request dock tree rebuild");

    auto governance = require_ok(capture_workbench_governance_bundle(workbench, "smoke"),
                                 "capture governance bundle");

    WorkbenchDockTreeRecoveryDiff diff;
    require_ok(workbench.apply_recovery_plan(recovery, &diff), "apply recovery plan");
    require(diff.rebuild_planned, "recovery diff should mark rebuild planned");
    require(diff.rebuild_executed, "recovery diff should mark rebuild executed");
    require(diff.before.root_dock_node_id == original_root_id, "before root id mismatch");
    require(!diff.after.root_dock_node_id.is_nil(), "after root id should not be nil");
    require(diff.after.root_dock_node_id != original_root_id, "rebuild should replace root id");
    require(diff.before.dock_node_count == 2, "before dock node count mismatch");
    require(diff.after.dock_node_count == 1, "after dock node count mismatch");
    require(diff.before.docked_panel_count == 4, "before docked panel count mismatch");
    require(diff.after.docked_panel_count == 2, "after docked panel count mismatch");
    require(diff.before.floating_panel_count == 0, "before floating count mismatch");
    require(diff.after.floating_panel_count == 1, "after floating count mismatch");
    require(diff.before.suspended_panel_count == 0, "before suspended count mismatch");
    require(diff.after.suspended_panel_count == 1, "after suspended count mismatch");
    require(diff.stale_node_count == 1, "stale node count mismatch");
    require(diff.reattached_root_panel_ids.size() == 1 &&
                diff.reattached_root_panel_ids.front() == beta_id,
            "beta should be reattached to the rebuilt root");
    require(diff.policy_floating_panel_ids.size() == 1 &&
                diff.policy_floating_panel_ids.front() == floating_id,
            "floating-only panel should be moved to floating lifecycle");
    require(diff.policy_suspended_panel_ids.size() == 1 &&
                diff.policy_suspended_panel_ids.front() == suspended_id,
            "suspended-only panel should be moved to suspended lifecycle");
    require(diff.focused_panel_id_before == floating_id, "focused before mismatch");
    require(diff.focused_panel_changed, "focused panel should change during rebuild");
    require(diff.focused_panel_id_after == alpha_id, "focused after should move to alpha");
    require(diff.repaired_stale_panel_binding_count == 2,
            "stale panel binding repairs should include beta and floating panel");

    WorkbenchRecoveryCycle cycle;
    cycle.apply_requested = true;
    cycle.recovery_applied = true;
    cycle.diagnostic = diagnostic;
    cycle.recovery = recovery;
    cycle.dock_tree_recovery = diff;
    cycle.governance = governance;
    cycle.governance.dock_tree_recovery = diff;
    cycle.governance.audits = workbench.audit_records();
    cycle.governance.tasks = workbench.tasks();

    const std::filesystem::path bundle_path = "workbench_recovery_governance_smoke.json";
    require_ok(save_workbench_governance_bundle(workbench,
                                                cycle.governance,
                                                bundle_path.string()),
               "save governance bundle");
    const auto loaded =
        require_ok(load_workbench_governance_bundle(workbench, bundle_path.string()),
                   "load governance bundle");
    std::filesystem::remove(bundle_path);

    require(loaded.dock_tree_recovery.has_value(), "loaded governance bundle missing recovery diff");
    const auto& loaded_diff = loaded.dock_tree_recovery.value();
    require(loaded_diff.rebuild_executed, "loaded recovery diff should preserve execution flag");
    require(loaded_diff.before.dock_node_count == diff.before.dock_node_count,
            "loaded before dock node count mismatch");
    require(loaded_diff.after.dock_node_count == diff.after.dock_node_count,
            "loaded after dock node count mismatch");
    require(loaded_diff.reattached_root_panel_ids == diff.reattached_root_panel_ids,
            "loaded reattached root panels mismatch");
    require(loaded_diff.policy_floating_panel_ids == diff.policy_floating_panel_ids,
            "loaded floating policy conversion mismatch");
    require(loaded_diff.policy_suspended_panel_ids == diff.policy_suspended_panel_ids,
            "loaded suspended policy conversion mismatch");
    require(loaded_diff.focused_panel_id_before == diff.focused_panel_id_before,
            "loaded focused before mismatch");
    require(loaded_diff.focused_panel_id_after == diff.focused_panel_id_after,
            "loaded focused after mismatch");
    require(loaded_diff.repaired_stale_panel_binding_count ==
                diff.repaired_stale_panel_binding_count,
            "loaded repaired stale binding count mismatch");

    const auto card = make_workbench_result_card(loaded);
    require(card.get_parameter("dock_tree_rebuild_executed").value_or("") == "true",
            "result card should expose rebuild execution");
    require(card.get_parameter("dock_node_delta").value_or("") == "-1",
            "result card should expose dock node delta");
    require(card.get_parameter("reattached_root_panels").value_or("") == "1",
            "result card should expose reattached panel count");
    require(card.get_parameter("focused_panel_changed").value_or("") == "true",
            "result card should expose focused panel change");

    {
        Workbench task_recovery_workbench;

        WorkbenchTaskStateInfo failed_retryable_task;
        failed_retryable_task.name = "Direct Retry Guard";
        failed_retryable_task.batch_key = "direct.retry.guard";
        failed_retryable_task.state = WorkbenchTaskState::Failed;
        failed_retryable_task.retryable = true;
        failed_retryable_task.last_error = "needs automation replay";
        const StableId failed_task_id =
            require_ok(task_recovery_workbench.register_task(failed_retryable_task),
                       "register failed retryable task");

        const auto task_diagnostic = task_recovery_workbench.diagnose();
        require(has_issue_code(task_diagnostic, "task.failed.retryable"),
                "failed retryable task should be diagnosed");
        const auto task_recovery = task_recovery_workbench.build_recovery_plan(task_diagnostic);
        auto direct_retry_status = task_recovery_workbench.apply_recovery_plan(task_recovery);
        require(!direct_retry_status.ok(),
                "direct workbench recovery must reject task retry without automation replay");
        require(direct_retry_status.code() == StatusCode::FailedPrecondition,
                "direct retry recovery should fail with failed_precondition");

        const auto* guarded_task = task_recovery_workbench.task(failed_task_id);
        require(guarded_task != nullptr, "guarded failed task should remain registered");
        require(guarded_task->state == WorkbenchTaskState::Failed,
                "direct retry guard must not fake a queued task state");
        require(guarded_task->last_error == "needs automation replay",
                "direct retry guard must preserve task failure details");
    }

    {
        Workbench close_workbench;

        WorkbenchPanelState closeable;
        closeable.panel_key = "closeable";
        closeable.title = "Closeable";
        closeable.focused = true;
        const StableId closeable_id =
            require_ok(close_workbench.register_panel(closeable), "register closeable panel");

        WorkbenchPanelState fixed;
        fixed.panel_key = "fixed";
        fixed.title = "Fixed";
        fixed.policy.closable = false;
        const StableId fixed_id =
            require_ok(close_workbench.register_panel(fixed), "register fixed panel");

        require(!close_workbench.close_panel(fixed_id, true).ok(),
                "non-closable panel should reject close");
        require_ok(close_workbench.close_panel(closeable_id, true), "close panel");
        const auto* closed_panel = close_workbench.panel(closeable_id);
        require(closed_panel != nullptr, "closed panel should remain registered");
        require(closed_panel->lifecycle == WorkbenchPanelLifecycle::Closed,
                "close should move panel into closed lifecycle");
        require(closed_panel->dock_node_id.is_nil(),
                "closed panel should detach from dock tree");
        require(!closed_panel->visible, "closed panel should be hidden");
        require(!closed_panel->focused, "closed panel should lose focus");
        require(close_workbench.diagnose().healthy(),
                "closed panel state should be a healthy non-destructive layout state");

        require_ok(close_workbench.close_panel(closeable_id, false), "reopen panel");
        const auto* reopened_panel = close_workbench.panel(closeable_id);
        require(reopened_panel != nullptr, "reopened panel should remain registered");
        require(reopened_panel->lifecycle == WorkbenchPanelLifecycle::Docked,
                "reopen should restore docked lifecycle when policy allows it");
        require(!reopened_panel->dock_node_id.is_nil(),
                "reopened panel should attach back to the dock tree");
        require(reopened_panel->visible, "reopened panel should be visible");
    }

    {
        Workbench hidden_state_workbench;

        WorkbenchPanelState alpha_hidden;
        alpha_hidden.panel_key = "hidden_alpha";
        alpha_hidden.title = "Hidden Alpha";
        alpha_hidden.focused = true;
        const StableId alpha_hidden_id =
            require_ok(hidden_state_workbench.register_panel(alpha_hidden),
                       "register hidden alpha");

        WorkbenchPanelState closed_hidden;
        closed_hidden.panel_key = "hidden_closed";
        closed_hidden.title = "Hidden Closed";
        closed_hidden.lifecycle = WorkbenchPanelLifecycle::Closed;
        const StableId closed_hidden_id =
            require_ok(hidden_state_workbench.register_panel(closed_hidden),
                       "register hidden closed");

        const auto* closed_registered = hidden_state_workbench.panel(closed_hidden_id);
        require(closed_registered != nullptr, "hidden closed panel should exist");
        require(!closed_registered->visible,
                "hidden closed panel should register as hidden");
        require(!closed_registered->focused,
                "hidden closed panel should not register as focused");

        auto hidden_snapshot =
            require_ok(hidden_state_workbench.capture_snapshot("hidden_lifecycle_recovery"),
                       "capture hidden lifecycle snapshot");
        auto* hidden_closed_panel = find_panel(hidden_snapshot, "hidden_closed");
        require(hidden_closed_panel != nullptr, "hidden closed panel missing from snapshot");
        hidden_closed_panel->visible = true;
        hidden_snapshot.focused_panel_id = closed_hidden_id;

        require_ok(hidden_state_workbench.restore_snapshot(hidden_snapshot, false),
                   "restore hidden lifecycle corruption");

        const auto hidden_diagnostic = hidden_state_workbench.diagnose();
        require(!hidden_diagnostic.healthy(),
                "hidden lifecycle corruption should not diagnose as healthy");
        require(has_issue_code(hidden_diagnostic, "panel.lifecycle_hidden_visible"),
                "hidden lifecycle corruption should flag visible hidden panels");
        require(has_issue_code(hidden_diagnostic, "panel.lifecycle_hidden_focused"),
                "hidden lifecycle corruption should flag focused hidden panels");

        const auto hidden_recovery = hidden_state_workbench.build_recovery_plan(hidden_diagnostic);
        require(has_rebuild_action(hidden_recovery),
                "hidden lifecycle corruption should request dock tree rebuild");

        WorkbenchDockTreeRecoveryDiff hidden_diff;
        require_ok(hidden_state_workbench.apply_recovery_plan(hidden_recovery, &hidden_diff),
                   "apply hidden lifecycle recovery plan");
        require(hidden_diff.rebuild_executed,
                "hidden lifecycle recovery should rebuild the dock tree");
        require(hidden_diff.focused_panel_id_before == closed_hidden_id,
                "hidden lifecycle recovery should capture the invalid focused panel");
        require(hidden_diff.focused_panel_changed,
                "hidden lifecycle recovery should change focus");
        require(hidden_diff.focused_panel_id_after == alpha_hidden_id,
                "hidden lifecycle recovery should refocus the visible docked panel");

        const auto* closed_after_recovery = hidden_state_workbench.panel(closed_hidden_id);
        const auto* alpha_after_recovery = hidden_state_workbench.panel(alpha_hidden_id);
        require(closed_after_recovery != nullptr,
                "hidden closed panel should survive recovery");
        require(alpha_after_recovery != nullptr,
                "hidden alpha panel should survive recovery");
        require(!closed_after_recovery->visible,
                "hidden closed panel should be hidden after recovery");
        require(!closed_after_recovery->focused,
                "hidden closed panel should lose focus after recovery");
        require(alpha_after_recovery->focused,
                "visible alpha panel should gain focus after recovery");
        require(hidden_state_workbench.diagnose().healthy(),
                "hidden lifecycle recovery should restore a healthy workbench");
    }

    {
        Workbench policy_workbench;

        WorkbenchPanelState dock_root;
        dock_root.panel_key = "dock_root";
        dock_root.title = "Dock Root";
        const StableId dock_root_id =
            require_ok(policy_workbench.register_panel(dock_root), "register policy root");

        WorkbenchPanelState policy_floating;
        policy_floating.panel_key = "policy_floating";
        policy_floating.title = "Policy Floating";
        policy_floating.policy.dockable = false;
        policy_floating.policy.floatable = true;
        const StableId policy_floating_id =
            require_ok(policy_workbench.register_panel(policy_floating),
                       "register policy floating");

        WorkbenchPanelState policy_suspended;
        policy_suspended.panel_key = "policy_suspended";
        policy_suspended.title = "Policy Suspended";
        policy_suspended.policy.dockable = false;
        policy_suspended.policy.floatable = false;
        const StableId policy_suspended_id =
            require_ok(policy_workbench.register_panel(policy_suspended),
                       "register policy suspended");

        auto policy_snapshot =
            require_ok(policy_workbench.capture_snapshot("policy_recovery"),
                       "capture policy snapshot");
        auto* policy_root = find_node(policy_snapshot, policy_snapshot.root_dock_node_id);
        auto* policy_root_panel = find_panel(policy_snapshot, "dock_root");
        auto* policy_floating_panel = find_panel(policy_snapshot, "policy_floating");
        auto* policy_suspended_panel = find_panel(policy_snapshot, "policy_suspended");
        require(policy_root != nullptr, "policy snapshot root should exist");
        require(policy_root_panel != nullptr, "policy root panel should exist");
        require(policy_floating_panel != nullptr, "policy floating panel should exist");
        require(policy_suspended_panel != nullptr, "policy suspended panel should exist");

        policy_root->panel_ids = {dock_root_id, policy_floating_id, policy_suspended_id};
        policy_root->active_panel_id = policy_floating_id;
        policy_root_panel->dock_node_id = policy_snapshot.root_dock_node_id;
        policy_floating_panel->lifecycle = WorkbenchPanelLifecycle::Docked;
        policy_floating_panel->dock_node_id = policy_snapshot.root_dock_node_id;
        policy_suspended_panel->lifecycle = WorkbenchPanelLifecycle::Docked;
        policy_suspended_panel->dock_node_id = policy_snapshot.root_dock_node_id;
        policy_snapshot.focused_panel_id = policy_floating_id;

        require_ok(policy_workbench.restore_snapshot(policy_snapshot, false),
                   "restore policy-only corruption");

        const auto policy_diagnostic = policy_workbench.diagnose();
        require(!policy_diagnostic.healthy(), "policy-only corruption should not be healthy");
        require(has_issue_code(policy_diagnostic, "panel.lifecycle_dock_disallowed"),
                "policy-only corruption should flag dock policy violations");

        const auto policy_recovery = policy_workbench.build_recovery_plan(policy_diagnostic);
        require(has_rebuild_action(policy_recovery),
                "policy-only corruption should request dock tree rebuild");

        WorkbenchDockTreeRecoveryDiff policy_diff;
        require_ok(policy_workbench.apply_recovery_plan(policy_recovery, &policy_diff),
                   "apply policy-only recovery plan");
        require(policy_diff.rebuild_executed, "policy-only recovery should rebuild dock tree");
        require(policy_diff.stale_node_count == 0,
                "policy-only recovery should not require stale node cleanup");
        require(policy_diff.policy_floating_panel_ids.size() == 1 &&
                    policy_diff.policy_floating_panel_ids.front() == policy_floating_id,
                "policy-only recovery should float the dock-forbidden panel");
        require(policy_diff.policy_suspended_panel_ids.size() == 1 &&
                    policy_diff.policy_suspended_panel_ids.front() == policy_suspended_id,
                "policy-only recovery should suspend the fully undockable panel");
    }

    std::cout << "workbench_recovery_governance_smoke_ok" << std::endl;
    return 0;
}
