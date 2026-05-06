"""
HaLa 信号处理 - 峰值检测

提供峰值检测、峰值分析等功能。
使用 numpy 自主实现，不依赖 scipy。
"""

import numpy as np
from typing import Union, Tuple, Optional, Dict


def find_peaks(x, height=None, threshold=None, distance: int = None,
               prominence=None, width=None, wlen: int = None,
               rel_height: float = 0.5, plateau_size=None):
    """
    检测信号中的峰值

    参数
    ----
    x : array_like
        输入信号
    height : float or tuple, optional
        峰值高度要求
    threshold : float or tuple, optional
        与相邻样本的最小差值
    distance : int, optional
        峰值之间的最小距离
    prominence : float or tuple, optional
        峰值突出度要求
    width : float or tuple, optional
        峰值宽度要求
    wlen : int, optional
        计算突出度的窗口长度
    rel_height : float
        计算宽度时的相对高度
    plateau_size : int or tuple, optional
        平台大小要求

    返回
    ----
    peaks : ndarray
        峰值索引
    properties : dict
        峰值属性字典

    示例
    ----
    >>> peaks, props = find_peaks(x, height=0.5, distance=10)
    >>> # 获取峰值高度
    >>> heights = props['peak_heights']
    """
    x = np.asarray(x, dtype=float)
    properties = {}

    # 基本峰值检测：局部最大值
    peaks = _find_local_maxima(x)

    if len(peaks) == 0:
        return peaks, properties

    # 高度过滤
    if height is not None:
        hmin, hmax = _unpack_condition(height)
        peak_heights = x[peaks]
        keep = np.ones(len(peaks), dtype=bool)
        if hmin is not None:
            keep &= peak_heights >= hmin
        if hmax is not None:
            keep &= peak_heights <= hmax
        peaks = peaks[keep]
        properties['peak_heights'] = x[peaks]

    # 阈值过滤
    if threshold is not None:
        tmin, tmax = _unpack_condition(threshold)
        keep = np.ones(len(peaks), dtype=bool)
        for i, p in enumerate(peaks):
            left_diff = x[p] - x[max(0, p - 1)]
            right_diff = x[p] - x[min(len(x) - 1, p + 1)]
            min_diff = min(left_diff, right_diff)
            max_diff = max(left_diff, right_diff)
            if tmin is not None and min_diff < tmin:
                keep[i] = False
            if tmax is not None and max_diff > tmax:
                keep[i] = False
        peaks = peaks[keep]

    # 距离过滤
    if distance is not None and len(peaks) > 0:
        peaks = _filter_by_distance(x, peaks, distance)

    # 突出度过滤
    if prominence is not None and len(peaks) > 0:
        proms, left_bases, right_bases = peak_prominences(x, peaks, wlen=wlen)
        pmin, pmax = _unpack_condition(prominence)
        keep = np.ones(len(peaks), dtype=bool)
        if pmin is not None:
            keep &= proms >= pmin
        if pmax is not None:
            keep &= proms <= pmax
        peaks = peaks[keep]
        properties['prominences'] = proms[keep]
        properties['left_bases'] = left_bases[keep]
        properties['right_bases'] = right_bases[keep]

    # 宽度过滤
    if width is not None and len(peaks) > 0:
        widths_arr, width_heights, left_ips, right_ips = peak_widths(
            x, peaks, rel_height=rel_height)
        wmin, wmax = _unpack_condition(width)
        keep = np.ones(len(peaks), dtype=bool)
        if wmin is not None:
            keep &= widths_arr >= wmin
        if wmax is not None:
            keep &= widths_arr <= wmax
        peaks = peaks[keep]
        properties['widths'] = widths_arr[keep]
        properties['width_heights'] = width_heights[keep]

    if 'peak_heights' not in properties and len(peaks) > 0:
        properties['peak_heights'] = x[peaks]

    return peaks, properties


def _find_local_maxima(x):
    """找到所有局部最大值"""
    if len(x) < 3:
        return np.array([], dtype=int)
    greater_left = x[1:-1] > x[:-2]
    greater_right = x[1:-1] > x[2:]
    equal_left = x[1:-1] == x[:-2]
    equal_right = x[1:-1] == x[2:]
    peaks = np.where(
        (greater_left & greater_right) |
        (greater_left & equal_right) |
        (equal_left & greater_right)
    )[0] + 1
    return peaks


def _unpack_condition(condition):
    """解包条件为 (min, max)"""
    if isinstance(condition, (list, tuple, np.ndarray)):
        return condition[0], condition[1]
    else:
        return condition, None


def _filter_by_distance(x, peaks, distance):
    """按最小距离过滤峰值（保留较高的峰值）"""
    priority = np.argsort(-x[peaks])
    keep = np.ones(len(peaks), dtype=bool)

    for i in priority:
        if not keep[i]:
            continue
        for j in range(len(peaks)):
            if j != i and keep[j]:
                if abs(peaks[i] - peaks[j]) < distance:
                    keep[j] = False

    return peaks[keep]


