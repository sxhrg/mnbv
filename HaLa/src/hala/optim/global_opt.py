"""
HaLa 全局优化库

完全对标 MATLAB Global Optimization Toolbox 和 Mathematica NMinimize。

随机搜索方法：
- 纯随机搜索
- 多起点法（Multi-start）
- 拉丁超立方采样

进化算法：
- 遗传算法（GA）
- 差分进化（DE）
- 进化策略（ES）
- 协方差矩阵自适应进化策略（CMA-ES）

群体智能：
- 粒子群优化（PSO）
- 蚁群优化（ACO）
- 人工蜂群（ABC）
- 萤火虫算法（FA）

模拟退火：
- 经典模拟退火（SA）
- 自适应模拟退火
- 并行回火

贝叶斯优化：
- 高斯过程代理模型
- 采集函数（EI, PI, UCB）
- 序贯优化

直接搜索：
- Nelder-Mead 单纯形
- 模式搜索
- DIRECT 算法

参考：
- Nocedal & Wright: "Numerical Optimization"
- Goldberg: "Genetic Algorithms"
- Kennedy & Eberhart: "Particle Swarm Optimization"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict
import math

from .unconstrained import numerical_gradient, lbfgs


# ==================== 第一部分：随机搜索方法 ====================

def random_search(f: Callable, bounds: np.ndarray,
                  n_samples: int = 1000, seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    纯随机搜索

    在搜索空间内均匀采样，返回最佳点。

    Args:
        f: 目标函数
        bounds: 变量边界 [[lb1, ub1], [lb2, ub2], ...]
        n_samples: 采样数量
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)

    Examples:
        >>> f = lambda x: x[0]**2 + x[1]**2
        >>> bounds = np.array([[-5, 5], [-5, 5]])
        >>> x_opt, f_opt, _ = random_search(f, bounds)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    best_x = None
    best_f = np.inf
    all_samples = []

    for i in range(n_samples):
        x = lb + np.random.rand(n) * (ub - lb)
        fx = f(x)

        all_samples.append((x.copy(), fx))

        if fx < best_f:
            best_f = fx
            best_x = x.copy()

    return best_x, best_f, {
        'n_samples': n_samples,
        'all_samples': all_samples
    }


def multistart(f: Callable, bounds: np.ndarray,
               n_starts: int = 10, local_solver: str = 'lbfgs',
               tol: float = 1e-8, seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    多起点法

    从多个随机起点运行局部优化，返回最佳结果。

    Args:
        f: 目标函数
        bounds: 变量边界
        n_starts: 起点数量
        local_solver: 局部求解器
        tol: 局部优化容差
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    best_x = None
    best_f = np.inf
    all_results = []

    for i in range(n_starts):
        # 随机起点
        x0 = lb + np.random.rand(n) * (ub - lb)

        # 局部优化
        try:
            x_opt, f_opt, info = lbfgs(
                f, lambda x: numerical_gradient(f, x), x0,
                tol=tol, max_iter=1000
            )

            # 投影到边界内
            x_opt = np.clip(x_opt, lb, ub)
            f_opt = f(x_opt)

            all_results.append({
                'x0': x0.copy(),
                'x_opt': x_opt.copy(),
                'f_opt': f_opt,
                'converged': info['converged']
            })

            if f_opt < best_f:
                best_f = f_opt
                best_x = x_opt.copy()

        except Exception as e:
            all_results.append({
                'x0': x0.copy(),
                'error': str(e)
            })

    return best_x, best_f, {
        'n_starts': n_starts,
        'all_results': all_results
    }


def latin_hypercube_sampling(f: Callable, bounds: np.ndarray,
                              n_samples: int = 100,
                              seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    拉丁超立方采样

    使用拉丁超立方设计进行空间填充采样。

    Args:
        f: 目标函数
        bounds: 变量边界
        n_samples: 采样数量
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 生成拉丁超立方样本
    samples = np.zeros((n_samples, n))

    for j in range(n):
        # 每个维度分成 n_samples 个区间
        perm = np.random.permutation(n_samples)
        for i in range(n_samples):
            low = perm[i] / n_samples
            high = (perm[i] + 1) / n_samples
            samples[i, j] = lb[j] + (low + np.random.rand() * (high - low)) * (ub[j] - lb[j])

    # 评估所有样本
    best_x = None
    best_f = np.inf
    all_evals = []

    for i in range(n_samples):
        x = samples[i]
        fx = f(x)
        all_evals.append((x.copy(), fx))

        if fx < best_f:
            best_f = fx
            best_x = x.copy()

    return best_x, best_f, {
        'n_samples': n_samples,
        'samples': samples,
        'all_evals': all_evals
    }


# ==================== 第二部分：进化算法 ====================

def genetic_algorithm(f: Callable, bounds: np.ndarray,
                      pop_size: int = 50, n_generations: int = 100,
                      crossover_rate: float = 0.8, mutation_rate: float = 0.1,
                      elite_ratio: float = 0.1, selection: str = 'tournament',
                      seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    遗传算法（GA）

    Args:
        f: 目标函数
        bounds: 变量边界
        pop_size: 种群大小
        n_generations: 代数
        crossover_rate: 交叉概率
        mutation_rate: 变异概率
        elite_ratio: 精英比例
        selection: 选择方法 ('tournament', 'roulette')
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 初始化种群
    population = lb + np.random.rand(pop_size, n) * (ub - lb)
    fitness = np.array([f(ind) for ind in population])

    n_elite = max(1, int(pop_size * elite_ratio))
    history = []

    for gen in range(n_generations):
        # 记录历史
        best_idx = np.argmin(fitness)
        history.append({
            'generation': gen,
            'best_fitness': fitness[best_idx],
            'mean_fitness': np.mean(fitness),
            'best_individual': population[best_idx].copy()
        })

        # 精英选择
        elite_idx = np.argsort(fitness)[:n_elite]
        elite = population[elite_idx].copy()

        # 选择父代
        if selection == 'tournament':
            parents = _tournament_selection(population, fitness, pop_size - n_elite)
        else:
            parents = _roulette_selection(population, fitness, pop_size - n_elite)

        # 交叉
        offspring = []
        for i in range(0, len(parents) - 1, 2):
            if np.random.rand() < crossover_rate:
                child1, child2 = _sbx_crossover(parents[i], parents[i + 1], lb, ub)
            else:
                child1, child2 = parents[i].copy(), parents[i + 1].copy()
            offspring.extend([child1, child2])

        if len(offspring) < pop_size - n_elite:
            offspring.append(parents[-1].copy())

        offspring = np.array(offspring[:pop_size - n_elite])

        # 变异
        for i in range(len(offspring)):
            if np.random.rand() < mutation_rate:
                offspring[i] = _polynomial_mutation(offspring[i], lb, ub)

        # 组合新种群
        population = np.vstack([elite, offspring])
        fitness = np.array([f(ind) for ind in population])

    # 返回最佳个体
    best_idx = np.argmin(fitness)
    return population[best_idx], fitness[best_idx], {
        'n_generations': n_generations,
        'pop_size': pop_size,
        'history': history
    }


def _tournament_selection(population: np.ndarray, fitness: np.ndarray,
                           n_select: int, k: int = 3) -> np.ndarray:
    """锦标赛选择"""
    selected = []
    pop_size = len(population)

    for _ in range(n_select):
        candidates = np.random.choice(pop_size, size=min(k, pop_size), replace=False)
        winner = candidates[np.argmin(fitness[candidates])]
        selected.append(population[winner].copy())

    return np.array(selected)


def _roulette_selection(population: np.ndarray, fitness: np.ndarray,
                         n_select: int) -> np.ndarray:
    """轮盘赌选择"""
    # 转换为最大化问题
    max_fit = np.max(fitness)
    adjusted = max_fit - fitness + 1e-6
    probs = adjusted / np.sum(adjusted)

    indices = np.random.choice(len(population), size=n_select, p=probs)
    return population[indices].copy()


def _sbx_crossover(p1: np.ndarray, p2: np.ndarray,
                    lb: np.ndarray, ub: np.ndarray, eta: float = 20) -> Tuple[np.ndarray, np.ndarray]:
    """模拟二进制交叉（SBX）"""
    n = len(p1)
    c1, c2 = p1.copy(), p2.copy()

    for i in range(n):
        if np.random.rand() < 0.5:
            if abs(p1[i] - p2[i]) > 1e-14:
                if p1[i] < p2[i]:
                    y1, y2 = p1[i], p2[i]
                else:
                    y1, y2 = p2[i], p1[i]

                beta = 1.0 + 2.0 * (y1 - lb[i]) / (y2 - y1)
                alpha = 2.0 - beta ** (-(eta + 1))
                u = np.random.rand()

                if u <= 1.0 / alpha:
                    beta_q = (u * alpha) ** (1.0 / (eta + 1))
                else:
                    beta_q = (1.0 / (2.0 - u * alpha)) ** (1.0 / (eta + 1))

                c1[i] = 0.5 * ((y1 + y2) - beta_q * (y2 - y1))
                c2[i] = 0.5 * ((y1 + y2) + beta_q * (y2 - y1))

                c1[i] = np.clip(c1[i], lb[i], ub[i])
                c2[i] = np.clip(c2[i], lb[i], ub[i])

    return c1, c2


def _polynomial_mutation(x: np.ndarray, lb: np.ndarray, ub: np.ndarray,
                          eta: float = 20) -> np.ndarray:
    """多项式变异"""
    n = len(x)
    y = x.copy()

    for i in range(n):
        if np.random.rand() < 1.0 / n:
            delta1 = (y[i] - lb[i]) / (ub[i] - lb[i])
            delta2 = (ub[i] - y[i]) / (ub[i] - lb[i])

            u = np.random.rand()
            if u < 0.5:
                xy = 1.0 - delta1
                val = 2.0 * u + (1.0 - 2.0 * u) * (xy ** (eta + 1))
                delta_q = val ** (1.0 / (eta + 1)) - 1.0
            else:
                xy = 1.0 - delta2
                val = 2.0 * (1.0 - u) + 2.0 * (u - 0.5) * (xy ** (eta + 1))
                delta_q = 1.0 - val ** (1.0 / (eta + 1))

            y[i] = y[i] + delta_q * (ub[i] - lb[i])
            y[i] = np.clip(y[i], lb[i], ub[i])

    return y


def differential_evolution(f: Callable, bounds: np.ndarray,
                            pop_size: int = 50, n_generations: int = 100,
                            F: float = 0.8, CR: float = 0.9,
                            strategy: str = 'best/1/bin',
                            seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    差分进化（DE）

    Args:
        f: 目标函数
        bounds: 变量边界
        pop_size: 种群大小
        n_generations: 代数
        F: 缩放因子
        CR: 交叉概率
        strategy: 变异策略
            - 'rand/1/bin': DE/rand/1/bin
            - 'best/1/bin': DE/best/1/bin
            - 'best/2/bin': DE/best/2/bin
            - 'rand-to-best/1/bin': DE/rand-to-best/1/bin
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 初始化种群
    population = lb + np.random.rand(pop_size, n) * (ub - lb)
    fitness = np.array([f(ind) for ind in population])

    history = []

    for gen in range(n_generations):
        best_idx = np.argmin(fitness)

        history.append({
            'generation': gen,
            'best_fitness': fitness[best_idx],
            'mean_fitness': np.mean(fitness)
        })

        for i in range(pop_size):
            # 变异
            if 'rand/1' in strategy:
                idxs = np.random.choice([j for j in range(pop_size) if j != i], 3, replace=False)
                mutant = population[idxs[0]] + F * (population[idxs[1]] - population[idxs[2]])

            elif 'best/1' in strategy:
                idxs = np.random.choice([j for j in range(pop_size) if j != i and j != best_idx], 2, replace=False)
                mutant = population[best_idx] + F * (population[idxs[0]] - population[idxs[1]])

            elif 'best/2' in strategy:
                idxs = np.random.choice([j for j in range(pop_size) if j != i and j != best_idx], 4, replace=False)
                mutant = population[best_idx] + F * (population[idxs[0]] - population[idxs[1]]) + \
                         F * (population[idxs[2]] - population[idxs[3]])

            elif 'rand-to-best/1' in strategy:
                idxs = np.random.choice([j for j in range(pop_size) if j != i], 2, replace=False)
                mutant = population[i] + F * (population[best_idx] - population[i]) + \
                         F * (population[idxs[0]] - population[idxs[1]])

            else:
                idxs = np.random.choice([j for j in range(pop_size) if j != i], 3, replace=False)
                mutant = population[idxs[0]] + F * (population[idxs[1]] - population[idxs[2]])

            # 边界处理
            mutant = np.clip(mutant, lb, ub)

            # 交叉
            trial = population[i].copy()
            j_rand = np.random.randint(n)
            for j in range(n):
                if np.random.rand() < CR or j == j_rand:
                    trial[j] = mutant[j]

            # 选择
            trial_fitness = f(trial)
            if trial_fitness < fitness[i]:
                population[i] = trial
                fitness[i] = trial_fitness

    best_idx = np.argmin(fitness)
    return population[best_idx], fitness[best_idx], {
        'n_generations': n_generations,
        'pop_size': pop_size,
        'history': history
    }


def cma_es(f: Callable, x0: np.ndarray, sigma0: float = 0.5,
           bounds: np.ndarray = None, max_iter: int = 1000,
           tol: float = 1e-8, seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    协方差矩阵自适应进化策略（CMA-ES）

    Args:
        f: 目标函数
        x0: 初始均值
        sigma0: 初始步长
        bounds: 变量边界（可选）
        max_iter: 最大迭代次数
        tol: 收敛容差
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    x0 = np.asarray(x0, dtype=np.float64)
    n = len(x0)

    # 策略参数
    lam = 4 + int(3 * np.log(n))  # 种群大小
    mu = lam // 2  # 父代数量

    # 权重
    weights = np.log(mu + 0.5) - np.log(np.arange(1, mu + 1))
    weights = weights / np.sum(weights)
    mu_eff = 1.0 / np.sum(weights ** 2)

    # 自适应参数
    cc = (4 + mu_eff / n) / (n + 4 + 2 * mu_eff / n)
    cs = (mu_eff + 2) / (n + mu_eff + 5)
    c1 = 2 / ((n + 1.3) ** 2 + mu_eff)
    cmu = min(1 - c1, 2 * (mu_eff - 2 + 1 / mu_eff) / ((n + 2) ** 2 + mu_eff))
    damps = 1 + 2 * max(0, np.sqrt((mu_eff - 1) / (n + 1)) - 1) + cs

    # 初始化
    xmean = x0.copy()
    sigma = sigma0
    C = np.eye(n)
    pc = np.zeros(n)
    ps = np.zeros(n)
    B = np.eye(n)
    D = np.ones(n)
    invsqrtC = np.eye(n)

    chiN = np.sqrt(n) * (1 - 1 / (4 * n) + 1 / (21 * n ** 2))

    history = []
    best_x = x0.copy()
    best_f = f(x0)

    for iteration in range(max_iter):
        # 生成后代
        arz = np.random.randn(lam, n)
        arx = np.zeros((lam, n))

        for k in range(lam):
            arx[k] = xmean + sigma * (B @ (D * arz[k]))

        # 边界处理
        if bounds is not None:
            lb = bounds[:, 0]
            ub = bounds[:, 1]
            arx = np.clip(arx, lb, ub)

        # 评估
        arfitness = np.array([f(x) for x in arx])

        # 更新最佳
        min_idx = np.argmin(arfitness)
        if arfitness[min_idx] < best_f:
            best_f = arfitness[min_idx]
            best_x = arx[min_idx].copy()

        # 排序
        arindex = np.argsort(arfitness)
        arfitness = arfitness[arindex]

        history.append({
            'iteration': iteration,
            'best_fitness': best_f,
            'sigma': sigma
        })

        # 检查收敛
        if sigma < tol:
            break

        # 更新均值
        xold = xmean.copy()
        xmean = np.zeros(n)
        for k in range(mu):
            xmean += weights[k] * arx[arindex[k]]

        # 更新进化路径
        ps = (1 - cs) * ps + np.sqrt(cs * (2 - cs) * mu_eff) * invsqrtC @ (xmean - xold) / sigma

        hsig = np.linalg.norm(ps) / np.sqrt(1 - (1 - cs) ** (2 * (iteration + 1))) / chiN < 1.4 + 2 / (n + 1)
        hsig = 1.0 if hsig else 0.0

        pc = (1 - cc) * pc + hsig * np.sqrt(cc * (2 - cc) * mu_eff) * (xmean - xold) / sigma

        # 更新协方差矩阵
        artmp = np.zeros((mu, n))
        for k in range(mu):
            artmp[k] = (arx[arindex[k]] - xold) / sigma

        C = (1 - c1 - cmu) * C + \
            c1 * (np.outer(pc, pc) + (1 - hsig) * cc * (2 - cc) * C) + \
            cmu * np.sum([weights[k] * np.outer(artmp[k], artmp[k]) for k in range(mu)], axis=0)

        # 更新步长
        sigma = sigma * np.exp((cs / damps) * (np.linalg.norm(ps) / chiN - 1))

        # 分解协方差矩阵
        if iteration % (n / 10) < 1:
            C = np.triu(C) + np.triu(C, 1).T
            try:
                D, B = np.linalg.eigh(C)
                D = np.sqrt(np.maximum(D, 1e-20))
                invsqrtC = B @ np.diag(1.0 / D) @ B.T
            except np.linalg.LinAlgError:
                pass

    return best_x, best_f, {
        'iterations': iteration + 1,
        'sigma': sigma,
        'history': history
    }


def evolution_strategy(f: Callable, bounds: np.ndarray,
                       mu: int = 10, lam: int = 50,
                       n_generations: int = 100, sigma0: float = 0.5,
                       seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    (μ, λ)-进化策略

    Args:
        f: 目标函数
        bounds: 变量边界
        mu: 父代数量
        lam: 后代数量
        n_generations: 代数
        sigma0: 初始变异强度
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 初始化
    population = lb + np.random.rand(mu, n) * (ub - lb)
    sigmas = np.full(mu, sigma0)
    fitness = np.array([f(ind) for ind in population])

    tau = 1.0 / np.sqrt(2 * n)
    tau_prime = 1.0 / np.sqrt(2 * np.sqrt(n))

    history = []

    for gen in range(n_generations):
        best_idx = np.argmin(fitness)
        history.append({
            'generation': gen,
            'best_fitness': fitness[best_idx],
            'mean_fitness': np.mean(fitness)
        })

        # 生成后代
        offspring = []
        offspring_sigmas = []
        offspring_fitness = []

        for _ in range(lam):
            # 随机选择父代
            parent_idx = np.random.randint(mu)
            parent = population[parent_idx]
            parent_sigma = sigmas[parent_idx]

            # 变异步长
            new_sigma = parent_sigma * np.exp(tau_prime * np.random.randn() +
                                               tau * np.random.randn())
            new_sigma = max(new_sigma, 1e-10)

            # 变异个体
            child = parent + new_sigma * np.random.randn(n)
            child = np.clip(child, lb, ub)

            offspring.append(child)
            offspring_sigmas.append(new_sigma)
            offspring_fitness.append(f(child))

        # (μ, λ) 选择：只从后代中选择
        offspring = np.array(offspring)
        offspring_sigmas = np.array(offspring_sigmas)
        offspring_fitness = np.array(offspring_fitness)

        indices = np.argsort(offspring_fitness)[:mu]
        population = offspring[indices]
        sigmas = offspring_sigmas[indices]
        fitness = offspring_fitness[indices]

    best_idx = np.argmin(fitness)
    return population[best_idx], fitness[best_idx], {
        'n_generations': n_generations,
        'history': history
    }


# ==================== 第三部分：群体智能 ====================

def particle_swarm(f: Callable, bounds: np.ndarray,
                   n_particles: int = 30, n_iterations: int = 100,
                   w: float = 0.7, c1: float = 1.5, c2: float = 1.5,
                   seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    粒子群优化（PSO）

    Args:
        f: 目标函数
        bounds: 变量边界
        n_particles: 粒子数量
        n_iterations: 迭代次数
        w: 惯性权重
        c1: 认知系数
        c2: 社会系数
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 初始化粒子
    positions = lb + np.random.rand(n_particles, n) * (ub - lb)
    velocities = np.random.rand(n_particles, n) * (ub - lb) * 0.1

    # 评估
    fitness = np.array([f(p) for p in positions])

    # 个体最优
    pbest = positions.copy()
    pbest_fitness = fitness.copy()

    # 全局最优
    gbest_idx = np.argmin(fitness)
    gbest = positions[gbest_idx].copy()
    gbest_fitness = fitness[gbest_idx]

    history = []

    for iteration in range(n_iterations):
        history.append({
            'iteration': iteration,
            'best_fitness': gbest_fitness,
            'mean_fitness': np.mean(fitness)
        })

        for i in range(n_particles):
            # 更新速度
            r1, r2 = np.random.rand(n), np.random.rand(n)
            velocities[i] = (w * velocities[i] +
                            c1 * r1 * (pbest[i] - positions[i]) +
                            c2 * r2 * (gbest - positions[i]))

            # 更新位置
            positions[i] = positions[i] + velocities[i]
            positions[i] = np.clip(positions[i], lb, ub)

            # 评估
            fitness[i] = f(positions[i])

            # 更新个体最优
            if fitness[i] < pbest_fitness[i]:
                pbest[i] = positions[i].copy()
                pbest_fitness[i] = fitness[i]

                # 更新全局最优
                if fitness[i] < gbest_fitness:
                    gbest = positions[i].copy()
                    gbest_fitness = fitness[i]

    return gbest, gbest_fitness, {
        'n_iterations': n_iterations,
        'n_particles': n_particles,
        'history': history
    }


def artificial_bee_colony(f: Callable, bounds: np.ndarray,
                          n_bees: int = 30, n_iterations: int = 100,
                          limit: int = None, seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    人工蜂群算法（ABC）

    Args:
        f: 目标函数
        bounds: 变量边界
        n_bees: 蜜蜂数量
        n_iterations: 迭代次数
        limit: 放弃阈值
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    if limit is None:
        limit = n_bees * n

    # 初始化食物源
    food_sources = lb + np.random.rand(n_bees, n) * (ub - lb)
    fitness = np.array([f(fs) for fs in food_sources])
    trials = np.zeros(n_bees, dtype=int)

    # 最佳解
    best_idx = np.argmin(fitness)
    best_solution = food_sources[best_idx].copy()
    best_fitness = fitness[best_idx]

    history = []

    for iteration in range(n_iterations):
        # 雇佣蜂阶段
        for i in range(n_bees):
            # 选择邻居
            k = np.random.choice([j for j in range(n_bees) if j != i])
            j = np.random.randint(n)

            # 生成新解
            phi = np.random.uniform(-1, 1)
            new_solution = food_sources[i].copy()
            new_solution[j] = food_sources[i, j] + phi * (food_sources[i, j] - food_sources[k, j])
            new_solution = np.clip(new_solution, lb, ub)

            new_fitness = f(new_solution)

            # 贪婪选择
            if new_fitness < fitness[i]:
                food_sources[i] = new_solution
                fitness[i] = new_fitness
                trials[i] = 0

                if new_fitness < best_fitness:
                    best_solution = new_solution.copy()
                    best_fitness = new_fitness
            else:
                trials[i] += 1

        # 观察蜂阶段
        # 计算适应度概率
        fit_values = 1.0 / (1.0 + fitness)
        probs = fit_values / np.sum(fit_values)

        for i in range(n_bees):
            # 轮盘赌选择
            selected = np.random.choice(n_bees, p=probs)

            k = np.random.choice([j for j in range(n_bees) if j != selected])
            j = np.random.randint(n)

            phi = np.random.uniform(-1, 1)
            new_solution = food_sources[selected].copy()
            new_solution[j] = food_sources[selected, j] + phi * (food_sources[selected, j] - food_sources[k, j])
            new_solution = np.clip(new_solution, lb, ub)

            new_fitness = f(new_solution)

            if new_fitness < fitness[selected]:
                food_sources[selected] = new_solution
                fitness[selected] = new_fitness
                trials[selected] = 0

                if new_fitness < best_fitness:
                    best_solution = new_solution.copy()
                    best_fitness = new_fitness
            else:
                trials[selected] += 1

        # 侦查蜂阶段
        for i in range(n_bees):
            if trials[i] > limit:
                food_sources[i] = lb + np.random.rand(n) * (ub - lb)
                fitness[i] = f(food_sources[i])
                trials[i] = 0

        history.append({
            'iteration': iteration,
            'best_fitness': best_fitness,
            'mean_fitness': np.mean(fitness)
        })

    return best_solution, best_fitness, {
        'n_iterations': n_iterations,
        'n_bees': n_bees,
        'history': history
    }


def firefly_algorithm(f: Callable, bounds: np.ndarray,
                      n_fireflies: int = 25, n_iterations: int = 100,
                      alpha: float = 0.5, beta0: float = 1.0, gamma: float = 1.0,
                      seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    萤火虫算法（FA）

    Args:
        f: 目标函数
        bounds: 变量边界
        n_fireflies: 萤火虫数量
        n_iterations: 迭代次数
        alpha: 随机参数
        beta0: 初始吸引力
        gamma: 光吸收系数
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 初始化萤火虫
    fireflies = lb + np.random.rand(n_fireflies, n) * (ub - lb)
    intensity = np.array([f(ff) for ff in fireflies])

    # 最佳解
    best_idx = np.argmin(intensity)
    best_solution = fireflies[best_idx].copy()
    best_intensity = intensity[best_idx]

    history = []

    for iteration in range(n_iterations):
        # 减小 alpha
        alpha_t = alpha * (0.9 ** iteration)

        for i in range(n_fireflies):
            for j in range(n_fireflies):
                if intensity[j] < intensity[i]:
                    # 计算距离
                    r = np.linalg.norm(fireflies[i] - fireflies[j])

                    # 计算吸引力
                    beta = beta0 * np.exp(-gamma * r ** 2)

                    # 移动
                    fireflies[i] = fireflies[i] + beta * (fireflies[j] - fireflies[i]) + \
                                   alpha_t * (np.random.rand(n) - 0.5) * (ub - lb)
                    fireflies[i] = np.clip(fireflies[i], lb, ub)

                    # 更新亮度
                    intensity[i] = f(fireflies[i])

        # 更新最佳
        min_idx = np.argmin(intensity)
        if intensity[min_idx] < best_intensity:
            best_solution = fireflies[min_idx].copy()
            best_intensity = intensity[min_idx]

        history.append({
            'iteration': iteration,
            'best_fitness': best_intensity,
            'mean_fitness': np.mean(intensity)
        })

    return best_solution, best_intensity, {
        'n_iterations': n_iterations,
        'n_fireflies': n_fireflies,
        'history': history
    }


# ==================== 第四部分：模拟退火 ====================

def simulated_annealing(f: Callable, x0: np.ndarray,
                        bounds: np.ndarray = None, T0: float = 1000.0,
                        T_min: float = 1e-8, alpha: float = 0.95,
                        max_iter: int = 10000, n_neighbors: int = 1,
                        seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    模拟退火（SA）

    Args:
        f: 目标函数
        x0: 初始解
        bounds: 变量边界
        T0: 初始温度
        T_min: 最低温度
        alpha: 冷却系数
        max_iter: 最大迭代次数
        n_neighbors: 每温度产生的邻居数
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    x0 = np.asarray(x0, dtype=np.float64)
    n = len(x0)

    if bounds is not None:
        bounds = np.asarray(bounds, dtype=np.float64)
        lb = bounds[:, 0]
        ub = bounds[:, 1]
    else:
        lb = np.full(n, -np.inf)
        ub = np.full(n, np.inf)

    # 初始化
    x = x0.copy()
    fx = f(x)

    best_x = x.copy()
    best_f = fx

    T = T0
    history = []

    for iteration in range(max_iter):
        for _ in range(n_neighbors):
            # 生成邻居
            step_size = T / T0 * 0.1 * (ub - lb)
            step_size = np.where(np.isinf(step_size), 1.0, step_size)

            x_new = x + np.random.randn(n) * step_size
            x_new = np.clip(x_new, lb, ub)

            fx_new = f(x_new)

            # Metropolis 准则
            delta = fx_new - fx

            if delta < 0 or np.random.rand() < np.exp(-delta / T):
                x = x_new
                fx = fx_new

                if fx < best_f:
                    best_x = x.copy()
                    best_f = fx

        history.append({
            'iteration': iteration,
            'temperature': T,
            'current_fitness': fx,
            'best_fitness': best_f
        })

        # 冷却
        T = T * alpha

        if T < T_min:
            break

    return best_x, best_f, {
        'iterations': iteration + 1,
        'final_temperature': T,
        'history': history
    }


def adaptive_simulated_annealing(f: Callable, x0: np.ndarray,
                                  bounds: np.ndarray = None,
                                  max_iter: int = 10000,
                                  seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    自适应模拟退火（ASA）

    Args:
        f: 目标函数
        x0: 初始解
        bounds: 变量边界
        max_iter: 最大迭代次数
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    x0 = np.asarray(x0, dtype=np.float64)
    n = len(x0)

    if bounds is not None:
        bounds = np.asarray(bounds, dtype=np.float64)
        lb = bounds[:, 0]
        ub = bounds[:, 1]
    else:
        lb = np.full(n, -np.inf)
        ub = np.full(n, np.inf)

    # 初始化
    x = x0.copy()
    fx = f(x)

    best_x = x.copy()
    best_f = fx

    # 每个维度的温度
    T = np.ones(n)
    c = np.ones(n) * 2.0

    history = []
    accepted = np.zeros(n)
    n_accept_total = 0
    n_steps = 100

    for iteration in range(max_iter):
        for step in range(n_steps):
            # 选择维度
            i = np.random.randint(n)

            # 生成邻居
            u = np.random.rand()
            y = np.sign(u - 0.5) * T[i] * ((1 + 1 / T[i]) ** abs(2 * u - 1) - 1)

            x_new = x.copy()
            x_new[i] = x[i] + y * (ub[i] - lb[i])
            x_new[i] = np.clip(x_new[i], lb[i], ub[i])

            fx_new = f(x_new)
            delta = fx_new - fx

            if delta < 0 or np.random.rand() < np.exp(-delta / T[i]):
                x = x_new
                fx = fx_new
                accepted[i] += 1
                n_accept_total += 1

                if fx < best_f:
                    best_x = x.copy()
                    best_f = fx

        # 更新步长参数
        for i in range(n):
            if accepted[i] > 0.6 * n_steps / n:
                c[i] *= 1 + 2 * (accepted[i] / n_steps * n - 0.6) / 0.4
            elif accepted[i] < 0.4 * n_steps / n:
                c[i] /= 1 + 2 * (0.4 - accepted[i] / n_steps * n) / 0.4
            c[i] = np.clip(c[i], 0.5, 100)

        accepted = np.zeros(n)

        # 冷却
        for i in range(n):
            T[i] = T[i] * np.exp(-c[i] * (iteration + 1) ** (-1 / n))

        history.append({
            'iteration': iteration,
            'temperature': np.mean(T),
            'best_fitness': best_f
        })

    return best_x, best_f, {
        'iterations': max_iter,
        'final_temperature': np.mean(T),
        'history': history
    }


# ==================== 第五部分：直接搜索 ====================

def nelder_mead(f: Callable, x0: np.ndarray,
                tol: float = 1e-8, max_iter: int = 1000,
                alpha: float = 1.0, gamma: float = 2.0,
                rho: float = 0.5, sigma: float = 0.5) -> Tuple[np.ndarray, float, dict]:
    """
    Nelder-Mead 单纯形法

    Args:
        f: 目标函数
        x0: 初始点
        tol: 收敛容差
        max_iter: 最大迭代次数
        alpha: 反射系数
        gamma: 扩展系数
        rho: 收缩系数
        sigma: 缩小系数

    Returns:
        (x_opt, f_opt, info)
    """
    x0 = np.asarray(x0, dtype=np.float64)
    n = len(x0)

    # 初始化单纯形
    simplex = np.zeros((n + 1, n))
    simplex[0] = x0

    for i in range(n):
        simplex[i + 1] = x0.copy()
        if x0[i] != 0:
            simplex[i + 1, i] = x0[i] * 1.05
        else:
            simplex[i + 1, i] = 0.05

    # 评估
    f_values = np.array([f(x) for x in simplex])

    history = []

    for iteration in range(max_iter):
        # 排序
        order = np.argsort(f_values)
        simplex = simplex[order]
        f_values = f_values[order]

        history.append({
            'iteration': iteration,
            'best_fitness': f_values[0],
            'simplex_size': np.max([np.linalg.norm(simplex[i] - simplex[0]) for i in range(1, n + 1)])
        })

        # 检查收敛
        if np.max([np.linalg.norm(simplex[i] - simplex[0]) for i in range(1, n + 1)]) < tol:
            break

        # 质心（不包括最差点）
        centroid = np.mean(simplex[:-1], axis=0)

        # 反射
        x_r = centroid + alpha * (centroid - simplex[-1])
        f_r = f(x_r)

        if f_values[0] <= f_r < f_values[-2]:
            simplex[-1] = x_r
            f_values[-1] = f_r
            continue

        # 扩展
        if f_r < f_values[0]:
            x_e = centroid + gamma * (x_r - centroid)
            f_e = f(x_e)

            if f_e < f_r:
                simplex[-1] = x_e
                f_values[-1] = f_e
            else:
                simplex[-1] = x_r
                f_values[-1] = f_r
            continue

        # 收缩
        if f_r < f_values[-1]:
            x_c = centroid + rho * (x_r - centroid)
        else:
            x_c = centroid + rho * (simplex[-1] - centroid)

        f_c = f(x_c)

        if f_c < min(f_r, f_values[-1]):
            simplex[-1] = x_c
            f_values[-1] = f_c
            continue

        # 缩小
        for i in range(1, n + 1):
            simplex[i] = simplex[0] + sigma * (simplex[i] - simplex[0])
            f_values[i] = f(simplex[i])

    order = np.argsort(f_values)
    return simplex[order[0]], f_values[order[0]], {
        'iterations': iteration + 1,
        'history': history
    }


def pattern_search(f: Callable, x0: np.ndarray,
                   bounds: np.ndarray = None, step: float = 1.0,
                   tol: float = 1e-8, max_iter: int = 10000) -> Tuple[np.ndarray, float, dict]:
    """
    模式搜索（Pattern Search）

    Args:
        f: 目标函数
        x0: 初始点
        bounds: 变量边界
        step: 初始步长
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    x0 = np.asarray(x0, dtype=np.float64)
    n = len(x0)

    if bounds is not None:
        bounds = np.asarray(bounds, dtype=np.float64)
        lb = bounds[:, 0]
        ub = bounds[:, 1]
    else:
        lb = np.full(n, -np.inf)
        ub = np.full(n, np.inf)

    x = x0.copy()
    fx = f(x)

    # 搜索方向（坐标方向）
    directions = np.vstack([np.eye(n), -np.eye(n)])

    history = []

    for iteration in range(max_iter):
        history.append({
            'iteration': iteration,
            'step': step,
            'fitness': fx
        })

        if step < tol:
            break

        improved = False

        for d in directions:
            x_new = x + step * d
            x_new = np.clip(x_new, lb, ub)
            fx_new = f(x_new)

            if fx_new < fx:
                x = x_new
                fx = fx_new
                improved = True
                break

        if not improved:
            step *= 0.5

    return x, fx, {
        'iterations': iteration + 1,
        'final_step': step,
        'history': history
    }


