#ifndef HALA_FLUID_COMPONENTS_H
#define HALA_FLUID_COMPONENTS_H

#include "../modeling.h"

namespace hala {
namespace modeling {
namespace components {

// Fluid volume (capacitance)
class FluidVolume : public Component {
private:
    double volume_;       // m^3
    double density_;      // kg/m^3
    double pressure_;     // Pa
    double mass_flow_;    // kg/s

public:
    FluidVolume(const std::string& name, double volume, double density);

    void setVolume(double V);
    void setDensity(double rho);
    void setInitialPressure(double P0);

    void initialize() override;
    void update(double t, double dt) override;

    double getPressure() const { return pressure_; }
    double getMassFlow() const { return mass_flow_; }
};

// Pipe (fluid resistance)
class Pipe : public Component {
private:
    double length_;       // m
    double diameter_;     // m
    double roughness_;    // m
    double viscosity_;    // Pa·s
    double density_;      // kg/m^3
    double mass_flow_;    // kg/s
    double pressure_drop_; // Pa

public:
    Pipe(const std::string& name, double length, double diameter);

    void setLength(double L);
    void setDiameter(double D);
    void setRoughness(double epsilon);
    void setViscosity(double mu);
    void setDensity(double rho);

    void initialize() override;
    void update(double t, double dt) override;

    double getMassFlow() const { return mass_flow_; }
    double getPressureDrop() const { return pressure_drop_; }
    double getReynoldsNumber() const;
};

// Pump
class Pump : public Component {
private:
    double head_;         // m
    double efficiency_;   // dimensionless
    double power_;        // W
    double mass_flow_;    // kg/s
    std::function<double(double)> head_curve_;

public:
    Pump(const std::string& name, double head, double efficiency = 0.8);

    void setHead(double H);
    void setEfficiency(double eta);
    void setHeadCurve(std::function<double(double)> curve);

    void initialize() override;
    void update(double t, double dt) override;

    double getMassFlow() const { return mass_flow_; }
    double getPower() const { return power_; }
};

// Valve
class Valve : public Component {
private:
    double cv_;           // Flow coefficient
    double opening_;      // 0-1 (closed-open)
    double mass_flow_;    // kg/s
    double pressure_drop_; // Pa

public:
    Valve(const std::string& name, double cv);

    void setCv(double cv);
    void setOpening(double opening);

    void initialize() override;
    void update(double t, double dt) override;

    double getMassFlow() const { return mass_flow_; }
    double getPressureDrop() const { return pressure_drop_; }
};

// Orifice
class Orifice : public Component {
private:
    double diameter_;     // m
    double discharge_coeff_; // dimensionless
    double mass_flow_;    // kg/s
    double pressure_drop_; // Pa

public:
    Orifice(const std::string& name, double diameter, double Cd = 0.61);

    void setDiameter(double D);
    void setDischargeCoefficient(double Cd);

    void initialize() override;
    void update(double t, double dt) override;

    double getMassFlow() const { return mass_flow_; }
    double getPressureDrop() const { return pressure_drop_; }
};

// Pressure source
class PressureSource : public Component {
private:
    double pressure_;     // Pa
    std::function<double(double)> pressure_func_;

public:
    PressureSource(const std::string& name, double pressure);
    PressureSource(const std::string& name, std::function<double(double)> func);

    void setPressure(double P);
    void setPressureFunction(std::function<double(double)> func);

    void initialize() override;
    void update(double t, double dt) override;

    double getPressure() const { return pressure_; }
};

// Flow source
class FlowSource : public Component {
private:
    double mass_flow_;    // kg/s
    std::function<double(double)> flow_func_;

public:
    FlowSource(const std::string& name, double mass_flow);
    FlowSource(const std::string& name, std::function<double(double)> func);

    void setMassFlow(double mdot);
    void setFlowFunction(std::function<double(double)> func);

    void initialize() override;
    void update(double t, double dt) override;

    double getMassFlow() const { return mass_flow_; }
};

// Heat exchanger
class HeatExchanger : public Component {
private:
    double area_;         // m^2
    double U_;            // Overall heat transfer coefficient W/(m^2·K)
    double heat_flow_;    // W
    double effectiveness_; // dimensionless

public:
    HeatExchanger(const std::string& name, double area, double U);

    void setArea(double A);
    void setOverallHeatTransferCoefficient(double U);
    void setEffectiveness(double eff);

    void initialize() override;
    void update(double t, double dt) override;

    double getHeatFlow() const { return heat_flow_; }
};

} // namespace components
} // namespace modeling
} // namespace hala

#endif // HALA_FLUID_COMPONENTS_H
