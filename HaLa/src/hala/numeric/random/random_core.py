"""
HaLa 随机数与蒙特卡洛核心算法库

完整的随机数生成和蒙特卡洛方法实现，对标 MATLAB 的随机数功能。

功能模块：
- 伪随机数生成器（Mersenne Twister, PCG, Xorshift）
- 准随机序列（Halton, Sobol, Latin Hypercube）
- 随机变量生成（各种分布）
- 蒙特卡洛积分
- 马尔可夫链蒙特卡洛（MCMC）
- Bootstrap 方法

算法参考：
- Knuth (1997): "The Art of Computer Programming, Vol. 2"
- Press et al.: "Numerical Recipes"
- Robert & Casella: "Monte Carlo Statistical Methods"
- Niederreiter: "Random Number Generation and Quasi-Monte Carlo Methods"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Generator
import math


# ==================== 第一部分：伪随机数生成器 ====================

class MersenneTwister:
    """
    Mersenne Twister 伪随机数生成器 (MT19937)

    最广泛使用的伪随机数生成器之一。

    特性：
    - 周期：2^19937 - 1（非常长）
    - 623 维等分布
    - 通过多种统计测试

    算法：
    基于线性递归，使用位操作进行状态转换。

    参考：
    - Matsumoto & Nishimura (1998): "Mersenne Twister: A 623-dimensionally
      equidistributed uniform pseudo-random number generator"

    注意：不适用于密码学应用。
    """

    # MT19937 参数
    N = 624
    M = 397
    MATRIX_A = 0x9908b0df
    UPPER_MASK = 0x80000000
    LOWER_MASK = 0x7fffffff

    def __init__(self, seed: int = None):
        """
        初始化生成器

        Args:
            seed: 随机种子（默认使用系统时间）
        """
        self.mt = [0] * self.N
        self.mti = self.N + 1

        if seed is None:
            import time
            seed = int(time.time() * 1000) & 0xffffffff

        self.seed(seed)

    def seed(self, seed: int):
        """设置种子"""
        self.mt[0] = seed & 0xffffffff
        for i in range(1, self.N):
            self.mt[i] = (1812433253 * (self.mt[i-1] ^ (self.mt[i-1] >> 30)) + i) & 0xffffffff
        self.mti = self.N

    def _generate_numbers(self):
        """生成下一批随机数"""
        mag01 = [0, self.MATRIX_A]

        for i in range(self.N):
            y = (self.mt[i] & self.UPPER_MASK) | (self.mt[(i + 1) % self.N] & self.LOWER_MASK)
            self.mt[i] = self.mt[(i + self.M) % self.N] ^ (y >> 1) ^ mag01[y & 1]

        self.mti = 0

    def random_int32(self) -> int:
        """生成 32 位随机整数"""
        if self.mti >= self.N:
            self._generate_numbers()

        y = self.mt[self.mti]
        self.mti += 1

        # 调和变换（tempering）
        y ^= (y >> 11)
        y ^= (y << 7) & 0x9d2c5680
        y ^= (y << 15) & 0xefc60000
        y ^= (y >> 18)

        return y

    def random(self) -> float:
        """生成 [0, 1) 范围的随机浮点数"""
        return self.random_int32() / 4294967296.0

    def random_array(self, size: int) -> np.ndarray:
        """生成随机数组"""
        return np.array([self.random() for _ in range(size)])


class PCG32:
    """
    PCG (Permuted Congruential Generator)

    现代高质量随机数生成器。

    特性：
    - 比 Mersenne Twister 更快
    - 状态更小（128 位 vs 2.5 KB）
    - 通过更严格的统计测试
    - 支持多个独立流

    算法：
    结合线性同余生成器和置换函数。

    参考：
    - O'Neill (2014): "PCG: A Family of Simple Fast Space-Efficient
      Statistically Good Algorithms for Random Number Generation"
    """

    def __init__(self, seed: int = None, stream: int = 1):
        """
        初始化 PCG32

        Args:
            seed: 随机种子
            stream: 流 ID（不同流产生独立序列）
        """
        if seed is None:
            import time
            seed = int(time.time() * 1000000)

        self.state = 0
        self.inc = (stream << 1) | 1

        # 初始化
        self.random_int32()
        self.state += seed
        self.random_int32()

    def random_int32(self) -> int:
        """生成 32 位随机整数"""
        old_state = self.state

        # 线性同余步骤
        self.state = (old_state * 6364136223846793005 + self.inc) & ((1 << 64) - 1)

        # 置换输出
        xorshifted = (((old_state >> 18) ^ old_state) >> 27) & 0xffffffff
        rot = (old_state >> 59) & 31

        return ((xorshifted >> rot) | (xorshifted << ((-rot) & 31))) & 0xffffffff

    def random(self) -> float:
        """生成 [0, 1) 范围的随机浮点数"""
        return self.random_int32() / 4294967296.0


class Xorshift128:
    """
    Xorshift128+ 随机数生成器

    非常快速的生成器，适合需要大量随机数的应用。

    特性：
    - 极快（每个数只需几个 XOR 和移位）
    - 周期：2^128 - 1
    - 状态小（128 位）

    参考：
    - Marsaglia (2003): "Xorshift RNGs"
    - Vigna (2014): "Further scramblings of Marsaglia's xorshift generators"
    """

    def __init__(self, seed: int = None):
        if seed is None:
            import time
            seed = int(time.time() * 1000000)

        # 初始化状态
        self.s0 = seed & ((1 << 64) - 1)
        self.s1 = (seed * 0x5deece66d + 0xb) & ((1 << 64) - 1)

        if self.s0 == 0 and self.s1 == 0:
            self.s0 = 1

    def random_int64(self) -> int:
        """生成 64 位随机整数"""
        s0 = self.s0
        s1 = self.s1
        result = (s0 + s1) & ((1 << 64) - 1)

        s1 ^= s0
        self.s0 = (((s0 << 55) | (s0 >> 9)) ^ s1 ^ (s1 << 14)) & ((1 << 64) - 1)
        self.s1 = ((s1 << 36) | (s1 >> 28)) & ((1 << 64) - 1)

        return result

    def random(self) -> float:
        """生成 [0, 1) 范围的随机浮点数"""
        return (self.random_int64() >> 11) / 9007199254740992.0


# 默认生成器
_default_rng = MersenneTwister()


def seed(s: int):
    """设置全局随机种子"""
    global _default_rng
    _default_rng.seed(s)


def rand(*shape) -> Union[float, np.ndarray]:
    """
    生成 [0, 1) 均匀分布随机数

    Args:
        *shape: 输出形状

    Returns:
        随机数或随机数组

    Examples:
        >>> rand()  # 单个随机数
        0.5488135039273248
        >>> rand(3)  # 3 个随机数
        array([0.7151, 0.6027, 0.5448])
        >>> rand(2, 3)  # 2x3 矩阵
    """
    if len(shape) == 0:
        return _default_rng.random()
    elif len(shape) == 1:
        return _default_rng.random_array(shape[0])
    else:
        total = 1
        for s in shape:
            total *= s
        return _default_rng.random_array(total).reshape(shape)


def randn(*shape) -> Union[float, np.ndarray]:
    """
    生成标准正态分布随机数

    使用 Box-Muller 变换。

    Args:
        *shape: 输出形状

    Returns:
        正态分布随机数
    """
    def _randn_pair():
        # Box-Muller 变换
        u1 = _default_rng.random()
        u2 = _default_rng.random()
        while u1 == 0:
            u1 = _default_rng.random()

        r = math.sqrt(-2 * math.log(u1))
        theta = 2 * math.pi * u2
        return r * math.cos(theta), r * math.sin(theta)

    if len(shape) == 0:
        return _randn_pair()[0]
    else:
        total = 1
        for s in shape:
            total *= s

        result = []
        for _ in range((total + 1) // 2):
            z1, z2 = _randn_pair()
            result.extend([z1, z2])

        return np.array(result[:total]).reshape(shape) if len(shape) > 1 else np.array(result[:total])


def randint(low: int, high: int = None, size: int = None) -> Union[int, np.ndarray]:
    """
    生成随机整数

    Args:
        low: 下界（包含）
        high: 上界（不包含），如果为 None，则范围是 [0, low)
        size: 输出大小

    Returns:
        随机整数
    """
    if high is None:
        high = low
        low = 0

    if size is None:
        return low + int(_default_rng.random() * (high - low))
    else:
        return np.array([low + int(_default_rng.random() * (high - low)) for _ in range(size)])


# ==================== 第二部分：准随机序列 ====================

def halton_sequence(n: int, dim: int, base: Optional[List[int]] = None) -> np.ndarray:
    """
    Halton 准随机序列

    低差异序列，比伪随机数更均匀地填充空间。

    第 i 个元素在基 b 下：
    将 i 表示为 b 进制，然后反转小数点位置。

    例如：i=5, b=2: 5 = 101₂ → 0.101₂ = 0.625

    特性：
    - 低差异（discrepancy）
    - 确定性
    - 适合蒙特卡洛积分

    参考：
    - Halton (1960): "On the Efficiency of Certain Quasi-Random Sequences"

    Args:
        n: 序列长度
        dim: 维度
        base: 各维度的基（默认使用前 dim 个素数）

    Returns:
        n × dim 的准随机点矩阵

    Examples:
        >>> halton_sequence(10, 2)
    """
    if base is None:
        # 使用前 dim 个素数
        primes = [2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47]
        base = primes[:dim]

    result = np.zeros((n, dim))

    for d in range(dim):
        b = base[d]
        for i in range(1, n + 1):
            # 计算 Halton 序列值
            f = 1.0
            r = 0.0
            k = i
            while k > 0:
                f /= b
                r += f * (k % b)
                k //= b
            result[i - 1, d] = r

    return result


def sobol_sequence(n: int, dim: int) -> np.ndarray:
    """
    Sobol 准随机序列

    另一种低差异序列，通常比 Halton 序列更好。

    使用方向数（direction numbers）生成。

    参考：
    - Sobol (1967): "On the distribution of points in a cube"
    - Joe & Kuo (2008): "Constructing Sobol Sequences"

    Args:
        n: 序列长度
        dim: 维度（最多 40）

    Returns:
        n × dim 的准随机点矩阵
    """
    # 简化实现：使用预计算的方向数
    # 完整实现需要更多方向数

    # 方向数初始化（仅展示前几个维度）
    direction_numbers = [
        [1],  # 维度 1
        [1, 3],  # 维度 2
        [1, 3, 1],  # 维度 3
        [1, 1, 1],  # 维度 4
        [1, 1, 3, 3],  # 维度 5
    ]

    # 多项式系数
    poly_coeffs = [0, 1, 1, 2, 1, 4]

    result = np.zeros((n, dim))

    for d in range(dim):
        if d < len(direction_numbers):
            m = direction_numbers[d].copy()
        else:
            # 默认使用简单的方向数
            m = [1] * (d + 1)

        # 扩展方向数
        s = len(m)
        log2n = int(np.ceil(np.log2(n + 1)))

        while len(m) < log2n:
            if d < len(poly_coeffs) and poly_coeffs[d] > 0:
                a = poly_coeffs[d]
                new_m = m[-1] << s
                for j in range(1, s):
                    if (a >> (s - 1 - j)) & 1:
                        new_m ^= m[-1-j] << j
                new_m ^= m[-s]
                m.append(new_m)
            else:
                m.append(m[-1] * 2)
            s = len(m)

        # 生成序列
        v = [mi << (log2n - i - 1) for i, mi in enumerate(m)]

        x = 0
        for i in range(n):
            # Gray code
            c = 0
            value = i + 1
            while value & 1 == 0:
                value >>= 1
                c += 1

            if c < len(v):
                x ^= v[c]
            result[i, d] = x / (1 << log2n)

    return result


def latin_hypercube(n: int, dim: int) -> np.ndarray:
    """
    拉丁超立方采样 (Latin Hypercube Sampling, LHS)

    在每个维度上将区间 [0, 1] 分成 n 个等宽的层，
    确保每层恰好有一个采样点。

    特性：
    - 比简单随机采样更均匀
    - 边缘分布均匀
    - 适合高维采样

    参考：
    - McKay, Beckman & Conover (1979): "A Comparison of Three Methods
      for Selecting Values of Input Variables"

    Args:
        n: 样本数
        dim: 维度

    Returns:
        n × dim 的采样矩阵
    """
    result = np.zeros((n, dim))

    for d in range(dim):
        # 在每层内随机采样
        perm = np.random.permutation(n)
        for i in range(n):
            result[i, d] = (perm[i] + np.random.random()) / n

    return result


# ==================== 第三部分：随机变量生成 ====================

def random_uniform(low: float = 0, high: float = 1,
                   size: Optional[int] = None) -> Union[float, np.ndarray]:
    """均匀分布随机数"""
    if size is None:
        return low + (high - low) * _default_rng.random()
    return low + (high - low) * _default_rng.random_array(size)


def random_normal(loc: float = 0, scale: float = 1,
                  size: Optional[int] = None) -> Union[float, np.ndarray]:
    """正态分布随机数"""
    if size is None:
        return loc + scale * randn()
    return loc + scale * randn(size)


def random_exponential(scale: float = 1,
                       size: Optional[int] = None) -> Union[float, np.ndarray]:
    """
    指数分布随机数

    使用逆变换法：X = -λ·ln(U)

    Args:
        scale: 尺度参数（均值）
        size: 输出大小
    """
    if size is None:
        u = _default_rng.random()
        while u == 0:
            u = _default_rng.random()
        return -scale * math.log(u)
    else:
        result = []
        for _ in range(size):
            u = _default_rng.random()
            while u == 0:
                u = _default_rng.random()
            result.append(-scale * math.log(u))
        return np.array(result)


def random_poisson(lam: float, size: Optional[int] = None) -> Union[int, np.ndarray]:
    """
    Poisson 分布随机数

    使用逆变换法（小 λ）或正态近似（大 λ）。

    Args:
        lam: 强度参数
        size: 输出大小
    """
    def _poisson_single(lam):
        if lam < 30:
            # 直接方法
            L = math.exp(-lam)
            k = 0
            p = 1.0
            while p > L:
                k += 1
                p *= _default_rng.random()
            return k - 1
        else:
            # 正态近似
            return max(0, int(round(lam + math.sqrt(lam) * randn())))

    if size is None:
        return _poisson_single(lam)
    return np.array([_poisson_single(lam) for _ in range(size)])


def random_gamma(shape: float, scale: float = 1,
                 size: Optional[int] = None) -> Union[float, np.ndarray]:
    """
    Gamma 分布随机数

    使用 Marsaglia & Tsang 方法。

    Args:
        shape: 形状参数 α
        scale: 尺度参数 β
        size: 输出大小
    """
    def _gamma_single(alpha):
        if alpha < 1:
            # 使用 alpha + 1 然后缩放
            return _gamma_single(alpha + 1) * (_default_rng.random() ** (1 / alpha))

        # Marsaglia & Tsang 方法
        d = alpha - 1/3
        c = 1 / math.sqrt(9 * d)

        while True:
            x = randn()
            v = (1 + c * x) ** 3

            if v > 0:
                u = _default_rng.random()
                if u < 1 - 0.0331 * x ** 4:
                    return d * v
                if math.log(u) < 0.5 * x ** 2 + d * (1 - v + math.log(v)):
                    return d * v

    if size is None:
        return scale * _gamma_single(shape)
    return scale * np.array([_gamma_single(shape) for _ in range(size)])


def random_beta(a: float, b: float,
                size: Optional[int] = None) -> Union[float, np.ndarray]:
    """
    Beta 分布随机数

    使用 Gamma 分布生成：
    如果 X ~ Gamma(a), Y ~ Gamma(b)，则 X/(X+Y) ~ Beta(a, b)

    Args:
        a: 第一个形状参数
        b: 第二个形状参数
        size: 输出大小
    """
    def _beta_single():
        x = random_gamma(a)
        y = random_gamma(b)
        return x / (x + y)

    if size is None:
        return _beta_single()
    return np.array([_beta_single() for _ in range(size)])


def random_binomial(n: int, p: float,
                    size: Optional[int] = None) -> Union[int, np.ndarray]:
    """
    二项分布随机数

    Args:
        n: 试验次数
        p: 成功概率
        size: 输出大小
    """
    def _binomial_single():
        successes = 0
        for _ in range(n):
            if _default_rng.random() < p:
                successes += 1
        return successes

    if size is None:
        return _binomial_single()
    return np.array([_binomial_single() for _ in range(size)])


# ==================== 第四部分：蒙特卡洛积分 ====================

def monte_carlo_integrate(f: Callable, bounds: List[Tuple[float, float]],
                          n_samples: int = 10000,
                          method: str = 'random') -> Tuple[float, float]:
    """
    蒙特卡洛积分

    估计多维积分：∫...∫ f(x) dx₁...dxₙ

    算法：
    I ≈ V · (1/N) · Σ f(xᵢ)

    其中 V 是积分区域的体积。

    误差估计：
    σ ≈ V · √(Var(f) / N)

    Args:
        f: 被积函数
        bounds: 各维度的积分范围 [(a₁,b₁), (a₂,b₂), ...]
        n_samples: 采样点数
        method: 采样方法
            'random': 伪随机采样
            'halton': Halton 准随机序列
            'sobol': Sobol 准随机序列
            'lhs': 拉丁超立方采样

    Returns:
        (积分估计值, 标准误差)

    Examples:
        >>> # 计算单位圆面积
        >>> def f(x):
        ...     return 1.0 if x[0]**2 + x[1]**2 <= 1 else 0.0
        >>> monte_carlo_integrate(f, [(-1, 1), (-1, 1)])
        (3.1415..., ...)
    """
    dim = len(bounds)

    # 计算积分区域体积
    volume = 1.0
    for a, b in bounds:
        volume *= (b - a)

    # 生成采样点
    if method == 'random':
        points = np.random.random((n_samples, dim))
    elif method == 'halton':
        points = halton_sequence(n_samples, dim)
    elif method == 'sobol':
        points = sobol_sequence(n_samples, dim)
    elif method == 'lhs':
        points = latin_hypercube(n_samples, dim)
    else:
        raise ValueError(f"未知采样方法: {method}")

    # 变换到积分区域
    for d in range(dim):
        a, b = bounds[d]
        points[:, d] = a + (b - a) * points[:, d]

    # 计算函数值
    values = np.array([f(points[i]) for i in range(n_samples)])

    # 估计积分
    mean_val = np.mean(values)
    integral = volume * mean_val

    # 估计误差
    var_val = np.var(values, ddof=1)
    std_error = volume * np.sqrt(var_val / n_samples)

    return integral, std_error


def importance_sampling(f: Callable, g: Callable, g_sample: Callable,
                        n_samples: int = 10000) -> Tuple[float, float]:
    """
    重要性采样

    当被积函数在某些区域变化剧烈时，使用重要性采样可以减小方差。

    ∫ f(x) dx = ∫ f(x)/g(x) · g(x) dx ≈ (1/N) Σ f(xᵢ)/g(xᵢ)

    其中 xᵢ ~ g(x)

    最优选择：g(x) ∝ |f(x)|

    Args:
        f: 被积函数
        g: 重要性分布的 PDF
        g_sample: 从 g 中采样的函数
        n_samples: 采样点数

    Returns:
        (积分估计值, 标准误差)
    """
    samples = [g_sample() for _ in range(n_samples)]
    weights = [f(x) / g(x) for x in samples]

    mean_val = np.mean(weights)
    std_error = np.std(weights, ddof=1) / np.sqrt(n_samples)

    return mean_val, std_error


# ==================== 第五部分：马尔可夫链蒙特卡洛 ====================

def metropolis_hastings(target_log_pdf: Callable,
                        proposal_sample: Callable,
                        proposal_log_pdf: Callable,
                        x0: np.ndarray,
                        n_samples: int = 10000,
                        burn_in: int = 1000) -> np.ndarray:
    """
    Metropolis-Hastings 算法

    从复杂分布中采样的通用 MCMC 方法。

    算法：
    1. 从提议分布 q(x'|x) 采样候选点 x'
    2. 计算接受概率 α = min(1, π(x')q(x|x') / π(x)q(x'|x))
    3. 以概率 α 接受 x'，否则保持 x

    参考：
    - Metropolis et al. (1953)
    - Hastings (1970)
    - Robert & Casella: "Monte Carlo Statistical Methods"

    Args:
        target_log_pdf: 目标分布的对数密度函数
        proposal_sample: 提议分布采样函数 q(·|x)
        proposal_log_pdf: 提议分布的对数密度函数
        x0: 初始状态
        n_samples: 采样数量
        burn_in: 烧入期（丢弃的初始样本数）

    Returns:
        采样结果（burn_in 后的样本）

    Examples:
        >>> # 从正态分布采样
        >>> target = lambda x: -0.5 * x**2
        >>> proposal = lambda x: x + np.random.randn() * 0.5
        >>> proposal_pdf = lambda x, y: -0.5 * ((y-x)/0.5)**2
        >>> samples = metropolis_hastings(target, proposal, proposal_pdf, 0.0)
    """
    x = np.asarray(x0).copy()
    samples = []
    accepted = 0

    for i in range(n_samples + burn_in):
        # 提议新状态
        x_new = proposal_sample(x)

        # 计算接受率
        log_alpha = (target_log_pdf(x_new) - target_log_pdf(x) +
                     proposal_log_pdf(x, x_new) - proposal_log_pdf(x_new, x))

        # 接受/拒绝
        if np.log(np.random.random()) < log_alpha:
            x = x_new
            if i >= burn_in:
                accepted += 1

        if i >= burn_in:
            samples.append(x.copy() if isinstance(x, np.ndarray) else x)

    acceptance_rate = accepted / n_samples
    return np.array(samples)


def gibbs_sampling(full_conditionals: List[Callable],
                   x0: np.ndarray,
                   n_samples: int = 10000,
                   burn_in: int = 1000) -> np.ndarray:
    """
    Gibbs 采样

    当完全条件分布容易采样时使用。

    算法：
    依次从每个变量的完全条件分布中采样：
    x₁ ~ p(x₁ | x₂, x₃, ...)
    x₂ ~ p(x₂ | x₁, x₃, ...)
    ...

    特点：
    - 无拒绝（接受率 = 100%）
    - 需要已知完全条件分布
    - 适合层次模型

    Args:
        full_conditionals: 完全条件分布采样函数列表
            每个函数接受当前状态向量，返回该分量的新值
        x0: 初始状态
        n_samples: 采样数量
        burn_in: 烧入期

    Returns:
        采样结果
    """
    dim = len(x0)
    x = np.asarray(x0).copy()
    samples = []

    for i in range(n_samples + burn_in):
        for d in range(dim):
            x[d] = full_conditionals[d](x)

        if i >= burn_in:
            samples.append(x.copy())

    return np.array(samples)


# ==================== 第六部分：Bootstrap 方法 ====================

def bootstrap(data: np.ndarray, statistic: Callable,
              n_bootstrap: int = 1000,
              confidence_level: float = 0.95) -> Tuple[float, float, float]:
    """
    非参数 Bootstrap

    通过重采样估计统计量的分布和置信区间。

    算法：
    1. 从原始数据有放回地抽取 n 个样本
    2. 计算统计量
    3. 重复 B 次
    4. 用 bootstrap 分布估计置信区间

    参考：
    - Efron (1979): "Bootstrap Methods: Another Look at the Jackknife"
    - Efron & Tibshirani: "An Introduction to the Bootstrap"

    Args:
        data: 原始数据
        statistic: 统计量函数
        n_bootstrap: bootstrap 次数
        confidence_level: 置信水平

    Returns:
        (统计量估计值, 下界, 上界)

    Examples:
        >>> data = np.random.randn(100)
        >>> mean, lo, hi = bootstrap(data, np.mean)
    """
    data = np.asarray(data)
    n = len(data)

    # 原始统计量
    original_stat = statistic(data)

    # Bootstrap 重采样
    bootstrap_stats = []
    for _ in range(n_bootstrap):
        # 有放回采样
        indices = np.random.randint(0, n, n)
        sample = data[indices]
        bootstrap_stats.append(statistic(sample))

    bootstrap_stats = np.array(bootstrap_stats)

    # 百分位置信区间
    alpha = 1 - confidence_level
    lower = np.percentile(bootstrap_stats, 100 * alpha / 2)
    upper = np.percentile(bootstrap_stats, 100 * (1 - alpha / 2))

    return original_stat, lower, upper


def jackknife(data: np.ndarray, statistic: Callable) -> Tuple[float, float]:
    """
    Jackknife 方法

    通过留一法估计统计量的偏差和方差。

    算法：
    θ̂₍ᵢ₎ = statistic(data without i-th element)
    bias = (n-1) · (mean(θ̂₍ᵢ₎) - θ̂)
    var = (n-1)/n · Σ(θ̂₍ᵢ₎ - mean(θ̂₍ᵢ₎))²

    Args:
        data: 原始数据
        statistic: 统计量函数

    Returns:
        (偏差校正估计值, 标准误差)
    """
    data = np.asarray(data)
    n = len(data)

    # 原始统计量
    original_stat = statistic(data)

    # 留一统计量
    jackknife_stats = []
    for i in range(n):
        sample = np.delete(data, i)
        jackknife_stats.append(statistic(sample))

    jackknife_stats = np.array(jackknife_stats)
    jackknife_mean = np.mean(jackknife_stats)

    # 偏差估计
    bias = (n - 1) * (jackknife_mean - original_stat)

    # 偏差校正估计
    corrected_stat = original_stat - bias

    # 方差估计
    var = (n - 1) / n * np.sum((jackknife_stats - jackknife_mean) ** 2)
    std_error = np.sqrt(var)

    return corrected_stat, std_error


# ==================== 导出 ====================

__all__ = [
    # 随机数生成器
    'MersenneTwister', 'PCG32', 'Xorshift128',
    'seed', 'rand', 'randn', 'randint',

    # 准随机序列
    'halton_sequence', 'sobol_sequence', 'latin_hypercube',

    # 随机变量
    'random_uniform', 'random_normal', 'random_exponential',
    'random_poisson', 'random_gamma', 'random_beta', 'random_binomial',

    # 蒙特卡洛积分
    'monte_carlo_integrate', 'importance_sampling',

    # MCMC
    'metropolis_hastings', 'gibbs_sampling',

    # Bootstrap
    'bootstrap', 'jackknife',
]
