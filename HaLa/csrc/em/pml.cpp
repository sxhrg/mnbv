// HaLa 电磁场模块 - 完美匹配层(PML)边界条件
// 文档编号：HaLa-PLAN-18
// 目标：实现PML吸收边界条件，消除边界反射

#include "../include/hala.h"
#include <math.h>
#include <string.h>

// PML参数结构
typedef struct {
    int nx, ny, nz;
    int thickness;  // PML层厚度
    double *sigma_x, *sigma_y, *sigma_z;  // 电导率分布
    double *kappa_x, *kappa_y, *kappa_z;  // 拉伸因子
    double *alpha_x, *alpha_y, *alpha_z;  // CFS-PML参数
    double *Psi_Ex_y, *Psi_Ex_z;  // 分裂场辅助变量
    double *Psi_Ey_x, *Psi_Ey_z;
    double *Psi_Ez_x, *Psi_Ez_y;
    double *Psi_Hx_y, *Psi_Hx_z;
    double *Psi_Hy_x, *Psi_Hy_z;
    double *Psi_Hz_x, *Psi_Hz_y;
} PMLBoundary;

// 创建PML边界
PMLBoundary* hala_pml_create(int nx, int ny, int nz, int thickness) {
    PMLBoundary *pml = (PMLBoundary*)malloc(sizeof(PMLBoundary));
    if (!pml) return NULL;

    pml->nx = nx;
    pml->ny = ny;
    pml->nz = nz;
    pml->thickness = thickness;

    int size = nx * ny * nz;
    pml->sigma_x = (double*)calloc(size, sizeof(double));
    pml->sigma_y = (double*)calloc(size, sizeof(double));
    pml->sigma_z = (double*)calloc(size, sizeof(double));
    pml->kappa_x = (double*)malloc(size * sizeof(double));
    pml->kappa_y = (double*)malloc(size * sizeof(double));
    pml->kappa_z = (double*)malloc(size * sizeof(double));
    pml->alpha_x = (double*)calloc(size, sizeof(double));
    pml->alpha_y = (double*)calloc(size, sizeof(double));
    pml->alpha_z = (double*)calloc(size, sizeof(double));

    // 分裂场辅助变量
    pml->Psi_Ex_y = (double*)calloc(size, sizeof(double));
    pml->Psi_Ex_z = (double*)calloc(size, sizeof(double));
    pml->Psi_Ey_x = (double*)calloc(size, sizeof(double));
    pml->Psi_Ey_z = (double*)calloc(size, sizeof(double));
    pml->Psi_Ez_x = (double*)calloc(size, sizeof(double));
    pml->Psi_Ez_y = (double*)calloc(size, sizeof(double));
    pml->Psi_Hx_y = (double*)calloc(size, sizeof(double));
    pml->Psi_Hx_z = (double*)calloc(size, sizeof(double));
    pml->Psi_Hy_x = (double*)calloc(size, sizeof(double));
    pml->Psi_Hy_z = (double*)calloc(size, sizeof(double));
    pml->Psi_Hz_x = (double*)calloc(size, sizeof(double));
    pml->Psi_Hz_y = (double*)calloc(size, sizeof(double));

    // 初始化kappa为1
    for (int i = 0; i < size; i++) {
        pml->kappa_x[i] = 1.0;
        pml->kappa_y[i] = 1.0;
        pml->kappa_z[i] = 1.0;
    }

    return pml;
}

// 销毁PML边界
void hala_pml_destroy(PMLBoundary *pml) {
    if (!pml) return;
    free(pml->sigma_x); free(pml->sigma_y); free(pml->sigma_z);
    free(pml->kappa_x); free(pml->kappa_y); free(pml->kappa_z);
    free(pml->alpha_x); free(pml->alpha_y); free(pml->alpha_z);
    free(pml->Psi_Ex_y); free(pml->Psi_Ex_z);
    free(pml->Psi_Ey_x); free(pml->Psi_Ey_z);
    free(pml->Psi_Ez_x); free(pml->Psi_Ez_y);
    free(pml->Psi_Hx_y); free(pml->Psi_Hx_z);
    free(pml->Psi_Hy_x); free(pml->Psi_Hy_z);
    free(pml->Psi_Hz_x); free(pml->Psi_Hz_y);
    free(pml);
}

// 计算PML参数（多项式分级）
static double pml_sigma_profile(double dist, double thickness, double sigma_max, int order) {
    double ratio = dist / thickness;
    return sigma_max * pow(ratio, order);
}

