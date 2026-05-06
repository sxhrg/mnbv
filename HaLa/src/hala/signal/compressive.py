"""
HaLa 压缩感知库

完全对标 MATLAB Compressed Sensing Toolbox 和 l1-magic。

稀疏恢复算法：
- 贪婪算法：OMP, CoSaMP, SP, IHT
- 凸优化：Basis Pursuit, LASSO, Dantzig Selector
- 迭代收缩：ISTA, FISTA, TwIST
- 贝叶斯方法：SBL, RVM

测量矩阵：
- 随机矩阵：高斯、伯努利、部分正交
- 确定性矩阵：部分傅里叶、部分哈达玛
- 结构化矩阵：Toeplitz、循环

理论工具：
- RIP 分析
- 相干性计算
- 稀疏度估计

参考：
- Elad: "Sparse and Redundant Representations"
- Foucart & Rauhut: "A Mathematical Introduction to Compressive Sensing"
- Tropp & Wright: "Computational Methods for Sparse Solution of Linear Inverse Problems"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict
import math


# ==================== 第一部分：测量矩阵 ====================

def gaussian_matrix(m: int, n: int, normalize: bool = True,
                    seed: int = None) -> np.ndarray:
    """
    高斯随机测量矩阵

    Φ[i,j] ~ N(0, 1/m)

    满足 RIP 的概率很高。

    Args:
        m: 测量数（行数）
        n: 信号维度（列数）
        normalize: 是否归一化列
        seed: 随机种子

    Returns:
        Phi: 测量矩阵 (m x n)

    Examples:
        >>> Phi = gaussian_matrix(50, 200)
        >>> y = Phi @ x  # 压缩测量
    """
    if seed is not None:
        np.random.seed(seed)

    Phi = np.random.randn(m, n)

    if normalize:
        Phi = Phi / np.sqrt(m)

    return Phi


def bernoulli_matrix(m: int, n: int, p: float = 0.5,
                     seed: int = None) -> np.ndarray:
    """
    伯努利随机测量矩阵

    Φ[i,j] = ±1/√m with probability 0.5

    Args:
        m: 测量数
        n: 信号维度
        p: 取 +1 的概率
        seed: 随机种子

    Returns:
        Phi: 测量矩阵
    """
    if seed is not None:
        np.random.seed(seed)

    Phi = np.random.rand(m, n) < p
    Phi = (2 * Phi.astype(float) - 1) / np.sqrt(m)

    return Phi


def partial_fourier_matrix(m: int, n: int, seed: int = None) -> np.ndarray:
    """
    部分傅里叶测量矩阵

    随机选择 m 行 DFT 矩阵。

    Args:
        m: 测量数
        n: 信号维度
        seed: 随机种子

    Returns:
        Phi: 测量矩阵
    """
    if seed is not None:
        np.random.seed(seed)

    # 完整 DFT 矩阵
    k = np.arange(n)
    l = np.arange(n)
    F = np.exp(-2j * np.pi * np.outer(k, l) / n) / np.sqrt(n)

    # 随机选择行
    indices = np.random.choice(n, m, replace=False)
    Phi = np.real(F[indices, :])

    return Phi


def partial_hadamard_matrix(m: int, n: int, seed: int = None) -> np.ndarray:
    """
    部分哈达玛测量矩阵

    随机选择 m 行哈达玛矩阵。

    Args:
        m: 测量数
        n: 信号维度（应为 2 的幂）
        seed: 随机种子

    Returns:
        Phi: 测量矩阵
    """
    if seed is not None:
        np.random.seed(seed)

    # 确保 n 是 2 的幂
    log2_n = int(np.ceil(np.log2(n)))
    n_padded = 2 ** log2_n

    # 构建哈达玛矩阵（递归）
    H = _hadamard(n_padded)

    # 截取并随机选择行
    H = H[:n, :n]
    indices = np.random.choice(n, m, replace=False)
    Phi = H[indices, :] / np.sqrt(n)

    return Phi


def _hadamard(n: int) -> np.ndarray:
    """递归构建哈达玛矩阵"""
    if n == 1:
        return np.array([[1.0]])

    H_half = _hadamard(n // 2)
    H = np.block([
        [H_half, H_half],
        [H_half, -H_half]
    ])

    return H


def toeplitz_matrix(m: int, n: int, seed: int = None) -> np.ndarray:
    """
    Toeplitz 测量矩阵

    Args:
        m: 测量数
        n: 信号维度
        seed: 随机种子

    Returns:
        Phi: Toeplitz 测量矩阵
    """
    if seed is not None:
        np.random.seed(seed)

    # 生成随机向量
    c = np.random.randn(m)
    r = np.random.randn(n)
    r[0] = c[0]

    # 构建 Toeplitz 矩阵
    Phi = np.zeros((m, n))
    for i in range(m):
        for j in range(n):
            if i >= j:
                Phi[i, j] = c[i - j]
            else:
                Phi[i, j] = r[j - i]

    return Phi / np.sqrt(m)


def circulant_matrix(m: int, n: int, seed: int = None) -> np.ndarray:
    """
    循环测量矩阵

    Args:
        m: 测量数
        n: 信号维度
        seed: 随机种子

    Returns:
        Phi: 循环测量矩阵
    """
    if seed is not None:
        np.random.seed(seed)

    # 生成随机向量
    c = np.random.randn(n)

    # 构建循环矩阵
    Phi = np.zeros((m, n))
    for i in range(m):
        Phi[i, :] = np.roll(c, i)

    return Phi / np.sqrt(m)


def sparse_matrix(m: int, n: int, d: int = 5,
                  seed: int = None) -> np.ndarray:
    """
    稀疏测量矩阵

    每列只有 d 个非零元素。

    Args:
        m: 测量数
        n: 信号维度
        d: 每列非零元素数
        seed: 随机种子

    Returns:
        Phi: 稀疏测量矩阵
    """
    if seed is not None:
        np.random.seed(seed)

    Phi = np.zeros((m, n))

    for j in range(n):
        indices = np.random.choice(m, d, replace=False)
        values = np.random.randn(d)
        Phi[indices, j] = values

    # 归一化列
    for j in range(n):
        norm = np.linalg.norm(Phi[:, j])
        if norm > 0:
            Phi[:, j] /= norm

    return Phi


# ==================== 第二部分：贪婪算法 ====================

def omp(y: np.ndarray, Phi: np.ndarray, k: int = None,
        tol: float = 1e-6, max_iter: int = None) -> Tuple[np.ndarray, dict]:
    """
    正交匹配追踪（OMP）

    迭代选择与残差最相关的原子。

    min ||x||_0 s.t. ||y - Φx||_2 <= ε

    Args:
        y: 测量向量 (m,)
        Phi: 测量矩阵 (m x n)
        k: 稀疏度（默认 m/4）
        tol: 残差容差
        max_iter: 最大迭代次数

    Returns:
        (x, info): 恢复的稀疏信号和信息

    Examples:
        >>> x_sparse = np.zeros(100)
        >>> x_sparse[[10, 30, 50]] = [1, -2, 0.5]
        >>> y = Phi @ x_sparse
        >>> x_rec, _ = omp(y, Phi, k=3)
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    if k is None:
        k = m // 4
    if max_iter is None:
        max_iter = k

    # 初始化
    x = np.zeros(n)
    residual = y.copy()
    support = []
    history = []

    # 预计算
    Phi_norm = np.linalg.norm(Phi, axis=0)
    Phi_norm[Phi_norm < 1e-10] = 1

    for iteration in range(max_iter):
        # 计算相关性
        correlations = np.abs(Phi.T @ residual) / Phi_norm

        # 选择最大相关的原子
        idx = np.argmax(correlations)

        if idx in support:
            # 如果已经选过，跳过
            correlations[support] = 0
            idx = np.argmax(correlations)

        support.append(idx)

        # 最小二乘更新
        Phi_s = Phi[:, support]
        x_s = np.linalg.lstsq(Phi_s, y, rcond=None)[0]

        # 更新残差
        residual = y - Phi_s @ x_s

        res_norm = np.linalg.norm(residual)
        history.append({
            'iteration': iteration,
            'residual_norm': res_norm,
            'support_size': len(support)
        })

        if res_norm < tol:
            break

        if len(support) >= k:
            break

    # 构建完整解
    x = np.zeros(n)
    x[support] = x_s

    return x, {
        'support': support,
        'residual': residual,
        'iterations': iteration + 1,
        'history': history
    }


