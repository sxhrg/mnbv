"""
HaLa Computer Vision - Object Tracking

Provides Kalman filter, Extended Kalman filter, Hungarian algorithm,
multi-object tracker, mean-shift tracking, particle filter, and IoU tracker.
"""

from typing import Union, Optional, Tuple, List, Dict
import numpy as np


# ============================================================
#  Kalman Filter
# ============================================================

class KalmanFilter:
    """
    Linear Kalman Filter for state estimation.

    Supports constant velocity and constant acceleration models.

    Examples:
        >>> kf = KalmanFilter(dim_x=4, dim_z=2)
        >>> kf.F = np.array([[1,0,1,0],[0,1,0,1],[0,0,1,0],[0,0,0,1]], dtype=float)
        >>> kf.H = np.array([[1,0,0,0],[0,1,0,0]], dtype=float)
        >>> kf.x = np.array([0, 0, 1, 1], dtype=float)
        >>> kf.predict()
        >>> kf.update(np.array([1.1, 1.05]))
    """

    def __init__(self, dim_x: int, dim_z: int):
        """
        Initialize Kalman Filter.

        Args:
            dim_x: Dimension of state vector.
            dim_z: Dimension of measurement vector.
        """
        self.dim_x = dim_x
        self.dim_z = dim_z

        # State vector
        self.x = np.zeros(dim_x)
        # State covariance matrix
        self.P = np.eye(dim_x) * 1000.0
        # State transition matrix
        self.F = np.eye(dim_x)
        # Measurement matrix
        self.H = np.zeros((dim_z, dim_x))
        # Process noise covariance
        self.Q = np.eye(dim_x) * 0.01
        # Measurement noise covariance
        self.R = np.eye(dim_z) * 1.0
        # Control input matrix
        self.B = np.zeros((dim_x, 1))

        # Internal state
        self._x_prior = self.x.copy()
        self._P_prior = self.P.copy()
        self._K = np.zeros((dim_x, dim_z))
        self._y = np.zeros(dim_z)
        self._S = np.zeros((dim_z, dim_z))

    def predict(self, u: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Predict next state.

        Args:
            u: Optional control input vector.

        Returns:
            Predicted state vector.
        """
        if u is not None:
            self.x = self.F @ self.x + self.B @ u
        else:
            self.x = self.F @ self.x

        self.P = self.F @ self.P @ self.F.T + self.Q

        self._x_prior = self.x.copy()
        self._P_prior = self.P.copy()

        return self.x.copy()

    def update(self, z: np.ndarray) -> np.ndarray:
        """
        Update state with measurement.

        Args:
            z: Measurement vector.

        Returns:
            Updated state vector.
        """
        # Innovation (measurement residual)
        self._y = z - self.H @ self.x

        # Innovation covariance
        self._S = self.H @ self.P @ self.H.T + self.R

        # Kalman gain
        self._K = self.P @ self.H.T @ np.linalg.inv(self._S)

        # Updated state estimate
        self.x = self.x + self._K @ self._y

        # Updated covariance estimate (Joseph form for numerical stability)
        I_KH = np.eye(self.dim_x) - self._K @ self.H
        self.P = I_KH @ self.P @ I_KH.T + self._K @ self.R @ self._K.T

        return self.x.copy()

    def get_prediction(self) -> Tuple[np.ndarray, np.ndarray]:
        """Return prior state and covariance."""
        return self._x_prior.copy(), self._P_prior.copy()

    def log_likelihood(self, z: np.ndarray) -> float:
        """
        Compute log-likelihood of measurement given current state.

        Args:
            z: Measurement vector.

        Returns:
            Log-likelihood value.
        """
        y = z - self.H @ self.x
        S = self.H @ self.P @ self.H.T + self.R
        sign, logdet = np.linalg.slogdet(S)
        n = len(z)
        return -0.5 * (n * np.log(2 * np.pi) + logdet + y @ np.linalg.inv(S) @ y)

    def mahalanobis_distance(self, z: np.ndarray) -> float:
        """
        Compute Mahalanobis distance of measurement from predicted measurement.

        Args:
            z: Measurement vector.

        Returns:
            Mahalanobis distance.
        """
        y = z - self.H @ self.x
        S = self.H @ self.P @ self.H.T + self.R
        return float(np.sqrt(y @ np.linalg.inv(S) @ y))


def create_constant_velocity_kf(dt: float = 1.0,
                                  process_noise: float = 0.1,
                                  measurement_noise: float = 1.0) -> KalmanFilter:
    """
    Create a 2D constant velocity Kalman filter.

    State: [x, y, vx, vy]
    Measurement: [x, y]

    Args:
        dt: Time step.
        process_noise: Process noise standard deviation.
        measurement_noise: Measurement noise standard deviation.

    Returns:
        Configured KalmanFilter instance.
    """
    kf = KalmanFilter(dim_x=4, dim_z=2)

    kf.F = np.array([
        [1, 0, dt, 0],
        [0, 1, 0, dt],
        [0, 0, 1, 0],
        [0, 0, 0, 1]
    ], dtype=np.float64)

    kf.H = np.array([
        [1, 0, 0, 0],
        [0, 1, 0, 0]
    ], dtype=np.float64)

    q = process_noise
    kf.Q = np.array([
        [dt**4/4, 0, dt**3/2, 0],
        [0, dt**4/4, 0, dt**3/2],
        [dt**3/2, 0, dt**2, 0],
        [0, dt**3/2, 0, dt**2]
    ]) * q**2

    kf.R = np.eye(2) * measurement_noise**2
    return kf


def create_constant_acceleration_kf(dt: float = 1.0,
                                      process_noise: float = 0.1,
                                      measurement_noise: float = 1.0) -> KalmanFilter:
    """
    Create a 2D constant acceleration Kalman filter.

    State: [x, y, vx, vy, ax, ay]
    Measurement: [x, y]

    Args:
        dt: Time step.
        process_noise: Process noise standard deviation.
        measurement_noise: Measurement noise standard deviation.

    Returns:
        Configured KalmanFilter instance.
    """
    kf = KalmanFilter(dim_x=6, dim_z=2)

    kf.F = np.array([
        [1, 0, dt, 0, 0.5*dt**2, 0],
        [0, 1, 0, dt, 0, 0.5*dt**2],
        [0, 0, 1, 0, dt, 0],
        [0, 0, 0, 1, 0, dt],
        [0, 0, 0, 0, 1, 0],
        [0, 0, 0, 0, 0, 1]
    ], dtype=np.float64)

    kf.H = np.array([
        [1, 0, 0, 0, 0, 0],
        [0, 1, 0, 0, 0, 0]
    ], dtype=np.float64)

    q = process_noise
    dt2 = dt * dt
    dt3 = dt2 * dt
    dt4 = dt3 * dt
    dt5 = dt4 * dt
    kf.Q = np.array([
        [dt5/20, 0, dt4/8, 0, dt3/6, 0],
        [0, dt5/20, 0, dt4/8, 0, dt3/6],
        [dt4/8, 0, dt3/3, 0, dt2/2, 0],
        [0, dt4/8, 0, dt3/3, 0, dt2/2],
        [dt3/6, 0, dt2/2, 0, dt, 0],
        [0, dt3/6, 0, dt2/2, 0, dt]
    ]) * q**2

    kf.R = np.eye(2) * measurement_noise**2
    return kf


# ============================================================
#  Extended Kalman Filter
# ============================================================

class ExtendedKalmanFilter:
    """
    Extended Kalman Filter for nonlinear state estimation.

    Uses Jacobians of the state transition and measurement functions
    to linearize around the current estimate.
    """

    def __init__(self, dim_x: int, dim_z: int):
        self.dim_x = dim_x
        self.dim_z = dim_z
        self.x = np.zeros(dim_x)
        self.P = np.eye(dim_x) * 1000.0
        self.Q = np.eye(dim_x) * 0.01
        self.R = np.eye(dim_z) * 1.0

    def predict(self, f_func, F_jacobian_func, *args) -> np.ndarray:
        """
        Predict step using nonlinear state transition.

        Args:
            f_func: State transition function f(x, *args) -> x_next.
            F_jacobian_func: Jacobian of f, F(x, *args) -> matrix.
        """
        F = F_jacobian_func(self.x, *args)
        self.x = f_func(self.x, *args)
        self.P = F @ self.P @ F.T + self.Q
        return self.x.copy()

    def update(self, z: np.ndarray, h_func, H_jacobian_func,
               *args) -> np.ndarray:
        """
        Update step using nonlinear measurement function.

        Args:
            z: Measurement vector.
            h_func: Measurement function h(x, *args) -> z_pred.
            H_jacobian_func: Jacobian of h, H(x, *args) -> matrix.
        """
        H = H_jacobian_func(self.x, *args)
        z_pred = h_func(self.x, *args)
        y = z - z_pred
        S = H @ self.P @ H.T + self.R
        K = self.P @ H.T @ np.linalg.inv(S)
        self.x = self.x + K @ y
        I_KH = np.eye(self.dim_x) - K @ H
        self.P = I_KH @ self.P @ I_KH.T + K @ self.R @ K.T
        return self.x.copy()


# ============================================================
#  Hungarian Algorithm
# ============================================================

def hungarian_algorithm(cost_matrix: np.ndarray) -> List[Tuple[int, int]]:
    """
    Solve the linear assignment problem using the Hungarian algorithm.

    Args:
        cost_matrix: (N, M) cost matrix.

    Returns:
        List of (row, col) assignment pairs.
    """
    C = np.array(cost_matrix, dtype=np.float64)
    n_rows, n_cols = C.shape
    size = max(n_rows, n_cols)
    padded = np.full((size, size), C.max() * 10 + 1, dtype=np.float64)
    padded[:n_rows, :n_cols] = C

    # Step 1: Subtract row minima
    for i in range(size):
        padded[i] -= padded[i].min()
    # Step 2: Subtract column minima
    for j in range(size):
        padded[:, j] -= padded[:, j].min()

    max_iter = size * size * 2
    for _ in range(max_iter):
        row_match = np.full(size, -1, dtype=int)
        col_match = np.full(size, -1, dtype=int)

        def _augment(u, visited_cols):
            for v in range(size):
                if padded[u, v] == 0 and not visited_cols[v]:
                    visited_cols[v] = True
                    if col_match[v] == -1 or _augment(col_match[v], visited_cols):
                        row_match[u] = v
                        col_match[v] = u
                        return True
            return False

        matched = 0
        for i in range(size):
            visited = [False] * size
            if _augment(i, visited):
                matched += 1

        if matched == size:
            result = []
            for i in range(n_rows):
                j = row_match[i]
                if j < n_cols:
                    result.append((i, j))
            return result

        row_covered = np.array([row_match[i] != -1 for i in range(size)])
        col_covered = np.zeros(size, dtype=bool)
        for i in range(size):
            if row_match[i] != -1:
                col_covered[row_match[i]] = True

        min_val = np.inf
        for i in range(size):
            for j in range(size):
                if not row_covered[i] and not col_covered[j]:
                    min_val = min(min_val, padded[i, j])

        if min_val == np.inf or min_val == 0:
            break

        for i in range(size):
            for j in range(size):
                if not row_covered[i] and not col_covered[j]:
                    padded[i, j] -= min_val
                elif row_covered[i] and col_covered[j]:
                    padded[i, j] += min_val

    # Greedy fallback
    result = []
    used_cols = set()
    for i in range(n_rows):
        best_j, best_cost = -1, np.inf
        for j in range(n_cols):
            if j not in used_cols and C[i, j] < best_cost:
                best_cost = C[i, j]
                best_j = j
        if best_j >= 0:
            result.append((i, best_j))
            used_cols.add(best_j)
    return result


# ============================================================
#  IoU helpers
# ============================================================

def iou_box(box_a: np.ndarray, box_b: np.ndarray) -> float:
    """Compute IoU between two boxes [x1, y1, x2, y2]."""
    x1 = max(box_a[0], box_b[0])
    y1 = max(box_a[1], box_b[1])
    x2 = min(box_a[2], box_b[2])
    y2 = min(box_a[3], box_b[3])
    inter = max(0.0, x2 - x1) * max(0.0, y2 - y1)
    area_a = (box_a[2] - box_a[0]) * (box_a[3] - box_a[1])
    area_b = (box_b[2] - box_b[0]) * (box_b[3] - box_b[1])
    union = area_a + area_b - inter
    return inter / union if union > 0 else 0.0


def iou_matrix(boxes_a: np.ndarray, boxes_b: np.ndarray) -> np.ndarray:
    """Compute pairwise IoU matrix between two sets of boxes."""
    N, M = len(boxes_a), len(boxes_b)
    mat = np.zeros((N, M))
    for i in range(N):
        for j in range(M):
            mat[i, j] = iou_box(boxes_a[i], boxes_b[j])
    return mat


# ============================================================
#  Track
# ============================================================

class Track:
    """Single object track for multi-object tracking."""
    _next_id = 0

    def __init__(self, bbox: np.ndarray, dt: float = 1.0):
        self.track_id = Track._next_id
        Track._next_id += 1
        self.kf = create_constant_velocity_kf(dt=dt)
        cx = (bbox[0] + bbox[2]) / 2.0
        cy = (bbox[1] + bbox[3]) / 2.0
        self.kf.x = np.array([cx, cy, 0.0, 0.0])
        self.hits = 1
        self.age = 0
        self.time_since_update = 0
        self.history = [self.kf.x.copy()]
        self.bbox = np.array(bbox, dtype=np.float64)
        self._w = bbox[2] - bbox[0]
        self._h = bbox[3] - bbox[1]

    def predict(self) -> np.ndarray:
        self.kf.predict()
        self.age += 1
        self.time_since_update += 1
        cx, cy = self.kf.x[0], self.kf.x[1]
        self.bbox = np.array([cx - self._w/2, cy - self._h/2,
                              cx + self._w/2, cy + self._h/2])
        return self.bbox.copy()

    def update(self, bbox: np.ndarray) -> None:
        cx = (bbox[0] + bbox[2]) / 2.0
        cy = (bbox[1] + bbox[3]) / 2.0
        self.kf.update(np.array([cx, cy]))
        self._w = bbox[2] - bbox[0]
        self._h = bbox[3] - bbox[1]
        self.bbox = np.array(bbox, dtype=np.float64)
        self.hits += 1
        self.time_since_update = 0
        self.history.append(self.kf.x.copy())

    def get_state(self) -> np.ndarray:
        return self.bbox.copy()


# ============================================================
#  Multi-Object Tracker
# ============================================================

class MultiObjectTracker:
    """
    Multi-object tracker using Kalman filter and Hungarian assignment.
    """

    def __init__(self, max_age: int = 5, min_hits: int = 3,
                 iou_threshold: float = 0.3, dt: float = 1.0):
        self.max_age = max_age
        self.min_hits = min_hits
        self.iou_threshold = iou_threshold
        self.dt = dt
        self.tracks: List[Track] = []
        self.frame_count = 0

    def update(self, detections: np.ndarray) -> List[Dict]:
        """
        Update tracker with new detections.

        Args:
            detections: (N, 4) bounding boxes [x1, y1, x2, y2].

        Returns:
            List of dicts with 'bbox' and 'track_id'.
        """
        self.frame_count += 1
        predicted = [t.predict() for t in self.tracks]

        if len(self.tracks) == 0:
            for det in detections:
                self.tracks.append(Track(det, dt=self.dt))
        elif len(detections) > 0:
            pred_arr = np.array(predicted)
            iou_mat = iou_matrix(pred_arr, detections)
            cost_mat = 1.0 - iou_mat
            assignments = hungarian_algorithm(cost_mat) if cost_mat.size > 0 else []

            matched_t, matched_d = set(), set()
            for t_idx, d_idx in assignments:
                if t_idx < len(self.tracks) and d_idx < len(detections):
                    if iou_mat[t_idx, d_idx] >= self.iou_threshold:
                        self.tracks[t_idx].update(detections[d_idx])
                        matched_t.add(t_idx)
                        matched_d.add(d_idx)

            for d_idx in range(len(detections)):
                if d_idx not in matched_d:
                    self.tracks.append(Track(detections[d_idx], dt=self.dt))

        self.tracks = [t for t in self.tracks if t.time_since_update <= self.max_age]

        results = []
        for track in self.tracks:
            if track.hits >= self.min_hits or self.frame_count <= self.min_hits:
                results.append({'bbox': track.get_state(), 'track_id': track.track_id})
        return results

    def reset(self) -> None:
        self.tracks = []
        self.frame_count = 0
        Track._next_id = 0


# ============================================================
#  Mean-Shift Tracker
# ============================================================

class MeanShiftTracker:
    """Mean-shift tracking on a 2D probability/density map."""

    def __init__(self, window_size: Tuple[int, int] = (50, 50),
                 max_iter: int = 30, eps: float = 1.0):
        self.window_h, self.window_w = window_size
        self.max_iter = max_iter
        self.eps = eps
        self.center = None

    def initialize(self, density_map: np.ndarray,
                   center: Tuple[int, int]) -> None:
        self.center = np.array(center, dtype=np.float64)

    def track(self, density_map: np.ndarray) -> Tuple[int, int]:
        """
        Track object in new frame.

        Args:
            density_map: 2D density/probability map.

        Returns:
            Updated (row, col) center position.
        """
        if self.center is None:
            raise ValueError("Tracker not initialized")

        h, w = density_map.shape
        half_h, half_w = self.window_h // 2, self.window_w // 2

        for _ in range(self.max_iter):
            cy, cx = int(round(self.center[0])), int(round(self.center[1]))
            y1, y2 = max(0, cy - half_h), min(h, cy + half_h + 1)
            x1, x2 = max(0, cx - half_w), min(w, cx + half_w + 1)

            window = density_map[y1:y2, x1:x2]
            total = window.sum()
            if total == 0:
                break

            rows = np.arange(y1, y2)
            cols = np.arange(x1, x2)
            col_grid, row_grid = np.meshgrid(cols, rows)

            new_cy = (row_grid * window).sum() / total
            new_cx = (col_grid * window).sum() / total
            new_center = np.array([new_cy, new_cx])
            shift = np.linalg.norm(new_center - self.center)
            self.center = new_center
            if shift < self.eps:
                break

        return (int(round(self.center[0])), int(round(self.center[1])))

    def get_window(self) -> Tuple[int, int, int, int]:
        cy, cx = int(round(self.center[0])), int(round(self.center[1]))
        half_h, half_w = self.window_h // 2, self.window_w // 2
        return (cy - half_h, cx - half_w, cy + half_h, cx + half_w)


# ============================================================
#  Particle Filter Tracker
# ============================================================

class ParticleFilterTracker:
    """Particle filter (Sequential Monte Carlo) tracker."""

    def __init__(self, n_particles: int = 500, state_dim: int = 4,
                 seed: Optional[int] = None):
        self.n_particles = n_particles
        self.state_dim = state_dim
        self.particles = np.zeros((n_particles, state_dim))
        self.weights = np.ones(n_particles) / n_particles
        self.rng = np.random.RandomState(seed)

    def initialize(self, state: np.ndarray,
                   noise_std: Optional[np.ndarray] = None) -> None:
        if noise_std is None:
            noise_std = np.ones(self.state_dim) * 10.0
        for i in range(self.n_particles):
            self.particles[i] = state + self.rng.randn(self.state_dim) * noise_std
        self.weights = np.ones(self.n_particles) / self.n_particles

    def predict(self, noise_std: np.ndarray,
                transition_func=None) -> None:
        if transition_func is not None:
            self.particles = transition_func(self.particles)
        self.particles += self.rng.randn(self.n_particles, self.state_dim) * noise_std

    def update(self, measurement: np.ndarray,
               likelihood_func=None) -> None:
        if likelihood_func is not None:
            self.weights = likelihood_func(self.particles, measurement)
        else:
            diff = self.particles[:, :len(measurement)] - measurement
            dist_sq = np.sum(diff ** 2, axis=1)
            self.weights = np.exp(-0.5 * dist_sq / 100.0)

        total = self.weights.sum()
        if total > 0:
            self.weights /= total
        else:
            self.weights = np.ones(self.n_particles) / self.n_particles

        n_eff = 1.0 / np.sum(self.weights ** 2)
        if n_eff < self.n_particles / 2:
            self._systematic_resample()

    def _systematic_resample(self) -> None:
        N = self.n_particles
        positions = (self.rng.random() + np.arange(N)) / N
        cumsum = np.cumsum(self.weights)
        cumsum[-1] = 1.0
        indices = np.zeros(N, dtype=int)
        i, j = 0, 0
        while i < N:
            if positions[i] < cumsum[j]:
                indices[i] = j
                i += 1
            else:
                j += 1
        self.particles = self.particles[indices].copy()
        self.weights = np.ones(N) / N

    def estimate(self) -> np.ndarray:
        return np.average(self.particles, weights=self.weights, axis=0)

    def estimate_covariance(self) -> np.ndarray:
        mean = self.estimate()
        diff = self.particles - mean
        cov = np.zeros((self.state_dim, self.state_dim))
        for i in range(self.n_particles):
            cov += self.weights[i] * np.outer(diff[i], diff[i])
        return cov


# ============================================================
#  IoU Tracker
# ============================================================

class IoUTracker:
    """Simple IoU-based tracker without motion model."""

    def __init__(self, iou_threshold: float = 0.3, max_age: int = 3,
                 min_hits: int = 1):
        self.iou_threshold = iou_threshold
        self.max_age = max_age
        self.min_hits = min_hits
        self._tracks: List[Dict] = []
        self._next_id = 0
        self.frame_count = 0

    def update(self, detections: np.ndarray) -> List[Dict]:
        self.frame_count += 1

        if len(self._tracks) == 0:
            for det in detections:
                self._tracks.append({
                    'bbox': np.array(det, dtype=np.float64),
                    'track_id': self._next_id, 'hits': 1,
                    'age': 0, 'time_since_update': 0,
                })
                self._next_id += 1
        elif len(detections) == 0:
            for t in self._tracks:
                t['age'] += 1
                t['time_since_update'] += 1
        else:
            track_boxes = np.array([t['bbox'] for t in self._tracks])
            iou_mat = iou_matrix(track_boxes, detections)
            cost_mat = 1.0 - iou_mat
            assignments = hungarian_algorithm(cost_mat)
            matched_t, matched_d = set(), set()

            for t_idx, d_idx in assignments:
                if t_idx < len(self._tracks) and d_idx < len(detections):
                    if iou_mat[t_idx, d_idx] >= self.iou_threshold:
                        self._tracks[t_idx]['bbox'] = np.array(detections[d_idx], dtype=np.float64)
                        self._tracks[t_idx]['hits'] += 1
                        self._tracks[t_idx]['time_since_update'] = 0
                        self._tracks[t_idx]['age'] += 1
                        matched_t.add(t_idx)
                        matched_d.add(d_idx)

            for t_idx in range(len(self._tracks)):
                if t_idx not in matched_t:
                    self._tracks[t_idx]['age'] += 1
                    self._tracks[t_idx]['time_since_update'] += 1

            for d_idx in range(len(detections)):
                if d_idx not in matched_d:
                    self._tracks.append({
                        'bbox': np.array(detections[d_idx], dtype=np.float64),
                        'track_id': self._next_id, 'hits': 1,
                        'age': 0, 'time_since_update': 0,
                    })
                    self._next_id += 1

        self._tracks = [t for t in self._tracks if t['time_since_update'] <= self.max_age]
        return [{'bbox': t['bbox'].copy(), 'track_id': t['track_id']}
                for t in self._tracks if t['hits'] >= self.min_hits]

    def reset(self) -> None:
        self._tracks = []
        self._next_id = 0
        self.frame_count = 0