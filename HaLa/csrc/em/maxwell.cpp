// HaLa 电磁场模块 - Maxwell方程组求解器
// 文档编号：HaLa-PLAN-18
// 目标：实现Maxwell方程组的数值求解

#include "../include/hala.h"
#include "../include/hala_linalg_foundation.h"
#include "../include/hala_complex.h"
#include <math.h>
#include <string.h>

// Maxwell方程组求解器上下文
typedef struct {
    int nx, ny, nz;           // 网格尺寸
    double dx, dy, dz;        // 网格间距
    double dt;                // 时间步长
    double *Ex, *Ey, *Ez;     // 电场分量
    double *Hx, *Hy, *Hz;     // 磁场分量
    double *eps;              // 介电常数
    double *mu;               // 磁导率
    double *sigma;            // 电导率
    int use_pml;              // 是否使用PML边界
    int pml_layers;           // PML层数
} MaxwellSolver;

// 创建Maxwell求解器
MaxwellSolver* hala_maxwell_create(int nx, int ny, int nz,
                                   double dx, double dy, double dz) {
    MaxwellSolver *solver = (MaxwellSolver*)malloc(sizeof(MaxwellSolver));
    if (!solver) return NULL;

    solver->nx = nx;
    solver->ny = ny;
    solver->nz = nz;
    solver->dx = dx;
    solver->dy = dy;
    solver->dz = dz;

    // CFL条件计算时间步长
    double c = 299792458.0;  // 光速
    double ds_min = dx < dy ? (dx < dz ? dx : dz) : (dy < dz ? dy : dz);
    solver->dt = 0.5 * ds_min / (c * sqrt(3.0));

    int size = nx * ny * nz;
    solver->Ex = (double*)calloc(size, sizeof(double));
    solver->Ey = (double*)calloc(size, sizeof(double));
    solver->Ez = (double*)calloc(size, sizeof(double));
    solver->Hx = (double*)calloc(size, sizeof(double));
    solver->Hy = (double*)calloc(size, sizeof(double));
    solver->Hz = (double*)calloc(size, sizeof(double));
    solver->eps = (double*)malloc(size * sizeof(double));
    solver->mu = (double*)malloc(size * sizeof(double));
    solver->sigma = (double*)calloc(size, sizeof(double));

    // 初始化为真空
    double eps0 = 8.854187817e-12;
    double mu0 = 1.256637061e-6;
    for (int i = 0; i < size; i++) {
        solver->eps[i] = eps0;
        solver->mu[i] = mu0;
    }

    solver->use_pml = 0;
    solver->pml_layers = 10;

    return solver;
}

// 销毁求解器
void hala_maxwell_destroy(MaxwellSolver *solver) {
    if (!solver) return;
    free(solver->Ex);
    free(solver->Ey);
    free(solver->Ez);
    free(solver->Hx);
    free(solver->Hy);
    free(solver->Hz);
    free(solver->eps);
    free(solver->mu);
    free(solver->sigma);
    free(solver);
}

// 设置材料属性
void hala_maxwell_set_material(MaxwellSolver *solver, int i, int j, int k,
                                double epsilon_r, double mu_r, double conductivity) {
    int idx = i + solver->nx * (j + solver->ny * k);
    double eps0 = 8.854187817e-12;
    double mu0 = 1.256637061e-6;
    solver->eps[idx] = epsilon_r * eps0;
    solver->mu[idx] = mu_r * mu0;
    solver->sigma[idx] = conductivity;
}

// FDTD更新电场
static void update_E_field(MaxwellSolver *s) {
    int nx = s->nx, ny = s->ny, nz = s->nz;
    double dtdx = s->dt / s->dx;
    double dtdy = s->dt / s->dy;
    double dtdz = s->dt / s->dz;

    for (int k = 1; k < nz-1; k++) {
        for (int j = 1; j < ny-1; j++) {
            for (int i = 1; i < nx-1; i++) {
                int idx = i + nx * (j + ny * k);
                int idx_jp = i + nx * ((j+1) + ny * k);
                int idx_kp = i + nx * (j + ny * (k+1));
                int idx_ip = (i+1) + nx * (j + ny * k);

                double coef = s->dt / s->eps[idx];

                // Ex = Ex + dt/eps * (dHz/dy - dHy/dz - sigma*Ex)
                s->Ex[idx] += coef * (
                    (s->Hz[idx_jp] - s->Hz[idx]) / s->dy -
                    (s->Hy[idx_kp] - s->Hy[idx]) / s->dz -
                    s->sigma[idx] * s->Ex[idx]
                );

                // Ey = Ey + dt/eps * (dHx/dz - dHz/dx - sigma*Ey)
                s->Ey[idx] += coef * (
                    (s->Hx[idx_kp] - s->Hx[idx]) / s->dz -
                    (s->Hz[idx_ip] - s->Hz[idx]) / s->dx -
                    s->sigma[idx] * s->Ey[idx]
                );

                // Ez = Ez + dt/eps * (dHy/dx - dHx/dy - sigma*Ez)
                s->Ez[idx] += coef * (
                    (s->Hy[idx_ip] - s->Hy[idx]) / s->dx -
                    (s->Hx[idx_jp] - s->Hx[idx]) / s->dy -
                    s->sigma[idx] * s->Ez[idx]
                );
            }
        }
    }
}

