#include "../bayesian_optimization.hpp"
#include <cassert>
#include <iostream>
#include <cmath>

using namespace hala::bayesian;

void testRBFKernel() {
    std::cout << "Testing RBF Kernel..." << std::endl;

    RBFKernel kernel(1.0, 1.0);

    Eigen::VectorXd x1(2);
    x1 << 0.0, 0.0;
    Eigen::VectorXd x2(2);
    x2 << 1.0, 1.0;

    double k = kernel.compute(x1, x2);
    assert(k > 0.0 && k <= 1.0);

    // 相同点的核值应该是variance
    double k_same = kernel.compute(x1, x1);
    assert(std::abs(k_same - 1.0) < 1e-6);

    std::cout << "  ✓ Kernel computation" << std::endl;

    // 测试核矩阵
    std::vector<Eigen::VectorXd> X = {x1, x2};
    auto K = kernel.computeMatrix(X, X);
    assert(K.rows() == 2 && K.cols() == 2);
    assert(std::abs(K(0, 0) - 1.0) < 1e-6);
    assert(std::abs(K(1, 1) - 1.0) < 1e-6);

    std::cout << "  ✓ Kernel matrix" << std::endl;

    std::cout << "RBF Kernel tests passed!" << std::endl;
}

void testGaussianProcess() {
    std::cout << "Testing Gaussian Process..." << std::endl;

    auto kernel = std::make_shared<RBFKernel>(1.0, 1.0);
    GaussianProcess gp(kernel, 1e-6);

    // 训练数据
    std::vector<Eigen::VectorXd> X_train;
    Eigen::VectorXd y_train(3);

    for (int i = 0; i < 3; ++i) {
        Eigen::VectorXd x(1);
        x << i * 1.0;
        X_train.push_back(x);
        y_train(i) = std::sin(i * 1.0);
    }

    gp.fit(X_train, y_train);

    std::cout << "  ✓ GP fitting" << std::endl;

    // 预测
    std::vector<Eigen::VectorXd> X_test;
    Eigen::VectorXd x_test(1);
    x_test << 1.5;
    X_test.push_back(x_test);

    auto mean = gp.predict(X_test);
    assert(mean.size() == 1);

    auto [mean_unc, var_unc] = gp.predictWithUncertainty(X_test);
    assert(mean_unc.size() == 1);
    assert(var_unc.size() == 1);
    assert(var_unc(0) >= 0.0);

    std::cout << "  ✓ GP prediction" << std::endl;

    // 对数边际似然
    double lml = gp.logMarginalLikelihood();
    assert(!std::isnan(lml) && !std::isinf(lml));

    std::cout << "  ✓ Log marginal likelihood: " << lml << std::endl;

    std::cout << "Gaussian Process tests passed!" << std::endl;
}

void testAcquisitionFunctions() {
    std::cout << "Testing Acquisition Functions..." << std::endl;

    auto kernel = std::make_shared<RBFKernel>(1.0, 1.0);
    GaussianProcess gp(kernel, 1e-6);

    // 训练数据
    std::vector<Eigen::VectorXd> X_train;
    Eigen::VectorXd y_train(3);

    for (int i = 0; i < 3; ++i) {
        Eigen::VectorXd x(1);
        x << i * 1.0;
        X_train.push_back(x);
        y_train(i) = i * 1.0;
    }

    gp.fit(X_train, y_train);

    Eigen::VectorXd x_test(1);
    x_test << 1.5;

    // 测试EI
    ExpectedImprovement ei(0.01);
    double ei_val = ei.evaluate(x_test, gp, X_train, y_train);
    assert(ei_val >= 0.0);

    std::cout << "  ✓ Expected Improvement: " << ei_val << std::endl;

    // 测试UCB
    UpperConfidenceBound ucb(2.0);
    double ucb_val = ucb.evaluate(x_test, gp, X_train, y_train);
    assert(!std::isnan(ucb_val));

    std::cout << "  ✓ Upper Confidence Bound: " << ucb_val << std::endl;

    std::cout << "Acquisition Functions tests passed!" << std::endl;
}

void testBayesianOptimizer() {
    std::cout << "Testing Bayesian Optimizer..." << std::endl;

    // 简单的1D函数
    auto objective = [](const Eigen::VectorXd& x) {
        return -(x(0) - 2.0) * (x(0) - 2.0) + 5.0;
    };

    int dim = 1;
    auto kernel = std::make_shared<RBFKernel>(1.0, 1.0);
    auto acquisition = std::make_shared<ExpectedImprovement>(0.01);

    BayesianOptimizer optimizer(dim, kernel, acquisition);

    Eigen::VectorXd lower(1);
    lower << -5.0;
    Eigen::VectorXd upper(1);
    upper << 5.0;

    optimizer.setBounds(lower, upper);
    optimizer.setObjective(objective);

    auto best_point = optimizer.optimize(10, 3);

    assert(best_point.size() == 1);
    assert(best_point(0) >= -5.0 && best_point(0) <= 5.0);

    double best_value = optimizer.getBestValue();
    assert(best_value <= 5.0);  // 真实最大值

    std::cout << "  ✓ Optimization completed" << std::endl;
    std::cout << "  Best point: " << best_point(0) << std::endl;
    std::cout << "  Best value: " << best_value << std::endl;

    std::cout << "Bayesian Optimizer tests passed!" << std::endl;
}

int main() {
    std::cout << "=== Bayesian Optimization Tests ===" << std::endl;

    try {
        testRBFKernel();
        testGaussianProcess();
        testAcquisitionFunctions();
        testBayesianOptimizer();

        std::cout << "\n✓ All tests passed!" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "\n✗ Test failed: " << e.what() << std::endl;
        return 1;
    }
}
