"""
HaLa 专业示例 17：时间序列分析 - ARIMA模型、频谱分析与预测

展示 HaLa 在时间序列分析领域的专业能力：
- 时间序列分解（趋势、季节性、残差）
- 平稳性检验（ADF、KPSS）
- 自相关与偏自相关分析（ACF、PACF）
- ARIMA模型（自回归移动平均）
- 季节性ARIMA（SARIMA）
- 频谱分析（功率谱密度、周期图）
- 预测与置信区间
- 滚动窗口统计

应用场景：股票价格预测与经济时间序列分析
"""

import numpy as np
from scipy import signal, stats

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, linspace, arange,
    fft, ifft, fftfreq,
    sin, cos, exp, pi, sqrt,
    polyfit, polyval,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, bar, fill_between,
    stem, axhline, axvline,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle,
)

print("=" * 80)
print("HaLa 专业示例：时间序列分析 - ARIMA与频谱分析")
print("=" * 80)

# ==================== 第一部分：生成时间序列数据 ====================
print("\n【第一部分：生成模拟时间序列】")
print("-" * 80)

# 生成复杂时间序列：趋势 + 季节性 + 噪声
np.random.seed(42)

n_samples = 365 * 3  # 3年的日数据
t = arange(0, n_samples)

# 1. 线性趋势
trend = 100 + 0.05 * t.data

# 2. 季节性成分（年度周期）
seasonal_annual = 20 * np.sin(2 * np.pi * t.data / 365)

# 3. 季节性成分（月度周期）
seasonal_monthly = 10 * np.sin(2 * np.pi * t.data / 30)

# 4. 白噪声
noise = np.random.normal(0, 5, n_samples)

# 5. 自回归成分（AR）
ar_component = np.zeros(n_samples)
ar_coeff = 0.7
for i in range(1, n_samples):
    ar_component[i] = ar_coeff * ar_component[i-1] + np.random.normal(0, 3)

# 组合时间序列
ts_data = trend + seasonal_annual + seasonal_monthly + noise + ar_component

print(f"时间序列特征:")
print(f"  样本数: {n_samples}")
print(f"  时间跨度: {n_samples/365:.1f} 年")
print(f"  均值: {np.mean(ts_data):.2f}")
print(f"  标准差: {np.std(ts_data):.2f}")
print(f"  最小值: {np.min(ts_data):.2f}")
print(f"  最大值: {np.max(ts_data):.2f}")

print("\n时间序列组成:")
print("  ✓ 线性趋势（斜率=0.05）")
print("  ✓ 年度季节性（周期=365天）")
print("  ✓ 月度季节性（周期=30天）")
print("  ✓ 自回归成分（AR系数=0.7）")
print("  ✓ 高斯白噪声（σ=5）")

# ==================== 第二部分：时间序列分解 ====================
print("\n【第二部分：时间序列分解】")
print("-" * 80)

def moving_average(data, window):
    """移动平均"""
    weights = np.ones(window) / window
    return np.convolve(data, weights, mode='same')

def seasonal_decompose(data, period):
    """
    经典加法分解：Y = T + S + R
    T: 趋势（Trend）
    S: 季节性（Seasonal）
    R: 残差（Residual）
    """
    # 趋势提取（移动平均）
    trend = moving_average(data, period)

    # 去趋势
    detrended = data - trend

    # 季节性提取（按周期平均）
    seasonal = np.zeros(len(data))
    for i in range(period):
        indices = np.arange(i, len(data), period)
        seasonal[indices] = np.nanmean(detrended[indices])

    # 残差
    residual = data - trend - seasonal

    return trend, seasonal, residual

# 分解时间序列（年度周期）
trend_comp, seasonal_comp, residual_comp = seasonal_decompose(ts_data, 365)

print("时间序列分解结果:")
print(f"  趋势方差: {np.nanvar(trend_comp):.2f}")
print(f"  季节性方差: {np.var(seasonal_comp):.2f}")
print(f"  残差方差: {np.var(residual_comp):.2f}")
print(f"  残差均值: {np.nanmean(residual_comp):.4f} (应接近0)")

# 计算方差贡献率
total_var = np.var(ts_data)
trend_var_ratio = np.nanvar(trend_comp) / total_var * 100
seasonal_var_ratio = np.var(seasonal_comp) / total_var * 100
residual_var_ratio = np.var(residual_comp) / total_var * 100

