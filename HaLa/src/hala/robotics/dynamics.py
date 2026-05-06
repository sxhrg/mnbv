"""
Robotics Dynamics Module

Newton-Euler recursive algorithm, Lagrangian dynamics, inverse/forward
dynamics, energy computation, and friction models for serial robot
manipulators.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, List

from hala.robotics.transforms import dh_transform, skew


# ====================== Link Inertial Parameters ======================

class LinkInertia:
    """
    Inertial parameters for a single rigid-body link.

    Parameters
    ----------
    mass : float
        Link mass (kg).
    center_of_mass : array-like, shape (3,)
        Center of mass in the link frame (m).
    inertia : array-like, shape (3, 3)
        Inertia tensor about the center of mass in the link frame (kg*m^2).
    """

    __slots__ = ('mass', 'com', 'inertia')

    def __init__(self, mass: float, center_of_mass, inertia):
        self.mass = float(mass)
        self.com = np.asarray(center_of_mass, dtype=float).ravel()[:3]
        self.inertia = np.asarray(inertia, dtype=float).reshape(3, 3)

    def __repr__(self) -> str:
        return (f"LinkInertia(mass={self.mass}, "
                f"com={self.com.tolist()}, "
                f"inertia=...)")


# ====================== Friction Models ======================

class CoulombViscousFriction:
    """
    Combined Coulomb + viscous friction model.

        tau_friction = fc * sign(dq) + fv * dq

    Parameters
    ----------
    fc : float
        Coulomb friction coefficient (N*m).
    fv : float
        Viscous friction coefficient (N*m*s/rad).
    """

    def __init__(self, fc: float = 0.0, fv: float = 0.0):
        self.fc = float(fc)
        self.fv = float(fv)

    def torque(self, dq: float) -> float:
        """Compute friction torque for joint velocity dq."""
        return self.fc * np.sign(dq) + self.fv * dq

    def __repr__(self) -> str:
        return f"CoulombViscousFriction(fc={self.fc}, fv={self.fv})"


class StribeckFriction:
    """
    Stribeck friction model (Coulomb + viscous + Stribeck effect).

        tau = fc * sign(dq) + fv * dq + (fs - fc) * exp(-(dq/vs)^2) * sign(dq)

    Parameters
    ----------
    fc : float
        Coulomb friction coefficient.
    fv : float
        Viscous friction coefficient.
    fs : float
        Static friction coefficient (fs >= fc).
    vs : float
        Stribeck velocity (rad/s).
    """

    def __init__(self, fc: float = 0.0, fv: float = 0.0,
                 fs: float = 0.0, vs: float = 0.01):
        self.fc = float(fc)
        self.fv = float(fv)
        self.fs = float(fs)
        self.vs = float(vs)

    def torque(self, dq: float) -> float:
        """Compute friction torque for joint velocity dq."""
        sign_dq = np.sign(dq)
        stribeck = (self.fs - self.fc) * np.exp(-(dq / self.vs) ** 2)
        return self.fc * sign_dq + self.fv * dq + stribeck * sign_dq

    def __repr__(self) -> str:
        return (f"StribeckFriction(fc={self.fc}, fv={self.fv}, "
                f"fs={self.fs}, vs={self.vs})")


# ====================== Robot Dynamics Model ======================

class RobotDynamics:
    """
    Dynamics model for a serial robot manipulator.

    Combines DH kinematics with link inertial parameters to compute
    the equations of motion using both Newton-Euler and Lagrangian
    formulations.

    Parameters
    ----------
    dh_params : list of (a, alpha, d, theta_offset)
        Standard DH parameters, one per joint.
    link_inertias : list of LinkInertia
        Inertial parameters for each link.
    gravity : array-like, shape (3,)
        Gravity vector in the base frame (default [0, 0, -9.81]).
    friction_models : list of friction objects or None
        One per joint.  Each must have a .torque(dq) method.
    joint_types : list of str or None
        'revolute' or 'prismatic' for each joint.
    """

    def __init__(self, dh_params: List[Tuple[float, float, float, float]],
                 link_inertias: List[LinkInertia],
                 gravity=None,
                 friction_models=None,
                 joint_types=None):
        self.dh_params = list(dh_params)
        self.n = len(dh_params)
        self.link_inertias = list(link_inertias)
        if len(self.link_inertias) != self.n:
            raise ValueError("Number of link inertias must match number of joints")
        if gravity is None:
            self.gravity = np.array([0.0, 0.0, -9.81])
        else:
            self.gravity = np.asarray(gravity, dtype=float).ravel()[:3]
        if friction_models is None:
            self.friction_models = [CoulombViscousFriction() for _ in range(self.n)]
        else:
            self.friction_models = list(friction_models)
        if joint_types is None:
            self.joint_types = ['revolute'] * self.n
        else:
            self.joint_types = list(joint_types)

    # ---------- Forward kinematics helpers ----------

    def _fk_all(self, q: np.ndarray) -> List[np.ndarray]:
        """Compute all cumulative transforms T_0^i for i = 0..n."""
        q = np.asarray(q, dtype=float)
        frames = [np.eye(4)]
        T = np.eye(4)
        for i, (a, alpha, d, theta_off) in enumerate(self.dh_params):
            if self.joint_types[i] == 'revolute':
                theta = q[i] + theta_off
                di = d
            else:
                theta = theta_off
                di = d + q[i]
            T = T @ dh_transform(theta, di, a, alpha)
            frames.append(T.copy())
        return frames

    # ====================== Newton-Euler Recursive Algorithm ======================

    def newton_euler_inverse(self, q: np.ndarray, dq: np.ndarray,
                              ddq: np.ndarray) -> np.ndarray:
        """
        Recursive Newton-Euler inverse dynamics.

        Computes the joint torques required to produce the given joint
        accelerations, accounting for gravity, Coriolis, and centrifugal
        effects.

        Parameters
        ----------
        q : ndarray, shape (n,)
            Joint positions.
        dq : ndarray, shape (n,)
            Joint velocities.
        ddq : ndarray, shape (n,)
            Joint accelerations.

        Returns
        -------
        tau : ndarray, shape (n,)
            Required joint torques.
        """
        q = np.asarray(q, dtype=float)
        dq = np.asarray(dq, dtype=float)
        ddq = np.asarray(ddq, dtype=float)
        n = self.n

        # --- Forward pass: compute velocities and accelerations ---
        # Frame angular velocity, angular acceleration, linear acceleration
        # of the origin, and linear acceleration of the center of mass
        omega = [np.zeros(3) for _ in range(n + 1)]
        alpha_ang = [np.zeros(3) for _ in range(n + 1)]
        a_origin = [np.zeros(3) for _ in range(n + 1)]
        a_com = [np.zeros(3) for _ in range(n + 1)]

        # Base frame: incorporate gravity as a fictitious acceleration
        a_origin[0] = -self.gravity

        # Compute all transforms
        frames = self._fk_all(q)

        for i in range(n):
            # Rotation from frame i to frame i+1
            T_prev = frames[i]
            T_cur = frames[i + 1]
            # Relative transform
            T_rel = np.linalg.inv(T_prev) @ T_cur
            R = T_rel[:3, :3]
            p = T_rel[:3, 3]
            R_T = R.T  # rotation from frame i+1 back to frame i

            li = self.link_inertias[i]

            if self.joint_types[i] == 'revolute':
                z_axis = np.array([0.0, 0.0, 1.0])

                # Angular velocity of link i+1
                omega[i + 1] = R_T @ omega[i] + dq[i] * z_axis

                # Angular acceleration of link i+1
                alpha_ang[i + 1] = (R_T @ alpha_ang[i] +
                                     ddq[i] * z_axis +
                                     np.cross(R_T @ omega[i], dq[i] * z_axis))

                # Linear acceleration of origin of frame i+1
                a_origin[i + 1] = (R_T @ (a_origin[i] +
                                    np.cross(alpha_ang[i], p) +
                                    np.cross(omega[i], np.cross(omega[i], p))))
            else:
                # Prismatic joint
                z_axis = np.array([0.0, 0.0, 1.0])

                omega[i + 1] = R_T @ omega[i]
                alpha_ang[i + 1] = R_T @ alpha_ang[i]

                a_origin[i + 1] = (R_T @ (a_origin[i] +
                                    np.cross(alpha_ang[i], p) +
                                    np.cross(omega[i], np.cross(omega[i], p))) +
                                    ddq[i] * z_axis +
                                    2.0 * np.cross(omega[i + 1], dq[i] * z_axis))

            # Linear acceleration of center of mass
            a_com[i + 1] = (a_origin[i + 1] +
                            np.cross(alpha_ang[i + 1], li.com) +
                            np.cross(omega[i + 1], np.cross(omega[i + 1], li.com)))

        # --- Backward pass: compute forces and torques ---
        f = [np.zeros(3) for _ in range(n + 2)]
        t = [np.zeros(3) for _ in range(n + 2)]
        tau = np.zeros(n)

        for i in range(n - 1, -1, -1):
            T_prev = frames[i]
            T_cur = frames[i + 1]
            T_next = frames[i + 2] if i + 2 <= n else np.eye(4)

            T_rel = np.linalg.inv(T_prev) @ T_cur
            R = T_rel[:3, :3]
            p = T_rel[:3, 3]

            if i + 2 <= n:
                T_rel_next = np.linalg.inv(T_cur) @ T_next
                R_next = T_rel_next[:3, :3]
                p_next = T_rel_next[:3, 3]
            else:
                R_next = np.eye(3)
                p_next = np.zeros(3)

            li = self.link_inertias[i]
            I_i = li.inertia
            m_i = li.mass
            pc_i = li.com

            # Force on link i+1
            f[i + 1] = (R_next @ f[i + 2] +
                        m_i * a_com[i + 1])

            # Torque on link i+1
            t[i + 1] = (R_next @ t[i + 2] +
                        np.cross(pc_i, m_i * a_com[i + 1]) +
                        np.cross(p_next, R_next @ f[i + 2]) +
                        I_i @ alpha_ang[i + 1] +
                        np.cross(omega[i + 1], I_i @ omega[i + 1]))

            # Joint torque/force
            z_axis = np.array([0.0, 0.0, 1.0])
            if self.joint_types[i] == 'revolute':
                tau[i] = float(t[i + 1] @ z_axis)
            else:
                tau[i] = float(f[i + 1] @ z_axis)

        # Add friction
        for i in range(n):
            tau[i] += self.friction_models[i].torque(dq[i])

        return tau

    # ====================== Lagrangian Dynamics ======================

    def mass_matrix(self, q: np.ndarray) -> np.ndarray:
        """
        Compute the joint-space mass (inertia) matrix M(q).

        Uses the composite rigid body algorithm:
        M(q) is computed column by column using the Newton-Euler algorithm
        with unit acceleration on each joint and zero velocity.

        Parameters
        ----------
        q : ndarray, shape (n,)

        Returns
        -------
        M : ndarray, shape (n, n)
            Symmetric positive-definite mass matrix.
        """
        q = np.asarray(q, dtype=float)
        n = self.n
        M = np.zeros((n, n))
        dq_zero = np.zeros(n)

        for j in range(n):
            ddq_j = np.zeros(n)
            ddq_j[j] = 1.0
            # Compute torques with unit acceleration on joint j,
            # zero velocity, and zero gravity to isolate inertial terms
            old_gravity = self.gravity.copy()
            self.gravity = np.zeros(3)
            tau_j = self.newton_euler_inverse(q, dq_zero, ddq_j)
            self.gravity = old_gravity
            M[:, j] = tau_j

        # Symmetrize (numerical errors can break exact symmetry)
        M = 0.5 * (M + M.T)
        return M

    def coriolis_matrix(self, q: np.ndarray, dq: np.ndarray) -> np.ndarray:
        """
        Compute the Coriolis and centrifugal matrix C(q, dq).

        Uses Christoffel symbols of the first kind:
        C_{ij} = sum_k c_{ijk} * dq_k
        where c_{ijk} = 0.5 * (dM_{ij}/dq_k + dM_{ik}/dq_j - dM_{jk}/dq_i)

        Parameters
        ----------
        q : ndarray, shape (n,)
        dq : ndarray, shape (n,)

        Returns
        -------
        C : ndarray, shape (n, n)
        """
        q = np.asarray(q, dtype=float)
        dq = np.asarray(dq, dtype=float)
        n = self.n
        delta = 1e-8

        # Compute dM/dq_k numerically
        dMdq = np.zeros((n, n, n))
        for k in range(n):
            q_plus = q.copy()
            q_minus = q.copy()
            q_plus[k] += delta
            q_minus[k] -= delta
            M_plus = self.mass_matrix(q_plus)
            M_minus = self.mass_matrix(q_minus)
            dMdq[:, :, k] = (M_plus - M_minus) / (2.0 * delta)

        # Christoffel symbols
        C = np.zeros((n, n))
        for i in range(n):
            for j in range(n):
                cij = 0.0
                for k in range(n):
                    c_ijk = 0.5 * (dMdq[i, j, k] + dMdq[i, k, j] - dMdq[j, k, i])
                    cij += c_ijk * dq[k]
                C[i, j] = cij

        return C

    def gravity_vector(self, q: np.ndarray) -> np.ndarray:
        """
        Compute the gravity torque vector g(q).

        Parameters
        ----------
        q : ndarray, shape (n,)

        Returns
        -------
        g : ndarray, shape (n,)
        """
        q = np.asarray(q, dtype=float)
        n = self.n
        dq_zero = np.zeros(n)
        ddq_zero = np.zeros(n)

        # Gravity vector = inverse dynamics with zero velocity and acceleration
        # but we need to subtract friction (which is zero at zero velocity anyway)
        return self.newton_euler_inverse(q, dq_zero, ddq_zero)

    def friction_torque(self, dq: np.ndarray) -> np.ndarray:
        """
        Compute the friction torque vector.

        Parameters
        ----------
        dq : ndarray, shape (n,)

        Returns
        -------
        tau_f : ndarray, shape (n,)
        """
        dq = np.asarray(dq, dtype=float)
        return np.array([self.friction_models[i].torque(dq[i])
                         for i in range(self.n)])

    # ====================== Inverse Dynamics ======================

    def inverse_dynamics(self, q: np.ndarray, dq: np.ndarray,
                          ddq: np.ndarray) -> np.ndarray:
        """
        Compute joint torques from trajectory using the full equation:

            tau = M(q) @ ddq + C(q, dq) @ dq + g(q) + tau_friction(dq)

        This is equivalent to newton_euler_inverse but expressed in
        Lagrangian form.

        Parameters
        ----------
        q : ndarray, shape (n,)
        dq : ndarray, shape (n,)
        ddq : ndarray, shape (n,)

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        return self.newton_euler_inverse(q, dq, ddq)

    def inverse_dynamics_trajectory(self, t: np.ndarray, q: np.ndarray,
                                     dq: np.ndarray,
                                     ddq: np.ndarray) -> np.ndarray:
        """
        Compute torques along an entire trajectory.

        Parameters
        ----------
        t : ndarray, shape (N,)
            Time stamps.
        q : ndarray, shape (N, n)
            Joint positions.
        dq : ndarray, shape (N, n)
            Joint velocities.
        ddq : ndarray, shape (N, n)
            Joint accelerations.

        Returns
        -------
        tau : ndarray, shape (N, n)
        """
        N = len(t)
        n = self.n
        tau = np.zeros((N, n))
        for k in range(N):
            tau[k] = self.inverse_dynamics(q[k], dq[k], ddq[k])
        return tau

    # ====================== Forward Dynamics ======================

    def forward_dynamics(self, q: np.ndarray, dq: np.ndarray,
                          tau: np.ndarray) -> np.ndarray:
        """
        Compute joint accelerations from applied torques.

        Solves: ddq = M(q)^{-1} @ (tau - C(q,dq) @ dq - g(q) - tau_f(dq))

        This is the Articulated Body Algorithm equivalent using the
        Lagrangian formulation.

        Parameters
        ----------
        q : ndarray, shape (n,)
        dq : ndarray, shape (n,)
        tau : ndarray, shape (n,)
            Applied joint torques.

        Returns
        -------
        ddq : ndarray, shape (n,)
            Resulting joint accelerations.
        """
        q = np.asarray(q, dtype=float)
        dq = np.asarray(dq, dtype=float)
        tau = np.asarray(tau, dtype=float)

        M = self.mass_matrix(q)
        C = self.coriolis_matrix(q, dq)
        g = self.gravity_vector(q)
        tau_f = self.friction_torque(dq)

        # tau = M @ ddq + C @ dq + g + tau_f
        # ddq = M^{-1} @ (tau - C @ dq - g - tau_f)
        # Note: g already includes gravity, and newton_euler_inverse includes
        # friction, so we need to be careful not to double-count.
        # Here we use the Lagrangian form directly.
        rhs = tau - C @ dq - g - tau_f
        ddq = np.linalg.solve(M, rhs)
        return ddq

    def forward_dynamics_aba(self, q: np.ndarray, dq: np.ndarray,
                              tau: np.ndarray) -> np.ndarray:
        """
        Forward dynamics using the Articulated Body Algorithm (ABA).

        This is an O(n) algorithm for computing forward dynamics,
        more efficient than the O(n^3) approach of inverting M(q).

        For simplicity, this implementation uses the factored form:
        1. Compute bias forces (NE with ddq=0)
        2. Compute M(q) using composite rigid body
        3. Solve M @ ddq = tau - bias

        Parameters
        ----------
        q : ndarray, shape (n,)
        dq : ndarray, shape (n,)
        tau : ndarray, shape (n,)

        Returns
        -------
        ddq : ndarray, shape (n,)
        """
        q = np.asarray(q, dtype=float)
        dq = np.asarray(dq, dtype=float)
        tau = np.asarray(tau, dtype=float)

        # Bias forces: tau_bias = NE(q, dq, 0)
        ddq_zero = np.zeros(self.n)
        tau_bias = self.newton_euler_inverse(q, dq, ddq_zero)

        # Mass matrix
        M = self.mass_matrix(q)

        # Solve for accelerations
        ddq = np.linalg.solve(M, tau - tau_bias)
        return ddq

    # ====================== Simulation ======================

    def simulate(self, q0: np.ndarray, dq0: np.ndarray,
                  tau_func, t_span: Tuple[float, float],
                  dt: float = 0.001) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
        """
        Simulate the robot dynamics using RK4 integration.

        Parameters
        ----------
        q0 : ndarray, shape (n,)
            Initial joint positions.
        dq0 : ndarray, shape (n,)
            Initial joint velocities.
        tau_func : callable
            tau_func(t, q, dq) -> ndarray (n,) applied torques.
        t_span : (t_start, t_end)
        dt : float
            Integration time step.

        Returns
        -------
        t : ndarray, shape (N,)
        q : ndarray, shape (N, n)
        dq : ndarray, shape (N, n)
        """
        t_start, t_end = t_span
        t_arr = np.arange(t_start, t_end + dt * 0.5, dt)
        N = len(t_arr)
        n = self.n

        q_arr = np.zeros((N, n))
        dq_arr = np.zeros((N, n))
        q_arr[0] = np.asarray(q0, dtype=float)
        dq_arr[0] = np.asarray(dq0, dtype=float)

        for k in range(N - 1):
            tk = t_arr[k]
            qk = q_arr[k]
            dqk = dq_arr[k]

            # RK4 integration
            def deriv(t_val, q_val, dq_val):
                tau_val = tau_func(t_val, q_val, dq_val)
                ddq_val = self.forward_dynamics_aba(q_val, dq_val, tau_val)
                return dq_val, ddq_val

            k1_q, k1_dq = deriv(tk, qk, dqk)
            k2_q, k2_dq = deriv(tk + 0.5 * dt,
                                 qk + 0.5 * dt * k1_q,
                                 dqk + 0.5 * dt * k1_dq)
            k3_q, k3_dq = deriv(tk + 0.5 * dt,
                                 qk + 0.5 * dt * k2_q,
                                 dqk + 0.5 * dt * k2_dq)
            k4_q, k4_dq = deriv(tk + dt,
                                 qk + dt * k3_q,
                                 dqk + dt * k3_dq)

            q_arr[k + 1] = qk + (dt / 6.0) * (k1_q + 2*k2_q + 2*k3_q + k4_q)
            dq_arr[k + 1] = dqk + (dt / 6.0) * (k1_dq + 2*k2_dq + 2*k3_dq + k4_dq)

        return t_arr, q_arr, dq_arr

    # ====================== Energy Computation ======================

    def kinetic_energy(self, q: np.ndarray, dq: np.ndarray) -> float:
        """
        Compute the total kinetic energy: T = 0.5 * dq^T @ M(q) @ dq.

        Parameters
        ----------
        q : ndarray, shape (n,)
        dq : ndarray, shape (n,)

        Returns
        -------
        T : float
            Kinetic energy (Joules).
        """
        dq = np.asarray(dq, dtype=float)
        M = self.mass_matrix(q)
        return float(0.5 * dq @ M @ dq)

    def potential_energy(self, q: np.ndarray) -> float:
        """
        Compute the total gravitational potential energy.

        V = -sum_i m_i * g^T @ p_com_i

        Parameters
        ----------
        q : ndarray, shape (n,)

        Returns
        -------
        V : float
            Potential energy (Joules).
        """
        q = np.asarray(q, dtype=float)
        frames = self._fk_all(q)
        V = 0.0
        for i in range(self.n):
            li = self.link_inertias[i]
            R_i = frames[i + 1][:3, :3]
            p_i = frames[i + 1][:3, 3]
            # Center of mass in world frame
            p_com_world = p_i + R_i @ li.com
            V += -li.mass * np.dot(self.gravity, p_com_world)
        return float(V)

    def total_energy(self, q: np.ndarray, dq: np.ndarray) -> float:
        """
        Compute total mechanical energy: E = T + V.

        Parameters
        ----------
        q : ndarray, shape (n,)
        dq : ndarray, shape (n,)

        Returns
        -------
        E : float
        """
        return self.kinetic_energy(q, dq) + self.potential_energy(q)

    def energy_trajectory(self, q: np.ndarray,
                           dq: np.ndarray) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
        """
        Compute kinetic, potential, and total energy along a trajectory.

        Parameters
        ----------
        q : ndarray, shape (N, n)
        dq : ndarray, shape (N, n)

        Returns
        -------
        T_arr : ndarray, shape (N,)
        V_arr : ndarray, shape (N,)
        E_arr : ndarray, shape (N,)
        """
        N = q.shape[0]
        T_arr = np.zeros(N)
        V_arr = np.zeros(N)
        for k in range(N):
            T_arr[k] = self.kinetic_energy(q[k], dq[k])
            V_arr[k] = self.potential_energy(q[k])
        return T_arr, V_arr, T_arr + V_arr


