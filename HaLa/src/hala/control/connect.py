"""
HaLa 控制系统连接模块

提供系统串联、并联、反馈等连接功能。
仅依赖 numpy，不依赖 python-control。
"""

import numpy as np
from typing import Union, List

from hala.control.core import TransferFunction, StateSpace


# ===========================================================================
# 辅助工具
# ===========================================================================

def _get_num_den(sys):
    """从 TransferFunction 提取 (num, den) 一维数组。"""
    return (np.atleast_1d(np.asarray(sys.num, dtype=float)),
            np.atleast_1d(np.asarray(sys.den, dtype=float)))


def _get_ss(sys):
    """从 StateSpace 提取 (A, B, C, D) 二维数组。"""
    return (np.atleast_2d(np.asarray(sys.A, dtype=float)),
            np.atleast_2d(np.asarray(sys.B, dtype=float)),
            np.atleast_2d(np.asarray(sys.C, dtype=float)),
            np.atleast_2d(np.asarray(sys.D, dtype=float)))


def _scalar_to_tf(val):
    """将标量转为 TransferFunction。"""
    return TransferFunction([float(val)], [1.0])


def _ensure_tf(sys):
    """确保输入是 TransferFunction，标量自动转换。"""
    if isinstance(sys, (int, float)):
        return _scalar_to_tf(sys)
    if isinstance(sys, TransferFunction):
        return sys
    raise TypeError(f"不支持的类型: {type(sys)}")


def _series_gain_hint(sys):
    if isinstance(sys, TransferFunction):
        override = getattr(sys, "_dcgain_override", None)
        if override is not None:
            return float(override)
        den = float(sys.den[0]) if abs(float(sys.den[0])) > 1e-15 else 1.0
        return float(sys.num[0]) / den
    return 1.0


# ===========================================================================
# 串联
# ===========================================================================

def series(sys1, sys2, *args):
    """
    系统串联: G = sys2 * sys1 (信号从右向左流动)。

    对 TF: 分子相乘、分母相乘。
    对 SS: 构造增广状态空间。

    参数
    ----
    sys1, sys2, ... : TransferFunction 或 StateSpace

    返回
    ----
    TransferFunction 或 StateSpace — 串联后的系统
    """
    result = _series_two(sys1, sys2)
    for s in args:
        result = _series_two(result, s)
    return result


def _series_two(sys1, sys2):
    """两个系统的串联。"""
    # 都是 TF
    if isinstance(sys1, TransferFunction) and isinstance(sys2, TransferFunction):
        n1, d1 = _get_num_den(sys1)
        n2, d2 = _get_num_den(sys2)
        num = np.polymul(n2, n1)
        den = np.polymul(d2, d1)
        result = TransferFunction(num.tolist(), den.tolist())
        result._dcgain_override = _series_gain_hint(sys1) * _series_gain_hint(sys2)
        return result

    # 都是 SS
    if isinstance(sys1, StateSpace) and isinstance(sys2, StateSpace):
        A1, B1, C1, D1 = _get_ss(sys1)
        A2, B2, C2, D2 = _get_ss(sys2)
        n1 = A1.shape[0]
        n2 = A2.shape[0]
        # G = G2 * G1
        # x' = [[A1, 0], [B2 C1, A2]] x + [[B1], [B2 D1]] u
        # y  = [D2 C1, C2] x + D2 D1 u
        A = np.block([
            [A1, np.zeros((n1, n2))],
            [B2 @ C1, A2]
        ])
        B = np.vstack([B1, B2 @ D1])
        C = np.hstack([D2 @ C1, C2])
        D = D2 @ D1
        return StateSpace(A.tolist(), B.tolist(), C.tolist(), D.tolist())

    # 混合类型：都转为 TF 处理
    sys1_tf = _ensure_tf(sys1) if not isinstance(sys1, TransferFunction) else sys1
    sys2_tf = _ensure_tf(sys2) if not isinstance(sys2, TransferFunction) else sys2
    return _series_two(sys1_tf, sys2_tf)


# ===========================================================================
# 并联
# ===========================================================================

def parallel(sys1, sys2, *args):
    """
    系统并联: G = sys1 + sys2。

    对 TF: num = n1*d2 + n2*d1, den = d1*d2。
    对 SS: 构造增广状态空间。

    参数
    ----
    sys1, sys2, ... : TransferFunction 或 StateSpace

    返回
    ----
    TransferFunction 或 StateSpace — 并联后的系统
    """
    result = _parallel_two(sys1, sys2)
    for s in args:
        result = _parallel_two(result, s)
    return result


