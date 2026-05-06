/**
 * HaLa Interactive Visualization
 * 交互式可视化模块：缩放、平移、刷选、工具提示、动画
 */

#ifndef HALA_VIZ_INTERACTIVE_H
#define HALA_VIZ_INTERACTIVE_H

#include "../viz_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 交互模式 */
typedef enum {
    HALA_VIZ_INTERACT_NONE = 0,
    HALA_VIZ_INTERACT_PAN = 1,
    HALA_VIZ_INTERACT_ZOOM = 2,
    HALA_VIZ_INTERACT_ROTATE = 3,
    HALA_VIZ_INTERACT_SELECT = 4,
    HALA_VIZ_INTERACT_BRUSH = 5
} hala_viz_interact_mode_t;

/* 鼠标按钮 */
typedef enum {
    HALA_VIZ_MOUSE_LEFT = 0,
    HALA_VIZ_MOUSE_RIGHT = 1,
    HALA_VIZ_MOUSE_MIDDLE = 2
} hala_viz_mouse_button_t;

/* 鼠标事件 */
typedef struct {
    hala_viz_mouse_button_t button;
    int x, y;              /* 屏幕坐标 */
    int pressed;           /* 按下状态 */
    int shift, ctrl, alt;  /* 修饰键 */
} hala_viz_mouse_event_t;

/* 键盘事件 */
typedef struct {
    int key_code;
    int pressed;
    int shift, ctrl, alt;
} hala_viz_keyboard_event_t;

/* 缩放参数 */
typedef struct {
    float min_zoom;
    float max_zoom;
    float zoom_speed;
    int smooth_zoom;       /* 平滑缩放 */
} hala_viz_zoom_params_t;

/* 平移参数 */
typedef struct {
    float pan_speed;
    int constrain_x;       /* 限制X轴 */
    int constrain_y;       /* 限制Y轴 */
    hala_viz_rect_t bounds; /* 平移边界 */
} hala_viz_pan_params_t;

/* 刷选类型 */
typedef enum {
    HALA_VIZ_BRUSH_RECT = 0,
    HALA_VIZ_BRUSH_CIRCLE = 1,
    HALA_VIZ_BRUSH_LASSO = 2,
    HALA_VIZ_BRUSH_AXIS = 3
} hala_viz_brush_type_t;

/* 刷选回调 */
typedef void (*hala_viz_brush_callback_t)(
    const size_t* selected_indices,
    size_t count,
    void* user_data);

/* 工具提示回调 */
typedef const char* (*hala_viz_tooltip_callback_t)(
    size_t index,
    void* user_data);

/* 动画类型 */
typedef enum {
    HALA_VIZ_ANIM_LINEAR = 0,
    HALA_VIZ_ANIM_EASE_IN = 1,
    HALA_VIZ_ANIM_EASE_OUT = 2,
    HALA_VIZ_ANIM_EASE_IN_OUT = 3,
    HALA_VIZ_ANIM_BOUNCE = 4
} hala_viz_anim_type_t;

/* 动画对象 */
typedef struct hala_viz_animation hala_viz_animation_t;

/* 过渡参数 */
typedef struct {
    float duration;        /* 持续时间（秒） */
    hala_viz_anim_type_t easing;
    float delay;           /* 延迟（秒） */
} hala_viz_transition_t;

/**
 * 启用交互模式
 */
hala_viz_error_t hala_viz_enable_interaction(
    hala_viz_scene_t* scene,
    hala_viz_interact_mode_t mode);

/**
 * 禁用交互模式
 */
hala_viz_error_t hala_viz_disable_interaction(
    hala_viz_scene_t* scene,
    hala_viz_interact_mode_t mode);

/**
 * 处理鼠标事件
 */
hala_viz_error_t hala_viz_handle_mouse(
    hala_viz_scene_t* scene,
    const hala_viz_mouse_event_t* event);

/**
 * 处理键盘事件
 */
hala_viz_error_t hala_viz_handle_keyboard(
    hala_viz_scene_t* scene,
    const hala_viz_keyboard_event_t* event);

/**
 * 设置缩放参数
 */
hala_viz_error_t hala_viz_set_zoom_params(
    hala_viz_scene_t* scene,
    const hala_viz_zoom_params_t* params);

/**
 * 缩放到指定区域
 */
hala_viz_error_t hala_viz_zoom_to_rect(
    hala_viz_scene_t* scene,
    hala_viz_rect_t rect,
    const hala_viz_transition_t* transition);

/**
 * 缩放到适应内容
 */
hala_viz_error_t hala_viz_zoom_to_fit(
    hala_viz_scene_t* scene,
    const hala_viz_transition_t* transition);

/**
 * 重置视图
 */
