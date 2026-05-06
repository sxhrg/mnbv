// hola/ui/glfw_window.h - GLFW 窗口实现
// 实现 Window 抽象接口，提供跨平台窗口创建、事件处理
// GLFW 负责窗口管理和输入，不涉及渲染（渲染由 GPU 层处理）
#pragma once

#include "hola/ui/ui_framework.h"

// 前向声明，避免暴露 GLFW 头文件
struct GLFWwindow;

namespace hola {

class GlfwWindow : public Window {
public:
    GlfwWindow();
    ~GlfwWindow() override;

    bool create(const std::string& title, i32 width, i32 height) override;
    void destroy() override;
    bool should_close() const override;

    void poll_events() override;
    void swap_buffers() override;

    i32 width() const override { return width_; }
    i32 height() const override { return height_; }
    f32 dpi_scale() const override { return dpi_scale_; }

    void* native_handle() const override;

    // GLFW 特有
    GLFWwindow* glfw_handle() const { return window_; }

    // 全局 GLFW 初始化/清理（Application 调用）
    static bool init_glfw();
    static void terminate_glfw();

private:
    // GLFW 回调（静态函数 -> 转发到实例）
    static void on_resize(GLFWwindow* w, int width, int height);
    static void on_close(GLFWwindow* w);
    static void on_key(GLFWwindow* w, int key, int scancode, int action, int mods);
    static void on_char(GLFWwindow* w, unsigned int codepoint);
    static void on_mouse_button(GLFWwindow* w, int button, int action, int mods);
    static void on_cursor_pos(GLFWwindow* w, double xpos, double ypos);
    static void on_scroll(GLFWwindow* w, double xoffset, double yoffset);
    static void on_drop(GLFWwindow* w, int count, const char** paths);
    static void on_focus(GLFWwindow* w, int focused);

    void emit_event(WindowEvent event);

    GLFWwindow* window_ = nullptr;
    i32         width_ = 0;
    i32         height_ = 0;
    f32         dpi_scale_ = 1.0f;
    f32         mouse_x_ = 0;
    f32         mouse_y_ = 0;

    static bool glfw_initialized_;
};

} // namespace hola
