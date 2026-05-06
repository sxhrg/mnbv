/**
 * graph_models.h - Graph-based Recommendation Models
 *
 * Implements graph neural network recommendation algorithms:
 * - PinSage (Graph Convolutional Network for Pinterest)
 * - LightGCN (Simplified Graph Convolution)
 * - NGCF (Neural Graph Collaborative Filtering)
 * - KGAT (Knowledge Graph Attention Network)
 */

#pragma once
#ifndef HALA_RECSYS_GRAPH_MODELS_H
#define HALA_RECSYS_GRAPH_MODELS_H

#include "../../include/hala_array.h"
#include <vector>
#include <memory>
#include <unordered_map>
#include <cstdint>

namespace hala {
namespace recsys {

// ============================================================================
// Graph Structure
// ============================================================================

struct Edge {
    int32_t src;
    int32_t dst;
    double weight;
};

class Graph {
public:
    Graph(int32_t n_nodes);
    void add_edge(int32_t src, int32_t dst, double weight = 1.0);
    const std::vector<Edge>& get_neighbors(int32_t node) const;
    int32_t num_nodes() const { return n_nodes_; }
    int32_t num_edges() const { return edges_.size(); }

private:
    int32_t n_nodes_;
    std::vector<std::vector<Edge>> adjacency_list_;
    std::vector<Edge> edges_;
};

// ============================================================================
// PinSage - Graph Convolutional Network
// ============================================================================

class PinSage {
public:
    struct Config {
        int32_t n_items;
        int32_t embed_dim;
        int32_t n_layers;
        int32_t n_neighbors;  // Number of neighbors to sample
        double learning_rate;
        double dropout_rate;
        bool use_feature_projection;
    };

    explicit PinSage(const Config& config);
    ~PinSage();

    void build_graph(const hala_array_t* edges,
                     const hala_array_t* edge_weights = nullptr);

    void train(const hala_array_t* positive_pairs,
               const hala_array_t* negative_pairs,
               const hala_array_t* item_features,
               int32_t epochs,
               int32_t batch_size);

    std::vector<double> get_item_embedding(int32_t item_id) const;

    std::vector<std::pair<int32_t, double>> recommend_similar(
        int32_t item_id,
        int32_t top_k) const;

private:
    Config config_;
    std::unique_ptr<Graph> graph_;
    std::unique_ptr<hala_array_t> item_embeddings_;
    std::vector<std::unique_ptr<hala_array_t>> conv_weights_;
    std::vector<std::unique_ptr<hala_array_t>> conv_bias_;
    std::unique_ptr<hala_array_t> feature_projection_;

    void initialize_weights();
    std::vector<int32_t> sample_neighbors(int32_t node, int32_t k) const;
    std::vector<double> aggregate_neighbors(
        int32_t node,
        const std::vector<std::vector<double>>& neighbor_embeds) const;
    std::vector<double> graph_convolution(
        int32_t node,
        int32_t layer,
        const std::vector<std::vector<double>>& all_embeds) const;
};

// ============================================================================
// LightGCN - Simplified Graph Convolution
// ============================================================================

class LightGCN {
public:
    struct Config {
        int32_t n_users;
        int32_t n_items;
        int32_t embed_dim;
        int32_t n_layers;
        double learning_rate;
        double l2_reg;
        std::vector<double> layer_weights;  // Weights for each layer
    };

    explicit LightGCN(const Config& config);
    ~LightGCN();

    void build_graph(const hala_array_t* user_item_interactions);

    void train(const hala_array_t* train_edges,
               const hala_array_t* negative_samples,
               int32_t epochs,
               int32_t batch_size);

    std::vector<std::pair<int32_t, double>> recommend(
        int32_t user_id,
        int32_t top_k,
        const std::vector<int32_t>* exclude_items = nullptr) const;

    double predict_score(int32_t user_id, int32_t item_id) const;

private:
    Config config_;
    std::unique_ptr<Graph> graph_;
    std::unique_ptr<hala_array_t> user_embeddings_;
    std::unique_ptr<hala_array_t> item_embeddings_;
    std::unique_ptr<hala_array_t> final_user_embeddings_;
    std::unique_ptr<hala_array_t> final_item_embeddings_;

    void initialize_weights();
    void propagate();  // Light graph convolution
    std::vector<double> get_user_embedding(int32_t user_id) const;
    std::vector<double> get_item_embedding(int32_t item_id) const;
    double bpr_loss(int32_t user, int32_t pos_item, int32_t neg_item) const;
};

// ============================================================================
// NGCF - Neural Graph Collaborative Filtering
// ============================================================================

class NGCF {
public:
    struct Config {
        int32_t n_users;
        int32_t n_items;
        int32_t embed_dim;
        std::vector<int32_t> layer_sizes;
        double learning_rate;
        double l2_reg;
        double node_dropout;
        double message_dropout;
    };

