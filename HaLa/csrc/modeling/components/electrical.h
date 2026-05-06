#ifndef HALA_ELECTRICAL_COMPONENTS_H
#define HALA_ELECTRICAL_COMPONENTS_H

#include "../modeling.h"

namespace hala {
namespace modeling {
namespace components {

// Resistor component
class Resistor : public Component {
private:
    double resistance_;
    double voltage_;
    double current_;

public:
    Resistor(const std::string& name, double resistance);

    void setResistance(double R);

    void initialize() override;
    void update(double t, double dt) override;

    double getVoltage() const { return voltage_; }
    double getCurrent() const { return current_; }
    double getPower() const { return voltage_ * current_; }
};

// Capacitor component
class Capacitor : public Component {
private:
    double capacitance_;
    double voltage_;
    double current_;
    double charge_;

public:
    Capacitor(const std::string& name, double capacitance);

    void setCapacitance(double C);
    void setInitialVoltage(double V0);

    void initialize() override;
    void update(double t, double dt) override;

    double getVoltage() const { return voltage_; }
    double getCurrent() const { return current_; }
    double getCharge() const { return charge_; }
};

// Inductor component
class Inductor : public Component {
private:
    double inductance_;
    double voltage_;
    double current_;
    double flux_;

public:
    Inductor(const std::string& name, double inductance);

    void setInductance(double L);
    void setInitialCurrent(double I0);

    void initialize() override;
    void update(double t, double dt) override;

    double getVoltage() const { return voltage_; }
    double getCurrent() const { return current_; }
    double getFlux() const { return flux_; }
};

// Voltage source
class VoltageSource : public Component {
private:
    double voltage_;
    double current_;
    std::function<double(double)> voltage_func_;

public:
    VoltageSource(const std::string& name, double voltage);
    VoltageSource(const std::string& name, std::function<double(double)> func);

    void setVoltage(double V);
    void setVoltageFunction(std::function<double(double)> func);

    void initialize() override;
    void update(double t, double dt) override;

    double getVoltage() const { return voltage_; }
    double getCurrent() const { return current_; }
};

// Current source
class CurrentSource : public Component {
private:
    double current_;
    double voltage_;
    std::function<double(double)> current_func_;

public:
    CurrentSource(const std::string& name, double current);
    CurrentSource(const std::string& name, std::function<double(double)> func);

    void setCurrent(double I);
    void setCurrentFunction(std::function<double(double)> func);

    void initialize() override;
    void update(double t, double dt) override;

    double getVoltage() const { return voltage_; }
    double getCurrent() const { return current_; }
};

// Diode component
class Diode : public Component {
private:
    double saturation_current_;
    double thermal_voltage_;
    double voltage_;
    double current_;

public:
    Diode(const std::string& name, double Is = 1e-12, double Vt = 0.026);

    void setSaturationCurrent(double Is);
    void setThermalVoltage(double Vt);

    void initialize() override;
    void update(double t, double dt) override;

    double getVoltage() const { return voltage_; }
    double getCurrent() const { return current_; }
};

// Transistor (simplified BJT model)
class Transistor : public Component {
private:
    double beta_;
    double vbe_;
    double vce_;
    double ib_;
    double ic_;
    double ie_;

public:
    Transistor(const std::string& name, double beta = 100.0);

    void setBeta(double beta);

    void initialize() override;
    void update(double t, double dt) override;

    double getBaseEmitterVoltage() const { return vbe_; }
    double getCollectorEmitterVoltage() const { return vce_; }
    double getBaseCurrent() const { return ib_; }
    double getCollectorCurrent() const { return ic_; }
    double getEmitterCurrent() const { return ie_; }
};

// Op-Amp (ideal model)
class OpAmp : public Component {
private:
    double gain_;
    double v_plus_;
    double v_minus_;
    double v_out_;

public:
    OpAmp(const std::string& name, double gain = 1e6);

    void setGain(double A);

    void initialize() override;
    void update(double t, double dt) override;

    double getOutputVoltage() const { return v_out_; }
};

} // namespace components
} // namespace modeling
} // namespace hala

#endif // HALA_ELECTRICAL_COMPONENTS_H
