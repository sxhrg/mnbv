"""
HaLa 信号处理 - 滤波器设计与应用

提供 IIR 和 FIR 滤波器设计、应用和分析功能。
使用 HaLa 自主实现的底层算法（filters_core），不依赖 scipy。
"""

import numpy as np
from typing import Union, Tuple, Optional, Literal

from hala.signal import filters_core as _core

# btype 别名映射：兼容 scipy 的短名称
_BTYPE_MAP = {
    'low': 'lowpass', 'lowpass': 'lowpass',
    'high': 'highpass', 'highpass': 'highpass',
    'band': 'bandpass', 'bandpass': 'bandpass',
    'bandstop': 'bandstop', 'bs': 'bandstop',
}


def _map_btype(btype: str) -> str:
    """将 scipy 风格的 btype 映射到 filters_core 风格"""
    return _BTYPE_MAP.get(btype.lower(), btype)


def _unpack_result(result, output: str):
    """将 filters_core 的 NamedTuple 结果解包为 scipy 兼容格式"""
    if output == 'ba':
        return result.b, result.a
    elif output == 'zpk':
        return result.z, result.p, result.k
    elif output == 'sos':
        return result.sos
    return result


# ============ IIR 滤波器设计 ============

def butter(N: int, Wn, btype: str = 'low', analog: bool = False,
           output: str = 'ba', fs: float = None):
    """
    Butterworth 滤波器设计

    参数
    ----
    N : int
        滤波器阶数
    Wn : float or array_like
        截止频率。对于数字滤波器，归一化到 [0, 1]（Nyquist 频率）
        如果指定 fs，则为实际频率 (Hz)
    btype : str
        滤波器类型: 'low', 'high', 'band', 'bandstop'
    analog : bool
        True 为模拟滤波器，False 为数字滤波器
    output : str
        输出格式: 'ba' (分子/分母), 'zpk' (零极点增益), 'sos' (二阶节)
    fs : float, optional
        采样频率

    返回
    ----
    b, a : ndarray (output='ba')
        滤波器系数
    z, p, k : ndarray (output='zpk')
        零点、极点、增益
    sos : ndarray (output='sos')
        二阶节系数

    示例
    ----
    >>> # 设计 5 阶低通滤波器，截止频率 100 Hz，采样率 1000 Hz
    >>> b, a = butter(5, 100, btype='low', fs=1000)
    >>> # 使用 sos 格式更稳定
    >>> sos = butter(5, 100, btype='low', fs=1000, output='sos')
    """
    result = _core.butter(N, Wn, btype=_map_btype(btype), analog=analog,
                          output=output, fs=fs)
    return _unpack_result(result, output)


def cheby1(N: int, rp: float, Wn, btype: str = 'low', analog: bool = False,
           output: str = 'ba', fs: float = None):
    """
    Chebyshev I 型滤波器设计（通带等纹波）

    参数
    ----
    N : int
        滤波器阶数
    rp : float
        通带最大纹波 (dB)
    Wn : float or array_like
        截止频率
    btype : str
        滤波器类型
    analog : bool
        模拟/数字滤波器
    output : str
        输出格式
    fs : float, optional
        采样频率

    示例
    ----
    >>> sos = cheby1(4, 1, 100, btype='low', fs=1000, output='sos')
    """
    result = _core.cheby1(N, rp, Wn, btype=_map_btype(btype), analog=analog,
                          output=output, fs=fs)
    return _unpack_result(result, output)


def cheby2(N: int, rs: float, Wn, btype: str = 'low', analog: bool = False,
           output: str = 'ba', fs: float = None):
    """
    Chebyshev II 型滤波器设计（阻带等纹波）

    参数
    ----
    N : int
        滤波器阶数
    rs : float
        阻带最小衰减 (dB)
    Wn : float or array_like
        截止频率
    btype : str
        滤波器类型
    analog : bool
        模拟/数字滤波器
    output : str
        输出格式
    fs : float, optional
        采样频率

    示例
    ----
    >>> sos = cheby2(4, 40, 100, btype='low', fs=1000, output='sos')
    """
    result = _core.cheby2(N, rs, Wn, btype=_map_btype(btype), analog=analog,
                          output=output, fs=fs)
    return _unpack_result(result, output)


