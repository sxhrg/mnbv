"""
HaLa Physics - Special Relativity

Provides Lorentz transformation, time dilation, length contraction,
relativistic energy/momentum, velocity addition, and related utilities.
All from scratch using only numpy.
"""

from typing import Dict, Tuple
import numpy as np


# Speed of light (m/s)
_c = 299792458.0


# ===================================================================
# Lorentz factor
# ===================================================================

def lorentz_factor(v: float, c: float = _c) -> float:
    """
    Lorentz factor gamma = 1 / sqrt(1 - v^2/c^2).

    Parameters
    ----------
    v : float  Velocity (m/s).
    c : float  Speed of light (m/s).

    Returns
    -------
    float
    """
    beta = v / c
    if abs(beta) >= 1.0:
        return float('inf')
    return 1.0 / np.sqrt(1.0 - beta ** 2)


def beta(v: float, c: float = _c) -> float:
    """Relativistic beta = v / c."""
    return v / c


# ===================================================================
# Lorentz transformation
# ===================================================================

def lorentz_transform(x: float, t: float, v: float,
                      c: float = _c) -> Tuple[float, float]:
    """
    Lorentz transformation from frame S to frame S' moving at velocity *v*
    along the x-axis.

    x' = gamma (x - v t)
    t' = gamma (t - v x / c^2)

    Parameters
    ----------
    x : float  Position in S (m).
    t : float  Time in S (s).
    v : float  Velocity of S' relative to S (m/s).

    Returns
    -------
    (x', t')
    """
    gamma = lorentz_factor(v, c)
    x_prime = gamma * (x - v * t)
    t_prime = gamma * (t - v * x / c ** 2)
    return float(x_prime), float(t_prime)


def inverse_lorentz_transform(x_prime: float, t_prime: float, v: float,
                              c: float = _c) -> Tuple[float, float]:
    """
    Inverse Lorentz transformation (S' -> S).

    x = gamma (x' + v t')
    t = gamma (t' + v x' / c^2)
    """
    gamma = lorentz_factor(v, c)
    x = gamma * (x_prime + v * t_prime)
    t = gamma * (t_prime + v * x_prime / c ** 2)
    return float(x), float(t)


def lorentz_transform_4vector(event: np.ndarray, v: float,
                              c: float = _c) -> np.ndarray:
    """
    Lorentz boost of a 4-vector (ct, x, y, z) along the x-axis.

    Parameters
    ----------
    event : np.ndarray of shape (4,)
        (ct, x, y, z).
    v : float
        Boost velocity (m/s).

    Returns
    -------
    np.ndarray of shape (4,)
    """
    gamma = lorentz_factor(v, c)
    b = v / c
    ct, x, y, z = event
    ct_prime = gamma * (ct - b * x)
    x_prime = gamma * (x - b * ct)
    return np.array([ct_prime, x_prime, y, z])


# ===================================================================
# Time dilation
# ===================================================================

def time_dilation(delta_t0: float, v: float, c: float = _c) -> float:
    """
    Time dilation: delta_t = gamma * delta_t0.

    Parameters
    ----------
    delta_t0 : float  Proper time interval (s).
    v : float         Relative velocity (m/s).

    Returns
    -------
    float  Dilated time interval (s).
    """
    return delta_t0 * lorentz_factor(v, c)


def proper_time(delta_t: float, v: float, c: float = _c) -> float:
    """Inverse: proper time from dilated time."""
    gamma = lorentz_factor(v, c)
    if gamma == float('inf'):
        return 0.0
    return delta_t / gamma


# ===================================================================
# Length contraction
# ===================================================================

def length_contraction(L0: float, v: float, c: float = _c) -> float:
    """
    Length contraction: L = L0 / gamma.

    Parameters
    ----------
    L0 : float  Proper length (m).
    v : float   Relative velocity (m/s).

    Returns
    -------
    float  Contracted length (m).
    """
    gamma = lorentz_factor(v, c)
    if gamma == float('inf'):
        return 0.0
    return L0 / gamma


def proper_length(L: float, v: float, c: float = _c) -> float:
    """Inverse: proper length from contracted length."""
    return L * lorentz_factor(v, c)


# ===================================================================
# Relativistic energy and momentum
# ===================================================================

def relativistic_energy(m: float, v: float, c: float = _c) -> float:
    """
    Total relativistic energy: E = gamma m c^2.

    Parameters
    ----------
    m : float  Rest mass (kg).
    v : float  Velocity (m/s).

    Returns
    -------
    float  Energy (J).
    """
    return lorentz_factor(v, c) * m * c ** 2


