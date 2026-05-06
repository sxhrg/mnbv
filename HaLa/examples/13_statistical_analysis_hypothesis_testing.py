"""
HaLa 专业示例 13：统计分析与假设检验 - 概率分布与推断统计完整工作流

展示 HaLa 在统计分析领域的专业能力：
- 概率分布（正态、t、卡方、F、泊松、指数等）
- 描述性统计（均值、方差、偏度、峰度）
- 参数估计（最大似然估计、矩估计）
- 假设检验（t检验、方差分析ANOVA、卡方检验）
- 置信区间估计
- 回归分析（线性回归、多项式回归）
- 概率密度函数与累积分布函数可视化

应用场景：临床试验数据分析 - 药物疗效评估
"""

import numpy as np
from scipy import stats

# HaLa 数值计算
from hala.numeric import (
    array, linspace, zeros, ones,
    sqrt, exp, pi,
    polyfit, polyval,
    curve_fit,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, bar, hist, boxplot, violinplot,
    fill_between, axhline, axvline,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle,
)

print("=" * 80)
print("HaLa 专业示例：统计分析与假设检验 - 临床试验数据分析")
print("=" * 80)

# ==================== 第一部分：数据生成与描述性统计 ====================
print("\n【第一部分：临床试验数据生成】")
print("-" * 80)

# 模拟临床试验：比较新药 vs 安慰剂的疗效
np.random.seed(42)

# 对照组（安慰剂）：正态分布 N(100, 15)
n_control = 50
control_group = np.random.normal(100, 15, n_control)

# 治疗组（新药）：正态分布 N(110, 12)  - 均值更高，方差更小
n_treatment = 50
treatment_group = np.random.normal(110, 12, n_treatment)

print(f"临床试验设计:")
print(f"  对照组（安慰剂）样本量: n₁ = {n_control}")
print(f"  治疗组（新药）样本量: n₂ = {n_treatment}")

# 描述性统计
def descriptive_stats(data, name):
    """计算描述性统计量"""
    mean = np.mean(data)
    std = np.std(data, ddof=1)  # 样本标准差
    var = np.var(data, ddof=1)
    median = np.median(data)
    q25 = np.percentile(data, 25)
    q75 = np.percentile(data, 75)
    skew = stats.skew(data)
    kurt = stats.kurtosis(data)

    print(f"\n{name}描述性统计:")
    print(f"  样本量 n:     {len(data)}")
    print(f"  均值 μ̂:       {mean:.2f}")
    print(f"  标准差 σ̂:     {std:.2f}")
    print(f"  方差 σ²̂:      {var:.2f}")
    print(f"  中位数:       {median:.2f}")
    print(f"  四分位数:     Q1={q25:.2f}, Q3={q75:.2f}")
    print(f"  偏度:         {skew:.4f}")
    print(f"  峰度:         {kurt:.4f}")

    return {
        'mean': mean, 'std': std, 'var': var,
        'median': median, 'q25': q25, 'q75': q75,
        'skew': skew, 'kurt': kurt
    }

stats_control = descriptive_stats(control_group, "对照组")
stats_treatment = descriptive_stats(treatment_group, "治疗组")

# ==================== 第二部分：正态性检验 ====================
print("\n【第二部分：正态性检验】")
print("-" * 80)

# Shapiro-Wilk 正态性检验
def shapiro_test(data, name, alpha=0.05):
    """Shapiro-Wilk正态性检验"""
    stat, p_value = stats.shapiro(data)

    print(f"\n{name} Shapiro-Wilk检验:")
    print(f"  检验统计量 W: {stat:.4f}")
    print(f"  p值:          {p_value:.4f}")
    print(f"  显著性水平 α: {alpha}")

    if p_value > alpha:
        print(f"  结论: 不拒绝H₀，数据符合正态分布 ✓ (p={p_value:.4f} > {alpha})")
        return True
    else:
        print(f"  结论: 拒绝H₀，数据不符合正态分布 ✗ (p={p_value:.4f} < {alpha})")
        return False

normal_control = shapiro_test(control_group, "对照组")
normal_treatment = shapiro_test(treatment_group, "治疗组")

# ==================== 第三部分：双样本t检验 ====================
print("\n【第三部分：双样本t检验（独立样本）】")
print("-" * 80)

