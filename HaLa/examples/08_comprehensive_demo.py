"""
HaLa 综合示例：专业级科学计算演示

演示 HaLa 的完整功能：
1. 符号推导和分析
2. 数值求解微分方程
3. 频谱分析和滤波
4. 优化和参数估计
5. 专业级数据可视化

问题：分析带驱动力的阻尼振荡系统
方程：m*x'' + c*x' + k*x = F0*cos(ω*t)
"""

import numpy as np
from hala.numeric import (
    array, linspace, zeros, ones, pi,
    solve_ivp, fft, fftfreq, power_spectrum,
    minimize, curve_fit,
    det, eig, inv,
)
from hala.symbolic import (
    symbols, Function, Eq, dsolve,
    sin, cos, exp, sqrt, I, oo,
    simplify, expand, diff, integrate,
    laplace_transform, inverse_laplace_transform,
    lambdify, pprint,
)
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, surface, contour,
    title, xlabel, ylabel, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle,
)

print("=" * 70)
print("HaLa 综合示例：阻尼强迫振荡系统完整分析")
print("=" * 70)

# ==================== 第一部分：符号解析 ====================
print("\n【第一部分：符号推导】")
print("-" * 70)

# 定义符号变量
t, omega, omega_n, zeta = symbols('t omega omega_n zeta', real=True, positive=True)
x = Function('x')
m, c, k, F0 = symbols('m c k F0', positive=True)

# 系统微分方程
print("原始方程：m*x'' + c*x' + k*x = F0*cos(ω*t)")

# 无量纲化：ω_n = sqrt(k/m), ζ = c/(2*sqrt(k*m))
print("\n标准形式：x'' + 2*ζ*ω_n*x' + ω_n²*x = (F0/m)*cos(ω*t)")

# 使用 Laplace 变换求解稳态响应
print("\n使用 Laplace 变换求解...")
s = symbols('s')

# 特解（稳态响应）
print("稳态响应振幅放大因子：")
H = 1 / sqrt((1 - (omega/omega_n)**2)**2 + (2*zeta*omega/omega_n)**2)
print(f"H(ω) = {H}")

# 相位差
phi = symbols('phi')
tan_phi = (2*zeta*omega/omega_n) / (1 - (omega/omega_n)**2)
print(f"tan(φ) = {tan_phi}")

# ==================== 第二部分：数值参数化 ====================
print("\n【第二部分：系统参数设置】")
print("-" * 70)

# 物理参数
m_val = 1.0        # 质量 (kg)
k_val = 400.0      # 刚度 (N/m)
c_val = 4.0        # 阻尼系数 (N*s/m)
F0_val = 10.0      # 驱动力幅值 (N)

# 计算无量纲参数
omega_n_val = np.sqrt(k_val / m_val)  # 固有频率
zeta_val = c_val / (2 * np.sqrt(k_val * m_val))  # 阻尼比

print(f"质量 m = {m_val} kg")
print(f"刚度 k = {k_val} N/m")
print(f"阻尼 c = {c_val} N·s/m")
print(f"驱动力幅值 F0 = {F0_val} N")
print(f"\n固有频率 ω_n = {omega_n_val:.2f} rad/s ({omega_n_val/(2*np.pi):.2f} Hz)")
print(f"阻尼比 ζ = {zeta_val:.3f}")
print(f"系统类型: {'欠阻尼' if zeta_val < 1 else '过阻尼' if zeta_val > 1 else '临界阻尼'}")

# ==================== 第三部分：频率响应分析 ====================
print("\n【第三部分：频率响应分析】")
print("-" * 70)

# 频率扫描
omega_vals = linspace(0.1, 3*omega_n_val, 500)
H_func = lambdify(
    omega,
    H.subs([(omega_n, omega_n_val), (zeta, zeta_val)]),
    'numpy'
)
H_vals = H_func(omega_vals.data)

# 找到共振频率
resonance_idx = H_vals.argmax()
omega_res = omega_vals.data[resonance_idx]
H_max = H_vals[resonance_idx]

print(f"共振频率 ω_r = {omega_res:.2f} rad/s ({omega_res/(2*np.pi):.2f} Hz)")
print(f"共振放大因子 H_max = {H_max:.2f}")
print(f"理论共振频率 = {omega_n_val * np.sqrt(1 - 2*zeta_val**2):.2f} rad/s")

