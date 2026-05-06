/**
 * HaLa Advanced 3D Visualization Implementation
 * 高级3D可视化实现：相机控制、PBR材质、光照
 */

#include "viz_3d_advanced.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* 相机状态 */
typedef struct {
    hala_viz_camera_params_t params;
    hala_viz_camera_control_t control_mode;
    hala_viz_orbit_params_t orbit;

    /* 变换矩阵 */
    float view_matrix[16];
    float projection_matrix[16];
} hala_viz_camera_state_t;

/* 矩阵辅助函数 */
static void matrix_identity(float* m) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void matrix_perspective(float* m, float fov, float aspect, float near, float far) {
    float f = 1.0f / tanf(fov * 0.5f * M_PI / 180.0f);
    memset(m, 0, 16 * sizeof(float));

    m[0] = f / aspect;
    m[5] = f;
    m[10] = (far + near) / (near - far);
    m[11] = -1.0f;
    m[14] = (2.0f * far * near) / (near - far);
}

static void matrix_look_at(float* m,
    float eye_x, float eye_y, float eye_z,
    float target_x, float target_y, float target_z,
    float up_x, float up_y, float up_z)
{
    /* 计算相机坐标系 */
    float forward_x = target_x - eye_x;
    float forward_y = target_y - eye_y;
    float forward_z = target_z - eye_z;

    float len = sqrtf(forward_x*forward_x + forward_y*forward_y + forward_z*forward_z);
    forward_x /= len;
    forward_y /= len;
    forward_z /= len;

    /* 右向量 = forward × up */
    float right_x = forward_y * up_z - forward_z * up_y;
    float right_y = forward_z * up_x - forward_x * up_z;
    float right_z = forward_x * up_y - forward_y * up_x;

    len = sqrtf(right_x*right_x + right_y*right_y + right_z*right_z);
    right_x /= len;
    right_y /= len;
    right_z /= len;

    /* 上向量 = right × forward */
    float new_up_x = right_y * forward_z - right_z * forward_y;
    float new_up_y = right_z * forward_x - right_x * forward_z;
    float new_up_z = right_x * forward_y - right_y * forward_x;

    /* 构建视图矩阵 */
    m[0] = right_x;   m[4] = right_y;   m[8] = right_z;    m[12] = -(right_x*eye_x + right_y*eye_y + right_z*eye_z);
    m[1] = new_up_x;  m[5] = new_up_y;  m[9] = new_up_z;   m[13] = -(new_up_x*eye_x + new_up_y*eye_y + new_up_z*eye_z);
    m[2] = -forward_x; m[6] = -forward_y; m[10] = -forward_z; m[14] = (forward_x*eye_x + forward_y*eye_y + forward_z*eye_z);
    m[3] = 0.0f;      m[7] = 0.0f;      m[11] = 0.0f;      m[15] = 1.0f;
}

