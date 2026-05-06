#include "../mcmc.hpp"
#include <cassert>
#include <iostream>
#include <cmath>

using namespace hala::bayesian;

// 简单的目标分布
double simpleLogProb(const Eigen::VectorXd& x) {
    return -0.5 * x.squaredNorm();
}

Eigen::VectorXd simpleGradient(const Eigen::VectorXd& x) {
    return -x;
}

void testMetropolisHastings() {
    std::cout << "Testing Metropolis-Hastings..." << std::endl;

    int dim = 2;
    MetropolisHastings mh(dim, 0.5);
    mh.setLogProbability(simpleLogProb);
    mh.setInitialState(Eigen::VectorXd::Zero(dim));

    auto samples = mh.sample(100, 50, 1);

    assert(samples.size() == 100);
    assert(samples[0].size() == dim);
    assert(mh.getAcceptanceRate() > 0.0 && mh.getAcceptanceRate() <= 1.0);

    std::cout << "  ✓ Sampling works" << std::endl;
    std::cout << "  Acceptance rate: " << mh.getAcceptanceRate() << std::endl;

    std::cout << "Metropolis-Hastings tests passed!" << std::endl;
}

void testHMC() {
    std::cout << "Testing Hamiltonian Monte Carlo..." << std::endl;

    int dim = 2;
    HamiltonianMonteCarlo hmc(dim, 0.1, 10);
    hmc.setLogProbability(simpleLogProb);
    hmc.setGradient(simpleGradient);
    hmc.setInitialState(Eigen::VectorXd::Zero(dim));

    auto samples = hmc.sample(100, 50, 1);

    assert(samples.size() == 100);
    assert(samples[0].size() == dim);
    assert(hmc.getAcceptanceRate() > 0.0);

    std::cout << "  ✓ Sampling works" << std::endl;
    std::cout << "  Acceptance rate: " << hmc.getAcceptanceRate() << std::endl;

    std::cout << "HMC tests passed!" << std::endl;
}

void testMCMCDiagnostics() {
    std::cout << "Testing MCMC Diagnostics..." << std::endl;

    // 生成一些样本
    std::vector<Eigen::VectorXd> samples;
    for (int i = 0; i < 100; ++i) {
        Eigen::VectorXd sample(2);
        sample << i * 0.1, i * 0.1;
        samples.push_back(sample);
    }

    // 测试自相关
    auto acf = MCMCDiagnostics::autocorrelation(samples, 10);
    assert(acf.size() == 11);
    assert(std::abs(acf[0] - 1.0) < 1e-6);  // lag 0应该是1

    std::cout << "  ✓ Autocorrelation" << std::endl;

    // 测试有效样本量
    double ess = MCMCDiagnostics::effectiveSampleSize(samples);
    assert(ess > 0.0);
    assert(ess <= samples.size());

    std::cout << "  ✓ Effective sample size: " << ess << std::endl;

    // 测试Gelman-Rubin
    std::vector<std::vector<Eigen::VectorXd>> chains;
    for (int c = 0; c < 3; ++c) {
        std::vector<Eigen::VectorXd> chain;
        for (int i = 0; i < 50; ++i) {
            Eigen::VectorXd sample(2);
            sample << i * 0.1 + c * 0.01, i * 0.1 + c * 0.01;
            chain.push_back(sample);
        }
        chains.push_back(chain);
    }

    double rhat = MCMCDiagnostics::gelmanRubin(chains);
    assert(rhat > 0.0);

    std::cout << "  ✓ Gelman-Rubin: " << rhat << std::endl;

    std::cout << "MCMC Diagnostics tests passed!" << std::endl;
}

void testAdaptiveMCMC() {
    std::cout << "Testing Adaptive MCMC..." << std::endl;

    int dim = 2;
    AdaptiveMCMC adaptive(dim, 1.0);
    adaptive.setLogProbability(simpleLogProb);
    adaptive.setInitialState(Eigen::VectorXd::Zero(dim));
    adaptive.setTargetAcceptanceRate(0.234);
    adaptive.setAdaptationInterval(50);

    auto samples = adaptive.sample(100, 100, 1);

    assert(samples.size() == 100);
    assert(samples[0].size() == dim);

    std::cout << "  ✓ Adaptive sampling works" << std::endl;
    std::cout << "  Final acceptance rate: " << adaptive.getAcceptanceRate() << std::endl;

    std::cout << "Adaptive MCMC tests passed!" << std::endl;
}

int main() {
    std::cout << "=== MCMC Tests ===" << std::endl;

    try {
        testMetropolisHastings();
        testHMC();
        testMCMCDiagnostics();
        testAdaptiveMCMC();

        std::cout << "\n✓ All tests passed!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "\n✗ Test failed: " << e.what() << std::endl;
        return 1;
    }
}
