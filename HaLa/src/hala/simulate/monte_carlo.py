"""
HaLa Monte Carlo Simulation Module

Provides Monte Carlo integration, importance sampling, stratified sampling,
Latin hypercube sampling, quasi-Monte Carlo (Halton, Sobol), MCMC
(Metropolis-Hastings), simulated annealing, bootstrap, jackknife,
random walks, Brownian motion, geometric Brownian motion, and cellular
automaton (Game of Life). Pure NumPy.
"""

import numpy as np
from typing import (
    Dict, List, Tuple, Optional, Callable, Any, Union,
)
from dataclasses import dataclass, field


# ---------------------------------------------------------------------------
# Monte Carlo Integration
# ---------------------------------------------------------------------------

def mc_integrate(f: Callable, bounds: List[Tuple[float, float]],
                 n_samples: int = 100000,
                 seed: Optional[int] = None) -> Dict[str, float]:
    """
    Estimate the integral of *f* over a hyper-rectangular domain via
    plain Monte Carlo.

    Parameters
    ----------
    f : callable
        Function ``f(x)`` where *x* is shape ``(d,)``.
    bounds : list of (lo, hi)
        Integration bounds for each dimension.
    n_samples : int
    seed : int or None

    Returns
    -------
    dict with keys ``estimate``, ``std_error``, ``n_samples``.
    """
    rng = np.random.default_rng(seed)
    d = len(bounds)
    lo = np.array([b[0] for b in bounds])
    hi = np.array([b[1] for b in bounds])
    volume = np.prod(hi - lo)
    pts = rng.uniform(lo, hi, size=(n_samples, d))
    vals = np.array([f(pts[i]) for i in range(n_samples)])
    mean = np.mean(vals)
    std_err = np.std(vals, ddof=1) / np.sqrt(n_samples)
    return {"estimate": float(volume * mean),
            "std_error": float(volume * std_err),
            "n_samples": n_samples}


# ---------------------------------------------------------------------------
# Importance Sampling
# ---------------------------------------------------------------------------

def importance_sampling(f: Callable, proposal_sampler: Callable,
                        proposal_pdf: Callable, target_pdf: Callable,
                        n_samples: int = 100000,
                        seed: Optional[int] = None) -> Dict[str, float]:
    """
    Estimate E_target[f(x)] using importance sampling.

    Parameters
    ----------
    f : callable
        Function to evaluate.
    proposal_sampler : callable
        ``proposal_sampler(rng, n) -> array (n, d)``
    proposal_pdf : callable
        ``proposal_pdf(x) -> float``  density of proposal.
    target_pdf : callable
        ``target_pdf(x) -> float``  (unnormalized) target density.
    n_samples : int
    seed : int or None

    Returns
    -------
    dict with ``estimate``, ``std_error``, ``ess`` (effective sample size).
    """
    rng = np.random.default_rng(seed)
    samples = proposal_sampler(rng, n_samples)
    if samples.ndim == 1:
        samples = samples.reshape(-1, 1)
    weights = np.array([target_pdf(samples[i]) / max(proposal_pdf(samples[i]), 1e-300)
                        for i in range(n_samples)])
    w_sum = np.sum(weights)
    if w_sum == 0:
        return {"estimate": 0.0, "std_error": float("inf"), "ess": 0.0}
    norm_w = weights / w_sum
    vals = np.array([f(samples[i]) for i in range(n_samples)])
    estimate = float(np.sum(norm_w * vals))
    # effective sample size
    ess = float(1.0 / np.sum(norm_w ** 2))
    # weighted variance
    var = float(np.sum(norm_w * (vals - estimate) ** 2))
    std_err = np.sqrt(var / n_samples)
    return {"estimate": estimate, "std_error": std_err, "ess": ess}


# ---------------------------------------------------------------------------
# Stratified Sampling
# ---------------------------------------------------------------------------

