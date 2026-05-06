"""
HaLa 音频处理 - 频谱分析

提供音频频谱分析功能。
"""

from typing import Union, Optional, Tuple
import numpy as np


def stft(data: np.ndarray, n_fft: int = 2048, hop_length: Optional[int] = None,
         win_length: Optional[int] = None, window: str = 'hann',
         center: bool = True) -> np.ndarray:
    """
    短时傅里叶变换 (STFT)

    Args:
        data: 音频数据
        n_fft: FFT 大小
        hop_length: 帧移（默认 n_fft // 4）
        win_length: 窗长度（默认 n_fft）
        window: 窗函数类型
        center: 是否在信号两端填充

    Returns:
        STFT 矩阵 (n_fft//2+1, n_frames)

    Examples:
        >>> S = stft(audio, n_fft=2048)
        >>> magnitude = np.abs(S)
        >>> phase = np.angle(S)
    """
    if hop_length is None:
        hop_length = n_fft // 4
    if win_length is None:
        win_length = n_fft

    # 获取窗函数
    if window == 'hann':
        win = np.hanning(win_length)
    elif window == 'hamming':
        win = np.hamming(win_length)
    elif window == 'blackman':
        win = np.blackman(win_length)
    else:
        win = np.ones(win_length)

    # 填充窗到 n_fft
    if win_length < n_fft:
        win = np.pad(win, (0, n_fft - win_length))

    # 中心填充
    if center:
        data = np.pad(data, n_fft // 2, mode='reflect')

    # 计算帧数
    n_frames = (len(data) - n_fft) // hop_length + 1

    # STFT
    stft_matrix = np.zeros((n_fft // 2 + 1, n_frames), dtype=complex)

    for i in range(n_frames):
        start = i * hop_length
        frame = data[start:start + n_fft] * win
        stft_matrix[:, i] = np.fft.rfft(frame)

    return stft_matrix


def istft(stft_matrix: np.ndarray, hop_length: Optional[int] = None,
          win_length: Optional[int] = None, window: str = 'hann',
          center: bool = True, length: Optional[int] = None) -> np.ndarray:
    """
    逆短时傅里叶变换 (ISTFT)

    Args:
        stft_matrix: STFT 矩阵
        hop_length: 帧移
        win_length: 窗长度
        window: 窗函数类型
        center: 是否去除填充
        length: 输出长度

    Returns:
        重建的音频信号
    """
    n_fft = (stft_matrix.shape[0] - 1) * 2
    n_frames = stft_matrix.shape[1]

    if hop_length is None:
        hop_length = n_fft // 4
    if win_length is None:
        win_length = n_fft

    # 获取窗函数
    if window == 'hann':
        win = np.hanning(win_length)
    elif window == 'hamming':
        win = np.hamming(win_length)
    elif window == 'blackman':
        win = np.blackman(win_length)
    else:
        win = np.ones(win_length)

    if win_length < n_fft:
        win = np.pad(win, (0, n_fft - win_length))

    # 输出长度
    expected_length = n_fft + hop_length * (n_frames - 1)
    output = np.zeros(expected_length)
    window_sum = np.zeros(expected_length)

    for i in range(n_frames):
        start = i * hop_length
        frame = np.fft.irfft(stft_matrix[:, i])
        output[start:start + n_fft] += frame * win
        window_sum[start:start + n_fft] += win ** 2

    # 归一化
    window_sum[window_sum < 1e-8] = 1e-8
    output /= window_sum

    # 去除填充
    if center:
        output = output[n_fft // 2:-n_fft // 2]

    if length is not None:
        output = output[:length]

    return output


def spectrogram(data: np.ndarray, sr: int = 22050, n_fft: int = 2048,
                hop_length: Optional[int] = None, win_length: Optional[int] = None,
                window: str = 'hann', power: float = 2.0) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    计算频谱图

    Args:
        data: 音频数据
        sr: 采样率
        n_fft: FFT 大小
        hop_length: 帧移
        win_length: 窗长度
        window: 窗函数
        power: 幂次（1=幅度，2=功率）

    Returns:
        (频率数组, 时间数组, 频谱图)
    """
    if hop_length is None:
        hop_length = n_fft // 4

    S = stft(data, n_fft, hop_length, win_length, window)
    spec = np.abs(S) ** power

    # 频率轴
    freqs = np.fft.rfftfreq(n_fft, 1 / sr)

    # 时间轴
    n_frames = spec.shape[1]
    times = np.arange(n_frames) * hop_length / sr

    return freqs, times, spec


def melspectrogram(data: np.ndarray, sr: int = 22050, n_fft: int = 2048,
                   hop_length: Optional[int] = None, n_mels: int = 128,
                   fmin: float = 0.0, fmax: Optional[float] = None) -> np.ndarray:
    """
    计算 Mel 频谱图

    Args:
        data: 音频数据
        sr: 采样率
        n_fft: FFT 大小
        hop_length: 帧移
        n_mels: Mel 滤波器数量
        fmin: 最低频率
        fmax: 最高频率

    Returns:
        Mel 频谱图
    """
    if hop_length is None:
        hop_length = n_fft // 4
    if fmax is None:
        fmax = sr / 2

    # 计算功率谱
    S = stft(data, n_fft, hop_length)
    power_spec = np.abs(S) ** 2

    # 创建 Mel 滤波器组
    mel_filters = mel_filterbank(sr, n_fft, n_mels, fmin, fmax)

    # 应用滤波器
    mel_spec = mel_filters @ power_spec

    return mel_spec


def mel_filterbank(sr: int, n_fft: int, n_mels: int,
                   fmin: float = 0.0, fmax: Optional[float] = None) -> np.ndarray:
    """
    创建 Mel 滤波器组

    Args:
        sr: 采样率
        n_fft: FFT 大小
        n_mels: 滤波器数量
        fmin: 最低频率
        fmax: 最高频率

    Returns:
        Mel 滤波器矩阵 (n_mels, n_fft//2+1)
    """
    if fmax is None:
        fmax = sr / 2

    # Hz 到 Mel 转换
    def hz_to_mel(hz):
        return 2595 * np.log10(1 + hz / 700)

    def mel_to_hz(mel):
        return 700 * (10 ** (mel / 2595) - 1)

    # Mel 刻度上的等间距点
    mel_min = hz_to_mel(fmin)
    mel_max = hz_to_mel(fmax)
    mel_points = np.linspace(mel_min, mel_max, n_mels + 2)
    hz_points = mel_to_hz(mel_points)

    # 转换为 FFT bin
    bin_points = np.floor((n_fft + 1) * hz_points / sr).astype(int)

    # 创建滤波器
    n_bins = n_fft // 2 + 1
    filters = np.zeros((n_mels, n_bins))

    for i in range(n_mels):
        left = bin_points[i]
        center = bin_points[i + 1]
        right = bin_points[i + 2]

        # 上升斜坡
        for j in range(left, center):
            if j < n_bins:
                filters[i, j] = (j - left) / (center - left)

        # 下降斜坡
        for j in range(center, right):
            if j < n_bins:
                filters[i, j] = (right - j) / (right - center)

    return filters


def mfcc(data: np.ndarray, sr: int = 22050, n_mfcc: int = 13,
         n_fft: int = 2048, hop_length: Optional[int] = None,
         n_mels: int = 128) -> np.ndarray:
    """
    计算 MFCC (Mel 频率倒谱系数)

    Args:
        data: 音频数据
        sr: 采样率
        n_mfcc: MFCC 系数数量
        n_fft: FFT 大小
        hop_length: 帧移
        n_mels: Mel 滤波器数量

    Returns:
        MFCC 矩阵 (n_mfcc, n_frames)
    """
    # 计算 Mel 频谱图
    mel_spec = melspectrogram(data, sr, n_fft, hop_length, n_mels)

    # 转换为对数刻度
    log_mel = np.log(mel_spec + 1e-10)

    # DCT (Type-II, ortho normalized) — native implementation
    N = log_mel.shape[0]
    n = np.arange(N)
    k = np.arange(n_mfcc)
    # DCT-II: X[k] = 2 * sum_n x[n] * cos(pi*(2n+1)*k / (2N))
    dct_matrix = np.cos(np.pi * k[:, None] * (2 * n[None, :] + 1) / (2 * N))
    mfccs = dct_matrix @ log_mel
    # Ortho normalization
    mfccs[0] *= 1.0 / np.sqrt(4 * N)
    mfccs[1:] *= np.sqrt(2.0 / (4 * N))

    return mfccs


def chroma(data: np.ndarray, sr: int = 22050, n_fft: int = 2048,
           hop_length: Optional[int] = None, n_chroma: int = 12) -> np.ndarray:
    """
    计算色度特征 (Chroma)

    Args:
        data: 音频数据
        sr: 采样率
        n_fft: FFT 大小
        hop_length: 帧移
        n_chroma: 色度数量（通常为 12）

    Returns:
        色度特征矩阵
    """
    if hop_length is None:
        hop_length = n_fft // 4

    # 计算功率谱
    S = stft(data, n_fft, hop_length)
    power_spec = np.abs(S) ** 2

    # 频率到色度映射
    freqs = np.fft.rfftfreq(n_fft, 1 / sr)
    freqs[0] = 1e-10  # 避免 log(0)

    # 计算色度
    A440 = 440.0
    chroma_map = np.round(12 * np.log2(freqs / A440)) % 12

    # 聚合到色度 bin
    chroma_spec = np.zeros((n_chroma, power_spec.shape[1]))
    for i in range(len(freqs)):
        chroma_idx = int(chroma_map[i])
        chroma_spec[chroma_idx] += power_spec[i]

    # 归一化
    chroma_spec /= np.max(chroma_spec, axis=0, keepdims=True) + 1e-10

    return chroma_spec


def spectral_centroid(data: np.ndarray, sr: int = 22050,
                      n_fft: int = 2048, hop_length: Optional[int] = None) -> np.ndarray:
    """
    计算频谱质心

    Args:
        data: 音频数据
        sr: 采样率
        n_fft: FFT 大小
        hop_length: 帧移

    Returns:
        频谱质心序列
    """
    if hop_length is None:
        hop_length = n_fft // 4

    S = np.abs(stft(data, n_fft, hop_length))
    freqs = np.fft.rfftfreq(n_fft, 1 / sr)

    # 计算质心
    centroid = np.sum(freqs[:, np.newaxis] * S, axis=0) / (np.sum(S, axis=0) + 1e-10)

    return centroid


def spectral_bandwidth(data: np.ndarray, sr: int = 22050,
                       n_fft: int = 2048, hop_length: Optional[int] = None) -> np.ndarray:
    """
    计算频谱带宽

    Args:
        data: 音频数据
        sr: 采样率
        n_fft: FFT 大小
        hop_length: 帧移

    Returns:
        频谱带宽序列
    """
    if hop_length is None:
        hop_length = n_fft // 4

    S = np.abs(stft(data, n_fft, hop_length))
    freqs = np.fft.rfftfreq(n_fft, 1 / sr)

    centroid = spectral_centroid(data, sr, n_fft, hop_length)

    # 计算带宽
    deviation = freqs[:, np.newaxis] - centroid
    bandwidth = np.sqrt(np.sum(S * deviation ** 2, axis=0) / (np.sum(S, axis=0) + 1e-10))

    return bandwidth


def spectral_rolloff(data: np.ndarray, sr: int = 22050,
                     n_fft: int = 2048, hop_length: Optional[int] = None,
                     roll_percent: float = 0.85) -> np.ndarray:
    """
    计算频谱滚降点

    Args:
        data: 音频数据
        sr: 采样率
        n_fft: FFT 大小
        hop_length: 帧移
        roll_percent: 滚降百分比

    Returns:
        频谱滚降点序列
    """
    if hop_length is None:
        hop_length = n_fft // 4

    S = np.abs(stft(data, n_fft, hop_length))
    freqs = np.fft.rfftfreq(n_fft, 1 / sr)

    # 累积能量
    total_energy = np.sum(S, axis=0)
    cumsum = np.cumsum(S, axis=0)

    # 找到滚降点
    threshold = roll_percent * total_energy
    rolloff = np.zeros(S.shape[1])

    for i in range(S.shape[1]):
        idx = np.searchsorted(cumsum[:, i], threshold[i])
        rolloff[i] = freqs[min(idx, len(freqs) - 1)]

    return rolloff


def zero_crossing_rate(data: np.ndarray, frame_length: int = 2048,
                       hop_length: Optional[int] = None) -> np.ndarray:
    """
    计算过零率

    Args:
        data: 音频数据
        frame_length: 帧长度
        hop_length: 帧移

    Returns:
        过零率序列
    """
    if hop_length is None:
        hop_length = frame_length // 4

    n_frames = (len(data) - frame_length) // hop_length + 1
    zcr = np.zeros(n_frames)

    for i in range(n_frames):
        start = i * hop_length
        frame = data[start:start + frame_length]
        zcr[i] = np.sum(np.abs(np.diff(np.sign(frame)))) / (2 * frame_length)

    return zcr


def rms(data: np.ndarray, frame_length: int = 2048,
        hop_length: Optional[int] = None) -> np.ndarray:
    """
    计算 RMS 能量

    Args:
        data: 音频数据
        frame_length: 帧长度
        hop_length: 帧移

    Returns:
        RMS 能量序列
    """
    if hop_length is None:
        hop_length = frame_length // 4

    n_frames = (len(data) - frame_length) // hop_length + 1
    rms_values = np.zeros(n_frames)

    for i in range(n_frames):
        start = i * hop_length
        frame = data[start:start + frame_length]
        rms_values[i] = np.sqrt(np.mean(frame ** 2))

    return rms_values