def ellip(N: int, rp: float, rs: float, Wn, btype: str = 'low',
          analog: bool = False, output: str = 'ba', fs: float = None):
    """
    椭圆（Cauer）滤波器设计

    参数
    ----
    N : int
        滤波器阶数
    rp : float
        通带最大纹波 (dB)
    rs : float
        阻带最小衰减 (dB)
    Wn : float or array_like
        截止频率
    btype : str
        滤波器类型
    analog : bool
        模拟/数字滤波器
    output : str
        输出格式
    fs : float, optional
        采样频率

    示例
    ----
    >>> sos = ellip(4, 1, 40, 100, btype='low', fs=1000, output='sos')
    """
    result = _core.ellip(N, rp, rs, Wn, btype=_map_btype(btype), analog=analog,
                         output=output, fs=fs)
    return _unpack_result(result, output)


def bessel(N: int, Wn, btype: str = 'low', analog: bool = False,
           output: str = 'ba', norm: str = 'phase', fs: float = None):
    """
    Bessel/Thomson 滤波器设计（最平坦群延迟）

    参数
    ----
    N : int
        滤波器阶数
    Wn : float or array_like
        截止频率
    btype : str
        滤波器类型
    analog : bool
        模拟/数字滤波器
    output : str
        输出格式
    norm : str
        归一化方式: 'phase', 'delay', 'mag'
    fs : float, optional
        采样频率

    示例
    ----
    >>> sos = bessel(4, 100, btype='low', fs=1000, output='sos')
    """
    result = _core.bessel(N, Wn, btype=_map_btype(btype), analog=analog,
                          output=output, norm=norm, fs=fs)
    return _unpack_result(result, output)


def iirfilter(N: int, Wn, rp: float = None, rs: float = None,
              btype: str = 'band', analog: bool = False,
              ftype: str = 'butter', output: str = 'ba', fs: float = None):
    """
    通用 IIR 滤波器设计

    参数
    ----
    N : int
        滤波器阶数
    Wn : float or array_like
        截止频率
    rp : float, optional
        通带纹波 (dB)
    rs : float, optional
        阻带衰减 (dB)
    btype : str
        滤波器类型
    analog : bool
        模拟/数字滤波器
    ftype : str
        滤波器族: 'butter', 'cheby1', 'cheby2', 'ellip', 'bessel'
    output : str
        输出格式
    fs : float, optional
        采样频率
    """
    btype_mapped = _map_btype(btype)
    ftype_map = {
        'butter': butter, 'cheby1': cheby1, 'cheby2': cheby2,
        'ellip': ellip, 'bessel': bessel,
    }
    design_fn = ftype_map.get(ftype)
    if design_fn is None:
        raise ValueError(f"未知滤波器族: {ftype}")

    kwargs = dict(btype=btype_mapped, analog=analog, output=output, fs=fs)
    if ftype == 'cheby1':
        if rp is None:
            raise ValueError("cheby1 需要 rp 参数")
        return design_fn(N, rp, Wn, **kwargs)
    elif ftype == 'cheby2':
        if rs is None:
            raise ValueError("cheby2 需要 rs 参数")
        return design_fn(N, rs, Wn, **kwargs)
    elif ftype == 'ellip':
        if rp is None or rs is None:
            raise ValueError("ellip 需要 rp 和 rs 参数")
        return design_fn(N, rp, rs, Wn, **kwargs)
    else:
        return design_fn(N, Wn, **kwargs)


