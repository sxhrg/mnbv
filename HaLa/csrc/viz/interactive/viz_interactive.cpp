/**
 * HaLa Interactive Visualization Implementation
 * 交互式可视化实现：缩放、平移、刷选、动画
 */

#include "viz_interactive.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* 交互状态 */
typedef struct {
    hala_viz_interact_mode_t active_modes;
    hala_viz_zoom_params_t zoom_params;
    hala_viz_pan_params_t pan_params;

    /* 当前变换 */
    float zoom_level;
    float pan_x, pan_y;

    /* 刷选状态 */
    hala_viz_brush_type_t brush_type;
    hala_viz_brush_callback_t brush_callback;
    void* brush_user_data;
    size_t* selected_indices;
    size_t selected_count;

    /* 工具提示 */
    hala_viz_tooltip_callback_t tooltip_callback;
    void* tooltip_user_data;
    hala_viz_color_t tooltip_bg;
    hala_viz_color_t tooltip_text;
    float tooltip_font_size;
} hala_viz_interact_state_t;

/* 动画对象 */
struct hala_viz_animation {
    hala_viz_scene_t* scene;
    float duration;
    float elapsed;
    hala_viz_anim_type_t easing;
    int playing;

    /* 动画目标 */
    void** targets;
    void** from_values;
    void** to_values;
    int* value_types; /* 0=float, 1=color, 2=point3d */
    size_t target_count;
};

/* 缓动函数 */
static float ease_linear(float t) {
    return t;
}

static float ease_in_quad(float t) {
    return t * t;
}

static float ease_out_quad(float t) {
    return t * (2.0f - t);
}

static float ease_in_out_quad(float t) {
    return t < 0.5f ? 2.0f * t * t : -1.0f + (4.0f - 2.0f * t) * t;
}

static float ease_bounce(float t) {
    if (t < 1.0f / 2.75f) {
        return 7.5625f * t * t;
    } else if (t < 2.0f / 2.75f) {
        t -= 1.5f / 2.75f;
        return 7.5625f * t * t + 0.75f;
    } else if (t < 2.5f / 2.75f) {
        t -= 2.25f / 2.75f;
        return 7.5625f * t * t + 0.9375f;
    } else {
        t -= 2.625f / 2.75f;
        return 7.5625f * t * t + 0.984375f;
    }
}

static float apply_easing(float t, hala_viz_anim_type_t type) {
    switch (type) {
        case HALA_VIZ_ANIM_LINEAR: return ease_linear(t);
        case HALA_VIZ_ANIM_EASE_IN: return ease_in_quad(t);
        case HALA_VIZ_ANIM_EASE_OUT: return ease_out_quad(t);
        case HALA_VIZ_ANIM_EASE_IN_OUT: return ease_in_out_quad(t);
        case HALA_VIZ_ANIM_BOUNCE: return ease_bounce(t);
        default: return t;
    }
}

/* 交互模式管理 */
hala_viz_error_t hala_viz_enable_interaction(
    hala_viz_scene_t* scene,
    hala_viz_interact_mode_t mode)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 获取或创建交互状态 */
    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // state->active_modes |= mode;

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_disable_interaction(
    hala_viz_scene_t* scene,
    hala_viz_interact_mode_t mode)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // state->active_modes &= ~mode;

    return HALA_VIZ_OK;
}

/* 鼠标事件处理 */
hala_viz_error_t hala_viz_handle_mouse(
    hala_viz_scene_t* scene,
    const hala_viz_mouse_event_t* event)
{
    if (!scene || !event) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);

    /* 处理不同的交互模式 */
    // if (state->active_modes & HALA_VIZ_INTERACT_PAN) {
    //     /* 处理平移 */
    // }

    // if (state->active_modes & HALA_VIZ_INTERACT_ZOOM) {
    //     /* 处理缩放 */
    // }

    // if (state->active_modes & HALA_VIZ_INTERACT_BRUSH) {
    //     /* 处理刷选 */
    // }

    return HALA_VIZ_OK;
}

