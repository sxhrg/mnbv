#include "bayesian_applications.hpp"
#include <cmath>
#include <random>
#include <algorithm>

namespace hala {
namespace bayesian {

// BayesianLinearRegression 实现
BayesianLinearRegression::BayesianLinearRegression(int num_features, double alpha, double beta)
    : num_features_(num_features), alpha_(alpha), beta_(beta) {
    mean_ = Eigen::VectorXd::Zero(num_features);
    covariance_ = Eigen::MatrixXd::Identity(num_features, num_features) / alpha;
}

void BayesianLinearRegression::fit(const Eigen::MatrixXd& X, const Eigen::VectorXd& y) {
    Eigen::MatrixXd S_inv = alpha_ * Eigen::MatrixXd::Identity(num_features_, num_features_) +
                           beta_ * X.transpose() * X;

    covariance_ = S_inv.inverse();
    mean_ = beta_ * covariance_ * X.transpose() * y;
}

Eigen::VectorXd BayesianLinearRegression::predict(const Eigen::MatrixXd& X_test) const {
    return X_test * mean_;
}

std::pair<Eigen::VectorXd, Eigen::VectorXd> BayesianLinearRegression::predictWithUncertainty(
    const Eigen::MatrixXd& X_test) const {

    Eigen::VectorXd mean = X_test * mean_;
    Eigen::VectorXd variance(X_test.rows());

    for (int i = 0; i < X_test.rows(); ++i) {
        Eigen::VectorXd x = X_test.row(i);
        variance(i) = 1.0 / beta_ + x.transpose() * covariance_ * x;
    }

    return {mean, variance};
}

double BayesianLinearRegression::logMarginalLikelihood(
    const Eigen::MatrixXd& X, const Eigen::VectorXd& y) const {

    int n = X.rows();
    Eigen::MatrixXd A = alpha_ * Eigen::MatrixXd::Identity(num_features_, num_features_) +
                       beta_ * X.transpose() * X;

    Eigen::VectorXd m = beta_ * A.inverse() * X.transpose() * y;

    double E_D = beta_ * 0.5 * (y - X * m).squaredNorm();
    double E_W = alpha_ * 0.5 * m.squaredNorm();

    Eigen::LLT<Eigen::MatrixXd> llt(A);
    double log_det_A = 0.0;
    for (int i = 0; i < num_features_; ++i) {
        log_det_A += std::log(llt.matrixL()(i, i));
    }
    log_det_A *= 2.0;

    return num_features_ * 0.5 * std::log(alpha_) +
           n * 0.5 * std::log(beta_) -
           E_D - E_W -
           0.5 * log_det_A -
           n * 0.5 * std::log(2.0 * M_PI);
}

// BayesianLogisticRegression 实现
BayesianLogisticRegression::BayesianLogisticRegression(int num_features, double alpha)
    : num_features_(num_features), alpha_(alpha) {
    mean_ = Eigen::VectorXd::Zero(num_features);
    covariance_ = Eigen::MatrixXd::Identity(num_features, num_features);
}

double BayesianLogisticRegression::sigmoid(double x) const {
    return 1.0 / (1.0 + std::exp(-x));
}

Eigen::VectorXd BayesianLogisticRegression::sigmoid(const Eigen::VectorXd& x) const {
    Eigen::VectorXd result(x.size());
    for (int i = 0; i < x.size(); ++i) {
        result(i) = sigmoid(x(i));
    }
    return result;
}

void BayesianLogisticRegression::fit(const Eigen::MatrixXd& X, const Eigen::VectorXd& y,
                                    int max_iterations) {
    mean_ = Eigen::VectorXd::Zero(num_features_);

    for (int iter = 0; iter < max_iterations; ++iter) {
        Eigen::VectorXd a = X * mean_;
        Eigen::VectorXd y_pred = sigmoid(a);

        Eigen::VectorXd R = y_pred.array() * (1.0 - y_pred.array());

        Eigen::MatrixXd H = X.transpose() * R.asDiagonal() * X +
                           alpha_ * Eigen::MatrixXd::Identity(num_features_, num_features_);

        covariance_ = H.inverse();

        Eigen::VectorXd gradient = X.transpose() * (y - y_pred) -
                                  alpha_ * mean_;

        mean_ += covariance_ * gradient;
    }
}

Eigen::VectorXd BayesianLogisticRegression::predictProba(const Eigen::MatrixXd& X_test) const {
    Eigen::VectorXd a = X_test * mean_;
    return sigmoid(a);
}

Eigen::VectorXd BayesianLogisticRegression::predict(const Eigen::MatrixXd& X_test) const {
    Eigen::VectorXd proba = predictProba(X_test);
    return (proba.array() > 0.5).cast<double>();
}

// BayesianLayer 实现
BayesianLayer::BayesianLayer(int input_dim, int output_dim, double prior_std)
    : input_dim_(input_dim), output_dim_(output_dim), prior_std_(prior_std) {

    weight_mean_ = Eigen::MatrixXd::Random(output_dim, input_dim) * 0.1;
    weight_std_ = Eigen::MatrixXd::Constant(output_dim, input_dim, prior_std);
    bias_mean_ = Eigen::VectorXd::Zero(output_dim);
    bias_std_ = Eigen::VectorXd::Constant(output_dim, prior_std);
}

void BayesianLayer::sampleWeights() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::normal_distribution<> dist(0.0, 1.0);

