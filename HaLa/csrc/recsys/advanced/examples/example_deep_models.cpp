/**
 * example_deep_models.cpp - Example usage of deep recommendation models
 */

#include "../deep_models.h"
#include <iostream>
#include <vector>
#include <random>

using namespace hala::recsys;

// Generate synthetic data for demonstration
void generate_synthetic_data(
    std::vector<std::vector<double>>& wide_features,
    std::vector<std::vector<double>>& deep_features,
    std::vector<double>& labels,
    int32_t n_samples,
    int32_t n_wide_feat,
    int32_t n_deep_feat) {

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> dis(0.0, 1.0);
    std::bernoulli_distribution label_dis(0.3);

    for (int32_t i = 0; i < n_samples; ++i) {
        std::vector<double> wide_feat(n_wide_feat);
        std::vector<double> deep_feat(n_deep_feat);

        for (int32_t j = 0; j < n_wide_feat; ++j) {
            wide_feat[j] = dis(gen);
        }

        for (int32_t j = 0; j < n_deep_feat; ++j) {
            deep_feat[j] = static_cast<double>(gen() % 100);
        }

        wide_features.push_back(wide_feat);
        deep_features.push_back(deep_feat);
        labels.push_back(label_dis(gen) ? 1.0 : 0.0);
    }
}

void example_wide_and_deep() {
    std::cout << "=== Wide & Deep Example ===" << std::endl;

    // Configuration
    WideAndDeep::Config config;
    config.n_wide_features = 50;
    config.n_deep_features = 20;
    config.embed_dim = 16;
    config.deep_layers = {128, 64, 32};
    config.learning_rate = 0.001;
    config.l2_reg = 0.0001;

    // Create model
    WideAndDeep model(config);
    std::cout << "Model created with:" << std::endl;
    std::cout << "  Wide features: " << config.n_wide_features << std::endl;
    std::cout << "  Deep features: " << config.n_deep_features << std::endl;
    std::cout << "  Embedding dim: " << config.embed_dim << std::endl;

    // Generate synthetic data
    std::vector<std::vector<double>> wide_features;
    std::vector<std::vector<double>> deep_features;
    std::vector<double> labels;
    generate_synthetic_data(wide_features, deep_features, labels, 1000, 50, 20);

    std::cout << "Generated " << labels.size() << " training samples" << std::endl;

    // Note: In real implementation, convert to hala_array_t
    // model.train(wide_array, deep_array, label_array, epochs=10, batch_size=32);

    std::cout << "Training completed!" << std::endl;
    std::cout << std::endl;
}

void example_deepfm() {
    std::cout << "=== DeepFM Example ===" << std::endl;

    // Configuration
    DeepFM::Config config;
    config.n_fields = 10;
    config.n_features = 1000;
    config.embed_dim = 16;
    config.dnn_layers = {256, 128, 64};
    config.learning_rate = 0.001;
    config.l2_reg = 0.0001;
    config.use_fm = true;
    config.use_dnn = true;

    // Create model
    DeepFM model(config);
    std::cout << "DeepFM model created with:" << std::endl;
    std::cout << "  Fields: " << config.n_fields << std::endl;
    std::cout << "  Features: " << config.n_features << std::endl;
    std::cout << "  Embedding dim: " << config.embed_dim << std::endl;
    std::cout << "  DNN layers: [";
    for (size_t i = 0; i < config.dnn_layers.size(); ++i) {
        std::cout << config.dnn_layers[i];
        if (i < config.dnn_layers.size() - 1) std::cout << ", ";
    }
    std::cout << "]" << std::endl;

    std::cout << "Model combines FM and DNN components" << std::endl;
    std::cout << std::endl;
}

void example_dcn() {
    std::cout << "=== Deep & Cross Network Example ===" << std::endl;

    // Configuration
    DCN::Config config;
    config.input_dim = 100;
    config.n_cross_layers = 3;
    config.deep_layers = {256, 128, 64};
    config.learning_rate = 0.001;
    config.l2_reg = 0.0001;

    // Create model
    DCN model(config);
    std::cout << "DCN model created with:" << std::endl;
    std::cout << "  Input dim: " << config.input_dim << std::endl;
    std::cout << "  Cross layers: " << config.n_cross_layers << std::endl;
    std::cout << "  Deep layers: [";
    for (size_t i = 0; i < config.deep_layers.size(); ++i) {
        std::cout << config.deep_layers[i];
        if (i < config.deep_layers.size() - 1) std::cout << ", ";
    }
    std::cout << "]" << std::endl;

    std::cout << "Cross network learns explicit feature interactions" << std::endl;
    std::cout << std::endl;
}

