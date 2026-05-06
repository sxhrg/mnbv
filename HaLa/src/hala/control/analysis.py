"""
HaLa 控制系统分析模块

提供系统极点、零点、稳定性、可控性、可观性分析。
纯 numpy 实现，不依赖 python-control。
"""

import numpy as np
from typing import Union, Dict, Tuple, Optional

from hala.control.core import TransferFunction, StateSpace


# ---------------------------------------------------------------------------
# 内部工具
# ---------------------------------------------------------------------------

def _to_ss(sys) -> StateSpace:
    """将 TransferFunction 转换为 StateSpace（可控标准型）。"""
    if isinstance(sys, StateSpace):
        return sys
    if not isinstance(sys, TransferFunction):
        raise TypeError("sys 必须是 TransferFunction 或 StateSpace")

    num = np.atleast_1d(np.array(sys.num, dtype=float))
    den = np.atleast_1d(np.array(sys.den, dtype=float))

    # 归一化使首项系数为 1
    if den[0] != 0:
        num = num / den[0]
        den = den / den[0]

    n = len(den) - 1  # 系统阶数
    if n == 0:
        # 纯增益
        A = np.zeros((0, 0))
        B = np.zeros((0, 1))
        C = np.zeros((1, 0))
        D = np.array([[num[0] if len(num) > 0 else 0.0]])
        return StateSpace(A, B, C, D, dt=sys.dt)

    # 补齐 num 使其与 den 同长
    num_padded = np.zeros(n + 1)
    num_padded[n + 1 - len(num):] = num

    # 可控标准型
    A = np.zeros((n, n))
    A[:n - 1, 1:] = np.eye(n - 1)
    A[n - 1, :] = -den[n:0:-1]  # -a_n, -a_{n-1}, ..., -a_1 (reversed)

    # 修正：可控标准型的 A 矩阵
    # 伴随矩阵形式
    A = np.zeros((n, n))
    if n > 1:
        A[:n - 1, 1:] = np.eye(n - 1)
    for i in range(n):
        A[n - 1, i] = -den[n - i]

    B = np.zeros((n, 1))
    B[n - 1, 0] = 1.0

    # D = b_0, C = [b_n - a_n*b_0, b_{n-1} - a_{n-1}*b_0, ..., b_1 - a_1*b_0]
    d = num_padded[0]
    C = np.zeros((1, n))
    for i in range(n):
        C[0, i] = num_padded[n - i] - den[n - i] * d

    D = np.array([[d]])

    return StateSpace(A, B, C, D, dt=sys.dt)


def _get_ABCD(sys):
    """从系统中提取 A, B, C, D 矩阵。"""
    ss = _to_ss(sys)
    return np.atleast_2d(ss.A), np.atleast_2d(ss.B), np.atleast_2d(ss.C), np.atleast_2d(ss.D)


# ---------------------------------------------------------------------------
# 极点、零点、增益
# ---------------------------------------------------------------------------

def poles(sys) -> np.ndarray:
    """
    获取系统极点

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象

    返回
    ----
    ndarray
        极点数组

    示例
    ----
    >>> G = TransferFunction([1], [1, 3, 2])
    >>> poles(G)
    array([-2., -1.])
    """
    if isinstance(sys, StateSpace):
        A = np.atleast_2d(np.array(sys.A, dtype=float))
        if A.size == 0:
            return np.array([])
        return np.linalg.eigvals(A)
    elif isinstance(sys, TransferFunction):
        den = np.atleast_1d(np.array(sys.den, dtype=float))
        return np.roots(den)
    else:
        raise TypeError("sys 必须是 TransferFunction 或 StateSpace")


