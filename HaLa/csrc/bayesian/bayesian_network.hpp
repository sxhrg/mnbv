#pragma once

#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <memory>
#include <functional>
#include <Eigen/Dense>

namespace hala {
namespace bayesian {

// 离散变量的条件概率表
class ConditionalProbabilityTable {
public:
    ConditionalProbabilityTable(const std::string& variable,
                               const std::vector<std::string>& parents,
                               const std::vector<int>& cardinalities);

    void setProbability(const std::vector<int>& parent_values, int value, double prob);
    double getProbability(const std::vector<int>& parent_values, int value) const;

    const std::string& getVariable() const { return variable_; }
    const std::vector<std::string>& getParents() const { return parents_; }
    int getCardinality() const { return cardinality_; }

    // 归一化概率表
    void normalize();

private:
    std::string variable_;
    std::vector<std::string> parents_;
    int cardinality_;
    std::vector<int> parent_cardinalities_;
    Eigen::VectorXd probabilities_;

    int getIndex(const std::vector<int>& parent_values, int value) const;
};

// 贝叶斯网络节点
struct BayesianNode {
    std::string name;
    int cardinality;
    std::vector<std::string> parents;
    std::vector<std::string> children;
    std::shared_ptr<ConditionalProbabilityTable> cpt;
};

// 贝叶斯网络
class BayesianNetwork {
public:
    BayesianNetwork() = default;

    // 网络构建
    void addVariable(const std::string& name, int cardinality);
    void addEdge(const std::string& parent, const std::string& child);
    void setCPT(const std::string& variable, std::shared_ptr<ConditionalProbabilityTable> cpt);

    // 网络查询
    bool hasVariable(const std::string& name) const;
    const BayesianNode& getNode(const std::string& name) const;
    std::vector<std::string> getVariables() const;
    std::vector<std::string> getParents(const std::string& variable) const;
    std::vector<std::string> getChildren(const std::string& variable) const;

    // 拓扑排序
    std::vector<std::string> topologicalSort() const;

    // 检查网络是否有环
    bool isAcyclic() const;

    // 获取马尔可夫毯
    std::vector<std::string> getMarkovBlanket(const std::string& variable) const;

    // 参数学习
    void learnParametersML(const std::vector<std::unordered_map<std::string, int>>& data);
    void learnParametersMAP(const std::vector<std::unordered_map<std::string, int>>& data,
                           double alpha = 1.0);

    // 结构学习
    void learnStructureK2(const std::vector<std::unordered_map<std::string, int>>& data,
                         const std::vector<std::string>& variable_order,
                         int max_parents = 3);

    double computeBICScore(const std::vector<std::unordered_map<std::string, int>>& data) const;

    // 精确推断
    std::unordered_map<int, double> variableElimination(
        const std::string& query_var,
        const std::unordered_map<std::string, int>& evidence) const;

    std::unordered_map<std::string, std::unordered_map<int, double>> beliefPropagation(
        const std::unordered_map<std::string, int>& evidence,
        int max_iterations = 100,
        double tolerance = 1e-6) const;

    // 采样
    std::unordered_map<std::string, int> forwardSample() const;
    std::unordered_map<std::string, int> rejectionSample(
        const std::unordered_map<std::string, int>& evidence) const;

    std::vector<std::unordered_map<std::string, int>> gibbsSampling(
        const std::unordered_map<std::string, int>& evidence,
        int num_samples,
        int burn_in = 100) const;

private:
    std::unordered_map<std::string, BayesianNode> nodes_;

    bool hasCycleDFS(const std::string& node,
                    std::unordered_set<std::string>& visited,
                    std::unordered_set<std::string>& rec_stack) const;

    void topologicalSortUtil(const std::string& node,
                            std::unordered_set<std::string>& visited,
                            std::vector<std::string>& stack) const;
};

// 因子（用于变量消除和信念传播）
class Factor {
public:
    Factor(const std::vector<std::string>& variables,
           const std::vector<int>& cardinalities);

    void setValue(const std::vector<int>& assignment, double value);
    double getValue(const std::vector<int>& assignment) const;

    const std::vector<std::string>& getVariables() const { return variables_; }
    const std::vector<int>& getCardinalities() const { return cardinalities_; }

    // 因子操作
    Factor multiply(const Factor& other) const;
    Factor marginalize(const std::string& variable) const;
    Factor reduce(const std::string& variable, int value) const;
    void normalize();

private:
    std::vector<std::string> variables_;
    std::vector<int> cardinalities_;
    Eigen::VectorXd values_;

    int getIndex(const std::vector<int>& assignment) const;
    std::vector<int> indexToAssignment(int index) const;
};

} // namespace bayesian
} // namespace hala
