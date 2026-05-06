/**
 * deep_models.h - Advanced Deep Recommendation Models
 *
 * Implements state-of-the-art deep learning recommendation algorithms:
 * - Wide & Deep Learning
 * - DeepFM (Factorization Machines + Deep Neural Networks)
 * - xDeepFM (Compressed Interaction Network)
 * - DCN (Deep & Cross Network)
 * - AutoInt (Automatic Feature Interaction)
 * - FiBiNET (Feature Importance and Bilinear Interaction)
 * - DLRM (Deep Learning Recommendation Model)
 */

#pragma once
#ifndef HALA_RECSYS_DEEP_MODELS_H
#define HALA_RECSYS_DEEP_MODELS_H

#include "../../include/hala_array.h"
#include <vector>
#include <memory>
#include <cstdint>

namespace hala {
namespace recsys {

// ============================================================================
// Wide & Deep Learning
// ============================================================================

class WideAndDeep {
public:
    struct Config {
        int32_t n_wide_features;
        int32_t n_deep_features;
        int32_t embed_dim;
        std::vector<int32_t> deep_layers;
        double learning_rate;
        double l2_reg;
    };

    explicit WideAndDeep(const Config& config);
    ~WideAndDeep();

    void train(const hala_array_t* wide_features,
               const hala_array_t* deep_features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const hala_array_t* wide_feat,
                   const hala_array_t* deep_feat) const;

    std::vector<double> batch_predict(const hala_array_t* wide_features,
                                      const hala_array_t* deep_features) const;

private:
    Config config_;
    std::vector<std::unique_ptr<hala_array_t>> wide_weights_;
    std::vector<std::unique_ptr<hala_array_t>> deep_embeddings_;
    std::vector<std::unique_ptr<hala_array_t>> deep_weights_;
    std::vector<std::unique_ptr<hala_array_t>> deep_bias_;
    std::unique_ptr<hala_array_t> output_weights_;
    double output_bias_;

    void initialize_weights();
    double forward_wide(const double* features) const;
    std::vector<double> forward_deep(const double* features) const;
    void backward(const double* wide_feat, const double* deep_feat,
                  double label, double pred);
};

// ============================================================================
// DeepFM
// ============================================================================

class DeepFM {
public:
    struct Config {
        int32_t n_fields;
        int32_t n_features;
        int32_t embed_dim;
        std::vector<int32_t> dnn_layers;
        double learning_rate;
        double l2_reg;
        bool use_fm;
        bool use_dnn;
    };

    explicit DeepFM(const Config& config);
    ~DeepFM();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const hala_array_t* features) const;
    std::vector<double> batch_predict(const hala_array_t* features) const;

private:
    Config config_;
    std::unique_ptr<hala_array_t> feature_embeddings_;  // [n_features, embed_dim]
    std::unique_ptr<hala_array_t> fm_first_order_;      // [n_features]
    std::vector<std::unique_ptr<hala_array_t>> dnn_weights_;
    std::vector<std::unique_ptr<hala_array_t>> dnn_bias_;
    double global_bias_;

    void initialize_weights();
    double fm_forward(const double* features, int32_t n_feat) const;
    double dnn_forward(const std::vector<double>& embeddings) const;
    void update_gradients(const double* features, int32_t n_feat,
                         double label, double pred);
};

// ============================================================================
// xDeepFM (Compressed Interaction Network)
// ============================================================================

class xDeepFM {
public:
    struct Config {
        int32_t n_fields;
        int32_t n_features;
        int32_t embed_dim;
        std::vector<int32_t> cin_layers;
        std::vector<int32_t> dnn_layers;
        double learning_rate;
        double l2_reg;
    };

    explicit xDeepFM(const Config& config);
    ~xDeepFM();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const hala_array_t* features) const;

private:
    Config config_;
    std::unique_ptr<hala_array_t> feature_embeddings_;
    std::vector<std::unique_ptr<hala_array_t>> cin_weights_;  // CIN layers
    std::vector<std::unique_ptr<hala_array_t>> dnn_weights_;
    std::vector<std::unique_ptr<hala_array_t>> dnn_bias_;
    std::unique_ptr<hala_array_t> output_weights_;

    void initialize_weights();
    std::vector<double> cin_forward(const std::vector<double>& embeddings) const;
    std::vector<double> dnn_forward(const std::vector<double>& embeddings) const;
};

// ============================================================================
// DCN (Deep & Cross Network)
// ============================================================================

class DCN {
public:
    struct Config {
        int32_t input_dim;
        int32_t n_cross_layers;
        std::vector<int32_t> deep_layers;
        double learning_rate;
        double l2_reg;
    };

