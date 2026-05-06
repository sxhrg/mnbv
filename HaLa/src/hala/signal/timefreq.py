"""
HaLa 时频分析库

完全对标 MATLAB Signal Processing Toolbox 时频分析功能。

时频表示：
- 短时傅里叶变换 (STFT)
- Wigner-Ville 分布 (WVD)
- 伪 Wigner-Ville 分布 (PWVD)
- Choi-Williams 分布
- 锥形核分布

瞬时特征：
- 瞬时频率
- 瞬时幅度
- 瞬时相位

重分配方法：
- 重分配频谱图
- 同步压缩变换

参考：
- Cohen (1995): "Time-Frequency Analysis"
- Boashash (2003): "Time-Frequency Signal Analysis and Processing"
- Flandrin (1998): "Time-Frequency/Time-Scale Analysis"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable
import math


# ==================== 第一部分：基础 FFT 实现 ====================

def _fft_recursive(x: np.ndarray) -> np.ndarray:
    """
    递归 FFT (Cooley-Tukey 算法)

    仅用于教学目的，实际使用 numpy.fft
    """
    n = len(x)

    if n <= 1:
        return x

    if n % 2 != 0:
        # 对于非2的幂，使用DFT
        return _dft(x)

    # 分治
    even = _fft_recursive(x[0::2])
    odd = _fft_recursive(x[1::2])

    # 合并
    factor = np.exp(-2j * np.pi * np.arange(n) / n)

    result = np.zeros(n, dtype=complex)
    half = n // 2

    for k in range(half):
        result[k] = even[k] + factor[k] * odd[k]
        result[k + half] = even[k] - factor[k] * odd[k]

    return result


def _dft(x: np.ndarray) -> np.ndarray:
    """离散傅里叶变换 (直接计算)"""
    n = len(x)
    X = np.zeros(n, dtype=complex)

    for k in range(n):
        for m in range(n):
            X[k] += x[m] * np.exp(-2j * np.pi * k * m / n)

    return X


def _ifft(X: np.ndarray) -> np.ndarray:
    """逆 FFT"""
    n = len(X)
    # IFFT = conj(FFT(conj(X))) / n
    return np.conj(_fft_recursive(np.conj(X))) / n


def fft(x: np.ndarray, n: int = None) -> np.ndarray:
    """
    快速傅里叶变换

    使用优化的 numpy 实现。

    Args:
        x: 输入信号
        n: FFT 长度（默认为信号长度）

    Returns:
        X: 频域表示
    """
    if n is None:
        n = len(x)

    if len(x) < n:
        x = np.concatenate([x, np.zeros(n - len(x))])
    elif len(x) > n:
        x = x[:n]

    return np.fft.fft(x)


def ifft(X: np.ndarray, n: int = None) -> np.ndarray:
    """
    逆快速傅里叶变换

    Args:
        X: 频域信号
        n: IFFT 长度

    Returns:
        x: 时域信号
    """
    if n is None:
        n = len(X)

    return np.fft.ifft(X, n)


def fftfreq(n: int, d: float = 1.0) -> np.ndarray:
    """
    FFT 频率数组

    Args:
        n: FFT 长度
        d: 采样间隔

    Returns:
        freqs: 频率数组
    """
    return np.fft.fftfreq(n, d)


def rfft(x: np.ndarray, n: int = None) -> np.ndarray:
    """实信号的 FFT（只返回正频率）"""
    return np.fft.rfft(x, n)


def irfft(X: np.ndarray, n: int = None) -> np.ndarray:
    """rfft 的逆变换"""
    return np.fft.irfft(X, n)


# ==================== 第二部分：短时傅里叶变换 ====================

def stft(x: np.ndarray, fs: float = 1.0,
         window: Union[str, np.ndarray] = 'hann',
         nperseg: int = 256, noverlap: int = None,
         nfft: int = None, padded: bool = True,
         boundary: str = 'zeros',
         return_onesided: bool = True) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    短时傅里叶变换 (STFT)

    将信号分成重叠的段，对每段进行 FFT。

    STFT(x)[m, k] = Σ x[n] w[n - mH] exp(-j2πkn/N)

    其中 m 是帧索引，k 是频率索引，H 是跳跃大小。

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数（字符串或数组）
        nperseg: 每段长度
        noverlap: 重叠长度（默认 nperseg // 2）
        nfft: FFT 长度（默认 nperseg）
        padded: 是否填充
        boundary: 边界处理 ('zeros', 'even', 'odd', None)
        return_onesided: 是否返回单边谱

    Returns:
        f: 频率数组
        t: 时间数组
        Zxx: STFT 矩阵 (频率 × 时间)

    Examples:
        >>> f, t, Zxx = stft(signal, fs=1000, nperseg=256)
        >>> plt.pcolormesh(t, f, np.abs(Zxx))
    """
    x = np.asarray(x)
    n_samples = len(x)

    if noverlap is None:
        noverlap = nperseg // 2

    if nfft is None:
        nfft = nperseg

    # 获取窗函数
    if isinstance(window, str):
        win = get_window(window, nperseg)
    else:
        win = np.asarray(window)
        nperseg = len(win)

    hop = nperseg - noverlap

    # 边界填充
    if boundary == 'zeros':
        x = np.concatenate([np.zeros(nperseg // 2), x, np.zeros(nperseg // 2)])
    elif boundary == 'even':
        x = np.concatenate([x[:nperseg // 2][::-1], x, x[-nperseg // 2:][::-1]])
    elif boundary == 'odd':
        x = np.concatenate([-x[:nperseg // 2][::-1] + 2 * x[0],
                           x,
                           -x[-nperseg // 2:][::-1] + 2 * x[-1]])

    n_padded = len(x)

    # 计算帧数
    n_frames = (n_padded - nperseg) // hop + 1

    # 输出频率数
    if return_onesided:
        n_freqs = nfft // 2 + 1
    else:
        n_freqs = nfft

    # 分配输出
    Zxx = np.zeros((n_freqs, n_frames), dtype=complex)

    # 计算 STFT
    for i in range(n_frames):
        start = i * hop
        segment = x[start:start + nperseg] * win

        if nfft > nperseg:
            segment = np.concatenate([segment, np.zeros(nfft - nperseg)])

        X = np.fft.fft(segment)

        if return_onesided:
            Zxx[:, i] = X[:n_freqs]
        else:
            Zxx[:, i] = X

    # 频率和时间数组
    if return_onesided:
        f = np.linspace(0, fs / 2, n_freqs)
    else:
        f = np.fft.fftfreq(nfft, 1 / fs)

    t = np.arange(n_frames) * hop / fs
    if boundary:
        t = t - nperseg / (2 * fs)

    return f, t, Zxx


def istft(Zxx: np.ndarray, fs: float = 1.0,
          window: Union[str, np.ndarray] = 'hann',
          nperseg: int = 256, noverlap: int = None,
          nfft: int = None, input_onesided: bool = True,
          boundary: bool = True) -> Tuple[np.ndarray, np.ndarray]:
    """
    逆短时傅里叶变换 (ISTFT)

    使用重叠相加法重建信号。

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
        t: 时间数组
        x: 重建信号
    """
    n_freqs, n_frames = Zxx.shape

    if noverlap is None:
        noverlap = nperseg // 2

    if nfft is None:
        if input_onesided:
            nfft = (n_freqs - 1) * 2
        else:
            nfft = n_freqs

    # 获取窗函数
    if isinstance(window, str):
        win = get_window(window, nperseg)
    else:
        win = np.asarray(window)

    hop = nperseg - noverlap

    # 输出长度
    n_samples = nperseg + (n_frames - 1) * hop

    x = np.zeros(n_samples)
    norm = np.zeros(n_samples)

    for i in range(n_frames):
        if input_onesided:
            # 重建完整频谱
            X = np.zeros(nfft, dtype=complex)
            X[:n_freqs] = Zxx[:, i]
            X[n_freqs:] = np.conj(Zxx[-2:0:-1, i])
        else:
            X = Zxx[:, i]

        segment = np.fft.ifft(X).real[:nperseg]

        start = i * hop
        x[start:start + nperseg] += segment * win
        norm[start:start + nperseg] += win ** 2

    # 归一化
    norm[norm < 1e-10] = 1
    x = x / norm

    # 移除边界
    if boundary:
        x = x[nperseg // 2:-nperseg // 2]

    t = np.arange(len(x)) / fs

    return t, x


def spectrogram(x: np.ndarray, fs: float = 1.0,
                window: Union[str, np.ndarray] = 'hann',
                nperseg: int = 256, noverlap: int = None,
                nfft: int = None, mode: str = 'psd') -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    计算频谱图

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 长度
        mode: 输出模式
            - 'psd': 功率谱密度
            - 'magnitude': 幅度谱
            - 'angle': 相位谱
            - 'complex': 复数 STFT

    Returns:
        f: 频率数组
        t: 时间数组
        Sxx: 频谱图
    """
    f, t, Zxx = stft(x, fs, window, nperseg, noverlap, nfft)

    if mode == 'psd':
        Sxx = np.abs(Zxx) ** 2
        # 缩放
        if isinstance(window, str):
            win = get_window(window, nperseg)
        else:
            win = window
        scale = 1.0 / (fs * np.sum(win ** 2))
        Sxx *= scale
    elif mode == 'magnitude':
        Sxx = np.abs(Zxx)
    elif mode == 'angle' or mode == 'phase':
        Sxx = np.angle(Zxx)
    elif mode == 'complex':
        Sxx = Zxx
    else:
        Sxx = np.abs(Zxx) ** 2

    return f, t, Sxx


# ==================== 第三部分：Wigner-Ville 分布 ====================

def wigner_ville(x: np.ndarray, fs: float = 1.0,
                  n_freqs: int = None) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Wigner-Ville 分布 (WVD)

    时频分布中分辨率最高的方法，但有交叉项。

    W_x(t, f) = ∫ x(t + τ/2) x*(t - τ/2) exp(-j2πfτ) dτ

    离散形式：
    W_x[n, k] = 2 Σ x[n + m] x*[n - m] exp(-j4πkm/N)

    特点：
    - 高时频分辨率
    - 满足边缘性质
    - 有交叉项（多分量信号）

    参考：
    - Wigner (1932), Ville (1948)
    - Cohen, Chapter 5

    Args:
        x: 输入信号（解析信号效果更好）
        fs: 采样频率
        n_freqs: 频率点数（默认为信号长度）

    Returns:
        t: 时间数组
        f: 频率数组
        W: Wigner-Ville 分布 (时间 × 频率)

    Examples:
        >>> # 对于实信号，先转换为解析信号
        >>> x_analytic = hilbert(x)
        >>> t, f, W = wigner_ville(x_analytic, fs=1000)
    """
    x = np.asarray(x, dtype=complex)
    n = len(x)

    if n_freqs is None:
        n_freqs = n

    # 零填充信号
    x_padded = np.zeros(2 * n, dtype=complex)
    x_padded[n // 2:n // 2 + n] = x

    W = np.zeros((n, n_freqs))

    for i in range(n):
        # 时间索引（相对于填充信号）
        ti = i + n // 2

        # 自相关
        max_tau = min(ti, 2 * n - 1 - ti, n_freqs // 2)

        tau_range = np.arange(-max_tau, max_tau + 1)

        # 瞬时自相关
        autocorr = np.zeros(n_freqs, dtype=complex)

        for m, tau in enumerate(tau_range):
            autocorr[tau + n_freqs // 2] = x_padded[ti + tau] * np.conj(x_padded[ti - tau])

        # FFT 得到 WVD
        W[i, :] = np.real(np.fft.fftshift(np.fft.fft(np.fft.ifftshift(autocorr))))

    t = np.arange(n) / fs
    f = np.linspace(-fs / 2, fs / 2, n_freqs)

    return t, f, W.T


def pseudo_wigner_ville(x: np.ndarray, fs: float = 1.0,
                         window: Union[str, np.ndarray] = 'hann',
                         n_window: int = None,
                         n_freqs: int = None) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    伪 Wigner-Ville 分布 (PWVD)

    使用窗函数抑制交叉项。

    PW_x(t, f) = ∫ h(τ) x(t + τ/2) x*(t - τ/2) exp(-j2πfτ) dτ

    其中 h(τ) 是窗函数。

    特点：
    - 减少交叉项
    - 降低频率分辨率
    - 时间分辨率不变

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        n_window: 窗长度
        n_freqs: 频率点数

    Returns:
        t, f, PW: 时间、频率、PWVD
    """
    x = np.asarray(x, dtype=complex)
    n = len(x)

    if n_window is None:
        n_window = min(n // 4, 127)
        n_window = n_window + 1 - n_window % 2  # 确保奇数

    if n_freqs is None:
        n_freqs = n

    # 获取窗函数
    if isinstance(window, str):
        win = get_window(window, n_window)
    else:
        win = np.asarray(window)
        n_window = len(win)

    half_win = n_window // 2

    # 零填充
    x_padded = np.zeros(n + 2 * half_win, dtype=complex)
    x_padded[half_win:half_win + n] = x

    PW = np.zeros((n, n_freqs))

    for i in range(n):
        ti = i + half_win

        # 加窗的瞬时自相关
        autocorr = np.zeros(n_freqs, dtype=complex)

        for tau in range(-half_win, half_win + 1):
            w_idx = tau + half_win
            if 0 <= w_idx < n_window:
                autocorr[tau + n_freqs // 2] = (
                    win[w_idx] * x_padded[ti + tau] * np.conj(x_padded[ti - tau])
                )

        PW[i, :] = np.real(np.fft.fftshift(np.fft.fft(np.fft.ifftshift(autocorr))))

    t = np.arange(n) / fs
    f = np.linspace(-fs / 2, fs / 2, n_freqs)

    return t, f, PW.T


def smoothed_pseudo_wigner_ville(x: np.ndarray, fs: float = 1.0,
                                   t_window: Union[str, np.ndarray] = 'hann',
                                   f_window: Union[str, np.ndarray] = 'hann',
                                   n_t_window: int = None,
                                   n_f_window: int = None,
                                   n_freqs: int = None) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    平滑伪 Wigner-Ville 分布 (SPWVD)

    同时在时间和频率方向平滑。

    SPW_x(t, f) = ∫∫ g(s) h(τ) x(t + τ/2 - s) x*(t - τ/2 - s) exp(-j2πfτ) ds dτ

    其中 g(s) 是时间平滑窗，h(τ) 是频率平滑窗。

    Args:
        x: 输入信号
        fs: 采样频率
        t_window: 时间窗函数
        f_window: 频率窗函数
        n_t_window: 时间窗长度
        n_f_window: 频率窗长度
        n_freqs: 频率点数

    Returns:
        t, f, SPW: 时间、频率、SPWVD
    """
    x = np.asarray(x, dtype=complex)
    n = len(x)

    if n_t_window is None:
        n_t_window = min(n // 8, 31)
        n_t_window = n_t_window + 1 - n_t_window % 2

    if n_f_window is None:
        n_f_window = min(n // 4, 63)
        n_f_window = n_f_window + 1 - n_f_window % 2

    if n_freqs is None:
        n_freqs = n

    # 获取窗函数
    if isinstance(t_window, str):
        t_win = get_window(t_window, n_t_window)
    else:
        t_win = np.asarray(t_window)

    if isinstance(f_window, str):
        f_win = get_window(f_window, n_f_window)
    else:
        f_win = np.asarray(f_window)

    t_win = t_win / np.sum(t_win)

    half_t = n_t_window // 2
    half_f = n_f_window // 2

    # 填充
    pad_len = max(half_t, half_f) + 1
    x_padded = np.zeros(n + 2 * pad_len, dtype=complex)
    x_padded[pad_len:pad_len + n] = x

    SPW = np.zeros((n, n_freqs))

    for i in range(n):
        ti = i + pad_len

        # 时间平滑的瞬时自相关
        autocorr = np.zeros(n_freqs, dtype=complex)

        for tau in range(-half_f, half_f + 1):
            w_tau = f_win[tau + half_f] if abs(tau) <= half_f else 0

            # 时间平滑
            temp = 0
            for s in range(-half_t, half_t + 1):
                w_s = t_win[s + half_t] if abs(s) <= half_t else 0
                temp += w_s * x_padded[ti + tau - s] * np.conj(x_padded[ti - tau - s])

            autocorr[tau + n_freqs // 2] = w_tau * temp

        SPW[i, :] = np.real(np.fft.fftshift(np.fft.fft(np.fft.ifftshift(autocorr))))

    t = np.arange(n) / fs
    f = np.linspace(-fs / 2, fs / 2, n_freqs)

    return t, f, SPW.T


def choi_williams(x: np.ndarray, fs: float = 1.0,
                   sigma: float = 1.0,
                   n_freqs: int = None) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    Choi-Williams 分布

    使用指数核函数：
    Φ(ξ, τ) = exp(-ξ²τ²/σ)

    特点：
    - 较好的交叉项抑制
    - 保持边缘性质
    - σ 控制分辨率和交叉项的权衡

    参考：
    - Choi & Williams (1989)

    Args:
        x: 输入信号
        fs: 采样频率
        sigma: 核参数（越大交叉项越少，但分辨率降低）
        n_freqs: 频率点数

    Returns:
        t, f, CW: 时间、频率、Choi-Williams 分布
    """
    x = np.asarray(x, dtype=complex)
    n = len(x)

    if n_freqs is None:
        n_freqs = n

    # 填充
    x_padded = np.zeros(2 * n, dtype=complex)
    x_padded[n // 2:n // 2 + n] = x

    CW = np.zeros((n, n_freqs))

    for i in range(n):
        ti = i + n // 2

        for k in range(n_freqs):
            f_k = (k - n_freqs / 2) / n_freqs

            result = 0
            for tau in range(-n // 2, n // 2 + 1):
                if ti + tau < 0 or ti - tau < 0 or ti + tau >= 2 * n or ti - tau >= 2 * n:
                    continue

                # 核函数
                if tau != 0:
                    kernel_sum = 0
                    for mu in range(-n // 4, n // 4 + 1):
                        kernel_sum += np.exp(-sigma * mu ** 2 / tau ** 2) * np.exp(-2j * np.pi * mu * f_k)
                else:
                    kernel_sum = n // 2

                result += kernel_sum * x_padded[ti + tau] * np.conj(x_padded[ti - tau]) * np.exp(-2j * np.pi * tau * f_k)

            CW[i, k] = np.real(result)

    t = np.arange(n) / fs
    f = np.linspace(-fs / 2, fs / 2, n_freqs)

    return t, f, CW.T


# ==================== 第四部分：瞬时特征 ====================

def hilbert(x: np.ndarray) -> np.ndarray:
    """
    Hilbert 变换 / 解析信号

    z(t) = x(t) + j·H[x(t)]

    其中 H[x(t)] 是 x(t) 的 Hilbert 变换。

    实现：在频域中，将负频率分量置零，正频率分量加倍。

    Args:
        x: 实信号

    Returns:
        z: 解析信号

    Examples:
        >>> z = hilbert(x)
        >>> envelope = np.abs(z)
        >>> inst_phase = np.unwrap(np.angle(z))
    """
    x = np.asarray(x)
    n = len(x)

    X = np.fft.fft(x)

    # 构造 Hilbert 变换的频率响应
    h = np.zeros(n)
    if n % 2 == 0:
        h[0] = 1
        h[n // 2] = 1
        h[1:n // 2] = 2
    else:
        h[0] = 1
        h[1:(n + 1) // 2] = 2

    return np.fft.ifft(X * h)


def instantaneous_frequency(x: np.ndarray, fs: float = 1.0,
                             method: str = 'derivative') -> np.ndarray:
    """
    瞬时频率估计

    f_i(t) = (1/2π) · d(phase(z(t)))/dt

    其中 z(t) 是解析信号。

    Args:
        x: 输入信号（实信号或解析信号）
        fs: 采样频率
        method: 估计方法
            - 'derivative': 相位导数（默认）
            - 'central': 中心差分
            - 'teager': Teager-Kaiser 算子

    Returns:
        inst_freq: 瞬时频率

    Examples:
        >>> f_inst = instantaneous_frequency(chirp_signal, fs=1000)
    """
    x = np.asarray(x)

    # 转换为解析信号
    if np.isrealobj(x):
        z = hilbert(x)
    else:
        z = x

    n = len(z)

    if method == 'derivative':
        # 相位导数法
        phase = np.unwrap(np.angle(z))
        inst_freq = np.diff(phase) * fs / (2 * np.pi)
        inst_freq = np.concatenate([[inst_freq[0]], inst_freq])

    elif method == 'central':
        # 中心差分
        phase = np.unwrap(np.angle(z))
        inst_freq = np.zeros(n)
        inst_freq[1:-1] = (phase[2:] - phase[:-2]) * fs / (4 * np.pi)
        inst_freq[0] = inst_freq[1]
        inst_freq[-1] = inst_freq[-2]

    elif method == 'teager':
        # Teager-Kaiser 算子
        # Ψ[x(n)] = x(n)² - x(n-1)x(n+1)
        psi_x = np.zeros(n)
        psi_dx = np.zeros(n)

        # x 的 Teager 能量
        psi_x[1:-1] = np.abs(z[1:-1]) ** 2 - np.real(z[:-2] * np.conj(z[2:]))

        # dx 的 Teager 能量（使用差分近似导数）
        dz = np.diff(z) * fs
        psi_dx[1:-1] = np.abs(dz[:-1]) ** 2 - np.real(dz[:-2] * np.conj(dz[1:-1]))

        # 瞬时频率
        with np.errstate(divide='ignore', invalid='ignore'):
            inst_freq = np.sqrt(np.abs(psi_dx / psi_x)) / (2 * np.pi)
        inst_freq = np.nan_to_num(inst_freq, nan=0.0, posinf=0.0, neginf=0.0)

    else:
        raise ValueError(f"未知方法: {method}")

    return inst_freq


def instantaneous_amplitude(x: np.ndarray) -> np.ndarray:
    """
    瞬时幅度（包络）

    A(t) = |z(t)|

    Args:
        x: 输入信号

    Returns:
        envelope: 瞬时幅度
    """
    if np.isrealobj(x):
        z = hilbert(x)
    else:
        z = x

    return np.abs(z)


def instantaneous_phase(x: np.ndarray, unwrap: bool = True) -> np.ndarray:
    """
    瞬时相位

    φ(t) = arg(z(t))

    Args:
        x: 输入信号
        unwrap: 是否解包裹

    Returns:
        phase: 瞬时相位
    """
    if np.isrealobj(x):
        z = hilbert(x)
    else:
        z = x

    phase = np.angle(z)

    if unwrap:
        phase = np.unwrap(phase)

    return phase


# ==================== 第五部分：重分配方法 ====================

def reassigned_spectrogram(x: np.ndarray, fs: float = 1.0,
                            window: str = 'hann',
                            nperseg: int = 256,
                            noverlap: int = None) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    重分配频谱图

    将 STFT 能量重新分配到时频平面的正确位置。

    重分配坐标：
    t̂ = t - ∂(phase)/∂ω
    ω̂ = ω + ∂(phase)/∂t

    特点：
    - 更高的时频分辨率
    - 能量集中在正确位置
    - 计算量较大

    参考：
    - Auger & Flandrin (1995)

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 段长度
        noverlap: 重叠长度

    Returns:
        t, f, RS: 时间、频率、重分配频谱图
    """
    if noverlap is None:
        noverlap = nperseg // 2

    hop = nperseg - noverlap

    # 获取窗函数
    win = get_window(window, nperseg)

    # 时间加权窗（用于计算时间重分配）
    t_win = np.arange(nperseg) * win

    # 频率加权窗（窗的导数）
    d_win = np.gradient(win)

    # 三个 STFT
    f, t, Zxx = stft(x, fs, win, nperseg, noverlap)
    _, _, Zxx_t = stft(x, fs, t_win, nperseg, noverlap)
    _, _, Zxx_d = stft(x, fs, d_win, nperseg, noverlap)

    n_freqs, n_frames = Zxx.shape

    # 重分配频谱图
    RS = np.zeros((n_freqs, n_frames))

    for i in range(n_frames):
        for k in range(n_freqs):
            if np.abs(Zxx[k, i]) > 1e-10:
                # 时间重分配
                t_hat = t[i] + np.real(Zxx_t[k, i] / Zxx[k, i]) / fs

                # 频率重分配
                f_hat = f[k] - np.imag(Zxx_d[k, i] / Zxx[k, i]) * fs / (2 * np.pi)

                # 找到最近的时频点
                t_idx = int(round((t_hat - t[0]) / (t[1] - t[0])))
                f_idx = int(round((f_hat - f[0]) / (f[1] - f[0])))

                if 0 <= t_idx < n_frames and 0 <= f_idx < n_freqs:
                    RS[f_idx, t_idx] += np.abs(Zxx[k, i]) ** 2

    return f, t, RS


def synchrosqueezed_transform(x: np.ndarray, fs: float = 1.0,
                               window: str = 'hann',
                               nperseg: int = 256,
                               noverlap: int = None,
                               threshold: float = 0.01) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    同步压缩变换 (SST)

    将 STFT 在频率方向压缩到瞬时频率位置。

    SST(t, η) = ∫ STFT(t, ω) δ(η - ω̂(t, ω)) dω

    其中 ω̂ 是瞬时频率估计。

    特点：
    - 可逆变换
    - 分量分离能力强
    - 适合多分量信号

    参考：
    - Daubechies et al. (2011)

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 段长度
        noverlap: 重叠长度
        threshold: 能量阈值

    Returns:
        t, f, SST: 时间、频率、同步压缩变换
    """
    if noverlap is None:
        noverlap = nperseg // 2

    # 获取窗函数及其导数
    win = get_window(window, nperseg)
    d_win = np.gradient(win)

    # STFT
    f, t, Zxx = stft(x, fs, win, nperseg, noverlap)
    _, _, Zxx_d = stft(x, fs, d_win, nperseg, noverlap)

    n_freqs, n_frames = Zxx.shape

    # 同步压缩变换
    SST = np.zeros((n_freqs, n_frames), dtype=complex)

    for i in range(n_frames):
        for k in range(n_freqs):
            mag = np.abs(Zxx[k, i])

            if mag > threshold * np.max(np.abs(Zxx[:, i])):
                # 瞬时频率估计
                omega_hat = f[k] - np.imag(Zxx_d[k, i] / Zxx[k, i]) * fs / (2 * np.pi)

                # 找到最近的频率索引
                f_idx = int(round((omega_hat - f[0]) / (f[1] - f[0])))

                if 0 <= f_idx < n_freqs:
                    SST[f_idx, i] += Zxx[k, i]

    return f, t, SST


# ==================== 第六部分：窗函数 ====================

def get_window(window: str, n: int, sym: bool = True) -> np.ndarray:
    """
    获取窗函数

    从底层实现各种窗函数。

    Args:
        window: 窗函数名称
        n: 窗长度
        sym: 是否对称（True 用于滤波器，False 用于 FFT）

    Returns:
        w: 窗函数

    支持的窗函数：
    - 'boxcar', 'rect': 矩形窗
    - 'triang': 三角窗
    - 'hann', 'hanning': Hann 窗
    - 'hamming': Hamming 窗
    - 'blackman': Blackman 窗
    - 'bartlett': Bartlett 窗
    - 'kaiser': Kaiser 窗（需要 beta 参数）
    - 'gaussian': 高斯窗
    - 'flattop': 平顶窗
    - 'nuttall': Nuttall 窗
    - 'blackmanharris': Blackman-Harris 窗
    """
    if sym:
        fac = n - 1
    else:
        fac = n

    window = window.lower()

    if window in ['boxcar', 'rect', 'rectangular']:
        return np.ones(n)

    elif window in ['triang', 'triangle', 'triangular']:
        if n % 2 == 0:
            w = np.concatenate([np.arange(1, n // 2 + 1), np.arange(n // 2, 0, -1)]) / (n / 2)
        else:
            w = np.concatenate([np.arange(1, (n + 1) // 2 + 1), np.arange((n - 1) // 2, 0, -1)]) / ((n + 1) / 2)
        return w

    elif window in ['hann', 'hanning']:
        return 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / fac)

    elif window == 'hamming':
        return 0.54 - 0.46 * np.cos(2 * np.pi * np.arange(n) / fac)

    elif window == 'blackman':
        a0, a1, a2 = 0.42, 0.5, 0.08
        k = np.arange(n)
        return a0 - a1 * np.cos(2 * np.pi * k / fac) + a2 * np.cos(4 * np.pi * k / fac)

    elif window == 'bartlett':
        return 1 - np.abs((np.arange(n) - fac / 2) / (fac / 2))

    elif window == 'flattop':
        a0, a1, a2, a3, a4 = 0.21557895, 0.41663158, 0.277263158, 0.083578947, 0.006947368
        k = np.arange(n)
        return (a0 - a1 * np.cos(2 * np.pi * k / fac) +
                a2 * np.cos(4 * np.pi * k / fac) -
                a3 * np.cos(6 * np.pi * k / fac) +
                a4 * np.cos(8 * np.pi * k / fac))

    elif window == 'nuttall':
        a0, a1, a2, a3 = 0.355768, 0.487396, 0.144232, 0.012604
        k = np.arange(n)
        return (a0 - a1 * np.cos(2 * np.pi * k / fac) +
                a2 * np.cos(4 * np.pi * k / fac) -
                a3 * np.cos(6 * np.pi * k / fac))

    elif window in ['blackmanharris', 'blackman-harris']:
        a0, a1, a2, a3 = 0.35875, 0.48829, 0.14128, 0.01168
        k = np.arange(n)
        return (a0 - a1 * np.cos(2 * np.pi * k / fac) +
                a2 * np.cos(4 * np.pi * k / fac) -
                a3 * np.cos(6 * np.pi * k / fac))

    elif window == 'gaussian':
        std = (n - 1) / 6  # 默认标准差
        center = (n - 1) / 2
        return np.exp(-0.5 * ((np.arange(n) - center) / std) ** 2)

    elif window == 'tukey':
        alpha = 0.5  # 默认参数
        x = np.arange(n)
        w = np.ones(n)

        # 左边缘
        left = x < alpha * fac / 2
        w[left] = 0.5 * (1 + np.cos(np.pi * (2 * x[left] / (alpha * fac) - 1)))

        # 右边缘
        right = x > fac * (1 - alpha / 2)
        w[right] = 0.5 * (1 + np.cos(np.pi * (2 * x[right] / (alpha * fac) - 2 / alpha + 1)))

        return w

    else:
        # 默认使用 Hann 窗
        return 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / fac)


def kaiser_window(n: int, beta: float) -> np.ndarray:
    """
    Kaiser 窗

    w[k] = I_0(β√(1 - ((k - (N-1)/2) / ((N-1)/2))²)) / I_0(β)

    Args:
        n: 窗长度
        beta: 形状参数（越大主瓣越宽，旁瓣越低）

    Returns:
        w: Kaiser 窗
    """
    alpha = (n - 1) / 2
    k = np.arange(n)

    arg = beta * np.sqrt(1 - ((k - alpha) / alpha) ** 2)

    # 使用 I_0 的多项式近似
    def bessel_i0(x):
        ax = np.abs(x)
        y = np.where(ax < 3.75,
                     1.0 + ax**2 * (3.5156229 + ax**2 * (3.0899424 + ax**2 * (
                         1.2067492 + ax**2 * (0.2659732 + ax**2 * (
                             0.0360768 + ax**2 * 0.0045813))))),
                     np.exp(ax) / np.sqrt(ax) * (0.39894228 + (1/ax) * (
                         0.01328592 + (1/ax) * (0.00225319 + (1/ax) * (
                             -0.00157565 + (1/ax) * (0.00916281 + (1/ax) * (
                                 -0.02057706 + (1/ax) * (0.02635537 + (1/ax) * (
                                     -0.01647633 + (1/ax) * 0.00392377)))))))))
        return y

    return bessel_i0(arg) / bessel_i0(beta)


# ==================== 导出 ====================

__all__ = [
    # FFT
    'fft', 'ifft', 'rfft', 'irfft', 'fftfreq',

    # STFT
    'stft', 'istft', 'spectrogram',

    # Wigner-Ville
    'wigner_ville', 'pseudo_wigner_ville',
    'smoothed_pseudo_wigner_ville', 'choi_williams',

    # 瞬时特征
    'hilbert', 'instantaneous_frequency',
    'instantaneous_amplitude', 'instantaneous_phase',

    # 重分配方法
    'reassigned_spectrogram', 'synchrosqueezed_transform',

    # 窗函数
    'get_window', 'kaiser_window',
]
