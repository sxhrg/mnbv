#include "bayesian_optimization.hpp"
#include <cmath>
#include <random>
#include <algorithm>
#include <limits>

namespace hala {
namespace bayesian {

// Kernel 实现
Eigen::MatrixXd Kernel::computeMatrix(const std::vector<Eigen::VectorXd>& X1,
                                     const std::vector<Eigen::VectorXd>& X2) const {
    Eigen::MatrixXd K(X1.size(), X2.size());

    for (size_t i = 0; i < X1.size(); ++i) {
        for (size_t j = 0; j < X2.size(); ++j) {
            K(i, j) = compute(X1[i], X2[j]);
        }
    }

    return K;
}

// RBFKernel 实现
RBFKernel::RBFKernel(double length_scale, double variance)
    : length_scale_(length_scale), variance_(variance) {}

double RBFKernel::compute(const Eigen::VectorXd& x1, const Eigen::VectorXd& x2) const {
    double dist_sq = (x1 - x2).squaredNorm();
    return variance_ * std::exp(-0.5 * dist_sq / (length_scale_ * length_scale_));
}

Eigen::VectorXd RBFKernel::gradient(const Eigen::VectorXd& x1,
                                   const Eigen::VectorXd& x2) const {
    Eigen::VectorXd diff = x1 - x2;
    double k = compute(x1, x2);
    return -k * diff / (length_scale_ * length_scale_);
}

std::vector<double> RBFKernel::getHyperparameters() const {
    return {length_scale_, variance_};
}

void RBFKernel::setHyperparameters(const std::vector<double>& params) {
    if (params.size() >= 2) {
        length_scale_ = params[0];
        variance_ = params[1];
    }
}

// MaternKernel 实现
MaternKernel::MaternKernel(double length_scale, double nu)
    : length_scale_(length_scale), nu_(nu) {}

double MaternKernel::compute(const Eigen::VectorXd& x1, const Eigen::VectorXd& x2) const {
    double dist = (x1 - x2).norm();

    if (dist < 1e-10) {
        return 1.0;
    }

    double sqrt_term = std::sqrt(2.0 * nu_) * dist / length_scale_;

    if (std::abs(nu_ - 0.5) < 1e-6) {
        return std::exp(-sqrt_term);
    } else if (std::abs(nu_ - 1.5) < 1e-6) {
        return (1.0 + sqrt_term) * std::exp(-sqrt_term);
    } else if (std::abs(nu_ - 2.5) < 1e-6) {
        return (1.0 + sqrt_term + sqrt_term * sqrt_term / 3.0) * std::exp(-sqrt_term);
    }

    return std::exp(-sqrt_term);
}

Eigen::VectorXd MaternKernel::gradient(const Eigen::VectorXd& x1,
                                      const Eigen::VectorXd& x2) const {
    Eigen::VectorXd diff = x1 - x2;
    double dist = diff.norm();

    if (dist < 1e-10) {
        return Eigen::VectorXd::Zero(x1.size());
    }

    double sqrt_term = std::sqrt(2.0 * nu_) * dist / length_scale_;
    double k = compute(x1, x2);

    return -k * std::sqrt(2.0 * nu_) / length_scale_ * diff / dist;
}

std::vector<double> MaternKernel::getHyperparameters() const {
    return {length_scale_, nu_};
}

void MaternKernel::setHyperparameters(const std::vector<double>& params) {
    if (params.size() >= 2) {
        length_scale_ = params[0];
        nu_ = params[1];
    }
}

// GaussianProcess 实现
GaussianProcess::GaussianProcess(std::shared_ptr<Kernel> kernel, double noise_variance)
    : kernel_(kernel), noise_variance_(noise_variance) {}

void GaussianProcess::fit(const std::vector<Eigen::VectorXd>& X, const Eigen::VectorXd& y) {
    X_train_ = X;
    y_train_ = y;

    Eigen::MatrixXd K = kernel_->computeMatrix(X, X);

    for (int i = 0; i < K.rows(); ++i) {
        K(i, i) += noise_variance_;
    }

    K_inv_ = K.inverse();
    alpha_ = K_inv_ * y;
}

Eigen::VectorXd GaussianProcess::predict(const std::vector<Eigen::VectorXd>& X_test) const {
    Eigen::MatrixXd K_star = kernel_->computeMatrix(X_test, X_train_);
    return K_star * alpha_;
}

std::pair<Eigen::VectorXd, Eigen::VectorXd> GaussianProcess::predictWithUncertainty(
    const std::vector<Eigen::VectorXd>& X_test) const {

    Eigen::MatrixXd K_star = kernel_->computeMatrix(X_test, X_train_);
    Eigen::MatrixXd K_star_star = kernel_->computeMatrix(X_test, X_test);

    Eigen::VectorXd mean = K_star * alpha_;

    Eigen::MatrixXd v = K_inv_ * K_star.transpose();
    Eigen::MatrixXd cov = K_star_star - K_star * v;

    Eigen::VectorXd variance = cov.diagonal();

    return {mean, variance};
}

double GaussianProcess::logMarginalLikelihood() const {
    int n = y_train_.size();

    Eigen::MatrixXd K = kernel_->computeMatrix(X_train_, X_train_);
    for (int i = 0; i < K.rows(); ++i) {
        K(i, i) += noise_variance_;
    }

    Eigen::LLT<Eigen::MatrixXd> llt(K);
    Eigen::MatrixXd L = llt.matrixL();

    double log_det = 0.0;
    for (int i = 0; i < L.rows(); ++i) {
        log_det += std::log(L(i, i));
    }
    log_det *= 2.0;

    double data_fit = y_train_.transpose() * K_inv_ * y_train_;

    return -0.5 * data_fit - 0.5 * log_det - 0.5 * n * std::log(2.0 * M_PI);
}

void GaussianProcess::optimizeHyperparameters(int max_iterations) {
    double learning_rate = 0.01;

    for (int iter = 0; iter < max_iterations; ++iter) {
        double current_lml = logMarginalLikelihood();

        auto params = kernel_->getHyperparameters();

        for (size_t i = 0; i < params.size(); ++i) {
            double epsilon = 1e-5;
            params[i] += epsilon;
            kernel_->setHyperparameters(params);

            fit(X_train_, y_train_);
            double lml_plus = logMarginalLikelihood();

            params[i] -= 2.0 * epsilon;
            kernel_->setHyperparameters(params);

            fit(X_train_, y_train_);
            double lml_minus = logMarginalLikelihood();

            double gradient = (lml_plus - lml_minus) / (2.0 * epsilon);

            params[i] += epsilon + learning_rate * gradient;
        }

        kernel_->setHyperparameters(params);
        fit(X_train_, y_train_);
    }
}

// ExpectedImprovement 实现
ExpectedImprovement::ExpectedImprovement(double xi) : xi_(xi) {}

double ExpectedImprovement::normalCDF(double x) const {
    return 0.5 * std::erfc(-x / std::sqrt(2.0));
}

double ExpectedImprovement::normalPDF(double x) const {
    return std::exp(-0.5 * x * x) / std::sqrt(2.0 * M_PI);
}

double ExpectedImprovement::evaluate(
    const Eigen::VectorXd& x,
    const GaussianProcess& gp,
    const std::vector<Eigen::VectorXd>& X_observed,
    const Eigen::VectorXd& y_observed) const {

    std::vector<Eigen::VectorXd> x_vec = {x};
    auto [mean, variance] = gp.predictWithUncertainty(x_vec);

    double mu = mean(0);
    double sigma = std::sqrt(variance(0));

    if (sigma < 1e-10) {
        return 0.0;
    }

    double f_best = y_observed.maxCoeff();
    double z = (mu - f_best - xi_) / sigma;

    return (mu - f_best - xi_) * normalCDF(z) + sigma * normalPDF(z);
}

Eigen::VectorXd ExpectedImprovement::gradient(const Eigen::VectorXd& x,
                                             const GaussianProcess& gp) const {
    return Eigen::VectorXd::Zero(x.size());
}

// UpperConfidenceBound 实现
UpperConfidenceBound::UpperConfidenceBound(double kappa) : kappa_(kappa) {}

double UpperConfidenceBound::evaluate(
    const Eigen::VectorXd& x,
    const GaussianProcess& gp,
    const std::vector<Eigen::VectorXd>& X_observed,
    const Eigen::VectorXd& y_observed) const {

    std::vector<Eigen::VectorXd> x_vec = {x};
    auto [mean, variance] = gp.predictWithUncertainty(x_vec);

    double mu = mean(0);
    double sigma = std::sqrt(variance(0));

    return mu + kappa_ * sigma;
}

Eigen::VectorXd UpperConfidenceBound::gradient(const Eigen::VectorXd& x,
                                              const GaussianProcess& gp) const {
    return Eigen::VectorXd::Zero(x.size());
}

// BayesianOptimizer 实现
BayesianOptimizer::BayesianOptimizer(
    int dim,
    std::shared_ptr<Kernel> kernel,
    std::shared_ptr<AcquisitionFunction> acquisition)
    : dim_(dim), kernel_(kernel), acquisition_(acquisition) {}

void BayesianOptimizer::setBounds(const Eigen::VectorXd& lower, const Eigen::VectorXd& upper) {
    lower_bounds_ = lower;
    upper_bounds_ = upper;
}

void BayesianOptimizer::setObjective(std::function<double(const Eigen::VectorXd&)> objective) {
    objective_ = objective;
}

Eigen::VectorXd BayesianOptimizer::sampleInitialPoint() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<> dist(0.0, 1.0);

