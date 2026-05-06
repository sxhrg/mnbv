// hola/ui/ui_framework.cpp
#include "hola/ui/ui_framework.h"
#include "hola/ui/glfw_window.h"
#include "hola/core/logger.h"
#include "hola/img/convert.h"
#include "hola/img/pixel.h"
#include "hola/node/node.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cctype>
#include <cstring>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <dirent.h>
#  include <sys/stat.h>
#endif

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace hola {

// ---- UiManager ----

UiManager::UiManager() = default;
UiManager::~UiManager() { shutdown(); }

bool UiManager::init(WindowPtr window, GpuDevice* gpu) {
    window_ = std::move(window);
    gpu_ = gpu;

    // 获取 GLFW 窗口句柄
    auto* glfw_win = dynamic_cast<GlfwWindow*>(window_.get());
    if (!glfw_win || !glfw_win->glfw_handle()) {
        HOLA_ERROR("UiManager::init - invalid GLFW window");
        return false;
    }

    // 初始化 ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    // 设置默认深色主题
    ImGui::StyleColorsDark();
    apply_hola_theme();

    // 初始化 ImGui 后端
    ImGui_ImplGlfw_InitForOpenGL(glfw_win->glfw_handle(), true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    HOLA_INFO("UI Manager initialized (ImGui %s)", IMGUI_VERSION);
    initialized_ = true;
    return true;
}

void UiManager::shutdown() {
    if (!initialized_) return;
    panels_.clear();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    initialized_ = false;
    HOLA_INFO("UI Manager shutdown");
}

void UiManager::add_panel(PanelPtr panel) {
    if (!panel) return;
    const std::string panel_key = panel->panel_key();
    if (auto* registered = find_registered_panel(panel_key)) {
        registered->panel = std::move(panel);
        registered->layout_state.visible = registered->panel->is_visible();
        registered->layout_state.focused = registered->panel->is_focused();
        return;
    }

    RegisteredPanel registered;
    registered.key = panel_key;
    registered.layout_state.visible = panel->is_visible();
    registered.layout_state.focused = panel->is_focused();
    registered.panel = std::move(panel);
    panels_.push_back(std::move(registered));
}

void UiManager::remove_panel(std::string_view panel_key) {
    panels_.erase(
        std::remove_if(panels_.begin(), panels_.end(),
            [panel_key](const RegisteredPanel& p) { return p.key == panel_key; }),
        panels_.end());
}

Panel* UiManager::find_panel(std::string_view panel_key) const {
    if (const auto* registered = find_registered_panel(panel_key)) {
        return registered->panel.get();
    }
    return nullptr;
}

void UiManager::apply_panel_layout_state(std::string_view panel_key,
                                         const UiPanelLayoutState& state) {
    auto* registered = find_registered_panel(panel_key);
    if (registered == nullptr || !registered->panel) {
        return;
    }

    registered->layout_state = state;
    registered->panel->set_visible(state.visible && !state.suspended);
    registered->panel->set_focused(state.focused);
}

std::optional<UiPanelLayoutState> UiManager::panel_layout_state(
    std::string_view panel_key) const {
    if (const auto* registered = find_registered_panel(panel_key)) {
        return registered->layout_state;
    }
    return std::nullopt;
}

std::vector<std::string> UiManager::panel_keys() const {
    std::vector<std::string> keys;
    keys.reserve(panels_.size());
    for (const auto& panel : panels_) {
        keys.push_back(panel.key);
    }
    return keys;
}

void UiManager::begin_frame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    // 创建全屏 DockSpace
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGuiWindowFlags dock_flags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar
        | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus
        | ImGuiWindowFlags_MenuBar;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("DockSpace", nullptr, dock_flags);
    ImGui::PopStyleVar(3);

    ImGuiID dockspace_id = ImGui::GetID("HolaDockSpace");
    ImGui::DockSpace(dockspace_id, ImVec2(0, 0), ImGuiDockNodeFlags_None);

    // 主菜单栏
    draw_main_menu();

    ImGui::End();
}

void UiManager::draw_all() {
    for (auto& registered : panels_) {
        auto& panel = registered.panel;
        if (panel && panel->is_visible()) {
            bool visible = true;
            ImGui::Begin(panel->title().c_str(), &visible);
            panel->set_focused(ImGui::IsWindowFocused());
            panel->draw();
            ImGui::End();
            panel->set_visible(visible);
            registered.layout_state.visible = panel->is_visible();
            registered.layout_state.focused = panel->is_focused();
        }
    }
}

void UiManager::end_frame() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void UiManager::dispatch_event(const WindowEvent& event) {
    // ImGui 通过 GLFW 回调自动处理输入
    // 仅将 ImGui 未消费的事件转发给面板
    ImGuiIO& io = ImGui::GetIO();
    bool imgui_wants_mouse = io.WantCaptureMouse;
    bool imgui_wants_keyboard = io.WantCaptureKeyboard;

    for (auto& registered : panels_) {
        auto& panel = registered.panel;
        if (!panel) continue;
        if (!panel->is_visible()) continue;

        bool is_mouse_event = (event.type == WindowEvent::Type::MouseDown
            || event.type == WindowEvent::Type::MouseUp
            || event.type == WindowEvent::Type::MouseMove
            || event.type == WindowEvent::Type::MouseScroll);
        bool is_key_event = (event.type == WindowEvent::Type::KeyDown
            || event.type == WindowEvent::Type::KeyUp
            || event.type == WindowEvent::Type::KeyChar);

        if (is_mouse_event && imgui_wants_mouse) continue;
        if (is_key_event && imgui_wants_keyboard) continue;

        panel->on_event(event);
    }
}

void UiManager::set_theme(Theme theme) {
    theme_ = theme;
    apply_hola_theme();
    HOLA_INFO("UI theme set to: %s", theme == Theme::Dark ? "Dark" : "Light");
}

void UiManager::save_layout(const std::string& path) {
    ImGui::SaveIniSettingsToDisk(path.c_str());
    HOLA_DEBUG("Saving layout to: %s", path.c_str());
}

void UiManager::load_layout(const std::string& path) {
    ImGui::LoadIniSettingsFromDisk(path.c_str());
    HOLA_DEBUG("Loading layout from: %s", path.c_str());
}

void UiManager::draw_main_menu() {
    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Project", "Ctrl+N")) {}
            if (ImGui::MenuItem("Open Project...", "Ctrl+O")) {}
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Ctrl+S")) {}
            if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S")) {}
            ImGui::Separator();
            if (ImGui::MenuItem("Import Media...", "Ctrl+I")) {}
            if (ImGui::MenuItem("Export...", "Ctrl+E")) {}
            ImGui::Separator();
            if (ImGui::MenuItem("Exit", "Alt+F4")) {
                auto* glfw_win = dynamic_cast<GlfwWindow*>(window_.get());
                if (glfw_win && glfw_win->glfw_handle()) {
                    glfwSetWindowShouldClose(glfw_win->glfw_handle(), GLFW_TRUE);
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            for (auto& registered : panels_) {
                auto& panel = registered.panel;
                if (!panel) continue;
                bool vis = panel->is_visible();
                if (ImGui::MenuItem(panel->title().c_str(), nullptr, &vis)) {
                    panel->set_visible(vis);
                    registered.layout_state.visible = vis;
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("About Hola")) {
                show_about_ = true;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    // About 弹窗
    if (show_about_) {
        ImGui::OpenPopup("About Hola");
        show_about_ = false;
    }
    if (ImGui::BeginPopupModal("About Hola", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Hola Video Editor v0.1.0");
        ImGui::Separator();
        ImGui::Text("Professional video editing & compositing");
        ImGui::Text("Built with ImGui, GLFW, Vulkan");
        if (ImGui::Button("OK", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

UiManager::RegisteredPanel* UiManager::find_registered_panel(std::string_view panel_key) {
    for (auto& panel : panels_) {
        if (panel.key == panel_key) {
            return &panel;
        }
    }
    return nullptr;
}

const UiManager::RegisteredPanel* UiManager::find_registered_panel(
    std::string_view panel_key) const {
    for (const auto& panel : panels_) {
        if (panel.key == panel_key) {
            return &panel;
        }
    }
    return nullptr;
}

void UiManager::apply_hola_theme() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.FrameRounding = 2.0f;
    style.GrabRounding = 2.0f;
    style.ScrollbarRounding = 4.0f;
    style.FramePadding = ImVec2(6, 4);
    style.ItemSpacing = ImVec2(8, 4);

    if (theme_ == Theme::Dark) {
        ImGui::StyleColorsDark();
        auto& c = style.Colors;
        c[ImGuiCol_WindowBg]        = ImVec4(0.12f, 0.12f, 0.14f, 1.0f);
        c[ImGuiCol_TitleBg]         = ImVec4(0.08f, 0.08f, 0.10f, 1.0f);
        c[ImGuiCol_TitleBgActive]   = ImVec4(0.14f, 0.14f, 0.18f, 1.0f);
        c[ImGuiCol_Tab]             = ImVec4(0.14f, 0.14f, 0.18f, 1.0f);
        c[ImGuiCol_TabSelected]     = ImVec4(0.24f, 0.24f, 0.32f, 1.0f);
        c[ImGuiCol_FrameBg]         = ImVec4(0.18f, 0.18f, 0.22f, 1.0f);
        c[ImGuiCol_Header]          = ImVec4(0.22f, 0.22f, 0.28f, 1.0f);
        c[ImGuiCol_HeaderHovered]   = ImVec4(0.30f, 0.30f, 0.40f, 1.0f);
        c[ImGuiCol_Button]          = ImVec4(0.24f, 0.24f, 0.32f, 1.0f);
        c[ImGuiCol_ButtonHovered]   = ImVec4(0.34f, 0.34f, 0.44f, 1.0f);
        // 强调色：蓝紫色
        c[ImGuiCol_SliderGrab]      = ImVec4(0.44f, 0.36f, 0.80f, 1.0f);
        c[ImGuiCol_CheckMark]       = ImVec4(0.44f, 0.36f, 0.80f, 1.0f);
    } else {
        ImGui::StyleColorsLight();
    }
}

// ---- 辅助：时间码格式化 ----
static void format_timecode(char* buf, size_t size, double seconds, double fps) {
    int total_frames = static_cast<int>(seconds * fps);
    int f = total_frames % static_cast<int>(fps);
    int s = (total_frames / static_cast<int>(fps)) % 60;
    int m = (total_frames / static_cast<int>(fps) / 60) % 60;
    int h = total_frames / static_cast<int>(fps) / 3600;
    std::snprintf(buf, size, "%02d:%02d:%02d:%02d", h, m, s, f);
}

// ---- TimelinePanel ----

void TimelinePanel::draw() {
    ImVec2 region = ImGui::GetContentRegionAvail();
    double fps = frame_rate_.to_double();
    if (fps <= 0) fps = 24.0;
    double ph = playhead_.to_double();

    // ---- Transport controls toolbar ----
    {
        if (ImGui::Button("|<")) { playback_stop.emit(); }
        ImGui::SameLine();
        if (ImGui::Button("<")) {
            Rational prev = playhead_ - Rational(1, static_cast<i64>(fps));
            if (prev.to_double() < 0) prev = Rational(0);
            playhead_changed.emit(prev);
        }
        ImGui::SameLine();
        if (ImGui::Button(">")) { playback_play.emit(); }
        ImGui::SameLine();
        if (ImGui::Button("||")) { playback_pause.emit(); }
        ImGui::SameLine();
        if (ImGui::Button(">|")) {
            Rational next = playhead_ + Rational(1, static_cast<i64>(fps));
            playhead_changed.emit(next);
        }
        ImGui::SameLine();

        // Timecode display
        char tc[32];
        format_timecode(tc, sizeof(tc), ph, fps);
        ImGui::Text("  %s", tc);
        ImGui::SameLine();

        // Frame number
        i64 frame_num = static_cast<i64>(ph * fps);
        ImGui::Text("  F:%lld", static_cast<long long>(frame_num));
        ImGui::SameLine();
        ImGui::Text("  Zoom: %.1fx", zoom_);
    }

    ImGui::Separator();

    // ---- Time ruler ----
    float track_header_w = 80.0f;
    float ruler_h = 24.0f;
    float pixels_per_sec = 100.0f * zoom_;
    float start_sec = scroll_x_ / pixels_per_sec;
    {
        ImVec2 ruler_pos = ImGui::GetCursorScreenPos();
        // Offset ruler to the right of track headers
        ImVec2 ruler_draw_pos(ruler_pos.x + track_header_w, ruler_pos.y);
        float ruler_w = region.x - track_header_w;
        if (ruler_w < 1) ruler_w = 1;
        float end_sec = start_sec + ruler_w / pixels_per_sec;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Ruler background
        dl->AddRectFilled(ruler_draw_pos,
                          ImVec2(ruler_draw_pos.x + ruler_w, ruler_draw_pos.y + ruler_h),
                          IM_COL32(40, 40, 48, 255));

        // Tick marks and labels
        float step = 1.0f;
        if (pixels_per_sec > 500) step = 1.0f / static_cast<float>(fps); // per frame
        else if (pixels_per_sec > 100) step = 1.0f;
        else if (pixels_per_sec > 20) step = 5.0f;
        else if (pixels_per_sec > 5) step = 10.0f;
        else step = 30.0f;

        for (float t = std::floor(start_sec / step) * step; t <= end_sec; t += step) {
            if (t < 0) continue;
            float x = ruler_draw_pos.x + (t - start_sec) * pixels_per_sec;
            if (x < ruler_draw_pos.x || x > ruler_draw_pos.x + ruler_w) continue;

            // Major tick
            dl->AddLine(ImVec2(x, ruler_draw_pos.y + ruler_h * 0.4f),
                        ImVec2(x, ruler_draw_pos.y + ruler_h),
                        IM_COL32(120, 120, 140, 255));

            // Label: show timecode for major ticks
            char label[32];
            if (step < 1.0f) {
                int frame = static_cast<int>(t * fps);
                std::snprintf(label, sizeof(label), "%d", frame);
            } else {
                int sec = static_cast<int>(t);
                int m = sec / 60;
                int s = sec % 60;
                if (m > 0)
                    std::snprintf(label, sizeof(label), "%d:%02d", m, s);
                else
                    std::snprintf(label, sizeof(label), "%ds", s);
            }
            dl->AddText(ImVec2(x + 2, ruler_draw_pos.y + 2),
                        IM_COL32(180, 180, 200, 255), label);

            // Minor ticks (half-step)
            float minor_x = x + step * 0.5f * pixels_per_sec;
            if (minor_x < ruler_draw_pos.x + ruler_w) {
                dl->AddLine(ImVec2(minor_x, ruler_draw_pos.y + ruler_h * 0.65f),
                            ImVec2(minor_x, ruler_draw_pos.y + ruler_h),
                            IM_COL32(80, 80, 100, 255));
            }
        }

        // Playhead indicator on ruler (triangle)
        float ph_x = ruler_draw_pos.x + (static_cast<float>(ph) - start_sec) * pixels_per_sec;
        if (ph_x >= ruler_draw_pos.x && ph_x <= ruler_draw_pos.x + ruler_w) {
            dl->AddTriangleFilled(
                ImVec2(ph_x - 6, ruler_draw_pos.y),
                ImVec2(ph_x + 6, ruler_draw_pos.y),
                ImVec2(ph_x, ruler_draw_pos.y + 10),
                IM_COL32(255, 80, 80, 255));
        }

        // Click on ruler to seek
        ImGui::SetCursorScreenPos(ImVec2(ruler_draw_pos.x, ruler_draw_pos.y));
        ImGui::InvisibleButton("##ruler", ImVec2(ruler_w, ruler_h));
        if (ImGui::IsItemActive()) {
            float mx = ImGui::GetMousePos().x - ruler_draw_pos.x;
            double new_time = start_sec + mx / pixels_per_sec;
            if (new_time < 0) new_time = 0;
            playhead_changed.emit(Rational::from_double(new_time));
        }

        // Advance cursor past ruler
        ImGui::SetCursorScreenPos(ImVec2(ruler_pos.x, ruler_pos.y + ruler_h));
    }

    // ---- Track area ----
    {
        float track_h = 48.0f;
        float track_gap = 2.0f;
        ImVec2 tracks_origin = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float content_w = region.x - track_header_w;
        if (content_w < 1) content_w = 1;

        // Demo track data: 2 video tracks, 1 audio track with placeholder clips
        struct DemoClip {
            const char* label;
            float in_sec;
            float out_sec;
            ImU32 color;
        };
        struct DemoTrack {
            const char* name;
            ImU32 header_color;
            std::vector<DemoClip> clips;
        };

        std::vector<DemoTrack> demo_tracks = {
            {"V2", IM_COL32(70, 100, 160, 255), {
                {"Title.png", 0.0f, 3.0f, IM_COL32(80, 120, 180, 220)},
            }},
            {"V1", IM_COL32(60, 90, 140, 255), {
                {"Interview_A.mov", 0.0f, 5.5f, IM_COL32(70, 110, 170, 220)},
                {"B-Roll_01.mp4", 5.5f, 9.0f, IM_COL32(90, 130, 180, 220)},
                {"Interview_B.mov", 9.0f, 14.0f, IM_COL32(70, 110, 170, 220)},
            }},
            {"A1", IM_COL32(60, 140, 80, 255), {
                {"Voiceover.wav", 0.0f, 12.0f, IM_COL32(70, 160, 90, 220)},
                {"SFX_whoosh.wav", 12.0f, 13.5f, IM_COL32(90, 170, 100, 220)},
            }},
        };

        int track_idx = 0;
        for (auto& track : demo_tracks) {
            float y = tracks_origin.y + track_idx * (track_h + track_gap);

            // Track header
            dl->AddRectFilled(ImVec2(tracks_origin.x, y),
                              ImVec2(tracks_origin.x + track_header_w, y + track_h),
                              IM_COL32(35, 35, 42, 255));
            dl->AddRect(ImVec2(tracks_origin.x, y),
                        ImVec2(tracks_origin.x + track_header_w, y + track_h),
                        IM_COL32(55, 55, 65, 255));
            dl->AddText(ImVec2(tracks_origin.x + 8, y + (track_h - 14) * 0.5f),
                        track.header_color, track.name);

            // Track content background
            float cx = tracks_origin.x + track_header_w;
            ImU32 bg = (track_idx % 2 == 0) ? IM_COL32(28, 28, 34, 255)
                                              : IM_COL32(32, 32, 38, 255);
            dl->AddRectFilled(ImVec2(cx, y), ImVec2(cx + content_w, y + track_h), bg);

            // Draw clips
            for (auto& clip : track.clips) {
                float clip_x0 = cx + (clip.in_sec - start_sec) * pixels_per_sec;
                float clip_x1 = cx + (clip.out_sec - start_sec) * pixels_per_sec;

                // Clamp to visible area
                if (clip_x1 < cx || clip_x0 > cx + content_w) continue;
                clip_x0 = std::max(clip_x0, cx);
                clip_x1 = std::min(clip_x1, cx + content_w);

                float clip_w = clip_x1 - clip_x0;
                if (clip_w < 2) continue;

                // Clip body (rounded rect)
                dl->AddRectFilled(ImVec2(clip_x0, y + 2),
                                  ImVec2(clip_x1, y + track_h - 2),
                                  clip.color, 4.0f);
                // Clip border
                dl->AddRect(ImVec2(clip_x0, y + 2),
                            ImVec2(clip_x1, y + track_h - 2),
                            IM_COL32(200, 200, 220, 80), 4.0f);

                // Clip label (clipped to clip bounds)
                if (clip_w > 20) {
                    ImVec4 clip_rect(clip_x0 + 4, y + 2, clip_x1 - 4, y + track_h - 2);
                    dl->AddText(nullptr, 0.0f,
                                ImVec2(clip_x0 + 6, y + (track_h - 14) * 0.5f),
                                IM_COL32(220, 220, 240, 255), clip.label,
                                nullptr, clip_w - 12);
                }
            }

            track_idx++;
        }

        // ---- Playhead vertical line across all tracks ----
        float total_tracks_h = track_idx * (track_h + track_gap);
        float ph_x = tracks_origin.x + track_header_w
                     + (static_cast<float>(ph) - start_sec) * pixels_per_sec;
        float line_top = tracks_origin.y;
        float line_bot = tracks_origin.y + total_tracks_h;
        if (ph_x >= tracks_origin.x + track_header_w
            && ph_x <= tracks_origin.x + track_header_w + content_w) {
            dl->AddLine(ImVec2(ph_x, line_top), ImVec2(ph_x, line_bot),
                        IM_COL32(255, 80, 80, 200), 2.0f);
        }

        // Click in track area to move playhead
        ImGui::SetCursorScreenPos(ImVec2(tracks_origin.x + track_header_w, tracks_origin.y));
        ImGui::InvisibleButton("##tracks_click", ImVec2(content_w, total_tracks_h));
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            float mx = ImGui::GetMousePos().x - (tracks_origin.x + track_header_w);
            double new_time = start_sec + mx / pixels_per_sec;
            if (new_time < 0) new_time = 0;
            playhead_changed.emit(Rational::from_double(new_time));
        }

        // Reserve space
        ImGui::SetCursorScreenPos(ImVec2(tracks_origin.x,
                                         tracks_origin.y + total_tracks_h + 4));
        ImGui::Dummy(ImVec2(region.x, 20));
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.6f, 1.0f),
                           "Drag media here to add clips");
    }
}

void TimelinePanel::on_event(const WindowEvent& event) {
    if (event.type == WindowEvent::Type::MouseScroll) {
        if (event.ctrl) {
            zoom_ *= (event.scroll_y > 0) ? 1.1f : 0.9f;
            zoom_ = std::max(0.1f, std::min(zoom_, 100.0f));
        } else {
            scroll_x_ -= event.scroll_y * 50.0f;
            if (scroll_x_ < 0) scroll_x_ = 0;
        }
    }
}

// ---- ViewerPanel ----

void ViewerPanel::set_cpu_frame(const std::shared_ptr<img::Image>& image) {
    if (!image) {
        return;
    }

    set_resolution(image->width(), image->height());
    set_pixel_format_label(img::get_format_info(image->format()).name);

    if (image->format() == PixelFormat::RGBA8) {
        set_frame_data(image->data(), image->width(), image->height());
        return;
    }

    auto converted = img::convert(*image, PixelFormat::RGBA8);
    if (!converted.ok()) {
        HOLA_ERROR("ViewerPanel::set_cpu_frame conversion failed: %s",
                   converted.error().to_string().c_str());
        return;
    }

    auto rgba = converted.value();
    set_frame_data(rgba->data(), rgba->width(), rgba->height());
}

void ViewerPanel::set_frame_data(const u8* rgba_data, i32 width, i32 height) {
    if (!rgba_data || width <= 0 || height <= 0) return;

    if (gl_texture_id_ == 0) {
        glGenTextures(1, &gl_texture_id_);
    }

    glBindTexture(GL_TEXTURE_2D, gl_texture_id_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (width != tex_width_ || height != tex_height_) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, rgba_data);
        tex_width_ = width;
        tex_height_ = height;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height,
                        GL_RGBA, GL_UNSIGNED_BYTE, rgba_data);
    }

    glBindTexture(GL_TEXTURE_2D, 0);

    res_w_ = width;
    res_h_ = height;
    has_frame_ = true;
}

void ViewerPanel::draw() {
    // ---- Toolbar: transport controls ----
    {
        if (ImGui::Button("|<")) { transport_stop.emit(); }
        ImGui::SameLine();
        if (ImGui::Button("<<")) { transport_step_backward.emit(Rational(1, 24)); }
        ImGui::SameLine();

        if (playing_) {
            if (ImGui::Button("||")) { transport_pause.emit(); }
        } else {
            if (ImGui::Button(">"))  { transport_play.emit(); }
        }
        ImGui::SameLine();
        if (ImGui::Button(">>")) { transport_step_forward.emit(Rational(1, 24)); }

        ImGui::SameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
        ImGui::SameLine();

        // Frame counter
        ImGui::Text("Frame: %lld", static_cast<long long>(frame_number_));
        ImGui::SameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
        ImGui::SameLine();

        // Timecode display
        ImGui::Text("TC: %s", timecode_.c_str());
    }

    ImGui::Separator();

    // ---- Preview area ----
    ImVec2 preview_pos = ImGui::GetCursorScreenPos();
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float preview_w = avail.x;
    float preview_h = avail.y - 24.0f; // reserve space for info overlay at bottom
    if (preview_h < 80) preview_h = 80;

    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Black background
    dl->AddRectFilled(preview_pos,
                      ImVec2(preview_pos.x + preview_w, preview_pos.y + preview_h),
                      IM_COL32(0, 0, 0, 255));

    if (has_frame_ && gl_texture_id_ != 0) {
        // Calculate aspect-ratio-preserving image rect
        float src_aspect = static_cast<float>(tex_width_) / static_cast<float>(tex_height_);
        float dst_aspect = preview_w / preview_h;

        float img_w, img_h;
        if (src_aspect > dst_aspect) {
            // Width-limited
            img_w = preview_w * zoom_;
            img_h = img_w / src_aspect;
        } else {
            // Height-limited
            img_h = preview_h * zoom_;
            img_w = img_h * src_aspect;
        }

        // Center the image + pan offset
        float img_x = preview_pos.x + (preview_w - img_w) * 0.5f + pan_x_;
        float img_y = preview_pos.y + (preview_h - img_h) * 0.5f + pan_y_;

        ImGui::SetCursorScreenPos(ImVec2(img_x, img_y));
        ImTextureID tex_id = (ImTextureID)(intptr_t)gl_texture_id_;
        ImGui::Image(tex_id, ImVec2(img_w, img_h));
    } else {
        // No media loaded placeholder
        const char* msg = "No media loaded";
        ImVec2 text_size = ImGui::CalcTextSize(msg);
        dl->AddText(ImVec2(preview_pos.x + (preview_w - text_size.x) * 0.5f,
                           preview_pos.y + (preview_h - text_size.y) * 0.5f),
                    IM_COL32(100, 100, 120, 255), msg);
    }

    // Invisible button over preview for interaction
    ImGui::SetCursorScreenPos(preview_pos);
    ImGui::InvisibleButton("##viewer_area", ImVec2(preview_w, preview_h));

    // Scroll wheel zoom
    if (ImGui::IsItemHovered() && std::abs(ImGui::GetIO().MouseWheel) > 0.01f) {
        zoom_ *= (ImGui::GetIO().MouseWheel > 0) ? 1.1f : 0.9f;
        zoom_ = std::max(0.05f, std::min(zoom_, 20.0f));
    }
    // Middle-mouse drag to pan
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
        ImVec2 delta = ImGui::GetIO().MouseDelta;
        pan_x_ += delta.x;
        pan_y_ += delta.y;
    }

    // ---- Frame info overlay at bottom ----
    {
        ImVec2 info_pos(preview_pos.x + 4, preview_pos.y + preview_h + 4);
        ImGui::SetCursorScreenPos(info_pos);
        ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.7f, 1.0f),
                           "%dx%d  %s  Frame %lld  Zoom: %.0f%%",
                           res_w_, res_h_, format_label_.c_str(),
                           static_cast<long long>(frame_number_),
                           zoom_ * 100.0f);
    }
}

void ViewerPanel::on_event(const WindowEvent& /*event*/) {
    // Input is handled in draw() via ImGui
}

// ---- NodeEditorPanel ----

void NodeEditorPanel::draw() {
    ImVec2 region = ImGui::GetContentRegionAvail();
    ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // 画布背景
    dl->AddRectFilled(canvas_pos,
                      ImVec2(canvas_pos.x + region.x, canvas_pos.y + region.y),
                      IM_COL32(24, 24, 30, 255));

    // 网格
    float grid_step = 32.0f * canvas_zoom_;
    for (float x = std::fmod(canvas_x_, grid_step); x < region.x; x += grid_step) {
        dl->AddLine(ImVec2(canvas_pos.x + x, canvas_pos.y),
                    ImVec2(canvas_pos.x + x, canvas_pos.y + region.y),
                    IM_COL32(50, 50, 60, 100));
    }
    for (float y = std::fmod(canvas_y_, grid_step); y < region.y; y += grid_step) {
        dl->AddLine(ImVec2(canvas_pos.x, canvas_pos.y + y),
                    ImVec2(canvas_pos.x + region.x, canvas_pos.y + y),
                    IM_COL32(50, 50, 60, 100));
    }

    // 示例节点占位
    float node_w = 160.0f;
    float node_h = 80.0f;
    float nx = canvas_pos.x + canvas_x_ + region.x * 0.5f - node_w * 0.5f;
    float ny = canvas_pos.y + canvas_y_ + region.y * 0.5f - node_h * 0.5f;

    // 节点阴影
    dl->AddRectFilled(ImVec2(nx + 3, ny + 3), ImVec2(nx + node_w + 3, ny + node_h + 3),
                      IM_COL32(0, 0, 0, 80), 6.0f);
    // 节点体
    dl->AddRectFilled(ImVec2(nx, ny), ImVec2(nx + node_w, ny + node_h),
                      IM_COL32(60, 60, 75, 255), 6.0f);
    // 节点标题栏
    dl->AddRectFilled(ImVec2(nx, ny), ImVec2(nx + node_w, ny + 24),
                      IM_COL32(80, 65, 140, 255), 6.0f, ImDrawFlags_RoundCornersTop);
    dl->AddText(ImVec2(nx + 8, ny + 4), IM_COL32(220, 220, 240, 255), "Timeline Output");

    // 输入端口
    dl->AddCircleFilled(ImVec2(nx, ny + 44), 6.0f, IM_COL32(100, 200, 100, 255));
    dl->AddText(ImVec2(nx + 10, ny + 36), IM_COL32(180, 180, 200, 255), "Video In");
    dl->AddCircleFilled(ImVec2(nx, ny + 64), 6.0f, IM_COL32(100, 150, 255, 255));
    dl->AddText(ImVec2(nx + 10, ny + 56), IM_COL32(180, 180, 200, 255), "Audio In");

    // 画布交互
    ImGui::SetCursorScreenPos(canvas_pos);
    ImGui::InvisibleButton("##canvas", region);
    if (ImGui::IsItemHovered() && std::abs(ImGui::GetIO().MouseWheel) > 0.01f) {
        canvas_zoom_ *= (ImGui::GetIO().MouseWheel > 0) ? 1.1f : 0.9f;
        canvas_zoom_ = std::max(0.1f, std::min(canvas_zoom_, 5.0f));
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
        ImVec2 delta = ImGui::GetIO().MouseDelta;
        canvas_x_ += delta.x;
        canvas_y_ += delta.y;
    }
}

void NodeEditorPanel::on_event(const WindowEvent& /*event*/) {
    // 输入已在 draw() 中通过 ImGui 处理
}

// ---- PropertiesPanel ----

void PropertiesPanel::clear_selection() {
    selected_ = nullptr;
    clip_name_.clear();
    clip_duration_ = 0.0;
    clip_in_ = 0.0;
    clip_out_ = 0.0;
    clip_position_ = 0.0;
    clip_speed_ = 1.0;
    clip_media_path_.clear();
}

void PropertiesPanel::draw() {
    // If nothing is selected at all
    if (!selected_ && clip_name_.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.6f, 1.0f), "No selection");
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.4f, 0.4f, 0.5f, 1.0f),
                           "Select a clip, node, or effect to view its properties.");
        return;
    }

    // ---- Clip properties section ----
    if (!clip_name_.empty()) {
        ImGui::Text("Clip Properties");
        ImGui::Separator();
        ImGui::Spacing();

        // Name (editable)
        char name_buf[256];
        std::strncpy(name_buf, clip_name_.c_str(), sizeof(name_buf) - 1);
        name_buf[sizeof(name_buf) - 1] = '\0';
        if (ImGui::InputText("Name", name_buf, sizeof(name_buf))) {
            clip_name_ = name_buf;
        }

        // Media path (read-only)
        ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.7f, 1.0f), "Source:");
        ImGui::SameLine();
        ImGui::TextWrapped("%s", clip_media_path_.empty() ? "(none)" : clip_media_path_.c_str());

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Text("Timing");
        ImGui::Spacing();

        // Position
        float pos = static_cast<float>(clip_position_);
        if (ImGui::DragFloat("Position (s)", &pos, 0.01f, 0.0f, 3600.0f, "%.3f")) {
            clip_position_ = pos;
        }

        // In point
        float in_pt = static_cast<float>(clip_in_);
        if (ImGui::DragFloat("In Point (s)", &in_pt, 0.01f, 0.0f, 3600.0f, "%.3f")) {
            clip_in_ = in_pt;
        }

        // Out point
        float out_pt = static_cast<float>(clip_out_);
        if (ImGui::DragFloat("Out Point (s)", &out_pt, 0.01f, 0.0f, 3600.0f, "%.3f")) {
            clip_out_ = out_pt;
        }

        // Duration (read-only, derived)
        float duration = static_cast<float>(clip_out_ - clip_in_);
        ImGui::BeginDisabled();
        ImGui::DragFloat("Duration (s)", &duration, 0.0f, 0.0f, 0.0f, "%.3f");
        ImGui::EndDisabled();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Text("Speed / Retime");
        ImGui::Spacing();

        // Speed
        float speed = static_cast<float>(clip_speed_);
        if (ImGui::SliderFloat("Speed", &speed, 0.1f, 10.0f, "%.2fx")) {
            clip_speed_ = speed;
        }
        if (ImGui::Button("Reset Speed")) {
            clip_speed_ = 1.0;
        }
    }

    // ---- Node properties section (generic node inputs) ----
    if (selected_) {
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Node: %s", selected_->name().c_str());
        ImGui::Text("ID: %s", selected_->id().c_str());
        ImGui::Text("Category: %s", selected_->category().c_str());
        ImGui::Separator();

        auto& inputs = selected_->inputs();
        for (size_t i = 0; i < inputs.size(); ++i) {
            auto& input = inputs[i];
            ImGui::PushID(static_cast<int>(i));

            switch (input.type) {
            case ValueType::Float: {
                float val = 0.0f;
                auto current = selected_->get_value(input.id);
                if (!current.is_null()) {
                    try { val = current.get<float>(); } catch (...) {}
                }
                if (ImGui::SliderFloat(input.name.c_str(), &val, -10.0f, 10.0f)) {
                    selected_->set_value(input.id, NodeValue(ValueType::Float, val));
                }
                break;
            }
            case ValueType::Int: {
                int val = 0;
                auto current = selected_->get_value(input.id);
                if (!current.is_null()) {
                    try { val = current.get<int>(); } catch (...) {}
                }
                if (ImGui::SliderInt(input.name.c_str(), &val, -100, 100)) {
                    selected_->set_value(input.id, NodeValue(ValueType::Int, val));
                }
                break;
            }
            case ValueType::Bool: {
                bool val = false;
                auto current = selected_->get_value(input.id);
                if (!current.is_null()) {
                    try { val = current.get<bool>(); } catch (...) {}
                }
                if (ImGui::Checkbox(input.name.c_str(), &val)) {
                    selected_->set_value(input.id, NodeValue(ValueType::Bool, val));
                }
                break;
            }
            case ValueType::Color: {
                float col[4] = {1, 1, 1, 1};
                if (ImGui::ColorEdit4(input.name.c_str(), col)) {
                    // TODO: set color value on node
                }
                break;
            }
            case ValueType::String: {
                char buf[256] = {};
                auto current = selected_->get_value(input.id);
                if (!current.is_null()) {
                    try {
                        auto s = current.get<std::string>();
                        std::strncpy(buf, s.c_str(), sizeof(buf) - 1);
                    } catch (...) {}
                }
                if (ImGui::InputText(input.name.c_str(), buf, sizeof(buf))) {
                    selected_->set_value(input.id, NodeValue(ValueType::String, std::string(buf)));
                }
                break;
            }
            default:
                ImGui::Text("%s: (type %d)", input.name.c_str(), static_cast<int>(input.type));
                break;
            }

            ImGui::PopID();
        }
    }
}

