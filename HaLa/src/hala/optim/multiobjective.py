"""
HaLa 多目标优化库

完全对标 MATLAB gamultiobj 和 Platypus/pymoo。

经典方法：
- 加权和法（Weighted Sum）
- ε-约束法（ε-Constraint）
- 目标规划（Goal Programming）
- 字典序法（Lexicographic）

进化多目标优化：
- NSGA-II（Non-dominated Sorting GA II）
- NSGA-III（Reference Point Based）
- MOEA/D（Decomposition Based）
- SPEA2（Strength Pareto EA 2）

粒子群多目标：
- MOPSO（Multi-objective PSO）

Pareto 工具：
- 非支配排序
- 拥挤距离
- 超体积计算
- IGD/Spread 指标

参考：
- Deb: "Multi-Objective Optimization using Evolutionary Algorithms"
- Coello: "Evolutionary Algorithms for Solving Multi-Objective Problems"
- Zhang & Li: "MOEA/D: A Multiobjective Evolutionary Algorithm Based on Decomposition"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict
import math

from .unconstrained import numerical_gradient


# ==================== 第一部分：Pareto 工具 ====================

def dominates(a: np.ndarray, b: np.ndarray) -> bool:
    """
    判断 a 是否支配 b（最小化问题）

    a 支配 b 当且仅当：
    1. a 在所有目标上不劣于 b
    2. a 在至少一个目标上严格优于 b

    Args:
        a: 目标向量 a
        b: 目标向量 b

    Returns:
        True if a dominates b
    """
    a = np.asarray(a)
    b = np.asarray(b)

    return np.all(a <= b) and np.any(a < b)


def non_dominated_sort(objectives: np.ndarray) -> List[List[int]]:
    """
    非支配排序（快速排序算法）

    将种群分成多个非支配前沿。

    Args:
        objectives: 目标值矩阵 (n_individuals, n_objectives)

    Returns:
        fronts: 前沿列表，每个前沿包含个体索引
    """
    n = len(objectives)

    domination_count = np.zeros(n, dtype=int)
    dominated_set = [[] for _ in range(n)]

    fronts = [[]]

    for i in range(n):
        for j in range(i + 1, n):
            if dominates(objectives[i], objectives[j]):
                dominated_set[i].append(j)
                domination_count[j] += 1
            elif dominates(objectives[j], objectives[i]):
                dominated_set[j].append(i)
                domination_count[i] += 1

    for i in range(n):
        if domination_count[i] == 0:
            fronts[0].append(i)

    k = 0
    while fronts[k]:
        next_front = []
        for i in fronts[k]:
            for j in dominated_set[i]:
                domination_count[j] -= 1
                if domination_count[j] == 0:
                    next_front.append(j)
        k += 1
        if next_front:
            fronts.append(next_front)

    return fronts


def crowding_distance(objectives: np.ndarray, front: List[int]) -> np.ndarray:
    """
    计算拥挤距离

    Args:
        objectives: 目标值矩阵
        front: 前沿中的个体索引

    Returns:
        distances: 拥挤距离数组
    """
    n = len(front)
    if n <= 2:
        return np.full(n, np.inf)

    n_obj = objectives.shape[1]
    distances = np.zeros(n)

    front_objectives = objectives[front]

    for m in range(n_obj):
        sorted_indices = np.argsort(front_objectives[:, m])

        distances[sorted_indices[0]] = np.inf
        distances[sorted_indices[-1]] = np.inf

        f_max = front_objectives[sorted_indices[-1], m]
        f_min = front_objectives[sorted_indices[0], m]

        if f_max - f_min > 1e-15:
            for i in range(1, n - 1):
                distances[sorted_indices[i]] += (
                    front_objectives[sorted_indices[i + 1], m] -
                    front_objectives[sorted_indices[i - 1], m]
                ) / (f_max - f_min)

    return distances


def hypervolume(objectives: np.ndarray, reference_point: np.ndarray) -> float:
    """
    计算超体积指标

    Args:
        objectives: Pareto 前沿目标值
        reference_point: 参考点

    Returns:
        hypervolume: 超体积值
    """
    objectives = np.asarray(objectives)
    reference_point = np.asarray(reference_point)

    n, m = objectives.shape

    if n == 0:
        return 0.0

    valid = np.all(objectives < reference_point, axis=1)
    objectives = objectives[valid]
    n = len(objectives)

    if n == 0:
        return 0.0

    if m == 2:
        return _hypervolume_2d(objectives, reference_point)
    else:
        return _hypervolume_monte_carlo(objectives, reference_point, n_samples=10000)


def _hypervolume_2d(objectives: np.ndarray, reference_point: np.ndarray) -> float:
    """2D 超体积计算"""
    sorted_indices = np.argsort(objectives[:, 0])
    objectives = objectives[sorted_indices]

    hv = 0.0
    prev_y = reference_point[1]

    for i in range(len(objectives)):
        hv += (reference_point[0] - objectives[i, 0]) * (prev_y - objectives[i, 1])
        prev_y = objectives[i, 1]

    return hv


def _hypervolume_monte_carlo(objectives: np.ndarray, reference_point: np.ndarray,
                              n_samples: int = 10000) -> float:
    """蒙特卡洛超体积估计"""
    n, m = objectives.shape

    ideal = np.min(objectives, axis=0)
    volume = np.prod(reference_point - ideal)

    count = 0
    for _ in range(n_samples):
        sample = ideal + np.random.rand(m) * (reference_point - ideal)

        dominated = False
        for i in range(n):
            if np.all(objectives[i] <= sample):
                dominated = True
                break

        if dominated:
            count += 1

    return volume * count / n_samples


def pareto_front(objectives: np.ndarray) -> np.ndarray:
    """
    提取 Pareto 前沿

    Args:
        objectives: 目标值矩阵

    Returns:
        pareto_indices: Pareto 最优解的索引
    """
    fronts = non_dominated_sort(objectives)
    return np.array(fronts[0])


def igd(obtained: np.ndarray, reference: np.ndarray) -> float:
    """
    逆世代距离（Inverted Generational Distance）

    Args:
        obtained: 获得的 Pareto 前沿
        reference: 参考 Pareto 前沿

    Returns:
        igd: IGD 值（越小越好）
    """
    obtained = np.asarray(obtained)
    reference = np.asarray(reference)

    distances = []
    for ref_point in reference:
        min_dist = np.min(np.linalg.norm(obtained - ref_point, axis=1))
        distances.append(min_dist)

    return np.mean(distances)


def spread(obtained: np.ndarray) -> float:
    """
    分布均匀性指标

    Args:
        obtained: 获得的 Pareto 前沿

    Returns:
        spread: 分布指标
    """
    obtained = np.asarray(obtained)
    n = len(obtained)

    if n < 2:
        return 0.0

    sorted_indices = np.argsort(obtained[:, 0])
    obtained = obtained[sorted_indices]

    distances = np.linalg.norm(np.diff(obtained, axis=0), axis=1)
    mean_dist = np.mean(distances)

    if mean_dist < 1e-15:
        return 0.0

    spread_val = np.sum(np.abs(distances - mean_dist)) / (n * mean_dist)

    return spread_val


# ==================== 第二部分：经典方法 ====================

def weighted_sum(f_list: List[Callable], x0: np.ndarray,
                 weights: np.ndarray, bounds: np.ndarray = None,
                 tol: float = 1e-8, max_iter: int = 1000) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    加权和法

    min Σ w_i f_i(x)

    Args:
        f_list: 目标函数列表
        x0: 初始点
        weights: 权重向量
        bounds: 变量边界
        tol: 收敛容差
        max_iter: 最大迭代次数

    Returns:
        (x_opt, f_opt, info)
    """
    from .unconstrained import lbfgs
    from .constrained import lbfgsb

    x0 = np.asarray(x0, dtype=np.float64)
    weights = np.asarray(weights, dtype=np.float64)
    weights = weights / np.sum(weights)

    n_obj = len(f_list)

    def weighted_objective(x):
        return sum(weights[i] * f_list[i](x) for i in range(n_obj))

    if bounds is not None:
        lb = bounds[:, 0]
        ub = bounds[:, 1]
        x_opt, _, info = lbfgsb(weighted_objective, x0, lb, ub, tol=tol, max_iter=max_iter)
    else:
        x_opt, _, info = lbfgs(weighted_objective,
                                lambda x: numerical_gradient(weighted_objective, x),
                                x0, tol=tol, max_iter=max_iter)

    f_opt = np.array([f(x_opt) for f in f_list])

    return x_opt, f_opt, info


