/**
 * multitask_models.h - Multi-task Learning for Recommendations
 *
 * Implements multi-task learning algorithms:
 * - MMoE (Multi-gate Mixture-of-Experts)
 * - PLE (Progressive Layered Extraction)
 * - ESMM (Entire Space Multi-Task Model)
 */

#pragma once
#ifndef HALA_RECSYS_MULTITASK_MODELS_H
#define HALA_RECSYS_MULTITASK_MODELS_H

#include "../../include/hala_array.h"
#include <vector>
#include <memory>
#include <string>
#include <cstdint>

namespace hala {
namespace recsys {

// ============================================================================
// MMoE - Multi-gate Mixture-of-Experts
// ============================================================================

class MMoE {
public:
    struct Config {
        int32_t input_dim;
        int32_t n_experts;
        int32_t expert_hidden_dim;
        int32_t n_tasks;
        std::vector<std::vector<int32_t>> tower_layers;  // Per-task tower architectures
        double learning_rate;
        double l2_reg;
        std::vector<double> task_weights;  // Loss weights for each task
    };

    explicit MMoE(const Config& config);
    ~MMoE();

    void train(const hala_array_t* features,
               const hala_array_t* labels,  // [n_samples, n_tasks]
               int32_t epochs,
               int32_t batch_size);

    std::vector<double> predict(const hala_array_t* features) const;

    std::vector<std::vector<double>> batch_predict(
        const hala_array_t* features) const;

    // Get expert outputs for analysis
    std::vector<std::vector<double>> get_expert_outputs(
        const hala_array_t* features) const;

    // Get gate weights for interpretability
    std::vector<std::vector<double>> get_gate_weights(
        const hala_array_t* features) const;

private:
    Config config_;

    // Expert networks
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> expert_weights_;
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> expert_bias_;

    // Gate networks (one per task)
    std::vector<std::unique_ptr<hala_array_t>> gate_weights_;
    std::vector<std::unique_ptr<hala_array_t>> gate_bias_;

    // Task-specific towers
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> tower_weights_;
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> tower_bias_;

    void initialize_weights();
    std::vector<std::vector<double>> expert_forward(const double* input) const;
    std::vector<double> gate_forward(const double* input, int32_t task_id) const;
    std::vector<double> tower_forward(const std::vector<double>& expert_output,
                                      int32_t task_id) const;
};

// ============================================================================
// PLE - Progressive Layered Extraction
// ============================================================================

class PLE {
public:
    struct Config {
        int32_t input_dim;
        int32_t n_levels;
        int32_t n_shared_experts;
        int32_t n_task_specific_experts;
        int32_t expert_hidden_dim;
        int32_t n_tasks;
        std::vector<std::vector<int32_t>> tower_layers;
        double learning_rate;
        double l2_reg;
        std::vector<double> task_weights;
    };

    explicit PLE(const Config& config);
    ~PLE();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    std::vector<double> predict(const hala_array_t* features) const;

    std::vector<std::vector<double>> batch_predict(
        const hala_array_t* features) const;

private:
    Config config_;

    // Shared experts for each level
    std::vector<std::vector<std::vector<std::unique_ptr<hala_array_t>>>> shared_expert_weights_;
    std::vector<std::vector<std::vector<std::unique_ptr<hala_array_t>>>> shared_expert_bias_;

    // Task-specific experts for each level and task
    std::vector<std::vector<std::vector<std::vector<std::unique_ptr<hala_array_t>>>>> task_expert_weights_;
    std::vector<std::vector<std::vector<std::vector<std::unique_ptr<hala_array_t>>>>> task_expert_bias_;

    // Gates for each level and task
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> gate_weights_;
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> gate_bias_;

    // Task towers
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> tower_weights_;
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> tower_bias_;

    void initialize_weights();
    std::vector<std::vector<double>> level_forward(
        const std::vector<double>& input,
        int32_t level,
        int32_t task_id) const;
};

// ============================================================================
// ESMM - Entire Space Multi-Task Model
// ============================================================================

class ESMM {
public:
    struct Config {
        int32_t input_dim;
        int32_t embed_dim;
        std::vector<int32_t> ctr_tower_layers;
        std::vector<int32_t> cvr_tower_layers;
        double learning_rate;
        double l2_reg;
        bool use_shared_embedding;
    };

    explicit ESMM(const Config& config);
    ~ESMM();

    // Train on CTR (Click-Through Rate) and CVR (Conversion Rate) tasks
    void train(const hala_array_t* features,
               const hala_array_t* click_labels,
               const hala_array_t* conversion_labels,
               int32_t epochs,
               int32_t batch_size);

    struct Prediction {
        double ctr;   // P(click)
        double cvr;   // P(conversion|click)
        double ctcvr; // P(click & conversion) = ctr * cvr
    };

    Prediction predict(const hala_array_t* features) const;

    std::vector<Prediction> batch_predict(const hala_array_t* features) const;

private:
    Config config_;

