#include "mechanical.h"
#include <cmath>

namespace hala {
namespace modeling {
namespace components {

// Mass implementation
Mass::Mass(const std::string& name, double mass)
    : Component(name, "Mass"), mass_(mass), position_(0.0),
      velocity_(0.0), force_(0.0) {

    auto pos_var = std::make_shared<Variable>("position", VariableType::REAL, Causality::STATE);
    auto vel_var = std::make_shared<Variable>("velocity", VariableType::REAL, Causality::STATE);
    auto force_var = std::make_shared<Variable>("force", VariableType::REAL, Causality::INPUT);

    addVariable(pos_var);
    addVariable(vel_var);
    addVariable(force_var);
}

void Mass::setMass(double m) {
    mass_ = m;
}

void Mass::setInitialPosition(double pos) {
    position_ = pos;
}

void Mass::setInitialVelocity(double vel) {
    velocity_ = vel;
}

void Mass::initialize() {
    getVariable("position")->setValue(position_);
    getVariable("velocity")->setValue(velocity_);
    getVariable("force")->setValue(force_);
}

void Mass::update(double t, double dt) {
    force_ = getVariable("force")->getValue();
    double acceleration = force_ / mass_;

    velocity_ += acceleration * dt;
    position_ += velocity_ * dt;

    getVariable("position")->setValue(position_);
    getVariable("velocity")->setValue(velocity_);
}

// Spring implementation
Spring::Spring(const std::string& name, double stiffness, double rest_length)
    : Component(name, "Spring"), stiffness_(stiffness),
      rest_length_(rest_length), force_(0.0) {

    auto pos1_var = std::make_shared<Variable>("position1", VariableType::REAL, Causality::INPUT);
    auto pos2_var = std::make_shared<Variable>("position2", VariableType::REAL, Causality::INPUT);
    auto force_var = std::make_shared<Variable>("force", VariableType::REAL, Causality::OUTPUT);

    addVariable(pos1_var);
    addVariable(pos2_var);
    addVariable(force_var);
}

void Spring::setStiffness(double k) {
    stiffness_ = k;
}

void Spring::setRestLength(double l0) {
    rest_length_ = l0;
}

void Spring::initialize() {
    force_ = 0.0;
    getVariable("force")->setValue(force_);
}

void Spring::update(double t, double dt) {
    double pos1 = getVariable("position1")->getValue();
    double pos2 = getVariable("position2")->getValue();

    double displacement = pos2 - pos1 - rest_length_;
    force_ = -stiffness_ * displacement;

    getVariable("force")->setValue(force_);
}

// Damper implementation
Damper::Damper(const std::string& name, double damping)
    : Component(name, "Damper"), damping_(damping), force_(0.0) {

    auto vel1_var = std::make_shared<Variable>("velocity1", VariableType::REAL, Causality::INPUT);
    auto vel2_var = std::make_shared<Variable>("velocity2", VariableType::REAL, Causality::INPUT);
    auto force_var = std::make_shared<Variable>("force", VariableType::REAL, Causality::OUTPUT);

    addVariable(vel1_var);
    addVariable(vel2_var);
    addVariable(force_var);
}

void Damper::setDamping(double c) {
    damping_ = c;
}

void Damper::initialize() {
    force_ = 0.0;
    getVariable("force")->setValue(force_);
}

void Damper::update(double t, double dt) {
    double vel1 = getVariable("velocity1")->getValue();
    double vel2 = getVariable("velocity2")->getValue();

    double relative_velocity = vel2 - vel1;
    force_ = -damping_ * relative_velocity;

    getVariable("force")->setValue(force_);
}

// RotationalInertia implementation
RotationalInertia::RotationalInertia(const std::string& name, double inertia)
    : Component(name, "RotationalInertia"), inertia_(inertia),
      angle_(0.0), angular_velocity_(0.0), torque_(0.0) {

    auto angle_var = std::make_shared<Variable>("angle", VariableType::REAL, Causality::STATE);
    auto omega_var = std::make_shared<Variable>("angular_velocity", VariableType::REAL, Causality::STATE);
    auto torque_var = std::make_shared<Variable>("torque", VariableType::REAL, Causality::INPUT);

    addVariable(angle_var);
    addVariable(omega_var);
    addVariable(torque_var);
}

void RotationalInertia::setInertia(double J) {
    inertia_ = J;
}

void RotationalInertia::setInitialAngle(double theta) {
    angle_ = theta;
}

void RotationalInertia::setInitialAngularVelocity(double omega) {
    angular_velocity_ = omega;
}

void RotationalInertia::initialize() {
    getVariable("angle")->setValue(angle_);
    getVariable("angular_velocity")->setValue(angular_velocity_);
    getVariable("torque")->setValue(torque_);
}

void RotationalInertia::update(double t, double dt) {
    torque_ = getVariable("torque")->getValue();
    double angular_acceleration = torque_ / inertia_;

    angular_velocity_ += angular_acceleration * dt;
    angle_ += angular_velocity_ * dt;

    getVariable("angle")->setValue(angle_);
    getVariable("angular_velocity")->setValue(angular_velocity_);
}

// TorsionalSpring implementation
TorsionalSpring::TorsionalSpring(const std::string& name, double stiffness, double rest_angle)
    : Component(name, "TorsionalSpring"), stiffness_(stiffness),
      rest_angle_(rest_angle), torque_(0.0) {

    auto angle1_var = std::make_shared<Variable>("angle1", VariableType::REAL, Causality::INPUT);
    auto angle2_var = std::make_shared<Variable>("angle2", VariableType::REAL, Causality::INPUT);
    auto torque_var = std::make_shared<Variable>("torque", VariableType::REAL, Causality::OUTPUT);

    addVariable(angle1_var);
    addVariable(angle2_var);
    addVariable(torque_var);
}

void TorsionalSpring::setStiffness(double k) {
    stiffness_ = k;
}

void TorsionalSpring::setRestAngle(double theta0) {
    rest_angle_ = theta0;
}

void TorsionalSpring::initialize() {
    torque_ = 0.0;
    getVariable("torque")->setValue(torque_);
}

void TorsionalSpring::update(double t, double dt) {
    double angle1 = getVariable("angle1")->getValue();
    double angle2 = getVariable("angle2")->getValue();

    double angular_displacement = angle2 - angle1 - rest_angle_;
    torque_ = -stiffness_ * angular_displacement;

    getVariable("torque")->setValue(torque_);
}

// TorsionalDamper implementation
TorsionalDamper::TorsionalDamper(const std::string& name, double damping)
    : Component(name, "TorsionalDamper"), damping_(damping), torque_(0.0) {

    auto omega1_var = std::make_shared<Variable>("angular_velocity1", VariableType::REAL, Causality::INPUT);
    auto omega2_var = std::make_shared<Variable>("angular_velocity2", VariableType::REAL, Causality::INPUT);
    auto torque_var = std::make_shared<Variable>("torque", VariableType::REAL, Causality::OUTPUT);

    addVariable(omega1_var);
    addVariable(omega2_var);
    addVariable(torque_var);
}

void TorsionalDamper::setDamping(double c) {
    damping_ = c;
}

void TorsionalDamper::initialize() {
    torque_ = 0.0;
    getVariable("torque")->setValue(torque_);
}

void TorsionalDamper::update(double t, double dt) {
    double omega1 = getVariable("angular_velocity1")->getValue();
    double omega2 = getVariable("angular_velocity2")->getValue();

    double relative_velocity = omega2 - omega1;
    torque_ = -damping_ * relative_velocity;

    getVariable("torque")->setValue(torque_);
}

} // namespace components
} // namespace modeling
} // namespace hala
