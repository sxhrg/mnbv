#include "hala/shell/active_context.h"
#include "hala/shell/crash_recovery.h"
#include "hala/shell/event.h"
#include "hala/shell/panel_layout.h"
#include "hala/shell/recent_projects.h"
#include "hala/shell/result_dock.h"
#include "hala/shell/workspace_session.h"
#include "hala_test.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace {

using namespace hala::shell;

fs::path make_temp_root() {
    const auto root =
        fs::temp_directory_path() / ("hala_shell_foundation_" + generate_unique_id().to_string());
    std::error_code ec;
    fs::create_directories(root, ec);
    return root;
}

void cleanup_temp_root(const fs::path& root) {
    std::error_code ec;
    fs::remove_all(root, ec);
}

PanelInfo make_panel(const char* title, DockPosition position) {
    PanelInfo info;
    info.panel_id = generate_unique_id();
    info.title = title;
    info.dock_position = position;
    return info;
}

ResultEntry make_result(
    const char* title,
    UniqueId source_task_id,
    ResultType type,
    size_t bytes
) {
    ResultEntry entry;
    entry.result_id = generate_unique_id();
    entry.source_task_id = source_task_id;
    entry.result_type = type;
    entry.title = title;
    entry.summary = "foundation-shell-result";
    entry.created_at = current_timestamp();
    entry.data_size_bytes = bytes;
    entry.metadata["route"] = "desktop_shell.workspace";
    return entry;
}

RecentProjectEntry make_recent_project(const fs::path& project_dir) {
    RecentProjectEntry entry;
    entry.project_id = generate_unique_id();
    entry.project_name = "shell-foundation-demo";
    entry.project_path = project_dir.string();
    entry.last_opened_at = current_timestamp();
    entry.last_closed_at = current_timestamp();
    entry.open_count = 3u;
    entry.tags = {"desktop", "workspace", "foundation"};
    entry.thumbnail_path = (project_dir / "thumb.png").string();
    entry.is_valid = true;
    return entry;
}

DocumentState make_document_state(const fs::path& file_path) {
    DocumentState document;
    document.document_id = generate_unique_id();
    document.file_path = file_path.string();
    document.cursor_line = 18;
    document.cursor_column = 7;
    document.scroll_position = 144;
    document.is_modified = true;
    return document;
}

UnsavedChange make_unsaved_change(const DocumentState& document, const fs::path& backup_path) {
    UnsavedChange change;
    change.document_id = document.document_id;
    change.change_type = ChangeType::TextEdit;
    change.description = "desktop shell unsaved notebook cell";
    change.backup_path = backup_path.string();
    return change;
}

