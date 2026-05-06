"""
HaLa 信号处理 - 窗函数模块

提供全面的窗函数实现：
- 经典窗: Hann, Hamming, Blackman, Bartlett, Rectangular
- 高性能窗: Kaiser, Chebyshev, Gaussian, Flat-top
- 特殊窗: DPSS (Slepian), Tukey, Planck-taper, Lanczos
- 窗函数分析工具

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional


# ============================================================
#  经典窗函数
# ============================================================

def rectangular(N: int, sym: bool = True) -> np.ndarray:
    """矩形窗（Boxcar）"""
    return np.ones(N)


def hann(N: int, sym: bool = True) -> np.ndarray:
    """Hann 窗（升余弦窗）"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    return 0.5 * (1 - np.cos(2 * np.pi * n / M))


def hamming(N: int, sym: bool = True) -> np.ndarray:
    """Hamming 窗"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    return 0.54 - 0.46 * np.cos(2 * np.pi * n / M)


def blackman(N: int, sym: bool = True) -> np.ndarray:
    """Blackman 窗"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    return (0.42 - 0.5 * np.cos(2 * np.pi * n / M) +
            0.08 * np.cos(4 * np.pi * n / M))


def bartlett(N: int, sym: bool = True) -> np.ndarray:
    """Bartlett 窗（三角窗）"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    return 1 - np.abs(2 * n / M - 1)


def triangular(N: int) -> np.ndarray:
    """三角窗（与 Bartlett 略有不同，端点非零）"""
    if N == 1:
        return np.ones(1)
    if N % 2 == 0:
        n = np.arange(1, N + 1)
        return 1 - np.abs((2 * n - N - 1) / (N + 1))
    else:
        n = np.arange(1, N + 1)
        return 1 - np.abs((2 * n - N - 1) / N)


# ============================================================
#  高性能窗函数
# ============================================================

def blackman_harris(N: int, sym: bool = True) -> np.ndarray:
    """Blackman-Harris 窗（4 项）"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    a0, a1, a2, a3 = 0.35875, 0.48829, 0.14128, 0.01168
    return (a0 - a1 * np.cos(2 * np.pi * n / M) +
            a2 * np.cos(4 * np.pi * n / M) -
            a3 * np.cos(6 * np.pi * n / M))


def blackman_nuttall(N: int, sym: bool = True) -> np.ndarray:
    """Blackman-Nuttall 窗"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    a0, a1, a2, a3 = 0.3635819, 0.4891775, 0.1365995, 0.0106411
    return (a0 - a1 * np.cos(2 * np.pi * n / M) +
            a2 * np.cos(4 * np.pi * n / M) -
            a3 * np.cos(6 * np.pi * n / M))


def nuttall(N: int, sym: bool = True) -> np.ndarray:
    """Nuttall 窗（最小 4 项 Blackman-Harris）"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    a0, a1, a2, a3 = 0.355768, 0.487396, 0.144232, 0.012604
    return (a0 - a1 * np.cos(2 * np.pi * n / M) +
            a2 * np.cos(4 * np.pi * n / M) -
            a3 * np.cos(6 * np.pi * n / M))


