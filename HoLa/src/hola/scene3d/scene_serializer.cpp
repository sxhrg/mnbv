#include "hola/scene3d/scene_serializer.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/core/file_io.h"
#include <cmath>

namespace hola::scene3d {

// ============================================================================
// Helper: write Vec3
// ============================================================================

static void write_vec3(JsonWriter& w, std::string_view key, const algo::Vec3& v) {
    w.key(key);
    w.begin_array();
    w.value_f64(static_cast<f64>(v.x));
    w.value_f64(static_cast<f64>(v.y));
    w.value_f64(static_cast<f64>(v.z));
    w.end_array();
}

static void write_vec2(JsonWriter& w, std::string_view key, const algo::Vec2& v) {
    w.key(key);
    w.begin_array();
    w.value_f64(static_cast<f64>(v.x));
    w.value_f64(static_cast<f64>(v.y));
    w.end_array();
}

// ============================================================================
// Helper: write transform
// ============================================================================

static void write_transform(JsonWriter& w, const Transform3D& t) {
    w.key("transform");
    w.begin_object();
    write_vec3(w, "position", t.position);
    write_vec3(w, "rotation", t.rotation);
    write_vec3(w, "scale", t.scale);
    w.end_object();
}

// ============================================================================
// Helper: write material
// ============================================================================

static void write_material(JsonWriter& w, const Material& mat) {
    w.key("material");
    w.begin_object();
    w.write("name", mat.name);
    write_vec3(w, "diffuse", mat.diffuse);
    write_vec3(w, "specular", mat.specular);
    write_vec3(w, "emissive", mat.emissive);
    w.write("shininess", static_cast<f64>(mat.shininess));
    w.write("opacity", static_cast<f64>(mat.opacity));
    if (!mat.diffuse_texture.empty()) {
        w.write("diffuse_texture", mat.diffuse_texture);
    }
    w.end_object();
}

static void write_emitter_params(JsonWriter& w, const EmitterParams& params) {
    w.key("emitter");
    w.begin_object();
    write_vec3(w, "position", params.position);
    write_vec3(w, "direction", params.direction);
    write_vec3(w, "color_start", params.color_start);
    write_vec3(w, "color_end", params.color_end);
    write_vec3(w, "gravity", params.gravity);
    w.write("spread_angle", static_cast<f64>(params.spread_angle));
    w.write("emit_rate", static_cast<f64>(params.emit_rate));
    w.write("speed_min", static_cast<f64>(params.speed_min));
    w.write("speed_max", static_cast<f64>(params.speed_max));
    w.write("life_min", static_cast<f64>(params.life_min));
    w.write("life_max", static_cast<f64>(params.life_max));
    w.write("size_min", static_cast<f64>(params.size_min));
    w.write("size_max", static_cast<f64>(params.size_max));
    w.write("damping", static_cast<f64>(params.damping));
    w.write("max_particles", static_cast<i64>(params.max_particles));
    w.end_object();
}

// ============================================================================
// Helper: write vertex
// ============================================================================

static void write_vertex(JsonWriter& w, const Vertex3D& v) {
    w.begin_object();
    write_vec3(w, "position", v.position);
    write_vec3(w, "normal", v.normal);
    write_vec2(w, "uv", v.uv);
    w.write("color", static_cast<i64>(v.color));
    w.end_object();
}

static void write_particle(JsonWriter& w, const Particle& particle) {
    w.begin_object();
    write_vec3(w, "position", particle.position);
    write_vec3(w, "velocity", particle.velocity);
    write_vec3(w, "color", particle.color);
    w.write("size", static_cast<f64>(particle.size));
    w.write("life", static_cast<f64>(particle.life));
    w.write("max_life", static_cast<f64>(particle.max_life));
    w.write("alpha", static_cast<f64>(particle.alpha));
    w.end_object();
}

// ============================================================================
// Serialize node recursively
// ============================================================================

static void serialize_node(JsonWriter& w, const SceneNode& node) {
    w.begin_object();
    w.write("name", node.name());
    w.write("visible", node.visible);

    const char* type_str = "empty";
    switch (node.type()) {
        case SceneNode::Type::Camera: type_str = "camera"; break;
        case SceneNode::Type::Light:  type_str = "light";  break;
        case SceneNode::Type::Mesh:   type_str = "mesh";   break;
        case SceneNode::Type::Particles: type_str = "particles"; break;
        default: break;
    }
    w.write("type", std::string_view(type_str));

    write_transform(w, node.transform());

    // Camera-specific
    if (node.type() == SceneNode::Type::Camera) {
        auto& cam = static_cast<const Camera&>(node);
        w.key("camera");
        w.begin_object();
        w.write("projection", cam.projection() == Camera::Projection::Perspective
                ? std::string_view("perspective") : std::string_view("orthographic"));
        w.write("fov", static_cast<f64>(cam.fov_degrees()));
        w.write("near_clip", static_cast<f64>(cam.near_clip()));
        w.write("far_clip", static_cast<f64>(cam.far_clip()));
        w.write("ortho_size", static_cast<f64>(cam.ortho_size()));
        w.write("focal_distance", static_cast<f64>(cam.focal_distance));
        w.write("aperture", static_cast<f64>(cam.aperture));
        w.write("dof_enabled", cam.dof_enabled);
        w.end_object();
    }

    // Light-specific
    if (node.type() == SceneNode::Type::Light) {
        auto& light = static_cast<const Light&>(node);
        w.key("light");
        w.begin_object();
        const char* lt = "point";
        switch (light.light_type()) {
            case Light::LightType::Directional: lt = "directional"; break;
            case Light::LightType::Spot:        lt = "spot";        break;
            case Light::LightType::Ambient:     lt = "ambient";     break;
            default: break;
        }
        w.write("light_type", std::string_view(lt));
        write_vec3(w, "color", light.color);
        w.write("intensity", static_cast<f64>(light.intensity));
        w.write("range", static_cast<f64>(light.range));
        w.write("inner_cone_deg", static_cast<f64>(light.inner_cone_deg));
        w.write("outer_cone_deg", static_cast<f64>(light.outer_cone_deg));
        w.write("cast_shadows", light.cast_shadows);
        w.end_object();
    }

    // Mesh-specific
    if (node.type() == SceneNode::Type::Mesh) {
        auto& mn = static_cast<const MeshNode&>(node);
        auto& md = mn.mesh();
        w.key("mesh");
        w.begin_object();
        write_material(w, md.material);

        w.key("vertices");
        w.begin_array();
        for (auto& v : md.vertices) {
            write_vertex(w, v);
        }
        w.end_array();

        w.key("indices");
        w.begin_array();
        for (auto idx : md.indices) {
            w.value_i64(static_cast<i64>(idx));
        }
        w.end_array();

        w.end_object();
    }

    if (node.type() == SceneNode::Type::Particles) {
        auto& emitter = static_cast<const ParticleEmitterNode&>(node);
        const auto snapshot = emitter.particle_system().snapshot();
        w.key("particles");
        w.begin_object();
        write_emitter_params(w, snapshot.params);
        w.write("emitting", snapshot.emitting);
        w.write("emit_accumulator", static_cast<f64>(snapshot.emit_accumulator));
        w.key("alive_particles");
        w.begin_array();
        for (const auto& particle : snapshot.alive_particles) {
            write_particle(w, particle);
        }
        w.end_array();
        w.end_object();
    }

    // Children
    w.key("children");
    w.begin_array();
    for (auto& child : node.children()) {
        serialize_node(w, *child);
    }
    w.end_array();

    w.end_object();
}

// ============================================================================
// serialize_scene
// ============================================================================

Result<std::string> serialize_scene(const Scene& scene) {
    JsonWriter w;
    w.begin_object();
    w.write("version", static_cast<i64>(1));
    w.key("root");
    serialize_node(w, scene.root());
    w.end_object();
    return w.to_string();
}

// ============================================================================
// Deserialization helpers
// ============================================================================

static algo::Vec3 read_vec3(JsonReader& r) {
    algo::Vec3 v;
    // Expect ArrayBegin already consumed
    auto t = r.next(); // first number
    if (t == JsonReader::Token::Number) v.x = static_cast<f32>(r.number_value());
    t = r.next();
    if (t == JsonReader::Token::Number) v.y = static_cast<f32>(r.number_value());
    t = r.next();
    if (t == JsonReader::Token::Number) v.z = static_cast<f32>(r.number_value());
    r.next(); // ArrayEnd
    return v;
}

static algo::Vec2 read_vec2(JsonReader& r) {
    algo::Vec2 v;
    auto t = r.next();
    if (t == JsonReader::Token::Number) v.x = static_cast<f32>(r.number_value());
    t = r.next();
    if (t == JsonReader::Token::Number) v.y = static_cast<f32>(r.number_value());
    r.next(); // ArrayEnd
    return v;
}

static Transform3D read_transform(JsonReader& r) {
    Transform3D t;
    // Expect ObjectBegin already consumed
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "position" && val_tok == JsonReader::Token::ArrayBegin) {
            t.position = read_vec3(r);
        } else if (key == "rotation" && val_tok == JsonReader::Token::ArrayBegin) {
            t.rotation = read_vec3(r);
        } else if (key == "scale" && val_tok == JsonReader::Token::ArrayBegin) {
            t.scale = read_vec3(r);
        } else {
            r.skip_value();
        }
    }
    return t;
}

