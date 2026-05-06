/**
 * hala_pde.c -- HaLa C core: Partial Differential Equation solvers
 *
 * Pure C11, self-contained. Implements explicit finite-difference
 * schemes for heat, wave, advection, Burgers, and diffusion-reaction
 * equations, plus iterative solvers for Laplace and Poisson.
 *
 * Grid convention: all 2D grids are row-major with dimensions nx x ny.
 * Boundary values (row 0, row nx-1, col 0, col ny-1) are held fixed
 * as Dirichlet conditions unless otherwise noted.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ================================================================== */
/*  1. hala_heat_1d -- 1D heat equation, explicit FTCS, Dirichlet BC   */
/* ================================================================== */

/**
 * Solve the 1D heat equation  du/dt = alpha * d^2u/dx^2  using the
 * explicit Forward-Time Central-Space (FTCS) scheme.
 *
 * Boundary conditions: u[0] and u[nx-1] are held constant (Dirichlet).
 *
 * @param u      Solution array (length nx), initial condition on entry,
 *               final state on exit.
 * @param nx     Number of spatial grid points.
 * @param dx     Spatial step size.
 * @param dt     Time step size.
 * @param alpha  Thermal diffusivity.
 * @param nt     Number of time steps to advance.
 */
void hala_heat_1d(double *u, int nx, double dx, double dt,
                  double alpha, int nt)
{
    if (!u || nx < 3 || nt <= 0) return;

    double r = alpha * dt / (dx * dx);

    double *u_new = (double *)malloc((size_t)nx * sizeof(double));
    if (!u_new) return;

    for (int t = 0; t < nt; ++t) {
        u_new[0]      = u[0];       /* left  BC */
        u_new[nx - 1] = u[nx - 1];  /* right BC */

        for (int i = 1; i < nx - 1; ++i)
            u_new[i] = u[i] + r * (u[i + 1] - 2.0 * u[i] + u[i - 1]);

        memcpy(u, u_new, (size_t)nx * sizeof(double));
    }

    free(u_new);
}

/* ================================================================== */
/*  2. hala_heat_2d -- 2D heat equation, explicit FTCS                 */
/* ================================================================== */

/**
 * Solve the 2D heat equation using explicit FTCS on an nx x ny grid.
 * Boundary rows/columns are held fixed (Dirichlet).
 *
 * @param u      Solution grid (nx * ny, row-major).
 * @param nx     Grid rows.
 * @param ny     Grid columns.
 * @param dx     Spatial step in x.
 * @param dy     Spatial step in y.
 * @param dt     Time step.
 * @param alpha  Thermal diffusivity.
 * @param nt     Number of time steps.
 */
void hala_heat_2d(double *u, int nx, int ny, double dx, double dy,
                  double dt, double alpha, int nt)
{
    if (!u || nx < 3 || ny < 3 || nt <= 0) return;

    double rx = alpha * dt / (dx * dx);
    double ry = alpha * dt / (dy * dy);

    size_t grid = (size_t)nx * (size_t)ny;
    double *u_new = (double *)malloc(grid * sizeof(double));
    if (!u_new) return;

    for (int t = 0; t < nt; ++t) {
        /* Copy boundary (entire grid, then overwrite interior) */
        memcpy(u_new, u, grid * sizeof(double));

        for (int i = 1; i < nx - 1; ++i) {
            for (int j = 1; j < ny - 1; ++j) {
                int idx = i * ny + j;
                u_new[idx] = u[idx]
                    + rx * (u[(i + 1) * ny + j] - 2.0 * u[idx] + u[(i - 1) * ny + j])
                    + ry * (u[i * ny + j + 1]   - 2.0 * u[idx] + u[i * ny + j - 1]);
            }
        }

        memcpy(u, u_new, grid * sizeof(double));
    }

    free(u_new);
}

/* ================================================================== */
/*  3. hala_wave_1d -- 1D wave equation, explicit central difference   */
/* ================================================================== */