// ---- MediaBrowserPanel ----

void MediaBrowserPanel::set_root_path(const std::string& path) {
    current_path_ = path;
    std::strncpy(path_buf_, current_path_.c_str(), sizeof(path_buf_) - 1);
    path_buf_[sizeof(path_buf_) - 1] = '\0';
    needs_refresh_ = true;
}

void MediaBrowserPanel::refresh_directory() {
    entries_.clear();
    selected_index_ = -1;
    needs_refresh_ = false;

    if (current_path_.empty()) return;

    // Use C++17 filesystem via platform directory listing
    // We use the POSIX/Win32 compatible approach through GLFW's platform
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    std::string search = current_path_;
    if (search.back() != '\\' && search.back() != '/') search += '\\';
    search += '*';
    HANDLE hFind = FindFirstFileA(search.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;
    do {
        std::string name = fd.cFileName;
        if (name == ".") continue;

        FileEntry entry;
        entry.name = name;
        entry.is_directory = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

        std::string base = current_path_;
        if (base.back() != '\\' && base.back() != '/') base += '\\';
        entry.full_path = base + name;

        if (!entry.is_directory) {
            LARGE_INTEGER sz;
            sz.LowPart = fd.nFileSizeLow;
            sz.HighPart = fd.nFileSizeHigh;
            entry.file_size = static_cast<u64>(sz.QuadPart);
        }

        // Extract extension
        auto dot = name.rfind('.');
        if (dot != std::string::npos) {
            entry.extension = name.substr(dot);
            // Lowercase
            for (auto& c : entry.extension) c = static_cast<char>(std::tolower(c));
        }

        entries_.push_back(std::move(entry));
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
#else
    DIR* dir = opendir(current_path_.c_str());
    if (!dir) return;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (name == ".") continue;

        FileEntry entry;
        entry.name = name;

        std::string base = current_path_;
        if (base.back() != '/') base += '/';
        entry.full_path = base + name;

        struct stat st;
        if (stat(entry.full_path.c_str(), &st) == 0) {
            entry.is_directory = S_ISDIR(st.st_mode);
            entry.file_size = static_cast<u64>(st.st_size);
        }

        auto dot = name.rfind('.');
        if (dot != std::string::npos) {
            entry.extension = name.substr(dot);
            for (auto& c : entry.extension) c = static_cast<char>(std::tolower(c));
        }

        entries_.push_back(std::move(entry));
    }
    closedir(dir);
#endif

    // Sort: directories first, then alphabetical
    std::sort(entries_.begin(), entries_.end(),
        [](const FileEntry& a, const FileEntry& b) {
            if (a.is_directory != b.is_directory) return a.is_directory > b.is_directory;
            return a.name < b.name;
        });
}

bool MediaBrowserPanel::is_media_file(const std::string& ext) const {
    return ext == ".mp4" || ext == ".mov" || ext == ".avi" || ext == ".mkv"
        || ext == ".mxf" || ext == ".webm" || ext == ".flv" || ext == ".wmv"
        || ext == ".m4v" || ext == ".ts" || ext == ".mpg" || ext == ".mpeg";
}

bool MediaBrowserPanel::is_audio_file(const std::string& ext) const {
    return ext == ".wav" || ext == ".mp3" || ext == ".aac" || ext == ".flac"
        || ext == ".ogg" || ext == ".m4a" || ext == ".aiff" || ext == ".wma";
}

bool MediaBrowserPanel::is_image_file(const std::string& ext) const {
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tiff"
        || ext == ".tif" || ext == ".exr" || ext == ".bmp" || ext == ".tga"
        || ext == ".dpx" || ext == ".hdr" || ext == ".webp" || ext == ".gif";
}

const char* MediaBrowserPanel::file_icon(const std::string& name, bool is_dir) const {
    if (is_dir) {
        if (name == "..") return "[..]";
        return "[D]";
    }
    auto dot = name.rfind('.');
    if (dot == std::string::npos) return "[ ]";
    std::string ext = name.substr(dot);
    for (auto& c : ext) c = static_cast<char>(std::tolower(c));

    if (is_media_file(ext))  return "[V]";
    if (is_audio_file(ext))  return "[A]";
    if (is_image_file(ext))  return "[I]";
    return "[ ]";
}

void MediaBrowserPanel::draw() {
    if (needs_refresh_) {
        refresh_directory();
    }

    // ---- Path bar ----
    ImGui::Text("Location:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 70);
    if (ImGui::InputText("##path", path_buf_, sizeof(path_buf_),
                         ImGuiInputTextFlags_EnterReturnsTrue)) {
        current_path_ = path_buf_;
        needs_refresh_ = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Go")) {
        current_path_ = path_buf_;
        needs_refresh_ = true;
    }

    ImGui::Separator();

    // ---- File list ----
    if (entries_.empty() && !current_path_.empty()) {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.6f, 1.0f), "Empty directory or invalid path.");
    } else if (current_path_.empty()) {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.6f, 1.0f),
                           "Enter a path above to browse files.");
    }

    ImGui::BeginChild("##file_list", ImVec2(0, 0), false,
                      ImGuiWindowFlags_HorizontalScrollbar);

    for (int i = 0; i < static_cast<int>(entries_.size()); ++i) {
        auto& entry = entries_[i];
        ImGui::PushID(i);

        // Icon + name
        const char* icon = file_icon(entry.name, entry.is_directory);
        char label[512];
        std::snprintf(label, sizeof(label), "%s %s", icon, entry.name.c_str());

        bool is_selected = (i == selected_index_);
        if (ImGui::Selectable(label, is_selected, ImGuiSelectableFlags_AllowDoubleClick)) {
            selected_index_ = i;

            if (!entry.is_directory) {
                media_selected.emit(entry.full_path);
            }

            // Double-click handling
            if (ImGui::IsMouseDoubleClicked(0)) {
                if (entry.is_directory) {
                    // Navigate into directory
                    current_path_ = entry.full_path;
                    std::strncpy(path_buf_, current_path_.c_str(), sizeof(path_buf_) - 1);
                    path_buf_[sizeof(path_buf_) - 1] = '\0';
                    needs_refresh_ = true;
                } else {
                    // Import media file
                    media_imported.emit(entry.full_path);
                }
            }
        }

        // Tooltip with file info on hover
        if (ImGui::IsItemHovered() && !entry.is_directory) {
            ImGui::BeginTooltip();
            ImGui::Text("File: %s", entry.name.c_str());
            ImGui::Text("Path: %s", entry.full_path.c_str());

            // Format file size
            if (entry.file_size < 1024) {
                ImGui::Text("Size: %llu B", static_cast<unsigned long long>(entry.file_size));
            } else if (entry.file_size < 1024 * 1024) {
                ImGui::Text("Size: %.1f KB", entry.file_size / 1024.0);
            } else if (entry.file_size < 1024ULL * 1024 * 1024) {
                ImGui::Text("Size: %.1f MB", entry.file_size / (1024.0 * 1024.0));
            } else {
                ImGui::Text("Size: %.2f GB", entry.file_size / (1024.0 * 1024.0 * 1024.0));
            }

            // File type
            if (is_media_file(entry.extension))       ImGui::Text("Type: Video");
            else if (is_audio_file(entry.extension))  ImGui::Text("Type: Audio");
            else if (is_image_file(entry.extension))  ImGui::Text("Type: Image");
            else                                       ImGui::Text("Type: %s", entry.extension.c_str());

            ImGui::EndTooltip();
        } else if (ImGui::IsItemHovered() && entry.is_directory) {
            ImGui::BeginTooltip();
            ImGui::Text("Folder: %s", entry.name.c_str());
            ImGui::Text("Double-click to open");
            ImGui::EndTooltip();
        }

        ImGui::PopID();
    }

    ImGui::EndChild();
}