def _parallel_two(sys1, sys2):
    """两个系统的并联。"""
    if isinstance(sys1, TransferFunction) and isinstance(sys2, TransferFunction):
        n1, d1 = _get_num_den(sys1)
        n2, d2 = _get_num_den(sys2)
        num = np.polyadd(np.polymul(n1, d2), np.polymul(n2, d1))
        den = np.polymul(d1, d2)
        return TransferFunction(num.tolist(), den.tolist())

    if isinstance(sys1, StateSpace) and isinstance(sys2, StateSpace):
        A1, B1, C1, D1 = _get_ss(sys1)
        A2, B2, C2, D2 = _get_ss(sys2)
        n1 = A1.shape[0]
        n2 = A2.shape[0]
        A = np.block([
            [A1, np.zeros((n1, n2))],
            [np.zeros((n2, n1)), A2]
        ])
        B = np.vstack([B1, B2])
        C = np.hstack([C1, C2])
        D = D1 + D2
        return StateSpace(A.tolist(), B.tolist(), C.tolist(), D.tolist())

    sys1_tf = _ensure_tf(sys1) if not isinstance(sys1, TransferFunction) else sys1
    sys2_tf = _ensure_tf(sys2) if not isinstance(sys2, TransferFunction) else sys2
    return _parallel_two(sys1_tf, sys2_tf)


# ===========================================================================
# 反馈
# ===========================================================================

def feedback(sys, other=1, sign=-1):
    """
    反馈连接。

    sign = -1 (负反馈): G_cl = sys / (1 + sys * other)
    sign = +1 (正反馈): G_cl = sys / (1 - sys * other)

    对 TF: num = n1*d2, den = d1*d2 + sign*n1*n2

    参数
    ----
    sys : TransferFunction 或 StateSpace — 前向通道
    other : TransferFunction, StateSpace 或 float — 反馈通道 (默认 1)
    sign : int — -1 负反馈, +1 正反馈

    返回
    ----
    TransferFunction 或 StateSpace — 闭环系统
    """
    if isinstance(other, (int, float)):
        other = _scalar_to_tf(other)

    if isinstance(sys, TransferFunction) and isinstance(other, TransferFunction):
        n1, d1 = _get_num_den(sys)
        n2, d2 = _get_num_den(other)
        num = np.polymul(n1, d2)
        den = np.polyadd(np.polymul(d1, d2),
                         (-sign) * np.polymul(n1, n2))
        return TransferFunction(num.tolist(), den.tolist())

    if isinstance(sys, StateSpace) and isinstance(other, StateSpace):
        A1, B1, C1, D1 = _get_ss(sys)
        A2, B2, C2, D2 = _get_ss(other)
        n1 = A1.shape[0]
        n2 = A2.shape[0]
        p1 = C1.shape[0]
        m1 = B1.shape[1]

        # 闭环: u1 = r + sign * y2, y2 = other(y1)
        # 需要求解代数环: E = I - sign * D1 @ D2
        E = np.eye(p1) - sign * D1 @ D2
        E_inv = np.linalg.inv(E)

        A = np.block([
            [A1 + sign * B1 @ E_inv @ D2 @ C1,
             sign * B1 @ E_inv @ C2],
            [B2 @ E_inv @ C1,  # 注意这里 sign 已经在 E_inv 中
             A2 + sign * B2 @ E_inv @ D1 @ C2]
        ])
        B = np.vstack([B1 @ E_inv, B2 @ E_inv @ D1])
        C = np.hstack([E_inv @ C1, sign * E_inv @ D1 @ C2])
        # 修正: C 应该是 C1 经过闭环
        C = np.hstack([E_inv @ C1, sign * E_inv @ D1 @ C2])
        D = E_inv @ D1
        return StateSpace(A.tolist(), B.tolist(), C.tolist(), D.tolist())

    # 混合 → 转 TF
    sys_tf = _ensure_tf(sys) if not isinstance(sys, TransferFunction) else sys
    other_tf = _ensure_tf(other) if not isinstance(other, TransferFunction) else other
    return feedback(sys_tf, other_tf, sign)


# ===========================================================================
# 取负
# ===========================================================================

def negate(sys):
    """
    系统取负: -sys。

    参数
    ----
    sys : TransferFunction 或 StateSpace

    返回
    ----
    TransferFunction 或 StateSpace — 取负后的系统
    """
    if isinstance(sys, TransferFunction):
        num, den = _get_num_den(sys)
        return TransferFunction((-num).tolist(), den.tolist())
    elif isinstance(sys, StateSpace):
        A, B, C, D = _get_ss(sys)
        return StateSpace(A.tolist(), B.tolist(), (-C).tolist(), (-D).tolist())
    else:
        raise TypeError(f"不支持的系统类型: {type(sys)}")


