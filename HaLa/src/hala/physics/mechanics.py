"""
HaLa Physics - Classical Mechanics

Provides projectile motion, simple/damped pendulum, spring-mass system,
and rigid body dynamics simulations. All from scratch using only numpy.
"""

from typing import Dict, Tuple, Optional
import numpy as np


# ===================================================================
# Projectile motion
# ===================================================================

def projectile_motion(v0: float, angle_deg: float, h0: float = 0.0,
                      g: float = 9.80665,
                      dt: float = 0.01) -> Dict[str, np.ndarray]:
    """
    Simulate 2-D projectile motion (no air resistance).

    Parameters
    ----------
    v0 : float
        Initial speed (m/s).
    angle_deg : float
        Launch angle above horizontal (degrees).
    h0 : float
        Initial height (m).
    g : float
        Gravitational acceleration (m/s^2).
    dt : float
        Time step (s).

    Returns
    -------
    dict with keys ``'t'``, ``'x'``, ``'y'``, ``'vx'``, ``'vy'``.
    """
    angle = np.radians(angle_deg)
    vx0 = v0 * np.cos(angle)
    vy0 = v0 * np.sin(angle)

    # Analytical flight time (solve y = 0)
    # h0 + vy0*t - 0.5*g*t^2 = 0
    disc = vy0 ** 2 + 2 * g * h0
    if disc < 0:
        t_flight = 0.0
    else:
        t_flight = (vy0 + np.sqrt(disc)) / g

    t = np.arange(0, t_flight + dt, dt)
    x = vx0 * t
    y = h0 + vy0 * t - 0.5 * g * t ** 2
    vx = np.full_like(t, vx0)
    vy = vy0 - g * t

    # Clip to non-negative y
    mask = y >= 0
    return {
        't': t[mask], 'x': x[mask], 'y': y[mask],
        'vx': vx[mask], 'vy': vy[mask],
    }


def projectile_range(v0: float, angle_deg: float, h0: float = 0.0,
                     g: float = 9.80665) -> float:
    """Analytical horizontal range of a projectile."""
    angle = np.radians(angle_deg)
    vx0 = v0 * np.cos(angle)
    vy0 = v0 * np.sin(angle)
    disc = vy0 ** 2 + 2 * g * h0
    if disc < 0:
        return 0.0
    t_flight = (vy0 + np.sqrt(disc)) / g
    return float(vx0 * t_flight)


def projectile_max_height(v0: float, angle_deg: float, h0: float = 0.0,
                          g: float = 9.80665) -> float:
    """Maximum height reached by a projectile."""
    vy0 = v0 * np.sin(np.radians(angle_deg))
    return float(h0 + vy0 ** 2 / (2 * g))


# ===================================================================
# Pendulum
# ===================================================================

def simple_pendulum(length: float, theta0: float, t_max: float = 10.0,
                    dt: float = 0.01, g: float = 9.80665,
                    damping: float = 0.0) -> Dict[str, np.ndarray]:
    """
    Simulate a simple (possibly damped) pendulum using RK4.

    Parameters
    ----------
    length : float
        Pendulum length (m).
    theta0 : float
        Initial angle (radians).
    t_max : float
        Simulation duration (s).
    dt : float
        Time step (s).
    g : float
        Gravitational acceleration.
    damping : float
        Damping coefficient (1/s). 0 = undamped.

    Returns
    -------
    dict with ``'t'``, ``'theta'``, ``'omega'`` (angular velocity).
    """
    n_steps = int(t_max / dt)
    t = np.zeros(n_steps + 1)
    theta = np.zeros(n_steps + 1)
    omega = np.zeros(n_steps + 1)
    theta[0] = theta0

    def deriv(th: float, om: float) -> Tuple[float, float]:
        dtheta = om
        domega = -(g / length) * np.sin(th) - damping * om
        return dtheta, domega

    for i in range(n_steps):
        th, om = theta[i], omega[i]

        k1_th, k1_om = deriv(th, om)
        k2_th, k2_om = deriv(th + 0.5 * dt * k1_th, om + 0.5 * dt * k1_om)
        k3_th, k3_om = deriv(th + 0.5 * dt * k2_th, om + 0.5 * dt * k2_om)
        k4_th, k4_om = deriv(th + dt * k3_th, om + dt * k3_om)

        theta[i + 1] = th + (dt / 6) * (k1_th + 2 * k2_th + 2 * k3_th + k4_th)
        omega[i + 1] = om + (dt / 6) * (k1_om + 2 * k2_om + 2 * k3_om + k4_om)
        t[i + 1] = t[i] + dt

    return {'t': t, 'theta': theta, 'omega': omega}


