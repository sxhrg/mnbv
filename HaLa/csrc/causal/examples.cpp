#include "../causal_graph.hpp"
#include "../causal_discovery.hpp"
#include "../causal_inference.hpp"
#include "../causal_effect.hpp"
#include <iostream>
#include <fstream>
#include <random>

using namespace hala::causal;

/**
 * 示例1: 吸烟、基因与肺癌的因果分析
 *
 * 因果图:
 *   Gene -> Smoking -> Lung Cancer
 *   Gene -> Lung Cancer
 */
void example_smoking_cancer() {
    std::cout << "=== 示例1: 吸烟与肺癌的因果分析 ===" << std::endl;

    // 创建因果图
    std::vector<std::string> vars = {"Gene", "Smoking", "LungCancer"};
    DAG dag(vars);
    dag.add_edge("Gene", "Smoking");
    dag.add_edge("Gene", "LungCancer");
    dag.add_edge("Smoking", "LungCancer");

    std::cout << "因果图结构:" << std::endl;
    std::cout << "  Gene -> Smoking -> LungCancer" << std::endl;
    std::cout << "  Gene -> LungCancer" << std::endl;

    // 生成模拟数据
    int n = 1000;
    Eigen::MatrixXd data(n, 3);
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> noise(0.0, 0.5);
    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int i = 0; i < n; ++i) {
        // Gene (0 or 1)
        data(i, 0) = (uniform(gen) > 0.5) ? 1.0 : 0.0;

        // Smoking: 受基因影响
        double p_smoking = 0.3 + 0.3 * data(i, 0);
        data(i, 1) = (uniform(gen) < p_smoking) ? 1.0 : 0.0;

        // Lung Cancer: 受基因和吸烟影响
        double p_cancer = 0.1 + 0.2 * data(i, 0) + 0.4 * data(i, 1);
        data(i, 2) = (uniform(gen) < p_cancer) ? 1.0 : 0.0;
    }

    std::cout << "\n生成数据: " << n << " 个样本" << std::endl;

    // 计算吸烟对肺癌的因果效应
    std::cout << "\n--- 因果效应估计 ---" << std::endl;

    int smoking_id = dag.get_node_id("Smoking");
    int cancer_id = dag.get_node_id("LungCancer");
    int gene_id = dag.get_node_id("Gene");

    // 使用后门调整（控制基因）
    ATEEstimator ate(smoking_id, cancer_id, {gene_id});

    auto simple = ate.simple_difference(data);
    std::cout << "未调整的关联: " << simple.ate << std::endl;

    auto adjusted = ate.regression_adjustment(data);
    std::cout << "调整基因后的因果效应: " << adjusted.ate << std::endl;
    std::cout << "95% CI: [" << adjusted.confidence_lower
              << ", " << adjusted.confidence_upper << "]" << std::endl;

    // 倾向得分方法
    auto ps_result = ate.estimate(data, ATEEstimator::Method::IPW);
    std::cout << "倾向得分加权: " << ps_result.ate << std::endl;

    // 双重稳健估计
    auto dr_result = ate.estimate(data, ATEEstimator::Method::AIPW);
    std::cout << "双重稳健估计: " << dr_result.ate << std::endl;

    std::cout << "\n解释: 吸烟使肺癌风险增加约 "
              << (adjusted.ate * 100) << " 个百分点" << std::endl;
}

/**
 * 示例2: 教育对收入的因果效应（工具变量）
 *
 * 因果图:
 *   Distance -> Education -> Income
 *   Ability -> Education
 *   Ability -> Income
 */
