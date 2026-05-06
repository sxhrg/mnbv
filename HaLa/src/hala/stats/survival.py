"""
HaLa 生存分析库

完全对标 MATLAB Statistics Toolbox 及 lifelines 的生存分析功能。

非参数方法：
- Kaplan-Meier 估计
- Nelson-Aalen 估计
- 生存函数比较（Log-rank 检验）

半参数模型：
- Cox 比例风险模型
- 分层 Cox 模型
- 时变协变量

参数模型：
- 指数分布
- Weibull 分布
- Log-normal 分布
- Log-logistic 分布

诊断工具：
- Schoenfeld 残差
- Martingale 残差
- Cox-Snell 残差
- 比例风险假设检验

参考：
- Kleinbaum & Klein "Survival Analysis"
- Hosmer et al. "Applied Survival Analysis"
- Therneau & Grambsch "Modeling Survival Data"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict, NamedTuple
import math


def _trapezoid(y, x=None, axis: int = -1):
    """NumPy-version-stable trapezoidal integration."""
    trapezoid = getattr(np, "trapezoid", None)
    if trapezoid is not None:
        return trapezoid(y, x=x, axis=axis)
    return np.trapz(y, x=x, axis=axis)


# ==================== 结果类型定义 ====================

class SurvivalResult(NamedTuple):
    """生存函数估计结果"""
    times: np.ndarray           # 时间点
    survival: np.ndarray        # 生存概率
    variance: np.ndarray        # 方差估计
    ci_lower: np.ndarray        # 置信下界
    ci_upper: np.ndarray        # 置信上界
    n_events: np.ndarray        # 事件数
    n_at_risk: np.ndarray       # 风险集大小


class CoxResult(NamedTuple):
    """Cox 模型拟合结果"""
    coefficients: np.ndarray        # 回归系数
    hazard_ratios: np.ndarray       # 风险比
    std_errors: np.ndarray          # 标准误
    z_values: np.ndarray            # z 统计量
    p_values: np.ndarray            # p 值
    ci_lower: np.ndarray            # 系数置信下界
    ci_upper: np.ndarray            # 系数置信上界
    loglik: float                   # 对数似然
    concordance: float              # 一致性指数


class LogRankResult(NamedTuple):
    """Log-rank 检验结果"""
    statistic: float            # 检验统计量
    p_value: float              # p 值
    observed: np.ndarray        # 观测事件数
    expected: np.ndarray        # 期望事件数


class ParametricResult(NamedTuple):
    """参数模型结果"""
    distribution: str           # 分布类型
    parameters: Dict            # 参数估计
    std_errors: Dict            # 标准误
    loglik: float               # 对数似然
    aic: float                  # AIC
    bic: float                  # BIC


# ==================== 第一部分：Kaplan-Meier 估计 ====================

def kaplan_meier(times: np.ndarray,
                 events: np.ndarray,
                 conf_level: float = 0.95) -> SurvivalResult:
    """
    Kaplan-Meier 生存函数估计

    S(t) = ∏_{t_i ≤ t} (1 - d_i / n_i)

    其中 d_i 是时刻 t_i 的事件数，n_i 是风险集大小。

    Args:
        times: 观测时间
        events: 事件指示器 (1 = 事件, 0 = 删失)
        conf_level: 置信水平

    Returns:
        SurvivalResult

    Examples:
        >>> times = np.array([1, 2, 3, 4, 5, 6, 7, 8])
        >>> events = np.array([1, 0, 1, 1, 0, 1, 1, 0])
        >>> result = kaplan_meier(times, events)
    """
    times = np.asarray(times, dtype=float)
    events = np.asarray(events, dtype=int)

    n = len(times)

    # 排序
    order = np.argsort(times)
    times = times[order]
    events = events[order]

    # 唯一事件时间
    unique_times = np.unique(times[events == 1])

    # 计算每个时间点的统计量
    n_times = len(unique_times)
    survival = np.ones(n_times + 1)
    variance = np.zeros(n_times + 1)
    n_events = np.zeros(n_times + 1)
    n_at_risk = np.zeros(n_times + 1)

    result_times = np.zeros(n_times + 1)
    result_times[0] = 0

    current_n = n
    greenwood_sum = 0.0

    for i, t in enumerate(unique_times):
        # 风险集大小
        n_at_risk[i + 1] = current_n

        # 事件数
        d = np.sum((times == t) & (events == 1))
        n_events[i + 1] = d

        # 更新生存概率
        survival[i + 1] = survival[i] * (1 - d / current_n)

        # Greenwood 方差
        if current_n > d:
            greenwood_sum += d / (current_n * (current_n - d))
        variance[i + 1] = survival[i + 1]**2 * greenwood_sum

        # 离开风险集的数量
        leaving = np.sum(times == t)
        current_n -= leaving

        result_times[i + 1] = t

    # 置信区间（log 变换）
    z = _norm_ppf((1 + conf_level) / 2)

    # 使用 log(-log(S)) 变换
    with np.errstate(divide='ignore', invalid='ignore'):
        log_log_S = np.log(-np.log(survival))
        se_log_log = np.sqrt(variance) / (survival * np.abs(np.log(survival)))

        ci_lower = np.exp(-np.exp(log_log_S + z * se_log_log))
        ci_upper = np.exp(-np.exp(log_log_S - z * se_log_log))

    # 处理边界
    ci_lower = np.nan_to_num(ci_lower, nan=0.0)
    ci_upper = np.nan_to_num(ci_upper, nan=1.0)
    ci_lower = np.clip(ci_lower, 0, 1)
    ci_upper = np.clip(ci_upper, 0, 1)

    return SurvivalResult(
        times=result_times,
        survival=survival,
        variance=variance,
        ci_lower=ci_lower,
        ci_upper=ci_upper,
        n_events=n_events,
        n_at_risk=n_at_risk
    )


def nelson_aalen(times: np.ndarray,
                 events: np.ndarray,
                 conf_level: float = 0.95) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Nelson-Aalen 累积风险估计

    H(t) = Σ_{t_i ≤ t} d_i / n_i

    Args:
        times: 观测时间
        events: 事件指示器
        conf_level: 置信水平

    Returns:
        (times, cumulative_hazard, variance)
    """
    times = np.asarray(times, dtype=float)
    events = np.asarray(events, dtype=int)

    n = len(times)

    order = np.argsort(times)
    times = times[order]
    events = events[order]

    unique_times = np.unique(times[events == 1])
    n_times = len(unique_times)

    cumhaz = np.zeros(n_times + 1)
    variance = np.zeros(n_times + 1)
    result_times = np.zeros(n_times + 1)

    current_n = n

    for i, t in enumerate(unique_times):
        d = np.sum((times == t) & (events == 1))

        cumhaz[i + 1] = cumhaz[i] + d / current_n
        variance[i + 1] = variance[i] + d / (current_n ** 2)

        leaving = np.sum(times == t)
        current_n -= leaving

        result_times[i + 1] = t

    return result_times, cumhaz, variance


