"""
HaLa 专业示例 18：蒙特卡洛模拟 - 统计抽样与不确定性量化

展示 HaLa 在蒙特卡洛方法领域的专业能力：
- 蒙特卡洛积分（MC Integration）
- 重要性采样（Importance Sampling）
- 马尔可夫链蒙特卡洛（MCMC - Metropolis-Hastings）
- 金融风险分析（VaR、CVaR、期权定价）
- 不确定性传播（Uncertainty Propagation）
- 拉丁超立方采样（LHS）
- 收敛性分析与误差估计
- 蒙特卡洛π估计

应用场景：投资组合风险评估与欧式期权定价
"""

import numpy as np
from scipy import stats

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, linspace, arange,
    sqrt, exp, pi, sin, cos, log,
    mean, std, percentile,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, hist, bar, fill_between,
    axhline, axvline, contour, contourf,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle, boxplot,
)

print("=" * 80)
print("HaLa 专业示例：蒙特卡洛模拟 - 统计抽样与不确定性量化")
print("=" * 80)

# ==================== 第一部分：蒙特卡洛积分 ====================
print("\n【第一部分：蒙特卡洛积分】")
print("-" * 80)

def monte_carlo_integration(func, a, b, n_samples, method='uniform'):
    """
    蒙特卡洛积分

    估计 ∫[a,b] f(x)dx
    """
    if method == 'uniform':
        # 均匀采样
        x_samples = np.random.uniform(a, b, n_samples)
        f_values = func(x_samples)
        integral = (b - a) * np.mean(f_values)
        std_error = (b - a) * np.std(f_values) / np.sqrt(n_samples)

    return integral, std_error, x_samples, f_values

# 测试函数：∫[0,π] sin(x)dx = 2
def test_func(x):
    return np.sin(x)

# 不同样本量
sample_sizes = [100, 500, 1000, 5000, 10000, 50000, 100000]
results = []

print("蒙特卡洛积分: ∫[0,π] sin(x)dx")
print("解析解: 2.0000\n")

for n in sample_sizes:
    integral, error, _, _ = monte_carlo_integration(test_func, 0, np.pi, n)
    results.append((n, integral, error))
    print(f"  n={n:>6}: 估计值={integral:.6f}, 标准误={error:.6f}, 误差={abs(integral-2.0):.6f}")

# 收敛性分析
convergence_error = [abs(r[1] - 2.0) for r in results]
theoretical_error = [1.0 / np.sqrt(n) for n in sample_sizes]

print(f"\n✓ 蒙特卡洛积分完成")
print(f"  收敛速率: O(1/√n)")

# ==================== 第二部分：重要性采样 ====================
print("\n【第二部分：重要性采样（Importance Sampling）】")
print("-" * 80)

def importance_sampling_integration(func, proposal_dist, n_samples):
    """
    重要性采样积分

    估计 E[f(X)] 其中 X ~ target_dist
    使用 proposal_dist 作为提议分布
    """
    # 从提议分布采样
    samples = proposal_dist.rvs(size=n_samples)

    # 计算重要性权重（这里假设均匀目标分布）
    # w(x) = p(x) / q(x)
    target_density = 1 / np.pi  # 均匀分布在[0, π]
    proposal_density = proposal_dist.pdf(samples)

    weights = target_density / proposal_density
    weighted_values = func(samples) * weights

    integral = np.mean(weighted_values)
    std_error = np.std(weighted_values) / np.sqrt(n_samples)

    return integral, std_error, samples, weights

# 使用正态分布作为提议分布
proposal = stats.norm(loc=np.pi/2, scale=1)

n_is = 10000
integral_is, error_is, samples_is, weights_is = importance_sampling_integration(
    test_func, proposal, n_is
)

print(f"重要性采样结果:")
print(f"  样本数: {n_is}")
print(f"  估计值: {integral_is:.6f}")
print(f"  标准误: {error_is:.6f}")
print(f"  真实值: 2.0000")
print(f"  误差: {abs(integral_is - 2.0):.6f}")