/**
 * Solve the 1D wave equation  d^2u/dt^2 = c^2 * d^2u/dx^2  using
 * explicit central differences in both time and space.
 *
 * Two time levels are needed: u (current) and u_prev (previous).
 * On exit, u holds the solution at time nt*dt and u_prev holds the
 * solution at time (nt-1)*dt.
 *
 * Boundary conditions: u[0] and u[nx-1] are held fixed.
 *
 * @param u       Current solution (length nx).
 * @param u_prev  Previous time-step solution (length nx).
 * @param nx      Number of spatial grid points.
 * @param dx      Spatial step.
 * @param dt      Time step.
 * @param c       Wave speed.
 * @param nt      Number of time steps.
 */
void hala_wave_1d(double *u, double *u_prev, int nx, double dx,
                  double dt, double c, int nt)
{
    if (!u || !u_prev || nx < 3 || nt <= 0) return;

    double r2 = (c * dt / dx) * (c * dt / dx);

    double *u_next = (double *)malloc((size_t)nx * sizeof(double));
    if (!u_next) return;

    for (int t = 0; t < nt; ++t) {
        u_next[0]      = u[0];
        u_next[nx - 1] = u[nx - 1];

        for (int i = 1; i < nx - 1; ++i)
            u_next[i] = 2.0 * u[i] - u_prev[i]
                       + r2 * (u[i + 1] - 2.0 * u[i] + u[i - 1]);

        memcpy(u_prev, u, (size_t)nx * sizeof(double));
        memcpy(u, u_next, (size_t)nx * sizeof(double));
    }

    free(u_next);
}

/* ================================================================== */
/*  4. hala_wave_2d -- 2D wave equation, explicit central difference   */
/* ================================================================== */

/**
 * Solve the 2D wave equation on an nx x ny grid using explicit central
 * differences.  Boundary rows/columns are held fixed.
 *
 * @param u       Current solution (nx * ny, row-major).
 * @param u_prev  Previous time-step solution (nx * ny).
 * @param nx      Grid rows.
 * @param ny      Grid columns.
 * @param dx      Spatial step in x.
 * @param dy      Spatial step in y.
 * @param dt      Time step.
 * @param c       Wave speed.
 * @param nt      Number of time steps.
 */
void hala_wave_2d(double *u, double *u_prev, int nx, int ny,
                  double dx, double dy, double dt, double c, int nt)
{
    if (!u || !u_prev || nx < 3 || ny < 3 || nt <= 0) return;

    double rx2 = (c * dt / dx) * (c * dt / dx);
    double ry2 = (c * dt / dy) * (c * dt / dy);

    size_t grid = (size_t)nx * (size_t)ny;
    double *u_next = (double *)malloc(grid * sizeof(double));
    if (!u_next) return;

    for (int t = 0; t < nt; ++t) {
        memcpy(u_next, u, grid * sizeof(double));

        for (int i = 1; i < nx - 1; ++i) {
            for (int j = 1; j < ny - 1; ++j) {
                int idx = i * ny + j;
                u_next[idx] = 2.0 * u[idx] - u_prev[idx]
                    + rx2 * (u[(i + 1) * ny + j] - 2.0 * u[idx] + u[(i - 1) * ny + j])
                    + ry2 * (u[i * ny + j + 1]   - 2.0 * u[idx] + u[i * ny + j - 1]);
            }
        }

        memcpy(u_prev, u, grid * sizeof(double));
        memcpy(u, u_next, grid * sizeof(double));
    }

    free(u_next);
}

/* ================================================================== */
/*  5. hala_laplace_2d -- Laplace equation, Gauss-Seidel               */
/* ================================================================== */

/**
 * Solve the 2D Laplace equation  d^2u/dx^2 + d^2u/dy^2 = 0  using
 * Gauss-Seidel iteration.  Boundary values in u are held fixed.
 * Iteration stops when the maximum absolute update falls below tol
 * or max_iter iterations are reached.
 *
 * @param u         Solution grid (nx * ny, row-major), boundary preset.
 * @param nx        Grid rows.
 * @param ny        Grid columns.
 * @param dx        Spatial step in x.
 * @param dy        Spatial step in y.
 * @param tol       Convergence tolerance.
 * @param max_iter  Maximum number of iterations.
 */
