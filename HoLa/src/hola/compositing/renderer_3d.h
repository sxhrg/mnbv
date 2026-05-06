// hola/compositing/renderer_3d.h - 3D渲染引擎与摄像机系统
// 对标 AE 3D 图层 / Fusion 3D 空间 / Nuke 3D：
// - 3D 摄像机（透视/正交/自定义镜头）
// - 3D 光源（点光/方向光/聚光/环境光）
// - 3D 图层排序与深度合成
// - 景深（DOF）模拟
// - 雾/大气效果
// - 阴影映射

#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: scene3d/
//   Target direction: Direction 10 - 3D
// Dependencies on this file should gradually shift to the new location.

#include <hola/core/types.h>
#include <hola/core/rational.h>
#include <hola/core/signal.h>
#include <hola/node/node.h>
#include <hola/animation/keyframe.h>
#include <hola/compositing/compositor.h>

#include <array>
#include <vector>
#include <memory>
#include <string>
#include <cmath>
#include <algorithm>
#include <functional>

namespace hola {

// ============================================================================
// 轻量级 3D 数学类型
// ============================================================================

struct Vec3 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;

    Vec3() = default;
    Vec3(f32 x_, f32 y_, f32 z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& v) const { return {x + v.x, y + v.y, z + v.z}; }
    Vec3 operator-(const Vec3& v) const { return {x - v.x, y - v.y, z - v.z}; }
    Vec3 operator*(f32 s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(f32 s) const { f32 inv = 1.0f / s; return {x * inv, y * inv, z * inv}; }
    Vec3 operator-() const { return {-x, -y, -z}; }

    Vec3& operator+=(const Vec3& v) { x += v.x; y += v.y; z += v.z; return *this; }
    Vec3& operator-=(const Vec3& v) { x -= v.x; y -= v.y; z -= v.z; return *this; }
    Vec3& operator*=(f32 s) { x *= s; y *= s; z *= s; return *this; }

    f32 length() const { return std::sqrt(x * x + y * y + z * z); }
    f32 length_squared() const { return x * x + y * y + z * z; }

    Vec3 normalized() const {
        f32 len = length();
        if (len < 1e-8f) return {0.0f, 0.0f, 0.0f};
        return *this / len;
    }

    static f32 dot(const Vec3& a, const Vec3& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    static Vec3 cross(const Vec3& a, const Vec3& b) {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }

    static Vec3 lerp(const Vec3& a, const Vec3& b, f32 t) {
        return a + (b - a) * t;
    }
};

inline Vec3 operator*(f32 s, const Vec3& v) { return v * s; }

struct Vec4 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    f32 w = 0.0f;

    Vec4() = default;
    Vec4(f32 x_, f32 y_, f32 z_, f32 w_) : x(x_), y(y_), z(z_), w(w_) {}
    Vec4(const Vec3& v, f32 w_) : x(v.x), y(v.y), z(v.z), w(w_) {}

    Vec3 xyz() const { return {x, y, z}; }

    Vec3 perspective_divide() const {
        if (std::abs(w) < 1e-8f) return {x, y, z};
        return {x / w, y / w, z / w};
    }

    Vec4 operator+(const Vec4& v) const { return {x + v.x, y + v.y, z + v.z, w + v.w}; }
    Vec4 operator*(f32 s) const { return {x * s, y * s, z * s, w * s}; }
};
struct Mat4 {
    // 列主序存储 (column-major), 与 OpenGL 一致
    std::array<f32, 16> m = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    Mat4() = default;

    f32& operator()(i32 row, i32 col) { return m[col * 4 + row]; }
    f32  operator()(i32 row, i32 col) const { return m[col * 4 + row]; }

    static Mat4 identity();
    static Mat4 translation(const Vec3& t);
    static Mat4 scale(const Vec3& s);
    static Mat4 rotation_x(f32 radians);
    static Mat4 rotation_y(f32 radians);
    static Mat4 rotation_z(f32 radians);
    static Mat4 rotation_euler(const Vec3& euler_radians);
    static Mat4 look_at(const Vec3& eye, const Vec3& target, const Vec3& up);
    static Mat4 perspective(f32 fov_y_radians, f32 aspect, f32 near_plane, f32 far_plane);
    static Mat4 orthographic(f32 left, f32 right, f32 bottom, f32 top, f32 near_plane, f32 far_plane);