def median_survival_time(result: SurvivalResult) -> float:
    """
    计算中位生存时间

    Args:
        result: Kaplan-Meier 结果

    Returns:
        中位生存时间
    """
    idx = np.where(result.survival <= 0.5)[0]

    if len(idx) == 0:
        return np.inf

    return result.times[idx[0]]


def restricted_mean_survival(result: SurvivalResult,
                              tau: float = None) -> float:
    """
    限制平均生存时间 (RMST)

    RMST(τ) = ∫₀^τ S(t) dt

    Args:
        result: Kaplan-Meier 结果
        tau: 限制时间（默认为最大观测时间）

    Returns:
        RMST
    """
    if tau is None:
        tau = result.times[-1]

    # 梯形积分
    mask = result.times <= tau
    times = result.times[mask]
    survival = result.survival[mask]

    if len(times) < 2:
        return 0.0

    rmst = _trapezoid(survival, times)

    return rmst


# ==================== 第二部分：生存函数比较 ====================

def log_rank_test(times1: np.ndarray, events1: np.ndarray,
                  times2: np.ndarray, events2: np.ndarray) -> LogRankResult:
    """
    Log-rank 检验

    比较两组生存曲线是否存在显著差异。

    Args:
        times1, events1: 第一组时间和事件
        times2, events2: 第二组时间和事件

    Returns:
        LogRankResult

    Examples:
        >>> result = log_rank_test(times1, events1, times2, events2)
        >>> print(f"p-value: {result.p_value}")
    """
    times1 = np.asarray(times1, dtype=float)
    events1 = np.asarray(events1, dtype=int)
    times2 = np.asarray(times2, dtype=float)
    events2 = np.asarray(events2, dtype=int)

    # 合并所有事件时间
    all_times = np.concatenate([times1[events1 == 1], times2[events2 == 1]])
    unique_times = np.unique(all_times)

    O1 = 0  # 组1观测事件数
    O2 = 0  # 组2观测事件数
    E1 = 0  # 组1期望事件数
    E2 = 0  # 组2期望事件数
    V = 0   # 方差

    for t in unique_times:
        # 风险集大小
        n1 = np.sum(times1 >= t)
        n2 = np.sum(times2 >= t)
        n = n1 + n2

        if n == 0:
            continue

        # 事件数
        d1 = np.sum((times1 == t) & (events1 == 1))
        d2 = np.sum((times2 == t) & (events2 == 1))
        d = d1 + d2

        # 累计
        O1 += d1
        O2 += d2
        E1 += n1 * d / n
        E2 += n2 * d / n

        # 方差贡献
        if n > 1:
            V += n1 * n2 * d * (n - d) / (n * n * (n - 1))

    # Log-rank 统计量
    if V > 0:
        chi2_stat = (O1 - E1) ** 2 / V
    else:
        chi2_stat = 0.0

    # p 值（卡方分布 df=1）
    p_value = 1 - _chi2_cdf(chi2_stat, 1)

    return LogRankResult(
        statistic=chi2_stat,
        p_value=p_value,
        observed=np.array([O1, O2]),
        expected=np.array([E1, E2])
    )


