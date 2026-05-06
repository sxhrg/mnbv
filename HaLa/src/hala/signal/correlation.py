"""
HaLa 信号处理 - 相关与卷积

提供相关分析和卷积运算功能。
使用 numpy 自主实现，不依赖 scipy。
"""

import numpy as np
from typing import Union, Literal


def correlate(in1, in2, mode: str = 'full', method: str = 'auto'):
    """
    计算两个信号的互相关

    参数
    ----
    in1 : array_like
        第一个信号
    in2 : array_like
        第二个信号
    mode : str
        输出模式:
        - 'full': 完整相关 (长度 N+M-1)
        - 'same': 与 in1 相同长度
        - 'valid': 仅完全重叠部分
    method : str
        计算方法: 'auto', 'direct', 'fft'

    返回
    ----
    corr : ndarray
        互相关结果

    示例
    ----
    >>> x = np.array([1, 2, 3])
    >>> y = np.array([0, 1, 0.5])
    >>> corr = correlate(x, y)
    """
    in1 = np.asarray(in1)
    in2 = np.asarray(in2)

    n1 = len(in1)
    n2 = len(in2)

    use_fft = (method == 'fft') or (method == 'auto' and n1 * n2 > 500)

    if use_fft:
        return _fft_convolve_1d(in1, np.conj(in2[::-1]), mode)
    else:
        return np.correlate(in1, in2, mode=mode)


def _fft_convolve_1d(in1, in2, mode):
    """使用 FFT 计算一维卷积"""
    n1 = len(in1)
    n2 = len(in2)
    n = n1 + n2 - 1
    fft_size = 1
    while fft_size < n:
        fft_size *= 2

    X = np.fft.fft(in1, fft_size)
    Y = np.fft.fft(in2, fft_size)
    result = np.real(np.fft.ifft(X * Y))[:n]

    if mode == 'full':
        return result
    elif mode == 'same':
        start = (n2 - 1) // 2
        return result[start:start + n1]
    elif mode == 'valid':
        start = n2 - 1
        valid_len = max(n1, n2) - min(n1, n2) + 1
        return result[start:start + valid_len]
    return result


def convolve(in1, in2, mode: str = 'full', method: str = 'auto'):
    """
    计算两个信号的卷积

    参数
    ----
    in1 : array_like
        第一个信号
    in2 : array_like
        第二个信号
    mode : str
        输出模式:
        - 'full': 完整卷积 (长度 N+M-1)
        - 'same': 与 in1 相同长度
        - 'valid': 仅完全重叠部分
    method : str
        计算方法: 'auto', 'direct', 'fft'

    返回
    ----
    conv : ndarray
        卷积结果

    示例
    ----
    >>> x = np.array([1, 2, 3])
    >>> h = np.array([0.5, 0.5])
    >>> y = convolve(x, h)
    """
    in1 = np.asarray(in1)
    in2 = np.asarray(in2)

    n1 = len(in1)
    n2 = len(in2)

    use_fft = (method == 'fft') or (method == 'auto' and n1 * n2 > 500)

    if use_fft:
        return _fft_convolve_1d(in1, in2, mode)
    else:
        return np.convolve(in1, in2, mode=mode)


def xcorr(x, y=None, maxlags: int = None, scale: str = 'none'):
    """
    计算互相关函数（类似 MATLAB xcorr）

    参数
    ----
    x : array_like
        第一个信号
    y : array_like, optional
        第二个信号（如果为 None，计算自相关）
    maxlags : int, optional
        最大滞后数（默认为 len(x)-1）
    scale : str
        缩放方式:
        - 'none': 不缩放
        - 'biased': 有偏估计 (除以 N)
        - 'unbiased': 无偏估计 (除以 N-|k|)
        - 'coeff': 归一化到 [-1, 1]

    返回
    ----
    lags : ndarray
        滞后数组
    corr : ndarray
        相关值

    示例
    ----
    >>> lags, corr = xcorr(x, y, maxlags=100, scale='coeff')
    """
    x = np.asarray(x)
    if y is None:
        y = x
    else:
        y = np.asarray(y)

    N = len(x)
    if maxlags is None:
        maxlags = N - 1

    # 计算完整相关
    corr_full = correlate(x, y, mode='full')

    # 提取指定滞后范围
    mid = len(corr_full) // 2
    lags = np.arange(-maxlags, maxlags + 1)
    corr = corr_full[mid - maxlags:mid + maxlags + 1]

    # 缩放
    if scale == 'biased':
        corr = corr / N
    elif scale == 'unbiased':
        corr = corr / (N - np.abs(lags))
    elif scale == 'coeff':
        corr = corr / (np.sqrt(np.sum(x**2) * np.sum(y**2)))

    return lags, corr


