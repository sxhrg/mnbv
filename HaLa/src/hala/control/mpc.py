"""
HaLa 控制系统 - 模型预测控制 (MPC)

提供线性 MPC、跟踪 MPC、经济 MPC 等。纯 NumPy 实现。
"""

import numpy as np
from typing import Optional, Tuple, List


# ============ QP 求解器 ============

def _qp_solve_simple(H, f, A_ineq=None, b_ineq=None, max_iter=200):
    """
    简单 QP 求解器（有效集法）

    min 0.5 x'Hx + f'x  s.t. A_ineq x <= b_ineq

    参数
    ----
    H : ndarray (n, n) — 正定 Hessian
    f : ndarray (n,) — 线性项
    A_ineq : ndarray (m, n), optional — 不等式约束矩阵
    b_ineq : ndarray (m,), optional — 不等式约束右端

    返回
    ----
    x : ndarray (n,) — 最优解
    """
    n = H.shape[0]

    if A_ineq is None:
        # 无约束 QP
        return np.linalg.solve(H, -f)

    A_ineq = np.asarray(A_ineq, dtype=float)
    b_ineq = np.asarray(b_ineq, dtype=float)
    m = A_ineq.shape[0]

    # 从无约束解开始
    x = np.linalg.solve(H, -f)

    for _ in range(max_iter):
        # 检查违反的约束
        violations = A_ineq @ x - b_ineq
        violated = np.where(violations > 1e-10)[0]

        if len(violated) == 0:
            break

        # 添加最严重违反的约束
        worst = violated[np.argmax(violations[violated])]
        a_w = A_ineq[worst]

        # 投影到约束边界
        lam = (a_w @ x - b_ineq[worst]) / (a_w @ np.linalg.solve(H, a_w))
        x = x - lam * np.linalg.solve(H, a_w)

    # 最终投影确保可行
    for _ in range(10):
        violations = A_ineq @ x - b_ineq
        violated = np.where(violations > 1e-10)[0]
        if len(violated) == 0:
            break
        for idx in violated:
            a_i = A_ineq[idx]
            excess = a_i @ x - b_ineq[idx]
            x -= excess / (a_i @ a_i + 1e-12) * a_i

    return x


# ============ 线性 MPC ============

