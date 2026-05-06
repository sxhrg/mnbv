#ifndef HALA_INTERPRETABILITY_FEATURE_IMPORTANCE_H
#define HALA_INTERPRETABILITY_FEATURE_IMPORTANCE_H

#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <map>

namespace hala {
namespace interpretability {

// 特征重要性结果
struct FeatureImportance {
    std::vector<std::string> feature_names;
    std::vector<double> importance_scores;
    std::vector<double> std_deviations;
    std::string method;

    // 获取排序后的特征索引
    std::vector<size_t> get_sorted_indices(bool descending = true) const;

    // 归一化重要性分数
    void normalize();

    // 导出为JSON
    std::string to_json() const;
};

// 排列重要性计算器
class PermutationImportance {
public:
    PermutationImportance(int n_repeats = 10, int random_state = 42);

    // 计算特征重要性
    FeatureImportance compute(
        const std::vector<std::vector<double>>& X,
        const std::vector<double>& y,
        std::function<double(const std::vector<std::vector<double>>&,
                            const std::vector<double>&)> score_func,
        const std::vector<std::string>& feature_names = {}
    );

    void set_n_repeats(int n) { n_repeats_ = n; }
    void set_random_state(int seed) { random_state_ = seed; }

private:
    int n_repeats_;
    int random_state_;

    // 打乱单个特征列
    void shuffle_feature(std::vector<std::vector<double>>& X, size_t feature_idx);
};

// SHAP值计算器
class SHAPExplainer {
public:
    enum class ExplainerType {
        KERNEL,      // KernelSHAP
        TREE,        // TreeSHAP
        DEEP,        // DeepSHAP
        GRADIENT,    // GradientSHAP
        LINEAR       // LinearSHAP
    };

    SHAPExplainer(ExplainerType type = ExplainerType::KERNEL);

    // 计算SHAP值
    std::vector<std::vector<double>> compute_shap_values(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
        const std::vector<std::vector<double>>& background_data = {}
    );

    // 计算全局特征重要性
    FeatureImportance compute_global_importance(
        const std::vector<std::vector<double>>& shap_values,
        const std::vector<std::string>& feature_names = {}
    );

    // 设置参数
    void set_n_samples(int n) { n_samples_ = n; }
    void set_l1_reg(double reg) { l1_reg_ = reg; }

private:
    ExplainerType type_;
    int n_samples_;
    double l1_reg_;

    // KernelSHAP实现
    std::vector<double> kernel_shap(
        const std::vector<double>& x,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
        const std::vector<std::vector<double>>& background_data
    );

    // 计算Shapley核权重
    double shapley_kernel(int M, int s);
};

// LIME解释器
class LIMEExplainer {
public:
    LIMEExplainer(int n_samples = 5000, double kernel_width = 0.25);

    // 解释单个样本
    std::map<std::string, double> explain_instance(
        const std::vector<double>& x,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
        const std::vector<std::string>& feature_names,
        int num_features = 10
    );

    // 解释多个样本
    std::vector<std::map<std::string, double>> explain_instances(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
        const std::vector<std::string>& feature_names,
        int num_features = 10
    );

    void set_n_samples(int n) { n_samples_ = n; }
    void set_kernel_width(double w) { kernel_width_ = w; }

private:
    int n_samples_;
    double kernel_width_;

    // 生成邻域样本
    std::vector<std::vector<double>> generate_neighborhood(
        const std::vector<double>& x,
        int n_samples
    );

    // 计算样本权重
    std::vector<double> compute_weights(
        const std::vector<std::vector<double>>& neighborhood,
        const std::vector<double>& x
    );

    // 拟合线性模型
    std::vector<double> fit_linear_model(
        const std::vector<std::vector<double>>& X,
        const std::vector<double>& y,
        const std::vector<double>& weights
    );
};

// 集成梯度
class IntegratedGradients {
public:
    IntegratedGradients(int n_steps = 50);

    // 计算集成梯度
    std::vector<double> compute(
        const std::vector<double>& x,
        std::function<double(const std::vector<double>&)> model_predict,
        std::function<std::vector<double>(const std::vector<double>&)> gradient_func,
        const std::vector<double>& baseline = {}
    );

    // 批量计算
    std::vector<std::vector<double>> compute_batch(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
        std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func,
        const std::vector<double>& baseline = {}
    );

    void set_n_steps(int n) { n_steps_ = n; }

private:
    int n_steps_;

    // 生成插值路径
    std::vector<std::vector<double>> generate_interpolation_path(
        const std::vector<double>& x,
        const std::vector<double>& baseline,
        int n_steps
    );
};

// 注意力可视化
class AttentionVisualizer {
public:
    struct AttentionWeights {
        std::vector<std::vector<double>> weights;  // [num_heads, seq_len, seq_len]
        std::vector<std::string> tokens;
        int num_layers;
        int num_heads;
    };

    AttentionVisualizer() = default;

    // 提取注意力权重
    AttentionWeights extract_attention(
        const std::vector<std::vector<double>>& attention_matrices,
        const std::vector<std::string>& tokens
    );

    // 计算注意力统计
    struct AttentionStats {
        std::vector<double> head_entropy;
        std::vector<double> token_importance;
        double avg_attention_distance;
    };

    AttentionStats compute_statistics(const AttentionWeights& attention);

    // 生成注意力热图数据
    std::string generate_heatmap_json(
        const AttentionWeights& attention,
        int layer_idx = 0,
        int head_idx = 0
    );

    // 聚合多头注意力
    std::vector<std::vector<double>> aggregate_heads(
        const AttentionWeights& attention,
        const std::string& method = "mean"  // mean, max, min
    );
};

} // namespace interpretability
} // namespace hala

#endif // HALA_INTERPRETABILITY_FEATURE_IMPORTANCE_H
