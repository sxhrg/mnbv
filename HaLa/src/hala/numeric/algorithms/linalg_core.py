"""
HaLa 线性代数核心算法实现

从底层实现矩阵分解、线性方程组求解、特征值计算等算法。

算法参考：
- LAPACK - 线性代数包（Fortran实现）
- BLAS - 基础线性代数子程序
- Golub & Van Loan - "Matrix Computations" 教科书
- Trefethen & Bau - "Numerical Linear Algebra"

实现了以下算法：
- LU分解（带部分主元）- Doolittle算法
- QR分解 - Householder反射 / Givens旋转
- Cholesky分解 - 平方根法
- SVD奇异值分解 - Golub-Kahan双对角化 + QR迭代
- 特征值分解 - QR算法 / 幂迭代
- 线性方程组求解 - Gauss消元 / 迭代法

所有代码完全重写，不依赖scipy.linalg。
"""

import numpy as np
from typing import Tuple, Optional
import math


# ==================== 第一部分：LU分解 ====================

def lu_decomposition(A: np.ndarray) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    LU分解（带部分主元）

    将矩阵A分解为 P·A = L·U
    - P: 置换矩阵
    - L: 单位下三角矩阵
    - U: 上三角矩阵

    算法：Doolittle算法 + 部分主元选择
    参考：Golub & Van Loan, Algorithm 3.4.1

    Args:
        A: m×n 矩阵

    Returns:
        (P, L, U) 三元组

    时间复杂度：O(n³)
    """
    A = np.array(A, dtype=np.float64)
    m, n = A.shape

    # 初始化
    P = np.eye(m)  # 置换矩阵
    L = np.eye(m)  # 下三角矩阵
    U = A.copy()   # 上三角矩阵（工作矩阵）

    for k in range(min(m, n)):
        # 部分主元选择：找第k列中绝对值最大的元素
        pivot_row = k + np.argmax(np.abs(U[k:, k]))

        if abs(U[pivot_row, k]) < 1e-14:
            # 主元太小，矩阵接近奇异
            continue

        # 交换行（如果需要）
        if pivot_row != k:
            # 交换 U 的第 k 行和 pivot_row 行
            U[[k, pivot_row], :] = U[[pivot_row, k], :]

            # 交换 P 的第 k 行和 pivot_row 行
            P[[k, pivot_row], :] = P[[pivot_row, k], :]

            # 交换 L 的第 k 行和 pivot_row 行（仅前k列）
            if k > 0:
                L[[k, pivot_row], :k] = L[[pivot_row, k], :k]

        # Gauss消元：消去第k列下方的元素
        for i in range(k + 1, m):
            # 计算乘数
            L[i, k] = U[i, k] / U[k, k]

            # 更新第i行
            U[i, k:] = U[i, k:] - L[i, k] * U[k, k:]

    return P, L, U


def solve_lu(A: np.ndarray, b: np.ndarray) -> np.ndarray:
    """
    使用LU分解求解线性方程组 Ax = b

    步骤：
    1. LU分解：P·A = L·U
    2. 前向替换：求解 L·y = P·b
    3. 后向替换：求解 U·x = y

    Args:
        A: n×n 系数矩阵
        b: n 维右端向量

    Returns:
        n 维解向量 x

    时间复杂度：O(n³) for decomposition + O(n²) for substitution
    """
    P, L, U = lu_decomposition(A)

    # 应用置换：Pb = P @ b
    Pb = P @ b

    # 前向替换：L·y = Pb
    n = len(b)
    y = np.zeros(n)
    for i in range(n):
        y[i] = Pb[i] - np.dot(L[i, :i], y[:i])
        # L[i,i] = 1，不需要除

    # 后向替换：U·x = y
    x = np.zeros(n)
    for i in range(n - 1, -1, -1):
        x[i] = (y[i] - np.dot(U[i, i+1:], x[i+1:])) / U[i, i]

    return x


# ==================== 第二部分：QR分解 ====================

def qr_householder(A: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """
    QR分解 - Householder反射法

    将矩阵A分解为 A = Q·R
    - Q: m×m 正交矩阵 (Q^T·Q = I)
    - R: m×n 上三角矩阵

    算法：Householder变换
    每次选择Householder矩阵 H = I - 2vv^T，将一列下方元素清零

    参考：
    - Golub & Van Loan, Algorithm 5.1.1
    - Trefethen & Bau, Lecture 10

    Args:
        A: m×n 矩阵 (m >= n)

    Returns:
        (Q, R)

    时间复杂度：O(mn²)
    """
    A = np.array(A, dtype=np.float64)
    m, n = A.shape

    Q = np.eye(m)
    R = A.copy()

    for k in range(min(m - 1, n)):
        # 第k列的子向量
        x = R[k:, k]

        # 计算Householder向量
        # v = x ± ||x||·e₁，选择符号避免相消
        norm_x = np.linalg.norm(x)
        if norm_x < 1e-14:
            continue

        sign = 1 if x[0] >= 0 else -1
        v = x + sign * norm_x * np.eye(len(x))[:, 0]
        v = v / np.linalg.norm(v)

        # Householder矩阵：H = I - 2vv^T
        # 应用到R：R[k:, k:] = H @ R[k:, k:]
        R[k:, k:] = R[k:, k:] - 2 * np.outer(v, v @ R[k:, k:])

        # 应用到Q：Q[:, k:] = Q[:, k:] @ H
        Q[:, k:] = Q[:, k:] - 2 * np.outer(Q[:, k:] @ v, v)

    return Q, R


def qr_givens(A: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """
    QR分解 - Givens旋转法

    使用Givens旋转矩阵逐个消除下三角元素。
    适合稀疏矩阵或需要精确控制的场景。

    Givens旋转矩阵：
        G(i, j, θ) = [  ...         ...        ...      ]
                      [  ...    cos(θ)   ...  -sin(θ)   ]
                      [  ...         ...        ...      ]
                      [  ...    sin(θ)   ...   cos(θ)   ]

    Args:
        A: m×n 矩阵

    Returns:
        (Q, R)
    """
    A = np.array(A, dtype=np.float64)
    m, n = A.shape

    Q = np.eye(m)
    R = A.copy()

    for j in range(n):
        for i in range(m - 1, j, -1):
            # 消除 R[i, j]
            if abs(R[i, j]) < 1e-14:
                continue

            # 计算旋转角度
            a = R[i - 1, j]
            b = R[i, j]
            r = math.sqrt(a**2 + b**2)

            c = a / r  # cos(θ)
            s = -b / r  # sin(θ)

            # 应用Givens旋转到R
            R_temp = R[[i-1, i], :].copy()
            R[i-1, :] = c * R_temp[0, :] - s * R_temp[1, :]
            R[i, :] = s * R_temp[0, :] + c * R_temp[1, :]

            # 应用到Q
            Q_temp = Q[:, [i-1, i]].copy()
            Q[:, i-1] = c * Q_temp[:, 0] - s * Q_temp[:, 1]
            Q[:, i] = s * Q_temp[:, 0] + c * Q_temp[:, 1]

    return Q, R


# ==================== 第三部分：Cholesky分解 ====================

def cholesky_decomposition(A: np.ndarray, lower: bool = True) -> np.ndarray:
    """
    Cholesky分解

    对正定对称矩阵A，分解为：
    - A = L·L^T (lower=True)  或
    - A = U^T·U (lower=False)

    算法：Cholesky-Banachiewicz算法
    参考：Golub & Van Loan, Algorithm 4.2.1

    Args:
        A: n×n 对称正定矩阵
        lower: True返回下三角L，False返回上三角U

    Returns:
        Cholesky因子

    时间复杂度：O(n³/3)，比LU快2倍

    Raises:
        ValueError: 如果矩阵非正定
    """
    A = np.array(A, dtype=np.float64)
    n = A.shape[0]

    L = np.zeros((n, n))

    for i in range(n):
        for j in range(i + 1):
            if i == j:
                # 对角元素
                sum_sq = np.sum(L[i, :j]**2)
                val = A[i, i] - sum_sq

                if val <= 0:
                    raise ValueError(f"矩阵非正定：第{i}个主子式非正")

                L[i, j] = math.sqrt(val)
            else:
                # 非对角元素
                sum_prod = np.dot(L[i, :j], L[j, :j])
                L[i, j] = (A[i, j] - sum_prod) / L[j, j]

    if lower:
        return L
    else:
        return L.T


# ==================== 第四部分：特征值分解 ====================

def power_iteration(A: np.ndarray,
                    max_iter: int = 1000,
                    tol: float = 1e-10) -> Tuple[float, np.ndarray]:
    """
    幂迭代法求最大特征值和对应特征向量

    算法：反复乘以矩阵A，向量会收敛到最大特征值对应的特征向量

    v_{k+1} = A·v_k / ||A·v_k||

    收敛条件：|λ₁| > |λ₂|（最大特征值严格占优）

    Args:
        A: n×n 矩阵
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (最大特征值, 对应特征向量)

    时间复杂度：O(n² · iterations)
    """
    n = A.shape[0]

    # 随机初始向量
    v = np.random.randn(n)
    v = v / np.linalg.norm(v)

    eigenvalue = 0
    for _ in range(max_iter):
        # v_new = A @ v
        v_new = A @ v

        # 归一化
        v_new = v_new / np.linalg.norm(v_new)

        # Rayleigh商估计特征值
        eigenvalue_new = v_new @ (A @ v_new)

        # 检查收敛
        if abs(eigenvalue_new - eigenvalue) < tol:
            break

        eigenvalue = eigenvalue_new
        v = v_new

    return eigenvalue, v


def qr_algorithm(A: np.ndarray,
                 max_iter: int = 1000,
                 tol: float = 1e-10) -> np.ndarray:
    """
    QR算法求全部特征值

    算法：反复进行QR分解和重组

    A₀ = A
    Aₖ = Qₖ·Rₖ         (QR分解)
    Aₖ₊₁ = Rₖ·Qₖ       (重组)

    收敛后，Aₖ收敛到上三角矩阵（对角线为特征值）

    参考：
    - Golub & Van Loan, Algorithm 7.5.1
    - Francis (1961-1962): "The QR Transformation"

    Args:
        A: n×n 矩阵
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        特征值数组（可能是复数）

    时间复杂度：O(n³ · iterations)

    注意：实际LAPACK实现会先做Hessenberg约化，这里是简化版本
    """
    A = np.array(A, dtype=np.float64)
    n = A.shape[0]

    Ak = A.copy()

    for iteration in range(max_iter):
        # QR分解
        Q, R = qr_householder(Ak)

        # 重组
        Ak_new = R @ Q

        # 检查收敛（看是否接近上三角）
        off_diag_norm = np.sum(np.abs(np.tril(Ak_new, -1)))
        if off_diag_norm < tol:
            break

        Ak = Ak_new

    # 提取对角线作为特征值
    eigenvalues = np.diag(Ak)

    return eigenvalues


def qr_algorithm_full(A: np.ndarray,
                      max_iter: int = 1000,
                      tol: float = 1e-10) -> Tuple[np.ndarray, np.ndarray]:
    """
    QR算法求全部特征值和特征向量

    在QR迭代过程中累积正交变换矩阵Q，使得：
    Q^T A Q → T (拟上三角)
    特征向量 = Q 的列

    带Wilkinson位移加速收敛。

    参考：Golub & Van Loan, Algorithm 7.5.2

    Args:
        A: n×n 矩阵
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (eigenvalues, eigenvectors) 特征值数组和特征向量矩阵（列向量）
    """
    A = np.array(A, dtype=np.float64)
    n = A.shape[0]

    Ak = A.copy()
    # 累积的正交变换矩阵
    Q_total = np.eye(n)

    for iteration in range(max_iter):
        # Wilkinson位移：使用右下角2x2子矩阵的特征值中更接近Ak[n-1,n-1]的那个
        if n >= 2:
            a = Ak[-2, -2]
            b = Ak[-2, -1]
            c = Ak[-1, -2]
            d = Ak[-1, -1]
            tr = a + d
            det_val = a * d - b * c
            disc = tr * tr - 4 * det_val
            if disc >= 0:
                sqrt_disc = math.sqrt(disc)
                mu1 = (tr + sqrt_disc) / 2
                mu2 = (tr - sqrt_disc) / 2
                # 选择更接近 Ak[-1,-1] 的特征值作为位移
                shift = mu1 if abs(mu1 - d) < abs(mu2 - d) else mu2
            else:
                shift = d
        else:
            shift = 0.0

        # 带位移的QR分解
        Q, R = qr_householder(Ak - shift * np.eye(n))

        # 重组 + 恢复位移
        Ak = R @ Q + shift * np.eye(n)

        # 累积变换
        Q_total = Q_total @ Q

        # 检查收敛（下三角元素是否足够小）
        off_diag_norm = np.sum(np.abs(np.tril(Ak, -1)))
        if off_diag_norm < tol:
            break

    eigenvalues = np.diag(Ak)
    eigenvectors = Q_total

    return eigenvalues, eigenvectors


def inverse_iteration(A: np.ndarray,
                      eigenvalue: float,
                      max_iter: int = 100,
                      tol: float = 1e-12) -> np.ndarray:
    """
    反向迭代法求给定特征值对应的特征向量

    对 (A - σI) 求逆并迭代，收敛到最接近σ的特征值对应的特征向量。

    参考：Golub & Van Loan, Algorithm 7.6.1

    Args:
        A: n×n 矩阵
        eigenvalue: 目标特征值（近似值）
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        归一化的特征向量
    """
    n = A.shape[0]

    # 构造 (A - σI)，加微小扰动避免精确奇异
    sigma = eigenvalue
    M = A - sigma * np.eye(n)

    # 如果M接近奇异，加微小扰动
    if abs(determinant(M)) < 1e-14:
        M = M + 1e-10 * np.eye(n)

    # LU分解
    P, L, U = lu_decomposition(M)

    # 随机初始向量
    v = np.ones(n) / math.sqrt(n)

    for _ in range(max_iter):
        # 求解 (A - σI) v_new = v
        Pv = P @ v
        # 前向替换 L y = Pv
        y = np.zeros(n)
        for i in range(n):
            y[i] = Pv[i] - np.dot(L[i, :i], y[:i])

        # 后向替换 U v_new = y
        v_new = np.zeros(n)
        for i in range(n - 1, -1, -1):
            if abs(U[i, i]) < 1e-15:
                v_new[i] = 1.0
            else:
                v_new[i] = (y[i] - np.dot(U[i, i+1:], v_new[i+1:])) / U[i, i]

        # 归一化
        norm_v = np.linalg.norm(v_new)
        if norm_v < 1e-15:
            break
        v_new = v_new / norm_v

        # 检查收敛
        if np.linalg.norm(np.abs(v_new) - np.abs(v)) < tol:
            break

        v = v_new

    return v_new


# ==================== 第五部分：SVD奇异值分解 ====================

def svd_jacobi(A: np.ndarray,
               max_iter: int = 100,
               tol: float = 1e-10) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    SVD奇异值分解 - Jacobi方法

    将矩阵A分解为 A = U·Σ·V^T
    - U: m×m 左奇异向量
    - Σ: m×n 对角矩阵（奇异值）
    - V: n×n 右奇异向量

    算法：Two-sided Jacobi方法
    通过Jacobi旋转逐步对角化 A^T·A

    这是简化实现，实际LAPACK使用Golub-Kahan双对角化 + QR迭代

    Args:
        A: m×n 矩阵

    Returns:
        (U, S, Vt) 其中S是奇异值向量

    时间复杂度：O(mn² · iterations)
    """
    A = np.array(A, dtype=np.float64)
    m, n = A.shape

    # 计算 A^T @ A
    ATA = A.T @ A

    # 对 A^T·A 做特征值分解得到 V
    # 使用QR算法
    V = np.eye(n)
    B = ATA.copy()

    for iteration in range(max_iter):
        # Jacobi扫描
        changed = False
        for i in range(n):
            for j in range(i + 1, n):
                # 检查是否需要旋转
                if abs(B[i, j]) < tol:
                    continue

                changed = True

                # 计算Jacobi旋转角度
                tau = (B[j, j] - B[i, i]) / (2 * B[i, j])
                if tau >= 0:
                    t = 1 / (tau + math.sqrt(1 + tau**2))
                else:
                    t = -1 / (-tau + math.sqrt(1 + tau**2))

                c = 1 / math.sqrt(1 + t**2)
                s = t * c

                # 应用旋转到 B
                B_temp = B[[i, j], :].copy()
                B[i, :] = c * B_temp[0, :] - s * B_temp[1, :]
                B[j, :] = s * B_temp[0, :] + c * B_temp[1, :]

                B_temp = B[:, [i, j]].copy()
                B[:, i] = c * B_temp[:, 0] - s * B_temp[:, 1]
                B[:, j] = s * B_temp[:, 0] + c * B_temp[:, 1]

                # 应用到 V
                V_temp = V[:, [i, j]].copy()
                V[:, i] = c * V_temp[:, 0] - s * V_temp[:, 1]
                V[:, j] = s * V_temp[:, 0] + c * V_temp[:, 1]

        if not changed:
            break

    # 提取特征值（奇异值的平方）
    eigenvalues = np.diag(B)

    # 奇异值 = sqrt(eigenvalues)
    singular_values = np.sqrt(np.maximum(eigenvalues, 0))

    # 排序（降序）
    idx = np.argsort(singular_values)[::-1]
    singular_values = singular_values[idx]
    V = V[:, idx]

    # 计算 U = A @ V @ Σ^(-1)
    U = np.zeros((m, n))
    for i in range(min(m, n)):
        if singular_values[i] > 1e-14:
            U[:, i] = A @ V[:, i] / singular_values[i]

    # 如果 m > n，扩充 U
    if m > n:
        # 用QR分解扩充
        Q, _ = qr_householder(U)
        U = Q

    return U, singular_values, V.T


