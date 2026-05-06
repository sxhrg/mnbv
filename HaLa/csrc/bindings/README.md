# HaLa Python Bindings

完整的Python绑定，提供NumPy兼容的高性能科学计算接口。

## 特性

### 核心功能
- **零拷贝NumPy集成** - 高效的数组转换
- **类型提示** - 完整的类型注解支持
- **异常处理** - Python风格的错误处理
- **文档字符串** - 详细的API文档

### 模块

#### 核心模块 (`hala.core`)
- 多维数组操作
- 广播机制
- 逐元素运算
- 归约操作

#### 线性代数 (`hala.linalg`)
- 矩阵分解 (LU, QR, Cholesky, SVD, Eigen)
- 线性系统求解
- 矩阵运算 (逆、行列式、范数)
- 工作空间预算管理

#### 稀疏矩阵 (`hala.sparse`)
- COO, CSR, CSC, BSR格式
- 稀疏矩阵运算
- 稀疏线性系统求解

#### ODE求解器 (`hala.ode`)
- Runge-Kutta方法 (RK23, RK45, DOPRI5)
- 刚性求解器 (BDF, Adams)
- 自适应步长控制
- 事件检测

#### 优化 (`hala.optim`)
- 无约束优化 (BFGS, L-BFGS, CG)
- 约束优化
- 根查找
- 最小二乘

#### 特殊函数 (`hala.special`)
- Gamma函数族
- 误差函数
- Bessel函数
- 椭圆积分

#### 统计 (`hala.stats`)
- 描述统计
- 概率分布
- 假设检验
- 相关性分析

#### 信号处理 (`hala.signal`)
- 卷积
- 窗函数
- 滤波器设计

#### 图像处理 (`hala.image`)
- 滤波 (高斯模糊, Sobel)
- 几何变换
- 形态学操作

#### FFT (`hala.fft`)
- 1D/2D FFT
- 实数FFT
- 频率计算

#### 机器学习 (`hala.ml`)
- 线性模型
- 决策树
- 集成方法
- 聚类

## 安装

### 从源码构建

```bash
# 安装依赖
pip install numpy scipy pybind11 cmake ninja

# 构建并安装
cd HaLa
pip install -e .

# 或使用setup.py
python setup.py build_ext --inplace
python setup.py install
```

### 使用pip (发布后)

```bash
pip install hala
```

## 快速开始

### 基础数组操作

```python
import hala as hl
import numpy as np

# 创建数组
a = hl.array([1, 2, 3, 4, 5])
b = hl.zeros((3, 3))
c = hl.eye(4)

# NumPy互操作
np_array = np.random.randn(100, 100)
hala_array = hl.array(np_array)
back_to_numpy = hala_array.numpy()

# 数学运算
x = hl.linspace(0, 2*np.pi, 100)
y = hl.sin(x)
z = hl.exp(x) * hl.cos(x)

# 归约
total = hl.sum(x)
average = hl.mean(x)
```

### 线性代数

```python
import hala.linalg as la

# 求解线性系统
A = hl.array([[3, 1], [1, 2]])
b = hl.array([9, 8])
x = la.solve(A, b)

# 矩阵分解
Q, R = la.qr(A)
U, S, Vt = la.svd(A)
eigenvalues, eigenvectors = la.eigh(A)

# 矩阵运算
A_inv = la.inv(A)
det_A = la.det(A)
norm_A = la.norm(A)
```

### ODE求解

```python
from hala.ode import solve_ivp

# 定义ODE系统: dy/dt = -2*y
def f(t, y):
    return -2 * y

# 求解
result = solve_ivp(
    f,
    t_span=(0, 5),
    y0=[1.0],
    method='RK45',
    rtol=1e-6,
    atol=1e-9
)

print(f"Solution: {result.y}")
print(f"Function evaluations: {result.nfev}")
```

### 优化

```python
from hala.optim import minimize

# 定义目标函数
def rosenbrock(x):
    return (1 - x[0])**2 + 100*(x[1] - x[0]**2)**2

# 优化
result = minimize(
    rosenbrock,
    x0=[0, 0],
    method='BFGS',
    tol=1e-6
)

print(f"Minimum at: {result.x}")
print(f"Function value: {result.fun}")
```

