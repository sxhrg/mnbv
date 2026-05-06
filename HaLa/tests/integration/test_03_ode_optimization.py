"""
Integration Test 3: ODE + Optimization Integration

Tests integration between ODE solvers and optimization algorithms.
"""
import pytest
import numpy as np
from scipy.integrate import odeint, solve_ivp
from scipy.optimize import minimize, differential_evolution
import sys
import os

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))


class TestODEOptimizationIntegration:
    """Test ODE solver and optimization integration."""

    def test_parameter_estimation_simple_ode(self):
        """Test parameter estimation for a simple ODE system."""
        # True parameters
        k_true = 0.5

        # ODE: dy/dt = -k * y
        def ode_func(y, t, k):
            return -k * y

        # Generate synthetic data
        y0 = 1.0
        t = np.linspace(0, 10, 50)
        y_true = odeint(ode_func, y0, t, args=(k_true,)).flatten()
        y_noisy = y_true + np.random.randn(len(t)) * 0.05

        # Objective function for parameter estimation
        def objective(k):
            y_pred = odeint(ode_func, y0, t, args=(k[0],)).flatten()
            return np.sum((y_pred - y_noisy) ** 2)

        # Optimize
        result = minimize(objective, x0=[0.3], bounds=[(0.1, 1.0)])

        assert result.success
        assert np.abs(result.x[0] - k_true) < 0.1

    def test_optimal_control_problem(self):
        """Test optimal control for ODE system."""
        # System: dx/dt = u (control input)
        # Objective: minimize integral of (x^2 + u^2)

        def system_dynamics(t, x, u_func):
            u = u_func(t)
            return u

        # Discretize control
        n_steps = 20
        t_span = (0, 2.0)
        t_eval = np.linspace(t_span[0], t_span[1], n_steps)

        def objective(u_values):
            # Interpolate control
            def u_func(t):
                idx = np.searchsorted(t_eval, t)
                if idx >= len(u_values):
                    return u_values[-1]
                return u_values[idx]

            # Solve ODE
            sol = solve_ivp(system_dynamics, t_span, [0.0],
                          args=(u_func,), t_eval=t_eval)

            # Compute cost
            x = sol.y[0]
            cost = np.sum(x**2 + u_values**2)
            return cost

        # Optimize control
        u0 = np.zeros(n_steps)
        result = minimize(objective, u0, method='L-BFGS-B')

        assert result.success
        assert result.fun < 1.0  # Should achieve low cost

    def test_trajectory_optimization(self):
        """Test trajectory optimization for dynamical system."""
        # Double integrator: d²x/dt² = u
        # State: [x, v], Control: u

        def dynamics(t, state, u_func):
            x, v = state
            u = u_func(t)
            return [v, u]

        # Target: reach x=1, v=0 from x=0, v=0
        x_target = np.array([1.0, 0.0])
        t_span = (0, 1.0)
        n_steps = 15
        t_eval = np.linspace(t_span[0], t_span[1], n_steps)

        def objective(u_values):
            def u_func(t):
                idx = min(int(t / t_span[1] * len(u_values)), len(u_values) - 1)
                return u_values[idx]

            sol = solve_ivp(dynamics, t_span, [0.0, 0.0],
                          args=(u_func,), t_eval=t_eval)

            # Terminal cost + control effort
            final_state = sol.y[:, -1]
            terminal_cost = np.sum((final_state - x_target) ** 2)
            control_cost = 0.01 * np.sum(u_values ** 2)

            return terminal_cost + control_cost

        # Optimize
        u0 = np.zeros(n_steps)
        result = minimize(objective, u0, method='L-BFGS-B',
                        bounds=[(-5, 5)] * n_steps)

        assert result.success
        assert result.fun < 0.1

    def test_model_fitting_with_ode(self):
        """Test fitting ODE model to experimental data."""
        # Lotka-Volterra predator-prey model
        def lotka_volterra(t, y, params):
            alpha, beta, gamma, delta = params
            prey, predator = y
            dprey = alpha * prey - beta * prey * predator
            dpredator = -gamma * predator + delta * prey * predator
            return [dprey, dpredator]

        # True parameters
        params_true = [1.5, 1.0, 3.0, 1.0]
        y0 = [10, 5]
        t = np.linspace(0, 15, 100)

        # Generate data
        sol = solve_ivp(lotka_volterra, (t[0], t[-1]), y0,
                       args=(params_true,), t_eval=t, method='RK45')
        data = sol.y.T + np.random.randn(*sol.y.T.shape) * 0.5

        # Fit model
        def objective(params):
            if np.any(np.array(params) <= 0):
                return 1e10

            sol_pred = solve_ivp(lotka_volterra, (t[0], t[-1]), y0,
                               args=(params,), t_eval=t, method='RK45')

            if not sol_pred.success:
                return 1e10

            return np.sum((sol_pred.y.T - data) ** 2)

        # Optimize with bounds
        bounds = [(0.1, 5.0)] * 4
        result = differential_evolution(objective, bounds, seed=42, maxiter=100)

        # Check if parameters are reasonably close
        param_error = np.linalg.norm(result.x - params_true) / np.linalg.norm(params_true)
        assert param_error < 0.5  # Within 50% error

    def test_sensitivity_analysis_with_optimization(self):
        """Test sensitivity analysis combined with optimization."""
        # ODE: dy/dt = -k*y + u
        def ode_with_control(y, t, k, u):
            return -k * y + u

        k = 0.5
        u_values = np.linspace(0, 1, 10)
        t = np.linspace(0, 5, 50)
        y0 = 1.0

        # Compute sensitivity to control
        sensitivities = []
        for u in u_values:
            y = odeint(ode_with_control, y0, t, args=(k, u))
            final_value = y[-1, 0]
            sensitivities.append(final_value)

        sensitivities = np.array(sensitivities)

        # Find optimal control to reach target
        target = 0.5

        def objective(u):
            y = odeint(ode_with_control, y0, t, args=(k, u[0]))
            return (y[-1, 0] - target) ** 2

        result = minimize(objective, x0=[0.5], bounds=[(0, 1)])

        assert result.success
        assert np.abs(result.fun) < 0.01

    def test_constrained_ode_optimization(self):
        """Test optimization with ODE constraints."""
        # Minimize control effort while reaching target

        def dynamics(t, x, u_func):
            return u_func(t)

        t_span = (0, 1.0)
        n_steps = 10
        t_eval = np.linspace(t_span[0], t_span[1], n_steps)
        x_target = 1.0

        def objective(u_values):
            # Minimize control effort
            return np.sum(u_values ** 2)

        def constraint(u_values):
            # Must reach target
            def u_func(t):
                idx = min(int(t / t_span[1] * len(u_values)), len(u_values) - 1)
                return u_values[idx]

            sol = solve_ivp(dynamics, t_span, [0.0],
                          args=(u_func,), t_eval=t_eval)
            final_x = sol.y[0, -1]
            return final_x - x_target

        from scipy.optimize import NonlinearConstraint

        constraint_obj = NonlinearConstraint(constraint, 0, 0)
        u0 = np.ones(n_steps)

        result = minimize(objective, u0, method='SLSQP',
                        constraints=constraint_obj)

        assert result.success or np.abs(constraint(result.x)) < 0.1

    def test_multi_objective_ode_optimization(self):
        """Test multi-objective optimization with ODE."""
        # Minimize both time and energy

        def dynamics(t, x, u):
            return u

        def solve_for_control(u_value, t_final):
            sol = solve_ivp(dynamics, (0, t_final), [0.0],
                          args=(u_value,), dense_output=True)
            return sol.y[0, -1]

        # Objective: reach x=1 with minimum time and energy
        def objective(params):
            u, t_final = params
            if t_final <= 0:
                return 1e10

            sol = solve_ivp(dynamics, (0, t_final), [0.0],
                          args=(u,), t_eval=[t_final])

            final_x = sol.y[0, -1]
            position_error = (final_x - 1.0) ** 2
            time_cost = t_final
            energy_cost = u ** 2 * t_final

            return position_error * 100 + time_cost + 0.1 * energy_cost

        result = minimize(objective, x0=[1.0, 1.0],
                        bounds=[(0.1, 10), (0.1, 10)])

        assert result.success
        assert result.fun < 10.0


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