def direct(f: Callable, bounds: np.ndarray,
           max_iter: int = 100, max_evals: int = 1000,
           tol: float = 1e-8) -> Tuple[np.ndarray, float, dict]:
    """
    DIRECT 算法（Dividing Rectangles）

    Args:
        f: 目标函数
        bounds: 变量边界
        max_iter: 最大迭代次数
        max_evals: 最大函数评估次数
        tol: 收敛容差

    Returns:
        (x_opt, f_opt, info)
    """
    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 归一化到 [0, 1]^n
    def f_normalized(x):
        x_orig = lb + x * (ub - lb)
        return f(x_orig)

    # 初始矩形
    center = np.full(n, 0.5)
    size = np.ones(n)

    rectangles = [{
        'center': center.copy(),
        'size': size.copy(),
        'f_value': f_normalized(center)
    }]

    n_evals = 1
    best_x = center.copy()
    best_f = rectangles[0]['f_value']

    history = []

    for iteration in range(max_iter):
        if n_evals >= max_evals:
            break

        # 识别潜在最优矩形
        potentially_optimal = _identify_potentially_optimal(rectangles)

        for rect_idx in potentially_optimal:
            rect = rectangles[rect_idx]

            # 找最长维度
            max_dim = np.argmax(rect['size'])
            delta = rect['size'][max_dim] / 3.0

            # 沿最长维度分割
            new_rects = []

            for direction in [-1, 1]:
                new_center = rect['center'].copy()
                new_center[max_dim] += direction * delta

                new_size = rect['size'].copy()
                new_size[max_dim] = delta

                new_f = f_normalized(new_center)
                n_evals += 1

                new_rects.append({
                    'center': new_center,
                    'size': new_size,
                    'f_value': new_f
                })

                if new_f < best_f:
                    best_f = new_f
                    best_x = new_center.copy()

            # 更新原矩形
            rect['size'][max_dim] = delta

            rectangles.extend(new_rects)

        history.append({
            'iteration': iteration,
            'n_rectangles': len(rectangles),
            'n_evals': n_evals,
            'best_fitness': best_f
        })

    # 转换回原坐标
    best_x_orig = lb + best_x * (ub - lb)

    return best_x_orig, best_f, {
        'iterations': iteration + 1,
        'n_evals': n_evals,
        'n_rectangles': len(rectangles),
        'history': history
    }


