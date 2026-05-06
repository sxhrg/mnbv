"""
HaLa 通信系统 - 信道编码模块

提供完整的信道编码与解码：
- 汉明码 (Hamming)
- 卷积码与 Viterbi 解码
- Reed-Solomon 码
- Turbo 码（简化）
- LDPC 码（和积算法）
- CRC 校验
- 交织器 (Interleaver)

纯 Python/NumPy 实现，无外部依赖。
"""

from dataclasses import dataclass
import numpy as np
from typing import Union, Tuple, List, Optional


# ============================================================
#  汉明码 (Hamming Code)
# ============================================================

def hamming_encode(data: np.ndarray, r: int = 3) -> np.ndarray:
    """
    汉明码编码

    Args:
        data: 信息比特，长度 = 2^r - r - 1
        r: 校验位数（r=3 -> (7,4), r=4 -> (15,11)）

    Returns:
        编码后的码字，长度 = 2^r - 1

    Examples:
        >>> codeword = hamming_encode([1, 0, 1, 1], r=3)  # (7,4) 汉明码
    """
    data = np.asarray(data, dtype=int)
    n = 2 ** r - 1  # 码字长度
    k = n - r        # 信息位长度

    if len(data) != k:
        raise ValueError(f"(n={n},k={k}) 汉明码需要 {k} 位信息，得到 {len(data)}")

    # 构建生成矩阵 G = [I_k | P]
    H = _hamming_parity_check(r)
    # H = [P^T | I_r]，所以 P^T = H[:, :k]
    P = H[:, :k].T  # k x r
    G = np.hstack([np.eye(k, dtype=int), P])

    codeword = (data @ G) % 2
    return codeword.astype(int)


def hamming_decode(codeword: np.ndarray, r: int = 3) -> np.ndarray:
    """
    汉明码解码（单比特纠错）

    Args:
        codeword: 接收的码字，长度 = 2^r - 1
        r: 校验位数

    Returns:
        解码后的信息比特

    Examples:
        >>> decoded = hamming_decode(received, r=3)
    """
    codeword = np.asarray(codeword, dtype=int)
    n = 2 ** r - 1
    k = n - r

    H = _hamming_parity_check(r)

    # 计算伴随式
    syndrome = (H @ codeword) % 2
    syndrome_val = 0
    for i in range(r):
        syndrome_val += syndrome[i] * (2 ** i)

    # 纠错
    corrected = codeword.copy()
    if syndrome_val > 0 and syndrome_val <= n:
        corrected[syndrome_val - 1] ^= 1

    return corrected[:k]


def _hamming_parity_check(r: int) -> np.ndarray:
    """构建汉明码校验矩阵 H (r x n)"""
    n = 2 ** r - 1
    H = np.zeros((r, n), dtype=int)
    for j in range(1, n + 1):
        for i in range(r):
            H[i, j - 1] = (j >> i) & 1
    return H


# ============================================================
#  卷积码
# ============================================================

def convenc(data: np.ndarray, trellis: dict) -> np.ndarray:
    """
    卷积编码

    Args:
        data: 输入比特序列
        trellis: 网格结构字典:
            - k: 输入比特数 (默认 1)
            - n: 输出比特数 (默认 2)
            - K: 约束长度 (默认 3)
            - generators: 生成多项式（八进制）

    Returns:
        编码后的比特序列

    Examples:
        >>> trellis = {'k': 1, 'n': 2, 'K': 3, 'generators': [7, 5]}
        >>> encoded = convenc([1, 0, 1, 1], trellis)
    """
    data = np.asarray(data, dtype=int)
    K = trellis.get('K', 3)
    generators = trellis.get('generators', [7, 5])
    m = K - 1

    register = np.zeros(K, dtype=int)
    output = []

    for bit in data:
        # 移位寄存器
        register = np.concatenate([[bit], register[:-1]])

        for gen in generators:
            gen_bits = _oct_to_bin(gen, K)
            out_bit = int(np.sum(register * gen_bits) % 2)
            output.append(out_bit)

    return np.array(output, dtype=int)


def _oct_to_bin(oct_val: int, length: int) -> np.ndarray:
    """八进制转二进制数组"""
    bin_str = bin(int(str(oct_val), 8))[2:]
    bin_str = bin_str.zfill(length)
    return np.array([int(b) for b in bin_str], dtype=int)