static Material read_material(JsonReader& r) {
    Material mat;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "name" && val_tok == JsonReader::Token::String) {
            mat.name = std::string(r.string_value());
        } else if (key == "diffuse" && val_tok == JsonReader::Token::ArrayBegin) {
            mat.diffuse = read_vec3(r);
        } else if (key == "specular" && val_tok == JsonReader::Token::ArrayBegin) {
            mat.specular = read_vec3(r);
        } else if (key == "emissive" && val_tok == JsonReader::Token::ArrayBegin) {
            mat.emissive = read_vec3(r);
        } else if (key == "shininess" && val_tok == JsonReader::Token::Number) {
            mat.shininess = static_cast<f32>(r.number_value());
        } else if (key == "opacity" && val_tok == JsonReader::Token::Number) {
            mat.opacity = static_cast<f32>(r.number_value());
        } else if (key == "diffuse_texture" && val_tok == JsonReader::Token::String) {
            mat.diffuse_texture = std::string(r.string_value());
        } else {
            // val_tok already consumed the first token; for compound values skip_value handles it
            // For simple values the token is already consumed, nothing to skip
        }
    }
    return mat;
}

static Vertex3D read_vertex(JsonReader& r) {
    Vertex3D v;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "position" && val_tok == JsonReader::Token::ArrayBegin) {
            v.position = read_vec3(r);
        } else if (key == "normal" && val_tok == JsonReader::Token::ArrayBegin) {
            v.normal = read_vec3(r);
        } else if (key == "uv" && val_tok == JsonReader::Token::ArrayBegin) {
            v.uv = read_vec2(r);
        } else if (key == "color" && val_tok == JsonReader::Token::Number) {
            v.color = static_cast<u32>(r.integer_value());
        }
    }
    return v;
}