def zeros(sys) -> np.ndarray:
    """
    获取系统零点

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象

    返回
    ----
    ndarray
        零点数组
    """
    if isinstance(sys, TransferFunction):
        num = np.atleast_1d(np.array(sys.num, dtype=float))
        if len(num) <= 1:
            return np.array([])
        return np.roots(num)
    elif isinstance(sys, StateSpace):
        A, B, C, D = _get_ABCD(sys)
        n = A.shape[0]
        if n == 0:
            return np.array([])
        # 使用 Rosenbrock 系统矩阵法求零点
        # 零点是使 [sI-A, -B; C, D] 秩降低的 s 值
        # 对于 SISO 系统，转换为传递函数再求零点
        # G(s) = C(sI-A)^{-1}B + D
        # 零点 = roots(num) where num comes from C*adj(sI-A)*B + D*det(sI-A)
        try:
            p = len(C)  # 输出数
            m = B.shape[1]  # 输入数
            if p == 1 and m == 1:
                # SISO: 使用传递函数方法
                # num(s)/den(s) = C adj(sI-A) B + D det(sI-A) / det(sI-A)
                den_coeffs = np.poly(A)
                # 计算分子：通过多点求值再拟合
                n_eval = n + 2
                s_vals = np.linspace(-100, 100, max(n_eval * 4, 20)) + 1j * np.linspace(-100, 100, max(n_eval * 4, 20))
                # 更稳健的方法：直接计算 C(sI-A)^{-1}B + D 在多个 s 点
                s_test = np.concatenate([
                    np.linspace(0.1, 100, n + 5) * 1j,
                    np.linspace(-100, -0.1, n + 5) * 1j,
                    np.linspace(0.1, 100, n + 5),
                ])
                g_vals = []
                for s in s_test:
                    sI_A = s * np.eye(n) - A
                    try:
                        g = (C @ np.linalg.solve(sI_A, B) + D).item()
                    except np.linalg.LinAlgError:
                        continue
                    g_vals.append((s, g))

                # 分子 = G(s) * den(s)
                # 在多个 s 点求值分子多项式
                s_arr = np.array([sv[0] for sv in g_vals])
                num_vals = np.array([sv[1] for sv in g_vals]) * np.polyval(den_coeffs, s_arr)

                # 用最小二乘拟合分子多项式系数
                deg = n  # 分子阶数最多为 n（如果 D != 0 则为 n）
                if np.abs(D).max() > 1e-14:
                    deg = n
                else:
                    deg = n - 1
                if deg < 0:
                    return np.array([])

                # Vandermonde 矩阵
                V = np.column_stack([s_arr ** (deg - k) for k in range(deg + 1)])
                num_coeffs, _, _, _ = np.linalg.lstsq(V, num_vals, rcond=None)
                num_coeffs = np.real_if_close(num_coeffs)

                z = np.roots(num_coeffs)
                return z
            else:
                # MIMO: 使用广义特征值问题
                # 构造 [A B; C D] 的广义特征值
                top = np.hstack([A, B])
                bot = np.hstack([C, D])
                M = np.vstack([top, bot])

                E_top = np.hstack([np.eye(n), np.zeros((n, m))])
                E_bot = np.zeros((p, n + m))
                E = np.vstack([E_top, E_bot])

                # 广义特征值
                from numpy.linalg import eigvals
                # 使用 numpy 求解广义特征值（M x = λ E x）
                try:
                    # 如果 E 可逆，转化为标准特征值问题
                    E_inv = np.linalg.inv(E)
                    z = eigvals(E_inv @ M)
                    # 过滤掉无穷大特征值
                    z = z[np.isfinite(z)]
                    return z
                except np.linalg.LinAlgError:
                    # E 奇异，回退
                    return np.array([])
        except Exception:
            return np.array([])
    else:
        raise TypeError("sys 必须是 TransferFunction 或 StateSpace")


def dcgain(sys) -> float:
    """
    计算直流增益（s=0 或 z=1 时的增益）

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象

    返回
    ----
    float
        直流增益
    """
    if isinstance(sys, TransferFunction):
        override = getattr(sys, "_dcgain_override", None)
        if override is not None:
            return float(override)
        num = np.atleast_1d(np.array(sys.num, dtype=float))
        den = np.atleast_1d(np.array(sys.den, dtype=float))
        if sys.dt is not None and sys.dt != 0:
            # 离散系统：z=1 时的增益
            num_val = np.polyval(num, 1.0)
            den_val = np.polyval(den, 1.0)
        else:
            # 连续系统：s=0 时的增益
            num_val = num[-1]
            den_val = den[-1]
        if np.abs(den_val) < 1e-15:
            return np.inf * np.sign(num_val) if num_val != 0 else np.nan
        return num_val / den_val
    elif isinstance(sys, StateSpace):
        A, B, C, D = _get_ABCD(sys)
        if A.size == 0:
            return D.item() if D.size == 1 else D
        if sys.dt is not None and sys.dt != 0:
            # 离散系统：G(1) = C(I-A)^{-1}B + D
            try:
                gain = C @ np.linalg.solve(np.eye(A.shape[0]) - A, B) + D
            except np.linalg.LinAlgError:
                return np.inf
        else:
            # 连续系统：G(0) = -C A^{-1} B + D
            try:
                gain = -C @ np.linalg.solve(A, B) + D
            except np.linalg.LinAlgError:
                return np.inf
        return gain.item() if gain.size == 1 else gain
    else:
        raise TypeError("sys 必须是 TransferFunction 或 StateSpace")


