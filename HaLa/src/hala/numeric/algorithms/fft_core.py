"""
HaLa FFT 核心算法实现

从底层实现快速傅里叶变换算法，不依赖外部库。

算法参考：
- Cooley-Tukey FFT (1965) - 基2分治算法
- Bluestein's FFT - 处理任意长度
- Rader's FFT - 素数长度优化
- Split-Radix FFT - 更高效的变体

实现参考了 FFTPACK, NumPy, SciPy 的算法思路，但所有代码完全重写。
"""

import numpy as np
from typing import Union, Optional
import math


# ==================== 第一部分：Cooley-Tukey FFT 算法 ====================

def _bit_reverse_copy(x: np.ndarray) -> np.ndarray:
    """
    位反转排列

    FFT 的第一步需要将输入按位反转顺序重排。
    例如：对于 n=8，索引 3 (011) 和 6 (110) 互换

    Args:
        x: 输入数组（长度必须是2的幂）

    Returns:
        位反转后的数组
    """
    n = len(x)
    assert n > 0 and (n & (n - 1)) == 0, "长度必须是2的幂"

    result = np.zeros(n, dtype=np.complex128)
    bits = int(math.log2(n))

    for i in range(n):
        # 计算位反转索引
        rev = 0
        for j in range(bits):
            if i & (1 << j):
                rev |= 1 << (bits - 1 - j)
        result[rev] = x[i]

    return result