TEST(shell_foundation_freezes_workspace_navigation_and_results) {
    EventBus bus;
    size_t state_change_events = 0u;
    const auto subscription = bus.subscribe(
        EventType::ShellStartup,
        [&state_change_events](const Event&) {
            state_change_events += 1u;
        });
    ASSERT_TRUE(subscription != 0u);

    auto session_result = WorkspaceSession::create("desktop-shell-foundation", &bus);
    ASSERT_TRUE(session_result.ok());
    auto session = std::move(session_result).value();
    ASSERT_EQ(session.get_state(), SessionState::Active);

    const UniqueId project_id = generate_unique_id();
    ASSERT_EQ(session.set_active_project(project_id), ShellStatus::Ok);
    session.set_env("HALA_SHELL_MODE", "foundation");
    session.set_env("HALA_INTEGRATION_TARGET", "desktop_shell.workspace");
    ASSERT_EQ(session.suspend(), ShellStatus::Ok);
    ASSERT_EQ(session.activate(), ShellStatus::Ok);
    ASSERT_TRUE(state_change_events >= 2u);

    const auto session_json = session.to_json();
    auto session_roundtrip_result = WorkspaceSession::from_json(session_json);
    ASSERT_TRUE(session_roundtrip_result.ok());
    auto session_roundtrip = std::move(session_roundtrip_result).value();
    ASSERT_EQ(session_roundtrip.get_state(), SessionState::Active);
    ASSERT_TRUE(session_roundtrip.active_project_id().has_value());
    ASSERT_TRUE(session_roundtrip.get_env("HALA_SHELL_MODE").has_value());
    ASSERT_TRUE(session_roundtrip.get_env("HALA_SHELL_MODE").value() == "foundation");

    auto layout = PanelLayout::create_default_layout();
    ASSERT_TRUE(layout.get_all_panels().size() >= 3u);
    ASSERT_EQ(layout.add_panel(make_panel("Result Dock", DockPosition::Bottom), DockPosition::Bottom), ShellStatus::Ok);
    ASSERT_EQ(layout.add_panel(make_panel("Project Explorer", DockPosition::Left), DockPosition::Left), ShellStatus::Ok);

    const auto panels = layout.get_all_panels();
    ASSERT_TRUE(panels.size() >= 5u);
    ASSERT_EQ(layout.move_panel(panels.front().panel_id, DockPosition::Float), ShellStatus::Ok);

    const auto layout_json = layout.to_json();
    auto layout_roundtrip_result = PanelLayout::from_json(layout_json);
    ASSERT_TRUE(layout_roundtrip_result.ok());
    auto layout_roundtrip = std::move(layout_roundtrip_result).value();
    ASSERT_TRUE(layout_roundtrip.get_all_panels().size() >= 5u);

    ActiveContext context;
    const UniqueId document_id = generate_unique_id();
    const UniqueId panel_id = panels.back().panel_id;
    ASSERT_EQ(context.set_active_document(document_id), ShellStatus::Ok);
    ASSERT_EQ(context.set_active_panel(panel_id), ShellStatus::Ok);
    ASSERT_EQ(context.set_active_project(project_id), ShellStatus::Ok);
    ASSERT_EQ(
        context.push_context({ContextType::Notebook, "numeric notebook", document_id, current_timestamp()}),
        ShellStatus::Ok);
    ASSERT_EQ(
        context.push_context({ContextType::ResultView, "result dock", panel_id, current_timestamp()}),
        ShellStatus::Ok);
    ASSERT_EQ(context.back_count(), 2u);
    ASSERT_EQ(context.navigate_back(), ShellStatus::Ok);
    ASSERT_EQ(context.forward_count(), 1u);
    ASSERT_EQ(context.navigate_forward(), ShellStatus::Ok);

    const auto context_json = context.to_json();
    auto context_roundtrip_result = ActiveContext::from_json(context_json);
    ASSERT_TRUE(context_roundtrip_result.ok());
    auto context_roundtrip = std::move(context_roundtrip_result).value();
    ASSERT_TRUE(context_roundtrip.active_project_id().has_value());
    ASSERT_EQ(context_roundtrip.forward_count(), 0u);
    ASSERT_EQ(context_roundtrip.get_breadcrumb().size(), 2u);

    ResultDock dock;
    dock.set_max_entries(2u);
    dock.set_max_total_bytes(4096u);
    const UniqueId task_a = generate_unique_id();
    const UniqueId task_b = generate_unique_id();
    const UniqueId task_c = generate_unique_id();
    auto first = make_result("baseline table", task_a, ResultType::Table, 512u);
    auto pinned = make_result("pinned report", task_b, ResultType::Report, 512u);
    auto newest = make_result("latest plot", task_c, ResultType::Plot, 512u);
    const UniqueId first_id = first.result_id;
    const UniqueId pinned_id = pinned.result_id;
    const UniqueId newest_id = newest.result_id;

    ASSERT_EQ(dock.add_result(first), ShellStatus::Ok);
    ASSERT_EQ(dock.add_result(pinned), ShellStatus::Ok);
    ASSERT_EQ(dock.pin_result(pinned_id), ShellStatus::Ok);
    ASSERT_EQ(dock.add_result(newest), ShellStatus::Ok);
    ASSERT_EQ(dock.count(), 2u);
    ASSERT_TRUE(dock.find_result(first_id) == nullptr);
    ASSERT_NOT_NULL(dock.find_result(pinned_id));
    ASSERT_NOT_NULL(dock.find_result(newest_id));
    ASSERT_EQ(dock.get_pinned().size(), 1u);

    const auto dock_json = dock.to_json();
    auto dock_roundtrip_result = ResultDock::from_json(dock_json);
    ASSERT_TRUE(dock_roundtrip_result.ok());
    auto dock_roundtrip = std::move(dock_roundtrip_result).value();
    ASSERT_EQ(dock_roundtrip.count(), 2u);
    ASSERT_NOT_NULL(dock_roundtrip.find_result(pinned_id));
    ASSERT_NOT_NULL(dock_roundtrip.find_result(newest_id));
    PASS();
}