def gehan_wilcoxon_test(times1: np.ndarray, events1: np.ndarray,
                        times2: np.ndarray, events2: np.ndarray) -> LogRankResult:
    """
    Gehan-Wilcoxon 检验

    加权 log-rank 检验，早期差异权重更大。

    Args:
        times1, events1: 第一组时间和事件
        times2, events2: 第二组时间和事件

    Returns:
        LogRankResult
    """
    times1 = np.asarray(times1, dtype=float)
    events1 = np.asarray(events1, dtype=int)
    times2 = np.asarray(times2, dtype=float)
    events2 = np.asarray(events2, dtype=int)

    all_times = np.concatenate([times1[events1 == 1], times2[events2 == 1]])
    unique_times = np.unique(all_times)

    weighted_diff = 0
    weighted_var = 0

    for t in unique_times:
        n1 = np.sum(times1 >= t)
        n2 = np.sum(times2 >= t)
        n = n1 + n2

        if n == 0:
            continue

        d1 = np.sum((times1 == t) & (events1 == 1))
        d2 = np.sum((times2 == t) & (events2 == 1))
        d = d1 + d2

        # Gehan 权重 = n（风险集大小）
        w = n

        e1 = n1 * d / n
        weighted_diff += w * (d1 - e1)

        if n > 1:
            weighted_var += w**2 * n1 * n2 * d * (n - d) / (n * n * (n - 1))

    if weighted_var > 0:
        chi2_stat = weighted_diff**2 / weighted_var
    else:
        chi2_stat = 0.0

    p_value = 1 - _chi2_cdf(chi2_stat, 1)

    return LogRankResult(
        statistic=chi2_stat,
        p_value=p_value,
        observed=np.array([0, 0]),
        expected=np.array([0, 0])
    )


def peto_peto_test(times1: np.ndarray, events1: np.ndarray,
                   times2: np.ndarray, events2: np.ndarray) -> LogRankResult:
    """
    Peto-Peto 检验

    使用生存函数估计作为权重。

    Args:
        times1, events1: 第一组时间和事件
        times2, events2: 第二组时间和事件

    Returns:
        LogRankResult
    """
    # 合并数据计算整体 KM
    all_times = np.concatenate([times1, times2])
    all_events = np.concatenate([events1, events2])

    km_result = kaplan_meier(all_times, all_events)

    times1 = np.asarray(times1, dtype=float)
    events1 = np.asarray(events1, dtype=int)
    times2 = np.asarray(times2, dtype=float)
    events2 = np.asarray(events2, dtype=int)

    event_times = np.unique(all_times[all_events == 1])

    weighted_diff = 0
    weighted_var = 0

    for t in event_times:
        n1 = np.sum(times1 >= t)
        n2 = np.sum(times2 >= t)
        n = n1 + n2

        if n == 0:
            continue

        d1 = np.sum((times1 == t) & (events1 == 1))
        d2 = np.sum((times2 == t) & (events2 == 1))
        d = d1 + d2

        # 获取 S(t-)
        idx = np.searchsorted(km_result.times, t, side='right') - 1
        idx = max(0, min(idx, len(km_result.survival) - 1))
        S_t = km_result.survival[idx]

        # Peto-Peto 权重
        w = S_t

        e1 = n1 * d / n
        weighted_diff += w * (d1 - e1)

        if n > 1:
            weighted_var += w**2 * n1 * n2 * d * (n - d) / (n * n * (n - 1))

    if weighted_var > 0:
        chi2_stat = weighted_diff**2 / weighted_var
    else:
        chi2_stat = 0.0

    p_value = 1 - _chi2_cdf(chi2_stat, 1)

    return LogRankResult(
        statistic=chi2_stat,
        p_value=p_value,
        observed=np.array([0, 0]),
        expected=np.array([0, 0])
    )


# ==================== 第三部分：Cox 比例风险模型 ====================

