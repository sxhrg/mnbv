"""
Robotics Planning Module

Joint-space and Cartesian-space trajectory generation, sampling-based
path planners (RRT, RRT*), grid-based A*, artificial potential fields,
and spline/trapezoidal velocity profiles.  Pure NumPy.
"""

import numpy as np
from typing import Tuple, Optional, List, Callable
import heapq


# ====================== Joint-Space Trajectory ======================

def joint_trajectory(q_start: np.ndarray, q_end: np.ndarray,
                     t_total: float, dt: float,
                     method: str = 'cubic') -> Tuple[np.ndarray, np.ndarray,
                                                      np.ndarray, np.ndarray]:
    """
    Generate a joint-space trajectory between two configurations.

    Parameters
    ----------
    q_start, q_end : array-like, shape (n,)
    t_total : float   -- total duration (seconds)
    dt      : float   -- time step
    method  : str     -- 'linear', 'cubic', 'quintic', 'trapezoidal'

    Returns
    -------
    t   : ndarray, shape (N,)
    q   : ndarray, shape (N, n)
    qd  : ndarray, shape (N, n)   -- velocities
    qdd : ndarray, shape (N, n)   -- accelerations
    """
    q_start = np.asarray(q_start, dtype=float)
    q_end = np.asarray(q_end, dtype=float)
    n_joints = len(q_start)

    t = np.arange(0, t_total + dt * 0.5, dt)
    N = len(t)
    s = t / t_total  # normalised time [0, 1]

    q = np.zeros((N, n_joints))
    qd = np.zeros((N, n_joints))
    qdd = np.zeros((N, n_joints))

    if method == 'linear':
        # s(t) = t / T
        sd = 1.0 / t_total
        for k in range(N):
            q[k] = q_start + s[k] * (q_end - q_start)
            qd[k] = (q_end - q_start) * sd
            qdd[k] = 0.0

    elif method == 'cubic':
        # Cubic polynomial with zero start/end velocity
        # s = 3*tau^2 - 2*tau^3
        tau = s
        s_val = 3.0 * tau ** 2 - 2.0 * tau ** 3
        sd_val = (6.0 * tau - 6.0 * tau ** 2) / t_total
        sdd_val = (6.0 - 12.0 * tau) / (t_total ** 2)
        diff = q_end - q_start
        for k in range(N):
            q[k] = q_start + s_val[k] * diff
            qd[k] = sd_val[k] * diff
            qdd[k] = sdd_val[k] * diff

    elif method == 'quintic':
        # Quintic polynomial: zero velocity and acceleration at endpoints
        # s = 10*tau^3 - 15*tau^4 + 6*tau^5
        tau = s
        s_val = 10.0 * tau ** 3 - 15.0 * tau ** 4 + 6.0 * tau ** 5
        sd_val = (30.0 * tau ** 2 - 60.0 * tau ** 3 + 30.0 * tau ** 4) / t_total
        sdd_val = (60.0 * tau - 180.0 * tau ** 2 + 120.0 * tau ** 3) / (t_total ** 2)
        diff = q_end - q_start
        for k in range(N):
            q[k] = q_start + s_val[k] * diff
            qd[k] = sd_val[k] * diff
            qdd[k] = sdd_val[k] * diff

    elif method == 'trapezoidal':
        # Delegate to the dedicated trapezoidal profile generator
        # Use default v_max = 2*distance/t_total, a_max = 4*v_max/t_total
        diff = q_end - q_start
        dist = np.linalg.norm(diff)
        if dist < 1e-12:
            q[:] = q_start
            return t, q, qd, qdd
        direction = diff / dist
        v_max = 1.5 * dist / t_total
        a_max = 4.0 * v_max / t_total

        t_acc = v_max / a_max
        d_acc = 0.5 * a_max * t_acc ** 2
        if 2 * d_acc > dist:
            t_acc = np.sqrt(dist / a_max)
            v_max = a_max * t_acc
        t_const = (dist - 2 * d_acc) / v_max if v_max > 0 else 0
        T_actual = 2 * t_acc + t_const

        for k in range(N):
            tk = t[k]
            if tk < 0:
                tk = 0
            elif tk > T_actual:
                tk = T_actual

            if tk <= t_acc:
                pos = 0.5 * a_max * tk ** 2
                vel = a_max * tk
                acc = a_max
            elif tk <= t_acc + t_const:
                pos = d_acc + v_max * (tk - t_acc)
                vel = v_max
                acc = 0.0
            else:
                td = tk - t_acc - t_const
                pos = d_acc + v_max * t_const + v_max * td - 0.5 * a_max * td ** 2
                vel = v_max - a_max * td
                acc = -a_max

            q[k] = q_start + pos * direction
            qd[k] = vel * direction
            qdd[k] = acc * direction
    else:
        raise ValueError(f"Unknown method: {method}")

    return t, q, qd, qdd


