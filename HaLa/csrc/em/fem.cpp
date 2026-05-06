// HaLa 电磁场模块 - 频域有限元法(FEM)
// 文档编号：HaLa-PLAN-18
// 目标：实现电磁场频域有限元求解器

#include "../include/hala.h"
#include "../include/hala_linalg_foundation.h"
#include <math.h>
#include <complex.h>

// 电磁FEM求解器
typedef struct {
    int n_nodes;      // 节点数
    int n_elements;   // 单元数
    int n_dofs;       // 自由度数
    double freq;      // 频率
    double *nodes;    // 节点坐标 [n_nodes * 3]
    int *elements;    // 单元连接 [n_elements * 4] (四面体)
    double complex *K;  // 刚度矩阵
    double complex *M;  // 质量矩阵
    double complex *b;  // 右端项
    double complex *x;  // 解向量
    int *boundary_dofs;  // 边界自由度
    int n_boundary;
} EMFEMSolver;

// 创建FEM求解器
EMFEMSolver* hala_em_fem_create(int n_nodes, int n_elements) {
    EMFEMSolver *solver = (EMFEMSolver*)malloc(sizeof(EMFEMSolver));
    if (!solver) return NULL;

    solver->n_nodes = n_nodes;
    solver->n_elements = n_elements;
    solver->n_dofs = n_nodes * 3;  // 矢量场，每个节点3个分量
    solver->freq = 0.0;

    solver->nodes = (double*)malloc(n_nodes * 3 * sizeof(double));
    solver->elements = (int*)malloc(n_elements * 4 * sizeof(int));
    solver->K = (double complex*)calloc(solver->n_dofs * solver->n_dofs, sizeof(double complex));
    solver->M = (double complex*)calloc(solver->n_dofs * solver->n_dofs, sizeof(double complex));
    solver->b = (double complex*)calloc(solver->n_dofs, sizeof(double complex));
    solver->x = (double complex*)calloc(solver->n_dofs, sizeof(double complex));
    solver->boundary_dofs = NULL;
    solver->n_boundary = 0;

    return solver;
}

// 销毁求解器
void hala_em_fem_destroy(EMFEMSolver *solver) {
    if (!solver) return;
    free(solver->nodes);
    free(solver->elements);
    free(solver->K);
    free(solver->M);
    free(solver->b);
    free(solver->x);
    free(solver->boundary_dofs);
    free(solver);
}

// 设置节点坐标
void hala_em_fem_set_node(EMFEMSolver *solver, int node_id,
                          double x, double y, double z) {
    int idx = node_id * 3;
    solver->nodes[idx] = x;
    solver->nodes[idx + 1] = y;
    solver->nodes[idx + 2] = z;
}

// 设置单元连接
void hala_em_fem_set_element(EMFEMSolver *solver, int elem_id,
                             int n0, int n1, int n2, int n3) {
    int idx = elem_id * 4;
    solver->elements[idx] = n0;
    solver->elements[idx + 1] = n1;
    solver->elements[idx + 2] = n2;
    solver->elements[idx + 3] = n3;
}

// 计算四面体体积
static double tetrahedron_volume(double *p0, double *p1, double *p2, double *p3) {
    double v1[3] = {p1[0]-p0[0], p1[1]-p0[1], p1[2]-p0[2]};
    double v2[3] = {p2[0]-p0[0], p2[1]-p0[1], p2[2]-p0[2]};
    double v3[3] = {p3[0]-p0[0], p3[1]-p0[1], p3[2]-p0[2]};

    // 混合积
    double cross[3] = {
        v1[1]*v2[2] - v1[2]*v2[1],
        v1[2]*v2[0] - v1[0]*v2[2],
        v1[0]*v2[1] - v1[1]*v2[0]
    };

    return fabs(cross[0]*v3[0] + cross[1]*v3[1] + cross[2]*v3[2]) / 6.0;
}

