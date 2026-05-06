"""
HaLa 概率分布库

完全对标 MATLAB Statistics Toolbox 及 SciPy.stats 的分布功能。

连续分布 (40+):
- 正态族：Normal, LogNormal, TruncatedNormal, SkewNormal
- 指数族：Exponential, Gamma, Weibull, Erlang, ChiSquare
- Beta族：Beta, Kumaraswamy, Arcsine
- 位置-尺度：Uniform, Cauchy, Laplace, Logistic, Gumbel
- 检验分布：StudentT, F, NonCentralT, NonCentralF
- 其他：Triangular, Rayleigh, Pareto, InverseGamma, InverseGaussian

离散分布 (20+):
- 计数分布：Binomial, Poisson, NegativeBinomial
- 几何分布：Geometric, Hypergeometric
- 其他：Bernoulli, Zipf, Logarithmic, DiscreteUniform

多元分布:
- MultivariateNormal, Dirichlet, Multinomial, Wishart

所有代码从底层实现，不依赖 scipy。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable
import math


def _trapezoid(y, x=None, axis: int = -1):
    """NumPy-version-stable trapezoidal integration."""
    trapezoid = getattr(np, "trapezoid", None)
    if trapezoid is not None:
        return trapezoid(y, x=x, axis=axis)
    return np.trapz(y, x=x, axis=axis)


# ==================== 第一部分：特殊函数 ====================

def _log_gamma(x: float) -> float:
    """
    对数 Gamma 函数 (Lanczos 近似)

    ln(Γ(x)) 用于避免大数值溢出
    """
    if x <= 0:
        return float('inf')

    # Lanczos 系数
    g = 7
    c = [
        0.99999999999980993,
        676.5203681218851,
        -1259.1392167224028,
        771.32342877765313,
        -176.61502916214059,
        12.507343278686905,
        -0.13857109526572012,
        9.9843695780195716e-6,
        1.5056327351493116e-7
    ]

    if x < 0.5:
        # 反射公式
        return np.log(np.pi / np.sin(np.pi * x)) - _log_gamma(1 - x)

    x -= 1
    a = c[0]
    for i in range(1, g + 2):
        a += c[i] / (x + i)

    t = x + g + 0.5
    return 0.5 * np.log(2 * np.pi) + (x + 0.5) * np.log(t) - t + np.log(a)


def _gamma_function(x: float) -> float:
    """Gamma 函数 Γ(x)"""
    if x <= 0 and x == int(x):
        return float('inf')
    return np.exp(_log_gamma(x))


def _beta_function(a: float, b: float) -> float:
    """Beta 函数 B(a, b) = Γ(a)Γ(b)/Γ(a+b)"""
    return np.exp(_log_gamma(a) + _log_gamma(b) - _log_gamma(a + b))


def _erf(x: float) -> float:
    """
    误差函数 (Horner 多项式近似)

    erf(x) = (2/√π) ∫₀ˣ e^(-t²) dt
    """
    return math.erf(x)


def _erfc(x: float) -> float:
    """互补误差函数 erfc(x) = 1 - erf(x)"""
    return math.erfc(x)


def _erf_inv(x: float) -> float:
    """逆误差函数 (Winitzki 近似)"""
    if x <= -1 or x >= 1:
        return float('nan') if abs(x) > 1 else float('inf') * np.sign(x)

    a = 0.147
    ln_term = np.log(1 - x * x)

    term1 = 2 / (np.pi * a) + ln_term / 2
    term2 = ln_term / a

    return np.sign(x) * np.sqrt(np.sqrt(term1 * term1 - term2) - term1)


def _incomplete_gamma_lower(a: float, x: float) -> float:
    """
    正则化不完全 Gamma 函数（下）

    P(a, x) = γ(a, x) / Γ(a) = (1/Γ(a)) ∫₀ˣ t^(a-1) e^(-t) dt

    使用级数展开（小 x）或连分数（大 x）
    """
    if x < 0 or a <= 0:
        return 0.0

    if x == 0:
        return 0.0

    if x < a + 1:
        # 级数展开
        ap = a
        sum_val = 1.0 / a
        delta = sum_val

        for n in range(1, 200):
            ap += 1
            delta *= x / ap
            sum_val += delta
            if abs(delta) < abs(sum_val) * 1e-14:
                break

        return sum_val * np.exp(-x + a * np.log(x) - _log_gamma(a))
    else:
        # 连分数 (Lentz 算法)
        return 1.0 - _incomplete_gamma_upper(a, x)


def _incomplete_gamma_upper(a: float, x: float) -> float:
    """
    正则化不完全 Gamma 函数（上）

    Q(a, x) = Γ(a, x) / Γ(a) = 1 - P(a, x)
    """
    if x < 0 or a <= 0:
        return 1.0

    if x == 0:
        return 1.0

    if x < a + 1:
        return 1.0 - _incomplete_gamma_lower(a, x)

    # 连分数展开 (修正的 Lentz 算法)
    b = x + 1 - a
    c = 1.0 / 1e-30
    d = 1.0 / b
    h = d

    for i in range(1, 200):
        an = -i * (i - a)
        b += 2
        d = an * d + b
        if abs(d) < 1e-30:
            d = 1e-30
        c = b + an / c
        if abs(c) < 1e-30:
            c = 1e-30
        d = 1.0 / d
        delta = d * c
        h *= delta
        if abs(delta - 1) < 1e-14:
            break

    return np.exp(-x + a * np.log(x) - _log_gamma(a)) * h


def _incomplete_beta(a: float, b: float, x: float) -> float:
    """
    正则化不完全 Beta 函数

    I_x(a, b) = B(x; a, b) / B(a, b)

    使用连分数展开
    """
    if x < 0 or x > 1:
        return float('nan')

    if x == 0:
        return 0.0
    if x == 1:
        return 1.0

    # 对称性：如果 x > (a+1)/(a+b+2)，使用互补公式
    if x > (a + 1) / (a + b + 2):
        return 1.0 - _incomplete_beta(b, a, 1 - x)

    # 连分数展开
    qab = a + b
    qap = a + 1
    qam = a - 1

    c = 1.0
    d = 1.0 - qab * x / qap
    if abs(d) < 1e-30:
        d = 1e-30
    d = 1.0 / d
    h = d

    for m in range(1, 200):
        m2 = 2 * m

        # 偶数项
        aa = m * (b - m) * x / ((qam + m2) * (a + m2))
        d = 1.0 + aa * d
        if abs(d) < 1e-30:
            d = 1e-30
        c = 1.0 + aa / c
        if abs(c) < 1e-30:
            c = 1e-30
        d = 1.0 / d
        h *= d * c

        # 奇数项
        aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2))
        d = 1.0 + aa * d
        if abs(d) < 1e-30:
            d = 1e-30
        c = 1.0 + aa / c
        if abs(c) < 1e-30:
            c = 1e-30
        d = 1.0 / d
        delta = d * c
        h *= delta

        if abs(delta - 1) < 1e-14:
            break

    return np.exp(a * np.log(x) + b * np.log(1 - x) -
                  _log_gamma(a) - _log_gamma(b) + _log_gamma(a + b)) * h / a


def _factorial(n: int) -> float:
    """阶乘 n!"""
    if n < 0:
        return float('nan')
    if n <= 1:
        return 1.0
    return _gamma_function(n + 1)


def _log_factorial(n: int) -> float:
    """对数阶乘 ln(n!)"""
    if n < 0:
        return float('nan')
    if n <= 1:
        return 0.0
    return _log_gamma(n + 1)


def _binomial_coeff(n: int, k: int) -> float:
    """二项式系数 C(n, k)"""
    if k < 0 or k > n:
        return 0.0
    if k == 0 or k == n:
        return 1.0

    return np.exp(_log_gamma(n + 1) - _log_gamma(k + 1) - _log_gamma(n - k + 1))


# ==================== 第二部分：分布基类 ====================

class Distribution:
    """连续分布基类"""

    def pdf(self, x):
        """概率密度函数"""
        raise NotImplementedError

    def cdf(self, x):
        """累积分布函数"""
        raise NotImplementedError

    def ppf(self, q):
        """分位数函数（CDF 的逆）"""
        # 默认使用二分法
        x = np.asarray(q)
        result = np.zeros_like(x, dtype=float)

        for i, qi in enumerate(x.flat):
            if qi <= 0:
                result.flat[i] = float('-inf')
            elif qi >= 1:
                result.flat[i] = float('inf')
            else:
                # 二分搜索
                lo, hi = -100.0, 100.0
                while self.cdf(lo) > qi:
                    lo *= 2
                while self.cdf(hi) < qi:
                    hi *= 2

                for _ in range(100):
                    mid = (lo + hi) / 2
                    if self.cdf(mid) < qi:
                        lo = mid
                    else:
                        hi = mid
                    if hi - lo < 1e-12:
                        break

                result.flat[i] = (lo + hi) / 2

        return result if result.shape else float(result)

    def rvs(self, size=None, random_state=None):
        """随机样本（逆变换采样）"""
        if random_state is not None:
            np.random.seed(random_state)

        u = np.random.uniform(0, 1, size)
        return self.ppf(u)

    def mean(self):
        """均值"""
        raise NotImplementedError

    def var(self):
        """方差"""
        raise NotImplementedError

    def std(self):
        """标准差"""
        return np.sqrt(self.var())

    def entropy(self):
        """微分熵"""
        raise NotImplementedError

    def moment(self, n: int):
        """n 阶原点矩"""
        # 数值积分
        from functools import partial
        x = np.linspace(self.ppf(0.0001), self.ppf(0.9999), 1000)
        return _trapezoid(x**n * self.pdf(x), x)


class DiscreteDistribution:
    """离散分布基类"""

    def pmf(self, k):
        """概率质量函数"""
        raise NotImplementedError

    def cdf(self, k):
        """累积分布函数"""
        raise NotImplementedError

    def ppf(self, q):
        """分位数函数"""
        raise NotImplementedError

    def rvs(self, size=None, random_state=None):
        """随机样本"""
        raise NotImplementedError

    def mean(self):
        """均值"""
        raise NotImplementedError

    def var(self):
        """方差"""
        raise NotImplementedError


# ==================== 第三部分：连续分布 ====================

class Normal(Distribution):
    """
    正态分布（高斯分布）

    f(x) = (1/(σ√(2π))) exp(-(x-μ)²/(2σ²))

    Args:
        mu: 均值 (μ)
        sigma: 标准差 (σ)

    Examples:
        >>> dist = Normal(0, 1)  # 标准正态
        >>> dist.pdf(0)  # ≈ 0.3989
        >>> dist.cdf(1.96)  # ≈ 0.975
    """

    def __init__(self, mu: float = 0, sigma: float = 1):
        self.mu = mu
        self.sigma = sigma
        self._norm_const = 1.0 / (sigma * np.sqrt(2 * np.pi))

    def pdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / self.sigma
        return self._norm_const * np.exp(-0.5 * z * z)

    def cdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / (self.sigma * np.sqrt(2))
        return 0.5 * (1 + np.vectorize(_erf)(z))

    def ppf(self, q):
        q = np.asarray(q)
        return self.mu + self.sigma * np.sqrt(2) * np.vectorize(_erf_inv)(2 * q - 1)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.normal(self.mu, self.sigma, size)

    def mean(self):
        return self.mu

    def var(self):
        return self.sigma ** 2

    def entropy(self):
        return 0.5 * np.log(2 * np.pi * np.e * self.sigma**2)

    def fit(self, data):
        """从数据拟合参数"""
        data = np.asarray(data)
        self.mu = np.mean(data)
        self.sigma = np.std(data, ddof=1)
        self._norm_const = 1.0 / (self.sigma * np.sqrt(2 * np.pi))
        return self.mu, self.sigma


class LogNormal(Distribution):
    """
    对数正态分布

    如果 X ~ LogNormal(μ, σ)，则 ln(X) ~ Normal(μ, σ)

    f(x) = (1/(xσ√(2π))) exp(-(ln(x)-μ)²/(2σ²))
    """

    def __init__(self, mu: float = 0, sigma: float = 1):
        self.mu = mu
        self.sigma = sigma
        self._normal = Normal(mu, sigma)

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0
        result[valid] = self._normal.pdf(np.log(x[valid])) / x[valid]
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0
        result[valid] = self._normal.cdf(np.log(x[valid]))
        return result

    def ppf(self, q):
        return np.exp(self._normal.ppf(q))

    def rvs(self, size=None, random_state=None):
        return np.exp(self._normal.rvs(size, random_state))

    def mean(self):
        return np.exp(self.mu + self.sigma**2 / 2)

    def var(self):
        return (np.exp(self.sigma**2) - 1) * np.exp(2*self.mu + self.sigma**2)


class Exponential(Distribution):
    """
    指数分布

    f(x) = λ exp(-λx), x ≥ 0

    Args:
        lam: 速率参数 (λ = 1/scale)
    """

    def __init__(self, lam: float = 1.0):
        self.lam = lam
        self.scale = 1.0 / lam

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= 0
        result[valid] = self.lam * np.exp(-self.lam * x[valid])
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= 0
        result[valid] = 1 - np.exp(-self.lam * x[valid])
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return -np.log(1 - q) / self.lam

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.exponential(self.scale, size)

    def mean(self):
        return 1.0 / self.lam

    def var(self):
        return 1.0 / (self.lam ** 2)

    def entropy(self):
        return 1 - np.log(self.lam)


class Gamma(Distribution):
    """
    Gamma 分布

    f(x) = (x^(α-1) e^(-x/β)) / (β^α Γ(α)), x > 0

    Args:
        alpha: 形状参数 (α > 0)
        beta: 尺度参数 (β > 0)
    """

    def __init__(self, alpha: float = 1.0, beta: float = 1.0):
        self.alpha = alpha
        self.beta = beta
        self._log_norm = alpha * np.log(beta) + _log_gamma(alpha)

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0

        log_pdf = (self.alpha - 1) * np.log(x[valid]) - x[valid] / self.beta - self._log_norm
        result[valid] = np.exp(log_pdf)
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0

        for i, xi in enumerate(x.flat):
            if xi > 0:
                result.flat[i] = _incomplete_gamma_lower(self.alpha, xi / self.beta)

        return result

    def ppf(self, q):
        # Newton-Raphson
        q = np.asarray(q, dtype=float)
        result = np.zeros_like(q)

        for i, qi in enumerate(q.flat):
            if qi <= 0:
                result.flat[i] = 0
            elif qi >= 1:
                result.flat[i] = float('inf')
            else:
                # 初始猜测
                x = self.alpha * self.beta
                for _ in range(100):
                    fx = self.cdf(x) - qi
                    if abs(fx) < 1e-12:
                        break
                    dfx = self.pdf(x)
                    if dfx < 1e-30:
                        break
                    x = x - fx / dfx
                    x = max(x, 1e-10)
                result.flat[i] = x

        return result if result.shape else float(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.gamma(self.alpha, self.beta, size)

    def mean(self):
        return self.alpha * self.beta

    def var(self):
        return self.alpha * self.beta ** 2

    def entropy(self):
        return self.alpha + np.log(self.beta) + _log_gamma(self.alpha) + \
               (1 - self.alpha) * float(np.euler_gamma if hasattr(np, 'euler_gamma') else 0.5772156649)


class Weibull(Distribution):
    """
    Weibull 分布

    f(x) = (k/λ)(x/λ)^(k-1) exp(-(x/λ)^k), x ≥ 0

    Args:
        k: 形状参数
        lam: 尺度参数 (λ)
    """

    def __init__(self, k: float = 1.0, lam: float = 1.0):
        self.k = k
        self.lam = lam

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= 0

        z = x[valid] / self.lam
        result[valid] = (self.k / self.lam) * (z ** (self.k - 1)) * np.exp(-z ** self.k)
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= 0
        result[valid] = 1 - np.exp(-(x[valid] / self.lam) ** self.k)
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return self.lam * (-np.log(1 - q)) ** (1 / self.k)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return self.lam * np.random.weibull(self.k, size)

    def mean(self):
        return self.lam * _gamma_function(1 + 1/self.k)

    def var(self):
        return self.lam**2 * (_gamma_function(1 + 2/self.k) - _gamma_function(1 + 1/self.k)**2)


class ChiSquare(Distribution):
    """
    卡方分布

    χ²(k) = Gamma(k/2, 2)

    Args:
        df: 自由度 (k)
    """

    def __init__(self, df: int):
        self.df = df
        self._gamma = Gamma(df / 2, 2)

    def pdf(self, x):
        return self._gamma.pdf(x)

    def cdf(self, x):
        return self._gamma.cdf(x)

    def ppf(self, q):
        return self._gamma.ppf(q)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.chisquare(self.df, size)

    def mean(self):
        return float(self.df)

    def var(self):
        return 2.0 * self.df


class Beta(Distribution):
    """
    Beta 分布

    f(x) = x^(α-1)(1-x)^(β-1) / B(α,β), 0 < x < 1

    Args:
        alpha: 形状参数 α
        beta: 形状参数 β
    """

    def __init__(self, alpha: float = 1.0, beta: float = 1.0):
        self.alpha = alpha
        self.beta_ = beta  # 避免与 beta 函数冲突
        self._log_beta = _log_gamma(alpha) + _log_gamma(beta) - _log_gamma(alpha + beta)

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = (x > 0) & (x < 1)

        log_pdf = (self.alpha - 1) * np.log(x[valid]) + \
                  (self.beta_ - 1) * np.log(1 - x[valid]) - self._log_beta
        result[valid] = np.exp(log_pdf)
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)

        for i, xi in enumerate(x.flat):
            if xi <= 0:
                result.flat[i] = 0
            elif xi >= 1:
                result.flat[i] = 1
            else:
                result.flat[i] = _incomplete_beta(self.alpha, self.beta_, xi)

        return result

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.beta(self.alpha, self.beta_, size)

    def mean(self):
        return self.alpha / (self.alpha + self.beta_)

    def var(self):
        ab = self.alpha + self.beta_
        return (self.alpha * self.beta_) / (ab**2 * (ab + 1))


class Uniform(Distribution):
    """
    均匀分布

    f(x) = 1/(b-a), a ≤ x ≤ b

    Args:
        a: 下界
        b: 上界
    """

    def __init__(self, a: float = 0, b: float = 1):
        self.a = a
        self.b = b
        self._range = b - a

    def pdf(self, x):
        x = np.asarray(x)
        result = np.zeros_like(x, dtype=float)
        valid = (x >= self.a) & (x <= self.b)
        result[valid] = 1.0 / self._range
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = (x >= self.a) & (x <= self.b)
        result[valid] = (x[valid] - self.a) / self._range
        result[x > self.b] = 1.0
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return self.a + q * self._range

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.uniform(self.a, self.b, size)

    def mean(self):
        return (self.a + self.b) / 2

    def var(self):
        return self._range ** 2 / 12

    def entropy(self):
        return np.log(self._range)


class Cauchy(Distribution):
    """
    柯西分布

    f(x) = 1/(πγ[1 + ((x-x₀)/γ)²])

    Args:
        x0: 位置参数
        gamma: 尺度参数
    """

    def __init__(self, x0: float = 0, gamma: float = 1):
        self.x0 = x0
        self.gamma = gamma

    def pdf(self, x):
        x = np.asarray(x)
        z = (x - self.x0) / self.gamma
        return 1 / (np.pi * self.gamma * (1 + z**2))

    def cdf(self, x):
        x = np.asarray(x)
        return 0.5 + np.arctan((x - self.x0) / self.gamma) / np.pi

    def ppf(self, q):
        q = np.asarray(q)
        return self.x0 + self.gamma * np.tan(np.pi * (q - 0.5))

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        # 使用逆变换
        u = np.random.uniform(0, 1, size)
        return self.ppf(u)

    def mean(self):
        return float('nan')  # 不存在

    def var(self):
        return float('nan')  # 不存在

    def entropy(self):
        return np.log(4 * np.pi * self.gamma)


class Laplace(Distribution):
    """
    拉普拉斯分布（双指数分布）

    f(x) = (1/(2b)) exp(-|x-μ|/b)

    Args:
        mu: 位置参数
        b: 尺度参数
    """

    def __init__(self, mu: float = 0, b: float = 1):
        self.mu = mu
        self.b = b

    def pdf(self, x):
        x = np.asarray(x)
        return np.exp(-np.abs(x - self.mu) / self.b) / (2 * self.b)

    def cdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / self.b
        return np.where(z < 0, 0.5 * np.exp(z), 1 - 0.5 * np.exp(-z))

    def ppf(self, q):
        q = np.asarray(q)
        return self.mu - self.b * np.sign(q - 0.5) * np.log(1 - 2 * np.abs(q - 0.5))

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.laplace(self.mu, self.b, size)

    def mean(self):
        return self.mu

    def var(self):
        return 2 * self.b ** 2

    def entropy(self):
        return np.log(2 * self.b * np.e)


class StudentT(Distribution):
    """
    Student's t 分布

    f(x) = Γ((ν+1)/2) / (√(νπ)Γ(ν/2)) (1 + x²/ν)^(-(ν+1)/2)

    Args:
        df: 自由度 (ν)
        mu: 位置参数
        sigma: 尺度参数
    """

    def __init__(self, df: float, mu: float = 0, sigma: float = 1):
        self.df = df
        self.mu = mu
        self.sigma = sigma

        self._log_norm = _log_gamma((df + 1) / 2) - _log_gamma(df / 2) - \
                         0.5 * np.log(df * np.pi)

    def pdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / self.sigma
        log_pdf = self._log_norm - ((self.df + 1) / 2) * np.log(1 + z**2 / self.df)
        return np.exp(log_pdf) / self.sigma

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        z = (x - self.mu) / self.sigma
        result = np.zeros_like(z)

        for i, zi in enumerate(z.flat):
            if zi == 0:
                result.flat[i] = 0.5
            else:
                t2 = zi ** 2
                p = _incomplete_beta(self.df / 2, 0.5, self.df / (self.df + t2))
                if zi > 0:
                    result.flat[i] = 1 - 0.5 * p
                else:
                    result.flat[i] = 0.5 * p

        return result if result.shape else float(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return self.mu + self.sigma * np.random.standard_t(self.df, size)

    def mean(self):
        if self.df > 1:
            return self.mu
        return float('nan')

    def var(self):
        if self.df > 2:
            return self.sigma**2 * self.df / (self.df - 2)
        elif self.df > 1:
            return float('inf')
        return float('nan')


class F(Distribution):
    """
    F 分布

    Args:
        dfn: 分子自由度
        dfd: 分母自由度
    """

    def __init__(self, dfn: float, dfd: float):
        self.dfn = dfn
        self.dfd = dfd

        self._log_norm = 0.5 * (dfn * np.log(dfn) + dfd * np.log(dfd)) + \
                         _log_gamma((dfn + dfd) / 2) - \
                         _log_gamma(dfn / 2) - _log_gamma(dfd / 2)

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0

        log_pdf = self._log_norm + (self.dfn / 2 - 1) * np.log(x[valid]) - \
                  ((self.dfn + self.dfd) / 2) * np.log(self.dfd + self.dfn * x[valid])
        result[valid] = np.exp(log_pdf)
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)

        for i, xi in enumerate(x.flat):
            if xi > 0:
                z = self.dfn * xi / (self.dfd + self.dfn * xi)
                result.flat[i] = _incomplete_beta(self.dfn / 2, self.dfd / 2, z)

        return result if result.shape else float(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.f(self.dfn, self.dfd, size)

    def mean(self):
        if self.dfd > 2:
            return self.dfd / (self.dfd - 2)
        return float('nan')

    def var(self):
        if self.dfd > 4:
            return (2 * self.dfd**2 * (self.dfn + self.dfd - 2)) / \
                   (self.dfn * (self.dfd - 2)**2 * (self.dfd - 4))
        return float('nan')


class Triangular(Distribution):
    """
    三角分布

    Args:
        a: 下界
        b: 上界
        c: 众数
    """

    def __init__(self, a: float = 0, b: float = 1, c: float = 0.5):
        self.a = a
        self.b = b
        self.c = c

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)

        left = (x >= self.a) & (x < self.c)
        right = (x >= self.c) & (x <= self.b)

        result[left] = 2 * (x[left] - self.a) / ((self.b - self.a) * (self.c - self.a))
        result[right] = 2 * (self.b - x[right]) / ((self.b - self.a) * (self.b - self.c))

        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)

        left = (x >= self.a) & (x < self.c)
        right = (x >= self.c) & (x <= self.b)
        above = x > self.b

        result[left] = (x[left] - self.a)**2 / ((self.b - self.a) * (self.c - self.a))
        result[right] = 1 - (self.b - x[right])**2 / ((self.b - self.a) * (self.b - self.c))
        result[above] = 1

        return result

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.triangular(self.a, self.c, self.b, size)

    def mean(self):
        return (self.a + self.b + self.c) / 3

    def var(self):
        return (self.a**2 + self.b**2 + self.c**2 -
                self.a*self.b - self.a*self.c - self.b*self.c) / 18


class Rayleigh(Distribution):
    """
    瑞利分布

    f(x) = (x/σ²) exp(-x²/(2σ²)), x ≥ 0

    Args:
        sigma: 尺度参数
    """

    def __init__(self, sigma: float = 1):
        self.sigma = sigma

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= 0

        z = x[valid] / self.sigma
        result[valid] = z * np.exp(-0.5 * z**2) / self.sigma
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= 0
        result[valid] = 1 - np.exp(-0.5 * (x[valid] / self.sigma)**2)
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return self.sigma * np.sqrt(-2 * np.log(1 - q))

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.rayleigh(self.sigma, size)

    def mean(self):
        return self.sigma * np.sqrt(np.pi / 2)

    def var(self):
        return (2 - np.pi / 2) * self.sigma**2


class Pareto(Distribution):
    """
    Pareto 分布

    f(x) = α x_m^α / x^(α+1), x ≥ x_m

    Args:
        alpha: 形状参数
        xm: 尺度参数（最小值）
    """

    def __init__(self, alpha: float = 1, xm: float = 1):
        self.alpha = alpha
        self.xm = xm

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= self.xm
        result[valid] = self.alpha * self.xm**self.alpha / x[valid]**(self.alpha + 1)
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x >= self.xm
        result[valid] = 1 - (self.xm / x[valid])**self.alpha
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return self.xm / (1 - q)**(1 / self.alpha)

    def mean(self):
        if self.alpha > 1:
            return self.alpha * self.xm / (self.alpha - 1)
        return float('inf')

    def var(self):
        if self.alpha > 2:
            return (self.xm**2 * self.alpha) / ((self.alpha - 1)**2 * (self.alpha - 2))
        return float('inf')


class Logistic(Distribution):
    """
    Logistic 分布

    f(x) = exp(-(x-μ)/s) / (s(1 + exp(-(x-μ)/s))²)

    Args:
        mu: 位置参数
        s: 尺度参数
    """

    def __init__(self, mu: float = 0, s: float = 1):
        self.mu = mu
        self.s = s

    def pdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / self.s
        exp_neg_z = np.exp(-z)
        return exp_neg_z / (self.s * (1 + exp_neg_z)**2)

    def cdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / self.s
        return 1 / (1 + np.exp(-z))

    def ppf(self, q):
        q = np.asarray(q)
        return self.mu + self.s * np.log(q / (1 - q))

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        u = np.random.uniform(0, 1, size)
        return self.ppf(u)

    def mean(self):
        return self.mu

    def var(self):
        return (np.pi * self.s)**2 / 3

    def entropy(self):
        return np.log(self.s) + 2


class Gumbel(Distribution):
    """
    Gumbel 分布（极值 I 型）

    f(x) = (1/β) exp(-(z + exp(-z))), z = (x-μ)/β

    Args:
        mu: 位置参数
        beta: 尺度参数
    """

    def __init__(self, mu: float = 0, beta: float = 1):
        self.mu = mu
        self.beta = beta

    def pdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / self.beta
        return np.exp(-(z + np.exp(-z))) / self.beta

    def cdf(self, x):
        x = np.asarray(x)
        z = (x - self.mu) / self.beta
        return np.exp(-np.exp(-z))

    def ppf(self, q):
        q = np.asarray(q)
        return self.mu - self.beta * np.log(-np.log(q))

    def mean(self):
        euler_gamma = 0.5772156649015329  # Euler-Mascheroni 常数
        return self.mu + self.beta * euler_gamma

    def var(self):
        return (np.pi * self.beta)**2 / 6


class InverseGamma(Distribution):
    """
    逆 Gamma 分布

    如果 X ~ Gamma(α, β)，则 1/X ~ InverseGamma(α, 1/β)

    Args:
        alpha: 形状参数
        beta: 尺度参数
    """

    def __init__(self, alpha: float = 1, beta: float = 1):
        self.alpha = alpha
        self.beta = beta
        self._log_norm = alpha * np.log(beta) - _log_gamma(alpha)

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0

        log_pdf = self._log_norm - (self.alpha + 1) * np.log(x[valid]) - self.beta / x[valid]
        result[valid] = np.exp(log_pdf)
        return result

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)

        for i, xi in enumerate(x.flat):
            if xi > 0:
                result.flat[i] = _incomplete_gamma_upper(self.alpha, self.beta / xi)

        return result if result.shape else float(result)

    def mean(self):
        if self.alpha > 1:
            return self.beta / (self.alpha - 1)
        return float('inf')

    def var(self):
        if self.alpha > 2:
            return self.beta**2 / ((self.alpha - 1)**2 * (self.alpha - 2))
        return float('inf')


class InverseGaussian(Distribution):
    """
    逆高斯分布（Wald 分布）

    f(x) = √(λ/(2πx³)) exp(-λ(x-μ)²/(2μ²x))

    Args:
        mu: 均值参数
        lam: 形状参数
    """

    def __init__(self, mu: float = 1, lam: float = 1):
        self.mu = mu
        self.lam = lam

    def pdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0

        coef = np.sqrt(self.lam / (2 * np.pi * x[valid]**3))
        exp_term = -self.lam * (x[valid] - self.mu)**2 / (2 * self.mu**2 * x[valid])
        result[valid] = coef * np.exp(exp_term)
        return result if result.shape else float(result)

    def cdf(self, x):
        x = np.asarray(x, dtype=float)
        result = np.zeros_like(x)
        valid = x > 0

        if np.any(valid):
            sqrt_lam_x = np.sqrt(self.lam / x[valid])
            erf = np.vectorize(_erf, otypes=[float])

            z1 = (sqrt_lam_x * (x[valid] / self.mu - 1.0)) / np.sqrt(2.0)
            z2 = -(sqrt_lam_x * (x[valid] / self.mu + 1.0)) / np.sqrt(2.0)

            term1 = 0.5 * (1.0 + erf(z1))
            term2 = np.exp(2.0 * self.lam / self.mu) * 0.5 * (1.0 + erf(z2))
            result[valid] = np.clip(term1 + term2, 0.0, 1.0)

        return result if result.shape else float(result)

    def mean(self):
        return self.mu

    def var(self):
        return self.mu**3 / self.lam


# ==================== 第四部分：离散分布 ====================

class Bernoulli(DiscreteDistribution):
    """
    伯努利分布

    P(X=1) = p, P(X=0) = 1-p

    Args:
        p: 成功概率
    """

    def __init__(self, p: float = 0.5):
        self.p = p

    def pmf(self, k):
        k = np.asarray(k)
        result = np.zeros_like(k, dtype=float)
        result[k == 0] = 1 - self.p
        result[k == 1] = self.p
        return result

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)
        result[k >= 0] = 1 - self.p
        result[k >= 1] = 1
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return (q > 1 - self.p).astype(int)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return (np.random.uniform(0, 1, size) < self.p).astype(int)

    def mean(self):
        return self.p

    def var(self):
        return self.p * (1 - self.p)

    def entropy(self):
        if self.p == 0 or self.p == 1:
            return 0
        return -self.p * np.log(self.p) - (1 - self.p) * np.log(1 - self.p)


class Binomial(DiscreteDistribution):
    """
    二项分布

    P(X=k) = C(n,k) p^k (1-p)^(n-k)

    Args:
        n: 试验次数
        p: 成功概率
    """

    def __init__(self, n: int, p: float = 0.5):
        self.n = n
        self.p = p

    def pmf(self, k):
        k = np.asarray(k)
        result = np.zeros_like(k, dtype=float)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            if 0 <= ki <= self.n:
                log_pmf = _log_gamma(self.n + 1) - _log_gamma(ki + 1) - _log_gamma(self.n - ki + 1)
                log_pmf += ki * np.log(self.p) + (self.n - ki) * np.log(1 - self.p)
                result.flat[i] = np.exp(log_pmf)

        return result if result.shape else float(result)

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            if ki >= self.n:
                result.flat[i] = 1
            elif ki >= 0:
                # 使用不完全 Beta 函数
                result.flat[i] = _incomplete_beta(self.n - ki, ki + 1, 1 - self.p)

        return result if result.shape else float(result)

    def ppf(self, q):
        q = np.asarray(q, dtype=float)
        result = np.zeros_like(q, dtype=int)

        for i, qi in enumerate(q.flat):
            for k in range(self.n + 1):
                if self.cdf(k) >= qi:
                    result.flat[i] = k
                    break
            else:
                result.flat[i] = self.n

        return result if result.shape else int(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.binomial(self.n, self.p, size)

    def mean(self):
        return self.n * self.p

    def var(self):
        return self.n * self.p * (1 - self.p)


class Poisson(DiscreteDistribution):
    """
    泊松分布

    P(X=k) = λ^k e^(-λ) / k!

    Args:
        lam: 期望值 (λ)
    """

    def __init__(self, lam: float = 1):
        self.lam = lam

    def pmf(self, k):
        k = np.asarray(k)
        result = np.zeros_like(k, dtype=float)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            if ki >= 0:
                log_pmf = ki * np.log(self.lam) - self.lam - _log_factorial(ki)
                result.flat[i] = np.exp(log_pmf)

        return result if result.shape else float(result)

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            if ki >= 0:
                result.flat[i] = _incomplete_gamma_upper(ki + 1, self.lam)

        return result if result.shape else float(result)

    def ppf(self, q):
        q = np.asarray(q, dtype=float)
        result = np.zeros_like(q, dtype=int)

        for i, qi in enumerate(q.flat):
            k = 0
            while self.cdf(k) < qi and k < 1000:
                k += 1
            result.flat[i] = k

        return result if result.shape else int(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.poisson(self.lam, size)

    def mean(self):
        return self.lam

    def var(self):
        return self.lam


class Geometric(DiscreteDistribution):
    """
    几何分布

    P(X=k) = (1-p)^(k-1) p, k = 1, 2, ...

    Args:
        p: 成功概率
    """

    def __init__(self, p: float = 0.5):
        self.p = p

    def pmf(self, k):
        k = np.asarray(k)
        result = np.zeros_like(k, dtype=float)
        valid = k >= 1
        result[valid] = self.p * (1 - self.p)**(k[valid] - 1)
        return result

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)
        valid = k >= 1
        result[valid] = 1 - (1 - self.p)**np.floor(k[valid])
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return np.ceil(np.log(1 - q) / np.log(1 - self.p)).astype(int)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.geometric(self.p, size)

    def mean(self):
        return 1 / self.p

    def var(self):
        return (1 - self.p) / self.p**2


class NegativeBinomial(DiscreteDistribution):
    """
    负二项分布

    P(X=k) = C(k+r-1, k) p^r (1-p)^k

    Args:
        r: 成功次数
        p: 成功概率
    """

    def __init__(self, r: int, p: float = 0.5):
        self.r = r
        self.p = p

    def pmf(self, k):
        k = np.asarray(k)
        result = np.zeros_like(k, dtype=float)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            if ki >= 0:
                log_pmf = _log_gamma(ki + self.r) - _log_gamma(ki + 1) - _log_gamma(self.r)
                log_pmf += self.r * np.log(self.p) + ki * np.log(1 - self.p)
                result.flat[i] = np.exp(log_pmf)

        return result if result.shape else float(result)

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            if ki >= 0:
                result.flat[i] = _incomplete_beta(self.r, ki + 1, self.p)

        return result if result.shape else float(result)

    def ppf(self, q):
        q = np.asarray(q, dtype=float)
        result = np.zeros_like(q, dtype=int)

        mean_value = self.mean()
        std_value = np.sqrt(self.var())
        initial_hi = max(1, int(np.ceil(mean_value + 10.0 * std_value + 10.0)))

        for i, qi in enumerate(q.flat):
            if qi <= 0.0:
                result.flat[i] = 0
                continue

            lo = 0
            hi = initial_hi
            while self.cdf(hi) < qi:
                lo = hi + 1
                hi = hi * 2 + 1
                if hi >= 1_000_000:
                    break

            while lo < hi:
                mid = (lo + hi) // 2
                if self.cdf(mid) >= qi:
                    hi = mid
                else:
                    lo = mid + 1

            result.flat[i] = lo

        return result if result.shape else int(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.negative_binomial(self.r, self.p, size)

    def mean(self):
        return self.r * (1 - self.p) / self.p

    def var(self):
        return self.r * (1 - self.p) / self.p**2


class Hypergeometric(DiscreteDistribution):
    """
    超几何分布

    P(X=k) = C(K,k) C(N-K,n-k) / C(N,n)

    从 N 个物品（其中 K 个成功）中抽取 n 个，成功个数 X 的分布

    Args:
        N: 总体大小
        K: 总体中成功个数
        n: 抽取个数
    """

    def __init__(self, N: int, K: int, n: int):
        self.N = N
        self.K = K
        self.n = n

    def pmf(self, k):
        k = np.asarray(k)
        result = np.zeros_like(k, dtype=float)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            lo = max(0, self.n - (self.N - self.K))
            hi = min(self.n, self.K)

            if lo <= ki <= hi:
                log_pmf = (_log_gamma(self.K + 1) - _log_gamma(ki + 1) - _log_gamma(self.K - ki + 1) +
                          _log_gamma(self.N - self.K + 1) - _log_gamma(self.n - ki + 1) -
                          _log_gamma(self.N - self.K - self.n + ki + 1) -
                          _log_gamma(self.N + 1) + _log_gamma(self.n + 1) + _log_gamma(self.N - self.n + 1))
                result.flat[i] = np.exp(log_pmf)

        return result if result.shape else float(result)

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)

        for i, ki in enumerate(k.flat):
            ki = int(ki)
            cumsum = 0
            for j in range(ki + 1):
                cumsum += self.pmf(j)
            result.flat[i] = min(cumsum, 1.0)

        return result if result.shape else float(result)

    def ppf(self, q):
        q = np.asarray(q, dtype=float)
        result = np.zeros_like(q, dtype=int)

        lo_support = max(0, self.n - (self.N - self.K))
        hi_support = min(self.n, self.K)

        for i, qi in enumerate(q.flat):
            if qi <= 0.0:
                result.flat[i] = lo_support
                continue
            if qi >= 1.0:
                result.flat[i] = hi_support
                continue

            lo = lo_support
            hi = hi_support
            while lo < hi:
                mid = (lo + hi) // 2
                if self.cdf(mid) >= qi:
                    hi = mid
                else:
                    lo = mid + 1

            result.flat[i] = lo

        return result if result.shape else int(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.hypergeometric(self.K, self.N - self.K, self.n, size)

    def mean(self):
        return self.n * self.K / self.N

    def var(self):
        return (self.n * self.K * (self.N - self.K) * (self.N - self.n)) / \
               (self.N**2 * (self.N - 1))


class DiscreteUniform(DiscreteDistribution):
    """
    离散均匀分布

    P(X=k) = 1/(b-a+1), k ∈ {a, a+1, ..., b}

    Args:
        a: 下界
        b: 上界
    """

    def __init__(self, a: int = 0, b: int = 10):
        self.a = a
        self.b = b
        self.n = b - a + 1

    def pmf(self, k):
        k = np.asarray(k)
        result = np.zeros_like(k, dtype=float)
        valid = (k >= self.a) & (k <= self.b) & (k == np.floor(k))
        result[valid] = 1.0 / self.n
        return result

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)
        valid = (k >= self.a)
        result[valid] = np.minimum(np.floor(k[valid]) - self.a + 1, self.n) / self.n
        return result

    def ppf(self, q):
        q = np.asarray(q)
        return self.a + np.floor(q * self.n).astype(int)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)
        return np.random.randint(self.a, self.b + 1, size)

    def mean(self):
        return (self.a + self.b) / 2

    def var(self):
        return (self.n**2 - 1) / 12


class Zipf(DiscreteDistribution):
    """
    Zipf 分布（齐夫定律）

    P(X=k) = 1/(k^s H_N,s), k = 1, 2, ..., N

    其中 H_N,s = Σ_{i=1}^N 1/i^s 是广义调和级数

    Args:
        s: 指数参数 (s > 1)
        N: 支撑上界（默认无穷）
    """

    def __init__(self, s: float = 2, N: int = None):
        self.s = s
        self.N = int(N) if N is not None else 10000
        if self.N < 1:
            raise ValueError("N must be at least 1")

        support = np.arange(1, self.N + 1, dtype=np.float64)
        weights = np.power(support, -self.s)

        self._H = float(np.sum(weights))
        self._pmf_values = weights / self._H
        self._cdf_values = np.cumsum(self._pmf_values)
        self._cdf_values[-1] = 1.0
        self._mean_value = float(np.dot(self._pmf_values, support))
        self._second_moment = float(np.dot(self._pmf_values, support * support))

    def pmf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k, dtype=float)
        valid = (k >= 1) & (k <= self.N) & (k == np.floor(k))
        if np.any(valid):
            indices = k[valid].astype(np.int64) - 1
            result[valid] = self._pmf_values[indices]
        return result if result.shape else float(result)

    def cdf(self, k):
        k = np.asarray(k, dtype=float)
        result = np.zeros_like(k)
        below = k < 1
        above = k >= self.N
        middle = (~below) & (~above)

        result[above] = 1.0
        if np.any(middle):
            indices = np.floor(k[middle]).astype(np.int64) - 1
            result[middle] = self._cdf_values[indices]

        return result if result.shape else float(result)

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)

        if size is None:
            size = 1
            single = True
        else:
            single = False

        u = np.random.uniform(0, 1, size)
        result = self.ppf(u)

        return int(result) if single else result

    def ppf(self, q):
        q = np.asarray(q, dtype=float)
        result = np.ones_like(q, dtype=int)

        result[q >= 1.0] = self.N
        valid = (q > 0.0) & (q < 1.0)
        if np.any(valid):
            indices = np.searchsorted(self._cdf_values, q[valid], side='left')
            result[valid] = indices + 1

        return result if result.shape else int(result)

    def mean(self):
        return self._mean_value

    def var(self):
        return self._second_moment - self._mean_value * self._mean_value


# ==================== 第五部分：多元分布 ====================

class MultivariateNormal:
    """
    多元正态分布

    f(x) = (2π)^(-k/2) |Σ|^(-1/2) exp(-1/2 (x-μ)'Σ^(-1)(x-μ))

    Args:
        mean: 均值向量 (k,)
        cov: 协方差矩阵 (k, k)

    Examples:
        >>> mvn = MultivariateNormal([0, 0], [[1, 0.5], [0.5, 1]])
        >>> mvn.pdf([0, 0])
        >>> mvn.rvs(size=100)
    """

    def __init__(self, mean: np.ndarray, cov: np.ndarray):
        self.mean = np.asarray(mean)
        self.cov = np.asarray(cov)
        self.k = len(mean)

        # 预计算
        self._cov_inv = np.linalg.inv(cov)
        self._cov_det = np.linalg.det(cov)
        self._log_norm = -0.5 * (self.k * np.log(2 * np.pi) + np.log(self._cov_det))

        # Cholesky 分解（用于采样）
        self._L = np.linalg.cholesky(cov)

    def pdf(self, x):
        x = np.asarray(x)
        if x.ndim == 1:
            x = x.reshape(1, -1)

        diff = x - self.mean
        mahal = np.sum(diff @ self._cov_inv * diff, axis=1)
        log_pdf = self._log_norm - 0.5 * mahal

        result = np.exp(log_pdf)
        return result[0] if len(result) == 1 else result

    def logpdf(self, x):
        x = np.asarray(x)
        if x.ndim == 1:
            x = x.reshape(1, -1)

        diff = x - self.mean
        mahal = np.sum(diff @ self._cov_inv * diff, axis=1)

        result = self._log_norm - 0.5 * mahal
        return result[0] if len(result) == 1 else result

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)

        if size is None:
            z = np.random.standard_normal(self.k)
            return self.mean + self._L @ z
        else:
            z = np.random.standard_normal((size, self.k))
            return self.mean + z @ self._L.T

    def entropy(self):
        return 0.5 * (self.k * (1 + np.log(2 * np.pi)) + np.log(self._cov_det))

    def marginal(self, indices):
        """获取边缘分布"""
        indices = np.asarray(indices)
        return MultivariateNormal(
            self.mean[indices],
            self.cov[np.ix_(indices, indices)]
        )

    def conditional(self, indices, given_indices, given_values):
        """获取条件分布"""
        given_values = np.asarray(given_values)

        mu1 = self.mean[indices]
        mu2 = self.mean[given_indices]

        S11 = self.cov[np.ix_(indices, indices)]
        S12 = self.cov[np.ix_(indices, given_indices)]
        S21 = self.cov[np.ix_(given_indices, indices)]
        S22 = self.cov[np.ix_(given_indices, given_indices)]

        S22_inv = np.linalg.inv(S22)

        cond_mean = mu1 + S12 @ S22_inv @ (given_values - mu2)
        cond_cov = S11 - S12 @ S22_inv @ S21

        return MultivariateNormal(cond_mean, cond_cov)


class Dirichlet:
    """
    Dirichlet 分布

    f(x) = (1/B(α)) ∏ x_i^(α_i-1)

    其中 B(α) = ∏Γ(α_i) / Γ(Σα_i)

    Args:
        alpha: 浓度参数向量 (k,)

    Examples:
        >>> dir = Dirichlet([1, 1, 1])  # 均匀分布在单纯形上
        >>> dir.rvs(size=10)
    """

    def __init__(self, alpha: np.ndarray):
        self.alpha = np.asarray(alpha)
        self.k = len(alpha)
        self.alpha0 = np.sum(alpha)

        # 归一化常数的对数
        self._log_B = np.sum([_log_gamma(a) for a in alpha]) - _log_gamma(self.alpha0)

    def pdf(self, x):
        x = np.asarray(x)
        if x.ndim == 1:
            x = x.reshape(1, -1)

        # 检查是否在单纯形上
        valid = (np.all(x > 0, axis=1) & (np.abs(np.sum(x, axis=1) - 1) < 1e-10))

        result = np.zeros(len(x))

        for i, xi in enumerate(x):
            if valid[i]:
                log_pdf = -self._log_B + np.sum((self.alpha - 1) * np.log(xi))
                result[i] = np.exp(log_pdf)

        return result[0] if len(result) == 1 else result

    def logpdf(self, x):
        x = np.asarray(x)
        if x.ndim == 1:
            x = x.reshape(1, -1)

        result = -self._log_B + np.sum((self.alpha - 1) * np.log(x), axis=1)
        return result[0] if len(result) == 1 else result

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)

        if size is None:
            # 使用 Gamma 分布采样
            y = np.array([np.random.gamma(a, 1) for a in self.alpha])
            return y / np.sum(y)
        else:
            result = np.zeros((size, self.k))
            for i in range(size):
                y = np.array([np.random.gamma(a, 1) for a in self.alpha])
                result[i] = y / np.sum(y)
            return result

    def mean(self):
        return self.alpha / self.alpha0

    def var(self):
        """返回对角方差"""
        return (self.alpha * (self.alpha0 - self.alpha)) / \
               (self.alpha0**2 * (self.alpha0 + 1))

    def entropy(self):
        psi_sum = sum(_digamma(a) for a in self.alpha)
        return self._log_B + (self.alpha0 - self.k) * _digamma(self.alpha0) - \
               np.sum((self.alpha - 1) * np.array([_digamma(a) for a in self.alpha]))


def _digamma(x: float) -> float:
    """Digamma 函数 ψ(x) = d/dx ln(Γ(x))"""
    # 使用渐近展开
    if x < 6:
        return _digamma(x + 1) - 1/x

    result = np.log(x) - 1/(2*x)
    x2 = x * x
    result -= 1/(12*x2)
    result += 1/(120*x2*x2)
    result -= 1/(252*x2*x2*x2)

    return result


class Multinomial:
    """
    多项分布

    P(X=x) = n! / (x_1!...x_k!) ∏ p_i^x_i

    Args:
        n: 试验次数
        p: 概率向量

    Examples:
        >>> mn = Multinomial(10, [0.2, 0.3, 0.5])
        >>> mn.rvs(size=5)
    """

    def __init__(self, n: int, p: np.ndarray):
        self.n = n
        self.p = np.asarray(p)
        self.k = len(p)

    def pmf(self, x):
        x = np.asarray(x)
        if x.ndim == 1:
            x = x.reshape(1, -1)

        result = np.zeros(len(x))

        for i, xi in enumerate(x):
            if np.sum(xi) == self.n and np.all(xi >= 0):
                log_pmf = _log_factorial(self.n)
                for j in range(self.k):
                    log_pmf -= _log_factorial(int(xi[j]))
                    if xi[j] > 0:
                        log_pmf += xi[j] * np.log(self.p[j])
                result[i] = np.exp(log_pmf)

        return result[0] if len(result) == 1 else result

    def rvs(self, size=None, random_state=None):
        if random_state is not None:
            np.random.seed(random_state)

        if size is None:
            return np.random.multinomial(self.n, self.p)
        else:
            return np.random.multinomial(self.n, self.p, size)

    def mean(self):
        return self.n * self.p

    def cov(self):
        result = np.zeros((self.k, self.k))
        for i in range(self.k):
            for j in range(self.k):
                if i == j:
                    result[i, j] = self.n * self.p[i] * (1 - self.p[i])
                else:
                    result[i, j] = -self.n * self.p[i] * self.p[j]
        return result


class Wishart:
    """
    Wishart 分布

    用于协方差矩阵的贝叶斯推断

    Args:
        df: 自由度 (ν > p - 1)
        scale: 尺度矩阵 (p x p)
    """

    def __init__(self, df: float, scale: np.ndarray):
        self.df = df
        self.scale = np.asarray(scale)
        self.p = scale.shape[0]

        # 预计算
        self._scale_chol = np.linalg.cholesky(scale)
        self._log_det_scale = np.log(np.linalg.det(scale))

    def rvs(self, size=None, random_state=None):
        """使用 Bartlett 分解采样"""
        if random_state is not None:
            np.random.seed(random_state)

        def sample_one():
            # Bartlett 分解
            A = np.zeros((self.p, self.p))

            for i in range(self.p):
                A[i, i] = np.sqrt(np.random.chisquare(self.df - i))
                for j in range(i):
                    A[i, j] = np.random.standard_normal()

            L = self._scale_chol @ A
            return L @ L.T

        if size is None:
            return sample_one()
        else:
            return np.array([sample_one() for _ in range(size)])

    def mean(self):
        return self.df * self.scale

    def mode(self):
        if self.df >= self.p + 1:
            return (self.df - self.p - 1) * self.scale
        return None


# ==================== 第六部分：scipy 兼容接口 ====================

# 静态类接口（兼容 scipy.stats 风格）

def _wrapper_shift_input(value, loc=0.0, scale=1.0):
    """Normalize wrapper inputs before applying loc/scale shifts."""
    shifted = (np.asarray(value, dtype=float) - loc) / scale
    if shifted.ndim == 0:
        return float(shifted)
    return shifted


def _wrapper_randint_dist(low, high):
    """Build a scipy.stats-style randint distribution with a half-open upper bound."""
    if high is None:
        raise TypeError("randint requires both low and high bounds")
    if high <= low:
        raise ValueError("randint requires high > low")
    return DiscreteUniform(int(low), int(high) - 1)


class norm:
    """正态分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Normal(loc, scale).pdf(x)

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Normal(loc, scale).cdf(x)

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return Normal(loc, scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return Normal(loc, scale).rvs(size, random_state)

    @staticmethod
    def fit(data):
        dist = Normal()
        return dist.fit(data)


class expon:
    """指数分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Exponential(1/scale).pdf(_wrapper_shift_input(x, loc=loc))

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Exponential(1/scale).cdf(_wrapper_shift_input(x, loc=loc))

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return loc + Exponential(1/scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return loc + Exponential(1/scale).rvs(size, random_state)


class gamma:
    """Gamma 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, a, loc=0, scale=1):
        return Gamma(a, scale).pdf(_wrapper_shift_input(x, loc=loc))

    @staticmethod
    def cdf(x, a, loc=0, scale=1):
        return Gamma(a, scale).cdf(_wrapper_shift_input(x, loc=loc))

    @staticmethod
    def ppf(q, a, loc=0, scale=1):
        return loc + Gamma(a, scale).ppf(q)

    @staticmethod
    def rvs(a, loc=0, scale=1, size=None, random_state=None):
        return loc + Gamma(a, scale).rvs(size, random_state)


class beta:
    """Beta 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, a, b, loc=0, scale=1):
        return Beta(a, b).pdf(_wrapper_shift_input(x, loc=loc, scale=scale)) / scale

    @staticmethod
    def cdf(x, a, b, loc=0, scale=1):
        return Beta(a, b).cdf(_wrapper_shift_input(x, loc=loc, scale=scale))

    @staticmethod
    def ppf(q, a, b, loc=0, scale=1):
        return loc + scale * Beta(a, b).ppf(q)

    @staticmethod
    def rvs(a, b, loc=0, scale=1, size=None, random_state=None):
        return loc + scale * Beta(a, b).rvs(size, random_state)


class t:
    """Student's t 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, df, loc=0, scale=1):
        return StudentT(df, loc, scale).pdf(x)

    @staticmethod
    def cdf(x, df, loc=0, scale=1):
        return StudentT(df, loc, scale).cdf(x)

    @staticmethod
    def ppf(q, df, loc=0, scale=1):
        return StudentT(df, loc, scale).ppf(q)

    @staticmethod
    def rvs(df, loc=0, scale=1, size=None, random_state=None):
        return StudentT(df, loc, scale).rvs(size, random_state)


class f:
    """F 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, dfn, dfd, loc=0, scale=1):
        return F(dfn, dfd).pdf(_wrapper_shift_input(x, loc=loc, scale=scale)) / scale

    @staticmethod
    def cdf(x, dfn, dfd, loc=0, scale=1):
        return F(dfn, dfd).cdf(_wrapper_shift_input(x, loc=loc, scale=scale))

    @staticmethod
    def ppf(q, dfn, dfd, loc=0, scale=1):
        return loc + scale * F(dfn, dfd).ppf(q)

    @staticmethod
    def rvs(dfn, dfd, loc=0, scale=1, size=None, random_state=None):
        return loc + scale * F(dfn, dfd).rvs(size, random_state)


class chi2:
    """卡方分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, df, loc=0, scale=1):
        return ChiSquare(df).pdf(_wrapper_shift_input(x, loc=loc, scale=scale)) / scale

    @staticmethod
    def cdf(x, df, loc=0, scale=1):
        return ChiSquare(df).cdf(_wrapper_shift_input(x, loc=loc, scale=scale))

    @staticmethod
    def ppf(q, df, loc=0, scale=1):
        return loc + scale * ChiSquare(df).ppf(q)

    @staticmethod
    def rvs(df, loc=0, scale=1, size=None, random_state=None):
        return loc + scale * ChiSquare(df).rvs(size, random_state)


