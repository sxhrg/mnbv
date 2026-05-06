#ifndef HALA_CONTRASTIVE_BYOL_HPP
#define HALA_CONTRASTIVE_BYOL_HPP

#include <vector>
#include <cmath>
#include <algorithm>

namespace hala {
namespace contrastive {

// BYOL: Bootstrap Your Own Latent
class BYOL {
private:
    double momentum_;
    int projection_dim_;
    int prediction_dim_;

public:
    BYOL(double momentum = 0.996, int projection_dim = 256, int prediction_dim = 4096)
        : momentum_(momentum), projection_dim_(projection_dim), prediction_dim_(prediction_dim) {}

    // Update target network with exponential moving average
    void update_target_network(std::vector<std::vector<double>>& target_params,
                               const std::vector<std::vector<double>>& online_params) {
        for (size_t i = 0; i < target_params.size(); ++i) {
            for (size_t j = 0; j < target_params[i].size(); ++j) {
                target_params[i][j] = momentum_ * target_params[i][j] +
                                     (1.0 - momentum_) * online_params[i][j];
            }
        }
    }

    // Projector: MLP with hidden layer
    std::vector<double> projector(const std::vector<double>& embedding,
                                  const std::vector<std::vector<double>>& weights1,
                                  const std::vector<double>& bias1,
                                  const std::vector<std::vector<double>>& weights2,
                                  const std::vector<double>& bias2) {
        // First layer with BatchNorm and ReLU
        std::vector<double> hidden(weights1.size(), 0.0);
        for (size_t i = 0; i < weights1.size(); ++i) {
            for (size_t j = 0; j < embedding.size(); ++j) {
                hidden[i] += embedding[j] * weights1[i][j];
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

    // Predictor: MLP
    std::vector<double> predictor(const std::vector<double>& projection,
                                  const std::vector<std::vector<double>>& weights1,
                                  const std::vector<double>& bias1,
                                  const std::vector<std::vector<double>>& weights2,
                                  const std::vector<double>& bias2) {
        // First layer with ReLU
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

    // Compute BYOL loss (mean squared error with normalization)
    double compute_loss(const std::vector<std::vector<double>>& predictions,
                       const std::vector<std::vector<double>>& targets) {
        size_t batch_size = predictions.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            // Normalize predictions and targets
            auto norm_pred = l2_normalize(predictions[i]);
            auto norm_target = l2_normalize(targets[i]);

            // Compute mean squared error
            double mse = 0.0;
            for (size_t j = 0; j < norm_pred.size(); ++j) {
                double diff = norm_pred[j] - norm_target[j];
                mse += diff * diff;
            }

            total_loss += mse;
        }

        return total_loss / batch_size;
    }

    // Symmetric loss (both directions)
    double compute_symmetric_loss(const std::vector<std::vector<double>>& pred1,
                                  const std::vector<std::vector<double>>& target2,
                                  const std::vector<std::vector<double>>& pred2,
                                  const std::vector<std::vector<double>>& target1) {
        double loss1 = compute_loss(pred1, target2);
        double loss2 = compute_loss(pred2, target1);
        return (loss1 + loss2) / 2.0;
    }

    // Update momentum parameter (cosine schedule)
    void update_momentum(int current_step, int total_steps, double base_momentum = 0.996) {
        double cosine_decay = 0.5 * (1.0 + std::cos(M_PI * current_step / total_steps));
        momentum_ = 1.0 - (1.0 - base_momentum) * cosine_decay;
    }

    double get_momentum() const { return momentum_; }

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

#endif // HALA_CONTRASTIVE_BYOL_HPP
