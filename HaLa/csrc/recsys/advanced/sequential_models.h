/**
 * sequential_models.h - Sequential Recommendation Models
 *
 * Implements advanced sequential recommendation algorithms:
 * - GRU4Rec (Session-based Recommendations with RNNs)
 * - Caser (Convolutional Sequence Embedding)
 * - SASRec (Self-Attentive Sequential Recommendation)
 * - BERT4Rec (Bidirectional Encoder Representations from Transformers)
 * - BST (Behavior Sequence Transformer)
 */

#pragma once
#ifndef HALA_RECSYS_SEQUENTIAL_MODELS_H
#define HALA_RECSYS_SEQUENTIAL_MODELS_H

#include "../../include/hala_array.h"
#include <vector>
#include <memory>
#include <cstdint>

namespace hala {
namespace recsys {

// ============================================================================
// GRU4Rec - Session-based Recommendations with GRU
// ============================================================================

class GRU4Rec {
public:
    struct Config {
        int32_t n_items;
        int32_t embed_dim;
        int32_t hidden_dim;
        int32_t n_layers;
        double learning_rate;
        double dropout_rate;
        std::string loss_type;  // "cross_entropy", "bpr", "top1"
    };

    explicit GRU4Rec(const Config& config);
    ~GRU4Rec();

    void train(const hala_array_t* sessions,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    std::vector<std::pair<int32_t, double>> predict_next(
        const std::vector<int32_t>& session,
        int32_t top_k) const;

    void save_model(const char* path) const;
    void load_model(const char* path);

private:
    Config config_;
    std::unique_ptr<hala_array_t> item_embedding_;
    std::vector<std::unique_ptr<hala_array_t>> gru_weights_z_;  // Update gate
    std::vector<std::unique_ptr<hala_array_t>> gru_weights_r_;  // Reset gate
    std::vector<std::unique_ptr<hala_array_t>> gru_weights_h_;  // Hidden
    std::unique_ptr<hala_array_t> output_weights_;
    std::unique_ptr<hala_array_t> output_bias_;

    void initialize_weights();
    std::vector<double> gru_forward(const std::vector<int32_t>& sequence) const;
    double compute_loss(const std::vector<double>& logits,
                       int32_t target, const std::string& loss_type) const;
};

// ============================================================================
// Caser - Convolutional Sequence Embedding Recommendation
// ============================================================================

class Caser {
public:
    struct Config {
        int32_t n_items;
        int32_t n_users;
        int32_t embed_dim;
        int32_t seq_len;
        int32_t n_horizontal_filters;
        int32_t n_vertical_filters;
        std::vector<int32_t> horizontal_filter_sizes;
        double learning_rate;
        double dropout_rate;
    };

    explicit Caser(const Config& config);
    ~Caser();

    void train(const hala_array_t* user_ids,
               const hala_array_t* sequences,
               const hala_array_t* targets,
               int32_t epochs,
               int32_t batch_size);

    std::vector<std::pair<int32_t, double>> recommend(
        int32_t user_id,
        const std::vector<int32_t>& sequence,
        int32_t top_k) const;

private:
    Config config_;
    std::unique_ptr<hala_array_t> user_embedding_;
    std::unique_ptr<hala_array_t> item_embedding_;
    std::vector<std::unique_ptr<hala_array_t>> horizontal_conv_filters_;
    std::unique_ptr<hala_array_t> vertical_conv_filter_;
    std::unique_ptr<hala_array_t> fc_weights_;
    std::unique_ptr<hala_array_t> fc_bias_;

    void initialize_weights();
    std::vector<double> horizontal_conv(const std::vector<double>& seq_embed) const;
    std::vector<double> vertical_conv(const std::vector<double>& seq_embed) const;
};

// ============================================================================
// SASRec - Self-Attentive Sequential Recommendation
// ============================================================================

class SASRec {
public:
    struct Config {
        int32_t n_items;
        int32_t embed_dim;
        int32_t n_heads;
        int32_t n_blocks;
        int32_t max_seq_len;
        double dropout_rate;
        double learning_rate;
        bool use_positional_encoding;
    };

    explicit SASRec(const Config& config);
    ~SASRec();

    void train(const hala_array_t* sequences,
               const hala_array_t* targets,
               int32_t epochs,
               int32_t batch_size);

    std::vector<std::pair<int32_t, double>> predict_next(
        const std::vector<int32_t>& sequence,
        int32_t top_k) const;

    void save_model(const char* path) const;
    void load_model(const char* path);

private:
    Config config_;
    std::unique_ptr<hala_array_t> item_embedding_;
    std::unique_ptr<hala_array_t> position_embedding_;

    // Multi-head self-attention layers
    std::vector<std::unique_ptr<hala_array_t>> attention_q_weights_;
    std::vector<std::unique_ptr<hala_array_t>> attention_k_weights_;
    std::vector<std::unique_ptr<hala_array_t>> attention_v_weights_;
    std::vector<std::unique_ptr<hala_array_t>> attention_output_weights_;

    // Feed-forward layers
    std::vector<std::unique_ptr<hala_array_t>> ffn_weights_1_;
    std::vector<std::unique_ptr<hala_array_t>> ffn_bias_1_;
    std::vector<std::unique_ptr<hala_array_t>> ffn_weights_2_;
    std::vector<std::unique_ptr<hala_array_t>> ffn_bias_2_;

