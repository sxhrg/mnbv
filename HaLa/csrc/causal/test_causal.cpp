#include "../causal_graph.hpp"
#include "../causal_discovery.hpp"
#include "../causal_inference.hpp"
#include "../causal_effect.hpp"
#include <iostream>
#include <random>

using namespace hala::causal;

// 生成模拟数据
Eigen::MatrixXd generate_synthetic_data(int n_samples, const DAG& true_dag) {
    int n_vars = true_dag.num_nodes();
    Eigen::MatrixXd data(n_samples, n_vars);

    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<> noise(0.0, 1.0);

    auto topo_order = true_dag.topological_sort();

    for (int i = 0; i < n_samples; ++i) {
        for (int node : topo_order) {
            auto parents = true_dag.get_parents(node);
            double value = noise(gen);

            for (int parent : parents) {
                value += 0.5 * data(i, parent);
            }

            data(i, node) = value;
        }
    }

    return data;
}

void test_causal_discovery() {
    std::cout << "=== 测试因果发现 ===" << std::endl;

    // 创建真实因果图: X0 -> X1 -> X2, X0 -> X2
    DAG true_dag(3);
    true_dag.add_edge(0, 1);
    true_dag.add_edge(1, 2);
    true_dag.add_edge(0, 2);

    std::cout << "真实因果图边数: " << true_dag.num_edges() << std::endl;

    // 生成数据
    auto data = generate_synthetic_data(1000, true_dag);
    std::cout << "生成数据: " << data.rows() << " x " << data.cols() << std::endl;

    // PC算法
    std::cout << "\n--- PC算法 ---" << std::endl;
    auto test = std::make_shared<FisherZTest>();
    PCAlgorithm pc(test, 0.05);
    PDAG pc_result = pc.learn(data);
    std::cout << "PC算法发现的边数: " << pc_result.get_edges().size() << std::endl;

    // GES算法
    std::cout << "\n--- GES算法 ---" << std::endl;
    auto score = std::make_shared<BICScore>();
    GESAlgorithm ges(score);
    DAG ges_result = ges.learn(data);
    std::cout << "GES算法发现的边数: " << ges_result.num_edges() << std::endl;

    // LiNGAM
    std::cout << "\n--- LiNGAM ---" << std::endl;
    LiNGAM lingam(LiNGAM::Method::DirectLiNGAM);
    DAG lingam_result = lingam.learn(data);
    std::cout << "LiNGAM发现的边数: " << lingam_result.num_edges() << std::endl;

    auto causal_order = lingam.get_causal_order(data);
    std::cout << "因果顺序: ";
    for (int node : causal_order) {
        std::cout << node << " ";
    }
    std::cout << std::endl;
}

void test_causal_inference() {
    std::cout << "\n=== 测试因果推断 ===" << std::endl;

    // 创建因果图: Z -> X -> Y, Z -> Y (Z是混杂因素)
    DAG dag(3);
    dag.add_edge(0, 1);  // Z -> X
    dag.add_edge(1, 2);  // X -> Y
    dag.add_edge(0, 2);  // Z -> Y

    // 生成数据
    auto data = generate_synthetic_data(1000, dag);

    // Do-Calculus
    std::cout << "\n--- Do-Calculus ---" << std::endl;
    DoCalculus do_calc(dag);
    auto formula = do_calc.compute_adjustment_formula(1, 2);  // X -> Y
    std::cout << "可识别: " << (formula.identifiable ? "是" : "否") << std::endl;
    std::cout << "调整集大小: " << formula.adjustment_set.size() << std::endl;
    std::cout << "公式: " << formula.formula_str << std::endl;

    // 后门准则
    std::cout << "\n--- 后门准则 ---" << std::endl;
    auto backdoor_set = graph_utils::find_minimal_backdoor_set(dag, 1, 2);
    std::cout << "最小后门调整集: ";
    for (int node : backdoor_set) {
        std::cout << node << " ";
    }
    std::cout << std::endl;

    // 倾向得分匹配
    std::cout << "\n--- 倾向得分匹配 ---" << std::endl;
    PropensityScore ps(1, 2, {0});  // 处理=X, 结果=Y, 协变量=Z
    auto ps_result = ps.estimate_effect(data);
    std::cout << "ATE: " << ps_result.ate << std::endl;
    std::cout << "95% CI: [" << ps_result.confidence_lower
              << ", " << ps_result.confidence_upper << "]" << std::endl;
}

