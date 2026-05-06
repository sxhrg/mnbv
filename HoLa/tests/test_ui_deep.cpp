// tests/test_ui_deep.cpp - Dialog system, menu system, and dialog manager tests
#include "test_framework.h"
#include "hola/core/metadata_db.h"
#include "hola/core/object_registry.h"
#include "hola/core/undo_system.h"
#include "hola/automation/script_api.h"
#include "hola/ui/dialogs.h"
#include "hola/ui/menu.h"
#include "hola/ui/workbench.h"
#include "hola/ui/workbench_bridge.h"
#include "hola/ui/workbench_automation.h"
#include "hola/ui/workbench_control_plane.h"
#include "hola/ui/workbench_report.h"
#include "hola/ui/workbench_script_api.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>
#include <memory>

using namespace hola;

// ===========================================================================
// Dialog base
// ===========================================================================

TEST(dialog_base_default_state) {
    // Use MessageDialog as concrete subclass
    MessageDialog dlg("Test", "Hello");
    ASSERT_TRUE(dlg.is_open());
    ASSERT_EQ(dlg.result(), DialogResult::Cancel);
    ASSERT_EQ(dlg.title(), "Test");
    return true;
}

TEST(dialog_close_sets_result) {
    MessageDialog dlg("T", "M");
    dlg.close(DialogResult::Ok);
    ASSERT_TRUE(!dlg.is_open());
    ASSERT_EQ(dlg.result(), DialogResult::Ok);
    return true;
}

TEST(dialog_close_emits_signal) {
    MessageDialog dlg("T", "M");
    DialogResult received = DialogResult::Cancel;
    dlg.on_closed.connect([&](DialogResult r) { received = r; });
    dlg.close(DialogResult::Ok);
    ASSERT_EQ(received, DialogResult::Ok);
    return true;
}

TEST(dialog_close_default_cancel) {
    MessageDialog dlg("T", "M");
    dlg.close();
    ASSERT_EQ(dlg.result(), DialogResult::Cancel);
    return true;
}

// ===========================================================================
// MessageDialog
// ===========================================================================

TEST(message_dialog_create) {
    MessageDialog dlg("Warning", "Something happened", MessageDialog::Type::Warning);
    ASSERT_EQ(dlg.title(), "Warning");
    ASSERT_EQ(dlg.message(), "Something happened");
    ASSERT_EQ(dlg.type(), MessageDialog::Type::Warning);
    ASSERT_TRUE(dlg.is_open());
    return true;
}

TEST(message_dialog_types) {
    MessageDialog info("I", "info", MessageDialog::Type::Info);
    ASSERT_EQ(info.type(), MessageDialog::Type::Info);

    MessageDialog warn("W", "warn", MessageDialog::Type::Warning);
    ASSERT_EQ(warn.type(), MessageDialog::Type::Warning);

    MessageDialog err("E", "err", MessageDialog::Type::Error);
    ASSERT_EQ(err.type(), MessageDialog::Type::Error);

    MessageDialog q("Q", "q", MessageDialog::Type::Question);
    ASSERT_EQ(q.type(), MessageDialog::Type::Question);
    return true;
}

TEST(message_dialog_draw_no_crash) {
    // draw() without ImGui context should be a no-op (guarded by open_ check)
    MessageDialog dlg("T", "M");
    dlg.draw(); // should not crash
    ASSERT_TRUE(dlg.is_open());
    return true;
}

TEST(message_dialog_close_ok) {
    MessageDialog dlg("T", "M");
    dlg.close(DialogResult::Ok);
    ASSERT_TRUE(!dlg.is_open());
    ASSERT_EQ(dlg.result(), DialogResult::Ok);
    return true;
}

// ===========================================================================
// ConfirmDialog
// ===========================================================================

TEST(confirm_dialog_create) {
    ConfirmDialog dlg("Confirm", "Are you sure?");
    ASSERT_EQ(dlg.title(), "Confirm");
    ASSERT_EQ(dlg.message(), "Are you sure?");
    ASSERT_TRUE(dlg.is_open());
    return true;
}

TEST(confirm_dialog_yes) {
    ConfirmDialog dlg("C", "Q");
    dlg.close(DialogResult::Yes);
    ASSERT_EQ(dlg.result(), DialogResult::Yes);
    ASSERT_TRUE(!dlg.is_open());
    return true;
}

TEST(confirm_dialog_no) {
    ConfirmDialog dlg("C", "Q");
    dlg.close(DialogResult::No);
    ASSERT_EQ(dlg.result(), DialogResult::No);
    return true;
}

TEST(confirm_dialog_signal) {
    ConfirmDialog dlg("C", "Q");
    bool got_yes = false;
    dlg.on_closed.connect([&](DialogResult r) {
        got_yes = (r == DialogResult::Yes);
    });
    dlg.close(DialogResult::Yes);
    ASSERT_TRUE(got_yes);
    return true;
}

// ===========================================================================
// InputDialog
// ===========================================================================

TEST(input_dialog_create) {
    InputDialog dlg("Input", "Enter name:", "default");
    ASSERT_EQ(dlg.title(), "Input");
    ASSERT_EQ(dlg.prompt(), "Enter name:");
    ASSERT_EQ(dlg.input_value(), "default");
    ASSERT_TRUE(dlg.is_open());
    return true;
}

TEST(input_dialog_empty_default) {
    InputDialog dlg("Input", "Enter:");
    ASSERT_EQ(dlg.input_value(), "");
    return true;
}

TEST(input_dialog_close_ok) {
    InputDialog dlg("I", "P", "val");
    dlg.close(DialogResult::Ok);
    ASSERT_EQ(dlg.result(), DialogResult::Ok);
    ASSERT_EQ(dlg.input_value(), "val");
    return true;
}

// ===========================================================================
// FilePickerDialog
// ===========================================================================

TEST(file_picker_dialog_create_open) {
    FilePickerDialog dlg("Open File", FilePickerDialog::Mode::Open, {".mp4", ".mov"});
    ASSERT_EQ(dlg.title(), "Open File");
    ASSERT_EQ(dlg.mode(), FilePickerDialog::Mode::Open);
    ASSERT_EQ(static_cast<i32>(dlg.filters().size()), 2);
    ASSERT_EQ(dlg.filters()[0], ".mp4");
    ASSERT_EQ(dlg.filters()[1], ".mov");
    ASSERT_TRUE(dlg.is_open());
    ASSERT_TRUE(dlg.selected_path().empty());
    return true;
}

TEST(file_picker_dialog_create_save) {
    FilePickerDialog dlg("Save File", FilePickerDialog::Mode::Save);
    ASSERT_EQ(dlg.mode(), FilePickerDialog::Mode::Save);
    ASSERT_TRUE(dlg.filters().empty());
    return true;
}

TEST(file_picker_dialog_create_folder) {
    FilePickerDialog dlg("Select Folder", FilePickerDialog::Mode::SelectFolder);
    ASSERT_EQ(dlg.mode(), FilePickerDialog::Mode::SelectFolder);
    return true;
}