// 组装单元刚度矩阵（矢量有限元）
static void assemble_element_stiffness(EMFEMSolver *solver, int elem_id,
                                        double mu_r, double eps_r) {
    int *elem = &solver->elements[elem_id * 4];
    double *p0 = &solver->nodes[elem[0] * 3];
    double *p1 = &solver->nodes[elem[1] * 3];
    double *p2 = &solver->nodes[elem[2] * 3];
    double *p3 = &solver->nodes[elem[3] * 3];

    double vol = tetrahedron_volume(p0, p1, p2, p3);
    double mu0 = 1.256637061e-6;
    double eps0 = 8.854187817e-12;
    double omega = 2.0 * M_PI * solver->freq;
    double k2 = omega * omega * mu_r * mu0 * eps_r * eps0;

    // 简化的单元矩阵（实际应使用边元素或Nedelec元素）
    double Ke_local[12][12];  // 4节点 × 3分量
    double Me_local[12][12];

    // 这里应实现完整的矢量有限元组装
    // 为简化，使用标量近似
    for (int i = 0; i < 12; i++) {
        for (int j = 0; j < 12; j++) {
            Ke_local[i][j] = (i == j) ? vol / (mu_r * mu0) : 0.0;
            Me_local[i][j] = (i == j) ? vol * eps_r * eps0 / 20.0 : vol * eps_r * eps0 / 60.0;
        }
    }

    // 组装到全局矩阵
    for (int i = 0; i < 4; i++) {
        for (int di = 0; di < 3; di++) {
            int gi = elem[i] * 3 + di;
            for (int j = 0; j < 4; j++) {
                for (int dj = 0; dj < 3; dj++) {
                    int gj = elem[j] * 3 + dj;
                    int li = i * 3 + di;
                    int lj = j * 3 + dj;
                    solver->K[gi * solver->n_dofs + gj] += Ke_local[li][lj];
                    solver->M[gi * solver->n_dofs + gj] += Me_local[li][lj] * k2;
                }
            }
        }
    }
}

// 组装全局矩阵
void hala_em_fem_assemble(EMFEMSolver *solver, double mu_r, double eps_r) {
    // 清零
    memset(solver->K, 0, solver->n_dofs * solver->n_dofs * sizeof(double complex));
    memset(solver->M, 0, solver->n_dofs * solver->n_dofs * sizeof(double complex));

    // 遍历所有单元
    for (int e = 0; e < solver->n_elements; e++) {
        assemble_element_stiffness(solver, e, mu_r, eps_r);
    }
}

// 应用边界条件
void hala_em_fem_apply_bc(EMFEMSolver *solver, int *bc_dofs, int n_bc,
                          double complex *bc_values) {
    solver->boundary_dofs = (int*)malloc(n_bc * sizeof(int));
    memcpy(solver->boundary_dofs, bc_dofs, n_bc * sizeof(int));
    solver->n_boundary = n_bc;

    // 修改矩阵和右端项
    for (int i = 0; i < n_bc; i++) {
        int dof = bc_dofs[i];
        // 对角元素置1
        for (int j = 0; j < solver->n_dofs; j++) {
            solver->K[dof * solver->n_dofs + j] = 0.0;
            solver->K[j * solver->n_dofs + dof] = 0.0;
        }
        solver->K[dof * solver->n_dofs + dof] = 1.0;
        solver->b[dof] = bc_values[i];
    }
}

// 求解线性系统（需要调用稀疏求解器）
int hala_em_fem_solve(EMFEMSolver *solver) {
    // 形成系统矩阵 A = K - M
    double complex *A = (double complex*)malloc(solver->n_dofs * solver->n_dofs * sizeof(double complex));
    for (int i = 0; i < solver->n_dofs * solver->n_dofs; i++) {
        A[i] = solver->K[i] - solver->M[i];
    }

    // 这里应调用复数稀疏线性求解器
    // 简化实现：直接复制右端项（占位）
    memcpy(solver->x, solver->b, solver->n_dofs * sizeof(double complex));

    free(A);
    return 0;
}

// 获取节点场值
void hala_em_fem_get_field(EMFEMSolver *solver, int node_id,
                           double complex *Ex, double complex *Ey, double complex *Ez) {
    int idx = node_id * 3;
    *Ex = solver->x[idx];
    *Ey = solver->x[idx + 1];
    *Ez = solver->x[idx + 2];
}

// 计算场能量
double hala_em_fem_energy(EMFEMSolver *solver) {
    double energy = 0.0;
    for (int i = 0; i < solver->n_dofs; i++) {
        energy += cabs(solver->x[i]) * cabs(solver->x[i]);
    }
    return energy;
}
