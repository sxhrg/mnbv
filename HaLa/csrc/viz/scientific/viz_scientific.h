/**
 * HaLa Scientific Visualization
 * 科学可视化模块：体渲染、等值面、流场、粒子追踪、切片
 */

#ifndef HALA_VIZ_SCIENTIFIC_H
#define HALA_VIZ_SCIENTIFIC_H

#include "../viz_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 体渲染方法 */
typedef enum {
    HALA_VIZ_VOLUME_RAYCASTING = 0,      /* 光线投射 */
    HALA_VIZ_VOLUME_TEXTURE_SLICING = 1, /* 纹理切片 */
    HALA_VIZ_VOLUME_SPLATTING = 2,       /* 点绘制 */
    HALA_VIZ_VOLUME_SHEAR_WARP = 3       /* 剪切变形 */
} hala_viz_volume_method_t;

/* 传输函数类型 */
typedef struct {
    float* values;        /* 数据值 */
    hala_viz_color_t* colors; /* 对应颜色 */
    float* opacities;     /* 对应不透明度 */
    size_t count;         /* 控制点数量 */
} hala_viz_transfer_function_t;

/* 体渲染参数 */
typedef struct {
    hala_viz_volume_method_t method;
    float sampling_rate;      /* 采样率 */
    float ambient;            /* 环境光 */
    float diffuse;            /* 漫反射 */
    float specular;           /* 镜面反射 */
    int enable_shading;       /* 启用光照 */
    int enable_gradient;      /* 启用梯度 */
} hala_viz_volume_params_t;

/* Marching Cubes参数 */
typedef struct {
    float isovalue;           /* 等值面值 */
    int smooth_normals;       /* 平滑法线 */
    int decimate;             /* 简化网格 */
    float decimation_ratio;   /* 简化比例 */
} hala_viz_isosurface_params_t;

/* 流线积分方法 */
typedef enum {
    HALA_VIZ_STREAMLINE_EULER = 0,
    HALA_VIZ_STREAMLINE_RK2 = 1,
    HALA_VIZ_STREAMLINE_RK4 = 2
} hala_viz_streamline_method_t;

/* 流线参数 */
typedef struct {
    hala_viz_streamline_method_t method;
    float step_size;          /* 步长 */
    int max_steps;            /* 最大步数 */
    float min_velocity;       /* 最小速度阈值 */
    int bidirectional;        /* 双向追踪 */
} hala_viz_streamline_params_t;

/* 粒子系统参数 */
typedef struct {
    size_t particle_count;    /* 粒子数量 */
    float particle_size;      /* 粒子大小 */
    float lifetime;           /* 生命周期 */
    int trail_length;         /* 轨迹长度 */
    hala_viz_color_t start_color;
    hala_viz_color_t end_color;
} hala_viz_particle_params_t;

/* 切片方向 */
typedef enum {
    HALA_VIZ_SLICE_X = 0,
    HALA_VIZ_SLICE_Y = 1,
    HALA_VIZ_SLICE_Z = 2,
    HALA_VIZ_SLICE_ARBITRARY = 3
} hala_viz_slice_direction_t;

/**
 * 创建传输函数
 */
hala_viz_transfer_function_t* hala_viz_transfer_function_create(size_t count);

/**
 * 销毁传输函数
 */
void hala_viz_transfer_function_destroy(hala_viz_transfer_function_t* tf);

/**
 * 设置传输函数控制点
 */
hala_viz_error_t hala_viz_transfer_function_set_point(
    hala_viz_transfer_function_t* tf,
    size_t index,
    float value,
    hala_viz_color_t color,
    float opacity);

/**
 * 从预设创建传输函数
 */
hala_viz_transfer_function_t* hala_viz_transfer_function_preset(const char* name);

/**
 * 高级体渲染
 */
hala_viz_error_t hala_viz_volume_render_advanced(
    hala_viz_volume_t* volume,
    const hala_viz_transfer_function_t* tf,
    const hala_viz_volume_params_t* params);

/**
 * Marching Cubes等值面提取
 */
hala_viz_mesh_t* hala_viz_marching_cubes(
    hala_viz_volume_t* volume,
    const hala_viz_isosurface_params_t* params);

/**
 * 多等值面提取
 */
hala_viz_error_t hala_viz_multi_isosurface(
    hala_viz_scene_t* scene,
    hala_viz_volume_t* volume,
    const float* isovalues,
    const hala_viz_color_t* colors,
    size_t count);

/**
 * 流线可视化
 */
hala_viz_error_t hala_viz_streamlines(
    hala_viz_scene_t* scene,
    const float* u_data,
    const float* v_data,
    const float* w_data,
    size_t width, size_t height, size_t depth,
    const hala_viz_point3d_t* seeds,
    size_t seed_count,
    const hala_viz_streamline_params_t* params);

/**
 * 流管可视化
 */
hala_viz_error_t hala_viz_streamtubes(
    hala_viz_scene_t* scene,
    const float* u_data,
    const float* v_data,
    const float* w_data,
    size_t width, size_t height, size_t depth,
    const hala_viz_point3d_t* seeds,
    size_t seed_count,
    float radius,
    const hala_viz_streamline_params_t* params);

/**
 * 流面可视化
 */
hala_viz_error_t hala_viz_streamsurface(
    hala_viz_scene_t* scene,
    const float* u_data,
    const float* v_data,
    const float* w_data,
    size_t width, size_t height, size_t depth,
    const hala_viz_point3d_t* seed_line_start,
    const hala_viz_point3d_t* seed_line_end,
    size_t seed_count,
    const hala_viz_streamline_params_t* params);

/**
 * 粒子追踪可视化
 */
hala_viz_error_t hala_viz_particle_system(
    hala_viz_scene_t* scene,
    const float* u_data,
    const float* v_data,
    const float* w_data,
    size_t width, size_t height, size_t depth,
    const hala_viz_particle_params_t* params);

/**
 * 创建切片
 */
hala_viz_error_t hala_viz_slice_volume(
    hala_viz_scene_t* scene,
    hala_viz_volume_t* volume,
    hala_viz_slice_direction_t direction,
    float position,
    const hala_viz_transfer_function_t* tf);

/**
 * 创建任意方向切片
 */
hala_viz_error_t hala_viz_slice_arbitrary(
    hala_viz_scene_t* scene,
    hala_viz_volume_t* volume,
    hala_viz_point3d_t origin,
    hala_viz_point3d_t normal,
    const hala_viz_transfer_function_t* tf);

/**
 * 多切片可视化
 */
hala_viz_error_t hala_viz_multi_slice(
    hala_viz_scene_t* scene,
    hala_viz_volume_t* volume,
    hala_viz_slice_direction_t direction,
    const float* positions,
    size_t count,
    const hala_viz_transfer_function_t* tf);

/**
 * 体数据梯度计算
 */
hala_viz_error_t hala_viz_volume_gradient(
    hala_viz_volume_t* volume,
    float* gradient_x,
    float* gradient_y,
    float* gradient_z);

/**
 * 体数据统计信息
 */
typedef struct {
    float min_value;
    float max_value;
    float mean;
    float std_dev;
    size_t* histogram;
    size_t histogram_bins;
} hala_viz_volume_stats_t;

hala_viz_error_t hala_viz_volume_compute_stats(
    hala_viz_volume_t* volume,
    hala_viz_volume_stats_t* stats);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_SCIENTIFIC_H */
