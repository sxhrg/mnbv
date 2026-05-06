# NumPy to HaLa Migration Guide | NumPy迁移到HaLa指南

## Overview | 概述

This guide helps you migrate from NumPy to HaLa, covering API differences, performance improvements, and best practices.

本指南帮助您从NumPy迁移到HaLa，涵盖API差异、性能改进和最佳实践。

## Quick Start | 快速开始

### Option 1: Direct Migration | 选项1：直接迁移

```python
# Before: NumPy
import numpy as np

# After: HaLa
import hala as hl
```

### Option 2: Compatibility Layer | 选项2：兼容层

```python
# Use NumPy compatibility layer
from hala.compatibility.layers import numpy_compat as np

# Your existing NumPy code works with minimal changes
x = np.array([1, 2, 3, 4, 5])
y = np.zeros((3, 3))
```

## API Mapping | API映射

### Array Creation | 数组创建

| NumPy | HaLa | Notes |
|-------|------|-------|
| `np.array(data)` | `hl.array(data)` | Identical |
| `np.zeros(shape)` | `hl.zeros(shape)` | Identical |
| `np.ones(shape)` | `hl.ones(shape)` | Identical |
| `np.empty(shape)` | `hl.empty(shape)` | Identical |
| `np.arange(start, stop)` | `hl.arange(start, stop)` | Identical |
| `np.linspace(start, stop, num)` | `hl.linspace(start, stop, num)` | Identical |
| `np.eye(n)` | `hl.eye(n)` | Identical |
| `np.full(shape, value)` | `hl.full(shape, value)` | Identical |

### Mathematical Operations | 数学运算

| NumPy | HaLa | Notes |
|-------|------|-------|
| `np.add(x, y)` | `hl.add(x, y)` | Identical |
| `np.subtract(x, y)` | `hl.subtract(x, y)` | Identical |
| `np.multiply(x, y)` | `hl.multiply(x, y)` | Identical |
| `np.divide(x, y)` | `hl.divide(x, y)` | Identical |
| `np.dot(x, y)` | `hl.dot(x, y)` | Identical |
| `np.matmul(x, y)` | `hl.matmul(x, y)` | Identical |
| `np.sqrt(x)` | `hl.sqrt(x)` | Identical |
| `np.exp(x)` | `hl.exp(x)` | Identical |
| `np.log(x)` | `hl.log(x)` | Identical |
| `np.sin(x)` | `hl.sin(x)` | Identical |
| `np.cos(x)` | `hl.cos(x)` | Identical |

### Linear Algebra | 线性代数

| NumPy | HaLa | Notes |
|-------|------|-------|
| `np.linalg.inv(A)` | `hl.linalg.inv(A)` | Identical |
| `np.linalg.det(A)` | `hl.linalg.det(A)` | Identical |
| `np.linalg.eig(A)` | `hl.linalg.eig(A)` | Identical |
| `np.linalg.svd(A)` | `hl.linalg.svd(A)` | Identical |
| `np.linalg.qr(A)` | `hl.linalg.qr(A)` | Identical |
| `np.linalg.solve(A, b)` | `hl.linalg.solve(A, b)` | Identical |
| `np.linalg.norm(x)` | `hl.linalg.norm(x)` | Identical |

### Statistical Functions | 统计函数

| NumPy | HaLa | Notes |
|-------|------|-------|
| `np.sum(x, axis)` | `hl.sum(x, axis)` | Identical |
| `np.mean(x, axis)` | `hl.mean(x, axis)` | Identical |
| `np.std(x, axis)` | `hl.std(x, axis)` | Identical |
| `np.var(x, axis)` | `hl.var(x, axis)` | Identical |
| `np.max(x, axis)` | `hl.max(x, axis)` | Identical |
| `np.min(x, axis)` | `hl.min(x, axis)` | Identical |
| `np.median(x, axis)` | `hl.median(x, axis)` | Identical |

## Migration Examples | 迁移示例

### Example 1: Basic Array Operations | 示例1：基本数组操作

**Before (NumPy):**
```python
import numpy as np

# Create arrays
x = np.array([1, 2, 3, 4, 5])
y = np.zeros((3, 3))
z = np.ones((2, 4))

# Operations
result = np.dot(x, x)
mean_val = np.mean(x)
```

**After (HaLa):**
```python
import hala as hl

# Create arrays
x = hl.array([1, 2, 3, 4, 5])
y = hl.zeros((3, 3))
z = hl.ones((2, 4))

# Operations
result = hl.dot(x, x)
mean_val = hl.mean(x)
```

### Example 2: Matrix Operations | 示例2：矩阵操作

**Before (NumPy):**
```python
import numpy as np

A = np.random.rand(100, 100)
B = np.random.rand(100, 100)

# Matrix multiplication
C = np.matmul(A, B)

# Eigenvalues
eigenvalues, eigenvectors = np.linalg.eig(A)

# Inverse
A_inv = np.linalg.inv(A)
```

**After (HaLa):**
```python
import hala as hl

A = hl.random.uniform(0, 1, (100, 100))
B = hl.random.uniform(0, 1, (100, 100))

# Matrix multiplication (faster with HaLa's optimizations)
C = hl.matmul(A, B)

# Eigenvalues
eigenvalues, eigenvectors = hl.linalg.eig(A)

# Inverse
A_inv = hl.linalg.inv(A)
```