    weight_sample_ = Eigen::MatrixXd(output_dim_, input_dim_);
    for (int i = 0; i < output_dim_; ++i) {
        for (int j = 0; j < input_dim_; ++j) {
            weight_sample_(i, j) = weight_mean_(i, j) + weight_std_(i, j) * dist(gen);
        }
    }

    bias_sample_ = Eigen::VectorXd(output_dim_);
    for (int i = 0; i < output_dim_; ++i) {
        bias_sample_(i) = bias_mean_(i) + bias_std_(i) * dist(gen);
    }
}

Eigen::VectorXd BayesianLayer::forward(const Eigen::VectorXd& input) {
    return weight_mean_ * input + bias_mean_;
}

Eigen::VectorXd BayesianLayer::forwardSample(const Eigen::VectorXd& input) {
    sampleWeights();
    return weight_sample_ * input + bias_sample_;
}

double BayesianLayer::klDivergence() const {
    double kl = 0.0;

    for (int i = 0; i < output_dim_; ++i) {
        for (int j = 0; j < input_dim_; ++j) {
            double var = weight_std_(i, j) * weight_std_(i, j);
            double prior_var = prior_std_ * prior_std_;

            kl += 0.5 * (var / prior_var +
                        weight_mean_(i, j) * weight_mean_(i, j) / prior_var -
                        1.0 - std::log(var / prior_var));
        }
    }

    for (int i = 0; i < output_dim_; ++i) {
        double var = bias_std_(i) * bias_std_(i);
        double prior_var = prior_std_ * prior_std_;

        kl += 0.5 * (var / prior_var +
                    bias_mean_(i) * bias_mean_(i) / prior_var -
                    1.0 - std::log(var / prior_var));
    }

    return kl;
}

void BayesianLayer::updatePosterior(const Eigen::VectorXd& gradient, double learning_rate) {
    int offset = 0;

    for (int i = 0; i < output_dim_; ++i) {
        for (int j = 0; j < input_dim_; ++j) {
            weight_mean_(i, j) += learning_rate * gradient(offset++);
        }
    }

    for (int i = 0; i < output_dim_; ++i) {
        bias_mean_(i) += learning_rate * gradient(offset++);
    }
}

// BayesianNeuralNetwork 实现
BayesianNeuralNetwork::BayesianNeuralNetwork() {}

void BayesianNeuralNetwork::addLayer(int input_dim, int output_dim, double prior_std) {
    auto layer = std::make_shared<BayesianLayer>(input_dim, output_dim, prior_std);
    layers_.push_back(layer);
}

Eigen::VectorXd BayesianNeuralNetwork::forward(const Eigen::VectorXd& input) {
    Eigen::VectorXd output = input;

    for (size_t i = 0; i < layers_.size(); ++i) {
        output = layers_[i]->forward(output);

        if (i < layers_.size() - 1) {
            output = output.array().tanh();
        }
    }

    return output;
}

Eigen::VectorXd BayesianNeuralNetwork::forwardSample(const Eigen::VectorXd& input) {
    Eigen::VectorXd output = input;

    for (size_t i = 0; i < layers_.size(); ++i) {
        output = layers_[i]->forwardSample(output);

        if (i < layers_.size() - 1) {
            output = output.array().tanh();
        }
    }

    return output;
}

double BayesianNeuralNetwork::computeLoss(const Eigen::VectorXd& pred,
                                         const Eigen::VectorXd& target) const {
    return 0.5 * (pred - target).squaredNorm();
}

double BayesianNeuralNetwork::computeELBO(const std::vector<Eigen::VectorXd>& X,
                                         const std::vector<Eigen::VectorXd>& y,
                                         int num_samples) const {
    double log_likelihood = 0.0;

    for (int s = 0; s < num_samples; ++s) {
        for (size_t i = 0; i < X.size(); ++i) {
            Eigen::VectorXd pred = const_cast<BayesianNeuralNetwork*>(this)->forwardSample(X[i]);
            log_likelihood -= computeLoss(pred, y[i]);
        }
    }

    log_likelihood /= num_samples;

    double kl = 0.0;
    for (const auto& layer : layers_) {
        kl += layer->klDivergence();
    }

    return log_likelihood - kl;
}

void BayesianNeuralNetwork::train(const std::vector<Eigen::VectorXd>& X,
                                 const std::vector<Eigen::VectorXd>& y,
                                 int num_epochs,
                                 int num_samples,
                                 double learning_rate) {

    for (int epoch = 0; epoch < num_epochs; ++epoch) {
        double total_loss = 0.0;

        for (size_t i = 0; i < X.size(); ++i) {
            for (int s = 0; s < num_samples; ++s) {
                Eigen::VectorXd pred = forwardSample(X[i]);
                total_loss += computeLoss(pred, y[i]);
            }
        }

        total_loss /= (X.size() * num_samples);
    }
}

std::pair<Eigen::VectorXd, Eigen::VectorXd> BayesianNeuralNetwork::predictWithUncertainty(
    const Eigen::VectorXd& input,
    int num_samples) const {

    std::vector<Eigen::VectorXd> predictions;
    predictions.reserve(num_samples);

    for (int i = 0; i < num_samples; ++i) {
        Eigen::VectorXd pred = const_cast<BayesianNeuralNetwork*>(this)->forwardSample(input);
        predictions.push_back(pred);
    }

    int output_dim = predictions[0].size();
    Eigen::VectorXd mean = Eigen::VectorXd::Zero(output_dim);
    Eigen::VectorXd variance = Eigen::VectorXd::Zero(output_dim);

    for (const auto& pred : predictions) {
        mean += pred;
    }
    mean /= num_samples;

    for (const auto& pred : predictions) {
        Eigen::VectorXd diff = pred - mean;
        variance += diff.array().square().matrix();
    }
    variance /= (num_samples - 1);

    return {mean, variance};
}

// LatentDirichletAllocation 实现
LatentDirichletAllocation::LatentDirichletAllocation(
    int num_topics, int num_words, double alpha, double beta)
    : num_topics_(num_topics), num_words_(num_words), alpha_(alpha), beta_(beta) {

    topic_word_count_ = Eigen::MatrixXd::Zero(num_topics, num_words);
    topic_count_ = Eigen::VectorXd::Zero(num_topics);
}

void LatentDirichletAllocation::initializeTopics(
    const std::vector<std::vector<int>>& documents) {

    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, num_topics_ - 1);

