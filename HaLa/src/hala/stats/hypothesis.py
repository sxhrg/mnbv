"""
HaLa 统计分析 - 假设检验

提供 t 检验、方差分析、非参数检验等假设检验功能。
纯 NumPy 实现，使用 hala.stats.distributions 中的原生分布。
"""

import numpy as np
from typing import Union, Tuple, Optional
from dataclasses import dataclass

from hala.stats.distributions import (
    Normal, StudentT, ChiSquare, F as FDist,
    norm as _norm, t as _t, chi2 as _chi2, f as _f,
)


@dataclass
class TestResult:
    """假设检验结果"""
    statistic: float
    pvalue: float
    method: str = ""

    def __repr__(self):
        return f"TestResult(statistic={self.statistic:.4f}, pvalue={self.pvalue:.4f})"

    def __iter__(self):
        yield self.statistic
        yield self.pvalue

    def __len__(self):
        return 2

    def __getitem__(self, index):
        return (self.statistic, self.pvalue)[index]

    @property
    def significant(self) -> bool:
        """在 α=0.05 水平下是否显著"""
        return self.pvalue < 0.05


def _t_sf(x, df):
    """t 分布的生存函数 sf(x) = 1 - cdf(x)"""
    return 1.0 - _t.cdf(x, df)


def _t_pvalue(stat, df, alternative='two-sided'):
    """根据 t 统计量和自由度计算 p 值"""
    if alternative == 'two-sided':
        return 2.0 * _t_sf(abs(stat), df)
    elif alternative == 'less':
        return _t.cdf(stat, df)
    else:  # greater
        return _t_sf(stat, df)


def _norm_sf(x):
    """标准正态分布的生存函数"""
    return 1.0 - _norm.cdf(x)


def _norm_pvalue(stat, alternative='two-sided'):
    """根据正态统计量计算 p 值"""
    if alternative == 'two-sided':
        return 2.0 * _norm_sf(abs(stat))
    elif alternative == 'less':
        return _norm.cdf(stat)
    else:
        return _norm_sf(stat)


# ============ t 检验 ============

def ttest_1samp(a, popmean: float, alternative: str = 'two-sided') -> TestResult:
    """
    单样本 t 检验

    检验样本均值是否等于给定值。

    参数
    ----
    a : array_like
        样本数据
    popmean : float
        假设的总体均值
    alternative : str
        备择假设: 'two-sided', 'less', 'greater'

    返回
    ----
    result : TestResult
        检验结果

    示例
    ----
    >>> data = [2.3, 2.5, 2.1, 2.4, 2.6]
    >>> result = ttest_1samp(data, popmean=2.0)
    >>> print(f"p值: {result.pvalue:.4f}")
    """
    a = np.asarray(a, dtype=float)
    n = len(a)
    df = n - 1
    mean = np.mean(a)
    se = np.std(a, ddof=1) / np.sqrt(n)
    stat = (mean - popmean) / se
    pval = _t_pvalue(stat, df, alternative)
    return TestResult(statistic=float(stat), pvalue=float(pval), method="单样本 t 检验")


def ttest_ind(a, b, equal_var: bool = True, alternative: str = 'two-sided') -> TestResult:
    """
    独立样本 t 检验

    检验两个独立样本的均值是否相等。

    参数
    ----
    a : array_like
        第一组样本
    b : array_like
        第二组样本
    equal_var : bool
        是否假设方差相等（False 时使用 Welch's t 检验）
    alternative : str
        备择假设

    返回
    ----
    result : TestResult
        检验结果

    示例
    ----
    >>> group1 = [1, 2, 3, 4, 5]
    >>> group2 = [2, 3, 4, 5, 6]
    >>> result = ttest_ind(group1, group2)
    """
    a = np.asarray(a, dtype=float)
    b = np.asarray(b, dtype=float)
    n1, n2 = len(a), len(b)
    m1, m2 = np.mean(a), np.mean(b)
    v1, v2 = np.var(a, ddof=1), np.var(b, ddof=1)

    if equal_var:
        # Pooled variance
        sp2 = ((n1 - 1) * v1 + (n2 - 1) * v2) / (n1 + n2 - 2)
        se = np.sqrt(sp2 * (1.0 / n1 + 1.0 / n2))
        df = n1 + n2 - 2
        method = "独立样本 t 检验"
    else:
        # Welch's t-test
        se = np.sqrt(v1 / n1 + v2 / n2)
        vn1 = v1 / n1
        vn2 = v2 / n2
        df = (vn1 + vn2) ** 2 / (vn1 ** 2 / (n1 - 1) + vn2 ** 2 / (n2 - 1))
        method = "Welch's t 检验"

    stat = (m1 - m2) / se
    pval = _t_pvalue(stat, df, alternative)
    return TestResult(statistic=float(stat), pvalue=float(pval), method=method)


