"""
HaLa 高维数值积分模块

提供蒙特卡洛积分、稀疏网格积分、自适应高维积分等功能。
"""

from typing import Union, Callable, Tuple, Optional, List, Any
import numpy as np
from hala.numeric.matrix import Matrix, ArrayLike


# ============================================================
# 蒙特卡洛积分
# ============================================================

def mc_quad(
    func: Callable,
    bounds: List[Tuple[float, float]],
    n_samples: int = 100000,
    seed: Optional[int] = None,
) -> Tuple[float, float]:
    """
    蒙特卡洛数值积分

    在高维超矩形区域上使用随机采样估计积分值。

    Args:
        func: 被积函数 f(x)，x 为 ndarray，形状 (d,)
        bounds: 各维度积分区间 [(a1,b1), (a2,b2), ...]
        n_samples: 采样点数量
        seed: 随机种子

    Returns:
        (积分估计值, 标准误差)

    Examples:
        >>> mc_quad(lambda x: x[0]**2 + x[1]**2, [(0,1),(0,1)], n_samples=500000)
    """
    rng = np.random.default_rng(seed)
    d = len(bounds)
    lows = np.array([b[0] for b in bounds])
    highs = np.array([b[1] for b in bounds])
    volume = np.prod(highs - lows)

    samples = rng.uniform(lows, highs, size=(n_samples, d))
    values = np.array([func(s) for s in samples])

    mean_val = np.mean(values)
    std_err = np.std(values, ddof=1) / np.sqrt(n_samples) * volume
    integral = mean_val * volume
    return integral, std_err


def quasi_mc_quad(
    func: Callable,
    bounds: List[Tuple[float, float]],
    n_samples: int = 100000,
    sequence: str = "halton",
) -> Tuple[float, float]:
    """
    准蒙特卡洛积分（低差异序列）

    使用 Halton 或 Sobol 序列进行更均匀的采样。

    Args:
        func: 被积函数 f(x)
        bounds: 各维度积分区间
        n_samples: 采样点数量
        sequence: 'halton' 或 'sobol'

    Returns:
        (积分估计值, 误差估计)
    """
    d = len(bounds)
    lows = np.array([b[0] for b in bounds])
    highs = np.array([b[1] for b in bounds])
    volume = np.prod(highs - lows)

    if sequence == "halton":
        samples = _halton_sequence(n_samples, d)
    elif sequence == "sobol":
        samples = _sobol_sequence(n_samples, d)
    else:
        raise ValueError(f"未知序列类型: {sequence}")

    # 映射到积分区间
    samples = lows + samples * (highs - lows)
    values = np.array([func(s) for s in samples])

    integral = np.mean(values) * volume
    # 准蒙特卡洛误差估计（保守）
    half = n_samples // 2
    est1 = np.mean(values[:half]) * volume
    est2 = np.mean(values[half:]) * volume
    error = abs(est1 - est2)
    return integral, error


def _halton_sequence(n: int, d: int) -> np.ndarray:
    """生成 Halton 低差异序列"""
    primes = _first_primes(d)
    result = np.zeros((n, d))
    for j in range(d):
        base = primes[j]
        for i in range(n):
            f = 1.0
            val = 0.0
            idx = i + 1
            while idx > 0:
                f /= base
                val += f * (idx % base)
                idx //= base
            result[i, j] = val
    return result


def _sobol_sequence(n: int, d: int) -> np.ndarray:
    """生成 Sobol 低差异序列（简化实现）"""
    result = np.zeros((n, d))
    directions = _sobol_direction_numbers(d)
    for j in range(d):
        v = directions[j]
        x = 0
        for i in range(n):
            c = _rightmost_zero_bit(i)
            if c < len(v):
                x ^= v[c]
            result[i, j] = x / (2 ** 32)
    return result


def _rightmost_zero_bit(n: int) -> int:
    """找到最右边的 0 位"""
    i = 0
    while n & 1:
        n >>= 1
        i += 1
    return i


def _sobol_direction_numbers(d: int, bits: int = 32) -> List[List[int]]:
    """生成 Sobol 方向数"""
    directions = []
    for j in range(d):
        v = [0] * bits
        if j == 0:
            for i in range(bits):
                v[i] = 1 << (bits - 1 - i)
        else:
            base = _first_primes(d + 1)[j]
            for i in range(bits):
                v[i] = int((2 ** bits) * _van_der_corput(i + 1, base))
        directions.append(v)
    return directions


def _van_der_corput(n: int, base: int) -> float:
    """Van der Corput 序列"""
    f = 1.0
    val = 0.0
    while n > 0:
        f /= base
        val += f * (n % base)
        n //= base
    return val


