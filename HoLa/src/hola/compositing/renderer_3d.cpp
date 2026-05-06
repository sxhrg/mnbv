// hola/compositing/renderer_3d.cpp - 3D渲染引擎实现

#include <hola/compositing/renderer_3d.h>

#include <cmath>
#include <algorithm>
#include <numeric>
#include <chrono>
#include <cassert>
#include <cstring>

namespace hola {

namespace {

constexpr f32 kPi = 3.14159265358979323846f;
constexpr f32 kDegToRad = kPi / 180.0f;
constexpr f32 kRadToDeg = 180.0f / kPi;
constexpr f32 kEpsilon = 1e-7f;

inline f32 clamp01(f32 v) { return std::max(0.0f, std::min(1.0f, v)); }
inline f32 clamp_f(f32 v, f32 lo, f32 hi) { return std::max(lo, std::min(hi, v)); }

} // anonymous namespace

// ============================================================================
// Mat4 实现
// ============================================================================

Mat4 Mat4::identity() {
    return Mat4{};
}

Mat4 Mat4::translation(const Vec3& t) {
    Mat4 r;
    r(0, 3) = t.x;
    r(1, 3) = t.y;
    r(2, 3) = t.z;
    return r;
}

Mat4 Mat4::scale(const Vec3& s) {
    Mat4 r;
    r(0, 0) = s.x;
    r(1, 1) = s.y;
    r(2, 2) = s.z;
    return r;
}

Mat4 Mat4::rotation_x(f32 radians) {
    Mat4 r;
    f32 c = std::cos(radians);
    f32 s = std::sin(radians);
    r(1, 1) = c;  r(1, 2) = -s;
    r(2, 1) = s;  r(2, 2) = c;
    return r;
}

Mat4 Mat4::rotation_y(f32 radians) {
    Mat4 r;
    f32 c = std::cos(radians);
    f32 s = std::sin(radians);
    r(0, 0) = c;  r(0, 2) = s;
    r(2, 0) = -s; r(2, 2) = c;
    return r;
}

Mat4 Mat4::rotation_z(f32 radians) {
    Mat4 r;
    f32 c = std::cos(radians);
    f32 s = std::sin(radians);
    r(0, 0) = c;  r(0, 1) = -s;
    r(1, 0) = s;  r(1, 1) = c;
    return r;
}

Mat4 Mat4::rotation_euler(const Vec3& euler_radians) {
    // ZYX 顺序 (AE 兼容)
    return rotation_z(euler_radians.z) * rotation_y(euler_radians.y) * rotation_x(euler_radians.x);
}

Mat4 Mat4::look_at(const Vec3& eye, const Vec3& target, const Vec3& up) {
    Vec3 f = (target - eye).normalized();
    Vec3 r = Vec3::cross(f, up).normalized();
    Vec3 u = Vec3::cross(r, f);

    Mat4 result;
    result(0, 0) = r.x;  result(0, 1) = r.y;  result(0, 2) = r.z;
    result(1, 0) = u.x;  result(1, 1) = u.y;  result(1, 2) = u.z;
    result(2, 0) = -f.x; result(2, 1) = -f.y; result(2, 2) = -f.z;
    result(0, 3) = -Vec3::dot(r, eye);
    result(1, 3) = -Vec3::dot(u, eye);
    result(2, 3) = Vec3::dot(f, eye);
    return result;
}

Mat4 Mat4::perspective(f32 fov_y_radians, f32 aspect, f32 near_plane, f32 far_plane) {
    f32 tan_half = std::tan(fov_y_radians * 0.5f);
    Mat4 r;
    std::fill(r.m.begin(), r.m.end(), 0.0f);
    r(0, 0) = 1.0f / (aspect * tan_half);
    r(1, 1) = 1.0f / tan_half;
    r(2, 2) = -(far_plane + near_plane) / (far_plane - near_plane);
    r(2, 3) = -(2.0f * far_plane * near_plane) / (far_plane - near_plane);
    r(3, 2) = -1.0f;
    return r;
}

Mat4 Mat4::orthographic(f32 left, f32 right, f32 bottom, f32 top, f32 near_plane, f32 far_plane) {
    Mat4 r;
    std::fill(r.m.begin(), r.m.end(), 0.0f);
    r(0, 0) = 2.0f / (right - left);
    r(1, 1) = 2.0f / (top - bottom);
    r(2, 2) = -2.0f / (far_plane - near_plane);
    r(0, 3) = -(right + left) / (right - left);
    r(1, 3) = -(top + bottom) / (top - bottom);
    r(2, 3) = -(far_plane + near_plane) / (far_plane - near_plane);
    r(3, 3) = 1.0f;
    return r;
}
Mat4 Mat4::operator*(const Mat4& other) const {
    Mat4 result;
    std::fill(result.m.begin(), result.m.end(), 0.0f);
    for (i32 col = 0; col < 4; ++col) {
        for (i32 row = 0; row < 4; ++row) {
            for (i32 k = 0; k < 4; ++k) {
                result(row, col) += (*this)(row, k) * other(k, col);
            }
        }
    }
    return result;
}

Vec4 Mat4::operator*(const Vec4& v) const {
    return {
        m[0]*v.x + m[4]*v.y + m[8]*v.z  + m[12]*v.w,
        m[1]*v.x + m[5]*v.y + m[9]*v.z  + m[13]*v.w,
        m[2]*v.x + m[6]*v.y + m[10]*v.z + m[14]*v.w,
        m[3]*v.x + m[7]*v.y + m[11]*v.z + m[15]*v.w
    };
}

Vec3 Mat4::transform_point(const Vec3& p) const {
    Vec4 r = (*this) * Vec4(p, 1.0f);
    return r.perspective_divide();
}

Vec3 Mat4::transform_direction(const Vec3& d) const {
    return {
        m[0]*d.x + m[4]*d.y + m[8]*d.z,
        m[1]*d.x + m[5]*d.y + m[9]*d.z,
        m[2]*d.x + m[6]*d.y + m[10]*d.z
    };
}

Mat4 Mat4::transposed() const {
    Mat4 r;
    for (i32 i = 0; i < 4; ++i)
        for (i32 j = 0; j < 4; ++j)
            r(i, j) = (*this)(j, i);
    return r;
}

Mat4 Mat4::inversed() const {
    // Cofactor expansion for 4x4 matrix inverse
    const f32* s = m.data();
    f32 inv[16];

    inv[0]  =  s[5]*s[10]*s[15] - s[5]*s[11]*s[14] - s[9]*s[6]*s[15]
             + s[9]*s[7]*s[14]  + s[13]*s[6]*s[11] - s[13]*s[7]*s[10];
    inv[4]  = -s[4]*s[10]*s[15] + s[4]*s[11]*s[14] + s[8]*s[6]*s[15]
             - s[8]*s[7]*s[14]  - s[12]*s[6]*s[11] + s[12]*s[7]*s[10];
    inv[8]  =  s[4]*s[9]*s[15]  - s[4]*s[11]*s[13] - s[8]*s[5]*s[15]
             + s[8]*s[7]*s[13]  + s[12]*s[5]*s[11] - s[12]*s[7]*s[9];
    inv[12] = -s[4]*s[9]*s[14]  + s[4]*s[10]*s[13] + s[8]*s[5]*s[14]
             - s[8]*s[6]*s[13]  - s[12]*s[5]*s[10] + s[12]*s[6]*s[9];

    inv[1]  = -s[1]*s[10]*s[15] + s[1]*s[11]*s[14] + s[9]*s[2]*s[15]
             - s[9]*s[3]*s[14]  - s[13]*s[2]*s[11] + s[13]*s[3]*s[10];
    inv[5]  =  s[0]*s[10]*s[15] - s[0]*s[11]*s[14] - s[8]*s[2]*s[15]
             + s[8]*s[3]*s[14]  + s[12]*s[2]*s[11] - s[12]*s[3]*s[10];
    inv[9]  = -s[0]*s[9]*s[15]  + s[0]*s[11]*s[13] + s[8]*s[1]*s[15]
             - s[8]*s[3]*s[13]  - s[12]*s[1]*s[11] + s[12]*s[3]*s[9];
    inv[13] =  s[0]*s[9]*s[14]  - s[0]*s[10]*s[13] - s[8]*s[1]*s[14]
             + s[8]*s[2]*s[13]  + s[12]*s[1]*s[10] - s[12]*s[2]*s[9];

    inv[2]  =  s[1]*s[6]*s[15] - s[1]*s[7]*s[14] - s[5]*s[2]*s[15]
             + s[5]*s[3]*s[14] + s[13]*s[2]*s[7]  - s[13]*s[3]*s[6];
    inv[6]  = -s[0]*s[6]*s[15] + s[0]*s[7]*s[14] + s[4]*s[2]*s[15]
             - s[4]*s[3]*s[14] - s[12]*s[2]*s[7]  + s[12]*s[3]*s[6];
    inv[10] =  s[0]*s[5]*s[15] - s[0]*s[7]*s[13] - s[4]*s[1]*s[15]
             + s[4]*s[3]*s[13] + s[12]*s[1]*s[7]  - s[12]*s[3]*s[5];
    inv[14] = -s[0]*s[5]*s[14] + s[0]*s[6]*s[13] + s[4]*s[1]*s[14]
             - s[4]*s[2]*s[13] - s[12]*s[1]*s[6]  + s[12]*s[2]*s[5];

    inv[3]  = -s[1]*s[6]*s[11] + s[1]*s[7]*s[10] + s[5]*s[2]*s[11]
             - s[5]*s[3]*s[10] - s[9]*s[2]*s[7]   + s[9]*s[3]*s[6];
    inv[7]  =  s[0]*s[6]*s[11] - s[0]*s[7]*s[10] - s[4]*s[2]*s[11]
             + s[4]*s[3]*s[10] + s[8]*s[2]*s[7]   - s[8]*s[3]*s[6];
    inv[11] = -s[0]*s[5]*s[11] + s[0]*s[7]*s[9]  + s[4]*s[1]*s[11]
             - s[4]*s[3]*s[9]  - s[8]*s[1]*s[7]   + s[8]*s[3]*s[5];
    inv[15] =  s[0]*s[5]*s[10] - s[0]*s[6]*s[9]  - s[4]*s[1]*s[10]
             + s[4]*s[2]*s[9]  + s[8]*s[1]*s[6]   - s[8]*s[2]*s[5];

    f32 det = s[0]*inv[0] + s[1]*inv[4] + s[2]*inv[8] + s[3]*inv[12];
    if (std::abs(det) < kEpsilon) return Mat4::identity();

    f32 inv_det = 1.0f / det;
    Mat4 result;
    for (i32 i = 0; i < 16; ++i)
        result.m[i] = inv[i] * inv_det;
    return result;
}
// ============================================================================
// Camera3D 实现
// ============================================================================

Camera3D::Camera3D() = default;
Camera3D::~Camera3D() = default;

void Camera3D::set_projection_type(ProjectionType type) {
    projection_type_ = type;
    notify_changed();
}

void Camera3D::set_fov(f32 fov_degrees) {
    fov_degrees_ = clamp_f(fov_degrees, 0.1f, 179.9f);
    // 同步更新焦距
    focal_length_mm_ = (sensor_width_mm_ * 0.5f) / std::tan(fov_degrees_ * kDegToRad * 0.5f);
    notify_changed();
}

void Camera3D::set_near_clip(f32 near_val) {
    near_clip_ = std::max(0.001f, near_val);
    notify_changed();
}

void Camera3D::set_far_clip(f32 far_val) {
    far_clip_ = std::max(near_clip_ + 0.01f, far_val);
    notify_changed();
}

void Camera3D::set_focal_length(f32 mm) {
    focal_length_mm_ = std::max(1.0f, mm);
    // 从焦距计算 FOV
    fov_degrees_ = fov_from_focal_length();
    notify_changed();
}

void Camera3D::set_aperture(f32 mm) {
    aperture_mm_ = std::max(1.0f, mm);
    notify_changed();
}

void Camera3D::set_sensor_size(f32 width_mm, f32 height_mm) {
    sensor_width_mm_ = std::max(1.0f, width_mm);
    sensor_height_mm_ = std::max(1.0f, height_mm);
    fov_degrees_ = fov_from_focal_length();
    notify_changed();
}

void Camera3D::set_ortho_size(f32 size) {
    ortho_size_ = std::max(0.01f, size);
    notify_changed();
}

void Camera3D::set_position(const Vec3& pos) {
    position_ = pos;
    notify_changed();
}

void Camera3D::set_rotation(const Vec3& euler_degrees) {
    rotation_degrees_ = euler_degrees;
    use_look_at_ = false;
    notify_changed();
}

void Camera3D::set_look_at(const Vec3& target) {
    look_at_target_ = target;
    use_look_at_ = true;
    notify_changed();
}

void Camera3D::set_look_at(const Vec3& target, const Vec3& up) {
    look_at_target_ = target;
    up_hint_ = up;
    use_look_at_ = true;
    notify_changed();
}

void Camera3D::set_dof_params(const DepthOfFieldParams& params) {
    dof_params_ = params;
    notify_changed();
}

Mat4 Camera3D::view_matrix() const {
    if (use_look_at_) {
        return Mat4::look_at(position_, look_at_target_, up_hint_);
    }

    // 从位置和旋转构建视图矩阵
    Vec3 rad = {
        rotation_degrees_.x * kDegToRad,
        rotation_degrees_.y * kDegToRad,
        rotation_degrees_.z * kDegToRad
    };
    Mat4 rot = Mat4::rotation_euler(rad);
    Mat4 trans = Mat4::translation(-position_);
    return rot.transposed() * trans;
}

Mat4 Camera3D::projection_matrix(f32 aspect_ratio) const {
    if (projection_type_ == ProjectionType::Perspective) {
        f32 fov_rad = fov_degrees_ * kDegToRad;
        return Mat4::perspective(fov_rad, aspect_ratio, near_clip_, far_clip_);
    } else {
        f32 half_h = ortho_size_ * 0.5f;
        f32 half_w = half_h * aspect_ratio;
        return Mat4::orthographic(-half_w, half_w, -half_h, half_h, near_clip_, far_clip_);
    }
}

Mat4 Camera3D::view_projection_matrix(f32 aspect_ratio) const {
    return projection_matrix(aspect_ratio) * view_matrix();
}

Vec3 Camera3D::forward() const {
    if (use_look_at_) {
        return (look_at_target_ - position_).normalized();
    }
    Vec3 rad = {
        rotation_degrees_.x * kDegToRad,
        rotation_degrees_.y * kDegToRad,
        rotation_degrees_.z * kDegToRad
    };
    Mat4 rot = Mat4::rotation_euler(rad);
    return rot.transform_direction({0.0f, 0.0f, -1.0f}).normalized();
}

Vec3 Camera3D::right() const {
    Vec3 fwd = forward();
    return Vec3::cross(fwd, up_hint_).normalized();
}

Vec3 Camera3D::up() const {
    Vec3 fwd = forward();
    Vec3 r = right();
    return Vec3::cross(r, fwd).normalized();
}

void Camera3D::evaluate_at(const Rational& time) {
    // 从动画管理器获取当前帧的参数
    (void)time;
    // TODO: 从 animation_ 读取关键帧值
    notify_changed();
}

void Camera3D::notify_changed() {
    on_changed_.emit();
}

f32 Camera3D::fov_from_focal_length() const {
    // FOV = 2 * atan(sensor_width / (2 * focal_length))
    return 2.0f * std::atan(sensor_width_mm_ / (2.0f * focal_length_mm_)) * kRadToDeg;
}
// ============================================================================
// Light3D 实现
// ============================================================================

Light3D::Light3D() = default;

Light3D::Light3D(LightType type) : type_(type) {
    if (type == LightType::Directional) {
        direction_ = {0.0f, -1.0f, 0.0f};
        attenuation_ = {1.0f, 0.0f, 0.0f};
    } else if (type == LightType::Spot) {
        cone_angle_degrees_ = 45.0f;
        penumbra_degrees_ = 5.0f;
    } else if (type == LightType::Ambient) {
        intensity_ = 0.3f;
    }
}

Light3D::~Light3D() = default;

void Light3D::set_type(LightType type) { type_ = type; on_changed_.emit(); }
void Light3D::set_color(const Vec3& rgb) { color_ = rgb; on_changed_.emit(); }
void Light3D::set_intensity(f32 intensity) { intensity_ = std::max(0.0f, intensity); on_changed_.emit(); }
void Light3D::set_position(const Vec3& pos) { position_ = pos; on_changed_.emit(); }
void Light3D::set_direction(const Vec3& dir) { direction_ = dir.normalized(); on_changed_.emit(); }

void Light3D::set_cone_angle(f32 degrees) {
    cone_angle_degrees_ = clamp_f(degrees, 0.1f, 180.0f);
    on_changed_.emit();
}

void Light3D::set_penumbra(f32 degrees) {
    penumbra_degrees_ = clamp_f(degrees, 0.0f, cone_angle_degrees_);
    on_changed_.emit();
}

void Light3D::set_attenuation(const Attenuation& atten) { attenuation_ = atten; on_changed_.emit(); }
void Light3D::set_cast_shadows(bool enabled) { cast_shadows_ = enabled; on_changed_.emit(); }

void Light3D::set_shadow_map_size(i32 size) {
    shadow_map_size_ = std::max(64, std::min(4096, size));
    on_changed_.emit();
}

void Light3D::set_shadow_bias(f32 bias) {
    shadow_bias_ = std::max(0.0f, bias);
    on_changed_.emit();
}

void Light3D::evaluate_at(const Rational& time) {
    (void)time;
    // TODO: 从 animation_ 读取关键帧值
    on_changed_.emit();
}
// ============================================================================
// Scene3D 实现
// ============================================================================

Scene3D::Scene3D() {
    camera_ = std::make_shared<Camera3D>();
}

Scene3D::~Scene3D() = default;

void Scene3D::add_layer(const Scene3DLayer& layer) {
    layers_.push_back(layer);
}

void Scene3D::remove_layer(i32 layer_id) {
    layers_.erase(
        std::remove_if(layers_.begin(), layers_.end(),
            [layer_id](const Scene3DLayer& l) { return l.layer_id == layer_id; }),
        layers_.end());
}

void Scene3D::clear_layers() {
    layers_.clear();
}

void Scene3D::set_camera(std::shared_ptr<Camera3D> camera) {
    camera_ = std::move(camera);
}

void Scene3D::add_light(std::shared_ptr<Light3D> light) {
    lights_.push_back(std::move(light));
}

void Scene3D::remove_light(i32 index) {
    if (index >= 0 && index < static_cast<i32>(lights_.size())) {
        lights_.erase(lights_.begin() + index);
    }
}

void Scene3D::clear_lights() {
    lights_.clear();
}

void Scene3D::set_environment(const EnvironmentSettings& env) {
    environment_ = env;
}

void Scene3D::set_fog(const FogParams& fog) {
    fog_ = fog;
}

void Scene3D::evaluate_at(const Rational& time) {
    if (camera_) camera_->evaluate_at(time);
    for (auto& light : lights_) {
        if (light) light->evaluate_at(time);
    }
}

// ============================================================================
// ShadowMap 实现
// ============================================================================

ShadowMap::ShadowMap() = default;
ShadowMap::~ShadowMap() = default;

void ShadowMap::allocate(i32 size) {
    size_ = size;
    depth_buffer_.resize(size * size, 1.0f);
}

void ShadowMap::clear() {
    std::fill(depth_buffer_.begin(), depth_buffer_.end(), 1.0f);
}

void ShadowMap::set_depth(i32 x, i32 y, f32 depth) {
    if (x >= 0 && x < size_ && y >= 0 && y < size_) {
        i32 idx = y * size_ + x;
        depth_buffer_[idx] = std::min(depth_buffer_[idx], depth);
    }
}

f32 ShadowMap::get_depth(i32 x, i32 y) const {
    if (x >= 0 && x < size_ && y >= 0 && y < size_) {
        return depth_buffer_[y * size_ + x];
    }
    return 1.0f;
}

bool ShadowMap::is_in_shadow(const Vec3& world_pos, f32 bias) const {
    // 将世界坐标变换到光源空间
    Vec4 light_space = light_vp_ * Vec4(world_pos, 1.0f);
    Vec3 ndc = light_space.perspective_divide();

    // 变换到 [0, 1] 范围
    f32 u = ndc.x * 0.5f + 0.5f;
    f32 v = ndc.y * 0.5f + 0.5f;
    f32 current_depth = ndc.z * 0.5f + 0.5f;

    if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f) return false;

