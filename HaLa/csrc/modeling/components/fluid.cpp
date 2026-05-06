#include "fluid.h"
#include <cmath>

namespace hala {
namespace modeling {
namespace components {

// FluidVolume implementation
FluidVolume::FluidVolume(const std::string& name, double volume, double density)
    : Component(name, "FluidVolume"), volume_(volume), density_(density),
      pressure_(101325.0), mass_flow_(0.0) {  // Default atmospheric pressure

    auto p_var = std::make_shared<Variable>("pressure", VariableType::REAL, Causality::STATE);
    auto mdot_var = std::make_shared<Variable>("mass_flow", VariableType::REAL, Causality::INPUT);

    addVariable(p_var);
    addVariable(mdot_var);
}

void FluidVolume::setVolume(double V) {
    volume_ = V;
}

void FluidVolume::setDensity(double rho) {
    density_ = rho;
}

void FluidVolume::setInitialPressure(double P0) {
    pressure_ = P0;
}

void FluidVolume::initialize() {
    getVariable("pressure")->setValue(pressure_);
    getVariable("mass_flow")->setValue(mass_flow_);
}

void FluidVolume::update(double t, double dt) {
    mass_flow_ = getVariable("mass_flow")->getValue();

    // Simplified compressible flow: dP/dt = (c^2 / V) * mdot
    // Assuming speed of sound c = 340 m/s for air
    double c = 340.0;
    double dP_dt = (c * c / volume_) * mass_flow_;
    pressure_ += dP_dt * dt;

    getVariable("pressure")->setValue(pressure_);
}

// Pipe implementation
Pipe::Pipe(const std::string& name, double length, double diameter)
    : Component(name, "Pipe"), length_(length), diameter_(diameter),
      roughness_(0.000045), viscosity_(1.8e-5), density_(1.225),
      mass_flow_(0.0), pressure_drop_(0.0) {

    auto p1_var = std::make_shared<Variable>("pressure1", VariableType::REAL, Causality::INPUT);
    auto p2_var = std::make_shared<Variable>("pressure2", VariableType::REAL, Causality::INPUT);
    auto mdot_var = std::make_shared<Variable>("mass_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(p1_var);
    addVariable(p2_var);
    addVariable(mdot_var);
}

void Pipe::setLength(double L) {
    length_ = L;
}

void Pipe::setDiameter(double D) {
    diameter_ = D;
}

void Pipe::setRoughness(double epsilon) {
    roughness_ = epsilon;
}

void Pipe::setViscosity(double mu) {
    viscosity_ = mu;
}

void Pipe::setDensity(double rho) {
    density_ = rho;
}

void Pipe::initialize() {
    mass_flow_ = 0.0;
    pressure_drop_ = 0.0;
    getVariable("mass_flow")->setValue(mass_flow_);
}

void Pipe::update(double t, double dt) {
    double P1 = getVariable("pressure1")->getValue();
    double P2 = getVariable("pressure2")->getValue();
    pressure_drop_ = P1 - P2;

    // Darcy-Weisbach equation
    double area = M_PI * diameter_ * diameter_ / 4.0;
    double velocity = mass_flow_ / (density_ * area);

    double Re = getReynoldsNumber();
    double f;  // Friction factor

    if (Re < 2300) {
        // Laminar flow
        f = 64.0 / Re;
    } else {
        // Turbulent flow - Colebrook equation (simplified)
        double relative_roughness = roughness_ / diameter_;
        f = std::pow(1.0 / (-1.8 * std::log10(
            std::pow(relative_roughness / 3.7, 1.11) + 6.9 / Re)), 2);
    }

    // Calculate mass flow from pressure drop
    if (std::abs(pressure_drop_) > 1e-6) {
        double v = std::sqrt(2.0 * std::abs(pressure_drop_) * diameter_ / (f * length_ * density_));
        mass_flow_ = (pressure_drop_ > 0 ? 1.0 : -1.0) * density_ * area * v;
    } else {
        mass_flow_ = 0.0;
    }

    getVariable("mass_flow")->setValue(mass_flow_);
}

double Pipe::getReynoldsNumber() const {
    double velocity = mass_flow_ / (density_ * M_PI * diameter_ * diameter_ / 4.0);
    return density_ * velocity * diameter_ / viscosity_;
}

// Pump implementation
Pump::Pump(const std::string& name, double head, double efficiency)
    : Component(name, "Pump"), head_(head), efficiency_(efficiency),
      power_(0.0), mass_flow_(0.0) {

    auto mdot_var = std::make_shared<Variable>("mass_flow", VariableType::REAL, Causality::INPUT);
    auto head_var = std::make_shared<Variable>("head", VariableType::REAL, Causality::OUTPUT);
    auto power_var = std::make_shared<Variable>("power", VariableType::REAL, Causality::OUTPUT);

    addVariable(mdot_var);
    addVariable(head_var);
    addVariable(power_var);
}

void Pump::setHead(double H) {
    head_ = H;
    head_curve_ = nullptr;
}

void Pump::setEfficiency(double eta) {
    efficiency_ = eta;
}

void Pump::setHeadCurve(std::function<double(double)> curve) {
    head_curve_ = curve;
}

void Pump::initialize() {
    mass_flow_ = 0.0;
    power_ = 0.0;
    getVariable("head")->setValue(head_);
    getVariable("power")->setValue(power_);
}

void Pump::update(double t, double dt) {
    mass_flow_ = getVariable("mass_flow")->getValue();

    if (head_curve_) {
        head_ = head_curve_(mass_flow_);
    }

    // Power = (rho * g * H * Q) / eta
    double g = 9.81;
    double rho = 1000.0;  // Water density
    double Q = mass_flow_ / rho;  // Volume flow rate
    power_ = (rho * g * head_ * Q) / efficiency_;

    getVariable("head")->setValue(head_);
    getVariable("power")->setValue(power_);
}

// Valve implementation
Valve::Valve(const std::string& name, double cv)
    : Component(name, "Valve"), cv_(cv), opening_(1.0),
      mass_flow_(0.0), pressure_drop_(0.0) {

    auto p1_var = std::make_shared<Variable>("pressure1", VariableType::REAL, Causality::INPUT);
    auto p2_var = std::make_shared<Variable>("pressure2", VariableType::REAL, Causality::INPUT);
    auto opening_var = std::make_shared<Variable>("opening", VariableType::REAL, Causality::INPUT);
    auto mdot_var = std::make_shared<Variable>("mass_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(p1_var);
    addVariable(p2_var);
    addVariable(opening_var);
    addVariable(mdot_var);
}

void Valve::setCv(double cv) {
    cv_ = cv;
}

void Valve::setOpening(double opening) {
    opening_ = std::max(0.0, std::min(1.0, opening));
}

void Valve::initialize() {
    mass_flow_ = 0.0;
    pressure_drop_ = 0.0;
    getVariable("mass_flow")->setValue(mass_flow_);
}

void Valve::update(double t, double dt) {
    double P1 = getVariable("pressure1")->getValue();
    double P2 = getVariable("pressure2")->getValue();
    opening_ = getVariable("opening")->getValue();

    pressure_drop_ = P1 - P2;

    // Valve flow equation: Q = Cv * opening * sqrt(dP / rho)
    double rho = 1000.0;  // Water density
    if (std::abs(pressure_drop_) > 1e-6 && opening_ > 1e-6) {
        double Q = cv_ * opening_ * std::sqrt(std::abs(pressure_drop_) / rho);
        mass_flow_ = (pressure_drop_ > 0 ? 1.0 : -1.0) * rho * Q;
    } else {
        mass_flow_ = 0.0;
    }

    getVariable("mass_flow")->setValue(mass_flow_);
}

// Orifice implementation
Orifice::Orifice(const std::string& name, double diameter, double Cd)
    : Component(name, "Orifice"), diameter_(diameter),
      discharge_coeff_(Cd), mass_flow_(0.0), pressure_drop_(0.0) {

    auto p1_var = std::make_shared<Variable>("pressure1", VariableType::REAL, Causality::INPUT);
    auto p2_var = std::make_shared<Variable>("pressure2", VariableType::REAL, Causality::INPUT);
    auto mdot_var = std::make_shared<Variable>("mass_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(p1_var);
    addVariable(p2_var);
    addVariable(mdot_var);
}

void Orifice::setDiameter(double D) {
    diameter_ = D;
}

void Orifice::setDischargeCoefficient(double Cd) {
    discharge_coeff_ = Cd;
}

void Orifice::initialize() {
    mass_flow_ = 0.0;
    pressure_drop_ = 0.0;
    getVariable("mass_flow")->setValue(mass_flow_);
}

void Orifice::update(double t, double dt) {
    double P1 = getVariable("pressure1")->getValue();
    double P2 = getVariable("pressure2")->getValue();
    pressure_drop_ = P1 - P2;

    // Orifice equation: mdot = Cd * A * sqrt(2 * rho * dP)
    double rho = 1000.0;  // Water density
    double area = M_PI * diameter_ * diameter_ / 4.0;

    if (std::abs(pressure_drop_) > 1e-6) {
        mass_flow_ = (pressure_drop_ > 0 ? 1.0 : -1.0) *
                     discharge_coeff_ * area * std::sqrt(2.0 * rho * std::abs(pressure_drop_));
    } else {
        mass_flow_ = 0.0;
    }

    getVariable("mass_flow")->setValue(mass_flow_);
}

// PressureSource implementation
PressureSource::PressureSource(const std::string& name, double pressure)
    : Component(name, "PressureSource"), pressure_(pressure) {

    auto p_var = std::make_shared<Variable>("pressure", VariableType::REAL, Causality::OUTPUT);
    addVariable(p_var);
}

PressureSource::PressureSource(const std::string& name, std::function<double(double)> func)
    : Component(name, "PressureSource"), pressure_(101325.0), pressure_func_(func) {

    auto p_var = std::make_shared<Variable>("pressure", VariableType::REAL, Causality::OUTPUT);
    addVariable(p_var);
}

void PressureSource::setPressure(double P) {
    pressure_ = P;
    pressure_func_ = nullptr;
}

void PressureSource::setPressureFunction(std::function<double(double)> func) {
    pressure_func_ = func;
}

void PressureSource::initialize() {
    getVariable("pressure")->setValue(pressure_);
}

void PressureSource::update(double t, double dt) {
    if (pressure_func_) {
        pressure_ = pressure_func_(t);
    }
    getVariable("pressure")->setValue(pressure_);
}

// FlowSource implementation
FlowSource::FlowSource(const std::string& name, double mass_flow)
    : Component(name, "FlowSource"), mass_flow_(mass_flow) {

    auto mdot_var = std::make_shared<Variable>("mass_flow", VariableType::REAL, Causality::OUTPUT);
    addVariable(mdot_var);
}

FlowSource::FlowSource(const std::string& name, std::function<double(double)> func)
    : Component(name, "FlowSource"), mass_flow_(0.0), flow_func_(func) {

    auto mdot_var = std::make_shared<Variable>("mass_flow", VariableType::REAL, Causality::OUTPUT);
    addVariable(mdot_var);
}

void FlowSource::setMassFlow(double mdot) {
    mass_flow_ = mdot;
    flow_func_ = nullptr;
}

void FlowSource::setFlowFunction(std::function<double(double)> func) {
    flow_func_ = func;
}

void FlowSource::initialize() {
    getVariable("mass_flow")->setValue(mass_flow_);
}

void FlowSource::update(double t, double dt) {
    if (flow_func_) {
        mass_flow_ = flow_func_(t);
    }
    getVariable("mass_flow")->setValue(mass_flow_);
}

// HeatExchanger implementation
HeatExchanger::HeatExchanger(const std::string& name, double area, double U)
    : Component(name, "HeatExchanger"), area_(area), U_(U),
      heat_flow_(0.0), effectiveness_(0.8) {

    auto t1_in_var = std::make_shared<Variable>("T1_in", VariableType::REAL, Causality::INPUT);
    auto t2_in_var = std::make_shared<Variable>("T2_in", VariableType::REAL, Causality::INPUT);
    auto q_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(t1_in_var);
    addVariable(t2_in_var);
    addVariable(q_var);
}

void HeatExchanger::setArea(double A) {
    area_ = A;
}

void HeatExchanger::setOverallHeatTransferCoefficient(double U) {
    U_ = U;
}

void HeatExchanger::setEffectiveness(double eff) {
    effectiveness_ = eff;
}

void HeatExchanger::initialize() {
    heat_flow_ = 0.0;
    getVariable("heat_flow")->setValue(heat_flow_);
}

void HeatExchanger::update(double t, double dt) {
    double T1_in = getVariable("T1_in")->getValue();
    double T2_in = getVariable("T2_in")->getValue();

    // Effectiveness-NTU method (simplified)
    double dT_max = std::abs(T1_in - T2_in);
    heat_flow_ = effectiveness_ * U_ * area_ * dT_max;

    getVariable("heat_flow")->setValue(heat_flow_);
}

} // namespace components
} // namespace modeling
} // namespace hala
