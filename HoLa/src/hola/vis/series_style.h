// hola/vis/series_style.h - 序列样式档案
// HaLa 方向12 专题01：二维科学绘图
// 对象总账冻结项：序列样式档案 (Series Style Profile)
#pragma once

#include "hola/vis/vis_types.h"
#include "hola/vis/color.h"
#include <string>
#include <vector>
#include <optional>

namespace hola::vis {

// ---- 线条样式 ----
struct LineSpec {
    VisColor   color      = colors::blue;
    f64        width      = 1.5;
    LineStyle  style      = LineStyle::Solid;
    f32        opacity    = 1.0f;
    // 虚线模式：dash_pattern[0]=线段长, [1]=间隔长, [2]=线段长...
    std::vector<f64> dash_pattern;

    // 快捷构造
    static LineSpec solid(VisColor c, f64 w = 1.5) {
        return {c, w, LineStyle::Solid, 1.0f, {}};
    }
    static LineSpec dashed(VisColor c, f64 w = 1.5) {
        return {c, w, LineStyle::Dash, 1.0f, {6.0, 3.0}};
    }
    static LineSpec dotted(VisColor c, f64 w = 1.5) {
        return {c, w, LineStyle::Dot, 1.0f, {1.5, 2.0}};
    }
    static LineSpec dash_dot(VisColor c, f64 w = 1.5) {
        return {c, w, LineStyle::DashDot, 1.0f, {6.0, 2.0, 1.5, 2.0}};
    }
    static LineSpec none() {
        return {{}, 0.0, LineStyle::None, 0.0f, {}};
    }
};

// ---- 标记样式 ----
struct MarkerSpec {
    MarkerShape shape   = MarkerShape::None;
    f64         size    = 6.0;
    VisColor    color   = colors::blue;
    VisColor    edge_color = colors::black;
    f64         edge_width = 0.5;
    f32         opacity = 1.0f;

    static MarkerSpec circle(VisColor c, f64 sz = 6.0) {
        return {MarkerShape::Circle, sz, c, colors::black, 0.5f, 1.0f};
    }
    static MarkerSpec square(VisColor c, f64 sz = 6.0) {
        return {MarkerShape::Square, sz, c, colors::black, 0.5f, 1.0f};
    }
    static MarkerSpec diamond(VisColor c, f64 sz = 6.0) {
        return {MarkerShape::Diamond, sz, c, colors::black, 0.5f, 1.0f};
    }
    static MarkerSpec none() {
        return {MarkerShape::None, 0.0, {}, {}, 0.0, 0.0f};
    }
};

// ---- 填充样式 ----
struct FillSpec {
    FillMode mode      = FillMode::None;
    VisColor color     = colors::blue;
    f32      opacity   = 0.3f;
    // 渐变填充
    VisColor gradient_start = colors::blue;
    VisColor gradient_end   = colors::transparent;
    // 阴影线间距（用于 Hatch 模式）
    f64      hatch_spacing  = 4.0;
    f64      hatch_angle    = 0.0;  // 度

    static FillSpec solid(VisColor c, f32 opacity = 0.3f) {
        return {FillMode::Solid, c, opacity, c, colors::transparent, 4.0, 0.0};
    }
    static FillSpec none() {
        return {};
    }
};

// ---- 误差线样式 ----
struct ErrorBarSpec {
    bool     visible    = false;
    VisColor color      = colors::black;
    f64      line_width = 1.0;
    f64      cap_width  = 4.0;  // 误差线端帽宽度
    f32      opacity    = 1.0f;
};

// ---- 文本标签样式 ----
struct TextLabelSpec {
    bool        visible     = false;
    std::string font_family = "sans-serif";
    f64         font_size   = 10.0;
    FontWeight  font_weight = FontWeight::Regular;
    VisColor    color       = colors::black;
    TextHAlign  h_align     = TextHAlign::Center;
    TextVAlign  v_align     = TextVAlign::Bottom;
    f64         offset_x    = 0.0;
    f64         offset_y    = -4.0;  // 默认在数据点上方
    f64         rotation    = 0.0;   // 度
    f32         opacity     = 1.0f;
    std::string format_str;          // 数值格式化字符串，如 "{:.2f}"
};

// ---- 序列样式档案 ----
// 文档要求：正式冻结的四类对象之一
// 定义一个数据序列的完整视觉表现
struct SeriesStyle {
    // 基本信息
    std::string name;
    PlotType    plot_type = PlotType::Line;
    bool        visible   = true;
    i32         z_order   = 0;       // 绘制顺序，越大越靠前

