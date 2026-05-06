#include "hola/scene3d/renderer3d.h"
#include "hola/scene3d/renderer_bridge.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace hola::scene3d {

namespace {

constexpr char kRender3dDomain[] = "scene3d.renderer3d";

struct Bounds3D {
    algo::Vec3 min{0.0f, 0.0f, 0.0f};
    algo::Vec3 max{0.0f, 0.0f, 0.0f};

    algo::Vec3 center() const { return (min + max) * 0.5f; }
};

bool is_supported_msaa(i32 samples) {
    return samples == 1 || samples == 2 || samples == 4 || samples == 8;
}

bool is_finite_vec3(const algo::Vec3& value) {
    return std::isfinite(value.x)
        && std::isfinite(value.y)
        && std::isfinite(value.z);
}

f32 sanitize_color(f32 value) {
    if (!std::isfinite(value)) {
        return 0.0f;
    }
    return std::max(0.0f, value);
}

algo::Vec3 safe_normalize(algo::Vec3 value, algo::Vec3 fallback) {
    if (!is_finite_vec3(value) || value.length_sq() <= 1.0e-8f) {
        return fallback;
    }
    return value.normalize();
}

void expand_bounds(
    algo::Vec3 point,
    bool& has_bounds,
    algo::Vec3& min_corner,
    algo::Vec3& max_corner) {
    if (!is_finite_vec3(point)) {
        return;
    }

    if (!has_bounds) {
        min_corner = point;
        max_corner = point;
        has_bounds = true;
        return;
    }

    min_corner.x = std::min(min_corner.x, point.x);
    min_corner.y = std::min(min_corner.y, point.y);
    min_corner.z = std::min(min_corner.z, point.z);

    max_corner.x = std::max(max_corner.x, point.x);
    max_corner.y = std::max(max_corner.y, point.y);
    max_corner.z = std::max(max_corner.z, point.z);
}

std::optional<Bounds3D> transform_aabb(
    const MeshData::AABB& bounds,
    const algo::Mat4& world_matrix) {
    bool has_bounds = false;
    algo::Vec3 min_corner{0.0f, 0.0f, 0.0f};
    algo::Vec3 max_corner{0.0f, 0.0f, 0.0f};
    const std::array<algo::Vec3, 8> corners = {
        algo::Vec3{bounds.min.x, bounds.min.y, bounds.min.z},
        algo::Vec3{bounds.min.x, bounds.min.y, bounds.max.z},
        algo::Vec3{bounds.min.x, bounds.max.y, bounds.min.z},
        algo::Vec3{bounds.min.x, bounds.max.y, bounds.max.z},
        algo::Vec3{bounds.max.x, bounds.min.y, bounds.min.z},
        algo::Vec3{bounds.max.x, bounds.min.y, bounds.max.z},
        algo::Vec3{bounds.max.x, bounds.max.y, bounds.min.z},
        algo::Vec3{bounds.max.x, bounds.max.y, bounds.max.z},
    };

    for (const auto& corner : corners) {
        expand_bounds(world_matrix.transform_point(corner), has_bounds, min_corner, max_corner);
    }

    if (!has_bounds) {
        return std::nullopt;
    }
    return Bounds3D{min_corner, max_corner};
}

std::optional<Bounds3D> particle_world_bounds(const ParticleEmitterNode& emitter) {
    bool has_bounds = false;
    algo::Vec3 min_corner{0.0f, 0.0f, 0.0f};
    algo::Vec3 max_corner{0.0f, 0.0f, 0.0f};
    const algo::Mat4 world_matrix = emitter.world_matrix();
    const auto& particles = emitter.particle_system().alive_particles();

    if (particles.empty()) {
        expand_bounds(
            world_matrix.transform_point({0.0f, 0.0f, 0.0f}),
            has_bounds,
            min_corner,
            max_corner);
    } else {
        for (const auto& particle : particles) {
            expand_bounds(
                world_matrix.transform_point(particle.position),
                has_bounds,
                min_corner,
                max_corner);
        }
    }

    if (!has_bounds) {
        return std::nullopt;
    }
    return Bounds3D{min_corner, max_corner};
}

f32 distance_to_camera(const algo::Vec3& camera_position, const algo::Vec3& point) {
    if (!is_finite_vec3(camera_position) || !is_finite_vec3(point)) {
        return std::numeric_limits<f32>::max();
    }
    return camera_position.distance(point);
}

std::string_view node_name_view(const SceneNode* node) {
    return node != nullptr ? std::string_view(node->name()) : std::string_view{};
}

std::string_view light_name_view(const Light* light) {
    return light != nullptr ? std::string_view(light->name()) : std::string_view{};
}

const Camera* find_first_camera(
    const SceneNode& node,
    bool require_effective_visibility,
    bool inherited_visible) {
    const bool effective_visible = inherited_visible && node.visible;
    if (node.type() == SceneNode::Type::Camera
        && (!require_effective_visibility || effective_visible)) {
        return &static_cast<const Camera&>(node);
    }

    for (const auto& child : node.children()) {
        if (!child) {
            continue;
        }
        if (const Camera* camera = find_first_camera(
                *child,
                require_effective_visibility,
                effective_visible)) {
            return camera;
        }
    }
    return nullptr;
}

RenderCameraView make_camera_view(const Camera& camera, const RenderSettings& settings) {
    RenderCameraView view;
    view.camera = &camera;
    view.aspect_ratio = settings.height > 0
        ? static_cast<f32>(settings.width) / static_cast<f32>(settings.height)
        : 1.0f;
    view.world_position = camera.world_matrix().transform_point({0.0f, 0.0f, 0.0f});
    view.forward = safe_normalize(
        camera.world_matrix().transform_vector({0.0f, 0.0f, -1.0f}),
        {0.0f, 0.0f, -1.0f});
    view.view_matrix = camera.view_matrix();
    view.projection_matrix = camera.projection_matrix(view.aspect_ratio);
    view.view_projection = view.projection_matrix * view.view_matrix;
    return view;
}

void analyze_node(
    const SceneNode& node,
    SceneRenderAnalysis& analysis,
    bool& has_bounds,
    algo::Vec3& min_corner,
    algo::Vec3& max_corner,
    bool inherited_visible) {
    ++analysis.total_nodes;
    const bool effective_visible = inherited_visible && node.visible;

    switch (node.type()) {
        case SceneNode::Type::Camera: {
            ++analysis.camera_count;
            if (effective_visible) {
                analysis.has_active_camera = true;
                expand_bounds(
                    node.world_matrix().transform_point({0.0f, 0.0f, 0.0f}),
                    has_bounds,
                    min_corner,
                    max_corner);
            }
            break;
        }
        case SceneNode::Type::Light: {
            ++analysis.light_count;
            if (effective_visible) {
                expand_bounds(
                    node.world_matrix().transform_point({0.0f, 0.0f, 0.0f}),
                    has_bounds,
                    min_corner,
                    max_corner);
            }
            break;
        }
        case SceneNode::Type::Mesh: {
            ++analysis.mesh_count;
            const auto& mesh_node = static_cast<const MeshNode&>(node);
            analysis.triangle_count += mesh_node.mesh().triangle_count();
            if (effective_visible && !mesh_node.mesh().vertices.empty()) {
                analysis.has_visible_content = true;
                const auto world_bounds = transform_aabb(
                    mesh_node.mesh().bounding_box(),
                    mesh_node.world_matrix());
                if (world_bounds.has_value()) {
                    expand_bounds(world_bounds->min, has_bounds, min_corner, max_corner);
                    expand_bounds(world_bounds->max, has_bounds, min_corner, max_corner);
                }
            }
            break;
        }
        case SceneNode::Type::Particles: {
            ++analysis.particle_emitter_count;
            const auto& emitter = static_cast<const ParticleEmitterNode&>(node);
            analysis.particle_budget += emitter.particle_system().params().max_particles;
            if (effective_visible) {
                analysis.has_visible_content = true;
                const auto world_bounds = particle_world_bounds(emitter);
                if (world_bounds.has_value()) {
                    expand_bounds(world_bounds->min, has_bounds, min_corner, max_corner);
                    expand_bounds(world_bounds->max, has_bounds, min_corner, max_corner);
                }
            }
            break;
        }
        case SceneNode::Type::Empty:
        default:
            break;
    }

    for (const auto& child : node.children()) {
        if (child) {
            analyze_node(*child, analysis, has_bounds, min_corner, max_corner, effective_visible);
        }
    }
}

void collect_render_items(
    const SceneNode& node,
    bool inherited_visible,
    const RenderSettings& settings,
    const algo::Vec3& camera_position,
    SceneRenderPlan& plan) {
    const bool effective_visible = inherited_visible && node.visible;
    if (!effective_visible) {
        return;
    }

    switch (node.type()) {
        case SceneNode::Type::Mesh: {
            const auto& mesh_node = static_cast<const MeshNode&>(node);
            const auto& mesh = mesh_node.mesh();
            if (!mesh.vertices.empty() && mesh.indices.size() >= 3) {
                const auto world_bounds = transform_aabb(mesh.bounding_box(), mesh_node.world_matrix());
                if (world_bounds.has_value()) {
                    MeshRenderItem item;
                    item.node = &mesh_node;
                    item.mesh = &mesh;
                    item.world_matrix = mesh_node.world_matrix();
                    item.bounds_min = world_bounds->min;
                    item.bounds_max = world_bounds->max;
                    item.bounds_center = world_bounds->center();
                    item.camera_distance = distance_to_camera(camera_position, item.bounds_center);
                    item.transparent = mesh.material.opacity < 0.999f;

                    if (item.transparent) {
                        plan.transparent_meshes.push_back(std::move(item));
                    } else {
                        plan.opaque_meshes.push_back(std::move(item));
                    }
                }
            }
            break;
        }
        case SceneNode::Type::Light: {
            if (settings.enable_lighting) {
                const auto& light = static_cast<const Light&>(node);
                LightRenderItem item;
                item.light = &light;
                item.world_position = light.world_matrix().transform_point({0.0f, 0.0f, 0.0f});
                item.world_direction = safe_normalize(
                    light.world_matrix().transform_vector({0.0f, 0.0f, -1.0f}),
                    {0.0f, 0.0f, -1.0f});
                plan.lights.push_back(std::move(item));
            }
            break;
        }
        case SceneNode::Type::Particles: {
            if (settings.enable_particles) {
                const auto& emitter = static_cast<const ParticleEmitterNode&>(node);
                const auto world_bounds = particle_world_bounds(emitter);
                if (world_bounds.has_value()) {
                    ParticleRenderItem item;
                    item.node = &emitter;
                    item.world_matrix = emitter.world_matrix();
                    item.bounds_min = world_bounds->min;
                    item.bounds_max = world_bounds->max;
                    item.bounds_center = world_bounds->center();
                    item.alive_count = emitter.particle_system().alive_count();
                    item.camera_distance = distance_to_camera(camera_position, item.bounds_center);
                    plan.particle_emitters.push_back(std::move(item));
                }
            }
            break;
        }
        case SceneNode::Type::Camera:
        case SceneNode::Type::Empty:
        default:
            break;
    }

    for (const auto& child : node.children()) {
        if (child) {
            collect_render_items(*child, effective_visible, settings, camera_position, plan);
        }
    }
}

} // namespace

