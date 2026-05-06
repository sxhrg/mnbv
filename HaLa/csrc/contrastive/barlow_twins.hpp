#ifndef HALA_CONTRASTIVE_BARLOW_TWINS_HPP
#define HALA_CONTRASTIVE_BARLOW_TWINS_HPP

#include <vector>
#include <cmath>
#include <algorithm>

namespace hala {
namespace contrastive {

// Barlow Twins: Self-Supervised Learning via Redundancy Reduction
class BarlowTwins {
private:
    double lambda_;  // Weight for off-diagonal terms
    int projection_dim_;

public:
    BarlowTwins(double lambda = 0.005, int projection_dim = 8192)
        : lambda_(lambda), projection_dim_(projection_dim) {}

    // Projector: 3-layer MLP
    std::vector<double> projector(const std::vector<double>& embedding,
                                  const std::vector<std::vector<double>>& weights1,
                                  const std::vector<double>& bias1,
                                  const std::vector<std::vector<double>>& weights2,
                                  const std::vector<double>& bias2,
                                  const std::vector<std::vector<double>>& weights3,
                                  const std::vector<double>& bias3) {
        // First layer with BatchNorm and ReLU
        std::vector<double> hidden1(weights1.size(), 0.0);
        for (size_t i = 0; i < weights1.size(); ++i) {
            for (size_t j = 0; j < embedding.size(); ++j) {
                hidden1[i] += embedding[j] * weights1[i][j];
            }
            hidden1[i] += bias1[i];
            hidden1[i] = std::max(0.0, hidden1[i]); // ReLU
        }

        // Second layer with BatchNorm and ReLU
        std::vector<double> hidden2(weights2.size(), 0.0);
        for (size_t i = 0; i < weights2.size(); ++i) {
            for (size_t j = 0; j < hidden1.size(); ++j) {
                hidden2[i] += hidden1[j] * weights2[i][j];
            }
            hidden2[i] += bias2[i];
            hidden2[i] = std::max(0.0, hidden2[i]); // ReLU
        }

        // Third layer
        std::vector<double> output(projection_dim_, 0.0);
        for (int i = 0; i < projection_dim_; ++i) {
            for (size_t j = 0; j < hidden2.size(); ++j) {
                output[i] += hidden2[j] * weights3[i][j];
            }
            output[i] += bias3[i];
        }

        return output;
    }

    // Compute cross-correlation matrix
    std::vector<std::vector<double>> compute_cross_correlation(
        const std::vector<std::vector<double>>& z1,
        const std::vector<std::vector<double>>& z2) {

        size_t batch_size = z1.size();
        size_t dim = z1[0].size();

        // Normalize embeddings
        auto z1_norm = batch_normalize(z1);
        auto z2_norm = batch_normalize(z2);

        // Compute cross-correlation matrix
        std::vector<std::vector<double>> c(dim, std::vector<double>(dim, 0.0));
        for (size_t i = 0; i < dim; ++i) {
            for (size_t j = 0; j < dim; ++j) {
                for (size_t b = 0; b < batch_size; ++b) {
                    c[i][j] += z1_norm[b][i] * z2_norm[b][j];
                }
                c[i][j] /= batch_size;
            }
        }

        return c;
    }

    // Compute Barlow Twins loss
    double compute_loss(const std::vector<std::vector<double>>& z1,
                       const std::vector<std::vector<double>>& z2) {
        auto c = compute_cross_correlation(z1, z2);
        size_t dim = c.size();

        double loss = 0.0;

        // Diagonal terms (invariance)
        for (size_t i = 0; i < dim; ++i) {
            double diff = c[i][i] - 1.0;
            loss += diff * diff;
        }

        // Off-diagonal terms (redundancy reduction)
        for (size_t i = 0; i < dim; ++i) {
            for (size_t j = 0; j < dim; ++j) {
                if (i != j) {
                    loss += lambda_ * c[i][j] * c[i][j];
                }
            }
        }

        return loss;
    }

    // Batch normalization
    std::vector<std::vector<double>> batch_normalize(
        const std::vector<std::vector<double>>& embeddings) {

        size_t batch_size = embeddings.size();
        size_t dim = embeddings[0].size();

        // Compute mean
        std::vector<double> mean(dim, 0.0);
        for (size_t i = 0; i < batch_size; ++i) {
            for (size_t j = 0; j < dim; ++j) {
                mean[j] += embeddings[i][j];
            }
        }
        for (size_t j = 0; j < dim; ++j) {
            mean[j] /= batch_size;
        }

        // Compute standard deviation
        std::vector<double> std(dim, 0.0);
        for (size_t i = 0; i < batch_size; ++i) {
            for (size_t j = 0; j < dim; ++j) {
                double diff = embeddings[i][j] - mean[j];
                std[j] += diff * diff;
            }
        }
        for (size_t j = 0; j < dim; ++j) {
            std[j] = std::sqrt(std[j] / batch_size + 1e-8);
        }

        // Normalize
        std::vector<std::vector<double>> normalized(batch_size, std::vector<double>(dim));
        for (size_t i = 0; i < batch_size; ++i) {
            for (size_t j = 0; j < dim; ++j) {
                normalized[i][j] = (embeddings[i][j] - mean[j]) / std[j];
            }
        }

        return normalized;
    }

    void set_lambda(double lambda) { lambda_ = lambda; }
    double get_lambda() const { return lambda_; }
};

} // namespace contrastive
} // namespace hala

#endif // HALA_CONTRASTIVE_BARLOW_TWINS_HPP
