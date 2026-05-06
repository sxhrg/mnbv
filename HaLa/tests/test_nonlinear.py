"""
HaLa 非线性控制模块测试
"""

import pytest
import numpy as np


class TestSlidingMode:
    """滑模控制测试"""

    def test_sliding_mode_basic(self):
        from hala.control.nonlinear import sliding_mode
        x = np.array([1.0, 0.5])
        s_func = lambda x: x[0] + x[1]
        u_eq = lambda x: -x[0]
        u, s = sliding_mode(x, s_func, u_eq, k=1.0)
        assert isinstance(u, float)
        assert isinstance(s, float)

    def test_sliding_mode_boundary_layer(self):
        from hala.control.nonlinear import sliding_mode
        x = np.array([0.01, 0.0])
        s_func = lambda x: x[0]
        u_eq = lambda x: 0.0
        u, s = sliding_mode(x, s_func, u_eq, k=1.0, boundary_layer=0.1)
        # 在边界层内应该是连续的
        assert abs(u) < 1.5

    def test_super_twisting(self):
        from hala.control.nonlinear import super_twisting
        x = np.array([1.0, 0.5])
        s_func = lambda x: x[0] + x[1]
        u_eq = lambda x: 0.0
        u = super_twisting(x, s_func, u_eq)
        assert isinstance(u, float)


class TestBackstepping:
    """反步法测试"""

    def test_backstepping_2nd(self):
        from hala.control.nonlinear import backstepping_2nd
        u = backstepping_2nd(1.0, 0.5, x1_ref=0.0, k1=1.0, k2=2.0)
        assert isinstance(u, float)
        # 应该产生负控制（将状态推向零）
        assert u < 0

    def test_backstepping_3rd(self):
        from hala.control.nonlinear import backstepping_3rd
        u = backstepping_3rd(1.0, 0.5, 0.2, x1_ref=0.0)
        assert isinstance(u, float)


class TestLyapunov:
    """Lyapunov 稳定性分析测试"""

    def test_stable_system(self):
        from hala.control.nonlinear import lyapunov_stability
        V = lambda x: x[0]**2 + x[1]**2
        dV = lambda x: -2 * (x[0]**2 + x[1]**2)
        result = lyapunov_stability(V, dV, (-2, 2), n_points=20)
        assert result['V_positive_definite'] is True
        assert result['dV_negative_semidefinite'] is True
        assert result['stable'] is True

    def test_unstable_system(self):
        from hala.control.nonlinear import lyapunov_stability
        V = lambda x: x[0]**2 + x[1]**2
        dV = lambda x: 2 * (x[0]**2 + x[1]**2)  # 正定导数
        result = lyapunov_stability(V, dV, (-2, 2), n_points=20)
        assert result['dV_negative_semidefinite'] is False


class TestPhasePortrait:
    """相平面分析测试"""

    def test_phase_portrait(self):
        from hala.control.nonlinear import phase_portrait
        f = lambda x: np.array([-x[0] + x[1], -x[0] - x[1]])
        X1, X2, DX1, DX2 = phase_portrait(f, (-2, 2), (-2, 2), n_points=10)
        assert X1.shape == (10, 10)
        assert DX1.shape == (10, 10)

    def test_find_equilibria(self):
        from hala.control.nonlinear import find_equilibria
        f = lambda x: np.array([-x[0], -x[1]])
        eq = find_equilibria(f, (-2, 2), n_init=10)
        assert len(eq) >= 1
        assert np.allclose(eq[0], [0, 0], atol=1e-6)


class TestLinearize:
    """线性化测试"""

    def test_linearize(self):
        from hala.control.nonlinear import linearize
        f = lambda x, u: np.array([x[1], -np.sin(x[0]) + u[0]])
        x0 = np.array([0.0, 0.0])
        u0 = np.array([0.0])
        A, B = linearize(f, x0, u0)
        assert A.shape == (2, 2)
        assert B.shape == (2, 1)
        # 在 x=0 处，sin(x) ≈ x，所以 A[1,0] ≈ -1
        assert np.isclose(A[1, 0], -1.0, atol=0.01)


class TestDescribingFunction:
    """描述函数测试"""

    def test_saturation(self):
        from hala.control.nonlinear import describing_function
        A = np.linspace(0.1, 5.0, 20)
        N = describing_function('saturation', A, M=1.0)
        assert len(N) == 20
        # 小幅值时 N ≈ 1
        assert np.isclose(N[0].real, 1.0, atol=0.1)
        # 大幅值时 N < 1
        assert N[-1].real < 1.0

    def test_relay(self):
        from hala.control.nonlinear import describing_function
        A = np.linspace(0.1, 5.0, 20)
        N = describing_function('relay', A, M=1.0)
        # 继电器描述函数 = 4M/(πA)
        assert np.isclose(N[0].real, 4.0 / (np.pi * 0.1), atol=0.1)

    def test_deadzone(self):
        from hala.control.nonlinear import describing_function
        A = np.linspace(0.1, 5.0, 20)
        N = describing_function('deadzone', A, delta=0.5)
        # 小幅值在死区内 N = 0
        assert np.isclose(N[0].real, 0.0, atol=0.1)
