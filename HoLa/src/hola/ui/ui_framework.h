// hola/ui/ui_framework.h - UI 妗嗘灦鎶借薄
// 鏍稿績寮曟搸闆?Qt 渚濊禆锛孶I 灞傞€氳繃鎶借薄鎺ュ彛涓庡紩鎿庝氦浜?// 鍒濇湡浣跨敤 ImGui 蹇€熻凯浠ｏ紝鍚庣画鍙浛鎹负鑷畾涔?retained-mode UI
#pragma once

#include "hola/core/types.h"
#include "hola/core/signal.h"
#include "hola/core/rational.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/time_range.h"
#include "hola/gpu/gpu_device.h"
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <functional>
#include <memory>

namespace hola {

namespace img {
class Image;
}

struct UiPanelLayoutState {
    bool visible = true;
    bool focused = false;
    bool floating = false;
    bool suspended = false;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 w = 0.0f;
    f32 h = 0.0f;
};

// ---- 绐楀彛浜嬩欢 ----
struct WindowEvent {
    enum class Type {
        Resize, Close, Focus, Blur,
        KeyDown, KeyUp, KeyChar,
        MouseDown, MouseUp, MouseMove, MouseScroll,
        DragEnter, DragDrop,
    };

    Type type;
    i32  key = 0;
    i32  mouse_button = 0;
    f32  mouse_x = 0, mouse_y = 0;
    f32  scroll_x = 0, scroll_y = 0;
    i32  width = 0, height = 0;
    bool shift = false, ctrl = false, alt = false;
    std::vector<std::string> drop_files;
};

// ---- 闈㈡澘鍩虹被 ----
class Panel {
public:
    virtual ~Panel() = default;

    virtual std::string title() const = 0;
    virtual std::string panel_key() const { return title(); }
    virtual void draw() = 0;
    virtual void on_event(const WindowEvent& event) {}

    bool is_visible() const { return visible_; }
    void set_visible(bool v) { visible_ = v; }

    bool is_focused() const { return focused_; }
    void set_focused(bool v) { focused_ = v; }

protected:
    bool visible_ = true;
    bool focused_ = false;
};

using PanelPtr = std::shared_ptr<Panel>;

// ---- 绐楀彛鎶借薄 ----
class Window {
public:
    virtual ~Window() = default;

    virtual bool create(const std::string& title, i32 width, i32 height) = 0;
    virtual void destroy() = 0;
    virtual bool should_close() const = 0;

    virtual void poll_events() = 0;
    virtual void swap_buffers() = 0;

    virtual i32 width() const = 0;
    virtual i32 height() const = 0;
    virtual f32 dpi_scale() const = 0;

    virtual void* native_handle() const = 0;

    Signal<const WindowEvent&> on_event;
};

using WindowPtr = std::shared_ptr<Window>;

// ---- UI 绠＄悊鍣?----
class UiManager {
public:
    UiManager();
    ~UiManager();

    // 鍒濆鍖?
    bool init(WindowPtr window, GpuDevice* gpu);
    void shutdown();

    // 闈㈡澘绠＄悊
    void add_panel(PanelPtr panel);
    void remove_panel(std::string_view panel_key);
    Panel* find_panel(std::string_view panel_key) const;
    void apply_panel_layout_state(std::string_view panel_key, const UiPanelLayoutState& state);
    std::optional<UiPanelLayoutState> panel_layout_state(std::string_view panel_key) const;
    std::vector<std::string> panel_keys() const;

    // 涓诲惊鐜腑璋冪敤
    void begin_frame();
    void draw_all();
    void end_frame();

    // 浜嬩欢鍒嗗彂
    void dispatch_event(const WindowEvent& event);

    // 涓婚
    enum class Theme { Dark, Light };
    void set_theme(Theme theme);

    // 甯冨眬淇濆瓨/鎭㈠
    void save_layout(const std::string& path);
    void load_layout(const std::string& path);

    WindowPtr window() const { return window_; }

private:
    struct RegisteredPanel {
        std::string key;
        PanelPtr panel;
        UiPanelLayoutState layout_state;
    };

    RegisteredPanel* find_registered_panel(std::string_view panel_key);
    const RegisteredPanel* find_registered_panel(std::string_view panel_key) const;
    void draw_main_menu();
    void apply_hola_theme();

    WindowPtr               window_;
    GpuDevice*              gpu_ = nullptr;
    std::vector<RegisteredPanel> panels_;
    Theme                   theme_ = Theme::Dark;
    bool                    initialized_ = false;
    bool                    show_about_ = false;
};

// ---- 棰勫畾涔夐潰鏉?----

// 鏃堕棿绾块潰鏉?
class TimelinePanel : public Panel {
public:
    std::string title() const override { return "Timeline"; }
    void draw() override;
    void on_event(const WindowEvent& event) override;

    // 鎾斁鎺у埗
    Signal<>                playback_play;
    Signal<>                playback_pause;
    Signal<>                playback_stop;
    Signal<const Rational&> playhead_changed;
    Signal<const Rational&, const Rational&> selection_changed;

