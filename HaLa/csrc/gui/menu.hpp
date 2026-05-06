#pragma once

#include "window.hpp"
#include <string>
#include <vector>
#include <functional>

namespace hala {
namespace gui {

class Menu;
class MenuItem;

enum class MenuItemType {
    Normal,
    Separator,
    Submenu,
    Checkbox,
    Radio
};

class MenuItem {
public:
    MenuItem(const std::wstring& text = L"", MenuItemType type = MenuItemType::Normal);
    ~MenuItem();

    void setText(const std::wstring& text) { text_ = text; }
    std::wstring getText() const { return text_; }

    void setId(int id) { id_ = id; }
    int getId() const { return id_; }

    void setEnabled(bool enabled) { enabled_ = enabled; }
    bool isEnabled() const { return enabled_; }

    void setChecked(bool checked) { checked_ = checked; }
    bool isChecked() const { return checked_; }

    void setShortcut(const std::wstring& shortcut) { shortcut_ = shortcut; }
    std::wstring getShortcut() const { return shortcut_; }

    void setOnClick(std::function<void()> callback) { onClickCallback_ = callback; }
    void click();

    void setSubmenu(Menu* submenu);
    Menu* getSubmenu() const { return submenu_; }

    MenuItemType getType() const { return type_; }

    HMENU getHandle() const { return hmenu_; }
    void setHandle(HMENU hmenu) { hmenu_ = hmenu; }

private:
    std::wstring text_;
    int id_;
    bool enabled_;
    bool checked_;
    std::wstring shortcut_;
    MenuItemType type_;
    Menu* submenu_;
    std::function<void()> onClickCallback_;
    HMENU hmenu_;
};

class Menu {
public:
    Menu();
    ~Menu();

    MenuItem* addItem(const std::wstring& text);
    MenuItem* addSeparator();
    MenuItem* addSubmenu(const std::wstring& text, Menu* submenu);
    MenuItem* addCheckbox(const std::wstring& text, bool checked = false);

    void removeItem(MenuItem* item);
    void clear();

    const std::vector<MenuItem*>& getItems() const { return items_; }

    HMENU getHandle() const { return hmenu_; }

    void build();

private:
    HMENU hmenu_;
    std::vector<MenuItem*> items_;
    int nextId_;
};

class MenuBar {
public:
    MenuBar(Window* window);
    ~MenuBar();

    Menu* addMenu(const std::wstring& text);
    void removeMenu(Menu* menu);

    void build();
    void attach();

private:
    Window* window_;
    HMENU hmenu_;
    std::vector<std::pair<std::wstring, Menu*>> menus_;
};

class ContextMenu {
public:
    ContextMenu();
    ~ContextMenu();

    MenuItem* addItem(const std::wstring& text);
    MenuItem* addSeparator();
    MenuItem* addSubmenu(const std::wstring& text, Menu* submenu);

    void show(Window* window, int x, int y);

private:
    Menu menu_;
};

class ToolBar {
public:
    struct Button {
        int id;
        std::wstring text;
        std::wstring tooltip;
        bool enabled;
        std::function<void()> onClick;
    };

    ToolBar(Window* window);
    ~ToolBar();

    void addButton(int id, const std::wstring& text, const std::wstring& tooltip = L"");
    void addSeparator();

    void setButtonEnabled(int id, bool enabled);
    void setButtonText(int id, const std::wstring& text);

    void setOnButtonClick(int id, std::function<void()> callback);

    HWND getHandle() const { return hwnd_; }

private:
    Window* window_;
    HWND hwnd_;
    std::vector<Button> buttons_;
};

class StatusBar {
public:
    StatusBar(Window* window);
    ~StatusBar();

    void setText(const std::wstring& text, int part = 0);
    void setParts(const std::vector<int>& widths);

    HWND getHandle() const { return hwnd_; }

private:
    Window* window_;
    HWND hwnd_;
};

}}
