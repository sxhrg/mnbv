/**
 * HaLa 3D Visualization
 * 3D可视化模块：点云、网格、体渲染、流线
 */

#ifndef HALA_VIZ_3D_H
#define HALA_VIZ_3D_H

#include "../viz_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 3D网格对象 */
typedef struct hala_viz_mesh hala_viz_mesh_t;

/* 点云对象 */
typedef struct hala_viz_pointcloud hala_viz_pointcloud_t;

/* 体数据对象 */
typedef struct hala_viz_volume hala_viz_volume_t;

/* 流线对象 */
typedef struct hala_viz_streamline hala_viz_streamline_t;

/* 着色模式 */
typedef enum {
    HALA_VIZ_SHADING_FLAT = 0,
    HALA_VIZ_SHADING_SMOOTH = 1,
    HALA_VIZ_SHADING_WIREFRAME = 2
} hala_viz_shading_t;

/**
 * 绘制3D点
 */
hala_viz_error_t hala_viz_draw_point3d(hala_viz_scene_t* scene,
                                        hala_viz_point3d_t point,
                                        hala_viz_color_t color,
                                        float size);

/**
 * 绘制3D线段
 */
hala_viz_error_t hala_viz_draw_line3d(hala_viz_scene_t* scene,
                                       hala_viz_point3d_t start,
                                       hala_viz_point3d_t end,
                                       hala_viz_color_t color,
                                       float width);

/**
 * 创建网格
 */
hala_viz_mesh_t* hala_viz_mesh_create(hala_viz_scene_t* scene);

/**
 * 销毁网格
 */
void hala_viz_mesh_destroy(hala_viz_mesh_t* mesh);

/**
 * 设置网格顶点
 */
hala_viz_error_t hala_viz_mesh_set_vertices(hala_viz_mesh_t* mesh,
                                             const float* vertices,
                                             size_t vertex_count);

/**
 * 设置网格索引
 */
hala_viz_error_t hala_viz_mesh_set_indices(hala_viz_mesh_t* mesh,
                                            const uint32_t* indices,
                                            size_t index_count);

/**
 * 设置网格法线
 */
hala_viz_error_t hala_viz_mesh_set_normals(hala_viz_mesh_t* mesh,
                                            const float* normals,
                                            size_t normal_count);

/**
 * 设置网格颜色
 */
hala_viz_error_t hala_viz_mesh_set_colors(hala_viz_mesh_t* mesh,
                                           const float* colors,
                                           size_t color_count);

/**
 * 设置网格着色模式
 */
hala_viz_error_t hala_viz_mesh_set_shading(hala_viz_mesh_t* mesh,
                                            hala_viz_shading_t shading);

/**
 * 渲染网格
 */
hala_viz_error_t hala_viz_mesh_render(hala_viz_mesh_t* mesh);

/**
 * 创建点云
 */
hala_viz_pointcloud_t* hala_viz_pointcloud_create(hala_viz_scene_t* scene);

/**
 * 销毁点云
 */
void hala_viz_pointcloud_destroy(hala_viz_pointcloud_t* pc);

/**
 * 设置点云数据
 */
hala_viz_error_t hala_viz_pointcloud_set_points(hala_viz_pointcloud_t* pc,
                                                 const float* points,
                                                 size_t point_count);

/**
 * 设置点云颜色
 */
hala_viz_error_t hala_viz_pointcloud_set_colors(hala_viz_pointcloud_t* pc,
                                                 const float* colors,
                                                 size_t color_count);

/**
 * 设置点大小
 */
hala_viz_error_t hala_viz_pointcloud_set_point_size(hala_viz_pointcloud_t* pc,
                                                     float size);

/**
 * 渲染点云
 */
hala_viz_error_t hala_viz_pointcloud_render(hala_viz_pointcloud_t* pc);

/**
 * 创建体数据
 */
hala_viz_volume_t* hala_viz_volume_create(hala_viz_scene_t* scene);

/**
 * 销毁体数据
 */
void hala_viz_volume_destroy(hala_viz_volume_t* volume);

/**
 * 设置体数据
 */
hala_viz_error_t hala_viz_volume_set_data(hala_viz_volume_t* volume,
                                           const float* data,
                                           size_t width,
                                           size_t height,
                                           size_t depth);

/**
 * 设置传输函数
 */
hala_viz_error_t hala_viz_volume_set_transfer_function(hala_viz_volume_t* volume,
                                                        const hala_viz_color_t* colors,
                                                        const float* alphas,
                                                        size_t count);

/**
 * 体渲染
 */
hala_viz_error_t hala_viz_volume_render(hala_viz_volume_t* volume);

/**
 * 提取等值面
 */
hala_viz_mesh_t* hala_viz_isosurface(hala_viz_volume_t* volume, float isovalue);

/**
 * 创建切片
 */
hala_viz_error_t hala_viz_slice(hala_viz_scene_t* scene,
                                 hala_viz_volume_t* volume,
                                 hala_viz_point3d_t origin,
                                 hala_viz_point3d_t normal);

/**
 * 创建流线
 */
hala_viz_streamline_t* hala_viz_streamline_create(hala_viz_scene_t* scene);

/**
 * 销毁流线
 */
void hala_viz_streamline_destroy(hala_viz_streamline_t* streamline);

/**
 * 设置向量场
 */
hala_viz_error_t hala_viz_streamline_set_field(hala_viz_streamline_t* streamline,
                                                const float* u_data,
                                                const float* v_data,
                                                const float* w_data,
                                                size_t width,
                                                size_t height,
                                                size_t depth);

/**
 * 设置种子点
 */
hala_viz_error_t hala_viz_streamline_set_seeds(hala_viz_streamline_t* streamline,
                                                const hala_viz_point3d_t* seeds,
                                                size_t seed_count);

/**
 * 计算并渲染流线
 */
hala_viz_error_t hala_viz_streamline_render(hala_viz_streamline_t* streamline);

/**
 * 粒子追踪
 */
hala_viz_error_t hala_viz_particle_trace(hala_viz_scene_t* scene,
                                          const float* u_data,
                                          const float* v_data,
                                          const float* w_data,
                                          size_t width,
                                          size_t height,
                                          size_t depth,
                                          const hala_viz_point3d_t* particles,
                                          size_t particle_count,
                                          float dt,
                                          size_t steps);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_3D_H */