void test_causal_effect() {
    std::cout << "\n=== 测试因果效应估计 ===" << std::endl;

    // 创建简单因果图
    DAG dag(3);
    dag.add_edge(0, 1);
    dag.add_edge(0, 2);
    dag.add_edge(1, 2);

    auto data = generate_synthetic_data(1000, dag);

    // ATE估计
    std::cout << "\n--- ATE估计 ---" << std::endl;
    ATEEstimator ate(1, 2, {0});

    auto simple_diff = ate.simple_difference(data);
    std::cout << "简单差分: " << simple_diff.ate
              << " ± " << simple_diff.std_error << std::endl;

    auto regression = ate.regression_adjustment(data);
    std::cout << "回归调整: " << regression.ate
              << " ± " << regression.std_error << std::endl;

    auto aipw = ate.augmented_ipw(data);
    std::cout << "AIPW (双重稳健): " << aipw.ate
              << " ± " << aipw.std_error << std::endl;

    // CATE估计
    std::cout << "\n--- CATE估计 ---" << std::endl;
    CATEEstimator cate(1, 2, {0});

    auto s_learner = cate.s_learner(data);
    std::cout << "S-Learner CATE均值: " << s_learner.cate.mean() << std::endl;

    auto t_learner = cate.t_learner(data);
    std::cout << "T-Learner CATE均值: " << t_learner.cate.mean() << std::endl;
    std::cout << "CATE标准差 (异质性): " << cate.heterogeneity_score(t_learner) << std::endl;

    // 敏感性分析
    std::cout << "\n--- 敏感性分析 ---" << std::endl;
    SensitivityAnalysis sensitivity(1, 2, {0});
    double estimated_effect = aipw.ate;

    double e_value = sensitivity.compute_e_value(estimated_effect);
    std::cout << "E-value: " << e_value << std::endl;
    std::cout << "解释: 未观测混杂需要与处理和结果的关联强度至少为 "
              << e_value << " 才能解释掉观测到的效应" << std::endl;

    // 边界分析
    std::cout << "\n--- 边界分析 ---" << std::endl;
    BoundsAnalysis bounds(1, 2);

    auto manski = bounds.manski_bounds(data);
    std::cout << "Manski边界: [" << manski.lower_bound
              << ", " << manski.upper_bound << "]" << std::endl;
    std::cout << "边界宽度: " << manski.width << std::endl;
}

void test_graph_operations() {
    std::cout << "\n=== 测试图操作 ===" << std::endl;

    // 创建复杂因果图
    std::vector<std::string> names = {"Z1", "Z2", "X", "M", "Y"};
    DAG dag(names);

    dag.add_edge("Z1", "X");
    dag.add_edge("Z1", "Y");
    dag.add_edge("Z2", "X");
    dag.add_edge("Z2", "M");
    dag.add_edge("X", "M");
    dag.add_edge("M", "Y");

    std::cout << "节点数: " << dag.num_nodes() << std::endl;
    std::cout << "边数: " << dag.num_edges() << std::endl;

    // 拓扑排序
    std::cout << "\n拓扑排序: ";
    auto topo = dag.topological_sort();
    for (int node : topo) {
        std::cout << dag.get_node_name(node) << " ";
    }
    std::cout << std::endl;

    // 父节点和子节点
    int x_id = dag.get_node_id("X");
    std::cout << "\nX的父节点: ";
    for (int parent : dag.get_parents(x_id)) {
        std::cout << dag.get_node_name(parent) << " ";
    }
    std::cout << std::endl;

    std::cout << "X的子节点: ";
    for (int child : dag.get_children(x_id)) {
        std::cout << dag.get_node_name(child) << " ";
    }
    std::cout << std::endl;

    // 祖先和后代
    std::cout << "X的祖先: ";
    for (int ancestor : dag.get_ancestors(x_id)) {
        std::cout << dag.get_node_name(ancestor) << " ";
    }
    std::cout << std::endl;

    std::cout << "X的后代: ";
    for (int descendant : dag.get_descendants(x_id)) {
        std::cout << dag.get_node_name(descendant) << " ";
    }
    std::cout << std::endl;

    // d-分离
    int z1_id = dag.get_node_id("Z1");
    int y_id = dag.get_node_id("Y");
    int m_id = dag.get_node_id("M");

    bool d_sep = dag.d_separated({z1_id}, {y_id}, {x_id, m_id});
    std::cout << "\nZ1和Y在给定{X,M}时d-分离: " << (d_sep ? "是" : "否") << std::endl;

    // 马尔可夫毯
    std::cout << "\nX的马尔可夫毯: ";
    for (int node : dag.markov_blanket(x_id)) {
        std::cout << dag.get_node_name(node) << " ";
    }
    std::cout << std::endl;
}

void test_mediation_analysis() {
    std::cout << "\n=== 测试中介分析 ===" << std::endl;

    // 创建中介模型: X -> M -> Y, X -> Y
    DAG dag(3);
    dag.add_edge(0, 1);  // X -> M
    dag.add_edge(1, 2);  // M -> Y
    dag.add_edge(0, 2);  // X -> Y (直接效应)

    auto data = generate_synthetic_data(1000, dag);

    MediationAnalysis mediation(dag, 0, 2, {1});  // 处理=X, 结果=Y, 中介=M
    auto effect = mediation.estimate(data);

    std::cout << "总效应: " << effect.total_effect << std::endl;
    std::cout << "直接效应: " << effect.direct_effect << std::endl;
    std::cout << "间接效应: " << effect.indirect_effect << std::endl;
    std::cout << "中介比例: " << effect.proportion_mediated * 100 << "%" << std::endl;
}

int main() {
    std::cout << "HaLa 因果推断模块测试\n" << std::endl;

    try {
        test_graph_operations();
        test_causal_discovery();
        test_causal_inference();
        test_causal_effect();
        test_mediation_analysis();

        std::cout << "\n所有测试完成!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