static void skip_composite_value(JsonReader& r, JsonReader::Token tok) {
    if (tok == JsonReader::Token::ObjectBegin || tok == JsonReader::Token::ArrayBegin) {
        (void)r.skip_value();
    }
}

static void read_emitter_params(JsonReader& r, EmitterParams& params) {
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "position" && val_tok == JsonReader::Token::ArrayBegin) {
            params.position = read_vec3(r);
        } else if (key == "direction" && val_tok == JsonReader::Token::ArrayBegin) {
            params.direction = read_vec3(r);
        } else if (key == "color_start" && val_tok == JsonReader::Token::ArrayBegin) {
            params.color_start = read_vec3(r);
        } else if (key == "color_end" && val_tok == JsonReader::Token::ArrayBegin) {
            params.color_end = read_vec3(r);
        } else if (key == "gravity" && val_tok == JsonReader::Token::ArrayBegin) {
            params.gravity = read_vec3(r);
        } else if (key == "spread_angle" && val_tok == JsonReader::Token::Number) {
            params.spread_angle = static_cast<f32>(r.number_value());
        } else if (key == "emit_rate" && val_tok == JsonReader::Token::Number) {
            params.emit_rate = static_cast<f32>(r.number_value());
        } else if (key == "speed_min" && val_tok == JsonReader::Token::Number) {
            params.speed_min = static_cast<f32>(r.number_value());
        } else if (key == "speed_max" && val_tok == JsonReader::Token::Number) {
            params.speed_max = static_cast<f32>(r.number_value());
        } else if (key == "life_min" && val_tok == JsonReader::Token::Number) {
            params.life_min = static_cast<f32>(r.number_value());
        } else if (key == "life_max" && val_tok == JsonReader::Token::Number) {
            params.life_max = static_cast<f32>(r.number_value());
        } else if (key == "size_min" && val_tok == JsonReader::Token::Number) {
            params.size_min = static_cast<f32>(r.number_value());
        } else if (key == "size_max" && val_tok == JsonReader::Token::Number) {
            params.size_max = static_cast<f32>(r.number_value());
        } else if (key == "damping" && val_tok == JsonReader::Token::Number) {
            params.damping = static_cast<f32>(r.number_value());
        } else if (key == "max_particles" && val_tok == JsonReader::Token::Number) {
            params.max_particles = static_cast<i32>(r.integer_value());
        } else {
            skip_composite_value(r, val_tok);
        }
    }
}