    i32 sx = static_cast<i32>(u * (size_ - 1));
    i32 sy = static_cast<i32>(v * (size_ - 1));
    f32 stored_depth = get_depth(sx, sy);

    return (current_depth - bias) > stored_depth;
}

void ShadowMap::set_light_matrix(const Mat4& vp) {
    light_vp_ = vp;
}
// ============================================================================
// Renderer3D 实现
// ============================================================================

Renderer3D::Renderer3D() = default;
Renderer3D::~Renderer3D() = default;

void Renderer3D::set_antialiasing(bool enabled) { antialiasing_ = enabled; }
void Renderer3D::set_aa_samples(i32 samples) { aa_samples_ = std::max(1, samples); }
void Renderer3D::set_shadow_enabled(bool enabled) { shadow_enabled_ = enabled; }
void Renderer3D::set_dof_enabled(bool enabled) { dof_enabled_ = enabled; }
void Renderer3D::set_fog_enabled(bool enabled) { fog_enabled_ = enabled; }

void Renderer3D::render(const Scene3D& scene, f32* output, i32 width, i32 height) {
    auto start_time = std::chrono::high_resolution_clock::now();

    last_stats_ = RenderStats{};

    if (!scene.camera() || width <= 0 || height <= 0 || !output) return;

    const Camera3D& camera = *scene.camera();
    f32 aspect = static_cast<f32>(width) / static_cast<f32>(height);

    // 1. 清空缓冲区
    clear_buffers(width, height, scene.environment().background_color);

    // 2. 生成阴影贴图
    if (shadow_enabled_) {
        generate_shadow_maps(scene, width, height);
    }

    // 3. 图层排序 (深度排序)
    std::vector<Scene3DLayer> sorted_layers = scene.layers();
    sort_layers(sorted_layers, camera);

    // 4. 渲染每个图层
    for (const auto& layer : sorted_layers) {
        render_layer(layer, camera, scene.lights(), aspect, width, height);
        last_stats_.layers_rendered++;
    }

    // 5. 后处理: 雾效果
    if (fog_enabled_ && scene.fog().mode != FogMode::None) {
        apply_fog(scene.fog(), camera, width, height);
    }

    // 6. 后处理: 景深
    if (dof_enabled_ && camera.dof_params().enabled) {
        apply_depth_of_field(camera.dof_params(), camera, width, height);
    }

    // 7. 输出到目标缓冲区
    std::memcpy(output, color_buffer_.data(), width * height * 4 * sizeof(f32));

    auto end_time = std::chrono::high_resolution_clock::now();
    last_stats_.render_time_ms = std::chrono::duration<f64, std::milli>(end_time - start_time).count();

    on_render_complete_.emit(last_stats_);
}

