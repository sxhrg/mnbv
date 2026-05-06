"""
HaLa Computer Vision - Stereo Vision and Epipolar Geometry

Provides fundamental matrix estimation, essential matrix, epipolar geometry,
stereo rectification, disparity computation, triangulation, and depth maps.
"""

from typing import Union, Optional, Tuple, List, Dict
import numpy as np


# ============================================================
#  Fundamental Matrix Estimation
# ============================================================

def _normalize_points(pts: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """
    Normalize 2D points so centroid is at origin and mean distance is sqrt(2).

    Args:
        pts: (N, 2) array of 2D points.

    Returns:
        Normalized points and the 3x3 normalization matrix T.
    """
    centroid = pts.mean(axis=0)
    shifted = pts - centroid
    mean_dist = np.sqrt((shifted ** 2).sum(axis=1)).mean()
    if mean_dist < 1e-12:
        mean_dist = 1e-12
    scale = np.sqrt(2.0) / mean_dist

    T = np.array([
        [scale, 0, -scale * centroid[0]],
        [0, scale, -scale * centroid[1]],
        [0, 0, 1]
    ])

    ones = np.ones((len(pts), 1))
    pts_h = np.hstack([pts, ones])
    pts_norm = (T @ pts_h.T).T
    return pts_norm[:, :2], T


def fundamental_matrix_8point(pts1: np.ndarray,
                               pts2: np.ndarray) -> np.ndarray:
    """
    Estimate fundamental matrix using the normalized 8-point algorithm.

    Args:
        pts1: (N, 2) points in image 1, N >= 8.
        pts2: (N, 2) corresponding points in image 2.

    Returns:
        3x3 fundamental matrix F such that x2^T F x1 = 0.
    """
    assert len(pts1) >= 8 and len(pts1) == len(pts2)

    # Normalize
    pts1_n, T1 = _normalize_points(pts1)
    pts2_n, T2 = _normalize_points(pts2)

    N = len(pts1_n)
    # Build the constraint matrix A
    A = np.zeros((N, 9))
    for i in range(N):
        x1, y1 = pts1_n[i]
        x2, y2 = pts2_n[i]
        A[i] = [x2*x1, x2*y1, x2, y2*x1, y2*y1, y2, x1, y1, 1]

    # SVD of A
    _, _, Vt = np.linalg.svd(A)
    F = Vt[-1].reshape(3, 3)

    # Enforce rank-2 constraint
    U, S, Vt2 = np.linalg.svd(F)
    S[2] = 0
    F = U @ np.diag(S) @ Vt2

    # Denormalize
    F = T2.T @ F @ T1

    # Normalize so F[2,2] = 1 if nonzero
    if abs(F[2, 2]) > 1e-12:
        F /= F[2, 2]

    return F


def fundamental_matrix_ransac(pts1: np.ndarray, pts2: np.ndarray,
                               n_iter: int = 1000,
                               threshold: float = 3.0,
                               seed: Optional[int] = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    Estimate fundamental matrix using RANSAC with the 8-point algorithm.

    Args:
        pts1: (N, 2) points in image 1.
        pts2: (N, 2) corresponding points in image 2.
        n_iter: Number of RANSAC iterations.
        threshold: Inlier distance threshold (Sampson distance).
        seed: Random seed.

    Returns:
        (F, inlier_mask) where F is 3x3 fundamental matrix and
        inlier_mask is boolean array of shape (N,).
    """
    rng = np.random.RandomState(seed)
    N = len(pts1)
    best_F = None
    best_inliers = np.zeros(N, dtype=bool)
    best_count = 0

    pts1_h = np.hstack([pts1, np.ones((N, 1))])
    pts2_h = np.hstack([pts2, np.ones((N, 1))])

    for _ in range(n_iter):
        # Sample 8 points
        idx = rng.choice(N, 8, replace=False)
        try:
            F = fundamental_matrix_8point(pts1[idx], pts2[idx])
        except Exception:
            continue

        # Compute Sampson distance for all points
        distances = _sampson_distance(F, pts1_h, pts2_h)
        inliers = distances < threshold
        count = inliers.sum()

        if count > best_count:
            best_count = count
            best_inliers = inliers
            best_F = F

    # Refit with all inliers
    if best_count >= 8:
        best_F = fundamental_matrix_8point(pts1[best_inliers], pts2[best_inliers])

    return best_F, best_inliers


def _sampson_distance(F: np.ndarray, pts1_h: np.ndarray,
                      pts2_h: np.ndarray) -> np.ndarray:
    """
    Compute Sampson distance for point correspondences.

    Args:
        F: 3x3 fundamental matrix.
        pts1_h: (N, 3) homogeneous points in image 1.
        pts2_h: (N, 3) homogeneous points in image 2.

    Returns:
        (N,) array of Sampson distances.
    """
    Fx1 = (F @ pts1_h.T).T       # (N, 3)
    Ftx2 = (F.T @ pts2_h.T).T    # (N, 3)

    # x2^T F x1
    num = np.sum(pts2_h * Fx1, axis=1) ** 2

    denom = Fx1[:, 0]**2 + Fx1[:, 1]**2 + Ftx2[:, 0]**2 + Ftx2[:, 1]**2
    denom = np.maximum(denom, 1e-12)

    return np.sqrt(num / denom)


# ============================================================
#  Essential Matrix
# ============================================================

def essential_from_fundamental(F: np.ndarray, K1: np.ndarray,
                                K2: np.ndarray) -> np.ndarray:
    """
    Compute essential matrix from fundamental matrix and camera intrinsics.

    E = K2^T F K1

    Args:
        F: 3x3 fundamental matrix.
        K1: 3x3 intrinsic matrix of camera 1.
        K2: 3x3 intrinsic matrix of camera 2.

    Returns:
        3x3 essential matrix.
    """
    E = K2.T @ F @ K1

    # Enforce the constraint that singular values are [s, s, 0]
    U, S, Vt = np.linalg.svd(E)
    s = (S[0] + S[1]) / 2.0
    E = U @ np.diag([s, s, 0]) @ Vt

    return E


def decompose_essential(E: np.ndarray) -> List[Tuple[np.ndarray, np.ndarray]]:
    """
    Decompose essential matrix into possible (R, t) pairs.

    Args:
        E: 3x3 essential matrix.

    Returns:
        List of 4 possible (R, t) tuples where R is 3x3 and t is (3,).
    """
    U, _, Vt = np.linalg.svd(E)

    # Ensure proper rotation (det = +1)
    if np.linalg.det(U) < 0:
        U = -U
    if np.linalg.det(Vt) < 0:
        Vt = -Vt

    W = np.array([[0, -1, 0], [1, 0, 0], [0, 0, 1]], dtype=np.float64)

    R1 = U @ W @ Vt
    R2 = U @ W.T @ Vt
    t = U[:, 2]

    return [(R1, t), (R1, -t), (R2, t), (R2, -t)]


# ============================================================
#  Epipolar Geometry
# ============================================================

def epipolar_line(F: np.ndarray, point: np.ndarray,
                  which: str = 'right') -> np.ndarray:
    """
    Compute epipolar line corresponding to a point.

    Args:
        F: 3x3 fundamental matrix.
        point: (2,) or (3,) point (homogeneous or not).
        which: 'right' for line in image 2, 'left' for line in image 1.

    Returns:
        (3,) line coefficients [a, b, c] where ax + by + c = 0.
    """
    if len(point) == 2:
        p = np.array([point[0], point[1], 1.0])
    else:
        p = np.array(point, dtype=np.float64)

    if which == 'right':
        line = F @ p
    else:
        line = F.T @ p

    # Normalize so that a^2 + b^2 = 1
    norm = np.sqrt(line[0]**2 + line[1]**2)
    if norm > 1e-12:
        line /= norm

    return line


def compute_epipoles(F: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """
    Compute epipoles from fundamental matrix.

    e1 is in image 1 (right null space of F): F^T e2 = 0 => e2
    e2 is in image 2 (left null space of F): F e1 = 0 => e1

    Args:
        F: 3x3 fundamental matrix.

    Returns:
        (e1, e2) epipoles in homogeneous coordinates.
    """
    # e1: right null space of F (F @ e1 = 0)
    _, _, Vt = np.linalg.svd(F)
    e1 = Vt[-1]
    e1 /= e1[2] if abs(e1[2]) > 1e-12 else 1.0

    # e2: left null space of F (F^T @ e2 = 0)
    _, _, Vt2 = np.linalg.svd(F.T)
    e2 = Vt2[-1]
    e2 /= e2[2] if abs(e2[2]) > 1e-12 else 1.0

    return e1, e2


def point_to_line_distance(point: np.ndarray,
                           line: np.ndarray) -> float:
    """
    Distance from a 2D point to a line ax + by + c = 0.

    Args:
        point: (2,) point.
        line: (3,) line coefficients [a, b, c].

    Returns:
        Unsigned distance.
    """
    a, b, c = line
    return abs(a * point[0] + b * point[1] + c) / np.sqrt(a**2 + b**2 + 1e-12)


# ============================================================
#  Stereo Rectification
# ============================================================

def stereo_rectify(K1: np.ndarray, K2: np.ndarray,
                   R: np.ndarray, t: np.ndarray,
                   image_size: Tuple[int, int]) -> Tuple[np.ndarray, np.ndarray,
                                                          np.ndarray, np.ndarray]:
    """
    Compute stereo rectification homographies.

    Transforms both images so that epipolar lines are horizontal and aligned.

    Args:
        K1: 3x3 intrinsic matrix of camera 1.
        K2: 3x3 intrinsic matrix of camera 2.
        R: 3x3 rotation from camera 1 to camera 2.
        t: (3,) translation from camera 1 to camera 2.
        image_size: (height, width).

    Returns:
        (H1, H2, R_rect, P2_rect) rectification homographies and
        rectified rotation/projection.
    """
    # Compute rectification rotation
    e1 = t / np.linalg.norm(t)

    # e2 perpendicular to e1 and [0, 0, 1]
    e2 = np.array([-t[1], t[0], 0.0])
    norm_e2 = np.linalg.norm(e2)
    if norm_e2 < 1e-12:
        e2 = np.array([0.0, 1.0, 0.0])
    else:
        e2 /= norm_e2

    e3 = np.cross(e1, e2)

    R_rect = np.array([e1, e2, e3])

    # Rectification homographies
    H1 = K1 @ R_rect @ np.linalg.inv(K1)
    H2 = K2 @ R_rect @ R.T @ np.linalg.inv(K2)

    # Projection matrix for rectified camera 2
    baseline = np.linalg.norm(t)
    P2_rect = K2 @ np.hstack([np.eye(3), np.array([[-baseline], [0], [0]])])

    return H1, H2, R_rect, P2_rect


# ============================================================
#  Disparity Computation
# ============================================================

def disparity_block_matching(left: np.ndarray, right: np.ndarray,
                              block_size: int = 11,
                              max_disparity: int = 64,
                              min_disparity: int = 0) -> np.ndarray:
    """
    Compute disparity map using block matching (SAD).

    Args:
        left: (H, W) left grayscale image (float64, 0-255).
        right: (H, W) right grayscale image.
        block_size: Size of matching window (odd number).
        max_disparity: Maximum disparity to search.
        min_disparity: Minimum disparity.

    Returns:
        (H, W) disparity map.
    """
    H, W = left.shape
    half = block_size // 2
    disparity = np.zeros((H, W), dtype=np.float64)

    left = left.astype(np.float64)
    right = right.astype(np.float64)

    for y in range(half, H - half):
        for x in range(half + max_disparity, W - half):
            left_block = left[y-half:y+half+1, x-half:x+half+1]
            best_d = min_disparity
            best_sad = np.inf

            for d in range(min_disparity, max_disparity + 1):
                rx = x - d
                if rx - half < 0:
                    continue
                right_block = right[y-half:y+half+1, rx-half:rx+half+1]
                sad = np.sum(np.abs(left_block - right_block))

                if sad < best_sad:
                    best_sad = sad
                    best_d = d

            disparity[y, x] = best_d

    return disparity


def disparity_semi_global_matching(left: np.ndarray, right: np.ndarray,
                                    max_disparity: int = 64,
                                    P1: float = 10.0,
                                    P2: float = 120.0,
                                    n_directions: int = 8) -> np.ndarray:
    """
    Compute disparity map using Semi-Global Matching (SGM).

    Simplified implementation with configurable number of scan directions.

    Args:
        left: (H, W) left grayscale image.
        right: (H, W) right grayscale image.
        max_disparity: Maximum disparity.
        P1: Penalty for small disparity changes.
        P2: Penalty for large disparity changes.
        n_directions: Number of scan directions (4 or 8).

    Returns:
        (H, W) disparity map.
    """
    H, W = left.shape
    left = left.astype(np.float64)
    right = right.astype(np.float64)

    # Pixel-wise matching cost (absolute difference)
    cost_volume = np.full((H, W, max_disparity), np.inf)
    for d in range(max_disparity):
        if d == 0:
            cost_volume[:, :, d] = np.abs(left - right)
        elif d < W:
            cost_volume[:, d:, d] = np.abs(left[:, d:] - right[:, :W-d])

    # Direction vectors
    if n_directions == 4:
        directions = [(0, 1), (1, 0), (0, -1), (-1, 0)]
    else:
        directions = [(0, 1), (1, 0), (0, -1), (-1, 0),
                      (1, 1), (1, -1), (-1, 1), (-1, -1)]

    aggregated = np.zeros_like(cost_volume)

    for dy, dx in directions:
        L = np.full_like(cost_volume, np.inf)

        # Determine scan order
        if dy >= 0:
            y_range = range(H)
        else:
            y_range = range(H - 1, -1, -1)
        if dx >= 0:
            x_range = range(W)
        else:
            x_range = range(W - 1, -1, -1)

        for y in y_range:
            for x in x_range:
                py, px = y - dy, x - dx
                if 0 <= py < H and 0 <= px < W:
                    prev_min = L[py, px, :].min()
                    for d in range(max_disparity):
                        c = cost_volume[y, x, d]
                        candidates = [L[py, px, d]]
                        if d > 0:
                            candidates.append(L[py, px, d-1] + P1)
                        if d < max_disparity - 1:
                            candidates.append(L[py, px, d+1] + P1)
                        candidates.append(prev_min + P2)
                        L[y, x, d] = c + min(candidates) - prev_min
                else:
                    L[y, x, :] = cost_volume[y, x, :]

        aggregated += L

    # Winner-take-all
    disparity = np.argmin(aggregated, axis=2).astype(np.float64)
    return disparity


# ============================================================
#  Triangulation
# ============================================================

def triangulate_dlt(P1: np.ndarray, P2: np.ndarray,
                    pts1: np.ndarray, pts2: np.ndarray) -> np.ndarray:
    """
    Triangulate 3D points using Direct Linear Transform (DLT).

    Args:
        P1: (3, 4) projection matrix of camera 1.
        P2: (3, 4) projection matrix of camera 2.
        pts1: (N, 2) points in image 1.
        pts2: (N, 2) points in image 2.

    Returns:
        (N, 3) array of 3D points.
    """
    N = len(pts1)
    points_3d = np.zeros((N, 3))

    for i in range(N):
        x1, y1 = pts1[i]
        x2, y2 = pts2[i]

        A = np.array([
            x1 * P1[2] - P1[0],
            y1 * P1[2] - P1[1],
            x2 * P2[2] - P2[0],
            y2 * P2[2] - P2[1],
        ])

        _, _, Vt = np.linalg.svd(A)
        X = Vt[-1]
        X /= X[3]
        points_3d[i] = X[:3]

    return points_3d


def triangulate_optimal(P1: np.ndarray, P2: np.ndarray,
                         pt1: np.ndarray, pt2: np.ndarray,
                         n_iter: int = 10) -> np.ndarray:
    """
    Optimal triangulation for a single point pair using iterative refinement.

    Minimizes reprojection error using Gauss-Newton.

    Args:
        P1: (3, 4) projection matrix of camera 1.
        P2: (3, 4) projection matrix of camera 2.
        pt1: (2,) point in image 1.
        pt2: (2,) point in image 2.
        n_iter: Number of refinement iterations.

    Returns:
        (3,) 3D point.
    """
    # Initial estimate via DLT
    X = triangulate_dlt(P1, P2, pt1.reshape(1, 2), pt2.reshape(1, 2))[0]

    for _ in range(n_iter):
        X_h = np.append(X, 1.0)

        # Project
        p1 = P1 @ X_h
        p2 = P2 @ X_h

        # Predicted 2D points
        pred1 = p1[:2] / p1[2]
        pred2 = p2[:2] / p2[2]

        # Residuals
        r = np.concatenate([pt1 - pred1, pt2 - pred2])

        # Jacobian
        J = np.zeros((4, 3))
        for k in range(3):
            # Derivative of projection w.r.t. X[k]
            dp1 = np.array([
                (P1[0, k] * p1[2] - P1[2, k] * p1[0]) / (p1[2]**2),
                (P1[1, k] * p1[2] - P1[2, k] * p1[1]) / (p1[2]**2),
            ])
            dp2 = np.array([
                (P2[0, k] * p2[2] - P2[2, k] * p2[0]) / (p2[2]**2),
                (P2[1, k] * p2[2] - P2[2, k] * p2[1]) / (p2[2]**2),
            ])
            J[0:2, k] = -dp1
            J[2:4, k] = -dp2

        # Gauss-Newton update
        JtJ = J.T @ J
        if np.linalg.det(JtJ) < 1e-15:
            break
        delta = np.linalg.solve(JtJ, J.T @ r)
        X += delta

        if np.linalg.norm(delta) < 1e-10:
            break

    return X


# ============================================================
#  Depth Map from Disparity
# ============================================================

def depth_from_disparity(disparity: np.ndarray, focal_length: float,
                          baseline: float,
                          min_disparity: float = 1.0) -> np.ndarray:
    """
    Compute depth map from disparity map.

    depth = focal_length * baseline / disparity

    Args:
        disparity: (H, W) disparity map.
        focal_length: Camera focal length in pixels.
        baseline: Distance between cameras in world units.
        min_disparity: Minimum disparity to avoid division by zero.

    Returns:
        (H, W) depth map in world units.
    """
    safe_disp = np.maximum(disparity, min_disparity)
    depth = focal_length * baseline / safe_disp
    # Set invalid disparities to 0
    depth[disparity < min_disparity] = 0.0
    return depth


def disparity_to_pointcloud(disparity: np.ndarray, K: np.ndarray,
                             baseline: float,
                             min_disparity: float = 1.0) -> np.ndarray:
    """
    Convert disparity map to 3D point cloud.

    Args:
        disparity: (H, W) disparity map.
        K: 3x3 camera intrinsic matrix.
        baseline: Stereo baseline.
        min_disparity: Minimum valid disparity.

    Returns:
        (N, 3) array of 3D points where N is number of valid pixels.
    """
    H, W = disparity.shape
    fx = K[0, 0]
    fy = K[1, 1]
    cx = K[0, 2]
    cy = K[1, 2]

    depth = depth_from_disparity(disparity, fx, baseline, min_disparity)

    points = []
    for y in range(H):
        for x in range(W):
            d = depth[y, x]
            if d > 0:
                X = (x - cx) * d / fx
                Y = (y - cy) * d / fy
                Z = d
                points.append([X, Y, Z])

    return np.array(points) if points else np.zeros((0, 3))


# ============================================================
#  Rectified Stereo Matching Utilities
# ============================================================

def compute_census_transform(image: np.ndarray,
                              window_size: int = 5) -> np.ndarray:
    """
    Compute Census transform of an image.

    Each pixel is encoded as a binary string comparing it to its neighbors.

    Args:
        image: (H, W) grayscale image.
        window_size: Size of comparison window (odd).

    Returns:
        (H, W) array of census bit strings (as integers).
    """
    H, W = image.shape
    half = window_size // 2
    census = np.zeros((H, W), dtype=np.int64)

    for y in range(half, H - half):
        for x in range(half, W - half):
            center = image[y, x]
            bits = 0
            bit_pos = 0
            for dy in range(-half, half + 1):
                for dx in range(-half, half + 1):
                    if dy == 0 and dx == 0:
                        continue
                    if image[y + dy, x + dx] < center:
                        bits |= (1 << bit_pos)
                    bit_pos += 1
            census[y, x] = bits

    return census


def hamming_distance(a: int, b: int) -> int:
    """Compute Hamming distance between two integers."""
    xor = a ^ b
    count = 0
    while xor:
        count += xor & 1
        xor >>= 1
    return count


def disparity_census(left: np.ndarray, right: np.ndarray,
                      max_disparity: int = 64,
                      window_size: int = 5) -> np.ndarray:
    """
    Compute disparity using Census transform matching.

    Args:
        left: (H, W) left grayscale image.
        right: (H, W) right grayscale image.
        max_disparity: Maximum disparity.
        window_size: Census window size.

    Returns:
        (H, W) disparity map.
    """
    census_left = compute_census_transform(left, window_size)
    census_right = compute_census_transform(right, window_size)

    H, W = left.shape
    disparity = np.zeros((H, W), dtype=np.float64)

    for y in range(H):
        for x in range(max_disparity, W):
            best_d = 0
            best_cost = float('inf')
            for d in range(max_disparity):
                if x - d < 0:
                    continue
                cost = hamming_distance(int(census_left[y, x]),
                                        int(census_right[y, x - d]))
                if cost < best_cost:
                    best_cost = cost
                    best_d = d
            disparity[y, x] = best_d

    return disparity


def left_right_consistency_check(disp_left: np.ndarray,
                                  disp_right: np.ndarray,
                                  threshold: float = 1.0) -> np.ndarray:
    """
    Left-right consistency check for disparity maps.

    Args:
        disp_left: (H, W) left disparity map.
        disp_right: (H, W) right disparity map.
        threshold: Maximum allowed inconsistency.

    Returns:
        (H, W) filtered disparity map (invalid pixels set to 0).
    """
    H, W = disp_left.shape
    result = disp_left.copy()

    for y in range(H):
        for x in range(W):
            d = int(round(disp_left[y, x]))
            rx = x - d
            if 0 <= rx < W:
                d_right = disp_right[y, rx]
                if abs(d - d_right) > threshold:
                    result[y, x] = 0
            else:
                result[y, x] = 0

    return result
