"""
HaLa 控制系统设计模块

提供极点配置、LQR、LQE、PID 等控制器设计功能。
仅依赖 numpy，不依赖 python-control 或 scipy。
"""

import numpy as np
from typing import Optional, Tuple

from hala.control.core import TransferFunction, StateSpace


# ===========================================================================
# 内部工具
# ===========================================================================

def _to_mat(x):
    """确保返回二维 float 数组。"""
    return np.atleast_2d(np.asarray(x, dtype=float))


def _controllability_matrix(A, B):
    """计算能控性矩阵 Mc = [B, AB, A^2B, ..., A^{n-1}B]。"""
    A = _to_mat(A)
    B = _to_mat(B)
    n = A.shape[0]
    Mc = np.zeros((n, n * B.shape[1]))
    col = B.copy()
    for i in range(n):
        Mc[:, i * B.shape[1]:(i + 1) * B.shape[1]] = col
        col = A @ col
    return Mc


# ===========================================================================
# Riccati 方程求解器
# ===========================================================================

def _solve_care(A, B, Q, R):
    """
    求解连续代数 Riccati 方程 (CARE):
        A'P + PA - PBR^{-1}B'P + Q = 0

    使用 Schur 分解 (实 Schur) 方法:
    构造 Hamiltonian 矩阵 H = [[A, -B R^{-1} B'], [-Q, -A']]，
    对 H 做 Schur 分解，取稳定子空间求 P。

    返回
    ----
    P : ndarray — Riccati 方程的解
    """
    A = _to_mat(A)
    B = _to_mat(B)
    Q = _to_mat(Q)
    R = _to_mat(R)

    n = A.shape[0]
    R_inv = np.linalg.inv(R)
    S = B @ R_inv @ B.T

    # Hamiltonian 矩阵
    H = np.block([
        [A, -S],
        [-Q, -A.T]
    ])

    # 特征分解
    eigvals, eigvecs = np.linalg.eig(H)

    # 选取具有负实部的特征值对应的特征向量（稳定子空间）
    idx = np.where(np.real(eigvals) < 0)[0]
    if len(idx) < n:
        raise ValueError("CARE 无法求解：稳定子空间维数不足")

    # 取前 n 个稳定特征向量
    idx = idx[:n]
    U = eigvecs[:, idx]

    U1 = U[:n, :]
    U2 = U[n:, :]

    P = np.real(U2 @ np.linalg.inv(U1))
    return P


def _solve_dare(A, B, Q, R):
    """
    求解离散代数 Riccati 方程 (DARE):
        P = A'PA - A'PB(R + B'PB)^{-1}B'PA + Q

    使用 symplectic 矩阵的广义特征值方法。

    返回
    ----
    P : ndarray — Riccati 方程的解
    """
    A = _to_mat(A)
    B = _to_mat(B)
    Q = _to_mat(Q)
    R = _to_mat(R)

    n = A.shape[0]
    A_inv = np.linalg.inv(A)
    S = B @ np.linalg.inv(R) @ B.T

    # 构造 symplectic 矩阵对 (迭代法作为后备)
    # 使用 doubling algorithm (SDA) 求解 DARE
    A_k = A.copy()
    G_k = S.copy()
    H_k = Q.copy()

    max_iter = 200
    tol = 1e-12

    for _ in range(max_iter):
        A_inv_k = np.linalg.inv(np.eye(n) + G_k @ H_k)
        A_new = A_k @ A_inv_k @ A_k
        G_new = G_k + A_k @ A_inv_k @ G_k @ A_k.T
        H_new = H_k + A_k.T @ H_k @ A_inv_k @ A_k

        if np.linalg.norm(H_new - H_k) < tol:
            return H_new

        A_k = A_new
        G_k = G_new
        H_k = H_new

    return H_k


# ===========================================================================
# 极点配置
# ===========================================================================

