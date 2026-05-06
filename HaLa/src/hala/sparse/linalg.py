"""
稀疏线性代数求解器模块

提供稀疏线性方程组求解、特征值计算、矩阵分解等功能。
对标 MATLAB 的 mldivide (\\), eigs, lu, chol, qr 等函数。

纯 numpy 实现，不依赖 scipy。
"""

import importlib
import inspect
import sys

import numpy as np

from hala.core.results import (
    CholeskyFactorizationResult,
    DirectSolveResult,
    EigenSolveResult,
    IterativeSolveResult,
    LUFactorizationResult,
    QRFactorizationResult,
    TruncatedSVDResult,
    build_cholesky_factorization_result,
    build_direct_solve_result,
    build_eigen_solve_result,
    build_iterative_solve_result,
    build_lu_factorization_result,
    build_qr_factorization_result,
    build_truncated_svd_result,
)


def _solver_payload(
    *,
    method,
    solution,
    iterations,
    residual_norm,
    converged,
    tol,
    maxiter,
    return_result,
    backend="python",
):
    result = build_iterative_solve_result(
        method=method,
        solution=solution,
        iterations=iterations,
        residual_norm=residual_norm,
        converged=converged,
        tolerance=tol,
        maxiter=maxiter,
        backend=backend,
    )
    if return_result:
        return result
    return result.to_legacy()


def _result_or_legacy(result, return_result):
    if return_result:
        return result
    return result.to_legacy()


def _materialize_dense_array(value):
    dense_value = value.toarray() if hasattr(value, "toarray") else value
    return np.asarray(dense_value, dtype=float)


def _unwrap_dense_output(value):
    matrix_data = getattr(value, "data", None)
    if isinstance(matrix_data, np.ndarray):
        return matrix_data
    return np.asarray(value)


def _unwrap_dense_scalar(value):
    return float(np.asarray(_unwrap_dense_output(value)).item())


def _shared_dense_linalg():
    module = sys.modules.get("hala.linalg")
    if module is not None:
        return module

    importlib.import_module("hala.numeric")
    module = sys.modules.get("hala.linalg")
    if module is not None:
        return module

    return importlib.import_module("hala.linalg")


def _shared_dense_solve(csr, b_array, *, return_result):
    solve_fn = _shared_dense_linalg().solve
    if not return_result:
        return solve_fn(csr, b_array)

    try:
        signature = inspect.signature(solve_fn)
    except (TypeError, ValueError):
        signature = None

    if signature is not None:
        parameters = signature.parameters
        if (
            "return_result" not in parameters
            and not any(parameter.kind is inspect.Parameter.VAR_KEYWORD for parameter in parameters.values())
        ):
            return solve_fn(csr, b_array)

    try:
        return solve_fn(csr, b_array, return_result=True)
    except TypeError as exc:
        if "return_result" not in str(exc) or "unexpected keyword argument" not in str(exc):
            raise
        return solve_fn(csr, b_array)


def _as_csr_matrix(value):
    if hasattr(value, "tocsr"):
        return value.tocsr()

    from hala.sparse.formats import CSRMatrix

    dense_value = np.asarray(value, dtype=float)
    if dense_value.ndim != 2:
        raise ValueError("sparse linear algebra helpers expect a 2D matrix input")
    return CSRMatrix.from_dense(dense_value)


def _csr_row_segments(csr, row_index, *, triangular=None):
    start, end = csr.indptr[row_index], csr.indptr[row_index + 1]
    cols = csr.indices[start:end]
    vals = csr.data[start:end]
    diag_mask = cols == row_index
    diag_value = float(np.sum(vals[diag_mask], dtype=float))

    if triangular == "lower":
        active_mask = cols < row_index
    elif triangular == "upper":
        active_mask = cols > row_index
    else:
        active_mask = ~diag_mask

    return cols[active_mask], vals[active_mask], diag_value


def _csr_triangular_kind(csr):
    has_lower = False
    has_upper = False
    for row_index in range(csr.shape[0]):
        start, end = csr.indptr[row_index], csr.indptr[row_index + 1]
        cols = csr.indices[start:end]
        if np.any(cols < row_index):
            has_lower = True
        if np.any(cols > row_index):
            has_upper = True
        if has_lower and has_upper:
            return None
    if has_lower and not has_upper:
        return "lower"
    if has_upper and not has_lower:
        return "upper"
    return "lower"


