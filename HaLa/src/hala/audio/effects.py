"""
HaLa 音频处理 - 音频效果

提供各种音频效果处理功能。
"""

from typing import Union, Optional, Tuple
import numpy as np


def gain(data: np.ndarray, db: float) -> np.ndarray:
    """
    调整音频增益

    Args:
        data: 音频数据
        db: 增益 (dB)

    Returns:
        调整后的音频
    """
    return data * (10 ** (db / 20))


def fade_in(data: np.ndarray, duration: int, curve: str = 'linear') -> np.ndarray:
    """
    淡入效果

    Args:
        data: 音频数据
        duration: 淡入样本数
        curve: 曲线类型 ('linear', 'exponential', 'logarithmic')

    Returns:
        处理后的音频
    """
    result = data.copy()
    duration = min(duration, len(data))

    if curve == 'linear':
        envelope = np.linspace(0, 1, duration)
    elif curve == 'exponential':
        envelope = np.linspace(0, 1, duration) ** 2
    elif curve == 'logarithmic':
        envelope = np.sqrt(np.linspace(0, 1, duration))
    else:
        envelope = np.linspace(0, 1, duration)

    if data.ndim == 1:
        result[:duration] *= envelope
    else:
        result[:duration] *= envelope[:, np.newaxis]

    return result


def fade_out(data: np.ndarray, duration: int, curve: str = 'linear') -> np.ndarray:
    """
    淡出效果

    Args:
        data: 音频数据
        duration: 淡出样本数
        curve: 曲线类型

    Returns:
        处理后的音频
    """
    result = data.copy()
    duration = min(duration, len(data))

    if curve == 'linear':
        envelope = np.linspace(1, 0, duration)
    elif curve == 'exponential':
        envelope = np.linspace(1, 0, duration) ** 2
    elif curve == 'logarithmic':
        envelope = np.sqrt(np.linspace(1, 0, duration))
    else:
        envelope = np.linspace(1, 0, duration)

    if data.ndim == 1:
        result[-duration:] *= envelope
    else:
        result[-duration:] *= envelope[:, np.newaxis]

    return result


def delay(data: np.ndarray, sr: int, delay_time: float,
          feedback: float = 0.0, mix: float = 0.5) -> np.ndarray:
    """
    延迟效果

    Args:
        data: 音频数据
        sr: 采样率
        delay_time: 延迟时间（秒）
        feedback: 反馈量 (0-1)
        mix: 干湿比 (0=全干, 1=全湿)

    Returns:
        处理后的音频
    """
    delay_samples = int(delay_time * sr)
    output = np.zeros(len(data) + delay_samples)
    output[:len(data)] = data

    # 应用延迟和反馈
    for i in range(delay_samples, len(output)):
        output[i] += output[i - delay_samples] * feedback

    # 混合
    result = np.zeros_like(output)
    result[:len(data)] = data * (1 - mix)
    result += output * mix

    return result[:len(data)]


def reverb(data: np.ndarray, sr: int, room_size: float = 0.5,
           damping: float = 0.5, wet: float = 0.3) -> np.ndarray:
    """
    混响效果（简化版 Schroeder 混响）

    Args:
        data: 音频数据
        sr: 采样率
        room_size: 房间大小 (0-1)
        damping: 阻尼 (0-1)
        wet: 湿信号比例

    Returns:
        处理后的音频
    """
    # 梳状滤波器延迟时间（毫秒）
    comb_delays = np.array([29.7, 37.1, 41.1, 43.7]) * room_size
    comb_delays = (comb_delays * sr / 1000).astype(int)

    # 全通滤波器延迟时间
    allpass_delays = np.array([5.0, 1.7]) * room_size
    allpass_delays = (allpass_delays * sr / 1000).astype(int)

    # 梳状滤波器
    comb_outputs = []
    for delay in comb_delays:
        if delay < 1:
            delay = 1
        output = np.zeros(len(data) + delay)
        output[:len(data)] = data

        g = 0.84 * (1 - damping * 0.4)
        for i in range(delay, len(output)):
            output[i] += output[i - delay] * g

        comb_outputs.append(output[:len(data)])

    # 混合梳状滤波器输出
    reverb_signal = np.mean(comb_outputs, axis=0)

    # 全通滤波器
    for delay in allpass_delays:
        if delay < 1:
            delay = 1
        g = 0.7
        output = np.zeros(len(reverb_signal))
        buffer = np.zeros(delay)

        for i in range(len(reverb_signal)):
            buf_out = buffer[i % delay]
            output[i] = -g * reverb_signal[i] + buf_out
            buffer[i % delay] = reverb_signal[i] + g * buf_out

        reverb_signal = output

    # 混合干湿信号
    return data * (1 - wet) + reverb_signal * wet


