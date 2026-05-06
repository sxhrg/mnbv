#include "feature_importance.h"
#include <algorithm>
#include <numeric>
#include <random>
#include <cmath>
#include <sstream>
#include <iomanip>

namespace hala {
namespace interpretability {

// FeatureImportance实现
std::vector<size_t> FeatureImportance::get_sorted_indices(bool descending) const {
    std::vector<size_t> indices(importance_scores.size());
    std::iota(indices.begin(), indices.end(), 0);

    std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
        return descending ? importance_scores[a] > importance_scores[b]
                         : importance_scores[a] < importance_scores[b];
    });

    return indices;
}

void FeatureImportance::normalize() {
    double sum = std::accumulate(importance_scores.begin(), importance_scores.end(), 0.0);
    if (sum > 0) {
        for (auto& score : importance_scores) {
            score /= sum;
        }
    }
}

std::string FeatureImportance::to_json() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "{\n";
    oss << "  \"method\": \"" << method << "\",\n";
    oss << "  \"features\": [\n";

    for (size_t i = 0; i < feature_names.size(); ++i) {
        oss << "    {\n";
        oss << "      \"name\": \"" << feature_names[i] << "\",\n";
        oss << "      \"importance\": " << importance_scores[i];
        if (i < std_deviations.size()) {
            oss << ",\n      \"std\": " << std_deviations[i];
        }
        oss << "\n    }";
        if (i < feature_names.size() - 1) oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}";
    return oss.str();
}

// PermutationImportance实现
PermutationImportance::PermutationImportance(int n_repeats, int random_state)
    : n_repeats_(n_repeats), random_state_(random_state) {}

FeatureImportance PermutationImportance::compute(
    const std::vector<std::vector<double>>& X,
    const std::vector<double>& y,
    std::function<double(const std::vector<std::vector<double>>&,
                        const std::vector<double>&)> score_func,
    const std::vector<std::string>& feature_names) {

    FeatureImportance result;
    result.method = "permutation_importance";

    size_t n_features = X[0].size();

    // 生成特征名称
    if (feature_names.empty()) {
        for (size_t i = 0; i < n_features; ++i) {
            result.feature_names.push_back("feature_" + std::to_string(i));
        }
    } else {
        result.feature_names = feature_names;
    }

    // 计算基准分数
    double baseline_score = score_func(X, y);

    // 对每个特征计算重要性
    result.importance_scores.resize(n_features);
    result.std_deviations.resize(n_features);

    for (size_t feat_idx = 0; feat_idx < n_features; ++feat_idx) {
        std::vector<double> scores;

        for (int repeat = 0; repeat < n_repeats_; ++repeat) {
            // 复制数据
            auto X_permuted = X;

            // 打乱特征
            shuffle_feature(X_permuted, feat_idx);

            // 计算分数
            double score = score_func(X_permuted, y);
            scores.push_back(baseline_score - score);
        }

        // 计算均值和标准差
        double mean = std::accumulate(scores.begin(), scores.end(), 0.0) / scores.size();
        double sq_sum = std::inner_product(scores.begin(), scores.end(), scores.begin(), 0.0);
        double std = std::sqrt(sq_sum / scores.size() - mean * mean);

        result.importance_scores[feat_idx] = mean;
        result.std_deviations[feat_idx] = std;
    }

    return result;
}

void PermutationImportance::shuffle_feature(std::vector<std::vector<double>>& X, size_t feature_idx) {
    std::mt19937 rng(random_state_);

    // 提取特征列
    std::vector<double> feature_col;
    for (const auto& row : X) {
        feature_col.push_back(row[feature_idx]);
    }

    // 打乱
    std::shuffle(feature_col.begin(), feature_col.end(), rng);

    // 放回
    for (size_t i = 0; i < X.size(); ++i) {
        X[i][feature_idx] = feature_col[i];
    }
}

// SHAPExplainer实现
SHAPExplainer::SHAPExplainer(ExplainerType type)
    : type_(type), n_samples_(100), l1_reg_(0.0) {}

std::vector<std::vector<double>> SHAPExplainer::compute_shap_values(
    const std::vector<std::vector<double>>& X,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
    const std::vector<std::vector<double>>& background_data) {

    std::vector<std::vector<double>> shap_values;

    for (const auto& x : X) {
        auto shap_val = kernel_shap(x, model_predict, background_data);
        shap_values.push_back(shap_val);
    }

    return shap_values;
}