# ---------------------------------------------------------------------------
# 稳定性
# ---------------------------------------------------------------------------

def is_stable(sys, tol: float = 0.0) -> bool:
    """
    判断系统是否稳定

    对于连续系统，检查所有极点是否在左半平面。
    对于离散系统，检查所有极点是否在单位圆内。

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象
    tol : float
        容差

    返回
    ----
    bool
        True 表示稳定

    示例
    ----
    >>> G = TransferFunction([1], [1, 2, 1])
    >>> is_stable(G)
    True
    """
    p = poles(sys)
    if len(p) == 0:
        return True

    dt = sys.dt
    if dt is not None and dt != 0:
        # 离散系统：极点模 < 1
        return bool(np.all(np.abs(p) < 1.0 + tol))
    else:
        # 连续系统：极点实部 < 0
        return bool(np.all(np.real(p) < tol))


# ---------------------------------------------------------------------------
# 可控性与可观性
# ---------------------------------------------------------------------------

def controllability_matrix(sys) -> np.ndarray:
    """
    计算可控性矩阵

    Wc = [B, AB, A^2*B, ..., A^(n-1)*B]

    参数
    ----
    sys : StateSpace
        状态空间模型

    返回
    ----
    ndarray
        可控性矩阵
    """
    A, B, _, _ = _get_ABCD(sys)
    n = A.shape[0]
    if n == 0:
        return np.array([[]])
    cols = [B]
    AkB = B.copy()
    for _ in range(1, n):
        AkB = A @ AkB
        cols.append(AkB)
    return np.hstack(cols)


def observability_matrix(sys) -> np.ndarray:
    """
    计算可观性矩阵

    Wo = [C; CA; CA^2; ...; CA^(n-1)]

    参数
    ----
    sys : StateSpace
        状态空间模型

    返回
    ----
    ndarray
        可观性矩阵
    """
    A, _, C, _ = _get_ABCD(sys)
    n = A.shape[0]
    if n == 0:
        return np.array([[]])
    rows = [C]
    CAk = C.copy()
    for _ in range(1, n):
        CAk = CAk @ A
        rows.append(CAk)
    return np.vstack(rows)


def ctrb(A, B) -> np.ndarray:
    """
    计算可控性矩阵（别名）

    参数
    ----
    A : array_like
        状态矩阵 (n x n)
    B : array_like
        输入矩阵 (n x m)

    返回
    ----
    ndarray
        可控性矩阵 [B, AB, A^2B, ..., A^(n-1)B]
    """
    A = np.atleast_2d(np.array(A, dtype=float))
    B = np.atleast_2d(np.array(B, dtype=float))
    n = A.shape[0]
    cols = [B]
    AkB = B.copy()
    for _ in range(1, n):
        AkB = A @ AkB
        cols.append(AkB)
    return np.hstack(cols)


def obsv(A, C) -> np.ndarray:
    """
    计算可观性矩阵（别名）

    参数
    ----
    A : array_like
        状态矩阵 (n x n)
    C : array_like
        输出矩阵 (p x n)

    返回
    ----
    ndarray
        可观性矩阵 [C; CA; CA^2; ...; CA^(n-1)]
    """
    A = np.atleast_2d(np.array(A, dtype=float))
    C = np.atleast_2d(np.array(C, dtype=float))
    n = A.shape[0]
    rows = [C]
    CAk = C.copy()
    for _ in range(1, n):
        CAk = CAk @ A
        rows.append(CAk)
    return np.vstack(rows)


def is_controllable(sys) -> bool:
    """
    判断系统是否完全可控

    参数
    ----
    sys : StateSpace
        状态空间模型

    返回
    ----
    bool
        True 表示完全可控
    """
    Wc = controllability_matrix(sys)
    ss = _to_ss(sys)
    n = np.atleast_2d(ss.A).shape[0]
    if n == 0:
        return True
    return int(np.linalg.matrix_rank(Wc)) == n


def is_observable(sys) -> bool:
    """
    判断系统是否完全可观

    参数
    ----
    sys : StateSpace
        状态空间模型

    返回
    ----
    bool
        True 表示完全可观
    """
    Wo = observability_matrix(sys)
    ss = _to_ss(sys)
    n = np.atleast_2d(ss.A).shape[0]
    if n == 0:
        return True
    return int(np.linalg.matrix_rank(Wo)) == n


# ---------------------------------------------------------------------------
# 零极点图
# ---------------------------------------------------------------------------