void Renderer3D::clear_buffers(i32 width, i32 height, const Vec3& bg_color) {
    i32 pixel_count = width * height;

    color_buffer_.resize(pixel_count * 4);
    depth_buffer_.resize(pixel_count);
    normal_buffer_.resize(pixel_count * 3);
    world_pos_buffer_.resize(pixel_count * 3);

    // 填充背景色
    for (i32 i = 0; i < pixel_count; ++i) {
        color_buffer_[i * 4 + 0] = bg_color.x;
        color_buffer_[i * 4 + 1] = bg_color.y;
        color_buffer_[i * 4 + 2] = bg_color.z;
        color_buffer_[i * 4 + 3] = 1.0f;
        depth_buffer_[i] = 1.0f;  // 最远
        normal_buffer_[i * 3 + 0] = 0.0f;
        normal_buffer_[i * 3 + 1] = 0.0f;
        normal_buffer_[i * 3 + 2] = 1.0f;
        world_pos_buffer_[i * 3 + 0] = 0.0f;
        world_pos_buffer_[i * 3 + 1] = 0.0f;
        world_pos_buffer_[i * 3 + 2] = 0.0f;
    }
}

void Renderer3D::sort_layers(std::vector<Scene3DLayer>& layers, const Camera3D& camera) {
    Mat4 view = camera.view_matrix();

    // 计算每个图层中心在摄像机空间的深度
    for (auto& layer : layers) {
        Vec3 center = {layer.transform.position_x,
                       layer.transform.position_y,
                       layer.transform.position_z};
        Vec3 view_pos = view.transform_point(center);
        layer.sort_depth = view_pos.z;  // 负值 = 在摄像机前方
    }

    // 从远到近排序 (画家算法, 先画远处)
    std::sort(layers.begin(), layers.end(),
        [](const Scene3DLayer& a, const Scene3DLayer& b) {
            return a.sort_depth < b.sort_depth;  // 更负 = 更远
        });
}
void Renderer3D::generate_shadow_maps(const Scene3D& scene, i32 width, i32 height) {
    shadow_maps_.clear();

    for (const auto& light : scene.lights()) {
        if (!light || !light->cast_shadows()) continue;

        ShadowMap sm;
        i32 sm_size = light->shadow_map_size();
        sm.allocate(sm_size);
        sm.clear();

        // 构建光源的视图-投影矩阵
        Mat4 light_view;
        Mat4 light_proj;

        if (light->type() == LightType::Directional) {
            // 方向光: 正交投影
            Vec3 light_pos = light->direction() * -500.0f;
            light_view = Mat4::look_at(light_pos, {0, 0, 0}, {0, 1, 0});
            light_proj = Mat4::orthographic(-500, 500, -500, 500, 0.1f, 2000.0f);
        } else if (light->type() == LightType::Spot) {
            // 聚光灯: 透视投影
            Vec3 target = light->position() + light->direction();
            light_view = Mat4::look_at(light->position(), target, {0, 1, 0});
            f32 fov_rad = light->cone_angle() * kDegToRad;
            light_proj = Mat4::perspective(fov_rad, 1.0f, 0.1f, 2000.0f);
        } else if (light->type() == LightType::Point) {
            // 点光源: 简化为单方向阴影
            Vec3 target = light->position() + Vec3(0, -1, 0);
            light_view = Mat4::look_at(light->position(), target, {0, 0, 1});
            light_proj = Mat4::perspective(kPi * 0.5f, 1.0f, 0.1f, 2000.0f);
        } else {
            continue;  // 环境光不产生阴影
        }

        Mat4 light_vp = light_proj * light_view;
        sm.set_light_matrix(light_vp);

        // 将每个图层渲染到阴影贴图
        for (const auto& layer : scene.layers()) {
            if (!layer.casts_shadow || !layer.pixel_data) continue;

            // 图层的 4 个角点 (在局部空间)
            f32 hw = layer.width * 0.5f;
            f32 hh = layer.height * 0.5f;
            Vec3 corners[4] = {
                {-hw, -hh, 0}, {hw, -hh, 0},
                {hw, hh, 0},   {-hw, hh, 0}
            };

            // 图层变换矩阵
            Mat4 layer_model = Mat4::translation({layer.transform.position_x,
                                                  layer.transform.position_y,
                                                  layer.transform.position_z})
                * Mat4::rotation_euler({layer.transform.rotation_x * kDegToRad,
                                        layer.transform.rotation_y * kDegToRad,
                                        layer.transform.rotation_z * kDegToRad})
                * Mat4::scale({layer.transform.scale_x,
                               layer.transform.scale_y,
                               layer.transform.scale_z});

            // 变换角点到光源空间
            Vec4 proj_corners[4];
            for (i32 i = 0; i < 4; ++i) {
                Vec3 world = layer_model.transform_point(corners[i]);
                proj_corners[i] = light_vp * Vec4(world, 1.0f);
            }

            // 光栅化三角形到阴影贴图 (简化: 只写深度)
            for (i32 tri = 0; tri < 2; ++tri) {
                i32 i0 = 0, i1 = tri + 1, i2 = tri + 2;
                Vec3 p0 = proj_corners[i0].perspective_divide();
                Vec3 p1 = proj_corners[i1].perspective_divide();
                Vec3 p2 = proj_corners[i2].perspective_divide();

                // NDC -> 阴影贴图坐标
                f32 sx0 = (p0.x * 0.5f + 0.5f) * sm_size;
                f32 sy0 = (p0.y * 0.5f + 0.5f) * sm_size;
                f32 sx1 = (p1.x * 0.5f + 0.5f) * sm_size;
                f32 sy1 = (p1.y * 0.5f + 0.5f) * sm_size;
                f32 sx2 = (p2.x * 0.5f + 0.5f) * sm_size;
                f32 sy2 = (p2.y * 0.5f + 0.5f) * sm_size;

                // 简化的三角形光栅化 (bounding box)
                i32 min_x = std::max(0, static_cast<i32>(std::min({sx0, sx1, sx2})));
                i32 max_x = std::min(sm_size - 1, static_cast<i32>(std::max({sx0, sx1, sx2})));
                i32 min_y = std::max(0, static_cast<i32>(std::min({sy0, sy1, sy2})));
                i32 max_y = std::min(sm_size - 1, static_cast<i32>(std::max({sy0, sy1, sy2})));

                for (i32 py = min_y; py <= max_y; ++py) {
                    for (i32 px = min_x; px <= max_x; ++px) {
                        // 重心坐标测试
                        f32 fx = px + 0.5f;
                        f32 fy = py + 0.5f;

                        f32 denom = (sy1 - sy2) * (sx0 - sx2) + (sx2 - sx1) * (sy0 - sy2);
                        if (std::abs(denom) < kEpsilon) continue;

                        f32 w0 = ((sy1 - sy2) * (fx - sx2) + (sx2 - sx1) * (fy - sy2)) / denom;
                        f32 w1 = ((sy2 - sy0) * (fx - sx2) + (sx0 - sx2) * (fy - sy2)) / denom;
                        f32 w2 = 1.0f - w0 - w1;

                        if (w0 >= 0 && w1 >= 0 && w2 >= 0) {
                            f32 depth = w0 * (p0.z * 0.5f + 0.5f)
                                      + w1 * (p1.z * 0.5f + 0.5f)
                                      + w2 * (p2.z * 0.5f + 0.5f);
                            sm.set_depth(px, py, depth);
                        }
                    }
                }
            }
        }

        shadow_maps_.push_back(std::move(sm));
        last_stats_.shadow_casters++;
    }
}
void Renderer3D::render_layer(const Scene3DLayer& layer, const Camera3D& camera,
                              const std::vector<std::shared_ptr<Light3D>>& lights,
                              f32 aspect, i32 width, i32 height) {
    if (!layer.pixel_data || layer.width <= 0 || layer.height <= 0) return;
    if (layer.opacity <= 0.0f) return;

    Mat4 view = camera.view_matrix();
    Mat4 proj = camera.projection_matrix(aspect);
    Mat4 vp = proj * view;

    // 图层模型矩阵
    Mat4 model = Mat4::translation({layer.transform.position_x,
                                     layer.transform.position_y,
                                     layer.transform.position_z})
        * Mat4::rotation_euler({layer.transform.rotation_x * kDegToRad,
                                layer.transform.rotation_y * kDegToRad,
                                layer.transform.rotation_z * kDegToRad})
        * Mat4::scale({layer.transform.scale_x,
                       layer.transform.scale_y,
                       layer.transform.scale_z});

    Mat4 mvp = vp * model;

    // 图层法线 (局部空间 Z 轴, 变换到世界空间)
    Vec3 local_normal = {0.0f, 0.0f, 1.0f};
    Vec3 world_normal = model.transform_direction(local_normal).normalized();

    // 背面剔除
    if (!layer.double_sided) {
        Vec3 cam_to_layer = Vec3{layer.transform.position_x,
                                  layer.transform.position_y,
                                  layer.transform.position_z} - camera.position();
        if (Vec3::dot(world_normal, cam_to_layer) > 0.0f) return;
    }

    // 图层的 4 个角点
    f32 hw = layer.width * 0.5f;
    f32 hh = layer.height * 0.5f;

    Vec3 local_corners[4] = {
        {-hw, -hh, 0}, {hw, -hh, 0},
        {hw, hh, 0},   {-hw, hh, 0}
    };

    // 变换到屏幕空间
    struct ScreenVert {
        f32 sx, sy, depth;
        f32 u, v;
        Vec3 world_pos;
    };

    ScreenVert screen_verts[4];
    bool all_behind = true;

    for (i32 i = 0; i < 4; ++i) {
        Vec3 world = model.transform_point(local_corners[i]);
        Vec4 clip = mvp * Vec4(local_corners[i], 1.0f);

        // 近平面裁剪
        if (clip.w > kEpsilon) all_behind = false;

        Vec3 ndc = clip.perspective_divide();
        screen_verts[i].sx = (ndc.x * 0.5f + 0.5f) * width;
        screen_verts[i].sy = (1.0f - (ndc.y * 0.5f + 0.5f)) * height;  // Y 翻转
        screen_verts[i].depth = ndc.z * 0.5f + 0.5f;
        screen_verts[i].u = (i == 0 || i == 3) ? 0.0f : 1.0f;
        screen_verts[i].v = (i < 2) ? 1.0f : 0.0f;
        screen_verts[i].world_pos = world;
    }

    if (all_behind) return;

    // 视线方向
    Vec3 cam_pos = camera.position();

    // 光栅化两个三角形 (0-1-2, 0-2-3)
    i32 tri_indices[2][3] = {{0, 1, 2}, {0, 2, 3}};

    for (i32 tri = 0; tri < 2; ++tri) {
        const ScreenVert& v0 = screen_verts[tri_indices[tri][0]];
        const ScreenVert& v1 = screen_verts[tri_indices[tri][1]];
        const ScreenVert& v2 = screen_verts[tri_indices[tri][2]];

        // Bounding box
        i32 min_x = std::max(0, static_cast<i32>(std::min({v0.sx, v1.sx, v2.sx})));
        i32 max_x = std::min(width - 1, static_cast<i32>(std::max({v0.sx, v1.sx, v2.sx})) + 1);
        i32 min_y = std::max(0, static_cast<i32>(std::min({v0.sy, v1.sy, v2.sy})));
        i32 max_y = std::min(height - 1, static_cast<i32>(std::max({v0.sy, v1.sy, v2.sy})) + 1);

        f32 denom = (v1.sy - v2.sy) * (v0.sx - v2.sx) + (v2.sx - v1.sx) * (v0.sy - v2.sy);
        if (std::abs(denom) < kEpsilon) continue;
        f32 inv_denom = 1.0f / denom;

        for (i32 py = min_y; py <= max_y; ++py) {
            for (i32 px = min_x; px <= max_x; ++px) {
                f32 fx = px + 0.5f;
                f32 fy = py + 0.5f;

                // 重心坐标
                f32 w0 = ((v1.sy - v2.sy) * (fx - v2.sx) + (v2.sx - v1.sx) * (fy - v2.sy)) * inv_denom;
                f32 w1 = ((v2.sy - v0.sy) * (fx - v2.sx) + (v0.sx - v2.sx) * (fy - v2.sy)) * inv_denom;
                f32 w2 = 1.0f - w0 - w1;

                if (w0 < 0 || w1 < 0 || w2 < 0) continue;

                // 插值
                f32 depth = w0 * v0.depth + w1 * v1.depth + w2 * v2.depth;
                f32 u = w0 * v0.u + w1 * v1.u + w2 * v2.u;
                f32 v = w0 * v0.v + w1 * v1.v + w2 * v2.v;
                Vec3 world_pos = v0.world_pos * w0 + v1.world_pos * w1 + v2.world_pos * w2;

                // Z-buffer 测试
                i32 pixel_idx = py * width + px;
                if (depth >= depth_buffer_[pixel_idx]) continue;

                // 采样图层纹理
                Vec3 texel = sample_layer_texel(layer, u, v);
                f32 tex_alpha = sample_layer_alpha(layer, u, v);
                f32 final_alpha = tex_alpha * layer.opacity;

                if (final_alpha < kEpsilon) continue;

                // 光照计算
                Vec3 view_dir = (cam_pos - world_pos).normalized();
                Vec3 lit_color = calculate_lighting(world_pos, world_normal, view_dir,
                                                    layer, lights,
                                                    EnvironmentSettings{});

                // 纹理 * 光照
                Vec3 final_rgb = {
                    texel.x * lit_color.x,
                    texel.y * lit_color.y,
                    texel.z * lit_color.z
                };

                Vec4 final_color = {final_rgb.x, final_rgb.y, final_rgb.z, final_alpha};
                write_pixel(px, py, width, depth, final_color, world_normal, world_pos);
                last_stats_.pixels_shaded++;
            }
        }
    }
}
// ============================================================================
// 光照计算
// ============================================================================

