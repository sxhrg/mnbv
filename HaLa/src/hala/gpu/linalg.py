"""
GPU 加速线性代数

提供 GPU 加速的线性代数运算，包括矩阵分解、求解线性方程组、
特征值计算、奇异值分解等。自动适配 CuPy/NumPy 后端。

主要功能:
    - 矩阵乘法: matmul, batch_matmul
    - 矩阵分解: lu, qr, cholesky, svd, eig
    - 线性方程组: solve, lstsq
    - 矩阵性质: norm, det, inv, rank, trace
    - 批量运算: batch_matmul, batch_inv

使用示例:
    >>> from hala.gpu import linalg
    >>> A = gpu_array([[1, 2], [3, 4]], dtype=np.float32)
    >>> L, U = linalg.lu(A)
    >>> x = linalg.solve(A, b)
"""

from typing import Optional, Tuple, Union
import numpy as np

from .backend import get_backend, get_array_module, GPUBackend
from .array import GPUArray

try:
    import cupy as cp
    CUPY_AVAILABLE = True
except ImportError:
    cp = None
    CUPY_AVAILABLE = False


def _get_xp_and_data(arr):
    """获取数组模块和底层数据"""
    if isinstance(arr, GPUArray):
        return get_array_module(arr.data), arr.data, arr.backend
    xp = get_array_module(arr)
    return xp, arr, get_backend()


def matmul(a, b) -> GPUArray:
    """
    矩阵乘法。

    参数:
        a: 左矩阵 (GPUArray 或 ndarray)
        b: 右矩阵 (GPUArray 或 ndarray)

    返回:
        GPUArray: 矩阵乘积
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    return GPUArray(xp.matmul(a_data, b_data), backend=backend)


def batch_matmul(a, b) -> GPUArray:
    """
    批量矩阵乘法。

    对最后两个维度执行矩阵乘法，支持广播。

    参数:
        a: 形状 (..., M, K) 的数组
        b: 形状 (..., K, N) 的数组

    返回:
        GPUArray: 形状 (..., M, N) 的结果
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    return GPUArray(xp.matmul(a_data, b_data), backend=backend)


def dot(a, b) -> GPUArray:
    """
    向量点积或矩阵乘法。

    参数:
        a, b: 输入数组

    返回:
        GPUArray
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    return GPUArray(xp.dot(a_data, b_data), backend=backend)


def norm(a, ord=None, axis=None, keepdims=False) -> GPUArray:
    """
    计算矩阵或向量范数。

    参数:
        a: 输入数组
        ord: 范数类型 (None=Frobenius/2-norm, 1, 2, inf, -inf, 'fro', 'nuc')
        axis: 计算轴
        keepdims: 是否保持维度

    返回:
        GPUArray: 范数值
    """
    xp, a_data, backend = _get_xp_and_data(a)
    result = xp.linalg.norm(a_data, ord=ord, axis=axis, keepdims=keepdims)
    return GPUArray(result, backend=backend)


def det(a) -> GPUArray:
    """
    计算矩阵行列式。

    参数:
        a: 方阵

    返回:
        GPUArray: 行列式值
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.linalg.det(a_data), backend=backend)


def inv(a) -> GPUArray:
    """
    计算矩阵逆。

    参数:
        a: 可逆方阵

    返回:
        GPUArray: 逆矩阵

    异常:
        LinAlgError: 矩阵不可逆
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.linalg.inv(a_data), backend=backend)


def batch_inv(a) -> GPUArray:
    """
    批量矩阵求逆。

    参数:
        a: 形状 (..., M, M) 的数组

    返回:
        GPUArray: 形状 (..., M, M) 的逆矩阵
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.linalg.inv(a_data), backend=backend)


def trace(a, offset=0) -> GPUArray:
    """
    计算矩阵迹（对角线元素之和）。

    参数:
        a: 输入矩阵
        offset: 对角线偏移量

    返回:
        GPUArray: 迹
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.trace(a_data, offset=offset), backend=backend)


def rank(a) -> int:
    """
    计算矩阵秩。

    参数:
        a: 输入矩阵

    返回:
        int: 矩阵秩
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return int(xp.linalg.matrix_rank(a_data))


def solve(a, b) -> GPUArray:
    """
    求解线性方程组 Ax = b。

    参数:
        a: 系数矩阵 A
        b: 右端向量/矩阵 b

    返回:
        GPUArray: 解 x

    异常:
        LinAlgError: 矩阵奇异
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    return GPUArray(xp.linalg.solve(a_data, b_data), backend=backend)


def lstsq(a, b) -> Tuple[GPUArray, GPUArray, int, GPUArray]:
    """
    最小二乘法求解 Ax = b。

    参数:
        a: 系数矩阵
        b: 右端向量/矩阵

    返回:
        tuple: (解 x, 残差, 秩, 奇异值)
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    if CUPY_AVAILABLE and xp is cp:
        x, residuals, rank_val, sv = xp.linalg.lstsq(a_data, b_data, rcond=None)
    else:
        x, residuals, rank_val, sv = xp.linalg.lstsq(a_data, b_data, rcond=None)
    return (
        GPUArray(x, backend=backend),
        GPUArray(residuals, backend=backend) if len(residuals) > 0 else GPUArray(xp.array([]), backend=backend),
        int(rank_val),
        GPUArray(sv, backend=backend),
    )


