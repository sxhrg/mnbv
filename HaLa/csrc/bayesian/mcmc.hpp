#pragma once

#include <vector>
#include <functional>
#include <random>
#include <memory>
#include <Eigen/Dense>

namespace hala {
namespace bayesian {

// MCMC采样器基类
class MCMCSampler {
public:
    virtual ~MCMCSampler() = default;

    virtual std::vector<Eigen::VectorXd> sample(
        int num_samples,
        int burn_in = 1000,
        int thin = 1) = 0;

    virtual void setLogProbability(
        std::function<double(const Eigen::VectorXd&)> log_prob) {
        log_prob_ = log_prob;
    }

    virtual void setInitialState(const Eigen::VectorXd& initial) {
        current_state_ = initial;
    }

    double getAcceptanceRate() const { return acceptance_rate_; }

protected:
    std::function<double(const Eigen::VectorXd&)> log_prob_;
    Eigen::VectorXd current_state_;
    double acceptance_rate_ = 0.0;
    std::mt19937 rng_;
};

// Metropolis-Hastings采样器
class MetropolisHastings : public MCMCSampler {
public:
    MetropolisHastings(int dim, double step_size = 1.0);

    void setProposalDistribution(
        std::function<Eigen::VectorXd(const Eigen::VectorXd&)> proposal);

    void setStepSize(double step_size) { step_size_ = step_size; }

    std::vector<Eigen::VectorXd> sample(
        int num_samples,
        int burn_in = 1000,
        int thin = 1) override;

private:
    int dim_;
    double step_size_;
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> proposal_;
    std::normal_distribution<> normal_dist_;
};

// Gibbs采样器
class GibbsSampler : public MCMCSampler {
public:
    GibbsSampler(int dim);

    void setConditionalSampler(
        int variable,
        std::function<double(const Eigen::VectorXd&, int)> conditional_sampler);

    std::vector<Eigen::VectorXd> sample(
        int num_samples,
        int burn_in = 1000,
        int thin = 1) override;

private:
    int dim_;
    std::vector<std::function<double(const Eigen::VectorXd&, int)>> conditional_samplers_;
};

// Hamiltonian Monte Carlo采样器
class HamiltonianMonteCarlo : public MCMCSampler {
public:
    HamiltonianMonteCarlo(int dim, double step_size = 0.1, int num_steps = 10);

    void setGradient(std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient) {
        gradient_ = gradient;
    }

    void setStepSize(double step_size) { step_size_ = step_size; }
    void setNumSteps(int num_steps) { num_steps_ = num_steps; }

    std::vector<Eigen::VectorXd> sample(
        int num_samples,
        int burn_in = 1000,
        int thin = 1) override;

private:
    int dim_;
    double step_size_;
    int num_steps_;
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient_;
    std::normal_distribution<> normal_dist_;

    void leapfrog(Eigen::VectorXd& q, Eigen::VectorXd& p);
    double computeHamiltonian(const Eigen::VectorXd& q, const Eigen::VectorXd& p);
};

// NUTS (No-U-Turn Sampler)
class NUTS : public MCMCSampler {
public:
    NUTS(int dim, double step_size = 0.1, int max_tree_depth = 10);

    void setGradient(std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient) {
        gradient_ = gradient;
    }

    void setStepSize(double step_size) { step_size_ = step_size; }
    void setMaxTreeDepth(int depth) { max_tree_depth_ = depth; }

    std::vector<Eigen::VectorXd> sample(
        int num_samples,
        int burn_in = 1000,
        int thin = 1) override;

private:
    int dim_;
    double step_size_;
    int max_tree_depth_;
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient_;
    std::normal_distribution<> normal_dist_;

    struct TreeState {
        Eigen::VectorXd q_minus;
        Eigen::VectorXd q_plus;
        Eigen::VectorXd p_minus;
        Eigen::VectorXd p_plus;
        Eigen::VectorXd q_prime;
        int n;
        bool s;
    };

    TreeState buildTree(const Eigen::VectorXd& q, const Eigen::VectorXd& p,
                       double u, int v, int j, double log_prob_current);

    void leapfrog(Eigen::VectorXd& q, Eigen::VectorXd& p, double epsilon);
    double computeHamiltonian(const Eigen::VectorXd& q, const Eigen::VectorXd& p);
    bool stopCriterion(const Eigen::VectorXd& q_minus, const Eigen::VectorXd& q_plus,
                      const Eigen::VectorXd& p_minus, const Eigen::VectorXd& p_plus);
};

// 并行回火（Parallel Tempering）
class ParallelTempering {
public:
    ParallelTempering(int num_chains, int dim);

    void setLogProbability(std::function<double(const Eigen::VectorXd&)> log_prob);
    void setTemperatures(const std::vector<double>& temperatures);
    void setProposal(std::function<Eigen::VectorXd(const Eigen::VectorXd&)> proposal);

    std::vector<Eigen::VectorXd> sample(
        int num_samples,
        int burn_in = 1000,
        int thin = 1,
        int swap_interval = 10);

    const std::vector<double>& getSwapAcceptanceRates() const {
        return swap_acceptance_rates_;
    }

private:
    int num_chains_;
    int dim_;
    std::vector<double> temperatures_;
    std::vector<Eigen::VectorXd> chain_states_;
    std::function<double(const Eigen::VectorXd&)> log_prob_;
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> proposal_;
    std::vector<double> swap_acceptance_rates_;
    std::mt19937 rng_;

    void swapChains();
};

// 自适应MCMC
class AdaptiveMCMC : public MCMCSampler {
public:
    AdaptiveMCMC(int dim, double initial_step_size = 1.0);

    void setTargetAcceptanceRate(double rate) { target_acceptance_rate_ = rate; }
    void setAdaptationInterval(int interval) { adaptation_interval_ = interval; }

    std::vector<Eigen::VectorXd> sample(
        int num_samples,
        int burn_in = 1000,
        int thin = 1) override;

private:
    int dim_;
    double step_size_;
    double target_acceptance_rate_;
    int adaptation_interval_;
    Eigen::MatrixXd covariance_;
    std::normal_distribution<> normal_dist_;

    void adaptStepSize(double current_acceptance_rate);
    void adaptCovariance(const std::vector<Eigen::VectorXd>& recent_samples);
};

// MCMC诊断工具
class MCMCDiagnostics {
public:
    // Gelman-Rubin统计量（R-hat）
    static double gelmanRubin(const std::vector<std::vector<Eigen::VectorXd>>& chains);

    // 有效样本量
    static double effectiveSampleSize(const std::vector<Eigen::VectorXd>& samples);

    // 自相关函数
    static std::vector<double> autocorrelation(
        const std::vector<Eigen::VectorXd>& samples,
        int max_lag);

    // 收敛诊断
    static bool hasConverged(const std::vector<std::vector<Eigen::VectorXd>>& chains,
                           double threshold = 1.1);

    // 计算MCMC误差
    static Eigen::VectorXd mcmcError(const std::vector<Eigen::VectorXd>& samples);
};

} // namespace bayesian
} // namespace hala