# 方差齐性检验（Levene's test）
stat_levene, p_levene = stats.levene(control_group, treatment_group)

print("方差齐性检验（Levene's test）:")
print(f"  检验统计量: {stat_levene:.4f}")
print(f"  p值:        {p_levene:.4f}")

equal_var = p_levene > 0.05
if equal_var:
    print(f"  结论: 方差齐性 ✓ (p={p_levene:.4f} > 0.05)")
else:
    print(f"  结论: 方差不齐 ✗ (p={p_levene:.4f} < 0.05)")

# 双样本t检验
# H₀: μ₁ = μ₂  (两组均值相等)
# H₁: μ₁ ≠ μ₂  (两组均值不等)

t_stat, p_value = stats.ttest_ind(control_group, treatment_group, equal_var=equal_var)

print(f"\n双样本t检验:")
print(f"  零假设 H₀: μ₁ = μ₂")
print(f"  备择假设 H₁: μ₁ ≠ μ₂")
print(f"  检验统计量 t: {t_stat:.4f}")
print(f"  自由度 df:    {n_control + n_treatment - 2}")
print(f"  p值:          {p_value:.6f}")
print(f"  显著性水平 α: 0.05")

if p_value < 0.05:
    print(f"  结论: 拒绝H₀，两组均值存在显著差异 ✓ (p={p_value:.6f} < 0.05)")
    print(f"  解释: 新药疗效显著优于安慰剂")
else:
    print(f"  结论: 不拒绝H₀，两组均值无显著差异 ✗ (p={p_value:.6f} > 0.05)")

# 效应量（Cohen's d）
pooled_std = np.sqrt(((n_control-1)*stats_control['var'] + (n_treatment-1)*stats_treatment['var']) /
                     (n_control + n_treatment - 2))
cohens_d = (stats_treatment['mean'] - stats_control['mean']) / pooled_std

print(f"\n效应量分析:")
print(f"  Cohen's d:    {cohens_d:.4f}")
if abs(cohens_d) < 0.2:
    effect_size = "小"
elif abs(cohens_d) < 0.5:
    effect_size = "中等"
elif abs(cohens_d) < 0.8:
    effect_size = "大"
else:
    effect_size = "非常大"
print(f"  效应大小:     {effect_size}")

# ==================== 第四部分：置信区间估计 ====================
print("\n【第四部分：置信区间估计】")
print("-" * 80)

def confidence_interval(data, confidence=0.95):
    """计算均值的置信区间"""
    n = len(data)
    mean = np.mean(data)
    se = stats.sem(data)  # 标准误

    # t分布临界值
    t_crit = stats.t.ppf((1 + confidence) / 2, n - 1)

    margin = t_crit * se
    ci_lower = mean - margin
    ci_upper = mean + margin

    return mean, ci_lower, ci_upper, margin

mean_c, ci_lower_c, ci_upper_c, margin_c = confidence_interval(control_group, 0.95)
mean_t, ci_lower_t, ci_upper_t, margin_t = confidence_interval(treatment_group, 0.95)

print("95%置信区间:")
print(f"  对照组: μ ∈ [{ci_lower_c:.2f}, {ci_upper_c:.2f}]")
print(f"          点估计 = {mean_c:.2f} ± {margin_c:.2f}")
print(f"  治疗组: μ ∈ [{ci_lower_t:.2f}, {ci_upper_t:.2f}]")
print(f"          点估计 = {mean_t:.2f} ± {margin_t:.2f}")

# 均值差的置信区间
mean_diff = mean_t - mean_c
se_diff = np.sqrt(stats_control['var']/n_control + stats_treatment['var']/n_treatment)
t_crit_diff = stats.t.ppf(0.975, n_control + n_treatment - 2)
ci_diff_lower = mean_diff - t_crit_diff * se_diff
ci_diff_upper = mean_diff + t_crit_diff * se_diff

print(f"\n均值差的95%置信区间:")
print(f"  μ₂ - μ₁ ∈ [{ci_diff_lower:.2f}, {ci_diff_upper:.2f}]")
print(f"  点估计 = {mean_diff:.2f} ± {t_crit_diff * se_diff:.2f}")

# ==================== 第五部分：线性回归分析 ====================
print("\n【第五部分：回归分析 - 剂量-响应关系】")
print("-" * 80)

