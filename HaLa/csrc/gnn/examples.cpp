#include "gnn_layers.hpp"
#include "advanced_layers.hpp"
#include "chebnet.hpp"
#include "graph_pooling.hpp"
#include "graph_tasks.hpp"
#include "spatiotemporal_gnn.hpp"
#include "social_network_analysis.hpp"
#include <iostream>
#include <vector>
#include <random>

using namespace hala::gnn;

// ============================================================================
// 示例1: 节点分类（Cora数据集）
// ============================================================================
void example_node_classification() {
    std::cout << "\n=== 示例1: 节点分类 ===\n";

    // 创建图（简化的Cora数据集）
    Graph graph;
    graph.num_nodes = 100;
    graph.directed = false;

    // 添加边
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 99);

    for (int i = 0; i < 200; ++i) {
        int src = dist(gen);
        int dst = dist(gen);
        if (src != dst) {
            graph.add_edge(src, dst, 1.0f);
        }
    }

    // 节点特征（100个节点，每个64维特征）
    Eigen::MatrixXf features = Eigen::MatrixXf::Random(100, 64);

    // 创建2层GCN模型
    GCNLayer gcn1(64, 32, Activation::RELU);
    GCNLayer gcn2(32, 7, Activation::NONE);  // 7个类别

    gcn1.initialize_weights();
    gcn2.initialize_weights();

    // 前向传播
    Eigen::MatrixXf h1 = gcn1.forward(graph, features);
    Eigen::MatrixXf logits = gcn2.forward(graph, h1);

    std::cout << "输入特征维度: " << features.rows() << "x" << features.cols() << "\n";
    std::cout << "隐藏层输出: " << h1.rows() << "x" << h1.cols() << "\n";
    std::cout << "最终输出: " << logits.rows() << "x" << logits.cols() << "\n";

    // 预测
    std::vector<int> predictions(logits.rows());
    for (int i = 0; i < logits.rows(); ++i) {
        Eigen::VectorXf::Index maxIndex;
        logits.row(i).maxCoeff(&maxIndex);
        predictions[i] = maxIndex;
    }

    std::cout << "前10个节点的预测类别: ";
    for (int i = 0; i < 10; ++i) {
        std::cout << predictions[i] << " ";
    }
    std::cout << "\n";
}

// ============================================================================
// 示例2: 图分类
// ============================================================================
void example_graph_classification() {
    std::cout << "\n=== 示例2: 图分类 ===\n";

    // 创建一个小图
    Graph graph;
    graph.num_nodes = 20;
    graph.directed = false;

    // 创建环状结构
    for (int i = 0; i < 20; ++i) {
        graph.add_edge(i, (i + 1) % 20, 1.0f);
    }

    // 节点特征
    Eigen::MatrixXf features = Eigen::MatrixXf::Random(20, 10);

    // 使用GraphSAGE + 全局池化
    GraphSAGELayer sage(10, 32, GraphSAGELayer::Aggregator::MEAN);
    sage.initialize_weights();

    Eigen::MatrixXf h = sage.forward(graph, features);

    // 全局平均池化
    Eigen::VectorXf graph_embedding = GlobalPooling::pool(
        graph, h, GlobalPooling::PoolType::MEAN);

    std::cout << "图嵌入维度: " << graph_embedding.size() << "\n";
    std::cout << "图嵌入前5个值: ";
    for (int i = 0; i < 5; ++i) {
        std::cout << graph_embedding(i) << " ";
    }
    std::cout << "\n";
}

// ============================================================================
// 示例3: 图注意力网络
// ============================================================================
void example_graph_attention() {
    std::cout << "\n=== 示例3: 图注意力网络 ===\n";

    Graph graph;
    graph.num_nodes = 50;
    graph.directed = false;

    // 创建随机图
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 49);

    for (int i = 0; i < 100; ++i) {
        int src = dist(gen);
        int dst = dist(gen);
        if (src != dst) {
            graph.add_edge(src, dst, 1.0f);
        }
    }

    Eigen::MatrixXf features = Eigen::MatrixXf::Random(50, 16);

    // 4头注意力
    GATLayer gat(16, 8, /*num_heads=*/4, Activation::RELU,
                 /*dropout=*/0.6f, /*alpha=*/0.2f, /*concat=*/true);
    gat.initialize_weights();

    Eigen::MatrixXf output = gat.forward(graph, features);

    std::cout << "输入维度: " << features.cols() << "\n";
    std::cout << "输出维度: " << output.cols() << " (8 * 4 heads)\n";
    std::cout << "注意力机制成功应用\n";
}

