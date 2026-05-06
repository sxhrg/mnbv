"""
HaLa 控制系统核心类

提供传递函数、状态空间等系统表示。
纯 numpy 实现，不依赖 python-control。
"""

import numpy as np
from typing import Union, List, Tuple, Optional


class TransferFunction:
    """
    传递函数类

    表示形如 G(s) = num(s) / den(s) 的传递函数。

    参数
    ----
    num : array_like
        分子多项式系数（降幂排列）
    den : array_like
        分母多项式系数（降幂排列）
    dt : float, optional
        采样时间。None 表示连续系统

    示例
    ----
    >>> G = TransferFunction([1], [1, 2, 1])  # 1/(s^2 + 2s + 1)
    >>> G = tf([1, 1], [1, 3, 2])  # (s+1)/(s^2 + 3s + 2)
    """

    def __init__(self, num, den, dt=None):
        self.num = np.atleast_1d(np.asarray(num, dtype=float)).copy()
        self.den = np.atleast_1d(np.asarray(den, dtype=float)).copy()
        self.dt = dt
        # 归一化：去掉分子前导零
        while len(self.num) > 1 and abs(self.num[0]) < 1e-15:
            self.num = self.num[1:]

    @property
    def order(self) -> int:
        """系统阶数"""
        return len(self.den) - 1

    @property
    def poles(self) -> np.ndarray:
        """系统极点"""
        return np.roots(self.den)

    @property
    def zeros(self) -> np.ndarray:
        """系统零点"""
        if len(self.num) <= 1:
            return np.array([])
        return np.roots(self.num)

    @property
    def dcgain(self) -> float:
        """直流增益"""
        if self.dt is not None and self.dt != 0:
            num_val = np.polyval(self.num, 1.0)
            den_val = np.polyval(self.den, 1.0)
        else:
            num_val = self.num[-1]
            den_val = self.den[-1]
        if abs(den_val) < 1e-15:
            return np.inf * np.sign(num_val) if num_val != 0 else np.nan
        return num_val / den_val

    def evalfr(self, s) -> complex:
        """在 s 处求值 G(s)"""
        return np.polyval(self.num, s) / np.polyval(self.den, s)

    def feedback(self, other=None, sign=-1):
        """
        反馈连接: G_cl = G / (1 - sign * G * H)

        Args:
            other: 反馈通道传递函数 H(s)，None 表示单位反馈
            sign: -1 为负反馈（默认），+1 为正反馈
        """
        if other is None:
            # 单位反馈: G / (1 + G)
            # num_cl = num * den_H = num * 1 = num
            # den_cl = den * den_H - sign * num * num_H = den - sign * num
            max_len = max(len(self.num), len(self.den))
            num_pad = np.zeros(max_len)
            den_pad = np.zeros(max_len)
            num_pad[max_len - len(self.num):] = self.num
            den_pad[max_len - len(self.den):] = self.den
            cl_num = num_pad.copy()
            cl_den = den_pad - sign * num_pad
        else:
            # G / (1 - sign * G * H)
            # cl_num = num_G * den_H
            # cl_den = den_G * den_H - sign * num_G * num_H
            cl_num = np.convolve(self.num, other.den)
            cl_den = np.convolve(self.den, other.den) - sign * np.convolve(self.num, other.num)
        return TransferFunction(cl_num, cl_den, self.dt)

    def minreal(self, tol: float = 1e-8):
        """最小实现 - 消除近似的零极点对消"""
        z = self.zeros
        p = self.poles
        gain = self.num[0] / self.den[0] if abs(self.den[0]) > 1e-15 else 1.0

        z_remaining = list(z)
        p_remaining = list(p)

        for zi in list(z):
            for j, pj in enumerate(p_remaining):
                if abs(zi - pj) < tol:
                    z_remaining.remove(zi)
                    p_remaining.pop(j)
                    break

        new_num = gain * np.real(np.poly(z_remaining))
        new_den = np.real(np.poly(p_remaining))
        return TransferFunction(new_num, new_den, self.dt)

    def __repr__(self):
        def _poly_str(coeffs, var='s'):
            if self.dt is not None and self.dt != 0:
                var = 'z'
            terms = []
            n = len(coeffs) - 1
            for i, c in enumerate(coeffs):
                power = n - i
                if abs(c) < 1e-15:
                    continue
                if power == 0:
                    terms.append(f"{c:.4g}")
                elif power == 1:
                    terms.append(f"{c:.4g}{var}" if abs(c - 1) > 1e-10 else var)
                else:
                    terms.append(f"{c:.4g}{var}^{power}" if abs(c - 1) > 1e-10 else f"{var}^{power}")
            return " + ".join(terms) if terms else "0"

        num_str = _poly_str(self.num)
        den_str = _poly_str(self.den)
        sep = "-" * max(len(num_str), len(den_str))
        return f"TransferFunction:\n  {num_str}\n  {sep}\n  {den_str}"

    def __neg__(self):
        return TransferFunction(-self.num, self.den, self.dt)

    def __add__(self, other):
        if isinstance(other, (int, float)):
            other = TransferFunction([other], [1], self.dt)
        if isinstance(other, TransferFunction):
            # G1 + G2 = (n1*d2 + n2*d1) / (d1*d2)
            num = np.polyadd(np.convolve(self.num, other.den),
                             np.convolve(other.num, self.den))
            den = np.convolve(self.den, other.den)
            return TransferFunction(num, den, self.dt)
        return NotImplemented

    def __radd__(self, other):
        return self.__add__(other)

    def __sub__(self, other):
        if isinstance(other, (int, float)):
            other = TransferFunction([other], [1], self.dt)
        if isinstance(other, TransferFunction):
            return self + (-other)
        return NotImplemented

    def __rsub__(self, other):
        return (-self).__add__(other)

    def __mul__(self, other):
        if isinstance(other, (int, float)):
            return TransferFunction(self.num * other, self.den, self.dt)
        if isinstance(other, TransferFunction):
            num = np.convolve(self.num, other.num)
            den = np.convolve(self.den, other.den)
            return TransferFunction(num, den, self.dt)
        return NotImplemented

    def __rmul__(self, other):
        return self.__mul__(other)

    def __truediv__(self, other):
        if isinstance(other, (int, float)):
            return TransferFunction(self.num, self.den * other, self.dt)
        if isinstance(other, TransferFunction):
            num = np.convolve(self.num, other.den)
            den = np.convolve(self.den, other.num)
            return TransferFunction(num, den, self.dt)
        return NotImplemented

    def __pow__(self, n):
        if n == 0:
            return TransferFunction([1], [1], self.dt)
        result = self
        for _ in range(n - 1):
            result = result * self
        return result