    void set_playhead(const Rational& t) { playhead_ = t; }
    void set_duration(const Rational& d) { duration_ = d; }
    void set_frame_rate(const Rational& fps) { frame_rate_ = fps; }

private:
    Rational playhead_;
    Rational duration_;
    Rational frame_rate_{1, 24};
    f32      zoom_ = 1.0f;
    f32      scroll_x_ = 0.0f;
};

// 棰勮/鏌ョ湅鍣ㄩ潰鏉?
class ViewerPanel : public Panel {
public:
    std::string title() const override { return "Viewer"; }
    void draw() override;
    void on_event(const WindowEvent& event) override;

    void set_texture(GpuTexturePtr tex) { display_texture_ = tex; }
    void set_resolution(i32 w, i32 h) { res_w_ = w; res_h_ = h; }

    // Upload raw RGBA frame data and create/update an OpenGL texture for display
    void set_frame_data(const u8* rgba_data, i32 width, i32 height);
    void set_cpu_frame(const std::shared_ptr<img::Image>& image);

    // Transport control signals
    Signal<>                transport_play;
    Signal<>                transport_pause;
    Signal<>                transport_stop;
    Signal<const Rational&> transport_step_forward;
    Signal<const Rational&> transport_step_backward;

    void set_playing(bool p) { playing_ = p; }
    void set_frame_number(i64 f) { frame_number_ = f; }
    void set_timecode(const std::string& tc) { timecode_ = tc; }
    void set_pixel_format_label(const std::string& fmt) { format_label_ = fmt; }

private:
    GpuTexturePtr display_texture_;
    i32 res_w_ = 1920, res_h_ = 1080;
    f32 zoom_ = 1.0f;
    f32 pan_x_ = 0, pan_y_ = 0;

    // OpenGL texture for ImGui::Image
    u32 gl_texture_id_ = 0;
    i32 tex_width_ = 0;
    i32 tex_height_ = 0;
    bool has_frame_ = false;

    // Transport state
    bool playing_ = false;
    i64  frame_number_ = 0;
    std::string timecode_ = "00:00:00:00";
    std::string format_label_ = "RGBA8";
};

// 鑺傜偣缂栬緫鍣ㄩ潰鏉?
class NodeEditorPanel : public Panel {
public:
    std::string title() const override { return "Node Editor"; }
    void draw() override;
    void on_event(const WindowEvent& event) override;

    Signal<Node*, Node*, const std::string&> connection_made;
    Signal<Node*, const std::string&>        connection_removed;

private:
    f32 canvas_x_ = 0, canvas_y_ = 0;
    f32 canvas_zoom_ = 1.0f;
};

// 灞炴€?鍙傛暟闈㈡澘
class PropertiesPanel : public Panel {
public:
    std::string title() const override { return "Properties"; }
    void draw() override;

    void set_selected_node(Node* node) { selected_ = node; }

    // Clip-specific selection helpers
    void set_selected_clip_name(const std::string& n) { clip_name_ = n; }
    void set_selected_clip_duration(f64 d) { clip_duration_ = d; }
    void set_selected_clip_in(f64 t) { clip_in_ = t; }
    void set_selected_clip_out(f64 t) { clip_out_ = t; }
    void set_selected_clip_position(f64 t) { clip_position_ = t; }
    void set_selected_clip_speed(f64 s) { clip_speed_ = s; }
    void set_selected_clip_media_path(const std::string& p) { clip_media_path_ = p; }
    void clear_selection();

private:
    Node* selected_ = nullptr;

    // Cached clip properties for display
    std::string clip_name_;
    f64 clip_duration_ = 0.0;
    f64 clip_in_ = 0.0;
    f64 clip_out_ = 0.0;
    f64 clip_position_ = 0.0;
    f64 clip_speed_ = 1.0;
    std::string clip_media_path_;
};

// 濯掍綋娴忚鍣ㄩ潰鏉?
class MediaBrowserPanel : public Panel {
public:
    std::string title() const override { return "Media Browser"; }
    void draw() override;

    Signal<const std::string&> media_imported;
    Signal<const std::string&> media_selected;

    void set_root_path(const std::string& path);

private:
    void refresh_directory();
    bool is_media_file(const std::string& ext) const;
    bool is_audio_file(const std::string& ext) const;
    bool is_image_file(const std::string& ext) const;
    const char* file_icon(const std::string& name, bool is_dir) const;

    std::string current_path_;

    struct FileEntry {
        std::string name;
        std::string full_path;
        bool        is_directory = false;
        u64         file_size = 0;
        std::string extension;
    };
    std::vector<FileEntry> entries_;
    bool needs_refresh_ = true;
    int  selected_index_ = -1;
    char path_buf_[512] = {};
};

// 鑹插僵闈㈡澘
class ColorPanel : public Panel {
public:
    std::string title() const override { return "Color"; }
    void draw() override;

    Signal<f32> exposure_changed;
    Signal<f32> contrast_changed;
    Signal<f32> saturation_changed;

private:
    f32 exposure_ = 0.0f;
    f32 contrast_ = 1.0f;
    f32 saturation_ = 1.0f;
    f32 temperature_ = 6500.0f;
    f32 tint_ = 0.0f;
    // lift/gamma/gain
    f32 lift_r_ = 0, lift_g_ = 0, lift_b_ = 0;
    f32 gamma_r_ = 1, gamma_g_ = 1, gamma_b_ = 1;
    f32 gain_r_ = 1, gain_g_ = 1, gain_b_ = 1;
};

} // namespace hola