def vitdec(encoded: np.ndarray, trellis: dict,
           tblen: int = None, mode: str = 'hard') -> np.ndarray:
    """
    Viterbi 解码

    Args:
        encoded: 编码后的比特/软值
        trellis: 网格结构
        tblen: 回溯长度
        mode: 'hard' 硬判决, 'soft' 软判决

    Returns:
        解码后的比特序列
    """
    encoded = np.asarray(encoded, dtype=float)
    n = trellis.get('n', 2)
    K = trellis.get('K', 3)
    generators = trellis.get('generators', [7, 5])
    m = K - 1
    n_states = 2 ** m

    if tblen is None:
        tblen = 5 * K

    next_state, output_table = _build_trellis(n_states, generators, K)

    n_symbols = len(encoded) // n
    received = encoded[:n_symbols * n].reshape(n_symbols, n)

    # 初始化
    path_metric = np.full(n_states, np.inf)
    path_metric[0] = 0
    survivor_paths = np.zeros((n_symbols + 1, n_states), dtype=int)

    # 前向遍历
    for t in range(n_symbols):
        new_metric = np.full(n_states, np.inf)

        for state in range(n_states):
            if path_metric[state] == np.inf:
                continue

            for input_bit in range(2):
                next_s = next_state[state, input_bit]
                expected = output_table[state, input_bit]

                if mode == 'hard':
                    branch_metric = np.sum(received[t] != expected)
                else:
                    branch_metric = np.sum((received[t] - (1 - 2.0 * expected)) ** 2)

                total_metric = path_metric[state] + branch_metric

                if total_metric < new_metric[next_s]:
                    new_metric[next_s] = total_metric
                    survivor_paths[t + 1, next_s] = state

        path_metric = new_metric

    # 回溯
    decoded = np.zeros(n_symbols, dtype=int)
    state = np.argmin(path_metric)

    for t in range(n_symbols - 1, -1, -1):
        prev_state = survivor_paths[t + 1, state]
        for input_bit in range(2):
            if next_state[prev_state, input_bit] == state:
                decoded[t] = input_bit
                break
        state = prev_state

    return decoded


def _build_trellis(n_states: int, generators: list, K: int) -> Tuple[np.ndarray, np.ndarray]:
    """构建网格状态转移表"""
    n = len(generators)
    m = K - 1

    next_state = np.zeros((n_states, 2), dtype=int)
    output_table = np.zeros((n_states, 2, n), dtype=int)

    for state in range(n_states):
        # Keep the state bit order aligned with convenc(), where the most recent
        # memory element is closest to the current input bit in the register.
        state_bits = [(state >> (m - bit_index - 1)) & 1 for bit_index in range(m)]

        for input_bit in range(2):
            next_s = (input_bit << (m - 1)) | (state >> 1)
            next_state[state, input_bit] = next_s

            reg = [input_bit] + state_bits
            for j, gen in enumerate(generators):
                gen_bits = _oct_to_bin(gen, K)
                output_table[state, input_bit, j] = int(
                    sum(reg[i] * gen_bits[i] for i in range(K)) % 2
                )

    return next_state, output_table


# ============================================================
#  CRC 校验
# ============================================================

def crc_generate(data: np.ndarray, poly: Union[int, List[int]]) -> np.ndarray:
    """
    生成 CRC 校验码

    Args:
        data: 输入数据比特
        poly: CRC 多项式（整数或比特列表）

    Returns:
        附加 CRC 后的数据

    Examples:
        >>> encoded = crc_generate(data, 0x107)  # CRC-8
    """
    data = np.asarray(data, dtype=int)
    poly_bits = _poly_to_bits(poly)
    crc_len = len(poly_bits) - 1

    padded = np.concatenate([data, np.zeros(crc_len, dtype=int)])

    for i in range(len(data)):
        if padded[i] == 1:
            for j in range(len(poly_bits)):
                padded[i + j] ^= poly_bits[j]

    crc = padded[-crc_len:]
    return np.concatenate([data, crc])


def crc_check(data: np.ndarray, poly: Union[int, List[int]]) -> bool:
    """
    CRC 校验

    Args:
        data: 带 CRC 的数据
        poly: CRC 多项式

    Returns:
        True 表示无错误
    """
    data = np.asarray(data, dtype=int)
    poly_bits = _poly_to_bits(poly)

    remainder = data.copy()
    for i in range(len(data) - len(poly_bits) + 1):
        if remainder[i] == 1:
            for j in range(len(poly_bits)):
                remainder[i + j] ^= poly_bits[j]

    return int(np.sum(remainder)) == 0


def _poly_to_bits(poly) -> list:
    """多项式转比特列表"""
    if isinstance(poly, int):
        bits = []
        p = poly
        while p:
            bits.insert(0, p & 1)
            p >>= 1
        return bits
    return list(poly)


# ============================================================
#  Reed-Solomon 码
# ============================================================

# GF(2^8) 运算
_GF_PRIMITIVE = 0x11D


def _gf_add(a: int, b: int) -> int:
    return a ^ b


def _gf_mul(a: int, b: int) -> int:
    result = 0
    while b:
        if b & 1:
            result ^= a
        a <<= 1
        if a & 0x100:
            a ^= _GF_PRIMITIVE
        b >>= 1
    return result


def _gf_pow(base: int, exp: int) -> int:
    result = 1
    for _ in range(exp):
        result = _gf_mul(result, base)
    return result


def _gf_inv(a: int) -> int:
    """GF(2^8) 乘法逆元"""
    if a == 0:
        raise ValueError("0 没有乘法逆元")
    return _gf_pow(a, 254)  # a^(2^8-2) = a^(-1) in GF(2^8)


def rs_encode(data: np.ndarray, n: int, k: int) -> np.ndarray:
    """
    Reed-Solomon 编码

    Args:
        data: k 个符号的信息 (0~255)
        n: 码字长度
        k: 信息长度

    Returns:
        n 个符号的码字
    """
    data = np.asarray(data, dtype=int)
    g = _rs_generator_poly(n - k)

    parity_len = n - k
    remainder = np.concatenate([data.copy(), np.zeros(parity_len, dtype=int)])

    for i in range(k):
        coef = remainder[i]
        if coef != 0:
            for j in range(len(g)):
                remainder[i + j] = _gf_add(remainder[i + j], _gf_mul(coef, g[j]))

    encoded = np.zeros(n, dtype=int)
    encoded[:k] = data
    encoded[k:] = remainder[k:]
    return encoded


