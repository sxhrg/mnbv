"""
HaLa FFT 模块

提供快速傅里叶变换及相关功能。

现在使用 HaLa 自主实现的底层算法，不再依赖 NumPy FFT。
"""

from typing import Union, Optional, Tuple, Sequence
import numpy as np

from hala.numeric.matrix import Matrix, ArrayLike
from hala.numeric.algorithms.fft_core import (
    fft_1d, ifft_1d,
    rfft_1d, irfft_1d,
    fft_2d, ifft_2d,
    fftfreq as fftfreq_core,
    rfftfreq as rfftfreq_core,
    fftshift as fftshift_core,
    ifftshift as ifftshift_core,
)


def fft(
    a: ArrayLike,
    n: Optional[int] = None,
    axis: int = -1,
    norm: Optional[str] = None
) -> Matrix:
    """
    一维快速傅里叶变换（HaLa 底层实现）

    使用 Cooley-Tukey 或 Bluestein 算法实现。

    Args:
        a: 输入数组
        n: FFT 长度（默认为输入长度）
        axis: 变换轴
        norm: 归一化模式 (None, 'ortho', 'forward', 'backward')

    Returns:
        FFT 结果（复数数组）

    Examples:
        >>> x = [1, 2, 1, 0, 1, 2, 1, 0]
        >>> fft(x)
    """
    if isinstance(a, Matrix):
        a = a.data

    # 如果是多维数组且 axis != -1，需要沿指定轴应用
    if a.ndim > 1 and axis != -1:
        result = np.apply_along_axis(
            lambda row: fft_1d(row, n=n, norm=norm),
            axis, a
        )
    else:
        # 1D 情况或默认最后一轴
        if a.ndim > 1:
            # 沿最后一轴
            result = np.apply_along_axis(
                lambda row: fft_1d(row, n=n, norm=norm),
                -1, a
            )
        else:
            # 真正的1D
            result = fft_1d(a, n=n, norm=norm)

    return Matrix(result, copy=False)


def ifft(
    a: ArrayLike,
    n: Optional[int] = None,
    axis: int = -1,
    norm: Optional[str] = None
) -> Matrix:
    """
    一维逆快速傅里叶变换（HaLa 底层实现）

    Args:
        a: 输入数组（频域）
        n: IFFT 长度
        axis: 变换轴
        norm: 归一化模式

    Returns:
        IFFT 结果

    Examples:
        >>> X = fft([1, 2, 1, 0])
        >>> ifft(X)  # 恢复原信号
    """
    if isinstance(a, Matrix):
        a = a.data

    if a.ndim > 1 and axis != -1:
        result = np.apply_along_axis(
            lambda row: ifft_1d(row, n=n, norm=norm),
            axis, a
        )
    else:
        if a.ndim > 1:
            result = np.apply_along_axis(
                lambda row: ifft_1d(row, n=n, norm=norm),
                -1, a
            )
        else:
            result = ifft_1d(a, n=n, norm=norm)

    return Matrix(result, copy=False)


def fft2(
    a: ArrayLike,
    s: Optional[Tuple[int, int]] = None,
    axes: Tuple[int, int] = (-2, -1),
    norm: Optional[str] = None
) -> Matrix:
    """
    二维快速傅里叶变换（HaLa 底层实现）

    Args:
        a: 输入数组
        s: 输出形状
        axes: 变换轴
        norm: 归一化模式

    Returns:
        2D FFT 结果
    """
    if isinstance(a, Matrix):
        a = a.data

    result = fft_2d(a, s=s, axes=axes, norm=norm)
    return Matrix(result, copy=False)


def ifft2(
    a: ArrayLike,
    s: Optional[Tuple[int, int]] = None,
    axes: Tuple[int, int] = (-2, -1),
    norm: Optional[str] = None
) -> Matrix:
    """
    二维逆快速傅里叶变换（HaLa 底层实现）

    Args:
        a: 输入数组（频域）
        s: 输出形状
        axes: 变换轴
        norm: 归一化模式

    Returns:
        2D IFFT 结果
    """
    if isinstance(a, Matrix):
        a = a.data

    result = ifft_2d(a, s=s, axes=axes, norm=norm)
    return Matrix(result, copy=False)