    // Layer normalization
    std::vector<std::unique_ptr<hala_array_t>> ln_gamma_;
    std::vector<std::unique_ptr<hala_array_t>> ln_beta_;

    void initialize_weights();
    std::vector<std::vector<double>> self_attention_block(
        const std::vector<std::vector<double>>& input,
        int32_t block_idx) const;
    std::vector<std::vector<double>> feed_forward(
        const std::vector<std::vector<double>>& input,
        int32_t block_idx) const;
    std::vector<std::vector<double>> layer_norm(
        const std::vector<std::vector<double>>& input,
        int32_t block_idx) const;
};

// ============================================================================
// BERT4Rec - Bidirectional Sequential Recommendation
// ============================================================================

class BERT4Rec {
public:
    struct Config {
        int32_t n_items;
        int32_t embed_dim;
        int32_t n_heads;
        int32_t n_layers;
        int32_t max_seq_len;
        double mask_prob;
        double dropout_rate;
        double learning_rate;
    };

    explicit BERT4Rec(const Config& config);
    ~BERT4Rec();

    void train(const hala_array_t* sequences,
               int32_t epochs,
               int32_t batch_size);

    std::vector<std::pair<int32_t, double>> predict_masked(
        const std::vector<int32_t>& sequence,
        int32_t mask_position,
        int32_t top_k) const;

    std::vector<std::pair<int32_t, double>> recommend(
        const std::vector<int32_t>& sequence,
        int32_t top_k) const;

private:
    Config config_;
    std::unique_ptr<hala_array_t> item_embedding_;
    std::unique_ptr<hala_array_t> position_embedding_;

    // Transformer blocks
    std::vector<std::unique_ptr<hala_array_t>> transformer_q_;
    std::vector<std::unique_ptr<hala_array_t>> transformer_k_;
    std::vector<std::unique_ptr<hala_array_t>> transformer_v_;
    std::vector<std::unique_ptr<hala_array_t>> transformer_output_;
    std::vector<std::unique_ptr<hala_array_t>> ffn_1_;
    std::vector<std::unique_ptr<hala_array_t>> ffn_2_;

    // Output layer
    std::unique_ptr<hala_array_t> output_weights_;
    std::unique_ptr<hala_array_t> output_bias_;

    void initialize_weights();
    std::vector<int32_t> create_masked_sequence(
        const std::vector<int32_t>& sequence,
        std::vector<int32_t>& mask_positions) const;
    std::vector<std::vector<double>> transformer_forward(
        const std::vector<int32_t>& sequence) const;
};

// ============================================================================
// BST - Behavior Sequence Transformer
// ============================================================================

class BST {
public:
    struct Config {
        int32_t n_items;
        int32_t n_categories;
        int32_t embed_dim;
        int32_t n_heads;
        int32_t n_layers;
        int32_t max_seq_len;
        double dropout_rate;
        double learning_rate;
        bool use_target_attention;
    };

    explicit BST(const Config& config);
    ~BST();

    void train(const hala_array_t* sequences,
               const hala_array_t* target_items,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict_ctr(const std::vector<int32_t>& sequence,
                       int32_t target_item) const;

    std::vector<std::pair<int32_t, double>> recommend(
        const std::vector<int32_t>& sequence,
        const std::vector<int32_t>& candidate_items) const;

private:
    Config config_;
    std::unique_ptr<hala_array_t> item_embedding_;
    std::unique_ptr<hala_array_t> category_embedding_;
    std::unique_ptr<hala_array_t> position_embedding_;

    // Transformer encoder
    std::vector<std::unique_ptr<hala_array_t>> encoder_q_;
    std::vector<std::unique_ptr<hala_array_t>> encoder_k_;
    std::vector<std::unique_ptr<hala_array_t>> encoder_v_;
    std::vector<std::unique_ptr<hala_array_t>> encoder_output_;

    // Target attention
    std::unique_ptr<hala_array_t> target_attention_q_;
    std::unique_ptr<hala_array_t> target_attention_k_;
    std::unique_ptr<hala_array_t> target_attention_v_;

    // MLP layers
    std::vector<std::unique_ptr<hala_array_t>> mlp_weights_;
    std::vector<std::unique_ptr<hala_array_t>> mlp_bias_;

    void initialize_weights();
    std::vector<double> transformer_encode(
        const std::vector<int32_t>& sequence) const;
    std::vector<double> target_attention(
        const std::vector<double>& sequence_repr,
        const std::vector<double>& target_embed) const;
};

// ============================================================================
// Utility Functions
// ============================================================================

// Positional encoding for transformer models
std::vector<std::vector<double>> create_positional_encoding(
    int32_t max_len, int32_t embed_dim);

// Attention mask for causal (unidirectional) attention
std::vector<std::vector<double>> create_causal_mask(int32_t seq_len);

// Scaled dot-product attention
std::vector<std::vector<double>> scaled_dot_product_attention(
    const std::vector<std::vector<double>>& Q,
    const std::vector<std::vector<double>>& K,
    const std::vector<std::vector<double>>& V,
    const std::vector<std::vector<double>>* mask = nullptr);

} // namespace recsys
} // namespace hala

#endif // HALA_RECSYS_SEQUENTIAL_MODELS_H
