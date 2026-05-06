#include "hola/ui/workbench_collaboration.h"

#include <cstdlib>
#include <iostream>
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

void require_contains(std::string_view text,
                      std::string_view needle,
                      const std::string& message) {
    if (text.find(needle) == std::string_view::npos) {
        fail(message + " | missing: " + std::string(needle));
    }
}

WorkbenchCollaborationSnapshot make_snapshot(std::string_view thread_workspace_key) {
    WorkbenchCollaborationSnapshot snapshot;
    snapshot.snapshot_id = StableId::generate();
    snapshot.workspace_key = "workspace.smoke";

    WorkbenchCollaborationThread thread;
    thread.thread_id = StableId::generate();
    thread.workspace_key = std::string(thread_workspace_key);
    thread.thread_key = "smoke.review";
    thread.title = "Smoke Review";
    thread.actor = "smoke";
    snapshot.threads.push_back(thread);

    WorkbenchCollaborationEntry entry;
    entry.entry_id = StableId::generate();
    entry.thread_id = thread.thread_id;
    entry.actor = "smoke";
    entry.kind = WorkbenchCollaborationEntryKind::Comment;
    entry.summary = "Smoke comment";
    snapshot.entries.push_back(entry);

    return snapshot;
}

} // namespace

int main() {
    auto default_workspace_snapshot = make_snapshot("default");
    require_ok(validate_workbench_collaboration_snapshot(default_workspace_snapshot),
               "default thread workspace should validate");

    WorkbenchCollaborationController import_controller(
        WorkbenchCollaborationOptions{.workspace_key = "workspace.smoke"});
    require_ok(import_controller.import_snapshot(default_workspace_snapshot),
               "default thread workspace snapshot import should succeed");

    const auto imported_thread = import_controller.thread_by_key("smoke.review");
    require(imported_thread.has_value(), "imported thread should exist");
    require(imported_thread->workspace_key == "workspace.smoke",
            "default thread workspace should normalize to controller workspace");
    const auto imported_summary = import_controller.summary();
    require(imported_summary.thread_count == 1, "imported summary thread_count mismatch");
    require(imported_summary.entry_count == 1, "imported summary entry_count mismatch");

    auto foreign_workspace_snapshot = make_snapshot("foreign.workspace");
    auto validation = validate_workbench_collaboration_snapshot(foreign_workspace_snapshot);
    require(!validation.ok(), "foreign thread workspace should be rejected during validation");
    require(validation.error().code() == StatusCode::InvalidArgument,
            "foreign thread workspace should fail with invalid_argument");
    require_contains(validation.error().message(),
                     "smoke.review",
                     "foreign thread workspace validation should report the offending thread");
    require_contains(validation.error().message(),
                     "workspace_key must match snapshot workspace_key",
                     "foreign thread workspace validation should report the governing field");

    WorkbenchCollaborationController reject_controller(
        WorkbenchCollaborationOptions{.workspace_key = "workspace.smoke"});
    auto import_status = reject_controller.import_snapshot(foreign_workspace_snapshot);
    require(!import_status.ok(), "foreign thread workspace snapshot import should fail");
    require(import_status.code() == StatusCode::InvalidArgument,
            "foreign thread workspace snapshot import should fail with invalid_argument");
    require(reject_controller.summary().thread_count == 0,
            "rejected import should not create collaboration threads");
    require(reject_controller.summary().entry_count == 0,
            "rejected import should not create collaboration entries");

    std::cout << "workbench_collaboration_workspace_governance_smoke_ok" << std::endl;
    return 0;
}