def ttest_rel(a, b, alternative: str = 'two-sided') -> TestResult:
    """
    配对样本 t 检验

    检验配对样本的均值差是否为零。

    参数
    ----
    a : array_like
        第一组样本
    b : array_like
        第二组样本（与 a 配对）
    alternative : str
        备择假设

    返回
    ----
    result : TestResult
        检验结果

    示例
    ----
    >>> before = [5, 6, 7, 8, 9]
    >>> after = [6, 7, 8, 9, 10]
    >>> result = ttest_rel(before, after)
    """
    a = np.asarray(a, dtype=float)
    b = np.asarray(b, dtype=float)
    d = a - b
    return ttest_1samp(d, 0.0, alternative=alternative)


# ============ 方差分析 ============

def f_oneway(*args) -> TestResult:
    """
    单因素方差分析 (One-way ANOVA)

    检验多个组的均值是否相等。

    参数
    ----
    *args : array_like
        各组样本数据

    返回
    ----
    result : TestResult
        检验结果

    示例
    ----
    >>> group1 = [1, 2, 3]
    >>> group2 = [4, 5, 6]
    >>> group3 = [7, 8, 9]
    >>> result = f_oneway(group1, group2, group3)
    """
    groups = [np.asarray(g, dtype=float) for g in args]
    k = len(groups)
    all_data = np.concatenate(groups)
    N = len(all_data)
    grand_mean = np.mean(all_data)

    # Between-group sum of squares
    ss_between = sum(len(g) * (np.mean(g) - grand_mean) ** 2 for g in groups)
    # Within-group sum of squares
    ss_within = sum(np.sum((g - np.mean(g)) ** 2) for g in groups)

    df_between = k - 1
    df_within = N - k

    ms_between = ss_between / df_between
    ms_within = ss_within / df_within

    stat = ms_between / ms_within
    pval = 1.0 - _f.cdf(stat, df_between, df_within)
    return TestResult(statistic=float(stat), pvalue=float(pval), method="单因素方差分析")


def f_twoway(data, factor1, factor2) -> dict:
    """
    Native two-way ANOVA using least-squares model comparisons.
    """
    return _two_way_anova_native(data, factor1, factor2)


def anova(*args) -> TestResult:
    """f_oneway 的别名"""
    return f_oneway(*args)


# ============ 非参数检验 ============

def _rankdata(x):
    """计算秩（处理并列值取平均秩）"""
    x = np.asarray(x, dtype=float)
    n = len(x)
    sorter = np.argsort(x)
    ranks = np.empty(n)
    ranks[sorter] = np.arange(1, n + 1, dtype=float)
    # 处理并列
    sorted_x = x[sorter]
    i = 0
    while i < n:
        j = i
        while j < n and sorted_x[j] == sorted_x[i]:
            j += 1
        if j > i + 1:
            avg_rank = (i + 1 + j) / 2.0
            for k in range(i, j):
                ranks[sorter[k]] = avg_rank
        i = j
    return ranks


def mannwhitneyu(x, y, alternative: str = 'two-sided') -> TestResult:
    """
    Mann-Whitney U 检验

    非参数检验，检验两个独立样本是否来自相同分布。

    参数
    ----
    x : array_like
        第一组样本
    y : array_like
        第二组样本
    alternative : str
        备择假设

    返回
    ----
    result : TestResult
        检验结果
    """
    x = np.asarray(x, dtype=float)
    y = np.asarray(y, dtype=float)
    n1, n2 = len(x), len(y)

    combined = np.concatenate([x, y])
    ranks = _rankdata(combined)
    R1 = np.sum(ranks[:n1])

    U1 = R1 - n1 * (n1 + 1) / 2.0
    U2 = n1 * n2 - U1
    U = min(U1, U2)

    # 正态近似
    mu_U = n1 * n2 / 2.0
    sigma_U = np.sqrt(n1 * n2 * (n1 + n2 + 1) / 12.0)
    z = (U1 - mu_U) / sigma_U

    pval = _norm_pvalue(z, alternative)
    return TestResult(statistic=float(U), pvalue=float(pval), method="Mann-Whitney U 检验")