    Mat4 operator*(const Mat4& other) const;
    Vec4 operator*(const Vec4& v) const;
    Vec3 transform_point(const Vec3& p) const;
    Vec3 transform_direction(const Vec3& d) const;

    Mat4 transposed() const;
    Mat4 inversed() const;
};

// ============================================================================
// Camera3D - 3D 摄像机
// ============================================================================

enum class ProjectionType : i32 {
    Perspective  = 0,   // 透视投影
    Orthographic = 1    // 正交投影
};

enum class BokehShape : i32 {
    Circle   = 0,   // 圆形散景
    Hexagon  = 1,   // 六边形
    Octagon  = 2,   // 八边形
    Star     = 3    // 星形
};

struct DepthOfFieldParams {
    bool     enabled        = false;
    f32      f_stop         = 2.8f;       // 光圈值
    f32      focus_distance = 100.0f;     // 对焦距离 (世界单位)
    f32      focal_length   = 50.0f;      // 焦距 (mm)
    BokehShape bokeh_shape  = BokehShape::Circle;
    f32      bokeh_rotation = 0.0f;       // 散景旋转角度 (弧度)
    i32      quality        = 32;         // 采样数
};
class Camera3D {
public:
    Camera3D();
    ~Camera3D();

    // --- 投影参数 ---
    void set_projection_type(ProjectionType type);
    ProjectionType projection_type() const { return projection_type_; }

    void set_fov(f32 fov_degrees);
    f32  fov() const { return fov_degrees_; }

    void set_near_clip(f32 near_val);
    void set_far_clip(f32 far_val);
    f32  near_clip() const { return near_clip_; }
    f32  far_clip() const { return far_clip_; }

    void set_focal_length(f32 mm);
    f32  focal_length() const { return focal_length_mm_; }

    void set_aperture(f32 mm);
    f32  aperture() const { return aperture_mm_; }

    void set_sensor_size(f32 width_mm, f32 height_mm);
    f32  sensor_width() const { return sensor_width_mm_; }
    f32  sensor_height() const { return sensor_height_mm_; }

    // 正交投影范围
    void set_ortho_size(f32 size);
    f32  ortho_size() const { return ortho_size_; }

    // --- 变换 ---
    void set_position(const Vec3& pos);
    Vec3 position() const { return position_; }

    void set_rotation(const Vec3& euler_degrees);
    Vec3 rotation() const { return rotation_degrees_; }

    void set_look_at(const Vec3& target);
    void set_look_at(const Vec3& target, const Vec3& up);
    Vec3 look_at_target() const { return look_at_target_; }
    bool use_look_at() const { return use_look_at_; }

    // --- 景深 ---
    void set_dof_params(const DepthOfFieldParams& params);
    DepthOfFieldParams& dof_params() { return dof_params_; }
    const DepthOfFieldParams& dof_params() const { return dof_params_; }

    // --- 矩阵计算 ---
    Mat4 view_matrix() const;
    Mat4 projection_matrix(f32 aspect_ratio) const;
    Mat4 view_projection_matrix(f32 aspect_ratio) const;

    // --- 世界空间方向 ---
    Vec3 forward() const;
    Vec3 right() const;
    Vec3 up() const;

    // --- 动画 ---
    AnimationManager& animation() { return animation_; }
    const AnimationManager& animation() const { return animation_; }
    void evaluate_at(const Rational& time);

    // --- 信号 ---
    Signal<>& on_changed() { return on_changed_; }

private:
    ProjectionType projection_type_ = ProjectionType::Perspective;

    f32 fov_degrees_      = 39.6f;    // AE 默认 FOV (50mm 等效)
    f32 near_clip_        = 0.1f;
    f32 far_clip_         = 10000.0f;
    f32 focal_length_mm_  = 50.0f;
    f32 aperture_mm_      = 36.0f;    // 全画幅
    f32 sensor_width_mm_  = 36.0f;
    f32 sensor_height_mm_ = 24.0f;
    f32 ortho_size_       = 10.0f;

    Vec3 position_        = {0.0f, 0.0f, -500.0f};
    Vec3 rotation_degrees_= {0.0f, 0.0f, 0.0f};
    Vec3 look_at_target_  = {0.0f, 0.0f, 0.0f};
    Vec3 up_hint_         = {0.0f, 1.0f, 0.0f};
    bool use_look_at_     = false;

