"""
代理模型与贝叶斯优化。

纯 NumPy 实现的高斯过程代理模型、径向基函数代理模型、
采集函数以及贝叶斯优化器（含约束版本）。

主要组件
--------
- GaussianProcessSurrogate : 高斯过程代理模型（RBF / Matern 核）
- RBFSurrogate : 径向基函数代理模型
- AcquisitionFunction : 采集函数（EI / PI / UCB / KG）
- BayesianOptimizer : 贝叶斯优化完整流程
- ConstrainedBayesianOptimizer : 约束贝叶斯优化
"""

from __future__ import annotations

from typing import Callable, Dict, List, Optional, Tuple, Union

import numpy as np
from numpy.linalg import cholesky, solve


def _make_rng(random_state: Optional[int]):
    """Honor NumPy's global seed when no explicit per-instance seed is provided."""
    return np.random if random_state is None else np.random.RandomState(random_state)

# ---------------------------------------------------------------------------
# 核函数
# ---------------------------------------------------------------------------


def _rbf_kernel(
    X1: np.ndarray,
    X2: np.ndarray,
    length_scale: float = 1.0,
    variance: float = 1.0,
) -> np.ndarray:
    """RBF（径向基 / 平方指数）核函数。

    Parameters
    ----------
    X1 : ndarray, shape (n1, d)
        第一组输入点。
    X2 : ndarray, shape (n2, d)
        第二组输入点。
    length_scale : float
        长度尺度参数。
    variance : float
        信号方差。

    Returns
    -------
    ndarray, shape (n1, n2)
        核矩阵。
    """
    sq_dist = (
        np.sum(X1 ** 2, axis=1, keepdims=True)
        + np.sum(X2 ** 2, axis=1)
        - 2.0 * X1 @ X2.T
    )
    return variance * np.exp(-0.5 * sq_dist / (length_scale ** 2))


def _matern_kernel(
    X1: np.ndarray,
    X2: np.ndarray,
    length_scale: float = 1.0,
    variance: float = 1.0,
    nu: float = 2.5,
) -> np.ndarray:
    """Matern 核函数（支持 nu=0.5, 1.5, 2.5）。

    Parameters
    ----------
    X1 : ndarray, shape (n1, d)
    X2 : ndarray, shape (n2, d)
    length_scale : float
        长度尺度。
    variance : float
        信号方差。
    nu : float
        光滑度参数，支持 0.5、1.5、2.5。

    Returns
    -------
    ndarray, shape (n1, n2)
        核矩阵。
    """
    sq_dist = (
        np.sum(X1 ** 2, axis=1, keepdims=True)
        + np.sum(X2 ** 2, axis=1)
        - 2.0 * X1 @ X2.T
    )
    sq_dist = np.maximum(sq_dist, 0.0)
    dist = np.sqrt(sq_dist)
    scaled = dist / length_scale

    if nu == 0.5:
        K = np.exp(-scaled)
    elif nu == 1.5:
        sqrt3 = np.sqrt(3.0) * scaled
        K = (1.0 + sqrt3) * np.exp(-sqrt3)
    elif nu == 2.5:
        sqrt5 = np.sqrt(5.0) * scaled
        K = (1.0 + sqrt5 + 5.0 / 3.0 * scaled ** 2) * np.exp(-sqrt5)
    else:
        # 回退到 RBF
        K = np.exp(-0.5 * scaled ** 2)

    return variance * K


# ---------------------------------------------------------------------------
# GaussianProcessSurrogate
# ---------------------------------------------------------------------------


