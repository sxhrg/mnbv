/**
 * HaLa Statistical Charts Implementation
 * 统计图表实现：箱线图、小提琴图、热力图等
 */

#include "viz_charts.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* 图表对象结构 */
struct hala_viz_chart {
    hala_viz_scene_t* scene;
    void* data;
    int chart_type;
};

/* 统计辅助函数 */
static int compare_float(const void* a, const void* b) {
    float fa = *(const float*)a;
    float fb = *(const float*)b;
    return (fa > fb) - (fa < fb);
}

static float calculate_median(const float* data, size_t count) {
    float* sorted = (float*)malloc(count * sizeof(float));
    memcpy(sorted, data, count * sizeof(float));
    qsort(sorted, count, sizeof(float), compare_float);

    float median;
    if (count % 2 == 0) {
        median = (sorted[count/2 - 1] + sorted[count/2]) / 2.0f;
    } else {
        median = sorted[count/2];
    }

    free(sorted);
    return median;
}

static float calculate_percentile(const float* data, size_t count, float percentile) {
    float* sorted = (float*)malloc(count * sizeof(float));
    memcpy(sorted, data, count * sizeof(float));
    qsort(sorted, count, sizeof(float), compare_float);

    float index = percentile * (count - 1);
    size_t lower = (size_t)floor(index);
    size_t upper = (size_t)ceil(index);
    float weight = index - lower;

    float result = sorted[lower] * (1.0f - weight) + sorted[upper] * weight;
    free(sorted);
    return result;
}

/* 箱线图实现 */
hala_viz_chart_t* hala_viz_boxplot_create(hala_viz_scene_t* scene) {
    if (!scene) return NULL;

    hala_viz_chart_t* chart = (hala_viz_chart_t*)malloc(sizeof(hala_viz_chart_t));
    if (!chart) return NULL;

    chart->scene = scene;
    chart->data = NULL;
    chart->chart_type = HALA_VIZ_PLOT_BAR; // 临时使用

    return chart;
}

hala_viz_error_t hala_viz_boxplot_from_raw(
    hala_viz_chart_t* chart,
    const float** datasets,
    const size_t* dataset_sizes,
    const char** labels,
    size_t count)
{
    if (!chart || !datasets || !dataset_sizes) {
        return HALA_VIZ_ERROR_INVALID_PARAM;
    }

    /* 计算每个数据集的箱线图统计量 */
    hala_viz_boxplot_data_t* boxplot_data = (hala_viz_boxplot_data_t*)malloc(
        count * sizeof(hala_viz_boxplot_data_t));

    if (!boxplot_data) return HALA_VIZ_ERROR_OUT_OF_MEMORY;

    for (size_t i = 0; i < count; i++) {
        const float* data = datasets[i];
        size_t n = dataset_sizes[i];

        /* 计算五数概括 */
        boxplot_data[i].min = calculate_percentile(data, n, 0.0f);
        boxplot_data[i].q1 = calculate_percentile(data, n, 0.25f);
        boxplot_data[i].median = calculate_median(data, n);
        boxplot_data[i].q3 = calculate_percentile(data, n, 0.75f);
        boxplot_data[i].max = calculate_percentile(data, n, 1.0f);

        /* 检测异常值 */
        float iqr = boxplot_data[i].q3 - boxplot_data[i].q1;
        float lower_fence = boxplot_data[i].q1 - 1.5f * iqr;
        float upper_fence = boxplot_data[i].q3 + 1.5f * iqr;

        /* 统计异常值数量 */
        size_t outlier_count = 0;
        for (size_t j = 0; j < n; j++) {
            if (data[j] < lower_fence || data[j] > upper_fence) {
                outlier_count++;
            }
        }

        boxplot_data[i].outlier_count = outlier_count;
        if (outlier_count > 0) {
            boxplot_data[i].outliers = (float*)malloc(outlier_count * sizeof(float));
            size_t idx = 0;
            for (size_t j = 0; j < n; j++) {
                if (data[j] < lower_fence || data[j] > upper_fence) {
                    boxplot_data[i].outliers[idx++] = data[j];
                }
            }
        } else {
            boxplot_data[i].outliers = NULL;
        }
    }

    /* 绘制箱线图 */
    hala_viz_error_t result = hala_viz_boxplot_set_data(chart, boxplot_data, labels, count);

    /* 清理 */
    for (size_t i = 0; i < count; i++) {
        free(boxplot_data[i].outliers);
    }
    free(boxplot_data);

    return result;
}

