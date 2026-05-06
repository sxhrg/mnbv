#ifndef HALA_CONTRASTIVE_MULTIMODAL_HPP
#define HALA_CONTRASTIVE_MULTIMODAL_HPP

#include <vector>
#include <cmath>
#include <string>
#include <algorithm>
#include "contrastive_loss.hpp"

namespace hala {
namespace contrastive {

// CLIP-style Multimodal Contrastive Learning
class MultimodalContrastive {
private:
    double temperature_;
    int image_dim_;
    int text_dim_;
    int projection_dim_;

public:
    MultimodalContrastive(double temperature = 0.07,
                         int image_dim = 2048,
                         int text_dim = 512,
                         int projection_dim = 512)
        : temperature_(temperature),
          image_dim_(image_dim),
          text_dim_(text_dim),
          projection_dim_(projection_dim) {}

    // Project image embeddings
    std::vector<double> project_image(const std::vector<double>& image_embedding,
                                     const std::vector<std::vector<double>>& projection_matrix) {
        std::vector<double> projected(projection_dim_, 0.0);
        for (int i = 0; i < projection_dim_; ++i) {
            for (int j = 0; j < image_dim_; ++j) {
                projected[i] += image_embedding[j] * projection_matrix[i][j];
            }
        }
        return l2_normalize(projected);
    }

    // Project text embeddings
    std::vector<double> project_text(const std::vector<double>& text_embedding,
                                    const std::vector<std::vector<double>>& projection_matrix) {
        std::vector<double> projected(projection_dim_, 0.0);
        for (int i = 0; i < projection_dim_; ++i) {
            for (int j = 0; j < text_dim_; ++j) {
                projected[i] += text_embedding[j] * projection_matrix[i][j];
            }
        }
        return l2_normalize(projected);
    }

    // Compute CLIP loss (symmetric)
    double compute_clip_loss(const std::vector<std::vector<double>>& image_features,
                            const std::vector<std::vector<double>>& text_features) {
        size_t batch_size = image_features.size();

        // Compute similarity matrix
        std::vector<std::vector<double>> logits(batch_size, std::vector<double>(batch_size));
        for (size_t i = 0; i < batch_size; ++i) {
            for (size_t j = 0; j < batch_size; ++j) {
                logits[i][j] = cosine_similarity(image_features[i], text_features[j]) / temperature_;
            }
        }

        // Image-to-text loss
        double i2t_loss = 0.0;
        for (size_t i = 0; i < batch_size; ++i) {
            double pos_logit = logits[i][i];
            double log_sum_exp = 0.0;
            for (size_t j = 0; j < batch_size; ++j) {
                log_sum_exp += std::exp(logits[i][j]);
            }
            i2t_loss += -pos_logit + std::log(log_sum_exp);
        }

        // Text-to-image loss
        double t2i_loss = 0.0;
        for (size_t j = 0; j < batch_size; ++j) {
            double pos_logit = logits[j][j];
            double log_sum_exp = 0.0;
            for (size_t i = 0; i < batch_size; ++i) {
                log_sum_exp += std::exp(logits[i][j]);
            }
            t2i_loss += -pos_logit + std::log(log_sum_exp);
        }

        return (i2t_loss + t2i_loss) / (2.0 * batch_size);
    }

    // Compute retrieval metrics
    struct RetrievalMetrics {
        double recall_at_1;
        double recall_at_5;
        double recall_at_10;
        double mean_rank;
    };