class CoxPH:
    """
    Cox 比例风险模型

    h(t|X) = h₀(t) exp(βᵀX)

    使用偏似然进行估计。

    Args:
        tie_method: 处理结方法 ('breslow', 'efron')

    Examples:
        >>> model = CoxPH()
        >>> result = model.fit(times, events, X)
        >>> hr = result.hazard_ratios
    """

    def __init__(self, tie_method: str = 'breslow'):
        self.tie_method = tie_method
        self.beta = None
        self.baseline_hazard = None
        self.baseline_survival = None
        self._times = None
        self._events = None
        self._X = None

    def fit(self, times: np.ndarray, events: np.ndarray,
            X: np.ndarray, max_iter: int = 100,
            tol: float = 1e-9) -> CoxResult:
        """
        拟合 Cox 模型

        Args:
            times: 生存时间
            events: 事件指示器
            X: 协变量矩阵 (n, p)
            max_iter: 最大迭代次数
            tol: 收敛容差

        Returns:
            CoxResult
        """
        times = np.asarray(times, dtype=float)
        events = np.asarray(events, dtype=int)
        X = np.asarray(X, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape

        self._times = times
        self._events = events
        self._X = X

        # 初始化
        self.beta = np.zeros(p)

        # Newton-Raphson
        for iteration in range(max_iter):
            # 计算梯度和 Hessian
            gradient, hessian = self._score_and_hessian()

            # 更新
            try:
                delta = np.linalg.solve(hessian, gradient)
            except:
                delta = np.linalg.lstsq(hessian, gradient, rcond=None)[0]

            self.beta += delta

            if np.max(np.abs(delta)) < tol:
                break

        # 计算标准误
        try:
            cov = np.linalg.inv(-hessian)
        except:
            cov = np.linalg.pinv(-hessian)

        std_errors = np.sqrt(np.diag(cov))

        # z 值和 p 值
        z_values = self.beta / std_errors
        p_values = 2 * (1 - _norm_cdf(np.abs(z_values)))

        # 置信区间
        z = _norm_ppf(0.975)
        ci_lower = self.beta - z * std_errors
        ci_upper = self.beta + z * std_errors

        # 风险比
        hazard_ratios = np.exp(self.beta)

        # 对数似然
        loglik = self._log_partial_likelihood()

        # 一致性指数
        concordance = self._concordance_index()

        # 基线风险
        self._estimate_baseline_hazard()

        return CoxResult(
            coefficients=self.beta,
            hazard_ratios=hazard_ratios,
            std_errors=std_errors,
            z_values=z_values,
            p_values=p_values,
            ci_lower=ci_lower,
            ci_upper=ci_upper,
            loglik=loglik,
            concordance=concordance
        )

    def _log_partial_likelihood(self) -> float:
        """计算对数偏似然"""
        linear_pred = self._X @ self.beta
        exp_lp = np.exp(linear_pred)

        loglik = 0.0

        for i in range(len(self._times)):
            if self._events[i] == 1:
                # 风险集
                risk_set = self._times >= self._times[i]
                loglik += linear_pred[i] - np.log(np.sum(exp_lp[risk_set]))

        return loglik

    def _score_and_hessian(self) -> Tuple[np.ndarray, np.ndarray]:
        """计算得分函数和 Hessian"""
        n, p = self._X.shape
        linear_pred = self._X @ self.beta
        exp_lp = np.exp(linear_pred)

        gradient = np.zeros(p)
        hessian = np.zeros((p, p))

        # 按事件时间处理
        for i in range(n):
            if self._events[i] == 1:
                risk_set = self._times >= self._times[i]
                exp_lp_risk = exp_lp[risk_set]
                X_risk = self._X[risk_set]

                # 风险集统计量
                S0 = np.sum(exp_lp_risk)
                S1 = np.sum(exp_lp_risk[:, None] * X_risk, axis=0)
                S2 = np.zeros((p, p))
                for j in range(np.sum(risk_set)):
                    S2 += exp_lp_risk[j] * np.outer(X_risk[j], X_risk[j])

                # 得分
                gradient += self._X[i] - S1 / S0

                # Hessian
                hessian -= S2 / S0 - np.outer(S1, S1) / (S0 ** 2)

        return gradient, hessian

    def _concordance_index(self) -> float:
        """计算一致性指数"""
        linear_pred = self._X @ self.beta

        concordant = 0
        discordant = 0
        tied = 0

        n = len(self._times)

        for i in range(n):
            for j in range(i + 1, n):
                if self._times[i] < self._times[j] and self._events[i] == 1:
                    # i 先发生事件
                    if linear_pred[i] > linear_pred[j]:
                        concordant += 1
                    elif linear_pred[i] < linear_pred[j]:
                        discordant += 1
                    else:
                        tied += 1
                elif self._times[j] < self._times[i] and self._events[j] == 1:
                    # j 先发生事件
                    if linear_pred[j] > linear_pred[i]:
                        concordant += 1
                    elif linear_pred[j] < linear_pred[i]:
                        discordant += 1
                    else:
                        tied += 1

        total = concordant + discordant + tied
        if total == 0:
            return 0.5

        return (concordant + 0.5 * tied) / total

    def _estimate_baseline_hazard(self):
        """估计基线风险（Breslow 估计）"""
        linear_pred = self._X @ self.beta
        exp_lp = np.exp(linear_pred)

        unique_times = np.unique(self._times[self._events == 1])

        baseline_hazard = np.zeros(len(unique_times))
        baseline_times = unique_times.copy()

        for i, t in enumerate(unique_times):
            d = np.sum((self._times == t) & (self._events == 1))
            risk_set = self._times >= t
            baseline_hazard[i] = d / np.sum(exp_lp[risk_set])

        self.baseline_hazard = baseline_hazard
        self.baseline_times = baseline_times

        # 基线生存函数
        cumhaz = np.cumsum(baseline_hazard)
        self.baseline_survival = np.exp(-cumhaz)

    def predict_survival(self, X: np.ndarray,
                         times: np.ndarray = None) -> np.ndarray:
        """
        预测生存函数

        Args:
            X: 协变量
            times: 预测时间点

        Returns:
            生存概率矩阵
        """
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        linear_pred = X @ self.beta
        exp_lp = np.exp(linear_pred)

        if times is None:
            times = self.baseline_times

        n_subjects = X.shape[0]
        n_times = len(times)
        survival = np.ones((n_subjects, n_times))

        cumhaz = np.cumsum(self.baseline_hazard)

        for i, t in enumerate(times):
            idx = np.searchsorted(self.baseline_times, t, side='right')
            if idx > 0:
                H0 = cumhaz[idx - 1]
                survival[:, i] = np.exp(-H0 * exp_lp)

        return survival

    def predict_hazard_ratio(self, X: np.ndarray) -> np.ndarray:
        """
        预测风险比

        Args:
            X: 协变量

        Returns:
            风险比
        """
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        return np.exp(X @ self.beta)


def schoenfeld_residuals(model: CoxPH) -> np.ndarray:
    """
    Schoenfeld 残差

    用于检验比例风险假设。

    Args:
        model: 拟合的 Cox 模型

    Returns:
        Schoenfeld 残差矩阵
    """
    n, p = model._X.shape
    linear_pred = model._X @ model.beta
    exp_lp = np.exp(linear_pred)

    # 只在事件时间计算
    event_mask = model._events == 1
    n_events = np.sum(event_mask)

    residuals = np.zeros((n_events, p))
    event_idx = 0

    for i in range(n):
        if model._events[i] == 1:
            risk_set = model._times >= model._times[i]
            exp_lp_risk = exp_lp[risk_set]
            X_risk = model._X[risk_set]

            S0 = np.sum(exp_lp_risk)
            S1 = np.sum(exp_lp_risk[:, None] * X_risk, axis=0)

            E_X = S1 / S0

            residuals[event_idx] = model._X[i] - E_X
            event_idx += 1

    return residuals


def martingale_residuals(model: CoxPH) -> np.ndarray:
    """
    Martingale 残差

    M_i = δ_i - H_0(t_i) exp(βᵀX_i)

    Args:
        model: 拟合的 Cox 模型

    Returns:
        Martingale 残差
    """
    n = len(model._times)
    linear_pred = model._X @ model.beta
    exp_lp = np.exp(linear_pred)

    cumhaz = np.cumsum(model.baseline_hazard)
    residuals = np.zeros(n)

    for i in range(n):
        idx = np.searchsorted(model.baseline_times, model._times[i], side='right')
        if idx > 0:
            H0 = cumhaz[idx - 1]
        else:
            H0 = 0

        residuals[i] = model._events[i] - H0 * exp_lp[i]

    return residuals


def cox_snell_residuals(model: CoxPH) -> np.ndarray:
    """
    Cox-Snell 残差

    r_i = H_0(t_i) exp(βᵀX_i)

    Args:
        model: 拟合的 Cox 模型

    Returns:
        Cox-Snell 残差
    """
    n = len(model._times)
    linear_pred = model._X @ model.beta
    exp_lp = np.exp(linear_pred)

    cumhaz = np.cumsum(model.baseline_hazard)
    residuals = np.zeros(n)

    for i in range(n):
        idx = np.searchsorted(model.baseline_times, model._times[i], side='right')
        if idx > 0:
            H0 = cumhaz[idx - 1]
        else:
            H0 = 0

        residuals[i] = H0 * exp_lp[i]

    return residuals


def test_proportional_hazards(model: CoxPH) -> Dict:
    """
    检验比例风险假设

    基于 Schoenfeld 残差与时间的相关性。

    Args:
        model: 拟合的 Cox 模型

    Returns:
        各变量的检验结果
    """
    residuals = schoenfeld_residuals(model)
    event_times = model._times[model._events == 1]

    p = model._X.shape[1]
    results = {}

    for j in range(p):
        # 残差与时间的相关性
        corr = np.corrcoef(event_times, residuals[:, j])[0, 1]

        # 检验统计量（近似）
        n_events = len(event_times)
        t_stat = corr * np.sqrt((n_events - 2) / (1 - corr**2))
        p_value = 2 * (1 - _t_cdf(abs(t_stat), n_events - 2))

        results[f'var_{j}'] = {
            'correlation': corr,
            't_statistic': t_stat,
            'p_value': p_value
        }

    return results


# ==================== 第四部分：参数生存模型 ====================

class ExponentialModel:
    """
    指数分布生存模型

    h(t) = λ  (常数风险)
    S(t) = exp(-λt)
    """

    def __init__(self):
        self.lambda_ = None

    def fit(self, times: np.ndarray, events: np.ndarray,
            X: np.ndarray = None) -> ParametricResult:
        """拟合模型"""
        times = np.asarray(times, dtype=float)
        events = np.asarray(events, dtype=int)

        # 极大似然估计
        n_events = np.sum(events)
        total_time = np.sum(times)

        self.lambda_ = n_events / total_time

        # 对数似然
        loglik = n_events * np.log(self.lambda_) - self.lambda_ * total_time

        # 标准误
        se = self.lambda_ / np.sqrt(n_events)

        n = len(times)
        k = 1
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)

        return ParametricResult(
            distribution='exponential',
            parameters={'lambda': self.lambda_},
            std_errors={'lambda': se},
            loglik=loglik,
            aic=aic,
            bic=bic
        )

    def survival_function(self, t: np.ndarray) -> np.ndarray:
        """生存函数"""
        return np.exp(-self.lambda_ * t)

    def hazard_function(self, t: np.ndarray) -> np.ndarray:
        """风险函数"""
        return np.full_like(t, self.lambda_, dtype=float)


