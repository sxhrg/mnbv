"""
HaLa 专业示例 11：优化算法全面对比 - 局部与全局优化器性能分析

展示 HaLa 优化工具箱的专业能力：
- 多种优化算法对比（局部优化：Nelder-Mead、Powell、CG、BFGS、L-BFGS-B、Newton-CG、SLSQP）
- 全局优化算法（差分进化、盆地跳跃、双退火）
- 约束优化与无约束优化
- 多峰函数优化挑战
- 收敛性分析与性能评估
- 3D可视化与等高线图

应用场景：Rosenbrock函数、Rastrigin函数、Ackley函数等经典测试函数
"""

import numpy as np
from time import time

# HaLa 数值计算
from hala.numeric import (
    array, linspace, zeros, meshgrid,
    minimize, minimize_scalar, minimize_global,
    fsolve, curve_fit,
)

# HaLa 符号计算
from hala.symbolic import (
    symbols, diff, lambdify, sqrt, exp, cos, pi,
    simplify, pprint,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, contour, contourf, surface,
    quiver, plot3d,
    xlabel, ylabel, zlabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle, colorbar,
)

print("=" * 80)
print("HaLa 专业示例：优化算法全面对比与性能分析")
print("=" * 80)

# ==================== 第一部分：定义测试函数 ====================
print("\n【第一部分：定义经典优化测试函数】")
print("-" * 80)

# 1. Rosenbrock 函数（香蕉函数）- 局部优化经典测试
def rosenbrock(x):
    """Rosenbrock 函数: f(x,y) = (1-x)^2 + 100(y-x^2)^2

    全局最小值: f(1, 1) = 0
    特点: 狭长的抛物线谷，局部优化器容易困在谷中
    """
    x = np.asarray(x)
    return np.sum(100.0 * (x[1:] - x[:-1]**2)**2 + (1 - x[:-1])**2)

def rosenbrock_grad(x):
    """Rosenbrock 函数的梯度"""
    x = np.asarray(x)
    xm = x[1:-1]
    xm_m1 = x[:-2]
    xm_p1 = x[2:]
    der = np.zeros_like(x)
    der[1:-1] = 200*(xm - xm_m1**2) - 400*(xm_p1 - xm**2)*xm - 2*(1 - xm)
    der[0] = -400*x[0]*(x[1] - x[0]**2) - 2*(1 - x[0])
    der[-1] = 200*(x[-1] - x[-2]**2)
    return der

# 2. Rastrigin 函数 - 多峰函数，全局优化挑战
def rastrigin(x):
    """Rastrigin 函数: f(x) = 10n + Σ(x_i^2 - 10cos(2πx_i))

    全局最小值: f(0, 0, ..., 0) = 0
    特点: 大量局部极小值，对全局优化器是严峻挑战
    """
    x = np.asarray(x)
    n = len(x)
    return 10*n + np.sum(x**2 - 10*np.cos(2*np.pi*x))

# 3. Ackley 函数 - 高度多峰
def ackley(x):
    """Ackley 函数

    全局最小值: f(0, 0) = 0
    特点: 几乎平坦的外部区域，中心有大量局部极小值
    """
    x = np.asarray(x)
    n = len(x)
    sum1 = np.sum(x**2)
    sum2 = np.sum(np.cos(2*np.pi*x))
    return -20*np.exp(-0.2*np.sqrt(sum1/n)) - np.exp(sum2/n) + 20 + np.e

# 4. Sphere 函数 - 最简单的凸函数
def sphere(x):
    """Sphere 函数: f(x) = Σ x_i^2

    全局最小值: f(0, 0) = 0
    特点: 完全凸函数，所有优化器都应快速收敛
    """
    x = np.asarray(x)
    return np.sum(x**2)

# 5. Beale 函数 - 二维测试函数
def beale(x):
    """Beale 函数

    全局最小值: f(3, 0.5) = 0
    """
    return (1.5 - x[0] + x[0]*x[1])**2 + \
           (2.25 - x[0] + x[0]*x[1]**2)**2 + \
           (2.625 - x[0] + x[0]*x[1]**3)**2

