#pragma once

#include "causal_graph.hpp"
#include <Eigen/Dense>
#include <vector>
#include <unordered_map>
#include <functional>
#include <memory>

namespace hala {
namespace causal {

// Do-Calculus 引擎
class DoCalculus {
private:
    DAG dag_;

public:
    explicit DoCalculus(const DAG& dag);

    // 三条规则
    // Rule 1: 插入/删除观察
    bool rule1_applicable(const std::vector<int>& Y,
                         const std::vector<int>& X,
                         const std::vector<int>& Z,
                         const std::vector<int>& W) const;

    // Rule 2: 交换行动/观察
    bool rule2_applicable(const std::vector<int>& Y,
                         const std::vector<int>& X,
                         const std::vector<int>& Z,
                         const std::vector<int>& W) const;

    // Rule 3: 插入/删除行动
    bool rule3_applicable(const std::vector<int>& Y,
                         const std::vector<int>& X,
                         const std::vector<int>& Z,
                         const std::vector<int>& W) const;

    // 可识别性检查
    bool is_identifiable(int treatment, int outcome,
                        const std::vector<int>& observed) const;

    // 计算调整公式
    struct AdjustmentFormula {
        std::vector<int> adjustment_set;
        bool identifiable;
        std::string formula_str;
    };

    AdjustmentFormula compute_adjustment_formula(
        int treatment, int outcome) const;

    // 计算因果效应的表达式
    std::string derive_causal_effect(
        const std::vector<int>& treatment,
        const std::vector<int>& outcome,
        const std::vector<int>& observed) const;
};

// 反事实推理
class CounterfactualReasoning {
public:
    struct CounterfactualQuery {
        std::unordered_map<int, double> observations;  // 观察到的值
        std::unordered_map<int, double> interventions; // 反事实干预
        std::vector<int> query_variables;              // 查询的变量
    };

    struct CounterfactualResult {
        std::vector<double> values;
        std::vector<double> lower_bounds;
        std::vector<double> upper_bounds;
        bool point_identified;
    };

private:
    StructuralCausalModel scm_;

public:
    explicit CounterfactualReasoning(const StructuralCausalModel& scm);

    // 计算反事实
    CounterfactualResult compute(const CounterfactualQuery& query) const;

    // 三步法：溯因-行动-预测
    CounterfactualResult three_step_method(const CounterfactualQuery& query) const;

    // 边界分析（当不能点识别时）
    CounterfactualResult bounds_analysis(const CounterfactualQuery& query) const;

private:
    // 溯因：推断外生变量
    std::unordered_map<int, double> abduction(
        const std::unordered_map<int, double>& observations) const;

    // 行动：应用干预
    StructuralCausalModel action(
        const std::unordered_map<int, double>& interventions) const;

    // 预测：计算结果
    std::vector<double> prediction(
        const StructuralCausalModel& modified_scm,
        const std::unordered_map<int, double>& exogenous,
        const std::vector<int>& query_vars) const;
};

// 中介分析
class MediationAnalysis {
public:
    struct MediationEffect {
        double total_effect;           // 总效应
        double direct_effect;          // 直接效应 (NDE)
        double indirect_effect;        // 间接效应 (NIE)
        double proportion_mediated;    // 中介比例

        // 置信区间
        double te_lower, te_upper;
        double nde_lower, nde_upper;
        double nie_lower, nie_upper;
    };

private:
    DAG dag_;
    int treatment_;
    int outcome_;
    std::vector<int> mediators_;
    std::vector<int> confounders_;

public:
    MediationAnalysis(const DAG& dag, int treatment, int outcome,
                     const std::vector<int>& mediators);

    // 估计中介效应
    MediationEffect estimate(const Eigen::MatrixXd& data) const;

    // 自然直接效应 (NDE)
    double natural_direct_effect(const Eigen::MatrixXd& data) const;

    // 自然间接效应 (NIE)
    double natural_indirect_effect(const Eigen::MatrixXd& data) const;

    // 控制直接效应 (CDE)
    double controlled_direct_effect(const Eigen::MatrixXd& data,
                                   const std::vector<double>& mediator_values) const;