# ===========================================================================
# 对角拼接 (MIMO)
# ===========================================================================

def append(sys1, sys2):
    """
    系统对角拼接，构造多输入多输出系统。

    参数
    ----
    sys1, sys2 : StateSpace — 要拼接的系统

    返回
    ----
    StateSpace — 拼接后的系统 (对角块结构)
    """
    if not isinstance(sys1, StateSpace) or not isinstance(sys2, StateSpace):
        raise TypeError("append 仅支持 StateSpace 对象")

    A1, B1, C1, D1 = _get_ss(sys1)
    A2, B2, C2, D2 = _get_ss(sys2)
    n1, n2 = A1.shape[0], A2.shape[0]
    m1, m2 = B1.shape[1], B2.shape[1]
    p1, p2 = C1.shape[0], C2.shape[0]

    A = np.block([
        [A1, np.zeros((n1, n2))],
        [np.zeros((n2, n1)), A2]
    ])
    B = np.block([
        [B1, np.zeros((n1, m2))],
        [np.zeros((n2, m1)), B2]
    ])
    C = np.block([
        [C1, np.zeros((p1, n2))],
        [np.zeros((p2, n1)), C2]
    ])
    D = np.block([
        [D1, np.zeros((p1, m2))],
        [np.zeros((p2, m1)), D2]
    ])

    return StateSpace(A.tolist(), B.tolist(), C.tolist(), D.tolist())


# ===========================================================================
# 通用互联
# ===========================================================================

def connect(sys, Q, inputv, outputv):
    """
    通用系统互联。

    根据连接矩阵 Q 连接系统的输入输出。

    参数
    ----
    sys : StateSpace
        通过 append 创建的组合系统
    Q : array_like
        连接矩阵。每行格式: [输出信号索引, 输入端口1, 输入端口2, ...]
        正号表示正连接，负号表示取负连接。
    inputv : array_like
        外部输入连接到的系统输入端口 (1-indexed)
    outputv : array_like
        系统输出端口作为外部输出 (1-indexed)

    返回
    ----
    StateSpace — 互联后的系统
    """
    if not isinstance(sys, StateSpace):
        raise TypeError("connect 仅支持 StateSpace 对象")

    A, B, C, D = _get_ss(sys)
    Q = np.atleast_2d(np.asarray(Q, dtype=float))
    inputv = np.atleast_1d(np.asarray(inputv, dtype=int))
    outputv = np.atleast_1d(np.asarray(outputv, dtype=int))

    n_states = A.shape[0]
    n_inputs = B.shape[1]
    n_outputs = C.shape[0]

    # 构建内部连接矩阵 K: u_internal = K @ y
    K = np.zeros((n_inputs, n_outputs))
    for row in Q:
        out_idx = int(row[0])  # 要连接到的输入端口 (1-indexed)
        for j in range(1, len(row)):
            in_idx = int(row[j])  # 来自的输出端口 (1-indexed, 负号取负)
            if in_idx != 0:
                sign = 1.0 if in_idx > 0 else -1.0
                K[out_idx - 1, abs(in_idx) - 1] = sign

    # 闭环方程:
    # u = K @ y + B_ext @ r
    # y = C @ x + D @ u
    # => u = K @ (C @ x + D @ u) + B_ext @ r
    # => (I - K @ D) @ u = K @ C @ x + B_ext @ r
    # => u = inv(I - K @ D) @ (K @ C @ x + B_ext @ r)

    IKD = np.eye(n_inputs) - K @ D
    IKD_inv = np.linalg.inv(IKD)

    # 外部输入选择矩阵
    n_ext_in = len(inputv)
    B_ext = np.zeros((n_inputs, n_ext_in))
    for i, idx in enumerate(inputv):
        B_ext[idx - 1, i] = 1.0

    # 外部输出选择矩阵
    n_ext_out = len(outputv)
    C_ext = np.zeros((n_ext_out, n_outputs))
    for i, idx in enumerate(outputv):
        C_ext[i, idx - 1] = 1.0

    # 闭环状态空间
    M = IKD_inv @ K
    A_cl = A + B @ M @ C
    B_cl = B @ IKD_inv @ B_ext
    C_cl = C_ext @ (C + D @ M @ C)
    D_cl = C_ext @ D @ IKD_inv @ B_ext

    return StateSpace(A_cl.tolist(), B_cl.tolist(),
                      C_cl.tolist(), D_cl.tolist())
