// hola/vis/chart.cpp - 图表对象实现
// HaLa 方向12 专题01：二维科学绘图
#include "hola/vis/chart.h"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <numeric>
#include <limits>

namespace hola::vis {

// ============================================================
// DataSeries
// ============================================================

DataSeries::DataSeries(std::string_view name) {
    style_.name = std::string(name);
}

void DataSeries::set_xy(std::vector<f64> x, std::vector<f64> y) {
    x_ = std::move(x);
    y_ = std::move(y);
    // 确保长度一致
    size_t n = std::min(x_.size(), y_.size());
    x_.resize(n);
    y_.resize(n);
}

void DataSeries::set_y(std::vector<f64> y) {
    y_ = std::move(y);
    x_.resize(y_.size());
    for (size_t i = 0; i < y_.size(); ++i) {
        x_[i] = static_cast<f64>(i);
    }
}

void DataSeries::set_error_y(std::vector<f64> err_low, std::vector<f64> err_high) {
    err_y_low_  = std::move(err_low);
    err_y_high_ = std::move(err_high);
}

void DataSeries::set_error_y_symmetric(std::vector<f64> err) {
    err_y_low_  = err;
    err_y_high_ = std::move(err);
}

void DataSeries::set_error_x(std::vector<f64> err_low, std::vector<f64> err_high) {
    err_x_low_  = std::move(err_low);
    err_x_high_ = std::move(err_high);
}

void DataSeries::set_size_data(std::vector<f64> sizes) {
    size_data_ = std::move(sizes);
}

void DataSeries::set_color_data(std::vector<f64> values) {
    color_data_ = std::move(values);
}

void DataSeries::set_grid_data(std::vector<f64> x_edges, std::vector<f64> y_edges,
                               std::vector<f64> z_values, i32 rows, i32 cols) {
    x_ = std::move(x_edges);
    y_ = std::move(y_edges);
    z_ = std::move(z_values);
    grid_rows_ = rows;
    grid_cols_ = cols;
}

void DataSeries::append(f64 x, f64 y) {
    x_.push_back(x);
    y_.push_back(y);
}

void DataSeries::append_y(f64 y) {
    x_.push_back(static_cast<f64>(y_.size()));
    y_.push_back(y);
}

Range1D DataSeries::x_range() const {
    if (x_.empty()) return {0.0, 1.0};
    auto [mn, mx] = std::minmax_element(x_.begin(), x_.end());
    return {*mn, *mx};
}

Range1D DataSeries::y_range() const {
    if (y_.empty()) return {0.0, 1.0};
    f64 mn = std::numeric_limits<f64>::max();
    f64 mx = std::numeric_limits<f64>::lowest();
    for (size_t i = 0; i < y_.size(); ++i) {
        f64 v = y_[i];
        if (std::isnan(v) || std::isinf(v)) continue;
        f64 lo = v, hi = v;
        if (i < err_y_low_.size())  lo -= err_y_low_[i];
        if (i < err_y_high_.size()) hi += err_y_high_[i];
        if (lo < mn) mn = lo;
        if (hi > mx) mx = hi;
    }
    if (mn > mx) return {0.0, 1.0};
    return {mn, mx};
}

Range1D DataSeries::z_range() const {
    if (z_.empty()) return {0.0, 1.0};
    f64 mn = std::numeric_limits<f64>::max();
    f64 mx = std::numeric_limits<f64>::lowest();
    for (f64 v : z_) {
        if (std::isnan(v) || std::isinf(v)) continue;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
    }
    if (mn > mx) return {0.0, 1.0};
    return {mn, mx};
}

DataSummary DataSeries::compute_x_summary() const {
    return DataSummaryCalculator::compute(x_.data(), x_.size());
}

DataSummary DataSeries::compute_y_summary() const {
    return DataSummaryCalculator::compute(y_.data(), y_.size());
}

// ============================================================
// Annotation 工厂方法
// ============================================================

Annotation Annotation::text_at(Point2D pos, std::string_view txt, f64 size) {
    Annotation a;
    a.type = Type::Text;
    a.position = pos;
    a.text = std::string(txt);
    a.font_size = size;
    return a;
}

Annotation Annotation::arrow_to(Point2D from, Point2D to, std::string_view txt) {
    Annotation a;
    a.type = Type::Arrow;
    a.position = from;
    a.end_position = to;
    a.text = std::string(txt);
    a.arrow_head = true;
    return a;
}

Annotation Annotation::hline(f64 y, VisColor color, LineStyle style) {
    Annotation a;
    a.type = Type::Line;
    a.position = {-1e18, y};
    a.end_position = {1e18, y};
    a.text_color = color;
    a.border_color = color;
    a.border_width = 1.0;
    (void)style; // 存储在 border 中
    return a;
}

Annotation Annotation::vline(f64 x, VisColor color, LineStyle style) {
    Annotation a;
    a.type = Type::Line;
    a.position = {x, -1e18};
    a.end_position = {x, 1e18};
    a.text_color = color;
    a.border_color = color;
    a.border_width = 1.0;
    (void)style;
    return a;
}

Annotation Annotation::rect_region(Point2D p1, Point2D p2, VisColor fill) {
    Annotation a;
    a.type = Type::Rect;
    a.position = p1;
    a.end_position = p2;
    a.bg_color = fill;
    a.border_width = 0.0;
    return a;
}

// ============================================================
// Chart
// ============================================================

Chart::Chart() {
    x_axis_ = AxisConfig::x_linear();
    y_axis_ = AxisConfig::y_linear();
    margins_ = {60.0, 20.0, 50.0, 70.0};
}

Chart::~Chart() = default;
Chart::Chart(Chart&&) noexcept = default;
Chart& Chart::operator=(Chart&&) noexcept = default;

// ---- 内部辅助 ----

VisColor Chart::next_color() {
    return cycler_.current_color();
}

// ---- 数据序列管理 ----

i32 Chart::add_series(DataSeries series) {
    i32 idx = static_cast<i32>(series_.size());
    series_.push_back(std::move(series));
    return idx;
}

i32 Chart::plot(std::vector<f64> x, std::vector<f64> y,
                std::string_view name, VisColor color) {
    auto style = cycler_.next_line_style(
        name.empty() ? "Series " + std::to_string(series_.size() + 1)
                     : std::string(name));
    if (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f) {
        style.line.color = color;
    }
    DataSeries ds;
    ds.set_xy(std::move(x), std::move(y));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::plot_y(std::vector<f64> y, std::string_view name, VisColor color) {
    std::vector<f64> x(y.size());
    for (size_t i = 0; i < y.size(); ++i) x[i] = static_cast<f64>(i);
    return plot(std::move(x), std::move(y), name, color);
}

i32 Chart::scatter(std::vector<f64> x, std::vector<f64> y,
                   std::string_view name, VisColor color) {
    auto style = cycler_.next_scatter_style(
        name.empty() ? "Series " + std::to_string(series_.size() + 1)
                     : std::string(name));
    if (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f) {
        style.marker.color = color;
    }
    DataSeries ds;
    ds.set_xy(std::move(x), std::move(y));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::bar(std::vector<f64> x, std::vector<f64> y,
               std::string_view name, VisColor color) {
    auto style = cycler_.next_bar_style(
        name.empty() ? "Series " + std::to_string(series_.size() + 1)
                     : std::string(name));
    if (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f) {
        style.fill.color = color;
    }
    DataSeries ds;
    ds.set_xy(std::move(x), std::move(y));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::area(std::vector<f64> x, std::vector<f64> y,
                std::string_view name, VisColor color) {
    std::string n = name.empty()
        ? "Series " + std::to_string(series_.size() + 1)
        : std::string(name);
    VisColor c = (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f)
        ? color : cycler_.current_color();
    auto style = SeriesStyle::area_default(n, c);
    if (color.a == 0.0f && color.r == 0.0f && color.g == 0.0f && color.b == 0.0f) {
        cycler_.next_line_style(n); // 推进颜色循环
    }
    DataSeries ds;
    ds.set_xy(std::move(x), std::move(y));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::step(std::vector<f64> x, std::vector<f64> y,
                std::string_view name, VisColor color) {
    std::string n = name.empty()
        ? "Series " + std::to_string(series_.size() + 1)
        : std::string(name);
    VisColor c = (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f)
        ? color : cycler_.current_color();
    auto style = SeriesStyle::step_default(n, c);
    if (color.a == 0.0f && color.r == 0.0f && color.g == 0.0f && color.b == 0.0f) {
        cycler_.next_line_style(n);
    }
    DataSeries ds;
    ds.set_xy(std::move(x), std::move(y));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::stem(std::vector<f64> x, std::vector<f64> y,
                std::string_view name, VisColor color) {
    std::string n = name.empty()
        ? "Series " + std::to_string(series_.size() + 1)
        : std::string(name);
    VisColor c = (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f)
        ? color : cycler_.current_color();
    auto style = SeriesStyle::stem_default(n, c);
    if (color.a == 0.0f && color.r == 0.0f && color.g == 0.0f && color.b == 0.0f) {
        cycler_.next_line_style(n);
    }
    DataSeries ds;
    ds.set_xy(std::move(x), std::move(y));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::errorbar(std::vector<f64> x, std::vector<f64> y,
                    std::vector<f64> err, std::string_view name,
                    VisColor color) {
    std::string n = name.empty()
        ? "Series " + std::to_string(series_.size() + 1)
        : std::string(name);
    VisColor c = (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f)
        ? color : cycler_.current_color();
    auto style = SeriesStyle::errorbar_default(n, c);
    if (color.a == 0.0f && color.r == 0.0f && color.g == 0.0f && color.b == 0.0f) {
        cycler_.next_line_style(n);
    }
    DataSeries ds;
    ds.set_xy(std::move(x), std::move(y));
    ds.set_error_y_symmetric(std::move(err));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::histogram(std::vector<f64> data, i32 bins,
                     std::string_view name, VisColor color) {
    if (data.empty() || bins <= 0) return -1;

    // 计算直方图
    auto [it_min, it_max] = std::minmax_element(data.begin(), data.end());
    f64 dmin = *it_min, dmax = *it_max;
    if (dmax <= dmin) { dmin -= 0.5; dmax += 0.5; }

    f64 bin_width = (dmax - dmin) / static_cast<f64>(bins);
    std::vector<f64> edges(bins + 1);
    std::vector<f64> counts(bins, 0.0);

    for (i32 i = 0; i <= bins; ++i) {
        edges[i] = dmin + static_cast<f64>(i) * bin_width;
    }

    for (f64 v : data) {
        i32 idx = static_cast<i32>((v - dmin) / bin_width);
        if (idx < 0) idx = 0;
        if (idx >= bins) idx = bins - 1;
        counts[idx] += 1.0;
    }

    // 柱状图的 x 是每个 bin 的中心
    std::vector<f64> x_centers(bins);
    for (i32 i = 0; i < bins; ++i) {
        x_centers[i] = edges[i] + bin_width * 0.5;
    }

    std::string n = name.empty()
        ? "Series " + std::to_string(series_.size() + 1)
        : std::string(name);
    VisColor c = (color.a > 0.0f || color.r > 0.0f || color.g > 0.0f || color.b > 0.0f)
        ? color : cycler_.current_color();
    auto style = SeriesStyle::histogram_default(n, c);
    if (color.a == 0.0f && color.r == 0.0f && color.g == 0.0f && color.b == 0.0f) {
        cycler_.next_line_style(n);
    }

    DataSeries ds;
    ds.set_xy(std::move(x_centers), std::move(counts));
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

i32 Chart::heatmap(std::vector<f64> x_edges, std::vector<f64> y_edges,
                   std::vector<f64> z, i32 rows, i32 cols,
                   std::string_view name) {
    std::string n = name.empty()
        ? "Heatmap " + std::to_string(series_.size() + 1)
        : std::string(name);
    auto style = SeriesStyle::heatmap_default(n);

    DataSeries ds;
    ds.set_grid_data(std::move(x_edges), std::move(y_edges),
                     std::move(z), rows, cols);
    ds.set_style(std::move(style));
    return add_series(std::move(ds));
}

DataSeries* Chart::series(i32 index) {
    if (index < 0 || index >= static_cast<i32>(series_.size())) return nullptr;
    return &series_[index];
}

const DataSeries* Chart::series(i32 index) const {
    if (index < 0 || index >= static_cast<i32>(series_.size())) return nullptr;
    return &series_[index];
}

DataSeries* Chart::series_by_name(std::string_view name) {
    for (auto& s : series_) {
        if (s.name() == name) return &s;
    }
    return nullptr;
}

i32 Chart::series_count() const {
    return static_cast<i32>(series_.size());
}

void Chart::remove_series(i32 index) {
    if (index >= 0 && index < static_cast<i32>(series_.size())) {
        series_.erase(series_.begin() + index);
    }
}

void Chart::clear_series() {
    series_.clear();
    cycler_.reset();
}

// ---- 坐标轴 ----

void Chart::enable_secondary_x(AxisConfig config) {
    config.position = AxisPosition::Top;
    secondary_x_ = std::move(config);
}

void Chart::enable_secondary_y(AxisConfig config) {
    config.position = AxisPosition::Right;
    secondary_y_ = std::move(config);
}

AxisConfig* Chart::secondary_x() {
    return secondary_x_.has_value() ? &secondary_x_.value() : nullptr;
}

AxisConfig* Chart::secondary_y() {
    return secondary_y_.has_value() ? &secondary_y_.value() : nullptr;
}

const AxisConfig* Chart::secondary_x() const {
    return secondary_x_.has_value() ? &secondary_x_.value() : nullptr;
}

const AxisConfig* Chart::secondary_y() const {
    return secondary_y_.has_value() ? &secondary_y_.value() : nullptr;
}

void Chart::set_xlim(f64 min, f64 max) {
    x_axis_.auto_range = false;
    x_axis_.range = Range1D{min, max};
}

void Chart::set_ylim(f64 min, f64 max) {
    y_axis_.auto_range = false;
    y_axis_.range = Range1D{min, max};
}

void Chart::auto_range() {
    x_axis_.auto_range = true;
    x_axis_.range.reset();
    y_axis_.auto_range = true;
    y_axis_.range.reset();
}

// ---- 标题与标签 ----

void Chart::set_title(std::string_view title) {
    title_.text = std::string(title);
    title_.visible = !title.empty();
}

void Chart::set_xlabel(std::string_view label) {
    x_axis_.label = std::string(label);
}

void Chart::set_ylabel(std::string_view label) {
    y_axis_.label = std::string(label);
}

// ---- 注释 ----

i32 Chart::add_annotation(Annotation ann) {
    i32 idx = static_cast<i32>(annotations_.size());
    annotations_.push_back(std::move(ann));
    return idx;
}

Annotation* Chart::annotation(i32 index) {
    if (index < 0 || index >= static_cast<i32>(annotations_.size())) return nullptr;
    return &annotations_[index];
}

const Annotation* Chart::annotation(i32 index) const {
    if (index < 0 || index >= static_cast<i32>(annotations_.size())) return nullptr;
    return &annotations_[index];
}

i32 Chart::annotation_count() const {
    return static_cast<i32>(annotations_.size());
}

void Chart::remove_annotation(i32 index) {
    if (index >= 0 && index < static_cast<i32>(annotations_.size())) {
        annotations_.erase(annotations_.begin() + index);
    }
}

void Chart::clear_annotations() {
    annotations_.clear();
}

// ---- 布局 ----

void Chart::set_size(i32 w, i32 h) {
    width_  = w;
    height_ = h;
}

void Chart::set_dpi(i32 dpi) {
    dpi_ = dpi;
}

void Chart::set_grid(GridStyle style) {
    x_axis_.grid_style = style;
    y_axis_.grid_style = style;
}

void Chart::set_grid_x(GridStyle style) {
    x_axis_.grid_style = style;
}

void Chart::set_grid_y(GridStyle style) {
    y_axis_.grid_style = style;
}

void Chart::set_coord_system(CoordSystem cs) {
    coord_system_ = cs;
}

// ---- 数据范围计算 ----

Range1D Chart::compute_data_x_range() const {
    if (series_.empty()) return {0.0, 1.0};
    Range1D range = {std::numeric_limits<f64>::max(),
                     std::numeric_limits<f64>::lowest()};
    for (auto& s : series_) {
        if (!s.visible() || s.empty()) continue;
        Range1D sr = s.x_range();
        range = range.united(sr);
    }
    if (range.min > range.max) return {0.0, 1.0};
    return range;
}

Range1D Chart::compute_data_y_range() const {
    if (series_.empty()) return {0.0, 1.0};
    Range1D range = {std::numeric_limits<f64>::max(),
                     std::numeric_limits<f64>::lowest()};
    for (auto& s : series_) {
        if (!s.visible() || s.empty()) continue;
        Range1D sr = s.y_range();
        range = range.united(sr);
    }
    if (range.min > range.max) return {0.0, 1.0};
    return range;
}

Rect2D Chart::compute_plot_area() const {
    return margins_.apply(Rect2D{0.0, 0.0,
                                 static_cast<f64>(width_),
                                 static_cast<f64>(height_)});
}

CoordMapper Chart::compute_x_mapper() const {
    Range1D data_range;
    if (x_axis_.range.has_value()) {
        data_range = x_axis_.range.value();
    } else {
        data_range = compute_data_x_range();
        // 应用自动边距
        f64 pad = data_range.length() * x_axis_.auto_padding;
        if (pad < 1e-15) pad = 0.5;
        data_range = data_range.expanded(pad);
        // 对齐到漂亮的刻度
        data_range = TickEngine::nice_range(data_range, x_axis_.tick_count_hint);
    }
    Rect2D plot = compute_plot_area();
    return CoordMapper(data_range, {plot.left(), plot.right()},
                       x_axis_.scale, x_axis_.inverted);
}

CoordMapper Chart::compute_y_mapper() const {
    Range1D data_range;
    if (y_axis_.range.has_value()) {
        data_range = y_axis_.range.value();
    } else {
        data_range = compute_data_y_range();
        f64 pad = data_range.length() * y_axis_.auto_padding;
        if (pad < 1e-15) pad = 0.5;
        data_range = data_range.expanded(pad);
        data_range = TickEngine::nice_range(data_range, y_axis_.tick_count_hint);
    }
    Rect2D plot = compute_plot_area();
    // Y 轴：像素坐标从上到下，数据从下到上，所以反转
    return CoordMapper(data_range, {plot.bottom(), plot.top()},
                       y_axis_.scale, !y_axis_.inverted);
}

// ---- 数据查询 ----

Chart::HitResult Chart::hit_test(Point2D pixel_pos, f64 tolerance) const {
    HitResult best;
    CoordMapper xm = compute_x_mapper();
    CoordMapper ym = compute_y_mapper();

    for (i32 si = 0; si < static_cast<i32>(series_.size()); ++si) {
        auto& s = series_[si];
        if (!s.visible() || s.empty()) continue;

        auto& xd = s.x_data();
        auto& yd = s.y_data();
        for (i32 pi = 0; pi < static_cast<i32>(xd.size()); ++pi) {
            f64 px = xm.to_pixel(xd[pi]);
            f64 py = ym.to_pixel(yd[pi]);
            f64 dx = pixel_pos.x - px;
            f64 dy = pixel_pos.y - py;
            f64 dist = std::sqrt(dx * dx + dy * dy);
            if (dist < best.distance && dist <= tolerance) {
                best.series_index = si;
                best.point_index  = pi;
                best.distance     = dist;
                best.data_point   = {xd[pi], yd[pi]};
            }
        }
    }
    return best;
}

// ---- 结果说明卡 ----

void Chart::populate_result_card() {
    result_card_.update_timestamp();

    if (result_card_.title.empty()) {
        result_card_.title = title_.text;
    }

    // 填充序列摘要
    for (auto& s : series_) {
        if (s.empty()) continue;
        result_card_.series_summaries[s.name() + "_x"] = s.compute_x_summary();
        result_card_.series_summaries[s.name() + "_y"] = s.compute_y_summary();
    }

    // 渲染指标
    result_card_.render_metrics.frame_width  = width_;
    result_card_.render_metrics.frame_height = height_;

    // 参数快照
    result_card_.set_parameter("width", std::to_string(width_));
    result_card_.set_parameter("height", std::to_string(height_));
    result_card_.set_parameter("dpi", std::to_string(dpi_));
    result_card_.set_parameter("series_count", std::to_string(series_.size()));
}

} // namespace hola::vis
