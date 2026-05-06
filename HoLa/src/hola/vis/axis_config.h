// hola/vis/axis_config.h - 坐标系配置表
// HaLa 方向12 专题01：二维科学绘图
// 对象总账冻结项：坐标系配置表 (Axis Configuration)
#pragma once

#include "hola/vis/vis_types.h"
#include "hola/vis/color.h"
#include <string>
#include <vector>
#include <optional>
#include <functional>

namespace hola::vis {

// ---- 刻度值 ----
struct TickValue {
    f64         position = 0.0;
    std::string label;
    bool        is_minor = false;
};

// ---- 刻度生成策略 ----
enum class TickMode {
    Auto,       // 自动计算刻度
    Fixed,      // 使用固定刻度值
    Multiple,   // 按倍数生成 (如每隔 0.5)
    Log,        // 对数刻度 (1, 10, 100, ...)
    Custom      // 自定义回调
};

// ---- 刻度格式化 ----
enum class TickFormat {
    Auto,           // 自动选择
    Fixed,          // 固定小数位 (如 3.14)
    Scientific,     // 科学计数法 (如 3.14e+00)
    Engineering,    // 工程计数法 (如 3.14k)
    Percentage,     // 百分比 (如 31.4%)
    DateTime,       // 日期时间
    Custom          // 自定义格式化函数
};

// ---- 自定义刻度格式化回调 ----
using TickFormatter = std::function<std::string(f64 value)>;
using TickGenerator = std::function<std::vector<TickValue>(Range1D range, i32 max_ticks)>;

// ---- 坐标轴配置 ----
struct AxisConfig {
    // 基本属性
    std::string label;
    AxisPosition position = AxisPosition::Bottom;
    bool visible = true;

    // 数据范围
    std::optional<Range1D> range;  // nullopt = 自动范围
    bool auto_range   = true;
    f64  auto_padding = 0.05;     // 自动范围时的边距比例

    // 缩放
    ScaleType scale = ScaleType::Linear;
    f64 power_exponent = 2.0;     // Power 缩放的指数
    f64 symlog_threshold = 1.0;   // Symlog 的线性阈值

    // 反转
    bool inverted = false;

    // 轴线样式
    VisColor axis_color = colors::black;
    f64      axis_width = 1.0;

    // 标签样式
    VisColor    label_color   = colors::black;
    f64         label_size    = 12.0;
    FontWeight  label_weight  = FontWeight::Regular;
    std::string label_font    = "sans-serif";
    f64         label_padding = 8.0;

    // 主刻度
    TickMode    tick_mode       = TickMode::Auto;
    TickFormat  tick_format     = TickFormat::Auto;
    i32         tick_count_hint = 8;     // 建议刻度数量
    f64         tick_step       = 0.0;   // Multiple 模式的步长
    TickDirection tick_direction = TickDirection::Outside;
    f64         tick_length     = 5.0;
    f64         tick_width      = 1.0;
    VisColor    tick_color      = colors::black;

    // 刻度标签
    bool        tick_labels_visible = true;
    f64         tick_label_size     = 10.0;
    VisColor    tick_label_color    = colors::black;
    FontWeight  tick_label_weight   = FontWeight::Regular;
    std::string tick_label_font     = "sans-serif";
    f64         tick_label_rotation = 0.0;  // 度
    f64         tick_label_padding  = 3.0;
    i32         tick_label_precision = -1;  // -1 = 自动

    // 次刻度
    bool     minor_ticks_visible = false;
    i32      minor_tick_count    = 4;    // 两个主刻度之间的次刻度数
    f64      minor_tick_length   = 3.0;
    f64      minor_tick_width    = 0.5;
    VisColor minor_tick_color    = {0.5f, 0.5f, 0.5f, 1.0f};

    // 网格线
    GridStyle grid_style       = GridStyle::None;
    VisColor  grid_color       = {0.8f, 0.8f, 0.8f, 1.0f};
    f64       grid_width       = 0.5;
    LineStyle grid_line_style  = LineStyle::Solid;
    VisColor  minor_grid_color = {0.9f, 0.9f, 0.9f, 1.0f};
    f64       minor_grid_width = 0.3;

