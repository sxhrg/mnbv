/******************************************************************************
 * hala_physics.c - Comprehensive Physics Library
 *
 * Domains: Fluid Dynamics, Quantum Mechanics, Electromagnetism,
 *          Thermodynamics, Optics, Relativity, Classical Mechanics
 *
 * Pure C11, no external dependencies beyond math.h/stdlib.h/string.h
 * Naming convention: hala_phys_<domain>_<function>
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_C_LIGHT    299792458.0
#define HALA_PLANCK     6.62607015e-34
#define HALA_HBAR       1.0545718176461565e-34
#define HALA_KB         1.380649e-23
#define HALA_ECHARGE    1.602176634e-19
#define HALA_G_GRAV     6.67430e-11
#define HALA_EPS0       8.8541878128e-12
#define HALA_MU0        1.25663706212e-6
#define HALA_ME         9.1093837015e-31
#define HALA_MP         1.67262192369e-27
#define HALA_NA         6.02214076e23
#define HALA_RGAS       8.314462618
#define HALA_SIGMA_SB   5.670374419e-8
#define HALA_KE         8.9875517873681764e9
#define HALA_A0         5.29177210903e-11
#define HALA_G_ACC      9.80665
#define HALA_PHYS_MAXGRID 512

static double hala_phys_factorial(int n) {
    double r = 1.0;
    for (int i = 2; i <= n; i++) r *= i;
    return r;
}

/* ============================================================
 *  SECTION 1: CLASSICAL MECHANICS
 * ============================================================ */

void hala_phys_mech_projectile(double v0, double angle_deg, double h0,
                               double g, double dt,
                               double *t_out, double *x_out, double *y_out,
                               double *vx_out, double *vy_out,
                               int *n_out, int max_n) {
    double angle = angle_deg * M_PI / 180.0;
    double vx = v0 * cos(angle), vy = v0 * sin(angle);
    int n = 0; double t = 0.0, x = 0.0, y = h0;
    while (y >= 0.0 && n < max_n) {
        t_out[n] = t; x_out[n] = x; y_out[n] = y;
        vx_out[n] = vx; vy_out[n] = vy; n++;
        t += dt; x += vx * dt;
        y += vy * dt - 0.5 * g * dt * dt; vy -= g * dt;
    }
    *n_out = n;
}

double hala_phys_mech_projectile_range(double v0, double angle_deg,
                                       double h0, double g) {
    double a = angle_deg * M_PI / 180.0;
    double vx = v0 * cos(a), vy = v0 * sin(a);
    double disc = vy * vy + 2.0 * g * h0;
    if (disc < 0.0) return 0.0;
    return vx * (vy + sqrt(disc)) / g;
}

double hala_phys_mech_projectile_max_height(double v0, double angle_deg,
                                            double h0, double g) {
    double vy = v0 * sin(angle_deg * M_PI / 180.0);
    return h0 + vy * vy / (2.0 * g);
}

void hala_phys_mech_pendulum(double length, double theta0, double omega0,
                             double g, double damping, double dt, int nsteps,
                             double *t_out, double *theta_out, double *omega_out) {
    double theta = theta0, omega = omega0;
    for (int i = 0; i <= nsteps; i++) {
        t_out[i] = i * dt; theta_out[i] = theta; omega_out[i] = omega;
        if (i == nsteps) break;
        double k1t = omega;
        double k1o = -(g / length) * sin(theta) - damping * omega;
        double k2t = omega + 0.5 * dt * k1o;
        double k2o = -(g / length) * sin(theta + 0.5 * dt * k1t) - damping * k2t;
        double k3t = omega + 0.5 * dt * k2o;
        double k3o = -(g / length) * sin(theta + 0.5 * dt * k2t) - damping * k3t;
        double k4t = omega + dt * k3o;
        double k4o = -(g / length) * sin(theta + dt * k3t) - damping * k4t;
        theta += dt / 6.0 * (k1t + 2*k2t + 2*k3t + k4t);
        omega += dt / 6.0 * (k1o + 2*k2o + 2*k3o + k4o);
    }
}

double hala_phys_mech_pendulum_period(double length, double g) {
    return 2.0 * M_PI * sqrt(length / g);
}

