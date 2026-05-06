# HaLa 因果推断模块

完整的因果推断系统，支持因果发现、因果推断、因果效应估计和深度因果学习。

## 目录结构

```
causal/
├── causal_graph.hpp/cpp          # 因果图（DAG、PDAG、SCM）
├── causal_discovery.hpp/cpp      # 因果发现算法
├── causal_inference.hpp/cpp      # 因果推断方法
├── causal_effect.hpp/cpp         # 因果效应估计
├── deep_causal.hpp/cpp           # 深度因果学习
├── CMakeLists.txt                # 构建配置
└── README.md                     # 本文档
```

## 功能模块

### 1. 因果图 (causal_graph.hpp)

#### DAG (有向无环图)
- 基本操作：添加/删除边、检查环
- 节点关系：父节点、子节点、祖先、后代
- 拓扑排序
- d-分离检验
- 马尔可夫毯

#### PDAG (部分有向无环图)
- 有向边、无向边、双向边
- 转换为DAG
- 马尔可夫等价类

#### 结构因果模型 (SCM)
- 结构方程
- 观察数据生成
- do-干预
- 反事实推理

#### 图工具
- 后门准则
- 前门准则
- 工具变量识别
- V-结构检测

### 2. 因果发现 (causal_discovery.hpp)

#### 基于约束的方法
- **PC算法**: Peter-Clark算法，使用独立性测试
- **FCI算法**: 快速因果推断，处理潜在混杂
- 独立性测试：
  - Fisher Z测试（连续变量）
  - 卡方测试（离散变量）
  - 核独立性测试（HSIC）

#### 基于评分的方法
- **GES算法**: 贪心等价搜索
- **BIC评分**: 贝叶斯信息准则
- **BDeu评分**: 贝叶斯Dirichlet等价均匀

#### 函数因果模型
- **LiNGAM**: 线性非高斯无环模型
  - ICA-based LiNGAM
  - Direct LiNGAM
  - VAR-LiNGAM（时间序列）

#### 混合方法
- **MMHC**: Max-Min Hill Climbing

#### 工具函数
- 引导法评估稳定性
- 边置信度计算
- 共识图
- 交叉验证

### 3. 因果推断 (causal_inference.hpp)

#### Do-Calculus
- 三条规则（插入/删除观察、交换行动/观察、插入/删除行动）
- 可识别性检查
- 调整公式计算
- 因果效应表达式推导

#### 反事实推理
- 三步法：溯因-行动-预测
- 边界分析
- 点识别与部分识别

#### 中介分析
- 自然直接效应 (NDE)
- 自然间接效应 (NIE)
- 控制直接效应 (CDE)
- 中介比例
- 敏感性分析

#### 工具变量方法
- 两阶段最小二乘 (2SLS)
- 有限信息最大似然 (LIML)
- 广义矩估计 (GMM)
- 弱工具变量检验
- 过度识别检验

#### 倾向得分方法
- 倾向得分匹配
- 逆概率加权 (IPW)
- 分层
- 双重稳健估计
- 平衡性检验
- 共同支撑检验

#### 双重差分 (DID)
- 标准DID
- 带协变量的DID
- 平行趋势检验
- 事件研究设计
- 安慰剂检验

#### 回归不连续设计 (RDD)
- 尖锐RDD
- 模糊RDD
- 局部线性回归
- 最优带宽选择
- 连续性检验
- McCrary密度检验

#### 合成控制法
- 最优权重计算
- 安慰剂检验
- 时间安慰剂检验

### 4. 因果效应估计 (causal_effect.hpp)

#### 平均处理效应 (ATE)
- 简单差分
- 回归调整
- 逆概率加权 (IPW)
- 增广IPW (AIPW/双重稳健)
- 匹配估计
- 目标最大似然估计 (TMLE)

#### 条件平均处理效应 (CATE)
- S-Learner
- T-Learner
- X-Learner
- R-Learner
- 因果森林
- BART (贝叶斯加性回归树)
- 异质性评分
- 最佳策略学习

#### 个体处理效应 (ITE)
- 基于匹配的估计
- 基于模型的估计
- 边界估计

#### 敏感性分析
- Rosenbaum边界
- E-value
- Cornfield条件
- VanderWeele方法
- 部分R²敏感性
- 倾斜点分析

#### 边界分析
- Manski边界（无假设）
- 单调性假设
- 单调处理选择 (MTS)
- 单调处理响应 (MTR)
- 工具变量边界

#### 局部平均处理效应 (LATE)
- Wald估计量
- 顺从者比例估计
- 主层分析
- 单调性假设检验

#### 元分析
- 固定效应模型
- 随机效应模型
- 质量加权
- 异质性检验
- 发表偏倚检验
- 敏感性分析

### 5. 深度因果学习 (deep_causal.hpp)

#### 因果表示学习
- **Causal VAE**: 因果变分自编码器
  - β-VAE用于解耦
  - 因果正则化
  - 干预能力
- **Causal ICA**: 因果独立成分分析
  - FastICA算法
  - 因果顺序识别

#### 因果生成模型
- **Causal GAN**: 因果生成对抗网络
  - 因果一致性损失
  - 干预生成
  - 反事实生成
- **Causal Flow**: 因果流模型
  - 可逆变换
  - 精确似然
  - 因果掩码

#### 因果强化学习
- **Causal Q-Learning**: 因果Q学习
  - 因果Q值函数
  - 反事实推理
