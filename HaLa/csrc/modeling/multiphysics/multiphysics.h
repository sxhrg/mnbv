#ifndef HALA_MULTIPHYSICS_H
#define HALA_MULTIPHYSICS_H

#include "../modeling.h"
#include <memory>
#include <vector>
#include <map>

namespace hala {
namespace modeling {
namespace multiphysics {

// Coupling types
enum class CouplingType {
    ONE_WAY,      // One-way coupling
    TWO_WAY,      // Two-way coupling
    ITERATIVE     // Iterative coupling
};

// Domain types
enum class DomainType {
    MECHANICAL,
    ELECTRICAL,
    THERMAL,
    FLUID,
    ELECTROMAGNETIC,
    CHEMICAL
};

// Coupling interface
class CouplingInterface {
public:
    std::string from_domain;
    std::string to_domain;
    std::string from_variable;
    std::string to_variable;
    CouplingType type;
    std::function<double(double)> transfer_function;

    CouplingInterface(const std::string& from_dom, const std::string& to_dom,
                     const std::string& from_var, const std::string& to_var,
                     CouplingType coupling_type = CouplingType::TWO_WAY);

    double transfer(double value) const;
};

// Multiphysics model
class MultiphysicsModel {
private:
    std::map<std::string, std::shared_ptr<Model>> domains_;
    std::vector<CouplingInterface> couplings_;
    std::map<std::string, DomainType> domain_types_;

public:
    MultiphysicsModel(const std::string& name);

    void addDomain(const std::string& name, std::shared_ptr<Model> model,
                   DomainType type);
    void addCoupling(const CouplingInterface& coupling);

    std::shared_ptr<Model> getDomain(const std::string& name);
    const std::vector<CouplingInterface>& getCouplings() const;

    void initialize();
    void validate();
};

// Electromechanical coupling
class ElectromechanicalCoupling {
public:
    // Motor model
    struct MotorParameters {
        double resistance;        // Ohm
        double inductance;        // H
        double torque_constant;   // Nm/A
        double back_emf_constant; // V·s/rad
        double inertia;          // kg·m^2
        double damping;          // Nm·s/rad
    };

    static std::shared_ptr<MultiphysicsModel> createMotorModel(
        const std::string& name, const MotorParameters& params);

    // Piezoelectric model
    struct PiezoParameters {
        double piezo_coefficient; // C/N
        double capacitance;       // F
        double stiffness;         // N/m
        double mass;             // kg
    };

    static std::shared_ptr<MultiphysicsModel> createPiezoModel(
        const std::string& name, const PiezoParameters& params);
};

// Thermal-fluid coupling
class ThermalFluidCoupling {
public:
    // Heat exchanger model
    struct HeatExchangerParameters {
        double area;              // m^2
        double U;                 // W/(m^2·K)
        double mass_flow_rate;    // kg/s
        double specific_heat;     // J/(kg·K)
    };

    static std::shared_ptr<MultiphysicsModel> createHeatExchangerModel(
        const std::string& name, const HeatExchangerParameters& params);

    // Convection model
    struct ConvectionParameters {
        double heat_transfer_coeff; // W/(m^2·K)
        double surface_area;        // m^2
        double fluid_velocity;      // m/s
        double fluid_density;       // kg/m^3
    };

    static std::shared_ptr<MultiphysicsModel> createConvectionModel(
        const std::string& name, const ConvectionParameters& params);
};

// Fluid-structure interaction
class FluidStructureInteraction {
public:
    // FSI parameters
    struct FSIParameters {
        double fluid_density;     // kg/m^3
        double fluid_viscosity;   // Pa·s
        double structure_density; // kg/m^3
        double structure_stiffness; // N/m
        double structure_damping; // Ns/m
    };

    static std::shared_ptr<MultiphysicsModel> createFSIModel(
        const std::string& name, const FSIParameters& params);

    // Aeroelastic model
    struct AeroelasticParameters {
        double air_density;       // kg/m^3
        double wing_area;         // m^2
        double wing_stiffness;    // N/m
        double wing_mass;         // kg
        double lift_coefficient;  // dimensionless
    };

    static std::shared_ptr<MultiphysicsModel> createAeroelasticModel(
        const std::string& name, const AeroelasticParameters& params);
};

// Multiphysics solver
class MultiphysicsSolver {
public:
    enum class SolutionStrategy {
        MONOLITHIC,   // Solve all domains together
        PARTITIONED,  // Solve domains separately with coupling
        STAGGERED     // Staggered solution approach
    };

private:
    std::shared_ptr<MultiphysicsModel> model_;
    SolutionStrategy strategy_;
    double coupling_tolerance_;
    int max_coupling_iterations_;

public:
    MultiphysicsSolver(std::shared_ptr<MultiphysicsModel> model);

    void setSolutionStrategy(SolutionStrategy strategy);
    void setCouplingTolerance(double tol);
    void setMaxCouplingIterations(int max_iter);

    SimulationResult solve(double start_time, double end_time, double time_step);

private:
    SimulationResult solveMonolithic(double start_time, double end_time, double time_step);
    SimulationResult solvePartitioned(double start_time, double end_time, double time_step);
    SimulationResult solveStaggered(double start_time, double end_time, double time_step);

    void transferCouplingData();
    bool checkCouplingConvergence();
};

// Co-simulation coordinator
class CoSimulationCoordinator {
public:
    struct SubsystemInfo {
        std::string name;
        std::shared_ptr<Model> model;
        double time_step;
        std::vector<std::string> inputs;
        std::vector<std::string> outputs;
    };

private:
    std::vector<SubsystemInfo> subsystems_;
    std::vector<CouplingInterface> couplings_;
    double master_time_step_;

public:
    CoSimulationCoordinator();

    void addSubsystem(const SubsystemInfo& subsystem);
    void addCoupling(const CouplingInterface& coupling);
    void setMasterTimeStep(double dt);

    SimulationResult run(double start_time, double end_time);

private:
    void synchronizeSubsystems(double time);
    void exchangeData();
};

} // namespace multiphysics
} // namespace modeling
} // namespace hala

#endif // HALA_MULTIPHYSICS_H
