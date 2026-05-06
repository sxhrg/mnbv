// tests/test_app_deep.cpp - Tests for app module: ProjectManager, ShortcutManager, AppUndoManager
#include "test_framework.h"
#include "hola/app/project_manager.h"
#include "hola/app/shortcut.h"
#include "hola/app/undo_manager.h"
#include <filesystem>
#include <fstream>

using namespace hola;

// ============================================================
// 1. ProjectManager: create_project, settings, save/open
//    round-trip, close, is_modified, recent_projects
// ============================================================

TEST(app_project_manager_create) {
    ProjectManager pm;
    ASSERT_TRUE(!pm.has_project());
    ASSERT_TRUE(!pm.is_modified());

    auto tmp = std::filesystem::temp_directory_path() / "hola_test_proj";
    std::filesystem::create_directories(tmp);

    ProjectSettings settings;
    settings.name = "TestProject";
    settings.width = 3840;
    settings.height = 2160;
    settings.frame_rate = Rational(30, 1);
    settings.sample_rate = 44100;
    settings.audio_channels = 6;
    settings.color_space = "Rec709";
    settings.working_dir = tmp.string();
    settings.proxy_dir = (tmp / "proxy").string();
    settings.cache_dir = (tmp / "cache").string();

    auto r = pm.create_project(settings);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(pm.has_project());
    ASSERT_TRUE(!pm.is_modified());
    ASSERT_EQ(pm.settings().name, "TestProject");
    ASSERT_EQ(pm.settings().width, 3840);
    ASSERT_EQ(pm.settings().height, 2160);
    ASSERT_EQ(pm.settings().frame_rate, Rational(30, 1));
    ASSERT_EQ(pm.settings().sample_rate, 44100);
    ASSERT_EQ(pm.settings().audio_channels, 6);
    ASSERT_EQ(pm.settings().color_space, "Rec709");

    // Directories should have been created
    ASSERT_TRUE(std::filesystem::exists(tmp / "proxy"));
    ASSERT_TRUE(std::filesystem::exists(tmp / "cache"));

    // Cleanup
    std::filesystem::remove_all(tmp);
    return true;
}

TEST(app_project_manager_close) {
    ProjectManager pm;

    auto tmp = std::filesystem::temp_directory_path() / "hola_test_proj_close";
    ProjectSettings settings;
    settings.name = "CloseTest";
    settings.working_dir = tmp.string();
    pm.create_project(settings);
    ASSERT_TRUE(pm.has_project());

    auto r = pm.close_project();
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(!pm.has_project());
    ASSERT_EQ(pm.settings().name, "Untitled");

    std::filesystem::remove_all(tmp);
    return true;
}

TEST(app_project_manager_is_modified) {
    ProjectManager pm;

    ProjectSettings settings;
    settings.name = "ModTest";
    pm.create_project(settings);

    ASSERT_TRUE(!pm.is_modified());
    pm.mark_modified();
    ASSERT_TRUE(pm.is_modified());

    return true;
}

TEST(app_project_manager_save_open_roundtrip) {
    auto tmp = std::filesystem::temp_directory_path() / "hola_test_proj_rt";
    std::filesystem::create_directories(tmp);
    auto proj_file = tmp / "roundtrip.hola";

    // Save
    {
        ProjectManager pm;
        ProjectSettings settings;
        settings.name = "RoundTrip";
        settings.width = 1280;
        settings.height = 720;
        settings.frame_rate = Rational(25, 1);
        settings.sample_rate = 96000;
        settings.audio_channels = 8;
        settings.color_space = "ACEScg";
        settings.working_dir = tmp.string();
        settings.proxy_dir = (tmp / "px").string();
        settings.cache_dir = (tmp / "cx").string();

        auto r = pm.create_project(settings);
        ASSERT_TRUE(r.ok());

        auto r2 = pm.save_project_as(proj_file.string());
        ASSERT_TRUE(r2.ok());
        ASSERT_TRUE(!pm.is_modified());
    }

    // Open in a fresh manager
    {
        ProjectManager pm2;
        auto r = pm2.open_project(proj_file.string());
        ASSERT_TRUE(r.ok());
        ASSERT_TRUE(pm2.has_project());
        ASSERT_TRUE(!pm2.is_modified());

        ASSERT_EQ(pm2.settings().name, "RoundTrip");
        ASSERT_EQ(pm2.settings().width, 1280);
        ASSERT_EQ(pm2.settings().height, 720);
        ASSERT_EQ(pm2.settings().frame_rate, Rational(25, 1));
        ASSERT_EQ(pm2.settings().sample_rate, 96000);
        ASSERT_EQ(pm2.settings().audio_channels, 8);
        ASSERT_EQ(pm2.settings().color_space, "ACEScg");
    }

    std::filesystem::remove_all(tmp);
    return true;
}