def _first_primes(n: int) -> List[int]:
    """返回前 n 个素数"""
    primes = []
    candidate = 2
    while len(primes) < n:
        is_prime = True
        for p in primes:
            if p * p > candidate:
                break
            if candidate % p == 0:
                is_prime = False
                break
        if is_prime:
            primes.append(candidate)
        candidate += 1
    return primes


# ============================================================
# 稀疏网格积分 (Smolyak)
# ============================================================

def sparse_grid_quad(
    func: Callable,
    bounds: List[Tuple[float, float]],
    level: int = 5,
    rule: str = "clenshaw_curtis",
) -> float:
    """
    稀疏网格积分（Smolyak 算法）

    适用于中等维度（d <= 20）的数值积分，比全网格方法效率高得多。

    Args:
        func: 被积函数 f(x)
        bounds: 各维度积分区间
        level: 稀疏网格层级（越高越精确）
        rule: 一维求积规则，'clenshaw_curtis' 或 'gauss_legendre'

    Returns:
        积分近似值

    Examples:
        >>> sparse_grid_quad(lambda x: x[0]*x[1], [(0,1),(0,1)], level=4)
    """
    d = len(bounds)
    lows = np.array([b[0] for b in bounds])
    highs = np.array([b[1] for b in bounds])

    nodes, weights = _smolyak_grid(d, level, rule)

    mapped_nodes = lows + nodes * (highs - lows)
    scale = np.prod(highs - lows)

    result = 0.0
    for i in range(len(weights)):
        result += weights[i] * func(mapped_nodes[i])
    return result * scale


def _smolyak_grid(
    d: int, level: int, rule: str
) -> Tuple[np.ndarray, np.ndarray]:
    """生成 Smolyak 稀疏网格节点和权重"""
    from itertools import product as iter_product

    all_nodes = []
    all_weights = []

    for q in range(max(0, level - d), level):
        for alpha in _multi_indices(d, q + d):
            coeff = (-1) ** (level - 1 - q) * _comb_int(d - 1, level - 1 - q)
            if coeff == 0:
                continue

            dim_nodes = []
            dim_weights = []
            for k in range(d):
                n, w = _1d_rule(alpha[k], rule)
                dim_nodes.append(n)
                dim_weights.append(w)

            for idx in iter_product(*[range(len(dn)) for dn in dim_nodes]):
                node = np.array([dim_nodes[j][idx[j]] for j in range(d)])
                weight = coeff
                for j in range(d):
                    weight *= dim_weights[j][idx[j]]
                all_nodes.append(node)
                all_weights.append(weight)

    if not all_nodes:
        return np.zeros((1, d)), np.ones(1)

    return np.array(all_nodes), np.array(all_weights)


def _multi_indices(d: int, total: int) -> List[Tuple[int, ...]]:
    """生成和为 total 的 d 维多重指标（各分量 >= 1）"""
    if d == 1:
        return [(total,)]
    result = []
    for i in range(1, total - d + 2):
        for rest in _multi_indices(d - 1, total - i):
            result.append((i,) + rest)
    return result


def _comb_int(n: int, k: int) -> int:
    """组合数 C(n, k)"""
    if k < 0 or k > n:
        return 0
    if k == 0 or k == n:
        return 1
    k = min(k, n - k)
    result = 1
    for i in range(k):
        result = result * (n - i) // (i + 1)
    return result


def _1d_rule(
    level: int, rule: str
) -> Tuple[np.ndarray, np.ndarray]:
    """一维求积规则（节点和权重在 [0, 1] 上）"""
    if level <= 0:
        level = 1
    if rule == "clenshaw_curtis":
        return _clenshaw_curtis_rule(level)
    elif rule == "gauss_legendre":
        return _gauss_legendre_rule(level)
    else:
        raise ValueError(f"未知求积规则: {rule}")


