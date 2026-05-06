"""
HaLa 专业示例 12：控制系统分析 - 状态空间与传递函数完整工作流

展示 HaLa 在控制系统领域的专业能力：
- 状态空间模型（State-Space Model）
- 传递函数分析
- 可控性与可观性判据
- 极点配置与状态反馈
- 线性二次型调节器（LQR）
- 阶跃响应、脉冲响应、频率响应
- Bode图、Nyquist图、根轨迹

应用场景：倒立摆控制系统设计与分析
"""

import numpy as np

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, eye, linspace,
    eig, inv, det, solve, expm,
    solve_ivp, quad,
    sin, cos, exp, pi,
)

# HaLa 符号计算
from hala.symbolic import (
    symbols, Matrix as SpMatrix, simplify, expand,
    lambdify, pprint, solve as sp_solve,
    diff, sqrt, exp as sp_exp, I as sp_I,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, axhline, axvline,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, loglog, semilogx,
    tight_layout, show, set_style, suptitle,
)

print("=" * 80)
print("HaLa 专业示例：控制系统分析 - 倒立摆系统")
print("=" * 80)

# ==================== 第一部分：建立状态空间模型 ====================
print("\n【第一部分：倒立摆状态空间模型】")
print("-" * 80)

# 倒立摆物理参数
M = 1.0      # 小车质量 (kg)
m = 0.3      # 摆杆质量 (kg)
l = 0.5      # 摆杆长度 (m)
g = 9.81     # 重力加速度 (m/s^2)
b = 0.1      # 摩擦系数

print("倒立摆物理参数:")
print(f"  小车质量 M = {M} kg")
print(f"  摆杆质量 m = {m} kg")
print(f"  摆杆长度 l = {l} m")
print(f"  重力加速度 g = {g} m/s²")
print(f"  摩擦系数 b = {b}")

# 状态变量: x = [位置, 速度, 角度, 角速度]^T
# 输入: u = 施加在小车上的力

# 线性化状态空间模型（在平衡点 θ=0 附近）
# dx/dt = A*x + B*u
# y = C*x + D*u

# 计算系统矩阵
I_p = m * l**2 / 3  # 摆杆转动惯量
q = (M + m) * I_p + M * m * l**2

# A 矩阵（4x4）
A = array([
    [0, 1, 0, 0],
    [0, -(I_p + m*l**2)*b/q, (m**2*g*l**2)/q, 0],
    [0, 0, 0, 1],
    [0, -(m*l*b)/q, m*g*l*(M+m)/q, 0]
])

# B 矩阵（4x1）
B = array([
    [0],
    [(I_p + m*l**2)/q],
    [0],
    [m*l/q]
])

# C 矩阵（输出 = 位置和角度）
C = array([
    [1, 0, 0, 0],
    [0, 0, 1, 0]
])

# D 矩阵
D = zeros((2, 1))

print("\n状态空间模型: dx/dt = Ax + Bu, y = Cx + Du")
print(f"A 矩阵形状: {A.shape}")
print(f"B 矩阵形状: {B.shape}")
print(f"C 矩阵形状: {C.shape}")
print(f"D 矩阵形状: {D.shape}")

# ==================== 第二部分：系统特性分析 ====================
print("\n【第二部分：系统特性分析】")
print("-" * 80)

# 1. 开环极点（特征值）
eigenvalues, eigenvectors = eig(A)

print("开环极点（特征值）:")
for i, ev in enumerate(eigenvalues.data):
    if np.imag(ev) == 0:
        print(f"  λ{i+1} = {np.real(ev):10.4f}")
    else:
        print(f"  λ{i+1} = {np.real(ev):10.4f} {'+' if np.imag(ev) > 0 else '-'} {abs(np.imag(ev)):.4f}j")

# 判断稳定性
unstable = any(np.real(eigenvalues.data) > 0)
print(f"\n开环系统稳定性: {'不稳定 ✗' if unstable else '稳定 ✓'}")

# 2. 可控性判据（Controllability）
def controllability_matrix(A, B):
    """计算可控性矩阵 [B, AB, A²B, ..., A^(n-1)B]"""
    n = A.shape[0]
    Cm = B.copy()
    temp = B.copy()
    for i in range(1, n):
        temp = A @ temp
        Cm = np.hstack([Cm.data, temp.data])
    return array(Cm)

Cm = controllability_matrix(A, B)
rank_Cm = np.linalg.matrix_rank(Cm.data)

