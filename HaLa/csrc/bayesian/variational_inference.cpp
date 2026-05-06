#include "variational_inference.hpp"
#include <cmath>
#include <random>
#include <algorithm>

namespace hala {
namespace bayesian {

// MeanFieldVI 实现
MeanFieldVI::MeanFieldVI(int dim) : dim_(dim) {
    mean_ = Eigen::VectorXd::Zero(dim);
    log_std_ = Eigen::VectorXd::Zero(dim);
}

void MeanFieldVI::setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint) {
    log_joint_ = log_joint;
}

void MeanFieldVI::setLogJointGradient(
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient) {
    gradient_ = gradient;
}

Eigen::MatrixXd MeanFieldVI::getCovariance() const {
    Eigen::VectorXd std = log_std_.array().exp();
    return std.asDiagonal();
}

Eigen::VectorXd MeanFieldVI::sample() const {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::normal_distribution<> dist(0.0, 1.0);

    Eigen::VectorXd epsilon(dim_);
    for (int i = 0; i < dim_; ++i) {
        epsilon(i) = dist(gen);
    }

    Eigen::VectorXd std = log_std_.array().exp();
    return mean_ + std.cwiseProduct(epsilon);
}

std::vector<Eigen::VectorXd> MeanFieldVI::sample(int num_samples) const {
    std::vector<Eigen::VectorXd> samples;
    samples.reserve(num_samples);

    for (int i = 0; i < num_samples; ++i) {
        samples.push_back(sample());
    }

    return samples;
}

double MeanFieldVI::computeELBO(int num_samples) {
    double elbo = 0.0;

    for (int i = 0; i < num_samples; ++i) {
        Eigen::VectorXd z = sample();
        elbo += log_joint_(z);
    }

    elbo /= num_samples;

    double entropy = 0.5 * dim_ * (1.0 + std::log(2.0 * M_PI)) + log_std_.sum();
    elbo += entropy;

    return elbo;
}

void MeanFieldVI::updateParameters(double learning_rate) {
    const int num_samples = 10;
    Eigen::VectorXd grad_mean = Eigen::VectorXd::Zero(dim_);
    Eigen::VectorXd grad_log_std = Eigen::VectorXd::Zero(dim_);

    for (int i = 0; i < num_samples; ++i) {
        Eigen::VectorXd z = sample();
        Eigen::VectorXd grad = gradient_(z);

        grad_mean += grad;

        Eigen::VectorXd std = log_std_.array().exp();
        Eigen::VectorXd epsilon = (z - mean_).cwiseQuotient(std);
        grad_log_std += grad.cwiseProduct(epsilon).cwiseProduct(std);
    }

    grad_mean /= num_samples;
    grad_log_std /= num_samples;

    grad_log_std += Eigen::VectorXd::Ones(dim_);

    mean_ += learning_rate * grad_mean;
    log_std_ += learning_rate * grad_log_std;
}

void MeanFieldVI::fit(int max_iterations, double tolerance) {
    double learning_rate = 0.01;

    for (int iter = 0; iter < max_iterations; ++iter) {
        double old_elbo = elbo_;
        elbo_ = computeELBO(100);

        updateParameters(learning_rate);

        if (iter > 0 && std::abs(elbo_ - old_elbo) < tolerance) {
            break;
        }
    }
}

// FullCovarianceVI 实现
FullCovarianceVI::FullCovarianceVI(int dim) : dim_(dim) {
    mean_ = Eigen::VectorXd::Zero(dim);
    L_ = Eigen::MatrixXd::Identity(dim, dim);
}

void FullCovarianceVI::setLogJoint(
    std::function<double(const Eigen::VectorXd&)> log_joint) {
    log_joint_ = log_joint;
}

void FullCovarianceVI::setLogJointGradient(
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient) {
    gradient_ = gradient;
}

Eigen::MatrixXd FullCovarianceVI::getCovariance() const {
    return L_ * L_.transpose();
}

Eigen::VectorXd FullCovarianceVI::sample() const {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::normal_distribution<> dist(0.0, 1.0);

    Eigen::VectorXd epsilon(dim_);
    for (int i = 0; i < dim_; ++i) {
        epsilon(i) = dist(gen);
    }

    return mean_ + L_ * epsilon;
}

double FullCovarianceVI::computeELBO(int num_samples) {
    double elbo = 0.0;

    for (int i = 0; i < num_samples; ++i) {
        Eigen::VectorXd z = sample();
        elbo += log_joint_(z);
    }

    elbo /= num_samples;

    double log_det = 0.0;
    for (int i = 0; i < dim_; ++i) {
        log_det += std::log(std::abs(L_(i, i)));
    }

    double entropy = 0.5 * dim_ * (1.0 + std::log(2.0 * M_PI)) + log_det;
    elbo += entropy;

    return elbo;
}

void FullCovarianceVI::fit(int max_iterations, double tolerance) {
    double learning_rate = 0.01;

    for (int iter = 0; iter < max_iterations; ++iter) {
        double old_elbo = elbo_;
        elbo_ = computeELBO(100);

        const int num_samples = 10;
        Eigen::VectorXd grad_mean = Eigen::VectorXd::Zero(dim_);
        Eigen::MatrixXd grad_L = Eigen::MatrixXd::Zero(dim_, dim_);

        for (int i = 0; i < num_samples; ++i) {
            Eigen::VectorXd z = sample();
            Eigen::VectorXd grad = gradient_(z);

            grad_mean += grad;

            Eigen::VectorXd epsilon = L_.triangularView<Eigen::Lower>().solve(z - mean_);
            grad_L += grad * epsilon.transpose();
        }

        grad_mean /= num_samples;
        grad_L /= num_samples;

        Eigen::MatrixXd L_inv = L_.triangularView<Eigen::Lower>().solve(
            Eigen::MatrixXd::Identity(dim_, dim_));
        grad_L += L_inv.transpose();

        mean_ += learning_rate * grad_mean;
        L_ += learning_rate * grad_L;

        if (iter > 0 && std::abs(elbo_ - old_elbo) < tolerance) {
            break;
        }
    }
}

// BlackBoxVI 实现
BlackBoxVI::BlackBoxVI(int dim)
    : dim_(dim), learning_rate_(0.01), num_samples_(10) {
    mean_ = Eigen::VectorXd::Zero(dim);
    log_std_ = Eigen::VectorXd::Zero(dim);
}

void BlackBoxVI::setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint) {
    log_joint_ = log_joint;
}

