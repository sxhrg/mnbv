#include "electrical.h"
#include <cmath>

namespace hala {
namespace modeling {
namespace components {

// Resistor implementation
Resistor::Resistor(const std::string& name, double resistance)
    : Component(name, "Resistor"), resistance_(resistance),
      voltage_(0.0), current_(0.0) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::INPUT);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::OUTPUT);

    addVariable(v_var);
    addVariable(i_var);
}

void Resistor::setResistance(double R) {
    resistance_ = R;
}

void Resistor::initialize() {
    voltage_ = 0.0;
    current_ = 0.0;
    getVariable("voltage")->setValue(voltage_);
    getVariable("current")->setValue(current_);
}

void Resistor::update(double t, double dt) {
    voltage_ = getVariable("voltage")->getValue();
    current_ = voltage_ / resistance_;  // Ohm's law
    getVariable("current")->setValue(current_);
}

// Capacitor implementation
Capacitor::Capacitor(const std::string& name, double capacitance)
    : Component(name, "Capacitor"), capacitance_(capacitance),
      voltage_(0.0), current_(0.0), charge_(0.0) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::STATE);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::INPUT);

    addVariable(v_var);
    addVariable(i_var);
}

void Capacitor::setCapacitance(double C) {
    capacitance_ = C;
}

void Capacitor::setInitialVoltage(double V0) {
    voltage_ = V0;
    charge_ = capacitance_ * V0;
}

void Capacitor::initialize() {
    getVariable("voltage")->setValue(voltage_);
    getVariable("current")->setValue(current_);
}

void Capacitor::update(double t, double dt) {
    current_ = getVariable("current")->getValue();

    // Q = C * V, dQ/dt = I
    charge_ += current_ * dt;
    voltage_ = charge_ / capacitance_;

    getVariable("voltage")->setValue(voltage_);
}

// Inductor implementation
Inductor::Inductor(const std::string& name, double inductance)
    : Component(name, "Inductor"), inductance_(inductance),
      voltage_(0.0), current_(0.0), flux_(0.0) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::INPUT);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::STATE);

    addVariable(v_var);
    addVariable(i_var);
}

void Inductor::setInductance(double L) {
    inductance_ = L;
}

void Inductor::setInitialCurrent(double I0) {
    current_ = I0;
    flux_ = inductance_ * I0;
}

void Inductor::initialize() {
    getVariable("voltage")->setValue(voltage_);
    getVariable("current")->setValue(current_);
}

void Inductor::update(double t, double dt) {
    voltage_ = getVariable("voltage")->getValue();

    // Φ = L * I, dΦ/dt = V
    flux_ += voltage_ * dt;
    current_ = flux_ / inductance_;

    getVariable("current")->setValue(current_);
}

// VoltageSource implementation
VoltageSource::VoltageSource(const std::string& name, double voltage)
    : Component(name, "VoltageSource"), voltage_(voltage), current_(0.0) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::OUTPUT);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::INPUT);

    addVariable(v_var);
    addVariable(i_var);
}

VoltageSource::VoltageSource(const std::string& name, std::function<double(double)> func)
    : Component(name, "VoltageSource"), voltage_(0.0), current_(0.0),
      voltage_func_(func) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::OUTPUT);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::INPUT);

    addVariable(v_var);
    addVariable(i_var);
}

void VoltageSource::setVoltage(double V) {
    voltage_ = V;
    voltage_func_ = nullptr;
}

void VoltageSource::setVoltageFunction(std::function<double(double)> func) {
    voltage_func_ = func;
}

void VoltageSource::initialize() {
    getVariable("voltage")->setValue(voltage_);
    getVariable("current")->setValue(current_);
}

void VoltageSource::update(double t, double dt) {
    if (voltage_func_) {
        voltage_ = voltage_func_(t);
    }

    current_ = getVariable("current")->getValue();
    getVariable("voltage")->setValue(voltage_);
}

// CurrentSource implementation
CurrentSource::CurrentSource(const std::string& name, double current)
    : Component(name, "CurrentSource"), current_(current), voltage_(0.0) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::INPUT);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::OUTPUT);

    addVariable(v_var);
    addVariable(i_var);
}

CurrentSource::CurrentSource(const std::string& name, std::function<double(double)> func)
    : Component(name, "CurrentSource"), current_(0.0), voltage_(0.0),
      current_func_(func) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::INPUT);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::OUTPUT);

    addVariable(v_var);
    addVariable(i_var);
}

void CurrentSource::setCurrent(double I) {
    current_ = I;
    current_func_ = nullptr;
}

void CurrentSource::setCurrentFunction(std::function<double(double)> func) {
    current_func_ = func;
}

void CurrentSource::initialize() {
    getVariable("voltage")->setValue(voltage_);
    getVariable("current")->setValue(current_);
}

