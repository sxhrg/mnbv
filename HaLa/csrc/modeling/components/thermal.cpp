#include "thermal.h"
#include <cmath>

namespace hala {
namespace modeling {
namespace components {

// ThermalCapacitance implementation
ThermalCapacitance::ThermalCapacitance(const std::string& name, double capacitance)
    : Component(name, "ThermalCapacitance"), capacitance_(capacitance),
      temperature_(293.15), heat_flow_(0.0) {  // Default 20°C

    auto temp_var = std::make_shared<Variable>("temperature", VariableType::REAL, Causality::STATE);
    auto heat_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::INPUT);

    addVariable(temp_var);
    addVariable(heat_var);
}

void ThermalCapacitance::setCapacitance(double C) {
    capacitance_ = C;
}

void ThermalCapacitance::setInitialTemperature(double T0) {
    temperature_ = T0;
}

void ThermalCapacitance::initialize() {
    getVariable("temperature")->setValue(temperature_);
    getVariable("heat_flow")->setValue(heat_flow_);
}

void ThermalCapacitance::update(double t, double dt) {
    heat_flow_ = getVariable("heat_flow")->getValue();

    // dT/dt = Q/C
    double dT_dt = heat_flow_ / capacitance_;
    temperature_ += dT_dt * dt;

    getVariable("temperature")->setValue(temperature_);
}

// ThermalResistance implementation
ThermalResistance::ThermalResistance(const std::string& name, double resistance)
    : Component(name, "ThermalResistance"), resistance_(resistance),
      heat_flow_(0.0), temp_diff_(0.0) {

    auto t1_var = std::make_shared<Variable>("temperature1", VariableType::REAL, Causality::INPUT);
    auto t2_var = std::make_shared<Variable>("temperature2", VariableType::REAL, Causality::INPUT);
    auto q_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(t1_var);
    addVariable(t2_var);
    addVariable(q_var);
}

void ThermalResistance::setResistance(double R) {
    resistance_ = R;
}

void ThermalResistance::initialize() {
    heat_flow_ = 0.0;
    temp_diff_ = 0.0;
    getVariable("heat_flow")->setValue(heat_flow_);
}

void ThermalResistance::update(double t, double dt) {
    double T1 = getVariable("temperature1")->getValue();
    double T2 = getVariable("temperature2")->getValue();

    temp_diff_ = T1 - T2;
    heat_flow_ = temp_diff_ / resistance_;  // Q = ΔT / R

    getVariable("heat_flow")->setValue(heat_flow_);
}

// ThermalConductor implementation
ThermalConductor::ThermalConductor(const std::string& name, double conductance)
    : Component(name, "ThermalConductor"), conductance_(conductance),
      heat_flow_(0.0) {

    auto t1_var = std::make_shared<Variable>("temperature1", VariableType::REAL, Causality::INPUT);
    auto t2_var = std::make_shared<Variable>("temperature2", VariableType::REAL, Causality::INPUT);
    auto q_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(t1_var);
    addVariable(t2_var);
    addVariable(q_var);
}

void ThermalConductor::setConductance(double G) {
    conductance_ = G;
}

void ThermalConductor::initialize() {
    heat_flow_ = 0.0;
    getVariable("heat_flow")->setValue(heat_flow_);
}

void ThermalConductor::update(double t, double dt) {
    double T1 = getVariable("temperature1")->getValue();
    double T2 = getVariable("temperature2")->getValue();

    heat_flow_ = conductance_ * (T1 - T2);  // Q = G * ΔT

    getVariable("heat_flow")->setValue(heat_flow_);
}

// HeatSource implementation
HeatSource::HeatSource(const std::string& name, double heat_flow)
    : Component(name, "HeatSource"), heat_flow_(heat_flow) {

    auto q_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::OUTPUT);
    addVariable(q_var);
}

HeatSource::HeatSource(const std::string& name, std::function<double(double)> func)
    : Component(name, "HeatSource"), heat_flow_(0.0), heat_func_(func) {

    auto q_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::OUTPUT);
    addVariable(q_var);
}

void HeatSource::setHeatFlow(double Q) {
    heat_flow_ = Q;
    heat_func_ = nullptr;
}

void HeatSource::setHeatFunction(std::function<double(double)> func) {
    heat_func_ = func;
}

void HeatSource::initialize() {
    getVariable("heat_flow")->setValue(heat_flow_);
}

