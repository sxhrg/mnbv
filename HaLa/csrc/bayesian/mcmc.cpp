#include "mcmc.hpp"
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hala {
namespace bayesian {

// MetropolisHastings 实现
MetropolisHastings::MetropolisHastings(int dim, double step_size)
    : dim_(dim), step_size_(step_size), normal_dist_(0.0, 1.0) {
    rng_.seed(std::random_device{}());
}

void MetropolisHastings::setProposalDistribution(
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> proposal) {
    proposal_ = proposal;
}

std::vector<Eigen::VectorXd> MetropolisHastings::sample(
    int num_samples,
    int burn_in,
    int thin) {

    std::vector<Eigen::VectorXd> samples;
    samples.reserve(num_samples);

    int total_iterations = burn_in + num_samples * thin;
    int accepted = 0;

    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int iter = 0; iter < total_iterations; ++iter) {
        Eigen::VectorXd proposed;

        if (proposal_) {
            proposed = proposal_(current_state_);
        } else {
            proposed = current_state_;
            for (int i = 0; i < dim_; ++i) {
                proposed(i) += step_size_ * normal_dist_(rng_);
            }
        }

        double log_prob_current = log_prob_(current_state_);
        double log_prob_proposed = log_prob_(proposed);

        double log_acceptance_ratio = log_prob_proposed - log_prob_current;

        if (std::log(uniform(rng_)) < log_acceptance_ratio) {
            current_state_ = proposed;
            accepted++;
        }

        if (iter >= burn_in && (iter - burn_in) % thin == 0) {
            samples.push_back(current_state_);
        }
    }

    acceptance_rate_ = static_cast<double>(accepted) / total_iterations;
    return samples;
}

// GibbsSampler 实现
GibbsSampler::GibbsSampler(int dim) : dim_(dim) {
    conditional_samplers_.resize(dim);
    rng_.seed(std::random_device{}());
}

void GibbsSampler::setConditionalSampler(
    int variable,
    std::function<double(const Eigen::VectorXd&, int)> conditional_sampler) {
    if (variable >= 0 && variable < dim_) {
        conditional_samplers_[variable] = conditional_sampler;
    }
}

std::vector<Eigen::VectorXd> GibbsSampler::sample(
    int num_samples,
    int burn_in,
    int thin) {

    std::vector<Eigen::VectorXd> samples;
    samples.reserve(num_samples);

    int total_iterations = burn_in + num_samples * thin;

    for (int iter = 0; iter < total_iterations; ++iter) {
        for (int var = 0; var < dim_; ++var) {
            if (conditional_samplers_[var]) {
                current_state_(var) = conditional_samplers_[var](current_state_, var);
            }
        }

        if (iter >= burn_in && (iter - burn_in) % thin == 0) {
            samples.push_back(current_state_);
        }
    }

    return samples;
}

// HamiltonianMonteCarlo 实现
HamiltonianMonteCarlo::HamiltonianMonteCarlo(int dim, double step_size, int num_steps)
    : dim_(dim), step_size_(step_size), num_steps_(num_steps), normal_dist_(0.0, 1.0) {
    rng_.seed(std::random_device());
}

void HamiltonianMonteCarlo::leapfrog(Eigen::VectorXd& q, Eigen::VectorXd& p) {
    p += 0.5 * step_size_ * gradient_(q);

    for (int i = 0; i < num_steps_ - 1; ++i) {
        q += step_size_ * p;
        p += step_size_ * gradient_(q);
    }

    q += step_size_ * p;
    p += 0.5 * step_size_ * gradient_(q);
}

double HamiltonianMonteCarlo::computeHamiltonian(
    const Eigen::VectorXd& q, const Eigen::VectorXd& p) {
    return -log_prob_(q) + 0.5 * p.squaredNorm();
}

std::vector<Eigen::VectorXd> HamiltonianMonteCarlo::sample(
    int num_samples,
    int burn_in,
    int thin) {

    std::vector<Eigen::VectorXd> samples;
    samples.reserve(num_samples);

    int total_iterations = burn_in + num_samples * thin;
    int accepted = 0;

    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int iter = 0; iter < total_iterations; ++iter) {
        Eigen::VectorXd q = current_state_;
        Eigen::VectorXd p(dim_);

        for (int i = 0; i < dim_; ++i) {
            p(i) = normal_dist_(rng_);
        }

        double current_H = computeHamiltonian(q, p);

        Eigen::VectorXd q_new = q;
        Eigen::VectorXd p_new = p;
        leapfrog(q_new, p_new);

        p_new = -p_new;

        double proposed_H = computeHamiltonian(q_new, p_new);

        double log_acceptance_ratio = current_H - proposed_H;

        if (std::log(uniform(rng_)) < log_acceptance_ratio) {
            current_state_ = q_new;
            accepted++;
        }

        if (iter >= burn_in && (iter - burn_in) % thin == 0) {
            samples.push_back(current_state_);
        }
    }

    acceptance_rate_ = static_cast<double>(accepted) / total_iterations;
    return samples;
}