void hala_phys_mech_spring_mass(double k, double m, double x0, double v0,
                                double damping, double dt, int nsteps,
                                double *t_out, double *x_out,
                                double *v_out, double *a_out) {
    double x = x0, v = v0;
    for (int i = 0; i <= nsteps; i++) {
        double acc = (-k * x - damping * v) / m;
        t_out[i] = i * dt; x_out[i] = x; v_out[i] = v; a_out[i] = acc;
        if (i == nsteps) break;
        double k1v = (-k*x - damping*v) / m, k1x = v;
        double k2v = (-k*(x+0.5*dt*k1x) - damping*(v+0.5*dt*k1v)) / m;
        double k2x = v + 0.5*dt*k1v;
        double k3v = (-k*(x+0.5*dt*k2x) - damping*(v+0.5*dt*k2v)) / m;
        double k3x = v + 0.5*dt*k2v;
        double k4v = (-k*(x+dt*k3x) - damping*(v+dt*k3v)) / m;
        double k4x = v + dt*k3v;
        x += dt/6.0 * (k1x + 2*k2x + 2*k3x + k4x);
        v += dt/6.0 * (k1v + 2*k2v + 2*k3v + k4v);
    }
}

double hala_phys_mech_spring_freq(double k, double m) { return sqrt(k / m); }
double hala_phys_mech_spring_period(double k, double m) { return 2.0*M_PI/sqrt(k/m); }

typedef struct {
    double mass, inertia, x, y, angle, vx, vy, omega;
} HalaRigidBody2D;

void hala_phys_mech_rb2d_init(HalaRigidBody2D *b, double mass, double inertia,
                              double x, double y, double angle) {
    b->mass = mass; b->inertia = inertia;
    b->x = x; b->y = y; b->angle = angle;
    b->vx = 0; b->vy = 0; b->omega = 0;
}

void hala_phys_mech_rb2d_step(HalaRigidBody2D *b, double fx, double fy,
                              double torque, double dt) {
    b->vx += (fx / b->mass) * dt; b->vy += (fy / b->mass) * dt;
    b->x += b->vx * dt; b->y += b->vy * dt;
    b->omega += (torque / b->inertia) * dt; b->angle += b->omega * dt;
}

double hala_phys_mech_rb2d_ke(const HalaRigidBody2D *b) {
    return 0.5*b->mass*(b->vx*b->vx + b->vy*b->vy) + 0.5*b->inertia*b->omega*b->omega;
}

void hala_phys_mech_nbody(double *pos, double *vel, const double *mass,
                          int n, int dim, int nsteps, double dt, double G) {
    double *acc = (double *)calloc(n * dim, sizeof(double));
    if (!acc) return;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            if (i == j) continue;
            double r2 = 0;
            for (int d = 0; d < dim; d++) { double dd = pos[j*dim+d]-pos[i*dim+d]; r2 += dd*dd; }
            r2 += 1e-10; double r = sqrt(r2); double f = G*mass[j]/(r2*r);
            for (int d = 0; d < dim; d++) acc[i*dim+d] += f*(pos[j*dim+d]-pos[i*dim+d]);
        }
    for (int s = 0; s < nsteps; s++) {
        for (int i = 0; i < n*dim; i++) { vel[i] += 0.5*acc[i]*dt; pos[i] += vel[i]*dt; }
        memset(acc, 0, n*dim*sizeof(double));
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                if (i == j) continue;
                double r2 = 0;
                for (int d = 0; d < dim; d++) { double dd = pos[j*dim+d]-pos[i*dim+d]; r2 += dd*dd; }
                r2 += 1e-10; double r = sqrt(r2); double f = G*mass[j]/(r2*r);
                for (int d = 0; d < dim; d++) acc[i*dim+d] += f*(pos[j*dim+d]-pos[i*dim+d]);
            }
        for (int i = 0; i < n*dim; i++) vel[i] += 0.5*acc[i]*dt;
    }
    free(acc);
}
/* ============================================================
 *  SECTION 2: ELECTROMAGNETISM
 * ============================================================ */

double hala_phys_em_coulomb_force(double q1, double q2, double r) {
    if (r < 1e-30) return 1e30;
    return HALA_KE * q1 * q2 / (r * r);
}

void hala_phys_em_coulomb_vec(double q1, double q2,
                              const double *r1, const double *r2, double *F) {
    double rv[3], dist2 = 0;
    for (int i = 0; i < 3; i++) { rv[i] = r1[i]-r2[i]; dist2 += rv[i]*rv[i]; }
    if (dist2 < 1e-60) { F[0]=F[1]=F[2]=0; return; }
    double dist = sqrt(dist2), mag = HALA_KE*q1*q2/(dist2*dist);
    for (int i = 0; i < 3; i++) F[i] = mag * rv[i];
}

