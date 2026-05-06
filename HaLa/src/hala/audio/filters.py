"""
HaLa 音频处理 - 滤波器

提供各种音频滤波器。纯 NumPy 实现，不依赖 scipy。
"""

from typing import Union, Optional, Tuple
import numpy as np


# ---------------------------------------------------------------------------
# 原生 IIR 滤波器引擎
# ---------------------------------------------------------------------------

def _sosfilt(sos, x):
    """Apply cascaded second-order sections (SOS) filter to signal x."""
    y = np.array(x, dtype=np.float64)
    for section in sos:
        b0, b1, b2, a0, a1, a2 = section
        w1 = w2 = 0.0
        out = np.empty_like(y)
        for n in range(len(y)):
            w0 = y[n] - a1 * w1 - a2 * w2
            out[n] = b0 * w0 + b1 * w1 + b2 * w2
            w2 = w1
            w1 = w0
        y = out
    return y


def _sosfiltfilt(sos, x):
    """Zero-phase filtering: forward + backward pass through SOS sections."""
    y = _sosfilt(sos, x)
    y = _sosfilt(sos, y[::-1])[::-1]
    return y


def _lfilter(b, a, x):
    """Direct-form II IIR filter."""
    b = np.asarray(b, dtype=np.float64)
    a = np.asarray(a, dtype=np.float64)
    # Normalize
    if a[0] != 1.0:
        b = b / a[0]
        a = a / a[0]
    n = len(x)
    nb = len(b)
    na = len(a)
    y = np.zeros(n)
    for i in range(n):
        for j in range(nb):
            if i - j >= 0:
                y[i] += b[j] * x[i - j]
        for j in range(1, na):
            if i - j >= 0:
                y[i] -= a[j] * y[i - j]
    return y


def _filtfilt(b, a, x):
    """Zero-phase filtering using forward-backward lfilter."""
    y = _lfilter(b, a, x)
    y = _lfilter(b, a, y[::-1])[::-1]
    return y


# ---------------------------------------------------------------------------
# Butterworth filter design (native)
# ---------------------------------------------------------------------------

def _butter_lp_proto(order):
    """Return analog Butterworth lowpass prototype poles (unit cutoff)."""
    poles = []
    for k in range(order):
        theta = np.pi * (2 * k + order + 1) / (2 * order)
        poles.append(complex(np.cos(theta), np.sin(theta)))
    return poles


def _bilinear_zpk(z, p, k, fs):
    """Bilinear transform from s-domain to z-domain."""
    fs2 = 2.0 * fs
    z_d = [(fs2 + zi) / (fs2 - zi) for zi in z]
    p_d = [(fs2 + pi) / (fs2 - pi) for pi in p]
    # Add zeros at z = -1 for each excess pole
    num_extra = len(p) - len(z)
    z_d.extend([-1.0] * num_extra)
    # Gain adjustment
    k_d = k * np.real(np.prod([fs2 - zi for zi in z]) / np.prod([fs2 - pi for pi in p]))
    return z_d, p_d, k_d


def _zpk2sos(z, p, k):
    """Convert zero-pole-gain to second-order sections."""
    z = list(z)
    p = list(p)
    n = len(p)
    n_sections = (n + 1) // 2
    sos = []

    # Pair complex conjugate poles/zeros
    while len(p) > 1:
        # Pick the pole closest to unit circle
        p1 = p.pop(0)
        # Find its conjugate
        best_idx = 0
        best_dist = abs(p[0] - np.conj(p1))
        for i in range(1, len(p)):
            d = abs(p[i] - np.conj(p1))
            if d < best_dist:
                best_dist = d
                best_idx = i
        p2 = p.pop(best_idx)

        if len(z) >= 2:
            z1 = z.pop(0)
            best_idx = 0
            best_dist = abs(z[0] - np.conj(z1))
            for i in range(1, len(z)):
                d = abs(z[i] - np.conj(z1))
                if d < best_dist:
                    best_dist = d
                    best_idx = i
            z2 = z.pop(best_idx)
        elif len(z) == 1:
            z1 = z.pop(0)
            z2 = -1.0
        else:
            z1 = -1.0
            z2 = -1.0

        b = np.real(np.polymul([1, -z1], [1, -z2]))
        a = np.real(np.polymul([1, -p1], [1, -p2]))
        sos.append([b[0], b[1], b[2], a[0], a[1], a[2]])

    if len(p) == 1:
        p1 = p.pop(0)
        z1 = z.pop(0) if z else -1.0
        b = np.real(np.array([1, -z1, 0]))
        a = np.real(np.array([1, -p1, 0]))
        sos.append([b[0], b[1], b[2], a[0], a[1], a[2]])

    # Distribute gain to first section
    sos = np.array(sos)
    if len(sos) > 0:
        sos[0, :3] *= k
    return sos


