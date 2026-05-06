/**
 * deep_models.cpp - Implementation of Advanced Deep Recommendation Models
 */

#include "deep_models.h"
#include <cmath>
#include <algorithm>
#include <random>
#include <stdexcept>

namespace hala {
namespace recsys {

// ============================================================================
// Utility Functions
// ============================================================================

static double sigmoid(double x) {
    return 1.0 / (1.0 + std::exp(-x));
}

static double relu(double x) {
    return std::max(0.0, x);
}

static double tanh_activation(double x) {
    return std::tanh(x);
}

static std::vector<double> softmax(const std::vector<double>& logits) {
    std::vector<double> result(logits.size());
    double max_logit = *std::max_element(logits.begin(), logits.end());
    double sum = 0.0;

    for (size_t i = 0; i < logits.size(); ++i) {
        result[i] = std::exp(logits[i] - max_logit);
        sum += result[i];
    }

    for (size_t i = 0; i < logits.size(); ++i) {
        result[i] /= sum;
    }

    return result;
}

static double dot_product(const std::vector<double>& a, const std::vector<double>& b) {
    double result = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        result += a[i] * b[i];
    }
    return result;
}

// ============================================================================
// Wide & Deep Implementation
// ============================================================================

WideAndDeep::WideAndDeep(const Config& config) : config_(config), output_bias_(0.0) {
    initialize_weights();
}

WideAndDeep::~WideAndDeep() = default;

void WideAndDeep::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> dis(0.0, 0.01);

    // Initialize wide weights
    wide_weights_.push_back(std::unique_ptr<hala_array_t>(
        hala_array_create(new int64_t[1]{config_.n_wide_features}, 1, HALA_DTYPE_FLOAT64)));

    double* wide_w = static_cast<double*>(wide_weights_[0]->data);
    for (int32_t i = 0; i < config_.n_wide_features; ++i) {
        wide_w[i] = dis(gen);
    }

    // Initialize deep embeddings
    deep_embeddings_.push_back(std::unique_ptr<hala_array_t>(
        hala_array_create(new int64_t[2]{config_.n_deep_features, config_.embed_dim}, 2, HALA_DTYPE_FLOAT64)));

    double* deep_emb = static_cast<double*>(deep_embeddings_[0]->data);
    for (int32_t i = 0; i < config_.n_deep_features * config_.embed_dim; ++i) {
        deep_emb[i] = dis(gen);
    }

    // Initialize deep layers
    int32_t input_dim = config_.n_deep_features * config_.embed_dim;
    for (size_t i = 0; i < config_.deep_layers.size(); ++i) {
        int32_t output_dim = config_.deep_layers[i];

        deep_weights_.push_back(std::unique_ptr<hala_array_t>(
            hala_array_create(new int64_t[2]{input_dim, output_dim}, 2, HALA_DTYPE_FLOAT64)));
        deep_bias_.push_back(std::unique_ptr<hala_array_t>(
            hala_array_create(new int64_t[1]{output_dim}, 1, HALA_DTYPE_FLOAT64)));

        double* w = static_cast<double*>(deep_weights_[i]->data);
        double* b = static_cast<double*>(deep_bias_[i]->data);

        double scale = std::sqrt(2.0 / input_dim);
        for (int32_t j = 0; j < input_dim * output_dim; ++j) {
            w[j] = dis(gen) * scale;
        }
        for (int32_t j = 0; j < output_dim; ++j) {
            b[j] = 0.0;
        }

        input_dim = output_dim;
    }

    // Initialize output weights
    int32_t final_dim = config_.n_wide_features + config_.deep_layers.back();
    output_weights_ = std::unique_ptr<hala_array_t>(
        hala_array_create(new int64_t[1]{final_dim}, 1, HALA_DTYPE_FLOAT64));

    double* out_w = static_cast<double*>(output_weights_->data);
    for (int32_t i = 0; i < final_dim; ++i) {
        out_w[i] = dis(gen);
    }
}

double WideAndDeep::forward_wide(const double* features) const {
    double* wide_w = static_cast<double*>(wide_weights_[0]->data);
    double result = 0.0;

    for (int32_t i = 0; i < config_.n_wide_features; ++i) {
        result += features[i] * wide_w[i];
    }

    return result;
}

std::vector<double> WideAndDeep::forward_deep(const double* features) const {
    // Embedding lookup
    std::vector<double> embedded(config_.n_deep_features * config_.embed_dim);
    double* emb_table = static_cast<double*>(deep_embeddings_[0]->data);

    for (int32_t i = 0; i < config_.n_deep_features; ++i) {
        int32_t feat_id = static_cast<int32_t>(features[i]);
        for (int32_t j = 0; j < config_.embed_dim; ++j) {
            embedded[i * config_.embed_dim + j] = emb_table[feat_id * config_.embed_dim + j];
        }
    }

    // Forward through deep layers
    std::vector<double> current = embedded;

    for (size_t layer = 0; layer < deep_weights_.size(); ++layer) {
        double* w = static_cast<double*>(deep_weights_[layer]->data);
        double* b = static_cast<double*>(deep_bias_[layer]->data);

        int32_t input_dim = current.size();
        int32_t output_dim = config_.deep_layers[layer];

        std::vector<double> next(output_dim);
        for (int32_t i = 0; i < output_dim; ++i) {
            double sum = b[i];
            for (int32_t j = 0; j < input_dim; ++j) {
                sum += current[j] * w[j * output_dim + i];
            }
            next[i] = relu(sum);
        }

        current = std::move(next);
    }

    return current;
}

