"""
HaLa 信号处理 - 经验模态分解 (EMD) 模块

提供完整的模态分解方法：
- EMD (经验模态分解)
- EEMD (集合经验模态分解)
- CEEMDAN (完全自适应噪声集合经验模态分解)
- VMD (变分模态分解)
- 希尔伯特谱分析 (Hilbert Spectral Analysis)
- 瞬时频率/幅度计算

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List


# ============================================================
#  EMD 经验模态分解
# ============================================================

class EMD:
    """
    经验模态分解 (Empirical Mode Decomposition)

    将信号自适应分解为一组固有模态函数 (IMF) 和残差。

    Args:
        max_imfs: 最大 IMF 数量（None 则自动）
        max_siftings: 每个 IMF 的最大筛选次数
        sift_threshold: 筛选停止阈值 (SD 准则)
        extrema_method: 极值点检测方法 ('simple', 'parabol')

    Examples:
        >>> emd = EMD(max_imfs=5)
        >>> imfs, residue = emd(signal)
        >>> reconstructed = np.sum(imfs, axis=0) + residue
    """

    def __init__(self, max_imfs=None, max_siftings=100,
                 sift_threshold=0.2, extrema_method='simple'):
        self.max_imfs = max_imfs
        self.max_siftings = max_siftings
        self.sift_threshold = sift_threshold
        self.extrema_method = extrema_method

    def __call__(self, x):
        return self.decompose(x)

    def decompose(self, x):
        """
        执行 EMD 分解

        Args:
            x: 输入信号 (1D array)

        Returns:
            (imfs, residue): IMF 矩阵 (n_imfs x N) 和残差
        """
        x = np.asarray(x, dtype=float)
        N = len(x)
        residue = x.copy()
        imfs = []

        max_imfs = self.max_imfs or (int(np.log2(N)) + 1)

        for _ in range(max_imfs):
            # 检查残差是否为单调函数
            if self._is_monotonic(residue):
                break

            imf = self._extract_imf(residue)
            if imf is None:
                break

            imfs.append(imf)
            residue = residue - imf

            # 检查残差极值点数
            maxima, minima = self._find_extrema(residue)
            if len(maxima) + len(minima) < 3:
                break

        if len(imfs) == 0:
            return np.array([x]), np.zeros(N)

        return np.array(imfs), residue

    def _extract_imf(self, x):
        """筛选过程提取单个 IMF"""
        h = x.copy()
        N = len(x)

        for _ in range(self.max_siftings):
            maxima, minima = self._find_extrema(h)

            if len(maxima) < 2 or len(minima) < 2:
                return None

            # 构建上下包络
            upper = self._interpolate_envelope(maxima, h[maxima], N)
            lower = self._interpolate_envelope(minima, h[minima], N)

            mean_env = (upper + lower) / 2.0
            h_new = h - mean_env

            # SD 停止准则
            if np.sum(h ** 2) > 1e-15:
                sd = np.sum((h - h_new) ** 2) / np.sum(h ** 2)
                if sd < self.sift_threshold:
                    return h_new

            h = h_new

            # 检查 IMF 条件
            if self._is_imf(h):
                return h

        return h

    def _find_extrema(self, x):
        """查找局部极大值和极小值的索引"""
        N = len(x)
        if N < 3:
            return np.array([], dtype=int), np.array([], dtype=int)

        d = np.diff(x)
        maxima = []
        minima = []

        for i in range(1, N - 1):
            if d[i - 1] > 0 and d[i] < 0:
                maxima.append(i)
            elif d[i - 1] < 0 and d[i] > 0:
                minima.append(i)
            elif d[i - 1] > 0 and d[i] == 0:
                # 平坦区域处理
                j = i + 1
                while j < N - 1 and d[j] == 0:
                    j += 1
                if j < N - 1 and d[j] < 0:
                    maxima.append((i + j) // 2)
            elif d[i - 1] < 0 and d[i] == 0:
                j = i + 1
                while j < N - 1 and d[j] == 0:
                    j += 1
                if j < N - 1 and d[j] > 0:
                    minima.append((i + j) // 2)

        return np.array(maxima, dtype=int), np.array(minima, dtype=int)

    def _interpolate_envelope(self, indices, values, N):
        """三次样条插值构建包络"""
        if len(indices) < 2:
            return np.full(N, np.mean(values))

        # 边界延拓
        t = np.arange(N)
        xi = np.concatenate([[0], indices, [N - 1]])
        yi = np.concatenate([[values[0]], values, [values[-1]]])

        # 使用分段三次 Hermite 插值
        return _cubic_interp(xi, yi, t)

    def _is_imf(self, h):
        """检查是否满足 IMF 条件"""
        maxima, minima = self._find_extrema(h)
        n_extrema = len(maxima) + len(minima)

        # 过零点数
        zero_crossings = np.sum(np.diff(np.sign(h)) != 0)

        # IMF 条件: 极值点数与过零点数之差不超过 1
        return abs(n_extrema - zero_crossings) <= 1

    def _is_monotonic(self, x):
        """检查信号是否单调"""
        d = np.diff(x)
        return np.all(d >= 0) or np.all(d <= 0)


# ============================================================
#  EEMD 集合经验模态分解
# ============================================================

class EEMD:
    """
    集合经验模态分解 (Ensemble EMD)

    通过添加白噪声并多次 EMD 分解取平均，解决模态混叠问题。

    Args:
        n_ensembles: 集合次数
        noise_amplitude: 添加噪声的标准差（相对于信号标准差）
        max_imfs: 最大 IMF 数量
        max_siftings: 每个 IMF 的最大筛选次数

    Examples:
        >>> eemd = EEMD(n_ensembles=100, noise_amplitude=0.2)
        >>> imfs, residue = eemd(signal)
    """

    def __init__(self, n_ensembles=100, noise_amplitude=0.2,
                 max_imfs=None, max_siftings=100):
        self.n_ensembles = n_ensembles
        self.noise_amplitude = noise_amplitude
        self.max_imfs = max_imfs
        self.max_siftings = max_siftings

    def __call__(self, x):
        return self.decompose(x)

    def decompose(self, x):
        """
        执行 EEMD 分解

        Args:
            x: 输入信号

        Returns:
            (imfs, residue): 平均后的 IMF 和残差
        """
        x = np.asarray(x, dtype=float)
        N = len(x)
        sigma = np.std(x) * self.noise_amplitude

        emd = EMD(max_imfs=self.max_imfs, max_siftings=self.max_siftings)

        all_imfs = []
        max_n_imfs = 0

        for _ in range(self.n_ensembles):
            noise = sigma * np.random.randn(N)
            x_noisy = x + noise

            imfs, _ = emd.decompose(x_noisy)
            all_imfs.append(imfs)
            max_n_imfs = max(max_n_imfs, len(imfs))

        # 对齐并平均
        avg_imfs = np.zeros((max_n_imfs, N))
        counts = np.zeros(max_n_imfs)

        for imfs in all_imfs:
            for i, imf in enumerate(imfs):
                avg_imfs[i] += imf
                counts[i] += 1

        for i in range(max_n_imfs):
            if counts[i] > 0:
                avg_imfs[i] /= counts[i]

        residue = x - np.sum(avg_imfs, axis=0)
        return avg_imfs, residue


# ============================================================
#  CEEMDAN
# ============================================================

class CEEMDAN:
    """
    完全自适应噪声集合经验模态分解 (CEEMDAN)

    改进的 EEMD，在每个分解阶段自适应添加噪声。

    Args:
        n_ensembles: 集合次数
        noise_amplitude: 噪声幅度系数
        max_imfs: 最大 IMF 数量
        max_siftings: 最大筛选次数

    Examples:
        >>> ceemdan = CEEMDAN(n_ensembles=50)
        >>> imfs, residue = ceemdan(signal)
    """

    def __init__(self, n_ensembles=100, noise_amplitude=0.2,
                 max_imfs=None, max_siftings=100):
        self.n_ensembles = n_ensembles
        self.noise_amplitude = noise_amplitude
        self.max_imfs = max_imfs
        self.max_siftings = max_siftings

    def __call__(self, x):
        return self.decompose(x)

    def decompose(self, x):
        """
        执行 CEEMDAN 分解

        Args:
            x: 输入信号

        Returns:
            (imfs, residue)
        """
        x = np.asarray(x, dtype=float)
        N = len(x)
        sigma = np.std(x) * self.noise_amplitude

        emd = EMD(max_imfs=1, max_siftings=self.max_siftings)
        max_imfs = self.max_imfs or (int(np.log2(N)) + 1)

        imfs = []
        residue = x.copy()

        for k in range(max_imfs):
            # 对残差加噪声分解
            imf_ensemble = np.zeros(N)
            valid_count = 0

            for _ in range(self.n_ensembles):
                noise = sigma * np.random.randn(N) / (k + 1)
                trial_imfs, _ = emd.decompose(residue + noise)
                if len(trial_imfs) > 0:
                    imf_ensemble += trial_imfs[0]
                    valid_count += 1

            if valid_count == 0:
                break

            imf_k = imf_ensemble / valid_count
            imfs.append(imf_k)
            residue = residue - imf_k

            # 检查残差
            emd_check = EMD(max_imfs=1)
            maxima, minima = emd_check._find_extrema(residue)
            if len(maxima) + len(minima) < 3:
                break

        return np.array(imfs) if imfs else np.array([x]), residue


# ============================================================
#  VMD 变分模态分解
# ============================================================

def vmd(x, K=3, alpha=2000, tau=0, tol=1e-7, max_iter=500):
    """
    变分模态分解 (Variational Mode Decomposition)

    将信号分解为 K 个带限固有模态函数 (BIMF)。

    Args:
        x: 输入信号 (1D array)
        K: 模态数量
        alpha: 带宽约束参数（越大带宽越窄）
        tau: 噪声容忍度（0 = 精确重构）
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (u, omega, converged):
            u: 分解的模态 (K x N)
            omega: 各模态中心频率 (K,)
            converged: 是否收敛

    Examples:
        >>> u, omega, _ = vmd(signal, K=4, alpha=2000)
        >>> reconstructed = np.sum(u, axis=0)
    """
    x = np.asarray(x, dtype=float)
    N = len(x)

    # 镜像延拓
    T = N
    f_mirror = np.concatenate([x[:N // 2][::-1], x, x[N // 2:][::-1]])
    f = f_mirror
    T_ext = len(f)

    # 频域
    freqs = np.arange(T_ext) / T_ext - 0.5

    # FFT
    f_hat = np.fft.fftshift(np.fft.fft(f))

    # 初始化
    u_hat = np.zeros((K, T_ext), dtype=complex)
    omega = np.zeros((K, max_iter))

    # 初始中心频率均匀分布
    for k in range(K):
        omega[k, 0] = (0.5 / K) * k

    lambda_hat = np.zeros(T_ext, dtype=complex)

    # 迭代
    converged = False
    n_iter = 0

    for n in range(max_iter):
        n_iter = n + 1
        u_hat_old = u_hat.copy()

        # 更新每个模态
        for k in range(K):
            # 其他模态之和
            sum_others = np.sum(u_hat, axis=0) - u_hat[k]

            # 更新 u_hat_k
            numerator = f_hat - sum_others + lambda_hat / 2
            denominator = 1 + alpha * (freqs - omega[k, n]) ** 2
            u_hat[k] = numerator / denominator

            # 更新中心频率
            freq_sq = np.abs(freqs)
            power = np.abs(u_hat[k]) ** 2
            total_power = np.sum(power)
            if total_power > 1e-15:
                if n + 1 < max_iter:
                    omega[k, n + 1] = np.sum(freq_sq * power) / total_power

        # 更新拉格朗日乘子
        lambda_hat = lambda_hat + tau * (f_hat - np.sum(u_hat, axis=0))

        # 收敛检查
        eps = 0.0
        for k in range(K):
            eps += np.sum(np.abs(u_hat[k] - u_hat_old[k]) ** 2)
        eps /= T_ext

        if eps < tol:
            converged = True
            break

    # 逆 FFT 恢复时域信号
    u = np.zeros((K, T_ext))
    for k in range(K):
        u[k] = np.real(np.fft.ifft(np.fft.ifftshift(u_hat[k])))

    # 去除镜像延拓
    u = u[:, N // 2: N // 2 + N]

    # 最终中心频率
    final_omega = omega[:, min(n_iter, max_iter - 1)]

    return u, final_omega, converged


# ============================================================
#  希尔伯特谱分析
# ============================================================

def hilbert_spectrum(imfs, fs=1.0):
    """
    希尔伯特谱分析

    对每个 IMF 计算瞬时频率和瞬时幅度。

    Args:
        imfs: IMF 矩阵 (n_imfs x N) 或 list of 1D arrays
        fs: 采样率 (Hz)

    Returns:
        dict:
            - inst_freq: 瞬时频率 (n_imfs x N) (Hz)
            - inst_amp: 瞬时幅度 (n_imfs x N)
            - inst_phase: 瞬时相位 (n_imfs x N) (rad)

    Examples:
        >>> emd = EMD()
        >>> imfs, _ = emd(signal)
        >>> hs = hilbert_spectrum(imfs, fs=1000)
    """
    imfs = np.atleast_2d(np.asarray(imfs, dtype=float))
    n_imfs, N = imfs.shape

    inst_freq = np.zeros((n_imfs, N))
    inst_amp = np.zeros((n_imfs, N))
    inst_phase = np.zeros((n_imfs, N))

    for i in range(n_imfs):
        analytic = _analytic_signal(imfs[i])
        inst_amp[i] = np.abs(analytic)
        phase = np.unwrap(np.angle(analytic))
        inst_phase[i] = phase

        # 瞬时频率 = d(phase)/dt / (2*pi)
        inst_freq[i, :-1] = np.diff(phase) / (2 * np.pi) * fs
        inst_freq[i, -1] = inst_freq[i, -2]

        # 限制频率范围
        inst_freq[i] = np.clip(inst_freq[i], 0, fs / 2)

    return {
        'inst_freq': inst_freq,
        'inst_amp': inst_amp,
        'inst_phase': inst_phase,
    }


def instantaneous_frequency(x, fs=1.0):
    """
    计算信号的瞬时频率

    Args:
        x: 输入信号
        fs: 采样率

    Returns:
        瞬时频率数组 (Hz)
    """
    x = np.asarray(x, dtype=float)
    analytic = _analytic_signal(x)
    phase = np.unwrap(np.angle(analytic))
    freq = np.zeros(len(x))
    freq[:-1] = np.diff(phase) / (2 * np.pi) * fs
    freq[-1] = freq[-2]
    return np.clip(freq, 0, fs / 2)


def instantaneous_amplitude(x):
    """
    计算信号的瞬时幅度（包络）

    Args:
        x: 输入信号

    Returns:
        瞬时幅度数组
    """
    x = np.asarray(x, dtype=float)
    analytic = _analytic_signal(x)
    return np.abs(analytic)


# ============================================================
#  希尔伯特-黄变换 (HHT)
# ============================================================

def hht(x, fs=1.0, max_imfs=None, n_freq_bins=128):
    """
    希尔伯特-黄变换 (Hilbert-Huang Transform)

    EMD + 希尔伯特谱分析的完整流程。

    Args:
        x: 输入信号
        fs: 采样率
        max_imfs: 最大 IMF 数量
        n_freq_bins: 频率分箱数

    Returns:
        dict:
            - imfs: IMF 矩阵
            - residue: 残差
            - time: 时间轴
            - freq_bins: 频率轴
            - energy: 时频能量分布 (n_freq_bins x N)
            - marginal_spectrum: 边际谱

    Examples:
        >>> result = hht(signal, fs=1000)
    """
    x = np.asarray(x, dtype=float)
    N = len(x)

    emd = EMD(max_imfs=max_imfs)
    imfs, residue = emd.decompose(x)

    hs = hilbert_spectrum(imfs, fs)

    time = np.arange(N) / fs
    freq_bins = np.linspace(0, fs / 2, n_freq_bins)

    # 构建时频能量分布
    energy = np.zeros((n_freq_bins, N))
    df = freq_bins[1] - freq_bins[0] if n_freq_bins > 1 else fs / 2

    for i in range(len(imfs)):
        for t in range(N):
            f = hs['inst_freq'][i, t]
            a = hs['inst_amp'][i, t]
            bin_idx = int(f / df)
            bin_idx = min(bin_idx, n_freq_bins - 1)
            energy[bin_idx, t] += a ** 2

    # 边际谱
    marginal = np.sum(energy, axis=1)

    return {
        'imfs': imfs,
        'residue': residue,
        'time': time,
        'freq_bins': freq_bins,
        'energy': energy,
        'marginal_spectrum': marginal,
    }


# ============================================================
#  内部工具
# ============================================================

def _analytic_signal(x):
    """构造解析信号（希尔伯特变换）"""
    N = len(x)
    X = np.fft.fft(x)
    H = np.zeros(N)
    if N % 2 == 0:
        H[0] = 1
        H[1:N // 2] = 2
        H[N // 2] = 1
    else:
        H[0] = 1
        H[1:(N + 1) // 2] = 2
    return np.fft.ifft(X * H)


def _cubic_interp(xi, yi, x):
    """
    分段三次插值（自然边界条件）

    纯 NumPy 实现，替代 scipy.interpolate.CubicSpline。
    """
    xi = np.asarray(xi, dtype=float)
    yi = np.asarray(yi, dtype=float)
    x = np.asarray(x, dtype=float)

    n = len(xi)
    if n < 2:
        return np.full_like(x, yi[0] if n > 0 else 0.0)

    if n == 2:
        # 线性插值
        slope = (yi[1] - yi[0]) / (xi[1] - xi[0] + 1e-15)
        return yi[0] + slope * (x - xi[0])

    # 构建三对角系统求解三次样条系数
    h = np.diff(xi)
    h = np.maximum(h, 1e-15)

    # 右端项
    alpha = np.zeros(n)
    for i in range(1, n - 1):
        alpha[i] = (3.0 / h[i] * (yi[i + 1] - yi[i]) -
                     3.0 / h[i - 1] * (yi[i] - yi[i - 1]))

    # 追赶法求解
    l = np.ones(n)
    mu = np.zeros(n)
    z = np.zeros(n)

    for i in range(1, n - 1):
        l[i] = 2 * (xi[i + 1] - xi[i - 1]) - h[i - 1] * mu[i - 1]
        if abs(l[i]) < 1e-15:
            l[i] = 1e-15
        mu[i] = h[i] / l[i]
        z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i]

    c = np.zeros(n)
    b = np.zeros(n)
    d = np.zeros(n)

    for j in range(n - 2, -1, -1):
        c[j] = z[j] - mu[j] * c[j + 1]
        b[j] = (yi[j + 1] - yi[j]) / h[j] - h[j] * (c[j + 1] + 2 * c[j]) / 3
        d[j] = (c[j + 1] - c[j]) / (3 * h[j])

    # 求值
    result = np.zeros_like(x)
    for i in range(len(x)):
        # 找到区间
        idx = np.searchsorted(xi, x[i]) - 1
        idx = np.clip(idx, 0, n - 2)
        dx = x[i] - xi[idx]
        result[i] = yi[idx] + b[idx] * dx + c[idx] * dx ** 2 + d[idx] * dx ** 3

    return result


__all__ = [
    'EMD', 'EEMD', 'CEEMDAN',
    'vmd',
    'hilbert_spectrum',
    'instantaneous_frequency',
    'instantaneous_amplitude',
    'hht',
]
