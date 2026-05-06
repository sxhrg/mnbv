#ifndef HALA_CONTRASTIVE_SIMCLR_HPP
#define HALA_CONTRASTIVE_SIMCLR_HPP

#include <vector>
#include <cmath>
#include <random>
#include <memory>
#include "contrastive_loss.hpp"

namespace hala {
namespace contrastive {

// SimCLR: Simple Framework for Contrastive Learning
class SimCLR {
private:
    int projection_dim_;
    double temperature_;
    std::unique_ptr<NTXentLoss> loss_fn_;

public:
    SimCLR(int projection_dim = 128, double temperature = 0.5)
        : projection_dim_(projection_dim), temperature_(temperature) {
        loss_fn_ = std::make_unique<NTXentLoss>(temperature, true);
    }

    // Project embeddings to lower dimension
    std::vector<double> project(const std::vector<double>& embedding,
                                const std::vector<std::vector<double>>& projection_matrix) {
        std::vector<double> projected(projection_dim_, 0.0);

        for (int i = 0; i < projection_dim_; ++i) {
            for (size_t j = 0; j < embedding.size(); ++j) {
                projected[i] += embedding[j] * projection_matrix[i][j];
            }
        }

        return projected;
    }

    // Normalize embeddings
    std::vector<double> normalize(const std::vector<double>& embedding) {
        double norm = 0.0;
        for (double val : embedding) {
            norm += val * val;
        }
        norm = std::sqrt(norm);

        std::vector<double> normalized(embedding.size());
        for (size_t i = 0; i < embedding.size(); ++i) {
            normalized[i] = embedding[i] / (norm + 1e-8);
        }

        return normalized;
    }

    // Compute contrastive loss
    double compute_loss(const std::vector<std::vector<double>>& embeddings_i,
                       const std::vector<std::vector<double>>& embeddings_j) {
        // Normalize embeddings
        std::vector<std::vector<double>> norm_i, norm_j;
        for (const auto& emb : embeddings_i) {
            norm_i.push_back(normalize(emb));
        }
        for (const auto& emb : embeddings_j) {
            norm_j.push_back(normalize(emb));
        }

        return loss_fn_->compute(norm_i, norm_j);
    }

    // Initialize projection matrix
    std::vector<std::vector<double>> initialize_projection(int input_dim, int output_dim) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::normal_distribution<> dist(0.0, 0.02);

        std::vector<std::vector<double>> matrix(output_dim, std::vector<double>(input_dim));
        for (int i = 0; i < output_dim; ++i) {
            for (int j = 0; j < input_dim; ++j) {
                matrix[i][j] = dist(gen);
            }
        }

        return matrix;
    }

    // Train step
    struct TrainResult {
        double loss;
        std::vector<std::vector<double>> embeddings_i;
        std::vector<std::vector<double>> embeddings_j;
    };

    TrainResult train_step(const std::vector<std::vector<double>>& view1,
                          const std::vector<std::vector<double>>& view2,
                          const std::vector<std::vector<double>>& projection_matrix) {
        TrainResult result;

        // Project and normalize
        for (const auto& v : view1) {
            auto projected = project(v, projection_matrix);
            result.embeddings_i.push_back(normalize(projected));
        }

        for (const auto& v : view2) {
            auto projected = project(v, projection_matrix);
            result.embeddings_j.push_back(normalize(projected));
        }

        // Compute loss
        result.loss = loss_fn_->compute(result.embeddings_i, result.embeddings_j);

        return result;
    }
};

} // namespace contrastive
} // namespace hala

#endif // HALA_CONTRASTIVE_SIMCLR_HPP