    Eigen::VectorXd point(dim_);
    for (int i = 0; i < dim_; ++i) {
        point(i) = lower_bounds_(i) + dist(gen) * (upper_bounds_(i) - lower_bounds_(i));
    }

    return point;
}

Eigen::VectorXd BayesianOptimizer::optimizeAcquisition() {
    Eigen::VectorXd best_point;
    double best_value = -std::numeric_limits<double>::infinity();

    for (int restart = 0; restart < 10; ++restart) {
        Eigen::VectorXd x = sampleInitialPoint();

        for (int iter = 0; iter < 100; ++iter) {
            double current_value = acquisition_->evaluate(x, *gp_, X_observed_, y_observed_);

            Eigen::VectorXd gradient = acquisition_->gradient(x, *gp_);

            if (gradient.norm() < 1e-6) {
                break;
            }

            double step_size = 0.01;
            Eigen::VectorXd x_new = x + step_size * gradient;

            for (int i = 0; i < dim_; ++i) {
                x_new(i) = std::max(lower_bounds_(i), std::min(upper_bounds_(i), x_new(i)));
            }

            double new_value = acquisition_->evaluate(x_new, *gp_, X_observed_, y_observed_);

            if (new_value > current_value) {
                x = x_new;
            } else {
                break;
            }
        }

        double final_value = acquisition_->evaluate(x, *gp_, X_observed_, y_observed_);
        if (final_value > best_value) {
            best_value = final_value;
            best_point = x;
        }
    }

    return best_point;
}

Eigen::VectorXd BayesianOptimizer::optimize(int num_iterations, int num_initial_points) {
    for (int i = 0; i < num_initial_points; ++i) {
        Eigen::VectorXd x = sampleInitialPoint();
        double y = objective_(x);

        X_observed_.push_back(x);

        if (y_observed_.size() == 0) {
            y_observed_ = Eigen::VectorXd(1);
            y_observed_(0) = y;
        } else {
            Eigen::VectorXd y_new(y_observed_.size() + 1);
            y_new.head(y_observed_.size()) = y_observed_;
            y_new(y_observed_.size()) = y;
            y_observed_ = y_new;
        }
    }

    gp_ = std::make_unique<GaussianProcess>(kernel_, 1e-6);
    gp_->fit(X_observed_, y_observed_);

    for (int iter = 0; iter < num_iterations; ++iter) {
        Eigen::VectorXd x_next = optimizeAcquisition();
        double y_next = objective_(x_next);

        X_observed_.push_back(x_next);

        Eigen::VectorXd y_new(y_observed_.size() + 1);
        y_new.head(y_observed_.size()) = y_observed_;
        y_new(y_observed_.size()) = y_next;
        y_observed_ = y_new;

        gp_->fit(X_observed_, y_observed_);
    }

    return getBestPoint();
}

Eigen::VectorXd BayesianOptimizer::getBestPoint() const {
    int best_idx = 0;
    double best_value = y_observed_(0);

    for (int i = 1; i < y_observed_.size(); ++i) {
        if (y_observed_(i) > best_value) {
            best_value = y_observed_(i);
            best_idx = i;
        }
    }

    return X_observed_[best_idx];
}

double BayesianOptimizer::getBestValue() const {
    return y_observed_.maxCoeff();
}

// MultiObjectiveBayesianOptimizer 实现
MultiObjectiveBayesianOptimizer::MultiObjectiveBayesianOptimizer(int dim, int num_objectives)
    : dim_(dim), num_objectives_(num_objectives) {}

void MultiObjectiveBayesianOptimizer::addKernel(std::shared_ptr<Kernel> kernel) {
    kernels_.push_back(kernel);
}

void MultiObjectiveBayesianOptimizer::setBounds(const Eigen::VectorXd& lower,
                                               const Eigen::VectorXd& upper) {
    lower_bounds_ = lower;
    upper_bounds_ = upper;
}

void MultiObjectiveBayesianOptimizer::setObjectives(
    std::vector<std::function<double(const Eigen::VectorXd&)>> objectives) {
    objectives_ = objectives;
}

bool MultiObjectiveBayesianOptimizer::dominates(const Eigen::VectorXd& y1,
                                               const Eigen::VectorXd& y2) const {
    bool strictly_better = false;

    for (int i = 0; i < num_objectives_; ++i) {
        if (y1(i) < y2(i)) {
            return false;
        }
        if (y1(i) > y2(i)) {
            strictly_better = true;
        }
    }

    return strictly_better;
}

void MultiObjectiveBayesianOptimizer::updateParetoFront() {
    pareto_front_.clear();

    for (const auto& y : Y_observed_) {
        bool is_dominated = false;

        for (const auto& other_y : Y_observed_) {
            if (dominates(other_y, y)) {
                is_dominated = true;
                break;
            }
        }

        if (!is_dominated) {
            bool already_in_front = false;
            for (const auto& front_y : pareto_front_) {
                if ((front_y - y).norm() < 1e-10) {
                    already_in_front = true;
                    break;
                }
            }

            if (!already_in_front) {
                pareto_front_.push_back(y);
            }
        }
    }
}

std::vector<Eigen::VectorXd> MultiObjectiveBayesianOptimizer::optimize(
    int num_iterations,
    int num_initial_points) {

    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<> dist(0.0, 1.0);

    for (int i = 0; i < num_initial_points; ++i) {
        Eigen::VectorXd x(dim_);
        for (int j = 0; j < dim_; ++j) {
            x(j) = lower_bounds_(j) + dist(gen) * (upper_bounds_(j) - lower_bounds_(j));
        }

        Eigen::VectorXd y(num_objectives_);
        for (int j = 0; j < num_objectives_; ++j) {
            y(j) = objectives_[j](x);
        }

        X_observed_.push_back(x);
        Y_observed_.push_back(y);
    }

    for (int obj = 0; obj < num_objectives_; ++obj) {
        Eigen::VectorXd y_obj(num_initial_points);
        for (int i = 0; i < num_initial_points; ++i) {
            y_obj(i) = Y_observed_[i](obj);
        }

        auto gp = std::make_unique<GaussianProcess>(kernels_[obj], 1e-6);
        gp->fit(X_observed_, y_obj);
        gps_.push_back(std::move(gp));
    }

    updateParetoFront();

    for (int iter = 0; iter < num_iterations; ++iter) {
        Eigen::VectorXd x_next(dim_);
        for (int j = 0; j < dim_; ++j) {
            x_next(j) = lower_bounds_(j) + dist(gen) * (upper_bounds_(j) - lower_bounds_(j));
        }

        Eigen::VectorXd y_next(num_objectives_);
        for (int j = 0; j < num_objectives_; ++j) {
            y_next(j) = objectives_[j](x_next);
        }

        X_observed_.push_back(x_next);
        Y_observed_.push_back(y_next);

        for (int obj = 0; obj < num_objectives_; ++obj) {
            Eigen::VectorXd y_obj(X_observed_.size());
            for (size_t i = 0; i < X_observed_.size(); ++i) {
                y_obj(i) = Y_observed_[i](obj);
            }

            gps_[obj]->fit(X_observed_, y_obj);
        }

        updateParetoFront();
    }

    return pareto_front_;
}

} // namespace bayesian
} // namespace hala