static Particle read_particle(JsonReader& r) {
    Particle particle;
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "position" && val_tok == JsonReader::Token::ArrayBegin) {
            particle.position = read_vec3(r);
        } else if (key == "velocity" && val_tok == JsonReader::Token::ArrayBegin) {
            particle.velocity = read_vec3(r);
        } else if (key == "color" && val_tok == JsonReader::Token::ArrayBegin) {
            particle.color = read_vec3(r);
        } else if (key == "size" && val_tok == JsonReader::Token::Number) {
            particle.size = static_cast<f32>(r.number_value());
        } else if (key == "life" && val_tok == JsonReader::Token::Number) {
            particle.life = static_cast<f32>(r.number_value());
        } else if (key == "max_life" && val_tok == JsonReader::Token::Number) {
            particle.max_life = static_cast<f32>(r.number_value());
        } else if (key == "alpha" && val_tok == JsonReader::Token::Number) {
            particle.alpha = static_cast<f32>(r.number_value());
        } else {
            skip_composite_value(r, val_tok);
        }
    }
    return particle;
}

// Forward declaration
static std::shared_ptr<SceneNode> deserialize_node(JsonReader& r);

static void read_camera_data(JsonReader& r, Camera& cam) {
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "projection" && val_tok == JsonReader::Token::String) {
            auto sv = r.string_value();
            cam.set_projection(sv == "orthographic"
                ? Camera::Projection::Orthographic : Camera::Projection::Perspective);
        } else if (key == "fov" && val_tok == JsonReader::Token::Number) {
            cam.set_fov(static_cast<f32>(r.number_value()));
        } else if (key == "near_clip" && val_tok == JsonReader::Token::Number) {
            f32 near_val = static_cast<f32>(r.number_value());
            // We need far_clip too, but we'll set it with a default and override later
            cam.set_clip(near_val, cam.far_clip());
        } else if (key == "far_clip" && val_tok == JsonReader::Token::Number) {
            cam.set_clip(cam.near_clip(), static_cast<f32>(r.number_value()));
        } else if (key == "ortho_size" && val_tok == JsonReader::Token::Number) {
            cam.set_ortho_size(static_cast<f32>(r.number_value()));
        } else if (key == "focal_distance" && val_tok == JsonReader::Token::Number) {
            cam.focal_distance = static_cast<f32>(r.number_value());
        } else if (key == "aperture" && val_tok == JsonReader::Token::Number) {
            cam.aperture = static_cast<f32>(r.number_value());
        } else if (key == "dof_enabled" && val_tok == JsonReader::Token::Bool) {
            cam.dof_enabled = r.bool_value();
        }
    }
}

