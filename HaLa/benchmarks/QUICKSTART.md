# HaLa性能基准测试 - 快速入门指南

## 5分钟快速开始

### 1. 安装依赖

```bash
cd /f/xunlie/xunlie/backstage-master/HaLa/benchmarks
pip install -r requirements.txt
```

### 2. 运行快速测试

```bash
python quick_benchmark.py
```

这将运行一组精简的基准测试（约2-3分钟），包括：
- BLAS矩阵乘法
- LU和QR分解
- 1D FFT

### 3. 查看结果

测试完成后会生成：
- JSON结果文件: `benchmark_results/benchmark_YYYYMMDD_HHMMSS.json`
- HTML报告: `benchmark_results/quick_report_YYYYMMDD_HHMMSS.html`

在浏览器中打开HTML报告查看可视化结果。

## 运行完整基准测试

### 核心性能基准（推荐）

```bash
python run_benchmarks.py --core --html
```

运行时间：约10-15分钟
包含：BLAS、线性代数、稀疏矩阵、FFT、优化器

### 所有基准测试

```bash
python run_benchmarks.py --all --html
```

运行时间：约30-60分钟
包含：核心性能 + 工程仿真 + 并行性能 + 对比基准

### 特定基准测试

```bash
# 只测试BLAS和线性代数
python run_benchmarks.py --blas --linalg --html

# 只测试FFT和稀疏矩阵
python run_benchmarks.py --fft --sparse --html

# 只测试工程仿真
python run_benchmarks.py --engineering --html
```

## 对比性能

### 1. 建立基线

```bash
# 运行基准测试并保存为基线
python run_benchmarks.py --core
cp benchmark_results/benchmark_*.json baseline.json
```

### 2. 运行新测试

```bash
# 修改代码或配置后运行
python run_benchmarks.py --core
```

### 3. 对比结果

```bash
python compare_results.py baseline.json benchmark_results/benchmark_*.json
```

## 使用API

### 简单示例

```python
from benchmarks.utils.benchmark_runner import BenchmarkRunner
import numpy as np

# 创建运行器
runner = BenchmarkRunner(output_dir='my_results')

# 定义测试函数
def my_test(n):
    A = np.random.randn(n, n)
    B = np.random.randn(n, n)
    return np.dot(A, B)

# 运行测试
runner.run_benchmark(
    name='MyMatMul_1000',
    func=my_test,
    args=[1000],
    warmup=3,
    repeat=10,
    category='MyTests'
)

# 保存结果
runner.save_results()
runner.print_summary()
```

### 使用装饰器

```python
from benchmarks.utils.timer import benchmark
import numpy as np

@benchmark(warmup=3, repeat=10)
def my_function(n):
    A = np.random.randn(n, n)
    return np.linalg.svd(A)

# 运行并获取结果
result = my_function(100)
print(f"Mean time: {result['mean']*1000:.2f}ms")
```

## 常见问题

### Q: 测试运行很慢怎么办？

A: 使用快速测试或减小测试规模：
```bash
python quick_benchmark.py
```

### Q: 如何只测试特定大小的矩阵？

A: 修改基准测试类的sizes参数：
```python
from benchmarks.core import BLASBenchmark

blas = BLASBenchmark()
blas.sizes = [100, 500]  # 只测试这两个大小
benchmarks = blas.get_benchmarks()
```

### Q: 如何在CI/CD中使用？

A: 使用对比工具的回归检测功能：
```bash
python run_benchmarks.py --core
python compare_results.py baseline.json current.json --fail-on-regression
```

### Q: CUDA测试失败？

A: 确保安装了PyTorch并且CUDA可用：
```bash
pip install torch
python -c "import torch; print(torch.cuda.is_available())"
```

### Q: 如何生成性能报告？

A: 使用 `--html` 选项：
```bash
python run_benchmarks.py --all --html
```

## 下一步

- 查看 `README.md` 了解详细文档
- 查看 `examples.py` 学习更多API用法
- 查看 `PROJECT_SUMMARY.md` 了解项目结构
- 修改 `benchmark_config.ini` 自定义配置

## 获取帮助

```bash
# 查看所有选项
python run_benchmarks.py --help

# 查看对比工具选项
python compare_results.py --help
```

## 示例输出

```
Running benchmark: BLAS3_GEMM_n1000... ✓ (12.34ms)
Running benchmark: Linalg_LU_n1000... ✓ (45.67ms)
Running benchmark: FFT_1D_Complex_n4096... ✓ (2.34ms)

============================================================
Benchmark Summary
============================================================
Total tests: 15
Success: 15
Failed: 0
Success rate: 100.0%

By category:
  BLAS_Level3: 3/3 passed
  Linalg_Decomposition: 6/6 passed
  FFT_1D: 6/6 passed

Slowest tests:
  1. Linalg_SVD_n1000: 89.23ms
  2. Linalg_LU_n1000: 45.67ms
  3. BLAS3_GEMM_n1000: 12.34ms
============================================================

Results saved to: benchmark_results/benchmark_20260419_123456.json
HTML report generated: benchmark_results/report_20260419_123456.html
```

开始使用HaLa性能基准测试系统吧！
