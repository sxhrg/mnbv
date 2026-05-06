"""
HaLa 通信系统 - 性能指标模块

提供通信系统性能评估：
- 误码率 (BER / SER)
- 信噪比 (SNR / Eb/N0 / Es/N0)
- 误差向量幅度 (EVM)
- 信道容量 (Shannon)
- 频谱效率
- 吞吐量
- 理论 BER 曲线
- 链路预算

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional


# ============================================================
#  误码率 / 误符号率
# ============================================================

def ber(tx_bits: np.ndarray, rx_bits: np.ndarray) -> float:
    """
    计算误比特率 (BER)

    Args:
        tx_bits: 发送比特
        rx_bits: 接收比特

    Returns:
        误比特率

    Examples:
        >>> tx = np.array([0, 1, 0, 1, 1, 0])
        >>> rx = np.array([0, 1, 1, 1, 1, 0])
        >>> print(f"BER = {ber(tx, rx):.4f}")
        BER = 0.1667
    """
    tx_bits = np.asarray(tx_bits).flatten()
    rx_bits = np.asarray(rx_bits).flatten()
    n = min(len(tx_bits), len(rx_bits))
    if n == 0:
        return 0.0
    return float(np.sum(tx_bits[:n] != rx_bits[:n]) / n)


def ser(tx_symbols: np.ndarray, rx_symbols: np.ndarray) -> float:
    """
    计算误符号率 (SER)

    Args:
        tx_symbols: 发送符号
        rx_symbols: 接收符号

    Returns:
        误符号率
    """
    tx_symbols = np.asarray(tx_symbols).flatten()
    rx_symbols = np.asarray(rx_symbols).flatten()
    n = min(len(tx_symbols), len(rx_symbols))
    if n == 0:
        return 0.0
    return float(np.sum(tx_symbols[:n] != rx_symbols[:n]) / n)


# ============================================================
#  SNR / Eb/N0
# ============================================================

def snr_db(signal: np.ndarray, noise: np.ndarray) -> float:
    """
    计算信噪比 (dB)

    Args:
        signal: 纯净信号
        noise: 噪声

    Returns:
        SNR (dB)
    """
    signal = np.asarray(signal)
    noise = np.asarray(noise)
    sig_power = np.mean(np.abs(signal) ** 2)
    noise_power = np.mean(np.abs(noise) ** 2)
    if noise_power < 1e-30:
        return np.inf
    return float(10 * np.log10(sig_power / noise_power))


def snr_estimate(noisy_signal: np.ndarray, clean_signal: np.ndarray) -> float:
    """
    从含噪信号和干净信号估计 SNR (dB)

    Args:
        noisy_signal: 含噪信号
        clean_signal: 干净信号

    Returns:
        估计的 SNR (dB)
    """
    noise = np.asarray(noisy_signal) - np.asarray(clean_signal)
    return snr_db(clean_signal, noise)


def eb_n0_db(snr_db_val: float, bits_per_symbol: int,
             code_rate: float = 1.0) -> float:
    """
    SNR 转 Eb/N0

    Args:
        snr_db_val: SNR (dB)
        bits_per_symbol: 每符号比特数
        code_rate: 编码率

    Returns:
        Eb/N0 (dB)
    """
    return snr_db_val - 10 * np.log10(bits_per_symbol * code_rate)


def snr_from_eb_n0(eb_n0_db_val: float, bits_per_symbol: int,
                   code_rate: float = 1.0) -> float:
    """
    Eb/N0 转 SNR

    Args:
        eb_n0_db_val: Eb/N0 (dB)
        bits_per_symbol: 每符号比特数
        code_rate: 编码率

    Returns:
        SNR (dB)
    """
    return eb_n0_db_val + 10 * np.log10(bits_per_symbol * code_rate)


def es_n0_to_eb_n0(es_n0_db: float, bits_per_symbol: int) -> float:
    """Es/N0 转 Eb/N0"""
    return es_n0_db - 10 * np.log10(bits_per_symbol)


def eb_n0_to_es_n0(eb_n0_db_val: float, bits_per_symbol: int) -> float:
    """Eb/N0 转 Es/N0"""
    return eb_n0_db_val + 10 * np.log10(bits_per_symbol)


# ============================================================
#  EVM
# ============================================================

def evm(tx_symbols: np.ndarray, rx_symbols: np.ndarray,
        normalization: str = 'average') -> float:
    """
    计算误差向量幅度 (EVM)

    Args:
        tx_symbols: 发送符号（参考）
        rx_symbols: 接收符号
        normalization: 'average' 平均功率归一化, 'peak' 峰值功率归一化

    Returns:
        EVM (百分比)

    Examples:
        >>> tx = np.array([1+1j, -1+1j, -1-1j, 1-1j])
        >>> rx = tx + 0.1 * (np.random.randn(4) + 1j * np.random.randn(4))
        >>> print(f"EVM = {evm(tx, rx):.2f}%")
    """
    tx_symbols = np.asarray(tx_symbols)
    rx_symbols = np.asarray(rx_symbols)

    error = rx_symbols - tx_symbols
    error_power = np.mean(np.abs(error) ** 2)

    if normalization == 'average':
        ref_power = np.mean(np.abs(tx_symbols) ** 2)
    elif normalization == 'peak':
        ref_power = np.max(np.abs(tx_symbols) ** 2)
    else:
        raise ValueError(f"未知归一化方式: {normalization}")

    if ref_power < 1e-30:
        return 0.0

    return float(100 * np.sqrt(error_power / ref_power))


def evm_db(tx_symbols: np.ndarray, rx_symbols: np.ndarray) -> float:
    """EVM (dB)"""
    evm_pct = evm(tx_symbols, rx_symbols)
    if evm_pct < 1e-15:
        return -np.inf
    return float(20 * np.log10(evm_pct / 100))


# ============================================================
#  信道容量
# ============================================================

def capacity(snr_db_val: float, bandwidth: float = 1.0) -> float:
    """
    香农信道容量

    C = B * log2(1 + SNR)

    Args:
        snr_db_val: SNR (dB)
        bandwidth: 带宽 (Hz)

    Returns:
        信道容量 (bits/s)

    Examples:
        >>> C = capacity(10, 1e6)
        >>> print(f"容量 = {C/1e6:.2f} Mbps")
    """
    snr_linear = 10 ** (snr_db_val / 10)
    return float(bandwidth * np.log2(1 + snr_linear))


def mimo_capacity(H: np.ndarray, snr_db_val: float) -> float:
    """
    MIMO 信道容量

    Args:
        H: 信道矩阵 (n_rx x n_tx)
        snr_db_val: SNR (dB)

    Returns:
        容量 (bits/s/Hz)
    """
    H = np.asarray(H)
    n_tx = H.shape[1]
    snr_linear = 10 ** (snr_db_val / 10)

    # C = log2(det(I + SNR/n_tx * H * H^H))
    HHh = H @ H.conj().T
    n_rx = H.shape[0]
    I = np.eye(n_rx)
    C = np.real(np.log2(np.linalg.det(I + snr_linear / n_tx * HHh)))
    return float(C)


# ============================================================
#  频谱效率 / 吞吐量
# ============================================================

def spectral_efficiency(data_rate: float, bandwidth: float) -> float:
    """
    频谱效率

    Args:
        data_rate: 数据速率 (bits/s)
        bandwidth: 带宽 (Hz)

    Returns:
        频谱效率 (bits/s/Hz)
    """
    if bandwidth < 1e-30:
        return 0.0
    return float(data_rate / bandwidth)


def throughput(data_rate: float, ber_val: float,
               packet_size: int = 1000) -> float:
    """
    有效吞吐量（考虑误码重传）

    Args:
        data_rate: 原始数据速率 (bits/s)
        ber_val: 误比特率
        packet_size: 数据包大小 (bits)

    Returns:
        有效吞吐量 (bits/s)
    """
    # 包正确概率
    per = 1 - (1 - ber_val) ** packet_size
    return float(data_rate * (1 - per))


# ============================================================
#  理论 BER 曲线
# ============================================================

def _erfc(x: np.ndarray) -> np.ndarray:
    """互补误差函数（纯 NumPy 近似）"""
    x = np.asarray(x, dtype=float)
    a1, a2, a3, a4, a5 = (0.254829592, -0.284496736, 1.421413741,
                           -1.453152027, 1.061405429)
    p = 0.3275911

    sign = np.sign(x)
    x_abs = np.abs(x)
    t = 1.0 / (1.0 + p * x_abs)
    y = 1.0 - (((((a5 * t + a4) * t) + a3) * t + a2) * t + a1) * t * np.exp(-x_abs ** 2)
    return 1 - sign * y


def q_function(x: np.ndarray) -> np.ndarray:
    """Q 函数: Q(x) = 0.5 * erfc(x/sqrt(2))"""
    return 0.5 * _erfc(np.asarray(x) / np.sqrt(2))


def q_inv(p: np.ndarray) -> np.ndarray:
    """
    Q 函数的逆（近似）

    使用 Beasley-Springer-Moro 算法
    """
    p = np.asarray(p, dtype=float)
    result = np.zeros_like(p)

    for i in range(p.size):
        pi = p.flat[i]
        if pi <= 0:
            result.flat[i] = np.inf
        elif pi >= 0.5:
            result.flat[i] = 0
        else:
            # 牛顿迭代
            x = 1.0
            for _ in range(50):
                qx = float(q_function(np.array([x]))[0])
                dq = -np.exp(-x ** 2 / 2) / np.sqrt(2 * np.pi)
                if abs(dq) < 1e-30:
                    break
                x = x - (qx - pi) / dq
            result.flat[i] = x

    return result


def theoretical_ber_bpsk(eb_n0_db_arr: np.ndarray) -> np.ndarray:
    """BPSK 理论 BER"""
    eb_n0 = 10 ** (np.asarray(eb_n0_db_arr) / 10)
    return 0.5 * _erfc(np.sqrt(eb_n0))


def theoretical_ber_qpsk(eb_n0_db_arr: np.ndarray) -> np.ndarray:
    """QPSK 理论 BER（与 BPSK 相同）"""
    return theoretical_ber_bpsk(eb_n0_db_arr)


def theoretical_ber_qam(eb_n0_db_arr: np.ndarray, M: int = 16) -> np.ndarray:
    """
    M-QAM 理论 BER（近似）

    Args:
        eb_n0_db_arr: Eb/N0 (dB)
        M: 调制阶数

    Returns:
        理论 BER
    """
    eb_n0_db_arr = np.asarray(eb_n0_db_arr)
    k = int(np.log2(M))
    eb_n0 = 10 ** (eb_n0_db_arr / 10)
    sqrt_M = int(np.sqrt(M))

    ser_val = 4 * (1 - 1.0 / sqrt_M) * 0.5 * _erfc(
        np.sqrt(3 * k * eb_n0 / (2 * (M - 1)))
    )
    return np.clip(ser_val / k, 1e-15, 0.5)


def theoretical_ber_mpsk(eb_n0_db_arr: np.ndarray, M: int = 8) -> np.ndarray:
    """M-PSK 理论 BER"""
    eb_n0_db_arr = np.asarray(eb_n0_db_arr)
    k = int(np.log2(M))
    eb_n0 = 10 ** (eb_n0_db_arr / 10)

    if M == 2:
        return 0.5 * _erfc(np.sqrt(eb_n0))
    elif M == 4:
        return 0.5 * _erfc(np.sqrt(eb_n0))
    else:
        ser_val = _erfc(np.sqrt(k * eb_n0) * np.sin(np.pi / M))
        return np.clip(ser_val / k, 1e-15, 0.5)


def berawgn(ebn0_db: np.ndarray, modulation: str,
            M: int = 2) -> np.ndarray:
    """
    AWGN 信道理论 BER（通用接口）

    Args:
        ebn0_db: Eb/N0 (dB)
        modulation: 'psk', 'qam', 'fsk'
        M: 调制阶数

    Returns:
        理论 BER
    """
    modulation = modulation.lower()
    if modulation == 'psk':
        return theoretical_ber_mpsk(ebn0_db, M)
    elif modulation == 'qam':
        return theoretical_ber_qam(ebn0_db, M)
    elif modulation == 'fsk':
        ebn0 = 10 ** (np.asarray(ebn0_db) / 10)
        k = int(np.log2(M))
        if M == 2:
            return np.clip(0.5 * _erfc(np.sqrt(ebn0 / 2)), 1e-15, 0.5)
        else:
            return np.clip(0.5 * (M - 1) * np.exp(-k * ebn0 / 2), 1e-15, 0.5)
    else:
        raise ValueError(f"未知调制方式: {modulation}")


# ============================================================
#  链路预算
# ============================================================

def noise_figure_db(noise_factor: float) -> float:
    """噪声系数 (dB)"""
    return float(10 * np.log10(max(noise_factor, 1e-15)))


def link_budget(tx_power_dbm: float, tx_gain_db: float,
                rx_gain_db: float, path_loss_db: float,
                other_losses_db: float = 0) -> float:
    """
    链路预算

    Args:
        tx_power_dbm: 发射功率 (dBm)
        tx_gain_db: 发射天线增益 (dB)
        rx_gain_db: 接收天线增益 (dB)
        path_loss_db: 路径损耗 (dB)
        other_losses_db: 其他损耗 (dB)

    Returns:
        接收功率 (dBm)
    """
    return float(tx_power_dbm + tx_gain_db + rx_gain_db -
                 path_loss_db - other_losses_db)


def thermal_noise_power(bandwidth: float, temperature: float = 290,
                        noise_figure: float = 0) -> float:
    """
    热噪声功率

    Args:
        bandwidth: 带宽 (Hz)
        temperature: 温度 (K)
        noise_figure: 噪声系数 (dB)

    Returns:
        噪声功率 (dBm)
    """
    k_B = 1.380649e-23  # 玻尔兹曼常数
    N0 = k_B * temperature  # W/Hz
    noise_watts = N0 * bandwidth
    noise_dbm = 10 * np.log10(noise_watts * 1000)  # 转 dBm
    return float(noise_dbm + noise_figure)


__all__ = [
    # BER/SER
    'ber', 'ser',
    # SNR
    'snr_db', 'snr_estimate',
    'eb_n0_db', 'snr_from_eb_n0',
    'es_n0_to_eb_n0', 'eb_n0_to_es_n0',
    # EVM
    'evm', 'evm_db',
    # 容量
    'capacity', 'mimo_capacity',
    # 频谱效率
    'spectral_efficiency', 'throughput',
    # 理论 BER
    'q_function', 'q_inv',
    'theoretical_ber_bpsk', 'theoretical_ber_qpsk',
    'theoretical_ber_qam', 'theoretical_ber_mpsk',
    'berawgn',
    # 链路
    'noise_figure_db', 'link_budget', 'thermal_noise_power',
]