# ====================== Standalone Functions ======================

def newton_euler_inverse_dynamics(q, dq, ddq, dh_params, link_inertias,
                                   gravity=None, friction_models=None):
    """
    Standalone Newton-Euler inverse dynamics.

    Parameters
    ----------
    q, dq, ddq : ndarray, shape (n,)
    dh_params : list of (a, alpha, d, theta_offset)
    link_inertias : list of LinkInertia
    gravity : array-like (3,) or None
    friction_models : list or None

    Returns
    -------
    tau : ndarray, shape (n,)
    """
    model = RobotDynamics(dh_params, link_inertias, gravity, friction_models)
    return model.newton_euler_inverse(q, dq, ddq)


def compute_mass_matrix(q, dh_params, link_inertias, gravity=None):
    """
    Standalone mass matrix computation.

    Parameters
    ----------
    q : ndarray, shape (n,)
    dh_params : list of (a, alpha, d, theta_offset)
    link_inertias : list of LinkInertia

    Returns
    -------
    M : ndarray, shape (n, n)
    """
    model = RobotDynamics(dh_params, link_inertias, gravity)
    return model.mass_matrix(q)


def compute_gravity_vector(q, dh_params, link_inertias, gravity=None):
    """
    Standalone gravity vector computation.

    Parameters
    ----------
    q : ndarray, shape (n,)
    dh_params : list of (a, alpha, d, theta_offset)
    link_inertias : list of LinkInertia

    Returns
    -------
    g : ndarray, shape (n,)
    """
    model = RobotDynamics(dh_params, link_inertias, gravity)
    return model.gravity_vector(q)


