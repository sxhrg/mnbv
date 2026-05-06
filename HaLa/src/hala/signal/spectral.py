"""
HaLa 信号处理 - 频谱分析

提供功率谱估计、频谱图、短时傅里叶变换等功能。
使用 HaLa 自主实现的底层算法（spectral_core），不依赖 scipy。
"""

import numpy as np
from typing import Union, Tuple, Optional, Literal

from hala.signal import spectral_core as _core


def periodogram(x, fs: float = 1.0, window: str = 'boxcar',
                nfft: int = None, detrend: str = 'constant',
                return_onesided: bool = True, scaling: str = 'density',
                axis: int = -1):
    """
    使用周期图法估计功率谱密度

    参数
    ----
    x : array_like
        输入信号
    fs : float
        采样频率
    window : str or tuple
        窗函数
    nfft : int, optional
        FFT 长度
    detrend : str or False
        去趋势方法: 'constant', 'linear', False
    return_onesided : bool
        是否返回单边谱
    scaling : str
        缩放方式: 'density' (V^2/Hz), 'spectrum' (V^2)
    axis : int
        计算轴

    返回
    ----
    f : ndarray
        频率数组
    Pxx : ndarray
        功率谱密度

    示例
    ----
    >>> f, Pxx = periodogram(x, fs=1000)
    """
    result = _core.periodogram(x, fs=fs, window=window, nfft=nfft,
                               detrend=detrend, return_onesided=return_onesided,
                               scaling=scaling)
    return result.f, result.Pxx


def welch(x, fs: float = 1.0, window: str = 'hann', nperseg: int = None,
          noverlap: int = None, nfft: int = None, detrend: str = 'constant',
          return_onesided: bool = True, scaling: str = 'density',
          axis: int = -1, average: str = 'mean'):
    """
    使用 Welch 方法估计功率谱密度

    参数
    ----
    x : array_like
        输入信号
    fs : float
        采样频率
    window : str or tuple
        窗函数
    nperseg : int, optional
        每段长度
    noverlap : int, optional
        重叠长度
    nfft : int, optional
        FFT 长度
    detrend : str or False
        去趋势方法
    return_onesided : bool
        是否返回单边谱
    scaling : str
        缩放方式
    axis : int
        计算轴
    average : str
        平均方法: 'mean', 'median'

    返回
    ----
    f : ndarray
        频率数组
    Pxx : ndarray
        功率谱密度

    示例
    ----
    >>> f, Pxx = welch(x, fs=1000, nperseg=256)
    """
    result = _core.welch(x, fs=fs, window=window, nperseg=nperseg,
                         noverlap=noverlap, nfft=nfft, detrend=detrend,
                         return_onesided=return_onesided, scaling=scaling,
                         average=average)
    return result.f, result.Pxx


def csd(x, y, fs: float = 1.0, window: str = 'hann', nperseg: int = None,
        noverlap: int = None, nfft: int = None, detrend: str = 'constant',
        return_onesided: bool = True, scaling: str = 'density',
        axis: int = -1, average: str = 'mean'):
    """
    计算互功率谱密度

    参数
    ----
    x : array_like
        第一个信号
    y : array_like
        第二个信号
    fs : float
        采样频率
    window : str or tuple
        窗函数
    nperseg : int, optional
        每段长度
    noverlap : int, optional
        重叠长度
    nfft : int, optional
        FFT 长度
    detrend : str or False
        去趋势方法
    return_onesided : bool
        是否返回单边谱
    scaling : str
        缩放方式
    axis : int
        计算轴
    average : str
        平均方法

    返回
    ----
    f : ndarray
        频率数组
    Pxy : ndarray
        互功率谱密度
    """
    result = _core.csd(x, y, fs=fs, window=window, nperseg=nperseg,
                       noverlap=noverlap, nfft=nfft, detrend=detrend,
                       return_onesided=return_onesided, scaling=scaling)
    return result.f, result.Pxy


def coherence(x, y, fs: float = 1.0, window: str = 'hann', nperseg: int = None,
              noverlap: int = None, nfft: int = None, detrend: str = 'constant',
              axis: int = -1):
    """
    计算相干函数

    相干函数衡量两个信号在各频率上的线性相关程度。

    参数
    ----
    x : array_like
        第一个信号
    y : array_like
        第二个信号
    fs : float
        采样频率
    window : str or tuple
        窗函数
    nperseg : int, optional
        每段长度
    noverlap : int, optional
        重叠长度
    nfft : int, optional
        FFT 长度
    detrend : str or False
        去趋势方法
    axis : int
        计算轴

    返回
    ----
    f : ndarray
        频率数组
    Cxy : ndarray
        相干函数 (0 到 1)

    示例
    ----
    >>> f, Cxy = coherence(x, y, fs=1000)
    """
    f, Cxy = _core.coherence(x, y, fs=fs, window=window, nperseg=nperseg,
                             noverlap=noverlap, nfft=nfft, detrend=detrend)
    return f, Cxy


