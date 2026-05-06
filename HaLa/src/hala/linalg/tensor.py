"""
HaLa 张量运算库

完全对标 MATLAB Tensor Toolbox 和 Mathematica TensorContract/TensorProduct。

张量基础：
- 张量创建与操作
- 模式展开 (Mode Unfolding)
- 模式积 (Mode Product)
- 张量积 (Tensor Product)
- 张量收缩 (Tensor Contraction)

张量分解：
- CP 分解 (CANDECOMP/PARAFAC)
- Tucker 分解
- HOSVD (高阶 SVD)
- Tensor Train (TT) 分解
- Hierarchical Tucker (HT)
- 非负张量分解

张量运算：
- 多线性代数
- Khatri-Rao 积
- Kronecker 积
- Hadamard 积
- 外积与内积

应用：
- 张量补全
- 张量回归
- 多维数据分析

参考：
- Kolda & Bader: "Tensor Decompositions and Applications"
- Oseledets: "Tensor-Train Decomposition"
- De Lathauwer et al.: "A Multilinear Singular Value Decomposition"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List
import math

from hala.core.results import (
    CPDecompositionResult,
    TensorCompletionResult,
    TTDecompositionResult,
    TuckerDecompositionResult,
    build_cp_decomposition_result,
    build_tensor_completion_result,
    build_tt_decomposition_result,
    build_tucker_decomposition_result,
)


# ==================== 第一部分：张量基础 ====================

def _result_or_legacy(result, return_result):
    if return_result:
        return result
    return result.to_legacy()


class Tensor:
    """
    多维张量类

    支持任意阶张量的创建和基本操作。
    """

    def __init__(self, data: np.ndarray):
        """
        Args:
            data: 张量数据
        """
        self.data = np.asarray(data, dtype=np.float64)
        self.shape = self.data.shape
        self.ndim = self.data.ndim
        self.size = self.data.size

    @classmethod
    def zeros(cls, shape: Tuple[int, ...]) -> 'Tensor':
        """创建零张量"""
        return cls(np.zeros(shape))

    @classmethod
    def ones(cls, shape: Tuple[int, ...]) -> 'Tensor':
        """创建全一张量"""
        return cls(np.ones(shape))

    @classmethod
    def rand(cls, shape: Tuple[int, ...]) -> 'Tensor':
        """创建随机张量"""
        return cls(np.random.rand(*shape))

    @classmethod
    def randn(cls, shape: Tuple[int, ...]) -> 'Tensor':
        """创建标准正态随机张量"""
        return cls(np.random.randn(*shape))

    def __getitem__(self, key):
        return self.data[key]

    def __setitem__(self, key, value):
        self.data[key] = value

    def __add__(self, other):
        if isinstance(other, Tensor):
            return Tensor(self.data + other.data)
        return Tensor(self.data + other)

    def __sub__(self, other):
        if isinstance(other, Tensor):
            return Tensor(self.data - other.data)
        return Tensor(self.data - other)

    def __mul__(self, other):
        if isinstance(other, Tensor):
            return Tensor(self.data * other.data)
        return Tensor(self.data * other)

    def __truediv__(self, other):
        if isinstance(other, Tensor):
            return Tensor(self.data / other.data)
        return Tensor(self.data / other)

    def __neg__(self):
        return Tensor(-self.data)

    def copy(self) -> 'Tensor':
        """深拷贝"""
        return Tensor(self.data.copy())

    def reshape(self, shape: Tuple[int, ...]) -> 'Tensor':
        """重塑"""
        return Tensor(self.data.reshape(shape))

    def transpose(self, axes: Tuple[int, ...] = None) -> 'Tensor':
        """转置"""
        return Tensor(np.transpose(self.data, axes))

    def norm(self, ord: str = 'fro') -> float:
        """张量范数"""
        if ord == 'fro':
            return np.sqrt(np.sum(self.data ** 2))
        elif ord == 'max':
            return np.max(np.abs(self.data))
        else:
            return np.linalg.norm(self.data.ravel(), ord=ord)

    @property
    def diagnostics(self):
        from hala.core.results import dense_array_diagnostics

        return dense_array_diagnostics(
            self.data,
            name="tensor",
            empty_code="HALA_TENSOR_EMPTY",
            nonfinite_code="HALA_TENSOR_NONFINITE",
        )

    def describe(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.data,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def device_buffer(
        self,
        *,
        name=None,
        device_kind="cpu",
        device_id=0,
        owner="python",
    ):
        from hala.core.foundation import describe_device_buffer

        return describe_device_buffer(
            self.data,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(self, *, device_kind="cpu", device_id=0):
        from hala.core.foundation import create_native_device_buffer_from_array

        return create_native_device_buffer_from_array(
            self.data,
            device_kind=device_kind,
            device_id=device_id,
        )

    def upload_to_native_device_buffer(self, buffer) -> "Tensor":
        """Upload this tensor into an existing native device buffer in-place."""
        buffer.upload_array(self.data)
        return self

    @classmethod
    def from_native_device_buffer(cls, buffer, *, shape=None, dtype=float) -> "Tensor":
        from hala.core.foundation import native_device_buffer_to_array

        return cls(native_device_buffer_to_array(buffer, dtype=dtype, shape=shape))

    def download_from_native_device_buffer(self, buffer) -> "Tensor":
        """Fill this tensor from an existing native device buffer in-place."""
        buffer.download_into(self.data)
        self.shape = self.data.shape
        self.ndim = self.data.ndim
        self.size = self.data.size
        return self

    def batch_layout(self, *, batch_dims=1, name=None):
        from hala.core.foundation import describe_batch_layout

        return describe_batch_layout(self.data, batch_dims=batch_dims, name=name)

    def __repr__(self):
        return f"Tensor(shape={self.shape})"


def unfold(X: Union[np.ndarray, Tensor], mode: int) -> np.ndarray:
    """
    模式展开 (Matricization)

    将张量沿指定模式展开为矩阵。

    X_{(n)} 的行对应模式 n，列对应其他模式。

    Args:
        X: 张量
        mode: 展开模式 (0-indexed)

    Returns:
        展开后的矩阵

    Examples:
        >>> X = np.arange(24).reshape(3, 4, 2)
        >>> unfold(X, 0).shape
        (3, 8)
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X)
    n = X.ndim

    # 将 mode 维度移到第一个位置
    axes = [mode] + [i for i in range(n) if i != mode]
    Y = np.transpose(X, axes)

    # 展开为矩阵
    return Y.reshape(X.shape[mode], -1)


