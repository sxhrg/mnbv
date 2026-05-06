"""
HaLa Physics - Thermodynamics

Provides ideal gas law, heat transfer (conduction, convection, radiation),
entropy calculations, Carnot cycle analysis, and related utilities.
All from scratch using only numpy.
"""

from typing import Dict, Tuple
import numpy as np


# ===================================================================
# Ideal gas law
# ===================================================================

def ideal_gas_pressure(n: float, T: float, V: float,
                       R: float = 8.314462618) -> float:
    """
    Pressure from the ideal gas law: P = nRT / V.

    Parameters
    ----------
    n : float  Moles of gas.
    T : float  Temperature (K).
    V : float  Volume (m^3).
    R : float  Gas constant (J/(mol K)).

    Returns
    -------
    float  Pressure (Pa).
    """
    return n * R * T / V


def ideal_gas_volume(n: float, T: float, P: float,
                     R: float = 8.314462618) -> float:
    """Volume from ideal gas law: V = nRT / P."""
    return n * R * T / P


def ideal_gas_temperature(P: float, V: float, n: float,
                          R: float = 8.314462618) -> float:
    """Temperature from ideal gas law: T = PV / (nR)."""
    return P * V / (n * R)


def ideal_gas_internal_energy(n: float, T: float, f: int = 3,
                              R: float = 8.314462618) -> float:
    """
    Internal energy of an ideal gas: U = (f/2) n R T.

    Parameters
    ----------
    f : int  Degrees of freedom (3 for monatomic, 5 for diatomic).
    """
    return 0.5 * f * n * R * T


# ===================================================================
# Heat transfer
# ===================================================================

def heat_conduction(k: float, A: float, dT: float, dx: float) -> float:
    """
    Fourier's law of heat conduction: Q/t = -k A (dT/dx).

    Parameters
    ----------
    k : float   Thermal conductivity (W/(m K)).
    A : float   Cross-sectional area (m^2).
    dT : float  Temperature difference (K).
    dx : float  Thickness (m).

    Returns
    -------
    float  Heat flow rate (W).
    """
    return k * A * dT / dx


def heat_convection(h: float, A: float, dT: float) -> float:
    """
    Newton's law of cooling: Q/t = h A dT.

    Parameters
    ----------
    h : float   Convective heat transfer coefficient (W/(m^2 K)).
    A : float   Surface area (m^2).
    dT : float  Temperature difference (K).

    Returns
    -------
    float  Heat flow rate (W).
    """
    return h * A * dT


def heat_radiation(epsilon: float, A: float, T: float,
                   sigma: float = 5.670374419e-8) -> float:
    """
    Stefan-Boltzmann radiation: P = epsilon sigma A T^4.

    Parameters
    ----------
    epsilon : float  Emissivity (0-1).
    A : float        Surface area (m^2).
    T : float        Temperature (K).
    sigma : float    Stefan-Boltzmann constant.

    Returns
    -------
    float  Radiated power (W).
    """
    return epsilon * sigma * A * T ** 4


def heat_radiation_net(epsilon: float, A: float, T_hot: float, T_cold: float,
                       sigma: float = 5.670374419e-8) -> float:
    """Net radiative heat transfer between two surfaces."""
    return epsilon * sigma * A * (T_hot ** 4 - T_cold ** 4)


# ===================================================================
# 1-D heat equation solver
# ===================================================================

def heat_equation_1d(L: float, T_left: float, T_right: float,
                     T_init: float, alpha: float,
                     n_x: int = 100, t_max: float = 1.0,
                     dt: float = 0.001) -> Dict[str, np.ndarray]:
    """
    Solve the 1-D heat equation using explicit finite differences.

    dT/dt = alpha * d^2T/dx^2

    Parameters
    ----------
    L : float        Rod length (m).
    T_left : float   Left boundary temperature (K).
    T_right : float  Right boundary temperature (K).
    T_init : float   Initial temperature (K).
    alpha : float    Thermal diffusivity (m^2/s).
    n_x : int        Number of spatial points.
    t_max : float    Simulation time (s).
    dt : float       Time step (s).

    Returns
    -------
    dict with ``'x'``, ``'t'``, ``'T'`` (n_t, n_x).
    """
    dx = L / (n_x - 1)
    n_t = int(t_max / dt)
    r = alpha * dt / dx ** 2

    # Stability check
    if r > 0.5:
        dt = 0.4 * dx ** 2 / alpha
        n_t = int(t_max / dt)
        r = alpha * dt / dx ** 2

    x = np.linspace(0, L, n_x)
    T = np.full(n_x, T_init, dtype=np.float64)
    T[0] = T_left
    T[-1] = T_right

    T_history = np.zeros((n_t + 1, n_x))
    t_history = np.zeros(n_t + 1)
    T_history[0] = T.copy()

    for step in range(n_t):
        T_new = T.copy()
        for i in range(1, n_x - 1):
            T_new[i] = T[i] + r * (T[i + 1] - 2 * T[i] + T[i - 1])
        T_new[0] = T_left
        T_new[-1] = T_right
        T = T_new
        T_history[step + 1] = T.copy()
        t_history[step + 1] = (step + 1) * dt

    return {'x': x, 't': t_history, 'T': T_history}


