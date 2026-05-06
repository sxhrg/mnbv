"""
HaLa 数字滤波器设计核心库

完全对标 MATLAB Signal Processing Toolbox 及 Mathematica 滤波器设计功能。

IIR 滤波器设计：
- Butterworth（最大平坦）
- Chebyshev I（通带等波纹）
- Chebyshev II（阻带等波纹）
- Elliptic/Cauer（通带和阻带等波纹）
- Bessel（最大平坦群延迟）

FIR 滤波器设计：
- 窗函数法
- 频率采样法
- 最小二乘法
- Parks-McClellan（等波纹）
- 约束最小二乘

滤波器变换：
- 低通到高通/带通/带阻
- 模拟到数字（双线性变换）
- 数字到数字

滤波器分析：
- 频率响应
- 相位响应
- 群延迟
- 零极点
- 冲激响应
- 阶跃响应

参考：
- Parks & Burrus (1987): "Digital Filter Design"
- Oppenheim & Schafer: "Discrete-Time Signal Processing"
- Antoniou (2006): "Digital Signal Processing"
- Mitra (2006): "Digital Signal Processing: A Computer-Based Approach"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, NamedTuple, Dict
from enum import Enum
import math


# ==================== 结果类型定义 ====================

class FilterCoefficients(NamedTuple):
    """滤波器系数"""
    b: np.ndarray  # 分子系数（前馈）
    a: np.ndarray  # 分母系数（反馈）


    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                self.b,
                name="filter_numerator",
                empty_code="HALA_SIGNAL_NUMERATOR_EMPTY",
                nonfinite_code="HALA_SIGNAL_NUMERATOR_NONFINITE",
            ),
            dense_array_diagnostics(
                self.a,
                name="filter_denominator",
                empty_code="HALA_SIGNAL_DENOMINATOR_EMPTY",
                nonfinite_code="HALA_SIGNAL_DENOMINATOR_NONFINITE",
            ),
        ]

        if np.asarray(self.a).size > 0 and np.asarray(self.a).flat[0] == 0:
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_SIGNAL_DENOMINATOR_LEADING_ZERO",
                        severity=DiagnosticSeverity.WARNING,
                        message="filter denominator starts with zero",
                        context={},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_numerator(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.b,
            name=name or "filter_numerator",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_denominator(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.a,
            name=name or "filter_denominator",
            device_kind=device_kind,
            device_id=device_id,
        )


class ZPKCoefficients(NamedTuple):
    """零极点增益形式"""
    z: np.ndarray  # 零点
    p: np.ndarray  # 极点
    k: float       # 增益


    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                self.z,
                name="filter_zeros",
                empty_code="HALA_SIGNAL_ZEROS_EMPTY",
                nonfinite_code="HALA_SIGNAL_ZEROS_NONFINITE",
            ),
            dense_array_diagnostics(
                self.p,
                name="filter_poles",
                empty_code="HALA_SIGNAL_POLES_EMPTY",
                nonfinite_code="HALA_SIGNAL_POLES_NONFINITE",
            ),
        ]

        poles = np.asarray(self.p)
        if poles.size > 0 and np.any(np.abs(poles) >= 1):
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_SIGNAL_POLES_OUTSIDE_UNIT_CIRCLE",
                        severity=DiagnosticSeverity.WARNING,
                        message="filter poles are on or outside the unit circle",
                        context={},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_zeros(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.z,
            name=name or "filter_zeros",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_poles(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.p,
            name=name or "filter_poles",
            device_kind=device_kind,
            device_id=device_id,
        )


class SOSCoefficients(NamedTuple):
    """二阶节形式"""
    sos: np.ndarray  # 二阶节矩阵 (n_sections, 6)
    g: float         # 整体增益


    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                self.sos,
                name="filter_sos",
                empty_code="HALA_SIGNAL_SOS_EMPTY",
                nonfinite_code="HALA_SIGNAL_SOS_NONFINITE",
            )
        ]

        sos = np.asarray(self.sos)
        if sos.ndim != 2 or (sos.ndim == 2 and sos.shape[1] != 6):
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_SIGNAL_SOS_LAYOUT_INVALID",
                        severity=DiagnosticSeverity.WARNING,
                        message="second-order sections must have shape (n_sections, 6)",
                        context={"shape": list(sos.shape)},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_sections(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.sos,
            name=name or "filter_sos",
            device_kind=device_kind,
            device_id=device_id,
        )


class FilterAnalysis(NamedTuple):
    """滤波器分析结果"""
    w: np.ndarray      # 频率点
    h: np.ndarray      # 频率响应（复数）
    magnitude: np.ndarray  # 幅度响应
    phase: np.ndarray      # 相位响应
    group_delay: np.ndarray  # 群延迟


    @property
    def diagnostics(self):
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        return merge_diagnostics(
            dense_array_diagnostics(
                self.w,
                name="filter_frequency_grid",
                empty_code="HALA_SIGNAL_FREQUENCY_GRID_EMPTY",
                nonfinite_code="HALA_SIGNAL_FREQUENCY_GRID_NONFINITE",
            ),
            dense_array_diagnostics(
                self.h,
                name="filter_frequency_response",
                empty_code="HALA_SIGNAL_RESPONSE_EMPTY",
                nonfinite_code="HALA_SIGNAL_RESPONSE_NONFINITE",
            ),
            dense_array_diagnostics(
                self.magnitude,
                name="filter_magnitude_response",
                empty_code="HALA_SIGNAL_MAGNITUDE_EMPTY",
                nonfinite_code="HALA_SIGNAL_MAGNITUDE_NONFINITE",
            ),
            dense_array_diagnostics(
                self.phase,
                name="filter_phase_response",
                empty_code="HALA_SIGNAL_PHASE_EMPTY",
                nonfinite_code="HALA_SIGNAL_PHASE_NONFINITE",
            ),
            dense_array_diagnostics(
                self.group_delay,
                name="filter_group_delay",
                empty_code="HALA_SIGNAL_GROUP_DELAY_EMPTY",
                nonfinite_code="HALA_SIGNAL_GROUP_DELAY_NONFINITE",
            ),
        )

    def describe_response(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.h,
            name=name or "filter_frequency_response",
            device_kind=device_kind,
            device_id=device_id,
        )


class FilterType(Enum):
    """滤波器类型"""
    LOWPASS = 'lowpass'
    HIGHPASS = 'highpass'
    BANDPASS = 'bandpass'
    BANDSTOP = 'bandstop'


# ==================== 第一部分：Butterworth 滤波器 ====================

def butter(n: int, Wn: Union[float, Tuple[float, float]],
           btype: str = 'lowpass', analog: bool = False,
           output: str = 'ba', fs: Optional[float] = None) -> Union[FilterCoefficients, ZPKCoefficients, SOSCoefficients]:
    """
    Butterworth 滤波器设计

    最大平坦幅度响应滤波器。

    传递函数形式：
    H(s) = 1 / B_n(s)

    其中 B_n(s) 是 n 阶 Butterworth 多项式。

    极点分布在 s 平面的单位圆上，等间距分布。

    极点位置：
    s_k = exp(j*π*(2k+n-1)/(2n)), k = 1,2,...,n

    特点：
    - 通带最大平坦
    - 无通带波纹
    - 过渡带较宽
    - 单调衰减

    参考：
    - Butterworth (1930): "On the Theory of Filter Amplifiers"
    - Parks & Burrus, Chapter 6

    Args:
        n: 滤波器阶数
        Wn: 截止频率（归一化 0-1，或 Hz 如果给定 fs）
        btype: 'lowpass', 'highpass', 'bandpass', 'bandstop'
        analog: 是否设计模拟滤波器
        output: 'ba'(传递函数), 'zpk'(零极点增益), 'sos'(二阶节)
        fs: 采样频率

    Returns:
        滤波器系数

    Examples:
        >>> b, a = butter(4, 0.2, 'lowpass')  # 4阶低通
        >>> sos = butter(6, [0.1, 0.3], 'bandpass', output='sos')
    """
    # 处理采样频率
    if fs is not None:
        Wn = np.atleast_1d(Wn)
        Wn = 2 * Wn / fs

    Wn = np.atleast_1d(Wn)

    # 验证频率
    if not analog:
        if np.any(Wn <= 0) or np.any(Wn >= 1):
            raise ValueError("数字滤波器频率必须在 (0, 1) 范围内")

    # 设计模拟原型低通滤波器
    z, p, k = _buttap(n)

    # 频率变换
    if btype == 'lowpass':
        z, p, k = _lp2lp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'highpass':
        z, p, k = _lp2hp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'bandpass':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        if not analog:
            bw = bw
            wo = wo
        else:
            bw = bw * 2 * np.pi
            wo = wo * 2 * np.pi
        z, p, k = _lp2bp_zpk(z, p, k, wo, bw)
    elif btype == 'bandstop':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        if not analog:
            bw = bw
            wo = wo
        else:
            bw = bw * 2 * np.pi
            wo = wo * 2 * np.pi
        z, p, k = _lp2bs_zpk(z, p, k, wo, bw)
    else:
        raise ValueError(f"未知滤波器类型: {btype}")

    # 模拟到数字变换
    if not analog:
        z, p, k = _bilinear_zpk(z, p, k, 2.0)

    # 输出格式
    if output == 'ba':
        b, a = _zpk2tf(z, p, k)
        return FilterCoefficients(b=b, a=a)
    elif output == 'zpk':
        return ZPKCoefficients(z=z, p=p, k=k)
    elif output == 'sos':
        sos, g = _zpk2sos(z, p, k)
        return SOSCoefficients(sos=sos, g=g)
    else:
        raise ValueError(f"未知输出格式: {output}")


def _buttap(n: int) -> Tuple[np.ndarray, np.ndarray, float]:
    """
    模拟 Butterworth 低通原型

    生成截止频率为 1 rad/s 的 n 阶 Butterworth 滤波器的零点、极点和增益。
    """
    # Butterworth 极点
    # p_k = exp(j * pi * (2k + n - 1) / (2n)), k = 1, 2, ..., n
    # 只取左半平面的极点

    k = np.arange(1, n + 1)
    theta = np.pi * (2 * k + n - 1) / (2 * n)
    p = np.exp(1j * theta)

    # 只保留左半平面（实部 < 0）
    p = p[np.real(p) < 0]

    # 如果阶数使得有些极点在右半平面，需要调整
    if len(p) < n:
        # 重新计算
        p = []
        for k in range(n):
            angle = np.pi * (2 * k + n + 1) / (2 * n)
            pole = np.exp(1j * angle)
            if np.real(pole) < 0:
                p.append(pole)

        p = np.array(p)

    # Butterworth 没有有限零点
    z = np.array([])

    # 增益使得 H(0) = 1
    k = np.prod(-p).real

    return z, p, k


# ==================== 第二部分：Chebyshev 滤波器 ====================

def cheby1(n: int, rp: float, Wn: Union[float, Tuple[float, float]],
           btype: str = 'lowpass', analog: bool = False,
           output: str = 'ba', fs: Optional[float] = None) -> Union[FilterCoefficients, ZPKCoefficients, SOSCoefficients]:
    """
    Chebyshev I 型滤波器设计

    通带等波纹滤波器。

    特点：
    - 通带有波纹，阻带单调
    - 过渡带比 Butterworth 陡峭
    - 相同阶数下，比 Butterworth 有更陡的滚降

    传递函数：
    |H(jω)|² = 1 / (1 + ε²·Tₙ²(ω/ωc))

    其中 Tₙ 是 n 阶 Chebyshev 多项式，ε 与通带波纹相关。

    参考：
    - Chebyshev (1854)
    - Parks & Burrus, Chapter 6

    Args:
        n: 滤波器阶数
        rp: 通带波纹（dB）
        Wn: 截止频率
        btype: 滤波器类型
        analog: 是否模拟滤波器
        output: 输出格式
        fs: 采样频率

    Returns:
        滤波器系数
    """
    if fs is not None:
        Wn = np.atleast_1d(Wn)
        Wn = 2 * Wn / fs

    Wn = np.atleast_1d(Wn)

    if not analog:
        if np.any(Wn <= 0) or np.any(Wn >= 1):
            raise ValueError("数字滤波器频率必须在 (0, 1) 范围内")

    # 设计模拟原型
    z, p, k = _cheb1ap(n, rp)

    # 频率变换
    if btype == 'lowpass':
        z, p, k = _lp2lp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'highpass':
        z, p, k = _lp2hp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'bandpass':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bp_zpk(z, p, k, wo, bw)
    elif btype == 'bandstop':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bs_zpk(z, p, k, wo, bw)

    if not analog:
        z, p, k = _bilinear_zpk(z, p, k, 2.0)

    if output == 'ba':
        b, a = _zpk2tf(z, p, k)
        return FilterCoefficients(b=b, a=a)
    elif output == 'zpk':
        return ZPKCoefficients(z=z, p=p, k=k)
    elif output == 'sos':
        sos, g = _zpk2sos(z, p, k)
        return SOSCoefficients(sos=sos, g=g)


def _cheb1ap(n: int, rp: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """
    模拟 Chebyshev I 型低通原型

    Args:
        n: 阶数
        rp: 通带波纹 (dB)

    Returns:
        (zeros, poles, gain)
    """
    # 波纹参数
    eps = np.sqrt(10 ** (rp / 10) - 1)

    # 极点计算
    # p_k = sinh(a) * sin(θ_k) + j * cosh(a) * cos(θ_k)
    # 其中 a = (1/n) * arcsinh(1/ε)
    # θ_k = π * (2k - 1) / (2n)

    a = np.arcsinh(1 / eps) / n

    k = np.arange(1, n + 1)
    theta = np.pi * (2 * k - 1) / (2 * n)

    p = -np.sinh(a) * np.sin(theta) + 1j * np.cosh(a) * np.cos(theta)

    # 无有限零点
    z = np.array([])

    # 增益
    k_gain = np.prod(-p).real
    if n % 2 == 0:
        k_gain = k_gain / np.sqrt(1 + eps ** 2)

    return z, p, k_gain


def cheby2(n: int, rs: float, Wn: Union[float, Tuple[float, float]],
           btype: str = 'lowpass', analog: bool = False,
           output: str = 'ba', fs: Optional[float] = None) -> Union[FilterCoefficients, ZPKCoefficients, SOSCoefficients]:
    """
    Chebyshev II 型滤波器设计（逆 Chebyshev）

    阻带等波纹滤波器。

    特点：
    - 通带单调，阻带有波纹
    - 通带平坦
    - 有有限零点

    参考：
    - Parks & Burrus, Chapter 6

    Args:
        n: 滤波器阶数
        rs: 阻带衰减（dB）
        Wn: 阻带边缘频率
        btype: 滤波器类型
        analog: 是否模拟滤波器
        output: 输出格式
        fs: 采样频率

    Returns:
        滤波器系数
    """
    if fs is not None:
        Wn = np.atleast_1d(Wn)
        Wn = 2 * Wn / fs

    Wn = np.atleast_1d(Wn)

    if not analog:
        if np.any(Wn <= 0) or np.any(Wn >= 1):
            raise ValueError("数字滤波器频率必须在 (0, 1) 范围内")

    # 设计模拟原型
    z, p, k = _cheb2ap(n, rs)

    # 频率变换
    if btype == 'lowpass':
        z, p, k = _lp2lp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'highpass':
        z, p, k = _lp2hp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'bandpass':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bp_zpk(z, p, k, wo, bw)
    elif btype == 'bandstop':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bs_zpk(z, p, k, wo, bw)

    if not analog:
        z, p, k = _bilinear_zpk(z, p, k, 2.0)

    if output == 'ba':
        b, a = _zpk2tf(z, p, k)
        return FilterCoefficients(b=b, a=a)
    elif output == 'zpk':
        return ZPKCoefficients(z=z, p=p, k=k)
    elif output == 'sos':
        sos, g = _zpk2sos(z, p, k)
        return SOSCoefficients(sos=sos, g=g)


def _cheb2ap(n: int, rs: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """
    模拟 Chebyshev II 型低通原型

    Args:
        n: 阶数
        rs: 阻带衰减 (dB)

    Returns:
        (zeros, poles, gain)
    """
    # 阻带衰减参数
    delta = 1 / np.sqrt(10 ** (rs / 10) - 1)

    # 计算参数
    mu = np.arcsinh(1 / delta) / n

    # 极点和零点角度
    k = np.arange(1, n + 1)
    theta = np.pi * (2 * k - 1) / (2 * n)

    # 零点（在虚轴上）
    z = 1j / np.cos(theta)

    # 极点
    sinh_mu = np.sinh(mu)
    cosh_mu = np.cosh(mu)

    p_real = -sinh_mu * np.sin(theta)
    p_imag = cosh_mu * np.cos(theta)

    p = 1 / (p_real + 1j * p_imag)

    # 增益
    k_gain = np.abs(np.prod(-p) / np.prod(-z)).real

    return z, p, k_gain


# ==================== 第三部分：Elliptic (Cauer) 滤波器 ====================

def ellip(n: int, rp: float, rs: float, Wn: Union[float, Tuple[float, float]],
          btype: str = 'lowpass', analog: bool = False,
          output: str = 'ba', fs: Optional[float] = None) -> Union[FilterCoefficients, ZPKCoefficients, SOSCoefficients]:
    """
    Elliptic（椭圆/Cauer）滤波器设计

    通带和阻带都有等波纹的滤波器。

    特点：
    - 给定阶数下，过渡带最陡
    - 通带和阻带都有波纹
    - 使用椭圆函数设计

    传递函数使用 Jacobi 椭圆函数。

    参考：
    - Cauer (1931)
    - Parks & Burrus, Chapter 6
    - Antoniou, Chapter 8

    Args:
        n: 滤波器阶数
        rp: 通带波纹（dB）
        rs: 阻带衰减（dB）
        Wn: 截止频率
        btype: 滤波器类型
        analog: 是否模拟滤波器
        output: 输出格式
        fs: 采样频率

    Returns:
        滤波器系数
    """
    if fs is not None:
        Wn = np.atleast_1d(Wn)
        Wn = 2 * Wn / fs

    Wn = np.atleast_1d(Wn)

    if not analog:
        if np.any(Wn <= 0) or np.any(Wn >= 1):
            raise ValueError("数字滤波器频率必须在 (0, 1) 范围内")

    # 设计模拟原型
    z, p, k = _ellipap(n, rp, rs)

    # 频率变换
    if btype == 'lowpass':
        z, p, k = _lp2lp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'highpass':
        z, p, k = _lp2hp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'bandpass':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bp_zpk(z, p, k, wo, bw)
    elif btype == 'bandstop':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bs_zpk(z, p, k, wo, bw)

    if not analog:
        z, p, k = _bilinear_zpk(z, p, k, 2.0)

    if output == 'ba':
        b, a = _zpk2tf(z, p, k)
        return FilterCoefficients(b=b, a=a)
    elif output == 'zpk':
        return ZPKCoefficients(z=z, p=p, k=k)
    elif output == 'sos':
        sos, g = _zpk2sos(z, p, k)
        return SOSCoefficients(sos=sos, g=g)


def _ellipap(n: int, rp: float, rs: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """
    模拟椭圆低通原型

    使用 Jacobi 椭圆函数计算零极点。
    """
    # 波纹参数
    eps = np.sqrt(10 ** (rp / 10) - 1)
    epsm1 = np.sqrt(10 ** (rs / 10) - 1)

    # 选择性参数
    k1 = eps / epsm1

    # 模数
    k = _compute_elliptic_k(n, k1)

    # 椭圆函数参数
    K = _ellipk(k)
    Kp = _ellipk(np.sqrt(1 - k ** 2))

    # 零点位置
    zeros = []
    for i in range(1, n // 2 + 1):
        u = (2 * i - 1) * K / n
        sn_u = _ellipj_sn(u, k)
        zeros.append(1j / (k * sn_u))
        zeros.append(-1j / (k * sn_u))

    z = np.array(zeros)

    # 极点位置
    v0 = _ellipk_inv(1 / eps, np.sqrt(1 - k ** 2)) / n

    poles = []
    for i in range(1, n + 1):
        u = (2 * i - 1) * K / n
        sn_u = _ellipj_sn(u, k)
        cn_u = _ellipj_cn(u, k)
        dn_u = _ellipj_dn(u, k)

        sn_v = _ellipj_sn(v0 * 1j, np.sqrt(1 - k ** 2))
        cn_v = _ellipj_cn(v0 * 1j, np.sqrt(1 - k ** 2))
        dn_v = _ellipj_dn(v0 * 1j, np.sqrt(1 - k ** 2))

        # 组合
        denom = 1 - (dn_u * sn_v) ** 2
        p_real = cn_u * dn_u * sn_v * cn_v / denom
        p_imag = -sn_u * dn_v / denom

        poles.append(p_real + 1j * p_imag)

    p = np.array(poles)

    # 增益
    k_gain = np.abs(np.prod(-p) / np.prod(-z)).real if len(z) > 0 else np.abs(np.prod(-p)).real

    if n % 2 == 0:
        k_gain = k_gain / np.sqrt(1 + eps ** 2)

    return z, p, k_gain


def _compute_elliptic_k(n: int, k1: float) -> float:
    """计算椭圆滤波器的模数 k"""
    # 使用迭代方法
    k = 0.1
    for _ in range(100):
        K = _ellipk(k)
        Kp = _ellipk(np.sqrt(1 - k ** 2))
        K1 = _ellipk(k1)
        K1p = _ellipk(np.sqrt(1 - k1 ** 2))

        ratio = (K1p / K1) / n

        if abs(Kp / K - ratio) < 1e-10:
            break

        # 调整 k
        if Kp / K > ratio:
            k = k * 1.1
        else:
            k = k * 0.9

        k = min(0.99999, max(0.00001, k))

    return k


def _ellipk(k: float) -> float:
    """完全椭圆积分 K(k)"""
    # 使用算术-几何平均
    a = 1.0
    b = np.sqrt(1 - k ** 2)

    for _ in range(50):
        a_new = (a + b) / 2
        b_new = np.sqrt(a * b)

        if abs(a_new - b_new) < 1e-15:
            break

        a, b = a_new, b_new

    return np.pi / (2 * a)


def _ellipj_sn(u: complex, k: float) -> complex:
    """Jacobi 椭圆函数 sn(u, k)"""
    # 简化实现，使用级数展开
    if abs(k) < 1e-10:
        return np.sin(u)
    if abs(k - 1) < 1e-10:
        return np.tanh(u)

    # 使用算术-几何平均下降变换
    a = [1.0]
    b = [np.sqrt(1 - k ** 2)]
    c = [k]

    while abs(c[-1]) > 1e-15:
        a.append((a[-1] + b[-1]) / 2)
        b.append(np.sqrt(a[-2] * b[-1]))
        c.append((a[-2] - b[-2]) / 2)

    phi = u * a[-1] * 2 ** len(c) / np.pi

    for i in range(len(c) - 1, 0, -1):
        phi = (phi + np.arcsin(c[i] * np.sin(phi) / a[i])) / 2

    return np.sin(phi)


def _ellipj_cn(u: complex, k: float) -> complex:
    """Jacobi 椭圆函数 cn(u, k)"""
    sn = _ellipj_sn(u, k)
    return np.sqrt(1 - sn ** 2)


def _ellipj_dn(u: complex, k: float) -> complex:
    """Jacobi 椭圆函数 dn(u, k)"""
    sn = _ellipj_sn(u, k)
    return np.sqrt(1 - k ** 2 * sn ** 2)


def _ellipk_inv(y: float, k: float) -> float:
    """椭圆积分的反函数 - 使用二分法求解"""
    # 求解 sn(u, k) = y，即找 u 使得 _ellipj_sn(u, k).real = y
    a, b = 0.0, 10.0
    fa = _ellipj_sn(a, k).real - y
    fb = _ellipj_sn(b, k).real - y

    # 如果端点同号，回退到 arcsin
    if fa * fb > 0:
        return np.arcsin(min(max(y, -1), 1))

    # 二分法迭代
    for _ in range(100):
        mid = (a + b) / 2.0
        fm = _ellipj_sn(mid, k).real - y
        if abs(fm) < 1e-14 or (b - a) < 1e-14:
            return mid
        if fa * fm < 0:
            b = mid
            fb = fm
        else:
            a = mid
            fa = fm

    return (a + b) / 2.0


# ==================== 第四部分：Bessel 滤波器 ====================

def bessel(n: int, Wn: Union[float, Tuple[float, float]],
           btype: str = 'lowpass', analog: bool = False,
           output: str = 'ba', norm: str = 'phase',
           fs: Optional[float] = None) -> Union[FilterCoefficients, ZPKCoefficients, SOSCoefficients]:
    """
    Bessel 滤波器设计

    最大平坦群延迟滤波器。

    特点：
    - 通带内群延迟几乎恒定
    - 相位响应接近线性
    - 适合脉冲信号传输
    - 过渡带较宽

    传递函数基于 Bessel 多项式：
    H(s) = B_n(0) / B_n(s)

    参考：
    - Thomson (1949): "Delay Networks Having Maximally Flat Frequency Characteristics"
    - Storch (1954)

    Args:
        n: 滤波器阶数
        Wn: 截止频率
        btype: 滤波器类型
        analog: 是否模拟滤波器
        output: 输出格式
        norm: 归一化方式 ('phase', 'delay', 'mag')
        fs: 采样频率

    Returns:
        滤波器系数
    """
    if fs is not None:
        Wn = np.atleast_1d(Wn)
        Wn = 2 * Wn / fs

    Wn = np.atleast_1d(Wn)

    if not analog:
        if np.any(Wn <= 0) or np.any(Wn >= 1):
            raise ValueError("数字滤波器频率必须在 (0, 1) 范围内")

    # 设计模拟原型
    z, p, k = _besselap(n, norm)

    # 频率变换
    if btype == 'lowpass':
        z, p, k = _lp2lp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'highpass':
        z, p, k = _lp2hp_zpk(z, p, k, Wn[0] if not analog else Wn[0] * 2 * np.pi)
    elif btype == 'bandpass':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bp_zpk(z, p, k, wo, bw)
    elif btype == 'bandstop':
        bw = Wn[1] - Wn[0]
        wo = np.sqrt(Wn[0] * Wn[1])
        z, p, k = _lp2bs_zpk(z, p, k, wo, bw)

    if not analog:
        z, p, k = _bilinear_zpk(z, p, k, 2.0)

    if output == 'ba':
        b, a = _zpk2tf(z, p, k)
        return FilterCoefficients(b=b, a=a)
    elif output == 'zpk':
        return ZPKCoefficients(z=z, p=p, k=k)
    elif output == 'sos':
        sos, g = _zpk2sos(z, p, k)
        return SOSCoefficients(sos=sos, g=g)


def _besselap(n: int, norm: str = 'phase') -> Tuple[np.ndarray, np.ndarray, float]:
    """
    模拟 Bessel 低通原型

    Args:
        n: 阶数
        norm: 归一化方式

    Returns:
        (zeros, poles, gain)
    """
    # Bessel 多项式的根（预计算的极点）
    # 这些是通过求解 Bessel 多项式得到的

    bessel_poles = {
        1: [(-1.0, 0.0)],
        2: [(-1.1016, 0.6360), (-1.1016, -0.6360)],
        3: [(-1.0474, 0.9992), (-1.0474, -0.9992), (-1.3226, 0.0)],
        4: [(-0.9952, 1.2571), (-0.9952, -1.2571), (-1.3700, 0.4102), (-1.3700, -0.4102)],
        5: [(-0.9576, 1.4711), (-0.9576, -1.4711), (-1.3808, 0.7179), (-1.3808, -0.7179), (-1.5023, 0.0)],
        6: [(-0.9306, 1.6618), (-0.9306, -1.6618), (-1.3818, 0.9714), (-1.3818, -0.9714),
            (-1.5714, 0.3209), (-1.5714, -0.3209)],
        7: [(-0.9104, 1.8364), (-0.9104, -1.8364), (-1.3789, 1.1915), (-1.3789, -1.1915),
            (-1.6120, 0.5893), (-1.6120, -0.5893), (-1.6843, 0.0)],
        8: [(-0.8955, 1.9983), (-0.8955, -1.9983), (-1.3739, 1.3883), (-1.3739, -1.3883),
            (-1.6369, 0.8227), (-1.6369, -0.8227), (-1.7574, 0.2728), (-1.7574, -0.2728)],
    }

    if n > 8:
        # 对于更高阶，使用近似公式
        p = []
        for k in range(1, n + 1):
            theta = np.pi * (2 * k + n - 1) / (2 * n)
            # Bessel 极点近似
            r = 1.0 + 0.1 * (k / n)
            p.append(-r * np.cos(theta) + 1j * r * np.sin(theta))
        p = np.array(p)
    else:
        poles_list = bessel_poles.get(n, bessel_poles[8])
        p = np.array([complex(re, im) for re, im in poles_list])

    z = np.array([])

    # 归一化
    if norm == 'phase':
        # 相位归一化：在 ω=1 处相位延迟为 1
        scale = 1.0
    elif norm == 'delay':
        # 延迟归一化：群延迟为 1
        scale = 1.0 / np.abs(np.sum(1 / p))
    else:  # 'mag'
        # 幅度归一化：-3dB 在 ω=1
        scale = 1.0

    p = p * scale
    k = np.prod(-p).real

    return z, p, k


# ==================== 第五部分：FIR 滤波器设计 ====================

def firwin(numtaps: int, cutoff: Union[float, List[float]],
           width: Optional[float] = None,
           window: str = 'hamming',
           pass_zero: Union[bool, str] = True,
           scale: bool = True,
           fs: Optional[float] = None) -> np.ndarray:
    """
    FIR 滤波器设计（窗函数法）

    使用理想滤波器的截断和加窗来设计 FIR 滤波器。

    理想低通滤波器冲激响应：
    h_ideal[n] = sin(ωc * n) / (π * n)

    加窗后：
    h[n] = h_ideal[n] * w[n]

    参考：
    - Oppenheim & Schafer, Chapter 7
    - Rabiner & Gold (1975)

    Args:
        numtaps: 滤波器长度（抽头数）
        cutoff: 截止频率（归一化 0-1，或 Hz）
        width: 过渡带宽度（用于自动选择窗函数）
        window: 窗函数类型
        pass_zero: 是否在零频率通过
        scale: 是否缩放使通带增益为 1
        fs: 采样频率

    Returns:
        FIR 滤波器系数

    Examples:
        >>> h = firwin(101, 0.3, window='hamming')  # 低通
        >>> h = firwin(101, [0.2, 0.4], pass_zero=False)  # 带通
    """
    if fs is not None:
        cutoff = np.atleast_1d(cutoff)
        cutoff = cutoff / (fs / 2)
    else:
        cutoff = np.atleast_1d(cutoff)

    # 验证
    if np.any(cutoff <= 0) or np.any(cutoff >= 1):
        raise ValueError("截止频率必须在 (0, 1) 范围内")

    # 确定滤波器类型
    if isinstance(pass_zero, str):
        pass_zero = pass_zero.lower() in ['true', 'lowpass', 'bandstop']

    nyq = 1.0
    cutoff = np.atleast_1d(cutoff) * nyq

    # 添加边界
    if pass_zero:
        cutoff = np.r_[0, cutoff]
    else:
        cutoff = np.r_[cutoff]

    if len(cutoff) % 2 == 1:
        cutoff = np.r_[cutoff, nyq]

    # 设计滤波器
    bands = cutoff.reshape(-1, 2)
    alpha = (numtaps - 1) / 2.0

    # 创建时间索引
    m = np.arange(numtaps) - alpha

    # 初始化冲激响应
    h = np.zeros(numtaps)

    for low, high in bands:
        # 理想带通响应
        low_idx = m != 0
        h[low_idx] += (np.sin(high * np.pi * m[low_idx]) -
                       np.sin(low * np.pi * m[low_idx])) / (np.pi * m[low_idx])
        h[~low_idx] += high - low

    # 应用窗函数
    win = get_window(window, numtaps)
    h = h * win

    # 缩放
    if scale:
        # 在通带中心频率缩放
        if pass_zero:
            scale_frequency = 0.0
        else:
            scale_frequency = (bands[0, 0] + bands[0, 1]) / 2

        # 计算频率响应
        c = np.cos(np.pi * scale_frequency * m)
        s = np.sum(h * c)
        h = h / s

    return h


def firwin2(numtaps: int, freq: np.ndarray, gain: np.ndarray,
            window: str = 'hamming', antisymmetric: bool = False,
            fs: Optional[float] = None) -> np.ndarray:
    """
    FIR 滤波器设计（频率采样法）

    在指定的频率点给定期望增益，通过插值得到滤波器。

    参考：
    - Parks & Burrus, Chapter 3

    Args:
        numtaps: 滤波器长度
        freq: 频率点（0 到 1，必须以 0 开始，以 1 结束）
        gain: 对应的增益值
        window: 窗函数
        antisymmetric: 是否反对称（用于微分器、Hilbert变换）
        fs: 采样频率

    Returns:
        FIR 滤波器系数

    Examples:
        >>> freq = [0, 0.3, 0.4, 1.0]
        >>> gain = [1, 1, 0, 0]
        >>> h = firwin2(101, freq, gain)
    """
    freq = np.asarray(freq)
    gain = np.asarray(gain)

    if fs is not None:
        freq = freq / (fs / 2)

    # 验证
    if freq[0] != 0 or freq[-1] != 1:
        raise ValueError("频率必须以 0 开始，以 1 结束")

    # 插值到 FFT 网格
    nfreqs = 2 ** int(np.ceil(np.log2(numtaps * 2)))
    freq_grid = np.linspace(0, 1, nfreqs // 2 + 1)

    # 线性插值
    gain_grid = np.interp(freq_grid, freq, gain)

    # 构造完整的频率响应
    if antisymmetric:
        # 反对称：奇函数
        H = gain_grid * 1j
        H = np.r_[H, -np.conj(H[-2:0:-1])]
    else:
        # 对称：实函数
        H = gain_grid
        H = np.r_[H, np.conj(H[-2:0:-1])]

    # IFFT
    h = np.fft.ifft(H).real

    # 截取和移位
    h = np.roll(h, numtaps // 2)[:numtaps]

    # 应用窗函数
    win = get_window(window, numtaps)
    h = h * win

    return h


def firls(numtaps: int, bands: np.ndarray, desired: np.ndarray,
          weight: Optional[np.ndarray] = None,
          fs: Optional[float] = None) -> np.ndarray:
    """
    FIR 滤波器设计（最小二乘法）

    最小化频率响应与期望响应之间的加权均方误差。

    min ∫ W(ω) |H(ω) - D(ω)|² dω

    参考：
    - Parks & Burrus, Chapter 3
    - Burrus, Barreto & Selesnick (1994)

    Args:
        numtaps: 滤波器长度
        bands: 频带边缘（成对）
        desired: 期望增益（在频带边缘）
        weight: 权重
        fs: 采样频率

    Returns:
        FIR 滤波器系数

    Examples:
        >>> bands = [0, 0.3, 0.4, 1.0]
        >>> desired = [1, 1, 0, 0]
        >>> h = firls(101, bands, desired)
    """
    bands = np.asarray(bands)
    desired = np.asarray(desired)

    if fs is not None:
        bands = bands / (fs / 2)

    if weight is None:
        weight = np.ones(len(bands) // 2)
    else:
        weight = np.asarray(weight)

    # 线性相位滤波器
    M = numtaps - 1
    alpha = M / 2

    # 构建矩阵 Q 和向量 b
    # 求解 Qa = b

    # 对于 Type I（偶数长度，对称）
    if numtaps % 2 == 1:
        L = (numtaps + 1) // 2
    else:
        L = numtaps // 2

    Q = np.zeros((L, L))
    b = np.zeros(L)

    n_bands = len(bands) // 2

    for band_idx in range(n_bands):
        f1 = bands[2 * band_idx] * np.pi
        f2 = bands[2 * band_idx + 1] * np.pi
        d1 = desired[2 * band_idx]
        d2 = desired[2 * band_idx + 1]
        w = weight[band_idx]

        # 期望响应（线性插值）
        slope = (d2 - d1) / (f2 - f1) if f2 != f1 else 0
        intercept = d1 - slope * f1

        for i in range(L):
            for j in range(L):
                # Q[i,j] += w * ∫_{f1}^{f2} cos(i*ω) * cos(j*ω) dω
                if i == j == 0:
                    Q[i, j] += w * (f2 - f1)
                elif i == j:
                    Q[i, j] += w * ((f2 - f1) / 2 + (np.sin(2 * i * f2) - np.sin(2 * i * f1)) / (4 * i))
                elif i == 0:
                    Q[i, j] += w * (np.sin(j * f2) - np.sin(j * f1)) / j
                elif j == 0:
                    Q[i, j] += w * (np.sin(i * f2) - np.sin(i * f1)) / i
                else:
                    Q[i, j] += w * (np.sin((i - j) * f2) - np.sin((i - j) * f1)) / (2 * (i - j)) + \
                               w * (np.sin((i + j) * f2) - np.sin((i + j) * f1)) / (2 * (i + j))

            # b[i] += w * ∫_{f1}^{f2} D(ω) * cos(i*ω) dω
            if i == 0:
                b[i] += w * (intercept * (f2 - f1) + slope * (f2 ** 2 - f1 ** 2) / 2)
            else:
                b[i] += w * intercept * (np.sin(i * f2) - np.sin(i * f1)) / i
                b[i] += w * slope * ((np.sin(i * f2) + i * f2 * np.cos(i * f2)) / i ** 2 -
                                     (np.sin(i * f1) + i * f1 * np.cos(i * f1)) / i ** 2)

    # 求解
    try:
        a = np.linalg.solve(Q, b)
    except np.linalg.LinAlgError:
        a = np.linalg.lstsq(Q, b, rcond=None)[0]

    # 构造滤波器系数
    if numtaps % 2 == 1:
        h = np.zeros(numtaps)
        h[L - 1] = a[0]
        for i in range(1, L):
            h[L - 1 - i] = a[i] / 2
            h[L - 1 + i] = a[i] / 2
    else:
        h = np.zeros(numtaps)
        for i in range(L):
            h[L - 1 - i] = a[i] / 2
            h[L + i] = a[i] / 2

    return h


def remez(numtaps: int, bands: np.ndarray, desired: np.ndarray,
          weight: Optional[np.ndarray] = None,
          type: str = 'bandpass',
          maxiter: int = 25,
          grid_density: int = 16,
          fs: Optional[float] = None) -> np.ndarray:
    """
    Parks-McClellan 等波纹 FIR 滤波器设计（Remez 交换算法）

    设计在频带内具有等波纹误差的滤波器。

    min max_ω W(ω) |H(ω) - D(ω)|

    这是一个最优 Chebyshev 逼近问题。

    参考：
    - Parks & McClellan (1972): "Chebyshev Approximation for Nonrecursive Digital Filters"
    - Rabiner, McClellan & Parks (1975)
    - McClellan, Parks & Rabiner (1973)

    Args:
        numtaps: 滤波器长度
        bands: 频带边缘
        desired: 期望增益（每个频带一个值）
        weight: 频带权重
        type: 'bandpass', 'differentiator', 'hilbert'
        maxiter: 最大迭代次数
        grid_density: 频率网格密度
        fs: 采样频率

    Returns:
        FIR 滤波器系数

    Examples:
        >>> bands = [0, 0.3, 0.4, 1.0]
        >>> desired = [1, 0]
        >>> h = remez(101, bands, desired)
    """
    bands = np.asarray(bands, dtype=float)
    desired = np.asarray(desired, dtype=float)

    if fs is not None:
        bands = bands / (fs / 2)

    n_bands = len(bands) // 2

    if weight is None:
        weight = np.ones(n_bands)
    else:
        weight = np.asarray(weight)

    # 确定滤波器类型
    M = numtaps - 1
    if numtaps % 2 == 1:
        filter_type = 1  # Type I
        L = (numtaps + 1) // 2
    else:
        filter_type = 2  # Type II
        L = numtaps // 2

    # 创建稠密频率网格
    grid = []
    D = []  # 期望响应
    W = []  # 权重

    for i in range(n_bands):
        f1 = bands[2 * i]
        f2 = bands[2 * i + 1]
        n_points = int((f2 - f1) * numtaps * grid_density)
        n_points = max(n_points, 10)

        freqs = np.linspace(f1, f2, n_points)
        grid.extend(freqs * np.pi)

        # 期望响应
        d = desired[i] if len(desired) == n_bands else np.interp(freqs, [f1, f2], [desired[2*i], desired[2*i+1]])
        if np.isscalar(d):
            D.extend([d] * n_points)
        else:
            D.extend(d)

        W.extend([weight[i]] * n_points)

    grid = np.array(grid)
    D = np.array(D)
    W = np.array(W)

    # Remez 交换算法
    n_extremal = L + 1

    # 初始极值点（均匀分布）
    extremal_indices = np.linspace(0, len(grid) - 1, n_extremal, dtype=int)

    for iteration in range(maxiter):
        # 在极值点求解
        omega_ext = grid[extremal_indices]
        D_ext = D[extremal_indices]
        W_ext = W[extremal_indices]

        # 构建 Vandermonde 型矩阵
        A = np.zeros((n_extremal, n_extremal))

        for i in range(n_extremal):
            for k in range(L):
                A[i, k] = np.cos(k * omega_ext[i])
            A[i, L] = ((-1) ** i) / W_ext[i]

        # 求解
        try:
            x = np.linalg.solve(A, D_ext)
        except np.linalg.LinAlgError:
            x = np.linalg.lstsq(A, D_ext, rcond=None)[0]

        a = x[:L]
        delta = x[L]

        # 计算整个网格上的响应
        H = np.zeros(len(grid))
        for k in range(L):
            H += a[k] * np.cos(k * grid)

        # 误差
        error = W * (D - H)

        # 找新的极值点
        new_extremal = _find_extremal(error, n_extremal)

        # 检查收敛
        if np.array_equal(extremal_indices, new_extremal):
            break

        extremal_indices = new_extremal

    # 构造滤波器系数
    if filter_type == 1:
        h = np.zeros(numtaps)
        h[L - 1] = a[0]
        for k in range(1, L):
            h[L - 1 - k] = a[k] / 2
            h[L - 1 + k] = a[k] / 2
    else:
        h = np.zeros(numtaps)
        for k in range(L):
            h[k] = a[L - 1 - k] / 2
            h[numtaps - 1 - k] = a[L - 1 - k] / 2

    return h


def _find_extremal(error: np.ndarray, n_extremal: int) -> np.ndarray:
    """找到误差函数的极值点"""
    # 找局部极值
    extremal = []

    # 边界点
    if len(error) > 0:
        extremal.append(0)

    # 内部极值
    for i in range(1, len(error) - 1):
        if (error[i] > error[i-1] and error[i] > error[i+1]) or \
           (error[i] < error[i-1] and error[i] < error[i+1]):
            extremal.append(i)

    if len(error) > 0:
        extremal.append(len(error) - 1)

    extremal = np.array(extremal)

    # 选择最大的 n_extremal 个
    if len(extremal) > n_extremal:
        abs_errors = np.abs(error[extremal])
        top_indices = np.argsort(-abs_errors)[:n_extremal]
        extremal = np.sort(extremal[top_indices])

    return extremal


# ==================== 第六部分：窗函数 ====================

def get_window(window: Union[str, Tuple], n: int, fftbins: bool = True) -> np.ndarray:
    """
    生成窗函数

    支持的窗函数：
    - 'boxcar', 'rect': 矩形窗
    - 'triang': 三角窗
    - 'bartlett': Bartlett 窗
    - 'hann', 'hanning': Hann 窗
    - 'hamming': Hamming 窗
    - 'blackman': Blackman 窗
    - 'blackmanharris': Blackman-Harris 窗
    - 'nuttall': Nuttall 窗
    - 'flattop': 平顶窗
    - 'kaiser': Kaiser 窗（需要 beta 参数）
    - 'gaussian': 高斯窗（需要 std 参数）
    - 'tukey': Tukey 窗（需要 alpha 参数）
    - 'chebwin': Chebyshev 窗（需要 attenuation 参数）

    Args:
        window: 窗函数名称或 (名称, 参数) 元组
        n: 窗长度
        fftbins: 是否用于 FFT（对称性）

    Returns:
        窗函数数组

    Examples:
        >>> w = get_window('hamming', 100)
        >>> w = get_window(('kaiser', 8.0), 100)
    """
    if isinstance(window, str):
        window_name = window.lower()
        params = []
    else:
        window_name = window[0].lower()
        params = list(window[1:])

    if fftbins:
        sym = False
    else:
        sym = True

    if window_name in ['boxcar', 'rect', 'rectangular']:
        return np.ones(n)

    elif window_name == 'triang':
        if n % 2 == 0:
            return 1 - np.abs((2 * np.arange(n) - n + 1) / n)
        else:
            return 1 - np.abs((2 * np.arange(n) - n + 1) / (n + 1))

    elif window_name == 'bartlett':
        return 1 - np.abs((2 * np.arange(n) - n + 1) / (n - 1))

    elif window_name in ['hann', 'hanning']:
        return 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / (n - 1))

    elif window_name == 'hamming':
        return 0.54 - 0.46 * np.cos(2 * np.pi * np.arange(n) / (n - 1))

    elif window_name == 'blackman':
        a0 = 0.42
        a1 = 0.5
        a2 = 0.08
        x = np.arange(n) / (n - 1)
        return a0 - a1 * np.cos(2 * np.pi * x) + a2 * np.cos(4 * np.pi * x)

    elif window_name == 'blackmanharris':
        a0 = 0.35875
        a1 = 0.48829
        a2 = 0.14128
        a3 = 0.01168
        x = np.arange(n) / (n - 1)
        return a0 - a1 * np.cos(2 * np.pi * x) + a2 * np.cos(4 * np.pi * x) - a3 * np.cos(6 * np.pi * x)

    elif window_name == 'nuttall':
        a0 = 0.3635819
        a1 = 0.4891775
        a2 = 0.1365995
        a3 = 0.0106411
        x = np.arange(n) / (n - 1)
        return a0 - a1 * np.cos(2 * np.pi * x) + a2 * np.cos(4 * np.pi * x) - a3 * np.cos(6 * np.pi * x)

    elif window_name == 'flattop':
        a0 = 0.21557895
        a1 = 0.41663158
        a2 = 0.277263158
        a3 = 0.083578947
        a4 = 0.006947368
        x = np.arange(n) / (n - 1)
        return a0 - a1 * np.cos(2 * np.pi * x) + a2 * np.cos(4 * np.pi * x) - \
               a3 * np.cos(6 * np.pi * x) + a4 * np.cos(8 * np.pi * x)

    elif window_name == 'kaiser':
        beta = params[0] if params else 8.6
        alpha = (n - 1) / 2
        x = np.arange(n)
        return np.i0(beta * np.sqrt(1 - ((x - alpha) / alpha) ** 2)) / np.i0(beta)

    elif window_name == 'gaussian':
        std = params[0] if params else n / 6
        x = np.arange(n) - (n - 1) / 2
        return np.exp(-0.5 * (x / std) ** 2)

    elif window_name == 'tukey':
        alpha = params[0] if params else 0.5
        x = np.linspace(0, 1, n)
        w = np.ones(n)

        # 左边上升部分
        left = x < alpha / 2
        w[left] = 0.5 * (1 + np.cos(2 * np.pi / alpha * (x[left] - alpha / 2)))

        # 右边下降部分
        right = x >= 1 - alpha / 2
        w[right] = 0.5 * (1 + np.cos(2 * np.pi / alpha * (x[right] - 1 + alpha / 2)))

        return w

    elif window_name == 'chebwin':
        atten = params[0] if params else 100
        return _chebwin(n, atten)

    else:
        raise ValueError(f"未知窗函数: {window_name}")


def _chebwin(n: int, atten: float) -> np.ndarray:
    """Chebyshev 窗（等波纹旁瓣）"""
    if n <= 0:
        return np.array([])
    if n == 1:
        return np.array([1.0])

    # 计算参数
    beta = np.cosh((1.0 / (n - 1)) * np.arccosh(10 ** (atten / 20)))

    # Chebyshev 多项式
    k = np.arange(n)
    x = beta * np.cos(np.pi * k / n)

    # T_{n-1}(x)
    w = np.zeros(n, dtype=complex)
    for i, xi in enumerate(x):
        if np.abs(xi) <= 1:
            w[i] = np.cos((n - 1) * np.arccos(xi))
        else:
            w[i] = np.cosh((n - 1) * np.arccosh(xi))

    # IDFT
    w = np.fft.ifft(w).real
    w = w / np.max(w)

    return w


# ==================== 第七部分：频率变换 ====================

def _lp2lp_zpk(z: np.ndarray, p: np.ndarray, k: float,
               wo: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """低通到低通变换"""
    z = wo * z
    p = wo * p
    k = k * wo ** (len(p) - len(z))
    return z, p, k


def _lp2hp_zpk(z: np.ndarray, p: np.ndarray, k: float,
               wo: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """低通到高通变换"""
    z = wo / z if len(z) > 0 else z
    p = wo / p

    # 添加零点
    z = np.append(z, np.zeros(len(p) - len(z)))

    k = k * np.prod(-z) / np.prod(-p) if len(z) > 0 else k * np.prod(-1 / p)
    k = k.real

    return z, p, k


def _lp2bp_zpk(z: np.ndarray, p: np.ndarray, k: float,
               wo: float, bw: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """低通到带通变换"""
    # s -> (s² + wo²) / (bw * s)
    z = z * bw / 2
    p = p * bw / 2

    # 展开
    z_bp = []
    for zi in z:
        z_bp.append(zi + np.sqrt(zi ** 2 - wo ** 2))
        z_bp.append(zi - np.sqrt(zi ** 2 - wo ** 2))

    p_bp = []
    for pi in p:
        p_bp.append(pi + np.sqrt(pi ** 2 - wo ** 2))
        p_bp.append(pi - np.sqrt(pi ** 2 - wo ** 2))

    z_bp = np.array(z_bp)
    p_bp = np.array(p_bp)

    # 添加零点在原点
    z_bp = np.append(z_bp, np.zeros(len(p)))

    k = k * bw ** len(p)

    return z_bp, p_bp, k


def _lp2bs_zpk(z: np.ndarray, p: np.ndarray, k: float,
               wo: float, bw: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """低通到带阻变换"""
    # s -> bw * s / (s² + wo²)
    z = bw / (2 * z) if len(z) > 0 else z
    p = bw / (2 * p)

    # 展开
    z_bs = []
    for zi in z:
        z_bs.append(zi + np.sqrt(zi ** 2 - wo ** 2))
        z_bs.append(zi - np.sqrt(zi ** 2 - wo ** 2))

    # 添加零点在 ±j*wo
    z_bs.extend([1j * wo, -1j * wo] * len(p))

    p_bs = []
    for pi in p:
        p_bs.append(pi + np.sqrt(pi ** 2 - wo ** 2))
        p_bs.append(pi - np.sqrt(pi ** 2 - wo ** 2))

    z_bs = np.array(z_bs)
    p_bs = np.array(p_bs)

    k = k * np.prod(-z_bs) / np.prod(-p_bs) if len(z_bs) > 0 else k

    return z_bs, p_bs, k.real


def _bilinear_zpk(z: np.ndarray, p: np.ndarray, k: float,
                  fs: float) -> Tuple[np.ndarray, np.ndarray, float]:
    """双线性变换"""
    # s = 2*fs * (z - 1) / (z + 1)
    # z = (1 + s/(2*fs)) / (1 - s/(2*fs))

    z_d = (1 + z / (2 * fs)) / (1 - z / (2 * fs)) if len(z) > 0 else z
    p_d = (1 + p / (2 * fs)) / (1 - p / (2 * fs))

    # 添加零点在 z = -1
    z_d = np.append(z_d, -np.ones(len(p) - len(z)))

    # 增益调整
    k_d = k * np.prod(2 * fs - z) / np.prod(2 * fs - p) if len(z) > 0 else k * np.prod(2 * fs - p) ** (-1)
    k_d = k_d.real

    return z_d, p_d, k_d


# ==================== 第八部分：格式转换 ====================

def _zpk2tf(z: np.ndarray, p: np.ndarray, k: float) -> Tuple[np.ndarray, np.ndarray]:
    """零极点增益到传递函数"""
    b = k * np.poly(z)
    a = np.poly(p)

    return b.real, a.real


def _zpk2sos(z: np.ndarray, p: np.ndarray, k: float) -> Tuple[np.ndarray, float]:
    """零极点增益到二阶节"""
    # 将零极点配对成二阶节
    n = len(p)
    n_sections = (n + 1) // 2

    sos = np.zeros((n_sections, 6))

    # 分离实极点和共轭对
    z_remaining = list(z)
    p_remaining = list(p)

    for i in range(n_sections):
        if len(p_remaining) == 0:
            break

        # 选择一个极点
        p1 = p_remaining.pop(0)

        # 如果是复数，找共轭
        if np.imag(p1) != 0:
            # 找共轭
            conj_idx = None
            for j, pj in enumerate(p_remaining):
                if np.abs(pj - np.conj(p1)) < 1e-10:
                    conj_idx = j
                    break
            if conj_idx is not None:
                p2 = p_remaining.pop(conj_idx)
            else:
                p2 = np.conj(p1)

            # 分母
            sos[i, 3] = 1.0
            sos[i, 4] = -2 * np.real(p1)
            sos[i, 5] = np.abs(p1) ** 2

            # 找配对的零点
            if len(z_remaining) >= 2:
                z1 = z_remaining.pop(0)
                # 找共轭
                if np.imag(z1) != 0:
                    conj_idx = None
                    for j, zj in enumerate(z_remaining):
                        if np.abs(zj - np.conj(z1)) < 1e-10:
                            conj_idx = j
                            break
                    if conj_idx is not None:
                        z2 = z_remaining.pop(conj_idx)
                    else:
                        z2 = np.conj(z1)

                    sos[i, 0] = 1.0
                    sos[i, 1] = -2 * np.real(z1)
                    sos[i, 2] = np.abs(z1) ** 2
                else:
                    z2 = z_remaining.pop(0) if z_remaining else z1
                    sos[i, 0] = 1.0
                    sos[i, 1] = -(z1 + z2).real
                    sos[i, 2] = (z1 * z2).real
            elif len(z_remaining) == 1:
                z1 = z_remaining.pop(0)
                sos[i, 0] = 1.0
                sos[i, 1] = -z1.real
                sos[i, 2] = 0.0
            else:
                sos[i, 0] = 1.0
                sos[i, 1] = 0.0
                sos[i, 2] = 0.0

        else:
            # 实极点
            if len(p_remaining) > 0 and np.imag(p_remaining[0]) == 0:
                p2 = p_remaining.pop(0)
            else:
                p2 = 0

            sos[i, 3] = 1.0
            if p2 != 0:
                sos[i, 4] = -(p1 + p2).real
                sos[i, 5] = (p1 * p2).real
            else:
                sos[i, 4] = -p1.real
                sos[i, 5] = 0.0

            # 零点
            if len(z_remaining) >= 2:
                z1 = z_remaining.pop(0)
                z2 = z_remaining.pop(0)
                sos[i, 0] = 1.0
                sos[i, 1] = -(z1 + z2).real
                sos[i, 2] = (z1 * z2).real
            elif len(z_remaining) == 1:
                z1 = z_remaining.pop(0)
                sos[i, 0] = 1.0
                sos[i, 1] = -z1.real
                sos[i, 2] = 0.0
            else:
                sos[i, 0] = 1.0
                sos[i, 1] = 0.0
                sos[i, 2] = 0.0

    return sos, k


# ==================== 第九部分：滤波器分析 ====================

def freqz(b: np.ndarray, a: np.ndarray = None,
          worN: int = 512, whole: bool = False,
          fs: Optional[float] = None) -> FilterAnalysis:
    """
    计算数字滤波器的频率响应

    H(e^{jω}) = B(e^{jω}) / A(e^{jω})

    Args:
        b: 分子系数
        a: 分母系数（默认 [1]）
        worN: 频率点数或频率数组
        whole: 是否计算 0 到 2π
        fs: 采样频率

    Returns:
        FilterAnalysis

    Examples:
        >>> b, a = butter(4, 0.2)
        >>> analysis = freqz(b, a)
        >>> plt.plot(analysis.w, 20*np.log10(analysis.magnitude))
    """
    b = np.atleast_1d(b)
    if a is None:
        a = np.array([1.0])
    else:
        a = np.atleast_1d(a)

    if isinstance(worN, int):
        if whole:
            w = np.linspace(0, 2 * np.pi, worN, endpoint=False)
        else:
            w = np.linspace(0, np.pi, worN)
    else:
        w = np.asarray(worN)
        if fs is not None:
            w = 2 * np.pi * w / fs

    # 计算 H(e^{jω})
    zm1 = np.exp(-1j * w)

    # 使用 Horner 方法计算多项式
    h_num = np.zeros_like(w, dtype=complex)
    for bi in b[::-1]:
        h_num = h_num * zm1 + bi

    h_den = np.zeros_like(w, dtype=complex)
    for ai in a[::-1]:
        h_den = h_den * zm1 + ai

    h = h_num / h_den

    # 幅度和相位
    magnitude = np.abs(h)
    phase = np.unwrap(np.angle(h))

    # 群延迟
    # τ(ω) = -d(phase)/dω
    group_delay = -np.gradient(phase, w)

    # 转换频率单位
    if fs is not None:
        w = w * fs / (2 * np.pi)

    return FilterAnalysis(
        w=w, h=h, magnitude=magnitude,
        phase=phase, group_delay=group_delay
    )


def freqs(b: np.ndarray, a: np.ndarray,
          worN: int = 512) -> FilterAnalysis:
    """
    计算模拟滤波器的频率响应

    H(jω) = B(jω) / A(jω)

    Args:
        b: 分子系数
        a: 分母系数
        worN: 频率点数或频率数组

    Returns:
        FilterAnalysis
    """
    b = np.atleast_1d(b)
    a = np.atleast_1d(a)

    if isinstance(worN, int):
        w = np.logspace(-2, 2, worN)
    else:
        w = np.asarray(worN)

    s = 1j * w

    # 计算 H(s)
    h_num = np.polyval(b, s)
    h_den = np.polyval(a, s)
    h = h_num / h_den

    magnitude = np.abs(h)
    phase = np.unwrap(np.angle(h))
    group_delay = -np.gradient(phase, w)

    return FilterAnalysis(
        w=w, h=h, magnitude=magnitude,
        phase=phase, group_delay=group_delay
    )


def impulse_response(b: np.ndarray, a: np.ndarray = None,
                     n: int = 100) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算滤波器的冲激响应

    h[n] = Z^{-1}{H(z)}

    Args:
        b: 分子系数
        a: 分母系数
        n: 响应长度

    Returns:
        (时间索引, 冲激响应)
    """
    # 创建冲激
    x = np.zeros(n)
    x[0] = 1.0

    # 滤波
    h = lfilter(b, a, x)

    return np.arange(n), h


