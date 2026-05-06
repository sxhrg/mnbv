"""
HaLa 稀疏线性系统迭代求解器

实现 Krylov 子空间方法和经典迭代法，对标 MATLAB 的 pcg, gmres, bicgstab 等。

算法参考：
- Saad (2003): "Iterative Methods for Sparse Linear Systems", 2nd Edition
- Barrett et al. (1994): "Templates for the Solution of Linear Systems"
- Golub & Van Loan (2013): "Matrix Computations", 4th Edition
- Trefethen & Bau (1997): "Numerical Linear Algebra"

实现的求解器：
- 经典迭代法：Jacobi, Gauss-Seidel, SOR
- Krylov 子空间法：CG, GMRES, BiCGSTAB, MINRES
- 预条件器：Jacobi, ILU(0), SSOR
"""

import numpy as np
from typing import Union, Tuple, Optional, Callable, List
import math

from hala.numeric.sparse.sparse_matrix import (
    SparseMatrix, CSRMatrix, CSCMatrix, DIAMatrix
)


# ==================== 收敛结果类 ====================

class IterativeSolverResult:
    """迭代求解器结果"""

    def __init__(self, x: np.ndarray, converged: bool, iterations: int,
                 residual_norm: float, residual_history: List[float],
                 message: str):
        self.x = x                          # 解向量
        self.converged = converged          # 是否收敛
        self.iterations = iterations        # 迭代次数
        self.residual_norm = residual_norm  # 最终残差范数
        self.residual_history = residual_history  # 残差历史
        self.message = message              # 状态信息

    def __repr__(self):
        status = "收敛" if self.converged else "未收敛"
        return (f"IterativeSolverResult({status}, "
                f"iterations={self.iterations}, "
                f"residual={self.residual_norm:.2e})")


# ==================== 第一部分：经典迭代法 ====================

def jacobi(A: Union[SparseMatrix, np.ndarray],
           b: np.ndarray,
           x0: Optional[np.ndarray] = None,
           tol: float = 1e-10,
           maxiter: int = 1000,
           callback: Optional[Callable] = None) -> IterativeSolverResult:
    """
    Jacobi 迭代法

    最简单的迭代法，将矩阵分解为 A = D + L + U，
    其中 D 是对角部分，L 是严格下三角，U 是严格上三角。

    迭代格式：
    x^(k+1) = D^(-1) (b - (L + U) x^(k))
            = D^(-1) (b - A x^(k)) + x^(k)
            = x^(k) + D^(-1) r^(k)

    收敛条件：谱半径 ρ(D^(-1)(L+U)) < 1
    - 严格对角占优矩阵一定收敛
    - 对称正定矩阵不一定收敛

    优点：
    - 简单，易于并行化
    - 每次迭代只需要矩阵-向量乘法

    缺点：
    - 收敛慢
    - 不适合所有矩阵

    Args:
        A: 系数矩阵（稀疏或密集）
        b: 右端向量
        x0: 初始猜测（默认为零向量）
        tol: 收敛容差（相对残差）
        maxiter: 最大迭代次数
        callback: 每次迭代后调用的函数

    Returns:
        IterativeSolverResult 对象
    """
    n = len(b)
    x = x0.copy() if x0 is not None else np.zeros(n)

    # 提取对角元素
    if isinstance(A, SparseMatrix):
        A_csr = A.tocsr()
        diag = A_csr.diagonal()
        matvec = lambda v: A_csr.matvec(v)
    else:
        diag = np.diag(A)
        matvec = lambda v: A @ v

    # 检查对角元素
    if np.any(np.abs(diag) < 1e-14):
        return IterativeSolverResult(
            x, False, 0, float('inf'), [],
            "对角元素接近零，Jacobi 方法不适用"
        )

    diag_inv = 1.0 / diag
    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    residual_history = []

    for iteration in range(maxiter):
        # 计算残差 r = b - A @ x
        r = b - matvec(x)
        r_norm = np.linalg.norm(r)
        residual_history.append(r_norm)

        # 检查收敛
        if r_norm / b_norm < tol:
            return IterativeSolverResult(
                x, True, iteration + 1, r_norm, residual_history,
                f"在 {iteration + 1} 次迭代后收敛"
            )

        # Jacobi 更新：x = x + D^(-1) @ r
        x = x + diag_inv * r

        if callback:
            callback(x)

    return IterativeSolverResult(
        x, False, maxiter, r_norm, residual_history,
        f"达到最大迭代次数 {maxiter}，未收敛"
    )