def flat_top(N: int, sym: bool = True) -> np.ndarray:
    """平顶窗（Flat-top），适合幅度精确测量"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    a0 = 0.21557895
    a1 = 0.41663158
    a2 = 0.277263158
    a3 = 0.083578947
    a4 = 0.006947368
    return (a0 - a1 * np.cos(2 * np.pi * n / M) +
            a2 * np.cos(4 * np.pi * n / M) -
            a3 * np.cos(6 * np.pi * n / M) +
            a4 * np.cos(8 * np.pi * n / M))


def kaiser(N: int, beta: float = 14.0, sym: bool = True) -> np.ndarray:
    """
    Kaiser 窗

    Args:
        N: 窗长度
        beta: 形状参数（越大旁瓣越低）
            - beta=0: 矩形窗
            - beta=5.653: Hamming 近似
            - beta=6.0: Hann 近似
            - beta=8.6: Blackman 近似
            - beta=14: 高旁瓣抑制
        sym: 是否对称

    Returns:
        窗函数数组
    """
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    alpha = M / 2.0
    return _bessel_i0(beta * np.sqrt(1 - ((n - alpha) / alpha) ** 2)) / _bessel_i0(beta)


def gaussian(N: int, std: float = 7.0, sym: bool = True) -> np.ndarray:
    """
    高斯窗

    Args:
        N: 窗长度
        std: 标准差（样本数）
        sym: 是否对称
    """
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N) - M / 2.0
    return np.exp(-0.5 * (n / std) ** 2)


def chebyshev(N: int, attenuation: float = 100.0) -> np.ndarray:
    """
    Dolph-Chebyshev 窗

    等纹波旁瓣，给定旁瓣衰减量。

    Args:
        N: 窗长度
        attenuation: 旁瓣衰减 (dB)

    Returns:
        窗函数数组
    """
    if N == 1:
        return np.ones(1)

    # 切比雪夫参数
    r = 10 ** (attenuation / 20.0)
    M = N - 1

    # 使用 DFT 方法计算
    x0 = np.cosh(np.arccosh(r) / M)

    w = np.zeros(N)
    for n in range(N):
        s = 0.0
        for k in range(1, M + 1):
            angle = np.pi * k / N
            # 切比雪夫多项式
            arg = x0 * np.cos(angle)
            if abs(arg) <= 1:
                T = np.cos(M * np.arccos(arg))
            else:
                T = np.cosh(M * np.arccosh(abs(arg)))
                if arg < 0 and M % 2 == 1:
                    T = -T
            s += T * np.cos(2 * np.pi * n * k / N)
        w[n] = (r + 2 * s) / N

    # 归一化
    w = w / np.max(w)
    return w


# ============================================================
#  特殊窗函数
# ============================================================

def tukey(N: int, alpha: float = 0.5, sym: bool = True) -> np.ndarray:
    """
    Tukey 窗（锥形余弦窗）

    Args:
        N: 窗长度
        alpha: 锥形比例 (0=矩形, 1=Hann)
        sym: 是否对称
    """
    if N == 1:
        return np.ones(1)
    if alpha <= 0:
        return np.ones(N)
    if alpha >= 1:
        return hann(N, sym)

    M = N - 1 if sym else N
    n = np.arange(N)
    w = np.ones(N)

    width = int(alpha * M / 2)
    for i in range(N):
        if i < width:
            w[i] = 0.5 * (1 + np.cos(np.pi * (2 * i / (alpha * M) - 1)))
        elif i > M - width:
            w[i] = 0.5 * (1 + np.cos(np.pi * (2 * i / (alpha * M) - 2 / alpha + 1)))

    return w


def planck_taper(N: int, epsilon: float = 0.1) -> np.ndarray:
    """
    Planck-taper 窗

    具有精确紧支撑和无限可微性。

    Args:
        N: 窗长度
        epsilon: 锥形比例 (0 < epsilon < 0.5)
    """
    if N == 1:
        return np.ones(1)

    w = np.ones(N)
    t = np.linspace(0, 1, N)

    for i in range(N):
        if 0 < t[i] < epsilon:
            z = epsilon * (1.0 / t[i] + 1.0 / (t[i] - epsilon))
            w[i] = 1.0 / (np.exp(z) + 1)
        elif 1 - epsilon < t[i] < 1:
            z = epsilon * (1.0 / (1 - t[i]) + 1.0 / (1 - t[i] - epsilon))
            w[i] = 1.0 / (np.exp(z) + 1)
        elif t[i] <= 0 or t[i] >= 1:
            w[i] = 0.0

    return w


def lanczos(N: int, sym: bool = True) -> np.ndarray:
    """Lanczos 窗（sinc 窗）"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    return np.sinc(2 * n / M - 1)