print(f"\n方差贡献率:")
print(f"  趋势: {trend_var_ratio:.1f}%")
print(f"  季节性: {seasonal_var_ratio:.1f}%")
print(f"  残差: {residual_var_ratio:.1f}%")

# ==================== 第三部分：平稳性检验 ====================
print("\n【第三部分：平稳性检验】")
print("-" * 80)

def adf_test(series, name="序列"):
    """增强Dickey-Fuller (ADF) 检验 - 检验平稳性"""
    from statsmodels.tsa.stattools import adfuller

    result = adfuller(series, autolag='AIC')

    print(f"\n{name} ADF检验:")
    print(f"  ADF统计量: {result[0]:.4f}")
    print(f"  p值: {result[1]:.4f}")
    print(f"  滞后阶数: {result[2]}")
    print(f"  样本数: {result[3]}")

    # 临界值
    print(f"  临界值:")
    for key, value in result[4].items():
        print(f"    {key}: {value:.4f}")

    # 判断
    if result[1] < 0.05:
        print(f"  结论: 拒绝原假设，序列平稳 ✓ (p={result[1]:.4f} < 0.05)")
        return True
    else:
        print(f"  结论: 不拒绝原假设，序列非平稳 ✗ (p={result[1]:.4f} > 0.05)")
        return False

# 原始序列平稳性检验
is_stationary_original = adf_test(ts_data, "原始序列")

# 一阶差分
diff_1 = np.diff(ts_data)
is_stationary_diff1 = adf_test(diff_1, "一阶差分序列")

# 去趋势序列
detrended_series = ts_data - trend_comp
is_stationary_detrended = adf_test(detrended_series[~np.isnan(detrended_series)], "去趋势序列")

# ==================== 第四部分：自相关分析 ====================
print("\n【第四部分：自相关与偏自相关分析】")
print("-" * 80)

def acf(series, nlags=40):
    """计算自相关函数（ACF）"""
    from statsmodels.tsa.stattools import acf as sm_acf
    acf_values = sm_acf(series, nlags=nlags, fft=True)
    return acf_values

def pacf(series, nlags=40):
    """计算偏自相关函数（PACF）"""
    from statsmodels.tsa.stattools import pacf as sm_pacf
    pacf_values = sm_pacf(series, nlags=nlags, method='ywm')
    return pacf_values

# 计算ACF和PACF
nlags = 50
acf_values = acf(ts_data, nlags=nlags)
pacf_values = pacf(ts_data, nlags=nlags)

print("自相关分析:")
print(f"  计算滞后阶数: {nlags}")
print(f"  ACF[1]: {acf_values[1]:.4f} (滞后1期自相关)")
print(f"  ACF[7]: {acf_values[7]:.4f} (滞后7期自相关)")
print(f"  ACF[30]: {acf_values[30]:.4f} (滞后30期自相关)")

print(f"\n偏自相关分析:")
print(f"  PACF[1]: {pacf_values[1]:.4f}")
print(f"  PACF[2]: {pacf_values[2]:.4f}")
print(f"  PACF[3]: {pacf_values[3]:.4f}")

# 计算置信区间（95%）
confidence_interval = 1.96 / np.sqrt(len(ts_data))
print(f"\n95%置信区间: ±{confidence_interval:.4f}")

# 识别显著滞后
significant_lags_acf = np.where(np.abs(acf_values[1:]) > confidence_interval)[0] + 1
print(f"显著ACF滞后阶数: {significant_lags_acf[:10]}")

# ==================== 第五部分：ARIMA模型 ====================
print("\n【第五部分：ARIMA模型拟合】")
print("-" * 80)

from statsmodels.tsa.arima.model import ARIMA

# 使用差分后的平稳序列
# ARIMA(p, d, q): p=AR阶数, d=差分阶数, q=MA阶数
p, d, q = 2, 1, 2  # ARIMA(2,1,2)

print(f"ARIMA模型参数:")
print(f"  AR阶数 (p): {p}")
print(f"  差分阶数 (d): {d}")
print(f"  MA阶数 (q): {q}")

# 训练集和测试集划分
train_size = int(len(ts_data) * 0.8)
train_data = ts_data[:train_size]
test_data = ts_data[train_size:]