def _butter_sos(order, cutoff, btype='low', fs=None):
    """Design Butterworth filter and return SOS sections.

    Parameters
    ----------
    order : int
    cutoff : float or [float, float]  -- normalized to Nyquist (0..1) if fs is None
    btype : str  -- 'low', 'high', 'band', 'bandstop'
    fs : float or None  -- sample rate
    """
    if fs is not None:
        nyq = fs / 2.0
        if isinstance(cutoff, (list, tuple, np.ndarray)):
            cutoff = [c / nyq for c in cutoff]
        else:
            cutoff = cutoff / nyq

    # Pre-warp
    if isinstance(cutoff, (list, tuple, np.ndarray)):
        Wn = [2.0 * np.tan(np.pi * c / 2.0) for c in cutoff]
    else:
        Wn = 2.0 * np.tan(np.pi * cutoff / 2.0)

    # Analog prototype poles (unit cutoff lowpass)
    poles = _butter_lp_proto(order)
    zeros = []
    k = 1.0

    # Frequency transform
    if btype == 'low':
        # Scale poles
        poles = [p * Wn for p in poles]
        k = Wn ** order
    elif btype == 'high':
        zeros = [0.0] * order
        poles = [Wn / p for p in poles]
        k = np.real(np.prod([-p for p in poles]) / np.prod([-z if z != 0 else 1 for z in zeros])) if zeros else 1.0
        k = 1.0  # Will be corrected by bilinear
        # Recalculate
        new_poles = [Wn / p for p in _butter_lp_proto(order)]
        new_zeros = [0.0] * order
        k = 1.0
        poles = new_poles
        zeros = new_zeros
    elif btype in ('band', 'bandpass'):
        bw = Wn[1] - Wn[0]
        w0 = np.sqrt(Wn[0] * Wn[1])
        new_poles = []
        new_zeros = [0.0] * order
        for p in poles:
            p_scaled = p * bw / 2.0
            disc = p_scaled ** 2 - w0 ** 2
            sq = np.sqrt(complex(disc))
            new_poles.append(p_scaled + sq)
            new_poles.append(p_scaled - sq)
        poles = new_poles
        zeros = new_zeros
        k = bw ** order
    elif btype == 'bandstop':
        bw = Wn[1] - Wn[0]
        w0 = np.sqrt(Wn[0] * Wn[1])
        new_poles = []
        new_zeros = []
        for _ in range(order):
            new_zeros.append(complex(0, w0))
            new_zeros.append(complex(0, -w0))
        for p in poles:
            p_bw = bw / (2.0 * p)
            disc = p_bw ** 2 - w0 ** 2
            sq = np.sqrt(complex(disc))
            new_poles.append(p_bw + sq)
            new_poles.append(p_bw - sq)
        poles = new_poles
        zeros = new_zeros
        k = 1.0

    # Bilinear transform (fs=2 for normalized frequency)
    z_d, p_d, k_d = _bilinear_zpk(zeros, poles, k, fs=2.0)

    # Correct gain at DC (lowpass/bandstop) or Nyquist (highpass) or center (bandpass)
    if btype == 'low' or btype == 'bandstop':
        # Evaluate at z=1 (DC)
        num = np.abs(np.prod([1.0 - zi for zi in z_d]))
        den = np.abs(np.prod([1.0 - pi for pi in p_d]))
        if den > 0:
            k_d = k_d * den / num if num > 0 else k_d
            k_d = 1.0 / den * num  # Normalize to unity at DC
            # Simpler: just set gain so H(1) = 1
            H_dc_num = np.prod([1.0 - zi for zi in z_d])
            H_dc_den = np.prod([1.0 - pi for pi in p_d])
            k_d = np.abs(H_dc_den / H_dc_num) if abs(H_dc_num) > 0 else 1.0
    elif btype == 'high':
        # Evaluate at z=-1 (Nyquist)
        H_ny_num = np.prod([-1.0 - zi for zi in z_d])
        H_ny_den = np.prod([-1.0 - pi for pi in p_d])
        k_d = np.abs(H_ny_den / H_ny_num) if abs(H_ny_num) > 0 else 1.0
    elif btype in ('band', 'bandpass'):
        # Evaluate at center frequency
        if isinstance(cutoff, (list, tuple, np.ndarray)):
            wc = np.pi * (cutoff[0] + cutoff[1]) / 2.0
        else:
            wc = np.pi * cutoff
        z_eval = np.exp(1j * wc)
        H_num = np.prod([z_eval - zi for zi in z_d])
        H_den = np.prod([z_eval - pi for pi in p_d])
        k_d = np.abs(H_den / H_num) if abs(H_num) > 0 else 1.0

    sos = _zpk2sos(z_d, p_d, k_d)
    return sos


