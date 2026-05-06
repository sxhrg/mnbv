#pragma once

#include "causal_graph.hpp"
#include "causal_inference.hpp"
#include <Eigen/Dense>
#include <vector>
#include <functional>

namespace hala {
namespace causal {

// 平均处理效应 (ATE) 估计器
class ATEEstimator {
public:
    struct ATEResult {
        double ate;
        double std_error;
        double confidence_lower;
        double confidence_upper;
        std::string method;
    };

    enum class Method {
        DIFFERENCE,        // 简单差分
        REGRESSION,        // 回归调整
        IPW,              // 逆概率加权
        AIPW,             // 增广IPW (双重稳健)
        MATCHING,         // 匹配
        TMLE              // 目标最大似然估计
    };

private:
    int treatment_;
    int outcome_;
    std::vector<int> covariates_;

public:
    ATEEstimator(int treatment, int outcome, const std::vector<int>& covariates = {});

    // 估计ATE
    ATEResult estimate(const Eigen::MatrixXd& data, Method method = Method::AIPW) const;

    // 不同方法
    ATEResult simple_difference(const Eigen::MatrixXd& data) const;
    ATEResult regression_adjustment(const Eigen::MatrixXd& data) const;
    ATEResult inverse_probability_weighting(const Eigen::MatrixXd& data) const;
    ATEResult augmented_ipw(const Eigen::MatrixXd& data) const;
    ATEResult matching_estimator(const Eigen::MatrixXd& data) const;
    ATEResult targeted_mle(const Eigen::MatrixXd& data) const;

    // 引导法置信区间
    void bootstrap_ci(ATEResult& result, const Eigen::MatrixXd& data,
                     Method method, int n_bootstrap = 1000) const;

private:
    // 辅助函数
    Eigen::VectorXd estimate_propensity(const Eigen::MatrixXd& data) const;
    Eigen::VectorXd estimate_outcome_model(const Eigen::MatrixXd& data, int treatment_val) const;
};

// 条件平均处理效应 (CATE) 估计器
class CATEEstimator {
public:
    struct CATEResult {
        Eigen::VectorXd cate;           // 每个样本的CATE
        Eigen::VectorXd std_errors;
        Eigen::MatrixXd confidence_intervals;
        std::string method;
    };

    enum class Method {
        S_LEARNER,        // Single learner
        T_LEARNER,        // Two learners
        X_LEARNER,        // X-learner
        R_LEARNER,        // R-learner
        CAUSAL_FOREST,    // 因果森林
        BART,             // 贝叶斯加性回归树
        NEURAL_NET        // 神经网络
    };

private:
    int treatment_;
    int outcome_;
    std::vector<int> covariates_;

public:
    CATEEstimator(int treatment, int outcome, const std::vector<int>& covariates);

    // 估计CATE
    CATEResult estimate(const Eigen::MatrixXd& data, Method method = Method::X_LEARNER) const;

    // S-Learner
    CATEResult s_learner(const Eigen::MatrixXd& data) const;

    // T-Learner
    CATEResult t_learner(const Eigen::MatrixXd& data) const;

    // X-Learner
    CATEResult x_learner(const Eigen::MatrixXd& data) const;

    // R-Learner
    CATEResult r_learner(const Eigen::MatrixXd& data) const;

    // 因果森林
    CATEResult causal_forest(const Eigen::MatrixXd& data,
                            int n_trees = 100,
                            int min_samples_leaf = 5) const;

    // 评估异质性
    double heterogeneity_score(const CATEResult& result) const;

    // 最佳策略学习
    Eigen::VectorXi optimal_policy(const CATEResult& result) const;

private:
    // 交叉拟合
    CATEResult cross_fitting(const Eigen::MatrixXd& data,
                            std::function<Eigen::VectorXd(const Eigen::MatrixXd&)> learner,
                            int n_folds = 5) const;
};

// 个体处理效应 (ITE) 估计器
class ITEEstimator {
public:
    struct ITEResult {
        Eigen::VectorXd ite;
        Eigen::VectorXd lower_bounds;
        Eigen::VectorXd upper_bounds;
        bool point_identified;
    };

private:
    StructuralCausalModel scm_;
    int treatment_;
    int outcome_;

public:
    ITEEstimator(const StructuralCausalModel& scm, int treatment, int outcome);

    // 估计ITE (需要强假设)
    ITEResult estimate(const Eigen::MatrixXd& data) const;

    // 基于匹配的ITE估计
    ITEResult matching_based(const Eigen::MatrixXd& data) const;

    // 基于模型的ITE估计
    ITEResult model_based(const Eigen::MatrixXd& data) const;

    // ITE的边界
    ITEResult bounds(const Eigen::MatrixXd& data) const;

private:
    // 找到最近邻
    std::vector<int> find_nearest_neighbors(
        const Eigen::MatrixXd& data,
        int index,
        int k,
        bool opposite_treatment) const;
};

// 敏感性分析
class SensitivityAnalysis {
public:
    struct SensitivityResult {
        Eigen::MatrixXd effect_grid;      // 效应的网格
        Eigen::VectorXd param1_range;     // 参数1的范围
        Eigen::VectorXd param2_range;     // 参数2的范围
        double robustness_value;          // 稳健性值
        std::string interpretation;
    };

    enum class Method {
        ROSENBAUM,        // Rosenbaum bounds
        E_VALUE,          // E-value
        CORNFIELD,        // Cornfield条件
        VAN_DER_WEELE     // VanderWeele方法
    };

private:
    int treatment_;
    int outcome_;
    std::vector<int> observed_confounders_;

public:
    SensitivityAnalysis(int treatment, int outcome,
                       const std::vector<int>& observed_confounders = {});