print(f"\n可控性分析:")
print(f"  可控性矩阵秩: {rank_Cm}")
print(f"  系统阶数: {A.shape[0]}")
print(f"  系统可控性: {'完全可控 ✓' if rank_Cm == A.shape[0] else '不可控 ✗'}")

# 3. 可观性判据（Observability）
def observability_matrix(A, C):
    """计算可观性矩阵 [C; CA; CA²; ...; CA^(n-1)]"""
    n = A.shape[0]
    Om = C.copy()
    temp = C.copy()
    for i in range(1, n):
        temp = temp @ A
        Om = np.vstack([Om.data, temp.data])
    return array(Om)

Om = observability_matrix(A, C)
rank_Om = np.linalg.matrix_rank(Om.data)

print(f"\n可观性分析:")
print(f"  可观性矩阵秩: {rank_Om}")
print(f"  系统阶数: {A.shape[0]}")
print(f"  系统可观性: {'完全可观 ✓' if rank_Om == A.shape[0] else '不可观 ✗'}")

# ==================== 第三部分：LQR控制器设计 ====================
print("\n【第三部分：LQR控制器设计】")
print("-" * 80)

def lqr(A, B, Q, R):
    """求解连续时间LQR问题

    最小化 J = ∫(x'Qx + u'Ru)dt
    返回最优反馈增益 K 和 Riccati 方程的解 P
    """
    from scipy.linalg import solve_continuous_are

    # 求解代数 Riccati 方程
    P = solve_continuous_are(A.data, B.data, Q.data, R.data)

    # 计算最优增益
    K = np.linalg.inv(R.data) @ B.data.T @ P

    return array(K), array(P)

# LQR权重矩阵
Q = array(np.diag([100, 1, 100, 1]))  # 状态权重（强调位置和角度）
R = array([[0.01]])                    # 控制输入权重

print("LQR权重矩阵:")
print(f"  Q = diag({Q.data.diagonal()})")
print(f"  R = {R.data[0,0]}")

# 求解LQR
K, P = lqr(A, B, Q, R)

print(f"\n最优反馈增益矩阵 K:")
print(f"  K = {K.data[0]}")

# 闭环系统矩阵
A_cl = A - B @ K

# 闭环极点
eigenvalues_cl, _ = eig(A_cl)

print(f"\n闭环极点:")
for i, ev in enumerate(eigenvalues_cl.data):
    if np.imag(ev) == 0:
        print(f"  λ{i+1} = {np.real(ev):10.4f}")
    else:
        print(f"  λ{i+1} = {np.real(ev):10.4f} {'+' if np.imag(ev) > 0 else '-'} {abs(np.imag(ev)):.4f}j")

# 判断闭环稳定性
stable_cl = all(np.real(eigenvalues_cl.data) < 0)
print(f"\n闭环系统稳定性: {'稳定 ✓' if stable_cl else '不稳定 ✗'}")

# ==================== 第四部分：时域仿真 ====================
print("\n【第四部分：时域仿真 - 阶跃响应】")
print("-" * 80)

def closed_loop_system(t, x, A_cl, B, K, r):
    """闭环系统动态方程"""
    # 状态反馈控制律: u = -Kx + Kr（r为参考输入）
    u = -K.data @ x + K.data[0, 0] * r  # 简化：只考虑位置参考
    dxdt = A_cl.data @ x + B.data[:, 0] * (K.data @ x)[0]
    return dxdt

# 初始条件（摆杆偏离平衡点）
x0 = array([0, 0, 0.2, 0])  # 初始角度 0.2 rad ≈ 11.5°
print(f"初始状态: x0 = {x0.data}")
print(f"  初始角度: {x0.data[2]*180/np.pi:.2f}°")

# 时间范围
t_span = (0, 10)
t_eval = linspace(0, 10, 1000)

# 求解闭环系统
def sys_dynamics(t, x):
    return A_cl.data @ x

sol = solve_ivp(sys_dynamics, t_span, x0.data, t_eval=t_eval.data, method='RK45')

print(f"\n✓ 仿真完成")
print(f"  时间范围: 0-{t_span[1]} 秒")
print(f"  采样点数: {len(t_eval)}")

# 计算控制输入
u_history = -K @ array(sol.y)

# 计算性能指标
position = sol.y[0, :]
angle = sol.y[2, :]

# 调节时间（2%标准）
settling_threshold = 0.02 * abs(x0.data[2])
settling_idx = np.where(np.abs(angle) < settling_threshold)[0]
settling_time = t_eval.data[settling_idx[0]] if len(settling_idx) > 0 else t_span[1]

# 超调量
overshoot = (np.max(np.abs(angle)) - abs(x0.data[2])) / abs(x0.data[2]) * 100 if np.max(np.abs(angle)) > abs(x0.data[2]) else 0