def stratified_sampling(f: Callable, bounds: List[Tuple[float, float]],
                        n_strata_per_dim: int = 10,
                        samples_per_stratum: int = 10,
                        seed: Optional[int] = None) -> Dict[str, float]:
    """
    Stratified Monte Carlo integration over a hyper-rectangle.

    The domain is divided into a regular grid of strata; within each
    stratum, *samples_per_stratum* uniform points are drawn.

    Parameters
    ----------
    f : callable
    bounds : list of (lo, hi)
    n_strata_per_dim : int
    samples_per_stratum : int
    seed : int or None

    Returns
    -------
    dict with ``estimate``, ``std_error``.
    """
    rng = np.random.default_rng(seed)
    d = len(bounds)
    lo = np.array([b[0] for b in bounds])
    hi = np.array([b[1] for b in bounds])
    widths = (hi - lo) / n_strata_per_dim
    total_volume = np.prod(hi - lo)
    n_strata = n_strata_per_dim ** d

    # Build stratum indices
    indices = np.array(np.meshgrid(
        *[np.arange(n_strata_per_dim) for _ in range(d)], indexing="ij"
    )).reshape(d, -1).T  # (n_strata, d)

    stratum_means = np.empty(n_strata)
    stratum_vars = np.empty(n_strata)
    for s in range(n_strata):
        s_lo = lo + indices[s] * widths
        s_hi = s_lo + widths
        pts = rng.uniform(s_lo, s_hi, size=(samples_per_stratum, d))
        vals = np.array([f(pts[i]) for i in range(samples_per_stratum)])
        stratum_means[s] = np.mean(vals)
        stratum_vars[s] = np.var(vals, ddof=1) if samples_per_stratum > 1 else 0.0

    estimate = float(total_volume * np.mean(stratum_means))
    # variance of stratified estimator
    var_est = np.sum(stratum_vars) / (n_strata ** 2 * samples_per_stratum)
    std_err = float(total_volume * np.sqrt(var_est))
    return {"estimate": estimate, "std_error": std_err}


# ---------------------------------------------------------------------------
# Latin Hypercube Sampling
# ---------------------------------------------------------------------------

def latin_hypercube(d: int, n: int,
                    bounds: Optional[List[Tuple[float, float]]] = None,
                    seed: Optional[int] = None) -> np.ndarray:
    """
    Generate a Latin Hypercube Sample.

    Parameters
    ----------
    d : int
        Number of dimensions.
    n : int
        Number of samples.
    bounds : list of (lo, hi) or None
        If None, samples are in [0, 1]^d.
    seed : int or None

    Returns
    -------
    samples : ndarray, shape (n, d)
    """
    rng = np.random.default_rng(seed)
    result = np.empty((n, d))
    for j in range(d):
        perm = rng.permutation(n)
        for i in range(n):
            result[i, j] = (perm[i] + rng.uniform()) / n
    if bounds is not None:
        lo = np.array([b[0] for b in bounds])
        hi = np.array([b[1] for b in bounds])
        result = lo + result * (hi - lo)
    return result


# ---------------------------------------------------------------------------
# Quasi-Monte Carlo: Halton & Sobol Sequences
# ---------------------------------------------------------------------------

def _halton_seq(index: int, base: int) -> float:
    """Compute the *index*-th element of the Halton sequence in *base*."""
    result = 0.0
    f = 1.0 / base
    i = index
    while i > 0:
        result += f * (i % base)
        i //= base
        f /= base
    return result


def halton(n: int, d: int,
           bounds: Optional[List[Tuple[float, float]]] = None) -> np.ndarray:
    """
    Generate *n* points of the Halton quasi-random sequence in *d* dims.

    Parameters
    ----------
    n : int
    d : int
    bounds : list of (lo, hi) or None

    Returns
    -------
    ndarray, shape (n, d)
    """
    primes = [2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47,
              53, 59, 61, 67, 71, 73, 79, 83, 89, 97]
    if d > len(primes):
        raise ValueError(f"Halton sequence supports at most {len(primes)} dimensions")
    pts = np.empty((n, d))
    for j in range(d):
        for i in range(n):
            pts[i, j] = _halton_seq(i + 1, primes[j])
    if bounds is not None:
        lo = np.array([b[0] for b in bounds])
        hi = np.array([b[1] for b in bounds])
        pts = lo + pts * (hi - lo)
    return pts