// ---- ColorPanel ----

void ColorPanel::draw() {
    ImGui::Text("Basic Corrections");
    ImGui::Separator();

    bool changed = false;
    changed |= ImGui::SliderFloat("Exposure", &exposure_, -5.0f, 5.0f, "%.2f EV");
    changed |= ImGui::SliderFloat("Contrast", &contrast_, 0.0f, 3.0f, "%.2f");
    changed |= ImGui::SliderFloat("Saturation", &saturation_, 0.0f, 3.0f, "%.2f");
    changed |= ImGui::SliderFloat("Temperature", &temperature_, 2000.0f, 12000.0f, "%.0f K");
    changed |= ImGui::SliderFloat("Tint", &tint_, -1.0f, 1.0f, "%.2f");

    if (changed) {
        exposure_changed.emit(exposure_);
        contrast_changed.emit(contrast_);
        saturation_changed.emit(saturation_);
    }

    ImGui::Spacing();
    ImGui::Text("Lift / Gamma / Gain");
    ImGui::Separator();

    ImGui::Columns(3, "lgg_cols", false);

    ImGui::Text("Lift");
    float lift[3] = {lift_r_, lift_g_, lift_b_};
    if (ImGui::ColorEdit3("##lift", lift, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float)) {
        lift_r_ = lift[0]; lift_g_ = lift[1]; lift_b_ = lift[2];
    }

    ImGui::NextColumn();
    ImGui::Text("Gamma");
    float gamma[3] = {gamma_r_, gamma_g_, gamma_b_};
    if (ImGui::ColorEdit3("##gamma", gamma, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float)) {
        gamma_r_ = gamma[0]; gamma_g_ = gamma[1]; gamma_b_ = gamma[2];
    }

    ImGui::NextColumn();
    ImGui::Text("Gain");
    float gain[3] = {gain_r_, gain_g_, gain_b_};
    if (ImGui::ColorEdit3("##gain", gain, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float)) {
        gain_r_ = gain[0]; gain_g_ = gain[1]; gain_b_ = gain[2];
    }

    ImGui::Columns(1);

    // 重置按钮
    ImGui::Spacing();
    if (ImGui::Button("Reset All")) {
        exposure_ = 0.0f; contrast_ = 1.0f; saturation_ = 1.0f;
        temperature_ = 6500.0f; tint_ = 0.0f;
        lift_r_ = lift_g_ = lift_b_ = 0.0f;
        gamma_r_ = gamma_g_ = gamma_b_ = 1.0f;
        gain_r_ = gain_g_ = gain_b_ = 1.0f;
    }
}

} // namespace hola