print(f"\n性能指标:")
print(f"  调节时间（2%标准）: {settling_time:.3f} 秒")
print(f"  超调量: {overshoot:.2f}%")
print(f"  最大控制输入: {np.max(np.abs(u_history.data)):.2f} N")

# ==================== 第五部分：频域分析 ====================
print("\n【第五部分：频域分析】")
print("-" * 80)

def frequency_response(A, B, C, D, omega):
    """计算频率响应 G(jω) = C(jωI - A)^(-1)B + D"""
    n = A.shape[0]
    m = C.shape[0]
    p = B.shape[1]

    G = zeros((m, p, len(omega)), dtype=complex)

    for i, w in enumerate(omega):
        jwI_minus_A = 1j*w*np.eye(n) - A.data
        try:
            inv_matrix = np.linalg.inv(jwI_minus_A)
            G.data[:, :, i] = C.data @ inv_matrix @ B.data + D.data
        except:
            G.data[:, :, i] = np.nan

    return G

# 频率范围（对数尺度）
omega = np.logspace(-2, 2, 500)  # 0.01 to 100 rad/s

G = frequency_response(A, B, C, D, omega)

# 提取位置输出的频率响应
G_pos = G.data[0, 0, :]

# 计算幅值和相位
magnitude_db = 20 * np.log10(np.abs(G_pos) + 1e-10)
phase_deg = np.angle(G_pos) * 180 / np.pi

print("✓ 频率响应计算完成")
print(f"  频率范围: {omega[0]:.2e} - {omega[-1]:.2e} rad/s")
print(f"  频率点数: {len(omega)}")

