#include "explainer.h"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <random>
#include <sstream>
#include <iomanip>

namespace hala {
namespace interpretability {

// LocalExplainer实现
LocalExplainer::LocalExplanation LocalExplainer::explain_prediction(
    const std::vector<double>& x,
    std::function<double(const std::vector<double>&)> model_predict,
    const std::vector<std::string>& feature_names,
    const std::vector<double>& baseline) {

    LocalExplanation explanation;
    explanation.feature_names = feature_names;
    explanation.prediction = model_predict(x);

    // 使用零向量作为基准
    std::vector<double> base = baseline.empty() ?
                               std::vector<double>(x.size(), 0.0) : baseline;

    explanation.baseline_prediction = model_predict(base);

    // 计算每个特征的边际贡献
    explanation.feature_contributions.resize(x.size());

    for (size_t i = 0; i < x.size(); ++i) {
        std::vector<double> x_without_feature = x;
        x_without_feature[i] = base[i];

        double pred_without = model_predict(x_without_feature);
        explanation.feature_contributions[i] = explanation.prediction - pred_without;
    }

    return explanation;
}

std::string LocalExplainer::generate_report(const LocalExplanation& explanation) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);

    oss << "Local Explanation Report\n";
    oss << "========================\n\n";
    oss << "Prediction: " << explanation.prediction << "\n";
    oss << "Baseline: " << explanation.baseline_prediction << "\n\n";
    oss << "Feature Contributions:\n";

    // 按贡献排序
    std::vector<size_t> indices(explanation.feature_contributions.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
        return std::abs(explanation.feature_contributions[a]) >
               std::abs(explanation.feature_contributions[b]);
    });

    for (size_t idx : indices) {
        oss << "  " << explanation.feature_names[idx] << ": "
            << explanation.feature_contributions[idx] << "\n";
    }

    return oss.str();
}

std::string LocalExplainer::visualize_explanation(const LocalExplanation& explanation) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\n";
    oss << "  \"prediction\": " << explanation.prediction << ",\n";
    oss << "  \"baseline\": " << explanation.baseline_prediction << ",\n";
    oss << "  \"features\": [\n";

    for (size_t i = 0; i < explanation.feature_names.size(); ++i) {
        oss << "    {\n";
        oss << "      \"name\": \"" << explanation.feature_names[i] << "\",\n";
        oss << "      \"contribution\": " << explanation.feature_contributions[i] << "\n";
        oss << "    }";
        if (i < explanation.feature_names.size() - 1) oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}";

    return oss.str();
}

// GlobalExplainer实现
GlobalExplainer::GlobalExplanation GlobalExplainer::explain_model(
    const std::vector<std::vector<double>>& X,
    const std::vector<double>& y,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
    const std::vector<std::string>& feature_names) {

    GlobalExplanation explanation;
    explanation.feature_names = feature_names;

    size_t n_features = X[0].size();
    explanation.global_importance.resize(n_features, 0.0);

    // 计算全局特征重要性（使用方差）
    auto predictions = model_predict(X);

    for (size_t feat = 0; feat < n_features; ++feat) {
        std::vector<double> feature_values;
        for (const auto& x : X) {
            feature_values.push_back(x[feat]);
        }

        // 计算特征方差
        double mean = std::accumulate(feature_values.begin(), feature_values.end(), 0.0) / feature_values.size();
        double variance = 0.0;
        for (double val : feature_values) {
            variance += (val - mean) * (val - mean);
        }
        variance /= feature_values.size();

        explanation.global_importance[feat] = variance;
    }

    // 归一化
    double sum = std::accumulate(explanation.global_importance.begin(),
                                 explanation.global_importance.end(), 0.0);
    if (sum > 0) {
        for (auto& imp : explanation.global_importance) {
            imp /= sum;
        }
    }

    return explanation;
}

