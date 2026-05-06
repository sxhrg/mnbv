"""
HaLa Domain Example: Computational Fluid Dynamics (CFD)
========================================================

Demonstrates CFD simulation using HaLa:
- 2D incompressible Navier-Stokes equations
- Finite difference method
- Lid-driven cavity flow
- Visualization of results

Author: HaLa Development Team
License: See LICENSE file
"""

import hala
import numpy as np
import matplotlib.pyplot as plt
from matplotlib import cm


class LidDrivenCavity:
    """Simulate 2D lid-driven cavity flow."""

    def __init__(self, nx=50, ny=50, Re=100, dt=0.001):
        """
        Initialize the simulation.

        Parameters:
        -----------
        nx, ny : int
            Grid points in x and y directions
        Re : float
            Reynolds number
        dt : float
            Time step
        """
        self.nx = nx
        self.ny = ny
        self.Re = Re
        self.dt = dt

        # Domain size
        self.Lx = 1.0
        self.Ly = 1.0

        # Grid spacing
        self.dx = self.Lx / (nx - 1)
        self.dy = self.Ly / (ny - 1)

        # Kinematic viscosity
        self.nu = 1.0 / Re

        # Initialize fields
        self.u = hala.zeros((ny, nx))  # x-velocity
        self.v = hala.zeros((ny, nx))  # y-velocity
        self.p = hala.zeros((ny, nx))  # pressure

        # Grid coordinates
        self.x = hala.linspace(0, self.Lx, nx)
        self.y = hala.linspace(0, self.Ly, ny)
        self.X, self.Y = hala.meshgrid(self.x, self.y)

        print(f"Lid-Driven Cavity Simulation")
        print(f"  Grid: {nx} x {ny}")
        print(f"  Reynolds number: {Re}")
        print(f"  Time step: {dt}")
        print(f"  Viscosity: {self.nu:.6f}")

    def apply_boundary_conditions(self):
        """Apply boundary conditions."""
        # Bottom, left, right walls: no-slip (u=v=0)
        self.u[0, :] = 0
        self.v[0, :] = 0
        self.u[:, 0] = 0
        self.v[:, 0] = 0
        self.u[:, -1] = 0
        self.v[:, -1] = 0

        # Top wall: moving lid (u=1, v=0)
        self.u[-1, :] = 1.0
        self.v[-1, :] = 0

    def solve_momentum(self):
        """Solve momentum equations (predictor step)."""
        u = self.u
        v = self.v
        dt = self.dt
        dx = self.dx
        dy = self.dy
        nu = self.nu

        # Temporary arrays for new velocities
        un = u.copy()
        vn = v.copy()

        # Update u-velocity (interior points)
        u[1:-1, 1:-1] = (un[1:-1, 1:-1] -
                         dt * (un[1:-1, 1:-1] * (un[1:-1, 1:-1] - un[1:-1, 0:-2]) / dx +
                               vn[1:-1, 1:-1] * (un[1:-1, 1:-1] - un[0:-2, 1:-1]) / dy) +
                         dt * nu * ((un[1:-1, 2:] - 2*un[1:-1, 1:-1] + un[1:-1, 0:-2]) / dx**2 +
                                   (un[2:, 1:-1] - 2*un[1:-1, 1:-1] + un[0:-2, 1:-1]) / dy**2))

        # Update v-velocity (interior points)
        v[1:-1, 1:-1] = (vn[1:-1, 1:-1] -
                         dt * (un[1:-1, 1:-1] * (vn[1:-1, 1:-1] - vn[1:-1, 0:-2]) / dx +
                               vn[1:-1, 1:-1] * (vn[1:-1, 1:-1] - vn[0:-2, 1:-1]) / dy) +
                         dt * nu * ((vn[1:-1, 2:] - 2*vn[1:-1, 1:-1] + vn[1:-1, 0:-2]) / dx**2 +
                                   (vn[2:, 1:-1] - 2*vn[1:-1, 1:-1] + vn[0:-2, 1:-1]) / dy**2))

        self.apply_boundary_conditions()

    def solve_pressure(self, nit=50):
        """Solve pressure Poisson equation (corrector step)."""
        p = self.p
        u = self.u
        v = self.v
        dx = self.dx
        dy = self.dy
        dt = self.dt

        # Pressure Poisson equation
        for _ in range(nit):
            pn = p.copy()

            # Right-hand side
            b = (1.0 / dt *
                 ((u[1:-1, 2:] - u[1:-1, 0:-2]) / (2*dx) +
                  (v[2:, 1:-1] - v[0:-2, 1:-1]) / (2*dy)))

            # Solve Poisson equation
            p[1:-1, 1:-1] = (((pn[1:-1, 2:] + pn[1:-1, 0:-2]) * dy**2 +
                              (pn[2:, 1:-1] + pn[0:-2, 1:-1]) * dx**2) /
                             (2 * (dx**2 + dy**2)) -
                             dx**2 * dy**2 / (2 * (dx**2 + dy**2)) * b)

            # Boundary conditions for pressure (Neumann)
            p[:, -1] = p[:, -2]  # dp/dx = 0 at x = Lx
            p[0, :] = p[1, :]    # dp/dy = 0 at y = 0
            p[:, 0] = p[:, 1]    # dp/dx = 0 at x = 0
            p[-1, :] = 0         # p = 0 at y = Ly

    def correct_velocity(self):
        """Correct velocity field using pressure gradient."""
        u = self.u
        v = self.v
        p = self.p
        dt = self.dt
        dx = self.dx
        dy = self.dy

        # Correct u-velocity
        u[1:-1, 1:-1] = (u[1:-1, 1:-1] -
                         dt / dx * (p[1:-1, 2:] - p[1:-1, 0:-2]) / 2)

        # Correct v-velocity
        v[1:-1, 1:-1] = (v[1:-1, 1:-1] -
                         dt / dy * (p[2:, 1:-1] - p[0:-2, 1:-1]) / 2)

        self.apply_boundary_conditions()

    def step(self):
        """Perform one time step."""
        self.solve_momentum()
        self.solve_pressure()
        self.correct_velocity()

    def run(self, nt=1000, output_interval=100):
        """Run the simulation."""
        print(f"\nRunning simulation for {nt} time steps...")

        for n in range(nt):
            self.step()

            if (n + 1) % output_interval == 0:
                # Compute diagnostics
                u_max = hala.max(hala.abs(self.u))
                v_max = hala.max(hala.abs(self.v))
                p_max = hala.max(hala.abs(self.p))

                print(f"Step {n+1}/{nt}: "
                      f"u_max={u_max:.4f}, v_max={v_max:.4f}, p_max={p_max:.4f}")

        print("Simulation completed!")

    def plot_results(self, filename='cavity_flow.png'):
        """Plot velocity field and streamlines."""
        fig, axes = plt.subplots(2, 2, figsize=(14, 12))

        # Velocity magnitude
        velocity_mag = hala.sqrt(self.u**2 + self.v**2)

        # Plot 1: Velocity magnitude contour
        ax = axes[0, 0]
        contour = ax.contourf(self.X, self.Y, velocity_mag, levels=20, cmap=cm.viridis)
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_title('Velocity Magnitude')
        ax.set_aspect('equal')
        plt.colorbar(contour, ax=ax)

        # Plot 2: Streamlines
        ax = axes[0, 1]
        ax.streamplot(self.X, self.Y, self.u, self.v, density=1.5, color=velocity_mag,
                      cmap=cm.viridis, linewidth=1)
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_title('Streamlines')
        ax.set_aspect('equal')

        # Plot 3: Pressure contour
        ax = axes[1, 0]
        contour = ax.contourf(self.X, self.Y, self.p, levels=20, cmap=cm.RdBu_r)
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_title('Pressure')
        ax.set_aspect('equal')
        plt.colorbar(contour, ax=ax)

        # Plot 4: Velocity profiles along centerlines
        ax = axes[1, 1]
        mid_x = self.nx // 2
        mid_y = self.ny // 2
        ax.plot(self.u[:, mid_x], self.y, 'b-', label='u at x=0.5')
        ax.plot(self.x, self.v[mid_y, :], 'r-', label='v at y=0.5')
        ax.set_xlabel('Velocity')
        ax.set_ylabel('Position')
        ax.set_title('Velocity Profiles')
        ax.legend()
        ax.grid(True)

        plt.tight_layout()
        plt.savefig(filename, dpi=150)
        print(f"\nPlot saved to: {filename}")


def main():
    """Run CFD simulation."""
    print("=" * 60)
    print("HaLa CFD Example: Lid-Driven Cavity Flow")
    print("=" * 60)

    # Create simulation
    sim = LidDrivenCavity(nx=80, ny=80, Re=100, dt=0.001)

    # Run simulation
    sim.run(nt=5000, output_interval=500)

    # Plot results
    try:
        sim.plot_results('lid_driven_cavity.png')
    except Exception as e:
        print(f"\nCould not create plot: {e}")

    print("\n" + "=" * 60)
    print("Simulation completed successfully!")
    print("=" * 60)


if __name__ == "__main__":
    main()