class StateSpace:
    """
    状态空间模型类

    表示形如:
        dx/dt = A*x + B*u
        y = C*x + D*u

    参数
    ----
    A : array_like  状态矩阵 (n x n)
    B : array_like  输入矩阵 (n x m)
    C : array_like  输出矩阵 (p x n)
    D : array_like  直通矩阵 (p x m)
    dt : float, optional  采样时间

    示例
    ----
    >>> sys = StateSpace([[0, 1], [-2, -3]], [[0], [1]], [[1, 0]], [[0]])
    """

    def __init__(self, A, B, C, D, dt=None):
        self.A = np.atleast_2d(np.asarray(A, dtype=float))
        self.B = np.atleast_2d(np.asarray(B, dtype=float))
        self.C = np.atleast_2d(np.asarray(C, dtype=float))
        self.D = np.atleast_2d(np.asarray(D, dtype=float))
        self.dt = dt

    @property
    def nstates(self) -> int:
        return self.A.shape[0]

    @property
    def ninputs(self) -> int:
        return self.B.shape[1]

    @property
    def noutputs(self) -> int:
        return self.C.shape[0]

    @property
    def poles(self) -> np.ndarray:
        if self.A.size == 0:
            return np.array([])
        return np.linalg.eigvals(self.A)

    @property
    def zeros(self) -> np.ndarray:
        """使用 Rosenbrock 系统矩阵法求零点"""
        n = self.nstates
        if n == 0:
            return np.array([])
        # 对 SISO 系统转为传递函数求零点
        if self.noutputs == 1 and self.ninputs == 1:
            tf_sys = ss2tf_internal(self)
            return tf_sys.zeros
        return np.array([])

    def evalfr(self, s) -> np.ndarray:
        """在 s 处求值 G(s) = C(sI-A)^{-1}B + D"""
        n = self.nstates
        if n == 0:
            return self.D
        I_n = np.eye(n)
        return self.C @ np.linalg.solve(s * I_n - self.A, self.B) + self.D

    def to_tf(self) -> TransferFunction:
        """转换为传递函数"""
        return ss2tf_internal(self)

    def __repr__(self):
        return (f"StateSpace(\n"
                f"  A = {self.A.tolist()},\n"
                f"  B = {self.B.tolist()},\n"
                f"  C = {self.C.tolist()},\n"
                f"  D = {self.D.tolist()},\n"
                f"  dt = {self.dt})")

    def __neg__(self):
        return StateSpace(self.A, self.B, -self.C, -self.D, self.dt)

    def __add__(self, other):
        if isinstance(other, StateSpace):
            # 并联连接
            n1, n2 = self.nstates, other.nstates
            A = np.block([
                [self.A, np.zeros((n1, n2))],
                [np.zeros((n2, n1)), other.A]
            ])
            B = np.vstack([self.B, other.B])
            C = np.hstack([self.C, other.C])
            D = self.D + other.D
            return StateSpace(A, B, C, D, self.dt)
        return NotImplemented

    def __mul__(self, other):
        if isinstance(other, StateSpace):
            # 串联连接: self * other = G1(s) * G2(s)
            n1, n2 = self.nstates, other.nstates
            A = np.block([
                [self.A, self.B @ other.C],
                [np.zeros((n2, n1)), other.A]
            ])
            B = np.vstack([self.B @ other.D, other.B])
            C = np.hstack([self.C, self.D @ other.C])
            D = self.D @ other.D
            return StateSpace(A, B, C, D, self.dt)
        if isinstance(other, (int, float)):
            return StateSpace(self.A, self.B, self.C * other, self.D * other, self.dt)
        return NotImplemented


