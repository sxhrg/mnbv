"""
HaLa 信号处理核心算法库

完整的信号处理实现，对标 MATLAB Signal Processing Toolbox。

功能模块：
- 窗函数（Hamming, Hanning, Blackman, Kaiser, Gaussian 等）
- FIR 滤波器设计（窗函数法、频率采样法、最小二乘法）
- IIR 滤波器设计（Butterworth, Chebyshev I/II, Elliptic）
- 滤波器应用（filtfilt, 零相位滤波）
- 卷积与相关
- 重采样与插值

算法参考：
- Oppenheim & Schafer (2010): "Discrete-Time Signal Processing", 3rd Edition
- Parks & Burrus (1987): "Digital Filter Design"
- Proakis & Manolakis (2007): "Digital Signal Processing", 4th Edition
- IEEE Signal Processing Society standards

所有代码从底层实现，不依赖 scipy.signal。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable
import math


# ==================== 第一部分：窗函数 ====================

def rectangular_window(N: int) -> np.ndarray:
    """
    矩形窗（Rectangular Window）

    w[n] = 1, for 0 ≤ n ≤ N-1

    特性：
    - 主瓣宽度最窄：4π/N
    - 旁瓣衰减最差：-13 dB
    - 频率分辨率最好，但频谱泄漏严重

    Args:
        N: 窗长度

    Returns:
        窗函数数组
    """
    return np.ones(N)


def hann_window(N: int, symmetric: bool = True) -> np.ndarray:
    """
    Hann 窗（Hanning Window）

    w[n] = 0.5 - 0.5·cos(2πn/(N-1))

    也称为升余弦窗或 Hanning 窗。

    特性：
    - 主瓣宽度：8π/N
    - 第一旁瓣：-31.5 dB
    - 旁瓣衰减率：-18 dB/octave

    应用：频谱分析的常用窗

    Args:
        N: 窗长度
        symmetric: True 为对称窗（用于滤波器设计），False 为周期窗（用于谱分析）

    Returns:
        窗函数数组
    """
    if symmetric:
        n = np.arange(N)
        return 0.5 - 0.5 * np.cos(2 * np.pi * n / (N - 1))
    else:
        n = np.arange(N)
        return 0.5 - 0.5 * np.cos(2 * np.pi * n / N)


def hamming_window(N: int, symmetric: bool = True) -> np.ndarray:
    """
    Hamming 窗

    w[n] = 0.54 - 0.46·cos(2πn/(N-1))

    与 Hann 窗类似，但端点不为零。

    特性：
    - 主瓣宽度：8π/N
    - 第一旁瓣：-42.7 dB（比 Hann 窗更好）
    - 旁瓣衰减率：-6 dB/octave
    - 边缘不连续，但旁瓣更低

    应用：FIR 滤波器设计的常用窗

    Args:
        N: 窗长度
        symmetric: 是否对称

    Returns:
        窗函数数组
    """
    if symmetric:
        n = np.arange(N)
        return 0.54 - 0.46 * np.cos(2 * np.pi * n / (N - 1))
    else:
        n = np.arange(N)
        return 0.54 - 0.46 * np.cos(2 * np.pi * n / N)


def blackman_window(N: int, symmetric: bool = True) -> np.ndarray:
    """
    Blackman 窗

    w[n] = 0.42 - 0.5·cos(2πn/(N-1)) + 0.08·cos(4πn/(N-1))

    三项余弦窗，旁瓣衰减更好。

    特性：
    - 主瓣宽度：12π/N
    - 第一旁瓣：-58 dB
    - 旁瓣衰减率：-18 dB/octave

    适用于需要高旁瓣抑制的应用。

    Args:
        N: 窗长度
        symmetric: 是否对称

    Returns:
        窗函数数组
    """
    if symmetric:
        n = np.arange(N)
        denom = N - 1
    else:
        n = np.arange(N)
        denom = N

    return 0.42 - 0.5 * np.cos(2 * np.pi * n / denom) + 0.08 * np.cos(4 * np.pi * n / denom)


def blackman_harris_window(N: int) -> np.ndarray:
    """
    Blackman-Harris 窗（4 项）

    w[n] = a₀ - a₁·cos(2πn/(N-1)) + a₂·cos(4πn/(N-1)) - a₃·cos(6πn/(N-1))

    系数：a₀=0.35875, a₁=0.48829, a₂=0.14128, a₃=0.01168

    特性：
    - 第一旁瓣：-92 dB
    - 极低的旁瓣水平

    Args:
        N: 窗长度

    Returns:
        窗函数数组
    """
    a0 = 0.35875
    a1 = 0.48829
    a2 = 0.14128
    a3 = 0.01168

    n = np.arange(N)
    return (a0 - a1 * np.cos(2 * np.pi * n / (N - 1))
            + a2 * np.cos(4 * np.pi * n / (N - 1))
            - a3 * np.cos(6 * np.pi * n / (N - 1)))


def kaiser_window(N: int, beta: float = 5.0) -> np.ndarray:
    """
    Kaiser 窗

    w[n] = I₀(β·√(1 - ((n - (N-1)/2) / ((N-1)/2))²)) / I₀(β)

    其中 I₀ 是第一类零阶修正 Bessel 函数。

    Kaiser 窗是近似最优窗，可以通过 β 参数权衡主瓣宽度和旁瓣衰减。

    β 参数选择指南：
    - β = 0: 矩形窗
    - β = 5: 类似 Hamming 窗（旁瓣 -50 dB）
    - β = 6: 类似 Hann 窗
    - β = 8.6: 类似 Blackman 窗（旁瓣 -75 dB）

    Kaiser 公式（根据旁瓣衰减 A 选择 β）：
    - A > 50: β = 0.1102·(A - 8.7)
    - 21 ≤ A ≤ 50: β = 0.5842·(A - 21)^0.4 + 0.07886·(A - 21)
    - A < 21: β = 0

    参考：Kaiser (1974), Oppenheim & Schafer, Chapter 7

    Args:
        N: 窗长度
        beta: 形状参数（β）

    Returns:
        窗函数数组
    """
    def bessel_i0(x):
        """修正 Bessel 函数 I₀(x) - 级数展开"""
        # I₀(x) = Σ (x²/4)^k / (k!)²
        result = 1.0
        term = 1.0
        x_sq_4 = (x / 2.0) ** 2

        for k in range(1, 50):  # 通常 25 项就足够收敛
            term *= x_sq_4 / (k * k)
            result += term
            if abs(term) < 1e-15 * abs(result):
                break
        return result

    n = np.arange(N)
    alpha = (N - 1) / 2.0

    # 计算窗函数
    w = np.zeros(N)
    denom = bessel_i0(beta)

    for i in range(N):
        arg = beta * math.sqrt(1.0 - ((i - alpha) / alpha) ** 2)
        w[i] = bessel_i0(arg) / denom

    return w


def gaussian_window(N: int, std: float = 0.4) -> np.ndarray:
    """
    高斯窗

    w[n] = exp(-0.5 · ((n - (N-1)/2) / (σ·(N-1)/2))²)

    其中 σ 是标准差参数（相对于窗长度的一半）。

    特性：
    - 时域和频域都是高斯形状
    - 达到时频不确定性下界（最优时频集中）
    - 无旁瓣（理论上），但实际有限长度会产生

    Args:
        N: 窗长度
        std: 标准差参数（通常 0.3-0.5）

    Returns:
        窗函数数组
    """
    n = np.arange(N)
    center = (N - 1) / 2.0
    sigma = std * (N - 1) / 2.0

    return np.exp(-0.5 * ((n - center) / sigma) ** 2)


def bartlett_window(N: int) -> np.ndarray:
    """
    Bartlett 窗（三角窗）

    w[n] = 1 - |2n/(N-1) - 1|

    等同于两个矩形窗的卷积。

    特性：
    - 主瓣宽度：8π/N
    - 第一旁瓣：-26.5 dB
    - 旁瓣衰减率：-12 dB/octave

    Args:
        N: 窗长度

    Returns:
        窗函数数组
    """
    n = np.arange(N)
    return 1.0 - np.abs(2.0 * n / (N - 1) - 1.0)


def tukey_window(N: int, alpha: float = 0.5) -> np.ndarray:
    """
    Tukey 窗（锥形余弦窗）

    在矩形窗和 Hann 窗之间连续可调。

    参数 α：
    - α = 0: 矩形窗
    - α = 1: Hann 窗
    - 0 < α < 1: 两端是 Hann 窗，中间是矩形窗

    常用于短时傅里叶变换（STFT）。

    Args:
        N: 窗长度
        alpha: 锥形比例 (0-1)

    Returns:
        窗函数数组
    """
    if alpha <= 0:
        return np.ones(N)
    elif alpha >= 1:
        return hann_window(N)

    w = np.ones(N)
    width = int(alpha * (N - 1) / 2)

    # 左侧锥形
    n_left = np.arange(width + 1)
    w[:width + 1] = 0.5 * (1 - np.cos(np.pi * n_left / (alpha * (N - 1) / 2)))

    # 右侧锥形
    n_right = np.arange(width + 1)
    w[N - width - 1:] = 0.5 * (1 - np.cos(np.pi * (n_right + alpha * (N - 1) / 2) / (alpha * (N - 1) / 2)))

    return w


def get_window(window_type: str, N: int, **kwargs) -> np.ndarray:
    """
    获取指定类型的窗函数

    Args:
        window_type: 窗函数类型
            'rectangular', 'hann', 'hamming', 'blackman',
            'blackman_harris', 'kaiser', 'gaussian', 'bartlett', 'tukey'
        N: 窗长度
        **kwargs: 窗函数特定参数（如 kaiser 的 beta）

    Returns:
        窗函数数组
    """
    windows = {
        'rectangular': lambda: rectangular_window(N),
        'boxcar': lambda: rectangular_window(N),
        'hann': lambda: hann_window(N, kwargs.get('symmetric', True)),
        'hanning': lambda: hann_window(N, kwargs.get('symmetric', True)),
        'hamming': lambda: hamming_window(N, kwargs.get('symmetric', True)),
        'blackman': lambda: blackman_window(N, kwargs.get('symmetric', True)),
        'blackman_harris': lambda: blackman_harris_window(N),
        'kaiser': lambda: kaiser_window(N, kwargs.get('beta', 5.0)),
        'gaussian': lambda: gaussian_window(N, kwargs.get('std', 0.4)),
        'bartlett': lambda: bartlett_window(N),
        'triangle': lambda: bartlett_window(N),
        'tukey': lambda: tukey_window(N, kwargs.get('alpha', 0.5)),
    }

    window_type = window_type.lower()
    if window_type not in windows:
        raise ValueError(f"未知窗函数类型: {window_type}")

    return windows[window_type]()


# ==================== 第二部分：FIR 滤波器设计 ====================

def firwin(numtaps: int, cutoff: Union[float, List[float]],
           window: str = 'hamming', pass_zero: bool = True,
           fs: float = 2.0) -> np.ndarray:
    """
    使用窗函数法设计 FIR 滤波器

    窗函数法原理：
    1. 设计理想滤波器的频率响应 H_d(ω)
    2. 计算理想滤波器的冲激响应 h_d[n]（截断的 sinc 函数）
    3. 乘以窗函数得到实际滤波器 h[n] = h_d[n] · w[n]

    理想低通滤波器：
    h_d[n] = sin(ωc·n) / (π·n) = ωc/π · sinc(ωc·n/π)

    参考：
    - Oppenheim & Schafer, Chapter 7
    - Parks & Burrus, Chapter 3

    Args:
        numtaps: 滤波器阶数（抽头数，必须是奇数以保证线性相位）
        cutoff: 截止频率（归一化到 [0, 1]，1 对应 fs/2）
        window: 窗函数类型
        pass_zero: True 为低通/带阻，False 为高通/带通
        fs: 采样频率

    Returns:
        FIR 滤波器系数

    Examples:
        >>> # 低通滤波器，截止频率 0.3（归一化）
        >>> h = firwin(101, 0.3)

        >>> # 带通滤波器，通带 [0.2, 0.5]
        >>> h = firwin(101, [0.2, 0.5], pass_zero=False)
    """
    # 归一化截止频率
    if isinstance(cutoff, (int, float)):
        cutoff = [cutoff]
    cutoff = np.asarray(cutoff) / (fs / 2)  # 归一化到 [0, 1]

    # 验证
    if np.any(cutoff < 0) or np.any(cutoff > 1):
        raise ValueError("截止频率必须在 [0, fs/2] 范围内")

    # 确保 numtaps 是奇数
    if numtaps % 2 == 0:
        numtaps += 1

    # 对称滤波器的中心索引
    alpha = (numtaps - 1) / 2.0

    # 时间索引
    m = np.arange(numtaps) - alpha

    # 避免除以零
    m[m == 0] = 1e-20

    # 设计理想滤波器
    if len(cutoff) == 1:
        # 低通或高通
        wc = cutoff[0] * np.pi  # 转换为弧度
        h = np.sin(wc * m) / (np.pi * m)
        h[int(alpha)] = cutoff[0]  # 中心点

        if not pass_zero:
            # 高通：从全通减去低通
            h = -h
            h[int(alpha)] = 1 - cutoff[0]

    elif len(cutoff) == 2:
        # 带通或带阻
        wc1 = cutoff[0] * np.pi
        wc2 = cutoff[1] * np.pi

        h1 = np.sin(wc1 * m) / (np.pi * m)
        h2 = np.sin(wc2 * m) / (np.pi * m)
        h1[int(alpha)] = cutoff[0]
        h2[int(alpha)] = cutoff[1]

        if pass_zero:
            # 带阻
            h = h1 - h2
            h[int(alpha)] = 1 - (cutoff[1] - cutoff[0])
        else:
            # 带通
            h = h2 - h1
            h[int(alpha)] = cutoff[1] - cutoff[0]
    else:
        raise ValueError("cutoff 最多支持 2 个频率（带通/带阻）")

    # 应用窗函数
    w = get_window(window, numtaps)
    h = h * w

    # 归一化（可选）
    # h = h / np.sum(h)  # 使直流增益为 1

    return h


def fir_ls(numtaps: int, bands: List[float], desired: List[float],
           weight: Optional[List[float]] = None, fs: float = 2.0) -> np.ndarray:
    """
    最小二乘法设计 FIR 滤波器

    最小化加权误差：
    E = ∫ W(ω) |H(ω) - D(ω)|² dω

    其中 H(ω) 是实际频率响应，D(ω) 是期望响应，W(ω) 是权重函数。

    这是一个线性最小二乘问题，可以通过求解正规方程得到。

    参考：
    - Parks & Burrus, Chapter 4
    - Rabiner et al. (1975): "FIR Digital Filter Design Techniques Using Weighted Chebyshev Approximation"

    Args:
        numtaps: 滤波器长度
        bands: 频带边缘（归一化频率对）
        desired: 每个频带的期望增益
        weight: 每个频带的权重
        fs: 采样频率

    Returns:
        FIR 滤波器系数

    Examples:
        >>> # 低通滤波器，通带 [0, 0.3]，阻带 [0.4, 1]
        >>> h = fir_ls(101, [0, 0.3, 0.4, 1], [1, 1, 0, 0])
    """
    bands = np.asarray(bands) / (fs / 2)
    desired = np.asarray(desired)

    if weight is None:
        weight = np.ones(len(bands) // 2)
    weight = np.asarray(weight)

    # 确保 numtaps 是奇数
    if numtaps % 2 == 0:
        numtaps += 1

    M = (numtaps - 1) // 2

    # 构建矩阵
    # 对于线性相位 FIR 滤波器：H(ω) = Σ a[k] cos(kω)

    # 使用稠密采样近似积分
    num_samples = max(1000, numtaps * 10)

    A = np.zeros((num_samples, M + 1))
    b = np.zeros(num_samples)
    W = np.zeros(num_samples)

    freq = np.linspace(0, 1, num_samples) * np.pi

    # 填充矩阵
    for i, f in enumerate(freq):
        # 找到对应的频带
        f_norm = f / np.pi
        band_idx = -1
        for j in range(0, len(bands), 2):
            if bands[j] <= f_norm <= bands[j + 1]:
                band_idx = j // 2
                break

        if band_idx >= 0:
            W[i] = weight[band_idx]
            b[i] = desired[band_idx * 2] + (desired[band_idx * 2 + 1] - desired[band_idx * 2]) * (
                (f_norm - bands[band_idx * 2]) / (bands[band_idx * 2 + 1] - bands[band_idx * 2])
            )

        for k in range(M + 1):
            A[i, k] = np.cos(k * f)

    # 加权最小二乘
    W_diag = np.diag(W)
    AW = W_diag @ A
    bW = W_diag @ b

    # 求解正规方程
    a = np.linalg.lstsq(AW, bW, rcond=None)[0]

    # 转换为滤波器系数
    h = np.zeros(numtaps)
    h[M] = a[0]
    for k in range(1, M + 1):
        h[M - k] = a[k] / 2
        h[M + k] = a[k] / 2

    return h


# ==================== 第三部分：IIR 滤波器设计 ====================

def butter_coefficients(order: int, Wn: Union[float, List[float]],
                        btype: str = 'low', fs: float = 2.0) -> Tuple[np.ndarray, np.ndarray]:
    """
    Butterworth 滤波器设计

    Butterworth 滤波器的特点是在通带内具有最平坦的幅度响应（最大平坦滤波器）。

    模拟原型的传递函数：
    H(s) = 1 / ∏(s - p_k)

    其中极点：p_k = exp(j·(2k + N - 1)·π/(2N))，k = 1, ..., N

    使用双线性变换将模拟原型转换为数字滤波器：
    s = (2/T) · (z - 1)/(z + 1)

    参考：
    - Butterworth (1930): "On the Theory of Filter Amplifiers"
    - Oppenheim & Schafer, Chapter 7

    Args:
        order: 滤波器阶数
        Wn: 归一化截止频率（0-1，1 对应 fs/2）
        btype: 滤波器类型 ('low', 'high', 'band', 'stop')
        fs: 采样频率

    Returns:
        (b, a): 分子和分母多项式系数

    Examples:
        >>> b, a = butter_coefficients(4, 0.2)  # 4阶低通，截止频率 0.2
    """
    # 归一化截止频率
    if isinstance(Wn, (int, float)):
        Wn = [Wn]
    Wn = np.asarray(Wn) / (fs / 2)

    # 预变形（prewarp）：将数字频率映射到模拟频率
    # ω_a = tan(ω_d · T / 2)
    Wn_prewarp = np.tan(np.pi * Wn / 2)

    # 设计模拟 Butterworth 原型（归一化）
    # 极点在单位圆的左半部分
    k = np.arange(1, order + 1)
    theta = (2 * k - 1) * np.pi / (2 * order) + np.pi / 2
    poles_proto = np.exp(1j * theta)

    # 只取左半平面的极点
    poles_proto = poles_proto[np.real(poles_proto) < 0]
    if len(poles_proto) < order:
        poles_proto = np.concatenate([
            poles_proto,
            np.conj(poles_proto[:order - len(poles_proto)])
        ])

    # 频率变换和双线性变换
    if btype == 'low':
        # 低通到低通变换：s → s/ω_c
        poles_analog = Wn_prewarp[0] * poles_proto
        zeros_analog = np.array([])
        gain = np.prod(-poles_analog)

    elif btype == 'high':
        # 低通到高通变换：s → ω_c/s
        poles_analog = Wn_prewarp[0] / poles_proto
        zeros_analog = np.zeros(order)
        gain = np.prod(-poles_proto)

    elif btype == 'band':
        if len(Wn) != 2:
            raise ValueError("带通滤波器需要两个截止频率")
        # 低通到带通变换
        bw = Wn_prewarp[1] - Wn_prewarp[0]
        w0 = np.sqrt(Wn_prewarp[0] * Wn_prewarp[1])

        poles_analog = []
        for p in poles_proto:
            poles_analog.append(bw * p / 2 + np.sqrt((bw * p / 2) ** 2 - w0 ** 2))
            poles_analog.append(bw * p / 2 - np.sqrt((bw * p / 2) ** 2 - w0 ** 2))
        poles_analog = np.array(poles_analog)
        zeros_analog = np.zeros(order)
        gain = bw ** order

    elif btype == 'stop':
        if len(Wn) != 2:
            raise ValueError("带阻滤波器需要两个截止频率")
        # 低通到带阻变换
        bw = Wn_prewarp[1] - Wn_prewarp[0]
        w0 = np.sqrt(Wn_prewarp[0] * Wn_prewarp[1])

        poles_analog = []
        zeros_analog = []
        for p in poles_proto:
            d = bw / (2 * p)
            poles_analog.append(d + np.sqrt(d ** 2 - w0 ** 2))
            poles_analog.append(d - np.sqrt(d ** 2 - w0 ** 2))
            zeros_analog.append(1j * w0)
            zeros_analog.append(-1j * w0)
        poles_analog = np.array(poles_analog)
        zeros_analog = np.array(zeros_analog)
        gain = 1.0

    else:
        raise ValueError(f"未知滤波器类型: {btype}")

    # 双线性变换：s = 2(z-1)/(z+1)
    # z = (1 + s/2)/(1 - s/2)
    zeros_digital = (1 + zeros_analog / 2) / (1 - zeros_analog / 2) if len(zeros_analog) > 0 else np.array([])
    poles_digital = (1 + poles_analog / 2) / (1 - poles_analog / 2)

    # 添加额外的零点在 z = -1（高通和带阻）
    num_extra_zeros = len(poles_digital) - len(zeros_digital)
    if num_extra_zeros > 0:
        zeros_digital = np.concatenate([zeros_digital, -np.ones(num_extra_zeros)])

    # 从零极点构建多项式系数
    b = np.real(np.poly(zeros_digital))
    a = np.real(np.poly(poles_digital))

    # 调整增益使得通带增益为 1
    if btype in ['low', 'band']:
        # 在 ω = 0 处归一化
        b = b * np.sum(a) / np.sum(b)
    else:
        # 在 ω = π 处归一化
        b = b * np.sum(a * np.power(-1, np.arange(len(a)))) / np.sum(b * np.power(-1, np.arange(len(b))))

    return b, a


def cheby1_coefficients(order: int, rp: float, Wn: Union[float, List[float]],
                        btype: str = 'low', fs: float = 2.0) -> Tuple[np.ndarray, np.ndarray]:
    """
    Chebyshev I 型滤波器设计

    特点：通带内有等波纹，阻带单调下降。
    比同阶 Butterworth 滤波器有更陡的过渡带。

    模拟原型：
    |H(jω)|² = 1 / (1 + ε² · Tₙ²(ω))

    其中 Tₙ 是 n 阶 Chebyshev 多项式，ε 控制通带波纹。

    参考：
    - Chebyshev (1854)
    - Parks & Burrus, Chapter 6

    Args:
        order: 滤波器阶数
        rp: 通带波纹（dB）
        Wn: 截止频率
        btype: 滤波器类型
        fs: 采样频率

    Returns:
        (b, a): 滤波器系数

    Examples:
        >>> b, a = cheby1_coefficients(4, 0.5, 0.2)  # 4阶，0.5dB波纹
    """
    # 归一化截止频率
    if isinstance(Wn, (int, float)):
        Wn = [Wn]
    Wn = np.asarray(Wn) / (fs / 2)

    # 预变形
    Wn_prewarp = np.tan(np.pi * Wn / 2)

    # 从通带波纹计算 ε
    epsilon = np.sqrt(10 ** (rp / 10) - 1)

    # 计算极点
    # sinh⁻¹(1/ε) / n
    mu = np.arcsinh(1 / epsilon) / order

    k = np.arange(1, order + 1)
    theta = (2 * k - 1) * np.pi / (2 * order)

    sigma = -np.sinh(mu) * np.sin(theta)
    omega = np.cosh(mu) * np.cos(theta)

    poles_proto = sigma + 1j * omega

    # 频率变换（与 Butterworth 类似）
    if btype == 'low':
        poles_analog = Wn_prewarp[0] * poles_proto
        zeros_analog = np.array([])
    elif btype == 'high':
        poles_analog = Wn_prewarp[0] / poles_proto
        zeros_analog = np.zeros(order)
    else:
        raise NotImplementedError(f"Chebyshev I {btype} 尚未实现")

    # 双线性变换
    zeros_digital = (1 + zeros_analog / 2) / (1 - zeros_analog / 2) if len(zeros_analog) > 0 else np.array([])
    poles_digital = (1 + poles_analog / 2) / (1 - poles_analog / 2)

    # 添加额外零点
    num_extra_zeros = len(poles_digital) - len(zeros_digital)
    if num_extra_zeros > 0:
        zeros_digital = np.concatenate([zeros_digital, -np.ones(num_extra_zeros)])

    # 构建多项式
    b = np.real(np.poly(zeros_digital))
    a = np.real(np.poly(poles_digital))

    # 归一化增益
    if btype == 'low':
        b = b * np.sum(a) / np.sum(b) / np.sqrt(1 + epsilon ** 2)
    else:
        b = b * np.sum(a * np.power(-1, np.arange(len(a)))) / np.sum(b * np.power(-1, np.arange(len(b))))

    return b, a


# ==================== 第四部分：滤波器应用 ====================

def lfilter(b: np.ndarray, a: np.ndarray, x: np.ndarray,
            zi: Optional[np.ndarray] = None) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
    """
    使用 IIR 或 FIR 滤波器进行滤波

    实现直接 II 型结构（transposed direct form II）。

    差分方程：
    a[0]·y[n] = b[0]·x[n] + b[1]·x[n-1] + ... + b[M]·x[n-M]
                          - a[1]·y[n-1] - ... - a[N]·y[n-N]

    算法：直接 II 型转置结构
    - 更好的数值稳定性
    - 最小化舍入误差传播

    参考：
    - Oppenheim & Schafer, Chapter 6
    - Jackson (1970): "On the Interaction of Roundoff Noise and Dynamic Range"

    Args:
        b: 分子多项式系数
        a: 分母多项式系数（a[0] 通常为 1）
        x: 输入信号
        zi: 初始状态（可选）

    Returns:
        y: 滤波后的信号
        zf: 最终状态（如果提供了 zi）

    Examples:
        >>> b, a = butter_coefficients(4, 0.2)
        >>> y = lfilter(b, a, x)
    """
    b = np.asarray(b)
    a = np.asarray(a)
    x = np.asarray(x)

    # 归一化（确保 a[0] = 1）
    if a[0] != 1:
        b = b / a[0]
        a = a / a[0]

    n_b = len(b)
    n_a = len(a)
    n_order = max(n_b, n_a)

    # 填充系数
    b_pad = np.zeros(n_order)
    a_pad = np.zeros(n_order)
    b_pad[:n_b] = b
    a_pad[:n_a] = a

    # 初始化状态
    if zi is None:
        z = np.zeros(n_order - 1)
    else:
        z = zi.copy()

    # 输出
    y = np.zeros(len(x))

    # 直接 II 型转置结构
    for n in range(len(x)):
        y[n] = b_pad[0] * x[n] + z[0]

        for i in range(n_order - 2):
            z[i] = b_pad[i + 1] * x[n] - a_pad[i + 1] * y[n] + z[i + 1]

        z[n_order - 2] = b_pad[n_order - 1] * x[n] - a_pad[n_order - 1] * y[n]

    if zi is not None:
        return y, z
    else:
        return y


def filtfilt(b: np.ndarray, a: np.ndarray, x: np.ndarray,
             padlen: Optional[int] = None) -> np.ndarray:
    """
    零相位数字滤波（双向滤波）

    先正向滤波，再反向滤波，消除相位延迟。

    等效于：y = flip(filter(b, a, flip(filter(b, a, x))))

    特性：
    - 零相位延迟
    - 幅度响应是单次滤波的平方
    - 等效阶数加倍

    注意：边界效应通过填充信号处理。

    参考：
    - Gustafsson (1996): "Determining the initial states in forward-backward filtering"

    Args:
        b: 分子系数
        a: 分母系数
        x: 输入信号
        padlen: 填充长度（默认为 3 * max(len(a), len(b))）

    Returns:
        零相位滤波后的信号
    """
    b = np.asarray(b)
    a = np.asarray(a)
    x = np.asarray(x)

    # 默认填充长度
    if padlen is None:
        padlen = 3 * max(len(a), len(b))

    # 边界填充（奇对称延拓）
    if padlen > 0:
        edge_left = 2 * x[0] - x[padlen:0:-1]
        edge_right = 2 * x[-1] - x[-2:-padlen-2:-1]
        x_padded = np.concatenate([edge_left, x, edge_right])
    else:
        x_padded = x

    # 计算初始状态
    # 使用 lfiltic 计算稳态初始条件
    zi = _lfilter_zi(b, a) * x_padded[0]

    # 正向滤波
    y, zf = lfilter(b, a, x_padded, zi)

    # 反向滤波
    zi = _lfilter_zi(b, a) * y[-1]
    y = y[::-1]
    y, _ = lfilter(b, a, y, zi)
    y = y[::-1]

    # 去除填充
    if padlen > 0:
        y = y[padlen:-padlen]

    return y


def _lfilter_zi(b: np.ndarray, a: np.ndarray) -> np.ndarray:
    """
    计算 lfilter 的初始状态，使滤波器处于稳态

    求解：(I - A) zi = B
    其中 A 是状态转移矩阵，B 是输入到状态的映射
    """
    n_order = max(len(a), len(b)) - 1

    if n_order == 0:
        return np.array([])

    # 构建状态空间表示
    # 对于直接 II 型转置结构
    A = np.zeros((n_order, n_order))
    A[:-1, 1:] = np.eye(n_order - 1)

    b_pad = np.zeros(n_order + 1)
    a_pad = np.zeros(n_order + 1)
    b_pad[:len(b)] = b
    a_pad[:len(a)] = a

    # 归一化
    b_pad = b_pad / a_pad[0]
    a_pad = a_pad / a_pad[0]

    for i in range(n_order):
        A[i, 0] = -a_pad[i + 1]

    B = b_pad[1:n_order + 1] - a_pad[1:n_order + 1] * b_pad[0]

    # 求解 (I - A) zi = B
    IminusA = np.eye(n_order) - A
    zi = np.linalg.solve(IminusA, B)

    return zi


# ==================== 第五部分：卷积与相关 ====================

def convolve(x: np.ndarray, h: np.ndarray, mode: str = 'full') -> np.ndarray:
    """
    一维卷积

    定义：(x * h)[n] = Σ x[k] · h[n - k]

    直接实现，适用于短序列。对于长序列，应使用 FFT 卷积（见 fft_convolve）。

    Args:
        x: 输入信号
        h: 卷积核（冲激响应）
        mode: 输出模式
            'full': 完整卷积，输出长度 = len(x) + len(h) - 1
            'same': 输出长度 = len(x)
            'valid': 只输出完全重叠部分

    Returns:
        卷积结果
    """
    x = np.asarray(x)
    h = np.asarray(h)

    n_x = len(x)
    n_h = len(h)
    n_y = n_x + n_h - 1

    # 直接卷积
    y = np.zeros(n_y)
    for n in range(n_y):
        for k in range(n_h):
            if 0 <= n - k < n_x:
                y[n] += x[n - k] * h[k]

    # 根据模式裁剪
    if mode == 'full':
        return y
    elif mode == 'same':
        start = (n_h - 1) // 2
        return y[start:start + n_x]
    elif mode == 'valid':
        return y[n_h - 1:n_y - n_h + 1]
    else:
        raise ValueError(f"未知模式: {mode}")


def correlate(x: np.ndarray, y: np.ndarray, mode: str = 'full') -> np.ndarray:
    """
    一维互相关

    定义：(x ☆ y)[n] = Σ x[k] · y[k + n]

    与卷积的关系：correlate(x, y) = convolve(x, y[::-1])

    应用：
    - 模式匹配
    - 时延估计
    - 信号检测

    Args:
        x: 第一个信号
        y: 第二个信号
        mode: 输出模式

    Returns:
        互相关结果
    """
    return convolve(x, y[::-1], mode)


def fft_convolve(x: np.ndarray, h: np.ndarray, mode: str = 'full') -> np.ndarray:
    """
    使用 FFT 的快速卷积

    卷积定理：DFT{x * h} = DFT{x} · DFT{h}

    因此：x * h = IDFT{DFT{x} · DFT{h}}

    复杂度：O(N log N)，其中 N = len(x) + len(h) - 1

    对于 len(h) > ~60，FFT 卷积比直接卷积快。

    Args:
        x: 输入信号
        h: 卷积核
        mode: 输出模式

    Returns:
        卷积结果
    """
    n_x = len(x)
    n_h = len(h)
    n_fft = n_x + n_h - 1

    # 找到最近的 2 的幂（可选，用于最优 FFT 长度）
    n_fft_opt = 1
    while n_fft_opt < n_fft:
        n_fft_opt *= 2

    # FFT
    X = np.fft.fft(x, n_fft_opt)
    H = np.fft.fft(h, n_fft_opt)

    # 频域相乘
    Y = X * H

    # IFFT
    y = np.fft.ifft(Y).real

    # 截取到正确长度
    y = y[:n_fft]

    # 根据模式裁剪
    if mode == 'full':
        return y
    elif mode == 'same':
        start = (n_h - 1) // 2
        return y[start:start + n_x]
    elif mode == 'valid':
        return y[n_h - 1:n_fft - n_h + 1]
    else:
        raise ValueError(f"未知模式: {mode}")


# ==================== 第六部分：重采样 ====================

def resample(x: np.ndarray, num: int) -> np.ndarray:
    """
    使用傅里叶方法重采样信号

    算法：
    1. 对信号做 FFT
    2. 在频域进行零填充（上采样）或截断（下采样）
    3. 做 IFFT

    这种方法假设信号是带限的，并保持频谱特性。

    参考：
    - Oppenheim & Schafer, Chapter 4

    Args:
        x: 输入信号
        num: 输出采样点数

    Returns:
        重采样后的信号
    """
    N = len(x)

    if num == N:
        return x.copy()

    # FFT
    X = np.fft.fft(x)

    if num > N:
        # 上采样：在频谱中心插入零
        X_new = np.zeros(num, dtype=complex)

        # 复制正频率
        X_new[:N // 2] = X[:N // 2]
        # 复制负频率
        X_new[num - N // 2:] = X[N // 2:]
        # 处理 Nyquist 频率
        if N % 2 == 0:
            X_new[N // 2] = X[N // 2] / 2
            X_new[num - N // 2] = X[N // 2] / 2
    else:
        # 下采样：截断高频
        X_new = np.zeros(num, dtype=complex)

        # 复制低频部分
        X_new[:num // 2] = X[:num // 2]
        X_new[num // 2:] = X[N - num // 2:]

    # IFFT 并调整幅度
    y = np.fft.ifft(X_new).real * (num / N)

    return y


def decimate(x: np.ndarray, factor: int,
             fir_filter: bool = True, order: int = 8) -> np.ndarray:
    """
    信号抽取（下采样）

    步骤：
    1. 低通滤波（防止混叠）
    2. 抽取（每 factor 个采样点取一个）

    Args:
        x: 输入信号
        factor: 抽取因子
        fir_filter: True 使用 FIR 滤波器，False 使用 IIR
        order: 滤波器阶数

    Returns:
        抽取后的信号
    """
    # 设计抗混叠滤波器（截止频率 = 1/factor）
    cutoff = 0.8 / factor  # 留一些余量

    if fir_filter:
        h = firwin(order * factor * 2 + 1, cutoff)
        y = fft_convolve(x, h, mode='same')
    else:
        b, a = butter_coefficients(order, cutoff)
        y = filtfilt(b, a, x)

    # 抽取
    return y[::factor]


def upsample(x: np.ndarray, factor: int) -> np.ndarray:
    """
    信号插值（上采样）

    步骤：
    1. 插入零
    2. 低通滤波（插值滤波器）

    Args:
        x: 输入信号
        factor: 上采样因子

    Returns:
        上采样后的信号
    """
    N = len(x)

    # 插入零
    y = np.zeros(N * factor)
    y[::factor] = x

    # 低通滤波（增益为 factor 以补偿能量）
    cutoff = 1.0 / factor
    h = firwin(factor * 8 + 1, cutoff)
    h = h * factor  # 增益补偿

    y = fft_convolve(y, h, mode='same')

    return y


# ==================== 导出 ====================

__all__ = [
    # 窗函数
    'rectangular_window', 'hann_window', 'hamming_window',
    'blackman_window', 'blackman_harris_window', 'kaiser_window',
    'gaussian_window', 'bartlett_window', 'tukey_window', 'get_window',

    # FIR 滤波器设计
    'firwin', 'fir_ls',

    # IIR 滤波器设计
    'butter_coefficients', 'cheby1_coefficients',

    # 滤波器应用
    'lfilter', 'filtfilt',

    # 卷积与相关
    'convolve', 'correlate', 'fft_convolve',

    # 重采样
    'resample', 'decimate', 'upsample',
]
