"""
GPU 加速快速傅里叶变换 (FFT)

提供 GPU 加速的 FFT 运算，包括一维/二维/多维 FFT、
逆变换、实数 FFT 等。自动适配 CuPy/NumPy 后端。

主要功能:
    - 一维: fft, ifft, rfft, irfft
    - 二维: fft2, ifft2, rfft2, irfft2
    - 多维: fftn, ifftn, rfftn, irfftn
    - 频率: fftfreq, rfftfreq, fftshift, ifftshift

使用示例:
    >>> from hala.gpu import fft
    >>> signal = gpu_array([1.0, 0.0, -1.0, 0.0])
    >>> spectrum = fft.fft(signal)
    >>> recovered = fft.ifft(spectrum)
"""

from typing import Optional, Tuple, Union, Sequence
import numpy as np

from .backend import get_backend, get_array_module, GPUBackend
from .array import GPUArray

try:
    import cupy as cp
    CUPY_AVAILABLE = True
except ImportError:
    cp = None
    CUPY_AVAILABLE = False


def _get_xp_and_data(arr):
    """获取数组模块和底层数据"""
    if isinstance(arr, GPUArray):
        return get_array_module(arr.data), arr.data, arr.backend
    xp = get_array_module(arr)
    return xp, arr, get_backend()


# ============================================================
# 一维 FFT
# ============================================================

def fft(a, n=None, axis=-1) -> GPUArray:
    """
    一维离散傅里叶变换。

    参数:
        a: 输入数组
        n: FFT 长度，默认为输入长度
        axis: 计算轴

    返回:
        GPUArray: 频域复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.fft(a_data, n=n, axis=axis), backend=backend)


def ifft(a, n=None, axis=-1) -> GPUArray:
    """
    一维逆离散傅里叶变换。

    参数:
        a: 频域数组
        n: 输出长度
        axis: 计算轴

    返回:
        GPUArray: 时域复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.ifft(a_data, n=n, axis=axis), backend=backend)


def rfft(a, n=None, axis=-1) -> GPUArray:
    """
    实数输入的一维 FFT。

    仅返回正频率部分（利用共轭对称性）。

    参数:
        a: 实数输入数组
        n: FFT 长度
        axis: 计算轴

    返回:
        GPUArray: 正频率复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.rfft(a_data, n=n, axis=axis), backend=backend)


def irfft(a, n=None, axis=-1) -> GPUArray:
    """
    rfft 的逆变换。

    参数:
        a: 正频率复数数组
        n: 输出长度
        axis: 计算轴

    返回:
        GPUArray: 实数时域数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.irfft(a_data, n=n, axis=axis), backend=backend)


# ============================================================
# 二维 FFT
# ============================================================

def fft2(a, s=None, axes=(-2, -1)) -> GPUArray:
    """
    二维离散傅里叶变换。

    参数:
        a: 输入数组
        s: FFT 形状 (n_rows, n_cols)
        axes: 计算轴

    返回:
        GPUArray: 频域复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.fft2(a_data, s=s, axes=axes), backend=backend)


def ifft2(a, s=None, axes=(-2, -1)) -> GPUArray:
    """
    二维逆离散傅里叶变换。

    参数:
        a: 频域数组
        s: 输出形状
        axes: 计算轴

    返回:
        GPUArray: 时域复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.ifft2(a_data, s=s, axes=axes), backend=backend)


def rfft2(a, s=None, axes=(-2, -1)) -> GPUArray:
    """
    实数输入的二维 FFT。

    参数:
        a: 实数输入数组
        s: FFT 形状
        axes: 计算轴

    返回:
        GPUArray: 正频率复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.rfft2(a_data, s=s, axes=axes), backend=backend)


def irfft2(a, s=None, axes=(-2, -1)) -> GPUArray:
    """
    rfft2 的逆变换。

    参数:
        a: 正频率复数数组
        s: 输出形状
        axes: 计算轴

    返回:
        GPUArray: 实数时域数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.irfft2(a_data, s=s, axes=axes), backend=backend)


# ============================================================
# 多维 FFT
# ============================================================