class GaussianProcessSurrogate:
    """高斯过程代理模型。

    Parameters
    ----------
    kernel : str, optional
        核函数类型，``'rbf'`` 或 ``'matern'``，默认 ``'rbf'``。
    length_scale : float, optional
        核函数长度尺度，默认 1.0。
    variance : float, optional
        信号方差，默认 1.0。
    noise : float, optional
        观测噪声方差，默认 1e-6。
    nu : float, optional
        Matern 核的光滑度参数，默认 2.5。
    optimize_hyperparams : bool, optional
        是否在拟合时优化超参数，默认 ``False``。
    """

    def __init__(
        self,
        kernel: str = "rbf",
        length_scale: float = 1.0,
        variance: float = 1.0,
        noise: float = 1e-6,
        nu: float = 2.5,
        optimize_hyperparams: bool = False,
    ):
        self.kernel = kernel.lower()
        self.length_scale = length_scale
        self.variance = variance
        self.noise = noise
        self.nu = nu
        self.optimize_hyperparams = optimize_hyperparams

        self.X_train: Optional[np.ndarray] = None
        self.y_train: Optional[np.ndarray] = None
        self._L: Optional[np.ndarray] = None
        self._alpha: Optional[np.ndarray] = None

    def _compute_kernel(self, X1: np.ndarray, X2: np.ndarray) -> np.ndarray:
        """计算核矩阵。"""
        if self.kernel == "matern":
            return _matern_kernel(X1, X2, self.length_scale, self.variance, self.nu)
        return _rbf_kernel(X1, X2, self.length_scale, self.variance)

    def _negative_log_marginal_likelihood(
        self, params: np.ndarray, X: np.ndarray, y: np.ndarray
    ) -> float:
        """负对数边际似然（用于超参数优化）。

        Parameters
        ----------
        params : ndarray
            ``[log(length_scale), log(variance), log(noise)]``。
        X : ndarray
        y : ndarray

        Returns
        -------
        float
            负对数边际似然值。
        """
        ls = np.exp(params[0])
        var = np.exp(params[1])
        noise = np.exp(params[2])

        if self.kernel == "matern":
            K = _matern_kernel(X, X, ls, var, self.nu)
        else:
            K = _rbf_kernel(X, X, ls, var)

        K += noise * np.eye(len(X))
        try:
            L = cholesky(K)
        except np.linalg.LinAlgError:
            return 1e10

        alpha = solve(L.T, solve(L, y))
        n = len(y)
        nll = (
            0.5 * y @ alpha
            + np.sum(np.log(np.diag(L)))
            + 0.5 * n * np.log(2.0 * np.pi)
        )
        return float(nll)

    def _optimize_params(self, X: np.ndarray, y: np.ndarray) -> None:
        """简单网格搜索优化超参数。"""
        best_nll = np.inf
        best_params = np.array(
            [np.log(self.length_scale), np.log(self.variance), np.log(self.noise)]
        )

        for log_ls in np.linspace(-2, 2, 10):
            for log_var in np.linspace(-2, 2, 5):
                for log_noise in np.linspace(-8, -2, 5):
                    params = np.array([log_ls, log_var, log_noise])
                    nll = self._negative_log_marginal_likelihood(params, X, y)
                    if nll < best_nll:
                        best_nll = nll
                        best_params = params

        self.length_scale = float(np.exp(best_params[0]))
        self.variance = float(np.exp(best_params[1]))
        self.noise = float(np.exp(best_params[2]))

    def fit(self, X: np.ndarray, y: np.ndarray) -> "GaussianProcessSurrogate":
        """拟合高斯过程模型。

        Parameters
        ----------
        X : ndarray, shape (n, d)
            训练输入。
        y : ndarray, shape (n,)
            训练目标值。

        Returns
        -------
        GaussianProcessSurrogate
            自身引用。
        """
        X = np.atleast_2d(X)
        y = np.asarray(y, dtype=np.float64).ravel()
        self.X_train = X
        self.y_train = y

        if self.optimize_hyperparams:
            self._optimize_params(X, y)

        K = self._compute_kernel(X, X) + self.noise * np.eye(len(X))
        self._L = cholesky(K)
        self._alpha = solve(self._L.T, solve(self._L, y))
        return self

    def predict(
        self, X: np.ndarray, return_std: Optional[bool] = None
    ) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
        """预测新点的均值和（可选的）标准差。

        Parameters
        ----------
        X : ndarray, shape (m, d)
            预测输入。
        return_std : bool, optional
            是否返回标准差，默认 ``False``。

        Returns
        -------
        mean : ndarray, shape (m,)
            预测均值。
        std : ndarray, shape (m,)
            预测标准差（仅当 ``return_std=True``）。
        """
        if self.X_train is None or self._L is None or self._alpha is None:
            raise RuntimeError("GaussianProcessSurrogate must be fitted before predict().")

        X = np.atleast_2d(X)
        K_star = self._compute_kernel(self.X_train, X)
        mean = K_star.T @ self._alpha

        if return_std is False:
            return mean

        v = solve(self._L, K_star)
        K_ss = self._compute_kernel(X, X)
        cov = K_ss - v.T @ v
        std = np.sqrt(np.maximum(np.diag(cov), 0.0))
        return mean, std

    def log_marginal_likelihood(self) -> float:
        """返回当前超参数下的对数边际似然。

        Returns
        -------
        float
        """
        params = np.array(
            [np.log(self.length_scale), np.log(self.variance), np.log(self.noise)]
        )
        return -self._negative_log_marginal_likelihood(
            params, self.X_train, self.y_train
        )