class LinearMPC:
    """
    线性模型预测控制

    系统: x(k+1) = A x(k) + B u(k)
    代价: sum_{i=0}^{N-1} [x'Qx + u'Ru] + x_N' Qf x_N

    参数
    ----
    A : ndarray (n, n) — 状态矩阵
    B : ndarray (n, m) — 输入矩阵
    C : ndarray (p, n) — 输出矩阵
    N : int — 预测步长
    Q : ndarray (n, n) — 状态权重
    R : ndarray (m, m) — 输入权重
    Qf : ndarray (n, n), optional — 终端权重
    """

    def __init__(self, A, B, C, N: int, Q, R, Qf=None):
        self.A = np.asarray(A, dtype=float)
        self.B = np.asarray(B, dtype=float)
        self.C = np.asarray(C, dtype=float)
        self.N = N
        self.Q = np.asarray(Q, dtype=float)
        self.R = np.asarray(R, dtype=float)
        self.Qf = np.asarray(Qf, dtype=float) if Qf is not None else self.Q.copy()

        self.n = A.shape[0]  # 状态维度
        self.m = B.shape[1]  # 输入维度

        # 预计算预测矩阵
        self._build_prediction_matrices()

    def _build_prediction_matrices(self):
        """构建预测矩阵 Phi 和 Gamma"""
        N, n, m = self.N, self.n, self.m

        # Phi: 自由响应矩阵 [A; A^2; ...; A^N]
        self.Phi = np.zeros((N * n, n))
        Ak = np.eye(n)
        for i in range(N):
            Ak = Ak @ self.A
            self.Phi[i * n:(i + 1) * n, :] = Ak

        # Gamma: 强制响应矩阵
        self.Gamma = np.zeros((N * n, N * m))
        for i in range(N):
            for j in range(i + 1):
                power = i - j
                Ak = np.linalg.matrix_power(self.A, power)
                self.Gamma[i * n:(i + 1) * n, j * m:(j + 1) * m] = Ak @ self.B

        # 构建 QP 的 H 和 F 矩阵
        Q_bar = np.zeros((N * n, N * n))
        for i in range(N - 1):
            Q_bar[i * n:(i + 1) * n, i * n:(i + 1) * n] = self.Q
        Q_bar[(N - 1) * n:N * n, (N - 1) * n:N * n] = self.Qf

        R_bar = np.zeros((N * m, N * m))
        for i in range(N):
            R_bar[i * m:(i + 1) * m, i * m:(i + 1) * m] = self.R

        self.H = self.Gamma.T @ Q_bar @ self.Gamma + R_bar
        self.F = self.Gamma.T @ Q_bar @ self.Phi

    def compute_control(self, x, x_ref=None, u_min=None, u_max=None):
        """
        求解 MPC 优化问题

        参数
        ----
        x : ndarray (n,) — 当前状态
        x_ref : ndarray (n,), optional — 参考状态
        u_min : float or ndarray, optional — 输入下界
        u_max : float or ndarray, optional — 输入上界

        返回
        ----
        u : ndarray (m,) — 最优控制输入（第一步）
        """
        x = np.asarray(x, dtype=float)
        N, m = self.N, self.m

        if x_ref is not None:
            x_ref = np.asarray(x_ref, dtype=float)
            # 修改为跟踪问题
            x_err = x - x_ref
            f = self.F @ x_err
        else:
            f = self.F @ x

        # 构建约束
        A_ineq = None
        b_ineq = None

        if u_min is not None or u_max is not None:
            constraints_A = []
            constraints_b = []

            if u_min is not None:
                u_min_val = u_min if np.isscalar(u_min) else u_min[0]
                constraints_A.append(-np.eye(N * m))
                constraints_b.append(np.full(N * m, -u_min_val))

            if u_max is not None:
                u_max_val = u_max if np.isscalar(u_max) else u_max[0]
                constraints_A.append(np.eye(N * m))
                constraints_b.append(np.full(N * m, u_max_val))

            A_ineq = np.vstack(constraints_A)
            b_ineq = np.concatenate(constraints_b)

        # 求解 QP
        u_opt = _qp_solve_simple(self.H, f, A_ineq, b_ineq)

        # 返回第一步控制
        return u_opt[:m]

    def simulate(self, x0, n_steps, x_ref=None, u_min=None, u_max=None,
                 disturbance=None):
        """
        闭环 MPC 仿真

        参数
        ----
        x0 : ndarray — 初始状态
        n_steps : int — 仿真步数
        x_ref : ndarray or callable, optional — 参考状态
        u_min, u_max : float, optional — 输入约束
        disturbance : ndarray (n_steps, n), optional — 扰动

        返回
        ----
        x_hist : ndarray (n_steps+1, n) — 状态历史
        u_hist : ndarray (n_steps, m) — 控制历史
        """
        x = np.asarray(x0, dtype=float).copy()
        x_hist = np.zeros((n_steps + 1, self.n))
        u_hist = np.zeros((n_steps, self.m))
        x_hist[0] = x

        for k in range(n_steps):
            # 获取参考
            if callable(x_ref):
                ref = x_ref(k)
            elif x_ref is not None:
                ref = x_ref
            else:
                ref = None

            # 计算控制
            u = self.compute_control(x, ref, u_min, u_max)
            u_hist[k] = u

            # 状态更新
            x = self.A @ x + self.B @ u
            if disturbance is not None:
                x += disturbance[k]

            x_hist[k + 1] = x

        return x_hist, u_hist


# ============ 跟踪 MPC ============

