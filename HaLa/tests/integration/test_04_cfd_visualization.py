"""
Integration Test 4: CFD + Visualization Integration

Tests integration between CFD simulations and visualization.
"""
import pytest
import numpy as np
import matplotlib
matplotlib.use('Agg')  # Non-interactive backend
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D
import sys
import os

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))


class TestCFDVisualizationIntegration:
    """Test CFD and visualization integration."""

    def test_velocity_field_visualization(self):
        """Test visualization of velocity field."""
        # Create 2D velocity field
        nx, ny = 20, 20
        x = np.linspace(0, 1, nx)
        y = np.linspace(0, 1, ny)
        X, Y = np.meshgrid(x, y)

        # Velocity components (vortex flow)
        U = -np.sin(np.pi * Y)
        V = np.sin(np.pi * X)

        # Create visualization
        fig, ax = plt.subplots(figsize=(8, 6))
        ax.quiver(X, Y, U, V)
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_title('Velocity Field')

        # Save and verify
        import tempfile
        with tempfile.NamedTemporaryFile(suffix='.png', delete=False) as f:
            plt.savefig(f.name)
            assert os.path.exists(f.name)
            assert os.path.getsize(f.name) > 0
            os.unlink(f.name)

        plt.close()

    def test_pressure_contour_visualization(self):
        """Test pressure field contour visualization."""
        # Create pressure field
        nx, ny = 50, 50
        x = np.linspace(-1, 1, nx)
        y = np.linspace(-1, 1, ny)
        X, Y = np.meshgrid(x, y)

        # Pressure distribution (Gaussian)
        P = np.exp(-(X**2 + Y**2))

        # Create contour plot
        fig, ax = plt.subplots(figsize=(8, 6))
        contour = ax.contourf(X, Y, P, levels=20, cmap='viridis')
        plt.colorbar(contour, ax=ax, label='Pressure')
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_title('Pressure Field')

        # Verify plot was created
        assert len(ax.collections) > 0

        plt.close()

    def test_streamline_visualization(self):
        """Test streamline visualization for flow field."""
        # Create flow field
        nx, ny = 30, 30
        x = np.linspace(-2, 2, nx)
        y = np.linspace(-2, 2, ny)
        X, Y = np.meshgrid(x, y)

        # Flow around cylinder
        U = 1 - 1 / (X**2 + Y**2 + 0.1)
        V = np.zeros_like(U)

        # Create streamline plot
        fig, ax = plt.subplots(figsize=(10, 6))
        ax.streamplot(X, Y, U, V, density=1.5, color='b', linewidth=1)
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_title('Flow Streamlines')
        ax.set_aspect('equal')

        # Verify
        assert len(ax.patches) > 0 or len(ax.collections) > 0

        plt.close()

    def test_3d_scalar_field_visualization(self):
        """Test 3D scalar field visualization."""
        # Create 3D scalar field
        n = 15
        x = np.linspace(-1, 1, n)
        y = np.linspace(-1, 1, n)
        z = np.linspace(-1, 1, n)
        X, Y, Z = np.meshgrid(x, y, z)

        # Scalar field (distance from origin)
        F = np.sqrt(X**2 + Y**2 + Z**2)

        # Visualize isosurface
        fig = plt.figure(figsize=(10, 8))
        ax = fig.add_subplot(111, projection='3d')

        # Plot points where F is close to a value
        threshold = 0.7
        mask = np.abs(F - threshold) < 0.1
        ax.scatter(X[mask], Y[mask], Z[mask], c='r', marker='o', s=1)

        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_zlabel('z')
        ax.set_title('3D Scalar Field Isosurface')

        plt.close()

    def test_time_evolution_animation_data(self):
        """Test generation of time evolution data for animation."""
        # Simulate heat diffusion
        nx, ny = 50, 50
        nt = 20
        alpha = 0.01

        # Initialize temperature field
        T = np.zeros((nt, nx, ny))
        T[0, nx//2, ny//2] = 100.0  # Hot spot in center

        # Time evolution
        for t in range(1, nt):
            T[t, 1:-1, 1:-1] = T[t-1, 1:-1, 1:-1] + alpha * (
                T[t-1, 2:, 1:-1] + T[t-1, :-2, 1:-1] +
                T[t-1, 1:-1, 2:] + T[t-1, 1:-1, :-2] -
                4 * T[t-1, 1:-1, 1:-1]
            )

        # Verify evolution
        assert T.shape == (nt, nx, ny)
        assert np.all(T >= 0)
        assert T[0].max() > T[-1].max()  # Heat dissipates

        # Create sample frames
        for i in [0, nt//2, nt-1]:
            fig, ax = plt.subplots()
            im = ax.imshow(T[i], cmap='hot', interpolation='nearest')
            plt.colorbar(im, ax=ax)
            ax.set_title(f'Temperature at t={i}')
            plt.close()

    def test_vector_field_3d_visualization(self):
        """Test 3D vector field visualization."""
        # Create 3D vector field
        n = 8
        x = np.linspace(-1, 1, n)
        y = np.linspace(-1, 1, n)
        z = np.linspace(-1, 1, n)
        X, Y, Z = np.meshgrid(x, y, z)

        # Vector field (rotation)
        U = -Y
        V = X
        W = np.zeros_like(X)

        # Create 3D quiver plot
        fig = plt.figure(figsize=(10, 8))
        ax = fig.add_subplot(111, projection='3d')
        ax.quiver(X, Y, Z, U, V, W, length=0.1, normalize=True)

        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_zlabel('z')
        ax.set_title('3D Vector Field')

        plt.close()

    def test_particle_tracking_visualization(self):
        """Test particle tracking in flow field."""
        # Flow field
        def velocity_field(x, y):
            u = -np.sin(np.pi * y)
            v = np.sin(np.pi * x)
            return u, v

        # Initialize particles
        n_particles = 10
        particles = np.random.rand(n_particles, 2)

        # Track particles
        dt = 0.01
        n_steps = 100
        trajectories = np.zeros((n_steps, n_particles, 2))
        trajectories[0] = particles

        for t in range(1, n_steps):
            for i in range(n_particles):
                x, y = trajectories[t-1, i]
                u, v = velocity_field(x, y)
                trajectories[t, i] = [x + u*dt, y + v*dt]

        # Visualize trajectories
        fig, ax = plt.subplots(figsize=(8, 8))
        for i in range(n_particles):
            ax.plot(trajectories[:, i, 0], trajectories[:, i, 1], alpha=0.6)

        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_title('Particle Trajectories')
        ax.set_xlim(-0.5, 1.5)
        ax.set_ylim(-0.5, 1.5)

        plt.close()

    def test_vorticity_visualization(self):
        """Test vorticity field visualization."""
        # Create velocity field
        nx, ny = 40, 40
        x = np.linspace(0, 2*np.pi, nx)
        y = np.linspace(0, 2*np.pi, ny)
        X, Y = np.meshgrid(x, y)

        U = -np.sin(Y)
        V = np.sin(X)

        # Compute vorticity (curl of velocity)
        dv_dx = np.gradient(V, x, axis=1)
        du_dy = np.gradient(U, y, axis=0)
        vorticity = dv_dx - du_dy

        # Visualize
        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 6))

        # Velocity field
        ax1.quiver(X[::2, ::2], Y[::2, ::2], U[::2, ::2], V[::2, ::2])
        ax1.set_title('Velocity Field')
        ax1.set_xlabel('x')
        ax1.set_ylabel('y')

        # Vorticity
        im = ax2.contourf(X, Y, vorticity, levels=20, cmap='RdBu_r')
        plt.colorbar(im, ax=ax2, label='Vorticity')
        ax2.set_title('Vorticity Field')
        ax2.set_xlabel('x')
        ax2.set_ylabel('y')

        plt.close()

    def test_boundary_layer_visualization(self):
        """Test boundary layer profile visualization."""
        # Blasius boundary layer profile (approximation)
        y = np.linspace(0, 5, 100)
        eta = y
        u = np.tanh(eta)  # Simplified profile

        # Visualize
        fig, ax = plt.subplots(figsize=(8, 6))
        ax.plot(u, y, 'b-', linewidth=2)
        ax.axhline(y=0, color='k', linestyle='--', label='Wall')
        ax.set_xlabel('u/U∞')
        ax.set_ylabel('y')
        ax.set_title('Boundary Layer Velocity Profile')
        ax.grid(True, alpha=0.3)
        ax.legend()

        plt.close()

    def test_multi_field_comparison_visualization(self):
        """Test side-by-side comparison of multiple fields."""
        # Create multiple fields
        nx, ny = 40, 40
        x = np.linspace(0, 1, nx)
        y = np.linspace(0, 1, ny)
        X, Y = np.meshgrid(x, y)

        # Different fields
        field1 = np.sin(2*np.pi*X) * np.cos(2*np.pi*Y)
        field2 = np.exp(-((X-0.5)**2 + (Y-0.5)**2) / 0.1)
        field3 = X**2 - Y**2

        # Create comparison plot
        fig, axes = plt.subplots(1, 3, figsize=(15, 4))

        for ax, field, title in zip(axes, [field1, field2, field3],
                                    ['Field 1', 'Field 2', 'Field 3']):
            im = ax.contourf(X, Y, field, levels=20, cmap='viridis')
            plt.colorbar(im, ax=ax)
            ax.set_title(title)
            ax.set_xlabel('x')
            ax.set_ylabel('y')

        plt.tight_layout()
        plt.close()


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
