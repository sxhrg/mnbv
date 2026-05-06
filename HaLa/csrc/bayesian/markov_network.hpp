#pragma once

#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <memory>
#include <Eigen/Dense>

namespace hala {
namespace bayesian {

// 势函数（Potential Function）
class Potential {
public:
    Potential(const std::vector<std::string>& variables,
             const std::vector<int>& cardinalities);

    void setValue(const std::vector<int>& assignment, double value);
    double getValue(const std::vector<int>& assignment) const;

    const std::vector<std::string>& getVariables() const { return variables_; }
    const std::vector<int>& getCardinalities() const { return cardinalities_; }

    Potential multiply(const Potential& other) const;
    Potential marginalize(const std::string& variable) const;
    void normalize();

private:
    std::vector<std::string> variables_;
    std::vector<int> cardinalities_;
    Eigen::VectorXd values_;

    int getIndex(const std::vector<int>& assignment) const;
    std::vector<int> indexToAssignment(int index) const;
};

// 马尔可夫网络（无向图模型）
class MarkovNetwork {
public:
    MarkovNetwork() = default;

    void addVariable(const std::string& name, int cardinality);
    void addEdge(const std::string& var1, const std::string& var2);
    void addClique(const std::vector<std::string>& variables,
                   std::shared_ptr<Potential> potential);

    // 推断
    std::unordered_map<int, double> inferVariable(
        const std::string& query_var,
        const std::unordered_map<std::string, int>& evidence) const;

    std::unordered_map<std::string, std::unordered_map<int, double>> loopyBeliefPropagation(
        const std::unordered_map<std::string, int>& evidence,
        int max_iterations = 100,
        double tolerance = 1e-6) const;

    // Gibbs采样
    std::vector<std::unordered_map<std::string, int>> gibbsSampling(
        const std::unordered_map<std::string, int>& evidence,
        int num_samples,
        int burn_in = 100) const;

    // 参数学习
    void learnParameters(const std::vector<std::unordered_map<std::string, int>>& data,
                        double learning_rate = 0.01,
                        int max_iterations = 1000);

private:
    std::unordered_map<std::string, int> variables_;
    std::unordered_map<std::string, std::vector<std::string>> adjacency_;
    std::vector<std::shared_ptr<Potential>> potentials_;

    std::vector<std::string> getNeighbors(const std::string& variable) const;
};

// 条件随机场（CRF）
class ConditionalRandomField {
public:
    ConditionalRandomField(int num_states, int num_features);

    // 特征函数
    void addFeature(const std::string& name,
                   std::function<double(int, int, const Eigen::VectorXd&, int)> func);

    // 训练
    void train(const std::vector<std::vector<Eigen::VectorXd>>& sequences,
              const std::vector<std::vector<int>>& labels,
              double learning_rate = 0.01,
              int max_iterations = 100);

    // 推断（Viterbi算法）
    std::vector<int> predict(const std::vector<Eigen::VectorXd>& sequence) const;

    // 前向-后向算法
    double computeLogLikelihood(const std::vector<Eigen::VectorXd>& sequence,
                               const std::vector<int>& labels) const;

    Eigen::MatrixXd computeMarginals(const std::vector<Eigen::VectorXd>& sequence) const;

private:
    int num_states_;
    int num_features_;
    Eigen::VectorXd weights_;

    struct Feature {
        std::string name;
        std::function<double(int, int, const Eigen::VectorXd&, int)> func;
    };

    std::vector<Feature> features_;

    double computeFeatureScore(int prev_state, int curr_state,
                              const Eigen::VectorXd& observation, int position) const;

    Eigen::MatrixXd forwardAlgorithm(const std::vector<Eigen::VectorXd>& sequence) const;
    Eigen::MatrixXd backwardAlgorithm(const std::vector<Eigen::VectorXd>& sequence) const;
};

// 隐马尔可夫模型（HMM）
class HiddenMarkovModel {
public:
    HiddenMarkovModel(int num_states, int num_observations);

    // 设置参数
    void setInitialProbabilities(const Eigen::VectorXd& pi);
    void setTransitionMatrix(const Eigen::MatrixXd& A);
    void setEmissionMatrix(const Eigen::MatrixXd& B);

    // 推断
    std::vector<int> viterbi(const std::vector<int>& observations) const;
    Eigen::MatrixXd forward(const std::vector<int>& observations) const;
    Eigen::MatrixXd backward(const std::vector<int>& observations) const;

    // 学习（Baum-Welch算法）
    void baumWelch(const std::vector<std::vector<int>>& sequences,
                   int max_iterations = 100,
                   double tolerance = 1e-6);

    double logLikelihood(const std::vector<int>& observations) const;

    const Eigen::VectorXd& getInitialProbabilities() const { return pi_; }
    const Eigen::MatrixXd& getTransitionMatrix() const { return A_; }
    const Eigen::MatrixXd& getEmissionMatrix() const { return B_; }

private:
    int num_states_;
    int num_observations_;

    Eigen::VectorXd pi_;  // 初始概率
    Eigen::MatrixXd A_;   // 转移矩阵
    Eigen::MatrixXd B_;   // 发射矩阵

    void normalizeRows(Eigen::MatrixXd& matrix);
};

// 动态贝叶斯网络（DBN）
class DynamicBayesianNetwork {
public:
    DynamicBayesianNetwork() = default;

    // 添加变量（时间片内）
    void addVariable(const std::string& name, int cardinality);

    // 添加时间片内的边
    void addIntraEdge(const std::string& parent, const std::string& child);

    // 添加时间片间的边
    void addInterEdge(const std::string& parent, const std::string& child);

    // 设置CPT
    void setInitialCPT(const std::string& variable,
                      std::shared_ptr<Potential> cpt);

    void setTransitionCPT(const std::string& variable,
                         std::shared_ptr<Potential> cpt);

    // 推断
    std::vector<std::unordered_map<std::string, std::unordered_map<int, double>>>
    forwardFiltering(const std::vector<std::unordered_map<std::string, int>>& observations,
                    int num_time_steps) const;

    std::vector<std::unordered_map<std::string, std::unordered_map<int, double>>>
    forwardBackward(const std::vector<std::unordered_map<std::string, int>>& observations) const;

    // Viterbi算法
    std::vector<std::unordered_map<std::string, int>>
    viterbi(const std::vector<std::unordered_map<std::string, int>>& observations) const;

private:
    std::unordered_map<std::string, int> variables_;
    std::unordered_map<std::string, std::vector<std::string>> intra_edges_;
    std::unordered_map<std::string, std::vector<std::string>> inter_edges_;
    std::unordered_map<std::string, std::shared_ptr<Potential>> initial_cpts_;
    std::unordered_map<std::string, std::shared_ptr<Potential>> transition_cpts_;
};

} // namespace bayesian
} // namespace hala