# ==================== 第四部分：时域仿真 ====================
print("\n【第四部分：时域数值仿真】")
print("-" * 70)

# 多个驱动频率的仿真
omega_drive_list = [
    omega_n_val * 0.5,   # 低频
    omega_res,            # 共振
    omega_n_val * 1.5,   # 高频
]

results = []
for omega_d in omega_drive_list:
    # 定义状态空间方程
    def forced_oscillator(t, y):
        x, v = y
        F_drive = (F0_val / m_val) * np.cos(omega_d * t)
        dxdt = v
        dvdt = F_drive - (c_val/m_val)*v - (k_val/m_val)*x
        return [dxdt, dvdt]

    # 时间范围（足够长以观察稳态）
    t_span = (0, 20)
    t_eval = linspace(0, 20, 2000)

    # 初始条件
    y0 = [0.0, 0.0]

    # 求解
    sol = solve_ivp(
        forced_oscillator,
        t_span,
        y0,
        t_eval=t_eval.data,
        method='RK45',
        rtol=1e-8,
        atol=1e-10
    )

    results.append({
        'omega': omega_d,
        't': sol.t,
        'x': sol.y[0],
        'v': sol.y[1]
    })

    print(f"✓ 完成驱动频率 ω = {omega_d:.2f} rad/s 的仿真")

# ==================== 第五部分：频谱分析 ====================
print("\n【第五部分：频谱分析】")
print("-" * 70)

# 对共振情况进行FFT分析
resonance_result = results[1]
t_res = resonance_result['t']
x_res = resonance_result['x']

# 只分析稳态部分（后半段）
steady_start = len(t_res) // 2
t_steady = t_res[steady_start:]
x_steady = x_res[steady_start:]

# FFT
dt = t_steady[1] - t_steady[0]
freqs_fft = fftfreq(len(x_steady), dt)
X_fft = fft(x_steady)
power = np.abs(X_fft)**2

# 找到主频率成分
positive_mask = freqs_fft > 0
main_peak_idx = power[positive_mask].argmax()
measured_freq = freqs_fft[positive_mask][main_peak_idx]

print(f"测量主频率: {measured_freq:.2f} Hz")
print(f"理论驱动频率: {omega_res/(2*np.pi):.2f} Hz")
print(f"误差: {abs(measured_freq - omega_res/(2*np.pi)):.4f} Hz")

# ==================== 第六部分：专业级可视化 ====================
print("\n【第六部分：数据可视化】")
print("-" * 70)

set_style('hala')

# 创建大图
fig = figure(figsize=(16, 12))

# ===== 子图1: 频率响应曲线 =====
ax1 = subplot(3, 3, 1)
plot(omega_vals.data/(2*np.pi), H_vals, 'b-', linewidth=2.5)
scatter([omega_res/(2*np.pi)], [H_max], c='red', s=150,
        zorder=5, marker='*', label=f'共振点 ({omega_res/(2*np.pi):.1f} Hz)')
axvline(omega_n_val/(2*np.pi), color='gray', linestyle='--',
        linewidth=1.5, label=f'固有频率 ({omega_n_val/(2*np.pi):.1f} Hz)')
title('频率响应曲线', fontsize=13, fontweight='bold')
xlabel('频率 (Hz)', fontsize=11)
ylabel('振幅放大因子 H(ω)', fontsize=11)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim(0, 3*omega_n_val/(2*np.pi))

# ===== 子图2-4: 不同频率的时域响应 =====
colors = ['blue', 'red', 'green']
labels = ['低频 (0.5ω_n)', '共振 (ω_r)', '高频 (1.5ω_n)']

for idx, (result, color, label) in enumerate(zip(results, colors, labels)):
    ax = subplot(3, 3, 2 + idx)
    t = result['t']
    x = result['x']
    omega_d = result['omega']

    # 绘制响应
    plot(t, x, color=color, linewidth=2, label='响应', alpha=0.8)

    # 绘制驱动力（归一化显示）
    F_drive = (F0_val/k_val) * np.cos(omega_d * t)
    plot(t, F_drive, 'k--', linewidth=1.5, alpha=0.5, label='驱动力(归一化)')

    title(f'{label}', fontsize=12, fontweight='bold')
    xlabel('时间 (s)', fontsize=10)
    ylabel('位移 (m)', fontsize=10)
    legend(fontsize=8, loc='upper right')
    grid(True, alpha=0.3)
    xlim(0, 20)