TEST(file_picker_dialog_set_dir) {
    FilePickerDialog dlg("Open", FilePickerDialog::Mode::Open);
    dlg.set_current_dir("/tmp");
    ASSERT_EQ(dlg.current_dir(), "/tmp");
    return true;
}

// ===========================================================================
// ProgressDialog
// ===========================================================================

TEST(progress_dialog_create) {
    ProgressDialog dlg("Exporting", "Rendering frames...");
    ASSERT_EQ(dlg.title(), "Exporting");
    ASSERT_EQ(dlg.message(), "Rendering frames...");
    ASSERT_NEAR(dlg.progress(), 0.0f, 0.001f);
    ASSERT_TRUE(!dlg.is_cancelled());
    ASSERT_TRUE(dlg.show_cancel());
    ASSERT_TRUE(dlg.is_open());
    return true;
}

TEST(progress_dialog_set_progress) {
    ProgressDialog dlg("P", "M");
    dlg.set_progress(50.0f);
    ASSERT_NEAR(dlg.progress(), 50.0f, 0.001f);

    dlg.set_progress(100.0f);
    ASSERT_NEAR(dlg.progress(), 100.0f, 0.001f);
    return true;
}

TEST(progress_dialog_clamp_progress) {
    ProgressDialog dlg("P", "M");
    dlg.set_progress(-10.0f);
    ASSERT_NEAR(dlg.progress(), 0.0f, 0.001f);

    dlg.set_progress(200.0f);
    ASSERT_NEAR(dlg.progress(), 100.0f, 0.001f);
    return true;
}

TEST(progress_dialog_set_message) {
    ProgressDialog dlg("P", "Initial");
    dlg.set_message("Updated");
    ASSERT_EQ(dlg.message(), "Updated");
    return true;
}

TEST(progress_dialog_cancel) {
    ProgressDialog dlg("P", "M");
    ASSERT_TRUE(!dlg.is_cancelled());
    dlg.close(DialogResult::Cancel);
    // Note: cancelled_ is set by draw() button click in real usage;
    // close() just sets result. Test the close path.
    ASSERT_TRUE(!dlg.is_open());
    ASSERT_EQ(dlg.result(), DialogResult::Cancel);
    return true;
}

TEST(progress_dialog_show_cancel_toggle) {
    ProgressDialog dlg("P", "M");
    ASSERT_TRUE(dlg.show_cancel());
    dlg.set_show_cancel(false);
    ASSERT_TRUE(!dlg.show_cancel());
    return true;
}

// ===========================================================================
// DialogManager
// ===========================================================================

TEST(dialog_manager_singleton) {
    auto& mgr1 = DialogManager::instance();
    auto& mgr2 = DialogManager::instance();
    ASSERT_EQ(&mgr1, &mgr2);
    return true;
}

TEST(dialog_manager_show_and_count) {
    auto& mgr = DialogManager::instance();
    mgr.clear();

    ASSERT_TRUE(!mgr.has_active_dialog());
    ASSERT_EQ(mgr.dialog_count(), 0);

    auto dlg = std::make_shared<MessageDialog>("T", "M");
    mgr.show(dlg);
    ASSERT_TRUE(mgr.has_active_dialog());
    ASSERT_EQ(mgr.dialog_count(), 1);

    mgr.clear();
    return true;
}

TEST(dialog_manager_draw_removes_closed) {
    auto& mgr = DialogManager::instance();
    mgr.clear();

    auto dlg1 = std::make_shared<MessageDialog>("T1", "M1");
    auto dlg2 = std::make_shared<MessageDialog>("T2", "M2");
    mgr.show(dlg1);
    mgr.show(dlg2);
    ASSERT_EQ(mgr.dialog_count(), 2);

    // Close one dialog
    dlg1->close(DialogResult::Ok);
    mgr.draw_all();

    ASSERT_EQ(mgr.dialog_count(), 1);
    ASSERT_TRUE(mgr.has_active_dialog());

    // Close the other
    dlg2->close(DialogResult::Cancel);
    mgr.draw_all();

    ASSERT_EQ(mgr.dialog_count(), 0);
    ASSERT_TRUE(!mgr.has_active_dialog());

    mgr.clear();
    return true;
}

TEST(dialog_manager_show_message_helper) {
    auto& mgr = DialogManager::instance();
    mgr.clear();

    mgr.show_message("Info", "Hello", MessageDialog::Type::Info);
    ASSERT_EQ(mgr.dialog_count(), 1);
    ASSERT_TRUE(mgr.has_active_dialog());

    mgr.clear();
    return true;
}

TEST(dialog_manager_show_confirm_helper) {
    auto& mgr = DialogManager::instance();
    mgr.clear();

    bool callback_result = false;
    bool callback_called = false;
    mgr.show_confirm("Confirm", "Sure?", [&](bool yes) {
        callback_called = true;
        callback_result = yes;
    });
    ASSERT_EQ(mgr.dialog_count(), 1);

    mgr.clear();
    return true;
}

TEST(dialog_manager_show_input_helper) {
    auto& mgr = DialogManager::instance();
    mgr.clear();

    std::string received;
    mgr.show_input("Input", "Name:", [&](std::string val) {
        received = val;
    }, "default");
    ASSERT_EQ(mgr.dialog_count(), 1);

    mgr.clear();
    return true;
}

TEST(dialog_manager_clear) {
    auto& mgr = DialogManager::instance();
    mgr.clear();

    mgr.show(std::make_shared<MessageDialog>("A", "B"));
    mgr.show(std::make_shared<ConfirmDialog>("C", "D"));
    mgr.show(std::make_shared<ProgressDialog>("E", "F"));
    ASSERT_EQ(mgr.dialog_count(), 3);

    mgr.clear();
    ASSERT_EQ(mgr.dialog_count(), 0);
    ASSERT_TRUE(!mgr.has_active_dialog());
    return true;
}

TEST(dialog_manager_null_dialog_ignored) {
    auto& mgr = DialogManager::instance();
    mgr.clear();

    mgr.show(nullptr);
    ASSERT_EQ(mgr.dialog_count(), 0);

    mgr.clear();
    return true;
}

// ===========================================================================
// MenuItem
// ===========================================================================

TEST(menu_item_separator) {
    MenuItem sep = MenuItem::separator();
    ASSERT_TRUE(sep.is_separator);
    ASSERT_TRUE(sep.label.empty());
    ASSERT_TRUE(sep.action.empty());
    return true;
}

TEST(menu_item_defaults) {
    MenuItem item;
    ASSERT_TRUE(item.enabled);
    ASSERT_TRUE(!item.checked);
    ASSERT_TRUE(!item.is_separator);
    ASSERT_TRUE(item.submenu.empty());
    return true;
}

