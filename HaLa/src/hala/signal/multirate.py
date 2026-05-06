"""
HaLa 信号处理 - 多速率信号处理模块

提供完整的多速率信号处理功能：
- 抽取 (Decimation) 与插值 (Interpolation)
- 有理数重采样
- 多相滤波器组 (Polyphase Filter Bank)
- CIC 滤波器
- 半带滤波器 (Halfband Filter)
- 级联积分梳状滤波器

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List


# ============================================================
#  抽取与插值
# ============================================================

def decimate(x, factor, n_taps=30, ftype='fir'):
    """
    抗混叠抽取（降采样）

    先低通滤波再下采样，防止频谱混叠。

    Args:
        x: 输入信号
        factor: 抽取因子 (整数 >= 2)
        n_taps: 抗混叠滤波器阶数
        ftype: 滤波器类型 ('fir' 或 'iir')

    Returns:
        抽取后的信号

    Examples:
        >>> y = decimate(x, 4)  # 4 倍降采样
        >>> len(y) == len(x) // 4
        True
    """
    x = np.asarray(x, dtype=float)
    factor = int(factor)
    if factor < 2:
        return x.copy()

    # 设计抗混叠低通滤波器
    cutoff = 1.0 / factor
    h = _design_lowpass(cutoff * 0.9, n_taps)

    # 滤波
    y = np.convolve(x, h, mode='same')

    # 下采样
    return y[::factor]


def interpolate(x, factor, n_taps=30):
    """
    插值（上采样）

    先插零再低通滤波，实现带限插值。

    Args:
        x: 输入信号
        factor: 插值因子 (整数 >= 2)
        n_taps: 插值滤波器阶数

    Returns:
        插值后的信号

    Examples:
        >>> y = interpolate(x, 4)  # 4 倍上采样
        >>> len(y) == len(x) * 4
        True
    """
    x = np.asarray(x, dtype=float)
    factor = int(factor)
    if factor < 2:
        return x.copy()

    # 插零
    y = np.zeros(len(x) * factor)
    y[::factor] = x

    # 设计插值滤波器
    cutoff = 1.0 / factor
    h = _design_lowpass(cutoff, n_taps) * factor

    # 滤波
    y = np.convolve(y, h, mode='same')
    return y


def resample_rational(x, up, down, n_taps=64):
    """
    有理数重采样 (up/down)

    Args:
        x: 输入信号
        up: 上采样因子
        down: 下采样因子
        n_taps: 滤波器阶数

    Returns:
        重采样后的信号

    Examples:
        >>> # 44.1kHz -> 48kHz (160/147)
        >>> y = resample_rational(x, 160, 147)
    """
    x = np.asarray(x, dtype=float)
    up = int(up)
    down = int(down)

    # 简化比率
    from math import gcd
    g = gcd(up, down)
    up //= g
    down //= g

    if up == 1 and down == 1:
        return x.copy()

    # 上采样
    y = np.zeros(len(x) * up)
    y[::up] = x

    # 抗混叠滤波
    cutoff = min(1.0 / up, 1.0 / down)
    h = _design_lowpass(cutoff * 0.9, n_taps) * up

    y = np.convolve(y, h, mode='same')

    # 下采样
    return y[::down]


def resample_poly(x, up, down, n_taps=64):
    """
    多相滤波重采样（高效实现）

    Args:
        x: 输入信号
        up: 上采样因子
        down: 下采样因子
        n_taps: 滤波器阶数

    Returns:
        重采样后的信号
    """
    x = np.asarray(x, dtype=float)
    up = int(up)
    down = int(down)

    from math import gcd
    g = gcd(up, down)
    up //= g
    down //= g

    if up == 1 and down == 1:
        return x.copy()

    # 设计原型滤波器
    cutoff = min(1.0 / up, 1.0 / down)
    h = _design_lowpass(cutoff * 0.9, n_taps * up) * up

    # 多相分解
    n_phases = up
    h_padded = np.concatenate([h, np.zeros((-len(h)) % n_phases)])
    h_poly = h_padded.reshape(n_phases, -1, order='F')

    # 多相滤波
    N = len(x)
    out_len = int(np.ceil(N * up / down))
    y = np.zeros(out_len)

    for i in range(out_len):
        # 输出样本 i 对应的输入位置
        n = i * down
        phase = n % up
        k = n // up

        # 多相滤波
        h_phase = h_poly[phase]
        for j in range(len(h_phase)):
            idx = k - j
            if 0 <= idx < N:
                y[i] += h_phase[j] * x[idx]

    return y


# ============================================================
#  多相滤波器组
# ============================================================

class PolyphaseFilterBank:
    """
    多相滤波器组

    用于高效实现均匀滤波器组（分析和综合）。

    Args:
        n_channels: 通道数（子带数）
        n_taps_per_channel: 每个通道的滤波器阶数
        prototype: 原型低通滤波器（None 则自动设计）

    Examples:
        >>> pfb = PolyphaseFilterBank(n_channels=8)
        >>> subbands = pfb.analyze(signal)
        >>> reconstructed = pfb.synthesize(subbands)
    """

    def __init__(self, n_channels: int = 8, n_taps_per_channel: int = 12,
                 prototype: np.ndarray = None):
        self.n_channels = n_channels
        self.n_taps = n_taps_per_channel

        if prototype is None:
            total_taps = n_channels * n_taps_per_channel
            cutoff = 1.0 / n_channels
            self.prototype = _design_lowpass(cutoff, total_taps)
        else:
            self.prototype = np.asarray(prototype, dtype=float)

        # 多相分解
        h = self.prototype
        h_padded = np.concatenate([h, np.zeros((-len(h)) % n_channels)])
        self.h_poly = h_padded.reshape(n_channels, -1, order='F')

    def analyze(self, x: np.ndarray) -> np.ndarray:
        """
        分析滤波器组：将信号分解为子带

        Args:
            x: 输入信号

        Returns:
            子带信号矩阵 (n_channels x n_frames)
        """
        x = np.asarray(x, dtype=float)
        M = self.n_channels
        n_frames = len(x) // M

        subbands = np.zeros((M, n_frames))

        for m in range(M):
            # 多相分量
            x_poly = x[m::M][:n_frames]
            # 滤波
            filtered = np.convolve(x_poly, self.h_poly[m], mode='same')
            subbands[m, :len(filtered)] = filtered[:n_frames]

        # DFT 调制
        for k in range(n_frames):
            subbands[:, k] = np.real(np.fft.fft(subbands[:, k]))

        return subbands

    def synthesize(self, subbands: np.ndarray) -> np.ndarray:
        """
        综合滤波器组：从子带重构信号

        Args:
            subbands: 子带信号矩阵 (n_channels x n_frames)

        Returns:
            重构的信号
        """
        M = self.n_channels
        n_frames = subbands.shape[1]

        # IDFT 调制
        modulated = np.zeros_like(subbands)
        for k in range(n_frames):
            modulated[:, k] = np.real(np.fft.ifft(subbands[:, k])) * M

        # 多相综合
        y = np.zeros(M * n_frames)
        for m in range(M):
            filtered = np.convolve(modulated[m], self.h_poly[m], mode='same')
            y[m::M][:len(filtered)] = filtered[:n_frames]

        return y


# ============================================================
#  CIC 滤波器
# ============================================================

class CICFilter:
    """
    级联积分梳状 (CIC) 滤波器

    无乘法器的高效抽取/插值滤波器，常用于 SDR。

    Args:
        order: CIC 阶数（级联级数）
        decimation: 抽取因子
        mode: 'decimate' 或 'interpolate'

    Examples:
        >>> cic = CICFilter(order=4, decimation=16)
        >>> y = cic.process(x)
    """

    def __init__(self, order: int = 3, decimation: int = 8,
                 mode: str = 'decimate'):
        self.order = order
        self.decimation = decimation
        self.mode = mode

        # 积分器状态
        self.integrators = np.zeros(order)
        # 梳状滤波器状态
        self.combs = np.zeros(order)
        self.comb_delays = [np.zeros(decimation) for _ in range(order)]
        self.comb_idx = [0] * order

    def process(self, x: np.ndarray) -> np.ndarray:
        """处理数据"""
        x = np.asarray(x, dtype=float)

        if self.mode == 'decimate':
            return self._decimate(x)
        else:
            return self._interpolate(x)

    def _decimate(self, x: np.ndarray) -> np.ndarray:
        """CIC 抽取"""
        N = len(x)
        R = self.decimation

        # 积分器级联
        integrated = x.copy()
        for stage in range(self.order):
            temp = np.zeros(N)
            acc = self.integrators[stage]
            for i in range(N):
                acc += integrated[i]
                temp[i] = acc
            self.integrators[stage] = acc
            integrated = temp

        # 下采样
        decimated = integrated[R - 1::R]

        # 梳状滤波器级联
        output = decimated.copy()
        for stage in range(self.order):
            temp = np.zeros(len(output))
            for i in range(len(output)):
                delayed = self.combs[stage]
                self.combs[stage] = output[i]
                temp[i] = output[i] - delayed
            output = temp

        # 增益补偿
        gain = float(R ** self.order)
        return output / gain

    def _interpolate(self, x: np.ndarray) -> np.ndarray:
        """CIC 插值"""
        R = self.decimation

        # 梳状滤波器级联
        output = x.copy()
        for stage in range(self.order):
            temp = np.zeros(len(output))
            for i in range(len(output)):
                delayed = self.combs[stage]
                self.combs[stage] = output[i]
                temp[i] = output[i] - delayed
            output = temp

        # 上采样（插零）
        upsampled = np.zeros(len(output) * R)
        upsampled[::R] = output

        # 积分器级联
        integrated = upsampled.copy()
        for stage in range(self.order):
            temp = np.zeros(len(integrated))
            acc = self.integrators[stage]
            for i in range(len(integrated)):
                acc += integrated[i]
                temp[i] = acc
            self.integrators[stage] = acc
            integrated = temp

        gain = float(R ** self.order)
        return integrated / gain

    def reset(self):
        self.integrators = np.zeros(self.order)
        self.combs = np.zeros(self.order)

    @staticmethod
    def frequency_response(order, decimation, n_points=1024):
        """
        计算 CIC 频率响应

        Args:
            order: CIC 阶数
            decimation: 抽取因子
            n_points: 频率点数

        Returns:
            (freqs, response): 归一化频率和幅度响应 (dB)
        """
        freqs = np.linspace(0, 0.5, n_points)
        R = decimation
        M = 1  # 差分延迟

        H = np.zeros(n_points)
        for i, f in enumerate(freqs):
            if abs(np.sin(np.pi * f)) < 1e-15:
                H[i] = float(R * M)
            else:
                H[i] = abs(
                    np.sin(np.pi * R * M * f) /
                    (np.sin(np.pi * f))
                )
        H = (H / (R * M)) ** order

        H_db = 20 * np.log10(H + 1e-15)
        return freqs, H_db


# ============================================================
#  半带滤波器
# ============================================================

def halfband_filter(n_taps: int = 31) -> np.ndarray:
    """
    设计半带 FIR 滤波器

    半带滤波器的偶数系数（除中心外）为零，
    计算效率约为普通 FIR 的一半。

    Args:
        n_taps: 滤波器阶数（必须为奇数）

    Returns:
        滤波器系数

    Examples:
        >>> h = halfband_filter(31)
        >>> y_low = np.convolve(x, h, 'same')  # 低通
    """
    if n_taps % 2 == 0:
        n_taps += 1

    n = np.arange(n_taps) - (n_taps - 1) / 2
    h = np.sinc(n / 2) / 2

    # 窗函数
    w = 0.54 - 0.46 * np.cos(2 * np.pi * np.arange(n_taps) / (n_taps - 1))
    h = h * w

    # 强制偶数系数为零（除中心点外）
    center = (n_taps - 1) // 2
    for i in range(n_taps):
        if i != center and (i - center) % 2 == 0:
            h[i] = 0.0

    # 归一化
    h[center] = 0.5

    return h


def halfband_decimate(x: np.ndarray, n_taps: int = 31) -> np.ndarray:
    """半带滤波 2 倍抽取"""
    h = halfband_filter(n_taps)
    y = np.convolve(x, h, mode='same')
    return y[::2]


def halfband_interpolate(x: np.ndarray, n_taps: int = 31) -> np.ndarray:
    """半带滤波 2 倍插值"""
    h = halfband_filter(n_taps)
    y = np.zeros(len(x) * 2)
    y[::2] = x
    return np.convolve(y, h * 2, mode='same')


# ============================================================
#  多级抽取/插值
# ============================================================

def multistage_decimate(x, total_factor, max_stage_factor=4, n_taps=30):
    """
    多级抽取

    将大抽取因子分解为多个小因子级联，降低滤波器阶数需求。

    Args:
        x: 输入信号
        total_factor: 总抽取因子
        max_stage_factor: 每级最大抽取因子
        n_taps: 每级滤波器阶数

    Returns:
        抽取后的信号

    Examples:
        >>> y = multistage_decimate(x, 64)  # 64 = 4*4*4
    """
    factors = _factorize(total_factor, max_stage_factor)

    y = np.asarray(x, dtype=float)
    for f in factors:
        y = decimate(y, f, n_taps)

    return y


def multistage_interpolate(x, total_factor, max_stage_factor=4, n_taps=30):
    """
    多级插值

    Args:
        x: 输入信号
        total_factor: 总插值因子
        max_stage_factor: 每级最大插值因子
        n_taps: 每级滤波器阶数

    Returns:
        插值后的信号
    """
    factors = _factorize(total_factor, max_stage_factor)

    y = np.asarray(x, dtype=float)
    for f in reversed(factors):
        y = interpolate(y, f, n_taps)

    return y


# ============================================================
#  内部工具
# ============================================================

def _design_lowpass(cutoff: float, n_taps: int) -> np.ndarray:
    """设计 FIR 低通滤波器（窗函数法）"""
    n = np.arange(n_taps) - (n_taps - 1) / 2.0
    # sinc 滤波器
    h = np.sinc(cutoff * n) * cutoff
    # 汉明窗
    w = 0.54 - 0.46 * np.cos(2 * np.pi * np.arange(n_taps) / (n_taps - 1))
    h = h * w
    # 归一化
    h = h / np.sum(h)
    return h


def _factorize(n: int, max_factor: int) -> List[int]:
    """将整数分解为不超过 max_factor 的因子列表"""
    factors = []
    remaining = n
    while remaining > 1:
        for f in range(min(max_factor, remaining), 1, -1):
            if remaining % f == 0:
                factors.append(f)
                remaining //= f
                break
        else:
            factors.append(remaining)
            break
    return factors if factors else [1]


__all__ = [
    'decimate', 'interpolate',
    'resample_rational', 'resample_poly',
    'PolyphaseFilterBank',
    'CICFilter',
    'halfband_filter', 'halfband_decimate', 'halfband_interpolate',
    'multistage_decimate', 'multistage_interpolate',
]
