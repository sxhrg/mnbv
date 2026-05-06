#pragma once

#include <vector>
#include <memory>
#include <Eigen/Dense>

namespace hala {
namespace bayesian {

// 贝叶斯线性回归
class BayesianLinearRegression {
public:
    BayesianLinearRegression(int num_features, double alpha = 1.0, double beta = 1.0);

    void fit(const Eigen::MatrixXd& X, const Eigen::VectorXd& y);

    Eigen::VectorXd predict(const Eigen::MatrixXd& X_test) const;
    std::pair<Eigen::VectorXd, Eigen::VectorXd> predictWithUncertainty(
        const Eigen::MatrixXd& X_test) const;

    const Eigen::VectorXd& getMean() const { return mean_; }
    const Eigen::MatrixXd& getCovariance() const { return covariance_; }

    double logMarginalLikelihood(const Eigen::MatrixXd& X, const Eigen::VectorXd& y) const;

private:
    int num_features_;
    double alpha_;  // 权重先验精度
    double beta_;   // 噪声精度

    Eigen::VectorXd mean_;
    Eigen::MatrixXd covariance_;
};

// 贝叶斯逻辑回归
class BayesianLogisticRegression {
public:
    BayesianLogisticRegression(int num_features, double alpha = 1.0);

    void fit(const Eigen::MatrixXd& X, const Eigen::VectorXd& y,
            int max_iterations = 100);

    Eigen::VectorXd predictProba(const Eigen::MatrixXd& X_test) const;
    Eigen::VectorXd predict(const Eigen::MatrixXd& X_test) const;

    const Eigen::VectorXd& getMean() const { return mean_; }
    const Eigen::MatrixXd& getCovariance() const { return covariance_; }

private:
    int num_features_;
    double alpha_;

    Eigen::VectorXd mean_;
    Eigen::MatrixXd covariance_;

    double sigmoid(double x) const;
    Eigen::VectorXd sigmoid(const Eigen::VectorXd& x) const;
};

// 贝叶斯神经网络层
class BayesianLayer {
public:
    BayesianLayer(int input_dim, int output_dim, double prior_std = 1.0);

    Eigen::VectorXd forward(const Eigen::VectorXd& input);
    Eigen::VectorXd forwardSample(const Eigen::VectorXd& input);

    void updatePosterior(const Eigen::VectorXd& gradient, double learning_rate);

    double klDivergence() const;

    const Eigen::MatrixXd& getWeightMean() const { return weight_mean_; }
    const Eigen::MatrixXd& getWeightStd() const { return weight_std_; }

private:
    int input_dim_;
    int output_dim_;
    double prior_std_;

    Eigen::MatrixXd weight_mean_;
    Eigen::MatrixXd weight_std_;
    Eigen::VectorXd bias_mean_;
    Eigen::VectorXd bias_std_;

    Eigen::MatrixXd weight_sample_;
    Eigen::VectorXd bias_sample_;

    void sampleWeights();
};

// 贝叶斯神经网络
class BayesianNeuralNetwork {
public:
    BayesianNeuralNetwork();

    void addLayer(int input_dim, int output_dim, double prior_std = 1.0);

    Eigen::VectorXd forward(const Eigen::VectorXd& input);
    Eigen::VectorXd forwardSample(const Eigen::VectorXd& input);

    void train(const std::vector<Eigen::VectorXd>& X,
              const std::vector<Eigen::VectorXd>& y,
              int num_epochs = 100,
              int num_samples = 10,
              double learning_rate = 0.01);

    std::pair<Eigen::VectorXd, Eigen::VectorXd> predictWithUncertainty(
        const Eigen::VectorXd& input,
        int num_samples = 100) const;

    double computeELBO(const std::vector<Eigen::VectorXd>& X,
                      const std::vector<Eigen::VectorXd>& y,
                      int num_samples = 10) const;

private:
    std::vector<std::shared_ptr<BayesianLayer>> layers_;