TEST(menu_item_submenu) {
    MenuItem parent;
    parent.label = "Parent";
    parent.submenu.push_back({"Child1", "", "child1", true, false, false, {}});
    parent.submenu.push_back({"Child2", "", "child2", true, false, false, {}});
    ASSERT_EQ(static_cast<i32>(parent.submenu.size()), 2);
    ASSERT_EQ(parent.submenu[0].label, "Child1");
    ASSERT_EQ(parent.submenu[1].action, "child2");
    return true;
}

// ===========================================================================
// MainMenu
// ===========================================================================

TEST(main_menu_build_default) {
    MainMenu menu;
    menu.build_default_menu();

    // Should have 7 top-level menus: File, Edit, View, Clip, Sequence, Window, Help
    ASSERT_EQ(menu.menu_count(), 7);

    const auto& menus = menu.menus();
    ASSERT_EQ(menus[0].name, "File");
    ASSERT_EQ(menus[1].name, "Edit");
    ASSERT_EQ(menus[2].name, "View");
    ASSERT_EQ(menus[3].name, "Clip");
    ASSERT_EQ(menus[4].name, "Sequence");
    ASSERT_EQ(menus[5].name, "Window");
    ASSERT_EQ(menus[6].name, "Help");
    return true;
}

TEST(main_menu_file_menu_items) {
    MainMenu menu;
    menu.build_default_menu();

    const auto& file_items = menu.menus()[0].items;
    // File menu should have: New, Open, Open Recent, Save, Save As, sep, Import, Export, sep, Preferences, sep, Exit
    ASSERT_TRUE(static_cast<i32>(file_items.size()) >= 10);
    ASSERT_EQ(file_items[0].action, "file.new");
    ASSERT_EQ(file_items[1].action, "file.open");
    ASSERT_EQ(file_items[2].action, "file.open_recent");
    ASSERT_TRUE(!file_items[2].submenu.empty()); // Open Recent has submenu
    return true;
}

TEST(main_menu_set_enabled) {
    MainMenu menu;
    menu.build_default_menu();

    // Undo should start enabled
    const MenuItem* undo = menu.find_item("edit.undo");
    ASSERT_TRUE(undo != nullptr);
    ASSERT_TRUE(undo->enabled);

    menu.set_enabled("edit.undo", false);
    undo = menu.find_item("edit.undo");
    ASSERT_TRUE(undo != nullptr);
    ASSERT_TRUE(!undo->enabled);

    menu.set_enabled("edit.undo", true);
    undo = menu.find_item("edit.undo");
    ASSERT_TRUE(undo->enabled);
    return true;
}

TEST(main_menu_set_checked) {
    MainMenu menu;
    menu.build_default_menu();

    const MenuItem* item = menu.find_item("view.toggle_timeline");
    ASSERT_TRUE(item != nullptr);
    ASSERT_TRUE(!item->checked);

    menu.set_checked("view.toggle_timeline", true);
    item = menu.find_item("view.toggle_timeline");
    ASSERT_TRUE(item->checked);

    menu.set_checked("view.toggle_timeline", false);
    item = menu.find_item("view.toggle_timeline");
    ASSERT_TRUE(!item->checked);
    return true;
}

TEST(main_menu_find_item_not_found) {
    MainMenu menu;
    menu.build_default_menu();

    const MenuItem* item = menu.find_item("nonexistent.action");
    ASSERT_TRUE(item == nullptr);
    return true;
}

TEST(main_menu_find_item_in_submenu) {
    MainMenu menu;
    menu.build_default_menu();

    // Workspace items are nested in Window > Workspace submenu
    const MenuItem* editing = menu.find_item("window.workspace.editing");
    ASSERT_TRUE(editing != nullptr);
    ASSERT_EQ(editing->label, "Editing");

    const MenuItem* audio = menu.find_item("window.workspace.audio");
    ASSERT_TRUE(audio != nullptr);
    ASSERT_EQ(audio->label, "Audio");
    return true;
}

TEST(main_menu_set_enabled_nonexistent) {
    MainMenu menu;
    menu.build_default_menu();
    // Should not crash
    menu.set_enabled("does.not.exist", false);
    menu.set_checked("does.not.exist", true);
    return true;
}

TEST(main_menu_on_action_signal) {
    MainMenu menu;
    menu.build_default_menu();

    std::string received_action;
    menu.on_action.connect([&](std::string action) {
        received_action = action;
    });

    // Simulate action emission
    menu.on_action.emit("file.save");
    ASSERT_EQ(received_action, "file.save");
    return true;
}

TEST(main_menu_set_menu_replace) {
    MainMenu menu;
    menu.build_default_menu();

    // Replace Help menu
    std::vector<MenuItem> new_help = {
        {"About HoLa", "", "help.about_hola", true, false, false, {}},
    };
    menu.set_menu("Help", new_help);

    const auto& menus = menu.menus();
    // Find Help menu
    bool found = false;
    for (const auto& m : menus) {
        if (m.name == "Help") {
            ASSERT_EQ(static_cast<i32>(m.items.size()), 1);
            ASSERT_EQ(m.items[0].action, "help.about_hola");
            found = true;
            break;
        }
    }
    ASSERT_TRUE(found);
    return true;
}

TEST(main_menu_set_menu_add_new) {
    MainMenu menu;
    menu.build_default_menu();
    i32 original_count = menu.menu_count();

    std::vector<MenuItem> custom = {
        {"Custom Action", "", "custom.action", true, false, false, {}},
    };
    menu.set_menu("Custom", custom);

    ASSERT_EQ(menu.menu_count(), original_count + 1);

    const MenuItem* item = menu.find_item("custom.action");
    ASSERT_TRUE(item != nullptr);
    ASSERT_EQ(item->label, "Custom Action");
    return true;
}

TEST(main_menu_draw_no_crash) {
    MainMenu menu;
    menu.build_default_menu();
    menu.draw(); // should not crash without ImGui context
    return true;
}

TEST(main_menu_empty) {
    MainMenu menu;
    ASSERT_EQ(menu.menu_count(), 0);
    ASSERT_TRUE(menu.find_item("anything") == nullptr);
    menu.draw(); // no crash
    return true;
}

TEST(main_menu_edit_menu_items) {
    MainMenu menu;
    menu.build_default_menu();

    const MenuItem* undo = menu.find_item("edit.undo");
    ASSERT_TRUE(undo != nullptr);
    ASSERT_EQ(undo->shortcut, "Ctrl+Z");

    const MenuItem* redo = menu.find_item("edit.redo");
    ASSERT_TRUE(redo != nullptr);
    ASSERT_EQ(redo->shortcut, "Ctrl+Y");

    const MenuItem* cut = menu.find_item("edit.cut");
    ASSERT_TRUE(cut != nullptr);

    const MenuItem* select_all = menu.find_item("edit.select_all");
    ASSERT_TRUE(select_all != nullptr);
    return true;
}

TEST(main_menu_sequence_menu) {
    MainMenu menu;
    menu.build_default_menu();

    const MenuItem* new_seq = menu.find_item("sequence.new");
    ASSERT_TRUE(new_seq != nullptr);
    ASSERT_EQ(new_seq->shortcut, "Ctrl+Shift+N");

    const MenuItem* render = menu.find_item("sequence.render_in_to_out");
    ASSERT_TRUE(render != nullptr);
    return true;
}

