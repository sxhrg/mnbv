/**
 * HaLa Visualization Core
 * 可视化与渲染引擎核心头文件
 *
 * 设计原则：
 * - Windows平台优先，Direct3D/Direct2D为主渲染后端
 * - 高性能渲染，支持大规模数据
 * - 统一对象模型，服从HaLa整机架构
 */

#ifndef HALA_VIZ_CORE_H
#define HALA_VIZ_CORE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 版本信息 */
#define HALA_VIZ_VERSION_MAJOR 0
#define HALA_VIZ_VERSION_MINOR 1
#define HALA_VIZ_VERSION_PATCH 0

/* 错误码 */
typedef enum {
    HALA_VIZ_OK = 0,
    HALA_VIZ_ERROR_INVALID_PARAM = -1,
    HALA_VIZ_ERROR_OUT_OF_MEMORY = -2,
    HALA_VIZ_ERROR_NOT_INITIALIZED = -3,
    HALA_VIZ_ERROR_BACKEND_FAILED = -4,
    HALA_VIZ_ERROR_UNSUPPORTED = -5,
    HALA_VIZ_ERROR_IO = -6
} hala_viz_error_t;

/* 渲染后端类型 */
typedef enum {
    HALA_VIZ_BACKEND_AUTO = 0,      /* 自动选择 */
    HALA_VIZ_BACKEND_D3D11 = 1,     /* Direct3D 11 (Windows) */
    HALA_VIZ_BACKEND_D2D = 2,       /* Direct2D (Windows 2D) */
    HALA_VIZ_BACKEND_OPENGL = 3,    /* OpenGL 回退 */
    HALA_VIZ_BACKEND_SOFTWARE = 4   /* CPU软件光栅化 */
} hala_viz_backend_t;

/* 颜色格式 */
typedef struct {
    float r, g, b, a;
} hala_viz_color_t;

/* 2D点 */
typedef struct {
    float x, y;
} hala_viz_point2d_t;

/* 3D点 */
typedef struct {
    float x, y, z;
} hala_viz_point3d_t;

/* 矩形 */
typedef struct {
    float x, y, width, height;
} hala_viz_rect_t;

/* 渲染上下文（不透明指针） */
typedef struct hala_viz_context hala_viz_context_t;

/* 场景对象（不透明指针） */
typedef struct hala_viz_scene hala_viz_scene_t;

/* 相机对象（不透明指针） */
typedef struct hala_viz_camera hala_viz_camera_t;

/**
 * 初始化可视化系统
 * @param backend 渲染后端类型
 * @param width 窗口宽度
 * @param height 窗口高度
 * @return 渲染上下文，失败返回NULL
 */
hala_viz_context_t* hala_viz_init(hala_viz_backend_t backend, int width, int height);

/**
 * 销毁可视化上下文
 * @param ctx 渲染上下文
 */
void hala_viz_destroy(hala_viz_context_t* ctx);

/**
 * 获取错误信息
 * @param error 错误码
 * @return 错误描述字符串
 */
const char* hala_viz_error_string(hala_viz_error_t error);

/**
 * 创建场景
 * @param ctx 渲染上下文
 * @return 场景对象，失败返回NULL
 */
hala_viz_scene_t* hala_viz_scene_create(hala_viz_context_t* ctx);

/**
 * 销毁场景
 * @param scene 场景对象
 */
void hala_viz_scene_destroy(hala_viz_scene_t* scene);

/**
 * 清空场景
 * @param scene 场景对象
 * @param color 背景颜色
 * @return 错误码
 */
hala_viz_error_t hala_viz_scene_clear(hala_viz_scene_t* scene, hala_viz_color_t color);

/**
 * 渲染场景
 * @param scene 场景对象
 * @return 错误码
 */
hala_viz_error_t hala_viz_scene_render(hala_viz_scene_t* scene);

/**
 * 创建相机
 * @param ctx 渲染上下文
 * @return 相机对象，失败返回NULL
 */
hala_viz_camera_t* hala_viz_camera_create(hala_viz_context_t* ctx);

/**
 * 销毁相机
 * @param camera 相机对象
 */
void hala_viz_camera_destroy(hala_viz_camera_t* camera);

/**
 * 设置相机位置
 * @param camera 相机对象
 * @param eye 相机位置
 * @param target 目标位置
 * @param up 上方向
 * @return 错误码
 */
hala_viz_error_t hala_viz_camera_look_at(hala_viz_camera_t* camera,
                                          hala_viz_point3d_t eye,
                                          hala_viz_point3d_t target,
                                          hala_viz_point3d_t up);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_CORE_H */