def mpc_tracking(A, B, C, N, Q, R, y_ref, x0, n_steps,
                 u_min=None, u_max=None):
    """
    输出跟踪 MPC

    参数
    ----
    A, B, C : ndarray — 系统矩阵
    N : int — 预测步长
    Q : ndarray — 输出权重
    R : ndarray — 输入权重
    y_ref : ndarray or callable — 参考输出
    x0 : ndarray — 初始状态
    n_steps : int — 仿真步数

    返回
    ----
    x_hist, u_hist, y_hist : ndarray — 状态、控制、输出历史
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    C = np.asarray(C, dtype=float)
    n = A.shape[0]
    m = B.shape[1]
    p = C.shape[0]

    # 状态权重 = C'QC
    Qx = C.T @ Q @ C
    mpc = LinearMPC(A, B, C, N, Qx, R)

    x = np.asarray(x0, dtype=float).copy()
    x_hist = np.zeros((n_steps + 1, n))
    u_hist = np.zeros((n_steps, m))
    y_hist = np.zeros((n_steps + 1, p))
    x_hist[0] = x
    y_hist[0] = C @ x

    for k in range(n_steps):
        if callable(y_ref):
            yr = y_ref(k)
        else:
            yr = y_ref

        # 将输出参考转换为状态参考（伪逆）
        x_ref = np.linalg.lstsq(C, yr, rcond=None)[0]

        u = mpc.compute_control(x, x_ref, u_min, u_max)
        u_hist[k] = u
        x = A @ x + B @ u
        x_hist[k + 1] = x
        y_hist[k + 1] = C @ x

    return x_hist, u_hist, y_hist


# ============ 经济 MPC ============

def economic_mpc(A, B, l_func, N, x0, n_steps,
                 x_min=None, x_max=None, u_min=None, u_max=None):
    """
    经济 MPC（简化版）

    最小化经济代价而非跟踪误差。

    参数
    ----
    A, B : ndarray — 系统矩阵
    l_func : callable — 阶段代价 l(x, u) -> float
    N : int — 预测步长
    x0 : ndarray — 初始状态
    n_steps : int — 仿真步数
    x_min, x_max : float, optional — 状态约束
    u_min, u_max : float, optional — 输入约束

    返回
    ----
    x_hist, u_hist, cost_hist : ndarray
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    n = A.shape[0]
    m = B.shape[1]

    x = np.asarray(x0, dtype=float).copy()
    x_hist = np.zeros((n_steps + 1, n))
    u_hist = np.zeros((n_steps, m))
    cost_hist = np.zeros(n_steps)
    x_hist[0] = x

    for k in range(n_steps):
        # 简化：用随机搜索找最优控制序列
        best_cost = np.inf
        best_u0 = np.zeros(m)

        n_samples = 100
        for _ in range(n_samples):
            # 随机控制序列
            u_seq = np.random.randn(N, m) * 0.5
            if u_min is not None:
                u_seq = np.maximum(u_seq, u_min)
            if u_max is not None:
                u_seq = np.minimum(u_seq, u_max)

            # 模拟预测
            x_pred = x.copy()
            total_cost = 0.0
            feasible = True

            for i in range(N):
                total_cost += l_func(x_pred, u_seq[i])
                x_pred = A @ x_pred + B @ u_seq[i]

                if x_min is not None and np.any(x_pred < x_min):
                    feasible = False
                    break
                if x_max is not None and np.any(x_pred > x_max):
                    feasible = False
                    break

            if feasible and total_cost < best_cost:
                best_cost = total_cost
                best_u0 = u_seq[0].copy()

        u_hist[k] = best_u0
        cost_hist[k] = best_cost
        x = A @ x + B @ best_u0
        x_hist[k + 1] = x

    return x_hist, u_hist, cost_hist


# ============ 显式 MPC ============

def explicit_mpc_1d(A, B, Q, R, N, u_min, u_max, n_regions=50):
    """
    1D 显式 MPC（分段线性控制律）

    通过离线计算将 MPC 转化为查找表。

    参数
    ----
    A, B : float — 1D 系统参数
    Q, R : float — 权重
    N : int — 预测步长
    u_min, u_max : float — 输入约束
    n_regions : int — 状态空间划分数

    返回
    ----
    x_grid : ndarray — 状态网格
    u_table : ndarray — 对应的最优控制
    """
    A = float(A)
    B = float(B)

    # 在状态空间上采样
    x_range = max(abs(u_max), abs(u_min)) * 5
    x_grid = np.linspace(-x_range, x_range, n_regions)
    u_table = np.zeros(n_regions)

    A_mat = np.array([[A]])
    B_mat = np.array([[B]])
    Q_mat = np.array([[Q]])
    R_mat = np.array([[R]])

    mpc = LinearMPC(A_mat, B_mat, np.array([[1.0]]), N, Q_mat, R_mat)

    for i, x_val in enumerate(x_grid):
        u = mpc.compute_control(np.array([x_val]), u_min=u_min, u_max=u_max)
        u_table[i] = u[0]

    return x_grid, u_table