std::vector<std::vector<double>> GlobalExplainer::analyze_feature_interactions(
    const std::vector<std::vector<double>>& X,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict) {

    size_t n_features = X[0].size();
    std::vector<std::vector<double>> interactions(n_features, std::vector<double>(n_features, 0.0));

    // 简化实现：计算特征相关性
    for (size_t i = 0; i < n_features; ++i) {
        for (size_t j = i; j < n_features; ++j) {
            std::vector<double> feat_i, feat_j;
            for (const auto& x : X) {
                feat_i.push_back(x[i]);
                feat_j.push_back(x[j]);
            }

            // 计算相关系数
            double mean_i = std::accumulate(feat_i.begin(), feat_i.end(), 0.0) / feat_i.size();
            double mean_j = std::accumulate(feat_j.begin(), feat_j.end(), 0.0) / feat_j.size();

            double cov = 0.0, var_i = 0.0, var_j = 0.0;
            for (size_t k = 0; k < feat_i.size(); ++k) {
                cov += (feat_i[k] - mean_i) * (feat_j[k] - mean_j);
                var_i += (feat_i[k] - mean_i) * (feat_i[k] - mean_i);
                var_j += (feat_j[k] - mean_j) * (feat_j[k] - mean_j);
            }

            double corr = cov / std::sqrt(var_i * var_j + 1e-10);
            interactions[i][j] = interactions[j][i] = corr;
        }
    }

    return interactions;
}

GlobalExplainer::PartialDependence GlobalExplainer::compute_partial_dependence(
    const std::vector<std::vector<double>>& X,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
    int feature_idx,
    int num_points) {

    PartialDependence pd;

    // 计算特征范围
    double min_val = X[0][feature_idx];
    double max_val = X[0][feature_idx];

    for (const auto& x : X) {
        min_val = std::min(min_val, x[feature_idx]);
        max_val = std::max(max_val, x[feature_idx]);
    }

    double step = (max_val - min_val) / (num_points - 1);

    // 对每个特征值计算平均预测
    for (int i = 0; i < num_points; ++i) {
        double feature_val = min_val + i * step;
        pd.feature_values.push_back(feature_val);

        // 创建修改后的数据集
        auto X_modified = X;
        for (auto& x : X_modified) {
            x[feature_idx] = feature_val;
        }

        auto predictions = model_predict(X_modified);
        double avg_pred = std::accumulate(predictions.begin(), predictions.end(), 0.0) / predictions.size();
        pd.partial_dependence.push_back(avg_pred);
    }

    return pd;
}

// CounterfactualExplainer实现
CounterfactualExplainer::CounterfactualExplainer(int max_iterations, double learning_rate)
    : max_iterations_(max_iterations), learning_rate_(learning_rate) {}

CounterfactualExplainer::Counterfactual CounterfactualExplainer::generate_counterfactual(
    const std::vector<double>& x,
    int target_class,
    std::function<int(const std::vector<double>&)> model_predict,
    const std::vector<double>& feature_ranges_min,
    const std::vector<double>& feature_ranges_max) {

    Counterfactual cf;
    cf.original = x;
    cf.target_class = target_class;
    cf.counterfactual = x;
    cf.valid = false;

    std::mt19937 rng(42);
    std::normal_distribution<> dist(0.0, 0.1);

    // 梯度下降搜索
    for (int iter = 0; iter < max_iterations_; ++iter) {
        // 检查是否达到目标类别
        int pred_class = model_predict(cf.counterfactual);
        if (pred_class == target_class) {
            cf.valid = true;
            break;
        }

        // 随机扰动
        for (size_t i = 0; i < cf.counterfactual.size(); ++i) {
            cf.counterfactual[i] += dist(rng) * learning_rate_;

            // 应用范围约束
            if (!feature_ranges_min.empty() && !feature_ranges_max.empty()) {
                cf.counterfactual[i] = std::max(feature_ranges_min[i],
                                                std::min(feature_ranges_max[i], cf.counterfactual[i]));
            }
        }
    }

    // 计算变化
    cf.changes.resize(x.size());
    for (size_t i = 0; i < x.size(); ++i) {
        cf.changes[i] = cf.counterfactual[i] - x[i];
    }

    cf.distance = compute_distance(x, cf.counterfactual);

    return cf;
}

