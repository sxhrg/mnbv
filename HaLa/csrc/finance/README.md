# HaLa Finance Module

金融工程与计量经济模块 - 完整的金融分析工作流实现

## 模块概述

本模块实现了完整的金融工程、风险管理、时间序列分析和投资组合优化功能，纯C11实现，无外部依赖。

## 目录结构

```
finance/
├── options_pricing.c      # 期权定价模型
├── risk_management.c      # 风险管理与度量
├── time_series.c          # 时间序列分析
├── portfolio.c            # 投资组合优化
├── fixed_income.c         # 固定收益工具
├── arima.c               # ARIMA/SARIMA模型
├── finite_difference.c    # 有限差分方法
├── backtest.c            # 回测框架
└── README.md             # 本文件
```

## 功能模块

### 1. 期权定价 (options_pricing.c)

#### Black-Scholes模型
- `hala_fin_bs_price()` - Black-Scholes期权定价
- `hala_fin_bs_d1_d2()` - 计算d1和d2参数

#### 希腊字母
**一阶希腊字母:**
- `hala_fin_bs_delta()` - Delta (价格敏感度)
- `hala_fin_bs_gamma()` - Gamma (Delta变化率)
- `hala_fin_bs_theta()` - Theta (时间衰减)
- `hala_fin_bs_vega()` - Vega (波动率敏感度)
- `hala_fin_bs_rho()` - Rho (利率敏感度)

**高阶希腊字母:**
- `hala_fin_bs_vanna()` - Vanna (Delta对波动率的敏感度)
- `hala_fin_bs_volga()` - Volga (Vega对波动率的敏感度)
- `hala_fin_bs_charm()` - Charm (Delta时间衰减)
- `hala_fin_bs_speed()` - Speed (Gamma变化率)
- `hala_fin_bs_color()` - Color (Gamma时间衰减)

#### 二叉树方法
- `hala_fin_binomial_crr()` - Cox-Ross-Rubinstein二叉树
- `hala_fin_binomial_jr()` - Jarrow-Rudd二叉树
- 支持欧式和美式期权

#### 蒙特卡洛模拟
- `hala_fin_mc_european()` - 欧式期权蒙特卡洛定价
- `hala_fin_mc_asian()` - 亚式期权定价
- `hala_fin_barrier_option()` - 障碍期权定价

#### 奇异期权
- `hala_fin_digital_option()` - 数字期权
- `hala_fin_barrier_option()` - 障碍期权 (上/下敲入/敲出)

#### 隐含波动率
- `hala_fin_implied_vol()` - Newton-Raphson方法求解隐含波动率

### 2. 风险管理 (risk_management.c)

#### VaR计算
- `hala_fin_var_historical()` - 历史模拟法VaR
- `hala_fin_var_parametric()` - 参数法VaR (正态分布假设)
- `hala_fin_cvar()` - 条件VaR (Expected Shortfall)

#### 风险度量
- `hala_fin_max_drawdown()` - 最大回撤
- `hala_fin_sharpe_ratio()` - 夏普比率
- `hala_fin_sortino_ratio()` - 索提诺比率 (下行风险)
- `hala_fin_calmar_ratio()` - 卡玛比率

#### 相对风险度量
- `hala_fin_beta()` - Beta系数
- `hala_fin_tracking_error()` - 跟踪误差
- `hala_fin_information_ratio()` - 信息比率

### 3. 时间序列分析 (time_series.c)

#### 基础计算
- `hala_fin_log_returns()` - 对数收益率
- `hala_fin_simple_returns()` - 简单收益率
- `hala_fin_rolling_mean()` - 滚动均值
- `hala_fin_rolling_std()` - 滚动标准差

#### 时间序列特征
- `hala_fin_ewma()` - 指数加权移动平均
- `hala_fin_autocorrelation()` - 自相关函数

#### GARCH模型
- `hala_fin_garch11_fit()` - GARCH(1,1)模型拟合
- 使用最大似然估计

### 4. ARIMA模型 (arima.c)

#### ARIMA建模
- `hala_fin_arima_fit()` - ARIMA(p,d,q)模型拟合
- `hala_fin_arima_forecast()` - ARIMA预测
- 支持自动差分和参数估计

#### SARIMA建模
- `hala_fin_sarima_fit()` - 季节性ARIMA模型
- 支持季节性和非季节性成分