def _sparse_row_accumulate(vals, solution_rows):
    if len(vals) == 0:
        if solution_rows.ndim == 1:
            return 0.0
        return np.zeros(solution_rows.shape[1:], dtype=float)
    return np.tensordot(vals, solution_rows, axes=(0, 0))


_SPARSE_SHARED_DENSE_FACADE_METHODS = (
    "splu",
    "spchol",
    "spqr",
    "eigs",
    "eigsh",
    "svds",
    "norm",
    "cond",
    "rank",
)

_SPARSE_PYTHON_MATERIALIZATION_METHODS = ()

_SPARSE_PYTHON_ROW_ITERATION_METHODS = (
    "spsolve_triangular",
    "jacobi",
    "gauss_seidel",
    "sor",
)

_SPARSE_DENSE_MATERIALIZATION_METHODS = _SPARSE_SHARED_DENSE_FACADE_METHODS

_SPARSE_NUMPY_LINALG_METHODS = ()

_SPARSE_ITERATIVE_PYTHON_METHODS = (
    "cg",
    "gmres",
    "bicgstab",
)

_SPARSE_ROUTE_SHARED_DENSE = "delegate_sparse_input_to_hala_linalg_dense_contract"
_SPARSE_ROUTE_PYTHON_MATERIALIZATION = "materialize_to_dense_then_python_sparse_facade"
_SPARSE_ROUTE_PYTHON_ROW_ITERATION = "sparse_row_iteration_no_full_toarray"
_SPARSE_ROUTE_CONDITIONAL_DIRECT = (
    "triangular_sparse_fast_path_else_delegate_sparse_input_to_hala_linalg_dense_contract"
)
_SPARSE_ROUTE_ITERATIVE = "sparse_iterative_no_full_toarray"

_SPARSE_MATERIALIZATION_CONTRACT = {
    "conditional_direct_methods": _SPARSE_ROUTE_CONDITIONAL_DIRECT,
    "shared_dense_facade_methods": _SPARSE_ROUTE_SHARED_DENSE,
    "python_row_iteration_methods": _SPARSE_ROUTE_PYTHON_ROW_ITERATION,
    "python_iterative_methods": _SPARSE_ROUTE_ITERATIVE,
}

_SPARSE_PRIMARY_MATERIALIZATION_BLOCKER = {
    "route": _SPARSE_ROUTE_SHARED_DENSE,
    "methods": _SPARSE_SHARED_DENSE_FACADE_METHODS,
    "reason": (
        "sparse shared facade now delegates CSR inputs into hala.linalg, where the downstream "
        "dense contract still materializes sparse inputs to dense arrays"
    ),
}

_SPARSE_BLOCKER_GROUPS = {
    "direct_factorization_contract_gap": {
        "methods": ("splu", "spchol", "spqr"),
        "related_conditional_methods": ("spsolve",),
        "route": _SPARSE_ROUTE_SHARED_DENSE,
        "dense_delegate_methods": ("solve", "lu", "cholesky", "qr"),
        "reason": (
            "sparse direct solve/factorization ABI is unavailable, so wrappers can only delegate "
            "CSR inputs into hala.linalg direct factorization helpers backed by the dense contract"
        ),
    },
    "spectral_dense_contract_gap": {
        "methods": ("eigs", "eigsh", "svds"),
        "related_conditional_methods": (),
        "route": _SPARSE_ROUTE_SHARED_DENSE,
        "dense_delegate_methods": ("eig", "eigh", "svd"),
        "reason": (
            "sparse spectral/truncated-SVD facade has no sparse ABI, so wrappers delegate CSR "
            "inputs into hala.linalg spectral helpers backed by the dense contract"
        ),
    },
    "matrix_metric_dense_contract_gap": {
        "methods": ("norm", "cond", "rank"),
        "related_conditional_methods": (),
        "route": _SPARSE_ROUTE_SHARED_DENSE,
        "dense_delegate_methods": ("norm", "cond", "rank"),
        "reason": (
            "sparse matrix metrics still depend on the dense hala.linalg contract, which "
            "materializes sparse inputs downstream via the shared dense surface"
        ),
    },
}

