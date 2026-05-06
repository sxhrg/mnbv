// hola/vis/chart.h - 图表对象
// HaLa 方向12 专题01：二维科学绘图
// 对象总账冻结项：图表对象 (Chart Object)
#pragma once

#include "hola/vis/vis_types.h"
#include "hola/vis/color.h"
#include "hola/vis/status.h"
#include "hola/vis/axis_config.h"
#include "hola/vis/series_style.h"
#include "hola/vis/result_card.h"
#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <functional>
#include <unordered_map>

namespace hola::vis {

// ---- 数据序列 ----
// 持有一组数据点及其样式
class DataSeries {
public:
    DataSeries() = default;
    explicit DataSeries(std::string_view name);

    // 设置 XY 数据
    void set_xy(std::vector<f64> x, std::vector<f64> y);

    // 设置仅 Y 数据（X 自动生成 0,1,2,...）
    void set_y(std::vector<f64> y);

    // 设置误差数据
    void set_error_y(std::vector<f64> err_low, std::vector<f64> err_high);
    void set_error_y_symmetric(std::vector<f64> err);
    void set_error_x(std::vector<f64> err_low, std::vector<f64> err_high);

    // 设置额外维度数据（气泡大小、颜色值等）
    void set_size_data(std::vector<f64> sizes);
    void set_color_data(std::vector<f64> values);

    // 设置二维网格数据（热力图、等高线）
    void set_grid_data(std::vector<f64> x_edges, std::vector<f64> y_edges,
                       std::vector<f64> z_values, i32 rows, i32 cols);

    // 追加数据点（流式）
    void append(f64 x, f64 y);
    void append_y(f64 y);

    // 数据访问
    const std::vector<f64>& x_data() const { return x_; }
    const std::vector<f64>& y_data() const { return y_; }
    const std::vector<f64>& error_y_low() const { return err_y_low_; }
    const std::vector<f64>& error_y_high() const { return err_y_high_; }
    const std::vector<f64>& error_x_low() const { return err_x_low_; }
    const std::vector<f64>& error_x_high() const { return err_x_high_; }
    const std::vector<f64>& size_data() const { return size_data_; }
    const std::vector<f64>& color_data() const { return color_data_; }
    const std::vector<f64>& z_data() const { return z_; }
    i32 grid_rows() const { return grid_rows_; }
    i32 grid_cols() const { return grid_cols_; }

    size_t point_count() const { return y_.size(); }
    bool   empty()       const { return y_.empty(); }
    bool   has_errors()  const { return !err_y_low_.empty(); }
    bool   has_grid()    const { return grid_rows_ > 0 && grid_cols_ > 0; }

    // 数据范围
    Range1D x_range() const;
    Range1D y_range() const;
    Range1D z_range() const;

    // 样式
    SeriesStyle&       style()       { return style_; }
    const SeriesStyle& style() const { return style_; }
    void set_style(SeriesStyle s) { style_ = std::move(s); }

    // 名称
    const std::string& name() const { return style_.name; }
    void set_name(std::string_view n) { style_.name = std::string(n); }

    // 可见性
    bool visible() const { return style_.visible; }
    void set_visible(bool v) { style_.visible = v; }

    // 计算数据摘要
    DataSummary compute_x_summary() const;
    DataSummary compute_y_summary() const;

private:
    std::vector<f64> x_;
    std::vector<f64> y_;
    std::vector<f64> err_y_low_;
    std::vector<f64> err_y_high_;
    std::vector<f64> err_x_low_;
    std::vector<f64> err_x_high_;
    std::vector<f64> size_data_;
    std::vector<f64> color_data_;
    std::vector<f64> z_;
    i32 grid_rows_ = 0;
    i32 grid_cols_ = 0;
    SeriesStyle style_;
};

// ---- 注释对象 ----
struct Annotation {
    enum class Type : i32 {
        Text,
        Arrow,
        Line,
        Rect,
        Ellipse,
        Bracket
    };

    Type type = Type::Text;

    // 位置（数据坐标）
    Point2D position = {0.0, 0.0};
    Point2D end_position = {0.0, 0.0};  // Arrow/Line 的终点

    // 文本
    std::string text;
    f64         font_size   = 10.0;
    FontWeight  font_weight = FontWeight::Regular;
    std::string font_family = "sans-serif";
    TextHAlign  h_align     = TextHAlign::Center;
    TextVAlign  v_align     = TextVAlign::Bottom;
    f64         rotation    = 0.0;

