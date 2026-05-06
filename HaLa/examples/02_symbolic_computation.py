"""
HaLa 示例：符号计算

演示符号变量、代数运算、微积分、方程求解等功能。
"""

from hala.symbolic import *

print("=" * 50)
print("HaLa 符号计算示例")
print("=" * 50)

# ============ 1. 符号变量 ============
print("\n1. 符号变量")
print("-" * 30)

# 创建符号
x = symbols('x')
y, z = symbols('y z')
a, b, c = symbols('a b c', real=True)
n = symbols('n', integer=True, positive=True)

print(f"x = {x}")
print(f"y, z = {y}, {z}")
print(f"n (正整数) = {n}")

# 符号表达式
expr = x**2 + 2*x + 1
print(f"\n表达式: {expr}")

# ============ 2. 代数运算 ============
print("\n2. 代数运算")
print("-" * 30)

# 展开
expr = (x + y)**3
print(f"(x + y)^3 展开:")
print(f"  {expand(expr)}")

# 因式分解
expr = x**3 - 6*x**2 + 11*x - 6
print(f"\nx^3 - 6x^2 + 11x - 6 因式分解:")
print(f"  {factor(expr)}")

# 化简
expr = sin(x)**2 + cos(x)**2
print(f"\nsin²(x) + cos²(x) 化简:")
print(f"  {simplify(expr)}")

# 三角化简
expr = sin(x)*cos(y) + cos(x)*sin(y)
print(f"\nsin(x)cos(y) + cos(x)sin(y) 三角化简:")
print(f"  {trigsimp(expr)}")

# 合并同类项
expr = x*y + x - 3 + 2*x**2 - y*x**2 + x**3
print(f"\n按 x 合并同类项:")
print(f"  原式: {expr}")
print(f"  结果: {collect(expr, x)}")

# ============ 3. 微积分 ============
print("\n3. 微积分")
print("-" * 30)

# 求导
print("求导:")
print(f"  d/dx (x^3) = {diff(x**3, x)}")
print(f"  d/dx (sin(x)) = {diff(sin(x), x)}")
print(f"  d²/dx² (x^4) = {diff(x**4, x, 2)}")
print(f"  ∂/∂x (x²y³) = {diff(x**2 * y**3, x)}")
print(f"  ∂/∂y (x²y³) = {diff(x**2 * y**3, y)}")

# 积分
print("\n积分:")
print(f"  ∫ x² dx = {integrate(x**2, x)}")
print(f"  ∫ sin(x) dx = {integrate(sin(x), x)}")
print(f"  ∫₀¹ x² dx = {integrate(x**2, (x, 0, 1))}")
print(f"  ∫₀^∞ e^(-x) dx = {integrate(exp(-x), (x, 0, oo))}")

# 极限
print("\n极限:")
print(f"  lim(x→0) sin(x)/x = {limit(sin(x)/x, x, 0)}")
print(f"  lim(x→∞) (1+1/x)^x = {limit((1 + 1/x)**x, x, oo)}")
print(f"  lim(x→0⁺) 1/x = {limit(1/x, x, 0, '+')}")

# 级数展开
print("\nTaylor 级数:")
print(f"  e^x = {series(exp(x), x, 0, 6)}")
print(f"  sin(x) = {series(sin(x), x, 0, 8)}")

# ============ 4. 方程求解 ============
print("\n4. 方程求解")
print("-" * 30)

# 代数方程
print("代数方程:")
print(f"  x² - 4 = 0 的解: {solve(x**2 - 4, x)}")
print(f"  x² + 1 = 0 的解: {solve(x**2 + 1, x)}")
print(f"  x³ - 1 = 0 的解: {solve(x**3 - 1, x)}")

# 方程组
print("\n方程组:")
eqs = [x + y - 5, x - y - 1]
print(f"  x + y = 5, x - y = 1")
print(f"  解: {solve(eqs, [x, y])}")

# 非线性方程组
print("\n非线性方程组:")
eqs = [x**2 + y**2 - 1, x - y]
print(f"  x² + y² = 1, x = y")
print(f"  解: {solve(eqs, [x, y])}")

# ============ 5. 微分方程 ============
print("\n5. 微分方程")
print("-" * 30)

f = Function('f')

# 一阶 ODE
print("一阶 ODE: f'(x) + f(x) = 0")
eq = f(x).diff(x) + f(x)
sol = dsolve(eq, f(x))
print(f"  通解: {sol}")

# 带初始条件
print("\n带初始条件: f'(x) + f(x) = 0, f(0) = 1")
sol = dsolve(eq, f(x), ics={f(0): 1})
print(f"  特解: {sol}")

# 二阶 ODE
print("\n二阶 ODE: f''(x) + f(x) = 0")
eq = f(x).diff(x, 2) + f(x)
sol = dsolve(eq, f(x))
print(f"  通解: {sol}")

# ============ 6. 数学常量 ============
print("\n6. 数学常量")
print("-" * 30)

from hala.symbolic.core import N

print(f"π = {pi} ≈ {N(pi, 15)}")
print(f"e = {E} ≈ {N(E, 15)}")
print(f"i² = {I**2}")
print(f"∞ + 1 = {oo + 1}")

# ============ 7. 符号转数值 ============
print("\n7. 符号转数值")
print("-" * 30)

from hala.symbolic.core import lambdify, evaluate

expr = x**2 + sin(x)
print(f"表达式: {expr}")

# 代入求值
print(f"x=2 时: {evaluate(expr, {x: 2})}")

# 转换为数值函数
f_numeric = lambdify(x, expr)
print(f"数值函数 f(2.0) = {f_numeric(2.0):.6f}")

print("\n" + "=" * 50)
print("示例完成!")
print("=" * 50)