// NUTS 实现
NUTS::NUTS(int dim, double step_size, int max_tree_depth)
    : dim_(dim), step_size_(step_size), max_tree_depth_(max_tree_depth),
      normal_dist_(0.0, 1.0) {
    rng_.seed(std::random_device{}());
}

void NUTS::leapfrog(Eigen::VectorXd& q, Eigen::VectorXd& p, double epsilon) {
    p += 0.5 * epsilon * gradient_(q);
    q += epsilon * p;
    p += 0.5 * epsilon * gradient_(q);
}

double NUTS::computeHamiltonian(const Eigen::VectorXd& q, const Eigen::VectorXd& p) {
    return -log_prob_(q) + 0.5 * p.squaredNorm();
}

bool NUTS::stopCriterion(const Eigen::VectorXd& q_minus, const Eigen::VectorXd& q_plus,
                        const Eigen::VectorXd& p_minus, const Eigen::VectorXd& p_plus) {
    Eigen::VectorXd delta_q = q_plus - q_minus;
    return (delta_q.dot(p_minus) < 0) || (delta_q.dot(p_plus) < 0);
}

NUTS::TreeState NUTS::buildTree(const Eigen::VectorXd& q, const Eigen::VectorXd& p,
                                double u, int v, int j, double log_prob_current) {
    TreeState state;

    if (j == 0) {
        Eigen::VectorXd q_new = q;
        Eigen::VectorXd p_new = p;
        leapfrog(q_new, p_new, v * step_size_);

        double log_prob_new = log_prob_(q_new);
        double H_new = computeHamiltonian(q_new, p_new);

        state.q_minus = q_new;
        state.q_plus = q_new;
        state.p_minus = p_new;
        state.p_plus = p_new;
        state.q_prime = q_new;
        state.n = (u <= std::exp(log_prob_new - H_new)) ? 1 : 0;
        state.s = (u < std::exp(log_prob_new - H_new + 1000.0));

        return state;
    }

    auto state_left = buildTree(q, p, u, v, j - 1, log_prob_current);

    if (!state_left.s) {
        return state_left;
    }

    TreeState state_right;
    if (v == -1) {
        state_right = buildTree(state_left.q_minus, state_left.p_minus, u, v, j - 1, log_prob_current);
    } else {
        state_right = buildTree(state_left.q_plus, state_left.p_plus, u, v, j - 1, log_prob_current);
    }

    std::uniform_real_distribution<> uniform(0.0, 1.0);
    double accept_prob = static_cast<double>(state_right.n) /
                        std::max(state_left.n + state_right.n, 1);

    if (state_right.s && uniform(rng_) < accept_prob) {
        state.q_prime = state_right.q_prime;
    } else {
        state.q_prime = state_left.q_prime;
    }

    state.q_minus = (v == -1) ? state_right.q_minus : state_left.q_minus;
    state.q_plus = (v == -1) ? state_left.q_plus : state_right.q_plus;
    state.p_minus = (v == -1) ? state_right.p_minus : state_left.p_minus;
    state.p_plus = (v == -1) ? state_left.p_plus : state_right.p_plus;

    state.s = state_right.s && !stopCriterion(state.q_minus, state.q_plus,
                                              state.p_minus, state.p_plus);
    state.n = state_left.n + state_right.n;

    return state;
}