def wilcoxon(x, y=None, alternative: str = 'two-sided') -> TestResult:
    """
    Wilcoxon 符号秩检验

    非参数配对检验。

    参数
    ----
    x : array_like
        第一组样本（或差值）
    y : array_like, optional
        第二组样本
    alternative : str
        备择假设

    返回
    ----
    result : TestResult
        检验结果
    """
    x = np.asarray(x, dtype=float)
    if y is not None:
        y = np.asarray(y, dtype=float)
        d = x - y
    else:
        d = x

    # 去除零差值
    d = d[d != 0]
    n = len(d)
    if n == 0:
        return TestResult(statistic=0.0, pvalue=1.0, method="Wilcoxon 符号秩检验")

    abs_d = np.abs(d)
    ranks = _rankdata(abs_d)
    W_plus = np.sum(ranks[d > 0])
    W_minus = np.sum(ranks[d < 0])
    T = min(W_plus, W_minus)

    # 正态近似
    mu_T = n * (n + 1) / 4.0
    sigma_T = np.sqrt(n * (n + 1) * (2 * n + 1) / 24.0)
    z = (W_plus - mu_T) / sigma_T

    pval = _norm_pvalue(z, alternative)
    return TestResult(statistic=float(T), pvalue=float(pval), method="Wilcoxon 符号秩检验")


def kruskal(*args) -> TestResult:
    """
    Kruskal-Wallis H 检验

    非参数单因素方差分析。

    参数
    ----
    *args : array_like
        各组样本数据

    返回
    ----
    result : TestResult
        检验结果
    """
    groups = [np.asarray(g, dtype=float) for g in args]
    k = len(groups)
    combined = np.concatenate(groups)
    N = len(combined)
    ranks = _rankdata(combined)

    # 分配秩到各组
    idx = 0
    rank_sums = []
    ns = []
    for g in groups:
        n_i = len(g)
        rank_sums.append(np.sum(ranks[idx:idx + n_i]))
        ns.append(n_i)
        idx += n_i

    # H 统计量
    H = (12.0 / (N * (N + 1))) * sum(R ** 2 / n for R, n in zip(rank_sums, ns)) - 3 * (N + 1)
    df = k - 1
    pval = 1.0 - _chi2.cdf(H, df)
    return TestResult(statistic=float(H), pvalue=float(pval), method="Kruskal-Wallis H 检验")


# ============ 正态性检验 ============

def shapiro(x) -> TestResult:
    """
    Shapiro-Wilk 正态性检验（简化实现）

    使用 D'Agostino-Pearson 方法作为替代。

    参数
    ----
    x : array_like
        样本数据

    返回
    ----
    result : TestResult
        检验结果
    """
    # 使用 normaltest 作为替代实现
    return normaltest(x)


def normaltest(x) -> TestResult:
    """
    D'Agostino-Pearson 正态性检验

    基于偏度和峰度的正态性检验。

    参数
    ----
    x : array_like
        样本数据

    返回
    ----
    result : TestResult
        检验结果
    """
    x = np.asarray(x, dtype=float)
    n = len(x)
    if n < 8:
        raise ValueError("样本量至少需要 8 个观测值")

    # 偏度检验 (D'Agostino)
    m2 = np.mean((x - np.mean(x)) ** 2)
    m3 = np.mean((x - np.mean(x)) ** 3)
    skew = m3 / (m2 ** 1.5) if m2 > 0 else 0.0

    Y = skew * np.sqrt((n + 1) * (n + 3) / (6.0 * (n - 2)))
    beta2 = 3.0 * (n ** 2 + 27 * n - 70) * (n + 1) * (n + 3) / ((n - 2) * (n + 5) * (n + 7) * (n + 9))
    W2 = -1 + np.sqrt(2 * (beta2 - 1))
    delta = 1.0 / np.sqrt(np.log(np.sqrt(W2)))
    alpha_s = np.sqrt(2.0 / (W2 - 1))
    Z1 = delta * np.log(Y / alpha_s + np.sqrt((Y / alpha_s) ** 2 + 1)) if alpha_s > 0 else 0.0

    # 峰度检验
    m4 = np.mean((x - np.mean(x)) ** 4)
    kurt = m4 / (m2 ** 2) - 3.0 if m2 > 0 else 0.0

    E_kurt = -6.0 / (n + 1)
    var_kurt = 24.0 * n * (n - 2) * (n - 3) / ((n + 1) ** 2 * (n + 3) * (n + 5))
    x_kurt = (kurt - E_kurt) / np.sqrt(var_kurt)

    sqrtbeta1 = 6.0 * (n ** 2 - 5 * n + 2) / ((n + 7) * (n + 9)) * np.sqrt(6.0 * (n + 3) * (n + 5) / (n * (n - 2) * (n - 3)))
    A = 6.0 + 8.0 / sqrtbeta1 * (2.0 / sqrtbeta1 + np.sqrt(1 + 4.0 / (sqrtbeta1 ** 2)))
    Z2 = np.sqrt(9.0 * A / 2.0) * (1 - 2.0 / (9.0 * A) - ((1 - 2.0 / A) / (1 + x_kurt * np.sqrt(2.0 / (A - 4)))) ** (1.0 / 3.0))

    # 合并统计量
    K2 = Z1 ** 2 + Z2 ** 2
    pval = 1.0 - _chi2.cdf(K2, 2)
    return TestResult(statistic=float(K2), pvalue=float(pval), method="D'Agostino-Pearson 检验")


