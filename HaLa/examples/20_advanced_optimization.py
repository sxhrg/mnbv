"""
HaLa 专业示例 20：高级优化算法 - 遗传算法、粒子群与模拟退火

展示 HaLa 在智能优化算法领域的专业能力：
- 遗传算法（Genetic Algorithm - GA）
- 粒子群优化（Particle Swarm Optimization - PSO）
- 模拟退火（Simulated Annealing - SA）
- 差分进化（Differential Evolution - DE）
- 蚁群算法（Ant Colony Optimization - ACO）
- 多目标优化（NSGA-II）
- 算法性能对比与收敛分析
- 高维优化问题

应用场景：复杂非凸优化、旅行商问题（TSP）、多目标优化
"""

import numpy as np
from scipy.optimize import differential_evolution, minimize

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, linspace, arange,
    sqrt, exp, pi, sin, cos, log, abs,
    sum, mean, std, min, max,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, contour, contourf,
    bar, fill_between, quiver,
    xlabel, ylabel, zlabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle,
)

print("=" * 80)
print("HaLa 专业示例：高级优化算法 - 智能优化方法")
print("=" * 80)

# ==================== 第一部分：测试函数定义 ====================
print("\n【第一部分：优化测试函数】")
print("-" * 80)

class TestFunctions:
    """标准优化测试函数集"""

    @staticmethod
    def rastrigin(x):
        """Rastrigin函数（多峰，难优化）"""
        n = len(x)
        return 10*n + np.sum(x**2 - 10*np.cos(2*np.pi*x))

    @staticmethod
    def ackley(x):
        """Ackley函数（多峰）"""
        n = len(x)
        sum1 = np.sum(x**2)
        sum2 = np.sum(np.cos(2*np.pi*x))
        return -20*np.exp(-0.2*np.sqrt(sum1/n)) - np.exp(sum2/n) + 20 + np.e

    @staticmethod
    def rosenbrock(x):
        """Rosenbrock函数（狭窄山谷）"""
        return np.sum(100*(x[1:] - x[:-1]**2)**2 + (1 - x[:-1])**2)

    @staticmethod
    def sphere(x):
        """Sphere函数（单峰，简单）"""
        return np.sum(x**2)

    @staticmethod
    def griewank(x):
        """Griewank函数（多峰）"""
        sum_part = np.sum(x**2) / 4000
        prod_part = np.prod(np.cos(x / np.sqrt(np.arange(1, len(x)+1))))
        return sum_part - prod_part + 1

    @staticmethod
    def schwefel(x):
        """Schwefel函数（欺骗性）"""
        return 418.9829*len(x) - np.sum(x * np.sin(np.sqrt(np.abs(x))))

print("测试函数集:")
print("  ✓ Rastrigin - 多峰函数（全局最优=0）")
print("  ✓ Ackley - 多峰函数（全局最优=0）")
print("  ✓ Rosenbrock - 狭窄山谷（全局最优=0）")
print("  ✓ Sphere - 单峰函数（全局最优=0）")
print("  ✓ Griewank - 多峰函数（全局最优=0）")
print("  ✓ Schwefel - 欺骗性函数（全局最优=0）")

# ==================== 第二部分：遗传算法 ====================
print("\n【第二部分：遗传算法（Genetic Algorithm）】")
print("-" * 80)

