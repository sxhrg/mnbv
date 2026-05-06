# HaLa Performance Benchmark Suite

完整的性能基准测试系统，用于评估HaLa科学计算库的性能。

## 功能特性

### 核心性能基准
- **BLAS操作** (Level 1/2/3)
  - Level 1: 向量操作 (AXPY, DOT, NRM2)
  - Level 2: 矩阵-向量操作 (GEMV, GER)
  - Level 3: 矩阵-矩阵操作 (GEMM, SYMM)

- **线性代数**
  - 矩阵分解 (LU, QR, Cholesky, SVD)
  - 线性系统求解
  - 特征值问题

- **稀疏矩阵**
  - SpMV操作 (CSR, CSC格式)
  - 稀疏求解器 (CG, GMRES, BiCGSTAB)
  - 稀疏分解

- **FFT**
  - 1D/2D/3D FFT
  - 复数和实数FFT
  - 逆FFT

- **优化器**
  - 无约束优化 (BFGS, L-BFGS-B, CG, Nelder-Mead)
  - 约束优化 (SLSQP, Trust-constr)
  - 最小二乘

### 工程仿真基准
- **CFD** (计算流体力学)
  - 对流扩散方程
  - Navier-Stokes方程
  - 激波管问题

- **电磁场**
  - FDTD方法
  - 静电场 (泊松/拉普拉斯方程)
  - 静磁场

- **FEM** (有限元)
  - 1D/2D泊松方程
  - 弹性问题
  - 装配过程

### 并行性能基准
- **OpenMP扩展性**
  - 矩阵乘法扩展性
  - 向量操作扩展性
  - 归约操作扩展性

- **CUDA性能**
  - GPU矩阵乘法
  - GPU向量操作
  - CPU-GPU数据传输

- **分布式计算**
  - 数据并行
  - 模型并行

### 对比基准
- **NumPy对比**
  - 基础操作
  - 线性代数
  - 统计操作

- **SciPy对比**
  - 线性代数
  - 稀疏矩阵
  - 优化
  - FFT

- **MATLAB对比**
  - 矩阵操作
  - 线性代数

## 安装依赖

```bash
pip install numpy scipy psutil
```

可选依赖：
```bash
# CUDA支持
pip install torch

# MATLAB支持
pip install matlabengine
```

## 使用方法

### 运行所有基准测试
```bash
python run_benchmarks.py --all --html
```

### 运行特定类别
```bash
# 核心性能基准
python run_benchmarks.py --core

# 工程仿真基准
python run_benchmarks.py --engineering

# 并行性能基准
python run_benchmarks.py --parallel

# 对比基准
python run_benchmarks.py --comparison
```

### 运行特定基准
```bash
# BLAS和线性代数
python run_benchmarks.py --blas --linalg

# FFT和稀疏矩阵
python run_benchmarks.py --fft --sparse

# CFD和FEM
python run_benchmarks.py --cfd --fem
```

### 指定输出目录
```bash
python run_benchmarks.py --all --output-dir ./my_results
```

## 输出结果

### JSON结果文件
基准测试结果保存为JSON格式，包含：
- 系统信息（CPU、内存、GPU等）
- 每个测试的详细统计（均值、标准差、最小值、最大值等）
- 测试摘要

示例：
```json
{
  "session_id": "20260419_123456",
  "timestamp": "2026-04-19T12:34:56",
  "system_info": {
    "cpu": {...},
    "memory": {...},
    "gpu": {...}
  },
  "results": [
    {
      "name": "BLAS3_GEMM_n1000",
      "category": "BLAS_Level3",
      "status": "success",
      "stats": {
        "mean": 0.0123,
        "std": 0.0005,
        "min": 0.0118,
        "max": 0.0135
      }
    }
  ]
}
```

### HTML报告
使用 `--html` 选项生成可视化HTML报告，包含：
- 系统信息表格
- 测试摘要
- 性能图表
- 详细结果表格

## 自定义基准测试

### 添加新的基准测试

1. 创建基准测试类：
```python
from typing import List, Dict, Any

class MyBenchmark:
    def get_benchmarks(self) -> List[Dict[str, Any]]:
        return [{
            'name': 'MyTest',
            'func': self._my_test,
            'args': [100],
            'category': 'MyCategory',
            'metadata': {'size': 100},
        }]
    
    def _my_test(self, n: int):
        # 实现测试逻辑
        pass
```

2. 在 `run_benchmarks.py` 中导入并使用：
```python
from benchmarks.my_module import MyBenchmark

all_benchmarks.extend(MyBenchmark().get_benchmarks())
```

### 使用BenchmarkRunner API

```python
from benchmarks.utils.benchmark_runner import BenchmarkRunner

runner = BenchmarkRunner(output_dir='results')

# 运行单个基准测试
result = runner.run_benchmark(
    name='MyTest',
    func=my_function,
    warmup=3,
    repeat=10,
    category='MyCategory'
)

# 保存结果
runner.save_results()

# 打印摘要
runner.print_summary()
```

## 性能分析

### 查看最慢的测试
```python
from pathlib import Path
import json

# 加载结果
with open('benchmark_results/benchmark_20260419_123456.json') as f:
    data = json.load(f)

# 按时间排序
results = [r for r in data['results'] if r['status'] == 'success']
results.sort(key=lambda x: x['stats']['mean'], reverse=True)

# 显示前10个最慢的测试
for i, r in enumerate(results[:10], 1):
    print(f"{i}. {r['name']}: {r['stats']['mean']*1000:.2f}ms")
```

### 对比不同运行
```python
# 加载两次运行的结果
with open('results1.json') as f:
    data1 = json.load(f)
with open('results2.json') as f:
    data2 = json.load(f)

# 对比性能
for r1 in data1['results']:
    r2 = next((r for r in data2['results'] if r['name'] == r1['name']), None)
    if r2 and r1['status'] == 'success' and r2['status'] == 'success':
        speedup = r1['stats']['mean'] / r2['stats']['mean']
        print(f"{r1['name']}: {speedup:.2f}x")
```

## 性能回归检测

基准测试系统可用于CI/CD流程中的性能回归检测：

```bash
# 运行基准测试
python run_benchmarks.py --all

# 对比基线结果
python compare_results.py baseline.json current.json --threshold 0.1
```

## 最佳实践

1. **预热**：每个测试默认预热3次，确保缓存和JIT编译完成
2. **重复测试**：每个测试默认重复10次，取平均值
3. **系统负载**：运行基准测试时关闭其他应用程序
4. **固定频率**：禁用CPU频率调节以获得稳定结果
5. **多次运行**：多次运行基准测试以验证结果稳定性

## 故障排除

### CUDA测试失败
- 确保安装了PyTorch：`pip install torch`
- 检查CUDA是否可用：`python -c "import torch; print(torch.cuda.is_available())"`

### MATLAB测试失败
- 确保安装了MATLAB Engine：`pip install matlabengine`
- 检查MATLAB是否在PATH中

### 内存不足
- 减小测试规模：修改各基准测试类中的 `sizes` 参数
- 运行部分测试：使用特定的命令行选项

## 贡献

欢迎贡献新的基准测试！请确保：
1. 遵循现有代码风格
2. 添加适当的文档
3. 测试新的基准测试
4. 更新README

## 许可证

与HaLa项目相同的许可证。