def pendulum_period(length: float, g: float = 9.80665) -> float:
    """Small-angle period of a simple pendulum."""
    return float(2 * np.pi * np.sqrt(length / g))


# ===================================================================
# Spring-mass system
# ===================================================================

def spring_mass(k: float, m: float, x0: float, v0: float = 0.0,
                t_max: float = 10.0, dt: float = 0.01,
                damping: float = 0.0,
                F_ext: Optional[callable] = None) -> Dict[str, np.ndarray]:
    """
    Simulate a 1-D spring-mass system (possibly damped, possibly driven).

    Equation: m*x'' = -k*x - damping*x' + F_ext(t)

    Parameters
    ----------
    k : float
        Spring constant (N/m).
    m : float
        Mass (kg).
    x0 : float
        Initial displacement (m).
    v0 : float
        Initial velocity (m/s).
    t_max : float
        Simulation duration (s).
    dt : float
        Time step (s).
    damping : float
        Damping coefficient (kg/s).
    F_ext : callable or None
        External force as a function of time F_ext(t). None = no external force.

    Returns
    -------
    dict with ``'t'``, ``'x'``, ``'v'``, ``'a'``.
    """
    n_steps = int(t_max / dt)
    t = np.zeros(n_steps + 1)
    x = np.zeros(n_steps + 1)
    v = np.zeros(n_steps + 1)
    a = np.zeros(n_steps + 1)
    x[0] = x0
    v[0] = v0

    def accel(pos: float, vel: float, time: float) -> float:
        f_ext = F_ext(time) if F_ext is not None else 0.0
        return (-k * pos - damping * vel + f_ext) / m

    a[0] = accel(x0, v0, 0.0)

    for i in range(n_steps):
        ti = t[i]
        xi, vi = x[i], v[i]

        k1v = accel(xi, vi, ti)
        k1x = vi

        k2v = accel(xi + 0.5 * dt * k1x, vi + 0.5 * dt * k1v, ti + 0.5 * dt)
        k2x = vi + 0.5 * dt * k1v

        k3v = accel(xi + 0.5 * dt * k2x, vi + 0.5 * dt * k2v, ti + 0.5 * dt)
        k3x = vi + 0.5 * dt * k2v

        k4v = accel(xi + dt * k3x, vi + dt * k3v, ti + dt)
        k4x = vi + dt * k3v

        x[i + 1] = xi + (dt / 6) * (k1x + 2 * k2x + 2 * k3x + k4x)
        v[i + 1] = vi + (dt / 6) * (k1v + 2 * k2v + 2 * k3v + k4v)
        t[i + 1] = ti + dt
        a[i + 1] = accel(x[i + 1], v[i + 1], t[i + 1])

    return {'t': t, 'x': x, 'v': v, 'a': a}


def spring_natural_frequency(k: float, m: float) -> float:
    """Natural angular frequency of a spring-mass system (rad/s)."""
    return float(np.sqrt(k / m))


def spring_period(k: float, m: float) -> float:
    """Period of oscillation (s)."""
    return float(2 * np.pi / spring_natural_frequency(k, m))


# ===================================================================
# Rigid body dynamics (2-D)
# ===================================================================

