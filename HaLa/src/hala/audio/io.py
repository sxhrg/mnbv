"""
HaLa 音频处理 - 音频 I/O

提供音频文件读写功能。
"""

from typing import Union, Optional, Tuple
import numpy as np
from pathlib import Path


def audioread(filename: str) -> Tuple[np.ndarray, int]:
    """
    读取音频文件

    Args:
        filename: 音频文件路径

    Returns:
        (音频数据, 采样率)
        音频数据形状: (samples,) 单声道 或 (samples, channels) 多声道

    Examples:
        >>> audio, sr = audioread('sound.wav')
        >>> print(f"采样率: {sr}, 时长: {len(audio)/sr:.2f}s")
    """
    try:
        import soundfile as sf
        data, sr = sf.read(filename)
        return data, sr
    except ImportError:
        pass

    # Native WAV reader
    import struct
    with open(filename, 'rb') as f:
        riff = f.read(4)
        if riff != b'RIFF':
            raise IOError("不是有效的 WAV 文件")
        f.read(4)  # file size
        wave = f.read(4)
        if wave != b'WAVE':
            raise IOError("不是有效的 WAV 文件")

        fmt_found = False
        while True:
            chunk_id = f.read(4)
            if len(chunk_id) < 4:
                break
            chunk_size = struct.unpack('<I', f.read(4))[0]
            if chunk_id == b'fmt ':
                fmt_data = f.read(chunk_size)
                audio_fmt = struct.unpack('<H', fmt_data[0:2])[0]
                channels = struct.unpack('<H', fmt_data[2:4])[0]
                sr = struct.unpack('<I', fmt_data[4:8])[0]
                bits_per_sample = struct.unpack('<H', fmt_data[14:16])[0]
                fmt_found = True
            elif chunk_id == b'data':
                if not fmt_found:
                    raise IOError("WAV 文件格式错误")
                raw = f.read(chunk_size)
                break
            else:
                f.read(chunk_size)

    bytes_per_sample = bits_per_sample // 8
    if bits_per_sample == 16:
        data = np.frombuffer(raw, dtype=np.int16).astype(np.float32) / 32768.0
    elif bits_per_sample == 32:
        data = np.frombuffer(raw, dtype=np.int32).astype(np.float32) / 2147483648.0
    elif bits_per_sample == 8:
        data = (np.frombuffer(raw, dtype=np.uint8).astype(np.float32) - 128) / 128.0
    else:
        raise IOError(f"不支持的位深: {bits_per_sample}")

    if channels > 1:
        data = data.reshape(-1, channels)
    return data, sr


def audiowrite(filename: str, data: np.ndarray, sr: int,
               subtype: Optional[str] = None) -> None:
    """
    写入音频文件

    Args:
        filename: 输出文件路径
        data: 音频数据 [-1, 1]
        sr: 采样率
        subtype: 子类型 (如 'PCM_16', 'PCM_24', 'FLOAT')

    Examples:
        >>> audiowrite('output.wav', audio, 44100)
    """
    try:
        import soundfile as sf
        sf.write(filename, data, sr, subtype=subtype)
        return
    except ImportError:
        pass

    # Native WAV writer (16-bit PCM)
    import struct
    data_int = np.clip(data * 32767, -32768, 32767).astype(np.int16)
    if data_int.ndim == 1:
        channels = 1
    else:
        channels = data_int.shape[1]
    bits_per_sample = 16
    byte_rate = sr * channels * bits_per_sample // 8
    block_align = channels * bits_per_sample // 8
    raw = data_int.tobytes()
    with open(filename, 'wb') as f:
        f.write(b'RIFF')
        f.write(struct.pack('<I', 36 + len(raw)))
        f.write(b'WAVE')
        f.write(b'fmt ')
        f.write(struct.pack('<I', 16))
        f.write(struct.pack('<HHIIHH', 1, channels, sr, byte_rate, block_align, bits_per_sample))
        f.write(b'data')
        f.write(struct.pack('<I', len(raw)))
        f.write(raw)


def audioinfo(filename: str) -> dict:
    """
    获取音频文件信息

    Args:
        filename: 音频文件路径

    Returns:
        包含文件信息的字典
    """
    try:
        import soundfile as sf
        info = sf.info(filename)
        return {
            'filename': filename,
            'samplerate': info.samplerate,
            'channels': info.channels,
            'frames': info.frames,
            'duration': info.duration,
            'format': info.format,
            'subtype': info.subtype,
        }
    except ImportError:
        # 使用原生 WAV 读取基本信息
        import struct
        with open(filename, 'rb') as f:
            riff = f.read(4)
            if riff != b'RIFF':
                raise IOError("不是有效的 WAV 文件")
            f.read(4)
            f.read(4)  # WAVE
            while True:
                chunk_id = f.read(4)
                if len(chunk_id) < 4:
                    break
                chunk_size = struct.unpack('<I', f.read(4))[0]
                if chunk_id == b'fmt ':
                    fmt_data = f.read(chunk_size)
                    channels = struct.unpack('<H', fmt_data[2:4])[0]
                    sr = struct.unpack('<I', fmt_data[4:8])[0]
                    bits = struct.unpack('<H', fmt_data[14:16])[0]
                elif chunk_id == b'data':
                    frames = chunk_size // (channels * bits // 8)
                    break
                else:
                    f.read(chunk_size)
        return {
            'filename': filename,
            'samplerate': sr,
            'channels': channels,
            'frames': frames,
            'duration': frames / sr,
            'format': 'WAV',
            'subtype': f'int{bits}',
        }