    // Shared embedding layer
    std::unique_ptr<hala_array_t> shared_embedding_weights_;
    std::unique_ptr<hala_array_t> shared_embedding_bias_;

    // CTR tower
    std::vector<std::unique_ptr<hala_array_t>> ctr_weights_;
    std::vector<std::unique_ptr<hala_array_t>> ctr_bias_;

    // CVR tower
    std::vector<std::unique_ptr<hala_array_t>> cvr_weights_;
    std::vector<std::unique_ptr<hala_array_t>> cvr_bias_;

    void initialize_weights();
    std::vector<double> embedding_forward(const double* input) const;
    double ctr_tower_forward(const std::vector<double>& embedding) const;
    double cvr_tower_forward(const std::vector<double>& embedding) const;
};

// ============================================================================
// Multi-Task Learning Utilities
// ============================================================================

class TaskBalancer {
public:
    enum class Method {
        EQUAL_WEIGHT,
        UNCERTAINTY_WEIGHTING,
        DYNAMIC_WEIGHT_AVERAGE,
        GRADIENT_NORMALIZATION
    };

    TaskBalancer(int32_t n_tasks, Method method);

    // Update task weights based on losses
    void update_weights(const std::vector<double>& task_losses);

    // Get current task weights
    std::vector<double> get_weights() const { return task_weights_; }

private:
    int32_t n_tasks_;
    Method method_;
    std::vector<double> task_weights_;
    std::vector<double> loss_history_;
    int32_t update_count_;

    void uncertainty_weighting(const std::vector<double>& losses);
    void dynamic_weight_average(const std::vector<double>& losses);
};

// ============================================================================
// Auxiliary Task Learning
// ============================================================================

class AuxiliaryTaskLearning {
public:
    struct Config {
        int32_t input_dim;
        int32_t shared_hidden_dim;
        int32_t n_main_tasks;
        int32_t n_auxiliary_tasks;
        std::vector<std::vector<int32_t>> task_tower_layers;
        double learning_rate;
        double auxiliary_weight;  // Weight for auxiliary task losses
    };

    explicit AuxiliaryTaskLearning(const Config& config);
    ~AuxiliaryTaskLearning();

    void train(const hala_array_t* features,
               const hala_array_t* main_labels,
               const hala_array_t* auxiliary_labels,
               int32_t epochs,
               int32_t batch_size);

    std::vector<double> predict_main_tasks(const hala_array_t* features) const;

private:
    Config config_;

    // Shared layers
    std::vector<std::unique_ptr<hala_array_t>> shared_weights_;
    std::vector<std::unique_ptr<hala_array_t>> shared_bias_;

    // Task-specific towers
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> task_weights_;
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> task_bias_;

    void initialize_weights();
};

// ============================================================================
// Cross-Stitch Networks
// ============================================================================

class CrossStitchNetwork {
public:
    struct Config {
        int32_t input_dim;
        int32_t n_tasks;
        std::vector<int32_t> shared_layers;
        std::vector<std::vector<int32_t>> task_specific_layers;
        double learning_rate;
    };

    explicit CrossStitchNetwork(const Config& config);
    ~CrossStitchNetwork();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    std::vector<double> predict(const hala_array_t* features) const;

private:
    Config config_;

    // Task-specific networks
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> task_weights_;
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> task_bias_;

    // Cross-stitch units (linear combination matrices)
    std::vector<std::unique_ptr<hala_array_t>> cross_stitch_weights_;

    void initialize_weights();
    std::vector<std::vector<double>> apply_cross_stitch(
        const std::vector<std::vector<double>>& task_outputs,
        int32_t layer) const;
};

// ============================================================================
// Sluice Networks
// ============================================================================

class SluiceNetwork {
public:
    struct Config {
        int32_t input_dim;
        int32_t n_tasks;
        int32_t n_layers;
        int32_t n_subspaces;
        std::vector<int32_t> layer_sizes;
        double learning_rate;
    };

    explicit SluiceNetwork(const Config& config);
    ~SluiceNetwork();

    void train(const hala_array_t* features,
               const hala_array_t* labels,
               int32_t epochs,
               int32_t batch_size);

    std::vector<double> predict(const hala_array_t* features) const;

private:
    Config config_;

    // Subspace projections
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> subspace_weights_;

    // Task-specific layers
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> task_weights_;
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> task_bias_;

    // Alpha parameters for subspace mixing
    std::vector<std::vector<std::unique_ptr<hala_array_t>>> alpha_weights_;

    void initialize_weights();
};

// ============================================================================
// Evaluation Metrics for Multi-Task Learning
// ============================================================================

struct MultiTaskMetrics {
    std::vector<double> task_losses;
    std::vector<double> task_accuracies;
    std::vector<double> task_aucs;
    double average_loss;
    double weighted_loss;
};

MultiTaskMetrics evaluate_multitask(
    const std::vector<std::vector<double>>& predictions,
    const std::vector<std::vector<double>>& labels,
    const std::vector<double>& task_weights);

} // namespace recsys
} // namespace hala

#endif // HALA_RECSYS_MULTITASK_MODELS_H