def pole_zero_map(sys) -> Dict[str, np.ndarray]:
    """
    返回零极点数据（用于绘图）

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象

    返回
    ----
    dict
        {'poles': ndarray, 'zeros': ndarray}
    """
    return {
        'poles': poles(sys),
        'zeros': zeros(sys),
    }


# ---------------------------------------------------------------------------
# Gramian 与 Lyapunov 方程
# ---------------------------------------------------------------------------

def _solve_lyapunov(A: np.ndarray, Q: np.ndarray) -> np.ndarray:
    """
    求解连续 Lyapunov 方程  A X + X A^T + Q = 0

    使用向量化方法（Bartels-Stewart 思路）：
    将方程转化为  (I ⊗ A + A ⊗ I) vec(X) = -vec(Q)

    参数
    ----
    A : ndarray
        系统矩阵 (n x n)
    Q : ndarray
        对称正定/半正定矩阵 (n x n)

    返回
    ----
    ndarray
        解 X (n x n)
    """
    A = np.array(A, dtype=float)
    Q = np.array(Q, dtype=float)
    n = A.shape[0]

    # (I ⊗ A + A ⊗ I) vec(X) = -vec(Q)
    In = np.eye(n)
    M = np.kron(In, A) + np.kron(A, In)
    x = np.linalg.solve(M, -Q.flatten())
    return x.reshape(n, n)


def gramian(sys, type: str = 'c') -> np.ndarray:
    """
    计算可控性或可观性 Gramian

    可控性 Gramian Wc 满足: A Wc + Wc A^T + B B^T = 0
    可观性 Gramian Wo 满足: A^T Wo + Wo A + C^T C = 0

    参数
    ----
    sys : StateSpace
        状态空间模型（必须是稳定的连续系统）
    type : str
        'c' 为可控性 Gramian，'o' 为可观性 Gramian

    返回
    ----
    ndarray
        Gramian 矩阵

    异常
    ----
    ValueError
        如果系统不稳定或不是连续系统
    """
    if not isinstance(sys, StateSpace):
        sys = _to_ss(sys)

    A, B, C, D = _get_ABCD(sys)

    if sys.dt is not None and sys.dt != 0:
        raise ValueError("Gramian 计算仅支持连续系统")

    if not is_stable(sys):
        raise ValueError("系统不稳定，无法计算 Gramian")

    if type == 'c':
        # A Wc + Wc A^T + B B^T = 0
        Q = B @ B.T
        return _solve_lyapunov(A, Q)
    elif type == 'o':
        # A^T Wo + Wo A + C^T C = 0
        Q = C.T @ C
        return _solve_lyapunov(A.T, Q)
    else:
        raise ValueError("type 必须是 'c'（可控性）或 'o'（可观性）")


# ---------------------------------------------------------------------------
# 频域分析
# ---------------------------------------------------------------------------

def bandwidth(sys, db: float = -3) -> float:
    """
    计算 -3dB（或指定 dB）带宽

    通过频率扫描找到增益首次降到 dc_gain + db 以下的频率。

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象
    db : float
        增益下降量（dB），默认 -3

    返回
    ----
    float
        带宽频率 (rad/s)
    """
    dc = dcgain(sys)
    if np.isinf(dc) or np.isnan(dc) or dc == 0:
        return np.nan

    dc_db = 20 * np.log10(np.abs(dc))
    threshold = dc_db + db

    A, B, C, D = _get_ABCD(sys)
    n = A.shape[0]

    # 确定频率扫描范围
    if n > 0:
        p = poles(sys)
        p_nonzero = p[np.abs(p) > 1e-10]
        if len(p_nonzero) > 0:
            max_freq = np.max(np.abs(p_nonzero)) * 100
            min_freq = np.min(np.abs(p_nonzero)) * 0.01
        else:
            max_freq = 1000.0
            min_freq = 0.001
    else:
        return np.inf  # 纯增益系统，带宽无穷大

    # 对数频率扫描
    freqs = np.logspace(np.log10(max(min_freq, 1e-8)), np.log10(max_freq), 10000)

    for w in freqs:
        s = 1j * w
        if n > 0:
            try:
                G = C @ np.linalg.solve(s * np.eye(n) - A, B) + D
            except np.linalg.LinAlgError:
                continue
        else:
            G = D
        mag_db = 20 * np.log10(np.abs(G.item()))
        if mag_db < threshold:
            return float(w)

    return np.inf