# ==================== 便捷构造函数 ====================

def tf(num, den, dt=None) -> TransferFunction:
    """
    创建传递函数

    示例
    ----
    >>> G = tf([1], [1, 2, 1])  # G(s) = 1/(s^2 + 2s + 1)
    """
    return TransferFunction(num, den, dt)


def ss(A, B, C, D, dt=None) -> StateSpace:
    """
    创建状态空间模型

    示例
    ----
    >>> sys = ss([[0, 1], [-2, -3]], [[0], [1]], [[1, 0]], [[0]])
    """
    return StateSpace(A, B, C, D, dt)


def zpk(zeros_list, poles_list, gain, dt=None) -> TransferFunction:
    """
    从零极点增益创建传递函数

    示例
    ----
    >>> G = zpk([-1], [-2, -3], 2)  # G(s) = 2(s+1)/((s+2)(s+3))
    """
    num = gain * np.real(np.poly(zeros_list))
    den = np.real(np.poly(poles_list))
    return TransferFunction(num, den, dt)


# ==================== 转换函数 ====================

def tf2ss(sys: TransferFunction) -> StateSpace:
    """传递函数转状态空间（可控标准型）"""
    num = np.atleast_1d(np.asarray(sys.num, dtype=float))
    den = np.atleast_1d(np.asarray(sys.den, dtype=float))

    if den[0] != 0:
        num = num / den[0]
        den = den / den[0]

    n = len(den) - 1
    if n == 0:
        A = np.zeros((0, 0))
        B = np.zeros((0, 1))
        C = np.zeros((1, 0))
        D = np.array([[num[0] if len(num) > 0 else 0.0]])
        return StateSpace(A, B, C, D, sys.dt)

    num_padded = np.zeros(n + 1)
    num_padded[n + 1 - len(num):] = num

    # 可控标准型（伴随矩阵形式）
    A = np.zeros((n, n))
    if n > 1:
        A[:n - 1, 1:] = np.eye(n - 1)
    for i in range(n):
        A[n - 1, i] = -den[n - i]

    B = np.zeros((n, 1))
    B[n - 1, 0] = 1.0

    d = num_padded[0]
    C = np.zeros((1, n))
    for i in range(n):
        C[0, i] = num_padded[n - i] - den[n - i] * d

    D = np.array([[d]])
    return StateSpace(A, B, C, D, sys.dt)


