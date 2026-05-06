#pragma once

#include "hola/core/status.h"
#include "hola/scene3d/scene_graph.h"

#include <vector>

namespace hola::scene3d {

struct Particle {
    algo::Vec3 position{0.0f, 0.0f, 0.0f};
    algo::Vec3 velocity{0.0f, 0.0f, 0.0f};
    algo::Vec3 color{1.0f, 1.0f, 1.0f};
    f32 size = 1.0f;
    f32 life = 0.0f;
    f32 max_life = 1.0f;
    f32 alpha = 1.0f;

    f32 normalized_age() const;
    bool alive() const;
};

struct EmitterParams {
    algo::Vec3 position{0.0f, 0.0f, 0.0f};
    algo::Vec3 direction{0.0f, 1.0f, 0.0f};
    algo::Vec3 color_start{1.0f, 1.0f, 1.0f};
    algo::Vec3 color_end{1.0f, 1.0f, 1.0f};
    algo::Vec3 gravity{0.0f, -9.81f, 0.0f};
    f32 spread_angle = 15.0f;
    f32 emit_rate = 32.0f;
    f32 speed_min = 0.5f;
    f32 speed_max = 2.0f;
    f32 life_min = 0.5f;
    f32 life_max = 2.0f;
    f32 size_min = 0.05f;
    f32 size_max = 0.2f;
    f32 damping = 0.05f;
    i32 max_particles = 1024;
};

struct ParticleSystemSnapshot {
    EmitterParams params;
    std::vector<Particle> alive_particles;
    bool emitting = true;
    f32 emit_accumulator = 0.0f;
};

EmitterParams normalize_emitter_params(EmitterParams params);

class ParticleSystem {
public:
    explicit ParticleSystem(EmitterParams params = {});

    const EmitterParams& params() const { return params_; }
    void set_params(EmitterParams params);

    bool is_emitting() const { return emitting_; }
    void set_emitting(bool enabled) { emitting_ = enabled; }
    void start() { emitting_ = true; }
    void stop() { emitting_ = false; }
    void clear();

    void update(f32 delta_seconds);

    i32 alive_count() const { return static_cast<i32>(alive_particles_.size()); }
    const std::vector<Particle>& alive_particles() const { return alive_particles_; }

    ParticleSystemSnapshot snapshot() const;
    Result<void> restore(const ParticleSystemSnapshot& snapshot);

private:
    Particle make_particle();
    void prune_to_capacity();
    f32 random_scalar(f32 min_value, f32 max_value);
    algo::Vec3 random_direction_in_cone(const algo::Vec3& direction, f32 spread_angle_degrees);

    EmitterParams params_;
    std::vector<Particle> alive_particles_;
    bool emitting_ = true;
    f32 emit_accumulator_ = 0.0f;
    u32 random_state_ = 0x12345678u;
};

class ParticleEmitterNode : public SceneNode {
public:
    explicit ParticleEmitterNode(std::string name, EmitterParams params = {});

    Type type() const override { return Type::Particles; }

    ParticleSystem& particle_system() { return particle_system_; }
    const ParticleSystem& particle_system() const { return particle_system_; }

    void update(f32 delta_seconds) { particle_system_.update(delta_seconds); }

private:
    ParticleSystem particle_system_;
};

} // namespace hola::scene3d