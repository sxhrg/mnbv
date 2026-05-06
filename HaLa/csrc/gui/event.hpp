#pragma once

#include "window.hpp"
#include "widgets.hpp"
#include <unordered_map>

namespace hala {
namespace gui {

class EventDispatcher {
public:
    EventDispatcher(Window* window);
    ~EventDispatcher();

    void processEvent(UINT msg, WPARAM wParam, LPARAM lParam);

    void setRootWidget(Widget* root) { rootWidget_ = root; }
    Widget* getRootWidget() const { return rootWidget_; }

    void setFocusedWidget(Widget* widget);
    Widget* getFocusedWidget() const { return focusedWidget_; }

    void setCapturedWidget(Widget* widget);
    Widget* getCapturedWidget() const { return capturedWidget_; }

private:
    void handleMouseMove(int x, int y, WPARAM wParam);
    void handleMouseDown(MouseButton button, int x, int y, WPARAM wParam);
    void handleMouseUp(MouseButton button, int x, int y, WPARAM wParam);
    void handleMouseWheel(int delta, int x, int y, WPARAM wParam);
    void handleKeyDown(WPARAM wParam, LPARAM lParam);
    void handleKeyUp(WPARAM wParam, LPARAM lParam);
    void handleChar(wchar_t c);

    Widget* findWidgetAt(Widget* root, float x, float y);
    void updateHoveredWidget(Widget* widget);

    MouseEvent createMouseEvent(int x, int y, MouseButton button, WPARAM wParam);
    KeyEvent createKeyEvent(WPARAM wParam, LPARAM lParam);

    Window* window_;
    Widget* rootWidget_;
    Widget* hoveredWidget_;
    Widget* focusedWidget_;
    Widget* capturedWidget_;
    int lastMouseX_;
    int lastMouseY_;
};

}}