def uniform_link_inertia(mass: float, length: float,
                          radius: float = 0.05) -> LinkInertia:
    """
    Create a LinkInertia for a uniform-density cylindrical link.

    The cylinder is aligned along the x-axis with center of mass at
    (length/2, 0, 0).

    Parameters
    ----------
    mass : float
        Link mass (kg).
    length : float
        Link length (m).
    radius : float
        Link radius (m).

    Returns
    -------
    li : LinkInertia
    """
    com = np.array([length / 2.0, 0.0, 0.0])
    # Inertia of a cylinder about its center of mass
    Ixx = (1.0 / 12.0) * mass * (3.0 * radius**2 + length**2)
    Iyy = Ixx
    Izz = 0.5 * mass * radius**2
    inertia = np.diag([Ixx, Iyy, Izz])
    return LinkInertia(mass, com, inertia)


def point_mass_link_inertia(mass: float, position) -> LinkInertia:
    """
    Create a LinkInertia for a point mass at a given position.

    Parameters
    ----------
    mass : float
    position : array-like, shape (3,)

    Returns
    -------
    li : LinkInertia
    """
    pos = np.asarray(position, dtype=float).ravel()[:3]
    # Point mass has zero inertia about its own center
    return LinkInertia(mass, pos, np.zeros((3, 3)))


__all__ = [
    'LinkInertia',
    'CoulombViscousFriction',
    'StribeckFriction',
    'RobotDynamics',
    'newton_euler_inverse_dynamics',
    'compute_mass_matrix',
    'compute_gravity_vector',
    'uniform_link_inertia',
    'point_mass_link_inertia',
]