### 信号处理

```python
from hala import signal, fft

# 生成信号
t = hl.linspace(0, 1, 1000)
sig = hl.sin(2*np.pi*50*t) + hl.sin(2*np.pi*120*t)

# FFT分析
freq_domain = fft.fft(sig)
frequencies = fft.fftfreq(len(sig), 1/1000)

# 滤波
window = signal.hamming(51)
filtered = signal.convolve(sig, window, mode='same')
```

### 图像处理

```python
from hala import image

# 加载图像 (假设已有numpy数组)
img = hl.array(image_data)

# 高斯模糊
blurred = image.gaussian_blur(img, sigma=2.0)

# 边缘检测
edges_x = image.sobel(img, axis=0)
edges_y = image.sobel(img, axis=1)

# 调整大小
resized = image.resize(img, 256, 256, interp='bilinear')
```

## 性能对比

```python
import hala as hl
import numpy as np
import time

# 矩阵乘法性能测试
n = 1000
A_np = np.random.randn(n, n)
B_np = np.random.randn(n, n)

A_hl = hl.array(A_np)
B_hl = hl.array(B_np)

# NumPy
start = time.time()
C_np = A_np @ B_np
numpy_time = time.time() - start

# HaLa
start = time.time()
C_hl = A_hl @ B_hl
hala_time = time.time() - start

print(f"NumPy: {numpy_time:.4f}s")
print(f"HaLa:  {hala_time:.4f}s")
print(f"Speedup: {numpy_time/hala_time:.2f}x")
```

## 类型提示

HaLa提供完整的类型提示支持：

```python
from typing import Tuple
import hala as hl

def process_data(data: hl.Array) -> Tuple[hl.Array, float]:
    """
    处理数据并返回结果和统计量
    
    Parameters
    ----------
    data : hl.Array
        输入数据
        
    Returns
    -------
    result : hl.Array
        处理后的数据
    mean : float
        平均值
    """
    result = hl.sqrt(hl.abs(data))
    mean_val = hl.mean(result)
    return result, mean_val
```

## C API用于其他语言

HaLa提供稳定的C API，可用于Julia、R、MATLAB等语言的FFI绑定：

### Julia示例

```julia
using HaLa

# 创建数组
a = HaLa.zeros(Float64, 10, 10)
b = HaLa.ones(Float64, 10, 10)

# 运算
c = a + b
d = HaLa.LinAlg.solve(c, b[:, 1])
```

### R示例

```r
library(hala)

# 创建数组
a <- hala_zeros(c(10, 10))
b <- hala_ones(c(10, 10))

# 运算
c <- hala_add(a, b)
d <- hala_solve(c, b[, 1])
```

## 构建配置

### CMake选项

```bash
cmake -B build \
  -DHALA_BUILD_PYTHON=ON \
  -DHALA_BUILD_TESTS=ON \
  -DHALA_BUILD_SHARED=ON \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build --parallel
```

### 环境变量

- `HALA_NUM_THREADS` - 并行线程数
- `HALA_SIMD` - SIMD指令集 (auto/avx2/avx512)
- `CMAKE_PREFIX_PATH` - 依赖库路径

## 开发

### 运行测试

```bash
# Python测试
pytest tests/

# C++测试
cd build && ctest --output-on-failure
```

### 生成文档

```bash
# API文档
cd docs && make html

# 类型存根
python -m pybind11_stubgen hala -o stubs/
```

### 代码格式化

```bash
# Python
black src/hala tests/
isort src/hala tests/

# C++
clang-format -i csrc/**/*.cpp csrc/**/*.h
```

## 许可证

Apache License 2.0

## 贡献

欢迎贡献！请查看CONTRIBUTING.md了解详情。

## 相关项目

- NumPy - Python科学计算基础
- SciPy - 科学计算算法
- PyTorch - 深度学习框架
- JAX - 可微分编程

## 联系方式

- GitHub: https://github.com/hala-project/hala
- 文档: https://hala.readthedocs.io
- 问题追踪: https://github.com/hala-project/hala/issues
