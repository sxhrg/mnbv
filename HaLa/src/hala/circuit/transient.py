"""
Circuit Transient Analysis Module

Time-domain simulation of electrical circuits: transient analysis using
numerical integration (backward Euler, trapezoidal), companion models
for capacitors/inductors, nonlinear Newton-Raphson iteration, PWL sources,
step/pulse/sinusoidal sources, and waveform analysis.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, Dict, List, Callable


# ====================== Source Waveforms ======================

def dc_source(value: float) -> Callable:
    """DC voltage/current source."""
    return lambda t: value


def step_source(v0: float, v1: float, t_step: float,
                t_rise: float = 0.0) -> Callable:
    """Step source with optional rise time."""
    def f(t):
        if t < t_step:
            return v0
        elif t_rise > 0 and t < t_step + t_rise:
            return v0 + (v1 - v0) * (t - t_step) / t_rise
        return v1
    return f


def pulse_source(v0: float, v1: float, period: float,
                 duty: float = 0.5, t_rise: float = 0.0,
                 t_fall: float = 0.0, t_delay: float = 0.0) -> Callable:
    """Periodic pulse source."""
    def f(t):
        if t < t_delay:
            return v0
        t_eff = (t - t_delay) % period
        t_on = duty * period
        if t_eff < t_rise:
            return v0 + (v1 - v0) * t_eff / max(t_rise, 1e-15)
        elif t_eff < t_rise + t_on:
            return v1
        elif t_eff < t_rise + t_on + t_fall:
            return v1 + (v0 - v1) * (t_eff - t_rise - t_on) / max(t_fall, 1e-15)
        return v0
    return f


def sin_source(offset: float, amplitude: float, freq: float,
               phase: float = 0.0, damping: float = 0.0,
               t_delay: float = 0.0) -> Callable:
    """Sinusoidal source with optional damping."""
    def f(t):
        if t < t_delay:
            return offset
        dt = t - t_delay
        return offset + amplitude * np.sin(2 * np.pi * freq * dt + phase) * np.exp(-damping * dt)
    return f


def pwl_source(times: np.ndarray, values: np.ndarray) -> Callable:
    """Piecewise-linear source from time-value pairs."""
    times = np.asarray(times, dtype=float)
    values = np.asarray(values, dtype=float)
    return lambda t: float(np.interp(t, times, values))


def am_source(carrier_freq: float, mod_freq: float,
              carrier_amp: float = 1.0, mod_depth: float = 0.5,
              offset: float = 0.0) -> Callable:
    """Amplitude-modulated source."""
    def f(t):
        envelope = 1.0 + mod_depth * np.sin(2 * np.pi * mod_freq * t)
        return offset + carrier_amp * envelope * np.sin(2 * np.pi * carrier_freq * t)
    return f


def fm_source(carrier_freq: float, mod_freq: float,
              carrier_amp: float = 1.0, freq_dev: float = 100.0,
              offset: float = 0.0) -> Callable:
    """Frequency-modulated source."""
    def f(t):
        phase = 2 * np.pi * carrier_freq * t + (freq_dev / mod_freq) * np.sin(2 * np.pi * mod_freq * t)
        return offset + carrier_amp * np.sin(phase)
    return f


# ====================== Companion Models ======================

class CapacitorCompanion:
    """Companion model for capacitor in transient analysis."""

    def __init__(self, capacitance: float, method: str = "trapezoidal"):
        self.C = capacitance
        self.method = method
        self.v_prev = 0.0
        self.i_prev = 0.0

    def get_companion(self, dt: float) -> Tuple[float, float]:
        """Return (conductance, current_source) for companion model."""
        if self.method == "backward_euler":
            G = self.C / dt
            I = G * self.v_prev
            return G, I
        else:  # trapezoidal
            G = 2.0 * self.C / dt
            I = G * self.v_prev + self.i_prev
            return G, I

    def update(self, v_new: float, dt: float):
        if self.method == "backward_euler":
            self.i_prev = self.C * (v_new - self.v_prev) / dt
        else:
            G = 2.0 * self.C / dt
            self.i_prev = G * (v_new - self.v_prev) - self.i_prev
        self.v_prev = v_new


class InductorCompanion:
    """Companion model for inductor in transient analysis."""

    def __init__(self, inductance: float, method: str = "trapezoidal"):
        self.L = inductance
        self.method = method
        self.i_prev = 0.0
        self.v_prev = 0.0

    def get_companion(self, dt: float) -> Tuple[float, float]:
        if self.method == "backward_euler":
            G = dt / self.L
            return G, self.i_prev
        else:
            G = dt / (2.0 * self.L)
            return G, self.i_prev + G * self.v_prev

    def update(self, v_new: float, dt: float):
        if self.method == "backward_euler":
            self.i_prev += dt / self.L * v_new
        else:
            G = dt / (2.0 * self.L)
            self.i_prev += G * (v_new + self.v_prev)
        self.v_prev = v_new


# ====================== Diode Model ======================

class DiodeModel:
    """Shockley diode model for nonlinear circuit analysis."""

    def __init__(self, Is: float = 1e-14, n: float = 1.0,
                 Vt: float = 0.02585, Rs: float = 0.0, Bv: float = 100.0):
        self.Is = Is
        self.n = n
        self.Vt = Vt
        self.Rs = Rs
        self.Bv = Bv

    def current(self, Vd: float) -> float:
        x = min(Vd / (self.n * self.Vt), 40.0)
        return self.Is * (np.exp(x) - 1.0)

    def conductance(self, Vd: float) -> float:
        x = min(Vd / (self.n * self.Vt), 40.0)
        return self.Is / (self.n * self.Vt) * np.exp(x)

    def linearize(self, Vd: float) -> Tuple[float, float]:
        G = self.conductance(Vd)
        I = self.current(Vd)
        return G, I - G * Vd


# ====================== MOSFET Model (Level 1) ======================

class MOSFETModel:
    """Simple MOSFET model (Shichman-Hodges, Level 1)."""

    def __init__(self, Vth: float = 0.7, Kp: float = 1e-4,
                 W: float = 10e-6, L: float = 1e-6,
                 lambda_: float = 0.01, is_nmos: bool = True):
        self.Vth = Vth
        self.Kp = Kp
        self.W = W
        self.L = L
        self.lambda_ = lambda_
        self.is_nmos = is_nmos
        self.beta = Kp * W / L

    def current(self, Vgs: float, Vds: float) -> float:
        if not self.is_nmos:
            Vgs, Vds = -Vgs, -Vds
        if Vgs <= self.Vth:
            return 0.0
        Vov = Vgs - self.Vth
        if Vds < Vov:
            Id = self.beta * (Vov * Vds - 0.5 * Vds**2) * (1 + self.lambda_ * Vds)
        else:
            Id = 0.5 * self.beta * Vov**2 * (1 + self.lambda_ * Vds)
        return Id if self.is_nmos else -Id

    def gm(self, Vgs: float, Vds: float) -> float:
        eps = 1e-6
        return (self.current(Vgs + eps, Vds) - self.current(Vgs - eps, Vds)) / (2 * eps)

    def gds(self, Vgs: float, Vds: float) -> float:
        eps = 1e-6
        return (self.current(Vgs, Vds + eps) - self.current(Vgs, Vds - eps)) / (2 * eps)


# ====================== BJT Model (Ebers-Moll) ======================

class BJTModel:
    """Ebers-Moll BJT model."""

    def __init__(self, Is: float = 1e-15, Bf: float = 100.0,
                 Br: float = 1.0, Vt: float = 0.02585, is_npn: bool = True):
        self.Is = Is
        self.Bf = Bf
        self.Br = Br
        self.Vt = Vt
        self.is_npn = is_npn

    def currents(self, Vbe: float, Vbc: float) -> Tuple[float, float, float]:
        if not self.is_npn:
            Vbe, Vbc = -Vbe, -Vbc
        x_be = min(Vbe / self.Vt, 40.0)
        x_bc = min(Vbc / self.Vt, 40.0)
        If = self.Is * (np.exp(x_be) - 1.0)
        Ir = self.Is * (np.exp(x_bc) - 1.0)
        Ic = If - Ir / self.Br - Ir
        Ib = If / self.Bf + Ir / self.Br
        Ie = -(Ic + Ib)
        if not self.is_npn:
            return -Ic, -Ib, -Ie
        return Ic, Ib, Ie


# ====================== Transient Solver ======================

class TransientCircuit:
    """
    Simple transient circuit simulator using MNA.
    Supports R, C, L, V/I sources, and diodes.
    """

    def __init__(self, n_nodes: int):
        self.n = n_nodes
        self.resistors = []
        self.capacitors = []
        self.inductors = []
        self.vsources = []
        self.isources = []
        self.diodes = []

    def add_resistor(self, n1: int, n2: int, R: float):
        self.resistors.append((n1, n2, R))

    def add_capacitor(self, n1: int, n2: int, C: float, method: str = "trapezoidal"):
        self.capacitors.append((n1, n2, CapacitorCompanion(C, method)))

    def add_inductor(self, n1: int, n2: int, L: float, method: str = "trapezoidal"):
        self.inductors.append((n1, n2, InductorCompanion(L, method)))

    def add_vsource(self, n_pos: int, n_neg: int, waveform: Callable):
        self.vsources.append((n_pos, n_neg, waveform))

    def add_isource(self, n_pos: int, n_neg: int, waveform: Callable):
        self.isources.append((n_pos, n_neg, waveform))

    def add_diode(self, n_anode: int, n_cathode: int, model=None):
        if model is None:
            model = DiodeModel()
        self.diodes.append((n_anode, n_cathode, model))

    def simulate(self, t_end: float, dt: float,
                 max_newton: int = 20, newton_tol: float = 1e-9) -> Dict:
        n_steps = int(t_end / dt) + 1
        n = self.n
        n_vs = len(self.vsources)
        size = n + n_vs
        times = np.linspace(0, t_end, n_steps)
        voltages = np.zeros((n_steps, n))
        vs_currents = np.zeros((n_steps, n_vs))
        v_prev = np.zeros(n)

        for step in range(1, n_steps):
            t = times[step]
            v_guess = v_prev.copy()
            for newton_iter in range(max_newton):
                G = np.zeros((size, size))
                rhs = np.zeros(size)
                # Resistors
                for n1, n2, R in self.resistors:
                    g = 1.0 / R
                    if n1 > 0:
                        G[n1-1, n1-1] += g
                        if n2 > 0: G[n1-1, n2-1] -= g
                    if n2 > 0:
                        G[n2-1, n2-1] += g
                        if n1 > 0: G[n2-1, n1-1] -= g
                # Capacitors
                for n1, n2, comp in self.capacitors:
                    g_c, i_c = comp.get_companion(dt)
                    if n1 > 0:
                        G[n1-1, n1-1] += g_c
                        rhs[n1-1] += i_c
                        if n2 > 0: G[n1-1, n2-1] -= g_c
                    if n2 > 0:
                        G[n2-1, n2-1] += g_c
                        rhs[n2-1] -= i_c
                        if n1 > 0: G[n2-1, n1-1] -= g_c
                # Inductors
                for n1, n2, comp in self.inductors:
                    g_l, i_l = comp.get_companion(dt)
                    if n1 > 0:
                        G[n1-1, n1-1] += g_l
                        rhs[n1-1] += i_l
                        if n2 > 0: G[n1-1, n2-1] -= g_l
                    if n2 > 0:
                        G[n2-1, n2-1] += g_l
                        rhs[n2-1] -= i_l
                        if n1 > 0: G[n2-1, n1-1] -= g_l
                # Voltage sources
                for idx, (n_pos, n_neg, wfm) in enumerate(self.vsources):
                    row = n + idx
                    if n_pos > 0:
                        G[n_pos-1, row] += 1.0
                        G[row, n_pos-1] += 1.0
                    if n_neg > 0:
                        G[n_neg-1, row] -= 1.0
                        G[row, n_neg-1] -= 1.0
                    rhs[row] = wfm(t)
                # Current sources
                for n_pos, n_neg, wfm in self.isources:
                    i_val = wfm(t)
                    if n_pos > 0: rhs[n_pos-1] += i_val
                    if n_neg > 0: rhs[n_neg-1] -= i_val
                # Diodes
                for n_a, n_c, model in self.diodes:
                    va = v_guess[n_a-1] if n_a > 0 else 0.0
                    vc = v_guess[n_c-1] if n_c > 0 else 0.0
                    g_d, i_eq = model.linearize(va - vc)
                    if n_a > 0:
                        G[n_a-1, n_a-1] += g_d
                        rhs[n_a-1] -= i_eq
                        if n_c > 0: G[n_a-1, n_c-1] -= g_d
                    if n_c > 0:
                        G[n_c-1, n_c-1] += g_d
                        rhs[n_c-1] += i_eq
                        if n_a > 0: G[n_c-1, n_a-1] -= g_d
                # Solve
                try:
                    x = np.linalg.solve(G, rhs)
                except np.linalg.LinAlgError:
                    G += np.eye(size) * 1e-12
                    x = np.linalg.solve(G, rhs)
                v_new = x[:n]
                if np.max(np.abs(v_new - v_guess)) < newton_tol:
                    break
                v_guess = v_new.copy()
            # Update companions
            for n1, n2, comp in self.capacitors:
                v1 = v_new[n1-1] if n1 > 0 else 0.0
                v2 = v_new[n2-1] if n2 > 0 else 0.0
                comp.update(v1 - v2, dt)
            for n1, n2, comp in self.inductors:
                v1 = v_new[n1-1] if n1 > 0 else 0.0
                v2 = v_new[n2-1] if n2 > 0 else 0.0
                comp.update(v1 - v2, dt)
            voltages[step] = v_new
            if n_vs > 0:
                vs_currents[step] = x[n:n+n_vs]
            v_prev = v_new.copy()
        return dict(time=times, voltages=voltages, vs_currents=vs_currents)


# ====================== Waveform Analysis ======================

def measure_rise_time(t: np.ndarray, v: np.ndarray,
                      low_pct: float = 0.1, high_pct: float = 0.9) -> float:
    """Measure rise time between low_pct and high_pct of final value."""
    v_min, v_max = np.min(v), np.max(v)
    v_range = v_max - v_min
    if v_range < 1e-15:
        return 0.0
    v_low = v_min + low_pct * v_range
    v_high = v_min + high_pct * v_range
    t_low = np.interp(v_low, v, t) if v[-1] > v[0] else np.interp(v_low, v[::-1], t[::-1])
    t_high = np.interp(v_high, v, t) if v[-1] > v[0] else np.interp(v_high, v[::-1], t[::-1])
    return abs(t_high - t_low)


def measure_overshoot(v: np.ndarray) -> float:
    """Measure percent overshoot relative to final value."""
    step = v[-1] - v[0]
    if abs(step) < 1e-15:
        return 0.0
    return float((np.max(v) - v[-1]) / abs(step) * 100.0)


def measure_settling_time(t: np.ndarray, v: np.ndarray,
                          tolerance: float = 0.02) -> float:
    """Measure settling time to within tolerance of final value."""
    band = max(abs(v[-1]) * tolerance, tolerance * 0.001)
    settled = np.abs(v - v[-1]) <= band
    for i in range(len(settled) - 1, -1, -1):
        if not settled[i]:
            return float(t[min(i + 1, len(t) - 1)])
    return 0.0


def measure_frequency(t: np.ndarray, v: np.ndarray) -> float:
    """Estimate dominant frequency via zero-crossing analysis."""
    v_mean = np.mean(v)
    crossings = []
    for i in range(1, len(v)):
        if (v[i-1] - v_mean) * (v[i] - v_mean) < 0:
            frac = (v_mean - v[i-1]) / (v[i] - v[i-1])
            crossings.append(t[i-1] + frac * (t[i] - t[i-1]))
    if len(crossings) < 2:
        return 0.0
    periods = np.diff(crossings[::2])
    if len(periods) == 0:
        return 0.0
    return float(1.0 / np.mean(periods))


def measure_thd(v: np.ndarray, fs: float, fundamental_freq: float,
                n_harmonics: int = 10) -> float:
    """Total Harmonic Distortion."""
    N = len(v)
    V = np.fft.rfft(v * np.hanning(N))
    freqs = np.fft.rfftfreq(N, 1.0 / fs)
    mag = np.abs(V) / N * 2
    f0_idx = np.argmin(np.abs(freqs - fundamental_freq))
    V1 = mag[f0_idx]
    if V1 < 1e-15:
        return 0.0
    harmonic_power = sum(mag[np.argmin(np.abs(freqs - h * fundamental_freq))]**2
                         for h in range(2, n_harmonics + 1))
    return float(np.sqrt(harmonic_power) / V1 * 100.0)


def measure_rms(v: np.ndarray) -> float:
    """RMS value of waveform."""
    return float(np.sqrt(np.mean(v ** 2)))


def measure_peak_to_peak(v: np.ndarray) -> float:
    """Peak-to-peak value."""
    return float(np.max(v) - np.min(v))


def measure_duty_cycle(t: np.ndarray, v: np.ndarray,
                       threshold: float = None) -> float:
    """Measure duty cycle of a periodic waveform."""
    if threshold is None:
        threshold = 0.5 * (np.max(v) + np.min(v))
    dt = t[1] - t[0] if len(t) > 1 else 1.0
    high_time = np.sum(v > threshold) * dt
    total_time = t[-1] - t[0]
    if total_time < 1e-15:
        return 0.0
    return float(high_time / total_time)


def measure_slew_rate(t: np.ndarray, v: np.ndarray) -> float:
    """Maximum slew rate (dv/dt) of waveform."""
    if len(t) < 2:
        return 0.0
    dv = np.diff(v)
    dt_arr = np.diff(t)
    dt_arr = np.maximum(dt_arr, 1e-15)
    return float(np.max(np.abs(dv / dt_arr)))


def measure_delay(t: np.ndarray, v_in: np.ndarray, v_out: np.ndarray,
                  threshold: float = 0.5) -> float:
    """Measure propagation delay between input and output crossing threshold level."""
    v_in_range = np.max(v_in) - np.min(v_in)
    v_out_range = np.max(v_out) - np.min(v_out)
    v_in_th = np.min(v_in) + threshold * v_in_range
    v_out_th = np.min(v_out) + threshold * v_out_range
    t_in = None
    t_out = None
    for i in range(1, len(v_in)):
        if (v_in[i-1] - v_in_th) * (v_in[i] - v_in_th) < 0 and t_in is None:
            frac = (v_in_th - v_in[i-1]) / (v_in[i] - v_in[i-1])
            t_in = t[i-1] + frac * (t[i] - t[i-1])
            break
    for i in range(1, len(v_out)):
        if (v_out[i-1] - v_out_th) * (v_out[i] - v_out_th) < 0 and t_out is None:
            frac = (v_out_th - v_out[i-1]) / (v_out[i] - v_out[i-1])
            t_out = t[i-1] + frac * (t[i] - t[i-1])
            break
    if t_in is not None and t_out is not None:
        return float(t_out - t_in)
    return 0.0


__all__ = [
    "dc_source", "step_source", "pulse_source", "sin_source",
    "pwl_source", "am_source", "fm_source",
    "CapacitorCompanion", "InductorCompanion",
    "DiodeModel", "MOSFETModel", "BJTModel",
    "TransientCircuit",
    "measure_rise_time", "measure_overshoot", "measure_settling_time",
    "measure_frequency", "measure_thd", "measure_rms",
    "measure_peak_to_peak", "measure_duty_cycle",
    "measure_slew_rate", "measure_delay",
]
