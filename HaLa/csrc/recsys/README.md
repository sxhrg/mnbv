# HaLa Recommendation System (recsys)

完整的推荐系统模块，实现了从传统协同过滤到深度学习的各种推荐算法。

## 功能模块

### 1. 协同过滤 (Collaborative Filtering)

#### 基于用户的协同过滤 (User-based CF)
- 计算用户相似度（余弦、皮尔逊、Jaccard）
- K近邻推荐
- 适用于用户数量较少的场景

#### 基于物品的协同过滤 (Item-based CF)
- 计算物品相似度
- 更稳定，适合物品数量较少的场景
- 可预计算相似度矩阵

#### 矩阵分解 (Matrix Factorization)
- **SVD**: 奇异值分解，使用SGD训练
- **NMF**: 非负矩阵分解
- **ALS**: 交替最小二乘法，支持隐式反馈

### 2. 深度学习推荐 (Deep Learning)

#### Neural Collaborative Filtering (NCF)
- 用户和物品嵌入
- 多层感知机融合
- 端到端训练

#### Wide & Deep
- Wide部分：线性模型，记忆能力
- Deep部分：深度网络，泛化能力
- 联合训练

#### DeepFM
- FM层：二阶特征交互
- DNN层：高阶特征学习
- 共享嵌入层

#### Deep Interest Network (DIN)
- 注意力机制
- 用户历史行为建模
- 动态兴趣表示

#### Deep Interest Evolution Network (DIEN)
- GRU建模兴趣演化
- 注意力更新机制
- 捕获兴趣变化

### 3. 序列推荐 (Sequential Recommendation)

#### RNN Recommendation
- 基础循环神经网络
- 序列建模

#### GRU4Rec
- GRU单元
- 会话推荐
- 处理变长序列

#### SASRec
- 自注意力机制
- 位置编码
- 双向建模

#### BERT4Rec
- Transformer架构
- 掩码语言模型
- 预训练+微调

### 4. 图推荐 (Graph-based)

#### Graph Neural Network Recommendation
- 用户-物品二部图
- 消息传递
- 图卷积

#### Knowledge Graph Recommendation
- 实体和关系嵌入
- 知识图谱增强
- 路径推理

#### Social Network Recommendation
- 社交关系建模
- 社交影响力
- 信任传播

#### Heterogeneous Graph Recommendation
- 多类型节点和边
- 元路径
- 异构信息融合

### 5. 多任务学习 (Multi-task Learning)

#### Multi-Objective Optimization
- 多目标联合优化
- 任务权重平衡

#### MMoE (Multi-gate Mixture-of-Experts)
- 多个专家网络
- 门控机制
- 任务特定门控

#### PLE (Progressive Layered Extraction)
- 渐进式层次提取
- 共享和特定专家
- 减少负迁移

### 6. 评估与优化

#### 离线评估指标
- **RMSE**: 均方根误差
- **MAE**: 平均绝对误差
- **AUC**: ROC曲线下面积
- **NDCG@K**: 归一化折损累积增益
- **Precision@K**: 准确率
- **Recall@K**: 召回率
- **MAP**: 平均精度均值
- **MRR**: 平均倒数排名

#### A/B测试框架
- 在线实验
- 统计显著性检验
- 置信区间

#### 冷启动处理
- 新用户推荐
- 新物品推荐
- 内容特征
- 人口统计学特征

#### 多样性和新颖性
- 推荐多样性
- 新颖性评估
- 覆盖率
- 惊喜度

#### 实时推荐
- 用户状态缓存
- 快速检索
- 延迟预算控制

## 编译

```bash
cd csrc/recsys
mkdir build && cd build
cmake ..
make
```

### 编译选项

```bash
# 编译示例
cmake -DBUILD_RECSYS_EXAMPLES=ON ..

# 编译测试
cmake -DBUILD_RECSYS_TESTS=ON ..

# 全部编译
cmake -DBUILD_RECSYS_EXAMPLES=ON -DBUILD_RECSYS_TESTS=ON ..
```

## 使用示例

### 协同过滤

