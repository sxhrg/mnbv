"""
HaLa Copula 模块

提供 Copula 建模功能，用于多变量依赖结构分析。
支持 Gaussian、t、Clayton、Gumbel、Frank 等常见 Copula 族，
以及参数估计、模拟和拟合优度检验。
对标 MATLAB Copula 功能。
"""

import numpy as np
from dataclasses import dataclass
from typing import Optional, Union, Tuple, List
import warnings

from hala.numeric.optimize import minimize as _hala_minimize
from hala.numeric.special import gammaln as _hala_gammaln
from hala.stats.distributions import norm as _hala_norm
from hala.stats.distributions import t as _hala_t
from hala.stats.hypothesis import kendalltau as _hala_kendalltau


def _rankdata(values: np.ndarray) -> np.ndarray:
    values = np.asarray(values, dtype=float)
    n = len(values)
    sorter = np.argsort(values)
    ranks = np.empty(n, dtype=float)
    ranks[sorter] = np.arange(1, n + 1, dtype=float)

    sorted_values = values[sorter]
    i = 0
    while i < n:
        j = i + 1
        while j < n and sorted_values[j] == sorted_values[i]:
            j += 1
        if j > i + 1:
            avg_rank = (i + 1 + j) / 2.0
            ranks[sorter[i:j]] = avg_rank
        i = j
    return ranks


class _StatsCompat:
    norm = _hala_norm
    t = _hala_t

    @staticmethod
    def rankdata(values):
        return _rankdata(values)

    @staticmethod
    def kendalltau(x, y):
        result = _hala_kendalltau(x, y)
        return result.statistic, result.pvalue


sp_stats = _StatsCompat()
minimize = _hala_minimize


def gammaln(x):
    result = _hala_gammaln(x)
    if np.isscalar(x):
        return float(result)
    return np.asarray(result, dtype=float)


# ============================================================
# 数据类
# ============================================================

@dataclass
class CopulaFitResult:
    """Copula 拟合结果."""
    copula: str
    params: dict
    loglik: float
    aic: float
    bic: float
    n_obs: int

    def __repr__(self):
        return (f"CopulaFitResult(copula='{self.copula}', "
                f"params={self.params}, loglik={self.loglik:.4f}, "
                f"aic={self.aic:.4f}, bic={self.bic:.4f})")


@dataclass
class GoFResult:
    """拟合优度检验结果."""
    statistic: float
    p_value: float
    method: str

    def __repr__(self):
        return (f"GoFResult(method='{self.method}', "
                f"statistic={self.statistic:.4f}, p_value={self.p_value:.4f})")


# ============================================================
# 辅助函数：伪观测值（经验 CDF 变换）
# ============================================================

def pseudo_obs(data: np.ndarray) -> np.ndarray:
    """将原始数据转换为伪观测值 (pseudo-observations)。

    使用经验 CDF 变换，将每列数据映射到 (0, 1) 区间。

    Parameters
    ----------
    data : np.ndarray, shape (n, d)
        原始数据矩阵。

    Returns
    -------
    np.ndarray, shape (n, d)
        伪观测值矩阵。
    """
    data = np.asarray(data, dtype=float)
    if data.ndim == 1:
        data = data.reshape(-1, 1)
    n = data.shape[0]
    u = np.empty_like(data)
    for j in range(data.shape[1]):
        ranks = sp_stats.rankdata(data[:, j])
        u[:, j] = ranks / (n + 1)
    return u


# ============================================================
# Gaussian Copula
# ============================================================

