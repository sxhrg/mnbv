"""
HaLa 可视化 - 科学绑图

提供误差棒图、极坐标图、Bode 图、Smith 圆图、QQ 图等科学绘图功能。
"""

import numpy as np
from typing import Optional, List, Tuple


def _get_plt():
    """获取 matplotlib.pyplot"""
    import matplotlib.pyplot as plt
    return plt


# ============ 统计图 ============

def errorbar_plot(x, y, yerr=None, xerr=None, fmt='o-', capsize=3,
                  label=None, **kwargs):
    """误差棒图"""
    plt = _get_plt()
    plt.errorbar(x, y, yerr=yerr, xerr=xerr, fmt=fmt, capsize=capsize,
                 label=label, **kwargs)
    if label:
        plt.legend()


def stem_plot(x, y, linefmt='-', markerfmt='o', basefmt='k-', label=None, **kwargs):
    """茎叶图"""
    plt = _get_plt()
    plt.stem(x, y, linefmt=linefmt, markerfmt=markerfmt, basefmt=basefmt,
             label=label, **kwargs)
    if label:
        plt.legend()


def violin_plot(data_list, labels=None, showmeans=True, showmedians=True, **kwargs):
    """小提琴图"""
    plt = _get_plt()
    parts = plt.violinplot(data_list, showmeans=showmeans, showmedians=showmedians, **kwargs)
    if labels:
        plt.xticks(range(1, len(labels) + 1), labels)
    return parts


def box_plot(data_list, labels=None, notch=False, **kwargs):
    """箱线图"""
    plt = _get_plt()
    bp = plt.boxplot(data_list, labels=labels, notch=notch, patch_artist=True, **kwargs)
    return bp


def qq_plot(data, dist='norm', ax=None, **kwargs):
    """
    QQ 图（分位数-分位数图）

    参数
    ----
    data : array — 样本数据
    dist : str — 理论分布 ('norm')
    """
    plt = _get_plt()
    data = np.sort(np.asarray(data, dtype=float))
    n = len(data)

    # 理论分位数
    probs = (np.arange(1, n + 1) - 0.5) / n
    if dist == 'norm':
        # 正态分布逆 CDF（近似）
        theoretical = np.sqrt(2) * _erfinv(2 * probs - 1)
    else:
        theoretical = probs

    if ax is None:
        plt.scatter(theoretical, data, s=20, alpha=0.7, **kwargs)
        # 参考线
        q25, q75 = np.percentile(data, [25, 75])
        t25, t75 = np.percentile(theoretical, [25, 75])
        slope = (q75 - q25) / (t75 - t25) if t75 != t25 else 1
        intercept = q25 - slope * t25
        x_line = np.array([theoretical.min(), theoretical.max()])
        plt.plot(x_line, slope * x_line + intercept, 'r--', linewidth=1)
        plt.xlabel('理论分位数')
        plt.ylabel('样本分位数')
        plt.title('QQ 图')
    else:
        ax.scatter(theoretical, data, s=20, alpha=0.7, **kwargs)


def _erfinv(x):
    """误差函数逆（近似）"""
    a = 0.147
    ln_term = np.log(np.clip(1 - x ** 2, 1e-15, None))
    term1 = 2 / (np.pi * a) + ln_term / 2
    result = np.sign(x) * np.sqrt(np.sqrt(term1 ** 2 - ln_term / a) - term1)
    return result


def pp_plot(data, dist='norm', **kwargs):
    """PP 图（概率-概率图）"""
    plt = _get_plt()
    data = np.sort(np.asarray(data, dtype=float))
    n = len(data)

    empirical = (np.arange(1, n + 1) - 0.5) / n

    if dist == 'norm':
        mu, sigma = np.mean(data), np.std(data)
        theoretical = 0.5 * (1 + _erf((data - mu) / (sigma * np.sqrt(2))))
    else:
        theoretical = empirical

    plt.scatter(theoretical, empirical, s=20, alpha=0.7, **kwargs)
    plt.plot([0, 1], [0, 1], 'r--', linewidth=1)
    plt.xlabel('理论累积概率')
    plt.ylabel('经验累积概率')
    plt.title('PP 图')


def _erf(x):
    """误差函数近似"""
    t = 1.0 / (1.0 + 0.3275911 * np.abs(x))
    coeffs = [0.254829592, -0.284496736, 1.421413741, -1.453152027, 1.061405429]
    poly = coeffs[0] * t
    for i, c in enumerate(coeffs[1:], 2):
        poly += c * t ** i
    return np.sign(x) * (1 - poly * np.exp(-x ** 2))