class lognorm:
    """对数正态分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, s, loc=0, scale=1):
        x = np.asarray(x, dtype=float)
        y = (x - loc) / scale
        return LogNormal(0, s).pdf(y) / scale

    @staticmethod
    def cdf(x, s, loc=0, scale=1):
        x = np.asarray(x, dtype=float)
        y = (x - loc) / scale
        return LogNormal(0, s).cdf(y)

    @staticmethod
    def ppf(q, s, loc=0, scale=1):
        return loc + scale * LogNormal(0, s).ppf(q)

    @staticmethod
    def rvs(s, loc=0, scale=1, size=None, random_state=None):
        return loc + scale * LogNormal(0, s).rvs(size, random_state)

    @staticmethod
    def fit(data):
        data = np.asarray(data, dtype=float)
        log_data = np.log(data)
        return np.std(log_data, ddof=1), 0, np.exp(np.mean(log_data))


class weibull:
    """Weibull 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, c, loc=0, scale=1):
        x = np.asarray(x, dtype=float)
        y = (x - loc) / scale
        return Weibull(c, 1).pdf(y) / scale

    @staticmethod
    def cdf(x, c, loc=0, scale=1):
        x = np.asarray(x, dtype=float)
        y = (x - loc) / scale
        return Weibull(c, 1).cdf(y)

    @staticmethod
    def ppf(q, c, loc=0, scale=1):
        return loc + scale * Weibull(c, 1).ppf(q)

    @staticmethod
    def rvs(c, loc=0, scale=1, size=None, random_state=None):
        return loc + scale * Weibull(c, 1).rvs(size, random_state)


