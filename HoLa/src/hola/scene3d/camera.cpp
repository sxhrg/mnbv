#include "hola/scene3d/camera.h"
#include <cmath>

namespace hola::scene3d {

Camera::Camera(std::string name) : SceneNode(std::move(name)) {}

algo::Mat4 Camera::view_matrix() const {
    return world_matrix().inverse();
}

algo::Mat4 Camera::projection_matrix(f32 aspect_ratio) const {
    constexpr f32 deg2rad = 3.14159265358979323846f / 180.0f;
    if (projection_ == Projection::Perspective) {
        return algo::Mat4::perspective(fov_ * deg2rad, aspect_ratio, near_, far_);
    } else {
        f32 half_h = ortho_size_ * 0.5f;
        f32 half_w = half_h * aspect_ratio;
        return algo::Mat4::ortho(-half_w, half_w, -half_h, half_h, near_, far_);
    }
}

algo::Mat4 Camera::view_projection(f32 aspect_ratio) const {
    return projection_matrix(aspect_ratio) * view_matrix();
}

} // namespace hola::scene3d