void HeatSource::update(double t, double dt) {
    if (heat_func_) {
        heat_flow_ = heat_func_(t);
    }
    getVariable("heat_flow")->setValue(heat_flow_);
}

// TemperatureSource implementation
TemperatureSource::TemperatureSource(const std::string& name, double temperature)
    : Component(name, "TemperatureSource"), temperature_(temperature) {

    auto t_var = std::make_shared<Variable>("temperature", VariableType::REAL, Causality::OUTPUT);
    addVariable(t_var);
}

TemperatureSource::TemperatureSource(const std::string& name, std::function<double(double)> func)
    : Component(name, "TemperatureSource"), temperature_(293.15), temp_func_(func) {

    auto t_var = std::make_shared<Variable>("temperature", VariableType::REAL, Causality::OUTPUT);
    addVariable(t_var);
}

void TemperatureSource::setTemperature(double T) {
    temperature_ = T;
    temp_func_ = nullptr;
}

void TemperatureSource::setTemperatureFunction(std::function<double(double)> func) {
    temp_func_ = func;
}

void TemperatureSource::initialize() {
    getVariable("temperature")->setValue(temperature_);
}

void TemperatureSource::update(double t, double dt) {
    if (temp_func_) {
        temperature_ = temp_func_(t);
    }
    getVariable("temperature")->setValue(temperature_);
}

// ConvectiveHeatTransfer implementation
ConvectiveHeatTransfer::ConvectiveHeatTransfer(const std::string& name, double h, double area)
    : Component(name, "ConvectiveHeatTransfer"),
      heat_transfer_coeff_(h), area_(area), heat_flow_(0.0) {

    auto ts_var = std::make_shared<Variable>("surface_temp", VariableType::REAL, Causality::INPUT);
    auto tf_var = std::make_shared<Variable>("fluid_temp", VariableType::REAL, Causality::INPUT);
    auto q_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(ts_var);
    addVariable(tf_var);
    addVariable(q_var);
}

void ConvectiveHeatTransfer::setHeatTransferCoefficient(double h) {
    heat_transfer_coeff_ = h;
}

void ConvectiveHeatTransfer::setArea(double A) {
    area_ = A;
}

void ConvectiveHeatTransfer::initialize() {
    heat_flow_ = 0.0;
    getVariable("heat_flow")->setValue(heat_flow_);
}

void ConvectiveHeatTransfer::update(double t, double dt) {
    double Ts = getVariable("surface_temp")->getValue();
    double Tf = getVariable("fluid_temp")->getValue();

    // Newton's law of cooling: Q = h * A * (Ts - Tf)
    heat_flow_ = heat_transfer_coeff_ * area_ * (Ts - Tf);

    getVariable("heat_flow")->setValue(heat_flow_);
}

// RadiativeHeatTransfer implementation
RadiativeHeatTransfer::RadiativeHeatTransfer(const std::string& name, double emissivity, double area)
    : Component(name, "RadiativeHeatTransfer"),
      emissivity_(emissivity), area_(area),
      stefan_boltzmann_(5.67e-8), heat_flow_(0.0) {

    auto t1_var = std::make_shared<Variable>("temperature1", VariableType::REAL, Causality::INPUT);
    auto t2_var = std::make_shared<Variable>("temperature2", VariableType::REAL, Causality::INPUT);
    auto q_var = std::make_shared<Variable>("heat_flow", VariableType::REAL, Causality::OUTPUT);

    addVariable(t1_var);
    addVariable(t2_var);
    addVariable(q_var);
}

void RadiativeHeatTransfer::setEmissivity(double epsilon) {
    emissivity_ = epsilon;
}

void RadiativeHeatTransfer::setArea(double A) {
    area_ = A;
}

void RadiativeHeatTransfer::initialize() {
    heat_flow_ = 0.0;
    getVariable("heat_flow")->setValue(heat_flow_);
}

void RadiativeHeatTransfer::update(double t, double dt) {
    double T1 = getVariable("temperature1")->getValue();
    double T2 = getVariable("temperature2")->getValue();

    // Stefan-Boltzmann law: Q = ε * σ * A * (T1^4 - T2^4)
    heat_flow_ = emissivity_ * stefan_boltzmann_ * area_ *
                 (std::pow(T1, 4) - std::pow(T2, 4));

    getVariable("heat_flow")->setValue(heat_flow_);
}

} // namespace components
} // namespace modeling
} // namespace hala