void example_education_income() {
    std::cout << "\n=== 示例2: 教育对收入的因果效应 ===" << std::endl;

    // 创建因果图
    std::vector<std::string> vars = {"Distance", "Ability", "Education", "Income"};
    DAG dag(vars);
    dag.add_edge("Distance", "Education");
    dag.add_edge("Ability", "Education");
    dag.add_edge("Ability", "Income");
    dag.add_edge("Education", "Income");

    std::cout << "因果图结构:" << std::endl;
    std::cout << "  Distance -> Education -> Income" << std::endl;
    std::cout << "  Ability -> Education, Income (混杂)" << std::endl;

    // 生成数据
    int n = 2000;
    Eigen::MatrixXd data(n, 4);
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> noise(0.0, 1.0);

    for (int i = 0; i < n; ++i) {
        // Distance to college
        data(i, 0) = noise(gen);

        // Ability (unobserved confounder)
        data(i, 1) = noise(gen);

        // Education: 受距离和能力影响
        data(i, 2) = 12.0 - 0.5 * data(i, 0) + 2.0 * data(i, 1) + noise(gen);

        // Income: 受教育和能力影响
        data(i, 3) = 30.0 + 3.0 * data(i, 2) + 5.0 * data(i, 1) + noise(gen);
    }

    int distance_id = dag.get_node_id("Distance");
    int education_id = dag.get_node_id("Education");
    int income_id = dag.get_node_id("Income");

    // 工具变量方法（使用距离作为工具变量）
    std::cout << "\n--- 工具变量估计 ---" << std::endl;

    InstrumentalVariable iv({distance_id}, education_id, income_id);
    auto iv_result = iv.two_stage_least_squares(data);

    std::cout << "2SLS估计: " << iv_result.effect << std::endl;
    std::cout << "标准误: " << iv_result.std_error << std::endl;
    std::cout << "95% CI: [" << iv_result.confidence_lower
              << ", " << iv_result.confidence_upper << "]" << std::endl;
    std::cout << "F统计量: " << iv_result.f_statistic << std::endl;
    std::cout << "弱工具变量: " << (iv_result.weak_instrument ? "是" : "否") << std::endl;

    std::cout << "\n解释: 每增加1年教育，收入增加约 "
              << iv_result.effect << " 千元" << std::endl;
}

/**
 * 示例3: 药物效应的中介分析
 *
 * 因果图:
 *   Drug -> Biomarker -> Recovery
 *   Drug -> Recovery
 */
void example_drug_mediation() {
    std::cout << "\n=== 示例3: 药物效应的中介分析 ===" << std::endl;

    // 创建因果图
    std::vector<std::string> vars = {"Drug", "Biomarker", "Recovery"};
    DAG dag(vars);
    dag.add_edge("Drug", "Biomarker");
    dag.add_edge("Biomarker", "Recovery");
    dag.add_edge("Drug", "Recovery");

    std::cout << "因果图结构:" << std::endl;
    std::cout << "  Drug -> Biomarker -> Recovery (间接路径)" << std::endl;
    std::cout << "  Drug -> Recovery (直接路径)" << std::endl;

    // 生成数据
    int n = 1500;
    Eigen::MatrixXd data(n, 3);
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> noise(0.0, 0.3);
    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int i = 0; i < n; ++i) {
        // Drug (0 or 1)
        data(i, 0) = (uniform(gen) > 0.5) ? 1.0 : 0.0;

        // Biomarker: 受药物影响
        data(i, 1) = 50.0 + 20.0 * data(i, 0) + 10.0 * noise(gen);

        // Recovery: 受药物和生物标志物影响
        double p_recovery = 0.3 + 0.2 * data(i, 0) + 0.01 * (data(i, 1) - 50.0);
        data(i, 2) = (uniform(gen) < p_recovery) ? 1.0 : 0.0;
    }

    int drug_id = dag.get_node_id("Drug");
    int biomarker_id = dag.get_node_id("Biomarker");
    int recovery_id = dag.get_node_id("Recovery");

    // 中介分析
    std::cout << "\n--- 中介效应分析 ---" << std::endl;

    MediationAnalysis mediation(dag, drug_id, recovery_id, {biomarker_id});
    auto effect = mediation.estimate(data);

    std::cout << "总效应: " << effect.total_effect << std::endl;
    std::cout << "直接效应 (NDE): " << effect.direct_effect << std::endl;
    std::cout << "间接效应 (NIE): " << effect.indirect_effect << std::endl;
    std::cout << "中介比例: " << (effect.proportion_mediated * 100) << "%" << std::endl;

    std::cout << "\n解释: 药物效应的 " << (effect.proportion_mediated * 100)
              << "% 是通过生物标志物中介的" << std::endl;
}

/**
 * 示例4: 政策评估（双重差分）
 *
 * 评估最低工资政策对就业的影响
 */