std::vector<Eigen::VectorXd> NUTS::sample(int num_samples, int burn_in, int thin) {
    std::vector<Eigen::VectorXd> samples;
    samples.reserve(num_samples);

    int total_iterations = burn_in + num_samples * thin;
    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int iter = 0; iter < total_iterations; ++iter) {
        Eigen::VectorXd p(dim_);
        for (int i = 0; i < dim_; ++i) {
            p(i) = normal_dist_(rng_);
        }

        double log_prob_current = log_prob_(current_state_);
        double u = uniform(rng_) * std::exp(log_prob_current - 0.5 * p.squaredNorm());

        Eigen::VectorXd q_minus = current_state_;
        Eigen::VectorXd q_plus = current_state_;
        Eigen::VectorXd p_minus = p;
        Eigen::VectorXd p_plus = p;

        int j = 0;
        int n = 1;
        bool s = true;

        while (s && j < max_tree_depth_) {
            int v = (uniform(rng_) < 0.5) ? -1 : 1;

            TreeState state;
            if (v == -1) {
                state = buildTree(q_minus, p_minus, u, v, j, log_prob_current);
                q_minus = state.q_minus;
                p_minus = state.p_minus;
            } else {
                state = buildTree(q_plus, p_plus, u, v, j, log_prob_current);
                q_plus = state.q_plus;
                p_plus = state.p_plus;
            }

            if (state.s) {
                double accept_prob = std::min(1.0, static_cast<double>(state.n) / n);
                if (uniform(rng_) < accept_prob) {
                    current_state_ = state.q_prime;
                }
            }

            n += state.n;
            s = state.s && !stopCriterion(q_minus, q_plus, p_minus, p_plus);
            j++;
        }

        if (iter >= burn_in && (iter - burn_in) % thin == 0) {
            samples.push_back(current_state_);
        }
    }

    return samples;
}

// ParallelTempering 实现
ParallelTempering::ParallelTempering(int num_chains, int dim)
    : num_chains_(num_chains), dim_(dim) {
    rng_.seed(std::random_device{}());
    chain_states_.resize(num_chains);
    swap_acceptance_rates_.resize(num_chains - 1, 0.0);

    for (int i = 0; i < num_chains; ++i) {
        chain_states_[i] = Eigen::VectorXd::Zero(dim);
    }

    temperatures_.resize(num_chains);
    for (int i = 0; i < num_chains; ++i) {
        temperatures_[i] = std::pow(1.5, i);
    }
}

void ParallelTempering::setLogProbability(
    std::function<double(const Eigen::VectorXd&)> log_prob) {
    log_prob_ = log_prob;
}

void ParallelTempering::setTemperatures(const std::vector<double>& temperatures) {
    if (temperatures.size() == static_cast<size_t>(num_chains_)) {
        temperatures_ = temperatures;
    }
}

void ParallelTempering::setProposal(
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> proposal) {
    proposal_ = proposal;
}

void ParallelTempering::swapChains() {
    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int i = 0; i < num_chains_ - 1; ++i) {
        double log_prob_i = log_prob_(chain_states_[i]);
        double log_prob_j = log_prob_(chain_states_[i + 1]);

        double log_acceptance_ratio =
            (1.0 / temperatures_[i] - 1.0 / temperatures_[i + 1]) *
            (log_prob_j - log_prob_i);

        if (std::log(uniform(rng_)) < log_acceptance_ratio) {
            std::swap(chain_states_[i], chain_states_[i + 1]);
            swap_acceptance_rates_[i] += 1.0;
        }
    }
}

std::vector<Eigen::VectorXd> ParallelTempering::sample(
    int num_samples,
    int burn_in,
    int thin,
    int swap_interval) {

    std::vector<Eigen::VectorXd> samples;
    samples.reserve(num_samples);

    int total_iterations = burn_in + num_samples * thin;
    std::uniform_real_distribution<> uniform(0.0, 1.0);

    for (int iter = 0; iter < total_iterations; ++iter) {
        for (int chain = 0; chain < num_chains_; ++chain) {
            Eigen::VectorXd proposed = proposal_(chain_states_[chain]);

            double log_prob_current = log_prob_(chain_states_[chain]) / temperatures_[chain];
            double log_prob_proposed = log_prob_(proposed) / temperatures_[chain];

            double log_acceptance_ratio = log_prob_proposed - log_prob_current;

            if (std::log(uniform(rng_)) < log_acceptance_ratio) {
                chain_states_[chain] = proposed;
            }
        }

        if (iter % swap_interval == 0) {
            swapChains();
        }

        if (iter >= burn_in && (iter - burn_in) % thin == 0) {
            samples.push_back(chain_states_[0]);
        }
    }

    for (int i = 0; i < num_chains_ - 1; ++i) {
        swap_acceptance_rates_[i] /= (total_iterations / swap_interval);
    }

    return samples;
}