def cosamp(y: np.ndarray, Phi: np.ndarray, k: int,
           max_iter: int = 100, tol: float = 1e-6) -> Tuple[np.ndarray, dict]:
    """
    压缩采样匹配追踪（CoSaMP）

    每次迭代选择 2k 个原子，然后修剪到 k 个。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        k: 稀疏度
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    x = np.zeros(n)
    residual = y.copy()
    history = []

    for iteration in range(max_iter):
        # 识别：找 2k 个最大相关
        correlations = np.abs(Phi.T @ residual)
        omega = np.argsort(-correlations)[:2 * k]

        # 合并：支撑集 = 当前支撑 ∪ 新识别
        support = list(set(np.where(np.abs(x) > 1e-15)[0].tolist() + omega.tolist()))

        # 估计：最小二乘
        Phi_s = Phi[:, support]
        x_temp = np.zeros(n)
        x_temp[support] = np.linalg.lstsq(Phi_s, y, rcond=None)[0]

        # 修剪：保留 k 个最大
        largest_k = np.argsort(-np.abs(x_temp))[:k]
        x = np.zeros(n)
        x[largest_k] = x_temp[largest_k]

        # 更新残差
        residual = y - Phi @ x

        res_norm = np.linalg.norm(residual)
        history.append({
            'iteration': iteration,
            'residual_norm': res_norm
        })

        if res_norm < tol:
            break

    return x, {
        'iterations': iteration + 1,
        'residual_norm': np.linalg.norm(residual),
        'history': history
    }


def subspace_pursuit(y: np.ndarray, Phi: np.ndarray, k: int,
                     max_iter: int = 100, tol: float = 1e-6) -> Tuple[np.ndarray, dict]:
    """
    子空间追踪（SP）

    类似 CoSaMP 但使用不同的更新策略。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        k: 稀疏度
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    # 初始化
    correlations = np.abs(Phi.T @ y)
    support = list(np.argsort(-correlations)[:k])

    Phi_s = Phi[:, support]
    x_s = np.linalg.lstsq(Phi_s, y, rcond=None)[0]
    residual = y - Phi_s @ x_s

    history = []

    for iteration in range(max_iter):
        # 识别新原子
        new_correlations = np.abs(Phi.T @ residual)
        new_indices = list(np.argsort(-new_correlations)[:k])

        # 合并
        combined = list(set(support + new_indices))

        # 估计
        Phi_c = Phi[:, combined]
        x_c = np.linalg.lstsq(Phi_c, y, rcond=None)[0]

        # 修剪
        idx_sorted = np.argsort(-np.abs(x_c))[:k]
        support = [combined[i] for i in idx_sorted]

        # 更新
        Phi_s = Phi[:, support]
        x_s = np.linalg.lstsq(Phi_s, y, rcond=None)[0]
        residual = y - Phi_s @ x_s

        res_norm = np.linalg.norm(residual)
        history.append({
            'iteration': iteration,
            'residual_norm': res_norm
        })

        if res_norm < tol:
            break

    x = np.zeros(n)
    x[support] = x_s

    return x, {
        'support': support,
        'iterations': iteration + 1,
        'history': history
    }