    RetrievalMetrics compute_retrieval_metrics(
        const std::vector<std::vector<double>>& query_features,
        const std::vector<std::vector<double>>& gallery_features) {

        size_t num_queries = query_features.size();
        size_t num_gallery = gallery_features.size();

        std::vector<int> ranks;

        for (size_t i = 0; i < num_queries; ++i) {
            // Compute similarities
            std::vector<std::pair<double, size_t>> similarities;
            for (size_t j = 0; j < num_gallery; ++j) {
                double sim = cosine_similarity(query_features[i], gallery_features[j]);
                similarities.push_back({sim, j});
            }

            // Sort by similarity (descending)
            std::sort(similarities.begin(), similarities.end(),
                     std::greater<std::pair<double, size_t>>());

            // Find rank of correct match (assuming i-th query matches i-th gallery)
            int rank = 0;
            for (size_t j = 0; j < similarities.size(); ++j) {
                if (similarities[j].second == i) {
                    rank = j + 1;
                    break;
                }
            }
            ranks.push_back(rank);
        }

        // Compute metrics
        RetrievalMetrics metrics;
        int r1 = 0, r5 = 0, r10 = 0;
        double sum_rank = 0.0;

        for (int rank : ranks) {
            if (rank <= 1) r1++;
            if (rank <= 5) r5++;
            if (rank <= 10) r10++;
            sum_rank += rank;
        }

        metrics.recall_at_1 = static_cast<double>(r1) / num_queries;
        metrics.recall_at_5 = static_cast<double>(r5) / num_queries;
        metrics.recall_at_10 = static_cast<double>(r10) / num_queries;
        metrics.mean_rank = sum_rank / num_queries;

        return metrics;
    }

private:
    double cosine_similarity(const std::vector<double>& a, const std::vector<double>& b) {
        double dot = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            dot += a[i] * b[i];
        }
        return dot;
    }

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

// Video-Text Contrastive Learning
class VideoTextContrastive {
private:
    double temperature_;
    int num_frames_;

public:
    VideoTextContrastive(double temperature = 0.07, int num_frames = 8)
        : temperature_(temperature), num_frames_(num_frames) {}

    // Aggregate frame features (mean pooling)
    std::vector<double> aggregate_frames(const std::vector<std::vector<double>>& frame_features) {
        size_t dim = frame_features[0].size();
        std::vector<double> aggregated(dim, 0.0);

        for (const auto& frame : frame_features) {
            for (size_t i = 0; i < dim; ++i) {
                aggregated[i] += frame[i];
            }
        }

        for (size_t i = 0; i < dim; ++i) {
            aggregated[i] /= frame_features.size();
        }

        return aggregated;
    }

    // Temporal attention pooling
    std::vector<double> temporal_attention_pooling(
        const std::vector<std::vector<double>>& frame_features,
        const std::vector<double>& text_feature) {

        size_t num_frames = frame_features.size();
        size_t dim = frame_features[0].size();

        // Compute attention weights
        std::vector<double> attention_weights(num_frames);
        double sum_exp = 0.0;

        for (size_t i = 0; i < num_frames; ++i) {
            double score = 0.0;
            for (size_t j = 0; j < dim; ++j) {
                score += frame_features[i][j] * text_feature[j];
            }
            attention_weights[i] = std::exp(score / temperature_);
            sum_exp += attention_weights[i];
        }

        // Normalize attention weights
        for (size_t i = 0; i < num_frames; ++i) {
            attention_weights[i] /= sum_exp;
        }

        // Weighted sum
        std::vector<double> pooled(dim, 0.0);
        for (size_t i = 0; i < num_frames; ++i) {
            for (size_t j = 0; j < dim; ++j) {
                pooled[j] += attention_weights[i] * frame_features[i][j];
            }
        }

        return pooled;
    }
};

// Audio-Visual Contrastive Learning
class AudioVisualContrastive {
private:
    double temperature_;

public:
    AudioVisualContrastive(double temperature = 0.07) : temperature_(temperature) {}

    // Compute audio-visual contrastive loss
    double compute_loss(const std::vector<std::vector<double>>& audio_features,
                       const std::vector<std::vector<double>>& visual_features) {
        size_t batch_size = audio_features.size();
        double total_loss = 0.0;

        for (size_t i = 0; i < batch_size; ++i) {
            double pos_sim = cosine_similarity(audio_features[i], visual_features[i]) / temperature_;

            double neg_sum = 0.0;
            for (size_t j = 0; j < batch_size; ++j) {
                if (i != j) {
                    double neg_sim = cosine_similarity(audio_features[i], visual_features[j]) / temperature_;
                    neg_sum += std::exp(neg_sim);
                }
            }

            total_loss += -pos_sim + std::log(std::exp(pos_sim) + neg_sum);
        }

        return total_loss / batch_size;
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

#endif // HALA_CONTRASTIVE_MULTIMODAL_HPP
