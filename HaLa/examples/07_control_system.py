"""
HaLa 示例：控制系统分析与设计

演示传递函数、频域分析、时域分析、控制器设计等功能。
"""

print("=" * 60)
print("HaLa 控制系统分析与设计示例")
print("=" * 60)

# ============ 1. 传递函数基础 ============
print("\n1. 传递函数基础")
print("-" * 40)

from hala.control import tf, ss, poles, zeros, dcgain, is_stable

# 创建传递函数 G(s) = 1/(s^2 + 2s + 1)
G = tf([1], [1, 2, 1])
print(f"传递函数 G(s):")
print(G)

print(f"\n极点: {poles(G)}")
print(f"零点: {zeros(G)}")
print(f"直流增益: {dcgain(G)}")
print(f"是否稳定: {is_stable(G)}")

# ============ 2. 状态空间模型 ============
print("\n2. 状态空间模型")
print("-" * 40)

from hala.control import tf2ss, ss2tf, is_controllable, is_observable

# 传递函数转状态空间
sys_ss = tf2ss(G)
print("状态空间模型:")
print(f"A = \n{sys_ss.A}")
print(f"B = \n{sys_ss.B}")
print(f"C = {sys_ss.C}")
print(f"D = {sys_ss.D}")
print(f"\n可控性: {is_controllable(sys_ss)}")
print(f"可观性: {is_observable(sys_ss)}")

# ============ 3. 时域响应 ============
print("\n3. 时域响应")
print("-" * 40)

from hala.control import step_response, impulse_response
import numpy as np

# 二阶系统
wn = 2  # 自然频率
zeta = 0.3  # 阻尼比
G2 = tf([wn**2], [1, 2*zeta*wn, wn**2])

print(f"二阶系统: ωn={wn}, ζ={zeta}")

# 阶跃响应
resp = step_response(G2)
print(f"阶跃响应稳态值: {resp.output[-1]:.4f}")

# 计算性能指标
y = resp.output
t = resp.time
y_max = np.max(y)
overshoot = (y_max - 1) * 100
print(f"超调量: {overshoot:.2f}%")

# 上升时间（10% 到 90%）
idx_10 = np.argmin(np.abs(y - 0.1))
idx_90 = np.argmin(np.abs(y - 0.9))
rise_time = t[idx_90] - t[idx_10]
print(f"上升时间: {rise_time:.4f} s")

# 绘图
from hala.visualization import figure, subplot, plot, title, xlabel, ylabel, grid, tight_layout, savefig, close, legend

figure(figsize=(12, 8))

subplot(2, 2, 1)
plot(resp.time, resp.output, 'b-', linewidth=2)
title('阶跃响应')
xlabel('时间 (s)')
ylabel('输出')
grid(True)

# 脉冲响应
resp_imp = impulse_response(G2)
subplot(2, 2, 2)
plot(resp_imp.time, resp_imp.output, 'r-', linewidth=2)
title('脉冲响应')
xlabel('时间 (s)')
ylabel('输出')
grid(True)

# 不同阻尼比的比较
subplot(2, 2, 3)
for z in [0.1, 0.3, 0.5, 0.7, 1.0]:
    G_z = tf([wn**2], [1, 2*z*wn, wn**2])
    r = step_response(G_z)
    plot(r.time, r.output, label=f'ζ={z}')
title('不同阻尼比的阶跃响应')
xlabel('时间 (s)')
ylabel('输出')
legend()
grid(True)

# 不同自然频率的比较
subplot(2, 2, 4)
for w in [1, 2, 3, 5]:
    G_w = tf([w**2], [1, 2*0.5*w, w**2])
    r = step_response(G_w)
    plot(r.time, r.output, label=f'ωn={w}')
title('不同自然频率的阶跃响应 (ζ=0.5)')
xlabel('时间 (s)')
ylabel('输出')
legend()
grid(True)

tight_layout()
savefig('07_control_time_response.png', dpi=150)
print("\n已保存: 07_control_time_response.png")
close()

# ============ 4. 频域分析 ============
print("\n4. 频域分析")
print("-" * 40)

from hala.control import bode, stability_margins, bode_plot

# 开环传递函数
K = 10
G_ol = tf([K], [1, 3, 2, 0])  # K/s(s+1)(s+2)

print(f"开环传递函数: G(s) = {K}/[s(s+1)(s+2)]")

# 稳定裕度
m = stability_margins(G_ol)
print(f"增益裕度: {m.gm_db:.2f} dB")
print(f"相位裕度: {m.pm:.2f}°")
print(f"增益交叉频率: {m.wcg:.4f} rad/s")
print(f"相位交叉频率: {m.wcp:.4f} rad/s")