# 有效样本量（ESS）
ess = (np.sum(weights_is)**2) / np.sum(weights_is**2)
print(f"\n有效样本量 (ESS): {ess:.0f} / {n_is} ({ess/n_is*100:.1f}%)")

# ==================== 第三部分：马尔可夫链蒙特卡洛（MCMC）====================
print("\n【第三部分：马尔可夫链蒙特卡洛（Metropolis-Hastings）】")
print("-" * 80)

def metropolis_hastings(target_log_prob, initial, n_samples, proposal_std=1.0):
    """
    Metropolis-Hastings MCMC 采样

    参数:
        target_log_prob: 目标分布的对数概率函数
        initial: 初始状态
        n_samples: 样本数
        proposal_std: 提议分布标准差
    """
    samples = np.zeros(n_samples)
    samples[0] = initial

    accepted = 0

    for i in range(1, n_samples):
        # 当前状态
        current = samples[i-1]

        # 提议新状态（正态分布）
        proposed = current + np.random.normal(0, proposal_std)

        # 计算接受概率
        log_alpha = target_log_prob(proposed) - target_log_prob(current)
        alpha = min(1.0, np.exp(log_alpha))

        # 接受/拒绝
        if np.random.uniform() < alpha:
            samples[i] = proposed
            accepted += 1
        else:
            samples[i] = current

    acceptance_rate = accepted / (n_samples - 1)

    return samples, acceptance_rate

# 目标分布：混合高斯分布
def target_log_prob_mixture(x):
    """对数概率：混合高斯分布 0.3*N(-3,1) + 0.7*N(2,1.5)"""
    p1 = 0.3 * stats.norm.pdf(x, loc=-3, scale=1)
    p2 = 0.7 * stats.norm.pdf(x, loc=2, scale=1.5)
    return np.log(p1 + p2 + 1e-10)

# 运行MCMC
n_mcmc = 20000
initial_state = 0.0
mcmc_samples, accept_rate = metropolis_hastings(
    target_log_prob_mixture, initial_state, n_mcmc, proposal_std=2.0
)

print(f"MCMC采样结果:")
print(f"  总样本数: {n_mcmc}")
print(f"  初始状态: {initial_state}")
print(f"  提议标准差: 2.0")
print(f"  接受率: {accept_rate*100:.2f}%")

# 去除burn-in期
burn_in = 1000
mcmc_samples_burned = mcmc_samples[burn_in:]

print(f"\nBurn-in后统计:")
print(f"  有效样本数: {len(mcmc_samples_burned)}")
print(f"  样本均值: {np.mean(mcmc_samples_burned):.4f}")
print(f"  样本标准差: {np.std(mcmc_samples_burned):.4f}")

# ==================== 第四部分：金融风险分析 ====================
print("\n【第四部分：金融风险分析 - 投资组合VaR与CVaR】")
print("-" * 80)

# 生成股票收益率数据（几何布朗运动）
np.random.seed(42)

n_days = 252  # 1年交易日
n_simulations = 10000

# 投资组合参数
initial_value = 100000  # 初始投资10万
mu = 0.10  # 年化收益率
sigma = 0.20  # 年化波动率
dt = 1 / n_days

print(f"投资组合参数:")
print(f"  初始投资: ${initial_value:,.0f}")
print(f"  年化收益率 μ: {mu*100:.1f}%")
print(f"  年化波动率 σ: {sigma*100:.1f}%")
print(f"  模拟天数: {n_days}")
print(f"  蒙特卡洛模拟次数: {n_simulations:,}")

# 蒙特卡洛模拟股票价格路径
portfolio_values = np.zeros((n_simulations, n_days + 1))
portfolio_values[:, 0] = initial_value

for i in range(n_simulations):
    for t in range(n_days):
        # 几何布朗运动
        dW = np.random.normal(0, np.sqrt(dt))
        portfolio_values[i, t+1] = portfolio_values[i, t] * np.exp(
            (mu - 0.5*sigma**2)*dt + sigma*dW
        )

