"""
HaLa 控制系统 - 鲁棒控制

提供 H∞ 控制、μ 分析、鲁棒稳定性等功能。纯 NumPy 实现。
"""

import numpy as np


# ============ Riccati 方程求解 ============

def solve_riccati(A, B, Q, R):
    """
    求解连续代数 Riccati 方程 (CARE)

    A'X + XA - XBR^{-1}B'X + Q = 0

    使用 Schur 分解法。

    参数
    ----
    A : ndarray (n, n) — 系统矩阵
    B : ndarray (n, m) — 输入矩阵
    Q : ndarray (n, n) — 状态权重（半正定）
    R : ndarray (m, m) — 输入权重（正定）

    返回
    ----
    X : ndarray (n, n) — Riccati 方程的解
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    Q = np.asarray(Q, dtype=float)
    R = np.asarray(R, dtype=float)
    n = A.shape[0]

    R_inv = np.linalg.inv(R)
    BR = B @ R_inv @ B.T
    hamiltonian = np.block(
        [
            [A, -BR],
            [-Q, -A.T],
        ]
    )

    eigenvalues, eigenvectors = np.linalg.eig(hamiltonian)
    stable_idx = np.argsort(eigenvalues.real)[:n]
    invariant_subspace = eigenvectors[:, stable_idx]
    upper_block = invariant_subspace[:n, :]
    lower_block = invariant_subspace[n:, :]
    return np.real(lower_block @ np.linalg.inv(upper_block))


def solve_dare(A, B, Q, R):
    """
    求解离散代数 Riccati 方程 (DARE)

    X = A'XA - A'XB(R + B'XB)^{-1}B'XA + Q

    参数
    ----
    A, B, Q, R : ndarray — 系统矩阵

    返回
    ----
    X : ndarray — DARE 的解
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    Q = np.asarray(Q, dtype=float)
    R = np.asarray(R, dtype=float)
    n = A.shape[0]

    A_inv = np.linalg.inv(A)
    BR = B @ np.linalg.inv(R) @ B.T

    # 构造辛矩阵
    Z = np.block([
        [A + BR @ A_inv.T @ Q, -BR @ A_inv.T],
        [-A_inv.T @ Q, A_inv.T]
    ])

    eigenvalues, eigenvectors = np.linalg.eig(Z)

    # 选择模小于 1 的特征值
    idx = np.argsort(np.abs(eigenvalues))
    stable_idx = idx[:n]

    U = eigenvectors[:, stable_idx]
    U1 = U[:n, :]
    U2 = U[n:, :]

    X = np.real(U2 @ np.linalg.inv(U1))
    return X


# ============ H∞ 控制 ============

def H_infinity_norm(A, B, C, D, tol=1e-6, max_iter=100):
    """
    计算线性系统的 H∞ 范数。

    对稳定连续时间状态空间系统，直接在频域上估计
    ``sup_w sigma_max(G(jw))``。这比当前的 Hamiltonian 判据实现更稳健，
    也能正确覆盖低阶 SISO 场景。
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    C = np.asarray(C, dtype=float)
    D = np.asarray(D, dtype=float)
    n = A.shape[0]
    eye_n = np.eye(n)
    poles = np.linalg.eigvals(A)

    # 边界稳定或不稳定连续系统的 H∞ 范数不有限。
    if np.any(np.real(poles) >= -tol):
        return np.inf

    pole_scale = max(1.0, float(np.max(np.abs(poles))) if poles.size else 1.0)
    base_points = int(np.clip(max_iter * 8, 256, 2048))
    freqs = np.concatenate((
        [0.0],
        np.logspace(np.log10(pole_scale) - 6.0, np.log10(pole_scale) + 6.0, base_points),
    ))

    def _sigma_max(omega: float) -> float:
        resolvent = np.linalg.solve(1j * omega * eye_n - A, B)
        response = C @ resolvent + D
        singular_values = np.linalg.svd(response, compute_uv=False)
        return float(singular_values[0]) if singular_values.size else 0.0

    sigma_values = np.array([_sigma_max(freq) for freq in freqs], dtype=float)
    best = float(np.max(sigma_values))
    best_idx = int(np.argmax(sigma_values))

    for _ in range(min(max_iter, 8)):
        if best_idx == 0 or best_idx == len(freqs) - 1:
            break

        left = freqs[best_idx - 1]
        right = freqs[best_idx + 1]
        if left <= 0 or right <= left:
            break
        if right / left <= 1.0 + 10.0 * tol:
            break

        local_freqs = np.geomspace(left, right, 65)
        local_sigmas = np.array([_sigma_max(freq) for freq in local_freqs], dtype=float)
        local_idx = int(np.argmax(local_sigmas))
        local_best = float(local_sigmas[local_idx])

        if local_best <= best + tol and right / left <= 1.0 + 100.0 * tol:
            break

        best = max(best, local_best)
        freqs = local_freqs
        best_idx = local_idx

    return best


def hinf_controller(A, B1, B2, C1, C2, D11, D12, D21, D22, gamma):
    """
    H∞ 状态反馈控制器设计（简化版）

    求解次优 H∞ 控制问题。

    参数
    ----
    A, B1, B2, C1, C2, D11, D12, D21, D22 : ndarray — 广义被控对象矩阵
    gamma : float — 性能水平

    返回
    ----
    K : ndarray — 控制器增益矩阵
    X : ndarray — Riccati 方程解
    """
    A = np.asarray(A, dtype=float)
    B2 = np.asarray(B2, dtype=float)
    C1 = np.asarray(C1, dtype=float)
    D12 = np.asarray(D12, dtype=float)
    B1 = np.asarray(B1, dtype=float)
    n = A.shape[0]

    g2 = gamma ** 2

    # 简化：假设 D12'D12 = I, D21D21' = I
    R = D12.T @ D12
    Q = C1.T @ C1

    # 修正 Riccati 方程
    B_aug = np.hstack([B1 / gamma, B2])
    R_aug = np.eye(B_aug.shape[1])

    X = solve_riccati(A, B_aug, Q, R_aug)

    # 控制器增益
    K = -np.linalg.inv(R) @ B2.T @ X
    return K, X


# ============ 鲁棒稳定性分析 ============

def robust_stability_margin(A, B, C, D):
    """
    计算鲁棒稳定性裕度

    返回最小的 σ̄(G(jω)) 的倒数。

    参数
    ----
    A, B, C, D : ndarray — 系统矩阵

    返回
    ----
    margin : float — 鲁棒稳定性裕度
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    C = np.asarray(C, dtype=float)
    D = np.asarray(D, dtype=float)

    # 在多个频率点评估
    freqs = np.logspace(-3, 3, 500)
    max_sv = 0.0

    for w in freqs:
        jw = 1j * w
        G = C @ np.linalg.inv(jw * np.eye(A.shape[0]) - A) @ B + D
        sv = np.linalg.svd(G, compute_uv=False)
        max_sv = max(max_sv, sv[0])

    return 1.0 / max_sv if max_sv > 0 else np.inf


def mu_analysis(M, block_structure):
    """
    结构奇异值 μ 分析（上界估计）

    使用 D-K 迭代的 D 缩放上界。

    参数
    ----
    M : ndarray — 频率响应矩阵
    block_structure : list of int — 不确定性块大小

    返回
    ----
    mu_upper : float — μ 的上界
    """
    M = np.asarray(M, dtype=complex)
    n = M.shape[0]

    # 简化：使用对角 D 缩放
    # μ(M) ≤ min_D σ̄(DMD^{-1})
    best_mu = np.linalg.svd(M, compute_uv=False)[0]

    # 尝试多组 D 缩放
    for _ in range(50):
        d = np.exp(np.random.randn(n) * 0.5)
        D = np.diag(d)
        D_inv = np.diag(1.0 / d)
        scaled = D @ M @ D_inv
        sv = np.linalg.svd(scaled, compute_uv=False)[0]
        best_mu = min(best_mu, sv)

    return float(best_mu)


def small_gain_theorem(G1_norm, G2_norm):
    """
    小增益定理稳定性判据

    参数
    ----
    G1_norm : float — G1 的 H∞ 范数
    G2_norm : float — G2 的 H∞ 范数

    返回
    ----
    stable : bool — 是否满足小增益条件
    margin : float — 稳定性裕度 (1 - ||G1||·||G2||)
    """
    product = G1_norm * G2_norm
    return product < 1.0, 1.0 - product


def uncertainty_model(G_nom, W_in=None, W_out=None):
    """
    乘性不确定性模型

    G = (I + W_out Δ_out) G_nom (I + W_in Δ_in)

    参数
    ----
    G_nom : ndarray — 标称传递函数矩阵
    W_in : ndarray, optional — 输入不确定性权重
    W_out : ndarray, optional — 输出不确定性权重

    返回
    ----
    info : dict — 不确定性模型信息
    """
    G_nom = np.asarray(G_nom, dtype=complex)
    p, m = G_nom.shape

    if W_in is None:
        W_in = 0.1 * np.eye(m)
    if W_out is None:
        W_out = 0.1 * np.eye(p)

    W_in = np.asarray(W_in, dtype=complex)
    W_out = np.asarray(W_out, dtype=complex)

    return {
        'nominal': G_nom,
        'W_in': W_in,
        'W_out': W_out,
        'input_uncertainty_norm': np.linalg.norm(W_in, 2),
        'output_uncertainty_norm': np.linalg.norm(W_out, 2),
    }


# ============ 混合灵敏度设计 ============

def mixed_sensitivity(A, B, C, D, W1_num, W1_den, W2_num=None, W2_den=None,
                      W3_num=None, W3_den=None, sr=None):
    """
    混合灵敏度 H∞ 设计

    最小化 || W1 S; W2 KS; W3 T ||_∞

    参数
    ----
    A, B, C, D : ndarray — 被控对象状态空间
    W1_num, W1_den : array — 灵敏度权重传递函数
    W2_num, W2_den : array, optional — 控制灵敏度权重
    W3_num, W3_den : array, optional — 补灵敏度权重

    返回
    ----
    info : dict — 设计结果
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    C = np.asarray(C, dtype=float)
    D = np.asarray(D, dtype=float)

    # 评估灵敏度函数
    freqs = np.logspace(-3, 3, 200)
    n = A.shape[0]
    I_p = np.eye(C.shape[0])

    S_mag = []
    T_mag = []

    for w in freqs:
        jw = 1j * w
        G = C @ np.linalg.inv(jw * np.eye(n) - A) @ B + D
        S = np.linalg.inv(I_p + G)
        T = I_p - S
        S_mag.append(np.linalg.svd(S, compute_uv=False)[0])
        T_mag.append(np.linalg.svd(T, compute_uv=False)[0])

    return {
        'frequencies': freqs,
        'S_magnitude': np.array(S_mag),
        'T_magnitude': np.array(T_mag),
        'S_peak': max(S_mag),
        'T_peak': max(T_mag),
    }


def loop_shaping(A, B, C, D, Wd_gain=1.0):
    """
    回路成形设计

    参数
    ----
    A, B, C, D : ndarray — 被控对象
    Wd_gain : float — 期望回路增益

    返回
    ----
    K : ndarray — 回路成形控制器增益
    """
    A = np.asarray(A, dtype=float)
    B = np.asarray(B, dtype=float)
    C = np.asarray(C, dtype=float)
    n = A.shape[0]

    # LQR 作为回路成形的基础
    Q = Wd_gain * C.T @ C
    R = np.eye(B.shape[1])

    X = solve_riccati(A, B, Q, R)
    K = -np.linalg.inv(R) @ B.T @ X
    return K


def gap_metric(A1, B1, C1, D1, A2, B2, C2, D2):
    """
    间隙度量计算

    衡量两个系统之间的"距离"。

    参数
    ----
    A1, B1, C1, D1 : ndarray — 系统 1
    A2, B2, C2, D2 : ndarray — 系统 2

    返回
    ----
    gap : float — 间隙度量 (0 到 1)
    """
    freqs = np.logspace(-3, 3, 300)
    max_gap = 0.0

    for w in freqs:
        jw = 1j * w
        n1 = A1.shape[0]
        n2 = A2.shape[0]

        G1 = C1 @ np.linalg.inv(jw * np.eye(n1) - A1) @ B1 + D1
        G2 = C2 @ np.linalg.inv(jw * np.eye(n2) - A2) @ B2 + D2

        diff = G1 - G2
        sv_diff = np.linalg.svd(diff, compute_uv=False)
        sv_g1 = np.linalg.svd(np.vstack([np.eye(G1.shape[1]), G1]), compute_uv=False)
        sv_g2 = np.linalg.svd(np.vstack([np.eye(G2.shape[1]), G2]), compute_uv=False)

        if sv_g1[-1] > 0 and sv_g2[-1] > 0:
            gap_w = sv_diff[0] / (sv_g1[-1] * sv_g2[-1])
            max_gap = max(max_gap, gap_w)

    return min(max_gap, 1.0)
