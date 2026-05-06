#pragma once

#include <windows.h>
#include <string>
#include <memory>
#include <functional>
#include <unordered_map>

namespace hala {
namespace gui {

class Window;

enum class WindowStyle {
    Default,
    Borderless,
    ToolWindow,
    Dialog
};

struct WindowCreateInfo {
    std::wstring title = L"HaLa Window";
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    int width = 800;
    int height = 600;
    WindowStyle style = WindowStyle::Default;
    Window* parent = nullptr;
    bool resizable = true;
    bool maximizable = true;
    bool minimizable = true;
    bool visible = true;
};

class Window {
public:
    using MessageHandler = std::function<LRESULT(HWND, UINT, WPARAM, LPARAM)>;

    Window();
    virtual ~Window();

    bool create(const WindowCreateInfo& info);
    void destroy();
    void show();
    void hide();
    void maximize();
    void minimize();
    void restore();
    void center();

    void setTitle(const std::wstring& title);
    std::wstring getTitle() const;

    void setPosition(int x, int y);
    void getPosition(int& x, int& y) const;

    void setSize(int width, int height);
    void getSize(int& width, int& height) const;

    void setClientSize(int width, int height);
    void getClientSize(int& width, int& height) const;

    HWND getHandle() const { return hwnd_; }
    bool isValid() const { return hwnd_ != nullptr; }
    bool isVisible() const;
    bool isMaximized() const;
    bool isMinimized() const;

    void setMessageHandler(UINT msg, MessageHandler handler);
    void removeMessageHandler(UINT msg);

    void enableDpiAwareness();
    float getDpiScale() const;

protected:
    virtual LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    virtual void onCreate() {}
    virtual void onDestroy() {}
    virtual void onPaint() {}
    virtual void onResize(int width, int height) {}
    virtual void onMove(int x, int y) {}
    virtual void onClose() { destroy(); }

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static const wchar_t* getWindowClassName();
    static void registerWindowClass();

    HWND hwnd_;
    HINSTANCE hInstance_;
    std::unordered_map<UINT, MessageHandler> messageHandlers_;
    float dpiScale_;

    static bool classRegistered_;
};

class WindowManager {
public:
    static WindowManager& instance();

    void registerWindow(Window* window);
    void unregisterWindow(Window* window);
    Window* findWindow(HWND hwnd);

    int runMessageLoop();
    void quit(int exitCode = 0);

    bool processMessages();

private:
    WindowManager() = default;
    std::unordered_map<HWND, Window*> windows_;
    bool running_ = false;
};

}}