def _clenshaw_curtis_rule(level: int) -> Tuple[np.ndarray, np.ndarray]:
    """Clenshaw-Curtis 求积规则，映射到 [0, 1]"""
    if level == 1:
        return np.array([0.5]), np.array([1.0])
    n = 2 ** (level - 1) + 1 if level > 1 else 1
    n = min(n, 65)
    theta = np.pi * np.arange(n) / (n - 1)
    nodes = 0.5 * (1 - np.cos(theta))

    weights = np.zeros(n)
    for i in range(n):
        weights[i] = 1.0
        for k in range(1, (n - 1) // 2 + 1):
            factor = 2.0 if 2 * k < n - 1 else 1.0
            weights[i] -= factor * np.cos(2 * k * theta[i]) / (4 * k * k - 1)
        weights[i] /= (n - 1)
    weights[0] /= 2
    weights[-1] /= 2
    return nodes, weights


def _gauss_legendre_rule(level: int) -> Tuple[np.ndarray, np.ndarray]:
    """Gauss-Legendre 求积规则，映射到 [0, 1]"""
    n = min(level, 30)
    nodes_gl, weights_gl = np.polynomial.legendre.leggauss(n)
    nodes = 0.5 * (nodes_gl + 1)
    weights = 0.5 * weights_gl
    return nodes, weights


# ============================================================
# 自适应高维积分
# ============================================================

def adaptive_nd_quad(
    func: Callable,
    bounds: List[Tuple[float, float]],
    tol: float = 1e-6,
    max_eval: int = 1000000,
    method: str = "adaptive",
) -> Tuple[float, float]:
    """
    自适应高维数值积分

    对高维区域进行递归自适应细分，在误差大的区域加密采样。

    Args:
        func: 被积函数 f(x)
        bounds: 各维度积分区间
        tol: 误差容限
        max_eval: 最大函数求值次数
        method: 'adaptive' 或 'stratified'

    Returns:
        (积分估计值, 误差估计)
    """
    d = len(bounds)
    if d <= 3 and method == "adaptive":
        return _adaptive_subdivision(func, bounds, tol, max_eval)
    else:
        return _stratified_mc(func, bounds, tol, max_eval)


def _adaptive_subdivision(
    func: Callable,
    bounds: List[Tuple[float, float]],
    tol: float,
    max_eval: int,
) -> Tuple[float, float]:
    """自适应细分积分"""
    import heapq

    d = len(bounds)
    n_init = max(100, min(1000, max_eval // 10))

    est, err = mc_quad(func, bounds, n_samples=n_init, seed=42)
    total_eval = n_init

    if err <= tol:
        return est, err

    regions = [(-err, bounds, est, n_init)]

    while total_eval < max_eval and -regions[0][0] > tol / len(regions):
        neg_err, region, region_est, region_n = heapq.heappop(regions)

        widths = [b[1] - b[0] for b in region]
        split_dim = int(np.argmax(widths))
        mid = (region[split_dim][0] + region[split_dim][1]) / 2

        bounds1 = list(region)
        bounds1[split_dim] = (region[split_dim][0], mid)
        bounds2 = list(region)
        bounds2[split_dim] = (mid, region[split_dim][1])

        n_sub = max(50, region_n // 2)
        est1, err1 = mc_quad(func, bounds1, n_samples=n_sub)
        est2, err2 = mc_quad(func, bounds2, n_samples=n_sub)
        total_eval += 2 * n_sub

        heapq.heappush(regions, (-err1, bounds1, est1, n_sub))
        heapq.heappush(regions, (-err2, bounds2, est2, n_sub))

    total_est = sum(r[2] for r in regions)
    total_err = np.sqrt(sum(r[0] ** 2 for r in regions))
    return total_est, total_err


def _stratified_mc(
    func: Callable,
    bounds: List[Tuple[float, float]],
    tol: float,
    max_eval: int,
) -> Tuple[float, float]:
    """分层蒙特卡洛积分"""
    d = len(bounds)
    lows = np.array([b[0] for b in bounds])
    highs = np.array([b[1] for b in bounds])
    volume = np.prod(highs - lows)

    strata_per_dim = max(2, int(round((max_eval / 10) ** (1.0 / d))))
    strata_per_dim = min(strata_per_dim, 10)
    n_strata = strata_per_dim ** d

    samples_per_stratum = max(5, max_eval // n_strata)
    stratum_volume = volume / n_strata

    rng = np.random.default_rng(42)
    total = 0.0
    total_var = 0.0

    from itertools import product as iter_product
    indices = [range(strata_per_dim)] * d
    for idx in iter_product(*indices):
        s_low = lows + np.array(idx) * (highs - lows) / strata_per_dim
        s_high = s_low + (highs - lows) / strata_per_dim
        samples = rng.uniform(s_low, s_high, size=(samples_per_stratum, d))
        values = np.array([func(s) for s in samples])
        total += np.mean(values) * stratum_volume
        total_var += np.var(values, ddof=1) / samples_per_stratum * stratum_volume ** 2

    error = np.sqrt(total_var)
    return total, error


__all__ = [
    "mc_quad",
    "quasi_mc_quad",
    "sparse_grid_quad",
    "adaptive_nd_quad",
]