void hala_phys_em_efield_point(double q, const double *src,
                               const double *pt, double *E) {
    double rv[3], dist2 = 0;
    for (int i = 0; i < 3; i++) { rv[i] = pt[i]-src[i]; dist2 += rv[i]*rv[i]; }
    if (dist2 < 1e-60) { E[0]=E[1]=E[2]=0; return; }
    double dist = sqrt(dist2), mag = HALA_KE*q/(dist2*dist);
    for (int i = 0; i < 3; i++) E[i] = mag * rv[i];
}

void hala_phys_em_efield_super(const double *charges, const double *positions,
                               int n, const double *pt, double *E) {
    E[0]=E[1]=E[2]=0; double Ei[3];
    for (int i = 0; i < n; i++) {
        hala_phys_em_efield_point(charges[i], &positions[i*3], pt, Ei);
        E[0]+=Ei[0]; E[1]+=Ei[1]; E[2]+=Ei[2];
    }
}

double hala_phys_em_potential(double q, const double *src, const double *pt) {
    double d2 = 0;
    for (int i = 0; i < 3; i++) { double d = pt[i]-src[i]; d2 += d*d; }
    if (d2 < 1e-60) return 1e30;
    return HALA_KE * q / sqrt(d2);
}

double hala_phys_em_bfield_loop(double I, double R, double z) {
    return HALA_MU0 * I * R * R / (2.0 * pow(R*R + z*z, 1.5));
}

void hala_phys_em_lorentz(double q, const double *v,
                          const double *E, const double *B, double *F) {
    double vxB[3];
    vxB[0] = v[1]*B[2]-v[2]*B[1];
    vxB[1] = v[2]*B[0]-v[0]*B[2];
    vxB[2] = v[0]*B[1]-v[1]*B[0];
    for (int i = 0; i < 3; i++) F[i] = q*(E[i]+vxB[i]);
}

void hala_phys_em_boris(double q, double m,
                        const double *r0, const double *v0,
                        const double *E_uni, const double *B_uni,
                        double dt, int nsteps,
                        double *r_out, double *v_out) {
    double r[3], v[3];
    for (int i = 0; i < 3; i++) { r[i]=r0[i]; v[i]=v0[i]; r_out[i]=r[i]; v_out[i]=v[i]; }
    for (int step = 0; step < nsteps; step++) {
        double qdt2m = q*dt/(2.0*m);
        double vm[3], tv[3], sv[3], vp[3], vpl[3];
        for (int i = 0; i < 3; i++) { vm[i] = v[i]+qdt2m*E_uni[i]; tv[i] = qdt2m*B_uni[i]; }
        double td = tv[0]*tv[0]+tv[1]*tv[1]+tv[2]*tv[2];
        for (int i = 0; i < 3; i++) sv[i] = 2.0*tv[i]/(1.0+td);
        vp[0]=vm[0]+(vm[1]*tv[2]-vm[2]*tv[1]);
        vp[1]=vm[1]+(vm[2]*tv[0]-vm[0]*tv[2]);
        vp[2]=vm[2]+(vm[0]*tv[1]-vm[1]*tv[0]);
        vpl[0]=vm[0]+(vp[1]*sv[2]-vp[2]*sv[1]);
        vpl[1]=vm[1]+(vp[2]*sv[0]-vp[0]*sv[2]);
        vpl[2]=vm[2]+(vp[0]*sv[1]-vp[1]*sv[0]);
        for (int i = 0; i < 3; i++) { v[i]=vpl[i]+qdt2m*E_uni[i]; r[i]+=v[i]*dt; }
        int idx = (step+1)*3;
        for (int i = 0; i < 3; i++) { r_out[idx+i]=r[i]; v_out[idx+i]=v[i]; }
    }
}

