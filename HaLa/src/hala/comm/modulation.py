"""
HaLa 通信系统 - 调制解调模块

提供完整的模拟/数字调制解调功能：
- 模拟调制：AM（DSB/SSB）、FM
- 数字调制：BPSK、QPSK、M-PSK、M-QAM、M-FSK
- 多载波：OFDM 调制/解调
- 星座图生成与可视化数据

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List


# ============================================================
#  格雷码工具
# ============================================================

def _gray_encode(n: np.ndarray, bits: int) -> np.ndarray:
    """自然码 -> 格雷码"""
    return n ^ (n >> 1)


def _gray_decode(g: np.ndarray, bits: int) -> np.ndarray:
    """格雷码 -> 自然码"""
    n = np.asarray(g, dtype=int).copy()
    mask = n >> 1
    while np.any(mask):
        n = n ^ mask
        mask = mask >> 1
    return n


# ============================================================
#  模拟调制 —— AM
# ============================================================

def am_modulate(message: np.ndarray, carrier_freq: float,
                sample_rate: float, modulation_index: float = 1.0,
                mode: str = 'dsb-fc') -> np.ndarray:
    """
    幅度调制 (AM)

    Args:
        message: 基带消息信号（实数）
        carrier_freq: 载波频率 (Hz)
        sample_rate: 采样率 (Hz)
        modulation_index: 调制指数 (0~1 为欠调, >1 为过调)
        mode: 调制模式
            - 'dsb-fc'  : 双边带全载波（标准 AM）
            - 'dsb-sc'  : 双边带抑制载波
            - 'ssb-upper': 上边带 SSB
            - 'ssb-lower': 下边带 SSB

    Returns:
        调制后的实数信号

    Examples:
        >>> t = np.arange(0, 0.01, 1/44100)
        >>> msg = np.sin(2*np.pi*1000*t)
        >>> am = am_modulate(msg, 10000, 44100, 0.8)
    """
    message = np.asarray(message, dtype=float)
    n = len(message)
    t = np.arange(n) / sample_rate
    carrier = np.cos(2 * np.pi * carrier_freq * t)

    mode = mode.lower()

    if mode == 'dsb-fc':
        # 标准 AM: s(t) = [1 + m*x(t)] * cos(2πf_c t)
        # 归一化消息到 [-1, 1]
        peak = np.max(np.abs(message)) + 1e-15
        x_norm = message / peak
        return (1 + modulation_index * x_norm) * carrier

    elif mode == 'dsb-sc':
        # 抑制载波: s(t) = x(t) * cos(2πf_c t)
        return message * carrier

    elif mode in ('ssb-upper', 'ssb-lower', 'ssb_upper', 'ssb_lower', 'usb', 'lsb'):
        # SSB: 使用希尔伯特变换
        msg_hilbert = _hilbert_transform(message)
        carrier_sin = np.sin(2 * np.pi * carrier_freq * t)

        if 'upper' in mode or 'usb' in mode:
            # 上边带: s(t) = x(t)cos - x̂(t)sin
            return message * carrier - msg_hilbert * carrier_sin
        else:
            # 下边带: s(t) = x(t)cos + x̂(t)sin
            return message * carrier + msg_hilbert * carrier_sin

    else:
        raise ValueError(f"未知 AM 模式: {mode}，支持 'dsb-fc','dsb-sc','ssb-upper','ssb-lower'")


def am_demodulate(signal: np.ndarray, carrier_freq: float,
                  sample_rate: float, mode: str = 'dsb-fc') -> np.ndarray:
    """
    AM 解调

    Args:
        signal: 已调信号
        carrier_freq: 载波频率 (Hz)
        sample_rate: 采样率 (Hz)
        mode: 'dsb-fc' 包络检波, 'dsb-sc'/'ssb-*' 相干解调

    Returns:
        解调后的基带信号
    """
    signal = np.asarray(signal, dtype=float)
    n = len(signal)
    t = np.arange(n) / sample_rate

    mode = mode.lower()

    if mode == 'dsb-fc':
        # 包络检波
        analytic = signal + 1j * _hilbert_transform(signal)
        envelope = np.abs(analytic)
        # 去直流
        return envelope - np.mean(envelope)

    else:
        # 相干解调: 乘以载波 + 低通
        carrier = np.cos(2 * np.pi * carrier_freq * t)
        baseband = signal * carrier * 2
        # 低通滤波（截止频率 = 载波频率）
        return _lowpass_filter(baseband, carrier_freq, sample_rate)


# ============================================================
#  模拟调制 —— FM
# ============================================================

def fm_modulate(message: np.ndarray, carrier_freq: float,
                sample_rate: float, freq_deviation: float) -> np.ndarray:
    """
    频率调制 (FM)

    Args:
        message: 基带消息信号
        carrier_freq: 载波频率 (Hz)
        sample_rate: 采样率 (Hz)
        freq_deviation: 最大频偏 Δf (Hz)

    Returns:
        FM 调制信号（实数）

    Examples:
        >>> t = np.arange(0, 0.01, 1/44100)
        >>> msg = np.sin(2*np.pi*300*t)
        >>> fm = fm_modulate(msg, 10000, 44100, 5000)
    """
    message = np.asarray(message, dtype=float)
    n = len(message)
    t = np.arange(n) / sample_rate

    # 瞬时相位 = 2π f_c t + 2π Δf ∫ x(τ) dτ
    integral = np.cumsum(message) / sample_rate
    phase = 2 * np.pi * carrier_freq * t + 2 * np.pi * freq_deviation * integral

    return np.cos(phase)


def fm_demodulate(signal: np.ndarray, sample_rate: float,
                  freq_deviation: float = None) -> np.ndarray:
    """
    FM 解调（鉴频器）

    Args:
        signal: FM 调制信号
        sample_rate: 采样率 (Hz)
        freq_deviation: 频偏（用于归一化输出，可选）

    Returns:
        解调后的基带信号
    """
    signal = np.asarray(signal, dtype=float)

    # 构造解析信号
    analytic = signal + 1j * _hilbert_transform(signal)

    # 瞬时频率 = d(phase)/dt / (2π)
    inst_phase = np.unwrap(np.angle(analytic))
    inst_freq = np.diff(inst_phase) / (2 * np.pi) * sample_rate

    # 补齐长度
    inst_freq = np.concatenate([inst_freq, [inst_freq[-1]]])

    # 去除载波频率分量（去直流）
    demod = inst_freq - np.mean(inst_freq)

    if freq_deviation is not None and freq_deviation > 0:
        demod = demod / freq_deviation

    return demod


# ============================================================
#  数字调制 —— BPSK
# ============================================================

def bpsk_modulate(bits: np.ndarray) -> np.ndarray:
    """
    BPSK 调制: 0 -> +1, 1 -> -1

    Args:
        bits: 二进制比特序列 {0, 1}

    Returns:
        BPSK 复数符号
    """
    bits = np.asarray(bits, dtype=int)
    return (1 - 2 * bits).astype(complex)


def bpsk_demodulate(symbols: np.ndarray, decision: str = 'hard') -> np.ndarray:
    """
    BPSK 解调

    Args:
        symbols: 接收的复数符号
        decision: 'hard' 硬判决, 'soft' 返回 LLR

    Returns:
        hard: 比特序列 {0,1}
        soft: 对数似然比 (LLR)
    """
    symbols = np.asarray(symbols)
    if decision == 'hard':
        return (np.real(symbols) < 0).astype(int)
    else:
        # LLR = 2 * Re(y) / σ²，简化为 2*Re(y)
        return -2 * np.real(symbols)


# ============================================================
#  数字调制 —— QPSK
# ============================================================

def qpsk_modulate(bits: np.ndarray, phase_offset: float = np.pi / 4) -> np.ndarray:
    """
    QPSK 调制

    Args:
        bits: 比特序列（长度为偶数）
        phase_offset: 初始相位偏移

    Returns:
        QPSK 复数符号（单位功率）
    """
    bits = np.asarray(bits, dtype=int)
    n = len(bits) // 2 * 2
    bits = bits[:n].reshape(-1, 2)
    # 映射: [b0, b1] -> 符号索引 0..3
    symbols_idx = bits[:, 0] * 2 + bits[:, 1]
    # 格雷码映射
    symbols_idx = _gray_decode(symbols_idx, 2)
    angles = 2 * np.pi * symbols_idx / 4 + phase_offset
    return np.exp(1j * angles) / np.sqrt(2)


def qpsk_demodulate(symbols: np.ndarray, phase_offset: float = np.pi / 4) -> np.ndarray:
    """
    QPSK 解调

    Args:
        symbols: 接收的复数符号
        phase_offset: 初始相位偏移

    Returns:
        比特序列
    """
    symbols = np.asarray(symbols)
    phases = np.mod(np.angle(symbols) - phase_offset, 2 * np.pi)
    idx = np.round(phases * 4 / (2 * np.pi)).astype(int) % 4
    idx = _gray_encode(idx, 2)
    bits = np.zeros((len(idx), 2), dtype=int)
    bits[:, 0] = (idx >> 1) & 1
    bits[:, 1] = idx & 1
    return bits.flatten()


# ============================================================
#  数字调制 —— M-PSK（通用）
# ============================================================

def pskmod(data: np.ndarray, M: int, phase_offset: float = 0,
           gray_coded: bool = True) -> np.ndarray:
    """
    M-PSK 调制

    Args:
        data: 输入符号 (0 到 M-1)
        M: 调制阶数 (2, 4, 8, 16, ...)
        phase_offset: 初始相位偏移 (弧度)
        gray_coded: 是否使用格雷码映射

    Returns:
        复数调制符号（单位功率）

    Examples:
        >>> symbols = pskmod([0, 1, 2, 3], 4)  # QPSK
        >>> symbols = pskmod([0, 1], 2)          # BPSK
    """
    data = np.asarray(data, dtype=int)
    bits = int(np.log2(M))

    if gray_coded:
        data = _gray_decode(data, bits)

    angles = 2 * np.pi * data / M + phase_offset
    return np.exp(1j * angles)


def pskdemod(symbols: np.ndarray, M: int, phase_offset: float = 0,
             gray_coded: bool = True) -> np.ndarray:
    """
    M-PSK 解调

    Args:
        symbols: 接收的复数符号
        M: 调制阶数
        phase_offset: 初始相位偏移
        gray_coded: 是否使用格雷码

    Returns:
        解调后的符号索引
    """
    symbols = np.asarray(symbols)
    bits = int(np.log2(M))

    phases = np.mod(np.angle(symbols) - phase_offset, 2 * np.pi)
    data = np.round(phases * M / (2 * np.pi)).astype(int) % M

    if gray_coded:
        data = _gray_encode(data, bits)

    return data


# ============================================================
#  数字调制 —— M-QAM
# ============================================================

def qam_modulate(data: np.ndarray, M: int, gray_coded: bool = True,
                 unit_avg_power: bool = True) -> np.ndarray:
    """
    M-QAM 调制

    Args:
        data: 输入符号 (0 到 M-1)
        M: 调制阶数 (4, 16, 64, 256, ...)
        gray_coded: 是否使用格雷码
        unit_avg_power: 是否归一化为单位平均功率

    Returns:
        复数调制符号

    Examples:
        >>> symbols = qam_modulate(np.arange(16), 16)
    """
    data = np.asarray(data, dtype=int)
    k = int(np.sqrt(M))
    if k * k != M:
        raise ValueError(f"M 必须是完全平方数，得到 {M}")

    bits_per_symbol = int(np.log2(M))

    if gray_coded:
        bits_i = bits_per_symbol // 2
        bits_q = bits_per_symbol - bits_i
        i_data = (data >> bits_q) & ((1 << bits_i) - 1)
        q_data = data & ((1 << bits_q) - 1)
        i_data = _gray_decode(i_data, bits_i)
        q_data = _gray_decode(q_data, bits_q)
    else:
        i_data = data // k
        q_data = data % k

    I = 2 * i_data - (k - 1)
    Q = 2 * q_data - (k - 1)
    symbols = I.astype(float) + 1j * Q.astype(float)

    if unit_avg_power:
        avg_power = np.mean(np.abs(_qam_constellation(M)) ** 2)
        symbols = symbols / np.sqrt(avg_power)

    return symbols


def qam_demodulate(symbols: np.ndarray, M: int, gray_coded: bool = True,
                   unit_avg_power: bool = True) -> np.ndarray:
    """
    M-QAM 解调

    Args:
        symbols: 接收的复数符号
        M: 调制阶数
        gray_coded: 是否使用格雷码
        unit_avg_power: 输入是否已归一化

    Returns:
        解调后的符号索引
    """
    symbols = np.asarray(symbols)
    k = int(np.sqrt(M))

    if unit_avg_power:
        avg_power = np.mean(np.abs(_qam_constellation(M)) ** 2)
        symbols = symbols * np.sqrt(avg_power)

    I = np.real(symbols)
    Q = np.imag(symbols)

    i_data = np.clip(np.round((I + (k - 1)) / 2), 0, k - 1).astype(int)
    q_data = np.clip(np.round((Q + (k - 1)) / 2), 0, k - 1).astype(int)

    bits_per_symbol = int(np.log2(M))

    if gray_coded:
        bits_i = bits_per_symbol // 2
        bits_q = bits_per_symbol - bits_i
        i_data = _gray_encode(i_data, bits_i)
        q_data = _gray_encode(q_data, bits_q)
        data = (i_data << bits_q) | q_data
    else:
        data = i_data * k + q_data

    return data


# 兼容别名
qammod = qam_modulate
qamdemod = qam_demodulate


def _qam_constellation(M: int) -> np.ndarray:
    """生成 QAM 星座图所有点"""
    k = int(np.sqrt(M))
    I = np.arange(k) * 2 - (k - 1)
    Q = np.arange(k) * 2 - (k - 1)
    II, QQ = np.meshgrid(I, Q)
    return (II + 1j * QQ).flatten()


# ============================================================
#  数字调制 —— M-FSK
# ============================================================

def fskmod(data: np.ndarray, M: int, freq_sep: float,
           samples_per_symbol: int, fs: float = 1.0) -> np.ndarray:
    """
    M-FSK 调制

    Args:
        data: 输入符号 (0 到 M-1)
        M: 调制阶数
        freq_sep: 频率间隔 (Hz)
        samples_per_symbol: 每符号采样数
        fs: 采样率

    Returns:
        调制后的复数信号
    """
    data = np.asarray(data, dtype=int)
    n_symbols = len(data)
    t = np.arange(samples_per_symbol) / fs
    signal = np.zeros(n_symbols * samples_per_symbol, dtype=complex)
    freq_offset = (M - 1) * freq_sep / 2

    for i, sym in enumerate(data):
        freq = sym * freq_sep - freq_offset
        s = i * samples_per_symbol
        signal[s:s + samples_per_symbol] = np.exp(1j * 2 * np.pi * freq * t)

    return signal


def fskdemod(signal: np.ndarray, M: int, freq_sep: float,
             samples_per_symbol: int, fs: float = 1.0) -> np.ndarray:
    """
    M-FSK 解调（相干检测）

    Args:
        signal: 接收信号
        M: 调制阶数
        freq_sep: 频率间隔
        samples_per_symbol: 每符号采样数
        fs: 采样率

    Returns:
        解调后的符号
    """
    signal = np.asarray(signal)
    n_symbols = len(signal) // samples_per_symbol
    t = np.arange(samples_per_symbol) / fs
    freq_offset = (M - 1) * freq_sep / 2
    data = np.zeros(n_symbols, dtype=int)

    for i in range(n_symbols):
        s = i * samples_per_symbol
        segment = signal[s:s + samples_per_symbol]
        correlations = np.zeros(M)
        for m in range(M):
            freq = m * freq_sep - freq_offset
            ref = np.exp(-1j * 2 * np.pi * freq * t)
            correlations[m] = np.abs(np.sum(segment * ref))
        data[i] = np.argmax(correlations)

    return data


# ============================================================
#  OFDM
# ============================================================

def ofdm_modulate(data: np.ndarray, n_fft: int, n_cp: int = 0,
                  null_carriers: np.ndarray = None,
                  pilot_carriers: np.ndarray = None,
                  pilot_symbols: np.ndarray = None) -> np.ndarray:
    """
    OFDM 调制

    Args:
        data: 频域符号 (n_symbols, n_data_carriers) 或 1D
        n_fft: FFT 大小
        n_cp: 循环前缀长度
        null_carriers: 空载波索引（DC、保护带）
        pilot_carriers: 导频载波索引
        pilot_symbols: 导频符号

    Returns:
        时域 OFDM 信号

    Examples:
        >>> data = qam_modulate(np.random.randint(0, 16, 64), 16)
        >>> signal = ofdm_modulate(data, 64, 16)
    """
    data = np.asarray(data)
    if data.ndim == 1:
        data = data.reshape(1, -1)

    n_symbols, n_data = data.shape

    all_carriers = np.arange(n_fft)
    if null_carriers is None:
        null_carriers = np.array([0])
    if pilot_carriers is None:
        pilot_carriers = np.array([], dtype=int)

    data_carriers = np.setdiff1d(all_carriers,
                                  np.union1d(null_carriers, pilot_carriers))

    if len(data_carriers) < n_data:
        raise ValueError(f"数据载波不足: {len(data_carriers)} < {n_data}")

    freq_domain = np.zeros((n_symbols, n_fft), dtype=complex)
    freq_domain[:, data_carriers[:n_data]] = data

    if len(pilot_carriers) > 0 and pilot_symbols is not None:
        pilot_symbols = np.asarray(pilot_symbols)
        if pilot_symbols.ndim == 1:
            pilot_symbols = np.tile(pilot_symbols, (n_symbols, 1))
        freq_domain[:, pilot_carriers] = pilot_symbols

    # IFFT + 归一化
    time_domain = np.fft.ifft(freq_domain, axis=1) * np.sqrt(n_fft)

    # 循环前缀
    if n_cp > 0:
        cp = time_domain[:, -n_cp:]
        time_domain = np.hstack([cp, time_domain])

    return time_domain.flatten()


def ofdm_demodulate(signal: np.ndarray, n_fft: int, n_cp: int = 0,
                    n_symbols: int = None,
                    data_carriers: np.ndarray = None) -> np.ndarray:
    """
    OFDM 解调

    Args:
        signal: 时域信号
        n_fft: FFT 大小
        n_cp: 循环前缀长度
        n_symbols: OFDM 符号数
        data_carriers: 数据载波索引

    Returns:
        频域数据符号
    """
    signal = np.asarray(signal)
    symbol_len = n_fft + n_cp

    if n_symbols is None:
        n_symbols = len(signal) // symbol_len

    signal = signal[:n_symbols * symbol_len].reshape(n_symbols, symbol_len)

    if n_cp > 0:
        signal = signal[:, n_cp:]

    freq_domain = np.fft.fft(signal, axis=1) / np.sqrt(n_fft)

    if data_carriers is not None:
        return freq_domain[:, data_carriers]
    return freq_domain


# 兼容别名
ofdmmod = ofdm_modulate
ofdmdemod = ofdm_demodulate


# ============================================================
#  DPSK 差分相移键控
# ============================================================

def dpsk_modulate(bits: np.ndarray, M: int = 2) -> np.ndarray:
    """
    M-DPSK 差分相移键控调制

    差分编码后进行 PSK 调制，无需相干载波恢复。

    Args:
        bits: 输入比特序列
        M: 调制阶数 (2=DBPSK, 4=DQPSK, 8=D8PSK)

    Returns:
        DPSK 复数符号

    Examples:
        >>> symbols = dpsk_modulate(bits, M=2)  # DBPSK
        >>> symbols = dpsk_modulate(bits, M=4)  # DQPSK
    """
    bits = np.asarray(bits, dtype=int)
    bits_per_sym = int(np.log2(M))
    n_sym = len(bits) // bits_per_sym

    # 比特转符号
    symbols_idx = np.zeros(n_sym, dtype=int)
    for i in range(n_sym):
        val = 0
        for b in range(bits_per_sym):
            val = val * 2 + bits[i * bits_per_sym + b]
        symbols_idx[i] = val

    # 差分编码
    diff_phase = 2 * np.pi * symbols_idx / M
    phase = np.zeros(n_sym + 1)
    phase[0] = 0  # 参考相位
    for i in range(n_sym):
        phase[i + 1] = phase[i] + diff_phase[i]

    return np.exp(1j * phase)


def dpsk_demodulate(symbols: np.ndarray, M: int = 2) -> np.ndarray:
    """
    M-DPSK 解调（非相干检测）

    Args:
        symbols: 接收的复数符号
        M: 调制阶数

    Returns:
        解调后的比特序列
    """
    symbols = np.asarray(symbols, dtype=complex)
    bits_per_sym = int(np.log2(M))

    # 差分检测
    diff = symbols[1:] * np.conj(symbols[:-1])
    phases = np.mod(np.angle(diff), 2 * np.pi)

    # 相位量化
    idx = np.round(phases * M / (2 * np.pi)).astype(int) % M

    # 符号转比特
    bits = np.zeros(len(idx) * bits_per_sym, dtype=int)
    for i in range(len(idx)):
        val = idx[i]
        for b in range(bits_per_sym - 1, -1, -1):
            bits[i * bits_per_sym + b] = val & 1
            val >>= 1

    return bits


# ============================================================
#  CPM 连续相位调制
# ============================================================

def cpm_modulate(data: np.ndarray, M: int = 2, h: float = 0.5,
                 samples_per_symbol: int = 8, pulse: str = 'rect',
                 L: int = 1, fs: float = 1.0) -> np.ndarray:
    """
    连续相位调制 (CPM)

    包含 MSK (h=0.5, rect) 和 GMSK (h=0.5, gaussian) 作为特例。

    Args:
        data: 输入符号 (0 到 M-1)
        M: 调制阶数
        h: 调制指数
        samples_per_symbol: 每符号采样数
        pulse: 频率脉冲形状 ('rect', 'raised_cosine', 'gaussian')
        L: 脉冲持续符号数
        fs: 采样率

    Returns:
        CPM 调制信号（复数基带）

    Examples:
        >>> signal = cpm_modulate(bits, M=2, h=0.5, pulse='rect')  # MSK
        >>> signal = cpm_modulate(bits, M=2, h=0.5, pulse='gaussian')  # GMSK
    """
    data = np.asarray(data, dtype=int)
    n_sym = len(data)
    sps = samples_per_symbol

    # 符号映射: {0,...,M-1} -> {-(M-1), -(M-3), ..., (M-1)}
    alpha = 2 * data - (M - 1)

    # 频率脉冲
    g = _cpm_pulse(pulse, L, sps)

    # 频率信号
    freq = np.zeros(n_sym * sps)
    for i in range(n_sym):
        start = i * sps
        for j in range(len(g)):
            if start + j < len(freq):
                freq[start + j] += alpha[i] * g[j]

    # 积分得到相位
    phase = 2 * np.pi * h * np.cumsum(freq) / sps

    return np.exp(1j * phase)


def cpm_demodulate(signal: np.ndarray, M: int = 2, h: float = 0.5,
                   samples_per_symbol: int = 8) -> np.ndarray:
    """
    CPM 解调（简化：差分相位检测）

    Args:
        signal: 接收的 CPM 信号
        M: 调制阶数
        h: 调制指数
        samples_per_symbol: 每符号采样数

    Returns:
        解调后的符号
    """
    signal = np.asarray(signal, dtype=complex)
    sps = samples_per_symbol
    n_sym = len(signal) // sps

    data = np.zeros(n_sym, dtype=int)

    for i in range(n_sym):
        if i == 0:
            phase_diff = np.angle(signal[sps - 1])
        else:
            s_curr = signal[i * sps + sps - 1]
            s_prev = signal[(i - 1) * sps + sps - 1]
            phase_diff = np.angle(s_curr * np.conj(s_prev))

        # 量化
        expected_phases = 2 * np.pi * h * (2 * np.arange(M) - (M - 1))
        dists = np.abs(phase_diff - expected_phases)
        # 考虑相位环绕
        dists = np.minimum(dists, 2 * np.pi - dists)
        data[i] = np.argmin(dists)

    return data


def msk_modulate(bits: np.ndarray, samples_per_symbol: int = 8) -> np.ndarray:
    """
    MSK 调制（CPM 特例: M=2, h=0.5, rect pulse）

    Args:
        bits: 二进制比特 {0, 1}
        samples_per_symbol: 每符号采样数

    Returns:
        MSK 信号
    """
    return cpm_modulate(bits, M=2, h=0.5, samples_per_symbol=samples_per_symbol,
                        pulse='rect', L=1)


def gmsk_modulate(bits: np.ndarray, samples_per_symbol: int = 8,
                  bt: float = 0.3) -> np.ndarray:
    """
    GMSK 调制（GSM 标准使用 BT=0.3）

    Args:
        bits: 二进制比特
        samples_per_symbol: 每符号采样数
        bt: 带宽-时间积

    Returns:
        GMSK 信号
    """
    return cpm_modulate(bits, M=2, h=0.5, samples_per_symbol=samples_per_symbol,
                        pulse='gaussian', L=3)


def _cpm_pulse(pulse_type: str, L: int, sps: int) -> np.ndarray:
    """生成 CPM 频率脉冲"""
    n = L * sps
    t = np.arange(n) / sps

    if pulse_type == 'rect':
        g = np.ones(n) / (2 * L * sps)

    elif pulse_type == 'raised_cosine':
        g = (1 - np.cos(2 * np.pi * t / L)) / (2 * L * sps)

    elif pulse_type == 'gaussian':
        BT = 0.3  # 默认 BT 积
        sigma = np.sqrt(np.log(2)) / (2 * np.pi * BT)
        t_centered = t - L / 2
        g = np.exp(-t_centered ** 2 / (2 * sigma ** 2))
        g = g / (np.sum(g) * 2)  # 归一化使相位增量正确

    else:
        g = np.ones(n) / (2 * L * sps)

    return g


# ============================================================
#  PAM 脉冲幅度调制
# ============================================================

def pam_modulate(data: np.ndarray, M: int = 4,
                 gray_coded: bool = True) -> np.ndarray:
    """
    M-PAM 调制

    Args:
        data: 输入符号 (0 到 M-1)
        M: 调制阶数 (2, 4, 8, ...)
        gray_coded: 是否使用格雷码

    Returns:
        实数 PAM 符号

    Examples:
        >>> symbols = pam_modulate([0, 1, 2, 3], 4)
    """
    data = np.asarray(data, dtype=int)
    bits = int(np.log2(M))

    if gray_coded:
        data = _gray_decode(data, bits)

    symbols = (2 * data - (M - 1)).astype(float)

    # 归一化为单位平均功率
    avg_power = np.mean((2 * np.arange(M) - (M - 1)) ** 2)
    return symbols / np.sqrt(avg_power)


def pam_demodulate(symbols: np.ndarray, M: int = 4,
                   gray_coded: bool = True) -> np.ndarray:
    """
    M-PAM 解调

    Args:
        symbols: 接收的实数符号
        M: 调制阶数
        gray_coded: 是否使用格雷码

    Returns:
        解调后的符号索引
    """
    symbols = np.asarray(symbols, dtype=float)

    # 反归一化
    avg_power = np.mean((2 * np.arange(M) - (M - 1)) ** 2)
    symbols = symbols * np.sqrt(avg_power)

    data = np.clip(np.round((symbols + (M - 1)) / 2), 0, M - 1).astype(int)

    if gray_coded:
        data = _gray_encode(data, int(np.log2(M)))

    return data


# ============================================================
#  星座图
# ============================================================

def constellation_diagram(modulation: str, M: int = None) -> np.ndarray:
    """
    生成调制星座图

    Args:
        modulation: 'psk', 'qam', 'pam'
        M: 调制阶数

    Returns:
        星座点复数数组

    Examples:
        >>> pts = constellation_diagram('qam', 16)
    """
    modulation = modulation.lower()

    if modulation == 'psk':
        M = M or 4
        angles = 2 * np.pi * np.arange(M) / M
        return np.exp(1j * angles)

    elif modulation == 'qam':
        M = M or 16
        return _qam_constellation(M)

    elif modulation == 'pam':
        M = M or 4
        return (np.arange(M) * 2 - (M - 1)).astype(complex)

    else:
        raise ValueError(f"未知调制方式: {modulation}")


# 兼容别名
constellation = constellation_diagram


# ============================================================
#  辅助函数
# ============================================================

def bits_to_symbols(bits: np.ndarray, bits_per_symbol: int) -> np.ndarray:
    """比特序列转符号"""
    bits = np.asarray(bits, dtype=int)
    n_symbols = len(bits) // bits_per_symbol
    bits = bits[:n_symbols * bits_per_symbol].reshape(n_symbols, bits_per_symbol)
    symbols = np.zeros(n_symbols, dtype=int)
    for i in range(bits_per_symbol):
        symbols = symbols * 2 + bits[:, i]
    return symbols


def symbols_to_bits(symbols: np.ndarray, bits_per_symbol: int) -> np.ndarray:
    """符号转比特序列"""
    symbols = np.asarray(symbols, dtype=int)
    n_symbols = len(symbols)
    bits = np.zeros((n_symbols, bits_per_symbol), dtype=int)
    for i in range(bits_per_symbol - 1, -1, -1):
        bits[:, i] = symbols & 1
        symbols = symbols >> 1
    return bits.flatten()


# ============================================================
#  内部工具
# ============================================================

def _hilbert_transform(x: np.ndarray) -> np.ndarray:
    """
    希尔伯特变换（纯 NumPy 实现）

    返回 x 的希尔伯特变换（虚部），即解析信号的虚部。
    """
    N = len(x)
    X = np.fft.fft(x)
    H = np.zeros(N)
    if N % 2 == 0:
        H[0] = 0
        H[1:N // 2] = 1
        H[N // 2] = 0
        H[N // 2 + 1:] = -1
    else:
        H[0] = 0
        H[1:(N + 1) // 2] = 1
        H[(N + 1) // 2:] = -1
    return np.real(np.fft.ifft(-1j * H * X))


def _lowpass_filter(signal: np.ndarray, cutoff: float,
                    sample_rate: float) -> np.ndarray:
    """简单频域低通滤波器"""
    N = len(signal)
    X = np.fft.fft(signal)
    freqs = np.fft.fftfreq(N, 1.0 / sample_rate)
    mask = np.abs(freqs) <= cutoff
    X_filtered = X * mask
    return np.real(np.fft.ifft(X_filtered))


__all__ = [
    # 模拟调制
    'am_modulate', 'am_demodulate',
    'fm_modulate', 'fm_demodulate',
    # 数字调制
    'bpsk_modulate', 'bpsk_demodulate',
    'qpsk_modulate', 'qpsk_demodulate',
    'pskmod', 'pskdemod',
    'qam_modulate', 'qam_demodulate',
    'qammod', 'qamdemod',
    'fskmod', 'fskdemod',
    # DPSK
    'dpsk_modulate', 'dpsk_demodulate',
    # CPM / MSK / GMSK
    'cpm_modulate', 'cpm_demodulate',
    'msk_modulate', 'gmsk_modulate',
    # PAM
    'pam_modulate', 'pam_demodulate',
    # OFDM
    'ofdm_modulate', 'ofdm_demodulate',
    'ofdmmod', 'ofdmdemod',
    # 星座图
    'constellation_diagram', 'constellation',
    # 辅助
    'bits_to_symbols', 'symbols_to_bits',
]
