#include "menu.hpp"
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")

namespace hala {
namespace gui {

// MenuItem implementation
MenuItem::MenuItem(const std::wstring& text, MenuItemType type)
    : text_(text)
    , id_(0)
    , enabled_(true)
    , checked_(false)
    , type_(type)
    , submenu_(nullptr)
    , hmenu_(nullptr) {
}

MenuItem::~MenuItem() {
}

void MenuItem::click() {
    if (onClickCallback_ && enabled_) {
        onClickCallback_();
    }
}

void MenuItem::setSubmenu(Menu* submenu) {
    submenu_ = submenu;
    type_ = MenuItemType::Submenu;
}

// Menu implementation
Menu::Menu()
    : hmenu_(CreatePopupMenu())
    , nextId_(1000) {
}

Menu::~Menu() {
    clear();
    if (hmenu_) {
        DestroyMenu(hmenu_);
    }
}

MenuItem* Menu::addItem(const std::wstring& text) {
    MenuItem* item = new MenuItem(text, MenuItemType::Normal);
    item->setId(nextId_++);
    items_.push_back(item);
    return item;
}

MenuItem* Menu::addSeparator() {
    MenuItem* item = new MenuItem(L"", MenuItemType::Separator);
    items_.push_back(item);
    return item;
}

MenuItem* Menu::addSubmenu(const std::wstring& text, Menu* submenu) {
    MenuItem* item = new MenuItem(text, MenuItemType::Submenu);
    item->setId(nextId_++);
    item->setSubmenu(submenu);
    items_.push_back(item);
    return item;
}

MenuItem* Menu::addCheckbox(const std::wstring& text, bool checked) {
    MenuItem* item = new MenuItem(text, MenuItemType::Checkbox);
    item->setId(nextId_++);
    item->setChecked(checked);
    items_.push_back(item);
    return item;
}

void Menu::removeItem(MenuItem* item) {
    auto it = std::find(items_.begin(), items_.end(), item);
    if (it != items_.end()) {
        delete *it;
        items_.erase(it);
    }
}

void Menu::clear() {
    for (auto item : items_) {
        delete item;
    }
    items_.clear();
}

void Menu::build() {
    if (!hmenu_) return;

    while (GetMenuItemCount(hmenu_) > 0) {
        RemoveMenu(hmenu_, 0, MF_BYPOSITION);
    }

    for (auto item : items_) {
        UINT flags = MF_STRING;

        if (!item->isEnabled()) {
            flags |= MF_DISABLED | MF_GRAYED;
        }

        if (item->isChecked()) {
            flags |= MF_CHECKED;
        }

        switch (item->getType()) {
        case MenuItemType::Separator:
            AppendMenuW(hmenu_, MF_SEPARATOR, 0, nullptr);
            break;

        case MenuItemType::Submenu:
            if (item->getSubmenu()) {
                item->getSubmenu()->build();
                AppendMenuW(hmenu_, flags | MF_POPUP,
                           reinterpret_cast<UINT_PTR>(item->getSubmenu()->getHandle()),
                           item->getText().c_str());
            }
            break;

        default:
            AppendMenuW(hmenu_, flags, item->getId(), item->getText().c_str());
            break;
        }
    }
}

// MenuBar implementation
MenuBar::MenuBar(Window* window)
    : window_(window)
    , hmenu_(CreateMenu()) {
}

MenuBar::~MenuBar() {
    for (auto& pair : menus_) {
        delete pair.second;
    }
    if (hmenu_) {
        DestroyMenu(hmenu_);
    }
}

Menu* MenuBar::addMenu(const std::wstring& text) {
    Menu* menu = new Menu();
    menus_.push_back({ text, menu });
    return menu;
}

void MenuBar::removeMenu(Menu* menu) {
    auto it = std::find_if(menus_.begin(), menus_.end(),
                          [menu](const auto& pair) { return pair.second == menu; });
    if (it != menus_.end()) {
        delete it->second;
        menus_.erase(it);
    }
}

void MenuBar::build() {
    if (!hmenu_) return;

    while (GetMenuItemCount(hmenu_) > 0) {
        RemoveMenu(hmenu_, 0, MF_BYPOSITION);
    }

    for (auto& pair : menus_) {
        pair.second->build();
        AppendMenuW(hmenu_, MF_POPUP,
                   reinterpret_cast<UINT_PTR>(pair.second->getHandle()),
                   pair.first.c_str());
    }
}

void MenuBar::attach() {
    if (window_ && hmenu_) {
        build();
        SetMenu(window_->getHandle(), hmenu_);
    }
}

// ContextMenu implementation
ContextMenu::ContextMenu() {
}

ContextMenu::~ContextMenu() {
}

MenuItem* ContextMenu::addItem(const std::wstring& text) {
    return menu_.addItem(text);
}

MenuItem* ContextMenu::addSeparator() {
    return menu_.addSeparator();
}

MenuItem* ContextMenu::addSubmenu(const std::wstring& text, Menu* submenu) {
    return menu_.addSubmenu(text, submenu);
}

void ContextMenu::show(Window* window, int x, int y) {
    menu_.build();

    POINT pt = { x, y };
    ClientToScreen(window->getHandle(), &pt);

    TrackPopupMenu(menu_.getHandle(), TPM_LEFTALIGN | TPM_TOPALIGN,
                   pt.x, pt.y, 0, window->getHandle(), nullptr);
}

// ToolBar implementation
ToolBar::ToolBar(Window* window)
    : window_(window)
    , hwnd_(nullptr) {
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icex);

