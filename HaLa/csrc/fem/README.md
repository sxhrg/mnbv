# HaLa PDE/FEM 模块

## 概述

本模块为HaLa项目实现了偏微分方程（PDE）和有限元方法（FEM）的核心功能，支持1D、2D和3D问题的求解。

## 目录结构

```
csrc/
├── pde/                          # PDE模块
│   ├── hala_pde.h               # PDE头文件
│   └── hala_pde.c               # PDE实现
│
└── fem/                          # FEM模块
    ├── hala_fem.h               # FEM主头文件
    ├── hala_fem_mesh.c          # 网格生成和管理
    ├── hala_fem_space.c         # 有限元空间和形函数
    ├── hala_fem_assembly.c      # 矩阵组装
    ├── hala_fem_postprocess.c   # 后处理和误差估计
    └── examples/                # 示例程序
        ├── example_poisson_1d.c
        ├── example_heat_2d.c
        └── example_elasticity_3d.c
```

## PDE模块功能

### 1. PDE分类
- 椭圆型方程（Elliptic）：如Laplace方程、Poisson方程
- 抛物型方程（Parabolic）：如热传导方程
- 双曲型方程（Hyperbolic）：如波动方程
- 混合型方程（Mixed）

### 2. 边界条件
- **Dirichlet边界条件**：u = g（本质边界条件）
- **Neumann边界条件**：∂u/∂n = g（自然边界条件）
- **Robin边界条件**：a·u + b·∂u/∂n = g（混合边界条件）
- **周期边界条件**：u(x₁) = u(x₂)

### 3. 时间积分方法
- 显式Euler方法
- 隐式Euler方法
- Crank-Nicolson方法
- 四阶Runge-Kutta方法（RK4）
- 二阶向后差分方法（BDF2）

## FEM模块功能

### 1. 网格数据结构
支持以下网格类型：
- **1D**：线段单元
- **2D**：三角形、四边形单元
- **3D**：四面体、六面体单元

### 2. 有限元空间
支持以下单元类型：
- **P1元素**：线性Lagrange元素（1D/2D/3D）
- **P2元素**：二次Lagrange元素（1D/2D/3D）
- **Q1元素**：双线性/三线性元素（2D/3D）
- **Q2元素**：双二次/三二次元素（2D/3D）

### 3. 形函数和数值积分
- 参考单元上的形函数计算
- Gauss积分点和权重（1-5阶）
- 雅可比矩阵和行列式计算

### 4. 矩阵组装
- **刚度矩阵**：K_ij = ∫_Ω ∇φ_i · (D∇φ_j) dΩ
- **质量矩阵**：M_ij = ∫_Ω ρφ_iφ_j dΩ
- **对流矩阵**：C_ij = ∫_Ω (v·∇φ_j)φ_i dΩ
- **载荷向量**：F_i = ∫_Ω fφ_i dΩ
- 支持并行组装

### 5. 边界条件施加
- Dirichlet边界条件的强制施加
- Neumann边界条件的弱形式处理
- Robin边界条件的混合处理

### 6. 求解器接口
- 与linalg/sparse模块集成
- 支持直接求解器和迭代求解器
- 预条件器支持

### 7. 后处理
- L2范数误差估计
- H1半范数误差估计
- 解的插值到任意点
- VTK格式输出（用于ParaView可视化）

## 使用示例

### 示例1：1D Poisson方程

求解：-u'' = 2 在 [0,1] 上，边界条件 u(0) = u(1) = 0

```c
#include "pde/hala_pde.h"
#include "fem/hala_fem.h"

// 创建网格
hala_fem_mesh_t* mesh;
hala_fem_mesh_create_1d(10, 0.0, 1.0, HALA_FEM_ELEMENT_P1_1D, &mesh);

// 创建有限元空间
hala_fem_space_t* space;
hala_fem_space_create(mesh, HALA_FEM_ELEMENT_P1_1D, 1, &space);

// 创建PDE问题
hala_pde_problem_t* pde;
hala_pde_problem_create(HALA_PDE_ELLIPTIC, 1, 1, &pde);

// 设置边界条件
hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 0, NULL, NULL);
hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 1, NULL, NULL);

// 组装和求解
hala_fem_assembly_t* assembly;
hala_fem_assembly_create(space, quadrature, &assembly);
hala_fem_assemble_stiffness_matrix(assembly, NULL);
hala_fem_assemble_rhs_vector(assembly, NULL);
hala_fem_solve_linear_system(assembly, solution);

// 导出结果
hala_fem_export_vtk(space, solution, "solution.vtk");
```