# ====================== Cartesian-Space Trajectory ======================

def cartesian_trajectory(p_start: np.ndarray, p_end: np.ndarray,
                         t_total: float, dt: float) -> Tuple[np.ndarray,
                                                               np.ndarray,
                                                               np.ndarray]:
    """
    Straight-line Cartesian trajectory with quintic time scaling.

    Parameters
    ----------
    p_start, p_end : array-like, shape (3,) or (6,)
        Start / end positions (or poses).
    t_total : float
    dt : float

    Returns
    -------
    t : ndarray, shape (N,)
    pos : ndarray, shape (N, dim)
    vel : ndarray, shape (N, dim)
    """
    p_start = np.asarray(p_start, dtype=float)
    p_end = np.asarray(p_end, dtype=float)
    dim = len(p_start)

    t = np.arange(0, t_total + dt * 0.5, dt)
    N = len(t)
    tau = t / t_total

    # Quintic time scaling
    s = 10.0 * tau ** 3 - 15.0 * tau ** 4 + 6.0 * tau ** 5
    sd = (30.0 * tau ** 2 - 60.0 * tau ** 3 + 30.0 * tau ** 4) / t_total

    diff = p_end - p_start
    pos = np.zeros((N, dim))
    vel = np.zeros((N, dim))
    for k in range(N):
        pos[k] = p_start + s[k] * diff
        vel[k] = sd[k] * diff

    return t, pos, vel


# ====================== RRT ======================

def rrt(start: np.ndarray, goal: np.ndarray,
        obstacles: List[np.ndarray], bounds: np.ndarray,
        max_iter: int = 3000, step_size: float = 0.5,
        goal_bias: float = 0.1,
        collision_fn: Callable = None) -> Optional[np.ndarray]:
    """
    Rapidly-exploring Random Tree.

    Parameters
    ----------
    start, goal : array-like, shape (d,)
    obstacles : list of ndarray, shape (d,)
        Point obstacles; a sample is rejected if it is within *step_size*
        of any obstacle.  Ignored when *collision_fn* is provided.
    bounds : array-like, shape (d, 2)
        [[min, max], ...] for each dimension.
    max_iter : int
    step_size : float
    goal_bias : float
        Probability of sampling the goal directly.
    collision_fn : callable(point) -> bool, optional
        Returns True if the point is collision-free.

    Returns
    -------
    path : ndarray, shape (m, d) or None
    """
    start = np.asarray(start, dtype=float)
    goal = np.asarray(goal, dtype=float)
    bounds = np.asarray(bounds, dtype=float)
    dim = len(start)

    if collision_fn is None:
        obs_arr = [np.asarray(o, dtype=float) for o in obstacles]
        def collision_fn(p):
            for o in obs_arr:
                if np.linalg.norm(p - o) < step_size:
                    return False
            return True

    nodes = [start.copy()]
    parents = {0: None}

    for _ in range(max_iter):
        # Sample
        if np.random.random() < goal_bias:
            sample = goal.copy()
        else:
            sample = np.random.uniform(bounds[:, 0], bounds[:, 1])

        # Nearest node
        dists = [np.linalg.norm(n - sample) for n in nodes]
        nearest_idx = int(np.argmin(dists))
        nearest = nodes[nearest_idx]

        # Steer
        direction = sample - nearest
        dist = np.linalg.norm(direction)
        if dist < 1e-12:
            continue
        if dist > step_size:
            direction = direction / dist * step_size
        new_node = nearest + direction

        # Collision check
        if not collision_fn(new_node):
            continue

        idx = len(nodes)
        nodes.append(new_node)
        parents[idx] = nearest_idx

        # Goal reached?
        if np.linalg.norm(new_node - goal) < step_size:
            # Extract path
            path = [goal.copy()]
            ci = idx
            while ci is not None:
                path.append(nodes[ci])
                ci = parents[ci]
            return np.array(path[::-1])

    return None


