"""
HaLa 通信系统 - OFDM 系统模块

提供完整的 OFDM 系统实现：
- OFDMSystem: 完整 OFDM 收发机
- 资源网格管理
- 信道估计与均衡（LS/MMSE/DFT）
- 同步（时间/频率偏移估计与补偿）
- PAPR 降低（裁剪、SLM、PTS）
- SC-FDMA（DFT-s-OFDM）

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Dict


# ============================================================
#  OFDM 系统类
# ============================================================

class OFDMSystem:
    """
    完整 OFDM 收发机

    Args:
        n_fft: FFT 大小
        n_cp: 循环前缀长度
        n_data: 数据子载波数（None 则自动）
        pilot_pattern: 导频模式 ('block', 'comb', 'scattered', 'custom')
        pilot_spacing: 导频间隔（comb/scattered 模式）
        null_dc: 是否置空 DC 子载波
        n_guard: 保护带子载波数（每侧）

    Examples:
        >>> ofdm = OFDMSystem(n_fft=64, n_cp=16, pilot_pattern='comb', pilot_spacing=8)
        >>> tx_signal = ofdm.transmit(qam_symbols)
        >>> rx_symbols = ofdm.receive(rx_signal)
    """

    def __init__(self, n_fft=64, n_cp=16, n_data=None,
                 pilot_pattern='comb', pilot_spacing=8,
                 null_dc=True, n_guard=6):
        self.n_fft = n_fft
        self.n_cp = n_cp
        self.null_dc = null_dc
        self.n_guard = n_guard
        self.pilot_pattern = pilot_pattern
        self.pilot_spacing = pilot_spacing

        # 构建子载波分配
        self._build_carrier_map(n_data)

        # 导频符号（BPSK: +1）
        self.pilot_value = 1.0 + 0j

    def _build_carrier_map(self, n_data=None):
        """构建子载波分配映射"""
        all_carriers = np.arange(self.n_fft)

        # 空载波：DC + 保护带
        null_set = set()
        if self.null_dc:
            null_set.add(0)
            null_set.add(self.n_fft // 2)
        for i in range(self.n_guard):
            null_set.add(i + 1)
            null_set.add(self.n_fft - 1 - i)

        self.null_carriers = np.array(sorted(null_set), dtype=int)

        # 可用载波
        available = np.setdiff1d(all_carriers, self.null_carriers)

        # 导频载波
        if self.pilot_pattern == 'comb':
            self.pilot_carriers = available[::self.pilot_spacing]
        elif self.pilot_pattern == 'block':
            self.pilot_carriers = available.copy()  # 整个符号做导频
        elif self.pilot_pattern == 'none':
            self.pilot_carriers = np.array([], dtype=int)
        else:
            self.pilot_carriers = available[::self.pilot_spacing]

        # 数据载波
        self.data_carriers = np.setdiff1d(available, self.pilot_carriers)

        if n_data is not None and n_data < len(self.data_carriers):
            self.data_carriers = self.data_carriers[:n_data]

        self.n_data_carriers = len(self.data_carriers)
        self.n_pilot_carriers = len(self.pilot_carriers)

    def transmit(self, data_symbols, n_symbols=None):
        """
        OFDM 发射

        Args:
            data_symbols: 频域数据符号（1D 或 2D）
            n_symbols: OFDM 符号数（None 则自动）

        Returns:
            时域 OFDM 信号
        """
        data_symbols = np.asarray(data_symbols, dtype=complex)

        if data_symbols.ndim == 1:
            total = len(data_symbols)
            n_sym = int(np.ceil(total / self.n_data_carriers))
            # 补零
            padded = np.zeros(n_sym * self.n_data_carriers, dtype=complex)
            padded[:total] = data_symbols
            data_symbols = padded.reshape(n_sym, self.n_data_carriers)

        n_sym = data_symbols.shape[0]
        signal_out = []

        for i in range(n_sym):
            freq_grid = np.zeros(self.n_fft, dtype=complex)

            # 填充数据
            freq_grid[self.data_carriers] = data_symbols[i]

            # 填充导频
            if len(self.pilot_carriers) > 0:
                freq_grid[self.pilot_carriers] = self.pilot_value

            # IFFT
            time_sym = np.fft.ifft(freq_grid) * np.sqrt(self.n_fft)

            # 添加循环前缀
            if self.n_cp > 0:
                cp = time_sym[-self.n_cp:]
                time_sym = np.concatenate([cp, time_sym])

            signal_out.append(time_sym)

        return np.concatenate(signal_out)

    def receive(self, signal, h_est=None, noise_var=0.01,
                equalization='zf'):
        """
        OFDM 接收

        Args:
            signal: 接收的时域信号
            h_est: 已知信道估计（None 则用导频估计）
            noise_var: 噪声方差（MMSE 均衡用）
            equalization: 'zf' 迫零, 'mmse' MMSE

        Returns:
            解调后的数据符号
        """
        signal = np.asarray(signal, dtype=complex)
        symbol_len = self.n_fft + self.n_cp
        n_sym = len(signal) // symbol_len

        data_out = []

        for i in range(n_sym):
            start = i * symbol_len
            sym = signal[start:start + symbol_len]

            # 去循环前缀
            if self.n_cp > 0:
                sym = sym[self.n_cp:]

            # FFT
            freq_grid = np.fft.fft(sym) / np.sqrt(self.n_fft)

            # 信道估计
            if h_est is None and len(self.pilot_carriers) > 0:
                h_pilots = freq_grid[self.pilot_carriers] / self.pilot_value
                h_full = _interpolate_carriers(
                    h_pilots, self.pilot_carriers, self.n_fft
                )
            elif h_est is not None:
                if h_est.ndim == 2:
                    h_full = h_est[i] if i < len(h_est) else h_est[-1]
                else:
                    h_full = h_est
            else:
                h_full = np.ones(self.n_fft, dtype=complex)

            # 均衡
            h_data = h_full[self.data_carriers]
            rx_data = freq_grid[self.data_carriers]

            if equalization == 'zf':
                eq_data = rx_data / (h_data + 1e-10)
            elif equalization == 'mmse':
                eq_data = (np.conj(h_data) * rx_data /
                           (np.abs(h_data) ** 2 + noise_var))
            else:
                eq_data = rx_data / (h_data + 1e-10)

            data_out.append(eq_data)

        return np.concatenate(data_out)

    def resource_grid(self, data_symbols, n_symbols=None):
        """
        生成资源网格（用于可视化）

        Returns:
            grid: (n_symbols x n_fft) 复数矩阵
            carrier_types: (n_fft,) 载波类型标记
        """
        data_symbols = np.asarray(data_symbols, dtype=complex)
        if data_symbols.ndim == 1:
            n_sym = int(np.ceil(len(data_symbols) / self.n_data_carriers))
            padded = np.zeros(n_sym * self.n_data_carriers, dtype=complex)
            padded[:len(data_symbols)] = data_symbols
            data_symbols = padded.reshape(n_sym, self.n_data_carriers)

        n_sym = data_symbols.shape[0]
        grid = np.zeros((n_sym, self.n_fft), dtype=complex)

        carrier_types = np.zeros(self.n_fft, dtype=int)  # 0=null, 1=data, 2=pilot
        carrier_types[self.data_carriers] = 1
        carrier_types[self.pilot_carriers] = 2

        for i in range(n_sym):
            grid[i, self.data_carriers] = data_symbols[i]
            if len(self.pilot_carriers) > 0:
                grid[i, self.pilot_carriers] = self.pilot_value

        return grid, carrier_types

    @property
    def spectral_efficiency(self):
        """频谱效率（数据载波比例）"""
        return self.n_data_carriers / self.n_fft

    @property
    def cp_overhead(self):
        """循环前缀开销"""
        return self.n_cp / (self.n_fft + self.n_cp)


# ============================================================
#  OFDM 同步
# ============================================================

def ofdm_timing_sync(signal, n_fft, n_cp, method='schmidl_cox'):
    """
    OFDM 定时同步

    Args:
        signal: 接收信号
        n_fft: FFT 大小
        n_cp: 循环前缀长度
        method: 'schmidl_cox' 或 'cp_correlation'

    Returns:
        dict:
            - offset: 估计的定时偏移（样本数）
            - metric: 同步度量曲线
    """
    signal = np.asarray(signal, dtype=complex)
    N = len(signal)

    if method == 'schmidl_cox':
        # Schmidl & Cox 算法：利用训练符号的重复结构
        L = n_fft // 2
        P = np.zeros(N - 2 * L, dtype=complex)
        R = np.zeros(N - 2 * L)

        for d in range(N - 2 * L):
            P[d] = np.sum(np.conj(signal[d:d + L]) * signal[d + L:d + 2 * L])
            R[d] = np.sum(np.abs(signal[d + L:d + 2 * L]) ** 2)

        metric = np.abs(P) ** 2 / (R ** 2 + 1e-10)
        offset = int(np.argmax(metric))

    elif method == 'cp_correlation':
        # 循环前缀相关
        symbol_len = n_fft + n_cp
        metric = np.zeros(N - symbol_len)

        for d in range(len(metric)):
            cp_part = signal[d:d + n_cp]
            repeat_part = signal[d + n_fft:d + n_fft + n_cp]
            corr = np.abs(np.sum(np.conj(cp_part) * repeat_part))
            energy = np.sqrt(np.sum(np.abs(cp_part) ** 2) *
                             np.sum(np.abs(repeat_part) ** 2) + 1e-10)
            metric[d] = corr / energy

        offset = int(np.argmax(metric))

    else:
        raise ValueError(f"未知同步方法: {method}")

    return {'offset': offset, 'metric': metric}


def ofdm_freq_sync(signal, n_fft, n_cp, method='cp'):
    """
    OFDM 载波频率偏移 (CFO) 估计

    Args:
        signal: 接收信号
        n_fft: FFT 大小
        n_cp: 循环前缀长度
        method: 'cp' 基于循环前缀, 'moose' Moose 算法

    Returns:
        dict:
            - cfo: 归一化频率偏移（相对于子载波间隔）
            - cfo_hz: 频率偏移（Hz，需要知道采样率时）
    """
    signal = np.asarray(signal, dtype=complex)

    if method == 'cp':
        # 基于 CP 的 CFO 估计
        cp = signal[:n_cp]
        repeat = signal[n_fft:n_fft + n_cp]
        R = np.sum(np.conj(cp) * repeat)
        cfo = np.angle(R) / (2 * np.pi)

    elif method == 'moose':
        # Moose 算法：两个相同训练符号
        L = n_fft
        R = np.sum(np.conj(signal[:L]) * signal[L:2 * L])
        cfo = np.angle(R) / (2 * np.pi)

    else:
        raise ValueError(f"未知 CFO 估计方法: {method}")

    return {'cfo': cfo}


def ofdm_cfo_compensate(signal, cfo, n_fft):
    """
    CFO 补偿

    Args:
        signal: 接收信号
        cfo: 归一化频率偏移
        n_fft: FFT 大小

    Returns:
        补偿后的信号
    """
    signal = np.asarray(signal, dtype=complex)
    n = np.arange(len(signal))
    return signal * np.exp(-1j * 2 * np.pi * cfo * n / n_fft)


# ============================================================
#  PAPR 降低
# ============================================================

def papr(signal):
    """
    计算 PAPR (Peak-to-Average Power Ratio)

    Args:
        signal: 时域信号

    Returns:
        PAPR (dB)
    """
    signal = np.asarray(signal)
    peak = np.max(np.abs(signal) ** 2)
    avg = np.mean(np.abs(signal) ** 2)
    if avg < 1e-15:
        return 0.0
    return 10 * np.log10(peak / avg)


def papr_ccdf(signal, n_fft, n_cp=0, thresholds=None):
    """
    计算 PAPR 的 CCDF（互补累积分布函数）

    Args:
        signal: 时域 OFDM 信号
        n_fft: FFT 大小
        n_cp: 循环前缀长度
        thresholds: PAPR 阈值数组 (dB)

    Returns:
        (thresholds, ccdf): 阈值和对应的 CCDF 值
    """
    signal = np.asarray(signal)
    symbol_len = n_fft + n_cp
    n_sym = len(signal) // symbol_len

    paprs = np.zeros(n_sym)
    for i in range(n_sym):
        sym = signal[i * symbol_len:(i + 1) * symbol_len]
        paprs[i] = papr(sym)

    if thresholds is None:
        thresholds = np.linspace(0, 15, 100)

    ccdf = np.array([np.mean(paprs > t) for t in thresholds])
    return thresholds, ccdf


def papr_clip(signal, clip_ratio_db=6.0):
    """
    PAPR 裁剪

    Args:
        signal: 时域信号
        clip_ratio_db: 裁剪比 (dB)

    Returns:
        裁剪后的信号
    """
    signal = np.asarray(signal, dtype=complex)
    avg_power = np.mean(np.abs(signal) ** 2)
    clip_level = np.sqrt(avg_power * 10 ** (clip_ratio_db / 10))

    magnitude = np.abs(signal)
    clipped = signal.copy()
    mask = magnitude > clip_level
    clipped[mask] = signal[mask] * clip_level / magnitude[mask]

    return clipped


def papr_slm(freq_symbols, n_fft, n_cp, n_candidates=16):
    """
    选择性映射 (SLM) PAPR 降低

    Args:
        freq_symbols: 频域符号 (n_fft,)
        n_fft: FFT 大小
        n_cp: 循环前缀长度
        n_candidates: 候选序列数

    Returns:
        dict:
            - signal: 最低 PAPR 的时域信号
            - papr_db: 最低 PAPR 值
            - phase_idx: 选择的相位序列索引
    """
    freq_symbols = np.asarray(freq_symbols, dtype=complex)
    best_papr = np.inf
    best_signal = None
    best_idx = 0

    for u in range(n_candidates):
        # 随机相位序列
        if u == 0:
            phases = np.ones(n_fft)
        else:
            phases = np.exp(1j * 2 * np.pi * np.random.randint(0, 4, n_fft) / 4)

        modified = freq_symbols * phases
        time_sym = np.fft.ifft(modified) * np.sqrt(n_fft)

        if n_cp > 0:
            time_sym = np.concatenate([time_sym[-n_cp:], time_sym])

        p = papr(time_sym)
        if p < best_papr:
            best_papr = p
            best_signal = time_sym
            best_idx = u

    return {
        'signal': best_signal,
        'papr_db': best_papr,
        'phase_idx': best_idx,
    }


# ============================================================
#  SC-FDMA (DFT-s-OFDM)
# ============================================================

def scfdma_modulate(data_symbols, n_fft, n_cp=0, n_sub=None,
                    mapping='localized'):
    """
    SC-FDMA 调制 (DFT-spread-OFDM)

    用于 LTE 上行链路，PAPR 低于 OFDM。

    Args:
        data_symbols: 数据符号
        n_fft: IFFT 大小
        n_cp: 循环前缀长度
        n_sub: DFT 大小（子载波数），None 则等于数据长度
        mapping: 'localized' 集中式, 'distributed' 分布式

    Returns:
        时域信号

    Examples:
        >>> signal = scfdma_modulate(qpsk_symbols, 256, n_cp=32, n_sub=64)
    """
    data_symbols = np.asarray(data_symbols, dtype=complex)

    if data_symbols.ndim == 1:
        if n_sub is None:
            n_sub = len(data_symbols)
        n_sym = int(np.ceil(len(data_symbols) / n_sub))
        padded = np.zeros(n_sym * n_sub, dtype=complex)
        padded[:len(data_symbols)] = data_symbols
        data_symbols = padded.reshape(n_sym, n_sub)
    else:
        n_sub = data_symbols.shape[1]

    n_sym = data_symbols.shape[0]
    signal_out = []

    for i in range(n_sym):
        # DFT 预编码
        dft_spread = np.fft.fft(data_symbols[i])

        # 子载波映射
        freq_grid = np.zeros(n_fft, dtype=complex)
        start = (n_fft - n_sub) // 2

        if mapping == 'localized':
            freq_grid[start:start + n_sub] = dft_spread
        elif mapping == 'distributed':
            step = n_fft // n_sub
            freq_grid[::step][:n_sub] = dft_spread
        else:
            freq_grid[start:start + n_sub] = dft_spread

        # IFFT
        time_sym = np.fft.ifft(freq_grid) * np.sqrt(n_fft)

        # CP
        if n_cp > 0:
            time_sym = np.concatenate([time_sym[-n_cp:], time_sym])

        signal_out.append(time_sym)

    return np.concatenate(signal_out)


def scfdma_demodulate(signal, n_fft, n_cp=0, n_sub=None,
                      mapping='localized'):
    """
    SC-FDMA 解调

    Args:
        signal: 接收的时域信号
        n_fft: IFFT 大小
        n_cp: 循环前缀长度
        n_sub: DFT 大小
        mapping: 子载波映射方式

    Returns:
        解调后的数据符号
    """
    signal = np.asarray(signal, dtype=complex)
    symbol_len = n_fft + n_cp
    n_sym = len(signal) // symbol_len

    data_out = []

    for i in range(n_sym):
        start = i * symbol_len
        sym = signal[start:start + symbol_len]

        if n_cp > 0:
            sym = sym[n_cp:]

        freq_grid = np.fft.fft(sym) / np.sqrt(n_fft)

        # 子载波解映射
        sc_start = (n_fft - n_sub) // 2

        if mapping == 'localized':
            dft_data = freq_grid[sc_start:sc_start + n_sub]
        elif mapping == 'distributed':
            step = n_fft // n_sub
            dft_data = freq_grid[::step][:n_sub]
        else:
            dft_data = freq_grid[sc_start:sc_start + n_sub]

        # IDFT 解扩
        data_symbols = np.fft.ifft(dft_data)
        data_out.append(data_symbols)

    return np.concatenate(data_out)


# ============================================================
#  OFDMA 资源分配
# ============================================================

class OFDMAResourceGrid:
    """
    OFDMA 资源网格管理

    Args:
        n_fft: FFT 大小
        n_symbols: 时域符号数
        n_guard: 保护带子载波数

    Examples:
        >>> grid = OFDMAResourceGrid(256, n_symbols=14)
        >>> grid.allocate_user(0, carriers=range(10, 30), symbols=range(14))
        >>> grid.allocate_user(1, carriers=range(30, 50), symbols=range(14))
    """

    def __init__(self, n_fft=256, n_symbols=14, n_guard=10):
        self.n_fft = n_fft
        self.n_symbols = n_symbols
        self.n_guard = n_guard

        # 资源网格: -1=未分配, >=0 为用户 ID
        self.allocation = np.full((n_symbols, n_fft), -1, dtype=int)

        # 标记保护带
        self.allocation[:, :n_guard] = -2
        self.allocation[:, n_fft - n_guard:] = -2

    def allocate_user(self, user_id, carriers, symbols=None):
        """分配资源给用户"""
        if symbols is None:
            symbols = range(self.n_symbols)
        for s in symbols:
            for c in carriers:
                if 0 <= s < self.n_symbols and 0 <= c < self.n_fft:
                    self.allocation[s, c] = user_id

    def get_user_carriers(self, user_id, symbol_idx=0):
        """获取用户的子载波分配"""
        return np.where(self.allocation[symbol_idx] == user_id)[0]

    def utilization(self):
        """资源利用率"""
        total = np.sum(self.allocation >= -1)
        used = np.sum(self.allocation >= 0)
        return used / total if total > 0 else 0.0


# ============================================================
#  内部工具
# ============================================================

def _interpolate_carriers(h_pilots, pilot_indices, n_fft):
    """线性插值信道估计到所有子载波"""
    all_indices = np.arange(n_fft)
    h_real = np.interp(all_indices, pilot_indices, np.real(h_pilots))
    h_imag = np.interp(all_indices, pilot_indices, np.imag(h_pilots))
    return h_real + 1j * h_imag


__all__ = [
    'OFDMSystem',
    'ofdm_timing_sync', 'ofdm_freq_sync', 'ofdm_cfo_compensate',
    'papr', 'papr_ccdf', 'papr_clip', 'papr_slm',
    'scfdma_modulate', 'scfdma_demodulate',
    'OFDMAResourceGrid',
]