class GaussianCopula:
    """高斯 Copula。

    Parameters
    ----------
    corr : np.ndarray, optional
        相关系数矩阵。若为 None，需通过 fit() 估计。

    Examples
    --------
    >>> cop = GaussianCopula()
    >>> cop.fit(data)
    >>> samples = cop.rvs(1000)
    """

    def __init__(self, corr: Optional[np.ndarray] = None):
        self.corr = np.asarray(corr, dtype=float) if corr is not None else None
        self._d = corr.shape[0] if corr is not None else None
        self.fit_result_: Optional[CopulaFitResult] = None

    def pdf(self, u: np.ndarray) -> np.ndarray:
        """计算 Copula 密度函数值。"""
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        if self.corr is None:
            raise ValueError("需要先拟合或指定相关系数矩阵")
        d = u.shape[1]
        R = self.corr
        R_inv = np.linalg.inv(R)
        det_R = np.linalg.det(R)
        x = sp_stats.norm.ppf(np.clip(u, 1e-10, 1 - 1e-10))
        # c(u) = |R|^{-1/2} * exp(-0.5 * x^T (R^{-1} - I) x)
        I = np.eye(d)
        M = R_inv - I
        exponent = -0.5 * np.sum(x @ M * x, axis=1)
        c = det_R ** (-0.5) * np.exp(exponent)
        return c

    def cdf(self, u: np.ndarray) -> np.ndarray:
        """计算 Copula CDF（通过蒙特卡洛近似）。"""
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        n_mc = 10000
        results = []
        for row in u:
            samples = self.rvs(n_mc)
            indicator = np.all(samples <= row, axis=1)
            results.append(np.mean(indicator))
        return np.array(results)

    def logpdf(self, u: np.ndarray) -> np.ndarray:
        """计算 Copula 对数密度。"""
        return np.log(np.maximum(self.pdf(u), 1e-300))

    def rvs(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        """从 Copula 中生成随机样本。"""
        if self.corr is None:
            raise ValueError("需要先拟合或指定相关系数矩阵")
        rng = np.random.default_rng(random_state)
        d = self.corr.shape[0]
        z = rng.multivariate_normal(np.zeros(d), self.corr, size=n)
        u = sp_stats.norm.cdf(z)
        return u

    def sample(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        return self.rvs(n, random_state=random_state)

    def fit(self, data: Optional[np.ndarray] = None, method: str = "mle"):
        if isinstance(self, GaussianCopula):
            copula = self
            raw_data = data
        else:
            copula = GaussianCopula()
            raw_data = self if data is None else data

        if raw_data is None:
            raise ValueError("fit data is required")

        copula.fit_result_ = copula._fit_inplace(raw_data, method=method)
        return copula

    def _fit_inplace(self, data: np.ndarray, method: str = "mle") -> 'CopulaFitResult':
        """拟合 Gaussian Copula。

        Parameters
        ----------
        data : np.ndarray
            数据矩阵，可以是原始数据或伪观测值。
        method : str
            'mle' 最大似然估计，'kendall' 基于 Kendall tau。
        """
        u = pseudo_obs(data) if np.any(data > 1) or np.any(data < 0) else data
        n, d = u.shape
        self._d = d

        if method == "kendall":
            tau = np.eye(d)
            for i in range(d):
                for j in range(i + 1, d):
                    t, _ = sp_stats.kendalltau(u[:, i], u[:, j])
                    rho = np.sin(np.pi * t / 2)
                    tau[i, j] = tau[j, i] = rho
            self.corr = tau
        else:
            x = sp_stats.norm.ppf(np.clip(u, 1e-10, 1 - 1e-10))
            self.corr = np.corrcoef(x.T)

        ll = np.sum(self.logpdf(u))
        n_params = d * (d - 1) // 2
        aic = -2 * ll + 2 * n_params
        bic = -2 * ll + np.log(n) * n_params

        return CopulaFitResult(
            copula="gaussian", params={"corr": self.corr},
            loglik=ll, aic=aic, bic=bic, n_obs=n
        )


# ============================================================
# t-Copula
# ============================================================

class TCopula:
    """t-Copula (Student's t Copula)。

    Parameters
    ----------
    corr : np.ndarray, optional
        相关系数矩阵。
    df : float, optional
        自由度。
    """

    def __init__(self, corr: Optional[np.ndarray] = None, df: float = 5.0):
        self.corr = np.asarray(corr, dtype=float) if corr is not None else None
        self.df = df
        self._d = corr.shape[0] if corr is not None else None
        self.fit_result_: Optional[CopulaFitResult] = None

    def pdf(self, u: np.ndarray) -> np.ndarray:
        """计算 t-Copula 密度。"""
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        d = u.shape[1]
        nu = self.df
        R = self.corr
        R_inv = np.linalg.inv(R)
        det_R = np.linalg.det(R)

        x = sp_stats.t.ppf(np.clip(u, 1e-10, 1 - 1e-10), df=nu)

        # 多元 t 密度 / 边际 t 密度之积
        quad = np.sum(x @ R_inv * x, axis=1)
        log_c = (gammaln((nu + d) / 2) + (d - 1) * gammaln(nu / 2)
                 - d * gammaln((nu + 1) / 2)
                 - 0.5 * np.log(det_R)
                 + ((nu + 1) / 2) * np.sum(np.log(1 + x**2 / nu), axis=1)
                 - ((nu + d) / 2) * np.log(1 + quad / nu))
        return np.exp(log_c)

    def logpdf(self, u: np.ndarray) -> np.ndarray:
        """计算 t-Copula 对数密度。"""
        return np.log(np.maximum(self.pdf(u), 1e-300))

    def rvs(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        """从 t-Copula 生成随机样本。"""
        if self.corr is None:
            raise ValueError("需要先拟合或指定相关系数矩阵")
        rng = np.random.default_rng(random_state)
        d = self.corr.shape[0]
        nu = self.df
        z = rng.multivariate_normal(np.zeros(d), self.corr, size=n)
        s = rng.chisquare(nu, size=n)
        x = z / np.sqrt(s / nu)[:, np.newaxis]
        u = sp_stats.t.cdf(x, df=nu)
        return u

    def sample(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        return self.rvs(n, random_state=random_state)

    def fit(self, data: np.ndarray) -> 'CopulaFitResult':
        """拟合 t-Copula。"""
        u = pseudo_obs(data) if np.any(data > 1) or np.any(data < 0) else data
        n, d = u.shape
        self._d = d

        def neg_loglik(params):
            nu = params[0]
            if nu <= 2:
                return 1e10
            self.df = nu
            x = sp_stats.t.ppf(np.clip(u, 1e-10, 1 - 1e-10), df=nu)
            self.corr = np.corrcoef(x.T)
            try:
                ll = np.sum(self.logpdf(u))
                return -ll if np.isfinite(ll) else 1e10
            except Exception:
                return 1e10

        result = minimize(neg_loglik, x0=[5.0], bounds=[(2.1, 100)], method='L-BFGS-B')
        self.df = result.x[0]
        x = sp_stats.t.ppf(np.clip(u, 1e-10, 1 - 1e-10), df=self.df)
        self.corr = np.corrcoef(x.T)

        ll = -result.fun
        n_params = d * (d - 1) // 2 + 1  # corr params + df
        aic = -2 * ll + 2 * n_params
        bic = -2 * ll + np.log(n) * n_params

        result = CopulaFitResult(
            copula="t", params={"corr": self.corr, "df": self.df},
            loglik=ll, aic=aic, bic=bic, n_obs=n
        )
        self.fit_result_ = result
        return result


# ============================================================
# Archimedean Copula 基类
# ============================================================

class _ArchimedeanCopula:
    """Archimedean Copula 基类（仅支持二维）。"""

    family: str = ""

    def __init__(self, theta: Optional[float] = None):
        self.theta = theta
        self.fit_result_: Optional[CopulaFitResult] = None

    def _generator(self, t: np.ndarray) -> np.ndarray:
        raise NotImplementedError

    def _generator_inv(self, s: np.ndarray) -> np.ndarray:
        raise NotImplementedError

    def cdf(self, u: np.ndarray) -> np.ndarray:
        """C(u1, u2) = phi^{-1}(phi(u1) + phi(u2))."""
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        s = self._generator(u[:, 0]) + self._generator(u[:, 1])
        return self._generator_inv(s)

    def pdf(self, u: np.ndarray) -> np.ndarray:
        """Copula 密度（数值微分）。"""
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        h = 1e-5
        u1, u2 = u[:, 0], u[:, 1]
        u1 = np.clip(u1, h, 1 - h)
        u2 = np.clip(u2, h, 1 - h)
        c11 = self.cdf(np.column_stack([u1 + h, u2 + h]))
        c10 = self.cdf(np.column_stack([u1 + h, u2 - h]))
        c01 = self.cdf(np.column_stack([u1 - h, u2 + h]))
        c00 = self.cdf(np.column_stack([u1 - h, u2 - h]))
        density = (c11 - c10 - c01 + c00) / (4 * h * h)
        return np.maximum(density, 1e-300)

    def logpdf(self, u: np.ndarray) -> np.ndarray:
        return np.log(self.pdf(u))

    def fit(self, data: np.ndarray) -> 'CopulaFitResult':
        """通过 MLE 拟合参数。"""
        u = pseudo_obs(data) if np.any(data > 1) or np.any(data < 0) else data
        n = u.shape[0]

        def neg_ll(params):
            self.theta = params[0]
            try:
                ll = np.sum(self.logpdf(u))
                return -ll if np.isfinite(ll) else 1e10
            except Exception:
                return 1e10

        bounds = self._param_bounds()
        x0 = self._param_init(u)
        result = minimize(neg_ll, x0=[x0], bounds=[bounds], method='L-BFGS-B')
        self.theta = result.x[0]

        ll = -result.fun
        aic = -2 * ll + 2
        bic = -2 * ll + np.log(n)

        result = CopulaFitResult(
            copula=self.family, params={"theta": self.theta},
            loglik=ll, aic=aic, bic=bic, n_obs=n
        )
        self.fit_result_ = result
        return result

    def _param_bounds(self) -> Tuple[float, float]:
        raise NotImplementedError

    def _param_init(self, u: np.ndarray) -> float:
        tau, _ = sp_stats.kendalltau(u[:, 0], u[:, 1])
        return max(0.5, abs(tau) * 5)

    def sample(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        return self.rvs(n, random_state=random_state)

    def rvs(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        """条件法生成样本。"""
        raise NotImplementedError


# ============================================================
# Clayton Copula
# ============================================================

class ClaytonCopula(_ArchimedeanCopula):
    """Clayton Copula。

    C(u1, u2) = (u1^{-theta} + u2^{-theta} - 1)^{-1/theta}

    Parameters
    ----------
    theta : float, optional
        参数 theta > 0。
    """
    family = "clayton"

    def _generator(self, t: np.ndarray) -> np.ndarray:
        t = np.clip(t, 1e-10, 1)
        return (t ** (-self.theta) - 1) / self.theta

    def _generator_inv(self, s: np.ndarray) -> np.ndarray:
        return np.maximum(1 + self.theta * s, 0) ** (-1 / self.theta)

    def cdf(self, u: np.ndarray) -> np.ndarray:
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        u1 = np.clip(u[:, 0], 1e-10, 1)
        u2 = np.clip(u[:, 1], 1e-10, 1)
        th = self.theta
        val = u1 ** (-th) + u2 ** (-th) - 1
        return np.maximum(val, 1e-10) ** (-1 / th)

    def pdf(self, u: np.ndarray) -> np.ndarray:
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        u1 = np.clip(u[:, 0], 1e-10, 1 - 1e-10)
        u2 = np.clip(u[:, 1], 1e-10, 1 - 1e-10)
        th = self.theta
        val = u1 ** (-th) + u2 ** (-th) - 1
        c = ((1 + th) * (u1 * u2) ** (-(th + 1))
             * np.maximum(val, 1e-10) ** (-(2 + 1 / th)))
        return np.maximum(c, 1e-300)

    def _param_bounds(self):
        return (0.01, 50.0)

    def _param_init(self, u):
        tau, _ = sp_stats.kendalltau(u[:, 0], u[:, 1])
        tau = np.clip(tau, 0.01, 0.99)
        return 2 * tau / (1 - tau)

    def rvs(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        rng = np.random.default_rng(random_state)
        v1 = rng.uniform(size=n)
        v2 = rng.uniform(size=n)
        th = self.theta
        u1 = v1
        u2 = (v1 ** (-th) * (v2 ** (-th / (1 + th)) - 1) + 1) ** (-1 / th)
        return np.column_stack([u1, u2])


# ============================================================
# Gumbel Copula
# ============================================================

class GumbelCopula(_ArchimedeanCopula):
    """Gumbel Copula。

    C(u1, u2) = exp(-((-log u1)^theta + (-log u2)^theta)^{1/theta})

    Parameters
    ----------
    theta : float, optional
        参数 theta >= 1。
    """
    family = "gumbel"

    def _generator(self, t: np.ndarray) -> np.ndarray:
        t = np.clip(t, 1e-10, 1)
        return (-np.log(t)) ** self.theta

    def _generator_inv(self, s: np.ndarray) -> np.ndarray:
        return np.exp(-np.maximum(s, 0) ** (1 / self.theta))

    def cdf(self, u: np.ndarray) -> np.ndarray:
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        u1 = np.clip(u[:, 0], 1e-10, 1)
        u2 = np.clip(u[:, 1], 1e-10, 1)
        th = self.theta
        s = (-np.log(u1)) ** th + (-np.log(u2)) ** th
        return np.exp(-s ** (1 / th))

    def _param_bounds(self):
        return (1.0, 50.0)

    def _param_init(self, u):
        tau, _ = sp_stats.kendalltau(u[:, 0], u[:, 1])
        tau = np.clip(tau, 0.01, 0.99)
        return 1 / (1 - tau)

    def rvs(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        rng = np.random.default_rng(random_state)
        th = self.theta
        # Marshall-Olkin: 使用稳定分布
        alpha = 1.0 / th
        # 近似稳定分布采样
        w = rng.uniform(size=n)
        e1 = rng.exponential(size=n)
        e2 = rng.exponential(size=n)
        # Sibuya 分布近似
        v = rng.exponential(size=n)
        s = (np.sin(alpha * np.pi * w) / np.sin(np.pi * w) ** (1 / alpha)
             * (np.sin((1 - alpha) * np.pi * w) / v) ** ((1 - alpha) / alpha))
        s = np.maximum(s, 1e-10)
        u1 = np.exp(-(e1 / s) ** alpha)
        u2 = np.exp(-(e2 / s) ** alpha)
        return np.column_stack([u1, u2])


# ============================================================
# Frank Copula
# ============================================================

class FrankCopula(_ArchimedeanCopula):
    """Frank Copula。

    C(u1, u2) = -1/theta * log(1 + (exp(-theta*u1)-1)(exp(-theta*u2)-1)/(exp(-theta)-1))

    Parameters
    ----------
    theta : float, optional
        参数 theta != 0。
    """
    family = "frank"

    def _generator(self, t: np.ndarray) -> np.ndarray:
        t = np.clip(t, 1e-10, 1 - 1e-10)
        return -np.log((np.exp(-self.theta * t) - 1) / (np.exp(-self.theta) - 1))

    def _generator_inv(self, s: np.ndarray) -> np.ndarray:
        return -np.log(1 + np.exp(-s) * (np.exp(-self.theta) - 1)) / self.theta

    def cdf(self, u: np.ndarray) -> np.ndarray:
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        u1 = np.clip(u[:, 0], 1e-10, 1 - 1e-10)
        u2 = np.clip(u[:, 1], 1e-10, 1 - 1e-10)
        th = self.theta
        e_th = np.exp(-th)
        num = (np.exp(-th * u1) - 1) * (np.exp(-th * u2) - 1)
        return -np.log(1 + num / (e_th - 1)) / th

    def pdf(self, u: np.ndarray) -> np.ndarray:
        u = np.asarray(u, dtype=float)
        if u.ndim == 1:
            u = u.reshape(1, -1)
        u1 = np.clip(u[:, 0], 1e-10, 1 - 1e-10)
        u2 = np.clip(u[:, 1], 1e-10, 1 - 1e-10)
        th = self.theta
        e1 = np.exp(-th * u1)
        e2 = np.exp(-th * u2)
        e_th = np.exp(-th)
        num = -th * (e_th - 1) * np.exp(-th * (u1 + u2))
        den = ((e_th - 1) + (e1 - 1) * (e2 - 1)) ** 2
        c = num / den
        return np.maximum(np.abs(c), 1e-300)

    def _param_bounds(self):
        return (-50.0, 50.0)

    def _param_init(self, u):
        tau, _ = sp_stats.kendalltau(u[:, 0], u[:, 1])
        return np.clip(tau * 10, -10, 10)

    def rvs(self, n: int, random_state: Optional[int] = None) -> np.ndarray:
        rng = np.random.default_rng(random_state)
        th = self.theta
        u1 = rng.uniform(size=n)
        w = rng.uniform(size=n)
        e_th = np.exp(-th)
        u2 = -np.log(1 + w * (e_th - 1) / (
            w + (1 - w) * np.exp(-th * u1))) / th
        u2 = np.clip(u2, 0, 1)
        return np.column_stack([u1, u2])


# ============================================================
# 便捷函数
# ============================================================

def copula_select(data: np.ndarray,
                  families: Optional[List[str]] = None) -> dict:
    """自动选择最优 Copula（基于 AIC）。

    Parameters
    ----------
    data : np.ndarray
        二维数据矩阵。
    families : list of str, optional
        候选 Copula 族列表。默认全部。

    Returns
    -------
    CopulaFitResult
        最优拟合结果。
    """
    if families is None:
        families = ["gaussian", "t", "clayton", "gumbel", "frank"]

    copula_map = {
        "gaussian": GaussianCopula,
        "t": TCopula,
        "clayton": ClaytonCopula,
        "gumbel": GumbelCopula,
        "frank": FrankCopula,
    }

    best_name = None
    best_model = None
    best_result = None
    scores = {}
    for name in families:
        if name not in copula_map:
            warnings.warn(f"未知 Copula 族: {name}")
            continue
        try:
            cop = copula_map[name]()
            fit_output = cop.fit(data)
            if isinstance(fit_output, CopulaFitResult):
                fitted_model = cop
                result = fit_output
            else:
                fitted_model = fit_output
                result = getattr(fitted_model, "fit_result_", None)
            if result is None:
                warnings.warn(f"{name} Copula did not produce a fit result")
                continue
            scores[name] = {
                "aic": float(result.aic),
                "bic": float(result.bic),
                "loglik": float(result.loglik),
            }
            if best_result is None or result.aic < best_result.aic:
                best_name = name
                best_model = fitted_model
                best_result = result
        except Exception as e:
            warnings.warn(f"拟合 {name} Copula 失败: {e}")
    return {
        "best_copula": best_name,
        "best_model": best_model,
        "best_result": best_result,
        "scores": scores,
    }


def copula_gof(data: np.ndarray, copula, n_bootstrap: int = 100,
               random_state: Optional[int] = None) -> GoFResult:
    """Copula 拟合优度检验（基于 Cramér-von Mises 统计量的参数 bootstrap）。

    Parameters
    ----------
    data : np.ndarray
        数据矩阵。
    copula : Copula 对象
        已拟合的 Copula。
    n_bootstrap : int
        Bootstrap 次数。
    random_state : int, optional
        随机种子。

    Returns
    -------
    GoFResult
    """
    u = pseudo_obs(data) if np.any(data > 1) or np.any(data < 0) else data
    n = u.shape[0]

    def empirical_cdf(u_data, point):
        return np.mean(np.all(u_data <= point, axis=1))

    def cvm_stat(u_data, cop):
        stat = 0.0
        for i in range(len(u_data)):
            emp = empirical_cdf(u_data, u_data[i])
            if hasattr(cop, 'cdf'):
                theo = cop.cdf(u_data[i].reshape(1, -1))[0]
            else:
                theo = emp
            stat += (emp - theo) ** 2
        return stat

    observed_stat = cvm_stat(u, copula)

    rng = np.random.default_rng(random_state)
    count = 0
    for _ in range(n_bootstrap):
        sim = copula.rvs(n, random_state=rng.integers(0, 2**31))
        try:
            cop_boot = copula.__class__()
            cop_boot.fit(sim)
            boot_stat = cvm_stat(sim, cop_boot)
            if boot_stat >= observed_stat:
                count += 1
        except Exception:
            continue

    p_value = count / n_bootstrap

    return GoFResult(
        statistic=observed_stat,
        p_value=p_value,
        method="Cramér-von Mises bootstrap"
    )
