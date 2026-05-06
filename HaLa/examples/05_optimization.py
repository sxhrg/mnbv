"""
HaLa 示例：优化与方程求解

演示最小化、方程求根、曲线拟合等功能。
"""

import numpy as np
from hala.numeric import *
from hala.visualization import *

print("=" * 50)
print("HaLa 优化与方程求解示例")
print("=" * 50)

# ============ 1. 一元函数最小化 ============
print("\n1. 一元函数最小化")
print("-" * 30)

# 最小化 f(x) = (x-3)^2 + 1
result = minimize_scalar(lambda x: (x - 3)**2 + 1)
print(f"最小化 (x-3)² + 1:")
print(f"  最优解 x* = {result.x:.6f}")
print(f"  最优值 f* = {result.fun:.6f}")

# 有界最小化
result = minimize_scalar(
    lambda x: np.sin(x),
    bounds=(0, 2*np.pi),
    method='bounded'
)
print(f"\n最小化 sin(x) 在 [0, 2π]:")
print(f"  最优解 x* = {result.x:.6f} (≈ 3π/2 = {3*np.pi/2:.6f})")
print(f"  最优值 f* = {result.fun:.6f}")

# ============ 2. 多元函数最小化 ============
print("\n2. 多元函数最小化")
print("-" * 30)

# Rosenbrock 函数
def rosenbrock(x):
    return (1 - x[0])**2 + 100*(x[1] - x[0]**2)**2

result = minimize(rosenbrock, [0, 0], method='BFGS')
print(f"Rosenbrock 函数最小化:")
print(f"  最优解: x* = [{result.x[0]:.6f}, {result.x[1]:.6f}]")
print(f"  最优值: f* = {result.fun:.10f}")
print(f"  迭代次数: {result.nit}")

# 带约束优化
def objective(x):
    return x[0]**2 + x[1]**2

constraints = {'type': 'eq', 'fun': lambda x: x[0] + x[1] - 1}
result = minimize(objective, [0.5, 0.5], constraints=constraints)
print(f"\n带约束优化 min x²+y² s.t. x+y=1:")
print(f"  最优解: [{result.x[0]:.6f}, {result.x[1]:.6f}]")
print(f"  最优值: {result.fun:.6f}")

# ============ 3. 全局优化 ============
print("\n3. 全局优化")
print("-" * 30)

# Rastrigin 函数（多峰）
def rastrigin(x):
    n = len(x)
    return 10*n + sum(xi**2 - 10*np.cos(2*np.pi*xi) for xi in x)

result = minimize_global(rastrigin, [(-5, 5), (-5, 5)], method='differential_evolution')
print(f"Rastrigin 函数全局优化:")
print(f"  最优解: [{result.x[0]:.6f}, {result.x[1]:.6f}]")
print(f"  最优值: {result.fun:.10f}")

# ============ 4. 方程求根 ============
print("\n4. 方程求根")
print("-" * 30)

# 一元方程
root = brentq(lambda x: x**3 - 2, 0, 2)
print(f"x³ = 2 的根: {root:.10f}")
print(f"验证: {root**3:.10f}")

root = newton(lambda x: x**2 - 2, 1)
print(f"\nx² = 2 的根 (Newton): {root:.10f}")
print(f"验证: √2 = {np.sqrt(2):.10f}")

# 非线性方程组
def equations(x):
    return [
        x[0]**2 + x[1]**2 - 4,
        x[0] - x[1]
    ]

solution = fsolve(equations, [1, 1])
print(f"\n方程组 x²+y²=4, x=y 的解:")
print(f"  x = {solution[0]:.6f}, y = {solution[1]:.6f}")
print(f"  验证: x²+y² = {solution[0]**2 + solution[1]**2:.6f}")

# ============ 5. 曲线拟合 ============
print("\n5. 曲线拟合")
print("-" * 30)

# 生成带噪声的数据
np.random.seed(42)
x_data = np.linspace(0, 4, 50)
y_true = 2.5 * np.exp(-1.3 * x_data)
y_data = y_true + 0.2 * np.random.randn(50)

# 指数拟合
def exp_model(x, a, b):
    return a * np.exp(-b * x)

