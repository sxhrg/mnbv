"""
HaLa 通信系统 - 工具函数模块

提供通信系统常用工具：
- 误码率计算
- 数据格式转换（二进制/十进制/十六进制）
- SNR 转换
- 理论 BER
- 随机数据生成
- 功率计算

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Tuple, Union


# ============================================================
#  误码率计算
# ============================================================

def biterr(data1: np.ndarray, data2: np.ndarray) -> Tuple[int, float]:
    """
    计算比特错误率

    Args:
        data1: 原始比特序列
        data2: 接收比特序列

    Returns:
        (错误比特数, BER)

    Examples:
        >>> errors, ber = biterr(tx_bits, rx_bits)
    """
    data1 = np.asarray(data1).flatten()
    data2 = np.asarray(data2).flatten()

    min_len = min(len(data1), len(data2))
    if min_len == 0:
        return 0, 0.0

    data1 = data1[:min_len]
    data2 = data2[:min_len]

    errors = int(np.sum(data1 != data2))
    ber_val = errors / min_len

    return errors, float(ber_val)


def symerr(data1: np.ndarray, data2: np.ndarray) -> Tuple[int, float]:
    """
    计算符号错误率

    Args:
        data1: 原始符号序列
        data2: 接收符号序列

    Returns:
        (错误符号数, SER)
    """
    data1 = np.asarray(data1).flatten()
    data2 = np.asarray(data2).flatten()

    min_len = min(len(data1), len(data2))
    if min_len == 0:
        return 0, 0.0

    data1 = data1[:min_len]
    data2 = data2[:min_len]

    errors = int(np.sum(data1 != data2))
    ser_val = errors / min_len

    return errors, float(ser_val)


# ============================================================
#  数据转换
# ============================================================

def de2bi(d: np.ndarray, n: int = None,
          msb_first: bool = True) -> np.ndarray:
    """
    十进制转二进制

    Args:
        d: 十进制数组
        n: 输出位数
        msb_first: MSB 在前

    Returns:
        二进制数组 (len(d), n)

    Examples:
        >>> bits = de2bi([5, 3, 7], 4)
        >>> # [[0,1,0,1], [0,0,1,1], [0,1,1,1]]
    """
    d = np.asarray(d, dtype=int).flatten()

    if n is None:
        max_val = np.max(d) if len(d) > 0 else 0
        n = max(int(np.ceil(np.log2(max_val + 1))), 1) if max_val > 0 else 1

    bits = np.zeros((len(d), n), dtype=int)

    for i in range(n):
        bits[:, n - 1 - i if msb_first else i] = (d >> i) & 1

    return bits


def bi2de(b: np.ndarray, msb_first: bool = True) -> np.ndarray:
    """
    二进制转十进制

    Args:
        b: 二进制数组 (m, n) 或 (n,)
        msb_first: MSB 在前

    Returns:
        十进制数组

    Examples:
        >>> d = bi2de([[0,1,0,1], [0,0,1,1]])
        >>> # [5, 3]
    """
    b = np.asarray(b, dtype=int)

    if b.ndim == 1:
        b = b.reshape(1, -1)

    n = b.shape[1]
    d = np.zeros(b.shape[0], dtype=int)

    for i in range(n):
        if msb_first:
            d = d * 2 + b[:, i]
        else:
            d += b[:, i] * (2 ** i)

    return d


def hex2bin(hex_str: str) -> np.ndarray:
    """十六进制字符串转二进制数组"""
    return de2bi([int(hex_str, 16)], len(hex_str) * 4)[0]


def bin2hex(bits: np.ndarray) -> str:
    """二进制数组转十六进制字符串"""
    d = bi2de(bits.reshape(1, -1))[0]
    n_hex = (len(bits) + 3) // 4
    return format(d, f'0{n_hex}x')


# ============================================================
#  SNR 转换
# ============================================================

def snr2ebn0(snr_db: float, bits_per_symbol: int,
             code_rate: float = 1.0) -> float:
    """
    SNR 转 Eb/N0

    Args:
        snr_db: SNR (dB)
        bits_per_symbol: 每符号比特数
        code_rate: 编码率

    Returns:
        Eb/N0 (dB)
    """
    return snr_db - 10 * np.log10(bits_per_symbol * code_rate)


def ebn0_to_snr(ebn0_db: float, bits_per_symbol: int,
                code_rate: float = 1.0) -> float:
    """
    Eb/N0 转 SNR

    Args:
        ebn0_db: Eb/N0 (dB)
        bits_per_symbol: 每符号比特数
        code_rate: 编码率

    Returns:
        SNR (dB)
    """
    return ebn0_db + 10 * np.log10(bits_per_symbol * code_rate)


def esn0_to_ebn0(esn0_db: float, bits_per_symbol: int) -> float:
    """Es/N0 转 Eb/N0"""
    return esn0_db - 10 * np.log10(bits_per_symbol)


def ebn0_to_esn0(ebn0_db: float, bits_per_symbol: int) -> float:
    """Eb/N0 转 Es/N0"""
    return ebn0_db + 10 * np.log10(bits_per_symbol)


# ============================================================
#  理论 BER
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


def berawgn(ebn0_db: np.ndarray, modulation: str,
            M: int = 2) -> np.ndarray:
    """
    AWGN 信道理论 BER

    Args:
        ebn0_db: Eb/N0 (dB)
        modulation: 'psk', 'qam', 'fsk'
        M: 调制阶数

    Returns:
        理论 BER

    Examples:
        >>> ber = berawgn(np.arange(0, 15), 'qam', 16)
    """
    ebn0_db = np.asarray(ebn0_db)
    ebn0 = 10 ** (ebn0_db / 10)
    k = int(np.log2(M))

    modulation = modulation.lower()

    if modulation == 'psk':
        if M <= 4:
            ber_val = 0.5 * _erfc(np.sqrt(ebn0))
        else:
            ser_val = _erfc(np.sqrt(k * ebn0) * np.sin(np.pi / M))
            ber_val = ser_val / k

    elif modulation == 'qam':
        sqrt_M = int(np.sqrt(M))
        ser_val = 4 * (1 - 1.0 / sqrt_M) * 0.5 * _erfc(
            np.sqrt(3 * k * ebn0 / (2 * (M - 1)))
        )
        ber_val = ser_val / k

    elif modulation == 'fsk':
        if M == 2:
            ber_val = 0.5 * _erfc(np.sqrt(ebn0 / 2))
        else:
            ber_val = 0.5 * (M - 1) * np.exp(-k * ebn0 / 2)

    else:
        raise ValueError(f"未知调制方式: {modulation}")

    return np.clip(ber_val, 1e-15, 0.5)


def qfunc(x: np.ndarray) -> np.ndarray:
    """Q 函数"""
    return 0.5 * _erfc(np.asarray(x) / np.sqrt(2))


# ============================================================
#  随机数据生成
# ============================================================

def randint_bits(n: int) -> np.ndarray:
    """生成 n 个随机比特"""
    return np.random.randint(0, 2, n)


def randint_symbols(n: int, M: int) -> np.ndarray:
    """生成 n 个随机 M-ary 符号"""
    return np.random.randint(0, M, n)


# ============================================================
#  功率计算
# ============================================================

def signal_power(signal: np.ndarray) -> float:
    """计算信号平均功率"""
    return float(np.mean(np.abs(signal) ** 2))


def peak_power(signal: np.ndarray) -> float:
    """计算信号峰值功率"""
    return float(np.max(np.abs(signal) ** 2))


def papr(signal: np.ndarray) -> float:
    """
    计算峰均功率比 (PAPR)

    Returns:
        PAPR (dB)
    """
    avg = signal_power(signal)
    if avg < 1e-30:
        return 0.0
    return float(10 * np.log10(peak_power(signal) / avg))


def crest_factor(signal: np.ndarray) -> float:
    """
    波峰因数

    Returns:
        波峰因数 (线性)
    """
    rms = np.sqrt(signal_power(signal))
    if rms < 1e-30:
        return 0.0
    return float(np.max(np.abs(signal)) / rms)


__all__ = [
    # 误码率
    'biterr', 'symerr',

    # 数据转换
    'de2bi', 'bi2de', 'hex2bin', 'bin2hex',

    # SNR 转换
    'snr2ebn0', 'ebn0_to_snr', 'esn0_to_ebn0', 'ebn0_to_esn0',

    # 理论 BER
    'berawgn', 'qfunc',

    # 随机数据
    'randint_bits', 'randint_symbols',

    # 功率计算
    'signal_power', 'peak_power', 'papr', 'crest_factor',
]