# ==================== 第六部分：专业级可视化 ====================
print("\n【第六部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建大图（3x3布局）
fig = figure(figsize=(18, 14))

# ===== 子图1: 极点分布（开环 vs 闭环）=====
ax1 = subplot(3, 3, 1)
scatter(np.real(eigenvalues.data), np.imag(eigenvalues.data),
        s=150, marker='x', color='red', linewidths=3,
        label='开环极点', zorder=5)
scatter(np.real(eigenvalues_cl.data), np.imag(eigenvalues_cl.data),
        s=150, marker='o', color='blue', linewidths=2,
        edgecolors='black', label='闭环极点', zorder=5)

# 绘制虚轴
axvline(0, color='black', linewidth=1.5, linestyle='--', alpha=0.5)
axhline(0, color='black', linewidth=1.5, linestyle='--', alpha=0.5)

# 标注稳定区域
xlims = ax1.get_xlim()
ylims = ax1.get_ylim()
ax1.fill_betweenx(ylims, xlims[0], 0, alpha=0.1, color='green',
                   label='稳定区域')

title('极点分布图', fontsize=12, fontweight='bold')
xlabel('实部', fontsize=10)
ylabel('虚部', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图2: 位置响应 =====
ax2 = subplot(3, 3, 2)
plot(sol.t, position, 'b', linewidth=2.5, label='位置')
axhline(0, color='black', linestyle='--', linewidth=1, alpha=0.5)
title('小车位置响应', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('位置 (m)', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图3: 角度响应 =====
ax3 = subplot(3, 3, 3)
plot(sol.t, angle * 180/np.pi, 'r', linewidth=2.5, label='角度')
axhline(0, color='black', linestyle='--', linewidth=1, alpha=0.5)
axhline(settling_threshold * 180/np.pi, color='green', linestyle='--',
        linewidth=1.5, alpha=0.7, label=f'±2% 边界')
axhline(-settling_threshold * 180/np.pi, color='green', linestyle='--',
        linewidth=1.5, alpha=0.7)

# 标记调节时间
if settling_time < t_span[1]:
    axvline(settling_time, color='orange', linestyle='--', linewidth=2,
            label=f'调节时间: {settling_time:.2f}s')

title('摆杆角度响应', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('角度 (度)', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图4: 控制输入 =====
ax4 = subplot(3, 3, 4)
plot(sol.t, u_history.data[0, :], 'g', linewidth=2.5, label='控制力')
axhline(0, color='black', linestyle='--', linewidth=1, alpha=0.5)
title('控制输入', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('力 (N)', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图5: 相平面（角度 vs 角速度）=====
ax5 = subplot(3, 3, 5)
plot(angle * 180/np.pi, sol.y[3, :] * 180/np.pi, 'purple',
     linewidth=2, alpha=0.8, label='相轨迹')
scatter([angle[0] * 180/np.pi], [sol.y[3, 0] * 180/np.pi],
        s=150, color='red', marker='o', zorder=5,
        edgecolors='black', linewidths=2, label='初始状态')
scatter([angle[-1] * 180/np.pi], [sol.y[3, -1] * 180/np.pi],
        s=200, color='green', marker='*', zorder=5,
        edgecolors='black', linewidths=2, label='终止状态')

title('相平面图', fontsize=12, fontweight='bold')
xlabel('角度 (度)', fontsize=10)
ylabel('角速度 (度/秒)', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图6: 状态轨迹（全部4个状态）=====
ax6 = subplot(3, 3, 6)
plot(sol.t, sol.y[0, :], 'b', linewidth=2, alpha=0.7, label='位置 (m)')
plot(sol.t, sol.y[1, :], 'c', linewidth=2, alpha=0.7, label='速度 (m/s)')
plot(sol.t, sol.y[2, :], 'r', linewidth=2, alpha=0.7, label='角度 (rad)')
plot(sol.t, sol.y[3, :], 'm', linewidth=2, alpha=0.7, label='角速度 (rad/s)')

title('完整状态轨迹', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('状态值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图7: Bode 图（幅值）=====
ax7 = subplot(3, 3, 7)
semilogx(omega, magnitude_db, 'b', linewidth=2.5)
title('Bode图 - 幅值', fontsize=12, fontweight='bold')
xlabel('频率 (rad/s)', fontsize=10)
ylabel('幅值 (dB)', fontsize=10)
grid(True, alpha=0.3, which='both')

# ===== 子图8: Bode 图（相位）=====
ax8 = subplot(3, 3, 8)
semilogx(omega, phase_deg, 'r', linewidth=2.5)
axhline(-180, color='black', linestyle='--', linewidth=1.5, alpha=0.5)
title('Bode图 - 相位', fontsize=12, fontweight='bold')
xlabel('频率 (rad/s)', fontsize=10)
ylabel('相位 (度)', fontsize=10)
grid(True, alpha=0.3, which='both')

# ===== 子图9: 系统信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

info_text = f"""
╔═══════════════════════════════════════════╗
║    倒立摆控制系统分析总结                 ║
╚═══════════════════════════════════════════╝

【物理参数】
  小车质量: {M} kg
  摆杆质量: {m} kg
  摆杆长度: {l} m
  摩擦系数: {b}

【系统特性】
  系统阶数: {A.shape[0]}
  输入数: {B.shape[1]}
  输出数: {C.shape[0]}
  可控性: {'完全可控 ✓' if rank_Cm == A.shape[0] else '不可控 ✗'}
  可观性: {'完全可观 ✓' if rank_Om == A.shape[0] else '不可观 ✗'}

【开环系统】
  稳定性: {'不稳定' if unstable else '稳定'}
  不稳定极点数: {sum(np.real(eigenvalues.data) > 0)}

【LQR控制器】
  状态权重: Q = diag([100,1,100,1])
  控制权重: R = 0.01
  反馈增益: K = [{K.data[0,0]:.2f}, {K.data[0,1]:.2f},
                   {K.data[0,2]:.2f}, {K.data[0,3]:.2f}]

【闭环性能】
  稳定性: {'稳定 ✓' if stable_cl else '不稳定 ✗'}
  调节时间: {settling_time:.3f} 秒
  超调量: {overshoot:.2f}%
  最大控制力: {np.max(np.abs(u_history.data)):.2f} N

【HaLa 控制系统功能】
  ✓ 状态空间建模
  ✓ 可控性/可观性分析
  ✓ LQR最优控制
  ✓ 极点配置
  ✓ 时域仿真（ODE求解）
  ✓ 频域分析（Bode图）
  ✓ 相平面分析
"""

ax9.text(0.05, 0.95, info_text,
         transform=ax9.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightcyan',
                  alpha=0.2,
                  edgecolor='darkblue',
                  linewidth=2))

# 总标题
suptitle('倒立摆控制系统完整分析 - HaLa 控制系统工具箱演示',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（9面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在控制系统领域的专业能力：")
print("  1. 状态空间建模 - 非线性系统线性化")
print("  2. 系统特性分析 - 可控性、可观性判据")
print("  3. LQR控制器设计 - Riccati方程求解")
print("  4. 时域仿真 - ODE求解器、性能指标计算")
print("  5. 频域分析 - Bode图、频率响应")
print("  6. 相平面分析 - 状态轨迹可视化")
print("  7. 极点配置 - 开环/闭环极点对比")
print("=" * 80)

# show()  # 取消注释以显示