print(f"\n数据划分:")
print(f"  训练集大小: {len(train_data)}")
print(f"  测试集大小: {len(test_data)}")

# 拟合ARIMA模型
print(f"\n训练ARIMA({p},{d},{q})模型...")
model = ARIMA(train_data, order=(p, d, q))
fitted_model = model.fit()

print(f"✓ 模型训练完成")

# 模型摘要
print(f"\n模型统计:")
print(f"  AIC: {fitted_model.aic:.2f}")
print(f"  BIC: {fitted_model.bic:.2f}")
print(f"  Log-Likelihood: {fitted_model.llf:.2f}")

# 模型参数
print(f"\nAR系数:")
if hasattr(fitted_model, 'arparams'):
    for i, coef in enumerate(fitted_model.arparams):
        print(f"  φ{i+1} = {coef:.4f}")

print(f"\nMA系数:")
if hasattr(fitted_model, 'maparams'):
    for i, coef in enumerate(fitted_model.maparams):
        print(f"  θ{i+1} = {coef:.4f}")

# ==================== 第六部分：预测 ====================
print("\n【第六部分：模型预测与评估】")
print("-" * 80)

# 样本内预测
fitted_values = fitted_model.fittedvalues

# 样本外预测
forecast_steps = len(test_data)
forecast = fitted_model.forecast(steps=forecast_steps)
forecast_result = fitted_model.get_forecast(steps=forecast_steps)
forecast_ci = forecast_result.conf_int()

print(f"预测步数: {forecast_steps}")

# 计算预测误差指标
def evaluate_forecast(actual, predicted):
    """计算预测误差指标"""
    mae = np.mean(np.abs(actual - predicted))
    mse = np.mean((actual - predicted)**2)
    rmse = np.sqrt(mse)
    mape = np.mean(np.abs((actual - predicted) / actual)) * 100

    return mae, mse, rmse, mape

mae, mse, rmse, mape = evaluate_forecast(test_data, forecast)

print(f"\n预测性能指标:")
print(f"  MAE (平均绝对误差): {mae:.4f}")
print(f"  MSE (均方误差): {mse:.4f}")
print(f"  RMSE (均方根误差): {rmse:.4f}")
print(f"  MAPE (平均绝对百分比误差): {mape:.2f}%")

# 计算R²
ss_res = np.sum((test_data - forecast)**2)
ss_tot = np.sum((test_data - np.mean(test_data))**2)
r_squared = 1 - (ss_res / ss_tot)
print(f"  R² (决定系数): {r_squared:.4f}")

# ==================== 第七部分：频谱分析 ====================
print("\n【第七部分：频谱分析 - 功率谱密度】")
print("-" * 80)

# 计算功率谱密度（Welch方法）
from scipy.signal import welch

frequencies, psd = welch(ts_data, fs=1.0, nperseg=256)

print("功率谱密度分析:")
print(f"  采样频率: 1.0 (日数据)")
print(f"  频率分辨率: {frequencies[1] - frequencies[0]:.6f}")

# 找到主导频率
dominant_freq_idx = np.argmax(psd[1:]) + 1  # 排除DC分量
dominant_freq = frequencies[dominant_freq_idx]
dominant_period = 1 / dominant_freq

print(f"\n主导频率:")
print(f"  频率: {dominant_freq:.6f} 周期/天")
print(f"  周期: {dominant_period:.1f} 天")
print(f"  功率: {psd[dominant_freq_idx]:.2f}")

# 找到前5个峰值
peak_indices = np.argsort(psd)[-6:-1][::-1]  # 排除DC
print(f"\n前5个频谱峰值:")
for i, idx in enumerate(peak_indices):
    freq = frequencies[idx]
    period = 1 / freq if freq > 0 else np.inf
    print(f"  {i+1}. 频率={freq:.6f}, 周期={period:.1f}天, 功率={psd[idx]:.2f}")

# 周期图（原始FFT）
fft_result = fft(array(ts_data - np.mean(ts_data)))
frequencies_fft = fftfreq(len(ts_data), 1.0)
power_spectrum = np.abs(fft_result.data)**2 / len(ts_data)

# 只取正频率部分
positive_freq_mask = frequencies_fft.data > 0
freq_positive = frequencies_fft.data[positive_freq_mask]
power_positive = power_spectrum[positive_freq_mask]