def svd(a, full_matrices=True) -> Tuple[GPUArray, GPUArray, GPUArray]:
    """
    奇异值分解 A = U @ diag(S) @ Vh。

    参数:
        a: 输入矩阵
        full_matrices: 是否计算完整的 U 和 Vh

    返回:
        tuple: (U, S, Vh)
    """
    xp, a_data, backend = _get_xp_and_data(a)
    u, s, vh = xp.linalg.svd(a_data, full_matrices=full_matrices)
    return (
        GPUArray(u, backend=backend),
        GPUArray(s, backend=backend),
        GPUArray(vh, backend=backend),
    )


def eig(a) -> Tuple[GPUArray, GPUArray]:
    """
    计算方阵的特征值和特征向量。

    参数:
        a: 方阵

    返回:
        tuple: (特征值, 特征向量矩阵)
    """
    xp, a_data, backend = _get_xp_and_data(a)
    eigenvalues, eigenvectors = xp.linalg.eig(a_data)
    return (
        GPUArray(eigenvalues, backend=backend),
        GPUArray(eigenvectors, backend=backend),
    )


def eigh(a) -> Tuple[GPUArray, GPUArray]:
    """
    计算对称/厄米矩阵的特征值和特征向量。

    参数:
        a: 对称矩阵

    返回:
        tuple: (特征值(升序), 特征向量矩阵)
    """
    xp, a_data, backend = _get_xp_and_data(a)
    eigenvalues, eigenvectors = xp.linalg.eigh(a_data)
    return (
        GPUArray(eigenvalues, backend=backend),
        GPUArray(eigenvectors, backend=backend),
    )


def qr(a) -> Tuple[GPUArray, GPUArray]:
    """
    QR 分解 A = Q @ R。

    参数:
        a: 输入矩阵

    返回:
        tuple: (正交矩阵 Q, 上三角矩阵 R)
    """
    xp, a_data, backend = _get_xp_and_data(a)
    q, r = xp.linalg.qr(a_data)
    return (
        GPUArray(q, backend=backend),
        GPUArray(r, backend=backend),
    )


def cholesky(a) -> GPUArray:
    """
    Cholesky 分解 A = L @ L.T。

    参数:
        a: 正定对称矩阵

    返回:
        GPUArray: 下三角矩阵 L

    异常:
        LinAlgError: 矩阵非正定
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.linalg.cholesky(a_data), backend=backend)


def lu(a) -> Tuple[GPUArray, GPUArray]:
    """
    LU 分解（简化版，返回 L 和 U）。

    使用 QR 分解近似实现，或在 scipy 可用时使用精确 LU。

    参数:
        a: 方阵

    返回:
        tuple: (下三角 L, 上三角 U)
    """
    xp, a_data, backend = _get_xp_and_data(a)
    try:
        if CUPY_AVAILABLE and xp is cp:
            import cupyx.scipy.linalg as cla
            p, l, u = cla.lu(a_data)
            return GPUArray(l, backend=backend), GPUArray(u, backend=backend)
        else:
            import scipy.linalg as sla
            p, l, u = sla.lu(a_data)
            return GPUArray(l, backend=backend), GPUArray(u, backend=backend)
    except ImportError:
        # 回退：使用 QR 分解近似
        q, r = xp.linalg.qr(a_data)
        return GPUArray(q, backend=backend), GPUArray(r, backend=backend)


def pinv(a) -> GPUArray:
    """
    计算 Moore-Penrose 伪逆。

    参数:
        a: 输入矩阵

    返回:
        GPUArray: 伪逆矩阵
    """
    xp, a_data, backend = _get_xp_and_data(a)
    return GPUArray(xp.linalg.pinv(a_data), backend=backend)


def cond(a, p=None) -> float:
    """
    计算矩阵条件数。

    参数:
        a: 输入矩阵
        p: 范数类型

    返回:
        float: 条件数
    """
    xp, a_data, _ = _get_xp_and_data(a)
    return float(xp.linalg.cond(a_data, p=p))


def outer(a, b) -> GPUArray:
    """
    计算外积。

    参数:
        a: 向量 a
        b: 向量 b

    返回:
        GPUArray: 外积矩阵
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    return GPUArray(xp.outer(a_data, b_data), backend=backend)


def cross(a, b, axis=-1) -> GPUArray:
    """
    计算叉积。

    参数:
        a, b: 三维向量
        axis: 计算轴

    返回:
        GPUArray: 叉积
    """
    xp, a_data, backend = _get_xp_and_data(a)
    b_data = b.data if isinstance(b, GPUArray) else b
    return GPUArray(xp.cross(a_data, b_data, axis=axis), backend=backend)