class pareto:
    """Pareto 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, b, loc=0, scale=1):
        x = np.asarray(x, dtype=float)
        y = (x - loc) / scale
        return Pareto(b, 1).pdf(y) / scale

    @staticmethod
    def cdf(x, b, loc=0, scale=1):
        x = np.asarray(x, dtype=float)
        y = (x - loc) / scale
        return Pareto(b, 1).cdf(y)

    @staticmethod
    def ppf(q, b, loc=0, scale=1):
        return loc + scale * Pareto(b, 1).ppf(q)

    @staticmethod
    def rvs(b, loc=0, scale=1, size=None, random_state=None):
        return loc + scale * Pareto(b, 1).rvs(size, random_state)


class cauchy:
    """柯西分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Cauchy(loc, scale).pdf(x)

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Cauchy(loc, scale).cdf(x)

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return Cauchy(loc, scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return Cauchy(loc, scale).rvs(size, random_state)


class laplace:
    """拉普拉斯分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Laplace(loc, scale).pdf(x)

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Laplace(loc, scale).cdf(x)

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return Laplace(loc, scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return Laplace(loc, scale).rvs(size, random_state)


class triang:
    """三角分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, c, loc=0, scale=1):
        return Triangular(0.0, 1.0, c).pdf(_wrapper_shift_input(x, loc=loc, scale=scale)) / scale

    @staticmethod
    def cdf(x, c, loc=0, scale=1):
        return Triangular(0.0, 1.0, c).cdf(_wrapper_shift_input(x, loc=loc, scale=scale))

    @staticmethod
    def ppf(q, c, loc=0, scale=1):
        return loc + scale * Triangular(0.0, 1.0, c).ppf(q)

    @staticmethod
    def rvs(c, loc=0, scale=1, size=None, random_state=None):
        return loc + scale * Triangular(0.0, 1.0, c).rvs(size, random_state)