def chorus(data: np.ndarray, sr: int, rate: float = 1.5,
           depth: float = 0.02, mix: float = 0.5) -> np.ndarray:
    """
    合唱效果

    Args:
        data: 音频数据
        sr: 采样率
        rate: LFO 频率 (Hz)
        depth: 调制深度（秒）
        mix: 干湿比

    Returns:
        处理后的音频
    """
    n_samples = len(data)
    t = np.arange(n_samples) / sr

    # LFO
    lfo = np.sin(2 * np.pi * rate * t) * depth * sr

    # 基础延迟
    base_delay = int(0.02 * sr)

    # 应用可变延迟
    output = np.zeros(n_samples)
    for i in range(n_samples):
        delay = int(base_delay + lfo[i])
        if i - delay >= 0:
            output[i] = data[i - delay]

    return data * (1 - mix) + output * mix


def flanger(data: np.ndarray, sr: int, rate: float = 0.5,
            depth: float = 0.002, feedback: float = 0.5,
            mix: float = 0.5) -> np.ndarray:
    """
    镶边效果

    Args:
        data: 音频数据
        sr: 采样率
        rate: LFO 频率 (Hz)
        depth: 调制深度（秒）
        feedback: 反馈量
        mix: 干湿比

    Returns:
        处理后的音频
    """
    n_samples = len(data)
    t = np.arange(n_samples) / sr

    # LFO
    lfo = (np.sin(2 * np.pi * rate * t) + 1) / 2 * depth * sr

    # 应用可变延迟
    output = np.zeros(n_samples)
    for i in range(n_samples):
        delay = int(lfo[i]) + 1
        if i - delay >= 0:
            output[i] = data[i - delay] + output[i - delay] * feedback

    return data * (1 - mix) + output * mix


def phaser(data: np.ndarray, sr: int, rate: float = 0.5,
           depth: float = 0.7, stages: int = 4,
           mix: float = 0.5) -> np.ndarray:
    """
    相位效果

    Args:
        data: 音频数据
        sr: 采样率
        rate: LFO 频率 (Hz)
        depth: 调制深度
        stages: 全通滤波器级数
        mix: 干湿比

    Returns:
        处理后的音频
    """
    n_samples = len(data)
    t = np.arange(n_samples) / sr

    # LFO 控制截止频率
    min_freq = 200
    max_freq = 2000
    lfo = (np.sin(2 * np.pi * rate * t) + 1) / 2
    freqs = min_freq + lfo * (max_freq - min_freq)

    output = data.copy()

    # 多级全通滤波器
    for _ in range(stages):
        filtered = np.zeros(n_samples)
        prev_in = 0
        prev_out = 0

        for i in range(n_samples):
            # 计算全通滤波器系数
            w = 2 * np.pi * freqs[i] / sr
            a = (1 - np.tan(w / 2)) / (1 + np.tan(w / 2))

            # 全通滤波
            filtered[i] = a * output[i] + prev_in - a * prev_out
            prev_in = output[i]
            prev_out = filtered[i]

        output = filtered

    return data * (1 - mix) + output * mix * depth


def distortion(data: np.ndarray, drive: float = 0.5,
               tone: float = 0.5, level: float = 0.5) -> np.ndarray:
    """
    失真效果

    Args:
        data: 音频数据
        drive: 驱动量 (0-1)
        tone: 音色 (0-1)
        level: 输出电平 (0-1)

    Returns:
        处理后的音频
    """
    # 增益
    gained = data * (1 + drive * 10)

    # 软削波
    output = np.tanh(gained)

    # 简单音色控制（低通滤波）
    if tone < 0.5:
        # 更多低频
        alpha = tone * 2
        filtered = np.zeros_like(output)
        filtered[0] = output[0]
        for i in range(1, len(output)):
            filtered[i] = alpha * output[i] + (1 - alpha) * filtered[i - 1]
        output = filtered

    return output * level