def gauss_seidel(A: Union[SparseMatrix, np.ndarray],
                 b: np.ndarray,
                 x0: Optional[np.ndarray] = None,
                 tol: float = 1e-10,
                 maxiter: int = 1000,
                 callback: Optional[Callable] = None) -> IterativeSolverResult:
    """
    Gauss-Seidel 迭代法

    Jacobi 的改进，使用已更新的分量立即用于后续计算。

    迭代格式：
    x_i^(k+1) = (b_i - Σ_{j<i} a_ij x_j^(k+1) - Σ_{j>i} a_ij x_j^(k)) / a_ii

    等价于：(D + L) x^(k+1) = b - U x^(k)

    收敛条件：
    - 严格对角占优矩阵：收敛
    - 对称正定矩阵：收敛
    - 收敛速度通常比 Jacobi 快 2 倍

    缺点：
    - 难以并行化（有数据依赖）
    """
    n = len(b)
    x = x0.copy() if x0 is not None else np.zeros(n)

    # 获取矩阵数据
    if isinstance(A, SparseMatrix):
        A_dense = A.toarray()
    else:
        A_dense = A

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    residual_history = []

    for iteration in range(maxiter):
        x_old = x.copy()

        # Gauss-Seidel 更新
        for i in range(n):
            sigma = 0.0
            for j in range(n):
                if j != i:
                    sigma += A_dense[i, j] * x[j]
            x[i] = (b[i] - sigma) / A_dense[i, i]

        # 计算残差
        r = b - A_dense @ x
        r_norm = np.linalg.norm(r)
        residual_history.append(r_norm)

        if r_norm / b_norm < tol:
            return IterativeSolverResult(
                x, True, iteration + 1, r_norm, residual_history,
                f"在 {iteration + 1} 次迭代后收敛"
            )

        if callback:
            callback(x)

    return IterativeSolverResult(
        x, False, maxiter, r_norm, residual_history,
        f"达到最大迭代次数 {maxiter}"
    )


def sor(A: Union[SparseMatrix, np.ndarray],
        b: np.ndarray,
        omega: float = 1.5,
        x0: Optional[np.ndarray] = None,
        tol: float = 1e-10,
        maxiter: int = 1000) -> IterativeSolverResult:
    """
    逐次超松弛法 (Successive Over-Relaxation, SOR)

    Gauss-Seidel 的加速版本，引入松弛因子 ω。

    迭代格式：
    x_i^(k+1) = (1-ω) x_i^(k) + ω/a_ii (b_i - Σ_{j<i} a_ij x_j^(k+1) - Σ_{j>i} a_ij x_j^(k))

    参数选择：
    - ω = 1: 退化为 Gauss-Seidel
    - 0 < ω < 1: 欠松弛（增加稳定性）
    - 1 < ω < 2: 超松弛（加速收敛）
    - ω >= 2: 不收敛

    最优 ω（对于某些矩阵）：
    ω_opt = 2 / (1 + sqrt(1 - ρ(B_J)²))
    其中 ρ(B_J) 是 Jacobi 迭代矩阵的谱半径

    Args:
        omega: 松弛因子 (0 < omega < 2)
    """
    if not 0 < omega < 2:
        raise ValueError("松弛因子必须在 (0, 2) 范围内")

    n = len(b)
    x = x0.copy() if x0 is not None else np.zeros(n)

    if isinstance(A, SparseMatrix):
        A_dense = A.toarray()
    else:
        A_dense = A

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    residual_history = []

    for iteration in range(maxiter):
        for i in range(n):
            sigma = 0.0
            for j in range(n):
                if j != i:
                    sigma += A_dense[i, j] * x[j]
            x_gs = (b[i] - sigma) / A_dense[i, i]
            x[i] = (1 - omega) * x[i] + omega * x_gs

        r = b - A_dense @ x
        r_norm = np.linalg.norm(r)
        residual_history.append(r_norm)

        if r_norm / b_norm < tol:
            return IterativeSolverResult(
                x, True, iteration + 1, r_norm, residual_history,
                f"SOR(ω={omega}) 在 {iteration + 1} 次迭代后收敛"
            )

    return IterativeSolverResult(
        x, False, maxiter, r_norm, residual_history,
        f"达到最大迭代次数 {maxiter}"
    )


# ==================== 第二部分：Krylov 子空间方法 ====================