# ==================== 第六部分：矩阵求逆 ====================

def matrix_inverse(A: np.ndarray) -> np.ndarray:
    """
    矩阵求逆

    使用LU分解求逆：
    A^(-1) = (P·L·U)^(-1) = U^(-1)·L^(-1)·P^T

    Args:
        A: n×n 可逆矩阵

    Returns:
        A的逆矩阵

    时间复杂度：O(n³)
    """
    n = A.shape[0]
    P, L, U = lu_decomposition(A)

    # 求解 n 个线性方程组 A·X[:,i] = e_i
    inv_A = np.zeros((n, n))
    for i in range(n):
        e_i = np.zeros(n)
        e_i[i] = 1.0
        inv_A[:, i] = solve_lu(A, e_i)

    return inv_A


# ==================== 第七部分：行列式 ====================

def determinant(A: np.ndarray) -> float:
    """
    计算行列式

    使用LU分解：
    det(A) = det(P)·det(L)·det(U)
           = (-1)^(置换次数) · 1 · ∏U[i,i]

    Args:
        A: n×n 矩阵

    Returns:
        行列式值

    时间复杂度：O(n³)
    """
    P, L, U = lu_decomposition(A)

    # det(U) = 对角线元素之积
    det_U = np.prod(np.diag(U))

    # det(P) = (-1)^(置换次数)
    # 统计置换次数
    n = P.shape[0]
    perm = np.argmax(P, axis=1)
    inversions = 0
    for i in range(n):
        for j in range(i + 1, n):
            if perm[i] > perm[j]:
                inversions += 1

    det_P = (-1) ** inversions

    return det_P * det_U