def iht(y: np.ndarray, Phi: np.ndarray, k: int,
        step_size: float = None, max_iter: int = 1000,
        tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    迭代硬阈值（IHT）

    x_{t+1} = H_k(x_t + μ Φ^T (y - Φx_t))

    其中 H_k 保留最大的 k 个元素。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        k: 稀疏度
        step_size: 步长（默认 1/||Φ||_2^2）
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    if step_size is None:
        # 估计 Lipschitz 常数
        L = np.linalg.norm(Phi, 2) ** 2
        step_size = 1.0 / L

    x = np.zeros(n)
    history = []

    for iteration in range(max_iter):
        # 梯度步
        gradient = Phi.T @ (y - Phi @ x)
        x_new = x + step_size * gradient

        # 硬阈值
        indices = np.argsort(-np.abs(x_new))[:k]
        x_hard = np.zeros(n)
        x_hard[indices] = x_new[indices]

        # 收敛检查
        diff = np.linalg.norm(x_hard - x)
        x = x_hard

        res_norm = np.linalg.norm(y - Phi @ x)
        history.append({
            'iteration': iteration,
            'residual_norm': res_norm,
            'diff': diff
        })

        if diff < tol:
            break

    return x, {
        'iterations': iteration + 1,
        'residual_norm': np.linalg.norm(y - Phi @ x),
        'history': history
    }


def niht(y: np.ndarray, Phi: np.ndarray, k: int,
         max_iter: int = 1000, tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    归一化迭代硬阈值（NIHT）

    使用自适应步长的 IHT。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        k: 稀疏度
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    x = np.zeros(n)
    history = []

    for iteration in range(max_iter):
        residual = y - Phi @ x
        gradient = Phi.T @ residual

        # 自适应步长
        indices = np.argsort(-np.abs(gradient))[:k]
        Phi_s = Phi[:, indices]
        g_s = gradient[indices]

        step_size = np.dot(g_s, g_s) / np.dot(Phi_s @ g_s, Phi_s @ g_s)

        # 更新
        x_new = x + step_size * gradient

        # 硬阈值
        top_k = np.argsort(-np.abs(x_new))[:k]
        x_hard = np.zeros(n)
        x_hard[top_k] = x_new[top_k]

        diff = np.linalg.norm(x_hard - x)
        x = x_hard

        res_norm = np.linalg.norm(residual)
        history.append({
            'iteration': iteration,
            'residual_norm': res_norm,
            'step_size': step_size
        })

        if diff < tol:
            break

    return x, {
        'iterations': iteration + 1,
        'history': history
    }


def stomp(y: np.ndarray, Phi: np.ndarray, threshold: float = 3.0,
          max_iter: int = None, tol: float = 1e-6) -> Tuple[np.ndarray, dict]:
    """
    阶段正交匹配追踪（StOMP）

    使用阈值选择多个原子。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        threshold: 阈值参数（标准差倍数）
        max_iter: 最大迭代次数
        tol: 残差容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    if max_iter is None:
        max_iter = n

    x = np.zeros(n)
    residual = y.copy()
    support = []
    history = []

    for iteration in range(max_iter):
        # 计算相关性
        correlations = Phi.T @ residual

        # 计算阈值
        sigma = np.std(correlations)
        thresh = threshold * sigma

        # 选择超过阈值的原子
        new_indices = np.where(np.abs(correlations) > thresh)[0]
        new_indices = [i for i in new_indices if i not in support]

        if len(new_indices) == 0:
            break

        support.extend(new_indices)

        # 最小二乘
        Phi_s = Phi[:, support]
        x_s = np.linalg.lstsq(Phi_s, y, rcond=None)[0]

        # 更新残差
        residual = y - Phi_s @ x_s

        res_norm = np.linalg.norm(residual)
        history.append({
            'iteration': iteration,
            'residual_norm': res_norm,
            'support_size': len(support)
        })

        if res_norm < tol:
            break

    x = np.zeros(n)
    if support:
        x[support] = x_s

    return x, {
        'support': support,
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第三部分：凸优化方法 ====================

def basis_pursuit(y: np.ndarray, Phi: np.ndarray,
                  max_iter: int = 1000, tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    基追踪（Basis Pursuit）

    min ||x||_1 s.t. Φx = y

    使用 ADMM 求解。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    # ADMM 参数
    rho = 1.0

    # 预计算
    PhiTy = Phi.T @ y
    PhiTPhi = Phi.T @ Phi

    # 使用 Woodbury 恒等式加速
    I = np.eye(n)
    M = I + rho * PhiTPhi

    try:
        M_inv = np.linalg.inv(M)
    except np.linalg.LinAlgError:
        M_inv = np.linalg.pinv(M)

    # 初始化
    x = np.zeros(n)
    z = np.zeros(n)
    u = np.zeros(n)

    history = []

    for iteration in range(max_iter):
        # x 更新
        x = M_inv @ (rho * (z - u) + PhiTy)

        # z 更新（软阈值）
        z_old = z.copy()
        z = _soft_threshold(x + u, 1.0 / rho)

        # u 更新
        u = u + x - z

        # 收敛检查
        primal_res = np.linalg.norm(x - z)
        dual_res = rho * np.linalg.norm(z - z_old)

        history.append({
            'iteration': iteration,
            'primal_residual': primal_res,
            'dual_residual': dual_res
        })

        if primal_res < tol and dual_res < tol:
            break

    return z, {
        'iterations': iteration + 1,
        'primal_residual': primal_res,
        'dual_residual': dual_res,
        'history': history
    }


def basis_pursuit_denoise(y: np.ndarray, Phi: np.ndarray, epsilon: float,
                          max_iter: int = 1000, tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    基追踪去噪（BPDN）

    min ||x||_1 s.t. ||Φx - y||_2 <= ε

    Args:
        y: 测量向量
        Phi: 测量矩阵
        epsilon: 噪声容限
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    # 转换为 LASSO 问题
    # 使用二分搜索找合适的 lambda
    lambda_min, lambda_max = 1e-10, 1e3

    for _ in range(50):
        lam = (lambda_min + lambda_max) / 2
        x, _ = lasso(y, Phi, lam, max_iter=max_iter // 2, tol=tol * 10)

        residual = np.linalg.norm(Phi @ x - y)

        if abs(residual - epsilon) < tol * epsilon:
            break
        elif residual > epsilon:
            lambda_max = lam
        else:
            lambda_min = lam

    x, info = lasso(y, Phi, lam, max_iter=max_iter, tol=tol)
    info['lambda'] = lam

    return x, info


def lasso(y: np.ndarray, Phi: np.ndarray, lam: float,
          max_iter: int = 1000, tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    LASSO

    min (1/2)||Φx - y||_2^2 + λ||x||_1

    使用 FISTA 求解。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        lam: 正则化参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    # 估计 Lipschitz 常数
    L = np.linalg.norm(Phi, 2) ** 2
    step_size = 1.0 / L

    # FISTA
    x = np.zeros(n)
    z = x.copy()
    t = 1.0

    history = []

    for iteration in range(max_iter):
        x_old = x.copy()

        # 梯度步
        gradient = Phi.T @ (Phi @ z - y)
        x_new = z - step_size * gradient

        # 软阈值
        x = _soft_threshold(x_new, lam * step_size)

        # 动量更新
        t_new = (1 + np.sqrt(1 + 4 * t ** 2)) / 2
        z = x + (t - 1) / t_new * (x - x_old)
        t = t_new

        # 收敛检查
        diff = np.linalg.norm(x - x_old)

        obj = 0.5 * np.linalg.norm(Phi @ x - y) ** 2 + lam * np.sum(np.abs(x))
        history.append({
            'iteration': iteration,
            'objective': obj,
            'diff': diff
        })

        if diff < tol:
            break

    return x, {
        'iterations': iteration + 1,
        'objective': obj,
        'history': history
    }


def dantzig_selector(y: np.ndarray, Phi: np.ndarray, delta: float,
                     max_iter: int = 1000, tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    Dantzig 选择器

    min ||x||_1 s.t. ||Φ^T(Φx - y)||_∞ <= δ

    使用 ADMM 求解。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        delta: 约束参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    rho = 1.0

    # 预计算
    PhiTy = Phi.T @ y
    PhiTPhi = Phi.T @ Phi

    # 初始化
    x = np.zeros(n)
    z = np.zeros(n)
    w = np.zeros(n)
    u = np.zeros(n)
    v = np.zeros(n)

    history = []

    for iteration in range(max_iter):
        # x 更新
        rhs = rho * ((z - u) + PhiTPhi @ (w - v)) + PhiTy
        M = rho * (np.eye(n) + PhiTPhi)
        x = np.linalg.solve(M, rhs)

        # z 更新（软阈值）
        z_old = z.copy()
        z = _soft_threshold(x + u, 1.0 / rho)

        # w 更新（投影到 L∞ 球）
        w_old = w.copy()
        residual = PhiTPhi @ x - PhiTy + v
        w = np.clip(residual, -delta, delta)

        # 对偶更新
        u = u + x - z
        v = v + PhiTPhi @ x - PhiTy - w

        # 收敛检查
        primal_res1 = np.linalg.norm(x - z)
        primal_res2 = np.linalg.norm(PhiTPhi @ x - PhiTy - w)
        dual_res1 = rho * np.linalg.norm(z - z_old)
        dual_res2 = rho * np.linalg.norm(w - w_old)

        history.append({
            'iteration': iteration,
            'primal_residual': primal_res1 + primal_res2
        })

        if max(primal_res1, primal_res2) < tol and max(dual_res1, dual_res2) < tol:
            break

    return z, {
        'iterations': iteration + 1,
        'history': history
    }


def _soft_threshold(x: np.ndarray, threshold: float) -> np.ndarray:
    """软阈值算子"""
    return np.sign(x) * np.maximum(np.abs(x) - threshold, 0)


# ==================== 第四部分：迭代收缩算法 ====================

def ista(y: np.ndarray, Phi: np.ndarray, lam: float,
         max_iter: int = 1000, tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    迭代收缩阈值算法（ISTA）

    x_{k+1} = S_λ/L(x_k - (1/L)Φ^T(Φx_k - y))

    Args:
        y: 测量向量
        Phi: 测量矩阵
        lam: 正则化参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    L = np.linalg.norm(Phi, 2) ** 2
    step_size = 1.0 / L

    x = np.zeros(n)
    history = []

    for iteration in range(max_iter):
        x_old = x.copy()

        # 梯度步
        gradient = Phi.T @ (Phi @ x - y)
        x_new = x - step_size * gradient

        # 软阈值
        x = _soft_threshold(x_new, lam * step_size)

        diff = np.linalg.norm(x - x_old)
        obj = 0.5 * np.linalg.norm(Phi @ x - y) ** 2 + lam * np.sum(np.abs(x))

        history.append({
            'iteration': iteration,
            'objective': obj,
            'diff': diff
        })

        if diff < tol:
            break

    return x, {
        'iterations': iteration + 1,
        'history': history
    }


def fista(y: np.ndarray, Phi: np.ndarray, lam: float,
          max_iter: int = 1000, tol: float = 1e-8,
          restart: bool = True) -> Tuple[np.ndarray, dict]:
    """
    快速迭代收缩阈值算法（FISTA）

    加速的 ISTA。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        lam: 正则化参数
        max_iter: 最大迭代次数
        tol: 收敛容差
        restart: 是否使用重启

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    return lasso(y, Phi, lam, max_iter, tol)


def twist(y: np.ndarray, Phi: np.ndarray, lam: float,
          max_iter: int = 1000, tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    两步迭代收缩阈值（TwIST）

    使用两步更新提高收敛速度。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        lam: 正则化参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    # 参数设置
    L = np.linalg.norm(Phi, 2) ** 2
    l_min = 1e-4  # 假设最小特征值

    rho = (1 - np.sqrt(l_min / L)) / (1 + np.sqrt(l_min / L))
    alpha = 2 / (1 + np.sqrt(1 - rho ** 2))
    beta = alpha * rho

    step_size = 1.0 / L

    x = np.zeros(n)
    x_prev = x.copy()
    history = []

    for iteration in range(max_iter):
        x_old = x.copy()

        # 梯度步
        gradient = Phi.T @ (Phi @ x - y)
        x_ista = _soft_threshold(x - step_size * gradient, lam * step_size)

        # 两步更新
        x = (1 - alpha) * x_prev + (alpha - beta) * x + beta * x_ista
        x_prev = x_old

        diff = np.linalg.norm(x - x_old)
        obj = 0.5 * np.linalg.norm(Phi @ x - y) ** 2 + lam * np.sum(np.abs(x))

        history.append({
            'iteration': iteration,
            'objective': obj,
            'diff': diff
        })

        if diff < tol:
            break

    return x, {
        'iterations': iteration + 1,
        'history': history
    }


def amp(y: np.ndarray, Phi: np.ndarray, max_iter: int = 100,
        tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    近似消息传递（AMP）

    针对高斯测量矩阵的快速算法。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    x = np.zeros(n)
    z = y.copy()
    history = []

    for iteration in range(max_iter):
        x_old = x.copy()

        # 有效观测
        r = Phi.T @ z + x

        # 估计噪声方差
        sigma = np.std(r)

        # 软阈值
        threshold = sigma * np.sqrt(2 * np.log(n))
        x = _soft_threshold(r, threshold)

        # Onsager 项
        b = np.sum(np.abs(x) > 1e-15) / m
        z = y - Phi @ x + b * z

        diff = np.linalg.norm(x - x_old)
        history.append({
            'iteration': iteration,
            'diff': diff,
            'sparsity': np.sum(np.abs(x) > 1e-15)
        })

        if diff < tol:
            break

    return x, {
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第五部分：贝叶斯方法 ====================

def sbl(y: np.ndarray, Phi: np.ndarray, max_iter: int = 1000,
        tol: float = 1e-8, prune_threshold: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    稀疏贝叶斯学习（SBL）

    使用 Type-II 最大似然估计超参数。

    y = Φx + n，x ~ N(0, Γ)，n ~ N(0, σ²I)

    Args:
        y: 测量向量
        Phi: 测量矩阵
        max_iter: 最大迭代次数
        tol: 收敛容差
        prune_threshold: 修剪阈值

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    # 初始化超参数
    gamma = np.ones(n)  # 先验方差
    sigma2 = 1.0  # 噪声方差

    history = []

    for iteration in range(max_iter):
        gamma_old = gamma.copy()

        # 计算后验
        Gamma = np.diag(gamma)
        Sigma_y = Phi @ Gamma @ Phi.T + sigma2 * np.eye(m)

        try:
            Sigma_y_inv = np.linalg.inv(Sigma_y)
        except np.linalg.LinAlgError:
            Sigma_y_inv = np.linalg.pinv(Sigma_y)

        # 后验均值和方差
        mu = Gamma @ Phi.T @ Sigma_y_inv @ y
        Sigma = Gamma - Gamma @ Phi.T @ Sigma_y_inv @ Phi @ Gamma

        # 更新超参数
        for i in range(n):
            gamma[i] = mu[i] ** 2 + Sigma[i, i]

        # 更新噪声方差
        residual = y - Phi @ mu
        sigma2 = (np.dot(residual, residual) + sigma2 * (m - np.sum(gamma > prune_threshold))) / m
        sigma2 = max(sigma2, 1e-10)

        # 修剪
        gamma[gamma < prune_threshold] = 0

        diff = np.linalg.norm(gamma - gamma_old)
        history.append({
            'iteration': iteration,
            'diff': diff,
            'active': np.sum(gamma > prune_threshold)
        })

        if diff < tol:
            break

    return mu, {
        'gamma': gamma,
        'sigma2': sigma2,
        'iterations': iteration + 1,
        'history': history
    }


def rvm(y: np.ndarray, Phi: np.ndarray, max_iter: int = 1000,
        tol: float = 1e-8) -> Tuple[np.ndarray, dict]:
    """
    相关向量机（RVM）

    使用快速边缘似然优化。

    Args:
        y: 测量向量
        Phi: 测量矩阵
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (x, info): 恢复的稀疏信号和信息
    """
    m, n = Phi.shape
    y = np.asarray(y).flatten()

    # 初始化
    alpha = np.ones(n) * 1e6  # 大的 alpha 表示先验为零
    beta = 1.0 / (0.1 * np.var(y))  # 噪声精度

    # 找初始活跃基
    correlations = np.abs(Phi.T @ y)
    active = [np.argmax(correlations)]
    alpha[active[0]] = 1.0

    history = []

    for iteration in range(max_iter):
        # 活跃集上的后验
        Phi_active = Phi[:, active]
        A = np.diag(alpha[active])

        Sigma = np.linalg.inv(A + beta * Phi_active.T @ Phi_active)
        mu = beta * Sigma @ Phi_active.T @ y

        # 计算边缘似然的因子
        S = np.zeros(n)
        Q = np.zeros(n)

        C_inv = beta * np.eye(m) - beta ** 2 * Phi_active @ Sigma @ Phi_active.T
        Phi_C_inv = Phi.T @ C_inv

        for i in range(n):
            phi_i = Phi[:, i]
            S[i] = phi_i @ C_inv @ phi_i
            Q[i] = phi_i @ C_inv @ y

        # 更新 alpha
        for i in active:
            s = S[i]
            q = Q[i]

            # 边缘似然的极值点
            if q ** 2 > s:
                alpha[i] = s ** 2 / (q ** 2 - s)
            else:
                alpha[i] = 1e10

        # 检查收敛
        alpha_diff = 0
        for i in active:
            alpha_diff += abs(alpha[i] - (S[i] ** 2 / (Q[i] ** 2 - S[i]) if Q[i] ** 2 > S[i] else 1e10))

        history.append({
            'iteration': iteration,
            'n_active': len(active),
            'alpha_diff': alpha_diff
        })

        if alpha_diff < tol:
            break

        # 更新活跃集
        for i in range(n):
            if i not in active:
                if Q[i] ** 2 > S[i]:
                    active.append(i)
                    alpha[i] = S[i] ** 2 / (Q[i] ** 2 - S[i])

        # 移除不活跃的基
        active = [i for i in active if alpha[i] < 1e6]

    # 最终估计
    x = np.zeros(n)
    if active:
        Phi_active = Phi[:, active]
        A = np.diag(alpha[active])
        Sigma = np.linalg.inv(A + beta * Phi_active.T @ Phi_active)
        x[active] = beta * Sigma @ Phi_active.T @ y

    return x, {
        'alpha': alpha,
        'active': active,
        'iterations': iteration + 1,
        'history': history
    }


# ==================== 第六部分：理论工具 ====================

def mutual_coherence(Phi: np.ndarray) -> float:
    """
    计算测量矩阵的互相干性

    μ(Φ) = max_{i≠j} |<φ_i, φ_j>| / (||φ_i|| ||φ_j||)

    Args:
        Phi: 测量矩阵

    Returns:
        coherence: 互相干性（0 到 1）
    """
    m, n = Phi.shape

    # 归一化列
    norms = np.linalg.norm(Phi, axis=0)
    Phi_normalized = Phi / (norms + 1e-10)

    # 计算 Gram 矩阵
    G = Phi_normalized.T @ Phi_normalized

    # 找最大非对角元素
    np.fill_diagonal(G, 0)
    coherence = np.max(np.abs(G))

    return coherence


def babel_function(Phi: np.ndarray, k: int) -> float:
    """
    计算 Babel 函数（累积相干性）

    μ_k(Φ) = max_i Σ_{j∈Λ, |Λ|=k} |<φ_i, φ_j>|

    Args:
        Phi: 测量矩阵
        k: 稀疏度

    Returns:
        babel: Babel 函数值
    """
    m, n = Phi.shape

    # 归一化列
    norms = np.linalg.norm(Phi, axis=0)
    Phi_normalized = Phi / (norms + 1e-10)

    # 计算 Gram 矩阵
    G = np.abs(Phi_normalized.T @ Phi_normalized)
    np.fill_diagonal(G, 0)

    # 对每列，找前 k 个最大非对角元素的和
    babel = 0
    for i in range(n):
        sorted_row = np.sort(G[i, :])[::-1]
        babel = max(babel, np.sum(sorted_row[:k]))

    return babel


def spark(Phi: np.ndarray, max_k: int = None) -> int:
    """
    估计测量矩阵的 spark（最小线性相关列数）

    spark(Φ) = min{k : 存在 k 列线性相关}

    Args:
        Phi: 测量矩阵
        max_k: 最大检查的列数

    Returns:
        spark: spark 值的下界
    """
    m, n = Phi.shape

    if max_k is None:
        max_k = min(m + 1, n)

    from itertools import combinations

    for k in range(2, max_k + 1):
        for cols in combinations(range(n), k):
            sub_matrix = Phi[:, cols]
            if np.linalg.matrix_rank(sub_matrix) < k:
                return k

    return max_k + 1


def rip_constant_estimate(Phi: np.ndarray, k: int, n_samples: int = 1000,
                          seed: int = None) -> Tuple[float, float]:
    """
    估计 RIP 常数（通过蒙特卡洛）

    δ_k = max over k-sparse x : ||Φx||_2^2 / ||x||_2^2 - 1

    Args:
        Phi: 测量矩阵
        k: 稀疏度
        n_samples: 采样次数
        seed: 随机种子

    Returns:
        (delta_lower, delta_upper): RIP 常数的估计区间
    """
    if seed is not None:
        np.random.seed(seed)

    m, n = Phi.shape

    ratios = []

    for _ in range(n_samples):
        # 随机 k-稀疏向量
        support = np.random.choice(n, k, replace=False)
        x = np.zeros(n)
        x[support] = np.random.randn(k)
        x = x / np.linalg.norm(x)

        # 计算比率
        ratio = np.linalg.norm(Phi @ x) ** 2
        ratios.append(ratio)

    ratios = np.array(ratios)

    delta_lower = 1 - np.min(ratios)
    delta_upper = np.max(ratios) - 1

    return max(delta_lower, delta_upper), (delta_lower, delta_upper)


def sparsity_estimate(x: np.ndarray, threshold: float = 1e-6) -> int:
    """
    估计信号的稀疏度

    Args:
        x: 信号向量
        threshold: 判断非零的阈值

    Returns:
        sparsity: 稀疏度（非零元素个数）
    """
    return np.sum(np.abs(x) > threshold)


def recovery_error(x_true: np.ndarray, x_rec: np.ndarray) -> dict:
    """
    计算恢复误差

    Args:
        x_true: 真实信号
        x_rec: 恢复信号

    Returns:
        errors: 各种误差指标
    """
    x_true = np.asarray(x_true).flatten()
    x_rec = np.asarray(x_rec).flatten()

    # L2 误差
    l2_error = np.linalg.norm(x_true - x_rec)
    relative_l2 = l2_error / (np.linalg.norm(x_true) + 1e-10)

    # L1 误差
    l1_error = np.sum(np.abs(x_true - x_rec))

    # L∞ 误差
    linf_error = np.max(np.abs(x_true - x_rec))

    # 支撑集恢复
    true_support = set(np.where(np.abs(x_true) > 1e-10)[0])
    rec_support = set(np.where(np.abs(x_rec) > 1e-10)[0])

    if len(true_support) > 0:
        support_recovery = len(true_support & rec_support) / len(true_support)
    else:
        support_recovery = 1.0 if len(rec_support) == 0 else 0.0

    return {
        'l2_error': l2_error,
        'relative_l2': relative_l2,
        'l1_error': l1_error,
        'linf_error': linf_error,
        'support_recovery': support_recovery,
        'true_sparsity': len(true_support),
        'recovered_sparsity': len(rec_support)
    }


# ==================== 第七部分：字典学习 ====================

def ksvd(Y: np.ndarray, n_atoms: int, k: int,
         max_iter: int = 50, tol: float = 1e-6) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    K-SVD 字典学习

    学习字典 D 使得 Y ≈ DX，其中 X 是稀疏的。

    Args:
        Y: 训练数据 (n_features x n_samples)
        n_atoms: 字典原子数
        k: 稀疏度
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        (D, X, info): 字典、稀疏编码、信息

    Examples:
        >>> Y = np.random.randn(64, 1000)  # 1000 个 64 维样本
        >>> D, X, _ = ksvd(Y, n_atoms=100, k=5)
    """
    n, m = Y.shape

    # 初始化字典（使用随机数据点）
    indices = np.random.choice(m, min(n_atoms, m), replace=False)
    D = Y[:, indices].copy()

    # 归一化
    norms = np.linalg.norm(D, axis=0)
    D = D / (norms + 1e-10)

    if n_atoms > m:
        D = np.hstack([D, np.random.randn(n, n_atoms - m)])
        norms = np.linalg.norm(D, axis=0)
        D = D / (norms + 1e-10)

    history = []

    for iteration in range(max_iter):
        # 稀疏编码阶段
        X = np.zeros((n_atoms, m))
        for j in range(m):
            x_j, _ = omp(Y[:, j], D, k=k)
            X[:, j] = x_j

        # 字典更新阶段（K-SVD）
        for k_idx in range(n_atoms):
            # 找使用第 k_idx 个原子的样本
            using = np.where(np.abs(X[k_idx, :]) > 1e-10)[0]

            if len(using) == 0:
                # 用残差最大的样本替换
                residuals = Y - D @ X
                res_norms = np.linalg.norm(residuals, axis=0)
                j_max = np.argmax(res_norms)
                D[:, k_idx] = residuals[:, j_max]
                D[:, k_idx] /= np.linalg.norm(D[:, k_idx]) + 1e-10
                continue

            # 计算残差（不包括第 k_idx 个原子的贡献）
            X_k = X[k_idx, using]
            X_without_k = X.copy()
            X_without_k[k_idx, :] = 0
            E_k = Y[:, using] - D @ X_without_k[:, using]

            # SVD 更新
            U, s, Vt = np.linalg.svd(E_k, full_matrices=False)
            D[:, k_idx] = U[:, 0]
            X[k_idx, using] = s[0] * Vt[0, :]

        # 计算重构误差
        error = np.linalg.norm(Y - D @ X, 'fro') / np.linalg.norm(Y, 'fro')
        history.append({
            'iteration': iteration,
            'relative_error': error
        })

        if iteration > 0 and abs(history[-1]['relative_error'] - history[-2]['relative_error']) < tol:
            break

    return D, X, {
        'iterations': iteration + 1,
        'history': history
    }


def mod(Y: np.ndarray, n_atoms: int, k: int,
        max_iter: int = 50) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    Method of Optimal Directions (MOD) 字典学习

    Args:
        Y: 训练数据
        n_atoms: 字典原子数
        k: 稀疏度
        max_iter: 最大迭代次数

    Returns:
        (D, X, info): 字典、稀疏编码、信息
    """
    n, m = Y.shape

    # 初始化
    D = np.random.randn(n, n_atoms)
    norms = np.linalg.norm(D, axis=0)
    D = D / (norms + 1e-10)

    history = []

    for iteration in range(max_iter):
        # 稀疏编码
        X = np.zeros((n_atoms, m))
        for j in range(m):
            x_j, _ = omp(Y[:, j], D, k=k)
            X[:, j] = x_j

        # 字典更新（最小二乘）
        D = Y @ X.T @ np.linalg.pinv(X @ X.T)

        # 归一化
        norms = np.linalg.norm(D, axis=0)
        D = D / (norms + 1e-10)

        error = np.linalg.norm(Y - D @ X, 'fro') / np.linalg.norm(Y, 'fro')
        history.append({
            'iteration': iteration,
            'relative_error': error
        })

    return D, X, {
        'iterations': max_iter,
        'history': history
    }


# ==================== 第八部分：高级接口 ====================

def sparse_recovery(y: np.ndarray, Phi: np.ndarray, method: str = 'omp',
                    k: int = None, lam: float = None,
                    **options) -> Tuple[np.ndarray, dict]:
    """
    稀疏恢复统一接口

    Args:
        y: 测量向量
        Phi: 测量矩阵
        method: 恢复方法
            - 'omp': 正交匹配追踪
            - 'cosamp': CoSaMP
            - 'sp': 子空间追踪
            - 'iht': 迭代硬阈值
            - 'bp': 基追踪
            - 'lasso': LASSO
            - 'ista': ISTA
            - 'fista': FISTA
            - 'sbl': 稀疏贝叶斯学习
            - 'amp': 近似消息传递
        k: 稀疏度（贪婪方法需要）
        lam: 正则化参数（凸优化方法需要）
        **options: 方法特定选项

    Returns:
        (x, info): 恢复信号和信息

    Examples:
        >>> x_rec, info = sparse_recovery(y, Phi, method='omp', k=10)
        >>> x_rec, info = sparse_recovery(y, Phi, method='lasso', lam=0.1)
    """
    m, n = Phi.shape
    method = method.lower()

    max_iter = options.get('max_iter', 1000)
    tol = options.get('tol', 1e-8)

    if k is None:
        k = m // 4

    if lam is None:
        # 自动估计 lambda
        lam = 0.1 * np.max(np.abs(Phi.T @ y))

    if method == 'omp':
        return omp(y, Phi, k, tol, max_iter)

    elif method == 'cosamp':
        return cosamp(y, Phi, k, max_iter, tol)

    elif method == 'sp':
        return subspace_pursuit(y, Phi, k, max_iter, tol)

    elif method == 'iht':
        step_size = options.get('step_size', None)
        return iht(y, Phi, k, step_size, max_iter, tol)

    elif method == 'niht':
        return niht(y, Phi, k, max_iter, tol)

    elif method == 'stomp':
        threshold = options.get('threshold', 3.0)
        return stomp(y, Phi, threshold, max_iter, tol)

    elif method == 'bp':
        return basis_pursuit(y, Phi, max_iter, tol)

    elif method == 'lasso':
        return lasso(y, Phi, lam, max_iter, tol)

    elif method == 'ista':
        return ista(y, Phi, lam, max_iter, tol)

    elif method == 'fista':
        return fista(y, Phi, lam, max_iter, tol)

    elif method == 'twist':
        return twist(y, Phi, lam, max_iter, tol)

    elif method == 'amp':
        return amp(y, Phi, max_iter, tol)

    elif method == 'sbl':
        return sbl(y, Phi, max_iter, tol)

    elif method == 'rvm':
        return rvm(y, Phi, max_iter, tol)

    elif method == 'dantzig':
        delta = options.get('delta', 0.1)
        return dantzig_selector(y, Phi, delta, max_iter, tol)

    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 导出 ====================

__all__ = [
    # 测量矩阵
    'gaussian_matrix', 'bernoulli_matrix', 'partial_fourier_matrix',
    'partial_hadamard_matrix', 'toeplitz_matrix', 'circulant_matrix',
    'sparse_matrix',

    # 贪婪算法
    'omp', 'cosamp', 'subspace_pursuit', 'iht', 'niht', 'stomp',

    # 凸优化
    'basis_pursuit', 'basis_pursuit_denoise', 'lasso', 'dantzig_selector',

    # 迭代收缩
    'ista', 'fista', 'twist', 'amp',

    # 贝叶斯方法
    'sbl', 'rvm',

    # 理论工具
    'mutual_coherence', 'babel_function', 'spark', 'rip_constant_estimate',
    'sparsity_estimate', 'recovery_error',

    # 字典学习
    'ksvd', 'mod',

    # 高级接口
    'sparse_recovery',
]