void hala_laplace_2d(double *u, int nx, int ny, double dx, double dy,
                     double tol, int max_iter)
{
    if (!u || nx < 3 || ny < 3 || max_iter <= 0) return;

    double dx2 = dx * dx;
    double dy2 = dy * dy;
    double denom = 2.0 * (dx2 + dy2);

    for (int iter = 0; iter < max_iter; ++iter) {
        double max_diff = 0.0;

        for (int i = 1; i < nx - 1; ++i) {
            for (int j = 1; j < ny - 1; ++j) {
                int idx = i * ny + j;
                double u_old = u[idx];
                u[idx] = (dy2 * (u[(i + 1) * ny + j] + u[(i - 1) * ny + j])
                        + dx2 * (u[i * ny + j + 1]   + u[i * ny + j - 1]))
                        / denom;

                double diff = fabs(u[idx] - u_old);
                if (diff > max_diff) max_diff = diff;
            }
        }

        if (max_diff < tol) break;
    }
}

/* ================================================================== */
/*  6. hala_poisson_2d -- Poisson equation, Gauss-Seidel               */
/* ================================================================== */

/**
 * Solve the 2D Poisson equation  d^2u/dx^2 + d^2u/dy^2 = f(x,y)
 * using Gauss-Seidel iteration.  Boundary values in u are held fixed.
 *
 * @param u         Solution grid (nx * ny, row-major), boundary preset.
 * @param f         Source term grid (nx * ny, row-major).
 * @param nx        Grid rows.
 * @param ny        Grid columns.
 * @param dx        Spatial step in x.
 * @param dy        Spatial step in y.
 * @param tol       Convergence tolerance.
 * @param max_iter  Maximum number of iterations.
 */
void hala_poisson_2d(double *u, const double *f, int nx, int ny,
                     double dx, double dy, double tol, int max_iter)
{
    if (!u || !f || nx < 3 || ny < 3 || max_iter <= 0) return;

    double dx2 = dx * dx;
    double dy2 = dy * dy;
    double denom = 2.0 * (dx2 + dy2);

    for (int iter = 0; iter < max_iter; ++iter) {
        double max_diff = 0.0;

        for (int i = 1; i < nx - 1; ++i) {
            for (int j = 1; j < ny - 1; ++j) {
                int idx = i * ny + j;
                double u_old = u[idx];
                u[idx] = (dy2 * (u[(i + 1) * ny + j] + u[(i - 1) * ny + j])
                        + dx2 * (u[i * ny + j + 1]   + u[i * ny + j - 1])
                        - dx2 * dy2 * f[idx])
                        / denom;

                double diff = fabs(u[idx] - u_old);
                if (diff > max_diff) max_diff = diff;
            }
        }

        if (max_diff < tol) break;
    }
}

/* ================================================================== */
/*  7. hala_advection_1d -- 1D advection, first-order upwind           */
/* ================================================================== */

/**
 * Solve the 1D advection equation  du/dt + c * du/dx = 0  using the
 * first-order upwind scheme.  Boundary u[0] is held fixed for c > 0;
 * u[nx-1] is held fixed for c < 0.
 *
 * @param u   Solution array (length nx).
 * @param nx  Number of spatial grid points.
 * @param dx  Spatial step.
 * @param dt  Time step.
 * @param c   Advection velocity.
 * @param nt  Number of time steps.
 */
void hala_advection_1d(double *u, int nx, double dx, double dt,
                       double c, int nt)
{
    if (!u || nx < 3 || nt <= 0) return;

    double r = c * dt / dx;

    double *u_new = (double *)malloc((size_t)nx * sizeof(double));
    if (!u_new) return;

    for (int t = 0; t < nt; ++t) {
        u_new[0]      = u[0];
        u_new[nx - 1] = u[nx - 1];

        if (c >= 0.0) {
            /* Upwind: backward difference */
            for (int i = 1; i < nx - 1; ++i)
                u_new[i] = u[i] - r * (u[i] - u[i - 1]);
        } else {
            /* Upwind: forward difference */
            for (int i = 1; i < nx - 1; ++i)
                u_new[i] = u[i] - r * (u[i + 1] - u[i]);
        }

        memcpy(u, u_new, (size_t)nx * sizeof(double));
    }

    free(u_new);
}