def cg(A: Union[SparseMatrix, np.ndarray, Callable],
       b: np.ndarray,
       x0: Optional[np.ndarray] = None,
       tol: float = 1e-10,
       maxiter: Optional[int] = None,
       M: Optional[Union[SparseMatrix, np.ndarray, Callable]] = None,
       callback: Optional[Callable] = None) -> IterativeSolverResult:
    """
    共轭梯度法 (Conjugate Gradient, CG)

    求解对称正定线性系统 Ax = b 的最优 Krylov 子空间方法。

    算法原理：
    CG 在 Krylov 子空间 K_k(A, r_0) = span{r_0, A r_0, A² r_0, ..., A^(k-1) r_0}
    中寻找使 ||x - x_k||_A = (x-x_k)^T A (x-x_k) 最小的近似解。

    关键性质：
    - 残差 r_k 相互正交：r_i^T r_j = 0
    - 搜索方向 A-共轭：p_i^T A p_j = 0
    - 精确算术下，n 步收敛

    算法（Hestenes & Stiefel, 1952）：
    r_0 = b - A x_0
    p_0 = r_0
    for k = 0, 1, 2, ...
        α_k = (r_k^T r_k) / (p_k^T A p_k)
        x_{k+1} = x_k + α_k p_k
        r_{k+1} = r_k - α_k A p_k
        β_k = (r_{k+1}^T r_{k+1}) / (r_k^T r_k)
        p_{k+1} = r_{k+1} + β_k p_k

    收敛速度：
    ||e_k||_A / ||e_0||_A ≤ 2 * ((√κ - 1)/(√κ + 1))^k
    其中 κ = λ_max/λ_min 是条件数

    预条件 CG：
    用预条件器 M ≈ A 加速，求解 M^(-1) A x = M^(-1) b

    适用条件：A 必须是对称正定的！

    Args:
        A: 系数矩阵或线性算子
        b: 右端向量
        x0: 初始猜测
        tol: 收敛容差
        maxiter: 最大迭代次数
        M: 预条件器（或其逆的应用）
        callback: 回调函数

    Returns:
        IterativeSolverResult

    Examples:
        >>> # 求解泊松方程离散化后的线性系统
        >>> A = poisson_matrix(100)  # 对称正定
        >>> b = np.ones(100)
        >>> result = cg(A, b, tol=1e-10)
    """
    n = len(b)
    x = x0.copy() if x0 is not None else np.zeros(n)

    if maxiter is None:
        maxiter = n * 10

    # 设置矩阵-向量乘法
    if callable(A):
        matvec = A
    elif isinstance(A, SparseMatrix):
        A_csr = A.tocsr()
        matvec = lambda v: A_csr.matvec(v)
    else:
        matvec = lambda v: A @ v

    # 设置预条件器
    if M is None:
        precond = lambda v: v
    elif callable(M):
        precond = M
    elif isinstance(M, SparseMatrix):
        M_csr = M.tocsr()
        precond = lambda v: np.linalg.solve(M_csr.toarray(), v)
    else:
        precond = lambda v: np.linalg.solve(M, v)

    # 初始化
    r = b - matvec(x)
    z = precond(r)
    p = z.copy()
    rz_old = np.dot(r, z)

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    residual_history = [np.linalg.norm(r)]

    for iteration in range(maxiter):
        Ap = matvec(p)
        pAp = np.dot(p, Ap)

        if pAp <= 0:
            return IterativeSolverResult(
                x, False, iteration, residual_history[-1], residual_history,
                "矩阵不是正定的，CG 失败"
            )

        alpha = rz_old / pAp

        x = x + alpha * p
        r = r - alpha * Ap

        r_norm = np.linalg.norm(r)
        residual_history.append(r_norm)

        if r_norm / b_norm < tol:
            return IterativeSolverResult(
                x, True, iteration + 1, r_norm, residual_history,
                f"CG 在 {iteration + 1} 次迭代后收敛"
            )

        z = precond(r)
        rz_new = np.dot(r, z)
        beta = rz_new / rz_old
        p = z + beta * p
        rz_old = rz_new

        if callback:
            callback(x)

    return IterativeSolverResult(
        x, False, maxiter, residual_history[-1], residual_history,
        f"达到最大迭代次数 {maxiter}"
    )