// 初始化PML参数
void hala_pml_initialize(PMLBoundary *pml, double dx, double dy, double dz) {
    int nx = pml->nx, ny = pml->ny, nz = pml->nz;
    int t = pml->thickness;

    // PML最大电导率（经验公式）
    double eps0 = 8.854187817e-12;
    double mu0 = 1.256637061e-6;
    double c = 1.0 / sqrt(eps0 * mu0);
    int order = 3;  // 多项式阶数
    double R0 = 1e-8;  // 反射系数
    double sigma_max = -(order + 1) * log(R0) / (2.0 * t * dx);

    for (int k = 0; k < nz; k++) {
        for (int j = 0; j < ny; j++) {
            for (int i = 0; i < nx; i++) {
                int idx = i + nx * (j + ny * k);

                // X方向PML
                if (i < t) {
                    double dist = (t - i) * dx;
                    pml->sigma_x[idx] = pml_sigma_profile(dist, t*dx, sigma_max, order);
                    pml->kappa_x[idx] = 1.0 + (10.0 - 1.0) * pow((t-i)/(double)t, order);
                } else if (i >= nx - t) {
                    double dist = (i - (nx - t - 1)) * dx;
                    pml->sigma_x[idx] = pml_sigma_profile(dist, t*dx, sigma_max, order);
                    pml->kappa_x[idx] = 1.0 + (10.0 - 1.0) * pow((i-(nx-t))/(double)t, order);
                }

                // Y方向PML
                if (j < t) {
                    double dist = (t - j) * dy;
                    pml->sigma_y[idx] = pml_sigma_profile(dist, t*dy, sigma_max, order);
                    pml->kappa_y[idx] = 1.0 + (10.0 - 1.0) * pow((t-j)/(double)t, order);
                } else if (j >= ny - t) {
                    double dist = (j - (ny - t - 1)) * dy;
                    pml->sigma_y[idx] = pml_sigma_profile(dist, t*dy, sigma_max, order);
                    pml->kappa_y[idx] = 1.0 + (10.0 - 1.0) * pow((j-(ny-t))/(double)t, order);
                }

                // Z方向PML
                if (k < t) {
                    double dist = (t - k) * dz;
                    pml->sigma_z[idx] = pml_sigma_profile(dist, t*dz, sigma_max, order);
                    pml->kappa_z[idx] = 1.0 + (10.0 - 1.0) * pow((t-k)/(double)t, order);
                } else if (k >= nz - t) {
                    double dist = (k - (nz - t - 1)) * dz;
                    pml->sigma_z[idx] = pml_sigma_profile(dist, t*dz, sigma_max, order);
                    pml->kappa_z[idx] = 1.0 + (10.0 - 1.0) * pow((k-(nz-t))/(double)t, order);
                }
            }
        }
    }
}

// 应用PML到电场更新
void hala_pml_update_E(PMLBoundary *pml, double *Ex, double *Ey, double *Ez,
                       double *Hx, double *Hy, double *Hz,
                       double dx, double dy, double dz, double dt) {
    int nx = pml->nx, ny = pml->ny, nz = pml->nz;
    double eps0 = 8.854187817e-12;

    #pragma omp parallel for collapse(3)
    for (int k = 1; k < nz-1; k++) {
        for (int j = 1; j < ny-1; j++) {
            for (int i = 1; i < nx-1; i++) {
                int idx = i + nx * (j + ny * k);

                // 计算旋度
                double curl_Hz_y = (Hz[idx + nx] - Hz[idx]) / dy;
                double curl_Hy_z = (Hy[idx + nx*ny] - Hy[idx]) / dz;
                double curl_Hx_z = (Hx[idx + nx*ny] - Hx[idx]) / dz;
                double curl_Hz_x = (Hz[idx + 1] - Hz[idx]) / dx;
                double curl_Hy_x = (Hy[idx + 1] - Hy[idx]) / dx;
                double curl_Hx_y = (Hx[idx + nx] - Hx[idx]) / dy;

                // 更新辅助变量
                double by = pml->sigma_y[idx] / (pml->kappa_y[idx] * eps0);
                double bz = pml->sigma_z[idx] / (pml->kappa_z[idx] * eps0);
                double bx = pml->sigma_x[idx] / (pml->kappa_x[idx] * eps0);

                pml->Psi_Ex_y[idx] = exp(-by * dt) * pml->Psi_Ex_y[idx] +
                    (1.0 - exp(-by * dt)) / by * curl_Hz_y;
                pml->Psi_Ex_z[idx] = exp(-bz * dt) * pml->Psi_Ex_z[idx] +
                    (1.0 - exp(-bz * dt)) / bz * curl_Hy_z;

                pml->Psi_Ey_x[idx] = exp(-bx * dt) * pml->Psi_Ey_x[idx] +
                    (1.0 - exp(-bx * dt)) / bx * curl_Hz_x;
                pml->Psi_Ey_z[idx] = exp(-bz * dt) * pml->Psi_Ey_z[idx] +
                    (1.0 - exp(-bz * dt)) / bz * curl_Hx_z;

                pml->Psi_Ez_x[idx] = exp(-bx * dt) * pml->Psi_Ez_x[idx] +
                    (1.0 - exp(-bx * dt)) / bx * curl_Hy_x;
                pml->Psi_Ez_y[idx] = exp(-by * dt) * pml->Psi_Ez_y[idx] +
                    (1.0 - exp(-by * dt)) / by * curl_Hx_y;

                // 更新电场
                Ex[idx] += dt / eps0 * (pml->Psi_Ex_y[idx] - pml->Psi_Ex_z[idx]);
                Ey[idx] += dt / eps0 * (pml->Psi_Ey_z[idx] - pml->Psi_Ey_x[idx]);
                Ez[idx] += dt / eps0 * (pml->Psi_Ez_x[idx] - pml->Psi_Ez_y[idx]);
            }
        }
    }
}

