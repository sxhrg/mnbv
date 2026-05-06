"""
HaLa 通信系统 - 信道模型模块

提供完整的信道模型：
- AWGN 信道
- 瑞利衰落信道
- 莱斯衰落信道
- 多径信道（通用 + 标准模型）
- 多普勒频移模型
- 路径损耗模型（自由空间 / 对数距离 / Okumura-Hata）
- 信道估计与均衡

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List


# ============================================================
#  AWGN 信道
# ============================================================

def awgn(signal: np.ndarray, snr_db: float,
         signal_power: str = 'measured') -> np.ndarray:
    """
    加性高斯白噪声信道

    Args:
        signal: 输入信号（实数或复数）
        snr_db: 信噪比 (dB)
        signal_power: 'measured' 自动测量功率，或指定功率值

    Returns:
        加噪后的信号

    Examples:
        >>> noisy = awgn(signal, 10)  # 10 dB SNR
    """
    signal = np.asarray(signal)

    if signal_power == 'measured':
        sig_power = np.mean(np.abs(signal) ** 2)
    else:
        sig_power = float(signal_power)

    if sig_power < 1e-30:
        return signal.copy()

    snr_linear = 10 ** (snr_db / 10)
    noise_power = sig_power / snr_linear

    if np.iscomplexobj(signal):
        noise = np.sqrt(noise_power / 2) * (
            np.random.randn(*signal.shape) +
            1j * np.random.randn(*signal.shape)
        )
    else:
        noise = np.sqrt(noise_power) * np.random.randn(*signal.shape)

    return signal + noise


# ============================================================
#  瑞利衰落信道
# ============================================================

def rayleigh_channel(signal: np.ndarray, num_taps: int = 1,
                     doppler_freq: float = 0,
                     sample_rate: float = 1.0,
                     normalize: bool = True) -> Tuple[np.ndarray, np.ndarray]:
    """
    瑞利衰落信道

    Args:
        signal: 输入信号
        num_taps: 多径数量
        doppler_freq: 最大多普勒频率 (Hz)
        sample_rate: 采样率
        normalize: 是否归一化信道增益

    Returns:
        (output_signal, channel_coeffs)

    Examples:
        >>> y, h = rayleigh_channel(x, num_taps=4, doppler_freq=100)
    """
    signal = np.asarray(signal)
    n_samples = len(signal)

    if doppler_freq > 0:
        h = _jakes_model(n_samples, num_taps, doppler_freq, sample_rate)
    else:
        h = (np.random.randn(num_taps) + 1j * np.random.randn(num_taps)) / np.sqrt(2)
        h = np.tile(h, (n_samples, 1))

    if normalize:
        rms = np.sqrt(np.mean(np.abs(h) ** 2))
        if rms > 1e-15:
            h = h / rms

    if num_taps == 1:
        output = signal * h[:, 0]
    else:
        output = _apply_multipath(signal, h)

    return output, h


# ============================================================
#  莱斯衰落信道
# ============================================================

def rician_channel(signal: np.ndarray, K_factor: float,
                   num_taps: int = 1,
                   doppler_freq: float = 0,
                   sample_rate: float = 1.0) -> Tuple[np.ndarray, np.ndarray]:
    """
    莱斯衰落信道

    Args:
        signal: 输入信号
        K_factor: 莱斯因子（线性值，非 dB）
        num_taps: 多径数量
        doppler_freq: 最大多普勒频率
        sample_rate: 采样率

    Returns:
        (output_signal, channel_coeffs)

    Examples:
        >>> y, h = rician_channel(x, K_factor=10)  # 强 LOS
    """
    signal = np.asarray(signal)
    n_samples = len(signal)

    _, h_rayleigh = rayleigh_channel(signal, num_taps, doppler_freq,
                                      sample_rate, normalize=False)

    los_power = K_factor / (K_factor + 1)
    scatter_power = 1 / (K_factor + 1)

    h = np.sqrt(scatter_power) * h_rayleigh
    h[:, 0] = h[:, 0] + np.sqrt(los_power)

    rms = np.sqrt(np.mean(np.abs(h) ** 2))
    if rms > 1e-15:
        h = h / rms

    if num_taps == 1:
        output = signal * h[:, 0]
    else:
        output = _apply_multipath(signal, h)

    return output, h


# ============================================================
#  Jakes 多普勒模型
# ============================================================

def _jakes_model(n_samples: int, num_taps: int,
                 doppler_freq: float, sample_rate: float,
                 n_sinusoids: int = 16) -> np.ndarray:
    """
    Jakes 多普勒衰落模型

    使用 Sum-of-Sinusoids 方法生成时变信道系数。
    """
    h = np.zeros((n_samples, num_taps), dtype=complex)
    t = np.arange(n_samples) / sample_rate

    for tap in range(num_taps):
        for n in range(n_sinusoids):
            alpha = (2 * np.pi * n + np.random.uniform(0, 2 * np.pi)) / n_sinusoids
            beta = np.random.uniform(0, 2 * np.pi)
            fd = doppler_freq * np.cos(alpha)
            h[:, tap] += np.exp(1j * (2 * np.pi * fd * t + beta))
        h[:, tap] /= np.sqrt(n_sinusoids)

    return h


def _apply_multipath(signal: np.ndarray, h: np.ndarray) -> np.ndarray:
    """应用多径信道（时变 FIR）"""
    n_samples = len(signal)
    num_taps = h.shape[1]
    output = np.zeros(n_samples, dtype=complex)

    for tap in range(num_taps):
        delayed = np.roll(signal, tap)
        if tap > 0:
            delayed[:tap] = 0
        output += h[:, tap] * delayed

    return output


# ============================================================
#  多径信道类
# ============================================================

class MultipathChannel:
    """
    通用多径信道模型

    支持自定义延迟功率谱和多普勒频率，
    内置典型城区 / 丘陵地形 / 室内 / 行人 / 车载等标准模型。

    Attributes:
        delays: 各径延迟 (秒)
        gains: 各径平均功率 (线性)
        doppler_freq: 多普勒频率
        sample_rate: 采样率
    """

    def __init__(self, delays: np.ndarray, gains: np.ndarray,
                 doppler_freq: float = 0, sample_rate: float = 1.0):
        self.delays = np.asarray(delays, dtype=float)
        self.gains = np.asarray(gains, dtype=float)
        self.doppler_freq = doppler_freq
        self.sample_rate = sample_rate
        self.num_taps = len(delays)
        # 归一化增益
        total = np.sum(self.gains)
        if total > 1e-15:
            self.gains = self.gains / total

    def __call__(self, signal: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        return self.filter(signal)

    def filter(self, signal: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """应用信道"""
        signal = np.asarray(signal)
        n_samples = len(signal)

        if self.doppler_freq > 0:
            h = _jakes_model(n_samples, self.num_taps,
                             self.doppler_freq, self.sample_rate)
        else:
            h_static = (np.random.randn(self.num_taps) +
                        1j * np.random.randn(self.num_taps)) / np.sqrt(2)
            h = np.tile(h_static, (n_samples, 1))

        h = h * np.sqrt(self.gains)

        output = np.zeros(n_samples, dtype=complex)
        delay_samples = np.round(self.delays * self.sample_rate).astype(int)

        for i, delay in enumerate(delay_samples):
            delayed = np.roll(signal, delay)
            if delay > 0:
                delayed[:delay] = 0
            output += h[:, i] * delayed

        return output, h

    def frequency_response(self, n_fft: int = 1024) -> Tuple[np.ndarray, np.ndarray]:
        """计算信道频率响应"""
        freqs = np.fft.fftfreq(n_fft, 1.0 / self.sample_rate)
        H = np.zeros(n_fft, dtype=complex)
        delay_samples = np.round(self.delays * self.sample_rate).astype(int)
        for i in range(self.num_taps):
            H += np.sqrt(self.gains[i]) * np.exp(
                -1j * 2 * np.pi * freqs * delay_samples[i] / self.sample_rate
            )
        return freqs, H

    # ---------- 标准信道模型 ----------

    @classmethod
    def typical_urban(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """典型城区信道模型 (TU)"""
        delays = np.array([0, 0.2, 0.5, 1.6, 2.3, 5.0]) * 1e-6
        gains_db = np.array([0, -3, -6, -9, -12, -15])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=50, sample_rate=sample_rate)

    @classmethod
    def hilly_terrain(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """丘陵地形信道模型 (HT)"""
        delays = np.array([0, 0.1, 0.3, 0.5, 15.0, 17.2]) * 1e-6
        gains_db = np.array([0, -2, -4, -7, -6, -12])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=100, sample_rate=sample_rate)

    @classmethod
    def indoor_office(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """室内办公信道模型"""
        delays = np.array([0, 50, 110, 170, 290, 310]) * 1e-9
        gains_db = np.array([0, -3, -10, -18, -26, -32])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=5, sample_rate=sample_rate)

    @classmethod
    def pedestrian_a(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """ITU 行人 A 模型"""
        delays = np.array([0, 110, 190, 410]) * 1e-9
        gains_db = np.array([0, -9.7, -19.2, -22.8])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=5, sample_rate=sample_rate)

    @classmethod
    def vehicular_a(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """ITU 车载 A 模型"""
        delays = np.array([0, 310, 710, 1090, 1730, 2510]) * 1e-9
        gains_db = np.array([0, -1, -9, -10, -15, -20])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=185, sample_rate=sample_rate)

    @classmethod
    def epa(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """3GPP Extended Pedestrian A (EPA) 模型"""
        delays = np.array([0, 30, 70, 90, 110, 190, 410]) * 1e-9
        gains_db = np.array([0, -1, -2, -3, -8, -17.2, -20.8])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=5, sample_rate=sample_rate)

    @classmethod
    def eva(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """3GPP Extended Vehicular A (EVA) 模型"""
        delays = np.array([0, 30, 150, 310, 370, 710, 1090, 1730, 2510]) * 1e-9
        gains_db = np.array([0, -1.5, -1.4, -3.6, -0.6, -9.1, -7, -12, -16.9])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=70, sample_rate=sample_rate)

    @classmethod
    def etu(cls, sample_rate: float = 1e6) -> 'MultipathChannel':
        """3GPP Extended Typical Urban (ETU) 模型"""
        delays = np.array([0, 50, 120, 200, 230, 500, 1600, 2300, 5000]) * 1e-9
        gains_db = np.array([-1, -1, -1, 0, 0, 0, -3, -5, -7])
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=300, sample_rate=sample_rate)

    @classmethod
    def tdl_a(cls, delay_spread: float = 30e-9,
              sample_rate: float = 1e6) -> 'MultipathChannel':
        """3GPP TDL-A 信道模型 (NR/5G NLOS)"""
        # 归一化延迟 (ns) 和功率 (dB)
        norm_delays = np.array([
            0, 0.3819, 0.4025, 0.5868, 0.4610, 0.5375,
            0.6708, 0.5750, 0.7618, 1.5375, 1.8978,
            2.2242, 2.1718, 2.4942, 2.5119, 3.0582,
            4.0810, 4.4579, 4.5695, 4.7966, 5.0066,
            5.3043, 9.6586
        ])
        gains_db = np.array([
            -13.4, 0, -2.2, -4, -6, -8.2,
            -9.9, -10.5, -7.5, -15.9, -6.6,
            -16.7, -12.4, -15.2, -10.8, -11.3,
            -12.7, -16.2, -18.3, -18.9, -16.6,
            -19.9, -29.7
        ])
        delays = norm_delays * delay_spread
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=0, sample_rate=sample_rate)

    @classmethod
    def tdl_d(cls, delay_spread: float = 30e-9,
              sample_rate: float = 1e6) -> 'MultipathChannel':
        """3GPP TDL-D 信道模型 (NR/5G LOS)"""
        norm_delays = np.array([
            0, 0.035, 0.612, 1.363, 1.405,
            1.804, 2.596, 1.775, 4.042, 7.937,
            9.424, 9.708, 12.525
        ])
        gains_db = np.array([
            -0.2, -13.5, -18.8, -21, -22.8,
            -17.9, -20.1, -21.9, -22.9, -27.8,
            -23.6, -24.8, -30.0
        ])
        delays = norm_delays * delay_spread
        gains = 10 ** (gains_db / 10)
        return cls(delays, gains, doppler_freq=0, sample_rate=sample_rate)


# ============================================================
#  多普勒频移
# ============================================================

def doppler_shift(signal: np.ndarray, sample_rate: float,
                  velocity: float, carrier_freq: float,
                  direction: float = 0) -> np.ndarray:
    """
    多普勒频移

    Args:
        signal: 输入信号
        sample_rate: 采样率 (Hz)
        velocity: 移动速度 (m/s)
        carrier_freq: 载波频率 (Hz)
        direction: 运动方向与信号传播方向的夹角 (弧度)

    Returns:
        频移后的信号

    Examples:
        >>> # 车速 120 km/h, 2.4 GHz 载波
        >>> shifted = doppler_shift(signal, 1e6, 120/3.6, 2.4e9)
    """
    signal = np.asarray(signal)
    c = 3e8  # 光速
    fd = velocity * carrier_freq * np.cos(direction) / c

    n = len(signal)
    t = np.arange(n) / sample_rate
    shift = np.exp(1j * 2 * np.pi * fd * t)

    if np.iscomplexobj(signal):
        return signal * shift
    else:
        return np.real(signal * shift)


def doppler_spectrum(doppler_freq: float, n_points: int = 1024,
                     spectrum_type: str = 'jakes') -> Tuple[np.ndarray, np.ndarray]:
    """
    生成多普勒功率谱

    Args:
        doppler_freq: 最大多普勒频率 (Hz)
        n_points: 频谱点数
        spectrum_type: 'jakes' (经典), 'flat', 'gaussian'

    Returns:
        (frequencies, power_spectrum)
    """
    freqs = np.linspace(-doppler_freq * 1.5, doppler_freq * 1.5, n_points)

    if spectrum_type == 'jakes':
        # 经典 Jakes 谱: S(f) = 1 / (π f_d √(1 - (f/f_d)²))
        spectrum = np.zeros(n_points)
        valid = np.abs(freqs) < doppler_freq
        f_norm = freqs[valid] / doppler_freq
        spectrum[valid] = 1.0 / (np.pi * doppler_freq *
                                  np.sqrt(1 - f_norm ** 2 + 1e-10))

    elif spectrum_type == 'flat':
        spectrum = np.zeros(n_points)
        valid = np.abs(freqs) <= doppler_freq
        spectrum[valid] = 1.0 / (2 * doppler_freq)

    elif spectrum_type == 'gaussian':
        sigma = doppler_freq / 3
        spectrum = np.exp(-freqs ** 2 / (2 * sigma ** 2)) / (sigma * np.sqrt(2 * np.pi))

    else:
        raise ValueError(f"未知谱类型: {spectrum_type}")

    return freqs, spectrum


# ============================================================
#  路径损耗模型
# ============================================================

def free_space_path_loss(distance: float, frequency: float) -> float:
    """
    自由空间路径损耗 (FSPL)

    Args:
        distance: 距离 (m)
        frequency: 频率 (Hz)

    Returns:
        路径损耗 (dB)

    Examples:
        >>> loss = free_space_path_loss(1000, 2.4e9)
    """
    c = 3e8
    wavelength = c / frequency
    if distance <= 0:
        return 0.0
    return 20 * np.log10(4 * np.pi * distance / wavelength)


def log_distance_path_loss(distance: float, d0: float = 1.0,
                           pl_d0: float = None, frequency: float = None,
                           n: float = 2.0, sigma: float = 0) -> float:
    """
    对数距离路径损耗模型

    PL(d) = PL(d0) + 10 n log10(d/d0) + X_σ

    Args:
        distance: 距离 (m)
        d0: 参考距离 (m)
        pl_d0: 参考距离处的路径损耗 (dB)，None 则用 FSPL 计算
        frequency: 频率 (Hz)，当 pl_d0=None 时必须提供
        n: 路径损耗指数
        sigma: 阴影衰落标准差 (dB)，0 表示无阴影

    Returns:
        路径损耗 (dB)
    """
    if distance <= 0:
        return 0.0

    if pl_d0 is None:
        if frequency is None:
            raise ValueError("pl_d0 和 frequency 不能同时为 None")
        pl_d0 = free_space_path_loss(d0, frequency)

    pl = pl_d0 + 10 * n * np.log10(distance / d0)

    if sigma > 0:
        pl += np.random.randn() * sigma

    return float(pl)


def okumura_hata(distance_km: float, frequency_mhz: float,
                 h_bs: float = 30, h_ms: float = 1.5,
                 area: str = 'urban') -> float:
    """
    Okumura-Hata 路径损耗模型

    适用范围: 150-1500 MHz, 1-20 km

    Args:
        distance_km: 距离 (km)
        frequency_mhz: 频率 (MHz)
        h_bs: 基站天线高度 (m)
        h_ms: 移动台天线高度 (m)
        area: 'urban', 'suburban', 'rural'

    Returns:
        路径损耗 (dB)

    Examples:
        >>> loss = okumura_hata(5, 900, h_bs=30, h_ms=1.5, area='urban')
    """
    f = frequency_mhz
    d = max(distance_km, 0.01)

    # 移动台天线修正因子（大城市）
    if f <= 200:
        a_hm = 8.29 * (np.log10(1.54 * h_ms)) ** 2 - 1.1
    else:
        a_hm = 3.2 * (np.log10(11.75 * h_ms)) ** 2 - 4.97

    # 城区路径损耗
    L_urban = (69.55 + 26.16 * np.log10(f) - 13.82 * np.log10(h_bs) - a_hm +
               (44.9 - 6.55 * np.log10(h_bs)) * np.log10(d))

    area = area.lower()
    if area == 'urban':
        return float(L_urban)
    elif area == 'suburban':
        return float(L_urban - 2 * (np.log10(f / 28)) ** 2 - 5.4)
    elif area in ('rural', 'open'):
        return float(L_urban - 4.78 * (np.log10(f)) ** 2 + 18.33 * np.log10(f) - 40.94)
    else:
        raise ValueError(f"未知区域类型: {area}")


def cost231_hata(distance_km: float, frequency_mhz: float,
                 h_bs: float = 30, h_ms: float = 1.5,
                 area: str = 'urban') -> float:
    """
    COST 231-Hata 模型（Okumura-Hata 扩展到 2 GHz）

    适用范围: 1500-2000 MHz

    Args:
        distance_km: 距离 (km)
        frequency_mhz: 频率 (MHz)
        h_bs: 基站天线高度 (m)
        h_ms: 移动台天线高度 (m)
        area: 'urban' 大城市, 'suburban' 中小城市

    Returns:
        路径损耗 (dB)
    """
    f = frequency_mhz
    d = max(distance_km, 0.01)

    a_hm = (1.1 * np.log10(f) - 0.7) * h_ms - (1.56 * np.log10(f) - 0.8)

    C_m = 3.0 if area == 'urban' else 0.0

    L = (46.3 + 33.9 * np.log10(f) - 13.82 * np.log10(h_bs) - a_hm +
         (44.9 - 6.55 * np.log10(h_bs)) * np.log10(d) + C_m)

    return float(L)


# ============================================================
#  毫米波 (mmWave) 路径损耗模型
# ============================================================

def mmwave_path_loss(distance: float, frequency_ghz: float,
                     scenario: str = 'umi_los') -> dict:
    """
    3GPP TR 38.901 毫米波路径损耗模型

    Args:
        distance: 3D 距离 (m)
        frequency_ghz: 频率 (GHz), 0.5~100 GHz
        scenario: 场景
            - 'umi_los': 城市微蜂窝 LOS
            - 'umi_nlos': 城市微蜂窝 NLOS
            - 'uma_los': 城市宏蜂窝 LOS
            - 'uma_nlos': 城市宏蜂窝 NLOS
            - 'rma_los': 农村宏蜂窝 LOS
            - 'rma_nlos': 农村宏蜂窝 NLOS
            - 'indoor_los': 室内 LOS
            - 'indoor_nlos': 室内 NLOS

    Returns:
        dict:
            - path_loss: 路径损耗 (dB)
            - shadow_std: 阴影衰落标准差 (dB)

    Examples:
        >>> result = mmwave_path_loss(100, 28, 'umi_los')
        >>> print(f"PL = {result['path_loss']:.1f} dB")
    """
    d = max(distance, 1.0)
    fc = frequency_ghz

    scenario = scenario.lower()

    if scenario == 'umi_los':
        pl = 32.4 + 21 * np.log10(d) + 20 * np.log10(fc)
        sigma = 4.0

    elif scenario == 'umi_nlos':
        pl_los = 32.4 + 21 * np.log10(d) + 20 * np.log10(fc)
        pl_nlos = 35.3 * np.log10(d) + 22.4 + 21.3 * np.log10(fc) - 0.3 * (1.5 - 1)
        pl = max(pl_los, pl_nlos)
        sigma = 7.82

    elif scenario == 'uma_los':
        d_bp = 4 * 25 * 1.5 * fc * 1e9 / 3e8  # 断点距离
        if d <= d_bp:
            pl = 28.0 + 22 * np.log10(d) + 20 * np.log10(fc)
        else:
            pl = (28.0 + 40 * np.log10(d) + 20 * np.log10(fc) -
                  9 * np.log10(d_bp ** 2 + (25 - 1.5) ** 2))
        sigma = 4.0

    elif scenario == 'uma_nlos':
        pl = 13.54 + 39.08 * np.log10(d) + 20 * np.log10(fc) - 0.6 * (1.5 - 1)
        sigma = 6.0

    elif scenario == 'rma_los':
        pl = 20 * np.log10(4 * np.pi * d * fc * 1e9 / 3e8)
        sigma = 4.0

    elif scenario == 'rma_nlos':
        pl = (161.04 - 7.1 * np.log10(20) + 7.5 * np.log10(5) -
              (24.37 - 3.7 * (5 / 25) ** 2) * np.log10(25) +
              (43.42 - 3.1 * np.log10(25)) * (np.log10(d) - 3) +
              20 * np.log10(fc) - (3.2 * (np.log10(11.75 * 1.5)) ** 2 - 4.97))
        sigma = 8.0

    elif scenario == 'indoor_los':
        pl = 32.4 + 17.3 * np.log10(d) + 20 * np.log10(fc)
        sigma = 3.0

    elif scenario == 'indoor_nlos':
        pl = 38.3 * np.log10(d) + 17.3 + 24.9 * np.log10(fc)
        sigma = 8.03

    else:
        raise ValueError(f"未知场景: {scenario}")

    return {
        'path_loss': float(pl),
        'shadow_std': float(sigma),
    }


def mmwave_atmospheric_loss(distance_km: float, frequency_ghz: float,
                            temperature: float = 20,
                            humidity: float = 50) -> float:
    """
    毫米波大气吸收损耗（简化模型）

    Args:
        distance_km: 距离 (km)
        frequency_ghz: 频率 (GHz)
        temperature: 温度 (°C)
        humidity: 相对湿度 (%)

    Returns:
        大气吸收损耗 (dB)
    """
    fc = frequency_ghz

    # 简化的 ITU-R P.676 模型
    # 氧气吸收峰: ~60 GHz, 水蒸气: ~22 GHz, ~183 GHz
    gamma_o = 0.0  # dB/km
    gamma_w = 0.0

    # 氧气
    if 50 < fc < 70:
        gamma_o = 15.0 * np.exp(-((fc - 60) / 5) ** 2)
    elif fc < 50:
        gamma_o = 0.001 * fc ** 1.5
    else:
        gamma_o = 0.02 * fc ** 0.5

    # 水蒸气
    rho = humidity * 0.01 * 7.5  # 简化水蒸气密度
    if 18 < fc < 26:
        gamma_w = rho * 0.05 * np.exp(-((fc - 22.235) / 3) ** 2)
    else:
        gamma_w = rho * 0.001 * (fc / 100) ** 2

    total_gamma = gamma_o + gamma_w
    return float(total_gamma * distance_km)


def rain_attenuation(distance_km: float, frequency_ghz: float,
                     rain_rate: float = 25.0) -> float:
    """
    雨衰模型（简化 ITU-R P.838）

    Args:
        distance_km: 距离 (km)
        frequency_ghz: 频率 (GHz)
        rain_rate: 降雨率 (mm/h)

    Returns:
        雨衰 (dB)
    """
    fc = frequency_ghz
    R = rain_rate

    # 简化的 k 和 alpha 参数
    if fc < 10:
        k = 0.0001 * fc ** 2
        alpha = 1.0
    elif fc < 100:
        k = 0.001 * fc ** 1.2
        alpha = 1.0 + 0.003 * fc
    else:
        k = 0.01 * fc ** 0.8
        alpha = 1.2

    gamma_r = k * R ** alpha  # dB/km
    return float(gamma_r * distance_km)


# ============================================================
#  信道估计
# ============================================================

def channel_estimate(rx_pilots: np.ndarray, tx_pilots: np.ndarray,
                     method: str = 'ls') -> np.ndarray:
    """
    信道估计

    Args:
        rx_pilots: 接收的导频符号
        tx_pilots: 发送的导频符号
        method: 'ls' 最小二乘, 'mmse' 最小均方误差

    Returns:
        估计的信道响应
    """
    rx_pilots = np.asarray(rx_pilots)
    tx_pilots = np.asarray(tx_pilots)

    if method == 'ls':
        h_est = rx_pilots / (tx_pilots + 1e-15)

    elif method == 'mmse':
        snr_est = _estimate_snr(rx_pilots, tx_pilots)
        ls_est = rx_pilots / (tx_pilots + 1e-15)
        h_est = ls_est * snr_est / (snr_est + 1)

    else:
        raise ValueError(f"未知估计方法: {method}")

    return h_est


def _estimate_snr(rx: np.ndarray, tx: np.ndarray) -> float:
    """简单 SNR 估计"""
    h_ls = rx / (tx + 1e-15)
    noise_power = np.var(h_ls)
    signal_power = np.mean(np.abs(h_ls) ** 2)
    return max(signal_power / (noise_power + 1e-10), 0.1)


def interpolate_channel(h_pilots: np.ndarray, pilot_indices: np.ndarray,
                         n_carriers: int, method: str = 'linear') -> np.ndarray:
    """
    信道插值（用于 OFDM）

    Args:
        h_pilots: 导频位置的信道估计
        pilot_indices: 导频子载波索引
        n_carriers: 总子载波数
        method: 'linear', 'nearest', 'dft'

    Returns:
        所有子载波的信道估计
    """
    h_pilots = np.asarray(h_pilots)
    pilot_indices = np.asarray(pilot_indices)
    all_indices = np.arange(n_carriers)

    if method == 'linear':
        h_real = np.interp(all_indices, pilot_indices, np.real(h_pilots))
        h_imag = np.interp(all_indices, pilot_indices, np.imag(h_pilots))
        h_est = h_real + 1j * h_imag

    elif method == 'nearest':
        h_est = np.zeros(n_carriers, dtype=complex)
        for i in range(n_carriers):
            nearest_idx = np.argmin(np.abs(pilot_indices - i))
            h_est[i] = h_pilots[nearest_idx]

    elif method == 'dft':
        n_pilots = len(pilot_indices)
        h_time = np.fft.ifft(h_pilots)
        h_time_padded = np.zeros(n_carriers, dtype=complex)
        half = n_pilots // 2
        h_time_padded[:half] = h_time[:half]
        h_time_padded[-half:] = h_time[-half:]
        h_est = np.fft.fft(h_time_padded) * (n_carriers / n_pilots)

    else:
        raise ValueError(f"未知插值方法: {method}")

    return h_est


# ============================================================
#  均衡器
# ============================================================

def equalize_zf(rx_signal: np.ndarray, h_est: np.ndarray) -> np.ndarray:
    """
    迫零 (ZF) 均衡

    Args:
        rx_signal: 接收信号
        h_est: 信道估计

    Returns:
        均衡后的信号
    """
    return rx_signal / (h_est + 1e-15)


def equalize_mmse(rx_signal: np.ndarray, h_est: np.ndarray,
                  noise_var: float = 0.01) -> np.ndarray:
    """
    MMSE 均衡

    Args:
        rx_signal: 接收信号
        h_est: 信道估计
        noise_var: 噪声方差

    Returns:
        均衡后的信号
    """
    h_conj = np.conj(h_est)
    return (h_conj * rx_signal) / (np.abs(h_est) ** 2 + noise_var)


def equalize_lms(rx_signal: np.ndarray, desired: np.ndarray,
                 n_taps: int = 11, mu: float = 0.01) -> Tuple[np.ndarray, np.ndarray]:
    """
    LMS 自适应均衡器

    Args:
        rx_signal: 接收信号
        desired: 期望信号（训练序列）
        n_taps: 均衡器抽头数
        mu: 步长

    Returns:
        (equalized_signal, filter_weights)
    """
    rx_signal = np.asarray(rx_signal)
    desired = np.asarray(desired)
    n = len(rx_signal)

    w = np.zeros(n_taps, dtype=complex)
    output = np.zeros(n, dtype=complex)

    for i in range(n_taps, n):
        x = rx_signal[i:i - n_taps:-1] if i >= n_taps else np.concatenate(
            [rx_signal[i::-1], np.zeros(n_taps - i - 1, dtype=complex)]
        )
        if len(x) < n_taps:
            x = np.concatenate([x, np.zeros(n_taps - len(x), dtype=complex)])
        x = x[:n_taps]

        output[i] = np.dot(w, x)

        if i < len(desired):
            error = desired[i] - output[i]
            w = w + mu * error * np.conj(x)

    return output, w


__all__ = [
    'awgn',
    'rayleigh_channel',
    'rician_channel',
    'MultipathChannel',
    'doppler_shift',
    'doppler_spectrum',
    'free_space_path_loss',
    'log_distance_path_loss',
    'okumura_hata',
    'cost231_hata',
    'mmwave_path_loss',
    'mmwave_atmospheric_loss',
    'rain_attenuation',
    'channel_estimate',
    'interpolate_channel',
    'equalize_zf',
    'equalize_mmse',
    'equalize_lms',
]
