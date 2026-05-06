"""
HaLa 信号处理 - 小波变换

提供连续小波变换、离散小波变换、小波包等功能。
使用 HaLa 自主实现的底层算法（wavelets_core），不依赖 pywt/scipy。
"""

import numpy as np
from typing import Union, Tuple, Optional, List

from hala.signal import wavelets_core as _core


def cwt(data, scales, wavelet: str = 'morl', sampling_period: float = 1.0):
    """
    连续小波变换 (CWT)

    参数
    ----
    data : array_like
        输入信号
    scales : array_like
        尺度数组
    wavelet : str
        小波函数: 'morl' (Morlet), 'mexh' (Mexican hat), 'gaus1'-'gaus8', etc.
    sampling_period : float
        采样周期

    返回
    ----
    coef : ndarray
        小波系数矩阵 (scales x time)
    freqs : ndarray
        对应的频率

    示例
    ----
    >>> scales = np.arange(1, 128)
    >>> coef, freqs = cwt(signal, scales, 'morl', sampling_period=1/fs)
    """
    result = _core.cwt(data, np.asarray(scales), wavelet,
                       sampling_period=sampling_period)
    return result.coeffs, result.frequencies


def dwt(data, wavelet: str = 'db4', mode: str = 'symmetric', axis: int = -1):
    """
    离散小波变换 (DWT) - 单层分解

    参数
    ----
    data : array_like
        输入信号
    wavelet : str or Wavelet
        小波函数: 'db1'-'db20', 'sym2'-'sym20', 'coif1'-'coif17', 'haar', etc.
    mode : str
        边界延拓模式: 'symmetric', 'periodic', 'zero', 'constant', etc.
    axis : int
        变换轴

    返回
    ----
    cA : ndarray
        近似系数（低频）
    cD : ndarray
        细节系数（高频）

    示例
    ----
    >>> cA, cD = dwt(signal, 'db4')
    """
    result = _core.dwt(np.asarray(data), wavelet, mode=mode)
    return result.cA, result.cD


def idwt(cA, cD, wavelet: str = 'db4', mode: str = 'symmetric', axis: int = -1):
    """
    逆离散小波变换 (IDWT) - 单层重构

    参数
    ----
    cA : array_like
        近似系数
    cD : array_like
        细节系数
    wavelet : str or Wavelet
        小波函数
    mode : str
        边界延拓模式
    axis : int
        变换轴

    返回
    ----
    rec : ndarray
        重构信号

    示例
    ----
    >>> reconstructed = idwt(cA, cD, 'db4')
    """
    return _core.idwt(cA, cD, wavelet, mode=mode)


def wavedec(data, wavelet: str = 'db4', mode: str = 'symmetric',
            level: int = None, axis: int = -1):
    """
    多层离散小波分解

    参数
    ----
    data : array_like
        输入信号
    wavelet : str or Wavelet
        小波函数
    mode : str
        边界延拓模式
    level : int, optional
        分解层数（默认为最大层数）
    axis : int
        变换轴

    返回
    ----
    coeffs : list
        系数列表 [cA_n, cD_n, cD_{n-1}, ..., cD_1]

    示例
    ----
    >>> coeffs = wavedec(signal, 'db4', level=5)
    >>> cA5, cD5, cD4, cD3, cD2, cD1 = coeffs
    """
    result = _core.wavedec(np.asarray(data), wavelet, mode=mode, level=level)
    return result.coeffs


def waverec(coeffs, wavelet: str = 'db4', mode: str = 'symmetric', axis: int = -1):
    """
    多层离散小波重构

    参数
    ----
    coeffs : list
        系数列表 [cA_n, cD_n, cD_{n-1}, ..., cD_1]
    wavelet : str or Wavelet
        小波函数
    mode : str
        边界延拓模式
    axis : int
        变换轴

    返回
    ----
    rec : ndarray
        重构信号

    示例
    ----
    >>> reconstructed = waverec(coeffs, 'db4')
    """
    return _core.waverec(coeffs, wavelet, mode=mode)


def dwt2(data, wavelet: str = 'db4', mode: str = 'symmetric', axes: tuple = (-2, -1)):
    """
    二维离散小波变换

    参数
    ----
    data : array_like
        输入图像
    wavelet : str or Wavelet
        小波函数
    mode : str
        边界延拓模式
    axes : tuple
        变换轴

    返回
    ----
    cA : ndarray
        近似系数
    (cH, cV, cD) : tuple
        水平、垂直、对角细节系数

    示例
    ----
    >>> cA, (cH, cV, cD) = dwt2(image, 'db4')
    """
    return _core.dwt2(np.asarray(data), wavelet, mode=mode)


def idwt2(coeffs, wavelet: str = 'db4', mode: str = 'symmetric', axes: tuple = (-2, -1)):
    """
    二维逆离散小波变换

    参数
    ----
    coeffs : tuple
        (cA, (cH, cV, cD))
    wavelet : str or Wavelet
        小波函数
    mode : str
        边界延拓模式
    axes : tuple
        变换轴

    返回
    ----
    rec : ndarray
        重构图像
    """
    return _core.idwt2(coeffs, wavelet, mode=mode)


