# HaLa PDE/FEM 快速入门指南

## 目录
1. [安装和编译](#安装和编译)
2. [基本概念](#基本概念)
3. [第一个例子](#第一个例子)
4. [API参考](#api参考)
5. [常见问题](#常见问题)

## 安装和编译

### 前置要求
- C编译器（GCC 7+ 或 Clang 6+）
- CMake 3.15+
- 数学库（libm）

### 编译步骤

```bash
cd /path/to/HaLa/csrc/fem
mkdir build
cd build
cmake ..
make
```

### 编译选项

```bash
# 编译示例程序
cmake -DBUILD_EXAMPLES=ON ..

# 编译测试程序
cmake -DBUILD_TESTS=ON ..

# 调试模式
cmake -DCMAKE_BUILD_TYPE=Debug ..

# 发布模式（优化）
cmake -DCMAKE_BUILD_TYPE=Release ..
```

### 运行示例

```bash
# 1D Poisson方程
./example_poisson_1d

# 2D热传导方程
./example_heat_2d

# 3D线性弹性
./example_elasticity_3d
```

## 基本概念

### 1. 有限元方法流程

```
网格生成 → 有限元空间 → 矩阵组装 → 边界条件 → 求解 → 后处理
```

### 2. 核心数据结构

#### 网格（Mesh）
```c
typedef struct hala_fem_mesh_t {
    int32_t spatial_dim;        // 空间维度（1/2/3）
    int32_t num_vertices;       // 顶点数
    int32_t num_elements;       // 单元数
    hala_array_t* vertices;     // 顶点坐标
    hala_array_t* elements;     // 单元连接关系
} hala_fem_mesh_t;
```

#### 有限元空间（FE Space）
```c
typedef struct hala_fem_space_t {
    hala_fem_mesh_t* mesh;           // 网格
    hala_fem_element_type_t element_type;  // 单元类型
    int32_t num_dofs;                // 自由度总数
    int32_t dofs_per_node;           // 每节点自由度数
} hala_fem_space_t;
```

#### PDE问题（PDE Problem）
```c
typedef struct hala_pde_problem_t {
    hala_pde_type_t type;            // PDE类型
    int32_t spatial_dim;             // 空间维度
    int32_t num_equations;           // 方程数
    hala_boundary_condition_t* boundary_conditions;  // 边界条件
    hala_initial_condition_t* initial_condition;     // 初始条件
} hala_pde_problem_t;
```

## 第一个例子

### 问题描述

求解1D Poisson方程：
```
-u''(x) = f(x),  x ∈ [0,1]
u(0) = 0,  u(1) = 0
```

其中 f(x) = 2，精确解为 u(x) = x(1-x)。

### 完整代码

```c
#include "pde/hala_pde.h"
#include "fem/hala_fem.h"
#include <stdio.h>

int main() {
    // 1. 创建网格
    hala_fem_mesh_t* mesh;
    hala_fem_mesh_create_1d(10, 0.0, 1.0, 
                            HALA_FEM_ELEMENT_P1_1D, &mesh);
    
    // 2. 创建有限元空间
    hala_fem_space_t* space;
    hala_fem_space_create(mesh, HALA_FEM_ELEMENT_P1_1D, 1, &space);
    
    // 3. 创建PDE问题
    hala_pde_problem_t* pde;
    hala_pde_problem_create(HALA_PDE_ELLIPTIC, 1, 1, &pde);
    
    // 4. 设置边界条件
    hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 0, NULL, NULL);
    hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 1, NULL, NULL);
    
    // 5. 创建积分规则
    hala_fem_quadrature_data_t* quad;
    hala_fem_quadrature_create(HALA_FEM_ELEMENT_P1_1D, 
                               HALA_FEM_QUAD_GAUSS_2, &quad);
    
    // 6. 创建组装上下文
    hala_fem_assembly_t* assembly;
    hala_fem_assembly_create(space, quad, &assembly);
    
    // 7. 组装系统矩阵
    hala_fem_assemble_stiffness_matrix(assembly, NULL);
    hala_fem_assemble_rhs_vector(assembly, NULL);
    
    // 8. 求解线性系统
    hala_array_t* solution;
    hala_fem_solve_linear_system(assembly, solution);
    
    // 9. 导出结果
    hala_fem_export_vtk(space, solution, "solution.vtk");
    
    // 10. 清理
    hala_fem_assembly_destroy(assembly);
    hala_fem_quadrature_destroy(quad);
    hala_pde_problem_destroy(pde);
    hala_fem_space_destroy(space);
    hala_fem_mesh_destroy(mesh);
    
    return 0;
}
```

### 编译和运行

```bash
gcc -o my_first_fem my_first_fem.c \
    -I/path/to/HaLa/csrc \
    -L/path/to/HaLa/csrc/fem/build \
    -lhala_fem -lhala_pde -lm

./my_first_fem
```

## API参考

### 网格API

#### 创建1D网格
```c
hala_status_t hala_fem_mesh_create_1d(
    int32_t num_elements,
    double x_min,
    double x_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh);
```

#### 创建2D矩形网格
```c
hala_status_t hala_fem_mesh_create_2d_rectangle(
    int32_t nx, int32_t ny,
    double x_min, double x_max,
    double y_min, double y_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh);
```

#### 创建3D长方体网格
```c
hala_status_t hala_fem_mesh_create_3d_box(
    int32_t nx, int32_t ny, int32_t nz,
    double x_min, double x_max,
    double y_min, double y_max,
    double z_min, double z_max,
    hala_fem_element_type_t element_type,
    hala_fem_mesh_t** mesh);
```

### 有限元空间API

#### 创建有限元空间
```c
hala_status_t hala_fem_space_create(
    hala_fem_mesh_t* mesh,
    hala_fem_element_type_t element_type,
    int32_t dofs_per_node,
    hala_fem_space_t** space);
```

### PDE问题API

#### 创建PDE问题
```c
hala_status_t hala_pde_problem_create(
    hala_pde_type_t type,
    int32_t spatial_dim,
    int32_t num_equations,
    hala_pde_problem_t** problem);
```

#### 添加边界条件
```c
hala_status_t hala_pde_add_boundary_condition(
    hala_pde_problem_t* problem,
    hala_bc_type_t type,
    int32_t boundary_id,
    const hala_array_t* values,
    const double* coefficients);
```

#### 设置时间参数
```c
hala_status_t hala_pde_set_time_parameters(
    hala_pde_problem_t* problem,
    double t_start,
    double t_end,
    double dt,
    hala_time_scheme_t scheme);
```

### 组装API

#### 组装刚度矩阵
```c
hala_status_t hala_fem_assemble_stiffness_matrix(
    hala_fem_assembly_t* assembly,
    const hala_array_t* diffusion_coeff);
```

#### 组装质量矩阵
```c
hala_status_t hala_fem_assemble_mass_matrix(
    hala_fem_assembly_t* assembly,
    const hala_array_t* density);
```

#### 组装载荷向量
```c
hala_status_t hala_fem_assemble_rhs_vector(
    hala_fem_assembly_t* assembly,
    const hala_array_t* source_term);
```

### 后处理API

#### 计算L2误差
```c
hala_status_t hala_fem_compute_error_l2(
    const hala_fem_space_t* space,
    const hala_array_t* numerical_solution,
    const hala_array_t* exact_solution,
    double* error);
```

#### 导出VTK文件
```c
hala_status_t hala_fem_export_vtk(
    const hala_fem_space_t* space,
    const hala_array_t* solution,
    const char* filename);
```

## 常见问题

### Q1: 如何选择单元类型？

**A:** 
- **P1元素**：线性，简单快速，适合初步计算
- **P2元素**：二次，精度更高，适合需要高精度的问题
- **Q1元素**：双线性，适合结构化网格
- **Q2元素**：双二次，高精度结构化网格

### Q2: 如何设置边界条件？

**A:** 边界条件类型：
- `HALA_BC_DIRICHLET`：固定值边界条件
- `HALA_BC_NEUMANN`：通量边界条件
- `HALA_BC_ROBIN`：混合边界条件

示例：
```c
// Dirichlet: u = 0 on boundary 0
hala_pde_add_boundary_condition(pde, HALA_BC_DIRICHLET, 0, NULL, NULL);

// Neumann: du/dn = 1 on boundary 1
hala_array_t* flux_values = ...; // 设置通量值
hala_pde_add_boundary_condition(pde, HALA_BC_NEUMANN, 1, flux_values, NULL);

// Robin: a*u + b*du/dn = g
double coeffs[2] = {1.0, 0.5};  // a=1.0, b=0.5
hala_pde_add_boundary_condition(pde, HALA_BC_ROBIN, 2, g_values, coeffs);
```

### Q3: 如何处理时间相关问题？

**A:** 使用时间积分方法：
```c
// 设置时间参数
hala_pde_set_time_parameters(pde, 
    0.0,    // t_start
    1.0,    // t_end
    0.01,   // dt
    HALA_TIME_CRANK_NICOLSON);  // 时间格式

// 求解瞬态问题
hala_array_t** solution_history;
int32_t num_steps;
hala_pde_solve_transient(pde, &solution_history, &num_steps);
```

### Q4: 如何可视化结果？

**A:** 导出VTK格式，使用ParaView查看：
```c
hala_fem_export_vtk(space, solution, "result.vtk");
```

然后在ParaView中打开`result.vtk`文件。

### Q5: 如何启用并行组装？

**A:** 
```c
assembly->parallel_assembly = 1;
assembly->num_threads = 8;  // 使用8个线程
```

### Q6: 支持哪些求解器？

**A:** 当前版本通过linalg/sparse模块支持：
- 直接求解器（LU分解）
- 迭代求解器（CG, GMRES）
- 预条件器（Jacobi, ILU）

### Q7: 如何计算误差？

**A:** 
```c
// L2范数误差
double l2_error;
hala_fem_compute_error_l2(space, numerical_sol, exact_sol, &l2_error);

// H1半范数误差
double h1_error;
hala_fem_compute_error_h1(space, numerical_sol, exact_sol, &h1_error);
```

### Q8: 内存管理注意事项

**A:** 
- 所有`create`函数都需要对应的`destroy`函数
- 按照创建的逆序销毁对象
- 使用完毕后及时释放内存

```c
// 创建顺序
mesh → space → pde → quadrature → assembly

// 销毁顺序（逆序）
assembly → quadrature → pde → space → mesh
```

## 下一步

- 查看完整示例：`examples/`目录
- 阅读详细文档：`README.md`
- 查看开发计划：`16_HaLa_PDE_FEM_and_Multiphysics_Plan.md`
- 参与开发：提交Issue或Pull Request

## 联系方式

如有问题或建议，请联系HaLa开发团队。