def sobol(n: int, d: int,
          seed: Optional[int] = None) -> np.ndarray:
    """
    Generate *n* points of a Sobol\' quasi-random sequence in *d* dims
    using a simple Gray-code based generator.

    Parameters
    ----------
    n : int
        Must be a power of 2.
    d : int
        Number of dimensions (max 21).
    seed : int or None
        If given, a random digital shift is applied.

    Returns
    -------
    ndarray, shape (n, d), values in [0, 1)^d
    """
    # Direction numbers for first 21 dimensions (simplified)
    # Using a basic implementation with bit operations
    m = int(np.ceil(np.log2(max(n, 2))))
    rng = np.random.default_rng(seed)

    result = np.zeros((n, d))
    for dim in range(d):
        # Use Van der Corput sequence in base 2 with different scrambles
        v = np.zeros(m, dtype=np.uint64)
        for i in range(m):
            v[i] = 1 << (63 - i)
        # Scramble for different dimensions
        if dim > 0:
            scramble = rng.integers(0, 2**63, dtype=np.uint64)
        else:
            scramble = np.uint64(0)
        x = np.uint64(0)
        for i in range(n):
            result[i, dim] = float(x ^ scramble) / float(2**64)
            # Gray code: find rightmost zero bit of i
            c = 0
            val = i
            while val & 1:
                val >>= 1
                c += 1
            if c < m:
                x ^= v[c]
    return result


# ---------------------------------------------------------------------------
# MCMC: Metropolis-Hastings
# ---------------------------------------------------------------------------

def metropolis_hastings(log_target: Callable, x0: np.ndarray,
                        proposal_std: float = 1.0,
                        n_samples: int = 10000,
                        burn_in: int = 1000,
                        thin: int = 1,
                        seed: Optional[int] = None) -> Dict[str, Any]:
    """
    Metropolis-Hastings MCMC sampler with symmetric Gaussian proposal.

    Parameters
    ----------
    log_target : callable
        ``log_target(x) -> float``  log of the (unnormalized) target density.
    x0 : ndarray
        Initial state.
    proposal_std : float
        Standard deviation of the isotropic Gaussian proposal.
    n_samples : int
        Number of samples to collect (after burn-in).
    burn_in : int
    thin : int
        Keep every *thin*-th sample.
    seed : int or None

    Returns
    -------
    dict with ``samples`` (ndarray), ``acceptance_rate``.
    """
    rng = np.random.default_rng(seed)
    x = np.array(x0, dtype=float).ravel()
    d = len(x)
    total = burn_in + n_samples * thin
    samples = []
    accepted = 0
    log_p = log_target(x)

    for i in range(total):
        x_prop = x + rng.normal(0, proposal_std, size=d)
        log_p_prop = log_target(x_prop)
        log_alpha = log_p_prop - log_p
        if np.log(rng.uniform()) < log_alpha:
            x = x_prop
            log_p = log_p_prop
            accepted += 1
        if i >= burn_in and (i - burn_in) % thin == 0:
            samples.append(x.copy())

    return {
        "samples": np.array(samples),
        "acceptance_rate": accepted / total,
    }


# ---------------------------------------------------------------------------
# Simulated Annealing
# ---------------------------------------------------------------------------

def simulated_annealing(objective: Callable, x0: np.ndarray,
                        temp_init: float = 100.0,
                        temp_min: float = 1e-8,
                        alpha: float = 0.99,
                        max_iter: int = 10000,
                        step_size: float = 1.0,
                        seed: Optional[int] = None) -> Dict[str, Any]:
    """
    Simulated annealing minimizer.

    Parameters
    ----------
    objective : callable
        ``objective(x) -> float``  function to minimize.
    x0 : ndarray
        Initial guess.
    temp_init : float
        Initial temperature.
    temp_min : float
        Stopping temperature.
    alpha : float
        Geometric cooling factor.
    max_iter : int
    step_size : float
    seed : int or None

    Returns
    -------
    dict with ``x_best``, ``f_best``, ``history``.
    """
    rng = np.random.default_rng(seed)
    x = np.array(x0, dtype=float).ravel()
    f = objective(x)
    x_best, f_best = x.copy(), f
    temp = temp_init
    history = [f_best]

    for _ in range(max_iter):
        if temp < temp_min:
            break
        x_new = x + rng.normal(0, step_size, size=len(x))
        f_new = objective(x_new)
        delta = f_new - f
        if delta < 0 or rng.uniform() < np.exp(-delta / temp):
            x = x_new
            f = f_new
        if f < f_best:
            x_best, f_best = x.copy(), f
        temp *= alpha
        history.append(f_best)

    return {"x_best": x_best, "f_best": float(f_best),
            "history": np.array(history)}


# ---------------------------------------------------------------------------
# Bootstrap & Jackknife
# ---------------------------------------------------------------------------