def correlation_matrix(data, labels=None, cmap='RdBu_r', **kwargs):
    """相关矩阵热力图"""
    plt = _get_plt()
    data = np.asarray(data, dtype=float)
    if data.ndim == 1:
        raise ValueError("需要二维数据")

    corr = np.corrcoef(data.T)
    im = plt.imshow(corr, cmap=cmap, vmin=-1, vmax=1, **kwargs)
    plt.colorbar(im, label='相关系数')

    n = corr.shape[0]
    for i in range(n):
        for j in range(n):
            plt.text(j, i, f'{corr[i, j]:.2f}', ha='center', va='center', fontsize=8)

    if labels:
        plt.xticks(range(n), labels, rotation=45)
        plt.yticks(range(n), labels)
    plt.title('相关矩阵')


def parallel_coordinates(data, labels, class_col=-1, **kwargs):
    """平行坐标图"""
    plt = _get_plt()
    data = np.asarray(data, dtype=float)
    classes = data[:, class_col].astype(int)
    features = np.delete(data, class_col, axis=1)

    n_features = features.shape[1]
    x = np.arange(n_features)

    # 归一化
    mins = features.min(axis=0)
    maxs = features.max(axis=0)
    ranges = maxs - mins
    ranges[ranges == 0] = 1
    normalized = (features - mins) / ranges

    unique_classes = np.unique(classes)
    colors = plt.cm.tab10(np.linspace(0, 1, len(unique_classes)))

    for cls, color in zip(unique_classes, colors):
        mask = classes == cls
        for row in normalized[mask]:
            plt.plot(x, row, color=color, alpha=0.3)

    if labels:
        plt.xticks(x, labels[:n_features], rotation=45)
    plt.ylabel('归一化值')
    plt.title('平行坐标图')


# ============ 控制系统图 ============

def polar_plot(theta, r, **kwargs):
    """极坐标图"""
    plt = _get_plt()
    ax = plt.subplot(111, projection='polar')
    ax.plot(theta, r, **kwargs)
    return ax


def bode_plot(freq, mag, phase, **kwargs):
    """
    Bode 图

    参数
    ----
    freq : array — 频率 (Hz 或 rad/s)
    mag : array — 幅值 (dB)
    phase : array — 相位 (度)
    """
    plt = _get_plt()
    fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(8, 6))

    ax1.semilogx(freq, mag, **kwargs)
    ax1.set_ylabel('幅值 (dB)')
    ax1.grid(True, which='both', alpha=0.3)
    ax1.set_title('Bode 图')

    ax2.semilogx(freq, phase, **kwargs)
    ax2.set_ylabel('相位 (°)')
    ax2.set_xlabel('频率')
    ax2.grid(True, which='both', alpha=0.3)

    plt.tight_layout()
    return fig, (ax1, ax2)


def nyquist_plot(real, imag, **kwargs):
    """Nyquist 图"""
    plt = _get_plt()
    plt.plot(real, imag, **kwargs)
    plt.plot(real, -np.array(imag), '--', alpha=0.5)
    plt.plot(-1, 0, 'rx', markersize=10)
    plt.xlabel('实部')
    plt.ylabel('虚部')
    plt.title('Nyquist 图')
    plt.grid(True, alpha=0.3)
    plt.axis('equal')


def root_locus_plot(poles_list, zeros=None, **kwargs):
    """根轨迹图"""
    plt = _get_plt()
    poles_list = np.asarray(poles_list, dtype=complex)

    for i in range(poles_list.shape[1]):
        trajectory = poles_list[:, i]
        plt.plot(trajectory.real, trajectory.imag, '.', markersize=2, **kwargs)

    # 标记开环极点和零点
    plt.plot(poles_list[0].real, poles_list[0].imag, 'x', color='red',
             markersize=10, label='极点')
    if zeros is not None:
        zeros = np.asarray(zeros, dtype=complex)
        plt.plot(zeros.real, zeros.imag, 'o', color='blue',
                 markersize=10, fillstyle='none', label='零点')

    plt.axhline(y=0, color='k', linewidth=0.5)
    plt.axvline(x=0, color='k', linewidth=0.5)
    plt.xlabel('实部')
    plt.ylabel('虚部')
    plt.title('根轨迹')
    plt.legend()
    plt.grid(True, alpha=0.3)


