"""
Finance Time Series Module

Return computation, volatility estimation (rolling, EWMA, GARCH, EGARCH, GJR-GARCH),
autocorrelation, stationarity tests (ADF, KPSS), cointegration (Engle-Granger, Johansen),
regime switching (Hamilton filter), Hurst exponent.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Dict, Optional, List


# ====================== Returns ======================

def returns(prices: np.ndarray, method: str = 'log') -> np.ndarray:
    """
    Compute return series from prices.

    Parameters
    ----------
    prices : array-like, shape (T,)
    method : 'log' (continuous) or 'simple' (discrete)

    Returns
    -------
    r : ndarray, shape (T-1,)
    """
    prices = np.asarray(prices, dtype=float)
    if method == 'log':
        return np.diff(np.log(prices))
    return np.diff(prices) / prices[:-1]


def cumulative_returns(returns_arr: np.ndarray) -> np.ndarray:
    """
    Compute cumulative return series (wealth index starting at 1).

    Returns
    -------
    cum : ndarray, shape (T+1,)
    """
    r = np.asarray(returns_arr, dtype=float)
    return np.concatenate([[1.0], np.cumprod(1.0 + r)])


# ====================== Volatility ======================

def volatility(returns_arr: np.ndarray, window: int = 252,
               method: str = 'ewma', **kwargs) -> np.ndarray:
    """
    Rolling volatility estimate.

    Parameters
    ----------
    returns_arr : array-like, shape (T,)
    window      : lookback window (used for 'rolling'; ignored for 'ewma')
    method      : 'rolling' or 'ewma'

    Returns
    -------
    vol : ndarray, shape (T,)
    """
    r = np.asarray(returns_arr, dtype=float)
    n = len(r)
    if method == 'rolling':
        vol = np.full(n, np.nan)
        for i in range(window - 1, n):
            vol[i] = np.std(r[i - window + 1:i + 1], ddof=1)
        return vol * np.sqrt(252)
    if method == 'ewma':
        lam = kwargs.get('lambda_', 0.94)
        return ewma_volatility(r, lambda_=lam)
    raise ValueError(f"Unknown method: {method}")


# ====================== EWMA Volatility ======================

def ewma_volatility(returns_arr: np.ndarray, lambda_: float = 0.94) -> np.ndarray:
    """
    EWMA (RiskMetrics) volatility series.

    Parameters
    ----------
    lambda_ : decay factor (default 0.94 for daily)

    Returns
    -------
    vol : ndarray, shape (T,) -- annualised volatility
    """
    r = np.asarray(returns_arr, dtype=float)
    n = len(r)
    var = np.zeros(n)
    var[0] = r[0] ** 2
    for t in range(1, n):
        var[t] = lambda_ * var[t - 1] + (1.0 - lambda_) * r[t] ** 2
    return np.sqrt(var) * np.sqrt(252)


def ewma_covariance(returns_matrix: np.ndarray,
                    lambda_: float = 0.94) -> np.ndarray:
    """
    EWMA covariance matrix (final estimate).

    Parameters
    ----------
    returns_matrix : array-like, shape (T, n)

    Returns
    -------
    cov : ndarray, shape (n, n)
    """
    X = np.asarray(returns_matrix, dtype=float)
    T, n = X.shape
    X = X - X.mean(axis=0)
    cov = np.zeros((n, n))
    for t in range(T):
        cov = lambda_ * cov + (1.0 - lambda_) * np.outer(X[t], X[t])
    return cov


# ====================== GARCH(p,q) ======================

def garch(returns_arr: np.ndarray, p: int = 1, q: int = 1,
          max_iter: int = 200, tol: float = 1e-6) -> Dict:
    """
    Fit a GARCH(p, q) model by quasi-maximum-likelihood.

    sigma^2_t = omega + sum_i alpha_i * r^2_{t-i} + sum_j beta_j * sigma^2_{t-j}

    Parameters
    ----------
    returns_arr : array-like, shape (T,)
    p : int -- GARCH order (lagged variances)
    q : int -- ARCH order (lagged squared returns)

    Returns
    -------
    dict with omega, alpha (array), beta (array), sigma2 (conditional variance),
         loglik (log-likelihood)
    """
    r = np.asarray(returns_arr, dtype=float)
    n = len(r)
    r2 = r ** 2
    var_r = np.var(r)
    # Initial parameters
    omega = var_r * 0.05
    alpha = np.full(q, 0.05)
    beta_arr = np.full(p, 0.90 / p)
    sigma2 = np.full(n, var_r)
    for iteration in range(max_iter):
        # Forward pass: compute conditional variance
        for t in range(max(p, q), n):
            s2 = omega
            for i in range(q):
                s2 += alpha[i] * r2[t - i - 1]
            for j in range(p):
                s2 += beta_arr[j] * sigma2[t - j - 1]
            sigma2[t] = max(s2, 1e-12)
        # Log-likelihood (Gaussian)
        ll = -0.5 * np.sum(np.log(sigma2[max(p, q):]) +
                           r2[max(p, q):] / sigma2[max(p, q):])
        # Simple gradient step (numerical)
        eps = 1e-7
        grad_omega = _garch_grad(r2, sigma2, omega, alpha, beta_arr, p, q, n, 'omega', eps)
        omega_new = omega + 1e-5 * grad_omega
        omega_new = max(omega_new, 1e-10)
        grad_alpha = np.zeros(q)
        for i in range(q):
            grad_alpha[i] = _garch_grad(r2, sigma2, omega, alpha, beta_arr, p, q, n, ('alpha', i), eps)
        alpha_new = alpha + 1e-5 * grad_alpha
        alpha_new = np.clip(alpha_new, 1e-6, 0.5)
        grad_beta = np.zeros(p)
        for j in range(p):
            grad_beta[j] = _garch_grad(r2, sigma2, omega, alpha, beta_arr, p, q, n, ('beta', j), eps)
        beta_new = beta_arr + 1e-5 * grad_beta
        beta_new = np.clip(beta_new, 1e-6, 0.999)
        # Ensure stationarity
        total = np.sum(alpha_new) + np.sum(beta_new)
        if total >= 0.999:
            scale = 0.998 / total
            alpha_new *= scale
            beta_new *= scale
        if (np.max(np.abs(alpha_new - alpha)) < tol and
                np.max(np.abs(beta_new - beta_arr)) < tol):
            alpha, beta_arr, omega = alpha_new, beta_new, omega_new
            break
        alpha, beta_arr, omega = alpha_new, beta_new, omega_new
    # Final forward pass
    for t in range(max(p, q), n):
        s2 = omega
        for i in range(q):
            s2 += alpha[i] * r2[t - i - 1]
        for j in range(p):
            s2 += beta_arr[j] * sigma2[t - j - 1]
        sigma2[t] = max(s2, 1e-12)
    ll = -0.5 * np.sum(np.log(sigma2[max(p, q):]) +
                        r2[max(p, q):] / sigma2[max(p, q):])
    return dict(omega=float(omega), alpha=alpha, beta=beta_arr,
                sigma2=sigma2, loglik=float(ll))


def _garch_grad(r2, sigma2, omega, alpha, beta_arr, p, q, n, param, eps):
    """Numerical gradient of GARCH log-likelihood w.r.t. one parameter."""
    def _ll(om, al, be):
        s2 = sigma2.copy()
        for t in range(max(p, q), n):
            v = om
            for i in range(q):
                v += al[i] * r2[t - i - 1]
            for j in range(p):
                v += be[j] * s2[t - j - 1]
            s2[t] = max(v, 1e-12)
        return -0.5 * np.sum(np.log(s2[max(p, q):]) + r2[max(p, q):] / s2[max(p, q):])
    ll0 = _ll(omega, alpha, beta_arr)
    if param == 'omega':
        ll1 = _ll(omega + eps, alpha, beta_arr)
    elif param[0] == 'alpha':
        a2 = alpha.copy()
        a2[param[1]] += eps
        ll1 = _ll(omega, a2, beta_arr)
    else:
        b2 = beta_arr.copy()
        b2[param[1]] += eps
        ll1 = _ll(omega, alpha, b2)
    return (ll1 - ll0) / eps


# ====================== GARCH Forecasting ======================

def garch_forecast(garch_result: Dict, n_ahead: int = 10) -> np.ndarray:
    """
    Forecast conditional variance from a fitted GARCH model.

    Parameters
    ----------
    garch_result : dict from garch() function
    n_ahead      : number of steps to forecast

    Returns
    -------
    forecast : ndarray, shape (n_ahead,)
    """
    omega = garch_result['omega']
    alpha = garch_result['alpha']
    beta = garch_result['beta']
    sigma2 = garch_result['sigma2']
    persistence = np.sum(alpha) + np.sum(beta)
    unconditional_var = omega / (1.0 - persistence) if persistence < 1.0 else sigma2[-1]
    forecast = np.zeros(n_ahead)
    last_sigma2 = sigma2[-1]
    last_r2 = sigma2[-1]  # approximate
    for h in range(n_ahead):
        if h == 0:
            forecast[h] = omega + np.sum(alpha) * last_r2 + np.sum(beta) * last_sigma2
        else:
            forecast[h] = omega + persistence * forecast[h - 1]
    return forecast


def garch_simulate(omega: float, alpha: np.ndarray, beta: np.ndarray,
                   n_obs: int = 1000, n_burnin: int = 200) -> Tuple[np.ndarray, np.ndarray]:
    """
    Simulate returns from a GARCH(p,q) model.

    Returns
    -------
    returns, sigma2 : ndarray, shape (n_obs,)
    """
    alpha = np.asarray(alpha, dtype=float)
    beta = np.asarray(beta, dtype=float)
    q = len(alpha)
    p = len(beta)
    total = n_obs + n_burnin
    persistence = np.sum(alpha) + np.sum(beta)
    uncond_var = omega / (1.0 - persistence) if persistence < 1.0 else omega / 0.01
    r = np.zeros(total)
    s2 = np.full(total, uncond_var)
    z = np.random.randn(total)
    for t in range(max(p, q), total):
        s2[t] = omega
        for i in range(q):
            s2[t] += alpha[i] * r[t - i - 1] ** 2
        for j in range(p):
            s2[t] += beta[j] * s2[t - j - 1]
        s2[t] = max(s2[t], 1e-12)
        r[t] = z[t] * np.sqrt(s2[t])
    return r[n_burnin:], s2[n_burnin:]


# ====================== EGARCH ======================

def egarch(returns_arr: np.ndarray, max_iter: int = 200,
           tol: float = 1e-6) -> Dict:
    """
    Fit an EGARCH(1,1) model by quasi-maximum-likelihood.

    log(sigma^2_t) = omega + alpha * (|z_{t-1}| - E|z|) + gamma * z_{t-1}
                     + beta * log(sigma^2_{t-1})

    where z_t = r_t / sigma_t. The gamma term captures leverage effects.

    Returns
    -------
    dict with omega, alpha, beta, gamma, sigma2, loglik
    """
    r = np.asarray(returns_arr, dtype=float)
    n = len(r)
    var_r = np.var(r)
    # Initial parameters
    omega = np.log(var_r) * 0.05
    alpha_val = 0.1
    beta_val = 0.85
    gamma_val = -0.05  # leverage effect
    E_abs_z = np.sqrt(2.0 / np.pi)  # E[|z|] for standard normal
    log_sigma2 = np.full(n, np.log(var_r))
    sigma2 = np.full(n, var_r)
    best_ll = -np.inf
    best_params = (omega, alpha_val, beta_val, gamma_val)
    lr = 1e-5
    for iteration in range(max_iter):
        # Forward pass
        for t in range(1, n):
            z_prev = r[t - 1] / (np.sqrt(sigma2[t - 1]) + 1e-15)
            log_sigma2[t] = (omega + alpha_val * (abs(z_prev) - E_abs_z)
                             + gamma_val * z_prev + beta_val * log_sigma2[t - 1])
            log_sigma2[t] = np.clip(log_sigma2[t], -20, 20)
            sigma2[t] = np.exp(log_sigma2[t])
        # Log-likelihood
        ll = -0.5 * np.sum(log_sigma2[1:] + r[1:] ** 2 / sigma2[1:])
        if ll > best_ll:
            best_ll = ll
            best_params = (omega, alpha_val, beta_val, gamma_val)
        # Numerical gradient
        eps = 1e-7
        params = [omega, alpha_val, beta_val, gamma_val]
        grads = []
        for pidx in range(4):
            p_up = params.copy()
            p_up[pidx] += eps
            ls2_up = np.full(n, np.log(var_r))
            s2_up = np.full(n, var_r)
            for t in range(1, n):
                z_prev = r[t - 1] / (np.sqrt(s2_up[t - 1]) + 1e-15)
                ls2_up[t] = (p_up[0] + p_up[1] * (abs(z_prev) - E_abs_z)
                             + p_up[3] * z_prev + p_up[2] * ls2_up[t - 1])
                ls2_up[t] = np.clip(ls2_up[t], -20, 20)
                s2_up[t] = np.exp(ls2_up[t])
            ll_up = -0.5 * np.sum(ls2_up[1:] + r[1:] ** 2 / s2_up[1:])
            grads.append((ll_up - ll) / eps)
        omega += lr * grads[0]
        alpha_val += lr * grads[1]
        beta_val += lr * grads[2]
        gamma_val += lr * grads[3]
        alpha_val = np.clip(alpha_val, 0.001, 0.5)
        beta_val = np.clip(beta_val, 0.5, 0.999)
    omega, alpha_val, beta_val, gamma_val = best_params
    # Final pass
    for t in range(1, n):
        z_prev = r[t - 1] / (np.sqrt(sigma2[t - 1]) + 1e-15)
        log_sigma2[t] = (omega + alpha_val * (abs(z_prev) - E_abs_z)
                         + gamma_val * z_prev + beta_val * log_sigma2[t - 1])
        log_sigma2[t] = np.clip(log_sigma2[t], -20, 20)
        sigma2[t] = np.exp(log_sigma2[t])
    ll = -0.5 * np.sum(log_sigma2[1:] + r[1:] ** 2 / sigma2[1:])
    return dict(omega=float(omega), alpha=float(alpha_val),
                beta=float(beta_val), gamma=float(gamma_val),
                sigma2=sigma2, loglik=float(ll))


# ====================== GJR-GARCH ======================

def gjr_garch(returns_arr: np.ndarray, max_iter: int = 200,
              tol: float = 1e-6) -> Dict:
    """
    Fit a GJR-GARCH(1,1) model (Glosten-Jagannathan-Runkle).

    sigma^2_t = omega + alpha * r^2_{t-1} + gamma * r^2_{t-1} * I(r_{t-1}<0)
               + beta * sigma^2_{t-1}

    The gamma term captures the asymmetric (leverage) effect.

    Returns
    -------
    dict with omega, alpha, beta, gamma, sigma2, loglik
    """
    r = np.asarray(returns_arr, dtype=float)
    n = len(r)
    r2 = r ** 2
    var_r = np.var(r)
    omega = var_r * 0.05
    alpha_val = 0.05
    beta_val = 0.85
    gamma_val = 0.05
    sigma2 = np.full(n, var_r)
    indicator = (r < 0).astype(float)
    for iteration in range(max_iter):
        for t in range(1, n):
            sigma2[t] = (omega + alpha_val * r2[t - 1]
                         + gamma_val * r2[t - 1] * indicator[t - 1]
                         + beta_val * sigma2[t - 1])
            sigma2[t] = max(sigma2[t], 1e-12)
        ll = -0.5 * np.sum(np.log(sigma2[1:]) + r2[1:] / sigma2[1:])
        eps = 1e-7
        # Numerical gradients
        def _ll_gjr(om, al, be, ga):
            s2 = np.full(n, var_r)
            for t in range(1, n):
                s2[t] = om + al * r2[t-1] + ga * r2[t-1] * indicator[t-1] + be * s2[t-1]
                s2[t] = max(s2[t], 1e-12)
            return -0.5 * np.sum(np.log(s2[1:]) + r2[1:] / s2[1:])
        g_om = (_ll_gjr(omega+eps, alpha_val, beta_val, gamma_val) - ll) / eps
        g_al = (_ll_gjr(omega, alpha_val+eps, beta_val, gamma_val) - ll) / eps
        g_be = (_ll_gjr(omega, alpha_val, beta_val+eps, gamma_val) - ll) / eps
        g_ga = (_ll_gjr(omega, alpha_val, beta_val, gamma_val+eps) - ll) / eps
        lr = 1e-5
        omega_new = max(omega + lr * g_om, 1e-10)
        alpha_new = np.clip(alpha_val + lr * g_al, 1e-6, 0.5)
        beta_new = np.clip(beta_val + lr * g_be, 1e-6, 0.999)
        gamma_new = np.clip(gamma_val + lr * g_ga, 0.0, 0.5)
        total = alpha_new + beta_new + 0.5 * gamma_new
        if total >= 0.999:
            scale = 0.998 / total
            alpha_new *= scale
            beta_new *= scale
            gamma_new *= scale
        if (abs(alpha_new - alpha_val) < tol and abs(beta_new - beta_val) < tol):
            omega, alpha_val, beta_val, gamma_val = omega_new, alpha_new, beta_new, gamma_new
            break
        omega, alpha_val, beta_val, gamma_val = omega_new, alpha_new, beta_new, gamma_new
    # Final pass
    for t in range(1, n):
        sigma2[t] = (omega + alpha_val * r2[t-1]
                     + gamma_val * r2[t-1] * indicator[t-1]
                     + beta_val * sigma2[t-1])
        sigma2[t] = max(sigma2[t], 1e-12)
    ll = -0.5 * np.sum(np.log(sigma2[1:]) + r2[1:] / sigma2[1:])
    return dict(omega=float(omega), alpha=float(alpha_val),
                beta=float(beta_val), gamma=float(gamma_val),
                sigma2=sigma2, loglik=float(ll))


# ====================== Autocorrelation ======================

def autocorrelation(x: np.ndarray, max_lag: int = 40) -> np.ndarray:
    """
    Sample autocorrelation function (ACF).

    Parameters
    ----------
    x       : array-like, shape (T,)
    max_lag : maximum lag to compute

    Returns
    -------
    acf : ndarray, shape (max_lag+1,) -- acf[0]=1.0
    """
    x = np.asarray(x, dtype=float)
    n = len(x)
    x_demean = x - np.mean(x)
    var = np.sum(x_demean ** 2) / n
    if var < 1e-15:
        return np.zeros(max_lag + 1)
    acf = np.zeros(max_lag + 1)
    for k in range(max_lag + 1):
        if k == 0:
            acf[k] = 1.0
        else:
            acf[k] = np.sum(x_demean[:n - k] * x_demean[k:]) / (n * var)
    return acf


def partial_autocorrelation(x: np.ndarray, max_lag: int = 40) -> np.ndarray:
    """
    Sample partial autocorrelation function (PACF) via Durbin-Levinson recursion.

    Parameters
    ----------
    x       : array-like, shape (T,)
    max_lag : maximum lag to compute

    Returns
    -------
    pacf : ndarray, shape (max_lag+1,) -- pacf[0]=1.0
    """
    acf_vals = autocorrelation(x, max_lag)
    pacf = np.zeros(max_lag + 1)
    pacf[0] = 1.0
    if max_lag == 0:
        return pacf
    # Durbin-Levinson algorithm
    phi = np.zeros((max_lag + 1, max_lag + 1))
    phi[1, 1] = acf_vals[1]
    pacf[1] = acf_vals[1]
    for k in range(2, max_lag + 1):
        num = acf_vals[k]
        for j in range(1, k):
            num -= phi[k - 1, j] * acf_vals[k - j]
        denom = 1.0
        for j in range(1, k):
            denom -= phi[k - 1, j] * acf_vals[j]
        if abs(denom) < 1e-15:
            break
        phi[k, k] = num / denom
        pacf[k] = phi[k, k]
        for j in range(1, k):
            phi[k, j] = phi[k - 1, j] - phi[k, k] * phi[k - 1, k - j]
    return pacf


def ljung_box(x: np.ndarray, max_lag: int = 20) -> Dict:
    """
    Ljung-Box test for autocorrelation.

    Tests H0: the data are independently distributed (no autocorrelation)
    vs H1: the data exhibit serial correlation.

    Parameters
    ----------
    x       : array-like, shape (T,)
    max_lag : number of lags to include in the test

    Returns
    -------
    dict with statistic, p_value (approximate), lags
    """
    x = np.asarray(x, dtype=float)
    n = len(x)
    acf_vals = autocorrelation(x, max_lag)
    Q = 0.0
    for k in range(1, max_lag + 1):
        Q += acf_vals[k] ** 2 / (n - k)
    Q *= n * (n + 2)
    # Approximate p-value using chi-squared distribution
    # Using Wilson-Hilferty approximation for chi-squared CDF
    df = max_lag
    if df <= 0:
        return dict(statistic=float(Q), p_value=1.0, lags=max_lag)
    z = ((Q / df) ** (1.0 / 3.0) - (1.0 - 2.0 / (9.0 * df))) / np.sqrt(2.0 / (9.0 * df))
    # Standard normal CDF approximation
    t = 1.0 / (1.0 + 0.2316419 * abs(z))
    d = 0.3989422804014327  # 1/sqrt(2*pi)
    p_norm = 1.0 - d * np.exp(-z * z / 2.0) * t * (
        0.319381530 + t * (-0.356563782 + t * (
            1.781477937 + t * (-1.821255978 + t * 1.330274429))))
    if z < 0:
        p_norm = 1.0 - p_norm
    p_value = 1.0 - p_norm
    return dict(statistic=float(Q), p_value=float(max(p_value, 0.0)), lags=max_lag)


# ====================== Stationarity Tests ======================

def adf_test(x: np.ndarray, max_lags: Optional[int] = None,
             trend: str = 'c') -> Dict:
    """
    Augmented Dickey-Fuller test for unit root.

    Tests H0: unit root exists (non-stationary)
    vs H1: the series is stationary.

    The regression is:
        delta_y_t = alpha + beta*t + gamma*y_{t-1} + sum_i delta_i * delta_y_{t-i} + eps_t

    Parameters
    ----------
    x        : array-like, shape (T,)
    max_lags : maximum number of lagged differences (default: int(12*(T/100)^{1/4}))
    trend    : 'n' (none), 'c' (constant), 'ct' (constant + trend)

    Returns
    -------
    dict with adf_stat, p_value (approximate), lags_used, trend
    """
    y = np.asarray(x, dtype=float)
    n = len(y)
    if max_lags is None:
        max_lags = int(np.floor(12.0 * (n / 100.0) ** 0.25))
    max_lags = min(max_lags, n // 3)
    dy = np.diff(y)
    # Build regression matrix
    best_aic = np.inf
    best_result = None
    for nlags in range(0, max_lags + 1):
        start = nlags + 1
        nobs = n - start
        if nobs < 10:
            continue
        # Dependent variable: dy[start-1:]
        dep = dy[start - 1:]
        # Regressors: y_{t-1}, lagged dy, optional constant/trend
        cols = []
        if trend in ('c', 'ct'):
            cols.append(np.ones(nobs))  # constant
        if trend == 'ct':
            cols.append(np.arange(start, start + nobs, dtype=float))  # trend
        cols.append(y[start - 1:start - 1 + nobs])  # y_{t-1}
        gamma_idx = len(cols) - 1
        for lag in range(1, nlags + 1):
            cols.append(dy[start - 1 - lag:start - 1 - lag + nobs])
        X = np.column_stack(cols)
        # OLS: beta = (X^T X)^{-1} X^T y
        try:
            XtX = X.T @ X
            XtX += np.eye(XtX.shape[0]) * 1e-10  # regularize
            Xty = X.T @ dep
            beta_hat = np.linalg.solve(XtX, Xty)
            resid = dep - X @ beta_hat
            sse = np.sum(resid ** 2)
            k = X.shape[1]
            sigma2 = sse / (nobs - k)
            # Standard errors
            cov_beta = sigma2 * np.linalg.inv(XtX)
            se = np.sqrt(np.diag(cov_beta))
            gamma_hat = beta_hat[gamma_idx]
            gamma_se = se[gamma_idx]
            adf_stat = gamma_hat / gamma_se if gamma_se > 1e-15 else 0.0
            aic = nobs * np.log(sse / nobs + 1e-15) + 2.0 * k
            if aic < best_aic:
                best_aic = aic
                best_result = (adf_stat, nlags)
        except np.linalg.LinAlgError:
            continue
    if best_result is None:
        return dict(adf_stat=0.0, p_value=1.0, lags_used=0, trend=trend)
    adf_stat, lags_used = best_result
    # Approximate p-value using MacKinnon critical values (interpolated)
    p_value = _adf_pvalue(adf_stat, trend, n)
    return dict(adf_stat=float(adf_stat), p_value=float(p_value),
                lags_used=lags_used, trend=trend)


def _adf_pvalue(stat: float, trend: str, nobs: int) -> float:
    """
    Approximate ADF p-value using MacKinnon (1994, 2010) response surface.

    Uses interpolation of critical values at 1%, 5%, 10% significance.
    """
    # Critical values for different trends (asymptotic)
    if trend == 'n':
        cv = {0.01: -2.58, 0.05: -1.95, 0.10: -1.62}
    elif trend == 'c':
        cv = {0.01: -3.43, 0.05: -2.86, 0.10: -2.57}
    else:  # ct
        cv = {0.01: -3.96, 0.05: -3.41, 0.10: -3.13}
    # Finite sample adjustment
    if nobs < 500:
        adj = 1.0 / nobs
        cv = {k: v - adj * 2.0 for k, v in cv.items()}
    # Interpolate p-value
    if stat <= cv[0.01]:
        return 0.005
    elif stat <= cv[0.05]:
        frac = (stat - cv[0.01]) / (cv[0.05] - cv[0.01])
        return 0.01 + frac * 0.04
    elif stat <= cv[0.10]:
        frac = (stat - cv[0.05]) / (cv[0.10] - cv[0.05])
        return 0.05 + frac * 0.05
    else:
        # Extrapolate beyond 10%
        frac = (stat - cv[0.10]) / abs(cv[0.10])
        return min(0.10 + frac * 0.40, 1.0)


def kpss_test(x: np.ndarray, trend: str = 'c',
              max_lags: Optional[int] = None) -> Dict:
    """
    KPSS test for stationarity.

    Tests H0: the series is stationary (trend-stationary if trend="ct")
    vs H1: the series has a unit root.

    Uses the Bartlett kernel for long-run variance estimation.

    Parameters
    ----------
    x        : array-like, shape (T,)
    trend    : 'c' (level stationarity) or 'ct' (trend stationarity)
    max_lags : bandwidth for Bartlett kernel (default: int(12*(T/100)^{1/4}))

    Returns
    -------
    dict with kpss_stat, p_value (approximate), lags_used, trend
    """
    y = np.asarray(x, dtype=float)
    n = len(y)
    if max_lags is None:
        max_lags = int(np.floor(12.0 * (n / 100.0) ** 0.25))
    # Detrend
    if trend == 'ct':
        t_arr = np.arange(n, dtype=float)
        X = np.column_stack([np.ones(n), t_arr])
    else:
        X = np.ones((n, 1))
    beta_hat = np.linalg.lstsq(X, y, rcond=None)[0]
    resid = y - X @ beta_hat
    # Partial sums of residuals
    S = np.cumsum(resid)
    # Long-run variance estimate (Bartlett kernel)
    s2 = np.sum(resid ** 2) / n
    for lag in range(1, max_lags + 1):
        weight = 1.0 - lag / (max_lags + 1.0)
        gamma_lag = np.sum(resid[:n - lag] * resid[lag:]) / n
        s2 += 2.0 * weight * gamma_lag
    s2 = max(s2, 1e-15)
    # KPSS statistic
    kpss_stat = np.sum(S ** 2) / (n ** 2 * s2)
    # Approximate p-value
    if trend == 'ct':
        cv = {0.10: 0.119, 0.05: 0.146, 0.025: 0.176, 0.01: 0.216}
    else:
        cv = {0.10: 0.347, 0.05: 0.463, 0.025: 0.574, 0.01: 0.739}
    if kpss_stat < cv[0.10]:
        p_value = 0.10  # > 0.10
    elif kpss_stat < cv[0.05]:
        frac = (kpss_stat - cv[0.10]) / (cv[0.05] - cv[0.10])
        p_value = 0.10 - frac * 0.05
    elif kpss_stat < cv[0.025]:
        frac = (kpss_stat - cv[0.05]) / (cv[0.025] - cv[0.05])
        p_value = 0.05 - frac * 0.025
    elif kpss_stat < cv[0.01]:
        frac = (kpss_stat - cv[0.025]) / (cv[0.01] - cv[0.025])
        p_value = 0.025 - frac * 0.015
    else:
        p_value = 0.01
    return dict(kpss_stat=float(kpss_stat), p_value=float(p_value),
                lags_used=max_lags, trend=trend)


# ====================== Cointegration ======================

def cointegration_test(y1: np.ndarray, y2: np.ndarray,
                      trend: str = 'c') -> Dict:
    """
    Engle-Granger two-step cointegration test.

    Step 1: Regress y1 on y2 (and optional constant/trend).
    Step 2: Test residuals for unit root using ADF.

    Parameters
    ----------
    y1, y2 : array-like, shape (T,)
    trend  : 'n', 'c', or 'ct'

    Returns
    -------
    dict with adf_stat, p_value, cointegrating_vector, residuals
    """
    y1 = np.asarray(y1, dtype=float)
    y2 = np.asarray(y2, dtype=float)
    n = len(y1)
    if trend == 'c':
        X = np.column_stack([np.ones(n), y2])
    elif trend == 'ct':
        X = np.column_stack([np.ones(n), np.arange(n, dtype=float), y2])
    else:
        X = y2.reshape(-1, 1)
    beta_hat = np.linalg.lstsq(X, y1, rcond=None)[0]
    residuals = y1 - X @ beta_hat
    adf_result = adf_test(residuals, trend='n')
    if trend == 'c':
        coint_vec = np.array([1.0, -beta_hat[1]])
    elif trend == 'ct':
        coint_vec = np.array([1.0, -beta_hat[2]])
    else:
        coint_vec = np.array([1.0, -beta_hat[0]])
    return dict(adf_stat=adf_result['adf_stat'],
                p_value=adf_result['p_value'],
                cointegrating_vector=coint_vec,
                residuals=residuals)


def johansen_cointegration(data: np.ndarray, max_lags: int = 1,
                          det_order: int = 0) -> Dict:
    """
    Johansen cointegration test (trace and max-eigenvalue).

    Tests for cointegrating relationships among multiple time series
    using the VECM representation.

    Parameters
    ----------
    data      : array-like, shape (T, n) -- n time series
    max_lags  : number of lagged differences in VECM
    det_order : -1 (no deterministic), 0 (constant), 1 (trend)

    Returns
    -------
    dict with trace_stats, max_eigen_stats, eigenvalues, eigenvectors,
         critical_values_trace, critical_values_max
    """
    Y = np.asarray(data, dtype=float)
    T, n = Y.shape
    dY = np.diff(Y, axis=0)
    T1 = T - max_lags - 1
    if T1 < n + 5:
        raise ValueError("Insufficient observations for Johansen test")
    dep = dY[max_lags:]
    Y_lag = Y[max_lags:max_lags + T1]
    Z_list = []
    if det_order >= 0:
        Z_list.append(np.ones((T1, 1)))
    if det_order >= 1:
        Z_list.append(np.arange(T1, dtype=float).reshape(-1, 1))
    for lag in range(1, max_lags + 1):
        Z_list.append(dY[max_lags - lag:max_lags - lag + T1])
    if len(Z_list) > 0:
        Z = np.column_stack(Z_list)
        M = np.eye(T1) - Z @ np.linalg.lstsq(Z, np.eye(T1), rcond=None)[0]
        R0 = M @ dep
        R1 = M @ Y_lag
    else:
        R0 = dep
        R1 = Y_lag
    S00 = R0.T @ R0 / T1
    S01 = R0.T @ R1 / T1
    S10 = R1.T @ R0 / T1
    S11 = R1.T @ R1 / T1
    S11_inv = np.linalg.inv(S11 + np.eye(n) * 1e-10)
    S00_inv = np.linalg.inv(S00 + np.eye(n) * 1e-10)
    M_mat = S11_inv @ S10 @ S00_inv @ S01
    eigenvalues, eigenvectors = np.linalg.eig(M_mat)
    idx = np.argsort(-eigenvalues.real)
    eigenvalues = eigenvalues.real[idx]
    eigenvalues = np.clip(eigenvalues, 0, 1 - 1e-10)
    eigenvectors = eigenvectors.real[:, idx]
    trace_stats = np.zeros(n)
    max_eigen_stats = np.zeros(n)
    for r in range(n):
        trace_stats[r] = -T1 * np.sum(np.log(1.0 - eigenvalues[r:]))
        max_eigen_stats[r] = -T1 * np.log(1.0 - eigenvalues[r])
    cv_trace_5 = _johansen_cv_trace(n)
    cv_max_5 = _johansen_cv_max(n)
    return dict(trace_stats=trace_stats, max_eigen_stats=max_eigen_stats,
                eigenvalues=eigenvalues, eigenvectors=eigenvectors,
                critical_values_trace=cv_trace_5,
                critical_values_max=cv_max_5)


def _johansen_cv_trace(n: int) -> np.ndarray:
    """Approximate 5%% critical values for Johansen trace test."""
    tables = {
        1: np.array([3.84]),
        2: np.array([15.41, 3.84]),
        3: np.array([29.68, 15.41, 3.84]),
        4: np.array([47.21, 29.68, 15.41, 3.84]),
        5: np.array([68.52, 47.21, 29.68, 15.41, 3.84]),
        6: np.array([94.15, 68.52, 47.21, 29.68, 15.41, 3.84]),
    }
    if n in tables:
        return tables[n]
    return np.full(n, 3.84)


def _johansen_cv_max(n: int) -> np.ndarray:
    """Approximate 5%% critical values for Johansen max-eigenvalue test."""
    tables = {
        1: np.array([3.84]),
        2: np.array([14.07, 3.84]),
        3: np.array([21.13, 14.07, 3.84]),
        4: np.array([27.58, 21.13, 14.07, 3.84]),
        5: np.array([33.88, 27.58, 21.13, 14.07, 3.84]),
        6: np.array([39.37, 33.88, 27.58, 21.13, 14.07, 3.84]),
    }
    if n in tables:
        return tables[n]
    return np.full(n, 3.84)


# ====================== Regime Switching ======================

def hamilton_regime_switching(returns_arr: np.ndarray, n_regimes: int = 2,
                             max_iter: int = 200, tol: float = 1e-6) -> Dict:
    """
    Hamilton (1989) Markov regime-switching model.

    Fits a model where returns are drawn from different normal distributions
    depending on an unobserved Markov state.

    r_t | S_t=k ~ N(mu_k, sigma_k^2)
    P(S_t=j | S_{t-1}=i) = P_{ij}

    Estimation via the EM algorithm (Baum-Welch / Hamilton filter).

    Parameters
    ----------
    returns_arr : array-like, shape (T,)
    n_regimes   : number of regimes (default 2)
    max_iter    : maximum EM iterations
    tol         : convergence tolerance on log-likelihood

    Returns
    -------
    dict with mu (regime means), sigma (regime stds), transition_matrix,
         filtered_probs, smoothed_probs, loglik
    """
    r = np.asarray(returns_arr, dtype=float)
    T = len(r)
    K = n_regimes
    # Initialize parameters using quantile-based clustering
    sorted_r = np.sort(r)
    mu = np.zeros(K)
    sigma = np.zeros(K)
    for k in range(K):
        start_idx = int(k * T / K)
        end_idx = int((k + 1) * T / K)
        segment = sorted_r[start_idx:end_idx]
        mu[k] = np.mean(segment)
        sigma[k] = max(np.std(segment), 1e-6)
    # Transition matrix: slightly persistent
    P = np.full((K, K), 0.1 / (K - 1)) if K > 1 else np.ones((1, 1))
    for k in range(K):
        P[k, k] = 0.9
        if K > 1:
            off_diag = (1.0 - 0.9) / (K - 1)
            for j in range(K):
                if j != k:
                    P[k, j] = off_diag
    # Ergodic probabilities as initial state distribution
    pi_0 = np.ones(K) / K
    prev_ll = -np.inf
    for iteration in range(max_iter):
        # E-step: Hamilton filter (forward pass)
        # Emission probabilities
        eta = np.zeros((T, K))
        for k in range(K):
            eta[:, k] = (1.0 / (sigma[k] * np.sqrt(2.0 * np.pi)) *
                         np.exp(-0.5 * ((r - mu[k]) / sigma[k]) ** 2))
            eta[:, k] = np.maximum(eta[:, k], 1e-300)
        # Forward (filtered) probabilities
        filtered = np.zeros((T, K))
        ll = 0.0
        # t=0
        joint = pi_0 * eta[0]
        f_sum = np.sum(joint)
        if f_sum > 0:
            filtered[0] = joint / f_sum
            ll += np.log(f_sum)
        else:
            filtered[0] = pi_0
        for t in range(1, T):
            pred = filtered[t - 1] @ P  # predicted state probs
            joint = pred * eta[t]
            f_sum = np.sum(joint)
            if f_sum > 0:
                filtered[t] = joint / f_sum
                ll += np.log(f_sum)
            else:
                filtered[t] = pred
        # Check convergence
        if abs(ll - prev_ll) < tol:
            break
        prev_ll = ll
        # Backward (smoothed) probabilities (Kim smoother)
        smoothed = np.zeros((T, K))
        smoothed[T - 1] = filtered[T - 1]
        for t in range(T - 2, -1, -1):
            pred = filtered[t] @ P
            pred = np.maximum(pred, 1e-300)
            for i in range(K):
                smoothed[t, i] = filtered[t, i] * np.sum(
                    P[i, :] * smoothed[t + 1, :] / pred)
            s_sum = np.sum(smoothed[t])
            if s_sum > 0:
                smoothed[t] /= s_sum
        # Joint smoothed probabilities for transition matrix update
        xi = np.zeros((K, K))
        for t in range(1, T):
            pred = filtered[t - 1] @ P
            pred = np.maximum(pred, 1e-300)
            for i in range(K):
                for j in range(K):
                    xi[i, j] += (filtered[t - 1, i] * P[i, j] *
                                 eta[t, j] * smoothed[t, j] /
                                 (pred[j] + 1e-300))
        # M-step: update parameters
        for k in range(K):
            w_k = smoothed[:, k]
            w_sum = np.sum(w_k)
            if w_sum > 1e-10:
                mu[k] = np.sum(w_k * r) / w_sum
                sigma[k] = np.sqrt(np.sum(w_k * (r - mu[k]) ** 2) / w_sum)
                sigma[k] = max(sigma[k], 1e-6)
        # Update transition matrix
        for i in range(K):
            row_sum = np.sum(xi[i, :])
            if row_sum > 1e-10:
                P[i, :] = xi[i, :] / row_sum
            P[i, :] = np.maximum(P[i, :], 1e-6)
            P[i, :] /= np.sum(P[i, :])
        pi_0 = smoothed[0]
    # Final smoothing pass
    eta_final = np.zeros((T, K))
    for k in range(K):
        eta_final[:, k] = (1.0 / (sigma[k] * np.sqrt(2.0 * np.pi)) *
                           np.exp(-0.5 * ((r - mu[k]) / sigma[k]) ** 2))
        eta_final[:, k] = np.maximum(eta_final[:, k], 1e-300)
    filtered_final = np.zeros((T, K))
    joint = pi_0 * eta_final[0]
    f_sum = np.sum(joint)
    filtered_final[0] = joint / max(f_sum, 1e-300)
    for t in range(1, T):
        pred = filtered_final[t - 1] @ P
        joint = pred * eta_final[t]
        f_sum = np.sum(joint)
        filtered_final[t] = joint / max(f_sum, 1e-300)
    smoothed_final = np.zeros((T, K))
    smoothed_final[T - 1] = filtered_final[T - 1]
    for t in range(T - 2, -1, -1):
        pred = filtered_final[t] @ P
        pred = np.maximum(pred, 1e-300)
        for i in range(K):
            smoothed_final[t, i] = filtered_final[t, i] * np.sum(
                P[i, :] * smoothed_final[t + 1, :] / pred)
        s_sum = np.sum(smoothed_final[t])
        if s_sum > 0:
            smoothed_final[t] /= s_sum
    # Sort regimes by mean (low vol first)
    order = np.argsort(mu)
    mu = mu[order]
    sigma = sigma[order]
    P = P[np.ix_(order, order)]
    filtered_final = filtered_final[:, order]
    smoothed_final = smoothed_final[:, order]
    return dict(mu=mu, sigma=sigma, transition_matrix=P,
                filtered_probs=filtered_final,
                smoothed_probs=smoothed_final,
                loglik=float(prev_ll))


# ====================== Hurst Exponent ======================

def hurst_exponent(x: np.ndarray, max_lag: Optional[int] = None) -> float:
    """
    Estimate the Hurst exponent using rescaled range (R/S) analysis.

    H < 0.5 : mean-reverting
    H = 0.5 : random walk (geometric Brownian motion)
    H > 0.5 : trending / persistent

    Parameters
    ----------
    x       : array-like, shape (T,)
    max_lag : maximum sub-series length (default T//4)

    Returns
    -------
    H : float -- Hurst exponent estimate
    """
    x = np.asarray(x, dtype=float)
    n = len(x)
    if max_lag is None:
        max_lag = n // 4
    max_lag = max(max_lag, 10)
    lags = []
    rs_values = []
    for lag in range(10, max_lag + 1):
        n_blocks = n // lag
        if n_blocks < 1:
            continue
        rs_block = []
        for b in range(n_blocks):
            block = x[b * lag:(b + 1) * lag]
            mean_b = np.mean(block)
            deviations = np.cumsum(block - mean_b)
            R = np.max(deviations) - np.min(deviations)
            S = np.std(block, ddof=1)
            if S > 1e-15:
                rs_block.append(R / S)
        if len(rs_block) > 0:
            lags.append(lag)
            rs_values.append(np.mean(rs_block))
    if len(lags) < 2:
        return 0.5
    log_lags = np.log(np.array(lags, dtype=float))
    log_rs = np.log(np.array(rs_values, dtype=float))
    # OLS: log(R/S) = H * log(lag) + c
    X = np.column_stack([log_lags, np.ones(len(log_lags))])
    beta = np.linalg.lstsq(X, log_rs, rcond=None)[0]
    H = float(np.clip(beta[0], 0.0, 1.0))
    return H


# ====================== Variance Ratio Test ======================

def variance_ratio_test(x: np.ndarray, lags: List[int] = None) -> Dict:
    """
    Lo-MacKinlay variance ratio test for random walk hypothesis.

    Under the null of a random walk, VR(q) = Var(r_t(q)) / (q * Var(r_t)) = 1.

    Parameters
    ----------
    x    : array-like, shape (T,) -- price or log-price series
    lags : list of holding periods to test (default [2, 4, 8, 16])

    Returns
    -------
    dict with vr (variance ratios), z_stats, lags
    """
    x = np.asarray(x, dtype=float)
    if lags is None:
        lags = [2, 4, 8, 16]
    r = np.diff(x)
    n = len(r)
    mu = np.mean(r)
    var1 = np.sum((r - mu) ** 2) / (n - 1)
    vr_list = []
    z_list = []
    for q in lags:
        if q >= n:
            vr_list.append(np.nan)
            z_list.append(np.nan)
            continue
        # q-period returns
        rq = np.array([np.sum(r[i:i + q]) for i in range(n - q + 1)])
        nq = len(rq)
        var_q = np.sum((rq - q * mu) ** 2) / (nq - 1)
        vr = var_q / (q * var1) if var1 > 1e-15 else 1.0
        vr_list.append(float(vr))
        # Asymptotic variance under heteroskedasticity (Lo-MacKinlay)
        theta = 0.0
        for j in range(1, q):
            delta_j = 0.0
            num = np.sum((r[j:] - mu) ** 2 * (r[:n - j] - mu) ** 2)
            denom = (np.sum((r - mu) ** 2)) ** 2
            if denom > 1e-15:
                delta_j = n * num / denom
            weight = (2.0 * (q - j) / q) ** 2
            theta += weight * delta_j
        z = (vr - 1.0) / np.sqrt(theta / n) if theta > 1e-15 else 0.0
        z_list.append(float(z))
    return dict(vr=np.array(vr_list), z_stats=np.array(z_list), lags=lags)


__all__ = [
    'returns', 'cumulative_returns',
    'volatility', 'ewma_volatility', 'ewma_covariance',
    'garch', 'garch_forecast', 'garch_simulate',
    'egarch', 'gjr_garch',
    'autocorrelation', 'partial_autocorrelation', 'ljung_box',
    'adf_test', 'kpss_test',
    'cointegration_test', 'johansen_cointegration',
    'hamilton_regime_switching',
    'hurst_exponent', 'variance_ratio_test',
]