void hala_phys_em_fdtd_1d(int nc, int ns, int src_pos, double pw,
                           const double *eps_r, const double *mu_r,
                           double *Ez_out, double *Hy_out) {
    double *Ez = (double*)calloc(nc, sizeof(double));
    double *Hy = (double*)calloc(nc, sizeof(double));
    if (!Ez || !Hy) { free(Ez); free(Hy); return; }
    for (int step = 0; step < ns; step++) {
        for (int k = 0; k < nc-1; k++)
            Hy[k] += (mu_r ? 1.0/mu_r[k] : 1.0) * (Ez[k+1]-Ez[k]);
        for (int k = 1; k < nc; k++)
            Ez[k] += (eps_r ? 1.0/eps_r[k] : 1.0) * (Hy[k]-Hy[k-1]);
        double tn = (step - 3.0*pw) / pw;
        Ez[src_pos] += exp(-0.5*tn*tn);
        Ez[0] = 0.0; Ez[nc-1] = 0.0;
        memcpy(&Ez_out[step*nc], Ez, nc*sizeof(double));
        memcpy(&Hy_out[step*nc], Hy, nc*sizeof(double));
    }
    free(Ez); free(Hy);
}
/* ============================================================
 *  SECTION 3: FLUID DYNAMICS
 * ============================================================ */

double hala_phys_fluid_reynolds(double rho, double v, double L, double mu) {
    return rho * v * L / mu;
}

double hala_phys_fluid_bernoulli_p(double p1, double rho, double v1, double v2,
                                   double h1, double h2) {
    return p1 + 0.5*rho*(v1*v1 - v2*v2) + rho*HALA_G_ACC*(h1 - h2);
}

double hala_phys_fluid_drag(double Cd, double rho, double v, double A) {
    return 0.5 * Cd * rho * v * v * A;
}

double hala_phys_fluid_stokes_drag(double mu, double R, double v) {
    return 6.0 * M_PI * mu * R * v;
}

double hala_phys_fluid_terminal_vel(double m, double g, double Cd,
                                    double rho, double A) {
    return sqrt(2.0 * m * g / (Cd * rho * A));
}

double hala_phys_fluid_poiseuille_flow(double dp, double R, double mu, double L) {
    return M_PI * dp * R*R*R*R / (8.0 * mu * L);
}

double hala_phys_fluid_mach(double v, double c) { return v / c; }

double hala_phys_fluid_froude(double v, double g, double L) {
    return v / sqrt(g * L);
}

void hala_phys_fluid_lbm_2d(int nx, int ny, int nsteps, double omega,
                             double *rho_out, double *ux_out, double *uy_out) {
    int Q = 9;
    int ex[9] = {0, 1, 0, -1, 0, 1, -1, -1, 1};
    int ey[9] = {0, 0, 1, 0, -1, 1, 1, -1, -1};
    double w[9] = {4.0/9, 1.0/9, 1.0/9, 1.0/9, 1.0/9,
                   1.0/36, 1.0/36, 1.0/36, 1.0/36};
    int N = nx * ny;
    double *f  = (double*)calloc(N * Q, sizeof(double));
    double *ft = (double*)calloc(N * Q, sizeof(double));
    double *rho = (double*)calloc(N, sizeof(double));
    double *ux  = (double*)calloc(N, sizeof(double));
    double *uy  = (double*)calloc(N, sizeof(double));
    if (!f || !ft || !rho || !ux || !uy) {
        free(f); free(ft); free(rho); free(ux); free(uy); return;
    }
    for (int i = 0; i < N; i++) {
        rho[i] = 1.0;
        for (int q = 0; q < Q; q++) f[i*Q+q] = w[q];
    }
    for (int step = 0; step < nsteps; step++) {
        for (int i = 0; i < N; i++) {
            rho[i] = 0; ux[i] = 0; uy[i] = 0;
            for (int q = 0; q < Q; q++) {
                rho[i] += f[i*Q+q];
                ux[i] += f[i*Q+q]*ex[q];
                uy[i] += f[i*Q+q]*ey[q];
            }
            if (rho[i] > 1e-10) { ux[i] /= rho[i]; uy[i] /= rho[i]; }
        }
        for (int idx = 0; idx < N; idx++) {
            double r = rho[idx], u = ux[idx], v = uy[idx];
            double usq = u*u + v*v;
            for (int q = 0; q < Q; q++) {
                double eu = ex[q]*u + ey[q]*v;
                double feq = w[q]*r*(1.0 + 3.0*eu + 4.5*eu*eu - 1.5*usq);
                ft[idx*Q+q] = f[idx*Q+q] - omega*(f[idx*Q+q] - feq);
            }
        }
        for (int y = 0; y < ny; y++)
            for (int x = 0; x < nx; x++)
                for (int q = 0; q < Q; q++) {
                    int xn = (x + ex[q] + nx) % nx;
                    int yn = (y + ey[q] + ny) % ny;
                    f[(yn*nx+xn)*Q+q] = ft[(y*nx+x)*Q+q];
                }
    }
    memcpy(rho_out, rho, N*sizeof(double));
    memcpy(ux_out, ux, N*sizeof(double));
    memcpy(uy_out, uy, N*sizeof(double));
    free(f); free(ft); free(rho); free(ux); free(uy);
}