def rs_decode(codeword: np.ndarray, n: int, k: int) -> np.ndarray:
    """
    Reed-Solomon 解码

    使用伴随式检测 + Peterson-Gorenstein-Zierler 算法纠错。
    简化实现：仅纠正单符号错误，多符号错误返回原始信息。

    Args:
        codeword: 接收的码字
        n, k: RS 参数

    Returns:
        解码后的信息符号
    """
    codeword = np.asarray(codeword, dtype=int)
    t = (n - k) // 2

    # 计算伴随式
    syndromes = np.zeros(2 * t, dtype=int)
    has_error = False
    for i in range(2 * t):
        s = 0
        alpha_i = _gf_pow(2, i + 1)
        power = 1
        for j in range(n):
            s = _gf_add(s, _gf_mul(codeword[j], power))
            power = _gf_mul(power, alpha_i)
        syndromes[i] = s
        if s != 0:
            has_error = True

    if not has_error:
        return codeword[:k]

    # 单符号纠错
    if syndromes[0] != 0 and syndromes[1] != 0:
        # 错误位置: S2/S1
        error_loc_inv = _gf_mul(syndromes[1], _gf_inv(syndromes[0]))
        # 查找位置
        corrected = codeword.copy()
        alpha = _gf_pow(2, 1)
        power = 1
        for j in range(n):
            if power == error_loc_inv:
                error_val = syndromes[0]
                corrected[j] = _gf_add(corrected[j], error_val)
                return corrected[:k]
            power = _gf_mul(power, alpha)

    return codeword[:k]


def _rs_generator_poly(n_parity: int) -> np.ndarray:
    """生成 RS 生成多项式"""
    g = np.array([1], dtype=int)
    for i in range(n_parity):
        root = _gf_pow(2, i)
        new_g = np.zeros(len(g) + 1, dtype=int)
        for j in range(len(g)):
            new_g[j] = _gf_add(new_g[j], g[j])
            new_g[j + 1] = _gf_add(new_g[j + 1], _gf_mul(g[j], root))
        g = new_g
    return g


# ============================================================
#  Turbo 码（简化实现）
# ============================================================

def turbo_encode(data: np.ndarray, trellis: dict = None,
                 interleaver: np.ndarray = None) -> np.ndarray:
    """
    Turbo 编码（并行级联卷积码）

    Args:
        data: 信息比特
        trellis: 分量编码器的网格结构（默认 rate-1/2, K=3）
        interleaver: 交织器排列（None 则随机生成）

    Returns:
        编码后的比特 [systematic, parity1, parity2] 交替排列
        码率约 1/3
    """
    data = np.asarray(data, dtype=int)
    n = len(data)

    if trellis is None:
        trellis = {'k': 1, 'n': 2, 'K': 3, 'generators': [7, 5]}

    if interleaver is None:
        interleaver = np.random.permutation(n)

    # 编码器 1: 系统 + 校验
    encoded1 = convenc(data, trellis)
    parity1 = encoded1[1::2]  # 取校验位

    # 交织后编码器 2
    data_interleaved = data[interleaver]
    encoded2 = convenc(data_interleaved, trellis)
    parity2 = encoded2[1::2]

    # 输出: [d0, p1_0, p2_0, d1, p1_1, p2_1, ...]
    output = np.zeros(3 * n, dtype=int)
    output[0::3] = data
    output[1::3] = parity1[:n]
    output[2::3] = parity2[:n]

    return output


def turbo_decode(received: np.ndarray, trellis: dict = None,
                 interleaver: np.ndarray = None,
                 n_iterations: int = 6) -> np.ndarray:
    """
    Turbo 解码（迭代 MAP/SOVA 简化版）

    Args:
        received: 接收的软值（LLR 或软比特）
        trellis: 分量解码器网格
        interleaver: 交织器排列
        n_iterations: 迭代次数

    Returns:
        解码后的硬判决比特
    """
    received = np.asarray(received, dtype=float)
    n = len(received) // 3

    if trellis is None:
        trellis = {'k': 1, 'n': 2, 'K': 3, 'generators': [7, 5]}

    if interleaver is None:
        interleaver = np.arange(n)

    deinterleaver = np.argsort(interleaver)

    # 分离系统位和校验位
    systematic = received[0::3]
    parity1 = received[1::3]
    parity2 = received[2::3]

    # 初始外信息
    extrinsic = np.zeros(n)

    for iteration in range(n_iterations):
        # 解码器 1
        input1 = np.zeros(2 * n)
        input1[0::2] = systematic + extrinsic
        input1[1::2] = parity1
        llr1 = _sova_decode(input1, trellis)
        extrinsic1 = llr1 - systematic - extrinsic

        # 交织
        extrinsic1_interleaved = extrinsic1[interleaver]
        systematic_interleaved = systematic[interleaver]

        # 解码器 2
        input2 = np.zeros(2 * n)
        input2[0::2] = systematic_interleaved + extrinsic1_interleaved
        input2[1::2] = parity2
        llr2 = _sova_decode(input2, trellis)
        extrinsic2 = llr2 - systematic_interleaved - extrinsic1_interleaved

        # 解交织
        extrinsic = extrinsic2[deinterleaver]

    # 最终判决
    final_llr = systematic + extrinsic
    return (final_llr < 0).astype(int)


