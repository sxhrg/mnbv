"""
HaLa 频谱分析核心库

完全对标 MATLAB Signal Processing Toolbox 及 Mathematica 信号处理功能。

功率谱估计：
- 周期图法
- Welch 方法（平均周期图）
- Multitaper 方法（多窗口）
- Blackman-Tukey 方法
- 自回归模型（Yule-Walker, Burg, Covariance）
- MUSIC 和 ESPRIT（子空间方法）

互谱分析：
- 互功率谱密度
- 相干函数
- 传递函数估计
- 相位谱

时频分析：
- 短时傅里叶变换 (STFT)
- 逆 STFT
- 频谱图
- 瞬时频率

参考：
- Kay (1988): "Modern Spectral Estimation"
- Marple (1987): "Digital Spectral Analysis"
- Oppenheim & Schafer: "Discrete-Time Signal Processing"
- Percival & Walden (1993): "Spectral Analysis for Physical Applications"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, NamedTuple
from enum import Enum
import math


# ==================== 结果类型定义 ====================

class SpectralResult(NamedTuple):
    """频谱分析结果"""
    f: np.ndarray          # 频率数组
    Pxx: np.ndarray        # 功率谱密度
    confidence: Optional[Tuple[np.ndarray, np.ndarray]] = None  # 置信区间


class CrossSpectralResult(NamedTuple):
    """互谱分析结果"""
    f: np.ndarray          # 频率数组
    Pxy: np.ndarray        # 互功率谱密度
    Cxy: np.ndarray        # 相干函数
    phase: np.ndarray      # 相位差


class STFTResult(NamedTuple):
    """短时傅里叶变换结果"""
    f: np.ndarray          # 频率数组
    t: np.ndarray          # 时间数组
    Zxx: np.ndarray        # STFT 矩阵（复数）


class SpectrogramResult(NamedTuple):
    """频谱图结果"""
    f: np.ndarray          # 频率数组
    t: np.ndarray          # 时间数组
    Sxx: np.ndarray        # 功率谱密度矩阵


# ==================== 辅助：卡方分布分位数 ====================

def _chi2_ppf(p: float, dof: int) -> float:
    """
    卡方分布的分位数函数（percent point function）

    使用 Wilson-Hilferty 近似：
    χ²_p(ν) ≈ ν * (1 - 2/(9ν) + z_p * sqrt(2/(9ν)))^3

    其中 z_p 是标准正态分布的分位数。
    """
    # 标准正态分位数（Rational approximation, Abramowitz & Stegun 26.2.23）
    if p <= 0:
        return 0.0
    if p >= 1:
        return float('inf')

    # 使用对称性处理 p > 0.5
    if p < 0.5:
        t_sign = -1.0
        pp = 1.0 - p
    else:
        t_sign = 1.0
        pp = p

    # Rational approximation for |z|
    # 对 0.5 < pp < 1
    t = np.sqrt(-2.0 * np.log(1.0 - pp))
    c0, c1, c2 = 2.515517, 0.802853, 0.010328
    d1, d2, d3 = 1.432788, 0.189269, 0.001308
    z = t - (c0 + c1 * t + c2 * t ** 2) / (1 + d1 * t + d2 * t ** 2 + d3 * t ** 3)
    z = t_sign * z

    # Wilson-Hilferty 近似
    a = 2.0 / (9.0 * dof)
    result = dof * (1.0 - a + z * np.sqrt(a)) ** 3

    return max(result, 0.0)


# ==================== 第一部分：FFT 核心实现 ====================

def _fft(x: np.ndarray) -> np.ndarray:
    """
    快速傅里叶变换 (Cooley-Tukey 算法)

    递归实现的 FFT，时间复杂度 O(N log N)。
    """
    n = len(x)

    if n <= 1:
        return x.astype(complex)

    # 如果长度不是 2 的幂，使用 DFT
    if n & (n - 1) != 0:
        return _dft(x)

    # 分治
    even = _fft(x[0::2])
    odd = _fft(x[1::2])

    # 旋转因子
    factor = np.exp(-2j * np.pi * np.arange(n // 2) / n)

    return np.concatenate([
        even + factor * odd,
        even - factor * odd
    ])


def _ifft(X: np.ndarray) -> np.ndarray:
    """逆快速傅里叶变换"""
    n = len(X)
    # IFFT = conj(FFT(conj(X))) / N
    return np.conj(_fft(np.conj(X))) / n


def _dft(x: np.ndarray) -> np.ndarray:
    """离散傅里叶变换（直接计算）"""
    n = len(x)
    k = np.arange(n)
    n_idx = k.reshape((n, 1))
    W = np.exp(-2j * np.pi * k * n_idx / n)
    return np.dot(W, x)


def _idft(X: np.ndarray) -> np.ndarray:
    """逆离散傅里叶变换"""
    n = len(X)
    k = np.arange(n)
    n_idx = k.reshape((n, 1))
    W = np.exp(2j * np.pi * k * n_idx / n)
    return np.dot(W, X) / n


def fft(x: np.ndarray, n: Optional[int] = None, axis: int = -1) -> np.ndarray:
    """
    快速傅里叶变换

    Args:
        x: 输入信号
        n: FFT 长度（默认为信号长度）
        axis: 计算轴

    Returns:
        X: 频域表示
    """
    x = np.asarray(x)

    if n is None:
        n = x.shape[axis]

    # 沿指定轴应用 FFT
    x = np.moveaxis(x, axis, -1)
    original_shape = x.shape
    x = x.reshape(-1, x.shape[-1])

    result = []
    for row in x:
        # 零填充或截断
        if len(row) < n:
            row = np.concatenate([row, np.zeros(n - len(row))])
        elif len(row) > n:
            row = row[:n]
        result.append(_fft(row))

    result = np.array(result)
    result = result.reshape(original_shape[:-1] + (n,))
    result = np.moveaxis(result, -1, axis)

    return result


def ifft(X: np.ndarray, n: Optional[int] = None, axis: int = -1) -> np.ndarray:
    """
    逆快速傅里叶变换

    Args:
        X: 频域信号
        n: IFFT 长度
        axis: 计算轴

    Returns:
        x: 时域表示
    """
    X = np.asarray(X)

    if n is None:
        n = X.shape[axis]

    X = np.moveaxis(X, axis, -1)
    original_shape = X.shape
    X = X.reshape(-1, X.shape[-1])

    result = []
    for row in X:
        if len(row) < n:
            row = np.concatenate([row, np.zeros(n - len(row), dtype=complex)])
        elif len(row) > n:
            row = row[:n]
        result.append(_ifft(row))

    result = np.array(result)
    result = result.reshape(original_shape[:-1] + (n,))
    result = np.moveaxis(result, -1, axis)

    return result


def rfft(x: np.ndarray, n: Optional[int] = None, axis: int = -1) -> np.ndarray:
    """实信号的 FFT（返回单边谱）"""
    X = fft(x, n=n, axis=axis)
    n_out = X.shape[axis]
    return np.take(X, range(n_out // 2 + 1), axis=axis)


def irfft(X: np.ndarray, n: Optional[int] = None, axis: int = -1) -> np.ndarray:
    """单边谱的 IFFT（返回实信号）"""
    # 重建完整谱
    n_half = X.shape[axis]
    if n is None:
        n = 2 * (n_half - 1)

    # 构建共轭对称谱
    X_full = np.concatenate([
        X,
        np.conj(np.flip(np.take(X, range(1, n_half - 1), axis=axis), axis=axis))
    ], axis=axis)

    return np.real(ifft(X_full, n=n, axis=axis))


def fftfreq(n: int, d: float = 1.0) -> np.ndarray:
    """
    FFT 频率数组

    Args:
        n: 样本数
        d: 采样间隔

    Returns:
        f: 频率数组
    """
    if n % 2 == 0:
        f = np.concatenate([
            np.arange(n // 2),
            np.arange(-n // 2, 0)
        ])
    else:
        f = np.concatenate([
            np.arange((n - 1) // 2 + 1),
            np.arange(-(n - 1) // 2, 0)
        ])

    return f / (n * d)


def rfftfreq(n: int, d: float = 1.0) -> np.ndarray:
    """实信号 FFT 的频率数组（单边）"""
    return np.arange(n // 2 + 1) / (n * d)


def fftshift(x: np.ndarray, axes: Optional[Union[int, Tuple[int, ...]]] = None) -> np.ndarray:
    """将零频移到中心"""
    x = np.asarray(x)
    if axes is None:
        axes = tuple(range(x.ndim))
    elif isinstance(axes, int):
        axes = (axes,)

    shift = [0] * x.ndim
    for ax in axes:
        shift[ax] = x.shape[ax] // 2

    return np.roll(x, shift, axes)


def ifftshift(x: np.ndarray, axes: Optional[Union[int, Tuple[int, ...]]] = None) -> np.ndarray:
    """fftshift 的逆操作"""
    x = np.asarray(x)
    if axes is None:
        axes = tuple(range(x.ndim))
    elif isinstance(axes, int):
        axes = (axes,)

    shift = [0] * x.ndim
    for ax in axes:
        shift[ax] = -(x.shape[ax] // 2)

    return np.roll(x, shift, axes)


# ==================== 第二部分：窗函数 ====================

def _get_window(window: Union[str, np.ndarray, Tuple], n: int) -> np.ndarray:
    """获取窗函数"""
    if isinstance(window, np.ndarray):
        if len(window) != n:
            raise ValueError("窗函数长度必须与数据长度匹配")
        return window

    if isinstance(window, tuple):
        window_name = window[0].lower()
        params = window[1:]
    else:
        window_name = window.lower()
        params = ()

    m = np.arange(n)

    if window_name in ['boxcar', 'rect', 'rectangular']:
        return np.ones(n)

    elif window_name in ['hann', 'hanning']:
        return 0.5 - 0.5 * np.cos(2 * np.pi * m / (n - 1))

    elif window_name == 'hamming':
        return 0.54 - 0.46 * np.cos(2 * np.pi * m / (n - 1))

    elif window_name == 'blackman':
        a0, a1, a2 = 0.42, 0.5, 0.08
        return a0 - a1 * np.cos(2 * np.pi * m / (n - 1)) + a2 * np.cos(4 * np.pi * m / (n - 1))

    elif window_name == 'blackmanharris':
        a0, a1, a2, a3 = 0.35875, 0.48829, 0.14128, 0.01168
        return (a0 - a1 * np.cos(2 * np.pi * m / (n - 1)) +
                a2 * np.cos(4 * np.pi * m / (n - 1)) -
                a3 * np.cos(6 * np.pi * m / (n - 1)))

    elif window_name == 'kaiser':
        beta = params[0] if params else 8.6
        alpha = (n - 1) / 2
        return np.i0(beta * np.sqrt(1 - ((m - alpha) / alpha) ** 2)) / np.i0(beta)

    elif window_name == 'gaussian':
        std = params[0] if params else n / 6
        return np.exp(-0.5 * ((m - (n - 1) / 2) / std) ** 2)

    elif window_name == 'bartlett':
        return 1 - np.abs(2 * m / (n - 1) - 1)

    elif window_name == 'flattop':
        a0, a1, a2, a3, a4 = 0.21557895, 0.41663158, 0.277263158, 0.083578947, 0.006947368
        return (a0 - a1 * np.cos(2 * np.pi * m / (n - 1)) +
                a2 * np.cos(4 * np.pi * m / (n - 1)) -
                a3 * np.cos(6 * np.pi * m / (n - 1)) +
                a4 * np.cos(8 * np.pi * m / (n - 1)))

    else:
        raise ValueError(f"未知窗函数: {window_name}")


# ==================== 第三部分：周期图法 ====================

def periodogram(x: np.ndarray, fs: float = 1.0,
                window: str = 'boxcar', nfft: Optional[int] = None,
                detrend: str = 'constant', return_onesided: bool = True,
                scaling: str = 'density') -> SpectralResult:
    """
    周期图功率谱估计

    最基本的非参数谱估计方法。

    Pxx(f) = (1/N) |X(f)|²

    其中 X(f) 是信号 x 的 DFT。

    特点：
    - 简单直接
    - 方差不随样本增大而减小
    - 分辨率为 fs/N

    参考：
    - Schuster (1898)

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nfft: FFT 长度
        detrend: 去趋势方法 ('constant', 'linear', False)
        return_onesided: 是否返回单边谱
        scaling: 'density' (V²/Hz) 或 'spectrum' (V²)

    Returns:
        SpectralResult: (频率, 功率谱)

    Examples:
        >>> f, Pxx = periodogram(x, fs=1000)
    """
    x = np.asarray(x)
    n = len(x)

    if nfft is None:
        nfft = n

    # 去趋势
    if detrend == 'constant':
        x = x - np.mean(x)
    elif detrend == 'linear':
        t = np.arange(n)
        p = np.polyfit(t, x, 1)
        x = x - np.polyval(p, t)

    # 加窗
    win = _get_window(window, n)
    x_win = x * win

    # FFT
    X = fft(x_win, n=nfft)

    # 功率谱
    Pxx = np.abs(X) ** 2

    # 归一化
    if scaling == 'density':
        # V²/Hz
        scale = 1.0 / (fs * np.sum(win ** 2))
    else:  # 'spectrum'
        # V²
        scale = 1.0 / (np.sum(win) ** 2)

    Pxx = Pxx * scale

    # 频率数组
    f = fftfreq(nfft, 1 / fs)

    # 单边谱
    if return_onesided:
        if nfft % 2 == 0:
            n_onesided = nfft // 2 + 1
        else:
            n_onesided = (nfft + 1) // 2

        f = f[:n_onesided]
        Pxx = Pxx[:n_onesided]

        # 除 DC 和 Nyquist 外加倍
        if nfft % 2 == 0:
            Pxx[1:-1] *= 2
        else:
            Pxx[1:] *= 2

    return SpectralResult(f=f, Pxx=Pxx.real)


# ==================== 第四部分：Welch 方法 ====================

def welch(x: np.ndarray, fs: float = 1.0,
          window: str = 'hann', nperseg: Optional[int] = None,
          noverlap: Optional[int] = None, nfft: Optional[int] = None,
          detrend: str = 'constant', return_onesided: bool = True,
          scaling: str = 'density', average: str = 'mean') -> SpectralResult:
    """
    Welch 方法功率谱估计

    平均周期图法，通过分段平均降低方差。

    步骤：
    1. 将信号分成重叠的段
    2. 对每段加窗并计算周期图
    3. 平均所有段的周期图

    特点：
    - 方差减小（与段数成反比）
    - 分辨率降低（与段长相关）
    - 偏差-方差权衡

    参考：
    - Welch (1967): "The Use of Fast Fourier Transform for the Estimation
      of Power Spectra"

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度
        detrend: 去趋势方法
        return_onesided: 是否返回单边谱
        scaling: 归一化方式
        average: 平均方法 ('mean', 'median')

    Returns:
        SpectralResult

    Examples:
        >>> f, Pxx = welch(x, fs=1000, nperseg=256, noverlap=128)
    """
    x = np.asarray(x)
    n = len(x)

    # 默认参数
    if nperseg is None:
        nperseg = min(256, n)

    if noverlap is None:
        noverlap = nperseg // 2

    if nfft is None:
        nfft = nperseg

    # 窗函数
    win = _get_window(window, nperseg)

    # 分段
    step = nperseg - noverlap
    n_segments = (n - noverlap) // step

    # 频率数组
    if return_onesided:
        if nfft % 2 == 0:
            n_freq = nfft // 2 + 1
        else:
            n_freq = (nfft + 1) // 2
    else:
        n_freq = nfft

    # 收集周期图
    Pxx_all = np.zeros((n_segments, n_freq))

    for i in range(n_segments):
        start = i * step
        segment = x[start:start + nperseg]

        # 去趋势
        if detrend == 'constant':
            segment = segment - np.mean(segment)
        elif detrend == 'linear':
            t = np.arange(nperseg)
            p = np.polyfit(t, segment, 1)
            segment = segment - np.polyval(p, t)

        # 加窗
        segment_win = segment * win

        # FFT
        X = fft(segment_win, n=nfft)

        # 功率谱
        Pxx = np.abs(X) ** 2

        if return_onesided:
            Pxx = Pxx[:n_freq]

        Pxx_all[i] = Pxx.real

    # 平均
    if average == 'mean':
        Pxx_avg = np.mean(Pxx_all, axis=0)
    elif average == 'median':
        Pxx_avg = np.median(Pxx_all, axis=0)
        # 中位数的偏差修正
        Pxx_avg = Pxx_avg / 0.694  # log(2) 的中位数修正
    else:
        raise ValueError(f"未知平均方法: {average}")

    # 归一化
    if scaling == 'density':
        scale = 1.0 / (fs * np.sum(win ** 2))
    else:
        scale = 1.0 / (np.sum(win) ** 2)

    Pxx_avg = Pxx_avg * scale

    # 单边谱加倍
    if return_onesided:
        if nfft % 2 == 0:
            Pxx_avg[1:-1] *= 2
        else:
            Pxx_avg[1:] *= 2

    # 频率
    f = fftfreq(nfft, 1 / fs)
    if return_onesided:
        f = f[:n_freq]

    # 置信区间（基于卡方分布）
    # 自由度 = 2 * n_segments
    dof = 2 * n_segments
    # 95% 置信区间
    alpha = 0.05
    ci_lower = dof * Pxx_avg / _chi2_ppf(1 - alpha/2, dof)
    ci_upper = dof * Pxx_avg / _chi2_ppf(alpha/2, dof)

    return SpectralResult(f=f, Pxx=Pxx_avg, confidence=(ci_lower, ci_upper))


# ==================== 第五部分：Multitaper 方法 ====================

def _dpss(n: int, nw: float, k: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    离散椭球序列 (DPSS/Slepian sequences)

    生成 k 个正交的窗函数，具有最优的频率集中性。

    Args:
        n: 序列长度
        nw: 时间-带宽积
        k: 序列数

    Returns:
        (dpss, eigenvalues): DPSS 序列和对应的特征值
    """
    # 构建三对角矩阵
    # A = diag(c) + diag(d, 1) + diag(d, -1)
    # 其中 c[i] = ((n-1)/2 - i)² cos(2πW)
    # d[i] = i(n-i)/2

    W = nw / n

    c = ((n - 1) / 2 - np.arange(n)) ** 2 * np.cos(2 * np.pi * W)
    d = np.arange(1, n) * (n - np.arange(1, n)) / 2

    # 构建矩阵
    A = np.diag(c) + np.diag(d, 1) + np.diag(d, -1)

    # 特征分解
    eigenvalues, eigenvectors = np.linalg.eigh(A)

    # 按特征值降序排列
    idx = np.argsort(-eigenvalues)
    eigenvalues = eigenvalues[idx]
    eigenvectors = eigenvectors[:, idx]

    # 取前 k 个
    dpss = eigenvectors[:, :k].T
    eigenvalues = eigenvalues[:k]

    # 归一化
    for i in range(k):
        dpss[i] = dpss[i] / np.linalg.norm(dpss[i])
        # 确保第一个值为正
        if dpss[i, 0] < 0:
            dpss[i] = -dpss[i]

    # 计算真正的特征值（频率集中度）
    # λ = ∫_{-W}^{W} |V(f)|² df
    true_eigenvalues = np.zeros(k)
    for i in range(k):
        V = fft(dpss[i], n=4*n)
        freq = fftfreq(4*n)
        mask = np.abs(freq) <= W
        true_eigenvalues[i] = np.sum(np.abs(V[mask]) ** 2) / np.sum(np.abs(V) ** 2)

    return dpss, true_eigenvalues