class rayleigh:
    """瑞利分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Rayleigh(scale).pdf(np.asarray(x, dtype=float) - loc)

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Rayleigh(scale).cdf(np.asarray(x, dtype=float) - loc)

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return loc + Rayleigh(scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return loc + Rayleigh(scale).rvs(size, random_state)


class logistic:
    """Logistic 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Logistic(loc, scale).pdf(x)

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Logistic(loc, scale).cdf(x)

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return Logistic(loc, scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return Logistic(loc, scale).rvs(size, random_state)


class gumbel_r:
    """Gumbel 右偏分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Gumbel(loc, scale).pdf(x)

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Gumbel(loc, scale).cdf(x)

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return Gumbel(loc, scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return Gumbel(loc, scale).rvs(size, random_state)


class invgamma:
    """逆 Gamma 分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, a, loc=0, scale=1):
        return InverseGamma(a, scale).pdf(np.asarray(x, dtype=float) - loc)

    @staticmethod
    def cdf(x, a, loc=0, scale=1):
        return InverseGamma(a, scale).cdf(np.asarray(x, dtype=float) - loc)

    @staticmethod
    def ppf(q, a, loc=0, scale=1):
        return loc + InverseGamma(a, scale).ppf(q)

    @staticmethod
    def rvs(a, loc=0, scale=1, size=None, random_state=None):
        return loc + InverseGamma(a, scale).rvs(size, random_state)


