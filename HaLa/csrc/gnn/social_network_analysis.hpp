#pragma once

#include "graph_structure.hpp"
#include "gnn_layers.hpp"
#include "advanced_layers.hpp"
#include "graph_pooling.hpp"
#include <Eigen/Dense>
#include <vector>
#include <unordered_map>
#include <memory>

namespace hala {
namespace gnn {

/**
 * @brief 社交网络分析工具集
 */
class SocialNetworkAnalysis {
public:
    /**
     * @brief 影响力传播模型
     */
    class InfluencePropagation {
    public:
        enum class Model {
            INDEPENDENT_CASCADE,  // 独立级联模型
            LINEAR_THRESHOLD,     // 线性阈值模型
            WEIGHTED_CASCADE      // 加权级联模型
        };

        InfluencePropagation(Model model = Model::INDEPENDENT_CASCADE);

        // 模拟影响力传播
        std::vector<int> simulate(const Graph& graph,
                                  const std::vector<int>& seed_nodes,
                                  int num_iterations = 100);

        // 计算影响力范围
        float compute_influence_spread(const Graph& graph,
                                      const std::vector<int>& seed_nodes,
                                      int num_simulations = 1000);

    private:
        Model model_;
    };

    /**
     * @brief 社区发现算法
     */
    class CommunityDetection {
    public:
        // Louvain算法
        std::vector<int> louvain(const Graph& graph);

        // 标签传播算法
        std::vector<int> label_propagation(const Graph& graph, int max_iterations = 100);

        // 基于GNN的社区检测
        std::vector<int> gnn_based_detection(const Graph& graph,
                                             const Eigen::MatrixXf& features,
                                             int num_communities);

        // 计算模块度
        float compute_modularity(const Graph& graph, const std::vector<int>& communities);

    private:
        float compute_modularity_gain(const Graph& graph,
                                     const std::vector<int>& communities,
                                     int node, int new_community);
    };

    /**
     * @brief 链接预测
     */
    class LinkPrediction {
    public:
        LinkPrediction(int embedding_dim = 128);

        // 训练链接预测模型
        void train(const Graph& graph, const Eigen::MatrixXf& features,
                  const std::vector<Edge>& positive_edges,
                  const std::vector<Edge>& negative_edges,
                  int num_epochs = 100);

        // 预测链接概率
        float predict_link(int src, int dst);

        // 推荐好友
        std::vector<std::pair<int, float>> recommend_friends(int user_id, int top_k = 10);

    private:
        int embedding_dim_;
        Eigen::MatrixXf node_embeddings_;
        std::vector<std::shared_ptr<GNNLayer>> encoder_;
    };

    /**
     * @brief 节点重要性分析
     */
    class NodeImportance {
    public:
        // PageRank算法
        Eigen::VectorXf pagerank(const Graph& graph, float damping = 0.85f,
                                int max_iterations = 100, float tolerance = 1e-6f);

        // 中心性度量
        Eigen::VectorXf degree_centrality(const Graph& graph);
        Eigen::VectorXf betweenness_centrality(const Graph& graph);
        Eigen::VectorXf closeness_centrality(const Graph& graph);
        Eigen::VectorXf eigenvector_centrality(const Graph& graph);

        // 基于GNN的节点重要性
        Eigen::VectorXf gnn_importance(const Graph& graph,
                                      const Eigen::MatrixXf& features);

    private:
        std::vector<float> compute_shortest_paths(const Graph& graph, int source);
    };

    /**
     * @brief 信息扩散分析
     */
    class InformationDiffusion {
    public:
        // SIR模型（易感-感染-恢复）
        struct SIRResult {
            std::vector<std::vector<int>> susceptible;  // 每个时间步的易感节点
            std::vector<std::vector<int>> infected;     // 每个时间步的感染节点
            std::vector<std::vector<int>> recovered;    // 每个时间步的恢复节点
        };

        SIRResult simulate_sir(const Graph& graph,
                              const std::vector<int>& initial_infected,
                              float infection_rate = 0.3f,
                              float recovery_rate = 0.1f,
                              int max_steps = 100);

        // 预测信息扩散路径
        std::vector<std::vector<int>> predict_diffusion_path(
            const Graph& graph,
            const Eigen::MatrixXf& features,
            int source_node,
            int time_steps);

    private:
        std::shared_ptr<GNNLayer> diffusion_model_;
    };

    /**
     * @brief 用户行为预测
     */
    class UserBehaviorPrediction {
    public:
        UserBehaviorPrediction(int feature_dim, int hidden_dim);