# ---------------------------------------------------------------------------
# RBFSurrogate
# ---------------------------------------------------------------------------


class RBFSurrogate:
    """径向基函数（RBF）代理模型。

    使用 RBF 插值构建代理模型。

    Parameters
    ----------
    kernel : str, optional
        RBF 类型：``'multiquadric'``、``'inverse_multiquadric'``、
        ``'gaussian'``、``'linear'``、``'cubic'``、``'thin_plate'``。
        默认 ``'multiquadric'``。
    epsilon : float, optional
        形状参数，默认 1.0。
    """

    def __init__(self, kernel: str = "multiquadric", epsilon: float = 1.0):
        self.kernel_name = kernel.lower()
        self.epsilon = epsilon
        self.X_train: Optional[np.ndarray] = None
        self._weights: Optional[np.ndarray] = None

    def _phi(self, r: np.ndarray) -> np.ndarray:
        """计算径向基函数值。

        Parameters
        ----------
        r : ndarray
            距离矩阵。

        Returns
        -------
        ndarray
            RBF 值。
        """
        eps = self.epsilon
        if self.kernel_name == "multiquadric":
            return np.sqrt(1.0 + (eps * r) ** 2)
        elif self.kernel_name == "inverse_multiquadric":
            return 1.0 / np.sqrt(1.0 + (eps * r) ** 2)
        elif self.kernel_name == "gaussian":
            return np.exp(-(eps * r) ** 2)
        elif self.kernel_name == "linear":
            return r
        elif self.kernel_name == "cubic":
            return r ** 3
        elif self.kernel_name == "thin_plate":
            with np.errstate(divide="ignore", invalid="ignore"):
                result = np.where(r > 0, r ** 2 * np.log(r), 0.0)
            return result
        else:
            return np.sqrt(1.0 + (eps * r) ** 2)

    @staticmethod
    def _cdist(X1: np.ndarray, X2: np.ndarray) -> np.ndarray:
        """计算欧氏距离矩阵。"""
        sq = (
            np.sum(X1 ** 2, axis=1, keepdims=True)
            + np.sum(X2 ** 2, axis=1)
            - 2.0 * X1 @ X2.T
        )
        return np.sqrt(np.maximum(sq, 0.0))

    def fit(self, X: np.ndarray, y: np.ndarray) -> "RBFSurrogate":
        """拟合 RBF 代理模型。

        Parameters
        ----------
        X : ndarray, shape (n, d)
            训练输入。
        y : ndarray, shape (n,)
            训练目标值。

        Returns
        -------
        RBFSurrogate
            自身引用。
        """
        X = np.atleast_2d(X)
        y = np.asarray(y, dtype=np.float64).ravel()
        self.X_train = X

        R = self._cdist(X, X)
        A = self._phi(R)
        # 添加正则化
        A += 1e-10 * np.eye(len(X))
        self._weights = np.linalg.solve(A, y)
        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测新点的函数值。

        Parameters
        ----------
        X : ndarray, shape (m, d)
            预测输入。

        Returns
        -------
        ndarray, shape (m,)
            预测值。
        """
        X = np.atleast_2d(X)
        R = self._cdist(X, self.X_train)
        Phi = self._phi(R)
        return Phi @ self._weights


# ---------------------------------------------------------------------------
# AcquisitionFunction
# ---------------------------------------------------------------------------


def _normal_cdf(x: np.ndarray) -> np.ndarray:
    """标准正态分布 CDF 的近似计算。"""
    return 0.5 * (1.0 + np.vectorize(_erf)(x / np.sqrt(2.0)))


def _erf(x: float) -> float:
    """误差函数的近似（Abramowitz & Stegun）。"""
    sign = 1.0 if x >= 0 else -1.0
    x = abs(x)
    t = 1.0 / (1.0 + 0.3275911 * x)
    poly = t * (
        0.254829592
        + t * (-0.284496736 + t * (1.421413741 + t * (-1.453152027 + t * 1.061405429)))
    )
    return sign * (1.0 - poly * np.exp(-x * x))


def _normal_pdf(x: np.ndarray) -> np.ndarray:
    """标准正态分布 PDF。"""
    return np.exp(-0.5 * x ** 2) / np.sqrt(2.0 * np.pi)


class AcquisitionFunction:
    """采集函数，用于贝叶斯优化中选择下一个评估点。

    Parameters
    ----------
    kind : str
        采集函数类型：``'EI'``（期望改进）、``'PI'``（改进概率）、
        ``'UCB'``（置信上界）、``'KG'``（知识梯度近似）。
    xi : float, optional
        EI / PI 的探索参数，默认 0.01。
    kappa : float, optional
        UCB 的探索参数，默认 2.0。
    """

    def __init__(self, kind: str = "EI", xi: float = 0.01, kappa: float = 2.0):
        self.kind = kind.upper()
        self.xi = xi
        self.kappa = kappa

    def __call__(
        self,
        mean: np.ndarray,
        std: np.ndarray,
        y_best: float,
    ) -> np.ndarray:
        """计算采集函数值。

        Parameters
        ----------
        mean : ndarray, shape (m,)
            预测均值。
        std : ndarray, shape (m,)
            预测标准差。
        y_best : float
            当前最优观测值（最小化问题取最小值）。

        Returns
        -------
        ndarray, shape (m,)
            采集函数值（越大越好）。
        """
        std = np.maximum(std, 1e-12)

        if self.kind == "EI":
            improvement = y_best - mean - self.xi
            Z = improvement / std
            ei = improvement * _normal_cdf(Z) + std * _normal_pdf(Z)
            return np.maximum(ei, 0.0)

        elif self.kind == "PI":
            Z = (y_best - mean - self.xi) / std
            return _normal_cdf(Z)

        elif self.kind == "UCB":
            return -(mean - self.kappa * std)

        elif self.kind == "KG":
            # 知识梯度的简化近似：类似 EI 但加权不同
            improvement = y_best - mean
            Z = improvement / std
            kg = std * (_normal_pdf(Z) + Z * _normal_cdf(Z))
            return np.maximum(kg, 0.0)

        else:
            raise ValueError(f"未知的采集函数类型: {self.kind}")


    def evaluate(
        self,
        mean: np.ndarray,
        std: np.ndarray,
        f_best: Optional[float] = None,
        y_best: Optional[float] = None,
    ) -> np.ndarray:
        """Backward-compatible alias for older optimization call sites."""
        best = y_best if y_best is not None else f_best
        if best is None:
            raise TypeError("evaluate() requires f_best or y_best.")
        return self(mean, std, float(best))


# ---------------------------------------------------------------------------
# BayesianOptimizer
# ---------------------------------------------------------------------------


class BayesianOptimizer:
    """贝叶斯优化器。

    使用高斯过程代理模型和采集函数进行黑盒函数优化。

    Parameters
    ----------
    objective : callable
        目标函数 ``f(x) -> float``，其中 ``x`` 为 1-D ndarray。
    bounds : ndarray, shape (d, 2)
        每个维度的搜索范围 ``[[low, high], ...]``。
    surrogate : GaussianProcessSurrogate or None, optional
        代理模型，默认创建 RBF 核 GP。
    acquisition : AcquisitionFunction or None, optional
        采集函数，默认 EI。
    n_init : int, optional
        初始随机采样点数，默认 5。
    n_iter : int, optional
        优化迭代次数，默认 25。
    n_candidates : int, optional
        每次迭代中采集函数的候选点数，默认 1000。
    random_state : int or None, optional
        随机种子。
    """

    def __init__(
        self,
        objective: Callable,
        bounds: np.ndarray,
        surrogate: Optional[GaussianProcessSurrogate] = None,
        acquisition: Optional[AcquisitionFunction] = None,
        n_init: int = 5,
        n_iter: int = 25,
        n_candidates: int = 1000,
        random_state: Optional[int] = None,
    ):
        self.objective = objective
        self.bounds = np.asarray(bounds, dtype=np.float64)
        self.surrogate = surrogate or GaussianProcessSurrogate(kernel="rbf")
        self.acquisition = acquisition or AcquisitionFunction("EI")
        self.n_init = n_init
        self.n_iter = n_iter
        self.n_candidates = n_candidates
        self.rng = _make_rng(random_state)

        self.X_observed: Optional[np.ndarray] = None
        self.y_observed: Optional[np.ndarray] = None
        self.best_x: Optional[np.ndarray] = None
        self.best_y: float = np.inf

    def _random_sample(self, n: int) -> np.ndarray:
        """在搜索范围内均匀随机采样。

        Parameters
        ----------
        n : int
            采样点数。

        Returns
        -------
        ndarray, shape (n, d)
        """
        d = self.bounds.shape[0]
        samples = self.rng.uniform(size=(n, d))
        return samples * (self.bounds[:, 1] - self.bounds[:, 0]) + self.bounds[:, 0]

    def _select_next(self) -> np.ndarray:
        """通过采集函数选择下一个评估点。

        Returns
        -------
        ndarray, shape (d,)
            下一个评估点。
        """
        candidates = self._random_sample(self.n_candidates)
        mean, std = self.surrogate.predict(candidates, return_std=True)
        acq_values = self.acquisition(mean, std, self.best_y)
        best_idx = np.argmax(acq_values)
        return candidates[best_idx]

    def optimize(self, n_iter: Optional[int] = None) -> Tuple[np.ndarray, float]:
        """执行贝叶斯优化。

        Returns
        -------
        best_x : ndarray, shape (d,)
            最优解。
        best_y : float
            最优目标值。
        """
        # 初始采样
        X_init = self._random_sample(self.n_init)
        y_init = np.array([self.objective(x) for x in X_init])

        self.X_observed = X_init
        self.y_observed = y_init

        best_idx = np.argmin(y_init)
        self.best_x = X_init[best_idx].copy()
        self.best_y = float(y_init[best_idx])

        # 迭代优化
        total_iterations = self.n_iter if n_iter is None else int(n_iter)
        for _ in range(total_iterations):
            self.surrogate.fit(self.X_observed, self.y_observed)
            x_next = self._select_next()
            y_next = self.objective(x_next)

            self.X_observed = np.vstack([self.X_observed, x_next.reshape(1, -1)])
            self.y_observed = np.append(self.y_observed, y_next)

            if y_next < self.best_y:
                self.best_y = float(y_next)
                self.best_x = x_next.copy()

        return self.best_x, self.best_y


# ---------------------------------------------------------------------------
# ConstrainedBayesianOptimizer
# ---------------------------------------------------------------------------


class ConstrainedBayesianOptimizer:
    """约束贝叶斯优化器。

    在满足约束条件的前提下最小化目标函数。每个约束函数
    ``g_i(x) <= 0`` 由独立的 GP 建模。

    Parameters
    ----------
    objective : callable
        目标函数 ``f(x) -> float``。
    constraints : list of callable
        约束函数列表，每个 ``g(x) -> float``，要求 ``g(x) <= 0``。
    bounds : ndarray, shape (d, 2)
        搜索范围。
    n_init : int, optional
        初始采样点数，默认 5。
    n_iter : int, optional
        迭代次数，默认 25。
    n_candidates : int, optional
        候选点数，默认 1000。
    random_state : int or None, optional
        随机种子。
    """

    def __init__(
        self,
        objective: Callable,
        constraints: List[Callable],
        bounds: np.ndarray,
        n_init: int = 5,
        n_iter: int = 25,
        n_candidates: int = 1000,
        random_state: Optional[int] = None,
    ):
        self.objective = objective
        self.constraints = constraints
        self.bounds = np.asarray(bounds, dtype=np.float64)
        self.n_init = n_init
        self.n_iter = n_iter
        self.n_candidates = n_candidates
        self.rng = _make_rng(random_state)

        self.gp_obj = GaussianProcessSurrogate(kernel="rbf")
        self.gp_cons = [
            GaussianProcessSurrogate(kernel="rbf") for _ in constraints
        ]

        self.X_observed: Optional[np.ndarray] = None
        self.y_observed: Optional[np.ndarray] = None
        self.c_observed: Optional[List[np.ndarray]] = None
        self.best_x: Optional[np.ndarray] = None
        self.best_y: float = np.inf

    def _random_sample(self, n: int) -> np.ndarray:
        """在搜索范围内均匀随机采样。"""
        d = self.bounds.shape[0]
        samples = self.rng.uniform(size=(n, d))
        return samples * (self.bounds[:, 1] - self.bounds[:, 0]) + self.bounds[:, 0]

    def _feasibility_probability(self, X: np.ndarray) -> np.ndarray:
        """计算候选点的可行概率。

        Parameters
        ----------
        X : ndarray, shape (m, d)
            候选点。

        Returns
        -------
        ndarray, shape (m,)
            可行概率（所有约束同时满足的概率）。
        """
        prob = np.ones(len(X))
        for gp_c in self.gp_cons:
            mean_c, std_c = gp_c.predict(X, return_std=True)
            std_c = np.maximum(std_c, 1e-12)
            # P(g(x) <= 0) = Phi(-mean / std)
            prob *= _normal_cdf(-mean_c / std_c)
        return prob

    def optimize(self) -> Tuple[np.ndarray, float]:
        """执行约束贝叶斯优化。

        Returns
        -------
        best_x : ndarray, shape (d,)
            最优可行解。
        best_y : float
            最优目标值。若无可行解则返回 ``np.inf``。
        """
        # 初始采样
        X_init = self._random_sample(self.n_init)
        y_init = np.array([self.objective(x) for x in X_init])
        c_init = [
            np.array([g(x) for x in X_init]) for g in self.constraints
        ]

        self.X_observed = X_init
        self.y_observed = y_init
        self.c_observed = c_init

        # 找初始可行最优
        feasible_mask = np.ones(len(X_init), dtype=bool)
        for cv in c_init:
            feasible_mask &= cv <= 0
        if np.any(feasible_mask):
            feasible_y = y_init.copy()
            feasible_y[~feasible_mask] = np.inf
            best_idx = np.argmin(feasible_y)
            self.best_x = X_init[best_idx].copy()
            self.best_y = float(y_init[best_idx])

        acq = AcquisitionFunction("EI")

        for _ in range(self.n_iter):
            self.gp_obj.fit(self.X_observed, self.y_observed)
            for i, gp_c in enumerate(self.gp_cons):
                gp_c.fit(self.X_observed, self.c_observed[i])

            candidates = self._random_sample(self.n_candidates)
            mean, std = self.gp_obj.predict(candidates, return_std=True)

            y_best = self.best_y if self.best_y < np.inf else float(np.min(self.y_observed))
            ei = acq(mean, std, y_best)
            feas_prob = self._feasibility_probability(candidates)

            # 约束 EI = EI * P(feasible)
            constrained_ei = ei * feas_prob
            best_idx = np.argmax(constrained_ei)
            x_next = candidates[best_idx]

            y_next = self.objective(x_next)
            c_next = [g(x_next) for g in self.constraints]

            self.X_observed = np.vstack([self.X_observed, x_next.reshape(1, -1)])
            self.y_observed = np.append(self.y_observed, y_next)
            for i in range(len(self.constraints)):
                self.c_observed[i] = np.append(self.c_observed[i], c_next[i])

            if all(c <= 0 for c in c_next) and y_next < self.best_y:
                self.best_y = float(y_next)
                self.best_x = x_next.copy()

        return self.best_x, self.best_y
