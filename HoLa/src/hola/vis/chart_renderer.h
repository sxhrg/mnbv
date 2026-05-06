// hola/vis/chart_renderer.h - 图表渲染器
// HaLa 方向12 专题01：二维科学绘图
// 将 Chart 对象渲染到 FrameBuffer
#pragma once

#include "hola/vis/chart.h"
#include "hola/vis/framebuffer.h"
#include "hola/vis/text_renderer.h"
#include "hola/vis/status.h"

namespace hola::vis {

// ---- 渲染选项 ----
struct RenderOptions {
    bool antialias       = true;   // 抗锯齿
    bool draw_background = true;   // 绘制背景
    bool draw_grid       = true;   // 绘制网格
    bool draw_axes       = true;   // 绘制坐标轴
    bool draw_ticks      = true;   // 绘制刻度
    bool draw_labels     = true;   // 绘制标签
    bool draw_title      = true;   // 绘制标题
    bool draw_legend     = true;   // 绘制图例
    bool draw_annotations = true;  // 绘制注释
    bool draw_data_labels = false; // 绘制数据标签
    f64  line_width_scale = 1.0;   // 线宽缩放因子
    f64  marker_scale     = 1.0;   // 标记缩放因子
    f64  font_scale       = 1.0;   // 字体缩放因子
};

// ---- 图表渲染器 ----
class ChartRenderer {
public:
    ChartRenderer();
    ~ChartRenderer();

    // 渲染图表到帧缓冲区
    VisStatus render(const Chart& chart, FrameBuffer& fb,
                     const RenderOptions& opts = {});

    // 渲染图表并返回新的帧缓冲区
    VisResult<FrameBuffer> render_to_buffer(const Chart& chart,
                                            const RenderOptions& opts = {});

    // 获取上次渲染的性能指标
    RenderMetrics last_metrics() const { return metrics_; }

private:
    TextRenderer text_renderer_;
    RenderMetrics metrics_;

    // ---- 渲染阶段 ----
    void render_background(const Chart& chart, FrameBuffer& fb);
    void render_grid(const Chart& chart, FrameBuffer& fb,
                     const CoordMapper& xm, const CoordMapper& ym);
    void render_axes(const Chart& chart, FrameBuffer& fb,
                     const CoordMapper& xm, const CoordMapper& ym);
    void render_ticks(const Chart& chart, FrameBuffer& fb,
                      const CoordMapper& xm, const CoordMapper& ym);
    void render_axis_labels(const Chart& chart, FrameBuffer& fb);
    void render_title(const Chart& chart, FrameBuffer& fb);
    void render_legend(const Chart& chart, FrameBuffer& fb);
    void render_annotations(const Chart& chart, FrameBuffer& fb,
                            const CoordMapper& xm, const CoordMapper& ym);

    // ---- 数据序列渲染 ----
    void render_series(const Chart& chart, FrameBuffer& fb,
                       const CoordMapper& xm, const CoordMapper& ym,
                       const RenderOptions& opts);

    void render_line_series(const DataSeries& ds, FrameBuffer& fb,
                            const CoordMapper& xm, const CoordMapper& ym,
                            const RenderOptions& opts);

    void render_scatter_series(const DataSeries& ds, FrameBuffer& fb,
                               const CoordMapper& xm, const CoordMapper& ym,
                               const RenderOptions& opts);

    void render_bar_series(const DataSeries& ds, FrameBuffer& fb,
                           const CoordMapper& xm, const CoordMapper& ym,
                           const RenderOptions& opts);

    void render_area_series(const DataSeries& ds, FrameBuffer& fb,
                            const CoordMapper& xm, const CoordMapper& ym,
                            const RenderOptions& opts);

    void render_step_series(const DataSeries& ds, FrameBuffer& fb,
                            const CoordMapper& xm, const CoordMapper& ym,
                            const RenderOptions& opts);

    void render_stem_series(const DataSeries& ds, FrameBuffer& fb,
                            const CoordMapper& xm, const CoordMapper& ym,
                            const RenderOptions& opts);

    void render_errorbar_series(const DataSeries& ds, FrameBuffer& fb,
                                const CoordMapper& xm, const CoordMapper& ym,
                                const RenderOptions& opts);

    void render_histogram_series(const DataSeries& ds, FrameBuffer& fb,
                                 const CoordMapper& xm, const CoordMapper& ym,
                                 const RenderOptions& opts);

    void render_heatmap_series(const DataSeries& ds, FrameBuffer& fb,
                               const CoordMapper& xm, const CoordMapper& ym,
                               const RenderOptions& opts);

    // ---- 标记绘制 ----
    void draw_marker(FrameBuffer& fb, f64 cx, f64 cy,
                     const MarkerSpec& spec, f64 scale);

    // ---- 虚线绘制 ----
    void draw_dashed_line(FrameBuffer& fb, f64 x0, f64 y0, f64 x1, f64 y1,
                          const LineSpec& spec, f64 scale);
};

// ---- 图像导出 ----

// 导出为 BMP 格式（无压缩，不依赖外部库）
VisStatus export_bmp(const FrameBuffer& fb, const char* path);

// 导出为 TGA 格式（无压缩）
VisStatus export_tga(const FrameBuffer& fb, const char* path);

// 导出为 PPM 格式（文本格式，调试用）
VisStatus export_ppm(const FrameBuffer& fb, const char* path);

} // namespace hola::vis