Vec3 Renderer3D::calculate_lighting(const Vec3& world_pos, const Vec3& normal,
                                    const Vec3& view_dir, const Scene3DLayer& material,
                                    const std::vector<std::shared_ptr<Light3D>>& lights,
                                    const EnvironmentSettings& env) const {
    // 环境光基础
    Vec3 result = {
        material.ambient_color.x * env.ambient_intensity * env.ambient_color.x,
        material.ambient_color.y * env.ambient_intensity * env.ambient_color.y,
        material.ambient_color.z * env.ambient_intensity * env.ambient_color.z
    };

    i32 shadow_idx = 0;
    for (const auto& light : lights) {
        if (!light) continue;

        if (light->type() == LightType::Ambient) {
            // 环境光: 均匀照亮
            result += Vec3{
                material.diffuse_color.x * light->color().x * light->intensity(),
                material.diffuse_color.y * light->color().y * light->intensity(),
                material.diffuse_color.z * light->color().z * light->intensity()
            };
            continue;
        }

        Vec3 light_dir;
        f32 attenuation_factor = 1.0f;
        f32 spot_factor = 1.0f;

        if (light->type() == LightType::Directional) {
            light_dir = (-light->direction()).normalized();
        } else {
            Vec3 to_light = light->position() - world_pos;
            f32 dist = to_light.length();
            light_dir = to_light / std::max(dist, kEpsilon);
            attenuation_factor = light->attenuation().calculate(dist);

            if (light->type() == LightType::Spot) {
                spot_factor = calculate_spot_factor(*light, -light_dir);
            }
        }

        // 阴影
        f32 shadow = 1.0f;
        if (shadow_enabled_ && light->cast_shadows() && shadow_idx < static_cast<i32>(shadow_maps_.size())) {
            shadow = 1.0f - shadow_factor(world_pos, shadow_idx) * 0.7f;
            shadow_idx++;
        }

        // Blinn-Phong
        Vec3 bp = blinn_phong(light_dir, view_dir, normal,
                              light->color(), light->intensity(), material);

        result += bp * (attenuation_factor * spot_factor * shadow);
    }

    // Clamp
    result.x = clamp01(result.x);
    result.y = clamp01(result.y);
    result.z = clamp01(result.z);
    return result;
}

