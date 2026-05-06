"""
Robotics Sensors Module

Sensor models, noise simulation, sensor fusion (Kalman filter, EKF, UKF,
complementary filter, particle filter), IMU processing, LIDAR processing,
and localization algorithms.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, Dict, List, Callable


# ====================== Sensor Noise Models ======================

def add_gaussian_noise(signal: np.ndarray, std: float,
                       seed: Optional[int] = None) -> np.ndarray:
    """Add Gaussian noise to a signal."""
    rng = np.random.RandomState(seed)
    return signal + rng.randn(*signal.shape) * std


def add_bias(signal: np.ndarray, bias: float) -> np.ndarray:
    """Add constant bias to a signal."""
    return signal + bias


def add_drift(signal: np.ndarray, drift_rate: float, dt: float) -> np.ndarray:
    """Add linear drift to a signal over time."""
    n = signal.shape[0] if signal.ndim > 0 else 1
    drift = np.arange(n) * dt * drift_rate
    if signal.ndim > 1:
        drift = drift.reshape(-1, 1)
    return signal + drift


def quantize(signal: np.ndarray, resolution: float) -> np.ndarray:
    """Quantize signal to given resolution."""
    return np.round(signal / resolution) * resolution


def saturate(signal: np.ndarray, low: float, high: float) -> np.ndarray:
    """Saturate signal to [low, high] range."""
    return np.clip(signal, low, high)


class SensorModel:
    """Generic sensor model with noise, bias, drift, quantization, saturation."""

    def __init__(self, noise_std: float = 0.0, bias: float = 0.0,
                 drift_rate: float = 0.0, resolution: float = 0.0,
                 range_low: float = -np.inf, range_high: float = np.inf,
                 dt: float = 0.01, seed: Optional[int] = None):
        self.noise_std = noise_std
        self.bias = bias
        self.drift_rate = drift_rate
        self.resolution = resolution
        self.range_low = range_low
        self.range_high = range_high
        self.dt = dt
        self.rng = np.random.RandomState(seed)
        self._step = 0

    def measure(self, true_value: np.ndarray) -> np.ndarray:
        """Simulate a noisy measurement."""
        val = np.asarray(true_value, dtype=float).copy()
        val += self.bias
        val += self.drift_rate * self._step * self.dt
        val += self.rng.randn(*val.shape) * self.noise_std
        if self.resolution > 0:
            val = np.round(val / self.resolution) * self.resolution
        val = np.clip(val, self.range_low, self.range_high)
        self._step += 1
        return val

    def reset(self):
        self._step = 0


# ====================== IMU Model ======================

class IMUModel:
    """Inertial Measurement Unit model (accelerometer + gyroscope)."""

    def __init__(self, accel_noise: float = 0.01, gyro_noise: float = 0.001,
                 accel_bias: float = 0.0, gyro_bias: float = 0.0,
                 gyro_drift: float = 0.0001, dt: float = 0.01,
                 seed: Optional[int] = None):
        self.accel = SensorModel(noise_std=accel_noise, bias=accel_bias,
                                  dt=dt, seed=seed)
        rng_seed = seed + 1 if seed is not None else None
        self.gyro = SensorModel(noise_std=gyro_noise, bias=gyro_bias,
                                 drift_rate=gyro_drift, dt=dt, seed=rng_seed)
        self.dt = dt

    def measure(self, true_accel: np.ndarray,
                true_gyro: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """Return noisy (accel, gyro) measurements."""
        return self.accel.measure(true_accel), self.gyro.measure(true_gyro)

    def reset(self):
        self.accel.reset()
        self.gyro.reset()


# ====================== Encoder Model ======================

class EncoderModel:
    """Rotary encoder model with quantization and noise."""

    def __init__(self, counts_per_rev: int = 4096,
                 noise_counts: float = 0.5,
                 seed: Optional[int] = None):
        self.counts_per_rev = counts_per_rev
        self.resolution = 2.0 * np.pi / counts_per_rev
        self.sensor = SensorModel(noise_std=noise_counts * self.resolution,
                                   resolution=self.resolution, seed=seed)

    def measure(self, true_angle: float) -> float:
        """Return quantized noisy angle measurement."""
        return float(self.sensor.measure(np.array([true_angle]))[0])


# ====================== LIDAR Model ======================

class LIDARModel:
    """2D LIDAR range sensor model."""

    def __init__(self, n_beams: int = 360, max_range: float = 30.0,
                 min_range: float = 0.1, range_noise: float = 0.02,
                 angular_noise: float = 0.001,
                 seed: Optional[int] = None):
        self.n_beams = n_beams
        self.max_range = max_range
        self.min_range = min_range
        self.range_noise = range_noise
        self.angular_noise = angular_noise
        self.angles = np.linspace(0, 2 * np.pi, n_beams, endpoint=False)
        self.rng = np.random.RandomState(seed)

    def scan(self, robot_pos: np.ndarray, robot_angle: float,
             obstacles: List[Tuple[np.ndarray, float]]) -> np.ndarray:
        """
        Simulate a LIDAR scan.

        Parameters
        ----------
        robot_pos   : (2,) robot position
        robot_angle : robot heading
        obstacles   : list of (center, radius) circular obstacles

        Returns
        -------
        ranges : (n_beams,) range measurements
        """
        ranges = np.full(self.n_beams, self.max_range)
        for i, angle in enumerate(self.angles):
            beam_angle = robot_angle + angle + self.rng.randn() * self.angular_noise
            dx = np.cos(beam_angle)
            dy = np.sin(beam_angle)
            for center, radius in obstacles:
                oc = robot_pos - np.asarray(center)
                a = dx * dx + dy * dy
                b = 2.0 * (oc[0] * dx + oc[1] * dy)
                c = oc[0]**2 + oc[1]**2 - radius**2
                disc = b * b - 4 * a * c
                if disc >= 0:
                    sqrt_disc = np.sqrt(disc)
                    t1 = (-b - sqrt_disc) / (2 * a)
                    t2 = (-b + sqrt_disc) / (2 * a)
                    t = t1 if t1 > 0 else t2
                    if 0 < t < ranges[i]:
                        ranges[i] = t
            ranges[i] += self.rng.randn() * self.range_noise
        ranges = np.clip(ranges, self.min_range, self.max_range)
        return ranges

    def scan_to_points(self, ranges: np.ndarray,
                       robot_pos: np.ndarray,
                       robot_angle: float) -> np.ndarray:
        """Convert range scan to 2D point cloud in world frame."""
        angles = self.angles + robot_angle
        x = robot_pos[0] + ranges * np.cos(angles)
        y = robot_pos[1] + ranges * np.sin(angles)
        valid = ranges < self.max_range - 0.01
        return np.column_stack([x[valid], y[valid]])



# ====================== Kalman Filter ======================

class KalmanFilter:
    """
    Linear Kalman Filter for state estimation.

    State model:  x_{k+1} = F x_k + B u_k + w_k,  w ~ N(0, Q)
    Measurement:  z_k = H x_k + v_k,               v ~ N(0, R)
    """

    def __init__(self, n_states: int, n_measurements: int,
                 n_controls: int = 0):
        self.n = n_states
        self.m = n_measurements
        self.x = np.zeros(n_states)
        self.P = np.eye(n_states)
        self.F = np.eye(n_states)
        self.H = np.zeros((n_measurements, n_states))
        self.Q = np.eye(n_states) * 0.01
        self.R = np.eye(n_measurements) * 0.1
        self.B = np.zeros((n_states, max(n_controls, 1)))

    def predict(self, u=None):
        """Predict step."""
        if u is not None:
            self.x = self.F @ self.x + self.B @ u
        else:
            self.x = self.F @ self.x
        self.P = self.F @ self.P @ self.F.T + self.Q

    def update(self, z: np.ndarray):
        """Update step with measurement z."""
        y = z - self.H @ self.x
        S = self.H @ self.P @ self.H.T + self.R
        K = self.P @ self.H.T @ np.linalg.inv(S)
        self.x = self.x + K @ y
        I = np.eye(self.n)
        self.P = (I - K @ self.H) @ self.P

    def filter(self, measurements: np.ndarray,
               controls=None) -> np.ndarray:
        """Run filter on a sequence of measurements. Returns state estimates."""
        n_steps = len(measurements)
        states = np.zeros((n_steps, self.n))
        for k in range(n_steps):
            u = controls[k] if controls is not None else None
            self.predict(u)
            self.update(measurements[k])
            states[k] = self.x.copy()
        return states


# ====================== Extended Kalman Filter ======================

class ExtendedKalmanFilter:
    """
    Extended Kalman Filter for nonlinear systems.

    State model:  x_{k+1} = f(x_k, u_k) + w_k
    Measurement:  z_k = h(x_k) + v_k
    """

    def __init__(self, n_states: int, n_measurements: int,
                 f, h, F_jac, H_jac):
        self.n = n_states
        self.m = n_measurements
        self.f = f
        self.h = h
        self.F_jac = F_jac
        self.H_jac = H_jac
        self.x = np.zeros(n_states)
        self.P = np.eye(n_states)
        self.Q = np.eye(n_states) * 0.01
        self.R = np.eye(n_measurements) * 0.1

    def predict(self, u=None):
        F = self.F_jac(self.x, u)
        self.x = self.f(self.x, u)
        self.P = F @ self.P @ F.T + self.Q

    def update(self, z: np.ndarray):
        H = self.H_jac(self.x)
        y = z - self.h(self.x)
        S = H @ self.P @ H.T + self.R
        K = self.P @ H.T @ np.linalg.inv(S)
        self.x = self.x + K @ y
        I = np.eye(self.n)
        self.P = (I - K @ H) @ self.P


# ====================== Unscented Kalman Filter ======================

class UnscentedKalmanFilter:
    """
    Unscented Kalman Filter for nonlinear systems.
    Uses sigma points to propagate mean and covariance.
    """

    def __init__(self, n_states: int, n_measurements: int,
                 f, h, alpha: float = 1e-3, beta: float = 2.0,
                 kappa: float = 0.0):
        self.n = n_states
        self.m = n_measurements
        self.f = f
        self.h = h
        self.x = np.zeros(n_states)
        self.P = np.eye(n_states)
        self.Q = np.eye(n_states) * 0.01
        self.R = np.eye(n_measurements) * 0.1
        self.alpha = alpha
        self.beta = beta
        self.kappa = kappa

    def _sigma_points(self):
        n = self.n
        lam = self.alpha**2 * (n + self.kappa) - n
        sqrt_P = np.linalg.cholesky((n + lam) * self.P)
        sigmas = np.zeros((2 * n + 1, n))
        sigmas[0] = self.x
        for i in range(n):
            sigmas[i + 1] = self.x + sqrt_P[i]
            sigmas[n + i + 1] = self.x - sqrt_P[i]
        Wm = np.full(2 * n + 1, 1.0 / (2.0 * (n + lam)))
        Wc = np.full(2 * n + 1, 1.0 / (2.0 * (n + lam)))
        Wm[0] = lam / (n + lam)
        Wc[0] = lam / (n + lam) + (1.0 - self.alpha**2 + self.beta)
        return sigmas, Wm, Wc

    def predict(self, u=None):
        sigmas, Wm, Wc = self._sigma_points()
        n_sigma = len(sigmas)
        sigmas_pred = np.zeros_like(sigmas)
        for i in range(n_sigma):
            sigmas_pred[i] = self.f(sigmas[i], u)
        self.x = np.sum(Wm[:, None] * sigmas_pred, axis=0)
        self.P = self.Q.copy()
        for i in range(n_sigma):
            d = sigmas_pred[i] - self.x
            self.P += Wc[i] * np.outer(d, d)
        self._sigmas_pred = sigmas_pred
        self._Wm = Wm
        self._Wc = Wc

    def update(self, z: np.ndarray):
        sigmas_pred = self._sigmas_pred
        Wm = self._Wm
        Wc = self._Wc
        n_sigma = len(sigmas_pred)
        z_sigmas = np.zeros((n_sigma, self.m))
        for i in range(n_sigma):
            z_sigmas[i] = self.h(sigmas_pred[i])
        z_mean = np.sum(Wm[:, None] * z_sigmas, axis=0)
        Pzz = self.R.copy()
        Pxz = np.zeros((self.n, self.m))
        for i in range(n_sigma):
            dz = z_sigmas[i] - z_mean
            dx = sigmas_pred[i] - self.x
            Pzz += Wc[i] * np.outer(dz, dz)
            Pxz += Wc[i] * np.outer(dx, dz)
        K = Pxz @ np.linalg.inv(Pzz)
        self.x = self.x + K @ (z - z_mean)
        self.P = self.P - K @ Pzz @ K.T


# ====================== Complementary Filter ======================

class ComplementaryFilter:
    """
    Complementary filter for IMU orientation estimation.
    Fuses gyroscope (high-frequency) and accelerometer (low-frequency).
    """

    def __init__(self, alpha: float = 0.98, dt: float = 0.01):
        self.alpha = alpha
        self.dt = dt
        self.angle = np.zeros(3)

    def update(self, gyro: np.ndarray, accel: np.ndarray) -> np.ndarray:
        """
        Update orientation estimate.

        Parameters
        ----------
        gyro  : (3,) angular velocity [rad/s]
        accel : (3,) acceleration [m/s^2]

        Returns
        -------
        angle : (3,) estimated orientation [roll, pitch, yaw]
        """
        gyro_angle = self.angle + gyro * self.dt
        ax, ay, az = accel
        accel_roll = np.arctan2(ay, np.sqrt(ax**2 + az**2))
        accel_pitch = np.arctan2(-ax, np.sqrt(ay**2 + az**2))
        self.angle[0] = self.alpha * gyro_angle[0] + (1 - self.alpha) * accel_roll
        self.angle[1] = self.alpha * gyro_angle[1] + (1 - self.alpha) * accel_pitch
        self.angle[2] = gyro_angle[2]
        return self.angle.copy()


# ====================== Particle Filter ======================

class ParticleFilter:
    """Particle filter (Sequential Monte Carlo) for nonlinear state estimation."""

    def __init__(self, n_particles: int, n_states: int,
                 motion_model, measurement_model, seed=None):
        self.n_particles = n_particles
        self.n_states = n_states
        self.motion_model = motion_model
        self.measurement_model = measurement_model
        self.rng = np.random.RandomState(seed)
        self.particles = self.rng.randn(n_particles, n_states)
        self.weights = np.ones(n_particles) / n_particles

    def predict(self, u=None):
        """Propagate particles through motion model."""
        for i in range(self.n_particles):
            self.particles[i] = self.motion_model(self.particles[i], u, self.rng)

    def update(self, z: np.ndarray):
        """Update weights based on measurement likelihood."""
        for i in range(self.n_particles):
            self.weights[i] = self.measurement_model(self.particles[i], z)
        w_sum = np.sum(self.weights)
        if w_sum > 0:
            self.weights /= w_sum
        else:
            self.weights = np.ones(self.n_particles) / self.n_particles
        n_eff = 1.0 / np.sum(self.weights**2)
        if n_eff < self.n_particles / 2:
            self._resample()

    def _resample(self):
        """Systematic resampling."""
        n = self.n_particles
        positions = (np.arange(n) + self.rng.rand()) / n
        cumsum = np.cumsum(self.weights)
        indices = np.searchsorted(cumsum, positions)
        indices = np.clip(indices, 0, n - 1)
        self.particles = self.particles[indices].copy()
        self.weights = np.ones(n) / n

    def estimate(self) -> np.ndarray:
        """Weighted mean estimate."""
        return np.average(self.particles, weights=self.weights, axis=0)

    def covariance(self) -> np.ndarray:
        """Weighted covariance estimate."""
        mean = self.estimate()
        diff = self.particles - mean
        return np.sum(self.weights[:, None, None] *
                      (diff[:, :, None] * diff[:, None, :]), axis=0)


# ====================== Odometry ======================

class DifferentialDriveOdometry:
    """
    Odometry for differential drive robot.

    Integrates wheel encoder readings to estimate pose (x, y, theta).
    """

    def __init__(self, wheel_radius: float, wheel_base: float):
        self.wheel_radius = wheel_radius
        self.wheel_base = wheel_base
        self.x = 0.0
        self.y = 0.0
        self.theta = 0.0

    def update(self, left_ticks: float, right_ticks: float,
               ticks_per_rev: int = 4096) -> np.ndarray:
        """
        Update pose from encoder ticks.

        Returns
        -------
        pose : (3,) [x, y, theta]
        """
        dl = 2.0 * np.pi * self.wheel_radius * left_ticks / ticks_per_rev
        dr = 2.0 * np.pi * self.wheel_radius * right_ticks / ticks_per_rev
        dc = (dl + dr) / 2.0
        dtheta = (dr - dl) / self.wheel_base
        self.x += dc * np.cos(self.theta + dtheta / 2.0)
        self.y += dc * np.sin(self.theta + dtheta / 2.0)
        self.theta += dtheta
        self.theta = (self.theta + np.pi) % (2 * np.pi) - np.pi
        return np.array([self.x, self.y, self.theta])

    def reset(self):
        self.x = self.y = self.theta = 0.0


# ====================== Localization ======================

def icp_2d(source: np.ndarray, target: np.ndarray,
           max_iter: int = 50, tol: float = 1e-6) -> tuple:
    """
    Iterative Closest Point (2D) for scan matching.

    Parameters
    ----------
    source : (N, 2) source point cloud
    target : (M, 2) target point cloud

    Returns
    -------
    R : (2, 2) rotation matrix
    t : (2,) translation vector
    error : float final alignment error
    """
    src = source.copy()
    R_total = np.eye(2)
    t_total = np.zeros(2)

    for iteration in range(max_iter):
        # Find closest points
        dists = np.zeros(len(src))
        indices = np.zeros(len(src), dtype=int)
        for i in range(len(src)):
            d = np.sum((target - src[i]) ** 2, axis=1)
            indices[i] = np.argmin(d)
            dists[i] = np.sqrt(d[indices[i]])

        matched = target[indices]

        # Compute centroids
        src_mean = np.mean(src, axis=0)
        tgt_mean = np.mean(matched, axis=0)

        # Center points
        src_c = src - src_mean
        tgt_c = matched - tgt_mean

        # SVD for rotation
        H = src_c.T @ tgt_c
        U, S, Vt = np.linalg.svd(H)
        R = Vt.T @ U.T
        if np.linalg.det(R) < 0:
            Vt[-1, :] *= -1
            R = Vt.T @ U.T

        t = tgt_mean - R @ src_mean

        # Apply transform
        src = (R @ src.T).T + t
        R_total = R @ R_total
        t_total = R @ t_total + t

        error = np.mean(dists)
        if error < tol:
            break

    return R_total, t_total, error


def occupancy_grid_update(grid: np.ndarray, robot_pos: np.ndarray,
                          scan_points: np.ndarray,
                          resolution: float = 0.1,
                          origin: np.ndarray = None,
                          log_odds_hit: float = 0.7,
                          log_odds_miss: float = -0.4) -> np.ndarray:
    """
    Update occupancy grid with LIDAR scan using log-odds.

    Parameters
    ----------
    grid       : (H, W) log-odds occupancy grid
    robot_pos  : (2,) robot position in world frame
    scan_points: (N, 2) scan endpoints in world frame
    resolution : grid cell size
    origin     : (2,) world coordinates of grid[0,0]

    Returns
    -------
    grid : updated log-odds grid
    """
    if origin is None:
        origin = np.zeros(2)
    H, W = grid.shape

    # Robot cell
    ri = int((robot_pos[0] - origin[0]) / resolution)
    rj = int((robot_pos[1] - origin[1]) / resolution)

    for pt in scan_points:
        pi = int((pt[0] - origin[0]) / resolution)
        pj = int((pt[1] - origin[1]) / resolution)

        # Bresenham line from robot to endpoint (mark free)
        cells = _bresenham(ri, rj, pi, pj)
        for ci, cj in cells[:-1]:
            if 0 <= ci < H and 0 <= cj < W:
                grid[ci, cj] += log_odds_miss

        # Mark endpoint as occupied
        if 0 <= pi < H and 0 <= pj < W:
            grid[pi, pj] += log_odds_hit

    # Clamp
    grid = np.clip(grid, -10.0, 10.0)
    return grid


def _bresenham(x0: int, y0: int, x1: int, y1: int) -> list:
    """Bresenham's line algorithm."""
    cells = []
    dx = abs(x1 - x0)
    dy = abs(y1 - y0)
    sx = 1 if x0 < x1 else -1
    sy = 1 if y0 < y1 else -1
    err = dx - dy
    while True:
        cells.append((x0, y0))
        if x0 == x1 and y0 == y1:
            break
        e2 = 2 * err
        if e2 > -dy:
            err -= dy
            x0 += sx
        if e2 < dx:
            err += dx
            y0 += sy
    return cells


def grid_to_probability(log_odds: np.ndarray) -> np.ndarray:
    """Convert log-odds occupancy grid to probability [0, 1]."""
    return 1.0 / (1.0 + np.exp(-log_odds))


# ====================== Exports ======================

__all__ = [
    # Noise models
    "add_gaussian_noise", "add_bias", "add_drift", "quantize", "saturate",
    "SensorModel", "IMUModel", "EncoderModel", "LIDARModel",
    # Filters
    "KalmanFilter", "ExtendedKalmanFilter", "UnscentedKalmanFilter",
    "ComplementaryFilter", "ParticleFilter",
    # Odometry & Localization
    "DifferentialDriveOdometry",
    "icp_2d", "occupancy_grid_update", "grid_to_probability",
]
