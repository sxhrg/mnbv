/**
 * HaLa Statistical Charts
 * 统计图表模块：箱线图、小提琴图、热力图、散点图矩阵、平行坐标、桑基图
 */

#ifndef HALA_VIZ_CHARTS_H
#define HALA_VIZ_CHARTS_H

#include "../viz_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 图表对象 */
typedef struct hala_viz_chart hala_viz_chart_t;

/* 箱线图数据 */
typedef struct {
    float min;
    float q1;      /* 第一四分位数 */
    float median;
    float q3;      /* 第三四分位数 */
    float max;
    float* outliers;
    size_t outlier_count;
} hala_viz_boxplot_data_t;

/* 小提琴图参数 */
typedef struct {
    int show_box;          /* 显示箱线图 */
    int show_median;       /* 显示中位数 */
    int show_mean;         /* 显示均值 */
    float bandwidth;       /* 核密度估计带宽 */
    int kde_points;        /* KDE采样点数 */
} hala_viz_violin_params_t;

/* 热力图参数 */
typedef struct {
    hala_viz_color_t color_min;
    hala_viz_color_t color_max;
    int show_values;       /* 显示数值 */
    int show_colorbar;     /* 显示色条 */
    float cell_spacing;    /* 单元格间距 */
} hala_viz_heatmap_params_t;

/* 散点图矩阵参数 */
typedef struct {
    int show_diagonal;     /* 对角线显示直方图 */
    int show_correlation;  /* 显示相关系数 */
    float point_size;
    float alpha;           /* 透明度 */
} hala_viz_scattermatrix_params_t;

/* 平行坐标参数 */
typedef struct {
    int normalize;         /* 归一化坐标轴 */
    float line_width;
    float alpha;
    int show_axes_labels;
} hala_viz_parallel_params_t;

/* 桑基图节点 */
typedef struct {
    const char* name;
    hala_viz_color_t color;
    float x;               /* 归一化位置 0-1 */
} hala_viz_sankey_node_t;

/* 桑基图连接 */
typedef struct {
    size_t source;         /* 源节点索引 */
    size_t target;         /* 目标节点索引 */
    float value;           /* 流量值 */
    hala_viz_color_t color;
} hala_viz_sankey_link_t;

/**
 * 创建箱线图
 */
hala_viz_chart_t* hala_viz_boxplot_create(hala_viz_scene_t* scene);

/**
 * 设置箱线图数据
 */
hala_viz_error_t hala_viz_boxplot_set_data(
    hala_viz_chart_t* chart,
    const hala_viz_boxplot_data_t* data,
    const char** labels,
    size_t count);

/**
 * 从原始数据计算箱线图
 */
hala_viz_error_t hala_viz_boxplot_from_raw(
    hala_viz_chart_t* chart,
    const float** datasets,
    const size_t* dataset_sizes,
    const char** labels,
    size_t count);

/**
 * 创建小提琴图
 */
hala_viz_chart_t* hala_viz_violin_create(hala_viz_scene_t* scene);

/**
 * 设置小提琴图数据
 */
hala_viz_error_t hala_viz_violin_set_data(
    hala_viz_chart_t* chart,
    const float** datasets,
    const size_t* dataset_sizes,
    const char** labels,
    size_t count,
    const hala_viz_violin_params_t* params);

/**
 * 创建热力图
 */
hala_viz_chart_t* hala_viz_heatmap_create(hala_viz_scene_t* scene);

/**
 * 设置热力图数据
 */
hala_viz_error_t hala_viz_heatmap_set_data(
    hala_viz_chart_t* chart,
    const float* data,
    size_t rows,
    size_t cols,
    const char** row_labels,
    const char** col_labels,
    const hala_viz_heatmap_params_t* params);

/**
 * 创建相关矩阵热力图
 */
hala_viz_error_t hala_viz_correlation_matrix(
    hala_viz_scene_t* scene,
    const float** datasets,
    const size_t* dataset_sizes,
    const char** labels,
    size_t count,
    const hala_viz_heatmap_params_t* params);

/**
 * 创建散点图矩阵
 */
hala_viz_chart_t* hala_viz_scattermatrix_create(hala_viz_scene_t* scene);

/**
 * 设置散点图矩阵数据
 */
hala_viz_error_t hala_viz_scattermatrix_set_data(
    hala_viz_chart_t* chart,
    const float** variables,
    const char** var_names,
    size_t var_count,
    size_t sample_count,
    const hala_viz_scattermatrix_params_t* params);

/**
 * 创建平行坐标图
 */
hala_viz_chart_t* hala_viz_parallel_create(hala_viz_scene_t* scene);

/**
 * 设置平行坐标数据
 */
hala_viz_error_t hala_viz_parallel_set_data(
    hala_viz_chart_t* chart,
    const float** variables,
    const char** var_names,
    size_t var_count,
    size_t sample_count,
    const float* colors,  /* 每个样本的颜色值 */
    const hala_viz_parallel_params_t* params);

/**
 * 创建桑基图
 */
hala_viz_chart_t* hala_viz_sankey_create(hala_viz_scene_t* scene);

/**
 * 设置桑基图数据
 */
hala_viz_error_t hala_viz_sankey_set_data(
    hala_viz_chart_t* chart,
    const hala_viz_sankey_node_t* nodes,
    size_t node_count,
    const hala_viz_sankey_link_t* links,
    size_t link_count);

/**
 * 创建树状图
 */
hala_viz_chart_t* hala_viz_dendrogram_create(hala_viz_scene_t* scene);

/**
 * 设置树状图数据（层次聚类）
 */
hala_viz_error_t hala_viz_dendrogram_set_data(
    hala_viz_chart_t* chart,
    const float* distance_matrix,
    size_t n,
    const char** labels);

/**
 * 创建雷达图
 */
hala_viz_chart_t* hala_viz_radar_create(hala_viz_scene_t* scene);

/**
 * 设置雷达图数据
 */
hala_viz_error_t hala_viz_radar_set_data(
    hala_viz_chart_t* chart,
    const float** datasets,
    const char** dataset_labels,
    size_t dataset_count,
    const char** axis_labels,
    size_t axis_count);

/**
 * 创建和弦图
 */
hala_viz_chart_t* hala_viz_chord_create(hala_viz_scene_t* scene);

/**
 * 设置和弦图数据
 */
hala_viz_error_t hala_viz_chord_set_data(
    hala_viz_chart_t* chart,
    const float* matrix,
    size_t n,
    const char** labels,
    const hala_viz_color_t* colors);

/**
 * 渲染图表
 */
hala_viz_error_t hala_viz_chart_render(hala_viz_chart_t* chart);

/**
 * 销毁图表
 */
void hala_viz_chart_destroy(hala_viz_chart_t* chart);

/**
 * 设置图表标题
 */
hala_viz_error_t hala_viz_chart_set_title(
    hala_viz_chart_t* chart,
    const char* title);

/**
 * 设置图表图例
 */
hala_viz_error_t hala_viz_chart_set_legend(
    hala_viz_chart_t* chart,
    const char** labels,
    const hala_viz_color_t* colors,
    size_t count);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_CHARTS_H */