// ============================================================================
// 示例4: 切比雪夫网络
// ============================================================================
void example_chebnet() {
    std::cout << "\n=== 示例4: 切比雪夫网络 ===\n";

    Graph graph;
    graph.num_nodes = 30;
    graph.directed = false;

    // 创建网格图
    int grid_size = 6;  // 6x5 网格
    for (int i = 0; i < grid_size - 1; ++i) {
        for (int j = 0; j < 5; ++j) {
            int node = i * 5 + j;
            graph.add_edge(node, node + 5, 1.0f);  // 垂直连接
            if (j < 4) {
                graph.add_edge(node, node + 1, 1.0f);  // 水平连接
            }
        }
    }

    Eigen::MatrixXf features = Eigen::MatrixXf::Random(30, 8);

    // K=3阶切比雪夫多项式
    ChebNetLayer cheb(8, 16, /*K=*/3);
    cheb.initialize_weights();

    Eigen::MatrixXf output = cheb.forward(graph, features);

    std::cout << "使用3阶切比雪夫多项式\n";
    std::cout << "输出维度: " << output.rows() << "x" << output.cols() << "\n";
}

// ============================================================================
// 示例5: 图池化
// ============================================================================
void example_graph_pooling() {
    std::cout << "\n=== 示例5: 图池化 ===\n";

    Graph graph;
    graph.num_nodes = 40;
    graph.directed = false;

    // 创建随机图
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 39);

    for (int i = 0; i < 80; ++i) {
        int src = dist(gen);
        int dst = dist(gen);
        if (src != dst) {
            graph.add_edge(src, dst, 1.0f);
        }
    }

    Eigen::MatrixXf features = Eigen::MatrixXf::Random(40, 16);

    // TopK池化
    TopKPooling topk(16, /*ratio=*/0.5f);
    topk.initialize_weights();

    auto [pooled_features, selected_nodes] = topk.forward(graph, features);

    std::cout << "原始节点数: " << graph.num_nodes << "\n";
    std::cout << "池化后节点数: " << selected_nodes.size() << "\n";
    std::cout << "池化后特征维度: " << pooled_features.rows() << "x"
              << pooled_features.cols() << "\n";
}

// ============================================================================
// 示例6: 时空图网络（交通预测）
// ============================================================================
void example_spatiotemporal() {
    std::cout << "\n=== 示例6: 时空图网络 ===\n";

    // 创建道路网络图
    Graph road_network;
    road_network.num_nodes = 20;  // 20个传感器
    road_network.directed = true;

    // 创建道路连接
    for (int i = 0; i < 19; ++i) {
        road_network.add_edge(i, i + 1, 1.0f);
        road_network.add_edge(i + 1, i, 1.0f);
    }

    // 历史交通数据（12个时间步）
    std::vector<Eigen::MatrixXf> history;
    for (int t = 0; t < 12; ++t) {
        history.push_back(Eigen::MatrixXf::Random(20, 1));  // 每个节点1个特征（流量）
    }

    // 创建STGCN模型
    STGCN stgcn(20, 1, 12, 3);  // 预测未来3个时间步
    stgcn.initialize_weights();

    // 预测
    Eigen::MatrixXf prediction = stgcn.predict(road_network, history);

    std::cout << "输入: 12个历史时间步\n";
    std::cout << "输出: 预测未来3个时间步\n";
    std::cout << "预测结果维度: " << prediction.rows() << "x" << prediction.cols() << "\n";
}

// ============================================================================
// 示例7: 社区检测
// ============================================================================
void example_community_detection() {
    std::cout << "\n=== 示例7: 社区检测 ===\n";

    // 创建具有明显社区结构的图
    Graph graph;
    graph.num_nodes = 60;
    graph.directed = false;

    // 创建3个密集连接的社区
    for (int c = 0; c < 3; ++c) {
        int start = c * 20;
        int end = start + 20;

        // 社区内部密集连接
        for (int i = start; i < end; ++i) {
            for (int j = i + 1; j < end; ++j) {
                if (std::rand() % 100 < 70) {  // 70%连接概率
                    graph.add_edge(i, j, 1.0f);
                }
            }
        }
    }

    // 社区之间稀疏连接
    for (int i = 0; i < 60; ++i) {
        for (int j = i + 1; j < 60; ++j) {
            if (i / 20 != j / 20 && std::rand() % 100 < 5) {  // 5%连接概率
                graph.add_edge(i, j, 1.0f);
            }
        }
    }

    // Louvain社区检测
    SocialNetworkAnalysis::CommunityDetection community;
    std::vector<int> communities = community.louvain(graph);

    // 统计每个社区的节点数
    std::unordered_map<int, int> community_sizes;
    for (int comm : communities) {
        community_sizes[comm]++;
    }

    std::cout << "检测到 " << community_sizes.size() << " 个社区\n";
    for (const auto& [comm_id, size] : community_sizes) {
        std::cout << "社区 " << comm_id << ": " << size << " 个节点\n";
    }

    // 计算模块度
    float modularity = community.compute_modularity(graph, communities);
    std::cout << "模块度: " << modularity << "\n";
}