```c
#include "hala_recsys.h"

// 创建评分矩阵
int64_t shape[] = {n_users, n_items};
hala_array_t* ratings = hala_array_create(shape, 2, HALA_DTYPE_FLOAT64);

// 训练用户协同过滤模型
hala_user_cf_t* model = hala_user_cf_fit(ratings, 10, "cosine");

// 为用户推荐
hala_array_t* recs = hala_user_cf_predict(model, user_id, 10);

// 清理
hala_user_cf_destroy(model);
```

### 矩阵分解

```c
// 训练SVD模型
hala_svd_t* model = hala_svd_fit(
    ratings,      // 评分矩阵
    50,           // 隐因子数
    0.01,         // 学习率
    0.02,         // 正则化
    100           // 最大迭代次数
);

// 预测评分
double rating = hala_svd_predict_rating(model, user_id, item_id);

// 推荐
hala_array_t* recs = hala_svd_recommend(model, user_id, 10);
```

### ALS隐式反馈

```c
// 训练ALS模型（隐式反馈）
hala_als_t* model = hala_als_fit(
    interactions,  // 交互矩阵
    50,            // 隐因子数
    0.01,          // 正则化
    20,            // 迭代次数
    true           // 隐式反馈模式
);

// 推荐
hala_array_t* recs = hala_als_recommend(model, user_id, 10);
```

### 神经协同过滤

```c
// 创建NCF模型
int32_t mlp_layers[] = {64, 32, 16};
hala_ncf_t* model = hala_ncf_create(
    n_users,
    n_items,
    32,           // 嵌入维度
    mlp_layers,
    3             // MLP层数
);

// 训练
hala_ncf_train(model, train_data, 0.001, 50, 256);

// 预测
double score = hala_ncf_predict(model, user_id, item_id);
```

### GRU4Rec序列推荐

```c
// 创建GRU4Rec模型
hala_gru4rec_t* model = hala_gru4rec_create(
    n_items,
    64,    // 嵌入维度
    128    // 隐藏层维度
);

// 训练
hala_gru4rec_train(model, sessions, 0.001, 30, 128);

// 预测下一个物品
hala_array_t* next_items = hala_gru4rec_predict(model, session, 5);
```

### 评估

```c
// 计算RMSE
double rmse = hala_recsys_rmse(predictions, ground_truth);

// 计算NDCG@10
double ndcg = hala_recsys_ndcg_at_k(ranked_list, relevance, 10);

// 综合评估
hala_recsys_metrics_t metrics = hala_recsys_evaluate(
    predictions,
    ground_truth,
    10  // top-k
);

printf("RMSE: %.4f\n", metrics.rmse);
printf("Precision@10: %.4f\n", metrics.precision_at_k);
printf("Recall@10: %.4f\n", metrics.recall_at_k);
```

## 性能优化

### 大规模数据处理
- 稀疏矩阵存储
- 批量计算
- 并行化

### 实时推荐
- 模型缓存
- 增量更新
- 快速检索索引

### 内存优化
- 低精度计算
- 模型压缩
- 特征选择

## 算法选择指南

### 数据特点
- **显式反馈（评分）**: SVD, User/Item CF
- **隐式反馈（点击）**: ALS, NCF
- **序列数据**: GRU4Rec, SASRec, BERT4Rec
- **图结构**: GNN, Knowledge Graph
- **多任务**: MMoE, PLE

### 场景选择
- **冷启动严重**: 内容推荐, 混合推荐
- **实时性要求高**: Item CF, 预计算
- **准确性要求高**: 深度学习模型
- **可解释性要求**: CF, FM

### 数据规模
- **小规模**: User CF, SVD
- **中等规模**: Item CF, ALS
- **大规模**: 深度学习, 分布式ALS

## 依赖

- HaLa Core (hala_array, hala_ops)
- 标准C库 (math.h, stdlib.h, string.h)

## 参考文献

1. Koren et al. "Matrix Factorization Techniques for Recommender Systems" (2009)
2. He et al. "Neural Collaborative Filtering" (2017)
3. Hidasi et al. "Session-based Recommendations with Recurrent Neural Networks" (2016)
4. Zhou et al. "Deep Interest Network for Click-Through Rate Prediction" (2018)
5. Ma et al. "Modeling Task Relationships in Multi-task Learning with Multi-gate Mixture-of-Experts" (2018)

## 许可

与HaLa项目保持一致
