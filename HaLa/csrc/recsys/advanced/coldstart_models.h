/**
 * coldstart_models.h - Cold Start Solutions for Recommendations
 *
 * Implements cold start handling techniques:
 * - Meta-Learning for Recommendations
 * - Transfer Learning
 * - Zero-Shot Recommendations
 */

#pragma once
#ifndef HALA_RECSYS_COLDSTART_MODELS_H
#define HALA_RECSYS_COLDSTART_MODELS_H

#include "../../include/hala_array.h"
#include <vector>
#include <memory>
#include <string>
#include <unordered_map>
#include <cstdint>

namespace hala {
namespace recsys {

// ============================================================================
// Meta-Learning for Recommendations (MAML-based)
// ============================================================================

class MetaLearningRec {
public:
    struct Config {
        int32_t input_dim;
        int32_t embed_dim;
        std::vector<int32_t> hidden_layers;
        double meta_lr;          // Meta learning rate
        double task_lr;          // Task-specific learning rate
        int32_t n_inner_steps;   // Number of gradient steps per task
        int32_t n_support;       // Support set size
        int32_t n_query;         // Query set size
    };

    explicit MetaLearningRec(const Config& config);
    ~MetaLearningRec();

    // Meta-training on multiple tasks
    void meta_train(const std::vector<hala_array_t*>& task_datasets,
                    int32_t n_episodes,
                    int32_t batch_size);

    // Fast adaptation to new user/item
    void adapt(const hala_array_t* support_set,
               const hala_array_t* support_labels,
               int32_t n_steps);

    // Predict after adaptation
    std::vector<double> predict(const hala_array_t* features) const;

    // Save/load meta-learned parameters
    void save_meta_model(const char* path) const;
    void load_meta_model(const char* path);

private:
    Config config_;

    // Meta-learned parameters
    std::vector<std::unique_ptr<hala_array_t>> meta_weights_;
    std::vector<std::unique_ptr<hala_array_t>> meta_bias_;

    // Task-specific adapted parameters
    std::vector<std::unique_ptr<hala_array_t>> adapted_weights_;
    std::vector<std::unique_ptr<hala_array_t>> adapted_bias_;

    void initialize_weights();
    double forward(const double* input,
                   const std::vector<std::unique_ptr<hala_array_t>>& weights,
                   const std::vector<std::unique_ptr<hala_array_t>>& bias) const;
    void inner_loop_update(const hala_array_t* support_set,
                          const hala_array_t* support_labels);
};

// ============================================================================
// Transfer Learning for Recommendations
// ============================================================================

class TransferLearningRec {
public:
    struct Config {
        int32_t source_n_users;
        int32_t source_n_items;
        int32_t target_n_users;
        int32_t target_n_items;
        int32_t embed_dim;
        std::vector<int32_t> shared_layers;
        std::vector<int32_t> target_layers;
        double learning_rate;
        double transfer_reg;  // Regularization to keep close to source
        std::string transfer_method;  // "fine_tune", "feature_extraction", "domain_adaptation"
    };

    explicit TransferLearningRec(const Config& config);
    ~TransferLearningRec();

    // Pre-train on source domain
    void pretrain_source(const hala_array_t* source_data,
                        const hala_array_t* source_labels,
                        int32_t epochs,
                        int32_t batch_size);

    // Transfer to target domain
    void transfer_to_target(const hala_array_t* target_data,
                           const hala_array_t* target_labels,
                           int32_t epochs,
                           int32_t batch_size,
                           bool freeze_shared_layers = false);

    // Predict in target domain
    double predict(int32_t user_id, int32_t item_id) const;

    std::vector<std::pair<int32_t, double>> recommend(
        int32_t user_id,
        int32_t top_k) const;

private:
    Config config_;

    // Source domain embeddings
    std::unique_ptr<hala_array_t> source_user_embeddings_;
    std::unique_ptr<hala_array_t> source_item_embeddings_;

    // Target domain embeddings
    std::unique_ptr<hala_array_t> target_user_embeddings_;
    std::unique_ptr<hala_array_t> target_item_embeddings_;

    // Shared layers
    std::vector<std::unique_ptr<hala_array_t>> shared_weights_;
    std::vector<std::unique_ptr<hala_array_t>> shared_bias_;

