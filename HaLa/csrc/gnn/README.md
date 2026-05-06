# HaLa 图神经网络（GNN）模块

## 概述

HaLa GNN模块提供了完整的图神经网络实现，包括基础GNN层、高级架构、时空图网络和社交网络分析工具。所有实现均使用C++编写，提供高性能的图学习能力。

## 目录结构

```
gnn/
├── graph_structure.hpp/cpp          # 图数据结构
├── gnn_layers.hpp/cpp               # 基础GNN层
├── advanced_gnn.hpp/cpp             # 高级GNN架构
├── advanced_layers.hpp/cpp          # 高级GNN层（GatedGCN, PNA）
├── chebnet.hpp/cpp                  # 切比雪夫图卷积网络
├── graph_pooling.hpp/cpp            # 图池化层
├── graph_tasks.hpp/cpp              # 图任务（分类、预测等）
├── spatiotemporal_gnn.hpp/cpp       # 时空图网络
├── social_network_analysis.hpp/cpp  # 社交网络分析
├── gnn_applications.hpp             # 应用接口
├── CMakeLists.txt                   # 构建配置
└── README.md                        # 本文档
```

## 功能特性

### 1. 基础GNN层

#### 1.1 图卷积网络（GCN）
```cpp
#include "gnn_layers.hpp"

// 创建GCN层
hala::gnn::GCNLayer gcn(input_dim, output_dim, 
                        hala::gnn::Activation::RELU);

// 前向传播
Eigen::MatrixXf output = gcn.forward(graph, features);
```

**特点：**
- 基于谱图理论的卷积操作
- 高效的邻域聚合
- 支持有向/无向图

#### 1.2 图注意力网络（GAT）
```cpp
// 多头注意力机制
hala::gnn::GATLayer gat(input_dim, output_dim, 
                        num_heads=8,
                        dropout=0.6f);

Eigen::MatrixXf output = gat.forward(graph, features);
```

**特点：**
- 自适应邻居权重
- 多头注意力机制
- LeakyReLU激活

#### 1.3 GraphSAGE
```cpp
// 采样聚合
hala::gnn::GraphSAGELayer sage(
    input_dim, output_dim,
    hala::gnn::GraphSAGELayer::Aggregator::MEAN);

Eigen::MatrixXf output = sage.forward(graph, features);
```

**聚合器类型：**
- MEAN: 平均聚合
- MAX: 最大值聚合
- LSTM: LSTM聚合
- POOL: 池化聚合

#### 1.4 图同构网络（GIN）
```cpp
// 强表达能力的GNN
hala::gnn::GINLayer gin(input_dim, output_dim, 
                        epsilon=0.0f);

Eigen::MatrixXf output = gin.forward(graph, features);
```

**特点：**
- 理论上最强的表达能力
- 可学习的epsilon参数
- 适合图分类任务

#### 1.5 切比雪夫网络（ChebNet）
```cpp
#include "chebnet.hpp"

// K阶切比雪夫多项式
hala::gnn::ChebNetLayer cheb(input_dim, output_dim, K=3);

Eigen::MatrixXf output = cheb.forward(graph, features);
```

**特点：**
- 避免特征分解
- 局部化卷积核
- 可控的感受野

### 2. 高级GNN层

#### 2.1 门控图卷积（GatedGCN）
```cpp
#include "advanced_layers.hpp"

hala::gnn::GatedGCNLayer gated_gcn(
    input_dim, output_dim,
    use_residual=true);

Eigen::MatrixXf output = gated_gcn.forward(graph, features);
```

**特点：**
- 边门控机制
- 残差连接
- 更好的梯度流

#### 2.2 主成分聚合（PNA）
```cpp
// 多种聚合器和缩放器组合
hala::gnn::PNALayer pna(
    input_dim, output_dim,
    {Aggregator::MEAN, Aggregator::MAX, Aggregator::STD},
    {Scaler::IDENTITY, Scaler::AMPLIFICATION},
    avg_degree=10.0f);

Eigen::MatrixXf output = pna.forward(graph, features);
```

**特点：**
- 多种聚合策略
- 度数感知缩放
- 强大的表达能力

#### 2.3 图Transformer
```cpp
#include "advanced_gnn.hpp"

hala::gnn::GraphTransformerLayer transformer(
    d_model=512, num_heads=8, d_ff=2048);

Eigen::MatrixXf output = transformer.forward(graph, features);
```

**特点：**
- 自注意力机制
- 位置编码
- 前馈网络

### 3. 图归一化层

