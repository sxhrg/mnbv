# Bayesian Inference Module

完整的贝叶斯推断系统，包含贝叶斯网络、概率图模型、MCMC方法、变分推断、贝叶斯优化和应用。

## 模块结构

### 1. 贝叶斯网络 (bayesian_network.hpp/cpp)
- **条件概率表 (CPT)**
  - 离散变量的条件概率
  - 概率归一化
  
- **贝叶斯网络**
  - 网络构建（添加变量、边、CPT）
  - 拓扑排序和环检测
  - 马尔可夫毯计算
  
- **参数学习**
  - 最大似然估计 (MLE)
  - 最大后验估计 (MAP)
  - BIC评分
  
- **结构学习**
  - K2算法
  
- **精确推断**
  - 变量消除
  - 信念传播
  
- **采样方法**
  - 前向采样
  - 拒绝采样
  - Gibbs采样

### 2. 马尔可夫网络 (markov_network.hpp/cpp)
- **马尔可夫网络**
  - 无向图模型
  - 势函数
  - Loopy信念传播
  
- **条件随机场 (CRF)**
  - 特征函数
  - Viterbi解码
  - 前向-后向算法
  - 梯度训练
  
- **隐马尔可夫模型 (HMM)**
  - Viterbi算法
  - 前向-后向算法
  - Baum-Welch学习
  
- **动态贝叶斯网络 (DBN)**
  - 时间片内/间的边
  - 前向滤波
  - 前向-后向平滑

### 3. MCMC方法 (mcmc.hpp/cpp)
- **Metropolis-Hastings**
  - 自定义提议分布
  - 接受率统计
  
- **Gibbs采样**
  - 条件采样器
  - 多变量采样
  
- **Hamiltonian Monte Carlo (HMC)**
  - Leapfrog积分
  - 哈密顿量计算
  
- **NUTS (No-U-Turn Sampler)**
  - 自适应步长
  - 树构建算法
  
- **并行回火**
  - 多温度链
  - 链交换
  
- **自适应MCMC**
  - 步长自适应
  - 协方差自适应
  
- **MCMC诊断**
  - Gelman-Rubin统计量
  - 有效样本量
  - 自相关函数
  - 收敛诊断

### 4. 变分推断 (variational_inference.hpp/cpp)
- **平均场变分推断**
  - 独立因子假设
  - ELBO优化
  
- **全协方差变分推断**
  - Cholesky分解
  - 完整协方差矩阵
  
- **黑盒变分推断 (BBVI)**
  - 蒙特卡洛梯度估计
  - 重参数化技巧
  
- **自动微分变分推断 (ADVI)**
  - 无约束空间变换
  - 自动梯度计算
  
- **归一化流**
  - 平面流
  - 径向流
  - 流变分推断
  
- **结构化变分推断**
  - 分组协方差
  - 结构化近似

### 5. 贝叶斯优化 (bayesian_optimization.hpp/cpp)
- **高斯过程**
  - RBF核
  - Matern核
  - 超参数优化
  - 预测不确定性
  
- **采集函数**
  - 期望改进 (EI)
  - 置信上界 (UCB)
  - 改进概率 (PI)
  
- **贝叶斯优化器**
  - 序贯优化
  - 采集函数优化
  
- **多目标优化**
  - Pareto前沿
  - 支配关系
  
- **约束优化**
  - 约束高斯过程
  - 可行性建模
  
- **批量优化**
  - 批量采样
  - 多样性选择

### 6. 应用 (bayesian_applications.hpp/cpp)
- **贝叶斯回归**
  - 线性回归
  - 逻辑回归
  - 预测不确定性
  
- **贝叶斯神经网络**
  - 贝叶斯层
  - 权重不确定性
  - ELBO训练
  
- **主题模型**
  - 潜在狄利克雷分配 (LDA)
  - Gibbs采样
  - 困惑度计算
  
- **异常检测**
  - 马氏距离
  - 贝叶斯异常评分
  
- **变点检测**
  - 贝叶斯在线变点检测
  - Student-t似然
  
- **时间序列**
  - 贝叶斯自回归模型
  - 预测区间
  
- **非参数模型**
  - Dirichlet过程混合模型
  - 自动聚类数确定

## 特性

### 高效实现
- 使用Eigen进行矩阵运算
- 优化的采样算法
- 稀疏矩阵支持

### 完整功能
- 精确推断和近似推断
- 参数学习和结构学习
- 多种MCMC采样器
- 现代变分推断方法

### 实用工具
- MCMC收敛诊断
- 模型评估指标
- 可视化支持接口

## 使用示例

### 贝叶斯网络推断
```cpp
BayesianNetwork bn;
bn.addVariable("Rain", 2);
bn.addVariable("Sprinkler", 2);
bn.addVariable("GrassWet", 2);

bn.addEdge("Rain", "Sprinkler");
bn.addEdge("Rain", "GrassWet");
bn.addEdge("Sprinkler", "GrassWet");

// 设置CPT并进行推断
auto result = bn.variableElimination("Rain", {{"GrassWet", 1}});
```

### MCMC采样
```cpp
HamiltonianMonteCarlo hmc(dim, 0.1, 10);
hmc.setLogProbability(log_prob);
hmc.setGradient(gradient);

auto samples = hmc.sample(1000, 500, 1);
```

### 变分推断
```cpp
MeanFieldVI vi(dim);
vi.setLogJoint(log_joint);
vi.setLogJointGradient(gradient);
vi.fit(1000, 1e-6);

auto mean = vi.getMean();
auto cov = vi.getCovariance();
```

### 贝叶斯优化
```cpp
auto kernel = std::make_shared<RBFKernel>(1.0, 1.0);
auto acquisition = std::make_shared<ExpectedImprovement>(0.01);

BayesianOptimizer optimizer(dim, kernel, acquisition);
optimizer.setBounds(lower, upper);
optimizer.setObjective(objective);

auto best_point = optimizer.optimize(50, 10);
```

### 贝叶斯神经网络
```cpp
BayesianNeuralNetwork bnn;
bnn.addLayer(input_dim, hidden_dim, 1.0);
bnn.addLayer(hidden_dim, output_dim, 1.0);

bnn.train(X_train, y_train, 100, 10, 0.01);

auto [mean, variance] = bnn.predictWithUncertainty(x_test, 100);
```

## 依赖
- Eigen3: 线性代数运算
- C++17标准库

## 集成
与HaLa的其他模块集成：
- ML模块：贝叶斯机器学习
- 优化模块：贝叶斯优化
- 统计模块：概率分布
- 自动微分：梯度计算

## 参考文献
- Koller & Friedman: Probabilistic Graphical Models
- Bishop: Pattern Recognition and Machine Learning
- Murphy: Machine Learning: A Probabilistic Perspective
- Hoffman et al.: The No-U-Turn Sampler (NUTS)
- Kingma & Welling: Auto-Encoding Variational Bayes