Vec3 Renderer3D::blinn_phong(const Vec3& light_dir, const Vec3& view_dir,
                             const Vec3& normal, const Vec3& light_color,
                             f32 light_intensity, const Scene3DLayer& material) const {
    // Diffuse
    f32 n_dot_l = std::max(0.0f, Vec3::dot(normal, light_dir));
    Vec3 diffuse = {
        material.diffuse_color.x * light_color.x * n_dot_l * light_intensity,
        material.diffuse_color.y * light_color.y * n_dot_l * light_intensity,
        material.diffuse_color.z * light_color.z * n_dot_l * light_intensity
    };

    // Specular (Blinn-Phong half-vector)
    Vec3 half_vec = (light_dir + view_dir).normalized();
    f32 n_dot_h = std::max(0.0f, Vec3::dot(normal, half_vec));
    f32 spec_factor = std::pow(n_dot_h, material.shininess) * light_intensity;
    Vec3 specular = {
        material.specular_color.x * light_color.x * spec_factor,
        material.specular_color.y * light_color.y * spec_factor,
        material.specular_color.z * light_color.z * spec_factor
    };

    return diffuse + specular;
}

f32 Renderer3D::calculate_spot_factor(const Light3D& light, const Vec3& to_light) const {
    f32 cos_angle = Vec3::dot(to_light.normalized(), light.direction().normalized());
    f32 cos_outer = std::cos(light.cone_angle() * kDegToRad * 0.5f);
    f32 cos_inner = std::cos((light.cone_angle() - light.penumbra()) * kDegToRad * 0.5f);

    if (cos_angle < cos_outer) return 0.0f;
    if (cos_angle > cos_inner) return 1.0f;

    // 平滑衰减
    f32 t = (cos_angle - cos_outer) / std::max(cos_inner - cos_outer, kEpsilon);
    return t * t * (3.0f - 2.0f * t);  // smoothstep
}