# ====================== RRT* ======================

def rrt_star(start: np.ndarray, goal: np.ndarray,
             obstacles: List[np.ndarray], bounds: np.ndarray,
             max_iter: int = 5000, step_size: float = 0.5,
             goal_bias: float = 0.1,
             collision_fn: Callable = None) -> Optional[np.ndarray]:
    """
    RRT* (asymptotically optimal RRT).

    Same interface as *rrt* but rewires the tree to reduce path cost.
    """
    start = np.asarray(start, dtype=float)
    goal = np.asarray(goal, dtype=float)
    bounds = np.asarray(bounds, dtype=float)
    dim = len(start)

    if collision_fn is None:
        obs_arr = [np.asarray(o, dtype=float) for o in obstacles]
        def collision_fn(p):
            for o in obs_arr:
                if np.linalg.norm(p - o) < step_size:
                    return False
            return True

    nodes = [start.copy()]
    parents = {0: None}
    costs = {0: 0.0}

    gamma_rrt = 2.0 * (1.0 + 1.0 / dim) ** (1.0 / dim)
    best_goal_idx = None
    best_goal_cost = np.inf

    for iteration in range(max_iter):
        # Sample
        if np.random.random() < goal_bias:
            sample = goal.copy()
        else:
            sample = np.random.uniform(bounds[:, 0], bounds[:, 1])

        # Nearest
        dists = np.array([np.linalg.norm(n - sample) for n in nodes])
        nearest_idx = int(np.argmin(dists))
        nearest = nodes[nearest_idx]

        # Steer
        direction = sample - nearest
        dist = np.linalg.norm(direction)
        if dist < 1e-12:
            continue
        if dist > step_size:
            direction = direction / dist * step_size
        new_node = nearest + direction

        if not collision_fn(new_node):
            continue

        # Near neighbours within radius
        n_nodes = len(nodes)
        radius = min(gamma_rrt * (np.log(n_nodes + 1) / (n_nodes + 1)) ** (1.0 / dim),
                     step_size * 3)
        near_dists = np.array([np.linalg.norm(n - new_node) for n in nodes])
        near_idxs = np.where(near_dists < radius)[0]

        # Choose best parent
        best_parent = nearest_idx
        best_cost = costs[nearest_idx] + np.linalg.norm(new_node - nearest)
        for ni in near_idxs:
            c = costs[ni] + np.linalg.norm(new_node - nodes[ni])
            if c < best_cost:
                best_parent = ni
                best_cost = c

        new_idx = len(nodes)
        nodes.append(new_node)
        parents[new_idx] = best_parent
        costs[new_idx] = best_cost

        # Rewire
        for ni in near_idxs:
            c_through_new = best_cost + np.linalg.norm(nodes[ni] - new_node)
            if c_through_new < costs[ni]:
                parents[ni] = new_idx
                costs[ni] = c_through_new

        # Goal check
        if np.linalg.norm(new_node - goal) < step_size:
            if best_cost < best_goal_cost:
                best_goal_idx = new_idx
                best_goal_cost = best_cost

    if best_goal_idx is None:
        return None

    path = [goal.copy()]
    ci = best_goal_idx
    while ci is not None:
        path.append(nodes[ci])
        ci = parents[ci]
    return np.array(path[::-1])


# ====================== A* on Grid ======================

