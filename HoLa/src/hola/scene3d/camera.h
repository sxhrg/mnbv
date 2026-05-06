#pragma once
#include "hola/scene3d/scene_graph.h"

namespace hola::scene3d {

class Camera : public SceneNode {
public:
    explicit Camera(std::string name);
    Type type() const override { return Type::Camera; }

    enum class Projection { Perspective, Orthographic };

    Projection projection() const { return projection_; }
    void set_projection(Projection p) { projection_ = p; }

    // Perspective params
    f32 fov_degrees() const { return fov_; }
    void set_fov(f32 degrees) { fov_ = degrees; }
    f32 near_clip() const { return near_; }
    f32 far_clip() const { return far_; }
    void set_clip(f32 near_val, f32 far_val) { near_ = near_val; far_ = far_val; }

    // Ortho params
    f32 ortho_size() const { return ortho_size_; }
    void set_ortho_size(f32 size) { ortho_size_ = size; }

    // Compute view matrix (inverse of world transform)
    algo::Mat4 view_matrix() const;

    // Compute projection matrix
    algo::Mat4 projection_matrix(f32 aspect_ratio) const;

    // Combined view-projection matrix
    algo::Mat4 view_projection(f32 aspect_ratio) const;

    // Depth of field
    f32 focal_distance = 10.0f;
    f32 aperture = 2.8f;
    bool dof_enabled = false;

private:
    Projection projection_ = Projection::Perspective;
    f32 fov_ = 60.0f;
    f32 near_ = 0.1f;
    f32 far_ = 1000.0f;
    f32 ortho_size_ = 10.0f;
};

} // namespace hola::scene3d