    double computeLoss(const Eigen::VectorXd& pred, const Eigen::VectorXd& target) const;
};

// 潜在狄利克雷分配（LDA）
class LatentDirichletAllocation {
public:
    LatentDirichletAllocation(int num_topics, int num_words,
                             double alpha = 0.1, double beta = 0.01);

    void fit(const std::vector<std::vector<int>>& documents,
            int num_iterations = 1000);

    Eigen::MatrixXd getTopicWordDistribution() const;
    Eigen::MatrixXd getDocumentTopicDistribution() const;

    std::vector<int> inferTopics(const std::vector<int>& document,
                                 int num_iterations = 100) const;

    double perplexity(const std::vector<std::vector<int>>& documents) const;

private:
    int num_topics_;
    int num_words_;
    double alpha_;
    double beta_;

    Eigen::MatrixXd topic_word_count_;
    Eigen::VectorXd topic_count_;
    std::vector<Eigen::VectorXd> doc_topic_count_;

    std::vector<std::vector<int>> topic_assignments_;

    void initializeTopics(const std::vector<std::vector<int>>& documents);
    int sampleTopic(int doc_id, int word_id, int word);
};

// 贝叶斯异常检测
class BayesianAnomalyDetector {
public:
    BayesianAnomalyDetector(int dim);

    void fit(const std::vector<Eigen::VectorXd>& X);

    std::vector<double> anomalyScore(const std::vector<Eigen::VectorXd>& X) const;
    std::vector<bool> detectAnomalies(const std::vector<Eigen::VectorXd>& X,
                                     double threshold = 3.0) const;

    double computeLogLikelihood(const Eigen::VectorXd& x) const;

private:
    int dim_;
    Eigen::VectorXd mean_;
    Eigen::MatrixXd covariance_;
    Eigen::MatrixXd precision_;

    void estimatePosterior(const std::vector<Eigen::VectorXd>& X);
};

// 贝叶斯变点检测
class BayesianChangePointDetection {
public:
    BayesianChangePointDetection(double hazard_rate = 0.01);

    std::vector<double> detectChangePoints(const Eigen::VectorXd& data);

    std::vector<int> getChangePointIndices(double threshold = 0.5) const;

private:
    double hazard_rate_;
    std::vector<double> change_point_probs_;

    double studentT(double x, double mu, double sigma, double nu) const;
};

// 贝叶斯时间序列模型
class BayesianTimeSeries {
public:
    BayesianTimeSeries(int order = 1);

    void fit(const Eigen::VectorXd& data);

    Eigen::VectorXd forecast(int horizon) const;
    std::pair<Eigen::VectorXd, Eigen::VectorXd> forecastWithUncertainty(
        int horizon,
        int num_samples = 1000) const;

    const Eigen::VectorXd& getCoefficients() const { return coefficients_; }
    double getNoiseVariance() const { return noise_variance_; }

private:
    int order_;
    Eigen::VectorXd coefficients_;
    double noise_variance_;
    Eigen::VectorXd data_;

    Eigen::MatrixXd coefficient_covariance_;
};

// 贝叶斯非参数模型
class DirichletProcessMixture {
public:
    DirichletProcessMixture(int max_components, double alpha = 1.0);

    void fit(const std::vector<Eigen::VectorXd>& X, int num_iterations = 1000);

    std::vector<int> predict(const std::vector<Eigen::VectorXd>& X) const;

    int getNumComponents() const;
    std::vector<Eigen::VectorXd> getComponentMeans() const;
    std::vector<Eigen::MatrixXd> getComponentCovariances() const;

private:
    int max_components_;
    double alpha_;

    std::vector<int> assignments_;
    std::vector<Eigen::VectorXd> component_means_;
    std::vector<Eigen::MatrixXd> component_covariances_;
    std::vector<int> component_counts_;

    void initializeClusters(const std::vector<Eigen::VectorXd>& X);
    int sampleComponent(const Eigen::VectorXd& x);
    void updateComponents(const std::vector<Eigen::VectorXd>& X);
};

} // namespace bayesian
} // namespace hala
