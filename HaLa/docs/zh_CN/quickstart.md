# 快速入门指南

## 安装

### 从源码安装

```bash
git clone https://github.com/your-org/HaLa.git
cd HaLa
mkdir build && cd build
cmake ..
make -j$(nproc)
sudo make install
```

### 使用 pip 安装（Python 绑定）

```bash
pip install hala
```

## 第一个 HaLa 程序

### C 示例

```c
#include <hala/hala.h>
#include <stdio.h>

int main() {
    // 初始化 HaLa
    hala_init();
    
    // 创建向量
    hala_array_t* vec = hala_array_create(10, HALA_FLOAT64);
    
    // 填充数值
    for (int i = 0; i < 10; i++) {
        hala_array_set(vec, i, (double)i);
    }
    
    // 计算和
    double sum = hala_reduce_sum(vec);
    printf("和: %f\n", sum);
    
    // 清理
    hala_array_destroy(vec);
    hala_finalize();
    
    return 0;
}
```

编译运行：
```bash
gcc -o example example.c -lhala
./example
```

### Python 示例

```python
import hala
import numpy as np

# 创建数组
arr = hala.array([1, 2, 3, 4, 5])

# 计算统计量
print(f"和: {arr.sum()}")
print(f"均值: {arr.mean()}")
print(f"标准差: {arr.std()}")

# 矩阵运算
A = hala.array([[1, 2], [3, 4]])
B = hala.array([[5, 6], [7, 8]])
C = hala.matmul(A, B)
print(f"矩阵乘积:\n{C}")
```

## 基本操作

### 数组创建

```python
import hala

# 从列表创建
a = hala.array([1, 2, 3, 4, 5])

# 全零数组
b = hala.zeros(10)

# 全一数组
c = hala.ones((3, 3))

# 等差数列
d = hala.arange(0, 10, 0.5)

# 随机数组
e = hala.random.randn(5, 5)
```

### 元素级运算

```python
a = hala.array([1, 2, 3, 4])
b = hala.array([5, 6, 7, 8])

# 算术运算
c = a + b
d = a * b
e = hala.sqrt(a)
f = hala.exp(a)
```

### 线性代数

```python
# 矩阵乘法
A = hala.random.randn(100, 100)
B = hala.random.randn(100, 100)
C = hala.matmul(A, B)

# 求解线性方程组 Ax = b
A = hala.array([[3, 1], [1, 2]])
b = hala.array([9, 8])
x = hala.linalg.solve(A, b)

# 特征值
eigenvals = hala.linalg.eigvals(A)

# 奇异值分解
U, s, Vt = hala.linalg.svd(A)
```

### 优化

```python
from hala.optimize import minimize

# 定义目标函数
def rosenbrock(x):
    return (1 - x[0])**2 + 100 * (x[1] - x[0]**2)**2

# 最小化
result = minimize(rosenbrock, x0=[0, 0], method='BFGS')
print(f"最小值点: {result.x}")
print(f"函数值: {result.fun}")
```

### 微分方程

```python
from hala.integrate import odeint

# 定义常微分方程: dy/dt = -k*y
def dydt(y, t, k):
    return -k * y

# 初始条件
y0 = 1.0
k = 0.5

# 时间点
t = hala.linspace(0, 10, 100)

# 求解
y = odeint(dydt, y0, t, args=(k,))
```

## 性能提示

1. **使用向量化运算**而不是循环
2. **预分配数组**
3. **使用原地运算**减少内存分配
4. **启用并行计算**处理大数据集
5. **性能分析**找出瓶颈

## 下一步

- [教程](../tutorials/) - 深入的主题教程
- [API 参考](../api/) - 完整的 API 文档
- [示例](../../examples/) - 更多代码示例
- [性能指南](../performance/optimization_guide.md) - 优化代码

## 获取帮助

- [FAQ](../troubleshooting/faq.md) - 常见问题
- [常见问题](../troubleshooting/common_issues.md) - 常见问题解决方案
- GitHub Issues: https://github.com/your-org/HaLa/issues