f32 Renderer3D::shadow_factor(const Vec3& world_pos, i32 shadow_index) const {
    if (shadow_index < 0 || shadow_index >= static_cast<i32>(shadow_maps_.size())) {
        return 0.0f;
    }
    const ShadowMap& sm = shadow_maps_[shadow_index];
    return sm.is_in_shadow(world_pos, 0.005f) ? 1.0f : 0.0f;
}
// ============================================================================
// 后处理
// ============================================================================

void Renderer3D::apply_fog(const FogParams& fog, const Camera3D& camera, i32 width, i32 height) {
    if (fog.mode == FogMode::None) return;

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            i32 idx = y * width + x;
            f32 depth = depth_buffer_[idx];

            if (depth >= 1.0f) continue;  // 背景不受雾影响

            // 从深度缓冲区重建世界空间距离
            Vec3 wp = {
                world_pos_buffer_[idx * 3 + 0],
                world_pos_buffer_[idx * 3 + 1],
                world_pos_buffer_[idx * 3 + 2]
            };
            f32 dist = (wp - camera.position()).length();

            // 计算雾因子
            f32 fog_factor = 0.0f;
            switch (fog.mode) {
                case FogMode::Linear:
                    fog_factor = clamp01((dist - fog.start) / std::max(fog.end - fog.start, kEpsilon));
                    break;
                case FogMode::Exponential:
                    fog_factor = 1.0f - std::exp(-fog.density * dist);
                    break;
                case FogMode::Exponential2:
                    fog_factor = 1.0f - std::exp(-(fog.density * dist) * (fog.density * dist));
                    break;
                default:
                    break;
            }

            fog_factor = clamp01(fog_factor);

            // 混合雾色
            i32 ci = idx * 4;
            color_buffer_[ci + 0] = color_buffer_[ci + 0] * (1.0f - fog_factor) + fog.color.x * fog_factor;
            color_buffer_[ci + 1] = color_buffer_[ci + 1] * (1.0f - fog_factor) + fog.color.y * fog_factor;
            color_buffer_[ci + 2] = color_buffer_[ci + 2] * (1.0f - fog_factor) + fog.color.z * fog_factor;
        }
    }
}