void hala_phys_fluid_shallow_water_1d(double *h, double *u, int n,
                                      double dx, double dt, double g,
                                      int nsteps) {
    double *h_new = (double*)malloc(n * sizeof(double));
    double *u_new = (double*)malloc(n * sizeof(double));
    if (!h_new || !u_new) { free(h_new); free(u_new); return; }
    for (int s = 0; s < nsteps; s++) {
        for (int i = 1; i < n-1; i++) {
            h_new[i] = h[i] - dt/(2*dx)*(h[i+1]*u[i+1] - h[i-1]*u[i-1]);
            u_new[i] = u[i] - dt/(2*dx)*(0.5*(u[i+1]*u[i+1]-u[i-1]*u[i-1])
                       + g*(h[i+1]-h[i-1]));
        }
        h_new[0] = h[0]; h_new[n-1] = h[n-1];
        u_new[0] = u[0]; u_new[n-1] = u[n-1];
        memcpy(h, h_new, n*sizeof(double));
        memcpy(u, u_new, n*sizeof(double));
    }
    free(h_new); free(u_new);
}
/* ============================================================
 *  SECTION 4: THERMODYNAMICS
 * ============================================================ */

double hala_phys_thermo_ideal_gas_p(double n, double T, double V) {
    return n * HALA_RGAS * T / V;
}

double hala_phys_thermo_ideal_gas_v(double n, double T, double P) {
    return n * HALA_RGAS * T / P;
}

double hala_phys_thermo_ideal_gas_t(double P, double V, double n) {
    return P * V / (n * HALA_RGAS);
}

double hala_phys_thermo_vdw_pressure(double n, double V, double T,
                                     double a, double b) {
    double Vm = V / n;
    return HALA_RGAS * T / (Vm - b) - a / (Vm * Vm);
}

double hala_phys_thermo_entropy_ideal(double n, double Cv, double T1, double T2,
                                      double V1, double V2) {
    return n * (Cv * log(T2/T1) + HALA_RGAS * log(V2/V1));
}

double hala_phys_thermo_carnot_eff(double Th, double Tc) {
    return 1.0 - Tc / Th;
}

double hala_phys_thermo_stefan_boltzmann(double T, double A, double emissivity) {
    return emissivity * HALA_SIGMA_SB * A * T * T * T * T;
}

double hala_phys_thermo_planck_spectral(double freq, double T) {
    double x = HALA_PLANCK * freq / (HALA_KB * T);
    if (x > 500.0) return 0.0;
    return (2.0 * HALA_PLANCK * freq * freq * freq) /
           (HALA_C_LIGHT * HALA_C_LIGHT * (exp(x) - 1.0));
}

double hala_phys_thermo_wien_peak(double T) {
    return 2.898e-3 / T;
}

double hala_phys_thermo_heat_conduction(double k, double A, double dT, double L) {
    return k * A * dT / L;
}

void hala_phys_thermo_heat_eq_1d(double *T, int n, double alpha,
                                 double dx, double dt, int nsteps) {
    double *Tn = (double*)malloc(n * sizeof(double));
    if (!Tn) return;
    double r = alpha * dt / (dx * dx);
    for (int s = 0; s < nsteps; s++) {
        Tn[0] = T[0]; Tn[n-1] = T[n-1];
        for (int i = 1; i < n-1; i++)
            Tn[i] = T[i] + r * (T[i+1] - 2*T[i] + T[i-1]);
        memcpy(T, Tn, n * sizeof(double));
    }
    free(Tn);
}

double hala_phys_thermo_maxwell_speed_dist(double v, double m, double T) {
    double a = m / (2.0 * HALA_KB * T);
    return 4.0 * M_PI * pow(a / M_PI, 1.5) * v * v * exp(-a * v * v);
}

double hala_phys_thermo_rms_speed(double m, double T) {
    return sqrt(3.0 * HALA_KB * T / m);
}