// ===========================================================================
// Workbench
// ===========================================================================

TEST(workbench_register_panel_tracks_registry_and_metadata) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    InMemoryMetadataStore metadata;
    ui::Workbench workbench;
    workbench.attach_registry(&registry);
    workbench.attach_metadata_store(&metadata);

    ui::WorkbenchPanelState panel;
    panel.panel_key = "timeline";
    panel.title = "Timeline";

    auto panel_id = workbench.register_panel(panel);
    ASSERT_TRUE(panel_id.ok());
    ASSERT_TRUE(!panel_id.value().is_nil());

    const ui::WorkbenchPanelState* stored = workbench.panel_by_key("timeline");
    ASSERT_TRUE(stored != nullptr);
    ASSERT_EQ(stored->title, "Timeline");
    ASSERT_TRUE(!stored->dock_node_id.is_nil());
    ASSERT_EQ(stored->lifecycle, ui::WorkbenchPanelLifecycle::Docked);
    ASSERT_TRUE(registry.contains(panel_id.value()));
    ASSERT_TRUE(metadata.has(panel_id.value(), "ui.workbench.panel_key"));
    ASSERT_TRUE(metadata.has(panel_id.value(), "ui.workbench.title"));
    ASSERT_TRUE(!workbench.audit_records().empty());

    registry.clear();
    return true;
}

TEST(workbench_snapshot_roundtrip_restores_layout_and_bridges) {
    ui::Workbench workbench;

    ui::WorkbenchPanelState timeline;
    timeline.panel_key = "timeline";
    timeline.title = "Timeline";
    auto timeline_id = workbench.register_panel(timeline);
    ASSERT_TRUE(timeline_id.ok());

    ui::WorkbenchPanelState inspector;
    inspector.panel_key = "inspector";
    inspector.title = "Inspector";
    auto inspector_id = workbench.register_panel(inspector);
    ASSERT_TRUE(inspector_id.ok());

    auto dock_node = workbench.dock_panel(inspector_id.value(),
                                          ui::WorkbenchDockPlacement::Right,
                                          timeline_id.value(),
                                          0.35f);
    ASSERT_TRUE(dock_node.ok());
    ASSERT_TRUE(!dock_node.value().is_nil());

    ui::WorkbenchBridgeState bridge;
    bridge.source_panel_id = timeline_id.value();
    bridge.channel = ui::WorkbenchBridgeChannel::Timeline;
    bridge.endpoint = "timeline://selection";
    bridge.descriptor = "selection-sync";
    auto bridge_id = workbench.upsert_bridge(bridge);
    ASSERT_TRUE(bridge_id.ok());

    auto snapshot = workbench.capture_snapshot("roundtrip");
    ASSERT_TRUE(snapshot.ok());
    ASSERT_EQ(static_cast<i32>(snapshot.value().panels.size()), 2);
    ASSERT_EQ(static_cast<i32>(snapshot.value().bridges.size()), 1);
    ASSERT_TRUE(snapshot.value().dock_nodes.size() >= 3);

    auto serialized = workbench.serialize_snapshot(snapshot.value());
    ASSERT_TRUE(serialized.ok());
    ASSERT_TRUE(serialized.value().find("\"timeline://selection\"") != std::string::npos);

    ui::Workbench restored;
    auto parsed = restored.deserialize_snapshot(serialized.value());
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(static_cast<i32>(parsed.value().panels.size()), 2);
    ASSERT_EQ(static_cast<i32>(parsed.value().bridges.size()), 1);

    auto restore_status = restored.restore_snapshot(parsed.value(), false);
    ASSERT_TRUE(restore_status.ok());
    ASSERT_EQ(static_cast<i32>(restored.panels().size()), 2);
    ASSERT_EQ(static_cast<i32>(restored.bridges().size()), 1);

    const ui::WorkbenchPanelState* restored_inspector = restored.panel_by_key("inspector");
    ASSERT_TRUE(restored_inspector != nullptr);
    ASSERT_TRUE(!restored_inspector->dock_node_id.is_nil());
    ASSERT_EQ(restored_inspector->lifecycle, ui::WorkbenchPanelLifecycle::Docked);

    return true;
}

TEST(workbench_diagnostics_recovery_drops_broken_bridges_and_retries_tasks) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    ui::Workbench workbench;
    workbench.attach_registry(&registry);

    ui::WorkbenchPanelState panel;
    panel.panel_key = "browser";
    panel.title = "Browser";
    auto panel_id = workbench.register_panel(panel);
    ASSERT_TRUE(panel_id.ok());

    ui::WorkbenchBridgeState bridge;
    bridge.source_panel_id = panel_id.value();
    bridge.channel = ui::WorkbenchBridgeChannel::Project;
    bridge.endpoint = "project://ghost";
    bridge.target_object_id = StableId::generate();
    auto bridge_id = workbench.upsert_bridge(bridge);
    ASSERT_TRUE(bridge_id.ok());

    ui::WorkbenchTaskStateInfo task;
    task.name = "Render Preview";
    task.batch_key = "preview";
    task.scope_panel_ids.push_back(panel_id.value());
    task.state = ui::WorkbenchTaskState::Failed;
    task.progress = 0.25f;
    task.retryable = true;
    task.last_error = "encoder crashed";
    auto task_id = workbench.register_task(task);
    ASSERT_TRUE(task_id.ok());

    auto report = workbench.diagnose();
    ASSERT_TRUE(!report.healthy());

    auto plan = workbench.build_recovery_plan(report);
    ASSERT_TRUE(plan.actions.size() >= 2);

    bool has_drop_bridge = false;
    bool has_retry_task = false;
    for (const auto& action : plan.actions) {
        if (action.kind == ui::WorkbenchRecoveryActionKind::DropBrokenBridge &&
            action.subject_id == bridge_id.value()) {
            has_drop_bridge = true;
        }
        if (action.kind == ui::WorkbenchRecoveryActionKind::RetryTask &&
            action.subject_id == task_id.value()) {
            has_retry_task = true;
        }
    }

    ASSERT_TRUE(has_drop_bridge);
    ASSERT_TRUE(has_retry_task);
    ASSERT_TRUE(workbench.apply_recovery_plan(plan).ok());
    ASSERT_TRUE(workbench.bridges().empty());

    auto recovered_tasks = workbench.tasks();
    ASSERT_EQ(static_cast<i32>(recovered_tasks.size()), 1);
    ASSERT_EQ(recovered_tasks[0].state, ui::WorkbenchTaskState::Queued);
    ASSERT_NEAR(recovered_tasks[0].progress, 0.0f, 0.001f);
    ASSERT_TRUE(recovered_tasks[0].last_error.empty());

    registry.clear();
    return true;
}

