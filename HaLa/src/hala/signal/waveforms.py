"""
HaLa 信号处理 - 波形生成

提供各种测试信号和波形生成功能。
使用 numpy 自主实现，不依赖 scipy。
"""

import numpy as np
from typing import Union, Tuple, Optional


def chirp(t, f0: float, t1: float, f1: float, method: str = 'linear',
          phi: float = 0, vertex_zero: bool = True):
    """
    生成扫频信号（啁啾信号）

    参数
    ----
    t : array_like
        时间数组
    f0 : float
        起始频率 (Hz)
    t1 : float
        结束时间
    f1 : float
        结束频率 (Hz)
    method : str
        扫频方式: 'linear', 'quadratic', 'logarithmic', 'hyperbolic'
    phi : float
        初始相位 (度)
    vertex_zero : bool
        二次扫频时顶点是否在 t=0

    返回
    ----
    y : ndarray
        扫频信号

    示例
    ----
    >>> t = np.linspace(0, 10, 10000)
    >>> y = chirp(t, f0=1, t1=10, f1=100, method='linear')
    """
    t = np.asarray(t)
    phi_rad = phi * np.pi / 180.0

    if method == 'linear':
        beta = (f1 - f0) / t1
        phase = 2 * np.pi * (f0 * t + 0.5 * beta * t ** 2)

    elif method == 'quadratic':
        beta = (f1 - f0) / (t1 ** 2)
        if vertex_zero:
            phase = 2 * np.pi * (f0 * t + beta * t ** 3 / 3)
        else:
            phase = 2 * np.pi * (f1 * t - beta * ((t1 - t) ** 3 - t1 ** 3) / 3)

    elif method == 'logarithmic':
        if f0 == 0 or f1 == 0:
            raise ValueError("对数扫频不支持零频率")
        beta = t1 / np.log(f1 / f0)
        phase = 2 * np.pi * beta * f0 * (np.power(f1 / f0, t / t1) - 1)

    elif method == 'hyperbolic':
        if f0 == 0 or f1 == 0:
            raise ValueError("双曲扫频不支持零频率")
        sing = -f1 * t1 / (f0 - f1)
        phase = 2 * np.pi * (-sing * f0) * np.log(np.abs(1 - t / sing))

    else:
        raise ValueError(f"未知扫频方式: {method}")

    return np.cos(phase + phi_rad)


def sweep_poly(t, poly, phi: float = 0):
    """
    使用多项式定义的瞬时频率生成扫频信号

    参数
    ----
    t : array_like
        时间数组
    poly : array_like
        多项式系数（瞬时频率）
    phi : float
        初始相位 (度)

    返回
    ----
    y : ndarray
        扫频信号
    """
    t = np.asarray(t)
    phi_rad = phi * np.pi / 180.0

    # 对频率多项式积分得到相位
    poly = np.asarray(poly)
    # np.polyint 对多项式积分
    phase_poly = np.polyint(poly)
    phase = 2 * np.pi * np.polyval(phase_poly, t)

    return np.cos(phase + phi_rad)


def gausspulse(t, fc: float = 1000, bw: float = 0.5, bwr: float = -6,
               tpr: float = -60, retquad: bool = False, retenv: bool = False):
    """
    生成高斯调制正弦脉冲

    参数
    ----
    t : array_like
        时间数组
    fc : float
        中心频率 (Hz)
    bw : float
        分数带宽
    bwr : float
        带宽参考电平 (dB)
    tpr : float
        截断参考电平 (dB)
    retquad : bool
        是否返回正交分量
    retenv : bool
        是否返回包络

    返回
    ----
    y : ndarray
        高斯脉冲
    yq : ndarray (如果 retquad=True)
        正交分量
    ye : ndarray (如果 retenv=True)
        包络

    示例
    ----
    >>> t = np.linspace(-0.5, 0.5, 1000)
    >>> y = gausspulse(t, fc=100, bw=0.5)
    """
    t = np.asarray(t)

    # 计算高斯包络参数
    # bwr dB 带宽对应的 alpha
    ref = pow(10.0, bwr / 20.0)
    alpha = -(np.pi * fc * bw) ** 2 / (4.0 * np.log(ref))

    # 包络
    env = np.exp(-alpha * t ** 2)

    # 同相分量
    yI = env * np.cos(2 * np.pi * fc * t)

    # 正交分量
    yQ = env * np.sin(2 * np.pi * fc * t)

    if retquad and retenv:
        return yI, yQ, env
    elif retquad:
        return yI, yQ
    elif retenv:
        return yI, env
    else:
        return yI


def square(t, duty: float = 0.5):
    """
    生成方波信号

    参数
    ----
    t : array_like
        时间数组（以 2π 为周期）
    duty : float
        占空比 (0 到 1)

    返回
    ----
    y : ndarray
        方波信号 (+1 或 -1)

    示例
    ----
    >>> t = np.linspace(0, 4*np.pi, 1000)
    >>> y = square(t, duty=0.5)
    """
    t = np.asarray(t)
    # 归一化到 [0, 1) 周期
    t_mod = (t / (2 * np.pi)) % 1.0
    return np.where(t_mod < duty, 1.0, -1.0)


