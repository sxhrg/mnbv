#ifndef HALA_CONTRASTIVE_SIMSIAM_HPP
#define HALA_CONTRASTIVE_SIMSIAM_HPP

#include <vector>
#include <cmath>
#include <algorithm>

namespace hala {
namespace contrastive {

// SimSiam: Simple Siamese Representation Learning
class SimSiam {
private:
    int projection_dim_;
    int prediction_dim_;

public:
    SimSiam(int projection_dim = 2048, int prediction_dim = 512)
        : projection_dim_(projection_dim), prediction_dim_(prediction_dim) {}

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

        // Third layer with BatchNorm (no ReLU)
        std::vector<double> output(projection_dim_, 0.0);
        for (int i = 0; i < projection_dim_; ++i) {
            for (size_t j = 0; j < hidden2.size(); ++j) {
                output[i] += hidden2[j] * weights3[i][j];
            }
            output[i] += bias3[i];
        }

        return output;
    }

    // Predictor: 2-layer MLP
    std::vector<double> predictor(const std::vector<double>& projection,
                                  const std::vector<std::vector<double>>& weights1,
                                  const std::vector<double>& bias1,
                                  const std::vector<std::vector<double>>& weights2,
                                  const std::vector<double>& bias2) {
        // First layer with BatchNorm and ReLU
        std::vector<double> hidden(weights1.size(), 0.0);
        for (size_t i = 0; i < weights1.size(); ++i) {
            for (size_t j = 0; j < projection.size(); ++j) {
                hidden[i] += projection[j] * weights1[i][j];
            }
            hidden[i] += bias1[i];
            hidden[i] = std::max(0.0, hidden[i]); // ReLU
        }

        // Second layer
        std::vector<double> output(projection_dim_, 0.0);
        for (int i = 0; i < projection_dim_; ++i) {
            for (size_t j = 0; j < hidden.size(); ++j) {
                output[i] += hidden[j] * weights2[i][j];
            }
            output[i] += bias2[i];
        }

        return output;
    }

    // Compute negative cosine similarity
    double negative_cosine_similarity(const std::vector<double>& p, const std::vector<double>& z) {
        // Normalize vectors
        auto p_norm = l2_normalize(p);
        auto z_norm = l2_normalize(z);

        // Compute cosine similarity
        double dot = 0.0;
        for (size_t i = 0; i < p_norm.size(); ++i) {
            dot += p_norm[i] * z_norm[i];
        }

        return -dot; // Negative for minimization
    }

    // Compute SimSiam loss (symmetric)
    double compute_loss(const std::vector<std::vector<double>>& p1,
                       const std::vector<std::vector<double>>& z2,
                       const std::vector<std::vector<double>>& p2,
                       const std::vector<std::vector<double>>& z1) {
        size_t batch_size = p1.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            // Stop gradient on z (target)
            double loss1 = negative_cosine_similarity(p1[i], z2[i]);
            double loss2 = negative_cosine_similarity(p2[i], z1[i]);
            total_loss += (loss1 + loss2) / 2.0;
        }

        return total_loss / batch_size;
    }

    // Compute loss with stop gradient explicitly
    double compute_loss_with_stop_grad(const std::vector<std::vector<double>>& predictions,
                                       const std::vector<std::vector<double>>& targets) {
        size_t batch_size = predictions.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            // Normalize prediction
            auto pred_norm = l2_normalize(predictions[i]);

            // Normalize target (with stop gradient)
            auto target_norm = l2_normalize(targets[i]);

            // Compute negative cosine similarity
            double dot = 0.0;
            for (size_t j = 0; j < pred_norm.size(); ++j) {
                dot += pred_norm[j] * target_norm[j];
            }

            total_loss += -dot;
        }

        return total_loss / batch_size;
    }

private:
    std::vector<double> l2_normalize(const std::vector<double>& vec) {
        double norm = 0.0;
        for (double val : vec) {
            norm += val * val;
        }
        norm = std::sqrt(norm);

        std::vector<double> normalized(vec.size());
        for (size_t i = 0; i < vec.size(); ++i) {
            normalized[i] = vec[i] / (norm + 1e-8);
        }

        return normalized;
    }
};

} // namespace contrastive
} // namespace hala

#endif // HALA_CONTRASTIVE_SIMSIAM_HPP