hala_viz_error_t hala_viz_boxplot_set_data(
    hala_viz_chart_t* chart,
    const hala_viz_boxplot_data_t* data,
    const char** labels,
    size_t count)
{
    if (!chart || !data) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 绘制每个箱线图 */
    float box_width = 0.6f;
    float spacing = 1.0f;

    for (size_t i = 0; i < count; i++) {
        float x = i * spacing;

        /* 绘制箱体 */
        hala_viz_rect_t box = {
            x - box_width/2, data[i].q1,
            box_width, data[i].q3 - data[i].q1
        };

        hala_viz_color_t fill = {0.7f, 0.7f, 0.9f, 0.8f};
        hala_viz_color_t stroke = {0.2f, 0.2f, 0.4f, 1.0f};

        // hala_viz_draw_rect(chart->scene, box, fill, stroke, 2.0f);

        /* 绘制中位数线 */
        hala_viz_point2d_t median_start = {x - box_width/2, data[i].median};
        hala_viz_point2d_t median_end = {x + box_width/2, data[i].median};
        // hala_viz_draw_line(chart->scene, median_start, median_end, stroke, 2.0f, HALA_VIZ_LINE_SOLID);

        /* 绘制须 */
        hala_viz_point2d_t whisker_top_start = {x, data[i].q3};
        hala_viz_point2d_t whisker_top_end = {x, data[i].max};
        // hala_viz_draw_line(chart->scene, whisker_top_start, whisker_top_end, stroke, 1.0f, HALA_VIZ_LINE_SOLID);

        hala_viz_point2d_t whisker_bottom_start = {x, data[i].q1};
        hala_viz_point2d_t whisker_bottom_end = {x, data[i].min};
        // hala_viz_draw_line(chart->scene, whisker_bottom_start, whisker_bottom_end, stroke, 1.0f, HALA_VIZ_LINE_SOLID);

        /* 绘制异常值 */
        hala_viz_color_t outlier_color = {1.0f, 0.3f, 0.3f, 1.0f};
        for (size_t j = 0; j < data[i].outlier_count; j++) {
            hala_viz_point2d_t outlier_pos = {x, data[i].outliers[j]};
            // hala_viz_draw_point(chart->scene, outlier_pos, outlier_color, 4.0f);
        }

        /* 绘制标签 */
        if (labels && labels[i]) {
            hala_viz_point2d_t label_pos = {x, data[i].min - 0.1f};
            // hala_viz_draw_text(chart->scene, labels[i], label_pos, stroke, 12.0f);
        }
    }

    return HALA_VIZ_OK;
}

/* 小提琴图实现 */
static void kernel_density_estimate(
    const float* data, size_t count,
    float* kde_x, float* kde_y, size_t kde_points,
    float bandwidth)
{
    float min_val = data[0], max_val = data[0];
    for (size_t i = 1; i < count; i++) {
        if (data[i] < min_val) min_val = data[i];
        if (data[i] > max_val) max_val = data[i];
    }

    /* 生成KDE曲线 */
    for (size_t i = 0; i < kde_points; i++) {
        float x = min_val + (max_val - min_val) * i / (kde_points - 1);
        kde_x[i] = x;

        float density = 0.0f;
        for (size_t j = 0; j < count; j++) {
            float u = (x - data[j]) / bandwidth;
            /* 高斯核 */
            density += expf(-0.5f * u * u) / sqrtf(2.0f * 3.14159265f);
        }
        kde_y[i] = density / (count * bandwidth);
    }
}

hala_viz_chart_t* hala_viz_violin_create(hala_viz_scene_t* scene) {
    return hala_viz_boxplot_create(scene);
}

hala_viz_error_t hala_viz_violin_set_data(
    hala_viz_chart_t* chart,
    const float** datasets,
    const size_t* dataset_sizes,
    const char** labels,
    size_t count,
    const hala_viz_violin_params_t* params)
{
    if (!chart || !datasets || !dataset_sizes || !params) {
        return HALA_VIZ_ERROR_INVALID_PARAM;
    }

    /* 对每个数据集绘制小提琴图 */
    for (size_t i = 0; i < count; i++) {
        const float* data = datasets[i];
        size_t n = dataset_sizes[i];

        /* 计算KDE */
        float* kde_x = (float*)malloc(params->kde_points * sizeof(float));
        float* kde_y = (float*)malloc(params->kde_points * sizeof(float));

        kernel_density_estimate(data, n, kde_x, kde_y, params->kde_points, params->bandwidth);

        /* 绘制小提琴形状 */
        // ... 绘制对称的KDE曲线 ...

        /* 可选：叠加箱线图 */
        if (params->show_box) {
            // ... 绘制箱线图 ...
        }

        free(kde_x);
        free(kde_y);
    }

    return HALA_VIZ_OK;
}

/* 热力图实现 */
hala_viz_chart_t* hala_viz_heatmap_create(hala_viz_scene_t* scene) {
    return hala_viz_boxplot_create(scene);
}

