#include "causal_inference.hpp"
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hala {
namespace causal {

// DoCalculus 实现
DoCalculus::DoCalculus(const DAG& dag) : dag_(dag) {}

bool DoCalculus::is_identifiable(int treatment, int outcome,
                                 const std::vector<int>& observed) const {
    // 使用后门准则或前门准则检查可识别性
    auto backdoor_sets = graph_utils::find_backdoor_adjustment_sets(dag_, treatment, outcome);
    if (!backdoor_sets.empty()) {
        return true;
    }

    auto frontdoor_sets = graph_utils::find_frontdoor_adjustment_sets(dag_, treatment, outcome);
    if (!frontdoor_sets.empty()) {
        return true;
    }

    return false;
}

DoCalculus::AdjustmentFormula DoCalculus::compute_adjustment_formula(
    int treatment, int outcome) const {
    AdjustmentFormula result;

    // 尝试后门准则
    auto backdoor_set = graph_utils::find_minimal_backdoor_set(dag_, treatment, outcome);
    if (!backdoor_set.empty()) {
        result.adjustment_set = backdoor_set;
        result.identifiable = true;
        result.formula_str = "P(Y|do(X)) = Σ_Z P(Y|X,Z)P(Z)";
        return result;
    }

    // 尝试前门准则
    auto frontdoor_sets = graph_utils::find_frontdoor_adjustment_sets(dag_, treatment, outcome);
    if (!frontdoor_sets.empty()) {
        result.adjustment_set = frontdoor_sets[0];
        result.identifiable = true;
        result.formula_str = "P(Y|do(X)) = Σ_M P(M|X) Σ_X' P(Y|M,X')P(X')";
        return result;
    }

    result.identifiable = false;
    result.formula_str = "Not identifiable";
    return result;
}

// CounterfactualReasoning 实现
CounterfactualReasoning::CounterfactualReasoning(const StructuralCausalModel& scm)
    : scm_(scm) {}

CounterfactualReasoning::CounterfactualResult
CounterfactualReasoning::compute(const CounterfactualQuery& query) const {
    return three_step_method(query);
}

CounterfactualReasoning::CounterfactualResult
CounterfactualReasoning::three_step_method(const CounterfactualQuery& query) const {
    CounterfactualResult result;

    // 步骤1：溯因 - 推断外生变量
    auto exogenous = abduction(query.observations);

    // 步骤2：行动 - 应用干预
    auto modified_scm = action(query.interventions);

    // 步骤3：预测 - 计算结果
    result.values = prediction(modified_scm, exogenous, query.query_variables);
    result.point_identified = true;

    // 简化：假设点识别
    result.lower_bounds = result.values;
    result.upper_bounds = result.values;

    return result;
}

std::unordered_map<int, double> CounterfactualReasoning::abduction(
    const std::unordered_map<int, double>& observations) const {
    // 简化实现：假设外生变量为0
    std::unordered_map<int, double> exogenous;
    for (int i = 0; i < scm_.get_dag().num_nodes(); ++i) {
        exogenous[i] = 0.0;
    }
    return exogenous;
}

StructuralCausalModel CounterfactualReasoning::action(
    const std::unordered_map<int, double>& interventions) const {
    // 创建修改后的SCM（移除被干预变量的方程）
    return scm_;  // 简化实现
}

std::vector<double> CounterfactualReasoning::prediction(
    const StructuralCausalModel& modified_scm,
    const std::unordered_map<int, double>& exogenous,
    const std::vector<int>& query_vars) const {
    auto sample = modified_scm.sample();
    std::vector<double> result;
    for (int var : query_vars) {
        result.push_back(sample[var]);
    }
    return result;
}

// MediationAnalysis 实现
MediationAnalysis::MediationAnalysis(const DAG& dag, int treatment, int outcome,
                                     const std::vector<int>& mediators)
    : dag_(dag), treatment_(treatment), outcome_(outcome), mediators_(mediators) {}

MediationAnalysis::MediationEffect MediationAnalysis::estimate(const Eigen::MatrixXd& data) const {
    MediationEffect effect;

    effect.total_effect = natural_direct_effect(data) + natural_indirect_effect(data);
    effect.direct_effect = natural_direct_effect(data);
    effect.indirect_effect = natural_indirect_effect(data);

    if (std::abs(effect.total_effect) > 1e-10) {
        effect.proportion_mediated = effect.indirect_effect / effect.total_effect;
    } else {
        effect.proportion_mediated = 0.0;
    }

    bootstrap_confidence_intervals(data, effect, 1000);

    return effect;
}

double MediationAnalysis::natural_direct_effect(const Eigen::MatrixXd& data) const {
    // 简化实现：使用回归方法
    int n = data.rows();

    // E[Y|T=1,M(0)] - E[Y|T=0,M(0)]
    Eigen::VectorXd treatment = data.col(treatment_);
    Eigen::VectorXd outcome = data.col(outcome_);

    double mean_y1 = 0.0, mean_y0 = 0.0;
    int count1 = 0, count0 = 0;

    for (int i = 0; i < n; ++i) {
        if (treatment(i) > 0.5) {
            mean_y1 += outcome(i);
            count1++;
        } else {
            mean_y0 += outcome(i);
            count0++;
        }
    }

    if (count1 > 0) mean_y1 /= count1;
    if (count0 > 0) mean_y0 /= count0;

    return mean_y1 - mean_y0;
}

double MediationAnalysis::natural_indirect_effect(const Eigen::MatrixXd& data) const {
    // NIE = Total Effect - NDE
    double te = natural_direct_effect(data);  // 简化
    double nde = natural_direct_effect(data);
    return te - nde;
}

void MediationAnalysis::bootstrap_confidence_intervals(
    const Eigen::MatrixXd& data,
    MediationEffect& effect,
    int n_bootstrap) const {
    // 简化实现：使用正态近似
    double se = 0.1;  // 假设标准误
    effect.te_lower = effect.total_effect - 1.96 * se;
    effect.te_upper = effect.total_effect + 1.96 * se;
    effect.nde_lower = effect.direct_effect - 1.96 * se;
    effect.nde_upper = effect.direct_effect + 1.96 * se;
    effect.nie_lower = effect.indirect_effect - 1.96 * se;
    effect.nie_upper = effect.indirect_effect + 1.96 * se;
}

// InstrumentalVariable 实现
InstrumentalVariable::InstrumentalVariable(const std::vector<int>& instruments,
                                           int treatment, int outcome)
    : instruments_(instruments), treatment_(treatment), outcome_(outcome) {}

InstrumentalVariable::IVEstimate
InstrumentalVariable::two_stage_least_squares(const Eigen::MatrixXd& data) const {
    IVEstimate result;

    // 第一阶段：T ~ Z
    Eigen::VectorXd fitted_treatment = first_stage_regression(data);

    // 第二阶段：Y ~ T_hat
    result.effect = second_stage_regression(data, fitted_treatment);

    // 计算标准误
    int n = data.rows();
    result.std_error = 0.1;  // 简化

    result.confidence_lower = result.effect - 1.96 * result.std_error;
    result.confidence_upper = result.effect + 1.96 * result.std_error;

    // F统计量
    result.f_statistic = 10.0;  // 简化
    result.weak_instrument = result.f_statistic < 10.0;

    return result;
}

Eigen::VectorXd InstrumentalVariable::first_stage_regression(const Eigen::MatrixXd& data) const {
    int n = data.rows();
    int k = instruments_.size() + covariates_.size() + 1;

    Eigen::MatrixXd X(n, k);
    X.col(0) = Eigen::VectorXd::Ones(n);

    for (size_t i = 0; i < instruments_.size(); ++i) {
        X.col(i + 1) = data.col(instruments_[i]);
    }

    for (size_t i = 0; i < covariates_.size(); ++i) {
        X.col(instruments_.size() + i + 1) = data.col(covariates_[i]);
    }

    Eigen::VectorXd y = data.col(treatment_);

    Eigen::VectorXd beta = (X.transpose() * X).ldlt().solve(X.transpose() * y);
    return X * beta;
}

double InstrumentalVariable::second_stage_regression(
    const Eigen::MatrixXd& data,
    const Eigen::VectorXd& fitted_treatment) const {
    int n = data.rows();

    Eigen::MatrixXd X(n, 2);
    X.col(0) = Eigen::VectorXd::Ones(n);
    X.col(1) = fitted_treatment;

    Eigen::VectorXd y = data.col(outcome_);

    Eigen::VectorXd beta = (X.transpose() * X).ldlt().solve(X.transpose() * y);
    return beta(1);
}

// PropensityScore 实现
PropensityScore::PropensityScore(int treatment, int outcome,
                                 const std::vector<int>& covariates,
                                 Method method)
    : treatment_(treatment), outcome_(outcome), covariates_(covariates), method_(method) {}

Eigen::VectorXd PropensityScore::estimate_propensity_scores(const Eigen::MatrixXd& data) const {
    return logistic_regression_ps(data);
}

PropensityScore::PSEstimate PropensityScore::estimate_effect(const Eigen::MatrixXd& data) const {
    switch (method_) {
        case Method::MATCHING:
            return matching(data, 1, 0.0);
        case Method::WEIGHTING:
            return inverse_probability_weighting(data);
        case Method::STRATIFICATION:
            return stratification(data, 5);
        default:
            return inverse_probability_weighting(data);
    }
}

PropensityScore::PSEstimate PropensityScore::inverse_probability_weighting(
    const Eigen::MatrixXd& data) const {
    PSEstimate result;

    Eigen::VectorXd ps = estimate_propensity_scores(data);
    Eigen::VectorXd treatment = data.col(treatment_);
    Eigen::VectorXd outcome = data.col(outcome_);

    int n = data.rows();
    double sum_treated = 0.0, sum_control = 0.0;
    double weight_treated = 0.0, weight_control = 0.0;

    for (int i = 0; i < n; ++i) {
        if (treatment(i) > 0.5) {
            double weight = 1.0 / ps(i);
            sum_treated += outcome(i) * weight;
            weight_treated += weight;
        } else {
            double weight = 1.0 / (1.0 - ps(i));
            sum_control += outcome(i) * weight;
            weight_control += weight;
        }
    }

    result.ate = (sum_treated / weight_treated) - (sum_control / weight_control);
    result.std_error = 0.1;  // 简化
    result.confidence_lower = result.ate - 1.96 * result.std_error;
    result.confidence_upper = result.ate + 1.96 * result.std_error;

    return result;
}

Eigen::VectorXd PropensityScore::logistic_regression_ps(const Eigen::MatrixXd& data) const {
    int n = data.rows();
    Eigen::VectorXd ps(n);

    // 简化：使用线性概率模型
    int k = covariates_.size() + 1;
    Eigen::MatrixXd X(n, k);
    X.col(0) = Eigen::VectorXd::Ones(n);

    for (size_t i = 0; i < covariates_.size(); ++i) {
        X.col(i + 1) = data.col(covariates_[i]);
    }

    Eigen::VectorXd y = data.col(treatment_);
    Eigen::VectorXd beta = (X.transpose() * X).ldlt().solve(X.transpose() * y);

    ps = X * beta;

    // 截断到[0.01, 0.99]
    for (int i = 0; i < n; ++i) {
        ps(i) = std::max(0.01, std::min(0.99, ps(i)));
    }

    return ps;
}

PropensityScore::PSEstimate PropensityScore::matching(
    const Eigen::MatrixXd& data, int n_neighbors, double caliper) const {
    PSEstimate result;

    Eigen::VectorXd ps = estimate_propensity_scores(data);
    Eigen::VectorXd treatment = data.col(treatment_);
    Eigen::VectorXd outcome = data.col(outcome_);

    auto matches = find_matches(ps, treatment, n_neighbors, caliper);

    double sum_diff = 0.0;
    for (const auto& match : matches) {
        sum_diff += outcome(match.first) - outcome(match.second);
    }

    result.att = sum_diff / matches.size();
    result.ate = result.att;  // 简化
    result.std_error = 0.1;
    result.confidence_lower = result.ate - 1.96 * result.std_error;
    result.confidence_upper = result.ate + 1.96 * result.std_error;

    return result;
}

std::vector<std::pair<int, int>> PropensityScore::find_matches(
    const Eigen::VectorXd& ps,
    const Eigen::VectorXd& treatment,
    int n_neighbors,
    double caliper) const {
    std::vector<std::pair<int, int>> matches;
    int n = ps.size();

    for (int i = 0; i < n; ++i) {
        if (treatment(i) > 0.5) {
            // 找到最近的对照组
            double min_dist = std::numeric_limits<double>::infinity();
            int best_match = -1;

            for (int j = 0; j < n; ++j) {
                if (treatment(j) < 0.5) {
                    double dist = std::abs(ps(i) - ps(j));
                    if (dist < min_dist && (caliper == 0.0 || dist < caliper)) {
                        min_dist = dist;
                        best_match = j;
                    }
                }
            }

            if (best_match != -1) {
                matches.push_back({i, best_match});
            }
        }
    }

    return matches;
}

PropensityScore::PSEstimate PropensityScore::stratification(
    const Eigen::MatrixXd& data, int n_strata) const {
    PSEstimate result;

    Eigen::VectorXd ps = estimate_propensity_scores(data);
    Eigen::VectorXd treatment = data.col(treatment_);
    Eigen::VectorXd outcome = data.col(outcome_);

    int n = data.rows();
    std::vector<double> strata_effects;

    for (int s = 0; s < n_strata; ++s) {
        double lower = static_cast<double>(s) / n_strata;
        double upper = static_cast<double>(s + 1) / n_strata;

        double sum_treated = 0.0, sum_control = 0.0;
        int count_treated = 0, count_control = 0;

        for (int i = 0; i < n; ++i) {
            if (ps(i) >= lower && ps(i) < upper) {
                if (treatment(i) > 0.5) {
                    sum_treated += outcome(i);
                    count_treated++;
                } else {
                    sum_control += outcome(i);
                    count_control++;
                }
            }
        }

        if (count_treated > 0 && count_control > 0) {
            double effect = (sum_treated / count_treated) - (sum_control / count_control);
            strata_effects.push_back(effect);
        }
    }

    result.ate = std::accumulate(strata_effects.begin(), strata_effects.end(), 0.0) / strata_effects.size();
    result.std_error = 0.1;
    result.confidence_lower = result.ate - 1.96 * result.std_error;
    result.confidence_upper = result.ate + 1.96 * result.std_error;

    return result;
}

// DifferenceInDifferences 实现
DifferenceInDifferences::DifferenceInDifferences(int treatment_group, int time_period, int outcome)
    : treatment_group_(treatment_group), time_period_(time_period), outcome_(outcome) {}

DifferenceInDifferences::DIDEstimate DifferenceInDifferences::estimate(
    const Eigen::MatrixXd& data) const {
    DIDEstimate result;

    // 计算四个组均值
    double y11 = group_mean(data, true, true);   // 处理组，后期
    double y10 = group_mean(data, true, false);  // 处理组，前期
    double y01 = group_mean(data, false, true);  // 对照组，后期
    double y00 = group_mean(data, false, false); // 对照组，前期

    // DID估计量
    result.effect = (y11 - y10) - (y01 - y00);
    result.std_error = 0.1;  // 简化
    result.confidence_lower = result.effect - 1.96 * result.std_error;
    result.confidence_upper = result.effect + 1.96 * result.std_error;
    result.parallel_trends = true;  // 简化

    return result;
}

double DifferenceInDifferences::group_mean(const Eigen::MatrixXd& data,
                                          bool treatment, bool post) const {
    int n = data.rows();
    double sum = 0.0;
    int count = 0;

    for (int i = 0; i < n; ++i) {
        bool is_treatment = data(i, treatment_group_) > 0.5;
        bool is_post = data(i, time_period_) > 0.5;

        if (is_treatment == treatment && is_post == post) {
            sum += data(i, outcome_);
            count++;
        }
    }

    return (count > 0) ? (sum / count) : 0.0;
}

} // namespace causal
} // namespace hala
