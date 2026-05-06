"""
HaLa 统计分析 - 回归分析

提供线性回归、多项式回归、非线性回归等功能。
"""

import numpy as np
from typing import Union, Tuple, Optional, Callable
from dataclasses import dataclass


@dataclass
class RegressionResult:
    """回归分析结果"""
    slope: float = None
    intercept: float = None
    coefficients: np.ndarray = None
    r_squared: float = None
    std_err: float = None
    pvalue: float = None
    residuals: np.ndarray = None

    def predict(self, x):
        """预测"""
        if self.coefficients is not None:
            return np.polyval(self.coefficients, x)
        return self.slope * np.asarray(x) + self.intercept


@dataclass
class _NativeLogisticRegressionModel:
    coefficients: np.ndarray
    intercept: float
    classes_: np.ndarray
    n_iter_: int
    converged_: bool

    def _linear_response(self, X):
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)
        return X @ self.coefficients + self.intercept

    def predict_proba(self, X):
        logits = self._linear_response(X)
        positive = 1.0 / (1.0 + np.exp(-np.clip(logits, -500.0, 500.0)))
        return np.column_stack([1.0 - positive, positive])

    def predict(self, X):
        indices = (self.predict_proba(X)[:, 1] >= 0.5).astype(int)
        return self.classes_[indices]

    def score(self, X, y):
        y = np.asarray(y)
        return float(np.mean(self.predict(X) == y))


def linregress(x, y) -> RegressionResult:
    """
    简单线性回归

    y = slope * x + intercept

    参数
    ----
    x : array_like
        自变量
    y : array_like
        因变量

    返回
    ----
    result : RegressionResult
        回归结果

    示例
    ----
    >>> x = [1, 2, 3, 4, 5]
    >>> y = [2.1, 3.9, 6.2, 7.8, 10.1]
    >>> result = linregress(x, y)
    >>> print(f"斜率: {result.slope:.4f}")
    >>> print(f"R²: {result.r_squared:.4f}")
    """
    x = np.asarray(x, dtype=float)
    y = np.asarray(y, dtype=float)
    n = len(x)

    x_mean = np.mean(x)
    y_mean = np.mean(y)
    ss_xx = np.sum((x - x_mean) ** 2)
    ss_xy = np.sum((x - x_mean) * (y - y_mean))

    slope = ss_xy / ss_xx
    intercept = y_mean - slope * x_mean

    y_pred = slope * x + intercept
    residuals = y - y_pred

    ss_res = np.sum(residuals ** 2)
    ss_tot = np.sum((y - y_mean) ** 2)
    r_squared = 1 - ss_res / ss_tot if ss_tot > 0 else 0.0

    # Standard error of slope
    if n > 2:
        se = np.sqrt(ss_res / (n - 2) / ss_xx)
    else:
        se = 0.0

    # p-value for slope (t-test)
    if se > 0:
        t_stat = slope / se
        # Approximate p-value using t-distribution (two-tailed)
        # Use the survival function approximation
        df = n - 2
        p_value = _t_pvalue(t_stat, df)
    else:
        p_value = 0.0

    return RegressionResult(
        slope=slope,
        intercept=intercept,
        coefficients=np.array([slope, intercept]),
        r_squared=r_squared,
        std_err=se,
        pvalue=p_value,
        residuals=residuals
    )


def _t_pvalue(t, df):
    """Approximate two-tailed p-value for t-distribution."""
    # Use regularized incomplete beta function approximation
    x = df / (df + t ** 2)
    # Simple approximation for large df
    if df > 100:
        from math import erfc, sqrt
        return erfc(abs(t) / sqrt(2))
    # Beta function approximation via series
    a = df / 2.0
    b = 0.5
    # I_x(a, b) approximation
    p = _betainc(a, b, x)
    return p


def _betainc(a, b, x):
    """Regularized incomplete beta function (simple continued fraction)."""
    from math import lgamma, exp
    if x < 0 or x > 1:
        return 0.0
    if x == 0 or x == 1:
        return x

    lbeta = lgamma(a + b) - lgamma(a) - lgamma(b)
    front = exp(lbeta + a * np.log(x) + b * np.log(1 - x)) / a

    # Lentz's continued fraction
    if x < (a + 1) / (a + b + 2):
        return front * _betacf(a, b, x)
    else:
        return 1.0 - exp(lbeta + a * np.log(x) + b * np.log(1 - x)) / b * _betacf(b, a, 1 - x)


