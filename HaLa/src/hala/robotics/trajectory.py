"""
Robotics Trajectory Module

Joint-space and Cartesian-space trajectory generation: cubic, quintic,
LSPB/trapezoidal, minimum jerk, bang-bang, S-curve, via-point cubic
spline, and Cartesian linear interpolation with SLERP.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, List


# ====================== Polynomial Helpers ======================

def _cubic_coeffs(q0: float, qf: float, dq0: float, dqf: float,
                  T: float) -> np.ndarray:
    """
    Compute cubic polynomial coefficients for boundary conditions.

    q(t) = a0 + a1*t + a2*t^2 + a3*t^3

    Parameters
    ----------
    q0, qf : float
        Start and end positions.
    dq0, dqf : float
        Start and end velocities.
    T : float
        Duration.

    Returns
    -------
    coeffs : ndarray, shape (4,)
        [a0, a1, a2, a3]
    """
    a0 = q0
    a1 = dq0
    a2 = (3.0 * (qf - q0) / T**2) - (2.0 * dq0 / T) - (dqf / T)
    a3 = (-2.0 * (qf - q0) / T**3) + ((dqf + dq0) / T**2)
    return np.array([a0, a1, a2, a3])


def _quintic_coeffs(q0: float, qf: float, dq0: float, dqf: float,
                    ddq0: float, ddqf: float, T: float) -> np.ndarray:
    """
    Compute quintic polynomial coefficients for boundary conditions.

    q(t) = a0 + a1*t + a2*t^2 + a3*t^3 + a4*t^4 + a5*t^5

    Parameters
    ----------
    q0, qf : float
        Start and end positions.
    dq0, dqf : float
        Start and end velocities.
    ddq0, ddqf : float
        Start and end accelerations.
    T : float
        Duration.

    Returns
    -------
    coeffs : ndarray, shape (6,)
        [a0, a1, a2, a3, a4, a5]
    """
    a0 = q0
    a1 = dq0
    a2 = ddq0 / 2.0
    T2 = T * T
    T3 = T2 * T
    T4 = T3 * T
    T5 = T4 * T
    a3 = (20.0 * (qf - q0) - (8.0 * dqf + 12.0 * dq0) * T -
          (3.0 * ddq0 - ddqf) * T2) / (2.0 * T3)
    a4 = (-30.0 * (qf - q0) + (14.0 * dqf + 16.0 * dq0) * T +
          (3.0 * ddq0 - 2.0 * ddqf) * T2) / (2.0 * T4)
    a5 = (12.0 * (qf - q0) - 6.0 * (dqf + dq0) * T -
          (ddq0 - ddqf) * T2) / (2.0 * T5)
    return np.array([a0, a1, a2, a3, a4, a5])


def _eval_poly(coeffs: np.ndarray, t: float) -> Tuple[float, float, float]:
    """
    Evaluate a polynomial and its first two derivatives at time t.

    Parameters
    ----------
    coeffs : ndarray, shape (m,)
    t : float

    Returns
    -------
    val, dval, ddval : float
    """
    m = len(coeffs)
    val = 0.0
    dval = 0.0
    ddval = 0.0
    for k in range(m):
        val += coeffs[k] * t**k
    for k in range(1, m):
        dval += k * coeffs[k] * t**(k - 1)
    for k in range(2, m):
        ddval += k * (k - 1) * coeffs[k] * t**(k - 2)
    return val, dval, ddval


# ====================== Joint-Space Trajectories ======================

def cubic_trajectory(q0: np.ndarray, qf: np.ndarray, T: float, N: int,
                     dq0: Optional[np.ndarray] = None,
                     dqf: Optional[np.ndarray] = None
                     ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Cubic polynomial trajectory in joint space.

    Parameters
    ----------
    q0 : ndarray, shape (n,)
        Start joint positions.
    qf : ndarray, shape (n,)
        End joint positions.
    T : float
        Total duration (seconds).
    N : int
        Number of trajectory samples.
    dq0 : ndarray, shape (n,), optional
        Start velocities (default zeros).
    dqf : ndarray, shape (n,), optional
        End velocities (default zeros).

    Returns
    -------
    t_vec : ndarray, shape (N,)
    q : ndarray, shape (N, n)
    dq : ndarray, shape (N, n)
    ddq : ndarray, shape (N, n)
    """
    q0 = np.asarray(q0, dtype=float)
    qf = np.asarray(qf, dtype=float)
    n = len(q0)
    if dq0 is None:
        dq0 = np.zeros(n)
    if dqf is None:
        dqf = np.zeros(n)
    t_vec = np.linspace(0.0, T, N)
    q = np.zeros((N, n))
    dq = np.zeros((N, n))
    ddq = np.zeros((N, n))
    for j in range(n):
        coeffs = _cubic_coeffs(q0[j], qf[j], dq0[j], dqf[j], T)
        for i, t in enumerate(t_vec):
            q[i, j], dq[i, j], ddq[i, j] = _eval_poly(coeffs, t)
    return t_vec, q, dq, ddq


