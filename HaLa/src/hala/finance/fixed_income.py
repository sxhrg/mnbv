"""
Finance Fixed Income Module

Bond pricing (clean/dirty/accrued interest), yield-to-maturity,
duration (Macaulay/modified/effective/key-rate), convexity,
zero curve bootstrapping (from zeros and par rates),
Nelson-Siegel and Nelson-Siegel-Svensson yield curve models,
forward rates, swap pricing, credit spread models.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, Dict, List


# ====================== Bond Pricing ======================

def bond_price(face: float, coupon_rate: float, ytm: float,
               n_periods: int, freq: int = 2) -> float:
    """
    Price a fixed-coupon bond.

    Parameters
    ----------
    face        : face / par value
    coupon_rate : annual coupon rate (e.g. 0.05 for 5%%)
    ytm         : annual yield to maturity
    n_periods   : total number of coupon periods remaining
    freq        : coupons per year (2 = semi-annual)

    Returns
    -------
    price : float
    """
    c = face * coupon_rate / freq
    r = ytm / freq
    if abs(r) < 1e-14:
        return c * n_periods + face
    pv_coupons = c * (1.0 - (1.0 + r) ** (-n_periods)) / r
    pv_face = face / (1.0 + r) ** n_periods
    return float(pv_coupons + pv_face)


def accrued_interest(face: float, coupon_rate: float, freq: int = 2,
                     days_since_last_coupon: int = 0,
                     days_in_coupon_period: int = 182) -> float:
    """
    Accrued interest on a bond.

    AI = (coupon / freq) * (days_since_last_coupon / days_in_coupon_period)

    Parameters
    ----------
    face                   : face value
    coupon_rate            : annual coupon rate
    freq                   : coupons per year
    days_since_last_coupon : days elapsed since last coupon payment
    days_in_coupon_period  : total days in the coupon period

    Returns
    -------
    ai : float
    """
    coupon = face * coupon_rate / freq
    if days_in_coupon_period <= 0:
        return 0.0
    return float(coupon * days_since_last_coupon / days_in_coupon_period)


def dirty_price(face: float, coupon_rate: float, ytm: float,
                n_periods: int, freq: int = 2,
                days_since_last_coupon: int = 0,
                days_in_coupon_period: int = 182) -> float:
    """
    Dirty (invoice) price = clean price + accrued interest.

    The clean price is the flat price quoted in the market.
    The dirty price is what the buyer actually pays.

    Returns
    -------
    dirty : float
    """
    clean = bond_price(face, coupon_rate, ytm, n_periods, freq)
    ai = accrued_interest(face, coupon_rate, freq,
                          days_since_last_coupon, days_in_coupon_period)
    return float(clean + ai)


def clean_price(dirty: float, face: float, coupon_rate: float,
                freq: int = 2, days_since_last_coupon: int = 0,
                days_in_coupon_period: int = 182) -> float:
    """
    Clean (flat) price = dirty price - accrued interest.

    Returns
    -------
    clean : float
    """
    ai = accrued_interest(face, coupon_rate, freq,
                          days_since_last_coupon, days_in_coupon_period)
    return float(dirty - ai)


# ====================== Yield to Maturity ======================

def bond_yield(price: float, face: float, coupon_rate: float,
               n_periods: int, freq: int = 2,
               tol: float = 1e-8, max_iter: int = 200) -> float:
    """
    Yield to maturity via Newton-Raphson with bisection fallback.

    Returns
    -------
    ytm : float (annualised)
    """
    c = face * coupon_rate / freq
    ytm = coupon_rate
    for _ in range(max_iter):
        p = bond_price(face, coupon_rate, ytm, n_periods, freq)
        diff = p - price
        if abs(diff) < tol:
            return ytm
        dy = 1e-6
        p_up = bond_price(face, coupon_rate, ytm + dy, n_periods, freq)
        dp_dy = (p_up - p) / dy
        if abs(dp_dy) < 1e-14:
            break
        ytm -= diff / dp_dy
    lo, hi = -0.5, 2.0
    for _ in range(300):
        mid = 0.5 * (lo + hi)
        p = bond_price(face, coupon_rate, mid, n_periods, freq)
        if abs(p - price) < tol:
            return mid
        if p > price:
            lo = mid
        else:
            hi = mid
    return mid


def current_yield(price: float, face: float, coupon_rate: float) -> float:
    """
    Current yield = annual coupon / price.

    Returns
    -------
    cy : float
    """
    if abs(price) < 1e-14:
        return 0.0
    return float(face * coupon_rate / price)


# ====================== Duration ======================

def duration(face: float, coupon_rate: float, ytm: float,
             n_periods: int, freq: int = 2) -> float:
    """
    Macaulay duration (in years).
    """
    c = face * coupon_rate / freq
    r = ytm / freq
    price = bond_price(face, coupon_rate, ytm, n_periods, freq)
    weighted = 0.0
    for t in range(1, n_periods + 1):
        cf = c if t < n_periods else c + face
        weighted += (t / freq) * cf / (1.0 + r) ** t
    return float(weighted / price)


def modified_duration(face: float, coupon_rate: float, ytm: float,
                      n_periods: int, freq: int = 2) -> float:
    """Modified duration = Macaulay duration / (1 + ytm/freq)."""
    mac = duration(face, coupon_rate, ytm, n_periods, freq)
    return float(mac / (1.0 + ytm / freq))


def effective_duration(price_func, ytm: float,
                       dy: float = 0.0001) -> float:
    """
    Effective (option-adjusted) duration via finite difference.

    Parameters
    ----------
    price_func : callable(ytm) -> price
    ytm        : current yield
    dy         : yield shift for finite difference

    Returns
    -------
    eff_dur : float
    """
    p0 = price_func(ytm)
    p_up = price_func(ytm + dy)
    p_down = price_func(ytm - dy)
    if abs(p0) < 1e-14:
        return 0.0
    return float(-(p_up - p_down) / (2.0 * dy * p0))


def dollar_duration(face: float, coupon_rate: float, ytm: float,
                    n_periods: int, freq: int = 2) -> float:
    """
    Dollar duration (DV01 * 10000): price change per 1bp yield change.

    Returns
    -------
    dd : float
    """
    price = bond_price(face, coupon_rate, ytm, n_periods, freq)
    mod_dur = modified_duration(face, coupon_rate, ytm, n_periods, freq)
    return float(price * mod_dur)


def dv01(face: float, coupon_rate: float, ytm: float,
         n_periods: int, freq: int = 2) -> float:
    """
    DV01: dollar value of a basis point (price change for 1bp yield move).

    Returns
    -------
    dv01 : float
    """
    return float(dollar_duration(face, coupon_rate, ytm, n_periods, freq) * 0.0001)


def key_rate_duration(face: float, coupon_rate: float, ytm: float,
                      n_periods: int, freq: int = 2,
                      key_rates: Optional[List[int]] = None,
                      dy: float = 0.0001) -> Dict:
    """
    Key rate durations: sensitivity to shifts at specific maturities.

    Shifts the discount rate at each key maturity by dy and measures
    the price impact, holding other rates constant.

    Parameters
    ----------
    key_rates : list of period indices to shock (default: every period)
    dy        : yield shift

    Returns
    -------
    dict mapping period index to key rate duration
    """
    c = face * coupon_rate / freq
    r = ytm / freq
    price = bond_price(face, coupon_rate, ytm, n_periods, freq)
    if key_rates is None:
        key_rates = list(range(1, n_periods + 1))
    krd = {}
    for kr in key_rates:
        # Shift discount rate at period kr
        p_up = 0.0
        p_down = 0.0
        for t in range(1, n_periods + 1):
            cf = c if t < n_periods else c + face
            shift = dy / freq if t == kr else 0.0
            p_up += cf / (1.0 + r + shift) ** t
            p_down += cf / (1.0 + r - shift) ** t
        if abs(price) > 1e-14:
            krd[kr] = float(-(p_up - p_down) / (2.0 * dy * price))
        else:
            krd[kr] = 0.0
    return krd


# ====================== Convexity ======================

def convexity(face: float, coupon_rate: float, ytm: float,
              n_periods: int, freq: int = 2) -> float:
    """
    Bond convexity (in years^2).
    """
    c = face * coupon_rate / freq
    r = ytm / freq
    price = bond_price(face, coupon_rate, ytm, n_periods, freq)
    conv = 0.0
    for t in range(1, n_periods + 1):
        cf = c if t < n_periods else c + face
        conv += t * (t + 1) * cf / (1.0 + r) ** (t + 2)
    return float(conv / (price * freq ** 2))


def effective_convexity(price_func, ytm: float,
                        dy: float = 0.0001) -> float:
    """
    Effective convexity via finite difference.

    C = (P(y+dy) + P(y-dy) - 2*P(y)) / (P(y) * dy^2)

    Returns
    -------
    eff_conv : float
    """
    p0 = price_func(ytm)
    p_up = price_func(ytm + dy)
    p_down = price_func(ytm - dy)
    if abs(p0) < 1e-14:
        return 0.0
    return float((p_up + p_down - 2.0 * p0) / (p0 * dy ** 2))


def price_change_approx(mod_dur: float, conv: float, price: float,
                        dy: float) -> float:
    """
    Approximate price change using duration and convexity.

    dP ~ -D_mod * P * dy + 0.5 * C * P * dy^2

    Returns
    -------
    dp : float
    """
    return float(-mod_dur * price * dy + 0.5 * conv * price * dy ** 2)


# ====================== Zero Curve Bootstrap ======================

def zero_curve(maturities: np.ndarray, prices: np.ndarray,
               face: float = 100.0) -> np.ndarray:
    """
    Bootstrap zero (spot) rates from zero-coupon bond prices.

    Parameters
    ----------
    maturities : array-like, shape (n,) -- time to maturity in years
    prices     : array-like, shape (n,) -- clean prices of zero-coupon bonds
    face       : face value

    Returns
    -------
    zero_rates : ndarray, shape (n,) -- continuously-compounded zero rates
    """
    maturities = np.asarray(maturities, dtype=float)
    prices = np.asarray(prices, dtype=float)
    n = len(maturities)
    rates = np.zeros(n)
    for i in range(n):
        if maturities[i] > 0 and prices[i] > 0:
            rates[i] = -np.log(prices[i] / face) / maturities[i]
    return rates


def bootstrap_from_par(par_rates: np.ndarray, maturities: np.ndarray,
                       freq: int = 2, face: float = 100.0) -> np.ndarray:
    """
    Bootstrap zero rates from par (coupon) bond yields.

    Given par rates (yields at which bonds trade at par), extract the
    zero-coupon (spot) rate curve by iterative bootstrapping.

    Parameters
    ----------
    par_rates  : array-like, shape (n,) -- par yields (annual)
    maturities : array-like, shape (n,) -- maturities in years
    freq       : coupon frequency per year
    face       : face value

    Returns
    -------
    zero_rates : ndarray, shape (n,) -- continuously-compounded spot rates
    """
    par_rates = np.asarray(par_rates, dtype=float)
    maturities = np.asarray(maturities, dtype=float)
    n = len(par_rates)
    zero_rates = np.zeros(n)
    # First rate: simple zero rate
    if n > 0 and maturities[0] > 0:
        zero_rates[0] = par_rates[0]  # short end approximation
    for i in range(1, n):
        T_i = maturities[i]
        c = par_rates[i] / freq  # coupon rate per period
        # Sum of PV of coupons using already-bootstrapped zero rates
        pv_coupons = 0.0
        n_periods = int(T_i * freq)
        for j in range(n_periods - 1):
            t_j = (j + 1) / freq
            # Interpolate zero rate at t_j
            z_j = np.interp(t_j, maturities[:i + 1], zero_rates[:i + 1])
            pv_coupons += c * face * np.exp(-z_j * t_j)
        # Solve for zero rate at T_i
        remaining = face * (1.0 + c) - pv_coupons
        if remaining > 0 and T_i > 0:
            zero_rates[i] = -np.log(remaining / (face * (1.0 + c))) / T_i
            # Correction: the last cash flow is face + coupon
            # face = (sum of coupon PVs + (face+coupon)*df_T) => df_T = (face - pv_coupons) / (face + coupon*face)
            df_T = (face - pv_coupons) / (face * (1.0 + c))
            if df_T > 0:
                zero_rates[i] = -np.log(df_T) / T_i
            else:
                zero_rates[i] = zero_rates[i - 1]
        else:
            zero_rates[i] = zero_rates[i - 1] if i > 0 else 0.0
    return zero_rates


def discount_factor(zero_rate: float, maturity: float) -> float:
    """
    Discount factor from continuously-compounded zero rate.

    df = exp(-r * T)

    Returns
    -------
    df : float
    """
    return float(np.exp(-zero_rate * maturity))


def discount_factors(zero_rates: np.ndarray, maturities: np.ndarray) -> np.ndarray:
    """
    Discount factors from zero rate curve.

    Returns
    -------
    df : ndarray, shape (n,)
    """
    z = np.asarray(zero_rates, dtype=float)
    m = np.asarray(maturities, dtype=float)
    return np.exp(-z * m)


# ====================== Forward Rates ======================

def forward_rate(zero_rates: np.ndarray, maturities: np.ndarray,
                 t1: float, t2: float) -> float:
    """
    Continuously-compounded forward rate between t1 and t2.

    f(t1, t2) = (r2*t2 - r1*t1) / (t2 - t1)

    Parameters
    ----------
    zero_rates  : array-like, shape (n,)
    maturities  : array-like, shape (n,)
    t1, t2      : start / end of forward period (years)

    Returns
    -------
    f : float
    """
    zero_rates = np.asarray(zero_rates, dtype=float)
    maturities = np.asarray(maturities, dtype=float)
    r1 = float(np.interp(t1, maturities, zero_rates))
    r2 = float(np.interp(t2, maturities, zero_rates))
    dt = t2 - t1
    if abs(dt) < 1e-12:
        return float(r2)
    return float((r2 * t2 - r1 * t1) / dt)


def instantaneous_forward(zero_rates: np.ndarray,
                          maturities: np.ndarray) -> np.ndarray:
    """
    Instantaneous forward rate curve f(t) = r(t) + t * r'(t).

    Computed via finite differences on the zero rate curve.

    Returns
    -------
    fwd : ndarray, shape (n,)
    """
    z = np.asarray(zero_rates, dtype=float)
    m = np.asarray(maturities, dtype=float)
    n = len(z)
    fwd = np.zeros(n)
    for i in range(n):
        if i == 0:
            if n > 1:
                dr = (z[1] - z[0]) / (m[1] - m[0]) if (m[1] - m[0]) > 1e-12 else 0.0
            else:
                dr = 0.0
        elif i == n - 1:
            dr = (z[i] - z[i - 1]) / (m[i] - m[i - 1]) if (m[i] - m[i - 1]) > 1e-12 else 0.0
        else:
            dr = (z[i + 1] - z[i - 1]) / (m[i + 1] - m[i - 1]) if (m[i + 1] - m[i - 1]) > 1e-12 else 0.0
        fwd[i] = z[i] + m[i] * dr
    return fwd


def forward_rate_curve(zero_rates: np.ndarray,
                       maturities: np.ndarray,
                       tenor: float = 1.0) -> np.ndarray:
    """
    Forward rate curve for a given tenor.

    Computes f(t, t+tenor) for each maturity t.

    Returns
    -------
    fwd_curve : ndarray, shape (n,)
    """
    z = np.asarray(zero_rates, dtype=float)
    m = np.asarray(maturities, dtype=float)
    n = len(z)
    fwd_curve = np.zeros(n)
    for i in range(n):
        t1 = m[i]
        t2 = t1 + tenor
        r1 = z[i]
        r2 = float(np.interp(t2, m, z))
        dt = t2 - t1
        if abs(dt) < 1e-12:
            fwd_curve[i] = r1
        else:
            fwd_curve[i] = (r2 * t2 - r1 * t1) / dt
    return fwd_curve


# ====================== Nelson-Siegel Yield Curve ======================

def nelson_siegel(maturities: np.ndarray, beta0: float, beta1: float,
                  beta2: float, tau: float) -> np.ndarray:
    """
    Nelson-Siegel yield curve model.

    r(T) = beta0 + beta1 * (1 - exp(-T/tau)) / (T/tau)
           + beta2 * ((1 - exp(-T/tau)) / (T/tau) - exp(-T/tau))

    Parameters
    ----------
    maturities : array-like, shape (n,)
    beta0 : long-term rate (level)
    beta1 : short-term component (slope)
    beta2 : medium-term component (curvature)
    tau   : decay parameter

    Returns
    -------
    rates : ndarray, shape (n,)
    """
    m = np.asarray(maturities, dtype=float)
    m = np.maximum(m, 1e-10)  # avoid division by zero
    x = m / tau
    factor1 = (1.0 - np.exp(-x)) / x
    factor2 = factor1 - np.exp(-x)
    return beta0 + beta1 * factor1 + beta2 * factor2


def nelson_siegel_fit(maturities: np.ndarray, observed_rates: np.ndarray,
                      max_iter: int = 500, lr: float = 1e-4) -> Dict:
    """
    Fit Nelson-Siegel model to observed yield data.

    Uses gradient descent to minimize sum of squared errors.

    Parameters
    ----------
    maturities     : array-like, shape (n,)
    observed_rates : array-like, shape (n,)

    Returns
    -------
    dict with beta0, beta1, beta2, tau, fitted_rates, rmse
    """
    m = np.asarray(maturities, dtype=float)
    y = np.asarray(observed_rates, dtype=float)
    n = len(m)
    # Initial guesses
    beta0 = y[-1] if n > 0 else 0.05
    beta1 = (y[0] - y[-1]) if n > 1 else -0.02
    beta2 = 0.0
    tau = np.mean(m) / 2.0 if n > 0 else 2.0
    tau = max(tau, 0.1)
    best_params = (beta0, beta1, beta2, tau)
    best_sse = np.inf
    for iteration in range(max_iter):
        fitted = nelson_siegel(m, beta0, beta1, beta2, tau)
        resid = fitted - y
        sse = np.sum(resid ** 2)
        if sse < best_sse:
            best_sse = sse
            best_params = (beta0, beta1, beta2, tau)
        # Numerical gradients
        eps = 1e-7
        g_b0 = (np.sum((nelson_siegel(m, beta0 + eps, beta1, beta2, tau) - y) ** 2) - sse) / eps
        g_b1 = (np.sum((nelson_siegel(m, beta0, beta1 + eps, beta2, tau) - y) ** 2) - sse) / eps
        g_b2 = (np.sum((nelson_siegel(m, beta0, beta1, beta2 + eps, tau) - y) ** 2) - sse) / eps
        g_tau = (np.sum((nelson_siegel(m, beta0, beta1, beta2, tau + eps) - y) ** 2) - sse) / eps
        beta0 -= lr * g_b0
        beta1 -= lr * g_b1
        beta2 -= lr * g_b2
        tau -= lr * g_tau
        tau = max(tau, 0.01)
    beta0, beta1, beta2, tau = best_params
    fitted = nelson_siegel(m, beta0, beta1, beta2, tau)
    rmse = float(np.sqrt(np.mean((fitted - y) ** 2)))
    return dict(beta0=float(beta0), beta1=float(beta1),
                beta2=float(beta2), tau=float(tau),
                fitted_rates=fitted, rmse=rmse)


def nelson_siegel_svensson(maturities: np.ndarray, beta0: float,
                           beta1: float, beta2: float, beta3: float,
                           tau1: float, tau2: float) -> np.ndarray:
    """
    Nelson-Siegel-Svensson (NSS) yield curve model.

    Extends Nelson-Siegel with a second hump term:
    r(T) = beta0 + beta1 * f1(T/tau1) + beta2 * f2(T/tau1)
           + beta3 * f2(T/tau2)

    where f1(x) = (1-exp(-x))/x, f2(x) = f1(x) - exp(-x)

    Parameters
    ----------
    beta0..beta3 : model parameters
    tau1, tau2   : decay parameters

    Returns
    -------
    rates : ndarray, shape (n,)
    """
    m = np.asarray(maturities, dtype=float)
    m = np.maximum(m, 1e-10)
    x1 = m / tau1
    x2 = m / tau2
    f1_1 = (1.0 - np.exp(-x1)) / x1
    f2_1 = f1_1 - np.exp(-x1)
    f1_2 = (1.0 - np.exp(-x2)) / x2
    f2_2 = f1_2 - np.exp(-x2)
    return beta0 + beta1 * f1_1 + beta2 * f2_1 + beta3 * f2_2


def nss_fit(maturities: np.ndarray, observed_rates: np.ndarray,
            max_iter: int = 500, lr: float = 1e-4) -> Dict:
    """
    Fit Nelson-Siegel-Svensson model to observed yield data.

    Returns
    -------
    dict with beta0..beta3, tau1, tau2, fitted_rates, rmse
    """
    m = np.asarray(maturities, dtype=float)
    y = np.asarray(observed_rates, dtype=float)
    n = len(m)
    beta0 = y[-1] if n > 0 else 0.05
    beta1 = (y[0] - y[-1]) if n > 1 else -0.02
    beta2 = 0.0
    beta3 = 0.0
    tau1 = np.mean(m) / 2.0 if n > 0 else 2.0
    tau2 = np.mean(m) if n > 0 else 5.0
    tau1 = max(tau1, 0.1)
    tau2 = max(tau2, 0.2)
    best_params = (beta0, beta1, beta2, beta3, tau1, tau2)
    best_sse = np.inf
    for iteration in range(max_iter):
        fitted = nelson_siegel_svensson(m, beta0, beta1, beta2, beta3, tau1, tau2)
        resid = fitted - y
        sse = np.sum(resid ** 2)
        if sse < best_sse:
            best_sse = sse
            best_params = (beta0, beta1, beta2, beta3, tau1, tau2)
        eps = 1e-7
        params = [beta0, beta1, beta2, beta3, tau1, tau2]
        grads = []
        for pidx in range(6):
            p_up = params.copy()
            p_up[pidx] += eps
            fitted_up = nelson_siegel_svensson(m, *p_up)
            sse_up = np.sum((fitted_up - y) ** 2)
            grads.append((sse_up - sse) / eps)
        beta0 -= lr * grads[0]
        beta1 -= lr * grads[1]
        beta2 -= lr * grads[2]
        beta3 -= lr * grads[3]
        tau1 -= lr * grads[4]
        tau2 -= lr * grads[5]
        tau1 = max(tau1, 0.01)
        tau2 = max(tau2, 0.02)
    beta0, beta1, beta2, beta3, tau1, tau2 = best_params
    fitted = nelson_siegel_svensson(m, beta0, beta1, beta2, beta3, tau1, tau2)
    rmse = float(np.sqrt(np.mean((fitted - y) ** 2)))
    return dict(beta0=float(beta0), beta1=float(beta1),
                beta2=float(beta2), beta3=float(beta3),
                tau1=float(tau1), tau2=float(tau2),
                fitted_rates=fitted, rmse=rmse)


# ====================== Swap Pricing ======================

def swap_rate(zero_rates: np.ndarray, maturities: np.ndarray,
              freq: int = 2) -> float:
    """
    Par swap rate for a plain-vanilla interest-rate swap.

    The par swap rate is the fixed rate that makes the swap value zero
    at inception: swap_rate = (1 - df(T)) / annuity

    Parameters
    ----------
    zero_rates  : array-like, shape (n,) -- continuously-compounded zero rates
    maturities  : array-like, shape (n,) -- corresponding maturities (years)
    freq        : payment frequency per year

    Returns
    -------
    swap_rate : float (annualised)
    """
    zero_rates = np.asarray(zero_rates, dtype=float)
    maturities = np.asarray(maturities, dtype=float)
    df = np.exp(-zero_rates * maturities)
    T = maturities[-1]
    pay_times = np.arange(1.0 / freq, T + 1e-9, 1.0 / freq)
    df_pay = np.interp(pay_times, maturities, df)
    annuity = np.sum(df_pay) / freq
    if abs(annuity) < 1e-14:
        return 0.0
    return float((1.0 - df_pay[-1]) / annuity)


def swap_value(notional: float, fixed_rate: float,
               zero_rates: np.ndarray, maturities: np.ndarray,
               freq: int = 2, is_payer: bool = True) -> float:
    """
    Mark-to-market value of an interest rate swap.

    For a payer swap (pay fixed, receive floating):
    V = notional * (1 - df(T) - fixed_rate * annuity)

    Parameters
    ----------
    notional   : notional principal
    fixed_rate : contracted fixed rate (annual)
    zero_rates : current zero rate curve
    maturities : corresponding maturities
    freq       : payment frequency
    is_payer   : True for payer swap, False for receiver

    Returns
    -------
    value : float
    """
    zero_rates = np.asarray(zero_rates, dtype=float)
    maturities = np.asarray(maturities, dtype=float)
    df = np.exp(-zero_rates * maturities)
    T = maturities[-1]
    pay_times = np.arange(1.0 / freq, T + 1e-9, 1.0 / freq)
    df_pay = np.interp(pay_times, maturities, df)
    annuity = np.sum(df_pay) / freq
    float_leg = notional * (1.0 - df_pay[-1])
    fixed_leg = notional * fixed_rate * annuity
    if is_payer:
        return float(float_leg - fixed_leg)
    return float(fixed_leg - float_leg)


def swap_dv01(notional: float, fixed_rate: float,
              zero_rates: np.ndarray, maturities: np.ndarray,
              freq: int = 2) -> float:
    """
    DV01 of a swap: change in value for a 1bp parallel shift in rates.

    Returns
    -------
    dv01 : float
    """
    dy = 0.0001
    z = np.asarray(zero_rates, dtype=float)
    v_up = swap_value(notional, fixed_rate, z + dy, maturities, freq)
    v_down = swap_value(notional, fixed_rate, z - dy, maturities, freq)
    return float(abs(v_up - v_down) / 2.0)


def fra_rate(zero_rates: np.ndarray, maturities: np.ndarray,
             t_start: float, t_end: float) -> float:
    """
    Forward Rate Agreement (FRA) rate.

    The FRA rate is the forward rate for the period [t_start, t_end]
    expressed as a simple (not continuously compounded) rate.

    Returns
    -------
    fra : float (simple rate, annualised)
    """
    z = np.asarray(zero_rates, dtype=float)
    m = np.asarray(maturities, dtype=float)
    r1 = float(np.interp(t_start, m, z))
    r2 = float(np.interp(t_end, m, z))
    df1 = np.exp(-r1 * t_start)
    df2 = np.exp(-r2 * t_end)
    dt = t_end - t_start
    if abs(dt) < 1e-12 or df2 < 1e-15:
        return 0.0
    return float((df1 / df2 - 1.0) / dt)


# ====================== Credit Spread Models ======================

def z_spread(bond_price_observed: float, face: float, coupon_rate: float,
             n_periods: int, zero_rates: np.ndarray,
             maturities: np.ndarray, freq: int = 2,
             tol: float = 1e-8) -> float:
    """
    Z-spread: constant spread over the zero curve that reprices the bond.

    Finds z such that:
    P = sum_t CF_t * exp(-(r(t) + z) * t)

    Parameters
    ----------
    bond_price_observed : market price of the bond
    face, coupon_rate, n_periods, freq : bond terms
    zero_rates, maturities : risk-free zero curve

    Returns
    -------
    z_spread : float (continuously compounded)
    """
    z_rates = np.asarray(zero_rates, dtype=float)
    m = np.asarray(maturities, dtype=float)
    c = face * coupon_rate / freq
    # Bisection
    lo, hi = -0.10, 0.50
    for _ in range(200):
        mid = 0.5 * (lo + hi)
        pv = 0.0
        for t in range(1, n_periods + 1):
            cf = c if t < n_periods else c + face
            t_years = t / freq
            r_t = float(np.interp(t_years, m, z_rates))
            pv += cf * np.exp(-(r_t + mid) * t_years)
        if abs(pv - bond_price_observed) < tol:
            return mid
        if pv > bond_price_observed:
            lo = mid
        else:
            hi = mid
    return mid


def option_adjusted_spread(bond_price_observed: float, face: float,
                           coupon_rate: float, n_periods: int,
                           zero_rates: np.ndarray,
                           maturities: np.ndarray,
                           volatility: float = 0.01,
                           freq: int = 2,
                           n_paths: int = 1000) -> float:
    """
    Option-Adjusted Spread (OAS) via Monte Carlo simulation.

    Simulates interest rate paths and finds the constant spread that
    equates the average discounted cash flows to the observed price.

    Parameters
    ----------
    volatility : interest rate volatility for simulation
    n_paths    : number of Monte Carlo paths

    Returns
    -------
    oas : float
    """
    z_rates = np.asarray(zero_rates, dtype=float)
    m = np.asarray(maturities, dtype=float)
    c = face * coupon_rate / freq
    # Generate rate paths
    dt = 1.0 / freq
    n_steps = n_periods
    # Bisection on OAS
    lo, hi = -0.10, 0.50
    for _ in range(100):
        oas_try = 0.5 * (lo + hi)
        avg_pv = 0.0
        for path in range(n_paths):
            pv = 0.0
            cum_rate = 0.0
            for t in range(1, n_steps + 1):
                t_years = t * dt
                r_t = float(np.interp(t_years, m, z_rates))
                shock = volatility * np.random.randn() * np.sqrt(dt)
                r_path = r_t + shock
                cum_rate += (r_path + oas_try) * dt
                cf = c if t < n_steps else c + face
                pv += cf * np.exp(-cum_rate)
            avg_pv += pv
        avg_pv /= n_paths
        if abs(avg_pv - bond_price_observed) < 0.01:
            return oas_try
        if avg_pv > bond_price_observed:
            lo = oas_try
        else:
            hi = oas_try
    return oas_try


def credit_default_prob(spread: float, recovery: float = 0.4,
                        maturity: float = 1.0) -> float:
    """
    Implied default probability from credit spread.

    Under the reduced-form model:
    spread ~ lambda * (1 - recovery)
    PD(T) = 1 - exp(-lambda * T)

    Parameters
    ----------
    spread   : credit spread (annual)
    recovery : recovery rate (default 0.4)
    maturity : time horizon in years

    Returns
    -------
    pd : float -- cumulative default probability
    """
    lgd = 1.0 - recovery
    if lgd < 1e-12:
        return 0.0
    hazard_rate = spread / lgd
    return float(1.0 - np.exp(-hazard_rate * maturity))


def credit_spread_from_pd(pd: float, recovery: float = 0.4,
                          maturity: float = 1.0) -> float:
    """
    Credit spread implied by a default probability.

    Inverse of credit_default_prob.

    Returns
    -------
    spread : float
    """
    if pd >= 1.0:
        return 10.0  # cap
    if pd <= 0.0:
        return 0.0
    lgd = 1.0 - recovery
    hazard_rate = -np.log(1.0 - pd) / maturity
    return float(hazard_rate * lgd)


def portfolio_duration(weights: np.ndarray, durations: np.ndarray) -> float:
    """
    Portfolio duration: weighted average of individual bond durations.

    Returns
    -------
    port_dur : float
    """
    w = np.asarray(weights, dtype=float)
    d = np.asarray(durations, dtype=float)
    return float(w @ d)


def portfolio_convexity(weights: np.ndarray, convexities: np.ndarray) -> float:
    """
    Portfolio convexity: weighted average of individual bond convexities.

    Returns
    -------
    port_conv : float
    """
    w = np.asarray(weights, dtype=float)
    c = np.asarray(convexities, dtype=float)
    return float(w @ c)


def immunization_weights(target_duration: float,
                         durations: np.ndarray) -> np.ndarray:
    """
    Compute portfolio weights to immunize against interest rate risk.

    For two bonds, solves:
        w1 * D1 + w2 * D2 = D_target
        w1 + w2 = 1

    For more bonds, uses least-squares with the duration constraint.

    Parameters
    ----------
    target_duration : desired portfolio duration
    durations       : array-like, shape (n,) -- bond durations

    Returns
    -------
    weights : ndarray, shape (n,)
    """
    d = np.asarray(durations, dtype=float)
    n = len(d)
    if n == 2:
        # Exact solution
        denom = d[0] - d[1]
        if abs(denom) < 1e-12:
            return np.ones(2) / 2.0
        w1 = (target_duration - d[1]) / denom
        return np.array([w1, 1.0 - w1])
    # General case: minimize ||w||^2 subject to w.D = D_target, sum(w) = 1
    A = np.vstack([d.reshape(1, -1), np.ones((1, n))])
    b = np.array([target_duration, 1.0])
    # Lagrange multiplier solution
    AAt = A @ A.T
    if np.linalg.det(AAt) < 1e-15:
        return np.ones(n) / n
    lam = np.linalg.solve(AAt, b)
    w = A.T @ lam
    return w


def yield_curve_interpolate(maturities: np.ndarray,
                            rates: np.ndarray,
                            target_maturities: np.ndarray,
                            method: str = 'linear') -> np.ndarray:
    """
    Interpolate yield curve at target maturities.

    Parameters
    ----------
    method : 'linear', 'log_linear', or 'cubic'

    Returns
    -------
    interp_rates : ndarray
    """
    m = np.asarray(maturities, dtype=float)
    r = np.asarray(rates, dtype=float)
    t = np.asarray(target_maturities, dtype=float)
    if method == 'linear':
        return np.interp(t, m, r)
    elif method == 'log_linear':
        # Interpolate in log-discount-factor space
        log_df = -r * m
        log_df_interp = np.interp(t, m, log_df)
        t_safe = np.maximum(t, 1e-10)
        return -log_df_interp / t_safe
    elif method == 'cubic':
        # Natural cubic spline (simplified)
        n = len(m)
        if n < 4:
            return np.interp(t, m, r)
        # Use piecewise cubic Hermite interpolation
        result = np.zeros(len(t))
        for idx, ti in enumerate(t):
            if ti <= m[0]:
                result[idx] = r[0]
            elif ti >= m[-1]:
                result[idx] = r[-1]
            else:
                # Find interval
                j = np.searchsorted(m, ti) - 1
                j = max(0, min(j, n - 2))
                h = m[j + 1] - m[j]
                if h < 1e-12:
                    result[idx] = r[j]
                    continue
                frac = (ti - m[j]) / h
                # Slopes
                if j > 0:
                    s0 = 0.5 * ((r[j] - r[j - 1]) / (m[j] - m[j - 1]) +
                                 (r[j + 1] - r[j]) / h)
                else:
                    s0 = (r[j + 1] - r[j]) / h
                if j + 2 < n:
                    s1 = 0.5 * ((r[j + 1] - r[j]) / h +
                                 (r[j + 2] - r[j + 1]) / (m[j + 2] - m[j + 1]))
                else:
                    s1 = (r[j + 1] - r[j]) / h
                # Hermite basis
                h00 = 2 * frac ** 3 - 3 * frac ** 2 + 1
                h10 = frac ** 3 - 2 * frac ** 2 + frac
                h01 = -2 * frac ** 3 + 3 * frac ** 2
                h11 = frac ** 3 - frac ** 2
                result[idx] = h00 * r[j] + h10 * h * s0 + h01 * r[j + 1] + h11 * h * s1
        return result
    raise ValueError(f"Unknown method: {method}")


__all__ = [
    'bond_price', 'accrued_interest', 'dirty_price', 'clean_price',
    'bond_yield', 'current_yield',
    'duration', 'modified_duration', 'effective_duration',
    'dollar_duration', 'dv01', 'key_rate_duration',
    'convexity', 'effective_convexity', 'price_change_approx',
    'zero_curve', 'bootstrap_from_par',
    'discount_factor', 'discount_factors',
    'forward_rate', 'instantaneous_forward', 'forward_rate_curve',
    'nelson_siegel', 'nelson_siegel_fit',
    'nelson_siegel_svensson', 'nss_fit',
    'swap_rate', 'swap_value', 'swap_dv01', 'fra_rate',
    'z_spread', 'option_adjusted_spread',
    'credit_default_prob', 'credit_spread_from_pd',
    'portfolio_duration', 'portfolio_convexity',
    'immunization_weights', 'yield_curve_interpolate',
]
