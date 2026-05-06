"""
HaLa 信号处理 - 流式信号处理模块

提供面向实时/流式场景的信号处理组件：
- StreamFilter: 流式 FIR/IIR 滤波器
- StreamFFT: 重叠 FFT（STFT 流式版）
- OverlapAdd / OverlapSave: 快速卷积
- StreamResampler: 流式重采样
- StreamDetector: 实时信号检测（能量/过零/峰值）
- RingBuffer: 环形缓冲区

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable


# ============================================================
#  环形缓冲区
# ============================================================

class RingBuffer:
    """
    高效环形缓冲区

    Args:
        capacity: 缓冲区容量
        dtype: 数据类型

    Examples:
        >>> buf = RingBuffer(1024)
        >>> buf.write(np.random.randn(256))
        >>> data = buf.read(128)
    """

    def __init__(self, capacity: int, dtype=float):
        self.capacity = capacity
        self.buffer = np.zeros(capacity, dtype=dtype)
        self.write_pos = 0
        self.read_pos = 0
        self.count = 0

    def write(self, data: np.ndarray):
        """写入数据"""
        data = np.asarray(data)
        n = len(data)
        if n > self.capacity:
            data = data[-self.capacity:]
            n = self.capacity

        end = self.write_pos + n
        if end <= self.capacity:
            self.buffer[self.write_pos:end] = data
        else:
            first = self.capacity - self.write_pos
            self.buffer[self.write_pos:] = data[:first]
            self.buffer[:n - first] = data[first:]

        self.write_pos = (self.write_pos + n) % self.capacity
        self.count = min(self.count + n, self.capacity)

    def read(self, n: int = None) -> np.ndarray:
        """读取数据（不移动读指针）"""
        if n is None:
            n = self.count
        n = min(n, self.count)
        if n == 0:
            return np.array([], dtype=self.buffer.dtype)

        start = (self.write_pos - self.count) % self.capacity
        end = start + n
        if end <= self.capacity:
            return self.buffer[start:end].copy()
        else:
            first = self.capacity - start
            return np.concatenate([
                self.buffer[start:],
                self.buffer[:n - first]
            ])

    def consume(self, n: int) -> np.ndarray:
        """读取并消费数据"""
        data = self.read(n)
        self.count -= len(data)
        return data

    @property
    def available(self) -> int:
        return self.count

    @property
    def free_space(self) -> int:
        return self.capacity - self.count

    def clear(self):
        self.write_pos = 0
        self.read_pos = 0
        self.count = 0


# ============================================================
#  流式 FIR/IIR 滤波器
# ============================================================

class StreamFilter:
    """
    流式滤波器（支持 FIR 和 IIR）

    逐块处理数据，自动维护滤波器状态。

    Args:
        b: 前馈系数（分子）
        a: 反馈系数（分母），FIR 时为 [1]
        block_size: 默认处理块大小

    Examples:
        >>> # FIR 低通
        >>> b = design_fir_lowpass(0.2, 31)
        >>> filt = StreamFilter(b)
        >>> for block in data_stream:
        ...     filtered = filt.process(block)

        >>> # IIR 二阶
        >>> filt = StreamFilter([0.1, 0.2, 0.1], [1, -0.5, 0.1])
    """

    def __init__(self, b, a=None, block_size=256):
        self.b = np.asarray(b, dtype=float)
        self.a = np.asarray(a if a is not None else [1.0], dtype=float)
        self.block_size = block_size

        # 归一化
        if self.a[0] != 1.0 and self.a[0] != 0:
            self.b = self.b / self.a[0]
            self.a = self.a / self.a[0]

        # 状态（直接 II 型转置）
        self.state = np.zeros(max(len(self.b), len(self.a)) - 1)

    def process(self, x: np.ndarray) -> np.ndarray:
        """
        处理一块数据

        Args:
            x: 输入数据块

        Returns:
            滤波后的数据
        """
        x = np.asarray(x, dtype=float)
        y = np.zeros(len(x))
        nb = len(self.b)
        na = len(self.a)
        ns = len(self.state)

        for i in range(len(x)):
            # 输出
            y[i] = self.b[0] * x[i] + self.state[0] if ns > 0 else self.b[0] * x[i]

            # 更新状态
            for j in range(ns - 1):
                self.state[j] = (
                    (self.b[j + 1] if j + 1 < nb else 0) * x[i] -
                    (self.a[j + 1] if j + 1 < na else 0) * y[i] +
                    self.state[j + 1]
                )
            if ns > 0:
                self.state[ns - 1] = (
                    (self.b[ns] if ns < nb else 0) * x[i] -
                    (self.a[ns] if ns < na else 0) * y[i]
                )

        return y

    def reset(self):
        """重置滤波器状态"""
        self.state = np.zeros(max(len(self.b), len(self.a)) - 1)

    @property
    def is_fir(self) -> bool:
        return len(self.a) == 1

    @property
    def order(self) -> int:
        if self.is_fir:
            return len(self.b) - 1
        return max(len(self.b), len(self.a)) - 1


# ============================================================
#  流式 FFT (STFT)
# ============================================================

class StreamFFT:
    """
    流式短时傅里叶变换 (STFT)

    支持重叠分析，逐块输出频谱。

    Args:
        n_fft: FFT 大小
        hop_size: 帧移（步进大小）
        window: 窗函数名称或数组

    Examples:
        >>> stft = StreamFFT(1024, hop_size=256)
        >>> for block in audio_stream:
        ...     spectra = stft.process(block)
        ...     for spectrum in spectra:
        ...         # 处理每帧频谱
    """

    def __init__(self, n_fft: int = 1024, hop_size: int = None,
                 window: Union[str, np.ndarray] = 'hann'):
        self.n_fft = n_fft
        self.hop_size = hop_size or n_fft // 4

        if isinstance(window, str):
            self.window = _get_window(window, n_fft)
        else:
            self.window = np.asarray(window)

        self.buffer = RingBuffer(n_fft * 4)
        self._pending = np.array([])

    def process(self, x: np.ndarray) -> List[np.ndarray]:
        """
        处理一块数据，返回可用的频谱帧

        Args:
            x: 输入数据块

        Returns:
            频谱帧列表，每帧为 n_fft//2+1 的复数数组
        """
        x = np.asarray(x, dtype=float)
        self._pending = np.concatenate([self._pending, x])

        spectra = []
        while len(self._pending) >= self.n_fft:
            frame = self._pending[:self.n_fft] * self.window
            spectrum = np.fft.rfft(frame)
            spectra.append(spectrum)
            self._pending = self._pending[self.hop_size:]

        return spectra

    def reset(self):
        self._pending = np.array([])


# ============================================================
#  重叠相加法 (Overlap-Add)
# ============================================================

class OverlapAdd:
    """
    重叠相加法快速卷积

    用于将长信号与短滤波器高效卷积。

    Args:
        h: 滤波器脉冲响应
        block_size: 输入块大小

    Examples:
        >>> ola = OverlapAdd(fir_coeffs, block_size=256)
        >>> for block in signal_stream:
        ...     output = ola.process(block)
    """

    def __init__(self, h: np.ndarray, block_size: int = 256):
        self.h = np.asarray(h, dtype=float)
        self.block_size = block_size
        self.M = len(h)
        self.N = block_size + self.M - 1
        # 下一个 2 的幂
        self.fft_size = int(2 ** np.ceil(np.log2(self.N)))
        self.H = np.fft.rfft(self.h, self.fft_size)
        self.overlap = np.zeros(self.M - 1)

    def process(self, x: np.ndarray) -> np.ndarray:
        """处理一块数据"""
        x = np.asarray(x, dtype=float)
        X = np.fft.rfft(x, self.fft_size)
        y_full = np.real(np.fft.irfft(X * self.H, self.fft_size))

        # 加上前一块的重叠部分
        y_full[:self.M - 1] += self.overlap

        # 保存重叠
        output = y_full[:len(x)]
        self.overlap = y_full[len(x):len(x) + self.M - 1]

        return output

    def reset(self):
        self.overlap = np.zeros(self.M - 1)


# ============================================================
#  重叠保留法 (Overlap-Save)
# ============================================================

class OverlapSave:
    """
    重叠保留法快速卷积

    Args:
        h: 滤波器脉冲响应
        block_size: 输出块大小

    Examples:
        >>> ols = OverlapSave(fir_coeffs, block_size=256)
        >>> for block in signal_stream:
        ...     output = ols.process(block)
    """

    def __init__(self, h: np.ndarray, block_size: int = 256):
        self.h = np.asarray(h, dtype=float)
        self.block_size = block_size
        self.M = len(h)
        self.N = block_size + self.M - 1
        self.fft_size = int(2 ** np.ceil(np.log2(self.N)))
        self.H = np.fft.rfft(self.h, self.fft_size)
        self.prev_tail = np.zeros(self.M - 1)

    def process(self, x: np.ndarray) -> np.ndarray:
        """处理一块数据"""
        x = np.asarray(x, dtype=float)
        # 拼接前一块尾部
        x_ext = np.concatenate([self.prev_tail, x])

        X = np.fft.rfft(x_ext, self.fft_size)
        y_full = np.real(np.fft.irfft(X * self.H, self.fft_size))

        # 丢弃前 M-1 个样本
        output = y_full[self.M - 1:self.M - 1 + len(x)]

        # 保存尾部
        self.prev_tail = x[-(self.M - 1):] if len(x) >= self.M - 1 else np.concatenate([
            self.prev_tail[len(x):], x
        ])

        return output

    def reset(self):
        self.prev_tail = np.zeros(self.M - 1)


# ============================================================
#  流式重采样器
# ============================================================

class StreamResampler:
    """
    流式多相滤波重采样器

    Args:
        up: 上采样因子
        down: 下采样因子
        n_taps: 抗混叠滤波器阶数

    Examples:
        >>> resampler = StreamResampler(up=3, down=2)  # 48kHz -> 32kHz
        >>> for block in audio_stream:
        ...     resampled = resampler.process(block)
    """

    def __init__(self, up: int = 1, down: int = 1, n_taps: int = 64):
        self.up = up
        self.down = down

        # 设计抗混叠低通滤波器
        cutoff = min(1.0 / up, 1.0 / down)
        self.h = _design_sinc_filter(cutoff, n_taps) * up
        self.state = np.zeros(n_taps)

    def process(self, x: np.ndarray) -> np.ndarray:
        """处理一块数据"""
        x = np.asarray(x, dtype=float)

        # 上采样（插零）
        x_up = np.zeros(len(x) * self.up)
        x_up[::self.up] = x

        # 滤波
        x_ext = np.concatenate([self.state, x_up])
        y = np.convolve(x_ext, self.h, mode='full')
        y = y[len(self.state):len(self.state) + len(x_up)]

        # 更新状态
        if len(x_up) >= len(self.state):
            self.state = x_up[-len(self.state):]
        else:
            self.state = np.concatenate([
                self.state[len(x_up):], x_up
            ])

        # 下采样
        return y[::self.down]

    def reset(self):
        self.state = np.zeros(len(self.state))


# ============================================================
#  流式信号检测器
# ============================================================

class StreamDetector:
    """
    实时信号检测器

    支持能量检测、过零率检测、峰值检测。

    Args:
        method: 检测方法 ('energy', 'zcr', 'peak')
        threshold: 检测阈值
        frame_size: 帧大小
        hold_time: 检测保持时间（帧数）

    Examples:
        >>> det = StreamDetector('energy', threshold=0.1, frame_size=256)
        >>> for block in signal_stream:
        ...     detected, metric = det.process(block)
    """

    def __init__(self, method='energy', threshold=0.1,
                 frame_size=256, hold_time=5):
        self.method = method
        self.threshold = threshold
        self.frame_size = frame_size
        self.hold_time = hold_time
        self._hold_counter = 0
        self._detected = False
        self._buffer = np.array([])

    def process(self, x: np.ndarray) -> Tuple[bool, float]:
        """
        处理一块数据

        Args:
            x: 输入数据

        Returns:
            (detected, metric): 是否检测到信号，检测度量值
        """
        x = np.asarray(x, dtype=float)
        self._buffer = np.concatenate([self._buffer, x])

        results = []
        while len(self._buffer) >= self.frame_size:
            frame = self._buffer[:self.frame_size]
            self._buffer = self._buffer[self.frame_size:]

            if self.method == 'energy':
                metric = np.mean(frame ** 2)
            elif self.method == 'zcr':
                metric = np.mean(np.abs(np.diff(np.sign(frame)))) / 2
            elif self.method == 'peak':
                metric = np.max(np.abs(frame))
            else:
                metric = np.mean(frame ** 2)

            if metric > self.threshold:
                self._detected = True
                self._hold_counter = self.hold_time
            elif self._hold_counter > 0:
                self._hold_counter -= 1
            else:
                self._detected = False

            results.append((self._detected, metric))

        if results:
            return results[-1]
        return self._detected, 0.0

    def reset(self):
        self._hold_counter = 0
        self._detected = False
        self._buffer = np.array([])


# ============================================================
#  流式统计量
# ============================================================

class StreamStats:
    """
    流式统计量计算（滑动窗口）

    Args:
        window_size: 滑动窗口大小

    Examples:
        >>> stats = StreamStats(window_size=100)
        >>> for sample in data_stream:
        ...     stats.update(sample)
        ...     print(f"mean={stats.mean:.3f}, std={stats.std:.3f}")
    """

    def __init__(self, window_size: int = 100):
        self.window_size = window_size
        self.buffer = RingBuffer(window_size)
        self._sum = 0.0
        self._sum_sq = 0.0
        self._count = 0

    def update(self, x):
        """更新统计量"""
        x = float(x)
        if self._count >= self.window_size:
            # 移除最旧的值
            old = self.buffer.read(1)[0]
            self._sum -= old
            self._sum_sq -= old ** 2
            self.buffer.consume(1)
            self._count -= 1

        self.buffer.write(np.array([x]))
        self._sum += x
        self._sum_sq += x ** 2
        self._count += 1

    def update_batch(self, x: np.ndarray):
        """批量更新"""
        for val in np.asarray(x):
            self.update(val)

    @property
    def mean(self) -> float:
        return self._sum / self._count if self._count > 0 else 0.0

    @property
    def var(self) -> float:
        if self._count < 2:
            return 0.0
        return max(self._sum_sq / self._count - self.mean ** 2, 0.0)

    @property
    def std(self) -> float:
        return np.sqrt(self.var)

    @property
    def count(self) -> int:
        return self._count

    def reset(self):
        self.buffer.clear()
        self._sum = 0.0
        self._sum_sq = 0.0
        self._count = 0


# ============================================================
#  内部工具
# ============================================================

def _get_window(name: str, N: int) -> np.ndarray:
    """生成窗函数"""
    name = name.lower()
    n = np.arange(N)
    if name in ('hann', 'hanning'):
        return 0.5 * (1 - np.cos(2 * np.pi * n / (N - 1)))
    elif name in ('hamming',):
        return 0.54 - 0.46 * np.cos(2 * np.pi * n / (N - 1))
    elif name in ('blackman',):
        return (0.42 - 0.5 * np.cos(2 * np.pi * n / (N - 1)) +
                0.08 * np.cos(4 * np.pi * n / (N - 1)))
    elif name in ('rect', 'rectangular', 'boxcar'):
        return np.ones(N)
    elif name in ('bartlett', 'triangular'):
        return 1 - np.abs(2 * n / (N - 1) - 1)
    else:
        return 0.5 * (1 - np.cos(2 * np.pi * n / (N - 1)))


def _design_sinc_filter(cutoff: float, n_taps: int) -> np.ndarray:
    """设计 sinc 低通滤波器"""
    n = np.arange(n_taps) - (n_taps - 1) / 2
    h = np.sinc(cutoff * n) * cutoff
    # 汉宁窗
    w = 0.5 * (1 - np.cos(2 * np.pi * np.arange(n_taps) / (n_taps - 1)))
    return h * w


__all__ = [
    'RingBuffer',
    'StreamFilter',
    'StreamFFT',
    'OverlapAdd', 'OverlapSave',
    'StreamResampler',
    'StreamDetector',
    'StreamStats',
]
