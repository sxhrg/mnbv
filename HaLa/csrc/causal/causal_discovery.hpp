#pragma once

#include "causal_graph.hpp"
#include <Eigen/Dense>
#include <vector>
#include <memory>
#include <functional>

namespace hala {
namespace causal {

// 独立性测试接口
class IndependenceTest {
public:
    virtual ~IndependenceTest() = default;

    // 测试 X ⊥ Y | Z
    virtual bool test(int X, int Y, const std::vector<int>& Z,
                     const Eigen::MatrixXd& data, double alpha = 0.05) const = 0;

    virtual double p_value(int X, int Y, const std::vector<int>& Z,
                          const Eigen::MatrixXd& data) const = 0;
};

// 卡方独立性测试
class ChiSquareTest : public IndependenceTest {
public:
    bool test(int X, int Y, const std::vector<int>& Z,
             const Eigen::MatrixXd& data, double alpha = 0.05) const override;

    double p_value(int X, int Y, const std::vector<int>& Z,
                  const Eigen::MatrixXd& data) const override;
};

// Fisher Z 测试 (用于连续变量)
class FisherZTest : public IndependenceTest {
public:
    bool test(int X, int Y, const std::vector<int>& Z,
             const Eigen::MatrixXd& data, double alpha = 0.05) const override;

    double p_value(int X, int Y, const std::vector<int>& Z,
                  const Eigen::MatrixXd& data) const override;

private:
    double partial_correlation(int X, int Y, const std::vector<int>& Z,
                              const Eigen::MatrixXd& data) const;
};

// 核独立性测试 (HSIC)
class KernelIndependenceTest : public IndependenceTest {
private:
    std::string kernel_type_;
    double bandwidth_;

public:
    KernelIndependenceTest(const std::string& kernel = "rbf", double bw = 1.0);

    bool test(int X, int Y, const std::vector<int>& Z,
             const Eigen::MatrixXd& data, double alpha = 0.05) const override;

    double p_value(int X, int Y, const std::vector<int>& Z,
                  const Eigen::MatrixXd& data) const override;

private:
    Eigen::MatrixXd compute_kernel(const Eigen::MatrixXd& X) const;
    double hsic_statistic(const Eigen::MatrixXd& X, const Eigen::MatrixXd& Y) const;
};

// PC 算法 (Peter-Clark)
class PCAlgorithm {
private:
    std::shared_ptr<IndependenceTest> test_;
    double alpha_;
    int max_cond_size_;

public:
    PCAlgorithm(std::shared_ptr<IndependenceTest> test,
                double alpha = 0.05, int max_cond_size = -1);

    // 学习因果图
    PDAG learn(const Eigen::MatrixXd& data);

    // 稳定版本
    PDAG learn_stable(const Eigen::MatrixXd& data);

private:
    // 骨架学习
    std::vector<std::vector<bool>> learn_skeleton(const Eigen::MatrixXd& data);

    // 边定向
    PDAG orient_edges(const std::vector<std::vector<bool>>& skeleton,
                      const Eigen::MatrixXd& data);

    // Meek规则
    void apply_meek_rules(PDAG& pdag);
};

// FCI 算法 (Fast Causal Inference)
class FCIAlgorithm {
private:
    std::shared_ptr<IndependenceTest> test_;
    double alpha_;
    int max_cond_size_;

public:
    FCIAlgorithm(std::shared_ptr<IndependenceTest> test,
                 double alpha = 0.05, int max_cond_size = -1);

    // 学习PAG (Partial Ancestral Graph)
    PDAG learn(const Eigen::MatrixXd& data);

private:
    std::vector<std::vector<bool>> learn_skeleton(const Eigen::MatrixXd& data);
    PDAG orient_edges(const std::vector<std::vector<bool>>& skeleton,
                      const Eigen::MatrixXd& data);
    void find_possible_d_sep(PDAG& pag, const Eigen::MatrixXd& data);
};

// 评分函数接口
class ScoreFunction {
public:
    virtual ~ScoreFunction() = default;

    virtual double score(const DAG& dag, const Eigen::MatrixXd& data) const = 0;
    virtual double local_score(int node, const std::vector<int>& parents,
                              const Eigen::MatrixXd& data) const = 0;
};

// BIC 评分
class BICScore : public ScoreFunction {
public:
    double score(const DAG& dag, const Eigen::MatrixXd& data) const override;
    double local_score(int node, const std::vector<int>& parents,
                      const Eigen::MatrixXd& data) const override;
};

// BDeu 评分
class BDeuScore : public ScoreFunction {
private:
    double equivalent_sample_size_;

public:
    explicit BDeuScore(double ess = 1.0);

