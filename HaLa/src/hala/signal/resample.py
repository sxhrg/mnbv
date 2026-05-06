"""
HaLa 信号处理 - 重采样

提供信号重采样、抽取、插值等功能。
使用 numpy 自主实现，不依赖 scipy。
"""

import numpy as np
from typing import Union, Optional


def resample(x, num: int, t=None, axis: int = 0, window=None, domain: str = 'time'):
    """
    使用傅里叶方法重采样信号

    参数
    ----
    x : array_like
        输入信号
    num : int
        目标样本数
    t : array_like, optional
        原始时间数组
    axis : int
        重采样轴
    window : array_like, optional
        窗函数
    domain : str
        域: 'time' 或 'freq'

    返回
    ----
    y : ndarray
        重采样后的信号
    t_new : ndarray (如果提供 t)
        新的时间数组

    示例
    ----
    >>> # 从 1000 个样本重采样到 500 个
    >>> y = resample(x, 500)
    >>> # 带时间数组
    >>> y, t_new = resample(x, 500, t=t)
    """
    x = np.asarray(x)
    N = x.shape[axis]

    if domain == 'time':
        # FFT 重采样
        X = np.fft.rfft(x, axis=axis)

        # 在频域中截断或零填充
        new_len = num // 2 + 1
        old_len = X.shape[axis]

        if new_len < old_len:
            # 截断高频
            slices = [slice(None)] * x.ndim
            slices[axis] = slice(0, new_len)
            X_new = X[tuple(slices)]
        else:
            # 零填充
            new_shape = list(X.shape)
            new_shape[axis] = new_len
            X_new = np.zeros(new_shape, dtype=X.dtype)
            slices = [slice(None)] * x.ndim
            slices[axis] = slice(0, old_len)
            X_new[tuple(slices)] = X[tuple(slices)]

        y = np.fft.irfft(X_new, n=num, axis=axis)
        y *= num / N  # 缩放

    else:
        # 频域输入
        y = np.fft.irfft(x, n=num, axis=axis)

    if t is not None:
        t = np.asarray(t)
        t_new = np.linspace(t[0], t[-1], num, endpoint=False)
        return y, t_new

    return y


def resample_poly(x, up: int, down: int, axis: int = 0, window=('kaiser', 5.0),
                  padtype: str = 'constant', cval=None):
    """
    使用多相滤波器重采样信号

    参数
    ----
    x : array_like
        输入信号
    up : int
        上采样因子
    down : int
        下采样因子
    axis : int
        重采样轴
    window : array_like or tuple
        FIR 滤波器窗函数
    padtype : str
        填充类型
    cval : float, optional
        常数填充值

    返回
    ----
    y : ndarray
        重采样后的信号

    示例
    ----
    >>> # 从 48kHz 重采样到 44.1kHz (比例 147:160)
    >>> y = resample_poly(x, 147, 160)
    """
    x = np.asarray(x)
    from math import gcd
    g = gcd(up, down)
    up //= g
    down //= g

    if up == 1 and down == 1:
        return x.copy()

    # 设计抗混叠滤波器
    max_rate = max(up, down)
    fc = 1.0 / (2.0 * max_rate)
    n_taps = 2 * max_rate * 10 + 1

    # 设计 FIR 低通滤波器
    h = _firwin_lowpass(n_taps, fc)
    h *= up  # 补偿上采样增益

    # 上采样
    y_up = upsample(x, up, axis=axis)

    # 滤波
    if y_up.ndim == 1:
        y_filt = np.convolve(y_up, h, mode='same')
    else:
        # 沿指定轴卷积
        y_filt = np.apply_along_axis(lambda a: np.convolve(a, h, mode='same'), axis, y_up)

    # 下采样
    y = downsample(y_filt, down, axis=axis)

    return y


def _firwin_lowpass(n_taps, fc):
    """设计简单的 FIR 低通滤波器"""
    n = np.arange(n_taps)
    mid = (n_taps - 1) / 2.0
    h = np.sinc(2 * fc * (n - mid))
    # Hamming 窗
    w = 0.54 - 0.46 * np.cos(2 * np.pi * n / (n_taps - 1))
    h *= w
    h /= np.sum(h)
    return h


def decimate(x, q: int, n: int = None, ftype: str = 'iir', axis: int = -1,
             zero_phase: bool = True):
    """
    抽取信号（低通滤波后下采样）

    参数
    ----
    x : array_like
        输入信号
    q : int
        抽取因子
    n : int, optional
        滤波器阶数
    ftype : str
        滤波器类型: 'iir' 或 'fir'
    axis : int
        抽取轴
    zero_phase : bool
        是否使用零相位滤波

    返回
    ----
    y : ndarray
        抽取后的信号

    示例
    ----
    >>> # 将采样率降低 4 倍
    >>> y = decimate(x, 4)
    """
    x = np.asarray(x)

    if n is None:
        if ftype == 'fir':
            n = 30
        else:
            n = 8

    # 使用 FIR 低通滤波器
    fc = 1.0 / (2.0 * q)
    n_taps = 2 * n * q + 1
    h = _firwin_lowpass(n_taps, fc)

    # 滤波
    if x.ndim == 1:
        if zero_phase:
            y = _filtfilt_fir(h, x)
        else:
            y = np.convolve(x, h, mode='same')
    else:
        def filt_func(a):
            if zero_phase:
                return _filtfilt_fir(h, a)
            else:
                return np.convolve(a, h, mode='same')
        y = np.apply_along_axis(filt_func, axis, x)

    # 下采样
    return downsample(y, q, axis=axis)


def _filtfilt_fir(h, x):
    """简单的零相位 FIR 滤波（前向-后向）"""
    y = np.convolve(x, h, mode='same')
    y = np.convolve(y[::-1], h, mode='same')[::-1]
    return y


