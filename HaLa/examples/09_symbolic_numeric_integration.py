"""
HaLa 综合示例：符号-数值混合计算完整工作流

展示 HaLa 的核心优势：符号推导、数值计算、矩阵分析、专业可视化的无缝集成

问题：非线性系统的稳定性分析与优化
系统：Lotka-Volterra 捕食者-猎物模型
  dx/dt = αx - βxy
  dy/dt = δxy - γy

其中：x = 猎物数量，y = 捕食者数量
"""

import numpy as np

# HaLa 符号计算
from hala.symbolic import (
    symbols, Function, Eq, dsolve,
    sin, cos, exp, sqrt,
    simplify, expand, diff,
    lambdify, pprint,
    # HaLa 原创：符号-矩阵集成
    SymbolicMatrix, jacobian_matrix, hessian_matrix,
    to_hala_matrix,
)

# HaLa 数值计算
from hala.numeric import (
    array, linspace, zeros, ones,
    solve_ivp,
    fft, fftfreq, power_spectrum,
    minimize, curve_fit,
    eig, det, inv,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, quiver, streamplot,
    contour, contourf,
    title, xlabel, ylabel, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle,
    axhline, axvline,
)

print("=" * 80)
print("HaLa 综合示例：符号-数值混合计算 - Lotka-Volterra 系统完整分析")
print("=" * 80)

# ==================== 第一部分：符号推导 ====================
print("\n【第一部分：符号系统分析】")
print("-" * 80)

# 定义符号变量
t = symbols('t', real=True, positive=True)
x, y = symbols('x y', real=True, positive=True)
alpha, beta, gamma, delta = symbols('alpha beta gamma delta', positive=True)

print("定义 Lotka-Volterra 系统：")
print("  dx/dt = αx - βxy   (猎物增长)")
print("  dy/dt = δxy - γy   (捕食者增长)")

# 系统方程（右端项）
f_x = alpha * x - beta * x * y
f_y = delta * x * y - gamma * y

print(f"\n符号表达式：")
print(f"  f_x = {f_x}")
print(f"  f_y = {f_y}")

# 计算平衡点（令 dx/dt = dy/dt = 0）
print("\n计算平衡点...")
from hala.symbolic import solve

equilibria = solve([f_x, f_y], [x, y])
print(f"平衡点：{equilibria}")

# 使用 HaLa 原创功能：符号 Jacobian 矩阵
print("\n使用 HaLa 原创功能：计算 Jacobian 矩阵...")
J_symbolic = jacobian_matrix([f_x, f_y], [x, y])
print("Jacobian 矩阵（符号形式）：")
print(J_symbolic._sympy_matrix)

# 化简
J_simplified = J_symbolic.simplify()
print("\n化简后的 Jacobian：")
print(J_simplified._sympy_matrix)

# ==================== 第二部分：数值参数化 ====================
print("\n【第二部分：系统参数设置】")
print("-" * 80)

# 参数设置（经典参数）
params = {
    alpha: 1.0,   # 猎物出生率
    beta: 0.1,    # 捕食率
    gamma: 1.5,   # 捕食者死亡率
    delta: 0.075, # 捕食效率
}

print("系统参数：")
for param, value in params.items():
    print(f"  {param} = {value}")

# 计算数值平衡点
equilibria_numeric = [(float(eq[x].evalf(subs=params)),
                       float(eq[y].evalf(subs=params)))
                      for eq in equilibria if eq[x].is_positive and eq[y].is_positive]

print(f"\n数值平衡点：")
for i, (x_eq, y_eq) in enumerate(equilibria_numeric):
    print(f"  平衡点 {i+1}: (x*, y*) = ({x_eq:.4f}, {y_eq:.4f})")

# 在平衡点处计算 Jacobian 特征值（稳定性分析）
print("\n稳定性分析...")
for i, (x_eq, y_eq) in enumerate(equilibria_numeric):
    # 代入平衡点
    J_at_eq = J_simplified.subs(params).subs({x: x_eq, y: y_eq})

    # 转换为 HaLa Matrix 并计算特征值
    J_hala = J_at_eq.evalf()
    eigenvalues = eig(J_hala)[0]

    print(f"\n  平衡点 {i+1} ({x_eq:.4f}, {y_eq:.4f}):")
    print(f"    特征值: {eigenvalues[0]:.4f}, {eigenvalues[1]:.4f}")

    # 判断稳定性
    real_parts = [np.real(ev) for ev in eigenvalues]
    if all(rp < 0 for rp in real_parts):
        stability = "稳定"
    elif all(rp > 0 for rp in real_parts):
        stability = "不稳定"
    elif any(np.abs(np.real(ev)) < 1e-10 and np.imag(ev) != 0 for ev in eigenvalues):
        stability = "中心（周期轨道）"
    else:
        stability = "鞍点"

    print(f"    稳定性: {stability}")

# ==================== 第三部分：数值仿真 ====================
print("\n【第三部分：数值仿真】")
print("-" * 80)

