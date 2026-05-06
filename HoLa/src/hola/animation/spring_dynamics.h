// hola/animation/spring_dynamics.h - 弹簧动力学系统
// 对标 Apple 弹簧动画 / Android Fling / CSS spring()：
// - 临界阻尼 / 欠阻尼 / 过阻尼模式
// - 多维弹簧（位置/旋转/缩放）
// - 弹簧链（多节点级联）
// - 弹簧网格（2D布料模拟）
// - 磁力/引力场模拟

#pragma once

#include <string>
#include <vector>
#include <memory>
#include <cstdint>
#include <cmath>
#include <functional>
#include <array>
#include <optional>
#include <algorithm>

namespace hola {

using i32 = std::int32_t;
using f32 = float;
using f64 = double;

// ============================================================
// 1. Vec2 / Vec3 - minimal vector types
// ============================================================
struct Vec2 {
    f64 x = 0.0, y = 0.0;
    Vec2 operator+(const Vec2& o) const { return {x+o.x, y+o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x-o.x, y-o.y}; }
    Vec2 operator*(f64 s) const { return {x*s, y*s}; }
    f64  length() const { return std::sqrt(x*x + y*y); }
    f64  dot(const Vec2& o) const { return x*o.x + y*o.y; }
};

struct Vec3 {
    f64 x = 0.0, y = 0.0, z = 0.0;
    Vec3 operator+(const Vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
    Vec3 operator*(f64 s) const { return {x*s, y*s, z*s}; }
    f64  length() const { return std::sqrt(x*x + y*y + z*z); }
    f64  dot(const Vec3& o) const { return x*o.x + y*o.y + z*o.z; }
    Vec3 cross(const Vec3& o) const { return {y*o.z-z*o.y, z*o.x-x*o.z, x*o.y-y*o.x}; }
};

// ============================================================
// 2. SpringConfig - spring parameters
// ============================================================
enum class DampingMode : i32 {
    Under,       // underdamped (oscillates)
    Critical,    // critically damped (fastest no-overshoot)
    Over         // overdamped (slow return)
};

struct SpringConfig {
    f64 stiffness       = 100.0;  // spring constant k
    f64 damping          = 10.0;   // damping coefficient c
    f64 mass             = 1.0;    // mass m
    f64 rest_length      = 0.0;    // natural length
    f64 velocity_limit   = 1e6;    // max velocity clamp
    f64 displacement_limit = 1e6;  // max displacement clamp
    f64 rest_threshold   = 0.001;  // settle threshold

    DampingMode damping_mode() const;
    f64 damping_ratio() const;
    f64 natural_frequency() const;
    f64 damped_frequency() const;

    // Presets
    static SpringConfig gentle();
    static SpringConfig bouncy();
    static SpringConfig stiff();
    static SpringConfig critical(f64 stiffness, f64 mass = 1.0);
    static SpringConfig from_duration_and_bounce(f64 duration, f64 bounce);
};

// ============================================================
// 3. SpringState - current state of a spring
// ============================================================
struct SpringState1D {
    f64 position     = 0.0;
    f64 velocity     = 0.0;
    f64 target       = 0.0;
    f64 acceleration = 0.0;
    bool at_rest      = false;
};

struct SpringState2D {
    Vec2 position;
    Vec2 velocity;
    Vec2 target;
    bool at_rest = false;
};

struct SpringState3D {
    Vec3 position;
    Vec3 velocity;
    Vec3 target;
    bool at_rest = false;
};

// ============================================================
// 4. SpringSolver1D - single-axis spring solver
// ============================================================
class SpringSolver1D {
public:
    explicit SpringSolver1D(const SpringConfig& config);

    void set_target(f64 target);
    void set_position(f64 position);
    void set_velocity(f64 velocity);
    void reset(f64 position, f64 target);

    // Advance by dt seconds
    void step(f64 dt);

    // Analytical solution at time t (from initial conditions)
    f64 position_at(f64 t) const;
    f64 velocity_at(f64 t) const;

    const SpringState1D& state() const { return state_; }
    const SpringConfig&  config() const { return config_; }
    void set_config(const SpringConfig& config) { config_ = config; }

private:
    void step_rk4(f64 dt);
    void step_analytical(f64 dt);
    void check_rest();

    SpringConfig  config_;
    SpringState1D state_;
    f64           initial_displacement_ = 0.0;
    f64           initial_velocity_     = 0.0;
};

// ============================================================
// 5. SpringSolver2D / SpringSolver3D
// ============================================================
class SpringSolver2D {
public:
    explicit SpringSolver2D(const SpringConfig& config);

    void set_target(Vec2 target);
    void set_position(Vec2 position);
    void reset(Vec2 position, Vec2 target);
    void step(f64 dt);

