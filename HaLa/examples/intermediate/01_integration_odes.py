"""
HaLa Intermediate Example: Numerical Integration and ODEs
==========================================================

Demonstrates:
- Numerical integration (quadrature)
- Solving ordinary differential equations (ODEs)
- System of ODEs
- Event detection

Author: HaLa Development Team
License: See LICENSE file
"""

import hala
import numpy as np
import matplotlib.pyplot as plt


def numerical_integration():
    """Demonstrate numerical integration."""
    print("\n" + "=" * 60)
    print("Numerical Integration")
    print("=" * 60)

    from hala.integrate import quad

    # Example 1: Integrate x^2 from 0 to 1
    def f1(x):
        return x**2

    result, error = quad(f1, 0, 1)
    print(f"\n∫₀¹ x² dx = {result:.6f} (error: {error:.2e})")
    print(f"Analytical result: {1/3:.6f}")

    # Example 2: Integrate sin(x) from 0 to π
    def f2(x):
        return hala.sin(x)

    result, error = quad(f2, 0, hala.pi)
    print(f"\n∫₀ᵖⁱ sin(x) dx = {result:.6f} (error: {error:.2e})")
    print(f"Analytical result: 2.000000")

    # Example 3: Gaussian integral
    def f3(x):
        return hala.exp(-x**2)

    result, error = quad(f3, -hala.inf, hala.inf)
    print(f"\n∫₋∞^∞ e^(-x²) dx = {result:.6f} (error: {error:.2e})")
    print(f"Analytical result: {hala.sqrt(hala.pi):.6f}")


def simple_ode():
    """Solve a simple ODE: dy/dt = -k*y (exponential decay)."""
    print("\n" + "=" * 60)
    print("Simple ODE: Exponential Decay")
    print("=" * 60)

    from hala.integrate import odeint

    # Define ODE
    def dydt(y, t, k):
        return -k * y

    # Parameters
    y0 = 1.0  # Initial condition
    k = 0.5   # Decay constant
    t = hala.linspace(0, 10, 100)

    # Solve
    y = odeint(dydt, y0, t, args=(k,))

    print(f"\nInitial value: y(0) = {y0}")
    print(f"Decay constant: k = {k}")
    print(f"Final value: y(10) = {y[-1]:.6f}")
    print(f"Analytical: y(10) = {y0 * hala.exp(-k * 10):.6f}")

    # Plot (optional)
    try:
        plt.figure(figsize=(10, 6))
        plt.plot(t, y, 'b-', label='Numerical solution')
        plt.plot(t, y0 * hala.exp(-k * t), 'r--', label='Analytical solution')
        plt.xlabel('Time')
        plt.ylabel('y(t)')
        plt.title('Exponential Decay')
        plt.legend()
        plt.grid(True)
        plt.savefig('exponential_decay.png')
        print("\nPlot saved to: exponential_decay.png")
    except:
        print("\nMatplotlib not available, skipping plot")


def harmonic_oscillator():
    """Solve harmonic oscillator: d²x/dt² + ω²x = 0."""
    print("\n" + "=" * 60)
    print("Harmonic Oscillator")
    print("=" * 60)

    from hala.integrate import odeint

    # Convert to first-order system
    # Let y = [x, v] where v = dx/dt
    # dy/dt = [v, -ω²x]
    def dydt(y, t, omega):
        x, v = y
        return [v, -omega**2 * x]

    # Parameters
    omega = 2.0  # Angular frequency
    y0 = [1.0, 0.0]  # Initial position and velocity
    t = hala.linspace(0, 10, 200)

    # Solve
    y = odeint(dydt, y0, t, args=(omega,))
    x = y[:, 0]
    v = y[:, 1]

    print(f"\nAngular frequency: ω = {omega}")
    print(f"Period: T = {2*hala.pi/omega:.4f}")
    print(f"Initial conditions: x(0) = {y0[0]}, v(0) = {y0[1]}")

    # Check energy conservation
    E = 0.5 * v**2 + 0.5 * omega**2 * x**2
    print(f"\nEnergy (should be constant):")
    print(f"  Initial: {E[0]:.6f}")
    print(f"  Final:   {E[-1]:.6f}")
    print(f"  Variation: {(E.max() - E.min()) / E[0] * 100:.4f}%")

    # Plot
    try:
        fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(10, 8))

        ax1.plot(t, x, 'b-', label='Position')
        ax1.plot(t, v, 'r-', label='Velocity')
        ax1.set_xlabel('Time')
        ax1.set_ylabel('x, v')
        ax1.set_title('Harmonic Oscillator')
        ax1.legend()
        ax1.grid(True)

        ax2.plot(x, v, 'g-')
        ax2.set_xlabel('Position')
        ax2.set_ylabel('Velocity')
        ax2.set_title('Phase Space')
        ax2.grid(True)

        plt.tight_layout()
        plt.savefig('harmonic_oscillator.png')
        print("\nPlot saved to: harmonic_oscillator.png")
    except:
        print("\nMatplotlib not available, skipping plot")