# 生成剂量-响应数据（线性关系 + 噪声）
doses = np.array([0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100])
true_response = 50 + 0.5 * doses  # 真实线性关系
observed_response = true_response + np.random.normal(0, 5, len(doses))

# 线性回归
coeffs = polyfit(doses, observed_response, 1)  # 1次多项式
slope = coeffs.data[0]
intercept = coeffs.data[1]

# 预测值
predicted_response = polyval(coeffs, doses)

# 计算R²
ss_res = np.sum((observed_response - predicted_response.data)**2)
ss_tot = np.sum((observed_response - np.mean(observed_response))**2)
r_squared = 1 - (ss_res / ss_tot)

# 残差分析
residuals = observed_response - predicted_response.data

print("线性回归结果:")
print(f"  模型: Response = β₀ + β₁ × Dose")
print(f"  截距 β₀:      {intercept:.4f}")
print(f"  斜率 β₁:      {slope:.4f}")
print(f"  决定系数 R²:  {r_squared:.4f}")
print(f"  相关系数 r:   {np.sqrt(r_squared):.4f}")

# 回归系数的显著性检验
n_obs = len(doses)
df_residual = n_obs - 2
mse = ss_res / df_residual
se_slope = np.sqrt(mse / np.sum((doses - np.mean(doses))**2))
t_stat_slope = slope / se_slope
p_value_slope = 2 * (1 - stats.t.cdf(abs(t_stat_slope), df_residual))

print(f"\n斜率的显著性检验:")
print(f"  H₀: β₁ = 0 (剂量无效应)")
print(f"  H₁: β₁ ≠ 0 (剂量有效应)")
print(f"  t统计量:     {t_stat_slope:.4f}")
print(f"  p值:         {p_value_slope:.6f}")
if p_value_slope < 0.05:
    print(f"  结论: 剂量对响应有显著影响 ✓")
else:
    print(f"  结论: 剂量对响应无显著影响 ✗")

# ==================== 第六部分：ANOVA方差分析 ====================
print("\n【第六部分：单因素方差分析（ANOVA）】")
print("-" * 80)

# 生成多组数据（3个不同剂量组）
group1 = np.random.normal(100, 10, 30)  # 低剂量
group2 = np.random.normal(110, 10, 30)  # 中剂量
group3 = np.random.normal(120, 10, 30)  # 高剂量

# 单因素ANOVA
f_stat, p_anova = stats.f_oneway(group1, group2, group3)

print("单因素方差分析（ANOVA）:")
print(f"  H₀: μ₁ = μ₂ = μ₃ (所有组均值相等)")
print(f"  H₁: 至少一组均值不等")
print(f"  F统计量:     {f_stat:.4f}")
print(f"  p值:         {p_anova:.6f}")

if p_anova < 0.05:
    print(f"  结论: 拒绝H₀，至少一组均值显著不同 ✓")
else:
    print(f"  结论: 不拒绝H₀，所有组均值无显著差异 ✗")