    DepthOfFieldParams dof_params_;

    AnimationManager animation_;
    Signal<> on_changed_;

    void notify_changed();
    f32 fov_from_focal_length() const;
};
// ============================================================================
// Light3D - 3D 光源
// ============================================================================

enum class LightType : i32 {
    Point       = 0,    // 点光源
    Directional = 1,    // 方向光 (平行光)
    Spot        = 2,    // 聚光灯
    Ambient     = 3     // 环境光
};

struct Attenuation {
    f32 constant  = 1.0f;
    f32 linear    = 0.0f;
    f32 quadratic = 0.0f;

    f32 calculate(f32 distance) const {
        return 1.0f / (constant + linear * distance + quadratic * distance * distance);
    }
};

class Light3D {
public:
    Light3D();
    explicit Light3D(LightType type);
    ~Light3D();

    void set_type(LightType type);
    LightType type() const { return type_; }

    void set_color(const Vec3& rgb);
    Vec3 color() const { return color_; }

    void set_intensity(f32 intensity);
    f32  intensity() const { return intensity_; }

    void set_position(const Vec3& pos);
    Vec3 position() const { return position_; }

    void set_direction(const Vec3& dir);
    Vec3 direction() const { return direction_; }

    // 聚光灯参数
    void set_cone_angle(f32 degrees);
    f32  cone_angle() const { return cone_angle_degrees_; }

    void set_penumbra(f32 degrees);
    f32  penumbra() const { return penumbra_degrees_; }

    // 衰减
    void set_attenuation(const Attenuation& atten);
    Attenuation& attenuation() { return attenuation_; }
    const Attenuation& attenuation() const { return attenuation_; }

    // 阴影
    void set_cast_shadows(bool enabled);
    bool cast_shadows() const { return cast_shadows_; }

    void set_shadow_map_size(i32 size);
    i32  shadow_map_size() const { return shadow_map_size_; }

    void set_shadow_bias(f32 bias);
    f32  shadow_bias() const { return shadow_bias_; }

    // 动画
    AnimationManager& animation() { return animation_; }
    void evaluate_at(const Rational& time);

    Signal<>& on_changed() { return on_changed_; }

private:
    LightType   type_              = LightType::Point;
    Vec3        color_             = {1.0f, 1.0f, 1.0f};
    f32         intensity_         = 1.0f;
    Vec3        position_          = {0.0f, 500.0f, 0.0f};
    Vec3        direction_         = {0.0f, -1.0f, 0.0f};
    f32         cone_angle_degrees_= 45.0f;
    f32         penumbra_degrees_  = 5.0f;
    Attenuation attenuation_;
    bool        cast_shadows_      = false;
    i32         shadow_map_size_   = 1024;
    f32         shadow_bias_       = 0.005f;

    AnimationManager animation_;
    Signal<> on_changed_;
};
// ============================================================================
// FogParams - 雾/大气效果
// ============================================================================

enum class FogMode : i32 {
    None        = 0,
    Linear      = 1,    // 线性雾
    Exponential = 2,    // 指数雾
    Exponential2= 3     // 指数平方雾
};

struct FogParams {
    FogMode mode    = FogMode::None;
    Vec3    color   = {0.7f, 0.7f, 0.8f};
    f32     density = 0.01f;
    f32     start   = 100.0f;
    f32     end     = 1000.0f;
};

struct Transform3D {
    f32 position_x = 0.0f;
    f32 position_y = 0.0f;
    f32 position_z = 0.0f;
    f32 rotation_x = 0.0f;
    f32 rotation_y = 0.0f;
    f32 rotation_z = 0.0f;
    f32 scale_x = 1.0f;
    f32 scale_y = 1.0f;
    f32 scale_z = 1.0f;
};

// ============================================================================
// Scene3DLayer - 3D 场景中的图层
// ============================================================================

struct Scene3DLayer {
    std::string name;
    Transform3D transform;
    f32         opacity       = 1.0f;
    i32         layer_id      = -1;

    // 图层像素数据 (预渲染的 2D 图层)
    const f32*  pixel_data    = nullptr;   // RGBA f32
    i32         width         = 0;
    i32         height        = 0;

