/**
 * HaLa 2D Visualization
 * 2D可视化模块：图形基元、坐标轴、科学绘图
 */

#ifndef HALA_VIZ_2D_H
#define HALA_VIZ_2D_H

#include "../viz_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 线型 */
typedef enum {
    HALA_VIZ_LINE_SOLID = 0,
    HALA_VIZ_LINE_DASHED = 1,
    HALA_VIZ_LINE_DOTTED = 2,
    HALA_VIZ_LINE_DASHDOT = 3
} hala_viz_line_style_t;

/* 标记类型 */
typedef enum {
    HALA_VIZ_MARKER_NONE = 0,
    HALA_VIZ_MARKER_CIRCLE = 1,
    HALA_VIZ_MARKER_SQUARE = 2,
    HALA_VIZ_MARKER_TRIANGLE = 3,
    HALA_VIZ_MARKER_CROSS = 4,
    HALA_VIZ_MARKER_PLUS = 5
} hala_viz_marker_t;

/* 图表类型 */
typedef enum {
    HALA_VIZ_PLOT_LINE = 0,
    HALA_VIZ_PLOT_SCATTER = 1,
    HALA_VIZ_PLOT_BAR = 2,
    HALA_VIZ_PLOT_HISTOGRAM = 3,
    HALA_VIZ_PLOT_CONTOUR = 4,
    HALA_VIZ_PLOT_HEATMAP = 5
} hala_viz_plot_type_t;

/* 坐标轴对象 */
typedef struct hala_viz_axis hala_viz_axis_t;

/* 图表对象 */
typedef struct hala_viz_plot hala_viz_plot_t;

/**
 * 绘制点
 */
hala_viz_error_t hala_viz_draw_point(hala_viz_scene_t* scene,
                                      hala_viz_point2d_t point,
                                      hala_viz_color_t color,
                                      float size);

/**
 * 绘制线段
 */
hala_viz_error_t hala_viz_draw_line(hala_viz_scene_t* scene,
                                     hala_viz_point2d_t start,
                                     hala_viz_point2d_t end,
                                     hala_viz_color_t color,
                                     float width,
                                     hala_viz_line_style_t style);

/**
 * 绘制折线
 */
hala_viz_error_t hala_viz_draw_polyline(hala_viz_scene_t* scene,
                                         const hala_viz_point2d_t* points,
                                         size_t count,
                                         hala_viz_color_t color,
                                         float width,
                                         hala_viz_line_style_t style);

/**
 * 绘制多边形
 */
hala_viz_error_t hala_viz_draw_polygon(hala_viz_scene_t* scene,
                                        const hala_viz_point2d_t* points,
                                        size_t count,
                                        hala_viz_color_t fill_color,
                                        hala_viz_color_t stroke_color,
                                        float stroke_width);

/**
 * 绘制矩形
 */
hala_viz_error_t hala_viz_draw_rect(hala_viz_scene_t* scene,
                                     hala_viz_rect_t rect,
                                     hala_viz_color_t fill_color,
                                     hala_viz_color_t stroke_color,
                                     float stroke_width);

/**
 * 绘制圆形
 */
hala_viz_error_t hala_viz_draw_circle(hala_viz_scene_t* scene,
                                       hala_viz_point2d_t center,
                                       float radius,
                                       hala_viz_color_t fill_color,
                                       hala_viz_color_t stroke_color,
                                       float stroke_width);

/**
 * 绘制文本
 */
hala_viz_error_t hala_viz_draw_text(hala_viz_scene_t* scene,
                                     const char* text,
                                     hala_viz_point2d_t position,
                                     hala_viz_color_t color,
                                     float font_size);

/**
 * 创建坐标轴
 */
hala_viz_axis_t* hala_viz_axis_create(hala_viz_scene_t* scene);

/**
 * 销毁坐标轴
 */
void hala_viz_axis_destroy(hala_viz_axis_t* axis);

/**
 * 设置坐标轴范围
 */
hala_viz_error_t hala_viz_axis_set_range(hala_viz_axis_t* axis,
                                          float x_min, float x_max,
                                          float y_min, float y_max);

/**
 * 设置坐标轴标签
 */
hala_viz_error_t hala_viz_axis_set_labels(hala_viz_axis_t* axis,
                                           const char* x_label,
                                           const char* y_label);

/**
 * 绘制坐标轴
 */
hala_viz_error_t hala_viz_axis_render(hala_viz_axis_t* axis);

/**
 * 创建图表
 */
hala_viz_plot_t* hala_viz_plot_create(hala_viz_scene_t* scene, hala_viz_plot_type_t type);

/**
 * 销毁图表
 */
void hala_viz_plot_destroy(hala_viz_plot_t* plot);

/**
 * 设置图表数据
 */
hala_viz_error_t hala_viz_plot_set_data(hala_viz_plot_t* plot,
                                         const float* x_data,
                                         const float* y_data,
                                         size_t count);

/**
 * 设置图表样式
 */
hala_viz_error_t hala_viz_plot_set_style(hala_viz_plot_t* plot,
                                          hala_viz_color_t color,
                                          float line_width,
                                          hala_viz_line_style_t line_style,
                                          hala_viz_marker_t marker);

/**
 * 渲染图表
 */
hala_viz_error_t hala_viz_plot_render(hala_viz_plot_t* plot);

/**
 * 绘制等高线图
 */
hala_viz_error_t hala_viz_contour(hala_viz_scene_t* scene,
                                   const float* z_data,
                                   size_t width, size_t height,
                                   const float* levels,
                                   size_t level_count);

/**
 * 绘制热力图
 */
hala_viz_error_t hala_viz_heatmap(hala_viz_scene_t* scene,
                                   const float* data,
                                   size_t width, size_t height,
                                   hala_viz_color_t color_min,
                                   hala_viz_color_t color_max);

/**
 * 绘制向量场
 */
hala_viz_error_t hala_viz_vector_field(hala_viz_scene_t* scene,
                                        const float* u_data,
                                        const float* v_data,
                                        size_t width, size_t height,
                                        hala_viz_color_t color);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_2D_H */