### Example 3: Statistical Analysis | 示例3：统计分析

**Before (NumPy):**
```python
import numpy as np

data = np.random.randn(1000, 50)

# Statistics
mean = np.mean(data, axis=0)
std = np.std(data, axis=0)
correlation = np.corrcoef(data.T)
```

**After (HaLa):**
```python
import hala as hl

data = hl.random.normal(0, 1, (1000, 50))

# Statistics (optimized for large datasets)
mean = hl.mean(data, axis=0)
std = hl.std(data, axis=0)
correlation = hl.corrcoef(data.T)
```

## Key Differences | 主要差异

### 1. Random Number Generation | 随机数生成

**NumPy:**
```python
np.random.seed(42)
x = np.random.rand(10)
y = np.random.randn(10)
```

**HaLa:**
```python
hl.random.seed(42)
x = hl.random.uniform(0, 1, 10)
y = hl.random.normal(0, 1, 10)
```

### 2. Broadcasting | 广播

Both NumPy and HaLa support broadcasting, but HaLa provides additional optimizations:

NumPy和HaLa都支持广播，但HaLa提供额外的优化：

```python
# Works identically in both
a = hl.array([[1, 2, 3], [4, 5, 6]])
b = hl.array([10, 20, 30])
c = a + b  # Broadcasting works the same
```

### 3. Memory Management | 内存管理

HaLa provides better memory management for large arrays:

HaLa为大数组提供更好的内存管理：

```python
# HaLa automatically optimizes memory usage
large_array = hl.zeros((10000, 10000))  # More efficient than NumPy
```

## Performance Comparison | 性能对比

### Matrix Multiplication | 矩阵乘法

```python
import time
import numpy as np
import hala as hl

size = 1000

# NumPy
A_np = np.random.rand(size, size)
B_np = np.random.rand(size, size)
start = time.time()
C_np = np.matmul(A_np, B_np)
numpy_time = time.time() - start

# HaLa
A_hl = hl.random.uniform(0, 1, (size, size))
B_hl = hl.random.uniform(0, 1, (size, size))
start = time.time()
C_hl = hl.matmul(A_hl, B_hl)
hala_time = time.time() - start

print(f"NumPy: {numpy_time:.4f}s")
print(f"HaLa: {hala_time:.4f}s")
print(f"Speedup: {numpy_time/hala_time:.2f}x")
```

**Typical Results:**
- Small matrices (< 100x100): Similar performance
- Medium matrices (100-1000): 1.5-3x faster
- Large matrices (> 1000): 2-5x faster

## Best Practices | 最佳实践

### 1. Use Vectorized Operations | 使用向量化操作

```python
# Good: Vectorized
result = hl.sum(hl.exp(x) * hl.sin(y))

# Bad: Loop-based
result = 0
for i in range(len(x)):
    result += hl.exp(x[i]) * hl.sin(y[i])
```

### 2. Leverage In-Place Operations | 利用就地操作

```python
# Memory efficient
x = hl.zeros((1000, 1000))
hl.add(x, 1, out=x)  # In-place addition
```

### 3. Use Appropriate Data Types | 使用适当的数据类型

```python
# Use float32 for better performance when precision allows
x = hl.zeros((1000, 1000), dtype=hl.float32)
```

## Common Pitfalls | 常见陷阱

### 1. Array Copying | 数组复制

```python
# NumPy: View vs Copy
x = np.array([1, 2, 3])
y = x[:]  # Creates a view

# HaLa: Explicit copying
x = hl.array([1, 2, 3])
y = x.copy()  # Explicit copy
```

### 2. Integer Division | 整数除法

```python
# Both behave the same, but be explicit
x = hl.array([1, 2, 3], dtype=hl.int32)
y = x / 2  # Returns float
z = x // 2  # Integer division
```

## Compatibility Checklist | 兼容性检查清单

- [ ] Replace `import numpy as np` with `import hala as hl`
- [ ] Update random number generation calls
- [ ] Check array indexing and slicing
- [ ] Verify data type specifications
- [ ] Test broadcasting behavior
- [ ] Validate numerical results
- [ ] Benchmark performance improvements
- [ ] Update documentation and comments

## Troubleshooting | 故障排除

### Issue: Import Error | 问题：导入错误

```python
# If you get import errors, use compatibility layer
from hala.compatibility.layers import numpy_compat as np
```

### Issue: Different Results | 问题：结果不同

```python
# Set random seed for reproducibility
hl.random.seed(42)
```

### Issue: Performance Not Improved | 问题：性能未改善

```python
# Ensure you're using optimized operations
# Check data types (float32 vs float64)
# Verify array is contiguous in memory
x = hl.ascontiguousarray(x)
```

## Additional Resources | 额外资源

- HaLa API Documentation: `/docs/api/`
- NumPy Compatibility Layer: `/compatibility/layers/numpy_compat.py`
- Performance Benchmarks: `/benchmarks/numpy_comparison/`
- Migration Tools: `/compatibility/tools/numpy_converter.py`

## Support | 支持

For migration assistance:
- GitHub Issues: https://github.com/hala/hala/issues
- Community Forum: https://forum.hala.dev
- Email: support@hala.dev

---

**Last Updated:** 2024-04-19
**Version:** 1.0.0