FeatureImportance SHAPExplainer::compute_global_importance(
    const std::vector<std::vector<double>>& shap_values,
    const std::vector<std::string>& feature_names) {

    FeatureImportance result;
    result.method = "shap";

    size_t n_features = shap_values[0].size();

    // 生成特征名称
    if (feature_names.empty()) {
        for (size_t i = 0; i < n_features; ++i) {
            result.feature_names.push_back("feature_" + std::to_string(i));
        }
    } else {
        result.feature_names = feature_names;
    }

    // 计算平均绝对SHAP值
    result.importance_scores.resize(n_features, 0.0);

    for (const auto& shap_val : shap_values) {
        for (size_t i = 0; i < n_features; ++i) {
            result.importance_scores[i] += std::abs(shap_val[i]);
        }
    }

    for (auto& score : result.importance_scores) {
        score /= shap_values.size();
    }

    return result;
}

std::vector<double> SHAPExplainer::kernel_shap(
    const std::vector<double>& x,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
    const std::vector<std::vector<double>>& background_data) {

    size_t M = x.size();
    std::vector<double> shap_values(M, 0.0);

    // 使用背景数据的均值作为基准
    std::vector<double> baseline(M, 0.0);
    if (!background_data.empty()) {
        for (const auto& bg : background_data) {
            for (size_t i = 0; i < M; ++i) {
                baseline[i] += bg[i];
            }
        }
        for (size_t i = 0; i < M; ++i) {
            baseline[i] /= background_data.size();
        }
    }

    // 生成联盟样本
    std::mt19937 rng(42);
    std::uniform_real_distribution<> dist(0.0, 1.0);

    std::vector<std::vector<double>> samples;
    std::vector<double> weights;

    for (int i = 0; i < n_samples_; ++i) {
        std::vector<double> sample(M);
        int s = 0;

        for (size_t j = 0; j < M; ++j) {
            if (dist(rng) < 0.5) {
                sample[j] = x[j];
                s++;
            } else {
                sample[j] = baseline[j];
            }
        }

        samples.push_back(sample);
        weights.push_back(shapley_kernel(M, s));
    }

    // 获取模型预测
    auto predictions = model_predict(samples);

    // 使用加权线性回归估计SHAP值
    // 简化实现：使用平均贡献
    for (size_t feat = 0; feat < M; ++feat) {
        double with_feat = 0.0, without_feat = 0.0;
        double w_with = 0.0, w_without = 0.0;

        for (size_t i = 0; i < samples.size(); ++i) {
            if (std::abs(samples[i][feat] - x[feat]) < 1e-9) {
                with_feat += predictions[i] * weights[i];
                w_with += weights[i];
            } else {
                without_feat += predictions[i] * weights[i];
                w_without += weights[i];
            }
        }

        if (w_with > 0 && w_without > 0) {
            shap_values[feat] = (with_feat / w_with) - (without_feat / w_without);
        }
    }

    return shap_values;
}

double SHAPExplainer::shapley_kernel(int M, int s) {
    if (s == 0 || s == M) {
        return 1e10;  // 大权重
    }

    // Shapley核权重
    double weight = (M - 1.0) / (s * (M - s));
    return weight;
}

// LIMEExplainer实现
LIMEExplainer::LIMEExplainer(int n_samples, double kernel_width)
    : n_samples_(n_samples), kernel_width_(kernel_width) {}

