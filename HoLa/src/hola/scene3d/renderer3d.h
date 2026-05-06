#pragma once

#include "hola/core/status.h"
#include "hola/img/image.h"
#include "hola/scene3d/camera.h"
#include "hola/scene3d/light.h"
#include "hola/scene3d/mesh.h"
#include "hola/scene3d/particles.h"
#include "hola/scene3d/scene_graph.h"

#include <string_view>
#include <vector>

namespace hola::scene3d {

struct RenderSettings {
    i32 width = 1920;
    i32 height = 1080;
    bool wireframe = false;
    bool backface_cull = true;
    bool enable_particles = true;
    bool enable_lighting = true;
    bool enable_shadows = true;
    bool enable_depth_of_field = true;
    i32 msaa_samples = 1;
    f32 ambient_light = 0.15f;
    algo::Vec3 background_color{0.02f, 0.02f, 0.025f};

    Status validate() const;
    i64 pixel_count() const;
};

struct SceneRenderAnalysis {
    i64 target_pixel_count = 0;
    i32 total_nodes = 0;
    i32 camera_count = 0;
    i32 light_count = 0;
    i32 mesh_count = 0;
    i32 particle_emitter_count = 0;
    i64 triangle_count = 0;
    i64 particle_budget = 0;
    bool has_visible_content = false;
    bool has_active_camera = false;
    algo::Vec3 bounds_min{0.0f, 0.0f, 0.0f};
    algo::Vec3 bounds_max{0.0f, 0.0f, 0.0f};
};

struct RenderCameraView {
    const Camera* camera = nullptr;
    algo::Vec3 world_position{0.0f, 0.0f, 0.0f};
    algo::Vec3 forward{0.0f, 0.0f, -1.0f};
    f32 aspect_ratio = 1.0f;
    algo::Mat4 view_matrix = algo::Mat4::identity();
    algo::Mat4 projection_matrix = algo::Mat4::identity();
    algo::Mat4 view_projection = algo::Mat4::identity();
};

struct MeshRenderItem {
    const MeshNode* node = nullptr;
    const MeshData* mesh = nullptr;
    algo::Mat4 world_matrix = algo::Mat4::identity();
    algo::Vec3 bounds_min{0.0f, 0.0f, 0.0f};
    algo::Vec3 bounds_max{0.0f, 0.0f, 0.0f};
    algo::Vec3 bounds_center{0.0f, 0.0f, 0.0f};
    f32 camera_distance = 0.0f;
    bool transparent = false;
};

struct LightRenderItem {
    const Light* light = nullptr;
    algo::Vec3 world_position{0.0f, 0.0f, 0.0f};
    algo::Vec3 world_direction{0.0f, 0.0f, -1.0f};
};

struct ParticleRenderItem {
    const ParticleEmitterNode* node = nullptr;
    algo::Mat4 world_matrix = algo::Mat4::identity();
    algo::Vec3 bounds_min{0.0f, 0.0f, 0.0f};
    algo::Vec3 bounds_max{0.0f, 0.0f, 0.0f};
    algo::Vec3 bounds_center{0.0f, 0.0f, 0.0f};
    i32 alive_count = 0;
    f32 camera_distance = 0.0f;
};

struct SceneRenderPlan {
    RenderSettings settings;
    SceneRenderAnalysis analysis;
    RenderCameraView camera;
    std::vector<MeshRenderItem> opaque_meshes;
    std::vector<MeshRenderItem> transparent_meshes;
    std::vector<LightRenderItem> lights;
    std::vector<ParticleRenderItem> particle_emitters;

    i32 total_draw_calls() const;
    bool empty() const;
    bool has_shadow_casters() const;
};

RenderSettings normalize_render_settings(RenderSettings settings);
Result<SceneRenderAnalysis> analyze_scene(
    const Scene& scene,
    const RenderSettings& settings = {});
Result<SceneRenderPlan> build_render_plan(
    const Scene& scene,
    const RenderSettings& settings = {},
    std::string_view preferred_camera_name = {});
Result<SceneRenderPlan> build_render_plan(
    const Scene& scene,
    const Camera& active_camera,
    const RenderSettings& settings = {});

class Renderer3D {
public:
    explicit Renderer3D(RenderSettings settings = {});

    Result<void> set_settings(RenderSettings settings);
    const RenderSettings& settings() const { return settings_; }

    Result<SceneRenderAnalysis> analyze(const Scene& scene) const;
    Result<SceneRenderPlan> prepare(
        const Scene& scene,
        std::string_view preferred_camera_name = {}) const;
    Result<SceneRenderPlan> prepare(
        const Scene& scene,
        const Camera& active_camera) const;
    Result<std::shared_ptr<img::Image>> render(
        const Scene& scene,
        const Camera& active_camera,
        RenderSettings settings) const;
    Result<std::shared_ptr<img::Image>> render(
        const Scene& scene,
        const Camera& active_camera) const;

private:
    RenderSettings settings_;
};

} // namespace hola::scene3d