TEST(workbench_bridge_contract_roundtrip_upserts_runtime_bridge) {
    ui::Workbench workbench;

    ui::WorkbenchPanelState panel;
    panel.panel_key = "timeline";
    panel.title = "Timeline";
    auto panel_id = workbench.register_panel(panel);
    ASSERT_TRUE(panel_id.ok());

    ui::WorkbenchBridgeContract contract;
    contract.contract_key = "timeline.selection_sync";
    contract.display_name = "Timeline Selection Sync";
    contract.endpoint_key = "timeline://selection";
    contract.target_module = "timeline";
    contract.workspace_key = "edit";
    contract.channel = ui::WorkbenchBridgeChannel::Timeline;
    contract.capabilities = ui::WorkbenchBridgeCapability::ObserveTimeline |
                            ui::WorkbenchBridgeCapability::AuditMirror;
    contract.related_object_ids.push_back(StableId::generate());
    contract.metadata_keys = {"selection", "cursor"};
    contract.tags = {"sync", "timeline"};

    auto serialized = ui::serialize_workbench_bridge_contract(contract);
    ASSERT_TRUE(serialized.ok());
    ASSERT_TRUE(serialized.value().find("\"timeline://selection\"") != std::string::npos);

    auto parsed = ui::deserialize_workbench_bridge_contract(serialized.value());
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(parsed.value().contract_key, contract.contract_key);
    ASSERT_EQ(parsed.value().display_name, contract.display_name);
    ASSERT_EQ(parsed.value().target_module, contract.target_module);
    ASSERT_EQ(parsed.value().workspace_key, contract.workspace_key);
    ASSERT_EQ(static_cast<i32>(parsed.value().channel), static_cast<i32>(contract.channel));
    ASSERT_TRUE(ui::workbench_bridge_has_capability(parsed.value().capabilities,
                                                    ui::WorkbenchBridgeCapability::ObserveTimeline));
    ASSERT_TRUE(ui::workbench_bridge_has_capability(parsed.value().capabilities,
                                                    ui::WorkbenchBridgeCapability::AuditMirror));
    ASSERT_EQ(static_cast<i32>(parsed.value().metadata_keys.size()), 2);
    ASSERT_EQ(static_cast<i32>(parsed.value().tags.size()), 2);
    ASSERT_EQ(static_cast<i32>(parsed.value().related_object_ids.size()), 1);

    auto bridge_id = ui::upsert_workbench_bridge_contract(workbench,
                                                          panel_id.value(),
                                                          {},
                                                          parsed.value());
    ASSERT_TRUE(bridge_id.ok());

    auto bridges = workbench.bridges();
    ASSERT_EQ(static_cast<i32>(bridges.size()), 1);
    ASSERT_EQ(bridges[0].id, bridge_id.value());
    ASSERT_EQ(bridges[0].source_panel_id, panel_id.value());
    ASSERT_EQ(bridges[0].endpoint, contract.endpoint_key);
    ASSERT_TRUE(!bridges[0].descriptor.empty());

    auto decoded = ui::decode_workbench_bridge_contract(bridges[0]);
    ASSERT_TRUE(decoded.ok());
    ASSERT_EQ(decoded.value().display_name, contract.display_name);
    ASSERT_EQ(decoded.value().endpoint_key, contract.endpoint_key);
    ASSERT_TRUE(ui::workbench_bridge_has_capability(decoded.value().capabilities,
                                                    ui::WorkbenchBridgeCapability::ObserveTimeline));

    const ui::WorkbenchPanelState* stored_panel = workbench.panel(panel_id.value());
    ASSERT_TRUE(stored_panel != nullptr);
    ASSERT_EQ(stored_panel->bridge_id, bridge_id.value());

    return true;
}

TEST(workbench_governance_bundle_roundtrip_and_result_card) {
    auto& registry = ObjectRegistry::instance();
    registry.clear();

    ui::Workbench workbench;
    workbench.attach_registry(&registry);

    ui::WorkbenchPanelState panel;
    panel.panel_key = "browser";
    panel.title = "Browser";
    auto panel_id = workbench.register_panel(panel);
    ASSERT_TRUE(panel_id.ok());

    ui::WorkbenchBridgeContract contract;
    contract.contract_key = "browser.project_sync";
    contract.display_name = "Browser Project Sync";
    contract.endpoint_key = "project://ghost";
    contract.target_module = "project";
    contract.channel = ui::WorkbenchBridgeChannel::Project;
    contract.capabilities = ui::WorkbenchBridgeCapability::ReadProject |
                            ui::WorkbenchBridgeCapability::AuditMirror;

    auto bridge_id = ui::upsert_workbench_bridge_contract(workbench,
                                                          panel_id.value(),
                                                          StableId::generate(),
                                                          contract);
    ASSERT_TRUE(bridge_id.ok());

    ui::WorkbenchTaskStateInfo task;
    task.name = "Proxy Batch";
    task.batch_key = "proxy_batch";
    task.scope_panel_ids.push_back(panel_id.value());
    task.state = ui::WorkbenchTaskState::Failed;
    task.progress = 0.5f;
    task.retryable = true;
    task.last_error = "transcoder offline";
    auto task_id = workbench.register_task(task);
    ASSERT_TRUE(task_id.ok());

    auto bundle = ui::capture_workbench_governance_bundle(workbench, "nightly_governance");
    ASSERT_TRUE(bundle.ok());
    ASSERT_EQ(bundle.value().label, "nightly_governance");
    ASSERT_EQ(static_cast<i32>(bundle.value().snapshot.bridges.size()), 1);
    ASSERT_EQ(static_cast<i32>(bundle.value().tasks.size()), 1);
    ASSERT_TRUE(!bundle.value().diagnostic.healthy());
    ASSERT_TRUE(!bundle.value().recovery.actions.empty());
    ASSERT_TRUE(!bundle.value().audits.empty());

    auto json = ui::serialize_workbench_governance_bundle(workbench, bundle.value());
    ASSERT_TRUE(json.ok());
    ASSERT_TRUE(json.value().find("\"snapshot_json\"") != std::string::npos);
    ASSERT_TRUE(json.value().find("\"nightly_governance\"") != std::string::npos);

    auto parsed = ui::deserialize_workbench_governance_bundle(workbench, json.value());
    ASSERT_TRUE(parsed.ok());
    ASSERT_EQ(parsed.value().label, bundle.value().label);
    ASSERT_EQ(static_cast<i32>(parsed.value().snapshot.bridges.size()), 1);
    ASSERT_EQ(static_cast<i32>(parsed.value().tasks.size()), 1);
    ASSERT_EQ(static_cast<i32>(parsed.value().diagnostic.issues.size()),
              static_cast<i32>(bundle.value().diagnostic.issues.size()));

    const auto bundle_path = std::filesystem::temp_directory_path() /
        ("hola_workbench_governance_" + std::to_string(bundle.value().exported_at_ms) + ".json");
    ASSERT_TRUE(ui::save_workbench_governance_bundle(workbench,
                                                     bundle.value(),
                                                     bundle_path.string()).ok());
    auto loaded = ui::load_workbench_governance_bundle(workbench, bundle_path.string());
    std::filesystem::remove(bundle_path);
    ASSERT_TRUE(loaded.ok());
    ASSERT_EQ(loaded.value().label, bundle.value().label);
    ASSERT_EQ(static_cast<i32>(loaded.value().tasks.size()), 1);

    auto card = ui::make_workbench_result_card(bundle.value());
    ASSERT_EQ(card.category, "ui.workbench");
    ASSERT_TRUE(card.title.find("nightly_governance") != std::string::npos);
    ASSERT_TRUE(card.get_parameter("issue_count").has_value());
    ASSERT_EQ(card.get_parameter("issue_count").value(),
              std::to_string(bundle.value().diagnostic.issues.size()));
    ASSERT_TRUE(card.get_parameter("recovery_actions").has_value());
    ASSERT_EQ(card.get_parameter("recovery_actions").value(),
              std::to_string(bundle.value().recovery.actions.size()));
    ASSERT_TRUE(!card.notes.empty());
    ASSERT_TRUE(std::find(card.tags.begin(), card.tags.end(), "governance") != card.tags.end());
    ASSERT_EQ(card.quality, vis::ResultCard::QualityLevel::Review);

    registry.clear();
    return true;
}