### 示例2：2D热传导方程

求解：∂u/∂t - Δu = 0 在 [0,1]×[0,1] 上

```c
// 创建2D网格
hala_fem_mesh_t* mesh;
hala_fem_mesh_create_2d_rectangle(20, 20, 0.0, 1.0, 0.0, 1.0,
                                   HALA_FEM_ELEMENT_P1_TRI, &mesh);

// 创建有限元空间
hala_fem_space_t* space;
hala_fem_space_create(mesh, HALA_FEM_ELEMENT_P1_TRI, 1, &space);

// 创建抛物型PDE问题
hala_pde_problem_t* pde;
hala_pde_problem_create(HALA_PDE_PARABOLIC, 2, 1, &pde);

// 设置时间参数
hala_pde_set_time_parameters(pde, 0.0, 0.1, 0.001, HALA_TIME_CRANK_NICOLSON);

// 组装系统矩阵
hala_fem_assemble_stiffness_matrix(assembly, NULL);
hala_fem_assemble_mass_matrix(assembly, NULL);

// 时间步进求解
hala_pde_solve_transient(pde, &solution_history, &num_steps);
```

### 示例3：3D线性弹性

求解：-div(σ) = f，其中 σ = λ(tr ε)I + 2με

```c
// 创建3D网格
hala_fem_mesh_t* mesh;
hala_fem_mesh_create_3d_box(10, 10, 10, 0.0, 1.0, 0.0, 1.0, 0.0, 1.0,
                             HALA_FEM_ELEMENT_P1_TET, &mesh);

// 创建向量有限元空间（每个节点3个自由度）
hala_fem_space_t* space;
hala_fem_space_create(mesh, HALA_FEM_ELEMENT_P1_TET, 3, &space);

// 创建PDE问题（3个方程）
hala_pde_problem_t* pde;
hala_pde_problem_create(HALA_PDE_ELLIPTIC, 3, 3, &pde);

// 设置边界条件
hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 0, NULL, NULL);
hala_pde_add_boundary_condition(pde, HALA_BC_NEUMANN, 1, NULL, NULL);

// 组装和求解
// ... (弹性矩阵组装需要特殊处理)
```

## 编译示例

```bash
# 编译1D Poisson示例
gcc -o example_poisson_1d \
    fem/examples/example_poisson_1d.c \
    pde/hala_pde.c \
    fem/hala_fem_mesh.c \
    fem/hala_fem_space.c \
    fem/hala_fem_assembly.c \
    fem/hala_fem_postprocess.c \
    -I. -lm

# 运行
./example_poisson_1d
```

## 与现有模块的集成

### 1. 线性代数模块（linalg）
- 使用统一的矩阵和向量接口
- 支持密集和稀疏矩阵运算

### 2. 稀疏矩阵模块（sparse）
- FEM组装生成稀疏矩阵
- 使用CSR/CSC格式存储
- 高效的稀疏矩阵求解器

### 3. 几何模块（geometry）
- 网格生成和处理
- 几何查询和搜索

### 4. 并行模块（accel）
- 并行矩阵组装
- 多线程求解器

## 性能优化

### 1. 并行组装
```c
assembly->parallel_assembly = 1;
assembly->num_threads = 8;
```

### 2. 预计算形函数
- 在初始化时预计算所有积分点的形函数值
- 避免重复计算

### 3. 稀疏矩阵优化
- 使用CSR格式存储
- 预分配内存
- 向量化操作

## 未来扩展

### 短期目标
1. 完成求解器接口实现
2. 添加更多单元类型（P3, Q3等）
3. 实现自适应网格细化
4. 添加更多时间积分方法

### 中期目标
1. 多物理场耦合
2. 非线性问题求解
3. 接触和摩擦
4. 流固耦合

### 长期目标
1. GPU加速
2. 分布式并行
3. 高阶自适应方法
4. 不连续Galerkin方法

## 参考文献

1. **FEniCSx**: https://fenicsproject.org/
2. **deal.II**: https://www.dealii.org/
3. **MFEM**: https://mfem.org/
4. **COMSOL Multiphysics**: https://www.comsol.com/

## 开发计划

详见：`./xunlie/Kimi_Agent_HaLa核心计划/16_HaLa_PDE_FEM_and_Multiphysics_Plan.md`

## 许可证

本模块是HaLa项目的一部分，遵循项目统一的许可证。