f32 Renderer3D::circle_of_confusion(f32 depth, const DepthOfFieldParams& dof,
                                    const Camera3D& camera) const {
    // CoC = |S2 - S1| / S2 * f^2 / (N * (S1 - f))
    // S1 = focus distance, S2 = pixel depth, f = focal length, N = f-stop
    f32 f = dof.focal_length * 0.001f;  // mm -> m (简化为世界单位)
    f32 S1 = dof.focus_distance;
    f32 S2 = std::max(depth, kEpsilon);
    f32 N = dof.f_stop;

    if (std::abs(S1 - f) < kEpsilon) return 0.0f;

    f32 coc = std::abs(S2 - S1) / S2 * (f * f) / (N * (S1 - f));
    return clamp_f(coc, 0.0f, 30.0f);  // 限制最大模糊半径
}

void Renderer3D::apply_depth_of_field(const DepthOfFieldParams& dof, const Camera3D& camera,
                                      i32 width, i32 height) {
    if (!dof.enabled) return;

    // 复制原始颜色缓冲区
    std::vector<f32> src_buffer = color_buffer_;

    // 预计算每个像素的 CoC
    std::vector<f32> coc_buffer(width * height);
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            i32 idx = y * width + x;
            Vec3 wp = {
                world_pos_buffer_[idx * 3 + 0],
                world_pos_buffer_[idx * 3 + 1],
                world_pos_buffer_[idx * 3 + 2]
            };
            f32 dist = (wp - camera.position()).length();
            coc_buffer[idx] = circle_of_confusion(dist, dof, camera);
        }
    }

    // 应用散景模糊 (disc blur, 基于 CoC 半径)
    i32 max_samples = dof.quality;

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            i32 idx = y * width + x;
            f32 coc = coc_buffer[idx];

            if (coc < 0.5f) continue;  // 对焦区域, 不模糊

            f32 radius = coc;
            f32 sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f, sum_a = 0.0f;
            f32 total_weight = 0.0f;

            // 圆盘采样
            for (i32 s = 0; s < max_samples; ++s) {
                // 黄金角分布
                f32 r_frac = std::sqrt(static_cast<f32>(s + 1) / max_samples);
                f32 angle = s * 2.4f;  // 黄金角 ~137.5°

                f32 ox = std::cos(angle) * r_frac * radius;
                f32 oy = std::sin(angle) * r_frac * radius;

                i32 sx = x + static_cast<i32>(ox);
                i32 sy = y + static_cast<i32>(oy);

                if (sx < 0 || sx >= width || sy < 0 || sy >= height) continue;

                i32 si = sy * width + sx;
                f32 sample_coc = coc_buffer[si];

                // 权重: 只收集同样模糊或更模糊的像素
                f32 w = (sample_coc >= coc * 0.5f) ? 1.0f : 0.3f;

                sum_r += src_buffer[si * 4 + 0] * w;
                sum_g += src_buffer[si * 4 + 1] * w;
                sum_b += src_buffer[si * 4 + 2] * w;
                sum_a += src_buffer[si * 4 + 3] * w;
                total_weight += w;
            }

            if (total_weight > 0.0f) {
                f32 inv_w = 1.0f / total_weight;
                color_buffer_[idx * 4 + 0] = sum_r * inv_w;
                color_buffer_[idx * 4 + 1] = sum_g * inv_w;
                color_buffer_[idx * 4 + 2] = sum_b * inv_w;
                color_buffer_[idx * 4 + 3] = sum_a * inv_w;
            }
        }
    }
}
// ============================================================================
// 工具函数
// ============================================================================