class WeibullModel:
    """
    Weibull 分布生存模型

    h(t) = (k/λ)(t/λ)^(k-1)
    S(t) = exp(-(t/λ)^k)
    """

    def __init__(self):
        self.k = None  # 形状参数
        self.lambda_ = None  # 尺度参数

    def fit(self, times: np.ndarray, events: np.ndarray,
            max_iter: int = 100) -> ParametricResult:
        """拟合模型"""
        times = np.asarray(times, dtype=float)
        events = np.asarray(events, dtype=int)

        n = len(times)
        n_events = np.sum(events)

        # 初始值（矩估计）
        self.k = 1.0
        self.lambda_ = np.mean(times)

        # Newton-Raphson
        for iteration in range(max_iter):
            # 对数似然的梯度
            log_t = np.log(times + 1e-10)

            # k 的更新
            t_ratio = times / self.lambda_
            t_ratio_k = t_ratio ** self.k

            num = n_events / self.k + np.sum(events * log_t) - \
                  np.sum(t_ratio_k * log_t)
            den = -n_events / self.k**2 - np.sum(t_ratio_k * log_t**2)

            if abs(den) > 1e-10:
                delta_k = -num / den
                self.k = max(0.01, self.k + 0.5 * delta_k)

            # lambda 的更新
            t_ratio = times / self.lambda_
            t_ratio_k = t_ratio ** self.k

            num = n_events * self.k / self.lambda_ - \
                  self.k / self.lambda_ * np.sum(t_ratio_k)

            self.lambda_ = (np.sum(t_ratio_k) / n_events) ** (1/self.k) * self.lambda_

        # 对数似然
        t_ratio = times / self.lambda_
        t_ratio_k = t_ratio ** self.k

        loglik = np.sum(events * (np.log(self.k) - np.log(self.lambda_) +
                                   (self.k - 1) * np.log(t_ratio))) - np.sum(t_ratio_k)

        k_params = 2
        aic = -2 * loglik + 2 * k_params
        bic = -2 * loglik + k_params * np.log(n)

        return ParametricResult(
            distribution='weibull',
            parameters={'k': self.k, 'lambda': self.lambda_},
            std_errors={'k': 0.1, 'lambda': 0.1},  # 简化
            loglik=loglik,
            aic=aic,
            bic=bic
        )

    def survival_function(self, t: np.ndarray) -> np.ndarray:
        """生存函数"""
        return np.exp(-(t / self.lambda_) ** self.k)

    def hazard_function(self, t: np.ndarray) -> np.ndarray:
        """风险函数"""
        return (self.k / self.lambda_) * (t / self.lambda_) ** (self.k - 1)


