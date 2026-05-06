/**
 * HaLa Advanced 3D Visualization
 * 高级3D可视化：增强的3D图表、光照、材质、相机控制
 */

#ifndef HALA_VIZ_3D_ADVANCED_H
#define HALA_VIZ_3D_ADVANCED_H

#include "../viz_core.h"
#include "../render/viz_render.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 相机类型 */
typedef enum {
    HALA_VIZ_CAMERA_PERSPECTIVE = 0,
    HALA_VIZ_CAMERA_ORTHOGRAPHIC = 1
} hala_viz_camera_type_t;

/* 相机控制模式 */
typedef enum {
    HALA_VIZ_CAMERA_ORBIT = 0,      /* 轨道控制 */
    HALA_VIZ_CAMERA_FLY = 1,        /* 飞行控制 */
    HALA_VIZ_CAMERA_FIRST_PERSON = 2 /* 第一人称 */
} hala_viz_camera_control_t;

/* 相机参数 */
typedef struct {
    hala_viz_camera_type_t type;
    float fov;             /* 视场角（透视） */
    float near_plane;
    float far_plane;
    float ortho_size;      /* 正交大小 */
} hala_viz_camera_params_t;

/* 轨道控制参数 */
typedef struct {
    hala_viz_point3d_t target;
    float distance;
    float azimuth;         /* 方位角 */
    float elevation;       /* 仰角 */
    float min_distance;
    float max_distance;
    float min_elevation;
    float max_elevation;
} hala_viz_orbit_params_t;

/* 3D散点图参数 */
typedef struct {
    float point_size;
    int use_spheres;       /* 使用球体而非点精灵 */
    int enable_depth_test;
    float alpha;
} hala_viz_scatter3d_params_t;

/* 3D曲面类型 */
typedef enum {
    HALA_VIZ_SURFACE_FUNCTION = 0,  /* z = f(x,y) */
    HALA_VIZ_SURFACE_PARAMETRIC = 1, /* 参数曲面 */
    HALA_VIZ_SURFACE_MESH = 2       /* 网格曲面 */
} hala_viz_surface_type_t;

/* 3D曲面参数 */
typedef struct {
    hala_viz_surface_type_t type;
    int wireframe;
    int show_edges;
    float edge_width;
    hala_viz_color_t edge_color;
    int colormap;          /* 颜色映射 */
} hala_viz_surface_params_t;

/* 光照模型 */
typedef enum {
    HALA_VIZ_LIGHTING_PHONG = 0,
    HALA_VIZ_LIGHTING_BLINN_PHONG = 1,
    HALA_VIZ_LIGHTING_PBR = 2       /* 基于物理的渲染 */
} hala_viz_lighting_model_t;

/* PBR材质参数 */
typedef struct {
    hala_viz_color_t albedo;
    float metallic;
    float roughness;
    float ao;              /* 环境光遮蔽 */
    hala_viz_texture_t* albedo_map;
    hala_viz_texture_t* normal_map;
    hala_viz_texture_t* metallic_map;
    hala_viz_texture_t* roughness_map;
    hala_viz_texture_t* ao_map;
} hala_viz_pbr_material_t;

/* 环境光照 */
typedef struct {
    hala_viz_color_t ambient;
    hala_viz_texture_t* skybox;
    hala_viz_texture_t* irradiance_map;
    hala_viz_texture_t* prefilter_map;
    hala_viz_texture_t* brdf_lut;
} hala_viz_environment_t;

/**
 * 设置相机参数
 */
hala_viz_error_t hala_viz_camera_set_params(
    hala_viz_camera_t* camera,
    const hala_viz_camera_params_t* params);

/**
 * 设置相机控制模式
 */
hala_viz_error_t hala_viz_camera_set_control(
    hala_viz_camera_t* camera,
    hala_viz_camera_control_t control);

/**
 * 设置轨道控制参数
 */
hala_viz_error_t hala_viz_camera_set_orbit(
    hala_viz_camera_t* camera,
    const hala_viz_orbit_params_t* params);

/**
 * 相机旋转
 */
hala_viz_error_t hala_viz_camera_rotate(
    hala_viz_camera_t* camera,
    float delta_azimuth,
    float delta_elevation);

/**
 * 相机缩放
 */
hala_viz_error_t hala_viz_camera_zoom(
    hala_viz_camera_t* camera,
    float delta);

/**
 * 相机平移
 */
hala_viz_error_t hala_viz_camera_pan(
    hala_viz_camera_t* camera,
    float delta_x,
    float delta_y);

/**
 * 创建3D散点图
 */
hala_viz_error_t hala_viz_scatter3d(
    hala_viz_scene_t* scene,
    const float* x_data,
    const float* y_data,
    const float* z_data,
    const hala_viz_color_t* colors,
    const float* sizes,
    size_t count,
    const hala_viz_scatter3d_params_t* params);

/**
 * 创建3D曲面（函数）
 */
hala_viz_error_t hala_viz_surface3d_function(
    hala_viz_scene_t* scene,
    float (*func)(float x, float y, void* user_data),
    void* user_data,
    float x_min, float x_max,
    float y_min, float y_max,
    size_t x_samples,
    size_t y_samples,
    const hala_viz_surface_params_t* params);