/* 缩放功能 */
hala_viz_error_t hala_viz_set_zoom_params(
    hala_viz_scene_t* scene,
    const hala_viz_zoom_params_t* params)
{
    if (!scene || !params) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // state->zoom_params = *params;

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_zoom_to_rect(
    hala_viz_scene_t* scene,
    hala_viz_rect_t rect,
    const hala_viz_transition_t* transition)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 计算目标缩放和平移 */
    // float target_zoom = ...;
    // float target_pan_x = ...;
    // float target_pan_y = ...;

    if (transition && transition->duration > 0.0f) {
        /* 创建动画 */
        // hala_viz_animation_t* anim = hala_viz_animation_create(scene, transition->duration, transition->easing);
        // hala_viz_animate_float(anim, &state->zoom_level, state->zoom_level, target_zoom);
        // hala_viz_animation_play(anim);
    } else {
        /* 立即应用 */
        // state->zoom_level = target_zoom;
    }

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_zoom_to_fit(
    hala_viz_scene_t* scene,
    const hala_viz_transition_t* transition)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 计算数据边界 */
    // hala_viz_rect_t bounds = hala_viz_scene_get_data_bounds(scene);
    // return hala_viz_zoom_to_rect(scene, bounds, transition);

    return HALA_VIZ_OK;
}

/* 刷选功能 */
hala_viz_error_t hala_viz_enable_brush(
    hala_viz_scene_t* scene,
    hala_viz_brush_type_t type,
    hala_viz_brush_callback_t callback,
    void* user_data)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // state->brush_type = type;
    // state->brush_callback = callback;
    // state->brush_user_data = user_data;

    return hala_viz_enable_interaction(scene, HALA_VIZ_INTERACT_BRUSH);
}

