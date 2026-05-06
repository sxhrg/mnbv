#ifndef HALA_NEURAL_ODE_H
#define HALA_NEURAL_ODE_H

#include <vector>
#include <functional>
#include <memory>
#include <string>

namespace hala {
namespace neural_ode {

// Forward declarations
class ODESolver;
class AdjointMethod;
class NeuralODELayer;

// Type definitions
using Tensor = std::vector<double>;
using TensorFunc = std::function<Tensor(double, const Tensor&)>;
using JacobianFunc = std::function<std::vector<Tensor>(double, const Tensor&)>;

// ODE Solver types
enum class SolverType {
    EULER,
    RK4,
    DOPRI5,
    ADAPTIVE_RK45
};

// Solver configuration
struct SolverConfig {
    SolverType type = SolverType::DOPRI5;
    double rtol = 1e-6;
    double atol = 1e-8;
    double step_size = 0.1;
    bool adaptive = true;
    int max_steps = 1000;
    bool use_adjoint = true;
};

// ODE Solution
struct ODESolution {
    std::vector<double> t;
    std::vector<Tensor> y;
    int nfev;  // Number of function evaluations
    bool success;
    std::string message;
};

// Base ODE Solver
class ODESolver {
public:
    virtual ~ODESolver() = default;
    virtual ODESolution solve(TensorFunc func, const Tensor& y0,
                             double t0, double t1, const SolverConfig& config) = 0;
    virtual std::string name() const = 0;
};

// Euler solver
class EulerSolver : public ODESolver {
public:
    ODESolution solve(TensorFunc func, const Tensor& y0,
                     double t0, double t1, const SolverConfig& config) override;
    std::string name() const override { return "Euler"; }
};

// RK4 solver
class RK4Solver : public ODESolver {
public:
    ODESolution solve(TensorFunc func, const Tensor& y0,
                     double t0, double t1, const SolverConfig& config) override;
    std::string name() const override { return "RK4"; }
};

// Dormand-Prince 5(4) solver
class Dopri5Solver : public ODESolver {
public:
    ODESolution solve(TensorFunc func, const Tensor& y0,
                     double t0, double t1, const SolverConfig& config) override;
    std::string name() const override { return "Dopri5"; }

private:
    double estimate_error(const Tensor& y4, const Tensor& y5) const;
    double compute_step_size(double h, double error, double tol) const;
};

// Adjoint Method for backpropagation
class AdjointMethod {
public:
    struct AdjointState {
        Tensor adjoint_y;
        Tensor adjoint_params;
        double t;
    };

    AdjointMethod(TensorFunc func, JacobianFunc jac);

    // Compute gradients using adjoint method
    std::pair<Tensor, Tensor> backward(
        const ODESolution& forward_sol,
        const Tensor& grad_output,
        const Tensor& params
    );

private:
    TensorFunc func_;
    JacobianFunc jac_;

    Tensor augmented_dynamics(double t, const Tensor& aug_state,
                             const Tensor& params);
};

// Neural ODE Layer
class NeuralODELayer {
public:
    NeuralODELayer(int input_dim, int hidden_dim, const SolverConfig& config);

    // Forward pass
    Tensor forward(const Tensor& x, double t0, double t1);

    // Backward pass
    Tensor backward(const Tensor& grad_output);

    // Get/set parameters
    Tensor get_parameters() const { return parameters_; }
    void set_parameters(const Tensor& params) { parameters_ = params; }

    // Get solver statistics
    int get_nfev() const { return nfev_; }

private:
    int input_dim_;
    int hidden_dim_;
    SolverConfig config_;
    Tensor parameters_;
    std::unique_ptr<ODESolver> solver_;
    std::unique_ptr<AdjointMethod> adjoint_;
    int nfev_;

    // Cached for backward pass
    ODESolution last_solution_;
    Tensor last_input_;
    double last_t0_, last_t1_;

    Tensor dynamics(double t, const Tensor& y);
    std::vector<Tensor> jacobian(double t, const Tensor& y);
};

// Factory function
std::unique_ptr<ODESolver> create_solver(SolverType type);

} // namespace neural_ode
} // namespace hala

#endif // HALA_NEURAL_ODE_H