def acker(A, B, desired_poles):
    """
    Ackermann 公式极点配置（仅限单输入系统）。

    K = [0 0 ... 1] @ inv(Mc) @ phi(A)

    其中 Mc 是能控性矩阵，phi 是期望特征多项式。

    参数
    ----
    A : array_like — 状态矩阵 (n x n)
    B : array_like — 输入矩阵 (n x 1)
    desired_poles : array_like — 期望闭环极点

    返回
    ----
    K : ndarray — 状态反馈增益 (1 x n)
    """
    A = _to_mat(A)
    B = _to_mat(B)
    desired_poles = np.asarray(desired_poles, dtype=complex)
    n = A.shape[0]

    if B.shape[1] != 1:
        raise ValueError("Ackermann 公式仅适用于单输入系统 (B 必须为 n x 1)")
    if len(desired_poles) != n:
        raise ValueError(f"期望极点数 ({len(desired_poles)}) 必须等于状态维数 ({n})")

    # 能控性矩阵
    Mc = _controllability_matrix(A, B)
    if np.linalg.matrix_rank(Mc) < n:
        raise ValueError("系统不完全能控，无法进行极点配置")

    # 期望特征多项式系数 (降幂): s^n + a1*s^{n-1} + ... + an
    char_coeffs = np.real_if_close(np.poly(desired_poles))

    # phi(A) = A^n + a1*A^{n-1} + ... + an*I
    phi_A = np.zeros((n, n), dtype=complex)
    for index, coeff in enumerate(char_coeffs):
        power = n - index
        if power == 0:
            phi_A += coeff * np.eye(n)
        else:
            phi_A += coeff * np.linalg.matrix_power(A, power)

    # e_n = [0, 0, ..., 1]
    e_n = np.zeros(n)
    e_n[-1] = 1.0

    K = (e_n @ np.linalg.inv(Mc) @ phi_A).reshape(1, -1)
    return np.real_if_close(K)


def place(A, B, desired_poles):
    """
    极点配置（状态反馈增益设计）。

    设计 K 使得 eig(A - BK) = desired_poles。
    对单输入系统使用 Ackermann 公式，多输入系统使用迭代方法。

    参数
    ----
    A : array_like — 状态矩阵
    B : array_like — 输入矩阵
    desired_poles : array_like — 期望闭环极点

    返回
    ----
    K : ndarray — 状态反馈增益矩阵
    """
    A = _to_mat(A)
    B = _to_mat(B)
    desired_poles = np.asarray(desired_poles, dtype=complex)

    if B.shape[1] == 1:
        return acker(A, B, desired_poles)

    # 多输入情况：使用基于 Schur 分解的方法
    n = A.shape[0]
    m = B.shape[1]

    if len(desired_poles) != n:
        raise ValueError(f"期望极点数 ({len(desired_poles)}) 必须等于状态维数 ({n})")

    # 简化方法：将多输入问题转化为一系列单输入问题
    # 使用 QR 分解选择有效输入方向
    # 这里使用迭代优化方法
    K = np.zeros((m, n))

    # 初始猜测：使用 LQR 类似的方法
    Q_temp = np.eye(n)
    R_temp = np.eye(m)
    try:
        P = _solve_care(A, B, Q_temp, R_temp)
        K = np.linalg.inv(R_temp) @ B.T @ P
    except Exception:
        pass

    # Newton 迭代微调
    for iteration in range(100):
        cl_poles = np.linalg.eigvals(A - B @ K)
        cl_poles_sorted = np.sort_complex(cl_poles)
        desired_sorted = np.sort_complex(desired_poles)

        error = np.max(np.abs(cl_poles_sorted - desired_sorted))
        if error < 1e-10:
            break

        # 数值梯度下降
        eps = 1e-7
        for i in range(m):
            for j in range(n):
                K_pert = K.copy()
                K_pert[i, j] += eps
                poles_pert = np.sort_complex(np.linalg.eigvals(A - B @ K_pert))
                grad = np.sum(np.abs(poles_pert - desired_sorted) -
                              np.abs(cl_poles_sorted - desired_sorted)) / eps
                K[i, j] -= 0.1 * grad

    return np.real(K)


# ===========================================================================
# LQR / LQE
# ===========================================================================

def lqr(A, B, Q, R, N=None):
    """
    线性二次型调节器 (LQR)。

    最小化 J = integral(x'Qx + u'Ru + 2x'Nu) dt
    求解 CARE: A'P + PA - PBR^{-1}B'P + Q = 0

    参数
    ----
    A, B : array_like — 状态矩阵和输入矩阵
    Q : array_like — 状态权重 (半正定)
    R : array_like — 输入权重 (正定)
    N : array_like, optional — 交叉权重

    返回
    ----
    K : ndarray — 最优反馈增益
    S : ndarray — Riccati 方程的解
    E : ndarray — 闭环极点
    """
    A = _to_mat(A)
    B = _to_mat(B)
    Q = _to_mat(Q)
    R = _to_mat(R)

    if N is not None:
        N = _to_mat(N)
        # 变量替换消除交叉项
        R_inv = np.linalg.inv(R)
        A_bar = A - B @ R_inv @ N.T
        Q_bar = Q - N @ R_inv @ N.T
        S = _solve_care(A_bar, B, Q_bar, R)
        K = np.linalg.inv(R) @ (B.T @ S + N.T)
    else:
        S = _solve_care(A, B, Q, R)
        K = np.linalg.inv(R) @ B.T @ S

    E = np.linalg.eigvals(A - B @ K)
    return K, S, E