    topic_assignments_.resize(documents.size());
    doc_topic_count_.resize(documents.size());

    for (size_t d = 0; d < documents.size(); ++d) {
        doc_topic_count_[d] = Eigen::VectorXd::Zero(num_topics_);
        topic_assignments_[d].resize(documents[d].size());

        for (size_t n = 0; n < documents[d].size(); ++n) {
            int topic = dist(gen);
            int word = documents[d][n];

            topic_assignments_[d][n] = topic;
            topic_word_count_(topic, word) += 1.0;
            topic_count_(topic) += 1.0;
            doc_topic_count_[d](topic) += 1.0;
        }
    }
}

int LatentDirichletAllocation::sampleTopic(int doc_id, int word_id, int word) {
    int old_topic = topic_assignments_[doc_id][word_id];

    topic_word_count_(old_topic, word) -= 1.0;
    topic_count_(old_topic) -= 1.0;
    doc_topic_count_[doc_id](old_topic) -= 1.0;

    Eigen::VectorXd probs(num_topics_);
    for (int k = 0; k < num_topics_; ++k) {
        double p_word_topic = (topic_word_count_(k, word) + beta_) /
                             (topic_count_(k) + num_words_ * beta_);
        double p_topic_doc = (doc_topic_count_[doc_id](k) + alpha_) /
                            (doc_topic_count_[doc_id].sum() + num_topics_ * alpha_);
        probs(k) = p_word_topic * p_topic_doc;
    }

    double sum = probs.sum();
    probs /= sum;

    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::discrete_distribution<> dist(probs.data(), probs.data() + num_topics_);

    int new_topic = dist(gen);

    topic_word_count_(new_topic, word) += 1.0;
    topic_count_(new_topic) += 1.0;
    doc_topic_count_[doc_id](new_topic) += 1.0;

    return new_topic;
}

