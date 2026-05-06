"""
HaLa 鲁棒控制模块测试
"""

import pytest
import numpy as np


class TestRiccati:
    """Riccati 方程求解测试"""

    def test_solve_riccati_simple(self):
        from hala.control.robust import solve_riccati
        A = np.array([[0, 1], [-2, -3]])
        B = np.array([[0], [1]])
        Q = np.eye(2)
        R = np.array([[1.0]])
        X = solve_riccati(A, B, Q, R)
        assert X.shape == (2, 2)
        # 验证对称性
        assert np.allclose(X, X.T, atol=1e-6)

    def test_solve_dare(self):
        from hala.control.robust import solve_dare
        A = np.array([[1.0, 0.1], [0, 1.0]])
        B = np.array([[0.005], [0.1]])
        Q = np.eye(2)
        R = np.array([[1.0]])
        X = solve_dare(A, B, Q, R)
        assert X.shape == (2, 2)
        assert np.allclose(X, X.T, atol=1e-6)


class TestHInfinity:
    """H∞ 控制测试"""

    def test_hinf_norm(self):
        from hala.control.robust import H_infinity_norm
        A = np.array([[-1.0]])
        B = np.array([[1.0]])
        C = np.array([[1.0]])
        D = np.array([[0.0]])
        gamma = H_infinity_norm(A, B, C, D)
        # 1/(s+1) 的 H∞ 范数 = 1
        assert 0.5 < gamma < 1.5

    def test_robust_stability_margin(self):
        from hala.control.robust import robust_stability_margin
        A = np.array([[-2.0]])
        B = np.array([[1.0]])
        C = np.array([[1.0]])
        D = np.array([[0.0]])
        margin = robust_stability_margin(A, B, C, D)
        assert margin > 0

    def test_small_gain_theorem(self):
        from hala.control.robust import small_gain_theorem
        stable, margin = small_gain_theorem(0.5, 0.5)
        assert stable is True
        assert margin == pytest.approx(0.75)

        stable2, margin2 = small_gain_theorem(1.5, 1.0)
        assert stable2 is False


class TestMuAnalysis:
    """μ 分析测试"""

    def test_mu_upper_bound(self):
        from hala.control.robust import mu_analysis
        M = np.array([[0.5, 0.1], [0.1, 0.3]])
        mu = mu_analysis(M, [1, 1])
        assert mu > 0
        # μ ≤ σ̄(M)
        sv_max = np.linalg.svd(M, compute_uv=False)[0]
        assert mu <= sv_max + 0.1


class TestMixedSensitivity:
    """混合灵敏度测试"""

    def test_mixed_sensitivity(self):
        from hala.control.robust import mixed_sensitivity
        A = np.array([[-1.0]])
        B = np.array([[1.0]])
        C = np.array([[1.0]])
        D = np.array([[0.0]])
        info = mixed_sensitivity(A, B, C, D, [1], [1, 1])
        assert 'S_peak' in info
        assert 'T_peak' in info
        assert info['S_peak'] > 0

    def test_loop_shaping(self):
        from hala.control.robust import loop_shaping
        A = np.array([[0, 1], [-2, -3]])
        B = np.array([[0], [1]])
        C = np.array([[1, 0]])
        D = np.array([[0]])
        K = loop_shaping(A, B, C, D)
        assert K.shape == (1, 2)

    def test_gap_metric(self):
        from hala.control.robust import gap_metric
        A1 = np.array([[-1.0]])
        B1 = np.array([[1.0]])
        C1 = np.array([[1.0]])
        D1 = np.array([[0.0]])
        A2 = np.array([[-1.1]])
        B2 = np.array([[1.0]])
        C2 = np.array([[1.0]])
        D2 = np.array([[0.0]])
        gap = gap_metric(A1, B1, C1, D1, A2, B2, C2, D2)
        assert 0 <= gap <= 1
