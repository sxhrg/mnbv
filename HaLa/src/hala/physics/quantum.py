"""
HaLa Physics - Quantum Mechanics

Provides particle in a box, quantum harmonic oscillator, hydrogen atom energy
levels, and a 1-D time-independent Schrodinger equation solver.
All from scratch using only numpy.
"""

from typing import Dict, Tuple, Optional
import numpy as np


# ===================================================================
# Particle in a box (infinite square well)
# ===================================================================

def particle_in_box_energy(n: int, L: float, m: float,
                           hbar: float = 1.0545718176461565e-34) -> float:
    """
    Energy of the n-th level of a 1-D infinite square well.

    E_n = n^2 pi^2 hbar^2 / (2 m L^2)

    Parameters
    ----------
    n : int    Quantum number (1, 2, 3, ...).
    L : float  Box width (m).
    m : float  Particle mass (kg).

    Returns
    -------
    float  Energy (J).
    """
    return (n ** 2 * np.pi ** 2 * hbar ** 2) / (2 * m * L ** 2)


def particle_in_box_wavefunction(n: int, L: float,
                                 x: np.ndarray) -> np.ndarray:
    """
    Normalized wavefunction of the n-th state.

    psi_n(x) = sqrt(2/L) sin(n pi x / L)   for 0 <= x <= L

    Parameters
    ----------
    n : int
    L : float
    x : np.ndarray  Position array.

    Returns
    -------
    np.ndarray  Wavefunction values.
    """
    psi = np.sqrt(2.0 / L) * np.sin(n * np.pi * x / L)
    psi[x < 0] = 0.0
    psi[x > L] = 0.0
    return psi


def particle_in_box_probability(n: int, L: float,
                                x: np.ndarray) -> np.ndarray:
    """Probability density |psi_n(x)|^2."""
    psi = particle_in_box_wavefunction(n, L, x)
    return psi ** 2


# ===================================================================
# Quantum harmonic oscillator
# ===================================================================

def harmonic_oscillator_energy(n: int, omega: float,
                               hbar: float = 1.0545718176461565e-34) -> float:
    """
    Energy of the n-th level of a quantum harmonic oscillator.

    E_n = (n + 1/2) hbar omega

    Parameters
    ----------
    n : int    Quantum number (0, 1, 2, ...).
    omega : float  Angular frequency (rad/s).

    Returns
    -------
    float  Energy (J).
    """
    return (n + 0.5) * hbar * omega


def harmonic_oscillator_wavefunction(n: int, m: float, omega: float,
                                     x: np.ndarray,
                                     hbar: float = 1.0545718176461565e-34) -> np.ndarray:
    """
    Normalized wavefunction of the n-th state of a QHO.

    Uses Hermite polynomials computed via recurrence.

    Parameters
    ----------
    n : int
    m : float   Particle mass (kg).
    omega : float  Angular frequency (rad/s).
    x : np.ndarray

    Returns
    -------
    np.ndarray
    """
    alpha = m * omega / hbar
    xi = np.sqrt(alpha) * x

    # Hermite polynomial via recurrence: H_0 = 1, H_1 = 2*xi
    H_prev = np.ones_like(xi)
    H_curr = 2 * xi

    if n == 0:
        H_n = H_prev
    elif n == 1:
        H_n = H_curr
    else:
        for k in range(2, n + 1):
            H_next = 2 * xi * H_curr - 2 * (k - 1) * H_prev
            H_prev = H_curr
            H_curr = H_next
        H_n = H_curr

    # Normalization
    norm = (alpha / np.pi) ** 0.25 / np.sqrt(2 ** n * _factorial(n))
    psi = norm * H_n * np.exp(-alpha * x ** 2 / 2)
    return psi


def _factorial(n: int) -> float:
    """Compute n! for small n."""
    if n <= 1:
        return 1.0
    result = 1.0
    for i in range(2, n + 1):
        result *= i
    return result


# ===================================================================
# Hydrogen atom energy levels
# ===================================================================