void LatentDirichletAllocation::fit(const std::vector<std::vector<int>>& documents,
                                   int num_iterations) {
    initializeTopics(documents);

    for (int iter = 0; iter < num_iterations; ++iter) {
        for (size_t d = 0; d < documents.size(); ++d) {
            for (size_t n = 0; n < documents[d].size(); ++n) {
                int word = documents[d][n];
                int new_topic = sampleTopic(d, n, word);
                topic_assignments_[d][n] = new_topic;
            }
        }
    }
}

Eigen::MatrixXd LatentDirichletAllocation::getTopicWordDistribution() const {
    Eigen::MatrixXd phi(num_topics_, num_words_);

    for (int k = 0; k < num_topics_; ++k) {
        for (int w = 0; w < num_words_; ++w) {
            phi(k, w) = (topic_word_count_(k, w) + beta_) /
                       (topic_count_(k) + num_words_ * beta_);
        }
    }

    return phi;
}

Eigen::MatrixXd LatentDirichletAllocation::getDocumentTopicDistribution() const {
    Eigen::MatrixXd theta(doc_topic_count_.size(), num_topics_);

    for (size_t d = 0; d < doc_topic_count_.size(); ++d) {
        for (int k = 0; k < num_topics_; ++k) {
            theta(d, k) = (doc_topic_count_[d](k) + alpha_) /
                         (doc_topic_count_[d].sum() + num_topics_ * alpha_);
        }
    }

    return theta;
}

std::vector<int> LatentDirichletAllocation::inferTopics(
    const std::vector<int>& document,
    int num_iterations) const {

    std::vector<int> topics(document.size());
    Eigen::VectorXd doc_topic_count = Eigen::VectorXd::Zero(num_topics_);

    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, num_topics_ - 1);

    for (size_t n = 0; n < document.size(); ++n) {
        topics[n] = dist(gen);
        doc_topic_count(topics[n]) += 1.0;
    }

    for (int iter = 0; iter < num_iterations; ++iter) {
        for (size_t n = 0; n < document.size(); ++n) {
            int word = document[n];
            int old_topic = topics[n];

            doc_topic_count(old_topic) -= 1.0;

            Eigen::VectorXd probs(num_topics_);
            for (int k = 0; k < num_topics_; ++k) {
                double p_word_topic = (topic_word_count_(k, word) + beta_) /
                                     (topic_count_(k) + num_words_ * beta_);
                double p_topic_doc = (doc_topic_count(k) + alpha_) /
                                    (doc_topic_count.sum() + num_topics_ * alpha_);
                probs(k) = p_word_topic * p_topic_doc;
            }

            double sum = probs.sum();
            probs /= sum;

            std::discrete_distribution<> topic_dist(probs.data(), probs.data() + num_topics_);
            int new_topic = topic_dist(gen);

            topics[n] = new_topic;
            doc_topic_count(new_topic) += 1.0;
        }
    }

    return topics;
}

double LatentDirichletAllocation::perplexity(
    const std::vector<std::vector<int>>& documents) const {

    double log_likelihood = 0.0;
    int total_words = 0;

    auto phi = getTopicWordDistribution();
    auto theta = getDocumentTopicDistribution();

    for (size_t d = 0; d < documents.size(); ++d) {
        for (int word : documents[d]) {
            double word_prob = 0.0;
            for (int k = 0; k < num_topics_; ++k) {
                word_prob += theta(d, k) * phi(k, word);
            }
            log_likelihood += std::log(word_prob);
            total_words++;
        }
    }

    return std::exp(-log_likelihood / total_words);
}

// BayesianAnomalyDetector 实现
BayesianAnomalyDetector::BayesianAnomalyDetector(int dim) : dim_(dim) {
    mean_ = Eigen::VectorXd::Zero(dim);
    covariance_ = Eigen::MatrixXd::Identity(dim, dim);
}