    // 视觉元素
    LineSpec    line;
    MarkerSpec  marker;
    FillSpec    fill;
    ErrorBarSpec error_bar;
    TextLabelSpec data_label;

    // 插值
    InterpolationMode interpolation = InterpolationMode::Linear;
    i32 interpolation_segments = 64; // 曲线插值细分段数

    // 柱状图/直方图特有
    f64  bar_width     = 0.8;   // 相对宽度 [0,1]
    f64  bar_offset    = 0.0;   // 分组偏移
    bool bar_stacked   = false;

    // 散点图特有
    bool size_by_data  = false;  // 气泡图模式
    f64  min_marker_size = 2.0;
    f64  max_marker_size = 30.0;

    // 颜色映射（用于热力图、散点着色等）
    std::optional<std::string> colormap_name;
    Range1D colormap_range = {0.0, 1.0};

    // ---- 预设样式工厂 ----
    static SeriesStyle line_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Line;
        s.line = LineSpec::solid(color);
        s.marker = MarkerSpec::none();
        return s;
    }

    static SeriesStyle scatter_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Scatter;
        s.line = LineSpec::none();
        s.marker = MarkerSpec::circle(color, 6.0);
        return s;
    }

    static SeriesStyle line_marker(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Line;
        s.line = LineSpec::solid(color);
        s.marker = MarkerSpec::circle(color, 4.0);
        return s;
    }

    static SeriesStyle bar_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Bar;
        s.line = LineSpec::solid(colors::black, 0.5);
        s.fill = FillSpec::solid(color, 0.85f);
        return s;
    }

    static SeriesStyle area_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Area;
        s.line = LineSpec::solid(color);
        s.fill = FillSpec::solid(color, 0.3f);
        return s;
    }

    static SeriesStyle histogram_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Histogram;
        s.line = LineSpec::solid(colors::black, 0.5);
        s.fill = FillSpec::solid(color, 0.7f);
        s.bar_width = 1.0;
        return s;
    }

    static SeriesStyle step_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Step;
        s.line = LineSpec::solid(color, 1.5);
        s.interpolation = InterpolationMode::Step;
        return s;
    }

    static SeriesStyle errorbar_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::ErrorBar;
        s.line = LineSpec::none();
        s.marker = MarkerSpec::circle(color, 5.0);
        s.error_bar = {true, color, 1.0, 4.0, 1.0f};
        return s;
    }

    static SeriesStyle stem_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Stem;
        s.line = LineSpec::solid(color, 1.0);
        s.marker = MarkerSpec::circle(color, 5.0);
        return s;
    }

    static SeriesStyle heatmap_default(std::string_view name) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Heatmap;
        s.colormap_name = "viridis";
        return s;
    }

    static SeriesStyle contour_default(std::string_view name) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Contour;
        s.line = LineSpec::solid(colors::black, 1.0);
        s.colormap_name = "viridis";
        return s;
    }

    static SeriesStyle bubble_default(std::string_view name, VisColor color) {
        SeriesStyle s;
        s.name = std::string(name);
        s.plot_type = PlotType::Bubble;
        s.line = LineSpec::solid(colors::black, 0.5);
        s.marker = MarkerSpec::circle(color, 10.0);
        s.fill = FillSpec::solid(color, 0.5f);
        s.size_by_data = true;
        return s;
    }
};

// ---- 自动样式循环器 ----
// 为多序列图表自动分配不同颜色和标记
class StyleCycler {
public:
    StyleCycler();

    // 获取第 index 个序列的默认样式
    SeriesStyle next_line_style(std::string_view name);
    SeriesStyle next_scatter_style(std::string_view name);
    SeriesStyle next_bar_style(std::string_view name);

    // 重置循环
    void reset();

    // 设置自定义颜色循环
    void set_color_cycle(std::vector<VisColor> cycle);

    // 获取当前颜色
    VisColor current_color() const;

private:
    std::vector<VisColor> color_cycle_;
    std::vector<MarkerShape> marker_cycle_;
    std::vector<LineStyle> line_cycle_;
    u32 color_index_  = 0;
    u32 marker_index_ = 0;
    u32 line_index_   = 0;
};

} // namespace hola::vis