def kstest(x, cdf: str = 'norm', args: tuple = (), alternative: str = 'two-sided') -> TestResult:
    """
    Kolmogorov-Smirnov 检验

    检验样本是否来自指定分布。

    参数
    ----
    x : array_like
        样本数据
    cdf : str
        理论分布名称: 'norm', 'expon', 'uniform'
    args : tuple
        分布参数
    alternative : str
        备择假设

    返回
    ----
    result : TestResult
        检验结果

    示例
    ----
    >>> data = np.random.normal(0, 1, 100)
    >>> result = kstest(data, 'norm')
    """
    x = np.sort(np.asarray(x, dtype=float))
    n = len(x)

    # 选择理论 CDF
    _dist_map = {
        'norm': lambda v: _norm.cdf(v, *args) if args else _norm.cdf(v),
        'expon': lambda v: 1.0 - np.exp(-v),
        'uniform': lambda v: np.clip(v, 0, 1),
    }
    if cdf not in _dist_map:
        raise ValueError(f"不支持的分布: {cdf}，可选 'norm', 'expon', 'uniform'")
    cdf_func = _dist_map[cdf]

    # 计算经验 CDF
    ecdf = np.arange(1, n + 1) / n
    ecdf_prev = np.arange(0, n) / n
    theoretical = cdf_func(x)

    # D 统计量
    D_plus = np.max(ecdf - theoretical)
    D_minus = np.max(theoretical - ecdf_prev)

    if alternative == 'less':
        D = D_plus
    elif alternative == 'greater':
        D = D_minus
    else:
        D = max(D_plus, D_minus)

    # Kolmogorov 近似 p 值
    sqrt_n = np.sqrt(n)
    lam = (sqrt_n + 0.12 + 0.11 / sqrt_n) * D
    # Kolmogorov 分布近似
    if lam < 0.27:
        pval = 1.0
    elif lam < 1.0:
        q = np.exp(-1.233701 * lam ** (-2))
        pval = 1.0 - 2.506628 / lam * (q - q ** 9 + q ** 25)
    else:
        q = np.exp(-2 * lam ** 2)
        pval = 2.0 * (q - q ** 4 + q ** 9)

    pval = np.clip(pval, 0.0, 1.0)
    return TestResult(statistic=float(D), pvalue=float(pval), method="Kolmogorov-Smirnov 检验")


# ============ 相关性检验 ============

def pearsonr(x, y) -> TestResult:
    """
    Pearson 相关系数检验

    参数
    ----
    x : array_like
        第一个变量
    y : array_like
        第二个变量

    返回
    ----
    result : TestResult
        检验结果（statistic 为相关系数）

    示例
    ----
    >>> x = [1, 2, 3, 4, 5]
    >>> y = [2, 4, 5, 4, 5]
    >>> result = pearsonr(x, y)
    >>> print(f"相关系数: {result.statistic:.4f}")
    """
    x = np.asarray(x, dtype=float)
    y = np.asarray(y, dtype=float)
    n = len(x)
    mx, my = np.mean(x), np.mean(y)
    xm, ym = x - mx, y - my
    r_num = np.sum(xm * ym)
    r_den = np.sqrt(np.sum(xm ** 2) * np.sum(ym ** 2))
    r = r_num / r_den if r_den > 0 else 0.0

    # t 统计量
    if abs(r) < 1.0:
        t_stat = r * np.sqrt((n - 2) / (1 - r ** 2))
        pval = _t_pvalue(t_stat, n - 2, 'two-sided')
    else:
        pval = 0.0

    return TestResult(statistic=float(r), pvalue=float(pval), method="Pearson 相关")