# ===================================================================
# Entropy
# ===================================================================

def entropy_ideal_gas(n: float, Cv: float, T: float, V: float,
                      T_ref: float = 273.15, V_ref: float = 0.0224,
                      R: float = 8.314462618) -> float:
    """
    Entropy of an ideal gas relative to a reference state.

    S = n Cv ln(T/T_ref) + n R ln(V/V_ref)
    """
    return n * Cv * np.log(T / T_ref) + n * R * np.log(V / V_ref)


def entropy_change_isothermal(n: float, V_final: float, V_initial: float,
                              R: float = 8.314462618) -> float:
    """Entropy change for isothermal expansion/compression."""
    return n * R * np.log(V_final / V_initial)


def entropy_change_isobaric(n: float, Cp: float, T_final: float,
                            T_initial: float) -> float:
    """Entropy change at constant pressure."""
    return n * Cp * np.log(T_final / T_initial)


# ===================================================================
# Carnot cycle
# ===================================================================

def carnot_efficiency(T_hot: float, T_cold: float) -> float:
    """
    Carnot efficiency: eta = 1 - T_cold / T_hot.

    Parameters
    ----------
    T_hot : float   Hot reservoir temperature (K).
    T_cold : float  Cold reservoir temperature (K).

    Returns
    -------
    float  Efficiency (0-1).
    """
    if T_hot <= 0:
        return 0.0
    return 1.0 - T_cold / T_hot


def carnot_cycle(T_hot: float, T_cold: float, n: float = 1.0,
                 V1: float = 1.0, V2: float = 2.0,
                 R: float = 8.314462618) -> Dict[str, float]:
    """
    Analyze a Carnot cycle.

    Parameters
    ----------
    T_hot, T_cold : float  Reservoir temperatures (K).
    n : float              Moles of gas.
    V1 : float             Volume at state 1 (m^3).
    V2 : float             Volume at state 2 (m^3).

    Returns
    -------
    dict with ``'efficiency'``, ``'W_net'``, ``'Q_hot'``, ``'Q_cold'``,
    ``'V1'``, ``'V2'``, ``'V3'``, ``'V4'``.
    """
    eta = carnot_efficiency(T_hot, T_cold)

    # Isothermal expansion at T_hot: 1 -> 2
    Q_hot = n * R * T_hot * np.log(V2 / V1)

    # Adiabatic expansion: 2 -> 3
    # T_hot * V2^(gamma-1) = T_cold * V3^(gamma-1)
    # For monatomic ideal gas, gamma = 5/3
    gamma = 5.0 / 3.0
    V3 = V2 * (T_hot / T_cold) ** (1 / (gamma - 1))

    # Isothermal compression at T_cold: 3 -> 4
    V4 = V1 * (T_hot / T_cold) ** (1 / (gamma - 1))
    Q_cold = n * R * T_cold * np.log(V4 / V3)  # negative (heat released)

    W_net = Q_hot + Q_cold  # Q_cold is negative

    return {
        'efficiency': float(eta),
        'W_net': float(W_net),
        'Q_hot': float(Q_hot),
        'Q_cold': float(abs(Q_cold)),
        'V1': float(V1),
        'V2': float(V2),
        'V3': float(V3),
        'V4': float(V4),
    }


# ===================================================================
# Maxwell-Boltzmann distribution
# ===================================================================

def maxwell_boltzmann_speed(v: np.ndarray, T: float, m: float,
                            k_B: float = 1.380649e-23) -> np.ndarray:
    """
    Maxwell-Boltzmann speed distribution f(v).

    Parameters
    ----------
    v : np.ndarray  Speed values (m/s).
    T : float       Temperature (K).
    m : float       Particle mass (kg).

    Returns
    -------
    np.ndarray  Probability density.
    """
    coeff = 4 * np.pi * (m / (2 * np.pi * k_B * T)) ** 1.5
    return coeff * v ** 2 * np.exp(-m * v ** 2 / (2 * k_B * T))


def maxwell_boltzmann_most_probable(T: float, m: float,
                                    k_B: float = 1.380649e-23) -> float:
    """Most probable speed."""
    return float(np.sqrt(2 * k_B * T / m))


def maxwell_boltzmann_mean(T: float, m: float,
                           k_B: float = 1.380649e-23) -> float:
    """Mean speed."""
    return float(np.sqrt(8 * k_B * T / (np.pi * m)))


def maxwell_boltzmann_rms(T: float, m: float,
                          k_B: float = 1.380649e-23) -> float:
    """Root-mean-square speed."""
    return float(np.sqrt(3 * k_B * T / m))