def gmres(A: Union[SparseMatrix, np.ndarray, Callable],
          b: np.ndarray,
          x0: Optional[np.ndarray] = None,
          tol: float = 1e-10,
          restart: int = 30,
          maxiter: Optional[int] = None,
          M: Optional[Union[SparseMatrix, np.ndarray, Callable]] = None,
          callback: Optional[Callable] = None) -> IterativeSolverResult:
    """
    广义最小残差法 (Generalized Minimal Residual, GMRES)

    求解一般非对称线性系统的 Krylov 子空间方法。

    算法原理：
    在 Krylov 子空间 K_k(A, r_0) 中寻找使 ||b - A x_k||_2 最小的近似解。

    Arnoldi 过程：
    构建 Krylov 子空间的正交基 V_k = [v_1, ..., v_k]
    A V_k = V_{k+1} H̄_k
    其中 H̄_k 是 (k+1)×k 的上 Hessenberg 矩阵

    最小化问题：
    min_y ||β e_1 - H̄_k y||_2
    x_k = x_0 + V_k y_k

    使用 Givens 旋转求解最小二乘问题。

    重启策略：
    为避免存储过多向量，每 restart 步重启一次。
    GMRES(m) 表示重启间隔为 m。

    适用范围：
    - 任意非奇异矩阵
    - 不需要对称性
    - 存储 O(m·n)，计算 O(m²·n)

    参考：
    - Saad & Schultz (1986): "GMRES: A Generalized Minimal Residual Algorithm"

    Args:
        restart: 重启间隔（GMRES(restart)）
    """
    n = len(b)
    x = x0.copy() if x0 is not None else np.zeros(n)

    if maxiter is None:
        maxiter = n

    # 设置矩阵-向量乘法
    if callable(A):
        matvec = A
    elif isinstance(A, SparseMatrix):
        A_csr = A.tocsr()
        matvec = lambda v: A_csr.matvec(v)
    else:
        matvec = lambda v: A @ v

    # 设置预条件器
    if M is None:
        precond = lambda v: v
    elif callable(M):
        precond = M
    elif isinstance(M, SparseMatrix):
        M_dense = M.toarray()
        precond = lambda v: np.linalg.solve(M_dense, v)
    else:
        precond = lambda v: np.linalg.solve(M, v)

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    residual_history = []
    total_iterations = 0

    for outer in range(maxiter // restart + 1):
        # 计算初始残差
        r = precond(b - matvec(x))
        beta = np.linalg.norm(r)
        residual_history.append(beta)

        if beta / b_norm < tol:
            return IterativeSolverResult(
                x, True, total_iterations, beta, residual_history,
                f"GMRES 在 {total_iterations} 次迭代后收敛"
            )

        # Arnoldi 过程的存储
        V = np.zeros((n, restart + 1))
        H = np.zeros((restart + 1, restart))
        V[:, 0] = r / beta

        # Givens 旋转的 cos 和 sin
        cs = np.zeros(restart)
        sn = np.zeros(restart)

        # 右端向量
        g = np.zeros(restart + 1)
        g[0] = beta

        for j in range(min(restart, maxiter - total_iterations)):
            total_iterations += 1

            # Arnoldi 步
            w = precond(matvec(V[:, j]))

            # 正交化（修改的 Gram-Schmidt）
            for i in range(j + 1):
                H[i, j] = np.dot(V[:, i], w)
                w = w - H[i, j] * V[:, i]

            H[j + 1, j] = np.linalg.norm(w)

            if H[j + 1, j] > 1e-14:
                V[:, j + 1] = w / H[j + 1, j]

            # 应用之前的 Givens 旋转到新列
            for i in range(j):
                temp = cs[i] * H[i, j] + sn[i] * H[i + 1, j]
                H[i + 1, j] = -sn[i] * H[i, j] + cs[i] * H[i + 1, j]
                H[i, j] = temp

            # 计算新的 Givens 旋转
            rho = math.sqrt(H[j, j]**2 + H[j + 1, j]**2)
            if rho > 1e-14:
                cs[j] = H[j, j] / rho
                sn[j] = H[j + 1, j] / rho
            else:
                cs[j] = 1.0
                sn[j] = 0.0

            # 应用旋转
            H[j, j] = cs[j] * H[j, j] + sn[j] * H[j + 1, j]
            H[j + 1, j] = 0.0

            g[j + 1] = -sn[j] * g[j]
            g[j] = cs[j] * g[j]

            residual = abs(g[j + 1])
            residual_history.append(residual)

            if residual / b_norm < tol:
                # 回代求解 H[:j+1, :j+1] y = g[:j+1]
                y = np.linalg.solve(H[:j + 1, :j + 1], g[:j + 1])
                x = x + V[:, :j + 1] @ y

                return IterativeSolverResult(
                    x, True, total_iterations, residual, residual_history,
                    f"GMRES 在 {total_iterations} 次迭代后收敛"
                )

            if callback:
                callback(x)

        # 重启前更新 x
        y = np.linalg.solve(H[:restart, :restart], g[:restart])
        x = x + V[:, :restart] @ y

    return IterativeSolverResult(
        x, False, total_iterations, residual_history[-1], residual_history,
        f"达到最大迭代次数 {total_iterations}"
    )


def bicgstab(A: Union[SparseMatrix, np.ndarray, Callable],
             b: np.ndarray,
             x0: Optional[np.ndarray] = None,
             tol: float = 1e-10,
             maxiter: Optional[int] = None,
             M: Optional[Union[SparseMatrix, np.ndarray, Callable]] = None,
             callback: Optional[Callable] = None) -> IterativeSolverResult:
    """
    稳定双共轭梯度法 (Biconjugate Gradient Stabilized, BiCGSTAB)

    求解非对称线性系统，是 BiCG 的稳定版本。

    算法特点：
    - 每次迭代需要 2 次矩阵-向量乘法
    - 不需要存储 Krylov 向量（与 GMRES 不同）
    - 短递归公式
    - 可能出现 breakdown

    算法（van der Vorst, 1992）：
    r_0 = b - A x_0
    r̂_0 = r_0 (或任意满足 r̂_0^T r_0 ≠ 0 的向量)
    ρ_0 = α = ω_0 = 1
    v_0 = p_0 = 0

    for i = 1, 2, ...
        ρ_i = r̂_0^T r_{i-1}
        β = (ρ_i / ρ_{i-1}) * (α / ω_{i-1})
        p_i = r_{i-1} + β(p_{i-1} - ω_{i-1} v_{i-1})
        v_i = A p_i
        α = ρ_i / (r̂_0^T v_i)
        s = r_{i-1} - α v_i
        t = A s
        ω_i = (t^T s) / (t^T t)
        x_i = x_{i-1} + α p_i + ω_i s
        r_i = s - ω_i t

    参考：
    - van der Vorst (1992): "Bi-CGSTAB: A Fast and Smoothly Converging Variant of Bi-CG"
    """
    n = len(b)
    x = x0.copy() if x0 is not None else np.zeros(n)

    if maxiter is None:
        maxiter = n * 2

    # 设置矩阵-向量乘法
    if callable(A):
        matvec = A
    elif isinstance(A, SparseMatrix):
        A_csr = A.tocsr()
        matvec = lambda v: A_csr.matvec(v)
    else:
        matvec = lambda v: A @ v

    # 设置预条件器
    if M is None:
        precond = lambda v: v
    elif callable(M):
        precond = M
    else:
        M_arr = M.toarray() if isinstance(M, SparseMatrix) else M
        precond = lambda v: np.linalg.solve(M_arr, v)

    # 初始化
    r = b - matvec(x)
    r_hat = r.copy()  # 可以选择不同的 r̂

    rho = alpha = omega = 1.0
    v = np.zeros(n)
    p = np.zeros(n)

    b_norm = np.linalg.norm(b)
    if b_norm == 0:
        b_norm = 1.0

    residual_history = [np.linalg.norm(r)]

    for iteration in range(maxiter):
        rho_new = np.dot(r_hat, r)

        if abs(rho_new) < 1e-14:
            return IterativeSolverResult(
                x, False, iteration, residual_history[-1], residual_history,
                "BiCGSTAB breakdown: ρ ≈ 0"
            )

        beta = (rho_new / rho) * (alpha / omega) if iteration > 0 else 0.0
        p = r + beta * (p - omega * v)

        p_hat = precond(p)
        v = matvec(p_hat)

        alpha = rho_new / np.dot(r_hat, v)
        s = r - alpha * v

        s_norm = np.linalg.norm(s)
        if s_norm / b_norm < tol:
            x = x + alpha * p_hat
            residual_history.append(s_norm)
            return IterativeSolverResult(
                x, True, iteration + 1, s_norm, residual_history,
                f"BiCGSTAB 在 {iteration + 1} 次迭代后收敛"
            )

        s_hat = precond(s)
        t = matvec(s_hat)

        omega = np.dot(t, s) / np.dot(t, t) if np.dot(t, t) > 1e-14 else 0.0

        x = x + alpha * p_hat + omega * s_hat
        r = s - omega * t

        r_norm = np.linalg.norm(r)
        residual_history.append(r_norm)

        if r_norm / b_norm < tol:
            return IterativeSolverResult(
                x, True, iteration + 1, r_norm, residual_history,
                f"BiCGSTAB 在 {iteration + 1} 次迭代后收敛"
            )

        if abs(omega) < 1e-14:
            return IterativeSolverResult(
                x, False, iteration, r_norm, residual_history,
                "BiCGSTAB breakdown: ω ≈ 0"
            )

        rho = rho_new

        if callback:
            callback(x)

    return IterativeSolverResult(
        x, False, maxiter, residual_history[-1], residual_history,
        f"达到最大迭代次数 {maxiter}"
    )


# ==================== 第三部分：预条件器 ====================

class Preconditioner:
    """预条件器基类"""

    def apply(self, v: np.ndarray) -> np.ndarray:
        """应用预条件器：返回 M^(-1) @ v"""
        raise NotImplementedError

    def __call__(self, v: np.ndarray) -> np.ndarray:
        return self.apply(v)


class JacobiPreconditioner(Preconditioner):
    """
    Jacobi（对角）预条件器

    M = diag(A)

    最简单的预条件器，适用于对角占优矩阵。
    """

    def __init__(self, A: Union[SparseMatrix, np.ndarray]):
        if isinstance(A, SparseMatrix):
            self.diag_inv = 1.0 / A.tocsr().diagonal()
        else:
            self.diag_inv = 1.0 / np.diag(A)

    def apply(self, v: np.ndarray) -> np.ndarray:
        return self.diag_inv * v


class ILU0Preconditioner(Preconditioner):
    """
    不完全 LU 分解预条件器 ILU(0)

    构建满足以下条件的 L 和 U：
    - L 是单位下三角，U 是上三角
    - L 和 U 的非零模式与 A 相同
    - L @ U ≈ A

    这是最常用的预条件器之一，特别适合稀疏系统。

    算法：
    for i = 1 to n:
        for k = 1 to i-1 where (i,k) in pattern(A):
            a_ik = a_ik / a_kk
            for j = k+1 to n where (i,j) in pattern(A):
                a_ij = a_ij - a_ik * a_kj
    """

    def __init__(self, A: Union[SparseMatrix, np.ndarray]):
        if isinstance(A, SparseMatrix):
            A_dense = A.toarray()
        else:
            A_dense = A.copy()

        n = A_dense.shape[0]
        self.L = np.eye(n)
        self.U = np.zeros((n, n))

        # ILU(0) 分解
        for i in range(n):
            for k in range(i):
                if A_dense[i, k] != 0:
                    self.L[i, k] = A_dense[i, k] / A_dense[k, k]
                    for j in range(k + 1, n):
                        if A_dense[i, j] != 0:
                            A_dense[i, j] -= self.L[i, k] * A_dense[k, j]

            for j in range(i, n):
                if A_dense[i, j] != 0:
                    self.U[i, j] = A_dense[i, j]

    def apply(self, v: np.ndarray) -> np.ndarray:
        # 求解 L @ y = v
        y = np.linalg.solve(self.L, v)
        # 求解 U @ z = y
        z = np.linalg.solve(self.U, y)
        return z


class SSORPreconditioner(Preconditioner):
    """
    对称逐次超松弛预条件器 (SSOR)

    M = (D + ωL) D^(-1) (D + ωU) / (ω(2-ω))

    其中 A = D + L + U，ω 是松弛因子。

    SSOR 预条件器对于对称正定矩阵效果良好。
    """

    def __init__(self, A: Union[SparseMatrix, np.ndarray], omega: float = 1.0):
        if isinstance(A, SparseMatrix):
            self.A = A.toarray()
        else:
            self.A = A.copy()

        self.omega = omega
        n = self.A.shape[0]

        # 分解 A = D + L + U
        self.D = np.diag(np.diag(self.A))
        self.L = np.tril(self.A, -1)
        self.U = np.triu(self.A, 1)

        # 预计算需要的矩阵
        self.D_inv = np.diag(1.0 / np.diag(self.A))
        self.DL = self.D + omega * self.L
        self.DU = self.D + omega * self.U

    def apply(self, v: np.ndarray) -> np.ndarray:
        omega = self.omega
        factor = omega * (2 - omega)

        # 前向扫描
        y = np.linalg.solve(self.DL, v)
        y = self.D @ y

        # 后向扫描
        z = np.linalg.solve(self.DU, y)

        return z * factor