def _sova_decode(received: np.ndarray, trellis: dict) -> np.ndarray:
    """简化 SOVA 解码器（返回 LLR）"""
    n_out = trellis.get('n', 2)
    K = trellis.get('K', 3)
    m = K - 1
    n_states = 2 ** m
    generators = trellis.get('generators', [7, 5])

    next_state, output_table = _build_trellis(n_states, generators, K)

    n_symbols = len(received) // n_out
    received_reshaped = received[:n_symbols * n_out].reshape(n_symbols, n_out)

    # Viterbi 前向
    path_metric = np.full(n_states, -np.inf)
    path_metric[0] = 0
    survivor = np.zeros((n_symbols + 1, n_states), dtype=int)
    decisions = np.zeros((n_symbols + 1, n_states), dtype=int)

    for t in range(n_symbols):
        new_metric = np.full(n_states, -np.inf)
        for state in range(n_states):
            if path_metric[state] == -np.inf:
                continue
            for input_bit in range(2):
                ns = next_state[state, input_bit]
                expected = 1 - 2.0 * output_table[state, input_bit]
                bm = np.sum(received_reshaped[t] * expected)
                total = path_metric[state] + bm
                if total > new_metric[ns]:
                    new_metric[ns] = total
                    survivor[t + 1, ns] = state
                    decisions[t + 1, ns] = input_bit
        path_metric = new_metric

    # 回溯
    state = np.argmax(path_metric)
    llr = np.zeros(n_symbols)
    for t in range(n_symbols - 1, -1, -1):
        llr[t] = 1 - 2.0 * decisions[t + 1, state]
        state = survivor[t + 1, state]

    return llr


# ============================================================
#  LDPC 码
# ============================================================

def ldpc_encode(data: np.ndarray, H: np.ndarray) -> np.ndarray:
    """
    LDPC 编码

    Args:
        data: 信息比特
        H: 校验矩阵 (m x n)

    Returns:
        编码后的码字
    """
    data = np.asarray(data, dtype=int)
    H = np.asarray(H, dtype=int)
    m, n = H.shape
    k = n - m

    codeword = np.zeros(n, dtype=int)
    codeword[:k] = data[:k]

    for i in range(m):
        parity = 0
        for j in range(k):
            if H[i, j] == 1:
                parity ^= data[j]
        codeword[k + i] = parity

    return codeword


def ldpc_decode(received: np.ndarray, H: np.ndarray,
                max_iter: int = 50) -> np.ndarray:
    """
    LDPC 解码（和积算法 / Belief Propagation）

    Args:
        received: 接收的 LLR 值
        H: 校验矩阵
        max_iter: 最大迭代次数

    Returns:
        解码后的比特
    """
    received = np.asarray(received, dtype=float)
    H = np.asarray(H, dtype=int)
    m, n = H.shape

    L_ch = received.copy()
    L_vc = np.zeros((m, n))
    L_cv = np.zeros((m, n))

    # 初始化
    for i in range(m):
        for j in range(n):
            if H[i, j] == 1:
                L_vc[i, j] = L_ch[j]

    for iteration in range(max_iter):
        # 校验节点更新
        for i in range(m):
            check_nodes = np.where(H[i, :] == 1)[0]
            for j in check_nodes:
                product = 1.0
                for jj in check_nodes:
                    if jj != j:
                        val = np.tanh(L_vc[i, jj] / 2)
                        product *= np.clip(val, -0.9999, 0.9999)
                L_cv[i, j] = 2 * np.arctanh(np.clip(product, -0.9999, 0.9999))

        # 变量节点更新
        L_total = L_ch.copy()
        for j in range(n):
            check_nodes = np.where(H[:, j] == 1)[0]
            L_total[j] += np.sum(L_cv[check_nodes, j])

        for i in range(m):
            for j in range(n):
                if H[i, j] == 1:
                    L_vc[i, j] = L_total[j] - L_cv[i, j]

        # 硬判决 + 校验
        decoded = (L_total < 0).astype(int)
        syndrome = (H @ decoded) % 2
        if np.sum(syndrome) == 0:
            return decoded

    return (L_total < 0).astype(int)


def make_ldpc_matrix(n: int, rate: float,
                     column_weight: int = 3) -> np.ndarray:
    """
    生成随机正则 LDPC 校验矩阵

    Args:
        n: 码字长度
        rate: 码率
        column_weight: 列重

    Returns:
        校验矩阵 H
    """
    m = int(n * (1 - rate))
    H = np.zeros((m, n), dtype=int)

    for j in range(n):
        rows = np.random.choice(m, min(column_weight, m), replace=False)
        H[rows, j] = 1

    return H


# ============================================================
#  交织器
# ============================================================

def interleave(data: np.ndarray, pattern: np.ndarray = None,
               method: str = 'random', rows: int = None,
               cols: int = None) -> Tuple[np.ndarray, np.ndarray]:
    """
    比特交织

    Args:
        data: 输入比特序列
        pattern: 交织排列（None 则自动生成）
        method: 'random' 随机, 'block' 块交织
        rows: 块交织行数
        cols: 块交织列数

    Returns:
        (interleaved_data, pattern)
    """
    data = np.asarray(data)
    n = len(data)

    if pattern is not None:
        return data[pattern], pattern

    if method == 'random':
        pattern = np.random.permutation(n)
        return data[pattern], pattern

    elif method == 'block':
        if rows is None or cols is None:
            cols = int(np.ceil(np.sqrt(n)))
            rows = int(np.ceil(n / cols))

        # 填充
        padded = np.zeros(rows * cols, dtype=data.dtype)
        padded[:n] = data

        # 按行写入，按列读出
        matrix = padded.reshape(rows, cols)
        interleaved = matrix.T.flatten()[:n]

        # 构建 pattern
        pattern = np.arange(rows * cols).reshape(rows, cols).T.flatten()[:n]
        return interleaved, pattern

    else:
        raise ValueError(f"未知交织方法: {method}")


