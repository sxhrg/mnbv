/**
 * HaLa Interaction Module
 * 交互模块：相机控制、对象拾取、交互式编辑
 */

#ifndef HALA_VIZ_INTERACT_H
#define HALA_VIZ_INTERACT_H

#include "../viz_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 鼠标按钮 */
typedef enum {
    HALA_VIZ_MOUSE_LEFT = 0,
    HALA_VIZ_MOUSE_RIGHT = 1,
    HALA_VIZ_MOUSE_MIDDLE = 2
} hala_viz_mouse_button_t;

/* 键盘按键 */
typedef enum {
    HALA_VIZ_KEY_SHIFT = 0x01,
    HALA_VIZ_KEY_CTRL = 0x02,
    HALA_VIZ_KEY_ALT = 0x04
} hala_viz_key_modifier_t;

/* 相机控制器 */
typedef struct hala_viz_camera_controller hala_viz_camera_controller_t;

/* 拾取结果 */
typedef struct {
    int hit;
    hala_viz_point3d_t position;
    void* object;
    float distance;
} hala_viz_pick_result_t;

/**
 * 创建相机控制器
 */
hala_viz_camera_controller_t* hala_viz_camera_controller_create(hala_viz_camera_t* camera);

/**
 * 销毁相机控制器
 */
void hala_viz_camera_controller_destroy(hala_viz_camera_controller_t* controller);

/**
 * 旋转相机
 */
hala_viz_error_t hala_viz_camera_rotate(hala_viz_camera_controller_t* controller,
                                         float delta_x, float delta_y);

/**
 * 缩放相机
 */
hala_viz_error_t hala_viz_camera_zoom(hala_viz_camera_controller_t* controller,
                                       float delta);

/**
 * 平移相机
 */
hala_viz_error_t hala_viz_camera_pan(hala_viz_camera_controller_t* controller,
                                      float delta_x, float delta_y);

/**
 * 重置相机
 */
hala_viz_error_t hala_viz_camera_reset(hala_viz_camera_controller_t* controller);

/**
 * 处理鼠标按下事件
 */
hala_viz_error_t hala_viz_on_mouse_down(hala_viz_scene_t* scene,
                                         hala_viz_mouse_button_t button,
                                         int x, int y,
                                         int modifiers);

/**
 * 处理鼠标释放事件
 */
hala_viz_error_t hala_viz_on_mouse_up(hala_viz_scene_t* scene,
                                       hala_viz_mouse_button_t button,
                                       int x, int y);

/**
 * 处理鼠标移动事件
 */
hala_viz_error_t hala_viz_on_mouse_move(hala_viz_scene_t* scene,
                                         int x, int y);

/**
 * 处理鼠标滚轮事件
 */
hala_viz_error_t hala_viz_on_mouse_wheel(hala_viz_scene_t* scene,
                                          float delta);

/**
 * 对象拾取
 */
hala_viz_pick_result_t hala_viz_pick(hala_viz_scene_t* scene,
                                      int x, int y);

/**
 * 射线拾取
 */
hala_viz_pick_result_t hala_viz_ray_pick(hala_viz_scene_t* scene,
                                          hala_viz_point3d_t origin,
                                          hala_viz_point3d_t direction);

/**
 * 选择对象
 */
hala_viz_error_t hala_viz_select_object(hala_viz_scene_t* scene,
                                         void* object);

/**
 * 取消选择
 */
hala_viz_error_t hala_viz_deselect_all(hala_viz_scene_t* scene);

/**
 * 获取选中对象
 */
void** hala_viz_get_selected_objects(hala_viz_scene_t* scene,
                                      size_t* count);

/**
 * 设置对象可见性
 */
hala_viz_error_t hala_viz_set_object_visible(void* object, int visible);

/**
 * 设置对象变换
 */
hala_viz_error_t hala_viz_set_object_transform(void* object,
                                                const float* matrix);

#ifdef __cplusplus
}
#endif

#endif /* HALA_VIZ_INTERACT_H */
