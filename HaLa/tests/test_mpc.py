"""
HaLa MPC 模块测试
"""

import pytest
import numpy as np


class TestLinearMPC:
    """线性 MPC 测试"""

    def test_mpc_creation(self):
        from hala.control.mpc import LinearMPC
        A = np.array([[1, 0.1], [0, 1]])
        B = np.array([[0.005], [0.1]])
        C = np.eye(2)
        Q = np.eye(2)
        R = np.array([[0.1]])
        mpc = LinearMPC(A, B, C, N=10, Q=Q, R=R)
        assert mpc.n == 2
        assert mpc.m == 1

    def test_mpc_unconstrained(self):
        from hala.control.mpc import LinearMPC
        A = np.array([[1, 0.1], [0, 1]])
        B = np.array([[0.005], [0.1]])
        C = np.eye(2)
        Q = np.eye(2)
        R = np.array([[0.1]])
        mpc = LinearMPC(A, B, C, N=5, Q=Q, R=R)
        x0 = np.array([1.0, 0.0])
        u = mpc.compute_control(x0)
        assert u.shape == (1,)
        assert u[0] != 0

    def test_mpc_constrained(self):
        from hala.control.mpc import LinearMPC
        A = np.array([[1, 0.1], [0, 1]])
        B = np.array([[0.005], [0.1]])
        C = np.eye(2)
        Q = np.eye(2)
        R = np.array([[0.1]])
        mpc = LinearMPC(A, B, C, N=5, Q=Q, R=R)
        x0 = np.array([1.0, 0.0])
        u = mpc.compute_control(x0, u_min=-1.0, u_max=1.0)
        assert -1.0 - 0.1 <= u[0] <= 1.0 + 0.1

    def test_mpc_simulate(self):
        from hala.control.mpc import LinearMPC
        A = np.array([[1, 0.1], [0, 1]])
        B = np.array([[0.005], [0.1]])
        C = np.eye(2)
        Q = np.eye(2)
        R = np.array([[0.1]])
        mpc = LinearMPC(A, B, C, N=5, Q=Q, R=R)
        x0 = np.array([1.0, 0.0])
        x_hist, u_hist = mpc.simulate(x0, n_steps=20)
        assert x_hist.shape == (21, 2)
        assert u_hist.shape == (20, 1)


class TestTrackingMPC:
    """跟踪 MPC 测试"""

    def test_tracking(self):
        from hala.control.mpc import mpc_tracking
        A = np.array([[1, 0.1], [0, 1]])
        B = np.array([[0.005], [0.1]])
        C = np.array([[1, 0]])
        Q = np.array([[1.0]])
        R = np.array([[0.1]])
        y_ref = np.array([0.0])
        x0 = np.array([1.0, 0.0])
        x_hist, u_hist, y_hist = mpc_tracking(A, B, C, 5, Q, R, y_ref, x0, 20)
        assert x_hist.shape == (21, 2)
        assert y_hist.shape == (21, 1)


class TestExplicitMPC:
    """显式 MPC 测试"""

    def test_explicit_1d(self):
        from hala.control.mpc import explicit_mpc_1d
        x_grid, u_table = explicit_mpc_1d(0.9, 1.0, 1.0, 0.1, N=5,
                                           u_min=-2.0, u_max=2.0, n_regions=20)
        assert len(x_grid) == 20
        assert len(u_table) == 20
        # 控制应在约束内
        assert np.all(u_table >= -2.0 - 0.1)
        assert np.all(u_table <= 2.0 + 0.1)