popt, pcov = curve_fit(exp_model, x_data, y_data)
print(f"指数拟合 y = a*exp(-b*x):")
print(f"  a = {popt[0]:.4f} (真值: 2.5)")
print(f"  b = {popt[1]:.4f} (真值: 1.3)")

# 绑图
figure(figsize=(10, 4))

subplot(1, 2, 1)
scatter(x_data, y_data, s=20, label='数据点')
x_fit = np.linspace(0, 4, 100)
plot(x_fit, exp_model(x_fit, *popt), 'r-', linewidth=2, label=f'拟合: {popt[0]:.2f}*exp(-{popt[1]:.2f}x)')
plot(x_fit, y_true[:len(x_fit)] if len(y_true) >= len(x_fit) else 2.5*np.exp(-1.3*x_fit), 'g--', label='真值')
title('指数曲线拟合')
xlabel('x')
ylabel('y')
legend()
grid(True)

# 多项式拟合
x_data2 = np.linspace(-2, 2, 30)
y_data2 = 0.5*x_data2**3 - x_data2 + 0.3*np.random.randn(30)

p = polyfit(x_data2, y_data2, 3)
print(f"\n三次多项式拟合:")
print(f"  系数: {p.data}")

subplot(1, 2, 2)
scatter(x_data2, y_data2, s=20, label='数据点')
x_fit = np.linspace(-2, 2, 100)
y_fit = polyval(p, x_fit)
plot(x_fit, y_fit, 'r-', linewidth=2, label='三次多项式拟合')
title('多项式拟合')
xlabel('x')
ylabel('y')
legend()
grid(True)

tight_layout()
savefig('05_optimization.png', dpi=150)
print("\n已保存: 05_optimization.png")
close()

# ============ 6. 线性规划 ============
print("\n6. 线性规划")
print("-" * 30)

# 最大化 z = 3x + 2y
# 约束: x + y <= 4, x <= 2, y <= 3, x,y >= 0
# 转换为最小化 -z

c = [-3, -2]  # 目标函数系数（取负）
A_ub = [[1, 1], [1, 0], [0, 1]]
b_ub = [4, 2, 3]

result = linprog(c, A_ub=A_ub, b_ub=b_ub, bounds=[(0, None), (0, None)])
print(f"线性规划: max 3x + 2y")
print(f"约束: x+y≤4, x≤2, y≤3, x,y≥0")
print(f"  最优解: x={result.x[0]:.2f}, y={result.x[1]:.2f}")
print(f"  最优值: {-result.fun:.2f}")

# ============ 7. 最小二乘 ============
print("\n7. 非线性最小二乘")
print("-" * 30)

# 拟合圆
np.random.seed(123)
theta = np.linspace(0, 2*np.pi, 30)
r_true, cx_true, cy_true = 2, 1, 1
x_circle = cx_true + r_true * np.cos(theta) + 0.1*np.random.randn(30)
y_circle = cy_true + r_true * np.sin(theta) + 0.1*np.random.randn(30)

def circle_residuals(params, x, y):
    cx, cy, r = params
    return np.sqrt((x - cx)**2 + (y - cy)**2) - r

result = least_squares(circle_residuals, [0, 0, 1], args=(x_circle, y_circle))
cx, cy, r = result.x
print(f"圆拟合结果:")
print(f"  圆心: ({cx:.4f}, {cy:.4f}) [真值: (1, 1)]")
print(f"  半径: {r:.4f} [真值: 2]")

# 绑图
figure(figsize=(6, 6))
scatter(x_circle, y_circle, s=30, label='数据点')
theta_plot = np.linspace(0, 2*np.pi, 100)
plot(cx + r*np.cos(theta_plot), cy + r*np.sin(theta_plot), 'r-', linewidth=2, label='拟合圆')
scatter([cx], [cy], s=100, c='red', marker='+', linewidths=2, label='圆心')
axis('equal')
title('圆拟合')
legend()
grid(True)
savefig('05_circle_fit.png', dpi=150)
print("已保存: 05_circle_fit.png")
close()

print("\n" + "=" * 50)
print("示例完成!")
print("=" * 50)