    // 视觉
    VisColor text_color = colors::black;
    VisColor bg_color   = colors::transparent;
    VisColor border_color = colors::black;
    f64      border_width = 0.0;
    f64      padding      = 2.0;
    f32      opacity      = 1.0f;

    // 箭头
    bool arrow_head = true;
    f64  arrow_size = 8.0;

    // 坐标系统
    bool use_pixel_coords = false;  // true = 像素坐标, false = 数据坐标

    // 工厂方法
    static Annotation text_at(Point2D pos, std::string_view txt, f64 size = 10.0);
    static Annotation arrow_to(Point2D from, Point2D to, std::string_view txt = {});
    static Annotation hline(f64 y, VisColor color = colors::gray, LineStyle style = LineStyle::Dash);
    static Annotation vline(f64 x, VisColor color = colors::gray, LineStyle style = LineStyle::Dash);
    static Annotation rect_region(Point2D p1, Point2D p2, VisColor fill = {0.5f, 0.5f, 0.5f, 0.1f});
};

// ---- 图例配置 ----
struct LegendConfig {
    bool visible = true;
    LegendPosition position = LegendPosition::TopRight;

    // 自定义位置（position == Custom 时使用）
    Point2D custom_position = {0.0, 0.0};
    bool    use_pixel_coords = false;

    // 样式
    VisColor bg_color     = {1.0f, 1.0f, 1.0f, 0.85f};
    VisColor border_color = {0.7f, 0.7f, 0.7f, 1.0f};
    f64      border_width = 0.5;
    f64      padding      = 6.0;
    f64      spacing      = 4.0;   // 条目间距
    f64      font_size    = 10.0;
    VisColor font_color   = colors::black;
    std::string font_family = "sans-serif";

    // 图例标记
    f64 marker_size  = 12.0;  // 图例中标记/线段的宽度
    f64 marker_height = 2.0;  // 线段高度

    // 列数
    i32 columns = 1;

    // 排序
    bool reverse_order = false;
};

// ---- 图表标题配置 ----
struct TitleConfig {
    std::string text;
    bool visible = true;
    f64         font_size   = 14.0;
    FontWeight  font_weight = FontWeight::Bold;
    std::string font_family = "sans-serif";
    VisColor    color       = colors::black;
    TextHAlign  h_align     = TextHAlign::Center;
    f64         padding     = 8.0;
};

// ---- 图表背景配置 ----
struct ChartBackground {
    VisColor figure_bg = colors::white;
    VisColor plot_bg   = colors::white;
    VisColor border_color = {0.8f, 0.8f, 0.8f, 1.0f};
    f64      border_width = 0.5;
};

// ---- 图表对象 ----
// 文档要求：正式冻结的四类对象之一
// 一个完整的二维科学图表，包含数据、坐标轴、图例、注释等
class Chart {
public:
    Chart();
    ~Chart();

    Chart(const Chart&) = delete;
    Chart& operator=(const Chart&) = delete;
    Chart(Chart&&) noexcept;
    Chart& operator=(Chart&&) noexcept;

    // ---- 数据序列管理 ----
    // 添加序列，返回序列索引
    i32 add_series(DataSeries series);

    // 快捷添加：折线图
    i32 plot(std::vector<f64> x, std::vector<f64> y,
             std::string_view name = {}, VisColor color = {});

    // 快捷添加：仅 Y 数据
    i32 plot_y(std::vector<f64> y, std::string_view name = {},
               VisColor color = {});

    // 快捷添加：散点图
    i32 scatter(std::vector<f64> x, std::vector<f64> y,
                std::string_view name = {}, VisColor color = {});

    // 快捷添加：柱状图
    i32 bar(std::vector<f64> x, std::vector<f64> y,
            std::string_view name = {}, VisColor color = {});

    // 快捷添加：面积图
    i32 area(std::vector<f64> x, std::vector<f64> y,
             std::string_view name = {}, VisColor color = {});

    // 快捷添加：阶梯图
    i32 step(std::vector<f64> x, std::vector<f64> y,
             std::string_view name = {}, VisColor color = {});

    // 快捷添加：茎叶图
    i32 stem(std::vector<f64> x, std::vector<f64> y,
             std::string_view name = {}, VisColor color = {});

    // 快捷添加：误差线图
    i32 errorbar(std::vector<f64> x, std::vector<f64> y,
                 std::vector<f64> err, std::string_view name = {},
                 VisColor color = {});

    // 快捷添加：直方图
    i32 histogram(std::vector<f64> data, i32 bins = 30,
                  std::string_view name = {}, VisColor color = {});

    // 快捷添加：热力图
    i32 heatmap(std::vector<f64> x_edges, std::vector<f64> y_edges,
                std::vector<f64> z, i32 rows, i32 cols,
                std::string_view name = {});

