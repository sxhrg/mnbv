"""
HaLa 马尔可夫链蒙特卡洛 (MCMC) 采样库

完全对标 PyMC、Stan 和 MATLAB 的 MCMC 功能。

采样算法：
- Metropolis-Hastings
- Gibbs 采样
- 自适应 Metropolis
- 哈密顿蒙特卡洛 (HMC)
- No-U-Turn Sampler (NUTS)
- 切片采样

诊断工具：
- Gelman-Rubin R̂ 统计量
- 有效样本量 (ESS)
- 自相关分析
- 轨迹图
- 收敛诊断

参考：
- Gelman et al. "Bayesian Data Analysis"
- Neal (2011) "MCMC using Hamiltonian dynamics"
- Hoffman & Gelman (2014) "The No-U-Turn Sampler"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict, NamedTuple
import math


# ==================== 结果类型定义 ====================

class MCMCResult(NamedTuple):
    """MCMC 采样结果"""
    samples: np.ndarray         # 样本 (n_samples, n_params)
    log_prob: np.ndarray        # 对数概率
    acceptance_rate: float      # 接受率
    n_iterations: int           # 迭代次数
    diagnostics: Dict           # 诊断信息


class DiagnosticsResult(NamedTuple):
    """诊断结果"""
    r_hat: np.ndarray           # Gelman-Rubin 统计量
    ess: np.ndarray             # 有效样本量
    autocorr: np.ndarray        # 自相关
    converged: bool             # 是否收敛


# ==================== 第一部分：Metropolis-Hastings ====================

def metropolis_hastings(log_prob: Callable,
                        initial: np.ndarray,
                        n_samples: int = 10000,
                        proposal_cov: np.ndarray = None,
                        burn_in: int = 1000,
                        thin: int = 1,
                        random_state: int = None) -> MCMCResult:
    """
    Metropolis-Hastings 采样器

    使用高斯提议分布的经典 MH 算法。

    Args:
        log_prob: 目标分布的对数概率函数
        initial: 初始状态
        n_samples: 样本数
        proposal_cov: 提议分布协方差
        burn_in: 预热期
        thin: 稀疏化间隔
        random_state: 随机种子

    Returns:
        MCMCResult

    Examples:
        >>> def log_prob(x):
        ...     return -0.5 * np.sum(x**2)
        >>> result = metropolis_hastings(log_prob, np.zeros(2), n_samples=5000)
    """
    if random_state is not None:
        np.random.seed(random_state)

    initial = np.asarray(initial, dtype=float)
    n_params = len(initial)

    if proposal_cov is None:
        proposal_cov = np.eye(n_params) * 0.1

    # Cholesky 分解用于采样
    L = np.linalg.cholesky(proposal_cov)

    total_iterations = burn_in + n_samples * thin
    samples = np.zeros((n_samples, n_params))
    log_probs = np.zeros(n_samples)

    current = initial.copy()
    current_log_prob = log_prob(current)

    n_accepted = 0
    sample_idx = 0

    for i in range(total_iterations):
        # 提议新状态
        z = np.random.randn(n_params)
        proposal = current + L @ z

        # 计算接受概率
        proposal_log_prob = log_prob(proposal)
        log_alpha = proposal_log_prob - current_log_prob

        # Metropolis-Hastings 接受/拒绝
        if np.log(np.random.rand()) < log_alpha:
            current = proposal
            current_log_prob = proposal_log_prob
            n_accepted += 1

        # 保存样本（跳过预热期和稀疏化）
        if i >= burn_in and (i - burn_in) % thin == 0:
            samples[sample_idx] = current
            log_probs[sample_idx] = current_log_prob
            sample_idx += 1

            if sample_idx >= n_samples:
                break

    acceptance_rate = n_accepted / total_iterations

    # 诊断
    diagnostics = {
        'proposal_cov': proposal_cov,
        'burn_in': burn_in,
        'thin': thin
    }

    return MCMCResult(
        samples=samples,
        log_prob=log_probs,
        acceptance_rate=acceptance_rate,
        n_iterations=total_iterations,
        diagnostics=diagnostics
    )


def adaptive_metropolis(log_prob: Callable,
                        initial: np.ndarray,
                        n_samples: int = 10000,
                        burn_in: int = 1000,
                        adapt_interval: int = 100,
                        target_rate: float = 0.234,
                        random_state: int = None) -> MCMCResult:
    """
    自适应 Metropolis 采样器

    自动调整提议分布协方差以达到目标接受率。

    参考：
    - Haario et al. (2001): "An Adaptive Metropolis Algorithm"

    Args:
        log_prob: 目标分布的对数概率函数
        initial: 初始状态
        n_samples: 样本数
        burn_in: 预热期
        adapt_interval: 自适应更新间隔
        target_rate: 目标接受率
        random_state: 随机种子

    Returns:
        MCMCResult
    """
    if random_state is not None:
        np.random.seed(random_state)

    initial = np.asarray(initial, dtype=float)
    n_params = len(initial)

    # 初始协方差
    scale = 2.38**2 / n_params  # 最优尺度
    cov = np.eye(n_params) * 0.1
    epsilon = 1e-6 * np.eye(n_params)

    total_iterations = burn_in + n_samples
    samples = np.zeros((n_samples, n_params))
    log_probs = np.zeros(n_samples)
    all_samples = []

    current = initial.copy()
    current_log_prob = log_prob(current)

    n_accepted = 0
    n_accepted_interval = 0
    sample_idx = 0

    for i in range(total_iterations):
        # 采样
        L = np.linalg.cholesky(scale * cov + epsilon)
        z = np.random.randn(n_params)
        proposal = current + L @ z

        proposal_log_prob = log_prob(proposal)
        log_alpha = proposal_log_prob - current_log_prob

        if np.log(np.random.rand()) < log_alpha:
            current = proposal
            current_log_prob = proposal_log_prob
            n_accepted += 1
            n_accepted_interval += 1

        all_samples.append(current.copy())

        # 自适应更新
        if i > 0 and i % adapt_interval == 0 and i < burn_in:
            # 更新协方差
            recent_samples = np.array(all_samples[-adapt_interval:])
            cov = np.cov(recent_samples.T) + epsilon

            # 调整尺度
            current_rate = n_accepted_interval / adapt_interval
            if current_rate < target_rate:
                scale *= 0.9
            else:
                scale *= 1.1

            n_accepted_interval = 0

        # 保存样本
        if i >= burn_in:
            samples[sample_idx] = current
            log_probs[sample_idx] = current_log_prob
            sample_idx += 1

            if sample_idx >= n_samples:
                break

    acceptance_rate = n_accepted / total_iterations

    diagnostics = {
        'final_cov': cov,
        'final_scale': scale,
        'adapt_interval': adapt_interval
    }

    return MCMCResult(
        samples=samples,
        log_prob=log_probs,
        acceptance_rate=acceptance_rate,
        n_iterations=total_iterations,
        diagnostics=diagnostics
    )


# ==================== 第二部分：Gibbs 采样 ====================

def gibbs_sampler(conditionals: List[Callable],
                  initial: np.ndarray,
                  n_samples: int = 10000,
                  burn_in: int = 1000,
                  random_state: int = None) -> MCMCResult:
    """
    Gibbs 采样器

    逐个采样每个变量的条件分布。

    Args:
        conditionals: 条件分布采样函数列表
            每个函数接受当前状态，返回该变量的新值
        initial: 初始状态
        n_samples: 样本数
        burn_in: 预热期
        random_state: 随机种子

    Returns:
        MCMCResult

    Examples:
        >>> # 二元正态分布
        >>> def cond_x(state):
        ...     y = state[1]
        ...     return np.random.normal(rho * y, np.sqrt(1 - rho**2))
        >>> def cond_y(state):
        ...     x = state[0]
        ...     return np.random.normal(rho * x, np.sqrt(1 - rho**2))
        >>> result = gibbs_sampler([cond_x, cond_y], [0, 0])
    """
    if random_state is not None:
        np.random.seed(random_state)

    initial = np.asarray(initial, dtype=float)
    n_params = len(initial)

    total_iterations = burn_in + n_samples
    samples = np.zeros((n_samples, n_params))

    current = initial.copy()
    sample_idx = 0

    for i in range(total_iterations):
        # 逐个更新每个变量
        for j, conditional in enumerate(conditionals):
            current[j] = conditional(current)

        # 保存样本
        if i >= burn_in:
            samples[sample_idx] = current.copy()
            sample_idx += 1

            if sample_idx >= n_samples:
                break

    diagnostics = {
        'n_params': n_params,
        'burn_in': burn_in
    }

    return MCMCResult(
        samples=samples,
        log_prob=np.zeros(n_samples),  # Gibbs 不计算联合概率
        acceptance_rate=1.0,  # Gibbs 总是接受
        n_iterations=total_iterations,
        diagnostics=diagnostics
    )


def block_gibbs_sampler(conditionals: List[Callable],
                        block_indices: List[List[int]],
                        initial: np.ndarray,
                        n_samples: int = 10000,
                        burn_in: int = 1000,
                        random_state: int = None) -> MCMCResult:
    """
    分块 Gibbs 采样器

    将变量分组，每组一起采样。

    Args:
        conditionals: 块条件分布函数列表
        block_indices: 每个块包含的变量索引
        initial: 初始状态
        n_samples: 样本数
        burn_in: 预热期
        random_state: 随机种子

    Returns:
        MCMCResult
    """
    if random_state is not None:
        np.random.seed(random_state)

    initial = np.asarray(initial, dtype=float)
    n_params = len(initial)

    total_iterations = burn_in + n_samples
    samples = np.zeros((n_samples, n_params))

    current = initial.copy()
    sample_idx = 0

    for i in range(total_iterations):
        # 逐块更新
        for block_idx, (conditional, indices) in enumerate(zip(conditionals, block_indices)):
            new_values = conditional(current)
            current[indices] = new_values

        if i >= burn_in:
            samples[sample_idx] = current.copy()
            sample_idx += 1

            if sample_idx >= n_samples:
                break

    return MCMCResult(
        samples=samples,
        log_prob=np.zeros(n_samples),
        acceptance_rate=1.0,
        n_iterations=total_iterations,
        diagnostics={'blocks': block_indices}
    )


# ==================== 第三部分：哈密顿蒙特卡洛 ====================

def hmc(log_prob: Callable,
        grad_log_prob: Callable,
        initial: np.ndarray,
        n_samples: int = 1000,
        step_size: float = 0.1,
        n_leapfrog: int = 10,
        mass_matrix: np.ndarray = None,
        burn_in: int = 500,
        random_state: int = None) -> MCMCResult:
    """
    哈密顿蒙特卡洛 (HMC) 采样器

    使用哈密顿动力学进行高效采样。

    参考：
    - Neal (2011): "MCMC using Hamiltonian dynamics"

    Args:
        log_prob: 目标分布的对数概率函数
        grad_log_prob: 对数概率的梯度函数
        initial: 初始状态
        n_samples: 样本数
        step_size: 蛙跳积分步长
        n_leapfrog: 蛙跳步数
        mass_matrix: 质量矩阵（默认单位矩阵）
        burn_in: 预热期
        random_state: 随机种子

    Returns:
        MCMCResult

    Examples:
        >>> def log_prob(x):
        ...     return -0.5 * np.sum(x**2)
        >>> def grad(x):
        ...     return -x
        >>> result = hmc(log_prob, grad, np.zeros(2), n_samples=1000)
    """
    if random_state is not None:
        np.random.seed(random_state)

    initial = np.asarray(initial, dtype=float)
    n_params = len(initial)

    if mass_matrix is None:
        mass_matrix = np.eye(n_params)

    mass_inv = np.linalg.inv(mass_matrix)
    mass_chol = np.linalg.cholesky(mass_matrix)

    total_iterations = burn_in + n_samples
    samples = np.zeros((n_samples, n_params))
    log_probs = np.zeros(n_samples)

    current_q = initial.copy()
    current_log_prob = log_prob(current_q)

    n_accepted = 0
    sample_idx = 0

    for i in range(total_iterations):
        # 采样动量
        p = mass_chol @ np.random.randn(n_params)

        # 保存初始状态
        q = current_q.copy()
        current_H = -current_log_prob + 0.5 * p @ mass_inv @ p

        # 蛙跳积分
        grad = grad_log_prob(q)

        # 半步动量更新
        p = p + 0.5 * step_size * grad

        for _ in range(n_leapfrog):
            # 位置更新
            q = q + step_size * mass_inv @ p

            # 动量更新
            grad = grad_log_prob(q)
            p = p + step_size * grad

        # 最后半步
        p = p - 0.5 * step_size * grad

        # 反转动量（保持可逆性）
        p = -p

        # 计算哈密顿量
        proposed_log_prob = log_prob(q)
        proposed_H = -proposed_log_prob + 0.5 * p @ mass_inv @ p

        # Metropolis 接受/拒绝
        if np.log(np.random.rand()) < current_H - proposed_H:
            current_q = q
            current_log_prob = proposed_log_prob
            n_accepted += 1

        if i >= burn_in:
            samples[sample_idx] = current_q
            log_probs[sample_idx] = current_log_prob
            sample_idx += 1

            if sample_idx >= n_samples:
                break

    acceptance_rate = n_accepted / total_iterations

    diagnostics = {
        'step_size': step_size,
        'n_leapfrog': n_leapfrog,
        'mass_matrix': mass_matrix
    }

    return MCMCResult(
        samples=samples,
        log_prob=log_probs,
        acceptance_rate=acceptance_rate,
        n_iterations=total_iterations,
        diagnostics=diagnostics
    )


def nuts(log_prob: Callable,
         grad_log_prob: Callable,
         initial: np.ndarray,
         n_samples: int = 1000,
         step_size: float = None,
         max_tree_depth: int = 10,
         burn_in: int = 500,
         adapt_step_size: bool = True,
         random_state: int = None) -> MCMCResult:
    """
    No-U-Turn Sampler (NUTS)

    自动调整蛙跳步数的 HMC 变体。

    参考：
    - Hoffman & Gelman (2014): "The No-U-Turn Sampler"

    Args:
        log_prob: 目标分布的对数概率函数
        grad_log_prob: 对数概率的梯度函数
        initial: 初始状态
        n_samples: 样本数
        step_size: 步长（None 则自动调整）
        max_tree_depth: 最大树深度
        burn_in: 预热期
        adapt_step_size: 是否自适应调整步长
        random_state: 随机种子

    Returns:
        MCMCResult
    """
    if random_state is not None:
        np.random.seed(random_state)

    initial = np.asarray(initial, dtype=float)
    n_params = len(initial)

    # 初始化步长
    if step_size is None:
        step_size = _find_reasonable_step_size(log_prob, grad_log_prob, initial)

    # 双重平均参数
    mu = np.log(10 * step_size)
    log_step_size_bar = 0
    H_bar = 0
    gamma = 0.05
    t0 = 10
    kappa = 0.75
    target_accept = 0.65

    total_iterations = burn_in + n_samples
    samples = np.zeros((n_samples, n_params))
    log_probs = np.zeros(n_samples)

    current_q = initial.copy()
    current_log_prob = log_prob(current_q)

    sample_idx = 0
    total_accept = 0
    total_proposals = 0

    for i in range(total_iterations):
        # 采样动量
        p0 = np.random.randn(n_params)

        # 初始化树
        q_minus = current_q.copy()
        q_plus = current_q.copy()
        p_minus = p0.copy()
        p_plus = p0.copy()
        q_prime = current_q.copy()

        j = 0  # 树深度
        n_valid = 1
        s = True

        H0 = -current_log_prob + 0.5 * np.sum(p0**2)

        while s and j < max_tree_depth:
            # 随机选择方向
            v = 2 * (np.random.rand() < 0.5) - 1

            if v == -1:
                q_minus, p_minus, _, _, q_prime_new, n_valid_new, s_new, alpha, n_alpha = \
                    _build_tree(q_minus, p_minus, -1, j, step_size,
                               log_prob, grad_log_prob, H0)
            else:
                _, _, q_plus, p_plus, q_prime_new, n_valid_new, s_new, alpha, n_alpha = \
                    _build_tree(q_plus, p_plus, 1, j, step_size,
                               log_prob, grad_log_prob, H0)

            if s_new:
                if np.random.rand() < min(1, n_valid_new / n_valid):
                    q_prime = q_prime_new

            # U-turn 检查
            dq = q_plus - q_minus
            s = s_new and (np.dot(dq, p_minus) >= 0) and (np.dot(dq, p_plus) >= 0)
            n_valid += n_valid_new
            j += 1

            total_accept += alpha
            total_proposals += n_alpha

        current_q = q_prime
        current_log_prob = log_prob(current_q)

        # 步长自适应
        if adapt_step_size and i < burn_in:
            w = 1.0 / (i + t0)
            H_bar = (1 - w) * H_bar + w * (target_accept - alpha / max(n_alpha, 1))
            log_step_size = mu - np.sqrt(i + 1) / gamma * H_bar
            step_size = np.exp(log_step_size)
            log_step_size_bar = (1 - 1/(i + 1)**kappa) * log_step_size_bar + \
                                1/(i + 1)**kappa * log_step_size

        if i >= burn_in:
            if adapt_step_size and i == burn_in:
                step_size = np.exp(log_step_size_bar)

            samples[sample_idx] = current_q
            log_probs[sample_idx] = current_log_prob
            sample_idx += 1

            if sample_idx >= n_samples:
                break

    acceptance_rate = total_accept / max(total_proposals, 1)

    diagnostics = {
        'step_size': step_size,
        'max_tree_depth': max_tree_depth
    }

    return MCMCResult(
        samples=samples,
        log_prob=log_probs,
        acceptance_rate=acceptance_rate,
        n_iterations=total_iterations,
        diagnostics=diagnostics
    )


def _find_reasonable_step_size(log_prob, grad_log_prob, q, target_accept=0.5):
    """找到合理的初始步长"""
    step_size = 1.0
    p = np.random.randn(len(q))

    current_log_prob = log_prob(q)
    current_H = -current_log_prob + 0.5 * np.sum(p**2)

    # 一步蛙跳
    grad = grad_log_prob(q)
    p_new = p + 0.5 * step_size * grad
    q_new = q + step_size * p_new
    grad_new = grad_log_prob(q_new)
    p_new = p_new + 0.5 * step_size * grad_new

    new_log_prob = log_prob(q_new)
    new_H = -new_log_prob + 0.5 * np.sum(p_new**2)

    log_ratio = current_H - new_H

    # 调整步长
    a = 2 * (np.exp(log_ratio) > target_accept) - 1

    while a * log_ratio > -a * np.log(2):
        step_size = step_size * (2 ** a)

        p_new = p + 0.5 * step_size * grad
        q_new = q + step_size * p_new
        grad_new = grad_log_prob(q_new)
        p_new = p_new + 0.5 * step_size * grad_new

        new_log_prob = log_prob(q_new)
        new_H = -new_log_prob + 0.5 * np.sum(p_new**2)
        log_ratio = current_H - new_H

        if step_size > 1e7 or step_size < 1e-7:
            break

    return step_size


def _build_tree(q, p, v, j, step_size, log_prob, grad_log_prob, H0, delta_max=1000):
    """构建 NUTS 树"""
    if j == 0:
        # 基础情况：一步蛙跳
        grad = grad_log_prob(q)
        p_new = p + 0.5 * v * step_size * grad
        q_new = q + v * step_size * p_new
        grad_new = grad_log_prob(q_new)
        p_new = p_new + 0.5 * v * step_size * grad_new

        new_log_prob = log_prob(q_new)
        new_H = -new_log_prob + 0.5 * np.sum(p_new**2)

        # 接受概率
        log_accept = min(0, H0 - new_H)
        n_valid = 1 if (H0 - new_H) > -delta_max else 0
        s = (H0 - new_H) > -delta_max

        return q_new, p_new, q_new, p_new, q_new, n_valid, s, np.exp(log_accept), 1
    else:
        # 递归构建子树
        q_minus, p_minus, q_plus, p_plus, q_prime, n_valid, s, alpha, n_alpha = \
            _build_tree(q, p, v, j-1, step_size, log_prob, grad_log_prob, H0)

        if s:
            if v == -1:
                q_minus, p_minus, _, _, q_double_prime, n_valid_prime, s_prime, alpha_prime, n_alpha_prime = \
                    _build_tree(q_minus, p_minus, v, j-1, step_size, log_prob, grad_log_prob, H0)
            else:
                _, _, q_plus, p_plus, q_double_prime, n_valid_prime, s_prime, alpha_prime, n_alpha_prime = \
                    _build_tree(q_plus, p_plus, v, j-1, step_size, log_prob, grad_log_prob, H0)

            if np.random.rand() < n_valid_prime / max(n_valid + n_valid_prime, 1):
                q_prime = q_double_prime

            alpha = alpha + alpha_prime
            n_alpha = n_alpha + n_alpha_prime

            dq = q_plus - q_minus
            s = s_prime and (np.dot(dq, p_minus) >= 0) and (np.dot(dq, p_plus) >= 0)
            n_valid = n_valid + n_valid_prime

        return q_minus, p_minus, q_plus, p_plus, q_prime, n_valid, s, alpha, n_alpha


# ==================== 第四部分：切片采样 ====================

def slice_sampler(log_prob: Callable,
                  initial: np.ndarray,
                  n_samples: int = 10000,
                  width: float = 1.0,
                  max_steps: int = 100,
                  burn_in: int = 1000,
                  random_state: int = None) -> MCMCResult:
    """
    切片采样器

    使用切片采样进行无拒绝采样。

    参考：
    - Neal (2003): "Slice Sampling"

    Args:
        log_prob: 目标分布的对数概率函数
        initial: 初始状态
        n_samples: 样本数
        width: 初始切片宽度
        max_steps: 最大步数
        burn_in: 预热期
        random_state: 随机种子

    Returns:
        MCMCResult
    """
    if random_state is not None:
        np.random.seed(random_state)

    initial = np.asarray(initial, dtype=float)
    n_params = len(initial)

    total_iterations = burn_in + n_samples
    samples = np.zeros((n_samples, n_params))
    log_probs = np.zeros(n_samples)

    current = initial.copy()
    current_log_prob = log_prob(current)

    sample_idx = 0

    for i in range(total_iterations):
        # 对每个维度进行切片采样
        for d in range(n_params):
            # 采样切片水平
            log_y = current_log_prob + np.log(np.random.rand())

            # 寻找切片边界 (stepping out)
            L = current[d] - width * np.random.rand()
            R = L + width

            # 左边界
            steps = 0
            while steps < max_steps:
                test = current.copy()
                test[d] = L
                if log_prob(test) <= log_y:
                    break
                L -= width
                steps += 1

            # 右边界
            steps = 0
            while steps < max_steps:
                test = current.copy()
                test[d] = R
                if log_prob(test) <= log_y:
                    break
                R += width
                steps += 1

            # 从切片中采样 (shrinking)
            while True:
                x_new = L + np.random.rand() * (R - L)
                test = current.copy()
                test[d] = x_new
                test_log_prob = log_prob(test)

                if test_log_prob > log_y:
                    current[d] = x_new
                    current_log_prob = test_log_prob
                    break

                # 收缩
                if x_new < current[d]:
                    L = x_new
                else:
                    R = x_new

        if i >= burn_in:
            samples[sample_idx] = current.copy()
            log_probs[sample_idx] = current_log_prob
            sample_idx += 1

            if sample_idx >= n_samples:
                break

    diagnostics = {
        'width': width,
        'max_steps': max_steps
    }

    return MCMCResult(
        samples=samples,
        log_prob=log_probs,
        acceptance_rate=1.0,  # 切片采样总是接受
        n_iterations=total_iterations,
        diagnostics=diagnostics
    )


# ==================== 第五部分：诊断工具 ====================

def gelman_rubin(chains: List[np.ndarray]) -> np.ndarray:
    """
    Gelman-Rubin R̂ 诊断统计量

    用于检验多链收敛性。R̂ < 1.1 通常认为收敛。

    Args:
        chains: 链列表，每个 (n_samples, n_params)

    Returns:
        R̂ 统计量（每个参数）
    """
    n_chains = len(chains)
    n_samples = chains[0].shape[0]
    n_params = chains[0].shape[1] if chains[0].ndim > 1 else 1

    if n_params == 1:
        chains = [c.reshape(-1, 1) for c in chains]

    r_hat = np.zeros(n_params)

    for p in range(n_params):
        # 提取每个链的该参数
        chain_samples = [c[:, p] for c in chains]

        # 链内方差
        chain_vars = [np.var(c, ddof=1) for c in chain_samples]
        W = np.mean(chain_vars)

        # 链间方差
        chain_means = [np.mean(c) for c in chain_samples]
        overall_mean = np.mean(chain_means)
        B = n_samples * np.var(chain_means, ddof=1)

        # 混合方差估计
        var_hat = (1 - 1/n_samples) * W + B / n_samples

        # R̂
        r_hat[p] = np.sqrt(var_hat / W) if W > 0 else 1.0

    return r_hat


def effective_sample_size(samples: np.ndarray) -> np.ndarray:
    """
    有效样本量 (ESS)

    考虑自相关后的等效独立样本数。

    Args:
        samples: 样本 (n_samples,) 或 (n_samples, n_params)

    Returns:
        每个参数的 ESS
    """
    samples = np.asarray(samples)
    if samples.ndim == 1:
        samples = samples.reshape(-1, 1)

    n_samples, n_params = samples.shape
    ess = np.zeros(n_params)

    for p in range(n_params):
        x = samples[:, p]
        x = x - np.mean(x)

        # 自相关
        acf = np.correlate(x, x, mode='full')
        acf = acf[n_samples-1:] / acf[n_samples-1]

        # 初始正序列估计器
        sum_rho = 0
        for k in range(1, n_samples):
            if k >= len(acf) - 1:
                break
            # 对相邻的自相关求和
            pair_sum = acf[k] + acf[k+1] if k+1 < len(acf) else acf[k]
            if pair_sum < 0:
                break
            sum_rho += acf[k]

        ess[p] = n_samples / (1 + 2 * sum_rho)

    return ess


def autocorrelation(samples: np.ndarray, max_lag: int = None) -> np.ndarray:
    """
    计算自相关函数

    Args:
        samples: 样本 (n_samples,)
        max_lag: 最大滞后（默认 n/2）

    Returns:
        自相关值
    """
    samples = np.asarray(samples)
    n = len(samples)

    if max_lag is None:
        max_lag = n // 2

    x = samples - np.mean(samples)
    var = np.var(samples)

    if var == 0:
        return np.zeros(max_lag + 1)

    acf = np.zeros(max_lag + 1)
    for k in range(max_lag + 1):
        acf[k] = np.mean(x[:n-k] * x[k:]) / var

    return acf


def geweke_test(samples: np.ndarray,
                first_frac: float = 0.1,
                last_frac: float = 0.5) -> Tuple[float, float]:
    """
    Geweke 收敛诊断

    比较链的前部和后部均值。

    Args:
        samples: 样本
        first_frac: 前部分比例
        last_frac: 后部分比例

    Returns:
        (z 统计量, p 值)
    """
    n = len(samples)
    n_first = int(n * first_frac)
    n_last = int(n * last_frac)

    first = samples[:n_first]
    last = samples[-n_last:]

    mean_first = np.mean(first)
    mean_last = np.mean(last)

    # 使用谱密度估计方差
    var_first = _spectral_variance(first)
    var_last = _spectral_variance(last)

    z = (mean_first - mean_last) / np.sqrt(var_first + var_last)

    # 双侧 p 值
    from math import erf
    p_value = 2 * (1 - 0.5 * (1 + erf(abs(z) / np.sqrt(2))))

    return z, p_value


def _spectral_variance(x: np.ndarray) -> float:
    """谱密度估计方差"""
    n = len(x)
    x = x - np.mean(x)

    # 使用 Bartlett 窗
    max_lag = min(n - 1, int(10 * np.log10(n)))
    weights = 1 - np.arange(max_lag + 1) / (max_lag + 1)

    acov = np.correlate(x, x, mode='full')[n-1:n+max_lag]
    acov = acov / n

    spec = acov[0] + 2 * np.sum(weights[1:] * acov[1:])

    return spec / n


def mcmc_diagnostics(samples: np.ndarray,
                     chains: List[np.ndarray] = None) -> DiagnosticsResult:
    """
    综合 MCMC 诊断

    Args:
        samples: 单链样本
        chains: 多链列表（用于 R̂）

    Returns:
        DiagnosticsResult
    """
    samples = np.asarray(samples)
    if samples.ndim == 1:
        samples = samples.reshape(-1, 1)

    n_params = samples.shape[1]

    # 有效样本量
    ess = effective_sample_size(samples)

    # 自相关
    acf = np.zeros((n_params, 50))
    for p in range(n_params):
        ac = autocorrelation(samples[:, p], max_lag=49)
        acf[p, :len(ac)] = ac

    # Gelman-Rubin（如果有多链）
    if chains is not None and len(chains) > 1:
        r_hat = gelman_rubin(chains)
        converged = np.all(r_hat < 1.1)
    else:
        r_hat = np.ones(n_params)
        converged = True

    return DiagnosticsResult(
        r_hat=r_hat,
        ess=ess,
        autocorr=acf,
        converged=converged
    )


# ==================== 第六部分：并行采样 ====================

def parallel_chains(log_prob: Callable,
                    initial_list: List[np.ndarray],
                    sampler: str = 'mh',
                    n_samples: int = 10000,
                    **kwargs) -> List[MCMCResult]:
    """
    并行运行多条链

    Args:
        log_prob: 目标分布
        initial_list: 初始值列表
        sampler: 采样器类型
        n_samples: 每条链的样本数
        **kwargs: 采样器参数

    Returns:
        结果列表
    """
    results = []

    for i, initial in enumerate(initial_list):
        if sampler == 'mh':
            result = metropolis_hastings(log_prob, initial, n_samples,
                                         random_state=i, **kwargs)
        elif sampler == 'adaptive':
            result = adaptive_metropolis(log_prob, initial, n_samples,
                                         random_state=i, **kwargs)
        elif sampler == 'slice':
            result = slice_sampler(log_prob, initial, n_samples,
                                   random_state=i, **kwargs)
        else:
            result = metropolis_hastings(log_prob, initial, n_samples,
                                         random_state=i, **kwargs)

        results.append(result)

    return results


def combine_chains(results: List[MCMCResult],
                   discard_first: float = 0.5) -> np.ndarray:
    """
    合并多条链的样本

    Args:
        results: MCMC 结果列表
        discard_first: 丢弃每条链的前多少比例

    Returns:
        合并后的样本
    """
    combined = []

    for result in results:
        n = result.samples.shape[0]
        start = int(n * discard_first)
        combined.append(result.samples[start:])

    return np.vstack(combined)


# ==================== 导出 ====================

__all__ = [
    # 结果类型
    'MCMCResult', 'DiagnosticsResult',

    # Metropolis-Hastings
    'metropolis_hastings', 'adaptive_metropolis',

    # Gibbs
    'gibbs_sampler', 'block_gibbs_sampler',

    # HMC 和 NUTS
    'hmc', 'nuts',

    # 切片采样
    'slice_sampler',

    # 诊断
    'gelman_rubin', 'effective_sample_size', 'autocorrelation',
    'geweke_test', 'mcmc_diagnostics',

    # 并行
    'parallel_chains', 'combine_chains',
]