def weighted_sum_scan(f_list: List[Callable], x0: np.ndarray,
                       n_points: int = 21, bounds: np.ndarray = None,
                       tol: float = 1e-8) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    加权和扫描法（生成 Pareto 前沿近似）

    Args:
        f_list: 目标函数列表
        x0: 初始点
        n_points: 扫描点数
        bounds: 变量边界
        tol: 收敛容差

    Returns:
        (X_pareto, F_pareto, info)
    """
    n_obj = len(f_list)

    if n_obj != 2:
        raise ValueError("加权和扫描仅支持双目标问题")

    X_pareto = []
    F_pareto = []

    for i in range(n_points):
        w1 = i / (n_points - 1)
        w2 = 1 - w1
        weights = np.array([w1, w2])

        x_opt, f_opt, _ = weighted_sum(f_list, x0.copy(), weights, bounds, tol)

        X_pareto.append(x_opt)
        F_pareto.append(f_opt)

    X_pareto = np.array(X_pareto)
    F_pareto = np.array(F_pareto)

    pareto_indices = pareto_front(F_pareto)

    return X_pareto[pareto_indices], F_pareto[pareto_indices], {
        'n_points': n_points,
        'all_X': X_pareto,
        'all_F': F_pareto
    }


def epsilon_constraint(f_list: List[Callable], x0: np.ndarray,
                        primary_obj: int = 0, epsilons: List[float] = None,
                        bounds: np.ndarray = None,
                        tol: float = 1e-8) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    ε-约束法

    min f_primary(x)
    s.t. f_i(x) <= ε_i, for i != primary

    Args:
        f_list: 目标函数列表
        x0: 初始点
        primary_obj: 主目标索引
        epsilons: 约束上界
        bounds: 变量边界
        tol: 收敛容差

    Returns:
        (x_opt, f_opt, info)
    """
    from .constrained import augmented_lagrangian

    x0 = np.asarray(x0, dtype=np.float64)
    n_obj = len(f_list)

    ineq_constraints = []

    for i in range(n_obj):
        if i != primary_obj:
            eps_i = epsilons[i] if epsilons else 0.0
            ineq_constraints.append(lambda x, idx=i, eps=eps_i: f_list[idx](x) - eps)

    if bounds is not None:
        lb = bounds[:, 0]
        ub = bounds[:, 1]
        for j in range(len(x0)):
            ineq_constraints.append(lambda x, j=j: lb[j] - x[j])
            ineq_constraints.append(lambda x, j=j: x[j] - ub[j])

    x_opt, _, info = augmented_lagrangian(
        f_list[primary_obj], x0,
        ineq_constraints=ineq_constraints if ineq_constraints else None,
        tol=tol
    )

    f_opt = np.array([f(x_opt) for f in f_list])

    return x_opt, f_opt, info


