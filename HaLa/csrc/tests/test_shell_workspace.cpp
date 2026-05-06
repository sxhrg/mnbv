/**
 * test_shell_workspace.cpp - Direction 01 desktop shell/workspace smoke tests
 */

#include "hala_test.h"
#include "hala_shell.h"

#include <filesystem>

using namespace hala::shell;

namespace {

ContextEntry make_context(ContextType type, const char* label) {
    ContextEntry entry;
    entry.context_type = type;
    entry.label = label;
    entry.target_id = generate_unique_id();
    entry.timestamp = current_timestamp();
    return entry;
}

RecentProjectEntry make_recent_project(
    const std::filesystem::path& path,
    bool pinned,
    int64_t opened_at,
    const char* name)
{
    RecentProjectEntry entry;
    entry.project_id = generate_unique_id();
    entry.project_name = name;
    entry.project_path = path.string();
    entry.last_opened_at = Timestamp{opened_at};
    entry.last_closed_at = Timestamp{opened_at + 100};
    entry.open_count = 1u;
    entry.pinned = pinned;
    entry.thumbnail_path = {};
    entry.tags = {"desktop_shell", "workspace"};
    entry.is_valid = true;
    return entry;
}

ResultEntry make_result(
    UniqueId source_task_id,
    const char* title,
    size_t bytes,
    bool pinned)
{
    ResultEntry entry;
    entry.result_id = generate_unique_id();
    entry.source_task_id = source_task_id;
    entry.result_type = ResultType::Report;
    entry.title = title;
    entry.summary = "direction01";
    entry.created_at = current_timestamp();
    entry.pinned = pinned;
    entry.data_size_bytes = bytes;
    entry.metadata = {{"route", "desktop_shell.workspace"}};
    return entry;
}

} // namespace

TEST(shell_types_roundtrip_runtime_identity_and_status) {
    const UniqueId shell_id = generate_unique_id();
    ASSERT_FALSE(shell_id.is_null());

    const hala_object_id_t runtime_id = shell_id.to_runtime_object_id();
    ASSERT_EQ(runtime_id.hi, shell_id.high);
    ASSERT_EQ(runtime_id.lo, shell_id.low);

    const UniqueId restored_id = UniqueId::from_runtime_object_id(runtime_id);
    ASSERT_TRUE(restored_id == shell_id);
    ASSERT_EQ(UniqueId::from_runtime_object_id(hala_object_id_t{}), UniqueId::null());

    ASSERT_EQ(to_runtime_status(ShellStatus::Ok), HALA_OK);
    ASSERT_EQ(to_runtime_status(ShellStatus::InvalidState), HALA_ERR_STATE);
    ASSERT_EQ(to_runtime_status(ShellStatus::PermissionDenied), HALA_ERR_PERMISSION);
    ASSERT_EQ(to_runtime_status(ShellStatus::IoError), HALA_ERR_IO);
    ASSERT_EQ(to_runtime_status(ShellStatus::Timeout), HALA_ERR_TIMEOUT);
    ASSERT_EQ(to_runtime_status(ShellStatus::OutOfMemory), HALA_ERR_OUT_OF_MEMORY);

    ASSERT_EQ(from_runtime_status(HALA_OK), ShellStatus::Ok);
    ASSERT_EQ(from_runtime_status(HALA_ERR_STATE), ShellStatus::InvalidState);
    ASSERT_EQ(from_runtime_status(HALA_ERR_PERMISSION), ShellStatus::PermissionDenied);
    ASSERT_EQ(from_runtime_status(HALA_ERR_IO), ShellStatus::IoError);
    ASSERT_EQ(from_runtime_status(HALA_ERR_TIMEOUT), ShellStatus::Timeout);
    ASSERT_EQ(from_runtime_status(HALA_ERR_OUT_OF_MEMORY), ShellStatus::OutOfMemory);
    ASSERT_EQ(
        from_runtime_status(HALA_STATUS_MAKE(HALA_DOMAIN_CORE, 2)),
        ShellStatus::NotFound);
    ASSERT_EQ(from_runtime_status(HALA_ERR_INTERNAL), ShellStatus::Error);

    PASS();
}