def _butter_ba(order, cutoff, btype='low'):
    """Design Butterworth filter, return (b, a) coefficients.

    cutoff is normalized to Nyquist (0..1).
    """
    sos = _butter_sos(order, cutoff, btype)
    # Convert SOS to transfer function
    b = np.array([1.0])
    a = np.array([1.0])
    for section in sos:
        b = np.convolve(b, section[:3])
        a = np.convolve(a, section[3:])
    return b, a


# ---------------------------------------------------------------------------
# Public filter functions
# ---------------------------------------------------------------------------

def lowpass(data: np.ndarray, sr: int, cutoff: float,
            order: int = 5) -> np.ndarray:
    """
    低通滤波器

    Args:
        data: 音频数据
        sr: 采样率
        cutoff: 截止频率 (Hz)
        order: 滤波器阶数

    Returns:
        滤波后的音频
    """
    sos = _butter_sos(order, cutoff, btype='low', fs=sr)
    return _sosfiltfilt(sos, data)


def highpass(data: np.ndarray, sr: int, cutoff: float,
             order: int = 5) -> np.ndarray:
    """
    高通滤波器

    Args:
        data: 音频数据
        sr: 采样率
        cutoff: 截止频率 (Hz)
        order: 滤波器阶数

    Returns:
        滤波后的音频
    """
    sos = _butter_sos(order, cutoff, btype='high', fs=sr)
    return _sosfiltfilt(sos, data)


def bandpass(data: np.ndarray, sr: int, low_cutoff: float,
             high_cutoff: float, order: int = 5) -> np.ndarray:
    """
    带通滤波器

    Args:
        data: 音频数据
        sr: 采样率
        low_cutoff: 低截止频率 (Hz)
        high_cutoff: 高截止频率 (Hz)
        order: 滤波器阶数

    Returns:
        滤波后的音频
    """
    sos = _butter_sos(order, [low_cutoff, high_cutoff], btype='band', fs=sr)
    return _sosfiltfilt(sos, data)


def bandstop(data: np.ndarray, sr: int, low_cutoff: float,
             high_cutoff: float, order: int = 5) -> np.ndarray:
    """
    带阻滤波器（陷波器）

    Args:
        data: 音频数据
        sr: 采样率
        low_cutoff: 低截止频率 (Hz)
        high_cutoff: 高截止频率 (Hz)
        order: 滤波器阶数

    Returns:
        滤波后的音频
    """
    sos = _butter_sos(order, [low_cutoff, high_cutoff], btype='bandstop', fs=sr)
    return _sosfiltfilt(sos, data)


