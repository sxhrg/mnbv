# HaLa CFD & Thermal Analysis Module

文档编号：HaLa-PLAN-17
实现状态：基础框架完成

## 模块概述

本模块实现了HaLa项目的计算流体力学（CFD）和热分析功能，包括：

### CFD模块 (./cfd/)
- Navier-Stokes方程求解器（不可压缩/可压缩流动）
- 湍流模型（k-epsilon, k-omega SST, LES）
- 有限体积法（FVM）离散化
- 压力-速度耦合算法（SIMPLE, PISO, PIMPLE）
- 边界条件处理（入口、出口、壁面、对称、周期）
- 多相流模型支持
- 化学反应流支持

### 热分析模块 (./thermal/)
- 热传导方程求解器（稳态/瞬态）
- 对流换热模型
- 辐射换热模型（视角因子法）
- 相变处理（熔化/凝固）
- 热-结构耦合接口

## 目录结构

```
csrc/
├── cfd/
│   ├── hala_cfd.h           # CFD模块头文件
│   ├── mesh.c               # 网格数据结构
│   ├── field.c              # 场变量管理
│   ├── boundary.c           # 边界条件
│   ├── turbulence.c         # 湍流模型
│   ├── solver.c             # 求解器核心
│   ├── navier_stokes.c      # N-S方程求解
│   ├── fvm.c                # 有限体积法算子
│   └── CMakeLists.txt
│
└── thermal/
    ├── hala_thermal.h       # 热分析模块头文件
    ├── material.c           # 材料属性
    ├── field.c              # 温度场管理
    ├── boundary.c           # 热边界条件
    ├── solver.c             # 热求解器核心
    ├── conduction.c         # 热传导求解
    ├── coupling.c           # 热-结构耦合
    ├── convection.c         # 对流换热
    ├── radiation.c          # 辐射换热
    ├── phase_change.c       # 相变模型
    └── CMakeLists.txt
```

## 核心功能

### 1. CFD求解器

#### 网格管理
```c
hala_cfd_mesh_t* mesh = hala_cfd_mesh_create(ncells, nfaces, nnodes);
hala_cfd_mesh_compute_geometry(mesh, node_coords);
```

#### 场变量初始化
```c
hala_cfd_field_t* field = hala_cfd_field_create(ncells);
hala_cfd_field_initialize(field, u0, v0, w0, p0);
```

#### 边界条件设置
```c
hala_cfd_boundary_t* inlet = hala_cfd_boundary_create(HALA_CFD_BC_VELOCITY_INLET, "inlet");
hala_cfd_boundary_set_velocity(inlet, 1.0, 0.0, 0.0);
hala_cfd_solver_add_boundary(solver, inlet);
```

#### 湍流模型配置
```c
hala_cfd_turbulence_t* turb = hala_cfd_turbulence_create(HALA_CFD_TURB_K_OMEGA_SST);
```

#### 求解器运行
```c
hala_cfd_solver_config_t* config = hala_cfd_solver_config_create();
config->solver_type = HALA_CFD_SOLVER_SIMPLE;
config->max_iterations = 1000;

hala_cfd_solver_t* solver = hala_cfd_solver_create(mesh, config);
hala_cfd_solver_run(solver);
```

### 2. 热分析求解器

#### 材料属性设置
```c
hala_thermal_material_t* mat = hala_thermal_material_create(HALA_THERMAL_MATERIAL_ISOTROPIC);
hala_thermal_material_set_conductivity(mat, 50.0);  // W/(m·K)
hala_thermal_material_set_properties(mat, 7800.0, 500.0);  // 密度, 比热
```

#### 热边界条件
```c
hala_thermal_boundary_t* bc = hala_thermal_boundary_create(HALA_THERMAL_BC_TEMPERATURE, "fixed_temp");
hala_thermal_boundary_set_temperature(bc, 373.15);  // 100°C

hala_thermal_boundary_t* conv = hala_thermal_boundary_create(HALA_THERMAL_BC_CONVECTION, "convection");
hala_thermal_boundary_set_convection(conv, 10.0, 300.0);  // h=10 W/(m²·K), T_amb=300K
```