def hydrogen_energy(n: int, Z: int = 1,
                    m_e: float = 9.1093837015e-31,
                    e: float = 1.602176634e-19,
                    epsilon_0: float = 8.8541878128e-12,
                    hbar: float = 1.0545718176461565e-34) -> float:
    """
    Energy of the n-th level of a hydrogen-like atom.

    E_n = -Z^2 m_e e^4 / (2 hbar^2 (4 pi epsilon_0)^2 n^2)
        = -13.6 * Z^2 / n^2  eV

    Parameters
    ----------
    n : int   Principal quantum number (1, 2, 3, ...).
    Z : int   Atomic number.

    Returns
    -------
    float  Energy (J).
    """
    return -Z ** 2 * m_e * e ** 4 / (2 * hbar ** 2 * (4 * np.pi * epsilon_0) ** 2 * n ** 2)


def hydrogen_energy_eV(n: int, Z: int = 1) -> float:
    """Energy in electron-volts: E_n = -13.6 Z^2 / n^2 eV."""
    return -13.6 * Z ** 2 / n ** 2


def hydrogen_transition_wavelength(n_upper: int, n_lower: int,
                                   Z: int = 1) -> float:
    """
    Wavelength of a photon emitted in a transition n_upper -> n_lower.

    Returns wavelength in meters.
    """
    dE = abs(hydrogen_energy(n_upper, Z) - hydrogen_energy(n_lower, Z))
    if dE == 0:
        return float('inf')
    h = 6.62607015e-34
    c = 299792458.0
    return h * c / dE


def hydrogen_radial_wavefunction(n: int, l: int, r: np.ndarray,
                                 Z: int = 1,
                                 a0: float = 5.29177210903e-11) -> np.ndarray:
    """
    Simplified radial wavefunction R_{n,l}(r) for hydrogen.

    Only implements n=1,l=0 ; n=2,l=0 ; n=2,l=1 explicitly.

    Parameters
    ----------
    n : int  Principal quantum number.
    l : int  Orbital angular momentum quantum number.
    r : np.ndarray  Radial distance (m).
    Z : int  Atomic number.
    a0 : float  Bohr radius (m).

    Returns
    -------
    np.ndarray
    """
    rho = Z * r / a0

    if n == 1 and l == 0:
        norm = 2 * (Z / a0) ** 1.5
        return norm * np.exp(-rho)
    elif n == 2 and l == 0:
        norm = (1 / (2 * np.sqrt(2))) * (Z / a0) ** 1.5
        return norm * (2 - rho) * np.exp(-rho / 2)
    elif n == 2 and l == 1:
        norm = (1 / (2 * np.sqrt(6))) * (Z / a0) ** 1.5
        return norm * rho * np.exp(-rho / 2)
    else:
        # General case using associated Laguerre (simplified)
        # Fall back to a basic approximation
        norm = (Z / a0) ** 1.5 * np.sqrt(
            _factorial(n - l - 1) / (2 * n * _factorial(n + l) ** 3))
        return norm * (2 * rho / n) ** l * np.exp(-rho / n)


# ===================================================================
# 1-D Schrodinger equation solver (time-independent)
# ===================================================================

def schrodinger_1d(V: np.ndarray, x: np.ndarray, m: float,
                   n_states: int = 5,
                   hbar: float = 1.0545718176461565e-34) -> Dict[str, np.ndarray]:
    """
    Solve the 1-D time-independent Schrodinger equation numerically.

    -hbar^2/(2m) d^2 psi/dx^2 + V(x) psi = E psi

    Uses the finite-difference method to construct the Hamiltonian matrix
    and numpy's eigenvalue solver.

    Parameters
    ----------
    V : np.ndarray
        Potential energy at each grid point (J).
    x : np.ndarray
        Spatial grid (m), must be uniformly spaced.
    m : float
        Particle mass (kg).
    n_states : int
        Number of lowest energy states to return.

    Returns
    -------
    dict with ``'energies'`` (n_states,), ``'wavefunctions'`` (n_states, N),
    ``'x'`` (N,).
    """
    N = len(x)
    dx = x[1] - x[0]

    # Kinetic energy operator (tridiagonal)
    coeff = -hbar ** 2 / (2 * m * dx ** 2)
    diag = -2 * coeff * np.ones(N) + V
    off_diag = coeff * np.ones(N - 1)

    # Build Hamiltonian as a dense matrix
    H = np.diag(diag) + np.diag(off_diag, 1) + np.diag(off_diag, -1)

    # Infinite wall boundary conditions (psi = 0 at boundaries)
    # Already enforced by the finite grid

    # Solve eigenvalue problem
    eigenvalues, eigenvectors = np.linalg.eigh(H)

    # Select lowest n_states
    n_states = min(n_states, N)
    energies = eigenvalues[:n_states]
    wavefunctions = eigenvectors[:, :n_states].T  # shape (n_states, N)

    # Normalize each wavefunction
    for i in range(n_states):
        norm = np.sqrt(np.trapz(wavefunctions[i] ** 2, x))
        if norm > 0:
            wavefunctions[i] /= norm

    return {
        'energies': energies,
        'wavefunctions': wavefunctions,
        'x': x,
    }


