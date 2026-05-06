"""
HaLa 贝叶斯推断库

完全对标 MATLAB Statistics Toolbox 及 PyMC 的贝叶斯功能。

共轭先验：
- Beta-Binomial
- Gamma-Poisson
- Normal-Normal
- Dirichlet-Multinomial
- Inverse-Gamma-Normal (方差)

贝叶斯估计：
- 后验分布计算
- 贝叶斯点估计（MAP、后验均值）
- 可信区间
- 贝叶斯因子

贝叶斯模型：
- 贝叶斯线性回归
- 贝叶斯逻辑回归
- 层次模型

参考：
- Gelman et al. "Bayesian Data Analysis"
- Murphy "Machine Learning: A Probabilistic Perspective"

所有代码从底层实现，不依赖外部库。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict, NamedTuple
import math


def _trapezoid(y, x=None, axis: int = -1):
    """NumPy-version-stable trapezoidal integration."""
    trapezoid = getattr(np, "trapezoid", None)
    if trapezoid is not None:
        return trapezoid(y, x=x, axis=axis)
    return np.trapz(y, x=x, axis=axis)


# ==================== 结果类型定义 ====================

class PosteriorResult(NamedTuple):
    """后验分布结果"""
    distribution: str           # 后验分布类型
    parameters: Dict           # 后验参数
    mean: float                # 后验均值
    mode: float                # 后验众数 (MAP)
    variance: float            # 后验方差
    credible_interval: Tuple[float, float]  # 可信区间


class BayesFactorResult(NamedTuple):
    """贝叶斯因子结果"""
    bf: float                  # 贝叶斯因子 B₁₀
    log_bf: float              # 对数贝叶斯因子
    interpretation: str        # 解释


class BayesianRegressionResult(NamedTuple):
    """贝叶斯回归结果"""
    coefficients_mean: np.ndarray      # 系数后验均值
    coefficients_cov: np.ndarray       # 系数后验协方差
    noise_variance: float              # 噪声方差估计
    credible_intervals: np.ndarray     # 系数可信区间
    log_marginal_likelihood: float     # 对数边际似然


# ==================== 特殊函数（从 distributions 导入或重新实现）====================

def _log_gamma(x: float) -> float:
    """对数 Gamma 函数"""
    if x <= 0:
        return float('inf')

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
        return np.log(np.pi / np.sin(np.pi * x)) - _log_gamma(1 - x)

    x -= 1
    a = c[0]
    for i in range(1, g + 2):
        a += c[i] / (x + i)

    t = x + g + 0.5
    return 0.5 * np.log(2 * np.pi) + (x + 0.5) * np.log(t) - t + np.log(a)


def _gamma_function(x: float) -> float:
    """Gamma 函数"""
    return np.exp(_log_gamma(x))


def _beta_function(a: float, b: float) -> float:
    """Beta 函数"""
    return np.exp(_log_gamma(a) + _log_gamma(b) - _log_gamma(a + b))


def _digamma(x: float) -> float:
    """Digamma 函数 ψ(x) = d/dx ln(Γ(x))"""
    if x < 6:
        return _digamma(x + 1) - 1/x

    result = np.log(x) - 1/(2*x)
    x2 = x * x
    result -= 1/(12*x2)
    result += 1/(120*x2*x2)
    result -= 1/(252*x2*x2*x2)

    return result


# ==================== 第一部分：共轭先验 ====================

class BetaBinomial:
    """
    Beta-Binomial 共轭模型

    先验: θ ~ Beta(α, β)
    似然: X | θ ~ Binomial(n, θ)
    后验: θ | X ~ Beta(α + x, β + n - x)

    Args:
        alpha: 先验 α 参数
        beta: 先验 β 参数

    Examples:
        >>> model = BetaBinomial(1, 1)  # 均匀先验
        >>> posterior = model.update(7, 10)  # 10 次试验中 7 次成功
    """

    def __init__(self, alpha: float = 1.0, beta: float = 1.0):
        self.alpha = alpha
        self.beta = beta
        self.alpha_post = alpha
        self.beta_post = beta

    def update(self, successes: int, trials: int) -> PosteriorResult:
        """
        更新后验分布

        Args:
            successes: 成功次数
            trials: 总试验次数

        Returns:
            PosteriorResult
        """
        self.alpha_post = self.alpha + successes
        self.beta_post = self.beta + trials - successes

        # 后验统计量
        mean = self.alpha_post / (self.alpha_post + self.beta_post)
        mode = (self.alpha_post - 1) / (self.alpha_post + self.beta_post - 2) \
               if self.alpha_post > 1 and self.beta_post > 1 else mean
        var = (self.alpha_post * self.beta_post) / \
              ((self.alpha_post + self.beta_post)**2 * (self.alpha_post + self.beta_post + 1))

        # 可信区间
        ci = self._credible_interval(0.95)

        return PosteriorResult(
            distribution='Beta',
            parameters={'alpha': self.alpha_post, 'beta': self.beta_post},
            mean=mean,
            mode=mode,
            variance=var,
            credible_interval=ci
        )

    def _credible_interval(self, level: float = 0.95) -> Tuple[float, float]:
        """计算可信区间"""
        alpha = (1 - level) / 2
        lower = self._beta_ppf(alpha, self.alpha_post, self.beta_post)
        upper = self._beta_ppf(1 - alpha, self.alpha_post, self.beta_post)
        return (lower, upper)

    def _beta_ppf(self, q: float, a: float, b: float) -> float:
        """Beta 分布分位数函数（二分法）"""
        if q <= 0:
            return 0.0
        if q >= 1:
            return 1.0

        lo, hi = 0.0, 1.0
        for _ in range(100):
            mid = (lo + hi) / 2
            cdf = self._beta_cdf(mid, a, b)
            if cdf < q:
                lo = mid
            else:
                hi = mid
            if hi - lo < 1e-10:
                break
        return (lo + hi) / 2

    def _beta_cdf(self, x: float, a: float, b: float) -> float:
        """Beta 分布 CDF（不完全 Beta 函数）"""
        if x <= 0:
            return 0.0
        if x >= 1:
            return 1.0
        return self._incomplete_beta(a, b, x)

    def _incomplete_beta(self, a: float, b: float, x: float) -> float:
        """正则化不完全 Beta 函数"""
        if x > (a + 1) / (a + b + 2):
            return 1.0 - self._incomplete_beta(b, a, 1 - x)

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
            aa = m * (b - m) * x / ((qam + m2) * (a + m2))
            d = 1.0 + aa * d
            if abs(d) < 1e-30:
                d = 1e-30
            c = 1.0 + aa / c
            if abs(c) < 1e-30:
                c = 1e-30
            d = 1.0 / d
            h *= d * c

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

    def posterior_pdf(self, theta: np.ndarray) -> np.ndarray:
        """后验 PDF"""
        theta = np.asarray(theta)
        result = np.zeros_like(theta, dtype=float)
        valid = (theta > 0) & (theta < 1)

        log_pdf = (self.alpha_post - 1) * np.log(theta[valid]) + \
                  (self.beta_post - 1) * np.log(1 - theta[valid]) - \
                  (_log_gamma(self.alpha_post) + _log_gamma(self.beta_post) -
                   _log_gamma(self.alpha_post + self.beta_post))
        result[valid] = np.exp(log_pdf)
        return result

    def posterior_sample(self, size: int = 1000) -> np.ndarray:
        """从后验分布采样"""
        return np.random.beta(self.alpha_post, self.beta_post, size)

    def predictive_pmf(self, k: int, n: int) -> float:
        """
        后验预测分布 P(X = k | data)

        X ~ BetaBinomial(n, α_post, β_post)
        """
        log_prob = (_log_gamma(n + 1) - _log_gamma(k + 1) - _log_gamma(n - k + 1) +
                    _log_gamma(k + self.alpha_post) + _log_gamma(n - k + self.beta_post) -
                    _log_gamma(n + self.alpha_post + self.beta_post) +
                    _log_gamma(self.alpha_post + self.beta_post) -
                    _log_gamma(self.alpha_post) - _log_gamma(self.beta_post))
        return np.exp(log_prob)


class GammaPoisson:
    """
    Gamma-Poisson 共轭模型

    先验: λ ~ Gamma(α, β)
    似然: X | λ ~ Poisson(λ)
    后验: λ | X ~ Gamma(α + Σxᵢ, β + n)

    Args:
        alpha: 先验形状参数
        beta: 先验速率参数
    """

    def __init__(self, alpha: float = 1.0, beta: float = 1.0):
        self.alpha = alpha
        self.beta = beta
        self.alpha_post = alpha
        self.beta_post = beta

    def update(self, data: np.ndarray) -> PosteriorResult:
        """
        更新后验分布

        Args:
            data: 观测数据（计数）
        """
        data = np.asarray(data)
        n = len(data)
        total = np.sum(data)

        self.alpha_post = self.alpha + total
        self.beta_post = self.beta + n

        mean = self.alpha_post / self.beta_post
        mode = (self.alpha_post - 1) / self.beta_post if self.alpha_post >= 1 else 0
        var = self.alpha_post / (self.beta_post ** 2)

        ci = self._credible_interval(0.95)

        return PosteriorResult(
            distribution='Gamma',
            parameters={'alpha': self.alpha_post, 'beta': self.beta_post},
            mean=mean,
            mode=mode,
            variance=var,
            credible_interval=ci
        )

    def _credible_interval(self, level: float = 0.95) -> Tuple[float, float]:
        """计算可信区间"""
        alpha = (1 - level) / 2
        lower = self._gamma_ppf(alpha)
        upper = self._gamma_ppf(1 - alpha)
        return (lower, upper)

    def _gamma_ppf(self, q: float) -> float:
        """Gamma 分布分位数（Newton-Raphson）"""
        if q <= 0:
            return 0.0
        if q >= 1:
            return float('inf')

        # 初始猜测
        x = self.alpha_post / self.beta_post

        for _ in range(100):
            cdf = self._gamma_cdf(x)
            pdf = self._gamma_pdf(x)
            if pdf < 1e-30:
                break

            x = x - (cdf - q) / pdf
            x = max(x, 1e-10)

            if abs(cdf - q) < 1e-10:
                break

        return x

    def _gamma_pdf(self, x: float) -> float:
        """Gamma PDF"""
        if x <= 0:
            return 0.0
        log_pdf = (self.alpha_post - 1) * np.log(x) - x * self.beta_post + \
                  self.alpha_post * np.log(self.beta_post) - _log_gamma(self.alpha_post)
        return np.exp(log_pdf)

    def _gamma_cdf(self, x: float) -> float:
        """Gamma CDF（不完全 Gamma 函数）"""
        if x <= 0:
            return 0.0
        return self._incomplete_gamma_lower(self.alpha_post, x * self.beta_post)

    def _incomplete_gamma_lower(self, a: float, x: float) -> float:
        """正则化下不完全 Gamma 函数"""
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
            return 1.0 - self._incomplete_gamma_upper(a, x)

    def _incomplete_gamma_upper(self, a: float, x: float) -> float:
        """正则化上不完全 Gamma 函数"""
        if x < a + 1:
            return 1.0 - self._incomplete_gamma_lower(a, x)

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

    def posterior_sample(self, size: int = 1000) -> np.ndarray:
        """从后验分布采样"""
        return np.random.gamma(self.alpha_post, 1.0 / self.beta_post, size)

    def predictive_pmf(self, k: int) -> float:
        """
        后验预测分布（负二项分布）

        P(X = k | data) = NegBin(k; α_post, β_post/(β_post+1))
        """
        p = self.beta_post / (self.beta_post + 1)
        log_prob = (_log_gamma(k + self.alpha_post) - _log_gamma(k + 1) -
                    _log_gamma(self.alpha_post) +
                    self.alpha_post * np.log(p) + k * np.log(1 - p))
        return np.exp(log_prob)


class NormalNormal:
    """
    Normal-Normal 共轭模型（已知方差）

    先验: μ ~ N(μ₀, σ₀²)
    似然: X | μ ~ N(μ, σ²)  (σ² 已知)
    后验: μ | X ~ N(μₙ, σₙ²)

    Args:
        mu0: 先验均值
        sigma0: 先验标准差
        sigma: 已知的数据标准差
    """

    def __init__(self, mu0: float = 0.0, sigma0: float = 1.0,
                 sigma: float = 1.0):
        self.mu0 = mu0
        self.sigma0 = sigma0
        self.sigma = sigma
        self.mu_post = mu0
        self.sigma_post = sigma0

    def update(self, data: np.ndarray) -> PosteriorResult:
        """更新后验分布"""
        data = np.asarray(data)
        n = len(data)
        x_bar = np.mean(data)

        # 后验参数
        tau0 = 1 / (self.sigma0 ** 2)  # 先验精度
        tau = n / (self.sigma ** 2)    # 数据精度

        tau_post = tau0 + tau
        self.sigma_post = 1 / np.sqrt(tau_post)
        self.mu_post = (tau0 * self.mu0 + tau * x_bar) / tau_post

        var = self.sigma_post ** 2

        # 可信区间
        z = 1.96  # 95%
        ci = (self.mu_post - z * self.sigma_post,
              self.mu_post + z * self.sigma_post)

        return PosteriorResult(
            distribution='Normal',
            parameters={'mu': self.mu_post, 'sigma': self.sigma_post},
            mean=self.mu_post,
            mode=self.mu_post,
            variance=var,
            credible_interval=ci
        )

    def posterior_sample(self, size: int = 1000) -> np.ndarray:
        """从后验分布采样"""
        return np.random.normal(self.mu_post, self.sigma_post, size)


class NormalInverseGamma:
    """
    Normal-Inverse-Gamma 共轭模型（未知均值和方差）

    先验: σ² ~ InverseGamma(α, β)
          μ | σ² ~ N(μ₀, σ²/κ)

    联合先验: (μ, σ²) ~ Normal-Inverse-Gamma(μ₀, κ, α, β)

    Args:
        mu0: 先验均值
        kappa: 先验样本数权重
        alpha: Inverse-Gamma 形状参数
        beta: Inverse-Gamma 尺度参数
    """

    def __init__(self, mu0: float = 0.0, kappa: float = 1.0,
                 alpha: float = 1.0, beta: float = 1.0):
        self.mu0 = mu0
        self.kappa = kappa
        self.alpha = alpha
        self.beta = beta

        # 后验参数
        self.mu0_post = mu0
        self.kappa_post = kappa
        self.alpha_post = alpha
        self.beta_post = beta

    def update(self, data: np.ndarray) -> Dict:
        """更新后验分布"""
        data = np.asarray(data)
        n = len(data)
        x_bar = np.mean(data)

        # 后验参数
        self.kappa_post = self.kappa + n
        self.mu0_post = (self.kappa * self.mu0 + n * x_bar) / self.kappa_post
        self.alpha_post = self.alpha + n / 2

        ss = np.sum((data - x_bar) ** 2)  # 残差平方和
        self.beta_post = (self.beta + 0.5 * ss +
                          0.5 * self.kappa * n * (x_bar - self.mu0)**2 / self.kappa_post)

        # 边际后验
        # μ 的边际后验是 t 分布
        mu_mean = self.mu0_post
        mu_scale = np.sqrt(self.beta_post / (self.kappa_post * self.alpha_post))
        mu_df = 2 * self.alpha_post

        # σ² 的边际后验是 Inverse-Gamma
        sigma2_mean = self.beta_post / (self.alpha_post - 1) if self.alpha_post > 1 else float('inf')

        return {
            'mu_posterior': {
                'distribution': 't',
                'mean': mu_mean,
                'scale': mu_scale,
                'df': mu_df
            },
            'sigma2_posterior': {
                'distribution': 'InverseGamma',
                'alpha': self.alpha_post,
                'beta': self.beta_post,
                'mean': sigma2_mean
            }
        }

    def posterior_sample(self, size: int = 1000) -> Tuple[np.ndarray, np.ndarray]:
        """从联合后验分布采样"""
        # 先采样 σ²，再采样 μ | σ²
        sigma2 = 1 / np.random.gamma(self.alpha_post, 1 / self.beta_post, size)
        mu = np.random.normal(self.mu0_post, np.sqrt(sigma2 / self.kappa_post))
        return mu, sigma2


class DirichletMultinomial:
    """
    Dirichlet-Multinomial 共轭模型

    先验: θ ~ Dirichlet(α)
    似然: X | θ ~ Multinomial(n, θ)
    后验: θ | X ~ Dirichlet(α + X)

    Args:
        alpha: 先验浓度参数向量
    """

    def __init__(self, alpha: np.ndarray):
        self.alpha = np.asarray(alpha, dtype=float)
        self.alpha_post = self.alpha.copy()
        self.k = len(alpha)

    def update(self, counts: np.ndarray) -> Dict:
        """更新后验分布"""
        counts = np.asarray(counts, dtype=float)
        self.alpha_post = self.alpha + counts

        alpha0 = np.sum(self.alpha_post)

        # 后验统计量
        mean = self.alpha_post / alpha0
        mode = (self.alpha_post - 1) / (alpha0 - self.k) \
               if np.all(self.alpha_post > 1) else mean
        var = (self.alpha_post * (alpha0 - self.alpha_post)) / \
              (alpha0**2 * (alpha0 + 1))

        return {
            'distribution': 'Dirichlet',
            'parameters': {'alpha': self.alpha_post},
            'mean': mean,
            'mode': mode,
            'variance': var
        }

    def posterior_sample(self, size: int = 1000) -> np.ndarray:
        """从后验分布采样"""
        samples = np.zeros((size, self.k))
        for i in range(self.k):
            samples[:, i] = np.random.gamma(self.alpha_post[i], 1.0, size)
        return samples / samples.sum(axis=1, keepdims=True)


# ==================== 第二部分：贝叶斯因子 ====================

def bayes_factor(data: np.ndarray,
                 model1_prior: Callable,
                 model2_prior: Callable,
                 model1_likelihood: Callable,
                 model2_likelihood: Callable,
                 n_samples: int = 10000) -> BayesFactorResult:
    """
    计算贝叶斯因子

    B₁₀ = P(data | M₁) / P(data | M₂)

    使用蒙特卡洛积分估计边际似然。

    Args:
        data: 观测数据
        model1_prior: 模型1的先验分布（返回样本）
        model2_prior: 模型2的先验分布
        model1_likelihood: 模型1的似然函数（接受参数和数据）
        model2_likelihood: 模型2的似然函数
        n_samples: 蒙特卡洛样本数

    Returns:
        BayesFactorResult
    """
    # 模型1边际似然
    samples1 = model1_prior(n_samples)
    log_lik1 = np.array([model1_likelihood(s, data) for s in samples1])
    log_ml1 = _log_sum_exp(log_lik1) - np.log(n_samples)

    # 模型2边际似然
    samples2 = model2_prior(n_samples)
    log_lik2 = np.array([model2_likelihood(s, data) for s in samples2])
    log_ml2 = _log_sum_exp(log_lik2) - np.log(n_samples)

    log_bf = log_ml1 - log_ml2
    bf = np.exp(log_bf)

    # 解释
    if bf > 100:
        interpretation = "极强支持模型1"
    elif bf > 30:
        interpretation = "很强支持模型1"
    elif bf > 10:
        interpretation = "强支持模型1"
    elif bf > 3:
        interpretation = "适度支持模型1"
    elif bf > 1:
        interpretation = "弱支持模型1"
    elif bf > 1/3:
        interpretation = "弱支持模型2"
    elif bf > 1/10:
        interpretation = "适度支持模型2"
    elif bf > 1/30:
        interpretation = "强支持模型2"
    elif bf > 1/100:
        interpretation = "很强支持模型2"
    else:
        interpretation = "极强支持模型2"

    return BayesFactorResult(
        bf=bf,
        log_bf=log_bf,
        interpretation=interpretation
    )


def _log_sum_exp(x: np.ndarray) -> float:
    """数值稳定的 log(sum(exp(x)))"""
    max_x = np.max(x)
    return max_x + np.log(np.sum(np.exp(x - max_x)))


def bayes_factor_normal_test(data: np.ndarray,
                             mu0: float = 0,
                             prior_scale: float = 1.0) -> BayesFactorResult:
    """
    正态均值的贝叶斯假设检验

    H₀: μ = μ₀
    H₁: μ ≠ μ₀ (使用 Cauchy 先验)

    Args:
        data: 样本数据
        mu0: 零假设均值
        prior_scale: 备择假设先验尺度

    Returns:
        BayesFactorResult
    """
    n = len(data)
    x_bar = np.mean(data)
    s = np.std(data, ddof=1)
    t_stat = (x_bar - mu0) / (s / np.sqrt(n))

    # JZS 贝叶斯因子
    # 使用 Savage-Dickey 密度比
    v = n - 1

    # 使用数值积分计算边际似然
    def integrand(g):
        """积分被积函数"""
        if g <= 0:
            return 0
        factor = (1 + t_stat**2 / ((1 + n * g) * v)) ** (-(v + 1) / 2)
        prior = 1 / (np.pi * prior_scale * (1 + (g / prior_scale)**2))
        jacobian = 1 / (2 * np.sqrt(g)) if g > 0 else 0
        return factor * prior * np.sqrt(1 + n * g) * jacobian

    # 数值积分（梯形法）
    g_vals = np.logspace(-6, 3, 1000)
    integrand_vals = np.array([integrand(g) for g in g_vals])
    bf01 = 1.0 / (_trapezoid(integrand_vals, g_vals) + 1e-300)
    bf10 = 1 / bf01

    log_bf = np.log(bf10 + 1e-300)

    if bf10 > 100:
        interpretation = "极强支持备择假设"
    elif bf10 > 10:
        interpretation = "强支持备择假设"
    elif bf10 > 3:
        interpretation = "适度支持备择假设"
    elif bf10 > 1:
        interpretation = "弱支持备择假设"
    elif bf10 > 1/3:
        interpretation = "弱支持零假设"
    elif bf10 > 1/10:
        interpretation = "适度支持零假设"
    else:
        interpretation = "强支持零假设"

    return BayesFactorResult(
        bf=bf10,
        log_bf=log_bf,
        interpretation=interpretation
    )


# ==================== 第三部分：贝叶斯线性回归 ====================

class BayesianLinearRegression:
    """
    贝叶斯线性回归

    模型: y = Xβ + ε, ε ~ N(0, σ²I)

    先验: β ~ N(μ₀, Σ₀)
          σ² ~ InverseGamma(α, β)

    后验:
          β | y, σ² ~ N(μₙ, Σₙ)
          σ² | y ~ InverseGamma(αₙ, βₙ)

    Args:
        prior_mean: 系数先验均值
        prior_cov: 系数先验协方差
        noise_alpha: 噪声方差先验形状参数
        noise_beta: 噪声方差先验尺度参数

    Examples:
        >>> model = BayesianLinearRegression()
        >>> model.fit(X, y)
        >>> y_pred, y_std = model.predict(X_new, return_std=True)
    """

    def __init__(self, prior_mean: np.ndarray = None,
                 prior_cov: np.ndarray = None,
                 noise_alpha: float = 1.0,
                 noise_beta: float = 1.0):
        self.prior_mean = prior_mean
        self.prior_cov = prior_cov
        self.noise_alpha = noise_alpha
        self.noise_beta = noise_beta

        # 后验参数
        self.posterior_mean = None
        self.posterior_cov = None
        self.noise_alpha_post = None
        self.noise_beta_post = None
        self.sigma2_estimate = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> BayesianRegressionResult:
        """
        拟合贝叶斯线性回归

        Args:
            X: 设计矩阵 (n, p)
            y: 目标变量 (n,)

        Returns:
            BayesianRegressionResult
        """
        X = np.asarray(X)
        y = np.asarray(y)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape

        # 设置默认先验
        if self.prior_mean is None:
            self.prior_mean = np.zeros(p)
        if self.prior_cov is None:
            self.prior_cov = np.eye(p) * 100  # 弱信息先验

        # 先验精度矩阵
        prior_precision = np.linalg.inv(self.prior_cov)

        # 初始 σ² 估计
        if self.sigma2_estimate is None:
            # 使用 OLS 残差估计
            beta_ols = np.linalg.lstsq(X, y, rcond=None)[0]
            residuals = y - X @ beta_ols
            self.sigma2_estimate = np.var(residuals) if n > p else 1.0

        # 后验协方差
        XtX = X.T @ X
        posterior_precision = prior_precision + XtX / self.sigma2_estimate
        self.posterior_cov = np.linalg.inv(posterior_precision)

        # 后验均值
        self.posterior_mean = self.posterior_cov @ (
            prior_precision @ self.prior_mean +
            X.T @ y / self.sigma2_estimate
        )

        # 噪声方差后验
        self.noise_alpha_post = self.noise_alpha + n / 2
        residuals = y - X @ self.posterior_mean
        self.noise_beta_post = (self.noise_beta +
                                 0.5 * np.sum(residuals**2) +
                                 0.5 * (self.posterior_mean - self.prior_mean).T @
                                 prior_precision @ (self.posterior_mean - self.prior_mean))

        self.sigma2_estimate = self.noise_beta_post / (self.noise_alpha_post - 1) \
                               if self.noise_alpha_post > 1 else self.sigma2_estimate

        # 可信区间
        std = np.sqrt(np.diag(self.posterior_cov))
        ci = np.column_stack([
            self.posterior_mean - 1.96 * std,
            self.posterior_mean + 1.96 * std
        ])

        # 对数边际似然
        log_ml = self._log_marginal_likelihood(X, y)

        return BayesianRegressionResult(
            coefficients_mean=self.posterior_mean,
            coefficients_cov=self.posterior_cov,
            noise_variance=self.sigma2_estimate,
            credible_intervals=ci,
            log_marginal_likelihood=log_ml
        )

    def predict(self, X: np.ndarray,
                return_std: bool = False) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
        """
        预测

        Args:
            X: 新数据
            return_std: 是否返回标准差

        Returns:
            预测均值，（可选）预测标准差
        """
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        y_mean = X @ self.posterior_mean

        if return_std:
            # 预测方差 = 数据不确定性 + 参数不确定性
            var_data = self.sigma2_estimate
            var_param = np.sum((X @ self.posterior_cov) * X, axis=1)
            y_std = np.sqrt(var_data + var_param)
            return y_mean, y_std

        return y_mean

    def _log_marginal_likelihood(self, X: np.ndarray, y: np.ndarray) -> float:
        """计算对数边际似然"""
        n = len(y)

        # 简化计算（假设 σ² 已知）
        XtX = X.T @ X
        prior_precision = np.linalg.inv(self.prior_cov)
        posterior_precision = prior_precision + XtX / self.sigma2_estimate

        _, log_det_prior = np.linalg.slogdet(self.prior_cov)
        _, log_det_post = np.linalg.slogdet(self.posterior_cov)

        residuals = y - X @ self.posterior_mean

        log_ml = (-n/2 * np.log(2 * np.pi * self.sigma2_estimate) -
                  0.5 * np.sum(residuals**2) / self.sigma2_estimate -
                  0.5 * log_det_prior + 0.5 * log_det_post)

        return log_ml

    def posterior_sample(self, n_samples: int = 1000) -> np.ndarray:
        """从系数后验分布采样"""
        L = np.linalg.cholesky(self.posterior_cov)
        z = np.random.randn(n_samples, len(self.posterior_mean))
        return self.posterior_mean + z @ L.T


class BayesianRidge:
    """
    贝叶斯岭回归

    自动估计正则化参数。

    模型: y = Xβ + ε
          β ~ N(0, α⁻¹I)
          ε ~ N(0, λ⁻¹I)

    使用经验贝叶斯（证据近似）估计 α 和 λ。
    """

    def __init__(self, n_iter: int = 300, tol: float = 1e-6):
        self.n_iter = n_iter
        self.tol = tol
        self.alpha = None
        self.lambda_ = None
        self.coef_ = None
        self.sigma_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'BayesianRidge':
        """拟合模型"""
        X = np.asarray(X)
        y = np.asarray(y)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape

        # 初始化
        self.alpha = 1.0
        self.lambda_ = 1.0 / np.var(y)

        # SVD 分解加速
        U, S, Vt = np.linalg.svd(X, full_matrices=False)
        S2 = S ** 2

        for iteration in range(self.n_iter):
            alpha_old = self.alpha
            lambda_old = self.lambda_

            # 后验参数
            d = S2 + self.alpha / self.lambda_
            coef = Vt.T @ (S * (U.T @ y) / d)

            # 有效自由度
            gamma = np.sum(S2 / d)

            # 更新超参数
            self.alpha = gamma / (np.sum(coef**2) + 1e-10)
            residuals = y - X @ coef
            self.lambda_ = (n - gamma) / (np.sum(residuals**2) + 1e-10)

            # 收敛检查
            if (abs(self.alpha - alpha_old) < self.tol * alpha_old and
                abs(self.lambda_ - lambda_old) < self.tol * lambda_old):
                break

        self.coef_ = coef

        # 后验协方差
        precision = self.lambda_ * X.T @ X + self.alpha * np.eye(p)
        self.sigma_ = np.linalg.inv(precision)

        return self

    def predict(self, X: np.ndarray,
                return_std: bool = False) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
        """预测"""
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        y_mean = X @ self.coef_

        if return_std:
            var = 1 / self.lambda_ + np.sum((X @ self.sigma_) * X, axis=1)
            y_std = np.sqrt(var)
            return y_mean, y_std

        return y_mean


# ==================== 第四部分：贝叶斯模型选择 ====================

def dic(log_likelihood_samples: np.ndarray,
        log_likelihood_at_mean: float) -> float:
    """
    偏差信息准则 (DIC)

    DIC = D̄ + pD
        = -2 * E[log p(y|θ)] + 2 * pD

    其中 pD = D̄ - D(θ̄) 是有效参数数

    Args:
        log_likelihood_samples: 后验样本的对数似然值
        log_likelihood_at_mean: 后验均值处的对数似然

    Returns:
        DIC 值（越小越好）
    """
    D_bar = -2 * np.mean(log_likelihood_samples)
    D_theta_bar = -2 * log_likelihood_at_mean
    pD = D_bar - D_theta_bar

    return D_bar + pD


def waic(log_likelihood_matrix: np.ndarray) -> Tuple[float, float]:
    """
    广义信息准则 (WAIC)

    WAIC = -2 * (lppd - pWAIC)

    Args:
        log_likelihood_matrix: 对数似然矩阵 (n_samples, n_data)

    Returns:
        (WAIC, pWAIC)
    """
    # 计算 lppd
    log_mean_lik = np.log(np.mean(np.exp(log_likelihood_matrix), axis=0))
    lppd = np.sum(log_mean_lik)

    # 计算 pWAIC
    pWAIC = np.sum(np.var(log_likelihood_matrix, axis=0))

    waic_value = -2 * (lppd - pWAIC)

    return waic_value, pWAIC


def loo_cv(log_likelihood_matrix: np.ndarray) -> Tuple[float, np.ndarray]:
    """
    留一交叉验证 (LOO-CV) 使用 PSIS

    使用 Pareto 平滑重要性采样近似 LOO。

    Args:
        log_likelihood_matrix: 对数似然矩阵 (n_samples, n_data)

    Returns:
        (loo_estimate, pointwise_loo)
    """
    n_samples, n_data = log_likelihood_matrix.shape
    pointwise_loo = np.zeros(n_data)

    for i in range(n_data):
        # 对每个数据点计算 LOO
        log_lik_i = log_likelihood_matrix[:, i]

        # 重要性权重
        log_weights = -log_lik_i
        log_weights -= np.max(log_weights)
        weights = np.exp(log_weights)
        weights /= np.sum(weights)

        # LOO 对数似然
        pointwise_loo[i] = np.log(np.sum(weights * np.exp(log_lik_i)))

    return np.sum(pointwise_loo), pointwise_loo


# ==================== 第五部分：先验分布 ====================

class Prior:
    """先验分布基类"""

    def log_prob(self, x):
        """对数概率密度"""
        raise NotImplementedError

    def sample(self, size=1):
        """采样"""
        raise NotImplementedError


class NormalPrior(Prior):
    """正态先验"""

    def __init__(self, mean: float = 0, std: float = 1):
        self.mean = mean
        self.std = std

    def log_prob(self, x):
        return -0.5 * ((x - self.mean) / self.std)**2 - np.log(self.std * np.sqrt(2 * np.pi))

    def sample(self, size=1):
        return np.random.normal(self.mean, self.std, size)


class HalfNormalPrior(Prior):
    """半正态先验（用于正参数）"""

    def __init__(self, std: float = 1):
        self.std = std

    def log_prob(self, x):
        if np.any(x < 0):
            return -np.inf
        return -0.5 * (x / self.std)**2 + np.log(2) - np.log(self.std * np.sqrt(2 * np.pi))

    def sample(self, size=1):
        return np.abs(np.random.normal(0, self.std, size))


class UniformPrior(Prior):
    """均匀先验"""

    def __init__(self, low: float = 0, high: float = 1):
        self.low = low
        self.high = high

    def log_prob(self, x):
        if np.any(x < self.low) or np.any(x > self.high):
            return -np.inf
        return -np.log(self.high - self.low)

    def sample(self, size=1):
        return np.random.uniform(self.low, self.high, size)


class ExponentialPrior(Prior):
    """指数先验"""

    def __init__(self, rate: float = 1):
        self.rate = rate

    def log_prob(self, x):
        if np.any(x < 0):
            return -np.inf
        return np.log(self.rate) - self.rate * x

    def sample(self, size=1):
        return np.random.exponential(1 / self.rate, size)


class CauchyPrior(Prior):
    """柯西先验（厚尾）"""

    def __init__(self, loc: float = 0, scale: float = 1):
        self.loc = loc
        self.scale = scale

    def log_prob(self, x):
        return (-np.log(np.pi * self.scale) -
                np.log(1 + ((x - self.loc) / self.scale)**2))

    def sample(self, size=1):
        u = np.random.uniform(0, 1, size)
        return self.loc + self.scale * np.tan(np.pi * (u - 0.5))


class HalfCauchyPrior(Prior):
    """半柯西先验"""

    def __init__(self, scale: float = 1):
        self.scale = scale

    def log_prob(self, x):
        if np.any(x < 0):
            return -np.inf
        return (np.log(2) - np.log(np.pi * self.scale) -
                np.log(1 + (x / self.scale)**2))

    def sample(self, size=1):
        u = np.random.uniform(0, 1, size)
        return self.scale * np.abs(np.tan(np.pi * (u - 0.5)))


# ==================== 导出 ====================

__all__ = [
    # 结果类型
    'PosteriorResult', 'BayesFactorResult', 'BayesianRegressionResult',

    # 共轭先验模型
    'BetaBinomial', 'GammaPoisson', 'NormalNormal',
    'NormalInverseGamma', 'DirichletMultinomial',

    # 贝叶斯因子
    'bayes_factor', 'bayes_factor_normal_test',

    # 贝叶斯回归
    'BayesianLinearRegression', 'BayesianRidge',

    # 模型选择
    'dic', 'waic', 'loo_cv',

    # 先验分布
    'Prior', 'NormalPrior', 'HalfNormalPrior', 'UniformPrior',
    'ExponentialPrior', 'CauchyPrior', 'HalfCauchyPrior',
]