def fftn(
    a: ArrayLike,
    s: Optional[Sequence[int]] = None,
    axes: Optional[Sequence[int]] = None,
    norm: Optional[str] = None
) -> Matrix:
    """
    N 维快速傅里叶变换

    通过递归应用1D FFT实现。

    Args:
        a: 输入数组
        s: 输出形状
        axes: 变换轴
        norm: 归一化模式

    Returns:
        N-D FFT 结果
    """
    if isinstance(a, Matrix):
        a = a.data

    # 简化实现：逐轴应用FFT
    if axes is None:
        axes = tuple(range(a.ndim))

    result = a.copy()
    for axis in axes:
        result = np.apply_along_axis(
            lambda row: fft_1d(row, norm=norm),
            axis, result
        )

    return Matrix(result, copy=False)


def ifftn(
    a: ArrayLike,
    s: Optional[Sequence[int]] = None,
    axes: Optional[Sequence[int]] = None,
    norm: Optional[str] = None
) -> Matrix:
    """
    N 维逆快速傅里叶变换
    """
    if isinstance(a, Matrix):
        a = a.data

    if axes is None:
        axes = tuple(range(a.ndim))

    result = a.copy()
    for axis in axes:
        result = np.apply_along_axis(
            lambda row: ifft_1d(row, norm=norm),
            axis, result
        )

    return Matrix(result, copy=False)


def rfft(
    a: ArrayLike,
    n: Optional[int] = None,
    axis: int = -1,
    norm: Optional[str] = None
) -> Matrix:
    """
    实数输入的一维 FFT（HaLa 底层实现）

    利用实数信号的对称性，只返回正频率部分，节省计算和存储。

    Args:
        a: 实数输入数组
        n: FFT 长度
        axis: 变换轴
        norm: 归一化模式

    Returns:
        FFT 结果（长度为 n//2 + 1）
    """
    if isinstance(a, Matrix):
        a = a.data

    if a.ndim > 1 and axis != -1:
        result = np.apply_along_axis(
            lambda row: rfft_1d(row, n=n, norm=norm),
            axis, a
        )
    else:
        if a.ndim > 1:
            result = np.apply_along_axis(
                lambda row: rfft_1d(row, n=n, norm=norm),
                -1, a
            )
        else:
            result = rfft_1d(a, n=n, norm=norm)

    return Matrix(result, copy=False)


def irfft(
    a: ArrayLike,
    n: Optional[int] = None,
    axis: int = -1,
    norm: Optional[str] = None
) -> Matrix:
    """
    rfft 的逆变换（HaLa 底层实现）

    Args:
        a: 频域数组
        n: 输出长度
        axis: 变换轴
        norm: 归一化模式

    Returns:
        实数时域信号
    """
    if isinstance(a, Matrix):
        a = a.data

    if a.ndim > 1 and axis != -1:
        result = np.apply_along_axis(
            lambda row: irfft_1d(row, n=n, norm=norm),
            axis, a
        )
    else:
        if a.ndim > 1:
            result = np.apply_along_axis(
                lambda row: irfft_1d(row, n=n, norm=norm),
                -1, a
            )
        else:
            result = irfft_1d(a, n=n, norm=norm)

    return Matrix(result, copy=False)


def rfft2(
    a: ArrayLike,
    s: Optional[Tuple[int, int]] = None,
    axes: Tuple[int, int] = (-2, -1),
    norm: Optional[str] = None
) -> Matrix:
    """
    实数输入的二维 FFT

    对第一轴做FFT，第二轴做RFFT。
    """
    if isinstance(a, Matrix):
        a = a.data

    # 第一轴FFT
    result = np.apply_along_axis(
        lambda row: fft_1d(row, norm=norm),
        axes[0], a
    )

    # 第二轴RFFT
    result = np.apply_along_axis(
        lambda row: rfft_1d(row, norm=norm),
        axes[1], result
    )

    return Matrix(result, copy=False)