def _identify_potentially_optimal(rectangles: List[dict]) -> List[int]:
    """识别潜在最优矩形"""
    n_rects = len(rectangles)

    if n_rects == 0:
        return []

    # 计算每个矩形的尺寸度量
    sizes = np.array([np.max(r['size']) for r in rectangles])
    f_values = np.array([r['f_value'] for r in rectangles])

    f_min = np.min(f_values)

    # 简化的选择：选择每个尺寸级别中最优的矩形
    unique_sizes = np.unique(sizes)
    potentially_optimal = []

    for s in unique_sizes:
        mask = sizes == s
        indices = np.where(mask)[0]
        best_in_size = indices[np.argmin(f_values[indices])]
        potentially_optimal.append(best_in_size)

    return potentially_optimal


# ==================== 第六部分：贝叶斯优化 ====================

def bayesian_optimization(f: Callable, bounds: np.ndarray,
                          n_init: int = 5, n_iter: int = 25,
                          acquisition: str = 'ei', xi: float = 0.01,
                          seed: int = None) -> Tuple[np.ndarray, float, dict]:
    """
    贝叶斯优化

    使用高斯过程代理模型和采集函数进行序贯优化。

    Args:
        f: 目标函数
        bounds: 变量边界
        n_init: 初始样本数
        n_iter: 优化迭代数
        acquisition: 采集函数 ('ei', 'pi', 'ucb')
        xi: 探索参数
        seed: 随机种子

    Returns:
        (x_opt, f_opt, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    # 初始采样
    X = lb + np.random.rand(n_init, n) * (ub - lb)
    y = np.array([f(x) for x in X])

    best_idx = np.argmin(y)
    best_x = X[best_idx].copy()
    best_f = y[best_idx]

    history = []

    for iteration in range(n_iter):
        # 拟合高斯过程
        gp_params = _fit_gaussian_process(X, y)

        # 优化采集函数
        x_next = _optimize_acquisition(
            gp_params, X, y, bounds, acquisition, xi
        )

        # 评估新点
        y_next = f(x_next)

        # 更新数据
        X = np.vstack([X, x_next])
        y = np.append(y, y_next)

        if y_next < best_f:
            best_f = y_next
            best_x = x_next.copy()

        history.append({
            'iteration': iteration,
            'x': x_next.copy(),
            'y': y_next,
            'best_f': best_f
        })

    return best_x, best_f, {
        'n_init': n_init,
        'n_iter': n_iter,
        'X': X,
        'y': y,
        'history': history
    }


def _fit_gaussian_process(X: np.ndarray, y: np.ndarray) -> dict:
    """拟合高斯过程（简化版）"""
    n_samples = len(y)
    n_features = X.shape[1]

    # 使用 RBF 核
    length_scale = np.std(X, axis=0) + 1e-6

    # 计算核矩阵
    K = np.zeros((n_samples, n_samples))
    for i in range(n_samples):
        for j in range(n_samples):
            diff = (X[i] - X[j]) / length_scale
            K[i, j] = np.exp(-0.5 * np.sum(diff ** 2))

    # 添加噪声
    K += 1e-6 * np.eye(n_samples)

    # 求逆
    try:
        K_inv = np.linalg.inv(K)
    except np.linalg.LinAlgError:
        K_inv = np.linalg.pinv(K)

    return {
        'X': X,
        'y': y,
        'K_inv': K_inv,
        'length_scale': length_scale
    }


def _gp_predict(x: np.ndarray, gp_params: dict) -> Tuple[float, float]:
    """高斯过程预测"""
    X = gp_params['X']
    y = gp_params['y']
    K_inv = gp_params['K_inv']
    length_scale = gp_params['length_scale']

    n_samples = len(y)

    # 计算 k(x, X)
    k_star = np.zeros(n_samples)
    for i in range(n_samples):
        diff = (x - X[i]) / length_scale
        k_star[i] = np.exp(-0.5 * np.sum(diff ** 2))

    # 预测均值
    mu = k_star @ K_inv @ y

    # 预测方差
    k_xx = 1.0  # k(x, x)
    var = k_xx - k_star @ K_inv @ k_star
    var = max(var, 1e-10)
    sigma = np.sqrt(var)

    return mu, sigma


def _optimize_acquisition(gp_params: dict, X: np.ndarray, y: np.ndarray,
                          bounds: np.ndarray, acquisition: str, xi: float) -> np.ndarray:
    """优化采集函数"""
    n = len(bounds)
    lb = bounds[:, 0]
    ub = bounds[:, 1]

    y_best = np.min(y)

    def neg_acquisition(x):
        mu, sigma = _gp_predict(x, gp_params)

        if acquisition == 'ei':
            # Expected Improvement
            if sigma < 1e-10:
                return 0.0
            z = (y_best - mu - xi) / sigma
            ei = (y_best - mu - xi) * _standard_normal_cdf(z) + sigma * _standard_normal_pdf(z)
            return -ei

        elif acquisition == 'pi':
            # Probability of Improvement
            if sigma < 1e-10:
                return 0.0 if mu < y_best else 1.0
            z = (y_best - mu - xi) / sigma
            return -_standard_normal_cdf(z)

        elif acquisition == 'ucb':
            # Upper Confidence Bound (for minimization, use LCB)
            return mu - xi * sigma

        else:
            return mu

    # 多起点优化
    best_x = None
    best_acq = np.inf

    for _ in range(10):
        x0 = lb + np.random.rand(n) * (ub - lb)

        # 简单梯度下降
        x = x0.copy()
        lr = 0.1

        for _ in range(50):
            grad = numerical_gradient(neg_acquisition, x)
            x = x - lr * grad
            x = np.clip(x, lb, ub)

        acq = neg_acquisition(x)
        if acq < best_acq:
            best_acq = acq
            best_x = x.copy()

    return best_x


def _standard_normal_pdf(x: float) -> float:
    """标准正态分布 PDF"""
    return np.exp(-0.5 * x ** 2) / np.sqrt(2 * np.pi)


def _standard_normal_cdf(x: float) -> float:
    """标准正态分布 CDF"""
    return 0.5 * (1 + math.erf(x / np.sqrt(2)))


# ==================== 第七部分：高级接口 ====================

def global_minimize(f: Callable, bounds: np.ndarray,
                    method: str = 'de', tol: float = 1e-8,
                    max_iter: int = 100, seed: int = None,
                    **options) -> Tuple[np.ndarray, float, dict]:
    """
    通用全局优化接口

    Args:
        f: 目标函数
        bounds: 变量边界
        method: 优化方法
            - 'random': 随机搜索
            - 'multistart': 多起点法
            - 'lhs': 拉丁超立方采样
            - 'ga': 遗传算法
            - 'de': 差分进化
            - 'cma-es': CMA-ES
            - 'pso': 粒子群优化
            - 'abc': 人工蜂群
            - 'fa': 萤火虫算法
            - 'sa': 模拟退火
            - 'nelder-mead': Nelder-Mead
            - 'pattern': 模式搜索
            - 'direct': DIRECT
            - 'bayes': 贝叶斯优化
        tol: 收敛容差
        max_iter: 最大迭代次数
        seed: 随机种子
        **options: 方法特定选项

    Returns:
        (x_opt, f_opt, info)
    """
    bounds = np.asarray(bounds, dtype=np.float64)
    method = method.lower()

    if method == 'random':
        n_samples = options.get('n_samples', max_iter * 10)
        return random_search(f, bounds, n_samples, seed)

    elif method == 'multistart':
        n_starts = options.get('n_starts', max_iter)
        return multistart(f, bounds, n_starts, 'lbfgs', tol, seed)

    elif method == 'lhs':
        n_samples = options.get('n_samples', max_iter * 10)
        return latin_hypercube_sampling(f, bounds, n_samples, seed)

    elif method == 'ga':
        pop_size = options.get('pop_size', 50)
        return genetic_algorithm(f, bounds, pop_size, max_iter, seed=seed)

    elif method == 'de':
        pop_size = options.get('pop_size', 50)
        F = options.get('F', 0.8)
        CR = options.get('CR', 0.9)
        strategy = options.get('strategy', 'best/1/bin')
        return differential_evolution(f, bounds, pop_size, max_iter, F, CR, strategy, seed)

    elif method == 'cma-es':
        x0 = options.get('x0', (bounds[:, 0] + bounds[:, 1]) / 2)
        sigma0 = options.get('sigma0', 0.5)
        return cma_es(f, x0, sigma0, bounds, max_iter, tol, seed)

    elif method == 'pso':
        n_particles = options.get('n_particles', 30)
        return particle_swarm(f, bounds, n_particles, max_iter, seed=seed)

    elif method == 'abc':
        n_bees = options.get('n_bees', 30)
        return artificial_bee_colony(f, bounds, n_bees, max_iter, seed=seed)

    elif method == 'fa':
        n_fireflies = options.get('n_fireflies', 25)
        return firefly_algorithm(f, bounds, n_fireflies, max_iter, seed=seed)

    elif method == 'sa':
        x0 = options.get('x0', (bounds[:, 0] + bounds[:, 1]) / 2)
        T0 = options.get('T0', 1000.0)
        return simulated_annealing(f, x0, bounds, T0, tol, max_iter=max_iter, seed=seed)

    elif method == 'nelder-mead':
        x0 = options.get('x0', (bounds[:, 0] + bounds[:, 1]) / 2)
        return nelder_mead(f, x0, tol, max_iter)

    elif method == 'pattern':
        x0 = options.get('x0', (bounds[:, 0] + bounds[:, 1]) / 2)
        step = options.get('step', 1.0)
        return pattern_search(f, x0, bounds, step, tol, max_iter)

    elif method == 'direct':
        max_evals = options.get('max_evals', max_iter * 100)
        return direct(f, bounds, max_iter, max_evals, tol)

    elif method == 'bayes':
        n_init = options.get('n_init', 5)
        n_iter = options.get('n_iter', max_iter)
        acquisition = options.get('acquisition', 'ei')
        return bayesian_optimization(f, bounds, n_init, n_iter, acquisition, seed=seed)

    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 导出 ====================

__all__ = [
    # 随机搜索
    'random_search', 'multistart', 'latin_hypercube_sampling',

    # 进化算法
    'genetic_algorithm', 'differential_evolution', 'cma_es', 'evolution_strategy',

    # 群体智能
    'particle_swarm', 'artificial_bee_colony', 'firefly_algorithm',

    # 模拟退火
    'simulated_annealing', 'adaptive_simulated_annealing',

    # 直接搜索
    'nelder_mead', 'pattern_search', 'direct',

    # 贝叶斯优化
    'bayesian_optimization',

    # 高级接口
    'global_minimize',
]