    hwnd_ = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr,
                           WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS,
                           0, 0, 0, 0,
                           window->getHandle(),
                           nullptr,
                           GetModuleHandle(nullptr),
                           nullptr);

    if (hwnd_) {
        SendMessageW(hwnd_, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    }
}

ToolBar::~ToolBar() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
    }
}

void ToolBar::addButton(int id, const std::wstring& text, const std::wstring& tooltip) {
    Button btn;
    btn.id = id;
    btn.text = text;
    btn.tooltip = tooltip;
    btn.enabled = true;
    buttons_.push_back(btn);

    if (hwnd_) {
        TBBUTTON tbb = {};
        tbb.iBitmap = I_IMAGENONE;
        tbb.idCommand = id;
        tbb.fsState = TBSTATE_ENABLED;
        tbb.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE;
        tbb.iString = reinterpret_cast<INT_PTR>(text.c_str());

        SendMessageW(hwnd_, TB_ADDBUTTONSW, 1, reinterpret_cast<LPARAM>(&tbb));
    }
}

void ToolBar::addSeparator() {
    if (hwnd_) {
        TBBUTTON tbb = {};
        tbb.iBitmap = 0;
        tbb.idCommand = 0;
        tbb.fsState = 0;
        tbb.fsStyle = BTNS_SEP;

        SendMessageW(hwnd_, TB_ADDBUTTONSW, 1, reinterpret_cast<LPARAM>(&tbb));
    }
}

void ToolBar::setButtonEnabled(int id, bool enabled) {
    for (auto& btn : buttons_) {
        if (btn.id == id) {
            btn.enabled = enabled;
            if (hwnd_) {
                SendMessageW(hwnd_, TB_ENABLEBUTTON, id, MAKELONG(enabled, 0));
            }
            break;
        }
    }
}

void ToolBar::setButtonText(int id, const std::wstring& text) {
    for (auto& btn : buttons_) {
        if (btn.id == id) {
            btn.text = text;
            if (hwnd_) {
                TBBUTTONINFOW tbi = {};
                tbi.cbSize = sizeof(TBBUTTONINFOW);
                tbi.dwMask = TBIF_TEXT;
                tbi.pszText = const_cast<wchar_t*>(text.c_str());
                SendMessageW(hwnd_, TB_SETBUTTONINFOW, id, reinterpret_cast<LPARAM>(&tbi));
            }
            break;
        }
    }
}

void ToolBar::setOnButtonClick(int id, std::function<void()> callback) {
    for (auto& btn : buttons_) {
        if (btn.id == id) {
            btn.onClick = callback;
            break;
        }
    }
}

// StatusBar implementation
StatusBar::StatusBar(Window* window)
    : window_(window)
    , hwnd_(nullptr) {
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icex);

    hwnd_ = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                           WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                           0, 0, 0, 0,
                           window->getHandle(),
                           nullptr,
                           GetModuleHandle(nullptr),
                           nullptr);
}

StatusBar::~StatusBar() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
    }
}

void StatusBar::setText(const std::wstring& text, int part) {
    if (hwnd_) {
        SendMessageW(hwnd_, SB_SETTEXTW, part, reinterpret_cast<LPARAM>(text.c_str()));
    }
}

void StatusBar::setParts(const std::vector<int>& widths) {
    if (hwnd_ && !widths.empty()) {
        SendMessageW(hwnd_, SB_SETPARTS, widths.size(),
                    reinterpret_cast<LPARAM>(widths.data()));
    }
}

}}
