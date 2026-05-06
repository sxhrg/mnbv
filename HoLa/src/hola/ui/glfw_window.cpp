// hola/ui/glfw_window.cpp - GLFW 窗口实现
#include "hola/ui/glfw_window.h"
#include "hola/core/logger.h"

#ifdef HOLA_PLATFORM_WINDOWS
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(HOLA_PLATFORM_MACOS)
#define GLFW_EXPOSE_NATIVE_COCOA
#elif defined(HOLA_PLATFORM_LINUX)
#define GLFW_EXPOSE_NATIVE_X11
#endif

#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

namespace hola {

bool GlfwWindow::glfw_initialized_ = false;

// ---- 全局初始化 ----

bool GlfwWindow::init_glfw() {
    if (glfw_initialized_) return true;

    glfwSetErrorCallback([](int error, const char* desc) {
        HOLA_ERROR("GLFW error %d: %s", error, desc);
    });

    if (!glfwInit()) {
        HOLA_FATAL("Failed to initialize GLFW");
        return false;
    }

    glfw_initialized_ = true;
    HOLA_INFO("GLFW initialized: %s", glfwGetVersionString());
    return true;
}

void GlfwWindow::terminate_glfw() {
    if (!glfw_initialized_) return;
    glfwTerminate();
    glfw_initialized_ = false;
}

// ---- GlfwWindow ----

GlfwWindow::GlfwWindow() = default;

GlfwWindow::~GlfwWindow() {
    destroy();
}

bool GlfwWindow::create(const std::string& title, i32 width, i32 height) {
    if (!glfw_initialized_ && !init_glfw()) {
        return false;
    }

    // 窗口 hints 由调用方在 create() 前通过 glfwWindowHint 设置
    // 仅设置通用属性
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    window_ = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
    if (!window_) {
        HOLA_ERROR("Failed to create GLFW window");
        return false;
    }

    width_ = width;
    height_ = height;

    // DPI 缩放
    float xscale, yscale;
    glfwGetWindowContentScale(window_, &xscale, &yscale);
    dpi_scale_ = xscale;

    // 将 this 指针存入 GLFW user pointer，回调中取回
    glfwSetWindowUserPointer(window_, this);

    // 注册回调
    glfwSetWindowSizeCallback(window_, on_resize);
    glfwSetWindowCloseCallback(window_, on_close);
    glfwSetKeyCallback(window_, on_key);
    glfwSetCharCallback(window_, on_char);
    glfwSetMouseButtonCallback(window_, on_mouse_button);
    glfwSetCursorPosCallback(window_, on_cursor_pos);
    glfwSetScrollCallback(window_, on_scroll);
    glfwSetDropCallback(window_, on_drop);
    glfwSetWindowFocusCallback(window_, on_focus);

    HOLA_INFO("Window created: %dx%d (DPI scale: %.1f)", width, height, dpi_scale_);
    return true;
}

void GlfwWindow::destroy() {
    if (window_) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
        HOLA_DEBUG("Window destroyed");
    }
}

bool GlfwWindow::should_close() const {
    return window_ ? glfwWindowShouldClose(window_) : true;
}

void GlfwWindow::poll_events() {
    glfwPollEvents();
}

void GlfwWindow::swap_buffers() {
    // 无 OpenGL 上下文时不需要 swap，Vulkan 自行管理 present
    // 如果后续用 OpenGL 后端可启用：
    // if (window_) glfwSwapBuffers(window_);
}

void* GlfwWindow::native_handle() const {
    if (!window_) return nullptr;
#ifdef HOLA_PLATFORM_WINDOWS
    return (void*)glfwGetWin32Window(window_);
#elif defined(HOLA_PLATFORM_MACOS)
    return (void*)glfwGetCocoaWindow(window_);
#elif defined(HOLA_PLATFORM_LINUX)
    return (void*)glfwGetX11Window(window_);
#else
    return nullptr;
#endif
}

// ---- GLFW 回调 ----