def peak_gain(sys) -> Tuple[float, float]:
    """
    计算峰值增益及其对应频率

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象

    返回
    ----
    tuple
        (peak_gain_value, peak_frequency)
        peak_gain_value 为线性增益值，peak_frequency 为 rad/s
    """
    A, B, C, D = _get_ABCD(sys)
    n = A.shape[0]

    # 确定频率扫描范围
    if n > 0:
        p = poles(sys)
        p_nonzero = p[np.abs(p) > 1e-10]
        if len(p_nonzero) > 0:
            max_freq = np.max(np.abs(p_nonzero)) * 100
            min_freq = np.min(np.abs(p_nonzero)) * 0.01
        else:
            max_freq = 1000.0
            min_freq = 0.001
    else:
        g = np.abs(D.item()) if D.size == 1 else np.linalg.norm(D)
        return (g, 0.0)

    freqs = np.logspace(np.log10(max(min_freq, 1e-8)), np.log10(max_freq), 10000)

    max_gain = 0.0
    max_w = 0.0

    # 也检查 w=0
    dc = np.abs(dcgain(sys))
    if not np.isinf(dc) and not np.isnan(dc):
        max_gain = dc
        max_w = 0.0

    for w in freqs:
        s = 1j * w
        try:
            G = C @ np.linalg.solve(s * np.eye(n) - A, B) + D
        except np.linalg.LinAlgError:
            continue
        mag = np.abs(G.item()) if G.size == 1 else np.linalg.norm(G)
        if mag > max_gain:
            max_gain = mag
            max_w = w

    return (float(max_gain), float(max_w))


# ---------------------------------------------------------------------------
# 阻尼分析
# ---------------------------------------------------------------------------

def damping(sys) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    计算每个极点的阻尼比和自然频率

    参数
    ----
    sys : TransferFunction 或 StateSpace
        系统对象

    返回
    ----
    tuple of ndarray
        (wn, zeta, p)
        wn : 自然频率数组
        zeta : 阻尼比数组
        p : 极点数组
    """
    p = poles(sys)
    if len(p) == 0:
        return np.array([]), np.array([]), np.array([])

    wn = np.abs(p)
    # 阻尼比: zeta = -Re(p) / |p|
    # 对于实极点 p < 0: zeta = 1（过阻尼简化）
    zeta = np.zeros_like(wn)
    for i, pi in enumerate(p):
        if np.abs(pi) < 1e-15:
            zeta[i] = 0.0
        else:
            zeta[i] = -np.real(pi) / np.abs(pi)

    return wn, zeta, p


# ---------------------------------------------------------------------------
# 灵敏度函数
# ---------------------------------------------------------------------------

def sensitivity(sys) -> TransferFunction:
    """
    计算灵敏度函数 S = 1 / (1 + L)

    其中 L 为开环传递函数。

    参数
    ----
    sys : TransferFunction
        开环传递函数 L(s)

    返回
    ----
    TransferFunction
        灵敏度函数 S(s)
    """
    if not isinstance(sys, TransferFunction):
        raise TypeError("sensitivity 需要 TransferFunction 类型输入")

    num = np.atleast_1d(np.array(sys.num, dtype=float))
    den = np.atleast_1d(np.array(sys.den, dtype=float))

    # S = 1/(1+L) = den / (den + num)
    # 需要对齐多项式长度
    max_len = max(len(num), len(den))
    num_pad = np.zeros(max_len)
    den_pad = np.zeros(max_len)
    num_pad[max_len - len(num):] = num
    den_pad[max_len - len(den):] = den

    s_den = den_pad + num_pad  # den + num
    s_num = den_pad.copy()     # den

    return TransferFunction(s_num, s_den, dt=sys.dt)


def complementary_sensitivity(sys) -> TransferFunction:
    """
    计算补灵敏度函数 T = L / (1 + L)

    其中 L 为开环传递函数。

    参数
    ----
    sys : TransferFunction
        开环传递函数 L(s)

    返回
    ----
    TransferFunction
        补灵敏度函数 T(s)
    """
    if not isinstance(sys, TransferFunction):
        raise TypeError("complementary_sensitivity 需要 TransferFunction 类型输入")

    num = np.atleast_1d(np.array(sys.num, dtype=float))
    den = np.atleast_1d(np.array(sys.den, dtype=float))

    # T = L/(1+L) = num / (den + num)
    max_len = max(len(num), len(den))
    num_pad = np.zeros(max_len)
    den_pad = np.zeros(max_len)
    num_pad[max_len - len(num):] = num
    den_pad[max_len - len(den):] = den

    t_den = den_pad + num_pad  # den + num
    t_num = num_pad.copy()     # num

    return TransferFunction(t_num, t_den, dt=sys.dt)
