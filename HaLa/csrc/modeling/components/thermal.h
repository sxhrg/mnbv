#ifndef HALA_THERMAL_COMPONENTS_H
#define HALA_THERMAL_COMPONENTS_H

#include "../modeling.h"

namespace hala {
namespace modeling {
namespace components {

// Thermal capacitance (heat capacity)
class ThermalCapacitance : public Component {
private:
    double capacitance_;  // J/K
    double temperature_;  // K
    double heat_flow_;    // W

public:
    ThermalCapacitance(const std::string& name, double capacitance);

    void setCapacitance(double C);
    void setInitialTemperature(double T0);

    void initialize() override;
    void update(double t, double dt) override;

    double getTemperature() const { return temperature_; }
    double getHeatFlow() const { return heat_flow_; }
};

// Thermal resistance
class ThermalResistance : public Component {
private:
    double resistance_;   // K/W
    double heat_flow_;    // W
    double temp_diff_;    // K

public:
    ThermalResistance(const std::string& name, double resistance);

    void setResistance(double R);

    void initialize() override;
    void update(double t, double dt) override;

    double getHeatFlow() const { return heat_flow_; }
    double getTemperatureDifference() const { return temp_diff_; }
};

// Thermal conductor (inverse of resistance)
class ThermalConductor : public Component {
private:
    double conductance_;  // W/K
    double heat_flow_;    // W

public:
    ThermalConductor(const std::string& name, double conductance);

    void setConductance(double G);

    void initialize() override;
    void update(double t, double dt) override;

    double getHeatFlow() const { return heat_flow_; }
};

// Heat source
class HeatSource : public Component {
private:
    double heat_flow_;    // W
    std::function<double(double)> heat_func_;

public:
    HeatSource(const std::string& name, double heat_flow);
    HeatSource(const std::string& name, std::function<double(double)> func);

    void setHeatFlow(double Q);
    void setHeatFunction(std::function<double(double)> func);

    void initialize() override;
    void update(double t, double dt) override;

    double getHeatFlow() const { return heat_flow_; }
};

// Temperature source
class TemperatureSource : public Component {
private:
    double temperature_;  // K
    std::function<double(double)> temp_func_;

public:
    TemperatureSource(const std::string& name, double temperature);
    TemperatureSource(const std::string& name, std::function<double(double)> func);

    void setTemperature(double T);
    void setTemperatureFunction(std::function<double(double)> func);

    void initialize() override;
    void update(double t, double dt) override;

    double getTemperature() const { return temperature_; }
};

// Convective heat transfer
class ConvectiveHeatTransfer : public Component {
private:
    double heat_transfer_coeff_;  // W/(m^2·K)
    double area_;                 // m^2
    double heat_flow_;            // W

public:
    ConvectiveHeatTransfer(const std::string& name, double h, double area);

    void setHeatTransferCoefficient(double h);
    void setArea(double A);

    void initialize() override;
    void update(double t, double dt) override;

    double getHeatFlow() const { return heat_flow_; }
};

// Radiative heat transfer
class RadiativeHeatTransfer : public Component {
private:
    double emissivity_;           // dimensionless
    double area_;                 // m^2
    double stefan_boltzmann_;     // W/(m^2·K^4)
    double heat_flow_;            // W

public:
    RadiativeHeatTransfer(const std::string& name, double emissivity, double area);

    void setEmissivity(double epsilon);
    void setArea(double A);

    void initialize() override;
    void update(double t, double dt) override;

    double getHeatFlow() const { return heat_flow_; }
};

} // namespace components
} // namespace modeling
} // namespace hala

#endif // HALA_THERMAL_COMPONENTS_H