def spectrogram(x, fs: float = 1.0, window: str = 'hann', nperseg: int = None,
                noverlap: int = None, nfft: int = None, detrend: str = 'constant',
                return_onesided: bool = True, scaling: str = 'density',
                axis: int = -1, mode: str = 'psd'):
    """
    计算频谱图（短时傅里叶变换的幅度）

    参数
    ----
    x : array_like
        输入信号
    fs : float
        采样频率
    window : str or tuple
        窗函数
    nperseg : int, optional
        每段长度
    noverlap : int, optional
        重叠长度
    nfft : int, optional
        FFT 长度
    detrend : str or False
        去趋势方法
    return_onesided : bool
        是否返回单边谱
    scaling : str
        缩放方式
    axis : int
        计算轴
    mode : str
        返回模式: 'psd', 'complex', 'magnitude', 'angle', 'phase'

    返回
    ----
    f : ndarray
        频率数组
    t : ndarray
        时间数组
    Sxx : ndarray
        频谱图

    示例
    ----
    >>> f, t, Sxx = spectrogram(x, fs=1000, nperseg=256)
    >>> plt.pcolormesh(t, f, 10*np.log10(Sxx))
    """
    result = _core.spectrogram(x, fs=fs, window=window, nperseg=nperseg,
                               noverlap=noverlap, nfft=nfft, detrend=detrend,
                               return_onesided=return_onesided, scaling=scaling,
                               mode=mode)
    return result.f, result.t, result.Sxx


def stft(x, fs: float = 1.0, window: str = 'hann', nperseg: int = 256,
         noverlap: int = None, nfft: int = None, detrend: bool = False,
         return_onesided: bool = True, boundary: str = 'zeros',
         padded: bool = True, axis: int = -1):
    """
    短时傅里叶变换 (STFT)

    参数
    ----
    x : array_like
        输入信号
    fs : float
        采样频率
    window : str or tuple
        窗函数
    nperseg : int
        每段长度
    noverlap : int, optional
        重叠长度
    nfft : int, optional
        FFT 长度
    detrend : bool or str
        去趋势
    return_onesided : bool
        是否返回单边谱
    boundary : str
        边界处理: 'zeros', 'even', 'odd', 'constant', None
    padded : bool
        是否填充
    axis : int
        计算轴

    返回
    ----
    f : ndarray
        频率数组
    t : ndarray
        时间数组
    Zxx : ndarray
        STFT 结果（复数）

    示例
    ----
    >>> f, t, Zxx = stft(x, fs=1000, nperseg=256)
    """
    result = _core.stft(x, fs=fs, window=window, nperseg=nperseg,
                        noverlap=noverlap, nfft=nfft, detrend=detrend,
                        return_onesided=return_onesided, boundary=boundary,
                        padded=padded)
    return result.f, result.t, result.Zxx


def istft(Zxx, fs: float = 1.0, window: str = 'hann', nperseg: int = None,
          noverlap: int = None, nfft: int = None, input_onesided: bool = True,
          boundary: bool = True, time_axis: int = -1, freq_axis: int = -2):
    """
    逆短时傅里叶变换 (ISTFT)

    参数
    ----
    Zxx : array_like
        STFT 结果
    fs : float
        采样频率
    window : str or tuple
        窗函数
    nperseg : int, optional
        每段长度
    noverlap : int, optional
        重叠长度
    nfft : int, optional
        FFT 长度
    input_onesided : bool
        输入是否为单边谱
    boundary : bool
        是否添加了边界
    time_axis : int
        时间轴
    freq_axis : int
        频率轴

    返回
    ----
    t : ndarray
        时间数组
    x : ndarray
        重建的信号

    示例
    ----
    >>> t, x_reconstructed = istft(Zxx, fs=1000)
    """
    return _core.istft(Zxx, fs=fs, window=window, nperseg=nperseg,
                       noverlap=noverlap, nfft=nfft,
                       input_onesided=input_onesided, boundary=boundary)


# ============ 窗函数 ============

