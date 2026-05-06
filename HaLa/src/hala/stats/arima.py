"""
HaLa 高级时间序列模型

提供 ARIMA/SARIMA 深化实现、指数平滑 (ETS)、向量自回归 (VAR)、
向量误差修正模型 (VECM)、格兰杰因果检验、脉冲响应函数、方差分解等。

所有代码纯 numpy 实现，不依赖外部统计库。

参考：
- Box & Jenkins "Time Series Analysis"
- Hamilton "Time Series Analysis"
- Luetkepohl "New Introduction to Multiple Time Series Analysis"
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Dict, NamedTuple
import math


# ==================== 结果类型 ====================

class ARIMAFitResult(NamedTuple):
    """ARIMA 拟合结果"""
    params: np.ndarray
    ar_params: np.ndarray
    ma_params: np.ndarray
    intercept: float
    sigma2: float
    residuals: np.ndarray
    aic: float
    bic: float
    hqic: float
    loglik: float
    se_params: np.ndarray
    tvalues: np.ndarray
    pvalues: np.ndarray


class SARIMAFitResult(NamedTuple):
    """SARIMA 拟合结果"""
    params: np.ndarray
    ar_params: np.ndarray
    ma_params: np.ndarray
    sar_params: np.ndarray
    sma_params: np.ndarray
    intercept: float
    sigma2: float
    residuals: np.ndarray
    aic: float
    bic: float
    loglik: float


class ETSResult(NamedTuple):
    """指数平滑结果"""
    fitted: np.ndarray
    level: np.ndarray
    trend: np.ndarray
    season: np.ndarray
    residuals: np.ndarray
    alpha: float
    beta: float
    gamma: float
    aic: float
    bic: float
    sse: float


class VARResult(NamedTuple):
    """VAR 拟合结果"""
    coefficients: np.ndarray
    intercept: np.ndarray
    sigma_u: np.ndarray
    residuals: np.ndarray
    aic: float
    bic: float
    hqic: float
    loglik: float


class VECMResult(NamedTuple):
    """VECM 拟合结果"""
    alpha: np.ndarray
    beta: np.ndarray
    gamma: list
    intercept: np.ndarray
    sigma_u: np.ndarray
    residuals: np.ndarray
    rank: int


class GrangerResult(NamedTuple):
    """格兰杰因果检验结果"""
    f_statistic: float
    p_value: float
    df: tuple
    conclusion: str


class IRFResult(NamedTuple):
    """脉冲响应函数结果"""
    irf: np.ndarray
    cumulative_irf: np.ndarray
    orthogonalized_irf: np.ndarray
    steps: int


class FEVDResult(NamedTuple):
    """方差分解结果"""
    decomposition: np.ndarray
    steps: int


class ForecastResult(NamedTuple):
    """预测结果"""
    mean: np.ndarray
    lower: np.ndarray
    upper: np.ndarray
    conf_level: float


# ==================== 辅助函数 ====================

def _norm_ppf(q):
    """标准正态分位数 (Acklam 近似)"""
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


def _log_gamma(x):
    """对数 Gamma 函数 (Lanczos 近似)"""
    g = 7
    coef = [0.99999999999980993, 676.5203681218851, -1259.1392167224028,
            771.32342877765313, -176.61502916214059, 12.507343278686905,
            -0.13857109526572012, 9.9843695780195716e-6, 1.5056327351493116e-7]
    if x < 0.5:
        return np.log(np.pi / np.sin(np.pi * x)) - _log_gamma(1 - x)
    x -= 1
    a = coef[0]
    for i in range(1, g + 2):
        a += coef[i] / (x + i)
    t = x + g + 0.5
    return 0.5 * np.log(2 * np.pi) + (x + 0.5) * np.log(t) - t + np.log(a)


def _f_cdf(x, d1, d2):
    """F 分布 CDF"""
    if x <= 0:
        return 0.0
    z = d1 * x / (d1 * x + d2)
    return _betainc(d1 / 2.0, d2 / 2.0, z)


def _betainc(a, b, x):
    """正则化不完全 Beta 函数"""
    if x <= 0:
        return 0.0
    if x >= 1:
        return 1.0
    lbeta = _log_gamma(a) + _log_gamma(b) - _log_gamma(a + b)
    front = np.exp(np.log(x) * a + np.log(1 - x) * b - lbeta)
    if x < (a + 1) / (a + b + 2):
        return front * _betacf(a, b, x) / a
    else:
        return 1.0 - front * _betacf(b, a, 1 - x) / b


def _betacf(a, b, x, max_iter=200, eps=1e-12):
    """Beta 连分数"""
    qab = a + b
    qap = a + 1.0
    qam = a - 1.0
    c = 1.0
    d = 1.0 - qab * x / qap
    if abs(d) < 1e-30:
        d = 1e-30
    d = 1.0 / d
    h = d
    for m in range(1, max_iter + 1):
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
        if abs(delta - 1.0) < eps:
            break
    return h


def _t_pvalue_two(t_stat, df):
    """t 分布双侧 p 值"""
    x = df / (df + t_stat ** 2)
    return _betainc(df / 2.0, 0.5, x)


def _difference(y, d=1, s=1):
    """
    差分运算

    参数
    ----
    y : array_like
        时间序列
    d : int
        差分阶数
    s : int
        季节周期 (s=1 为普通差分)

    返回
    ----
    result : ndarray
        差分后的序列
    """
    result = np.asarray(y, dtype=float).copy()
    for _ in range(d):
        result = result[s:] - result[:-s]
    return result


def _integrate(diff_y, y_init, d=1, s=1):
    """
    差分逆运算（累积求和）

    参数
    ----
    diff_y : ndarray
        差分后的序列
    y_init : ndarray
        初始值
    d : int
        差分阶数
    s : int
        季节周期
    """
    result = diff_y.copy()
    for i in range(d):
        new_result = np.zeros(len(result) + s)
        new_result[:s] = y_init[-(d - i) * s:-(d - i - 1) * s] if i < d - 1 else y_init[-s:]
        for t in range(s, len(new_result)):
            new_result[t] = result[t - s] + new_result[t - s]
        result = new_result
    return result


def _acf(y, nlags=40):
    """自相关函数 (FFT 加速)"""
    y = np.asarray(y, dtype=float)
    n = len(y)
    y = y - np.mean(y)
    nlags = min(nlags, n - 1)
    nfft = 2 ** int(np.ceil(np.log2(2 * n - 1)))
    fy = np.fft.fft(y, nfft)
    acov = np.fft.ifft(fy * np.conj(fy))[:n].real
    return acov[:nlags + 1] / acov[0]


def _yule_walker(acf_vals, p):
    """Yule-Walker 方程求解 AR 参数"""
    R = np.zeros((p, p))
    for i in range(p):
        for j in range(p):
            R[i, j] = acf_vals[abs(i - j)]
    r = acf_vals[1:p + 1]
    try:
        return np.linalg.solve(R, r)
    except np.linalg.LinAlgError:
        return np.zeros(p)


# ==================== ETS 指数平滑模型 ====================

class ETS:
    """
    指数平滑状态空间模型 (Error-Trend-Seasonal)

    支持加法/乘法误差、趋势、季节成分的组合。

    参数
    ----
    error : str
        误差类型 ('add', 'mul')
    trend : str or None
        趋势类型 ('add', 'mul', None)
    seasonal : str or None
        季节类型 ('add', 'mul', None)
    period : int
        季节周期
    damped : bool
        是否使用阻尼趋势

    示例
    ----
    >>> model = ETS(error='add', trend='add', seasonal='add', period=12)
    >>> result = model.fit(y)
    >>> forecast = model.forecast(steps=12)
    """

    def __init__(self, error='add', trend='add', seasonal=None,
                 period=1, damped=False):
        self.error = error
        self.trend = trend
        self.seasonal = seasonal
        self.period = period
        self.damped = damped

        self.alpha = 0.1
        self.beta = 0.01
        self.gamma = 0.01
        self.phi = 0.98

        self._level = None
        self._trend = None
        self._season = None
        self._fitted = None
        self._y = None
        self._is_fitted = False

    def fit(self, y, optimize=True) -> ETSResult:
        """
        拟合 ETS 模型

        参数
        ----
        y : array_like
            时间序列
        optimize : bool
            是否优化平滑参数

        返回
        ----
        ETSResult
        """
        y = np.asarray(y, dtype=float)
        self._y = y
        n = len(y)
        m = self.period

        if optimize:
            self._optimize_params(y)

        # 初始化
        level = np.zeros(n + 1)
        trend_arr = np.zeros(n + 1)
        season = np.zeros(n + m)
        fitted = np.zeros(n)
        residuals = np.zeros(n)

        # 初始水平和趋势
        if m > 1 and self.seasonal is not None:
            level[0] = np.mean(y[:m])
            if self.trend is not None:
                if n >= 2 * m:
                    trend_arr[0] = (np.mean(y[m:2*m]) - np.mean(y[:m])) / m
                else:
                    trend_arr[0] = (y[min(m, n-1)] - y[0]) / max(m, 1)
            # 初始季节因子
            for j in range(m):
                if self.seasonal == 'add':
                    season[j] = y[j] - level[0] if j < n else 0.0
                else:
                    season[j] = y[j] / level[0] if (j < n and level[0] != 0) else 1.0
        else:
            level[0] = y[0]
            if self.trend is not None:
                trend_arr[0] = y[1] - y[0] if n > 1 else 0.0

        phi = self.phi if self.damped else 1.0

        for t in range(n):
            # 一步预测
            l_prev = level[t]
            b_prev = trend_arr[t]
            s_prev = season[t] if (self.seasonal is not None and m > 1) else 0.0

            if self.trend == 'mul':
                yhat = l_prev * (b_prev ** phi)
            elif self.trend == 'add':
                yhat = l_prev + phi * b_prev
            else:
                yhat = l_prev

            if self.seasonal == 'add':
                yhat = yhat + s_prev
            elif self.seasonal == 'mul':
                yhat = yhat * s_prev if s_prev != 0 else yhat

            fitted[t] = yhat
            residuals[t] = y[t] - yhat

            # 更新状态
            if self.error == 'add':
                e_t = residuals[t]
            else:
                e_t = residuals[t] / yhat if yhat != 0 else 0.0

            # 更新水平
            if self.seasonal == 'add':
                level[t + 1] = self.alpha * (y[t] - s_prev) + (1 - self.alpha) * (l_prev + phi * b_prev)
            elif self.seasonal == 'mul':
                level[t + 1] = self.alpha * (y[t] / s_prev if s_prev != 0 else y[t]) + \
                               (1 - self.alpha) * (l_prev + phi * b_prev)
            else:
                level[t + 1] = self.alpha * y[t] + (1 - self.alpha) * (l_prev + phi * b_prev if self.trend else l_prev)

            # 更新趋势
            if self.trend == 'add':
                trend_arr[t + 1] = self.beta * (level[t + 1] - l_prev) + (1 - self.beta) * phi * b_prev
            elif self.trend == 'mul':
                if l_prev != 0:
                    trend_arr[t + 1] = self.beta * (level[t + 1] / l_prev) + (1 - self.beta) * (b_prev ** phi)
                else:
                    trend_arr[t + 1] = b_prev

            # 更新季节
            if self.seasonal == 'add' and m > 1:
                season[t + m] = self.gamma * (y[t] - level[t + 1]) + (1 - self.gamma) * s_prev
            elif self.seasonal == 'mul' and m > 1:
                if level[t + 1] != 0:
                    season[t + m] = self.gamma * (y[t] / level[t + 1]) + (1 - self.gamma) * s_prev
                else:
                    season[t + m] = s_prev

        self._level = level
        self._trend = trend_arr
        self._season = season
        self._fitted = fitted
        self._is_fitted = True

        # 信息准则
        sse = np.sum(residuals ** 2)
        sigma2 = sse / n
        k = 2 + (1 if self.trend else 0) + (1 if self.seasonal else 0) + (1 if self.damped else 0)
        loglik = -n / 2 * (np.log(2 * np.pi * sigma2) + 1)
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)

        return ETSResult(
            fitted=fitted,
            level=level[:n],
            trend=trend_arr[:n],
            season=season[:n],
            residuals=residuals,
            alpha=self.alpha,
            beta=self.beta,
            gamma=self.gamma,
            aic=aic,
            bic=bic,
            sse=sse
        )

    def _optimize_params(self, y):
        """网格搜索优化平滑参数"""
        best_sse = float('inf')
        best_params = (self.alpha, self.beta, self.gamma, self.phi)

        alphas = np.arange(0.05, 1.0, 0.1)
        betas = np.arange(0.01, 0.5, 0.1) if self.trend else [0.0]
        gammas = np.arange(0.01, 0.5, 0.1) if self.seasonal else [0.0]
        phis = [0.8, 0.9, 0.95, 0.98] if self.damped else [1.0]

        for a in alphas:
            for b in betas:
                for g in gammas:
                    for p in phis:
                        self.alpha, self.beta, self.gamma, self.phi = a, b, g, p
                        try:
                            result = self.fit(y, optimize=False)
                            if result.sse < best_sse:
                                best_sse = result.sse
                                best_params = (a, b, g, p)
                        except Exception:
                            continue

        self.alpha, self.beta, self.gamma, self.phi = best_params

    def forecast(self, steps=1, conf_level=0.95) -> ForecastResult:
        """
        预测

        参数
        ----
        steps : int
            预测步数
        conf_level : float
            置信水平

        返回
        ----
        ForecastResult
        """
        if not self._is_fitted:
            raise ValueError("模型未拟合，请先调用 fit()")

        n = len(self._y)
        m = self.period
        phi = self.phi if self.damped else 1.0

        l = self._level[n]
        b = self._trend[n]
        forecasts = np.zeros(steps)

        for h in range(steps):
            # 趋势累积
            if self.damped:
                phi_sum = np.sum([phi ** i for i in range(1, h + 2)])
            else:
                phi_sum = h + 1

            if self.trend == 'add':
                yhat = l + phi_sum * b
            elif self.trend == 'mul':
                yhat = l * (b ** phi_sum)
            else:
                yhat = l

            # 季节
            if self.seasonal is not None and m > 1:
                s_idx = n + (h % m)
                if s_idx < len(self._season):
                    s = self._season[s_idx]
                else:
                    s = self._season[n - m + (h % m)]
                if self.seasonal == 'add':
                    yhat += s
                else:
                    yhat *= s

            forecasts[h] = yhat

        # 预测区间
        sigma = np.std(self._y - self._fitted)
        z = _norm_ppf((1 + conf_level) / 2)
        h_arr = np.arange(1, steps + 1)
        se = sigma * np.sqrt(h_arr)
        lower = forecasts - z * se
        upper = forecasts + z * se

        return ForecastResult(mean=forecasts, lower=lower, upper=upper, conf_level=conf_level)


# ==================== VAR 向量自回归 ====================

class VAR:
    """
    向量自回归模型 VAR(p)

    Y_t = c + A_1 Y_{t-1} + ... + A_p Y_{t-p} + u_t

    参数
    ----
    p : int
        滞后阶数

    示例
    ----
    >>> data = np.column_stack([y1, y2])
    >>> model = VAR(p=2)
    >>> result = model.fit(data)
    >>> irf = model.irf(steps=20)
    """

    def __init__(self, p=1):
        self.p = p
        self._coef = None
        self._intercept = None
        self._sigma_u = None
        self._residuals = None
        self._data = None
        self._k = None
        self._is_fitted = False

    def fit(self, data) -> VARResult:
        """
        OLS 拟合 VAR(p)

        参数
        ----
        data : ndarray, shape (T, k)
            多变量时间序列

        返回
        ----
        VARResult
        """
        data = np.asarray(data, dtype=float)
        if data.ndim == 1:
            data = data.reshape(-1, 1)
        T, k = data.shape
        self._data = data
        self._k = k
        p = self.p

        # 构建回归矩阵
        Y = data[p:]
        n = T - p
        X = np.ones((n, 1 + k * p))
        for lag in range(1, p + 1):
            X[:, 1 + (lag - 1) * k: 1 + lag * k] = data[p - lag: T - lag]

        # OLS
        XtX_inv = np.linalg.inv(X.T @ X)
        B = XtX_inv @ X.T @ Y

        self._intercept = B[0]
        self._coef = B[1:].reshape(p, k, k)
        residuals = Y - X @ B
        self._residuals = residuals
        self._sigma_u = residuals.T @ residuals / n

        # 信息准则
        det_sigma = np.linalg.det(self._sigma_u)
        if det_sigma <= 0:
            det_sigma = 1e-10
        loglik = -n * k / 2 * (1 + np.log(2 * np.pi)) - n / 2 * np.log(det_sigma)
        num_params = k * (1 + k * p)
        aic = -2 * loglik / n + 2 * num_params / n
        bic = -2 * loglik / n + num_params * np.log(n) / n
        hqic = -2 * loglik / n + 2 * num_params * np.log(np.log(n)) / n

        self._is_fitted = True

        return VARResult(
            coefficients=self._coef,
            intercept=self._intercept,
            sigma_u=self._sigma_u,
            residuals=residuals,
            aic=aic, bic=bic, hqic=hqic, loglik=loglik
        )

    def forecast(self, steps=1, conf_level=0.95) -> ForecastResult:
        """VAR 预测"""
        if not self._is_fitted:
            raise ValueError("模型未拟合")

        k = self._k
        p = self.p
        data = self._data
        T = len(data)

        forecasts = np.zeros((steps, k))
        history = data[-p:].copy()

        for h in range(steps):
            yhat = self._intercept.copy()
            for lag in range(p):
                idx = len(history) - 1 - lag
                if idx >= 0:
                    yhat += self._coef[lag] @ history[idx]
            forecasts[h] = yhat
            history = np.vstack([history, yhat])

        # 预测区间
        z = _norm_ppf((1 + conf_level) / 2)
        se = np.sqrt(np.diag(self._sigma_u))
        h_arr = np.sqrt(np.arange(1, steps + 1)).reshape(-1, 1)
        lower = forecasts - z * se * h_arr
        upper = forecasts + z * se * h_arr

        return ForecastResult(mean=forecasts, lower=lower, upper=upper, conf_level=conf_level)

    def select_order(self, data, max_p=10, criterion='aic') -> int:
        """
        信息准则选择最优滞后阶数

        参数
        ----
        data : ndarray
            多变量时间序列
        max_p : int
            最大滞后阶数
        criterion : str
            'aic', 'bic', 'hqic'

        返回
        ----
        int : 最优滞后阶数
        """
        best_ic = float('inf')
        best_p = 1
        for pp in range(1, max_p + 1):
            try:
                model = VAR(p=pp)
                result = model.fit(data)
                ic = getattr(result, criterion)
                if ic < best_ic:
                    best_ic = ic
                    best_p = pp
            except Exception:
                continue
        return best_p

    def irf(self, steps=20) -> IRFResult:
        """
        脉冲响应函数

        参数
        ----
        steps : int
            响应步数

        返回
        ----
        IRFResult
        """
        if not self._is_fitted:
            raise ValueError("模型未拟合")

        k = self._k
        p = self.p

        # 计算 MA 表示的系数 Phi_i
        Phi = np.zeros((steps + 1, k, k))
        Phi[0] = np.eye(k)

        for i in range(1, steps + 1):
            for j in range(1, min(i, p) + 1):
                Phi[i] += Phi[i - j] @ self._coef[j - 1]

        # 正交化 (Cholesky)
        P = np.linalg.cholesky(self._sigma_u)
        orth_irf = np.zeros_like(Phi)
        for i in range(steps + 1):
            orth_irf[i] = Phi[i] @ P

        # 累积
        cum_irf = np.cumsum(Phi, axis=0)

        return IRFResult(irf=Phi, cumulative_irf=cum_irf,
                         orthogonalized_irf=orth_irf, steps=steps)

    def fevd(self, steps=20) -> FEVDResult:
        """
        预测误差方差分解

        参数
        ----
        steps : int
            分解步数

        返回
        ----
        FEVDResult
        """
        irf_result = self.irf(steps)
        orth = irf_result.orthogonalized_irf
        k = self._k

        decomp = np.zeros((steps + 1, k, k))
        for h in range(steps + 1):
            mse = np.zeros(k)
            for i in range(h + 1):
                for j in range(k):
                    mse += orth[i, :, j] ** 2
            for j in range(k):
                contrib = np.zeros(k)
                for i in range(h + 1):
                    contrib += orth[i, :, j] ** 2
                decomp[h, :, j] = contrib / np.maximum(mse, 1e-10)

        return FEVDResult(decomposition=decomp, steps=steps)


# ==================== 格兰杰因果检验 ====================

def granger_causality(y, x, max_lag=4, significance=0.05) -> GrangerResult:
    """
    格兰杰因果检验: 检验 x 是否格兰杰因果于 y

    H0: x 的滞后项对 y 没有预测能力
    H1: x 的滞后项对 y 有预测能力

    参数
    ----
    y : array_like
        被解释变量
    x : array_like
        解释变量
    max_lag : int
        最大滞后阶数
    significance : float
        显著性水平

    返回
    ----
    GrangerResult
    """
    y = np.asarray(y, dtype=float)
    x = np.asarray(x, dtype=float)
    n = len(y)

    # 受限模型: y_t = c + sum(a_i * y_{t-i})
    Y = y[max_lag:]
    n_eff = len(Y)
    X_r = np.ones((n_eff, 1 + max_lag))
    for lag in range(1, max_lag + 1):
        X_r[:, lag] = y[max_lag - lag: n - lag]

    beta_r = np.linalg.lstsq(X_r, Y, rcond=None)[0]
    resid_r = Y - X_r @ beta_r
    ssr_r = np.sum(resid_r ** 2)

    # 非受限模型: y_t = c + sum(a_i * y_{t-i}) + sum(b_i * x_{t-i})
    X_u = np.ones((n_eff, 1 + 2 * max_lag))
    for lag in range(1, max_lag + 1):
        X_u[:, lag] = y[max_lag - lag: n - lag]
        X_u[:, max_lag + lag] = x[max_lag - lag: n - lag]

    beta_u = np.linalg.lstsq(X_u, Y, rcond=None)[0]
    resid_u = Y - X_u @ beta_u
    ssr_u = np.sum(resid_u ** 2)

    # F 统计量
    df1 = max_lag
    df2 = n_eff - 2 * max_lag - 1
    if ssr_u == 0 or df2 <= 0:
        f_stat = 0.0
        p_value = 1.0
    else:
        f_stat = ((ssr_r - ssr_u) / df1) / (ssr_u / df2)
        p_value = 1.0 - _f_cdf(f_stat, df1, df2)

    conclusion = "拒绝 H0: x 格兰杰因果于 y" if p_value < significance else "不能拒绝 H0: x 不格兰杰因果于 y"

    return GrangerResult(f_statistic=f_stat, p_value=p_value,
                         df=(df1, df2), conclusion=conclusion)


# ==================== VECM 向量误差修正模型 ====================

class VECM:
    """
    向量误差修正模型

    Delta Y_t = alpha * beta' * Y_{t-1} + sum(Gamma_i * Delta Y_{t-i}) + c + u_t

    参数
    ----
    rank : int
        协整秩
    k_ar_diff : int
        差分 VAR 的滞后阶数

    示例
    ----
    >>> model = VECM(rank=1, k_ar_diff=1)
    >>> result = model.fit(data)
    """

    def __init__(self, rank=1, k_ar_diff=1):
        self.rank = rank
        self.k_ar_diff = k_ar_diff
        self._is_fitted = False

    def fit(self, data) -> VECMResult:
        """
        Johansen 两步法拟合 VECM

        参数
        ----
        data : ndarray, shape (T, k)
            多变量时间序列

        返回
        ----
        VECMResult
        """
        data = np.asarray(data, dtype=float)
        T, k = data.shape
        p = self.k_ar_diff
        r = self.rank

        # 差分
        dY = np.diff(data, axis=0)

        # 构建回归矩阵
        n = T - p - 1
        Y = dY[p:]
        Y_lag = data[p:-1]

        # 差分滞后
        Z = np.ones((n, 1))
        for lag in range(1, p + 1):
            Z = np.hstack([Z, dY[p - lag: T - 1 - lag]])

        # 回归 Y 和 Y_lag 对 Z 的残差
        ZtZ_inv = np.linalg.pinv(Z.T @ Z)
        R0 = Y - Z @ ZtZ_inv @ Z.T @ Y
        R1 = Y_lag - Z @ ZtZ_inv @ Z.T @ Y_lag

        # 求解特征值问题
        S00 = R0.T @ R0 / n
        S01 = R0.T @ R1 / n
        S10 = R1.T @ R0 / n
        S11 = R1.T @ R1 / n

        S11_inv = np.linalg.pinv(S11)
        M = S11_inv @ S10 @ np.linalg.pinv(S00) @ S01

        eigenvalues, eigenvectors = np.linalg.eig(M)
        idx = np.argsort(-eigenvalues.real)
        eigenvalues = eigenvalues.real[idx]
        eigenvectors = eigenvectors.real[:, idx]

        # 协整向量 beta
        beta = eigenvectors[:, :r]

        # 调整载荷 alpha
        alpha = S01 @ beta @ np.linalg.pinv(beta.T @ S11 @ beta)

        # Gamma 矩阵
        gammas = []
        if p > 0:
            # 重新估计带约束的模型
            ECT = Y_lag @ beta
            X_full = np.hstack([np.ones((n, 1)), ECT])
            for lag in range(1, p + 1):
                X_full = np.hstack([X_full, dY[p - lag: T - 1 - lag]])
            B_full = np.linalg.lstsq(X_full, Y, rcond=None)[0]
            for lag in range(p):
                start = 1 + r + lag * k
                gammas.append(B_full[start: start + k].T)

        residuals = R0 - R1 @ beta @ alpha.T
        sigma_u = residuals.T @ residuals / n
        intercept = np.zeros(k)

        self._is_fitted = True

        return VECMResult(
            alpha=alpha, beta=beta, gamma=gammas,
            intercept=intercept, sigma_u=sigma_u,
            residuals=residuals, rank=r
        )


# ==================== ARIMA 完整实现 ====================

class ARIMA:
    """
    ARIMA(p, d, q) 模型

    参数
    ----
    p : int
        AR 阶数
    d : int
        差分阶数
    q : int
        MA 阶数
    include_intercept : bool
        是否包含截距项

    示例
    ----
    >>> model = ARIMA(p=1, d=1, q=1)
    >>> result = model.fit(y)
    >>> forecast = model.forecast(steps=10)
    """

    def __init__(self, p=1, d=0, q=0, include_intercept=True):
        self.p = p
        self.d = d
        self.q = q
        self.include_intercept = include_intercept
        self._y = None
        self._y_diff = None
        self._is_fitted = False
        self._result = None

    def fit(self, y, method='css') -> ARIMAFitResult:
        """
        拟合 ARIMA 模型

        参数
        ----
        y : array_like
            时间序列
        method : str
            'css' (条件最小二乘) 或 'mle' (最大似然)

        返回
        ----
        ARIMAFitResult
        """
        y = np.asarray(y, dtype=float)
        self._y = y

        # 差分
        if self.d > 0:
            y_diff = _difference(y, self.d)
        else:
            y_diff = y.copy()
        self._y_diff = y_diff

        n = len(y_diff)
        p, q = self.p, self.q

        # 初始化 AR 参数 (Yule-Walker)
        ar_init = np.zeros(p)
        if p > 0:
            acf_vals = _acf(y_diff, nlags=max(p, q) + 1)
            ar_init = _yule_walker(acf_vals, p)

        ma_init = np.zeros(q)
        intercept_init = np.mean(y_diff) if self.include_intercept else 0.0

        # CSS 估计
        params = self._css_estimate(y_diff, ar_init, ma_init, intercept_init)

        ar_params = params[:p]
        ma_params = params[p:p + q]
        intercept = params[p + q] if self.include_intercept else 0.0

        # 计算残差
        residuals = self._compute_residuals(y_diff, ar_params, ma_params, intercept)
        sigma2 = np.sum(residuals ** 2) / n

        # 信息准则
        k = p + q + (1 if self.include_intercept else 0) + 1
        loglik = -n / 2 * (np.log(2 * np.pi * sigma2) + 1)
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)
        hqic = -2 * loglik + 2 * k * np.log(np.log(n))

        # 标准误
        se_params = self._compute_se(y_diff, ar_params, ma_params, intercept, sigma2)
        tvalues = params / np.maximum(se_params, 1e-10)
        pvalues = np.array([_t_pvalue_two(t, n - k) for t in tvalues])

        self._is_fitted = True
        self._result = ARIMAFitResult(
            params=params, ar_params=ar_params, ma_params=ma_params,
            intercept=intercept, sigma2=sigma2, residuals=residuals,
            aic=aic, bic=bic, hqic=hqic, loglik=loglik,
            se_params=se_params, tvalues=tvalues, pvalues=pvalues
        )
        return self._result

    def _css_estimate(self, y, ar_init, ma_init, intercept_init,
                      max_iter=100, tol=1e-6):
        """条件最小二乘估计"""
        p, q = self.p, self.q
        n_params = p + q + (1 if self.include_intercept else 0)
        params = np.concatenate([ar_init, ma_init,
                                 [intercept_init] if self.include_intercept else []])

        step_size = 1e-4
        for iteration in range(max_iter):
            residuals = self._compute_residuals(
                y, params[:p], params[p:p+q],
                params[p+q] if self.include_intercept else 0.0
            )
            current_sse = np.sum(residuals ** 2)

            # 数值梯度
            grad = np.zeros(n_params)
            for i in range(n_params):
                params_plus = params.copy()
                params_plus[i] += step_size
                r_plus = self._compute_residuals(
                    y, params_plus[:p], params_plus[p:p+q],
                    params_plus[p+q] if self.include_intercept else 0.0
                )
                grad[i] = (np.sum(r_plus ** 2) - current_sse) / step_size

            # 梯度下降
            lr = 1e-5
            new_params = params - lr * grad

            # 检查收敛
            if np.max(np.abs(new_params - params)) < tol:
                break
            params = new_params

        return params

    def _compute_residuals(self, y, ar_params, ma_params, intercept):
        """计算残差"""
        n = len(y)
        p, q = self.p, self.q
        residuals = np.zeros(n)

        for t in range(n):
            yhat = intercept
            for i in range(p):
                if t - i - 1 >= 0:
                    yhat += ar_params[i] * y[t - i - 1]
            for j in range(q):
                if t - j - 1 >= 0:
                    yhat += ma_params[j] * residuals[t - j - 1]
            residuals[t] = y[t] - yhat

        return residuals

    def _compute_se(self, y, ar_params, ma_params, intercept, sigma2):
        """计算参数标准误 (数值 Hessian)"""
        p, q = self.p, self.q
        params = np.concatenate([ar_params, ma_params,
                                 [intercept] if self.include_intercept else []])
        n_params = len(params)
        h = 1e-4
        hessian = np.zeros((n_params, n_params))

        def neg_loglik(par):
            r = self._compute_residuals(
                y, par[:p], par[p:p+q],
                par[p+q] if self.include_intercept else 0.0
            )
            return np.sum(r ** 2)

        f0 = neg_loglik(params)
        for i in range(n_params):
            for j in range(i, n_params):
                p_pp = params.copy()
                p_pp[i] += h
                p_pp[j] += h
                p_pm = params.copy()
                p_pm[i] += h
                p_pm[j] -= h
                p_mp = params.copy()
                p_mp[i] -= h
                p_mp[j] += h
                p_mm = params.copy()
                p_mm[i] -= h
                p_mm[j] -= h
                hessian[i, j] = (neg_loglik(p_pp) - neg_loglik(p_pm) -
                                 neg_loglik(p_mp) + neg_loglik(p_mm)) / (4 * h * h)
                hessian[j, i] = hessian[i, j]

        try:
            cov = sigma2 * np.linalg.inv(hessian)
            se = np.sqrt(np.abs(np.diag(cov)))
        except np.linalg.LinAlgError:
            se = np.full(n_params, np.nan)

        return se

    def forecast(self, steps=1, conf_level=0.95) -> ForecastResult:
        """
        ARIMA 预测

        参数
        ----
        steps : int
            预测步数
        conf_level : float
            置信水平

        返回
        ----
        ForecastResult
        """
        if not self._is_fitted:
            raise ValueError("模型未拟合")

        result = self._result
        y_diff = self._y_diff
        residuals = result.residuals
        ar = result.ar_params
        ma = result.ma_params
        intercept = result.intercept
        p, q = self.p, self.q

        forecasts_diff = np.zeros(steps)
        ext_y = np.concatenate([y_diff, np.zeros(steps)])
        ext_r = np.concatenate([residuals, np.zeros(steps)])

        for h in range(steps):
            t = len(y_diff) + h
            yhat = intercept
            for i in range(p):
                yhat += ar[i] * ext_y[t - i - 1]
            for j in range(q):
                if t - j - 1 < len(residuals):
                    yhat += ma[j] * ext_r[t - j - 1]
            forecasts_diff[h] = yhat
            ext_y[t] = yhat

        # 逆差分
        if self.d > 0:
            forecasts = _integrate(forecasts_diff, self._y, self.d)[-steps:]
        else:
            forecasts = forecasts_diff

        # 预测区间
        sigma = np.sqrt(result.sigma2)
        z = _norm_ppf((1 + conf_level) / 2)
        h_arr = np.sqrt(np.arange(1, steps + 1))
        lower = forecasts - z * sigma * h_arr
        upper = forecasts + z * sigma * h_arr

        return ForecastResult(mean=forecasts, lower=lower, upper=upper, conf_level=conf_level)

    @staticmethod
    def auto_arima(y, max_p=5, max_d=2, max_q=5, criterion='aic'):
        """
        自动选择最优 ARIMA 阶数

        参数
        ----
        y : array_like
            时间序列
        max_p, max_d, max_q : int
            最大阶数
        criterion : str
            'aic' 或 'bic'

        返回
        ----
        tuple : (best_p, best_d, best_q, best_result)
        """
        y = np.asarray(y, dtype=float)
        best_ic = float('inf')
        best_order = (0, 0, 0)
        best_result = None

        for d in range(max_d + 1):
            for p in range(max_p + 1):
                for q in range(max_q + 1):
                    if p == 0 and q == 0:
                        continue
                    try:
                        model = ARIMA(p=p, d=d, q=q)
                        result = model.fit(y)
                        ic = getattr(result, criterion)
                        if ic < best_ic:
                            best_ic = ic
                            best_order = (p, d, q)
                            best_result = result
                    except Exception:
                        continue

        return best_order[0], best_order[1], best_order[2], best_result


# ==================== SARIMA ====================

class SARIMA:
    """
    季节性 ARIMA 模型 SARIMA(p,d,q)(P,D,Q)[s]

    参数
    ----
    order : tuple
        (p, d, q)
    seasonal_order : tuple
        (P, D, Q, s)

    示例
    ----
    >>> model = SARIMA(order=(1,1,1), seasonal_order=(1,1,1,12))
    >>> result = model.fit(y)
    """

    def __init__(self, order=(1, 0, 0), seasonal_order=(0, 0, 0, 1)):
        self.p, self.d, self.q = order
        self.P, self.D, self.Q, self.s = seasonal_order
        self._y = None
        self._y_diff = None
        self._is_fitted = False
        self._result = None

    def fit(self, y) -> SARIMAFitResult:
        """拟合 SARIMA 模型"""
        y = np.asarray(y, dtype=float)
        self._y = y

        # 普通差分
        y_diff = _difference(y, self.d) if self.d > 0 else y.copy()
        # 季节差分
        if self.D > 0 and self.s > 1:
            y_diff = _difference(y_diff, self.D, self.s)
        self._y_diff = y_diff

        n = len(y_diff)
        p, q, P, Q, s = self.p, self.q, self.P, self.Q, self.s

        # 初始化参数
        acf_vals = _acf(y_diff, nlags=max(p, q, P * s, Q * s) + 1)
        ar_init = _yule_walker(acf_vals, p) if p > 0 else np.array([])
        ma_init = np.zeros(q)
        sar_init = np.zeros(P)
        sma_init = np.zeros(Q)
        intercept = np.mean(y_diff)

        # 计算残差
        residuals = self._compute_residuals(
            y_diff, ar_init, ma_init, sar_init, sma_init, intercept
        )
        sigma2 = np.sum(residuals ** 2) / n

        k = p + q + P + Q + 2
        loglik = -n / 2 * (np.log(2 * np.pi * sigma2) + 1)
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)

        params = np.concatenate([ar_init, ma_init, sar_init, sma_init, [intercept]])
        self._is_fitted = True
        self._result = SARIMAFitResult(
            params=params, ar_params=ar_init, ma_params=ma_init,
            sar_params=sar_init, sma_params=sma_init,
            intercept=intercept, sigma2=sigma2, residuals=residuals,
            aic=aic, bic=bic, loglik=loglik
        )
        return self._result

    def _compute_residuals(self, y, ar, ma, sar, sma, intercept):
        """计算 SARIMA 残差"""
        n = len(y)
        p, q, P, Q, s = self.p, self.q, self.P, self.Q, self.s
        residuals = np.zeros(n)

        for t in range(n):
            yhat = intercept
            # AR
            for i in range(p):
                if t - i - 1 >= 0:
                    yhat += ar[i] * y[t - i - 1]
            # SAR
            for i in range(P):
                idx = t - (i + 1) * s
                if idx >= 0:
                    yhat += sar[i] * y[idx]
            # MA
            for j in range(q):
                if t - j - 1 >= 0:
                    yhat += ma[j] * residuals[t - j - 1]
            # SMA
            for j in range(Q):
                idx = t - (j + 1) * s
                if idx >= 0:
                    yhat += sma[j] * residuals[idx]
            residuals[t] = y[t] - yhat

        return residuals

    def forecast(self, steps=1, conf_level=0.95) -> ForecastResult:
        """SARIMA 预测"""
        if not self._is_fitted:
            raise ValueError("模型未拟合")

        result = self._result
        y_diff = self._y_diff
        residuals = result.residuals
        p, q, P, Q, s = self.p, self.q, self.P, self.Q, self.s

        forecasts_diff = np.zeros(steps)
        ext_y = np.concatenate([y_diff, np.zeros(steps)])
        ext_r = np.concatenate([residuals, np.zeros(steps)])

        for h in range(steps):
            t = len(y_diff) + h
            yhat = result.intercept
            for i in range(p):
                yhat += result.ar_params[i] * ext_y[t - i - 1]
            for i in range(P):
                idx = t - (i + 1) * s
                if idx >= 0:
                    yhat += result.sar_params[i] * ext_y[idx]
            for j in range(q):
                if t - j - 1 < len(residuals):
                    yhat += result.ma_params[j] * ext_r[t - j - 1]
            for j in range(Q):
                idx = t - (j + 1) * s
                if idx >= 0 and idx < len(residuals):
                    yhat += result.sma_params[j] * ext_r[idx]
            forecasts_diff[h] = yhat
            ext_y[t] = yhat

        # 逆差分
        forecasts = forecasts_diff
        if self.D > 0 and s > 1:
            y_after_d = _difference(self._y, self.d) if self.d > 0 else self._y.copy()
            forecasts = _integrate(forecasts, y_after_d, self.D, s)[-steps:]
        if self.d > 0:
            forecasts = _integrate(forecasts, self._y, self.d)[-steps:]

        sigma = np.sqrt(result.sigma2)
        z = _norm_ppf((1 + conf_level) / 2)
        h_arr = np.sqrt(np.arange(1, steps + 1))
        lower = forecasts - z * sigma * h_arr
        upper = forecasts + z * sigma * h_arr

        return ForecastResult(mean=forecasts, lower=lower, upper=upper, conf_level=conf_level)


# ==================== 便捷函数 ====================

def acf(y, nlags=40):
    """计算自相关函数"""
    return _acf(y, nlags)


def pacf(y, nlags=40):
    """
    计算偏自相关函数 (Durbin-Levinson)

    参数
    ----
    y : array_like
        时间序列
    nlags : int
        最大滞后阶数

    返回
    ----
    ndarray : 偏自相关系数
    """
    acf_vals = _acf(y, nlags)
    pacf_vals = np.zeros(nlags + 1)
    pacf_vals[0] = 1.0
    phi = np.zeros((nlags + 1, nlags + 1))
    if nlags >= 1:
        phi[1, 1] = acf_vals[1]
        pacf_vals[1] = acf_vals[1]
    for k in range(2, nlags + 1):
        num = acf_vals[k] - np.sum(phi[k - 1, 1:k] * acf_vals[k - 1:0:-1])
        den = 1 - np.sum(phi[k - 1, 1:k] * acf_vals[1:k])
        if abs(den) < 1e-10:
            break
        phi[k, k] = num / den
        pacf_vals[k] = phi[k, k]
        for j in range(1, k):
            phi[k, j] = phi[k - 1, j] - phi[k, k] * phi[k - 1, k - j]
    return pacf_vals


def adf_test(y, max_lag=None):
    """
    Augmented Dickey-Fuller 单位根检验

    参数
    ----
    y : array_like
        时间序列
    max_lag : int or None
        最大滞后阶数

    返回
    ----
    dict : {'adf_stat', 'critical_values', 'n_lags'}
    """
    y = np.asarray(y, dtype=float)
    n = len(y)
    if max_lag is None:
        max_lag = int(np.floor((n - 1) ** (1 / 3)))

    dy = np.diff(y)
    y_lag = y[:-1]

    # 构建回归矩阵
    n_eff = len(dy) - max_lag
    Y = dy[max_lag:]
    X = np.column_stack([
        np.ones(n_eff),
        y_lag[max_lag:]
    ])
    for lag in range(1, max_lag + 1):
        X = np.column_stack([X, dy[max_lag - lag: -lag if lag > 0 else len(dy)]])

    beta = np.linalg.lstsq(X, Y, rcond=None)[0]
    resid = Y - X @ beta
    se = np.sqrt(np.sum(resid ** 2) / (n_eff - X.shape[1]) * np.diag(np.linalg.pinv(X.T @ X)))

    adf_stat = beta[1] / se[1] if se[1] > 0 else 0.0

    # MacKinnon 临界值 (近似)
    critical_values = {
        '1%': -3.43,
        '5%': -2.86,
        '10%': -2.57
    }

    return {
        'adf_stat': adf_stat,
        'critical_values': critical_values,
        'n_lags': max_lag
    }