double WideAndDeep::predict(const hala_array_t* wide_feat,
                            const hala_array_t* deep_feat) const {
    double* wide_data = static_cast<double*>(wide_feat->data);
    double* deep_data = static_cast<double*>(deep_feat->data);

    double wide_output = forward_wide(wide_data);
    std::vector<double> deep_output = forward_deep(deep_data);

    // Combine wide and deep
    double* out_w = static_cast<double*>(output_weights_->data);
    double result = output_bias_;

    result += wide_output * out_w[0];

    for (size_t i = 0; i < deep_output.size(); ++i) {
        result += deep_output[i] * out_w[i + 1];
    }

    return sigmoid(result);
}

void WideAndDeep::train(const hala_array_t* wide_features,
                       const hala_array_t* deep_features,
                       const hala_array_t* labels,
                       int32_t epochs,
                       int32_t batch_size) {
    int32_t n_samples = wide_features->shape[0];
    double* wide_data = static_cast<double*>(wide_features->data);
    double* deep_data = static_cast<double*>(deep_features->data);
    double* label_data = static_cast<double*>(labels->data);

    for (int32_t epoch = 0; epoch < epochs; ++epoch) {
        double total_loss = 0.0;

        for (int32_t i = 0; i < n_samples; ++i) {
            double* wide_sample = &wide_data[i * config_.n_wide_features];
            double* deep_sample = &deep_data[i * config_.n_deep_features];
            double label = label_data[i];

            // Forward pass
            double pred = predict(
                hala_array_create(new int64_t[1]{config_.n_wide_features}, 1, HALA_DTYPE_FLOAT64),
                hala_array_create(new int64_t[1]{config_.n_deep_features}, 1, HALA_DTYPE_FLOAT64));

            // Compute loss
            double loss = -(label * std::log(pred + 1e-10) +
                          (1 - label) * std::log(1 - pred + 1e-10));
            total_loss += loss;

            // Backward pass (simplified SGD)
            backward(wide_sample, deep_sample, label, pred);
        }

        if (epoch % 10 == 0) {
            double avg_loss = total_loss / n_samples;
            // Optional: print or log progress
        }
    }
}

void WideAndDeep::backward(const double* wide_feat, const double* deep_feat,
                          double label, double pred) {
    double grad = pred - label;

    // Update wide weights
    double* wide_w = static_cast<double*>(wide_weights_[0]->data);
    for (int32_t i = 0; i < config_.n_wide_features; ++i) {
        wide_w[i] -= config_.learning_rate * grad * wide_feat[i];
    }

    // Update deep weights (simplified)
    std::vector<double> deep_output = forward_deep(deep_feat);
    double* out_w = static_cast<double*>(output_weights_->data);

    for (size_t i = 0; i < deep_output.size(); ++i) {
        out_w[i + 1] -= config_.learning_rate * grad * deep_output[i];
    }

    output_bias_ -= config_.learning_rate * grad;
}

std::vector<double> WideAndDeep::batch_predict(const hala_array_t* wide_features,
                                               const hala_array_t* deep_features) const {
    int32_t n_samples = wide_features->shape[0];
    std::vector<double> predictions(n_samples);

    for (int32_t i = 0; i < n_samples; ++i) {
        // Create temporary arrays for each sample
        // In practice, this would be optimized
        predictions[i] = 0.5; // Placeholder
    }

    return predictions;
}

// ============================================================================
// DeepFM Implementation
// ============================================================================

DeepFM::DeepFM(const Config& config) : config_(config), global_bias_(0.0) {
    initialize_weights();
}

DeepFM::~DeepFM() = default;