def iirdesign(wp, ws, gpass: float, gstop: float, analog: bool = False,
              ftype: str = 'ellip', output: str = 'ba', fs: float = None):
    """
    根据性能指标设计 IIR 滤波器

    参数
    ----
    wp : float or array_like
        通带边缘频率
    ws : float or array_like
        阻带边缘频率
    gpass : float
        通带最大损耗 (dB)
    gstop : float
        阻带最小衰减 (dB)
    analog : bool
        模拟/数字滤波器
    ftype : str
        滤波器族
    output : str
        输出格式
    fs : float, optional
        采样频率

    示例
    ----
    >>> # 设计低通滤波器：通带 0-100Hz，阻带 150Hz 以上
    >>> sos = iirdesign(100, 150, 1, 40, fs=1000, output='sos')
    """
    # 根据通带/阻带频率确定滤波器类型和阶数
    wp = np.atleast_1d(wp)
    ws = np.atleast_1d(ws)

    if len(wp) == 1 and len(ws) == 1:
        if wp[0] < ws[0]:
            btype = 'lowpass'
        else:
            btype = 'highpass'
    else:
        btype = 'bandpass' if wp[0] < ws[0] else 'bandstop'

    # 估算所需阶数（使用 Butterworth 阶数估算公式）
    if fs is not None:
        wp_norm = 2 * wp / fs
        ws_norm = 2 * ws / fs
    else:
        wp_norm = wp
        ws_norm = ws

    # Butterworth 阶数估算: N = log(10^(gstop/10)-1)/(10^(gpass/10)-1)) / (2*log(ws/wp))
    nat_wp = np.tan(np.pi * wp_norm / 2)
    nat_ws = np.tan(np.pi * ws_norm / 2)

    if len(nat_wp) == 1:
        ratio = nat_ws[0] / nat_wp[0] if btype == 'lowpass' else nat_wp[0] / nat_ws[0]
    else:
        ratio = max(abs(nat_ws[0] / nat_wp[0]), abs(nat_ws[1] / nat_wp[1]))

    ratio = abs(ratio)
    if ratio <= 1:
        ratio = 1.01

    N_est = int(np.ceil(
        np.log10((10 ** (gstop / 10) - 1) / (10 ** (gpass / 10) - 1)) /
        (2 * np.log10(ratio))
    ))
    N_est = max(1, N_est)

    # 使用估算的阶数设计滤波器
    return iirfilter(N_est, wp, rp=gpass, rs=gstop, btype=btype,
                     analog=analog, ftype=ftype, output=output, fs=fs)


# ============ FIR 滤波器设计 ============

def firwin(numtaps: int, cutoff, width: float = None, window: str = 'hamming',
           pass_zero: bool = True, scale: bool = True, fs: float = None):
    """
    使用窗函数法设计 FIR 滤波器

    参数
    ----
    numtaps : int
        滤波器长度（抽头数）
    cutoff : float or array_like
        截止频率
    width : float, optional
        过渡带宽度
    window : str or tuple
        窗函数类型
    pass_zero : bool
        True 为低通/带阻，False 为高通/带通
    scale : bool
        是否缩放使通带增益为 1
    fs : float, optional
        采样频率

    返回
    ----
    h : ndarray
        FIR 滤波器系数

    示例
    ----
    >>> # 设计 101 阶低通 FIR 滤波器
    >>> h = firwin(101, 100, fs=1000)
    """
    return _core.firwin(numtaps, cutoff, width=width, window=window,
                        pass_zero=pass_zero, scale=scale, fs=fs)


def firwin2(numtaps: int, freq, gain, nfreqs: int = None,
            window: str = 'hamming', antisymmetric: bool = False, fs: float = None):
    """
    使用频率采样法设计 FIR 滤波器

    参数
    ----
    numtaps : int
        滤波器长度
    freq : array_like
        频率点（归一化或实际频率）
    gain : array_like
        对应频率点的增益
    nfreqs : int, optional
        插值点数
    window : str or tuple
        窗函数
    antisymmetric : bool
        是否为反对称滤波器
    fs : float, optional
        采样频率

    示例
    ----
    >>> # 设计自定义频率响应的滤波器
    >>> freq = [0, 100, 200, 500]
    >>> gain = [1, 1, 0, 0]
    >>> h = firwin2(101, freq, gain, fs=1000)
    """
    return _core.firwin2(numtaps, freq, gain, window=window,
                         antisymmetric=antisymmetric, fs=fs)


def firls(numtaps: int, bands, desired, weight: np.ndarray = None, fs: float = None):
    """
    最小二乘 FIR 滤波器设计

    参数
    ----
    numtaps : int
        滤波器长度
    bands : array_like
        频带边缘
    desired : array_like
        期望增益
    weight : array_like, optional
        频带权重
    fs : float, optional
        采样频率

    示例
    ----
    >>> # 设计低通滤波器
    >>> h = firls(101, [0, 100, 150, 500], [1, 1, 0, 0], fs=1000)
    """
    return _core.firls(numtaps, bands, desired, weight=weight, fs=fs)


