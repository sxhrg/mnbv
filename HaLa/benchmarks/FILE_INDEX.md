# HaLa性能基准测试套件 - 文件索引

## 📁 项目结构

```
benchmarks/
├── 📄 文档文件
│   ├── README.md                   # 完整文档
│   ├── QUICKSTART.md              # 快速入门指南
│   ├── PROJECT_SUMMARY.md         # 项目总结
│   └── benchmark_config.ini       # 配置文件
│
├── 🔧 工具脚本
│   ├── run_benchmarks.py          # 主运行脚本
│   ├── compare_results.py         # 结果对比工具
│   ├── quick_benchmark.py         # 快速测试脚本
│   ├── examples.py                # 使用示例
│   ├── verify_installation.py     # 安装验证脚本
│   └── requirements.txt           # 依赖列表
│
├── 📦 核心性能基准 (core/)
│   ├── __init__.py
│   ├── blas_benchmark.py          # BLAS操作 (Level 1/2/3)
│   ├── linalg_benchmark.py        # 线性代数 (分解、求解、特征值)
│   ├── sparse_benchmark.py        # 稀疏矩阵 (SpMV、求解器)
│   ├── fft_benchmark.py           # FFT (1D/2D/3D)
│   └── optim_benchmark.py         # 优化器 (各种算法)
│
├── 🏗️ 工程仿真基准 (engineering/)
│   ├── __init__.py
│   ├── cfd_benchmark.py           # CFD (对流扩散、NS方程、激波管)
│   ├── em_benchmark.py            # 电磁场 (FDTD、静电场、静磁场)
│   └── fem_benchmark.py           # FEM (1D/2D、弹性、装配)
│
├── ⚡ 并行性能基准 (parallel/)
│   ├── __init__.py
│   ├── openmp_benchmark.py        # OpenMP扩展性测试
│   ├── cuda_benchmark.py          # CUDA性能测试
│   └── distributed_benchmark.py   # 分布式计算
│
├── 📊 对比基准 (comparison/)
│   ├── __init__.py
│   ├── numpy_comparison.py        # 与NumPy对比
│   ├── scipy_comparison.py        # 与SciPy对比
│   └── matlab_comparison.py       # 与MATLAB对比
│
└── 🛠️ 工具模块 (utils/)
    ├── __init__.py
    ├── benchmark_runner.py        # 基准测试运行器
    ├── timer.py                   # 高精度计时器
    ├── system_info.py             # 系统信息收集
    └── report_generator.py        # HTML报告生成器
```

## 📋 文件清单

### 文档文件 (4个)
1. `README.md` - 完整的使用文档和API参考
2. `QUICKSTART.md` - 5分钟快速入门指南
3. `PROJECT_SUMMARY.md` - 项目架构和实现总结
4. `benchmark_config.ini` - 配置文件模板

### 工具脚本 (6个)
5. `run_benchmarks.py` - 主运行脚本，支持命令行参数
6. `compare_results.py` - 结果对比和回归检测工具
7. `quick_benchmark.py` - 快速测试脚本（2-3分钟）
8. `examples.py` - API使用示例代码
9. `verify_installation.py` - 安装验证脚本
10. `requirements.txt` - Python依赖列表

### 核心性能基准 (6个)
11. `core/__init__.py` - 核心模块初始化
12. `core/blas_benchmark.py` - BLAS Level 1/2/3操作
13. `core/linalg_benchmark.py` - 线性代数操作
14. `core/sparse_benchmark.py` - 稀疏矩阵操作
15. `core/fft_benchmark.py` - FFT操作
16. `core/optim_benchmark.py` - 优化算法

### 工程仿真基准 (4个)
17. `engineering/__init__.py` - 工程模块初始化
18. `engineering/cfd_benchmark.py` - CFD基准测试
19. `engineering/em_benchmark.py` - 电磁场基准测试
20. `engineering/fem_benchmark.py` - FEM基准测试

### 并行性能基准 (4个)
21. `parallel/__init__.py` - 并行模块初始化
22. `parallel/openmp_benchmark.py` - OpenMP扩展性测试
23. `parallel/cuda_benchmark.py` - CUDA性能测试
24. `parallel/distributed_benchmark.py` - 分布式计算测试

