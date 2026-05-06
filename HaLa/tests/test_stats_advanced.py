"""
HaLa 统计新模块测试（混合模型、Copula）
"""

import warnings

import pytest
import numpy as np


class TestGaussianMixture:
    """高斯混合模型测试"""

    def test_gmm_fit(self):
        from hala.stats.mixture import GaussianMixture
        np.random.seed(42)
        # 生成两个簇
        X = np.vstack([
            np.random.randn(50, 2) + [2, 2],
            np.random.randn(50, 2) + [-2, -2],
        ])
        gmm = GaussianMixture(n_components=2)
        gmm.fit(X)
        assert gmm.means.shape == (2, 2)
        assert gmm.weights.shape == (2,)
        assert np.isclose(gmm.weights.sum(), 1.0)

    def test_gmm_predict(self):
        from hala.stats.mixture import GaussianMixture
        np.random.seed(42)
        X = np.vstack([
            np.random.randn(50, 2) + [5, 5],
            np.random.randn(50, 2) + [-5, -5],
        ])
        gmm = GaussianMixture(n_components=2)
        gmm.fit(X)
        labels = gmm.predict(X)
        assert labels.shape == (100,)
        assert set(labels) == {0, 1}

    def test_gmm_sample(self):
        from hala.stats.mixture import GaussianMixture
        np.random.seed(42)
        X = np.random.randn(100, 2)
        gmm = GaussianMixture(n_components=2)
        gmm.fit(X)
        samples = gmm.sample(20)
        assert samples.shape == (20, 2)

    def test_gmm_bic_aic(self):
        from hala.stats.mixture import GaussianMixture
        np.random.seed(42)
        X = np.random.randn(100, 2)
        gmm = GaussianMixture(n_components=2)
        gmm.fit(X)
        bic = gmm.bic(X)
        aic = gmm.aic(X)
        assert isinstance(bic, float)
        assert isinstance(aic, float)


class TestBernoulliMixture:
    """伯努利混合模型测试"""

    def test_bernoulli_fit(self):
        from hala.stats.mixture import BernoulliMixture
        np.random.seed(42)
        X = np.random.randint(0, 2, (100, 5)).astype(float)
        bm = BernoulliMixture(n_components=2)
        bm.fit(X)
        assert bm.probs.shape == (2, 5)
        assert np.all(bm.probs >= 0) and np.all(bm.probs <= 1)


class TestSelectComponents:
    """模型选择测试"""

    def test_select_n_components(self):
        from hala.stats.mixture import select_n_components
        np.random.seed(42)
        X = np.vstack([
            np.random.randn(50, 2) + [3, 3],
            np.random.randn(50, 2) + [-3, -3],
        ])
        best_k, scores = select_n_components(X, max_k=4, criterion='bic')
        assert 1 <= best_k <= 4
        assert len(scores) == 4


class TestGaussianCopula:
    """高斯 Copula 测试"""

    def test_gaussian_copula_sample(self):
        from hala.stats.copula import GaussianCopula
        corr = np.array([[1.0, 0.5], [0.5, 1.0]])
        cop = GaussianCopula(corr)
        samples = cop.sample(100)
        assert samples.shape == (100, 2)
        assert np.all(samples >= 0) and np.all(samples <= 1)

    def test_gaussian_copula_pdf(self):
        from hala.stats.copula import GaussianCopula
        corr = np.array([[1.0, 0.5], [0.5, 1.0]])
        cop = GaussianCopula(corr)
        u = np.array([[0.3, 0.7], [0.5, 0.5]])
        p = cop.pdf(u)
        assert p.shape == (2,)
        assert np.all(p > 0)

    def test_gaussian_copula_fit(self):
        from hala.stats.copula import GaussianCopula
        np.random.seed(42)
        u = np.random.rand(100, 2)
        cop = GaussianCopula.fit(u)
        assert cop.corr.shape == (2, 2)


class TestArchimedeanCopulas:
    """Archimedean Copula 测试"""

    def test_clayton_sample(self):
        from hala.stats.copula import ClaytonCopula
        cop = ClaytonCopula(theta=2.0)
        samples = cop.sample(50)
        assert samples.shape == (50, 2)

    def test_gumbel_sample(self):
        from hala.stats.copula import GumbelCopula
        cop = GumbelCopula(theta=2.0)
        samples = cop.sample(50)
        assert samples.shape == (50, 2)

    def test_frank_sample(self):
        from hala.stats.copula import FrankCopula
        cop = FrankCopula(theta=5.0)
        samples = cop.sample(50)
        assert samples.shape == (50, 2)

    def test_clayton_cdf(self):
        from hala.stats.copula import ClaytonCopula
        cop = ClaytonCopula(theta=2.0)
        u = np.array([[0.5, 0.5]])
        c = cop.cdf(u)
        assert 0 < c[0] < 1


class TestCopulaSelection:
    """Copula 选择测试"""

    def test_copula_select(self):
        from hala.stats.copula import copula_select
        np.random.seed(42)
        u = np.random.rand(100, 2)
        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            result = copula_select(u, families=["gaussian", "frank"])
        assert 'best_copula' in result
        assert 'scores' in result
        assert sorted(result['scores']) == ['frank', 'gaussian']
        assert not any("梯度函数" in str(item.message) for item in caught)