TEST(shell_foundation_persists_recent_projects_and_recovery_snapshots) {
    const fs::path root = make_temp_root();
    {
        const fs::path project_dir = root / "workspace" / "demo_project";
        const fs::path recent_file = root / "recent_projects.json";
        const fs::path recovery_dir = root / "recovery";
        const fs::path document_path = project_dir / "analysis.ipynb";

        std::error_code ec;
        fs::create_directories(project_dir, ec);
        std::ofstream(document_path.string()) << "{\"cells\":[]}";

        RecentProjects recent(recent_file.string(), 8u);
        auto recent_entry = make_recent_project(project_dir);
        const UniqueId recent_project_id = recent_entry.project_id;
        ASSERT_EQ(recent.add_project(recent_entry), ShellStatus::Ok);
        ASSERT_EQ(recent.validate_paths(), 0u);
        ASSERT_EQ(recent.pin_project(recent_project_id), ShellStatus::Ok);
        ASSERT_EQ(recent.save_to_disk(), ShellStatus::Ok);

        RecentProjects reloaded(recent_file.string(), 8u);
        ASSERT_EQ(reloaded.load_from_disk(), ShellStatus::Ok);
        ASSERT_EQ(reloaded.size(), 1u);
        ASSERT_NOT_NULL(reloaded.find_by_id(recent_project_id));
        ASSERT_EQ(reloaded.get_pinned().size(), 1u);

        EventBus bus;
        auto session_result = WorkspaceSession::create("recovery-shell-foundation", &bus);
        ASSERT_TRUE(session_result.ok());
        auto session = std::move(session_result).value();
        ASSERT_EQ(session.set_active_project(recent_project_id), ShellStatus::Ok);

        auto layout = PanelLayout::create_default_layout();
        ASSERT_EQ(layout.add_panel(make_panel("Recovery Inspector", DockPosition::Right), DockPosition::Right), ShellStatus::Ok);

        const auto document = make_document_state(document_path);
        const fs::path backup_path = recovery_dir / "backups" / "analysis.ipynb.bak";
        const auto change = make_unsaved_change(document, backup_path);

        CrashRecoveryManager recovery(recovery_dir.string(), 250u, 4u);
        ASSERT_EQ(
            recovery.backup_unsaved_document(
                document.document_id,
                "print('desktop shell foundation recovery')\n"),
            ShellStatus::Ok);
        auto backup_result = recovery.get_backup_content(document.document_id);
        ASSERT_TRUE(backup_result.ok());
        ASSERT_TRUE(backup_result.value().find("foundation recovery") != std::string::npos);

        auto snapshot_id_result = recovery.create_snapshot(
            session,
            layout,
            std::vector<DocumentState>{document},
            std::vector<UnsavedChange>{change},
            ActiveContext{}.to_json());
        ASSERT_TRUE(snapshot_id_result.ok());
        const UniqueId snapshot_id = snapshot_id_result.value();
        ASSERT_TRUE(recovery.has_recovery_data());

        auto latest_result = recovery.get_latest_snapshot();
        ASSERT_TRUE(latest_result.ok());
        auto latest = std::move(latest_result).value();
        ASSERT_EQ(latest.snapshot_id, snapshot_id);
        ASSERT_EQ(latest.open_documents.size(), 1u);
        ASSERT_EQ(latest.unsaved_changes.size(), 1u);
        ASSERT_TRUE(latest.session_state_json.find("recovery-shell-foundation") != std::string::npos);
        ASSERT_TRUE(latest.layout_state_json.find("Recovery Inspector") != std::string::npos);

        ASSERT_EQ(recovery.mark_clean_shutdown(), ShellStatus::Ok);
        ASSERT_TRUE(recovery.was_clean_shutdown());
    }

    cleanup_temp_root(root);
    PASS();
}

}  // namespace

int main() {
    TEST_SUITE_BEGIN("HaLa Shell Foundation");
    RUN_TEST(shell_foundation_freezes_workspace_navigation_and_results);
    RUN_TEST(shell_foundation_persists_recent_projects_and_recovery_snapshots);
    TEST_SUITE_END();
    return g_tests_failed == 0 ? 0 : 1;
}
