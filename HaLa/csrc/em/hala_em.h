// HaLa 电磁场模块 - 头文件
// 文档编号：HaLa-PLAN-18

#ifndef HALA_EM_H
#define HALA_EM_H

#include "../include/hala.h"
#include "../include/hala_complex.h"

#ifdef __cplusplus
extern "C" {
#endif

// Maxwell求解器
typedef struct MaxwellSolver MaxwellSolver;

MaxwellSolver* hala_maxwell_create(int nx, int ny, int nz,
                                   double dx, double dy, double dz);
void hala_maxwell_destroy(MaxwellSolver *solver);
void hala_maxwell_set_material(MaxwellSolver *solver, int i, int j, int k,
                                double epsilon_r, double mu_r, double conductivity);
void hala_maxwell_step_fdtd(MaxwellSolver *solver);
void hala_maxwell_add_source(MaxwellSolver *solver, int i, int j, int k,
                              double Ex, double Ey, double Ez);
double hala_maxwell_energy(MaxwellSolver *solver);
void hala_maxwell_get_field(MaxwellSolver *solver, const char *component,
                             double *output);

// FDTD网格
typedef struct FDTDGrid FDTDGrid;

FDTDGrid* hala_fdtd_create(int nx, int ny, int nz,
                           double dx, double dy, double dz);
void hala_fdtd_destroy(FDTDGrid *grid);
void hala_fdtd_set_material_coef(FDTDGrid *grid, int i, int j, int k,
                                  double eps_r, double sigma);
void hala_fdtd_update_E(FDTDGrid *g);
void hala_fdtd_update_H(FDTDGrid *g);
void hala_fdtd_step(FDTDGrid *grid);
void hala_fdtd_hard_source(FDTDGrid *grid, int i, int j, int k,
                           int component, double value);
void hala_fdtd_soft_source(FDTDGrid *grid, int i, int j, int k,
                           int component, double value);
double hala_fdtd_gaussian_pulse(double t, double t0, double tau);
double hala_fdtd_sine_wave(double t, double freq, double phase);
double hala_fdtd_get_field(FDTDGrid *grid, int i, int j, int k,
                            int component, int is_E);
void hala_fdtd_poynting_vector(FDTDGrid *grid, int i, int j, int k,
                                double *Sx, double *Sy, double *Sz);

// PML边界
typedef struct PMLBoundary PMLBoundary;

PMLBoundary* hala_pml_create(int nx, int ny, int nz, int thickness);
void hala_pml_destroy(PMLBoundary *pml);
void hala_pml_initialize(PMLBoundary *pml, double dx, double dy, double dz);
void hala_pml_update_E(PMLBoundary *pml, double *Ex, double *Ey, double *Ez,
                       double *Hx, double *Hy, double *Hz,
                       double dx, double dy, double dz, double dt);
void hala_pml_update_H(PMLBoundary *pml, double *Ex, double *Ey, double *Ez,
                       double *Hx, double *Hy, double *Hz,
                       double dx, double dy, double dz, double dt);

// 频域有限元
typedef struct EMFEMSolver EMFEMSolver;

EMFEMSolver* hala_em_fem_create(int n_nodes, int n_elements);
void hala_em_fem_destroy(EMFEMSolver *solver);
void hala_em_fem_set_node(EMFEMSolver *solver, int node_id,
                          double x, double y, double z);
void hala_em_fem_set_element(EMFEMSolver *solver, int elem_id,
                             int n0, int n1, int n2, int n3);
void hala_em_fem_assemble(EMFEMSolver *solver, double mu_r, double eps_r);
void hala_em_fem_apply_bc(EMFEMSolver *solver, int *bc_dofs, int n_bc,
                          double complex *bc_values);
int hala_em_fem_solve(EMFEMSolver *solver);
void hala_em_fem_get_field(EMFEMSolver *solver, int node_id,
                           double complex *Ex, double complex *Ey, double complex *Ez);
double hala_em_fem_energy(EMFEMSolver *solver);

#ifdef __cplusplus
}
#endif

#endif // HALA_EM_H