/* 相机参数设置 */
hala_viz_error_t hala_viz_camera_set_params(
    hala_viz_camera_t* camera,
    const hala_viz_camera_params_t* params)
{
    if (!camera || !params) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_camera_state_t* state = (hala_viz_camera_state_t*)camera;
    // state->params = *params;

    /* 更新投影矩阵 */
    // if (params->type == HALA_VIZ_CAMERA_PERSPECTIVE) {
    //     matrix_perspective(state->projection_matrix, params->fov, aspect, params->near_plane, params->far_plane);
    // }

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_camera_set_orbit(
    hala_viz_camera_t* camera,
    const hala_viz_orbit_params_t* params)
{
    if (!camera || !params) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_camera_state_t* state = (hala_viz_camera_state_t*)camera;
    // state->orbit = *params;

    /* 更新视图矩阵 */
    float eye_x = params->target.x + params->distance * cosf(params->elevation) * cosf(params->azimuth);
    float eye_y = params->target.y + params->distance * sinf(params->elevation);
    float eye_z = params->target.z + params->distance * cosf(params->elevation) * sinf(params->azimuth);

    // matrix_look_at(state->view_matrix, eye_x, eye_y, eye_z, params->target.x, params->target.y, params->target.z, 0, 1, 0);

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_camera_rotate(
    hala_viz_camera_t* camera,
    float delta_azimuth,
    float delta_elevation)
{
    if (!camera) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_camera_state_t* state = (hala_viz_camera_state_t*)camera;
    // state->orbit.azimuth += delta_azimuth;
    // state->orbit.elevation += delta_elevation;

    /* 限制仰角 */
    // if (state->orbit.elevation < state->orbit.min_elevation) {
    //     state->orbit.elevation = state->orbit.min_elevation;
    // }
    // if (state->orbit.elevation > state->orbit.max_elevation) {
    //     state->orbit.elevation = state->orbit.max_elevation;
    // }

    // return hala_viz_camera_set_orbit(camera, &state->orbit);
    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_camera_zoom(
    hala_viz_camera_t* camera,
    float delta)
{
    if (!camera) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_camera_state_t* state = (hala_viz_camera_state_t*)camera;
    // state->orbit.distance += delta;

    /* 限制距离 */
    // if (state->orbit.distance < state->orbit.min_distance) {
    //     state->orbit.distance = state->orbit.min_distance;
    // }
    // if (state->orbit.distance > state->orbit.max_distance) {
    //     state->orbit.distance = state->orbit.max_distance;
    // }

    // return hala_viz_camera_set_orbit(camera, &state->orbit);
    return HALA_VIZ_OK;
}

/* 3D散点图 */
hala_viz_error_t hala_viz_scatter3d(
    hala_viz_scene_t* scene,
    const float* x_data,
    const float* y_data,
    const float* z_data,
    const hala_viz_color_t* colors,
    const float* sizes,
    size_t count,
    const hala_viz_scatter3d_params_t* params)
{
    if (!scene || !x_data || !y_data || !z_data) {
        return HALA_VIZ_ERROR_INVALID_PARAM;
    }

    for (size_t i = 0; i < count; i++) {
        hala_viz_point3d_t pos = {x_data[i], y_data[i], z_data[i]};
        hala_viz_color_t color = colors ? colors[i] : (hala_viz_color_t){0.5f, 0.5f, 1.0f, 1.0f};
        float size = sizes ? sizes[i] : params->point_size;

        if (params->use_spheres) {
            /* 绘制球体 */
            // hala_viz_mesh_t* sphere = hala_viz_mesh3d_create_sphere(scene, size, 16, 16);
            // hala_viz_mesh_set_position(sphere, pos);
            // hala_viz_mesh_set_color(sphere, color);
        } else {
            /* 绘制点精灵 */
            // hala_viz_draw_point3d(scene, pos, color, size);
        }
    }

    return HALA_VIZ_OK;
}

/* 3D曲面 */
hala_viz_error_t hala_viz_surface3d_function(
    hala_viz_scene_t* scene,
    float (*func)(float x, float y, void* user_data),
    void* user_data,
    float x_min, float x_max,
    float y_min, float y_max,
    size_t x_samples,
    size_t y_samples,
    const hala_viz_surface_params_t* params)
{
    if (!scene || !func || !params) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 生成网格顶点 */
    size_t vertex_count = x_samples * y_samples;
    float* vertices = (float*)malloc(vertex_count * 3 * sizeof(float));
    float* z_values = (float*)malloc(vertex_count * sizeof(float));

    if (!vertices || !z_values) {
        free(vertices);
        free(z_values);
        return HALA_VIZ_ERROR_OUT_OF_MEMORY;
    }

    float x_step = (x_max - x_min) / (x_samples - 1);
    float y_step = (y_max - y_min) / (y_samples - 1);

    for (size_t j = 0; j < y_samples; j++) {
        for (size_t i = 0; i < x_samples; i++) {
            float x = x_min + i * x_step;
            float y = y_min + j * y_step;
            float z = func(x, y, user_data);

            size_t idx = j * x_samples + i;
            vertices[idx * 3 + 0] = x;
            vertices[idx * 3 + 1] = y;
            vertices[idx * 3 + 2] = z;
            z_values[idx] = z;
        }
    }

    /* 生成索引 */
    size_t index_count = (x_samples - 1) * (y_samples - 1) * 6;
    uint32_t* indices = (uint32_t*)malloc(index_count * sizeof(uint32_t));

    size_t idx = 0;
    for (size_t j = 0; j < y_samples - 1; j++) {
        for (size_t i = 0; i < x_samples - 1; i++) {
            uint32_t v0 = j * x_samples + i;
            uint32_t v1 = v0 + 1;
            uint32_t v2 = v0 + x_samples;
            uint32_t v3 = v2 + 1;

            indices[idx++] = v0;
            indices[idx++] = v2;
            indices[idx++] = v1;

            indices[idx++] = v1;
            indices[idx++] = v2;
            indices[idx++] = v3;
        }
    }

    /* 创建网格 */
    hala_viz_mesh_t* mesh = hala_viz_mesh_create(scene);
    hala_viz_mesh_set_vertices(mesh, vertices, vertex_count);
    hala_viz_mesh_set_indices(mesh, indices, index_count);

    /* 设置着色模式 */
    if (params->wireframe) {
        hala_viz_mesh_set_shading(mesh, HALA_VIZ_SHADING_WIREFRAME);
    } else {
        hala_viz_mesh_set_shading(mesh, HALA_VIZ_SHADING_SMOOTH);
    }

    free(vertices);
    free(z_values);
    free(indices);

    return HALA_VIZ_OK;
}

/* 几何体创建 */
hala_viz_mesh_t* hala_viz_mesh3d_create_sphere(
    hala_viz_scene_t* scene,
    float radius,
    int segments,
    int rings)
{
    if (!scene || radius <= 0.0f || segments < 3 || rings < 2) return NULL;

    hala_viz_mesh_t* mesh = hala_viz_mesh_create(scene);
    if (!mesh) return NULL;

    /* 生成球体顶点 */
    size_t vertex_count = (rings + 1) * (segments + 1);
    float* vertices = (float*)malloc(vertex_count * 3 * sizeof(float));

    size_t idx = 0;
    for (int r = 0; r <= rings; r++) {
        float phi = M_PI * r / rings;
        for (int s = 0; s <= segments; s++) {
            float theta = 2.0f * M_PI * s / segments;

            float x = radius * sinf(phi) * cosf(theta);
            float y = radius * cosf(phi);
            float z = radius * sinf(phi) * sinf(theta);

            vertices[idx++] = x;
            vertices[idx++] = y;
            vertices[idx++] = z;
        }
    }

    /* 生成索引 */
    size_t index_count = rings * segments * 6;
    uint32_t* indices = (uint32_t*)malloc(index_count * sizeof(uint32_t));

    idx = 0;
    for (int r = 0; r < rings; r++) {
        for (int s = 0; s < segments; s++) {
            uint32_t v0 = r * (segments + 1) + s;
            uint32_t v1 = v0 + 1;
            uint32_t v2 = v0 + (segments + 1);
            uint32_t v3 = v2 + 1;

            indices[idx++] = v0;
            indices[idx++] = v2;
            indices[idx++] = v1;

            indices[idx++] = v1;
            indices[idx++] = v2;
            indices[idx++] = v3;
        }
    }

    hala_viz_mesh_set_vertices(mesh, vertices, vertex_count);
    hala_viz_mesh_set_indices(mesh, indices, index_count);

    free(vertices);
    free(indices);

    return mesh;
}

hala_viz_mesh_t* hala_viz_mesh3d_create_box(
    hala_viz_scene_t* scene,
    float width, float height, float depth)
{
    if (!scene) return NULL;

    hala_viz_mesh_t* mesh = hala_viz_mesh_create(scene);
    if (!mesh) return NULL;

    float w = width / 2.0f;
    float h = height / 2.0f;
    float d = depth / 2.0f;

    float vertices[] = {
        -w, -h, -d,  w, -h, -d,  w,  h, -d, -w,  h, -d, /* 前面 */
        -w, -h,  d,  w, -h,  d,  w,  h,  d, -w,  h,  d, /* 后面 */
    };

    uint32_t indices[] = {
        0, 1, 2, 2, 3, 0, /* 前 */
        4, 5, 6, 6, 7, 4, /* 后 */
        0, 4, 7, 7, 3, 0, /* 左 */
        1, 5, 6, 6, 2, 1, /* 右 */
        3, 2, 6, 6, 7, 3, /* 上 */
        0, 1, 5, 5, 4, 0  /* 下 */
    };

    hala_viz_mesh_set_vertices(mesh, vertices, 8);
    hala_viz_mesh_set_indices(mesh, indices, 36);

    return mesh;
}

/* PBR材质 */
hala_viz_pbr_material_t* hala_viz_pbr_material_create(void) {
    hala_viz_pbr_material_t* material = (hala_viz_pbr_material_t*)malloc(sizeof(hala_viz_pbr_material_t));
    if (!material) return NULL;

    material->albedo = (hala_viz_color_t){1.0f, 1.0f, 1.0f, 1.0f};
    material->metallic = 0.0f;
    material->roughness = 0.5f;
    material->ao = 1.0f;
    material->albedo_map = NULL;
    material->normal_map = NULL;
    material->metallic_map = NULL;
    material->roughness_map = NULL;
    material->ao_map = NULL;

    return material;
}

void hala_viz_pbr_material_destroy(hala_viz_pbr_material_t* material) {
    if (!material) return;
    free(material);
}

/* 光照 */
hala_viz_error_t hala_viz_add_directional_light(
    hala_viz_scene_t* scene,
    hala_viz_point3d_t direction,
    hala_viz_color_t color,
    float intensity)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    hala_viz_light_t light;
    light.type = HALA_VIZ_LIGHT_DIRECTIONAL;
    light.direction = direction;
    light.color = color;
    light.intensity = intensity;

    // return hala_viz_renderer_add_light(renderer, &light);
    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_add_point_light(
    hala_viz_scene_t* scene,
    hala_viz_point3d_t position,
    hala_viz_color_t color,
    float intensity,
    float range)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    hala_viz_light_t light;
    light.type = HALA_VIZ_LIGHT_POINT;
    light.position = position;
    light.color = color;
    light.intensity = intensity;
    light.range = range;

    // return hala_viz_renderer_add_light(renderer, &light);
    return HALA_VIZ_OK;
}

/* 后处理效果 */
hala_viz_error_t hala_viz_enable_ssao(
    hala_viz_scene_t* scene,
    float radius,
    float bias)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;
    /* 实现SSAO */
    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_enable_bloom(
    hala_viz_scene_t* scene,
    float threshold,
    float intensity)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;
    /* 实现Bloom效果 */
    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_set_tonemapping(
    hala_viz_scene_t* scene,
    hala_viz_tonemap_t tonemap,
    float exposure)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;
    /* 设置色调映射 */
    return HALA_VIZ_OK;
}