    explicit DCN(const Config& config);
    ~DCN();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const hala_array_t* features) const;
    std::vector<double> batch_predict(const hala_array_t* features) const;

private:
    Config config_;
    std::vector<std::unique_ptr<hala_array_t>> cross_weights_;  // [input_dim] per layer
    std::vector<double> cross_bias_;
    std::vector<std::unique_ptr<hala_array_t>> deep_weights_;
    std::vector<std::unique_ptr<hala_array_t>> deep_bias_;
    std::unique_ptr<hala_array_t> output_weights_;

    void initialize_weights();
    std::vector<double> cross_network(const double* input) const;
    std::vector<double> deep_network(const double* input) const;
};

// ============================================================================
// AutoInt (Automatic Feature Interaction)
// ============================================================================

class AutoInt {
public:
    struct Config {
        int32_t n_fields;
        int32_t embed_dim;
        int32_t n_heads;
        int32_t n_layers;
        double learning_rate;
        double dropout_rate;
    };

    explicit AutoInt(const Config& config);
    ~AutoInt();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const hala_array_t* features) const;

private:
    Config config_;
    std::unique_ptr<hala_array_t> feature_embeddings_;
    std::vector<std::unique_ptr<hala_array_t>> attention_weights_q_;
    std::vector<std::unique_ptr<hala_array_t>> attention_weights_k_;
    std::vector<std::unique_ptr<hala_array_t>> attention_weights_v_;
    std::unique_ptr<hala_array_t> output_weights_;

    void initialize_weights();
    std::vector<double> multi_head_attention(
        const std::vector<double>& embeddings, int32_t layer) const;
};

// ============================================================================
// FiBiNET (Feature Importance and Bilinear Interaction)
// ============================================================================

class FiBiNET {
public:
    struct Config {
        int32_t n_fields;
        int32_t embed_dim;
        int32_t reduction_ratio;
        std::vector<int32_t> dnn_layers;
        double learning_rate;
        std::string bilinear_type;  // "field_all", "field_each", "field_interaction"
    };

    explicit FiBiNET(const Config& config);
    ~FiBiNET();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const hala_array_t* features) const;

private:
    Config config_;
    std::unique_ptr<hala_array_t> feature_embeddings_;
    std::unique_ptr<hala_array_t> senet_weights_;  // Squeeze-and-Excitation
    std::vector<std::unique_ptr<hala_array_t>> bilinear_weights_;
    std::vector<std::unique_ptr<hala_array_t>> dnn_weights_;
    std::vector<std::unique_ptr<hala_array_t>> dnn_bias_;

    void initialize_weights();
    std::vector<double> senet_layer(const std::vector<double>& embeddings) const;
    std::vector<double> bilinear_interaction(
        const std::vector<double>& embeddings) const;
};

// ============================================================================
// DLRM (Deep Learning Recommendation Model)
// ============================================================================

class DLRM {
public:
    struct Config {
        int32_t n_dense_features;
        std::vector<int32_t> sparse_feature_sizes;
        int32_t embed_dim;
        std::vector<int32_t> bottom_mlp_layers;
        std::vector<int32_t> top_mlp_layers;
        double learning_rate;
        std::string interaction_op;  // "dot", "cat"
    };

    explicit DLRM(const Config& config);
    ~DLRM();

    void train(const hala_array_t* dense_features,
               const hala_array_t* sparse_features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    double predict(const hala_array_t* dense_feat,
                   const hala_array_t* sparse_feat) const;

    std::vector<double> batch_predict(const hala_array_t* dense_features,
                                      const hala_array_t* sparse_features) const;

private:
    Config config_;
    std::vector<std::unique_ptr<hala_array_t>> embedding_tables_;
    std::vector<std::unique_ptr<hala_array_t>> bottom_mlp_weights_;
    std::vector<std::unique_ptr<hala_array_t>> bottom_mlp_bias_;
    std::vector<std::unique_ptr<hala_array_t>> top_mlp_weights_;
    std::vector<std::unique_ptr<hala_array_t>> top_mlp_bias_;

    void initialize_weights();
    std::vector<double> bottom_mlp(const double* dense_features) const;
    std::vector<double> feature_interaction(
        const std::vector<double>& dense_embed,
        const std::vector<std::vector<double>>& sparse_embeds) const;
    double top_mlp(const std::vector<double>& interaction_output) const;
};

} // namespace recsys
} // namespace hala

#endif // HALA_RECSYS_DEEP_MODELS_H