void example_policy_evaluation() {
    std::cout << "\n=== 示例4: 政策评估（双重差分） ===" << std::endl;

    // 生成面板数据
    int n_states = 50;
    int n_periods = 10;
    int n = n_states * n_periods;

    Eigen::MatrixXd data(n, 3);  // [treated, post, employment]
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> noise(0.0, 2.0);

    int idx = 0;
    for (int state = 0; state < n_states; ++state) {
        bool treated = (state < n_states / 2);  // 前一半州实施政策

        for (int period = 0; period < n_periods; ++period) {
            bool post = (period >= n_periods / 2);  // 后一半时期

            data(idx, 0) = treated ? 1.0 : 0.0;
            data(idx, 1) = post ? 1.0 : 0.0;

            // Employment rate
            double base = 65.0;
            double state_effect = treated ? 2.0 : 0.0;
            double time_effect = post ? 3.0 : 0.0;
            double treatment_effect = (treated && post) ? -1.5 : 0.0;  // 政策效应

            data(idx, 2) = base + state_effect + time_effect + treatment_effect + noise(gen);

            idx++;
        }
    }

    std::cout << "生成面板数据: " << n_states << " 个州, "
              << n_periods << " 个时期" << std::endl;

    // DID估计
    std::cout << "\n--- 双重差分估计 ---" << std::endl;

    DifferenceInDifferences did(0, 1, 2);  // treated, post, employment
    auto did_result = did.estimate(data);

    std::cout << "DID估计: " << did_result.effect << std::endl;
    std::cout << "标准误: " << did_result.std_error << std::endl;
    std::cout << "95% CI: [" << did_result.confidence_lower
              << ", " << did_result.confidence_upper << "]" << std::endl;
    std::cout << "平行趋势假设: " << (did_result.parallel_trends ? "满足" : "不满足") << std::endl;

    std::cout << "\n解释: 最低工资政策使就业率变化了 "
              << did_result.effect << " 个百分点" << std::endl;
}

/**
 * 示例5: 异质性处理效应
 *
 * 分析不同人群的药物效应差异
 */
void example_heterogeneous_effects() {
    std::cout << "\n=== 示例5: 异质性处理效应 ===" << std::endl;

    // 生成数据
    int n = 2000;
    Eigen::MatrixXd data(n, 4);  // [age, severity, treatment, outcome]
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> noise(0.0, 1.0);
    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int i = 0; i < n; ++i) {
        // Age (20-80)
        data(i, 0) = 20.0 + 60.0 * uniform(gen);

        // Severity (0-10)
        data(i, 1) = 10.0 * uniform(gen);

        // Treatment
        data(i, 2) = (uniform(gen) > 0.5) ? 1.0 : 0.0;

        // Outcome: 效应随年龄和严重程度变化
        double base_effect = 5.0;
        double age_interaction = -0.05 * (data(i, 0) - 50.0);  // 年轻人效果更好
        double severity_interaction = 0.3 * data(i, 1);  // 严重者效果更好

        data(i, 3) = 50.0 + data(i, 2) * (base_effect + age_interaction + severity_interaction)
                     + noise(gen);
    }

    std::cout << "生成数据: " << n << " 个患者" << std::endl;

    // CATE估计
    std::cout << "\n--- 条件平均处理效应 (CATE) ---" << std::endl;

    CATEEstimator cate(2, 3, {0, 1});  // treatment, outcome, covariates

    auto t_learner = cate.t_learner(data);
    std::cout << "T-Learner CATE:" << std::endl;
    std::cout << "  平均: " << t_learner.cate.mean() << std::endl;
    std::cout << "  标准差: " << cate.heterogeneity_score(t_learner) << std::endl;
    std::cout << "  最小: " << t_learner.cate.minCoeff() << std::endl;
    std::cout << "  最大: " << t_learner.cate.maxCoeff() << std::endl;

    auto x_learner = cate.x_learner(data);
    std::cout << "\nX-Learner CATE:" << std::endl;
    std::cout << "  平均: " << x_learner.cate.mean() << std::endl;
    std::cout << "  异质性: " << cate.heterogeneity_score(x_learner) << std::endl;

    // 最佳策略
    auto policy = cate.optimal_policy(x_learner);
    int n_treated = policy.sum();
    std::cout << "\n最佳策略: 治疗 " << n_treated << " / " << n
              << " 个患者 (" << (100.0 * n_treated / n) << "%)" << std::endl;

    std::cout << "\n解释: 处理效应存在显著异质性，应根据患者特征个性化治疗" << std::endl;
}

int main() {
    std::cout << "HaLa 因果推断模块 - 实际应用示例\n" << std::endl;

    try {
        example_smoking_cancer();
        example_education_income();
        example_drug_mediation();
        example_policy_evaluation();
        example_heterogeneous_effects();

        std::cout << "\n所有示例完成!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
