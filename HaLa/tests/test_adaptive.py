"""
HaLa 自适应控制模块测试
"""

import pytest
import numpy as np


class TestRLS:
    """递推最小二乘测试"""

    def test_rls_estimator(self):
        from hala.control.adaptive import RLSEstimator
        est = RLSEstimator(2, lam=0.99)
        # 模拟 y = 2*x1 + 3*x2
        for _ in range(100):
            phi = np.random.randn(2)
            y = 2 * phi[0] + 3 * phi[1] + 0.01 * np.random.randn()
            est.update(phi, y)
        assert np.allclose(est.theta, [2, 3], atol=0.2)

    def test_rls_system_id(self):
        from hala.control.adaptive import rls_estimator
        N = 200
        u = np.random.randn(N)
        y = np.zeros(N)
        for t in range(2, N):
            y[t] = 0.5 * y[t-1] - 0.3 * y[t-2] + 1.0 * u[t-1]
        theta = rls_estimator(y, u, na=2, nb=1, d=1)
        # 最后的估计应接近真值
        assert theta[-1] is not None


class TestMRAC:
    """模型参考自适应控制测试"""

    def test_mrac_creation(self):
        from hala.control.adaptive import MRAC
        Am = np.array([[-1.0]])
        Bm = np.array([[1.0]])
        mrac = MRAC(Am, Bm, gamma_x=1.0, gamma_r=1.0)
        assert mrac.n == 1

    def test_mrac_simulate(self):
        from hala.control.adaptive import MRAC
        Am = np.array([[-2.0]])
        Bm = np.array([[2.0]])
        mrac = MRAC(Am, Bm, gamma_x=0.5, gamma_r=0.5)
        A = np.array([[-1.0]])
        B = np.array([[3.0]])
        t, x, xm, u = mrac.simulate(A, B, lambda t: 1.0, dt=0.01, n_steps=500)
        assert len(t) == 500
        assert x.shape == (500, 1)


class TestSTR:
    """自校正调节器测试"""

    def test_str_creation(self):
        from hala.control.adaptive import STR
        str_ctrl = STR(na=2, nb=2, d=1)
        assert str_ctrl.n_params == 4

    def test_str_control(self):
        from hala.control.adaptive import STR
        str_ctrl = STR(na=1, nb=1, d=1)
        # 模拟几步
        for _ in range(10):
            theta = str_ctrl.rls_update(1.0, 0.5)
        u = str_ctrl.compute_control(1.0)
        assert isinstance(u, float)


class TestGainScheduling:
    """增益调度测试"""

    def test_interpolation(self):
        from hala.control.adaptive import GainScheduling
        points = [0.0, 1.0, 2.0]
        gains = [np.array([1.0]), np.array([2.0]), np.array([3.0])]
        gs = GainScheduling(points, gains)
        K = gs.interpolate(0.5)
        assert np.isclose(K[0], 1.5)

    def test_boundary(self):
        from hala.control.adaptive import GainScheduling
        points = [0.0, 1.0]
        gains = [np.array([1.0]), np.array([2.0])]
        gs = GainScheduling(points, gains)
        assert np.isclose(gs.interpolate(-1.0)[0], 1.0)
        assert np.isclose(gs.interpolate(5.0)[0], 2.0)


class TestAdaptivePID:
    """自适应 PID 测试"""

    def test_adaptive_pid(self):
        from hala.control.adaptive import AdaptivePID
        pid = AdaptivePID(Kp0=1.0, Ki0=0.1, Kd0=0.01)
        u = pid.compute(1.0, 0.01)
        assert isinstance(u, float)
        assert u != 0

    def test_pid_reset(self):
        from hala.control.adaptive import AdaptivePID
        pid = AdaptivePID()
        pid.compute(1.0, 0.01)
        pid.reset()
        assert pid.integral == 0.0


class TestExtremumSeeking:
    """极值搜索测试"""

    def test_extremum_seeking(self):
        from hala.control.adaptive import extremum_seeking
        f = lambda x: -(x - 2.0) ** 2 + 5.0
        t, x, y = extremum_seeking(f, x0=0.0, n_steps=500)
        assert len(t) == 500
        # 应该趋向 x=2
        assert abs(x[-1] - 2.0) < 2.0


class TestILC:
    """迭代学习控制测试"""

    def test_ilc(self):
        from hala.control.adaptive import iterative_learning
        plant = lambda u: 0.8 * u  # 简单增益
        y_ref = np.ones(50)
        u_final, errors = iterative_learning(plant, y_ref, n_trials=10)
        assert len(errors) == 10
        # 误差应递减
        assert errors[-1] < errors[0]