static void read_light_data(JsonReader& r, Light& light) {
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "light_type" && val_tok == JsonReader::Token::String) {
            auto sv = r.string_value();
            if (sv == "directional") light.set_light_type(Light::LightType::Directional);
            else if (sv == "spot") light.set_light_type(Light::LightType::Spot);
            else if (sv == "ambient") light.set_light_type(Light::LightType::Ambient);
            else light.set_light_type(Light::LightType::Point);
        } else if (key == "color" && val_tok == JsonReader::Token::ArrayBegin) {
            light.color = read_vec3(r);
        } else if (key == "intensity" && val_tok == JsonReader::Token::Number) {
            light.intensity = static_cast<f32>(r.number_value());
        } else if (key == "range" && val_tok == JsonReader::Token::Number) {
            light.range = static_cast<f32>(r.number_value());
        } else if (key == "inner_cone_deg" && val_tok == JsonReader::Token::Number) {
            light.inner_cone_deg = static_cast<f32>(r.number_value());
        } else if (key == "outer_cone_deg" && val_tok == JsonReader::Token::Number) {
            light.outer_cone_deg = static_cast<f32>(r.number_value());
        } else if (key == "cast_shadows" && val_tok == JsonReader::Token::Bool) {
            light.cast_shadows = r.bool_value();
        }
    }
}

static void read_mesh_data(JsonReader& r, MeshNode& mn) {
    auto& md = mn.mesh();
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "material" && val_tok == JsonReader::Token::ObjectBegin) {
            md.material = read_material(r);
        } else if (key == "vertices" && val_tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto vt = r.next();
                if (vt == JsonReader::Token::ArrayEnd) break;
                if (vt == JsonReader::Token::ObjectBegin) {
                    md.vertices.push_back(read_vertex(r));
                }
            }
        } else if (key == "indices" && val_tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto it = r.next();
                if (it == JsonReader::Token::ArrayEnd) break;
                if (it == JsonReader::Token::Number) {
                    md.indices.push_back(static_cast<u32>(r.integer_value()));
                }
            }
        } else {
            // skip unknown
        }
    }
}

static void read_particle_system_data(JsonReader& r, ParticleEmitterNode& emitter) {
    ParticleSystemSnapshot snapshot;
    snapshot.params = emitter.particle_system().params();
    snapshot.emitting = emitter.particle_system().is_emitting();

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();
        if (key == "emitter" && val_tok == JsonReader::Token::ObjectBegin) {
            read_emitter_params(r, snapshot.params);
        } else if (key == "emitting" && val_tok == JsonReader::Token::Bool) {
            snapshot.emitting = r.bool_value();
        } else if (key == "emit_accumulator" && val_tok == JsonReader::Token::Number) {
            snapshot.emit_accumulator = static_cast<f32>(r.number_value());
        } else if (key == "alive_particles" && val_tok == JsonReader::Token::ArrayBegin) {
            while (true) {
                auto particle_tok = r.next();
                if (particle_tok == JsonReader::Token::ArrayEnd) break;
                if (particle_tok == JsonReader::Token::ObjectBegin) {
                    snapshot.alive_particles.push_back(read_particle(r));
                }
            }
        } else {
            skip_composite_value(r, val_tok);
        }
    }

    snapshot.params.max_particles = std::max(
        snapshot.params.max_particles,
        static_cast<i32>(snapshot.alive_particles.size()));
    snapshot.emit_accumulator = std::max(0.0f, snapshot.emit_accumulator);
    (void)emitter.particle_system().restore(snapshot);
}