def deinterleave(data: np.ndarray, pattern: np.ndarray) -> np.ndarray:
    """
    解交织

    Args:
        data: 交织后的数据
        pattern: 交织排列

    Returns:
        解交织后的数据
    """
    data = np.asarray(data)
    output = np.zeros_like(data)
    output[pattern[:len(data)]] = data
    return output


# ============================================================
#  Polar 码
# ============================================================

def polar_encode(data: np.ndarray, N: int, K: int,
                 frozen_bits: np.ndarray = None) -> np.ndarray:
    """
    Polar 码编码

    Args:
        data: K 位信息比特
        N: 码字长度（必须为 2 的幂）
        K: 信息位长度
        frozen_bits: 冻结位索引（None 则自动选择）

    Returns:
        编码后的码字（N 位）

    Examples:
        >>> codeword = polar_encode(data_bits, N=256, K=128)
    """
    data = np.asarray(data, dtype=int).flatten()
    n = int(np.log2(N)) if N > 0 else -1
    if N <= 0 or 2 ** n != N:
        raise ValueError("N must be a positive power of 2")
    if K <= 0 or K > N:
        raise ValueError("K must satisfy 0 < K <= N")
    if data.size < K:
        raise ValueError("data must contain at least K bits")

    if frozen_bits is None:
        frozen_bits = _polar_frozen_bits(N, K)
    else:
        frozen_bits = _polar_validate_frozen_bits(frozen_bits, N, K)

    info_bits = np.setdiff1d(np.arange(N), frozen_bits)
    if info_bits.size < K:
        raise ValueError("frozen_bits leave fewer than K information positions")

    # 构建输入向量
    u = np.zeros(N, dtype=int)
    u[info_bits[:K]] = data[:K]

    # 编码: x = u * F^{⊗n}
    x = u.copy()
    for i in range(n):
        step = 2 ** (i + 1)
        half = step // 2
        for j in range(0, N, step):
            for k in range(half):
                x[j + k] = (x[j + k] + x[j + k + half]) % 2

    return x


def polar_decode(llr: np.ndarray, N: int, K: int,
                 frozen_bits: np.ndarray = None,
                 method: str = 'sc',
                 list_size: int = 8) -> np.ndarray:
    """
    Polar 码解码

    Args:
        llr: 接收的对数似然比 (N,)
        N: 码字长度
        K: 信息位长度
        frozen_bits: 冻结位索引
        method: 'sc' 逐次消除, 'scl' 列表逐次消除
        list_size: SCL 解码路径列表大小

    Returns:
        解码后的信息比特 (K,)

    Examples:
        >>> decoded = polar_decode(channel_llr, N=256, K=128)
    """
    llr = np.asarray(llr, dtype=float).flatten()
    n = int(np.log2(N)) if N > 0 else -1
    if N <= 0 or 2 ** n != N:
        raise ValueError("N must be a positive power of 2")
    if K <= 0 or K > N:
        raise ValueError("K must satisfy 0 < K <= N")
    if llr.size != N:
        raise ValueError("llr must contain exactly N values")

    if frozen_bits is None:
        frozen_bits = _polar_frozen_bits(N, K)
    else:
        frozen_bits = _polar_validate_frozen_bits(frozen_bits, N, K)

    frozen_set = set(frozen_bits)
    info_bits = np.setdiff1d(np.arange(N), frozen_bits)
    if info_bits.size < K:
        raise ValueError("frozen_bits leave fewer than K information positions")

    if method == 'sc':
        decoded_u = _polar_sc_decode(llr, N, n, frozen_set)
    elif method == 'scl':
        decoded_u = _polar_scl_decode(llr, N, n, frozen_set, list_size=list_size)
    else:
        raise ValueError("method must be 'sc' or 'scl'")

    return decoded_u[info_bits[:K]]


def _polar_frozen_bits(N: int, K: int, design_snr_db: float = 0.0) -> np.ndarray:
    """
    选择冻结位（基于巴氏参数 / 信道可靠性排序）

    简化实现：使用比特反转排序近似。
    """
    n = int(np.log2(N))

    # 计算各子信道可靠性（Bhattacharyya 参数近似）
    reliability = np.zeros(N)
    snr = 10 ** (design_snr_db / 10)

    # 初始化
    z = np.exp(-snr)

    channels = np.array([z])
    for i in range(n):
        new_channels = np.zeros(2 * len(channels))
        for j in range(len(channels)):
            # 差信道
            new_channels[2 * j] = 2 * channels[j] - channels[j] ** 2
            # 好信道
            new_channels[2 * j + 1] = channels[j] ** 2
        channels = np.clip(new_channels, 0, 1)

    reliability = channels

    # 选择可靠性最差的 N-K 个作为冻结位
    frozen = np.argsort(reliability)[::-1][:N - K]
    return np.sort(frozen)