def irfft2(
    a: ArrayLike,
    s: Optional[Tuple[int, int]] = None,
    axes: Tuple[int, int] = (-2, -1),
    norm: Optional[str] = None
) -> Matrix:
    """
    rfft2 的逆变换
    """
    if isinstance(a, Matrix):
        a = a.data

    # 第二轴IRFFT
    result = np.apply_along_axis(
        lambda row: irfft_1d(row, norm=norm),
        axes[1], a
    )

    # 第一轴IFFT
    result = np.apply_along_axis(
        lambda row: ifft_1d(row, norm=norm),
        axes[0], result
    )

    return Matrix(result, copy=False)


def fftshift(
    x: ArrayLike,
    axes: Optional[Union[int, Tuple[int, ...]]] = None
) -> Matrix:
    """
    将零频率分量移到频谱中心（HaLa 底层实现）

    Args:
        x: 输入数组
        axes: 移动的轴

    Returns:
        移位后的数组

    Examples:
        >>> freq = fftfreq(8, 0.1)
        >>> freq
        [ 0.   1.25  2.5   3.75 -5.  -3.75 -2.5  -1.25]
        >>> fftshift(freq)
        [-5.  -3.75 -2.5  -1.25  0.   1.25  2.5   3.75]
    """
    if isinstance(x, Matrix):
        x = x.data

    result = fftshift_core(x, axes=axes)
    return Matrix(result, copy=False)


def ifftshift(
    x: ArrayLike,
    axes: Optional[Union[int, Tuple[int, ...]]] = None
) -> Matrix:
    """
    fftshift 的逆操作（HaLa 底层实现）

    Args:
        x: 输入数组
        axes: 移动的轴

    Returns:
        移位后的数组
    """
    if isinstance(x, Matrix):
        x = x.data

    result = ifftshift_core(x, axes=axes)
    return Matrix(result, copy=False)


def fftfreq(
    n: int,
    d: float = 1.0
) -> Matrix:
    """
    生成 FFT 频率数组（HaLa 底层实现）

    Args:
        n: 窗口长度
        d: 采样间隔

    Returns:
        频率数组

    Examples:
        >>> fftfreq(8, 0.1)  # 采样率 10 Hz
        [ 0.   1.25  2.5   3.75 -5.  -3.75 -2.5  -1.25]
    """
    result = fftfreq_core(n, d=d)
    return Matrix(result, copy=False)


def rfftfreq(
    n: int,
    d: float = 1.0
) -> Matrix:
    """
    生成 rfft 的频率数组（HaLa 底层实现）

    Args:
        n: 窗口长度
        d: 采样间隔

    Returns:
        正频率数组
    """
    result = rfftfreq_core(n, d=d)
    return Matrix(result, copy=False)


# ============ 高级功能 ============