static std::shared_ptr<SceneNode> deserialize_node(JsonReader& r) {
    // ObjectBegin already consumed
    std::string name;
    std::string type_str = "empty";
    bool visible = true;
    Transform3D transform;

    // Temporary storage for type-specific data parsing
    // We need to know the type before creating the node, so we do two passes:
    // First scan for name/type/visible/transform, then handle type-specific + children

    struct DeferredSection {
        std::string key;
        // We can't defer easily with SAX, so we'll parse in order
    };

    // Since SAX is sequential, we parse fields in order and create the right node type
    // once we know it. We'll collect basic fields first.

    // Actually, with SAX we must parse in order. Let's collect name+type first by
    // reading all keys. We'll store camera/light/mesh/children parse positions.
    // Simpler approach: read all basic fields, then when we hit camera/light/mesh/children
    // we handle them. We create the node lazily.

    std::shared_ptr<SceneNode> node;
    bool node_created = false;

    auto ensure_node = [&]() {
        if (node_created) return;
        node_created = true;
        if (type_str == "camera") {
            node = std::make_shared<Camera>(name);
        } else if (type_str == "light") {
            node = std::make_shared<Light>(name);
        } else if (type_str == "mesh") {
            node = std::make_shared<MeshNode>(name);
        } else if (type_str == "particles") {
            node = std::make_shared<ParticleEmitterNode>(name);
        } else {
            node = std::make_shared<SceneNode>(name);
        }
        node->visible = visible;
        node->transform() = transform;
    };

    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = std::string(r.string_value());
        auto val_tok = r.next();

        if (key == "name" && val_tok == JsonReader::Token::String) {
            name = std::string(r.string_value());
        } else if (key == "type" && val_tok == JsonReader::Token::String) {
            type_str = std::string(r.string_value());
        } else if (key == "visible" && val_tok == JsonReader::Token::Bool) {
            visible = r.bool_value();
        } else if (key == "transform" && val_tok == JsonReader::Token::ObjectBegin) {
            transform = read_transform(r);
        } else if (key == "camera" && val_tok == JsonReader::Token::ObjectBegin) {
            ensure_node();
            if (type_str == "camera") {
                read_camera_data(r, static_cast<Camera&>(*node));
            } else {
                r.skip_value();
            }
        } else if (key == "light" && val_tok == JsonReader::Token::ObjectBegin) {
            ensure_node();
            if (type_str == "light") {
                read_light_data(r, static_cast<Light&>(*node));
            } else {
                r.skip_value();
            }
        } else if (key == "mesh" && val_tok == JsonReader::Token::ObjectBegin) {
            ensure_node();
            if (type_str == "mesh") {
                read_mesh_data(r, static_cast<MeshNode&>(*node));
            } else {
                r.skip_value();
            }
        } else if (key == "particles" && val_tok == JsonReader::Token::ObjectBegin) {
            ensure_node();
            if (type_str == "particles") {
                read_particle_system_data(r, static_cast<ParticleEmitterNode&>(*node));
            } else {
                r.skip_value();
            }
        } else if (key == "children" && val_tok == JsonReader::Token::ArrayBegin) {
            ensure_node();
            while (true) {
                auto ct = r.next();
                if (ct == JsonReader::Token::ArrayEnd) break;
                if (ct == JsonReader::Token::ObjectBegin) {
                    auto child = deserialize_node(r);
                    if (child) node->add_child(child);
                }
            }
        } else {
            skip_composite_value(r, val_tok);
        }
    }

    ensure_node();
    return node;
}

// ============================================================================
// deserialize_scene
// ============================================================================

Result<Scene> deserialize_scene(std::string_view json) {
    JsonReader r(json);

    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root", "scene_serializer");
    }

    Scene scene;
    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) break;
        auto key = r.string_value();
        auto val_tok = r.next();

        if (key == "version" && val_tok == JsonReader::Token::Number) {
            // version check - we only support version 1
        } else if (key == "root" && val_tok == JsonReader::Token::ObjectBegin) {
            auto root_node = deserialize_node(r);
            if (root_node) {
                // Copy children from deserialized root into scene's root
                for (auto& child : root_node->children()) {
                    scene.root().add_child(child);
                }
                scene.root().set_name(root_node->name());
                scene.root().visible = root_node->visible;
                scene.root().transform() = root_node->transform();
            }
        } else {
            // skip unknown
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "scene_serializer");
    }

    return scene;
}

// ============================================================================
// save_scene / load_scene
// ============================================================================

Result<void> save_scene(const Scene& scene, std::string_view path) {
    auto json_result = serialize_scene(scene);
    if (!json_result.ok()) return json_result.error();
    return io::write_text_file(path, json_result.value());
}

Result<Scene> load_scene(std::string_view path) {
    auto text_result = io::read_text_file(path);
    if (!text_result.ok()) return text_result.error();
    return deserialize_scene(text_result.value());
}

} // namespace hola::scene3d