// 应用PML到磁场更新
void hala_pml_update_H(PMLBoundary *pml, double *Ex, double *Ey, double *Ez,
                       double *Hx, double *Hy, double *Hz,
                       double dx, double dy, double dz, double dt) {
    int nx = pml->nx, ny = pml->ny, nz = pml->nz;
    double mu0 = 1.256637061e-6;

    #pragma omp parallel for collapse(3)
    for (int k = 0; k < nz-1; k++) {
        for (int j = 0; j < ny-1; j++) {
            for (int i = 0; i < nx-1; i++) {
                int idx = i + nx * (j + ny * k);

                // 计算旋度
                double curl_Ez_y = (Ez[idx] - Ez[idx - nx]) / dy;
                double curl_Ey_z = (Ey[idx] - Ey[idx - nx*ny]) / dz;
                double curl_Ex_z = (Ex[idx] - Ex[idx - nx*ny]) / dz;
                double curl_Ez_x = (Ez[idx] - Ez[idx - 1]) / dx;
                double curl_Ey_x = (Ey[idx] - Ey[idx - 1]) / dx;
                double curl_Ex_y = (Ex[idx] - Ex[idx - nx]) / dy;

                // 更新辅助变量
                double by = pml->sigma_y[idx] / (pml->kappa_y[idx] * mu0);
                double bz = pml->sigma_z[idx] / (pml->kappa_z[idx] * mu0);
                double bx = pml->sigma_x[idx] / (pml->kappa_x[idx] * mu0);

                pml->Psi_Hx_y[idx] = exp(-by * dt) * pml->Psi_Hx_y[idx] +
                    (1.0 - exp(-by * dt)) / by * curl_Ez_y;
                pml->Psi_Hx_z[idx] = exp(-bz * dt) * pml->Psi_Hx_z[idx] +
                    (1.0 - exp(-bz * dt)) / bz * curl_Ey_z;

                pml->Psi_Hy_x[idx] = exp(-bx * dt) * pml->Psi_Hy_x[idx] +
                    (1.0 - exp(-bx * dt)) / bx * curl_Ez_x;
                pml->Psi_Hy_z[idx] = exp(-bz * dt) * pml->Psi_Hy_z[idx] +
                    (1.0 - exp(-bz * dt)) / bz * curl_Ex_z;

                pml->Psi_Hz_x[idx] = exp(-bx * dt) * pml->Psi_Hz_x[idx] +
                    (1.0 - exp(-bx * dt)) / bx * curl_Ey_x;
                pml->Psi_Hz_y[idx] = exp(-by * dt) * pml->Psi_Hz_y[idx] +
                    (1.0 - exp(-by * dt)) / by * curl_Ex_y;

                // 更新磁场
                Hx[idx] -= dt / mu0 * (pml->Psi_Hx_y[idx] - pml->Psi_Hx_z[idx]);
                Hy[idx] -= dt / mu0 * (pml->Psi_Hy_z[idx] - pml->Psi_Hy_x[idx]);
                Hz[idx] -= dt / mu0 * (pml->Psi_Hz_x[idx] - pml->Psi_Hz_y[idx]);
            }
        }
    }
}
