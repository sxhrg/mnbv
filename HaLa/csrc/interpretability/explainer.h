#ifndef HALA_INTERPRETABILITY_EXPLAINER_H
#define HALA_INTERPRETABILITY_EXPLAINER_H

#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <map>

namespace hala {
namespace interpretability {

// 局部解释器
class LocalExplainer {
public:
    LocalExplainer() = default;

    // 解释单个预测
    struct LocalExplanation {
        std::vector<std::string> feature_names;
        std::vector<double> feature_contributions;
        double prediction;
        double baseline_prediction;
        std::map<std::string, std::string> metadata;
    };

    LocalExplanation explain_prediction(
        const std::vector<double>& x,
        std::function<double(const std::vector<double>&)> model_predict,
        const std::vector<std::string>& feature_names,
        const std::vector<double>& baseline = {}
    );

    // 生成解释报告
    std::string generate_report(const LocalExplanation& explanation);

    // 可视化解释
    std::string visualize_explanation(const LocalExplanation& explanation);
};

// 全局解释器
class GlobalExplainer {
public:
    GlobalExplainer() = default;

    // 全局特征重要性
    struct GlobalExplanation {
        std::vector<std::string> feature_names;
        std::vector<double> global_importance;
        std::vector<std::vector<double>> feature_interactions;
        std::map<std::string, double> model_metrics;
    };

    GlobalExplanation explain_model(
        const std::vector<std::vector<double>>& X,
        const std::vector<double>& y,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
        const std::vector<std::string>& feature_names
    );

    // 特征交互分析
    std::vector<std::vector<double>> analyze_feature_interactions(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict
    );

    // 部分依赖图
    struct PartialDependence {
        std::vector<double> feature_values;
        std::vector<double> partial_dependence;
        std::string feature_name;
    };

    PartialDependence compute_partial_dependence(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict,
        int feature_idx,
        int num_points = 50
    );
};

// 反事实解释器
class CounterfactualExplainer {
public:
    CounterfactualExplainer(int max_iterations = 1000, double learning_rate = 0.01);

    // 生成反事实样本
    struct Counterfactual {
        std::vector<double> original;
        std::vector<double> counterfactual;
        std::vector<double> changes;
        double distance;
        int target_class;
        bool valid;
    };

    Counterfactual generate_counterfactual(
        const std::vector<double>& x,
        int target_class,
        std::function<int(const std::vector<double>&)> model_predict,
        const std::vector<double>& feature_ranges_min = {},
        const std::vector<double>& feature_ranges_max = {}
    );

    // 批量生成反事实
    std::vector<Counterfactual> generate_counterfactuals_batch(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& target_classes,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict
    );

    // 最小改变反事实
    Counterfactual find_minimal_counterfactual(
        const std::vector<double>& x,
        int target_class,
        std::function<int(const std::vector<double>&)> model_predict,
        const std::vector<bool>& mutable_features = {}
    );

    void set_max_iterations(int n) { max_iterations_ = n; }
    void set_learning_rate(double lr) { learning_rate_ = lr; }

private:
    int max_iterations_;
    double learning_rate_;

    double compute_distance(const std::vector<double>& a, const std::vector<double>& b);
};

// 原型和批评
class PrototypeCritiqueExplainer {
public:
    PrototypeCritiqueExplainer(int num_prototypes = 5, int num_criticisms = 5);

    // 原型样本
    struct Prototype {
        std::vector<double> sample;
        int class_label;
        double representativeness;
        std::vector<int> similar_indices;
    };

    // 批评样本
    struct Criticism {
        std::vector<double> sample;
        int class_label;
        double uniqueness;
        std::string reason;
    };

    struct PrototypeCritique {
        std::vector<Prototype> prototypes;
        std::vector<Criticism> criticisms;
    };

    PrototypeCritique find_prototypes_and_criticisms(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<double>(const std::vector<std::vector<double>>&)> model_predict
    );

    // 为每个类别找原型
    std::map<int, std::vector<Prototype>> find_class_prototypes(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y
    );

    void set_num_prototypes(int n) { num_prototypes_ = n; }
    void set_num_criticisms(int n) { num_criticisms_ = n; }

private:
    int num_prototypes_;
    int num_criticisms_;

    double compute_representativeness(
        const std::vector<double>& sample,
        const std::vector<std::vector<double>>& class_samples
    );
};

// 概念激活向量（CAV）
class ConceptActivationVector {
public:
    ConceptActivationVector() = default;

    // 训练CAV
    struct CAV {
        std::vector<double> direction;
        double accuracy;
        std::string concept_name;
        std::string layer_name;
    };

    CAV train_cav(
        const std::vector<std::vector<double>>& concept_activations,
        const std::vector<std::vector<double>>& random_activations,
        const std::string& concept_name,
        const std::string& layer_name
    );

    // 计算TCAV分数
    struct TCAVScore {
        std::string concept_name;
        std::string class_name;
        double score;
        double p_value;
    };

    TCAVScore compute_tcav(
        const CAV& cav,
        const std::vector<std::vector<double>>& class_activations,
        std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func,
        const std::string& class_name
    );

    // 测试概念重要性
    std::vector<TCAVScore> test_concept_importance(
        const std::vector<CAV>& cavs,
        const std::map<std::string, std::vector<std::vector<double>>>& class_activations,
        std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)> gradient_func
    );

private:
    // 训练线性分类器
    std::vector<double> train_linear_classifier(
        const std::vector<std::vector<double>>& positive_samples,
        const std::vector<std::vector<double>>& negative_samples
    );
};

// 模型无关解释器
class ModelAgnosticExplainer {
public:
    ModelAgnosticExplainer() = default;

    // 锚点解释
    struct Anchor {
        std::vector<std::pair<int, double>> conditions;  // feature_idx, value
        double precision;
        double coverage;
    };

    Anchor find_anchor(
        const std::vector<double>& x,
        std::function<int(const std::vector<double>&)> model_predict,
        double precision_threshold = 0.95
    );

    // 规则提取
    struct Rule {
        std::vector<std::pair<int, std::pair<double, double>>> conditions;  // feature_idx, (min, max)
        int predicted_class;
        double confidence;
        int support;
    };

    std::vector<Rule> extract_rules(
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        int max_rules = 10
    );

    // 代理模型
    struct SurrogateModel {
        std::string model_type;
        std::vector<double> parameters;
        double fidelity;
    };

    SurrogateModel train_surrogate(
        const std::vector<std::vector<double>>& X,
        std::function<std::vector<int>(const std::vector<std::vector<double>>&)> model_predict,
        const std::string& model_type = "decision_tree"
    );
};

} // namespace interpretability
} // namespace hala

#endif // HALA_INTERPRETABILITY_EXPLAINER_H