# 将符号方程转换为数值函数
f_x_numeric = lambdify([x, y], f_x.subs(params), 'numpy')
f_y_numeric = lambdify([x, y], f_y.subs(params), 'numpy')

def lotka_volterra(t, state):
    """Lotka-Volterra 系统"""
    x, y = state
    dxdt = f_x_numeric(x, y)
    dydt = f_y_numeric(x, y)
    return [dxdt, dydt]

# 多个初始条件的仿真
initial_conditions = [
    [15.0, 10.0],   # 初始状态 1
    [5.0, 15.0],    # 初始状态 2
    [25.0, 5.0],    # 初始状态 3
]

t_span = (0, 30)
t_eval = linspace(0, 30, 3000)

solutions = []
for ic in initial_conditions:
    sol = solve_ivp(
        lotka_volterra,
        t_span,
        ic,
        t_eval=t_eval.data,
        method='RK45',
        rtol=1e-8,
        atol=1e-10
    )
    solutions.append({
        'ic': ic,
        't': sol.t,
        'x': sol.y[0],
        'y': sol.y[1]
    })
    print(f"✓ 完成初始条件 {ic} 的仿真")

# ==================== 第四部分：频谱分析 ====================
print("\n【第四部分：周期性分析 - FFT】")
print("-" * 80)

# 对第一个解进行 FFT 分析
sol = solutions[0]
t_series = sol['t']
x_series = sol['x']

# 只分析稳定部分（后半段）
steady_start = len(t_series) // 2
t_steady = t_series[steady_start:]
x_steady = x_series[steady_start:]

# FFT
dt = t_steady[1] - t_steady[0]
freqs_fft = fftfreq(len(x_steady), dt)
X_fft = fft(x_steady)
power = np.abs(X_fft)**2

# 找到主频率
positive_mask = freqs_fft > 0
if len(power[positive_mask]) > 0:
    main_peak_idx = power[positive_mask].argmax()
    dominant_freq = freqs_fft[positive_mask][main_peak_idx]
    period = 1.0 / dominant_freq if dominant_freq > 0 else np.inf

    print(f"主频率: {dominant_freq:.4f} Hz")
    print(f"振荡周期: {period:.4f} 时间单位")
else:
    print("未检测到明显的周期性")

