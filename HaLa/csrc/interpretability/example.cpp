#include "interpretability/feature_importance.h"
#include "interpretability/model_visualization.h"
#include "interpretability/explainer.h"
#include "interpretability/debug_tools.h"
#include <iostream>
#include <vector>
#include <random>

using namespace hala::interpretability;

// 简单的线性模型用于演示
class SimpleModel {
public:
    std::vector<double> weights;

    SimpleModel(int n_features) {
        std::mt19937 rng(42);
        std::normal_distribution<> dist(0.0, 1.0);
        weights.resize(n_features);
        for (auto& w : weights) {
            w = dist(rng);
        }
    }

    double predict_single(const std::vector<double>& x) const {
        double pred = 0.0;
        for (size_t i = 0; i < x.size(); ++i) {
            pred += x[i] * weights[i];
        }
        return pred;
    }

    std::vector<double> predict(const std::vector<std::vector<double>>& X) const {
        std::vector<double> predictions;
        for (const auto& x : X) {
            predictions.push_back(predict_single(x));
        }
        return predictions;
    }

    std::vector<double> gradient(const std::vector<double>& x) const {
        return weights;  // 线性模型的梯度就是权重
    }
};

// 生成示例数据
void generate_data(std::vector<std::vector<double>>& X,
                   std::vector<double>& y,
                   int n_samples, int n_features) {
    std::mt19937 rng(42);
    std::normal_distribution<> dist(0.0, 1.0);

    X.resize(n_samples, std::vector<double>(n_features));
    y.resize(n_samples);

    for (int i = 0; i < n_samples; ++i) {
        for (int j = 0; j < n_features; ++j) {
            X[i][j] = dist(rng);
        }
        // 简单的线性关系
        y[i] = X[i][0] * 2.0 + X[i][1] * 1.5 + dist(rng) * 0.1;
    }
}