// AdaptiveMCMC 实现
AdaptiveMCMC::AdaptiveMCMC(int dim, double initial_step_size)
    : dim_(dim), step_size_(initial_step_size),
      target_acceptance_rate_(0.234), adaptation_interval_(100),
      normal_dist_(0.0, 1.0) {
    rng_.seed(std::random_device{}());
    covariance_ = Eigen::MatrixXd::Identity(dim, dim);
}

void AdaptiveMCMC::adaptStepSize(double current_acceptance_rate) {
    if (current_acceptance_rate > target_acceptance_rate_) {
        step_size_ *= 1.1;
    } else {
        step_size_ *= 0.9;
    }
}

void AdaptiveMCMC::adaptCovariance(
    const std::vector<Eigen::VectorXd>& recent_samples) {

    if (recent_samples.size() < 2) return;

    Eigen::VectorXd mean = Eigen::VectorXd::Zero(dim_);
    for (const auto& sample : recent_samples) {
        mean += sample;
    }
    mean /= recent_samples.size();

    Eigen::MatrixXd cov = Eigen::MatrixXd::Zero(dim_, dim_);
    for (const auto& sample : recent_samples) {
        Eigen::VectorXd diff = sample - mean;
        cov += diff * diff.transpose();
    }
    cov /= (recent_samples.size() - 1);

    covariance_ = 0.9 * covariance_ + 0.1 * cov;
}

std::vector<Eigen::VectorXd> AdaptiveMCMC::sample(
    int num_samples,
    int burn_in,
    int thin) {

    std::vector<Eigen::VectorXd> samples;
    samples.reserve(num_samples);

    std::vector<Eigen::VectorXd> recent_samples;
    int total_iterations = burn_in + num_samples * thin;
    int accepted = 0;

    std::uniform_real_distribution<> uniform(0.0, 1.0);

    Eigen::LLT<Eigen::MatrixXd> llt(covariance_);
    Eigen::MatrixXd L = llt.matrixL();

    for (int iter = 0; iter < total_iterations; ++iter) {
        Eigen::VectorXd noise(dim_);
        for (int i = 0; i < dim_; ++i) {
            noise(i) = normal_dist_(rng_);
        }

        Eigen::VectorXd proposed = current_state_ + step_size_ * L * noise;

        double log_prob_current = log_prob_(current_state_);
        double log_prob_proposed = log_prob_(proposed);

        double log_acceptance_ratio = log_prob_proposed - log_prob_current;

        if (std::log(uniform(rng_)) < log_acceptance_ratio) {
            current_state_ = proposed;
            accepted++;
        }

        recent_samples.push_back(current_state_);
        if (recent_samples.size() > static_cast<size_t>(adaptation_interval_)) {
            recent_samples.erase(recent_samples.begin());
        }

        if (iter > 0 && iter % adaptation_interval_ == 0 && iter < burn_in) {
            double current_acceptance_rate =
                static_cast<double>(accepted) / adaptation_interval_;
            adaptStepSize(current_acceptance_rate);
            adaptCovariance(recent_samples);

            llt.compute(covariance_);
            L = llt.matrixL();

            accepted = 0;
        }

        if (iter >= burn_in && (iter - burn_in) % thin == 0) {
            samples.push_back(current_state_);
        }
    }

    acceptance_rate_ = static_cast<double>(accepted) / total_iterations;
    return samples;
}