hala_viz_error_t hala_viz_heatmap_set_data(
    hala_viz_chart_t* chart,
    const float* data,
    size_t rows,
    size_t cols,
    const char** row_labels,
    const char** col_labels,
    const hala_viz_heatmap_params_t* params)
{
    if (!chart || !data || !params) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 找到数据范围 */
    float min_val = data[0], max_val = data[0];
    for (size_t i = 1; i < rows * cols; i++) {
        if (data[i] < min_val) min_val = data[i];
        if (data[i] > max_val) max_val = data[i];
    }

    /* 绘制热力图单元格 */
    float cell_size = 1.0f;

    for (size_t i = 0; i < rows; i++) {
        for (size_t j = 0; j < cols; j++) {
            float value = data[i * cols + j];

            /* 归一化值 */
            float t = (value - min_val) / (max_val - min_val);

            /* 颜色插值 */
            hala_viz_color_t color;
            color.r = params->color_min.r * (1.0f - t) + params->color_max.r * t;
            color.g = params->color_min.g * (1.0f - t) + params->color_max.g * t;
            color.b = params->color_min.b * (1.0f - t) + params->color_max.b * t;
            color.a = 1.0f;

            /* 绘制单元格 */
            hala_viz_rect_t cell = {
                j * (cell_size + params->cell_spacing),
                i * (cell_size + params->cell_spacing),
                cell_size, cell_size
            };

            // hala_viz_draw_rect(chart->scene, cell, color, color, 0.0f);

            /* 可选：显示数值 */
            if (params->show_values) {
                char text[32];
                snprintf(text, sizeof(text), "%.2f", value);
                hala_viz_point2d_t text_pos = {
                    cell.x + cell_size/2,
                    cell.y + cell_size/2
                };
                // hala_viz_draw_text(chart->scene, text, text_pos, ...);
            }
        }
    }

    return HALA_VIZ_OK;
}

/* 相关矩阵 */
static float calculate_correlation(const float* x, const float* y, size_t n) {
    float mean_x = 0.0f, mean_y = 0.0f;
    for (size_t i = 0; i < n; i++) {
        mean_x += x[i];
        mean_y += y[i];
    }
    mean_x /= n;
    mean_y /= n;

    float cov = 0.0f, var_x = 0.0f, var_y = 0.0f;
    for (size_t i = 0; i < n; i++) {
        float dx = x[i] - mean_x;
        float dy = y[i] - mean_y;
        cov += dx * dy;
        var_x += dx * dx;
        var_y += dy * dy;
    }

    return cov / sqrtf(var_x * var_y);
}

hala_viz_error_t hala_viz_correlation_matrix(
    hala_viz_scene_t* scene,
    const float** datasets,
    const size_t* dataset_sizes,
    const char** labels,
    size_t count,
    const hala_viz_heatmap_params_t* params)
{
    if (!scene || !datasets || !dataset_sizes) {
        return HALA_VIZ_ERROR_INVALID_PARAM;
    }

    /* 计算相关矩阵 */
    float* corr_matrix = (float*)malloc(count * count * sizeof(float));
    if (!corr_matrix) return HALA_VIZ_ERROR_OUT_OF_MEMORY;

    for (size_t i = 0; i < count; i++) {
        for (size_t j = 0; j < count; j++) {
            if (i == j) {
                corr_matrix[i * count + j] = 1.0f;
            } else {
                size_t n = (dataset_sizes[i] < dataset_sizes[j]) ?
                           dataset_sizes[i] : dataset_sizes[j];
                corr_matrix[i * count + j] = calculate_correlation(
                    datasets[i], datasets[j], n);
            }
        }
    }

    /* 创建热力图 */
    hala_viz_chart_t* chart = hala_viz_heatmap_create(scene);
    hala_viz_error_t result = hala_viz_heatmap_set_data(
        chart, corr_matrix, count, count, labels, labels, params);

    hala_viz_chart_destroy(chart);
    free(corr_matrix);

    return result;
}

/* 桑基图实现 */
hala_viz_chart_t* hala_viz_sankey_create(hala_viz_scene_t* scene) {
    return hala_viz_boxplot_create(scene);
}

hala_viz_error_t hala_viz_sankey_set_data(
    hala_viz_chart_t* chart,
    const hala_viz_sankey_node_t* nodes,
    size_t node_count,
    const hala_viz_sankey_link_t* links,
    size_t link_count)
{
    if (!chart || !nodes || !links) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 绘制节点 */
    for (size_t i = 0; i < node_count; i++) {
        // ... 绘制节点矩形 ...
    }

    /* 绘制连接（贝塞尔曲线） */
    for (size_t i = 0; i < link_count; i++) {
        // ... 绘制流动带 ...
    }

    return HALA_VIZ_OK;
}

void hala_viz_chart_destroy(hala_viz_chart_t* chart) {
    if (!chart) return;
    free(chart->data);
    free(chart);
}

hala_viz_error_t hala_viz_chart_render(hala_viz_chart_t* chart) {
    if (!chart) return HALA_VIZ_ERROR_INVALID_PARAM;
    return HALA_VIZ_OK;
}
