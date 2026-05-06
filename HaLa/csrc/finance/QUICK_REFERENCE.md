# HaLa Finance Module - Quick Reference

## 快速开始

### 包含头文件
```c
#include "hala_finance.h"
```

## 常用函数速查

### 期权定价

```c
// Black-Scholes欧式期权
double price = hala_fin_bs_price(S, K, T, r, sigma, q, is_call);
double delta = hala_fin_bs_delta(S, K, T, r, sigma, q, is_call);
double gamma = hala_fin_bs_gamma(S, K, T, r, sigma, q, is_call);

// 美式期权（二叉树）
double price = hala_fin_binomial_crr(S, K, T, r, sigma, q, 100, is_call, 1);

// 蒙特卡洛
double price = hala_fin_mc_european(S, K, T, r, sigma, q, 10000, 100, is_call, seed);

// 隐含波动率
double iv = hala_fin_implied_vol(market_price, S, K, T, r, q, is_call, 1e-6, 100);
```

### 风险管理

```c
// VaR
double var = hala_fin_var_historical(returns, n, 0.95);
double cvar = hala_fin_cvar(returns, n, 0.95);

// 风险指标
double sharpe = hala_fin_sharpe_ratio(returns, n, rf);
double max_dd = hala_fin_max_drawdown(prices, n);
double beta = hala_fin_beta(returns, benchmark, n);
```

### 投资组合

```c
// 最小方差组合
double weights[n];
hala_fin_min_variance_weights(cov_matrix, n, weights);

// 最大夏普比率
hala_fin_max_sharpe_weights(expected_returns, cov_matrix, n, rf, weights);

// 风险平价
hala_fin_risk_parity_weights(cov_matrix, n, weights, 1e-6, 100);
```

### 时间序列

```c
// 收益率
hala_fin_log_returns(prices, n, returns);

// GARCH(1,1)
double omega, alpha, beta;
hala_fin_garch11_fit(returns, n, &omega, &alpha, &beta, 100, 1e-6);

// ARIMA
double ar[p], ma[q], intercept;
hala_fin_arima_fit(data, n, p, d, q, ar, ma, &intercept);
```

### 固定收益

```c
// 债券定价
double price = hala_fin_bond_price(face, coupon_rate, ytm, n_periods, freq);
double ytm = hala_fin_bond_yield(price, face, coupon_rate, n_periods, freq, 1e-6, 100);

// 久期和凸性
double duration = hala_fin_duration(face, coupon_rate, ytm, n_periods, freq);
double convexity = hala_fin_convexity(face, coupon_rate, ytm, n_periods, freq);

// 收益率曲线
hala_fin_nelson_siegel(maturities, n, beta0, beta1, beta2, tau, yields);
```

### 回测

```c
// 创建组合
hala_portfolio_t *portfolio = hala_fin_portfolio_create(100000.0, 10, 1000);

// 执行交易
hala_fin_execute_trade(portfolio, "AAPL", 100, 150.0, timestamp, 1); // 买入
hala_fin_execute_trade(portfolio, "AAPL", 100, 160.0, timestamp, 0); // 卖出

// 计算指标
hala_backtest_metrics_t metrics;
hala_fin_backtest_metrics(portfolio, 0.02, &metrics);

// 清理
hala_fin_portfolio_free(portfolio);
```

## 参数说明

### 通用参数
- `S` - 标的资产价格
- `K` - 行权价
- `T` - 到期时间（年）
- `r` - 无风险利率
- `sigma` - 波动率
- `q` - 股息率
- `is_call` - 1=看涨期权, 0=看跌期权

### 时间序列参数
- `p` - AR阶数
- `d` - 差分阶数
- `q` - MA阶数
- `n` - 数据点数

### 优化参数
- `tol` - 收敛容差（通常1e-6）
- `max_iter` - 最大迭代次数（通常100-1000）

## 返回值

- 价格/价值: 以货币单位返回
- 希腊字母: 标准化单位
- 收益率: 小数形式（0.05 = 5%）
- 比率: 无量纲数值

## 错误处理

函数返回特殊值表示错误：
- `0.0` - 计算失败或无效输入
- `-1` - 整数返回函数的错误码

使用前检查输入参数有效性。

## 性能提示

1. **期权定价**: Black-Scholes最快，有限差分最慢
2. **蒙特卡洛**: 路径数10K-100K平衡精度和速度
3. **二叉树**: 步数100-500通常足够
4. **有限差分**: 网格100x100适合大多数情况
5. **GARCH拟合**: 数据量建议>100个点

## 编译示例

```bash
# 单文件编译
gcc -c options_pricing.c -I../include -O3 -std=c11

# 链接
gcc -o myapp main.c finance/*.o -lm

# CMake
mkdir build && cd build
cmake .. -DBUILD_FINANCE_SEPARATE=ON
make
```

## 常见问题

**Q: 隐含波动率不收敛？**  
A: 检查市场价格是否在合理范围内，增加max_iter

**Q: GARCH参数不稳定？**  
A: 确保数据量足够(>100)，检查收益率是否去均值

**Q: 组合优化结果异常？**  
A: 检查协方差矩阵是否正定，期望收益是否合理

**Q: 回测性能差？**  
A: 减少记录频率，使用更大的max_trades参数

## 更多信息

详细文档请参考：
- `README.md` - 完整API文档
- `IMPLEMENTATION_SUMMARY.md` - 实现细节
- `../include/hala_finance.h` - 头文件声明
