"""
HaLa Physics - Electromagnetism

Provides Coulomb's law, electric/magnetic field calculations, Lorentz force,
charged particle trajectory, and a 1-D FDTD Maxwell solver.
All from scratch using only numpy.
"""

from typing import Dict, Tuple, Optional, List
import numpy as np


# ===================================================================
# Coulomb's law
# ===================================================================

def coulomb_force(q1: float, q2: float, r: float,
                  k_e: float = 8.9875517873681764e9) -> float:
    """
    Coulomb force magnitude between two point charges.

    Parameters
    ----------
    q1, q2 : float
        Charges (C).
    r : float
        Separation distance (m).
    k_e : float
        Coulomb constant (N m^2 / C^2).

    Returns
    -------
    float
        Force magnitude (N). Positive = repulsive.
    """
    if r == 0:
        return float('inf')
    return k_e * q1 * q2 / r ** 2


def coulomb_force_vector(q1: float, q2: float,
                         r1: np.ndarray, r2: np.ndarray,
                         k_e: float = 8.9875517873681764e9) -> np.ndarray:
    """
    Coulomb force vector on charge q1 due to charge q2.

    Parameters
    ----------
    q1, q2 : float
    r1, r2 : np.ndarray
        Position vectors (any dimension).

    Returns
    -------
    np.ndarray
        Force vector on q1.
    """
    r_vec = r1 - r2
    dist = np.linalg.norm(r_vec)
    if dist < 1e-30:
        return np.zeros_like(r_vec)
    return k_e * q1 * q2 * r_vec / dist ** 3


# ===================================================================
# Electric field
# ===================================================================

def electric_field_point_charge(q: float, source: np.ndarray,
                                point: np.ndarray,
                                k_e: float = 8.9875517873681764e9) -> np.ndarray:
    """
    Electric field at *point* due to a point charge *q* at *source*.

    Returns
    -------
    np.ndarray
        E-field vector (V/m).
    """
    r_vec = point - source
    dist = np.linalg.norm(r_vec)
    if dist < 1e-30:
        return np.zeros_like(r_vec)
    return k_e * q * r_vec / dist ** 3


def electric_field_superposition(charges: np.ndarray, positions: np.ndarray,
                                 point: np.ndarray,
                                 k_e: float = 8.9875517873681764e9) -> np.ndarray:
    """
    Net electric field at *point* from multiple point charges.

    Parameters
    ----------
    charges : np.ndarray of shape (N,)
    positions : np.ndarray of shape (N, D)
    point : np.ndarray of shape (D,)

    Returns
    -------
    np.ndarray of shape (D,)
    """
    E = np.zeros_like(point, dtype=np.float64)
    for i in range(len(charges)):
        E += electric_field_point_charge(charges[i], positions[i], point, k_e)
    return E


def electric_potential(q: float, source: np.ndarray, point: np.ndarray,
                       k_e: float = 8.9875517873681764e9) -> float:
    """Electric potential at *point* due to point charge *q*."""
    dist = np.linalg.norm(point - source)
    if dist < 1e-30:
        return float('inf')
    return k_e * q / dist


# ===================================================================
# Magnetic field
# ===================================================================

def magnetic_field_wire(I: float, wire_pos: np.ndarray,
                        wire_dir: np.ndarray,
                        point: np.ndarray,
                        mu_0: float = 1.25663706212e-6) -> np.ndarray:
    """
    Magnetic field at *point* due to an infinite straight wire (Biot-Savart
    approximation for a long wire).

    Parameters
    ----------
    I : float
        Current (A).
    wire_pos : np.ndarray
        A point on the wire (3-D).
    wire_dir : np.ndarray
        Direction of current flow (3-D, will be normalized).
    point : np.ndarray
        Field point (3-D).

    Returns
    -------
    np.ndarray
        B-field vector (T).
    """
    wire_dir = wire_dir / np.linalg.norm(wire_dir)
    r = point - wire_pos
    # Component of r perpendicular to wire
    proj = np.dot(r, wire_dir) * wire_dir
    perp = r - proj
    dist = np.linalg.norm(perp)
    if dist < 1e-30:
        return np.zeros(3)
    # B = (mu_0 * I) / (2 * pi * d) in the direction wire_dir x perp_hat
    B_mag = mu_0 * I / (2 * np.pi * dist)
    perp_hat = perp / dist
    B_dir = np.cross(wire_dir, perp_hat)
    return B_mag * B_dir


def magnetic_field_loop(I: float, radius: float, point_on_axis: float,
                        mu_0: float = 1.25663706212e-6) -> float:
    """
    Axial magnetic field of a circular current loop.

    Parameters
    ----------
    I : float
        Current (A).
    radius : float
        Loop radius (m).
    point_on_axis : float
        Distance along the axis from the center (m).

    Returns
    -------
    float
        B-field magnitude on axis (T).
    """
    R = radius
    z = point_on_axis
    return mu_0 * I * R ** 2 / (2 * (R ** 2 + z ** 2) ** 1.5)


# ===================================================================
# Lorentz force
# ===================================================================