// ============================================================================
// 示例8: PageRank和节点重要性
// ============================================================================
void example_pagerank() {
    std::cout << "\n=== 示例8: PageRank和节点重要性 ===\n";

    // 创建有向图
    Graph graph;
    graph.num_nodes = 30;
    graph.directed = true;

    // 创建随机有向图
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 29);

    for (int i = 0; i < 60; ++i) {
        int src = dist(gen);
        int dst = dist(gen);
        if (src != dst) {
            graph.add_edge(src, dst, 1.0f);
        }
    }

    // 计算PageRank
    SocialNetworkAnalysis::NodeImportance importance;
    Eigen::VectorXf pr = importance.pagerank(graph);

    // 找出Top 5重要节点
    std::vector<std::pair<int, float>> ranked_nodes;
    for (int i = 0; i < pr.size(); ++i) {
        ranked_nodes.push_back({i, pr(i)});
    }
    std::sort(ranked_nodes.begin(), ranked_nodes.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    std::cout << "Top 5 重要节点 (PageRank):\n";
    for (int i = 0; i < 5; ++i) {
        std::cout << "  节点 " << ranked_nodes[i].first
                  << ": " << ranked_nodes[i].second << "\n";
    }

    // 度中心性
    Eigen::VectorXf degree = importance.degree_centrality(graph);
    std::cout << "平均度中心性: " << degree.mean() << "\n";
}

// ============================================================================
// 示例9: 影响力传播
// ============================================================================
void example_influence_propagation() {
    std::cout << "\n=== 示例9: 影响力传播 ===\n";

    // 创建社交网络
    Graph graph;
    graph.num_nodes = 50;
    graph.directed = true;

    // 创建随机社交网络
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 49);

    for (int i = 0; i < 100; ++i) {
        int src = dist(gen);
        int dst = dist(gen);
        if (src != dst) {
            float weight = static_cast<float>(std::rand()) / RAND_MAX * 0.5f;
            graph.add_edge(src, dst, weight);
        }
    }

    // 选择种子节点
    std::vector<int> seed_nodes = {0, 10, 20};

    // 独立级联模型
    SocialNetworkAnalysis::InfluencePropagation influence(
        SocialNetworkAnalysis::InfluencePropagation::Model::INDEPENDENT_CASCADE);

    // 模拟传播
    std::vector<int> activated = influence.simulate(graph, seed_nodes);

    std::cout << "种子节点数: " << seed_nodes.size() << "\n";
    std::cout << "最终激活节点数: " << activated.size() << "\n";

    // 计算平均影响力范围
    float avg_spread = influence.compute_influence_spread(graph, seed_nodes, 100);
    std::cout << "平均影响力范围: " << avg_spread << "\n";
}

// ============================================================================
// 示例10: 综合应用 - 社交推荐系统
// ============================================================================
void example_social_recommendation() {
    std::cout << "\n=== 示例10: 社交推荐系统 ===\n";

    // 创建用户社交网络
    Graph social_graph;
    social_graph.num_nodes = 100;  // 100个用户
    social_graph.directed = false;

    // 创建社交关系
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, 99);

    for (int i = 0; i < 200; ++i) {
        int src = dist(gen);
        int dst = dist(gen);
        if (src != dst) {
            social_graph.add_edge(src, dst, 1.0f);
        }
    }

    // 用户特征
    Eigen::MatrixXf user_features = Eigen::MatrixXf::Random(100, 32);

    // 使用GCN编码社交关系
    GCNLayer gcn1(32, 64, Activation::RELU);
    GCNLayer gcn2(64, 32, Activation::RELU);

    gcn1.initialize_weights();
    gcn2.initialize_weights();

    Eigen::MatrixXf h1 = gcn1.forward(social_graph, user_features);
    Eigen::MatrixXf user_embeddings = gcn2.forward(social_graph, h1);

    std::cout << "用户数: " << social_graph.num_nodes << "\n";
    std::cout << "用户嵌入维度: " << user_embeddings.cols() << "\n";

    // 为用户0推荐好友（基于嵌入相似度）
    int target_user = 0;
    Eigen::VectorXf target_embedding = user_embeddings.row(target_user);

    std::vector<std::pair<int, float>> similarities;
    for (int i = 1; i < social_graph.num_nodes; ++i) {
        float sim = target_embedding.dot(user_embeddings.row(i));
        similarities.push_back({i, sim});
    }

    std::sort(similarities.begin(), similarities.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    std::cout << "为用户 " << target_user << " 推荐的Top 5好友:\n";
    for (int i = 0; i < 5; ++i) {
        std::cout << "  用户 " << similarities[i].first
                  << " (相似度: " << similarities[i].second << ")\n";
    }
}

// ============================================================================
// 主函数
// ============================================================================
int main() {
    std::cout << "========================================\n";
    std::cout << "HaLa GNN 模块 - 综合示例\n";
    std::cout << "========================================\n";

    try {
        example_node_classification();
        example_graph_classification();
        example_graph_attention();
        example_chebnet();
        example_graph_pooling();
        example_spatiotemporal();
        example_community_detection();
        example_pagerank();
        example_influence_propagation();
        example_social_recommendation();

        std::cout << "\n========================================\n";
        std::cout << "所有示例运行成功！\n";
        std::cout << "========================================\n";

    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