#### 辅助功能
- 自相关函数 (ACF)
- 偏自相关函数 (PACF)
- Yule-Walker方程求解
- 创新算法

### 5. 投资组合优化 (portfolio.c)

#### 基础计算
- `hala_fin_portfolio_return()` - 组合收益率
- `hala_fin_portfolio_variance()` - 组合方差

#### 优化方法
- `hala_fin_min_variance_weights()` - 最小方差组合
- `hala_fin_max_sharpe_weights()` - 最大夏普比率组合
- `hala_fin_risk_parity_weights()` - 风险平价组合

#### 有效前沿
- `hala_fin_efficient_frontier()` - 计算有效前沿
- 生成风险-收益曲线

### 6. 固定收益 (fixed_income.c)

#### 债券定价
- `hala_fin_bond_price()` - 债券价格计算
- `hala_fin_bond_yield()` - 到期收益率计算
- `hala_fin_current_yield()` - 当期收益率

#### 久期与凸性
- `hala_fin_duration()` - Macaulay久期
- `hala_fin_modified_duration()` - 修正久期
- `hala_fin_convexity()` - 凸性
- `hala_fin_dv01()` - DV01 (1个基点价值)
- `hala_fin_price_change_approx()` - 价格变化近似

#### 收益率曲线
- `hala_fin_discount_factor()` - 贴现因子
- `hala_fin_forward_rate()` - 远期利率
- `hala_fin_nelson_siegel()` - Nelson-Siegel模型
- `hala_fin_nelson_siegel_svensson()` - Nelson-Siegel-Svensson模型
- `hala_fin_zero_curve_bootstrap()` - 零息曲线自举法

#### 利率衍生品
- `hala_fin_swap_rate()` - 互换利率
- `hala_fin_swap_value()` - 互换价值
- `hala_fin_fra_rate()` - 远期利率协议利率

#### 信用风险
- `hala_fin_credit_default_prob()` - 违约概率
- `hala_fin_credit_spread_from_pd()` - 从违约概率计算信用利差
- `hala_fin_z_spread()` - Z利差

#### 组合久期
- `hala_fin_portfolio_duration()` - 组合久期
- `hala_fin_portfolio_convexity()` - 组合凸性

### 7. 有限差分方法 (finite_difference.c)

#### 欧式期权定价
- `hala_fin_fd_explicit_european()` - 显式有限差分
- `hala_fin_fd_implicit_european()` - 隐式有限差分
- `hala_fin_fd_crank_nicolson_european()` - Crank-Nicolson方法

#### 美式期权定价
- `hala_fin_fd_american()` - 美式期权隐式有限差分
- 支持提前行权约束

#### 技术特点
- 三对角矩阵求解器 (Thomas算法)
- 自动稳定性检查
- 边界条件处理

### 8. 回测框架 (backtest.c)

#### 核心功能
- `hala_fin_portfolio_create()` - 创建投资组合
- `hala_fin_execute_trade()` - 执行交易
- `hala_fin_update_prices()` - 更新价格
- `hala_fin_portfolio_value()` - 计算组合价值
- `hala_fin_record_equity()` - 记录权益曲线

#### 性能分析
- `hala_fin_backtest_metrics()` - 计算回测指标
  - 总收益率
  - 年化收益率
  - 夏普比率
  - 最大回撤
  - 胜率
  - 交易统计

#### 策略示例
- `hala_fin_backtest_sma_crossover()` - 移动平均交叉策略回测

## 使用示例

### 期权定价示例

```c
#include "hala_finance.h"

// Black-Scholes欧式看涨期权
double S = 100.0;    // 标的价格
double K = 100.0;    // 行权价
double T = 1.0;      // 到期时间(年)
double r = 0.05;     // 无风险利率
double sigma = 0.2;  // 波动率
double q = 0.0;      // 股息率

double price = hala_fin_bs_price(S, K, T, r, sigma, q, 1);
double delta = hala_fin_bs_delta(S, K, T, r, sigma, q, 1);
double gamma = hala_fin_bs_gamma(S, K, T, r, sigma, q, 1);

// 二叉树美式期权
double american_price = hala_fin_binomial_crr(S, K, T, r, sigma, q, 100, 0, 1);

// 蒙特卡洛模拟
double mc_price = hala_fin_mc_european(S, K, T, r, sigma, q, 10000, 100, 1, 12345);
```

### 风险管理示例