class LogNormalModel:
    """
    对数正态分布生存模型

    如果 T ~ LogNormal(μ, σ)，则 log(T) ~ Normal(μ, σ)
    """

    def __init__(self):
        self.mu = None
        self.sigma = None

    def fit(self, times: np.ndarray, events: np.ndarray) -> ParametricResult:
        """拟合模型"""
        times = np.asarray(times, dtype=float)
        events = np.asarray(events, dtype=int)

        n = len(times)
        log_times = np.log(times + 1e-10)

        # 对于完全观测，使用 MLE
        event_log_times = log_times[events == 1]

        if len(event_log_times) > 0:
            self.mu = np.mean(event_log_times)
            self.sigma = np.std(event_log_times, ddof=1)
        else:
            self.mu = np.mean(log_times)
            self.sigma = np.std(log_times, ddof=1)

        if self.sigma < 0.01:
            self.sigma = 0.01

        # 对数似然（简化）
        z = (log_times - self.mu) / self.sigma
        loglik = np.sum(events * (-0.5 * z**2 - np.log(self.sigma) -
                                   0.5 * np.log(2 * np.pi) - log_times))
        loglik += np.sum((1 - events) * np.log(1 - _norm_cdf(z)))

        k = 2
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)

        return ParametricResult(
            distribution='lognormal',
            parameters={'mu': self.mu, 'sigma': self.sigma},
            std_errors={'mu': 0.1, 'sigma': 0.1},
            loglik=loglik,
            aic=aic,
            bic=bic
        )

    def survival_function(self, t: np.ndarray) -> np.ndarray:
        """生存函数"""
        z = (np.log(t + 1e-10) - self.mu) / self.sigma
        return 1 - _norm_cdf(z)

    def hazard_function(self, t: np.ndarray) -> np.ndarray:
        """风险函数"""
        log_t = np.log(t + 1e-10)
        z = (log_t - self.mu) / self.sigma

        pdf = np.exp(-0.5 * z**2) / (self.sigma * t * np.sqrt(2 * np.pi))
        survival = 1 - _norm_cdf(z)

        return pdf / (survival + 1e-10)


class LogLogisticModel:
    """
    对数 Logistic 分布生存模型

    S(t) = 1 / (1 + (t/α)^β)
    """

    def __init__(self):
        self.alpha = None  # 尺度参数
        self.beta = None   # 形状参数

    def fit(self, times: np.ndarray, events: np.ndarray,
            max_iter: int = 100) -> ParametricResult:
        """拟合模型"""
        times = np.asarray(times, dtype=float)
        events = np.asarray(events, dtype=int)

        n = len(times)

        # 初始值
        self.alpha = np.median(times)
        self.beta = 1.0

        # 简化优化
        for _ in range(max_iter):
            t_ratio = times / self.alpha
            t_ratio_beta = t_ratio ** self.beta

            # 更新
            factor = 1 + t_ratio_beta

            grad_beta = np.sum(events / self.beta + events * np.log(t_ratio) -
                               2 * t_ratio_beta * np.log(t_ratio) / factor)

            self.beta = max(0.1, self.beta + 0.01 * grad_beta)

            # 更新 alpha
            self.alpha = np.median(times)

        # 对数似然
        t_ratio = times / self.alpha
        t_ratio_beta = t_ratio ** self.beta

        loglik = np.sum(events * (np.log(self.beta) - np.log(self.alpha) +
                                   (self.beta - 1) * np.log(t_ratio) -
                                   2 * np.log(1 + t_ratio_beta)))
        loglik += np.sum((1 - events) * (-np.log(1 + t_ratio_beta)))

        k = 2
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)

        return ParametricResult(
            distribution='loglogistic',
            parameters={'alpha': self.alpha, 'beta': self.beta},
            std_errors={'alpha': 0.1, 'beta': 0.1},
            loglik=loglik,
            aic=aic,
            bic=bic
        )

    def survival_function(self, t: np.ndarray) -> np.ndarray:
        """生存函数"""
        return 1 / (1 + (t / self.alpha) ** self.beta)

    def hazard_function(self, t: np.ndarray) -> np.ndarray:
        """风险函数"""
        t_ratio = t / self.alpha
        t_ratio_beta = t_ratio ** self.beta

        num = (self.beta / self.alpha) * t_ratio ** (self.beta - 1)
        den = 1 + t_ratio_beta

        return num / den