def _betacf(a, b, x, max_iter=200, eps=1e-12):
    """Continued fraction for incomplete beta."""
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


def ols(X, y, add_constant: bool = True):
    """
    普通最小二乘回归 (OLS)

    参数
    ----
    X : array_like
        设计矩阵 (n_samples, n_features)
    y : array_like
        因变量
    add_constant : bool
        是否添加常数项

    返回
    ----
    result : OLSResult
        回归结果

    示例
    ----
    >>> X = [[1, 2], [2, 3], [3, 4], [4, 5]]
    >>> y = [3, 5, 7, 9]
    >>> result = ols(X, y)
    """
    X = np.asarray(X)
    y = np.asarray(y)

    if X.ndim == 1:
        X = X.reshape(-1, 1)

    if add_constant:
        X = np.column_stack([np.ones(len(X)), X])

    # 最小二乘求解
    coeffs, residuals, rank, s = np.linalg.lstsq(X, y, rcond=None)

    # 预测和残差
    y_pred = X @ coeffs
    resid = y - y_pred

    # R²
    ss_res = np.sum(resid ** 2)
    ss_tot = np.sum((y - np.mean(y)) ** 2)
    r_squared = 1 - ss_res / ss_tot if ss_tot > 0 else 0

    return RegressionResult(
        coefficients=coeffs,
        r_squared=r_squared,
        residuals=resid
    )


def wls(X, y, weights, add_constant: bool = True):
    """
    加权最小二乘回归 (WLS)

    参数
    ----
    X : array_like
        设计矩阵
    y : array_like
        因变量
    weights : array_like
        权重
    add_constant : bool
        是否添加常数项

    返回
    ----
    result : RegressionResult
        回归结果
    """
    X = np.asarray(X)
    y = np.asarray(y)
    weights = np.asarray(weights)

    if X.ndim == 1:
        X = X.reshape(-1, 1)

    if add_constant:
        X = np.column_stack([np.ones(len(X)), X])

    # 加权
    W = np.diag(np.sqrt(weights))
    X_w = W @ X
    y_w = W @ y

    # 最小二乘求解
    coeffs, _, _, _ = np.linalg.lstsq(X_w, y_w, rcond=None)

    # 预测和残差
    y_pred = X @ coeffs
    resid = y - y_pred

    # R²
    ss_res = np.sum(weights * resid ** 2)
    ss_tot = np.sum(weights * (y - np.average(y, weights=weights)) ** 2)
    r_squared = 1 - ss_res / ss_tot if ss_tot > 0 else 0

    return RegressionResult(
        coefficients=coeffs,
        r_squared=r_squared,
        residuals=resid
    )


def gls(X, y, sigma, add_constant: bool = True):
    """
    广义最小二乘回归 (GLS)

    参数
    ----
    X : array_like
        设计矩阵
    y : array_like
        因变量
    sigma : array_like
        误差协方差矩阵
    add_constant : bool
        是否添加常数项

    返回
    ----
    result : RegressionResult
        回归结果
    """
    X = np.asarray(X)
    y = np.asarray(y)
    sigma = np.asarray(sigma)

    if X.ndim == 1:
        X = X.reshape(-1, 1)

    if add_constant:
        X = np.column_stack([np.ones(len(X)), X])

    # 计算 sigma 的逆的 Cholesky 分解
    L = np.linalg.cholesky(sigma)
    L_inv = np.linalg.inv(L)

    # 变换
    X_t = L_inv @ X
    y_t = L_inv @ y

    # 最小二乘求解
    coeffs, _, _, _ = np.linalg.lstsq(X_t, y_t, rcond=None)

    # 预测和残差
    y_pred = X @ coeffs
    resid = y - y_pred

    return RegressionResult(
        coefficients=coeffs,
        residuals=resid
    )


# ============ 多项式回归 ============

def polyfit(x, y, deg: int, rcond: float = None, full: bool = False,
            w=None, cov: bool = False):
    """
    多项式拟合

    参数
    ----
    x : array_like
        自变量
    y : array_like
        因变量
    deg : int
        多项式次数
    rcond : float, optional
        相对条件数
    full : bool
        是否返回完整信息
    w : array_like, optional
        权重
    cov : bool
        是否返回协方差矩阵

    返回
    ----
    p : ndarray
        多项式系数（降幂排列）
    residuals, rank, singular_values, rcond : (如果 full=True)
    V : ndarray (如果 cov=True)
        协方差矩阵

    示例
    ----
    >>> x = [0, 1, 2, 3, 4]
    >>> y = [0, 1, 4, 9, 16]
    >>> p = polyfit(x, y, 2)  # 二次多项式
    >>> print(p)  # [1, 0, 0] 表示 y = x²
    """
    return np.polyfit(x, y, deg, rcond=rcond, full=full, w=w, cov=cov)