def fold(A: np.ndarray, mode: int, shape: Tuple[int, ...]) -> np.ndarray:
    """
    模式折叠 (逆矩阵化)

    将展开的矩阵折叠回张量。

    Args:
        A: 展开的矩阵
        mode: 展开时的模式
        shape: 目标张量形状

    Returns:
        折叠后的张量
    """
    n = len(shape)

    # 构造折叠后的形状
    folded_shape = [shape[mode]] + [shape[i] for i in range(n) if i != mode]

    # 重塑
    Y = A.reshape(folded_shape)

    # 逆置换
    axes = list(range(1, mode + 1)) + [0] + list(range(mode + 1, n))

    return np.transpose(Y, axes)


def mode_product(X: Union[np.ndarray, Tensor], A: np.ndarray,
                 mode: int) -> np.ndarray:
    """
    模式积 (n-mode product)

    Y = X ×_n A

    张量 X 与矩阵 A 沿模式 n 的乘积。

    Args:
        X: 张量
        A: 矩阵 (J × I_n)
        mode: 模式

    Returns:
        结果张量

    Examples:
        >>> X = np.random.randn(3, 4, 5)
        >>> A = np.random.randn(2, 4)
        >>> Y = mode_product(X, A, 1)
        >>> Y.shape
        (3, 2, 5)
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X)
    A = np.asarray(A)

    # 展开
    X_unfold = unfold(X, mode)

    # 矩阵乘法
    Y_unfold = A @ X_unfold

    # 新形状
    new_shape = list(X.shape)
    new_shape[mode] = A.shape[0]

    # 折叠
    return fold(Y_unfold, mode, tuple(new_shape))


def multi_mode_product(X: Union[np.ndarray, Tensor],
                       matrices: List[np.ndarray],
                       modes: List[int] = None) -> np.ndarray:
    """
    多模式积

    Y = X ×_1 A_1 ×_2 A_2 ... ×_n A_n

    Args:
        X: 张量
        matrices: 矩阵列表
        modes: 模式列表（默认 0, 1, 2, ...）

    Returns:
        结果张量
    """
    if isinstance(X, Tensor):
        X = X.data

    if modes is None:
        modes = list(range(len(matrices)))

    result = X.copy()

    for A, mode in zip(matrices, modes):
        result = mode_product(result, A, mode)

    return result


def outer_product(*tensors) -> np.ndarray:
    """
    张量外积

    X = a ∘ b ∘ c ∘ ...

    Args:
        tensors: 向量/张量序列

    Returns:
        外积结果

    Examples:
        >>> a = np.array([1, 2, 3])
        >>> b = np.array([4, 5])
        >>> outer_product(a, b)
        array([[ 4,  5],
               [ 8, 10],
               [12, 15]])
    """
    result = np.asarray(tensors[0])

    for t in tensors[1:]:
        t = np.asarray(t)
        result = np.outer(result.ravel(), t.ravel()).reshape(
            result.shape + t.shape)

    return result


def inner_product(X: Union[np.ndarray, Tensor],
                  Y: Union[np.ndarray, Tensor]) -> float:
    """
    张量内积

    <X, Y> = Σ X_{i_1...i_n} Y_{i_1...i_n}

    Args:
        X, Y: 同形状张量

    Returns:
        内积
    """
    if isinstance(X, Tensor):
        X = X.data
    if isinstance(Y, Tensor):
        Y = Y.data

    return np.sum(X * Y)


def contract(X: Union[np.ndarray, Tensor],
             Y: Union[np.ndarray, Tensor],
             axes_X: Union[int, List[int]],
             axes_Y: Union[int, List[int]]) -> np.ndarray:
    """
    张量收缩

    Args:
        X, Y: 张量
        axes_X: X 的收缩轴
        axes_Y: Y 的收缩轴

    Returns:
        收缩结果

    Examples:
        >>> A = np.random.randn(3, 4, 5)
        >>> B = np.random.randn(4, 5, 6)
        >>> C = contract(A, B, [1, 2], [0, 1])
        >>> C.shape
        (3, 6)
    """
    if isinstance(X, Tensor):
        X = X.data
    if isinstance(Y, Tensor):
        Y = Y.data

    return np.tensordot(X, Y, axes=(axes_X, axes_Y))


# ==================== 第二部分：特殊张量积 ====================

def khatri_rao(A: np.ndarray, B: np.ndarray) -> np.ndarray:
    """
    Khatri-Rao 积 (列式 Kronecker 积)

    对于 A (I×K) 和 B (J×K)：
    C = A ⊙ B 是 (IJ×K) 矩阵
    C[:, k] = A[:, k] ⊗ B[:, k]

    Args:
        A: 矩阵 (I×K)
        B: 矩阵 (J×K)

    Returns:
        Khatri-Rao 积 (IJ×K)

    Examples:
        >>> A = np.array([[1, 2], [3, 4]])
        >>> B = np.array([[5, 6], [7, 8]])
        >>> khatri_rao(A, B)
    """
    I, K = A.shape
    J, _ = B.shape

    result = np.zeros((I * J, K))

    for k in range(K):
        result[:, k] = np.outer(A[:, k], B[:, k]).ravel()

    return result


def khatri_rao_n(*matrices) -> np.ndarray:
    """
    多矩阵 Khatri-Rao 积

    C = A_1 ⊙ A_2 ⊙ ... ⊙ A_n
    """
    result = matrices[0]

    for A in matrices[1:]:
        result = khatri_rao(result, A)

    return result


def kronecker(A: np.ndarray, B: np.ndarray) -> np.ndarray:
    """
    Kronecker 积

    对于 A (m×n) 和 B (p×q)：
    C = A ⊗ B 是 (mp×nq) 矩阵

    Args:
        A, B: 矩阵

    Returns:
        Kronecker 积
    """
    return np.kron(A, B)


def hadamard(A: np.ndarray, B: np.ndarray) -> np.ndarray:
    """
    Hadamard 积 (逐元素乘积)

    C = A ∗ B
    C[i,j] = A[i,j] * B[i,j]
    """
    return A * B


def vec(A: np.ndarray) -> np.ndarray:
    """向量化 (列优先)"""
    return A.T.ravel()


def unvec(v: np.ndarray, shape: Tuple[int, int]) -> np.ndarray:
    """逆向量化"""
    return v.reshape(shape[::-1]).T


# ==================== 第三部分：CP 分解 ====================

class CPTensor:
    """
    CP 张量 (CANDECOMP/PARAFAC)

    X ≈ Σ_r λ_r a_r ∘ b_r ∘ c_r ∘ ...

    或写作 [[λ; A, B, C, ...]]
    """

    def __init__(self, weights: np.ndarray, factors: List[np.ndarray]):
        """
        Args:
            weights: λ 权重向量 (R,)
            factors: 因子矩阵列表 [A, B, C, ...]
        """
        self.weights = np.asarray(weights, dtype=np.float64)
        self.factors = [np.asarray(f, dtype=np.float64) for f in factors]
        self.rank = len(weights)
        self.ndim = len(factors)
        self.shape = tuple(f.shape[0] for f in factors)

    def full(self) -> np.ndarray:
        """重构完整张量"""
        result = np.zeros(self.shape)

        for r in range(self.rank):
            term = self.weights[r]
            for f in self.factors:
                term = np.outer(term, f[:, r]).ravel()
            result += term.reshape(self.shape)

        return result

    def norm(self) -> float:
        """CP 张量范数"""
        # ||X||² = Σ_{r,s} λ_r λ_s Π_n <a_r^n, a_s^n>
        gram_products = np.ones((self.rank, self.rank))

        for A in self.factors:
            gram_products *= (A.T @ A)

        return np.sqrt(np.abs(np.sum(np.outer(self.weights, self.weights) * gram_products)))

    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                self.weights,
                name="cp_weights",
                empty_code="HALA_CP_WEIGHTS_EMPTY",
                nonfinite_code="HALA_CP_WEIGHTS_NONFINITE",
            )
        ]
        diagnostics.extend(
            dense_array_diagnostics(
                factor,
                name=f"cp_factor_{index}",
                empty_code="HALA_CP_FACTOR_EMPTY",
                nonfinite_code="HALA_CP_FACTOR_NONFINITE",
            )
            for index, factor in enumerate(self.factors)
        )

        if any(factor.ndim != 2 for factor in self.factors):
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_CP_FACTOR_RANK_INVALID",
                        severity=DiagnosticSeverity.WARNING,
                        message="cp factors must be two-dimensional matrices",
                        context={},
                    ),
                )
            )
        elif any(factor.shape[1] != self.rank for factor in self.factors):
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_CP_FACTOR_WIDTH_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="cp factor matrices do not match the declared rank",
                        context={"rank": int(self.rank)},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_weights(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.weights,
            name=name or "cp_weights",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_factor(self, index: int, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.factors[index],
            name=name or f"cp_factor_{index}",
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_weights_buffer(self, *, device_kind="cpu", device_id=0):
        from hala.core.foundation import create_native_device_buffer_from_array

        return create_native_device_buffer_from_array(
            self.weights,
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_factor_buffer(self, index: int, *, device_kind="cpu", device_id=0):
        from hala.core.foundation import create_native_device_buffer_from_array

        return create_native_device_buffer_from_array(
            self.factors[index],
            device_kind=device_kind,
            device_id=device_id,
        )

    def __repr__(self):
        return f"CPTensor(shape={self.shape}, rank={self.rank})"


def cp_als(X: Union[np.ndarray, Tensor], rank: int,
           max_iter: int = 100, tol: float = 1e-6,
           init: str = 'random',
           return_result: bool = False) -> Union[Tuple[CPTensor, dict], CPDecompositionResult]:
    """
    CP 分解 (ALS 算法)

    X ≈ [[λ; A, B, C, ...]]

    使用交替最小二乘 (ALS) 算法。

    Args:
        X: 输入张量
        rank: 目标秩 R
        max_iter: 最大迭代次数
        tol: 收敛容差
        init: 初始化方法 ('random', 'svd')

    Returns:
        (CPTensor, info)

    Examples:
        >>> X = np.random.randn(10, 12, 8)
        >>> cp, info = cp_als(X, rank=5)
        >>> np.linalg.norm(X - cp.full()) / np.linalg.norm(X)
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X, dtype=np.float64)
    N = X.ndim
    shape = X.shape

    # 初始化因子矩阵
    if init == 'random':
        factors = [np.random.randn(shape[n], rank) for n in range(N)]
    elif init == 'svd':
        factors = []
        for n in range(N):
            Xn = unfold(X, n)
            U, _, _ = np.linalg.svd(Xn, full_matrices=False)
            factors.append(U[:, :rank])
    else:
        raise ValueError(f"未知初始化方法: {init}")

    # 归一化
    for n in range(N):
        norms = np.linalg.norm(factors[n], axis=0)
        norms[norms == 0] = 1
        factors[n] = factors[n] / norms

    weights = np.ones(rank)
    X_norm = np.linalg.norm(X)

    fit_old = 0

    for iteration in range(max_iter):
        # 更新每个因子矩阵
        for n in range(N):
            # V = Π_{m≠n} (A_m^T A_m) (Hadamard 积)
            V = np.ones((rank, rank))
            for m in range(N):
                if m != n:
                    V *= (factors[m].T @ factors[m])

            # Khatri-Rao 积
            kr = np.ones((1, rank))
            for m in range(N - 1, -1, -1):
                if m != n:
                    kr = khatri_rao(factors[m], kr)

            # 展开 X
            Xn = unfold(X, n)

            # 更新
            try:
                factors[n] = Xn @ kr @ np.linalg.pinv(V)
            except:
                factors[n] = Xn @ kr @ np.linalg.inv(V + 1e-10 * np.eye(rank))

            # 归一化
            norms = np.linalg.norm(factors[n], axis=0)
            norms[norms == 0] = 1
            weights = weights * norms
            factors[n] = factors[n] / norms

        # 计算拟合度
        cp = CPTensor(weights, factors)
        resid = np.linalg.norm(X - cp.full())
        fit = 1 - resid / X_norm

        # 检查收敛
        if abs(fit - fit_old) < tol:
            result = build_cp_decomposition_result(
                method="cp_als",
                decomposition=cp,
                iterations=iteration + 1,
                converged=True,
                fit=fit,
                residual=resid,
                legacy_include_residual=True,
            )
            return _result_or_legacy(result, return_result)

        fit_old = fit

    result = build_cp_decomposition_result(
        method="cp_als",
        decomposition=cp,
        iterations=max_iter,
        converged=False,
        fit=fit,
        residual=resid,
        legacy_include_residual=True,
    )
    return _result_or_legacy(result, return_result)