def ss2tf_internal(sys: StateSpace) -> TransferFunction:
    """状态空间转传递函数（内部使用）"""
    A = np.atleast_2d(np.asarray(sys.A, dtype=float))
    B = np.atleast_2d(np.asarray(sys.B, dtype=float))
    C = np.atleast_2d(np.asarray(sys.C, dtype=float))
    D = np.atleast_2d(np.asarray(sys.D, dtype=float))
    n = A.shape[0]

    if n == 0:
        d_val = D.item() if D.size == 1 else D[0, 0]
        return TransferFunction([d_val], [1], sys.dt)

    # den = characteristic polynomial of A
    den = np.real(np.poly(A))

    # 计算分子：通过多点求值 + 多项式拟合
    d_val = D[0, 0] if D.size >= 1 else 0.0
    deg = n if abs(d_val) > 1e-14 else n - 1
    if deg < 0:
        return TransferFunction([0], den, sys.dt)

    # 选择求值点（避开极点）
    p = np.linalg.eigvals(A)
    max_abs = max(np.max(np.abs(p)) if len(p) > 0 else 1.0, 1.0)
    s_eval = np.linspace(max_abs * 2, max_abs * 20, deg + 5) * 1j
    s_eval = np.concatenate([s_eval, np.linspace(max_abs * 2, max_abs * 20, deg + 5)])

    I_n = np.eye(n)
    g_vals = []
    s_used = []
    for s in s_eval:
        try:
            g = (C @ np.linalg.solve(s * I_n - A, B) + D)[0, 0]
            g_vals.append(g)
            s_used.append(s)
        except np.linalg.LinAlgError:
            continue

    if len(s_used) < deg + 1:
        return TransferFunction([d_val], [1], sys.dt)

    s_arr = np.array(s_used)
    num_vals = np.array(g_vals) * np.polyval(den, s_arr)

    # 最小二乘拟合分子多项式
    V = np.column_stack([s_arr ** (deg - k) for k in range(deg + 1)])
    num_coeffs, _, _, _ = np.linalg.lstsq(V, num_vals, rcond=None)
    num_coeffs = np.real_if_close(num_coeffs).real

    return TransferFunction(num_coeffs, den, sys.dt)


def ss2tf(sys: StateSpace) -> TransferFunction:
    """状态空间转传递函数"""
    return ss2tf_internal(sys)


def tf2zpk(sys: TransferFunction) -> Tuple[np.ndarray, np.ndarray, float]:
    """传递函数转零极点增益"""
    return sys.zeros, sys.poles, sys.num[0] / sys.den[0]


def zpk2tf(zeros_list, poles_list, gain) -> TransferFunction:
    """零极点增益转传递函数"""
    return zpk(zeros_list, poles_list, gain)