def remez(numtaps: int, bands, desired, weight: np.ndarray = None,
          type: str = 'bandpass', maxiter: int = 25, grid_density: int = 16,
          fs: float = None):
    """
    Parks-McClellan 等纹波 FIR 滤波器设计

    参数
    ----
    numtaps : int
        滤波器长度
    bands : array_like
        频带边缘
    desired : array_like
        期望增益
    weight : array_like, optional
        频带权重
    type : str
        滤波器类型: 'bandpass', 'differentiator', 'hilbert'
    maxiter : int
        最大迭代次数
    grid_density : int
        频率网格密度
    fs : float, optional
        采样频率

    示例
    ----
    >>> h = remez(101, [0, 100, 150, 500], [1, 0], fs=1000)
    """
    return _core.remez(numtaps, bands, desired, weight=weight,
                       type=type, maxiter=maxiter, grid_density=grid_density, fs=fs)


# ============ 滤波器应用 ============

def lfilter(b, a, x, axis: int = -1, zi=None):
    """
    使用 IIR 或 FIR 滤波器进行滤波

    参数
    ----
    b : array_like
        分子系数
    a : array_like
        分母系数（FIR 时为 [1]）
    x : array_like
        输入信号
    axis : int
        滤波轴
    zi : array_like, optional
        初始状态

    返回
    ----
    y : ndarray
        滤波后的信号
    zf : ndarray (如果提供 zi)
        最终状态

    示例
    ----
    >>> b, a = butter(4, 100, fs=1000)
    >>> y = lfilter(b, a, x)
    """
    return _core.lfilter(b, a, x, zi=zi)


def filtfilt(b, a, x, axis: int = -1, padtype: str = 'odd',
             padlen: int = None, method: str = 'pad', irlen: int = None):
    """
    零相位滤波（前向-后向滤波）

    参数
    ----
    b : array_like
        分子系数
    a : array_like
        分母系数
    x : array_like
        输入信号
    axis : int
        滤波轴
    padtype : str
        填充类型: 'odd', 'even', 'constant', None
    padlen : int, optional
        填充长度
    method : str
        方法: 'pad', 'gust'
    irlen : int, optional
        脉冲响应长度

    返回
    ----
    y : ndarray
        滤波后的信号

    示例
    ----
    >>> b, a = butter(4, 100, fs=1000)
    >>> y = filtfilt(b, a, x)  # 零相位滤波
    """
    return _core.filtfilt(b, a, x, padtype=padtype, padlen=padlen)


def sosfilt(sos, x, axis: int = -1, zi=None):
    """
    使用二阶节格式进行滤波（数值更稳定）

    参数
    ----
    sos : array_like
        二阶节系数，形状 (n_sections, 6)
    x : array_like
        输入信号
    axis : int
        滤波轴
    zi : array_like, optional
        初始状态

    返回
    ----
    y : ndarray
        滤波后的信号

    示例
    ----
    >>> sos = butter(8, 100, fs=1000, output='sos')
    >>> y = sosfilt(sos, x)
    """
    return _core.sosfilt(sos, x, zi=zi)


def sosfiltfilt(sos, x, axis: int = -1, padtype: str = 'odd', padlen: int = None):
    """
    使用二阶节格式进行零相位滤波

    参数
    ----
    sos : array_like
        二阶节系数
    x : array_like
        输入信号
    axis : int
        滤波轴
    padtype : str
        填充类型
    padlen : int, optional
        填充长度

    返回
    ----
    y : ndarray
        滤波后的信号
    """
    # 使用 sosfilt 实现零相位滤波：前向-后向
    sos = np.atleast_2d(sos)
    x = np.asarray(x)

    if padlen is None:
        padlen = 3 * (2 * len(sos))

    n = len(x)
    if padlen > 0 and n > padlen:
        if padtype == 'odd':
            x_pad = np.concatenate([
                2 * x[0] - x[padlen:0:-1],
                x,
                2 * x[-1] - x[-2:-padlen-2:-1]
            ])
        elif padtype == 'even':
            x_pad = np.concatenate([
                x[padlen:0:-1],
                x,
                x[-2:-padlen-2:-1]
            ])
        else:
            x_pad = np.concatenate([
                np.full(padlen, x[0]),
                x,
                np.full(padlen, x[-1])
            ])
    else:
        x_pad = x
        padlen = 0

    # 前向滤波
    y = _core.sosfilt(sos, x_pad)
    # 后向滤波
    y = _core.sosfilt(sos, y[::-1])[::-1]

    # 去除填充
    if padlen > 0:
        y = y[padlen:-padlen]

    return y


