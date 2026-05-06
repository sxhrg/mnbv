#include "../mcmc.hpp"
#include <iostream>
#include <cmath>

using namespace hala::bayesian;

// 目标分布：二维高斯分布
double logGaussian(const Eigen::VectorXd& x) {
    Eigen::Vector2d mean(0.0, 0.0);
    Eigen::Matrix2d cov;
    cov << 1.0, 0.5,
           0.5, 1.0;

    Eigen::Vector2d diff = x - mean;
    Eigen::Matrix2d cov_inv = cov.inverse();

    return -0.5 * diff.transpose() * cov_inv * diff;
}

// 梯度
Eigen::VectorXd gradientGaussian(const Eigen::VectorXd& x) {
    Eigen::Vector2d mean(0.0, 0.0);
    Eigen::Matrix2d cov;
    cov << 1.0, 0.5,
           0.5, 1.0;

    Eigen::Matrix2d cov_inv = cov.inverse();
    return -cov_inv * (x - mean);
}

int main() {
    std::cout << "=== MCMC Sampling Example ===" << std::endl;

    int dim = 2;
    int num_samples = 1000;
    int burn_in = 500;

    // 1. Metropolis-Hastings
    std::cout << "\n--- Metropolis-Hastings ---" << std::endl;
    MetropolisHastings mh(dim, 0.5);
    mh.setLogProbability(logGaussian);
    mh.setInitialState(Eigen::Vector2d(0.0, 0.0));

    auto mh_samples = mh.sample(num_samples, burn_in);
    std::cout << "Generated " << mh_samples.size() << " samples" << std::endl;
    std::cout << "Acceptance rate: " << mh.getAcceptanceRate() << std::endl;

    // 计算样本均值
    Eigen::Vector2d mh_mean = Eigen::Vector2d::Zero();
    for (const auto& sample : mh_samples) {
        mh_mean += sample;
    }
    mh_mean /= mh_samples.size();
    std::cout << "Sample mean: [" << mh_mean(0) << ", " << mh_mean(1) << "]" << std::endl;

    // 2. Hamiltonian Monte Carlo
    std::cout << "\n--- Hamiltonian Monte Carlo ---" << std::endl;
    HamiltonianMonteCarlo hmc(dim, 0.1, 10);
    hmc.setLogProbability(logGaussian);
    hmc.setGradient(gradientGaussian);
    hmc.setInitialState(Eigen::Vector2d(0.0, 0.0));

    auto hmc_samples = hmc.sample(num_samples, burn_in);
    std::cout << "Generated " << hmc_samples.size() << " samples" << std::endl;
    std::cout << "Acceptance rate: " << hmc.getAcceptanceRate() << std::endl;

    Eigen::Vector2d hmc_mean = Eigen::Vector2d::Zero();
    for (const auto& sample : hmc_samples) {
        hmc_mean += sample;
    }
    hmc_mean /= hmc_samples.size();
    std::cout << "Sample mean: [" << hmc_mean(0) << ", " << hmc_mean(1) << "]" << std::endl;

    // 3. NUTS
    std::cout << "\n--- NUTS (No-U-Turn Sampler) ---" << std::endl;
    NUTS nuts(dim, 0.1, 10);
    nuts.setLogProbability(logGaussian);
    nuts.setGradient(gradientGaussian);
    nuts.setInitialState(Eigen::Vector2d(0.0, 0.0));

    auto nuts_samples = nuts.sample(num_samples, burn_in);
    std::cout << "Generated " << nuts_samples.size() << " samples" << std::endl;

    Eigen::Vector2d nuts_mean = Eigen::Vector2d::Zero();
    for (const auto& sample : nuts_samples) {
        nuts_mean += sample;
    }
    nuts_mean /= nuts_samples.size();
    std::cout << "Sample mean: [" << nuts_mean(0) << ", " << nuts_mean(1) << "]" << std::endl;

    // 4. MCMC诊断
    std::cout << "\n--- MCMC Diagnostics ---" << std::endl;

    // 有效样本量
    double ess = MCMCDiagnostics::effectiveSampleSize(hmc_samples);
    std::cout << "Effective sample size (HMC): " << ess << std::endl;

    // 自相关
    auto acf = MCMCDiagnostics::autocorrelation(hmc_samples, 20);
    std::cout << "Autocorrelation (first 5 lags): ";
    for (int i = 0; i < 5 && i < static_cast<int>(acf.size()); ++i) {
        std::cout << acf[i] << " ";
    }
    std::cout << std::endl;

    // Gelman-Rubin统计量（需要多条链）
    std::vector<std::vector<Eigen::VectorXd>> chains;
    for (int i = 0; i < 3; ++i) {
        MetropolisHastings mh_chain(dim, 0.5);
        mh_chain.setLogProbability(logGaussian);
        mh_chain.setInitialState(Eigen::Vector2d::Random());
        chains.push_back(mh_chain.sample(500, 250));
    }

    double rhat = MCMCDiagnostics::gelmanRubin(chains);
    std::cout << "Gelman-Rubin statistic: " << rhat << std::endl;
    std::cout << "Converged: " << (rhat < 1.1 ? "Yes" : "No") << std::endl;

    std::cout << "\n=== Example completed ===" << std::endl;

    return 0;
}