    // 3D 属性
    bool        double_sided  = false;
    bool        casts_shadow  = true;
    bool        receives_shadow = true;

    // 材质属性 (Blinn-Phong)
    Vec3        ambient_color  = {0.1f, 0.1f, 0.1f};
    Vec3        diffuse_color  = {0.8f, 0.8f, 0.8f};
    Vec3        specular_color = {1.0f, 1.0f, 1.0f};
    f32         shininess      = 32.0f;

    // 排序用
    f32         sort_depth     = 0.0f;
};

// ============================================================================
// Scene3D - 3D 场景容器
// ============================================================================

struct EnvironmentSettings {
    Vec3        background_color = {0.0f, 0.0f, 0.0f};
    f32         ambient_intensity = 0.1f;
    Vec3        ambient_color     = {1.0f, 1.0f, 1.0f};
    // HDRI 环境贴图 (可选)
    const f32*  hdri_data         = nullptr;
    i32         hdri_width        = 0;
    i32         hdri_height       = 0;
};
class Scene3D {
public:
    Scene3D();
    ~Scene3D();

    // 图层管理
    void add_layer(const Scene3DLayer& layer);
    void remove_layer(i32 layer_id);
    void clear_layers();
    std::vector<Scene3DLayer>& layers() { return layers_; }
    const std::vector<Scene3DLayer>& layers() const { return layers_; }

    // 摄像机
    void set_camera(std::shared_ptr<Camera3D> camera);
    std::shared_ptr<Camera3D> camera() const { return camera_; }

    // 光源
    void add_light(std::shared_ptr<Light3D> light);
    void remove_light(i32 index);
    void clear_lights();
    std::vector<std::shared_ptr<Light3D>>& lights() { return lights_; }
    const std::vector<std::shared_ptr<Light3D>>& lights() const { return lights_; }

    // 环境
    void set_environment(const EnvironmentSettings& env);
    EnvironmentSettings& environment() { return environment_; }
    const EnvironmentSettings& environment() const { return environment_; }

    // 雾
    void set_fog(const FogParams& fog);
    FogParams& fog() { return fog_; }
    const FogParams& fog() const { return fog_; }

    // 时间
    void evaluate_at(const Rational& time);

private:
    std::vector<Scene3DLayer>            layers_;
    std::shared_ptr<Camera3D>            camera_;
    std::vector<std::shared_ptr<Light3D>> lights_;
    EnvironmentSettings                  environment_;
    FogParams                            fog_;
};

// ============================================================================
// ShadowMap - 阴影贴图
// ============================================================================

class ShadowMap {
public:
    ShadowMap();
    ~ShadowMap();

    void allocate(i32 size);
    void clear();

    void  set_depth(i32 x, i32 y, f32 depth);
    f32   get_depth(i32 x, i32 y) const;
    bool  is_in_shadow(const Vec3& world_pos, f32 bias) const;

    void set_light_matrix(const Mat4& vp);
    Mat4 light_matrix() const { return light_vp_; }

    i32  size() const { return size_; }

private:
    std::vector<f32> depth_buffer_;
    Mat4             light_vp_;
    i32              size_ = 0;
};
// ============================================================================
// Renderer3D - 软件 3D 渲染器
// ============================================================================

struct RenderStats {
    i32  layers_rendered   = 0;
    i32  pixels_shaded     = 0;
    i32  shadow_casters    = 0;
    f64  render_time_ms    = 0.0;
};

class Renderer3D {
public:
    Renderer3D();
    ~Renderer3D();

    // --- 主渲染接口 ---
    // output: RGBA f32 缓冲区, 大小 = width * height * 4
    void render(const Scene3D& scene, f32* output, i32 width, i32 height);

    // --- 渲染设置 ---
    void set_antialiasing(bool enabled);
    bool antialiasing() const { return antialiasing_; }

    void set_aa_samples(i32 samples);
    i32  aa_samples() const { return aa_samples_; }

    void set_shadow_enabled(bool enabled);
    bool shadow_enabled() const { return shadow_enabled_; }

    void set_dof_enabled(bool enabled);
    bool dof_enabled() const { return dof_enabled_; }

    void set_fog_enabled(bool enabled);
    bool fog_enabled() const { return fog_enabled_; }

    // --- 统计 ---
    RenderStats last_stats() const { return last_stats_; }