def goal_programming(f_list: List[Callable], x0: np.ndarray,
                      goals: np.ndarray, priorities: np.ndarray = None,
                      bounds: np.ndarray = None,
                      tol: float = 1e-8) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    目标规划法

    min Σ p_i * |f_i(x) - g_i|

    Args:
        f_list: 目标函数列表
        x0: 初始点
        goals: 目标值
        priorities: 优先级权重
        bounds: 变量边界
        tol: 收敛容差

    Returns:
        (x_opt, f_opt, info)
    """
    from .unconstrained import lbfgs
    from .constrained import lbfgsb

    x0 = np.asarray(x0, dtype=np.float64)
    goals = np.asarray(goals, dtype=np.float64)

    n_obj = len(f_list)

    if priorities is None:
        priorities = np.ones(n_obj)
    else:
        priorities = np.asarray(priorities, dtype=np.float64)

    def goal_objective(x):
        total = 0.0
        for i in range(n_obj):
            deviation = f_list[i](x) - goals[i]
            total += priorities[i] * np.sqrt(deviation ** 2 + 1e-8)
        return total

    if bounds is not None:
        lb = bounds[:, 0]
        ub = bounds[:, 1]
        x_opt, _, info = lbfgsb(goal_objective, x0, lb, ub, tol=tol)
    else:
        x_opt, _, info = lbfgs(goal_objective,
                                lambda x: numerical_gradient(goal_objective, x),
                                x0, tol=tol)

    f_opt = np.array([f(x_opt) for f in f_list])

    return x_opt, f_opt, info


# ==================== 第三部分：NSGA-II ====================

def nsga2(f_list: List[Callable], bounds: np.ndarray,
          pop_size: int = 100, n_generations: int = 200,
          crossover_rate: float = 0.9, mutation_rate: float = None,
          eta_c: float = 20, eta_m: float = 20,
          seed: int = None) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    NSGA-II（Non-dominated Sorting Genetic Algorithm II）

    Args:
        f_list: 目标函数列表
        bounds: 变量边界 [[lb1, ub1], ...]
        pop_size: 种群大小
        n_generations: 代数
        crossover_rate: 交叉概率
        mutation_rate: 变异概率（默认 1/n）
        eta_c: 交叉分布指数
        eta_m: 变异分布指数
        seed: 随机种子

    Returns:
        (X_pareto, F_pareto, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)
    n_obj = len(f_list)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    if mutation_rate is None:
        mutation_rate = 1.0 / n

    population = lb + np.random.rand(pop_size, n) * (ub - lb)
    objectives = np.array([[f(ind) for f in f_list] for ind in population])

    history = []

    for gen in range(n_generations):
        offspring = []

        while len(offspring) < pop_size:
            p1_idx = _tournament_selection_mo(objectives, 2)
            p2_idx = _tournament_selection_mo(objectives, 2)

            p1 = population[p1_idx].copy()
            p2 = population[p2_idx].copy()

            if np.random.rand() < crossover_rate:
                c1, c2 = _sbx_crossover_mo(p1, p2, lb, ub, eta_c)
            else:
                c1, c2 = p1.copy(), p2.copy()

            c1 = _polynomial_mutation_mo(c1, lb, ub, mutation_rate, eta_m)
            c2 = _polynomial_mutation_mo(c2, lb, ub, mutation_rate, eta_m)

            offspring.extend([c1, c2])

        offspring = np.array(offspring[:pop_size])
        offspring_objectives = np.array([[f(ind) for f in f_list] for ind in offspring])

        combined_pop = np.vstack([population, offspring])
        combined_obj = np.vstack([objectives, offspring_objectives])

        fronts = non_dominated_sort(combined_obj)

        next_pop = []
        next_obj = []

        for front in fronts:
            if len(next_pop) + len(front) <= pop_size:
                for idx in front:
                    next_pop.append(combined_pop[idx])
                    next_obj.append(combined_obj[idx])
            else:
                remaining = pop_size - len(next_pop)
                distances = crowding_distance(combined_obj, front)
                sorted_indices = np.argsort(-distances)

                for i in range(remaining):
                    idx = front[sorted_indices[i]]
                    next_pop.append(combined_pop[idx])
                    next_obj.append(combined_obj[idx])

                break

        population = np.array(next_pop)
        objectives = np.array(next_obj)

        pareto_idx = pareto_front(objectives)
        history.append({
            'generation': gen,
            'n_pareto': len(pareto_idx)
        })

    pareto_idx = pareto_front(objectives)

    return population[pareto_idx], objectives[pareto_idx], {
        'n_generations': n_generations,
        'pop_size': pop_size,
        'history': history,
        'final_population': population,
        'final_objectives': objectives
    }


def _tournament_selection_mo(objectives: np.ndarray, k: int = 2) -> int:
    """多目标锦标赛选择"""
    n = len(objectives)
    candidates = np.random.choice(n, size=min(k, n), replace=False)

    best = candidates[0]
    for c in candidates[1:]:
        if dominates(objectives[c], objectives[best]):
            best = c
        elif not dominates(objectives[best], objectives[c]):
            if np.random.rand() < 0.5:
                best = c

    return best


def _sbx_crossover_mo(p1: np.ndarray, p2: np.ndarray,
                       lb: np.ndarray, ub: np.ndarray,
                       eta: float = 20) -> Tuple[np.ndarray, np.ndarray]:
    """SBX 交叉"""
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


def _polynomial_mutation_mo(x: np.ndarray, lb: np.ndarray, ub: np.ndarray,
                             mutation_rate: float, eta: float = 20) -> np.ndarray:
    """多项式变异"""
    n = len(x)
    y = x.copy()

    for i in range(n):
        if np.random.rand() < mutation_rate:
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


# ==================== 第四部分：NSGA-III ====================

def nsga3(f_list: List[Callable], bounds: np.ndarray,
          pop_size: int = None, n_generations: int = 200,
          n_partitions: int = 12,
          crossover_rate: float = 0.9, mutation_rate: float = None,
          seed: int = None) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    NSGA-III（Reference Point Based NSGA）

    使用参考点维护多样性，适合多目标（>3）问题。

    Args:
        f_list: 目标函数列表
        bounds: 变量边界
        pop_size: 种群大小
        n_generations: 代数
        n_partitions: 参考点划分数
        crossover_rate: 交叉概率
        mutation_rate: 变异概率
        seed: 随机种子

    Returns:
        (X_pareto, F_pareto, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)
    n_obj = len(f_list)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    reference_points = _generate_reference_points(n_obj, n_partitions)
    n_ref = len(reference_points)

    if pop_size is None:
        pop_size = n_ref

    if mutation_rate is None:
        mutation_rate = 1.0 / n

    population = lb + np.random.rand(pop_size, n) * (ub - lb)
    objectives = np.array([[f(ind) for f in f_list] for ind in population])

    history = []

    for gen in range(n_generations):
        offspring = []

        while len(offspring) < pop_size:
            p1_idx = _tournament_selection_mo(objectives, 2)
            p2_idx = _tournament_selection_mo(objectives, 2)

            p1 = population[p1_idx].copy()
            p2 = population[p2_idx].copy()

            if np.random.rand() < crossover_rate:
                c1, c2 = _sbx_crossover_mo(p1, p2, lb, ub)
            else:
                c1, c2 = p1.copy(), p2.copy()

            c1 = _polynomial_mutation_mo(c1, lb, ub, mutation_rate)
            c2 = _polynomial_mutation_mo(c2, lb, ub, mutation_rate)

            offspring.extend([c1, c2])

        offspring = np.array(offspring[:pop_size])
        offspring_objectives = np.array([[f(ind) for f in f_list] for ind in offspring])

        combined_pop = np.vstack([population, offspring])
        combined_obj = np.vstack([objectives, offspring_objectives])

        fronts = non_dominated_sort(combined_obj)

        next_pop, next_obj = _nsga3_selection(
            combined_pop, combined_obj, fronts, reference_points, pop_size
        )

        population = next_pop
        objectives = next_obj

        pareto_idx = pareto_front(objectives)
        history.append({
            'generation': gen,
            'n_pareto': len(pareto_idx)
        })

    pareto_idx = pareto_front(objectives)

    return population[pareto_idx], objectives[pareto_idx], {
        'n_generations': n_generations,
        'reference_points': reference_points,
        'history': history
    }


def _generate_reference_points(n_obj: int, n_partitions: int) -> np.ndarray:
    """生成均匀分布的参考点（Das and Dennis）"""
    def _generate_recursive(n_obj, left, total, current):
        if n_obj == 1:
            current.append(left / total)
            return [current.copy()]

        points = []
        for i in range(left + 1):
            current.append(i / total)
            points.extend(_generate_recursive(n_obj - 1, left - i, total, current))
            current.pop()

        return points

    points = _generate_recursive(n_obj, n_partitions, n_partitions, [])
    return np.array(points)


def _nsga3_selection(population: np.ndarray, objectives: np.ndarray,
                      fronts: List[List[int]], reference_points: np.ndarray,
                      pop_size: int) -> Tuple[np.ndarray, np.ndarray]:
    """NSGA-III 选择操作"""
    selected = []
    last_front_idx = 0

    for i, front in enumerate(fronts):
        if len(selected) + len(front) <= pop_size:
            selected.extend(front)
            last_front_idx = i
        else:
            break

    if len(selected) == pop_size:
        return population[selected], objectives[selected]

    remaining = pop_size - len(selected)
    last_front = fronts[last_front_idx + 1] if last_front_idx + 1 < len(fronts) else []

    if not last_front:
        return population[selected], objectives[selected]

    all_indices = selected + last_front
    all_obj = objectives[all_indices]

    ideal = np.min(all_obj, axis=0)
    nadir = np.max(all_obj, axis=0)

    range_obj = nadir - ideal
    range_obj[range_obj < 1e-10] = 1e-10

    normalized = (all_obj - ideal) / range_obj

    associations = _associate_to_reference_points(normalized, reference_points)

    niche_count = np.zeros(len(reference_points), dtype=int)

    for i in range(len(selected)):
        ref_idx = associations[i]
        niche_count[ref_idx] += 1

    last_front_associations = associations[len(selected):]
    last_front_selected = []

    for _ in range(remaining):
        min_count = np.min(niche_count)
        min_refs = np.where(niche_count == min_count)[0]

        valid_refs = []
        for ref in min_refs:
            for i, assoc in enumerate(last_front_associations):
                if assoc == ref and i not in last_front_selected:
                    valid_refs.append(ref)
                    break

        if not valid_refs:
            for i in range(len(last_front)):
                if i not in last_front_selected:
                    last_front_selected.append(i)
                    break
        else:
            ref = valid_refs[np.random.randint(len(valid_refs))]

            candidates = [i for i, assoc in enumerate(last_front_associations)
                         if assoc == ref and i not in last_front_selected]

            if candidates:
                chosen = candidates[np.random.randint(len(candidates))]
                last_front_selected.append(chosen)
                niche_count[ref] += 1

    final_indices = selected + [last_front[i] for i in last_front_selected]

    return population[final_indices], objectives[final_indices]


def _associate_to_reference_points(normalized: np.ndarray,
                                    reference_points: np.ndarray) -> np.ndarray:
    """将个体关联到最近的参考点"""
    n = len(normalized)
    associations = np.zeros(n, dtype=int)

    for i in range(n):
        min_dist = np.inf
        min_ref = 0

        for j, ref in enumerate(reference_points):
            norm_ref = np.linalg.norm(ref)
            if norm_ref < 1e-10:
                dist = np.linalg.norm(normalized[i])
            else:
                proj = np.dot(normalized[i], ref) / norm_ref
                dist = np.linalg.norm(normalized[i] - proj * ref / norm_ref)

            if dist < min_dist:
                min_dist = dist
                min_ref = j

        associations[i] = min_ref

    return associations


# ==================== 第五部分：MOEA/D ====================

def moead(f_list: List[Callable], bounds: np.ndarray,
          pop_size: int = 100, n_generations: int = 200,
          n_neighbors: int = 20, decomposition: str = 'tchebycheff',
          crossover_rate: float = 0.9, mutation_rate: float = None,
          seed: int = None) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    MOEA/D（Multi-objective EA based on Decomposition）

    将多目标问题分解为多个标量子问题。

    Args:
        f_list: 目标函数列表
        bounds: 变量边界
        pop_size: 种群大小
        n_generations: 代数
        n_neighbors: 邻域大小
        decomposition: 分解方法 ('weighted_sum', 'tchebycheff', 'pbi')
        crossover_rate: 交叉概率
        mutation_rate: 变异概率
        seed: 随机种子

    Returns:
        (X_pareto, F_pareto, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)
    n_obj = len(f_list)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    if mutation_rate is None:
        mutation_rate = 1.0 / n

    if n_obj == 2:
        weights = np.array([[i / (pop_size - 1), 1 - i / (pop_size - 1)]
                           for i in range(pop_size)])
    else:
        weights = _generate_reference_points(n_obj, int(np.ceil(pop_size ** (1 / n_obj))))
        weights = weights[:pop_size]

    pop_size = len(weights)

    distances = np.zeros((pop_size, pop_size))
    for i in range(pop_size):
        for j in range(pop_size):
            distances[i, j] = np.linalg.norm(weights[i] - weights[j])

    neighbors = np.argsort(distances, axis=1)[:, :n_neighbors]

    population = lb + np.random.rand(pop_size, n) * (ub - lb)
    objectives = np.array([[f(ind) for f in f_list] for ind in population])

    z_ideal = np.min(objectives, axis=0)

    archive = []
    archive_obj = []

    history = []

    for gen in range(n_generations):
        for i in range(pop_size):
            if np.random.rand() < 0.9:
                mating_pool = neighbors[i]
            else:
                mating_pool = np.arange(pop_size)

            parents_idx = np.random.choice(mating_pool, size=2, replace=False)

            p1 = population[parents_idx[0]]
            p2 = population[parents_idx[1]]

            if np.random.rand() < crossover_rate:
                child, _ = _sbx_crossover_mo(p1, p2, lb, ub)
            else:
                child = p1.copy()

            child = _polynomial_mutation_mo(child, lb, ub, mutation_rate)

            child_obj = np.array([f(child) for f in f_list])

            z_ideal = np.minimum(z_ideal, child_obj)

            for j in neighbors[i]:
                if decomposition == 'weighted_sum':
                    old_score = np.dot(weights[j], objectives[j])
                    new_score = np.dot(weights[j], child_obj)
                elif decomposition == 'tchebycheff':
                    old_score = np.max(weights[j] * np.abs(objectives[j] - z_ideal))
                    new_score = np.max(weights[j] * np.abs(child_obj - z_ideal))
                elif decomposition == 'pbi':
                    theta = 5.0

                    d1_old = np.dot(objectives[j] - z_ideal, weights[j]) / np.linalg.norm(weights[j])
                    d2_old = np.linalg.norm(objectives[j] - z_ideal - d1_old * weights[j] / np.linalg.norm(weights[j]))
                    old_score = d1_old + theta * d2_old

                    d1_new = np.dot(child_obj - z_ideal, weights[j]) / np.linalg.norm(weights[j])
                    d2_new = np.linalg.norm(child_obj - z_ideal - d1_new * weights[j] / np.linalg.norm(weights[j]))
                    new_score = d1_new + theta * d2_new
                else:
                    old_score = np.dot(weights[j], objectives[j])
                    new_score = np.dot(weights[j], child_obj)

                if new_score < old_score:
                    population[j] = child.copy()
                    objectives[j] = child_obj.copy()

            _update_archive(archive, archive_obj, child, child_obj)

        pareto_idx = pareto_front(objectives)
        history.append({
            'generation': gen,
            'n_pareto': len(pareto_idx),
            'archive_size': len(archive)
        })

    if archive:
        archive = np.array(archive)
        archive_obj = np.array(archive_obj)
        pareto_idx = pareto_front(archive_obj)
        return archive[pareto_idx], archive_obj[pareto_idx], {
            'n_generations': n_generations,
            'weights': weights,
            'history': history
        }
    else:
        pareto_idx = pareto_front(objectives)
        return population[pareto_idx], objectives[pareto_idx], {
            'n_generations': n_generations,
            'weights': weights,
            'history': history
        }


def _update_archive(archive: List, archive_obj: List,
                    new_ind: np.ndarray, new_obj: np.ndarray,
                    max_size: int = 200):
    """更新外部存档"""
    to_remove = []
    is_dominated = False

    for i, obj in enumerate(archive_obj):
        if dominates(obj, new_obj):
            is_dominated = True
            break
        if dominates(new_obj, obj):
            to_remove.append(i)

    if is_dominated:
        return

    for i in sorted(to_remove, reverse=True):
        archive.pop(i)
        archive_obj.pop(i)

    archive.append(new_ind.copy())
    archive_obj.append(new_obj.copy())

    if len(archive) > max_size:
        obj_array = np.array(archive_obj)
        indices = list(range(len(archive)))
        distances = crowding_distance(obj_array, indices)

        min_idx = np.argmin(distances)
        archive.pop(min_idx)
        archive_obj.pop(min_idx)


# ==================== 第六部分：SPEA2 ====================

def spea2(f_list: List[Callable], bounds: np.ndarray,
          pop_size: int = 100, archive_size: int = 100,
          n_generations: int = 200,
          crossover_rate: float = 0.9, mutation_rate: float = None,
          seed: int = None) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    SPEA2（Strength Pareto Evolutionary Algorithm 2）

    使用强度值和密度估计进行适应度分配。

    Args:
        f_list: 目标函数列表
        bounds: 变量边界
        pop_size: 种群大小
        archive_size: 存档大小
        n_generations: 代数
        crossover_rate: 交叉概率
        mutation_rate: 变异概率
        seed: 随机种子

    Returns:
        (X_pareto, F_pareto, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)
    n_obj = len(f_list)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    if mutation_rate is None:
        mutation_rate = 1.0 / n

    population = lb + np.random.rand(pop_size, n) * (ub - lb)
    objectives = np.array([[f(ind) for f in f_list] for ind in population])

    archive = []
    archive_obj = []

    history = []

    for gen in range(n_generations):
        if archive:
            combined_pop = np.vstack([population, np.array(archive)])
            combined_obj = np.vstack([objectives, np.array(archive_obj)])
        else:
            combined_pop = population.copy()
            combined_obj = objectives.copy()

        n_combined = len(combined_pop)

        strength = np.zeros(n_combined)
        for i in range(n_combined):
            for j in range(n_combined):
                if i != j and dominates(combined_obj[i], combined_obj[j]):
                    strength[i] += 1

        raw_fitness = np.zeros(n_combined)
        for i in range(n_combined):
            for j in range(n_combined):
                if i != j and dominates(combined_obj[j], combined_obj[i]):
                    raw_fitness[i] += strength[j]

        k = int(np.sqrt(n_combined))
        density = np.zeros(n_combined)

        for i in range(n_combined):
            distances = np.linalg.norm(combined_obj - combined_obj[i], axis=1)
            distances = np.sort(distances)
            density[i] = 1.0 / (distances[min(k, len(distances)-1)] + 2)

        fitness = raw_fitness + density

        archive = []
        archive_obj = []

        non_dominated = [i for i in range(n_combined) if raw_fitness[i] < 1]

        if len(non_dominated) <= archive_size:
            for i in non_dominated:
                archive.append(combined_pop[i].copy())
                archive_obj.append(combined_obj[i].copy())

            remaining = archive_size - len(non_dominated)
            if remaining > 0:
                dominated = [i for i in range(n_combined) if i not in non_dominated]
                dominated_sorted = sorted(dominated, key=lambda x: fitness[x])

                for i in dominated_sorted[:remaining]:
                    archive.append(combined_pop[i].copy())
                    archive_obj.append(combined_obj[i].copy())
        else:
            truncated = _spea2_truncation(combined_obj[non_dominated], archive_size)
            for i in truncated:
                archive.append(combined_pop[non_dominated[i]].copy())
                archive_obj.append(combined_obj[non_dominated[i]].copy())

        population = []
        objectives_list = []

        while len(population) < pop_size:
            idx1 = np.random.randint(len(archive))
            idx2 = np.random.randint(len(archive))

            p1_idx = idx1 if np.random.rand() < 0.5 else idx2
            p2_idx = idx2 if p1_idx == idx1 else idx1

            p1 = np.array(archive[p1_idx])
            p2 = np.array(archive[p2_idx])

            if np.random.rand() < crossover_rate:
                c1, c2 = _sbx_crossover_mo(p1, p2, lb, ub)
            else:
                c1, c2 = p1.copy(), p2.copy()

            c1 = _polynomial_mutation_mo(c1, lb, ub, mutation_rate)
            c2 = _polynomial_mutation_mo(c2, lb, ub, mutation_rate)

            population.append(c1)
            objectives_list.append([f(c1) for f in f_list])

            if len(population) < pop_size:
                population.append(c2)
                objectives_list.append([f(c2) for f in f_list])

        population = np.array(population[:pop_size])
        objectives = np.array(objectives_list[:pop_size])

        history.append({
            'generation': gen,
            'archive_size': len(archive)
        })

    archive = np.array(archive)
    archive_obj = np.array(archive_obj)
    pareto_idx = pareto_front(archive_obj)

    return archive[pareto_idx], archive_obj[pareto_idx], {
        'n_generations': n_generations,
        'history': history
    }


def _spea2_truncation(objectives: np.ndarray, target_size: int) -> List[int]:
    """SPEA2 截断操作"""
    n = len(objectives)
    remaining = list(range(n))

    while len(remaining) > target_size:
        distances = np.zeros((len(remaining), len(remaining)))
        for i in range(len(remaining)):
            for j in range(len(remaining)):
                if i != j:
                    distances[i, j] = np.linalg.norm(
                        objectives[remaining[i]] - objectives[remaining[j]]
                    )
                else:
                    distances[i, j] = np.inf

        min_distances = np.min(distances, axis=1)
        remove_idx = np.argmin(min_distances)
        remaining.pop(remove_idx)

    return remaining


# ==================== 第七部分：MOPSO ====================

def mopso(f_list: List[Callable], bounds: np.ndarray,
          n_particles: int = 100, n_iterations: int = 200,
          archive_size: int = 100, w: float = 0.4,
          c1: float = 1.0, c2: float = 2.0,
          seed: int = None) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    MOPSO（Multi-objective Particle Swarm Optimization）

    Args:
        f_list: 目标函数列表
        bounds: 变量边界
        n_particles: 粒子数量
        n_iterations: 迭代次数
        archive_size: 存档大小
        w: 惯性权重
        c1: 认知系数
        c2: 社会系数
        seed: 随机种子

    Returns:
        (X_pareto, F_pareto, info)
    """
    if seed is not None:
        np.random.seed(seed)

    bounds = np.asarray(bounds, dtype=np.float64)
    n = len(bounds)
    n_obj = len(f_list)

    lb = bounds[:, 0]
    ub = bounds[:, 1]

    positions = lb + np.random.rand(n_particles, n) * (ub - lb)
    velocities = np.random.rand(n_particles, n) * (ub - lb) * 0.1

    objectives = np.array([[f(p) for f in f_list] for p in positions])

    pbest = positions.copy()
    pbest_obj = objectives.copy()

    archive = []
    archive_obj = []

    for i in range(n_particles):
        _update_archive(archive, archive_obj, positions[i], objectives[i], archive_size)

    history = []

    for iteration in range(n_iterations):
        for i in range(n_particles):
            if archive:
                archive_array = np.array(archive_obj)
                indices = list(range(len(archive)))
                distances = crowding_distance(archive_array, indices)

                probs = distances / (np.sum(distances) + 1e-10)
                probs = np.nan_to_num(probs, nan=1.0/len(archive))
                probs = probs / np.sum(probs)

                gbest_idx = np.random.choice(len(archive), p=probs)
                gbest = np.array(archive[gbest_idx])
            else:
                gbest = pbest[i]

            r1, r2 = np.random.rand(n), np.random.rand(n)
            velocities[i] = (w * velocities[i] +
                            c1 * r1 * (pbest[i] - positions[i]) +
                            c2 * r2 * (gbest - positions[i]))

            v_max = 0.5 * (ub - lb)
            velocities[i] = np.clip(velocities[i], -v_max, v_max)

            positions[i] = positions[i] + velocities[i]
            positions[i] = np.clip(positions[i], lb, ub)

            objectives[i] = np.array([f(positions[i]) for f in f_list])

            if dominates(objectives[i], pbest_obj[i]):
                pbest[i] = positions[i].copy()
                pbest_obj[i] = objectives[i].copy()
            elif not dominates(pbest_obj[i], objectives[i]):
                if np.random.rand() < 0.5:
                    pbest[i] = positions[i].copy()
                    pbest_obj[i] = objectives[i].copy()

            _update_archive(archive, archive_obj, positions[i], objectives[i], archive_size)

        history.append({
            'iteration': iteration,
            'archive_size': len(archive)
        })

    archive = np.array(archive)
    archive_obj = np.array(archive_obj)
    pareto_idx = pareto_front(archive_obj)

    return archive[pareto_idx], archive_obj[pareto_idx], {
        'n_iterations': n_iterations,
        'n_particles': n_particles,
        'history': history
    }