// FDTD更新磁场
static void update_H_field(MaxwellSolver *s) {
    int nx = s->nx, ny = s->ny, nz = s->nz;

    for (int k = 0; k < nz-1; k++) {
        for (int j = 0; j < ny-1; j++) {
            for (int i = 0; i < nx-1; i++) {
                int idx = i + nx * (j + ny * k);
                int idx_jm = i + nx * ((j-1) + ny * k);
                int idx_km = i + nx * (j + ny * (k-1));
                int idx_im = (i-1) + nx * (j + ny * k);

                double coef = s->dt / s->mu[idx];

                // Hx = Hx - dt/mu * (dEz/dy - dEy/dz)
                if (j > 0 && k > 0) {
                    s->Hx[idx] -= coef * (
                        (s->Ez[idx] - s->Ez[idx_jm]) / s->dy -
                        (s->Ey[idx] - s->Ey[idx_km]) / s->dz
                    );
                }

                // Hy = Hy - dt/mu * (dEx/dz - dEz/dx)
                if (i > 0 && k > 0) {
                    s->Hy[idx] -= coef * (
                        (s->Ex[idx] - s->Ex[idx_km]) / s->dz -
                        (s->Ez[idx] - s->Ez[idx_im]) / s->dx
                    );
                }

                // Hz = Hz - dt/mu * (dEy/dx - dEx/dy)
                if (i > 0 && j > 0) {
                    s->Hz[idx] -= coef * (
                        (s->Ey[idx] - s->Ey[idx_im]) / s->dx -
                        (s->Ex[idx] - s->Ex[idx_jm]) / s->dy
                    );
                }
            }
        }
    }
}

// 执行一步FDTD迭代
void hala_maxwell_step_fdtd(MaxwellSolver *solver) {
    update_E_field(solver);
    update_H_field(solver);
}

// 添加点源激励
void hala_maxwell_add_source(MaxwellSolver *solver, int i, int j, int k,
                              double Ex, double Ey, double Ez) {
    int idx = i + solver->nx * (j + solver->ny * k);
    solver->Ex[idx] += Ex;
    solver->Ey[idx] += Ey;
    solver->Ez[idx] += Ez;
}

// 计算场能量
double hala_maxwell_energy(MaxwellSolver *solver) {
    int size = solver->nx * solver->ny * solver->nz;
    double energy = 0.0;

    for (int i = 0; i < size; i++) {
        double E2 = solver->Ex[i]*solver->Ex[i] +
                    solver->Ey[i]*solver->Ey[i] +
                    solver->Ez[i]*solver->Ez[i];
        double H2 = solver->Hx[i]*solver->Hx[i] +
                    solver->Hy[i]*solver->Hy[i] +
                    solver->Hz[i]*solver->Hz[i];
        energy += 0.5 * (solver->eps[i] * E2 + solver->mu[i] * H2);
    }

    return energy * solver->dx * solver->dy * solver->dz;
}

// 获取场分量
void hala_maxwell_get_field(MaxwellSolver *solver, const char *component,
                             double *output) {
    int size = solver->nx * solver->ny * solver->nz;
    double *src = NULL;

    if (strcmp(component, "Ex") == 0) src = solver->Ex;
    else if (strcmp(component, "Ey") == 0) src = solver->Ey;
    else if (strcmp(component, "Ez") == 0) src = solver->Ez;
    else if (strcmp(component, "Hx") == 0) src = solver->Hx;
    else if (strcmp(component, "Hy") == 0) src = solver->Hy;
    else if (strcmp(component, "Hz") == 0) src = solver->Hz;

    if (src) memcpy(output, src, size * sizeof(double));
}