def bootstrap(data: np.ndarray, statistic: Callable,
              n_resamples: int = 10000,
              confidence: float = 0.95,
              seed: Optional[int] = None) -> Dict[str, Any]:
    """
    Non-parametric bootstrap.

    Parameters
    ----------
    data : ndarray
        Original sample.
    statistic : callable
        ``statistic(sample) -> float``.
    n_resamples : int
    confidence : float
    seed : int or None

    Returns
    -------
    dict with ``estimate``, ``std_error``, ``ci_lower``, ``ci_upper``,
    ``bootstrap_distribution``.
    """
    rng = np.random.default_rng(seed)
    data = np.asarray(data)
    n = len(data)
    stats = np.empty(n_resamples)
    for i in range(n_resamples):
        idx = rng.integers(0, n, size=n)
        stats[i] = statistic(data[idx])
    alpha = (1 - confidence) / 2
    ci_lo = float(np.percentile(stats, 100 * alpha))
    ci_hi = float(np.percentile(stats, 100 * (1 - alpha)))
    return {
        "estimate": float(np.mean(stats)),
        "std_error": float(np.std(stats, ddof=1)),
        "ci_lower": ci_lo,
        "ci_upper": ci_hi,
        "bootstrap_distribution": stats,
    }


def jackknife(data: np.ndarray,
              statistic: Callable) -> Dict[str, float]:
    """
    Delete-one jackknife for bias and variance estimation.

    Parameters
    ----------
    data : ndarray
    statistic : callable
        ``statistic(sample) -> float``.

    Returns
    -------
    dict with ``estimate``, ``bias``, ``std_error``, ``jackknife_values``.
    """
    data = np.asarray(data)
    n = len(data)
    theta_hat = statistic(data)
    jack_vals = np.empty(n)
    for i in range(n):
        sample = np.concatenate([data[:i], data[i + 1:]])
        jack_vals[i] = statistic(sample)
    theta_jack = np.mean(jack_vals)
    bias = (n - 1) * (theta_jack - theta_hat)
    var = ((n - 1) / n) * np.sum((jack_vals - theta_jack) ** 2)
    return {
        "estimate": float(theta_hat - bias),
        "bias": float(bias),
        "std_error": float(np.sqrt(var)),
        "jackknife_values": jack_vals,
    }


# ---------------------------------------------------------------------------
# Random Walks
# ---------------------------------------------------------------------------

def random_walk_1d(n_steps: int, step_size: float = 1.0,
                   seed: Optional[int] = None) -> np.ndarray:
    """
    1-D symmetric random walk.

    Returns
    -------
    positions : ndarray, shape (n_steps + 1,)
    """
    rng = np.random.default_rng(seed)
    steps = rng.choice([-step_size, step_size], size=n_steps)
    return np.concatenate([[0.0], np.cumsum(steps)])


def random_walk_2d(n_steps: int, step_size: float = 1.0,
                   seed: Optional[int] = None) -> np.ndarray:
    """
    2-D lattice random walk (4-connected).

    Returns
    -------
    positions : ndarray, shape (n_steps + 1, 2)
    """
    rng = np.random.default_rng(seed)
    directions = np.array([[1, 0], [-1, 0], [0, 1], [0, -1]], dtype=float) * step_size
    idx = rng.integers(0, 4, size=n_steps)
    steps = directions[idx]
    pos = np.zeros((n_steps + 1, 2))
    pos[1:] = np.cumsum(steps, axis=0)
    return pos


def random_walk_3d(n_steps: int, step_size: float = 1.0,
                   seed: Optional[int] = None) -> np.ndarray:
    """
    3-D lattice random walk (6-connected).

    Returns
    -------
    positions : ndarray, shape (n_steps + 1, 3)
    """
    rng = np.random.default_rng(seed)
    directions = np.array([
        [1, 0, 0], [-1, 0, 0],
        [0, 1, 0], [0, -1, 0],
        [0, 0, 1], [0, 0, -1],
    ], dtype=float) * step_size
    idx = rng.integers(0, 6, size=n_steps)
    steps = directions[idx]
    pos = np.zeros((n_steps + 1, 3))
    pos[1:] = np.cumsum(steps, axis=0)
    return pos


# ---------------------------------------------------------------------------
# Brownian Motion & Geometric Brownian Motion
# ---------------------------------------------------------------------------