    // 敏感性分析
    Eigen::MatrixXd sensitivity_analysis(
        const Eigen::MatrixXd& data,
        const std::vector<double>& rho_range) const;

    // 设置混杂因素
    void set_confounders(const std::vector<int>& confounders);

private:
    // 识别中介效应的调整集
    std::vector<int> identify_adjustment_set() const;

    // 引导法计算置信区间
    void bootstrap_confidence_intervals(
        const Eigen::MatrixXd& data,
        MediationEffect& effect,
        int n_bootstrap = 1000) const;
};

// 工具变量方法
class InstrumentalVariable {
public:
    struct IVEstimate {
        double effect;
        double std_error;
        double confidence_lower;
        double confidence_upper;
        double f_statistic;  // 第一阶段F统计量
        bool weak_instrument;
    };

private:
    std::vector<int> instruments_;
    int treatment_;
    int outcome_;
    std::vector<int> covariates_;

public:
    InstrumentalVariable(const std::vector<int>& instruments,
                        int treatment, int outcome);

    // 两阶段最小二乘 (2SLS)
    IVEstimate two_stage_least_squares(const Eigen::MatrixXd& data) const;

    // 有限信息最大似然 (LIML)
    IVEstimate limited_info_max_likelihood(const Eigen::MatrixXd& data) const;

    // 广义矩估计 (GMM)
    IVEstimate generalized_method_moments(const Eigen::MatrixXd& data) const;

    // 弱工具变量检验
    bool test_weak_instruments(const Eigen::MatrixXd& data,
                              double threshold = 10.0) const;

    // 过度识别检验
    double overidentification_test(const Eigen::MatrixXd& data) const;

    // 设置协变量
    void set_covariates(const std::vector<int>& covariates);

private:
    // 第一阶段回归
    Eigen::VectorXd first_stage_regression(const Eigen::MatrixXd& data) const;

    // 第二阶段回归
    double second_stage_regression(const Eigen::MatrixXd& data,
                                   const Eigen::VectorXd& fitted_treatment) const;
};

// 倾向得分方法
class PropensityScore {
public:
    enum class Method {
        MATCHING,      // 匹配
        WEIGHTING,     // 加权 (IPW)
        STRATIFICATION,// 分层
        REGRESSION     // 回归调整
    };

    struct PSEstimate {
        double ate;           // 平均处理效应
        double att;           // 处理组平均处理效应
        double atc;           // 对照组平均处理效应
        double std_error;
        double confidence_lower;
        double confidence_upper;
    };

private:
    int treatment_;
    int outcome_;
    std::vector<int> covariates_;
    Method method_;

public:
    PropensityScore(int treatment, int outcome,
                   const std::vector<int>& covariates,
                   Method method = Method::MATCHING);

    // 估计倾向得分
    Eigen::VectorXd estimate_propensity_scores(const Eigen::MatrixXd& data) const;

    // 估计因果效应
    PSEstimate estimate_effect(const Eigen::MatrixXd& data) const;

    // 倾向得分匹配
    PSEstimate matching(const Eigen::MatrixXd& data,
                       int n_neighbors = 1,
                       double caliper = 0.0) const;

    // 逆概率加权 (IPW)
    PSEstimate inverse_probability_weighting(const Eigen::MatrixXd& data) const;

    // 分层
    PSEstimate stratification(const Eigen::MatrixXd& data,
                             int n_strata = 5) const;

    // 双重稳健估计
    PSEstimate doubly_robust(const Eigen::MatrixXd& data) const;

    // 平衡性检验
    Eigen::VectorXd balance_check(const Eigen::MatrixXd& data,
                                 const Eigen::VectorXd& ps) const;

    // 共同支撑检验
    std::pair<double, double> common_support(const Eigen::VectorXd& ps,
                                            const Eigen::VectorXd& treatment) const;

private:
    // 逻辑回归估计倾向得分
    Eigen::VectorXd logistic_regression_ps(const Eigen::MatrixXd& data) const;