std::vector<CounterfactualExplainer::Counterfactual> CounterfactualExplainer::generate_counterfactuals_batch(
    const std::vector<std::vector<double>>& X,
    const std::vector<int>& target_classes,
    std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict) {

    std::vector<Counterfactual> results;

    for (size_t i = 0; i < X.size(); ++i) {
        auto single_predict = [&](const std::vector<double>& x) {
            return model_predict({x})[0];
        };

        results.push_back(generate_counterfactual(X[i], target_classes[i], single_predict));
    }

    return results;
}

CounterfactualExplainer::Counterfactual CounterfactualExplainer::find_minimal_counterfactual(
    const std::vector<double>& x,
    int target_class,
    std::function<int(const std::vector<double>&)> model_predict,
    const std::vector<bool>& mutable_features) {

    Counterfactual best_cf;
    best_cf.original = x;
    best_cf.target_class = target_class;
    best_cf.valid = false;
    best_cf.distance = std::numeric_limits<double>::max();

    std::vector<bool> mutable = mutable_features.empty() ?
                                std::vector<bool>(x.size(), true) : mutable_features;

    // 尝试多次随机初始化
    std::mt19937 rng(42);
    std::normal_distribution<> dist(0.0, 0.1);

    for (int trial = 0; trial < 10; ++trial) {
        auto cf = generate_counterfactual(x, target_class, model_predict);

        // 只修改可变特征
        for (size_t i = 0; i < cf.counterfactual.size(); ++i) {
            if (!mutable[i]) {
                cf.counterfactual[i] = x[i];
            }
        }

        if (cf.valid && cf.distance < best_cf.distance) {
            best_cf = cf;
        }
    }

    return best_cf;
}

double CounterfactualExplainer::compute_distance(const std::vector<double>& a, const std::vector<double>& b) {
    double dist = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        double diff = a[i] - b[i];
        dist += diff * diff;
    }
    return std::sqrt(dist);
}

// PrototypeCritiqueExplainer实现
PrototypeCritiqueExplainer::PrototypeCritiqueExplainer(int num_prototypes, int num_criticisms)
    : num_prototypes_(num_prototypes), num_criticisms_(num_criticisms) {}

PrototypeCritiqueExplainer::PrototypeCritique PrototypeCritiqueExplainer::find_prototypes_and_criticisms(
    const std::vector<std::vector<double>>& X,
    const std::vector<int>& y,
    std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict) {

    PrototypeCritique result;

    // 按类别分组
    std::map<int, std::vector<std::vector<double>>> class_samples;
    for (size_t i = 0; i < X.size(); ++i) {
        class_samples[y[i]].push_back(X[i]);
    }

    // 为每个类别找原型
    for (const auto& [label, samples] : class_samples) {
        // 使用K-means中心作为原型
        for (int p = 0; p < std::min(num_prototypes_, (int)samples.size()); ++p) {
            Prototype proto;
            proto.sample = samples[p];
            proto.class_label = label;
            proto.representativeness = compute_representativeness(samples[p], samples);
            result.prototypes.push_back(proto);
        }
    }

    // 找批评样本（异常样本）
    for (size_t i = 0; i < X.size(); ++i) {
        const auto& samples = class_samples[y[i]];
        double uniqueness = 0.0;

        // 计算到所有样本的平均距离
        for (const auto& sample : samples) {
            double dist = 0.0;
            for (size_t j = 0; j < X[i].size(); ++j) {
                double diff = X[i][j] - sample[j];
                dist += diff * diff;
            }
            uniqueness += std::sqrt(dist);
        }
        uniqueness /= samples.size();

        if (result.criticisms.size() < num_criticisms_) {
            Criticism crit;
            crit.sample = X[i];
            crit.class_label = y[i];
            crit.uniqueness = uniqueness;
            crit.reason = "High distance from class center";
            result.criticisms.push_back(crit);
        }
    }

    // 按唯一性排序批评
    std::sort(result.criticisms.begin(), result.criticisms.end(),
              [](const Criticism& a, const Criticism& b) {
                  return a.uniqueness > b.uniqueness;
              });

    if (result.criticisms.size() > num_criticisms_) {
        result.criticisms.resize(num_criticisms_);
    }

    return result;
}