def lqe(A, G, C, QN, RN):
    """
    线性二次型估计器 (Kalman 滤波器增益)。

    LQR 的对偶问题：求解
        AP + PA' - PC'RN^{-1}CP + G QN G' = 0

    参数
    ----
    A : array_like — 状态矩阵
    G : array_like — 过程噪声输入矩阵
    C : array_like — 输出矩阵
    QN : array_like — 过程噪声协方差
    RN : array_like — 测量噪声协方差

    返回
    ----
    L : ndarray — 观测器增益
    P : ndarray — Riccati 方程的解
    E : ndarray — 估计器极点
    """
    A = _to_mat(A)
    G = _to_mat(G)
    C = _to_mat(C)
    QN = _to_mat(QN)
    RN = _to_mat(RN)

    # 对偶: lqr(A', C', G QN G', RN)
    Q_dual = G @ QN @ G.T
    P = _solve_care(A.T, C.T, Q_dual, RN)
    L = P @ C.T @ np.linalg.inv(RN)
    E = np.linalg.eigvals(A - L @ C)
    return L, P, E


def dlqr(A, B, Q, R, N=None):
    """
    离散时间 LQR。

    求解 DARE: P = A'PA - A'PB(R+B'PB)^{-1}B'PA + Q

    参数
    ----
    A, B : array_like — 离散状态/输入矩阵
    Q : array_like — 状态权重
    R : array_like — 输入权重
    N : array_like, optional — 交叉权重

    返回
    ----
    K : ndarray — 最优反馈增益
    S : ndarray — Riccati 方程的解
    E : ndarray — 闭环极点
    """
    A = _to_mat(A)
    B = _to_mat(B)
    Q = _to_mat(Q)
    R = _to_mat(R)

    if N is not None:
        N = _to_mat(N)
        A_bar = A - B @ np.linalg.inv(R) @ N.T
        Q_bar = Q - N @ np.linalg.inv(R) @ N.T
        S = _solve_dare(A_bar, B, Q_bar, R)
        K = np.linalg.inv(R + B.T @ S @ B) @ (B.T @ S @ A + N.T)
    else:
        S = _solve_dare(A, B, Q, R)
        K = np.linalg.inv(R + B.T @ S @ B) @ B.T @ S @ A

    E = np.linalg.eigvals(A - B @ K)
    return K, S, E


# ===========================================================================
# PID
# ===========================================================================

def pid(Kp, Ki=0, Kd=0, tau_f=0):
    """
    创建 PID 控制器传递函数。

    G(s) = Kp + Ki/s + Kd*s/(tau_f*s + 1)

    参数
    ----
    Kp : float — 比例增益
    Ki : float — 积分增益
    Kd : float — 微分增益
    tau_f : float — 微分滤波时间常数

    返回
    ----
    TransferFunction — PID 控制器
    """
    # 构建各部分的 num/den，然后合并为一个传递函数
    # 公共分母: s * (tau_f*s + 1)  (当 Ki!=0 且 Kd!=0 且 tau_f>0)
    # 分情况讨论以避免不必要的高阶项

    if Ki == 0 and Kd == 0:
        # 纯 P
        return TransferFunction([Kp], [1])

    if Kd == 0:
        # PI: Kp + Ki/s = (Kp*s + Ki) / s
        return TransferFunction([Kp, Ki], [1, 0])

    if Ki == 0:
        if tau_f > 0:
            # PD with filter: Kp + Kd*s/(tau_f*s+1)
            # = (Kp*(tau_f*s+1) + Kd*s) / (tau_f*s+1)
            # = ((Kp*tau_f + Kd)*s + Kp) / (tau_f*s + 1)
            num = [Kp * tau_f + Kd, Kp]
            den = [tau_f, 1]
        else:
            # PD (ideal): Kp + Kd*s = (Kd*s + Kp) / 1
            num = [Kd, Kp]
            den = [1]
        return TransferFunction(num, den)

    # 完整 PID
    if tau_f > 0:
        # PID with filter:
        # Kp + Ki/s + Kd*s/(tau_f*s+1)
        # 公共分母: s*(tau_f*s + 1)
        # = [Kp*s*(tau_f*s+1) + Ki*(tau_f*s+1) + Kd*s^2] / [s*(tau_f*s+1)]
        # 分子: (Kp*tau_f + Kd)*s^2 + (Kp + Ki*tau_f)*s + Ki
        num = [Kp * tau_f + Kd, Kp + Ki * tau_f, Ki]
        den = [tau_f, 1, 0]
    else:
        # PID (ideal derivative):
        # Kp + Ki/s + Kd*s = (Kd*s^2 + Kp*s + Ki) / s
        num = [Kd, Kp, Ki]
        den = [1, 0]

    return TransferFunction(num, den)