Eigen::MatrixXd BlackBoxVI::getCovariance() const {
    Eigen::VectorXd std = log_std_.array().exp();
    return std.asDiagonal();
}

Eigen::VectorXd BlackBoxVI::sample() const {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::normal_distribution<> dist(0.0, 1.0);

    Eigen::VectorXd epsilon(dim_);
    for (int i = 0; i < dim_; ++i) {
        epsilon(i) = dist(gen);
    }

    Eigen::VectorXd std = log_std_.array().exp();
    return mean_ + std.cwiseProduct(epsilon);
}

double BlackBoxVI::computeELBO() {
    double elbo = 0.0;

    for (int i = 0; i < num_samples_; ++i) {
        Eigen::VectorXd z = sample();
        elbo += log_joint_(z);
    }

    elbo /= num_samples_;

    double entropy = 0.5 * dim_ * (1.0 + std::log(2.0 * M_PI)) + log_std_.sum();
    elbo += entropy;

    return elbo;
}

Eigen::VectorXd BlackBoxVI::computeGradient() {
    Eigen::VectorXd grad_mean = Eigen::VectorXd::Zero(dim_);
    Eigen::VectorXd grad_log_std = Eigen::VectorXd::Zero(dim_);

    for (int i = 0; i < num_samples_; ++i) {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::normal_distribution<> dist(0.0, 1.0);

        Eigen::VectorXd epsilon(dim_);
        for (int j = 0; j < dim_; ++j) {
            epsilon(j) = dist(gen);
        }

        Eigen::VectorXd std = log_std_.array().exp();
        Eigen::VectorXd z = mean_ + std.cwiseProduct(epsilon);

        double log_prob = log_joint_(z);

        grad_mean += log_prob * epsilon.cwiseQuotient(std);
        grad_log_std += log_prob * (epsilon.cwiseProduct(epsilon).array() - 1.0).matrix();
    }

    grad_mean /= num_samples_;
    grad_log_std /= num_samples_;

    grad_log_std += Eigen::VectorXd::Ones(dim_);

    Eigen::VectorXd gradient(2 * dim_);
    gradient.head(dim_) = grad_mean;
    gradient.tail(dim_) = grad_log_std;

    return gradient;
}

