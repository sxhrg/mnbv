// HaLa 电磁场模块 - 时域有限差分法(FDTD)
// 文档编号：HaLa-PLAN-18
// 目标：实现高性能FDTD算法，支持GPU加速

#include "../include/hala.h"
#include <math.h>
#include <string.h>

// FDTD网格结构
typedef struct {
    int nx, ny, nz;
    double dx, dy, dz, dt;
    double *E[3];  // Ex, Ey, Ez
    double *H[3];  // Hx, Hy, Hz
    double *Ca, *Cb;  // 更新系数
    int timestep;
} FDTDGrid;

// 创建FDTD网格
FDTDGrid* hala_fdtd_create(int nx, int ny, int nz,
                           double dx, double dy, double dz) {
    FDTDGrid *grid = (FDTDGrid*)malloc(sizeof(FDTDGrid));
    if (!grid) return NULL;

    grid->nx = nx;
    grid->ny = ny;
    grid->nz = nz;
    grid->dx = dx;
    grid->dy = dy;
    grid->dz = dz;

    // Courant稳定性条件
    double c = 299792458.0;
    double ds_min = dx < dy ? (dx < dz ? dx : dz) : (dy < dz ? dy : dz);
    grid->dt = 0.5 * ds_min / (c * sqrt(3.0));

    int size = nx * ny * nz;
    for (int i = 0; i < 3; i++) {
        grid->E[i] = (double*)calloc(size, sizeof(double));
        grid->H[i] = (double*)calloc(size, sizeof(double));
    }

    grid->Ca = (double*)malloc(size * sizeof(double));
    grid->Cb = (double*)malloc(size * sizeof(double));

    // 初始化更新系数（真空）
    double eps0 = 8.854187817e-12;
    double mu0 = 1.256637061e-6;
    for (int i = 0; i < size; i++) {
        grid->Ca[i] = 1.0;
        grid->Cb[i] = grid->dt / eps0;
    }

    grid->timestep = 0;

    return grid;
}

// 销毁FDTD网格
void hala_fdtd_destroy(FDTDGrid *grid) {
    if (!grid) return;
    for (int i = 0; i < 3; i++) {
        free(grid->E[i]);
        free(grid->H[i]);
    }
    free(grid->Ca);
    free(grid->Cb);
    free(grid);
}

// 设置材料更新系数
void hala_fdtd_set_material_coef(FDTDGrid *grid, int i, int j, int k,
                                  double eps_r, double sigma) {
    int idx = i + grid->nx * (j + grid->ny * k);
    double eps0 = 8.854187817e-12;
    double eps = eps_r * eps0;

    if (sigma > 0) {
        grid->Ca[idx] = (1.0 - sigma * grid->dt / (2.0 * eps)) /
                        (1.0 + sigma * grid->dt / (2.0 * eps));
        grid->Cb[idx] = (grid->dt / eps) /
                        (1.0 + sigma * grid->dt / (2.0 * eps));
    } else {
        grid->Ca[idx] = 1.0;
        grid->Cb[idx] = grid->dt / eps;
    }
}

// Yee网格更新 - 电场
void hala_fdtd_update_E(FDTDGrid *g) {
    int nx = g->nx, ny = g->ny, nz = g->nz;
    double idx_dx = 1.0 / g->dx;
    double idx_dy = 1.0 / g->dy;
    double idx_dz = 1.0 / g->dz;

    #pragma omp parallel for collapse(3)
    for (int k = 1; k < nz-1; k++) {
        for (int j = 1; j < ny-1; j++) {
            for (int i = 1; i < nx-1; i++) {
                int idx = i + nx * (j + ny * k);

                // Ex更新
                double curl_x = (g->H[2][idx + nx] - g->H[2][idx]) * idx_dy -
                                (g->H[1][idx + nx*ny] - g->H[1][idx]) * idx_dz;
                g->E[0][idx] = g->Ca[idx] * g->E[0][idx] + g->Cb[idx] * curl_x;

                // Ey更新
                double curl_y = (g->H[0][idx + nx*ny] - g->H[0][idx]) * idx_dz -
                                (g->H[2][idx + 1] - g->H[2][idx]) * idx_dx;
                g->E[1][idx] = g->Ca[idx] * g->E[1][idx] + g->Cb[idx] * curl_y;

                // Ez更新
                double curl_z = (g->H[1][idx + 1] - g->H[1][idx]) * idx_dx -
                                (g->H[0][idx + nx] - g->H[0][idx]) * idx_dy;
                g->E[2][idx] = g->Ca[idx] * g->E[2][idx] + g->Cb[idx] * curl_z;
            }
        }
    }
}