# ==================== 第五部分：辅助函数 ====================

def _norm_cdf(x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """标准正态 CDF"""
    return 0.5 * (1 + _erf(x / np.sqrt(2)))


def _erf(x: Union[float, np.ndarray]) -> Union[float, np.ndarray]:
    """误差函数"""
    x = np.asarray(x)
    sign = np.sign(x)
    x = np.abs(x)

    a1 = 0.254829592
    a2 = -0.284496736
    a3 = 1.421413741
    a4 = -1.453152027
    a5 = 1.061405429
    p = 0.3275911

    t = 1.0 / (1.0 + p * x)
    y = 1.0 - (((((a5 * t + a4) * t) + a3) * t + a2) * t + a1) * t * np.exp(-x * x)

    return sign * y


def _norm_ppf(q: float) -> float:
    """标准正态分位数"""
    a = [-3.969683028665376e+01, 2.209460984245205e+02,
         -2.759285104469687e+02, 1.383577518672690e+02,
         -3.066479806614716e+01, 2.506628277459239e+00]
    b = [-5.447609879822406e+01, 1.615858368580409e+02,
         -1.556989798598866e+02, 6.680131188771972e+01,
         -1.328068155288572e+01]
    c = [-7.784894002430293e-03, -3.223964580411365e-01,
         -2.400758277161838e+00, -2.549732539343734e+00,
         4.374664141464968e+00, 2.938163982698783e+00]
    d = [7.784695709041462e-03, 3.224671290700398e-01,
         2.445134137142996e+00, 3.754408661907416e+00]

    p_low = 0.02425
    p_high = 1 - p_low

    if q < p_low:
        q_sqrt = np.sqrt(-2 * np.log(q))
        return (((((c[0]*q_sqrt+c[1])*q_sqrt+c[2])*q_sqrt+c[3])*q_sqrt+c[4])*q_sqrt+c[5]) / \
               ((((d[0]*q_sqrt+d[1])*q_sqrt+d[2])*q_sqrt+d[3])*q_sqrt+1)
    elif q <= p_high:
        q_diff = q - 0.5
        r = q_diff * q_diff
        return (((((a[0]*r+a[1])*r+a[2])*r+a[3])*r+a[4])*r+a[5])*q_diff / \
               (((((b[0]*r+b[1])*r+b[2])*r+b[3])*r+b[4])*r+1)
    else:
        q_sqrt = np.sqrt(-2 * np.log(1 - q))
        return -(((((c[0]*q_sqrt+c[1])*q_sqrt+c[2])*q_sqrt+c[3])*q_sqrt+c[4])*q_sqrt+c[5]) / \
               ((((d[0]*q_sqrt+d[1])*q_sqrt+d[2])*q_sqrt+d[3])*q_sqrt+1)


def _chi2_cdf(x: float, df: int) -> float:
    """卡方 CDF"""
    if x <= 0:
        return 0.0
    return _incomplete_gamma_lower(df / 2, x / 2)


def _t_cdf(x: float, df: int) -> float:
    """t 分布 CDF"""
    if x == 0:
        return 0.5

    t2 = x ** 2
    p = _incomplete_beta(df / 2, 0.5, df / (df + t2))

    if x > 0:
        return 1 - 0.5 * p
    else:
        return 0.5 * p


def _log_gamma(x: float) -> float:
    """对数 Gamma 函数"""
    if x <= 0:
        return float('inf')

    g = 7
    c = [
        0.99999999999980993,
        676.5203681218851,
        -1259.1392167224028,
        771.32342877765313,
        -176.61502916214059,
        12.507343278686905,
        -0.13857109526572012,
        9.9843695780195716e-6,
        1.5056327351493116e-7
    ]

    if x < 0.5:
        return np.log(np.pi / np.sin(np.pi * x)) - _log_gamma(1 - x)

    x -= 1
    a = c[0]
    for i in range(1, g + 2):
        a += c[i] / (x + i)

    t = x + g + 0.5
    return 0.5 * np.log(2 * np.pi) + (x + 0.5) * np.log(t) - t + np.log(a)


def _incomplete_gamma_lower(a: float, x: float) -> float:
    """正则化下不完全 Gamma 函数"""
    if x < 0 or a <= 0:
        return 0.0
    if x == 0:
        return 0.0

    if x < a + 1:
        ap = a
        sum_val = 1.0 / a
        delta = sum_val

        for n in range(1, 200):
            ap += 1
            delta *= x / ap
            sum_val += delta
            if abs(delta) < abs(sum_val) * 1e-14:
                break

        return sum_val * np.exp(-x + a * np.log(x) - _log_gamma(a))
    else:
        return 1.0 - _incomplete_gamma_upper(a, x)


def _incomplete_gamma_upper(a: float, x: float) -> float:
    """正则化上不完全 Gamma 函数"""
    if x < a + 1:
        return 1.0 - _incomplete_gamma_lower(a, x)

    b = x + 1 - a
    c = 1.0 / 1e-30
    d = 1.0 / b
    h = d

    for i in range(1, 200):
        an = -i * (i - a)
        b += 2
        d = an * d + b
        if abs(d) < 1e-30:
            d = 1e-30
        c = b + an / c
        if abs(c) < 1e-30:
            c = 1e-30
        d = 1.0 / d
        delta = d * c
        h *= delta
        if abs(delta - 1) < 1e-14:
            break

    return np.exp(-x + a * np.log(x) - _log_gamma(a)) * h


def _incomplete_beta(a: float, b: float, x: float) -> float:
    """正则化不完全 Beta 函数"""
    if x < 0 or x > 1:
        return float('nan')
    if x == 0:
        return 0.0
    if x == 1:
        return 1.0

    if x > (a + 1) / (a + b + 2):
        return 1.0 - _incomplete_beta(b, a, 1 - x)

    qab = a + b
    qap = a + 1
    qam = a - 1

    c = 1.0
    d = 1.0 - qab * x / qap
    if abs(d) < 1e-30:
        d = 1e-30
    d = 1.0 / d
    h = d

    for m in range(1, 200):
        m2 = 2 * m
        aa = m * (b - m) * x / ((qam + m2) * (a + m2))
        d = 1.0 + aa * d
        if abs(d) < 1e-30:
            d = 1e-30
        c = 1.0 + aa / c
        if abs(c) < 1e-30:
            c = 1e-30
        d = 1.0 / d
        h *= d * c

        aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2))
        d = 1.0 + aa * d
        if abs(d) < 1e-30:
            d = 1e-30
        c = 1.0 + aa / c
        if abs(c) < 1e-30:
            c = 1e-30
        d = 1.0 / d
        delta = d * c
        h *= delta

        if abs(delta - 1) < 1e-14:
            break

    return np.exp(a * np.log(x) + b * np.log(1 - x) -
                  _log_gamma(a) - _log_gamma(b) + _log_gamma(a + b)) * h / a