def lotka_volterra():
    """Solve Lotka-Volterra equations (predator-prey model)."""
    print("\n" + "=" * 60)
    print("Lotka-Volterra Equations (Predator-Prey)")
    print("=" * 60)

    from hala.integrate import odeint

    # Define system
    def dydt(y, t, alpha, beta, gamma, delta):
        x, y_val = y  # x: prey, y: predator
        dxdt = alpha * x - beta * x * y_val
        dydt = -gamma * y_val + delta * x * y_val
        return [dxdt, dydt]

    # Parameters
    alpha = 1.5   # Prey growth rate
    beta = 1.0    # Predation rate
    gamma = 3.0   # Predator death rate
    delta = 1.0   # Predator growth from predation

    # Initial populations
    y0 = [10, 5]  # [prey, predator]

    # Time span
    t = hala.linspace(0, 15, 1000)

    # Solve
    y = odeint(dydt, y0, t, args=(alpha, beta, gamma, delta))
    prey = y[:, 0]
    predator = y[:, 1]

    print(f"\nParameters:")
    print(f"  α (prey growth): {alpha}")
    print(f"  β (predation): {beta}")
    print(f"  γ (predator death): {gamma}")
    print(f"  δ (predator growth): {delta}")
    print(f"\nInitial populations:")
    print(f"  Prey: {y0[0]}")
    print(f"  Predator: {y0[1]}")

    # Plot
    try:
        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 5))

        ax1.plot(t, prey, 'b-', label='Prey')
        ax1.plot(t, predator, 'r-', label='Predator')
        ax1.set_xlabel('Time')
        ax1.set_ylabel('Population')
        ax1.set_title('Population Dynamics')
        ax1.legend()
        ax1.grid(True)

        ax2.plot(prey, predator, 'g-')
        ax2.set_xlabel('Prey Population')
        ax2.set_ylabel('Predator Population')
        ax2.set_title('Phase Space')
        ax2.grid(True)

        plt.tight_layout()
        plt.savefig('lotka_volterra.png')
        print("\nPlot saved to: lotka_volterra.png")
    except:
        print("\nMatplotlib not available, skipping plot")


def stiff_ode():
    """Solve a stiff ODE using appropriate solver."""
    print("\n" + "=" * 60)
    print("Stiff ODE Example")
    print("=" * 60)

    from hala.integrate import solve_ivp

    # Van der Pol oscillator (stiff for large μ)
    def dydt(t, y, mu):
        x, v = y
        return [v, mu * (1 - x**2) * v - x]

    # Parameters
    mu = 1000.0  # Stiffness parameter
    y0 = [2.0, 0.0]
    t_span = [0, 3000]

    print(f"\nVan der Pol oscillator with μ = {mu}")
    print("Using stiff solver (BDF method)...")

    # Solve with stiff solver
    sol = solve_ivp(dydt, t_span, y0, args=(mu,),
                    method='BDF', dense_output=True)

    print(f"Number of function evaluations: {sol.nfev}")
    print(f"Number of Jacobian evaluations: {sol.njev}")
    print(f"Success: {sol.success}")

    # Evaluate solution
    t = hala.linspace(0, 3000, 1000)
    y = sol.sol(t)

    # Plot
    try:
        plt.figure(figsize=(10, 6))
        plt.plot(t, y[0], 'b-')
        plt.xlabel('Time')
        plt.ylabel('x(t)')
        plt.title(f'Van der Pol Oscillator (μ = {mu})')
        plt.grid(True)
        plt.savefig('stiff_ode.png')
        print("\nPlot saved to: stiff_ode.png")
    except:
        print("\nMatplotlib not available, skipping plot")


def main():
    """Run all examples."""
    print("=" * 60)
    print("HaLa Numerical Integration and ODE Examples")
    print("=" * 60)

    numerical_integration()
    simple_ode()
    harmonic_oscillator()
    lotka_volterra()
    stiff_ode()

    print("\n" + "=" * 60)
    print("All examples completed successfully!")
    print("=" * 60)


if __name__ == "__main__":
    main()