def upfirdn(h, x, up: int = 1, down: int = 1, axis: int = -1, mode: str = 'constant',
            cval: float = 0):
    """
    上采样、FIR 滤波、下采样

    参数
    ----
    h : array_like
        FIR 滤波器系数
    x : array_like
        输入信号
    up : int
        上采样因子
    down : int
        下采样因子
    axis : int
        处理轴
    mode : str
        边界模式
    cval : float
        常数填充值

    返回
    ----
    y : ndarray
        处理后的信号

    示例
    ----
    >>> h = firwin(32, 0.5)
    >>> y = upfirdn(h, x, up=2, down=1)
    """
    x = np.asarray(x)
    h = np.asarray(h)

    # 上采样
    if up > 1:
        x_up = upsample(x, up, axis=axis)
    else:
        x_up = x

    # FIR 滤波
    if x_up.ndim == 1:
        y = np.convolve(x_up, h, mode='full')
    else:
        y = np.apply_along_axis(lambda a: np.convolve(a, h, mode='full'), axis, x_up)

    # 下采样
    if down > 1:
        y = downsample(y, down, axis=axis)

    return y


# ============ 额外的重采样函数 ============

def upsample(x, factor: int, axis: int = -1):
    """
    上采样（插入零）

    参数
    ----
    x : array_like
        输入信号
    factor : int
        上采样因子
    axis : int
        处理轴

    返回
    ----
    y : ndarray
        上采样后的信号（插入零）

    示例
    ----
    >>> y = upsample(x, 4)  # 在每个样本间插入 3 个零
    """
    x = np.asarray(x)
    shape = list(x.shape)
    shape[axis] *= factor
    y = np.zeros(shape, dtype=x.dtype)

    slices = [slice(None)] * x.ndim
    slices[axis] = slice(None, None, factor)
    y[tuple(slices)] = x

    return y


def downsample(x, factor: int, axis: int = -1, phase: int = 0):
    """
    下采样（直接抽取，不滤波）

    参数
    ----
    x : array_like
        输入信号
    factor : int
        下采样因子
    axis : int
        处理轴
    phase : int
        起始相位

    返回
    ----
    y : ndarray
        下采样后的信号

    示例
    ----
    >>> y = downsample(x, 4)  # 每 4 个样本取 1 个
    """
    x = np.asarray(x)
    slices = [slice(None)] * x.ndim
    slices[axis] = slice(phase, None, factor)
    return x[tuple(slices)]


def interp(x, r: int, axis: int = -1):
    """
    插值（上采样并低通滤波）

    参数
    ----
    x : array_like
        输入信号
    r : int
        插值因子
    axis : int
        处理轴

    返回
    ----
    y : ndarray
        插值后的信号

    示例
    ----
    >>> y = interp(x, 4)  # 4 倍插值
    """
    # 设计低通滤波器
    n_taps = 8 * r + 1
    fc = 1.0 / (2.0 * r)
    h = _firwin_lowpass(n_taps, fc)

    # 上采样并滤波
    y = upfirdn(h * r, x, up=r, down=1, axis=axis)

    # 调整长度
    delay = len(h) // 2
    x_len = np.asarray(x).shape[axis]
    slices = [slice(None)] * y.ndim
    slices[axis] = slice(delay, delay + x_len * r)

    return y[tuple(slices)]


def fractional_delay(x, delay: float, method: str = 'sinc'):
    """
    分数延迟

    参数
    ----
    x : array_like
        输入信号
    delay : float
        延迟量（样本数，可以是小数）
    method : str
        插值方法: 'sinc', 'linear', 'cubic'

    返回
    ----
    y : ndarray
        延迟后的信号
    """
    x = np.asarray(x)
    N = len(x)

    if method == 'linear':
        # 线性插值
        indices = np.arange(N) - delay
        y = np.interp(indices, np.arange(N), x, left=0, right=0)

    elif method == 'cubic':
        # 三次样条插值（自主实现）
        indices = np.arange(N) - delay
        y = _cubic_interp(np.arange(N), x, indices)
        y[indices < 0] = 0
        y[indices >= N] = 0

    else:  # sinc
        # Sinc 插值
        n_taps = 31
        half = n_taps // 2
        n = np.arange(-half, half + 1)
        h = np.sinc(n - (delay % 1)) * np.hamming(n_taps)
        h /= np.sum(h)

        int_delay = int(delay)
        y = np.convolve(x, h, mode='same')
        y = np.roll(y, int_delay)
        if int_delay > 0:
            y[:int_delay] = 0
        elif int_delay < 0:
            y[int_delay:] = 0

    return y


def _cubic_interp(xp, fp, x_new):
    """简单的三次插值"""
    x_new = np.asarray(x_new)
    result = np.zeros_like(x_new)

    for i, xi in enumerate(x_new):
        # 找到最近的点
        idx = np.searchsorted(xp, xi) - 1
        idx = max(1, min(idx, len(xp) - 3))

        # 4 个点
        x0, x1, x2, x3 = xp[idx - 1], xp[idx], xp[idx + 1], xp[idx + 2]
        y0, y1, y2, y3 = fp[idx - 1], fp[idx], fp[idx + 1], fp[idx + 2]

        # Catmull-Rom 插值
        t = (xi - x1) / (x2 - x1) if x2 != x1 else 0
        t2 = t * t
        t3 = t2 * t

        result[i] = 0.5 * (
            (2 * y1) +
            (-y0 + y2) * t +
            (2 * y0 - 5 * y1 + 4 * y2 - y3) * t2 +
            (-y0 + 3 * y1 - 3 * y2 + y3) * t3
        )

    return result
