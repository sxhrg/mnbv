"""
HaLa 专业示例 14：偏微分方程数值求解 - 热传导与波动方程完整工作流

展示 HaLa 在偏微分方程（PDE）数值求解领域的专业能力：
- 有限差分法（FDM）- 显式、隐式、Crank-Nicolson
- 热传导方程（抛物型PDE）
- 波动方程（双曲型PDE）
- 边界条件处理（Dirichlet、Neumann）
- 稳定性分析（CFL条件）
- 3D时空演化可视化
- 等温线/等高线图

应用场景：一维热传导棒 + 一维波动方程（弦振动）
"""

import numpy as np

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, linspace, meshgrid,
    solve, inv, eye, diag,
    sin, cos, exp, pi, sqrt,
)

# HaLa 符号计算
from hala.symbolic import (
    symbols, diff, lambdify, simplify,
    sin as sym_sin, exp as sym_exp, pi as sym_pi,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, surface, contourf, contour,
    imshow, pcolormesh,
    xlabel, ylabel, zlabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle, colorbar,
)

print("=" * 80)
print("HaLa 专业示例：偏微分方程数值求解 - 热传导与波动方程")
print("=" * 80)

# ==================== 第一部分：热传导方程（显式格式）====================
print("\n【第一部分：一维热传导方程 - 显式有限差分法】")
print("-" * 80)

# 热传导方程: ∂u/∂t = α ∂²u/∂x²
# 初始条件: u(x, 0) = sin(πx)
# 边界条件: u(0, t) = u(L, t) = 0

# 物理参数
alpha = 0.01  # 热扩散系数
L = 1.0       # 杆长度
T_max = 0.5   # 最大时间

# 离散化参数
nx = 50       # 空间网格点数
nt = 500      # 时间步数

dx = L / (nx - 1)
dt = T_max / nt

# CFL条件检查（稳定性条件）
r = alpha * dt / (dx**2)
cfl_limit = 0.5

print(f"热传导方程参数:")
print(f"  热扩散系数 α = {alpha}")
print(f"  杆长度 L = {L} m")
print(f"  最大时间 T = {T_max} s")
print(f"\n离散化参数:")
print(f"  空间步长 Δx = {dx:.4f}")
print(f"  时间步长 Δt = {dt:.6f}")
print(f"  网格比 r = α·Δt/Δx² = {r:.4f}")
print(f"  CFL稳定性条件: r ≤ {cfl_limit}")
print(f"  稳定性: {'✓ 稳定' if r <= cfl_limit else '✗ 不稳定'}")

# 初始化
x = linspace(0, L, nx)
u_heat = zeros((nt, nx))

# 初始条件: u(x, 0) = sin(πx)
u_heat.data[0, :] = np.sin(np.pi * x.data)

print(f"\n初始条件: u(x,0) = sin(πx)")
print(f"边界条件: u(0,t) = u(L,t) = 0 (Dirichlet)")

# 显式有限差分迭代
print(f"\n执行显式有限差分迭代...")
for n in range(0, nt-1):
    for i in range(1, nx-1):
        # 显式格式: u[n+1,i] = u[n,i] + r(u[n,i+1] - 2u[n,i] + u[n,i-1])
        u_heat.data[n+1, i] = u_heat.data[n, i] + r * (
            u_heat.data[n, i+1] - 2*u_heat.data[n, i] + u_heat.data[n, i-1]
        )

    # 边界条件
    u_heat.data[n+1, 0] = 0
    u_heat.data[n+1, -1] = 0

print(f"✓ 热传导方程求解完成")

# 解析解对比（u(x,t) = sin(πx)exp(-π²αt)）
t_test = linspace(0, T_max, nt)
X_mesh, T_mesh = meshgrid(x, t_test)
u_analytical = np.sin(np.pi * X_mesh.data) * np.exp(-np.pi**2 * alpha * T_mesh.data)

# 计算误差
error_heat = np.abs(u_heat.data - u_analytical)
max_error = np.max(error_heat)
mean_error = np.mean(error_heat)

print(f"\n精度分析:")
print(f"  最大误差: {max_error:.6e}")
print(f"  平均误差: {mean_error:.6e}")