# ===========================================================================
# PID 自动整定
# ===========================================================================

def pid_design(sys, method='ziegler_nichols', **kwargs):
    """
    PID 参数自动整定。

    参数
    ----
    sys : TransferFunction 或 StateSpace
    method : str
        'ziegler_nichols', 'cohen_coon', 'imc'

    返回
    ----
    (Kp, Ki, Kd)
    """
    if method == 'ziegler_nichols':
        return _ziegler_nichols(sys, **kwargs)
    elif method == 'cohen_coon':
        return _cohen_coon(sys, **kwargs)
    elif method == 'imc':
        return _imc_tuning(sys, **kwargs)
    else:
        raise ValueError(f"未知的整定方法: {method}")


def _get_num_den(sys):
    """提取 num, den 系数。"""
    if isinstance(sys, TransferFunction):
        return (np.atleast_1d(np.asarray(sys.num, dtype=float)),
                np.atleast_1d(np.asarray(sys.den, dtype=float)))
    elif isinstance(sys, StateSpace):
        A = _to_mat(sys.A)
        B = _to_mat(sys.B)
        C = _to_mat(sys.C)
        D = _to_mat(sys.D)
        n = A.shape[0]
        den = np.real(np.poly(np.linalg.eigvals(A)))
        d_val = D.item()
        s_pts = np.linspace(1.0, float(n + 2), n + 1)
        g_vals = np.empty(n + 1)
        I_n = np.eye(n)
        for i, s in enumerate(s_pts):
            g_vals[i] = (C @ np.linalg.solve(s * I_n - A, B) + D).item()
        num_vals = g_vals * np.polyval(den, s_pts)
        num_order = n if abs(d_val) > 1e-14 else n - 1
        V = np.vander(s_pts, num_order + 1)
        num, _, _, _ = np.linalg.lstsq(V, num_vals, rcond=None)
        num[np.abs(num) < 1e-10] = 0.0
        return num, den
    else:
        raise TypeError(f"不支持的系统类型: {type(sys)}")


def _step_response_simple(sys, t_final=None, n_points=2000):
    """简易阶跃响应（欧拉法），用于 PID 整定。"""
    if isinstance(sys, TransferFunction):
        # 转为可控标准型 SS
        num_orig, den_orig = _get_num_den(sys)
        # 归一化
        den = den_orig / den_orig[0]
        num = num_orig / den_orig[0]
        n = len(den) - 1
        if n == 0:
            # 静态增益
            t = np.linspace(0, 1, n_points)
            y = np.ones(n_points) * num[0]
            return t, y
        # 可控标准型
        A = np.zeros((n, n))
        A[:-1, 1:] = np.eye(n - 1)
        A[-1, :] = -den[1:][::-1]
        B = np.zeros((n, 1))
        B[-1, 0] = 1.0
        # 分子对齐
        num_padded = np.zeros(n + 1)
        num_padded[n + 1 - len(num):] = num
        C = np.zeros((1, n))
        for i in range(n):
            C[0, i] = num_padded[i + 1] - num_padded[0] * den[i + 1]
        D_val = num_padded[0]
    elif isinstance(sys, StateSpace):
        A = _to_mat(sys.A)
        B = _to_mat(sys.B)
        C = _to_mat(sys.C)
        D_val = _to_mat(sys.D).item()
        n = A.shape[0]
    else:
        raise TypeError(f"不支持的系统类型: {type(sys)}")

    # 估计合适的仿真时间
    if t_final is None:
        eigvals = np.linalg.eigvals(A)
        real_parts = np.real(eigvals)
        neg_parts = real_parts[real_parts < 0]
        if len(neg_parts) > 0:
            t_final = -5.0 / np.max(neg_parts)  # 5 倍最慢时间常数
        else:
            t_final = 50.0
        t_final = min(t_final, 500.0)

    dt = t_final / n_points
    t = np.linspace(0, t_final, n_points)
    x = np.zeros((n, 1))
    y = np.zeros(n_points)

    for k in range(n_points):
        y[k] = (C @ x + D_val).item()
        x = x + dt * (A @ x + B)

    return t, y