def notch(data: np.ndarray, sr: int, freq: float,
          Q: float = 30.0) -> np.ndarray:
    """
    陷波滤波器

    Args:
        data: 音频数据
        sr: 采样率
        freq: 陷波频率 (Hz)
        Q: 品质因数

    Returns:
        滤波后的音频
    """
    w0 = 2 * np.pi * freq / sr
    alpha = np.sin(w0) / (2 * Q)
    cos_w0 = np.cos(w0)

    b0 = 1.0
    b1 = -2.0 * cos_w0
    b2 = 1.0
    a0 = 1.0 + alpha
    a1 = -2.0 * cos_w0
    a2 = 1.0 - alpha

    b = np.array([b0, b1, b2]) / a0
    a = np.array([1.0, a1 / a0, a2 / a0])
    return _filtfilt(b, a, data)


def peak(data: np.ndarray, sr: int, freq: float,
         Q: float = 1.0, gain_db: float = 6.0) -> np.ndarray:
    """
    峰值均衡器

    Args:
        data: 音频数据
        sr: 采样率
        freq: 中心频率 (Hz)
        Q: 品质因数
        gain_db: 增益 (dB)

    Returns:
        滤波后的音频
    """
    w0 = 2 * np.pi * freq / sr
    A = 10 ** (gain_db / 40)
    alpha = np.sin(w0) / (2 * Q)
    cos_w0 = np.cos(w0)

    b0 = 1 + alpha * A
    b1 = -2 * cos_w0
    b2 = 1 - alpha * A
    a0 = 1 + alpha / A
    a1 = -2 * cos_w0
    a2 = 1 - alpha / A

    b = np.array([b0, b1, b2]) / a0
    a = np.array([1, a1 / a0, a2 / a0])
    return _filtfilt(b, a, data)


def lowshelf(data: np.ndarray, sr: int, freq: float,
             gain_db: float = 6.0, Q: float = 0.707) -> np.ndarray:
    """
    低频搁架均衡器

    Args:
        data: 音频数据
        sr: 采样率
        freq: 转折频率 (Hz)
        gain_db: 增益 (dB)
        Q: 品质因数

    Returns:
        滤波后的音频
    """
    A = 10 ** (gain_db / 40)
    w0 = 2 * np.pi * freq / sr
    alpha = np.sin(w0) / (2 * Q)

    cos_w0 = np.cos(w0)
    sqrt_A = np.sqrt(A)

    b0 = A * ((A + 1) - (A - 1) * cos_w0 + 2 * sqrt_A * alpha)
    b1 = 2 * A * ((A - 1) - (A + 1) * cos_w0)
    b2 = A * ((A + 1) - (A - 1) * cos_w0 - 2 * sqrt_A * alpha)
    a0 = (A + 1) + (A - 1) * cos_w0 + 2 * sqrt_A * alpha
    a1 = -2 * ((A - 1) + (A + 1) * cos_w0)
    a2 = (A + 1) + (A - 1) * cos_w0 - 2 * sqrt_A * alpha

    b = np.array([b0, b1, b2]) / a0
    a = np.array([1, a1 / a0, a2 / a0])
    return _filtfilt(b, a, data)


def highshelf(data: np.ndarray, sr: int, freq: float,
              gain_db: float = 6.0, Q: float = 0.707) -> np.ndarray:
    """
    高频搁架均衡器

    Args:
        data: 音频数据
        sr: 采样率
        freq: 转折频率 (Hz)
        gain_db: 增益 (dB)
        Q: 品质因数

    Returns:
        滤波后的音频
    """
    A = 10 ** (gain_db / 40)
    w0 = 2 * np.pi * freq / sr
    alpha = np.sin(w0) / (2 * Q)

    cos_w0 = np.cos(w0)
    sqrt_A = np.sqrt(A)

    b0 = A * ((A + 1) + (A - 1) * cos_w0 + 2 * sqrt_A * alpha)
    b1 = -2 * A * ((A - 1) + (A + 1) * cos_w0)
    b2 = A * ((A + 1) + (A - 1) * cos_w0 - 2 * sqrt_A * alpha)
    a0 = (A + 1) - (A - 1) * cos_w0 + 2 * sqrt_A * alpha
    a1 = 2 * ((A - 1) - (A + 1) * cos_w0)
    a2 = (A + 1) - (A - 1) * cos_w0 - 2 * sqrt_A * alpha

    b = np.array([b0, b1, b2]) / a0
    a = np.array([1, a1 / a0, a2 / a0])
    return _filtfilt(b, a, data)


