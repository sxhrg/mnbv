"""
HaLa 信号处理 - 最大重叠离散小波变换 (MODWT)

提供 MODWT 及其逆变换、多分辨率分析 (MRA)、小波方差等功能。
MODWT 相比 DWT 具有平移不变性，适合时间序列分析。

纯 Python/NumPy 实现，无外部依赖。
"""

import numpy as np
from typing import Union, Tuple, Optional, List


# ============================================================
#  小波滤波器
# ============================================================

def _get_wavelet_filters(wavelet: str) -> Tuple[np.ndarray, np.ndarray]:
    """
    获取小波的低通和高通滤波器系数

    Args:
        wavelet: 小波名称

    Returns:
        (h, g): 尺度滤波器 h 和小波滤波器 g
    """
    wavelet = wavelet.lower().strip()

    filters = {
        'haar': np.array([1, 1]) / np.sqrt(2),
        'db1': np.array([1, 1]) / np.sqrt(2),
        'db2': np.array([
            0.48296291314469025, 0.8365163037378079,
            0.22414386804185735, -0.12940952255092145
        ]),
        'db3': np.array([
            0.3326705529509569, 0.8068915093133388,
            0.4598775021193313, -0.13501102001039084,
            -0.08544127388224149, 0.035226291882100656
        ]),
        'db4': np.array([
            0.23037781330885523, 0.7148465705525415,
            0.6308807679295904, -0.02798376941698385,
            -0.18703481171888114, 0.030841381835986965,
            0.032883011666982945, -0.010597401784997278
        ]),
        'db5': np.array([
            0.160102397974125, 0.6038292697974729,
            0.7243085284385744, 0.13842814590110342,
            -0.24229488706619015, -0.03224486958502952,
            0.07757149384006515, -0.006241490213011705,
            -0.012580751999015526, 0.003335725285001549
        ]),
        'db6': np.array([
            0.11154074335008017, 0.4946238903983854,
            0.7511339080215775, 0.3152503517092432,
            -0.22626469396516913, -0.12976686756709563,
            0.09750160558707936, 0.02752286553001629,
            -0.031582039318031156, 0.0005538422009938016,
            0.004777257511010651, -0.001077301085308479
        ]),
        'db8': np.array([
            0.05441584224308161, 0.3128715909144659,
            0.6756307362980128, 0.5853546836548691,
            -0.015829105256023893, -0.2840155429624281,
            0.00047248457399797254, 0.12874742662018601,
            -0.01736930100202211, -0.04408825393106826,
            0.013981027917015516, 0.008746094047015655,
            -0.004870352993451574, -0.000391740372995977,
            0.0006754494059985568, -0.00011747678400228192
        ]),
        'db10': np.array([
            0.026670057901, 0.188176800078,
            0.527201188932, 0.688459039454,
            0.281172343661, -0.249846424327,
            -0.195946274377, 0.127369340336,
            0.093057364604, -0.071394147166,
            -0.029457536822, 0.033212674059,
            0.003606553567, -0.010733175483,
            0.001395351747, 0.001992405295,
            -0.000685856695, -0.000116466855,
            0.000093588670, -0.000013264203
        ]),
        'sym2': np.array([
            0.48296291314469025, 0.8365163037378079,
            0.22414386804185735, -0.12940952255092145
        ]),
        'sym4': np.array([
            -0.07576571478927333, -0.02963552764599851,
            0.49761866763201545, 0.8037387518059161,
            0.29785779560527736, -0.09921954357684722,
            -0.01260396726203783, 0.03222310060404270
        ]),
        'sym8': np.array([
            -0.003382415951, -0.000542132332,
            0.031695087811, 0.007607487325,
            -0.143294238351, -0.061273359068,
            0.481359651258, 0.777185751701,
            0.364441894835, -0.051945838108,
            -0.027219029917, 0.049137179674,
            0.003808752014, -0.014952258337,
            -0.000302920515, 0.001889950333
        ]),
        'coif1': np.array([
            -0.01565572813546454, -0.07273261951285,
            0.38486484686420286, 0.85257202021225542,
            0.33789766245780922, -0.07273261951285
        ]),
        'coif2': np.array([
            -0.000720549445364, -0.001823208871,
            0.005611434819393, 0.023680171946334,
            -0.059434418646457, -0.076488599078306,
            0.417005184424, 0.812723635450,
            0.386110066823, -0.067372554722,
            -0.041464936782, 0.016387336463
        ]),
        'la8': np.array([
            -0.07576571478927333, -0.02963552764599851,
            0.49761866763201545, 0.8037387518059161,
            0.29785779560527736, -0.09921954357684722,
            -0.01260396726203783, 0.03222310060404270
        ]),
        'la16': np.array([
            -0.003382415951, -0.000542132332,
            0.031695087811, 0.007607487325,
            -0.143294238351, -0.061273359068,
            0.481359651258, 0.777185751701,
            0.364441894835, -0.051945838108,
            -0.027219029917, 0.049137179674,
            0.003808752014, -0.014952258337,
            -0.000302920515, 0.001889950333
        ]),
    }

    if wavelet not in filters:
        raise ValueError(
            f"未知小波: {wavelet}，支持: {list(filters.keys())}"
        )

    h = filters[wavelet]
    L = len(h)
    g = np.array([(-1)**k * h[L - 1 - k] for k in range(L)])
    return h, g


