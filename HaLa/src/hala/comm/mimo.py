"""
HaLa 通信系统 - MIMO 系统模块

提供完整的 MIMO 通信系统实现：
- MIMO 信道生成（i.i.d. Rayleigh, 相关信道, Kronecker 模型）
- 空间复用（V-BLAST, ZF, MMSE, ML 检测）
- 空间分集（Alamouti STBC, MRC, EGC, SC）
- 波束成形（MRT, ZF-BF, MMSE-BF）
- MIMO 容量分析
- 大规模 MIMO (Massive MIMO) 基础

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List


# ============================================================
#  MIMO 信道生成
# ============================================================

def mimo_channel(n_rx, n_tx, n_samples=1, channel_type='rayleigh'):
    """
    生成 MIMO 信道矩阵

    Args:
        n_rx: 接收天线数
        n_tx: 发射天线数
        n_samples: 信道实现数
        channel_type: 'rayleigh', 'rician', 'los'

    Returns:
        H: 信道矩阵 (n_samples x n_rx x n_tx) 或 (n_rx x n_tx)

    Examples:
        >>> H = mimo_channel(4, 2)  # 4x2 MIMO
        >>> H = mimo_channel(4, 4, n_samples=1000)  # 1000 个信道实现
    """
    if channel_type == 'rayleigh':
        H = (np.random.randn(n_samples, n_rx, n_tx) +
             1j * np.random.randn(n_samples, n_rx, n_tx)) / np.sqrt(2)
    elif channel_type == 'rician':
        K = 10  # 默认 K 因子
        los = np.ones((n_samples, n_rx, n_tx), dtype=complex) / np.sqrt(n_rx * n_tx)
        nlos = (np.random.randn(n_samples, n_rx, n_tx) +
                1j * np.random.randn(n_samples, n_rx, n_tx)) / np.sqrt(2)
        H = np.sqrt(K / (K + 1)) * los + np.sqrt(1 / (K + 1)) * nlos
    elif channel_type == 'los':
        H = np.ones((n_samples, n_rx, n_tx), dtype=complex) / np.sqrt(n_rx * n_tx)
    else:
        raise ValueError(f"未知信道类型: {channel_type}")

    if n_samples == 1:
        return H[0]
    return H


def correlated_mimo_channel(n_rx, n_tx, R_rx=None, R_tx=None, n_samples=1):
    """
    生成空间相关 MIMO 信道 (Kronecker 模型)

    H_corr = R_rx^(1/2) * H_iid * R_tx^(1/2)

    Args:
        n_rx: 接收天线数
        n_tx: 发射天线数
        R_rx: 接收端相关矩阵 (n_rx x n_rx)，None 则无相关
        R_tx: 发射端相关矩阵 (n_tx x n_tx)，None 则无相关
        n_samples: 信道实现数

    Returns:
        H: 相关信道矩阵

    Examples:
        >>> R_tx = exponential_correlation(4, 0.7)
        >>> H = correlated_mimo_channel(4, 4, R_tx=R_tx)
    """
    H_iid = mimo_channel(n_rx, n_tx, n_samples, 'rayleigh')
    if n_samples == 1:
        H_iid = H_iid[np.newaxis, :, :]

    if R_rx is not None:
        R_rx_sqrt = _matrix_sqrt(R_rx)
    else:
        R_rx_sqrt = np.eye(n_rx)

    if R_tx is not None:
        R_tx_sqrt = _matrix_sqrt(R_tx)
    else:
        R_tx_sqrt = np.eye(n_tx)

    H_corr = np.zeros_like(H_iid)
    for i in range(n_samples):
        H_corr[i] = R_rx_sqrt @ H_iid[i] @ R_tx_sqrt

    if n_samples == 1:
        return H_corr[0]
    return H_corr


def exponential_correlation(n, rho):
    """
    指数相关矩阵

    R[i,j] = rho^|i-j|

    Args:
        n: 矩阵维度
        rho: 相关系数 (0~1)

    Returns:
        相关矩阵 (n x n)
    """
    R = np.zeros((n, n), dtype=complex)
    for i in range(n):
        for j in range(n):
            R[i, j] = rho ** abs(i - j)
    return R


def steering_vector(n_antennas, angle, d_lambda=0.5):
    """
    均匀线阵 (ULA) 导向矢量

    Args:
        n_antennas: 天线数
        angle: 到达角/发射角 (弧度)
        d_lambda: 天线间距（波长的倍数）

    Returns:
        导向矢量 (n_antennas,)
    """
    n = np.arange(n_antennas)
    return np.exp(1j * 2 * np.pi * d_lambda * n * np.sin(angle)) / np.sqrt(n_antennas)


# ============================================================
#  空间复用 - 检测算法
# ============================================================

def mimo_zf_detect(y, H):
    """
    MIMO 迫零 (ZF) 检测

    x_hat = (H^H H)^{-1} H^H y

    Args:
        y: 接收信号 (n_rx,) 或 (n_rx x n_symbols)
        H: 信道矩阵 (n_rx x n_tx)

    Returns:
        检测后的符号
    """
    y = np.asarray(y, dtype=complex)
    H = np.asarray(H, dtype=complex)

    W = np.linalg.pinv(H)  # (H^H H)^{-1} H^H
    if y.ndim == 1:
        return W @ y
    return W @ y


def mimo_mmse_detect(y, H, noise_var=0.01):
    """
    MIMO MMSE 检测

    x_hat = (H^H H + sigma^2 I)^{-1} H^H y

    Args:
        y: 接收信号
        H: 信道矩阵
        noise_var: 噪声方差

    Returns:
        检测后的符号
    """
    y = np.asarray(y, dtype=complex)
    H = np.asarray(H, dtype=complex)
    n_tx = H.shape[1]

    HH = H.conj().T @ H
    W = np.linalg.solve(HH + noise_var * np.eye(n_tx), H.conj().T)

    if y.ndim == 1:
        return W @ y
    return W @ y


def mimo_ml_detect(y, H, constellation):
    """
    MIMO 最大似然 (ML) 检测

    穷举搜索所有可能的发射向量。
    注意：复杂度为 O(M^n_tx)，仅适合小规模系统。

    Args:
        y: 接收信号 (n_rx,)
        H: 信道矩阵 (n_rx x n_tx)
        constellation: 星座点数组

    Returns:
        ML 检测结果 (n_tx,)
    """
    y = np.asarray(y, dtype=complex)
    H = np.asarray(H, dtype=complex)
    constellation = np.asarray(constellation, dtype=complex)

    n_tx = H.shape[1]
    M = len(constellation)

    # 生成所有可能的发射向量
    best_x = None
    best_dist = np.inf

    # 递归生成组合
    def _search(idx, x_candidate):
        nonlocal best_x, best_dist
        if idx == n_tx:
            diff = y - H @ x_candidate
            dist = np.real(np.sum(np.abs(diff) ** 2))
            if dist < best_dist:
                best_dist = dist
                best_x = x_candidate.copy()
            return
        for s in constellation:
            x_candidate[idx] = s
            _search(idx + 1, x_candidate)

    x_cand = np.zeros(n_tx, dtype=complex)
    _search(0, x_cand)

    return best_x


def mimo_vblast_detect(y, H, constellation=None, method='zf'):
    """
    V-BLAST 逐层检测（有序 SIC）

    Args:
        y: 接收信号 (n_rx,)
        H: 信道矩阵 (n_rx x n_tx)
        constellation: 星座点（用于硬判决，None 则不量化）
        method: 'zf' 或 'mmse'

    Returns:
        检测后的符号 (n_tx,)
    """
    y = np.asarray(y, dtype=complex)
    H = np.asarray(H, dtype=complex)
    n_rx, n_tx = H.shape

    x_hat = np.zeros(n_tx, dtype=complex)
    detected = np.zeros(n_tx, dtype=bool)
    y_residual = y.copy()
    H_residual = H.copy()

    for layer in range(n_tx):
        # 计算检测矩阵
        if method == 'zf':
            W = np.linalg.pinv(H_residual)
        else:
            noise_var = 0.01
            HH = H_residual.conj().T @ H_residual
            W = np.linalg.solve(
                HH + noise_var * np.eye(H_residual.shape[1]),
                H_residual.conj().T
            )

        # 选择后处理 SNR 最高的层
        norms = np.sum(np.abs(W) ** 2, axis=1)
        remaining = np.where(~detected[:H_residual.shape[1]])[0]

        if len(remaining) == 0:
            break

        # 在剩余层中选最小范数（最高 SNR）
        best_local = remaining[np.argmin(norms[remaining])]

        # 检测
        x_est = W[best_local] @ y_residual

        # 硬判决
        if constellation is not None:
            dists = np.abs(x_est - constellation)
            x_est = constellation[np.argmin(dists)]

        # 记录
        # 映射回原始索引
        orig_cols = np.where(~detected)[0]
        orig_idx = orig_cols[best_local]
        x_hat[orig_idx] = x_est
        detected[orig_idx] = True

        # SIC: 消除已检测层
        y_residual = y_residual - H[:, orig_idx] * x_est

        # 更新 H（移除已检测列）
        H_residual = H[:, ~detected]

    return x_hat


# ============================================================
#  空间分集 - STBC
# ============================================================

def alamouti_encode(symbols):
    """
    Alamouti 空时块码编码 (2x1 或 2x2 STBC)

    Args:
        symbols: 输入符号（长度为偶数）

    Returns:
        encoded: (2 x n_time) 编码矩阵，行=天线，列=时间

    Examples:
        >>> enc = alamouti_encode([s0, s1, s2, s3])
        >>> # 天线0: [s0, -s1*, s2, -s3*, ...]
        >>> # 天线1: [s1,  s0*, s3,  s2*, ...]
    """
    symbols = np.asarray(symbols, dtype=complex)
    n = len(symbols) // 2 * 2
    symbols = symbols[:n]

    n_pairs = n // 2
    encoded = np.zeros((2, n), dtype=complex)

    for i in range(n_pairs):
        s0 = symbols[2 * i]
        s1 = symbols[2 * i + 1]
        t = 2 * i

        # 时刻 t:   天线0=s0, 天线1=s1
        # 时刻 t+1: 天线0=-s1*, 天线1=s0*
        encoded[0, t] = s0
        encoded[0, t + 1] = -np.conj(s1)
        encoded[1, t] = s1
        encoded[1, t + 1] = np.conj(s0)

    return encoded


def alamouti_decode(received, h):
    """
    Alamouti 解码

    Args:
        received: 接收信号 (n_time,) 或 (n_rx x n_time)
        h: 信道系数
            - 2x1 MISO: (2,) 两个发射天线到接收天线的信道
            - 2xN_rx: (n_rx x 2) 信道矩阵

    Returns:
        解码后的符号
    """
    received = np.asarray(received, dtype=complex)
    h = np.asarray(h, dtype=complex)

    if received.ndim == 1:
        received = received.reshape(1, -1)

    if h.ndim == 1:
        h = h.reshape(1, -1)

    n_rx, n_time = received.shape
    n_pairs = n_time // 2
    decoded = np.zeros(n_pairs * 2, dtype=complex)

    for i in range(n_pairs):
        t = 2 * i
        r0 = received[:, t]      # 时刻 t
        r1 = received[:, t + 1]  # 时刻 t+1

        # 合并
        s0_hat = np.zeros(1, dtype=complex)
        s1_hat = np.zeros(1, dtype=complex)

        for rx in range(n_rx):
            h0 = h[rx, 0]
            h1 = h[rx, 1]
            s0_hat += np.conj(h0) * r0[rx] + h1 * np.conj(r1[rx])
            s1_hat += np.conj(h1) * r0[rx] - h0 * np.conj(r1[rx])

        # 归一化
        norm = np.sum(np.abs(h) ** 2)
        decoded[2 * i] = s0_hat[0] / norm
        decoded[2 * i + 1] = s1_hat[0] / norm

    return decoded


# ============================================================
#  分集合并
# ============================================================

def mrc_combine(signals, channel_coeffs):
    """
    最大比合并 (MRC)

    Args:
        signals: 各天线接收信号 (n_rx x n_samples)
        channel_coeffs: 信道系数 (n_rx,) 或 (n_rx x n_samples)

    Returns:
        合并后的信号
    """
    signals = np.asarray(signals, dtype=complex)
    h = np.asarray(channel_coeffs, dtype=complex)

    if h.ndim == 1:
        h = h[:, np.newaxis]

    weights = np.conj(h) / (np.sum(np.abs(h) ** 2, axis=0, keepdims=True) + 1e-10)
    return np.sum(weights * signals, axis=0)


def egc_combine(signals, channel_coeffs):
    """
    等增益合并 (EGC)

    Args:
        signals: 各天线接收信号 (n_rx x n_samples)
        channel_coeffs: 信道系数

    Returns:
        合并后的信号
    """
    signals = np.asarray(signals, dtype=complex)
    h = np.asarray(channel_coeffs, dtype=complex)

    if h.ndim == 1:
        h = h[:, np.newaxis]

    # 仅补偿相位
    weights = np.exp(-1j * np.angle(h))
    n_rx = signals.shape[0]
    return np.sum(weights * signals, axis=0) / n_rx


def sc_combine(signals, channel_coeffs):
    """
    选择合并 (SC)

    选择 SNR 最高的天线。

    Args:
        signals: 各天线接收信号 (n_rx x n_samples)
        channel_coeffs: 信道系数

    Returns:
        合并后的信号
    """
    signals = np.asarray(signals, dtype=complex)
    h = np.asarray(channel_coeffs, dtype=complex)

    if h.ndim == 1:
        best = np.argmax(np.abs(h))
        return signals[best] / (h[best] + 1e-10)
    else:
        # 逐样本选择
        best = np.argmax(np.abs(h), axis=0)
        n_samples = signals.shape[1]
        result = np.zeros(n_samples, dtype=complex)
        for t in range(n_samples):
            result[t] = signals[best[t], t] / (h[best[t], t] + 1e-10)
        return result


# ============================================================
#  波束成形
# ============================================================

def mrt_beamform(H, x):
    """
    最大比发射 (MRT) 波束成形

    Args:
        H: 信道矩阵 (n_rx x n_tx)
        x: 发射符号 (n_rx,) 每个用户一个符号

    Returns:
        波束成形后的发射信号 (n_tx,)
    """
    H = np.asarray(H, dtype=complex)
    x = np.asarray(x, dtype=complex)

    # W = H^H / ||H||
    W = H.conj().T
    # 归一化
    norm = np.sqrt(np.sum(np.abs(W) ** 2))
    if norm > 1e-10:
        W = W / norm

    return W @ x


def zf_beamform(H, x):
    """
    迫零 (ZF) 波束成形

    Args:
        H: 信道矩阵 (n_users x n_tx)，n_tx >= n_users
        x: 发射符号 (n_users,)

    Returns:
        波束成形后的发射信号 (n_tx,)
    """
    H = np.asarray(H, dtype=complex)
    x = np.asarray(x, dtype=complex)

    # W = H^H (H H^H)^{-1}
    W = H.conj().T @ np.linalg.inv(H @ H.conj().T + 1e-10 * np.eye(H.shape[0]))

    # 归一化
    norm = np.sqrt(np.sum(np.abs(W) ** 2))
    if norm > 1e-10:
        W = W / norm

    return W @ x


def mmse_beamform(H, x, noise_var=0.01):
    """
    MMSE 波束成形（正则化 ZF）

    Args:
        H: 信道矩阵 (n_users x n_tx)
        x: 发射符号
        noise_var: 噪声方差

    Returns:
        波束成形后的发射信号
    """
    H = np.asarray(H, dtype=complex)
    x = np.asarray(x, dtype=complex)
    n_users = H.shape[0]

    W = H.conj().T @ np.linalg.inv(
        H @ H.conj().T + noise_var * np.eye(n_users)
    )

    norm = np.sqrt(np.sum(np.abs(W) ** 2))
    if norm > 1e-10:
        W = W / norm

    return W @ x


# ============================================================
#  MIMO 容量分析
# ============================================================

def mimo_capacity(H, snr_db=10, mode='waterfill'):
    """
    MIMO 信道容量

    Args:
        H: 信道矩阵 (n_rx x n_tx)
        snr_db: 信噪比 (dB)
        mode: 'waterfill' 注水功率分配, 'equal' 等功率

    Returns:
        dict:
            - capacity: 信道容量 (bits/s/Hz)
            - eigenvalues: 信道特征值
            - power_alloc: 功率分配

    Examples:
        >>> H = mimo_channel(4, 4)
        >>> result = mimo_capacity(H, snr_db=20)
    """
    H = np.asarray(H, dtype=complex)
    n_rx, n_tx = H.shape
    snr = 10 ** (snr_db / 10)

    # SVD
    U, s, Vh = np.linalg.svd(H)
    eigenvalues = s ** 2
    n_streams = len(eigenvalues)

    if mode == 'waterfill':
        # 注水算法
        power = _waterfilling(eigenvalues, snr / n_tx, n_tx)
    else:
        power = np.ones(n_streams) * snr / n_tx

    # 容量
    capacity = 0.0
    for i in range(n_streams):
        if power[i] > 0 and eigenvalues[i] > 1e-15:
            capacity += np.log2(1 + power[i] * eigenvalues[i])

    return {
        'capacity': capacity,
        'eigenvalues': eigenvalues,
        'power_alloc': power,
    }


def mimo_ergodic_capacity(n_rx, n_tx, snr_db=10, n_realizations=1000):
    """
    MIMO 遍历容量（蒙特卡洛）

    Args:
        n_rx: 接收天线数
        n_tx: 发射天线数
        snr_db: 信噪比 (dB)
        n_realizations: 蒙特卡洛实现数

    Returns:
        平均容量 (bits/s/Hz)
    """
    total_cap = 0.0
    for _ in range(n_realizations):
        H = mimo_channel(n_rx, n_tx)
        result = mimo_capacity(H, snr_db, mode='equal')
        total_cap += result['capacity']
    return total_cap / n_realizations


def mimo_diversity_order(n_rx, n_tx, coding='none'):
    """
    计算 MIMO 分集阶数

    Args:
        n_rx: 接收天线数
        n_tx: 发射天线数
        coding: 'none', 'alamouti', 'full_rate_stbc'

    Returns:
        分集阶数
    """
    if coding == 'none':
        return min(n_rx, n_tx)
    elif coding == 'alamouti':
        return n_rx * 2  # 2Tx Alamouti
    elif coding == 'full_rate_stbc':
        return n_rx * n_tx
    else:
        return min(n_rx, n_tx)


def mimo_multiplexing_gain(n_rx, n_tx):
    """空间复用增益"""
    return min(n_rx, n_tx)


# ============================================================
#  大规模 MIMO 基础
# ============================================================

def massive_mimo_zf(H, y, noise_var=0.01):
    """
    大规模 MIMO ZF 检测

    当 n_rx >> n_tx 时，ZF 接近最优。

    Args:
        H: 信道矩阵 (n_rx x n_users)
        y: 接收信号 (n_rx,)
        noise_var: 噪声方差

    Returns:
        检测后的用户符号
    """
    H = np.asarray(H, dtype=complex)
    y = np.asarray(y, dtype=complex)

    # 大规模 MIMO 下 H^H H / n_rx -> I（信道硬化）
    W = np.linalg.pinv(H)
    return W @ y


def massive_mimo_mf(H, y):
    """
    大规模 MIMO 匹配滤波检测

    最简单的检测器，大规模天线下性能接近 ZF。

    Args:
        H: 信道矩阵 (n_rx x n_users)
        y: 接收信号

    Returns:
        检测后的用户符号
    """
    H = np.asarray(H, dtype=complex)
    y = np.asarray(y, dtype=complex)

    n_rx = H.shape[0]
    return H.conj().T @ y / n_rx


def channel_hardening_metric(H):
    """
    信道硬化度量

    衡量 ||H||^2 / E[||H||^2] 的方差，越小表示硬化越好。

    Args:
        H: 信道矩阵 (n_samples x n_rx x n_tx) 或 (n_rx x n_tx)

    Returns:
        硬化度量（方差）
    """
    H = np.asarray(H, dtype=complex)
    if H.ndim == 2:
        return 0.0  # 单个实现无法计算

    norms_sq = np.sum(np.abs(H) ** 2, axis=(1, 2))
    mean_norm = np.mean(norms_sq)
    return np.var(norms_sq / mean_norm)


# ============================================================
#  内部工具
# ============================================================

def _matrix_sqrt(A):
    """矩阵平方根（基于特征分解）"""
    eigenvalues, eigenvectors = np.linalg.eigh(A)
    eigenvalues = np.maximum(eigenvalues, 0)
    return eigenvectors @ np.diag(np.sqrt(eigenvalues)) @ eigenvectors.conj().T


def _waterfilling(eigenvalues, total_power, n_tx):
    """注水功率分配算法"""
    n = len(eigenvalues)
    lambdas = eigenvalues.copy()

    # 排序
    idx = np.argsort(lambdas)[::-1]
    lambdas_sorted = lambdas[idx]

    # 注水
    power = np.zeros(n)
    for n_active in range(n, 0, -1):
        water_level = (total_power + np.sum(1.0 / (lambdas_sorted[:n_active] + 1e-15))) / n_active
        p = water_level - 1.0 / (lambdas_sorted[:n_active] + 1e-15)
        if np.all(p >= 0):
            power_sorted = np.zeros(n)
            power_sorted[:n_active] = p
            # 恢复原始顺序
            power[idx] = power_sorted
            return power

    # 全部功率给最强特征值
    power[idx[0]] = total_power
    return power


__all__ = [
    # 信道生成
    'mimo_channel', 'correlated_mimo_channel',
    'exponential_correlation', 'steering_vector',
    # 空间复用检测
    'mimo_zf_detect', 'mimo_mmse_detect',
    'mimo_ml_detect', 'mimo_vblast_detect',
    # STBC
    'alamouti_encode', 'alamouti_decode',
    # 分集合并
    'mrc_combine', 'egc_combine', 'sc_combine',
    # 波束成形
    'mrt_beamform', 'zf_beamform', 'mmse_beamform',
    # 容量分析
    'mimo_capacity', 'mimo_ergodic_capacity',
    'mimo_diversity_order', 'mimo_multiplexing_gain',
    # 大规模 MIMO
    'massive_mimo_zf', 'massive_mimo_mf',
    'channel_hardening_metric',
]