std::map<std::string, double> LIMEExplainer::explain_instance(
    const std::vector<double>& x,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
    const std::vector<std::string>& feature_names,
    int num_features) {

    // 生成邻域样本
    auto neighborhood = generate_neighborhood(x, n_samples_);

    // 计算权重
    auto weights = compute_weights(neighborhood, x);

    // 获取模型预测
    auto predictions = model_predict(neighborhood);

    // 拟合线性模型
    auto coefficients = fit_linear_model(neighborhood, predictions, weights);

    // 选择最重要的特征
    std::vector<std::pair<size_t, double>> feat_importance;
    for (size_t i = 0; i < coefficients.size(); ++i) {
        feat_importance.push_back({i, std::abs(coefficients[i])});
    }

    std::sort(feat_importance.begin(), feat_importance.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    // 构建结果
    std::map<std::string, double> result;
    for (int i = 0; i < std::min(num_features, (int)feat_importance.size()); ++i) {
        size_t idx = feat_importance[i].first;
        std::string name = idx < feature_names.size() ?
                          feature_names[idx] : "feature_" + std::to_string(idx);
        result[name] = coefficients[idx];
    }

    return result;
}

std::vector<std::map<std::string, double>> LIMEExplainer::explain_instances(
    const std::vector<std::vector<double>>& X,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
    const std::vector<std::string>& feature_names,
    int num_features) {

    std::vector<std::map<std::string, double>> results;
    for (const auto& x : X) {
        results.push_back(explain_instance(x, model_predict, feature_names, num_features));
    }
    return results;
}

std::vector<std::vector<double>> LIMEExplainer::generate_neighborhood(
    const std::vector<double>& x,
    int n_samples) {

    std::vector<std::vector<double>> neighborhood;
    std::mt19937 rng(42);
    std::normal_distribution<> dist(0.0, 1.0);

    for (int i = 0; i < n_samples; ++i) {
        std::vector<double> sample = x;
        for (auto& val : sample) {
            val += dist(rng) * 0.1;  // 添加噪声
        }
        neighborhood.push_back(sample);
    }

    return neighborhood;
}

std::vector<double> LIMEExplainer::compute_weights(
    const std::vector<std::vector<double>>& neighborhood,
    const std::vector<double>& x) {

    std::vector<double> weights;

    for (const auto& sample : neighborhood) {
        // 计算欧氏距离
        double dist = 0.0;
        for (size_t i = 0; i < x.size(); ++i) {
            double diff = sample[i] - x[i];
            dist += diff * diff;
        }
        dist = std::sqrt(dist);

        // 指数核
        double weight = std::exp(-dist * dist / (kernel_width_ * kernel_width_));
        weights.push_back(weight);
    }

    return weights;
}

std::vector<double> LIMEExplainer::fit_linear_model(
    const std::vector<std::vector<double>>& X,
    const std::vector<double>& y,
    const std::vector<double>& weights) {

    size_t n = X.size();
    size_t m = X[0].size();

    // 加权最小二乘法
    std::vector<std::vector<double>> XtWX(m, std::vector<double>(m, 0.0));
    std::vector<double> XtWy(m, 0.0);

    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < m; ++j) {
            XtWy[j] += weights[i] * X[i][j] * y[i];
            for (size_t k = 0; k < m; ++k) {
                XtWX[j][k] += weights[i] * X[i][j] * X[i][k];
            }
        }
    }

    // 简化求解（实际应使用更稳健的方法）
    std::vector<double> coefficients(m, 0.0);
    for (size_t i = 0; i < m; ++i) {
        if (XtWX[i][i] > 1e-10) {
            coefficients[i] = XtWy[i] / XtWX[i][i];
        }
    }

    return coefficients;
}

// IntegratedGradients实现
IntegratedGradients::IntegratedGradients(int n_steps)
    : n_steps_(n_steps) {}

std::vector<double> IntegratedGradients::compute(
    const std::vector<double>& x,
    std::function<double(const std::vector<double>&)> model_predict,
    std::function<std::vector<double>(const std::vector<double>&)> gradient_func,
    const std::vector<double>& baseline) {

    // 使用零向量作为基准
    std::vector<double> base = baseline.empty() ?
                               std::vector<double>(x.size(), 0.0) : baseline;

    // 生成插值路径
    auto path = generate_interpolation_path(x, base, n_steps_);

    // 计算路径上的梯度
    std::vector<double> integrated_grads(x.size(), 0.0);

    for (const auto& point : path) {
        auto grads = gradient_func(point);
        for (size_t i = 0; i < grads.size(); ++i) {
            integrated_grads[i] += grads[i];
        }
    }

    // 平均并乘以(x - baseline)
    for (size_t i = 0; i < integrated_grads.size(); ++i) {
        integrated_grads[i] = (x[i] - base[i]) * integrated_grads[i] / n_steps_;
    }

    return integrated_grads;
}