def pmtm(x: np.ndarray, nw: float = 4.0, k: Optional[int] = None,
         fs: float = 1.0, nfft: Optional[int] = None,
         method: str = 'adapt', return_onesided: bool = True) -> SpectralResult:
    """
    多窗口功率谱估计 (Multitaper Method, MTM)

    使用多个正交窗函数（DPSS/Slepian 序列）估计功率谱。

    特点：
    - 偏差和方差都较低
    - 可控的频谱泄漏
    - 适合宽带信号

    参考：
    - Thomson (1982): "Spectrum Estimation and Harmonic Analysis"
    - Percival & Walden (1993)

    Args:
        x: 输入信号
        nw: 时间-带宽积（通常 2-4）
        k: 窗口数（默认 2*nw - 1）
        fs: 采样频率
        nfft: FFT 长度
        method: 加权方法 ('unity', 'eigen', 'adapt')
        return_onesided: 是否返回单边谱

    Returns:
        SpectralResult

    Examples:
        >>> f, Pxx = pmtm(x, nw=4, fs=1000)
    """
    x = np.asarray(x)
    n = len(x)

    if k is None:
        k = int(2 * nw - 1)

    if nfft is None:
        nfft = max(256, 2 ** int(np.ceil(np.log2(n))))

    # 获取 DPSS 窗口
    tapers, eigenvalues = _dpss(n, nw, k)

    # 计算每个窗口的功率谱
    Sk = np.zeros((k, nfft), dtype=complex)

    for i in range(k):
        x_tapered = x * tapers[i]
        Sk[i] = fft(x_tapered, n=nfft)

    Sk_power = np.abs(Sk) ** 2

    # 加权平均
    if method == 'unity':
        # 等权重
        weights = np.ones(k) / k
        Pxx = np.sum(weights[:, np.newaxis] * Sk_power, axis=0)

    elif method == 'eigen':
        # 特征值加权
        weights = eigenvalues / np.sum(eigenvalues)
        Pxx = np.sum(weights[:, np.newaxis] * Sk_power, axis=0)

    elif method == 'adapt':
        # 自适应加权 (Thomson 1982)
        # 迭代估计
        Pxx = np.mean(Sk_power, axis=0)

        for _ in range(10):
            # 计算自适应权重
            weights = np.zeros((k, nfft))
            for i in range(k):
                weights[i] = eigenvalues[i] * Pxx / (
                    eigenvalues[i] * Pxx + (1 - eigenvalues[i]) * np.mean(Pxx)
                )

            # 加权平均
            weights_sum = np.sum(weights ** 2, axis=0)
            Pxx_new = np.sum(weights ** 2 * Sk_power, axis=0) / weights_sum

            # 检查收敛
            if np.max(np.abs(Pxx_new - Pxx) / (Pxx + 1e-10)) < 1e-6:
                break

            Pxx = Pxx_new
    else:
        raise ValueError(f"未知加权方法: {method}")

    # 归一化
    Pxx = Pxx / (fs * n)

    # 频率数组
    f = fftfreq(nfft, 1 / fs)

    # 单边谱
    if return_onesided:
        if nfft % 2 == 0:
            n_onesided = nfft // 2 + 1
        else:
            n_onesided = (nfft + 1) // 2

        f = f[:n_onesided]
        Pxx = Pxx[:n_onesided].real

        if nfft % 2 == 0:
            Pxx[1:-1] *= 2
        else:
            Pxx[1:] *= 2

    return SpectralResult(f=f, Pxx=Pxx.real)


