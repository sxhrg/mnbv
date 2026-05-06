"""
HaLa 控制系统频域响应模块

提供 Bode 图、Nyquist 图、Nichols 图、稳定裕度等功能。
仅依赖 numpy 和 matplotlib，不依赖 python-control。
"""

import numpy as np
from typing import Optional, Tuple
from dataclasses import dataclass

from hala.control.core import TransferFunction, StateSpace


# ---------------------------------------------------------------------------
# 辅助工具
# ---------------------------------------------------------------------------

def _get_tf_coeffs(sys):
    """从 TransferFunction 或 StateSpace 获取 (num, den) 系数数组。"""
    if isinstance(sys, TransferFunction):
        return np.atleast_1d(np.asarray(sys.num, dtype=float)), \
               np.atleast_1d(np.asarray(sys.den, dtype=float))
    elif isinstance(sys, StateSpace):
        # 转换为传递函数: C @ inv(sI - A) @ B + D
        # 对 SISO 系统使用 scipy-free 的方法：
        # num/den 通过特征多项式计算
        A = np.atleast_2d(np.asarray(sys.A, dtype=float))
        B = np.atleast_2d(np.asarray(sys.B, dtype=float))
        C = np.atleast_2d(np.asarray(sys.C, dtype=float))
        D = np.atleast_2d(np.asarray(sys.D, dtype=float))
        n = A.shape[0]
        # den = det(sI - A) 即 A 的特征多项式
        den = np.real(np.poly(A))
        # num: 使用 C @ adj(sI - A) @ B + D * det(sI - A)
        # 对 SISO: 直接在频域计算更可靠，这里返回 None 表示用 SS 模式
        return None, None
    else:
        raise TypeError(f"不支持的系统类型: {type(sys)}")


def _auto_omega(sys, n_points=1000):
    """根据系统极点和零点自动生成频率向量。"""
    features = []
    if isinstance(sys, TransferFunction):
        p = sys.poles
        z = sys.zeros
        if p is not None and len(p) > 0:
            features.extend(np.abs(p))
        if z is not None and len(z) > 0:
            features.extend(np.abs(z))
    elif isinstance(sys, StateSpace):
        A = np.atleast_2d(np.asarray(sys.A, dtype=float))
        eigvals = np.linalg.eigvals(A)
        features.extend(np.abs(eigvals))

    # 过滤掉零值和无穷值
    features = [f for f in features if np.isfinite(f) and f > 0]

    if len(features) == 0:
        w_min, w_max = 1e-2, 1e2
    else:
        w_center = np.median(features)
        w_min = min(features) / 10.0
        w_max = max(features) * 10.0
        # 确保至少跨越 4 个数量级
        if w_max / w_min < 1e2:
            w_min = w_center / 1e2
            w_max = w_center * 1e2

    return np.logspace(np.log10(max(w_min, 1e-6)), np.log10(w_max), n_points)


# ---------------------------------------------------------------------------
# 数据类
# ---------------------------------------------------------------------------

@dataclass
class FreqResponse:
    """频率响应结果"""
    omega: np.ndarray
    magnitude: np.ndarray
    phase: np.ndarray  # 度

    @property
    def mag_db(self) -> np.ndarray:
        return 20 * np.log10(np.maximum(self.magnitude, 1e-30))

    @property
    def freq_hz(self) -> np.ndarray:
        return self.omega / (2 * np.pi)


@dataclass
class Margins:
    """稳定裕度结果"""
    gm: float       # 增益裕度 (线性)
    pm: float       # 相位裕度 (度)
    wcg: float      # 增益交叉频率 (rad/s)  — |G|=1 处
    wcp: float      # 相位交叉频率 (rad/s)  — phase=-180° 处
    gm_db: float = None

    def __post_init__(self):
        if self.gm_db is None and self.gm is not None:
            if self.gm > 0 and np.isfinite(self.gm):
                self.gm_db = 20 * np.log10(self.gm)
            else:
                self.gm_db = float('inf')


# ---------------------------------------------------------------------------
# 核心：频率响应计算
# ---------------------------------------------------------------------------