    // 找到匹配对
    std::vector<std::pair<int, int>> find_matches(
        const Eigen::VectorXd& ps,
        const Eigen::VectorXd& treatment,
        int n_neighbors,
        double caliper) const;
};

// 双重差分 (Difference-in-Differences)
class DifferenceInDifferences {
public:
    struct DIDEstimate {
        double effect;
        double std_error;
        double confidence_lower;
        double confidence_upper;
        bool parallel_trends;
    };

private:
    int treatment_group_;
    int time_period_;
    int outcome_;
    std::vector<int> covariates_;

public:
    DifferenceInDifferences(int treatment_group, int time_period, int outcome);

    // 标准DID
    DIDEstimate estimate(const Eigen::MatrixXd& data) const;

    // 带协变量的DID
    DIDEstimate estimate_with_covariates(const Eigen::MatrixXd& data) const;

    // 平行趋势检验
    bool test_parallel_trends(const Eigen::MatrixXd& data,
                             const std::vector<int>& pre_periods) const;

    // 事件研究设计
    std::vector<double> event_study(const Eigen::MatrixXd& data,
                                   const std::vector<int>& time_periods) const;

    // 安慰剂检验
    double placebo_test(const Eigen::MatrixXd& data,
                       int placebo_period) const;

    void set_covariates(const std::vector<int>& covariates);

private:
    // 计算组均值
    double group_mean(const Eigen::MatrixXd& data,
                     bool treatment, bool post) const;
};

// 回归不连续设计 (RDD)
class RegressionDiscontinuity {
public:
    enum class Type {
        SHARP,    // 尖锐RDD
        FUZZY     // 模糊RDD
    };

    struct RDDEstimate {
        double effect;
        double std_error;
        double confidence_lower;
        double confidence_upper;
        double bandwidth;
    };

private:
    int running_variable_;
    int outcome_;
    double cutoff_;
    Type type_;

public:
    RegressionDiscontinuity(int running_var, int outcome,
                           double cutoff, Type type = Type::SHARP);

    // 估计断点效应
    RDDEstimate estimate(const Eigen::MatrixXd& data,
                        double bandwidth = -1.0) const;

    // 局部线性回归
    RDDEstimate local_linear_regression(const Eigen::MatrixXd& data,
                                       double bandwidth) const;

    // 最优带宽选择
    double optimal_bandwidth(const Eigen::MatrixXd& data) const;

    // 连续性检验
    bool test_continuity(const Eigen::MatrixXd& data,
                        const std::vector<int>& covariates) const;

    // 密度检验 (McCrary test)
    bool mccrary_test(const Eigen::MatrixXd& data) const;

    // 安慰剂断点检验
    std::vector<double> placebo_cutoffs(const Eigen::MatrixXd& data,
                                       const std::vector<double>& cutoffs) const;

private:
    // 核函数
    double kernel(double u, const std::string& kernel_type = "triangular") const;

    // 局部多项式回归
    double local_polynomial(const Eigen::MatrixXd& data,
                           double bandwidth,
                           int degree,
                           bool above_cutoff) const;
};

// 合成控制法
class SyntheticControl {
public:
    struct SCEstimate {
        double effect;
        std::vector<double> weights;
        std::vector<double> time_effects;
        double pre_treatment_rmse;
        double p_value;
    };

private:
    int treated_unit_;
    std::vector<int> control_units_;
    int treatment_time_;
    std::vector<int> outcome_periods_;

public:
    SyntheticControl(int treated_unit,
                    const std::vector<int>& control_units,
                    int treatment_time);

    // 估计合成控制
    SCEstimate estimate(const Eigen::MatrixXd& data) const;

    // 计算最优权重
    Eigen::VectorXd compute_weights(const Eigen::MatrixXd& data) const;

    // 安慰剂检验
    std::vector<double> placebo_test(const Eigen::MatrixXd& data) const;

    // 时间安慰剂检验
    std::vector<double> time_placebo_test(const Eigen::MatrixXd& data,
                                         const std::vector<int>& placebo_times) const;

private:
    // 优化权重
    Eigen::VectorXd optimize_weights(const Eigen::MatrixXd& pre_treatment_data) const;

    // 计算拟合优度
    double compute_fit(const Eigen::MatrixXd& data,
                      const Eigen::VectorXd& weights) const;
};

} // namespace causal
} // namespace hala