    // 序列访问
    DataSeries*       series(i32 index);
    const DataSeries* series(i32 index) const;
    DataSeries*       series_by_name(std::string_view name);
    i32               series_count() const;
    void              remove_series(i32 index);
    void              clear_series();

    // ---- 坐标轴 ----
    AxisConfig&       x_axis()       { return x_axis_; }
    const AxisConfig& x_axis() const { return x_axis_; }
    AxisConfig&       y_axis()       { return y_axis_; }
    const AxisConfig& y_axis() const { return y_axis_; }

    // 第二坐标轴（可选）
    void enable_secondary_x(AxisConfig config = {});
    void enable_secondary_y(AxisConfig config = {});
    AxisConfig*       secondary_x();
    AxisConfig*       secondary_y();
    const AxisConfig* secondary_x() const;
    const AxisConfig* secondary_y() const;

    // 设置坐标轴范围
    void set_xlim(f64 min, f64 max);
    void set_ylim(f64 min, f64 max);
    void auto_range();

    // ---- 标题与标签 ----
    void set_title(std::string_view title);
    void set_xlabel(std::string_view label);
    void set_ylabel(std::string_view label);
    TitleConfig&       title_config()       { return title_; }
    const TitleConfig& title_config() const { return title_; }

    // ---- 图例 ----
    LegendConfig&       legend()       { return legend_; }
    const LegendConfig& legend() const { return legend_; }

    // ---- 注释 ----
    i32 add_annotation(Annotation ann);
    Annotation*       annotation(i32 index);
    const Annotation* annotation(i32 index) const;
    i32               annotation_count() const;
    void              remove_annotation(i32 index);
    void              clear_annotations();

    // ---- 背景与布局 ----
    ChartBackground&       background()       { return background_; }
    const ChartBackground& background() const { return background_; }
    Margins&       margins()       { return margins_; }
    const Margins& margins() const { return margins_; }

    // 图表尺寸（像素）
    void set_size(i32 width, i32 height);
    i32  width()  const { return width_; }
    i32  height() const { return height_; }

    // DPI
    void set_dpi(i32 dpi);
    i32  dpi() const { return dpi_; }

    // ---- 网格 ----
    void set_grid(GridStyle style);
    void set_grid_x(GridStyle style);
    void set_grid_y(GridStyle style);

    // ---- 坐标系 ----
    void set_coord_system(CoordSystem cs);
    CoordSystem coord_system() const { return coord_system_; }

    // ---- 样式循环器 ----
    StyleCycler&       style_cycler()       { return cycler_; }
    const StyleCycler& style_cycler() const { return cycler_; }

    // ---- 结果说明卡 ----
    ResultCard&       result_card()       { return result_card_; }
    const ResultCard& result_card() const { return result_card_; }

    // 自动填充结果说明卡（从当前图表状态提取信息）
    void populate_result_card();

    // ---- 布局计算 ----
    // 计算绘图区域（去除边距、标题、坐标轴标签后的区域）
    Rect2D compute_plot_area() const;

    // 计算坐标映射器
    CoordMapper compute_x_mapper() const;
    CoordMapper compute_y_mapper() const;

    // 自动计算数据范围
    Range1D compute_data_x_range() const;
    Range1D compute_data_y_range() const;

    // ---- 数据查询 ----
    // 查找最近的数据点（用于交互拾取）
    struct HitResult {
        i32     series_index = -1;
        i32     point_index  = -1;
        f64     distance     = std::numeric_limits<f64>::max();
        Point2D data_point;
    };
    HitResult hit_test(Point2D pixel_pos, f64 tolerance = 10.0) const;

private:
    // 数据
    std::vector<DataSeries> series_;
    StyleCycler cycler_;

    // 坐标轴
    AxisConfig x_axis_;
    AxisConfig y_axis_;
    std::optional<AxisConfig> secondary_x_;
    std::optional<AxisConfig> secondary_y_;

    // 外观
    TitleConfig     title_;
    LegendConfig    legend_;
    ChartBackground background_;
    Margins         margins_ = {60.0, 20.0, 50.0, 70.0};  // top, right, bottom, left

    // 注释
    std::vector<Annotation> annotations_;

    // 布局
    i32 width_  = 800;
    i32 height_ = 600;
    i32 dpi_    = 150;
    CoordSystem coord_system_ = CoordSystem::Cartesian;

    // 结果说明卡
    ResultCard result_card_;

    // 内部辅助
    VisColor next_color();
};

} // namespace hola::vis
