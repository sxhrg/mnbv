#include "markov_network.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <limits>

namespace hala {
namespace bayesian {

// Potential 实现
Potential::Potential(const std::vector<std::string>& variables,
                    const std::vector<int>& cardinalities)
    : variables_(variables), cardinalities_(cardinalities) {

    if (variables.size() != cardinalities.size()) {
        throw std::invalid_argument("Variables and cardinalities size mismatch");
    }

    int size = 1;
    for (int card : cardinalities) {
        size *= card;
    }

    values_ = Eigen::VectorXd::Ones(size);
}

int Potential::getIndex(const std::vector<int>& assignment) const {
    int index = 0;
    int multiplier = 1;

    for (size_t i = 0; i < assignment.size(); ++i) {
        index += assignment[i] * multiplier;
        multiplier *= cardinalities_[i];
    }

    return index;
}

std::vector<int> Potential::indexToAssignment(int index) const {
    std::vector<int> assignment(variables_.size());

    for (size_t i = 0; i < variables_.size(); ++i) {
        assignment[i] = index % cardinalities_[i];
        index /= cardinalities_[i];
    }

    return assignment;
}

void Potential::setValue(const std::vector<int>& assignment, double value) {
    int index = getIndex(assignment);
    values_(index) = value;
}

double Potential::getValue(const std::vector<int>& assignment) const {
    int index = getIndex(assignment);
    return values_(index);
}

Potential Potential::multiply(const Potential& other) const {
    std::vector<std::string> new_vars;
    std::vector<int> new_cards;
    std::unordered_map<std::string, int> var_to_idx;

    for (size_t i = 0; i < variables_.size(); ++i) {
        new_vars.push_back(variables_[i]);
        new_cards.push_back(cardinalities_[i]);
        var_to_idx[variables_[i]] = i;
    }

    for (size_t i = 0; i < other.variables_.size(); ++i) {
        if (var_to_idx.find(other.variables_[i]) == var_to_idx.end()) {
            new_vars.push_back(other.variables_[i]);
            new_cards.push_back(other.cardinalities_[i]);
            var_to_idx[other.variables_[i]] = new_vars.size() - 1;
        }
    }

    Potential result(new_vars, new_cards);

    int total_size = 1;
    for (int card : new_cards) {
        total_size *= card;
    }

    for (int i = 0; i < total_size; ++i) {
        auto assignment = result.indexToAssignment(i);

        std::vector<int> assign1, assign2;
        for (const auto& var : variables_) {
            assign1.push_back(assignment[var_to_idx[var]]);
        }
        for (const auto& var : other.variables_) {
            assign2.push_back(assignment[var_to_idx[var]]);
        }

        double val = getValue(assign1) * other.getValue(assign2);
        result.setValue(assignment, val);
    }

    return result;
}

void Potential::normalize() {
    double sum = values_.sum();
    if (sum > 0) {
        values_ /= sum;
    }
}

// HiddenMarkovModel 实现
HiddenMarkovModel::HiddenMarkovModel(int num_states, int num_observations)
    : num_states_(num_states), num_observations_(num_observations) {

    pi_ = Eigen::VectorXd::Constant(num_states, 1.0 / num_states);
    A_ = Eigen::MatrixXd::Constant(num_states, num_states, 1.0 / num_states);
    B_ = Eigen::MatrixXd::Constant(num_states, num_observations, 1.0 / num_observations);
}

void HiddenMarkovModel::setInitialProbabilities(const Eigen::VectorXd& pi) {
    if (pi.size() != num_states_) {
        throw std::invalid_argument("Initial probabilities size mismatch");
    }
    pi_ = pi;
}

void HiddenMarkovModel::setTransitionMatrix(const Eigen::MatrixXd& A) {
    if (A.rows() != num_states_ || A.cols() != num_states_) {
        throw std::invalid_argument("Transition matrix size mismatch");
    }
    A_ = A;
}

void HiddenMarkovModel::setEmissionMatrix(const Eigen::MatrixXd& B) {
    if (B.rows() != num_states_ || B.cols() != num_observations_) {
        throw std::invalid_argument("Emission matrix size mismatch");
    }
    B_ = B;
}

std::vector<int> HiddenMarkovModel::viterbi(const std::vector<int>& observations) const {
    int T = observations.size();

    Eigen::MatrixXd delta(num_states_, T);
    Eigen::MatrixXi psi(num_states_, T);

    // 初始化
    for (int i = 0; i < num_states_; ++i) {
        delta(i, 0) = std::log(pi_(i)) + std::log(B_(i, observations[0]));
        psi(i, 0) = 0;
    }

    // 递归
    for (int t = 1; t < T; ++t) {
        for (int j = 0; j < num_states_; ++j) {
            double max_val = -std::numeric_limits<double>::infinity();
            int max_state = 0;

            for (int i = 0; i < num_states_; ++i) {
                double val = delta(i, t - 1) + std::log(A_(i, j));
                if (val > max_val) {
                    max_val = val;
                    max_state = i;
                }
            }

            delta(j, t) = max_val + std::log(B_(j, observations[t]));
            psi(j, t) = max_state;
        }
    }

    // 回溯
    std::vector<int> path(T);
    double max_val = -std::numeric_limits<double>::infinity();
    for (int i = 0; i < num_states_; ++i) {
        if (delta(i, T - 1) > max_val) {
            max_val = delta(i, T - 1);
            path[T - 1] = i;
        }
    }

    for (int t = T - 2; t >= 0; --t) {
        path[t] = psi(path[t + 1], t + 1);
    }

    return path;
}

Eigen::MatrixXd HiddenMarkovModel::forward(const std::vector<int>& observations) const {
    int T = observations.size();
    Eigen::MatrixXd alpha(num_states_, T);

    // 初始化
    for (int i = 0; i < num_states_; ++i) {
        alpha(i, 0) = pi_(i) * B_(i, observations[0]);
    }

    // 递归
    for (int t = 1; t < T; ++t) {
        for (int j = 0; j < num_states_; ++j) {
            double sum = 0.0;
            for (int i = 0; i < num_states_; ++i) {
                sum += alpha(i, t - 1) * A_(i, j);
            }
            alpha(j, t) = sum * B_(j, observations[t]);
        }
    }

    return alpha;
}

Eigen::MatrixXd HiddenMarkovModel::backward(const std::vector<int>& observations) const {
    int T = observations.size();
    Eigen::MatrixXd beta(num_states_, T);

    // 初始化
    for (int i = 0; i < num_states_; ++i) {
        beta(i, T - 1) = 1.0;
    }

    // 递归
    for (int t = T - 2; t >= 0; --t) {
        for (int i = 0; i < num_states_; ++i) {
            double sum = 0.0;
            for (int j = 0; j < num_states_; ++j) {
                sum += A_(i, j) * B_(j, observations[t + 1]) * beta(j, t + 1);
            }
            beta(i, t) = sum;
        }
    }

    return beta;
}

void HiddenMarkovModel::normalizeRows(Eigen::MatrixXd& matrix) {
    for (int i = 0; i < matrix.rows(); ++i) {
        double sum = matrix.row(i).sum();
        if (sum > 0) {
            matrix.row(i) /= sum;
        }
    }
}

void HiddenMarkovModel::baumWelch(const std::vector<std::vector<int>>& sequences,
                                 int max_iterations,
                                 double tolerance) {

    for (int iter = 0; iter < max_iterations; ++iter) {
        Eigen::VectorXd new_pi = Eigen::VectorXd::Zero(num_states_);
        Eigen::MatrixXd new_A = Eigen::MatrixXd::Zero(num_states_, num_states_);
        Eigen::MatrixXd new_B = Eigen::MatrixXd::Zero(num_states_, num_observations_);

        double total_log_likelihood = 0.0;

        for (const auto& observations : sequences) {
            int T = observations.size();

            auto alpha = forward(observations);
            auto beta = backward(observations);

            // 计算gamma和xi
            Eigen::MatrixXd gamma(num_states_, T);
            std::vector<Eigen::MatrixXd> xi(T - 1);

            for (int t = 0; t < T; ++t) {
                double sum = 0.0;
                for (int i = 0; i < num_states_; ++i) {
                    gamma(i, t) = alpha(i, t) * beta(i, t);
                    sum += gamma(i, t);
                }
                if (sum > 0) {
                    gamma.col(t) /= sum;
                }
            }

            for (int t = 0; t < T - 1; ++t) {
                xi[t] = Eigen::MatrixXd::Zero(num_states_, num_states_);
                double sum = 0.0;

                for (int i = 0; i < num_states_; ++i) {
                    for (int j = 0; j < num_states_; ++j) {
                        xi[t](i, j) = alpha(i, t) * A_(i, j) *
                                     B_(j, observations[t + 1]) * beta(j, t + 1);
                        sum += xi[t](i, j);
                    }
                }

                if (sum > 0) {
                    xi[t] /= sum;
                }
            }

            // 累积统计量
            new_pi += gamma.col(0);

            for (int t = 0; t < T - 1; ++t) {
                new_A += xi[t];
            }

            for (int t = 0; t < T; ++t) {
                for (int i = 0; i < num_states_; ++i) {
                    new_B(i, observations[t]) += gamma(i, t);
                }
            }

            total_log_likelihood += logLikelihood(observations);
        }

        // 归一化
        new_pi /= sequences.size();

        normalizeRows(new_A);
        normalizeRows(new_B);

        // 检查收敛
        double change = (new_pi - pi_).norm() + (new_A - A_).norm() + (new_B - B_).norm();

        pi_ = new_pi;
        A_ = new_A;
        B_ = new_B;

        if (change < tolerance) {
            break;
        }
    }
}

double HiddenMarkovModel::logLikelihood(const std::vector<int>& observations) const {
    auto alpha = forward(observations);
    double likelihood = alpha.col(observations.size() - 1).sum();
    return std::log(likelihood);
}

// ConditionalRandomField 实现
ConditionalRandomField::ConditionalRandomField(int num_states, int num_features)
    : num_states_(num_states), num_features_(num_features) {
    weights_ = Eigen::VectorXd::Zero(num_features);
}

void ConditionalRandomField::addFeature(
    const std::string& name,
    std::function<double(int, int, const Eigen::VectorXd&, int)> func) {
    Feature feature;
    feature.name = name;
    feature.func = func;
    features_.push_back(feature);
}

double ConditionalRandomField::computeFeatureScore(
    int prev_state, int curr_state,
    const Eigen::VectorXd& observation, int position) const {

    double score = 0.0;
    for (size_t i = 0; i < features_.size(); ++i) {
        double feature_val = features_[i].func(prev_state, curr_state, observation, position);
        score += weights_(i) * feature_val;
    }
    return score;
}

Eigen::MatrixXd ConditionalRandomField::forwardAlgorithm(
    const std::vector<Eigen::VectorXd>& sequence) const {

    int T = sequence.size();
    Eigen::MatrixXd alpha(num_states_, T);

    // 初始化
    for (int s = 0; s < num_states_; ++s) {
        alpha(s, 0) = std::exp(computeFeatureScore(-1, s, sequence[0], 0));
    }

    // 前向递归
    for (int t = 1; t < T; ++t) {
        for (int s = 0; s < num_states_; ++s) {
            double sum = 0.0;
            for (int prev_s = 0; prev_s < num_states_; ++prev_s) {
                sum += alpha(prev_s, t - 1) *
                       std::exp(computeFeatureScore(prev_s, s, sequence[t], t));
            }
            alpha(s, t) = sum;
        }
    }

    return alpha;
}

Eigen::MatrixXd ConditionalRandomField::backwardAlgorithm(
    const std::vector<Eigen::VectorXd>& sequence) const {

    int T = sequence.size();
    Eigen::MatrixXd beta(num_states_, T);

    // 初始化
    for (int s = 0; s < num_states_; ++s) {
        beta(s, T - 1) = 1.0;
    }

    // 后向递归
    for (int t = T - 2; t >= 0; --t) {
        for (int s = 0; s < num_states_; ++s) {
            double sum = 0.0;
            for (int next_s = 0; next_s < num_states_; ++next_s) {
                sum += beta(next_s, t + 1) *
                       std::exp(computeFeatureScore(s, next_s, sequence[t + 1], t + 1));
            }
            beta(s, t) = sum;
        }
    }

    return beta;
}

std::vector<int> ConditionalRandomField::predict(
    const std::vector<Eigen::VectorXd>& sequence) const {

    int T = sequence.size();
    Eigen::MatrixXd delta(num_states_, T);
    Eigen::MatrixXi psi(num_states_, T);

    // 初始化
    for (int s = 0; s < num_states_; ++s) {
        delta(s, 0) = computeFeatureScore(-1, s, sequence[0], 0);
        psi(s, 0) = -1;
    }

    // Viterbi递归
    for (int t = 1; t < T; ++t) {
        for (int s = 0; s < num_states_; ++s) {
            double max_val = -std::numeric_limits<double>::infinity();
            int max_state = 0;

            for (int prev_s = 0; prev_s < num_states_; ++prev_s) {
                double val = delta(prev_s, t - 1) +
                           computeFeatureScore(prev_s, s, sequence[t], t);
                if (val > max_val) {
                    max_val = val;
                    max_state = prev_s;
                }
            }

            delta(s, t) = max_val;
            psi(s, t) = max_state;
        }
    }

    // 回溯
    std::vector<int> path(T);
    double max_val = -std::numeric_limits<double>::infinity();
    for (int s = 0; s < num_states_; ++s) {
        if (delta(s, T - 1) > max_val) {
            max_val = delta(s, T - 1);
            path[T - 1] = s;
        }
    }

    for (int t = T - 2; t >= 0; --t) {
        path[t] = psi(path[t + 1], t + 1);
    }

    return path;
}

double ConditionalRandomField::computeLogLikelihood(
    const std::vector<Eigen::VectorXd>& sequence,
    const std::vector<int>& labels) const {

    double score = 0.0;
    for (size_t t = 0; t < sequence.size(); ++t) {
        int prev_label = (t == 0) ? -1 : labels[t - 1];
        score += computeFeatureScore(prev_label, labels[t], sequence[t], t);
    }

    auto alpha = forwardAlgorithm(sequence);
    double log_Z = std::log(alpha.col(sequence.size() - 1).sum());

    return score - log_Z;
}

void ConditionalRandomField::train(
    const std::vector<std::vector<Eigen::VectorXd>>& sequences,
    const std::vector<std::vector<int>>& labels,
    double learning_rate,
    int max_iterations) {

    for (int iter = 0; iter < max_iterations; ++iter) {
        Eigen::VectorXd gradient = Eigen::VectorXd::Zero(num_features_);

        for (size_t seq_idx = 0; seq_idx < sequences.size(); ++seq_idx) {
            const auto& sequence = sequences[seq_idx];
            const auto& label = labels[seq_idx];

            auto alpha = forwardAlgorithm(sequence);
            auto beta = backwardAlgorithm(sequence);

            double Z = alpha.col(sequence.size() - 1).sum();

            // 计算期望特征
            for (size_t t = 0; t < sequence.size(); ++t) {
                int prev_label = (t == 0) ? -1 : label[t - 1];

                // 真实标签的特征
                for (size_t f = 0; f < features_.size(); ++f) {
                    gradient(f) += features_[f].func(prev_label, label[t], sequence[t], t);
                }

                // 模型期望的特征
                for (int s = 0; s < num_states_; ++s) {
                    for (int prev_s = 0; prev_s < num_states_; ++prev_s) {
                        double prob = (alpha(prev_s, t) * beta(s, t) *
                                     std::exp(computeFeatureScore(prev_s, s, sequence[t], t))) / Z;

                        for (size_t f = 0; f < features_.size(); ++f) {
                            gradient(f) -= prob * features_[f].func(prev_s, s, sequence[t], t);
                        }
                    }
                }
            }
        }

        weights_ += learning_rate * gradient;
    }
}

} // namespace bayesian
} // namespace hala