print("✓ 定义 5 个经典测试函数:")
print("  1. Rosenbrock - 狭长谷地")
print("  2. Rastrigin - 多峰挑战")
print("  3. Ackley - 高度多峰")
print("  4. Sphere - 凸函数基准")
print("  5. Beale - 二维测试")

# ==================== 第二部分：局部优化算法对比 ====================
print("\n【第二部分：局部优化算法对比 - Rosenbrock 函数】")
print("-" * 80)

# 定义测试的优化器
local_methods = [
    ('Nelder-Mead', None),           # 单纯形法（不需要梯度）
    ('Powell', None),                # Powell 方向搜索法
    ('CG', rosenbrock_grad),         # 共轭梯度法
    ('BFGS', rosenbrock_grad),       # 拟牛顿法
    ('L-BFGS-B', rosenbrock_grad),   # 有界BFGS
    ('Newton-CG', rosenbrock_grad),  # 牛顿共轭梯度
]

x0 = array([0.5, 1.8])  # 初始猜测
results_local = []

print(f"初始点: x0 = {x0.data}")
print(f"目标: 找到全局最小值 f(1, 1) = 0\n")

for method_name, grad_func in local_methods:
    start = time()

    if grad_func is not None:
        result = minimize(rosenbrock, x0, method=method_name, jac=grad_func,
                         options={'disp': False})
    else:
        result = minimize(rosenbrock, x0, method=method_name,
                         options={'disp': False})

    elapsed = time() - start

    results_local.append({
        'method': method_name,
        'x': result.x,
        'f': result.fun,
        'nfev': result.nfev,
        'success': result.success,
        'time': elapsed
    })

    print(f"{method_name:15s} | f(x*) = {result.fun:12.6e} | "
          f"x* = ({result.x[0]:7.4f}, {result.x[1]:7.4f}) | "
          f"评估次数: {result.nfev:4d} | 时间: {elapsed*1000:6.2f}ms | "
          f"{'✓' if result.success else '✗'}")

# ==================== 第三部分：全局优化算法对比 ====================
print("\n【第三部分：全局优化算法对比 - Rastrigin 函数】")
print("-" * 80)

# Rastrigin 函数边界
bounds_rastrigin = [(-5.12, 5.12), (-5.12, 5.12)]

global_methods = [
    'differential_evolution',  # 差分进化
    'dual_annealing',         # 双退火
    # 'shgo',                   # 简单同调全局优化（较慢）
]

results_global = []

print(f"搜索空间: x, y ∈ [-5.12, 5.12]")
print(f"目标: 找到全局最小值 f(0, 0) = 0\n")

for method_name in global_methods:
    start = time()

    result = minimize_global(rastrigin, bounds_rastrigin, method=method_name)

    elapsed = time() - start

    results_global.append({
        'method': method_name,
        'x': result.x,
        'f': result.fun,
        'nfev': result.nfev,
        'success': result.success,
        'time': elapsed
    })

    print(f"{method_name:25s} | f(x*) = {result.fun:12.6e} | "
          f"x* = ({result.x[0]:7.4f}, {result.x[1]:7.4f}) | "
          f"评估次数: {result.nfev:5d} | 时间: {elapsed*1000:7.2f}ms | "
          f"{'✓' if result.success else '✗'}")

# ==================== 第四部分：约束优化 ====================
print("\n【第四部分：约束优化 - SLSQP方法】")
print("-" * 80)

def objective_constrained(x):
    """目标函数: f(x,y) = x^2 + y^2"""
    return x[0]**2 + x[1]**2

# 约束条件: x + 2y >= 1, x >= 0, y >= 0
from scipy.optimize import LinearConstraint, Bounds

# 线性约束: x + 2y >= 1 => -x - 2y <= -1
A = np.array([[-1, -2]])
lb = np.array([-np.inf])
ub = np.array([-1])
linear_constraint = LinearConstraint(A, lb, ub)

# 变量边界
bounds_constrained = Bounds([0, 0], [np.inf, np.inf])

x0_constrained = array([2.0, 2.0])

print("目标函数: minimize f(x,y) = x^2 + y^2")
print("约束条件:")
print("  x + 2y >= 1")
print("  x >= 0, y >= 0")
print(f"初始点: x0 = {x0_constrained.data}\n")