def sawtooth(t, width: float = 1):
    """
    生成锯齿波信号

    参数
    ----
    t : array_like
        时间数组（以 2π 为周期）
    width : float
        上升沿占比 (0 到 1)
        width=1: 锯齿波（上升）
        width=0: 锯齿波（下降）
        width=0.5: 三角波

    返回
    ----
    y : ndarray
        锯齿波信号 (-1 到 1)

    示例
    ----
    >>> t = np.linspace(0, 4*np.pi, 1000)
    >>> y = sawtooth(t, width=0.5)  # 三角波
    """
    t = np.asarray(t)
    t_mod = (t / (2 * np.pi)) % 1.0

    y = np.zeros_like(t_mod)

    # 上升段
    mask_up = t_mod < width
    if width > 0:
        y[mask_up] = 2 * t_mod[mask_up] / width - 1

    # 下降段
    mask_down = ~mask_up
    if width < 1:
        y[mask_down] = -2 * (t_mod[mask_down] - width) / (1 - width) + 1

    return y


def unit_impulse(shape, idx=None, dtype=float):
    """
    生成单位冲激信号

    参数
    ----
    shape : int or tuple
        输出形状
    idx : int, tuple, or 'mid', optional
        冲激位置（默认为 0）
    dtype : dtype
        数据类型

    返回
    ----
    y : ndarray
        单位冲激信号

    示例
    ----
    >>> imp = unit_impulse(100, idx=50)
    >>> imp = unit_impulse((10, 10), idx=(5, 5))
    """
    if isinstance(shape, int):
        shape = (shape,)

    y = np.zeros(shape, dtype=dtype)

    if idx is None:
        idx = (0,) * len(shape)
    elif idx == 'mid':
        idx = tuple(s // 2 for s in shape)
    elif isinstance(idx, int):
        idx = (idx,)

    y[idx] = 1.0
    return y


# ============ 额外的波形生成函数 ============

def sine(t, freq: float = 1.0, amp: float = 1.0, phase: float = 0.0,
         offset: float = 0.0):
    """
    生成正弦波

    参数
    ----
    t : array_like
        时间数组
    freq : float
        频率 (Hz)
    amp : float
        幅度
    phase : float
        相位 (弧度)
    offset : float
        直流偏置

    返回
    ----
    y : ndarray
        正弦波信号

    示例
    ----
    >>> t = np.linspace(0, 1, 1000)
    >>> y = sine(t, freq=10, amp=2.0)
    """
    return amp * np.sin(2 * np.pi * freq * np.asarray(t) + phase) + offset


def cosine(t, freq: float = 1.0, amp: float = 1.0, phase: float = 0.0,
           offset: float = 0.0):
    """
    生成余弦波

    参数
    ----
    t : array_like
        时间数组
    freq : float
        频率 (Hz)
    amp : float
        幅度
    phase : float
        相位 (弧度)
    offset : float
        直流偏置

    返回
    ----
    y : ndarray
        余弦波信号
    """
    return amp * np.cos(2 * np.pi * freq * np.asarray(t) + phase) + offset


def pulse_train(t, period: float, width: float, amp: float = 1.0):
    """
    生成脉冲序列

    参数
    ----
    t : array_like
        时间数组
    period : float
        脉冲周期
    width : float
        脉冲宽度
    amp : float
        脉冲幅度

    返回
    ----
    y : ndarray
        脉冲序列
    """
    t = np.asarray(t)
    t_mod = t % period
    return np.where(t_mod < width, amp, 0.0)


def white_noise(shape, power: float = 1.0, seed: int = None):
    """
    生成白噪声

    参数
    ----
    shape : int or tuple
        输出形状
    power : float
        噪声功率
    seed : int, optional
        随机种子

    返回
    ----
    noise : ndarray
        白噪声信号
    """
    if seed is not None:
        np.random.seed(seed)
    return np.sqrt(power) * np.random.randn(*np.atleast_1d(shape))


def pink_noise(N: int, seed: int = None):
    """
    生成粉红噪声（1/f 噪声）

    参数
    ----
    N : int
        样本数
    seed : int, optional
        随机种子

    返回
    ----
    noise : ndarray
        粉红噪声信号
    """
    if seed is not None:
        np.random.seed(seed)

    # 使用 Voss-McCartney 算法
    num_rows = 16
    array = np.random.randn(num_rows, N // num_rows + 1)
    reshaped = np.cumsum(array, axis=1)
    reshaped = reshaped.flatten()[:N]
    reshaped -= np.mean(reshaped)
    reshaped /= np.std(reshaped)
    return reshaped


def am_signal(t, carrier_freq: float, mod_freq: float, mod_index: float = 1.0):
    """
    生成调幅 (AM) 信号

    参数
    ----
    t : array_like
        时间数组
    carrier_freq : float
        载波频率 (Hz)
    mod_freq : float
        调制频率 (Hz)
    mod_index : float
        调制指数

    返回
    ----
    y : ndarray
        AM 信号
    """
    t = np.asarray(t)
    carrier = np.cos(2 * np.pi * carrier_freq * t)
    modulation = 1 + mod_index * np.cos(2 * np.pi * mod_freq * t)
    return modulation * carrier


def fm_signal(t, carrier_freq: float, mod_freq: float, freq_dev: float):
    """
    生成调频 (FM) 信号

    参数
    ----
    t : array_like
        时间数组
    carrier_freq : float
        载波频率 (Hz)
    mod_freq : float
        调制频率 (Hz)
    freq_dev : float
        频率偏移 (Hz)

    返回
    ----
    y : ndarray
        FM 信号
    """
    t = np.asarray(t)
    mod_index = freq_dev / mod_freq
    phase = 2 * np.pi * carrier_freq * t + mod_index * np.sin(2 * np.pi * mod_freq * t)
    return np.cos(phase)