def _polar_sc_decode(llr, N, n, frozen_set):
    """逐次消除 (SC) 解码"""
    # 简化的递归 SC 解码
    L = np.zeros((n + 1, N))
    L[n, :] = llr

    u_hat = np.zeros(N, dtype=int)

    for i in range(N):
        # 计算第 i 个比特的 LLR
        _sc_update_llr(L, n, i, N)

        if i in frozen_set:
            u_hat[i] = 0
        else:
            u_hat[i] = 0 if L[0, i] >= 0 else 1

        # 部分和更新
        _sc_update_partial_sums(L, u_hat, n, i, N)

    return u_hat


def _sc_update_llr(L, n, bit_idx, N):
    """SC 解码 LLR 更新（简化版）"""
    for s in range(n - 1, -1, -1):
        step = 2 ** s
        block = bit_idx // step
        pos = bit_idx % step

        if block % 2 == 0:
            # f 函数: sign(a)*sign(b)*min(|a|,|b|)
            idx1 = block * step + pos
            idx2 = (block + 1) * step + pos
            if idx1 < N and idx2 < N:
                a = L[s + 1, idx1]
                b = L[s + 1, idx2]
                L[s, bit_idx] = np.sign(a) * np.sign(b) * min(abs(a), abs(b))
        else:
            idx1 = (block - 1) * step + pos
            idx2 = block * step + pos
            if idx1 < N and idx2 < N:
                a = L[s + 1, idx1]
                b = L[s + 1, idx2]
                # g 函数
                u_partial = 0  # 简化
                L[s, bit_idx] = b + (1 - 2 * u_partial) * a


def _sc_update_partial_sums(L, u_hat, n, bit_idx, N):
    """SC 解码部分和更新"""
    pass  # 简化实现中省略


def _polar_scl_decode(llr, N, n, frozen_set, list_size=8):
    """列表逐次消除 (SCL) 解码。"""
    if int(list_size) <= 0:
        raise ValueError("list_size must be a positive integer")

    candidates = _polar_scl_decode_node(
        np.asarray(llr, dtype=float),
        0,
        frozen_set,
        int(list_size),
    )
    return candidates[0].u_hat


# ============================================================
#  BCH 码
# ============================================================

def bch_encode(data: np.ndarray, n: int, k: int, t: int = None) -> np.ndarray:
    """
    BCH 编码

    Args:
        data: k 位信息比特
        n: 码字长度 (2^m - 1)
        k: 信息位长度
        t: 纠错能力（None 则自动计算）

    Returns:
        编码后的码字 (n 位)

    Examples:
        >>> codeword = bch_encode(data, n=15, k=7, t=2)
    """
    data = np.asarray(data, dtype=int)

    # 获取生成多项式
    g = _bch_generator_poly(n, k)
    r = len(g) - 1  # 校验位数

    # 系统编码: x^r * m(x) + rem
    padded = np.concatenate([data[:k], np.zeros(r, dtype=int)])

    # 多项式除法求余数
    remainder = padded.copy()
    for i in range(k):
        if remainder[i] == 1:
            for j in range(len(g)):
                if i + j < len(remainder):
                    remainder[i + j] ^= g[j]

    # 码字 = 信息位 + 校验位
    codeword = np.zeros(n, dtype=int)
    codeword[:k] = data[:k]
    codeword[k:k + r] = remainder[k:k + r]

    return codeword


def bch_decode(codeword: np.ndarray, n: int, k: int, t: int = None) -> np.ndarray:
    """
    BCH 解码

    简化实现：使用伴随式 + Peterson 算法纠正少量错误。

    Args:
        codeword: 接收的码字
        n: 码字长度
        k: 信息位长度
        t: 纠错能力

    Returns:
        解码后的信息比特 (k 位)
    """
    codeword = np.asarray(codeword, dtype=int)

    if t is None:
        t = (n - k) // _bch_m(n)

    m = _bch_m(n)

    # 计算伴随式
    syndromes = np.zeros(2 * t, dtype=int)
    has_error = False

    for i in range(2 * t):
        alpha_power = i + 1
        s = 0
        for j in range(n):
            if codeword[j] == 1:
                s ^= _gf2m_pow(2, (j * alpha_power) % n, m)
        syndromes[i] = s
        if s != 0:
            has_error = True

    if not has_error:
        return codeword[:k]

    # 单比特纠错
    if syndromes[0] != 0:
        corrected = codeword.copy()
        # 查找错误位置
        for j in range(n):
            if _gf2m_pow(2, j, m) == syndromes[0]:
                corrected[j] ^= 1
                return corrected[:k]

    return codeword[:k]


def _bch_m(n):
    """从码字长度推断 GF(2^m) 的 m"""
    m = 1
    while (2 ** m - 1) < n:
        m += 1
    return m