def quintic_trajectory(q0: np.ndarray, qf: np.ndarray, T: float, N: int,
                       dq0: Optional[np.ndarray] = None,
                       dqf: Optional[np.ndarray] = None,
                       ddq0: Optional[np.ndarray] = None,
                       ddqf: Optional[np.ndarray] = None
                       ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Quintic polynomial trajectory in joint space.

    Ensures continuous position, velocity, and acceleration at boundaries.

    Parameters
    ----------
    q0, qf : ndarray, shape (n,)
        Start and end joint positions.
    T : float
        Duration.
    N : int
        Number of samples.
    dq0, dqf : ndarray, optional
        Boundary velocities (default zeros).
    ddq0, ddqf : ndarray, optional
        Boundary accelerations (default zeros).

    Returns
    -------
    t_vec, q, dq, ddq
    """
    q0 = np.asarray(q0, dtype=float)
    qf = np.asarray(qf, dtype=float)
    n = len(q0)
    if dq0 is None:
        dq0 = np.zeros(n)
    if dqf is None:
        dqf = np.zeros(n)
    if ddq0 is None:
        ddq0 = np.zeros(n)
    if ddqf is None:
        ddqf = np.zeros(n)
    t_vec = np.linspace(0.0, T, N)
    q = np.zeros((N, n))
    dq = np.zeros((N, n))
    ddq = np.zeros((N, n))
    for j in range(n):
        coeffs = _quintic_coeffs(q0[j], qf[j], dq0[j], dqf[j],
                                 ddq0[j], ddqf[j], T)
        for i, t in enumerate(t_vec):
            q[i, j], dq[i, j], ddq[i, j] = _eval_poly(coeffs, t)
    return t_vec, q, dq, ddq


def lspb_trajectory(q0: np.ndarray, qf: np.ndarray, T: float, N: int,
                    v_max: Optional[np.ndarray] = None
                    ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Linear Segment with Parabolic Blends (trapezoidal velocity profile).

    Three phases per joint: acceleration, constant velocity, deceleration.

    Parameters
    ----------
    q0, qf : ndarray, shape (n,)
    T : float
        Total duration.
    N : int
        Number of samples.
    v_max : ndarray, shape (n,), optional
        Maximum velocity per joint.  If None, uses 1.5 * (qf-q0)/T.

    Returns
    -------
    t_vec, q, dq, ddq
    """
    q0 = np.asarray(q0, dtype=float)
    qf = np.asarray(qf, dtype=float)
    n = len(q0)
    delta = qf - q0
    if v_max is None:
        v_max = 1.5 * delta / T
    t_vec = np.linspace(0.0, T, N)
    q = np.zeros((N, n))
    dq = np.zeros((N, n))
    ddq = np.zeros((N, n))
    for j in range(n):
        V = v_max[j]
        if abs(V) < 1e-12:
            q[:, j] = q0[j]
            continue
        # Blend time from: delta = V*(T - tb)  and  V = a*tb
        # => tb = (q0j + V*T - qfj) / V  simplified:
        tb = (q0[j] - qf[j] + V * T) / V
        if tb < 0 or tb > T:
            # Fallback: use cubic
            coeffs = _cubic_coeffs(q0[j], qf[j], 0.0, 0.0, T)
            for i, t in enumerate(t_vec):
                q[i, j], dq[i, j], ddq[i, j] = _eval_poly(coeffs, t)
            continue
        a = V / tb  # acceleration magnitude
        for i, t in enumerate(t_vec):
            if t <= tb:
                # Parabolic blend (acceleration phase)
                q[i, j] = q0[j] + 0.5 * a * t * t
                dq[i, j] = a * t
                ddq[i, j] = a
            elif t <= T - tb:
                # Linear phase
                q[i, j] = q0[j] + 0.5 * a * tb * tb + V * (t - tb)
                dq[i, j] = V
                ddq[i, j] = 0.0
            else:
                # Deceleration phase
                tau = T - t
                q[i, j] = qf[j] - 0.5 * a * tau * tau
                dq[i, j] = a * tau
                ddq[i, j] = -a
    return t_vec, q, dq, ddq


def minimum_jerk_trajectory(q0: np.ndarray, qf: np.ndarray, T: float, N: int
                            ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Minimum-jerk (5th order) trajectory.

    Minimises integral of jerk^2.  Boundary conditions: zero velocity,
    acceleration, and jerk at start and end.

    The normalised basis function is:
        s(tau) = 10*tau^3 - 15*tau^4 + 6*tau^5   where tau = t/T

    Parameters
    ----------
    q0, qf : ndarray, shape (n,)
    T : float
    N : int

    Returns
    -------
    t_vec, q, dq, ddq
    """
    q0 = np.asarray(q0, dtype=float)
    qf = np.asarray(qf, dtype=float)
    n = len(q0)
    delta = qf - q0
    t_vec = np.linspace(0.0, T, N)
    q = np.zeros((N, n))
    dq = np.zeros((N, n))
    ddq = np.zeros((N, n))
    for i, t in enumerate(t_vec):
        tau = t / T if T > 0 else 0.0
        tau2 = tau * tau
        tau3 = tau2 * tau
        tau4 = tau3 * tau
        tau5 = tau4 * tau
        s = 10.0 * tau3 - 15.0 * tau4 + 6.0 * tau5
        ds = (30.0 * tau2 - 60.0 * tau3 + 30.0 * tau4) / T
        dds = (60.0 * tau - 180.0 * tau2 + 120.0 * tau3) / (T * T)
        q[i] = q0 + delta * s
        dq[i] = delta * ds
        ddq[i] = delta * dds
    return t_vec, q, dq, ddq


def bang_bang_trajectory(q0: np.ndarray, qf: np.ndarray, T: float, N: int,
                         a_max: Optional[np.ndarray] = None
                         ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Bang-bang (time-optimal) trajectory with maximum acceleration.

    Two phases: accelerate for T/2, decelerate for T/2.

    Parameters
    ----------
    q0, qf : ndarray, shape (n,)
    T : float
    N : int
    a_max : ndarray, optional
        Maximum acceleration per joint.  If None, computed from displacement.

    Returns
    -------
    t_vec, q, dq, ddq
    """
    q0 = np.asarray(q0, dtype=float)
    qf = np.asarray(qf, dtype=float)
    n = len(q0)
    delta = qf - q0
    if a_max is None:
        # a_max such that displacement = 0.5*a*(T/2)^2 * 2 = a*T^2/4
        a_max = 4.0 * delta / (T * T)
    t_vec = np.linspace(0.0, T, N)
    q = np.zeros((N, n))
    dq = np.zeros((N, n))
    ddq = np.zeros((N, n))
    t_switch = T / 2.0
    for j in range(n):
        a = a_max[j]
        for i, t in enumerate(t_vec):
            if t <= t_switch:
                q[i, j] = q0[j] + 0.5 * a * t * t
                dq[i, j] = a * t
                ddq[i, j] = a
            else:
                dt = t - t_switch
                v_peak = a * t_switch
                q_mid = q0[j] + 0.5 * a * t_switch * t_switch
                q[i, j] = q_mid + v_peak * dt - 0.5 * a * dt * dt
                dq[i, j] = v_peak - a * dt
                ddq[i, j] = -a
    return t_vec, q, dq, ddq


def s_curve_trajectory(q0: np.ndarray, qf: np.ndarray, T: float, N: int
                       ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    S-curve (7th-degree polynomial) trajectory for smooth jerk profile.

    Uses a 7th-degree polynomial that ensures zero velocity, acceleration,
    and jerk at both endpoints:

        s(tau) = 35*tau^4 - 84*tau^5 + 70*tau^6 - 20*tau^7

    where tau = t/T.

    Parameters
    ----------
    q0, qf : ndarray, shape (n,)
    T : float
    N : int

    Returns
    -------
    t_vec, q, dq, ddq
    """
    q0 = np.asarray(q0, dtype=float)
    qf = np.asarray(qf, dtype=float)
    n = len(q0)
    delta = qf - q0
    t_vec = np.linspace(0.0, T, N)
    q = np.zeros((N, n))
    dq = np.zeros((N, n))
    ddq = np.zeros((N, n))
    for i, t in enumerate(t_vec):
        tau = t / T if T > 0 else 0.0
        tau2 = tau * tau
        tau3 = tau2 * tau
        tau4 = tau3 * tau
        tau5 = tau4 * tau
        tau6 = tau5 * tau
        tau7 = tau6 * tau
        s = 35.0 * tau4 - 84.0 * tau5 + 70.0 * tau6 - 20.0 * tau7
        ds = (140.0 * tau3 - 420.0 * tau4 + 420.0 * tau5 - 140.0 * tau6) / T
        dds = (420.0 * tau2 - 1680.0 * tau3 + 2100.0 * tau4 - 840.0 * tau5) / (T * T)
        q[i] = q0 + delta * s
        dq[i] = delta * ds
        ddq[i] = delta * dds
    return t_vec, q, dq, ddq


def cubic_spline_via_points(via_points: np.ndarray, times: np.ndarray,
                            N_per_seg: int = 50
                            ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Natural cubic spline through multiple via-points in joint space.

    Computes a C2-continuous cubic spline passing through each via-point
    at the specified times.  Uses the natural spline condition (zero
    second derivative at endpoints).

    Parameters
    ----------
    via_points : ndarray, shape (m, n)
        m via-points, each with n joint values.
    times : ndarray, shape (m,)
        Time instants for each via-point.
    N_per_seg : int
        Samples per segment.

    Returns
    -------
    t_vec : ndarray, shape ((m-1)*N_per_seg,)
    q : ndarray, shape ((m-1)*N_per_seg, n)
    dq : ndarray, shape ((m-1)*N_per_seg, n)
    ddq : ndarray, shape ((m-1)*N_per_seg, n)
    """
    via_points = np.asarray(via_points, dtype=float)
    times = np.asarray(times, dtype=float)
    m, n_joints = via_points.shape
    n_seg = m - 1
    total = n_seg * N_per_seg
    t_all = np.zeros(total)
    q_all = np.zeros((total, n_joints))
    dq_all = np.zeros((total, n_joints))
    ddq_all = np.zeros((total, n_joints))

    for j in range(n_joints):
        # Solve for spline coefficients using tridiagonal system
        h = np.diff(times)
        y = via_points[:, j]
        # Build tridiagonal system for second derivatives (natural spline)
        # A * sigma = b  where sigma[i] = q''(t_i)
        A_diag = np.zeros(m)
        A_upper = np.zeros(m - 1)
        A_lower = np.zeros(m - 1)
        b = np.zeros(m)
        # Natural BC: sigma[0] = sigma[-1] = 0
        A_diag[0] = 1.0
        A_diag[-1] = 1.0
        b[0] = 0.0
        b[-1] = 0.0
        for k in range(1, m - 1):
            A_lower[k - 1] = h[k - 1]
            A_diag[k] = 2.0 * (h[k - 1] + h[k])
            A_upper[k] = h[k]
            b[k] = 6.0 * ((y[k + 1] - y[k]) / h[k] - (y[k] - y[k - 1]) / h[k - 1])
        # Thomas algorithm for tridiagonal solve
        sigma = _tridiag_solve(A_lower, A_diag, A_upper, b)
        # Evaluate each segment
        for seg in range(n_seg):
            t0 = times[seg]
            t1 = times[seg + 1]
            hi = h[seg]
            t_seg = np.linspace(t0, t1, N_per_seg, endpoint=(seg == n_seg - 1))
            idx_start = seg * N_per_seg
            for ii, t in enumerate(t_seg):
                dt = t - t0
                dt1 = t1 - t
                # Cubic spline evaluation
                A_val = dt1 / hi
                B_val = dt / hi
                q_val = (A_val * y[seg] + B_val * y[seg + 1] +
                         ((A_val**3 - A_val) * sigma[seg] +
                          (B_val**3 - B_val) * sigma[seg + 1]) * hi**2 / 6.0)
                dq_val = ((y[seg + 1] - y[seg]) / hi -
                          (3.0 * A_val**2 - 1.0) * hi * sigma[seg] / 6.0 +
                          (3.0 * B_val**2 - 1.0) * hi * sigma[seg + 1] / 6.0)
                ddq_val = A_val * sigma[seg] + B_val * sigma[seg + 1]
                idx = idx_start + ii
                t_all[idx] = t
                q_all[idx, j] = q_val
                dq_all[idx, j] = dq_val
                ddq_all[idx, j] = ddq_val
    return t_all, q_all, dq_all, ddq_all


def _tridiag_solve(lower: np.ndarray, diag: np.ndarray,
                   upper: np.ndarray, rhs: np.ndarray) -> np.ndarray:
    """
    Solve a tridiagonal system using the Thomas algorithm.

    Parameters
    ----------
    lower : ndarray, shape (n-1,)
        Sub-diagonal.
    diag : ndarray, shape (n,)
        Main diagonal.
    upper : ndarray, shape (n-1,)
        Super-diagonal.
    rhs : ndarray, shape (n,)
        Right-hand side.

    Returns
    -------
    x : ndarray, shape (n,)
    """
    n = len(diag)
    c = np.copy(upper).astype(float)
    d = np.copy(rhs).astype(float)
    a = np.copy(lower).astype(float)
    b = np.copy(diag).astype(float)
    # Forward sweep
    for i in range(1, n):
        if abs(b[i - 1]) < 1e-30:
            continue
        w = a[i - 1] / b[i - 1]
        b[i] -= w * c[i - 1]
        d[i] -= w * d[i - 1]
    # Back substitution
    x = np.zeros(n)
    if abs(b[-1]) > 1e-30:
        x[-1] = d[-1] / b[-1]
    for i in range(n - 2, -1, -1):
        if abs(b[i]) > 1e-30:
            x[i] = (d[i] - c[i] * x[i + 1]) / b[i]
    return x


# ====================== Cartesian-Space Trajectories ======================

def _quat_from_rot(R: np.ndarray) -> np.ndarray:
    """Extract unit quaternion [w, x, y, z] from 3x3 rotation matrix."""
    tr = np.trace(R)
    if tr > 0:
        s = 2.0 * np.sqrt(tr + 1.0)
        w = 0.25 * s
        x = (R[2, 1] - R[1, 2]) / s
        y = (R[0, 2] - R[2, 0]) / s
        z = (R[1, 0] - R[0, 1]) / s
    elif R[0, 0] > R[1, 1] and R[0, 0] > R[2, 2]:
        s = 2.0 * np.sqrt(1.0 + R[0, 0] - R[1, 1] - R[2, 2])
        w = (R[2, 1] - R[1, 2]) / s
        x = 0.25 * s
        y = (R[0, 1] + R[1, 0]) / s
        z = (R[0, 2] + R[2, 0]) / s
    elif R[1, 1] > R[2, 2]:
        s = 2.0 * np.sqrt(1.0 + R[1, 1] - R[0, 0] - R[2, 2])
        w = (R[0, 2] - R[2, 0]) / s
        x = (R[0, 1] + R[1, 0]) / s
        y = 0.25 * s
        z = (R[1, 2] + R[2, 1]) / s
    else:
        s = 2.0 * np.sqrt(1.0 + R[2, 2] - R[0, 0] - R[1, 1])
        w = (R[1, 0] - R[0, 1]) / s
        x = (R[0, 2] + R[2, 0]) / s
        y = (R[1, 2] + R[2, 1]) / s
        z = 0.25 * s
    q = np.array([w, x, y, z])
    return q / np.linalg.norm(q)


def _rot_from_quat(q: np.ndarray) -> np.ndarray:
    """Convert unit quaternion [w, x, y, z] to 3x3 rotation matrix."""
    w, x, y, z = q
    R = np.array([
        [1 - 2*(y*y + z*z), 2*(x*y - w*z),     2*(x*z + w*y)],
        [2*(x*y + w*z),     1 - 2*(x*x + z*z), 2*(y*z - w*x)],
        [2*(x*z - w*y),     2*(y*z + w*x),     1 - 2*(x*x + y*y)]
    ])
    return R


def _quat_slerp(q1: np.ndarray, q2: np.ndarray, t: float) -> np.ndarray:
    """
    Spherical linear interpolation between two unit quaternions.

    Parameters
    ----------
    q1, q2 : ndarray, shape (4,)
        Unit quaternions [w, x, y, z].
    t : float
        Interpolation parameter in [0, 1].

    Returns
    -------
    q : ndarray, shape (4,)
    """
    dot = np.dot(q1, q2)
    # Ensure shortest path
    if dot < 0.0:
        q2 = -q2
        dot = -dot
    dot = np.clip(dot, -1.0, 1.0)
    if dot > 0.9995:
        # Linear interpolation for nearly identical quaternions
        result = q1 + t * (q2 - q1)
        return result / np.linalg.norm(result)
    theta = np.arccos(dot)
    sin_theta = np.sin(theta)
    a = np.sin((1.0 - t) * theta) / sin_theta
    b = np.sin(t * theta) / sin_theta
    result = a * q1 + b * q2
    return result / np.linalg.norm(result)


def cartesian_linear_trajectory(p0: np.ndarray, pf: np.ndarray,
                                R0: np.ndarray, Rf: np.ndarray,
                                T: float, N: int
                                ) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Cartesian linear interpolation with SLERP for orientation.

    Linearly interpolates position while using spherical linear
    interpolation (SLERP) for the rotation component.

    Parameters
    ----------
    p0 : ndarray, shape (3,)
        Start position.
    pf : ndarray, shape (3,)
        End position.
    R0 : ndarray, shape (3, 3)
        Start rotation matrix.
    Rf : ndarray, shape (3, 3)
        End rotation matrix.
    T : float
        Duration.
    N : int
        Number of samples.

    Returns
    -------
    t_vec : ndarray, shape (N,)
    positions : ndarray, shape (N, 3)
    rotations : ndarray, shape (N, 3, 3)
    """
    t_vec = np.linspace(0.0, T, N)
    positions = np.zeros((N, 3))
    rotations = np.zeros((N, 3, 3))
    q0 = _quat_from_rot(R0)
    qf = _quat_from_rot(Rf)
    dp = pf - p0
    for i, t in enumerate(t_vec):
        s = t / T if T > 0 else 0.0
        positions[i] = p0 + s * dp
        qi = _quat_slerp(q0, qf, s)
        rotations[i] = _rot_from_quat(qi)
    return t_vec, positions, rotations


def cartesian_slerp_trajectory(p0: np.ndarray, pf: np.ndarray,
                               R0: np.ndarray, Rf: np.ndarray,
                               T: float, N: int,
                               profile: str = "quintic"
                               ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Cartesian trajectory with smooth velocity profile and SLERP.

    Uses a smooth scalar profile (minimum-jerk or quintic) to parameterise
    both position and orientation interpolation.

    Parameters
    ----------
    p0, pf : ndarray, shape (3,)
        Start and end positions.
    R0, Rf : ndarray, shape (3, 3)
        Start and end rotation matrices.
    T : float
        Duration.
    N : int
        Number of samples.
    profile : str
        Scalar profile type: 'quintic', 'min_jerk', 'cubic', 'lspb'.

    Returns
    -------
    t_vec : ndarray, shape (N,)
    positions : ndarray, shape (N, 3)
    velocities : ndarray, shape (N, 3)
        Linear velocity of the end-effector.
    rotations : ndarray, shape (N, 3, 3)
    """
    t_vec = np.linspace(0.0, T, N)
    positions = np.zeros((N, 3))
    velocities = np.zeros((N, 3))
    rotations = np.zeros((N, 3, 3))
    q0 = _quat_from_rot(R0)
    qf = _quat_from_rot(Rf)
    dp = pf - p0
    for i, t in enumerate(t_vec):
        tau = t / T if T > 0 else 0.0
        if profile == "quintic":
            tau2 = tau * tau
            tau3 = tau2 * tau
            s = 10.0 * tau3 - 15.0 * tau3 * tau + 6.0 * tau3 * tau2
            ds = (30.0 * tau2 - 60.0 * tau3 + 30.0 * tau2 * tau2) / T
        elif profile == "min_jerk":
            tau2 = tau * tau
            tau3 = tau2 * tau
            s = 10.0 * tau3 - 15.0 * tau3 * tau + 6.0 * tau3 * tau2
            ds = (30.0 * tau2 - 60.0 * tau3 + 30.0 * tau2 * tau2) / T
        elif profile == "cubic":
            s = 3.0 * tau * tau - 2.0 * tau * tau * tau
            ds = (6.0 * tau - 6.0 * tau * tau) / T
        elif profile == "lspb":
            # Simplified LSPB scalar: use parabolic blends
            tb = 0.25  # blend fraction
            if tau <= tb:
                s = 2.0 * tau * tau / (4.0 * tb * (1.0 - tb))
                ds = 4.0 * tau / (4.0 * tb * (1.0 - tb)) / T
            elif tau <= 1.0 - tb:
                s = (2.0 * tau - tb) / (2.0 * (1.0 - tb))
                ds = 1.0 / ((1.0 - tb) * T)
            else:
                tau_r = 1.0 - tau
                s = 1.0 - 2.0 * tau_r * tau_r / (4.0 * tb * (1.0 - tb))
                ds = 4.0 * tau_r / (4.0 * tb * (1.0 - tb)) / T
        else:
            s = tau
            ds = 1.0 / T if T > 0 else 0.0
        positions[i] = p0 + s * dp
        velocities[i] = ds * dp
        qi = _quat_slerp(q0, qf, s)
        rotations[i] = _rot_from_quat(qi)
    return t_vec, positions, velocities, rotations


# ====================== Constrained & Multi-Segment ======================

def constrained_trajectory(q0: np.ndarray, qf: np.ndarray, T: float, N: int,
                           v_lim: Optional[np.ndarray] = None,
                           a_lim: Optional[np.ndarray] = None,
                           method: str = "lspb"
                           ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Trajectory generation with velocity and acceleration constraints.

    Adjusts the trajectory profile to respect per-joint velocity and
    acceleration limits.  If the requested duration T is too short,
    it is automatically extended.

    Parameters
    ----------
    q0, qf : ndarray, shape (n,)
    T : float
        Desired duration.
    N : int
    v_lim : ndarray, shape (n,), optional
        Maximum absolute velocity per joint.
    a_lim : ndarray, shape (n,), optional
        Maximum absolute acceleration per joint.
    method : str
        'lspb' or 'scurve'.

    Returns
    -------
    t_vec, q, dq, ddq
    """
    q0 = np.asarray(q0, dtype=float)
    qf = np.asarray(qf, dtype=float)
    n = len(q0)
    delta = np.abs(qf - q0)
    # Compute minimum time per joint
    T_min = T
    if v_lim is not None:
        v_lim = np.asarray(v_lim, dtype=float)
        for j in range(n):
            if v_lim[j] > 0 and delta[j] > 0:
                T_v = 1.5 * delta[j] / v_lim[j]  # LSPB needs 1.5x
                T_min = max(T_min, T_v)
    if a_lim is not None:
        a_lim = np.asarray(a_lim, dtype=float)
        for j in range(n):
            if a_lim[j] > 0 and delta[j] > 0:
                T_a = 2.0 * np.sqrt(delta[j] / a_lim[j])
                T_min = max(T_min, T_a)
    T_use = max(T, T_min)
    if method == "scurve":
        return s_curve_trajectory(q0, qf, T_use, N)
    else:
        v_max = None
        if v_lim is not None:
            v_max = np.sign(qf - q0) * v_lim
        return lspb_trajectory(q0, qf, T_use, N, v_max=v_max)


def multi_segment_trajectory(waypoints: np.ndarray,
                             durations: np.ndarray,
                             N_per_seg: int = 50,
                             method: str = "quintic"
                             ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Multi-segment trajectory through a sequence of waypoints.

    Each segment uses the specified method.  Velocity continuity is
    enforced at interior waypoints using a heuristic: the velocity at
    an interior point is the average of the chords on either side.

    Parameters
    ----------
    waypoints : ndarray, shape (m, n)
        m waypoints with n joints each.
    durations : ndarray, shape (m-1,)
        Duration of each segment.
    N_per_seg : int
        Samples per segment.
    method : str
        'cubic', 'quintic', or 'min_jerk'.

    Returns
    -------
    t_vec, q, dq, ddq
    """
    waypoints = np.asarray(waypoints, dtype=float)
    durations = np.asarray(durations, dtype=float)
    m, n = waypoints.shape
    n_seg = m - 1
    # Compute interior velocities (heuristic: average of adjacent chords)
    vels = np.zeros((m, n))
    for k in range(1, m - 1):
        chord_prev = (waypoints[k] - waypoints[k - 1]) / durations[k - 1]
        chord_next = (waypoints[k + 1] - waypoints[k]) / durations[k]
        # Use average only if same sign, else zero (direction change)
        for j in range(n):
            if chord_prev[j] * chord_next[j] > 0:
                vels[k, j] = 0.5 * (chord_prev[j] + chord_next[j])
            else:
                vels[k, j] = 0.0
    # Generate each segment
    t_list = []
    q_list = []
    dq_list = []
    ddq_list = []
    t_offset = 0.0
    for seg in range(n_seg):
        q_s = waypoints[seg]
        q_e = waypoints[seg + 1]
        T_seg = durations[seg]
        dq_s = vels[seg]
        dq_e = vels[seg + 1]
        if method == "cubic":
            t_seg, q_seg, dq_seg, ddq_seg = cubic_trajectory(
                q_s, q_e, T_seg, N_per_seg, dq0=dq_s, dqf=dq_e)
        elif method == "quintic":
            t_seg, q_seg, dq_seg, ddq_seg = quintic_trajectory(
                q_s, q_e, T_seg, N_per_seg, dq0=dq_s, dqf=dq_e)
        else:
            t_seg, q_seg, dq_seg, ddq_seg = minimum_jerk_trajectory(
                q_s, q_e, T_seg, N_per_seg)
        t_list.append(t_seg + t_offset)
        q_list.append(q_seg)
        dq_list.append(dq_seg)
        ddq_list.append(ddq_seg)
        t_offset += T_seg
    return (np.concatenate(t_list), np.vstack(q_list),
            np.vstack(dq_list), np.vstack(ddq_list))


# ====================== Trajectory Utilities ======================

def trajectory_duration_from_limits(q0: np.ndarray, qf: np.ndarray,
                                    v_max: np.ndarray,
                                    a_max: np.ndarray) -> float:
    """
    Compute minimum trajectory duration given velocity and acceleration limits.

    Uses the trapezoidal profile constraint:
        T >= max_j( max(1.5*|dq_j|/v_max_j, 2*sqrt(|dq_j|/a_max_j)) )

    Parameters
    ----------
    q0, qf : ndarray, shape (n,)
    v_max : ndarray, shape (n,)
        Per-joint velocity limits (positive).
    a_max : ndarray, shape (n,)
        Per-joint acceleration limits (positive).

    Returns
    -------
    T_min : float
    """
    delta = np.abs(np.asarray(qf) - np.asarray(q0))
    v_max = np.asarray(v_max, dtype=float)
    a_max = np.asarray(a_max, dtype=float)
    T_min = 0.0
    for j in range(len(delta)):
        if delta[j] < 1e-12:
            continue
        T_v = 1.5 * delta[j] / v_max[j] if v_max[j] > 0 else 0.0
        T_a = 2.0 * np.sqrt(delta[j] / a_max[j]) if a_max[j] > 0 else 0.0
        T_min = max(T_min, T_v, T_a)
    return T_min


def resample_trajectory(t_vec: np.ndarray, q: np.ndarray,
                        N_new: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    Resample a trajectory to a different number of points using linear interpolation.

    Parameters
    ----------
    t_vec : ndarray, shape (N,)
    q : ndarray, shape (N, n)
    N_new : int

    Returns
    -------
    t_new : ndarray, shape (N_new,)
    q_new : ndarray, shape (N_new, n)
    """
    t_new = np.linspace(t_vec[0], t_vec[-1], N_new)
    n = q.shape[1]
    q_new = np.zeros((N_new, n))
    for j in range(n):
        q_new[:, j] = np.interp(t_new, t_vec, q[:, j])
    return t_new, q_new


def blend_trajectories(t1: np.ndarray, q1: np.ndarray,
                       t2: np.ndarray, q2: np.ndarray,
                       blend_duration: float
                       ) -> Tuple[np.ndarray, np.ndarray]:
    """
    Blend two trajectories with a smooth transition region.

    The first trajectory is followed until (t_switch - blend_duration/2),
    then a cosine blend transitions to the second trajectory.

    Parameters
    ----------
    t1 : ndarray, shape (N1,)
    q1 : ndarray, shape (N1, n)
    t2 : ndarray, shape (N2,)
    q2 : ndarray, shape (N2, n)
    blend_duration : float

    Returns
    -------
    t_out : ndarray
    q_out : ndarray
    """
    t_switch = t1[-1]
    t_blend_start = t_switch - blend_duration / 2.0
    t_blend_end = t_switch + blend_duration / 2.0
    # Shift t2 to start at t_switch
    t2_shifted = t2 - t2[0] + t_switch
    # Combine time vectors
    mask1 = t1 < t_blend_start
    mask_blend = (t1 >= t_blend_start) & (t1 <= t_blend_end)
    mask2 = t2_shifted > t_blend_end
    t_parts = [t1[mask1]]
    q_parts = [q1[mask1]]
    # Blend region: use t1 time points in the blend zone
    blend_t = t1[mask_blend]
    if len(blend_t) > 0:
        n = q1.shape[1]
        q_blend = np.zeros((len(blend_t), n))
        for i, t in enumerate(blend_t):
            alpha = 0.5 * (1.0 - np.cos(np.pi * (t - t_blend_start) / blend_duration))
            q1_val = np.array([np.interp(t, t1, q1[:, j]) for j in range(n)])
            q2_val = np.array([np.interp(t, t2_shifted, q2[:, j]) for j in range(n)])
            q_blend[i] = (1.0 - alpha) * q1_val + alpha * q2_val
        t_parts.append(blend_t)
        q_parts.append(q_blend)
    if np.any(mask2):
        t_parts.append(t2_shifted[mask2])
        q_parts.append(q2[mask2])
    return np.concatenate(t_parts), np.vstack(q_parts)


def compute_path_length(q: np.ndarray) -> float:
    """
    Compute the total path length of a joint-space trajectory.

    Parameters
    ----------
    q : ndarray, shape (N, n)

    Returns
    -------
    length : float
        Sum of Euclidean distances between consecutive samples.
    """
    diffs = np.diff(q, axis=0)
    return float(np.sum(np.sqrt(np.sum(diffs**2, axis=1))))


def compute_smoothness(ddq: np.ndarray, dt: float) -> float:
    """
    Compute a smoothness metric (integrated squared jerk) of a trajectory.

    Lower values indicate smoother trajectories.

    Parameters
    ----------
    ddq : ndarray, shape (N, n)
        Acceleration trajectory.
    dt : float
        Time step between samples.

    Returns
    -------
    smoothness : float
    """
    if ddq.shape[0] < 2:
        return 0.0
    jerk = np.diff(ddq, axis=0) / dt
    return float(np.sum(jerk**2) * dt)


def check_limits(q: np.ndarray, dq: np.ndarray, ddq: np.ndarray,
                 q_lim: Optional[np.ndarray] = None,
                 v_lim: Optional[np.ndarray] = None,
                 a_lim: Optional[np.ndarray] = None
                 ) -> dict:
    """
    Check if a trajectory respects joint position, velocity, and acceleration limits.

    Parameters
    ----------
    q : ndarray, shape (N, n)
    dq : ndarray, shape (N, n)
    ddq : ndarray, shape (N, n)
    q_lim : ndarray, shape (n, 2), optional
        [min, max] position limits per joint.
    v_lim : ndarray, shape (n,), optional
        Maximum absolute velocity per joint.
    a_lim : ndarray, shape (n,), optional
        Maximum absolute acceleration per joint.

    Returns
    -------
    result : dict
        Keys: 'position_ok', 'velocity_ok', 'acceleration_ok', 'all_ok',
        'position_violations', 'velocity_violations', 'acceleration_violations'.
    """
    n = q.shape[1]
    result = {
        'position_ok': True,
        'velocity_ok': True,
        'acceleration_ok': True,
        'position_violations': [],
        'velocity_violations': [],
        'acceleration_violations': [],
    }
    if q_lim is not None:
        q_lim = np.asarray(q_lim)
        for j in range(n):
            q_min_val = np.min(q[:, j])
            q_max_val = np.max(q[:, j])
            if q_min_val < q_lim[j, 0] or q_max_val > q_lim[j, 1]:
                result['position_ok'] = False
                result['position_violations'].append(j)
    if v_lim is not None:
        v_lim = np.asarray(v_lim)
        for j in range(n):
            if np.max(np.abs(dq[:, j])) > v_lim[j]:
                result['velocity_ok'] = False
                result['velocity_violations'].append(j)
    if a_lim is not None:
        a_lim = np.asarray(a_lim)
        for j in range(n):
            if np.max(np.abs(ddq[:, j])) > a_lim[j]:
                result['acceleration_ok'] = False
                result['acceleration_violations'].append(j)
    result['all_ok'] = (result['position_ok'] and result['velocity_ok']
                        and result['acceleration_ok'])
    return result


# ====================== Module Exports ======================

__all__ = [
    # Polynomial helpers
    '_cubic_coeffs', '_quintic_coeffs', '_eval_poly',
    # Joint-space trajectories
    'cubic_trajectory', 'quintic_trajectory', 'lspb_trajectory',
    'minimum_jerk_trajectory', 'bang_bang_trajectory', 's_curve_trajectory',
    'cubic_spline_via_points',
    # Cartesian-space trajectories
    'cartesian_linear_trajectory', 'cartesian_slerp_trajectory',
    # Constrained & multi-segment
    'constrained_trajectory', 'multi_segment_trajectory',
    # Utilities
    'trajectory_duration_from_limits', 'resample_trajectory',
    'blend_trajectories', 'compute_path_length', 'compute_smoothness',
    'check_limits',
]