def compressor(data: np.ndarray, threshold_db: float = -20.0,
               ratio: float = 4.0, attack_ms: float = 10.0,
               release_ms: float = 100.0, sr: int = 44100) -> np.ndarray:
    """
    动态压缩器

    Args:
        data: 音频数据
        threshold_db: 阈值 (dB)
        ratio: 压缩比
        attack_ms: 启动时间 (ms)
        release_ms: 释放时间 (ms)
        sr: 采样率

    Returns:
        压缩后的音频
    """
    threshold = 10 ** (threshold_db / 20)
    attack_coef = np.exp(-1 / (attack_ms * sr / 1000))
    release_coef = np.exp(-1 / (release_ms * sr / 1000))

    envelope = 0
    output = np.zeros_like(data)

    for i in range(len(data)):
        input_abs = np.abs(data[i])

        # 包络跟随
        if input_abs > envelope:
            envelope = attack_coef * envelope + (1 - attack_coef) * input_abs
        else:
            envelope = release_coef * envelope + (1 - release_coef) * input_abs

        # 计算增益
        if envelope > threshold:
            gain_db = threshold_db + (20 * np.log10(envelope + 1e-10) - threshold_db) / ratio
            gain = 10 ** (gain_db / 20) / (envelope + 1e-10)
        else:
            gain = 1.0

        output[i] = data[i] * gain

    return output


def limiter(data: np.ndarray, threshold_db: float = -1.0,
            release_ms: float = 50.0, sr: int = 44100) -> np.ndarray:
    """
    限制器

    Args:
        data: 音频数据
        threshold_db: 阈值 (dB)
        release_ms: 释放时间 (ms)
        sr: 采样率

    Returns:
        限制后的音频
    """
    return compressor(data, threshold_db, ratio=100.0,
                      attack_ms=0.1, release_ms=release_ms, sr=sr)


def noise_gate(data: np.ndarray, threshold_db: float = -40.0,
               attack_ms: float = 1.0, release_ms: float = 50.0,
               sr: int = 44100) -> np.ndarray:
    """
    噪声门

    Args:
        data: 音频数据
        threshold_db: 阈值 (dB)
        attack_ms: 启动时间 (ms)
        release_ms: 释放时间 (ms)
        sr: 采样率

    Returns:
        处理后的音频
    """
    threshold = 10 ** (threshold_db / 20)
    attack_coef = np.exp(-1 / (attack_ms * sr / 1000))
    release_coef = np.exp(-1 / (release_ms * sr / 1000))

    envelope = 0
    gate = 0
    output = np.zeros_like(data)

    for i in range(len(data)):
        input_abs = np.abs(data[i])

        # 包络跟随
        if input_abs > envelope:
            envelope = attack_coef * envelope + (1 - attack_coef) * input_abs
        else:
            envelope = release_coef * envelope + (1 - release_coef) * input_abs

        # 门控
        if envelope > threshold:
            gate = min(gate + (1 - attack_coef), 1.0)
        else:
            gate = max(gate * release_coef, 0.0)

        output[i] = data[i] * gate

    return output


def pitch_shift(data: np.ndarray, sr: int, semitones: float) -> np.ndarray:
    """
    音高变换（简化版）

    Args:
        data: 音频数据
        sr: 采样率
        semitones: 半音数

    Returns:
        变调后的音频
    """
    # 计算变换比例
    ratio = 2 ** (semitones / 12)

    # 重采样
    new_length = int(len(data) / ratio)
    indices = np.linspace(0, len(data) - 1, new_length)
    resampled = np.interp(indices, np.arange(len(data)), data)

    # 时间拉伸回原长度（简化版）
    output_indices = np.linspace(0, len(resampled) - 1, len(data))
    output = np.interp(output_indices, np.arange(len(resampled)), resampled)

    return output


def time_stretch(data: np.ndarray, rate: float) -> np.ndarray:
    """
    时间拉伸（简化版）

    Args:
        data: 音频数据
        rate: 拉伸比例 (>1 加速, <1 减速)

    Returns:
        拉伸后的音频
    """
    new_length = int(len(data) / rate)
    indices = np.linspace(0, len(data) - 1, new_length)
    return np.interp(indices, np.arange(len(data)), data)