def get_window(window, Nx: int, fftbins: bool = True):
    """
    获取窗函数

    参数
    ----
    window : str, float, or tuple
        窗函数类型或参数
    Nx : int
        窗长度
    fftbins : bool
        是否用于 FFT

    返回
    ----
    w : ndarray
        窗函数

    支持的窗函数
    ------------
    - 'boxcar': 矩形窗
    - 'triang': 三角窗
    - 'blackman': Blackman 窗
    - 'hamming': Hamming 窗
    - 'hann': Hann 窗
    - 'bartlett': Bartlett 窗
    - 'flattop': 平顶窗
    - 'parzen': Parzen 窗
    - 'bohman': Bohman 窗
    - 'blackmanharris': Blackman-Harris 窗
    - 'nuttall': Nuttall 窗
    - 'barthann': Bartlett-Hann 窗
    - 'kaiser': Kaiser 窗 (需要 beta 参数)
    - 'gaussian': 高斯窗 (需要 std 参数)
    - 'chebwin': Chebyshev 窗 (需要 at 参数)

    示例
    ----
    >>> w = get_window('hann', 256)
    >>> w = get_window(('kaiser', 8.0), 256)
    """
    return _core._get_window(window, Nx)


class windows:
    """窗函数集合"""

    @staticmethod
    def hann(M: int, sym: bool = True):
        """Hann 窗"""
        n = M if sym else M + 1
        w = _core._get_window('hann', n)
        return w[:M] if not sym else w

    @staticmethod
    def hamming(M: int, sym: bool = True):
        """Hamming 窗"""
        n = M if sym else M + 1
        w = _core._get_window('hamming', n)
        return w[:M] if not sym else w

    @staticmethod
    def blackman(M: int, sym: bool = True):
        """Blackman 窗"""
        n = M if sym else M + 1
        w = _core._get_window('blackman', n)
        return w[:M] if not sym else w

    @staticmethod
    def kaiser(M: int, beta: float, sym: bool = True):
        """Kaiser 窗"""
        n = M if sym else M + 1
        w = _core._get_window(('kaiser', beta), n)
        return w[:M] if not sym else w

    @staticmethod
    def gaussian(M: int, std: float, sym: bool = True):
        """高斯窗"""
        n = M if sym else M + 1
        w = _core._get_window(('gaussian', std), n)
        return w[:M] if not sym else w

    @staticmethod
    def bartlett(M: int, sym: bool = True):
        """Bartlett 窗"""
        n = M if sym else M + 1
        w = _core._get_window('bartlett', n)
        return w[:M] if not sym else w

    @staticmethod
    def flattop(M: int, sym: bool = True):
        """平顶窗"""
        n = M if sym else M + 1
        w = _core._get_window('flattop', n)
        return w[:M] if not sym else w

    @staticmethod
    def tukey(M: int, alpha: float = 0.5, sym: bool = True):
        """Tukey 窗"""
        n = M if sym else M + 1
        # Tukey 窗自主实现
        m = np.arange(n)
        w = np.ones(n)
        width = int(alpha * (n - 1) / 2)
        if width > 0:
            # 左侧余弦上升
            w[:width + 1] = 0.5 * (1 - np.cos(np.pi * m[:width + 1] / width))
            # 右侧余弦下降
            w[-(width + 1):] = 0.5 * (1 - np.cos(np.pi * (n - 1 - m[-(width + 1):]) / width))
        return w[:M] if not sym else w

    @staticmethod
    def chebwin(M: int, at: float, sym: bool = True):
        """Chebyshev 窗"""
        n = M if sym else M + 1
        # Dolph-Chebyshev 窗自主实现
        order = n - 1
        beta = np.cosh(np.arccosh(10 ** (at / 20)) / order)
        k = np.arange(n)
        x = beta * np.cos(np.pi * k / n)
        # Chebyshev 多项式
        w_freq = np.zeros(n)
        for i in range(n):
            if np.abs(x[i]) <= 1:
                w_freq[i] = np.cos(order * np.arccos(x[i]))
            else:
                w_freq[i] = np.cosh(order * np.arccosh(np.abs(x[i])))
        # IDFT
        w = np.real(np.fft.ifft(w_freq))
        w = w / np.max(w)
        return w[:M] if not sym else w

    @staticmethod
    def dpss(M: int, NW: float, Kmax: int = None, sym: bool = True,
             norm: str = None, return_ratios: bool = False):
        """离散椭球序列 (DPSS/Slepian) 窗"""
        if Kmax is None:
            Kmax = 1
        tapers, eigenvalues = _core._dpss(M, NW, Kmax)
        if Kmax == 1:
            result = tapers[0]
        else:
            result = tapers
        if return_ratios:
            return result, eigenvalues
        return result