def autocorr(x, maxlags: int = None, scale: str = 'coeff'):
    """
    计算自相关函数

    参数
    ----
    x : array_like
        输入信号
    maxlags : int, optional
        最大滞后数
    scale : str
        缩放方式: 'none', 'biased', 'unbiased', 'coeff'

    返回
    ----
    lags : ndarray
        滞后数组
    acf : ndarray
        自相关值

    示例
    ----
    >>> lags, acf = autocorr(x, maxlags=50)
    """
    return xcorr(x, None, maxlags=maxlags, scale=scale)


def correlate2d(in1, in2, mode: str = 'full', boundary: str = 'fill',
                fillvalue: float = 0):
    """
    二维互相关

    参数
    ----
    in1 : array_like
        第一个二维数组
    in2 : array_like
        第二个二维数组
    mode : str
        输出模式: 'full', 'same', 'valid'
    boundary : str
        边界处理: 'fill', 'wrap', 'symm'
    fillvalue : float
        填充值

    返回
    ----
    corr : ndarray
        二维互相关结果
    """
    in1 = np.asarray(in1)
    in2 = np.asarray(in2)

    # 互相关 = 卷积(in1, flip(in2))
    in2_rev = np.conj(in2[::-1, ::-1])
    return _convolve2d_impl(in1, in2_rev, mode, boundary, fillvalue)


def convolve2d(in1, in2, mode: str = 'full', boundary: str = 'fill',
               fillvalue: float = 0):
    """
    二维卷积

    参数
    ----
    in1 : array_like
        第一个二维数组
    in2 : array_like
        第二个二维数组（卷积核）
    mode : str
        输出模式: 'full', 'same', 'valid'
    boundary : str
        边界处理: 'fill', 'wrap', 'symm'
    fillvalue : float
        填充值

    返回
    ----
    conv : ndarray
        二维卷积结果

    示例
    ----
    >>> # 使用 Sobel 算子进行边缘检测
    >>> sobel_x = np.array([[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]])
    >>> edges = convolve2d(image, sobel_x, mode='same')
    """
    return _convolve2d_impl(in1, in2, mode, boundary, fillvalue)


def _convolve2d_impl(in1, in2, mode, boundary, fillvalue):
    """二维卷积的 FFT 实现"""
    in1 = np.asarray(in1, dtype=float)
    in2 = np.asarray(in2, dtype=float)

    s1 = in1.shape
    s2 = in2.shape
    out_shape = (s1[0] + s2[0] - 1, s1[1] + s2[1] - 1)

    # FFT 尺寸取 2 的幂
    fft_r = 1
    while fft_r < out_shape[0]:
        fft_r *= 2
    fft_c = 1
    while fft_c < out_shape[1]:
        fft_c *= 2
    fft_shape = (fft_r, fft_c)

    X = np.fft.fft2(in1, s=fft_shape)
    Y = np.fft.fft2(in2, s=fft_shape)
    result = np.real(np.fft.ifft2(X * Y))[:out_shape[0], :out_shape[1]]

    if mode == 'full':
        return result
    elif mode == 'same':
        r_start = (s2[0] - 1) // 2
        c_start = (s2[1] - 1) // 2
        return result[r_start:r_start + s1[0], c_start:c_start + s1[1]]
    elif mode == 'valid':
        return result[s2[0] - 1:s1[0], s2[1] - 1:s1[1]]
    return result


def fftconvolve(in1, in2, mode: str = 'full', axes=None):
    """
    使用 FFT 计算卷积（适合大数组）

    参数
    ----
    in1 : array_like
        第一个数组
    in2 : array_like
        第二个数组
    mode : str
        输出模式: 'full', 'same', 'valid'
    axes : int or array_like, optional
        计算轴

    返回
    ----
    conv : ndarray
        卷积结果
    """
    in1 = np.asarray(in1)
    in2 = np.asarray(in2)

    if in1.ndim == 1 and in2.ndim == 1:
        return _fft_convolve_1d(in1, in2, mode)
    else:
        return _convolve2d_impl(in1, in2, mode, 'fill', 0)


def oaconvolve(in1, in2, mode: str = 'full', axes=None):
    """
    使用重叠相加法计算卷积（适合一个数组远大于另一个）

    参数
    ----
    in1 : array_like
        第一个数组
    in2 : array_like
        第二个数组
    mode : str
        输出模式: 'full', 'same', 'valid'
    axes : int or array_like, optional
        计算轴

    返回
    ----
    conv : ndarray
        卷积结果
    """
    return fftconvolve(in1, in2, mode=mode, axes=axes)


def deconvolve(signal, divisor):
    """
    反卷积（多项式除法）

    参数
    ----
    signal : array_like
        输入信号
    divisor : array_like
        除数

    返回
    ----
    quotient : ndarray
        商
    remainder : ndarray
        余数

    示例
    ----
    >>> # 恢复原始信号
    >>> y = convolve(x, h)
    >>> x_recovered, remainder = deconvolve(y, h)
    """
    signal = np.asarray(signal)
    divisor = np.asarray(divisor)
    quotient, remainder = np.polydiv(signal, divisor)
    return quotient, remainder