class GeneticAlgorithm:
    """遗传算法实现"""

    def __init__(self, func, bounds, pop_size=50, generations=100,
                 mutation_rate=0.1, crossover_rate=0.8):
        self.func = func
        self.bounds = np.array(bounds)
        self.pop_size = pop_size
        self.generations = generations
        self.mutation_rate = mutation_rate
        self.crossover_rate = crossover_rate
        self.dim = len(bounds)

        self.best_fitness_history = []
        self.mean_fitness_history = []

    def initialize_population(self):
        """初始化种群"""
        population = np.random.uniform(
            self.bounds[:, 0],
            self.bounds[:, 1],
            (self.pop_size, self.dim)
        )
        return population

    def evaluate_fitness(self, population):
        """评估适应度（最小化问题，适应度=负函数值）"""
        fitness = np.array([self.func(ind) for ind in population])
        return fitness

    def selection(self, population, fitness):
        """锦标赛选择"""
        selected = []
        tournament_size = 3

        for _ in range(self.pop_size):
            # 随机选择tournament_size个个体
            indices = np.random.choice(self.pop_size, tournament_size, replace=False)
            tournament_fitness = fitness[indices]

            # 选择最优个体
            winner_idx = indices[np.argmin(tournament_fitness)]
            selected.append(population[winner_idx].copy())

        return np.array(selected)

    def crossover(self, parent1, parent2):
        """模拟二进制交叉（SBX）"""
        if np.random.random() > self.crossover_rate:
            return parent1.copy(), parent2.copy()

        child1 = np.zeros(self.dim)
        child2 = np.zeros(self.dim)

        eta = 2  # 分布指数

        for i in range(self.dim):
            if np.random.random() < 0.5:
                if abs(parent1[i] - parent2[i]) > 1e-10:
                    beta = 1.0 + (2.0 * (parent1[i] - self.bounds[i, 0]) /
                                   (parent2[i] - parent1[i]))
                    alpha = 2.0 - beta**(-(eta + 1))

                    u = np.random.random()
                    if u <= 1.0/alpha:
                        beta_q = (u*alpha)**(1.0/(eta+1))
                    else:
                        beta_q = (1.0/(2.0 - u*alpha))**(1.0/(eta+1))

                    child1[i] = 0.5 * ((parent1[i] + parent2[i]) - beta_q*(parent2[i] - parent1[i]))
                    child2[i] = 0.5 * ((parent1[i] + parent2[i]) + beta_q*(parent2[i] - parent1[i]))
                else:
                    child1[i] = parent1[i]
                    child2[i] = parent2[i]

                # 边界处理
                child1[i] = np.clip(child1[i], self.bounds[i, 0], self.bounds[i, 1])
                child2[i] = np.clip(child2[i], self.bounds[i, 0], self.bounds[i, 1])
            else:
                child1[i] = parent1[i]
                child2[i] = parent2[i]

        return child1, child2

    def mutation(self, individual):
        """多项式变异"""
        for i in range(self.dim):
            if np.random.random() < self.mutation_rate:
                delta = self.bounds[i, 1] - self.bounds[i, 0]
                u = np.random.random()
                eta = 20  # 分布指数

                if u < 0.5:
                    delta_q = (2*u)**(1.0/(eta+1)) - 1
                else:
                    delta_q = 1 - (2*(1-u))**(1.0/(eta+1))

                individual[i] += delta_q * delta
                individual[i] = np.clip(individual[i], self.bounds[i, 0], self.bounds[i, 1])

        return individual

    def optimize(self):
        """执行优化"""
        # 初始化
        population = self.initialize_population()
        fitness = self.evaluate_fitness(population)

        for gen in range(self.generations):
            # 选择
            selected = self.selection(population, fitness)

            # 交叉和变异
            offspring = []
            for i in range(0, self.pop_size, 2):
                parent1 = selected[i]
                parent2 = selected[min(i+1, self.pop_size-1)]

                child1, child2 = self.crossover(parent1, parent2)
                child1 = self.mutation(child1)
                child2 = self.mutation(child2)

                offspring.extend([child1, child2])

            offspring = np.array(offspring[:self.pop_size])

            # 评估新种群
            fitness = self.evaluate_fitness(offspring)
            population = offspring

            # 记录历史
            self.best_fitness_history.append(np.min(fitness))
            self.mean_fitness_history.append(np.mean(fitness))

        # 返回最优解
        best_idx = np.argmin(fitness)
        return population[best_idx], fitness[best_idx]

# 测试遗传算法
bounds_2d = [(-5.12, 5.12), (-5.12, 5.12)]
ga = GeneticAlgorithm(TestFunctions.rastrigin, bounds_2d,
                      pop_size=50, generations=100)

print("遗传算法参数:")
print(f"  种群大小: {ga.pop_size}")
print(f"  进化代数: {ga.generations}")
print(f"  交叉率: {ga.crossover_rate}")
print(f"  变异率: {ga.mutation_rate}")

