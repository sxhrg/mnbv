// hola/color/scopes.h - 视频示波器/监视器
// 对标 DaVinci Resolve / Premiere Pro 的 Lumetri Scopes：
// - 波形图 (Waveform: Luma / RGB / YCbCr)
// - 矢量示波器 (Vectorscope)
// - 直方图 (Histogram)
// - 色度图 (CIE Chromaticity)
// - 分量图 (Parade: RGB / YCbCr)
#pragma once

#include "hola/core/types.h"
#include "hola/core/buffer.h"
#include <vector>
#include <array>
#include <memory>
#include <mutex>
#include <string>

namespace hola {

// ---- 示波器类型 ----
enum class ScopeType : i32 {
    Waveform,
    Vectorscope,
    Histogram,
    Parade,
    CIEChromaticity,
};

// ---- 波形模式 ----
enum class WaveformMode : i32 {
    Luma,       // 亮度
    RGB,        // RGB 叠加
    YCbCr,      // YCbCr 分量
};

// ---- 示波器渲染数据 ----
// 所有示波器最终输出为一个 RGBA 图像，由 UI 层显示
struct ScopeImage {
    i32 width = 0;
    i32 height = 0;
    std::vector<u8> pixels;     // RGBA8 格式

    void resize(i32 w, i32 h);
    void clear(u8 r = 0, u8 g = 0, u8 b = 0, u8 a = 255);
    void set_pixel(i32 x, i32 y, u8 r, u8 g, u8 b, u8 a = 255);
    void add_pixel(i32 x, i32 y, u8 r, u8 g, u8 b, u8 intensity);
};

// ---- 波形图 ----
class WaveformScope {
public:
    WaveformScope();

    void set_mode(WaveformMode mode) { mode_ = mode; }
    WaveformMode mode() const { return mode_; }

    void set_size(i32 width, i32 height);

    // 分析帧数据并生成波形图像
    void analyze(const f32* rgba_data, i32 frame_width, i32 frame_height);

    const ScopeImage& image() const { return image_; }

    // 显示选项
    void set_brightness(f32 b) { brightness_ = b; }
    void set_show_graticule(bool v) { show_graticule_ = v; }

private:
    void draw_graticule();

    WaveformMode mode_ = WaveformMode::Luma;
    ScopeImage image_;
    f32 brightness_ = 1.0f;
    bool show_graticule_ = true;
};

// ---- 矢量示波器 ----
class VectorscopeDisplay {
public:
    VectorscopeDisplay();

    void set_size(i32 size);    // 正方形

    // 分析帧数据
    void analyze(const f32* rgba_data, i32 frame_width, i32 frame_height);

    const ScopeImage& image() const { return image_; }

    // 显示选项
    void set_brightness(f32 b) { brightness_ = b; }
    void set_zoom(f32 z) { zoom_ = z; }
    void set_show_graticule(bool v) { show_graticule_ = v; }
    void set_show_skin_tone_line(bool v) { show_skin_tone_ = v; }
    void set_show_targets(bool v) { show_targets_ = v; }

private:
    void draw_graticule();
    void draw_skin_tone_line();
    void draw_color_targets();

    ScopeImage image_;
    f32 brightness_ = 1.0f;
    f32 zoom_ = 1.0f;
    bool show_graticule_ = true;
    bool show_skin_tone_ = true;
    bool show_targets_ = true;
};

// ---- 直方图 ----
class HistogramScope {
public:
    HistogramScope();

    void set_size(i32 width, i32 height);

    // 分析帧数据
    void analyze(const f32* rgba_data, i32 frame_width, i32 frame_height);

    const ScopeImage& image() const { return image_; }

    // 统计数据
    struct Stats {
        std::array<i32, 256> r_hist{};
        std::array<i32, 256> g_hist{};
        std::array<i32, 256> b_hist{};
        std::array<i32, 256> luma_hist{};
        i32 max_count = 0;
        f32 mean_luma = 0.0f;
        f32 median_luma = 0.0f;
    };
    const Stats& stats() const { return stats_; }

    // 显示选项
    void set_show_rgb(bool v) { show_rgb_ = v; }
    void set_show_luma(bool v) { show_luma_ = v; }
    void set_log_scale(bool v) { log_scale_ = v; }

private:
    ScopeImage image_;
    Stats stats_;
    bool show_rgb_ = true;
    bool show_luma_ = true;
    bool log_scale_ = false;
};

// ---- RGB Parade ----
class ParadeScope {
public:
    ParadeScope();

    void set_size(i32 width, i32 height);

    void analyze(const f32* rgba_data, i32 frame_width, i32 frame_height);

    const ScopeImage& image() const { return image_; }

    void set_brightness(f32 b) { brightness_ = b; }

private:
    ScopeImage image_;
    f32 brightness_ = 1.0f;
};

// ---- CIE 色度图 ----
class CIEScope {
public:
    CIEScope();

    void set_size(i32 size);

    void analyze(const f32* rgba_data, i32 frame_width, i32 frame_height);

    const ScopeImage& image() const { return image_; }

    // 显示色域三角形
    void set_show_gamut(bool v) { show_gamut_ = v; }
    void set_gamut_name(const std::string& name) { gamut_name_ = name; }

private:
    void draw_cie_background();
    void draw_gamut_triangle();

    ScopeImage image_;
    bool show_gamut_ = true;
    std::string gamut_name_ = "Rec.709";
};

// ---- 示波器管理器 ----
class ScopeManager {
public:
    ScopeManager();
    ~ScopeManager();

    // 更新所有活动示波器（在新帧到达时调用）
    void update(const f32* rgba_data, i32 width, i32 height);

    // 各示波器实例
    WaveformScope& waveform() { return waveform_; }
    VectorscopeDisplay& vectorscope() { return vectorscope_; }
    HistogramScope& histogram() { return histogram_; }
    ParadeScope& parade() { return parade_; }
    CIEScope& cie() { return cie_; }

    // 启用/禁用各示波器（节省性能）
    void set_waveform_enabled(bool v) { waveform_enabled_ = v; }
    void set_vectorscope_enabled(bool v) { vectorscope_enabled_ = v; }
    void set_histogram_enabled(bool v) { histogram_enabled_ = v; }
    void set_parade_enabled(bool v) { parade_enabled_ = v; }
    void set_cie_enabled(bool v) { cie_enabled_ = v; }

    bool waveform_enabled() const { return waveform_enabled_; }
    bool vectorscope_enabled() const { return vectorscope_enabled_; }
    bool histogram_enabled() const { return histogram_enabled_; }
    bool parade_enabled() const { return parade_enabled_; }
    bool cie_enabled() const { return cie_enabled_; }

private:
    WaveformScope       waveform_;
    VectorscopeDisplay  vectorscope_;
    HistogramScope      histogram_;
    ParadeScope         parade_;
    CIEScope            cie_;

    bool waveform_enabled_ = true;
    bool vectorscope_enabled_ = true;
    bool histogram_enabled_ = true;
    bool parade_enabled_ = false;
    bool cie_enabled_ = false;

    std::mutex update_mutex_;
};

} // namespace hola