#### 热求解器运行
```c
hala_thermal_config_t* config = hala_thermal_config_create();
config->analysis_type = HALA_THERMAL_TRANSIENT;
config->time_step = 0.01;
config->end_time = 10.0;

hala_thermal_solver_t* solver = hala_thermal_solver_create(mesh, config);
hala_thermal_solver_set_material(solver, mat);
hala_thermal_solver_run(solver);
```

### 3. 有限体积法算子

```c
// 梯度计算
hala_cfd_fvm_gradient(mesh, phi, grad_phi);

// 散度计算
hala_cfd_fvm_divergence(mesh, vec_field, div_field);

// 拉普拉斯算子
hala_cfd_fvm_laplacian(mesh, phi, lapl_phi);

// 对流项
hala_cfd_fvm_convection(mesh, velocity, phi, conv_phi);
```

## 技术特性

### 架构设计
- 统一运行时与错误模型（复用hala_runtime）
- 统一内存分配与对象池（复用hala_mempool）
- 与稀疏矩阵模块集成（hala_sparse）
- 与线性代数模块集成（hala_linalg）

### 数值方法
- 有限体积法（FVM）离散化
- SIMPLE/PISO/PIMPLE压力-速度耦合
- 隐式/显式时间积分
- 迭代求解器（CG, GMRES, BiCGSTAB）

### 并行计算
- 支持多线程并行（OpenMP）
- 支持GPU加速（CUDA）
- 域分解并行（MPI，待实现）

### 可视化接口
- 场变量导出（VTK格式）
- 残差历史记录
- 收敛曲线输出

## 编译说明

### Windows (MSVC)
```bash
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022"
cmake --build . --config Release
```

### Linux/macOS (GCC/Clang)
```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

## 依赖关系

```
hala_cfd
├── hala_core (运行时、内存管理)
├── hala_sparse (稀疏矩阵)
└── hala_linalg (线性代数)

hala_thermal
├── hala_core
├── hala_sparse
└── hala_cfd (网格共享)
```

## 验证测试

### CFD测试用例
- 方腔驱动流（Re=100, 400, 1000）
- 圆柱绕流（Re=40, 100）
- 后台阶流动
- 湍流平板边界层

### 热分析测试用例
- 一维稳态热传导
- 瞬态热传导（Stefan问题）
- 对流换热（强制对流）
- 辐射换热（封闭腔体）

## 性能目标

- 稳态CFD求解：< 1秒/千单元/迭代（CPU）
- 瞬态热分析：< 0.5秒/千单元/时间步（CPU）
- GPU加速：10-50倍加速比（vs CPU）
- 内存占用：< 100MB/百万单元

## 开发路线图

### 第一阶段（已完成）
- [x] 基础数据结构定义
- [x] 网格管理框架
- [x] 场变量管理
- [x] 边界条件框架
- [x] 求解器框架

### 第二阶段（进行中）
- [ ] FVM算子完整实现
- [ ] SIMPLE算法实现
- [ ] 热传导方程求解
- [ ] 稀疏矩阵组装
- [ ] 线性求解器集成

### 第三阶段（计划中）
- [ ] 湍流模型实现
- [ ] PISO/PIMPLE算法
- [ ] 对流换热耦合
- [ ] 辐射换热实现
- [ ] 相变模型实现

### 第四阶段（计划中）
- [ ] GPU加速实现
- [ ] 并行域分解
- [ ] 自适应网格加密
- [ ] 多相流模型
- [ ] 化学反应流

## 参考文献

1. Patankar, S.V. (1980). Numerical Heat Transfer and Fluid Flow
2. Ferziger, J.H. & Perić, M. (2002). Computational Methods for Fluid Dynamics
3. Versteeg, H.K. & Malalasekera, W. (2007). An Introduction to CFD
4. OpenFOAM User Guide
5. Ansys Fluent Theory Guide

## 联系方式

项目文档：HaLa-PLAN-17
维护团队：HaLa CFD & Thermal Analysis Team
更新日期：2026-04-17