TEST(app_project_manager_save_no_project_fails) {
    ProjectManager pm;
    auto r = pm.save_project();
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(app_project_manager_open_nonexistent_fails) {
    ProjectManager pm;
    auto r = pm.open_project("/nonexistent/path/project.hola");
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(app_project_manager_recent_projects) {
    ProjectManager pm;
    ASSERT_EQ(static_cast<i32>(pm.recent_projects().size()), 0);

    pm.add_recent("Project A", "/path/a.hola");
    pm.add_recent("Project B", "/path/b.hola");
    pm.add_recent("Project C", "/path/c.hola");

    ASSERT_EQ(static_cast<i32>(pm.recent_projects().size()), 3);
    // Most recent first
    ASSERT_EQ(pm.recent_projects()[0].name, "Project C");
    ASSERT_EQ(pm.recent_projects()[1].name, "Project B");
    ASSERT_EQ(pm.recent_projects()[2].name, "Project A");

    // Adding duplicate path should move it to front and deduplicate
    pm.add_recent("Project A Updated", "/path/a.hola");
    ASSERT_EQ(static_cast<i32>(pm.recent_projects().size()), 3);
    ASSERT_EQ(pm.recent_projects()[0].name, "Project A Updated");
    ASSERT_EQ(pm.recent_projects()[0].path, "/path/a.hola");

    return true;
}

TEST(app_project_manager_recent_save_load_roundtrip) {
    auto tmp = std::filesystem::temp_directory_path() / "hola_test_recent.json";

    ProjectManager pm;
    pm.add_recent("Alpha", "/alpha.hola");
    pm.add_recent("Beta", "/beta.hola");

    auto r = pm.save_recent_list(tmp.string());
    ASSERT_TRUE(r.ok());

    ProjectManager pm2;
    auto r2 = pm2.load_recent_list(tmp.string());
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(static_cast<i32>(pm2.recent_projects().size()), 2);
    ASSERT_EQ(pm2.recent_projects()[0].name, "Beta");
    ASSERT_EQ(pm2.recent_projects()[1].name, "Alpha");

    std::filesystem::remove(tmp);
    return true;
}

// ============================================================
// 2. ShortcutManager: register_defaults, handle_key,
//    find_by_action, rebind, has_conflict, save/load
// ============================================================

TEST(app_shortcut_register_defaults) {
    auto& sm = ShortcutManager::instance();
    sm.register_defaults();

    auto& all = sm.all_shortcuts();
    ASSERT_TRUE(static_cast<i32>(all.size()) > 0);

    // Check some known defaults exist
    auto* save_sc = sm.find_by_action("save_project");
    ASSERT_TRUE(save_sc != nullptr);
    ASSERT_EQ(save_sc->key, static_cast<i32>('S'));
    ASSERT_EQ(save_sc->modifiers, Modifier::Ctrl);

    auto* undo_sc = sm.find_by_action("undo");
    ASSERT_TRUE(undo_sc != nullptr);
    ASSERT_EQ(undo_sc->key, static_cast<i32>('Z'));
    ASSERT_EQ(undo_sc->modifiers, Modifier::Ctrl);

    auto* play_sc = sm.find_by_action("toggle_play");
    ASSERT_TRUE(play_sc != nullptr);
    ASSERT_EQ(play_sc->key, 32); // Space

    sm.clear();
    return true;
}

TEST(app_shortcut_handle_key) {
    auto& sm = ShortcutManager::instance();
    sm.register_defaults();

    // Ctrl+S -> save_project
    auto action = sm.handle_key('S', Modifier::Ctrl);
    ASSERT_EQ(action, "save_project");

    // Ctrl+Z -> undo
    action = sm.handle_key('Z', Modifier::Ctrl);
    ASSERT_EQ(action, "undo");

    // Ctrl+Shift+Z -> redo
    action = sm.handle_key('Z', Modifier::Ctrl | Modifier::Shift);
    ASSERT_EQ(action, "redo");

    // Space -> toggle_play
    action = sm.handle_key(32, Modifier::None);
    ASSERT_EQ(action, "toggle_play");

    // Unbound key -> empty
    action = sm.handle_key('Q', Modifier::Ctrl | Modifier::Alt);
    ASSERT_TRUE(action.empty());

    sm.clear();
    return true;
}

TEST(app_shortcut_find_by_action) {
    auto& sm = ShortcutManager::instance();
    sm.register_defaults();

    auto* sc = sm.find_by_action("export");
    ASSERT_TRUE(sc != nullptr);
    ASSERT_EQ(sc->key, static_cast<i32>('E'));
    ASSERT_EQ(sc->modifiers, Modifier::Ctrl | Modifier::Shift);

    auto* none = sm.find_by_action("nonexistent_action");
    ASSERT_TRUE(none == nullptr);

    sm.clear();
    return true;
}

TEST(app_shortcut_rebind) {
    auto& sm = ShortcutManager::instance();
    sm.register_defaults();

    // Rebind save_project from Ctrl+S to Ctrl+Shift+S
    auto r = sm.rebind("save_project", 'S', Modifier::Ctrl | Modifier::Shift);
    ASSERT_TRUE(r.ok());

    auto* sc = sm.find_by_action("save_project");
    ASSERT_TRUE(sc != nullptr);
    ASSERT_EQ(sc->modifiers, Modifier::Ctrl | Modifier::Shift);

    // Old binding should no longer match
    auto action = sm.handle_key('S', Modifier::Ctrl);
    ASSERT_TRUE(action != "save_project");

    // New binding should match
    action = sm.handle_key('S', Modifier::Ctrl | Modifier::Shift);
    ASSERT_EQ(action, "save_project");

    // Rebind nonexistent action should fail
    auto r2 = sm.rebind("nonexistent_xyz", 'A', Modifier::None);
    ASSERT_TRUE(!r2.ok());

    sm.clear();
    return true;
}

TEST(app_shortcut_has_conflict) {
    auto& sm = ShortcutManager::instance();
    sm.clear();

    sm.register_shortcut("action_a", 'A', Modifier::Ctrl);
    sm.register_shortcut("action_b", 'A', Modifier::Ctrl);  // conflict!
    sm.register_shortcut("action_c", 'B', Modifier::Ctrl);  // no conflict

    ASSERT_TRUE(sm.has_conflict('A', Modifier::Ctrl));
    ASSERT_TRUE(!sm.has_conflict('B', Modifier::Ctrl));
    ASSERT_TRUE(!sm.has_conflict('C', Modifier::Ctrl));

    sm.clear();
    return true;
}

TEST(app_shortcut_to_string) {
    Shortcut sc;
    sc.key = 'S';
    sc.modifiers = Modifier::Ctrl | Modifier::Shift;
    sc.action = "test";
    // No display_name set, should auto-generate
    auto str = sc.to_string();
    ASSERT_TRUE(str.find("Ctrl") != std::string::npos);
    ASSERT_TRUE(str.find("Shift") != std::string::npos);
    ASSERT_TRUE(str.find("S") != std::string::npos);

    // With explicit display_name
    sc.display_name = "Ctrl+Shift+S";
    ASSERT_EQ(sc.to_string(), "Ctrl+Shift+S");

    return true;
}

TEST(app_shortcut_save_load_roundtrip) {
    auto tmp = std::filesystem::temp_directory_path() / "hola_test_shortcuts.json";

    auto& sm = ShortcutManager::instance();
    sm.clear();
    sm.register_shortcut("action_x", 'X', Modifier::Ctrl, "Ctrl+X");
    sm.register_shortcut("action_y", 'Y', Modifier::Alt, "Alt+Y");
    sm.register_shortcut("action_z", 'Z', Modifier::Ctrl | Modifier::Shift, "Ctrl+Shift+Z");

    auto r = sm.save(tmp.string());
    ASSERT_TRUE(r.ok());

    sm.clear();
    ASSERT_EQ(static_cast<i32>(sm.all_shortcuts().size()), 0);

    auto r2 = sm.load(tmp.string());
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(static_cast<i32>(sm.all_shortcuts().size()), 3);

    auto* sc = sm.find_by_action("action_x");
    ASSERT_TRUE(sc != nullptr);
    ASSERT_EQ(sc->key, static_cast<i32>('X'));
    ASSERT_EQ(sc->modifiers, Modifier::Ctrl);

    auto* sc2 = sm.find_by_action("action_y");
    ASSERT_TRUE(sc2 != nullptr);
    ASSERT_EQ(sc2->key, static_cast<i32>('Y'));
    ASSERT_EQ(sc2->modifiers, Modifier::Alt);

    auto* sc3 = sm.find_by_action("action_z");
    ASSERT_TRUE(sc3 != nullptr);
    ASSERT_EQ(sc3->modifiers, Modifier::Ctrl | Modifier::Shift);

    sm.clear();
    std::filesystem::remove(tmp);
    return true;
}

// ============================================================
// 3. AppUndoManager: execute, undo, redo, can_undo/can_redo,
//    compound operations, history, signals
// ============================================================

TEST(app_undo_manager_execute_undo_redo) {
    auto& um = AppUndoManager::instance();
    um.clear();

    int value = 0;
    auto r = um.execute(std::make_unique<automation::LambdaCommand>(
        "set_10",
        [&]() -> Result<void> { value = 10; return {}; },
        [&]() -> Result<void> { value = 0; return {}; }
    ));
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(value, 10);
    ASSERT_TRUE(um.can_undo());
    ASSERT_TRUE(!um.can_redo());

    auto r2 = um.undo();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(value, 0);
    ASSERT_TRUE(!um.can_undo());
    ASSERT_TRUE(um.can_redo());

    auto r3 = um.redo();
    ASSERT_TRUE(r3.ok());
    ASSERT_EQ(value, 10);
    ASSERT_TRUE(um.can_undo());
    ASSERT_TRUE(!um.can_redo());

    um.clear();
    return true;
}

TEST(app_undo_manager_descriptions) {
    auto& um = AppUndoManager::instance();
    um.clear();

    int v = 0;
    um.execute(std::make_unique<automation::LambdaCommand>(
        "add_five",
        [&]() -> Result<void> { v += 5; return {}; },
        [&]() -> Result<void> { v -= 5; return {}; }
    ));

    ASSERT_EQ(um.undo_description(), "add_five");
    ASSERT_TRUE(um.redo_description().empty());

    um.undo();
    ASSERT_TRUE(um.undo_description().empty());
    ASSERT_EQ(um.redo_description(), "add_five");

    um.clear();
    return true;
}

TEST(app_undo_manager_compound) {
    auto& um = AppUndoManager::instance();
    um.clear();

    int value = 0;

    um.begin_compound("batch_add");

    um.execute(std::make_unique<automation::LambdaCommand>(
        "add1",
        [&]() -> Result<void> { value += 1; return {}; },
        [&]() -> Result<void> { value -= 1; return {}; }
    ));
    um.execute(std::make_unique<automation::LambdaCommand>(
        "add2",
        [&]() -> Result<void> { value += 2; return {}; },
        [&]() -> Result<void> { value -= 2; return {}; }
    ));
    um.execute(std::make_unique<automation::LambdaCommand>(
        "add3",
        [&]() -> Result<void> { value += 3; return {}; },
        [&]() -> Result<void> { value -= 3; return {}; }
    ));

    ASSERT_EQ(value, 6);

    um.end_compound();

    // Should be a single undo entry
    ASSERT_TRUE(um.can_undo());
    ASSERT_EQ(um.undo_description(), "batch_add");

    // Single undo should revert all three
    auto r = um.undo();
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(value, 0);
    ASSERT_TRUE(!um.can_undo());
    ASSERT_TRUE(um.can_redo());

    // Redo should re-apply all three
    auto r2 = um.redo();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(value, 6);

    um.clear();
    return true;
}

TEST(app_undo_manager_history) {
    auto& um = AppUndoManager::instance();
    um.clear();

    int v = 0;
    um.execute(std::make_unique<automation::LambdaCommand>(
        "first",
        [&]() -> Result<void> { v++; return {}; },
        [&]() -> Result<void> { v--; return {}; }
    ));
    um.execute(std::make_unique<automation::LambdaCommand>(
        "second",
        [&]() -> Result<void> { v++; return {}; },
        [&]() -> Result<void> { v--; return {}; }
    ));

    auto entries = um.history();
    ASSERT_EQ(static_cast<i32>(entries.size()), 2);
    ASSERT_EQ(entries[0].name, "first");
    ASSERT_EQ(entries[1].name, "second");

    um.clear();
    auto entries2 = um.history();
    ASSERT_EQ(static_cast<i32>(entries2.size()), 0);

    return true;
}

TEST(app_undo_manager_signals) {
    auto& um = AppUndoManager::instance();
    um.clear();

    int undo_count = 0;
    int redo_count = 0;
    int changed_count = 0;

    auto c1 = um.on_undo.connect([&]() { undo_count++; });
    auto c2 = um.on_redo.connect([&]() { redo_count++; });
    auto c3 = um.on_history_changed.connect([&]() { changed_count++; });

    int v = 0;
    um.execute(std::make_unique<automation::LambdaCommand>(
        "sig_test",
        [&]() -> Result<void> { v++; return {}; },
        [&]() -> Result<void> { v--; return {}; }
    ));
    ASSERT_EQ(changed_count, 1);
    ASSERT_EQ(undo_count, 0);
    ASSERT_EQ(redo_count, 0);

    um.undo();
    ASSERT_EQ(undo_count, 1);
    ASSERT_EQ(changed_count, 2);

    um.redo();
    ASSERT_EQ(redo_count, 1);
    ASSERT_EQ(changed_count, 3);

    um.on_undo.disconnect(c1);
    um.on_redo.disconnect(c2);
    um.on_history_changed.disconnect(c3);
    um.clear();
    return true;
}

TEST(app_undo_manager_undo_empty_fails) {
    auto& um = AppUndoManager::instance();
    um.clear();
    auto r = um.undo();
    ASSERT_TRUE(!r.ok());
    return true;
}

TEST(app_undo_manager_redo_empty_fails) {
    auto& um = AppUndoManager::instance();
    um.clear();
    auto r = um.redo();
    ASSERT_TRUE(!r.ok());
    return true;
}