TEST(workspace_session_lifecycle_emits_events_and_roundtrips_json) {
    EventBus bus;
    int state_events = 0;
    SessionState last_state = SessionState::Initializing;

    const SubscriptionId sub = bus.subscribe(
        EventType::ShellStartup,
        [&](const Event& event) {
            const auto* state_event = dynamic_cast<const SessionStateChangedEvent*>(&event);
            if (state_event == nullptr) {
                return;
            }
            state_events += 1;
            last_state = state_event->new_state();
        });

    auto session_result = WorkspaceSession::create("direction01-shell", &bus);
    ASSERT_TRUE(session_result.ok());
    WorkspaceSession session = std::move(session_result.value());

    ASSERT_EQ(session.get_state(), SessionState::Active);
    ASSERT_EQ(state_events, 1);
    ASSERT_EQ(last_state, SessionState::Active);

    const UniqueId project_id = generate_unique_id();
    ASSERT_FALSE(project_id.is_null());
    ASSERT_EQ(session.set_active_project(project_id), ShellStatus::Ok);
    session.set_env("HALA_PROFILE", "desktop");
    session.set_env("HALA_STAGE", "direction01");

    ASSERT_EQ(session.suspend(), ShellStatus::Ok);
    ASSERT_EQ(session.activate(), ShellStatus::Ok);
    ASSERT_EQ(session.close(), ShellStatus::Ok);
    ASSERT_EQ(session.get_state(), SessionState::Closed);
    ASSERT_EQ(state_events, 5);
    ASSERT_EQ(last_state, SessionState::Closed);

    const String payload = session.to_json();
    auto restored_result = WorkspaceSession::from_json(payload);
    ASSERT_TRUE(restored_result.ok());
    WorkspaceSession restored = std::move(restored_result.value());

    ASSERT_EQ(restored.get_state(), SessionState::Closed);
    ASSERT_TRUE(restored.active_project_id().has_value());
    ASSERT_TRUE(restored.active_project_id().value() == project_id);
    ASSERT_TRUE(restored.get_env("HALA_PROFILE").has_value());
    ASSERT_TRUE(restored.get_env("HALA_PROFILE").value() == "desktop");
    ASSERT_TRUE(restored.get_env("HALA_STAGE").has_value());
    ASSERT_TRUE(restored.get_env("HALA_STAGE").value() == "direction01");

    bus.unsubscribe(sub);
    PASS();
}

TEST(active_context_and_panel_layout_roundtrip) {
    ActiveContext context;
    const UniqueId document_id = generate_unique_id();
    const UniqueId panel_id = generate_unique_id();
    const UniqueId project_id = generate_unique_id();

    ASSERT_EQ(context.set_active_document(document_id), ShellStatus::Ok);
    ASSERT_EQ(context.set_active_panel(panel_id), ShellStatus::Ok);
    ASSERT_EQ(context.set_active_project(project_id), ShellStatus::Ok);

    ASSERT_EQ(context.push_context(make_context(ContextType::Editor, "matrix")), ShellStatus::Ok);
    ASSERT_EQ(context.push_context(make_context(ContextType::ResultView, "report")), ShellStatus::Ok);
    ASSERT_EQ(context.push_context(make_context(ContextType::Help, "template")), ShellStatus::Ok);
    ASSERT_EQ(context.back_count(), 3u);
    ASSERT_EQ(context.forward_count(), 0u);

    ASSERT_EQ(context.navigate_back(), ShellStatus::Ok);
    ASSERT_EQ(context.forward_count(), 1u);
    ASSERT_TRUE(context.peek_context() != nullptr);
    ASSERT_TRUE(context.peek_context()->label == "report");
    ASSERT_EQ(context.navigate_forward(), ShellStatus::Ok);
    ASSERT_TRUE(context.peek_context() != nullptr);
    ASSERT_TRUE(context.peek_context()->label == "template");

    const String context_json = context.to_json();
    auto restored_context_result = ActiveContext::from_json(context_json);
    ASSERT_TRUE(restored_context_result.ok());
    ActiveContext restored_context = std::move(restored_context_result.value());
    ASSERT_TRUE(restored_context.active_document_id().has_value());
    ASSERT_TRUE(restored_context.active_document_id().value() == document_id);
    ASSERT_EQ(restored_context.back_count(), 3u);
    ASSERT_EQ(restored_context.forward_count(), 0u);

    PanelLayout layout = PanelLayout::create_default_layout();
    const auto panels = layout.get_all_panels();
    ASSERT_TRUE(panels.size() >= 3u);

    const String layout_json = layout.to_json();
    auto restored_layout_result = PanelLayout::from_json(layout_json);
    ASSERT_TRUE(restored_layout_result.ok());
    PanelLayout restored_layout = std::move(restored_layout_result.value());
    ASSERT_TRUE(restored_layout.get_all_panels().size() >= 3u);

    PASS();
}