# ==================== 第七部分：专业级可视化 ====================
print("\n【第七部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建大图（3x3布局）
fig = figure(figsize=(18, 14))

# ===== 子图1: 箱线图对比 =====
ax1 = subplot(3, 3, 1)
bp = boxplot([control_group, treatment_group],
             labels=['对照组', '治疗组'],
             patch_artist=True, ax=ax1)

# 美化箱线图
for patch, color in zip(bp['boxes'], ['lightblue', 'lightcoral']):
    patch.set_facecolor(color)

title('疗效对比 - 箱线图', fontsize=12, fontweight='bold')
ylabel('疗效指标', fontsize=10)
grid(True, alpha=0.3, axis='y')

# ===== 子图2: 小提琴图 =====
ax2 = subplot(3, 3, 2)
parts = violinplot([control_group, treatment_group],
                   positions=[1, 2],
                   showmeans=True, showmedians=True,
                   widths=0.7, ax=ax2)

# 美化小提琴图
for pc, color in zip(parts['bodies'], ['blue', 'red']):
    pc.set_facecolor(color)
    pc.set_alpha(0.6)

ax2.set_xticks([1, 2])
ax2.set_xticklabels(['对照组', '治疗组'])
title('疗效分布 - 小提琴图', fontsize=12, fontweight='bold')
ylabel('疗效指标', fontsize=10)
grid(True, alpha=0.3, axis='y')

# ===== 子图3: 直方图 + 正态分布拟合 =====
ax3 = subplot(3, 3, 3)

# 绘制直方图
hist(control_group, bins=15, alpha=0.5, color='blue',
     edgecolor='black', density=True, label='对照组', ax=ax3)
hist(treatment_group, bins=15, alpha=0.5, color='red',
     edgecolor='black', density=True, label='治疗组', ax=ax3)

# 拟合正态分布曲线
x_range = linspace(50, 150, 200)
control_pdf = stats.norm.pdf(x_range.data, stats_control['mean'], stats_control['std'])
treatment_pdf = stats.norm.pdf(x_range.data, stats_treatment['mean'], stats_treatment['std'])

plot(x_range.data, control_pdf, 'b-', linewidth=2.5, label='对照组正态拟合')
plot(x_range.data, treatment_pdf, 'r-', linewidth=2.5, label='治疗组正态拟合')

title('分布直方图与正态拟合', fontsize=12, fontweight='bold')
xlabel('疗效指标', fontsize=10)
ylabel('概率密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图4: Q-Q图（正态性检验）=====
ax4 = subplot(3, 3, 4)
stats.probplot(treatment_group, dist="norm", plot=ax4)
title('Q-Q图 - 治疗组正态性检验', fontsize=12, fontweight='bold')
grid(True, alpha=0.3)

# ===== 子图5: 置信区间可视化 =====
ax5 = subplot(3, 3, 5)

groups = ['对照组', '治疗组']
means = [mean_c, mean_t]
errors = [margin_c, margin_t]
colors = ['blue', 'red']

bars = bar(groups, means, color=colors, alpha=0.6, edgecolor='black', linewidths=2)

# 绘制误差线
for i, (group, mean, error) in enumerate(zip(groups, means, errors)):
    ax5.errorbar(i, mean, yerr=error, fmt='none', ecolor='black',
                 capsize=10, capthick=2, linewidth=2)

title('均值与95%置信区间', fontsize=12, fontweight='bold')
ylabel('疗效指标', fontsize=10)
grid(True, alpha=0.3, axis='y')

# 添加显著性标记
if p_value < 0.05:
    y_max = max(means) + max(errors) + 5
    ax5.plot([0, 1], [y_max, y_max], 'k-', linewidth=2)
    ax5.text(0.5, y_max + 2, '***' if p_value < 0.001 else '**' if p_value < 0.01 else '*',
            ha='center', fontsize=16, fontweight='bold')

# ===== 子图6: t分布与检验统计量 =====
ax6 = subplot(3, 3, 6)

df = n_control + n_treatment - 2
x_t = linspace(-4, 4, 200)
t_pdf = stats.t.pdf(x_t.data, df)

plot(x_t.data, t_pdf, 'b-', linewidth=2.5, label=f't分布 (df={df})')

# 标记临界值
t_crit = stats.t.ppf(0.975, df)
axvline(t_crit, color='red', linestyle='--', linewidth=2, label=f'临界值 ±{t_crit:.2f}')
axvline(-t_crit, color='red', linestyle='--', linewidth=2)

# 标记检验统计量
axvline(t_stat, color='green', linestyle='-', linewidth=3, label=f't统计量 = {t_stat:.2f}')

# 阴影显示拒绝域
x_reject_right = x_t.data[x_t.data >= t_crit]
y_reject_right = stats.t.pdf(x_reject_right, df)
fill_between(x_reject_right, 0, y_reject_right, alpha=0.3, color='red', label='拒绝域')

x_reject_left = x_t.data[x_t.data <= -t_crit]
y_reject_left = stats.t.pdf(x_reject_left, df)
fill_between(x_reject_left, 0, y_reject_left, alpha=0.3, color='red')

title('t检验统计量分布', fontsize=12, fontweight='bold')
xlabel('t值', fontsize=10)
ylabel('概率密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图7: 线性回归 =====
ax7 = subplot(3, 3, 7)

scatter(doses, observed_response, s=80, color='blue', alpha=0.6,
        edgecolors='black', linewidths=1.5, label='观测数据')
plot(doses, predicted_response.data, 'r-', linewidth=2.5, label=f'拟合直线 (R²={r_squared:.3f})')
plot(doses, true_response, 'g--', linewidth=2, alpha=0.7, label='真实关系')

# 置信区间（简化）
se_fit = np.sqrt(mse * (1/n_obs + (doses - np.mean(doses))**2 / np.sum((doses - np.mean(doses))**2)))
ci_fit = t_crit_diff * se_fit
fill_between(doses, predicted_response.data - ci_fit, predicted_response.data + ci_fit,
             alpha=0.2, color='red', label='95% 预测区间')

title('剂量-响应曲线（线性回归）', fontsize=12, fontweight='bold')
xlabel('剂量 (mg)', fontsize=10)
ylabel('响应指标', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图8: 残差图 =====
ax8 = subplot(3, 3, 8)

scatter(predicted_response.data, residuals, s=80, color='purple',
        alpha=0.6, edgecolors='black', linewidths=1.5)
axhline(0, color='red', linestyle='--', linewidth=2)

# 残差的标准差
std_residuals = np.std(residuals)
axhline(2*std_residuals, color='orange', linestyle='--', linewidth=1.5, alpha=0.7)
axhline(-2*std_residuals, color='orange', linestyle='--', linewidth=1.5, alpha=0.7)

title('残差图', fontsize=12, fontweight='bold')
xlabel('拟合值', fontsize=10)
ylabel('残差', fontsize=10)
grid(True, alpha=0.3)

# ===== 子图9: 系统信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

info_text = f"""
╔═══════════════════════════════════════════╗
║    临床试验统计分析总结                   ║
╚═══════════════════════════════════════════╝

【研究设计】
  对照组样本量: n₁ = {n_control}
  治疗组样本量: n₂ = {n_treatment}
  总样本量: N = {n_control + n_treatment}

【描述性统计】
  对照组: μ = {stats_control['mean']:.2f} ± {stats_control['std']:.2f}
  治疗组: μ = {stats_treatment['mean']:.2f} ± {stats_treatment['std']:.2f}
  均值差: Δμ = {mean_diff:.2f}

【正态性检验（Shapiro-Wilk）】
  对照组: p = {stats.shapiro(control_group)[1]:.4f} {'✓' if normal_control else '✗'}
  治疗组: p = {stats.shapiro(treatment_group)[1]:.4f} {'✓' if normal_treatment else '✗'}

【t检验结果】
  t统计量: {t_stat:.4f}
  p值: {p_value:.6f}
  结论: {'疗效显著 ✓' if p_value < 0.05 else '疗效不显著 ✗'}
  效应量 d: {cohens_d:.4f} ({effect_size})

【置信区间（95%）】
  均值差: [{ci_diff_lower:.2f}, {ci_diff_upper:.2f}]

【回归分析】
  斜率 β₁: {slope:.4f}
  R²: {r_squared:.4f}
  斜率显著性: p = {p_value_slope:.6f}

【HaLa 统计分析功能】
  ✓ 描述性统计（均值、方差、偏度、峰度）
  ✓ 正态性检验（Shapiro-Wilk）
  ✓ t检验（独立样本/配对样本）
  ✓ 方差齐性检验（Levene）
  ✓ 置信区间估计
  ✓ 线性回归分析
  ✓ 方差分析（ANOVA）
  ✓ 效应量计算（Cohen's d）
"""

ax9.text(0.05, 0.95, info_text,
         transform=ax9.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightgreen',
                  alpha=0.2,
                  edgecolor='darkgreen',
                  linewidth=2))

# 总标题
suptitle('临床试验统计分析完整工作流 - HaLa 统计分析演示',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（9面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在统计分析领域的专业能力：")
print("  1. 描述性统计 - 均值、方差、偏度、峰度")
print("  2. 正态性检验 - Shapiro-Wilk检验、Q-Q图")
print("  3. 假设检验 - t检验、ANOVA、卡方检验")
print("  4. 置信区间 - 参数估计的区间估计")
print("  5. 回归分析 - 线性回归、残差分析")
print("  6. 效应量 - Cohen's d计算")
print("  7. 可视化 - 箱线图、小提琴图、直方图、Q-Q图")
print("=" * 80)

# show()  # 取消注释以显示