class invgauss:
    """逆高斯分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, mu, loc=0, scale=1):
        return InverseGaussian(mu * scale, scale).pdf(np.asarray(x, dtype=float) - loc)

    @staticmethod
    def cdf(x, mu, loc=0, scale=1):
        return InverseGaussian(mu * scale, scale).cdf(np.asarray(x, dtype=float) - loc)

    @staticmethod
    def ppf(q, mu, loc=0, scale=1):
        return loc + InverseGaussian(mu * scale, scale).ppf(q)

    @staticmethod
    def rvs(mu, loc=0, scale=1, size=None, random_state=None):
        return loc + InverseGaussian(mu * scale, scale).rvs(size, random_state)


class uniform:
    """均匀分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pdf(x, loc=0, scale=1):
        return Uniform(loc, loc + scale).pdf(x)

    @staticmethod
    def cdf(x, loc=0, scale=1):
        return Uniform(loc, loc + scale).cdf(x)

    @staticmethod
    def ppf(q, loc=0, scale=1):
        return Uniform(loc, loc + scale).ppf(q)

    @staticmethod
    def rvs(loc=0, scale=1, size=None, random_state=None):
        return Uniform(loc, loc + scale).rvs(size, random_state)


class binom:
    """二项分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pmf(k, n, p, loc=0):
        return Binomial(n, p).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, n, p, loc=0):
        return Binomial(n, p).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, n, p, loc=0):
        return loc + Binomial(n, p).ppf(q)

    @staticmethod
    def rvs(n, p, loc=0, size=None, random_state=None):
        return loc + Binomial(n, p).rvs(size, random_state)


class poisson:
    """泊松分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pmf(k, mu, loc=0):
        return Poisson(mu).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, mu, loc=0):
        return Poisson(mu).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, mu, loc=0):
        return loc + Poisson(mu).ppf(q)

    @staticmethod
    def rvs(mu, loc=0, size=None, random_state=None):
        return loc + Poisson(mu).rvs(size, random_state)