/**
 * 创建3D曲面（数据）
 */
hala_viz_error_t hala_viz_surface3d_data(
    hala_viz_scene_t* scene,
    const float* x_data,
    const float* y_data,
    const float* z_data,
    size_t width,
    size_t height,
    const hala_viz_surface_params_t* params);

/**
 * 创建参数曲面
 */
hala_viz_error_t hala_viz_surface3d_parametric(
    hala_viz_scene_t* scene,
    void (*func)(float u, float v, float* x, float* y, float* z, void* user_data),
    void* user_data,
    float u_min, float u_max,
    float v_min, float v_max,
    size_t u_samples,
    size_t v_samples,
    const hala_viz_surface_params_t* params);

/**
 * 创建3D网格
 */
hala_viz_mesh_t* hala_viz_mesh3d_create_box(
    hala_viz_scene_t* scene,
    float width, float height, float depth);

hala_viz_mesh_t* hala_viz_mesh3d_create_sphere(
    hala_viz_scene_t* scene,
    float radius,
    int segments,
    int rings);

hala_viz_mesh_t* hala_viz_mesh3d_create_cylinder(
    hala_viz_scene_t* scene,
    float radius,
    float height,
    int segments);

hala_viz_mesh_t* hala_viz_mesh3d_create_cone(
    hala_viz_scene_t* scene,
    float radius,
    float height,
    int segments);

hala_viz_mesh_t* hala_viz_mesh3d_create_torus(
    hala_viz_scene_t* scene,
    float major_radius,
    float minor_radius,
    int major_segments,
    int minor_segments);

/**
 * 设置光照模型
 */
hala_viz_error_t hala_viz_set_lighting_model(
    hala_viz_renderer_t* renderer,
    hala_viz_lighting_model_t model);

/**
 * 创建PBR材质
 */
hala_viz_pbr_material_t* hala_viz_pbr_material_create(void);

/**
 * 销毁PBR材质
 */
void hala_viz_pbr_material_destroy(hala_viz_pbr_material_t* material);

/**
 * 设置PBR材质
 */
hala_viz_error_t hala_viz_mesh_set_pbr_material(
    hala_viz_mesh_t* mesh,
    const hala_viz_pbr_material_t* material);

/**
 * 创建环境光照
 */
hala_viz_environment_t* hala_viz_environment_create(void);

/**
 * 销毁环境光照
 */
void hala_viz_environment_destroy(hala_viz_environment_t* env);

/**
 * 从HDR图像加载环境
 */
hala_viz_error_t hala_viz_environment_load_hdr(
    hala_viz_environment_t* env,
    const char* filename);

/**
 * 设置场景环境
 */
hala_viz_error_t hala_viz_scene_set_environment(
    hala_viz_scene_t* scene,
    const hala_viz_environment_t* env);

/**
 * 添加方向光
 */
hala_viz_error_t hala_viz_add_directional_light(
    hala_viz_scene_t* scene,
    hala_viz_point3d_t direction,
    hala_viz_color_t color,
    float intensity);

/**
 * 添加点光源
 */
hala_viz_error_t hala_viz_add_point_light(
    hala_viz_scene_t* scene,
    hala_viz_point3d_t position,
    hala_viz_color_t color,
    float intensity,
    float range);

/**
 * 添加聚光灯
 */
hala_viz_error_t hala_viz_add_spot_light(
    hala_viz_scene_t* scene,
    hala_viz_point3d_t position,
    hala_viz_point3d_t direction,
    hala_viz_color_t color,
    float intensity,
    float inner_angle,
    float outer_angle);

/**
 * 启用阴影
 */
hala_viz_error_t hala_viz_enable_shadows(
    hala_viz_scene_t* scene,
    int shadow_map_size);

/**
 * 启用环境光遮蔽
 */
hala_viz_error_t hala_viz_enable_ssao(
    hala_viz_scene_t* scene,
    float radius,
    float bias);

/**
 * 启用抗锯齿
 */
hala_viz_error_t hala_viz_enable_antialiasing(
    hala_viz_scene_t* scene,
    int samples);

/**
 * 启用景深
 */
hala_viz_error_t hala_viz_enable_depth_of_field(
    hala_viz_scene_t* scene,
    float focus_distance,
    float aperture);

/**
 * 启用辉光效果
 */
hala_viz_error_t hala_viz_enable_bloom(
    hala_viz_scene_t* scene,
    float threshold,
    float intensity);

/**
 * 设置色调映射
 */
typedef enum {
    HALA_VIZ_TONEMAP_LINEAR = 0,
    HALA_VIZ_TONEMAP_REINHARD = 1,
    HALA_VIZ_TONEMAP_ACES = 2,
    HALA_VIZ_TONEMAP_UNCHARTED2 = 3
} hala_viz_tonemap_t;

hala_viz_error_t hala_viz_set_tonemapping(
    hala_viz_scene_t* scene,
    hala_viz_tonemap_t tonemap,
    float exposure);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_3D_ADVANCED_H */