# ==================== 第六部分：参数化谱估计 ====================

def pyulear(x: np.ndarray, order: int, fs: float = 1.0,
            nfft: Optional[int] = None, return_onesided: bool = True) -> SpectralResult:
    """
    Yule-Walker 自回归谱估计

    使用 AR 模型拟合信号，并从 AR 系数计算功率谱。

    Pxx(f) = σ² / |A(e^{j2πf/fs})|²

    其中 A(z) = 1 + a₁z⁻¹ + a₂z⁻² + ... + aₚz⁻ᵖ

    特点：
    - 高分辨率（尤其对于短数据）
    - 需要选择合适的模型阶数
    - 可能产生虚假峰

    参考：
    - Yule (1927)
    - Kay & Marple (1981)

    Args:
        x: 输入信号
        order: AR 模型阶数
        fs: 采样频率
        nfft: FFT 长度
        return_onesided: 是否返回单边谱

    Returns:
        SpectralResult
    """
    x = np.asarray(x)
    n = len(x)

    if nfft is None:
        nfft = max(256, 2 ** int(np.ceil(np.log2(n))))

    # 计算自相关
    x = x - np.mean(x)
    r = np.zeros(order + 1)
    for k in range(order + 1):
        r[k] = np.sum(x[:n-k] * x[k:])
    r = r / n

    # Levinson-Durbin 递归
    a = np.zeros(order)
    e = r[0]

    for i in range(order):
        # 计算反射系数
        lam = r[i + 1]
        for j in range(i):
            lam -= a[j] * r[i - j]
        lam = lam / e

        # 更新 AR 系数
        a_new = np.zeros(i + 1)
        a_new[i] = lam
        for j in range(i):
            a_new[j] = a[j] - lam * a[i - 1 - j]
        a[:i + 1] = a_new

        # 更新预测误差
        e = e * (1 - lam ** 2)

    # 功率谱
    # P(f) = e / |1 + Σ aₖ e^{-j2πfk/fs}|²
    f = fftfreq(nfft, 1 / fs)

    A = np.zeros(nfft, dtype=complex)
    A[0] = 1
    for k in range(order):
        A += a[k] * np.exp(-2j * np.pi * f * (k + 1) / fs)

    Pxx = e / np.abs(A) ** 2

    # 归一化
    Pxx = Pxx / fs

    if return_onesided:
        if nfft % 2 == 0:
            n_onesided = nfft // 2 + 1
        else:
            n_onesided = (nfft + 1) // 2

        f = f[:n_onesided]
        Pxx = Pxx[:n_onesided]

        if nfft % 2 == 0:
            Pxx[1:-1] *= 2
        else:
            Pxx[1:] *= 2

    return SpectralResult(f=f, Pxx=Pxx.real)


