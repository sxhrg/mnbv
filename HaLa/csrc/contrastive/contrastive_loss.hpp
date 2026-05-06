#ifndef HALA_CONTRASTIVE_LOSS_HPP
#define HALA_CONTRASTIVE_LOSS_HPP

#include <vector>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <numeric>

namespace hala {
namespace contrastive {

// NT-Xent Loss (Normalized Temperature-scaled Cross Entropy)
class NTXentLoss {
private:
    double temperature_;
    bool use_cosine_similarity_;

public:
    NTXentLoss(double temperature = 0.5, bool use_cosine_similarity = true)
        : temperature_(temperature), use_cosine_similarity_(use_cosine_similarity) {}

    // Compute loss for a batch of embeddings
    double compute(const std::vector<std::vector<double>>& embeddings_i,
                   const std::vector<std::vector<double>>& embeddings_j) {
        size_t batch_size = embeddings_i.size();
        if (batch_size != embeddings_j.size()) {
            throw std::invalid_argument("Batch sizes must match");
        }

        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            // Positive pair similarity
            double pos_sim = similarity(embeddings_i[i], embeddings_j[i]) / temperature_;

            // Compute denominator (all pairs except self)
            double denominator = 0.0;
            for (size_t k = 0; k < batch_size; ++k) {
                if (k != i) {
                    double neg_sim_i = similarity(embeddings_i[i], embeddings_i[k]) / temperature_;
                    double neg_sim_j = similarity(embeddings_i[i], embeddings_j[k]) / temperature_;
                    denominator += std::exp(neg_sim_i) + std::exp(neg_sim_j);
                }
            }
            denominator += std::exp(pos_sim);

            total_loss += -pos_sim + std::log(denominator);
        }

        return total_loss / batch_size;
    }

private:
    double similarity(const std::vector<double>& a, const std::vector<double>& b) {
        if (use_cosine_similarity_) {
            return cosine_similarity(a, b);
        } else {
            return dot_product(a, b);
        }
    }

    double cosine_similarity(const std::vector<double>& a, const std::vector<double>& b) {
        double dot = dot_product(a, b);
        double norm_a = l2_norm(a);
        double norm_b = l2_norm(b);
        return dot / (norm_a * norm_b + 1e-8);
    }

    double dot_product(const std::vector<double>& a, const std::vector<double>& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            sum += a[i] * b[i];
        }
        return sum;
    }

    double l2_norm(const std::vector<double>& v) {
        double sum = 0.0;
        for (double val : v) {
            sum += val * val;
        }
        return std::sqrt(sum);
    }
};

// InfoNCE Loss
class InfoNCELoss {
private:
    double temperature_;

public:
    InfoNCELoss(double temperature = 0.07) : temperature_(temperature) {}

    double compute(const std::vector<std::vector<double>>& query,
                   const std::vector<std::vector<double>>& positive,
                   const std::vector<std::vector<std::vector<double>>>& negatives) {
        size_t batch_size = query.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            double pos_score = dot_product(query[i], positive[i]) / temperature_;

            double neg_sum = 0.0;
            for (const auto& neg : negatives[i]) {
                double neg_score = dot_product(query[i], neg) / temperature_;
                neg_sum += std::exp(neg_score);
            }

            total_loss += -pos_score + std::log(std::exp(pos_score) + neg_sum);
        }

        return total_loss / batch_size;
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

// Triplet Loss
class TripletLoss {
private:
    double margin_;
    std::string distance_metric_;

public:
    TripletLoss(double margin = 1.0, const std::string& distance_metric = "euclidean")
        : margin_(margin), distance_metric_(distance_metric) {}

    double compute(const std::vector<std::vector<double>>& anchor,
                   const std::vector<std::vector<double>>& positive,
                   const std::vector<std::vector<double>>& negative) {
        size_t batch_size = anchor.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            double pos_dist = distance(anchor[i], positive[i]);
            double neg_dist = distance(anchor[i], negative[i]);
            double loss = std::max(0.0, pos_dist - neg_dist + margin_);
            total_loss += loss;
        }

        return total_loss / batch_size;
    }

private:
    double distance(const std::vector<double>& a, const std::vector<double>& b) {
        if (distance_metric_ == "euclidean") {
            return euclidean_distance(a, b);
        } else if (distance_metric_ == "cosine") {
            return 1.0 - cosine_similarity(a, b);
        }
        return euclidean_distance(a, b);
    }

    double euclidean_distance(const std::vector<double>& a, const std::vector<double>& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            double diff = a[i] - b[i];
            sum += diff * diff;
        }
        return std::sqrt(sum);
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

// N-pair Loss
class NPairLoss {
private:
    double temperature_;

public:
    NPairLoss(double temperature = 0.1) : temperature_(temperature) {}

    double compute(const std::vector<std::vector<double>>& anchor,
                   const std::vector<std::vector<double>>& positive,
                   const std::vector<std::vector<std::vector<double>>>& negatives) {
        size_t batch_size = anchor.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            double pos_sim = dot_product(anchor[i], positive[i]) / temperature_;

            double neg_sum = 0.0;
            for (const auto& neg : negatives[i]) {
                double neg_sim = dot_product(anchor[i], neg) / temperature_;
                neg_sum += std::exp(neg_sim);
            }

            total_loss += std::log(1.0 + neg_sum / std::exp(pos_sim));
        }

        return total_loss / batch_size;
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

// Supervised Contrastive Loss
class SupervisedContrastiveLoss {
private:
    double temperature_;

public:
    SupervisedContrastiveLoss(double temperature = 0.07) : temperature_(temperature) {}

    double compute(const std::vector<std::vector<double>>& embeddings,
                   const std::vector<int>& labels) {
        size_t batch_size = embeddings.size();
        double total_loss = 0.0;
        int count = 0;

        for (size_t i = 0; i < batch_size; ++i) {
            std::vector<size_t> positive_indices;
            for (size_t j = 0; j < batch_size; ++j) {
                if (i != j && labels[i] == labels[j]) {
                    positive_indices.push_back(j);
                }
            }

            if (positive_indices.empty()) continue;

            for (size_t pos_idx : positive_indices) {
                double pos_sim = cosine_similarity(embeddings[i], embeddings[pos_idx]) / temperature_;

                double denominator = 0.0;
                for (size_t k = 0; k < batch_size; ++k) {
                    if (k != i) {
                        double sim = cosine_similarity(embeddings[i], embeddings[k]) / temperature_;
                        denominator += std::exp(sim);
                    }
                }

                total_loss += -pos_sim + std::log(denominator);
                count++;
            }
        }

        return count > 0 ? total_loss / count : 0.0;
    }

private:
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

#endif // HALA_CONTRASTIVE_LOSS_HPP