def parametric_eq(data: np.ndarray, sr: int,
                  bands: list) -> np.ndarray:
    """
    参数均衡器

    Args:
        data: 音频数据
        sr: 采样率
        bands: 频段列表，每个频段为 (freq, gain_db, Q) 或 (type, freq, gain_db, Q)
               type: 'peak', 'lowshelf', 'highshelf', 'lowpass', 'highpass'

    Returns:
        滤波后的音频

    Examples:
        >>> bands = [
        ...     ('lowshelf', 100, 3, 0.7),
        ...     ('peak', 1000, -2, 2),
        ...     ('highshelf', 8000, 2, 0.7),
        ... ]
        >>> eq_audio = parametric_eq(audio, sr, bands)
    """
    output = data.copy()

    for band in bands:
        if len(band) == 3:
            freq, gain_db, Q = band
            band_type = 'peak'
        else:
            band_type, freq, gain_db, Q = band

        if band_type == 'peak':
            output = peak(output, sr, freq, Q, gain_db)
        elif band_type == 'lowshelf':
            output = lowshelf(output, sr, freq, gain_db, Q)
        elif band_type == 'highshelf':
            output = highshelf(output, sr, freq, gain_db, Q)
        elif band_type == 'lowpass':
            output = lowpass(output, sr, freq)
        elif band_type == 'highpass':
            output = highpass(output, sr, freq)

    return output


def dc_block(data: np.ndarray, R: float = 0.995) -> np.ndarray:
    """
    直流阻断滤波器

    Args:
        data: 音频数据
        R: 滤波器系数 (接近 1)

    Returns:
        滤波后的音频
    """
    output = np.zeros_like(data)
    x_prev = 0
    y_prev = 0

    for i in range(len(data)):
        output[i] = data[i] - x_prev + R * y_prev
        x_prev = data[i]
        y_prev = output[i]

    return output


def preemphasis(data: np.ndarray, coef: float = 0.97) -> np.ndarray:
    """
    预加重滤波器

    Args:
        data: 音频数据
        coef: 预加重系数

    Returns:
        滤波后的音频
    """
    return np.append(data[0], data[1:] - coef * data[:-1])


def deemphasis(data: np.ndarray, coef: float = 0.97) -> np.ndarray:
    """
    去加重滤波器

    Args:
        data: 音频数据
        coef: 去加重系数

    Returns:
        滤波后的音频
    """
    output = np.zeros_like(data)
    output[0] = data[0]

    for i in range(1, len(data)):
        output[i] = data[i] + coef * output[i - 1]

    return output


def a_weighting(data: np.ndarray, sr: int) -> np.ndarray:
    """
    A 加权滤波器

    Args:
        data: 音频数据
        sr: 采样率

    Returns:
        A 加权后的音频
    """
    # 简化实现：使用高通和低通组合
    output = highpass(data, sr, 20, order=2)
    output = highpass(output, sr, 100, order=1)
    output = lowpass(output, sr, 10000, order=1)

    return output


def c_weighting(data: np.ndarray, sr: int) -> np.ndarray:
    """
    C 加权滤波器

    Args:
        data: 音频数据
        sr: 采样率

    Returns:
        C 加权后的音频
    """
    # 简化实现
    output = highpass(data, sr, 20, order=2)
    output = lowpass(output, sr, 10000, order=2)

    return output