def peak_prominences(x, peaks, wlen: int = None):
    """
    计算峰值突出度

    突出度是峰值相对于周围最高轮廓线的高度。

    参数
    ----
    x : array_like
        输入信号
    peaks : array_like
        峰值索引
    wlen : int, optional
        窗口长度

    返回
    ----
    prominences : ndarray
        突出度
    left_bases : ndarray
        左基点索引
    right_bases : ndarray
        右基点索引

    示例
    ----
    >>> peaks, _ = find_peaks(x)
    >>> prominences, left_bases, right_bases = peak_prominences(x, peaks)
    """
    x = np.asarray(x, dtype=float)
    peaks = np.asarray(peaks)

    prominences = np.empty(len(peaks))
    left_bases = np.empty(len(peaks), dtype=int)
    right_bases = np.empty(len(peaks), dtype=int)

    for i, peak in enumerate(peaks):
        if wlen is not None:
            left_bound = max(0, peak - wlen // 2)
            right_bound = min(len(x) - 1, peak + wlen // 2)
        else:
            left_bound = 0
            right_bound = len(x) - 1

        # 向左搜索最低点
        left_min = peak
        for j in range(peak - 1, left_bound - 1, -1):
            if x[j] < x[left_min]:
                left_min = j
            if x[j] > x[peak]:
                break

        # 向右搜索最低点
        right_min = peak
        for j in range(peak + 1, right_bound + 1):
            if x[j] < x[right_min]:
                right_min = j
            if x[j] > x[peak]:
                break

        ref = max(x[left_min], x[right_min])
        prominences[i] = x[peak] - ref
        left_bases[i] = left_min
        right_bases[i] = right_min

    return prominences, left_bases, right_bases


def peak_widths(x, peaks, rel_height: float = 0.5, prominence_data=None, wlen: int = None):
    """
    计算峰值宽度

    参数
    ----
    x : array_like
        输入信号
    peaks : array_like
        峰值索引
    rel_height : float
        计算宽度的相对高度 (0 到 1)
    prominence_data : tuple, optional
        预计算的突出度数据
    wlen : int, optional
        窗口长度

    返回
    ----
    widths : ndarray
        峰值宽度
    width_heights : ndarray
        计算宽度时的高度
    left_ips : ndarray
        左交点
    right_ips : ndarray
        右交点

    示例
    ----
    >>> peaks, _ = find_peaks(x)
    >>> widths, heights, left, right = peak_widths(x, peaks, rel_height=0.5)
    """
    x = np.asarray(x, dtype=float)
    peaks = np.asarray(peaks)

    if prominence_data is not None:
        prominences, left_bases, right_bases = prominence_data
    else:
        prominences, left_bases, right_bases = peak_prominences(x, peaks, wlen=wlen)

    widths = np.empty(len(peaks))
    width_heights = np.empty(len(peaks))
    left_ips = np.empty(len(peaks))
    right_ips = np.empty(len(peaks))

    for i, peak in enumerate(peaks):
        height = x[peak] - prominences[i] * rel_height
        width_heights[i] = height

        # 向左找交点
        left_ip = float(peak)
        for j in range(peak - 1, -1, -1):
            if x[j] <= height:
                if x[j + 1] != x[j]:
                    left_ip = j + (height - x[j]) / (x[j + 1] - x[j])
                else:
                    left_ip = float(j)
                break
        left_ips[i] = left_ip

        # 向右找交点
        right_ip = float(peak)
        for j in range(peak + 1, len(x)):
            if x[j] <= height:
                if x[j - 1] != x[j]:
                    right_ip = j - 1 + (height - x[j - 1]) / (x[j] - x[j - 1])
                else:
                    right_ip = float(j)
                break
        right_ips[i] = right_ip

        widths[i] = right_ips[i] - left_ips[i]

    return widths, width_heights, left_ips, right_ips


# ============ 额外的峰值分析函数 ============

def find_peaks_cwt(vector, widths, wavelet=None, max_distances=None,
                   gap_thresh=None, min_length=None, min_snr: float = 1,
                   noise_perc: float = 10, window_size: int = None):
    """
    使用连续小波变换检测峰值

    参数
    ----
    vector : array_like
        输入信号
    widths : array_like
        用于计算 CWT 的宽度数组
    wavelet : callable, optional
        小波函数（默认为 Ricker 小波）
    max_distances : array_like, optional
        最大距离
    gap_thresh : float, optional
        间隙阈值
    min_length : int, optional
        最小脊线长度
    min_snr : float
        最小信噪比
    noise_perc : float
        噪声百分位数
    window_size : int, optional
        窗口大小

    返回
    ----
    peaks : ndarray
        峰值索引
    """
    vector = np.asarray(vector, dtype=float)
    widths = np.asarray(widths)

    if wavelet is None:
        def wavelet(points, a):
            t = np.linspace(-a * 4, a * 4, points)
            A = 2 / (np.sqrt(3 * a) * (np.pi ** 0.25))
            return A * (1 - (t / a) ** 2) * np.exp(-t ** 2 / (2 * a ** 2))

    # CWT 矩阵
    cwt_matrix = np.zeros((len(widths), len(vector)))
    for i, w in enumerate(widths):
        n = min(10 * int(w), len(vector))
        if n % 2 == 0:
            n += 1
        if n < 3:
            n = 3
        wav = wavelet(n, w)
        cwt_matrix[i] = np.convolve(vector, wav, mode='same')

    # 在每个尺度上找局部最大值
    ridge_lines = []
    for i in range(len(widths)):
        row = cwt_matrix[i]
        local_peaks = _find_local_maxima(row)
        for p in local_peaks:
            ridge_lines.append(p)

    if len(ridge_lines) == 0:
        return np.array([], dtype=int)

    # 统计每个位置出现的次数
    counts = np.bincount(ridge_lines, minlength=len(vector))
    if min_length is None:
        min_length = max(1, len(widths) // 4)
    candidate_peaks = np.where(counts >= min_length)[0]

    # SNR 过滤
    if len(candidate_peaks) > 0 and min_snr > 0:
        noise_level = np.percentile(np.abs(vector), noise_perc)
        if noise_level > 0:
            snr = np.abs(vector[candidate_peaks]) / noise_level
            candidate_peaks = candidate_peaks[snr >= min_snr]

    return candidate_peaks


def find_valleys(x, **kwargs):
    """
    检测信号中的谷值

    参数与 find_peaks 相同，但检测的是谷值（局部最小值）。

    参数
    ----
    x : array_like
        输入信号
    **kwargs
        传递给 find_peaks 的参数

    返回
    ----
    valleys : ndarray
        谷值索引
    properties : dict
        谷值属性字典

    示例
    ----
    >>> valleys, props = find_valleys(x, distance=10)
    """
    valleys, properties = find_peaks(-np.asarray(x), **kwargs)
    return valleys, properties


def peak_analysis(x, peaks=None, **kwargs) -> Dict:
    """
    综合峰值分析

    参数
    ----
    x : array_like
        输入信号
    peaks : array_like, optional
        预先检测的峰值索引
    **kwargs
        传递给 find_peaks 的参数

    返回
    ----
    analysis : dict
        包含以下键的字典:
        - 'peaks': 峰值索引
        - 'heights': 峰值高度
        - 'prominences': 突出度
        - 'widths': 宽度
        - 'left_bases': 左基点
        - 'right_bases': 右基点

    示例
    ----
    >>> result = peak_analysis(x, height=0.5, distance=10)
    >>> print(f"找到 {len(result['peaks'])} 个峰值")
    """
    x = np.asarray(x)

    if peaks is None:
        peaks, properties = find_peaks(x, **kwargs)
    else:
        peaks = np.asarray(peaks)
        properties = {}

    # 计算突出度
    prominences, left_bases, right_bases = peak_prominences(x, peaks)

    # 计算宽度
    widths, width_heights, left_ips, right_ips = peak_widths(x, peaks)

    return {
        'peaks': peaks,
        'heights': x[peaks],
        'prominences': prominences,
        'widths': widths,
        'left_bases': left_bases,
        'right_bases': right_bases,
        'left_ips': left_ips,
        'right_ips': right_ips,
        'width_heights': width_heights,
    }


def envelope(x, method: str = 'hilbert'):
    """
    计算信号包络

    参数
    ----
    x : array_like
        输入信号
    method : str
        方法: 'hilbert' (希尔伯特变换), 'peak' (峰值插值)

    返回
    ----
    env : ndarray
        包络信号

    示例
    ----
    >>> env = envelope(x, method='hilbert')
    """
    x = np.asarray(x, dtype=float)

    if method == 'hilbert':
        analytic = _hilbert(x)
        return np.abs(analytic)

    elif method == 'peak':
        peaks, _ = find_peaks(np.abs(x))
        if len(peaks) < 2:
            return np.abs(x)
        # 使用 numpy 线性插值
        return np.interp(np.arange(len(x)), peaks, np.abs(x[peaks]))

    else:
        raise ValueError(f"未知方法: {method}")


def _hilbert(x):
    """
    希尔伯特变换 - 使用 FFT 实现

    返回解析信号 x + j*H(x)
    """
    N = len(x)
    X = np.fft.fft(x)

    h = np.zeros(N)
    if N % 2 == 0:
        h[0] = 1
        h[N // 2] = 1
        h[1:N // 2] = 2
    else:
        h[0] = 1
        h[1:(N + 1) // 2] = 2

    return np.fft.ifft(X * h)


def zero_crossings(x, rising: bool = None):
    """
    检测零交叉点

    参数
    ----
    x : array_like
        输入信号
    rising : bool, optional
        None: 所有零交叉
        True: 仅上升沿
        False: 仅下降沿

    返回
    ----
    crossings : ndarray
        零交叉点索引

    示例
    ----
    >>> crossings = zero_crossings(x)
    >>> rising_crossings = zero_crossings(x, rising=True)
    """
    x = np.asarray(x)
    signs = np.sign(x)
    sign_changes = np.diff(signs)

    if rising is None:
        crossings = np.where(sign_changes != 0)[0]
    elif rising:
        crossings = np.where(sign_changes > 0)[0]
    else:
        crossings = np.where(sign_changes < 0)[0]

    return crossings
