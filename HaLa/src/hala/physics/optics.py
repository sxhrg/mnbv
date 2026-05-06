"""
HaLa Physics - Optics

Provides Snell's law, thin lens equation, single/double slit diffraction,
interference patterns, Fresnel coefficients, and related utilities.
All from scratch using only numpy.
"""

from typing import Dict, Tuple, Optional
import numpy as np


# ===================================================================
# Snell's law
# ===================================================================

def snell_angle(n1: float, n2: float, theta1_deg: float) -> float:
    """
    Compute the refraction angle using Snell's law.

    n1 sin(theta1) = n2 sin(theta2)

    Parameters
    ----------
    n1 : float  Refractive index of medium 1.
    n2 : float  Refractive index of medium 2.
    theta1_deg : float  Angle of incidence (degrees).

    Returns
    -------
    float  Angle of refraction (degrees). Returns NaN for total internal reflection.
    """
    theta1 = np.radians(theta1_deg)
    sin_theta2 = n1 * np.sin(theta1) / n2
    if abs(sin_theta2) > 1.0:
        return float('nan')  # total internal reflection
    return float(np.degrees(np.arcsin(sin_theta2)))


def critical_angle(n1: float, n2: float) -> float:
    """
    Critical angle for total internal reflection (degrees).

    Only defined when n1 > n2.
    """
    if n1 <= n2:
        return 90.0  # no total internal reflection
    return float(np.degrees(np.arcsin(n2 / n1)))


def brewster_angle(n1: float, n2: float) -> float:
    """Brewster's angle (degrees)."""
    return float(np.degrees(np.arctan(n2 / n1)))


# ===================================================================
# Fresnel equations
# ===================================================================

def fresnel_coefficients(n1: float, n2: float,
                         theta_i_deg: float) -> Dict[str, float]:
    """
    Fresnel reflection and transmission coefficients.

    Parameters
    ----------
    n1, n2 : float  Refractive indices.
    theta_i_deg : float  Angle of incidence (degrees).

    Returns
    -------
    dict with ``'Rs'``, ``'Rp'``, ``'Ts'``, ``'Tp'`` (intensity coefficients).
    """
    theta_i = np.radians(theta_i_deg)
    sin_t = n1 * np.sin(theta_i) / n2
    if abs(sin_t) > 1.0:
        # Total internal reflection
        return {'Rs': 1.0, 'Rp': 1.0, 'Ts': 0.0, 'Tp': 0.0}

    theta_t = np.arcsin(sin_t)
    cos_i = np.cos(theta_i)
    cos_t = np.cos(theta_t)

    # Amplitude coefficients
    rs = (n1 * cos_i - n2 * cos_t) / (n1 * cos_i + n2 * cos_t)
    rp = (n2 * cos_i - n1 * cos_t) / (n2 * cos_i + n1 * cos_t)
    ts = 2 * n1 * cos_i / (n1 * cos_i + n2 * cos_t)
    tp = 2 * n1 * cos_i / (n2 * cos_i + n1 * cos_t)

    # Intensity (reflectance / transmittance)
    Rs = rs ** 2
    Rp = rp ** 2
    Ts = (n2 * cos_t) / (n1 * cos_i) * ts ** 2
    Tp = (n2 * cos_t) / (n1 * cos_i) * tp ** 2

    return {'Rs': float(Rs), 'Rp': float(Rp),
            'Ts': float(Ts), 'Tp': float(Tp)}


# ===================================================================
# Thin lens equation
# ===================================================================

def thin_lens_image(f: float, d_o: float) -> Dict[str, float]:
    """
    Thin lens equation: 1/f = 1/d_o + 1/d_i.

    Parameters
    ----------
    f : float   Focal length (m). Positive for converging lens.
    d_o : float Object distance (m). Positive = real object.

    Returns
    -------
    dict with ``'d_i'`` (image distance), ``'magnification'``, ``'real'`` (bool),
    ``'inverted'`` (bool).
    """
    if abs(d_o - f) < 1e-15:
        # Object at focal point -> image at infinity
        return {'d_i': float('inf'), 'magnification': float('inf'),
                'real': False, 'inverted': False}

    d_i = 1.0 / (1.0 / f - 1.0 / d_o)
    m = -d_i / d_o

    return {
        'd_i': float(d_i),
        'magnification': float(m),
        'real': d_i > 0,
        'inverted': m < 0,
    }


def lens_maker(n: float, R1: float, R2: float) -> float:
    """
    Lens-maker's equation: 1/f = (n-1)(1/R1 - 1/R2).

    Parameters
    ----------
    n : float   Refractive index of lens material.
    R1 : float  Radius of curvature of first surface (m).
    R2 : float  Radius of curvature of second surface (m).

    Returns
    -------
    float  Focal length (m).
    """
    inv_f = (n - 1) * (1.0 / R1 - 1.0 / R2)
    if abs(inv_f) < 1e-30:
        return float('inf')
    return 1.0 / inv_f