def rest_energy(m: float, c: float = _c) -> float:
    """Rest energy: E_0 = m c^2."""
    return m * c ** 2


def kinetic_energy(m: float, v: float, c: float = _c) -> float:
    """Relativistic kinetic energy: K = (gamma - 1) m c^2."""
    return (lorentz_factor(v, c) - 1) * m * c ** 2


def relativistic_momentum(m: float, v: float, c: float = _c) -> float:
    """
    Relativistic momentum: p = gamma m v.

    Parameters
    ----------
    m : float  Rest mass (kg).
    v : float  Velocity (m/s).

    Returns
    -------
    float  Momentum (kg m/s).
    """
    return lorentz_factor(v, c) * m * v


def energy_momentum_relation(m: float, p: float, c: float = _c) -> float:
    """
    Energy from the energy-momentum relation: E^2 = (pc)^2 + (mc^2)^2.

    Returns
    -------
    float  Energy (J).
    """
    return np.sqrt((p * c) ** 2 + (m * c ** 2) ** 2)


def mass_from_energy(E: float, c: float = _c) -> float:
    """Equivalent mass from energy: m = E / c^2."""
    return E / c ** 2


# ===================================================================
# Relativistic velocity addition
# ===================================================================

def velocity_addition(u: float, v: float, c: float = _c) -> float:
    """
    Relativistic velocity addition.

    If an object moves at velocity *u* in frame S', and S' moves at *v*
    relative to S, the velocity in S is:

    w = (u + v) / (1 + u*v/c^2)

    Parameters
    ----------
    u : float  Velocity in S' (m/s).
    v : float  Velocity of S' relative to S (m/s).

    Returns
    -------
    float  Velocity in S (m/s).
    """
    return (u + v) / (1 + u * v / c ** 2)


# ===================================================================
# Relativistic Doppler effect
# ===================================================================

def doppler_relativistic(f0: float, v: float, c: float = _c) -> float:
    """
    Relativistic Doppler effect for a source moving directly away.

    f_obs = f0 * sqrt((1 - beta) / (1 + beta))

    Parameters
    ----------
    f0 : float  Source frequency (Hz).
    v : float   Recession velocity (m/s). Positive = moving away.

    Returns
    -------
    float  Observed frequency (Hz).
    """
    b = v / c
    if abs(b) >= 1.0:
        return 0.0
    return f0 * np.sqrt((1 - b) / (1 + b))


def doppler_wavelength(lambda0: float, v: float, c: float = _c) -> float:
    """
    Relativistic Doppler shift for wavelength.

    lambda_obs = lambda0 * sqrt((1 + beta) / (1 - beta))
    """
    b = v / c
    if abs(b) >= 1.0:
        return float('inf')
    return lambda0 * np.sqrt((1 + b) / (1 - b))


# ===================================================================
# Spacetime interval
# ===================================================================

def spacetime_interval(dx: float, dy: float, dz: float, dt: float,
                       c: float = _c) -> float:
    """
    Spacetime interval: ds^2 = -(c dt)^2 + dx^2 + dy^2 + dz^2.

    Returns ds^2 (can be negative for timelike intervals).
    """
    return -(c * dt) ** 2 + dx ** 2 + dy ** 2 + dz ** 2


def interval_type(ds2: float) -> str:
    """Classify a spacetime interval."""
    if ds2 < -1e-20:
        return 'timelike'
    elif ds2 > 1e-20:
        return 'spacelike'
    else:
        return 'lightlike'


# ===================================================================
# Relativistic mass increase (historical, for completeness)
# ===================================================================

def relativistic_mass(m0: float, v: float, c: float = _c) -> float:
    """Relativistic mass: m_rel = gamma * m0 (historical concept)."""
    return lorentz_factor(v, c) * m0


# ===================================================================
# Four-momentum
# ===================================================================

def four_momentum(m: float, v: np.ndarray, c: float = _c) -> np.ndarray:
    """
    Compute the four-momentum (E/c, px, py, pz).

    Parameters
    ----------
    m : float         Rest mass (kg).
    v : np.ndarray    3-velocity (m/s), shape (3,).

    Returns
    -------
    np.ndarray of shape (4,)
    """
    speed = np.linalg.norm(v)
    gamma = lorentz_factor(speed, c)
    p = gamma * m * v
    E = gamma * m * c ** 2
    return np.array([E / c, p[0], p[1], p[2]])
