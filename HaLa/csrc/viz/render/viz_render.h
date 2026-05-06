/**
 * HaLa Rendering Backend
 * 渲染后端：Direct3D/Direct2D、OpenGL、软件光栅化
 */

#ifndef HALA_VIZ_RENDER_H
#define HALA_VIZ_RENDER_H

#include "../viz_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 渲染器接口 */
typedef struct hala_viz_renderer hala_viz_renderer_t;

/* 纹理对象 */
typedef struct hala_viz_texture hala_viz_texture_t;

/* 着色器对象 */
typedef struct hala_viz_shader hala_viz_shader_t;

/* 帧缓冲对象 */
typedef struct hala_viz_framebuffer hala_viz_framebuffer_t;

/* 光照类型 */
typedef enum {
    HALA_VIZ_LIGHT_DIRECTIONAL = 0,
    HALA_VIZ_LIGHT_POINT = 1,
    HALA_VIZ_LIGHT_SPOT = 2
} hala_viz_light_type_t;

/* 光照对象 */
typedef struct {
    hala_viz_light_type_t type;
    hala_viz_point3d_t position;
    hala_viz_point3d_t direction;
    hala_viz_color_t color;
    float intensity;
    float range;
} hala_viz_light_t;

/* 材质属性 */
typedef struct {
    hala_viz_color_t ambient;
    hala_viz_color_t diffuse;
    hala_viz_color_t specular;
    float shininess;
    float metallic;
    float roughness;
} hala_viz_material_t;

/**
 * 创建渲染器
 */
hala_viz_renderer_t* hala_viz_renderer_create(hala_viz_context_t* ctx);

/**
 * 销毁渲染器
 */
void hala_viz_renderer_destroy(hala_viz_renderer_t* renderer);

/**
 * 开始渲染帧
 */
hala_viz_error_t hala_viz_renderer_begin_frame(hala_viz_renderer_t* renderer);

/**
 * 结束渲染帧
 */
hala_viz_error_t hala_viz_renderer_end_frame(hala_viz_renderer_t* renderer);

/**
 * 清空缓冲区
 */
hala_viz_error_t hala_viz_renderer_clear(hala_viz_renderer_t* renderer,
                                          hala_viz_color_t color,
                                          float depth);

/**
 * 设置视口
 */
hala_viz_error_t hala_viz_renderer_set_viewport(hala_viz_renderer_t* renderer,
                                                 int x, int y,
                                                 int width, int height);

/**
 * 创建纹理
 */
hala_viz_texture_t* hala_viz_texture_create(hala_viz_renderer_t* renderer,
                                             int width, int height,
                                             const void* data);

/**
 * 销毁纹理
 */
void hala_viz_texture_destroy(hala_viz_texture_t* texture);

/**
 * 更新纹理
 */
hala_viz_error_t hala_viz_texture_update(hala_viz_texture_t* texture,
                                          const void* data);

/**
 * 绑定纹理
 */
hala_viz_error_t hala_viz_texture_bind(hala_viz_texture_t* texture, int slot);

/**
 * 创建着色器
 */
hala_viz_shader_t* hala_viz_shader_create(hala_viz_renderer_t* renderer,
                                           const char* vertex_source,
                                           const char* fragment_source);

/**
 * 销毁着色器
 */
void hala_viz_shader_destroy(hala_viz_shader_t* shader);

/**
 * 使用着色器
 */
hala_viz_error_t hala_viz_shader_bind(hala_viz_shader_t* shader);

/**
 * 设置着色器参数
 */
hala_viz_error_t hala_viz_shader_set_uniform_float(hala_viz_shader_t* shader,
                                                    const char* name,
                                                    float value);

hala_viz_error_t hala_viz_shader_set_uniform_vec3(hala_viz_shader_t* shader,
                                                   const char* name,
                                                   float x, float y, float z);

hala_viz_error_t hala_viz_shader_set_uniform_mat4(hala_viz_shader_t* shader,
                                                   const char* name,
                                                   const float* matrix);

/**
 * 创建帧缓冲
 */
hala_viz_framebuffer_t* hala_viz_framebuffer_create(hala_viz_renderer_t* renderer,
                                                     int width, int height);

/**
 * 销毁帧缓冲
 */
void hala_viz_framebuffer_destroy(hala_viz_framebuffer_t* framebuffer);

/**
 * 绑定帧缓冲
 */
hala_viz_error_t hala_viz_framebuffer_bind(hala_viz_framebuffer_t* framebuffer);

/**
 * 获取帧缓冲纹理
 */
hala_viz_texture_t* hala_viz_framebuffer_get_texture(hala_viz_framebuffer_t* framebuffer);

/**
 * 添加光源
 */
hala_viz_error_t hala_viz_renderer_add_light(hala_viz_renderer_t* renderer,
                                              const hala_viz_light_t* light);

/**
 * 清除所有光源
 */
hala_viz_error_t hala_viz_renderer_clear_lights(hala_viz_renderer_t* renderer);

/**
 * 设置材质
 */
hala_viz_error_t hala_viz_renderer_set_material(hala_viz_renderer_t* renderer,
                                                 const hala_viz_material_t* material);

/**
 * 离屏渲染到图像
 */
hala_viz_error_t hala_viz_render_to_image(hala_viz_scene_t* scene,
                                           int width, int height,
                                           void* output_buffer);

/**
 * 导出为PNG
 */
hala_viz_error_t hala_viz_export_png(hala_viz_scene_t* scene,
                                      const char* filename,
                                      int width, int height);

/**
 * 导出为PDF
 */
hala_viz_error_t hala_viz_export_pdf(hala_viz_scene_t* scene,
                                      const char* filename,
                                      int width, int height);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_RENDER_H */