def _bch_generator_poly(n, k):
    """
    BCH 生成多项式（简化：使用已知的标准多项式）
    """
    # 常用 BCH 码的生成多项式
    known = {
        (7, 4): [1, 0, 1, 1],      # BCH(7,4,1)
        (15, 7): [1, 1, 1, 0, 1, 0, 0, 0, 1],  # BCH(15,7,2)
        (15, 11): [1, 0, 0, 1, 1],  # BCH(15,11,1)
        (15, 5): [1, 0, 1, 0, 0, 1, 1, 0, 1, 1, 1],  # BCH(15,5,3)
        (31, 21): [1, 0, 0, 1, 0, 1, 0, 0, 1, 1, 1],  # BCH(31,21,2)
        (31, 16): [1, 1, 0, 0, 1, 0, 1, 1, 1, 0, 0, 1, 0, 0, 0, 1],
        (63, 51): [1, 0, 0, 0, 0, 1, 1, 0, 1, 0, 1, 1, 1],
    }

    key = (n, k)
    if key in known:
        return np.array(known[key], dtype=int)

    # 回退：构造简单的生成多项式
    r = n - k
    g = np.zeros(r + 1, dtype=int)
    g[0] = 1
    g[-1] = 1
    if r > 1:
        g[1] = 1
    return g


def _gf2m_pow(base, exp, m):
    """GF(2^m) 中的幂运算（简化）"""
    # 使用原始多项式的查找表
    primitives = {
        3: 0b1011,
        4: 0b10011,
        5: 0b100101,
        6: 0b1000011,
    }
    prim = primitives.get(m, (1 << m) | 0b11)

    result = 1
    b = base
    e = exp
    while e > 0:
        if e & 1:
            result = _gf2m_mul(result, b, prim, m)
        b = _gf2m_mul(b, b, prim, m)
        e >>= 1
    return result


def _gf2m_mul(a, b, prim, m):
    """GF(2^m) 乘法"""
    result = 0
    while b:
        if b & 1:
            result ^= a
        a <<= 1
        if a & (1 << m):
            a ^= prim
        b >>= 1
    return result


# ============================================================
#  重复码 (Repetition Code)
# ============================================================

def repetition_encode(data: np.ndarray, n: int) -> np.ndarray:
    """
    重复码编码

    Args:
        data: 单比特或比特序列
        n: 重复次数

    Returns:
        编码后的比特
    """
    data = np.asarray(data, dtype=int)
    return np.repeat(data, n)


def repetition_decode(codeword: np.ndarray, n: int) -> np.ndarray:
    """
    重复码解码（多数判决）

    Args:
        codeword: 接收的比特
        n: 重复次数

    Returns:
        解码后的比特
    """
    codeword = np.asarray(codeword, dtype=int)
    n_bits = len(codeword) // n
    decoded = np.zeros(n_bits, dtype=int)
    for i in range(n_bits):
        block = codeword[i * n:(i + 1) * n]
        decoded[i] = 1 if np.sum(block) > n / 2 else 0
    return decoded


# ============================================================
#  奇偶校验码
# ============================================================

def parity_encode(data: np.ndarray, parity_type: str = 'even') -> np.ndarray:
    """
    奇偶校验编码

    Args:
        data: 信息比特
        parity_type: 'even' 偶校验, 'odd' 奇校验

    Returns:
        附加校验位后的码字
    """
    data = np.asarray(data, dtype=int)
    parity = np.sum(data) % 2
    if parity_type == 'odd':
        parity = 1 - parity
    return np.concatenate([data, [parity]])


def parity_check(codeword: np.ndarray, parity_type: str = 'even') -> bool:
    """
    奇偶校验检测

    Returns:
        True 表示无错误
    """
    codeword = np.asarray(codeword, dtype=int)
    total = np.sum(codeword) % 2
    if parity_type == 'even':
        return total == 0
    return total == 1


__all__ = [
    # 汉明码
    'hamming_encode', 'hamming_decode',
    # 卷积码
    'convenc', 'vitdec',
    # CRC
    'crc_generate', 'crc_check',
    # RS
    'rs_encode', 'rs_decode',
    # Turbo
    'turbo_encode', 'turbo_decode',
    # LDPC
    'ldpc_encode', 'ldpc_decode', 'make_ldpc_matrix',
    # Polar
    'polar_encode', 'polar_decode',
    # BCH
    'bch_encode', 'bch_decode',
    # 简单码
    'repetition_encode', 'repetition_decode',
    'parity_encode', 'parity_check',
    # 交织
    'interleave', 'deinterleave',
]


def _polar_validate_frozen_bits(frozen_bits: np.ndarray, N: int,
                                K: int) -> np.ndarray:
    """Validate and normalize caller-provided frozen bit indices."""
    frozen_bits = np.asarray(frozen_bits, dtype=int).flatten()
    if frozen_bits.size != N - K:
        raise ValueError("frozen_bits must contain exactly N-K entries")
    if np.any(frozen_bits < 0) or np.any(frozen_bits >= N):
        raise ValueError("frozen_bits must be in the range [0, N)")
    if np.unique(frozen_bits).size != frozen_bits.size:
        raise ValueError("frozen_bits must not contain duplicates")
    return np.sort(frozen_bits)


def _polar_sc_decode(llr, N, n, frozen_set):
    """Successive-cancellation decoder returning source-bit decisions."""
    _, u_hat = _polar_sc_decode_node(np.asarray(llr, dtype=float), 0, frozen_set)
    return u_hat


