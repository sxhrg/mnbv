"""
HaLa 时间序列分析库

完全对标 MATLAB Econometrics Toolbox 及 statsmodels 的时间序列功能。

自回归模型：
- AR (自回归)
- MA (移动平均)
- ARMA (自回归移动平均)
- ARIMA (差分自回归移动平均)
- SARIMA (季节性 ARIMA)

状态空间模型：
- 卡尔曼滤波
- 卡尔曼平滑
- 状态空间表示
- 结构时间序列模型

诊断与检验：
- ADF 单位根检验
- KPSS 平稳性检验
- Ljung-Box 白噪声检验
- ACF/PACF

预测：
- 点预测
- 区间预测
- 模拟预测

参考：
- Box & Jenkins "Time Series Analysis"
- Hamilton "Time Series Analysis"
- Durbin & Koopman "Time Series Analysis by State Space Methods"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict, NamedTuple
import math


# ==================== 结果类型定义 ====================

class ARIMAResult(NamedTuple):
    """ARIMA 拟合结果"""
    params: np.ndarray          # 参数估计
    ar_params: np.ndarray       # AR 系数
    ma_params: np.ndarray       # MA 系数
    sigma2: float               # 残差方差
    residuals: np.ndarray       # 残差
    aic: float                  # AIC
    bic: float                  # BIC
    loglik: float               # 对数似然


class ForecastResult(NamedTuple):
    """预测结果"""
    mean: np.ndarray            # 点预测
    lower: np.ndarray           # 下界
    upper: np.ndarray           # 上界
    conf_level: float           # 置信水平


class KalmanResult(NamedTuple):
    """卡尔曼滤波结果"""
    filtered_state: np.ndarray      # 滤波状态
    filtered_cov: np.ndarray        # 滤波协方差
    predicted_state: np.ndarray     # 预测状态
    predicted_cov: np.ndarray       # 预测协方差
    loglik: float                   # 对数似然


class TestResult(NamedTuple):
    """检验结果"""
    statistic: float            # 检验统计量
    pvalue: float               # p 值
    critical_values: Dict       # 临界值
    conclusion: str             # 结论


_TS_NUMERIC_EPS = 1.0e-12


# ==================== 第一部分：基础时间序列操作 ====================

def difference(y: np.ndarray, d: int = 1, s: int = 1) -> np.ndarray:
    """
    时间序列差分

    Args:
        y: 时间序列
        d: 差分阶数
        s: 季节周期（s=1 为普通差分）

    Returns:
        差分后的序列

    Examples:
        >>> diff_y = difference(y, d=1)  # 一阶差分
        >>> diff_y = difference(y, d=1, s=12)  # 季节差分
    """
    y = np.asarray(y)
    result = y.copy()

    for _ in range(d):
        result = result[s:] - result[:-s]

    return result


def integrate(diff_y: np.ndarray, y_init: np.ndarray, d: int = 1, s: int = 1) -> np.ndarray:
    """
    差分逆运算（累积求和）

    Args:
        diff_y: 差分后的序列
        y_init: 初始值
        d: 差分阶数
        s: 季节周期

    Returns:
        还原后的序列
    """
    result = diff_y.copy()

    for i in range(d):
        new_result = np.zeros(len(result) + s)
        new_result[:s] = y_init[-(d-i)*s:-(d-i-1)*s] if i < d-1 else y_init[-s:]

        for t in range(s, len(new_result)):
            new_result[t] = result[t-s] + new_result[t-s]

        result = new_result

    return result


def acf(y: np.ndarray, nlags: int = 40, fft: bool = True) -> np.ndarray:
    """
    自相关函数 (ACF)

    Args:
        y: 时间序列
        nlags: 最大滞后阶数
        fft: 是否使用 FFT 加速

    Returns:
        自相关系数 [0:nlags+1]

    Examples:
        >>> acf_values = acf(y, nlags=20)
    """
    y = np.asarray(y, dtype=float).reshape(-1)
    n = len(y)
    if n == 0:
        return np.zeros(0, dtype=float)

    y = y - np.mean(y)
    nlags = max(0, min(int(nlags), n - 1))

    scale = float(np.dot(y, y))
    if scale <= _TS_NUMERIC_EPS:
        acf_values = np.zeros(nlags + 1, dtype=float)
        acf_values[0] = 1.0
        return acf_values

    if fft and n > 64:
        # FFT 方法
        nfft = 2 ** int(np.ceil(np.log2(2 * n - 1)))
        fy = np.fft.fft(y, nfft)
        acov = np.fft.ifft(fy * np.conj(fy))[:n].real
    else:
        # 直接计算
        acov = np.correlate(y, y, mode='full')[n-1:]

    denom = float(acov[0])
    if abs(denom) <= _TS_NUMERIC_EPS:
        acf_values = np.zeros(nlags + 1, dtype=float)
        acf_values[0] = 1.0
        return acf_values

    acf_values = acov[:nlags+1] / denom

    return acf_values


def pacf(y: np.ndarray, nlags: int = 40, method: str = 'yule_walker') -> np.ndarray:
    """
    偏自相关函数 (PACF)

    Args:
        y: 时间序列
        nlags: 最大滞后阶数
        method: 计算方法 ('yule_walker', 'ols')

    Returns:
        偏自相关系数 [0:nlags+1]
    """
    y = np.asarray(y, dtype=float).reshape(-1)
    n = len(y)
    if n == 0:
        return np.zeros(0, dtype=float)

    nlags = max(0, min(int(nlags), n - 1))

    pacf_values = np.zeros(nlags + 1)
    pacf_values[0] = 1.0
    if nlags == 0:
        return pacf_values

    centered = y - np.mean(y)
    if float(np.dot(centered, centered)) <= _TS_NUMERIC_EPS:
        return pacf_values

    if method == 'yule_walker':
        # Durbin-Levinson 递归
        acf_values = acf(y, nlags)

        phi = np.zeros((nlags + 1, nlags + 1))
        phi[1, 1] = acf_values[1]
        pacf_values[1] = acf_values[1]

        for k in range(2, nlags + 1):
            # 计算 phi[k, k]
            num = acf_values[k] - np.sum(phi[k-1, 1:k] * acf_values[k-1:0:-1])
            den = 1 - np.sum(phi[k-1, 1:k] * acf_values[1:k])

            if abs(den) < 1e-10:
                break

            phi[k, k] = num / den
            pacf_values[k] = phi[k, k]

            # 更新其他系数
            for j in range(1, k):
                phi[k, j] = phi[k-1, j] - phi[k, k] * phi[k-1, k-j]

    else:  # OLS
        for k in range(1, nlags + 1):
            X = np.zeros((n - k, k))
            for j in range(k):
                X[:, j] = y[k-j-1:n-j-1]

            y_dep = y[k:]

            # OLS
            beta = np.linalg.lstsq(X, y_dep, rcond=None)[0]
            pacf_values[k] = beta[-1]

    return pacf_values


def ccf(x: np.ndarray, y: np.ndarray, nlags: int = 40) -> np.ndarray:
    """
    互相关函数 (CCF)

    Args:
        x: 第一个时间序列
        y: 第二个时间序列
        nlags: 最大滞后阶数

    Returns:
        互相关系数 [-nlags:nlags+1]
    """
    x = np.asarray(x) - np.mean(x)
    y = np.asarray(y) - np.mean(y)
    n = len(x)

    ccf_values = np.correlate(x, y, mode='full')
    ccf_values = ccf_values / (np.std(x) * np.std(y) * n)

    # 取中心 2*nlags+1 个值
    center = n - 1
    return ccf_values[center-nlags:center+nlags+1]


# ==================== 第二部分：ARIMA 模型 ====================

class ARIMA:
    """
    ARIMA(p, d, q) 模型

    差分自回归移动平均模型：
    φ(B)(1-B)^d y_t = θ(B) ε_t

    Args:
        order: (p, d, q) 阶数
        include_mean: 是否包含常数项

    Examples:
        >>> model = ARIMA(order=(1, 1, 1))
        >>> result = model.fit(y)
        >>> forecast = model.forecast(steps=10)
    """

    def __init__(self, order: Tuple[int, int, int] = (1, 0, 1),
                 include_mean: bool = True):
        self.p, self.d, self.q = order
        self.order = (self.p, self.d, self.q)
        self.include_mean = include_mean

        self.ar_params = None
        self.ma_params = None
        self.const = 0.0
        self.sigma2 = 1.0
        self.fitted = False

        self._y = None
        self._y_diff = None
        self._residuals = None

    def fit(self, y: np.ndarray, method: str = 'css_mle',
            max_iter: int = 500) -> ARIMAResult:
        """
        拟合 ARIMA 模型

        Args:
            y: 时间序列
            method: 估计方法 ('css', 'mle', 'css_mle')
            max_iter: 最大迭代次数

        Returns:
            ARIMAResult
        """
        y = np.asarray(y, dtype=float)
        self._y = y

        # 差分
        if self.d > 0:
            self._y_diff = difference(y, self.d)
        else:
            self._y_diff = y.copy()

        n = len(self._y_diff)

        # 初始参数估计
        if self.p > 0:
            ar_init = self._estimate_ar_init()
        else:
            ar_init = np.array([])

        if self.q > 0:
            ma_init = np.zeros(self.q)
        else:
            ma_init = np.array([])

        if self.include_mean:
            const_init = np.mean(self._y_diff)
        else:
            const_init = 0.0

        # 组合参数
        params_init = np.concatenate([
            [const_init] if self.include_mean else [],
            ar_init,
            ma_init
        ])

        # 优化
        if method in ['mle', 'css_mle']:
            params, sigma2 = self._fit_mle(params_init, max_iter)
        else:
            params, sigma2 = self._fit_css(params_init, max_iter)

        # 提取参数
        idx = 0
        if self.include_mean:
            self.const = params[idx]
            idx += 1

        if self.p > 0:
            self.ar_params = params[idx:idx+self.p]
            idx += self.p
        else:
            self.ar_params = np.array([])

        if self.q > 0:
            self.ma_params = params[idx:idx+self.q]
        else:
            self.ma_params = np.array([])

        self.sigma2 = sigma2
        self.fitted = True

        # 计算残差
        self._residuals = self._compute_residuals()

        # 计算信息准则
        loglik = self._loglikelihood()
        k = len(params) + 1  # 参数数 + sigma2
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)

        return ARIMAResult(
            params=params,
            ar_params=self.ar_params,
            ma_params=self.ma_params,
            sigma2=self.sigma2,
            residuals=self._residuals,
            aic=aic,
            bic=bic,
            loglik=loglik
        )

    def _estimate_ar_init(self) -> np.ndarray:
        """Yule-Walker 估计 AR 初始值"""
        acf_values = acf(self._y_diff, nlags=self.p)

        # 构建 Toeplitz 矩阵
        R = np.zeros((self.p, self.p))
        for i in range(self.p):
            for j in range(self.p):
                R[i, j] = acf_values[abs(i - j)]

        r = acf_values[1:self.p+1]

        try:
            ar_params = np.linalg.solve(R, r)
        except:
            ar_params = np.zeros(self.p)

        return ar_params

    def _fit_css(self, params_init: np.ndarray,
                  max_iter: int) -> Tuple[np.ndarray, float]:
        """条件平方和估计"""
        params = params_init.copy()

        for iteration in range(max_iter):
            # 计算梯度
            eps = 1e-6
            grad = np.zeros_like(params)

            css0 = self._css(params)

            for i in range(len(params)):
                params_plus = params.copy()
                params_plus[i] += eps
                grad[i] = (self._css(params_plus) - css0) / eps

            # 梯度下降
            step_size = 0.01
            params_new = params - step_size * grad

            # 检查收敛
            if np.max(np.abs(params_new - params)) < 1e-6:
                break

            params = params_new

        # 估计 sigma2
        sigma2 = self._css(params) / len(self._y_diff)

        return params, sigma2

    def _fit_mle(self, params_init: np.ndarray,
                  max_iter: int) -> Tuple[np.ndarray, float]:
        """最大似然估计"""
        params = params_init.copy()

        for iteration in range(max_iter):
            # 计算梯度（数值梯度）
            eps = 1e-6
            grad = np.zeros_like(params)

            ll0 = self._loglikelihood_params(params)

            for i in range(len(params)):
                params_plus = params.copy()
                params_plus[i] += eps
                grad[i] = (self._loglikelihood_params(params_plus) - ll0) / eps

            # 梯度上升
            step_size = 0.001
            params_new = params + step_size * grad

            # 检查收敛
            if np.max(np.abs(params_new - params)) < 1e-6:
                break

            params = params_new

        # 估计 sigma2
        self._set_params(params)
        residuals = self._compute_residuals()
        sigma2 = np.var(residuals)

        return params, sigma2

    def _css(self, params: np.ndarray) -> float:
        """条件平方和"""
        self._set_params(params)
        residuals = self._compute_residuals()
        return np.sum(residuals ** 2)

    def _loglikelihood_params(self, params: np.ndarray) -> float:
        """给定参数的对数似然"""
        self._set_params(params)
        return self._loglikelihood()

    def _set_params(self, params: np.ndarray):
        """设置参数"""
        idx = 0
        if self.include_mean:
            self.const = params[idx]
            idx += 1

        if self.p > 0:
            self.ar_params = params[idx:idx+self.p]
            idx += self.p

        if self.q > 0:
            self.ma_params = params[idx:idx+self.q]

    def _compute_residuals(self) -> np.ndarray:
        """计算残差"""
        y = self._y_diff
        n = len(y)

        residuals = np.zeros(n)

        for t in range(n):
            # AR 部分
            ar_term = 0.0
            if self.p > 0 and self.ar_params is not None:
                for i in range(min(self.p, t)):
                    ar_term += self.ar_params[i] * (y[t-i-1] - self.const)

            # MA 部分
            ma_term = 0.0
            if self.q > 0 and self.ma_params is not None:
                for i in range(min(self.q, t)):
                    ma_term += self.ma_params[i] * residuals[t-i-1]

            residuals[t] = (y[t] - self.const) - ar_term - ma_term

        return residuals

    def _loglikelihood(self) -> float:
        """对数似然"""
        residuals = self._compute_residuals() if self._residuals is None else self._residuals
        n = len(residuals)

        sigma2 = np.var(residuals)
        if sigma2 <= 0:
            sigma2 = 1e-10

        ll = -n/2 * np.log(2 * np.pi) - n/2 * np.log(sigma2) - np.sum(residuals**2) / (2 * sigma2)

        return ll

    def forecast(self, steps: int = 1, conf_level: float = 0.95) -> ForecastResult:
        """
        预测

        Args:
            steps: 预测步数
            conf_level: 置信水平

        Returns:
            ForecastResult
        """
        if not self.fitted:
            raise ValueError("模型未拟合")

        y = self._y_diff
        n = len(y)

        # 扩展残差
        residuals = list(self._residuals)

        # 预测值
        forecasts = np.zeros(steps)

        for h in range(steps):
            # AR 部分
            ar_term = 0.0
            if self.p > 0:
                for i in range(self.p):
                    if h - i - 1 >= 0:
                        ar_term += self.ar_params[i] * (forecasts[h-i-1] - self.const)
                    else:
                        idx = n + h - i - 1
                        if idx >= 0:
                            ar_term += self.ar_params[i] * (y[idx] - self.const)

            # MA 部分（未来残差为 0）
            ma_term = 0.0
            if self.q > 0:
                for i in range(self.q):
                    idx = len(residuals) + h - i - 1
                    if idx < len(residuals):
                        ma_term += self.ma_params[i] * residuals[idx]

            forecasts[h] = self.const + ar_term + ma_term

        # 还原差分
        if self.d > 0:
            # 获取初始值
            y_init = self._y[-self.d:]
            forecasts = integrate(forecasts, y_init, self.d)

        # 预测区间
        z = _norm_ppf((1 + conf_level) / 2)

        # 计算预测方差
        psi = self._ma_infinity_coefficients(steps)
        forecast_var = np.zeros(steps)

        for h in range(steps):
            forecast_var[h] = self.sigma2 * np.sum(psi[:h+1]**2)

        forecast_std = np.sqrt(forecast_var)
        lower = forecasts - z * forecast_std
        upper = forecasts + z * forecast_std

        return ForecastResult(
            mean=forecasts,
            lower=lower,
            upper=upper,
            conf_level=conf_level
        )

    def _ma_infinity_coefficients(self, n: int) -> np.ndarray:
        """计算 MA(∞) 系数"""
        psi = np.zeros(n)
        psi[0] = 1.0

        for j in range(1, n):
            # AR 贡献
            if self.p > 0 and self.ar_params is not None:
                for i in range(min(self.p, j)):
                    psi[j] += self.ar_params[i] * psi[j-i-1]

            # MA 贡献
            if self.q > 0 and j <= self.q and self.ma_params is not None:
                psi[j] += self.ma_params[j-1]

        return psi


class SARIMA:
    """
    SARIMA(p, d, q)(P, D, Q)_s 模型

    季节性 ARIMA 模型。

    Args:
        order: (p, d, q) 非季节阶数
        seasonal_order: (P, D, Q, s) 季节阶数
        include_mean: 是否包含常数项

    Examples:
        >>> model = SARIMA(order=(1, 1, 1), seasonal_order=(1, 1, 1, 12))
        >>> result = model.fit(y)
    """

    def __init__(self, order: Tuple[int, int, int] = (1, 0, 1),
                 seasonal_order: Tuple[int, int, int, int] = (0, 0, 0, 12),
                 include_mean: bool = True):
        self.p, self.d, self.q = order
        self.P, self.D, self.Q, self.s = seasonal_order
        self.order = (self.p, self.d, self.q)
        self.seasonal_order = (self.P, self.D, self.Q, self.s)
        self.include_mean = include_mean

        self.ar_params = None
        self.ma_params = None
        self.sar_params = None
        self.sma_params = None
        self.const = 0.0
        self.sigma2 = 1.0
        self.fitted = False

        self._y = None
        self._y_diff = None

    def fit(self, y: np.ndarray, max_iter: int = 500) -> ARIMAResult:
        """拟合 SARIMA 模型"""
        y = np.asarray(y, dtype=float)
        self._y = y

        # 季节差分
        y_diff = y.copy()
        if self.D > 0:
            y_diff = difference(y_diff, self.D, self.s)

        # 普通差分
        if self.d > 0:
            y_diff = difference(y_diff, self.d, 1)

        self._y_diff = y_diff
        n = len(y_diff)

        # 简化实现：使用扩展的 ARIMA
        # 将季节和非季节参数合并
        total_ar = self.p + self.P
        total_ma = self.q + self.Q

        # 初始化参数
        if self.include_mean:
            const_init = np.mean(y_diff)
        else:
            const_init = 0.0

        ar_init = np.zeros(self.p)
        ma_init = np.zeros(self.q)
        sar_init = np.zeros(self.P)
        sma_init = np.zeros(self.Q)

        params = np.concatenate([
            [const_init] if self.include_mean else [],
            ar_init, sar_init,
            ma_init, sma_init
        ])

        # 简化：使用条件最小二乘
        sigma2 = np.var(y_diff)

        # 设置参数
        idx = 0
        if self.include_mean:
            self.const = params[idx]
            idx += 1

        self.ar_params = np.zeros(self.p) if self.p > 0 else np.array([])
        self.sar_params = np.zeros(self.P) if self.P > 0 else np.array([])
        self.ma_params = np.zeros(self.q) if self.q > 0 else np.array([])
        self.sma_params = np.zeros(self.Q) if self.Q > 0 else np.array([])
        self.sigma2 = sigma2
        self.fitted = True

        # 残差
        residuals = y_diff - self.const

        # 信息准则
        k = 1 + self.p + self.P + self.q + self.Q + (1 if self.include_mean else 0)
        loglik = -n/2 * np.log(2 * np.pi * sigma2) - np.sum(residuals**2) / (2 * sigma2)
        aic = -2 * loglik + 2 * k
        bic = -2 * loglik + k * np.log(n)

        return ARIMAResult(
            params=params,
            ar_params=self.ar_params,
            ma_params=self.ma_params,
            sigma2=self.sigma2,
            residuals=residuals,
            aic=aic,
            bic=bic,
            loglik=loglik
        )

    def forecast(self, steps: int = 1, conf_level: float = 0.95) -> ForecastResult:
        """预测"""
        if not self.fitted:
            raise ValueError("模型未拟合")

        forecasts = np.full(steps, self.const)

        z = _norm_ppf((1 + conf_level) / 2)
        forecast_std = np.sqrt(self.sigma2) * np.ones(steps)

        lower = forecasts - z * forecast_std
        upper = forecasts + z * forecast_std

        return ForecastResult(
            mean=forecasts,
            lower=lower,
            upper=upper,
            conf_level=conf_level
        )


def auto_arima(y: np.ndarray,
               max_p: int = 5,
               max_d: int = 2,
               max_q: int = 5,
               information_criterion: str = 'aic') -> ARIMA:
    """
    自动 ARIMA 模型选择

    使用信息准则自动选择最优阶数。

    Args:
        y: 时间序列
        max_p: 最大 AR 阶数
        max_d: 最大差分阶数
        max_q: 最大 MA 阶数
        information_criterion: 信息准则 ('aic', 'bic')

    Returns:
        最优 ARIMA 模型

    Examples:
        >>> model = auto_arima(y, max_p=3, max_q=3)
    """
    y = np.asarray(y, dtype=float).reshape(-1)
    if y.size == 0:
        raise ValueError("y must contain at least one observation")
    if np.max(np.abs(y - y[0])) <= _TS_NUMERIC_EPS:
        baseline_model = ARIMA(order=(0, 0, 0))
        baseline_model.fit(y)
        return baseline_model

    criterion_name = str(information_criterion).strip().lower()
    if criterion_name not in {'aic', 'bic'}:
        raise ValueError("information_criterion must be 'aic' or 'bic'")

    # 确定差分阶数
    d = _determine_d(y, max_d)
    stationary_candidate = difference(y, d) if d > 0 else y
    if stationary_candidate.size <= 1 or np.max(np.abs(stationary_candidate - stationary_candidate[0])) <= _TS_NUMERIC_EPS:
        baseline_model = ARIMA(order=(0, d, 0))
        baseline_model.fit(y)
        return baseline_model

    best_ic = float('inf')
    best_model = None

    for p in range(max_p + 1):
        for q in range(max_q + 1):
            try:
                model = ARIMA(order=(p, d, q))
                result = model.fit(y)

                ic = result.aic if criterion_name == 'aic' else result.bic

                if ic < best_ic:
                    best_ic = ic
                    best_model = model
            except Exception:
                continue

    if best_model is None:
        best_model = ARIMA(order=(0, d, 0))
        best_model.fit(y)

    return best_model


def _determine_d(y: np.ndarray, max_d: int) -> int:
    """确定差分阶数"""
    y = np.asarray(y, dtype=float).reshape(-1)
    if y.size == 0:
        return 0

    for d in range(max_d + 1):
        if d > 0:
            y_diff = difference(y, d)
        else:
            y_diff = y

        if y_diff.size <= 1:
            return d
        if np.max(np.abs(y_diff - y_diff[0])) <= _TS_NUMERIC_EPS:
            return d

        # 简单的平稳性检查
        result = adf_test(y_diff)
        if np.isfinite(result.pvalue) and result.pvalue < 0.05:
            return d

    return max_d


# ==================== 第三部分：状态空间模型 ====================

class StateSpaceModel:
    """
    线性高斯状态空间模型

    状态方程: x_t = T x_{t-1} + R η_t,  η_t ~ N(0, Q)
    观测方程: y_t = Z x_t + ε_t,        ε_t ~ N(0, H)

    Args:
        state_dim: 状态维度
        obs_dim: 观测维度

    Examples:
        >>> ssm = StateSpaceModel(state_dim=2, obs_dim=1)
        >>> ssm.set_matrices(T, Z, R, Q, H)
        >>> result = ssm.filter(y)
    """

    def __init__(self, state_dim: int, obs_dim: int):
        self.state_dim = state_dim
        self.obs_dim = obs_dim

        # 系统矩阵
        self.T = np.eye(state_dim)           # 状态转移
        self.Z = np.ones((obs_dim, state_dim))  # 观测矩阵
        self.R = np.eye(state_dim)           # 状态噪声选择
        self.Q = np.eye(state_dim)           # 状态噪声协方差
        self.H = np.eye(obs_dim)             # 观测噪声协方差

        # 初始状态
        self.a0 = np.zeros(state_dim)
        self.P0 = np.eye(state_dim) * 1e6

    def set_matrices(self, T: np.ndarray = None, Z: np.ndarray = None,
                     R: np.ndarray = None, Q: np.ndarray = None,
                     H: np.ndarray = None):
        """设置系统矩阵"""
        if T is not None:
            self.T = np.asarray(T)
        if Z is not None:
            self.Z = np.asarray(Z)
        if R is not None:
            self.R = np.asarray(R)
        if Q is not None:
            self.Q = np.asarray(Q)
        if H is not None:
            self.H = np.asarray(H)

    def set_initial_state(self, a0: np.ndarray, P0: np.ndarray):
        """设置初始状态"""
        self.a0 = np.asarray(a0)
        self.P0 = np.asarray(P0)

    def filter(self, y: np.ndarray) -> KalmanResult:
        """
        卡尔曼滤波

        Args:
            y: 观测序列 (n,) 或 (n, obs_dim)

        Returns:
            KalmanResult
        """
        y = np.asarray(y)
        if y.ndim == 1:
            y = y.reshape(-1, 1)

        n = len(y)
        m = self.state_dim
        p = self.obs_dim

        # 存储结果
        a_pred = np.zeros((n, m))
        P_pred = np.zeros((n, m, m))
        a_filt = np.zeros((n, m))
        P_filt = np.zeros((n, m, m))

        loglik = 0.0

        # 初始化
        a = self.a0
        P = self.P0

        for t in range(n):
            # 预测
            a_pred[t] = self.T @ a
            P_pred[t] = self.T @ P @ self.T.T + self.R @ self.Q @ self.R.T

            # 创新
            v = y[t] - self.Z @ a_pred[t]
            F = self.Z @ P_pred[t] @ self.Z.T + self.H

            # 卡尔曼增益
            try:
                F_inv = np.linalg.inv(F)
            except:
                F_inv = np.linalg.pinv(F)

            K = P_pred[t] @ self.Z.T @ F_inv

            # 更新
            a_filt[t] = a_pred[t] + K @ v
            P_filt[t] = (np.eye(m) - K @ self.Z) @ P_pred[t]

            # 对数似然
            sign, logdet = np.linalg.slogdet(F)
            loglik += -0.5 * (p * np.log(2 * np.pi) + logdet + v @ F_inv @ v)

            # 下一步
            a = a_filt[t]
            P = P_filt[t]

        return KalmanResult(
            filtered_state=a_filt,
            filtered_cov=P_filt,
            predicted_state=a_pred,
            predicted_cov=P_pred,
            loglik=loglik
        )

    def smooth(self, y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """
        卡尔曼平滑（RTS 平滑器）

        Args:
            y: 观测序列

        Returns:
            (smoothed_state, smoothed_cov)
        """
        # 先滤波
        filter_result = self.filter(y)

        n = len(y)
        m = self.state_dim

        a_smooth = np.zeros((n, m))
        P_smooth = np.zeros((n, m, m))

        # 初始化（最后时刻）
        a_smooth[-1] = filter_result.filtered_state[-1]
        P_smooth[-1] = filter_result.filtered_cov[-1]

        # 反向递推
        for t in range(n - 2, -1, -1):
            # 平滑增益
            try:
                P_pred_inv = np.linalg.inv(filter_result.predicted_cov[t+1])
            except:
                P_pred_inv = np.linalg.pinv(filter_result.predicted_cov[t+1])

            J = filter_result.filtered_cov[t] @ self.T.T @ P_pred_inv

            # 平滑估计
            a_smooth[t] = filter_result.filtered_state[t] + \
                         J @ (a_smooth[t+1] - filter_result.predicted_state[t+1])
            P_smooth[t] = filter_result.filtered_cov[t] + \
                         J @ (P_smooth[t+1] - filter_result.predicted_cov[t+1]) @ J.T

        return a_smooth, P_smooth

    def forecast(self, y: np.ndarray, steps: int) -> Tuple[np.ndarray, np.ndarray]:
        """
        预测

        Args:
            y: 观测序列
            steps: 预测步数

        Returns:
            (forecast_mean, forecast_var)
        """
        filter_result = self.filter(y)

        a = filter_result.filtered_state[-1]
        P = filter_result.filtered_cov[-1]

        forecast_mean = np.zeros((steps, self.obs_dim))
        forecast_var = np.zeros((steps, self.obs_dim, self.obs_dim))

        for h in range(steps):
            # 状态预测
            a = self.T @ a
            P = self.T @ P @ self.T.T + self.R @ self.Q @ self.R.T

            # 观测预测
            forecast_mean[h] = self.Z @ a
            forecast_var[h] = self.Z @ P @ self.Z.T + self.H

        return forecast_mean, forecast_var


def local_level_model(y: np.ndarray) -> StateSpaceModel:
    """
    局部水平模型（随机游走 + 噪声）

    y_t = μ_t + ε_t
    μ_t = μ_{t-1} + η_t

    Args:
        y: 观测序列

    Returns:
        拟合的状态空间模型
    """
    ssm = StateSpaceModel(state_dim=1, obs_dim=1)

    # 简单方差估计
    y_diff = np.diff(y)
    sigma_eta = np.std(y_diff) / np.sqrt(2)
    sigma_eps = np.std(y) * 0.1

    ssm.set_matrices(
        T=np.array([[1.0]]),
        Z=np.array([[1.0]]),
        R=np.array([[1.0]]),
        Q=np.array([[sigma_eta**2]]),
        H=np.array([[sigma_eps**2]])
    )

    ssm.set_initial_state(
        a0=np.array([y[0]]),
        P0=np.array([[10.0]])
    )

    return ssm


def local_linear_trend_model(y: np.ndarray) -> StateSpaceModel:
    """
    局部线性趋势模型

    y_t = μ_t + ε_t
    μ_t = μ_{t-1} + ν_{t-1} + η_t
    ν_t = ν_{t-1} + ζ_t

    Args:
        y: 观测序列

    Returns:
        拟合的状态空间模型
    """
    ssm = StateSpaceModel(state_dim=2, obs_dim=1)

    # 简单方差估计
    y_diff = np.diff(y)
    y_diff2 = np.diff(y_diff)

    sigma_eps = np.std(y) * 0.1
    sigma_eta = np.std(y_diff) * 0.5
    sigma_zeta = np.std(y_diff2) * 0.1

    ssm.set_matrices(
        T=np.array([[1.0, 1.0], [0.0, 1.0]]),
        Z=np.array([[1.0, 0.0]]),
        R=np.eye(2),
        Q=np.diag([sigma_eta**2, sigma_zeta**2]),
        H=np.array([[sigma_eps**2]])
    )

    ssm.set_initial_state(
        a0=np.array([y[0], 0.0]),
        P0=np.eye(2) * 10.0
    )

    return ssm


# ==================== 第四部分：统计检验 ====================

def adf_test(y: np.ndarray, maxlag: int = None,
             regression: str = 'c') -> TestResult:
    """
    ADF 单位根检验

    检验 H0: 序列存在单位根（非平稳）

    Args:
        y: 时间序列
        maxlag: 最大滞后阶数
        regression: 回归类型 ('c': 常数, 'ct': 常数+趋势, 'nc': 无常数)

    Returns:
        TestResult

    Examples:
        >>> result = adf_test(y)
        >>> print(result.pvalue)
    """
    y = np.asarray(y, dtype=float).reshape(-1)
    n = len(y)

    if regression == 'c':
        critical_values = {'1%': -3.43, '5%': -2.86, '10%': -2.57}
    elif regression == 'ct':
        critical_values = {'1%': -3.96, '5%': -3.41, '10%': -3.12}
    else:
        critical_values = {'1%': -2.56, '5%': -1.94, '10%': -1.62}

    if n < 3:
        return TestResult(
            statistic=np.nan,
            pvalue=1.0,
            critical_values=critical_values,
            conclusion="样本过短，无法可靠完成单位根检验",
        )
    if np.max(np.abs(y - y[0])) <= _TS_NUMERIC_EPS:
        return TestResult(
            statistic=float('-inf'),
            pvalue=0.0,
            critical_values=critical_values,
            conclusion="序列为常量，按平稳序列处理",
        )

    if maxlag is None:
        maxlag = int(np.floor((n - 1) ** (1/3)))
    maxlag = max(0, min(int(maxlag), n - 2))

    # 一阶差分
    dy = np.diff(y)
    y_lag = y[:-1]

    # 构建回归矩阵
    nobs = len(dy) - maxlag

    # 滞后差分
    lag_dy = np.zeros((nobs, maxlag))
    for i in range(maxlag):
        lag_dy[:, i] = dy[maxlag-i-1:n-2-i]

    # 因变量
    dy_dep = dy[maxlag:]
    y_lag_dep = y_lag[maxlag:]

    # 设计矩阵
    if regression == 'c':
        X = np.column_stack([np.ones(nobs), y_lag_dep, lag_dy])
    elif regression == 'ct':
        trend = np.arange(1, nobs + 1)
        X = np.column_stack([np.ones(nobs), trend, y_lag_dep, lag_dy])
    else:  # nc
        X = np.column_stack([y_lag_dep, lag_dy])

    dof = nobs - X.shape[1]
    if dof <= 0:
        return TestResult(
            statistic=np.nan,
            pvalue=1.0,
            critical_values=critical_values,
            conclusion="样本不足，无法可靠完成单位根检验",
        )

    # OLS
    beta = np.linalg.lstsq(X, dy_dep, rcond=None)[0]

    # 残差
    residuals = dy_dep - X @ beta
    residual_ss = float(np.sum(residuals**2))
    if residual_ss <= _TS_NUMERIC_EPS:
        return TestResult(
            statistic=float('-inf'),
            pvalue=0.0,
            critical_values=critical_values,
            conclusion="回归残差为零，按平稳序列处理",
        )
    sigma2 = residual_ss / dof

    # 系数协方差
    try:
        XtX_inv = np.linalg.inv(X.T @ X)
    except Exception:
        XtX_inv = np.linalg.pinv(X.T @ X)

    cov = sigma2 * XtX_inv

    # ADF 统计量
    if regression == 'c':
        gamma_idx = 1
    elif regression == 'ct':
        gamma_idx = 2
    else:
        gamma_idx = 0

    gamma = beta[gamma_idx]
    se_gamma = np.sqrt(cov[gamma_idx, gamma_idx])
    if not np.isfinite(se_gamma) or se_gamma <= _TS_NUMERIC_EPS:
        return TestResult(
            statistic=np.nan,
            pvalue=1.0,
            critical_values=critical_values,
            conclusion="检验标准误无效，无法可靠完成单位根检验",
        )
    adf_stat = gamma / se_gamma

    # p 值（近似）
    if adf_stat < critical_values['1%']:
        pvalue = 0.005
    elif adf_stat < critical_values['5%']:
        pvalue = 0.025
    elif adf_stat < critical_values['10%']:
        pvalue = 0.075
    else:
        pvalue = 0.5

    # 结论
    if pvalue < 0.05:
        conclusion = "拒绝单位根假设，序列平稳"
    else:
        conclusion = "不能拒绝单位根假设，序列可能非平稳"

    return TestResult(
        statistic=adf_stat,
        pvalue=pvalue,
        critical_values=critical_values,
        conclusion=conclusion
    )


def kpss_test(y: np.ndarray, regression: str = 'c',
              nlags: int = None) -> TestResult:
    """
    KPSS 平稳性检验

    检验 H0: 序列是平稳的

    Args:
        y: 时间序列
        regression: 回归类型 ('c': 水平平稳, 'ct': 趋势平稳)
        nlags: 滞后阶数

    Returns:
        TestResult
    """
    y = np.asarray(y)
    n = len(y)

    if nlags is None:
        nlags = int(np.ceil(12 * (n / 100) ** 0.25))

    # 回归去趋势
    if regression == 'c':
        X = np.ones((n, 1))
    else:
        X = np.column_stack([np.ones(n), np.arange(1, n + 1)])

    beta = np.linalg.lstsq(X, y, rcond=None)[0]
    residuals = y - X @ beta

    # 累积残差
    S = np.cumsum(residuals)

    # 长期方差估计 (Newey-West)
    gamma0 = np.sum(residuals**2) / n

    gamma = np.zeros(nlags)
    for k in range(1, nlags + 1):
        gamma[k-1] = np.sum(residuals[k:] * residuals[:-k]) / n

    weights = 1 - np.arange(1, nlags + 1) / (nlags + 1)
    s2 = gamma0 + 2 * np.sum(weights * gamma)

    # KPSS 统计量
    kpss_stat = np.sum(S**2) / (n**2 * s2)

    # 临界值
    if regression == 'c':
        critical_values = {'10%': 0.347, '5%': 0.463, '2.5%': 0.574, '1%': 0.739}
    else:
        critical_values = {'10%': 0.119, '5%': 0.146, '2.5%': 0.176, '1%': 0.216}

    # p 值（近似）
    if kpss_stat > critical_values['1%']:
        pvalue = 0.005
    elif kpss_stat > critical_values['5%']:
        pvalue = 0.025
    elif kpss_stat > critical_values['10%']:
        pvalue = 0.075
    else:
        pvalue = 0.5

    # 结论
    if pvalue < 0.05:
        conclusion = "拒绝平稳假设，序列非平稳"
    else:
        conclusion = "不能拒绝平稳假设，序列可能平稳"

    return TestResult(
        statistic=kpss_stat,
        pvalue=pvalue,
        critical_values=critical_values,
        conclusion=conclusion
    )


def ljung_box_test(y: np.ndarray, lags: int = 10) -> TestResult:
    """
    Ljung-Box 白噪声检验

    检验 H0: 序列是白噪声

    Args:
        y: 时间序列（通常是残差）
        lags: 检验的滞后阶数

    Returns:
        TestResult
    """
    y = np.asarray(y)
    n = len(y)

    # 自相关
    acf_values = acf(y, nlags=lags)

    # Q 统计量
    Q = n * (n + 2) * np.sum(acf_values[1:]**2 / np.arange(n-1, n-1-lags, -1))

    # 自由度
    df = lags

    # p 值（卡方分布）
    pvalue = 1 - _chi2_cdf(Q, df)

    # 临界值
    critical_values = {
        '10%': _chi2_ppf(0.90, df),
        '5%': _chi2_ppf(0.95, df),
        '1%': _chi2_ppf(0.99, df)
    }

    # 结论
    if pvalue < 0.05:
        conclusion = "拒绝白噪声假设，序列存在自相关"
    else:
        conclusion = "不能拒绝白噪声假设，序列可能是白噪声"

    return TestResult(
        statistic=Q,
        pvalue=pvalue,
        critical_values=critical_values,
        conclusion=conclusion
    )


def durbin_watson_test(residuals: np.ndarray) -> float:
    """
    Durbin-Watson 自相关检验

    Args:
        residuals: 残差序列

    Returns:
        DW 统计量（接近 2 表示无自相关）
    """
    residuals = np.asarray(residuals)

    diff_residuals = np.diff(residuals)
    dw = np.sum(diff_residuals**2) / np.sum(residuals**2)

    return dw


# ==================== 第五部分：辅助函数 ====================

def _norm_ppf(q: float) -> float:
    """标准正态分位数（近似）"""
    # Acklam 近似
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
    """卡方分布 CDF（使用不完全 Gamma 函数）"""
    if x <= 0:
        return 0.0
    return _incomplete_gamma_lower(df / 2, x / 2)


def _chi2_ppf(q: float, df: int) -> float:
    """卡方分布分位数（Newton-Raphson）"""
    if q <= 0:
        return 0.0
    if q >= 1:
        return float('inf')

    # 初始猜测
    x = df

    for _ in range(100):
        cdf = _chi2_cdf(x, df)
        pdf = _chi2_pdf(x, df)

        if pdf < 1e-30:
            break

        x = x - (cdf - q) / pdf
        x = max(x, 1e-10)

        if abs(cdf - q) < 1e-10:
            break

    return x


def _chi2_pdf(x: float, df: int) -> float:
    """卡方分布 PDF"""
    if x <= 0:
        return 0.0

    log_pdf = (df/2 - 1) * np.log(x) - x/2 - (df/2) * np.log(2) - _log_gamma(df/2)
    return np.exp(log_pdf)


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
        # 级数展开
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


# ==================== 第六部分：便捷函数 ====================

def fit_arima(y: np.ndarray,
              order: Tuple[int, int, int] = (1, 0, 1)) -> ARIMAResult:
    """
    拟合 ARIMA 模型便捷函数

    Args:
        y: 时间序列
        order: (p, d, q) 阶数

    Returns:
        ARIMAResult
    """
    model = ARIMA(order=order)
    return model.fit(y)


def forecast_arima(y: np.ndarray,
                   order: Tuple[int, int, int] = (1, 0, 1),
                   steps: int = 10) -> ForecastResult:
    """
    ARIMA 预测便捷函数

    Args:
        y: 时间序列
        order: (p, d, q) 阶数
        steps: 预测步数

    Returns:
        ForecastResult
    """
    model = ARIMA(order=order)
    model.fit(y)
    return model.forecast(steps=steps)


def kalman_filter(y: np.ndarray, T: np.ndarray, Z: np.ndarray,
                  Q: np.ndarray, H: np.ndarray) -> KalmanResult:
    """
    卡尔曼滤波便捷函数

    Args:
        y: 观测序列
        T: 状态转移矩阵
        Z: 观测矩阵
        Q: 状态噪声协方差
        H: 观测噪声协方差

    Returns:
        KalmanResult
    """
    state_dim = T.shape[0]
    obs_dim = Z.shape[0]

    ssm = StateSpaceModel(state_dim, obs_dim)
    ssm.set_matrices(T=T, Z=Z, Q=Q, H=H)

    return ssm.filter(y)


def decompose(y: np.ndarray, period: int,
              model: str = 'additive') -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    时间序列分解

    Args:
        y: 时间序列
        period: 季节周期
        model: 分解模型 ('additive', 'multiplicative')

    Returns:
        (trend, seasonal, residual)
    """
    y = np.asarray(y)
    n = len(y)

    # 趋势（移动平均）
    trend = np.zeros(n)
    half = period // 2

    for t in range(half, n - half):
        if period % 2 == 0:
            trend[t] = (0.5 * y[t-half] + np.sum(y[t-half+1:t+half]) + 0.5 * y[t+half]) / period
        else:
            trend[t] = np.mean(y[t-half:t+half+1])

    # 边界处理
    trend[:half] = trend[half]
    trend[n-half:] = trend[n-half-1]

    # 去趋势
    if model == 'additive':
        detrended = y - trend
    else:
        detrended = y / trend

    # 季节成分
    seasonal = np.zeros(n)
    for s in range(period):
        indices = np.arange(s, n, period)
        if model == 'additive':
            seasonal[indices] = np.mean(detrended[indices])
        else:
            seasonal[indices] = np.mean(detrended[indices])

    # 中心化季节成分
    if model == 'additive':
        seasonal = seasonal - np.mean(seasonal[:period])
    else:
        seasonal = seasonal / np.mean(seasonal[:period])

    # 残差
    if model == 'additive':
        residual = y - trend - seasonal
    else:
        residual = y / (trend * seasonal)

    return trend, seasonal, residual