def bohman(N: int, sym: bool = True) -> np.ndarray:
    """Bohman 窗"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    x = np.abs(2 * n / M - 1)
    w = (1 - x) * np.cos(np.pi * x) + np.sin(np.pi * x) / np.pi
    w[0] = 0
    w[-1] = 0
    return w


def cosine(N: int, sym: bool = True) -> np.ndarray:
    """余弦窗（sine 窗）"""
    if N == 1:
        return np.ones(1)
    M = N - 1 if sym else N
    n = np.arange(N)
    return np.sin(np.pi * n / M)


def exponential(N: int, tau: float = None, sym: bool = True) -> np.ndarray:
    """
    指数窗

    Args:
        N: 窗长度
        tau: 衰减时间常数（默认 N/(2*ln(2))）
    """
    if N == 1:
        return np.ones(1)
    if tau is None:
        tau = N / (2 * np.log(2))
    center = (N - 1) / 2.0
    n = np.arange(N)
    return np.exp(-np.abs(n - center) / tau)


# ============================================================
#  DPSS (Slepian) 窗
# ============================================================

def dpss(N: int, NW: float = 4.0, k: int = 1) -> np.ndarray:
    """
    离散椭球序列 (DPSS / Slepian 窗)

    能量最集中在主瓣内的窗函数，用于多窗谱估计。

    简化实现：使用三对角矩阵特征值分解。

    Args:
        N: 窗长度
        NW: 时间-带宽积
        k: 返回前 k 个序列

    Returns:
        DPSS 序列 (k x N) 或 (N,) 当 k=1
    """
    W = NW / N

    # 构建三对角矩阵
    diag_main = np.zeros(N)
    diag_off = np.zeros(N - 1)

    for i in range(N):
        diag_main[i] = ((N - 1 - 2 * i) / 2.0) ** 2 * np.cos(2 * np.pi * W)

    for i in range(N - 1):
        diag_off[i] = (i + 1) * (N - 1 - i) / 2.0

    # 构建完整矩阵并求特征值
    T = np.diag(diag_main) + np.diag(diag_off, 1) + np.diag(diag_off, -1)
    eigenvalues, eigenvectors = np.linalg.eigh(T)

    # 按特征值降序排列
    idx = np.argsort(eigenvalues)[::-1]
    vectors = eigenvectors[:, idx[:k]].T

    # 归一化
    for i in range(k):
        vectors[i] /= np.sqrt(np.sum(vectors[i] ** 2))
        # 确保第一个元素为正
        if vectors[i][0] < 0:
            vectors[i] = -vectors[i]

    if k == 1:
        return vectors[0]
    return vectors


# ============================================================
#  窗函数工具
# ============================================================

def get_window(name: str, N: int, **kwargs) -> np.ndarray:
    """
    按名称获取窗函数

    Args:
        name: 窗函数名称
        N: 窗长度
        **kwargs: 窗函数参数

    Returns:
        窗函数数组

    Examples:
        >>> w = get_window('hann', 256)
        >>> w = get_window('kaiser', 256, beta=10)
    """
    name = name.lower().replace('-', '_').replace(' ', '_')

    window_map = {
        'rectangular': rectangular,
        'rect': rectangular,
        'boxcar': rectangular,
        'hann': hann,
        'hanning': hann,
        'hamming': hamming,
        'blackman': blackman,
        'bartlett': bartlett,
        'triangular': triangular,
        'blackman_harris': blackman_harris,
        'blackman_nuttall': blackman_nuttall,
        'nuttall': nuttall,
        'flat_top': flat_top,
        'flattop': flat_top,
        'kaiser': kaiser,
        'gaussian': gaussian,
        'chebyshev': chebyshev,
        'chebwin': chebyshev,
        'tukey': tukey,
        'planck_taper': planck_taper,
        'planck': planck_taper,
        'lanczos': lanczos,
        'bohman': bohman,
        'cosine': cosine,
        'sine': cosine,
        'exponential': exponential,
        'dpss': dpss,
        'slepian': dpss,
    }

    if name not in window_map:
        raise ValueError(
            f"未知窗函数: {name}，支持: {list(window_map.keys())}"
        )

    return window_map[name](N, **kwargs)


def window_bandwidth(w: np.ndarray) -> dict:
    """
    分析窗函数的频域特性

    Args:
        w: 窗函数数组

    Returns:
        dict:
            - mainlobe_width: 主瓣宽度（归一化频率）
            - sidelobe_level: 最高旁瓣电平 (dB)
            - coherent_gain: 相干增益
            - noise_bandwidth: 等效噪声带宽（bins）
            - scalloping_loss: 扇贝损耗 (dB)
    """
    N = len(w)
    n_fft = max(N * 16, 4096)

    W = np.abs(np.fft.rfft(w, n_fft))
    W_db = 20 * np.log10(W / W[0] + 1e-15)

    # 主瓣宽度（-3dB）
    mainlobe_3db = 0
    for i in range(len(W_db)):
        if W_db[i] < -3:
            mainlobe_3db = i
            break
    mainlobe_width = 2 * mainlobe_3db / n_fft

    # 找到第一个零点后的最高旁瓣
    first_null = 0
    for i in range(1, len(W_db)):
        if W_db[i] > W_db[i - 1]:
            first_null = i - 1
            break

    sidelobe_level = -100.0
    if first_null > 0 and first_null < len(W_db):
        sidelobe_level = float(np.max(W_db[first_null:]))

    # 相干增益
    coherent_gain = np.sum(w) / N

    # 等效噪声带宽
    noise_bw = N * np.sum(w ** 2) / (np.sum(w) ** 2)

    # 扇贝损耗
    half_bin = np.exp(-1j * np.pi * np.arange(N) / N)
    W_half = np.abs(np.sum(w * half_bin))
    W_zero = np.abs(np.sum(w))
    scalloping_loss = -20 * np.log10(W_half / W_zero + 1e-15)

    return {
        'mainlobe_width': mainlobe_width,
        'sidelobe_level': sidelobe_level,
        'coherent_gain': coherent_gain,
        'noise_bandwidth': noise_bw,
        'scalloping_loss': scalloping_loss,
    }


def kaiser_beta_from_atten(attenuation: float) -> float:
    """
    根据所需旁瓣衰减计算 Kaiser 窗 beta 参数

    Args:
        attenuation: 所需旁瓣衰减 (dB, 正值)

    Returns:
        beta 参数
    """
    if attenuation > 50:
        return 0.1102 * (attenuation - 8.7)
    elif attenuation >= 21:
        return (0.5842 * (attenuation - 21) ** 0.4 +
                0.07886 * (attenuation - 21))
    else:
        return 0.0


def kaiser_order(transition_width: float, attenuation: float) -> int:
    """
    估算 Kaiser 窗 FIR 滤波器所需阶数

    Args:
        transition_width: 过渡带宽度（归一化频率，0~1）
        attenuation: 阻带衰减 (dB)

    Returns:
        滤波器阶数
    """
    if attenuation > 21:
        N = int(np.ceil((attenuation - 7.95) / (2.285 * np.pi * transition_width)))
    else:
        N = int(np.ceil(5.79 / (np.pi * transition_width)))
    return max(N, 1)


# ============================================================
#  内部工具
# ============================================================

def _bessel_i0(x):
    """修正贝塞尔函数 I0 的近似计算"""
    x = np.asarray(x, dtype=float)
    result = np.ones_like(x)
    term = np.ones_like(x)
    for k in range(1, 30):
        term = term * (x / (2 * k)) ** 2
        result = result + term
        if np.all(term < 1e-15 * result):
            break
    return result


__all__ = [
    # 经典窗
    'rectangular', 'hann', 'hamming', 'blackman', 'bartlett', 'triangular',
    # 高性能窗
    'blackman_harris', 'blackman_nuttall', 'nuttall', 'flat_top',
    'kaiser', 'gaussian', 'chebyshev',
    # 特殊窗
    'tukey', 'planck_taper', 'lanczos', 'bohman', 'cosine', 'exponential',
    'dpss',
    # 工具
    'get_window', 'window_bandwidth',
    'kaiser_beta_from_atten', 'kaiser_order',
]