Status RenderSettings::validate() const {
    if (width <= 0 || height <= 0) {
        return Status::invalid_argument(
            "render dimensions must be positive",
            std::string(kRender3dDomain));
    }
    if (width > 32768 || height > 32768) {
        return Status::invalid_argument(
            "render dimensions exceed scene3d limits",
            std::string(kRender3dDomain));
    }
    if (!is_supported_msaa(msaa_samples)) {
        return Status::invalid_argument(
            "msaa_samples must be one of 1, 2, 4, or 8",
            std::string(kRender3dDomain));
    }
    if (!std::isfinite(ambient_light) || ambient_light < 0.0f || ambient_light > 1.0f) {
        return Status::invalid_argument(
            "ambient_light must be finite and within [0, 1]",
            std::string(kRender3dDomain));
    }
    if (!std::isfinite(background_color.x)
        || !std::isfinite(background_color.y)
        || !std::isfinite(background_color.z)) {
        return Status::invalid_argument(
            "background_color must contain finite components",
            std::string(kRender3dDomain));
    }
    return {};
}

i64 RenderSettings::pixel_count() const {
    if (width <= 0 || height <= 0) {
        return 0;
    }
    return static_cast<i64>(width) * static_cast<i64>(height);
}

i32 SceneRenderPlan::total_draw_calls() const {
    return static_cast<i32>(
        opaque_meshes.size()
        + transparent_meshes.size()
        + particle_emitters.size());
}