TEST(workbench_restore_snapshot_records_undo_command) {
    auto workbench = std::make_shared<ui::Workbench>();
    UndoStack undo_stack;
    workbench->attach_undo_stack(&undo_stack);

    ui::WorkbenchPanelState panel;
    panel.panel_key = "media";
    panel.title = "Media";
    auto panel_id = workbench->register_panel(panel);
    ASSERT_TRUE(panel_id.ok());

    auto docked_snapshot = workbench->capture_snapshot("docked");
    ASSERT_TRUE(docked_snapshot.ok());

    ASSERT_TRUE(workbench->float_panel(panel_id.value(), {32.0f, 48.0f, 640.0f, 360.0f}).ok());
    const ui::WorkbenchPanelState* floating = workbench->panel(panel_id.value());
    ASSERT_TRUE(floating != nullptr);
    ASSERT_EQ(floating->lifecycle, ui::WorkbenchPanelLifecycle::Floating);

    ASSERT_TRUE(workbench->restore_snapshot(docked_snapshot.value(), true).ok());
    ASSERT_EQ(undo_stack.count(), 1);
    ASSERT_TRUE(undo_stack.can_undo());

    const ui::WorkbenchPanelState* docked = workbench->panel(panel_id.value());
    ASSERT_TRUE(docked != nullptr);
    ASSERT_EQ(docked->lifecycle, ui::WorkbenchPanelLifecycle::Docked);

    undo_stack.undo();
    floating = workbench->panel(panel_id.value());
    ASSERT_TRUE(floating != nullptr);
    ASSERT_EQ(floating->lifecycle, ui::WorkbenchPanelLifecycle::Floating);

    undo_stack.redo();
    docked = workbench->panel(panel_id.value());
    ASSERT_TRUE(docked != nullptr);
    ASSERT_EQ(docked->lifecycle, ui::WorkbenchPanelLifecycle::Docked);

    return true;
}

TEST(workbench_script_api_bridge_registers_and_executes_functions) {
    auto workbench = std::make_shared<ui::Workbench>();

    ui::WorkbenchPanelState panel;
    panel.panel_key = "browser";
    panel.title = "Browser";
    auto panel_id = workbench->register_panel(panel);
    ASSERT_TRUE(panel_id.ok());

    automation::TaskQueue queue;
    ui::WorkbenchAutomationBridge automation_bridge(workbench, &queue);
    ui::WorkbenchScriptApiBridge script_bridge(workbench, &automation_bridge);

    auto& api = automation::ScriptAPI::instance();
    struct ApiReset {
        automation::ScriptAPI& api;
        ~ApiReset() { api.clear(); }
    } api_reset{api};
    api.clear();

    script_bridge.register_functions(api);
    ASSERT_TRUE(api.has("workbench.capture_snapshot"));
    ASSERT_TRUE(api.has("workbench.restore_snapshot"));
    ASSERT_TRUE(api.has("workbench.diagnose"));
    ASSERT_TRUE(api.has("workbench.recover"));
    ASSERT_TRUE(api.has("workbench.enqueue_batch"));

    auto panels = api.call("workbench.list_panels", {});
    ASSERT_TRUE(panels.ok());
    ASSERT_TRUE(automation::script_to_string(panels.value()).find("\"browser\"") != std::string::npos);

    auto snapshot = api.call("workbench.capture_snapshot",
                             {automation::ScriptValue{std::string("script_snapshot")}});
    ASSERT_TRUE(snapshot.ok());
    const auto snapshot_json = automation::script_to_string(snapshot.value());
    ASSERT_TRUE(snapshot_json.find("\"script_snapshot\"") != std::string::npos);

    ASSERT_TRUE(workbench->float_panel(panel_id.value(), {24.0f, 32.0f, 640.0f, 360.0f}).ok());
    auto restore = api.call("workbench.restore_snapshot",
                            {automation::ScriptValue{snapshot_json}});
    ASSERT_TRUE(restore.ok());
    ASSERT_TRUE(automation::script_to_bool(restore.value()));

    const ui::WorkbenchPanelState* restored_panel = workbench->panel(panel_id.value());
    ASSERT_TRUE(restored_panel != nullptr);
    ASSERT_EQ(restored_panel->lifecycle, ui::WorkbenchPanelLifecycle::Docked);

    ui::WorkbenchBridgeContract contract;
    contract.contract_key = "browser.project_sync";
    contract.display_name = "Browser Project Sync";
    contract.endpoint_key = "project://ghost";
    contract.target_module = "project";
    contract.channel = ui::WorkbenchBridgeChannel::Project;
    contract.capabilities = ui::WorkbenchBridgeCapability::ReadProject |
                            ui::WorkbenchBridgeCapability::AuditMirror;
    auto bridge_id = ui::upsert_workbench_bridge_contract(*workbench,
                                                          panel_id.value(),
                                                          {},
                                                          contract);
    ASSERT_TRUE(bridge_id.ok());
    ASSERT_TRUE(workbench->mark_bridge_health(bridge_id.value(), false, "bridge desynchronized").ok());

    ui::WorkbenchTaskStateInfo failed_task;
    failed_task.name = "Retry Proxy";
    failed_task.batch_key = "retry_proxy";
    failed_task.scope_panel_ids.push_back(panel_id.value());
    failed_task.state = ui::WorkbenchTaskState::Failed;
    failed_task.retryable = true;
    failed_task.last_error = "transcoder failed";
    auto failed_task_id = workbench->register_task(failed_task);
    ASSERT_TRUE(failed_task_id.ok());

    auto diagnose = api.call("workbench.diagnose", {});
    ASSERT_TRUE(diagnose.ok());
    const auto diagnose_json = automation::script_to_string(diagnose.value());
    ASSERT_TRUE(diagnose_json.find("\"diagnostic\"") != std::string::npos);
    ASSERT_TRUE(diagnose_json.find("bridge.unhealthy") != std::string::npos);

    auto enqueued = api.call("workbench.enqueue_batch",
                             {automation::ScriptValue{std::string("export_stills")},
                              automation::ScriptValue{std::string("clip_a.mov")},
                              automation::ScriptValue{std::string("browser")},
                              automation::ScriptValue{std::string("still_batch")},
                              automation::ScriptValue{std::string("Still Batch")}});
    ASSERT_TRUE(enqueued.ok());
    ASSERT_TRUE(!automation::script_to_string(enqueued.value()).empty());
    ASSERT_EQ(queue.pending_count(), 1);

    auto tasks_json = api.call("workbench.list_tasks", {});
    ASSERT_TRUE(tasks_json.ok());
    ASSERT_TRUE(automation::script_to_string(tasks_json.value()).find("\"Still Batch\"") != std::string::npos);

    auto recover = api.call("workbench.recover", {});
    ASSERT_TRUE(recover.ok());
    ASSERT_TRUE(automation::script_to_bool(recover.value()));
    ASSERT_TRUE(workbench->bridges().empty());

    bool retried_task_found = false;
    bool batch_task_found = false;
    for (const auto& task_state : workbench->tasks()) {
        if (task_state.id == failed_task_id.value()) {
            retried_task_found = true;
            ASSERT_EQ(task_state.state, ui::WorkbenchTaskState::Queued);
            ASSERT_TRUE(task_state.last_error.empty());
        }
        if (task_state.name == "Still Batch") {
            batch_task_found = true;
            ASSERT_EQ(task_state.state, ui::WorkbenchTaskState::Queued);
        }
    }
    ASSERT_TRUE(retried_task_found);
    ASSERT_TRUE(batch_task_found);

    return true;
}

