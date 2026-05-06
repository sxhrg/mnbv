"""
Robotics Transforms Module

Rotation matrices, quaternions, homogeneous transforms, twists, and related
spatial-math utilities.  Pure NumPy -- no external dependencies.
"""

import numpy as np
from typing import Tuple


# ====================== Elementary Rotation Matrices ======================

def rotx(angle: float) -> np.ndarray:
    """3x3 rotation matrix about the X axis (radians)."""
    c, s = np.cos(angle), np.sin(angle)
    return np.array([
        [1.0, 0.0, 0.0],
        [0.0,  c,  -s ],
        [0.0,  s,   c ],
    ])


def roty(angle: float) -> np.ndarray:
    """3x3 rotation matrix about the Y axis (radians)."""
    c, s = np.cos(angle), np.sin(angle)
    return np.array([
        [ c,  0.0,  s],
        [0.0, 1.0, 0.0],
        [-s,  0.0,  c],
    ])


def rotz(angle: float) -> np.ndarray:
    """3x3 rotation matrix about the Z axis (radians)."""
    c, s = np.cos(angle), np.sin(angle)
    return np.array([
        [ c, -s,  0.0],
        [ s,  c,  0.0],
        [0.0, 0.0, 1.0],
    ])


def rot2d(angle: float) -> np.ndarray:
    """2x2 rotation matrix in the plane (radians)."""
    c, s = np.cos(angle), np.sin(angle)
    return np.array([
        [c, -s],
        [s,  c],
    ])


# ====================== Euler Angles <==> Rotation Matrix ======================

_AXIS_FN = {'x': rotx, 'y': roty, 'z': rotz}


def euler2rot(roll: float, pitch: float, yaw: float,
              convention: str = 'xyz') -> np.ndarray:
    """
    Convert Euler angles to a 3x3 rotation matrix.

    The rotation is applied as R = R_axis3(yaw) @ R_axis2(pitch) @ R_axis1(roll)
    following the *intrinsic* convention for the given axis string.

    Parameters
    ----------
    roll, pitch, yaw : float
        The three Euler angles (radians).
    convention : str
        Three-character axis string, e.g. 'xyz', 'zyx', 'zyz'.

    Returns
    -------
    R : ndarray, shape (3, 3)
    """
    if len(convention) != 3:
        raise ValueError(f"Convention must be 3 characters, got '{convention}'")
    angles = (roll, pitch, yaw)
    R = np.eye(3)
    for ax, ang in zip(convention, angles):
        R = R @ _AXIS_FN[ax.lower()](ang)
    return R


def rot2euler(R: np.ndarray, convention: str = 'xyz') -> Tuple[float, float, float]:
    """
    Extract Euler angles from a 3x3 rotation matrix.

    Parameters
    ----------
    R : ndarray, shape (3, 3)
    convention : str
        'xyz' or 'zyx'.

    Returns
    -------
    roll, pitch, yaw : float  (radians)
    """
    R = np.asarray(R, dtype=float)
    if convention == 'xyz':
        # R = Rx(roll) @ Ry(pitch) @ Rz(yaw)
        sy = -R[2, 0]
        cy = np.sqrt(R[0, 0] ** 2 + R[1, 0] ** 2)
        if cy > 1e-6:
            roll  = np.arctan2(R[2, 1], R[2, 2])
            pitch = np.arctan2(-R[2, 0], cy)
            yaw   = np.arctan2(R[1, 0], R[0, 0])
        else:
            roll  = 0.0
            pitch = np.arctan2(-R[2, 0], cy)
            yaw   = np.arctan2(-R[0, 1], R[1, 1])
        return roll, pitch, yaw

    elif convention == 'zyx':
        # R = Rz(roll) @ Ry(pitch) @ Rx(yaw)
        sp = R[0, 2]
        cp = np.sqrt(R[0, 0] ** 2 + R[0, 1] ** 2)
        if cp > 1e-6:
            roll  = np.arctan2(-R[1, 2], R[2, 2])
            pitch = np.arctan2(R[0, 2], cp)
            yaw   = np.arctan2(-R[0, 1], R[0, 0])
        else:
            roll  = 0.0
            pitch = np.arctan2(R[0, 2], cp)
            yaw   = np.arctan2(R[1, 0], R[1, 1])
        return roll, pitch, yaw

    raise ValueError(f"Unsupported convention: {convention}")


# ====================== Quaternion <==> Rotation Matrix ======================