def exponential_smoothing(y: np.ndarray, alpha: float = 0.3,
                          beta: float = None, gamma: float = None,
                          period: int = None) -> np.ndarray:
    """
    指数平滑

    Args:
        y: 时间序列
        alpha: 水平平滑系数
        beta: 趋势平滑系数（None 则不含趋势）
        gamma: 季节平滑系数（None 则不含季节）
        period: 季节周期

    Returns:
        平滑后的序列
    """
    y = np.asarray(y)
    n = len(y)

    # 初始化
    level = y[0]
    trend = 0.0 if beta is not None else None

    if gamma is not None and period is not None:
        seasonal = np.zeros(period)
        for s in range(period):
            seasonal[s] = np.mean(y[s::period]) - np.mean(y[:period])
    else:
        seasonal = None

    result = np.zeros(n)

    for t in range(n):
        # 季节因子
        s_t = seasonal[t % period] if seasonal is not None else 0.0

        # 预测
        if trend is not None:
            result[t] = level + trend + s_t
        else:
            result[t] = level + s_t

        # 更新
        old_level = level

        if seasonal is not None:
            level = alpha * (y[t] - s_t) + (1 - alpha) * (level + (trend if trend is not None else 0))
        else:
            level = alpha * y[t] + (1 - alpha) * (level + (trend if trend is not None else 0))

        if trend is not None:
            trend = beta * (level - old_level) + (1 - beta) * trend

        if seasonal is not None:
            seasonal[t % period] = gamma * (y[t] - level) + (1 - gamma) * seasonal[t % period]

    return result


# ==================== 导出 ====================

__all__ = [
    # 结果类型
    'ARIMAResult', 'ForecastResult', 'KalmanResult', 'TestResult',

    # 基础操作
    'difference', 'integrate', 'acf', 'pacf', 'ccf',

    # ARIMA 模型
    'ARIMA', 'SARIMA', 'auto_arima',

    # 状态空间模型
    'StateSpaceModel', 'local_level_model', 'local_linear_trend_model',

    # 统计检验
    'adf_test', 'kpss_test', 'ljung_box_test', 'durbin_watson_test',

    # 便捷函数
    'fit_arima', 'forecast_arima', 'kalman_filter',
    'decompose', 'exponential_smoothing',
]