def pburg(x: np.ndarray, order: int, fs: float = 1.0,
          nfft: Optional[int] = None, return_onesided: bool = True) -> SpectralResult:
    """
    Burg 自回归谱估计

    使用 Burg 算法估计 AR 参数，最小化前向和后向预测误差。

    特点：
    - 保证稳定的 AR 模型
    - 比 Yule-Walker 更准确
    - 可能产生线谱分裂

    参考：
    - Burg (1967)
    - Kay & Marple (1981)

    Args:
        x: 输入信号
        order: AR 模型阶数
        fs: 采样频率
        nfft: FFT 长度
        return_onesided: 是否返回单边谱

    Returns:
        SpectralResult
    """
    x = np.asarray(x)
    n = len(x)

    if nfft is None:
        nfft = max(256, 2 ** int(np.ceil(np.log2(n))))

    # 初始化
    x = x - np.mean(x)
    a = np.zeros(order)

    # 前向和后向预测误差
    ef = x.copy()
    eb = x.copy()

    # 初始预测误差功率
    e = np.sum(x ** 2) / n

    for m in range(order):
        # 计算反射系数
        num = -2 * np.sum(ef[m + 1:] * eb[m:-1])
        den = np.sum(ef[m + 1:] ** 2) + np.sum(eb[m:-1] ** 2)
        k = num / den

        # 更新 AR 系数
        a_new = np.zeros(m + 1)
        a_new[m] = k
        for j in range(m):
            a_new[j] = a[j] + k * a[m - 1 - j]
        a[:m + 1] = a_new

        # 更新预测误差
        ef_new = ef[m + 1:] + k * eb[m:-1]
        eb_new = eb[m:-1] + k * ef[m + 1:]
        ef[m + 1:] = ef_new
        eb[m + 1:] = eb_new

        # 更新误差功率
        e = e * (1 - k ** 2)

    # 功率谱
    f = fftfreq(nfft, 1 / fs)

    A = np.ones(nfft, dtype=complex)
    for k in range(order):
        A = A + a[k] * np.exp(-2j * np.pi * f * (k + 1) / fs)

    Pxx = e / np.abs(A) ** 2
    Pxx = Pxx / fs

    if return_onesided:
        if nfft % 2 == 0:
            n_onesided = nfft // 2 + 1
        else:
            n_onesided = (nfft + 1) // 2

        f = f[:n_onesided]
        Pxx = Pxx[:n_onesided]

        if nfft % 2 == 0:
            Pxx[1:-1] *= 2
        else:
            Pxx[1:] *= 2

    return SpectralResult(f=f, Pxx=Pxx.real)