bool SceneRenderPlan::empty() const {
    return total_draw_calls() == 0;
}

bool SceneRenderPlan::has_shadow_casters() const {
    return std::any_of(
        lights.begin(),
        lights.end(),
        [](const LightRenderItem& item) {
            return item.light != nullptr && item.light->cast_shadows;
        });
}

RenderSettings normalize_render_settings(RenderSettings settings) {
    settings.width = std::clamp(settings.width, 1, 32768);
    settings.height = std::clamp(settings.height, 1, 32768);
    settings.ambient_light = std::clamp(
        std::isfinite(settings.ambient_light) ? settings.ambient_light : 0.15f,
        0.0f,
        1.0f);
    if (!is_supported_msaa(settings.msaa_samples)) {
        settings.msaa_samples = settings.msaa_samples <= 1
            ? 1
            : (settings.msaa_samples <= 2 ? 2 : (settings.msaa_samples <= 4 ? 4 : 8));
    }
    settings.background_color = {
        sanitize_color(settings.background_color.x),
        sanitize_color(settings.background_color.y),
        sanitize_color(settings.background_color.z),
    };
    return settings;
}

Result<SceneRenderAnalysis> analyze_scene(
    const Scene& scene,
    const RenderSettings& settings) {
    const RenderSettings normalized = normalize_render_settings(settings);
    HOLA_TRY(normalized.validate());

    SceneRenderAnalysis analysis;
    analysis.target_pixel_count = normalized.pixel_count();

    bool has_bounds = false;
    algo::Vec3 min_corner{
        std::numeric_limits<f32>::max(),
        std::numeric_limits<f32>::max(),
        std::numeric_limits<f32>::max(),
    };
    algo::Vec3 max_corner{
        -std::numeric_limits<f32>::max(),
        -std::numeric_limits<f32>::max(),
        -std::numeric_limits<f32>::max(),
    };

    analyze_node(scene.root(), analysis, has_bounds, min_corner, max_corner, true);

    if (has_bounds) {
        analysis.bounds_min = min_corner;
        analysis.bounds_max = max_corner;
    }

    return analysis;
}

