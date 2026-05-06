"""
Circuit Filters Module

Analog filter transfer functions and design: RC, RLC, Butterworth,
Chebyshev, Sallen-Key.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Dict, Optional
from dataclasses import dataclass


@dataclass
class TransferFunction:
    """
    Rational transfer function H(s) = num(s) / den(s).

    Coefficients are stored highest-power-first:
        num = [b_m, b_{m-1}, ..., b_0]
        den = [a_n, a_{n-1}, ..., a_0]
    """
    num: np.ndarray
    den: np.ndarray

    def __post_init__(self):
        self.num = np.asarray(self.num, dtype=float)
        self.den = np.asarray(self.den, dtype=float)

    def evaluate(self, freq: np.ndarray) -> np.ndarray:
        """Evaluate H(jw) at the given frequencies (Hz)."""
        freq = np.asarray(freq, dtype=float)
        s = 1j * 2.0 * np.pi * freq
        num_val = np.polyval(self.num, s)
        den_val = np.polyval(self.den, s)
        return num_val / den_val

    def magnitude(self, freq: np.ndarray) -> np.ndarray:
        """Magnitude |H(jw)| in dB."""
        H = self.evaluate(freq)
        return 20.0 * np.log10(np.abs(H) + 1e-30)

    def phase(self, freq: np.ndarray) -> np.ndarray:
        """Phase of H(jw) in degrees."""
        H = self.evaluate(freq)
        return np.angle(H, deg=True)

    def bode(self, freq: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """Return (magnitude_dB, phase_deg)."""
        return self.magnitude(freq), self.phase(freq)

    @property
    def order(self) -> int:
        return len(self.den) - 1

    def cutoff_frequency(self) -> float:
        """Approximate -3 dB cutoff frequency (Hz) by binary search."""
        dc_gain = np.abs(self.evaluate(np.array([1e-6]))[0])
        target = dc_gain / np.sqrt(2.0)
        lo, hi = 1e-2, 1e12
        for _ in range(100):
            mid = np.sqrt(lo * hi)
            mag = np.abs(self.evaluate(np.array([mid]))[0])
            if mag > target:
                lo = mid
            else:
                hi = mid
        return float(np.sqrt(lo * hi))


# ====================== RC Filters ======================

def lowpass_rc(R: float, C: float) -> TransferFunction:
    """
    First-order RC low-pass filter.

    H(s) = 1 / (RCs + 1)
    """
    tau = R * C
    return TransferFunction(num=[1.0], den=[tau, 1.0])


def highpass_rc(R: float, C: float) -> TransferFunction:
    """
    First-order RC high-pass filter.

    H(s) = RCs / (RCs + 1)
    """
    tau = R * C
    return TransferFunction(num=[tau, 0.0], den=[tau, 1.0])


# ====================== RLC Filters ======================

def bandpass_rlc(R: float, L: float, C: float) -> TransferFunction:
    """
    Series RLC bandpass filter.

    H(s) = RCs / (LCs^2 + RCs + 1)
    """
    return TransferFunction(
        num=[R * C, 0.0],
        den=[L * C, R * C, 1.0],
    )


def notch_filter(R: float, L: float, C: float) -> TransferFunction:
    """
    Series RLC notch (band-reject) filter.

    H(s) = (LCs^2 + 1) / (LCs^2 + RCs + 1)
    """
    return TransferFunction(
        num=[L * C, 0.0, 1.0],
        den=[L * C, R * C, 1.0],
    )


# ====================== Butterworth Filter ======================

def butterworth_filter(order: int, cutoff: float,
                       filter_type: str = 'lowpass') -> TransferFunction:
    """
    Butterworth filter design.

    Parameters
    ----------
    order : int
        Filter order.
    cutoff : float
        Cutoff frequency (Hz).
    filter_type : str
        'lowpass' or 'highpass'.

    Returns
    -------
    TransferFunction
    """
    wc = 2.0 * np.pi * cutoff

    # Butterworth poles on the unit circle (left half-plane)
    poles = []
    for k in range(order):
        theta = np.pi * (2 * k + order + 1) / (2 * order)
        poles.append(wc * np.exp(1j * theta))

    # Build denominator polynomial from poles
    den = np.array([1.0])
    for p in poles:
        if np.abs(p.imag) < 1e-10:
            # Real pole
            den = np.convolve(den, [1.0, -p.real])
        else:
            # Complex conjugate pair (only process once)
            if p.imag > 0:
                # (s - p)(s - p*) = s^2 - 2*Re(p)*s + |p|^2
                den = np.convolve(den, [1.0, -2.0 * p.real, abs(p) ** 2])

    den = den.real

    if filter_type == 'lowpass':
        # DC gain = 1 => num = den[-1]
        num = np.array([den[-1]])
    elif filter_type == 'highpass':
        # For highpass: H_hp(s) = s^n / den(s) scaled for unity gain at inf
        num = np.zeros(order + 1)
        num[0] = 1.0
        num = num * (den[-1] / den[0])
    else:
        raise ValueError(f"Unsupported filter_type: {filter_type}")

    return TransferFunction(num=num, den=den)


# ====================== Chebyshev Filter ======================

def chebyshev_filter(order: int, cutoff: float,
                     ripple: float = 1.0,
                     filter_type: str = 'lowpass') -> TransferFunction:
    """
    Chebyshev Type I filter design.

    Parameters
    ----------
    order : int
    cutoff : float
        Cutoff frequency (Hz).
    ripple : float
        Passband ripple (dB).
    filter_type : str
        'lowpass' or 'highpass'.

    Returns
    -------
    TransferFunction
    """
    wc = 2.0 * np.pi * cutoff
    eps = np.sqrt(10.0 ** (ripple / 10.0) - 1.0)

    # Chebyshev poles
    poles = []
    for k in range(order):
        theta = np.pi * (2 * k + 1) / (2 * order)
        sigma = -wc * np.sinh(np.arcsinh(1.0 / eps) / order) * np.sin(theta)
        omega = wc * np.cosh(np.arcsinh(1.0 / eps) / order) * np.cos(theta)
        poles.append(complex(sigma, omega))

    # Build denominator
    den = np.array([1.0])
    for p in poles:
        if np.abs(p.imag) < 1e-10:
            den = np.convolve(den, [1.0, -p.real])
        else:
            if p.imag > 0:
                den = np.convolve(den, [1.0, -2.0 * p.real, abs(p) ** 2])

    den = den.real

    # Numerator: DC gain adjustment
    if filter_type == 'lowpass':
        dc_den = den[-1]
        if order % 2 == 0:
            gain = dc_den / (1.0 + eps ** 2) ** 0.5
        else:
            gain = dc_den
        num = np.array([gain])
    elif filter_type == 'highpass':
        num = np.zeros(order + 1)
        num[0] = 1.0
        num = num * (den[-1] / den[0])
    else:
        raise ValueError(f"Unsupported filter_type: {filter_type}")

    return TransferFunction(num=num, den=den)


# ====================== Sallen-Key Low-Pass ======================

def sallen_key_lowpass(R1: float, R2: float,
                       C1: float, C2: float) -> TransferFunction:
    """
    Sallen-Key (VCVS) second-order low-pass filter.

    H(s) = 1 / (R1*R2*C1*C2*s^2 + (R1*C2 + R2*C2)*s + 1)

    (Unity-gain topology, K = 1.)
    """
    a2 = R1 * R2 * C1 * C2
    a1 = R1 * C2 + R2 * C2
    return TransferFunction(num=[1.0], den=[a2, a1, 1.0])


# ====================== Active Filter Design ======================

def active_filter_design(filter_type: str = 'lowpass',
                         order: int = 2,
                         cutoff: float = 1000.0,
                         topology: str = 'sallen_key',
                         Q: float = 0.707) -> Dict:
    """
    Design an active filter and return component values.

    Parameters
    ----------
    filter_type : 'lowpass', 'highpass', 'bandpass'
    order : int (must be even for Sallen-Key cascades)
    cutoff : float (Hz)
    topology : 'sallen_key'
    Q : float -- quality factor for each second-order section

    Returns
    -------
    dict with 'sections' (list of component dicts) and 'transfer_function'.
    """
    wc = 2.0 * np.pi * cutoff
    n_sections = (order + 1) // 2
    sections = []

    for i in range(n_sections):
        if topology == 'sallen_key':
            # Choose C, compute R for desired cutoff and Q
            C = 10e-9  # 10 nF default
            R = 1.0 / (wc * C)

            # For Butterworth Q at each stage
            theta = np.pi * (2 * i + 1) / (2 * order)
            Q_stage = 1.0 / (2.0 * np.cos(theta)) if order > 1 else Q

            # Sallen-Key component selection
            # R1 = R2 = R, C1 = C * 2*Q, C2 = C / (2*Q)
            C1 = C * 2.0 * Q_stage
            C2 = C / (2.0 * Q_stage)
            R1 = R
            R2 = R

            sections.append({
                'R1': R1, 'R2': R2, 'C1': C1, 'C2': C2,
                'Q': Q_stage,
                'topology': 'sallen_key',
                'type': filter_type,
            })

    # Build overall transfer function by cascading sections
    overall_num = np.array([1.0])
    overall_den = np.array([1.0])
    for sec in sections:
        tf = sallen_key_lowpass(sec['R1'], sec['R2'], sec['C1'], sec['C2'])
        overall_num = np.convolve(overall_num, tf.num)
        overall_den = np.convolve(overall_den, tf.den)

    return {
        'sections': sections,
        'transfer_function': TransferFunction(num=overall_num, den=overall_den),
        'order': order,
        'cutoff_hz': cutoff,
        'filter_type': filter_type,
    }


__all__ = [
    'TransferFunction',
    'lowpass_rc',
    'highpass_rc',
    'bandpass_rlc',
    'notch_filter',
    'butterworth_filter',
    'chebyshev_filter',
    'sallen_key_lowpass',
    'active_filter_design',
]