result_slsqp = minimize(
    objective_constrained,
    x0_constrained,
    method='SLSQP',
    bounds=bounds_constrained,
    constraints={'type': 'ineq', 'fun': lambda x: x[0] + 2*x[1] - 1}
)

print(f"SLSQP 结果:")
print(f"  最优解: x* = ({result_slsqp.x[0]:.6f}, {result_slsqp.x[1]:.6f})")
print(f"  目标值: f(x*) = {result_slsqp.fun:.6f}")
print(f"  理论解: x* = (0.2, 0.4), f(x*) = 0.2")
print(f"  约束检查: x + 2y = {result_slsqp.x[0] + 2*result_slsqp.x[1]:.6f} {'✓' if result_slsqp.x[0] + 2*result_slsqp.x[1] >= 0.999 else '✗'}")

# ==================== 第五部分：曲线拟合应用 ====================
print("\n【第五部分：曲线拟合 - 非线性最小二乘】")
print("-" * 80)

def model_exponential(x, a, b, c):
    """指数衰减模型: y = a * exp(-b*x) + c"""
    return a * np.exp(-b * x) + c

# 生成含噪声数据
np.random.seed(42)
x_data = linspace(0, 4, 50)
y_true = model_exponential(x_data.data, 2.5, 1.3, 0.5)
y_noise = y_true + 0.2 * np.random.randn(len(x_data))

print("拟合模型: y = a * exp(-b*x) + c")
print("真实参数: a=2.5, b=1.3, c=0.5")
print(f"数据点数: {len(x_data)}")

# 曲线拟合
popt, pcov = curve_fit(model_exponential, x_data, y_noise, p0=[1, 1, 0])

print(f"\n拟合结果:")
print(f"  a = {popt.data[0]:.4f} ± {np.sqrt(pcov.data[0,0]):.4f}")
print(f"  b = {popt.data[1]:.4f} ± {np.sqrt(pcov.data[1,1]):.4f}")
print(f"  c = {popt.data[2]:.4f} ± {np.sqrt(pcov.data[2,2]):.4f}")

# 计算 R^2
y_fit = model_exponential(x_data.data, *popt.data)
ss_res = np.sum((y_noise - y_fit)**2)
ss_tot = np.sum((y_noise - np.mean(y_noise))**2)
r_squared = 1 - (ss_res / ss_tot)

print(f"  R² = {r_squared:.6f}")