#### 3.1 图归一化
```cpp
// 批归一化
hala::gnn::GraphNorm batch_norm(
    num_features,
    hala::gnn::GraphNorm::NormType::BATCH_NORM);

// 层归一化
hala::gnn::GraphNorm layer_norm(
    num_features,
    hala::gnn::GraphNorm::NormType::LAYER_NORM);

// 图归一化
hala::gnn::GraphNorm graph_norm(
    num_features,
    hala::gnn::GraphNorm::NormType::GRAPH_NORM);

Eigen::MatrixXf normalized = batch_norm.forward(features, training=true);
```

**归一化类型：**
- BATCH_NORM: 批归一化
- LAYER_NORM: 层归一化
- INSTANCE_NORM: 实例归一化
- GRAPH_NORM: 图归一化

#### 3.2 图大小归一化
```cpp
hala::gnn::GraphSizeNorm size_norm(
    hala::gnn::GraphSizeNorm::NormMode::SQRT_NODE_COUNT);

Eigen::MatrixXf normalized = size_norm.forward(graph, features);
```

### 4. 图池化层

#### 4.1 全局池化
```cpp
#include "graph_pooling.hpp"

// 平均池化
Eigen::VectorXf pooled = hala::gnn::GlobalPooling::pool(
    graph, features, 
    hala::gnn::GlobalPooling::PoolType::MEAN);

// 最大池化
Eigen::VectorXf pooled = hala::gnn::GlobalPooling::pool(
    graph, features,
    hala::gnn::GlobalPooling::PoolType::MAX);
```

#### 4.2 DiffPool（可微分池化）
```cpp
hala::gnn::DiffPool diffpool(input_dim, num_clusters=10);

auto [pooled_features, coarsened_graph] = 
    diffpool.forward(graph, features);
```

#### 4.3 TopK池化
```cpp
hala::gnn::TopKPooling topk(input_dim, ratio=0.5f);

auto [pooled_features, selected_nodes] = 
    topk.forward(graph, features);
```

#### 4.4 SAG池化
```cpp
hala::gnn::SAGPooling sag(input_dim, ratio=0.5f);

auto [pooled_features, pooled_graph] = 
    sag.forward(graph, features);
```

### 5. 时空图网络

#### 5.1 时空图卷积网络（STGCN）
```cpp
#include "spatiotemporal_gnn.hpp"

hala::gnn::STGCN stgcn(
    num_nodes=207,
    num_features=1,
    num_timesteps_input=12,
    num_timesteps_output=3);

// 预测未来时间步
Eigen::MatrixXf prediction = stgcn.predict(graph, history);
```

**应用场景：**
- 交通流量预测
- 传感器网络
- 时空数据建模

#### 5.2 扩散卷积RNN（DCRNN）
```cpp
hala::gnn::DCRNN dcrnn(
    num_nodes=207,
    input_dim=2,
    hidden_dim=64,
    num_layers=2,
    horizon=12);

Eigen::MatrixXf forecast = dcrnn.forward(graph, inputs);
```

**特点：**
- 扩散卷积
- GRU单元
- 编码器-解码器架构

#### 5.3 Graph WaveNet
```cpp
hala::gnn::GraphWaveNet wavenet(
    num_nodes=207,
    in_dim=2,
    residual_channels=32,
    dilation_channels=32,
    skip_channels=256,
    end_channels=512,
    num_layers=8);

Eigen::MatrixXf output = wavenet.forward(graph, inputs);
```

**特点：**
- 自适应图学习
- 扩张因果卷积
- WaveNet架构

### 6. 图任务

#### 6.1 节点分类
```cpp
#include "graph_tasks.hpp"

hala::gnn::NodeClassification node_clf(
    input_dim=128,
    hidden_dim=64,
    num_classes=7);

Eigen::MatrixXf logits = node_clf.forward(graph, features);
std::vector<int> predictions = node_clf.predict(logits);
```

#### 6.2 图分类
```cpp
hala::gnn::GraphClassification graph_clf(
    input_dim=128,
    hidden_dim=64,
    num_classes=2);

int prediction = graph_clf.predict(graph, features);
```

#### 6.3 链接预测
```cpp
hala::gnn::LinkPrediction link_pred(
    input_dim=128,
    hidden_dim=64,
    embedding_dim=32);

Eigen::MatrixXf embeddings = link_pred.forward(graph, features);
float score = link_pred.predict_edge(src_emb, dst_emb);
```

