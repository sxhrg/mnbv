#include "hola/scene3d/particles.h"

#include <algorithm>
#include <cmath>

namespace hola::scene3d {

namespace {

constexpr f32 kPi = 3.14159265358979323846f;

f32 clamp01(f32 value) {
    return std::clamp(value, 0.0f, 1.0f);
}

f32 clamp_non_negative(f32 value, f32 fallback = 0.0f) {
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::max(0.0f, value);
}

algo::Vec3 sanitize_vec3(algo::Vec3 value, algo::Vec3 fallback = {}) {
    if (!std::isfinite(value.x)) {
        value.x = fallback.x;
    }
    if (!std::isfinite(value.y)) {
        value.y = fallback.y;
    }
    if (!std::isfinite(value.z)) {
        value.z = fallback.z;
    }
    return value;
}

algo::Vec3 safe_normalize(algo::Vec3 value, algo::Vec3 fallback) {
    value = sanitize_vec3(value, fallback);
    if (value.length_sq() <= 1.0e-8f) {
        return fallback;
    }
    return value.normalize();
}

u32 xorshift32(u32& state) {
    if (state == 0u) {
        state = 0x6d2b79f5u;
    }
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

f32 random_unit_scalar(u32& state) {
    constexpr f32 inv_u32_max = 1.0f / static_cast<f32>(0xffffffffu);
    return static_cast<f32>(xorshift32(state)) * inv_u32_max;
}

Particle sanitize_particle(Particle particle) {
    particle.position = sanitize_vec3(particle.position);
    particle.velocity = sanitize_vec3(particle.velocity);
    particle.color = sanitize_vec3(particle.color, {1.0f, 1.0f, 1.0f});
    particle.size = clamp_non_negative(particle.size, 1.0f);
    particle.max_life = std::max(clamp_non_negative(particle.max_life, 1.0f), 1.0e-3f);
    particle.life = std::clamp(clamp_non_negative(particle.life, particle.max_life), 0.0f, particle.max_life);
    particle.alpha = clamp01(std::isfinite(particle.alpha) ? particle.alpha : 1.0f);
    return particle;
}

} // namespace

f32 Particle::normalized_age() const {
    if (max_life <= 1.0e-6f) {
        return 1.0f;
    }
    return clamp01(1.0f - (life / max_life));
}

bool Particle::alive() const {
    return life > 0.0f && max_life > 0.0f && size > 0.0f && alpha > 0.0f;
}

EmitterParams normalize_emitter_params(EmitterParams params) {
    params.position = sanitize_vec3(params.position);
    params.direction = safe_normalize(params.direction, {0.0f, 1.0f, 0.0f});
    params.color_start = sanitize_vec3(params.color_start, {1.0f, 1.0f, 1.0f});
    params.color_end = sanitize_vec3(params.color_end, params.color_start);
    params.gravity = sanitize_vec3(params.gravity, {0.0f, -9.81f, 0.0f});
    params.spread_angle = std::clamp(clamp_non_negative(params.spread_angle), 0.0f, 180.0f);
    params.emit_rate = clamp_non_negative(params.emit_rate);
    params.speed_min = clamp_non_negative(params.speed_min);
    params.speed_max = std::max(params.speed_min, clamp_non_negative(params.speed_max, params.speed_min));
    params.life_min = std::max(clamp_non_negative(params.life_min, 0.5f), 1.0e-3f);
    params.life_max = std::max(params.life_min, clamp_non_negative(params.life_max, params.life_min));
    params.size_min = std::max(clamp_non_negative(params.size_min, 0.05f), 1.0e-4f);
    params.size_max = std::max(params.size_min, clamp_non_negative(params.size_max, params.size_min));
    params.damping = clamp_non_negative(params.damping);
    params.max_particles = std::max<i32>(1, params.max_particles);
    return params;
}

ParticleSystem::ParticleSystem(EmitterParams params)
    : params_(normalize_emitter_params(std::move(params))) {}

void ParticleSystem::set_params(EmitterParams params) {
    params_ = normalize_emitter_params(std::move(params));
    prune_to_capacity();
}

void ParticleSystem::clear() {
    alive_particles_.clear();
    emit_accumulator_ = 0.0f;
}

void ParticleSystem::update(f32 delta_seconds) {
    if (!(delta_seconds > 0.0f) || params_.max_particles <= 0) {
        return;
    }

    const f32 dt = std::isfinite(delta_seconds) ? delta_seconds : 0.0f;
    if (!(dt > 0.0f)) {
        return;
    }

    const f32 velocity_decay = 1.0f / (1.0f + params_.damping * dt);
    for (auto& particle : alive_particles_) {
        particle.life = std::max(0.0f, particle.life - dt);
        if (!particle.alive()) {
            particle.alpha = 0.0f;
            continue;
        }

        particle.velocity += params_.gravity * dt;
        particle.velocity *= velocity_decay;
        particle.position += particle.velocity * dt;

        const f32 age = particle.normalized_age();
        particle.color = params_.color_start.lerp(params_.color_end, age);
        particle.alpha = 1.0f - age;
    }

    alive_particles_.erase(
        std::remove_if(
            alive_particles_.begin(),
            alive_particles_.end(),
            [](const Particle& particle) {
                return !particle.alive();
            }),
        alive_particles_.end());

    if (!emitting_ || params_.emit_rate <= 0.0f) {
        emit_accumulator_ = std::clamp(emit_accumulator_, 0.0f, 1.0f);
        return;
    }

    emit_accumulator_ += dt * params_.emit_rate;
    i32 to_emit = static_cast<i32>(std::floor(emit_accumulator_));
    if (to_emit <= 0) {
        return;
    }

    const i32 available = std::max(0, params_.max_particles - static_cast<i32>(alive_particles_.size()));
    const i32 emitted = std::min(to_emit, available);
    emit_accumulator_ -= static_cast<f32>(emitted);
    emit_accumulator_ = std::clamp(emit_accumulator_, 0.0f, 1.0f);

    for (i32 index = 0; index < emitted; ++index) {
        alive_particles_.push_back(make_particle());
    }
}

ParticleSystemSnapshot ParticleSystem::snapshot() const {
    ParticleSystemSnapshot snapshot;
    snapshot.params = params_;
    snapshot.alive_particles = alive_particles_;
    snapshot.emitting = emitting_;
    snapshot.emit_accumulator = emit_accumulator_;
    return snapshot;
}

Result<void> ParticleSystem::restore(const ParticleSystemSnapshot& snapshot) {
    params_ = normalize_emitter_params(snapshot.params);
    alive_particles_.clear();
    alive_particles_.reserve(std::min<i32>(
        static_cast<i32>(snapshot.alive_particles.size()),
        params_.max_particles));

    for (const auto& particle : snapshot.alive_particles) {
        Particle sanitized = sanitize_particle(particle);
        if (!sanitized.alive()) {
            continue;
        }
        if (static_cast<i32>(alive_particles_.size()) >= params_.max_particles) {
            break;
        }
        alive_particles_.push_back(std::move(sanitized));
    }

    emitting_ = snapshot.emitting;
    emit_accumulator_ = clamp_non_negative(snapshot.emit_accumulator);
    emit_accumulator_ = std::clamp(emit_accumulator_, 0.0f, 1.0f);
    return {};
}

Particle ParticleSystem::make_particle() {
    Particle particle;
    particle.position = params_.position;
    particle.velocity =
        random_direction_in_cone(params_.direction, params_.spread_angle)
        * random_scalar(params_.speed_min, params_.speed_max);
    particle.size = random_scalar(params_.size_min, params_.size_max);
    particle.max_life = random_scalar(params_.life_min, params_.life_max);
    particle.life = particle.max_life;
    particle.color = params_.color_start;
    particle.alpha = 1.0f;
    return particle;
}

void ParticleSystem::prune_to_capacity() {
    if (static_cast<i32>(alive_particles_.size()) > params_.max_particles) {
        alive_particles_.resize(static_cast<size_t>(params_.max_particles));
    }
}

f32 ParticleSystem::random_scalar(f32 min_value, f32 max_value) {
    if (max_value <= min_value) {
        return min_value;
    }
    return min_value + (max_value - min_value) * random_unit_scalar(random_state_);
}

algo::Vec3 ParticleSystem::random_direction_in_cone(
    const algo::Vec3& direction,
    f32 spread_angle_degrees) {
    const algo::Vec3 forward = safe_normalize(direction, {0.0f, 1.0f, 0.0f});
    const algo::Vec3 helper =
        std::abs(forward.y) < 0.99f ? algo::Vec3{0.0f, 1.0f, 0.0f}
                                    : algo::Vec3{1.0f, 0.0f, 0.0f};
    const algo::Vec3 tangent = safe_normalize(forward.cross(helper), {1.0f, 0.0f, 0.0f});
    const algo::Vec3 bitangent = safe_normalize(tangent.cross(forward), {0.0f, 0.0f, 1.0f});

    const f32 spread_radians = std::clamp(spread_angle_degrees, 0.0f, 180.0f) * (kPi / 180.0f);
    const f32 min_cos = std::cos(spread_radians);
    const f32 cos_theta = 1.0f - (1.0f - min_cos) * random_unit_scalar(random_state_);
    const f32 sin_theta = std::sqrt(std::max(0.0f, 1.0f - cos_theta * cos_theta));
    const f32 phi = random_unit_scalar(random_state_) * (2.0f * kPi);

    return (
        forward * cos_theta
        + tangent * (std::cos(phi) * sin_theta)
        + bitangent * (std::sin(phi) * sin_theta)
    ).normalize();
}

ParticleEmitterNode::ParticleEmitterNode(std::string name, EmitterParams params)
    : SceneNode(std::move(name))
    , particle_system_(std::move(params)) {}

} // namespace hola::scene3d