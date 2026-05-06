"""
Robotics Kinematics Module

Serial-chain robot manipulator: forward/inverse kinematics, Jacobian,
manipulability, velocity kinematics, singularity analysis, workspace
computation, and redundancy resolution.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, List, Dict

from hala.robotics.transforms import dh_transform, inv_homogeneous, skew


# ====================== DH Parameter Representation ======================

class DHParameter:
    """
    Denavit-Hartenberg parameter for a single joint.

    Parameters
    ----------
    a : float
        Link length (distance along x_{i} from z_{i-1} to z_{i}).
    alpha : float
        Link twist (angle about x_{i} from z_{i-1} to z_{i}).
    d : float
        Link offset (distance along z_{i-1} from x_{i-1} to x_{i}).
    theta_offset : float
        Joint angle offset.
    joint_type : str
        'revolute' or 'prismatic'.
    """

    __slots__ = ('a', 'alpha', 'd', 'theta_offset', 'joint_type')

    def __init__(self, a: float, alpha: float, d: float,
                 theta_offset: float = 0.0, joint_type: str = 'revolute'):
        self.a = float(a)
        self.alpha = float(alpha)
        self.d = float(d)
        self.theta_offset = float(theta_offset)
        if joint_type not in ('revolute', 'prismatic'):
            raise ValueError(f"joint_type must be revolute or prismatic, got {joint_type}")
        self.joint_type = joint_type

    def transform(self, q: float) -> np.ndarray:
        """
        Compute the 4x4 homogeneous transform for this joint at variable q.

        For revolute joints, q is added to theta_offset.
        For prismatic joints, q is added to d.
        """
        if self.joint_type == 'revolute':
            theta = q + self.theta_offset
            d = self.d
        else:
            theta = self.theta_offset
            d = self.d + q
        return dh_transform(theta, d, self.a, self.alpha)

    def __repr__(self) -> str:
        return (f"DHParameter(a={self.a}, alpha={self.alpha}, d={self.d}, "
                f"theta_offset={self.theta_offset}, joint_type={self.joint_type!r})")


class ModifiedDHParameter:
    """
    Modified (Craig) DH parameter for a single joint.

    The modified DH convention places the frame at the proximal end of the link.

    Parameters
    ----------
    a : float
        Link length (distance along x_{i-1}).
    alpha : float
        Link twist (angle about x_{i-1}).
    d : float
        Link offset (distance along z_{i}).
    theta_offset : float
        Joint angle offset.
    joint_type : str
        'revolute' or 'prismatic'.
    """

    __slots__ = ('a', 'alpha', 'd', 'theta_offset', 'joint_type')

    def __init__(self, a: float, alpha: float, d: float,
                 theta_offset: float = 0.0, joint_type: str = 'revolute'):
        self.a = float(a)
        self.alpha = float(alpha)
        self.d = float(d)
        self.theta_offset = float(theta_offset)
        if joint_type not in ('revolute', 'prismatic'):
            raise ValueError(f"joint_type must be revolute or prismatic, got {joint_type}")
        self.joint_type = joint_type

    def transform(self, q: float) -> np.ndarray:
        """
        Compute the 4x4 homogeneous transform using modified DH convention.

        Modified DH: T = Rot_x(alpha_{i-1}) * Trans_x(a_{i-1}) * Rot_z(theta_i) * Trans_z(d_i)
        """
        if self.joint_type == 'revolute':
            theta = q + self.theta_offset
            d = self.d
        else:
            theta = self.theta_offset
            d = self.d + q

        ca, sa = np.cos(self.alpha), np.sin(self.alpha)
        ct, st = np.cos(theta), np.sin(theta)

        return np.array([
            [ct,          -st,         0.0,       self.a],
            [st * ca,      ct * ca,   -sa,       -sa * d],
            [st * sa,      ct * sa,    ca,        ca * d],
            [0.0,          0.0,        0.0,       1.0],
        ])

    def __repr__(self) -> str:
        return (f"ModifiedDHParameter(a={self.a}, alpha={self.alpha}, d={self.d}, "
                f"theta_offset={self.theta_offset}, joint_type={self.joint_type!r})")


# ====================== DH helpers ======================

def dh_matrix(a: float, alpha: float, d: float, theta: float) -> np.ndarray:
    """
    Build a single DH transformation from the parameter tuple
    (a, alpha, d, theta).  Convenience wrapper around dh_transform.
    """
    return dh_transform(theta, d, a, alpha)


def forward_kinematics_chain(dh_params: List[Tuple[float, float, float, float]],
                             joint_angles: np.ndarray) -> np.ndarray:
    """
    Compute the end-effector pose for a serial chain described by DH
    parameters and the given joint angles.

    Parameters
    ----------
    dh_params : list of (a, alpha, d, theta_offset)
        One tuple per joint.
    joint_angles : array-like, shape (n,)
        Active joint variables (added to theta_offset for revolute joints).

    Returns
    -------
    T : ndarray, shape (4, 4)
        End-effector homogeneous transform.
    """
    joint_angles = np.asarray(joint_angles, dtype=float)
    T = np.eye(4)
    for i, (a, alpha, d, theta_off) in enumerate(dh_params):
        theta = joint_angles[i] + theta_off
        T = T @ dh_transform(theta, d, a, alpha)
    return T


def forward_kinematics_all_frames(dh_params: List[Tuple[float, float, float, float]],
                                   joint_angles: np.ndarray) -> List[np.ndarray]:
    """
    Compute all intermediate frames T_0^i for i = 0 .. n.

    Parameters
    ----------
    dh_params : list of (a, alpha, d, theta_offset)
    joint_angles : array-like, shape (n,)

    Returns
    -------
    frames : list of ndarray, shape (4, 4)
        frames[0] = I_4, frames[i] = T_0^i.
    """
    joint_angles = np.asarray(joint_angles, dtype=float)
    frames = [np.eye(4)]
    T = np.eye(4)
    for i, (a, alpha, d, theta_off) in enumerate(dh_params):
        theta = joint_angles[i] + theta_off
        T = T @ dh_transform(theta, d, a, alpha)
        frames.append(T.copy())
    return frames


# ====================== Pose Error Computation ======================

def _pose_error(T_target: np.ndarray, T_current: np.ndarray) -> np.ndarray:
    """
    Compute the 6D pose error between target and current transforms.

    Returns
    -------
    err : ndarray, shape (6,)
        [position_error (3), orientation_error (3)]
    """
    ep = T_target[:3, 3] - T_current[:3, 3]
    R_err = T_target[:3, :3] @ T_current[:3, :3].T
    trace_val = np.trace(R_err)
    angle = np.arccos(np.clip((trace_val - 1.0) / 2.0, -1.0, 1.0))
    if angle > 1e-8:
        eo = (angle / (2.0 * np.sin(angle))) * np.array([
            R_err[2, 1] - R_err[1, 2],
            R_err[0, 2] - R_err[2, 0],
            R_err[1, 0] - R_err[0, 1],
        ])
    else:
        eo = np.zeros(3)
    return np.concatenate([ep, eo])


def _position_error(T_target: np.ndarray, T_current: np.ndarray) -> np.ndarray:
    """Compute 3D position error only."""
    return T_target[:3, 3] - T_current[:3, 3]


def _orientation_error(R_target: np.ndarray, R_current: np.ndarray) -> np.ndarray:
    """
    Compute orientation error as an axis-angle vector.

    Parameters
    ----------
    R_target, R_current : ndarray, shape (3, 3)

    Returns
    -------
    eo : ndarray, shape (3,)
    """
    R_err = R_target @ R_current.T
    trace_val = np.trace(R_err)
    angle = np.arccos(np.clip((trace_val - 1.0) / 2.0, -1.0, 1.0))
    if angle < 1e-8:
        return np.zeros(3)
    if abs(angle - np.pi) < 1e-6:
        B = R_err + np.eye(3)
        col_norms = np.linalg.norm(B, axis=0)
        idx = np.argmax(col_norms)
        axis = B[:, idx]
        axis = axis / np.linalg.norm(axis)
        return angle * axis
    return (angle / (2.0 * np.sin(angle))) * np.array([
        R_err[2, 1] - R_err[1, 2],
        R_err[0, 2] - R_err[2, 0],
        R_err[1, 0] - R_err[0, 1],
    ])


# ====================== Analytical IK for 6-DOF Spherical Wrist ======================

def ik_6dof_spherical_wrist(T_target: np.ndarray,
                             dh_params: List[Tuple[float, float, float, float]],
                             shoulder_left: bool = True,
                             elbow_up: bool = True,
                             wrist_not_flipped: bool = True) -> np.ndarray:
    """
    Analytical inverse kinematics for a 6-DOF robot with a spherical wrist
    (axes 4, 5, 6 intersect at a common point -- the wrist center).

    This implements the standard decoupling approach:
    1. Compute wrist center position from the target pose.
    2. Solve joints 1-3 for position (geometric approach).
    3. Solve joints 4-6 for orientation (Euler angle decomposition).

    Parameters
    ----------
    T_target : ndarray, shape (4, 4)
        Desired end-effector homogeneous transform.
    dh_params : list of 6 tuples (a, alpha, d, theta_offset)
        Standard DH parameters for the 6-DOF arm.
    shoulder_left : bool
        Configuration selector for joint 1.
    elbow_up : bool
        Configuration selector for joint 3.
    wrist_not_flipped : bool
        Configuration selector for joint 5.

    Returns
    -------
    q : ndarray, shape (6,)
        Joint angles solution.

    Raises
    ------
    ValueError
        If the target is unreachable or the robot does not have 6 joints.
    """
    if len(dh_params) != 6:
        raise ValueError("Analytical IK requires exactly 6 DH parameter sets")

    T_target = np.asarray(T_target, dtype=float)
    R_06 = T_target[:3, :3]
    p_06 = T_target[:3, 3]

    # Extract DH parameters
    a = [dh_params[i][0] for i in range(6)]
    alpha = [dh_params[i][1] for i in range(6)]
    d = [dh_params[i][2] for i in range(6)]

    # Wrist center: p_wc = p_06 - d6 * R_06 * [0, 0, 1]^T
    p_wc = p_06 - d[5] * R_06 @ np.array([0.0, 0.0, 1.0])

    # --- Solve joints 1-3 (position) ---
    xc, yc, zc = p_wc

    # Joint 1
    r_xy = np.sqrt(xc**2 + yc**2)
    if r_xy < 1e-10:
        q1 = 0.0
    else:
        if shoulder_left:
            q1 = np.arctan2(yc, xc)
        else:
            q1 = np.arctan2(-yc, -xc)

    # Joint 3 (elbow)
    # Project wrist center into the plane of joints 2 and 3
    s1, c1 = np.sin(q1), np.cos(q1)
    r = c1 * xc + s1 * yc  # radial distance in the shoulder plane
    s = zc - d[0]           # height above base

    # Link lengths for the 2-link planar problem
    L2 = a[1]  # length of link 2
    # Effective length of link 3 (accounting for d3 offset if present)
    L3 = np.sqrt(a[2]**2 + d[3]**2)
    phi3 = np.arctan2(d[3], a[2]) if (abs(a[2]) > 1e-10 or abs(d[3]) > 1e-10) else 0.0

    D = (r**2 + s**2 - L2**2 - L3**2) / (2.0 * L2 * L3)
    D = np.clip(D, -1.0, 1.0)

    if elbow_up:
        q3 = np.arctan2(-np.sqrt(1.0 - D**2), D)
    else:
        q3 = np.arctan2(np.sqrt(1.0 - D**2), D)

    q3 = q3 - phi3

    # Joint 2
    beta = np.arctan2(s, r)
    psi = np.arctan2(L3 * np.sin(q3 + phi3), L2 + L3 * np.cos(q3 + phi3))
    q2 = beta - psi

    # --- Solve joints 4-6 (orientation) ---
    # Compute R_03 from joints 1-3
    T_01 = dh_transform(q1 + dh_params[0][3], d[0], a[0], alpha[0])
    T_12 = dh_transform(q2 + dh_params[1][3], d[1], a[1], alpha[1])
    T_23 = dh_transform(q3 + dh_params[2][3], d[2], a[2], alpha[2])
    R_03 = (T_01 @ T_12 @ T_23)[:3, :3]

    # R_36 = R_03^T @ R_06
    R_36 = R_03.T @ R_06

    # ZYZ Euler angle decomposition of R_36
    # R_36 = Rz(q4) @ Ry(q5) @ Rz(q6)
    if wrist_not_flipped:
        q5 = np.arctan2(np.sqrt(R_36[2, 0]**2 + R_36[2, 1]**2), R_36[2, 2])
    else:
        q5 = np.arctan2(-np.sqrt(R_36[2, 0]**2 + R_36[2, 1]**2), R_36[2, 2])

    if abs(np.sin(q5)) > 1e-8:
        q4 = np.arctan2(R_36[1, 2] / np.sin(q5), R_36[0, 2] / np.sin(q5))
        q6 = np.arctan2(R_36[2, 1] / np.sin(q5), -R_36[2, 0] / np.sin(q5))
    else:
        # Singularity: q4 + q6 or q4 - q6 is determined
        q4 = 0.0
        if q5 > 0:
            q6 = np.arctan2(R_36[0, 1], R_36[1, 1])
        else:
            q6 = -np.arctan2(R_36[0, 1], R_36[1, 1])

    # Subtract DH offsets
    q = np.array([q1, q2, q3, q4, q5, q6])
    for i in range(6):
        q[i] -= dh_params[i][3]

    return q


# ====================== RobotArm class ======================

class RobotArm:
    """
    Serial robot manipulator defined by standard DH parameters.

    Parameters
    ----------
    dh_params : list of (a, alpha, d, theta_offset)
        One entry per joint.  For revolute joints the active variable is
        added to *theta_offset*; prismatic joints are not yet distinguished
        (extend as needed).
    joint_types : list of str or None
        'revolute' or 'prismatic' for each joint.  Defaults to all revolute.
    joint_limits : list of (lower, upper) or None
        Joint angle/displacement limits for each joint.

    Examples
    --------
    >>> arm = RobotArm([(1, 0, 0, 0), (1, 0, 0, 0)])   # 2-DOF planar
    >>> T = arm.forward_kinematics([np.pi/4, -np.pi/4])
    """

    def __init__(self, dh_params: List[Tuple[float, float, float, float]],
                 joint_types: Optional[List[str]] = None,
                 joint_limits: Optional[List[Tuple[float, float]]] = None):
        self.dh_params = list(dh_params)
        self.n_joints = len(self.dh_params)
        if joint_types is None:
            self.joint_types = ['revolute'] * self.n_joints
        else:
            self.joint_types = list(joint_types)
        if joint_limits is None:
            self.joint_limits = [(-2.0 * np.pi, 2.0 * np.pi)] * self.n_joints
        else:
            self.joint_limits = list(joint_limits)

    # ---------- forward kinematics ----------

    def forward_kinematics(self, q: np.ndarray) -> np.ndarray:
        """
        Compute the 4x4 end-effector pose from joint angles *q*.
        """
        return forward_kinematics_chain(self.dh_params, q)

    def _fk_all(self, q: np.ndarray) -> List[np.ndarray]:
        """Return list of cumulative transforms T_0^i for i = 0 .. n."""
        q = np.asarray(q, dtype=float)
        transforms = [np.eye(4)]
        T = np.eye(4)
        for i, (a, alpha, d, theta_off) in enumerate(self.dh_params):
            theta = q[i] + theta_off
            T = T @ dh_transform(theta, d, a, alpha)
            transforms.append(T.copy())
        return transforms

    # ---------- geometric Jacobian ----------

    def jacobian(self, q: np.ndarray) -> np.ndarray:
        """
        Compute the 6 x n geometric Jacobian at configuration *q*.

        For revolute joints:
            J_i = [ z_{i-1} x (o_n - o_{i-1}) ]
                  [         z_{i-1}             ]
        For prismatic joints:
            J_i = [ z_{i-1} ]
                  [   0     ]

        Returns
        -------
        J : ndarray, shape (6, n)
        """
        q = np.asarray(q, dtype=float)
        Ts = self._fk_all(q)
        o_n = Ts[-1][:3, 3]

        J = np.zeros((6, self.n_joints))
        for i in range(self.n_joints):
            T_prev = Ts[i]
            z = T_prev[:3, 2]
            o = T_prev[:3, 3]
            if self.joint_types[i] == 'revolute':
                J[:3, i] = np.cross(z, o_n - o)
                J[3:, i] = z
            else:  # prismatic
                J[:3, i] = z
                J[3:, i] = 0.0
        return J

    # ---------- analytical Jacobian ----------

    def analytical_jacobian(self, q: np.ndarray,
                            convention: str = 'xyz') -> np.ndarray:
        """
        Compute the 6 x n analytical Jacobian at configuration *q*.

        The analytical Jacobian maps joint velocities to the time derivative
        of the minimal representation [x, y, z, roll, pitch, yaw]:

            J_a = T_a^{-1} @ J_geometric

        where T_a is the transformation from angular velocity to Euler rate.

        Parameters
        ----------
        q : array-like, shape (n,)
        convention : str
            Euler angle convention for the orientation part ('xyz' or 'zyx').

        Returns
        -------
        J_a : ndarray, shape (6, n)
        """
        q = np.asarray(q, dtype=float)
        J_geo = self.jacobian(q)
        T_ee = self.forward_kinematics(q)
        R = T_ee[:3, :3]

        # Extract Euler angles from R
        from hala.robotics.transforms import rot2euler
        roll, pitch, yaw = rot2euler(R, convention)

        # Build the mapping matrix T_a (angular velocity -> Euler rates)
        if convention == 'xyz':
            cp, sp = np.cos(pitch), np.sin(pitch)
            cr, sr = np.cos(roll), np.sin(roll)
            if abs(cp) < 1e-10:
                cp = 1e-10  # avoid singularity
            T_a = np.array([
                [1.0, 0.0, -sp],
                [0.0, cr,   sr * cp],
                [0.0, -sr,  cr * cp],
            ])
        elif convention == 'zyx':
            cp, sp = np.cos(pitch), np.sin(pitch)
            cy, sy = np.cos(yaw), np.sin(yaw)
            if abs(cp) < 1e-10:
                cp = 1e-10
            T_a = np.array([
                [cp * cy, -sy, 0.0],
                [cp * sy,  cy, 0.0],
                [-sp,      0.0, 1.0],
            ])
        else:
            raise ValueError(f"Unsupported convention: {convention}")

        # J_a = [I 0; 0 T_a^{-1}] @ J_geo
        T_a_inv = np.linalg.inv(T_a)
        J_a = J_geo.copy()
        J_a[3:, :] = T_a_inv @ J_geo[3:, :]
        return J_a

    # ---------- body Jacobian ----------

    def body_jacobian(self, q: np.ndarray) -> np.ndarray:
        """
        Compute the 6 x n body (end-effector frame) Jacobian.

        The body Jacobian expresses the end-effector twist in the
        end-effector frame rather than the base frame:

            J_b = Ad(T_0n^{-1}) @ J_spatial

        Returns
        -------
        J_b : ndarray, shape (6, n)
        """
        q = np.asarray(q, dtype=float)
        J_s = self.jacobian(q)
        T_0n = self.forward_kinematics(q)
        R = T_0n[:3, :3]
        p = T_0n[:3, 3]

        # Adjoint of T_0n^{-1}
        R_inv = R.T
        p_inv = -R_inv @ p
        Ad_inv = np.zeros((6, 6))
        Ad_inv[:3, :3] = R_inv
        Ad_inv[3:, 3:] = R_inv
        Ad_inv[3:, :3] = skew(p_inv) @ R_inv

        return Ad_inv @ J_s

    # ---------- numerical Jacobian (finite differences) ----------

    def numerical_jacobian(self, q: np.ndarray, delta: float = 1e-8) -> np.ndarray:
        """
        Compute the Jacobian numerically using central finite differences.

        Useful for verification of the analytical Jacobian.

        Parameters
        ----------
        q : array-like, shape (n,)
        delta : float
            Perturbation size.

        Returns
        -------
        J : ndarray, shape (6, n)
        """
        q = np.asarray(q, dtype=float)
        n = self.n_joints
        J = np.zeros((6, n))

        T0 = self.forward_kinematics(q)
        p0 = T0[:3, 3]
        R0 = T0[:3, :3]

        for i in range(n):
            q_plus = q.copy()
            q_minus = q.copy()
            q_plus[i] += delta
            q_minus[i] -= delta

            T_plus = self.forward_kinematics(q_plus)
            T_minus = self.forward_kinematics(q_minus)

            # Linear velocity part
            J[:3, i] = (T_plus[:3, 3] - T_minus[:3, 3]) / (2.0 * delta)

            # Angular velocity part (from rotation difference)
            R_diff = T_plus[:3, :3] @ T_minus[:3, :3].T
            trace_val = np.trace(R_diff)
            angle = np.arccos(np.clip((trace_val - 1.0) / 2.0, -1.0, 1.0))
            if angle > 1e-10:
                axis = (1.0 / (2.0 * np.sin(angle))) * np.array([
                    R_diff[2, 1] - R_diff[1, 2],
                    R_diff[0, 2] - R_diff[2, 0],
                    R_diff[1, 0] - R_diff[0, 1],
                ])
                J[3:, i] = angle * axis / (2.0 * delta)
            else:
                J[3:, i] = 0.0

        return J

    # ---------- inverse kinematics (multiple methods) ----------

    def inverse_kinematics(self, target_pose: np.ndarray,
                           q0: np.ndarray = None,
                           method: str = 'dls',
                           tol: float = 1e-6,
                           max_iter: int = 200,
                           damping: float = 1e-3) -> Tuple[np.ndarray, bool]:
        """
        Numerical inverse kinematics with multiple solver options.

        Parameters
        ----------
        target_pose : ndarray, shape (4, 4)
            Desired end-effector homogeneous transform.
        q0 : ndarray or None
            Initial guess (zeros if None).
        method : str
            'dls' -- damped least-squares (Levenberg-Marquardt style),
            'newton' -- Newton-Raphson with Moore-Penrose pseudo-inverse,
            'transpose' -- Jacobian transpose with optimal step size,
            'lm' -- Levenberg-Marquardt with adaptive damping.
        tol : float
            Convergence tolerance on the task-space error norm.
        max_iter : int
        damping : float
            Damping factor for DLS / initial lambda for LM.

        Returns
        -------
        q : ndarray, shape (n,)
        converged : bool
        """
        target_pose = np.asarray(target_pose, dtype=float)
        if q0 is None:
            q0 = np.zeros(self.n_joints)
        q = np.asarray(q0, dtype=float).copy()
        lam = damping

        for iteration in range(max_iter):
            T_cur = self.forward_kinematics(q)
            err = _pose_error(target_pose, T_cur)
            err_norm = np.linalg.norm(err)

            if err_norm < tol:
                return q, True

            J = self.jacobian(q)
            m = J.shape[0]

            if method == 'dls':
                # Damped least-squares
                JJT = J @ J.T + (lam ** 2) * np.eye(m)
                dq = J.T @ np.linalg.solve(JJT, err)

            elif method == 'newton':
                # Newton-Raphson with Moore-Penrose pseudo-inverse
                dq = np.linalg.lstsq(J, err, rcond=None)[0]

            elif method == 'transpose':
                # Jacobian transpose with optimal step size
                Jerr = J @ J.T @ err
                alpha_step = np.dot(err, Jerr) / (np.dot(Jerr, Jerr) + 1e-12)
                dq = alpha_step * J.T @ err

            elif method == 'lm':
                # Levenberg-Marquardt with adaptive damping
                JJT = J @ J.T + lam * np.eye(m)
                dq = J.T @ np.linalg.solve(JJT, err)
                q_trial = q + dq
                T_trial = self.forward_kinematics(q_trial)
                err_trial = _pose_error(target_pose, T_trial)
                err_trial_norm = np.linalg.norm(err_trial)

                # Gain ratio for adaptive damping
                predicted_reduction = np.dot(err, J @ dq)
                actual_reduction = err_norm - err_trial_norm
                if predicted_reduction > 1e-12:
                    rho = actual_reduction / predicted_reduction
                else:
                    rho = 0.0

                if rho > 0.75:
                    lam = max(lam / 3.0, 1e-7)
                elif rho < 0.25:
                    lam = min(lam * 2.0, 1e6)

                if err_trial_norm < err_norm:
                    q = q_trial
                    continue
                else:
                    lam *= 2.0
                    continue
            else:
                raise ValueError(f"Unknown IK method: {method}")

            q = q + dq

        return q, False

    def inverse_kinematics_position(self, target_position: np.ndarray,
                                     q0: np.ndarray = None,
                                     tol: float = 1e-6,
                                     max_iter: int = 200,
                                     damping: float = 1e-3) -> Tuple[np.ndarray, bool]:
        """
        Numerical IK for position only (ignoring orientation).

        Parameters
        ----------
        target_position : ndarray, shape (3,)
        q0 : ndarray or None
        tol, max_iter, damping : float

        Returns
        -------
        q : ndarray, shape (n,)
        converged : bool
        """
        target_position = np.asarray(target_position, dtype=float)
        if q0 is None:
            q0 = np.zeros(self.n_joints)
        q = np.asarray(q0, dtype=float).copy()

        for _ in range(max_iter):
            T_cur = self.forward_kinematics(q)
            ep = target_position - T_cur[:3, 3]
            if np.linalg.norm(ep) < tol:
                return q, True

            J = self.jacobian(q)[:3, :]  # position rows only
            JJT = J @ J.T + (damping ** 2) * np.eye(3)
            dq = J.T @ np.linalg.solve(JJT, ep)
            q = q + dq

        return q, False

    # ---------- singularity analysis ----------

    def manipulability_index(self, q: np.ndarray) -> float:
        """Yoshikawa manipulability: sqrt(det(J @ J^T))."""
        J = self.jacobian(np.asarray(q, dtype=float))
        return manipulability(J)

    def manipulability_ellipsoid(self, q: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """
        Compute the manipulability ellipsoid at configuration q.

        Returns
        -------
        singular_values : ndarray, shape (min(6,n),)
        U : ndarray, shape (6, min(6,n))
            Left singular vectors (ellipsoid axes in task space).
        """
        J = self.jacobian(np.asarray(q, dtype=float))
        U, s, Vt = np.linalg.svd(J, full_matrices=False)
        return s, U

    def condition_number(self, q: np.ndarray) -> float:
        """
        Condition number of the Jacobian at configuration q.

        A large condition number indicates proximity to a singularity.
        Returns inf at a singularity.
        """
        J = self.jacobian(np.asarray(q, dtype=float))
        s = np.linalg.svd(J, compute_uv=False)
        if s[-1] < 1e-15:
            return np.inf
        return float(s[0] / s[-1])

    def is_singular(self, q: np.ndarray, threshold: float = 1e-4) -> bool:
        """
        Check if the configuration is near a singularity.

        Parameters
        ----------
        q : array-like, shape (n,)
        threshold : float
            Minimum acceptable manipulability.

        Returns
        -------
        singular : bool
        """
        return self.manipulability_index(q) < threshold

    def singularity_measure(self, q: np.ndarray) -> Dict[str, float]:
        """
        Return a dict of singularity measures at configuration q.

        Keys: manipulability, condition_number, min_singular_value, is_singular.
        """
        J = self.jacobian(np.asarray(q, dtype=float))
        s = np.linalg.svd(J, compute_uv=False)
        w = manipulability(J)
        cond = float(s[0] / s[-1]) if s[-1] > 1e-15 else np.inf
        return {
            'manipulability': w,
            'condition_number': cond,
            'min_singular_value': float(s[-1]),
            'is_singular': w < 1e-4,
        }

    # ---------- workspace analysis ----------

    def workspace(self, n_samples: int = 5000) -> np.ndarray:
        """
        Monte-Carlo estimate of the reachable workspace.

        Returns an (n_samples, 3) array of end-effector positions.
        """
        positions = np.zeros((n_samples, 3))
        for i in range(n_samples):
            q = np.array([
                np.random.uniform(lo, hi)
                for lo, hi in self.joint_limits
            ])
            T = self.forward_kinematics(q)
            positions[i] = T[:3, 3]
        return positions

    def workspace_boundary(self, n_samples: int = 10000,
                           n_bins: int = 50) -> np.ndarray:
        """
        Estimate the workspace boundary using a spherical histogram.

        Returns
        -------
        boundary_points : ndarray, shape (m, 3)
            Points on the approximate workspace boundary.
        """
        positions = self.workspace(n_samples)
        center = positions.mean(axis=0)
        relative = positions - center

        r = np.linalg.norm(relative, axis=1)
        theta = np.arctan2(relative[:, 1], relative[:, 0])
        phi = np.arccos(np.clip(relative[:, 2] / (r + 1e-15), -1, 1))

        theta_bins = np.linspace(-np.pi, np.pi, n_bins + 1)
        phi_bins = np.linspace(0, np.pi, n_bins // 2 + 1)

        boundary = []
        for ti in range(n_bins):
            for pi in range(n_bins // 2):
                mask = (
                    (theta >= theta_bins[ti]) & (theta < theta_bins[ti + 1]) &
                    (phi >= phi_bins[pi]) & (phi < phi_bins[pi + 1])
                )
                if np.any(mask):
                    idx = np.argmax(r[mask])
                    boundary.append(positions[mask][idx])

        return np.array(boundary) if boundary else np.zeros((0, 3))

    # ---------- redundancy resolution ----------

    def null_space_projector(self, q: np.ndarray) -> np.ndarray:
        """
        Compute the null-space projector N = I - J^+ @ J.

        Parameters
        ----------
        q : ndarray, shape (n,)

        Returns
        -------
        N : ndarray, shape (n, n)
        """
        J = self.jacobian(np.asarray(q, dtype=float))
        J_pinv = np.linalg.pinv(J)
        return np.eye(self.n_joints) - J_pinv @ J

    def weighted_pseudoinverse(self, q: np.ndarray,
                               W: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Compute the weighted pseudo-inverse of the Jacobian.

        J_W^+ = W^{-1} J^T (J W^{-1} J^T)^{-1}

        Parameters
        ----------
        q : ndarray, shape (n,)
        W : ndarray, shape (n, n) or None
            Positive-definite weight matrix.  Identity if None.

        Returns
        -------
        J_W_pinv : ndarray, shape (n, 6)
        """
        J = self.jacobian(np.asarray(q, dtype=float))
        n = self.n_joints
        if W is None:
            W = np.eye(n)
        W_inv = np.linalg.inv(W)
        JWJt = J @ W_inv @ J.T
        return W_inv @ J.T @ np.linalg.inv(JWJt + 1e-10 * np.eye(6))

    def resolve_redundancy(self, q: np.ndarray, target_pose: np.ndarray,
                            q0_secondary: Optional[np.ndarray] = None,
                            alpha: float = 0.1,
                            damping: float = 1e-3) -> np.ndarray:
        """
        Compute joint velocity with redundancy resolution.

        dq = J^+ @ e + alpha * N @ (q0 - q)

        Parameters
        ----------
        q : ndarray, shape (n,)
        target_pose : ndarray, shape (4, 4)
        q0_secondary : ndarray, shape (n,) or None
            Preferred joint configuration for secondary objective.
        alpha : float
            Secondary objective gain.
        damping : float

        Returns
        -------
        dq : ndarray, shape (n,)
        """
        T_cur = self.forward_kinematics(q)
        err = _pose_error(np.asarray(target_pose, dtype=float), T_cur)
        J = self.jacobian(q)

        JJT = J @ J.T + (damping ** 2) * np.eye(6)
        J_pinv = J.T @ np.linalg.inv(JJT)

        dq_primary = J_pinv @ err

        N = np.eye(self.n_joints) - J_pinv @ J
        if q0_secondary is None:
            q0_secondary = np.zeros(self.n_joints)
        dq_secondary = alpha * (np.asarray(q0_secondary, dtype=float) - q)

        return dq_primary + N @ dq_secondary

    # ---------- velocity kinematics ----------

    def end_effector_velocity(self, q: np.ndarray,
                              q_dot: np.ndarray) -> np.ndarray:
        """
        Compute end-effector velocity from joint velocities.

        Parameters
        ----------
        q : ndarray, shape (n,)
        q_dot : ndarray, shape (n,)

        Returns
        -------
        v : ndarray, shape (6,)
            [linear_vel (3), angular_vel (3)]
        """
        J = self.jacobian(q)
        return velocity_kinematics(J, q_dot)

    def joint_velocities_from_twist(self, q: np.ndarray,
                                     twist: np.ndarray,
                                     damping: float = 1e-3) -> np.ndarray:
        """
        Compute joint velocities to achieve a desired end-effector twist.

        Uses damped least-squares pseudo-inverse.

        Parameters
        ----------
        q : ndarray, shape (n,)
        twist : ndarray, shape (6,)
        damping : float

        Returns
        -------
        q_dot : ndarray, shape (n,)
        """
        J = self.jacobian(q)
        JJT = J @ J.T + (damping ** 2) * np.eye(6)
        return J.T @ np.linalg.solve(JJT, np.asarray(twist, dtype=float))