    const SpringState2D& state() const { return state_; }

private:
    SpringSolver1D x_solver_;
    SpringSolver1D y_solver_;
    SpringState2D  state_;
};

class SpringSolver3D {
public:
    explicit SpringSolver3D(const SpringConfig& config);

    void set_target(Vec3 target);
    void set_position(Vec3 position);
    void reset(Vec3 position, Vec3 target);
    void step(f64 dt);

    const SpringState3D& state() const { return state_; }

private:
    SpringSolver1D x_solver_;
    SpringSolver1D y_solver_;
    SpringSolver1D z_solver_;
    SpringState3D  state_;
};

// ============================================================
// 6. SpringChain - cascading spring chain
// ============================================================
struct SpringChainNode {
    SpringSolver1D solver;
    f64 delay_factor = 0.0;  // propagation delay

    explicit SpringChainNode(const SpringConfig& cfg)
        : solver(cfg) {}
};

class SpringChain {
public:
    SpringChain(i32 node_count, const SpringConfig& config, f64 delay_per_node = 0.02);

    void set_leader_target(f64 target);
    void step(f64 dt);

    i32 node_count() const { return static_cast<i32>(nodes_.size()); }
    const SpringChainNode& node(i32 index) const { return nodes_[index]; }
    f64 position(i32 index) const { return nodes_[index].solver.state().position; }

private:
    std::vector<SpringChainNode> nodes_;
};

// ============================================================
// 7. SpringMesh2D - 2D spring mesh (cloth-like)
// ============================================================
struct MeshNode {
    Vec2 position;
    Vec2 velocity;
    Vec2 force;
    f64  mass     = 1.0;
    bool pinned   = false;
};

struct MeshSpring {
    i32 node_a;
    i32 node_b;
    f64 rest_length;
    f64 stiffness;
    f64 damping;
};

class SpringMesh2D {
public:
    SpringMesh2D() = default;

    // Build a rectangular grid mesh
    static SpringMesh2D create_grid(i32 cols, i32 rows, f64 spacing,
                                    f64 stiffness = 100.0, f64 damping = 5.0);

    void pin_node(i32 index);
    void unpin_node(i32 index);
    void apply_force(i32 index, Vec2 force);
    void apply_global_force(Vec2 force);  // e.g. gravity

    void step(f64 dt);

    i32 node_count() const { return static_cast<i32>(nodes_.size()); }
    const MeshNode& node(i32 index) const { return nodes_[index]; }
    MeshNode& node_mut(i32 index) { return nodes_[index]; }

private:
    void accumulate_spring_forces();
    void integrate(f64 dt);

    std::vector<MeshNode>   nodes_;
    std::vector<MeshSpring> springs_;
    i32 cols_ = 0;
    i32 rows_ = 0;
};

// ============================================================
// 8. ForceField - external force generators
// ============================================================
enum class ForceFieldType : i32 {
    Gravity,
    PointAttractor,
    PointRepeller,
    Drag,
    Wind,
    Turbulence
};

struct ForceField {
    ForceFieldType type = ForceFieldType::Gravity;
    Vec2 direction   = {0.0, -9.8};  // for gravity/wind
    Vec2 center      = {0.0, 0.0};   // for attractor/repeller
    f64  strength    = 1.0;
    f64  radius      = 100.0;         // influence radius
    f64  falloff     = 2.0;           // distance falloff exponent

    Vec2 force_at(Vec2 position) const;
};

class ForceFieldSystem {
public:
    void add_field(ForceField field);
    void clear();

    Vec2 total_force_at(Vec2 position) const;

    const std::vector<ForceField>& fields() const { return fields_; }

private:
    std::vector<ForceField> fields_;
};

// ============================================================
// 9. SpringAnimationController - high-level spring animation
// ============================================================
class SpringAnimationController {
public:
    struct SpringAnimation {
        std::string          id;
        std::string          target_property;
        SpringSolver1D       solver;
        bool                 active = true;
        std::function<void(f64)> on_update;
        std::function<void()>    on_rest;

        explicit SpringAnimation(const std::string& id, const SpringConfig& cfg)
            : id(id), solver(cfg) {}
    };

    SpringAnimationController() = default;

    // Create and manage spring animations
    SpringAnimation& create(const std::string& id, const SpringConfig& config);
    void remove(const std::string& id);
    SpringAnimation* find(const std::string& id);

    // Drive target from gesture velocity
    void fling(const std::string& id, f64 velocity);

    // Advance all active springs
    void step_all(f64 dt);

    // Query
    bool any_active() const;
    i32  active_count() const;

private:
    std::vector<SpringAnimation> animations_;
};

} // namespace hola