#### 6.4 图生成
```cpp
hala::gnn::GraphGeneration graph_gen(
    latent_dim=64,
    max_nodes=100,
    node_features=10);

// 生成新图
Eigen::VectorXf latent = Eigen::VectorXf::Random(64);
Graph generated = graph_gen.generate_graph(latent);
```

### 7. 社交网络分析

#### 7.1 影响力传播
```cpp
#include "social_network_analysis.hpp"

hala::gnn::SocialNetworkAnalysis::InfluencePropagation influence(
    Model::INDEPENDENT_CASCADE);

// 模拟传播
std::vector<int> seed_nodes = {0, 10, 20};
std::vector<int> activated = influence.simulate(graph, seed_nodes);

// 计算影响力范围
float spread = influence.compute_influence_spread(graph, seed_nodes);
```

#### 7.2 社区检测
```cpp
hala::gnn::SocialNetworkAnalysis::CommunityDetection community;

// Louvain算法
std::vector<int> communities = community.louvain(graph);

// 标签传播
std::vector<int> communities = community.label_propagation(graph);

// 计算模块度
float modularity = community.compute_modularity(graph, communities);
```

#### 7.3 节点重要性
```cpp
hala::gnn::SocialNetworkAnalysis::NodeImportance importance;

// PageRank
Eigen::VectorXf pr = importance.pagerank(graph);

// 中心性度量
Eigen::VectorXf degree = importance.degree_centrality(graph);
Eigen::VectorXf betweenness = importance.betweenness_centrality(graph);
Eigen::VectorXf closeness = importance.closeness_centrality(graph);
```

#### 7.4 链接预测
```cpp
hala::gnn::SocialNetworkAnalysis::LinkPrediction link_pred(128);

// 训练
link_pred.train(graph, features, positive_edges, negative_edges);

// 预测
float prob = link_pred.predict_link(src, dst);

// 好友推荐
auto recommendations = link_pred.recommend_friends(user_id, top_k=10);
```

#### 7.5 信息扩散
```cpp
hala::gnn::SocialNetworkAnalysis::InformationDiffusion diffusion;

// SIR模型
auto result = diffusion.simulate_sir(
    graph, initial_infected,
    infection_rate=0.3f,
    recovery_rate=0.1f);
```

#### 7.6 用户行为预测
```cpp
hala::gnn::SocialNetworkAnalysis::UserBehaviorPrediction behavior(
    feature_dim=128, hidden_dim=64);

// 预测点击
float click_prob = behavior.predict_click(graph, features, user_id, item_id);

// 预测流失
std::vector<float> churn_probs = behavior.predict_churn(graph, features);
```

#### 7.7 社交机器人检测
```cpp
hala::gnn::SocialNetworkAnalysis::BotDetection bot_detector(
    feature_dim=128, hidden_dim=64);

// 训练
bot_detector.train(graph, features, labels);

// 检测
std::vector<float> bot_scores = bot_detector.detect_bots(graph, features);
```

#### 7.8 网络可视化
```cpp
hala::gnn::SocialNetworkAnalysis::NetworkVisualization viz;

// 计算布局
Eigen::MatrixXf layout = viz.compute_layout(graph, dimensions=2);

// 降维
Eigen::MatrixXf reduced = viz.reduce_dimensions(embeddings, target_dim=2);
```

## 完整示例

### 示例1：节点分类
```cpp
#include "gnn_layers.hpp"
#include "graph_tasks.hpp"

// 创建图
hala::gnn::Graph graph;
graph.num_nodes = 2708;  // Cora数据集
graph.directed = false;

// 添加边
for (const auto& edge : edges) {
    graph.add_edge(edge.src, edge.dst, 1.0f);
}

// 节点特征
Eigen::MatrixXf features(2708, 1433);
// ... 加载特征 ...

// 创建模型
hala::gnn::NodeClassification model(1433, 64, 7);
model.initialize_weights();

// 训练
for (int epoch = 0; epoch < 200; ++epoch) {
    Eigen::MatrixXf logits = model.forward(graph, features);
    float loss = model.compute_loss(logits, labels, train_mask);
    // ... 反向传播和优化 ...
}

// 预测
Eigen::MatrixXf logits = model.forward(graph, features);
std::vector<int> predictions = model.predict(logits);
```

### 示例2：图分类
```cpp
#include "gnn_layers.hpp"
#include "graph_pooling.hpp"
#include "graph_tasks.hpp"

// 创建模型
hala::gnn::GraphClassification model(
    input_dim=7,
    hidden_dim=64,
    num_classes=2,
    pool_type=hala::gnn::GlobalPooling::PoolType::MEAN);

model.initialize_weights();

// 训练
for (const auto& [graph, label] : dataset) {
    Eigen::VectorXf logits = model.get_logits(graph, features);
    // ... 计算损失和优化 ...
}

// 预测
int prediction = model.predict(test_graph, test_features);
```