def spearmanr(x, y=None) -> TestResult:
    """
    Spearman 秩相关系数检验

    参数
    ----
    x : array_like
        第一个变量
    y : array_like, optional
        第二个变量

    返回
    ----
    result : TestResult
        检验结果
    """
    x = np.asarray(x, dtype=float)
    if y is not None:
        y = np.asarray(y, dtype=float)
    else:
        raise ValueError("需要提供 y 参数")

    rx = _rankdata(x)
    ry = _rankdata(y)
    return pearsonr(rx, ry)


def kendalltau(x, y) -> TestResult:
    """
    Kendall's tau 相关系数检验

    参数
    ----
    x : array_like
        第一个变量
    y : array_like
        第二个变量

    返回
    ----
    result : TestResult
        检验结果
    """
    x = np.asarray(x, dtype=float)
    y = np.asarray(y, dtype=float)
    n = len(x)

    concordant = 0
    discordant = 0
    for i in range(n):
        for j in range(i + 1, n):
            dx = x[j] - x[i]
            dy = y[j] - y[i]
            prod = dx * dy
            if prod > 0:
                concordant += 1
            elif prod < 0:
                discordant += 1

    tau = (concordant - discordant) / (n * (n - 1) / 2) if n > 1 else 0.0

    # 正态近似
    sigma = np.sqrt(2 * (2 * n + 5) / (9 * n * (n - 1))) if n > 1 else 1.0
    z = tau / sigma
    pval = _norm_pvalue(z, 'two-sided')

    return TestResult(statistic=float(tau), pvalue=float(pval), method="Kendall's tau")


# ============ 卡方检验 ============

def chisquare(f_obs, f_exp=None, ddof: int = 0) -> TestResult:
    """
    卡方拟合优度检验

    参数
    ----
    f_obs : array_like
        观测频数
    f_exp : array_like, optional
        期望频数
    ddof : int
        自由度修正

    返回
    ----
    result : TestResult
        检验结果

    示例
    ----
    >>> observed = [16, 18, 16, 14, 12, 12]
    >>> result = chisquare(observed)
    """
    f_obs = np.asarray(f_obs, dtype=float)
    if f_exp is None:
        f_exp = np.full_like(f_obs, np.mean(f_obs))
    else:
        f_exp = np.asarray(f_exp, dtype=float)

    stat = np.sum((f_obs - f_exp) ** 2 / f_exp)
    df = len(f_obs) - 1 - ddof
    pval = 1.0 - _chi2.cdf(stat, df)
    return TestResult(statistic=float(stat), pvalue=float(pval), method="卡方拟合优度检验")


def chi2_contingency(observed, correction: bool = True) -> Tuple[float, float, int, np.ndarray]:
    """
    卡方独立性检验

    参数
    ----
    observed : array_like
        列联表（观测频数）
    correction : bool
        是否使用 Yates 连续性校正

    返回
    ----
    chi2 : float
        卡方统计量
    p : float
        p 值
    dof : int
        自由度
    expected : ndarray
        期望频数

    示例
    ----
    >>> table = [[10, 20, 30], [6, 9, 17]]
    >>> chi2, p, dof, expected = chi2_contingency(table)
    """
    observed = np.asarray(observed, dtype=float)
    row_sums = observed.sum(axis=1, keepdims=True)
    col_sums = observed.sum(axis=0, keepdims=True)
    total = observed.sum()
    expected = row_sums * col_sums / total

    r, c = observed.shape
    dof = (r - 1) * (c - 1)

    diff = np.abs(observed - expected)
    if correction and r == 2 and c == 2:
        diff = np.maximum(diff - 0.5, 0)

    chi2_stat = np.sum(diff ** 2 / expected)
    pval = 1.0 - _chi2.cdf(chi2_stat, dof)

    return float(chi2_stat), float(pval), dof, expected


def _categorical_design(values):
    values = np.asarray(values)
    levels, inverse = np.unique(values, return_inverse=True)
    if levels.size < 2:
        raise ValueError("each factor must contain at least two levels")
    design = np.zeros((len(values), max(levels.size - 1, 0)), dtype=float)
    for level_index in range(1, levels.size):
        design[:, level_index - 1] = (inverse == level_index).astype(float)
    return levels, design


