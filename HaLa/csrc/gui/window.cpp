#include "window.hpp"
#include <windowsx.h>
#include <shellscalingapi.h>

#pragma comment(lib, "shcore.lib")

namespace hala {
namespace gui {

bool Window::classRegistered_ = false;

Window::Window()
    : hwnd_(nullptr)
    , hInstance_(GetModuleHandle(nullptr))
    , dpiScale_(1.0f) {
}

Window::~Window() {
    if (hwnd_) {
        destroy();
    }
}

const wchar_t* Window::getWindowClassName() {
    return L"HaLaWindowClass";
}

void Window::registerWindowClass() {
    if (classRegistered_) return;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = getWindowClassName();
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hIconSm = LoadIcon(nullptr, IDI_APPLICATION);

    if (RegisterClassExW(&wc)) {
        classRegistered_ = true;
    }
}

bool Window::create(const WindowCreateInfo& info) {
    registerWindowClass();

    DWORD style = WS_OVERLAPPEDWINDOW;
    DWORD exStyle = WS_EX_APPWINDOW;

    switch (info.style) {
    case WindowStyle::Borderless:
        style = WS_POPUP;
        break;
    case WindowStyle::ToolWindow:
        style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
        exStyle = WS_EX_TOOLWINDOW;
        break;
    case WindowStyle::Dialog:
        style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
        exStyle = WS_EX_DLGMODALFRAME;
        break;
    default:
        if (!info.resizable) {
            style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
        }
        if (!info.maximizable) {
            style &= ~WS_MAXIMIZEBOX;
        }
        if (!info.minimizable) {
            style &= ~WS_MINIMIZEBOX;
        }
        break;
    }

    RECT rect = { 0, 0, info.width, info.height };
    AdjustWindowRectEx(&rect, style, FALSE, exStyle);

    hwnd_ = CreateWindowExW(
        exStyle,
        getWindowClassName(),
        info.title.c_str(),
        style,
        info.x, info.y,
        rect.right - rect.left,
        rect.bottom - rect.top,
        info.parent ? info.parent->getHandle() : nullptr,
        nullptr,
        hInstance_,
        this
    );

    if (!hwnd_) {
        return false;
    }

    enableDpiAwareness();

    if (info.visible) {
        show();
    }

    WindowManager::instance().registerWindow(this);
    onCreate();

    return true;
}

void Window::destroy() {
    if (hwnd_) {
        onDestroy();
        WindowManager::instance().unregisterWindow(this);
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void Window::show() {
    if (hwnd_) {
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
    }
}

void Window::hide() {
    if (hwnd_) {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

void Window::maximize() {
    if (hwnd_) {
        ShowWindow(hwnd_, SW_MAXIMIZE);
    }
}

void Window::minimize() {
    if (hwnd_) {
        ShowWindow(hwnd_, SW_MINIMIZE);
    }
}

void Window::restore() {
    if (hwnd_) {
        ShowWindow(hwnd_, SW_RESTORE);
    }
}

void Window::center() {
    if (!hwnd_) return;

    RECT rect;
    GetWindowRect(hwnd_, &rect);
    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;

    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);

    int x = (screenWidth - width) / 2;
    int y = (screenHeight - height) / 2;

    SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void Window::setTitle(const std::wstring& title) {
    if (hwnd_) {
        SetWindowTextW(hwnd_, title.c_str());
    }
}

std::wstring Window::getTitle() const {
    if (!hwnd_) return L"";

    int len = GetWindowTextLengthW(hwnd_);
    if (len == 0) return L"";

    std::wstring title(len + 1, L'\0');
    GetWindowTextW(hwnd_, &title[0], len + 1);
    title.resize(len);
    return title;
}

void Window::setPosition(int x, int y) {
    if (hwnd_) {
        SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }
}

void Window::getPosition(int& x, int& y) const {
    if (hwnd_) {
        RECT rect;
        GetWindowRect(hwnd_, &rect);
        x = rect.left;
        y = rect.top;
    }
}

void Window::setSize(int width, int height) {
    if (hwnd_) {
        SetWindowPos(hwnd_, nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);
    }
}

void Window::getSize(int& width, int& height) const {
    if (hwnd_) {
        RECT rect;
        GetWindowRect(hwnd_, &rect);
        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    }
}

void Window::setClientSize(int width, int height) {
    if (!hwnd_) return;

    RECT rect = { 0, 0, width, height };
    DWORD style = GetWindowLong(hwnd_, GWL_STYLE);
    DWORD exStyle = GetWindowLong(hwnd_, GWL_EXSTYLE);
    BOOL hasMenu = GetMenu(hwnd_) != nullptr;

    AdjustWindowRectEx(&rect, style, hasMenu, exStyle);
    setSize(rect.right - rect.left, rect.bottom - rect.top);
}

void Window::getClientSize(int& width, int& height) const {
    if (hwnd_) {
        RECT rect;
        GetClientRect(hwnd_, &rect);
        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    }
}

bool Window::isVisible() const {
    return hwnd_ && IsWindowVisible(hwnd_);
}

bool Window::isMaximized() const {
    return hwnd_ && IsZoomed(hwnd_);
}

bool Window::isMinimized() const {
    return hwnd_ && IsIconic(hwnd_);
}

void Window::setMessageHandler(UINT msg, MessageHandler handler) {
    messageHandlers_[msg] = handler;
}

void Window::removeMessageHandler(UINT msg) {
    messageHandlers_.erase(msg);
}

void Window::enableDpiAwareness() {
    SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);

    if (hwnd_) {
        UINT dpi = GetDpiForWindow(hwnd_);
        dpiScale_ = dpi / 96.0f;
    }
}

float Window::getDpiScale() const {
    return dpiScale_;
}

LRESULT Window::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    auto it = messageHandlers_.find(msg);
    if (it != messageHandlers_.end()) {
        return it->second(hwnd_, msg, wParam, lParam);
    }

    switch (msg) {
    case WM_PAINT:
        onPaint();
        return 0;

    case WM_SIZE:
        onResize(LOWORD(lParam), HIWORD(lParam));
        return 0;

    case WM_MOVE:
        onMove(LOWORD(lParam), HIWORD(lParam));
        return 0;

    case WM_CLOSE:
        onClose();
        return 0;

    case WM_DESTROY:
        return 0;

    case WM_DPICHANGED: {
        RECT* rect = reinterpret_cast<RECT*>(lParam);
        SetWindowPos(hwnd_, nullptr, rect->left, rect->top,
                     rect->right - rect->left, rect->bottom - rect->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        dpiScale_ = HIWORD(wParam) / 96.0f;
        return 0;
    }

    default:
        return DefWindowProcW(hwnd_, msg, wParam, lParam);
    }
}

LRESULT CALLBACK Window::windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Window* window = nullptr;

    if (msg == WM_NCCREATE) {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        window = static_cast<Window*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
    } else {
        window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (window) {
        return window->handleMessage(msg, wParam, lParam);
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// WindowManager implementation
WindowManager& WindowManager::instance() {
    static WindowManager instance;
    return instance;
}

void WindowManager::registerWindow(Window* window) {
    if (window && window->isValid()) {
        windows_[window->getHandle()] = window;
    }
}

void WindowManager::unregisterWindow(Window* window) {
    if (window && window->isValid()) {
        windows_.erase(window->getHandle());
    }
}

Window* WindowManager::findWindow(HWND hwnd) {
    auto it = windows_.find(hwnd);
    return it != windows_.end() ? it->second : nullptr;
}

int WindowManager::runMessageLoop() {
    running_ = true;
    MSG msg = {};

    while (running_ && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return static_cast<int>(msg.wParam);
}

void WindowManager::quit(int exitCode) {
    running_ = false;
    PostQuitMessage(exitCode);
}

bool WindowManager::processMessages() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            running_ = false;
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return true;
}

}}