def lorentz_force(q: float, v: np.ndarray, E: np.ndarray,
                  B: np.ndarray) -> np.ndarray:
    """
    Lorentz force on a charged particle.

    F = q * (E + v x B)

    Parameters
    ----------
    q : float
        Charge (C).
    v : np.ndarray
        Velocity (m/s), shape (3,).
    E : np.ndarray
        Electric field (V/m), shape (3,).
    B : np.ndarray
        Magnetic field (T), shape (3,).

    Returns
    -------
    np.ndarray
        Force vector (N), shape (3,).
    """
    return q * (E + np.cross(v, B))


def charged_particle_trajectory(q: float, m: float,
                                r0: np.ndarray, v0: np.ndarray,
                                E_func, B_func,
                                t_max: float, dt: float = 1e-4) -> Dict[str, np.ndarray]:
    """
    Simulate a charged particle in E and B fields using the Boris pusher.

    Parameters
    ----------
    q : float
        Charge (C).
    m : float
        Mass (kg).
    r0 : np.ndarray
        Initial position (3-D).
    v0 : np.ndarray
        Initial velocity (3-D).
    E_func : callable
        ``E_func(r, t) -> np.ndarray(3,)``
    B_func : callable
        ``B_func(r, t) -> np.ndarray(3,)``
    t_max : float
    dt : float

    Returns
    -------
    dict with ``'t'``, ``'r'`` (N,3), ``'v'`` (N,3).
    """
    n_steps = int(t_max / dt)
    r_hist = np.zeros((n_steps + 1, 3))
    v_hist = np.zeros((n_steps + 1, 3))
    t_hist = np.zeros(n_steps + 1)

    r = r0.astype(np.float64).copy()
    v = v0.astype(np.float64).copy()
    r_hist[0] = r
    v_hist[0] = v

    for i in range(n_steps):
        t = i * dt
        E = np.asarray(E_func(r, t), dtype=np.float64)
        B = np.asarray(B_func(r, t), dtype=np.float64)

        # Boris algorithm
        qdt_2m = q * dt / (2 * m)
        v_minus = v + qdt_2m * E
        t_vec = qdt_2m * B
        s_vec = 2 * t_vec / (1 + np.dot(t_vec, t_vec))
        v_prime = v_minus + np.cross(v_minus, t_vec)
        v_plus = v_minus + np.cross(v_prime, s_vec)
        v = v_plus + qdt_2m * E

        r = r + v * dt

        r_hist[i + 1] = r
        v_hist[i + 1] = v
        t_hist[i + 1] = t + dt

    return {'t': t_hist, 'r': r_hist, 'v': v_hist}


# ===================================================================
# FDTD Maxwell solver (1-D)
# ===================================================================

def fdtd_1d(n_cells: int = 200, n_steps: int = 500,
            source_pos: int = 100, pulse_width: float = 20.0,
            epsilon_r: Optional[np.ndarray] = None,
            mu_r: Optional[np.ndarray] = None) -> Dict[str, np.ndarray]:
    """
    1-D Finite-Difference Time-Domain simulation of Maxwell's equations.

    Simulates a Gaussian pulse propagating through a 1-D medium.

    Parameters
    ----------
    n_cells : int
        Number of spatial cells.
    n_steps : int
        Number of time steps.
    source_pos : int
        Cell index for the source.
    pulse_width : float
        Width of the Gaussian pulse (in time steps).
    epsilon_r : np.ndarray or None
        Relative permittivity per cell. None = vacuum (all 1s).
    mu_r : np.ndarray or None
        Relative permeability per cell. None = vacuum (all 1s).

    Returns
    -------
    dict with ``'Ez'`` (n_steps, n_cells), ``'Hy'`` (n_steps, n_cells).
    """
    if epsilon_r is None:
        epsilon_r = np.ones(n_cells)
    if mu_r is None:
        mu_r = np.ones(n_cells)

    Ez = np.zeros(n_cells)
    Hy = np.zeros(n_cells)

    # Courant number = 1 for stability in vacuum
    # Update coefficients
    cE = 1.0 / epsilon_r  # dt / (eps * dx), normalized
    cH = 1.0 / mu_r

    Ez_history = np.zeros((n_steps, n_cells))
    Hy_history = np.zeros((n_steps, n_cells))

    for step in range(n_steps):
        # Update H field
        for k in range(n_cells - 1):
            Hy[k] = Hy[k] + cH[k] * (Ez[k + 1] - Ez[k])

        # Update E field
        for k in range(1, n_cells):
            Ez[k] = Ez[k] + cE[k] * (Hy[k] - Hy[k - 1])

        # Gaussian pulse source
        pulse = np.exp(-0.5 * ((step - 3 * pulse_width) / pulse_width) ** 2)
        Ez[source_pos] += pulse

        # Absorbing boundary conditions (simple first-order)
        Ez[0] = 0.0
        Ez[-1] = 0.0

        Ez_history[step] = Ez.copy()
        Hy_history[step] = Hy.copy()

    return {'Ez': Ez_history, 'Hy': Hy_history}