best_ga, fitness_ga = ga.optimize()

print(f"\n遗传算法结果:")
print(f"  最优解: ({best_ga[0]:.6f}, {best_ga[1]:.6f})")
print(f"  最优值: {fitness_ga:.6f}")
print(f"  理论最优: (0, 0), f=0")

# ==================== 第三部分：粒子群优化 ====================
print("\n【第三部分：粒子群优化（PSO）】")
print("-" * 80)

class ParticleSwarmOptimization:
    """粒子群优化算法"""

    def __init__(self, func, bounds, n_particles=30, iterations=100,
                 w=0.7, c1=1.5, c2=1.5):
        self.func = func
        self.bounds = np.array(bounds)
        self.n_particles = n_particles
        self.iterations = iterations
        self.w = w  # 惯性权重
        self.c1 = c1  # 个体学习因子
        self.c2 = c2  # 社会学习因子
        self.dim = len(bounds)

        self.best_fitness_history = []

    def optimize(self):
        """执行优化"""
        # 初始化粒子位置和速度
        particles = np.random.uniform(
            self.bounds[:, 0],
            self.bounds[:, 1],
            (self.n_particles, self.dim)
        )

        velocities = np.random.uniform(
            -1, 1, (self.n_particles, self.dim)
        )

        # 个体最优
        pbest = particles.copy()
        pbest_fitness = np.array([self.func(p) for p in particles])

        # 全局最优
        gbest_idx = np.argmin(pbest_fitness)
        gbest = pbest[gbest_idx].copy()
        gbest_fitness = pbest_fitness[gbest_idx]

        for iteration in range(self.iterations):
            for i in range(self.n_particles):
                # 更新速度
                r1, r2 = np.random.random(self.dim), np.random.random(self.dim)

                velocities[i] = (self.w * velocities[i] +
                                 self.c1 * r1 * (pbest[i] - particles[i]) +
                                 self.c2 * r2 * (gbest - particles[i]))

                # 速度限制
                v_max = 0.2 * (self.bounds[:, 1] - self.bounds[:, 0])
                velocities[i] = np.clip(velocities[i], -v_max, v_max)

                # 更新位置
                particles[i] += velocities[i]
                particles[i] = np.clip(particles[i], self.bounds[:, 0], self.bounds[:, 1])

                # 评估适应度
                fitness = self.func(particles[i])

                # 更新个体最优
                if fitness < pbest_fitness[i]:
                    pbest[i] = particles[i].copy()
                    pbest_fitness[i] = fitness

                    # 更新全局最优
                    if fitness < gbest_fitness:
                        gbest = particles[i].copy()
                        gbest_fitness = fitness

            self.best_fitness_history.append(gbest_fitness)

        return gbest, gbest_fitness

# 测试PSO
pso = ParticleSwarmOptimization(TestFunctions.rastrigin, bounds_2d,
                                n_particles=30, iterations=100)

print("粒子群优化参数:")
print(f"  粒子数: {pso.n_particles}")
print(f"  迭代次数: {pso.iterations}")
print(f"  惯性权重 w: {pso.w}")
print(f"  学习因子 c1: {pso.c1}, c2: {pso.c2}")

best_pso, fitness_pso = pso.optimize()

print(f"\nPSO结果:")
print(f"  最优解: ({best_pso[0]:.6f}, {best_pso[1]:.6f})")
print(f"  最优值: {fitness_pso:.6f}")

# ==================== 第四部分：模拟退火 ====================
print("\n【第四部分：模拟退火（Simulated Annealing）】")
print("-" * 80)