    double score(const DAG& dag, const Eigen::MatrixXd& data) const override;
    double local_score(int node, const std::vector<int>& parents,
                      const Eigen::MatrixXd& data) const override;
};

// GES 算法 (Greedy Equivalence Search)
class GESAlgorithm {
private:
    std::shared_ptr<ScoreFunction> score_;
    int max_parents_;

public:
    GESAlgorithm(std::shared_ptr<ScoreFunction> score, int max_parents = -1);

    DAG learn(const Eigen::MatrixXd& data);

private:
    // 前向阶段：添加边
    void forward_phase(DAG& dag, const Eigen::MatrixXd& data);

    // 后向阶段：删除边
    void backward_phase(DAG& dag, const Eigen::MatrixXd& data);

    // 评估边的添加
    double evaluate_edge_addition(const DAG& dag, int from, int to,
                                  const Eigen::MatrixXd& data);

    // 评估边的删除
    double evaluate_edge_deletion(const DAG& dag, int from, int to,
                                  const Eigen::MatrixXd& data);
};

// LiNGAM (Linear Non-Gaussian Acyclic Model)
class LiNGAM {
public:
    enum class Method {
        ICA,        // 基于ICA
        DirectLiNGAM,  // 直接LiNGAM
        VARLiNGAM   // VAR-LiNGAM (时间序列)
    };

private:
    Method method_;
    double threshold_;

public:
    LiNGAM(Method method = Method::DirectLiNGAM, double threshold = 0.01);

    // 学习因果顺序和结构
    DAG learn(const Eigen::MatrixXd& data);

    // 获取因果顺序
    std::vector<int> get_causal_order(const Eigen::MatrixXd& data);

private:
    // ICA-based LiNGAM
    DAG learn_ica(const Eigen::MatrixXd& data);

    // Direct LiNGAM
    DAG learn_direct(const Eigen::MatrixXd& data);

    // 计算独立性度量
    double independence_measure(const Eigen::VectorXd& x, const Eigen::VectorXd& y);

    // 剪枝
    void prune_edges(DAG& dag, const Eigen::MatrixXd& data);
};

// 基于约束的方法基类
class ConstraintBasedMethod {
protected:
    std::shared_ptr<IndependenceTest> test_;
    double alpha_;

public:
    ConstraintBasedMethod(std::shared_ptr<IndependenceTest> test, double alpha = 0.05);
    virtual ~ConstraintBasedMethod() = default;

    virtual PDAG learn(const Eigen::MatrixXd& data) = 0;

protected:
    // 骨架学习的通用方法
    std::vector<std::vector<bool>> learn_skeleton_generic(
        const Eigen::MatrixXd& data, int max_cond_size);
};

// 基于评分的方法基类
class ScoreBasedMethod {
protected:
    std::shared_ptr<ScoreFunction> score_;
    int max_parents_;

public:
    ScoreBasedMethod(std::shared_ptr<ScoreFunction> score, int max_parents = -1);
    virtual ~ScoreBasedMethod() = default;

    virtual DAG learn(const Eigen::MatrixXd& data) = 0;

protected:
    // 局部搜索
    DAG local_search(const DAG& initial_dag, const Eigen::MatrixXd& data);
};

// 混合方法：MMHC (Max-Min Hill Climbing)
class MMHCAlgorithm {
private:
    std::shared_ptr<IndependenceTest> test_;
    std::shared_ptr<ScoreFunction> score_;
    double alpha_;
    int max_parents_;

public:
    MMHCAlgorithm(std::shared_ptr<IndependenceTest> test,
                  std::shared_ptr<ScoreFunction> score,
                  double alpha = 0.05, int max_parents = -1);

    DAG learn(const Eigen::MatrixXd& data);

private:
    // 第一阶段：基于约束的骨架学习
    std::vector<std::vector<bool>> learn_skeleton(const Eigen::MatrixXd& data);

    // 第二阶段：基于评分的边定向
    DAG orient_edges(const std::vector<std::vector<bool>>& skeleton,
                     const Eigen::MatrixXd& data);
};

// 因果发现工具函数
namespace discovery_utils {
    // 引导法评估稳定性
    std::vector<DAG> bootstrap_dags(
        const Eigen::MatrixXd& data,
        std::function<DAG(const Eigen::MatrixXd&)> learner,
        int n_bootstrap = 100);

    // 计算边的置信度
    Eigen::MatrixXd edge_confidence(const std::vector<DAG>& dags);

    // 共识图
    DAG consensus_dag(const std::vector<DAG>& dags, double threshold = 0.5);

    // 交叉验证
    double cross_validate_score(const DAG& dag, const Eigen::MatrixXd& data,
                               int n_folds = 5);
}

} // namespace causal
} // namespace hala