hala_viz_error_t hala_viz_reset_view(
    hala_viz_scene_t* scene,
    const hala_viz_transition_t* transition);

/**
 * 设置平移参数
 */
hala_viz_error_t hala_viz_set_pan_params(
    hala_viz_scene_t* scene,
    const hala_viz_pan_params_t* params);

/**
 * 平移到指定位置
 */
hala_viz_error_t hala_viz_pan_to(
    hala_viz_scene_t* scene,
    float x, float y,
    const hala_viz_transition_t* transition);

/**
 * 启用数据刷选
 */
hala_viz_error_t hala_viz_enable_brush(
    hala_viz_scene_t* scene,
    hala_viz_brush_type_t type,
    hala_viz_brush_callback_t callback,
    void* user_data);

/**
 * 禁用数据刷选
 */
hala_viz_error_t hala_viz_disable_brush(hala_viz_scene_t* scene);

/**
 * 获取刷选的数据索引
 */
hala_viz_error_t hala_viz_get_brushed_indices(
    hala_viz_scene_t* scene,
    size_t** indices,
    size_t* count);

/**
 * 清除刷选
 */
hala_viz_error_t hala_viz_clear_brush(hala_viz_scene_t* scene);

/**
 * 启用工具提示
 */
hala_viz_error_t hala_viz_enable_tooltip(
    hala_viz_scene_t* scene,
    hala_viz_tooltip_callback_t callback,
    void* user_data);

/**
 * 禁用工具提示
 */
hala_viz_error_t hala_viz_disable_tooltip(hala_viz_scene_t* scene);

/**
 * 设置工具提示样式
 */
hala_viz_error_t hala_viz_set_tooltip_style(
    hala_viz_scene_t* scene,
    hala_viz_color_t bg_color,
    hala_viz_color_t text_color,
    float font_size);

/**
 * 创建动画
 */
hala_viz_animation_t* hala_viz_animation_create(
    hala_viz_scene_t* scene,
    float duration,
    hala_viz_anim_type_t easing);

/**
 * 销毁动画
 */
void hala_viz_animation_destroy(hala_viz_animation_t* anim);

/**
 * 动画：属性插值
 */
hala_viz_error_t hala_viz_animate_float(
    hala_viz_animation_t* anim,
    float* target,
    float from,
    float to);

/**
 * 动画：颜色插值
 */
hala_viz_error_t hala_viz_animate_color(
    hala_viz_animation_t* anim,
    hala_viz_color_t* target,
    hala_viz_color_t from,
    hala_viz_color_t to);

/**
 * 动画：位置插值
 */
hala_viz_error_t hala_viz_animate_position(
    hala_viz_animation_t* anim,
    hala_viz_point3d_t* target,
    hala_viz_point3d_t from,
    hala_viz_point3d_t to);

/**
 * 播放动画
 */
hala_viz_error_t hala_viz_animation_play(hala_viz_animation_t* anim);

/**
 * 暂停动画
 */
hala_viz_error_t hala_viz_animation_pause(hala_viz_animation_t* anim);

/**
 * 停止动画
 */
hala_viz_error_t hala_viz_animation_stop(hala_viz_animation_t* anim);

/**
 * 更新动画（每帧调用）
 */
hala_viz_error_t hala_viz_animation_update(
    hala_viz_animation_t* anim,
    float delta_time);

/**
 * 数据过渡
 */
hala_viz_error_t hala_viz_transition_data(
    hala_viz_plot_t* plot,
    const float* new_data,
    size_t count,
    const hala_viz_transition_t* transition);

/**
 * 导出高质量图像
 */
hala_viz_error_t hala_viz_export_image(
    hala_viz_scene_t* scene,
    const char* filename,
    int width,
    int height,
    int dpi,
    const char* format); /* "png", "jpg", "svg", "pdf" */

/**
 * 导出动画
 */
hala_viz_error_t hala_viz_export_animation(
    hala_viz_scene_t* scene,
    const char* filename,
    int width,
    int height,
    float duration,
    int fps,
    const char* format); /* "gif", "mp4", "webm" */

/**
 * 屏幕坐标转数据坐标
 */
hala_viz_error_t hala_viz_screen_to_data(
    hala_viz_scene_t* scene,
    int screen_x,
    int screen_y,
    float* data_x,
    float* data_y);

/**
 * 数据坐标转屏幕坐标
 */
hala_viz_error_t hala_viz_data_to_screen(
    hala_viz_scene_t* scene,
    float data_x,
    float data_y,
    int* screen_x,
    int* screen_y);

/**
 * 拾取对象
 */
hala_viz_error_t hala_viz_pick_object(
    hala_viz_scene_t* scene,
    int screen_x,
    int screen_y,
    size_t* object_id);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_INTERACTIVE_H */