# ==================== 第五部分：专业级可视化 ====================
print("\n【第五部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建大图
fig = figure(figsize=(18, 12))

# ===== 子图1: 时间序列（猎物） =====
ax1 = subplot(3, 3, 1)
colors = ['blue', 'red', 'green']
for sol, color in zip(solutions, colors):
    plot(sol['t'], sol['x'], color=color, linewidth=2, alpha=0.7)
title('猎物数量演化', fontsize=13, fontweight='bold')
xlabel('时间', fontsize=11)
ylabel('猎物数量 x(t)', fontsize=11)
grid(True, alpha=0.3)

# ===== 子图2: 时间序列（捕食者） =====
ax2 = subplot(3, 3, 2)
for sol, color in zip(solutions, colors):
    plot(sol['t'], sol['y'], color=color, linewidth=2, alpha=0.7)
title('捕食者数量演化', fontsize=13, fontweight='bold')
xlabel('时间', fontsize=11)
ylabel('捕食者数量 y(t)', fontsize=11)
grid(True, alpha=0.3)

# ===== 子图3: 相空间轨迹 =====
ax3 = subplot(3, 3, 3)
for sol, color in zip(solutions, colors):
    plot(sol['x'], sol['y'], color=color, linewidth=2.5, alpha=0.7)
    # 标记起点
    scatter([sol['x'][0]], [sol['y'][0]], color=color, s=100,
            marker='o', zorder=5, edgecolors='black', linewidths=2)

# 绘制平衡点
for x_eq, y_eq in equilibria_numeric:
    scatter([x_eq], [y_eq], color='red', s=200, marker='*',
            zorder=10, edgecolors='black', linewidths=2)

title('相空间轨迹', fontsize=13, fontweight='bold')
xlabel('猎物数量 x', fontsize=11)
ylabel('捕食者数量 y', fontsize=11)
legend(['轨迹 1', '轨迹 2', '轨迹 3', '平衡点'], fontsize=9)
grid(True, alpha=0.3)

# ===== 子图4-6: 向量场与流线 =====
ax4 = subplot(3, 3, 4)
x_range = linspace(0, 30, 30)
y_range = linspace(0, 25, 25)
X_grid, Y_grid = np.meshgrid(x_range.data, y_range.data)

# 计算向量场
U = f_x_numeric(X_grid, Y_grid)
V = f_y_numeric(X_grid, Y_grid)

# 绘制向量场
quiver(X_grid, Y_grid, U, V, alpha=0.6)

# 叠加轨迹
for sol, color in zip(solutions[:1], colors[:1]):
    plot(sol['x'], sol['y'], color=color, linewidth=3, alpha=0.9)

title('向量场', fontsize=13, fontweight='bold')
xlabel('猎物数量 x', fontsize=11)
ylabel('捕食者数量 y', fontsize=11)
grid(True, alpha=0.3)

# ===== 子图5: 流线图 =====
ax5 = subplot(3, 3, 5)
x_range_fine = linspace(0.1, 30, 100)
y_range_fine = linspace(0.1, 25, 100)
X_fine, Y_fine = np.meshgrid(x_range_fine.data, y_range_fine.data)

U_fine = f_x_numeric(X_fine, Y_fine)
V_fine = f_y_numeric(X_fine, Y_fine)

streamplot(X_fine, Y_fine, U_fine, V_fine, density=1.5,
           color='blue', linewidth=1, arrowsize=1.5)

# 平衡点
for x_eq, y_eq in equilibria_numeric:
    scatter([x_eq], [y_eq], color='red', s=200, marker='*', zorder=10)

title('流线图', fontsize=13, fontweight='bold')
xlabel('猎物数量 x', fontsize=11)
ylabel('捕食者数量 y', fontsize=11)
grid(True, alpha=0.3)

# ===== 子图6: 等值线图 =====
ax6 = subplot(3, 3, 6)

# 计算"能量"（Hamiltonian-like function）
H = delta * X_fine - gamma * np.log(X_fine + 1e-10) + beta * Y_fine - alpha * np.log(Y_fine + 1e-10)

contourf(X_fine, Y_fine, H, levels=20, cmap='RdYlBu_r', alpha=0.6)
contour(X_fine, Y_fine, H, levels=20, colors='black', linewidths=0.5, alpha=0.4)

# 叠加轨迹
for sol, color in zip(solutions, colors):
    plot(sol['x'], sol['y'], color=color, linewidth=2.5, alpha=0.9)

title('等值线图', fontsize=13, fontweight='bold')
xlabel('猎物数量 x', fontsize=11)
ylabel('捕食者数量 y', fontsize=11)
grid(True, alpha=0.3)

# ===== 子图7: FFT 频谱 =====
ax7 = subplot(3, 3, 7)
plot(freqs_fft[positive_mask], power[positive_mask],
     'purple', linewidth=2.5)
if 'dominant_freq' in locals():
    axvline(dominant_freq, color='red', linestyle='--',
            linewidth=2, label=f'主频率: {dominant_freq:.4f} Hz')
title('频谱分析（猎物数量）', fontsize=13, fontweight='bold')
xlabel('频率 (Hz)', fontsize=11)
ylabel('功率谱密度', fontsize=11)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图8: 种群比例 =====
ax8 = subplot(3, 3, 8)
for sol, color in zip(solutions, colors):
    ratio = sol['x'] / (sol['y'] + 1e-10)  # 避免除零
    plot(sol['t'], ratio, color=color, linewidth=2, alpha=0.7)

title('猎物/捕食者比例', fontsize=13, fontweight='bold')
xlabel('时间', fontsize=11)
ylabel('x(t) / y(t)', fontsize=11)
grid(True, alpha=0.3)

# ===== 子图9: 系统信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

info_text = f"""
╔═══════════════════════════════════════╗
║    Lotka-Volterra 系统分析结果        ║
╚═══════════════════════════════════════╝

【系统参数】
  α (猎物出生率):    {params[alpha]:.3f}
  β (捕食率):        {params[beta]:.3f}
  γ (捕食者死亡率):  {params[gamma]:.3f}
  δ (捕食效率):      {params[delta]:.3f}

【平衡点】
  (x*, y*) = ({equilibria_numeric[0][0]:.2f}, {equilibria_numeric[0][1]:.2f})
  类型: 中心（周期轨道）

【动力学特性】
  周期: {period:.2f} 时间单位
  振荡频率: {dominant_freq:.4f} Hz

【仿真配置】
  时间范围: 0-{t_span[1]} 时间单位
  采样点: {len(t_eval)} 个
  求解器: RK45 (自适应步长)

【HaLa 功能展示】
  ✓ 符号 Jacobian 矩阵计算
  ✓ 符号-数值无缝转换
  ✓ 特征值稳定性分析
  ✓ FFT 频谱分析
  ✓ 专业级多面板可视化
"""

ax9.text(0.05, 0.95, info_text,
         transform=ax9.transAxes,
         fontsize=9,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightgreen',
                  alpha=0.2,
                  edgecolor='darkgreen',
                  linewidth=2))

# 总标题
suptitle('Lotka-Volterra 系统完整分析 - HaLa 符号-数值混合计算演示',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 的核心优势：")
print("  1. 符号推导 - Jacobian 矩阵、平衡点求解")
print("  2. 符号-数值集成 - lambdify、特征值分析")
print("  3. 数值仿真 - ODE 求解器、参数化研究")
print("  4. 频谱分析 - FFT、周期检测")
print("  5. 专业可视化 - 9 面板综合展示")
print("=" * 80)

# show()  # 取消注释以显示