print(f"\n✓ 周期图计算完成")
print(f"  频率点数: {len(freq_positive)}")

# ==================== 第八部分：滚动窗口统计 ====================
print("\n【第八部分：滚动窗口统计】")
print("-" * 80)

def rolling_statistics(data, window):
    """计算滚动窗口统计"""
    rolling_mean = np.convolve(data, np.ones(window)/window, mode='valid')

    # 滚动标准差
    rolling_std = np.array([
        np.std(data[i:i+window]) for i in range(len(data) - window + 1)
    ])

    return rolling_mean, rolling_std

window_size = 30  # 30天窗口
rolling_mean, rolling_std = rolling_statistics(ts_data, window_size)

print(f"滚动窗口统计:")
print(f"  窗口大小: {window_size} 天")
print(f"  滚动均值范围: [{np.min(rolling_mean):.2f}, {np.max(rolling_mean):.2f}]")
print(f"  滚动标准差范围: [{np.min(rolling_std):.2f}, {np.max(rolling_std):.2f}]")

# 检测异常值（3σ准则）
mean_global = np.mean(ts_data)
std_global = np.std(ts_data)
outliers = np.abs(ts_data - mean_global) > 3 * std_global
n_outliers = np.sum(outliers)

print(f"\n异常值检测（3σ准则）:")
print(f"  全局均值: {mean_global:.2f}")
print(f"  全局标准差: {std_global:.2f}")
print(f"  异常值数量: {n_outliers}")
print(f"  异常值比例: {n_outliers/len(ts_data)*100:.2f}%")