int main() {
    std::cout << "=== HaLa Interpretability Tools Demo ===" << std::endl << std::endl;

    // 1. 准备数据
    std::cout << "1. Generating sample data..." << std::endl;
    std::vector<std::vector<double>> X;
    std::vector<double> y;
    int n_samples = 100;
    int n_features = 5;
    generate_data(X, y, n_samples, n_features);

    std::vector<std::string> feature_names = {
        "feature_0", "feature_1", "feature_2", "feature_3", "feature_4"
    };

    // 2. 创建模型
    std::cout << "2. Creating model..." << std::endl;
    SimpleModel model(n_features);

    // 3. 特征重要性分析
    std::cout << "\n3. Feature Importance Analysis" << std::endl;
    std::cout << "================================" << std::endl;

    // 3.1 排列重要性
    std::cout << "\n3.1 Permutation Importance:" << std::endl;
    PermutationImportance perm_imp(5, 42);

    auto score_func = [&](const std::vector<std::vector<double>>& X_test,
                          const std::vector<double>& y_test) {
        auto predictions = model.predict(X_test);
        double mse = 0.0;
        for (size_t i = 0; i < predictions.size(); ++i) {
            double diff = predictions[i] - y_test[i];
            mse += diff * diff;
        }
        return -mse / predictions.size();  // 负MSE作为分数
    };

    auto importance = perm_imp.compute(X, y, score_func, feature_names);
    auto sorted_indices = importance.get_sorted_indices();

    for (size_t i = 0; i < sorted_indices.size(); ++i) {
        size_t idx = sorted_indices[i];
        std::cout << "  " << feature_names[idx] << ": "
                  << importance.importance_scores[idx]
                  << " (+/- " << importance.std_deviations[idx] << ")" << std::endl;
    }

    // 3.2 集成梯度
    std::cout << "\n3.2 Integrated Gradients:" << std::endl;
    IntegratedGradients ig(50);

    auto single_predict = [&](const std::vector<double>& x) {
        return model.predict_single(x);
    };

    auto gradient_func = [&](const std::vector<double>& x) {
        return model.gradient(x);
    };

    auto attributions = ig.compute(X[0], single_predict, gradient_func);

    for (size_t i = 0; i < attributions.size(); ++i) {
        std::cout << "  " << feature_names[i] << ": "
                  << attributions[i] << std::endl;
    }

    // 4. 局部解释
    std::cout << "\n4. Local Explanation" << std::endl;
    std::cout << "====================" << std::endl;

    LocalExplainer local_exp;
    auto explanation = local_exp.explain_prediction(
        X[0], single_predict, feature_names
    );

    std::cout << local_exp.generate_report(explanation) << std::endl;

    // 5. 全局解释
    std::cout << "\n5. Global Explanation" << std::endl;
    std::cout << "=====================" << std::endl;

    GlobalExplainer global_exp;

    auto model_predict_batch = [&](const std::vector<std::vector<double>>& X_batch) {
        return model.predict(X_batch);
    };

    auto global_explanation = global_exp.explain_model(
        X, y, model_predict_batch, feature_names
    );

    std::cout << "Global Feature Importance:" << std::endl;
    for (size_t i = 0; i < feature_names.size(); ++i) {
        std::cout << "  " << feature_names[i] << ": "
                  << global_explanation.global_importance[i] << std::endl;
    }

    // 6. 梯度检查
    std::cout << "\n6. Gradient Check" << std::endl;
    std::cout << "=================" << std::endl;

    GradientChecker grad_checker(1e-5, 1e-4);

    std::vector<double> params = model.weights;

    auto loss_func = [&](const std::vector<double>& w) {
        SimpleModel temp_model(n_features);
        temp_model.weights = w;
        auto preds = temp_model.predict(X);
        double loss = 0.0;
        for (size_t i = 0; i < preds.size(); ++i) {
            double diff = preds[i] - y[i];
            loss += diff * diff;
        }
        return loss / preds.size();
    };

    auto grad_func = [&](const std::vector<double>& w) {
        // 简化的梯度计算
        std::vector<double> grad(w.size(), 0.0);
        SimpleModel temp_model(n_features);
        temp_model.weights = w;

        for (size_t i = 0; i < X.size(); ++i) {
            double pred = temp_model.predict_single(X[i]);
            double error = pred - y[i];
            for (size_t j = 0; j < w.size(); ++j) {
                grad[j] += 2.0 * error * X[i][j] / X.size();
            }
        }
        return grad;
    };

    auto grad_result = grad_checker.check_gradients(loss_func, grad_func, params);

    std::cout << "Gradient check " << (grad_result.passed ? "PASSED" : "FAILED") << std::endl;
    std::cout << "Max relative error: " << grad_result.max_relative_error << std::endl;
    std::cout << "Avg relative error: " << grad_result.avg_relative_error << std::endl;

    // 7. 激活统计
    std::cout << "\n7. Activation Statistics" << std::endl;
    std::cout << "========================" << std::endl;

    ActivationStatistics act_stats;

    // 模拟一些激活
    std::vector<std::vector<double>> activations;
    for (const auto& x : X) {
        activations.push_back(x);
    }

    act_stats.record("input_layer", activations);
    auto stats = act_stats.get_stats("input_layer");

    std::cout << "Input Layer Statistics:" << std::endl;
    std::cout << "  Mean: " << stats.mean << std::endl;
    std::cout << "  Std: " << stats.std << std::endl;
    std::cout << "  Min: " << stats.min << std::endl;
    std::cout << "  Max: " << stats.max << std::endl;
    std::cout << "  Sparsity: " << stats.sparsity << std::endl;

    // 8. 权重分布分析
    std::cout << "\n8. Weight Distribution Analysis" << std::endl;
    std::cout << "===============================" << std::endl;

    WeightDistributionAnalyzer weight_analyzer;
    weight_analyzer.record("model_weights", model.weights);

    auto dist = weight_analyzer.get_distribution("model_weights", 10);

    std::cout << "Weight Distribution:" << std::endl;
    std::cout << "  Mean: " << dist.mean << std::endl;
    std::cout << "  Std: " << dist.std << std::endl;
    std::cout << "  Min: " << dist.min << std::endl;
    std::cout << "  Max: " << dist.max << std::endl;
    std::cout << "  Skewness: " << dist.skewness << std::endl;
    std::cout << "  Kurtosis: " << dist.kurtosis << std::endl;

    // 9. 反事实解释
    std::cout << "\n9. Counterfactual Explanation" << std::endl;
    std::cout << "=============================" << std::endl;

    CounterfactualExplainer cf_exp(100, 0.01);

    auto predict_class = [&](const std::vector<double>& x) {
        double pred = model.predict_single(x);
        return pred > 0.0 ? 1 : 0;
    };

    auto cf = cf_exp.generate_counterfactual(X[0], 1, predict_class);

    std::cout << "Counterfactual generation "
              << (cf.valid ? "succeeded" : "failed") << std::endl;
    std::cout << "Perturbation distance: " << cf.distance << std::endl;

    // 10. 总结
    std::cout << "\n=== Demo Complete ===" << std::endl;
    std::cout << "\nThis demo showcased:" << std::endl;
    std::cout << "  - Feature importance analysis (Permutation, Integrated Gradients)" << std::endl;
    std::cout << "  - Local and global explanations" << std::endl;
    std::cout << "  - Gradient checking" << std::endl;
    std::cout << "  - Activation and weight statistics" << std::endl;
    std::cout << "  - Counterfactual explanations" << std::endl;
    std::cout << "\nFor more examples, see the documentation in README.md" << std::endl;

    return 0;
}
