// hola/ui/menu.cpp - Main menu system implementation
#include "hola/ui/menu.h"

namespace hola {

// ---- MainMenu ----

void MainMenu::build_default_menu() {
    menus_.clear();

    // File menu
    {
        Menu m;
        m.name = "File";
        m.items = {
            {"New Project",    "Ctrl+N",       "file.new",         true, false, false, {}},
            {"Open Project",   "Ctrl+O",       "file.open",        true, false, false, {}},
            {"Open Recent",    "",              "file.open_recent", true, false, false, {
                {"(empty)", "", "file.open_recent.empty", false, false, false, {}},
            }},
            {"Save",           "Ctrl+S",       "file.save",        true, false, false, {}},
            {"Save As...",     "Ctrl+Shift+S", "file.save_as",     true, false, false, {}},
            MenuItem::separator(),
            {"Import Media",   "Ctrl+I",       "file.import",      true, false, false, {}},
            {"Export",         "Ctrl+M",       "file.export",      true, false, false, {}},
            MenuItem::separator(),
            {"Preferences",    "Ctrl+,",       "file.preferences", true, false, false, {}},
            MenuItem::separator(),
            {"Exit",           "Alt+F4",       "file.exit",        true, false, false, {}},
        };
        menus_.push_back(std::move(m));
    }

    // Edit menu
    {
        Menu m;
        m.name = "Edit";
        m.items = {
            {"Undo",           "Ctrl+Z",       "edit.undo",         true, false, false, {}},
            {"Redo",           "Ctrl+Y",       "edit.redo",         true, false, false, {}},
            MenuItem::separator(),
            {"Cut",            "Ctrl+X",       "edit.cut",          true, false, false, {}},
            {"Copy",           "Ctrl+C",       "edit.copy",         true, false, false, {}},
            {"Paste",          "Ctrl+V",       "edit.paste",        true, false, false, {}},
            {"Delete",         "Del",          "edit.delete",       true, false, false, {}},
            MenuItem::separator(),
            {"Select All",     "Ctrl+A",       "edit.select_all",   true, false, false, {}},
            {"Deselect All",   "Ctrl+Shift+A", "edit.deselect_all", true, false, false, {}},
        };
        menus_.push_back(std::move(m));
    }

    // View menu
    {
        Menu m;
        m.name = "View";
        m.items = {
            {"Zoom In",            "Ctrl+=",       "view.zoom_in",          true, false, false, {}},
            {"Zoom Out",           "Ctrl+-",       "view.zoom_out",         true, false, false, {}},
            {"Fit to Window",      "Ctrl+0",       "view.fit_to_window",    true, false, false, {}},
            MenuItem::separator(),
            {"Toggle Timeline",    "",              "view.toggle_timeline",      true, false, false, {}},
            {"Toggle Viewer",      "",              "view.toggle_viewer",        true, false, false, {}},
            {"Toggle Properties",  "",              "view.toggle_properties",    true, false, false, {}},
            {"Toggle Media Browser","",             "view.toggle_media_browser", true, false, false, {}},
            {"Toggle Node Editor", "",              "view.toggle_node_editor",   true, false, false, {}},
            {"Toggle Color",       "",              "view.toggle_color",         true, false, false, {}},
        };
        menus_.push_back(std::move(m));
    }

    // Clip menu
    {
        Menu m;
        m.name = "Clip";
        m.items = {
            {"Add to Timeline",  "",              "clip.add_to_timeline", true, false, false, {}},
            {"Remove",           "",              "clip.remove",          true, false, false, {}},
            MenuItem::separator(),
            {"Split",            "Ctrl+B",       "clip.split",           true, false, false, {}},
            MenuItem::separator(),
            {"Speed/Duration",   "",              "clip.speed_duration",  true, false, false, {}},
            MenuItem::separator(),
            {"Nest",             "",              "clip.nest",            true, false, false, {}},
        };
        menus_.push_back(std::move(m));
    }

    // Sequence menu
    {
        Menu m;
        m.name = "Sequence";
        m.items = {
            {"New Sequence",       "Ctrl+Shift+N", "sequence.new",              true, false, false, {}},
            {"Sequence Settings",  "",              "sequence.settings",         true, false, false, {}},
            MenuItem::separator(),
            {"Render In to Out",   "Enter",        "sequence.render_in_to_out", true, false, false, {}},
        };
        menus_.push_back(std::move(m));
    }

    // Window menu
    {
        Menu m;
        m.name = "Window";
        m.items = {
            {"Reset Layout",   "",  "window.reset_layout", true, false, false, {}},
            MenuItem::separator(),
            {"Workspace",      "",  "window.workspace",    true, false, false, {
                {"Editing",    "",  "window.workspace.editing",  true, false, false, {}},
                {"Color",      "",  "window.workspace.color",    true, false, false, {}},
                {"Effects",    "",  "window.workspace.effects",  true, false, false, {}},
                {"Audio",      "",  "window.workspace.audio",    true, false, false, {}},
            }},
        };
        menus_.push_back(std::move(m));
    }

    // Help menu
    {
        Menu m;
        m.name = "Help";
        m.items = {
            {"About",              "",  "help.about",              true, false, false, {}},
            {"Documentation",      "",  "help.documentation",      true, false, false, {}},
            {"Keyboard Shortcuts", "",  "help.keyboard_shortcuts", true, false, false, {}},
        };
        menus_.push_back(std::move(m));
    }
}

void MainMenu::draw() {
    // In a real ImGui context:
    // if (ImGui::BeginMainMenuBar()) {
    //     for (const auto& menu : menus_) {
    //         if (ImGui::BeginMenu(menu.name.c_str())) {
    //             draw_menu_items(menu.items);
    //             ImGui::EndMenu();
    //         }
    //     }
    //     ImGui::EndMainMenuBar();
    // }
}

void MainMenu::draw_menu_items(const std::vector<MenuItem>& items) {
    for (const auto& item : items) {
        if (item.is_separator) {
            // ImGui::Separator();
            continue;
        }

        if (!item.submenu.empty()) {
            // if (ImGui::BeginMenu(item.label.c_str(), item.enabled)) {
            //     draw_menu_items(item.submenu);
            //     ImGui::EndMenu();
            // }
            continue;
        }

        // if (ImGui::MenuItem(item.label.c_str(), item.shortcut.c_str(),
        //                     item.checked, item.enabled)) {
        //     if (!item.action.empty()) {
        //         on_action.emit(item.action);
        //     }
        // }
    }
}

void MainMenu::set_menu(std::string_view menu_name, std::vector<MenuItem> items) {
    for (auto& m : menus_) {
        if (m.name == menu_name) {
            m.items = std::move(items);
            return;
        }
    }
    // Add new menu if not found
    Menu m;
    m.name = std::string(menu_name);
    m.items = std::move(items);
    menus_.push_back(std::move(m));
}

void MainMenu::set_enabled(std::string_view action, bool enabled) {
    MenuItem* item = find_item(action);
    if (item) {
        item->enabled = enabled;
    }
}

void MainMenu::set_checked(std::string_view action, bool checked) {
    MenuItem* item = find_item(action);
    if (item) {
        item->checked = checked;
    }
}

MenuItem* MainMenu::find_item(std::string_view action) {
    for (auto& m : menus_) {
        MenuItem* found = find_item_in(m.items, action);
        if (found) return found;
    }
    return nullptr;
}

const MenuItem* MainMenu::find_item(std::string_view action) const {
    for (const auto& m : menus_) {
        const MenuItem* found = find_item_in(m.items, action);
        if (found) return found;
    }
    return nullptr;
}

MenuItem* MainMenu::find_item_in(std::vector<MenuItem>& items, std::string_view action) {
    for (auto& item : items) {
        if (item.action == action) return &item;
        if (!item.submenu.empty()) {
            MenuItem* found = find_item_in(item.submenu, action);
            if (found) return found;
        }
    }
    return nullptr;
}

const MenuItem* MainMenu::find_item_in(const std::vector<MenuItem>& items,
                                       std::string_view action) const {
    for (const auto& item : items) {
        if (item.action == action) return &item;
        if (!item.submenu.empty()) {
            const MenuItem* found = find_item_in(item.submenu, action);
            if (found) return found;
        }
    }
    return nullptr;
}

} // namespace hola
