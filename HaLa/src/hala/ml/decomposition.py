"""
HaLa 机器学习 - 降维算法

提供各种降维算法的封装。
"""

import numpy as np
from typing import Union, Optional

try:
    from sklearn.decomposition import (
        PCA as _PCA,
        IncrementalPCA as _IncrementalPCA,
        TruncatedSVD as _TruncatedSVD,
        NMF as _NMF,
        FastICA as _FastICA
    )
    from sklearn.discriminant_analysis import LinearDiscriminantAnalysis as _LDA
    HAS_SKLEARN = True
except ImportError:
    HAS_SKLEARN = False


def _check_sklearn():
    if not HAS_SKLEARN:
        raise ImportError("机器学习模块需要 scikit-learn 库")


class PCA:
    """
    主成分分析 (PCA)

    参数
    ----
    n_components : int, float, or None
        保留的成分数量。如果是浮点数，表示保留的方差比例
    whiten : bool
        是否白化
    svd_solver : str
        SVD 求解器: 'auto', 'full', 'arpack', 'randomized'
    random_state : int, optional
        随机种子

    示例
    ----
    >>> pca = PCA(n_components=2)
    >>> X_reduced = pca.fit_transform(X)
    >>> print(f"解释方差比例: {pca.explained_variance_ratio_}")
    """

    def __init__(self, n_components=None, whiten: bool = False,
                 svd_solver: str = 'auto', random_state: int = None):
        _check_sklearn()
        self._model = _PCA(
            n_components=n_components, whiten=whiten,
            svd_solver=svd_solver, random_state=random_state
        )

    def fit(self, X):
        self._model.fit(X)
        return self

    def transform(self, X):
        return self._model.transform(X)

    def fit_transform(self, X):
        return self._model.fit_transform(X)

    def inverse_transform(self, X):
        return self._model.inverse_transform(X)

    @property
    def components_(self):
        return self._model.components_

    @property
    def explained_variance_(self):
        return self._model.explained_variance_

    @property
    def explained_variance_ratio_(self):
        return self._model.explained_variance_ratio_

    @property
    def singular_values_(self):
        return self._model.singular_values_

    @property
    def n_components_(self):
        return self._model.n_components_


class IncrementalPCA:
    """
    增量 PCA（适合大数据集）

    参数
    ----
    n_components : int, optional
        保留的成分数量
    whiten : bool
        是否白化
    batch_size : int, optional
        批次大小
    """

    def __init__(self, n_components: int = None, whiten: bool = False,
                 batch_size: int = None):
        _check_sklearn()
        self._model = _IncrementalPCA(
            n_components=n_components, whiten=whiten, batch_size=batch_size
        )

    def fit(self, X):
        self._model.fit(X)
        return self

    def partial_fit(self, X):
        """增量拟合"""
        self._model.partial_fit(X)
        return self

    def transform(self, X):
        return self._model.transform(X)

    def fit_transform(self, X):
        return self._model.fit_transform(X)

    @property
    def components_(self):
        return self._model.components_

    @property
    def explained_variance_ratio_(self):
        return self._model.explained_variance_ratio_


class TruncatedSVD:
    """
    截断 SVD（适合稀疏矩阵）

    参数
    ----
    n_components : int
        保留的成分数量
    algorithm : str
        算法: 'arpack', 'randomized'
    n_iter : int
        迭代次数
    random_state : int, optional
        随机种子
    """

    def __init__(self, n_components: int = 2, algorithm: str = 'randomized',
                 n_iter: int = 5, random_state: int = None):
        _check_sklearn()
        self._model = _TruncatedSVD(
            n_components=n_components, algorithm=algorithm,
            n_iter=n_iter, random_state=random_state
        )

    def fit(self, X):
        self._model.fit(X)
        return self

    def transform(self, X):
        return self._model.transform(X)

    def fit_transform(self, X):
        return self._model.fit_transform(X)

    @property
    def components_(self):
        return self._model.components_

    @property
    def explained_variance_ratio_(self):
        return self._model.explained_variance_ratio_

    @property
    def singular_values_(self):
        return self._model.singular_values_