    // 执行敏感性分析
    SensitivityResult analyze(const Eigen::MatrixXd& data,
                             double estimated_effect,
                             Method method = Method::E_VALUE) const;

    // Rosenbaum bounds
    SensitivityResult rosenbaum_bounds(const Eigen::MatrixXd& data,
                                      double estimated_effect,
                                      const std::vector<double>& gamma_range) const;

    // E-value
    double compute_e_value(double estimated_effect,
                          double confidence_limit = 0.0) const;

    // 部分R平方敏感性
    SensitivityResult partial_r2_sensitivity(
        const Eigen::MatrixXd& data,
        double estimated_effect,
        const std::vector<double>& r2_range) const;

    // 倾斜函数方法
    SensitivityResult tipping_point_analysis(
        const Eigen::MatrixXd& data,
        double estimated_effect) const;

private:
    // 计算在给定未观测混杂下的效应
    double effect_under_confounding(
        const Eigen::MatrixXd& data,
        double confounder_strength_treatment,
        double confounder_strength_outcome) const;
};

// 边界分析
class BoundsAnalysis {
public:
    struct BoundsResult {
        double lower_bound;
        double upper_bound;
        double width;
        bool sharp;
        std::string method;
    };

    enum class Method {
        NO_ASSUMPTIONS,   // 无假设边界
        MONOTONICITY,     // 单调性假设
        MTS,             // 单调处理选择
        MTR,             // 单调处理响应
        MIV              // 单调工具变量
    };

private:
    int treatment_;
    int outcome_;

public:
    BoundsAnalysis(int treatment, int outcome);

    // 计算边界
    BoundsResult compute_bounds(const Eigen::MatrixXd& data,
                               Method method = Method::NO_ASSUMPTIONS) const;

    // 无假设边界 (Manski bounds)
    BoundsResult manski_bounds(const Eigen::MatrixXd& data) const;

    // 单调性假设下的边界
    BoundsResult monotonicity_bounds(const Eigen::MatrixXd& data) const;

    // 单调处理选择 (MTS)
    BoundsResult mts_bounds(const Eigen::MatrixXd& data) const;

    // 单调处理响应 (MTR)
    BoundsResult mtr_bounds(const Eigen::MatrixXd& data) const;

    // 工具变量边界
    BoundsResult iv_bounds(const Eigen::MatrixXd& data,
                          int instrument) const;

    // 置信区间
    void bootstrap_ci(BoundsResult& result,
                     const Eigen::MatrixXd& data,
                     Method method,
                     int n_bootstrap = 1000) const;

private:
    // 计算条件概率
    double conditional_probability(const Eigen::MatrixXd& data,
                                  int var,
                                  double value,
                                  const std::vector<std::pair<int, double>>& conditions) const;
};

// 局部平均处理效应 (LATE)
class LATEEstimator {
public:
    struct LATEResult {
        double late;
        double std_error;
        double confidence_lower;
        double confidence_upper;
        double complier_proportion;
        bool valid_instrument;
    };

private:
    int instrument_;
    int treatment_;
    int outcome_;
    std::vector<int> covariates_;

public:
    LATEEstimator(int instrument, int treatment, int outcome,
                 const std::vector<int>& covariates = {});

    // 估计LATE
    LATEResult estimate(const Eigen::MatrixXd& data) const;

    // Wald估计量
    double wald_estimator(const Eigen::MatrixXd& data) const;

    // 估计顺从者比例
    double estimate_complier_proportion(const Eigen::MatrixXd& data) const;

    // 主层分析
    struct PrincipalStrata {
        double compliers;
        double always_takers;
        double never_takers;
        double defiers;
    };

    PrincipalStrata principal_stratification(const Eigen::MatrixXd& data) const;

    // 检验单调性假设
    bool test_monotonicity(const Eigen::MatrixXd& data) const;

private:
    // 计算简化式效应
    double reduced_form_effect(const Eigen::MatrixXd& data) const;

    // 计算第一阶段效应
    double first_stage_effect(const Eigen::MatrixXd& data) const;
};

// 因果效应的元分析
class CausalMetaAnalysis {
public:
    struct MetaResult {
        double pooled_effect;
        double std_error;
        double confidence_lower;
        double confidence_upper;
        double heterogeneity_i2;
        double heterogeneity_tau2;
        double p_value_heterogeneity;
    };

    enum class Method {
        FIXED_EFFECT,
        RANDOM_EFFECT,
        QUALITY_WEIGHTED
    };

private:
    std::vector<double> effects_;
    std::vector<double> std_errors_;
    std::vector<double> sample_sizes_;
    std::vector<double> quality_scores_;

public:
    CausalMetaAnalysis();

    void add_study(double effect, double std_error,
                  double sample_size, double quality = 1.0);

    // 元分析
    MetaResult analyze(Method method = Method::RANDOM_EFFECT) const;

    // 固定效应模型
    MetaResult fixed_effect_model() const;

    // 随机效应模型
    MetaResult random_effect_model() const;

    // 质量加权
    MetaResult quality_weighted_model() const;

    // 异质性检验
    double test_heterogeneity() const;

    // 发表偏倚检验
    double egger_test() const;
    bool funnel_plot_asymmetry() const;

    // 敏感性分析
    std::vector<MetaResult> leave_one_out() const;

private:
    // 计算权重
    Eigen::VectorXd compute_weights(Method method) const;

    // 估计tau^2
    double estimate_tau2() const;
};

} // namespace causal
} // namespace hala