def quat2rot(q: np.ndarray) -> np.ndarray:
    """
    Quaternion [w, x, y, z] -> 3x3 rotation matrix.

    The quaternion is normalised internally.
    """
    q = np.asarray(q, dtype=float)
    q = q / np.linalg.norm(q)
    w, x, y, z = q

    return np.array([
        [1 - 2*(y*y + z*z),     2*(x*y - w*z),     2*(x*z + w*y)],
        [    2*(x*y + w*z), 1 - 2*(x*x + z*z),     2*(y*z - w*x)],
        [    2*(x*z - w*y),     2*(y*z + w*x), 1 - 2*(x*x + y*y)],
    ])


def rot2quat(R: np.ndarray) -> np.ndarray:
    """
    3x3 rotation matrix -> quaternion [w, x, y, z].

    Uses Shepperd's method for numerical stability.
    """
    R = np.asarray(R, dtype=float)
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
    if q[0] < 0:
        q = -q
    return q


# ====================== Quaternion Algebra ======================

def quat_multiply(q1: np.ndarray, q2: np.ndarray) -> np.ndarray:
    """Hamilton product of two quaternions [w, x, y, z]."""
    w1, x1, y1, z1 = q1
    w2, x2, y2, z2 = q2
    return np.array([
        w1*w2 - x1*x2 - y1*y2 - z1*z2,
        w1*x2 + x1*w2 + y1*z2 - z1*y2,
        w1*y2 - x1*z2 + y1*w2 + z1*x2,
        w1*z2 + x1*y2 - y1*x2 + z1*w2,
    ])


def quat_conjugate(q: np.ndarray) -> np.ndarray:
    """Conjugate of quaternion [w, x, y, z] -> [w, -x, -y, -z]."""
    q = np.asarray(q, dtype=float)
    return np.array([q[0], -q[1], -q[2], -q[3]])


def quat_inverse(q: np.ndarray) -> np.ndarray:
    """Inverse of a quaternion (conjugate / norm^2)."""
    q = np.asarray(q, dtype=float)
    return quat_conjugate(q) / np.dot(q, q)


def quat_slerp(q1: np.ndarray, q2: np.ndarray, t: float) -> np.ndarray:
    """
    Spherical linear interpolation between two unit quaternions.

    Parameters
    ----------
    q1, q2 : array-like, shape (4,)
        Unit quaternions [w, x, y, z].
    t : float
        Interpolation parameter in [0, 1].

    Returns
    -------
    q : ndarray, shape (4,)
    """
    q1 = np.asarray(q1, dtype=float)
    q2 = np.asarray(q2, dtype=float)
    q1 = q1 / np.linalg.norm(q1)
    q2 = q2 / np.linalg.norm(q2)

    dot = np.dot(q1, q2)
    # Ensure shortest path
    if dot < 0.0:
        q2 = -q2
        dot = -dot

    dot = np.clip(dot, -1.0, 1.0)

    if dot > 0.9995:
        # Nearly parallel -- fall back to normalised lerp
        result = q1 + t * (q2 - q1)
        return result / np.linalg.norm(result)

    theta = np.arccos(dot)
    sin_theta = np.sin(theta)
    s1 = np.sin((1.0 - t) * theta) / sin_theta
    s2 = np.sin(t * theta) / sin_theta
    return s1 * q1 + s2 * q2


# ====================== Axis-Angle <==> Rotation Matrix ======================

def axis_angle2rot(axis: np.ndarray, angle: float) -> np.ndarray:
    """
    Rodrigues' formula: axis (unit vector) + angle -> 3x3 rotation matrix.
    """
    axis = np.asarray(axis, dtype=float)
    axis = axis / (np.linalg.norm(axis) + 1e-15)
    K = skew(axis)
    return np.eye(3) + np.sin(angle) * K + (1.0 - np.cos(angle)) * (K @ K)


def rot2axis_angle(R: np.ndarray) -> Tuple[np.ndarray, float]:
    """
    3x3 rotation matrix -> (unit axis, angle).

    Returns axis=[0,0,1], angle=0 for the identity.
    """
    R = np.asarray(R, dtype=float)
    angle = np.arccos(np.clip((np.trace(R) - 1.0) / 2.0, -1.0, 1.0))

    if np.abs(angle) < 1e-8:
        return np.array([0.0, 0.0, 1.0]), 0.0

    if np.abs(angle - np.pi) < 1e-6:
        # 180-degree rotation: axis from the column of (R + I) with largest norm
        B = R + np.eye(3)
        col_norms = np.linalg.norm(B, axis=0)
        idx = np.argmax(col_norms)
        axis = B[:, idx]
        axis = axis / np.linalg.norm(axis)
        return axis, angle

    axis = np.array([
        R[2, 1] - R[1, 2],
        R[0, 2] - R[2, 0],
        R[1, 0] - R[0, 1],
    ]) / (2.0 * np.sin(angle))
    return axis, float(angle)