void CurrentSource::update(double t, double dt) {
    if (current_func_) {
        current_ = current_func_(t);
    }

    voltage_ = getVariable("voltage")->getValue();
    getVariable("current")->setValue(current_);
}

// Diode implementation
Diode::Diode(const std::string& name, double Is, double Vt)
    : Component(name, "Diode"), saturation_current_(Is),
      thermal_voltage_(Vt), voltage_(0.0), current_(0.0) {

    auto v_var = std::make_shared<Variable>("voltage", VariableType::REAL, Causality::INPUT);
    auto i_var = std::make_shared<Variable>("current", VariableType::REAL, Causality::OUTPUT);

    addVariable(v_var);
    addVariable(i_var);
}

void Diode::setSaturationCurrent(double Is) {
    saturation_current_ = Is;
}

void Diode::setThermalVoltage(double Vt) {
    thermal_voltage_ = Vt;
}

void Diode::initialize() {
    voltage_ = 0.0;
    current_ = 0.0;
    getVariable("voltage")->setValue(voltage_);
    getVariable("current")->setValue(current_);
}

void Diode::update(double t, double dt) {
    voltage_ = getVariable("voltage")->getValue();

    // Shockley diode equation: I = Is * (exp(V/Vt) - 1)
    current_ = saturation_current_ * (std::exp(voltage_ / thermal_voltage_) - 1.0);

    getVariable("current")->setValue(current_);
}

// Transistor implementation
Transistor::Transistor(const std::string& name, double beta)
    : Component(name, "Transistor"), beta_(beta),
      vbe_(0.0), vce_(0.0), ib_(0.0), ic_(0.0), ie_(0.0) {

    auto vbe_var = std::make_shared<Variable>("vbe", VariableType::REAL, Causality::INPUT);
    auto vce_var = std::make_shared<Variable>("vce", VariableType::REAL, Causality::INPUT);
    auto ib_var = std::make_shared<Variable>("ib", VariableType::REAL, Causality::INPUT);
    auto ic_var = std::make_shared<Variable>("ic", VariableType::REAL, Causality::OUTPUT);
    auto ie_var = std::make_shared<Variable>("ie", VariableType::REAL, Causality::OUTPUT);

    addVariable(vbe_var);
    addVariable(vce_var);
    addVariable(ib_var);
    addVariable(ic_var);
    addVariable(ie_var);
}

void Transistor::setBeta(double beta) {
    beta_ = beta;
}

void Transistor::initialize() {
    vbe_ = 0.0;
    vce_ = 0.0;
    ib_ = 0.0;
    ic_ = 0.0;
    ie_ = 0.0;
}

void Transistor::update(double t, double dt) {
    vbe_ = getVariable("vbe")->getValue();
    vce_ = getVariable("vce")->getValue();
    ib_ = getVariable("ib")->getValue();

    // Simplified BJT model
    if (vbe_ > 0.7 && vce_ > 0.2) {
        // Active region
        ic_ = beta_ * ib_;
    } else if (vbe_ > 0.7 && vce_ <= 0.2) {
        // Saturation region
        ic_ = (vce_ / 0.2) * beta_ * ib_;
    } else {
        // Cutoff region
        ic_ = 0.0;
    }

    ie_ = ib_ + ic_;

    getVariable("ic")->setValue(ic_);
    getVariable("ie")->setValue(ie_);
}

// OpAmp implementation
OpAmp::OpAmp(const std::string& name, double gain)
    : Component(name, "OpAmp"), gain_(gain),
      v_plus_(0.0), v_minus_(0.0), v_out_(0.0) {

    auto vp_var = std::make_shared<Variable>("v_plus", VariableType::REAL, Causality::INPUT);
    auto vm_var = std::make_shared<Variable>("v_minus", VariableType::REAL, Causality::INPUT);
    auto vo_var = std::make_shared<Variable>("v_out", VariableType::REAL, Causality::OUTPUT);

    addVariable(vp_var);
    addVariable(vm_var);
    addVariable(vo_var);
}

void OpAmp::setGain(double A) {
    gain_ = A;
}

void OpAmp::initialize() {
    v_plus_ = 0.0;
    v_minus_ = 0.0;
    v_out_ = 0.0;
}

void OpAmp::update(double t, double dt) {
    v_plus_ = getVariable("v_plus")->getValue();
    v_minus_ = getVariable("v_minus")->getValue();

    // Ideal op-amp: Vout = A * (V+ - V-)
    v_out_ = gain_ * (v_plus_ - v_minus_);

    // Saturation limits (assuming ±15V supply)
    if (v_out_ > 15.0) v_out_ = 15.0;
    if (v_out_ < -15.0) v_out_ = -15.0;

    getVariable("v_out")->setValue(v_out_);
}

} // namespace components
} // namespace modeling
} // namespace hala
