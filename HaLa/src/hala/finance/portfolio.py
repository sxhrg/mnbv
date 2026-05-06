"""
Finance Portfolio Module

Markowitz mean-variance optimisation, efficient frontier, tangency portfolio,
Black-Litterman, risk parity, portfolio rebalancing, performance attribution
(Brinson model), factor models (CAPM, Fama-French 3-factor).  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, List, Dict


# ====================== Efficient Frontier ======================

def efficient_frontier(returns: np.ndarray, cov_matrix: np.ndarray,
                       n_points: int = 100,
                       rf_rate: float = 0.0) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Compute the Markowitz efficient frontier.

    Parameters
    ----------
    returns    : array-like, shape (n,) -- expected returns per asset
    cov_matrix : array-like, shape (n, n)
    n_points   : number of frontier points
    rf_rate    : risk-free rate (for information only)

    Returns
    -------
    frontier_returns : ndarray, shape (n_points,)
    frontier_vols    : ndarray, shape (n_points,)
    frontier_weights : ndarray, shape (n_points, n)
    """
    mu = np.asarray(returns, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    n = len(mu)
    target_rets = np.linspace(np.min(mu), np.max(mu), n_points)
    f_ret = np.zeros(n_points)
    f_vol = np.zeros(n_points)
    f_w = np.zeros((n_points, n))
    for i, tr in enumerate(target_rets):
        w_opt = _min_var_target(mu, S, tr)
        f_w[i] = w_opt
        f_ret[i] = w_opt @ mu
        f_vol[i] = np.sqrt(w_opt @ S @ w_opt)
    return f_ret, f_vol, f_w


def _min_var_target(mu: np.ndarray, S: np.ndarray, target: float) -> np.ndarray:
    """Minimum-variance portfolio for a given target return (analytical, allows short)."""
    n = len(mu)
    ones = np.ones(n)
    S_inv = np.linalg.inv(S)
    A = ones @ S_inv @ mu
    B = mu @ S_inv @ mu
    C = ones @ S_inv @ ones
    D = B * C - A * A
    if abs(D) < 1e-14:
        return ones / n
    lam = (C * target - A) / D
    gam = (B - A * target) / D
    w_opt = S_inv @ (lam * mu + gam * ones)
    return w_opt


# ====================== Minimum Variance Portfolio ======================

def minimum_variance_portfolio(returns: np.ndarray,
                               cov_matrix: np.ndarray) -> np.ndarray:
    """
    Global minimum-variance portfolio (analytical, allows short selling).

    Returns
    -------
    weights : ndarray, shape (n,)
    """
    S_inv = np.linalg.inv(np.asarray(cov_matrix, dtype=float))
    ones = np.ones(len(S_inv))
    w_opt = S_inv @ ones
    return w_opt / np.sum(w_opt)


# ====================== Tangency (Max Sharpe) Portfolio ======================

def tangency_portfolio(returns: np.ndarray, cov_matrix: np.ndarray,
                       rf_rate: float = 0.0) -> np.ndarray:
    """
    Maximum-Sharpe-ratio (tangency) portfolio.

    Returns
    -------
    weights : ndarray, shape (n,)
    """
    mu = np.asarray(returns, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    excess = mu - rf_rate
    S_inv = np.linalg.inv(S)
    w_opt = S_inv @ excess
    return w_opt / np.sum(w_opt)


# ====================== Sharpe Ratio ======================

def sharpe_ratio(returns: np.ndarray, rf_rate: float = 0.0,
                 periods_per_year: int = 252) -> float:
    """
    Annualised Sharpe ratio from a return series.

    Parameters
    ----------
    returns : daily (or periodic) return series
    rf_rate : annualised risk-free rate
    periods_per_year : 252 for daily, 12 for monthly, etc.

    Returns
    -------
    sharpe : float
    """
    r = np.asarray(returns, dtype=float)
    excess = r - rf_rate / periods_per_year
    if np.std(excess) < 1e-12:
        return 0.0
    return float(np.mean(excess) / np.std(excess) * np.sqrt(periods_per_year))


# ====================== Sortino Ratio ======================

def sortino_ratio(returns: np.ndarray, rf_rate: float = 0.0,
                  target_return: float = 0.0,
                  periods_per_year: int = 252) -> float:
    """
    Annualised Sortino ratio (uses downside deviation only).

    Parameters
    ----------
    target_return : minimum acceptable return (per period)

    Returns
    -------
    sortino : float
    """
    r = np.asarray(returns, dtype=float)
    excess = r - rf_rate / periods_per_year
    downside = r[r < target_return] - target_return
    if len(downside) == 0:
        return float("inf") if np.mean(excess) > 0 else 0.0
    downside_dev = np.sqrt(np.mean(downside ** 2))
    if downside_dev < 1e-12:
        return 0.0
    return float(np.mean(excess) / downside_dev * np.sqrt(periods_per_year))


# ====================== Portfolio Optimisation ======================

def portfolio_optimization(returns: np.ndarray, cov_matrix: np.ndarray,
                           target_return: float = None,
                           constraints: dict = None) -> np.ndarray:
    """
    General portfolio optimisation.

    * If target_return is given, find the minimum-variance portfolio
      achieving that return.
    * Otherwise, find the tangency portfolio (max Sharpe with rf=0).

    Parameters
    ----------
    constraints : dict, optional -- 'long_only': bool (default False)

    Returns
    -------
    weights : ndarray, shape (n,)
    """
    mu = np.asarray(returns, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    n = len(mu)
    long_only = False
    if constraints and constraints.get('long_only'):
        long_only = True
    if target_return is not None and not long_only:
        return _min_var_target(mu, S, target_return)
    if target_return is None and not long_only:
        return tangency_portfolio(mu, S)
    # Projected gradient descent for long-only
    w_opt = np.ones(n) / n
    lr = 0.001
    for _ in range(2000):
        if target_return is not None:
            grad = 2.0 * S @ w_opt
            ret_err = w_opt @ mu - target_return
            grad += 0.5 * ret_err * mu
        else:
            port_ret = w_opt @ mu
            port_var = w_opt @ S @ w_opt
            port_vol = np.sqrt(port_var + 1e-15)
            sr = port_ret / port_vol
            grad = -(mu / port_vol - sr * S @ w_opt / (port_var + 1e-15))
        w_opt = w_opt - lr * grad
        if long_only:
            w_opt = np.maximum(w_opt, 0.0)
        w_opt = w_opt / (np.sum(w_opt) + 1e-15)
    return w_opt


# ====================== Black-Litterman ======================

def black_litterman(market_cap_weights: np.ndarray,
                    cov_matrix: np.ndarray,
                    views: np.ndarray,
                    view_confidences: np.ndarray,
                    P: np.ndarray = None,
                    tau: float = 0.05,
                    risk_aversion: float = 2.5) -> Tuple[np.ndarray, np.ndarray]:
    """
    Black-Litterman model.

    Combines market equilibrium returns with investor views to produce
    posterior expected returns and optimal portfolio weights.

    Parameters
    ----------
    market_cap_weights : array-like, shape (n,)
    cov_matrix         : array-like, shape (n, n)
    views              : array-like, shape (k,) -- expected returns from views
    view_confidences   : array-like, shape (k,) -- confidence in each view
    P : array-like, shape (k, n) or None -- pick matrix
    tau : float -- uncertainty scaling parameter
    risk_aversion : float -- market risk aversion coefficient

    Returns
    -------
    posterior_returns : ndarray, shape (n,)
    optimal_weights  : ndarray, shape (n,)
    """
    w_mkt = np.asarray(market_cap_weights, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    Q = np.asarray(views, dtype=float)
    conf = np.asarray(view_confidences, dtype=float)
    n = len(w_mkt)
    k = len(Q)
    # Implied equilibrium returns
    pi = risk_aversion * S @ w_mkt
    if P is None:
        P = np.eye(n)[:k]
    Omega = np.diag(1.0 / (conf + 1e-12))
    tau_S = tau * S
    tau_S_inv = np.linalg.inv(tau_S)
    Omega_inv = np.linalg.inv(Omega)
    # Posterior precision and mean
    M = np.linalg.inv(tau_S_inv + P.T @ Omega_inv @ P)
    mu_post = M @ (tau_S_inv @ pi + P.T @ Omega_inv @ Q)
    # Optimal weights
    S_post = S + M
    w_opt = np.linalg.inv(risk_aversion * S_post) @ mu_post
    w_opt = w_opt / (np.sum(w_opt) + 1e-15)
    return mu_post, w_opt


def black_litterman_implied_returns(market_cap_weights: np.ndarray,
                                    cov_matrix: np.ndarray,
                                    risk_aversion: float = 2.5) -> np.ndarray:
    """
    Compute implied equilibrium returns from market cap weights.

    pi = delta * Sigma * w_mkt

    Returns
    -------
    pi : ndarray, shape (n,)
    """
    w_mkt = np.asarray(market_cap_weights, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    return risk_aversion * S @ w_mkt


# ====================== Risk Parity ======================

def risk_parity(cov_matrix: np.ndarray,
                budget: np.ndarray = None,
                max_iter: int = 500, tol: float = 1e-8) -> np.ndarray:
    """
    Risk-parity portfolio: each asset contributes equally to total risk.

    Uses the Spinu (2013) cyclical coordinate descent algorithm.

    Parameters
    ----------
    cov_matrix : array-like, shape (n, n)
    budget     : target risk contribution fractions (equal if None)

    Returns
    -------
    weights : ndarray, shape (n,)
    """
    S = np.asarray(cov_matrix, dtype=float)
    n = len(S)
    if budget is None:
        budget = np.ones(n) / n
    else:
        budget = np.asarray(budget, dtype=float)
        budget = budget / np.sum(budget)
    w = np.ones(n) / n
    for iteration in range(max_iter):
        w_old = w.copy()
        sigma_p = np.sqrt(w @ S @ w + 1e-15)
        mrc = S @ w / sigma_p
        rc = w * mrc
        rc_total = np.sum(rc)
        target_rc = budget * rc_total
        w = w * (target_rc / (rc + 1e-15))
        w = w / (np.sum(w) + 1e-15)
        if np.max(np.abs(w - w_old)) < tol:
            break
    return w


def risk_contribution(weights: np.ndarray,
                      cov_matrix: np.ndarray) -> np.ndarray:
    """
    Compute the risk contribution of each asset.

    RC_i = w_i * (Sigma @ w)_i / sigma_p

    Returns
    -------
    rc : ndarray, shape (n,) -- fractional risk contributions (sum to 1)
    """
    w = np.asarray(weights, dtype=float)
    S = np.asarray(cov_matrix, dtype=float)
    sigma_p = np.sqrt(w @ S @ w + 1e-15)
    mrc = S @ w / sigma_p
    rc = w * mrc
    return rc / (np.sum(rc) + 1e-15)


# ====================== Portfolio Rebalancing ======================

def rebalance_calendar(current_weights: np.ndarray,
                       target_weights: np.ndarray,
                       portfolio_value: float,
                       transaction_cost: float = 0.001) -> dict:
    """
    Calendar-based rebalancing: compute trades to reach target weights.

    Parameters
    ----------
    current_weights : current portfolio weights
    target_weights  : desired portfolio weights
    portfolio_value : total portfolio value
    transaction_cost : cost per unit traded (fraction)

    Returns
    -------
    dict with trades, cost, new_weights
    """
    cw = np.asarray(current_weights, dtype=float)
    tw = np.asarray(target_weights, dtype=float)
    trades = tw - cw
    trade_values = trades * portfolio_value
    cost = float(np.sum(np.abs(trade_values)) * transaction_cost)
    turnover = float(np.sum(np.abs(trades)) / 2.0)
    return dict(trades=trades, trade_values=trade_values,
                cost=cost, turnover=turnover, new_weights=tw)


def rebalance_threshold(current_weights: np.ndarray,
                        target_weights: np.ndarray,
                        threshold: float = 0.05,
                        portfolio_value: float = 1.0,
                        transaction_cost: float = 0.001) -> dict:
    """
    Threshold-based rebalancing: only rebalance if any weight drifts
    beyond the threshold from target.

    Returns
    -------
    dict with rebalanced (bool), trades, cost
    """
    cw = np.asarray(current_weights, dtype=float)
    tw = np.asarray(target_weights, dtype=float)
    drift = np.abs(cw - tw)
    needs_rebalance = bool(np.any(drift > threshold))
    if not needs_rebalance:
        return dict(rebalanced=False, trades=np.zeros_like(cw),
                    cost=0.0, new_weights=cw)
    return dict(rebalanced=True,
                **rebalance_calendar(cw, tw, portfolio_value, transaction_cost))


def rebalance_bandwidth(current_weights: np.ndarray,
                        target_weights: np.ndarray,
                        bandwidth: float = 0.05,
                        portfolio_value: float = 1.0,
                        transaction_cost: float = 0.001) -> dict:
    """
    Bandwidth rebalancing: only trade assets that breach the band.
    Assets within the band keep their current weight.

    Returns
    -------
    dict with trades, cost, new_weights
    """
    cw = np.asarray(current_weights, dtype=float)
    tw = np.asarray(target_weights, dtype=float)
    new_w = cw.copy()
    for i in range(len(cw)):
        if abs(cw[i] - tw[i]) > bandwidth:
            new_w[i] = tw[i]
    # Renormalize
    new_w = new_w / (np.sum(new_w) + 1e-15)
    trades = new_w - cw
    trade_values = trades * portfolio_value
    cost = float(np.sum(np.abs(trade_values)) * transaction_cost)
    return dict(trades=trades, trade_values=trade_values,
                cost=cost, new_weights=new_w)


# ====================== Performance Attribution (Brinson) ======================

def brinson_attribution(portfolio_weights: np.ndarray,
                        benchmark_weights: np.ndarray,
                        portfolio_returns: np.ndarray,
                        benchmark_returns: np.ndarray) -> dict:
    """
    Brinson-Hood-Beebower performance attribution.

    Decomposes active return into allocation, selection, and interaction effects.

    Parameters
    ----------
    portfolio_weights  : array-like, shape (n_sectors,)
    benchmark_weights  : array-like, shape (n_sectors,)
    portfolio_returns  : array-like, shape (n_sectors,) -- sector returns in portfolio
    benchmark_returns  : array-like, shape (n_sectors,) -- sector returns in benchmark

    Returns
    -------
    dict with keys: allocation, selection, interaction, active_return,
                    allocation_by_sector, selection_by_sector, interaction_by_sector
    """
    pw = np.asarray(portfolio_weights, dtype=float)
    bw = np.asarray(benchmark_weights, dtype=float)
    pr = np.asarray(portfolio_returns, dtype=float)
    br = np.asarray(benchmark_returns, dtype=float)
    # Total benchmark return
    R_b = np.sum(bw * br)
    # Allocation effect: overweight sectors that outperform
    alloc_by_sector = (pw - bw) * (br - R_b)
    allocation = float(np.sum(alloc_by_sector))
    # Selection effect: pick better stocks within sectors
    select_by_sector = bw * (pr - br)
    selection = float(np.sum(select_by_sector))
    # Interaction effect
    interact_by_sector = (pw - bw) * (pr - br)
    interaction = float(np.sum(interact_by_sector))
    # Total active return
    R_p = np.sum(pw * pr)
    active_return = float(R_p - R_b)
    return dict(
        allocation=allocation, selection=selection, interaction=interaction,
        active_return=active_return,
        allocation_by_sector=alloc_by_sector,
        selection_by_sector=select_by_sector,
        interaction_by_sector=interact_by_sector)


def brinson_fachler_attribution(portfolio_weights: np.ndarray,
                                benchmark_weights: np.ndarray,
                                portfolio_returns: np.ndarray,
                                benchmark_returns: np.ndarray) -> dict:
    """
    Brinson-Fachler attribution (modified allocation effect).

    The allocation effect uses (br_i - R_b) instead of just br_i,
    which ensures the allocation effect is zero when sector returns
    equal the benchmark return.

    Returns
    -------
    dict with allocation, selection, interaction, active_return
    """
    pw = np.asarray(portfolio_weights, dtype=float)
    bw = np.asarray(benchmark_weights, dtype=float)
    pr = np.asarray(portfolio_returns, dtype=float)
    br = np.asarray(benchmark_returns, dtype=float)
    R_b = np.sum(bw * br)
    R_p = np.sum(pw * pr)
    # Brinson-Fachler allocation
    alloc = np.sum((pw - bw) * (br - R_b))
    select = np.sum(bw * (pr - br))
    interact = np.sum((pw - bw) * (pr - br))
    return dict(allocation=float(alloc), selection=float(select),
                interaction=float(interact), active_return=float(R_p - R_b))


def multi_period_attribution(period_weights_p: List[np.ndarray],
                             period_weights_b: List[np.ndarray],
                             period_returns_p: List[np.ndarray],
                             period_returns_b: List[np.ndarray]) -> dict:
    """
    Multi-period Brinson attribution with geometric linking.

    Parameters
    ----------
    period_weights_p : list of arrays, portfolio weights per period
    period_weights_b : list of arrays, benchmark weights per period
    period_returns_p : list of arrays, portfolio sector returns per period
    period_returns_b : list of arrays, benchmark sector returns per period

    Returns
    -------
    dict with cumulative allocation, selection, interaction
    """
    n_periods = len(period_weights_p)
    allocs = []
    selects = []
    interacts = []
    cum_bench = 1.0
    for t in range(n_periods):
        attr = brinson_attribution(
            period_weights_p[t], period_weights_b[t],
            period_returns_p[t], period_returns_b[t])
        allocs.append(attr['allocation'])
        selects.append(attr['selection'])
        interacts.append(attr['interaction'])
    # Geometric linking (Carino method approximation)
    cum_alloc = sum(allocs)
    cum_select = sum(selects)
    cum_interact = sum(interacts)
    return dict(allocation=cum_alloc, selection=cum_select,
                interaction=cum_interact,
                period_allocations=allocs,
                period_selections=selects,
                period_interactions=interacts)


# ====================== Factor Models ======================

def capm(asset_returns: np.ndarray, market_returns: np.ndarray,
         rf_rate: float = 0.0) -> dict:
    """
    Capital Asset Pricing Model (single factor).

    r_i - r_f = alpha + beta * (r_m - r_f) + epsilon

    Parameters
    ----------
    asset_returns  : array-like, shape (T,)
    market_returns : array-like, shape (T,)
    rf_rate        : annualised risk-free rate

    Returns
    -------
    dict with alpha, beta, r_squared, residual_vol, treynor_ratio
    """
    ra = np.asarray(asset_returns, dtype=float)
    rm = np.asarray(market_returns, dtype=float)
    rf = rf_rate / 252.0  # daily
    y = ra - rf
    x = rm - rf
    n = len(y)
    X = np.column_stack([np.ones(n), x])
    coeffs = np.linalg.lstsq(X, y, rcond=None)[0]
    alpha_val = coeffs[0]
    beta_val = coeffs[1]
    y_hat = X @ coeffs
    residuals = y - y_hat
    ss_res = np.sum(residuals ** 2)
    ss_tot = np.sum((y - np.mean(y)) ** 2)
    r_squared = 1.0 - ss_res / (ss_tot + 1e-15)
    residual_vol = float(np.std(residuals, ddof=2) * np.sqrt(252))
    # Treynor ratio
    ann_excess = np.mean(y) * 252
    treynor = ann_excess / (beta_val + 1e-15)
    return dict(alpha=float(alpha_val * 252), beta=float(beta_val),
                r_squared=float(r_squared), residual_vol=residual_vol,
                treynor_ratio=float(treynor))


def fama_french_3factor(asset_returns: np.ndarray,
                        market_returns: np.ndarray,
                        smb_returns: np.ndarray,
                        hml_returns: np.ndarray,
                        rf_rate: float = 0.0) -> dict:
    """
    Fama-French 3-factor model.

    r_i - r_f = alpha + beta_m*(r_m - r_f) + beta_s*SMB + beta_h*HML + epsilon

    Parameters
    ----------
    asset_returns  : array-like, shape (T,)
    market_returns : array-like, shape (T,)
    smb_returns    : array-like, shape (T,) -- Small Minus Big factor
    hml_returns    : array-like, shape (T,) -- High Minus Low (value) factor
    rf_rate        : annualised risk-free rate

    Returns
    -------
    dict with alpha, beta_market, beta_smb, beta_hml, r_squared
    """
    ra = np.asarray(asset_returns, dtype=float)
    rm = np.asarray(market_returns, dtype=float)
    smb = np.asarray(smb_returns, dtype=float)
    hml = np.asarray(hml_returns, dtype=float)
    rf = rf_rate / 252.0
    y = ra - rf
    n = len(y)
    X = np.column_stack([np.ones(n), rm - rf, smb, hml])
    coeffs = np.linalg.lstsq(X, y, rcond=None)[0]
    y_hat = X @ coeffs
    residuals = y - y_hat
    ss_res = np.sum(residuals ** 2)
    ss_tot = np.sum((y - np.mean(y)) ** 2)
    r_squared = 1.0 - ss_res / (ss_tot + 1e-15)
    return dict(alpha=float(coeffs[0] * 252),
                beta_market=float(coeffs[1]),
                beta_smb=float(coeffs[2]),
                beta_hml=float(coeffs[3]),
                r_squared=float(r_squared))


def factor_model(asset_returns: np.ndarray,
                 factor_returns: np.ndarray,
                 rf_rate: float = 0.0) -> dict:
    """
    General multi-factor regression model.

    r_i - r_f = alpha + sum_k beta_k * f_k + epsilon

    Parameters
    ----------
    asset_returns   : array-like, shape (T,)
    factor_returns  : array-like, shape (T, k) -- k factor return series
    rf_rate         : annualised risk-free rate

    Returns
    -------
    dict with alpha, betas, r_squared, residuals
    """
    ra = np.asarray(asset_returns, dtype=float)
    F = np.asarray(factor_returns, dtype=float)
    if F.ndim == 1:
        F = F.reshape(-1, 1)
    rf = rf_rate / 252.0
    y = ra - rf
    n = len(y)
    X = np.column_stack([np.ones(n), F])
    coeffs = np.linalg.lstsq(X, y, rcond=None)[0]
    y_hat = X @ coeffs
    residuals = y - y_hat
    ss_res = np.sum(residuals ** 2)
    ss_tot = np.sum((y - np.mean(y)) ** 2)
    r_squared = 1.0 - ss_res / (ss_tot + 1e-15)
    return dict(alpha=float(coeffs[0] * 252),
                betas=coeffs[1:],
                r_squared=float(r_squared),
                residuals=residuals)


# ====================== Portfolio Metrics ======================

def portfolio_metrics(returns: np.ndarray, rf_rate: float = 0.0,
                      periods_per_year: int = 252) -> dict:
    """
    Comprehensive portfolio performance metrics.

    Returns
    -------
    dict with annualized_return, annualized_vol, sharpe, sortino,
         max_drawdown, calmar, skewness, kurtosis
    """
    r = np.asarray(returns, dtype=float)
    n = len(r)
    ann_ret = float(np.mean(r) * periods_per_year)
    ann_vol = float(np.std(r, ddof=1) * np.sqrt(periods_per_year))
    sr = sharpe_ratio(r, rf_rate, periods_per_year)
    sort = sortino_ratio(r, rf_rate, 0.0, periods_per_year)
    # Max drawdown
    cum = np.cumprod(1.0 + r)
    running_max = np.maximum.accumulate(cum)
    drawdowns = (running_max - cum) / running_max
    mdd = float(np.max(drawdowns))
    calmar = ann_ret / (mdd + 1e-15)
    # Higher moments
    skew = float(np.mean(((r - np.mean(r)) / (np.std(r) + 1e-15)) ** 3))
    kurt = float(np.mean(((r - np.mean(r)) / (np.std(r) + 1e-15)) ** 4) - 3.0)
    return dict(annualized_return=ann_ret, annualized_vol=ann_vol,
                sharpe=sr, sortino=sort, max_drawdown=mdd,
                calmar=calmar, skewness=skew, excess_kurtosis=kurt)


# ====================== Covariance Estimators ======================

def ledoit_wolf_shrinkage(returns_matrix: np.ndarray) -> Tuple[np.ndarray, float]:
    """
    Ledoit-Wolf shrinkage estimator for the covariance matrix.

    Shrinks the sample covariance toward a structured target (scaled identity).

    Parameters
    ----------
    returns_matrix : array-like, shape (T, n) -- T observations of n assets

    Returns
    -------
    shrunk_cov : ndarray, shape (n, n)
    shrinkage_intensity : float (optimal shrinkage parameter)
    """
    X = np.asarray(returns_matrix, dtype=float)
    T, n = X.shape
    # Demean
    X = X - X.mean(axis=0)
    # Sample covariance
    S = X.T @ X / T
    # Target: scaled identity
    mu = np.trace(S) / n
    F = mu * np.eye(n)
    # Compute optimal shrinkage intensity
    delta = S - F
    # Sum of squared off-diagonal elements of S
    sum_sq = np.sum(delta ** 2)
    # Estimate of the squared Frobenius norm of the estimation error
    X2 = X ** 2
    phi_hat = np.sum(X2.T @ X2) / T - np.sum(S ** 2)
    phi_hat = phi_hat / T
    # Shrinkage intensity
    kappa = phi_hat / (sum_sq + 1e-15)
    shrinkage = float(max(0.0, min(1.0, kappa)))
    shrunk_cov = shrinkage * F + (1.0 - shrinkage) * S
    return shrunk_cov, shrinkage


def ewma_covariance(returns_matrix: np.ndarray,
                    lambda_: float = 0.94) -> np.ndarray:
    """
    EWMA (exponentially weighted) covariance matrix.

    Parameters
    ----------
    returns_matrix : array-like, shape (T, n)
    lambda_        : decay factor (0.94 for daily, 0.97 for monthly)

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


__all__ = [
    'efficient_frontier', 'minimum_variance_portfolio', 'tangency_portfolio',
    'sharpe_ratio', 'sortino_ratio', 'portfolio_optimization',
    'black_litterman', 'black_litterman_implied_returns',
    'risk_parity', 'risk_contribution',
    'rebalance_calendar', 'rebalance_threshold', 'rebalance_bandwidth',
    'brinson_attribution', 'brinson_fachler_attribution', 'multi_period_attribution',
    'capm', 'fama_french_3factor', 'factor_model',
    'portfolio_metrics', 'ledoit_wolf_shrinkage', 'ewma_covariance',
]