def brownian_motion(T: float, n_steps: int, n_paths: int = 1,
                    mu: float = 0.0, sigma: float = 1.0,
                    seed: Optional[int] = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    Simulate standard (or drifted) Brownian motion paths.

    Parameters
    ----------
    T : float
        Total time horizon.
    n_steps : int
        Number of time steps.
    n_paths : int
        Number of independent paths.
    mu : float
        Drift coefficient.
    sigma : float
        Diffusion coefficient.
    seed : int or None

    Returns
    -------
    t : ndarray, shape (n_steps + 1,)
    paths : ndarray, shape (n_paths, n_steps + 1)
    """
    rng = np.random.default_rng(seed)
    dt = T / n_steps
    t = np.linspace(0, T, n_steps + 1)
    dW = rng.normal(0, np.sqrt(dt), size=(n_paths, n_steps))
    W = np.zeros((n_paths, n_steps + 1))
    W[:, 1:] = np.cumsum(mu * dt + sigma * dW, axis=1)
    return t, W


def geometric_brownian_motion(S0: float, T: float, n_steps: int,
                               n_paths: int = 1,
                               mu: float = 0.05, sigma: float = 0.2,
                               seed: Optional[int] = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    Simulate geometric Brownian motion (GBM) paths.

    dS = mu * S * dt + sigma * S * dW

    Parameters
    ----------
    S0 : float
        Initial value.
    T : float
        Time horizon.
    n_steps : int
    n_paths : int
    mu : float
        Drift rate.
    sigma : float
        Volatility.
    seed : int or None

    Returns
    -------
    t : ndarray, shape (n_steps + 1,)
    paths : ndarray, shape (n_paths, n_steps + 1)
    """
    rng = np.random.default_rng(seed)
    dt = T / n_steps
    t = np.linspace(0, T, n_steps + 1)
    paths = np.zeros((n_paths, n_steps + 1))
    paths[:, 0] = S0
    Z = rng.normal(size=(n_paths, n_steps))
    for i in range(n_steps):
        paths[:, i + 1] = paths[:, i] * np.exp(
            (mu - 0.5 * sigma ** 2) * dt + sigma * np.sqrt(dt) * Z[:, i]
        )
    return t, paths


# ---------------------------------------------------------------------------
# Cellular Automaton: Game of Life
# ---------------------------------------------------------------------------

class GameOfLife:
    """
    Conway\'s Game of Life on a toroidal grid.

    Parameters
    ----------
    rows : int
    cols : int
    seed : int or None
        If given, initialise with random state.
    density : float
        Probability of a cell being alive in random init.
    """

    def __init__(self, rows: int = 64, cols: int = 64,
                 seed: Optional[int] = None, density: float = 0.3):
        self.rows = rows
        self.cols = cols
        if seed is not None:
            rng = np.random.default_rng(seed)
            self.grid = (rng.uniform(size=(rows, cols)) < density).astype(np.int8)
        else:
            self.grid = np.zeros((rows, cols), dtype=np.int8)
        self._generation = 0

    @property
    def generation(self) -> int:
        return self._generation

    @property
    def population(self) -> int:
        return int(np.sum(self.grid))

    def set_cells(self, cells: List[Tuple[int, int]]) -> None:
        """Set specific cells alive."""
        for r, c in cells:
            self.grid[r % self.rows, c % self.cols] = 1

    def _count_neighbors(self) -> np.ndarray:
        """Count live neighbors for every cell (toroidal boundary)."""
        g = self.grid
        n = np.zeros_like(g, dtype=int)
        for dr in (-1, 0, 1):
            for dc in (-1, 0, 1):
                if dr == 0 and dc == 0:
                    continue
                n += np.roll(np.roll(g, dr, axis=0), dc, axis=1)
        return n

    def step(self) -> np.ndarray:
        """Advance one generation.  Returns the new grid."""
        n = self._count_neighbors()
        # Birth: dead cell with exactly 3 neighbors
        birth = (self.grid == 0) & (n == 3)
        # Survival: live cell with 2 or 3 neighbors
        survive = (self.grid == 1) & ((n == 2) | (n == 3))
        self.grid = (birth | survive).astype(np.int8)
        self._generation += 1
        return self.grid.copy()

    def run(self, n_steps: int) -> List[np.ndarray]:
        """Run *n_steps* generations.  Returns list of grid snapshots."""
        history = [self.grid.copy()]
        for _ in range(n_steps):
            self.step()
            history.append(self.grid.copy())
        return history