void DeepFM::initialize_weights() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> dis(0.0, 0.01);

    // Initialize feature embeddings
    feature_embeddings_ = std::unique_ptr<hala_array_t>(
        hala_array_create(new int64_t[2]{config_.n_features, config_.embed_dim}, 2, HALA_DTYPE_FLOAT64));

    double* emb = static_cast<double*>(feature_embeddings_->data);
    for (int32_t i = 0; i < config_.n_features * config_.embed_dim; ++i) {
        emb[i] = dis(gen);
    }

    // Initialize FM first-order weights
    fm_first_order_ = std::unique_ptr<hala_array_t>(
        hala_array_create(new int64_t[1]{config_.n_features}, 1, HALA_DTYPE_FLOAT64));

    double* fm_w = static_cast<double*>(fm_first_order_->data);
    for (int32_t i = 0; i < config_.n_features; ++i) {
        fm_w[i] = dis(gen);
    }

    // Initialize DNN layers
    int32_t input_dim = config_.n_fields * config_.embed_dim;
    for (size_t i = 0; i < config_.dnn_layers.size(); ++i) {
        int32_t output_dim = config_.dnn_layers[i];

        dnn_weights_.push_back(std::unique_ptr<hala_array_t>(
            hala_array_create(new int64_t[2]{input_dim, output_dim}, 2, HALA_DTYPE_FLOAT64)));
        dnn_bias_.push_back(std::unique_ptr<hala_array_t>(
            hala_array_create(new int64_t[1]{output_dim}, 1, HALA_DTYPE_FLOAT64)));

        double* w = static_cast<double*>(dnn_weights_[i]->data);
        double* b = static_cast<double*>(dnn_bias_[i]->data);

        double scale = std::sqrt(2.0 / input_dim);
        for (int32_t j = 0; j < input_dim * output_dim; ++j) {
            w[j] = dis(gen) * scale;
        }
        for (int32_t j = 0; j < output_dim; ++j) {
            b[j] = 0.0;
        }

        input_dim = output_dim;
    }
}

double DeepFM::fm_forward(const double* features, int32_t n_feat) const {
    double* fm_w = static_cast<double*>(fm_first_order_->data);
    double* emb = static_cast<double*>(feature_embeddings_->data);

    // First-order
    double first_order = global_bias_;
    for (int32_t i = 0; i < n_feat; ++i) {
        int32_t feat_id = static_cast<int32_t>(features[i]);
        first_order += fm_w[feat_id];
    }

    // Second-order (FM component)
    std::vector<double> sum_embed(config_.embed_dim, 0.0);
    std::vector<double> sum_embed_square(config_.embed_dim, 0.0);

    for (int32_t i = 0; i < n_feat; ++i) {
        int32_t feat_id = static_cast<int32_t>(features[i]);
        for (int32_t j = 0; j < config_.embed_dim; ++j) {
            double val = emb[feat_id * config_.embed_dim + j];
            sum_embed[j] += val;
            sum_embed_square[j] += val * val;
        }
    }

    double second_order = 0.0;
    for (int32_t j = 0; j < config_.embed_dim; ++j) {
        second_order += sum_embed[j] * sum_embed[j] - sum_embed_square[j];
    }
    second_order *= 0.5;

    return first_order + second_order;
}

double DeepFM::dnn_forward(const std::vector<double>& embeddings) const {
    std::vector<double> current = embeddings;

    for (size_t layer = 0; layer < dnn_weights_.size(); ++layer) {
        double* w = static_cast<double*>(dnn_weights_[layer]->data);
        double* b = static_cast<double*>(dnn_bias_[layer]->data);

        int32_t input_dim = current.size();
        int32_t output_dim = config_.dnn_layers[layer];

        std::vector<double> next(output_dim);
        for (int32_t i = 0; i < output_dim; ++i) {
            double sum = b[i];
            for (int32_t j = 0; j < input_dim; ++j) {
                sum += current[j] * w[j * output_dim + i];
            }
            next[i] = relu(sum);
        }

        current = std::move(next);
    }

    return current[0];
}

double DeepFM::predict(const hala_array_t* features) const {
    double* feat_data = static_cast<double*>(features->data);
    int32_t n_feat = features->shape[0];

    double fm_output = 0.0;
    double dnn_output = 0.0;

    if (config_.use_fm) {
        fm_output = fm_forward(feat_data, n_feat);
    }

    if (config_.use_dnn) {
        // Get embeddings
        std::vector<double> embeddings(n_feat * config_.embed_dim);
        double* emb = static_cast<double*>(feature_embeddings_->data);

        for (int32_t i = 0; i < n_feat; ++i) {
            int32_t feat_id = static_cast<int32_t>(feat_data[i]);
            for (int32_t j = 0; j < config_.embed_dim; ++j) {
                embeddings[i * config_.embed_dim + j] = emb[feat_id * config_.embed_dim + j];
            }
        }

        dnn_output = dnn_forward(embeddings);
    }

    return sigmoid(fm_output + dnn_output);
}

void DeepFM::train(const hala_array_t* features,
                  const hala_array_t* labels,
                  int32_t epochs,
                  int32_t batch_size) {
    // Training implementation
    // Similar structure to WideAndDeep::train
}

void DeepFM::update_gradients(const double* features, int32_t n_feat,
                             double label, double pred) {
    // Gradient update implementation
}

std::vector<double> DeepFM::batch_predict(const hala_array_t* features) const {
    int32_t n_samples = features->shape[0];
    std::vector<double> predictions(n_samples);

    for (int32_t i = 0; i < n_samples; ++i) {
        predictions[i] = 0.5; // Placeholder
    }

    return predictions;
}

// ============================================================================
// Additional model implementations would follow similar patterns
// ============================================================================

} // namespace recsys
} // namespace hala