# 计算最终收益
final_values = portfolio_values[:, -1]
returns = (final_values - initial_value) / initial_value

print(f"\n模拟结果统计:")
print(f"  平均最终价值: ${np.mean(final_values):,.2f}")
print(f"  平均收益率: {np.mean(returns)*100:.2f}%")
print(f"  收益率标准差: {np.std(returns)*100:.2f}%")

# VaR计算（Value at Risk）
confidence_levels = [0.90, 0.95, 0.99]
print(f"\n风险价值（VaR）:")

var_results = {}
for conf in confidence_levels:
    var_threshold = np.percentile(returns, (1 - conf) * 100)
    var_dollar = var_threshold * initial_value
    var_results[conf] = (var_threshold, var_dollar)
    print(f"  VaR({conf*100:.0f}%): {var_threshold*100:.2f}% (${abs(var_dollar):,.2f})")

# CVaR计算（Conditional VaR / Expected Shortfall）
print(f"\n条件风险价值（CVaR / Expected Shortfall）:")

for conf in confidence_levels:
    var_threshold = var_results[conf][0]
    # CVaR = 超过VaR的损失的平均值
    tail_losses = returns[returns <= var_threshold]
    cvar = np.mean(tail_losses)
    cvar_dollar = cvar * initial_value
    print(f"  CVaR({conf*100:.0f}%): {cvar*100:.2f}% (${abs(cvar_dollar):,.2f})")

# 计算破产概率（损失>50%）
ruin_prob = np.sum(returns < -0.5) / n_simulations
print(f"\n破产概率（损失>50%）: {ruin_prob*100:.4f}%")

# ==================== 第五部分：欧式期权定价 ====================
print("\n【第五部分：欧式期权定价（Black-Scholes蒙特卡洛）】")
print("-" * 80)

# 期权参数
S0 = 100  # 当前股价
K = 105   # 执行价格
T = 1.0   # 到期时间（年）
r = 0.05  # 无风险利率
sigma_option = 0.20  # 波动率
n_option_sims = 100000

print(f"欧式看涨期权参数:")
print(f"  当前股价 S₀: ${S0}")
print(f"  执行价格 K: ${K}")
print(f"  到期时间 T: {T} 年")
print(f"  无风险利率 r: {r*100:.1f}%")
print(f"  波动率 σ: {sigma_option*100:.1f}%")
print(f"  模拟次数: {n_option_sims:,}")

# 蒙特卡洛模拟终端股价
Z = np.random.standard_normal(n_option_sims)
ST = S0 * np.exp((r - 0.5*sigma_option**2)*T + sigma_option*np.sqrt(T)*Z)

# 期权收益
call_payoff = np.maximum(ST - K, 0)
put_payoff = np.maximum(K - ST, 0)

# 折现到现值
call_price_mc = np.exp(-r*T) * np.mean(call_payoff)
put_price_mc = np.exp(-r*T) * np.mean(put_payoff)

# 标准误
call_std_error = np.exp(-r*T) * np.std(call_payoff) / np.sqrt(n_option_sims)
put_std_error = np.exp(-r*T) * np.std(put_payoff) / np.sqrt(n_option_sims)

print(f"\n蒙特卡洛定价结果:")
print(f"  看涨期权价格: ${call_price_mc:.4f} ± ${call_std_error:.4f}")
print(f"  看跌期权价格: ${put_price_mc:.4f} ± ${put_std_error:.4f}")

# Black-Scholes解析解对比
from scipy.stats import norm

d1 = (np.log(S0/K) + (r + 0.5*sigma_option**2)*T) / (sigma_option*np.sqrt(T))
d2 = d1 - sigma_option*np.sqrt(T)

call_price_bs = S0*norm.cdf(d1) - K*np.exp(-r*T)*norm.cdf(d2)
put_price_bs = K*np.exp(-r*T)*norm.cdf(-d2) - S0*norm.cdf(-d1)

print(f"\nBlack-Scholes解析解:")
print(f"  看涨期权价格: ${call_price_bs:.4f}")
print(f"  看跌期权价格: ${put_price_bs:.4f}")