# ============ 滤波器分析 ============

def freqz(b, a=1, worN: int = 512, whole: bool = False, plot=None, fs=None,
          include_nyquist: bool = False):
    """
    计算数字滤波器的频率响应

    参数
    ----
    b : array_like
        分子系数
    a : array_like
        分母系数
    worN : int or array_like
        频率点数或频率数组
    whole : bool
        是否计算整个单位圆
    fs : float, optional
        采样频率

    返回
    ----
    w : ndarray
        频率（rad/sample 或 Hz）
    h : ndarray
        复数频率响应

    示例
    ----
    >>> b, a = butter(4, 0.2)
    >>> w, h = freqz(b, a)
    >>> mag_db = 20 * np.log10(np.abs(h))
    """
    result = _core.freqz(b, a, worN=worN, whole=whole, fs=fs)
    return result.w, result.h


def freqs(b, a, worN: int = 200, plot=None):
    """
    计算模拟滤波器的频率响应

    参数
    ----
    b : array_like
        分子系数
    a : array_like
        分母系数
    worN : int or array_like
        频率点数或频率数组

    返回
    ----
    w : ndarray
        角频率 (rad/s)
    h : ndarray
        复数频率响应
    """
    result = _core.freqs(b, a, worN=worN)
    return result.w, result.h


def sosfreqz(sos, worN: int = 512, whole: bool = False, fs=None):
    """
    计算二阶节格式滤波器的频率响应

    参数
    ----
    sos : array_like
        二阶节系数
    worN : int or array_like
        频率点数
    whole : bool
        是否计算整个单位圆
    fs : float, optional
        采样频率

    返回
    ----
    w : ndarray
        频率
    h : ndarray
        复数频率响应
    """
    # 将 SOS 转换为 b,a 然后用 freqz
    sos = np.atleast_2d(sos)
    # 级联各节的频率响应
    if isinstance(worN, int):
        if whole:
            w = np.linspace(0, 2 * np.pi, worN, endpoint=False)
        else:
            w = np.linspace(0, np.pi, worN)
    else:
        w = np.asarray(worN)
        if fs is not None:
            w = 2 * np.pi * w / fs

    h = np.ones(len(w), dtype=complex)
    for section in sos:
        b_sec = section[:3]
        a_sec = section[3:]
        result = _core.freqz(b_sec, a_sec, worN=w)
        h *= result.h

    if fs is not None:
        w = w * fs / (2 * np.pi)

    return w, h


def group_delay(system, w: int = 512, whole: bool = False, fs=None):
    """
    计算数字滤波器的群延迟

    参数
    ----
    system : tuple
        (b, a) 或 (z, p, k) 或 sos
    w : int or array_like
        频率点数
    whole : bool
        是否计算整个单位圆
    fs : float, optional
        采样频率

    返回
    ----
    w : ndarray
        频率
    gd : ndarray
        群延迟（样本数）
    """
    if isinstance(system, tuple) and len(system) == 2:
        b, a = system
    else:
        raise ValueError("system 必须是 (b, a) 元组")

    result = _core.freqz(b, a, worN=w, whole=whole, fs=fs)
    return result.w, result.group_delay


def phase_delay(b, a, w: int = 512, fs=None):
    """
    计算数字滤波器的相位延迟

    参数
    ----
    b : array_like
        分子系数
    a : array_like
        分母系数
    w : int or array_like
        频率点数
    fs : float, optional
        采样频率

    返回
    ----
    w : ndarray
        频率
    pd : ndarray
        相位延迟（样本数）
    """
    w_out, h = freqz(b, a, worN=w, fs=fs)
    phase = np.unwrap(np.angle(h))

    # 相位延迟 = -phase / w
    if fs is not None:
        w_rad = 2 * np.pi * w_out / fs
    else:
        w_rad = w_out

    # 避免除以零
    pd = np.zeros_like(phase)
    nonzero = w_rad != 0
    pd[nonzero] = -phase[nonzero] / w_rad[nonzero]

    return w_out, pd