def cp_nmu(X: Union[np.ndarray, Tensor], rank: int,
           max_iter: int = 100, tol: float = 1e-6,
           return_result: bool = False) -> Union[Tuple[CPTensor, dict], CPDecompositionResult]:
    """
    非负 CP 分解 (乘法更新)

    所有因子矩阵元素非负。

    Args:
        X: 非负输入张量
        rank: 目标秩
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (CPTensor, info)
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X, dtype=np.float64)
    X = np.maximum(X, 0)  # 确保非负

    N = X.ndim
    shape = X.shape

    # 非负随机初始化
    factors = [np.abs(np.random.randn(shape[n], rank)) for n in range(N)]
    weights = np.ones(rank)

    X_norm = np.linalg.norm(X)
    eps = 1e-10

    fit_old = 0

    for iteration in range(max_iter):
        for n in range(N):
            # Khatri-Rao 积
            kr = np.ones((1, rank))
            for m in range(N - 1, -1, -1):
                if m != n:
                    kr = khatri_rao(factors[m], kr)

            # V = Π_{m≠n} (A_m^T A_m)
            V = np.ones((rank, rank))
            for m in range(N):
                if m != n:
                    V *= (factors[m].T @ factors[m])

            # 展开
            Xn = unfold(X, n)

            # 乘法更新
            numerator = Xn @ kr
            denominator = factors[n] @ V + eps

            factors[n] = factors[n] * numerator / denominator

        # 归一化
        for n in range(N):
            norms = np.linalg.norm(factors[n], axis=0)
            norms[norms == 0] = 1
            weights = weights * norms
            factors[n] = factors[n] / norms

        # 计算拟合度
        cp = CPTensor(weights, factors)
        resid = np.linalg.norm(X - cp.full())
        fit = 1 - resid / X_norm

        if abs(fit - fit_old) < tol:
            result = build_cp_decomposition_result(
                method="cp_nmu",
                decomposition=cp,
                iterations=iteration + 1,
                converged=True,
                fit=fit,
                residual=resid,
            )
            return _result_or_legacy(result, return_result)

        fit_old = fit

    result = build_cp_decomposition_result(
        method="cp_nmu",
        decomposition=cp,
        iterations=max_iter,
        converged=False,
        fit=fit,
        residual=resid,
    )
    return _result_or_legacy(result, return_result)


# ==================== 第四部分：Tucker 分解 ====================

class TuckerTensor:
    """
    Tucker 张量

    X ≈ G ×_1 A_1 ×_2 A_2 ×_3 A_3 ...

    或写作 [[G; A_1, A_2, A_3, ...]]
    """

    def __init__(self, core: np.ndarray, factors: List[np.ndarray]):
        """
        Args:
            core: 核心张量 G (R_1 × R_2 × ... × R_N)
            factors: 因子矩阵列表 [A_1, A_2, ...]
        """
        self.core = np.asarray(core, dtype=np.float64)
        self.factors = [np.asarray(f, dtype=np.float64) for f in factors]
        self.ndim = len(factors)
        self.shape = tuple(f.shape[0] for f in factors)
        self.core_shape = self.core.shape

    def full(self) -> np.ndarray:
        """重构完整张量"""
        return multi_mode_product(self.core, self.factors)

    def norm(self) -> float:
        """Tucker 张量范数"""
        return np.linalg.norm(self.full())

    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                self.core,
                name="tucker_core",
                empty_code="HALA_TUCKER_CORE_EMPTY",
                nonfinite_code="HALA_TUCKER_CORE_NONFINITE",
            )
        ]
        diagnostics.extend(
            dense_array_diagnostics(
                factor,
                name=f"tucker_factor_{index}",
                empty_code="HALA_TUCKER_FACTOR_EMPTY",
                nonfinite_code="HALA_TUCKER_FACTOR_NONFINITE",
            )
            for index, factor in enumerate(self.factors)
        )

        if self.core.ndim != self.ndim:
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_TUCKER_CORE_ORDER_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="tucker core order does not match the number of factor matrices",
                        context={"core_ndim": int(self.core.ndim), "ndim": int(self.ndim)},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_core(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.core,
            name=name or "tucker_core",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_factor(self, index: int, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.factors[index],
            name=name or f"tucker_factor_{index}",
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_core_buffer(self, *, device_kind="cpu", device_id=0):
        from hala.core.foundation import create_native_device_buffer_from_array

        return create_native_device_buffer_from_array(
            self.core,
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_factor_buffer(self, index: int, *, device_kind="cpu", device_id=0):
        from hala.core.foundation import create_native_device_buffer_from_array

        return create_native_device_buffer_from_array(
            self.factors[index],
            device_kind=device_kind,
            device_id=device_id,
        )

    def __repr__(self):
        return f"TuckerTensor(shape={self.shape}, core_shape={self.core_shape})"


def hosvd(X: Union[np.ndarray, Tensor],
          ranks: Tuple[int, ...] = None,
          return_result: bool = False) -> Union[TuckerTensor, TuckerDecompositionResult]:
    """
    高阶 SVD (HOSVD)

    截断多线性 SVD。

    Args:
        X: 输入张量
        ranks: 每个模式的秩 (默认保留全部)

    Returns:
        TuckerTensor or TuckerDecompositionResult

    Examples:
        >>> X = np.random.randn(10, 12, 8)
        >>> tucker = hosvd(X, ranks=(5, 6, 4))
        >>> tucker.core_shape
        (5, 6, 4)
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X, dtype=np.float64)
    N = X.ndim
    shape = X.shape

    if ranks is None:
        ranks = shape

    factors = []

    # 对每个模式进行 SVD
    for n in range(N):
        Xn = unfold(X, n)
        U, _, _ = np.linalg.svd(Xn, full_matrices=False)
        factors.append(U[:, :ranks[n]])

    # 计算核心张量
    core = X.copy()
    for n in range(N):
        core = mode_product(core, factors[n].T, n)

    tucker = TuckerTensor(core, factors)
    X_norm = np.linalg.norm(X)
    residual = np.linalg.norm(X - tucker.full())
    fit = 1.0 if X_norm == 0 else 1 - residual / X_norm
    result = build_tucker_decomposition_result(
        method="hosvd",
        decomposition=tucker,
        iterations=1,
        converged=True,
        fit=fit,
        residual=residual,
        legacy_result_only=True,
    )
    return _result_or_legacy(result, return_result)


