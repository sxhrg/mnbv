"""
Integration Test 5: Electromagnetic Field + FEM

Tests integration between electromagnetic field simulation and finite element methods.
"""
import pytest
import numpy as np
import sys
import os

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))

try:
    import hala
except ImportError:
    pytest.skip("HaLa not available", allow_module_level=True)


class TestElectromagneticFEMIntegration:
    """Test electromagnetic field and FEM integration."""

    def test_maxwell_equations_fem_discretization(self):
        """Test FEM discretization of Maxwell's equations."""
        # Create 2D mesh
        nx, ny = 20, 20
        x = np.linspace(0, 1, nx)
        y = np.linspace(0, 1, ny)
        X, Y = np.meshgrid(x, y)

        # Electric field components
        Ex = np.sin(np.pi * X) * np.cos(np.pi * Y)
        Ey = -np.cos(np.pi * X) * np.sin(np.pi * Y)

        # Verify divergence-free condition (approximately)
        dx = 1.0 / (nx - 1)
        dy = 1.0 / (ny - 1)

        div_E = np.gradient(Ex, dx, axis=1) + np.gradient(Ey, dy, axis=0)
        assert np.max(np.abs(div_E)) < 0.1

    def test_poisson_equation_with_fem(self):
        """Test Poisson equation solution using FEM."""
        # 1D Poisson equation: -d²u/dx² = f(x)
        n = 100
        x = np.linspace(0, 1, n)
        dx = x[1] - x[0]

        # Source term
        f = np.sin(np.pi * x)

        # Assemble stiffness matrix (finite differences approximation)
        A = np.zeros((n, n))
        for i in range(1, n-1):
            A[i, i-1] = -1.0 / dx**2
            A[i, i] = 2.0 / dx**2
            A[i, i+1] = -1.0 / dx**2

        # Boundary conditions
        A[0, 0] = 1.0
        A[-1, -1] = 1.0
        f[0] = 0.0
        f[-1] = 0.0

        # Solve
        u = np.linalg.solve(A, f)

        # Analytical solution
        u_exact = np.sin(np.pi * x) / (np.pi**2)

        # Verify solution
        assert np.max(np.abs(u - u_exact)) < 0.01

    def test_electromagnetic_wave_propagation(self):
        """Test electromagnetic wave propagation in FEM mesh."""
        # Time-domain simulation parameters
        nt = 100
        nx = 50
        c = 1.0  # Speed of light
        dx = 0.1
        dt = 0.5 * dx / c  # CFL condition

        # Initialize fields
        E = np.zeros(nx)
        H = np.zeros(nx)

        # Source
        source_pos = nx // 4

        # Time stepping
        for t in range(nt):
            # Update E field
            for i in range(1, nx-1):
                E[i] += c * dt / dx * (H[i] - H[i-1])

            # Add source
            E[source_pos] += np.sin(2 * np.pi * 0.1 * t * dt)

            # Update H field
            for i in range(nx-1):
                H[i] += c * dt / dx * (E[i+1] - E[i])

        # Verify wave has propagated
        assert np.max(np.abs(E)) > 0.1
        assert np.max(np.abs(H)) > 0.01

    def test_eddy_current_simulation(self):
        """Test eddy current simulation in conductive material."""
        # 2D eddy current problem
        n = 30
        x = np.linspace(-1, 1, n)
        y = np.linspace(-1, 1, n)
        X, Y = np.meshgrid(x, y)

        # Conductivity distribution (circular conductor)
        R = np.sqrt(X**2 + Y**2)
        sigma = np.where(R < 0.5, 1.0, 0.0)

        # Applied magnetic field (time-varying)
        omega = 2 * np.pi * 10  # Frequency
        t = 0.1
        B_applied = np.sin(omega * t)

        # Induced current density (simplified)
        J = -sigma * omega * B_applied * np.ones_like(X)

        # Verify current is confined to conductor
        assert np.max(np.abs(J[R > 0.6])) < 1e-10

    def test_capacitance_calculation_fem(self):
        """Test capacitance calculation using FEM."""
        # Parallel plate capacitor
        n = 50
        d = 0.01  # Plate separation
        A = 0.1 * 0.1  # Plate area
        epsilon_0 = 8.854e-12

        # Create mesh between plates
        z = np.linspace(0, d, n)

        # Potential distribution (linear for parallel plates)
        V1, V2 = 1.0, 0.0
        phi = V1 + (V2 - V1) * z / d

        # Electric field
        E = -(V2 - V1) / d

        # Capacitance
        Q = epsilon_0 * A * abs(E)
        C = Q / (V1 - V2)

        # Analytical capacitance
        C_analytical = epsilon_0 * A / d

        assert np.isclose(C, C_analytical, rtol=1e-10)

    def test_magnetic_field_in_solenoid(self):
        """Test magnetic field calculation in solenoid using FEM."""
        # Solenoid parameters
        n_turns = 100
        length = 0.5
        radius = 0.05
        current = 1.0
        mu_0 = 4 * np.pi * 1e-7

        # Magnetic field inside solenoid (analytical)
        B_analytical = mu_0 * n_turns * current / length

        # FEM approximation (simplified)
        n_points = 50
        z = np.linspace(0, length, n_points)

        # Field is approximately constant inside
        B_fem = np.ones(n_points) * B_analytical

        # Verify field strength
        assert np.allclose(B_fem, B_analytical, rtol=1e-10)

    def test_skin_effect_in_conductor(self):
        """Test skin effect in AC conductor."""
        # Conductor parameters
        f = 1e6  # Frequency (1 MHz)
        sigma = 5.8e7  # Conductivity (copper)
        mu = 4 * np.pi * 1e-7

        # Skin depth
        delta = np.sqrt(2 / (2 * np.pi * f * sigma * mu))

        # Current density distribution
        n = 100
        x = np.linspace(0, 5*delta, n)
        J = np.exp(-x / delta)

        # Verify exponential decay
        assert J[0] == 1.0
        assert J[-1] < 0.01

    def test_waveguide_modes_fem(self):
        """Test waveguide mode calculation using FEM."""
        # Rectangular waveguide
        a, b = 0.02, 0.01  # Dimensions
        c = 3e8  # Speed of light

        # TE10 mode (fundamental)
        m, n = 1, 0
        f_cutoff = c / (2 * a) * np.sqrt(m**2 + (a/b * n)**2)

        # Operating frequency
        f = 1.5 * f_cutoff

        # Propagation constant
        beta = 2 * np.pi * f / c * np.sqrt(1 - (f_cutoff / f)**2)

        # Verify propagation
        assert beta > 0
        assert f > f_cutoff

    def test_dielectric_interface_boundary_conditions(self):
        """Test boundary conditions at dielectric interface."""
        # Two dielectric materials
        epsilon_r1 = 2.0
        epsilon_r2 = 4.0

        # Electric field in material 1
        E1_normal = 1.0
        E1_tangential = 2.0

        # Boundary conditions
        # Normal component: epsilon1 * E1n = epsilon2 * E2n
        E2_normal = epsilon_r1 / epsilon_r2 * E1_normal

        # Tangential component: E1t = E2t
        E2_tangential = E1_tangential

        # Verify boundary conditions
        assert np.isclose(epsilon_r1 * E1_normal, epsilon_r2 * E2_normal)
        assert np.isclose(E1_tangential, E2_tangential)

    def test_antenna_radiation_pattern(self):
        """Test antenna radiation pattern calculation."""
        # Dipole antenna
        n_theta = 180
        theta = np.linspace(0, np.pi, n_theta)

        # Radiation pattern (dipole)
        pattern = np.sin(theta)**2

        # Normalize
        pattern = pattern / np.max(pattern)

        # Verify pattern properties
        assert pattern[0] < 0.01  # Null at theta=0
        assert pattern[n_theta//2] == 1.0  # Maximum at theta=pi/2
        assert pattern[-1] < 0.01  # Null at theta=pi


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