Result<SceneRenderPlan> build_render_plan(
    const Scene& scene,
    const Camera& active_camera,
    const RenderSettings& settings) {
    const RenderSettings normalized = normalize_render_settings(settings);
    HOLA_TRY(normalized.validate());

    auto analysis = analyze_scene(scene, normalized);
    if (!analysis.ok()) {
        return analysis.error();
    }

    SceneRenderPlan plan;
    plan.settings = normalized;
    plan.analysis = analysis.value();
    plan.camera = make_camera_view(active_camera, normalized);
    plan.opaque_meshes.reserve(static_cast<size_t>(std::max(0, plan.analysis.mesh_count)));
    plan.transparent_meshes.reserve(static_cast<size_t>(std::max(0, plan.analysis.mesh_count)));
    plan.lights.reserve(static_cast<size_t>(std::max(0, plan.analysis.light_count)));
    plan.particle_emitters.reserve(
        static_cast<size_t>(std::max(0, plan.analysis.particle_emitter_count)));

    collect_render_items(
        scene.root(),
        true,
        normalized,
        plan.camera.world_position,
        plan);

    std::sort(
        plan.opaque_meshes.begin(),
        plan.opaque_meshes.end(),
        [](const MeshRenderItem& lhs, const MeshRenderItem& rhs) {
            if (lhs.camera_distance != rhs.camera_distance) {
                return lhs.camera_distance < rhs.camera_distance;
            }
            return node_name_view(lhs.node) < node_name_view(rhs.node);
        });

    std::sort(
        plan.transparent_meshes.begin(),
        plan.transparent_meshes.end(),
        [](const MeshRenderItem& lhs, const MeshRenderItem& rhs) {
            if (lhs.camera_distance != rhs.camera_distance) {
                return lhs.camera_distance > rhs.camera_distance;
            }
            return node_name_view(lhs.node) < node_name_view(rhs.node);
        });

    std::sort(
        plan.particle_emitters.begin(),
        plan.particle_emitters.end(),
        [](const ParticleRenderItem& lhs, const ParticleRenderItem& rhs) {
            if (lhs.camera_distance != rhs.camera_distance) {
                return lhs.camera_distance > rhs.camera_distance;
            }
            return node_name_view(lhs.node) < node_name_view(rhs.node);
        });

    std::sort(
        plan.lights.begin(),
        plan.lights.end(),
        [](const LightRenderItem& lhs, const LightRenderItem& rhs) {
            const bool lhs_shadow = lhs.light != nullptr && lhs.light->cast_shadows;
            const bool rhs_shadow = rhs.light != nullptr && rhs.light->cast_shadows;
            if (lhs_shadow != rhs_shadow) {
                return lhs_shadow > rhs_shadow;
            }

            const f32 lhs_intensity = lhs.light != nullptr ? lhs.light->intensity : 0.0f;
            const f32 rhs_intensity = rhs.light != nullptr ? rhs.light->intensity : 0.0f;
            if (lhs_intensity != rhs_intensity) {
                return lhs_intensity > rhs_intensity;
            }
            return light_name_view(lhs.light) < light_name_view(rhs.light);
        });

    return plan;
}