# ===================================================================
# Time-dependent Schrodinger equation (1-D, split-step Fourier)
# ===================================================================

def schrodinger_1d_time(psi0: np.ndarray, V: np.ndarray,
                        x: np.ndarray, m: float,
                        t_max: float, dt: float = 1e-3,
                        hbar: float = 1.0545718176461565e-34,
                        n_snapshots: int = 100) -> Dict[str, np.ndarray]:
    """
    Solve the 1-D time-dependent Schrodinger equation using the
    split-step Fourier method.

    Parameters
    ----------
    psi0 : np.ndarray
        Initial wavefunction.
    V : np.ndarray
        Potential energy.
    x : np.ndarray
        Spatial grid.
    m : float
        Particle mass.
    t_max : float
    dt : float
    n_snapshots : int
        Number of time snapshots to save.

    Returns
    -------
    dict with ``'t'``, ``'psi'`` (n_snapshots, N), ``'x'``.
    """
    N = len(x)
    dx = x[1] - x[0]
    n_steps = int(t_max / dt)
    save_every = max(1, n_steps // n_snapshots)

    # Momentum grid
    dk = 2 * np.pi / (N * dx)
    k = np.fft.fftfreq(N, d=dx) * 2 * np.pi

    # Operators
    V_half = np.exp(-1j * V * dt / (2 * hbar))
    T_full = np.exp(-1j * hbar * k ** 2 * dt / (2 * m))

    psi = psi0.astype(np.complex128).copy()
    snapshots = []
    times = []

    for step in range(n_steps):
        # Split-step
        psi = V_half * psi
        psi_k = np.fft.fft(psi)
        psi_k = T_full * psi_k
        psi = np.fft.ifft(psi_k)
        psi = V_half * psi

        if step % save_every == 0:
            snapshots.append(psi.copy())
            times.append(step * dt)

    return {
        't': np.array(times),
        'psi': np.array(snapshots),
        'x': x,
    }


# ===================================================================
# Tunneling probability (rectangular barrier)
# ===================================================================

def tunneling_probability(E: float, V0: float, a: float, m: float,
                          hbar: float = 1.0545718176461565e-34) -> float:
    """
    Transmission coefficient for a rectangular potential barrier.

    Parameters
    ----------
    E : float   Particle energy (J).
    V0 : float  Barrier height (J).
    a : float   Barrier width (m).
    m : float   Particle mass (kg).

    Returns
    -------
    float  Transmission probability T in [0, 1].
    """
    if E >= V0:
        # Above barrier
        k2 = np.sqrt(2 * m * (E - V0)) / hbar
        k1 = np.sqrt(2 * m * E) / hbar
        if k1 == 0:
            return 1.0
        sin_term = np.sin(k2 * a)
        denom = 1 + (V0 ** 2 * sin_term ** 2) / (4 * E * (E - V0) + 1e-30)
        return float(1.0 / denom)
    else:
        # Below barrier (tunneling)
        kappa = np.sqrt(2 * m * (V0 - E)) / hbar
        sinh_term = np.sinh(kappa * a)
        denom = 1 + (V0 ** 2 * sinh_term ** 2) / (4 * E * (V0 - E) + 1e-30)
        return float(1.0 / denom)