    Signal<const RenderStats&>& on_render_complete() { return on_render_complete_; }

private:
    // 内部缓冲区
    std::vector<f32> color_buffer_;     // RGBA
    std::vector<f32> depth_buffer_;     // Z-buffer
    std::vector<f32> normal_buffer_;    // 法线 (用于后处理)
    std::vector<f32> world_pos_buffer_; // 世界坐标 (用于雾/DOF)

    // 阴影贴图
    std::vector<ShadowMap> shadow_maps_;

    // 设置
    bool antialiasing_   = false;
    i32  aa_samples_     = 4;
    bool shadow_enabled_ = true;
    bool dof_enabled_    = true;
    bool fog_enabled_    = true;

    RenderStats last_stats_;
    Signal<const RenderStats&> on_render_complete_;

    // --- 内部渲染流程 ---
    void clear_buffers(i32 width, i32 height, const Vec3& bg_color);
    void sort_layers(std::vector<Scene3DLayer>& layers, const Camera3D& camera);
    void generate_shadow_maps(const Scene3D& scene, i32 width, i32 height);
    void render_layer(const Scene3DLayer& layer, const Camera3D& camera,
                      const std::vector<std::shared_ptr<Light3D>>& lights,
                      f32 aspect, i32 width, i32 height);

    // 光照计算
    Vec3 calculate_lighting(const Vec3& world_pos, const Vec3& normal,
                            const Vec3& view_dir, const Scene3DLayer& material,
                            const std::vector<std::shared_ptr<Light3D>>& lights,
                            const EnvironmentSettings& env) const;
    Vec3 blinn_phong(const Vec3& light_dir, const Vec3& view_dir,
                     const Vec3& normal, const Vec3& light_color,
                     f32 light_intensity, const Scene3DLayer& material) const;
    f32  calculate_spot_factor(const Light3D& light, const Vec3& to_light) const;
    f32  shadow_factor(const Vec3& world_pos, i32 shadow_index) const;

    // 后处理
    void apply_fog(const FogParams& fog, const Camera3D& camera, i32 width, i32 height);
    void apply_depth_of_field(const DepthOfFieldParams& dof, const Camera3D& camera,
                              i32 width, i32 height);
    f32  circle_of_confusion(f32 depth, const DepthOfFieldParams& dof,
                             const Camera3D& camera) const;

    // 工具
    void write_pixel(i32 x, i32 y, i32 width, f32 depth,
                     const Vec4& color, const Vec3& normal, const Vec3& world_pos);
    Vec3 sample_layer_texel(const Scene3DLayer& layer, f32 u, f32 v) const;
    f32  sample_layer_alpha(const Scene3DLayer& layer, f32 u, f32 v) const;
};
// ============================================================================
// Camera3DNode - 摄像机节点
// ============================================================================

class Camera3DNode : public Node {
public:
    Camera3DNode();
    ~Camera3DNode() override;

    static constexpr const char* type_name() { return "Camera3D"; }

    std::shared_ptr<Camera3D> camera() const { return camera_; }

    void set_projection_type(ProjectionType type);
    void set_fov(f32 degrees);
    void set_position(const Vec3& pos);
    void set_rotation(const Vec3& euler_degrees);
    void set_look_at(const Vec3& target);
    void set_dof_params(const DepthOfFieldParams& params);

    void evaluate_at(const Rational& time);

protected:
    void on_property_changed(const std::string& name);

private:
    std::shared_ptr<Camera3D> camera_;
};

// ============================================================================
// Light3DNode - 光源节点
// ============================================================================

class Light3DNode : public Node {
public:
    Light3DNode();
    explicit Light3DNode(LightType type);
    ~Light3DNode() override;

    static constexpr const char* type_name() { return "Light3D"; }

    std::shared_ptr<Light3D> light() const { return light_; }

    void set_light_type(LightType type);
    void set_color(const Vec3& rgb);
    void set_intensity(f32 intensity);
    void set_position(const Vec3& pos);
    void set_direction(const Vec3& dir);
    void set_cone_angle(f32 degrees);
    void set_cast_shadows(bool enabled);

    void evaluate_at(const Rational& time);

protected:
    void on_property_changed(const std::string& name);

private:
    std::shared_ptr<Light3D> light_;
};

} // namespace hola