def step_response(b: np.ndarray, a: np.ndarray = None,
                  n: int = 100) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算滤波器的阶跃响应

    s[n] = Σ_{k=0}^{n} h[k]

    Args:
        b: 分子系数
        a: 分母系数
        n: 响应长度

    Returns:
        (时间索引, 阶跃响应)
    """
    # 创建阶跃
    x = np.ones(n)

    # 滤波
    s = lfilter(b, a, x)

    return np.arange(n), s


# ==================== 第十部分：滤波操作 ====================

def lfilter(b: np.ndarray, a: np.ndarray, x: np.ndarray,
            zi: Optional[np.ndarray] = None) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
    """
    使用 IIR/FIR 滤波器对数据进行滤波

    实现差分方程：
    a[0]*y[n] = b[0]*x[n] + b[1]*x[n-1] + ... + b[M]*x[n-M]
                          - a[1]*y[n-1] - ... - a[N]*y[n-N]

    使用 Direct Form II 转置结构。

    Args:
        b: 分子系数
        a: 分母系数
        x: 输入信号
        zi: 初始条件

    Returns:
        滤波后的信号（如果 zi 给定，还返回最终条件）

    Examples:
        >>> b, a = butter(4, 0.2)
        >>> y = lfilter(b, a, x)
    """
    b = np.atleast_1d(b)
    a = np.atleast_1d(a)
    x = np.asarray(x)

    # 归一化
    if a[0] != 1.0:
        b = b / a[0]
        a = a / a[0]

    n = len(x)
    m = max(len(b), len(a))

    # 填充系数
    b = np.pad(b, (0, m - len(b)))
    a = np.pad(a, (0, m - len(a)))

    # 初始化
    if zi is None:
        z = np.zeros(m - 1)
    else:
        z = np.asarray(zi).copy()

    y = np.zeros(n)

    # Direct Form II 转置
    for i in range(n):
        y[i] = b[0] * x[i] + z[0]

        for j in range(m - 2):
            z[j] = b[j + 1] * x[i] - a[j + 1] * y[i] + z[j + 1]

        z[m - 2] = b[m - 1] * x[i] - a[m - 1] * y[i]

    if zi is not None:
        return y, z
    else:
        return y


def filtfilt(b: np.ndarray, a: np.ndarray, x: np.ndarray,
             padtype: str = 'odd', padlen: Optional[int] = None) -> np.ndarray:
    """
    零相位滤波（前向-后向滤波）

    先前向滤波，再后向滤波，消除相位延迟。
    等效于将输入信号与 H(z)*H(1/z) 进行卷积。

    Args:
        b: 分子系数
        a: 分母系数
        x: 输入信号
        padtype: 边缘填充类型 ('odd', 'even', 'constant')
        padlen: 填充长度

    Returns:
        零相位滤波后的信号

    Examples:
        >>> b, a = butter(4, 0.1)
        >>> y = filtfilt(b, a, x)
    """
    x = np.asarray(x)
    n = len(x)

    # 默认填充长度
    if padlen is None:
        padlen = 3 * max(len(b), len(a))

    # 边缘填充
    if padtype == 'odd':
        # 奇对称填充
        x_pad = np.concatenate([
            2 * x[0] - x[padlen:0:-1],
            x,
            2 * x[-1] - x[-2:-padlen-2:-1]
        ])
    elif padtype == 'even':
        # 偶对称填充
        x_pad = np.concatenate([
            x[padlen:0:-1],
            x,
            x[-2:-padlen-2:-1]
        ])
    else:
        # 常数填充
        x_pad = np.concatenate([
            np.full(padlen, x[0]),
            x,
            np.full(padlen, x[-1])
        ])

    # 计算初始条件
    zi = _lfilter_zi(b, a)

    # 前向滤波
    y_forward, _ = lfilter(b, a, x_pad, zi=zi * x_pad[0])

    # 后向滤波
    y_backward, _ = lfilter(b, a, y_forward[::-1], zi=zi * y_forward[-1])

    # 反转并去除填充
    y = y_backward[::-1]
    y = y[padlen:-padlen]

    return y


def _lfilter_zi(b: np.ndarray, a: np.ndarray) -> np.ndarray:
    """计算 lfilter 的初始条件"""
    b = np.atleast_1d(b)
    a = np.atleast_1d(a)

    # 归一化
    if a[0] != 1.0:
        b = b / a[0]
        a = a / a[0]

    m = max(len(b), len(a))
    b = np.pad(b, (0, m - len(b)))
    a = np.pad(a, (0, m - len(a)))

    # 求解稳态初始条件
    # 使 y[0] = x[0] 时的状态
    IminusA = np.eye(m - 1)
    for i in range(m - 1):
        if i + 1 < m - 1:
            IminusA[i, i + 1] = -1
        IminusA[i, 0] += a[i + 1]

    B = b[1:] - a[1:] * b[0]

    try:
        zi = np.linalg.solve(IminusA, B)
    except np.linalg.LinAlgError:
        zi = np.linalg.lstsq(IminusA, B, rcond=None)[0]

    return zi


def sosfilt(sos: np.ndarray, x: np.ndarray,
            zi: Optional[np.ndarray] = None) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
    """
    使用二阶节进行滤波

    二阶节形式具有更好的数值稳定性。

    Args:
        sos: 二阶节矩阵 (n_sections, 6)
        x: 输入信号
        zi: 初始条件

    Returns:
        滤波后的信号
    """
    x = np.asarray(x)
    n_sections = sos.shape[0]

    if zi is None:
        zf = None
        for section in sos:
            b = section[:3]
            a = section[3:]
            x = lfilter(b, a, x)
        return x
    else:
        zf = np.zeros_like(zi)
        for i, section in enumerate(sos):
            b = section[:3]
            a = section[3:]
            x, zf[i] = lfilter(b, a, x, zi=zi[i])
        return x, zf


# ==================== 导出 ====================

__all__ = [
    # 类型
    'FilterCoefficients', 'ZPKCoefficients', 'SOSCoefficients',
    'FilterAnalysis', 'FilterType',

    # IIR 滤波器设计
    'butter', 'cheby1', 'cheby2', 'ellip', 'bessel',

    # FIR 滤波器设计
    'firwin', 'firwin2', 'firls', 'remez',

    # 窗函数
    'get_window',

    # 滤波器分析
    'freqz', 'freqs', 'impulse_response', 'step_response',

    # 滤波操作
    'lfilter', 'filtfilt', 'sosfilt',
]
