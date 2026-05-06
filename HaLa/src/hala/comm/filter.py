"""
HaLa 通信系统 - 脉冲成形滤波器模块

提供脉冲成形和匹配滤波功能：
- 升余弦 (Raised Cosine) 滤波器
- 根升余弦 (Root Raised Cosine) 滤波器
- 高斯滤波器 (GMSK)
- 匹配滤波
- 上/下采样
- 脉冲成形

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Tuple


# ============================================================
#  升余弦滤波器
# ============================================================

def rcosfilter(N: int, alpha: float, Ts: float,
               Fs: float) -> Tuple[np.ndarray, np.ndarray]:
    """
    升余弦滤波器

    Args:
        N: 滤波器长度（采样点数）
        alpha: 滚降因子 (0 <= alpha <= 1)
        Ts: 符号周期
        Fs: 采样频率

    Returns:
        (time, h) 时间向量和滤波器系数

    Examples:
        >>> t, h = rcosfilter(101, 0.35, 1e-6, 10e6)
    """
    T_delta = 1 / Fs
    time = np.arange(-N // 2, N // 2 + 1) * T_delta

    h = np.zeros(len(time))

    for i, t in enumerate(time):
        if abs(t) < 1e-15:
            h[i] = 1.0
        elif alpha != 0 and abs(abs(t) - Ts / (2 * alpha)) < 1e-15:
            h[i] = (np.pi / 4) * np.sinc(1 / (2 * alpha))
        else:
            denom = 1 - (2 * alpha * t / Ts) ** 2
            if abs(denom) < 1e-10:
                h[i] = (np.pi / 4) * np.sinc(1 / (2 * alpha))
            else:
                h[i] = np.sinc(t / Ts) * np.cos(np.pi * alpha * t / Ts) / denom

    # 归一化
    energy = np.sqrt(np.sum(h ** 2))
    if energy > 1e-15:
        h = h / energy

    return time, h


# ============================================================
#  根升余弦滤波器
# ============================================================

def rrcosfilter(N: int, alpha: float, Ts: float,
                Fs: float) -> Tuple[np.ndarray, np.ndarray]:
    """
    根升余弦滤波器

    Args:
        N: 滤波器长度
        alpha: 滚降因子
        Ts: 符号周期
        Fs: 采样频率

    Returns:
        (time, h) 时间向量和滤波器系数

    Examples:
        >>> t, h = rrcosfilter(101, 0.35, 1e-6, 10e6)
    """
    T_delta = 1 / Fs
    time = np.arange(-N // 2, N // 2 + 1) * T_delta

    h = np.zeros(len(time))

    for i, t in enumerate(time):
        t_norm = t / Ts

        if abs(t) < 1e-15:
            h[i] = 1 + alpha * (4 / np.pi - 1)
        elif alpha != 0 and abs(abs(t) - Ts / (4 * alpha)) < 1e-15:
            h[i] = (alpha / np.sqrt(2)) * (
                (1 + 2 / np.pi) * np.sin(np.pi / (4 * alpha)) +
                (1 - 2 / np.pi) * np.cos(np.pi / (4 * alpha))
            )
        else:
            denom = np.pi * t_norm * (1 - (4 * alpha * t_norm) ** 2)
            if abs(denom) < 1e-10:
                h[i] = (alpha / np.sqrt(2)) * (
                    (1 + 2 / np.pi) * np.sin(np.pi / (4 * alpha)) +
                    (1 - 2 / np.pi) * np.cos(np.pi / (4 * alpha))
                )
            else:
                num = (np.sin(np.pi * t_norm * (1 - alpha)) +
                       4 * alpha * t_norm * np.cos(np.pi * t_norm * (1 + alpha)))
                h[i] = num / denom

    energy = np.sqrt(np.sum(h ** 2))
    if energy > 1e-15:
        h = h / energy

    return time, h


# ============================================================
#  高斯滤波器
# ============================================================

def gaussian_filter(N: int, BT: float, Ts: float,
                    Fs: float) -> Tuple[np.ndarray, np.ndarray]:
    """
    高斯滤波器（用于 GMSK）

    Args:
        N: 滤波器长度
        BT: 带宽时间积
        Ts: 符号周期
        Fs: 采样频率

    Returns:
        (time, h) 时间向量和滤波器系数
    """
    T_delta = 1 / Fs
    time = np.arange(-N // 2, N // 2 + 1) * T_delta

    alpha = np.sqrt(np.log(2) / 2) / (BT * Ts)
    h = np.sqrt(np.pi) / alpha * np.exp(-(np.pi * time / alpha) ** 2)

    # 归一化（面积为 1）
    total = np.sum(h)
    if abs(total) > 1e-15:
        h = h / total

    return time, h


# ============================================================
#  匹配滤波
# ============================================================

def matched_filter(signal: np.ndarray, template: np.ndarray) -> np.ndarray:
    """
    匹配滤波

    Args:
        signal: 输入信号
        template: 匹配模板

    Returns:
        滤波后的信号
    """
    h = np.conj(template[::-1])
    return np.convolve(signal, h, mode='same')


# ============================================================
#  上/下采样
# ============================================================

def upsample(signal: np.ndarray, factor: int) -> np.ndarray:
    """
    上采样（零插值）

    Args:
        signal: 输入信号
        factor: 上采样因子

    Returns:
        上采样后的信号
    """
    n = len(signal)
    upsampled = np.zeros(n * factor, dtype=signal.dtype)
    upsampled[::factor] = signal
    return upsampled


def downsample(signal: np.ndarray, factor: int,
               offset: int = 0) -> np.ndarray:
    """
    下采样

    Args:
        signal: 输入信号
        factor: 下采样因子
        offset: 起始偏移

    Returns:
        下采样后的信号
    """
    return signal[offset::factor]


# ============================================================
#  脉冲成形
# ============================================================

def pulse_shape(symbols: np.ndarray, samples_per_symbol: int,
                filter_type: str = 'rrc', alpha: float = 0.35,
                span: int = 10) -> np.ndarray:
    """
    脉冲成形

    Args:
        symbols: 调制符号
        samples_per_symbol: 每符号采样数
        filter_type: 'rrc', 'rc', 'gaussian'
        alpha: 滚降因子或 BT 积
        span: 滤波器跨度（符号数）

    Returns:
        脉冲成形后的信号
    """
    upsampled = upsample(symbols, samples_per_symbol)

    N = span * samples_per_symbol
    Ts = 1.0
    Fs = float(samples_per_symbol)

    if filter_type == 'rrc':
        _, h = rrcosfilter(N, alpha, Ts, Fs)
    elif filter_type == 'rc':
        _, h = rcosfilter(N, alpha, Ts, Fs)
    elif filter_type == 'gaussian':
        _, h = gaussian_filter(N, alpha, Ts, Fs)
    else:
        raise ValueError(f"未知滤波器类型: {filter_type}")

    return np.convolve(upsampled, h, mode='same')


__all__ = [
    'rcosfilter', 'rrcosfilter', 'gaussian_filter',
    'matched_filter',
    'upsample', 'downsample',
    'pulse_shape',
]