```c
// 计算VaR
double returns[] = {0.01, -0.02, 0.015, -0.01, 0.02, ...};
int n = 252;  // 一年交易日
double confidence = 0.95;

double var_hist = hala_fin_var_historical(returns, n, confidence);
double var_param = hala_fin_var_parametric(returns, n, confidence);
double cvar = hala_fin_cvar(returns, n, confidence);

// 计算夏普比率
double rf = 0.02 / 252;  // 日无风险利率
double sharpe = hala_fin_sharpe_ratio(returns, n, rf);

// 最大回撤
double prices[] = {100, 102, 98, 105, 103, ...};
double max_dd = hala_fin_max_drawdown(prices, n);
```

### 投资组合优化示例

```c
// 3资产组合
int n_assets = 3;
double expected_returns[] = {0.10, 0.12, 0.08};
double cov_matrix[] = {
    0.04, 0.01, 0.02,
    0.01, 0.09, 0.01,
    0.02, 0.01, 0.03
};

// 最小方差组合
double min_var_weights[3];
hala_fin_min_variance_weights(cov_matrix, n_assets, min_var_weights);

// 最大夏普比率组合
double max_sharpe_weights[3];
double rf = 0.03;
hala_fin_max_sharpe_weights(expected_returns, cov_matrix, n_assets, rf, max_sharpe_weights);

// 风险平价组合
double risk_parity_weights[3];
hala_fin_risk_parity_weights(cov_matrix, n_assets, risk_parity_weights, 1e-6, 100);
```

### 时间序列分析示例

```c
// 计算收益率
double prices[] = {100, 102, 101, 105, 103, ...};
int n = 100;
double returns[99];
hala_fin_log_returns(prices, n, returns);

// GARCH(1,1)拟合
double omega, alpha, beta;
hala_fin_garch11_fit(returns, 99, &omega, &alpha, &beta, 100, 1e-6);

// ARIMA建模
double ar_params[2], ma_params[1], intercept;
hala_fin_arima_fit(prices, n, 2, 1, 1, ar_params, ma_params, &intercept);

// 预测
double forecast[10];
hala_fin_arima_forecast(prices, n, ar_params, 2, ma_params, 1, intercept, 10, forecast);
```

### 回测示例

```c
// 移动平均交叉策略回测
double prices[] = {100, 102, 101, 105, 103, ...};
int n = 252;
int short_window = 20;
int long_window = 50;
double initial_cash = 100000.0;

hala_backtest_metrics_t metrics;
hala_fin_backtest_sma_crossover(prices, n, short_window, long_window, 
                                 initial_cash, &metrics);

printf("总收益率: %.2f%%\n", metrics.total_return * 100);
printf("年化收益率: %.2f%%\n", metrics.annualized_return * 100);
printf("夏普比率: %.2f\n", metrics.sharpe_ratio);
printf("最大回撤: %.2f%%\n", metrics.max_drawdown * 100);
printf("胜率: %.2f%%\n", metrics.win_rate * 100);
```

## 性能特点

1. **纯C11实现** - 无外部依赖，易于集成
2. **高性能** - 优化的数值算法
3. **内存安全** - 完整的错误检查
4. **可扩展** - 模块化设计
5. **跨平台** - Windows首发，支持其他平台

## 与其他模块集成

本模块依赖以下HaLa核心模块：
- `hala_stats.h` - 统计分布和假设检验
- `hala_linalg.h` - 线性代数运算
- `hala_optim.h` - 优化算法
- `hala_random.h` - 随机数生成

## 编译说明

```bash
# 编译单个文件
gcc -c options_pricing.c -I../include -O3 -std=c11

# 编译整个模块
gcc -c *.c -I../include -O3 -std=c11

# 链接到HaLa库
gcc -o test_finance test.c *.o -L../lib -lhala -lm
```

## 对标产品

本模块对标以下业界标准：
- **QuantLib** - 期权定价和固定收益
- **statsmodels** - 时间序列分析
- **Zipline** - 回测框架
- **R quantmod** - 量化分析

## 未来扩展

计划添加的功能：
1. 更多奇异期权类型
2. 利率模型 (Vasicek, CIR, HJM)
3. 信用衍生品定价
4. 高频交易回测
5. 机器学习集成
6. GPU加速蒙特卡洛

## 许可证

Copyright (c) HaLa Project
纯自研算法库，无第三方依赖

## 联系方式

技术问题请参考主项目文档或提交issue。
