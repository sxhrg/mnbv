"""
HaLa 示例：数值积分与微分方程

演示数值积分、ODE 求解等功能。
"""

import numpy as np
from hala.numeric import *
from hala.visualization import *

print("=" * 50)
print("HaLa 数值积分与微分方程示例")
print("=" * 50)

# ============ 1. 数值积分 ============
print("\n1. 数值积分")
print("-" * 30)

# 一维积分
result, error = quad(lambda x: x**2, 0, 1)
print(f"∫₀¹ x² dx = {result:.10f} (误差: {error:.2e})")
print(f"解析解: 1/3 = {1/3:.10f}")

result, error = quad(np.sin, 0, np.pi)
print(f"\n∫₀^π sin(x) dx = {result:.10f}")
print(f"解析解: 2")

result, error = quad(lambda x: np.exp(-x**2), -np.inf, np.inf)
print(f"\n∫_{-∞}^{∞} e^(-x²) dx = {result:.10f}")
print(f"解析解: √π = {np.sqrt(np.pi):.10f}")

# 二重积分
result, error = dblquad(lambda y, x: x*y, 0, 1, 0, 1)
print(f"\n∫∫ xy dxdy (0≤x,y≤1) = {result:.10f}")
print(f"解析解: 1/4 = {0.25:.10f}")

# 数值积分（离散数据）
x = linspace(0, np.pi, 100)
y = np.sin(x.data)
result = trapz(y, x)
print(f"\n梯形法则 ∫₀^π sin(x) dx = {result:.10f}")

# ============ 2. 常微分方程 (ODE) ============
print("\n2. 常微分方程求解")
print("-" * 30)

# 示例 1: 简单衰减 dy/dt = -y
print("\n示例 1: dy/dt = -y, y(0) = 1")

def decay(y, t):
    return -y

t = linspace(0, 5, 100)
y0 = 1
y = odeint(decay, y0, t)

print(f"y(5) 数值解: {y.data[-1, 0]:.6f}")
print(f"y(5) 解析解: {np.exp(-5):.6f}")

# 绑图
figure(figsize=(10, 4))
subplot(1, 2, 1)
plot(t, y, 'b-', label='数值解', linewidth=2)
plot(t, np.exp(-t.data), 'r--', label='解析解 e^(-t)')
title("dy/dt = -y")
xlabel('t')
ylabel('y')
legend()
grid(True)

# 示例 2: 简谐振动 d²x/dt² = -x
print("\n示例 2: d²x/dt² = -x (简谐振动)")

def harmonic(state, t):
    x, v = state
    return [v, -x]

t = linspace(0, 4*np.pi, 200)
y0 = [1, 0]  # x(0)=1, v(0)=0
y = odeint(harmonic, y0, t)

subplot(1, 2, 2)
plot(t, y[:, 0], 'b-', label='x(t) 数值解', linewidth=2)
plot(t, np.cos(t.data), 'r--', label='x(t) = cos(t)')
title("简谐振动: d²x/dt² = -x")
xlabel('t')
ylabel('x')
legend()
grid(True)

tight_layout()
savefig('04_ode_basic.png', dpi=150)
print("已保存: 04_ode_basic.png")
close()

# 示例 3: Lorenz 系统（混沌）
print("\n示例 3: Lorenz 系统（混沌吸引子）")

def lorenz(state, t, sigma=10, rho=28, beta=8/3):
    x, y, z = state
    return [
        sigma * (y - x),
        x * (rho - z) - y,
        x * y - beta * z
    ]

t = linspace(0, 50, 10000)
y0 = [1, 1, 1]
y = odeint(lorenz, y0, t)

figure(figsize=(12, 5))

subplot(1, 2, 1)
plot(t, y[:, 0], 'b-', linewidth=0.5)
title('Lorenz 系统: x(t)')
xlabel('t')
ylabel('x')

subplot(1, 2, 2, projection='3d')
plot3d(y[:, 0], y[:, 1], y[:, 2], color='blue', linewidth=0.3)
title('Lorenz 吸引子')

tight_layout()
savefig('04_lorenz.png', dpi=150)
print("已保存: 04_lorenz.png")
close()

# 示例 4: Van der Pol 振荡器
print("\n示例 4: Van der Pol 振荡器")

def vanderpol(state, t, mu=2):
    x, v = state
    return [v, mu * (1 - x**2) * v - x]

t = linspace(0, 30, 1000)
y0 = [0.1, 0]
y = odeint(vanderpol, y0, t)

figure(figsize=(12, 4))

subplot(1, 2, 1)
plot(t, y[:, 0], 'b-', linewidth=1)
title('Van der Pol 振荡器: x(t)')
xlabel('t')
ylabel('x')
grid(True)

subplot(1, 2, 2)
plot(y[:, 0], y[:, 1], 'b-', linewidth=0.5)
title('相空间轨迹')
xlabel('x')
ylabel('dx/dt')
grid(True)

tight_layout()
savefig('04_vanderpol.png', dpi=150)
print("已保存: 04_vanderpol.png")
close()

# ============ 3. 使用 solve_ivp（现代接口）============
print("\n3. 使用 solve_ivp（现代接口）")
print("-" * 30)

def pendulum(t, y, g=9.8, L=1):
    """单摆: θ'' = -(g/L)sin(θ)"""
    theta, omega = y
    return [omega, -(g/L) * np.sin(theta)]

# 求解
sol = solve_ivp(
    pendulum,
    (0, 10),
    [np.pi/4, 0],  # 初始角度 45°，初始角速度 0
    t_eval=np.linspace(0, 10, 500)
)

figure(figsize=(10, 4))

subplot(1, 2, 1)
plot(sol.t, sol.y[0], 'b-', linewidth=1.5)
title('单摆运动: θ(t)')
xlabel('t (s)')
ylabel('θ (rad)')
grid(True)

subplot(1, 2, 2)
plot(sol.y[0], sol.y[1], 'b-', linewidth=1)
title('相空间')
xlabel('θ')
ylabel('dθ/dt')
grid(True)

tight_layout()
savefig('04_pendulum.png', dpi=150)
print("已保存: 04_pendulum.png")
close()

print("\n" + "=" * 50)
print("示例完成!")
print("=" * 50)