def resample(data: np.ndarray, orig_sr: int, target_sr: int) -> np.ndarray:
    """
    重采样音频

    Args:
        data: 音频数据
        orig_sr: 原始采样率
        target_sr: 目标采样率

    Returns:
        重采样后的音频
    """
    if orig_sr == target_sr:
        return data

    # 使用线性插值重采样
    duration = len(data) / orig_sr
    new_length = int(duration * target_sr)
    if data.ndim == 1:
        indices = np.linspace(0, len(data) - 1, new_length)
        return np.interp(indices, np.arange(len(data)), data)
    else:
        # 多声道
        result = np.empty((new_length, data.shape[1]))
        indices = np.linspace(0, len(data) - 1, new_length)
        for ch in range(data.shape[1]):
            result[:, ch] = np.interp(indices, np.arange(len(data)), data[:, ch])
        return result


def mono_to_stereo(data: np.ndarray) -> np.ndarray:
    """将单声道转换为立体声"""
    if data.ndim == 2:
        return data
    return np.column_stack([data, data])


def stereo_to_mono(data: np.ndarray, method: str = 'mean') -> np.ndarray:
    """
    将立体声转换为单声道

    Args:
        data: 立体声音频
        method: 'mean' (平均), 'left', 'right'
    """
    if data.ndim == 1:
        return data

    if method == 'mean':
        return np.mean(data, axis=1)
    elif method == 'left':
        return data[:, 0]
    elif method == 'right':
        return data[:, 1]
    else:
        return np.mean(data, axis=1)


def normalize_audio(data: np.ndarray, target_db: float = -3.0) -> np.ndarray:
    """
    归一化音频电平

    Args:
        data: 音频数据
        target_db: 目标峰值电平 (dB)

    Returns:
        归一化后的音频
    """
    peak = np.max(np.abs(data))
    if peak == 0:
        return data

    target_linear = 10 ** (target_db / 20)
    return data * (target_linear / peak)


def trim_silence(data: np.ndarray, threshold_db: float = -40.0,
                 frame_length: int = 2048, hop_length: int = 512) -> np.ndarray:
    """
    去除音频首尾静音

    Args:
        data: 音频数据
        threshold_db: 静音阈值 (dB)
        frame_length: 帧长度
        hop_length: 帧移

    Returns:
        去除静音后的音频
    """
    threshold = 10 ** (threshold_db / 20)

    # 计算每帧的能量
    n_frames = (len(data) - frame_length) // hop_length + 1
    energy = np.zeros(n_frames)

    for i in range(n_frames):
        start = i * hop_length
        frame = data[start:start + frame_length]
        energy[i] = np.sqrt(np.mean(frame ** 2))

    # 找到非静音区域
    non_silent = energy > threshold
    if not np.any(non_silent):
        return data

    start_frame = np.argmax(non_silent)
    end_frame = len(non_silent) - np.argmax(non_silent[::-1])

    start_sample = start_frame * hop_length
    end_sample = min(end_frame * hop_length + frame_length, len(data))

    return data[start_sample:end_sample]


def split_audio(data: np.ndarray, sr: int, segment_length: float,
                overlap: float = 0.0) -> list:
    """
    将音频分割成多个片段

    Args:
        data: 音频数据
        sr: 采样率
        segment_length: 片段长度（秒）
        overlap: 重叠比例 (0-1)

    Returns:
        音频片段列表
    """
    segment_samples = int(segment_length * sr)
    hop_samples = int(segment_samples * (1 - overlap))

    segments = []
    start = 0
    while start + segment_samples <= len(data):
        segments.append(data[start:start + segment_samples])
        start += hop_samples

    return segments


def concatenate_audio(segments: list, crossfade_samples: int = 0) -> np.ndarray:
    """
    拼接音频片段

    Args:
        segments: 音频片段列表
        crossfade_samples: 交叉淡入淡出样本数

    Returns:
        拼接后的音频
    """
    if not segments:
        return np.array([])

    if crossfade_samples == 0:
        return np.concatenate(segments)

    # 带交叉淡入淡出的拼接
    result = segments[0].copy()

    for seg in segments[1:]:
        # 创建淡入淡出曲线
        fade_out = np.linspace(1, 0, crossfade_samples)
        fade_in = np.linspace(0, 1, crossfade_samples)

        # 应用交叉淡入淡出
        result[-crossfade_samples:] *= fade_out
        seg_copy = seg.copy()
        seg_copy[:crossfade_samples] *= fade_in

        # 叠加重叠部分
        result[-crossfade_samples:] += seg_copy[:crossfade_samples]

        # 添加剩余部分
        result = np.concatenate([result, seg_copy[crossfade_samples:]])

    return result