def pzmap(poles, zeros=None, **kwargs):
    """零极点图"""
    plt = _get_plt()
    poles = np.asarray(poles, dtype=complex)
    plt.plot(poles.real, poles.imag, 'x', color='red', markersize=10, label='极点')
    if zeros is not None:
        zeros = np.asarray(zeros, dtype=complex)
        plt.plot(zeros.real, zeros.imag, 'o', color='blue', markersize=10,
                 fillstyle='none', label='零点')

    # 单位圆
    theta = np.linspace(0, 2 * np.pi, 100)
    plt.plot(np.cos(theta), np.sin(theta), 'k--', alpha=0.3)
    plt.axhline(y=0, color='k', linewidth=0.5)
    plt.axvline(x=0, color='k', linewidth=0.5)
    plt.xlabel('实部')
    plt.ylabel('虚部')
    plt.title('零极点图')
    plt.legend()
    plt.grid(True, alpha=0.3)
    plt.axis('equal')


def smith_chart(z_data, z0: float = 50.0, **kwargs):
    """
    Smith 圆图

    参数
    ----
    z_data : array (complex) — 阻抗数据
    z0 : float — 特征阻抗
    """
    plt = _get_plt()
    z_data = np.asarray(z_data, dtype=complex)

    # 归一化阻抗 → 反射系数
    gamma = (z_data / z0 - 1) / (z_data / z0 + 1)

    fig, ax = plt.subplots(figsize=(8, 8))

    # 画 Smith 圆图网格
    theta = np.linspace(0, 2 * np.pi, 200)
    ax.plot(np.cos(theta), np.sin(theta), 'k-', linewidth=0.5)

    # 等电阻圆
    for r in [0, 0.2, 0.5, 1, 2, 5]:
        center = r / (1 + r)
        radius = 1 / (1 + r)
        circle = center + radius * np.exp(1j * theta)
        mask = np.abs(circle) <= 1.01
        ax.plot(circle[mask].real, circle[mask].imag, 'k-', linewidth=0.3, alpha=0.5)

    # 等电抗圆
    for x_val in [0.2, 0.5, 1, 2, 5]:
        for sign in [1, -1]:
            center_y = sign / x_val
            radius = 1 / x_val
            circle = 1 + 1j * center_y + radius * np.exp(1j * theta)
            gamma_c = (circle - 1) / (circle + 1)
            mask = np.abs(gamma_c) <= 1.01
            ax.plot(gamma_c[mask].real, gamma_c[mask].imag, 'k-',
                    linewidth=0.3, alpha=0.5)

    # 数据点
    ax.plot(gamma.real, gamma.imag, 'b.-', **kwargs)
    ax.set_aspect('equal')
    ax.set_title('Smith 圆图')
    ax.grid(False)
    return fig, ax


# ============ 信号处理图 ============

def spectrogram_plot(t, f, Sxx, cmap='viridis', **kwargs):
    """频谱图"""
    plt = _get_plt()
    plt.pcolormesh(t, f, 10 * np.log10(np.abs(Sxx) + 1e-12), cmap=cmap, **kwargs)
    plt.colorbar(label='功率谱密度 (dB)')
    plt.xlabel('时间 (s)')
    plt.ylabel('频率 (Hz)')
    plt.title('频谱图')


def constellation_plot(symbols, **kwargs):
    """星座图（通信系统）"""
    plt = _get_plt()
    symbols = np.asarray(symbols, dtype=complex)
    plt.scatter(symbols.real, symbols.imag, s=10, alpha=0.5, **kwargs)
    plt.axhline(y=0, color='k', linewidth=0.5)
    plt.axvline(x=0, color='k', linewidth=0.5)
    plt.xlabel('同相 (I)')
    plt.ylabel('正交 (Q)')
    plt.title('星座图')
    plt.grid(True, alpha=0.3)
    plt.axis('equal')


def eye_diagram(signal, samples_per_symbol: int, n_symbols: int = 2, **kwargs):
    """
    眼图

    参数
    ----
    signal : array — 信号
    samples_per_symbol : int — 每符号采样数
    n_symbols : int — 每段显示的符号数
    """
    plt = _get_plt()
    segment_len = samples_per_symbol * n_symbols
    n_segments = len(signal) // segment_len

    t = np.arange(segment_len) / samples_per_symbol

    for i in range(n_segments):
        segment = signal[i * segment_len:(i + 1) * segment_len]
        plt.plot(t, segment, 'b-', alpha=0.05, linewidth=0.5)

    plt.xlabel('时间 (符号周期)')
    plt.ylabel('幅值')
    plt.title('眼图')
    plt.grid(True, alpha=0.3)


def waterfall_plot(data_list, offset=1.0, **kwargs):
    """瀑布图"""
    plt = _get_plt()
    for i, data in enumerate(data_list):
        x = np.arange(len(data))
        plt.plot(x, data + i * offset, **kwargs)
    plt.xlabel('样本')
    plt.ylabel('幅值')
    plt.title('瀑布图')