_SPARSE_DOWNSTREAM_DENSE_CONTRACT_GROUPS = {
    "dense_coercion_contract_gap": {
        "methods": ("splu", "spchol", "spqr", "norm", "cond", "rank"),
        "related_conditional_methods": ("spsolve",),
        "dense_contract_entrypoints": (
            "hala.linalg._as_ndarray",
            "hala.linalg._native_matrix",
        ),
        "reason": (
            "direct factorization and matrix-metric sparse facades now delegate CSR inputs "
            "unchanged, so their first shared blocker is the downstream dense coercion contract"
        ),
    },
    "spectral_dense_contract_handoff": {
        "methods": ("eigs", "eigsh", "svds"),
        "related_conditional_methods": (),
        "dense_contract_entrypoints": (
            "hala.linalg._as_ndarray",
            "hala.linalg._native_matrix",
        ),
        "lane04_native_boundary_methods": ("eigs",),
        "dense_spectral_contract_methods": ("eigsh", "svds"),
        "reason": (
            "spectral sparse facades also hit the same dense coercion entrypoints, but they must "
            "stay separate because eigs immediately crosses the lane04 general-eig native boundary"
        ),
    },
}

_SPARSE_LANE04_HANDOFF = {
    "dense_contract_only_methods": (
        "spsolve",
        "splu",
        "spchol",
        "spqr",
        "norm",
        "cond",
        "rank",
    ),
    "lane04_native_boundary_methods": ("eigs",),
    "dense_spectral_contract_methods": ("eigsh", "svds"),
}

_SPARSE_OWNER_BUCKETS = {
    "lane05_local_blockers": (),
    "downstream_dense_contract_owner": (
        "spsolve",
        "splu",
        "spchol",
        "spqr",
        "norm",
        "cond",
        "rank",
        "eigsh",
        "svds",
    ),
    "lane04_native_contract_owner": ("eigs",),
}

_SPARSE_METHOD_ROUTES = {
    "spsolve": _SPARSE_ROUTE_CONDITIONAL_DIRECT,
    **{
        method_name: _SPARSE_ROUTE_SHARED_DENSE
        for method_name in _SPARSE_SHARED_DENSE_FACADE_METHODS
    },
    **{
        method_name: _SPARSE_ROUTE_PYTHON_ROW_ITERATION
        for method_name in _SPARSE_PYTHON_ROW_ITERATION_METHODS
    },
    **{
        method_name: _SPARSE_ROUTE_ITERATIVE
        for method_name in _SPARSE_ITERATIVE_PYTHON_METHODS
    },
}


def sparse_linalg_backend_report():
    """返回 sparse linalg facade 当前的 dense materialization 边界。"""
    return {
        "dense_materialization_methods": _SPARSE_DENSE_MATERIALIZATION_METHODS,
        "shared_dense_surface": "hala.linalg",
        "conditional_direct_methods": ("spsolve",),
        "shared_dense_facade_methods": _SPARSE_SHARED_DENSE_FACADE_METHODS,
        "python_materialization_methods": _SPARSE_PYTHON_MATERIALIZATION_METHODS,
        "python_row_iteration_methods": _SPARSE_PYTHON_ROW_ITERATION_METHODS,
        "numpy_linalg_methods": _SPARSE_NUMPY_LINALG_METHODS,
        "python_iterative_methods": _SPARSE_ITERATIVE_PYTHON_METHODS,
        "materialization_contract": dict(_SPARSE_MATERIALIZATION_CONTRACT),
        "primary_materialization_blocker": dict(_SPARSE_PRIMARY_MATERIALIZATION_BLOCKER),
        "blocker_groups": {
            group_name: dict(group_payload)
            for group_name, group_payload in _SPARSE_BLOCKER_GROUPS.items()
        },
        "downstream_dense_contract_groups": {
            group_name: dict(group_payload)
            for group_name, group_payload in _SPARSE_DOWNSTREAM_DENSE_CONTRACT_GROUPS.items()
        },
        "lane04_handoff": dict(_SPARSE_LANE04_HANDOFF),
        "owner_buckets": dict(_SPARSE_OWNER_BUCKETS),
        "method_routes": dict(_SPARSE_METHOD_ROUTES),
        "toarray_materialization_required": True,
    }