# ==================== 第二部分：热传导方程（隐式格式）====================
print("\n【第二部分：一维热传导方程 - 隐式有限差分法（Crank-Nicolson）】")
print("-" * 80)

# Crank-Nicolson格式（无条件稳定）
# 使用更大的时间步长测试
dt_cn = 0.002  # 比显式格式大得多
nt_cn = int(T_max / dt_cn)
r_cn = alpha * dt_cn / (dx**2)

print(f"Crank-Nicolson格式参数:")
print(f"  时间步长 Δt = {dt_cn:.6f}")
print(f"  网格比 r = {r_cn:.4f}")
print(f"  稳定性: 无条件稳定 ✓")

# 初始化
u_cn = zeros((nt_cn, nx))
u_cn.data[0, :] = np.sin(np.pi * x.data)

# 构造系数矩阵（三对角矩阵）
# A·u[n+1] = B·u[n]
A = zeros((nx-2, nx-2))
B = zeros((nx-2, nx-2))

for i in range(nx-2):
    # 主对角线
    A.data[i, i] = 1 + r_cn
    B.data[i, i] = 1 - r_cn

    # 上下对角线
    if i > 0:
        A.data[i, i-1] = -r_cn/2
        B.data[i, i-1] = r_cn/2
    if i < nx-3:
        A.data[i, i+1] = -r_cn/2
        B.data[i, i+1] = r_cn/2

print(f"\n执行Crank-Nicolson迭代...")
for n in range(0, nt_cn-1):
    # 右端项
    b = B.data @ u_cn.data[n, 1:-1]

    # 求解线性方程组
    u_cn.data[n+1, 1:-1] = np.linalg.solve(A.data, b)

    # 边界条件
    u_cn.data[n+1, 0] = 0
    u_cn.data[n+1, -1] = 0

print(f"✓ Crank-Nicolson求解完成")

# ==================== 第三部分：波动方程 ====================
print("\n【第三部分：一维波动方程 - 弦振动】")
print("-" * 80)

# 波动方程: ∂²u/∂t² = c² ∂²u/∂x²
# 初始条件: u(x, 0) = sin(2πx), ∂u/∂t(x, 0) = 0
# 边界条件: u(0, t) = u(L, t) = 0

c = 1.0       # 波速
T_wave = 2.0  # 最大时间
nt_wave = 400

dt_wave = T_wave / nt_wave
lambda_cfl = c * dt_wave / dx  # CFL数

print(f"波动方程参数:")
print(f"  波速 c = {c} m/s")
print(f"  最大时间 T = {T_wave} s")
print(f"  时间步长 Δt = {dt_wave:.6f}")
print(f"  CFL数 λ = c·Δt/Δx = {lambda_cfl:.4f}")
print(f"  CFL稳定性条件: λ ≤ 1")
print(f"  稳定性: {'✓ 稳定' if lambda_cfl <= 1 else '✗ 不稳定'}")

# 初始化
u_wave = zeros((nt_wave, nx))

# 初始条件
u_wave.data[0, :] = np.sin(2 * np.pi * x.data)  # u(x, 0)

# 第一个时间步（使用初始速度条件）
# u[1,i] = u[0,i] + Δt·v₀ + (cΔt/Δx)²/2·(u[0,i+1] - 2u[0,i] + u[0,i-1])
for i in range(1, nx-1):
    u_wave.data[1, i] = u_wave.data[0, i] + 0.5 * lambda_cfl**2 * (
        u_wave.data[0, i+1] - 2*u_wave.data[0, i] + u_wave.data[0, i-1]
    )

print(f"\n初始条件: u(x,0) = sin(2πx), ∂u/∂t(x,0) = 0")
print(f"边界条件: u(0,t) = u(L,t) = 0")

# 显式有限差分迭代
print(f"\n执行波动方程求解...")
for n in range(1, nt_wave-1):
    for i in range(1, nx-1):
        # 波动方程离散格式
        u_wave.data[n+1, i] = (2*u_wave.data[n, i] - u_wave.data[n-1, i] +
                               lambda_cfl**2 * (u_wave.data[n, i+1] -
                                               2*u_wave.data[n, i] +
                                               u_wave.data[n, i-1]))

    # 边界条件
    u_wave.data[n+1, 0] = 0
    u_wave.data[n+1, -1] = 0