# ============================================================
#  MODWT 正变换
# ============================================================

def modwt(x, wavelet='db4', level=None):
    """
    最大重叠离散小波变换 (MODWT)

    MODWT 是 DWT 的非抽取版本，具有平移不变性。

    Args:
        x: 输入信号 (1D array)
        wavelet: 小波名称
        level: 分解层数（None 则自动选择 floor(log2(N))）

    Returns:
        W: list of ndarray，W[0..level-1] 为细节系数，W[level] 为近似系数
           每个数组长度与输入相同

    Examples:
        >>> x = np.random.randn(256)
        >>> W = modwt(x, 'db4', level=4)
        >>> len(W)  # 5: W1,W2,W3,W4,V4
        5
    """
    x = np.asarray(x, dtype=float)
    N = len(x)

    h, g = _get_wavelet_filters(wavelet)
    L = len(h)

    if level is None:
        level = int(np.floor(np.log2(N)))
    level = max(1, min(level, int(np.floor(np.log2(N)))))

    W = []
    V = x.copy()

    for j in range(1, level + 1):
        Wj = np.zeros(N)
        Vj = np.zeros(N)
        step = 2 ** (j - 1)

        for t in range(N):
            w_sum = 0.0
            v_sum = 0.0
            for l_idx in range(L):
                idx = (t - l_idx * step) % N
                w_sum += g[l_idx] * V[idx]
                v_sum += h[l_idx] * V[idx]
            Wj[t] = w_sum / np.sqrt(2)
            Vj[t] = v_sum / np.sqrt(2)

        W.append(Wj)
        V = Vj

    W.append(V)
    return W


# ============================================================
#  MODWT 逆变换
# ============================================================

def imodwt(W, wavelet='db4'):
    """
    MODWT 逆变换

    Args:
        W: modwt() 返回的系数列表 [W1, W2, ..., Wj, Vj]
        wavelet: 小波名称（必须与正变换一致）

    Returns:
        重构的信号

    Examples:
        >>> W = modwt(x, 'db4', level=4)
        >>> x_rec = imodwt(W, 'db4')
        >>> np.allclose(x, x_rec, atol=1e-10)
        True
    """
    h, g = _get_wavelet_filters(wavelet)
    L = len(h)
    level = len(W) - 1
    N = len(W[0])

    V = W[level].copy()

    for j in range(level, 0, -1):
        Wj = W[j - 1]
        step = 2 ** (j - 1)

        Vj = np.zeros(N)
        for t in range(N):
            v_sum = 0.0
            for l_idx in range(L):
                idx = (t + l_idx * step) % N
                v_sum += h[l_idx] * V[idx] + g[l_idx] * Wj[idx]
            Vj[t] = v_sum / np.sqrt(2)

        V = Vj

    return V


# ============================================================
#  多分辨率分析 (MRA)
# ============================================================

def modwt_mra(W, wavelet='db4'):
    """
    基于 MODWT 的多分辨率分析 (MRA)

    将信号分解为各尺度的细节分量和平滑分量，
    满足 x = D1 + D2 + ... + Dj + Sj

    Args:
        W: modwt() 返回的系数列表
        wavelet: 小波名称

    Returns:
        D: list of ndarray，D[0..level-1] 为各层细节，D[level] 为平滑分量

    Examples:
        >>> W = modwt(x, 'db4', level=4)
        >>> D = modwt_mra(W, 'db4')
        >>> x_rec = sum(D)  # 完美重构
    """
    level = len(W) - 1
    N = len(W[0])

    D = []

    for j in range(level):
        W_zero = [np.zeros(N) for _ in range(level + 1)]
        W_zero[j] = W[j].copy()
        W_zero[level] = np.zeros(N)
        Dj = imodwt(W_zero, wavelet)
        D.append(Dj)

    W_smooth = [np.zeros(N) for _ in range(level + 1)]
    W_smooth[level] = W[level].copy()
    Sj = imodwt(W_smooth, wavelet)
    D.append(Sj)

    return D


# ============================================================
#  小波方差
# ============================================================