/* ================================================================== */
/*  8. hala_burgers_1d -- 1D viscous Burgers equation                  */
/* ================================================================== */

/**
 * Solve the 1D viscous Burgers equation
 *   du/dt + u * du/dx = nu * d^2u/dx^2
 * using an explicit scheme: upwind for the nonlinear convection term,
 * central difference for the viscous diffusion term.
 *
 * Boundary conditions: u[0] and u[nx-1] are held fixed.
 *
 * @param u   Solution array (length nx).
 * @param nx  Number of spatial grid points.
 * @param dx  Spatial step.
 * @param dt  Time step.
 * @param nu  Kinematic viscosity.
 * @param nt  Number of time steps.
 */
void hala_burgers_1d(double *u, int nx, double dx, double dt,
                     double nu, int nt)
{
    if (!u || nx < 3 || nt <= 0) return;

    double r_visc = nu * dt / (dx * dx);

    double *u_new = (double *)malloc((size_t)nx * sizeof(double));
    if (!u_new) return;

    for (int t = 0; t < nt; ++t) {
        u_new[0]      = u[0];
        u_new[nx - 1] = u[nx - 1];

        for (int i = 1; i < nx - 1; ++i) {
            /* Upwind convection based on local velocity sign */
            double conv;
            if (u[i] >= 0.0)
                conv = u[i] * (u[i] - u[i - 1]) / dx;
            else
                conv = u[i] * (u[i + 1] - u[i]) / dx;

            /* Central diffusion */
            double diff = r_visc * (u[i + 1] - 2.0 * u[i] + u[i - 1]);

            u_new[i] = u[i] - dt * conv + diff;
        }

        memcpy(u, u_new, (size_t)nx * sizeof(double));
    }

    free(u_new);
}

/* ================================================================== */
/*  9. hala_diffusion_reaction_1d -- 1D diffusion-reaction             */
/* ================================================================== */

/**
 * Solve the 1D diffusion-reaction equation
 *   du/dt = D * d^2u/dx^2 - k * u
 * using explicit FTCS for diffusion and explicit Euler for the linear
 * reaction (decay) term.
 *
 * Boundary conditions: u[0] and u[nx-1] are held fixed.
 *
 * @param u   Solution array (length nx).
 * @param nx  Number of spatial grid points.
 * @param dx  Spatial step.
 * @param dt  Time step.
 * @param D   Diffusion coefficient.
 * @param k   Reaction (decay) rate constant.
 * @param nt  Number of time steps.
 */
void hala_diffusion_reaction_1d(double *u, int nx, double dx, double dt,
                                double D, double k, int nt)
{
    if (!u || nx < 3 || nt <= 0) return;

    double r = D * dt / (dx * dx);

    double *u_new = (double *)malloc((size_t)nx * sizeof(double));
    if (!u_new) return;

    for (int t = 0; t < nt; ++t) {
        u_new[0]      = u[0];
        u_new[nx - 1] = u[nx - 1];

        for (int i = 1; i < nx - 1; ++i) {
            double diffusion = r * (u[i + 1] - 2.0 * u[i] + u[i - 1]);
            double reaction  = -k * dt * u[i];
            u_new[i] = u[i] + diffusion + reaction;
        }

        memcpy(u, u_new, (size_t)nx * sizeof(double));
    }

    free(u_new);
}

/* ================================================================== */
/*  10. hala_check_cfl -- CFL condition check                          */
/* ================================================================== */

/**
 * Check the Courant-Friedrichs-Lewy (CFL) stability condition for
 * explicit schemes:  |c| * dt / dx <= 1.
 *
 * @param dx  Spatial step.
 * @param dt  Time step.
 * @param c   Characteristic speed (wave speed, advection velocity, etc.).
 * @return    1 if the CFL condition is satisfied (stable), 0 otherwise.
 */
int hala_check_cfl(double dx, double dt, double c)
{
    if (dx <= 0.0 || dt <= 0.0) return 0;
    double cfl = fabs(c) * dt / dx;
    return cfl <= 1.0 ? 1 : 0;
}