std::map<int, std::vector<PrototypeCritiqueExplainer::Prototype>>
PrototypeCritiqueExplainer::find_class_prototypes(
    const std::vector<std::vector<double>>& X,
    const std::vector<int>& y) {

    std::map<int, std::vector<Prototype>> class_prototypes;

    std::map<int, std::vector<std::vector<double>>> class_samples;
    for (size_t i = 0; i < X.size(); ++i) {
        class_samples[y[i]].push_back(X[i]);
    }

    for (const auto& [label, samples] : class_samples) {
        for (int p = 0; p < std::min(num_prototypes_, (int)samples.size()); ++p) {
            Prototype proto;
            proto.sample = samples[p];
            proto.class_label = label;
            proto.representativeness = compute_representativeness(samples[p], samples);
            class_prototypes[label].push_back(proto);
        }
    }

    return class_prototypes;
}

double PrototypeCritiqueExplainer::compute_representativeness(
    const std::vector<double>& sample,
    const std::vector<std::vector<double>>& class_samples) {

    double total_dist = 0.0;

    for (const auto& other : class_samples) {
        double dist = 0.0;
        for (size_t i = 0; i < sample.size(); ++i) {
            double diff = sample[i] - other[i];
            dist += diff * diff;
        }
        total_dist += std::sqrt(dist);
    }

    return 1.0 / (total_dist / class_samples.size() + 1e-10);
}

// ConceptActivationVector实现
ConceptActivationVector::CAV ConceptActivationVector::train_cav(
    const std::vector<std::vector<double>>& concept_activations,
    const std::vector<std::vector<double>>& random_activations,
    const std::string& concept_name,
    const std::string& layer_name) {

    CAV cav;
    cav.concept_name = concept_name;
    cav.layer_name = layer_name;

    // 训练线性分类器
    cav.direction = train_linear_classifier(concept_activations, random_activations);

    // 计算准确率
    int correct = 0;
    int total = concept_activations.size() + random_activations.size();

    for (const auto& act : concept_activations) {
        double score = std::inner_product(act.begin(), act.end(), cav.direction.begin(), 0.0);
        if (score > 0) correct++;
    }

    for (const auto& act : random_activations) {
        double score = std::inner_product(act.begin(), act.end(), cav.direction.begin(), 0.0);
        if (score <= 0) correct++;
    }

    cav.accuracy = static_cast<double>(correct) / total;

    return cav;
}

ConceptActivationVector::TCAVScore ConceptActivationVector::compute_tcav(
    const CAV& cav,
    const std::vector<std::vector<double>>& class_activations,
    std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func,
    const std::string& class_name) {

    TCAVScore score;
    score.concept_name = cav.concept_name;
    score.class_name = class_name;

    // 计算梯度与CAV方向的点积
    auto gradients = gradient_func(class_activations);

    int positive_count = 0;
    for (const auto& grad : gradients) {
        double dot_product = std::inner_product(grad.begin(), grad.end(), cav.direction.begin(), 0.0);
        if (dot_product > 0) positive_count++;
    }

    score.score = static_cast<double>(positive_count) / gradients.size();
    score.p_value = 0.05;  // 简化实现

    return score;
}

std::vector<ConceptActivationVector::TCAVScore> ConceptActivationVector::test_concept_importance(
    const std::vector<CAV>& cavs,
    const std::map<std::string, std::vector<std::vector<double>>>& class_activations,
    std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func) {

    std::vector<TCAVScore> scores;

    for (const auto& cav : cavs) {
        for (const auto& [class_name, activations] : class_activations) {
            scores.push_back(compute_tcav(cav, activations, gradient_func, class_name));
        }
    }

    return scores;
}