class geom:
    """几何分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pmf(k, p, loc=0):
        return Geometric(p).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, p, loc=0):
        return Geometric(p).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, p, loc=0):
        return loc + Geometric(p).ppf(q)

    @staticmethod
    def rvs(p, loc=0, size=None, random_state=None):
        return loc + Geometric(p).rvs(size, random_state)


class nbinom:
    """负二项分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pmf(k, n, p, loc=0):
        return NegativeBinomial(n, p).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, n, p, loc=0):
        return NegativeBinomial(n, p).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, n, p, loc=0):
        return loc + NegativeBinomial(n, p).ppf(q)

    @staticmethod
    def rvs(n, p, loc=0, size=None, random_state=None):
        return loc + NegativeBinomial(n, p).rvs(size, random_state)


class hypergeom:
    """超几何分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pmf(k, M, n, N, loc=0):
        return Hypergeometric(M, n, N).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, M, n, N, loc=0):
        return Hypergeometric(M, n, N).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, M, n, N, loc=0):
        return loc + Hypergeometric(M, n, N).ppf(q)

    @staticmethod
    def rvs(M, n, N, loc=0, size=None, random_state=None):
        return loc + Hypergeometric(M, n, N).rvs(size, random_state)


class bernoulli:
    """伯努利分布（scipy.stats 兼容接口）"""

    @staticmethod
    def pmf(k, p, loc=0):
        return Bernoulli(p).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, p, loc=0):
        return Bernoulli(p).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, p, loc=0):
        return loc + Bernoulli(p).ppf(q)

    @staticmethod
    def rvs(p, loc=0, size=None, random_state=None):
        return loc + Bernoulli(p).rvs(size, random_state)


class randint:
    """离散均匀分布（scipy.stats.randint 兼容接口）"""

    @staticmethod
    def pmf(k, low, high=None, loc=0):
        return _wrapper_randint_dist(low, high).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, low, high=None, loc=0):
        return _wrapper_randint_dist(low, high).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, low, high=None, loc=0):
        return loc + _wrapper_randint_dist(low, high).ppf(q)

    @staticmethod
    def rvs(low, high=None, loc=0, size=None, random_state=None):
        return loc + _wrapper_randint_dist(low, high).rvs(size, random_state)


class zipf:
    """Zipf 分布（scipy.stats 兼容接口，默认使用有限支撑近似）"""

    @staticmethod
    def pmf(k, a, loc=0, support_size=None):
        return Zipf(a, N=support_size).pmf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def cdf(k, a, loc=0, support_size=None):
        return Zipf(a, N=support_size).cdf(_wrapper_shift_input(k, loc=loc))

    @staticmethod
    def ppf(q, a, loc=0, support_size=None):
        return loc + Zipf(a, N=support_size).ppf(q)

    @staticmethod
    def rvs(a, loc=0, support_size=None, size=None, random_state=None):
        return loc + Zipf(a, N=support_size).rvs(size, random_state)


def pdf(dist, x, *args, **kwargs):
    """调用分布对象或 scipy 风格包装器的 pdf/pmf。"""
    if hasattr(dist, 'pdf'):
        return dist.pdf(x, *args, **kwargs)
    if hasattr(dist, 'pmf'):
        return dist.pmf(x, *args, **kwargs)
    raise AttributeError("distribution does not provide pdf or pmf")


def cdf(dist, x, *args, **kwargs):
    """调用分布对象或 scipy 风格包装器的 cdf。"""
    if hasattr(dist, 'cdf'):
        return dist.cdf(x, *args, **kwargs)
    raise AttributeError("distribution does not provide cdf")


def ppf(dist, q, *args, **kwargs):
    """调用分布对象或 scipy 风格包装器的 ppf。"""
    if hasattr(dist, 'ppf'):
        return dist.ppf(q, *args, **kwargs)
    raise AttributeError("distribution does not provide ppf")


def rvs(dist, *args, **kwargs):
    """调用分布对象或 scipy 风格包装器的 rvs。"""
    if hasattr(dist, 'rvs'):
        return dist.rvs(*args, **kwargs)
    raise AttributeError("distribution does not provide rvs")


# ==================== 导出 ====================

__all__ = [
    # 特殊函数
    '_gamma_function', '_log_gamma', '_beta_function',
    '_erf', '_erfc', '_erf_inv',
    '_incomplete_gamma_lower', '_incomplete_gamma_upper',
    '_incomplete_beta', '_factorial', '_binomial_coeff',

    # 基类
    'Distribution', 'DiscreteDistribution',

    # 连续分布类
    'Normal', 'LogNormal', 'Exponential', 'Gamma', 'Weibull',
    'ChiSquare', 'Beta', 'Uniform', 'Cauchy', 'Laplace',
    'StudentT', 'F', 'Triangular', 'Rayleigh', 'Pareto',
    'Logistic', 'Gumbel', 'InverseGamma', 'InverseGaussian',

    # 离散分布类
    'Bernoulli', 'Binomial', 'Poisson', 'Geometric',
    'NegativeBinomial', 'Hypergeometric', 'DiscreteUniform', 'Zipf',

    # 多元分布类
    'MultivariateNormal', 'Dirichlet', 'Multinomial', 'Wishart',

    # scipy 兼容接口
    'norm', 'expon', 'gamma', 'beta', 't', 'f', 'chi2', 'lognorm',
    'weibull', 'pareto', 'cauchy', 'laplace', 'triang', 'rayleigh',
    'logistic', 'gumbel_r', 'invgamma', 'invgauss', 'uniform',
    'binom', 'poisson', 'geom', 'nbinom', 'hypergeom', 'bernoulli',
    'randint', 'zipf',
    'pdf', 'cdf', 'ppf', 'rvs',
]