double hala_phys_thermo_mean_free_path(double n_density, double sigma) {
    return 1.0 / (sqrt(2.0) * n_density * sigma);
}
/* ============================================================
 *  SECTION 5: QUANTUM MECHANICS
 * ============================================================ */

double hala_phys_qm_energy_photon(double freq) {
    return HALA_PLANCK * freq;
}

double hala_phys_qm_wavelength_photon(double freq) {
    return HALA_C_LIGHT / freq;
}

double hala_phys_qm_de_broglie(double p) {
    if (fabs(p) < 1e-60) return 1e30;
    return HALA_PLANCK / p;
}

double hala_phys_qm_hydrogen_energy(int n) {
    return -13.6 * HALA_ECHARGE / (n * n);
}

double hala_phys_qm_hydrogen_radius(int n) {
    return HALA_A0 * n * n;
}

double hala_phys_qm_tunnel_prob(double m, double V, double E, double d) {
    if (V <= E) return 1.0;
    double kappa = sqrt(2.0 * m * (V - E)) / HALA_HBAR;
    return exp(-2.0 * kappa * d);
}

double hala_phys_qm_heisenberg_dx(double dp) {
    return HALA_HBAR / (2.0 * dp);
}

double hala_phys_qm_heisenberg_dt(double dE) {
    return HALA_HBAR / (2.0 * dE);
}

double hala_phys_qm_particle_box_energy(int n, double L, double m) {
    return (n * n * M_PI * M_PI * HALA_HBAR * HALA_HBAR) / (2.0 * m * L * L);
}

void hala_phys_qm_particle_box_wf(int n_state, double L, int npts,
                                   double *x_out, double *psi_out) {
    double dx = L / (npts - 1);
    double norm = sqrt(2.0 / L);
    for (int i = 0; i < npts; i++) {
        x_out[i] = i * dx;
        psi_out[i] = norm * sin(n_state * M_PI * x_out[i] / L);
    }
}

double hala_phys_qm_harmonic_energy(double omega, int n) {
    return HALA_HBAR * omega * (n + 0.5);
}

void hala_phys_qm_harmonic_wf(int n, double m, double omega, int npts,
                               double xmin, double xmax,
                               double *x_out, double *psi_out) {
    double alpha = m * omega / HALA_HBAR;
    double dx = (xmax - xmin) / (npts - 1);
    for (int i = 0; i < npts; i++) {
        double x = xmin + i * dx;
        x_out[i] = x;
        double xi = sqrt(alpha) * x;
        /* Hermite polynomial via recurrence */
        double H0 = 1.0, H1 = 2.0 * xi, Hn = H0;
        if (n == 1) Hn = H1;
        for (int k = 2; k <= n; k++) {
            double Hk = 2.0*xi*H1 - 2.0*(k-1)*H0;
            H0 = H1; H1 = Hk; Hn = Hk;
        }
        double norm = pow(alpha/M_PI, 0.25) / sqrt(pow(2.0, n) * hala_phys_factorial(n));
        psi_out[i] = norm * Hn * exp(-0.5 * alpha * x * x);
    }
}

void hala_phys_qm_schrodinger_1d(double *psi_re, double *psi_im,
                                  const double *V, int n, double dx,
                                  double dt, double m, int nsteps) {
    double c = HALA_HBAR * dt / (2.0 * m * dx * dx);
    double *pr = (double*)malloc(n * sizeof(double));
    double *pi = (double*)malloc(n * sizeof(double));
    if (!pr || !pi) { free(pr); free(pi); return; }
    for (int s = 0; s < nsteps; s++) {
        memcpy(pr, psi_re, n*sizeof(double));
        memcpy(pi, psi_im, n*sizeof(double));
        for (int i = 1; i < n-1; i++) {
            double lap_re = pr[i+1] - 2*pr[i] + pr[i-1];
            double lap_im = pi[i+1] - 2*pi[i] + pi[i-1];
            psi_re[i] = pr[i] + c*lap_im + (dt/HALA_HBAR)*V[i]*pi[i];
            psi_im[i] = pi[i] - c*lap_re - (dt/HALA_HBAR)*V[i]*pr[i];
        }
    }
    free(pr); free(pi);
}

double hala_phys_qm_expectation_x(const double *psi_re, const double *psi_im,
                                   int n, double dx) {
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double prob = psi_re[i]*psi_re[i] + psi_im[i]*psi_im[i];
        sum += i * dx * prob;
    }
    return sum * dx;
}

