// HaLa 电磁场模块 - 测试程序
// 文档编号：HaLa-PLAN-18

#include "hala_em.h"
#include <stdio.h>
#include <math.h>

// 测试FDTD基本功能
void test_fdtd_basic() {
    printf("=== 测试FDTD基本功能 ===\n");

    // 创建50x50x50网格
    FDTDGrid *grid = hala_fdtd_create(50, 50, 50, 1e-3, 1e-3, 1e-3);
    printf("创建FDTD网格: %dx%dx%d\n", 50, 50, 50);
    printf("时间步长: %.3e s\n", grid->dt);

    // 设置中心点为介质
    hala_fdtd_set_material_coef(grid, 25, 25, 25, 2.2, 0.0);
    printf("设置材料: eps_r=2.2\n");

    // 时间步进
    int n_steps = 100;
    for (int t = 0; t < n_steps; t++) {
        double time = t * grid->dt;
        double pulse = hala_fdtd_gaussian_pulse(time, 5e-9, 1e-9);
        hala_fdtd_soft_source(grid, 25, 25, 25, 2, pulse);
        hala_fdtd_step(grid);

        if (t % 20 == 0) {
            double Ez = hala_fdtd_get_field(grid, 25, 25, 25, 2, 1);
            printf("步骤 %d: Ez(中心) = %.6e\n", t, Ez);
        }
    }

    hala_fdtd_destroy(grid);
    printf("测试完成\n\n");
}

// 测试PML边界
void test_pml_boundary() {
    printf("=== 测试PML边界条件 ===\n");

    int nx = 60, ny = 60, nz = 60;
    int pml_thickness = 10;

    PMLBoundary *pml = hala_pml_create(nx, ny, nz, pml_thickness);
    printf("创建PML边界: 厚度=%d层\n", pml_thickness);

    double dx = 1e-3, dy = 1e-3, dz = 1e-3;
    hala_pml_initialize(pml, dx, dy, dz);
    printf("PML初始化完成\n");

    hala_pml_destroy(pml);
    printf("测试完成\n\n");
}

// 测试Maxwell求解器
void test_maxwell_solver() {
    printf("=== 测试Maxwell求解器 ===\n");

    MaxwellSolver *solver = hala_maxwell_create(40, 40, 40, 1e-3, 1e-3, 1e-3);
    printf("创建Maxwell求解器: 40x40x40\n");

    // 设置材料
    for (int i = 15; i < 25; i++) {
        for (int j = 15; j < 25; j++) {
            for (int k = 15; k < 25; k++) {
                hala_maxwell_set_material(solver, i, j, k, 4.0, 1.0, 0.0);
            }
        }
    }
    printf("设置介质立方体: eps_r=4.0\n");

    // 添加源并演化
    for (int t = 0; t < 50; t++) {
        hala_maxwell_add_source(solver, 20, 20, 20, 0.0, 0.0, 1.0);
        hala_maxwell_step_fdtd(solver);

        if (t % 10 == 0) {
            double energy = hala_maxwell_energy(solver);
            printf("步骤 %d: 总能量 = %.6e J\n", t, energy);
        }
    }

    hala_maxwell_destroy(solver);
    printf("测试完成\n\n");
}

// 测试FEM求解器
void test_fem_solver() {
    printf("=== 测试FEM求解器 ===\n");

    // 简单的四面体网格
    int n_nodes = 8;
    int n_elements = 5;

    EMFEMSolver *solver = hala_em_fem_create(n_nodes, n_elements);
    printf("创建FEM求解器: %d节点, %d单元\n", n_nodes, n_elements);

    // 设置立方体节点
    hala_em_fem_set_node(solver, 0, 0.0, 0.0, 0.0);
    hala_em_fem_set_node(solver, 1, 1.0, 0.0, 0.0);
    hala_em_fem_set_node(solver, 2, 1.0, 1.0, 0.0);
    hala_em_fem_set_node(solver, 3, 0.0, 1.0, 0.0);
    hala_em_fem_set_node(solver, 4, 0.0, 0.0, 1.0);
    hala_em_fem_set_node(solver, 5, 1.0, 0.0, 1.0);
    hala_em_fem_set_node(solver, 6, 1.0, 1.0, 1.0);
    hala_em_fem_set_node(solver, 7, 0.0, 1.0, 1.0);

    // 组装矩阵
    hala_em_fem_assemble(solver, 1.0, 1.0);
    printf("矩阵组装完成\n");

    double energy = hala_em_fem_energy(solver);
    printf("场能量: %.6e\n", energy);

    hala_em_fem_destroy(solver);
    printf("测试完成\n\n");
}

int main() {
    printf("HaLa 电磁场模块测试\n");
    printf("====================\n\n");

    test_fdtd_basic();
    test_pml_boundary();
    test_maxwell_solver();
    test_fem_solver();

    printf("所有测试完成\n");
    return 0;
}
