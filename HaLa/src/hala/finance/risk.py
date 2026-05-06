"""
Finance Risk Module

Value at Risk (historical, parametric, Monte Carlo, Cornish-Fisher),
Conditional VaR / Expected Shortfall, marginal / component / incremental VaR,
stress testing, scenario analysis, risk decomposition, drawdown analysis,
tail risk measures.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Dict, List, Optional, Callable


# ====================== Internal helpers ======================

def _norm_ppf(p: float) -> float:
    """Approximate inverse standard-normal CDF (Beasley-Springer-Moro)."""
    if p <= 0.0:
        return -10.0
    if p >= 1.0:
        return 10.0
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
    p_high = 1.0 - p_low
    if p < p_low:
        q = np.sqrt(-2.0 * np.log(p))
        return float(
            (((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
            ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0))
    elif p <= p_high:
        q = p - 0.5
        r = q * q
        return float(
            (((((a[0]*r+a[1])*r+a[2])*r+a[3])*r+a[4])*r+a[5])*q /
            (((((b[0]*r+b[1])*r+b[2])*r+b[3])*r+b[4])*r+1.0))
    else:
        q = np.sqrt(-2.0 * np.log(1.0 - p))
        return float(
            -(((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
            ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0))


def _norm_pdf(x: float) -> float:
    """Standard normal PDF."""
    return float(np.exp(-0.5 * x ** 2) / np.sqrt(2.0 * np.pi))


def _t_ppf(p: float, df: float) -> float:
    """
    Approximate inverse t-distribution CDF using Cornish-Fisher expansion
    from the normal quantile.
    """
    z = _norm_ppf(p)
    if df <= 2:
        return z
    # Cornish-Fisher expansion for t-distribution
    g1 = z
    g2 = (z ** 3 + z) / (4.0 * df)
    g3 = (5.0 * z ** 5 + 16.0 * z ** 3 + 3.0 * z) / (96.0 * df ** 2)
    g4 = (3.0 * z ** 7 + 19.0 * z ** 5 + 17.0 * z ** 3 - 15.0 * z) / (384.0 * df ** 3)
    return float(g1 + g2 + g3 + g4)


# ====================== Value at Risk ======================

def var_historical(returns: np.ndarray, confidence: float = 0.95) -> float:
    """
    Historical Value at Risk.

    Parameters
    ----------
    returns    : array-like, shape (T,) -- portfolio return series
    confidence : float -- confidence level (e.g. 0.95 for 95%%)

    Returns
    -------
    var : float (positive number representing the loss)
    """
    r = np.asarray(returns, dtype=float)
    return float(-np.percentile(r, (1.0 - confidence) * 100.0))


def var_parametric(returns: np.ndarray, confidence: float = 0.95) -> float:
    """Parametric (variance-covariance) VaR assuming normal returns."""
    r = np.asarray(returns, dtype=float)
    mu = np.mean(r)
    sigma = np.std(r, ddof=1)
    z = _norm_ppf(confidence)
    return float(-(mu - z * sigma))


def var_parametric_t(returns: np.ndarray, confidence: float = 0.95,
                     df: float = 5.0) -> float:
    """
    Parametric VaR assuming Student-t distributed returns.

    Parameters
    ----------
    df : degrees of freedom for the t-distribution

    Returns
    -------
    var : float
    """
    r = np.asarray(returns, dtype=float)
    mu = np.mean(r)
    sigma = np.std(r, ddof=1)
    # Scale factor for t-distribution
    scale = sigma * np.sqrt((df - 2.0) / df) if df > 2 else sigma
    t_quantile = _t_ppf(1.0 - confidence, df)
    return float(-(mu + scale * t_quantile))


def var_monte_carlo(returns: np.ndarray, confidence: float = 0.95,
                    n_simulations: int = 100000,
                    horizon: int = 1) -> float:
    """
    Monte Carlo VaR.

    Simulates future returns from a fitted normal distribution and
    computes the VaR at the given confidence level.

    Parameters
    ----------
    horizon : number of periods ahead

    Returns
    -------
    var : float
    """
    r = np.asarray(returns, dtype=float)
    mu = np.mean(r)
    sigma = np.std(r, ddof=1)
    sim = np.random.normal(mu * horizon, sigma * np.sqrt(horizon), n_simulations)
    return float(-np.percentile(sim, (1.0 - confidence) * 100.0))


def var_cornish_fisher(returns: np.ndarray, confidence: float = 0.95) -> float:
    """
    Cornish-Fisher VaR: adjusts the normal quantile for skewness and kurtosis.

    Uses the Cornish-Fisher expansion to approximate the true quantile
    of the return distribution, accounting for non-normality.

    Returns
    -------
    var : float
    """
    r = np.asarray(returns, dtype=float)
    mu = np.mean(r)
    sigma = np.std(r, ddof=1)
    n = len(r)
    # Skewness and excess kurtosis
    s = np.mean(((r - mu) / sigma) ** 3) if sigma > 1e-12 else 0.0
    k = np.mean(((r - mu) / sigma) ** 4) - 3.0 if sigma > 1e-12 else 0.0
    z = _norm_ppf(1.0 - confidence)
    # Cornish-Fisher expansion
    z_cf = (z + (z ** 2 - 1.0) * s / 6.0
            + (z ** 3 - 3.0 * z) * k / 24.0
            - (2.0 * z ** 3 - 5.0 * z) * s ** 2 / 36.0)
    return float(-(mu + z_cf * sigma))


# ====================== Conditional VaR (Expected Shortfall) ======================

def cvar(returns: np.ndarray, confidence: float = 0.95) -> float:
    """Conditional VaR (Expected Shortfall): mean of losses beyond VaR."""
    r = np.asarray(returns, dtype=float)
    cutoff = np.percentile(r, (1.0 - confidence) * 100.0)
    tail = r[r <= cutoff]
    if len(tail) == 0:
        return var_historical(returns, confidence)
    return float(-np.mean(tail))


def cvar_parametric(returns: np.ndarray, confidence: float = 0.95) -> float:
    """
    Parametric CVaR assuming normal distribution.

    ES = mu + sigma * phi(z_alpha) / (1 - alpha)
    where phi is the standard normal PDF and z_alpha is the quantile.

    Returns
    -------
    cvar : float
    """
    r = np.asarray(returns, dtype=float)
    mu = np.mean(r)
    sigma = np.std(r, ddof=1)
    z = _norm_ppf(1.0 - confidence)
    pdf_z = _norm_pdf(z)
    es = mu - sigma * pdf_z / (1.0 - confidence)
    return float(-es)


# ====================== Marginal / Component / Incremental VaR ======================

def marginal_var(weights: np.ndarray, cov_matrix: np.ndarray,
                 confidence: float = 0.95) -> np.ndarray:
    """
    Marginal VaR: sensitivity of portfolio VaR to a small change in each weight.

    MVaR_i = z_alpha * (Sigma @ w)_i / sigma_p

    Parameters
    ----------
    weights    : array-like, shape (n,)
    cov_matrix : array-like, shape (n, n)
    confidence : float

    Returns
    -------
    mvar : ndarray, shape (n,)
    """
    w = np.asarray(weights, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    z = _norm_ppf(confidence)
    sigma_p = np.sqrt(w @ S @ w + 1e-15)
    return z * (S @ w) / sigma_p


def component_var(weights: np.ndarray, cov_matrix: np.ndarray,
                  confidence: float = 0.95) -> np.ndarray:
    """
    Component VaR: each asset contribution to total portfolio VaR.

    CVaR_i = w_i * MVaR_i
    Sum of component VaRs equals total VaR.

    Returns
    -------
    cvar : ndarray, shape (n,)
    """
    w = np.asarray(weights, dtype=float)
    mvar = marginal_var(w, cov_matrix, confidence)
    return w * mvar


def incremental_var(weights: np.ndarray, cov_matrix: np.ndarray,
                    returns_mean: np.ndarray = None,
                    confidence: float = 0.95,
                    delta_w: float = 0.01) -> np.ndarray:
    """
    Incremental VaR: change in portfolio VaR from adding delta_w to each asset.

    Computed by finite difference: IVaR_i = VaR(w + delta_w * e_i) - VaR(w)

    Parameters
    ----------
    delta_w : size of the weight increment

    Returns
    -------
    ivar : ndarray, shape (n,)
    """
    w = np.asarray(weights, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    n = len(w)
    z = _norm_ppf(confidence)
    mu = np.zeros(n) if returns_mean is None else np.asarray(returns_mean, dtype=float)
    # Base VaR
    sigma_p = np.sqrt(w @ S @ w + 1e-15)
    base_var = -(w @ mu) + z * sigma_p
    ivar = np.zeros(n)
    for i in range(n):
        w_new = w.copy()
        w_new[i] += delta_w
        w_new = w_new / np.sum(w_new)  # renormalize
        sigma_new = np.sqrt(w_new @ S @ w_new + 1e-15)
        new_var = -(w_new @ mu) + z * sigma_new
        ivar[i] = new_var - base_var
    return ivar


# ====================== Stress Testing ======================

def stress_test(weights: np.ndarray, scenarios: List[Dict],
                current_prices: np.ndarray = None) -> List[Dict]:
    """
    Stress testing framework: apply predefined scenarios to a portfolio.

    Parameters
    ----------
    weights   : array-like, shape (n,) -- portfolio weights
    scenarios : list of dicts, each with:
        'name'    : str -- scenario name
        'shocks'  : array-like, shape (n,) -- return shocks per asset
    current_prices : array-like, shape (n,) or None

    Returns
    -------
    results : list of dicts with name, portfolio_return, portfolio_loss
    """
    w = np.asarray(weights, dtype=float)
    results = []
    for scenario in scenarios:
        name = scenario['name']
        shocks = np.asarray(scenario['shocks'], dtype=float)
        port_return = float(w @ shocks)
        result = dict(name=name, portfolio_return=port_return,
                      portfolio_loss=float(-port_return))
        if current_prices is not None:
            prices = np.asarray(current_prices, dtype=float)
            result['new_prices'] = prices * (1.0 + shocks)
        results.append(result)
    return results


def historical_stress_scenarios() -> List[Dict]:
    """
    Return a set of predefined historical stress scenarios.

    Each scenario represents approximate market-wide shocks during
    major historical events. Returns shocks for a generic 5-asset portfolio
    (equities, bonds, commodities, real estate, cash).

    Returns
    -------
    scenarios : list of dicts
    """
    return [
        {'name': '2008 Financial Crisis',
         'shocks': np.array([-0.38, 0.05, -0.35, -0.20, 0.02])},
        {'name': 'COVID-19 March 2020',
         'shocks': np.array([-0.34, 0.03, -0.25, -0.15, 0.01])},
        {'name': 'Dot-com Crash 2000-2002',
         'shocks': np.array([-0.45, 0.10, -0.10, -0.05, 0.03])},
        {'name': 'Black Monday 1987',
         'shocks': np.array([-0.22, 0.04, -0.05, -0.08, 0.01])},
        {'name': 'Interest Rate Shock +300bp',
         'shocks': np.array([-0.10, -0.15, -0.05, -0.12, 0.03])},
        {'name': 'Stagflation',
         'shocks': np.array([-0.15, -0.10, 0.20, -0.05, -0.02])},
    ]


# ====================== Scenario Analysis ======================

def scenario_analysis(weights: np.ndarray, cov_matrix: np.ndarray,
                      returns_mean: np.ndarray,
                      factor_shocks: np.ndarray,
                      factor_loadings: np.ndarray) -> dict:
    """
    Factor-based scenario analysis.

    Computes the portfolio impact of specified factor shocks using
    a linear factor model: r = alpha + B * f + epsilon.

    Parameters
    ----------
    weights         : array-like, shape (n,)
    cov_matrix      : array-like, shape (n, n)
    returns_mean    : array-like, shape (n,) -- expected returns
    factor_shocks   : array-like, shape (k,) -- shock to each factor
    factor_loadings : array-like, shape (n, k) -- factor betas per asset

    Returns
    -------
    dict with portfolio_impact, asset_impacts, stressed_returns
    """
    w = np.asarray(weights, dtype=float)
    mu = np.asarray(returns_mean, dtype=float)
    f_shocks = np.asarray(factor_shocks, dtype=float)
    B = np.asarray(factor_loadings, dtype=float)
    # Asset-level impact
    asset_impacts = B @ f_shocks
    stressed_returns = mu + asset_impacts
    portfolio_impact = float(w @ asset_impacts)
    return dict(portfolio_impact=portfolio_impact,
                asset_impacts=asset_impacts,
                stressed_returns=stressed_returns)


# ====================== Drawdown Analysis ======================

def max_drawdown(returns: np.ndarray) -> float:
    """
    Maximum drawdown from a return series.

    Returns
    -------
    mdd : float (positive fraction, e.g. 0.25 = 25%% drawdown)
    """
    r = np.asarray(returns, dtype=float)
    cum = np.cumprod(1.0 + r)
    running_max = np.maximum.accumulate(cum)
    drawdowns = (running_max - cum) / running_max
    return float(np.max(drawdowns))


def drawdown_series(returns: np.ndarray) -> np.ndarray:
    """
    Compute the full drawdown series from returns.

    Returns
    -------
    dd : ndarray, shape (T,) -- drawdown at each time step (positive values)
    """
    r = np.asarray(returns, dtype=float)
    cum = np.cumprod(1.0 + r)
    running_max = np.maximum.accumulate(cum)
    return (running_max - cum) / running_max


def drawdown_details(returns: np.ndarray) -> List[Dict]:
    """
    Identify all drawdown episodes with start, trough, recovery, and depth.

    Returns
    -------
    episodes : list of dicts with start, trough, end, depth, duration, recovery
    """
    r = np.asarray(returns, dtype=float)
    cum = np.cumprod(1.0 + r)
    running_max = np.maximum.accumulate(cum)
    dd = (running_max - cum) / running_max
    episodes = []
    in_dd = False
    start = 0
    trough = 0
    max_dd = 0.0
    for i in range(len(dd)):
        if dd[i] > 0 and not in_dd:
            in_dd = True
            start = i
            trough = i
            max_dd = dd[i]
        elif dd[i] > 0 and in_dd:
            if dd[i] > max_dd:
                max_dd = dd[i]
                trough = i
        elif dd[i] == 0 and in_dd:
            in_dd = False
            episodes.append(dict(
                start=start, trough=trough, end=i,
                depth=float(max_dd),
                duration=i - start,
                recovery=i - trough))
    # Handle ongoing drawdown
    if in_dd:
        episodes.append(dict(
            start=start, trough=trough, end=len(dd) - 1,
            depth=float(max_dd),
            duration=len(dd) - 1 - start,
            recovery=None))
    return episodes


def calmar_ratio(returns: np.ndarray, periods_per_year: int = 252) -> float:
    """
    Calmar ratio: annualised return / max drawdown.

    Returns
    -------
    calmar : float
    """
    r = np.asarray(returns, dtype=float)
    ann_ret = np.mean(r) * periods_per_year
    mdd = max_drawdown(r)
    if mdd < 1e-12:
        return 0.0
    return float(ann_ret / mdd)


def ulcer_index(returns: np.ndarray) -> float:
    """
    Ulcer Index: root mean square of drawdowns.

    A measure of downside risk that accounts for both depth and duration.

    Returns
    -------
    ui : float
    """
    dd = drawdown_series(returns)
    return float(np.sqrt(np.mean(dd ** 2)))


# ====================== Tail Risk Measures ======================

def tail_ratio(returns: np.ndarray, quantile: float = 0.05) -> float:
    """
    Tail ratio: ratio of the right tail to the left tail.

    tail_ratio = abs(percentile(r, 100*(1-q))) / abs(percentile(r, 100*q))

    A ratio > 1 indicates fatter right tail (more upside extremes).

    Returns
    -------
    ratio : float
    """
    r = np.asarray(returns, dtype=float)
    right = np.percentile(r, 100.0 * (1.0 - quantile))
    left = np.percentile(r, 100.0 * quantile)
    if abs(left) < 1e-12:
        return 0.0
    return float(abs(right) / abs(left))


def gain_loss_ratio(returns: np.ndarray) -> float:
    """
    Gain-to-loss ratio: average gain / average loss.

    Returns
    -------
    ratio : float
    """
    r = np.asarray(returns, dtype=float)
    gains = r[r > 0]
    losses = r[r < 0]
    if len(losses) == 0 or len(gains) == 0:
        return 0.0
    avg_gain = np.mean(gains)
    avg_loss = np.mean(np.abs(losses))
    if avg_loss < 1e-12:
        return 0.0
    return float(avg_gain / avg_loss)


def omega_ratio(returns: np.ndarray, threshold: float = 0.0) -> float:
    """
    Omega ratio: probability-weighted ratio of gains to losses.

    Omega = integral(1 - F(r), threshold, inf) / integral(F(r), -inf, threshold)

    Parameters
    ----------
    threshold : minimum acceptable return (per period)

    Returns
    -------
    omega : float
    """
    r = np.asarray(returns, dtype=float)
    excess = r - threshold
    gains = np.sum(excess[excess > 0])
    losses = np.sum(np.abs(excess[excess < 0]))
    if losses < 1e-12:
        return float("inf") if gains > 0 else 0.0
    return float(gains / losses)


def rachev_ratio(returns: np.ndarray, alpha: float = 0.05,
                 beta: float = 0.05) -> float:
    """
    Rachev ratio (conditional tail expectation ratio).

    R = CVaR_alpha(gains) / CVaR_beta(losses)

    Measures the ratio of expected gains in the right tail to
    expected losses in the left tail.

    Returns
    -------
    ratio : float
    """
    r = np.asarray(returns, dtype=float)
    # Right tail: top alpha quantile of gains
    right_cutoff = np.percentile(r, 100.0 * (1.0 - alpha))
    right_tail = r[r >= right_cutoff]
    # Left tail: bottom beta quantile of losses
    left_cutoff = np.percentile(r, 100.0 * beta)
    left_tail = r[r <= left_cutoff]
    if len(left_tail) == 0 or len(right_tail) == 0:
        return 0.0
    avg_right = np.mean(right_tail)
    avg_left = np.mean(np.abs(left_tail))
    if avg_left < 1e-12:
        return 0.0
    return float(avg_right / avg_left)


# ====================== Risk Decomposition ======================

def risk_decomposition(weights: np.ndarray,
                       cov_matrix: np.ndarray) -> dict:
    """
    Full risk decomposition of a portfolio.

    Returns
    -------
    dict with portfolio_vol, marginal_risk, component_risk,
         pct_contribution, diversification_ratio
    """
    w = np.asarray(weights, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    n = len(w)
    # Portfolio volatility
    port_var = w @ S @ w
    port_vol = np.sqrt(port_var + 1e-15)
    # Marginal risk contribution
    mrc = S @ w / port_vol
    # Component risk
    crc = w * mrc
    # Percentage contribution
    pct = crc / (port_vol + 1e-15)
    # Diversification ratio
    asset_vols = np.sqrt(np.diag(S))
    weighted_vol = np.sum(np.abs(w) * asset_vols)
    div_ratio = weighted_vol / (port_vol + 1e-15)
    return dict(portfolio_vol=float(port_vol),
                marginal_risk=mrc,
                component_risk=crc,
                pct_contribution=pct,
                diversification_ratio=float(div_ratio))


def concentration_ratio(weights: np.ndarray) -> dict:
    """
    Portfolio concentration measures.

    Returns
    -------
    dict with herfindahl, effective_n, max_weight, top5_weight
    """
    w = np.asarray(weights, dtype=float)
    w_abs = np.abs(w)
    w_norm = w_abs / (np.sum(w_abs) + 1e-15)
    hhi = float(np.sum(w_norm ** 2))
    eff_n = 1.0 / (hhi + 1e-15)
    sorted_w = np.sort(w_norm)[::-1]
    top5 = float(np.sum(sorted_w[:min(5, len(sorted_w))]))
    return dict(herfindahl=hhi, effective_n=float(eff_n),
                max_weight=float(np.max(w_norm)), top5_weight=top5)


# ====================== Beta ======================

def beta(asset_returns: np.ndarray, market_returns: np.ndarray) -> float:
    """CAPM beta: Cov(r_a, r_m) / Var(r_m)."""
    ra = np.asarray(asset_returns, dtype=float)
    rm = np.asarray(market_returns, dtype=float)
    cov = np.cov(ra, rm, ddof=1)
    var_m = cov[1, 1]
    if abs(var_m) < 1e-14:
        return 0.0
    return float(cov[0, 1] / var_m)


def rolling_beta(asset_returns: np.ndarray, market_returns: np.ndarray,
                 window: int = 60) -> np.ndarray:
    """
    Rolling beta over a specified window.

    Returns
    -------
    betas : ndarray, shape (T,) -- NaN for first (window-1) entries
    """
    ra = np.asarray(asset_returns, dtype=float)
    rm = np.asarray(market_returns, dtype=float)
    n = len(ra)
    betas = np.full(n, np.nan)
    for i in range(window - 1, n):
        ra_w = ra[i - window + 1:i + 1]
        rm_w = rm[i - window + 1:i + 1]
        cov = np.cov(ra_w, rm_w, ddof=1)
        var_m = cov[1, 1]
        if abs(var_m) > 1e-14:
            betas[i] = cov[0, 1] / var_m
    return betas


# ====================== Tracking Error ======================

def tracking_error(portfolio_returns: np.ndarray,
                   benchmark_returns: np.ndarray) -> float:
    """Annualised tracking error (standard deviation of excess returns)."""
    excess = np.asarray(portfolio_returns, dtype=float) - np.asarray(benchmark_returns, dtype=float)
    return float(np.std(excess, ddof=1) * np.sqrt(252))


# ====================== Information Ratio ======================

def information_ratio(portfolio_returns: np.ndarray,
                      benchmark_returns: np.ndarray) -> float:
    """Annualised information ratio = annualised excess return / tracking error."""
    excess = np.asarray(portfolio_returns, dtype=float) - np.asarray(benchmark_returns, dtype=float)
    te = np.std(excess, ddof=1) * np.sqrt(252)
    if te < 1e-12:
        return 0.0
    ann_excess = np.mean(excess) * 252
    return float(ann_excess / te)


# ====================== Rolling VaR ======================

def rolling_var(returns: np.ndarray, window: int = 252,
                confidence: float = 0.95,
                method: str = 'historical') -> np.ndarray:
    """
    Rolling Value at Risk.

    Parameters
    ----------
    method : 'historical' or 'parametric'

    Returns
    -------
    var_series : ndarray, shape (T,) -- NaN for first (window-1) entries
    """
    r = np.asarray(returns, dtype=float)
    n = len(r)
    var_series = np.full(n, np.nan)
    for i in range(window - 1, n):
        window_r = r[i - window + 1:i + 1]
        if method == 'historical':
            var_series[i] = var_historical(window_r, confidence)
        else:
            var_series[i] = var_parametric(window_r, confidence)
    return var_series


# ====================== Portfolio VaR (Multi-Asset) ======================

def portfolio_var(weights: np.ndarray, cov_matrix: np.ndarray,
                  returns_mean: np.ndarray = None,
                  confidence: float = 0.95,
                  horizon: int = 1) -> float:
    """
    Parametric portfolio VaR from weights and covariance matrix.

    VaR = -(mu_p * h) + z_alpha * sigma_p * sqrt(h)

    Parameters
    ----------
    horizon : holding period in days

    Returns
    -------
    var : float
    """
    w = np.asarray(weights, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    z = _norm_ppf(confidence)
    sigma_p = np.sqrt(w @ S @ w + 1e-15)
    if returns_mean is not None:
        mu = np.asarray(returns_mean, dtype=float)
        mu_p = w @ mu
    else:
        mu_p = 0.0
    return float(-(mu_p * horizon) + z * sigma_p * np.sqrt(horizon))


def expected_tail_loss(returns: np.ndarray, confidence: float = 0.95,
                       n_bootstrap: int = 1000) -> Tuple[float, float]:
    """
    Bootstrap estimate of Expected Tail Loss with confidence interval.

    Returns
    -------
    etl, etl_std : float
    """
    r = np.asarray(returns, dtype=float)
    n = len(r)
    etl_samples = np.zeros(n_bootstrap)
    for i in range(n_bootstrap):
        sample = r[np.random.randint(0, n, n)]
        etl_samples[i] = cvar(sample, confidence)
    return float(np.mean(etl_samples)), float(np.std(etl_samples))


# ====================== Risk Budgeting ======================

def risk_budget_optimization(cov_matrix: np.ndarray,
                             risk_budgets: np.ndarray,
                             max_iter: int = 1000,
                             tol: float = 1e-8) -> np.ndarray:
    """
    Find portfolio weights that match specified risk budgets.

    Each asset contributes exactly risk_budgets[i] fraction of total risk.

    Parameters
    ----------
    risk_budgets : array-like, shape (n,) -- target risk fractions (sum to 1)

    Returns
    -------
    weights : ndarray, shape (n,)
    """
    S = np.asarray(cov_matrix, dtype=float)
    b = np.asarray(risk_budgets, dtype=float)
    b = b / np.sum(b)
    n = len(b)
    w = np.ones(n) / n
    for _ in range(max_iter):
        w_old = w.copy()
        sigma_p = np.sqrt(w @ S @ w + 1e-15)
        mrc = S @ w / sigma_p
        rc = w * mrc
        rc_total = np.sum(rc)
        target_rc = b * rc_total
        w = w * np.sqrt(target_rc / (rc + 1e-15))
        w = w / (np.sum(w) + 1e-15)
        if np.max(np.abs(w - w_old)) < tol:
            break
    return w


__all__ = [
    'var_historical', 'var_parametric', 'var_parametric_t',
    'var_monte_carlo', 'var_cornish_fisher',
    'cvar', 'cvar_parametric',
    'marginal_var', 'component_var', 'incremental_var',
    'stress_test', 'historical_stress_scenarios', 'scenario_analysis',
    'max_drawdown', 'drawdown_series', 'drawdown_details',
    'calmar_ratio', 'ulcer_index',
    'tail_ratio', 'gain_loss_ratio', 'omega_ratio', 'rachev_ratio',
    'risk_decomposition', 'concentration_ratio',
    'beta', 'rolling_beta', 'tracking_error', 'information_ratio',
    'rolling_var', 'portfolio_var', 'expected_tail_loss',
    'risk_budget_optimization',
]