# Bode 图
figure(figsize=(10, 8))
bode_plot(G_ol, margins=True, title='Bode 图 (带稳定裕度)')
savefig('07_control_bode.png', dpi=150)
print("已保存: 07_control_bode.png")
close()

# ============ 5. Nyquist 图 ============
print("\n5. Nyquist 图")
print("-" * 40)

from hala.control import nyquist_plot

figure(figsize=(8, 8))
nyquist_plot(G_ol, title='Nyquist 图')
savefig('07_control_nyquist.png', dpi=150)
print("已保存: 07_control_nyquist.png")
close()

# ============ 6. 根轨迹 ============
print("\n6. 根轨迹")
print("-" * 40)

from hala.control import root_locus

# 开环传递函数（不含增益）
G_rl = tf([1], [1, 3, 2, 0])

figure(figsize=(10, 8))
roots, gains = root_locus(G_rl, plot=True)
savefig('07_control_rlocus.png', dpi=150)
print("已保存: 07_control_rlocus.png")
close()

# ============ 7. 控制器设计 ============
print("\n7. 控制器设计")
print("-" * 40)

from hala.control import pid, feedback, place, lqr

# 7.1 PID 控制
print("\n7.1 PID 控制器设计")
G_plant = tf([1], [1, 1, 0])  # 被控对象: 1/s(s+1)

# 手动设计 PID
Kp, Ki, Kd = 10, 5, 2
C_pid = pid(Kp, Ki, Kd, Tf=0.01)
print(f"PID 参数: Kp={Kp}, Ki={Ki}, Kd={Kd}")

# 闭环系统
T_cl = feedback(C_pid * G_plant)

# 比较开环和闭环响应
figure(figsize=(12, 5))

subplot(1, 2, 1)
resp_ol = step_response(G_plant)
resp_cl = step_response(T_cl)
plot(resp_ol.time, resp_ol.output, 'b--', label='开环')
plot(resp_cl.time, resp_cl.output, 'r-', linewidth=2, label='闭环 (PID)')
title('PID 控制效果')
xlabel('时间 (s)')
ylabel('输出')
legend()
grid(True)

# 7.2 极点配置
print("\n7.2 极点配置")
A = [[0, 1], [0, 0]]  # 双积分器
B = [[0], [1]]

desired_poles = [-2, -3]
K = place(A, B, desired_poles)
print(f"期望极点: {desired_poles}")
print(f"状态反馈增益 K: {K}")

# 验证闭环极点
A_cl = np.array(A) - np.array(B) @ K.reshape(1, -1)
cl_poles = np.linalg.eigvals(A_cl)
print(f"实际闭环极点: {cl_poles}")

# 7.3 LQR 设计
print("\n7.3 LQR 最优控制")
Q = np.diag([10, 1])  # 状态权重
R = np.array([[1]])   # 输入权重

K_lqr, S, E = lqr(A, B, Q, R)
print(f"LQR 增益 K: {K_lqr}")
print(f"闭环极点: {E}")

# 比较极点配置和 LQR
subplot(1, 2, 2)
t = np.linspace(0, 5, 500)

# 极点配置响应
from scipy.signal import lti, lsim
sys_place = lti(A - np.array(B) @ K.reshape(1, -1), B, [[1, 0]], [[0]])
_, y_place, _ = lsim(sys_place, np.ones_like(t), t, X0=[1, 0])

# LQR 响应
sys_lqr = lti(A - np.array(B) @ K_lqr.reshape(1, -1), B, [[1, 0]], [[0]])
_, y_lqr, _ = lsim(sys_lqr, np.ones_like(t), t, X0=[1, 0])

plot(t, y_place, 'b-', label='极点配置')
plot(t, y_lqr, 'r--', label='LQR')
title('极点配置 vs LQR')
xlabel('时间 (s)')
ylabel('状态 x1')
legend()
grid(True)

tight_layout()
savefig('07_control_design.png', dpi=150)
print("已保存: 07_control_design.png")
close()

# ============ 8. 系统连接 ============
print("\n8. 系统连接")
print("-" * 40)

from hala.control import series, parallel, feedback

G1 = tf([1], [1, 1])
G2 = tf([2], [1, 2])
H = tf([0.5], [1])

# 串联
G_series = series(G1, G2)
print(f"串联 G1*G2 的直流增益: {dcgain(G_series):.4f}")

# 并联
G_parallel = parallel(G1, G2)
print(f"并联 G1+G2 的直流增益: {dcgain(G_parallel):.4f}")

# 反馈
G_fb = feedback(G1, H)
print(f"反馈 G1/(1+G1*H) 的直流增益: {dcgain(G_fb):.4f}")

print("\n" + "=" * 60)
print("控制系统示例完成!")
print("=" * 60)