# ==================== 第八部分：高级接口 ====================

def multi_optimize(f_list: List[Callable], bounds: np.ndarray,
                    method: str = 'nsga2', n_generations: int = 200,
                    pop_size: int = 100, seed: int = None,
                    **options) -> Tuple[np.ndarray, np.ndarray, dict]:
    """
    通用多目标优化接口

    Args:
        f_list: 目标函数列表
        bounds: 变量边界
        method: 优化方法
            - 'nsga2': NSGA-II
            - 'nsga3': NSGA-III
            - 'moead': MOEA/D
            - 'spea2': SPEA2
            - 'mopso': MOPSO
            - 'weighted_sum': 加权和扫描
        n_generations: 代数/迭代数
        pop_size: 种群大小
        seed: 随机种子
        **options: 方法特定选项

    Returns:
        (X_pareto, F_pareto, info)
    """
    bounds = np.asarray(bounds, dtype=np.float64)
    method = method.lower()

    if method == 'nsga2':
        crossover_rate = options.get('crossover_rate', 0.9)
        mutation_rate = options.get('mutation_rate', None)
        return nsga2(f_list, bounds, pop_size, n_generations,
                    crossover_rate, mutation_rate, seed=seed)

    elif method == 'nsga3':
        n_partitions = options.get('n_partitions', 12)
        return nsga3(f_list, bounds, pop_size, n_generations,
                    n_partitions, seed=seed)

    elif method == 'moead':
        n_neighbors = options.get('n_neighbors', 20)
        decomposition = options.get('decomposition', 'tchebycheff')
        return moead(f_list, bounds, pop_size, n_generations,
                    n_neighbors, decomposition, seed=seed)

    elif method == 'spea2':
        archive_size = options.get('archive_size', 100)
        return spea2(f_list, bounds, pop_size, archive_size,
                    n_generations, seed=seed)

    elif method == 'mopso':
        archive_size = options.get('archive_size', 100)
        return mopso(f_list, bounds, pop_size, n_generations,
                    archive_size, seed=seed)

    elif method == 'weighted_sum':
        x0 = options.get('x0', (bounds[:, 0] + bounds[:, 1]) / 2)
        n_points = options.get('n_points', 21)
        return weighted_sum_scan(f_list, x0, n_points, bounds)

    else:
        raise ValueError(f"未知方法: {method}")