def hooi(X: Union[np.ndarray, Tensor], ranks: Tuple[int, ...],
         max_iter: int = 50, tol: float = 1e-6,
         return_result: bool = False) -> Union[Tuple[TuckerTensor, dict], TuckerDecompositionResult]:
    """
    高阶正交迭代 (HOOI)

    Tucker 分解的 ALS 算法，比 HOSVD 更优。

    Args:
        X: 输入张量
        ranks: 目标秩
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (TuckerTensor, info)
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X, dtype=np.float64)
    N = X.ndim

    # HOSVD 初始化
    tucker = hosvd(X, ranks)
    factors = tucker.factors

    X_norm = np.linalg.norm(X)
    fit_old = 0

    for iteration in range(max_iter):
        for n in range(N):
            # Y = X ×_{m≠n} U_m^T
            Y = X.copy()
            for m in range(N):
                if m != n:
                    Y = mode_product(Y, factors[m].T, m)

            # SVD
            Yn = unfold(Y, n)
            U, _, _ = np.linalg.svd(Yn, full_matrices=False)
            factors[n] = U[:, :ranks[n]]

        # 更新核心
        core = X.copy()
        for n in range(N):
            core = mode_product(core, factors[n].T, n)

        # 计算拟合度
        tucker = TuckerTensor(core, factors)
        resid = np.linalg.norm(X - tucker.full())
        fit = 1 - resid / X_norm

        if abs(fit - fit_old) < tol:
            result = build_tucker_decomposition_result(
                method="hooi",
                decomposition=tucker,
                iterations=iteration + 1,
                converged=True,
                fit=fit,
                residual=resid,
            )
            return _result_or_legacy(result, return_result)

        fit_old = fit

    result = build_tucker_decomposition_result(
        method="hooi",
        decomposition=tucker,
        iterations=max_iter,
        converged=False,
        fit=fit,
        residual=resid,
    )
    return _result_or_legacy(result, return_result)


def tucker_nmu(X: Union[np.ndarray, Tensor], ranks: Tuple[int, ...],
               max_iter: int = 100, tol: float = 1e-6,
               return_result: bool = False) -> Union[Tuple[TuckerTensor, dict], TuckerDecompositionResult]:
    """
    非负 Tucker 分解

    Args:
        X: 非负输入张量
        ranks: 目标秩
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (TuckerTensor, info)
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X, dtype=np.float64)
    X = np.maximum(X, 0)

    N = X.ndim
    shape = X.shape
    eps = 1e-10

    # 非负随机初始化
    factors = [np.abs(np.random.randn(shape[n], ranks[n])) for n in range(N)]
    core = np.abs(np.random.randn(*ranks))

    X_norm = np.linalg.norm(X)
    fit_old = 0

    for iteration in range(max_iter):
        # 更新因子矩阵
        for n in range(N):
            # 计算中间张量
            Y = core.copy()
            for m in range(N):
                if m != n:
                    Y = mode_product(Y, factors[m], m)

            Yn = unfold(Y, n)
            Xn = unfold(X, n)

            # 乘法更新
            numerator = Xn @ Yn.T
            denominator = factors[n] @ Yn @ Yn.T + eps

            factors[n] = factors[n] * numerator / denominator

        # 更新核心张量
        Y = X.copy()
        for n in range(N):
            Y = mode_product(Y, factors[n].T, n)

        Z = core.copy()
        for n in range(N):
            Z = mode_product(Z, factors[n].T @ factors[n], n)

        core = core * Y / (Z + eps)

        # 计算拟合度
        tucker = TuckerTensor(core, factors)
        resid = np.linalg.norm(X - tucker.full())
        fit = 1 - resid / X_norm

        if abs(fit - fit_old) < tol:
            result = build_tucker_decomposition_result(
                method="tucker_nmu",
                decomposition=tucker,
                iterations=iteration + 1,
                converged=True,
                fit=fit,
                residual=resid,
            )
            return _result_or_legacy(result, return_result)

        fit_old = fit

    result = build_tucker_decomposition_result(
        method="tucker_nmu",
        decomposition=tucker,
        iterations=max_iter,
        converged=False,
        fit=fit,
        residual=resid,
    )
    return _result_or_legacy(result, return_result)