        // 预测用户点击
        float predict_click(const Graph& graph,
                           const Eigen::MatrixXf& user_features,
                           int user_id, int item_id);

        // 预测用户流失
        std::vector<float> predict_churn(const Graph& graph,
                                        const Eigen::MatrixXf& user_features);

        // 预测用户兴趣
        Eigen::VectorXf predict_interest(const Graph& graph,
                                        const Eigen::MatrixXf& user_features,
                                        int user_id);

        void initialize_weights();

    private:
        int feature_dim_;
        int hidden_dim_;
        std::vector<std::shared_ptr<GNNLayer>> gnn_layers_;
        Eigen::MatrixXf prediction_weight_;
    };

    /**
     * @brief 社交推荐系统
     */
    class SocialRecommendation {
    public:
        SocialRecommendation(int num_users, int num_items, int embedding_dim);

        // 基于社交网络的协同过滤
        std::vector<std::pair<int, float>> recommend_items(
            const Graph& social_graph,
            const Eigen::MatrixXf& user_features,
            const Eigen::MatrixXf& item_features,
            int user_id, int top_k = 10);

        // 考虑社交影响的推荐
        std::vector<std::pair<int, float>> social_influenced_recommendation(
            const Graph& social_graph,
            const std::unordered_map<int, std::vector<int>>& user_item_interactions,
            int user_id, int top_k = 10);

        void initialize_weights();

    private:
        int num_users_;
        int num_items_;
        int embedding_dim_;

        Eigen::MatrixXf user_embeddings_;
        Eigen::MatrixXf item_embeddings_;
        std::vector<std::shared_ptr<GNNLayer>> social_gnn_;
    };

    /**
     * @brief 网络演化分析
     */
    class NetworkEvolution {
    public:
        // 预测网络增长
        Graph predict_growth(const std::vector<Graph>& historical_graphs,
                           int future_steps);

        // 检测网络异常
        std::vector<int> detect_anomalies(const Graph& graph,
                                         const Eigen::MatrixXf& features);

        // 分析网络动态
        struct DynamicsMetrics {
            float growth_rate;
            float clustering_coefficient;
            float average_path_length;
            std::vector<float> degree_distribution;
        };

        DynamicsMetrics analyze_dynamics(const std::vector<Graph>& temporal_graphs);

    private:
        std::shared_ptr<GNNLayer> evolution_model_;
    };

    /**
     * @brief 社交机器人检测
     */
    class BotDetection {
    public:
        BotDetection(int feature_dim, int hidden_dim);

        // 训练检测模型
        void train(const Graph& graph,
                  const Eigen::MatrixXf& features,
                  const std::vector<int>& labels);

        // 检测机器人账号
        std::vector<float> detect_bots(const Graph& graph,
                                      const Eigen::MatrixXf& features);

        // 提取可疑行为特征
        Eigen::MatrixXf extract_bot_features(const Graph& graph,
                                            const Eigen::MatrixXf& raw_features);

        void initialize_weights();

    private:
        int feature_dim_;
        int hidden_dim_;
        std::vector<std::shared_ptr<GATLayer>> gat_layers_;
        Eigen::MatrixXf classifier_weight_;
    };

    /**
     * @brief 情感传播分析
     */
    class SentimentPropagation {
    public:
        // 模拟情感传播
        Eigen::MatrixXf simulate_sentiment_spread(
            const Graph& graph,
            const Eigen::VectorXf& initial_sentiments,
            int time_steps);

        // 预测情感极性
        Eigen::VectorXf predict_sentiment(const Graph& graph,
                                         const Eigen::MatrixXf& text_features);

        // 识别意见领袖
        std::vector<int> identify_opinion_leaders(const Graph& graph,
                                                  const Eigen::MatrixXf& features);

    private:
        std::shared_ptr<GNNLayer> sentiment_model_;
    };

    /**
     * @brief 网络可视化辅助
     */
    class NetworkVisualization {
    public:
        // 计算节点布局（力导向算法）
        Eigen::MatrixXf compute_layout(const Graph& graph, int dimensions = 2);

        // 降维到2D/3D用于可视化
        Eigen::MatrixXf reduce_dimensions(const Eigen::MatrixXf& embeddings,
                                         int target_dim = 2);

        // 计算节点颜色（基于社区）
        std::vector<int> compute_node_colors(const std::vector<int>& communities);

        // 计算节点大小（基于重要性）
        std::vector<float> compute_node_sizes(const Eigen::VectorXf& importance);
    };
};

} // namespace gnn
} // namespace hala
