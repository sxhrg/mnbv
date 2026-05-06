// hola/color/color_grading.h - 专业调色系统
// 对标 DaVinci Resolve 调色页面：
// - 三向色轮 (Lift/Gamma/Gain/Offset)
// - 主调色曲线 (Custom Curves)
// - HDR 色轮 (Log wheels)
// - 色彩匹配 (Color Match)
// - 调色版本管理 (Grade Versions)
#pragma once

#include "hola/node/node.h"
#include "hola/core/types.h"
#include "hola/core/signal.h"
#include <vector>
#include <memory>
#include <string>
#include <array>

namespace hola {

// ---- 色轮参数 ----
struct ColorWheelParams {
    f32 r = 0.0f, g = 0.0f, b = 0.0f;  // RGB 偏移 (-1 ~ +1)
    f32 master = 1.0f;                    // 主控 (0 ~ 2)

    // 从色轮 UI 坐标转换
    static ColorWheelParams from_wheel(f32 angle, f32 radius, f32 master);
};

// ---- 三向色彩校正参数 ----
struct PrimaryGradeParams {
    // Lift/Gamma/Gain/Offset 四向色轮
    ColorWheelParams lift;      // 暗部
    ColorWheelParams gamma;     // 中间调
    ColorWheelParams gain;      // 高光
    ColorWheelParams offset;    // 整体偏移

    // 全局调整
    f32 contrast = 1.0f;        // 对比度 (0.0 ~ 4.0, 默认 1.0)
    f32 pivot = 0.435f;         // 对比度中心点
    f32 saturation = 1.0f;      // 饱和度 (0.0 ~ 4.0)
    f32 hue_shift = 0.0f;       // 色相偏移 (-180 ~ +180 度)
    f32 luminance_mix = 1.0f;   // 亮度混合

    // 色温/色调微调
    f32 temperature = 0.0f;     // 色温偏移 (-100 ~ +100)
    f32 tint = 0.0f;            // 色调偏移 (-100 ~ +100)

    // 高光/阴影恢复
    f32 highlight_recovery = 0.0f;  // 高光恢复 (0 ~ 1)
    f32 shadow_recovery = 0.0f;     // 阴影恢复 (0 ~ 1)

    void reset();
    bool is_identity() const;
};

// ---- Log 调色参数 (HDR) ----
struct LogGradeParams {
    // Log 色轮（对数空间的 Shadow/Midtone/Highlight/Offset）
    ColorWheelParams shadow;
    ColorWheelParams midtone;
    ColorWheelParams highlight;
    ColorWheelParams offset;

    // 范围控制
    f32 low_range = 0.0f;       // 暗部范围上限
    f32 high_range = 0.55f;     // 高光范围下限
    f32 mid_detail = 0.0f;      // 中间调细节 (-100 ~ +100)

    // 对比度
    f32 contrast = 1.0f;
    f32 pivot = 0.435f;
    f32 saturation = 1.0f;

    void reset();
    bool is_identity() const;
};

// ---- 自定义曲线 ----
class GradingCurve {
public:
    struct ControlPoint {
        f32 x, y;               // 归一化坐标 (0~1)
    };

    enum class Channel : i32 {
        Master = 0,     // 亮度
        Red,
        Green,
        Blue,
        HueVsHue,      // 色相 vs 色相
        HueVsSat,      // 色相 vs 饱和度
        HueVsLum,      // 色相 vs 亮度
        LumVsSat,      // 亮度 vs 饱和度
        SatVsSat,       // 饱和度 vs 饱和度
        Count
    };

    GradingCurve();

    // 控制点管理
    void add_point(Channel ch, f32 x, f32 y);
    void remove_point(Channel ch, i32 index);
    void move_point(Channel ch, i32 index, f32 x, f32 y);
    const std::vector<ControlPoint>& points(Channel ch) const;

    // 评估曲线（三次样条插值）
    f32 evaluate(Channel ch, f32 input) const;

    // 生成 LUT（用于 GPU 加速）
    std::vector<f32> generate_lut(Channel ch, i32 size = 256) const;

    void reset(Channel ch);
    void reset_all();

private:
    // 三次 Hermite 样条插值
    f32 cubic_interpolate(const std::vector<ControlPoint>& pts, f32 x) const;

    std::array<std::vector<ControlPoint>, static_cast<i32>(Channel::Count)> channels_;
};

// ---- HSL 限定器 (Qualifier) ----
struct HSLQualifier {
    // 色相范围
    f32 hue_center = 0.0f;      // 中心色相 (0~360)
    f32 hue_width = 30.0f;      // 宽度
    f32 hue_soft = 10.0f;       // 柔化

    // 饱和度范围
    f32 sat_low = 0.0f;
    f32 sat_high = 1.0f;
    f32 sat_soft_low = 0.0f;
    f32 sat_soft_high = 0.0f;

    // 亮度范围
    f32 lum_low = 0.0f;
    f32 lum_high = 1.0f;
    f32 lum_soft_low = 0.0f;
    f32 lum_soft_high = 0.0f;

    // 降噪/模糊 matte
    i32 denoise_radius = 0;
    i32 blur_radius = 0;
    bool invert = false;

