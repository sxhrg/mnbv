#pragma once

#include "graph_structure.hpp"
#include "gnn_layers.hpp"
#include "graph_tasks.hpp"
#include <vector>
#include <string>

namespace hala {
namespace gnn {
namespace applications {

// 社交网络分析
class SocialNetworkAnalysis {
public:
    SocialNetworkAnalysis(int num_users, int feature_dim);

    // 影响力预测
    std::vector<float> predict_influence(const Graph& social_graph,
                                         const Eigen::MatrixXf& user_features);

    // 好友推荐
    std::vector<std::pair<int, int>> recommend_friends(const Graph& social_graph,
                                                       const Eigen::MatrixXf& user_features,
                                                       int top_k = 10);

    // 社区发现
    std::vector<int> find_communities(const Graph& social_graph,
                                     const Eigen::MatrixXf& user_features);

    // 信息传播预测
    std::vector<float> predict_information_spread(const Graph& social_graph,
                                                  const std::vector<int>& seed_nodes,
                                                  int num_steps = 5);

    void initialize_weights();

private:
    int num_users_;
    int feature_dim_;

    std::shared_ptr<LinkPrediction> link_predictor_;
    std::shared_ptr<CommunityDetection> community_detector_;
    std::shared_ptr<NodeClassification> influence_predictor_;
};

// 分子性质预测
class MolecularPropertyPrediction {
public:
    struct Molecule {
        Graph structure;
        Eigen::MatrixXf atom_features;
        std::vector<std::string> atom_types;
        std::vector<int> bond_types;
    };

    MolecularPropertyPrediction(int atom_feature_dim, int hidden_dim);

    // 预测分子性质（如溶解度、毒性等）
    float predict_property(const Molecule& molecule);

    // 预测多个性质
    Eigen::VectorXf predict_multiple_properties(const Molecule& molecule, int num_properties);

    // 分子指纹生成
    Eigen::VectorXf generate_fingerprint(const Molecule& molecule);

    // 药物相似度计算
    float compute_similarity(const Molecule& mol1, const Molecule& mol2);

    void initialize_weights();

private:
    int atom_feature_dim_;
    int hidden_dim_;

    std::shared_ptr<GraphClassification> property_predictor_;
    std::vector<std::shared_ptr<GNNLayer>> fingerprint_layers_;
};

// 推荐系统
class RecommendationSystem {
public:
    RecommendationSystem(int num_users, int num_items, int feature_dim);

    // 构建用户-物品二部图
    Graph build_bipartite_graph(const std::vector<std::pair<int, int>>& interactions);

    // 推荐物品
    std::vector<std::pair<int, float>> recommend_items(int user_id,
                                                       const Graph& interaction_graph,
                                                       const Eigen::MatrixXf& user_features,
                                                       const Eigen::MatrixXf& item_features,
                                                       int top_k = 10);

    // 协同过滤
    Eigen::MatrixXf collaborative_filtering(const Graph& interaction_graph,
                                           const Eigen::MatrixXf& features);

    void initialize_weights();

private:
    int num_users_;
    int num_items_;
    int feature_dim_;

    std::vector<std::shared_ptr<GNNLayer>> user_encoder_;
    std::vector<std::shared_ptr<GNNLayer>> item_encoder_;
};

// 交通预测
class TrafficPrediction {
public:
    TrafficPrediction(int num_nodes, int feature_dim, int num_timesteps);

    // 预测未来交通流量
    Eigen::MatrixXf predict_traffic(const std::vector<Graph>& road_network_snapshots,
                                    const std::vector<Eigen::MatrixXf>& traffic_features,
                                    int prediction_horizon = 12);

    // 拥堵检测
    std::vector<int> detect_congestion(const Graph& road_network,
                                      const Eigen::MatrixXf& traffic_features,
                                      float threshold = 0.7f);

    // 路径推荐
    std::vector<int> recommend_route(const Graph& road_network,
                                    const Eigen::MatrixXf& traffic_features,
                                    int start_node, int end_node);

    void initialize_weights();

private:
    int num_nodes_;
    int feature_dim_;
    int num_timesteps_;

    std::shared_ptr<SpatioTemporalGNN> st_gnn_;
    Eigen::MatrixXf prediction_weight_;
    Eigen::VectorXf prediction_bias_;
};

// 知识图谱推理
class KnowledgeGraphReasoning {
public:
    struct Triple {
        int head;
        int relation;
        int tail;
    };

    KnowledgeGraphReasoning(int num_entities, int num_relations, int embedding_dim);

    // 实体嵌入学习
    Eigen::MatrixXf learn_entity_embeddings(const std::vector<Triple>& triples);

    // 关系预测
    int predict_relation(int head_entity, int tail_entity,
                        const Eigen::MatrixXf& entity_embeddings);

    // 实体预测（链接预测）
    std::vector<std::pair<int, float>> predict_tail_entity(int head_entity, int relation,
                                                           const Eigen::MatrixXf& entity_embeddings,
                                                           int top_k = 10);

    // 路径推理
    std::vector<std::vector<int>> find_reasoning_paths(int head_entity, int tail_entity,
                                                       const Graph& kg_graph,
                                                       int max_path_length = 3);

    void initialize_weights();

private:
    int num_entities_;
    int num_relations_;
    int embedding_dim_;

    Eigen::MatrixXf entity_embeddings_;
    Eigen::MatrixXf relation_embeddings_;
    std::vector<std::shared_ptr<GNNLayer>> reasoning_layers_;
};

} // namespace applications
} // namespace gnn
} // namespace hala