# ====================== Standalone helpers ======================

def inverse_kinematics_numerical(target: np.ndarray,
                                 dh_params: List[Tuple[float, float, float, float]],
                                 q0: np.ndarray = None,
                                 tol: float = 1e-6,
                                 max_iter: int = 200) -> Tuple[np.ndarray, bool]:
    """Convenience wrapper: numerical IK without constructing a RobotArm."""
    arm = RobotArm(dh_params)
    return arm.inverse_kinematics(target, q0=q0, tol=tol, max_iter=max_iter)


def manipulability(J: np.ndarray) -> float:
    """
    Yoshikawa manipulability measure: sqrt(det(J @ J^T)).

    Parameters
    ----------
    J : ndarray, shape (m, n)

    Returns
    -------
    w : float >= 0
    """
    JJT = J @ J.T
    det = np.linalg.det(JJT)
    return float(np.sqrt(max(det, 0.0)))


def manipulability_ellipsoid_axes(J: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """
    Compute the semi-axes of the manipulability ellipsoid.

    Parameters
    ----------
    J : ndarray, shape (m, n)

    Returns
    -------
    axes : ndarray -- singular values of J (semi-axis lengths).
    directions : ndarray -- corresponding directions in task space.
    """
    U, s, Vt = np.linalg.svd(J, full_matrices=False)
    return s, U


def velocity_kinematics(J: np.ndarray, q_dot: np.ndarray) -> np.ndarray:
    """
    Compute end-effector velocity: v = J @ q_dot.

    Parameters
    ----------
    J : ndarray, shape (6, n)
    q_dot : ndarray, shape (n,)

    Returns
    -------
    v : ndarray, shape (6,)
    """
    return J @ np.asarray(q_dot, dtype=float)


def inverse_velocity_kinematics(J: np.ndarray, v_desired: np.ndarray,
                                 damping: float = 1e-3) -> np.ndarray:
    """
    Compute joint velocities from desired end-effector velocity.

    Uses damped least-squares pseudo-inverse.

    Parameters
    ----------
    J : ndarray, shape (6, n)
    v_desired : ndarray, shape (6,)
    damping : float

    Returns
    -------
    q_dot : ndarray, shape (n,)
    """
    m = J.shape[0]
    JJT = J @ J.T + (damping ** 2) * np.eye(m)
    return J.T @ np.linalg.solve(JJT, np.asarray(v_desired, dtype=float))


def jacobian_numerical(fk_func, q: np.ndarray, n_task: int = 6,
                       delta: float = 1e-8) -> np.ndarray:
    """
    Compute the Jacobian numerically for any forward kinematics function.

    Parameters
    ----------
    fk_func : callable
        fk_func(q) -> ndarray (4,4) homogeneous transform.
    q : ndarray, shape (n,)
    n_task : int
        Task space dimension (6 for full pose).
    delta : float

    Returns
    -------
    J : ndarray, shape (n_task, n)
    """
    q = np.asarray(q, dtype=float)
    n = len(q)
    J = np.zeros((n_task, n))

    for i in range(n):
        q_plus = q.copy()
        q_minus = q.copy()
        q_plus[i] += delta
        q_minus[i] -= delta

        T_plus = fk_func(q_plus)
        T_minus = fk_func(q_minus)

        if n_task >= 3:
            J[:3, i] = (T_plus[:3, 3] - T_minus[:3, 3]) / (2.0 * delta)

        if n_task >= 6:
            R_diff = T_plus[:3, :3] @ T_minus[:3, :3].T
            trace_val = np.trace(R_diff)
            angle = np.arccos(np.clip((trace_val - 1.0) / 2.0, -1.0, 1.0))
            if angle > 1e-10:
                axis = (1.0 / (2.0 * np.sin(angle))) * np.array([
                    R_diff[2, 1] - R_diff[1, 2],
                    R_diff[0, 2] - R_diff[2, 0],
                    R_diff[1, 0] - R_diff[0, 1],
                ])
                J[3:6, i] = angle * axis / (2.0 * delta)

    return J


# ====================== Standard Robot Configurations ======================

def puma560_dh() -> List[Tuple[float, float, float, float]]:
    """Return standard DH parameters for the PUMA 560 robot."""
    return [
        (0.0,     np.pi/2,  0.6718, 0.0),
        (0.4318,  0.0,      0.0,    0.0),
        (0.0203, -np.pi/2,  0.1501, 0.0),
        (0.0,     np.pi/2,  0.4331, 0.0),
        (0.0,    -np.pi/2,  0.0,    0.0),
        (0.0,     0.0,      0.0562, 0.0),
    ]


def stanford_arm_dh() -> List[Tuple[float, float, float, float]]:
    """Return standard DH parameters for the Stanford arm (RRP)."""
    return [
        (0.0,  -np.pi/2, 0.4120, 0.0),
        (0.0,   np.pi/2, 0.1540, 0.0),
        (0.0,   0.0,     0.0,    0.0),
        (0.0,  -np.pi/2, 0.0,    0.0),
        (0.0,   np.pi/2, 0.0,    0.0),
        (0.0,   0.0,     0.2630, 0.0),
    ]


def scara_dh(L1: float = 0.4, L2: float = 0.3) -> List[Tuple[float, float, float, float]]:
    """Return DH parameters for a 4-DOF SCARA robot."""
    return [
        (L1,  0.0,     0.0, 0.0),
        (L2,  np.pi,   0.0, 0.0),
        (0.0, 0.0,     0.0, 0.0),
        (0.0, 0.0,     0.0, 0.0),
    ]


def planar_2r_dh(L1: float = 1.0, L2: float = 1.0) -> List[Tuple[float, float, float, float]]:
    """Return DH parameters for a 2-DOF planar RR robot."""
    return [
        (L1, 0.0, 0.0, 0.0),
        (L2, 0.0, 0.0, 0.0),
    ]


def planar_3r_dh(L1: float = 1.0, L2: float = 1.0,
                  L3: float = 0.5) -> List[Tuple[float, float, float, float]]:
    """Return DH parameters for a 3-DOF planar RRR robot."""
    return [
        (L1, 0.0, 0.0, 0.0),
        (L2, 0.0, 0.0, 0.0),
        (L3, 0.0, 0.0, 0.0),
    ]


__all__ = [
    'DHParameter',
    'ModifiedDHParameter',
    'RobotArm',
    'dh_matrix',
    'forward_kinematics_chain',
    'forward_kinematics_all_frames',
    'ik_6dof_spherical_wrist',
    'inverse_kinematics_numerical',
    'manipulability',
    'manipulability_ellipsoid_axes',
    'velocity_kinematics',
    'inverse_velocity_kinematics',
    'jacobian_numerical',
    'puma560_dh',
    'stanford_arm_dh',
    'scara_dh',
    'planar_2r_dh',
    'planar_3r_dh',
]