hala_viz_error_t hala_viz_get_brushed_indices(
    hala_viz_scene_t* scene,
    size_t** indices,
    size_t* count)
{
    if (!scene || !indices || !count) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // *indices = state->selected_indices;
    // *count = state->selected_count;

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_clear_brush(hala_viz_scene_t* scene) {
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // free(state->selected_indices);
    // state->selected_indices = NULL;
    // state->selected_count = 0;

    return HALA_VIZ_OK;
}

/* 工具提示 */
hala_viz_error_t hala_viz_enable_tooltip(
    hala_viz_scene_t* scene,
    hala_viz_tooltip_callback_t callback,
    void* user_data)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // state->tooltip_callback = callback;
    // state->tooltip_user_data = user_data;

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_set_tooltip_style(
    hala_viz_scene_t* scene,
    hala_viz_color_t bg_color,
    hala_viz_color_t text_color,
    float font_size)
{
    if (!scene) return HALA_VIZ_ERROR_INVALID_PARAM;

    // hala_viz_interact_state_t* state = hala_viz_scene_get_interact_state(scene);
    // state->tooltip_bg = bg_color;
    // state->tooltip_text = text_color;
    // state->tooltip_font_size = font_size;

    return HALA_VIZ_OK;
}

/* 动画系统 */
hala_viz_animation_t* hala_viz_animation_create(
    hala_viz_scene_t* scene,
    float duration,
    hala_viz_anim_type_t easing)
{
    if (!scene || duration <= 0.0f) return NULL;

    hala_viz_animation_t* anim = (hala_viz_animation_t*)malloc(sizeof(hala_viz_animation_t));
    if (!anim) return NULL;

    anim->scene = scene;
    anim->duration = duration;
    anim->elapsed = 0.0f;
    anim->easing = easing;
    anim->playing = 0;

    anim->targets = NULL;
    anim->from_values = NULL;
    anim->to_values = NULL;
    anim->value_types = NULL;
    anim->target_count = 0;

    return anim;
}

void hala_viz_animation_destroy(hala_viz_animation_t* anim) {
    if (!anim) return;

    free(anim->targets);
    free(anim->from_values);
    free(anim->to_values);
    free(anim->value_types);
    free(anim);
}

hala_viz_error_t hala_viz_animate_float(
    hala_viz_animation_t* anim,
    float* target,
    float from,
    float to)
{
    if (!anim || !target) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 添加动画目标 */
    size_t idx = anim->target_count++;
    anim->targets = (void**)realloc(anim->targets, anim->target_count * sizeof(void*));
    anim->from_values = (void**)realloc(anim->from_values, anim->target_count * sizeof(void*));
    anim->to_values = (void**)realloc(anim->to_values, anim->target_count * sizeof(void*));
    anim->value_types = (int*)realloc(anim->value_types, anim->target_count * sizeof(int));

    anim->targets[idx] = target;

    float* from_val = (float*)malloc(sizeof(float));
    float* to_val = (float*)malloc(sizeof(float));
    *from_val = from;
    *to_val = to;

    anim->from_values[idx] = from_val;
    anim->to_values[idx] = to_val;
    anim->value_types[idx] = 0; /* float */

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_animate_color(
    hala_viz_animation_t* anim,
    hala_viz_color_t* target,
    hala_viz_color_t from,
    hala_viz_color_t to)
{
    if (!anim || !target) return HALA_VIZ_ERROR_INVALID_PARAM;

    size_t idx = anim->target_count++;
    anim->targets = (void**)realloc(anim->targets, anim->target_count * sizeof(void*));
    anim->from_values = (void**)realloc(anim->from_values, anim->target_count * sizeof(void*));
    anim->to_values = (void**)realloc(anim->to_values, anim->target_count * sizeof(void*));
    anim->value_types = (int*)realloc(anim->value_types, anim->target_count * sizeof(int));

    anim->targets[idx] = target;

    hala_viz_color_t* from_val = (hala_viz_color_t*)malloc(sizeof(hala_viz_color_t));
    hala_viz_color_t* to_val = (hala_viz_color_t*)malloc(sizeof(hala_viz_color_t));
    *from_val = from;
    *to_val = to;

    anim->from_values[idx] = from_val;
    anim->to_values[idx] = to_val;
    anim->value_types[idx] = 1; /* color */

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_animation_play(hala_viz_animation_t* anim) {
    if (!anim) return HALA_VIZ_ERROR_INVALID_PARAM;
    anim->playing = 1;
    anim->elapsed = 0.0f;
    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_animation_update(
    hala_viz_animation_t* anim,
    float delta_time)
{
    if (!anim || !anim->playing) return HALA_VIZ_ERROR_INVALID_PARAM;

    anim->elapsed += delta_time;
    float t = anim->elapsed / anim->duration;

    if (t >= 1.0f) {
        t = 1.0f;
        anim->playing = 0;
    }

    float eased_t = apply_easing(t, anim->easing);

    /* 更新所有动画目标 */
    for (size_t i = 0; i < anim->target_count; i++) {
        if (anim->value_types[i] == 0) { /* float */
            float* target = (float*)anim->targets[i];
            float from = *(float*)anim->from_values[i];
            float to = *(float*)anim->to_values[i];
            *target = from + (to - from) * eased_t;
        }
        else if (anim->value_types[i] == 1) { /* color */
            hala_viz_color_t* target = (hala_viz_color_t*)anim->targets[i];
            hala_viz_color_t from = *(hala_viz_color_t*)anim->from_values[i];
            hala_viz_color_t to = *(hala_viz_color_t*)anim->to_values[i];

            target->r = from.r + (to.r - from.r) * eased_t;
            target->g = from.g + (to.g - from.g) * eased_t;
            target->b = from.b + (to.b - from.b) * eased_t;
            target->a = from.a + (to.a - from.a) * eased_t;
        }
    }

    return HALA_VIZ_OK;
}

/* 导出功能 */
hala_viz_error_t hala_viz_export_image(
    hala_viz_scene_t* scene,
    const char* filename,
    int width,
    int height,
    int dpi,
    const char* format)
{
    if (!scene || !filename || !format) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 创建离屏渲染缓冲 */
    // hala_viz_framebuffer_t* fb = hala_viz_framebuffer_create(renderer, width, height);

    /* 渲染到缓冲 */
    // hala_viz_scene_render(scene);

    /* 保存为指定格式 */
    if (strcmp(format, "png") == 0) {
        // hala_viz_export_png(scene, filename, width, height);
    }
    else if (strcmp(format, "jpg") == 0 || strcmp(format, "jpeg") == 0) {
        // hala_viz_export_jpeg(scene, filename, width, height, 95);
    }
    else if (strcmp(format, "svg") == 0) {
        // hala_viz_export_svg(scene, filename, width, height);
    }
    else if (strcmp(format, "pdf") == 0) {
        // hala_viz_export_pdf(scene, filename, width, height);
    }

    return HALA_VIZ_OK;
}

/* 坐标转换 */
hala_viz_error_t hala_viz_screen_to_data(
    hala_viz_scene_t* scene,
    int screen_x,
    int screen_y,
    float* data_x,
    float* data_y)
{
    if (!scene || !data_x || !data_y) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 应用逆变换 */
    // *data_x = (screen_x - state->pan_x) / state->zoom_level;
    // *data_y = (screen_y - state->pan_y) / state->zoom_level;

    return HALA_VIZ_OK;
}

hala_viz_error_t hala_viz_pick_object(
    hala_viz_scene_t* scene,
    int screen_x,
    int screen_y,
    size_t* object_id)
{
    if (!scene || !object_id) return HALA_VIZ_ERROR_INVALID_PARAM;

    /* 使用拾取缓冲或射线投射 */
    // ... 实现对象拾取 ...

    return HALA_VIZ_OK;
}
