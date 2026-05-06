# HaLa 测试套件快速入门

## 5分钟快速开始

### 1. 编译所有测试

```bash
cd /f/xunlie/xunlie/backstage-master/HaLa/csrc/tests
make
```

### 2. 运行快速测试

```bash
make run-quick
```

### 3. 运行完整测试套件

```bash
make run
```

## 测试分类

### 核心模块测试
```bash
make run-core
```
包含：数值计算、线性代数、稀疏矩阵、ODE求解器、优化器、统计分析

### 工程仿真测试
```bash
make run-engineering
```
包含：GIS、CFD、电磁场、电路仿真

### 算法库测试
```bash
make run-algorithms
```
包含：图算法

### 系统测试
```bash
make run-system
```
包含：集成测试、性能回归测试、内存泄漏测试

## 常用命令

```bash
# 查看帮助
make help

# 编译并运行所有测试
make run

# 调试模式编译
make debug

# 使用sanitizer
make sanitize

# 清理构建
make clean

# 查看配置
make config
```

## 使用Shell脚本

```bash
# 赋予执行权限
chmod +x run_all_tests.sh

# 运行所有测试（包括内存检查）
./run_all_tests.sh
```

## 测试文件说明

| 文件 | 描述 | 测试数量 |
|------|------|---------|
| test_numerical_computing.cpp | 数值计算基础 | 9 |
| test_linear_algebra.cpp | 线性代数算法 | 11 |
| test_sparse_matrix.cpp | 稀疏矩阵操作 | 10 |
| test_ode_solvers.cpp | 常微分方程求解 | 11 |
| test_optimization.cpp | 优化算法 | 13 |
| test_statistics.cpp | 统计分析 | 20 |
| test_gis_module.cpp | 地理信息系统 | 11 |
| test_cfd_module.cpp | 计算流体力学 | 16 |
| test_electromagnetics.cpp | 电磁场计算 | 20 |
| test_circuit_simulation.cpp | 电路仿真 | 21 |
| test_graph_algorithms.cpp | 图算法 | 11 |
| test_integration.cpp | 集成测试 | 11 |
| test_performance_regression.cpp | 性能测试 | 13 |
| test_memory_leaks.cpp | 内存泄漏检测 | 18 |

## 预期输出示例

```
========================================
  HaLa Test Framework
========================================
Running 9 tests

[Suite] NumericalComputing
  [TEST] ArrayCreation ... PASSED (0.05 ms)
  [TEST] ArrayArithmetic ... PASSED (0.03 ms)
  [TEST] VectorDotProduct ... PASSED (0.02 ms)
  [Summary] NumericalComputing: 9 passed

========================================
  Test Results
========================================
Total:  9 tests
Passed: 9
Failed: 0
Time:   2.50 ms
========================================
```

## 故障排除

### 编译失败
```bash
# 检查编译器
which g++

# 检查C++版本
g++ --version

# 应该是C++14或更高
```

### 测试失败
```bash
# 运行单个测试查看详细信息
./build/test_numerical_computing

# 使用调试模式
make debug
./build/test_numerical_computing
```

### 权限问题
```bash
# 赋予脚本执行权限
chmod +x run_all_tests.sh
```

## 下一步

- 查看 [TEST_FRAMEWORK_README.md](TEST_FRAMEWORK_README.md) 了解测试框架详情
- 查看 [TEST_SUITE_SUMMARY.md](TEST_SUITE_SUMMARY.md) 了解完整测试覆盖
- 查看 [IMPLEMENTATION_SUMMARY.md](IMPLEMENTATION_SUMMARY.md) 了解实现细节

## 需要帮助？

```bash
# 查看Makefile帮助
make help

# 查看测试框架文档
cat TEST_FRAMEWORK_README.md
```