def a_star(grid: np.ndarray, start: Tuple[int, int],
           goal: Tuple[int, int]) -> Optional[List[Tuple[int, int]]]:
    """
    A* pathfinding on a 2-D occupancy grid.

    Parameters
    ----------
    grid : ndarray, shape (rows, cols)
        0 = free, nonzero = obstacle.
    start, goal : (row, col)

    Returns
    -------
    path : list of (row, col) or None
    """
    grid = np.asarray(grid)
    rows, cols = grid.shape

    if grid[start[0], start[1]] != 0 or grid[goal[0], goal[1]] != 0:
        return None

    # 8-connected moves
    moves = [(-1, 0), (1, 0), (0, -1), (0, 1),
             (-1, -1), (-1, 1), (1, -1), (1, 1)]
    move_costs = [1.0, 1.0, 1.0, 1.0,
                  1.4142, 1.4142, 1.4142, 1.4142]

    def heuristic(a, b):
        return np.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2)

    open_set = [(heuristic(start, goal), 0.0, start)]
    came_from = {}
    g_score = {start: 0.0}
    closed = set()

    while open_set:
        _, g_cur, current = heapq.heappop(open_set)

        if current == goal:
            path = [current]
            while current in came_from:
                current = came_from[current]
                path.append(current)
            return path[::-1]

        if current in closed:
            continue
        closed.add(current)

        for (dr, dc), cost in zip(moves, move_costs):
            nr, nc = current[0] + dr, current[1] + dc
            neighbour = (nr, nc)
            if 0 <= nr < rows and 0 <= nc < cols and grid[nr, nc] == 0:
                tentative_g = g_score[current] + cost
                if neighbour not in g_score or tentative_g < g_score[neighbour]:
                    g_score[neighbour] = tentative_g
                    f = tentative_g + heuristic(neighbour, goal)
                    came_from[neighbour] = current
                    heapq.heappush(open_set, (f, tentative_g, neighbour))

    return None


# ====================== Potential Field ======================

def potential_field(pos: np.ndarray, goal: np.ndarray,
                   obstacles: List[np.ndarray],
                   k_att: float = 1.0, k_rep: float = 100.0,
                   d0: float = 2.0) -> np.ndarray:
    """
    Artificial potential field: returns the force vector at *pos*.

    Parameters
    ----------
    pos : array-like, shape (d,)
    goal : array-like, shape (d,)
    obstacles : list of array-like, shape (d,)
    k_att : float -- attractive gain
    k_rep : float -- repulsive gain
    d0 : float    -- obstacle influence distance

    Returns
    -------
    force : ndarray, shape (d,)
    """
    pos = np.asarray(pos, dtype=float)
    goal = np.asarray(goal, dtype=float)

    # Attractive force (linear)
    f_att = k_att * (goal - pos)

    # Repulsive force
    f_rep = np.zeros_like(pos)
    for obs in obstacles:
        obs = np.asarray(obs, dtype=float)
        diff = pos - obs
        d = np.linalg.norm(diff)
        if 0 < d < d0:
            f_rep += k_rep * (1.0 / d - 1.0 / d0) * (1.0 / d ** 2) * (diff / d)

    return f_att + f_rep


# ====================== Cubic Spline Trajectory ======================