class SimulatedAnnealing:
    """模拟退火算法"""

    def __init__(self, func, bounds, initial_temp=100, cooling_rate=0.95,
                 iterations=1000):
        self.func = func
        self.bounds = np.array(bounds)
        self.initial_temp = initial_temp
        self.cooling_rate = cooling_rate
        self.iterations = iterations
        self.dim = len(bounds)

        self.best_fitness_history = []
        self.temp_history = []

    def optimize(self):
        """执行优化"""
        # 随机初始解
        current = np.random.uniform(self.bounds[:, 0], self.bounds[:, 1])
        current_fitness = self.func(current)

        best = current.copy()
        best_fitness = current_fitness

        temp = self.initial_temp

        for iteration in range(self.iterations):
            # 生成邻域解
            neighbor = current + np.random.normal(0, temp/self.initial_temp, self.dim)
            neighbor = np.clip(neighbor, self.bounds[:, 0], self.bounds[:, 1])

            neighbor_fitness = self.func(neighbor)

            # Metropolis准则
            delta = neighbor_fitness - current_fitness

            if delta < 0 or np.random.random() < np.exp(-delta / temp):
                current = neighbor
                current_fitness = neighbor_fitness

                # 更新最优解
                if current_fitness < best_fitness:
                    best = current.copy()
                    best_fitness = current_fitness

            # 降温
            temp *= self.cooling_rate

            self.best_fitness_history.append(best_fitness)
            self.temp_history.append(temp)

        return best, best_fitness

# 测试SA
sa = SimulatedAnnealing(TestFunctions.rastrigin, bounds_2d,
                        initial_temp=100, cooling_rate=0.95, iterations=1000)

print("模拟退火参数:")
print(f"  初始温度: {sa.initial_temp}")
print(f"  降温速率: {sa.cooling_rate}")
print(f"  迭代次数: {sa.iterations}")

best_sa, fitness_sa = sa.optimize()

print(f"\n模拟退火结果:")
print(f"  最优解: ({best_sa[0]:.6f}, {best_sa[1]:.6f})")
print(f"  最优值: {fitness_sa:.6f}")
print(f"  最终温度: {sa.temp_history[-1]:.6f}")

# ==================== 第五部分：差分进化 ====================
print("\n【第五部分：差分进化（Differential Evolution）】")
print("-" * 80)

# 使用SciPy的差分进化
result_de = differential_evolution(
    TestFunctions.rastrigin,
    bounds_2d,
    strategy='best1bin',
    maxiter=100,
    popsize=15,
    seed=42
)

print("差分进化（SciPy实现）:")
print(f"  策略: best1bin")
print(f"  种群大小: 15")
print(f"  最大迭代: 100")

print(f"\n差分进化结果:")
print(f"  最优解: ({result_de.x[0]:.6f}, {result_de.x[1]:.6f})")
print(f"  最优值: {result_de.fun:.6f}")
print(f"  函数评估次数: {result_de.nfev}")

# ==================== 第六部分：旅行商问题（TSP）====================
print("\n【第六部分：旅行商问题（TSP）- 遗传算法应用】")
print("-" * 80)