# ==================== 第六部分：专业级可视化 ====================
print("\n【第六部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建大图（3x3布局）
fig = figure(figsize=(18, 14))

# ===== 子图1: Rosenbrock 等高线图 + 优化路径 =====
ax1 = subplot(3, 3, 1)
x_range = linspace(-2, 2, 200)
y_range = linspace(-1, 3, 200)
X, Y = meshgrid(x_range, y_range)
Z = zeros(X.shape)
for i in range(X.shape[0]):
    for j in range(X.shape[1]):
        Z.data[i, j] = rosenbrock([X.data[i, j], Y.data[i, j]])

# 对数尺度等高线
levels = np.logspace(-1, 3.5, 20)
contourf(X, Y, Z, levels=levels, cmap='viridis', alpha=0.6)
contour(X, Y, Z, levels=levels, colors='black', linewidths=0.5, alpha=0.4)

# 标记全局最小值
scatter([1], [1], color='red', s=200, marker='*', zorder=10,
        edgecolors='black', linewidths=2, label='全局最小值')

# 标记初始点
scatter([x0.data[0]], [x0.data[1]], color='white', s=150, marker='o',
        zorder=9, edgecolors='black', linewidths=2, label='初始点')

title('Rosenbrock 函数', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图2: 局部优化算法性能对比 =====
ax2 = subplot(3, 3, 2)
methods = [r['method'] for r in results_local]
f_values = [np.log10(r['f'] + 1e-10) for r in results_local]
colors_bar = ['green' if r['success'] else 'red' for r in results_local]

bars = ax2.bar(range(len(methods)), f_values, color=colors_bar, alpha=0.7,
               edgecolor='black', linewidth=1.5)
ax2.set_xticks(range(len(methods)))
ax2.set_xticklabels(methods, rotation=45, ha='right', fontsize=9)
title('局部优化器性能对比', fontsize=12, fontweight='bold')
ylabel('log₁₀(f(x*))', fontsize=10)
axhline(0, color='blue', linestyle='--', linewidth=2, label='理论最优值')
grid(True, alpha=0.3, axis='y')
legend(fontsize=9)

# ===== 子图3: 评估次数对比 =====
ax3 = subplot(3, 3, 3)
nfev_values = [r['nfev'] for r in results_local]
ax3.bar(range(len(methods)), nfev_values, color='orange', alpha=0.7,
        edgecolor='black', linewidths=1.5)
ax3.set_xticks(range(len(methods)))
ax3.set_xticklabels(methods, rotation=45, ha='right', fontsize=9)
title('函数评估次数', fontsize=12, fontweight='bold')
ylabel('评估次数', fontsize=10)
grid(True, alpha=0.3, axis='y')

# ===== 子图4: Rastrigin 3D曲面 =====
ax4 = subplot(3, 3, 4, projection='3d')
x_ras = linspace(-5.12, 5.12, 100)
y_ras = linspace(-5.12, 5.12, 100)
X_ras, Y_ras = meshgrid(x_ras, y_ras)
Z_ras = zeros(X_ras.shape)
for i in range(X_ras.shape[0]):
    for j in range(X_ras.shape[1]):
        Z_ras.data[i, j] = rastrigin([X_ras.data[i, j], Y_ras.data[i, j]])

surface(X_ras, Y_ras, Z_ras, cmap='plasma', alpha=0.8, ax=ax4)
ax4.scatter([0], [0], [0], color='red', s=100, marker='*', label='全局最小值')
title('Rastrigin 函数（多峰）', fontsize=12, fontweight='bold')
xlabel('x', fontsize=9)
ylabel('y', fontsize=9)
zlabel('f(x,y)', fontsize=9)

# ===== 子图5: Rastrigin 等高线 =====
ax5 = subplot(3, 3, 5)
contourf(X_ras, Y_ras, Z_ras, levels=30, cmap='plasma', alpha=0.7)
contour(X_ras, Y_ras, Z_ras, levels=30, colors='black', linewidths=0.5, alpha=0.3)
scatter([0], [0], color='red', s=200, marker='*', zorder=10,
        edgecolors='black', linewidths=2, label='全局最小值')

# 标记全局优化器找到的解
for r in results_global[:2]:  # 只显示前2个
    scatter([r['x'][0]], [r['x'][1]], s=100, marker='x', linewidths=3, zorder=9)

title('Rastrigin 等高线图', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图6: 全局优化性能对比 =====
ax6 = subplot(3, 3, 6)
global_methods_names = [r['method'] for r in results_global]
global_f_values = [np.log10(r['f'] + 1e-10) for r in results_global]
global_colors = ['green' if r['f'] < 1e-5 else 'orange' for r in results_global]

ax6.bar(range(len(global_methods_names)), global_f_values,
        color=global_colors, alpha=0.7, edgecolor='black', linewidths=1.5)
ax6.set_xticks(range(len(global_methods_names)))
ax6.set_xticklabels(global_methods_names, rotation=45, ha='right', fontsize=9)
title('全局优化器性能', fontsize=12, fontweight='bold')
ylabel('log₁₀(f(x*))', fontsize=10)
axhline(0, color='blue', linestyle='--', linewidth=2)
grid(True, alpha=0.3, axis='y')

# ===== 子图7: 约束优化可视化 =====
ax7 = subplot(3, 3, 7)
x_con = linspace(-0.5, 3, 100)
y_con = linspace(-0.5, 2, 100)
X_con, Y_con = meshgrid(x_con, y_con)
Z_con = X_con**2 + Y_con**2

contourf(X_con, Y_con, Z_con, levels=20, cmap='coolwarm', alpha=0.6)
contour(X_con, Y_con, Z_con, levels=20, colors='black', linewidths=0.5, alpha=0.3)

# 绘制约束边界: x + 2y = 1
x_constraint = linspace(0, 3, 100)
y_constraint = (1 - x_constraint) / 2
plot(x_constraint, y_constraint, 'g--', linewidth=3, label='约束: x+2y=1')

# 可行域
import matplotlib.pyplot as plt
ax7.fill_between(x_constraint, y_constraint, 2, where=(y_constraint >= 0),
                  alpha=0.2, color='green', label='可行域')

# 标记最优解
scatter([result_slsqp.x[0]], [result_slsqp.x[1]], color='red', s=200,
        marker='*', zorder=10, edgecolors='black', linewidths=2, label='最优解')

title('约束优化', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
xlim([0, 3])
ylim([0, 2])
grid(True, alpha=0.3)

# ===== 子图8: 曲线拟合结果 =====
ax8 = subplot(3, 3, 8)
scatter(x_data.data, y_noise, color='blue', s=30, alpha=0.6, label='含噪声数据')
plot(x_data.data, y_true, 'g--', linewidth=2.5, label='真实模型')
plot(x_data.data, y_fit, 'r-', linewidth=2.5, label='拟合模型')

# 置信区间（简化）
residuals = y_noise - y_fit
std_residuals = np.std(residuals)
fill_between(x_data.data, y_fit - 2*std_residuals, y_fit + 2*std_residuals,
             alpha=0.2, color='red', label='95% 置信区间')

title('曲线拟合: 指数衰减', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图9: 系统信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

# 计算统计信息
local_avg_nfev = np.mean([r['nfev'] for r in results_local])
global_avg_nfev = np.mean([r['nfev'] for r in results_global])
local_success_rate = sum([r['success'] for r in results_local]) / len(results_local) * 100

info_text = f"""
╔═══════════════════════════════════════════╗
║    优化算法性能分析总结                   ║
╚═══════════════════════════════════════════╝

【局部优化 - Rosenbrock 函数】
  测试算法数: {len(results_local)}
  成功率: {local_success_rate:.0f}%
  平均评估次数: {local_avg_nfev:.0f}
  最佳方法: {min(results_local, key=lambda x: x['f'])['method']}
  最佳结果: {min(results_local, key=lambda x: x['f'])['f']:.2e}

【全局优化 - Rastrigin 函数】
  测试算法数: {len(results_global)}
  平均评估次数: {global_avg_nfev:.0f}
  最佳方法: {min(results_global, key=lambda x: x['f'])['method']}
  最佳结果: {min(results_global, key=lambda x: x['f'])['f']:.2e}

【约束优化 - SLSQP】
  目标函数: f(x,y) = x² + y²
  约束: x + 2y ≥ 1, x,y ≥ 0
  最优解: ({result_slsqp.x[0]:.4f}, {result_slsqp.x[1]:.4f})
  最优值: {result_slsqp.fun:.6f}

【曲线拟合 - 非线性最小二乘】
  模型: y = a·exp(-b·x) + c
  拟合优度 R²: {r_squared:.6f}
  参数估计: a={popt.data[0]:.3f}, b={popt.data[1]:.3f}, c={popt.data[2]:.3f}

【HaLa 优化工具箱功能】
  ✓ 6种局部优化算法
  ✓ 3种全局优化算法
  ✓ 约束优化（线性/非线性）
  ✓ 梯度/Hessian 支持
  ✓ 曲线拟合（curve_fit）
  ✓ 方程求根（fsolve）
  ✓ 完整性能分析
"""

ax9.text(0.05, 0.95, info_text,
         transform=ax9.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightyellow',
                  alpha=0.2,
                  edgecolor='orange',
                  linewidth=2))

# 总标题
suptitle('优化算法全面对比与性能分析 - HaLa 优化工具箱演示',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（9面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 优化工具箱的专业能力：")
print("  1. 局部优化 - 6种经典算法（Nelder-Mead/Powell/CG/BFGS/L-BFGS-B/Newton-CG）")
print("  2. 全局优化 - 差分进化、双退火算法")
print("  3. 约束优化 - SLSQP 方法处理线性/非线性约束")
print("  4. 曲线拟合 - 非线性最小二乘拟合")
print("  5. 性能评估 - 收敛性、评估次数、成功率统计")
print("  6. 3D可视化 - 曲面图、等高线图、优化路径")
print("=" * 80)

# show()  # 取消注释以显示