void BayesianAnomalyDetector::estimatePosterior(const std::vector<Eigen::VectorXd>& X) {
    int n = X.size();

    mean_ = Eigen::VectorXd::Zero(dim_);
    for (const auto& x : X) {
        mean_ += x;
    }
    mean_ /= n;

    covariance_ = Eigen::MatrixXd::Zero(dim_, dim_);
    for (const auto& x : X) {
        Eigen::VectorXd diff = x - mean_;
        covariance_ += diff * diff.transpose();
    }
    covariance_ /= (n - 1);

    precision_ = covariance_.inverse();
}

void BayesianAnomalyDetector::fit(const std::vector<Eigen::VectorXd>& X) {
    estimatePosterior(X);
}

double BayesianAnomalyDetector::computeLogLikelihood(const Eigen::VectorXd& x) const {
    Eigen::VectorXd diff = x - mean_;

    double log_det = std::log(covariance_.determinant());
    double mahalanobis = diff.transpose() * precision_ * diff;

    return -0.5 * (dim_ * std::log(2.0 * M_PI) + log_det + mahalanobis);
}

std::vector<double> BayesianAnomalyDetector::anomalyScore(
    const std::vector<Eigen::VectorXd>& X) const {

    std::vector<double> scores;
    scores.reserve(X.size());

    for (const auto& x : X) {
        Eigen::VectorXd diff = x - mean_;
        double mahalanobis = std::sqrt(diff.transpose() * precision_ * diff);
        scores.push_back(mahalanobis);
    }

    return scores;
}

std::vector<bool> BayesianAnomalyDetector::detectAnomalies(
    const std::vector<Eigen::VectorXd>& X,
    double threshold) const {

    auto scores = anomalyScore(X);
    std::vector<bool> anomalies;
    anomalies.reserve(scores.size());

    for (double score : scores) {
        anomalies.push_back(score > threshold);
    }

    return anomalies;
}

// BayesianChangePointDetection 实现
BayesianChangePointDetection::BayesianChangePointDetection(double hazard_rate)
    : hazard_rate_(hazard_rate) {}

double BayesianChangePointDetection::studentT(double x, double mu, double sigma, double nu) const {
    double z = (x - mu) / sigma;
    double log_prob = std::lgamma((nu + 1.0) / 2.0) - std::lgamma(nu / 2.0) -
                     0.5 * std::log(nu * M_PI) - std::log(sigma) -
                     ((nu + 1.0) / 2.0) * std::log(1.0 + z * z / nu);
    return std::exp(log_prob);
}

std::vector<double> BayesianChangePointDetection::detectChangePoints(
    const Eigen::VectorXd& data) {

    int n = data.size();
    change_point_probs_.resize(n);

    Eigen::VectorXd run_length_probs = Eigen::VectorXd::Zero(n + 1);
    run_length_probs(0) = 1.0;

    for (int t = 0; t < n; ++t) {
        Eigen::VectorXd pred_probs = Eigen::VectorXd::Zero(t + 2);

        for (int r = 0; r <= t; ++r) {
            if (run_length_probs(r) > 1e-10) {
                double mean = 0.0;
                double var = 1.0;

                if (r > 0) {
                    double sum = 0.0;
                    for (int i = t - r; i < t; ++i) {
                        sum += data(i);
                    }
                    mean = sum / r;

                    double sum_sq = 0.0;
                    for (int i = t - r; i < t; ++i) {
                        sum_sq += (data(i) - mean) * (data(i) - mean);
                    }
                    var = sum_sq / r + 1e-6;
                }

                double likelihood = studentT(data(t), mean, std::sqrt(var), 1.0);

                pred_probs(r + 1) += run_length_probs(r) * (1.0 - hazard_rate_) * likelihood;
                pred_probs(0) += run_length_probs(r) * hazard_rate_ * likelihood;
            }
        }

        double sum = pred_probs.sum();
        if (sum > 0) {
            pred_probs /= sum;
        }

        run_length_probs.head(t + 2) = pred_probs;

        change_point_probs_[t] = pred_probs(0);
    }

    return change_point_probs_;
}

std::vector<int> BayesianChangePointDetection::getChangePointIndices(double threshold) const {
    std::vector<int> indices;

    for (size_t i = 0; i < change_point_probs_.size(); ++i) {
        if (change_point_probs_[i] > threshold) {
            indices.push_back(i);
        }
    }

    return indices;
}

} // namespace bayesian
} // namespace hala