def c2d(sys, dt: float, method: str = 'zoh') -> Union[TransferFunction, StateSpace]:
    """
    连续系统转离散系统

    Args:
        sys: 连续系统
        dt: 采样时间
        method: 'zoh' (零阶保持), 'tustin' (双线性变换), 'euler' (前向欧拉)

    Returns:
        离散系统
    """
    if isinstance(sys, TransferFunction):
        ss_c = tf2ss(sys)
        ss_d = c2d(ss_c, dt, method)
        return ss2tf(ss_d)

    A = np.atleast_2d(np.asarray(sys.A, dtype=float))
    B = np.atleast_2d(np.asarray(sys.B, dtype=float))
    C = np.atleast_2d(np.asarray(sys.C, dtype=float))
    D = np.atleast_2d(np.asarray(sys.D, dtype=float))
    n = A.shape[0]

    if n == 0:
        return StateSpace(A, B, C, D, dt)

    if method == 'zoh':
        # 零阶保持: Ad = expm(A*dt), Bd = A^{-1}(Ad - I)B
        from hala.control.timeresp import _matrix_exponential
        Ad = _matrix_exponential(A, dt)
        try:
            A_inv = np.linalg.inv(A)
            Bd = A_inv @ (Ad - np.eye(n)) @ B
        except np.linalg.LinAlgError:
            # A 奇异时用级数近似
            Bd = dt * B
            term = dt * A @ B
            for k in range(2, 20):
                Bd += term / (k + 1)
                term = dt * A @ term / (k + 1)
        return StateSpace(Ad, Bd, C, D, dt)

    elif method == 'tustin':
        # 双线性变换: s = 2/dt * (z-1)/(z+1)
        I_n = np.eye(n)
        alpha = 2.0 / dt
        M1 = alpha * I_n - A
        M2 = alpha * I_n + A
        M1_inv_B = np.linalg.solve(M1, B)
        Ad = np.linalg.solve(M1, M2)
        Bd = M1_inv_B * (2.0 * alpha)
        Cd = C @ np.linalg.solve(M1, I_n) * (2.0 * alpha)
        Dd = D + C @ M1_inv_B
        return StateSpace(Ad, Bd, Cd, Dd, dt)

    elif method == 'euler':
        # 前向欧拉: Ad = I + A*dt, Bd = B*dt
        Ad = np.eye(n) + A * dt
        Bd = B * dt
        return StateSpace(Ad, Bd, C, D, dt)

    else:
        raise ValueError(f"未知离散化方法: {method}，可选 'zoh', 'tustin', 'euler'")


def d2c(sys, method: str = 'tustin') -> StateSpace:
    """
    离散系统转连续系统

    Args:
        sys: 离散系统 (StateSpace)
        method: 'tustin' (双线性变换), 'euler'

    Returns:
        连续系统
    """
    if not isinstance(sys, StateSpace):
        raise TypeError("d2c 仅支持 StateSpace")

    dt = sys.dt
    if dt is None or dt == 0:
        raise ValueError("系统必须是离散系统 (dt > 0)")

    A = np.atleast_2d(np.asarray(sys.A, dtype=float))
    B = np.atleast_2d(np.asarray(sys.B, dtype=float))
    C = np.atleast_2d(np.asarray(sys.C, dtype=float))
    D = np.atleast_2d(np.asarray(sys.D, dtype=float))
    n = A.shape[0]
    I_n = np.eye(n)

    if method == 'tustin':
        alpha = 2.0 / dt
        ApI_inv_B = np.linalg.solve(A + I_n, B)
        Ac = alpha * np.linalg.solve(A + I_n, A - I_n)
        Bc = (2.0 * alpha) * ApI_inv_B
        Cc = C.copy()
        Dc = D - C @ ApI_inv_B
        return StateSpace(Ac, Bc, Cc, Dc, dt=None)

    elif method == 'euler':
        Ac = (A - I_n) / dt
        Bc = B / dt
        return StateSpace(Ac, Bc, C, D, dt=None)

    else:
        raise ValueError(f"未知方法: {method}")