def freqresp(sys, omega=None):
    """
    计算频率响应 G(jw)，返回复数数组。

    参数
    ----
    sys : TransferFunction 或 StateSpace
    omega : array_like, optional
        频率向量 (rad/s)

    返回
    ----
    H : ndarray (complex)
        频率响应复数值
    """
    if omega is None:
        omega = _auto_omega(sys)
    omega = np.asarray(omega, dtype=float)
    jw = 1j * omega

    if isinstance(sys, TransferFunction):
        num = np.atleast_1d(np.asarray(sys.num, dtype=float))
        den = np.atleast_1d(np.asarray(sys.den, dtype=float))
        H = np.polyval(num, jw) / np.polyval(den, jw)
    elif isinstance(sys, StateSpace):
        A = np.atleast_2d(np.asarray(sys.A, dtype=float))
        B = np.atleast_2d(np.asarray(sys.B, dtype=float))
        C = np.atleast_2d(np.asarray(sys.C, dtype=float))
        D = np.atleast_2d(np.asarray(sys.D, dtype=float))
        n = A.shape[0]
        I_n = np.eye(n)
        H = np.empty(len(omega), dtype=complex)
        for k, w in enumerate(omega):
            resolvent = np.linalg.solve(jw[k] * I_n - A, B)
            H[k] = (C @ resolvent + D).item()
    else:
        raise TypeError(f"不支持的系统类型: {type(sys)}")

    return H


# ---------------------------------------------------------------------------
# Bode
# ---------------------------------------------------------------------------

def bode(sys, omega=None, n_points=1000):
    """
    计算 Bode 图数据。

    返回
    ----
    (omega, magnitude_db, phase_deg)
    """
    if omega is None:
        omega = _auto_omega(sys, n_points)
    omega = np.asarray(omega, dtype=float)

    H = freqresp(sys, omega)
    mag_db = 20 * np.log10(np.maximum(np.abs(H), 1e-30))
    phase_deg = np.degrees(np.unwrap(np.angle(H)))

    return omega, mag_db, phase_deg


def bode_plot(sys, omega=None, **kwargs):
    """
    绘制 Bode 图（幅频 + 相频）。

    返回
    ----
    fig : matplotlib Figure
    """
    import matplotlib.pyplot as plt

    omega, mag_db, phase_deg = bode(sys, omega)

    fig, axes = plt.subplots(2, 1, figsize=(10, 8), sharex=True)

    plot_kw = {k: v for k, v in kwargs.items()
               if k not in ('title', 'margins')}

    # 幅频
    axes[0].semilogx(omega, mag_db, **plot_kw)
    axes[0].set_ylabel('幅值 (dB)')
    axes[0].set_title(kwargs.get('title', 'Bode 图'))
    axes[0].grid(True, which='both', alpha=0.3)
    axes[0].axhline(y=0, color='k', linestyle='--', alpha=0.3)

    # 相频
    axes[1].semilogx(omega, phase_deg, **plot_kw)
    axes[1].set_xlabel('频率 (rad/s)')
    axes[1].set_ylabel('相位 (°)')
    axes[1].grid(True, which='both', alpha=0.3)
    axes[1].axhline(y=-180, color='k', linestyle='--', alpha=0.3)

    # 稳定裕度标注
    if kwargs.get('margins', False):
        m = stability_margins(sys)
        if m.wcp is not None and np.isfinite(m.wcp):
            axes[0].axvline(x=m.wcp, color='r', linestyle=':', alpha=0.5)
            axes[0].annotate(f'GM={m.gm_db:.1f}dB', xy=(m.wcp, 0),
                             xytext=(m.wcp * 1.5, 5), fontsize=9)
        if m.wcg is not None and np.isfinite(m.wcg):
            axes[1].axvline(x=m.wcg, color='g', linestyle=':', alpha=0.5)
            axes[1].annotate(f'PM={m.pm:.1f}°', xy=(m.wcg, -180),
                             xytext=(m.wcg * 1.5, -160), fontsize=9)

    plt.tight_layout()
    return fig


# ---------------------------------------------------------------------------
# Nyquist
# ---------------------------------------------------------------------------

def nyquist(sys, omega=None, n_points=1000):
    """
    计算 Nyquist 图数据。

    返回
    ----
    (real, imag) — G(jw) 的实部和虚部
    """
    if omega is None:
        omega = _auto_omega(sys, n_points)
    omega = np.asarray(omega, dtype=float)

    H = freqresp(sys, omega)
    return np.real(H), np.imag(H)


def nyquist_plot(sys, omega=None, **kwargs):
    """
    绘制 Nyquist 图。

    返回
    ----
    fig : matplotlib Figure
    """
    import matplotlib.pyplot as plt

    real, imag = nyquist(sys, omega)

    fig, ax = plt.subplots(figsize=(8, 8))

    plot_kw = {k: v for k, v in kwargs.items() if k not in ('title',)}

    ax.plot(real, imag, 'b-', label='ω > 0', **plot_kw)
    ax.plot(real, -imag, 'b--', alpha=0.5, label='ω < 0')
    ax.plot(-1, 0, 'rx', markersize=10, markeredgewidth=2,
            label='临界点 (-1, 0)')
    if len(real) > 0:
        ax.plot(real[0], imag[0], 'go', markersize=8, label='ω→0')
        ax.plot(real[-1], imag[-1], 'g^', markersize=8, label='ω→∞')

    ax.set_xlabel('实部')
    ax.set_ylabel('虚部')
    ax.set_title(kwargs.get('title', 'Nyquist 图'))
    ax.grid(True, alpha=0.3)
    ax.legend()
    ax.set_aspect('equal')
    ax.axhline(y=0, color='k', linewidth=0.5)
    ax.axvline(x=0, color='k', linewidth=0.5)

    plt.tight_layout()
    return fig