Result<SceneRenderPlan> build_render_plan(
    const Scene& scene,
    const RenderSettings& settings,
    std::string_view preferred_camera_name) {
    const RenderSettings normalized = normalize_render_settings(settings);
    HOLA_TRY(normalized.validate());

    auto analysis = analyze_scene(scene, normalized);
    if (!analysis.ok()) {
        return analysis.error();
    }

    const Camera* active_camera = nullptr;
    if (!preferred_camera_name.empty()) {
        SceneNode* node = scene.find(std::string(preferred_camera_name));
        if (node == nullptr) {
            return Status::not_found(
                "preferred Scene3D camera was not found",
                std::string(kRender3dDomain));
        }
        if (node->type() != SceneNode::Type::Camera) {
            return Status::invalid_argument(
                "preferred Scene3D node is not a camera",
                std::string(kRender3dDomain));
        }
        active_camera = &static_cast<const Camera&>(*node);
    } else {
        active_camera = find_first_camera(scene.root(), true, true);
        if (active_camera == nullptr) {
            active_camera = find_first_camera(scene.root(), false, true);
        }
    }

    if (active_camera == nullptr) {
        return Status::failed_precondition(
            "Scene3D render plan requires at least one camera",
            std::string(kRender3dDomain));
    }

    return build_render_plan(scene, *active_camera, normalized);
}

Renderer3D::Renderer3D(RenderSettings settings)
    : settings_(normalize_render_settings(std::move(settings))) {}

Result<void> Renderer3D::set_settings(RenderSettings settings) {
    settings_ = normalize_render_settings(std::move(settings));
    return settings_.validate();
}

Result<SceneRenderAnalysis> Renderer3D::analyze(const Scene& scene) const {
    return analyze_scene(scene, settings_);
}

Result<SceneRenderPlan> Renderer3D::prepare(
    const Scene& scene,
    std::string_view preferred_camera_name) const {
    return build_render_plan(scene, settings_, preferred_camera_name);
}

Result<SceneRenderPlan> Renderer3D::prepare(
    const Scene& scene,
    const Camera& active_camera) const {
    return build_render_plan(scene, active_camera, settings_);
}

Result<std::shared_ptr<img::Image>> Renderer3D::render(
    const Scene& scene,
    const Camera& active_camera,
    RenderSettings settings) const {
    SceneRenderRequest request;
    request.scene = &scene;
    request.active_camera = &active_camera;
    request.settings = std::move(settings);
    request.execution_mode = SceneRenderExecutionMode::Runtime;

    auto rendered = render_scene_request(request);
    if (!rendered.ok()) {
        return rendered.error();
    }
    return rendered.value().image;
}

Result<std::shared_ptr<img::Image>> Renderer3D::render(
    const Scene& scene,
    const Camera& active_camera) const {
    return render(scene, active_camera, settings_);
}

} // namespace hola::scene3d