class NMF:
    """
    非负矩阵分解 (NMF)

    参数
    ----
    n_components : int
        成分数量
    init : str
        初始化方法: 'random', 'nndsvd', 'nndsvda', 'nndsvdar'
    solver : str
        求解器: 'cd', 'mu'
    max_iter : int
        最大迭代次数
    random_state : int, optional
        随机种子

    示例
    ----
    >>> nmf = NMF(n_components=10)
    >>> W = nmf.fit_transform(X)  # 基矩阵
    >>> H = nmf.components_       # 系数矩阵
    """

    def __init__(self, n_components: int = None, init: str = None,
                 solver: str = 'cd', max_iter: int = 200,
                 random_state: int = None):
        _check_sklearn()
        self._model = _NMF(
            n_components=n_components, init=init, solver=solver,
            max_iter=max_iter, random_state=random_state
        )

    def fit(self, X):
        self._model.fit(X)
        return self

    def transform(self, X):
        return self._model.transform(X)

    def fit_transform(self, X):
        return self._model.fit_transform(X)

    def inverse_transform(self, W):
        return self._model.inverse_transform(W)

    @property
    def components_(self):
        return self._model.components_

    @property
    def reconstruction_err_(self):
        return self._model.reconstruction_err_


class FastICA:
    """
    独立成分分析 (ICA)

    参数
    ----
    n_components : int, optional
        成分数量
    algorithm : str
        算法: 'parallel', 'deflation'
    whiten : str
        白化方法: 'arbitrary-variance', 'unit-variance', False
    fun : str
        非线性函数: 'logcosh', 'exp', 'cube'
    max_iter : int
        最大迭代次数
    random_state : int, optional
        随机种子
    """

    def __init__(self, n_components: int = None, algorithm: str = 'parallel',
                 whiten: str = 'unit-variance', fun: str = 'logcosh',
                 max_iter: int = 200, random_state: int = None):
        _check_sklearn()
        self._model = _FastICA(
            n_components=n_components, algorithm=algorithm,
            whiten=whiten, fun=fun, max_iter=max_iter,
            random_state=random_state
        )

    def fit(self, X):
        self._model.fit(X)
        return self

    def transform(self, X):
        return self._model.transform(X)

    def fit_transform(self, X):
        return self._model.fit_transform(X)

    def inverse_transform(self, X):
        return self._model.inverse_transform(X)

    @property
    def components_(self):
        return self._model.components_

    @property
    def mixing_(self):
        return self._model.mixing_


class LDA:
    """
    线性判别分析 (LDA)

    用于有监督降维和分类。

    参数
    ----
    n_components : int, optional
        成分数量
    solver : str
        求解器: 'svd', 'lsqr', 'eigen'
    shrinkage : str, float, or None
        收缩参数

    示例
    ----
    >>> lda = LDA(n_components=2)
    >>> X_lda = lda.fit_transform(X, y)
    """

    def __init__(self, n_components: int = None, solver: str = 'svd',
                 shrinkage=None):
        _check_sklearn()
        self._model = _LDA(
            n_components=n_components, solver=solver, shrinkage=shrinkage
        )

    def fit(self, X, y):
        self._model.fit(X, y)
        return self

    def transform(self, X):
        return self._model.transform(X)

    def fit_transform(self, X, y):
        return self._model.fit_transform(X, y)

    def predict(self, X):
        return self._model.predict(X)

    def predict_proba(self, X):
        return self._model.predict_proba(X)

    def score(self, X, y):
        return self._model.score(X, y)

    @property
    def coef_(self):
        return self._model.coef_

    @property
    def explained_variance_ratio_(self):
        return self._model.explained_variance_ratio_

    @property
    def scalings_(self):
        return self._model.scalings_