# ============================================================================
# 直接求解器
# ============================================================================

def spsolve(A, b, return_result=False):
    """
    求解稀疏线性方程组 Ax = b。

    对标 MATLAB 的 A\\b (mldivide)。
    内部转为密集矩阵使用 numpy 求解。

    参数:
        A: SparseMatrix, 系数矩阵 (n x n)
        b: ndarray, 右端向量或矩阵

    返回:
        ndarray: 解向量或解矩阵

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([[2,1],[1,3]], dtype=float))
        >>> b = np.array([1.0, 2.0])
        >>> x = spsolve(A, b)
        >>> np.allclose(A.toarray() @ x, b)
        True
    """
    csr = _as_csr_matrix(A)
    b_array = np.asarray(b)
    triangular_kind = _csr_triangular_kind(csr)
    if triangular_kind is not None:
        triangular_result = spsolve_triangular(
            csr,
            b_array,
            lower=(triangular_kind != "upper"),
            return_result=return_result,
        )
        if not return_result:
            return triangular_result
        return build_direct_solve_result(
            method="spsolve",
            solution=triangular_result.solution,
            residual_norm=triangular_result.residual_norm,
            backend=triangular_result.backend,
        )

    dense_result = _shared_dense_solve(csr, b_array, return_result=return_result)
    if not return_result:
        return _unwrap_dense_output(dense_result)

    if isinstance(dense_result, DirectSolveResult):
        return build_direct_solve_result(
            method="spsolve",
            solution=dense_result.solution,
            residual_norm=dense_result.residual_norm,
            backend=dense_result.backend,
        )

    solution_array = _unwrap_dense_output(dense_result)
    return build_direct_solve_result(
        method="spsolve",
        solution=solution_array,
        residual_norm=float(np.linalg.norm(csr @ solution_array - b_array)),
        backend="shared_dense",
    )


def spsolve_triangular(A, b, lower=True, return_result=False):
    """
    求解三角稀疏线性方程组。

    参数:
        A: SparseMatrix, 三角系数矩阵
        b: ndarray, 右端向量
        lower: bool, True 为下三角，False 为上三角

    返回:
        ndarray: 解向量

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> L = CSRMatrix.from_dense(np.array([[2,0],[1,3]], dtype=float))
        >>> b = np.array([2.0, 5.0])
        >>> x = spsolve_triangular(L, b, lower=True)
        >>> np.allclose(L.toarray() @ x, b)
        True
    """
    csr = _as_csr_matrix(A)
    b = np.asarray(b, dtype=float)
    if b.ndim not in (1, 2):
        raise ValueError("right-hand side must be a vector or a dense column matrix")
    n = csr.shape[0]
    x = np.zeros_like(b, dtype=float)
    if lower:
        for i in range(n):
            cols, vals, diag_value = _csr_row_segments(csr, i, triangular="lower")
            x[i] = (b[i] - _sparse_row_accumulate(vals, x[cols])) / diag_value
    else:
        for i in range(n - 1, -1, -1):
            cols, vals, diag_value = _csr_row_segments(csr, i, triangular="upper")
            x[i] = (b[i] - _sparse_row_accumulate(vals, x[cols])) / diag_value
    if return_result:
        return build_direct_solve_result(
            method="spsolve_triangular",
            solution=x,
            residual_norm=float(np.linalg.norm(csr @ x - b)),
            backend="python",
        )
    return x


# ============================================================================
# 迭代求解器
# ============================================================================