    // 计算像素的 matte 值 (0~1)
    f32 qualify(f32 h, f32 s, f32 l) const;
};

// ---- Power Window (调色窗口/遮罩) ----
class PowerWindow {
public:
    enum class Shape : i32 {
        Circle,
        Rectangle,     // 带圆角
        Polygon,
        Gradient,      // 线性/径向渐变
        Curve,         // 贝塞尔路径
    };

    PowerWindow();

    Shape shape() const { return shape_; }
    void set_shape(Shape s) { shape_ = s; }

    // 位置/大小 (归一化 0~1)
    f32 center_x() const { return cx_; }
    f32 center_y() const { return cy_; }
    void set_center(f32 x, f32 y) { cx_ = x; cy_ = y; }

    f32 width() const { return width_; }
    f32 height() const { return height_; }
    void set_size(f32 w, f32 h) { width_ = w; height_ = h; }

    f32 rotation() const { return rotation_; }
    void set_rotation(f32 deg) { rotation_ = deg; }

    f32 softness() const { return softness_; }
    void set_softness(f32 s) { softness_ = std::max(0.0f, std::min(1.0f, s)); }

    bool inverted() const { return inverted_; }
    void set_inverted(bool v) { inverted_ = v; }

    // 多边形/曲线控制点
    void add_vertex(f32 x, f32 y);
    void remove_vertex(i32 index);
    void move_vertex(i32 index, f32 x, f32 y);
    const std::vector<std::pair<f32, f32>>& vertices() const { return vertices_; }

    // 计算像素的遮罩值 (0~1)
    f32 evaluate(f32 px, f32 py) const;

    // 跟踪数据（关联 Tracker）
    void set_tracked(bool v) { tracked_ = v; }
    bool is_tracked() const { return tracked_; }

private:
    Shape shape_ = Shape::Circle;
    f32 cx_ = 0.5f, cy_ = 0.5f;
    f32 width_ = 0.3f, height_ = 0.3f;
    f32 rotation_ = 0.0f;
    f32 softness_ = 0.1f;
    bool inverted_ = false;
    bool tracked_ = false;
    std::vector<std::pair<f32, f32>> vertices_;
};

// ---- 调色节点 (单个调色层) ----
struct GradeLayer {
    std::string     name = "Grade";
    bool            enabled = true;
    f32             mix = 1.0f;         // 混合强度

    // 调色参数
    PrimaryGradeParams  primary;
    LogGradeParams      log;
    GradingCurve        curves;

    // 限定器 + 窗口
    HSLQualifier        qualifier;
    bool                qualifier_enabled = false;
    PowerWindow         window;
    bool                window_enabled = false;

    void reset();
};

// ---- 调色版本 ----
struct GradeVersion {
    std::string             name = "Version 1";
    std::vector<GradeLayer> layers;
};

// ---- 调色节点 (Node Graph 中的节点) ----
class ColorGradingNode : public Node {
public:
    ColorGradingNode();

    std::string id()       const override { return "hola.color_grading"; }
    std::string name()     const override { return "Color Grading"; }
    std::string category() const override { return "Color"; }
    NodePtr     copy()     const override;

    void value(const NodeValueTable& input_values,
               const NodeGlobals& globals,
               NodeValueTable& output) const override;

    std::string shader_code() const override;

    // 调色层管理
    GradeLayer& add_layer(const std::string& name = "Grade");
    void remove_layer(i32 index);
    void move_layer(i32 from, i32 to);
    GradeLayer& layer(i32 index) { return current_version().layers[index]; }
    const GradeLayer& layer(i32 index) const { return current_version().layers[index]; }
    i32 layer_count() const { return static_cast<i32>(current_version().layers.size()); }

    // 版本管理
    i32 add_version(const std::string& name = "");
    void remove_version(i32 index);
    void set_current_version(i32 index);
    i32 current_version_index() const { return current_version_; }
    GradeVersion& current_version() { return versions_[current_version_]; }
    const GradeVersion& current_version() const { return versions_[current_version_]; }
    i32 version_count() const { return static_cast<i32>(versions_.size()); }

    // 复制调色到另一个片段
    void copy_grade_to(ColorGradingNode* target) const;

    // 重置当前版本
    void reset_current();

    Signal<> grade_changed;

private:
    std::vector<GradeVersion> versions_;
    i32 current_version_ = 0;
};

// ---- 色彩匹配 ----
class ColorMatcher {
public:
    // 分析源帧的色彩统计
    struct ColorStats {
        f32 mean_r, mean_g, mean_b;
        f32 std_r, std_g, std_b;
        f32 median_r, median_g, median_b;
        // 直方图 (256 bins per channel)
        std::array<i32, 256> hist_r, hist_g, hist_b;
    };

    static ColorStats analyze(const f32* rgba_data, i32 width, i32 height);

    // 生成匹配参数：将 source 的色彩特征匹配到 target
    static PrimaryGradeParams match(const ColorStats& source, const ColorStats& target);

    // 自动白平衡
    static PrimaryGradeParams auto_white_balance(const f32* rgba_data, i32 width, i32 height);

    // 自动曝光
    static f32 auto_exposure(const f32* rgba_data, i32 width, i32 height, f32 target_mid = 0.18f);
};

} // namespace hola