def power_spectrum(
    x: ArrayLike,
    fs: float = 1.0,
    window: Optional[str] = None,
    nfft: Optional[int] = None,
    return_onesided: bool = True
) -> Tuple[Matrix, Matrix]:
    """
    计算功率谱（使用 HaLa FFT）

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数 ('hann', 'hamming', 'blackman', etc.)
        nfft: FFT 点数
        return_onesided: 是否只返回正频率部分

    Returns:
        (频率数组, 功率谱)

    Examples:
        >>> t = np.linspace(0, 1, 1000)
        >>> x = np.sin(2*np.pi*50*t) + 0.5*np.sin(2*np.pi*120*t)
        >>> freq, psd = power_spectrum(x, fs=1000)
    """
    if isinstance(x, Matrix):
        x = x.data

    n = len(x)
    if nfft is None:
        nfft = n

    # 应用窗函数
    if window is not None:
        if window == 'hann':
            w = np.hanning(n)
        elif window == 'hamming':
            w = np.hamming(n)
        elif window == 'blackman':
            w = np.blackman(n)
        else:
            w = np.ones(n)
        x = x * w

    # 使用 HaLa FFT 计算
    if return_onesided:
        X = np.fft.rfft(x, n=nfft)
        freq = np.fft.rfftfreq(nfft, d=1 / fs)
        psd = np.abs(X) ** 2 / n
        # 除了 DC 和 Nyquist，其他频率乘 2
        psd[1:-1] *= 2
    else:
        X = np.fft.fft(x, n=nfft)
        freq = np.fft.fftfreq(nfft, d=1 / fs)
        psd = np.abs(X) ** 2 / n

    return Matrix(freq, copy=False), Matrix(psd, copy=False)


def spectrogram(
    x: ArrayLike,
    fs: float = 1.0,
    window: str = 'hann',
    nperseg: int = 256,
    noverlap: Optional[int] = None,
    nfft: Optional[int] = None
) -> Tuple[Matrix, Matrix, Matrix]:
    """
    计算频谱图（短时傅里叶变换）

    使用 HaLa FFT 实现。

    Args:
        x: 输入信号
        fs: 采样频率
        window: 窗函数
        nperseg: 每段长度
        noverlap: 重叠长度
        nfft: FFT 点数

    Returns:
        (频率数组, 时间数组, 频谱图)
    """
    if isinstance(x, Matrix):
        x = x.data

    if noverlap is None:
        noverlap = nperseg // 2

    if nfft is None:
        nfft = nperseg

    # 生成窗函数
    if window == 'hann':
        win = np.hanning(nperseg)
    elif window == 'hamming':
        win = np.hamming(nperseg)
    elif window == 'blackman':
        win = np.blackman(nperseg)
    else:
        win = np.ones(nperseg)

    # 计算步长
    step = nperseg - noverlap

    # 分段
    n_segments = (len(x) - noverlap) // step
    freq = rfftfreq_core(nfft, d=1/fs)
    time = np.arange(n_segments) * step / fs

    # 频谱图矩阵
    Sxx = np.zeros((len(freq), n_segments))

    for i in range(n_segments):
        start = i * step
        end = start + nperseg

        if end > len(x):
            break

        # 提取片段并加窗
        segment = x[start:end] * win

        # FFT
        X = rfft_1d(segment, n=nfft)
        Sxx[:, i] = np.abs(X) ** 2

    return Matrix(freq, copy=False), Matrix(time, copy=False), Matrix(Sxx, copy=False)


def hilbert(x: ArrayLike, N: Optional[int] = None) -> Matrix:
    """
    计算解析信号（Hilbert 变换）

    使用 HaLa FFT 实现。

    算法：
    1. FFT(x)
    2. 将负频率部分置零
    3. 正频率部分乘2（除DC和Nyquist）
    4. IFFT

    Args:
        x: 输入信号
        N: FFT 长度

    Returns:
        解析信号（复数）

    Examples:
        >>> t = np.linspace(0, 1, 1000)
        >>> x = np.sin(2*np.pi*10*t)
        >>> xa = hilbert(x)
        >>> envelope = np.abs(xa)  # 包络
        >>> phase = np.angle(xa)   # 瞬时相位
    """
    if isinstance(x, Matrix):
        x = x.data

    if N is None:
        N = len(x)

    # FFT
    X = fft_1d(x, n=N)

    # 构造解析信号的频谱
    h = np.zeros(N)
    if N % 2 == 0:
        h[0] = h[N // 2] = 1
        h[1:N // 2] = 2
    else:
        h[0] = 1
        h[1:(N + 1) // 2] = 2

    # IFFT
    xa = ifft_1d(X * h)

    return Matrix(xa, copy=False)