def cg(A, b, x0=None, tol=1e-10, maxiter=None, return_result=False):
    """
    共轭梯度法 (CG) 求解 Ax = b。

    要求 A 为对称正定矩阵。对标 MATLAB 的 pcg 函数。

    参数:
        A: SparseMatrix, 对称正定系数矩阵
        b: ndarray, 右端向量
        x0: ndarray, 初始猜测，默认零向量
        tol: float, 收敛容差，默认 1e-10
        maxiter: int, 最大迭代次数，默认 2*n

    返回:
        tuple: (x, info)
            - x: ndarray, 解向量
            - info: dict, 包含 'iterations', 'residual_norm', 'converged'

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([[4,1],[1,3]], dtype=float))
        >>> b = np.array([1.0, 2.0])
        >>> x, info = cg(A, b)
        >>> info['converged']
        True
    """
    b = np.asarray(b, dtype=float)
    n = b.shape[0]
    if x0 is None:
        x = np.zeros(n, dtype=float)
    else:
        x = np.asarray(x0, dtype=float).copy()
    if maxiter is None:
        maxiter = 2 * n

    r = b - A @ x
    p = r.copy()
    rs_old = np.dot(r, r)
    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    for k in range(maxiter):
        Ap = A @ p
        alpha = rs_old / np.dot(p, Ap)
        x += alpha * p
        r -= alpha * Ap
        rs_new = np.dot(r, r)
        if np.sqrt(rs_new) / b_norm < tol:
            return _solver_payload(
                method="cg",
                solution=x,
                iterations=k + 1,
                residual_norm=np.sqrt(rs_new),
                converged=True,
                tol=tol,
                maxiter=maxiter,
                return_result=return_result,
            )
        beta = rs_new / rs_old
        p = r + beta * p
        rs_old = rs_new

    return _solver_payload(
        method="cg",
        solution=x,
        iterations=maxiter,
        residual_norm=np.sqrt(rs_old),
        converged=False,
        tol=tol,
        maxiter=maxiter,
        return_result=return_result,
    )