def polyval(p, x):
    """
    计算多项式值

    参数
    ----
    p : array_like
        多项式系数（降幂排列）
    x : array_like
        自变量

    返回
    ----
    y : ndarray
        多项式值

    示例
    ----
    >>> p = [1, 0, 0]  # x²
    >>> polyval(p, [0, 1, 2, 3])
    array([0, 1, 4, 9])
    """
    return np.polyval(p, x)


# ============ 非线性回归 ============

def curve_fit(f: Callable, xdata, ydata, p0=None, sigma=None,
              absolute_sigma: bool = False, bounds=(-np.inf, np.inf),
              maxfev: int = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    非线性最小二乘拟合

    参数
    ----
    f : callable
        模型函数 f(x, *params)
    xdata : array_like
        自变量数据
    ydata : array_like
        因变量数据
    p0 : array_like, optional
        参数初始值
    sigma : array_like, optional
        y 数据的标准差
    absolute_sigma : bool
        sigma 是否为绝对值
    bounds : tuple
        参数边界
    maxfev : int, optional
        最大函数评估次数

    返回
    ----
    popt : ndarray
        最优参数
    pcov : ndarray
        参数协方差矩阵

    示例
    ----
    >>> def exponential(x, a, b, c):
    ...     return a * np.exp(-b * x) + c
    >>> popt, pcov = curve_fit(exponential, xdata, ydata)
    """
    xdata = np.asarray(xdata, dtype=float)
    ydata = np.asarray(ydata, dtype=float)

    # Determine number of parameters
    if p0 is None:
        import inspect
        sig = inspect.signature(f)
        n_params = len(sig.parameters) - 1
        p0 = np.ones(n_params)
    else:
        p0 = np.asarray(p0, dtype=float)

    # Levenberg-Marquardt
    n = len(p0)
    params = p0.copy()
    lam = 1e-3
    nu = 2.0
    max_it = maxfev or 1000

    if sigma is not None:
        sigma = np.asarray(sigma, dtype=float)
        def residuals(p):
            return (f(xdata, *p) - ydata) / sigma
    else:
        def residuals(p):
            return f(xdata, *p) - ydata

    for it in range(max_it):
        r = residuals(params)
        cost = 0.5 * np.sum(r ** 2)

        # Finite difference Jacobian
        m = len(r)
        J = np.empty((m, n))
        eps = 1e-8
        for j in range(n):
            p_p = params.copy()
            p_p[j] += eps
            J[:, j] = (residuals(p_p) - r) / eps

        JtJ = J.T @ J
        Jtr = J.T @ r
        dx = np.linalg.solve(JtJ + lam * np.eye(n), -Jtr)

        # Apply bounds
        new_params = params + dx
        if bounds != (-np.inf, np.inf):
            lb, ub = bounds
            new_params = np.clip(new_params, lb, ub)

        r_new = residuals(new_params)
        cost_new = 0.5 * np.sum(r_new ** 2)

        if cost_new < cost:
            params = new_params
            lam /= nu
            if abs(cost - cost_new) < 1e-10 * cost:
                break
        else:
            lam *= nu

    # Covariance estimate
    r_final = residuals(params)
    J_final = np.empty((len(r_final), n))
    for j in range(n):
        p_p = params.copy()
        p_p[j] += eps
        J_final[:, j] = (residuals(p_p) - r_final) / eps

    try:
        JtJ_inv = np.linalg.inv(J_final.T @ J_final)
        s2 = np.sum(r_final ** 2) / max(len(ydata) - n, 1)
        pcov = JtJ_inv * s2
    except np.linalg.LinAlgError:
        pcov = np.full((n, n), np.inf)

    return params, pcov


# ============ 逻辑回归 ============

def logistic_regression(X, y, max_iter: int = 100, tol: float = 1e-4):
    """
    逻辑回归

    参数
    ----
    X : array_like
        特征矩阵 (n_samples, n_features)
    y : array_like
        二分类标签 (0 或 1)
    max_iter : int
        最大迭代次数
    tol : float
        收敛容差

    返回
    ----
    result : dict
        包含 coefficients, intercept, accuracy 等

    示例
    ----
    >>> X = [[1, 2], [2, 3], [3, 1], [4, 2]]
    >>> y = [0, 0, 1, 1]
    >>> result = logistic_regression(X, y)
    """
    try:
        from sklearn.linear_model import LogisticRegression as LR
        model = LR(max_iter=max_iter, tol=tol)
        model.fit(X, y)

        return {
            'coefficients': model.coef_.flatten(),
            'intercept': model.intercept_[0],
            'accuracy': model.score(X, y),
            'model': model
        }
    except ImportError:
        # 简单实现
        X = np.asarray(X)
        y = np.asarray(y)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n_samples, n_features = X.shape

        # 添加偏置
        X_b = np.column_stack([np.ones(n_samples), X])

        # 初始化参数
        theta = np.zeros(n_features + 1)

        def sigmoid(z):
            return 1 / (1 + np.exp(-np.clip(z, -500, 500)))

        # 梯度下降
        lr = 0.1
        for _ in range(max_iter):
            z = X_b @ theta
            h = sigmoid(z)
            gradient = X_b.T @ (h - y) / n_samples
            theta_new = theta - lr * gradient

            if np.linalg.norm(theta_new - theta) < tol:
                break
            theta = theta_new

        # 预测
        y_pred = (sigmoid(X_b @ theta) >= 0.5).astype(int)
        accuracy = np.mean(y_pred == y)

        return {
            'coefficients': theta[1:],
            'intercept': theta[0],
            'accuracy': accuracy,
        }


def logistic_regression(X, y, max_iter: int = 100, tol: float = 1e-4):
    """
    Native logistic regression without external runtime dependencies.
    """
    X = np.asarray(X, dtype=float)
    y = np.asarray(y)

    if X.ndim == 1:
        X = X.reshape(-1, 1)
    if X.ndim != 2:
        raise ValueError("X must be a 1D or 2D array")

    y = y.reshape(-1)
    if len(X) != len(y):
        raise ValueError("X and y must contain the same number of samples")

    classes = np.unique(y)
    if classes.size != 2:
        raise ValueError("logistic_regression requires exactly two classes")

    class_to_index = {label: idx for idx, label in enumerate(classes)}
    y01 = np.array([class_to_index[label] for label in y], dtype=float)

    n_samples, n_features = X.shape
    X_b = np.column_stack([np.ones(n_samples), X])
    theta = np.zeros(n_features + 1, dtype=float)
    ridge = 1e-8
    converged = False
    n_iter = 0

    def sigmoid(z):
        return 1.0 / (1.0 + np.exp(-np.clip(z, -500.0, 500.0)))

    def neg_log_likelihood(beta):
        logits = X_b @ beta
        return float(
            np.mean(np.logaddexp(0.0, logits) - y01 * logits)
            + 0.5 * ridge * np.sum(beta[1:] ** 2)
        )

    for iteration in range(max_iter):
        logits = X_b @ theta
        probs = sigmoid(logits)
        weights = np.clip(probs * (1.0 - probs), 1e-9, None)

        gradient = (X_b.T @ (probs - y01)) / n_samples
        gradient[1:] += ridge * theta[1:]

        hessian = (X_b.T * weights) @ X_b / n_samples
        hessian[1:, 1:] += ridge * np.eye(n_features)

        try:
            step = np.linalg.solve(hessian, gradient)
        except np.linalg.LinAlgError:
            step, _, _, _ = np.linalg.lstsq(hessian, gradient, rcond=None)

        previous_loss = neg_log_likelihood(theta)
        step_scale = 1.0
        theta_new = theta - step
        new_loss = neg_log_likelihood(theta_new)
        while new_loss > previous_loss and step_scale > 1e-6:
            step_scale *= 0.5
            theta_new = theta - step_scale * step
            new_loss = neg_log_likelihood(theta_new)

        n_iter = iteration + 1
        if np.linalg.norm(theta_new - theta, ord=np.inf) < tol:
            theta = theta_new
            converged = True
            break
        theta = theta_new

    model = _NativeLogisticRegressionModel(
        coefficients=theta[1:].copy(),
        intercept=float(theta[0]),
        classes_=classes.copy(),
        n_iter_=n_iter,
        converged_=converged,
    )

    return {
        'coefficients': model.coefficients,
        'intercept': model.intercept,
        'accuracy': model.score(X, y),
        'model': model,
        'classes': model.classes_,
        'n_iter': model.n_iter_,
        'converged': model.converged_,
    }