def cubic_spline_trajectory(waypoints: np.ndarray,
                            times: np.ndarray,
                            dt: float = 0.01) -> Tuple[np.ndarray,
                                                        np.ndarray,
                                                        np.ndarray]:
    """
    Natural cubic spline through waypoints at specified times.

    Parameters
    ----------
    waypoints : ndarray, shape (m, d)
    times : ndarray, shape (m,)
        Monotonically increasing time stamps for each waypoint.
    dt : float
        Output sample period.

    Returns
    -------
    t_out : ndarray, shape (N,)
    pos   : ndarray, shape (N, d)
    vel   : ndarray, shape (N, d)
    """
    waypoints = np.asarray(waypoints, dtype=float)
    times = np.asarray(times, dtype=float)
    m, d = waypoints.shape

    t_out = np.arange(times[0], times[-1] + dt * 0.5, dt)
    N = len(t_out)
    pos = np.zeros((N, d))
    vel = np.zeros((N, d))

    for dim in range(d):
        y = waypoints[:, dim]
        # Build tridiagonal system for natural spline
        n = m - 1
        h = np.diff(times)
        alpha = np.zeros(m)
        for i in range(1, n):
            alpha[i] = (3.0 / h[i] * (y[i + 1] - y[i]) -
                        3.0 / h[i - 1] * (y[i] - y[i - 1]))

        # Solve tridiagonal
        l = np.ones(m)
        mu = np.zeros(m)
        z = np.zeros(m)
        for i in range(1, n):
            l[i] = 2.0 * (times[i + 1] - times[i - 1]) - h[i - 1] * mu[i - 1]
            mu[i] = h[i] / l[i]
            z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i]

        c = np.zeros(m)
        b = np.zeros(n)
        dd = np.zeros(n)
        for j in range(n - 1, -1, -1):
            c[j] = z[j] - mu[j] * c[j + 1]
            b[j] = (y[j + 1] - y[j]) / h[j] - h[j] * (c[j + 1] + 2.0 * c[j]) / 3.0
            dd[j] = (c[j + 1] - c[j]) / (3.0 * h[j])

        # Evaluate
        seg = 0
        for k in range(N):
            tk = t_out[k]
            while seg < n - 1 and tk > times[seg + 1]:
                seg += 1
            dt_local = tk - times[seg]
            pos[k, dim] = (y[seg] + b[seg] * dt_local +
                           c[seg] * dt_local ** 2 + dd[seg] * dt_local ** 3)
            vel[k, dim] = b[seg] + 2.0 * c[seg] * dt_local + 3.0 * dd[seg] * dt_local ** 2

    return t_out, pos, vel


# ====================== Trapezoidal Velocity Profile ======================

def trapezoidal_velocity_profile(q_start: np.ndarray, q_end: np.ndarray,
                                 v_max: float, a_max: float,
                                 dt: float = 0.01) -> Tuple[np.ndarray,
                                                              np.ndarray,
                                                              np.ndarray,
                                                              np.ndarray]:
    """
    Trapezoidal (bang-coast-bang) velocity profile.

    Parameters
    ----------
    q_start, q_end : array-like, shape (d,)
    v_max : float -- maximum velocity magnitude
    a_max : float -- maximum acceleration magnitude
    dt : float

    Returns
    -------
    t   : ndarray, shape (N,)
    pos : ndarray, shape (N, d)
    vel : ndarray, shape (N, d)
    acc : ndarray, shape (N, d)
    """
    q_start = np.asarray(q_start, dtype=float)
    q_end = np.asarray(q_end, dtype=float)
    diff = q_end - q_start
    distance = np.linalg.norm(diff)
    if distance < 1e-12:
        t = np.array([0.0])
        return t, q_start.reshape(1, -1), np.zeros((1, len(q_start))), np.zeros((1, len(q_start)))

    direction = diff / distance

    t_acc = v_max / a_max
    d_acc = 0.5 * a_max * t_acc ** 2

    if 2 * d_acc > distance:
        # Triangular profile
        t_acc = np.sqrt(distance / a_max)
        v_peak = a_max * t_acc
        t_const = 0.0
    else:
        v_peak = v_max
        t_const = (distance - 2 * d_acc) / v_max

    t_total = 2 * t_acc + t_const
    t = np.arange(0, t_total + dt * 0.5, dt)
    N = len(t)
    d_dim = len(q_start)

    pos = np.zeros((N, d_dim))
    vel = np.zeros((N, d_dim))
    acc = np.zeros((N, d_dim))

    for k in range(N):
        tk = t[k]
        if tk <= t_acc:
            s = 0.5 * a_max * tk ** 2
            v = a_max * tk
            a = a_max
        elif tk <= t_acc + t_const:
            s = d_acc + v_peak * (tk - t_acc)
            v = v_peak
            a = 0.0
        else:
            td = tk - t_acc - t_const
            s = d_acc + v_peak * t_const + v_peak * td - 0.5 * a_max * td ** 2
            v = v_peak - a_max * td
            a = -a_max

        pos[k] = q_start + s * direction
        vel[k] = v * direction
        acc[k] = a * direction

    return t, pos, vel, acc


__all__ = [
    'joint_trajectory',
    'cartesian_trajectory',
    'rrt',
    'rrt_star',
    'a_star',
    'potential_field',
    'cubic_spline_trajectory',
    'trapezoidal_velocity_profile',
]