# ==================== 第七部分：子空间方法 ====================

def pmusic(x: np.ndarray, n_signals: int, order: Optional[int] = None,
           fs: float = 1.0, nfft: int = 256,
           return_onesided: bool = True) -> SpectralResult:
    """
    MUSIC (Multiple Signal Classification) 频谱估计

    子空间方法，用于检测和估计正弦波的频率。

    原理：
    1. 估计数据的自相关矩阵
    2. 特征分解得到信号子空间和噪声子空间
    3. 在噪声子空间的伪谱中找峰值

    特点：
    - 超高分辨率
    - 适合检测正弦信号
    - 需要知道信号数目

    参考：
    - Schmidt (1986): "Multiple Emitter Location and Signal Parameter Estimation"

    Args:
        x: 输入信号
        n_signals: 信号（正弦波）数目
        order: 自相关矩阵维度（默认 2*n_signals + 1）
        fs: 采样频率
        nfft: 频率分辨率
        return_onesided: 是否返回单边谱

    Returns:
        SpectralResult (伪谱，不是真正的功率谱)
    """
    x = np.asarray(x)
    n = len(x)

    if order is None:
        order = min(2 * n_signals + 1, n // 3)

    # 构建自相关矩阵
    x = x - np.mean(x)
    R = np.zeros((order, order), dtype=complex)

    for i in range(order):
        for j in range(order):
            if i <= j:
                R[i, j] = np.sum(x[:n - (j - i)] * np.conj(x[j - i:])) / n
                R[j, i] = np.conj(R[i, j])

    # 特征分解
    eigenvalues, eigenvectors = np.linalg.eigh(R)

    # 按特征值升序（最小的是噪声子空间）
    idx = np.argsort(eigenvalues)
    eigenvectors = eigenvectors[:, idx]

    # 噪声子空间
    noise_subspace = eigenvectors[:, :order - n_signals]

    # 计算 MUSIC 伪谱
    f = np.linspace(0, fs / 2, nfft // 2 + 1) if return_onesided else fftfreq(nfft, 1 / fs)

    Pmusic = np.zeros(len(f))

    for i, freq in enumerate(f):
        # 方向向量
        a = np.exp(-2j * np.pi * freq * np.arange(order) / fs)

        # 投影到噪声子空间
        proj = np.dot(noise_subspace.T, a)
        Pmusic[i] = 1 / np.abs(np.dot(proj, np.conj(proj)))

    return SpectralResult(f=f, Pxx=Pmusic)


def esprit(x: np.ndarray, n_signals: int, order: Optional[int] = None,
           fs: float = 1.0) -> np.ndarray:
    """
    ESPRIT (Estimation of Signal Parameters via Rotational Invariance Techniques)

    直接估计正弦波频率，而非计算伪谱。

    原理：
    利用信号子空间的旋转不变性来估计频率。

    特点：
    - 直接给出频率估计
    - 不需要搜索峰值
    - 计算效率高

    参考：
    - Roy & Kailath (1989): "ESPRIT - Estimation of Signal Parameters via
      Rotational Invariance Techniques"

    Args:
        x: 输入信号
        n_signals: 信号数目
        order: 自相关矩阵维度
        fs: 采样频率

    Returns:
        frequencies: 估计的频率数组
    """
    x = np.asarray(x)
    n = len(x)

    if order is None:
        order = min(2 * n_signals + 1, n // 3)

    # 构建数据矩阵（Hankel 矩阵）
    n_cols = n - order + 1
    X = np.zeros((order, n_cols), dtype=complex)
    for i in range(n_cols):
        X[:, i] = x[i:i + order]

    # SVD
    U, s, Vh = np.linalg.svd(X, full_matrices=False)

    # 信号子空间
    Us = U[:, :n_signals]

    # 分割子空间
    Us1 = Us[:-1, :]
    Us2 = Us[1:, :]

    # 最小二乘估计旋转矩阵
    Phi = np.linalg.lstsq(Us1, Us2, rcond=None)[0]

    # 特征值给出频率
    eigenvalues = np.linalg.eigvals(Phi)

    # 从特征值计算频率
    # z = e^{j2πf/fs}
    frequencies = np.angle(eigenvalues) * fs / (2 * np.pi)

    # 保留正频率
    frequencies = np.abs(frequencies)
    frequencies = np.sort(frequencies)

    return frequencies


# ==================== 第八部分：互谱分析 ====================

def csd(x: np.ndarray, y: np.ndarray, fs: float = 1.0,
        window: str = 'hann', nperseg: Optional[int] = None,
        noverlap: Optional[int] = None, nfft: Optional[int] = None,
        detrend: str = 'constant', return_onesided: bool = True,
        scaling: str = 'density') -> CrossSpectralResult:
    """
    互功率谱密度估计

    Pxy(f) = X*(f) · Y(f)

    复数，表示两个信号在各频率上的幅度和相位关系。

    参考：
    - Bendat & Piersol (2010): "Random Data"

    Args:
        x, y: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度
        detrend: 去趋势方法
        return_onesided: 是否返回单边谱
        scaling: 归一化方式

    Returns:
        CrossSpectralResult
    """
    x = np.asarray(x)
    y = np.asarray(y)
    n = min(len(x), len(y))

    if nperseg is None:
        nperseg = min(256, n)

    if noverlap is None:
        noverlap = nperseg // 2

    if nfft is None:
        nfft = nperseg

    win = _get_window(window, nperseg)
    step = nperseg - noverlap
    n_segments = (n - noverlap) // step

    if return_onesided:
        n_freq = nfft // 2 + 1 if nfft % 2 == 0 else (nfft + 1) // 2
    else:
        n_freq = nfft

    Pxy_all = np.zeros((n_segments, n_freq), dtype=complex)
    Pxx_all = np.zeros((n_segments, n_freq))
    Pyy_all = np.zeros((n_segments, n_freq))

    for i in range(n_segments):
        start = i * step
        seg_x = x[start:start + nperseg].copy()
        seg_y = y[start:start + nperseg].copy()

        if detrend == 'constant':
            seg_x = seg_x - np.mean(seg_x)
            seg_y = seg_y - np.mean(seg_y)
        elif detrend == 'linear':
            t = np.arange(nperseg)
            seg_x = seg_x - np.polyval(np.polyfit(t, seg_x, 1), t)
            seg_y = seg_y - np.polyval(np.polyfit(t, seg_y, 1), t)

        seg_x = seg_x * win
        seg_y = seg_y * win

        X = fft(seg_x, n=nfft)
        Y = fft(seg_y, n=nfft)

        Pxy = np.conj(X) * Y
        Pxx = np.abs(X) ** 2
        Pyy = np.abs(Y) ** 2

        if return_onesided:
            Pxy = Pxy[:n_freq]
            Pxx = Pxx[:n_freq]
            Pyy = Pyy[:n_freq]

        Pxy_all[i] = Pxy
        Pxx_all[i] = Pxx.real
        Pyy_all[i] = Pyy.real

    # 平均
    Pxy_avg = np.mean(Pxy_all, axis=0)
    Pxx_avg = np.mean(Pxx_all, axis=0)
    Pyy_avg = np.mean(Pyy_all, axis=0)

    # 归一化
    if scaling == 'density':
        scale = 1.0 / (fs * np.sum(win ** 2))
    else:
        scale = 1.0 / (np.sum(win) ** 2)

    Pxy_avg = Pxy_avg * scale
    Pxx_avg = Pxx_avg * scale
    Pyy_avg = Pyy_avg * scale

    if return_onesided:
        if nfft % 2 == 0:
            Pxy_avg[1:-1] *= 2
            Pxx_avg[1:-1] *= 2
            Pyy_avg[1:-1] *= 2
        else:
            Pxy_avg[1:] *= 2
            Pxx_avg[1:] *= 2
            Pyy_avg[1:] *= 2

    # 相干函数
    Cxy = np.abs(Pxy_avg) ** 2 / (Pxx_avg * Pyy_avg + 1e-10)

    # 相位
    phase = np.angle(Pxy_avg)

    # 频率
    f = fftfreq(nfft, 1 / fs)
    if return_onesided:
        f = f[:n_freq]

    return CrossSpectralResult(f=f, Pxy=Pxy_avg, Cxy=Cxy.real, phase=phase)


def coherence(x: np.ndarray, y: np.ndarray, fs: float = 1.0,
              window: str = 'hann', nperseg: Optional[int] = None,
              noverlap: Optional[int] = None, nfft: Optional[int] = None,
              detrend: str = 'constant') -> Tuple[np.ndarray, np.ndarray]:
    """
    相干函数估计

    Cxy(f) = |Pxy(f)|² / (Pxx(f) · Pyy(f))

    衡量两个信号在各频率上的线性相关程度。
    范围 [0, 1]，1 表示完全线性相关。

    Args:
        x, y: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度
        detrend: 去趋势方法

    Returns:
        (f, Cxy): 频率和相干函数
    """
    result = csd(x, y, fs, window, nperseg, noverlap, nfft, detrend)
    return result.f, result.Cxy


def tfestimate(x: np.ndarray, y: np.ndarray, fs: float = 1.0,
               window: str = 'hann', nperseg: Optional[int] = None,
               noverlap: Optional[int] = None, nfft: Optional[int] = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    传递函数估计

    H(f) = Pxy(f) / Pxx(f)

    估计从 x 到 y 的系统传递函数。

    Args:
        x: 输入信号
        y: 输出信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度

    Returns:
        (f, H): 频率和传递函数
    """
    result_xy = csd(x, y, fs, window, nperseg, noverlap, nfft)
    result_xx = welch(x, fs, window, nperseg, noverlap, nfft)

    H = result_xy.Pxy / (result_xx.Pxx + 1e-10)

    return result_xy.f, H


# ==================== 第九部分：短时傅里叶变换 ====================

def stft(x: np.ndarray, fs: float = 1.0,
         window: str = 'hann', nperseg: int = 256,
         noverlap: Optional[int] = None, nfft: Optional[int] = None,
         detrend: bool = False, return_onesided: bool = True,
         boundary: str = 'zeros', padded: bool = True) -> STFTResult:
    """
    短时傅里叶变换 (STFT)

    将信号分成短段并对每段进行 FFT，得到时频表示。

    STFT(x)[m, k] = Σ x[n] w[n - mH] e^{-j2πkn/N}

    其中 w 是窗函数，H 是跳跃大小，N 是 FFT 长度。

    参考：
    - Allen & Rabiner (1977)
    - Griffin & Lim (1984)

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度
        detrend: 是否去趋势
        return_onesided: 是否返回单边谱
        boundary: 边界处理 ('zeros', 'even', 'odd', 'constant', None)
        padded: 是否填充

    Returns:
        STFTResult: (频率, 时间, STFT 矩阵)

    Examples:
        >>> f, t, Zxx = stft(x, fs=1000, nperseg=256)
    """
    x = np.asarray(x)
    n = len(x)

    if noverlap is None:
        noverlap = nperseg // 2

    if nfft is None:
        nfft = nperseg

    step = nperseg - noverlap
    win = _get_window(window, nperseg)

    # 边界处理
    if boundary is not None:
        pad_len = nperseg // 2
        if boundary == 'zeros':
            x = np.concatenate([np.zeros(pad_len), x, np.zeros(pad_len)])
        elif boundary == 'even':
            x = np.concatenate([x[pad_len:0:-1], x, x[-2:-pad_len-2:-1]])
        elif boundary == 'odd':
            x = np.concatenate([2*x[0] - x[pad_len:0:-1], x, 2*x[-1] - x[-2:-pad_len-2:-1]])
        elif boundary == 'constant':
            x = np.concatenate([np.full(pad_len, x[0]), x, np.full(pad_len, x[-1])])

    n_padded = len(x)

    # 计算帧数
    n_frames = 1 + (n_padded - nperseg) // step

    # 填充以确保完整覆盖
    if padded:
        n_frames = 1 + (n_padded - 1) // step
        pad_needed = (n_frames - 1) * step + nperseg - n_padded
        if pad_needed > 0:
            x = np.concatenate([x, np.zeros(pad_needed)])

    # 频率点数
    if return_onesided:
        n_freq = nfft // 2 + 1 if nfft % 2 == 0 else (nfft + 1) // 2
    else:
        n_freq = nfft

    # 初始化 STFT 矩阵
    Zxx = np.zeros((n_freq, n_frames), dtype=complex)

    for i in range(n_frames):
        start = i * step
        segment = x[start:start + nperseg]

        if detrend:
            segment = segment - np.mean(segment)

        segment_win = segment * win
        X = fft(segment_win, n=nfft)

        if return_onesided:
            Zxx[:, i] = X[:n_freq]
        else:
            Zxx[:, i] = X

    # 时间和频率数组
    t = np.arange(n_frames) * step / fs
    if boundary is not None:
        t = t - (nperseg // 2) / fs

    if return_onesided:
        f = np.arange(n_freq) * fs / nfft
    else:
        f = fftfreq(nfft, 1 / fs)

    return STFTResult(f=f, t=t, Zxx=Zxx)


def istft(Zxx: np.ndarray, fs: float = 1.0,
          window: str = 'hann', nperseg: Optional[int] = None,
          noverlap: Optional[int] = None, nfft: Optional[int] = None,
          input_onesided: bool = True, boundary: bool = True) -> Tuple[np.ndarray, np.ndarray]:
    """
    逆短时傅里叶变换 (ISTFT)

    使用 Overlap-Add 方法从 STFT 重建时域信号。

    x[n] = Σ_m IFFT(STFT[m, :]) * w[n - mH] / Σ_m w²[n - mH]

    参考：
    - Griffin & Lim (1984): "Signal Estimation from Modified STFT"

    Args:
        Zxx: STFT 矩阵
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度
        input_onesided: 输入是否为单边谱
        boundary: 是否添加了边界

    Returns:
        (t, x): 时间数组和重建信号
    """
    n_freq, n_frames = Zxx.shape

    if nfft is None:
        if input_onesided:
            nfft = 2 * (n_freq - 1)
        else:
            nfft = n_freq

    if nperseg is None:
        nperseg = nfft

    if noverlap is None:
        noverlap = nperseg // 2

    step = nperseg - noverlap
    win = _get_window(window, nperseg)

    # 输出长度
    n_out = (n_frames - 1) * step + nperseg

    x = np.zeros(n_out)
    win_sum = np.zeros(n_out)

    for i in range(n_frames):
        # 重建完整谱
        if input_onesided:
            X_full = np.concatenate([
                Zxx[:, i],
                np.conj(Zxx[-2:0:-1, i])
            ])
        else:
            X_full = Zxx[:, i]

        # IFFT
        segment = ifft(X_full, n=nfft).real[:nperseg]

        # Overlap-Add
        start = i * step
        x[start:start + nperseg] += segment * win
        win_sum[start:start + nperseg] += win ** 2

    # 归一化
    win_sum[win_sum < 1e-10] = 1
    x = x / win_sum

    # 移除边界
    if boundary:
        x = x[nperseg // 2:-nperseg // 2]

    t = np.arange(len(x)) / fs

    return t, x


def spectrogram(x: np.ndarray, fs: float = 1.0,
                window: str = 'hann', nperseg: Optional[int] = None,
                noverlap: Optional[int] = None, nfft: Optional[int] = None,
                detrend: str = 'constant', return_onesided: bool = True,
                scaling: str = 'density', mode: str = 'psd') -> SpectrogramResult:
    """
    计算频谱图

    频谱图是 STFT 的幅度平方，显示信号的时频能量分布。

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度
        detrend: 去趋势方法
        return_onesided: 是否返回单边谱
        scaling: 归一化方式 ('density', 'spectrum')
        mode: 返回模式 ('psd', 'complex', 'magnitude', 'angle', 'phase')

    Returns:
        SpectrogramResult

    Examples:
        >>> f, t, Sxx = spectrogram(x, fs=1000, nperseg=256)
        >>> plt.pcolormesh(t, f, 10*np.log10(Sxx))
    """
    if nperseg is None:
        nperseg = 256

    result = stft(x, fs, window, nperseg, noverlap, nfft,
                  detrend=(detrend != False), return_onesided=return_onesided)

    f, t, Zxx = result.f, result.t, result.Zxx

    win = _get_window(window, nperseg)

    if mode == 'psd':
        Sxx = np.abs(Zxx) ** 2

        if scaling == 'density':
            scale = 1.0 / (fs * np.sum(win ** 2))
        else:
            scale = 1.0 / (np.sum(win) ** 2)

        Sxx = Sxx * scale

        if return_onesided and Zxx.shape[0] > 1:
            if nfft is None:
                nfft = nperseg
            if nfft % 2 == 0:
                Sxx[1:-1, :] *= 2
            else:
                Sxx[1:, :] *= 2

    elif mode == 'complex':
        Sxx = Zxx
    elif mode == 'magnitude':
        Sxx = np.abs(Zxx)
    elif mode == 'angle' or mode == 'phase':
        Sxx = np.angle(Zxx)
    else:
        raise ValueError(f"未知模式: {mode}")

    return SpectrogramResult(f=f, t=t, Sxx=Sxx)


# ==================== 第十部分：瞬时频率 ====================

def hilbert(x: np.ndarray) -> np.ndarray:
    """
    Hilbert 变换

    返回解析信号：z(t) = x(t) + j·H{x(t)}

    其中 H{x(t)} 是 x(t) 的 Hilbert 变换。

    参考：
    - Marple (1999): "Computing the Discrete-Time Analytic Signal"

    Args:
        x: 实输入信号

    Returns:
        z: 解析信号（复数）
    """
    x = np.asarray(x)
    n = len(x)

    X = fft(x)

    # 构造解析信号的频谱
    h = np.zeros(n)
    if n % 2 == 0:
        h[0] = 1
        h[1:n//2] = 2
        h[n//2] = 1
    else:
        h[0] = 1
        h[1:(n+1)//2] = 2

    return ifft(X * h)


def instantaneous_frequency(x: np.ndarray, fs: float = 1.0) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    计算瞬时频率

    使用解析信号计算：
    f_inst(t) = (1/2π) d(phase)/dt

    Args:
        x: 输入信号
        fs: 采样频率

    Returns:
        (t, f_inst, amplitude): 时间、瞬时频率、包络
    """
    z = hilbert(x)

    amplitude = np.abs(z)
    phase = np.unwrap(np.angle(z))

    # 瞬时频率是相位的导数
    f_inst = np.gradient(phase, 1 / fs) / (2 * np.pi)

    t = np.arange(len(x)) / fs

    return t, f_inst, amplitude


# ==================== 导出 ====================

__all__ = [
    # 结果类型
    'SpectralResult', 'CrossSpectralResult', 'STFTResult', 'SpectrogramResult',

    # FFT
    'fft', 'ifft', 'rfft', 'irfft', 'fftfreq', 'rfftfreq', 'fftshift', 'ifftshift',

    # 功率谱估计
    'periodogram', 'welch', 'pmtm',

    # 参数化方法
    'pyulear', 'pburg',

    # 子空间方法
    'pmusic', 'esprit',

    # 互谱分析
    'csd', 'coherence', 'tfestimate',

    # 时频分析
    'stft', 'istft', 'spectrogram',

    # 其他
    'hilbert', 'instantaneous_frequency',
]