    // Target-specific layers
    std::vector<std::unique_ptr<hala_array_t>> target_weights_;
    std::vector<std::unique_ptr<hala_array_t>> target_bias_;

    // Domain adaptation layers
    std::unique_ptr<hala_array_t> domain_discriminator_weights_;
    std::unique_ptr<hala_array_t> domain_discriminator_bias_;

    void initialize_weights();
    std::vector<double> extract_features(const double* user_embed,
                                        const double* item_embed) const;
    double domain_adaptation_loss(const std::vector<double>& features,
                                  bool is_source) const;
};

// ============================================================================
// Zero-Shot Recommendations
// ============================================================================

class ZeroShotRec {
public:
    struct Config {
        int32_t n_items;
        int32_t content_dim;
        int32_t embed_dim;
        int32_t semantic_dim;
        std::vector<int32_t> projection_layers;
        double learning_rate;
        std::string similarity_metric;  // "cosine", "euclidean", "bilinear"
    };

    explicit ZeroShotRec(const Config& config);
    ~ZeroShotRec();

    // Train on seen items
    void train(const hala_array_t* user_item_interactions,
               const hala_array_t* item_content_features,
               const hala_array_t* item_semantic_features,
               int32_t epochs,
               int32_t batch_size);

    // Add new unseen items with their features
    void add_unseen_items(const hala_array_t* item_content_features,
                         const hala_array_t* item_semantic_features,
                         const std::vector<int32_t>& item_ids);

    // Recommend unseen items to users
    std::vector<std::pair<int32_t, double>> recommend_unseen(
        int32_t user_id,
        int32_t top_k) const;

    // Predict score for unseen item
    double predict_unseen(int32_t user_id, int32_t item_id) const;

private:
    Config config_;

    // User embeddings learned from interactions
    std::unique_ptr<hala_array_t> user_embeddings_;

    // Projection from content/semantic space to embedding space
    std::vector<std::unique_ptr<hala_array_t>> content_projection_weights_;
    std::vector<std::unique_ptr<hala_array_t>> content_projection_bias_;

    std::vector<std::unique_ptr<hala_array_t>> semantic_projection_weights_;
    std::vector<std::unique_ptr<hala_array_t>> semantic_projection_bias_;

    // Seen item embeddings
    std::unique_ptr<hala_array_t> seen_item_embeddings_;

    // Unseen item features and projected embeddings
    std::unordered_map<int32_t, std::vector<double>> unseen_item_content_;
    std::unordered_map<int32_t, std::vector<double>> unseen_item_semantic_;
    std::unordered_map<int32_t, std::vector<double>> unseen_item_embeddings_;

    void initialize_weights();
    std::vector<double> project_to_embedding_space(
        const double* content_features,
        const double* semantic_features) const;
    double compute_similarity(const std::vector<double>& user_embed,
                             const std::vector<double>& item_embed) const;
};

// ============================================================================
// Content-Based Cold Start
// ============================================================================

class ContentBasedColdStart {
public:
    struct Config {
        int32_t n_users;
        int32_t n_items;
        int32_t content_dim;
        int32_t embed_dim;
        std::vector<int32_t> mlp_layers;
        double learning_rate;
        double content_weight;  // Weight for content-based component
    };

    explicit ContentBasedColdStart(const Config& config);
    ~ContentBasedColdStart();

    void train(const hala_array_t* user_item_interactions,
               const hala_array_t* user_features,
               const hala_array_t* item_features,
               int32_t epochs,
               int32_t batch_size);

    // Recommend for new user with features
    std::vector<std::pair<int32_t, double>> recommend_new_user(
        const hala_array_t* user_features,
        int32_t top_k) const;

    // Recommend new item with features
    std::vector<std::pair<int32_t, double>> recommend_new_item(
        const hala_array_t* item_features,
        int32_t top_k) const;

    double predict(const hala_array_t* user_features,
                   const hala_array_t* item_features) const;

private:
    Config config_;

    // Collaborative filtering embeddings
    std::unique_ptr<hala_array_t> user_cf_embeddings_;
    std::unique_ptr<hala_array_t> item_cf_embeddings_;

    // Content-based projection layers
    std::vector<std::unique_ptr<hala_array_t>> user_content_weights_;
    std::vector<std::unique_ptr<hala_array_t>> user_content_bias_;

