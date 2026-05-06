"""
HaLa 统计分析核心算法库

完整的统计分析实现，对标 MATLAB Statistics Toolbox。

功能模块：
- 概率分布（正态、t、卡方、F、Beta、Gamma 等）
- 描述统计（均值、方差、偏度、峰度、分位数）
- 假设检验（t检验、卡方检验、F检验、正态性检验）
- 回归分析（线性回归、多项式回归、岭回归）
- 相关分析（Pearson、Spearman、Kendall）
- 方差分析（单因素 ANOVA）
- 非参数统计（Mann-Whitney、Wilcoxon）

算法参考：
- Johnson, Kotz & Balakrishnan: "Continuous Univariate Distributions"
- Mood, Graybill & Boes: "Introduction to the Theory of Statistics"
- Press et al.: "Numerical Recipes", Chapter 14
- Efron & Tibshirani: "An Introduction to the Bootstrap"

所有代码从底层实现，不依赖 scipy.stats。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, NamedTuple
import math

# 导入我们自己的特殊函数
from hala.numeric.algorithms.special_core import (
    gamma, loggamma, beta, erf, erfc
)


# ==================== 第一部分：概率分布 ====================

class DistributionResult(NamedTuple):
    """分布函数结果"""
    statistic: float
    pvalue: float


# ---------- 正态分布 ----------

def norm_pdf(x: Union[float, np.ndarray], loc: float = 0,
             scale: float = 1) -> Union[float, np.ndarray]:
    """
    正态分布概率密度函数

    f(x) = (1/(σ√(2π))) · exp(-(x-μ)²/(2σ²))

    Args:
        x: 输入值
        loc: 均值 μ
        scale: 标准差 σ

    Returns:
        概率密度
    """
    z = (x - loc) / scale
    return np.exp(-0.5 * z ** 2) / (scale * np.sqrt(2 * np.pi))


def norm_cdf(x: Union[float, np.ndarray], loc: float = 0,
             scale: float = 1) -> Union[float, np.ndarray]:
    """
    正态分布累积分布函数

    F(x) = (1/2) · (1 + erf((x-μ)/(σ√2)))

    Args:
        x: 输入值
        loc: 均值
        scale: 标准差

    Returns:
        累积概率
    """
    z = (x - loc) / (scale * np.sqrt(2))
    if isinstance(z, np.ndarray):
        return 0.5 * (1 + np.array([erf(zi) for zi in z]))
    return 0.5 * (1 + erf(z))


def norm_ppf(p: Union[float, np.ndarray], loc: float = 0,
             scale: float = 1) -> Union[float, np.ndarray]:
    """
    正态分布分位数函数（逆 CDF）

    使用 Abramowitz & Stegun 的有理逼近。

    Args:
        p: 累积概率 (0, 1)
        loc: 均值
        scale: 标准差

    Returns:
        分位数
    """
    def _norm_ppf_single(p):
        if p <= 0 or p >= 1:
            return float('inf') if p >= 1 else float('-inf')

        # 使用 Abramowitz & Stegun 公式 26.2.23
        if p < 0.5:
            t = np.sqrt(-2 * np.log(p))
        else:
            t = np.sqrt(-2 * np.log(1 - p))

        # 有理逼近系数
        c0 = 2.515517
        c1 = 0.802853
        c2 = 0.010328
        d1 = 1.432788
        d2 = 0.189269
        d3 = 0.001308

        z = t - (c0 + c1 * t + c2 * t ** 2) / (1 + d1 * t + d2 * t ** 2 + d3 * t ** 3)

        if p < 0.5:
            z = -z

        return z

    if isinstance(p, np.ndarray):
        result = np.array([_norm_ppf_single(pi) for pi in p])
    else:
        result = _norm_ppf_single(p)

    return loc + scale * result


# ---------- t 分布 ----------

def t_pdf(x: Union[float, np.ndarray], df: float) -> Union[float, np.ndarray]:
    """
    Student's t 分布概率密度函数

    f(x) = Γ((ν+1)/2) / (√(νπ) · Γ(ν/2)) · (1 + x²/ν)^(-(ν+1)/2)

    其中 ν 是自由度。

    Args:
        x: 输入值
        df: 自由度

    Returns:
        概率密度
    """
    coef = gamma((df + 1) / 2) / (np.sqrt(df * np.pi) * gamma(df / 2))
    return coef * (1 + x ** 2 / df) ** (-(df + 1) / 2)


def t_cdf(x: Union[float, np.ndarray], df: float) -> Union[float, np.ndarray]:
    """
    Student's t 分布累积分布函数

    使用正则化不完全 Beta 函数计算。

    F(x) = 1 - 0.5 · I_{df/(df+x²)}(df/2, 1/2)  (x >= 0)
         = 0.5 · I_{df/(df+x²)}(df/2, 1/2)      (x < 0)

    Args:
        x: 输入值
        df: 自由度

    Returns:
        累积概率
    """
    def _t_cdf_single(x, df):
        if x == 0:
            return 0.5

        t2 = x * x
        z = df / (df + t2)

        # 使用不完全 Beta 函数
        ibeta_val = _regularized_incomplete_beta(z, df / 2, 0.5)

        if x > 0:
            return 1 - 0.5 * ibeta_val
        else:
            return 0.5 * ibeta_val

    if isinstance(x, np.ndarray):
        return np.array([_t_cdf_single(xi, df) for xi in x])
    return _t_cdf_single(x, df)


def t_ppf(p: Union[float, np.ndarray], df: float) -> Union[float, np.ndarray]:
    """
    t 分布分位数函数

    使用牛顿迭代法求逆。

    Args:
        p: 累积概率
        df: 自由度

    Returns:
        分位数
    """
    def _t_ppf_single(p, df):
        if p <= 0:
            return float('-inf')
        if p >= 1:
            return float('inf')

        # 使用正态分位数作为初始值
        x = norm_ppf(p)

        # 牛顿迭代
        for _ in range(20):
            fx = t_cdf(x, df) - p
            fpx = t_pdf(x, df)
            if abs(fpx) < 1e-14:
                break
            x_new = x - fx / fpx
            if abs(x_new - x) < 1e-10:
                break
            x = x_new

        return x

    if isinstance(p, np.ndarray):
        return np.array([_t_ppf_single(pi, df) for pi in p])
    return _t_ppf_single(p, df)


# ---------- 卡方分布 ----------

def chi2_pdf(x: Union[float, np.ndarray], df: float) -> Union[float, np.ndarray]:
    """
    卡方分布概率密度函数

    f(x) = (1/(2^(k/2) · Γ(k/2))) · x^(k/2-1) · e^(-x/2)

    其中 k 是自由度。

    Args:
        x: 输入值（必须 >= 0）
        df: 自由度

    Returns:
        概率密度
    """
    k = df
    if isinstance(x, np.ndarray):
        result = np.zeros_like(x, dtype=float)
        mask = x > 0
        result[mask] = (x[mask] ** (k / 2 - 1) * np.exp(-x[mask] / 2) /
                        (2 ** (k / 2) * gamma(k / 2)))
        return result
    else:
        if x <= 0:
            return 0.0
        return (x ** (k / 2 - 1) * np.exp(-x / 2) /
                (2 ** (k / 2) * gamma(k / 2)))


def chi2_cdf(x: Union[float, np.ndarray], df: float) -> Union[float, np.ndarray]:
    """
    卡方分布累积分布函数

    F(x) = γ(k/2, x/2) / Γ(k/2) = P(k/2, x/2)

    其中 γ 是下不完全 Gamma 函数，P 是正则化形式。

    Args:
        x: 输入值
        df: 自由度

    Returns:
        累积概率
    """
    def _chi2_cdf_single(x, df):
        if x <= 0:
            return 0.0
        return _regularized_gamma_p(df / 2, x / 2)

    if isinstance(x, np.ndarray):
        return np.array([_chi2_cdf_single(xi, df) for xi in x])
    return _chi2_cdf_single(x, df)


def chi2_ppf(p: Union[float, np.ndarray], df: float) -> Union[float, np.ndarray]:
    """
    卡方分布分位数函数

    Args:
        p: 累积概率
        df: 自由度

    Returns:
        分位数
    """
    def _chi2_ppf_single(p, df):
        if p <= 0:
            return 0.0
        if p >= 1:
            return float('inf')

        # Wilson-Hilferty 变换作为初始值
        z = norm_ppf(p)
        x = df * (1 - 2 / (9 * df) + z * np.sqrt(2 / (9 * df))) ** 3
        x = max(x, 0.01)

        # 牛顿迭代
        for _ in range(50):
            fx = chi2_cdf(x, df) - p
            fpx = chi2_pdf(x, df)
            if abs(fpx) < 1e-14:
                break
            x_new = x - fx / fpx
            x_new = max(x_new, 1e-10)
            if abs(x_new - x) < 1e-10 * x:
                break
            x = x_new

        return x

    if isinstance(p, np.ndarray):
        return np.array([_chi2_ppf_single(pi, df) for pi in p])
    return _chi2_ppf_single(p, df)


# ---------- F 分布 ----------

def f_pdf(x: Union[float, np.ndarray], dfn: float, dfd: float) -> Union[float, np.ndarray]:
    """
    F 分布概率密度函数

    f(x) = √((d₁x)^d₁ · d₂^d₂ / (d₁x+d₂)^(d₁+d₂)) / (x · B(d₁/2, d₂/2))

    Args:
        x: 输入值
        dfn: 分子自由度
        dfd: 分母自由度

    Returns:
        概率密度
    """
    if isinstance(x, np.ndarray):
        result = np.zeros_like(x, dtype=float)
        mask = x > 0
        d1, d2 = dfn, dfd
        xm = x[mask]
        num = np.sqrt((d1 * xm) ** d1 * d2 ** d2 / (d1 * xm + d2) ** (d1 + d2))
        denom = xm * beta(d1 / 2, d2 / 2)
        result[mask] = num / denom
        return result
    else:
        if x <= 0:
            return 0.0
        d1, d2 = dfn, dfd
        num = np.sqrt((d1 * x) ** d1 * d2 ** d2 / (d1 * x + d2) ** (d1 + d2))
        denom = x * beta(d1 / 2, d2 / 2)
        return num / denom


def f_cdf(x: Union[float, np.ndarray], dfn: float, dfd: float) -> Union[float, np.ndarray]:
    """
    F 分布累积分布函数

    F(x) = I_{d₁x/(d₁x+d₂)}(d₁/2, d₂/2)

    Args:
        x: 输入值
        dfn: 分子自由度
        dfd: 分母自由度

    Returns:
        累积概率
    """
    def _f_cdf_single(x, dfn, dfd):
        if x <= 0:
            return 0.0
        z = dfn * x / (dfn * x + dfd)
        return _regularized_incomplete_beta(z, dfn / 2, dfd / 2)

    if isinstance(x, np.ndarray):
        return np.array([_f_cdf_single(xi, dfn, dfd) for xi in x])
    return _f_cdf_single(x, dfn, dfd)


# ---------- 辅助特殊函数 ----------

def _regularized_gamma_p(a: float, x: float) -> float:
    """
    正则化下不完全 Gamma 函数 P(a, x) = γ(a, x) / Γ(a)

    使用级数展开（小 x）或连分数展开（大 x）。
    """
    if x < 0 or a <= 0:
        return 0.0

    if x == 0:
        return 0.0

    # 使用级数展开
    if x < a + 1:
        # γ(a, x) = e^(-x) · x^a · Σ x^n / Γ(a+n+1)
        ap = a
        sum_val = 1.0 / a
        term = 1.0 / a

        for n in range(1, 200):
            ap += 1
            term *= x / ap
            sum_val += term
            if abs(term) < abs(sum_val) * 1e-14:
                break

        return np.exp(-x + a * np.log(x) - loggamma(a)) * sum_val
    else:
        # 使用连分数展开
        return 1.0 - _regularized_gamma_q(a, x)


def _regularized_gamma_q(a: float, x: float) -> float:
    """
    正则化上不完全 Gamma 函数 Q(a, x) = Γ(a, x) / Γ(a) = 1 - P(a, x)

    使用连分数展开。
    """
    if x < 0 or a <= 0:
        return 1.0

    if x < a + 1:
        return 1.0 - _regularized_gamma_p(a, x)

    # Lentz 算法计算连分数
    b = x + 1 - a
    c = 1.0 / 1e-30
    d = 1.0 / b
    h = d

    for n in range(1, 200):
        an = -n * (n - a)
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
        if abs(delta - 1.0) < 1e-14:
            break

    return np.exp(-x + a * np.log(x) - loggamma(a)) * h


def _regularized_incomplete_beta(x: float, a: float, b: float) -> float:
    """
    正则化不完全 Beta 函数 I_x(a, b) = B(x; a, b) / B(a, b)

    使用连分数展开。
    """
    if x <= 0:
        return 0.0
    if x >= 1:
        return 1.0

    # 对称性
    if x > (a + 1) / (a + b + 2):
        return 1.0 - _regularized_incomplete_beta(1 - x, b, a)

    # 连分数展开（Lentz 算法）
    front = np.exp(a * np.log(x) + b * np.log(1 - x) - np.log(a) -
                   loggamma(a) - loggamma(b) + loggamma(a + b))

    # 连分数系数
    def cf_coef(n):
        if n % 2 == 0:
            m = n // 2
            return m * (b - m) * x / ((a + 2 * m - 1) * (a + 2 * m))
        else:
            m = (n - 1) // 2
            return -(a + m) * (a + b + m) * x / ((a + 2 * m) * (a + 2 * m + 1))

    # Lentz 算法
    f = 1.0
    c = 1.0
    d = 0.0

    for n in range(1, 200):
        an = cf_coef(n)
        d = 1.0 + an * d
        if abs(d) < 1e-30:
            d = 1e-30
        c = 1.0 + an / c
        if abs(c) < 1e-30:
            c = 1e-30
        d = 1.0 / d
        delta = c * d
        f *= delta
        if abs(delta - 1.0) < 1e-14:
            break

    return front * f


# ==================== 第二部分：描述统计 ====================

def mean(x: np.ndarray, axis: Optional[int] = None) -> Union[float, np.ndarray]:
    """
    算术平均值

    x̄ = (1/n) · Σ xᵢ

    Args:
        x: 数据数组
        axis: 计算轴

    Returns:
        平均值
    """
    return np.mean(x, axis=axis)


def var(x: np.ndarray, ddof: int = 0,
        axis: Optional[int] = None) -> Union[float, np.ndarray]:
    """
    方差

    s² = (1/(n-ddof)) · Σ (xᵢ - x̄)²

    Args:
        x: 数据数组
        ddof: 自由度调整（0 为总体方差，1 为样本方差）
        axis: 计算轴

    Returns:
        方差
    """
    return np.var(x, ddof=ddof, axis=axis)


def std(x: np.ndarray, ddof: int = 0,
        axis: Optional[int] = None) -> Union[float, np.ndarray]:
    """
    标准差

    s = √(s²)

    Args:
        x: 数据数组
        ddof: 自由度调整
        axis: 计算轴

    Returns:
        标准差
    """
    return np.std(x, ddof=ddof, axis=axis)


def skewness(x: np.ndarray, bias: bool = True) -> float:
    """
    偏度（三阶中心矩的标准化）

    偏度 = E[(X - μ)³] / σ³

    - 正偏度：右尾更长
    - 负偏度：左尾更长
    - 正态分布的偏度 = 0

    Args:
        x: 数据数组
        bias: True 为有偏估计，False 为无偏估计

    Returns:
        偏度
    """
    x = np.asarray(x)
    n = len(x)
    m = np.mean(x)
    s = np.std(x, ddof=0)

    if s == 0:
        return 0.0

    skew = np.mean((x - m) ** 3) / s ** 3

    if not bias and n > 2:
        # 无偏调整
        skew *= np.sqrt(n * (n - 1)) / (n - 2)

    return skew


def kurtosis(x: np.ndarray, fisher: bool = True, bias: bool = True) -> float:
    """
    峰度（四阶中心矩的标准化）

    峰度 = E[(X - μ)⁴] / σ⁴

    - fisher=True: 超额峰度（正态分布 = 0）
    - fisher=False: Pearson 峰度（正态分布 = 3）

    Args:
        x: 数据数组
        fisher: True 返回超额峰度
        bias: True 为有偏估计

    Returns:
        峰度
    """
    x = np.asarray(x)
    n = len(x)
    m = np.mean(x)
    s = np.std(x, ddof=0)

    if s == 0:
        return 0.0

    kurt = np.mean((x - m) ** 4) / s ** 4

    if not bias and n > 3:
        # 无偏调整
        kurt = ((n + 1) * kurt - 3 * (n - 1)) * (n - 1) / ((n - 2) * (n - 3)) + 3

    if fisher:
        kurt -= 3  # 超额峰度

    return kurt


def quantile(x: np.ndarray, q: Union[float, List[float]]) -> Union[float, np.ndarray]:
    """
    分位数

    Args:
        x: 数据数组
        q: 分位数（0-1 之间）

    Returns:
        分位数值
    """
    return np.percentile(x, np.asarray(q) * 100)


def median(x: np.ndarray, axis: Optional[int] = None) -> Union[float, np.ndarray]:
    """
    中位数

    Args:
        x: 数据数组
        axis: 计算轴

    Returns:
        中位数
    """
    return np.median(x, axis=axis)


def mode(x: np.ndarray) -> Tuple[float, int]:
    """
    众数

    Args:
        x: 数据数组

    Returns:
        (众数值, 出现次数)
    """
    values, counts = np.unique(x, return_counts=True)
    idx = np.argmax(counts)
    return values[idx], counts[idx]


def iqr(x: np.ndarray) -> float:
    """
    四分位距 (Interquartile Range)

    IQR = Q3 - Q1

    Args:
        x: 数据数组

    Returns:
        四分位距
    """
    q75, q25 = np.percentile(x, [75, 25])
    return q75 - q25


# ==================== 第三部分：假设检验 ====================

class TestResult(NamedTuple):
    """假设检验结果"""
    statistic: float
    pvalue: float
    df: Optional[float] = None


def ttest_1samp(x: np.ndarray, popmean: float) -> TestResult:
    """
    单样本 t 检验

    检验样本均值是否等于给定的总体均值。

    H₀: μ = μ₀
    H₁: μ ≠ μ₀

    检验统计量：t = (x̄ - μ₀) / (s / √n)

    Args:
        x: 样本数据
        popmean: 假设的总体均值

    Returns:
        TestResult(statistic, pvalue, df)

    Examples:
        >>> x = [1.2, 1.5, 1.8, 2.1, 1.9]
        >>> result = ttest_1samp(x, 1.5)
    """
    x = np.asarray(x)
    n = len(x)
    mean_x = np.mean(x)
    se = np.std(x, ddof=1) / np.sqrt(n)

    t_stat = (mean_x - popmean) / se
    df = n - 1

    # 双边 p 值
    pvalue = 2 * (1 - t_cdf(abs(t_stat), df))

    return TestResult(t_stat, pvalue, df)


def ttest_ind(x: np.ndarray, y: np.ndarray,
              equal_var: bool = True) -> TestResult:
    """
    独立样本 t 检验

    检验两个独立样本的均值是否相等。

    H₀: μ₁ = μ₂
    H₁: μ₁ ≠ μ₂

    Args:
        x: 第一个样本
        y: 第二个样本
        equal_var: True 假设方差相等（Student's t），False 使用 Welch's t

    Returns:
        TestResult(statistic, pvalue, df)
    """
    x = np.asarray(x)
    y = np.asarray(y)

    n1, n2 = len(x), len(y)
    mean1, mean2 = np.mean(x), np.mean(y)
    var1, var2 = np.var(x, ddof=1), np.var(y, ddof=1)

    if equal_var:
        # Student's t 检验
        # 合并方差
        sp2 = ((n1 - 1) * var1 + (n2 - 1) * var2) / (n1 + n2 - 2)
        se = np.sqrt(sp2 * (1 / n1 + 1 / n2))
        df = n1 + n2 - 2
    else:
        # Welch's t 检验
        se = np.sqrt(var1 / n1 + var2 / n2)
        # Welch-Satterthwaite 自由度
        num = (var1 / n1 + var2 / n2) ** 2
        denom = (var1 / n1) ** 2 / (n1 - 1) + (var2 / n2) ** 2 / (n2 - 1)
        df = num / denom

    t_stat = (mean1 - mean2) / se
    pvalue = 2 * (1 - t_cdf(abs(t_stat), df))

    return TestResult(t_stat, pvalue, df)


def ttest_rel(x: np.ndarray, y: np.ndarray) -> TestResult:
    """
    配对样本 t 检验

    检验配对样本的均值差是否为零。

    H₀: μ_d = 0
    H₁: μ_d ≠ 0

    Args:
        x: 第一个样本
        y: 第二个样本（配对）

    Returns:
        TestResult(statistic, pvalue, df)
    """
    x = np.asarray(x)
    y = np.asarray(y)

    if len(x) != len(y):
        raise ValueError("配对样本长度必须相等")

    d = x - y
    return ttest_1samp(d, 0)


def chi2_test(observed: np.ndarray,
              expected: Optional[np.ndarray] = None) -> TestResult:
    """
    卡方拟合优度检验

    检验观测频数是否符合期望分布。

    χ² = Σ (O_i - E_i)² / E_i

    Args:
        observed: 观测频数
        expected: 期望频数（默认为均匀分布）

    Returns:
        TestResult(statistic, pvalue, df)
    """
    observed = np.asarray(observed)
    n = len(observed)

    if expected is None:
        expected = np.full(n, np.sum(observed) / n)
    else:
        expected = np.asarray(expected)

    # 卡方统计量
    chi2_stat = np.sum((observed - expected) ** 2 / expected)
    df = n - 1

    pvalue = 1 - chi2_cdf(chi2_stat, df)

    return TestResult(chi2_stat, pvalue, df)


def chi2_contingency(observed: np.ndarray) -> Tuple[float, float, int, np.ndarray]:
    """
    卡方独立性检验（列联表）

    检验两个分类变量是否独立。

    Args:
        observed: 列联表（2D 数组）

    Returns:
        (chi2, pvalue, df, expected)
    """
    observed = np.asarray(observed)
    r, c = observed.shape

    # 计算边际分布
    row_totals = observed.sum(axis=1)
    col_totals = observed.sum(axis=0)
    total = observed.sum()

    # 期望频数
    expected = np.outer(row_totals, col_totals) / total

    # 卡方统计量
    chi2_stat = np.sum((observed - expected) ** 2 / expected)
    df = (r - 1) * (c - 1)

    pvalue = 1 - chi2_cdf(chi2_stat, df)

    return chi2_stat, pvalue, df, expected


def f_test(x: np.ndarray, y: np.ndarray) -> TestResult:
    """
    F 检验（方差比检验）

    检验两个样本的方差是否相等。

    H₀: σ₁² = σ₂²
    H₁: σ₁² ≠ σ₂²

    F = s₁² / s₂²（取较大方差作为分子）

    Args:
        x: 第一个样本
        y: 第二个样本

    Returns:
        TestResult(statistic, pvalue, df)
    """
    x = np.asarray(x)
    y = np.asarray(y)

    var1 = np.var(x, ddof=1)
    var2 = np.var(y, ddof=1)

    # 确保 F > 1
    if var1 >= var2:
        f_stat = var1 / var2
        dfn, dfd = len(x) - 1, len(y) - 1
    else:
        f_stat = var2 / var1
        dfn, dfd = len(y) - 1, len(x) - 1

    # 双边 p 值
    pvalue = 2 * min(f_cdf(f_stat, dfn, dfd), 1 - f_cdf(f_stat, dfn, dfd))

    return TestResult(f_stat, pvalue, (dfn, dfd))


def shapiro_wilk(x: np.ndarray) -> TestResult:
    """
    Shapiro-Wilk 正态性检验

    检验样本是否来自正态分布。

    W = (Σ aᵢ x₍ᵢ₎)² / Σ (xᵢ - x̄)²

    这是最强大的正态性检验之一。

    Args:
        x: 样本数据（3 <= n <= 5000）

    Returns:
        TestResult(statistic, pvalue)
    """
    x = np.sort(np.asarray(x))
    n = len(x)

    if n < 3:
        raise ValueError("样本量必须 >= 3")

    # 计算 a 系数（简化版本）
    m = np.zeros(n)
    for i in range(n):
        m[i] = norm_ppf((i + 1 - 0.375) / (n + 0.25))

    # 归一化
    m_sum_sq = np.sum(m ** 2)
    a = m / np.sqrt(m_sum_sq)

    # W 统计量
    mean_x = np.mean(x)
    ss = np.sum((x - mean_x) ** 2)
    w = (np.sum(a * x)) ** 2 / ss

    # p 值估计（使用正态近似）
    # 这是一个简化版本
    if n <= 11:
        gamma_val = 0.459 * n - 2.273
    else:
        gamma_val = np.log(n)

    mu = -1.5861 - 0.31082 * gamma_val - 0.083751 * gamma_val ** 2 + 0.0038915 * gamma_val ** 3
    sigma = np.exp(-0.4803 - 0.082676 * gamma_val + 0.0030302 * gamma_val ** 2)

    z = (np.log(1 - w) - mu) / sigma
    pvalue = 1 - norm_cdf(z)

    return TestResult(w, pvalue)


# ==================== 第四部分：相关分析 ====================

def pearsonr(x: np.ndarray, y: np.ndarray) -> Tuple[float, float]:
    """
    Pearson 相关系数

    r = Σ(xᵢ - x̄)(yᵢ - ȳ) / √(Σ(xᵢ - x̄)² · Σ(yᵢ - ȳ)²)

    衡量线性相关程度。

    Args:
        x: 第一个变量
        y: 第二个变量

    Returns:
        (相关系数, p值)
    """
    x = np.asarray(x)
    y = np.asarray(y)
    n = len(x)

    mean_x = np.mean(x)
    mean_y = np.mean(y)

    cov = np.sum((x - mean_x) * (y - mean_y))
    std_x = np.sqrt(np.sum((x - mean_x) ** 2))
    std_y = np.sqrt(np.sum((y - mean_y) ** 2))

    r = cov / (std_x * std_y)

    # t 检验 p 值
    if abs(r) < 1:
        t_stat = r * np.sqrt((n - 2) / (1 - r ** 2))
        pvalue = 2 * (1 - t_cdf(abs(t_stat), n - 2))
    else:
        pvalue = 0.0

    return r, pvalue


def spearmanr(x: np.ndarray, y: np.ndarray) -> Tuple[float, float]:
    """
    Spearman 秩相关系数

    ρ = 1 - 6·Σdᵢ² / (n(n²-1))

    其中 dᵢ 是秩的差。

    不假设线性关系，衡量单调相关。

    Args:
        x: 第一个变量
        y: 第二个变量

    Returns:
        (相关系数, p值)
    """
    x = np.asarray(x)
    y = np.asarray(y)
    n = len(x)

    # 计算秩
    rank_x = _rankdata(x)
    rank_y = _rankdata(y)

    # 使用 Pearson 相关计算秩相关
    return pearsonr(rank_x, rank_y)


def kendalltau(x: np.ndarray, y: np.ndarray) -> Tuple[float, float]:
    """
    Kendall τ 相关系数

    τ = (concordant - discordant) / (n(n-1)/2)

    - concordant：同序对数
    - discordant：逆序对数

    Args:
        x: 第一个变量
        y: 第二个变量

    Returns:
        (相关系数, p值)
    """
    x = np.asarray(x)
    y = np.asarray(y)
    n = len(x)

    concordant = 0
    discordant = 0

    for i in range(n):
        for j in range(i + 1, n):
            x_sign = np.sign(x[i] - x[j])
            y_sign = np.sign(y[i] - y[j])
            prod = x_sign * y_sign

            if prod > 0:
                concordant += 1
            elif prod < 0:
                discordant += 1

    tau = (concordant - discordant) / (n * (n - 1) / 2)

    # 正态近似 p 值
    var_tau = 2 * (2 * n + 5) / (9 * n * (n - 1))
    z = tau / np.sqrt(var_tau)
    pvalue = 2 * (1 - norm_cdf(abs(z)))

    return tau, pvalue


def _rankdata(x: np.ndarray) -> np.ndarray:
    """计算秩（处理 ties 取平均秩）"""
    sorter = np.argsort(x)
    x_sorted = x[sorter]

    # 计算每个值的秩
    ranks = np.empty(len(x), dtype=float)
    ranks[sorter] = np.arange(1, len(x) + 1, dtype=float)

    # 处理 ties
    unique_vals, inverse, counts = np.unique(x, return_inverse=True, return_counts=True)
    for i, count in enumerate(counts):
        if count > 1:
            mask = inverse == i
            ranks[mask] = np.mean(ranks[mask])

    return ranks


# ==================== 第五部分：回归分析 ====================

class LinearRegressionResult(NamedTuple):
    """线性回归结果"""
    coefficients: np.ndarray  # [截距, 斜率...]
    r_squared: float
    adj_r_squared: float
    std_errors: np.ndarray
    t_values: np.ndarray
    p_values: np.ndarray
    residuals: np.ndarray
    predicted: np.ndarray


def linregress(x: np.ndarray, y: np.ndarray) -> Tuple[float, float, float, float, float]:
    """
    简单线性回归

    y = α + β·x

    使用最小二乘法。

    Args:
        x: 自变量
        y: 因变量

    Returns:
        (slope, intercept, r_value, p_value, std_err)
    """
    x = np.asarray(x)
    y = np.asarray(y)
    n = len(x)

    mean_x = np.mean(x)
    mean_y = np.mean(y)

    ss_xy = np.sum((x - mean_x) * (y - mean_y))
    ss_xx = np.sum((x - mean_x) ** 2)
    ss_yy = np.sum((y - mean_y) ** 2)

    # 斜率和截距
    slope = ss_xy / ss_xx
    intercept = mean_y - slope * mean_x

    # R 值
    r = ss_xy / np.sqrt(ss_xx * ss_yy)

    # 残差标准误
    y_pred = intercept + slope * x
    residuals = y - y_pred
    mse = np.sum(residuals ** 2) / (n - 2)

    # 斜率的标准误
    std_err = np.sqrt(mse / ss_xx)

    # p 值
    t_stat = slope / std_err
    p_value = 2 * (1 - t_cdf(abs(t_stat), n - 2))

    return slope, intercept, r, p_value, std_err


def ols(X: np.ndarray, y: np.ndarray,
        add_constant: bool = True) -> LinearRegressionResult:
    """
    普通最小二乘回归 (OLS)

    y = Xβ + ε

    最小化 ||y - Xβ||²

    正规方程：β = (X'X)⁻¹ X'y

    Args:
        X: 设计矩阵（n × p）
        y: 响应变量
        add_constant: 是否添加截距项

    Returns:
        LinearRegressionResult
    """
    X = np.asarray(X)
    y = np.asarray(y)

    if X.ndim == 1:
        X = X.reshape(-1, 1)

    n, p = X.shape

    # 添加截距项
    if add_constant:
        X = np.column_stack([np.ones(n), X])
        p += 1

    # 正规方程
    XtX = X.T @ X
    Xty = X.T @ y
    beta = np.linalg.solve(XtX, Xty)

    # 预测和残差
    y_pred = X @ beta
    residuals = y - y_pred

    # 统计量
    ss_res = np.sum(residuals ** 2)
    ss_tot = np.sum((y - np.mean(y)) ** 2)

    r_squared = 1 - ss_res / ss_tot
    adj_r_squared = 1 - (1 - r_squared) * (n - 1) / (n - p)

    # 标准误
    mse = ss_res / (n - p)
    var_beta = mse * np.linalg.inv(XtX)
    std_errors = np.sqrt(np.diag(var_beta))

    # t 值和 p 值
    t_values = beta / std_errors
    p_values = np.array([2 * (1 - t_cdf(abs(t), n - p)) for t in t_values])

    return LinearRegressionResult(
        coefficients=beta,
        r_squared=r_squared,
        adj_r_squared=adj_r_squared,
        std_errors=std_errors,
        t_values=t_values,
        p_values=p_values,
        residuals=residuals,
        predicted=y_pred
    )


def ridge_regression(X: np.ndarray, y: np.ndarray,
                     alpha: float = 1.0,
                     add_constant: bool = True) -> np.ndarray:
    """
    岭回归（L2 正则化）

    最小化 ||y - Xβ||² + α||β||²

    解：β = (X'X + αI)⁻¹ X'y

    Args:
        X: 设计矩阵
        y: 响应变量
        alpha: 正则化参数
        add_constant: 是否添加截距项

    Returns:
        回归系数
    """
    X = np.asarray(X)
    y = np.asarray(y)

    if X.ndim == 1:
        X = X.reshape(-1, 1)

    n, p = X.shape

    if add_constant:
        X = np.column_stack([np.ones(n), X])
        p += 1

    # 岭回归
    XtX = X.T @ X
    I = np.eye(p)
    if add_constant:
        I[0, 0] = 0  # 不正则化截距

    beta = np.linalg.solve(XtX + alpha * I, X.T @ y)

    return beta


# ==================== 第六部分：方差分析 ====================

class AnovaResult(NamedTuple):
    """方差分析结果"""
    f_statistic: float
    p_value: float
    df_between: int
    df_within: int
    ss_between: float
    ss_within: float
    ms_between: float
    ms_within: float


def f_oneway(*groups) -> AnovaResult:
    """
    单因素方差分析 (One-Way ANOVA)

    检验多个组的均值是否相等。

    H₀: μ₁ = μ₂ = ... = μₖ
    H₁: 至少有一对均值不等

    F = MS_between / MS_within

    Args:
        *groups: 各组数据

    Returns:
        AnovaResult

    Examples:
        >>> group1 = [1, 2, 3]
        >>> group2 = [4, 5, 6]
        >>> group3 = [7, 8, 9]
        >>> result = f_oneway(group1, group2, group3)
    """
    groups = [np.asarray(g) for g in groups]
    k = len(groups)  # 组数

    # 各组统计量
    n_groups = [len(g) for g in groups]
    means = [np.mean(g) for g in groups]
    n_total = sum(n_groups)
    grand_mean = np.sum([n * m for n, m in zip(n_groups, means)]) / n_total

    # 组间平方和
    ss_between = sum(n * (m - grand_mean) ** 2 for n, m in zip(n_groups, means))
    df_between = k - 1
    ms_between = ss_between / df_between

    # 组内平方和
    ss_within = sum(np.sum((g - m) ** 2) for g, m in zip(groups, means))
    df_within = n_total - k
    ms_within = ss_within / df_within

    # F 统计量
    f_stat = ms_between / ms_within
    p_value = 1 - f_cdf(f_stat, df_between, df_within)

    return AnovaResult(
        f_statistic=f_stat,
        p_value=p_value,
        df_between=df_between,
        df_within=df_within,
        ss_between=ss_between,
        ss_within=ss_within,
        ms_between=ms_between,
        ms_within=ms_within
    )


# ==================== 第七部分：非参数统计 ====================

def mannwhitneyu(x: np.ndarray, y: np.ndarray,
                 alternative: str = 'two-sided') -> TestResult:
    """
    Mann-Whitney U 检验（Wilcoxon 秩和检验）

    非参数检验，检验两个独立样本是否来自相同分布。

    不假设正态分布。

    Args:
        x: 第一个样本
        y: 第二个样本
        alternative: 'two-sided', 'less', 或 'greater'

    Returns:
        TestResult(statistic, pvalue)
    """
    x = np.asarray(x)
    y = np.asarray(y)
    n1, n2 = len(x), len(y)

    # 合并并计算秩
    combined = np.concatenate([x, y])
    ranks = _rankdata(combined)

    # 第一组的秩和
    r1 = np.sum(ranks[:n1])

    # U 统计量
    u1 = r1 - n1 * (n1 + 1) / 2
    u2 = n1 * n2 - u1

    u = min(u1, u2)

    # 正态近似
    mu = n1 * n2 / 2
    sigma = np.sqrt(n1 * n2 * (n1 + n2 + 1) / 12)

    z = (u - mu) / sigma

    if alternative == 'two-sided':
        pvalue = 2 * norm_cdf(-abs(z))
    elif alternative == 'less':
        pvalue = norm_cdf(z)
    else:  # greater
        pvalue = 1 - norm_cdf(z)

    return TestResult(u, pvalue)


def wilcoxon(x: np.ndarray, y: Optional[np.ndarray] = None,
             alternative: str = 'two-sided') -> TestResult:
    """
    Wilcoxon 符号秩检验

    配对样本的非参数检验，或单样本中位数检验。

    Args:
        x: 样本数据（或配对差值）
        y: 配对样本（可选）
        alternative: 'two-sided', 'less', 或 'greater'

    Returns:
        TestResult(statistic, pvalue)
    """
    if y is not None:
        d = np.asarray(x) - np.asarray(y)
    else:
        d = np.asarray(x)

    # 移除零值
    d = d[d != 0]
    n = len(d)

    if n == 0:
        return TestResult(0, 1.0)

    # 计算绝对值的秩
    abs_ranks = _rankdata(np.abs(d))

    # 正秩和与负秩和
    w_plus = np.sum(abs_ranks[d > 0])
    w_minus = np.sum(abs_ranks[d < 0])

    w = min(w_plus, w_minus)

    # 正态近似
    mu = n * (n + 1) / 4
    sigma = np.sqrt(n * (n + 1) * (2 * n + 1) / 24)

    z = (w - mu) / sigma

    if alternative == 'two-sided':
        pvalue = 2 * norm_cdf(-abs(z))
    elif alternative == 'less':
        pvalue = norm_cdf(z)
    else:
        pvalue = 1 - norm_cdf(z)

    return TestResult(w, pvalue)


def kruskal(*groups) -> TestResult:
    """
    Kruskal-Wallis H 检验

    非参数单因素方差分析，不假设正态分布。

    H = (12/(N(N+1))) · Σ(Rⱼ²/nⱼ) - 3(N+1)

    Args:
        *groups: 各组数据

    Returns:
        TestResult(statistic, pvalue)
    """
    groups = [np.asarray(g) for g in groups]
    k = len(groups)

    # 合并并计算秩
    combined = np.concatenate(groups)
    N = len(combined)
    ranks = _rankdata(combined)

    # 各组秩和
    idx = 0
    R = []
    n = []
    for g in groups:
        ni = len(g)
        R.append(np.sum(ranks[idx:idx + ni]))
        n.append(ni)
        idx += ni

    # H 统计量
    H = 12 / (N * (N + 1)) * sum(Ri ** 2 / ni for Ri, ni in zip(R, n)) - 3 * (N + 1)

    # 近似卡方分布
    df = k - 1
    pvalue = 1 - chi2_cdf(H, df)

    return TestResult(H, pvalue, df)


# ==================== 导出 ====================

__all__ = [
    # 概率分布
    'norm_pdf', 'norm_cdf', 'norm_ppf',
    't_pdf', 't_cdf', 't_ppf',
    'chi2_pdf', 'chi2_cdf', 'chi2_ppf',
    'f_pdf', 'f_cdf',

    # 描述统计
    'mean', 'var', 'std', 'skewness', 'kurtosis',
    'quantile', 'median', 'mode', 'iqr',

    # 假设检验
    'ttest_1samp', 'ttest_ind', 'ttest_rel',
    'chi2_test', 'chi2_contingency',
    'f_test', 'shapiro_wilk',

    # 相关分析
    'pearsonr', 'spearmanr', 'kendalltau',

    # 回归分析
    'linregress', 'ols', 'ridge_regression',

    # 方差分析
    'f_oneway',

    # 非参数统计
    'mannwhitneyu', 'wilcoxon', 'kruskal',
]