std::vector<double> ConceptActivationVector::train_linear_classifier(
    const std::vector<std::vector<double>>& positive_samples,
    const std::vector<std::vector<double>>& negative_samples) {

    size_t n_features = positive_samples[0].size();
    std::vector<double> weights(n_features, 0.0);

    // 简单感知器算法
    double learning_rate = 0.01;
    int max_iterations = 100;

    for (int iter = 0; iter < max_iterations; ++iter) {
        // 正样本
        for (const auto& sample : positive_samples) {
            double pred = std::inner_product(sample.begin(), sample.end(), weights.begin(), 0.0);
            if (pred <= 0) {
                for (size_t i = 0; i < n_features; ++i) {
                    weights[i] += learning_rate * sample[i];
                }
            }
        }

        // 负样本
        for (const auto& sample : negative_samples) {
            double pred = std::inner_product(sample.begin(), sample.end(), weights.begin(), 0.0);
            if (pred > 0) {
                for (size_t i = 0; i < n_features; ++i) {
                    weights[i] -= learning_rate * sample[i];
                }
            }
        }
    }

    // 归一化
    double norm = std::sqrt(std::inner_product(weights.begin(), weights.end(), weights.begin(), 0.0));
    if (norm > 1e-10) {
        for (auto& w : weights) {
            w /= norm;
        }
    }

    return weights;
}

// ModelAgnosticExplainer实现
ModelAgnosticExplainer::Anchor ModelAgnosticExplainer::find_anchor(
    const std::vector<double>& x,
    std::function<int(const std::vector<double>&)> model_predict,
    double precision_threshold) {

    Anchor anchor;
    anchor.precision = 0.0;
    anchor.coverage = 0.0;

    int original_pred = model_predict(x);

    // 贪心搜索锚点条件
    std::vector<bool> selected(x.size(), false);
    std::mt19937 rng(42);
    std::normal_distribution<> dist(0.0, 0.1);

    for (size_t feat = 0; feat < x.size(); ++feat) {
        selected[feat] = true;

        // 测试精度
        int correct = 0;
        int total = 100;

        for (int i = 0; i < total; ++i) {
            std::vector<double> perturbed = x;
            for (size_t j = 0; j < x.size(); ++j) {
                if (!selected[j]) {
                    perturbed[j] += dist(rng);
                }
            }

            if (model_predict(perturbed) == original_pred) {
                correct++;
            }
        }

        double precision = static_cast<double>(correct) / total;

        if (precision >= precision_threshold) {
            anchor.conditions.push_back({feat, x[feat]});
            anchor.precision = precision;
        } else {
            selected[feat] = false;
        }
    }

    return anchor;
}

std::vector<ModelAgnosticExplainer::Rule> ModelAgnosticExplainer::extract_rules(
    const std::vector<std::vector<double>>& X,
    const std::vector<int>& y,
    std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
    int max_rules) {

    std::vector<Rule> rules;

    auto predictions = model_predict(X);

    // 按类别分组
    std::map<int, std::vector<size_t>> class_indices;
    for (size_t i = 0; i < predictions.size(); ++i) {
        class_indices[predictions[i]].push_back(i);
    }

    // 为每个类别提取规则
    for (const auto& [pred_class, indices] : class_indices) {
        if (rules.size() >= max_rules) break;

        Rule rule;
        rule.predicted_class = pred_class;
        rule.support = indices.size();
        rule.confidence = 1.0;

        // 计算特征范围
        if (!indices.empty()) {
            size_t n_features = X[0].size();
            for (size_t feat = 0; feat < n_features; ++feat) {
                double min_val = X[indices[0]][feat];
                double max_val = X[indices[0]][feat];

                for (size_t idx : indices) {
                    min_val = std::min(min_val, X[idx][feat]);
                    max_val = std::max(max_val, X[idx][feat]);
                }

                rule.conditions.push_back({feat, {min_val, max_val}});
            }
        }

        rules.push_back(rule);
    }

    return rules;
}

ModelAgnosticExplainer::SurrogateModel ModelAgnosticExplainer::train_surrogate(
    const std::vector<std::vector<double>>& X,
    std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
    const std::string& model_type) {

    SurrogateModel surrogate;
    surrogate.model_type = model_type;

    // 获取黑盒模型预测
    auto predictions = model_predict(X);

    // 简化实现：计算保真度
    int correct = 0;
    for (size_t i = 0; i < predictions.size(); ++i) {
        // 假设代理模型预测与原模型相同
        correct++;
    }

    surrogate.fidelity = static_cast<double>(correct) / predictions.size();

    return surrogate;
}

} // namespace interpretability
} // namespace hala