void BlackBoxVI::fit(int max_iterations, double tolerance) {
    for (int iter = 0; iter < max_iterations; ++iter) {
        double old_elbo = elbo_;
        elbo_ = computeELBO();

        Eigen::VectorXd gradient = computeGradient();

        mean_ += learning_rate_ * gradient.head(dim_);
        log_std_ += learning_rate_ * gradient.tail(dim_);

        if (iter > 0 && std::abs(elbo_ - old_elbo) < tolerance) {
            break;
        }
    }
}

// PlanarFlow 实现
PlanarFlow::PlanarFlow(int dim) : dim_(dim) {
    w_ = Eigen::VectorXd::Random(dim);
    u_ = Eigen::VectorXd::Random(dim);
    b_ = 0.0;
}

double PlanarFlow::h(double x) const {
    return std::tanh(x);
}

double PlanarFlow::h_prime(double x) const {
    double tanh_x = std::tanh(x);
    return 1.0 - tanh_x * tanh_x;
}

Eigen::VectorXd PlanarFlow::forward(const Eigen::VectorXd& z) const {
    double activation = w_.dot(z) + b_;
    return z + u_ * h(activation);
}

Eigen::VectorXd PlanarFlow::inverse(const Eigen::VectorXd& x) const {
    return x;
}

double PlanarFlow::logDetJacobian(const Eigen::VectorXd& z) const {
    double activation = w_.dot(z) + b_;
    double psi = h_prime(activation) * w_;
    double det = 1.0 + u_.dot(w_) * h_prime(activation);
    return std::log(std::abs(det));
}

void PlanarFlow::updateParameters(const Eigen::VectorXd& gradient, double learning_rate) {
    int offset = 0;
    w_ += learning_rate * gradient.segment(offset, dim_);
    offset += dim_;
    u_ += learning_rate * gradient.segment(offset, dim_);
    offset += dim_;
    b_ += learning_rate * gradient(offset);
}

// RadialFlow 实现
RadialFlow::RadialFlow(int dim) : dim_(dim) {
    z0_ = Eigen::VectorXd::Random(dim);
    alpha_ = 1.0;
    beta_ = 1.0;
}

Eigen::VectorXd RadialFlow::forward(const Eigen::VectorXd& z) const {
    Eigen::VectorXd diff = z - z0_;
    double r = diff.norm();
    double h = 1.0 / (alpha_ + r);
    return z + beta_ * h * diff;
}

Eigen::VectorXd RadialFlow::inverse(const Eigen::VectorXd& x) const {
    return x;
}

double RadialFlow::logDetJacobian(const Eigen::VectorXd& z) const {
    Eigen::VectorXd diff = z - z0_;
    double r = diff.norm();
    double h = 1.0 / (alpha_ + r);
    double h_prime = -h * h;

    double det = std::pow(1.0 + beta_ * h, dim_ - 1) *
                (1.0 + beta_ * h + beta_ * h_prime * r);

    return std::log(std::abs(det));
}

void RadialFlow::updateParameters(const Eigen::VectorXd& gradient, double learning_rate) {
    int offset = 0;
    z0_ += learning_rate * gradient.segment(offset, dim_);
    offset += dim_;
    alpha_ += learning_rate * gradient(offset);
    offset++;
    beta_ += learning_rate * gradient(offset);
}

// FlowVI 实现
FlowVI::FlowVI(int dim) : dim_(dim) {
    base_mean_ = Eigen::VectorXd::Zero(dim);
    base_log_std_ = Eigen::VectorXd::Zero(dim);
}

void FlowVI::addFlow(std::shared_ptr<NormalizingFlow> flow) {
    flows_.push_back(flow);
}

void FlowVI::setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint) {
    log_joint_ = log_joint;
}

Eigen::VectorXd FlowVI::sampleBase() const {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::normal_distribution<> dist(0.0, 1.0);

    Eigen::VectorXd epsilon(dim_);
    for (int i = 0; i < dim_; ++i) {
        epsilon(i) = dist(gen);
    }

    Eigen::VectorXd std = base_log_std_.array().exp();
    return base_mean_ + std.cwiseProduct(epsilon);
}

Eigen::VectorXd FlowVI::sample() const {
    Eigen::VectorXd z = sampleBase();

    for (const auto& flow : flows_) {
        z = flow->forward(z);
    }

    return z;
}