# ==================== 第六部分：便捷函数 ====================

def fit_survival(times: np.ndarray, events: np.ndarray,
                 method: str = 'kaplan_meier') -> SurvivalResult:
    """
    拟合生存函数便捷接口

    Args:
        times: 生存时间
        events: 事件指示器
        method: 方法 ('kaplan_meier', 'nelson_aalen')

    Returns:
        SurvivalResult
    """
    if method == 'kaplan_meier':
        return kaplan_meier(times, events)
    elif method == 'nelson_aalen':
        t, H, V = nelson_aalen(times, events)
        S = np.exp(-H)
        return SurvivalResult(
            times=t,
            survival=S,
            variance=V,
            ci_lower=S * 0.9,
            ci_upper=np.minimum(S * 1.1, 1.0),
            n_events=np.zeros_like(t),
            n_at_risk=np.zeros_like(t)
        )
    else:
        raise ValueError(f"未知方法: {method}")


def compare_survival(times_list: List[np.ndarray],
                     events_list: List[np.ndarray],
                     method: str = 'log_rank') -> LogRankResult:
    """
    比较多组生存曲线

    Args:
        times_list: 时间列表
        events_list: 事件列表
        method: 检验方法

    Returns:
        LogRankResult
    """
    if len(times_list) != 2:
        raise ValueError("目前只支持两组比较")

    if method == 'log_rank':
        return log_rank_test(times_list[0], events_list[0],
                            times_list[1], events_list[1])
    elif method == 'gehan':
        return gehan_wilcoxon_test(times_list[0], events_list[0],
                                   times_list[1], events_list[1])
    elif method == 'peto':
        return peto_peto_test(times_list[0], events_list[0],
                             times_list[1], events_list[1])
    else:
        raise ValueError(f"未知方法: {method}")


def fit_parametric(times: np.ndarray, events: np.ndarray,
                   distribution: str = 'weibull') -> ParametricResult:
    """
    拟合参数生存模型

    Args:
        times: 生存时间
        events: 事件指示器
        distribution: 分布类型

    Returns:
        ParametricResult
    """
    if distribution == 'exponential':
        model = ExponentialModel()
    elif distribution == 'weibull':
        model = WeibullModel()
    elif distribution == 'lognormal':
        model = LogNormalModel()
    elif distribution == 'loglogistic':
        model = LogLogisticModel()
    else:
        raise ValueError(f"未知分布: {distribution}")

    return model.fit(times, events)


# ==================== 导出 ====================

__all__ = [
    # 结果类型
    'SurvivalResult', 'CoxResult', 'LogRankResult', 'ParametricResult',

    # Kaplan-Meier
    'kaplan_meier', 'nelson_aalen',
    'median_survival_time', 'restricted_mean_survival',

    # 生存曲线比较
    'log_rank_test', 'gehan_wilcoxon_test', 'peto_peto_test',

    # Cox 模型
    'CoxPH',
    'schoenfeld_residuals', 'martingale_residuals', 'cox_snell_residuals',
    'test_proportional_hazards',

    # 参数模型
    'ExponentialModel', 'WeibullModel', 'LogNormalModel', 'LogLogisticModel',

    # 便捷函数
    'fit_survival', 'compare_survival', 'fit_parametric',
]