- **Causal Policy Gradient**: 因果策略梯度
  - 因果优势函数
  - 反事实策略评估

#### 反事实预测
- 多步反事实预测
- 不确定性量化
- 溯因-行动-预测框架

#### 因果迁移学习
- 不变预测
- 因果匹配
- 领域自适应
- 不变因果机制识别

#### 深度学习组件
- 因果注意力机制
- 因果卷积
- 因果Transformer
- 结构化因果嵌入

## 使用示例

### 示例1: 因果发现

```cpp
#include "causal_discovery.hpp"

using namespace hala::causal;

// 准备数据
Eigen::MatrixXd data = load_data();

// 使用PC算法
auto test = std::make_shared<FisherZTest>();
PCAlgorithm pc(test, 0.05);
PDAG result = pc.learn(data);

// 使用GES算法
auto score = std::make_shared<BICScore>();
GESAlgorithm ges(score);
DAG dag = ges.learn(data);

// 使用LiNGAM
LiNGAM lingam(LiNGAM::Method::DirectLiNGAM);
DAG causal_order = lingam.learn(data);
```

### 示例2: 因果推断

```cpp
#include "causal_inference.hpp"

// Do-Calculus
DoCalculus do_calc(dag);
auto formula = do_calc.compute_adjustment_formula(treatment, outcome);

// 倾向得分匹配
PropensityScore ps(treatment, outcome, covariates);
auto effect = ps.estimate_effect(data);

// 双重差分
DifferenceInDifferences did(treatment_group, time_period, outcome);
auto did_result = did.estimate(data);

// 工具变量
InstrumentalVariable iv({instrument}, treatment, outcome);
auto iv_result = iv.two_stage_least_squares(data);
```

### 示例3: 因果效应估计

```cpp
#include "causal_effect.hpp"

// ATE估计
ATEEstimator ate(treatment, outcome, covariates);
auto ate_result = ate.estimate(data, ATEEstimator::Method::AIPW);

// CATE估计
CATEEstimator cate(treatment, outcome, covariates);
auto cate_result = cate.estimate(data, CATEEstimator::Method::X_LEARNER);

// 敏感性分析
SensitivityAnalysis sensitivity(treatment, outcome);
auto sens_result = sensitivity.analyze(data, ate_result.ate);

// 边界分析
BoundsAnalysis bounds(treatment, outcome);
auto bounds_result = bounds.compute_bounds(data);
```

### 示例4: 深度因果学习

```cpp
#include "deep_causal.hpp"

// Causal VAE
CausalVAE vae(input_dim, hidden_dim, latent_dim, dag);
vae.train(data, epochs, learning_rate);
auto representation = vae.learn_representation(data);

// 反事实生成
std::unordered_map<int, double> interventions = {{0, 1.0}};
auto counterfactual = vae.intervene(data, interventions);

// Causal GAN
CausalGAN gan(noise_dim, output_dim, dag);
gan.train(data, epochs, lr_g, lr_d);
auto generated = gan.generate(n_samples);

// 因果强化学习
CausalQLearning::CausalMDP mdp;
mdp.state_causal_graph = dag;
CausalQLearning cql(state_dim, action_dim);
auto policy = cql.learn_policy(mdp, trajectories);
```

## 编译

```bash
mkdir build && cd build
cmake ..
make hala_causal
```

## 依赖

- C++17或更高版本
- Eigen3: 线性代数
- PyTorch C++ API (LibTorch): 深度学习
- CMake 3.18+

## 理论基础

### 因果推断框架

1. **Pearl因果层级**:
   - 关联层：P(Y|X)
   - 干预层：P(Y|do(X))
   - 反事实层：P(Y_x|X'=x', Y'=y')

2. **结构因果模型**:
   - 内生变量：V = {V₁, ..., Vₙ}
   - 外生变量：U = {U₁, ..., Uₙ}
   - 结构方程：Vᵢ = fᵢ(PAᵢ, Uᵢ)

3. **可识别性**:
   - 后门准则
   - 前门准则
   - do-calculus

### 因果发现原理

1. **约束方法**:
   - 条件独立性测试
   - 骨架学习
   - 边定向（v-结构、Meek规则）

2. **评分方法**:
   - 贝叶斯评分
   - 贪心搜索
   - 局部优化

3. **函数因果模型**:
   - 非高斯性
   - 非线性
   - 时间序列

### 因果效应估计

1. **无混杂假设**: (Y⁰, Y¹) ⊥ T | X

2. **正值假设**: 0 < P(T=1|X) < 1

3. **SUTVA**: 稳定单元处理值假设

4. **识别公式**:
   - ATE = E[Y¹ - Y⁰]
   - CATE = E[Y¹ - Y⁰ | X]
   - ITE = Y¹ᵢ - Y⁰ᵢ

## 参考文献

1. Pearl, J. (2009). Causality: Models, Reasoning and Inference.
2. Peters, J., Janzing, D., & Schölkopf, B. (2017). Elements of Causal Inference.
3. Imbens, G. W., & Rubin, D. B. (2015). Causal Inference for Statistics, Social, and Biomedical Sciences.
4. Hernán, M. A., & Robins, J. M. (2020). Causal Inference: What If.
5. Spirtes, P., Glymour, C., & Scheines, R. (2000). Causation, Prediction, and Search.

## 许可

本模块是HaLa项目的一部分。

## 贡献

欢迎贡献代码、报告问题或提出改进建议。

## 联系

如有问题，请联系HaLa开发团队。
