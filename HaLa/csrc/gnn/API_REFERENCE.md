# HaLa GNN 模块 - API 快速参考

## 目录
- [基础GNN层](#基础gnn层)
- [高级GNN层](#高级gnn层)
- [图池化](#图池化)
- [图归一化](#图归一化)
- [时空图网络](#时空图网络)
- [图任务](#图任务)
- [社交网络分析](#社交网络分析)

---

## 基础GNN层

### GCNLayer - 图卷积网络
```cpp
GCNLayer(int in_features, int out_features, 
         Activation activation = Activation::RELU,
         bool use_bias = true, float dropout = 0.0f);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

### GATLayer - 图注意力网络
```cpp
GATLayer(int in_features, int out_features, int num_heads = 1,
         Activation activation = Activation::RELU, float dropout = 0.0f,
         float alpha = 0.2f, bool concat = true);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

### GraphSAGELayer - GraphSAGE
```cpp
enum class Aggregator { MEAN, MAX, LSTM, POOL };

GraphSAGELayer(int in_features, int out_features, 
               Aggregator aggregator = Aggregator::MEAN,
               Activation activation = Activation::RELU, 
               bool normalize = true);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

### GINLayer - 图同构网络
```cpp
GINLayer(int in_features, int out_features, float epsilon = 0.0f,
         Activation activation = Activation::RELU, 
         bool train_epsilon = false);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

### ChebNetLayer - 切比雪夫网络
```cpp
ChebNetLayer(int in_features, int out_features, int K = 3,
             Activation activation = Activation::RELU, 
             bool use_bias = true);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

---

## 高级GNN层

### GatedGCNLayer - 门控图卷积
```cpp
GatedGCNLayer(int in_features, int out_features,
              Activation activation = Activation::RELU,
              bool use_residual = true, float dropout = 0.0f);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

### PNALayer - 主成分聚合
```cpp
enum class Aggregator { MEAN, MAX, MIN, STD, SUM };
enum class Scaler { IDENTITY, AMPLIFICATION, ATTENUATION, LINEAR };

PNALayer(int in_features, int out_features,
         const std::vector<Aggregator>& aggregators,
         const std::vector<Scaler>& scalers,
         float avg_degree = 1.0f,
         Activation activation = Activation::RELU);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

### GraphTransformerLayer - 图Transformer
```cpp
GraphTransformerLayer(int d_model, int num_heads, int d_ff,
                     float dropout = 0.1f, 
                     Activation activation = Activation::RELU);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

---

## 图池化

### GlobalPooling - 全局池化
```cpp
enum class PoolType { MEAN, MAX, SUM, ATTENTION };

static Eigen::VectorXf pool(const Graph& graph, 
                            const Eigen::MatrixXf& features, 
                            PoolType type);
```

### DiffPool - 可微分池化
```cpp
DiffPool(int input_dim, int num_clusters);

std::pair<Eigen::MatrixXf, Graph> forward(const Graph& graph, 
                                          const Eigen::MatrixXf& features);
```

### TopKPooling - TopK池化
```cpp
TopKPooling(int input_dim, float ratio = 0.5f);

std::pair<Eigen::MatrixXf, std::vector<int>> forward(
    const Graph& graph, const Eigen::MatrixXf& features);
```

### SAGPooling - 自注意力图池化
```cpp
SAGPooling(int input_dim, float ratio = 0.5f);

std::pair<Eigen::MatrixXf, Graph> forward(const Graph& graph, 
                                          const Eigen::MatrixXf& features);
```

---

## 图归一化

### GraphNorm - 图归一化
```cpp
enum class NormType { BATCH_NORM, LAYER_NORM, INSTANCE_NORM, GRAPH_NORM };

GraphNorm(int num_features, NormType type = NormType::BATCH_NORM,
          float eps = 1e-5f, float momentum = 0.1f);

Eigen::MatrixXf forward(const Eigen::MatrixXf& features, bool training = true);
Eigen::MatrixXf forward_graph(const Graph& graph, 
                              const Eigen::MatrixXf& features,
                              bool training = true);
```

### GraphSizeNorm - 图大小归一化
```cpp
enum class NormMode { NODE_COUNT, EDGE_COUNT, SQRT_NODE_COUNT };

GraphSizeNorm(NormMode mode = NormMode::SQRT_NODE_COUNT);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
```

---

## 时空图网络

### STGCN - 时空图卷积网络
```cpp
STGCN(int num_nodes, int num_features, 
      int num_timesteps_input, int num_timesteps_output);

Eigen::MatrixXf predict(const Graph& graph,
                       const std::vector<Eigen::MatrixXf>& history);
```

### DCRNN - 扩散卷积RNN
```cpp
DCRNN(int num_nodes, int input_dim, int hidden_dim,
      int num_layers, int horizon);

Eigen::MatrixXf forward(const Graph& graph,
                       const std::vector<Eigen::MatrixXf>& inputs);
```

### GraphWaveNet - Graph WaveNet
```cpp
GraphWaveNet(int num_nodes, int in_dim, int residual_channels,
             int dilation_channels, int skip_channels, int end_channels,
             int num_layers, int kernel_size = 2);

Eigen::MatrixXf forward(const Graph& graph,
                       const std::vector<Eigen::MatrixXf>& inputs);
```

---

## 图任务

### NodeClassification - 节点分类
```cpp
NodeClassification(int input_dim, int hidden_dim, int num_classes, 
                   int num_layers = 2);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
float compute_loss(const Eigen::MatrixXf& predictions, 
                  const std::vector<int>& labels,
                  const std::vector<int>& mask);
std::vector<int> predict(const Eigen::MatrixXf& logits);
```

### GraphClassification - 图分类
```cpp
GraphClassification(int input_dim, int hidden_dim, int num_classes,
                   GlobalPooling::PoolType pool_type = PoolType::MEAN);

Eigen::VectorXf get_logits(const Graph& graph, 
                           const Eigen::MatrixXf& features);
int predict(const Graph& graph, const Eigen::MatrixXf& features);
```

### LinkPrediction - 链接预测
```cpp
LinkPrediction(int input_dim, int hidden_dim, int embedding_dim);

Eigen::MatrixXf forward(const Graph& graph, const Eigen::MatrixXf& features);
float predict_edge(const Eigen::VectorXf& src_embedding, 
                  const Eigen::VectorXf& dst_embedding);
```

### GraphGeneration - 图生成
```cpp
GraphGeneration(int latent_dim, int max_nodes, int node_features);

Graph generate_graph(const Eigen::VectorXf& latent_vector);
Eigen::VectorXf encode_graph(const Graph& graph);
```

---

## 社交网络分析

### InfluencePropagation - 影响力传播
```cpp
enum class Model { INDEPENDENT_CASCADE, LINEAR_THRESHOLD, WEIGHTED_CASCADE };

InfluencePropagation(Model model = Model::INDEPENDENT_CASCADE);

std::vector<int> simulate(const Graph& graph,
                         const std::vector<int>& seed_nodes,
                         int num_iterations = 100);

float compute_influence_spread(const Graph& graph,
                              const std::vector<int>& seed_nodes,
                              int num_simulations = 1000);
```

### CommunityDetection - 社区检测
```cpp
std::vector<int> louvain(const Graph& graph);
std::vector<int> label_propagation(const Graph& graph, int max_iterations = 100);
float compute_modularity(const Graph& graph, const std::vector<int>& communities);
```

### NodeImportance - 节点重要性
```cpp
Eigen::VectorXf pagerank(const Graph& graph, float damping = 0.85f,
                        int max_iterations = 100, float tolerance = 1e-6f);

Eigen::VectorXf degree_centrality(const Graph& graph);
Eigen::VectorXf betweenness_centrality(const Graph& graph);
Eigen::VectorXf closeness_centrality(const Graph& graph);
Eigen::VectorXf eigenvector_centrality(const Graph& graph);
```

### LinkPrediction (社交) - 链接预测
```cpp
LinkPrediction(int embedding_dim = 128);

void train(const Graph& graph, const Eigen::MatrixXf& features,
          const std::vector<Edge>& positive_edges,
          const std::vector<Edge>& negative_edges,
          int num_epochs = 100);

float predict_link(int src, int dst);
std::vector<std::pair<int, float>> recommend_friends(int user_id, int top_k = 10);
```

### InformationDiffusion - 信息扩散
```cpp
struct SIRResult {
    std::vector<std::vector<int>> susceptible;
    std::vector<std::vector<int>> infected;
    std::vector<std::vector<int>> recovered;
};

SIRResult simulate_sir(const Graph& graph,
                      const std::vector<int>& initial_infected,
                      float infection_rate = 0.3f,
                      float recovery_rate = 0.1f,
                      int max_steps = 100);
```

### UserBehaviorPrediction - 用户行为预测
```cpp
UserBehaviorPrediction(int feature_dim, int hidden_dim);

float predict_click(const Graph& graph,
                   const Eigen::MatrixXf& user_features,
                   int user_id, int item_id);

std::vector<float> predict_churn(const Graph& graph,
                                const Eigen::MatrixXf& user_features);

Eigen::VectorXf predict_interest(const Graph& graph,
                                const Eigen::MatrixXf& user_features,
                                int user_id);
```

### BotDetection - 机器人检测
```cpp
BotDetection(int feature_dim, int hidden_dim);

void train(const Graph& graph,
          const Eigen::MatrixXf& features,
          const std::vector<int>& labels);

std::vector<float> detect_bots(const Graph& graph,
                              const Eigen::MatrixXf& features);

Eigen::MatrixXf extract_bot_features(const Graph& graph,
                                    const Eigen::MatrixXf& raw_features);
```

### NetworkVisualization - 网络可视化
```cpp
Eigen::MatrixXf compute_layout(const Graph& graph, int dimensions = 2);
Eigen::MatrixXf reduce_dimensions(const Eigen::MatrixXf& embeddings,
                                 int target_dim = 2);
std::vector<int> compute_node_colors(const std::vector<int>& communities);
std::vector<float> compute_node_sizes(const Eigen::VectorXf& importance);
```

---

## 激活函数

```cpp
enum class Activation {
    RELU,
    SIGMOID,
    TANH,
    LEAKY_RELU,
    ELU,
    NONE
};

Eigen::MatrixXf apply_activation(const Eigen::MatrixXf& x, Activation act);
```

---

## 图数据结构

```cpp
struct Edge {
    int src;
    int dst;
    float weight;
};

struct Graph {
    int num_nodes;
    std::vector<Edge> edges;
    bool directed;
    
    void add_edge(int src, int dst, float weight = 1.0f);
    void remove_edge(int src, int dst);
    std::vector<int> get_neighbors(int node) const;
    int degree(int node) const;
};
```

---

## 常用模式

### 模式1: 构建简单GNN
```cpp
// 2层GCN
auto layer1 = std::make_shared<GCNLayer>(input_dim, hidden_dim);
auto layer2 = std::make_shared<GCNLayer>(hidden_dim, output_dim);

Eigen::MatrixXf h = layer1->forward(graph, features);
Eigen::MatrixXf output = layer2->forward(graph, h);
```

### 模式2: 多头注意力
```cpp
// 8头注意力
auto gat = std::make_shared<GATLayer>(input_dim, hidden_dim, 
                                      /*num_heads=*/8, 
                                      /*concat=*/true);
Eigen::MatrixXf output = gat->forward(graph, features);
```

### 模式3: 图分类流程
```cpp
// GNN编码 -> 池化 -> 分类
auto gcn1 = std::make_shared<GCNLayer>(input_dim, 64);
auto gcn2 = std::make_shared<GCNLayer>(64, 64);

Eigen::MatrixXf h1 = gcn1->forward(graph, features);
Eigen::MatrixXf h2 = gcn2->forward(graph, h1);

Eigen::VectorXf pooled = GlobalPooling::pool(graph, h2, PoolType::MEAN);

// 分类器
Eigen::VectorXf logits = pooled.transpose() * classifier_weight;
```

### 模式4: 时空预测
```cpp
// 历史数据 -> STGCN -> 未来预测
std::vector<Eigen::MatrixXf> history;
for (int t = 0; t < 12; ++t) {
    history.push_back(load_data(t));
}

auto stgcn = std::make_shared<STGCN>(num_nodes, num_features, 12, 3);
Eigen::MatrixXf prediction = stgcn->predict(graph, history);
```

### 模式5: 社交网络分析流程
```cpp
// 社区检测 -> 重要性分析 -> 可视化
CommunityDetection community;
auto communities = community.louvain(graph);

NodeImportance importance;
auto pagerank = importance.pagerank(graph);

NetworkVisualization viz;
auto layout = viz.compute_layout(graph, 2);
auto colors = viz.compute_node_colors(communities);
auto sizes = viz.compute_node_sizes(pagerank);
```

---

## 性能提示

1. **使用稀疏表示**: 对于大规模稀疏图，使用邻接列表而非邻接矩阵
2. **批处理**: 对多个小图进行批处理以提高吞吐量
3. **预计算**: 预计算归一化的邻接矩阵等常用矩阵
4. **并行化**: 使用OpenMP并行化节点级计算
5. **内存管理**: 重用中间结果矩阵以减少内存分配

---

## 错误处理

所有函数在遇到错误时会抛出异常：
- `std::invalid_argument`: 参数无效
- `std::runtime_error`: 运行时错误
- `std::out_of_range`: 索引越界

建议使用try-catch块处理异常：
```cpp
try {
    auto output = layer->forward(graph, features);
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
}
```

---

## 版本信息

- **版本**: 1.0.0
- **最后更新**: 2026-04-22
- **兼容性**: C++17及以上

---

## 更多资源

- [完整文档](README.md)
- [示例代码](examples/)
- [测试用例](tests/)
- [HaLa项目主页](../../README.md)
