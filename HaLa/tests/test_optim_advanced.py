"""
HaLa 优化新模块测试（代理优化、极小极大、随机优化）
"""

import pytest
import numpy as np


class TestGaussianProcessSurrogate:
    """高斯过程代理模型测试"""

    def test_gp_fit_predict(self):
        from hala.optim.surrogate import GaussianProcessSurrogate
        np.random.seed(42)
        X = np.random.rand(20, 2)
        y = np.sum(X ** 2, axis=1)
        gp = GaussianProcessSurrogate()
        gp.fit(X, y)
        X_test = np.random.rand(5, 2)
        mu, sigma = gp.predict(X_test)
        assert mu.shape == (5,)
        assert sigma.shape == (5,)
        assert np.all(sigma >= 0)


class TestRBFSurrogate:
    """RBF 代理模型测试"""

    def test_rbf_fit_predict(self):
        from hala.optim.surrogate import RBFSurrogate
        np.random.seed(42)
        X = np.random.rand(20, 2)
        y = np.sum(X ** 2, axis=1)
        rbf = RBFSurrogate()
        rbf.fit(X, y)
        X_test = np.random.rand(5, 2)
        pred = rbf.predict(X_test)
        assert pred.shape == (5,)


class TestBayesianOptimizer:
    """贝叶斯优化测试"""

    def test_bayesian_optimize(self):
        from hala.optim.surrogate import BayesianOptimizer
        np.random.seed(42)
        f = lambda x: np.sum(x ** 2)
        bounds = [(-2, 2), (-2, 2)]
        opt = BayesianOptimizer(f, bounds, n_init=5)
        x_best, f_best = opt.optimize(n_iter=10)
        assert len(x_best) == 2
        assert f_best < 4.0  # 应该比随机好


class TestAcquisitionFunction:
    """采集函数测试"""

    def test_ei(self):
        from hala.optim.surrogate import AcquisitionFunction
        af = AcquisitionFunction('ei')
        mu = np.array([0.5, 0.3, 0.8])
        sigma = np.array([0.1, 0.2, 0.05])
        ei = af.evaluate(mu, sigma, f_best=0.4)
        assert ei.shape == (3,)
        assert np.all(ei >= 0)

    def test_ucb(self):
        from hala.optim.surrogate import AcquisitionFunction
        af = AcquisitionFunction('ucb', kappa=2.0)
        mu = np.array([0.5, 0.3])
        sigma = np.array([0.1, 0.2])
        ucb = af.evaluate(mu, sigma, f_best=0.4)
        assert ucb.shape == (2,)


class TestMinimax:
    """极小极大优化测试"""

    def test_fminimax(self):
        from hala.optim.minimax import fminimax
        funcs = [
            lambda x: (x[0] - 1) ** 2,
            lambda x: (x[1] - 2) ** 2,
        ]
        x0 = np.array([0.0, 0.0])
        result = fminimax(funcs, x0, bounds=[(-5, 5), (-5, 5)])
        assert 'x' in result
        assert 'minimax_val' in result

    def test_saddle_point(self):
        from hala.optim.minimax import saddle_point
        f = lambda x, y: x ** 2 - y ** 2
        result = saddle_point(f, x_bounds=(-2, 2), y_bounds=(-2, 2))
        assert 'x' in result
        assert 'y' in result

    def test_nash_equilibrium(self):
        from hala.optim.minimax import nash_equilibrium
        # 囚徒困境
        A = np.array([[3, 0], [5, 1]])
        result = nash_equilibrium(A)
        assert 'p1_strategy' in result
        assert 'p2_strategy' in result


class TestSPSA:
    """SPSA 测试"""

    def test_spsa_optimize(self):
        from hala.optim.stochastic import SPSA
        np.random.seed(42)
        f = lambda x: np.sum(x ** 2)
        spsa = SPSA(f, x0=np.array([3.0, 4.0]))
        x_best, f_best = spsa.optimize(n_iter=200)
        assert f_best < 5.0


class TestCrossEntropyMethod:
    """交叉熵方法测试"""

    def test_cem(self):
        from hala.optim.stochastic import CrossEntropyMethod
        np.random.seed(42)
        f = lambda x: np.sum(x ** 2)
        cem = CrossEntropyMethod(f, dim=2, bounds=[(-5, 5), (-5, 5)])
        x_best, f_best = cem.optimize(n_iter=30)
        assert f_best < 2.0


class TestEvolutionStrategy:
    """进化策略测试"""

    def test_es(self):
        from hala.optim.stochastic import EvolutionStrategy
        np.random.seed(42)
        f = lambda x: np.sum(x ** 2)
        es = EvolutionStrategy(f, dim=2, sigma=1.0)
        x_best, f_best = es.optimize(n_iter=50)
        assert f_best < 5.0
