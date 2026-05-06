#ifndef HALA_CONTRASTIVE_MOCO_HPP
#define HALA_CONTRASTIVE_MOCO_HPP

#include <vector>
#include <deque>
#include <cmath>
#include <memory>
#include "contrastive_loss.hpp"

namespace hala {
namespace contrastive {

// MoCo: Momentum Contrast
class MoCo {
private:
    int queue_size_;
    double momentum_;
    double temperature_;
    std::deque<std::vector<double>> memory_queue_;
    std::unique_ptr<InfoNCELoss> loss_fn_;

public:
    MoCo(int queue_size = 65536, double momentum = 0.999, double temperature = 0.07)
        : queue_size_(queue_size), momentum_(momentum), temperature_(temperature) {
        loss_fn_ = std::make_unique<InfoNCELoss>(temperature);
    }

    // Update momentum encoder
    void update_momentum_encoder(std::vector<std::vector<double>>& momentum_params,
                                 const std::vector<std::vector<double>>& query_params) {
        for (size_t i = 0; i < momentum_params.size(); ++i) {
            for (size_t j = 0; j < momentum_params[i].size(); ++j) {
                momentum_params[i][j] = momentum_ * momentum_params[i][j] +
                                       (1.0 - momentum_) * query_params[i][j];
            }
        }
    }

    // Enqueue keys to memory bank
    void enqueue(const std::vector<std::vector<double>>& keys) {
        for (const auto& key : keys) {
            if (memory_queue_.size() >= static_cast<size_t>(queue_size_)) {
                memory_queue_.pop_front();
            }
            memory_queue_.push_back(key);
        }
    }

    // Dequeue oldest keys
    void dequeue(int num_keys) {
        for (int i = 0; i < num_keys && !memory_queue_.empty(); ++i) {
            memory_queue_.pop_front();
        }
    }

    // Compute contrastive loss with memory queue
    double compute_loss(const std::vector<std::vector<double>>& queries,
                       const std::vector<std::vector<double>>& keys) {
        size_t batch_size = queries.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            // Positive pair
            double pos_sim = dot_product(queries[i], keys[i]) / temperature_;

            // Negative pairs from queue
            double neg_sum = 0.0;
            for (const auto& neg_key : memory_queue_) {
                double neg_sim = dot_product(queries[i], neg_key) / temperature_;
                neg_sum += std::exp(neg_sim);
            }

            total_loss += -pos_sim + std::log(std::exp(pos_sim) + neg_sum);
        }

        return total_loss / batch_size;
    }

    // Get queue size
    size_t get_queue_size() const {
        return memory_queue_.size();
    }

    // Clear queue
    void clear_queue() {
        memory_queue_.clear();
    }

private:
    double dot_product(const std::vector<double>& a, const std::vector<double>& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            sum += a[i] * b[i];
        }
        return sum;
    }
};

// MoCo v2: Improved version with MLP projection head
class MoCoV2 : public MoCo {
private:
    int projection_dim_;

public:
    MoCoV2(int queue_size = 65536, double momentum = 0.999,
           double temperature = 0.2, int projection_dim = 128)
        : MoCo(queue_size, momentum, temperature), projection_dim_(projection_dim) {}

    // MLP projection head
    std::vector<double> mlp_projection(const std::vector<double>& embedding,
                                      const std::vector<std::vector<double>>& weights1,
                                      const std::vector<std::vector<double>>& weights2) {
        // First layer with ReLU
        std::vector<double> hidden(weights1.size(), 0.0);
        for (size_t i = 0; i < weights1.size(); ++i) {
            for (size_t j = 0; j < embedding.size(); ++j) {
                hidden[i] += embedding[j] * weights1[i][j];
            }
            hidden[i] = std::max(0.0, hidden[i]); // ReLU
        }

        // Second layer
        std::vector<double> output(projection_dim_, 0.0);
        for (int i = 0; i < projection_dim_; ++i) {
            for (size_t j = 0; j < hidden.size(); ++j) {
                output[i] += hidden[j] * weights2[i][j];
            }
        }

        return output;
    }
};

// MoCo v3: Vision Transformer version
class MoCoV3 {
private:
    double momentum_;
    double temperature_;
    int projection_dim_;

public:
    MoCoV3(double momentum = 0.99, double temperature = 0.2, int projection_dim = 256)
        : momentum_(momentum), temperature_(temperature), projection_dim_(projection_dim) {}

    // Symmetric loss (both directions)
    double compute_symmetric_loss(const std::vector<std::vector<double>>& q1,
                                  const std::vector<std::vector<double>>& k2,
                                  const std::vector<std::vector<double>>& q2,
                                  const std::vector<std::vector<double>>& k1) {
        double loss1 = compute_directional_loss(q1, k2);
        double loss2 = compute_directional_loss(q2, k1);
        return (loss1 + loss2) / 2.0;
    }

private:
    double compute_directional_loss(const std::vector<std::vector<double>>& queries,
                                   const std::vector<std::vector<double>>& keys) {
        size_t batch_size = queries.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            double pos_sim = cosine_similarity(queries[i], keys[i]) / temperature_;

            double neg_sum = 0.0;
            for (size_t j = 0; j < batch_size; ++j) {
                if (i != j) {
                    double neg_sim = cosine_similarity(queries[i], keys[j]) / temperature_;
                    neg_sum += std::exp(neg_sim);
                }
            }

            total_loss += -pos_sim + std::log(std::exp(pos_sim) + neg_sum);
        }

        return total_loss / batch_size;
    }

    double cosine_similarity(const std::vector<double>& a, const std::vector<double>& b) {
        double dot = 0.0, norm_a = 0.0, norm_b = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            dot += a[i] * b[i];
            norm_a += a[i] * a[i];
            norm_b += b[i] * b[i];
        }
        return dot / (std::sqrt(norm_a) * std::sqrt(norm_b) + 1e-8);
    }
};

} // namespace contrastive
} // namespace hala

#endif // HALA_CONTRASTIVE_MOCO_HPP