# ---------------------------------------------------------------------------
# Nichols
# ---------------------------------------------------------------------------

def nichols(sys, omega=None):
    """
    计算 Nichols 图数据。

    返回
    ----
    (phase_deg, magnitude_db)
    """
    if omega is None:
        omega = _auto_omega(sys)
    omega = np.asarray(omega, dtype=float)

    H = freqresp(sys, omega)
    mag_db = 20 * np.log10(np.maximum(np.abs(H), 1e-30))
    phase_deg = np.degrees(np.unwrap(np.angle(H)))
    return phase_deg, mag_db


def nichols_plot(sys, omega=None, **kwargs):
    """
    绘制 Nichols 图。

    返回
    ----
    fig : matplotlib Figure
    """
    import matplotlib.pyplot as plt

    phase_deg, mag_db = nichols(sys, omega)

    fig, ax = plt.subplots(figsize=(10, 8))

    plot_kw = {k: v for k, v in kwargs.items() if k not in ('title',)}

    ax.plot(phase_deg, mag_db, 'b-', **plot_kw)
    ax.axhline(y=0, color='r', linestyle='--', alpha=0.5, label='0 dB')
    ax.axvline(x=-180, color='r', linestyle='--', alpha=0.5, label='-180°')

    ax.set_xlabel('开环相位 (°)')
    ax.set_ylabel('开环增益 (dB)')
    ax.set_title(kwargs.get('title', 'Nichols 图'))
    ax.grid(True, alpha=0.3)
    ax.legend()

    plt.tight_layout()
    return fig


# ---------------------------------------------------------------------------
# 稳定裕度
# ---------------------------------------------------------------------------

def margin(sys):
    """
    计算增益裕度和相位裕度。

    增益裕度: 1/|G(jw)| 在 phase(G)=-180° 处
    相位裕度: angle(G(jw)) + 180° 在 |G(jw)|=1 处

    返回
    ----
    (gm, pm, wcg, wcp)
        gm  — 增益裕度 (线性)
        pm  — 相位裕度 (度)
        wcg — 增益交叉频率 (|G|=1 处, rad/s)
        wcp — 相位交叉频率 (phase=-180° 处, rad/s)
    """
    omega = _auto_omega(sys, 5000)
    H = freqresp(sys, omega)

    mag = np.abs(H)
    phase = np.degrees(np.unwrap(np.angle(H)))

    # --- 相位交叉频率 wcp: phase 穿越 -180° ---
    gm = float('inf')
    wcp = float('nan')
    phase_shifted = phase + 180.0
    for i in range(len(phase_shifted) - 1):
        if phase_shifted[i] * phase_shifted[i + 1] < 0:
            # 线性插值
            frac = -phase_shifted[i] / (phase_shifted[i + 1] - phase_shifted[i])
            w_cross = omega[i] + frac * (omega[i + 1] - omega[i])
            mag_cross = mag[i] + frac * (mag[i + 1] - mag[i])
            if mag_cross > 0:
                gm_candidate = 1.0 / mag_cross
                if gm_candidate < gm:
                    gm = gm_candidate
                    wcp = w_cross

    # --- 增益交叉频率 wcg: |G| 穿越 1 (0 dB) ---
    pm = float('nan')
    wcg = float('nan')
    mag_db = 20 * np.log10(np.maximum(mag, 1e-30))
    for i in range(len(mag_db) - 1):
        if mag_db[i] >= 0 and mag_db[i + 1] < 0:
            frac = -mag_db[i] / (mag_db[i + 1] - mag_db[i])
            w_cross = omega[i] + frac * (omega[i + 1] - omega[i])
            phase_cross = phase[i] + frac * (phase[i + 1] - phase[i])
            pm_candidate = phase_cross + 180.0
            wcg = w_cross
            pm = pm_candidate
            break

    return gm, pm, wcg, wcp


def stability_margins(sys):
    """
    计算稳定裕度（返回 Margins 对象）。
    """
    gm, pm, wcg, wcp = margin(sys)
    return Margins(gm=gm, pm=pm, wcg=wcg, wcp=wcp)