# ==================== 第五部分：Tensor Train 分解 ====================

class TTTensor:
    """
    Tensor Train (TT) 张量

    X[i_1, ..., i_N] ≈ G_1[i_1] G_2[i_2] ... G_N[i_N]

    其中 G_n 是 3 阶张量 (R_{n-1} × I_n × R_n)
    """

    def __init__(self, cores: List[np.ndarray]):
        """
        Args:
            cores: TT 核列表 [G_1, G_2, ..., G_N]
                   G_n 形状为 (R_{n-1}, I_n, R_n)
        """
        self.cores = [np.asarray(c, dtype=np.float64) for c in cores]
        self.ndim = len(cores)
        self.shape = tuple(c.shape[1] for c in cores)
        self.ranks = [1] + [c.shape[2] for c in cores]

    def full(self) -> np.ndarray:
        """重构完整张量"""
        result = self.cores[0]

        for n in range(1, self.ndim):
            # result: (R_0, I_0, ..., I_{n-1}, R_{n-1})
            # cores[n]: (R_{n-1}, I_n, R_n)
            result = np.tensordot(result, self.cores[n], axes=([-1], [0]))

        # 移除两端的 1 维度
        return result.squeeze()

    def norm(self) -> float:
        """TT 范数"""
        # 使用正交化计算
        return np.linalg.norm(self.full())

    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                core,
                name=f"tt_core_{index}",
                empty_code="HALA_TT_CORE_EMPTY",
                nonfinite_code="HALA_TT_CORE_NONFINITE",
            )
            for index, core in enumerate(self.cores)
        ]

        if any(core.ndim != 3 for core in self.cores):
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_TT_CORE_ORDER_INVALID",
                        severity=DiagnosticSeverity.WARNING,
                        message="tt cores must be third-order tensors",
                        context={},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_core(self, index: int, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.cores[index],
            name=name or f"tt_core_{index}",
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_core_buffer(self, index: int, *, device_kind="cpu", device_id=0):
        from hala.core.foundation import create_native_device_buffer_from_array

        return create_native_device_buffer_from_array(
            self.cores[index],
            device_kind=device_kind,
            device_id=device_id,
        )

    def __repr__(self):
        return f"TTTensor(shape={self.shape}, ranks={self.ranks})"


def _build_tt_result(
    method: str,
    reference_tensor: np.ndarray,
    decomposition: TTTensor,
    *,
    tol: float,
    max_rank: Optional[int],
) -> TTDecompositionResult:
    approximation = decomposition.full()
    reference_norm = float(np.linalg.norm(reference_tensor))
    residual = float(np.linalg.norm(reference_tensor - approximation))
    if reference_norm == 0.0:
        relative_error = 0.0 if residual == 0.0 else float("inf")
    else:
        relative_error = residual / reference_norm

    return build_tt_decomposition_result(
        method=method,
        decomposition=decomposition,
        residual=residual,
        relative_error=relative_error,
        tolerance=tol,
        max_rank=max_rank,
    )


def _tt_exact_operation_tolerance(reference_tensor: np.ndarray) -> float:
    size = max(int(np.asarray(reference_tensor).size), 1)
    return float(np.finfo(np.float64).eps * max(16 * size, 1))


def _build_exact_tt_result(
    method: str,
    reference_tensor: np.ndarray,
    decomposition: TTTensor,
) -> TTDecompositionResult:
    reference_tensor = np.asarray(reference_tensor, dtype=np.float64)
    return _build_tt_result(
        method,
        reference_tensor,
        decomposition,
        tol=_tt_exact_operation_tolerance(reference_tensor),
        max_rank=None,
    )


def tt_svd(X: Union[np.ndarray, Tensor],
           tol: float = 1e-10,
           max_rank: int = None,
           return_result: bool = False) -> Union[TTTensor, TTDecompositionResult]:
    """
    TT-SVD 分解

    通过序列 SVD 将张量转换为 TT 格式。

    Args:
        X: 输入张量
        tol: 相对精度
        max_rank: 最大秩

    Returns:
        TTTensor

    Examples:
        >>> X = np.random.randn(4, 5, 6, 7)
        >>> tt = tt_svd(X)
        >>> np.linalg.norm(X - tt.full()) / np.linalg.norm(X) < 1e-10
        True
    """
    if isinstance(X, Tensor):
        X = X.data

    X = np.asarray(X, dtype=np.float64)
    N = X.ndim
    shape = X.shape

    delta = tol * np.linalg.norm(X) / np.sqrt(N - 1)

    cores = []
    C = X.copy()

    for n in range(N - 1):
        # 重塑为矩阵
        r_prev = C.shape[0] if n > 0 else 1
        if n == 0:
            C = C.reshape(shape[0], -1)
        else:
            C = C.reshape(r_prev * shape[n], -1)

        # SVD
        U, S, Vt = np.linalg.svd(C, full_matrices=False)

        # 截断
        if max_rank is not None:
            r = min(max_rank, len(S))
        else:
            r = len(S)

        # 按容差截断
        cumsum = np.cumsum(S[::-1] ** 2)[::-1]
        r_tol = max(1, np.searchsorted(-cumsum, -delta ** 2))
        r = min(r, r_tol, len(S))

        U = U[:, :r]
        S = S[:r]
        Vt = Vt[:r, :]

        # 保存核
        if n == 0:
            cores.append(U.reshape(1, shape[n], r))
        else:
            cores.append(U.reshape(r_prev, shape[n], r))

        # 准备下一次迭代
        C = np.diag(S) @ Vt

    # 最后一个核
    cores.append(C.reshape(-1, shape[-1], 1))

    decomposition = TTTensor(cores)
    if return_result:
        return _build_tt_result(
            "tt_svd",
            X,
            decomposition,
            tol=tol,
            max_rank=max_rank,
        )
    return decomposition


def tt_rounding(tt: TTTensor, tol: float = 1e-10,
                max_rank: int = None,
                return_result: bool = False) -> Union[TTTensor, TTDecompositionResult]:
    """
    TT 舍入（秩截断）

    在保持精度的前提下减小 TT 秩。

    Args:
        tt: TT 张量
        tol: 相对精度
        max_rank: 最大秩

    Returns:
        截断后的 TTTensor
    """
    N = tt.ndim

    # 左正交化
    cores = [c.copy() for c in tt.cores]

    for n in range(N - 1):
        shape = cores[n].shape
        C = cores[n].reshape(-1, shape[2])
        Q, R = np.linalg.qr(C)

        cores[n] = Q.reshape(shape[0], shape[1], -1)
        cores[n + 1] = np.tensordot(R, cores[n + 1], axes=([1], [0]))

    # 计算范数和阈值
    norm_X = np.linalg.norm(cores[-1])
    delta = tol * norm_X / np.sqrt(N - 1)

    # 右到左 SVD 截断
    for n in range(N - 1, 0, -1):
        shape = cores[n].shape
        C = cores[n].reshape(shape[0], -1)

        U, S, Vt = np.linalg.svd(C, full_matrices=False)

        # 截断
        if max_rank is not None:
            r = min(max_rank, len(S))
        else:
            r = len(S)

        cumsum = np.cumsum(S[::-1] ** 2)[::-1]
        r_tol = max(1, np.searchsorted(-cumsum, -delta ** 2))
        r = min(r, r_tol, len(S))

        U = U[:, :r]
        S = S[:r]
        Vt = Vt[:r, :]

        cores[n] = Vt.reshape(r, shape[1], shape[2])
        cores[n - 1] = np.tensordot(cores[n - 1], U @ np.diag(S), axes=([-1], [0]))

    decomposition = TTTensor(cores)
    if return_result:
        return _build_tt_result(
            "tt_rounding",
            tt.full(),
            decomposition,
            tol=tol,
            max_rank=max_rank,
        )
    return decomposition


def tt_add(
    tt1: TTTensor,
    tt2: TTTensor,
    return_result: bool = False,
) -> Union[TTTensor, TTDecompositionResult]:
    """
    TT 张量加法

    结果秩是两个 TT 秩之和。
    """
    if tt1.shape != tt2.shape:
        raise ValueError("tt operands must share the same shape")

    N = tt1.ndim
    cores = []

    for n in range(N):
        r1_l, I, r1_r = tt1.cores[n].shape
        r2_l, _, r2_r = tt2.cores[n].shape

        if n == 0:
            # 第一个核：水平拼接
            new_core = np.concatenate([tt1.cores[n], tt2.cores[n]], axis=2)
        elif n == N - 1:
            # 最后一个核：垂直拼接
            new_core = np.concatenate([tt1.cores[n], tt2.cores[n]], axis=0)
        else:
            # 中间核：块对角
            new_core = np.zeros((r1_l + r2_l, I, r1_r + r2_r))
            new_core[:r1_l, :, :r1_r] = tt1.cores[n]
            new_core[r1_l:, :, r1_r:] = tt2.cores[n]

        cores.append(new_core)

    decomposition = TTTensor(cores)
    if return_result:
        return _build_exact_tt_result("tt_add", tt1.full() + tt2.full(), decomposition)
    return decomposition


def tt_hadamard(
    tt1: TTTensor,
    tt2: TTTensor,
    return_result: bool = False,
) -> Union[TTTensor, TTDecompositionResult]:
    """
    TT 张量 Hadamard 积（逐元素乘积）

    结果秩是两个 TT 秩之积。
    """
    if tt1.shape != tt2.shape:
        raise ValueError("tt operands must share the same shape")

    N = tt1.ndim
    cores = []

    for n in range(N):
        r1_l, I, r1_r = tt1.cores[n].shape
        r2_l, _, r2_r = tt2.cores[n].shape

        # 核的 Hadamard 积通过 Kronecker 积实现
        new_core = np.zeros((r1_l * r2_l, I, r1_r * r2_r))

        for i in range(I):
            new_core[:, i, :] = np.kron(tt1.cores[n][:, i, :], tt2.cores[n][:, i, :])

        cores.append(new_core)

    decomposition = TTTensor(cores)
    if return_result:
        return _build_exact_tt_result(
            "tt_hadamard",
            tt1.full() * tt2.full(),
            decomposition,
        )
    return decomposition


# ==================== 第六部分：张量补全 ====================

def tensor_completion_als(X: np.ndarray, mask: np.ndarray, rank: int,
                          max_iter: int = 100, tol: float = 1e-6,
                          return_result: bool = False) -> Union[Tuple[np.ndarray, dict], TensorCompletionResult]:
    """
    张量补全 (CP-ALS)

    从部分观测恢复低秩张量。

    Args:
        X: 观测张量（缺失位置值为任意）
        mask: 观测掩码（1=观测，0=缺失）
        rank: 目标秩
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (completed_tensor, info)
    """
    X = np.asarray(X, dtype=np.float64)
    mask = np.asarray(mask, dtype=np.float64)

    N = X.ndim
    shape = X.shape

    # 初始化
    factors = [np.random.randn(shape[n], rank) for n in range(N)]
    weights = np.ones(rank)

    X_masked = X * mask

    prev_resid = np.inf

    for iteration in range(max_iter):
        for n in range(N):
            # Khatri-Rao 积
            kr = np.ones((1, rank))
            for m in range(N - 1, -1, -1):
                if m != n:
                    kr = khatri_rao(factors[m], kr)

            # Hadamard 核矩阵
            V = np.ones((rank, rank))
            for m in range(N):
                if m != n:
                    V *= (factors[m].T @ factors[m])

            # 展开
            Xn = unfold(X_masked, n)
            Mn = unfold(mask, n)

            # 加权更新
            for i in range(shape[n]):
                wi = Mn[i, :]
                Vi = (kr.T * wi) @ kr
                bi = (Xn[i, :] * wi) @ kr

                try:
                    factors[n][i, :] = np.linalg.solve(Vi + 1e-6 * np.eye(rank), bi)
                except:
                    factors[n][i, :] = np.linalg.lstsq(Vi, bi, rcond=None)[0]

        # 归一化
        for n in range(N):
            norms = np.linalg.norm(factors[n], axis=0)
            norms[norms == 0] = 1
            weights = weights * norms
            factors[n] = factors[n] / norms

        # 重构
        cp = CPTensor(weights, factors)
        X_recon = cp.full()

        # 计算观测残差
        resid = np.linalg.norm((X_recon - X) * mask) / np.linalg.norm(X * mask)

        if abs(prev_resid - resid) < tol:
            result = build_tensor_completion_result(
                method="tensor_completion_als",
                completed_tensor=X_recon,
                iterations=iteration + 1,
                converged=True,
                mask=mask,
                residual=resid,
            )
            return _result_or_legacy(result, return_result)

        prev_resid = resid

    result = build_tensor_completion_result(
        method="tensor_completion_als",
        completed_tensor=X_recon,
        iterations=max_iter,
        converged=False,
        mask=mask,
        residual=resid,
    )
    return _result_or_legacy(result, return_result)


def tensor_completion_nuclear(X: np.ndarray, mask: np.ndarray,
                              lam: float = 1.0, max_iter: int = 100,
                              tol: float = 1e-6,
                              return_result: bool = False) -> Union[Tuple[np.ndarray, dict], TensorCompletionResult]:
    """
    张量补全 (核范数最小化)

    使用 SNN (Sum of Nuclear Norms) 正则化。

    Args:
        X: 观测张量
        mask: 观测掩码
        lam: 正则化参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (completed_tensor, info)
    """
    X = np.asarray(X, dtype=np.float64)
    mask = np.asarray(mask, dtype=np.float64)

    N = X.ndim
    shape = X.shape

    # 初始化
    Y = X.copy()
    Y[mask == 0] = np.mean(X[mask == 1])

    # ADMM
    Z = [unfold(Y, n) for n in range(N)]
    U = [np.zeros_like(Z[n]) for n in range(N)]

    rho = 1.0

    for iteration in range(max_iter):
        Y_old = Y.copy()

        # 更新 Y
        sum_term = np.zeros(shape)
        for n in range(N):
            sum_term += fold(Z[n] - U[n], n, shape)

        Y = (mask * X + rho * sum_term) / (mask + N * rho)

        # 更新 Z (奇异值阈值)
        for n in range(N):
            Yn = unfold(Y, n) + U[n]
            U_svd, S, Vt = np.linalg.svd(Yn, full_matrices=False)
            S_thresh = np.maximum(S - lam / rho, 0)
            Z[n] = U_svd @ np.diag(S_thresh) @ Vt

        # 更新 U
        for n in range(N):
            U[n] = U[n] + unfold(Y, n) - Z[n]

        # 检查收敛
        if np.linalg.norm(Y - Y_old) / np.linalg.norm(Y_old) < tol:
            result = build_tensor_completion_result(
                method="tensor_completion_nuclear",
                completed_tensor=Y,
                iterations=iteration + 1,
                converged=True,
                mask=mask,
            )
            return _result_or_legacy(result, return_result)

    result = build_tensor_completion_result(
        method="tensor_completion_nuclear",
        completed_tensor=Y,
        iterations=max_iter,
        converged=False,
        mask=mask,
    )
    return _result_or_legacy(result, return_result)


# ==================== 第七部分：张量工具函数 ====================

def tensor_rank_estimate(X: np.ndarray, method: str = 'hosvd') -> List[int]:
    """
    估计张量多线性秩

    Args:
        X: 张量
        method: 方法 ('hosvd', 'incremental')

    Returns:
        各模式的秩估计
    """
    X = np.asarray(X)
    N = X.ndim

    ranks = []
    tol = 1e-10 * np.linalg.norm(X)

    for n in range(N):
        Xn = unfold(X, n)
        _, S, _ = np.linalg.svd(Xn, full_matrices=False)

        # 计算有效秩
        r = np.sum(S > tol)
        ranks.append(r)

    return ranks


def n_rank(X: Union[np.ndarray, Tensor]) -> List[int]:
    """
    计算张量的 n-rank（多线性秩）
    """
    if isinstance(X, Tensor):
        X = X.data

    return tensor_rank_estimate(X)


def fiber(X: np.ndarray, mode: int, indices: Tuple[int, ...]) -> np.ndarray:
    """
    提取张量纤维

    Args:
        X: 张量
        mode: 纤维方向
        indices: 其他维度的索引

    Returns:
        纤维向量
    """
    idx = list(indices)
    idx.insert(mode, slice(None))
    return X[tuple(idx)]


def slice_tensor(X: np.ndarray, mode: int, index: int) -> np.ndarray:
    """
    提取张量切片

    Args:
        X: 张量
        mode: 切片方向
        index: 切片索引

    Returns:
        切片张量
    """
    idx = [slice(None)] * X.ndim
    idx[mode] = index
    return X[tuple(idx)]


def super_diagonal(shape: Tuple[int, ...], values: np.ndarray = None) -> np.ndarray:
    """
    创建超对角张量

    Args:
        shape: 形状（必须都相等）
        values: 对角值

    Returns:
        超对角张量
    """
    if len(set(shape)) != 1:
        raise ValueError("超对角张量要求所有维度相等")

    n = shape[0]
    N = len(shape)

    if values is None:
        values = np.ones(n)

    result = np.zeros(shape)

    for i in range(n):
        idx = tuple([i] * N)
        result[idx] = values[i]

    return result


def identity_tensor(n: int, order: int) -> np.ndarray:
    """
    创建单位张量

    Args:
        n: 维度大小
        order: 阶数

    Returns:
        单位张量
    """
    shape = (n,) * order
    return super_diagonal(shape)


# ==================== 导出 ====================

__all__ = [
    'CPDecompositionResult', 'TensorCompletionResult', 'TTDecompositionResult', 'TuckerDecompositionResult',
    # 张量类
    'Tensor', 'CPTensor', 'TuckerTensor', 'TTTensor',

    # 基础操作
    'unfold', 'fold', 'mode_product', 'multi_mode_product',
    'outer_product', 'inner_product', 'contract',

    # 特殊积
    'khatri_rao', 'khatri_rao_n', 'kronecker', 'hadamard',
    'vec', 'unvec',

    # CP 分解
    'cp_als', 'cp_nmu',

    # Tucker 分解
    'hosvd', 'hooi', 'tucker_nmu',

    # Tensor Train
    'tt_svd', 'tt_rounding', 'tt_add', 'tt_hadamard',

    # 张量补全
    'tensor_completion_als', 'tensor_completion_nuclear',

    # 工具函数
    'tensor_rank_estimate', 'n_rank', 'fiber', 'slice_tensor',
    'super_diagonal', 'identity_tensor',
]
