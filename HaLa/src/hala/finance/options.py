"""
Finance Options Module

Black-Scholes pricing, Greeks, binomial trees (CRR, Jarrow-Rudd, Tian),
Monte Carlo (European, Asian, barrier, lookback), Longstaff-Schwartz American,
implied volatility, put-call parity, exotic options (digital, chooser, compound),
Heston stochastic volatility model.  Pure NumPy -- no external dependencies.
"""

import numpy as np
from typing import Tuple, Optional, Callable, Dict, List


# ====================== Normal distribution helpers ======================

def _norm_cdf(x):
    """Standard normal CDF (Abramowitz & Stegun approximation)."""
    x = np.asarray(x, dtype=float)
    a1, a2, a3, a4, a5 = (0.254829592, -0.284496736, 1.421413741,
                           -1.453152027, 1.061405429)
    p = 0.3275911
    sign = np.sign(x)
    x_abs = np.abs(x)
    t = 1.0 / (1.0 + p * x_abs)
    erf = 1.0 - (((((a5 * t + a4) * t) + a3) * t + a2) * t + a1) * t * np.exp(-x_abs * x_abs)
    return 0.5 * (1.0 + sign * erf)


def _norm_pdf(x):
    """Standard normal PDF."""
    return np.exp(-0.5 * np.asarray(x, dtype=float) ** 2) / np.sqrt(2.0 * np.pi)