    explicit NGCF(const Config& config);
    ~NGCF();

    void build_graph(const hala_array_t* user_item_interactions);

    void train(const hala_array_t* train_edges,
               const hala_array_t* negative_samples,
               int32_t epochs,
               int32_t batch_size);

    std::vector<std::pair<int32_t, double>> recommend(
        int32_t user_id,
        int32_t top_k) const;

    double predict_score(int32_t user_id, int32_t item_id) const;

private:
    Config config_;
    std::unique_ptr<Graph> graph_;
    std::unique_ptr<hala_array_t> user_embeddings_;
    std::unique_ptr<hala_array_t> item_embeddings_;

    // Layer-wise transformation matrices
    std::vector<std::unique_ptr<hala_array_t>> W1_;  // Self-connection
    std::vector<std::unique_ptr<hala_array_t>> W2_;  // Neighbor interaction
    std::vector<std::unique_ptr<hala_array_t>> bias_;

    void initialize_weights();
    std::vector<std::vector<double>> propagate_layer(
        const std::vector<std::vector<double>>& embeddings,
        int32_t layer) const;
    std::vector<double> aggregate_embeddings(
        const std::vector<std::vector<double>>& layer_embeddings) const;
};

// ============================================================================
// KGAT - Knowledge Graph Attention Network
// ============================================================================

class KGAT {
public:
    struct Config {
        int32_t n_users;
        int32_t n_entities;
        int32_t n_relations;
        int32_t embed_dim;
        int32_t n_layers;
        double learning_rate;
        double l2_reg;
        std::string aggregator_type;  // "gcn", "graphsage", "bi-interaction"
    };

    explicit KGAT(const Config& config);
    ~KGAT();

    void build_kg(const hala_array_t* kg_triples);  // [n_triples, 3] (head, relation, tail)
    void build_user_item_graph(const hala_array_t* interactions);

    void train(const hala_array_t* train_edges,
               const hala_array_t* negative_samples,
               int32_t epochs,
               int32_t batch_size);

    std::vector<std::pair<int32_t, double>> recommend(
        int32_t user_id,
        int32_t top_k) const;

    double predict_score(int32_t user_id, int32_t item_id) const;

private:
    Config config_;
    std::unique_ptr<Graph> ckg_;  // Collaborative Knowledge Graph
    std::unique_ptr<hala_array_t> entity_embeddings_;
    std::unique_ptr<hala_array_t> relation_embeddings_;

    // Attention weights for each layer
    std::vector<std::unique_ptr<hala_array_t>> attention_weights_;

    // Aggregation weights
    std::vector<std::unique_ptr<hala_array_t>> W_r_;  // Relation-specific weights

    void initialize_weights();
    double compute_attention(
        const std::vector<double>& entity_embed,
        const std::vector<double>& neighbor_embed,
        const std::vector<double>& relation_embed) const;
    std::vector<double> aggregate_neighbors_with_attention(
        int32_t entity,
        int32_t layer,
        const std::vector<std::vector<double>>& all_embeds) const;
};

// ============================================================================
// Heterogeneous Graph Models
// ============================================================================

class HeteroGraphRec {
public:
    struct Config {
        std::unordered_map<std::string, int32_t> node_type_sizes;
        std::vector<std::string> edge_types;
        int32_t embed_dim;
        int32_t n_layers;
        double learning_rate;
    };

    explicit HeteroGraphRec(const Config& config);
    ~HeteroGraphRec();

    void add_edges(const std::string& edge_type,
                   const hala_array_t* edges);

    void train(const hala_array_t* train_pairs,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const std::string& src_type, int32_t src_id,
                   const std::string& dst_type, int32_t dst_id) const;

private:
    Config config_;
    std::unordered_map<std::string, std::unique_ptr<hala_array_t>> node_embeddings_;
    std::unordered_map<std::string, std::unique_ptr<Graph>> edge_graphs_;
    std::vector<std::unique_ptr<hala_array_t>> layer_weights_;

    void initialize_weights();
    std::vector<double> heterogeneous_aggregation(
        const std::string& node_type,
        int32_t node_id,
        int32_t layer) const;
};

// ============================================================================
// Utility Functions
// ============================================================================

// Normalize adjacency matrix (D^{-1/2} A D^{-1/2})
std::unique_ptr<hala_array_t> normalize_adjacency(const Graph& graph);

// Sample negative items for training
std::vector<int32_t> sample_negative_items(
    int32_t n_items,
    int32_t n_samples,
    const std::vector<int32_t>& exclude);

// Compute cosine similarity
double cosine_similarity(const std::vector<double>& a,
                        const std::vector<double>& b);

// BPR (Bayesian Personalized Ranking) loss
double bpr_loss(double pos_score, double neg_score);

} // namespace recsys
} // namespace hala

#endif // HALA_RECSYS_GRAPH_MODELS_H
