#ifndef HALA_MECHANICAL_COMPONENTS_H
#define HALA_MECHANICAL_COMPONENTS_H

#include "../modeling.h"

namespace hala {
namespace modeling {
namespace components {

// Mass component
class Mass : public Component {
private:
    double mass_;
    double position_;
    double velocity_;
    double force_;

public:
    Mass(const std::string& name, double mass);

    void setMass(double m);
    void setInitialPosition(double pos);
    void setInitialVelocity(double vel);

    void initialize() override;
    void update(double t, double dt) override;

    double getPosition() const { return position_; }
    double getVelocity() const { return velocity_; }
    double getAcceleration() const { return force_ / mass_; }
};

// Spring component
class Spring : public Component {
private:
    double stiffness_;
    double rest_length_;
    double force_;

public:
    Spring(const std::string& name, double stiffness, double rest_length = 0.0);

    void setStiffness(double k);
    void setRestLength(double l0);

    void initialize() override;
    void update(double t, double dt) override;

    double getForce() const { return force_; }
};

// Damper component
class Damper : public Component {
private:
    double damping_;
    double force_;

public:
    Damper(const std::string& name, double damping);

    void setDamping(double c);

    void initialize() override;
    void update(double t, double dt) override;

    double getForce() const { return force_; }
};

// Rotational inertia
class RotationalInertia : public Component {
private:
    double inertia_;
    double angle_;
    double angular_velocity_;
    double torque_;

public:
    RotationalInertia(const std::string& name, double inertia);

    void setInertia(double J);
    void setInitialAngle(double theta);
    void setInitialAngularVelocity(double omega);

    void initialize() override;
    void update(double t, double dt) override;

    double getAngle() const { return angle_; }
    double getAngularVelocity() const { return angular_velocity_; }
    double getAngularAcceleration() const { return torque_ / inertia_; }
};

// Torsional spring
class TorsionalSpring : public Component {
private:
    double stiffness_;
    double rest_angle_;
    double torque_;

public:
    TorsionalSpring(const std::string& name, double stiffness, double rest_angle = 0.0);

    void setStiffness(double k);
    void setRestAngle(double theta0);

    void initialize() override;
    void update(double t, double dt) override;

    double getTorque() const { return torque_; }
};

// Torsional damper
class TorsionalDamper : public Component {
private:
    double damping_;
    double torque_;

public:
    TorsionalDamper(const std::string& name, double damping);

    void setDamping(double c);

    void initialize() override;
    void update(double t, double dt) override;

    double getTorque() const { return torque_; }
};

} // namespace components
} // namespace modeling
} // namespace hala

#endif // HALA_MECHANICAL_COMPONENTS_H
