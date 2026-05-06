#include "event.hpp"
#include <windowsx.h>

namespace hala {
namespace gui {

EventDispatcher::EventDispatcher(Window* window)
    : window_(window)
    , rootWidget_(nullptr)
    , hoveredWidget_(nullptr)
    , focusedWidget_(nullptr)
    , capturedWidget_(nullptr)
    , lastMouseX_(0)
    , lastMouseY_(0) {
}

EventDispatcher::~EventDispatcher() {
}

void EventDispatcher::processEvent(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_MOUSEMOVE:
        handleMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_LBUTTONDOWN:
        handleMouseDown(MouseButton::Left, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_LBUTTONUP:
        handleMouseUp(MouseButton::Left, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_RBUTTONDOWN:
        handleMouseDown(MouseButton::Right, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_RBUTTONUP:
        handleMouseUp(MouseButton::Right, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_MBUTTONDOWN:
        handleMouseDown(MouseButton::Middle, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_MBUTTONUP:
        handleMouseUp(MouseButton::Middle, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_MOUSEWHEEL:
        handleMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam),
                         GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
        break;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        handleKeyDown(wParam, lParam);
        break;

    case WM_KEYUP:
    case WM_SYSKEYUP:
        handleKeyUp(wParam, lParam);
        break;

    case WM_CHAR:
        handleChar(static_cast<wchar_t>(wParam));
        break;
    }
}

void EventDispatcher::setFocusedWidget(Widget* widget) {
    if (focusedWidget_ == widget) return;

    if (focusedWidget_) {
        focusedWidget_->onBlur();
    }

    focusedWidget_ = widget;

    if (focusedWidget_) {
        focusedWidget_->onFocus();
    }
}

void EventDispatcher::setCapturedWidget(Widget* widget) {
    capturedWidget_ = widget;
    if (widget && window_) {
        SetCapture(window_->getHandle());
    } else {
        ReleaseCapture();
    }
}

void EventDispatcher::handleMouseMove(int x, int y, WPARAM wParam) {
    lastMouseX_ = x;
    lastMouseY_ = y;

    Widget* target = capturedWidget_;
    if (!target && rootWidget_) {
        target = findWidgetAt(rootWidget_, static_cast<float>(x), static_cast<float>(y));
    }

    updateHoveredWidget(target);

    if (target) {
        MouseEvent e = createMouseEvent(x, y, MouseButton::Left, wParam);
        target->onMouseMove(e);
    }
}

void EventDispatcher::handleMouseDown(MouseButton button, int x, int y, WPARAM wParam) {
    Widget* target = rootWidget_ ? findWidgetAt(rootWidget_, static_cast<float>(x), static_cast<float>(y)) : nullptr;

    if (target) {
        setFocusedWidget(target);
        MouseEvent e = createMouseEvent(x, y, button, wParam);
        target->onMouseDown(e);
    } else {
        setFocusedWidget(nullptr);
    }
}

void EventDispatcher::handleMouseUp(MouseButton button, int x, int y, WPARAM wParam) {
    Widget* target = capturedWidget_;
    if (!target && rootWidget_) {
        target = findWidgetAt(rootWidget_, static_cast<float>(x), static_cast<float>(y));
    }

    if (target) {
        MouseEvent e = createMouseEvent(x, y, button, wParam);
        target->onMouseUp(e);
    }

    if (capturedWidget_) {
        setCapturedWidget(nullptr);
    }
}

void EventDispatcher::handleMouseWheel(int delta, int x, int y, WPARAM wParam) {
    POINT pt = { x, y };
    if (window_) {
        ScreenToClient(window_->getHandle(), &pt);
    }

    Widget* target = rootWidget_ ? findWidgetAt(rootWidget_, static_cast<float>(pt.x), static_cast<float>(pt.y)) : nullptr;

    if (target) {
        MouseEvent e = createMouseEvent(pt.x, pt.y, MouseButton::Left, wParam);
        e.delta = delta;
        target->onMouseWheel(e);
    }
}

void EventDispatcher::handleKeyDown(WPARAM wParam, LPARAM lParam) {
    if (focusedWidget_) {
        KeyEvent e = createKeyEvent(wParam, lParam);
        focusedWidget_->onKeyDown(e);
    }
}

void EventDispatcher::handleKeyUp(WPARAM wParam, LPARAM lParam) {
    if (focusedWidget_) {
        KeyEvent e = createKeyEvent(wParam, lParam);
        focusedWidget_->onKeyUp(e);
    }
}

void EventDispatcher::handleChar(wchar_t c) {
    if (focusedWidget_) {
        focusedWidget_->onChar(c);
    }
}

Widget* EventDispatcher::findWidgetAt(Widget* root, float x, float y) {
    if (!root || !root->isVisible() || !root->isEnabled()) {
        return nullptr;
    }

    const auto& children = root->getChildren();
    for (auto it = children.rbegin(); it != children.rend(); ++it) {
        Widget* child = *it;
        Widget* found = findWidgetAt(child, x, y);
        if (found) {
            return found;
        }
    }

    if (root->containsPoint(x, y)) {
        return root;
    }

    return nullptr;
}

void EventDispatcher::updateHoveredWidget(Widget* widget) {
    if (hoveredWidget_ == widget) return;

    if (hoveredWidget_) {
        hoveredWidget_->onMouseLeave();
    }

    hoveredWidget_ = widget;

    if (hoveredWidget_) {
        hoveredWidget_->onMouseEnter();
    }
}

MouseEvent EventDispatcher::createMouseEvent(int x, int y, MouseButton button, WPARAM wParam) {
    MouseEvent e;
    e.x = x;
    e.y = y;
    e.button = button;
    e.shift = (wParam & MK_SHIFT) != 0;
    e.ctrl = (wParam & MK_CONTROL) != 0;
    e.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    e.delta = 0;
    return e;
}

KeyEvent EventDispatcher::createKeyEvent(WPARAM wParam, LPARAM lParam) {
    KeyEvent e;
    e.key = static_cast<KeyCode>(wParam);
    e.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    e.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    e.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    e.character = 0;
    e.isRepeat = (lParam & 0x40000000) != 0;
    return e;
}

}}