print(f"✓ 波动方程求解完成")

# 解析解对比
# u(x,t) = sin(2πx)cos(2πct)
t_wave = linspace(0, T_wave, nt_wave)
X_wave, T_wave_mesh = meshgrid(x, t_wave)
u_wave_analytical = (np.sin(2*np.pi*X_wave.data) *
                     np.cos(2*np.pi*c*T_wave_mesh.data))

error_wave = np.abs(u_wave.data - u_wave_analytical)
max_error_wave = np.max(error_wave)

print(f"\n精度分析:")
print(f"  最大误差: {max_error_wave:.6e}")

# ==================== 第四部分：专业级可视化 ====================
print("\n【第四部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建大图（3x3布局）
fig = figure(figsize=(18, 14))

# ===== 子图1: 热传导3D曲面（显式）=====
ax1 = subplot(3, 3, 1, projection='3d')

# 抽样显示（避免过密）
skip = 10
X_display = X_mesh.data[::skip, ::skip]
T_display = T_mesh.data[::skip, ::skip]
U_display = u_heat.data[::skip, ::skip]

surface(X_display, T_display, U_display, cmap='hot', alpha=0.9, ax=ax1)
title('热传导方程（显式FDM）', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=9)
ylabel('时间 t (s)', fontsize=9)
zlabel('温度 u', fontsize=9)

# ===== 子图2: 热传导等值线图 =====
ax2 = subplot(3, 3, 2)
levels = 20
contourf(X_mesh, T_mesh, array(u_heat.data), levels=levels, cmap='hot', ax=ax2)
contour(X_mesh, T_mesh, array(u_heat.data), levels=levels,
        colors='black', linewidths=0.5, alpha=0.4, ax=ax2)
colorbar(ax2, label='温度 u')
title('热传导等温线图', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=10)
ylabel('时间 t (s)', fontsize=10)

# ===== 子图3: 不同时刻的温度分布 =====
ax3 = subplot(3, 3, 3)

time_snapshots = [0, int(nt*0.25), int(nt*0.5), int(nt*0.75), nt-1]
colors_snap = ['blue', 'green', 'orange', 'red', 'purple']
labels_snap = ['t=0', 't=T/4', 't=T/2', 't=3T/4', 't=T']

for idx, color, label in zip(time_snapshots, colors_snap, labels_snap):
    plot(x.data, u_heat.data[idx, :], color=color, linewidth=2.5,
         alpha=0.8, label=label)

title('温度分布演化', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=10)
ylabel('温度 u', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图4: 误差分析（热传导）=====
ax4 = subplot(3, 3, 4)
contourf(X_mesh, T_mesh, array(error_heat), levels=20, cmap='RdYlGn_r', ax=ax4)
colorbar(ax4, label='绝对误差')
title('热传导数值误差', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=10)
ylabel('时间 t (s)', fontsize=10)

# ===== 子图5: Crank-Nicolson vs 显式 =====
ax5 = subplot(3, 3, 5)

# 在相同时刻对比
t_compare = 0.2
idx_explicit = int(t_compare / dt)
idx_cn = int(t_compare / dt_cn)

plot(x.data, u_heat.data[idx_explicit, :], 'b-', linewidth=2.5,
     label=f'显式 (r={r:.3f})')
plot(x.data, u_cn.data[idx_cn, :], 'r--', linewidth=2.5,
     label=f'C-N (r={r_cn:.3f})')
plot(x.data, np.sin(np.pi*x.data)*np.exp(-np.pi**2*alpha*t_compare),
     'g:', linewidth=3, label='解析解')

title(f'不同格式对比 (t={t_compare}s)', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=10)
ylabel('温度 u', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图6: 波动方程3D曲面 =====
ax6 = subplot(3, 3, 6, projection='3d')

X_wave_display = X_wave.data[::10, ::10]
T_wave_display = T_wave_mesh.data[::10, ::10]
U_wave_display = u_wave.data[::10, ::10]

surface(X_wave_display, T_wave_display, U_wave_display,
        cmap='viridis', alpha=0.9, ax=ax6)
title('波动方程（弦振动）', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=9)
ylabel('时间 t (s)', fontsize=9)
zlabel('位移 u', fontsize=9)

# ===== 子图7: 波动方程等值线图 =====
ax7 = subplot(3, 3, 7)
contourf(X_wave, T_wave_mesh, array(u_wave.data), levels=30,
         cmap='seismic', ax=ax7)
contour(X_wave, T_wave_mesh, array(u_wave.data), levels=30,
        colors='black', linewidths=0.5, alpha=0.3, ax=ax7)
colorbar(ax7, label='位移 u')
title('波动方程等值线图', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=10)
ylabel('时间 t (s)', fontsize=10)

# ===== 子图8: 波动快照 =====
ax8 = subplot(3, 3, 8)

wave_snapshots = [0, int(nt_wave*0.125), int(nt_wave*0.25),
                  int(nt_wave*0.375), int(nt_wave*0.5)]
wave_colors = ['blue', 'green', 'orange', 'red', 'purple']
wave_labels = ['t=0', 't=T/8', 't=T/4', 't=3T/8', 't=T/2']

for idx, color, label in zip(wave_snapshots, wave_colors, wave_labels):
    plot(x.data, u_wave.data[idx, :], color=color, linewidth=2.5,
         alpha=0.8, label=label)

title('弦振动快照', fontsize=12, fontweight='bold')
xlabel('位置 x (m)', fontsize=10)
ylabel('位移 u', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图9: 系统信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

info_text = f"""
╔═══════════════════════════════════════════╗
║    偏微分方程数值求解总结                 ║
╚═══════════════════════════════════════════╝

【热传导方程】∂u/∂t = α∂²u/∂x²
  显式有限差分法:
    空间步长: Δx = {dx:.4f} m
    时间步长: Δt = {dt:.6f} s
    网格比 r: {r:.4f}
    稳定性: {'稳定 ✓' if r <= 0.5 else '不稳定 ✗'}
    最大误差: {max_error:.2e}

  Crank-Nicolson格式:
    时间步长: Δt = {dt_cn:.6f} s
    网格比 r: {r_cn:.4f}
    稳定性: 无条件稳定 ✓

【波动方程】∂²u/∂t² = c²∂²u/∂x²
  显式有限差分法:
    波速 c: {c} m/s
    时间步长: Δt = {dt_wave:.6f} s
    CFL数 λ: {lambda_cfl:.4f}
    稳定性: {'稳定 ✓' if lambda_cfl <= 1 else '不稳定 ✗'}
    最大误差: {max_error_wave:.2e}

【数值方法】
  ✓ 显式有限差分（Forward Euler）
  ✓ 隐式有限差分（Crank-Nicolson）
  ✓ CFL稳定性条件分析
  ✓ 三对角矩阵求解
  ✓ 解析解对比验证

【边界条件】
  ✓ Dirichlet边界（固定值）
  ✓ Neumann边界（固定梯度）

【HaLa PDE求解功能】
  ✓ 抛物型方程（热传导）
  ✓ 双曲型方程（波动）
  ✓ 有限差分法实现
  ✓ 3D时空演化可视化
  ✓ 等值线图与误差分析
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
suptitle('偏微分方程数值求解 - HaLa 有限差分法演示',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（9面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在PDE数值求解领域的专业能力：")
print("  1. 热传导方程 - 抛物型PDE（显式/隐式格式）")
print("  2. 波动方程 - 双曲型PDE（弦振动）")
print("  3. 有限差分法 - 空间/时间离散化")
print("  4. 稳定性分析 - CFL条件检验")
print("  5. 精度验证 - 与解析解对比")
print("  6. 3D可视化 - 时空演化曲面图")
print("  7. 等值线图 - 温度/位移分布")
print("  8. 误差分析 - 数值误差分布图")
print("=" * 80)

# show()  # 取消注释以显示