def _fit_linear_model(design, y):
    coefficients, _, rank, _ = np.linalg.lstsq(design, y, rcond=None)
    residuals = y - design @ coefficients
    rss = float(np.sum(residuals ** 2))
    df_resid = len(y) - int(rank)
    return rss, int(rank), df_resid


def _two_way_cell_counts(factor1, factor2):
    cells = {}
    for level_a, level_b in zip(np.asarray(factor1).tolist(), np.asarray(factor2).tolist()):
        key = (level_a, level_b)
        cells[key] = cells.get(key, 0) + 1
    return cells


def _anova_test_result(sum_squares, df_effect, mse_resid, df_resid, method):
    if df_effect <= 0 or df_resid <= 0 or mse_resid < 0:
        return TestResult(statistic=float("nan"), pvalue=float("nan"), method=method)

    if mse_resid == 0.0:
        statistic = float("inf") if sum_squares > 0 else 0.0
        pvalue = 0.0 if sum_squares > 0 else 1.0
        return TestResult(statistic=statistic, pvalue=pvalue, method=method)

    statistic = (sum_squares / df_effect) / mse_resid
    pvalue = 1.0 - _f.cdf(statistic, df_effect, df_resid)
    return TestResult(statistic=float(statistic), pvalue=float(pvalue), method=method)


def _two_way_anova_native(data, factor1, factor2) -> dict:
    """
    Native two-way ANOVA using least-squares model comparisons.
    """
    y = np.asarray(data, dtype=float).reshape(-1)
    factor1 = np.asarray(factor1).reshape(-1)
    factor2 = np.asarray(factor2).reshape(-1)

    if len(y) != len(factor1) or len(y) != len(factor2):
        raise ValueError("data, factor1, and factor2 must have the same length")
    if y.size == 0:
        raise ValueError("data, factor1, and factor2 must be non-empty")
    if not np.all(np.isfinite(y)):
        raise ValueError("data must contain only finite values")

    a_levels, a_design = _categorical_design(factor1)
    b_levels, b_design = _categorical_design(factor2)
    cell_counts = _two_way_cell_counts(factor1, factor2)

    for level_a in a_levels.tolist():
        for level_b in b_levels.tolist():
            if (level_a, level_b) not in cell_counts:
                raise ValueError("two-way ANOVA requires observations in every factor combination")

    if min(cell_counts.values()) < 2:
        raise ValueError("two-way ANOVA requires replicated observations in every factor combination")

    n_samples = len(y)
    if n_samples <= (len(a_levels) * len(b_levels)):
        raise ValueError("two-way ANOVA requires replicated observations")

    intercept = np.ones((n_samples, 1), dtype=float)
    design_a = np.column_stack([intercept, a_design])
    design_b = np.column_stack([intercept, b_design])
    design_ab = np.column_stack([intercept, a_design, b_design])

    if a_design.shape[1] and b_design.shape[1]:
        interaction = np.einsum("ij,ik->ijk", a_design, b_design).reshape(n_samples, -1)
        design_full = np.column_stack([design_ab, interaction])
    else:
        design_full = design_ab

    rss_a, rank_a, _ = _fit_linear_model(design_a, y)
    rss_b, rank_b, _ = _fit_linear_model(design_b, y)
    rss_ab, rank_ab, _ = _fit_linear_model(design_ab, y)
    rss_full, rank_full, df_resid = _fit_linear_model(design_full, y)

    if df_resid <= 0:
        raise ValueError("two-way ANOVA requires positive residual degrees of freedom")

    ss_factor1 = max(rss_b - rss_ab, 0.0)
    ss_factor2 = max(rss_a - rss_ab, 0.0)
    ss_interaction = max(rss_ab - rss_full, 0.0)

    df_factor1 = rank_ab - rank_b
    df_factor2 = rank_ab - rank_a
    df_interaction = rank_full - rank_ab
    mse_resid = rss_full / df_resid

    return {
        'factor1': _anova_test_result(
            ss_factor1, df_factor1, mse_resid, df_resid, "two-way ANOVA factor1"
        ),
        'factor2': _anova_test_result(
            ss_factor2, df_factor2, mse_resid, df_resid, "two-way ANOVA factor2"
        ),
        'interaction': _anova_test_result(
            ss_interaction, df_interaction, mse_resid, df_resid, "two-way ANOVA interaction"
        ),
    }
