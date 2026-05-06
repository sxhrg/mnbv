"""
HaLa 示例：数值计算基础

演示矩阵运算、线性代数等基础功能。
"""

# 导入 HaLa 数值计算模块
from hala.numeric import *

print("=" * 50)
print("HaLa 数值计算示例")
print("=" * 50)

# ============ 1. 矩阵创建 ============
print("\n1. 矩阵创建")
print("-" * 30)

# 从列表创建
A = array([[1, 2, 3],
           [4, 5, 6],
           [7, 8, 9]])
print("矩阵 A:")
print(A)

# 特殊矩阵
print("\n全零矩阵 (3x3):")
print(zeros((3, 3)))

print("\n全一矩阵 (2x4):")
print(ones((2, 4)))

print("\n单位矩阵 (4x4):")
print(eye(4))

print("\n对角矩阵:")
print(diag([1, 2, 3, 4]))

# 数组生成
print("\nlinspace(0, 1, 5):")
print(linspace(0, 1, 5))

print("\narange(0, 10, 2):")
print(arange(0, 10, 2))

# ============ 2. 矩阵运算 ============
print("\n2. 矩阵运算")
print("-" * 30)

A = array([[1, 2], [3, 4]])
B = array([[5, 6], [7, 8]])

print("A =")
print(A)
print("\nB =")
print(B)

print("\nA + B =")
print(A + B)

print("\nA * B (元素级) =")
print(A * B)

print("\nA @ B (矩阵乘法) =")
print(A @ B)

print("\nA.T (转置) =")
print(A.T)

print("\nA ** 2 (矩阵幂) =")
print(A ** 2)

# ============ 3. 线性代数 ============
print("\n3. 线性代数")
print("-" * 30)

A = array([[4, 2], [3, 1]])
print("A =")
print(A)

print(f"\n行列式 det(A) = {det(A)}")
print(f"迹 trace(A) = {trace(A)}")
print(f"秩 rank(A) = {rank(A)}")
print(f"条件数 cond(A) = {cond(A):.4f}")

print("\n逆矩阵 inv(A) =")
print(inv(A))

print("\n验证 A @ inv(A) =")
print(A @ inv(A))

# 特征值分解
print("\n特征值分解:")
eigenvalues, eigenvectors = eig(A)
print(f"特征值: {eigenvalues}")
print("特征向量:")
print(eigenvectors)

# SVD 分解
print("\nSVD 分解:")
U, S, Vh = svd(A)
print(f"奇异值: {S}")

# QR 分解
print("\nQR 分解:")
Q, R = qr(A)
print("Q =")
print(Q)
print("R =")
print(R)

# ============ 4. 求解线性方程组 ============
print("\n4. 求解线性方程组 Ax = b")
print("-" * 30)

A = array([[3, 1], [1, 2]])
b = array([9, 8])

print("A =")
print(A)
print(f"b = {b}")

x = solve(A, b)
print(f"\n解 x = {x}")
print(f"验证 A @ x = {A @ x}")

# ============ 5. 矩阵函数 ============
print("\n5. 矩阵函数")
print("-" * 30)

A = array([[1, 2], [0, 1]])
print("A =")
print(A)

print("\n矩阵指数 expm(A) =")
print(expm(A))

print("\n矩阵平方根 sqrtm(A @ A.T) =")
print(sqrtm(A @ A.T))

print("\n" + "=" * 50)
print("示例完成!")
print("=" * 50)