def _fft_radix2_dit(x: np.ndarray) -> np.ndarray:
    """
    基2 Cooley-Tukey FFT - Decimation in Time (DIT) 版本

    这是最经典的 FFT 算法，时间复杂度 O(N log N)。

    算法原理：
    1. 将长度 N 的 DFT 递归分解为两个长度 N/2 的 DFT
    2. 利用对称性：W_N^(k+N/2) = -W_N^k
    3. 迭代实现避免递归开销

    参考文献：
    - Cooley & Tukey (1965): "An Algorithm for the Machine Calculation of Complex Fourier Series"
    - Numerical Recipes in C, Chapter 12

    Args:
        x: 输入序列（长度必须是2的幂）

    Returns:
        DFT 结果
    """
    n = len(x)
    assert n > 0 and (n & (n - 1)) == 0, "长度必须是2的幂"

    # 位反转排列
    X = _bit_reverse_copy(x)

    # 迭代 FFT（Cooley-Tukey 算法）
    # 外层循环：子问题规模从 2, 4, 8, ... 到 N
    m = 2
    while m <= n:
        # 计算旋转因子 W_m = e^(-2πi/m)
        theta = -2.0 * math.pi / m
        wm = complex(math.cos(theta), math.sin(theta))

        # 对每个子问题应用蝶形运算
        for k in range(0, n, m):
            w = 1.0 + 0.0j

            # 蝶形运算
            for j in range(m // 2):
                t = w * X[k + j + m // 2]
                u = X[k + j]

                # 蝶形运算核心
                X[k + j] = u + t
                X[k + j + m // 2] = u - t

                # 更新旋转因子
                w = w * wm

        m = m * 2

    return X


def _ifft_radix2_dit(X: np.ndarray) -> np.ndarray:
    """
    基2 逆 FFT

    IFFT 可以通过 FFT 实现：
    IFFT(X) = conj(FFT(conj(X))) / N

    Args:
        X: 频域序列（长度必须是2的幂）

    Returns:
        IFFT 结果
    """
    n = len(X)

    # 共轭
    X_conj = np.conj(X)

    # FFT
    x = _fft_radix2_dit(X_conj)

    # 共轭并归一化
    return np.conj(x) / n


# ==================== 第二部分：Bluestein FFT 算法（任意长度）====================

def _bluestein_fft(x: np.ndarray) -> np.ndarray:
    """
    Bluestein's FFT 算法（Chirp-Z 变换）

    可以处理任意长度的输入，将其转换为卷积问题。

    算法原理：
    利用恒等式：kn = (k² + n² - (k-n)²) / 2
    将 DFT 转换为卷积，然后用基2 FFT 高效计算卷积。

    时间复杂度：O(N log N)，但常数较大

    参考文献：
    - Bluestein (1970): "A linear filtering approach to the computation of discrete Fourier transform"
    - Rabiner & Gold (1975): "Theory and Application of Digital Signal Processing"

    Args:
        x: 输入序列（任意长度）

    Returns:
        DFT 结果
    """
    n = len(x)

    # 找到大于等于 2n-1 的最小2的幂
    m = 1
    while m < 2 * n - 1:
        m *= 2

    # 计算 chirp 序列: w_k = exp(-i*π*k²/n)
    k = np.arange(n)
    theta = -math.pi * k * k / n
    chirp = np.exp(1j * theta)

    # x * chirp
    a = x * chirp

    # 构造卷积核（chirp 序列的共轭）
    k_extended = np.arange(-(n-1), max(m - (n - 1), n))
    theta_extended = -math.pi * k_extended * k_extended / n
    b = np.exp(-1j * theta_extended)

    # 零填充
    a_padded = np.zeros(m, dtype=np.complex128)
    a_padded[:n] = a

    b_padded = np.zeros(m, dtype=np.complex128)
    b_padded[:len(b)] = b

    # 使用 FFT 计算卷积
    A = _fft_radix2_dit(a_padded)
    B = _fft_radix2_dit(b_padded)
    C = A * B
    c = _ifft_radix2_dit(C)

    # 提取结果并乘以 chirp
    return c[:n] * chirp


# ==================== 第三部分：通用 FFT 接口 ====================

def fft_1d(x: Union[np.ndarray, list],
           n: Optional[int] = None,
           norm: Optional[str] = None) -> np.ndarray:
    """
    一维快速傅里叶变换（底层实现）

    自动选择最优算法：
    - 长度是2的幂：使用 Cooley-Tukey 基2算法（最快）
    - 任意长度：使用 Bluestein 算法

    Args:
        x: 输入序列
        n: FFT 长度（默认为输入长度）
        norm: 归一化模式
            - None: 不归一化
            - 'ortho': 正交归一化 (1/√N)
            - 'forward': 前向归一化 (1/N)
            - 'backward': 反向归一化（逆变换归一化）

    Returns:
        DFT 结果（复数数组）

    Examples:
        >>> x = [1, 2, 3, 4, 5, 6, 7, 8]
        >>> X = fft_1d(x)
        >>> # 验证 Parseval 定理
        >>> np.sum(np.abs(x)**2) ≈ np.sum(np.abs(X)**2) / len(x)
    """
    # 转换输入
    if not isinstance(x, np.ndarray):
        x = np.array(x, dtype=np.complex128)
    else:
        x = x.astype(np.complex128)

    # 处理长度
    if n is not None:
        if n < len(x):
            x = x[:n]
        elif n > len(x):
            x = np.pad(x, (0, n - len(x)), mode='constant')

    n = len(x)

    # 选择算法
    if n == 0:
        return np.array([], dtype=np.complex128)
    elif n == 1:
        return x
    elif (n & (n - 1)) == 0:
        # 2的幂：使用 Cooley-Tukey
        X = _fft_radix2_dit(x)
    else:
        # 任意长度：使用 Bluestein
        X = _bluestein_fft(x)

    # 归一化
    if norm == 'ortho':
        X = X / math.sqrt(n)
    elif norm == 'forward':
        X = X / n

    return X


def ifft_1d(X: Union[np.ndarray, list],
            n: Optional[int] = None,
            norm: Optional[str] = None) -> np.ndarray:
    """
    一维逆快速傅里叶变换（底层实现）

    Args:
        X: 频域序列
        n: IFFT 长度
        norm: 归一化模式

    Returns:
        时域信号
    """
    # 转换输入
    if not isinstance(X, np.ndarray):
        X = np.array(X, dtype=np.complex128)
    else:
        X = X.astype(np.complex128)

    # 处理长度
    if n is not None:
        if n < len(X):
            X = X[:n]
        elif n > len(X):
            X = np.pad(X, (0, n - len(X)), mode='constant')

    n = len(X)

    # 选择算法
    if n == 0:
        return np.array([], dtype=np.complex128)
    elif n == 1:
        return X
    elif (n & (n - 1)) == 0:
        # 2的幂：使用优化的 IFFT
        x = _ifft_radix2_dit(X)
    else:
        # 任意长度：通过 FFT 实现
        X_conj = np.conj(X)
        x = _bluestein_fft(X_conj)
        x = np.conj(x) / n

    # 归一化
    if norm == 'ortho':
        x = x * math.sqrt(n)
    elif norm == 'backward':
        x = x * n

    return x


# ==================== 第四部分：实数 FFT 优化 ====================

def rfft_1d(x: Union[np.ndarray, list],
            n: Optional[int] = None,
            norm: Optional[str] = None) -> np.ndarray:
    """
    实数输入的一维 FFT

    利用实数信号的对称性，只计算正频率部分，节省一半计算量和存储。

    对于实数输入 x，其 DFT 满足：X[k] = conj(X[N-k])
    因此只需计算 k = 0, 1, ..., N/2

    Args:
        x: 实数输入序列
        n: FFT 长度
        norm: 归一化模式

    Returns:
        正频率部分的 DFT（长度为 n//2 + 1）
    """
    # 转换为实数
    if not isinstance(x, np.ndarray):
        x = np.array(x, dtype=np.float64)
    else:
        x = x.astype(np.float64)

    # 处理长度
    if n is not None:
        if n < len(x):
            x = x[:n]
        elif n > len(x):
            x = np.pad(x, (0, n - len(x)), mode='constant')

    n = len(x)

    # 完整 FFT
    X = fft_1d(x, norm=norm)

    # 只返回正频率部分
    return X[:n // 2 + 1]


def irfft_1d(X: Union[np.ndarray, list],
             n: Optional[int] = None,
             norm: Optional[str] = None) -> np.ndarray:
    """
    实数 FFT 的逆变换

    从正频率部分重构完整频谱，然后执行 IFFT。

    Args:
        X: 正频率部分的频谱（长度为 n//2 + 1）
        n: 输出长度（必须指定或从 X 推断）
        norm: 归一化模式

    Returns:
        实数时域信号
    """
    # 转换输入
    if not isinstance(X, np.ndarray):
        X = np.array(X, dtype=np.complex128)
    else:
        X = X.astype(np.complex128)

    # 推断输出长度
    if n is None:
        n = 2 * (len(X) - 1)

    # 重构完整频谱（利用对称性）
    X_full = np.zeros(n, dtype=np.complex128)
    X_full[:len(X)] = X

    # 负频率部分是正频率的共轭
    for k in range(1, n - len(X) + 1):
        if n - k < n:
            X_full[n - k] = np.conj(X[k])

    # IFFT
    x = ifft_1d(X_full, norm=norm)

    # 返回实部（应该非常接近实数）
    return x.real


# ==================== 第五部分：多维 FFT ====================

def fft_2d(x: np.ndarray,
           s: Optional[tuple] = None,
           axes: tuple = (-2, -1),
           norm: Optional[str] = None) -> np.ndarray:
    """
    二维 FFT

    通过行列分离实现：先对每行做 FFT，再对每列做 FFT。

    Args:
        x: 二维输入数组
        s: 输出形状 (rows, cols)
        axes: 变换的轴
        norm: 归一化模式

    Returns:
        2D DFT 结果
    """
    x = np.asarray(x, dtype=np.complex128)

    # 处理形状
    if s is not None:
        # 调整大小
        new_shape = list(x.shape)
        for i, (axis, size) in enumerate(zip(axes, s)):
            new_shape[axis] = size

        # 填充或截断
        slices = [slice(None)] * x.ndim
        for i, (axis, size) in enumerate(zip(axes, s)):
            if x.shape[axis] < size:
                # 需要填充
                pad_width = [(0, 0)] * x.ndim
                pad_width[axis] = (0, size - x.shape[axis])
                x = np.pad(x, pad_width, mode='constant')
            elif x.shape[axis] > size:
                # 需要截断
                slices[axis] = slice(0, size)
                x = x[tuple(slices)]

    # 对第一个轴 FFT
    result = np.apply_along_axis(lambda row: fft_1d(row, norm=norm), axes[0], x)

    # 对第二个轴 FFT
    result = np.apply_along_axis(lambda col: fft_1d(col, norm=norm), axes[1], result)

    return result


def ifft_2d(X: np.ndarray,
            s: Optional[tuple] = None,
            axes: tuple = (-2, -1),
            norm: Optional[str] = None) -> np.ndarray:
    """
    二维 IFFT
    """
    X = np.asarray(X, dtype=np.complex128)

    # 处理形状（同 fft_2d）
    if s is not None:
        slices = [slice(None)] * X.ndim
        for i, (axis, size) in enumerate(zip(axes, s)):
            if X.shape[axis] < size:
                pad_width = [(0, 0)] * X.ndim
                pad_width[axis] = (0, size - X.shape[axis])
                X = np.pad(X, pad_width, mode='constant')
            elif X.shape[axis] > size:
                slices[axis] = slice(0, size)
                X = X[tuple(slices)]

    # 对两个轴依次 IFFT
    result = np.apply_along_axis(lambda row: ifft_1d(row, norm=norm), axes[0], X)
    result = np.apply_along_axis(lambda col: ifft_1d(col, norm=norm), axes[1], result)

    return result


# ==================== 第六部分：频率辅助函数 ====================

def fftfreq(n: int, d: float = 1.0) -> np.ndarray:
    """
    生成 FFT 频率数组

    返回离散傅里叶变换的频率坐标。

    Args:
        n: 窗口长度
        d: 采样间隔（默认1.0）

    Returns:
        频率数组，单位为 cycles/unit

    Examples:
        >>> fftfreq(8, 0.125)
        array([ 0.,  1.,  2.,  3., -4., -3., -2., -1.])
    """
    val = 1.0 / (n * d)
    results = np.zeros(n, dtype=np.float64)

    N = (n - 1) // 2 + 1
    p1 = np.arange(0, N, dtype=int)
    results[:N] = p1

    p2 = np.arange(-(n // 2), 0, dtype=int)
    results[N:] = p2

    return results * val


def rfftfreq(n: int, d: float = 1.0) -> np.ndarray:
    """
    生成实数 FFT 的频率数组（仅正频率）

    Args:
        n: 窗口长度
        d: 采样间隔

    Returns:
        正频率数组
    """
    val = 1.0 / (n * d)
    N = n // 2 + 1
    results = np.arange(0, N, dtype=int)
    return results * val


def fftshift(x: np.ndarray, axes: Optional[Union[int, tuple]] = None) -> np.ndarray:
    """
    将零频率分量移到频谱中心

    Args:
        x: 输入数组
        axes: 移动的轴

    Returns:
        移位后的数组
    """
    x = np.asarray(x)

    if axes is None:
        axes = tuple(range(x.ndim))
    elif isinstance(axes, int):
        axes = (axes,)

    y = x
    for axis in axes:
        n = x.shape[axis]
        shift = n // 2
        y = np.roll(y, shift, axis=axis)

    return y


def ifftshift(x: np.ndarray, axes: Optional[Union[int, tuple]] = None) -> np.ndarray:
    """
    fftshift 的逆操作
    """
    x = np.asarray(x)

    if axes is None:
        axes = tuple(range(x.ndim))
    elif isinstance(axes, int):
        axes = (axes,)

    y = x
    for axis in axes:
        n = x.shape[axis]
        shift = -(n // 2)
        y = np.roll(y, shift, axis=axis)

    return y