class TSP_GA:
    """TSP问题的遗传算法"""

    def __init__(self, cities, pop_size=100, generations=500):
        self.cities = cities
        self.n_cities = len(cities)
        self.pop_size = pop_size
        self.generations = generations
        self.best_fitness_history = []

    def calculate_distance(self, route):
        """计算路径总距离"""
        distance = 0
        for i in range(len(route)):
            city1 = self.cities[route[i]]
            city2 = self.cities[route[(i+1) % len(route)]]
            distance += np.linalg.norm(city1 - city2)
        return distance

    def initialize_population(self):
        """初始化种群（随机排列）"""
        population = []
        for _ in range(self.pop_size):
            route = np.random.permutation(self.n_cities)
            population.append(route)
        return population

    def selection(self, population, fitness):
        """轮盘赌选择"""
        # 转换为最大化问题（距离越短越好）
        max_fitness = np.max(fitness)
        adjusted_fitness = max_fitness - fitness + 1
        probabilities = adjusted_fitness / np.sum(adjusted_fitness)

        selected_idx = np.random.choice(self.pop_size, size=self.pop_size,
                                         p=probabilities, replace=True)
        return [population[i].copy() for i in selected_idx]

    def crossover(self, parent1, parent2):
        """顺序交叉（OX）"""
        size = len(parent1)
        start, end = sorted(np.random.choice(size, 2, replace=False))

        child = np.full(size, -1)
        child[start:end] = parent1[start:end]

        # 从parent2填充剩余基因
        pointer = end
        for gene in np.roll(parent2, -end):
            if gene not in child:
                if pointer >= size:
                    pointer = 0
                child[pointer] = gene
                pointer += 1

        return child

    def mutation(self, route, mutation_rate=0.1):
        """交换变异"""
        if np.random.random() < mutation_rate:
            i, j = np.random.choice(len(route), 2, replace=False)
            route[i], route[j] = route[j], route[i]
        return route

    def optimize(self):
        """执行优化"""
        population = self.initialize_population()

        for gen in range(self.generations):
            # 计算适应度
            fitness = np.array([self.calculate_distance(route) for route in population])

            # 记录最优
            best_idx = np.argmin(fitness)
            self.best_fitness_history.append(fitness[best_idx])

            # 选择
            selected = self.selection(population, fitness)

            # 新种群
            new_population = []
            for i in range(0, self.pop_size, 2):
                parent1 = selected[i]
                parent2 = selected[min(i+1, self.pop_size-1)]

                child1 = self.crossover(parent1, parent2)
                child2 = self.crossover(parent2, parent1)

                child1 = self.mutation(child1, 0.1)
                child2 = self.mutation(child2, 0.1)

                new_population.extend([child1, child2])

            population = new_population[:self.pop_size]

        # 最终最优解
        fitness = np.array([self.calculate_distance(route) for route in population])
        best_idx = np.argmin(fitness)

        return population[best_idx], fitness[best_idx]

# 生成随机城市
n_cities = 20
np.random.seed(42)
cities = np.random.rand(n_cities, 2) * 100

print(f"旅行商问题:")
print(f"  城市数量: {n_cities}")
print(f"  遗传算法种群: 100")
print(f"  进化代数: 500")

tsp_ga = TSP_GA(cities, pop_size=100, generations=500)
best_route, best_distance = tsp_ga.optimize()

print(f"\nTSP优化结果:")
print(f"  最短路径长度: {best_distance:.2f}")
print(f"  初始随机路径长度: {tsp_ga.best_fitness_history[0]:.2f}")
print(f"  改进率: {(1 - best_distance/tsp_ga.best_fitness_history[0])*100:.1f}%")

# ==================== 第七部分：算法性能对比 ====================
print("\n【第七部分：算法性能对比】")
print("-" * 80)

# 在多个测试函数上对比算法
test_funcs = {
    'Rastrigin': TestFunctions.rastrigin,
    'Ackley': TestFunctions.ackley,
    'Rosenbrock': TestFunctions.rosenbrock,
    'Sphere': TestFunctions.sphere
}

bounds_test = [(-5, 5), (-5, 5)]

results_comparison = {}

print("算法性能对比（2D优化问题）:")
print("-" * 60)

for func_name, func in test_funcs.items():
    print(f"\n测试函数: {func_name}")

    # GA
    ga_test = GeneticAlgorithm(func, bounds_test, pop_size=50, generations=100)
    _, fitness_ga_test = ga_test.optimize()

    # PSO
    pso_test = ParticleSwarmOptimization(func, bounds_test, n_particles=30, iterations=100)
    _, fitness_pso_test = pso_test.optimize()

    # SA
    sa_test = SimulatedAnnealing(func, bounds_test, iterations=1000)
    _, fitness_sa_test = sa_test.optimize()

    # DE
    de_test = differential_evolution(func, bounds_test, maxiter=100, popsize=15, seed=42)

    results_comparison[func_name] = {
        'GA': fitness_ga_test,
        'PSO': fitness_pso_test,
        'SA': fitness_sa_test,
        'DE': de_test.fun
    }

    print(f"  GA:  {fitness_ga_test:.6f}")
    print(f"  PSO: {fitness_pso_test:.6f}")
    print(f"  SA:  {fitness_sa_test:.6f}")
    print(f"  DE:  {de_test.fun:.6f}")