double hala_phys_qm_norm(const double *psi_re, const double *psi_im,
                          int n, double dx) {
    double sum = 0;
    for (int i = 0; i < n; i++)
        sum += psi_re[i]*psi_re[i] + psi_im[i]*psi_im[i];
    return sum * dx;
}
/* ============================================================
 *  SECTION 6: OPTICS
 * ============================================================ */

double hala_phys_optics_snell(double n1, double theta1, double n2) {
    double st = n1 * sin(theta1 * M_PI / 180.0) / n2;
    if (fabs(st) > 1.0) return -1.0; /* total internal reflection */
    return asin(st) * 180.0 / M_PI;
}

double hala_phys_optics_brewster(double n1, double n2) {
    return atan(n2 / n1) * 180.0 / M_PI;
}

double hala_phys_optics_critical_angle(double n1, double n2) {
    if (n2 >= n1) return -1.0;
    return asin(n2 / n1) * 180.0 / M_PI;
}

double hala_phys_optics_fresnel_rs(double n1, double n2, double theta_deg) {
    double t = theta_deg * M_PI / 180.0;
    double ct = cos(t);
    double st2 = (n1/n2) * sin(t);
    if (fabs(st2) > 1.0) return 1.0;
    double ct2 = sqrt(1.0 - st2*st2);
    double rs = (n1*ct - n2*ct2) / (n1*ct + n2*ct2);
    return rs * rs;
}

double hala_phys_optics_fresnel_rp(double n1, double n2, double theta_deg) {
    double t = theta_deg * M_PI / 180.0;
    double ct = cos(t);
    double st2 = (n1/n2) * sin(t);
    if (fabs(st2) > 1.0) return 1.0;
    double ct2 = sqrt(1.0 - st2*st2);
    double rp = (n2*ct - n1*ct2) / (n2*ct + n1*ct2);
    return rp * rp;
}

double hala_phys_optics_thin_lens(double f, double do_) {
    if (fabs(1.0/f - 1.0/do_) < 1e-30) return 1e30;
    return 1.0 / (1.0/f - 1.0/do_);
}

double hala_phys_optics_magnification(double di, double do_) {
    if (fabs(do_) < 1e-30) return 1e30;
    return -di / do_;
}

double hala_phys_optics_lensmaker(double n, double R1, double R2) {
    return (n - 1.0) * (1.0/R1 - 1.0/R2);
}

void hala_phys_optics_diffraction_single(double wavelength, double slit_width,
                                          int npts, double theta_max,
                                          double *theta_out, double *I_out) {
    double dtheta = 2.0 * theta_max / (npts - 1);
    for (int i = 0; i < npts; i++) {
        double theta = -theta_max + i * dtheta;
        theta_out[i] = theta;
        double beta = M_PI * slit_width * sin(theta * M_PI / 180.0) / wavelength;
        if (fabs(beta) < 1e-12)
            I_out[i] = 1.0;
        else
            I_out[i] = pow(sin(beta) / beta, 2.0);
    }
}

void hala_phys_optics_diffraction_double(double wavelength, double slit_width,
                                          double slit_sep, int npts,
                                          double theta_max,
                                          double *theta_out, double *I_out) {
    double dtheta = 2.0 * theta_max / (npts - 1);
    for (int i = 0; i < npts; i++) {
        double theta = -theta_max + i * dtheta;
        theta_out[i] = theta;
        double st = sin(theta * M_PI / 180.0);
        double beta = M_PI * slit_width * st / wavelength;
        double delta = M_PI * slit_sep * st / wavelength;
        double env = (fabs(beta) < 1e-12) ? 1.0 : sin(beta)/beta;
        I_out[i] = env * env * cos(delta) * cos(delta);
    }
}

void hala_phys_optics_grating(double wavelength, double d, int N_slits,
                               int npts, double theta_max,
                               double *theta_out, double *I_out) {
    double dtheta = 2.0 * theta_max / (npts - 1);
    for (int i = 0; i < npts; i++) {
        double theta = -theta_max + i * dtheta;
        theta_out[i] = theta;
        double phi = M_PI * d * sin(theta * M_PI / 180.0) / wavelength;
        double sp = sin(phi);
        if (fabs(sp) < 1e-12)
            I_out[i] = (double)(N_slits * N_slits);
        else {
            double sNp = sin(N_slits * phi);
            I_out[i] = (sNp * sNp) / (sp * sp);
        }
    }
}