def _polar_sc_decode_node(alpha: np.ndarray, offset: int,
                          frozen_set: set) -> Tuple[np.ndarray, np.ndarray]:
    """Decode one SC node and return partial sums plus leaf decisions."""
    if alpha.size == 1:
        bit = 0 if offset in frozen_set else int(alpha[0] < 0)
        leaf = np.array([bit], dtype=int)
        return leaf, leaf.copy()

    half = alpha.size // 2
    alpha_left = _polar_f(alpha[:half], alpha[half:])
    beta_left, u_left = _polar_sc_decode_node(alpha_left, offset, frozen_set)

    alpha_right = _polar_g(alpha[:half], alpha[half:], beta_left)
    beta_right, u_right = _polar_sc_decode_node(alpha_right, offset + half, frozen_set)

    beta = np.concatenate([beta_left ^ beta_right, beta_right])
    u_hat = np.concatenate([u_left, u_right])
    return beta, u_hat


def _polar_f(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    """Min-sum approximation of the SC left-branch update."""
    return np.sign(a) * np.sign(b) * np.minimum(np.abs(a), np.abs(b))


def _polar_g(a: np.ndarray, b: np.ndarray, beta: np.ndarray) -> np.ndarray:
    """SC right-branch update using left-branch partial sums."""
    return b + (1 - 2 * beta) * a


@dataclass(frozen=True)
class _PolarPathCandidate:
    metric: float
    beta: np.ndarray
    u_hat: np.ndarray


def _polar_scl_decode_node(alpha: np.ndarray, offset: int, frozen_set: set,
                           list_size: int) -> List[_PolarPathCandidate]:
    """Decode one node with SCL and keep the lowest-metric candidates."""
    alpha = np.asarray(alpha, dtype=float)
    if alpha.size == 1:
        if offset in frozen_set:
            bit = 0
            leaf = np.array([bit], dtype=int)
            return [
                _PolarPathCandidate(
                    metric=_polar_path_metric_increment(float(alpha[0]), bit),
                    beta=leaf,
                    u_hat=leaf.copy(),
                )
            ]

        candidates = []
        for bit in (0, 1):
            leaf = np.array([bit], dtype=int)
            candidates.append(
                _PolarPathCandidate(
                    metric=_polar_path_metric_increment(float(alpha[0]), bit),
                    beta=leaf,
                    u_hat=leaf.copy(),
                )
            )
        return _polar_prune_candidates(candidates, list_size)

    half = alpha.size // 2
    alpha_left = _polar_f(alpha[:half], alpha[half:])
    left_candidates = _polar_scl_decode_node(alpha_left, offset, frozen_set, list_size)

    combined = []
    for left_candidate in left_candidates:
        alpha_right = _polar_g(alpha[:half], alpha[half:], left_candidate.beta)
        right_candidates = _polar_scl_decode_node(
            alpha_right,
            offset + half,
            frozen_set,
            list_size,
        )
        for right_candidate in right_candidates:
            beta = np.concatenate(
                [left_candidate.beta ^ right_candidate.beta, right_candidate.beta]
            )
            u_hat = np.concatenate([left_candidate.u_hat, right_candidate.u_hat])
            combined.append(
                _PolarPathCandidate(
                    metric=left_candidate.metric + right_candidate.metric,
                    beta=beta,
                    u_hat=u_hat,
                )
            )

    return _polar_prune_candidates(combined, list_size)


def _polar_prune_candidates(candidates: List[_PolarPathCandidate],
                            list_size: int) -> List[_PolarPathCandidate]:
    """Keep the lowest-metric SCL paths in a deterministic order."""
    return sorted(candidates, key=lambda item: item.metric)[:list_size]


def _polar_path_metric_increment(llr: float, bit: int) -> float:
    """Negative log-likelihood increment for one bit hypothesis."""
    sign = 1.0 if bit == 0 else -1.0
    return float(np.logaddexp(0.0, -sign * float(llr)))


def _hamming_is_parity_position(position: int) -> bool:
    return position > 0 and (position & (position - 1)) == 0


def hamming_encode(data: np.ndarray, r: int = 3) -> np.ndarray:
    """Encode one systematic Hamming block."""
    data = np.asarray(data, dtype=int).flatten()
    n = 2 ** r - 1
    k = n - r
    if data.size != k:
        raise ValueError(f"(n={n},k={k}) hamming encode expects exactly {k} bits")

    codeword = np.zeros(n, dtype=int)
    data_index = 0
    for position in range(1, n + 1):
        if not _hamming_is_parity_position(position):
            codeword[position - 1] = int(data[data_index])
            data_index += 1

    for parity_index in range(r):
        parity_position = 1 << parity_index
        parity = 0
        for position in range(1, n + 1):
            if position & parity_position:
                parity ^= int(codeword[position - 1])
        codeword[parity_position - 1] = parity

    return codeword.astype(int)


def hamming_decode(codeword: np.ndarray, r: int = 3) -> np.ndarray:
    """Decode one Hamming block and correct one bit if needed."""
    codeword = np.asarray(codeword, dtype=int).flatten()
    n = 2 ** r - 1
    if codeword.size != n:
        raise ValueError(f"(n={n}) hamming decode expects exactly {n} bits")

    H = _hamming_parity_check(r)
    syndrome = (H @ codeword) % 2
    syndrome_value = 0
    for index in range(r):
        syndrome_value += int(syndrome[index]) * (2 ** index)

    corrected = codeword.copy()
    if 0 < syndrome_value <= n:
        corrected[syndrome_value - 1] ^= 1

    decoded = []
    for position in range(1, n + 1):
        if not _hamming_is_parity_position(position):
            decoded.append(int(corrected[position - 1]))
    return np.asarray(decoded, dtype=int)