# ===================================================================
# Diffraction
# ===================================================================

def single_slit_diffraction(wavelength: float, slit_width: float,
                            theta: np.ndarray) -> np.ndarray:
    """
    Intensity pattern for single-slit Fraunhofer diffraction.

    I(theta) = I_0 * (sin(beta) / beta)^2
    where beta = pi * a * sin(theta) / lambda

    Parameters
    ----------
    wavelength : float  Wavelength (m).
    slit_width : float  Slit width (m).
    theta : np.ndarray  Angles (radians).

    Returns
    -------
    np.ndarray  Normalized intensity.
    """
    beta = np.pi * slit_width * np.sin(theta) / wavelength
    # Handle beta = 0 (sinc function)
    intensity = np.ones_like(beta)
    mask = np.abs(beta) > 1e-12
    intensity[mask] = (np.sin(beta[mask]) / beta[mask]) ** 2
    return intensity


def double_slit_diffraction(wavelength: float, slit_width: float,
                            slit_separation: float,
                            theta: np.ndarray) -> np.ndarray:
    """
    Intensity pattern for double-slit Fraunhofer diffraction.

    Combines single-slit envelope with two-slit interference.

    Parameters
    ----------
    wavelength : float
    slit_width : float
    slit_separation : float  Center-to-center distance (m).
    theta : np.ndarray

    Returns
    -------
    np.ndarray  Normalized intensity.
    """
    # Single-slit envelope
    envelope = single_slit_diffraction(wavelength, slit_width, theta)

    # Two-slit interference
    delta = np.pi * slit_separation * np.sin(theta) / wavelength
    interference = np.cos(delta) ** 2

    return envelope * interference


def diffraction_grating(wavelength: float, d: float, N: int,
                        theta: np.ndarray) -> np.ndarray:
    """
    Intensity pattern for an N-slit diffraction grating.

    Parameters
    ----------
    wavelength : float  Wavelength (m).
    d : float           Grating spacing (m).
    N : int             Number of slits.
    theta : np.ndarray  Angles (radians).

    Returns
    -------
    np.ndarray  Normalized intensity.
    """
    delta = np.pi * d * np.sin(theta) / wavelength
    numerator = np.sin(N * delta) ** 2
    denominator = np.sin(delta) ** 2
    # Handle delta = 0 or multiples of pi
    intensity = np.ones_like(delta) * N ** 2
    mask = np.abs(denominator) > 1e-20
    intensity[mask] = numerator[mask] / denominator[mask]
    return intensity / N ** 2  # normalize peak to 1


# ===================================================================
# Interference patterns
# ===================================================================

def thin_film_interference(n_film: float, thickness: float,
                           wavelength: float,
                           theta_deg: float = 0.0) -> Dict[str, object]:
    """
    Thin-film interference analysis.

    Parameters
    ----------
    n_film : float     Refractive index of the film.
    thickness : float  Film thickness (m).
    wavelength : float Wavelength in vacuum (m).
    theta_deg : float  Angle of incidence (degrees).

    Returns
    -------
    dict with ``'path_difference'``, ``'phase_difference'``,
    ``'constructive'`` (bool), ``'order'``.
    """
    theta = np.radians(theta_deg)
    # Refracted angle inside film
    sin_t = np.sin(theta) / n_film
    if abs(sin_t) > 1:
        cos_t = 0.0
    else:
        cos_t = np.sqrt(1 - sin_t ** 2)

    # Optical path difference (including phase shift at reflection)
    opd = 2 * n_film * thickness * cos_t
    # Phase difference (half-wave shift at one surface for n_air < n_film)
    phase = 2 * np.pi * opd / wavelength + np.pi  # one reflection phase shift

    # Constructive if phase is multiple of 2*pi
    order = phase / (2 * np.pi)
    constructive = abs(order - round(order)) < 0.1

    return {
        'path_difference': float(opd),
        'phase_difference': float(phase),
        'constructive': bool(constructive),
        'order': int(round(order)),
    }


# ===================================================================
# Gaussian beam
# ===================================================================

def gaussian_beam(w0: float, wavelength: float,
                  z: np.ndarray) -> Dict[str, np.ndarray]:
    """
    Gaussian beam parameters along the propagation axis.

    Parameters
    ----------
    w0 : float        Beam waist radius (m).
    wavelength : float  Wavelength (m).
    z : np.ndarray    Propagation distances (m).

    Returns
    -------
    dict with ``'w'`` (beam radius), ``'R'`` (radius of curvature),
    ``'z_R'`` (Rayleigh range, scalar).
    """
    z_R = np.pi * w0 ** 2 / wavelength  # Rayleigh range
    w = w0 * np.sqrt(1 + (z / z_R) ** 2)

    R = np.zeros_like(z)
    mask = np.abs(z) > 1e-30
    R[mask] = z[mask] * (1 + (z_R / z[mask]) ** 2)
    R[~mask] = float('inf')

    return {'w': w, 'R': R, 'z_R': float(z_R)}
