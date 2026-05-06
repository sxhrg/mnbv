#include "../bayesian_optimization.hpp"
#include <iostream>
#include <cmath>

using namespace hala::bayesian;

// 测试函数：Branin函数
double branin(const Eigen::VectorXd& x) {
    double x1 = x(0);
    double x2 = x(1);

    double a = 1.0;
    double b = 5.1 / (4.0 * M_PI * M_PI);
    double c = 5.0 / M_PI;
    double r = 6.0;
    double s = 10.0;
    double t = 1.0 / (8.0 * M_PI);

    double term1 = a * std::pow(x2 - b * x1 * x1 + c * x1 - r, 2);
    double term2 = s * (1.0 - t) * std::cos(x1);
    double term3 = s;

    return -(term1 + term2 + term3);  // 负号因为我们要最大化
}

// 简单的1D函数
double simple1D(const Eigen::VectorXd& x) {
    double val = x(0);
    return -(val - 2.0) * (val - 2.0) + 5.0;  // 最大值在x=2
}

int main() {
    std::cout << "=== Bayesian Optimization Example ===" << std::endl;

    // 示例1：1D优化
    std::cout << "\n--- 1D Optimization ---" << std::endl;
    {
        int dim = 1;
        auto kernel = std::make_shared<RBFKernel>(1.0, 1.0);
        auto acquisition = std::make_shared<ExpectedImprovement>(0.01);

        BayesianOptimizer optimizer(dim, kernel, acquisition);

        Eigen::VectorXd lower(1);
        lower << -5.0;
        Eigen::VectorXd upper(1);
        upper << 5.0;

        optimizer.setBounds(lower, upper);
        optimizer.setObjective(simple1D);

        auto best_point = optimizer.optimize(20, 5);

        std::cout << "Best point found: " << best_point(0) << std::endl;
        std::cout << "Best value: " << simple1D(best_point) << std::endl;
        std::cout << "True optimum: x=2.0, f(x)=5.0" << std::endl;
    }

    // 示例2：2D优化（Branin函数）
    std::cout << "\n--- 2D Optimization (Branin Function) ---" << std::endl;
    {
        int dim = 2;
        auto kernel = std::make_shared<RBFKernel>(1.0, 1.0);
        auto acquisition = std::make_shared<UpperConfidenceBound>(2.0);

        BayesianOptimizer optimizer(dim, kernel, acquisition);

        Eigen::VectorXd lower(2);
        lower << -5.0, 0.0;
        Eigen::VectorXd upper(2);
        upper << 10.0, 15.0;

        optimizer.setBounds(lower, upper);
        optimizer.setObjective(branin);

        auto best_point = optimizer.optimize(30, 10);

        std::cout << "Best point found: [" << best_point(0) << ", "
                  << best_point(1) << "]" << std::endl;
        std::cout << "Best value: " << branin(best_point) << std::endl;
        std::cout << "Number of evaluations: "
                  << optimizer.getObservedPoints().size() << std::endl;
    }

    // 示例3：高斯过程回归
    std::cout << "\n--- Gaussian Process Regression ---" << std::endl;
    {
        auto kernel = std::make_shared<RBFKernel>(1.0, 1.0);
        GaussianProcess gp(kernel, 1e-6);

        // 训练数据
        std::vector<Eigen::VectorXd> X_train;
        Eigen::VectorXd y_train(5);

        for (int i = 0; i < 5; ++i) {
            Eigen::VectorXd x(1);
            x << i * 1.0;
            X_train.push_back(x);
            y_train(i) = std::sin(i * 1.0);
        }

        gp.fit(X_train, y_train);

        // 预测
        std::vector<Eigen::VectorXd> X_test;
        for (int i = 0; i < 10; ++i) {
            Eigen::VectorXd x(1);
            x << i * 0.5;
            X_test.push_back(x);
        }

        auto [mean, variance] = gp.predictWithUncertainty(X_test);

        std::cout << "Predictions:" << std::endl;
        for (size_t i = 0; i < X_test.size(); ++i) {
            std::cout << "x=" << X_test[i](0)
                      << ", mean=" << mean(i)
                      << ", std=" << std::sqrt(variance(i))
                      << std::endl;
        }

        std::cout << "Log marginal likelihood: "
                  << gp.logMarginalLikelihood() << std::endl;
    }

    // 示例4：多目标优化
    std::cout << "\n--- Multi-Objective Optimization ---" << std::endl;
    {
        int dim = 2;
        int num_objectives = 2;

        MultiObjectiveBayesianOptimizer optimizer(dim, num_objectives);

        auto kernel1 = std::make_shared<RBFKernel>(1.0, 1.0);
        auto kernel2 = std::make_shared<RBFKernel>(1.0, 1.0);
        optimizer.addKernel(kernel1);
        optimizer.addKernel(kernel2);

        Eigen::VectorXd lower(2);
        lower << -5.0, -5.0;
        Eigen::VectorXd upper(2);
        upper << 5.0, 5.0;
        optimizer.setBounds(lower, upper);

        // 目标函数
        auto obj1 = [](const Eigen::VectorXd& x) {
            return -(x(0) * x(0) + x(1) * x(1));  // 最小化距离
        };

        auto obj2 = [](const Eigen::VectorXd& x) {
            return x(0) + x(1);  // 最大化和
        };

        optimizer.setObjectives({obj1, obj2});

        auto pareto_front = optimizer.optimize(20, 5);

        std::cout << "Pareto front size: " << pareto_front.size() << std::endl;
        std::cout << "Pareto optimal points:" << std::endl;
        for (const auto& point : pareto_front) {
            std::cout << "  [" << point(0) << ", " << point(1) << "]" << std::endl;
        }
    }

    std::cout << "\n=== Example completed ===" << std::endl;

    return 0;
}