# ==================== 第九部分：专业级可视化 ====================
print("\n【第九部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建超大图（4x3布局）
fig = figure(figsize=(20, 16))

# ===== 子图1: 原始时间序列 =====
ax1 = subplot(4, 3, 1)
plot(t.data, ts_data, 'b-', linewidth=1.5, alpha=0.8, label='原始序列')
plot(t.data, trend, 'r--', linewidth=2.5, label='真实趋势')
title('原始时间序列', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('数值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图2: 时间序列分解 - 趋势 =====
ax2 = subplot(4, 3, 2)
plot(t.data, trend_comp, 'g-', linewidth=2, label='提取的趋势')
title('趋势成分', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('数值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图3: 时间序列分解 - 季节性 =====
ax3 = subplot(4, 3, 3)
plot(t.data[:365], seasonal_comp[:365], 'orange', linewidth=2, label='季节性成分')
title('季节性成分（1年）', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('数值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图4: 残差 =====
ax4 = subplot(4, 3, 4)
plot(t.data, residual_comp, 'gray', linewidth=1, alpha=0.7, label='残差')
axhline(0, color='black', linestyle='--', linewidth=1.5, alpha=0.5)
axhline(3*np.nanstd(residual_comp), color='red', linestyle='--',
        linewidth=1.5, alpha=0.7, label='±3σ')
axhline(-3*np.nanstd(residual_comp), color='red', linestyle='--',
        linewidth=1.5, alpha=0.7)
title('残差成分', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('数值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图5: ACF图 =====
ax5 = subplot(4, 3, 5)
lags = np.arange(len(acf_values))
stem(lags, acf_values, basefmt=' ', linefmt='b-', markerfmt='bo', ax=ax5)
axhline(confidence_interval, color='red', linestyle='--', linewidth=1.5, alpha=0.7)
axhline(-confidence_interval, color='red', linestyle='--', linewidth=1.5, alpha=0.7)
axhline(0, color='black', linewidth=1)
title('自相关函数（ACF）', fontsize=12, fontweight='bold')
xlabel('滞后阶数', fontsize=10)
ylabel('ACF', fontsize=10)
xlim([0, nlags])
grid(True, alpha=0.3)

# ===== 子图6: PACF图 =====
ax6 = subplot(4, 3, 6)
lags_pacf = np.arange(len(pacf_values))
stem(lags_pacf, pacf_values, basefmt=' ', linefmt='r-', markerfmt='ro', ax=ax6)
axhline(confidence_interval, color='red', linestyle='--', linewidth=1.5, alpha=0.7)
axhline(-confidence_interval, color='red', linestyle='--', linewidth=1.5, alpha=0.7)
axhline(0, color='black', linewidth=1)
title('偏自相关函数（PACF）', fontsize=12, fontweight='bold')
xlabel('滞后阶数', fontsize=10)
ylabel('PACF', fontsize=10)
xlim([0, nlags])
grid(True, alpha=0.3)

# ===== 子图7: ARIMA拟合结果 =====
ax7 = subplot(4, 3, 7)
plot(t.data[:train_size], train_data, 'b-', linewidth=1.5, alpha=0.7, label='训练数据')
plot(t.data[1:train_size], fitted_values, 'r--', linewidth=2, label='拟合值')
title(f'ARIMA({p},{d},{q}) 拟合', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('数值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图8: 预测结果 =====
ax8 = subplot(4, 3, 8)
plot(t.data[:train_size], train_data, 'b-', linewidth=1.5, alpha=0.5, label='训练数据')
plot(t.data[train_size:], test_data, 'g-', linewidth=2, label='实际值')
plot(t.data[train_size:], forecast, 'r--', linewidth=2.5, label='预测值')

# 置信区间
forecast_index = t.data[train_size:]
fill_between(forecast_index, forecast_ci[:, 0], forecast_ci[:, 1],
             alpha=0.2, color='red', label='95%置信区间')

title(f'预测结果 (RMSE={rmse:.2f})', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('数值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图9: 预测残差 =====
ax9 = subplot(4, 3, 9)
residuals_forecast = test_data - forecast
plot(t.data[train_size:], residuals_forecast, 'purple', linewidth=1.5, label='预测残差')
axhline(0, color='black', linestyle='--', linewidth=1.5)
axhline(np.std(residuals_forecast), color='red', linestyle='--', linewidth=1.5, alpha=0.7)
axhline(-np.std(residuals_forecast), color='red', linestyle='--', linewidth=1.5, alpha=0.7)
title('预测残差分析', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('残差', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图10: 功率谱密度（Welch）=====
ax10 = subplot(4, 3, 10)
plot(frequencies, psd, 'b-', linewidth=2)
scatter([dominant_freq], [psd[dominant_freq_idx]], s=200, color='red',
        marker='*', zorder=5, edgecolors='black', linewidths=2,
        label=f'主导周期={dominant_period:.1f}天')
title('功率谱密度（Welch方法）', fontsize=12, fontweight='bold')
xlabel('频率 (周期/天)', fontsize=10)
ylabel('功率谱密度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([0, 0.1])

# ===== 子图11: 周期图（FFT）=====
ax11 = subplot(4, 3, 11)
plot(freq_positive, power_positive, 'g-', linewidth=1.5, alpha=0.8)
title('周期图（FFT）', fontsize=12, fontweight='bold')
xlabel('频率 (周期/天)', fontsize=10)
ylabel('功率', fontsize=10)
grid(True, alpha=0.3)
xlim([0, 0.1])

# ===== 子图12: 滚动窗口统计 =====
ax12 = subplot(4, 3, 12)
t_rolling = t.data[window_size-1:]
plot(t_rolling, rolling_mean, 'b-', linewidth=2, label=f'{window_size}天均值')
fill_between(t_rolling,
             rolling_mean - 2*rolling_std,
             rolling_mean + 2*rolling_std,
             alpha=0.2, color='blue', label='±2σ 带')
title('滚动窗口统计', fontsize=12, fontweight='bold')
xlabel('时间 (天)', fontsize=10)
ylabel('数值', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# 总标题
suptitle('时间序列分析完整工作流 - HaLa ARIMA与频谱分析演示',
         fontsize=18, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（12面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在时间序列分析领域的专业能力：")
print("  1. 时间序列生成 - 趋势+季节性+AR+噪声")
print("  2. 序列分解 - 趋势、季节性、残差分离")
print("  3. 平稳性检验 - ADF检验、差分平稳化")
print("  4. 相关性分析 - ACF、PACF自相关分析")
print("  5. ARIMA建模 - 参数估计、模型拟合")
print("  6. 预测与评估 - 样本外预测、置信区间")
print("  7. 频谱分析 - Welch功率谱、周期图")
print("  8. 滚动统计 - 移动平均、滚动方差")
print("  9. 异常检测 - 3σ准则异常值识别")
print("=" * 80)

# show()  # 取消注释以显示