def modwt_variance(W, confidence=0.95):
    """
    MODWT 小波方差估计

    Args:
        W: modwt() 返回的系数列表
        confidence: 置信水平 (0~1)

    Returns:
        dict: variance, ci_lower, ci_upper, scales

    Examples:
        >>> W = modwt(x, 'db4', level=6)
        >>> result = modwt_variance(W)
    """
    level = len(W) - 1
    N = len(W[0])

    variances = np.zeros(level)
    ci_lower = np.zeros(level)
    ci_upper = np.zeros(level)
    scales = np.zeros(level)

    z_map = {0.90: 1.645, 0.95: 1.96, 0.99: 2.576}
    z = z_map.get(confidence, 1.96)

    for j in range(level):
        Wj = W[j]
        var_j = np.mean(Wj ** 2)
        variances[j] = var_j
        scales[j] = 2 ** (j + 1)

        eta = max(N / (2 ** (j + 1)), 1)
        se = var_j * np.sqrt(2.0 / eta)
        ci_lower[j] = max(var_j - z * se, 0)
        ci_upper[j] = var_j + z * se

    return {
        'variance': variances,
        'ci_lower': ci_lower,
        'ci_upper': ci_upper,
        'scales': scales,
    }


# ============================================================
#  小波相关与互相关
# ============================================================

def modwt_wcov(W_x, W_y):
    """
    MODWT 小波协方差

    Args:
        W_x: 信号 x 的 MODWT 系数
        W_y: 信号 y 的 MODWT 系数

    Returns:
        各层小波协方差数组
    """
    level = min(len(W_x), len(W_y)) - 1
    wcov = np.zeros(level)
    for j in range(level):
        wcov[j] = np.mean(W_x[j] * W_y[j])
    return wcov


def modwt_wcor(W_x, W_y):
    """
    MODWT 小波相关

    Args:
        W_x: 信号 x 的 MODWT 系数
        W_y: 信号 y 的 MODWT 系数

    Returns:
        各层小波相关系数数组 (范围 [-1, 1])
    """
    level = min(len(W_x), len(W_y)) - 1
    wcor = np.zeros(level)
    for j in range(level):
        var_x = np.mean(W_x[j] ** 2)
        var_y = np.mean(W_y[j] ** 2)
        cov_xy = np.mean(W_x[j] * W_y[j])
        denom = np.sqrt(var_x * var_y)
        wcor[j] = cov_xy / denom if denom > 1e-15 else 0.0
    return wcor


# ============================================================
#  小波去噪
# ============================================================

def modwt_denoise(x, wavelet='db4', level=None,
                  threshold_rule='universal',
                  threshold_type='soft'):
    """
    基于 MODWT 的小波去噪

    Args:
        x: 含噪信号
        wavelet: 小波名称
        level: 分解层数
        threshold_rule: 'universal' (VisuShrink), 'sure', 'minimax'
        threshold_type: 'soft' 软阈值, 'hard' 硬阈值

    Returns:
        去噪后的信号

    Examples:
        >>> clean = modwt_denoise(noisy_signal, 'sym4', level=4)
    """
    x = np.asarray(x, dtype=float)
    N = len(x)

    W = modwt(x, wavelet, level)
    actual_level = len(W) - 1

    # MAD 噪声估计
    sigma = np.median(np.abs(W[0])) / 0.6745

    for j in range(actual_level):
        Wj = W[j]

        if threshold_rule == 'universal':
            thresh = sigma * np.sqrt(2 * np.log(N))
        elif threshold_rule == 'sure':
            thresh = _sure_threshold(Wj, sigma)
        elif threshold_rule == 'minimax':
            if N >= 32:
                thresh = sigma * (0.3936 + 0.1829 * np.log2(N))
            else:
                thresh = 0
        else:
            thresh = sigma * np.sqrt(2 * np.log(N))

        if threshold_type == 'soft':
            W[j] = np.sign(Wj) * np.maximum(np.abs(Wj) - thresh, 0)
        else:
            W[j] = Wj * (np.abs(Wj) >= thresh)

    return imodwt(W, wavelet)


def _sure_threshold(w, sigma):
    """SURE (Stein Unbiased Risk Estimate) 阈值"""
    N = len(w)
    w_sorted = np.sort(np.abs(w)) ** 2

    risks = np.zeros(N)
    for i in range(N):
        n_below = np.sum(w_sorted <= w_sorted[i])
        risks[i] = (N - 2 * n_below +
                     np.sum(np.minimum(w_sorted, w_sorted[i]))) / N

    best_idx = np.argmin(risks)
    return sigma * np.sqrt(w_sorted[best_idx]) / (np.std(w) + 1e-15)


# ============================================================
#  能量分布
# ============================================================

def modwt_energy(W):
    """
    计算各尺度的能量分布

    Args:
        W: modwt() 返回的系数列表

    Returns:
        dict: energy, proportion, total
    """
    level = len(W) - 1
    energies = np.zeros(level + 1)

    for j in range(level + 1):
        energies[j] = np.sum(W[j] ** 2)

    total = np.sum(energies)
    proportions = energies / total if total > 1e-15 else energies

    return {
        'energy': energies,
        'proportion': proportions,
        'total': total,
    }


__all__ = [
    'modwt', 'imodwt',
    'modwt_mra',
    'modwt_variance',
    'modwt_wcov', 'modwt_wcor',
    'modwt_denoise',
    'modwt_energy',
]