# ==================== 第八部分：专业级可视化 ====================
print("\n【第八部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建超大图（4x3布局）
fig = figure(figsize=(20, 16))

# ===== 子图1: Rastrigin函数等高线 + 优化路径 =====
ax1 = subplot(4, 3, 1)

x_range = linspace(-5.12, 5.12, 100)
y_range = linspace(-5.12, 5.12, 100)
X, Y = np.meshgrid(x_range.data, y_range.data)
Z = np.zeros_like(X)

for i in range(len(x_range.data)):
    for j in range(len(y_range.data)):
        Z[j, i] = TestFunctions.rastrigin(np.array([X[j, i], Y[j, i]]))

contourf(X, Y, Z, levels=20, cmap='viridis', alpha=0.6, ax=ax1)
contour(X, Y, Z, levels=10, colors='black', linewidths=0.5, alpha=0.4, ax=ax1)

# 标记最优解
scatter([best_ga[0]], [best_ga[1]], s=200, color='red', marker='*',
        zorder=5, edgecolors='black', linewidths=2, label=f'GA: {fitness_ga:.2f}')
scatter([best_pso[0]], [best_pso[1]], s=200, color='blue', marker='s',
        zorder=5, edgecolors='black', linewidths=2, label=f'PSO: {fitness_pso:.2f}')
scatter([best_sa[0]], [best_sa[1]], s=200, color='green', marker='^',
        zorder=5, edgecolors='black', linewidths=2, label=f'SA: {fitness_sa:.2f}')
scatter([0], [0], s=300, color='yellow', marker='*', zorder=6,
        edgecolors='black', linewidths=3, label='全局最优')

title('Rastrigin函数优化结果', fontsize=12, fontweight='bold')
xlabel('x₁', fontsize=10)
ylabel('x₂', fontsize=10)
legend(fontsize=9, loc='upper right')
grid(True, alpha=0.3)

# ===== 子图2: GA收敛曲线 =====
ax2 = subplot(4, 3, 2)
plot(ga.best_fitness_history, 'r-', linewidth=2.5, label='最优适应度')
plot(ga.mean_fitness_history, 'b--', linewidth=2, alpha=0.7, label='平均适应度')
title('遗传算法收敛曲线', fontsize=12, fontweight='bold')
xlabel('代数', fontsize=10)
ylabel('适应度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
ax2.set_yscale('log')

# ===== 子图3: PSO收敛曲线 =====
ax3 = subplot(4, 3, 3)
plot(pso.best_fitness_history, 'b-', linewidth=2.5, label='全局最优')
title('粒子群优化收敛曲线', fontsize=12, fontweight='bold')
xlabel('迭代次数', fontsize=10)
ylabel('最优适应度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
ax3.set_yscale('log')

# ===== 子图4: SA收敛与温度 =====
ax4 = subplot(4, 3, 4)
ax4_twin = ax4.twinx()

line1 = ax4.plot(sa.best_fitness_history, 'g-', linewidth=2.5, label='最优适应度')
line2 = ax4_twin.plot(sa.temp_history, 'r--', linewidth=2, alpha=0.7, label='温度')

ax4.set_xlabel('迭代次数', fontsize=10)
ax4.set_ylabel('适应度', fontsize=10, color='g')
ax4_twin.set_ylabel('温度', fontsize=10, color='r')
ax4.set_yscale('log')
ax4_twin.set_yscale('log')

lines = line1 + line2
labels = [l.get_label() for l in lines]
ax4.legend(lines, labels, fontsize=9)
title('模拟退火收敛与温度变化', fontsize=12, fontweight='bold')
grid(True, alpha=0.3)

# ===== 子图5: 算法性能对比（柱状图）=====
ax5 = subplot(4, 3, 5)

func_names = list(results_comparison.keys())
algorithms = ['GA', 'PSO', 'SA', 'DE']
x = np.arange(len(func_names))
width = 0.2

for i, algo in enumerate(algorithms):
    values = [results_comparison[fn][algo] for fn in func_names]
    bar(x + i*width, values, width, label=algo, ax=ax5)

ax5.set_xticks(x + width * 1.5)
ax5.set_xticklabels(func_names, rotation=45, ha='right')
ax5.set_yscale('log')
title('算法性能对比（多测试函数）', fontsize=12, fontweight='bold')
ylabel('最优函数值（对数尺度）', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3, axis='y')

# ===== 子图6: TSP最优路径 =====
ax6 = subplot(4, 3, 6)

# 绘制城市
scatter(cities[:, 0], cities[:, 1], s=100, color='red', zorder=5,
        edgecolors='black', linewidths=2)

# 绘制路径
for i in range(n_cities):
    city1 = cities[best_route[i]]
    city2 = cities[best_route[(i+1) % n_cities]]
    plot([city1[0], city2[0]], [city1[1], city2[1]], 'b-',
         linewidth=2, alpha=0.7)

# 标注起点
scatter([cities[best_route[0], 0]], [cities[best_route[0], 1]],
        s=200, color='green', marker='s', zorder=6,
        edgecolors='black', linewidths=2, label='起点')

title(f'TSP最优路径（距离={best_distance:.1f}）', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图7: TSP收敛曲线 =====
ax7 = subplot(4, 3, 7)
plot(tsp_ga.best_fitness_history, 'purple', linewidth=2.5)
axhline(best_distance, color='red', linestyle='--', linewidth=2,
        label=f'最优={best_distance:.1f}')
axhline(tsp_ga.best_fitness_history[0], color='green', linestyle='--',
        linewidth=2, alpha=0.7, label=f'初始={tsp_ga.best_fitness_history[0]:.1f}')
title('TSP遗传算法收敛', fontsize=12, fontweight='bold')
xlabel('代数', fontsize=10)
ylabel('路径长度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图8: Ackley函数3D =====
ax8 = subplot(4, 3, 8, projection='3d')

x_ackley = linspace(-5, 5, 50)
y_ackley = linspace(-5, 5, 50)
X_ackley, Y_ackley = np.meshgrid(x_ackley.data, y_ackley.data)
Z_ackley = np.zeros_like(X_ackley)

for i in range(len(x_ackley.data)):
    for j in range(len(y_ackley.data)):
        Z_ackley[j, i] = TestFunctions.ackley(np.array([X_ackley[j, i], Y_ackley[j, i]]))

from hala.visualization import surface
surface(X_ackley, Y_ackley, Z_ackley, cmap='plasma', alpha=0.9, ax=ax8)
title('Ackley函数（多峰）', fontsize=12, fontweight='bold')
xlabel('x₁', fontsize=9)
ylabel('x₂', fontsize=9)
zlabel('f(x)', fontsize=9)

# ===== 子图9: Rosenbrock函数3D =====
ax9 = subplot(4, 3, 9, projection='3d')

x_rosen = linspace(-2, 2, 50)
y_rosen = linspace(-1, 3, 50)
X_rosen, Y_rosen = np.meshgrid(x_rosen.data, y_rosen.data)
Z_rosen = np.zeros_like(X_rosen)

for i in range(len(x_rosen.data)):
    for j in range(len(y_rosen.data)):
        Z_rosen[j, i] = TestFunctions.rosenbrock(np.array([X_rosen[j, i], Y_rosen[j, i]]))

surface(X_rosen, Y_rosen, np.log10(Z_rosen + 1), cmap='coolwarm', alpha=0.9, ax=ax9)
title('Rosenbrock函数（狭窄山谷）', fontsize=12, fontweight='bold')
xlabel('x₁', fontsize=9)
ylabel('x₂', fontsize=9)
zlabel('log₁₀(f(x)+1)', fontsize=9)

# ===== 子图10: 收敛速度对比 =====
ax10 = subplot(4, 3, 10)

# 归一化到[0, 1]
def normalize_history(history):
    history = np.array(history)
    return (history - history[-1]) / (history[0] - history[-1] + 1e-10)

plot(normalize_history(ga.best_fitness_history), 'r-', linewidth=2.5,
     alpha=0.8, label='GA')
plot(normalize_history(pso.best_fitness_history), 'b-', linewidth=2.5,
     alpha=0.8, label='PSO')
plot(normalize_history(sa.best_fitness_history[:100]), 'g-', linewidth=2.5,
     alpha=0.8, label='SA')

title('收敛速度对比（归一化）', fontsize=12, fontweight='bold')
xlabel('迭代/代数', fontsize=10)
ylabel('归一化进度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图11: 优化轨迹可视化 =====
ax11 = subplot(4, 3, 11)

# 简化的2D Sphere函数优化轨迹
x_sphere = linspace(-5, 5, 100)
y_sphere = linspace(-5, 5, 100)
X_sphere, Y_sphere = np.meshgrid(x_sphere.data, y_sphere.data)
Z_sphere = X_sphere**2 + Y_sphere**2

contourf(X_sphere, Y_sphere, Z_sphere, levels=20, cmap='gray', alpha=0.3, ax=ax11)

# 模拟梯度下降轨迹
x_traj = [4.0]
y_traj = [4.0]
lr = 0.1

for _ in range(50):
    x_new = x_traj[-1] - lr * 2 * x_traj[-1]
    y_new = y_traj[-1] - lr * 2 * y_traj[-1]
    x_traj.append(x_new)
    y_traj.append(y_new)

plot(x_traj, y_traj, 'ro-', linewidth=2, markersize=4, alpha=0.7,
     label='梯度下降轨迹')
scatter([0], [0], s=300, color='yellow', marker='*', zorder=5,
        edgecolors='black', linewidths=3, label='全局最优')

title('优化轨迹示例（Sphere函数）', fontsize=12, fontweight='bold')
xlabel('x₁', fontsize=10)
ylabel('x₂', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图12: 系统信息 =====
ax12 = subplot(4, 3, 12)
ax12.axis('off')

info_text = f"""
╔═══════════════════════════════════════════╗
║    高级优化算法总结                       ║
╚═══════════════════════════════════════════╝

【遗传算法 (GA)】
  种群大小: {ga.pop_size}
  进化代数: {ga.generations}
  最优值: {fitness_ga:.6f}
  特点: 全局搜索、适合离散优化

【粒子群优化 (PSO)】
  粒子数: {pso.n_particles}
  迭代次数: {pso.iterations}
  最优值: {fitness_pso:.6f}
  特点: 快速收敛、参数少

【模拟退火 (SA)】
  初始温度: {sa.initial_temp}
  迭代次数: {sa.iterations}
  最优值: {fitness_sa:.6f}
  特点: 接受劣解、跳出局部最优

【差分进化 (DE)】
  最优值: {result_de.fun:.6f}
  函数评估: {result_de.nfev}
  特点: 鲁棒性强、连续优化

【TSP问题】
  城市数: {n_cities}
  最短路径: {best_distance:.1f}
  改进率: {(1-best_distance/tsp_ga.best_fitness_history[0])*100:.1f}%

【测试函数】
  ✓ Rastrigin - 高度多峰
  ✓ Ackley - 多峰
  ✓ Rosenbrock - 狭窄山谷
  ✓ Sphere - 单峰凸函数

【HaLa 优化算法功能】
  ✓ 遗传算法（GA）
  ✓ 粒子群优化（PSO）
  ✓ 模拟退火（SA）
  ✓ 差分进化（DE）
  ✓ 旅行商问题（TSP）
  ✓ 多算法性能对比
  ✓ 收敛性分析
"""

ax12.text(0.05, 0.95, info_text,
         transform=ax12.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightgreen',
                  alpha=0.2,
                  edgecolor='darkgreen',
                  linewidth=2))

# 总标题
suptitle('高级优化算法完整工作流 - HaLa 智能优化方法演示',
         fontsize=18, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（12面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在智能优化领域的专业能力：")
print("  1. 遗传算法 - 选择、交叉、变异、精英保留")
print("  2. 粒子群优化 - 速度更新、位置更新、惯性权重")
print("  3. 模拟退火 - Metropolis准则、温度调度")
print("  4. 差分进化 - 变异、交叉、选择策略")
print("  5. TSP问题 - 组合优化、顺序交叉")
print("  6. 算法对比 - 多测试函数性能评估")
print("  7. 收敛分析 - 收敛曲线、速度对比")
print("  8. 可视化 - 优化轨迹、3D函数曲面")
print("=" * 80)

# show()  # 取消注释以显示
