// hola/vis/chart_renderer.cpp - 图表渲染引擎
// HaLa 方向12 专题01：二维科学绘图
// 将 Chart 对象渲染到 FrameBuffer 的完整实现
#include "hola/vis/chart_renderer.h"

#include <chrono>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <sstream>
#include <iomanip>
#include <cstdio>

namespace hola::vis {

// ============================================================
// 构造 / 析构
// ============================================================

ChartRenderer::ChartRenderer()  = default;
ChartRenderer::~ChartRenderer() = default;

// ============================================================
// render() 主入口
// ============================================================

VisStatus ChartRenderer::render(const Chart& chart, FrameBuffer& fb,
                                const RenderOptions& opts)
{
    using clock = std::chrono::steady_clock;
    auto t0 = clock::now();

    // 1. 调整帧缓冲区尺寸
    fb.resize(chart.width(), chart.height());

    // 2. 背景
    if (opts.draw_background) {
        render_background(chart, fb);
    }

    // 3. 坐标映射器
    CoordMapper xm = chart.compute_x_mapper();
    CoordMapper ym = chart.compute_y_mapper();

    // 4. 绘图区域裁剪
    Rect2D plot_area = chart.compute_plot_area();
    fb.set_clip(static_cast<i32>(plot_area.x),
                static_cast<i32>(plot_area.y),
                static_cast<i32>(plot_area.width),
                static_cast<i32>(plot_area.height));

    // 5. 网格
    if (opts.draw_grid) {
        render_grid(chart, fb, xm, ym);
    }

    // 6. 数据序列
    render_series(chart, fb, xm, ym, opts);

    // 7. 注释（在裁剪区域内绘制数据坐标注释）
    if (opts.draw_annotations) {
        render_annotations(chart, fb, xm, ym);
    }

    // 8. 清除裁剪
    fb.clear_clip();

    // 9. 坐标轴
    if (opts.draw_axes) {
        render_axes(chart, fb, xm, ym);
    }

    // 10. 刻度
    if (opts.draw_ticks) {
        render_ticks(chart, fb, xm, ym);
    }

    // 11. 轴标签
    if (opts.draw_labels) {
        render_axis_labels(chart, fb);
    }

    // 12. 标题
    if (opts.draw_title) {
        render_title(chart, fb);
    }

    // 13. 图例
    if (opts.draw_legend) {
        render_legend(chart, fb);
    }

    // 14. 性能指标
    auto t1 = clock::now();
    f64 elapsed_ms = std::chrono::duration<f64, std::milli>(t1 - t0).count();
    metrics_.total_time_ms  = elapsed_ms;
    metrics_.render_time_ms = elapsed_ms;
    metrics_.frame_width    = chart.width();
    metrics_.frame_height   = chart.height();
    metrics_.memory_bytes   = static_cast<i64>(fb.byte_size());
    metrics_.backend_name   = "CPU-SoftRaster";
    metrics_.gpu_accelerated = false;

    return VisStatus::success();
}

// ============================================================
// render_to_buffer
// ============================================================

VisResult<FrameBuffer> ChartRenderer::render_to_buffer(
    const Chart& chart, const RenderOptions& opts)
{
    FrameBuffer fb(chart.width(), chart.height());
    VisStatus st = render(chart, fb, opts);
    if (st.failed()) return st;
    return fb;
}

// ============================================================
// render_background
// ============================================================

void ChartRenderer::render_background(const Chart& chart, FrameBuffer& fb)
{
    const auto& bg = chart.background();

    // 填充整个画布背景
    fb.clear(bg.figure_bg);

    // 填充绘图区域背景
    Rect2D pa = chart.compute_plot_area();
    i32 px = static_cast<i32>(pa.x);
    i32 py = static_cast<i32>(pa.y);
    i32 pw = static_cast<i32>(pa.width);
    i32 ph = static_cast<i32>(pa.height);

    fb.fill_rect(px, py, pw, ph, bg.plot_bg);

    // 绘图区域边框
    if (bg.border_width > 0.0) {
        fb.draw_rect(px, py, pw, ph, bg.border_color, bg.border_width);
    }
}

// ============================================================
// render_grid
// ============================================================

void ChartRenderer::render_grid(const Chart& chart, FrameBuffer& fb,
                                const CoordMapper& xm, const CoordMapper& ym)
{
    Rect2D pa = chart.compute_plot_area();
    const auto& xa = chart.x_axis();
    const auto& ya = chart.y_axis();

    // X 轴网格（垂直线）
    if (xa.grid_style == GridStyle::Major || xa.grid_style == GridStyle::Both) {
        auto ticks = TickEngine::generate_linear(xm.data_range(), xa.tick_count_hint);
        for (const auto& tk : ticks) {
            if (tk.is_minor) continue;
            f64 ppx = xm.to_pixel(tk.position);
            i32 ix = static_cast<i32>(std::round(ppx));
            fb.draw_vline(ix,
                          static_cast<i32>(pa.top()),
                          static_cast<i32>(pa.bottom()),
                          xa.grid_color);
        }
    }

    // Y 轴网格（水平线）
    if (ya.grid_style == GridStyle::Major || ya.grid_style == GridStyle::Both) {
        auto ticks = TickEngine::generate_linear(ym.data_range(), ya.tick_count_hint);
        for (const auto& tk : ticks) {
            if (tk.is_minor) continue;
            f64 ppy = ym.to_pixel(tk.position);
            i32 iy = static_cast<i32>(std::round(ppy));
            fb.draw_hline(static_cast<i32>(pa.left()),
                          static_cast<i32>(pa.right()),
                          iy, ya.grid_color);
        }
    }

    // 次网格线 X
    if (xa.grid_style == GridStyle::Minor || xa.grid_style == GridStyle::Both) {
        auto major = TickEngine::generate_linear(xm.data_range(), xa.tick_count_hint);
        auto minor = TickEngine::generate_minor(major, xa.minor_tick_count);
        for (const auto& tk : minor) {
            f64 ppx = xm.to_pixel(tk.position);
            i32 ix = static_cast<i32>(std::round(ppx));
            fb.draw_vline(ix,
                          static_cast<i32>(pa.top()),
                          static_cast<i32>(pa.bottom()),
                          xa.minor_grid_color);
        }
    }

    // 次网格线 Y
    if (ya.grid_style == GridStyle::Minor || ya.grid_style == GridStyle::Both) {
        auto major = TickEngine::generate_linear(ym.data_range(), ya.tick_count_hint);
        auto minor = TickEngine::generate_minor(major, ya.minor_tick_count);
        for (const auto& tk : minor) {
            f64 ppy = ym.to_pixel(tk.position);
            i32 iy = static_cast<i32>(std::round(ppy));
            fb.draw_hline(static_cast<i32>(pa.left()),
                          static_cast<i32>(pa.right()),
                          iy, ya.minor_grid_color);
        }
    }
}

// ============================================================
// render_axes
// ============================================================

void ChartRenderer::render_axes(const Chart& chart, FrameBuffer& fb,
                                const CoordMapper& /*xm*/, const CoordMapper& /*ym*/)
{
    Rect2D pa = chart.compute_plot_area();
    const auto& xa = chart.x_axis();
    const auto& ya = chart.y_axis();

    i32 l = static_cast<i32>(pa.left());
    i32 r = static_cast<i32>(pa.right());
    i32 t = static_cast<i32>(pa.top());
    i32 b = static_cast<i32>(pa.bottom());

    if (xa.visible) {
        fb.draw_hline(l, r, b, xa.axis_color);
        fb.draw_hline(l, r, t, xa.axis_color);
    }

    if (ya.visible) {
        fb.draw_vline(l, t, b, ya.axis_color);
        fb.draw_vline(r, t, b, ya.axis_color);
    }
}


// ============================================================
// render_ticks
// ============================================================

void ChartRenderer::render_ticks(const Chart& chart, FrameBuffer& fb,
                                 const CoordMapper& xm, const CoordMapper& ym)
{
    Rect2D pa = chart.compute_plot_area();
    const auto& xa = chart.x_axis();
    const auto& ya = chart.y_axis();

    i32 b = static_cast<i32>(pa.bottom());
    i32 t = static_cast<i32>(pa.top());
    i32 l = static_cast<i32>(pa.left());
    i32 r = static_cast<i32>(pa.right());

    // ---- X 轴刻度 ----
    if (xa.visible) {
        auto ticks = TickEngine::generate_linear(xm.data_range(), xa.tick_count_hint,
                                                  xa.tick_label_precision);
        i32 tick_len = static_cast<i32>(xa.tick_length);

        for (const auto& tk : ticks) {
            if (tk.is_minor) continue;
            f64 px = xm.to_pixel(tk.position);
            i32 ix = static_cast<i32>(std::round(px));

            switch (xa.tick_direction) {
                case TickDirection::Outside:
                    fb.draw_vline(ix, b, b + tick_len, xa.tick_color);
                    break;
                case TickDirection::Inside:
                    fb.draw_vline(ix, b - tick_len, b, xa.tick_color);
                    break;
                case TickDirection::Both:
                    fb.draw_vline(ix, b - tick_len, b + tick_len, xa.tick_color);
                    break;
            }

            if (xa.tick_labels_visible) {
                std::string label = tk.label.empty()
                    ? TickEngine::format_tick(tk.position, xa.tick_format, xa.tick_label_precision)
                    : tk.label;
                f64 label_y = b + tick_len + xa.tick_label_padding + xa.tick_label_size;
                text_renderer_.draw_text(fb, px, label_y, label,
                                         xa.tick_label_color, xa.tick_label_size,
                                         TextHAlign::Center, TextVAlign::Top);
            }
        }

        // X 轴次刻度
        if (xa.minor_ticks_visible) {
            auto minor = TickEngine::generate_minor(ticks, xa.minor_tick_count);
            i32 minor_len = static_cast<i32>(xa.minor_tick_length);
            for (const auto& mk : minor) {
                f64 px = xm.to_pixel(mk.position);
                i32 ix = static_cast<i32>(std::round(px));
                switch (xa.tick_direction) {
                    case TickDirection::Outside:
                        fb.draw_vline(ix, b, b + minor_len, xa.minor_tick_color);
                        break;
                    case TickDirection::Inside:
                        fb.draw_vline(ix, b - minor_len, b, xa.minor_tick_color);
                        break;
                    case TickDirection::Both:
                        fb.draw_vline(ix, b - minor_len, b + minor_len, xa.minor_tick_color);
                        break;
                }
            }
        }
    }

    // ---- Y 轴刻度 ----
    if (ya.visible) {
        auto ticks = TickEngine::generate_linear(ym.data_range(), ya.tick_count_hint,
                                                  ya.tick_label_precision);
        i32 tick_len = static_cast<i32>(ya.tick_length);

        for (const auto& tk : ticks) {
            if (tk.is_minor) continue;
            f64 py = ym.to_pixel(tk.position);
            i32 iy = static_cast<i32>(std::round(py));

            switch (ya.tick_direction) {
                case TickDirection::Outside:
                    fb.draw_hline(l - tick_len, l, iy, ya.tick_color);
                    break;
                case TickDirection::Inside:
                    fb.draw_hline(l, l + tick_len, iy, ya.tick_color);
                    break;
                case TickDirection::Both:
                    fb.draw_hline(l - tick_len, l + tick_len, iy, ya.tick_color);
                    break;
            }

            if (ya.tick_labels_visible) {
                std::string label = tk.label.empty()
                    ? TickEngine::format_tick(tk.position, ya.tick_format, ya.tick_label_precision)
                    : tk.label;
                f64 label_x = l - tick_len - ya.tick_label_padding;
                text_renderer_.draw_text(fb, label_x, py, label,
                                         ya.tick_label_color, ya.tick_label_size,
                                         TextHAlign::Right, TextVAlign::Middle);
            }
        }

        // Y 轴次刻度
        if (ya.minor_ticks_visible) {
            auto minor = TickEngine::generate_minor(ticks, ya.minor_tick_count);
            i32 minor_len = static_cast<i32>(ya.minor_tick_length);
            for (const auto& mk : minor) {
                f64 py = ym.to_pixel(mk.position);
                i32 iy = static_cast<i32>(std::round(py));
                switch (ya.tick_direction) {
                    case TickDirection::Outside:
                        fb.draw_hline(l - minor_len, l, iy, ya.minor_tick_color);
                        break;
                    case TickDirection::Inside:
                        fb.draw_hline(l, l + minor_len, iy, ya.minor_tick_color);
                        break;
                    case TickDirection::Both:
                        fb.draw_hline(l - minor_len, l + minor_len, iy, ya.minor_tick_color);
                        break;
                }
            }
        }
    }
}

// ============================================================
// render_axis_labels
// ============================================================

void ChartRenderer::render_axis_labels(const Chart& chart, FrameBuffer& fb)
{
    Rect2D pa = chart.compute_plot_area();
    const auto& xa = chart.x_axis();
    const auto& ya = chart.y_axis();

    // X 轴标签：绘图区域底部居中
    if (!xa.label.empty()) {
        f64 cx = pa.x + pa.width * 0.5;
        f64 cy = pa.bottom() + xa.tick_length + xa.tick_label_size
                 + xa.tick_label_padding + xa.label_padding + xa.label_size;
        text_renderer_.draw_text(fb, cx, cy, xa.label,
                                 xa.label_color, xa.label_size,
                                 TextHAlign::Center, TextVAlign::Top);
    }

    // Y 轴标签：绘图区域左侧居中，旋转 90 度
    if (!ya.label.empty()) {
        f64 cx = pa.x - ya.tick_length - ya.tick_label_padding
                 - 40.0 - ya.label_padding;
        f64 cy = pa.y + pa.height * 0.5;
        text_renderer_.draw_text_rotated(fb, cx, cy, ya.label,
                                         ya.label_color, ya.label_size, -90.0);
    }
}

// ============================================================
// render_title
// ============================================================

void ChartRenderer::render_title(const Chart& chart, FrameBuffer& fb)
{
    const auto& tc = chart.title_config();
    if (!tc.visible || tc.text.empty()) return;

    Rect2D pa = chart.compute_plot_area();
    f64 cx = pa.x + pa.width * 0.5;
    f64 cy = pa.y - tc.padding;

    TextHAlign ha = tc.h_align;
    f64 tx = cx;
    if (ha == TextHAlign::Left)  tx = pa.x;
    if (ha == TextHAlign::Right) tx = pa.right();

    text_renderer_.draw_text(fb, tx, cy, tc.text,
                             tc.color, tc.font_size,
                             ha, TextVAlign::Bottom);
}


// ============================================================
// render_series  (dispatcher)
// ============================================================

void ChartRenderer::render_series(const Chart& chart, FrameBuffer& fb,
                                  const CoordMapper& xm, const CoordMapper& ym,
                                  const RenderOptions& opts)
{
    for (i32 i = 0; i < chart.series_count(); ++i) {
        const DataSeries* ds = chart.series(i);
        if (!ds || !ds->visible() || ds->empty()) continue;

        switch (ds->style().plot_type) {
            case PlotType::Line:
                render_line_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::Scatter:
            case PlotType::Bubble:
                render_scatter_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::Bar:
                render_bar_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::Area:
                render_area_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::Step:
                render_step_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::Stem:
                render_stem_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::ErrorBar:
                render_errorbar_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::Histogram:
                render_histogram_series(*ds, fb, xm, ym, opts);
                break;
            case PlotType::Heatmap:
                render_heatmap_series(*ds, fb, xm, ym, opts);
                break;
            default:
                render_line_series(*ds, fb, xm, ym, opts);
                break;
        }

        metrics_.primitives_count += static_cast<i64>(ds->point_count());
    }
}

// ============================================================
// render_line_series
// ============================================================

void ChartRenderer::render_line_series(const DataSeries& ds, FrameBuffer& fb,
                                       const CoordMapper& xm, const CoordMapper& ym,
                                       const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& line  = style.line;
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();

    if (n < 2) {
        if (n == 1 && style.marker.shape != MarkerShape::None) {
            f64 px = xm.to_pixel(xd[0]);
            f64 py = ym.to_pixel(yd[0]);
            draw_marker(fb, px, py, style.marker, opts.marker_scale);
        }
        return;
    }

    f64 lw = line.width * opts.line_width_scale;
    bool use_dash = (line.style != LineStyle::Solid && line.style != LineStyle::None
                     && !line.dash_pattern.empty());

    for (size_t i = 0; i + 1 < n; ++i) {
        f64 x0 = xm.to_pixel(xd[i]);
        f64 y0 = ym.to_pixel(yd[i]);
        f64 x1 = xm.to_pixel(xd[i + 1]);
        f64 y1 = ym.to_pixel(yd[i + 1]);

        if (line.style == LineStyle::None) continue;

        if (use_dash) {
            draw_dashed_line(fb, x0, y0, x1, y1, line, opts.line_width_scale);
        } else if (opts.antialias) {
            fb.draw_line_aa(x0, y0, x1, y1, line.color, lw);
        } else {
            fb.draw_line(static_cast<i32>(std::round(x0)),
                         static_cast<i32>(std::round(y0)),
                         static_cast<i32>(std::round(x1)),
                         static_cast<i32>(std::round(y1)),
                         line.color, lw);
        }
    }

    if (style.marker.shape != MarkerShape::None) {
        for (size_t i = 0; i < n; ++i) {
            f64 px = xm.to_pixel(xd[i]);
            f64 py = ym.to_pixel(yd[i]);
            draw_marker(fb, px, py, style.marker, opts.marker_scale);
        }
    }
}

// ============================================================
// render_scatter_series
// ============================================================

void ChartRenderer::render_scatter_series(const DataSeries& ds, FrameBuffer& fb,
                                          const CoordMapper& xm, const CoordMapper& ym,
                                          const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();

    bool bubble = style.size_by_data && !ds.size_data().empty();
    const auto& sizes = ds.size_data();

    f64 smin = 0.0, smax = 1.0;
    if (bubble && !sizes.empty()) {
        smin = *std::min_element(sizes.begin(), sizes.end());
        smax = *std::max_element(sizes.begin(), sizes.end());
    }

    for (size_t i = 0; i < n; ++i) {
        f64 px = xm.to_pixel(xd[i]);
        f64 py = ym.to_pixel(yd[i]);

        MarkerSpec spec = style.marker;
        if (bubble && i < sizes.size()) {
            f64 t = (smax > smin) ? (sizes[i] - smin) / (smax - smin) : 0.5;
            spec.size = style.min_marker_size + t * (style.max_marker_size - style.min_marker_size);
        }

        draw_marker(fb, px, py, spec, opts.marker_scale);
    }
}


// ============================================================
// render_bar_series
// ============================================================

void ChartRenderer::render_bar_series(const DataSeries& ds, FrameBuffer& fb,
                                      const CoordMapper& xm, const CoordMapper& ym,
                                      const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();
    if (n == 0) return;

    f64 data_width = 1.0;
    if (n > 1) {
        data_width = std::abs(xd[1] - xd[0]);
        for (size_t i = 1; i + 1 < n; ++i) {
            f64 d = std::abs(xd[i + 1] - xd[i]);
            if (d > 0.0 && d < data_width) data_width = d;
        }
    }

    f64 bar_w_data = data_width * style.bar_width;
    f64 zero_py = ym.to_pixel(0.0);

    VisColor fill_color = style.fill.color.with_alpha(
        style.fill.color.a * style.fill.opacity);
    VisColor border_color = style.line.color;

    for (size_t i = 0; i < n; ++i) {
        f64 cx = xm.to_pixel(xd[i] + style.bar_offset * data_width);
        f64 half_w = std::abs(xm.to_pixel(xd[i] + bar_w_data * 0.5)
                              - xm.to_pixel(xd[i] - bar_w_data * 0.5)) * 0.5;
        f64 top_py = ym.to_pixel(yd[i]);

        f64 rect_x = cx - half_w;
        f64 rect_y = std::min(top_py, zero_py);
        f64 rect_h = std::abs(top_py - zero_py);
        f64 rect_w = half_w * 2.0;

        i32 rx = static_cast<i32>(std::round(rect_x));
        i32 ry = static_cast<i32>(std::round(rect_y));
        i32 rw = std::max(1, static_cast<i32>(std::round(rect_w)));
        i32 rh = std::max(1, static_cast<i32>(std::round(rect_h)));

        if (style.fill.mode != FillMode::None) {
            fb.fill_rect(rx, ry, rw, rh, fill_color);
        }

        if (style.line.style != LineStyle::None && style.line.width > 0.0) {
            fb.draw_rect(rx, ry, rw, rh, border_color,
                         style.line.width * opts.line_width_scale);
        }
    }
}

// ============================================================
// render_area_series
// ============================================================

void ChartRenderer::render_area_series(const DataSeries& ds, FrameBuffer& fb,
                                       const CoordMapper& xm, const CoordMapper& ym,
                                       const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();
    if (n < 2) return;

    f64 zero_py = ym.to_pixel(0.0);
    VisColor fill_color = style.fill.color.with_alpha(
        style.fill.color.a * style.fill.opacity);

    // 逐段填充梯形，分解为两个三角形
    for (size_t i = 0; i + 1 < n; ++i) {
        f64 x0 = xm.to_pixel(xd[i]);
        f64 y0 = ym.to_pixel(yd[i]);
        f64 x1 = xm.to_pixel(xd[i + 1]);
        f64 y1 = ym.to_pixel(yd[i + 1]);

        Point2D p0 = {x0, y0};
        Point2D p1 = {x1, y1};
        Point2D p2 = {x1, zero_py};
        Point2D p3 = {x0, zero_py};

        fb.fill_triangle(p0, p1, p2, fill_color);
        fb.fill_triangle(p0, p2, p3, fill_color);
    }

    // 顶部折线
    f64 lw = style.line.width * opts.line_width_scale;
    if (style.line.style != LineStyle::None) {
        for (size_t i = 0; i + 1 < n; ++i) {
            f64 x0 = xm.to_pixel(xd[i]);
            f64 y0 = ym.to_pixel(yd[i]);
            f64 x1 = xm.to_pixel(xd[i + 1]);
            f64 y1 = ym.to_pixel(yd[i + 1]);
            if (opts.antialias) {
                fb.draw_line_aa(x0, y0, x1, y1, style.line.color, lw);
            } else {
                fb.draw_line(static_cast<i32>(std::round(x0)),
                             static_cast<i32>(std::round(y0)),
                             static_cast<i32>(std::round(x1)),
                             static_cast<i32>(std::round(y1)),
                             style.line.color, lw);
            }
        }
    }
}

// ============================================================
// render_step_series
// ============================================================

void ChartRenderer::render_step_series(const DataSeries& ds, FrameBuffer& fb,
                                       const CoordMapper& xm, const CoordMapper& ym,
                                       const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();
    if (n < 2) return;

    f64 lw = style.line.width * opts.line_width_scale;
    VisColor lc = style.line.color;

    // 阶梯线：先水平再垂直
    for (size_t i = 0; i + 1 < n; ++i) {
        f64 x0 = xm.to_pixel(xd[i]);
        f64 y0 = ym.to_pixel(yd[i]);
        f64 x1 = xm.to_pixel(xd[i + 1]);
        f64 y1 = ym.to_pixel(yd[i + 1]);

        if (opts.antialias) {
            fb.draw_line_aa(x0, y0, x1, y0, lc, lw);
            fb.draw_line_aa(x1, y0, x1, y1, lc, lw);
        } else {
            fb.draw_line(static_cast<i32>(std::round(x0)),
                         static_cast<i32>(std::round(y0)),
                         static_cast<i32>(std::round(x1)),
                         static_cast<i32>(std::round(y0)),
                         lc, lw);
            fb.draw_line(static_cast<i32>(std::round(x1)),
                         static_cast<i32>(std::round(y0)),
                         static_cast<i32>(std::round(x1)),
                         static_cast<i32>(std::round(y1)),
                         lc, lw);
        }
    }

    if (style.marker.shape != MarkerShape::None) {
        for (size_t i = 0; i < n; ++i) {
            f64 px = xm.to_pixel(xd[i]);
            f64 py = ym.to_pixel(yd[i]);
            draw_marker(fb, px, py, style.marker, opts.marker_scale);
        }
    }
}

// ============================================================
// render_stem_series
// ============================================================

void ChartRenderer::render_stem_series(const DataSeries& ds, FrameBuffer& fb,
                                       const CoordMapper& xm, const CoordMapper& ym,
                                       const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();

    f64 zero_py = ym.to_pixel(0.0);
    f64 lw = style.line.width * opts.line_width_scale;
    VisColor lc = style.line.color;

    for (size_t i = 0; i < n; ++i) {
        f64 px = xm.to_pixel(xd[i]);
        f64 py = ym.to_pixel(yd[i]);

        if (style.line.style != LineStyle::None) {
            if (opts.antialias) {
                fb.draw_line_aa(px, zero_py, px, py, lc, lw);
            } else {
                fb.draw_line(static_cast<i32>(std::round(px)),
                             static_cast<i32>(std::round(zero_py)),
                             static_cast<i32>(std::round(px)),
                             static_cast<i32>(std::round(py)),
                             lc, lw);
            }
        }

        if (style.marker.shape != MarkerShape::None) {
            draw_marker(fb, px, py, style.marker, opts.marker_scale);
        }
    }
}


// ============================================================
// render_errorbar_series
// ============================================================

void ChartRenderer::render_errorbar_series(const DataSeries& ds, FrameBuffer& fb,
                                           const CoordMapper& xm, const CoordMapper& ym,
                                           const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& eb    = style.error_bar;
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();

    const auto& elo = ds.error_y_low();
    const auto& ehi = ds.error_y_high();
    bool has_err = ds.has_errors() && elo.size() == n && ehi.size() == n;

    f64 lw = eb.line_width * opts.line_width_scale;
    f64 cap_half = eb.cap_width * opts.marker_scale * 0.5;

    for (size_t i = 0; i < n; ++i) {
        f64 px = xm.to_pixel(xd[i]);
        f64 py = ym.to_pixel(yd[i]);

        if (has_err && eb.visible) {
            f64 py_lo = ym.to_pixel(yd[i] - elo[i]);
            f64 py_hi = ym.to_pixel(yd[i] + ehi[i]);

            // vertical error line
            if (opts.antialias) {
                fb.draw_line_aa(px, py_lo, px, py_hi, eb.color, lw);
            } else {
                fb.draw_line(static_cast<i32>(std::round(px)),
                             static_cast<i32>(std::round(py_lo)),
                             static_cast<i32>(std::round(px)),
                             static_cast<i32>(std::round(py_hi)),
                             eb.color, lw);
            }

            // top cap
            if (opts.antialias) {
                fb.draw_line_aa(px - cap_half, py_hi, px + cap_half, py_hi, eb.color, lw);
            } else {
                fb.draw_line(static_cast<i32>(std::round(px - cap_half)),
                             static_cast<i32>(std::round(py_hi)),
                             static_cast<i32>(std::round(px + cap_half)),
                             static_cast<i32>(std::round(py_hi)),
                             eb.color, lw);
            }

            // bottom cap
            if (opts.antialias) {
                fb.draw_line_aa(px - cap_half, py_lo, px + cap_half, py_lo, eb.color, lw);
            } else {
                fb.draw_line(static_cast<i32>(std::round(px - cap_half)),
                             static_cast<i32>(std::round(py_lo)),
                             static_cast<i32>(std::round(px + cap_half)),
                             static_cast<i32>(std::round(py_lo)),
                             eb.color, lw);
            }
        }

        if (style.marker.shape != MarkerShape::None) {
            draw_marker(fb, px, py, style.marker, opts.marker_scale);
        }
    }
}

// ============================================================
// render_histogram_series
// ============================================================

void ChartRenderer::render_histogram_series(const DataSeries& ds, FrameBuffer& fb,
                                            const CoordMapper& xm, const CoordMapper& ym,
                                            const RenderOptions& opts)
{
    const auto& style = ds.style();
    const auto& xd    = ds.x_data();
    const auto& yd    = ds.y_data();
    size_t n = ds.point_count();
    if (n == 0) return;

    f64 zero_py = ym.to_pixel(0.0);

    VisColor fill_color = style.fill.color.with_alpha(
        style.fill.color.a * style.fill.opacity);
    VisColor border_color = style.line.color;

    for (size_t i = 0; i < n; ++i) {
        f64 bin_left, bin_right;
        if (i == 0 && n > 1) {
            f64 half = (xd[1] - xd[0]) * 0.5;
            bin_left  = xd[0] - half;
            bin_right = xd[0] + half;
        } else if (i == n - 1 && n > 1) {
            f64 half = (xd[n - 1] - xd[n - 2]) * 0.5;
            bin_left  = xd[n - 1] - half;
            bin_right = xd[n - 1] + half;
        } else if (n > 1) {
            f64 half_l = (xd[i] - xd[i - 1]) * 0.5;
            f64 half_r = (xd[i + 1] - xd[i]) * 0.5;
            bin_left  = xd[i] - half_l;
            bin_right = xd[i] + half_r;
        } else {
            bin_left  = xd[0] - 0.5;
            bin_right = xd[0] + 0.5;
        }

        f64 px_l = xm.to_pixel(bin_left);
        f64 px_r = xm.to_pixel(bin_right);
        f64 top_py = ym.to_pixel(yd[i]);

        f64 rect_x = std::min(px_l, px_r);
        f64 rect_y = std::min(top_py, zero_py);
        f64 rect_w = std::abs(px_r - px_l);
        f64 rect_h = std::abs(top_py - zero_py);

        i32 rx = static_cast<i32>(std::round(rect_x));
        i32 ry = static_cast<i32>(std::round(rect_y));
        i32 rw = std::max(1, static_cast<i32>(std::round(rect_w)));
        i32 rh = std::max(1, static_cast<i32>(std::round(rect_h)));

        if (style.fill.mode != FillMode::None) {
            fb.fill_rect(rx, ry, rw, rh, fill_color);
        }

        if (style.line.style != LineStyle::None && style.line.width > 0.0) {
            fb.draw_rect(rx, ry, rw, rh, border_color,
                         style.line.width * opts.line_width_scale);
        }
    }
}


// ============================================================
// render_heatmap_series
// ============================================================

void ChartRenderer::render_heatmap_series(const DataSeries& ds, FrameBuffer& fb,
                                          const CoordMapper& xm, const CoordMapper& ym,
                                          const RenderOptions& /*opts*/)
{
    const auto& style = ds.style();
    if (!ds.has_grid()) return;

    i32 rows = ds.grid_rows();
    i32 cols = ds.grid_cols();
    const auto& zd = ds.z_data();
    const auto& xd = ds.x_data();
    const auto& yd = ds.y_data();

    if (static_cast<i32>(zd.size()) < rows * cols) return;

    std::string cmap_name = style.colormap_name.value_or("viridis");
    ColorMap cmap = ColorMap::by_name(cmap_name);

    Range1D zr = ds.z_range();
    if (zr.is_empty()) {
        zr = {0.0, 1.0};
    }

    for (i32 row = 0; row < rows; ++row) {
        for (i32 col = 0; col < cols; ++col) {
            f64 z_val = zd[static_cast<size_t>(row) * static_cast<size_t>(cols) + static_cast<size_t>(col)];

            f64 t = zr.normalize(z_val);
            t = std::clamp(t, 0.0, 1.0);

            VisColor cell_color = cmap.sample(t);

            f64 x_left, x_right, y_top, y_bottom;
            if (static_cast<i32>(xd.size()) > cols) {
                x_left  = xm.to_pixel(xd[col]);
                x_right = xm.to_pixel(xd[col + 1]);
            } else {
                f64 dx = xm.data_range().length() / cols;
                x_left  = xm.to_pixel(xm.data_range().min + col * dx);
                x_right = xm.to_pixel(xm.data_range().min + (col + 1) * dx);
            }

            if (static_cast<i32>(yd.size()) > rows) {
                y_top    = ym.to_pixel(yd[row + 1]);
                y_bottom = ym.to_pixel(yd[row]);
            } else {
                f64 dy = ym.data_range().length() / rows;
                y_top    = ym.to_pixel(ym.data_range().min + (row + 1) * dy);
                y_bottom = ym.to_pixel(ym.data_range().min + row * dy);
            }

            if (x_left > x_right) std::swap(x_left, x_right);
            if (y_top > y_bottom) std::swap(y_top, y_bottom);

            i32 rx = static_cast<i32>(std::round(x_left));
            i32 ry = static_cast<i32>(std::round(y_top));
            i32 rw = std::max(1, static_cast<i32>(std::round(x_right - x_left)));
            i32 rh = std::max(1, static_cast<i32>(std::round(y_bottom - y_top)));

            fb.fill_rect(rx, ry, rw, rh, cell_color);
        }
    }
}


// ============================================================
// draw_marker
// ============================================================

void ChartRenderer::draw_marker(FrameBuffer& fb, f64 cx, f64 cy,
                                const MarkerSpec& spec, f64 scale)
{
    if (spec.shape == MarkerShape::None) return;

    f64 sz = spec.size * scale * 0.5;
    VisColor fc = spec.color.with_alpha(spec.color.a * spec.opacity);
    VisColor ec = spec.edge_color;
    f64 ew = spec.edge_width * scale;

    switch (spec.shape) {
        case MarkerShape::Circle:
            fb.fill_circle_aa(cx, cy, sz, fc);
            if (ew > 0.0) {
                fb.draw_circle_aa(cx, cy, sz, ec, ew);
            }
            break;

        case MarkerShape::Square: {
            i32 x0 = static_cast<i32>(std::round(cx - sz));
            i32 y0 = static_cast<i32>(std::round(cy - sz));
            i32 w  = static_cast<i32>(std::round(sz * 2.0));
            i32 h  = w;
            fb.fill_rect(x0, y0, w, h, fc);
            if (ew > 0.0) {
                fb.draw_rect(x0, y0, w, h, ec, ew);
            }
            break;
        }

        case MarkerShape::Diamond: {
            Point2D top    = {cx, cy - sz};
            Point2D right  = {cx + sz, cy};
            Point2D bottom = {cx, cy + sz};
            Point2D left   = {cx - sz, cy};
            fb.fill_triangle(top, right, bottom, fc);
            fb.fill_triangle(top, left, bottom, fc);
            if (ew > 0.0) {
                fb.draw_line_aa(top.x, top.y, right.x, right.y, ec, ew);
                fb.draw_line_aa(right.x, right.y, bottom.x, bottom.y, ec, ew);
                fb.draw_line_aa(bottom.x, bottom.y, left.x, left.y, ec, ew);
                fb.draw_line_aa(left.x, left.y, top.x, top.y, ec, ew);
            }
            break;
        }

        case MarkerShape::Triangle: {
            f64 h_tri = sz * 1.732;  // sqrt(3)
            Point2D p0 = {cx, cy - sz};
            Point2D p1 = {cx - h_tri * 0.5, cy + sz * 0.5};
            Point2D p2 = {cx + h_tri * 0.5, cy + sz * 0.5};
            fb.fill_triangle(p0, p1, p2, fc);
            if (ew > 0.0) {
                fb.draw_line_aa(p0.x, p0.y, p1.x, p1.y, ec, ew);
                fb.draw_line_aa(p1.x, p1.y, p2.x, p2.y, ec, ew);
                fb.draw_line_aa(p2.x, p2.y, p0.x, p0.y, ec, ew);
            }
            break;
        }

        case MarkerShape::TriangleDown: {
            f64 h_tri = sz * 1.732;
            Point2D p0 = {cx, cy + sz};
            Point2D p1 = {cx - h_tri * 0.5, cy - sz * 0.5};
            Point2D p2 = {cx + h_tri * 0.5, cy - sz * 0.5};
            fb.fill_triangle(p0, p1, p2, fc);
            if (ew > 0.0) {
                fb.draw_line_aa(p0.x, p0.y, p1.x, p1.y, ec, ew);
                fb.draw_line_aa(p1.x, p1.y, p2.x, p2.y, ec, ew);
                fb.draw_line_aa(p2.x, p2.y, p0.x, p0.y, ec, ew);
            }
            break;
        }

        case MarkerShape::TriangleLeft: {
            Point2D p0 = {cx - sz, cy};
            Point2D p1 = {cx + sz * 0.5, cy - sz * 0.866};
            Point2D p2 = {cx + sz * 0.5, cy + sz * 0.866};
            fb.fill_triangle(p0, p1, p2, fc);
            break;
        }

        case MarkerShape::TriangleRight: {
            Point2D p0 = {cx + sz, cy};
            Point2D p1 = {cx - sz * 0.5, cy - sz * 0.866};
            Point2D p2 = {cx - sz * 0.5, cy + sz * 0.866};
            fb.fill_triangle(p0, p1, p2, fc);
            break;
        }

        case MarkerShape::Cross:
            fb.draw_line_aa(cx - sz, cy - sz, cx + sz, cy + sz, fc, ew > 0.0 ? ew : 1.5 * scale);
            fb.draw_line_aa(cx - sz, cy + sz, cx + sz, cy - sz, fc, ew > 0.0 ? ew : 1.5 * scale);
            break;

        case MarkerShape::Plus:
            fb.draw_line_aa(cx - sz, cy, cx + sz, cy, fc, ew > 0.0 ? ew : 1.5 * scale);
            fb.draw_line_aa(cx, cy - sz, cx, cy + sz, fc, ew > 0.0 ? ew : 1.5 * scale);
            break;

        case MarkerShape::Star: {
            // 6 lines from center outward at 60-degree intervals
            constexpr f64 PI = 3.14159265358979323846;
            f64 line_w = ew > 0.0 ? ew : 1.5 * scale;
            for (i32 k = 0; k < 6; ++k) {
                f64 angle = k * PI / 3.0 - PI / 2.0;
                f64 ex = cx + sz * std::cos(angle);
                f64 ey = cy + sz * std::sin(angle);
                fb.draw_line_aa(cx, cy, ex, ey, fc, line_w);
            }
            break;
        }

        case MarkerShape::Pentagon: {
            constexpr f64 PI = 3.14159265358979323846;
            Point2D pts[5];
            for (i32 k = 0; k < 5; ++k) {
                f64 angle = k * 2.0 * PI / 5.0 - PI / 2.0;
                pts[k] = {cx + sz * std::cos(angle), cy + sz * std::sin(angle)};
            }
            // fill with triangles from center
            for (i32 k = 0; k < 5; ++k) {
                fb.fill_triangle({cx, cy}, pts[k], pts[(k + 1) % 5], fc);
            }
            break;
        }

        case MarkerShape::Hexagon: {
            constexpr f64 PI = 3.14159265358979323846;
            Point2D pts[6];
            for (i32 k = 0; k < 6; ++k) {
                f64 angle = k * PI / 3.0;
                pts[k] = {cx + sz * std::cos(angle), cy + sz * std::sin(angle)};
            }
            for (i32 k = 0; k < 6; ++k) {
                fb.fill_triangle({cx, cy}, pts[k], pts[(k + 1) % 6], fc);
            }
            break;
        }

        case MarkerShape::Octagon: {
            constexpr f64 PI = 3.14159265358979323846;
            Point2D pts[8];
            for (i32 k = 0; k < 8; ++k) {
                f64 angle = k * PI / 4.0 - PI / 8.0;
                pts[k] = {cx + sz * std::cos(angle), cy + sz * std::sin(angle)};
            }
            for (i32 k = 0; k < 8; ++k) {
                fb.fill_triangle({cx, cy}, pts[k], pts[(k + 1) % 8], fc);
            }
            break;
        }

        default:
            // fallback: small filled circle
            fb.fill_circle_aa(cx, cy, sz, fc);
            break;
    }
}


// ============================================================
// render_legend
// ============================================================

void ChartRenderer::render_legend(const Chart& chart, FrameBuffer& fb)
{
    const auto& lg = chart.legend();
    if (!lg.visible) return;

    // Collect visible series names
    struct LegendEntry {
        std::string name;
        VisColor color;
        PlotType type;
        MarkerShape marker;
    };
    std::vector<LegendEntry> entries;

    for (i32 i = 0; i < chart.series_count(); ++i) {
        const DataSeries* ds = chart.series(i);
        if (!ds || !ds->visible() || ds->name().empty()) continue;
        VisColor c = ds->style().line.color;
        if (ds->style().plot_type == PlotType::Bar ||
            ds->style().plot_type == PlotType::Histogram) {
            c = ds->style().fill.color;
        }
        entries.push_back({ds->name(), c, ds->style().plot_type, ds->style().marker.shape});
    }

    if (entries.empty()) return;
    if (lg.reverse_order) {
        std::reverse(entries.begin(), entries.end());
    }

    // Measure legend box
    f64 line_h = lg.font_size + lg.spacing;
    f64 max_text_w = 0.0;
    for (const auto& e : entries) {
        TextMetrics tm = text_renderer_.measure(e.name, lg.font_size);
        if (tm.width > max_text_w) max_text_w = tm.width;
    }

    f64 box_w = lg.padding * 2.0 + lg.marker_size + 6.0 + max_text_w;
    f64 box_h = lg.padding * 2.0 + static_cast<f64>(entries.size()) * line_h - lg.spacing;

    // Position
    Rect2D pa = chart.compute_plot_area();
    f64 bx = 0.0, by = 0.0;
    switch (lg.position) {
        case LegendPosition::TopRight:
            bx = pa.right() - box_w - 8.0;
            by = pa.top() + 8.0;
            break;
        case LegendPosition::TopLeft:
            bx = pa.left() + 8.0;
            by = pa.top() + 8.0;
            break;
        case LegendPosition::BottomRight:
            bx = pa.right() - box_w - 8.0;
            by = pa.bottom() - box_h - 8.0;
            break;
        case LegendPosition::BottomLeft:
            bx = pa.left() + 8.0;
            by = pa.bottom() - box_h - 8.0;
            break;
        case LegendPosition::Outside:
            bx = pa.right() + 8.0;
            by = pa.top();
            break;
        case LegendPosition::Custom:
            if (lg.use_pixel_coords) {
                bx = lg.custom_position.x;
                by = lg.custom_position.y;
            } else {
                bx = pa.left() + lg.custom_position.x * pa.width;
                by = pa.top()  + lg.custom_position.y * pa.height;
            }
            break;
    }

    // Draw background
    i32 ibx = static_cast<i32>(std::round(bx));
    i32 iby = static_cast<i32>(std::round(by));
    i32 ibw = static_cast<i32>(std::round(box_w));
    i32 ibh = static_cast<i32>(std::round(box_h));

    fb.fill_rect(ibx, iby, ibw, ibh, lg.bg_color);
    if (lg.border_width > 0.0) {
        fb.draw_rect(ibx, iby, ibw, ibh, lg.border_color, lg.border_width);
    }

    // Draw entries
    f64 ey = by + lg.padding;
    for (const auto& e : entries) {
        f64 ex = bx + lg.padding;

        // Color swatch / line sample
        f64 swatch_cy = ey + lg.font_size * 0.5;
        if (e.type == PlotType::Line || e.type == PlotType::Step ||
            e.type == PlotType::Area) {
            // Draw a short line
            fb.draw_line_aa(ex, swatch_cy, ex + lg.marker_size, swatch_cy,
                           e.color, lg.marker_height);
        } else {
            // Draw a small filled rect
            i32 sw = static_cast<i32>(lg.marker_size);
            i32 sh = static_cast<i32>(lg.font_size * 0.6);
            i32 sy = static_cast<i32>(std::round(swatch_cy - sh * 0.5));
            fb.fill_rect(static_cast<i32>(std::round(ex)), sy, sw, sh, e.color);
        }

        // Text
        f64 tx = ex + lg.marker_size + 6.0;
        text_renderer_.draw_text(fb, tx, ey + lg.font_size, e.name,
                                 lg.font_color, lg.font_size,
                                 TextHAlign::Left, TextVAlign::Baseline);

        ey += line_h;
    }
}


// ============================================================
// render_annotations
// ============================================================

void ChartRenderer::render_annotations(const Chart& chart, FrameBuffer& fb,
                                       const CoordMapper& xm, const CoordMapper& ym)
{
    for (i32 i = 0; i < chart.annotation_count(); ++i) {
        const Annotation* ann = chart.annotation(i);
        if (!ann) continue;

        // Convert position to pixel coords
        f64 px, py, ex, ey;
        if (ann->use_pixel_coords) {
            px = ann->position.x;
            py = ann->position.y;
            ex = ann->end_position.x;
            ey = ann->end_position.y;
        } else {
            px = xm.to_pixel(ann->position.x);
            py = ym.to_pixel(ann->position.y);
            ex = xm.to_pixel(ann->end_position.x);
            ey = ym.to_pixel(ann->end_position.y);
        }

        switch (ann->type) {
            case Annotation::Type::Text: {
                if (!ann->text.empty()) {
                    text_renderer_.draw_text(fb, px, py, ann->text,
                                             ann->text_color, ann->font_size,
                                             ann->h_align, ann->v_align);
                }
                break;
            }

            case Annotation::Type::Arrow: {
                // Draw line from position to end_position
                VisColor lc = ann->border_color;
                fb.draw_line_aa(px, py, ex, ey, lc, ann->border_width > 0.0 ? ann->border_width : 1.0);

                // Draw arrowhead at end_position
                if (ann->arrow_head) {
                    f64 dx = ex - px;
                    f64 dy = ey - py;
                    f64 len = std::sqrt(dx * dx + dy * dy);
                    if (len > 1e-6) {
                        f64 ux = dx / len;
                        f64 uy = dy / len;
                        f64 as = ann->arrow_size;
                        // perpendicular
                        f64 nx = -uy;
                        f64 ny = ux;

                        Point2D tip = {ex, ey};
                        Point2D left  = {ex - ux * as + nx * as * 0.4,
                                         ey - uy * as + ny * as * 0.4};
                        Point2D right = {ex - ux * as - nx * as * 0.4,
                                         ey - uy * as - ny * as * 0.4};
                        fb.fill_triangle(tip, left, right, lc);
                    }
                }

                // Optional text at start position
                if (!ann->text.empty()) {
                    text_renderer_.draw_text(fb, px, py - 4.0, ann->text,
                                             ann->text_color, ann->font_size,
                                             TextHAlign::Center, TextVAlign::Bottom);
                }
                break;
            }

            case Annotation::Type::Line: {
                VisColor lc = ann->border_color;
                f64 lw = ann->border_width > 0.0 ? ann->border_width : 1.0;
                fb.draw_line_aa(px, py, ex, ey, lc, lw);
                break;
            }

            case Annotation::Type::Rect: {
                f64 rx = std::min(px, ex);
                f64 ry = std::min(py, ey);
                f64 rw = std::abs(ex - px);
                f64 rh = std::abs(ey - py);

                i32 irx = static_cast<i32>(std::round(rx));
                i32 iry = static_cast<i32>(std::round(ry));
                i32 irw = static_cast<i32>(std::round(rw));
                i32 irh = static_cast<i32>(std::round(rh));

                if (ann->bg_color.a > 0.0f) {
                    fb.fill_rect(irx, iry, irw, irh, ann->bg_color);
                }
                if (ann->border_width > 0.0) {
                    fb.draw_rect(irx, iry, irw, irh, ann->border_color, ann->border_width);
                }
                break;
            }

            case Annotation::Type::Ellipse: {
                // Approximate with circle using average of width/height
                f64 rx = std::abs(ex - px) * 0.5;
                f64 ry_e = std::abs(ey - py) * 0.5;
                f64 ccx = (px + ex) * 0.5;
                f64 ccy = (py + ey) * 0.5;
                f64 avg_r = (rx + ry_e) * 0.5;
                if (ann->bg_color.a > 0.0f) {
                    fb.fill_circle_aa(ccx, ccy, avg_r, ann->bg_color);
                }
                if (ann->border_width > 0.0) {
                    fb.draw_circle_aa(ccx, ccy, avg_r, ann->border_color, ann->border_width);
                }
                break;
            }

            case Annotation::Type::Bracket:
                // Bracket: draw a line with small perpendicular ends
                fb.draw_line_aa(px, py, ex, ey, ann->border_color,
                               ann->border_width > 0.0 ? ann->border_width : 1.0);
                break;
        }
    }
}

// ============================================================
// draw_dashed_line
// ============================================================

void ChartRenderer::draw_dashed_line(FrameBuffer& fb, f64 x0, f64 y0, f64 x1, f64 y1,
                                     const LineSpec& spec, f64 scale)
{
    f64 dx = x1 - x0;
    f64 dy = y1 - y0;
    f64 total_len = std::sqrt(dx * dx + dy * dy);
    if (total_len < 1e-6) return;

    f64 ux = dx / total_len;
    f64 uy = dy / total_len;
    f64 lw = spec.width * scale;

    const auto& pattern = spec.dash_pattern;
    if (pattern.empty()) {
        // No pattern, draw solid
        fb.draw_line_aa(x0, y0, x1, y1, spec.color, lw);
        return;
    }

    f64 traveled = 0.0;
    size_t pat_idx = 0;
    bool drawing = true;  // first segment is always a dash

    while (traveled < total_len) {
        f64 seg_len = pattern[pat_idx % pattern.size()] * scale;
        f64 seg_end = std::min(traveled + seg_len, total_len);

        if (drawing) {
            f64 sx = x0 + ux * traveled;
            f64 sy = y0 + uy * traveled;
            f64 ex_d = x0 + ux * seg_end;
            f64 ey_d = y0 + uy * seg_end;
            fb.draw_line_aa(sx, sy, ex_d, ey_d, spec.color, lw);
        }

        traveled = seg_end;
        drawing = !drawing;
        ++pat_idx;
    }
}

// ============================================================
// export_bmp - BMP 格式导出（无压缩）
// ============================================================

VisStatus export_bmp(const FrameBuffer& fb, const char* path)
{
    if (!path) return VisStatus::null_pointer("export_bmp: null path");
    if (fb.empty()) return VisStatus::invalid_param("export_bmp: empty framebuffer");

    FILE* fp = std::fopen(path, "wb");
    if (!fp) return VisStatus::error(VisError::IoError, "export_bmp: cannot open file");

    i32 w = fb.width();
    i32 h = fb.height();
    // BMP rows are 4-byte aligned; each row = w * 3 bytes (BGR), padded
    i32 row_stride = (w * 3 + 3) & ~3;
    i32 pixel_data_size = row_stride * h;
    i32 file_size = 14 + 40 + pixel_data_size;  // header + DIB header + pixels

    // ---- BMP File Header (14 bytes) ----
    u8 bmp_header[14] = {};
    bmp_header[0] = 'B';
    bmp_header[1] = 'M';
    bmp_header[2]  = static_cast<u8>(file_size);
    bmp_header[3]  = static_cast<u8>(file_size >> 8);
    bmp_header[4]  = static_cast<u8>(file_size >> 16);
    bmp_header[5]  = static_cast<u8>(file_size >> 24);
    // reserved = 0
    bmp_header[10] = 14 + 40;  // pixel data offset

    // ---- DIB Header (BITMAPINFOHEADER, 40 bytes) ----
    u8 dib[40] = {};
    dib[0] = 40;  // header size
    dib[4]  = static_cast<u8>(w);
    dib[5]  = static_cast<u8>(w >> 8);
    dib[6]  = static_cast<u8>(w >> 16);
    dib[7]  = static_cast<u8>(w >> 24);
    dib[8]  = static_cast<u8>(h);
    dib[9]  = static_cast<u8>(h >> 8);
    dib[10] = static_cast<u8>(h >> 16);
    dib[11] = static_cast<u8>(h >> 24);
    dib[12] = 1;   // planes
    dib[14] = 24;  // bits per pixel
    // compression = 0 (BI_RGB)
    dib[20] = static_cast<u8>(pixel_data_size);
    dib[21] = static_cast<u8>(pixel_data_size >> 8);
    dib[22] = static_cast<u8>(pixel_data_size >> 16);
    dib[23] = static_cast<u8>(pixel_data_size >> 24);
    // resolution 96 DPI = 3780 pixels/meter
    i32 ppm = 3780;
    dib[24] = static_cast<u8>(ppm);
    dib[25] = static_cast<u8>(ppm >> 8);
    dib[26] = static_cast<u8>(ppm >> 16);
    dib[27] = static_cast<u8>(ppm >> 24);
    dib[28] = static_cast<u8>(ppm);
    dib[29] = static_cast<u8>(ppm >> 8);
    dib[30] = static_cast<u8>(ppm >> 16);
    dib[31] = static_cast<u8>(ppm >> 24);

    std::fwrite(bmp_header, 1, 14, fp);
    std::fwrite(dib, 1, 40, fp);

    // ---- Pixel data (bottom-up, BGR) ----
    std::vector<u8> row_buf(static_cast<size_t>(row_stride), 0);
    for (i32 y = h - 1; y >= 0; --y) {
        const u8* src = fb.row(y);
        for (i32 x = 0; x < w; ++x) {
            row_buf[x * 3 + 0] = src[x * 4 + 2]; // B
            row_buf[x * 3 + 1] = src[x * 4 + 1]; // G
            row_buf[x * 3 + 2] = src[x * 4 + 0]; // R
        }
        std::fwrite(row_buf.data(), 1, static_cast<size_t>(row_stride), fp);
    }

    std::fclose(fp);
    return VisStatus::success();
}

// ============================================================
// export_tga - TGA 格式导出（无压缩）
// ============================================================

VisStatus export_tga(const FrameBuffer& fb, const char* path)
{
    if (!path) return VisStatus::null_pointer("export_tga: null path");
    if (fb.empty()) return VisStatus::invalid_param("export_tga: empty framebuffer");

    FILE* fp = std::fopen(path, "wb");
    if (!fp) return VisStatus::error(VisError::IoError, "export_tga: cannot open file");

    i32 w = fb.width();
    i32 h = fb.height();

    // TGA Header (18 bytes)
    u8 header[18] = {};
    header[2]  = 2;  // uncompressed true-color
    header[12] = static_cast<u8>(w & 0xFF);
    header[13] = static_cast<u8>((w >> 8) & 0xFF);
    header[14] = static_cast<u8>(h & 0xFF);
    header[15] = static_cast<u8>((h >> 8) & 0xFF);
    header[16] = 32;  // bits per pixel (BGRA)
    header[17] = 0x28; // top-left origin + 8 alpha bits

    std::fwrite(header, 1, 18, fp);

    // Pixel data (top-down, BGRA)
    std::vector<u8> row_buf(static_cast<size_t>(w) * 4);
    for (i32 y = 0; y < h; ++y) {
        const u8* src = fb.row(y);
        for (i32 x = 0; x < w; ++x) {
            row_buf[x * 4 + 0] = src[x * 4 + 2]; // B
            row_buf[x * 4 + 1] = src[x * 4 + 1]; // G
            row_buf[x * 4 + 2] = src[x * 4 + 0]; // R
            row_buf[x * 4 + 3] = src[x * 4 + 3]; // A
        }
        std::fwrite(row_buf.data(), 1, static_cast<size_t>(w) * 4, fp);
    }

    std::fclose(fp);
    return VisStatus::success();
}

// ============================================================
// export_ppm - PPM 格式导出（文本格式，调试用）
// ============================================================

VisStatus export_ppm(const FrameBuffer& fb, const char* path)
{
    if (!path) return VisStatus::null_pointer("export_ppm: null path");
    if (fb.empty()) return VisStatus::invalid_param("export_ppm: empty framebuffer");

    FILE* fp = std::fopen(path, "wb");
    if (!fp) return VisStatus::error(VisError::IoError, "export_ppm: cannot open file");

    i32 w = fb.width();
    i32 h = fb.height();

    // PPM header (binary P6 format for efficiency)
    std::fprintf(fp, "P6\n%d %d\n255\n", w, h);

    // Pixel data (RGB, top-down)
    for (i32 y = 0; y < h; ++y) {
        const u8* src = fb.row(y);
        for (i32 x = 0; x < w; ++x) {
            u8 rgb[3] = { src[x * 4 + 0], src[x * 4 + 1], src[x * 4 + 2] };
            std::fwrite(rgb, 1, 3, fp);
        }
    }

    std::fclose(fp);
    return VisStatus::success();
}

} // namespace hola::vis