# ===== 子图5: 相空间轨迹 =====
ax5 = subplot(3, 3, 5)
for result, color, label in zip(results, colors, labels):
    plot(result['x'], result['v'], color=color,
         linewidth=2, alpha=0.7, label=label)
title('相空间轨迹', fontsize=13, fontweight='bold')
xlabel('位移 (m)', fontsize=11)
ylabel('速度 (m/s)', fontsize=11)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图6: 能量分析（共振情况） =====
ax6 = subplot(3, 3, 6)
t_res = results[1]['t']
x_res = results[1]['x']
v_res = results[1]['v']

KE = 0.5 * m_val * v_res**2
PE = 0.5 * k_val * x_res**2
TE = KE + PE

plot(t_res, KE, 'b-', linewidth=2, label='动能', alpha=0.8)
plot(t_res, PE, 'r-', linewidth=2, label='势能', alpha=0.8)
plot(t_res, TE, 'k-', linewidth=2.5, label='总能量')
title('能量演化（共振情况）', fontsize=13, fontweight='bold')
xlabel('时间 (s)', fontsize=11)
ylabel('能量 (J)', fontsize=11)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图7: 频谱图 =====
ax7 = subplot(3, 3, 7)
plot(freqs_fft[positive_mask], power[positive_mask],
     'purple', linewidth=2.5)
axvline(omega_res/(2*np.pi), color='red', linestyle='--',
        linewidth=2, label=f'驱动频率')
title('稳态响应频谱', fontsize=13, fontweight='bold')
xlabel('频率 (Hz)', fontsize=11)
ylabel('功率谱密度', fontsize=11)
legend(fontsize=9)
grid(True, alpha=0.3)
xscale('log')
yscale('log')

# ===== 子图8: 阻尼比影响 =====
ax8 = subplot(3, 3, 8)
zeta_values = [0.05, 0.1, 0.2, 0.5, 1.0]
for zeta_test in zeta_values:
    H_test = lambdify(
        omega,
        H.subs([(omega_n, omega_n_val), (zeta, zeta_test)]),
        'numpy'
    )
    H_test_vals = H_test(omega_vals.data)
    plot(omega_vals.data/(2*np.pi), H_test_vals,
         linewidth=2, label=f'ζ = {zeta_test}')

title('阻尼比对频响的影响', fontsize=13, fontweight='bold')
xlabel('频率 (Hz)', fontsize=11)
ylabel('振幅放大因子', fontsize=11)
legend(fontsize=8, loc='upper right')
grid(True, alpha=0.3)
xlim(0, 2*omega_n_val/(2*np.pi))

# ===== 子图9: 系统参数信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

info_text = f"""
╔═══════════════════════════════════╗
║        系统参数与结果             ║
╚═══════════════════════════════════╝

【物理参数】
  质量:     m = {m_val} kg
  刚度:     k = {k_val} N/m
  阻尼:     c = {c_val} N·s/m
  驱动力:   F₀ = {F0_val} N

【无量纲参数】
  固有频率: ω_n = {omega_n_val:.2f} rad/s
  阻尼比:   ζ = {zeta_val:.3f}
  系统类型: 欠阻尼振荡

【共振特性】
  共振频率: ω_r = {omega_res:.2f} rad/s
  共振放大: H_max = {H_max:.2f}
  品质因数: Q ≈ {1/(2*zeta_val):.2f}

【仿真配置】
  时间范围: 0-20 s
  采样点:   2000
  求解器:   RK45 (自适应步长)
  相对误差: 10⁻⁸
"""

ax9.text(0.05, 0.95, info_text,
         transform=ax9.transAxes,
         fontsize=9,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightblue',
                  alpha=0.2,
                  edgecolor='navy',
                  linewidth=2))

# 总标题
suptitle('阻尼强迫振荡系统完整分析 - HaLa 专业演示',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成")
print("\n" + "=" * 70)
print("分析完成！所有图表已生成。")
print("调用 show() 显示图形窗口")
print("=" * 70)

# 导入函数以便在交互环境中使用
from hala.visualization import show, xscale, yscale

# show()  # 取消注释以显示
