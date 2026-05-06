"""
Robotics Control Module

Joint-space and task-space controllers for robot manipulators:
PID with anti-windup, computed torque, impedance control, force/torque
control, operational space control, and adaptive control.  Pure NumPy.
"""

import numpy as np
from typing import Optional, Tuple, Callable


# ====================== PID Joint Controller ======================

class PIDJointController:
    """
    PID controller for independent joint-space control with anti-windup.

    Each joint has its own Kp, Ki, Kd gains.  Integrator anti-windup
    uses clamping: the integrator is frozen when the output is saturated
    and the integrator would make it worse.

    Parameters
    ----------
    n_joints : int
        Number of joints.
    Kp : ndarray, shape (n,)
        Proportional gains.
    Ki : ndarray, shape (n,)
        Integral gains.
    Kd : ndarray, shape (n,)
        Derivative gains.
    tau_max : ndarray, shape (n,), optional
        Torque saturation limits (symmetric).  None means no limit.
    integrator_max : ndarray, shape (n,), optional
        Maximum absolute integrator accumulation per joint.
    """

    def __init__(self, n_joints: int, Kp: np.ndarray, Ki: np.ndarray,
                 Kd: np.ndarray, tau_max: Optional[np.ndarray] = None,
                 integrator_max: Optional[np.ndarray] = None):
        self.n = n_joints
        self.Kp = np.asarray(Kp, dtype=float)
        self.Ki = np.asarray(Ki, dtype=float)
        self.Kd = np.asarray(Kd, dtype=float)
        self.tau_max = np.asarray(tau_max, dtype=float) if tau_max is not None else None
        self.integrator_max = (np.asarray(integrator_max, dtype=float)
                               if integrator_max is not None else None)
        self._integral = np.zeros(n_joints)
        self._prev_error = np.zeros(n_joints)
        self._initialized = False

    def reset(self):
        """Reset integrator and previous error state."""
        self._integral[:] = 0.0
        self._prev_error[:] = 0.0
        self._initialized = False

    def compute(self, q_des: np.ndarray, dq_des: np.ndarray,
                q: np.ndarray, dq: np.ndarray,
                dt: float,
                ddq_des: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Compute PID torque command.

        Parameters
        ----------
        q_des : ndarray, shape (n,)
            Desired joint positions.
        dq_des : ndarray, shape (n,)
            Desired joint velocities.
        q : ndarray, shape (n,)
            Current joint positions.
        dq : ndarray, shape (n,)
            Current joint velocities.
        dt : float
            Time step.
        ddq_des : ndarray, optional
            Desired joint accelerations (unused in basic PID, kept for API).

        Returns
        -------
        tau : ndarray, shape (n,)
            Joint torque commands.
        """
        e = q_des - q
        de = dq_des - dq

        # Integrate with trapezoidal rule
        if self._initialized:
            self._integral += 0.5 * (e + self._prev_error) * dt
        else:
            self._initialized = True

        # Clamp integrator
        if self.integrator_max is not None:
            self._integral = np.clip(self._integral,
                                     -self.integrator_max,
                                     self.integrator_max)

        # PID output
        tau = self.Kp * e + self.Ki * self._integral + self.Kd * de

        # Anti-windup: if saturated and integrator pushes further, freeze it
        if self.tau_max is not None:
            for j in range(self.n):
                if abs(tau[j]) > self.tau_max[j]:
                    # Check if integrator contributes to saturation
                    if tau[j] * self._integral[j] > 0:
                        # Undo last integration step
                        if self._initialized:
                            self._integral[j] -= 0.5 * (e[j] + self._prev_error[j]) * dt
            tau = np.clip(tau, -self.tau_max, self.tau_max)

        self._prev_error = e.copy()
        return tau

    def compute_with_feedforward(self, q_des: np.ndarray, dq_des: np.ndarray,
                                 ddq_des: np.ndarray,
                                 q: np.ndarray, dq: np.ndarray,
                                 dt: float,
                                 gravity_comp: Optional[np.ndarray] = None
                                 ) -> np.ndarray:
        """
        PID with feedforward acceleration and optional gravity compensation.

        tau = Kp*e + Ki*int(e) + Kd*de + ff_ddq + gravity

        Parameters
        ----------
        q_des, dq_des, ddq_des : ndarray, shape (n,)
        q, dq : ndarray, shape (n,)
        dt : float
        gravity_comp : ndarray, shape (n,), optional
            Gravity torque vector g(q).

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        tau_pid = self.compute(q_des, dq_des, q, dq, dt)
        tau = tau_pid + ddq_des  # feedforward (assumes unit inertia scaling)
        if gravity_comp is not None:
            tau = tau + gravity_comp
        if self.tau_max is not None:
            tau = np.clip(tau, -self.tau_max, self.tau_max)
        return tau


# ====================== Computed Torque Controller ======================

class ComputedTorqueController:
    """
    Computed torque (inverse dynamics) controller.

    Uses the full robot dynamics model to linearise and decouple the
    system, then applies PD control in the linearised space:

        tau = M(q) * (ddq_des + Kp*e + Kd*de) + C(q,dq)*dq + g(q)

    Parameters
    ----------
    Kp : ndarray, shape (n,)
        Position gains.
    Kd : ndarray, shape (n,)
        Velocity gains.
    dynamics_func : callable
        Function(q, dq, ddq) -> tau that computes inverse dynamics.
        Alternatively, provide mass_matrix_func, coriolis_func, gravity_func.
    mass_matrix_func : callable, optional
        Function(q) -> M, shape (n, n).
    coriolis_func : callable, optional
        Function(q, dq) -> C, shape (n, n).
    gravity_func : callable, optional
        Function(q) -> g, shape (n,).
    """

    def __init__(self, Kp: np.ndarray, Kd: np.ndarray,
                 dynamics_func: Optional[Callable] = None,
                 mass_matrix_func: Optional[Callable] = None,
                 coriolis_func: Optional[Callable] = None,
                 gravity_func: Optional[Callable] = None):
        self.Kp = np.asarray(Kp, dtype=float)
        self.Kd = np.asarray(Kd, dtype=float)
        self.dynamics_func = dynamics_func
        self.M_func = mass_matrix_func
        self.C_func = coriolis_func
        self.g_func = gravity_func

    def compute(self, q_des: np.ndarray, dq_des: np.ndarray,
                ddq_des: np.ndarray,
                q: np.ndarray, dq: np.ndarray) -> np.ndarray:
        """
        Compute the computed-torque control signal.

        Parameters
        ----------
        q_des, dq_des, ddq_des : ndarray, shape (n,)
            Desired trajectory state.
        q, dq : ndarray, shape (n,)
            Current state.

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        e = q_des - q
        de = dq_des - dq
        ddq_cmd = ddq_des + self.Kp * e + self.Kd * de

        if self.M_func is not None:
            M = self.M_func(q)
            tau = M @ ddq_cmd
            if self.C_func is not None:
                C = self.C_func(q, dq)
                tau += C @ dq
            if self.g_func is not None:
                tau += self.g_func(q)
        elif self.dynamics_func is not None:
            # Use inverse dynamics with the commanded acceleration
            tau = self.dynamics_func(q, dq, ddq_cmd)
        else:
            # Fallback: no model, just PD
            tau = ddq_cmd
        return tau

    def compute_with_friction(self, q_des: np.ndarray, dq_des: np.ndarray,
                              ddq_des: np.ndarray,
                              q: np.ndarray, dq: np.ndarray,
                              friction_func: Optional[Callable] = None
                              ) -> np.ndarray:
        """
        Computed torque with friction compensation.

        Parameters
        ----------
        q_des, dq_des, ddq_des : ndarray
        q, dq : ndarray
        friction_func : callable, optional
            Function(dq) -> tau_friction.

        Returns
        -------
        tau : ndarray
        """
        tau = self.compute(q_des, dq_des, ddq_des, q, dq)
        if friction_func is not None:
            tau += friction_func(dq)
        return tau


# ====================== Impedance Controller ======================

class ImpedanceController:
    """
    Cartesian impedance controller.

    Implements the desired impedance relationship:
        F = Md*(ddx_des - ddx) + Bd*(dx_des - dx) + Kd*(x_des - x)

    The controller computes joint torques via:
        tau = J^T * F + g(q)

    where J is the geometric Jacobian and g(q) is gravity compensation.

    Parameters
    ----------
    Md : ndarray, shape (m, m)
        Desired inertia matrix (m = task space dimension, typically 6).
    Bd : ndarray, shape (m, m)
        Desired damping matrix.
    Kd : ndarray, shape (m, m)
        Desired stiffness matrix.
    """

    def __init__(self, Md: np.ndarray, Bd: np.ndarray, Kd: np.ndarray):
        self.Md = np.asarray(Md, dtype=float)
        self.Bd = np.asarray(Bd, dtype=float)
        self.Kd = np.asarray(Kd, dtype=float)

    def compute(self, x_des: np.ndarray, dx_des: np.ndarray,
                ddx_des: np.ndarray,
                x: np.ndarray, dx: np.ndarray,
                J: np.ndarray,
                gravity: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Compute impedance control torques.

        Parameters
        ----------
        x_des : ndarray, shape (m,)
            Desired task-space pose (position + orientation error).
        dx_des : ndarray, shape (m,)
            Desired task-space velocity.
        ddx_des : ndarray, shape (m,)
            Desired task-space acceleration.
        x : ndarray, shape (m,)
            Current task-space pose.
        dx : ndarray, shape (m,)
            Current task-space velocity.
        J : ndarray, shape (m, n)
            Jacobian matrix.
        gravity : ndarray, shape (n,), optional
            Gravity compensation torques.

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        ex = x_des - x
        edx = dx_des - dx
        # Desired wrench
        F = self.Md @ ddx_des + self.Bd @ edx + self.Kd @ ex
        tau = J.T @ F
        if gravity is not None:
            tau += gravity
        return tau

    def compute_with_nullspace(self, x_des: np.ndarray, dx_des: np.ndarray,
                               ddx_des: np.ndarray,
                               x: np.ndarray, dx: np.ndarray,
                               q: np.ndarray, dq: np.ndarray,
                               q0: np.ndarray,
                               J: np.ndarray, M: np.ndarray,
                               gravity: Optional[np.ndarray] = None,
                               Kn: float = 10.0,
                               Dn: float = 2.0) -> np.ndarray:
        """
        Impedance control with null-space posture regulation.

        tau = J^T * F + N^T * tau_null + g(q)

        where N = I - J^# J is the null-space projector and
        tau_null = Kn*(q0 - q) - Dn*dq.

        Parameters
        ----------
        x_des, dx_des, ddx_des : ndarray, shape (m,)
        x, dx : ndarray, shape (m,)
        q, dq : ndarray, shape (n,)
        q0 : ndarray, shape (n,)
            Desired null-space posture.
        J : ndarray, shape (m, n)
        M : ndarray, shape (n, n)
            Joint-space mass matrix.
        gravity : ndarray, shape (n,), optional
        Kn : float
            Null-space stiffness.
        Dn : float
            Null-space damping.

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        ex = x_des - x
        edx = dx_des - dx
        F = self.Md @ ddx_des + self.Bd @ edx + self.Kd @ ex
        tau_task = J.T @ F
        # Null-space projection
        n = len(q)
        J_pinv = np.linalg.pinv(J)
        N = np.eye(n) - J_pinv @ J
        tau_null = Kn * (q0 - q) - Dn * dq
        tau = tau_task + N.T @ tau_null
        if gravity is not None:
            tau += gravity
        return tau


# ====================== Force/Torque Controller ======================

class ForceController:
    """
    Explicit force/torque controller for hybrid position/force control.

    Implements the hybrid control scheme where certain task-space
    directions are force-controlled and others are position-controlled.

    The selection matrix S selects force-controlled directions:
        tau = J^T * (S * F_cmd + (I-S) * F_pos) + g(q)

    Parameters
    ----------
    Kf : ndarray, shape (m, m)
        Force control gains.
    Ki_f : ndarray, shape (m, m)
        Force integral gains.
    Kp : ndarray, shape (m, m)
        Position control gains (for position-controlled directions).
    Kd : ndarray, shape (m, m)
        Position damping gains.
    selection : ndarray, shape (m,)
        Binary selection vector: 1 = force controlled, 0 = position controlled.
    """

    def __init__(self, Kf: np.ndarray, Ki_f: np.ndarray,
                 Kp: np.ndarray, Kd: np.ndarray,
                 selection: np.ndarray):
        self.Kf = np.asarray(Kf, dtype=float)
        self.Ki_f = np.asarray(Ki_f, dtype=float)
        self.Kp = np.asarray(Kp, dtype=float)
        self.Kd = np.asarray(Kd, dtype=float)
        self.S = np.diag(np.asarray(selection, dtype=float))
        self.S_bar = np.eye(len(selection)) - self.S
        self._force_integral = np.zeros(len(selection))

    def reset(self):
        """Reset force integrator."""
        self._force_integral[:] = 0.0

    def compute(self, F_des: np.ndarray, F_meas: np.ndarray,
                x_des: np.ndarray, x: np.ndarray,
                dx_des: np.ndarray, dx: np.ndarray,
                J: np.ndarray, dt: float,
                gravity: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Compute hybrid force/position control torques.

        Parameters
        ----------
        F_des : ndarray, shape (m,)
            Desired force/wrench.
        F_meas : ndarray, shape (m,)
            Measured force/wrench from sensor.
        x_des, x : ndarray, shape (m,)
            Desired and current task-space pose.
        dx_des, dx : ndarray, shape (m,)
            Desired and current task-space velocity.
        J : ndarray, shape (m, n)
            Jacobian.
        dt : float
            Time step.
        gravity : ndarray, shape (n,), optional

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        # Force error
        ef = F_des - F_meas
        self._force_integral += ef * dt
        F_force = self.Kf @ ef + self.Ki_f @ self._force_integral

        # Position control
        ex = x_des - x
        edx = dx_des - dx
        F_pos = self.Kp @ ex + self.Kd @ edx

        # Hybrid combination
        F_total = self.S @ F_force + self.S_bar @ F_pos
        tau = J.T @ F_total
        if gravity is not None:
            tau += gravity
        return tau


class AdmittanceController:
    """
    Admittance controller: modifies desired position based on measured force.

    Given a measured external force, computes a position correction:
        Md * ddx_c + Bd * dx_c + Kd * x_c = F_ext

    The corrected desired position is x_des_new = x_des + x_c.

    Parameters
    ----------
    Md : ndarray, shape (m, m)
        Virtual inertia.
    Bd : ndarray, shape (m, m)
        Virtual damping.
    Kd : ndarray, shape (m, m)
        Virtual stiffness.
    dt : float
        Control time step.
    """

    def __init__(self, Md: np.ndarray, Bd: np.ndarray, Kd: np.ndarray,
                 dt: float):
        self.Md = np.asarray(Md, dtype=float)
        self.Bd = np.asarray(Bd, dtype=float)
        self.Kd = np.asarray(Kd, dtype=float)
        self.dt = dt
        m = self.Md.shape[0]
        self._x_c = np.zeros(m)
        self._dx_c = np.zeros(m)

    def reset(self):
        """Reset compliance state."""
        self._x_c[:] = 0.0
        self._dx_c[:] = 0.0

    def compute(self, x_des: np.ndarray, F_ext: np.ndarray
                ) -> Tuple[np.ndarray, np.ndarray]:
        """
        Compute corrected desired position.

        Parameters
        ----------
        x_des : ndarray, shape (m,)
            Original desired position.
        F_ext : ndarray, shape (m,)
            Measured external force.

        Returns
        -------
        x_des_new : ndarray, shape (m,)
            Corrected desired position.
        dx_des_new : ndarray, shape (m,)
            Corrected desired velocity.
        """
        # Solve: Md * ddx_c = F_ext - Bd * dx_c - Kd * x_c
        Md_inv = np.linalg.inv(self.Md)
        ddx_c = Md_inv @ (F_ext - self.Bd @ self._dx_c - self.Kd @ self._x_c)
        # Euler integration
        self._dx_c += ddx_c * self.dt
        self._x_c += self._dx_c * self.dt
        return x_des + self._x_c, self._dx_c.copy()


# ====================== Operational Space Controller ======================

class OperationalSpaceController:
    """
    Operational (task) space controller.

    Implements the dynamically consistent operational space formulation:

        tau = J^T * Lambda * (ddx_des + Kp*ex + Kd*edx) + J^T * mu + J^T * p + N^T * tau_0

    where:
        Lambda = (J * M^{-1} * J^T)^{-1}   (task-space inertia)
        mu = Lambda * J * M^{-1} * C * dq - Lambda * dJ * dq  (task-space Coriolis)
        p = Lambda * J * M^{-1} * g   (task-space gravity)
        N = I - J^T * Lambda * J * M^{-1}  (dynamically consistent null-space)

    Parameters
    ----------
    Kp : ndarray, shape (m, m)
        Task-space proportional gains.
    Kd : ndarray, shape (m, m)
        Task-space derivative gains.
    """

    def __init__(self, Kp: np.ndarray, Kd: np.ndarray):
        self.Kp = np.asarray(Kp, dtype=float)
        self.Kd = np.asarray(Kd, dtype=float)

    def compute(self, x_des: np.ndarray, dx_des: np.ndarray,
                ddx_des: np.ndarray,
                x: np.ndarray, dx: np.ndarray,
                q: np.ndarray, dq: np.ndarray,
                J: np.ndarray, M: np.ndarray,
                C: np.ndarray, g: np.ndarray,
                dJ: Optional[np.ndarray] = None,
                tau_null: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Compute operational space control torques.

        Parameters
        ----------
        x_des, dx_des, ddx_des : ndarray, shape (m,)
            Desired task-space trajectory.
        x, dx : ndarray, shape (m,)
            Current task-space state.
        q, dq : ndarray, shape (n,)
            Current joint state.
        J : ndarray, shape (m, n)
            Jacobian.
        M : ndarray, shape (n, n)
            Mass matrix.
        C : ndarray, shape (n, n)
            Coriolis matrix.
        g : ndarray, shape (n,)
            Gravity vector.
        dJ : ndarray, shape (m, n), optional
            Time derivative of Jacobian.  If None, assumed zero.
        tau_null : ndarray, shape (n,), optional
            Null-space torque (e.g., posture regulation).

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        n = len(q)
        m = J.shape[0]
        M_inv = np.linalg.inv(M)
        # Task-space inertia
        JMinvJT = J @ M_inv @ J.T
        Lambda = np.linalg.inv(JMinvJT + 1e-10 * np.eye(m))
        # Task-space error
        ex = x_des - x
        edx = dx_des - dx
        # Commanded task-space acceleration
        ddx_cmd = ddx_des + self.Kp @ ex + self.Kd @ edx
        # Task-space forces
        F = Lambda @ ddx_cmd
        # Coriolis compensation in task space
        mu = Lambda @ J @ M_inv @ (C @ dq)
        if dJ is not None:
            mu -= Lambda @ (dJ @ dq)
        # Gravity compensation in task space
        p = Lambda @ J @ M_inv @ g
        # Total task-space wrench
        F_total = F + mu + p
        tau = J.T @ F_total
        # Null-space projection (dynamically consistent)
        if tau_null is not None:
            Jbar = M_inv @ J.T @ Lambda  # dynamically consistent pseudo-inverse
            N = np.eye(n) - J.T @ Jbar.T
            tau += N @ tau_null
        return tau

    def compute_simplified(self, x_des: np.ndarray, dx_des: np.ndarray,
                           x: np.ndarray, dx: np.ndarray,
                           J: np.ndarray,
                           gravity: Optional[np.ndarray] = None) -> np.ndarray:
        """
        Simplified operational space PD control (no dynamics model).

        tau = J^T * (Kp * ex + Kd * edx) + g(q)

        Parameters
        ----------
        x_des, dx_des : ndarray, shape (m,)
        x, dx : ndarray, shape (m,)
        J : ndarray, shape (m, n)
        gravity : ndarray, shape (n,), optional

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        ex = x_des - x
        edx = dx_des - dx
        F = self.Kp @ ex + self.Kd @ edx
        tau = J.T @ F
        if gravity is not None:
            tau += gravity
        return tau


# ====================== Adaptive Controller ======================

class AdaptiveController:
    """
    Model-reference adaptive controller (MRAC) for robot manipulators.

    Adapts the parameter vector a_hat online so that the robot tracks
    a reference model despite parametric uncertainty.  Uses the
    regressor-based formulation:

        tau = Y(q, dq, dqr, ddqr) * a_hat + Kd * s

    where s = dq_des - dq + Lambda*(q_des - q) is the composite error,
    dqr = dq_des + Lambda*(q_des - q) is the reference velocity,
    ddqr = ddq_des + Lambda*(dq_des - dq) is the reference acceleration,
    and Y is the regressor matrix such that M*ddqr + C*dqr + g = Y*a.

    The adaptation law is:
        da_hat/dt = -Gamma * Y^T * s

    Parameters
    ----------
    n_joints : int
    n_params : int
        Number of dynamic parameters.
    Kd : ndarray, shape (n, n)
        Sliding surface gain matrix (positive definite).
    Lambda : ndarray, shape (n, n)
        Error surface gain matrix (positive definite).
    Gamma : ndarray, shape (p, p)
        Adaptation gain matrix (positive definite).
    regressor_func : callable
        Function(q, dq, dqr, ddqr) -> Y, shape (n, p).
    a_hat_init : ndarray, shape (p,), optional
        Initial parameter estimate.
    """

    def __init__(self, n_joints: int, n_params: int,
                 Kd: np.ndarray, Lambda: np.ndarray, Gamma: np.ndarray,
                 regressor_func: Callable,
                 a_hat_init: Optional[np.ndarray] = None):
        self.n = n_joints
        self.p = n_params
        self.Kd = np.asarray(Kd, dtype=float)
        self.Lambda = np.asarray(Lambda, dtype=float)
        self.Gamma = np.asarray(Gamma, dtype=float)
        self.regressor_func = regressor_func
        if a_hat_init is not None:
            self.a_hat = np.asarray(a_hat_init, dtype=float).copy()
        else:
            self.a_hat = np.zeros(n_params)

    def reset(self, a_hat_init: Optional[np.ndarray] = None):
        """Reset parameter estimates."""
        if a_hat_init is not None:
            self.a_hat = np.asarray(a_hat_init, dtype=float).copy()
        else:
            self.a_hat[:] = 0.0

    def compute(self, q_des: np.ndarray, dq_des: np.ndarray,
                ddq_des: np.ndarray,
                q: np.ndarray, dq: np.ndarray,
                dt: float) -> np.ndarray:
        """
        Compute adaptive control torque and update parameters.

        Parameters
        ----------
        q_des, dq_des, ddq_des : ndarray, shape (n,)
        q, dq : ndarray, shape (n,)
        dt : float

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        e = q_des - q
        de = dq_des - dq
        # Composite error (sliding surface)
        s = de + self.Lambda @ e
        # Reference velocity and acceleration
        dqr = dq_des + self.Lambda @ e
        ddqr = ddq_des + self.Lambda @ de
        # Regressor
        Y = self.regressor_func(q, dq, dqr, ddqr)
        # Control torque
        tau = Y @ self.a_hat + self.Kd @ s
        # Adaptation law (gradient descent on Lyapunov function)
        da_hat = -self.Gamma @ Y.T @ s
        self.a_hat += da_hat * dt
        return tau

    def compute_with_projection(self, q_des: np.ndarray, dq_des: np.ndarray,
                                ddq_des: np.ndarray,
                                q: np.ndarray, dq: np.ndarray,
                                dt: float,
                                a_min: np.ndarray,
                                a_max: np.ndarray) -> np.ndarray:
        """
        Adaptive control with parameter projection to keep estimates bounded.

        Parameters
        ----------
        q_des, dq_des, ddq_des : ndarray, shape (n,)
        q, dq : ndarray, shape (n,)
        dt : float
        a_min, a_max : ndarray, shape (p,)
            Lower and upper bounds on parameter estimates.

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        e = q_des - q
        de = dq_des - dq
        s = de + self.Lambda @ e
        dqr = dq_des + self.Lambda @ e
        ddqr = ddq_des + self.Lambda @ de
        Y = self.regressor_func(q, dq, dqr, ddqr)
        tau = Y @ self.a_hat + self.Kd @ s
        # Adaptation with projection
        da_hat = -self.Gamma @ Y.T @ s
        a_new = self.a_hat + da_hat * dt
        # Project back into bounds
        self.a_hat = np.clip(a_new, a_min, a_max)
        return tau


# ====================== Sliding Mode Controller ======================

class SlidingModeController:
    """
    Sliding mode controller for robust trajectory tracking.

    Uses a discontinuous control law to enforce sliding on the surface
    s = de + Lambda * e = 0:

        tau = M(q) * (ddq_des + Lambda*de) + C(q,dq)*dq + g(q) + K*sign(s)

    With optional boundary layer (saturation) to reduce chattering.

    Parameters
    ----------
    Lambda : ndarray, shape (n, n)
        Sliding surface slope.
    K : ndarray, shape (n, n)
        Switching gain (positive definite).
    boundary_layer : float, optional
        Width of the boundary layer for saturation function.
        If None, uses pure sign function (chattering).
    """

    def __init__(self, Lambda: np.ndarray, K: np.ndarray,
                 boundary_layer: Optional[float] = None):
        self.Lambda = np.asarray(Lambda, dtype=float)
        self.K = np.asarray(K, dtype=float)
        self.phi = boundary_layer

    def _sat(self, s: np.ndarray) -> np.ndarray:
        """Saturation function (smooth approximation of sign)."""
        if self.phi is None or self.phi <= 0:
            return np.sign(s)
        return np.clip(s / self.phi, -1.0, 1.0)

    def compute(self, q_des: np.ndarray, dq_des: np.ndarray,
                ddq_des: np.ndarray,
                q: np.ndarray, dq: np.ndarray,
                M: np.ndarray, C: np.ndarray, g: np.ndarray) -> np.ndarray:
        """
        Compute sliding mode control torques.

        Parameters
        ----------
        q_des, dq_des, ddq_des : ndarray, shape (n,)
        q, dq : ndarray, shape (n,)
        M : ndarray, shape (n, n)
        C : ndarray, shape (n, n)
        g : ndarray, shape (n,)

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        e = q_des - q
        de = dq_des - dq
        s = de + self.Lambda @ e
        # Equivalent control (model-based)
        ddq_eq = ddq_des + self.Lambda @ de
        tau_eq = M @ ddq_eq + C @ dq + g
        # Switching control
        tau_sw = self.K @ self._sat(s)
        return tau_eq + tau_sw


# ====================== Gravity Compensation Controller ======================

class GravityCompensationController:
    """
    Simple gravity compensation with PD feedback.

    tau = Kp * (q_des - q) + Kd * (dq_des - dq) + g(q)

    Parameters
    ----------
    Kp : ndarray, shape (n,) or (n, n)
    Kd : ndarray, shape (n,) or (n, n)
    gravity_func : callable
        Function(q) -> g, shape (n,).
    """

    def __init__(self, Kp: np.ndarray, Kd: np.ndarray,
                 gravity_func: Callable):
        Kp = np.asarray(Kp, dtype=float)
        Kd = np.asarray(Kd, dtype=float)
        if Kp.ndim == 1:
            self.Kp = np.diag(Kp)
        else:
            self.Kp = Kp
        if Kd.ndim == 1:
            self.Kd = np.diag(Kd)
        else:
            self.Kd = Kd
        self.gravity_func = gravity_func

    def compute(self, q_des: np.ndarray, dq_des: np.ndarray,
                q: np.ndarray, dq: np.ndarray) -> np.ndarray:
        """
        Compute gravity-compensated PD torques.

        Parameters
        ----------
        q_des, dq_des : ndarray, shape (n,)
        q, dq : ndarray, shape (n,)

        Returns
        -------
        tau : ndarray, shape (n,)
        """
        e = q_des - q
        de = dq_des - dq
        return self.Kp @ e + self.Kd @ de + self.gravity_func(q)


# ====================== Trajectory Tracking Simulation ======================

def simulate_controlled(dynamics_func: Callable,
                        controller_func: Callable,
                        q0: np.ndarray, dq0: np.ndarray,
                        t_span: Tuple[float, float],
                        dt: float,
                        q_des_func: Optional[Callable] = None,
                        dq_des_func: Optional[Callable] = None,
                        ddq_des_func: Optional[Callable] = None
                        ) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    Simulate a controlled robot using RK4 integration.

    Parameters
    ----------
    dynamics_func : callable
        Function(q, dq, tau) -> ddq.  Forward dynamics.
    controller_func : callable
        Function(t, q, dq, q_des, dq_des, ddq_des) -> tau.
    q0 : ndarray, shape (n,)
        Initial joint positions.
    dq0 : ndarray, shape (n,)
        Initial joint velocities.
    t_span : tuple (t_start, t_end)
    dt : float
        Integration time step.
    q_des_func : callable, optional
        Function(t) -> q_des.  If None, uses q0.
    dq_des_func : callable, optional
        Function(t) -> dq_des.  If None, uses zeros.
    ddq_des_func : callable, optional
        Function(t) -> ddq_des.  If None, uses zeros.

    Returns
    -------
    t_vec : ndarray, shape (N,)
    q_hist : ndarray, shape (N, n)
    dq_hist : ndarray, shape (N, n)
    tau_hist : ndarray, shape (N, n)
    """
    n = len(q0)
    t_start, t_end = t_span
    N = int(np.ceil((t_end - t_start) / dt)) + 1
    t_vec = np.linspace(t_start, t_end, N)
    q_hist = np.zeros((N, n))
    dq_hist = np.zeros((N, n))
    tau_hist = np.zeros((N, n))

    q = np.asarray(q0, dtype=float).copy()
    dq_val = np.asarray(dq0, dtype=float).copy()
    q_hist[0] = q
    dq_hist[0] = dq_val

    def _get_des(t):
        qd = q0 if q_des_func is None else q_des_func(t)
        dqd = np.zeros(n) if dq_des_func is None else dq_des_func(t)
        ddqd = np.zeros(n) if ddq_des_func is None else ddq_des_func(t)
        return np.asarray(qd), np.asarray(dqd), np.asarray(ddqd)

    for i in range(N - 1):
        t = t_vec[i]
        h = t_vec[i + 1] - t
        qd, dqd, ddqd = _get_des(t)
        tau = controller_func(t, q, dq_val, qd, dqd, ddqd)
        tau_hist[i] = tau

        # RK4 integration
        def _deriv(q_c, dq_c, tau_c):
            ddq_c = dynamics_func(q_c, dq_c, tau_c)
            return dq_c, ddq_c

        k1_q, k1_dq = _deriv(q, dq_val, tau)
        q2 = q + 0.5 * h * k1_q
        dq2 = dq_val + 0.5 * h * k1_dq
        t_mid = t + 0.5 * h
        qd_m, dqd_m, ddqd_m = _get_des(t_mid)
        tau_m = controller_func(t_mid, q2, dq2, qd_m, dqd_m, ddqd_m)

        k2_q, k2_dq = _deriv(q2, dq2, tau_m)
        q3 = q + 0.5 * h * k2_q
        dq3 = dq_val + 0.5 * h * k2_dq
        tau_m2 = controller_func(t_mid, q3, dq3, qd_m, dqd_m, ddqd_m)

        k3_q, k3_dq = _deriv(q3, dq3, tau_m2)
        q4 = q + h * k3_q
        dq4 = dq_val + h * k3_dq
        t_next = t + h
        qd_n, dqd_n, ddqd_n = _get_des(t_next)
        tau_n = controller_func(t_next, q4, dq4, qd_n, dqd_n, ddqd_n)

        k4_q, k4_dq = _deriv(q4, dq4, tau_n)

        q = q + (h / 6.0) * (k1_q + 2.0 * k2_q + 2.0 * k3_q + k4_q)
        dq_val = dq_val + (h / 6.0) * (k1_dq + 2.0 * k2_dq + 2.0 * k3_dq + k4_dq)
        q_hist[i + 1] = q
        dq_hist[i + 1] = dq_val

    # Last torque
    qd, dqd, ddqd = _get_des(t_vec[-1])
    tau_hist[-1] = controller_func(t_vec[-1], q, dq_val, qd, dqd, ddqd)
    return t_vec, q_hist, dq_hist, tau_hist


# ====================== Control Utilities ======================

def compute_tracking_error(q_des: np.ndarray, q: np.ndarray
                           ) -> Tuple[float, np.ndarray]:
    """
    Compute RMS and per-joint max tracking error.

    Parameters
    ----------
    q_des : ndarray, shape (N, n)
    q : ndarray, shape (N, n)

    Returns
    -------
    rms : float
        Root mean square error across all joints and time steps.
    max_per_joint : ndarray, shape (n,)
        Maximum absolute error per joint.
    """
    e = q_des - q
    rms = float(np.sqrt(np.mean(e**2)))
    max_per_joint = np.max(np.abs(e), axis=0)
    return rms, max_per_joint


def tune_pd_critically_damped(M_diag: np.ndarray,
                              omega_n: np.ndarray
                              ) -> Tuple[np.ndarray, np.ndarray]:
    """
    Compute critically damped PD gains for decoupled joint dynamics.

    For each joint with effective inertia m_j:
        Kp_j = m_j * omega_n_j^2
        Kd_j = 2 * m_j * omega_n_j

    Parameters
    ----------
    M_diag : ndarray, shape (n,)
        Diagonal of the mass matrix (effective inertia per joint).
    omega_n : ndarray, shape (n,)
        Desired natural frequency per joint (rad/s).

    Returns
    -------
    Kp : ndarray, shape (n,)
    Kd : ndarray, shape (n,)
    """
    M_diag = np.asarray(M_diag, dtype=float)
    omega_n = np.asarray(omega_n, dtype=float)
    Kp = M_diag * omega_n**2
    Kd = 2.0 * M_diag * omega_n
    return Kp, Kd


def tune_impedance_gains(desired_stiffness: np.ndarray,
                         desired_damping_ratio: float = 1.0,
                         desired_inertia: Optional[np.ndarray] = None
                         ) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Compute impedance controller gains from desired stiffness and damping ratio.

    Parameters
    ----------
    desired_stiffness : ndarray, shape (m,)
        Desired stiffness per task-space direction.
    desired_damping_ratio : float
        Damping ratio (1.0 = critically damped).
    desired_inertia : ndarray, shape (m,), optional
        Desired inertia per direction.  If None, uses identity.

    Returns
    -------
    Md : ndarray, shape (m, m)
    Bd : ndarray, shape (m, m)
    Kd : ndarray, shape (m, m)
    """
    m = len(desired_stiffness)
    Kd = np.diag(np.asarray(desired_stiffness, dtype=float))
    if desired_inertia is not None:
        Md = np.diag(np.asarray(desired_inertia, dtype=float))
    else:
        Md = np.eye(m)
    # Bd = 2 * zeta * sqrt(Kd * Md) per direction
    Bd_diag = np.zeros(m)
    for i in range(m):
        Bd_diag[i] = 2.0 * desired_damping_ratio * np.sqrt(Kd[i, i] * Md[i, i])
    Bd = np.diag(Bd_diag)
    return Md, Bd, Kd


# ====================== Module Exports ======================

__all__ = [
    'PIDJointController',
    'ComputedTorqueController',
    'ImpedanceController',
    'ForceController',
    'AdmittanceController',
    'OperationalSpaceController',
    'AdaptiveController',
    'SlidingModeController',
    'GravityCompensationController',
    'simulate_controlled',
    'compute_tracking_error',
    'tune_pd_critically_damped',
    'tune_impedance_gains',
]