### 示例3：时空预测
```cpp
#include "spatiotemporal_gnn.hpp"

// 交通网络
hala::gnn::Graph road_network;
// ... 构建道路网络 ...

// 创建STGCN模型
hala::gnn::STGCN stgcn(
    num_nodes=207,
    num_features=1,
    num_timesteps_input=12,
    num_timesteps_output=3);

stgcn.initialize_weights();

// 历史数据（过去12个时间步）
std::vector<Eigen::MatrixXf> history;
for (int t = 0; t < 12; ++t) {
    history.push_back(traffic_data[t]);
}

// 预测未来3个时间步
Eigen::MatrixXf prediction = stgcn.predict(road_network, history);
```

### 示例4：社交网络分析
```cpp
#include "social_network_analysis.hpp"

// 社交网络图
hala::gnn::Graph social_graph;
// ... 构建社交网络 ...

// 社区检测
hala::gnn::SocialNetworkAnalysis::CommunityDetection community;
std::vector<int> communities = community.louvain(social_graph);

// 影响力分析
hala::gnn::SocialNetworkAnalysis::NodeImportance importance;
Eigen::VectorXf pagerank = importance.pagerank(social_graph);

// 找出最有影响力的用户
std::vector<std::pair<int, float>> influential_users;
for (int i = 0; i < pagerank.size(); ++i) {
    influential_users.push_back({i, pagerank(i)});
}
std::sort(influential_users.begin(), influential_users.end(),
          [](const auto& a, const auto& b) { return a.second > b.second; });

// 输出Top 10
for (int i = 0; i < 10; ++i) {
    std::cout << "User " << influential_users[i].first 
              << ": " << influential_users[i].second << std::endl;
}
```

## 性能优化

### 1. 稀疏矩阵操作
对于大规模稀疏图，使用稀疏矩阵表示可以显著提高性能：

```cpp
// 使用邻接列表而非邻接矩阵
std::vector<std::vector<int>> adj_list(num_nodes);
for (const auto& edge : graph.edges) {
    adj_list[edge.src].push_back(edge.dst);
}
```

### 2. 批处理
对多个图进行批处理可以提高吞吐量：

```cpp
// 批量处理图
std::vector<Eigen::MatrixXf> batch_outputs;
for (const auto& graph : batch_graphs) {
    batch_outputs.push_back(model.forward(graph, features));
}
```

### 3. 并行化
利用多线程加速计算：

```cpp
#pragma omp parallel for
for (int i = 0; i < num_nodes; ++i) {
    // 并行计算每个节点的聚合
    aggregated.row(i) = aggregate_neighbors(graph, features, i);
}
```

## 依赖项

- **Eigen3**: 线性代数库
- **C++17**: 标准库特性
- **HaLa Core**: 核心数据结构
- **HaLa LinAlg**: 线性代数模块

## 编译

```bash
mkdir build && cd build
cmake ..
make hala_gnn
```

## 测试

```bash
cd build
ctest -R gnn
```

## 参考文献

1. **GCN**: Kipf & Welling. "Semi-Supervised Classification with Graph Convolutional Networks" (ICLR 2017)
2. **GAT**: Veličković et al. "Graph Attention Networks" (ICLR 2018)
3. **GraphSAGE**: Hamilton et al. "Inductive Representation Learning on Large Graphs" (NeurIPS 2017)
4. **GIN**: Xu et al. "How Powerful are Graph Neural Networks?" (ICLR 2019)
5. **ChebNet**: Defferrard et al. "Convolutional Neural Networks on Graphs with Fast Localized Spectral Filtering" (NeurIPS 2016)
6. **PNA**: Corso et al. "Principal Neighbourhood Aggregation for Graph Nets" (NeurIPS 2020)
7. **STGCN**: Yu et al. "Spatio-Temporal Graph Convolutional Networks" (IJCAI 2018)
8. **DCRNN**: Li et al. "Diffusion Convolutional Recurrent Neural Network" (ICLR 2018)
9. **Graph WaveNet**: Wu et al. "Graph WaveNet for Deep Spatial-Temporal Graph Modeling" (IJCAI 2019)

## 许可证

本模块是HaLa项目的一部分，遵循项目许可证。

## 贡献

欢迎贡献代码、报告问题或提出改进建议。

## 联系方式

如有问题，请通过HaLa项目主页联系我们。