def gmres(A, b, x0=None, tol=1e-10, maxiter=None, restart=None, return_result=False):
    """
    GMRES 法求解 Ax = b。

    适用于一般非对称矩阵。对标 MATLAB 的 gmres 函数。

    参数:
        A: SparseMatrix, 系数矩阵
        b: ndarray, 右端向量
        x0: ndarray, 初始猜测
        tol: float, 收敛容差
        maxiter: int, 最大迭代次数
        restart: int, 重启参数（未重启的 GMRES 时为 None）

    返回:
        tuple: (x, info)
            - x: ndarray, 解向量
            - info: dict, 包含 'iterations', 'residual_norm', 'converged'
    """
    b = np.asarray(b, dtype=float)
    n = b.shape[0]
    if x0 is None:
        x = np.zeros(n, dtype=float)
    else:
        x = np.asarray(x0, dtype=float).copy()
    if maxiter is None:
        maxiter = min(n, 100)
    if restart is None:
        restart = maxiter

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        return _solver_payload(
            method="gmres",
            solution=np.zeros(n),
            iterations=0,
            residual_norm=0.0,
            converged=True,
            tol=tol,
            maxiter=maxiter,
            return_result=return_result,
        )

    for outer in range(maxiter // restart + 1):
        r = b - A @ x
        r_norm = np.linalg.norm(r)
        if r_norm / b_norm < tol:
            return _solver_payload(
                method="gmres",
                solution=x,
                iterations=outer * restart,
                residual_norm=r_norm,
                converged=True,
                tol=tol,
                maxiter=maxiter,
                return_result=return_result,
            )

        # Arnoldi 过程
        m = min(restart, n)
        V = np.zeros((n, m + 1))
        H = np.zeros((m + 1, m))
        V[:, 0] = r / r_norm
        g = np.zeros(m + 1)
        g[0] = r_norm

        # Givens 旋转参数
        cs = np.zeros(m)
        sn = np.zeros(m)

        for j in range(m):
            w = A @ V[:, j]
            # 正交化
            for i in range(j + 1):
                H[i, j] = np.dot(w, V[:, i])
                w -= H[i, j] * V[:, i]
            H[j + 1, j] = np.linalg.norm(w)
            if H[j + 1, j] > 1e-16:
                V[:, j + 1] = w / H[j + 1, j]

            # 应用之前的 Givens 旋转
            for i in range(j):
                temp = cs[i] * H[i, j] + sn[i] * H[i + 1, j]
                H[i + 1, j] = -sn[i] * H[i, j] + cs[i] * H[i + 1, j]
                H[i, j] = temp

            # 计算新的 Givens 旋转
            denom = np.sqrt(H[j, j]**2 + H[j + 1, j]**2)
            if denom > 1e-16:
                cs[j] = H[j, j] / denom
                sn[j] = H[j + 1, j] / denom
            else:
                cs[j] = 1.0
                sn[j] = 0.0

            temp = cs[j] * g[j] + sn[j] * g[j + 1]
            g[j + 1] = -sn[j] * g[j] + cs[j] * g[j + 1]
            g[j] = temp
            H[j, j] = cs[j] * H[j, j] + sn[j] * H[j + 1, j]
            H[j + 1, j] = 0.0

            if abs(g[j + 1]) / b_norm < tol:
                # 回代求解
                y = np.linalg.solve(H[:j+1, :j+1], g[:j+1])
                x += V[:, :j+1] @ y
                return _solver_payload(
                    method="gmres",
                    solution=x,
                    iterations=outer * restart + j + 1,
                    residual_norm=abs(g[j + 1]),
                    converged=True,
                    tol=tol,
                    maxiter=maxiter,
                    return_result=return_result,
                )

        # 回代
        y = np.linalg.solve(H[:m, :m], g[:m])
        x += V[:, :m] @ y

    r = b - A @ x
    return _solver_payload(
        method="gmres",
        solution=x,
        iterations=maxiter,
        residual_norm=np.linalg.norm(r),
        converged=False,
        tol=tol,
        maxiter=maxiter,
        return_result=return_result,
    )


def bicgstab(A, b, x0=None, tol=1e-10, maxiter=None, return_result=False):
    """
    BiCGSTAB 法求解 Ax = b。

    适用于非对称矩阵。对标 MATLAB 的 bicgstab 函数。

    参数:
        A: SparseMatrix, 系数矩阵
        b: ndarray, 右端向量
        x0: ndarray, 初始猜测
        tol: float, 收敛容差
        maxiter: int, 最大迭代次数

    返回:
        tuple: (x, info)
    """
    b = np.asarray(b, dtype=float)
    n = b.shape[0]
    if x0 is None:
        x = np.zeros(n, dtype=float)
    else:
        x = np.asarray(x0, dtype=float).copy()
    if maxiter is None:
        maxiter = 2 * n

    r = b - A @ x
    r_hat = r.copy()
    rho = alpha = omega = 1.0
    v = p = np.zeros(n, dtype=float)
    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    for k in range(maxiter):
        rho_new = np.dot(r_hat, r)
        if abs(rho_new) < 1e-30:
            break
        beta = (rho_new / rho) * (alpha / omega) if rho != 0 and omega != 0 else 0
        p = r + beta * (p - omega * v)
        v = A @ p
        alpha = rho_new / np.dot(r_hat, v)
        s = r - alpha * v
        if np.linalg.norm(s) / b_norm < tol:
            x += alpha * p
            return _solver_payload(
                method="bicgstab",
                solution=x,
                iterations=k + 1,
                residual_norm=np.linalg.norm(s),
                converged=True,
                tol=tol,
                maxiter=maxiter,
                return_result=return_result,
            )
        t = A @ s
        t_dot_t = np.dot(t, t)
        omega = np.dot(t, s) / t_dot_t if t_dot_t > 1e-30 else 0
        x += alpha * p + omega * s
        r = s - omega * t
        rho = rho_new
        if np.linalg.norm(r) / b_norm < tol:
            return _solver_payload(
                method="bicgstab",
                solution=x,
                iterations=k + 1,
                residual_norm=np.linalg.norm(r),
                converged=True,
                tol=tol,
                maxiter=maxiter,
                return_result=return_result,
            )

    return _solver_payload(
        method="bicgstab",
        solution=x,
        iterations=maxiter,
        residual_norm=np.linalg.norm(b - A @ x),
        converged=False,
        tol=tol,
        maxiter=maxiter,
        return_result=return_result,
    )


def jacobi(A, b, x0=None, tol=1e-10, maxiter=1000, return_result=False):
    """
    Jacobi 迭代法求解 Ax = b。

    参数:
        A: SparseMatrix, 系数矩阵
        b: ndarray, 右端向量
        x0: ndarray, 初始猜测
        tol: float, 收敛容差
        maxiter: int, 最大迭代次数

    返回:
        tuple: (x, info)
    """
    csr = _as_csr_matrix(A)
    b = np.asarray(b, dtype=float)
    n = b.shape[0]
    if x0 is None:
        x = np.zeros(n, dtype=float)
    else:
        x = np.asarray(x0, dtype=float).copy()

    diagonal = np.asarray(csr.diagonal(), dtype=float)
    D_inv = 1.0 / diagonal
    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    for k in range(maxiter):
        x_new = D_inv * (b - csr @ x + diagonal * x)
        r_norm = np.linalg.norm(b - csr @ x_new)
        if r_norm / b_norm < tol:
            return _solver_payload(
                method="jacobi",
                solution=x_new,
                iterations=k + 1,
                residual_norm=r_norm,
                converged=True,
                tol=tol,
                maxiter=maxiter,
                return_result=return_result,
            )
        x = x_new

    return _solver_payload(
        method="jacobi",
        solution=x,
        iterations=maxiter,
        residual_norm=np.linalg.norm(b - csr @ x),
        converged=False,
        tol=tol,
        maxiter=maxiter,
        return_result=return_result,
    )


def gauss_seidel(A, b, x0=None, tol=1e-10, maxiter=1000, return_result=False):
    """
    Gauss-Seidel 迭代法求解 Ax = b。

    参数:
        A: SparseMatrix, 系数矩阵
        b: ndarray, 右端向量
        x0: ndarray, 初始猜测
        tol: float, 收敛容差
        maxiter: int, 最大迭代次数

    返回:
        tuple: (x, info)
    """
    csr = _as_csr_matrix(A)
    b = np.asarray(b, dtype=float)
    n = b.shape[0]
    if x0 is None:
        x = np.zeros(n, dtype=float)
    else:
        x = np.asarray(x0, dtype=float).copy()

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    for k in range(maxiter):
        for i in range(n):
            cols, vals, diag_value = _csr_row_segments(csr, i)
            sigma = np.dot(vals, x[cols])
            x[i] = (b[i] - sigma) / diag_value
        r_norm = np.linalg.norm(b - csr @ x)
        if r_norm / b_norm < tol:
            return _solver_payload(
                method="gauss_seidel",
                solution=x,
                iterations=k + 1,
                residual_norm=r_norm,
                converged=True,
                tol=tol,
                maxiter=maxiter,
                return_result=return_result,
            )

    return _solver_payload(
        method="gauss_seidel",
        solution=x,
        iterations=maxiter,
        residual_norm=np.linalg.norm(b - csr @ x),
        converged=False,
        tol=tol,
        maxiter=maxiter,
        return_result=return_result,
    )


def sor(A, b, omega=1.5, x0=None, tol=1e-10, maxiter=1000, return_result=False):
    """
    逐次超松弛法 (SOR) 求解 Ax = b。

    参数:
        A: SparseMatrix, 系数矩阵
        b: ndarray, 右端向量
        omega: float, 松弛因子，范围 (0, 2)
        x0: ndarray, 初始猜测
        tol: float, 收敛容差
        maxiter: int, 最大迭代次数

    返回:
        tuple: (x, info)
    """
    csr = _as_csr_matrix(A)
    b = np.asarray(b, dtype=float)
    n = b.shape[0]
    if x0 is None:
        x = np.zeros(n, dtype=float)
    else:
        x = np.asarray(x0, dtype=float).copy()

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    for k in range(maxiter):
        for i in range(n):
            cols, vals, diag_value = _csr_row_segments(csr, i)
            sigma = np.dot(vals, x[cols])
            x[i] = (1 - omega) * x[i] + omega * (b[i] - sigma) / diag_value
        r_norm = np.linalg.norm(b - csr @ x)
        if r_norm / b_norm < tol:
            return _solver_payload(
                method="sor",
                solution=x,
                iterations=k + 1,
                residual_norm=r_norm,
                converged=True,
                tol=tol,
                maxiter=maxiter,
                return_result=return_result,
            )

    return _solver_payload(
        method="sor",
        solution=x,
        iterations=maxiter,
        residual_norm=np.linalg.norm(b - csr @ x),
        converged=False,
        tol=tol,
        maxiter=maxiter,
        return_result=return_result,
    )


# Shared dense-facade overrides keep sparse materialization explicit while
# removing sparse-layer direct NumPy linalg calls from the critical path.
def splu(A, return_result=False):
    """Compute sparse LU through the shared dense-linalg contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    dense_result = dense_linalg.lu(csr, return_result=True)
    result = build_lu_factorization_result(
        method="splu",
        permutation=dense_result.permutation,
        lower=dense_result.lower,
        upper=dense_result.upper,
    )
    return _result_or_legacy(result, return_result)


def spchol(A, return_result=False):
    """Compute sparse Cholesky through the shared dense-linalg contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    dense_result = dense_linalg.cholesky(csr, return_result=True)
    result = build_cholesky_factorization_result(
        method="spchol",
        factor=dense_result.factor,
    )
    return _result_or_legacy(result, return_result)


def spqr(A, return_result=False):
    """Compute sparse QR through the shared dense-linalg contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    dense_result = dense_linalg.qr(csr, return_result=True)
    result = build_qr_factorization_result(
        method="spqr",
        q=dense_result.q,
        r=dense_result.r,
    )
    return _result_or_legacy(result, return_result)


def eigs(A, k=6, which='LM', tol=1e-10, maxiter=300, return_result=False):
    """Select sparse general eigenpairs from the shared dense contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    n = csr.shape[0]
    k = min(k, n)
    dense_result = dense_linalg.eig(csr, return_result=True)
    eigenvalues = np.asarray(dense_result.values)
    eigenvectors = np.asarray(dense_result.vectors)

    if which == 'LM':
        idx = np.argsort(-np.abs(eigenvalues))[:k]
    elif which == 'SM':
        idx = np.argsort(np.abs(eigenvalues))[:k]
    elif which == 'LR':
        idx = np.argsort(-eigenvalues.real)[:k]
    elif which == 'SR':
        idx = np.argsort(eigenvalues.real)[:k]
    else:
        idx = np.argsort(-np.abs(eigenvalues))[:k]

    result = build_eigen_solve_result(
        method="eigs",
        values=eigenvalues[idx],
        vectors=eigenvectors[:, idx],
    )
    return _result_or_legacy(result, return_result)


def eigsh(A, k=6, which='LM', tol=1e-10, maxiter=300, return_result=False):
    """Select sparse symmetric eigenpairs from the shared dense contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    n = csr.shape[0]
    k = min(k, n)
    dense_result = dense_linalg.eigh(csr, return_result=True)
    eigenvalues = np.asarray(dense_result.values)
    eigenvectors = np.asarray(dense_result.vectors)

    if which == 'LM':
        idx = np.argsort(-np.abs(eigenvalues))[:k]
    elif which == 'SM':
        idx = np.argsort(np.abs(eigenvalues))[:k]
    elif which == 'LA':
        idx = np.argsort(-eigenvalues)[:k]
    elif which == 'SA':
        idx = np.argsort(eigenvalues)[:k]
    else:
        idx = np.argsort(-np.abs(eigenvalues))[:k]

    result = build_eigen_solve_result(
        method="eigsh",
        values=eigenvalues[idx],
        vectors=eigenvectors[:, idx],
    )
    return _result_or_legacy(result, return_result)


def svds(A, k=6, return_result=False):
    """Select sparse truncated-SVD components from the shared dense contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    dense_result = dense_linalg.svd(csr, full_matrices=False, return_result=True)
    u_array = np.asarray(dense_result.u)
    s_array = np.asarray(dense_result.s)
    vt_array = np.asarray(dense_result.vt)
    k = min(k, len(s_array))
    result = build_truncated_svd_result(
        method="svds",
        u=u_array[:, :k],
        s=s_array[:k],
        vt=vt_array[:k, :],
    )
    return _result_or_legacy(result, return_result)


def norm(A, ord=None):
    """Compute sparse matrix norms via the shared dense-linalg contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    return _unwrap_dense_scalar(dense_linalg.norm(csr, ord=ord))


def cond(A, p=None):
    """Compute sparse matrix condition numbers via the shared dense contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    return _unwrap_dense_scalar(dense_linalg.cond(csr, p=p))


def rank(A, tol=None):
    """Compute sparse matrix rank via the shared dense-linalg contract."""
    csr = _as_csr_matrix(A)
    dense_linalg = _shared_dense_linalg()
    return int(dense_linalg.rank(csr, tol=tol))