def _norm_ppf(p_val: float) -> float:
    """
    Approximate inverse standard-normal CDF (Beasley-Springer-Moro algorithm).

    Parameters
    ----------
    p_val : float in (0, 1)

    Returns
    -------
    z : float -- quantile such that Phi(z) = p_val
    """
    if p_val <= 0.0:
        return -10.0
    if p_val >= 1.0:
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
    if p_val < p_low:
        q = np.sqrt(-2.0 * np.log(p_val))
        return float(
            (((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
            ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0))
    elif p_val <= p_high:
        q = p_val - 0.5
        r = q * q
        return float(
            (((((a[0]*r+a[1])*r+a[2])*r+a[3])*r+a[4])*r+a[5])*q /
            (((((b[0]*r+b[1])*r+b[2])*r+b[3])*r+b[4])*r+1.0))
    else:
        q = np.sqrt(-2.0 * np.log(1.0 - p_val))
        return float(
            -(((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
            ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0))


# ====================== Black-Scholes ======================

def black_scholes(S: float, K: float, T: float, r: float, sigma: float,
                  option_type: str = 'call', q: float = 0.0) -> float:
    """
    Black-Scholes European option price with continuous dividend yield.

    Parameters
    ----------
    S     : current stock price
    K     : strike price
    T     : time to expiration (years)
    r     : risk-free rate (annualised, continuous)
    sigma : volatility (annualised)
    option_type : 'call' or 'put'
    q     : continuous dividend yield (annualised)

    Returns
    -------
    price : float
    """
    if T <= 0:
        if option_type == 'call':
            return max(S - K, 0.0)
        return max(K - S, 0.0)
    d1 = (np.log(S / K) + (r - q + 0.5 * sigma ** 2) * T) / (sigma * np.sqrt(T))
    d2 = d1 - sigma * np.sqrt(T)
    if option_type == 'call':
        return float(S * np.exp(-q * T) * _norm_cdf(d1) - K * np.exp(-r * T) * _norm_cdf(d2))
    return float(K * np.exp(-r * T) * _norm_cdf(-d2) - S * np.exp(-q * T) * _norm_cdf(-d1))


def black_scholes_call(S: float, K: float, T: float, r: float,
                       sigma: float, q: float = 0.0) -> float:
    """Black-Scholes European call price (convenience wrapper)."""
    return black_scholes(S, K, T, r, sigma, 'call', q)


def black_scholes_put(S: float, K: float, T: float, r: float,
                      sigma: float, q: float = 0.0) -> float:
    """Black-Scholes European put price (convenience wrapper)."""
    return black_scholes(S, K, T, r, sigma, 'put', q)


# ====================== Greeks ======================

def _bs_d1_d2(S: float, K: float, T: float, r: float, sigma: float,
              q: float = 0.0) -> Tuple[float, float]:
    """Compute d1 and d2 for Black-Scholes formula."""
    sqrtT = np.sqrt(T)
    d1 = (np.log(S / K) + (r - q + 0.5 * sigma ** 2) * T) / (sigma * sqrtT)
    d2 = d1 - sigma * sqrtT
    return float(d1), float(d2)


def bs_delta(S: float, K: float, T: float, r: float, sigma: float,
             option_type: str = 'call', q: float = 0.0) -> float:
    """
    Black-Scholes delta: dV/dS.

    Parameters
    ----------
    S, K, T, r, sigma : standard BS parameters
    option_type : 'call' or 'put'
    q : continuous dividend yield

    Returns
    -------
    delta : float
    """
    if T <= 0:
        if option_type == 'call':
            return 1.0 if S > K else 0.0
        return -1.0 if S < K else 0.0
    d1, _ = _bs_d1_d2(S, K, T, r, sigma, q)
    if option_type == 'call':
        return float(np.exp(-q * T) * _norm_cdf(d1))
    return float(np.exp(-q * T) * (_norm_cdf(d1) - 1.0))


def bs_gamma(S: float, K: float, T: float, r: float, sigma: float,
             q: float = 0.0) -> float:
    """
    Black-Scholes gamma: d^2V/dS^2.  Same for calls and puts.

    Returns
    -------
    gamma : float
    """
    if T <= 0:
        return 0.0
    d1, _ = _bs_d1_d2(S, K, T, r, sigma, q)
    return float(np.exp(-q * T) * _norm_pdf(d1) / (S * sigma * np.sqrt(T)))


def bs_theta(S: float, K: float, T: float, r: float, sigma: float,
             option_type: str = 'call', q: float = 0.0) -> float:
    """
    Black-Scholes theta: dV/dT (per calendar day, divided by 365).

    Returns
    -------
    theta : float
    """
    if T <= 0:
        return 0.0
    d1, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    sqrtT = np.sqrt(T)
    term1 = -S * np.exp(-q * T) * _norm_pdf(d1) * sigma / (2.0 * sqrtT)
    if option_type == 'call':
        term2 = -r * K * np.exp(-r * T) * _norm_cdf(d2)
        term3 = q * S * np.exp(-q * T) * _norm_cdf(d1)
        return float((term1 + term2 + term3) / 365.0)
    else:
        term2 = r * K * np.exp(-r * T) * _norm_cdf(-d2)
        term3 = -q * S * np.exp(-q * T) * _norm_cdf(-d1)
        return float((term1 + term2 + term3) / 365.0)


def bs_vega(S: float, K: float, T: float, r: float, sigma: float,
            q: float = 0.0) -> float:
    """
    Black-Scholes vega: dV/d(sigma). Per 1 pct move (divided by 100).
    Same for calls and puts.

    Returns
    -------
    vega : float
    """
    if T <= 0:
        return 0.0
    d1, _ = _bs_d1_d2(S, K, T, r, sigma, q)
    return float(S * np.exp(-q * T) * _norm_pdf(d1) * np.sqrt(T) / 100.0)


def bs_rho(S: float, K: float, T: float, r: float, sigma: float,
           option_type: str = 'call', q: float = 0.0) -> float:
    """
    Black-Scholes rho: dV/dr. Per 1 pct move (divided by 100).

    Returns
    -------
    rho : float
    """
    if T <= 0:
        return 0.0
    _, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    if option_type == 'call':
        return float(K * T * np.exp(-r * T) * _norm_cdf(d2) / 100.0)
    return float(-K * T * np.exp(-r * T) * _norm_cdf(-d2) / 100.0)


def bs_vanna(S: float, K: float, T: float, r: float, sigma: float,
             q: float = 0.0) -> float:
    """Vanna: d^2V/(dS d(sigma)) = d(delta)/d(sigma)."""
    if T <= 0:
        return 0.0
    d1, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    return float(-np.exp(-q * T) * _norm_pdf(d1) * d2 / sigma)


def bs_volga(S: float, K: float, T: float, r: float, sigma: float,
             q: float = 0.0) -> float:
    """Volga (vomma): d^2V/d(sigma)^2."""
    if T <= 0:
        return 0.0
    d1, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    v = S * np.exp(-q * T) * _norm_pdf(d1) * np.sqrt(T)
    return float(v * d1 * d2 / sigma)


def bs_charm(S: float, K: float, T: float, r: float, sigma: float,
             option_type: str = 'call', q: float = 0.0) -> float:
    """Charm: d(delta)/dT (per calendar day)."""
    if T <= 0:
        return 0.0
    d1, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    sqrtT = np.sqrt(T)
    pdf_d1 = float(_norm_pdf(d1))
    if option_type == 'call':
        result = q * np.exp(-q * T) * _norm_cdf(d1) - np.exp(-q * T) * pdf_d1 * (
            2.0 * (r - q) * T - d2 * sigma * sqrtT) / (2.0 * T * sigma * sqrtT)
    else:
        result = -q * np.exp(-q * T) * _norm_cdf(-d1) - np.exp(-q * T) * pdf_d1 * (
            2.0 * (r - q) * T - d2 * sigma * sqrtT) / (2.0 * T * sigma * sqrtT)
    return float(result / 365.0)


def bs_speed(S: float, K: float, T: float, r: float, sigma: float,
             q: float = 0.0) -> float:
    """Speed: d^3V/dS^3 = d(gamma)/dS."""
    if T <= 0:
        return 0.0
    d1, _ = _bs_d1_d2(S, K, T, r, sigma, q)
    sqrtT = np.sqrt(T)
    g = bs_gamma(S, K, T, r, sigma, q)
    return float(-g / S * (d1 / (sigma * sqrtT) + 1.0))


def bs_color(S: float, K: float, T: float, r: float, sigma: float,
             q: float = 0.0) -> float:
    """Color: d(gamma)/dT (per calendar day)."""
    if T <= 0:
        return 0.0
    d1, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    sqrtT = np.sqrt(T)
    pdf_d1 = float(_norm_pdf(d1))
    result = -np.exp(-q * T) * pdf_d1 / (2.0 * S * T * sigma * sqrtT) * (
        2.0 * q * T + 1.0 + (2.0 * (r - q) * T - d2 * sigma * sqrtT) / (sigma * sqrtT) * d1)
    return float(result / 365.0)


def black_scholes_greeks(S: float, K: float, T: float, r: float,
                         sigma: float, q: float = 0.0) -> dict:
    """
    All first-order and selected second-order Greeks for European call and put.

    Returns
    -------
    dict with keys: delta_call, delta_put, gamma, theta_call, theta_put,
                    vega, rho_call, rho_put, vanna, volga, charm_call,
                    charm_put, speed, color
    """
    if T <= 0:
        keys = ('delta_call', 'delta_put', 'gamma', 'theta_call', 'theta_put',
                'vega', 'rho_call', 'rho_put', 'vanna', 'volga',
                'charm_call', 'charm_put', 'speed', 'color')
        return {k: 0.0 for k in keys}
    d1, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    sqrtT = np.sqrt(T)
    nd1 = float(_norm_cdf(d1))
    nd2 = float(_norm_cdf(d2))
    pd1 = float(_norm_pdf(d1))
    eq = np.exp(-q * T)
    er = np.exp(-r * T)
    delta_call_v = eq * nd1
    delta_put_v = eq * (nd1 - 1.0)
    gamma_v = eq * pd1 / (S * sigma * sqrtT)
    theta_call_v = (-(S * eq * pd1 * sigma) / (2.0 * sqrtT)
                    - r * K * er * nd2 + q * S * eq * nd1) / 365.0
    theta_put_v = (-(S * eq * pd1 * sigma) / (2.0 * sqrtT)
                   + r * K * er * float(_norm_cdf(-d2))
                   - q * S * eq * float(_norm_cdf(-d1))) / 365.0
    vega_v = S * eq * pd1 * sqrtT / 100.0
    rho_call_v = K * T * er * nd2 / 100.0
    rho_put_v = -K * T * er * float(_norm_cdf(-d2)) / 100.0
    vanna_v = -eq * pd1 * d2 / sigma
    volga_v = S * eq * pd1 * sqrtT * d1 * d2 / sigma
    speed_v = -gamma_v / S * (d1 / (sigma * sqrtT) + 1.0)
    color_v = -eq * pd1 / (2.0 * S * T * sigma * sqrtT) * (
        2.0 * q * T + 1.0 + (2.0 * (r - q) * T - d2 * sigma * sqrtT) / (sigma * sqrtT) * d1) / 365.0
    return dict(
        delta_call=delta_call_v, delta_put=delta_put_v, gamma=gamma_v,
        theta_call=theta_call_v, theta_put=theta_put_v, vega=vega_v,
        rho_call=rho_call_v, rho_put=rho_put_v, vanna=vanna_v, volga=volga_v,
        charm_call=bs_charm(S, K, T, r, sigma, 'call', q),
        charm_put=bs_charm(S, K, T, r, sigma, 'put', q),
        speed=speed_v, color=color_v)


# ====================== Binomial Tree ======================

def binomial_tree(S: float, K: float, T: float, r: float, sigma: float,
                  n_steps: int = 100, option_type: str = 'call',
                  american: bool = False, q: float = 0.0) -> float:
    """
    CRR (Cox-Ross-Rubinstein) binomial-tree option pricer.

    Parameters
    ----------
    n_steps  : number of time steps
    american : if True, allow early exercise
    q        : continuous dividend yield

    Returns
    -------
    price : float
    """
    dt = T / n_steps
    u = np.exp(sigma * np.sqrt(dt))
    d = 1.0 / u
    p = (np.exp((r - q) * dt) - d) / (u - d)
    disc = np.exp(-r * dt)
    # Terminal asset prices
    prices = S * u ** np.arange(n_steps, -1, -1) * d ** np.arange(0, n_steps + 1)
    if option_type == 'call':
        values = np.maximum(prices - K, 0.0)
    else:
        values = np.maximum(K - prices, 0.0)
    for step in range(n_steps - 1, -1, -1):
        values = disc * (p * values[:-1] + (1.0 - p) * values[1:])
        if american:
            asset = S * u ** np.arange(step, -1, -1) * d ** np.arange(0, step + 1)
            if option_type == 'call':
                exercise = np.maximum(asset - K, 0.0)
            else:
                exercise = np.maximum(K - asset, 0.0)
            values = np.maximum(values, exercise)
    return float(values[0])


def binomial_tree_jr(S: float, K: float, T: float, r: float, sigma: float,
                     n_steps: int = 100, option_type: str = 'call',
                     american: bool = False, q: float = 0.0) -> float:
    """
    Jarrow-Rudd (equal probability) binomial tree.

    Uses u and d chosen so that the risk-neutral probability is exactly 0.5,
    matching the first two moments of the lognormal distribution.

    Returns
    -------
    price : float
    """
    dt = T / n_steps
    nu = r - q - 0.5 * sigma ** 2
    u = np.exp(nu * dt + sigma * np.sqrt(dt))
    d = np.exp(nu * dt - sigma * np.sqrt(dt))
    p = 0.5
    disc = np.exp(-r * dt)
    prices = S * u ** np.arange(n_steps, -1, -1) * d ** np.arange(0, n_steps + 1)
    if option_type == 'call':
        values = np.maximum(prices - K, 0.0)
    else:
        values = np.maximum(K - prices, 0.0)
    for step in range(n_steps - 1, -1, -1):
        values = disc * (p * values[:-1] + (1.0 - p) * values[1:])
        if american:
            asset = S * u ** np.arange(step, -1, -1) * d ** np.arange(0, step + 1)
            if option_type == 'call':
                exercise = np.maximum(asset - K, 0.0)
            else:
                exercise = np.maximum(K - asset, 0.0)
            values = np.maximum(values, exercise)
    return float(values[0])


def binomial_tree_tian(S: float, K: float, T: float, r: float, sigma: float,
                       n_steps: int = 100, option_type: str = 'call',
                       american: bool = False, q: float = 0.0) -> float:
    """
    Tian binomial tree (moment-matching to third order).

    Matches the first three moments of the lognormal distribution,
    providing better convergence for fewer steps.

    Returns
    -------
    price : float
    """
    dt = T / n_steps
    V = np.exp(sigma ** 2 * dt)
    M = np.exp((r - q) * dt)
    u = 0.5 * M * V * (V + 1.0 + np.sqrt(V ** 2 + 2.0 * V - 3.0))
    d = 0.5 * M * V * (V + 1.0 - np.sqrt(V ** 2 + 2.0 * V - 3.0))
    p = (M - d) / (u - d)
    disc = np.exp(-r * dt)
    prices = np.zeros(n_steps + 1)
    for i in range(n_steps + 1):
        prices[i] = S * u ** (n_steps - i) * d ** i
    if option_type == 'call':
        values = np.maximum(prices - K, 0.0)
    else:
        values = np.maximum(K - prices, 0.0)
    for step in range(n_steps - 1, -1, -1):
        values = disc * (p * values[:-1] + (1.0 - p) * values[1:])
        if american:
            asset_prices = np.zeros(step + 1)
            for i in range(step + 1):
                asset_prices[i] = S * u ** (step - i) * d ** i
            if option_type == 'call':
                exercise = np.maximum(asset_prices - K, 0.0)
            else:
                exercise = np.maximum(K - asset_prices, 0.0)
            values = np.maximum(values, exercise)
    return float(values[0])


def binomial_greeks(S: float, K: float, T: float, r: float, sigma: float,
                    n_steps: int = 200, option_type: str = 'call',
                    american: bool = False, q: float = 0.0) -> dict:
    """
    Compute delta, gamma, and theta from a binomial tree.

    Uses the first few time steps of the tree to extract Greeks numerically.

    Returns
    -------
    dict with keys: delta, gamma, theta
    """
    dt = T / n_steps
    u = np.exp(sigma * np.sqrt(dt))
    d = 1.0 / u
    p = (np.exp((r - q) * dt) - d) / (u - d)
    disc = np.exp(-r * dt)
    # Build full tree values
    prices = S * u ** np.arange(n_steps, -1, -1) * d ** np.arange(0, n_steps + 1)
    if option_type == 'call':
        values = np.maximum(prices - K, 0.0)
    else:
        values = np.maximum(K - prices, 0.0)
    # Store values at steps n, n-1, n-2
    v_at = {}
    for step in range(n_steps - 1, -1, -1):
        values = disc * (p * values[:-1] + (1.0 - p) * values[1:])
        if american:
            asset = S * u ** np.arange(step, -1, -1) * d ** np.arange(0, step + 1)
            if option_type == 'call':
                exercise = np.maximum(asset - K, 0.0)
            else:
                exercise = np.maximum(K - asset, 0.0)
            values = np.maximum(values, exercise)
        if step <= 2:
            v_at[step] = values.copy()
    # Delta from step 1
    f10 = v_at[1][0]  # up
    f11 = v_at[1][1]  # down
    S_u = S * u
    S_d = S * d
    delta_v = (f10 - f11) / (S_u - S_d)
    # Gamma from step 2
    f20 = v_at[2][0]  # uu
    f21 = v_at[2][1]  # ud
    f22 = v_at[2][2]  # dd
    S_uu = S * u * u
    S_dd = S * d * d
    delta_up = (f20 - f21) / (S_uu - S)
    delta_dn = (f21 - f22) / (S - S_dd)
    gamma_v = (delta_up - delta_dn) / (0.5 * (S_uu - S_dd))
    # Theta from step 2 center node
    theta_v = (f21 - v_at[0][0]) / (2.0 * dt) / 365.0
    return dict(delta=float(delta_v), gamma=float(gamma_v), theta=float(theta_v))


# ====================== Implied Volatility ======================

def implied_volatility(market_price: float, S: float, K: float, T: float,
                       r: float, option_type: str = 'call',
                       tol: float = 1e-7, max_iter: int = 100,
                       q: float = 0.0) -> float:
    """
    Newton-Raphson implied volatility solver with bisection fallback.

    Parameters
    ----------
    market_price : observed option price
    S, K, T, r   : standard BS parameters
    option_type   : 'call' or 'put'
    tol           : convergence tolerance
    max_iter      : max Newton iterations
    q             : continuous dividend yield

    Returns
    -------
    sigma : float (annualised implied vol)
    """
    # Brenner-Subrahmanyam initial guess
    sigma = np.sqrt(2.0 * np.pi / T) * market_price / S if T > 0 else 0.25
    sigma = max(0.01, min(sigma, 5.0))
    for _ in range(max_iter):
        price = black_scholes(S, K, T, r, sigma, option_type, q)
        diff = price - market_price
        if abs(diff) < tol:
            return sigma
        sqrtT = np.sqrt(T)
        d1 = (np.log(S / K) + (r - q + 0.5 * sigma ** 2) * T) / (sigma * sqrtT)
        vega_raw = S * np.exp(-q * T) * float(_norm_pdf(d1)) * sqrtT
        if abs(vega_raw) < 1e-12:
            break
        sigma -= diff / vega_raw
        sigma = max(1e-4, min(sigma, 10.0))
    # Bisection fallback
    lo, hi = 1e-4, 10.0
    for _ in range(200):
        mid = 0.5 * (lo + hi)
        p = black_scholes(S, K, T, r, mid, option_type, q)
        if abs(p - market_price) < tol:
            return mid
        if p > market_price:
            hi = mid
        else:
            lo = mid
    return mid


def implied_volatility_surface(market_prices: np.ndarray, S: float,
                               strikes: np.ndarray, maturities: np.ndarray,
                               r: float, option_type: str = 'call',
                               q: float = 0.0) -> np.ndarray:
    """
    Compute an implied volatility surface from a grid of option prices.

    Parameters
    ----------
    market_prices : ndarray, shape (n_strikes, n_maturities)
    strikes       : ndarray, shape (n_strikes,)
    maturities    : ndarray, shape (n_maturities,)

    Returns
    -------
    iv_surface : ndarray, shape (n_strikes, n_maturities)
    """
    nk = len(strikes)
    nt = len(maturities)
    iv = np.full((nk, nt), np.nan)
    for i in range(nk):
        for j in range(nt):
            try:
                iv[i, j] = implied_volatility(
                    market_prices[i, j], S, strikes[i], maturities[j],
                    r, option_type, q=q)
            except Exception:
                pass
    return iv


# ====================== Put-Call Parity ======================

def put_call_parity(call_price: float, S: float, K: float, T: float,
                    r: float, q: float = 0.0) -> dict:
    """
    Verify / compute put-call parity: C - P = S*exp(-qT) - K*exp(-rT).

    Returns
    -------
    dict with 'put_from_call', 'parity_rhs', 'parity_error'
    """
    pv_K = K * np.exp(-r * T)
    fwd_S = S * np.exp(-q * T)
    put_from_call = call_price - fwd_S + pv_K
    parity_rhs = fwd_S - pv_K
    parity_lhs = call_price - put_from_call
    return dict(put_from_call=float(put_from_call),
                parity_rhs=float(parity_rhs),
                parity_error=float(abs(parity_lhs - parity_rhs)))


# ====================== Monte Carlo ======================

def monte_carlo_option(S: float, K: float, T: float, r: float, sigma: float,
                       n_paths: int = 100000, option_type: str = 'call',
                       payoff_func: Callable = None,
                       q: float = 0.0) -> Tuple[float, float]:
    """
    Monte Carlo European option pricer with antithetic variates.

    Parameters
    ----------
    payoff_func : callable(ST) -> payoff array, optional
        Custom payoff; overrides option_type when provided.
    q : continuous dividend yield

    Returns
    -------
    price, std_error : float
    """
    half = n_paths // 2
    Z = np.random.randn(half)
    Z = np.concatenate([Z, -Z])
    ST = S * np.exp((r - q - 0.5 * sigma ** 2) * T + sigma * np.sqrt(T) * Z)
    if payoff_func is not None:
        payoffs = payoff_func(ST)
    elif option_type == 'call':
        payoffs = np.maximum(ST - K, 0.0)
    else:
        payoffs = np.maximum(K - ST, 0.0)
    disc_payoffs = np.exp(-r * T) * payoffs
    price = float(np.mean(disc_payoffs))
    se = float(np.std(disc_payoffs) / np.sqrt(len(disc_payoffs)))
    return price, se


def monte_carlo_control_variate(S: float, K: float, T: float, r: float,
                                sigma: float, n_paths: int = 100000,
                                option_type: str = 'call',
                                q: float = 0.0) -> Tuple[float, float]:
    """
    Monte Carlo with control variate (geometric Asian as control).

    Uses the terminal stock price as a control variate with known
    expectation S*exp((r-q)*T) to reduce variance.

    Returns
    -------
    price, std_error : float
    """
    half = n_paths // 2
    Z = np.random.randn(half)
    Z = np.concatenate([Z, -Z])
    ST = S * np.exp((r - q - 0.5 * sigma ** 2) * T + sigma * np.sqrt(T) * Z)
    if option_type == 'call':
        payoffs = np.maximum(ST - K, 0.0)
    else:
        payoffs = np.maximum(K - ST, 0.0)
    disc_payoffs = np.exp(-r * T) * payoffs
    # Control variate: ST itself
    cv = np.exp(-r * T) * ST
    cv_mean = S * np.exp(-q * T)  # known expectation of discounted ST
    # Optimal beta
    cov_xy = np.cov(disc_payoffs, cv)[0, 1]
    var_cv = np.var(cv, ddof=1)
    if var_cv > 1e-15:
        beta_opt = cov_xy / var_cv
    else:
        beta_opt = 0.0
    adjusted = disc_payoffs - beta_opt * (cv - cv_mean)
    price = float(np.mean(adjusted))
    se = float(np.std(adjusted) / np.sqrt(len(adjusted)))
    return price, se


# ====================== Asian Option (MC) ======================

def asian_option_mc(S: float, K: float, T: float, r: float, sigma: float,
                    n_paths: int = 100000, avg_type: str = 'arithmetic',
                    n_steps: int = 252, option_type: str = 'call',
                    q: float = 0.0) -> Tuple[float, float]:
    """
    Asian option priced by Monte Carlo.

    Parameters
    ----------
    avg_type : 'arithmetic' or 'geometric'

    Returns
    -------
    price, std_error : float
    """
    dt = T / n_steps
    nudt = (r - q - 0.5 * sigma ** 2) * dt
    sigdt = sigma * np.sqrt(dt)
    Z = np.random.randn(n_paths, n_steps)
    log_S = np.log(S) + np.cumsum(nudt + sigdt * Z, axis=1)
    S_paths = np.exp(log_S)
    if avg_type == 'arithmetic':
        avg = np.mean(S_paths, axis=1)
    else:
        avg = np.exp(np.mean(log_S, axis=1))
    if option_type == 'call':
        payoffs = np.maximum(avg - K, 0.0)
    else:
        payoffs = np.maximum(K - avg, 0.0)
    disc = np.exp(-r * T)
    price = float(disc * np.mean(payoffs))
    se = float(disc * np.std(payoffs) / np.sqrt(n_paths))
    return price, se


def asian_geometric_exact(S: float, K: float, T: float, r: float,
                          sigma: float, n_steps: int = 252,
                          option_type: str = 'call',
                          q: float = 0.0) -> float:
    """
    Closed-form price for a geometric average Asian option (continuous approx).

    Uses the fact that the geometric average of a lognormal is lognormal.

    Returns
    -------
    price : float
    """
    sigma_a = sigma / np.sqrt(3.0)
    r_a = 0.5 * (r - q - 0.5 * sigma ** 2) + 0.5 * sigma_a ** 2
    d1 = (np.log(S / K) + (r_a + 0.5 * sigma_a ** 2) * T) / (sigma_a * np.sqrt(T))
    d2 = d1 - sigma_a * np.sqrt(T)
    if option_type == 'call':
        price = S * np.exp((r_a - r) * T) * _norm_cdf(d1) - K * np.exp(-r * T) * _norm_cdf(d2)
    else:
        price = K * np.exp(-r * T) * _norm_cdf(-d2) - S * np.exp((r_a - r) * T) * _norm_cdf(-d1)
    return float(price)


# ====================== Barrier Option (MC) ======================

def barrier_option(S: float, K: float, T: float, r: float, sigma: float,
                   barrier: float, barrier_type: str = 'down-and-out',
                   option_type: str = 'call',
                   n_paths: int = 100000, n_steps: int = 252,
                   q: float = 0.0) -> Tuple[float, float]:
    """
    Barrier option priced by Monte Carlo.

    Parameters
    ----------
    barrier_type : 'down-and-out', 'down-and-in', 'up-and-out', 'up-and-in'

    Returns
    -------
    price, std_error : float
    """
    dt = T / n_steps
    nudt = (r - q - 0.5 * sigma ** 2) * dt
    sigdt = sigma * np.sqrt(dt)
    Z = np.random.randn(n_paths, n_steps)
    log_S = np.log(S) + np.cumsum(nudt + sigdt * Z, axis=1)
    S_paths = np.exp(log_S)
    ST = S_paths[:, -1]
    if 'down' in barrier_type:
        hit = np.any(S_paths <= barrier, axis=1)
    else:
        hit = np.any(S_paths >= barrier, axis=1)
    if option_type == 'call':
        payoffs = np.maximum(ST - K, 0.0)
    else:
        payoffs = np.maximum(K - ST, 0.0)
    if 'out' in barrier_type:
        payoffs[hit] = 0.0
    else:
        payoffs[~hit] = 0.0
    disc = np.exp(-r * T)
    price = float(disc * np.mean(payoffs))
    se = float(disc * np.std(payoffs) / np.sqrt(n_paths))
    return price, se


def barrier_down_out_call_analytical(S: float, K: float, T: float,
                                     r: float, sigma: float,
                                     barrier: float,
                                     q: float = 0.0) -> float:
    """
    Analytical price for a down-and-out European call (barrier < S, barrier < K).

    Uses the reflection principle for geometric Brownian motion.

    Returns
    -------
    price : float
    """
    if S <= barrier:
        return 0.0
    lam = (r - q + 0.5 * sigma ** 2) / (sigma ** 2)
    sqrtT = np.sqrt(T)
    x1 = np.log(S / barrier) / (sigma * sqrtT) + lam * sigma * sqrtT
    y1 = np.log(barrier / S) / (sigma * sqrtT) + lam * sigma * sqrtT
    vanilla = black_scholes(S, K, T, r, sigma, "call", q)
    rebate = (barrier / S) ** (2.0 * lam) * black_scholes(
        barrier ** 2 / S, K, T, r, sigma, "call", q)
    return float(max(vanilla - rebate, 0.0))


# ====================== Lookback Option (MC) ======================

def lookback_option(S: float, T: float, r: float, sigma: float,
                    n_paths: int = 100000, n_steps: int = 252,
                    option_type: str = 'call',
                    lookback_type: str = 'floating',
                    K: float = None, q: float = 0.0) -> Tuple[float, float]:
    """
    Lookback option priced by Monte Carlo.

    Parameters
    ----------
    lookback_type : 'floating' or 'fixed'
        floating: strike is set to min (call) or max (put) of path
        fixed: payoff based on max (call) or min (put) of path vs K
    K : strike for fixed lookback (ignored for floating)

    Returns
    -------
    price, std_error : float
    """
    dt = T / n_steps
    nudt = (r - q - 0.5 * sigma ** 2) * dt
    sigdt = sigma * np.sqrt(dt)
    Z = np.random.randn(n_paths, n_steps)
    log_S = np.log(S) + np.cumsum(nudt + sigdt * Z, axis=1)
    S_paths = np.exp(log_S)
    # Include initial price
    S_full = np.column_stack([np.full(n_paths, S), S_paths])
    ST = S_paths[:, -1]
    S_max = np.max(S_full, axis=1)
    S_min = np.min(S_full, axis=1)
    if lookback_type == 'floating':
        if option_type == 'call':
            payoffs = ST - S_min
        else:
            payoffs = S_max - ST
    else:
        if K is None:
            K = S
        if option_type == 'call':
            payoffs = np.maximum(S_max - K, 0.0)
        else:
            payoffs = np.maximum(K - S_min, 0.0)
    disc = np.exp(-r * T)
    price = float(disc * np.mean(payoffs))
    se = float(disc * np.std(payoffs) / np.sqrt(n_paths))
    return price, se


# ====================== Longstaff-Schwartz American MC ======================

def longstaff_schwartz(S: float, K: float, T: float, r: float, sigma: float,
                       n_paths: int = 50000, n_steps: int = 100,
                       option_type: str = 'put',
                       q: float = 0.0, poly_degree: int = 3) -> float:
    """
    Longstaff-Schwartz least-squares Monte Carlo for American options.

    Uses polynomial regression on the stock price to estimate the
    continuation value at each exercise date.

    Parameters
    ----------
    poly_degree : degree of polynomial basis for regression

    Returns
    -------
    price : float
    """
    dt = T / n_steps
    disc = np.exp(-r * dt)
    nudt = (r - q - 0.5 * sigma ** 2) * dt
    sigdt = sigma * np.sqrt(dt)
    # Simulate paths
    Z = np.random.randn(n_paths, n_steps)
    log_S = np.log(S) + np.cumsum(nudt + sigdt * Z, axis=1)
    S_paths = np.exp(log_S)
    S_paths = np.column_stack([np.full(n_paths, S), S_paths])
    # Payoff at each time step
    if option_type == 'call':
        payoff_matrix = np.maximum(S_paths - K, 0.0)
    else:
        payoff_matrix = np.maximum(K - S_paths, 0.0)
    # Cash flow matrix (what each path receives)
    cashflows = payoff_matrix[:, -1].copy()
    exercise_time = np.full(n_paths, n_steps)
    # Backward induction
    for t in range(n_steps - 1, 0, -1):
        itm = payoff_matrix[:, t] > 0
        if np.sum(itm) < poly_degree + 1:
            continue
        # Discounted future cashflows for ITM paths
        steps_ahead = exercise_time[itm] - t
        Y = cashflows[itm] * disc ** steps_ahead
        X = S_paths[itm, t]
        # Polynomial regression
        X_norm = (X - np.mean(X)) / (np.std(X) + 1e-10)
        basis = np.column_stack([X_norm ** k for k in range(poly_degree + 1)])
        try:
            coeffs = np.linalg.lstsq(basis, Y, rcond=None)[0]
            continuation = basis @ coeffs
        except np.linalg.LinAlgError:
            continue
        # Exercise decision
        exercise_val = payoff_matrix[itm, t]
        exercise_mask = exercise_val >= continuation
        itm_indices = np.where(itm)[0]
        exercise_indices = itm_indices[exercise_mask]
        cashflows[exercise_indices] = payoff_matrix[exercise_indices, t]
        exercise_time[exercise_indices] = t
    # Discount all cashflows to time 0
    disc_factors = disc ** exercise_time
    price = float(np.mean(cashflows * disc_factors))
    return price


# ====================== Digital / Binary Options ======================

def digital_option(S: float, K: float, T: float, r: float, sigma: float,
                   option_type: str = 'call', style: str = 'cash-or-nothing',
                   payout: float = 1.0, q: float = 0.0) -> float:
    """
    Digital (binary) option pricing via Black-Scholes.

    Parameters
    ----------
    style : 'cash-or-nothing' or 'asset-or-nothing'
    payout : cash amount for cash-or-nothing (default 1.0)

    Returns
    -------
    price : float
    """
    if T <= 0:
        if style == 'cash-or-nothing':
            if option_type == 'call':
                return payout if S > K else 0.0
            return payout if S < K else 0.0
        else:
            if option_type == 'call':
                return S if S > K else 0.0
            return S if S < K else 0.0
    d1, d2 = _bs_d1_d2(S, K, T, r, sigma, q)
    if style == 'cash-or-nothing':
        if option_type == 'call':
            return float(payout * np.exp(-r * T) * _norm_cdf(d2))
        return float(payout * np.exp(-r * T) * _norm_cdf(-d2))
    else:  # asset-or-nothing
        if option_type == 'call':
            return float(S * np.exp(-q * T) * _norm_cdf(d1))
        return float(S * np.exp(-q * T) * _norm_cdf(-d1))


# ====================== Chooser Option ======================

def chooser_option(S: float, K: float, T: float, t_choose: float,
                   r: float, sigma: float, q: float = 0.0) -> float:
    """
    Simple chooser option (Rubinstein 1991).

    At time t_choose, the holder chooses whether the option is a call or put.
    Both the call and put have the same strike K and expiry T.

    Uses the identity: chooser = call(T) + put(t_choose, K*exp(-(r-q)(T-t_choose)))

    Parameters
    ----------
    t_choose : time at which the choice is made (t_choose <= T)

    Returns
    -------
    price : float
    """
    if t_choose >= T:
        # At expiry, chooser = max(call, put) = call + put (one is zero)
        c = black_scholes(S, K, T, r, sigma, "call", q)
        p = black_scholes(S, K, T, r, sigma, "put", q)
        return max(c, p)
    # Rubinstein decomposition
    call_price = black_scholes(S, K, T, r, sigma, "call", q)
    K_adj = K * np.exp(-(r - q) * (T - t_choose))
    put_price = black_scholes(S, K_adj, t_choose, r, sigma, "put", q)
    return float(call_price + put_price)


# ====================== Compound Option ======================

def compound_option(S: float, K_inner: float, K_outer: float,
                    T_inner: float, T_outer: float,
                    r: float, sigma: float,
                    inner_type: str = 'call', outer_type: str = 'call',
                    q: float = 0.0,
                    n_paths: int = 100000) -> Tuple[float, float]:
    """
    Compound option (option on an option) priced by Monte Carlo.

    At T_outer, the holder decides whether to exercise the outer option.
    If exercised, they receive the inner option (which expires at T_inner).

    Parameters
    ----------
    K_inner : strike of the inner (underlying) option
    K_outer : strike (premium) of the outer option
    T_inner : expiry of the inner option (T_inner > T_outer)
    T_outer : expiry of the outer option
    inner_type, outer_type : "call" or "put"

    Returns
    -------
    price, std_error : float
    """
    half = n_paths // 2
    Z1 = np.random.randn(half)
    Z1 = np.concatenate([Z1, -Z1])
    # Stock price at T_outer
    S_outer = S * np.exp((r - q - 0.5 * sigma ** 2) * T_outer + sigma * np.sqrt(T_outer) * Z1)
    # Value of inner option at T_outer
    T_remaining = T_inner - T_outer
    inner_values = np.array([
        black_scholes(s, K_inner, T_remaining, r, sigma, inner_type, q)
        for s in S_outer])
    # Outer option payoff
    if outer_type == 'call':
        payoffs = np.maximum(inner_values - K_outer, 0.0)
    else:
        payoffs = np.maximum(K_outer - inner_values, 0.0)
    disc = np.exp(-r * T_outer)
    price = float(disc * np.mean(payoffs))
    se = float(disc * np.std(payoffs) / np.sqrt(n_paths))
    return price, se


# ====================== Heston Stochastic Volatility ======================

def heston_mc(S: float, K: float, T: float, r: float,
              v0: float, kappa: float, theta: float,
              xi: float, rho: float,
              n_paths: int = 100000, n_steps: int = 252,
              option_type: str = 'call',
              q: float = 0.0) -> Tuple[float, float]:
    """
    Heston stochastic volatility model priced by Monte Carlo.

    dS = (r - q) S dt + sqrt(v) S dW1
    dv = kappa (theta - v) dt + xi sqrt(v) dW2
    corr(dW1, dW2) = rho

    Parameters
    ----------
    v0    : initial variance
    kappa : mean reversion speed
    theta : long-run variance
    xi    : vol of vol
    rho   : correlation between stock and variance Brownian motions

    Returns
    -------
    price, std_error : float
    """
    dt = T / n_steps
    sqrt_dt = np.sqrt(dt)
    # Correlated Brownian motions
    Z1 = np.random.randn(n_paths, n_steps)
    Z2 = np.random.randn(n_paths, n_steps)
    W1 = Z1
    W2 = rho * Z1 + np.sqrt(1.0 - rho ** 2) * Z2
    # Initialize
    S_t = np.full(n_paths, float(S))
    v_t = np.full(n_paths, float(v0))
    # Euler-Maruyama with full truncation
    for t in range(n_steps):
        v_pos = np.maximum(v_t, 0.0)
        sqrt_v = np.sqrt(v_pos)
        S_t = S_t * np.exp((r - q - 0.5 * v_pos) * dt + sqrt_v * sqrt_dt * W1[:, t])
        v_t = v_t + kappa * (theta - v_pos) * dt + xi * sqrt_v * sqrt_dt * W2[:, t]
        v_t = np.maximum(v_t, 0.0)
    if option_type == 'call':
        payoffs = np.maximum(S_t - K, 0.0)
    else:
        payoffs = np.maximum(K - S_t, 0.0)
    disc = np.exp(-r * T)
    price = float(disc * np.mean(payoffs))
    se = float(disc * np.std(payoffs) / np.sqrt(n_paths))
    return price, se


def _heston_char_func(u, S: float, K: float, T: float, r: float,
                      v0: float, kappa: float, theta: float,
                      xi: float, rho: float, q: float = 0.0):
    """
    Heston model characteristic function for semi-analytical pricing.

    phi(u) = E[exp(i*u*ln(S_T))]
    """
    i = 1j
    x = np.log(S)
    d_val = np.sqrt((rho * xi * i * u - kappa) ** 2 + xi ** 2 * (i * u + u ** 2))
    g = (kappa - rho * xi * i * u - d_val) / (kappa - rho * xi * i * u + d_val)
    C = (r - q) * i * u * T + kappa * theta / (xi ** 2) * (
        (kappa - rho * xi * i * u - d_val) * T - 2.0 * np.log(
            (1.0 - g * np.exp(-d_val * T)) / (1.0 - g)))
    D = (kappa - rho * xi * i * u - d_val) / (xi ** 2) * (
        (1.0 - np.exp(-d_val * T)) / (1.0 - g * np.exp(-d_val * T)))
    return np.exp(C + D * v0 + i * u * x)


def heston_semi_analytical(S: float, K: float, T: float, r: float,
                           v0: float, kappa: float, theta: float,
                           xi: float, rho: float,
                           option_type: str = 'call',
                           q: float = 0.0,
                           n_points: int = 1000) -> float:
    """
    Heston model semi-analytical pricing via numerical integration.

    Uses the Fourier inversion method (Heston 1993) with numerical
    quadrature to compute the call price.

    Parameters
    ----------
    n_points : number of integration points

    Returns
    -------
    price : float
    """
    # Numerical integration for P1 and P2
    du = 0.5 / n_points
    u_grid = np.linspace(du, 50.0, n_points)
    log_K = np.log(K)
    # P1 integrand
    integrand1 = np.zeros(n_points)
    integrand2 = np.zeros(n_points)
    for idx, u in enumerate(u_grid):
        phi1 = _heston_char_func(u - 1j, S, K, T, r, v0, kappa, theta, xi, rho, q)
        phi0 = _heston_char_func(-1j, S, K, T, r, v0, kappa, theta, xi, rho, q)
        if abs(phi0) > 1e-15:
            integrand1[idx] = np.real(np.exp(-1j * u * log_K) * phi1 / (1j * u * phi0))
        phi2 = _heston_char_func(u, S, K, T, r, v0, kappa, theta, xi, rho, q)
        integrand2[idx] = np.real(np.exp(-1j * u * log_K) * phi2 / (1j * u))
    P1 = 0.5 + np.trapz(integrand1, u_grid) / np.pi
    P2 = 0.5 + np.trapz(integrand2, u_grid) / np.pi
    call_price = S * np.exp(-q * T) * P1 - K * np.exp(-r * T) * P2
    if option_type == 'call':
        return float(max(call_price, 0.0))
    # Put via put-call parity
    put_price = call_price - S * np.exp(-q * T) + K * np.exp(-r * T)
    return float(max(put_price, 0.0))


# ====================== Spread Option ======================

def spread_option_kirk(S1: float, S2: float, K: float, T: float,
                       r: float, sigma1: float, sigma2: float,
                       rho_12: float, q1: float = 0.0,
                       q2: float = 0.0) -> float:
    """
    Spread option (call on S1 - S2 - K) via Kirk approximation.

    Payoff = max(S1_T - S2_T - K, 0)

    Parameters
    ----------
    S1, S2    : current prices of the two assets
    sigma1, sigma2 : volatilities
    rho_12    : correlation between the two assets

    Returns
    -------
    price : float
    """
    F1 = S1 * np.exp((r - q1) * T)
    F2 = S2 * np.exp((r - q2) * T)
    # Kirk approximation: treat S2 + K as the strike
    K_eff = F2 + K
    if K_eff <= 0:
        return float(np.exp(-r * T) * max(F1 - F2 - K, 0.0))
    sigma_eff = np.sqrt(
        sigma1 ** 2 - 2.0 * rho_12 * sigma1 * sigma2 * F2 / K_eff
        + (sigma2 * F2 / K_eff) ** 2)
    d1 = (np.log(F1 / K_eff) + 0.5 * sigma_eff ** 2 * T) / (sigma_eff * np.sqrt(T))
    d2 = d1 - sigma_eff * np.sqrt(T)
    price = np.exp(-r * T) * (F1 * _norm_cdf(d1) - K_eff * _norm_cdf(d2))
    return float(max(price, 0.0))


# ====================== Quanto Option ======================

def quanto_option(S: float, K: float, T: float, r_d: float, r_f: float,
                  sigma_s: float, sigma_fx: float, rho_sfx: float,
                  fx_rate: float, option_type: str = 'call',
                  q: float = 0.0) -> float:
    """
    Quanto option pricing (fixed exchange rate).

    A quanto option pays in domestic currency based on a foreign asset.
    The exchange rate is fixed at fx_rate.

    Parameters
    ----------
    r_d      : domestic risk-free rate
    r_f      : foreign risk-free rate
    sigma_s  : volatility of the foreign asset
    sigma_fx : volatility of the exchange rate
    rho_sfx  : correlation between asset and FX
    fx_rate  : fixed exchange rate

    Returns
    -------
    price : float (in domestic currency)
    """
    # Quanto drift adjustment
    r_adj = r_f - q - rho_sfx * sigma_s * sigma_fx
    d1 = (np.log(S / K) + (r_adj + 0.5 * sigma_s ** 2) * T) / (sigma_s * np.sqrt(T))
    d2 = d1 - sigma_s * np.sqrt(T)
    if option_type == 'call':
        price = fx_rate * np.exp(-r_d * T) * (
            S * np.exp(r_adj * T) * _norm_cdf(d1) - K * _norm_cdf(d2))
    else:
        price = fx_rate * np.exp(-r_d * T) * (
            K * _norm_cdf(-d2) - S * np.exp(r_adj * T) * _norm_cdf(-d1))
    return float(price)


__all__ = [
    'black_scholes', 'black_scholes_call', 'black_scholes_put',
    'bs_delta', 'bs_gamma', 'bs_theta', 'bs_vega', 'bs_rho',
    'bs_vanna', 'bs_volga', 'bs_charm', 'bs_speed', 'bs_color',
    'black_scholes_greeks',
    'binomial_tree', 'binomial_tree_jr', 'binomial_tree_tian',
    'binomial_greeks',
    'implied_volatility', 'implied_volatility_surface',
    'put_call_parity',
    'monte_carlo_option', 'monte_carlo_control_variate',
    'asian_option_mc', 'asian_geometric_exact',
    'barrier_option', 'barrier_down_out_call_analytical',
    'lookback_option',
    'longstaff_schwartz',
    'digital_option', 'chooser_option', 'compound_option',
    'heston_mc', 'heston_semi_analytical',
    'spread_option_kirk', 'quanto_option',
]



# ====================== Digital (Binary) Option ======================

def digital_option(S: float, K: float, T: float, r: float, sigma: float,
                   option_type: str = "call", payout: float = 1.0) -> float:
    """
    Cash-or-nothing digital option (Black-Scholes closed form).
    Pays *payout* if option finishes in-the-money, else 0.
    """
    if T <= 0:
        if option_type == "call":
            return payout if S > K else 0.0
        return payout if S < K else 0.0
    d2 = (np.log(S / K) + (r - 0.5 * sigma**2) * T) / (sigma * np.sqrt(T))
    disc = np.exp(-r * T)
    if option_type == "call":
        return float(disc * payout * _norm_cdf(d2))
    return float(disc * payout * _norm_cdf(-d2))


# ====================== Chooser Option ======================

def chooser_option(S: float, K: float, T: float, t_choose: float,
                   r: float, sigma: float) -> float:
    """
    Simple chooser option: at t_choose the holder picks call or put (same K, T).
    Uses Rubinstein (1991) closed-form.
    """
    d1 = (np.log(S / K) + (r + 0.5 * sigma**2) * T) / (sigma * np.sqrt(T))
    d2 = d1 - sigma * np.sqrt(T)
    d1p = (np.log(S / K) + r * T + 0.5 * sigma**2 * t_choose) / (sigma * np.sqrt(t_choose))
    d2p = d1p - sigma * np.sqrt(t_choose)
    disc = np.exp(-r * T)
    call_part = S * _norm_cdf(d1) - K * disc * _norm_cdf(d2)
    put_adj = -S * np.exp(-r * (T - t_choose)) * _norm_cdf(-d1p) + K * disc * _norm_cdf(-d2p)
    return float(call_part + put_adj)


# ====================== Compound Option ======================

def compound_option(S: float, K1: float, K2: float, T1: float, T2: float,
                    r: float, sigma: float,
                    compound_type: str = "call_on_call",
                    n_steps: int = 500) -> float:
    """
    Compound option (option on an option) via binomial tree.

    Parameters
    ----------
    K1 : strike of the compound (outer) option
    K2 : strike of the underlying (inner) option
    T1 : expiry of compound option
    T2 : expiry of underlying option (T2 > T1)
    compound_type : 'call_on_call', 'call_on_put', 'put_on_call', 'put_on_put'
    """
    parts = compound_type.split("_on_")
    outer, inner = parts[0], parts[1]
    dt = T2 / n_steps
    u = np.exp(sigma * np.sqrt(dt))
    d = 1.0 / u
    p = (np.exp(r * dt) - d) / (u - d)
    disc = np.exp(-r * dt)

    n1 = int(round(T1 / dt))
    n2 = n_steps

    S_T2 = S * u ** np.arange(n2, -1, -1) * d ** np.arange(0, n2 + 1)
    if inner == "call":
        V_inner = np.maximum(S_T2 - K2, 0.0)
    else:
        V_inner = np.maximum(K2 - S_T2, 0.0)

    for i in range(n2 - 1, n1 - 1, -1):
        V_inner = disc * (p * V_inner[:-1] + (1.0 - p) * V_inner[1:])

    if outer == "call":
        V_outer = np.maximum(V_inner - K1, 0.0)
    else:
        V_outer = np.maximum(K1 - V_inner, 0.0)

    for i in range(n1 - 1, -1, -1):
        V_outer = disc * (p * V_outer[:-1] + (1.0 - p) * V_outer[1:])

    return float(V_outer[0])


# ====================== Heston Stochastic Volatility ======================

def heston_mc(S: float, K: float, T: float, r: float,
              v0: float, kappa: float, theta: float,
              xi: float, rho: float,
              option_type: str = "call",
              n_paths: int = 100000, n_steps: int = 252,
              seed: Optional[int] = None) -> Tuple[float, float]:
    """
    Heston stochastic volatility model via Monte Carlo (Euler scheme).

    dS = r*S*dt + sqrt(v)*S*dW1
    dv = kappa*(theta - v)*dt + xi*sqrt(v)*dW2
    corr(dW1, dW2) = rho

    Parameters
    ----------
    v0    : initial variance
    kappa : mean-reversion speed
    theta : long-run variance
    xi    : vol-of-vol
    rho   : correlation between stock and variance Brownian motions

    Returns (price, std_error)
    """
    rng = np.random.RandomState(seed)
    dt = T / n_steps

    S_arr = np.full(n_paths, float(S))
    v_arr = np.full(n_paths, float(v0))

    for _ in range(n_steps):
        Z1 = rng.standard_normal(n_paths)
        Z2 = rho * Z1 + np.sqrt(1.0 - rho**2) * rng.standard_normal(n_paths)

        v_pos = np.maximum(v_arr, 0.0)
        sqrt_v = np.sqrt(v_pos)

        S_arr = S_arr * np.exp((r - 0.5 * v_pos) * dt + sqrt_v * np.sqrt(dt) * Z1)
        v_arr = v_arr + kappa * (theta - v_pos) * dt + xi * sqrt_v * np.sqrt(dt) * Z2
        v_arr = np.maximum(v_arr, 0.0)

    if option_type == "call":
        payoffs = np.maximum(S_arr - K, 0.0)
    else:
        payoffs = np.maximum(K - S_arr, 0.0)

    disc_payoffs = np.exp(-r * T) * payoffs
    price = float(np.mean(disc_payoffs))
    se = float(np.std(disc_payoffs) / np.sqrt(n_paths))
    return price, se


# ====================== Variance Swap ======================

def variance_swap_fair_strike(S: float, T: float, r: float, sigma: float,
                              n_strikes: int = 50) -> float:
    """
    Fair strike of a variance swap using a strip of European options
    (Demeterfi et al. replication formula, simplified).
    """
    F = S * np.exp(r * T)
    strikes = np.linspace(0.5 * F, 1.5 * F, n_strikes)
    dK = strikes[1] - strikes[0]

    var_swap = 0.0
    for Ki in strikes:
        if Ki < F:
            price = black_scholes(S, Ki, T, r, sigma, "put")
        else:
            price = black_scholes(S, Ki, T, r, sigma, "call")
        var_swap += price / (Ki**2) * dK

    var_swap *= 2.0 * np.exp(r * T) / T
    return float(var_swap)


# ====================== Implied Volatility Surface ======================

def iv_surface(S: float, r: float, strikes: np.ndarray,
               maturities: np.ndarray, market_prices: np.ndarray,
               option_type: str = "call") -> np.ndarray:
    """
    Compute implied volatility surface from a grid of market prices.

    Parameters
    ----------
    strikes    : shape (n_K,)
    maturities : shape (n_T,)
    market_prices : shape (n_T, n_K)

    Returns
    -------
    iv_grid : shape (n_T, n_K)
    """
    strikes = np.asarray(strikes, dtype=float)
    maturities = np.asarray(maturities, dtype=float)
    prices = np.asarray(market_prices, dtype=float)
    n_T, n_K = prices.shape
    iv_grid = np.full((n_T, n_K), np.nan)

    for i in range(n_T):
        for j in range(n_K):
            try:
                iv_grid[i, j] = implied_volatility(
                    prices[i, j], S, strikes[j], maturities[i], r, option_type)
            except Exception:
                pass
    return iv_grid


# ====================== Greeks via Finite Differences ======================

def numerical_greeks(pricer: Callable, S: float, K: float, T: float,
                     r: float, sigma: float, option_type: str = "call",
                     dS: float = 0.01, dT: float = 1.0/365,
                     dsigma: float = 0.001, dr: float = 0.0001) -> Dict[str, float]:
    """
    Compute Greeks numerically via central finite differences.

    Parameters
    ----------
    pricer : callable with signature pricer(S, K, T, r, sigma, option_type) -> float
    """
    p0 = pricer(S, K, T, r, sigma, option_type)
    delta = (pricer(S + dS, K, T, r, sigma, option_type) -
             pricer(S - dS, K, T, r, sigma, option_type)) / (2 * dS)
    gamma = (pricer(S + dS, K, T, r, sigma, option_type) - 2 * p0 +
             pricer(S - dS, K, T, r, sigma, option_type)) / (dS**2)
    theta = -(pricer(S, K, T + dT, r, sigma, option_type) -
              pricer(S, K, T - dT, r, sigma, option_type)) / (2 * dT) / 365.0
    vega = (pricer(S, K, T, r, sigma + dsigma, option_type) -
            pricer(S, K, T, r, sigma - dsigma, option_type)) / (2 * dsigma) / 100.0
    rho_val = (pricer(S, K, T, r + dr, sigma, option_type) -
               pricer(S, K, T, r - dr, sigma, option_type)) / (2 * dr) / 100.0
    return dict(delta=float(delta), gamma=float(gamma), theta=float(theta),
                vega=float(vega), rho=float(rho_val))


# ====================== Exports ======================

__all__ = [
    "black_scholes", "black_scholes_greeks", "binomial_tree",
    "monte_carlo_option", "implied_volatility", "put_call_parity",
    "asian_option_mc", "barrier_option", "lookback_option",
    "american_option_lsm", "digital_option", "chooser_option",
    "compound_option", "heston_mc", "variance_swap_fair_strike",
    "iv_surface", "numerical_greeks",
]
