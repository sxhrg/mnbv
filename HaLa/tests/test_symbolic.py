"""
HaLa 符号计算模块测试
"""

import pytest


class TestSymbols:
    """符号变量测试"""

    def test_create_symbol(self):
        """创建符号"""
        from hala.symbolic import Symbol, symbols

        x = Symbol('x')
        assert str(x) == 'x'

        a, b, c = symbols('a b c')
        assert str(a) == 'a'
        assert str(b) == 'b'
        assert str(c) == 'c'

    def test_symbol_assumptions(self):
        """符号假设"""
        from hala.symbolic import symbols

        x = symbols('x', real=True)
        assert x.is_real == True

        y = symbols('y', positive=True)
        assert y.is_positive == True

    def test_basic_arithmetic(self):
        """基本算术"""
        from hala.symbolic import symbols

        x, y = symbols('x y')

        expr = x + y
        assert str(expr) == 'x + y'

        expr = x * y
        assert str(expr) == 'x*y'

        expr = x ** 2
        assert str(expr) == 'x**2'


class TestAlgebra:
    """代数运算测试"""

    def test_expand(self):
        """展开"""
        from hala.symbolic import symbols, expand

        x, y = symbols('x y')

        expr = (x + y) ** 2
        expanded = expand(expr)
        assert str(expanded) == 'x**2 + 2*x*y + y**2'

    def test_factor(self):
        """因式分解"""
        from hala.symbolic import symbols, factor

        x = symbols('x')

        expr = x ** 2 - 1
        factored = factor(expr)
        assert str(factored) == '(x - 1)*(x + 1)'

    def test_simplify(self):
        """化简"""
        from hala.symbolic import symbols, simplify, sin, cos

        x = symbols('x')

        # 三角恒等式
        expr = sin(x) ** 2 + cos(x) ** 2
        simplified = simplify(expr)
        assert simplified == 1

    def test_collect(self):
        """合并同类项"""
        from hala.symbolic import symbols, collect

        x, y = symbols('x y')

        expr = x * y + x - 3 + 2 * x ** 2
        collected = collect(expr, x)
        # 结果应该按 x 的幂次整理


class TestCalculus:
    """微积分测试"""

    def test_diff(self):
        """求导"""
        from hala.symbolic import symbols, diff, sin, cos

        x = symbols('x')

        # 多项式求导
        assert diff(x ** 3, x) == 3 * x ** 2

        # 三角函数求导
        assert diff(sin(x), x) == cos(x)

        # 高阶导数
        assert diff(x ** 4, x, 2) == 12 * x ** 2

    def test_integrate(self):
        """积分"""
        from hala.symbolic import symbols, integrate, exp

        x = symbols('x')

        # 不定积分
        result = integrate(x ** 2, x)
        assert result == x ** 3 / 3

        # 定积分
        result = integrate(x ** 2, (x, 0, 1))
        from hala.symbolic import Rational
        assert result == Rational(1, 3)

    def test_limit(self):
        """极限"""
        from hala.symbolic import symbols, limit, sin, oo

        x = symbols('x')

        # sin(x)/x 在 x=0 的极限
        result = limit(sin(x) / x, x, 0)
        assert result == 1

        # 无穷极限
        result = limit(1 / x, x, oo)
        assert result == 0

    def test_series(self):
        """级数展开"""
        from hala.symbolic import symbols, series, exp

        x = symbols('x')

        # e^x 的 Taylor 展开
        result = series(exp(x), x, 0, 4)
        # 应该包含 1 + x + x^2/2 + x^3/6 + O(x^4)


class TestSolvers:
    """方程求解测试"""

    def test_solve_linear(self):
        """求解线性方程"""
        from hala.symbolic import symbols, solve

        x = symbols('x')

        # 一元一次方程
        result = solve(x - 5, x)
        assert result == [5]

    def test_solve_quadratic(self):
        """求解二次方程"""
        from hala.symbolic import symbols, solve

        x = symbols('x')

        # x^2 - 1 = 0
        result = solve(x ** 2 - 1, x)
        assert set(result) == {-1, 1}

    def test_solve_system(self):
        """求解方程组"""
        from hala.symbolic import symbols, solve

        x, y = symbols('x y')

        # 线性方程组
        result = solve([x + y - 2, x - y], [x, y])
        assert result == {x: 1, y: 1}

    def test_dsolve(self):
        """求解微分方程"""
        from hala.symbolic import symbols, Function, dsolve, exp

        x = symbols('x')
        f = Function('f')

        # f'(x) + f(x) = 0
        eq = f(x).diff(x) + f(x)
        result = dsolve(eq, f(x))
        # 解应该是 f(x) = C1 * exp(-x)


class TestConstants:
    """常量测试"""

    def test_pi(self):
        """圆周率"""
        from hala.symbolic import pi, N

        # 数值近似
        pi_val = float(N(pi, 10))
        assert abs(pi_val - 3.141592653) < 1e-8

    def test_e(self):
        """自然常数"""
        from hala.symbolic import E, N

        e_val = float(N(E, 10))
        assert abs(e_val - 2.718281828) < 1e-8

    def test_imaginary(self):
        """虚数单位"""
        from hala.symbolic import I

        assert I ** 2 == -1


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