def wavedec2(data, wavelet: str = 'db4', mode: str = 'symmetric',
             level: int = None, axes: tuple = (-2, -1)):
    """
    多层二维离散小波分解

    参数
    ----
    data : array_like
        输入图像
    wavelet : str or Wavelet
        小波函数
    mode : str
        边界延拓模式
    level : int, optional
        分解层数
    axes : tuple
        变换轴

    返回
    ----
    coeffs : list
        系数列表 [cA_n, (cH_n, cV_n, cD_n), ..., (cH_1, cV_1, cD_1)]
    """
    return _core.wavedec2(np.asarray(data), wavelet, mode=mode, level=level)


def waverec2(coeffs, wavelet: str = 'db4', mode: str = 'symmetric', axes: tuple = (-2, -1)):
    """
    多层二维离散小波重构

    参数
    ----
    coeffs : list
        系数列表
    wavelet : str or Wavelet
        小波函数
    mode : str
        边界延拓模式
    axes : tuple
        变换轴

    返回
    ----
    rec : ndarray
        重构图像
    """
    return _core.waverec2(coeffs, wavelet, mode=mode)


# ============ 小波函数 ============

def morlet(M: int, w: float = 5.0, s: float = 1.0, complete: bool = True):
    """
    Morlet 小波

    参数
    ----
    M : int
        小波长度
    w : float
        中心频率参数
    s : float
        缩放因子
    complete : bool
        是否使用完整形式

    返回
    ----
    wavelet : ndarray
        小波函数
    """
    return _core._morlet_wavelet(M, omega0=w)


def ricker(points: int, a: float):
    """
    Ricker 小波（Mexican hat 的导数）

    参数
    ----
    points : int
        采样点数
    a : float
        宽度参数

    返回
    ----
    wavelet : ndarray
        小波函数
    """
    # 自主实现 Ricker 小波
    t = np.linspace(-a * 4, a * 4, points)
    A = 2 / (np.sqrt(3 * a) * (np.pi ** 0.25))
    wavelet = A * (1 - (t / a) ** 2) * np.exp(-t ** 2 / (2 * a ** 2))
    return wavelet


def mexican_hat(M: int):
    """
    Mexican hat 小波（Ricker 小波）

    参数
    ----
    M : int
        小波长度

    返回
    ----
    wavelet : ndarray
        小波函数
    """
    return _core._mexican_hat_wavelet(M)


# ============ 小波包 ============

class WaveletPacket:
    """
    小波包分解

    参数
    ----
    data : array_like
        输入信号
    wavelet : str
        小波函数
    mode : str
        边界延拓模式
    maxlevel : int, optional
        最大分解层数

    示例
    ----
    >>> wp = WaveletPacket(signal, 'db4', maxlevel=5)
    >>> # 获取特定节点
    >>> node = wp['aad']  # 第3层的 aad 节点
    >>> # 获取所有叶节点
    >>> leaves = wp.get_level(5)
    """

    def __init__(self, data, wavelet: str = 'db4', mode: str = 'symmetric',
                 maxlevel: int = None):
        self._wp = _core.WaveletPacket(np.asarray(data), wavelet,
                                       mode=mode, maxlevel=maxlevel)
        self.wavelet = wavelet
        self.mode = mode
        self.maxlevel = self._wp.maxlevel

    def __getitem__(self, path: str):
        """获取指定路径的节点"""
        return self._wp[path]

    def get_level(self, level: int) -> List[np.ndarray]:
        """获取指定层的所有节点"""
        return self._wp.get_level(level)

    def reconstruct(self, update: bool = False):
        """重构信号"""
        return self._wp.reconstruct()


# ============ 辅助函数 ============

def wavelist(family: str = None):
    """
    列出可用的小波函数

    参数
    ----
    family : str, optional
        小波族名称

    返回
    ----
    wavelets : list
        小波名称列表

    示例
    ----
    >>> wavelist()  # 所有小波
    >>> wavelist('db')  # Daubechies 小波
    """
    return _core.wavelist(family=family)


def dwt_max_level(data_len: int, wavelet) -> int:
    """
    计算最大分解层数

    参数
    ----
    data_len : int
        数据长度
    wavelet : str or Wavelet
        小波函数

    返回
    ----
    level : int
        最大分解层数
    """
    return _core.dwt_max_level(data_len, wavelet)


def threshold(data, value: float, mode: str = 'soft', substitute: float = 0):
    """
    小波系数阈值处理

    参数
    ----
    data : array_like
        小波系数
    value : float
        阈值
    mode : str
        阈值模式: 'soft', 'hard', 'garrote', 'greater', 'less'
    substitute : float
        替代值

    返回
    ----
    thresholded : ndarray
        阈值处理后的系数
    """
    return _core.threshold(np.asarray(data), value, mode=mode, substitute=substitute)
