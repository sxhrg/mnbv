#ifndef HALA_MODELING_H
#define HALA_MODELING_H

#include "../core/tensor.h"
#include "../ode/ode_solver.h"
#include "../optim/optimizer.h"
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>

namespace hala {
namespace modeling {

// Forward declarations
class Component;
class Connection;
class Model;
class SimulationEngine;

// Variable types in modeling
enum class VariableType {
    REAL,
    INTEGER,
    BOOLEAN,
    STRING
};

// Causality types
enum class Causality {
    INPUT,
    OUTPUT,
    PARAMETER,
    STATE,
    LOCAL
};

// Variable class
class Variable {
public:
    std::string name;
    VariableType type;
    Causality causality;
    double value;
    std::string unit;
    std::string description;

    Variable(const std::string& name, VariableType type, Causality causality);
    void setValue(double val);
    double getValue() const;
};

// Equation class
class Equation {
public:
    std::string lhs;  // Left-hand side variable
    std::string rhs;  // Right-hand side expression
    std::function<double(const std::map<std::string, double>&)> eval_func;

    Equation(const std::string& lhs, const std::string& rhs);
    double evaluate(const std::map<std::string, double>& vars) const;
};

// Component base class
class Component {
protected:
    std::string name_;
    std::string type_;
    std::map<std::string, std::shared_ptr<Variable>> variables_;
    std::vector<Equation> equations_;

public:
    Component(const std::string& name, const std::string& type);
    virtual ~Component() = default;

    void addVariable(std::shared_ptr<Variable> var);
    void addEquation(const Equation& eq);

    std::shared_ptr<Variable> getVariable(const std::string& name);
    const std::vector<Equation>& getEquations() const;

    virtual void initialize() = 0;
    virtual void update(double t, double dt) = 0;

    std::string getName() const { return name_; }
    std::string getType() const { return type_; }
};

// Connection between components
class Connection {
public:
    std::string from_component;
    std::string from_port;
    std::string to_component;
    std::string to_port;

    Connection(const std::string& from_comp, const std::string& from_p,
               const std::string& to_comp, const std::string& to_p);
};

// Model class
class Model {
private:
    std::string name_;
    std::map<std::string, std::shared_ptr<Component>> components_;
    std::vector<Connection> connections_;
    std::map<std::string, double> parameters_;

public:
    Model(const std::string& name);

    void addComponent(std::shared_ptr<Component> comp);
    void addConnection(const Connection& conn);
    void setParameter(const std::string& name, double value);

    std::shared_ptr<Component> getComponent(const std::string& name);
    const std::vector<Connection>& getConnections() const;

    void initialize();
    void validate();

    std::string getName() const { return name_; }
};

// Simulation result
struct SimulationResult {
    std::vector<double> time;
    std::map<std::string, std::vector<double>> variables;
    bool success;
    std::string message;
};

// Simulation engine
class SimulationEngine {
private:
    std::shared_ptr<Model> model_;
    double start_time_;
    double end_time_;
    double time_step_;
    bool real_time_;

    // State vector
    std::vector<double> state_;
    std::vector<std::string> state_names_;

    // ODE solver
    std::shared_ptr<ode::ODESolver> solver_;

public:
    SimulationEngine(std::shared_ptr<Model> model);

    void setTimeRange(double start, double end);
    void setTimeStep(double dt);
    void setRealTime(bool rt);

    SimulationResult run();

private:
    void buildStateVector();
    void buildEquationSystem();
    std::vector<double> computeDerivatives(double t, const std::vector<double>& state);
};

} // namespace modeling
} // namespace hala

#endif // HALA_MODELING_H