# ==================== 测试函数 ====================

def zdt1(x: np.ndarray) -> np.ndarray:
    """ZDT1 测试问题"""
    n = len(x)
    f1 = x[0]
    g = 1 + 9 * np.sum(x[1:]) / (n - 1)
    f2 = g * (1 - np.sqrt(f1 / g))
    return np.array([f1, f2])


def zdt2(x: np.ndarray) -> np.ndarray:
    """ZDT2 测试问题"""
    n = len(x)
    f1 = x[0]
    g = 1 + 9 * np.sum(x[1:]) / (n - 1)
    f2 = g * (1 - (f1 / g) ** 2)
    return np.array([f1, f2])


def zdt3(x: np.ndarray) -> np.ndarray:
    """ZDT3 测试问题"""
    n = len(x)
    f1 = x[0]
    g = 1 + 9 * np.sum(x[1:]) / (n - 1)
    f2 = g * (1 - np.sqrt(f1 / g) - (f1 / g) * np.sin(10 * np.pi * f1))
    return np.array([f1, f2])


def dtlz1(x: np.ndarray, n_obj: int = 3) -> np.ndarray:
    """DTLZ1 测试问题"""
    n = len(x)
    k = n - n_obj + 1

    g = 100 * (k + np.sum((x[n_obj-1:] - 0.5)**2 -
                          np.cos(20 * np.pi * (x[n_obj-1:] - 0.5))))

    f = np.zeros(n_obj)
    for i in range(n_obj):
        f[i] = 0.5 * (1 + g)
        for j in range(n_obj - i - 1):
            f[i] *= x[j]
        if i > 0:
            f[i] *= (1 - x[n_obj - i - 1])

    return f


def dtlz2(x: np.ndarray, n_obj: int = 3) -> np.ndarray:
    """DTLZ2 测试问题"""
    n = len(x)
    k = n - n_obj + 1

    g = np.sum((x[n_obj-1:] - 0.5) ** 2)

    f = np.zeros(n_obj)
    for i in range(n_obj):
        f[i] = (1 + g)
        for j in range(n_obj - i - 1):
            f[i] *= np.cos(x[j] * np.pi / 2)
        if i > 0:
            f[i] *= np.sin(x[n_obj - i - 1] * np.pi / 2)

    return f


# ==================== 导出 ====================

__all__ = [
    # Pareto 工具
    'dominates', 'non_dominated_sort', 'crowding_distance',
    'hypervolume', 'pareto_front', 'igd', 'spread',

    # 经典方法
    'weighted_sum', 'weighted_sum_scan', 'epsilon_constraint',
    'goal_programming',

    # 进化多目标
    'nsga2', 'nsga3', 'moead', 'spea2',

    # 粒子群多目标
    'mopso',

    # 高级接口
    'multi_optimize',

    # 测试函数
    'zdt1', 'zdt2', 'zdt3', 'dtlz1', 'dtlz2',
]