// MCMCDiagnostics 实现
double MCMCDiagnostics::gelmanRubin(
    const std::vector<std::vector<Eigen::VectorXd>>& chains) {

    if (chains.empty() || chains[0].empty()) {
        return 0.0;
    }

    int m = chains.size();
    int n = chains[0].size();
    int dim = chains[0][0].size();

    double max_rhat = 0.0;

    for (int d = 0; d < dim; ++d) {
        std::vector<double> chain_means(m);
        std::vector<double> chain_vars(m);

        for (int i = 0; i < m; ++i) {
            double sum = 0.0;
            for (int j = 0; j < n; ++j) {
                sum += chains[i][j](d);
            }
            chain_means[i] = sum / n;

            double var_sum = 0.0;
            for (int j = 0; j < n; ++j) {
                double diff = chains[i][j](d) - chain_means[i];
                var_sum += diff * diff;
            }
            chain_vars[i] = var_sum / (n - 1);
        }

        double overall_mean = 0.0;
        for (double mean : chain_means) {
            overall_mean += mean;
        }
        overall_mean /= m;

        double B = 0.0;
        for (double mean : chain_means) {
            double diff = mean - overall_mean;
            B += diff * diff;
        }
        B = B * n / (m - 1);

        double W = 0.0;
        for (double var : chain_vars) {
            W += var;
        }
        W /= m;

        double var_plus = ((n - 1.0) / n) * W + (1.0 / n) * B;
        double rhat = std::sqrt(var_plus / W);

        max_rhat = std::max(max_rhat, rhat);
    }

    return max_rhat;
}

double MCMCDiagnostics::effectiveSampleSize(
    const std::vector<Eigen::VectorXd>& samples) {

    if (samples.empty()) return 0.0;

    int n = samples.size();
    int dim = samples[0].size();

    double min_ess = std::numeric_limits<double>::infinity();

    for (int d = 0; d < dim; ++d) {
        std::vector<double> values(n);
        for (int i = 0; i < n; ++i) {
            values[i] = samples[i](d);
        }

        double mean = std::accumulate(values.begin(), values.end(), 0.0) / n;

        double var = 0.0;
        for (double val : values) {
            double diff = val - mean;
            var += diff * diff;
        }
        var /= (n - 1);

        auto acf = autocorrelation(samples, std::min(n / 2, 100));

        double sum_acf = 0.0;
        for (size_t lag = 1; lag < acf.size(); ++lag) {
            if (acf[lag] < 0.05) break;
            sum_acf += acf[lag];
        }

        double ess = n / (1.0 + 2.0 * sum_acf);
        min_ess = std::min(min_ess, ess);
    }

    return min_ess;
}

std::vector<double> MCMCDiagnostics::autocorrelation(
    const std::vector<Eigen::VectorXd>& samples,
    int max_lag) {

    if (samples.empty()) return {};

    int n = samples.size();
    int dim = samples[0].size();

    std::vector<double> acf(max_lag + 1, 0.0);

    for (int d = 0; d < dim; ++d) {
        std::vector<double> values(n);
        for (int i = 0; i < n; ++i) {
            values[i] = samples[i](d);
        }

        double mean = std::accumulate(values.begin(), values.end(), 0.0) / n;

        double var = 0.0;
        for (double val : values) {
            double diff = val - mean;
            var += diff * diff;
        }

        for (int lag = 0; lag <= max_lag && lag < n; ++lag) {
            double cov = 0.0;
            for (int i = 0; i < n - lag; ++i) {
                cov += (values[i] - mean) * (values[i + lag] - mean);
            }
            acf[lag] += cov / var;
        }
    }

    for (double& val : acf) {
        val /= dim;
    }

    return acf;
}

bool MCMCDiagnostics::hasConverged(
    const std::vector<std::vector<Eigen::VectorXd>>& chains,
    double threshold) {

    double rhat = gelmanRubin(chains);
    return rhat < threshold;
}

Eigen::VectorXd MCMCDiagnostics::mcmcError(
    const std::vector<Eigen::VectorXd>& samples) {

    if (samples.empty()) return Eigen::VectorXd();

    int n = samples.size();
    int dim = samples[0].size();

    Eigen::VectorXd errors(dim);

    for (int d = 0; d < dim; ++d) {
        std::vector<double> values(n);
        for (int i = 0; i < n; ++i) {
            values[i] = samples[i](d);
        }

        double mean = std::accumulate(values.begin(), values.end(), 0.0) / n;

        double var = 0.0;
        for (double val : values) {
            double diff = val - mean;
            var += diff * diff;
        }
        var /= (n - 1);

        double ess = effectiveSampleSize(samples);
        errors(d) = std::sqrt(var / ess);
    }

    return errors;
}

} // namespace bayesian
} // namespace hala