std::vector<std::vector<double>> IntegratedGradients::compute_batch(
    const std::vector<std::vector<double>>& X,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
    std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func,
    const std::vector<double>& baseline) {

    std::vector<std::vector<double>> results;

    // 简化实现：逐个处理
    // 实际应批量处理以提高效率
    for (const auto& x : X) {
        auto single_grad_func = [&](const std::vector<double>& point) {
            std::vector<std::vector<double>> batch = {point};
            auto grads = gradient_func(batch);
            return grads[0];
        };

        auto single_pred_func = [&](const std::vector<double>& point) {
            std::vector<std::vector<double>> batch = {point};
            auto preds = model_predict(batch);
            return preds[0];
        };

        results.push_back(compute(x, single_pred_func, single_grad_func, baseline));
    }

    return results;
}

std::vector<std::vector<double>> IntegratedGradients::generate_interpolation_path(
    const std::vector<double>& x,
    const std::vector<double>& baseline,
    int n_steps) {

    std::vector<std::vector<double>> path;

    for (int step = 0; step <= n_steps; ++step) {
        double alpha = static_cast<double>(step) / n_steps;
        std::vector<double> point(x.size());

        for (size_t i = 0; i < x.size(); ++i) {
            point[i] = baseline[i] + alpha * (x[i] - baseline[i]);
        }

        path.push_back(point);
    }

    return path;
}

// AttentionVisualizer实现
AttentionVisualizer::AttentionWeights AttentionVisualizer::extract_attention(
    const std::vector<std::vector<double>>& attention_matrices,
    const std::vector<std::string>& tokens) {

    AttentionWeights result;
    result.tokens = tokens;
    result.weights = attention_matrices;
    result.num_heads = attention_matrices.size();
    result.num_layers = 1;  // 简化

    return result;
}

AttentionVisualizer::AttentionStats AttentionVisualizer::compute_statistics(
    const AttentionWeights& attention) {

    AttentionStats stats;

    // 计算每个头的熵
    for (const auto& head_weights : attention.weights) {
        double entropy = 0.0;
        for (const auto& weight : head_weights) {
            if (weight > 1e-10) {
                entropy -= weight * std::log(weight);
            }
        }
        stats.head_entropy.push_back(entropy);
    }

    // 计算token重要性（接收的平均注意力）
    size_t seq_len = attention.tokens.size();
    stats.token_importance.resize(seq_len, 0.0);

    for (const auto& head_weights : attention.weights) {
        for (size_t i = 0; i < std::min(seq_len, head_weights.size()); ++i) {
            stats.token_importance[i] += head_weights[i];
        }
    }

    for (auto& imp : stats.token_importance) {
        imp /= attention.weights.size();
    }

    // 计算平均注意力距离
    stats.avg_attention_distance = 0.0;

    return stats;
}

std::string AttentionVisualizer::generate_heatmap_json(
    const AttentionWeights& attention,
    int layer_idx,
    int head_idx) {

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\n";
    oss << "  \"tokens\": [";

    for (size_t i = 0; i < attention.tokens.size(); ++i) {
        oss << "\"" << attention.tokens[i] << "\"";
        if (i < attention.tokens.size() - 1) oss << ", ";
    }

    oss << "],\n";
    oss << "  \"weights\": [\n";

    if (head_idx < attention.weights.size()) {
        const auto& weights = attention.weights[head_idx];
        for (size_t i = 0; i < weights.size(); ++i) {
            oss << "    " << weights[i];
            if (i < weights.size() - 1) oss << ",";
            oss << "\n";
        }
    }

    oss << "  ]\n";
    oss << "}";

    return oss.str();
}

std::vector<std::vector<double>> AttentionVisualizer::aggregate_heads(
    const AttentionWeights& attention,
    const std::string& method) {

    if (attention.weights.empty()) {
        return {};
    }

    size_t seq_len = attention.weights[0].size();
    std::vector<std::vector<double>> aggregated(seq_len, std::vector<double>(seq_len, 0.0));

    // 简化：假设是方阵
    for (const auto& head : attention.weights) {
        for (size_t i = 0; i < std::min(seq_len, head.size()); ++i) {
            if (method == "mean") {
                aggregated[i][i] += head[i];
            } else if (method == "max") {
                aggregated[i][i] = std::max(aggregated[i][i], head[i]);
            }
        }
    }

    if (method == "mean") {
        for (auto& row : aggregated) {
            for (auto& val : row) {
                val /= attention.weights.size();
            }
        }
    }

    return aggregated;
}

} // namespace interpretability
} // namespace hala