print(f"\n定价误差:")
print(f"  看涨期权: ${abs(call_price_mc - call_price_bs):.4f}")
print(f"  看跌期权: ${abs(put_price_mc - put_price_bs):.4f}")

# ==================== 第六部分：不确定性传播 ====================
print("\n【第六部分：不确定性传播（Uncertainty Propagation）】")
print("-" * 80)

def nonlinear_system(x, y):
    """非线性系统：z = x² + sin(y)"""
    return x**2 + np.sin(y)

# 输入不确定性
x_mean, x_std = 2.0, 0.5
y_mean, y_std = 1.0, 0.3

print(f"非线性系统: z = x² + sin(y)")
print(f"\n输入不确定性:")
print(f"  x ~ N({x_mean}, {x_std}²)")
print(f"  y ~ N({y_mean}, {y_std}²)")

# 蒙特卡洛传播
n_unc = 50000
x_samples = np.random.normal(x_mean, x_std, n_unc)
y_samples = np.random.normal(y_mean, y_std, n_unc)
z_samples = nonlinear_system(x_samples, y_samples)

print(f"\n蒙特卡洛不确定性传播 (n={n_unc:,}):")
print(f"  z均值: {np.mean(z_samples):.4f}")
print(f"  z标准差: {np.std(z_samples):.4f}")
print(f"  z中位数: {np.median(z_samples):.4f}")
print(f"  z[2.5%, 97.5%]: [{np.percentile(z_samples, 2.5):.4f}, {np.percentile(z_samples, 97.5):.4f}]")

# 一阶泰勒近似（线性化）
# E[z] ≈ f(μx, μy)
# Var[z] ≈ (∂f/∂x)²·σx² + (∂f/∂y)²·σy²

z_mean_taylor = x_mean**2 + np.sin(y_mean)
df_dx = 2 * x_mean
df_dy = np.cos(y_mean)
z_var_taylor = (df_dx**2 * x_std**2) + (df_dy**2 * y_std**2)
z_std_taylor = np.sqrt(z_var_taylor)

print(f"\n一阶泰勒近似:")
print(f"  z均值: {z_mean_taylor:.4f}")
print(f"  z标准差: {z_std_taylor:.4f}")

print(f"\n近似误差:")
print(f"  均值误差: {abs(np.mean(z_samples) - z_mean_taylor):.4f}")
print(f"  标准差误差: {abs(np.std(z_samples) - z_std_taylor):.4f}")

# ==================== 第七部分：拉丁超立方采样 ====================
print("\n【第七部分：拉丁超立方采样（Latin Hypercube Sampling）】")
print("-" * 80)

from scipy.stats import qmc

def latin_hypercube_sampling(n_samples, n_dims):
    """拉丁超立方采样"""
    sampler = qmc.LatinHypercube(d=n_dims, seed=42)
    samples = sampler.random(n=n_samples)
    return samples

# 生成2维LHS样本
n_lhs = 100
lhs_samples = latin_hypercube_sampling(n_lhs, 2)

# 转换到标准正态分布
lhs_normal = stats.norm.ppf(lhs_samples)

print(f"拉丁超立方采样:")
print(f"  样本数: {n_lhs}")
print(f"  维度: 2")
print(f"  样本范围: [0, 1]²")

# 对比：纯随机采样
random_samples = np.random.uniform(0, 1, (n_lhs, 2))

print(f"\n✓ LHS采样完成")
print(f"  优势: 更好的空间覆盖、减少聚类")

# ==================== 第八部分：蒙特卡洛π估计 ====================
print("\n【第八部分：经典示例 - 蒙特卡洛π估计】")
print("-" * 80)

def estimate_pi(n_samples):
    """使用蒙特卡洛方法估计π"""
    # 在[0,1]×[0,1]正方形内随机采样
    x = np.random.uniform(0, 1, n_samples)
    y = np.random.uniform(0, 1, n_samples)

    # 检查点是否在1/4圆内
    inside_circle = (x**2 + y**2) <= 1.0

    # π ≈ 4 × (圆内点数 / 总点数)
    pi_estimate = 4 * np.sum(inside_circle) / n_samples

    return pi_estimate, x, y, inside_circle