    // 固定刻度值（TickMode::Fixed 时使用）
    std::vector<TickValue> fixed_ticks;

    // 自定义回调
    TickFormatter custom_formatter;
    TickGenerator custom_generator;

    // ---- 预设工厂 ----
    static AxisConfig x_linear(std::string_view label = {}) {
        AxisConfig a;
        a.label = std::string(label);
        a.position = AxisPosition::Bottom;
        a.scale = ScaleType::Linear;
        return a;
    }

    static AxisConfig y_linear(std::string_view label = {}) {
        AxisConfig a;
        a.label = std::string(label);
        a.position = AxisPosition::Left;
        a.scale = ScaleType::Linear;
        return a;
    }

    static AxisConfig x_log(std::string_view label = {}) {
        AxisConfig a;
        a.label = std::string(label);
        a.position = AxisPosition::Bottom;
        a.scale = ScaleType::Log10;
        a.tick_mode = TickMode::Log;
        return a;
    }

    static AxisConfig y_log(std::string_view label = {}) {
        AxisConfig a;
        a.label = std::string(label);
        a.position = AxisPosition::Left;
        a.scale = ScaleType::Log10;
        a.tick_mode = TickMode::Log;
        return a;
    }

    static AxisConfig with_grid(AxisConfig base) {
        base.grid_style = GridStyle::Major;
        return base;
    }

    static AxisConfig with_minor_ticks(AxisConfig base, i32 count = 4) {
        base.minor_ticks_visible = true;
        base.minor_tick_count = count;
        return base;
    }
};

// ---- 刻度自动生成器 ----
// 根据数据范围和缩放类型自动计算合适的刻度位置
class TickEngine {
public:
    // 为线性轴生成刻度
    static std::vector<TickValue> generate_linear(
        Range1D range, i32 max_ticks, i32 precision = -1);

    // 为对数轴生成刻度
    static std::vector<TickValue> generate_log(
        Range1D range, f64 base = 10.0, i32 max_ticks = 10);

    // 为对称对数轴生成刻度
    static std::vector<TickValue> generate_symlog(
        Range1D range, f64 threshold = 1.0, i32 max_ticks = 10);

    // 生成次刻度
    static std::vector<TickValue> generate_minor(
        const std::vector<TickValue>& major_ticks, i32 subdivisions);

    // 计算"漂亮"的刻度步长
    static f64 nice_step(f64 range, i32 max_ticks);

    // 计算"漂亮"的范围（向外扩展到整数刻度）
    static Range1D nice_range(Range1D data_range, i32 max_ticks);

    // 格式化刻度值
    static std::string format_tick(f64 value, TickFormat fmt, i32 precision = -1);
};

// ---- 坐标变换引擎 ----
// 负责数据坐标 <-> 像素坐标的双向映射
class CoordMapper {
public:
    CoordMapper() = default;
    CoordMapper(Range1D data_range, Range1D pixel_range,
                ScaleType scale = ScaleType::Linear, bool inverted = false);

    // 数据坐标 -> 像素坐标
    f64 to_pixel(f64 data_value) const;

    // 像素坐标 -> 数据坐标
    f64 to_data(f64 pixel_value) const;

    // 批量转换
    void to_pixel_batch(const f64* data_in, f64* pixel_out, size_t count) const;
    void to_data_batch(const f64* pixel_in, f64* data_out, size_t count) const;

    // 属性
    Range1D data_range()  const { return data_range_; }
    Range1D pixel_range() const { return pixel_range_; }
    ScaleType scale()     const { return scale_; }
    bool inverted()       const { return inverted_; }

    // 更新范围
    void set_data_range(Range1D range);
    void set_pixel_range(Range1D range);

private:
    Range1D   data_range_  = {0.0, 1.0};
    Range1D   pixel_range_ = {0.0, 100.0};
    ScaleType scale_       = ScaleType::Linear;
    bool      inverted_    = false;

    // 缓存的变换参数
    f64 scale_factor_ = 1.0;
    f64 offset_       = 0.0;

    void update_cache();
    f64 apply_scale(f64 v) const;
    f64 apply_inverse_scale(f64 v) const;
};

} // namespace hola::vis