void Renderer3D::write_pixel(i32 x, i32 y, i32 width, f32 depth,
                             const Vec4& color, const Vec3& normal, const Vec3& world_pos) {
    i32 idx = y * width + x;

    // Alpha 混合 (over 操作)
    f32 src_a = color.w;
    f32 dst_a = color_buffer_[idx * 4 + 3];
    f32 out_a = src_a + dst_a * (1.0f - src_a);

    if (out_a > kEpsilon) {
        f32 inv_a = 1.0f / out_a;
        color_buffer_[idx * 4 + 0] = (color.x * src_a + color_buffer_[idx * 4 + 0] * dst_a * (1.0f - src_a)) * inv_a;
        color_buffer_[idx * 4 + 1] = (color.y * src_a + color_buffer_[idx * 4 + 1] * dst_a * (1.0f - src_a)) * inv_a;
        color_buffer_[idx * 4 + 2] = (color.z * src_a + color_buffer_[idx * 4 + 2] * dst_a * (1.0f - src_a)) * inv_a;
        color_buffer_[idx * 4 + 3] = out_a;
    }

    // 更新深度和辅助缓冲区
    depth_buffer_[idx] = depth;
    normal_buffer_[idx * 3 + 0] = normal.x;
    normal_buffer_[idx * 3 + 1] = normal.y;
    normal_buffer_[idx * 3 + 2] = normal.z;
    world_pos_buffer_[idx * 3 + 0] = world_pos.x;
    world_pos_buffer_[idx * 3 + 1] = world_pos.y;
    world_pos_buffer_[idx * 3 + 2] = world_pos.z;
}

Vec3 Renderer3D::sample_layer_texel(const Scene3DLayer& layer, f32 u, f32 v) const {
    // 双线性插值
    f32 fx = clamp_f(u, 0.0f, 1.0f) * (layer.width - 1);
    f32 fy = clamp_f(v, 0.0f, 1.0f) * (layer.height - 1);

    i32 x0 = static_cast<i32>(fx);
    i32 y0 = static_cast<i32>(fy);
    i32 x1 = std::min(x0 + 1, layer.width - 1);
    i32 y1 = std::min(y0 + 1, layer.height - 1);

    f32 tx = fx - x0;
    f32 ty = fy - y0;

    auto sample = [&](i32 sx, i32 sy) -> Vec3 {
        i32 i = (sy * layer.width + sx) * 4;
        return {layer.pixel_data[i], layer.pixel_data[i + 1], layer.pixel_data[i + 2]};
    };

    Vec3 c00 = sample(x0, y0);
    Vec3 c10 = sample(x1, y0);
    Vec3 c01 = sample(x0, y1);
    Vec3 c11 = sample(x1, y1);

    Vec3 top = Vec3::lerp(c00, c10, tx);
    Vec3 bot = Vec3::lerp(c01, c11, tx);
    return Vec3::lerp(top, bot, ty);
}

f32 Renderer3D::sample_layer_alpha(const Scene3DLayer& layer, f32 u, f32 v) const {
    f32 fx = clamp_f(u, 0.0f, 1.0f) * (layer.width - 1);
    f32 fy = clamp_f(v, 0.0f, 1.0f) * (layer.height - 1);

    i32 x0 = static_cast<i32>(fx);
    i32 y0 = static_cast<i32>(fy);
    i32 x1 = std::min(x0 + 1, layer.width - 1);
    i32 y1 = std::min(y0 + 1, layer.height - 1);

    f32 tx = fx - x0;
    f32 ty = fy - y0;

    f32 a00 = layer.pixel_data[(y0 * layer.width + x0) * 4 + 3];
    f32 a10 = layer.pixel_data[(y0 * layer.width + x1) * 4 + 3];
    f32 a01 = layer.pixel_data[(y1 * layer.width + x0) * 4 + 3];
    f32 a11 = layer.pixel_data[(y1 * layer.width + x1) * 4 + 3];

    f32 top = a00 + (a10 - a00) * tx;
    f32 bot = a01 + (a11 - a01) * tx;
    return top + (bot - top) * ty;
}

// ============================================================================
// Camera3DNode 实现
// ============================================================================

Camera3DNode::Camera3DNode()
    : camera_(std::make_shared<Camera3D>()) {
}

Camera3DNode::~Camera3DNode() = default;

void Camera3DNode::set_projection_type(ProjectionType type) { camera_->set_projection_type(type); }
void Camera3DNode::set_fov(f32 degrees) { camera_->set_fov(degrees); }
void Camera3DNode::set_position(const Vec3& pos) { camera_->set_position(pos); }
void Camera3DNode::set_rotation(const Vec3& euler_degrees) { camera_->set_rotation(euler_degrees); }
void Camera3DNode::set_look_at(const Vec3& target) { camera_->set_look_at(target); }
void Camera3DNode::set_dof_params(const DepthOfFieldParams& params) { camera_->set_dof_params(params); }

void Camera3DNode::evaluate_at(const Rational& time) {
    camera_->evaluate_at(time);
}

void Camera3DNode::on_property_changed(const std::string& name) {
    (void)name;
    // TODO: 根据属性名称更新对应的摄像机参数
}

// ============================================================================
// Light3DNode 实现
// ============================================================================

Light3DNode::Light3DNode()
    : light_(std::make_shared<Light3D>()) {
}

Light3DNode::Light3DNode(LightType type)
    : light_(std::make_shared<Light3D>(type)) {
}

Light3DNode::~Light3DNode() = default;

void Light3DNode::set_light_type(LightType type) { light_->set_type(type); }
void Light3DNode::set_color(const Vec3& rgb) { light_->set_color(rgb); }
void Light3DNode::set_intensity(f32 intensity) { light_->set_intensity(intensity); }
void Light3DNode::set_position(const Vec3& pos) { light_->set_position(pos); }
void Light3DNode::set_direction(const Vec3& dir) { light_->set_direction(dir); }
void Light3DNode::set_cone_angle(f32 degrees) { light_->set_cone_angle(degrees); }
void Light3DNode::set_cast_shadows(bool enabled) { light_->set_cast_shadows(enabled); }

void Light3DNode::evaluate_at(const Rational& time) {
    light_->evaluate_at(time);
}

void Light3DNode::on_property_changed(const std::string& name) {
    (void)name;
    // TODO: 根据属性名称更新对应的光源参数
}

} // namespace hola
