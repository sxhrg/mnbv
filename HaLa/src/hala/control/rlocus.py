"""
HaLa 控制系统根轨迹模块

提供根轨迹计算和绘制功能。
仅依赖 numpy 和 matplotlib，不依赖 python-control。
"""

import numpy as np
from typing import Optional, Tuple

from hala.control.core import TransferFunction, StateSpace


# ---------------------------------------------------------------------------
# 辅助工具
# ---------------------------------------------------------------------------

def _get_num_den(sys):
    """从系统对象提取分子/分母多项式系数。"""
    if isinstance(sys, TransferFunction):
        num = np.atleast_1d(np.asarray(sys.num, dtype=float))
        den = np.atleast_1d(np.asarray(sys.den, dtype=float))
        return num, den
    elif isinstance(sys, StateSpace):
        # SS → TF: 通过特征多项式和 adjugate 方法 (SISO)
        A = np.atleast_2d(np.asarray(sys.A, dtype=float))
        B = np.atleast_2d(np.asarray(sys.B, dtype=float))
        C = np.atleast_2d(np.asarray(sys.C, dtype=float))
        D = np.atleast_2d(np.asarray(sys.D, dtype=float))
        n = A.shape[0]
        den = np.real(np.poly(np.linalg.eigvals(A)))
        # 用频域采样反推分子多项式
        # 在 n+1 个实数点上采样 G(s) = C(sI-A)^{-1}B + D，再拟合多项式
        d_val = D.item()
        s_pts = np.linspace(1.0, float(n + 2), n + 1)
        g_vals = np.empty(n + 1)
        I_n = np.eye(n)
        for i, s in enumerate(s_pts):
            g_vals[i] = (C @ np.linalg.solve(s * I_n - A, B) + D).item()
        # G(s) = num(s)/den(s) => num(s) = G(s)*den(s)
        num_vals = g_vals * np.polyval(den, s_pts)
        # 分子阶数 <= 分母阶数
        num_order = n if abs(d_val) > 1e-14 else n - 1
        # 最小二乘拟合
        V = np.vander(s_pts, num_order + 1)
        num, _, _, _ = np.linalg.lstsq(V, num_vals, rcond=None)
        # 清理极小系数
        num[np.abs(num) < 1e-10] = 0.0
        return num, den
    else:
        raise TypeError(f"不支持的系统类型: {type(sys)}")


def _get_poles_zeros(sys):
    """获取开环极点和零点。"""
    if isinstance(sys, TransferFunction):
        return np.array(sys.poles), np.array(sys.zeros)
    elif isinstance(sys, StateSpace):
        num, den = _get_num_den(sys)
        return np.roots(den), np.roots(num)
    else:
        raise TypeError(f"不支持的系统类型: {type(sys)}")


# ---------------------------------------------------------------------------
# 根轨迹计算
# ---------------------------------------------------------------------------

def root_locus(sys, kvect=None, n_points=500, plot=None, **kwargs):
    """
    计算根轨迹。

    对每个增益 K，求解 den(s) + K * num(s) = 0 的根。

    参数
    ----
    sys : TransferFunction 或 StateSpace
        开环系统 G(s)
    kvect : array_like, optional
        增益向量。为 None 时自动生成 (logspace)
    n_points : int
        自动生成增益时的点数

    返回
    ----
    roots_array : ndarray, shape (n_poles, len(kvect)), complex
        每列是对应增益下的闭环极点
    gains : ndarray
        增益向量
    """
    num, den = _get_num_den(sys)

    if kvect is None:
        kvect = np.concatenate(([0], np.logspace(-3, 3, n_points - 1)))
    kvect = np.asarray(kvect, dtype=float)

    n_poles = len(den) - 1
    roots_array = np.empty((n_poles, len(kvect)), dtype=complex)

    for i, k in enumerate(kvect):
        # 闭环特征多项式: den + K * num
        # 需要对齐长度（高次在前）
        len_max = max(len(den), len(num))
        d = np.zeros(len_max)
        n = np.zeros(len_max)
        d[len_max - len(den):] = den
        n[len_max - len(num):] = num
        char_poly = d + k * n
        r = np.roots(char_poly)
        # 按虚部排序以保持轨迹连续性
        r = np.sort_complex(r)
        if len(r) < n_poles:
            r = np.append(r, [np.inf + 0j] * (n_poles - len(r)))
        elif len(r) > n_poles:
            r = r[:n_poles]
        roots_array[:, i] = r

    return roots_array, kvect


def rlocus(sys, kvect=None, **kwargs):
    """
    根轨迹计算 + 绘图（root_locus 的别名）。

    参数
    ----
    sys : TransferFunction 或 StateSpace
        开环系统
    kvect : array_like, optional
        增益向量

    返回
    ----
    fig : matplotlib Figure
    """
    import matplotlib.pyplot as plt

    roots, gains = root_locus(sys, kvect)
    ol_poles, ol_zeros = _get_poles_zeros(sys)

    fig, ax = plt.subplots(figsize=(10, 8))

    n_poles = roots.shape[0]
    colors = plt.cm.tab10(np.linspace(0, 1, min(n_poles, 10)))

    plot_kw = {k: v for k, v in kwargs.items() if k not in ('title',)}

    for i in range(n_poles):
        ax.plot(np.real(roots[i, :]), np.imag(roots[i, :]),
                color=colors[i % len(colors)], linewidth=1.5, **plot_kw)

    # 开环极点 (x)
    ax.scatter(np.real(ol_poles), np.imag(ol_poles),
               marker='x', s=100, c='red', zorder=5, label='开环极点')

    # 开环零点 (o)
    if len(ol_zeros) > 0:
        ax.scatter(np.real(ol_zeros), np.imag(ol_zeros),
                   marker='o', s=100, facecolors='none',
                   edgecolors='blue', zorder=5, label='开环零点')

    ax.axvline(x=0, color='k', linestyle='--', alpha=0.3)
    ax.axhline(y=0, color='k', linestyle='--', alpha=0.3)

    ax.set_xlabel('实部')
    ax.set_ylabel('虚部')
    ax.set_title(kwargs.get('title', '根轨迹'))
    ax.grid(True, alpha=0.3)
    ax.legend()

    # 自适应坐标范围
    all_real = np.real(roots.flatten())
    all_imag = np.imag(roots.flatten())
    finite_mask = np.isfinite(all_real) & np.isfinite(all_imag)
    if np.any(finite_mask):
        pad = 0.5
        xr = all_real[finite_mask]
        xi = all_imag[finite_mask]
        x_min = min(np.min(xr), np.min(np.real(ol_poles))) - pad
        x_max = max(np.max(xr), np.max(np.real(ol_poles)), 0) + pad
        y_max = max(np.max(np.abs(xi)),
                    np.max(np.abs(np.imag(ol_poles)))) + pad
        ax.set_xlim(x_min, x_max)
        ax.set_ylim(-y_max, y_max)

    plt.tight_layout()
    return fig