TEST(recent_projects_result_dock_and_crash_recovery_cover_workspace_assets) {
    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() /
        ("hala_shell_workspace_" + generate_unique_id().to_string());
    const std::filesystem::path existing_a = temp_root / "existing-a";
    const std::filesystem::path existing_b = temp_root / "existing-b";
    const std::filesystem::path missing_path = temp_root / "missing-project";
    const std::filesystem::path recent_file = temp_root / "recent_projects.json";
    const std::filesystem::path validate_file = temp_root / "validate_projects.json";
    const std::filesystem::path recovery_dir = temp_root / "recovery";

    std::filesystem::create_directories(existing_a);
    std::filesystem::create_directories(existing_b);
    std::filesystem::create_directories(recovery_dir);

    RecentProjects capped_recent(recent_file.string(), 2u);
    auto pinned_project = make_recent_project(existing_a, true, 100, "Pinned");
    auto evicted_project = make_recent_project(missing_path, false, 50, "Evicted");
    auto kept_project = make_recent_project(existing_b, false, 200, "Kept");

    ASSERT_EQ(capped_recent.add_project(pinned_project), ShellStatus::Ok);
    ASSERT_EQ(capped_recent.add_project(evicted_project), ShellStatus::Ok);
    ASSERT_EQ(capped_recent.add_project(kept_project), ShellStatus::Ok);
    ASSERT_EQ(capped_recent.size(), 2u);
    ASSERT_TRUE(capped_recent.find_by_id(pinned_project.project_id) != nullptr);
    ASSERT_TRUE(capped_recent.find_by_id(evicted_project.project_id) == nullptr);
    ASSERT_TRUE(capped_recent.find_by_id(kept_project.project_id) != nullptr);
    ASSERT_EQ(capped_recent.save_to_disk(), ShellStatus::Ok);

    RecentProjects persisted(validate_file.string(), 4u);
    auto valid_project = make_recent_project(existing_a, false, 300, "Valid");
    auto invalid_project = make_recent_project(missing_path, false, 250, "Invalid");
    ASSERT_EQ(persisted.add_project(valid_project), ShellStatus::Ok);
    ASSERT_EQ(persisted.add_project(invalid_project), ShellStatus::Ok);
    ASSERT_EQ(persisted.save_to_disk(), ShellStatus::Ok);

    RecentProjects loaded(validate_file.string(), 4u);
    ASSERT_EQ(loaded.load_from_disk(), ShellStatus::Ok);
    ASSERT_EQ(loaded.size(), 2u);
    ASSERT_EQ(loaded.validate_paths(), 1u);
    ASSERT_EQ(loaded.clear_invalid(), 1u);
    ASSERT_EQ(loaded.size(), 1u);

    const UniqueId task_id = generate_unique_id();
    ResultDock dock;
    dock.set_max_entries(2u);
    dock.set_max_total_bytes(80u);

    const ResultEntry pinned_result = make_result(task_id, "Pinned report", 40u, true);
    const ResultEntry evicted_result = make_result(task_id, "Transient report", 30u, false);
    const ResultEntry kept_result = make_result(task_id, "Kept report", 30u, false);

    ASSERT_EQ(dock.add_result(pinned_result), ShellStatus::Ok);
    ASSERT_EQ(dock.add_result(evicted_result), ShellStatus::Ok);
    ASSERT_EQ(dock.add_result(kept_result), ShellStatus::Ok);
    ASSERT_EQ(dock.count(), 2u);
    ASSERT_TRUE(dock.find_result(pinned_result.result_id) != nullptr);
    ASSERT_TRUE(dock.find_result(evicted_result.result_id) == nullptr);
    ASSERT_TRUE(dock.find_result(kept_result.result_id) != nullptr);

    auto dock_roundtrip_result = ResultDock::from_json(dock.to_json());
    ASSERT_TRUE(dock_roundtrip_result.ok());
    ResultDock dock_roundtrip = std::move(dock_roundtrip_result.value());
    ASSERT_EQ(dock_roundtrip.count(), 2u);
    ASSERT_TRUE(dock_roundtrip.find_result(pinned_result.result_id) != nullptr);

    CrashRecoveryManager recovery(recovery_dir.string(), 25u, 3u);
    const UniqueId document_id = generate_unique_id();
    ASSERT_EQ(recovery.backup_unsaved_document(document_id, "draft shell state"), ShellStatus::Ok);
    auto backup_result = recovery.get_backup_content(document_id);
    ASSERT_TRUE(backup_result.ok());
    ASSERT_TRUE(backup_result.value() == "draft shell state");
    ASSERT_EQ(recovery.mark_clean_shutdown(), ShellStatus::Ok);
    ASSERT_TRUE(recovery.was_clean_shutdown());

    std::filesystem::remove_all(temp_root);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_shell_workspace");

    RUN_TEST(workspace_session_lifecycle_emits_events_and_roundtrips_json);
    RUN_TEST(active_context_and_panel_layout_roundtrip);
    RUN_TEST(recent_projects_result_dock_and_crash_recovery_cover_workspace_assets);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