TEST(workbench_control_plane_script_api_supports_manifest_and_delivery_workflows) {
    const auto temp_root =
        std::filesystem::temp_directory_path() / "hola_workbench_script_control_plane_test";
    std::filesystem::remove_all(temp_root);
    std::filesystem::create_directories(temp_root);

    auto workbench = std::make_shared<ui::Workbench>();
    InMemoryMetadataStore metadata;

    ui::WorkbenchControlPlaneOptions options;
    options.session_options.workspace_key = "suite";
    options.session_options.governance_dir = (temp_root / "governance").string();
    options.delivery_dir = (temp_root / "delivery").string();

    ui::WorkbenchControlPlane control_plane(workbench, options);
    control_plane.attach_metadata_store(&metadata);

    auto& api = automation::ScriptAPI::instance();
    struct ApiReset {
        automation::ScriptAPI& api;
        ~ApiReset() { api.clear(); }
    } api_reset{api};
    api.clear();

    control_plane.register_script_api(api);
    ASSERT_TRUE(api.has("workbench.upsert_manifest"));
    ASSERT_TRUE(api.has("workbench.deploy_manifest"));
    ASSERT_TRUE(api.has("workbench.capture_delivery_bundle"));
    ASSERT_TRUE(api.has("workbench.save_delivery_package"));
    ASSERT_TRUE(api.has("workbench.load_delivery_package"));

    ui::WorkbenchManifest manifest;
    manifest.manifest_key = "review_suite";
    manifest.display_name = "Review Suite";
    manifest.workspace_key = "suite";
    manifest.policy.auto_run_diagnostics = false;

    ui::WorkbenchManifestSurface surface;
    surface.binding_key = "browser.surface";
    surface.primary_path = (temp_root / "browser.surface").string();
    surface.recovery_path = (temp_root / "browser.recovery").string();
    surface.panel.panel_key = "browser";
    surface.panel.title = "Browser";
    manifest.surfaces.push_back(surface);

    auto manifest_json = ui::serialize_workbench_manifest(manifest);
    ASSERT_TRUE(manifest_json.ok());

    auto upsert = api.call("workbench.upsert_manifest",
                           {automation::ScriptValue{manifest_json.value()}});
    ASSERT_TRUE(upsert.ok());
    ASSERT_TRUE(!automation::script_to_string(upsert.value()).empty());

    auto manifests = api.call("workbench.list_manifests", {});
    ASSERT_TRUE(manifests.ok());
    ASSERT_TRUE(automation::script_to_string(manifests.value()).find("\"review_suite\"") !=
                std::string::npos);

    auto control_snapshot = api.call("workbench.control_plane_snapshot", {});
    ASSERT_TRUE(control_snapshot.ok());
    ASSERT_TRUE(automation::script_to_string(control_snapshot.value()).find("\"manifest_count\":1") !=
                std::string::npos);

    auto deployed = api.call("workbench.deploy_manifest",
                             {automation::ScriptValue{std::string("review_suite")},
                              automation::ScriptValue{std::string("script deploy")}});
    ASSERT_TRUE(deployed.ok());
    ASSERT_TRUE(automation::script_to_string(deployed.value()).find("\"review_suite\"") !=
                std::string::npos);
    ASSERT_EQ(static_cast<i32>(workbench->panels().size()), 1);

    auto deployments = api.call("workbench.list_manifest_deployments", {});
    ASSERT_TRUE(deployments.ok());
    ASSERT_TRUE(automation::script_to_string(deployments.value()).find("\"review_suite\"") !=
                std::string::npos);

    auto bundle = api.call("workbench.capture_delivery_bundle",
                           {automation::ScriptValue{std::string("script_bundle")}});
    ASSERT_TRUE(bundle.ok());
    ASSERT_TRUE(automation::script_to_string(bundle.value()).find("\"review_suite\"") !=
                std::string::npos);

    const auto package_path = temp_root / "script_bundle.hola";
    auto saved = api.call("workbench.save_delivery_package",
                          {automation::ScriptValue{std::string("script_bundle")},
                           automation::ScriptValue{package_path.string()}});
    ASSERT_TRUE(saved.ok());
    ASSERT_EQ(automation::script_to_string(saved.value()), package_path.string());
    ASSERT_TRUE(std::filesystem::exists(package_path));

    auto restored_workbench = std::make_shared<ui::Workbench>();
    InMemoryMetadataStore restored_metadata;

    ui::WorkbenchControlPlaneOptions restored_options;
    restored_options.session_options.workspace_key = "suite";
    restored_options.session_options.governance_dir = (temp_root / "governance_restored").string();
    restored_options.delivery_dir = (temp_root / "delivery_restored").string();

    ui::WorkbenchControlPlane restored_control_plane(restored_workbench, restored_options);
    restored_control_plane.attach_metadata_store(&restored_metadata);

    api.clear();
    restored_control_plane.register_script_api(api);

    auto loaded = api.call("workbench.load_delivery_package",
                           {automation::ScriptValue{package_path.string()},
                            automation::ScriptValue{true},
                            automation::ScriptValue{false}});
    ASSERT_TRUE(loaded.ok());
    ASSERT_TRUE(automation::script_to_string(loaded.value()).find("\"review_suite\"") !=
                std::string::npos);
    ASSERT_EQ(static_cast<i32>(restored_workbench->panels().size()), 1);

    auto restored_manifests = api.call("workbench.list_manifests", {});
    ASSERT_TRUE(restored_manifests.ok());
    ASSERT_TRUE(automation::script_to_string(restored_manifests.value()).find("\"review_suite\"") !=
                std::string::npos);

    std::filesystem::remove_all(temp_root);
    return true;
}