void GlfwWindow::emit_event(WindowEvent event) {
    on_event.emit(event);
}

void GlfwWindow::on_resize(GLFWwindow* w, int width, int height) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;
    self->width_ = width;
    self->height_ = height;

    WindowEvent e;
    e.type = WindowEvent::Type::Resize;
    e.width = width;
    e.height = height;
    self->emit_event(e);
}

void GlfwWindow::on_close(GLFWwindow* w) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    WindowEvent e;
    e.type = WindowEvent::Type::Close;
    self->emit_event(e);
}

void GlfwWindow::on_key(GLFWwindow* w, int key, int scancode, int action, int mods) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    WindowEvent e;
    e.type = (action == GLFW_RELEASE) ? WindowEvent::Type::KeyUp : WindowEvent::Type::KeyDown;
    e.key = key;
    e.shift = (mods & GLFW_MOD_SHIFT) != 0;
    e.ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    e.alt = (mods & GLFW_MOD_ALT) != 0;
    self->emit_event(e);
}

void GlfwWindow::on_char(GLFWwindow* w, unsigned int codepoint) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    WindowEvent e;
    e.type = WindowEvent::Type::KeyChar;
    e.key = static_cast<i32>(codepoint);
    self->emit_event(e);
}

void GlfwWindow::on_mouse_button(GLFWwindow* w, int button, int action, int mods) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    WindowEvent e;
    e.type = (action == GLFW_PRESS) ? WindowEvent::Type::MouseDown : WindowEvent::Type::MouseUp;
    e.mouse_button = button;
    e.mouse_x = self->mouse_x_;
    e.mouse_y = self->mouse_y_;
    e.shift = (mods & GLFW_MOD_SHIFT) != 0;
    e.ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    e.alt = (mods & GLFW_MOD_ALT) != 0;
    self->emit_event(e);
}

void GlfwWindow::on_cursor_pos(GLFWwindow* w, double xpos, double ypos) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    self->mouse_x_ = static_cast<f32>(xpos);
    self->mouse_y_ = static_cast<f32>(ypos);

    WindowEvent e;
    e.type = WindowEvent::Type::MouseMove;
    e.mouse_x = self->mouse_x_;
    e.mouse_y = self->mouse_y_;
    self->emit_event(e);
}

void GlfwWindow::on_scroll(GLFWwindow* w, double xoffset, double yoffset) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    // 获取当前修饰键状态
    int mods = 0;
    if (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
        glfwGetKey(w, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) mods |= GLFW_MOD_SHIFT;
    if (glfwGetKey(w, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
        glfwGetKey(w, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS) mods |= GLFW_MOD_CONTROL;
    if (glfwGetKey(w, GLFW_KEY_LEFT_ALT) == GLFW_PRESS ||
        glfwGetKey(w, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS) mods |= GLFW_MOD_ALT;

    WindowEvent e;
    e.type = WindowEvent::Type::MouseScroll;
    e.scroll_x = static_cast<f32>(xoffset);
    e.scroll_y = static_cast<f32>(yoffset);
    e.mouse_x = self->mouse_x_;
    e.mouse_y = self->mouse_y_;
    e.shift = (mods & GLFW_MOD_SHIFT) != 0;
    e.ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    e.alt = (mods & GLFW_MOD_ALT) != 0;
    self->emit_event(e);
}

void GlfwWindow::on_drop(GLFWwindow* w, int count, const char** paths) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    WindowEvent e;
    e.type = WindowEvent::Type::DragDrop;
    for (int i = 0; i < count; ++i) {
        e.drop_files.push_back(paths[i]);
    }
    self->emit_event(e);
}

void GlfwWindow::on_focus(GLFWwindow* w, int focused) {
    auto* self = static_cast<GlfwWindow*>(glfwGetWindowUserPointer(w));
    if (!self) return;

    WindowEvent e;
    e.type = focused ? WindowEvent::Type::Focus : WindowEvent::Type::Blur;
    self->emit_event(e);
}

} // namespace hola