double hala_phys_optics_rayleigh_limit(double wavelength, double D) {
    return 1.22 * wavelength / D;
}
/* ============================================================
 *  SECTION 7: SPECIAL & GENERAL RELATIVITY
 * ============================================================ */

double hala_phys_rel_lorentz_factor(double v) {
    double b = v / HALA_C_LIGHT;
    if (b*b >= 1.0) return 1e30;
    return 1.0 / sqrt(1.0 - b*b);
}

double hala_phys_rel_time_dilation(double dt_proper, double v) {
    return dt_proper * hala_phys_rel_lorentz_factor(v);
}

double hala_phys_rel_length_contraction(double L_proper, double v) {
    double g = hala_phys_rel_lorentz_factor(v);
    if (g < 1e-30) return 0;
    return L_proper / g;
}

double hala_phys_rel_mass_energy(double m) {
    return m * HALA_C_LIGHT * HALA_C_LIGHT;
}

double hala_phys_rel_kinetic_energy(double m, double v) {
    double g = hala_phys_rel_lorentz_factor(v);
    return (g - 1.0) * m * HALA_C_LIGHT * HALA_C_LIGHT;
}

double hala_phys_rel_momentum(double m, double v) {
    return hala_phys_rel_lorentz_factor(v) * m * v;
}

double hala_phys_rel_total_energy(double m, double v) {
    return hala_phys_rel_lorentz_factor(v) * m * HALA_C_LIGHT * HALA_C_LIGHT;
}

double hala_phys_rel_velocity_add(double u, double v) {
    double c2 = HALA_C_LIGHT * HALA_C_LIGHT;
    return (u + v) / (1.0 + u*v/c2);
}

double hala_phys_rel_doppler(double f0, double v) {
    double b = v / HALA_C_LIGHT;
    if (fabs(b) >= 1.0) return 0;
    return f0 * sqrt((1.0 + b) / (1.0 - b));
}

void hala_phys_rel_lorentz_transform(double x, double t, double v,
                                     double *x_prime, double *t_prime) {
    double g = hala_phys_rel_lorentz_factor(v);
    *x_prime = g * (x - v * t);
    *t_prime = g * (t - v * x / (HALA_C_LIGHT * HALA_C_LIGHT));
}

void hala_phys_rel_four_momentum(double m, const double *v3, double *p4) {
    double v2 = v3[0]*v3[0] + v3[1]*v3[1] + v3[2]*v3[2];
    double vmag = sqrt(v2);
    double g = hala_phys_rel_lorentz_factor(vmag);
    p4[0] = g * m * HALA_C_LIGHT;
    for (int i = 0; i < 3; i++) p4[i+1] = g * m * v3[i];
}

double hala_phys_rel_schwarzschild_radius(double M) {
    return 2.0 * HALA_G_GRAV * M / (HALA_C_LIGHT * HALA_C_LIGHT);
}

double hala_phys_rel_gravitational_redshift(double f0, double M, double r) {
    double rs = hala_phys_rel_schwarzschild_radius(M);
    if (r <= rs) return 0;
    return f0 * sqrt(1.0 - rs / r);
}

double hala_phys_rel_grav_time_dilation(double dt_inf, double M, double r) {
    double rs = hala_phys_rel_schwarzschild_radius(M);
    if (r <= rs) return 1e30;
    return dt_inf * sqrt(1.0 - rs / r);
}

void hala_phys_rel_geodesic_schwarzschild(double M, double r0, double phi0,
                                          double dr0, double dphi0,
                                          double dtau, int nsteps,
                                          double *r_out, double *phi_out) {
    double rs = 2.0 * HALA_G_GRAV * M / (HALA_C_LIGHT * HALA_C_LIGHT);
    double r = r0, phi = phi0, dr = dr0, dphi = dphi0;
    for (int i = 0; i <= nsteps; i++) {
        r_out[i] = r; phi_out[i] = phi;
        if (i == nsteps) break;
        if (r <= rs * 1.01) break;
        double L = r * r * dphi;
        double ddr = -0.5*rs/(r*(r-rs)) * dr*dr + (r-rs)*(L*L)/(r*r*r*r)
                     - 0.5*rs*HALA_C_LIGHT*HALA_C_LIGHT/(r*(r-rs));
        dr += ddr * dtau;
        r += dr * dtau;
        if (r > rs * 1.01) dphi = L / (r * r);
        phi += dphi * dtau;
    }
}

/* end of hala_physics.c */