class RigidBody2D:
    """
    Simple 2-D rigid body with position, velocity, angle, angular velocity.

    Uses Euler integration for simplicity.
    """

    def __init__(self, mass: float, moment_of_inertia: float,
                 x: float = 0.0, y: float = 0.0, angle: float = 0.0,
                 vx: float = 0.0, vy: float = 0.0, omega: float = 0.0):
        self.mass = mass
        self.I = moment_of_inertia
        self.x = x
        self.y = y
        self.angle = angle
        self.vx = vx
        self.vy = vy
        self.omega = omega  # angular velocity

    def apply_force(self, fx: float, fy: float, dt: float) -> None:
        """Apply a force at the center of mass for duration *dt*."""
        ax = fx / self.mass
        ay = fy / self.mass
        self.vx += ax * dt
        self.vy += ay * dt
        self.x += self.vx * dt
        self.y += self.vy * dt

    def apply_torque(self, torque: float, dt: float) -> None:
        """Apply a torque for duration *dt*."""
        alpha = torque / self.I
        self.omega += alpha * dt
        self.angle += self.omega * dt

    def step(self, fx: float, fy: float, torque: float, dt: float) -> None:
        """Advance one time step under force and torque."""
        self.apply_force(fx, fy, dt)
        self.apply_torque(torque, dt)

    def kinetic_energy(self) -> float:
        """Total kinetic energy (translational + rotational)."""
        return 0.5 * self.mass * (self.vx ** 2 + self.vy ** 2) + \
               0.5 * self.I * self.omega ** 2

    def momentum(self) -> Tuple[float, float]:
        """Linear momentum (px, py)."""
        return self.mass * self.vx, self.mass * self.vy

    def angular_momentum(self) -> float:
        """Angular momentum about the center of mass."""
        return self.I * self.omega

    def simulate(self, force_func, torque_func, t_max: float,
                 dt: float = 0.01) -> Dict[str, np.ndarray]:
        """
        Run a full simulation.

        Parameters
        ----------
        force_func : callable
            ``force_func(t, body) -> (fx, fy)``
        torque_func : callable
            ``torque_func(t, body) -> torque``
        t_max : float
        dt : float

        Returns
        -------
        dict with ``'t'``, ``'x'``, ``'y'``, ``'angle'``, ``'vx'``, ``'vy'``, ``'omega'``.
        """
        n = int(t_max / dt)
        out = {k: np.zeros(n + 1) for k in ['t', 'x', 'y', 'angle', 'vx', 'vy', 'omega']}
        out['x'][0], out['y'][0] = self.x, self.y
        out['angle'][0] = self.angle
        out['vx'][0], out['vy'][0] = self.vx, self.vy
        out['omega'][0] = self.omega

        for i in range(n):
            ti = i * dt
            fx, fy = force_func(ti, self)
            tau = torque_func(ti, self)
            self.step(fx, fy, tau, dt)
            out['t'][i + 1] = ti + dt
            out['x'][i + 1] = self.x
            out['y'][i + 1] = self.y
            out['angle'][i + 1] = self.angle
            out['vx'][i + 1] = self.vx
            out['vy'][i + 1] = self.vy
            out['omega'][i + 1] = self.omega

        return out


# ===================================================================
# N-body gravitational simulation
# ===================================================================

def n_body_gravity(masses: np.ndarray, positions: np.ndarray,
                   velocities: np.ndarray, t_max: float,
                   dt: float = 0.01,
                   G: float = 6.67430e-11) -> Dict[str, np.ndarray]:
    """
    Simulate N-body gravitational dynamics using the leapfrog integrator.

    Parameters
    ----------
    masses : np.ndarray of shape (N,)
    positions : np.ndarray of shape (N, 2) or (N, 3)
    velocities : np.ndarray of shape (N, 2) or (N, 3)
    t_max : float
    dt : float
    G : float

    Returns
    -------
    dict with ``'t'`` (T,), ``'positions'`` (T, N, D), ``'velocities'`` (T, N, D).
    """
    N = len(masses)
    D = positions.shape[1]
    n_steps = int(t_max / dt)

    pos_hist = np.zeros((n_steps + 1, N, D))
    vel_hist = np.zeros((n_steps + 1, N, D))
    t_hist = np.zeros(n_steps + 1)

    pos = positions.copy().astype(np.float64)
    vel = velocities.copy().astype(np.float64)
    pos_hist[0] = pos
    vel_hist[0] = vel

    def _accel(pos_arr):
        acc = np.zeros_like(pos_arr)
        for i in range(N):
            for j in range(N):
                if i == j:
                    continue
                r = pos_arr[j] - pos_arr[i]
                dist = np.linalg.norm(r)
                if dist < 1e-10:
                    continue
                acc[i] += G * masses[j] * r / dist ** 3
        return acc

    acc = _accel(pos)

    for step in range(n_steps):
        # Leapfrog
        vel_half = vel + 0.5 * dt * acc
        pos = pos + dt * vel_half
        acc_new = _accel(pos)
        vel = vel_half + 0.5 * dt * acc_new
        acc = acc_new

        pos_hist[step + 1] = pos
        vel_hist[step + 1] = vel
        t_hist[step + 1] = (step + 1) * dt

    return {'t': t_hist, 'positions': pos_hist, 'velocities': vel_hist}