# 不同样本量估计π
pi_sample_sizes = [100, 1000, 10000, 100000, 1000000]
pi_results = []

print("蒙特卡洛π估计:")
print(f"真实值: π = {np.pi:.10f}\n")

for n in pi_sample_sizes:
    pi_est, _, _, _ = estimate_pi(n)
    error = abs(pi_est - np.pi)
    pi_results.append((n, pi_est, error))
    print(f"  n={n:>7}: π ≈ {pi_est:.10f}, 误差={error:.10f}")

# 最后一次采样用于可视化
pi_est_final, x_pi, y_pi, inside_pi = estimate_pi(5000)

# ==================== 第九部分：专业级可视化 ====================
print("\n【第九部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建超大图（4x3布局）
fig = figure(figsize=(20, 16))

# ===== 子图1: 蒙特卡洛积分收敛性 =====
ax1 = subplot(4, 3, 1)
plot([r[0] for r in results], convergence_error, 'b-o', linewidth=2.5,
     markersize=8, label='实际误差')
plot(sample_sizes, theoretical_error, 'r--', linewidth=2,
     label='理论误差 O(1/√n)')

ax1.set_xscale('log')
ax1.set_yscale('log')
title('蒙特卡洛积分收敛性', fontsize=12, fontweight='bold')
xlabel('样本数 n', fontsize=10)
ylabel('绝对误差', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3, which='both')

# ===== 子图2: 重要性采样权重分布 =====
ax2 = subplot(4, 3, 2)
hist(weights_is, bins=50, density=True, alpha=0.7, color='blue',
     edgecolor='black', label='权重分布')
axvline(np.mean(weights_is), color='red', linestyle='--', linewidth=2.5,
        label=f'均值={np.mean(weights_is):.2f}')
title('重要性采样权重分布', fontsize=12, fontweight='bold')
xlabel('权重', fontsize=10)
ylabel('密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图3: MCMC轨迹 =====
ax3 = subplot(4, 3, 3)
plot(mcmc_samples[:2000], 'b-', linewidth=1, alpha=0.7, label='MCMC轨迹')
axhline(np.mean(mcmc_samples_burned), color='red', linestyle='--',
        linewidth=2, label=f'均值={np.mean(mcmc_samples_burned):.2f}')
axvline(burn_in, color='orange', linestyle='--', linewidth=2,
        label='Burn-in')
title('MCMC采样轨迹（前2000步）', fontsize=12, fontweight='bold')
xlabel('迭代次数', fontsize=10)
ylabel('样本值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([0, 2000])

# ===== 子图4: MCMC样本直方图 =====
ax4 = subplot(4, 3, 4)

# 目标分布
x_range = linspace(-8, 8, 500)
target_pdf = 0.3*stats.norm.pdf(x_range.data, -3, 1) + 0.7*stats.norm.pdf(x_range.data, 2, 1.5)

hist(mcmc_samples_burned, bins=50, density=True, alpha=0.6, color='blue',
     edgecolor='black', label='MCMC样本')
plot(x_range.data, target_pdf, 'r-', linewidth=2.5, label='目标分布')

title('MCMC样本分布 vs 目标分布', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图5: 投资组合模拟路径 =====
ax5 = subplot(4, 3, 5)

# 绘制部分路径
n_paths_to_plot = 100
time_axis = np.arange(n_days + 1)

for i in range(n_paths_to_plot):
    plot(time_axis, portfolio_values[i, :], 'b-', linewidth=0.5, alpha=0.1)

# 平均路径
mean_path = np.mean(portfolio_values, axis=0)
plot(time_axis, mean_path, 'r-', linewidth=3, label='平均路径')
axhline(initial_value, color='black', linestyle='--', linewidth=2, label='初始值')

title('投资组合价值模拟路径', fontsize=12, fontweight='bold')
xlabel('交易日', fontsize=10)
ylabel('投资组合价值 ($)', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图6: 收益率分布与VaR =====
ax6 = subplot(4, 3, 6)

hist(returns * 100, bins=100, density=True, alpha=0.6, color='lightblue',
     edgecolor='black', label='收益率分布')

# 标记VaR
for conf in [0.95, 0.99]:
    var_val = var_results[conf][0] * 100
    axvline(var_val, color='red' if conf == 0.95 else 'darkred',
            linestyle='--', linewidth=2.5,
            label=f'VaR({conf*100:.0f}%)={var_val:.1f}%')

# 拟合正态分布
mu_fit, std_fit = stats.norm.fit(returns)
x_fit = linspace(-100, 100, 200)
fitted_pdf = stats.norm.pdf(x_fit.data/100, mu_fit, std_fit) / 100
plot(x_fit.data, fitted_pdf, 'g-', linewidth=2.5, label='正态拟合')

title('收益率分布与风险指标', fontsize=12, fontweight='bold')
xlabel('收益率 (%)', fontsize=10)
ylabel('密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([-60, 100])

# ===== 子图7: 期权收益分布 =====
ax7 = subplot(4, 3, 7)

hist(call_payoff, bins=100, density=True, alpha=0.6, color='green',
     edgecolor='black', label='看涨期权收益')
hist(put_payoff, bins=100, density=True, alpha=0.6, color='red',
     edgecolor='black', label='看跌期权收益')

axvline(np.mean(call_payoff), color='darkgreen', linestyle='--',
        linewidth=2, label=f'看涨均值=${np.mean(call_payoff):.2f}')
axvline(np.mean(put_payoff), color='darkred', linestyle='--',
        linewidth=2, label=f'看跌均值=${np.mean(put_payoff):.2f}')

title('期权收益分布', fontsize=12, fontweight='bold')
xlabel('收益 ($)', fontsize=10)
ylabel('密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图8: 不确定性传播 =====
ax8 = subplot(4, 3, 8)

hist(z_samples, bins=100, density=True, alpha=0.6, color='purple',
     edgecolor='black', label='蒙特卡洛传播')

# 标记置信区间
ci_lower = np.percentile(z_samples, 2.5)
ci_upper = np.percentile(z_samples, 97.5)
axvline(ci_lower, color='red', linestyle='--', linewidth=2)
axvline(ci_upper, color='red', linestyle='--', linewidth=2,
        label='95% CI')

# 泰勒近似（正态分布）
x_taylor = linspace(3, 7, 200)
taylor_pdf = stats.norm.pdf(x_taylor.data, z_mean_taylor, z_std_taylor)
plot(x_taylor.data, taylor_pdf, 'g--', linewidth=2.5, label='泰勒近似')

title('不确定性传播: z = x² + sin(y)', fontsize=12, fontweight='bold')
xlabel('z', fontsize=10)
ylabel('密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图9: LHS vs 随机采样 =====
ax9 = subplot(4, 3, 9)

scatter(random_samples[:, 0], random_samples[:, 1], s=30, alpha=0.5,
        color='red', label='随机采样', edgecolors='black', linewidths=0.5)
scatter(lhs_samples[:, 0], lhs_samples[:, 1], s=30, alpha=0.7,
        color='blue', label='LHS采样', edgecolors='black', linewidths=0.5)

title('拉丁超立方采样 vs 随机采样', fontsize=12, fontweight='bold')
xlabel('x₁', fontsize=10)
ylabel('x₂', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([0, 1])
ylim([0, 1])

# ===== 子图10: π估计收敛性 =====
ax10 = subplot(4, 3, 10)

plot([r[0] for r in pi_results], [r[1] for r in pi_results], 'b-o',
     linewidth=2.5, markersize=8, label='蒙特卡洛估计')
axhline(np.pi, color='red', linestyle='--', linewidth=2.5, label=f'真实值 π={np.pi:.6f}')

ax10.set_xscale('log')
title('蒙特卡洛π估计收敛性', fontsize=12, fontweight='bold')
xlabel('样本数 n', fontsize=10)
ylabel('π估计值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3, which='both')
ylim([2.9, 3.3])

# ===== 子图11: π估计可视化 =====
ax11 = subplot(4, 3, 11)

# 绘制圆内和圆外的点
scatter(x_pi[inside_pi], y_pi[inside_pi], s=5, alpha=0.5, color='red',
        label='圆内点')
scatter(x_pi[~inside_pi], y_pi[~inside_pi], s=5, alpha=0.5, color='blue',
        label='圆外点')

# 绘制1/4圆
theta_circle = linspace(0, np.pi/2, 100)
x_circle = np.cos(theta_circle.data)
y_circle = np.sin(theta_circle.data)
plot(x_circle, y_circle, 'black', linewidth=2.5, label='1/4圆')

title(f'蒙特卡洛π估计 (n=5000, π≈{pi_est_final:.4f})',
      fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([0, 1])
ylim([0, 1])
ax11.set_aspect('equal')

# ===== 子图12: 系统信息 =====
ax12 = subplot(4, 3, 12)
ax12.axis('off')

info_text = f"""
╔═══════════════════════════════════════════╗
║    蒙特卡洛模拟总结                       ║
╚═══════════════════════════════════════════╝

【蒙特卡洛积分】
  目标: ∫[0,π] sin(x)dx = 2
  最佳估计: {results[-1][1]:.6f} (n={results[-1][0]:,})
  标准误: {results[-1][2]:.6f}
  收敛率: O(1/√n)

【MCMC采样】
  目标: 混合高斯分布
  样本数: {n_mcmc:,}
  接受率: {accept_rate*100:.1f}%
  样本均值: {np.mean(mcmc_samples_burned):.4f}

【金融风险分析】
  初始投资: ${initial_value:,}
  VaR(95%): ${abs(var_results[0.95][1]):,.0f}
  CVaR(95%): 损失期望
  破产概率: {ruin_prob*100:.4f}%

【期权定价】
  看涨期权:
    蒙特卡洛: ${call_price_mc:.4f}
    Black-Scholes: ${call_price_bs:.4f}
    误差: ${abs(call_price_mc - call_price_bs):.4f}

  看跌期权:
    蒙特卡洛: ${put_price_mc:.4f}
    Black-Scholes: ${put_price_bs:.4f}

【不确定性传播】
  输入: x~N(2,0.5²), y~N(1,0.3²)
  输出均值: {np.mean(z_samples):.4f}
  输出标准差: {np.std(z_samples):.4f}

【π估计】
  最佳估计: {pi_results[-1][1]:.10f}
  真实值: {np.pi:.10f}
  误差: {pi_results[-1][2]:.10f}

【HaLa 蒙特卡洛功能】
  ✓ 蒙特卡洛积分
  ✓ 重要性采样
  ✓ MCMC (Metropolis-Hastings)
  ✓ 金融风险分析 (VaR/CVaR)
  ✓ 期权定价
  ✓ 不确定性传播
  ✓ 拉丁超立方采样
"""

ax12.text(0.05, 0.95, info_text,
         transform=ax12.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightblue',
                  alpha=0.2,
                  edgecolor='darkblue',
                  linewidth=2))

# 总标题
suptitle('蒙特卡洛模拟完整工作流 - HaLa 统计抽样与不确定性量化',
         fontsize=18, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（12面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在蒙特卡洛模拟领域的专业能力：")
print("  1. 蒙特卡洛积分 - O(1/√n)收敛性分析")
print("  2. 重要性采样 - 有效样本量（ESS）计算")
print("  3. MCMC采样 - Metropolis-Hastings算法")
print("  4. 金融风险分析 - VaR、CVaR、破产概率")
print("  5. 期权定价 - 几何布朗运动、Black-Scholes对比")
print("  6. 不确定性传播 - 非线性系统、泰勒近似")
print("  7. 拉丁超立方采样 - 空间填充采样")
print("  8. π估计 - 经典蒙特卡洛示例")
print("=" * 80)

# show()  # 取消注释以显示