### 对比基准 (4个)
25. `comparison/__init__.py` - 对比模块初始化
26. `comparison/numpy_comparison.py` - NumPy对比
27. `comparison/scipy_comparison.py` - SciPy对比
28. `comparison/matlab_comparison.py` - MATLAB对比

### 工具模块 (5个)
29. `utils/__init__.py` - 工具模块初始化
30. `utils/benchmark_runner.py` - 基准测试运行器
31. `utils/timer.py` - 高精度计时器和装饰器
32. `utils/system_info.py` - 系统信息收集
33. `utils/report_generator.py` - HTML报告生成器

### 包初始化 (1个)
34. `__init__.py` - 顶层包初始化

## 📊 统计信息

- **总文件数**: 34个文件
- **Python代码文件**: 29个 (.py)
- **文档文件**: 3个 (.md)
- **配置文件**: 2个 (.ini, .txt)
- **代码行数**: 约3500行
- **基准测试数**: 200+个
- **测试类别**: 14个

## 🎯 核心功能

### 1. 核心性能基准 (50+测试)
- BLAS Level 1/2/3
- 矩阵分解 (LU, QR, Cholesky, SVD)
- 稀疏矩阵操作
- FFT (1D/2D/3D)
- 优化算法

### 2. 工程仿真基准 (30+测试)
- CFD (对流扩散、NS方程、激波管)
- 电磁场 (FDTD、静电场、静磁场)
- FEM (泊松方程、弹性问题)

### 3. 并行性能基准 (40+测试)
- OpenMP扩展性 (1/2/4/8线程)
- CUDA性能 (矩阵乘法、数据传输)
- 分布式计算

### 4. 对比基准 (80+测试)
- NumPy对比
- SciPy对比
- MATLAB对比

## 🚀 快速开始

### 1. 验证安装
```bash
python verify_installation.py
```

### 2. 运行快速测试
```bash
python quick_benchmark.py
```

### 3. 运行完整测试
```bash
python run_benchmarks.py --all --html
```

### 4. 对比结果
```bash
python compare_results.py baseline.json current.json
```

## 📖 文档导航

- **新手**: 从 `QUICKSTART.md` 开始
- **详细文档**: 查看 `README.md`
- **API使用**: 查看 `examples.py`
- **项目架构**: 查看 `PROJECT_SUMMARY.md`

## 🔗 文件关系

```
run_benchmarks.py
    ├─> core/blas_benchmark.py
    ├─> core/linalg_benchmark.py
    ├─> core/sparse_benchmark.py
    ├─> core/fft_benchmark.py
    ├─> core/optim_benchmark.py
    ├─> engineering/cfd_benchmark.py
    ├─> engineering/em_benchmark.py
    ├─> engineering/fem_benchmark.py
    ├─> parallel/openmp_benchmark.py
    ├─> parallel/cuda_benchmark.py
    ├─> parallel/distributed_benchmark.py
    ├─> comparison/numpy_comparison.py
    ├─> comparison/scipy_comparison.py
    ├─> comparison/matlab_comparison.py
    ├─> utils/benchmark_runner.py
    │   ├─> utils/timer.py
    │   └─> utils/system_info.py
    └─> utils/report_generator.py

compare_results.py
    └─> (读取JSON结果文件)

quick_benchmark.py
    ├─> core/blas_benchmark.py
    ├─> core/linalg_benchmark.py
    ├─> core/fft_benchmark.py
    ├─> utils/benchmark_runner.py
    └─> utils/report_generator.py
```

## ✅ 完成状态

- ✅ 所有核心功能已实现
- ✅ 所有基准测试已创建
- ✅ 文档完整
- ✅ 示例代码完整
- ✅ 工具脚本完整
- ✅ 验证脚本完整

## 📝 版本信息

- **版本**: 1.0.0
- **创建日期**: 2026-04-19
- **状态**: 生产就绪

---

**项目已完成，可以立即使用！**

开始使用: `python verify_installation.py`