# ====================== Homogeneous Transforms ======================

def homogeneous(R: np.ndarray, t: np.ndarray) -> np.ndarray:
    """
    Build a 4x4 homogeneous transformation matrix from R (3x3) and t (3,).
    """
    T = np.eye(4)
    T[:3, :3] = np.asarray(R)
    T[:3, 3] = np.asarray(t).ravel()[:3]
    return T


def inv_homogeneous(T: np.ndarray) -> np.ndarray:
    """
    Efficiently invert a 4x4 homogeneous transform using R^T.
    """
    R = T[:3, :3]
    t = T[:3, 3]
    T_inv = np.eye(4)
    T_inv[:3, :3] = R.T
    T_inv[:3, 3] = -R.T @ t
    return T_inv


# ====================== Adjoint Representation ======================

def adjoint(T: np.ndarray) -> np.ndarray:
    """
    6x6 adjoint representation of a 4x4 homogeneous transform.

        [R   0]
        [pR  R]

    where p is the skew-symmetric matrix of the translation.
    """
    R = T[:3, :3]
    p = T[:3, 3]
    Ad = np.zeros((6, 6))
    Ad[:3, :3] = R
    Ad[3:, 3:] = R
    Ad[3:, :3] = skew(p) @ R
    return Ad


# ====================== Twist / Exponential Map ======================

def twist2transform(twist: np.ndarray, theta: float) -> np.ndarray:
    """
    Exponential map (Rodrigues) for a spatial twist.

    Parameters
    ----------
    twist : array-like, shape (6,)
        Twist vector [omega (3), v (3)].
    theta : float
        Joint displacement (angle for revolute, distance for prismatic).

    Returns
    -------
    T : ndarray, shape (4, 4)
    """
    twist = np.asarray(twist, dtype=float)
    omega = twist[:3]
    v = twist[3:]
    omega_norm = np.linalg.norm(omega)

    if omega_norm < 1e-10:
        # Pure translation
        T = np.eye(4)
        T[:3, 3] = v * theta
        return T

    # Normalise
    omega_hat = omega / omega_norm
    v_hat = v / omega_norm
    th = theta * omega_norm

    K = skew(omega_hat)
    R = np.eye(3) + np.sin(th) * K + (1.0 - np.cos(th)) * (K @ K)
    G = np.eye(3) * th + (1.0 - np.cos(th)) * K + (th - np.sin(th)) * (K @ K)
    p = G @ v_hat

    T = np.eye(4)
    T[:3, :3] = R
    T[:3, 3] = p
    return T


# ====================== Skew-Symmetric ======================

def skew(v: np.ndarray) -> np.ndarray:
    """
    Skew-symmetric matrix from a 3-vector.

        [  0  -v2   v1 ]
        [ v2    0  -v0 ]
        [-v1   v0    0 ]
    """
    v = np.asarray(v, dtype=float).ravel()
    return np.array([
        [ 0.0,  -v[2],  v[1]],
        [ v[2],  0.0,  -v[0]],
        [-v[1],  v[0],  0.0 ],
    ])


# ====================== DH Transform (kept for kinematics) ======================

def dh_transform(theta: float, d: float, a: float, alpha: float) -> np.ndarray:
    """
    Standard Denavit-Hartenberg transformation matrix.

    Parameters
    ----------
    theta : float  -- joint angle
    d     : float  -- link offset
    a     : float  -- link length
    alpha : float  -- link twist

    Returns
    -------
    T : ndarray, shape (4, 4)
    """
    ct, st = np.cos(theta), np.sin(theta)
    ca, sa = np.cos(alpha), np.sin(alpha)
    return np.array([
        [ct, -st * ca,  st * sa, a * ct],
        [st,  ct * ca, -ct * sa, a * st],
        [0.0,      sa,       ca,      d],
        [0.0,     0.0,      0.0,    1.0],
    ])


__all__ = [
    'rotx', 'roty', 'rotz', 'rot2d',
    'euler2rot', 'rot2euler',
    'quat2rot', 'rot2quat',
    'quat_multiply', 'quat_conjugate', 'quat_inverse', 'quat_slerp',
    'axis_angle2rot', 'rot2axis_angle',
    'homogeneous', 'inv_homogeneous',
    'adjoint',
    'twist2transform',
    'skew',
    'dh_transform',
]