TEST(workbench_automation_bridge_tracks_completed_task) {
    auto workbench = std::make_shared<ui::Workbench>();
    automation::TaskQueue queue;
    ui::WorkbenchAutomationBridge bridge(workbench, &queue);

    ui::WorkbenchTaskStateInfo task_state;
    task_state.name = "Proxy Render";
    task_state.batch_key = "proxy";
    task_state.retryable = true;

    auto task = std::make_shared<automation::LambdaTask>(
        "proxy_task",
        [](CancelTokenPtr) -> Result<void> { return {}; });

    auto task_id = bridge.enqueue_task(task, task_state);
    ASSERT_TRUE(task_id.ok());

    auto tasks = workbench->tasks();
    ASSERT_EQ(static_cast<i32>(tasks.size()), 1);
    ASSERT_EQ(tasks[0].name, std::string("Proxy Render"));
    ASSERT_EQ(tasks[0].batch_key, std::string("proxy"));
    ASSERT_EQ(tasks[0].state, ui::WorkbenchTaskState::Queued);
    ASSERT_NEAR(tasks[0].progress, 0.0f, 0.001f);

    ASSERT_TRUE(queue.process_next().ok());

    tasks = workbench->tasks();
    ASSERT_EQ(static_cast<i32>(tasks.size()), 1);
    ASSERT_EQ(tasks[0].state, ui::WorkbenchTaskState::Completed);
    ASSERT_NEAR(tasks[0].progress, 1.0f, 0.001f);
    ASSERT_EQ(tasks[0].detail, std::string("task_completed"));

    ASSERT_TRUE(bridge.forget_task(task_id.value()).ok());
    ASSERT_TRUE(workbench->tasks().empty());
    return true;
}

TEST(workbench_automation_bridge_tracks_failed_and_cancelled_tasks) {
    auto workbench = std::make_shared<ui::Workbench>();
    automation::TaskQueue queue;
    ui::WorkbenchAutomationBridge bridge(workbench, &queue);

    ui::WorkbenchTaskStateInfo failed_state;
    failed_state.name = "Failing Task";
    auto failed_task = std::make_shared<automation::LambdaTask>(
        "failing_task",
        [](CancelTokenPtr) -> Result<void> {
            return Status::internal("encoder crashed", "ui_test");
        });

    auto failed_id = bridge.enqueue_task(failed_task, failed_state);
    ASSERT_TRUE(failed_id.ok());
    ASSERT_TRUE(!queue.process_next().ok());

    auto tasks = workbench->tasks();
    ASSERT_EQ(static_cast<i32>(tasks.size()), 1);
    ASSERT_EQ(tasks[0].state, ui::WorkbenchTaskState::Failed);
    ASSERT_EQ(tasks[0].last_error, std::string("encoder crashed"));

    ui::WorkbenchTaskStateInfo cancelled_state;
    cancelled_state.name = "Cancelled Task";
    auto cancelled_task = std::make_shared<automation::LambdaTask>(
        "cancelled_task",
        [](CancelTokenPtr) -> Result<void> { return {}; });

    auto cancelled_id = bridge.enqueue_task(cancelled_task, cancelled_state);
    ASSERT_TRUE(cancelled_id.ok());

    auto cancel = std::make_shared<CancelToken>();
    cancel->cancel();
    ASSERT_TRUE(!queue.process_next(cancel).ok());

    bool saw_cancelled = false;
    tasks = workbench->tasks();
    ASSERT_EQ(static_cast<i32>(tasks.size()), 2);
    for (const auto& task : tasks) {
        if (task.id == cancelled_id.value()) {
            saw_cancelled = true;
            ASSERT_EQ(task.state, ui::WorkbenchTaskState::Cancelled);
            ASSERT_EQ(task.last_error, std::string("Cancelled"));
        }
    }
    ASSERT_TRUE(saw_cancelled);
    return true;
}

TEST(workbench_automation_bridge_batch_updates_running_detail) {
    auto workbench = std::make_shared<ui::Workbench>();
    automation::TaskQueue queue;
    ui::WorkbenchAutomationBridge bridge(workbench, &queue);

    ui::WorkbenchPanelState panel;
    panel.panel_key = "browser";
    panel.title = "Browser";
    auto panel_id = workbench->register_panel(panel);
    ASSERT_TRUE(panel_id.ok());

    automation::BatchTemplate tmpl("proxy_batch");
    automation::TemplateStep step;
    step.action = "transcode";
    step.params["input"] = "${input_file}";
    tmpl.add_step(step);

    std::vector<ui::WorkbenchTaskStateInfo> changed_tasks;
    auto conn = workbench->on_task_changed.connect([&](const ui::WorkbenchTaskStateInfo& task) {
        changed_tasks.push_back(task);
    });

    ui::WorkbenchBatchRequest request;
    request.task_name = "Transcode Proxies";
    request.batch_key = "proxy_batch";
    request.scope_panel_ids.push_back(panel_id.value());
    request.input_files = {"clip_a.mov", "clip_b.mov"};
    request.retryable = false;

    auto task_id = bridge.enqueue_batch(tmpl, request);
    ASSERT_TRUE(task_id.ok());

    auto tasks = workbench->tasks();
    ASSERT_EQ(static_cast<i32>(tasks.size()), 1);
    ASSERT_EQ(tasks[0].name, std::string("Transcode Proxies"));
    ASSERT_EQ(tasks[0].batch_key, std::string("proxy_batch"));
    ASSERT_EQ(tasks[0].retryable, false);
    ASSERT_EQ(static_cast<i32>(tasks[0].scope_panel_ids.size()), 1);
    ASSERT_EQ(tasks[0].scope_panel_ids[0], panel_id.value());

    ASSERT_TRUE(queue.process_next().ok());

    bool saw_running_transcode = false;
    for (const auto& task : changed_tasks) {
        if (task.id == task_id.value() &&
            task.state == ui::WorkbenchTaskState::Running &&
            task.detail == "transcode") {
            saw_running_transcode = true;
            break;
        }
    }
    ASSERT_TRUE(saw_running_transcode);

    tasks = workbench->tasks();
    ASSERT_EQ(static_cast<i32>(tasks.size()), 1);
    ASSERT_EQ(tasks[0].state, ui::WorkbenchTaskState::Completed);
    ASSERT_EQ(tasks[0].detail, std::string("task_completed"));
    ASSERT_NEAR(tasks[0].progress, 1.0f, 0.001f);

    workbench->on_task_changed.disconnect(conn);
    return true;
}