def fftn(a, s=None, axes=None) -> GPUArray:
    """
    N 维离散傅里叶变换。

    参数:
        a: 输入数组
        s: FFT 形状
        axes: 计算轴

    返回:
        GPUArray: 频域复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.fftn(a_data, s=s, axes=axes), backend=backend)


def ifftn(a, s=None, axes=None) -> GPUArray:
    """
    N 维逆离散傅里叶变换。

    参数:
        a: 频域数组
        s: 输出形状
        axes: 计算轴

    返回:
        GPUArray: 时域复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.ifftn(a_data, s=s, axes=axes), backend=backend)


def rfftn(a, s=None, axes=None) -> GPUArray:
    """
    实数输入的 N 维 FFT。

    参数:
        a: 实数输入数组
        s: FFT 形状
        axes: 计算轴

    返回:
        GPUArray: 正频率复数数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.rfftn(a_data, s=s, axes=axes), backend=backend)


def irfftn(a, s=None, axes=None) -> GPUArray:
    """
    rfftn 的逆变换。

    参数:
        a: 正频率复数数组
        s: 输出形状
        axes: 计算轴

    返回:
        GPUArray: 实数时域数组
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.irfftn(a_data, s=s, axes=axes), backend=backend)


# ============================================================
# 频率工具
# ============================================================

def fftfreq(n: int, d: float = 1.0, backend=None) -> GPUArray:
    """
    生成 FFT 频率数组。

    参数:
        n: 窗口长度
        d: 采样间隔
        backend: GPU 后端

    返回:
        GPUArray: 频率数组
    """
    b = backend or get_backend()
    return GPUArray(b.xp.fft.fftfreq(n, d=d), backend=b)


def rfftfreq(n: int, d: float = 1.0, backend=None) -> GPUArray:
    """
    生成实数 FFT 频率数组。

    参数:
        n: 窗口长度
        d: 采样间隔
        backend: GPU 后端

    返回:
        GPUArray: 正频率数组
    """
    b = backend or get_backend()
    return GPUArray(b.xp.fft.rfftfreq(n, d=d), backend=b)


def fftshift(a, axes=None) -> GPUArray:
    """
    将零频分量移到频谱中心。

    参数:
        a: 输入频谱
        axes: 移动轴

    返回:
        GPUArray: 移位后的频谱
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.fftshift(a_data, axes=axes), backend=backend)


def ifftshift(a, axes=None) -> GPUArray:
    """
    fftshift 的逆操作。

    参数:
        a: 移位后的频谱
        axes: 移动轴

    返回:
        GPUArray: 还原后的频谱
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.fft.ifftshift(a_data, axes=axes), backend=backend)


# ============================================================
# 高级功能
# ============================================================

def power_spectrum(a, axis=-1) -> GPUArray:
    """
    计算功率谱密度。

    参数:
        a: 时域信号
        axis: 计算轴

    返回:
        GPUArray: 功率谱
    """
    xp, a_data, backend = _get_xp_and_data(a)
    spectrum = xp.fft.fft(a_data, axis=axis)
    return GPUArray(xp.abs(spectrum) ** 2, backend=backend)


def convolve_fft(a, b) -> GPUArray:
    """
    使用 FFT 计算一维卷积。

    比直接卷积更快，适合长序列。

    参数:
        a: 输入信号
        b: 卷积核

    返回:
        GPUArray: 卷积结果
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    n = len(a_data) + len(b_data) - 1
    fa = xp.fft.fft(a_data, n=n)
    fb = xp.fft.fft(b_data, n=n)
    result = xp.fft.ifft(fa * fb).real
    return GPUArray(result, backend=backend)


def correlate_fft(a, b) -> GPUArray:
    """
    使用 FFT 计算互相关。

    参数:
        a: 输入信号 a
        b: 输入信号 b

    返回:
        GPUArray: 互相关结果
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    n = len(a_data) + len(b_data) - 1
    fa = xp.fft.fft(a_data, n=n)
    fb = xp.fft.fft(b_data, n=n)
    result = xp.fft.ifft(fa * xp.conj(fb)).real
    return GPUArray(result, backend=backend)