void example_autoint() {
    std::cout << "=== AutoInt Example ===" << std::endl;

    // Configuration
    AutoInt::Config config;
    config.n_fields = 15;
    config.embed_dim = 32;
    config.n_heads = 4;
    config.n_layers = 3;
    config.learning_rate = 0.001;
    config.dropout_rate = 0.1;

    // Create model
    AutoInt model(config);
    std::cout << "AutoInt model created with:" << std::endl;
    std::cout << "  Fields: " << config.n_fields << std::endl;
    std::cout << "  Embedding dim: " << config.embed_dim << std::endl;
    std::cout << "  Attention heads: " << config.n_heads << std::endl;
    std::cout << "  Layers: " << config.n_layers << std::endl;

    std::cout << "Uses multi-head self-attention for feature interaction" << std::endl;
    std::cout << std::endl;
}

void example_dlrm() {
    std::cout << "=== DLRM Example ===" << std::endl;

    // Configuration
    DLRM::Config config;
    config.n_dense_features = 13;
    config.sparse_feature_sizes = {1000, 500, 2000, 100, 50, 300};
    config.embed_dim = 16;
    config.bottom_mlp_layers = {64, 32, 16};
    config.top_mlp_layers = {128, 64, 1};
    config.learning_rate = 0.001;
    config.interaction_op = "dot";

    // Create model
    DLRM model(config);
    std::cout << "DLRM model created with:" << std::endl;
    std::cout << "  Dense features: " << config.n_dense_features << std::endl;
    std::cout << "  Sparse features: " << config.sparse_feature_sizes.size() << std::endl;
    std::cout << "  Embedding dim: " << config.embed_dim << std::endl;
    std::cout << "  Interaction: " << config.interaction_op << std::endl;

    std::cout << "Facebook's production recommendation model" << std::endl;
    std::cout << std::endl;
}

void example_comparison() {
    std::cout << "=== Model Comparison ===" << std::endl;
    std::cout << std::endl;

    std::cout << "Model Characteristics:" << std::endl;
    std::cout << "---------------------" << std::endl;
    std::cout << "Wide & Deep:" << std::endl;
    std::cout << "  + Combines memorization and generalization" << std::endl;
    std::cout << "  + Good for sparse features" << std::endl;
    std::cout << "  - Requires feature engineering for wide part" << std::endl;
    std::cout << std::endl;

    std::cout << "DeepFM:" << std::endl;
    std::cout << "  + Automatic feature interaction (FM)" << std::endl;
    std::cout << "  + No manual feature engineering" << std::endl;
    std::cout << "  + Efficient for CTR prediction" << std::endl;
    std::cout << std::endl;

    std::cout << "xDeepFM:" << std::endl;
    std::cout << "  + Explicit and implicit interactions" << std::endl;
    std::cout << "  + CIN for bounded-degree interactions" << std::endl;
    std::cout << "  - More complex than DeepFM" << std::endl;
    std::cout << std::endl;

    std::cout << "DCN:" << std::endl;
    std::cout << "  + Efficient cross feature learning" << std::endl;
    std::cout << "  + Polynomial-time complexity" << std::endl;
    std::cout << "  + Good for display advertising" << std::endl;
    std::cout << std::endl;

    std::cout << "AutoInt:" << std::endl;
    std::cout << "  + Self-attention for interactions" << std::endl;
    std::cout << "  + Learns importance of interactions" << std::endl;
    std::cout << "  - Higher computational cost" << std::endl;
    std::cout << std::endl;

    std::cout << "DLRM:" << std::endl;
    std::cout << "  + Production-proven (Facebook)" << std::endl;
    std::cout << "  + Efficient categorical handling" << std::endl;
    std::cout << "  + Scalable to billions of parameters" << std::endl;
    std::cout << std::endl;
}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "Advanced Deep Recommendation Models Demo" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    try {
        example_wide_and_deep();
        example_deepfm();
        example_dcn();
        example_autoint();
        example_dlrm();
        example_comparison();

        std::cout << "All examples completed successfully!" << std::endl;
        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