def _ziegler_nichols(sys, controller_type='PID'):
    """Ziegler-Nichols 临界比例度法。"""
    num, den = _get_num_den(sys)

    # 寻找临界增益 Ku: 使闭环系统刚好不稳定
    K_test = np.logspace(-2, 3, 1000)
    Ku = None
    Tu = None

    for K in K_test:
        # 闭环特征多项式: den + K * num
        len_max = max(len(den), len(num))
        d = np.zeros(len_max)
        n = np.zeros(len_max)
        d[len_max - len(den):] = den
        n[len_max - len(num):] = num
        char_poly = d + K * n
        poles = np.roots(char_poly)
        real_parts = np.real(poles)

        if np.any(real_parts > 0):
            Ku = K
            imag_parts = np.imag(poles[np.abs(real_parts) < 0.1 * np.max(np.abs(real_parts) + 1e-10)])
            if len(imag_parts) > 0 and np.max(np.abs(imag_parts)) > 0:
                Tu = 2 * np.pi / np.max(np.abs(imag_parts))
            break

    if Ku is None or Tu is None:
        raise ValueError("无法找到临界增益，系统可能不适合 Ziegler-Nichols 方法")

    if controller_type == 'P':
        Kp, Ki, Kd = 0.5 * Ku, 0.0, 0.0
    elif controller_type == 'PI':
        Kp = 0.45 * Ku
        Ki = Kp / (0.83 * Tu)
        Kd = 0.0
    else:  # PID
        Kp = 0.6 * Ku
        Ki = Kp / (0.5 * Tu)
        Kd = Kp * 0.125 * Tu

    return Kp, Ki, Kd


def _cohen_coon(sys, **kwargs):
    """Cohen-Coon 方法（基于阶跃响应的 FOPDT 辨识）。"""
    t, y = _step_response_simple(sys)
    y = y.flatten()

    K_dc = y[-1]
    if abs(K_dc) < 1e-12:
        raise ValueError("系统稳态增益为零，不适合 Cohen-Coon 方法")

    y63 = 0.632 * K_dc
    y28 = 0.283 * K_dc

    idx63 = np.argmin(np.abs(y - y63))
    idx28 = np.argmin(np.abs(y - y28))

    tau = 1.5 * (t[idx63] - t[idx28])
    L = t[idx63] - tau

    if L <= 0:
        L = 0.1 * tau
    if tau <= 0:
        raise ValueError("无法估计时间常数")

    r = L / tau
    Kp = (1 / K_dc) * (tau / L) * (1.35 + 0.25 * r)
    Ti = L * (2.5 - 2 * r) / (1 + 0.6 * r)
    Td = L * 0.37 / (1 + 0.2 * r)

    Ki = Kp / Ti if Ti > 0 else 0.0
    Kd = Kp * Td

    return Kp, Ki, Kd


def _imc_tuning(sys, lambda_c=None, **kwargs):
    """内模控制 (IMC) 方法。"""
    t, y = _step_response_simple(sys)
    y = y.flatten()

    K_dc = y[-1]
    if abs(K_dc) < 1e-12:
        raise ValueError("系统稳态增益为零")

    y63 = 0.632 * K_dc
    idx63 = np.argmin(np.abs(y - y63))
    tau = t[idx63]

    y05 = 0.05 * K_dc
    idx05 = np.argmin(np.abs(y - y05))
    L = t[idx05]

    if lambda_c is None:
        lambda_c = max(0.25 * tau, 0.2 * L)
    if lambda_c <= 0:
        lambda_c = 0.1

    Kp = (tau + 0.5 * L) / (K_dc * (lambda_c + 0.5 * L))
    Ti = tau + 0.5 * L
    Td = tau * L / (2 * tau + L) if (2 * tau + L) > 0 else 0.0

    Ki = Kp / Ti if Ti > 0 else 0.0
    Kd = Kp * Td

    return Kp, Ki, Kd