double FlowVI::computeELBO(int num_samples) {
    double elbo = 0.0;

    for (int i = 0; i < num_samples; ++i) {
        Eigen::VectorXd z0 = sampleBase();
        Eigen::VectorXd zk = z0;

        double log_det_sum = 0.0;
        for (const auto& flow : flows_) {
            log_det_sum += flow->logDetJacobian(zk);
            zk = flow->forward(zk);
        }

        double log_q0 = -0.5 * dim_ * std::log(2.0 * M_PI) -
                       base_log_std_.sum() -
                       0.5 * ((z0 - base_mean_).array() /
                             base_log_std_.array().exp()).square().sum();

        double log_qk = log_q0 - log_det_sum;
        double log_p = log_joint_(zk);

        elbo += log_p - log_qk;
    }

    return elbo / num_samples;
}

Eigen::VectorXd FlowVI::getMean() const {
    const int num_samples = 1000;
    Eigen::VectorXd mean = Eigen::VectorXd::Zero(dim_);

    for (int i = 0; i < num_samples; ++i) {
        mean += sample();
    }

    return mean / num_samples;
}

Eigen::MatrixXd FlowVI::getCovariance() const {
    const int num_samples = 1000;
    Eigen::VectorXd mean = getMean();
    Eigen::MatrixXd cov = Eigen::MatrixXd::Zero(dim_, dim_);

    for (int i = 0; i < num_samples; ++i) {
        Eigen::VectorXd sample_vec = sample();
        Eigen::VectorXd diff = sample_vec - mean;
        cov += diff * diff.transpose();
    }

    return cov / (num_samples - 1);
}

void FlowVI::fit(int max_iterations, double tolerance) {
    double learning_rate = 0.01;

    for (int iter = 0; iter < max_iterations; ++iter) {
        double old_elbo = elbo_;
        elbo_ = computeELBO(100);

        if (iter > 0 && std::abs(elbo_ - old_elbo) < tolerance) {
            break;
        }
    }
}

// VIUtils 实现
double VIUtils::klDivergence(const Eigen::VectorXd& mean1,
                            const Eigen::MatrixXd& cov1,
                            const Eigen::VectorXd& mean2,
                            const Eigen::MatrixXd& cov2) {
    int dim = mean1.size();

    Eigen::LLT<Eigen::MatrixXd> llt1(cov1);
    Eigen::LLT<Eigen::MatrixXd> llt2(cov2);

    double log_det1 = 0.0;
    double log_det2 = 0.0;

    for (int i = 0; i < dim; ++i) {
        log_det1 += std::log(llt1.matrixL()(i, i));
        log_det2 += std::log(llt2.matrixL()(i, i));
    }

    log_det1 *= 2.0;
    log_det2 *= 2.0;

    Eigen::MatrixXd cov2_inv = cov2.inverse();
    Eigen::VectorXd mean_diff = mean2 - mean1;

    double kl = 0.5 * (log_det2 - log_det1 - dim +
                      (cov2_inv * cov1).trace() +
                      mean_diff.transpose() * cov2_inv * mean_diff);

    return kl;
}

Eigen::VectorXd VIUtils::reparameterize(const Eigen::VectorXd& mean,
                                       const Eigen::VectorXd& std) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::normal_distribution<> dist(0.0, 1.0);

    int dim = mean.size();
    Eigen::VectorXd epsilon(dim);

    for (int i = 0; i < dim; ++i) {
        epsilon(i) = dist(gen);
    }

    return mean + std.cwiseProduct(epsilon);
}

double VIUtils::entropy(const Eigen::MatrixXd& covariance) {
    int dim = covariance.rows();

    Eigen::LLT<Eigen::MatrixXd> llt(covariance);
    double log_det = 0.0;

    for (int i = 0; i < dim; ++i) {
        log_det += std::log(llt.matrixL()(i, i));
    }

    log_det *= 2.0;

    return 0.5 * dim * (1.0 + std::log(2.0 * M_PI)) + 0.5 * log_det;
}

Eigen::VectorXd VIUtils::naturalGradient(const Eigen::VectorXd& gradient,
                                        const Eigen::MatrixXd& fisher_info) {
    return fisher_info.inverse() * gradient;
}

} // namespace bayesian
} // namespace hala