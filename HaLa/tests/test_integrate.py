"""
HaLa 数值积分模块测试
"""

import pytest
import numpy as np


class TestQuad:
    """数值积分测试"""

    def test_quad_polynomial(self):
        """多项式积分"""
        from hala.numeric import quad

        result, error = quad(lambda x: x**2, 0, 1)
        assert abs(result - 1/3) < 1e-10

    def test_quad_trig(self):
        """三角函数积分"""
        from hala.numeric import quad

        result, error = quad(np.sin, 0, np.pi)
        assert abs(result - 2) < 1e-10

    def test_quad_exp(self):
        """指数函数积分"""
        from hala.numeric import quad

        result, error = quad(lambda x: np.exp(-x), 0, np.inf)
        assert abs(result - 1) < 1e-8

    def test_dblquad(self):
        """二重积分"""
        from hala.numeric import dblquad

        result, error = dblquad(lambda y, x: x*y, 0, 1, 0, 1)
        assert abs(result - 0.25) < 1e-10


class TestTrapz:
    """梯形积分测试"""

    def test_trapz_basic(self):
        """基础梯形积分"""
        from hala.numeric import trapz, linspace

        x = linspace(0, np.pi, 1000)
        y = np.sin(x.data)
        result = trapz(y, x)
        assert abs(result - 2) < 1e-4


class TestODE:
    """ODE 求解测试"""

    def test_odeint_decay(self):
        """指数衰减"""
        from hala.numeric import odeint, linspace

        def decay(y, t):
            return -y

        t = linspace(0, 5, 100)
        y = odeint(decay, 1, t)

        # 检查最终值
        assert abs(y.data[-1, 0] - np.exp(-5)) < 1e-4

    def test_odeint_harmonic(self):
        """简谐振动"""
        from hala.numeric import odeint, linspace

        def harmonic(state, t):
            x, v = state
            return [v, -x]

        t = linspace(0, 2*np.pi, 200)
        y = odeint(harmonic, [1, 0], t)

        # 检查周期性
        assert abs(y.data[-1, 0] - 1) < 0.1


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
