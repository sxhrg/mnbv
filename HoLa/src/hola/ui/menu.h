// hola/ui/menu.h - Main menu system
// Application menu bar with standard NLE menus (File, Edit, View, etc.)
#pragma once

#include "hola/core/types.h"
#include "hola/core/signal.h"
#include <string>
#include <string_view>
#include <vector>
#include <functional>
#include <memory>

namespace hola {

struct MenuItem {
    std::string label;
    std::string shortcut;           // display text e.g. "Ctrl+S"
    std::string action;             // command name
    bool enabled = true;
    bool checked = false;
    bool is_separator = false;
    std::vector<MenuItem> submenu;  // for nested menus

    static MenuItem separator() { MenuItem m; m.is_separator = true; return m; }
};

class MainMenu {
public:
    MainMenu() = default;

    // Build the default menu structure
    void build_default_menu();

    // Draw the menu bar (call inside ImGui frame)
    void draw();

    // Get/set menu items
    void set_menu(std::string_view menu_name, std::vector<MenuItem> items);

    // Enable/disable a menu item by action name
    void set_enabled(std::string_view action, bool enabled);
    void set_checked(std::string_view action, bool checked);

    // Find a menu item by action name (returns nullptr if not found)
    MenuItem* find_item(std::string_view action);
    const MenuItem* find_item(std::string_view action) const;

    // Signal when a menu item is clicked
    Signal<std::string> on_action; // emits action name

    // Access menus for inspection/testing
    struct Menu {
        std::string name;
        std::vector<MenuItem> items;
    };

    const std::vector<Menu>& menus() const { return menus_; }
    i32 menu_count() const { return static_cast<i32>(menus_.size()); }

private:
    std::vector<Menu> menus_;

    void draw_menu_items(const std::vector<MenuItem>& items);

    // Recursive helpers
    MenuItem* find_item_in(std::vector<MenuItem>& items, std::string_view action);
    const MenuItem* find_item_in(const std::vector<MenuItem>& items, std::string_view action) const;
};

} // namespace hola