    std::vector<std::unique_ptr<hala_array_t>> item_content_weights_;
    std::vector<std::unique_ptr<hala_array_t>> item_content_bias_;

    // Hybrid combination layer
    std::unique_ptr<hala_array_t> hybrid_weights_;

    void initialize_weights();
    std::vector<double> user_content_projection(const double* features) const;
    std::vector<double> item_content_projection(const double* features) const;
};

// ============================================================================
// Hybrid Cold Start Strategy
// ============================================================================

class HybridColdStart {
public:
    struct Strategy {
        bool use_popularity;
        bool use_content;
        bool use_demographic;
        bool use_context;
        std::vector<double> strategy_weights;
    };

    HybridColdStart(int32_t n_users, int32_t n_items);
    ~HybridColdStart();

    void set_strategy(const Strategy& strategy);

    // Set popularity scores
    void set_popularity(const hala_array_t* item_popularity);

    // Set content features
    void set_content_features(const hala_array_t* user_features,
                             const hala_array_t* item_features);

    // Set demographic information
    void set_demographics(const hala_array_t* user_demographics);

    // Set contextual information
    void set_context(const hala_array_t* context_features);

    // Recommend for cold start user
    std::vector<std::pair<int32_t, double>> recommend_cold_user(
        int32_t user_id,
        const hala_array_t* user_info,
        int32_t top_k) const;

    // Recommend cold start item
    std::vector<std::pair<int32_t, double>> recommend_cold_item(
        int32_t item_id,
        const hala_array_t* item_info,
        int32_t top_k) const;

private:
    int32_t n_users_;
    int32_t n_items_;
    Strategy strategy_;

    std::unique_ptr<hala_array_t> item_popularity_;
    std::unique_ptr<hala_array_t> user_content_features_;
    std::unique_ptr<hala_array_t> item_content_features_;
    std::unique_ptr<hala_array_t> user_demographics_;
    std::unique_ptr<hala_array_t> context_features_;

    double compute_popularity_score(int32_t item_id) const;
    double compute_content_score(const double* user_feat,
                                 const double* item_feat) const;
    double compute_demographic_score(const double* user_demo,
                                     int32_t item_id) const;
};

// ============================================================================
// Active Learning for Cold Start
// ============================================================================

class ActiveLearningColdStart {
public:
    struct Config {
        int32_t n_items;
        int32_t embed_dim;
        int32_t n_initial_queries;
        std::string query_strategy;  // "uncertainty", "diversity", "hybrid"
        double exploration_weight;
    };

    explicit ActiveLearningColdStart(const Config& config);
    ~ActiveLearningColdStart();

    // Select items to query for new user
    std::vector<int32_t> select_items_to_query(
        int32_t user_id,
        const std::vector<int32_t>& candidate_items,
        int32_t n_queries) const;

    // Update model with user feedback
    void update_with_feedback(int32_t user_id,
                             const std::vector<int32_t>& queried_items,
                             const std::vector<double>& ratings);

    // Recommend after collecting feedback
    std::vector<std::pair<int32_t, double>> recommend(
        int32_t user_id,
        int32_t top_k) const;

private:
    Config config_;

    std::unique_ptr<hala_array_t> item_embeddings_;
    std::unordered_map<int32_t, std::unique_ptr<hala_array_t>> user_profiles_;

    void initialize_weights();
    double compute_uncertainty(int32_t user_id, int32_t item_id) const;
    double compute_diversity_score(const std::vector<int32_t>& selected,
                                   int32_t candidate) const;
};

// ============================================================================
// Utility Functions
// ============================================================================

// Compute item popularity from interaction data
std::unique_ptr<hala_array_t> compute_item_popularity(
    const hala_array_t* interactions,
    int32_t n_items);

// Extract content features using pre-trained models
std::unique_ptr<hala_array_t> extract_content_features(
    const std::vector<std::string>& item_descriptions,
    const char* model_path);

// Evaluate cold start performance
struct ColdStartMetrics {
    double cold_user_ndcg;
    double cold_item_ndcg;
    double cold_user_recall;
    double cold_item_recall;
    double coverage;
};

ColdStartMetrics evaluate_cold_start(
    const hala_array_t* predictions,
    const hala_array_t* ground_truth,
    int32_t k);

} // namespace recsys
} // namespace hala

#endif // HALA_RECSYS_COLDSTART_MODELS_H