// Yee网格更新 - 磁场
void hala_fdtd_update_H(FDTDGrid *g) {
    int nx = g->nx, ny = g->ny, nz = g->nz;
    double mu0 = 1.256637061e-6;
    double coef = g->dt / mu0;
    double idx_dx = 1.0 / g->dx;
    double idx_dy = 1.0 / g->dy;
    double idx_dz = 1.0 / g->dz;

    #pragma omp parallel for collapse(3)
    for (int k = 0; k < nz-1; k++) {
        for (int j = 0; j < ny-1; j++) {
            for (int i = 0; i < nx-1; i++) {
                int idx = i + nx * (j + ny * k);

                // Hx更新
                double curl_x = (g->E[2][idx] - g->E[2][idx - nx]) * idx_dy -
                                (g->E[1][idx] - g->E[1][idx - nx*ny]) * idx_dz;
                g->H[0][idx] -= coef * curl_x;

                // Hy更新
                double curl_y = (g->E[0][idx] - g->E[0][idx - nx*ny]) * idx_dz -
                                (g->E[2][idx] - g->E[2][idx - 1]) * idx_dx;
                g->H[1][idx] -= coef * curl_y;

                // Hz更新
                double curl_z = (g->E[1][idx] - g->E[1][idx - 1]) * idx_dx -
                                (g->E[0][idx] - g->E[0][idx - nx]) * idx_dy;
                g->H[2][idx] -= coef * curl_z;
            }
        }
    }
}

// 执行完整时间步
void hala_fdtd_step(FDTDGrid *grid) {
    hala_fdtd_update_H(grid);
    hala_fdtd_update_E(grid);
    grid->timestep++;
}

// 添加硬源
void hala_fdtd_hard_source(FDTDGrid *grid, int i, int j, int k,
                           int component, double value) {
    int idx = i + grid->nx * (j + grid->ny * k);
    if (component >= 0 && component < 3) {
        grid->E[component][idx] = value;
    }
}

// 添加软源
void hala_fdtd_soft_source(FDTDGrid *grid, int i, int j, int k,
                           int component, double value) {
    int idx = i + grid->nx * (j + grid->ny * k);
    if (component >= 0 && component < 3) {
        grid->E[component][idx] += value;
    }
}

// 高斯脉冲源
double hala_fdtd_gaussian_pulse(double t, double t0, double tau) {
    double arg = (t - t0) / tau;
    return exp(-arg * arg);
}

// 正弦波源
double hala_fdtd_sine_wave(double t, double freq, double phase) {
    return sin(2.0 * M_PI * freq * t + phase);
}

// 获取场值
double hala_fdtd_get_field(FDTDGrid *grid, int i, int j, int k,
                            int component, int is_E) {
    int idx = i + grid->nx * (j + grid->ny * k);
    if (is_E && component >= 0 && component < 3) {
        return grid->E[component][idx];
    } else if (!is_E && component >= 0 && component < 3) {
        return grid->H[component][idx];
    }
    return 0.0;
}

// 计算Poynting矢量
void hala_fdtd_poynting_vector(FDTDGrid *grid, int i, int j, int k,
                                double *Sx, double *Sy, double *Sz) {
    int idx = i + grid->nx * (j + grid->ny * k);

    // S = E × H
    *Sx = grid->E[1][idx] * grid->H[2][idx] - grid->E[2][idx] * grid->H[1][idx];
    *Sy = grid->E[2][idx] * grid->H[0][idx] - grid->E[0][idx] * grid->H[2][idx];
    *Sz = grid->E[0][idx] * grid->H[1][idx] - grid->E[1][idx] * grid->H[0][idx];
}
