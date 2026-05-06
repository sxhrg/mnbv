#pragma once

#include <vector>
#include <functional>
#include <memory>
#include <Eigen/Dense>

namespace hala {
namespace bayesian {

// 高斯过程核函数基类
class Kernel {
public:
    virtual ~Kernel() = default;

    virtual double compute(const Eigen::VectorXd& x1, const Eigen::VectorXd& x2) const = 0;
    virtual Eigen::MatrixXd computeMatrix(const std::vector<Eigen::VectorXd>& X1,
                                         const std::vector<Eigen::VectorXd>& X2) const;

    virtual Eigen::VectorXd gradient(const Eigen::VectorXd& x1,
                                    const Eigen::VectorXd& x2) const = 0;

    virtual std::vector<double> getHyperparameters() const = 0;
    virtual void setHyperparameters(const std::vector<double>& params) = 0;
};

// RBF核（径向基函数）
class RBFKernel : public Kernel {
public:
    RBFKernel(double length_scale = 1.0, double variance = 1.0);

    double compute(const Eigen::VectorXd& x1, const Eigen::VectorXd& x2) const override;
    Eigen::VectorXd gradient(const Eigen::VectorXd& x1,
                            const Eigen::VectorXd& x2) const override;

    std::vector<double> getHyperparameters() const override;
    void setHyperparameters(const std::vector<double>& params) override;

private:
    double length_scale_;
    double variance_;
};

// Matern核
class MaternKernel : public Kernel {
public:
    MaternKernel(double length_scale = 1.0, double nu = 1.5);

    double compute(const Eigen::VectorXd& x1, const Eigen::VectorXd& x2) const override;
    Eigen::VectorXd gradient(const Eigen::VectorXd& x1,
                            const Eigen::VectorXd& x2) const override;

    std::vector<double> getHyperparameters() const override;
    void setHyperparameters(const std::vector<double>& params) override;

private:
    double length_scale_;
    double nu_;
};

// 高斯过程
class GaussianProcess {
public:
    GaussianProcess(std::shared_ptr<Kernel> kernel, double noise_variance = 1e-6);

    void fit(const std::vector<Eigen::VectorXd>& X, const Eigen::VectorXd& y);

    Eigen::VectorXd predict(const std::vector<Eigen::VectorXd>& X_test) const;
    std::pair<Eigen::VectorXd, Eigen::VectorXd> predictWithUncertainty(
        const std::vector<Eigen::VectorXd>& X_test) const;

    double logMarginalLikelihood() const;

    void optimizeHyperparameters(int max_iterations = 100);

    const std::shared_ptr<Kernel>& getKernel() const { return kernel_; }
    double getNoiseVariance() const { return noise_variance_; }

private:
    std::shared_ptr<Kernel> kernel_;
    double noise_variance_;

    std::vector<Eigen::VectorXd> X_train_;
    Eigen::VectorXd y_train_;
    Eigen::MatrixXd K_inv_;
    Eigen::VectorXd alpha_;
};

// 采集函数基类
class AcquisitionFunction {
public:
    virtual ~AcquisitionFunction() = default;

    virtual double evaluate(const Eigen::VectorXd& x,
                          const GaussianProcess& gp,
                          const std::vector<Eigen::VectorXd>& X_observed,
                          const Eigen::VectorXd& y_observed) const = 0;

    virtual Eigen::VectorXd gradient(const Eigen::VectorXd& x,
                                    const GaussianProcess& gp) const = 0;
};

// 期望改进（Expected Improvement）
class ExpectedImprovement : public AcquisitionFunction {
public:
    ExpectedImprovement(double xi = 0.01);

    double evaluate(const Eigen::VectorXd& x,
                   const GaussianProcess& gp,
                   const std::vector<Eigen::VectorXd>& X_observed,
                   const Eigen::VectorXd& y_observed) const override;

    Eigen::VectorXd gradient(const Eigen::VectorXd& x,
                            const GaussianProcess& gp) const override;

private:
    double xi_;

    double normalCDF(double x) const;
    double normalPDF(double x) const;
};

// 置信上界（Upper Confidence Bound）
class UpperConfidenceBound : public AcquisitionFunction {
public:
    UpperConfidenceBound(double kappa = 2.0);

    double evaluate(const Eigen::VectorXd& x,
                   const GaussianProcess& gp,
                   const std::vector<Eigen::VectorXd>& X_observed,
                   const Eigen::VectorXd& y_observed) const override;

    Eigen::VectorXd gradient(const Eigen::VectorXd& x,
                            const GaussianProcess& gp) const override;

private:
    double kappa_;
};

// 改进概率（Probability of Improvement）
class ProbabilityOfImprovement : public AcquisitionFunction {
public:
    ProbabilityOfImprovement(double xi = 0.01);

    double evaluate(const Eigen::VectorXd& x,
                   const GaussianProcess& gp,
                   const std::vector<Eigen::VectorXd>& X_observed,
                   const Eigen::VectorXd& y_observed) const override;

    Eigen::VectorXd gradient(const Eigen::VectorXd& x,
                            const GaussianProcess& gp) const override;

private:
    double xi_;

    double normalCDF(double x) const;
};

// 贝叶斯优化器
class BayesianOptimizer {
public:
    BayesianOptimizer(int dim,
                     std::shared_ptr<Kernel> kernel,
                     std::shared_ptr<AcquisitionFunction> acquisition);

    void setBounds(const Eigen::VectorXd& lower, const Eigen::VectorXd& upper);

    void setObjective(std::function<double(const Eigen::VectorXd&)> objective);

    Eigen::VectorXd optimize(int num_iterations,
                            int num_initial_points = 10);

    const std::vector<Eigen::VectorXd>& getObservedPoints() const {
        return X_observed_;
    }

    const Eigen::VectorXd& getObservedValues() const {
        return y_observed_;
    }

    Eigen::VectorXd getBestPoint() const;
    double getBestValue() const;

private:
    int dim_;
    std::shared_ptr<Kernel> kernel_;
    std::shared_ptr<AcquisitionFunction> acquisition_;
    std::function<double(const Eigen::VectorXd&)> objective_;

    Eigen::VectorXd lower_bounds_;
    Eigen::VectorXd upper_bounds_;

    std::vector<Eigen::VectorXd> X_observed_;
    Eigen::VectorXd y_observed_;

    std::unique_ptr<GaussianProcess> gp_;

    Eigen::VectorXd sampleInitialPoint();
    Eigen::VectorXd optimizeAcquisition();
};

// 多目标贝叶斯优化
class MultiObjectiveBayesianOptimizer {
public:
    MultiObjectiveBayesianOptimizer(int dim, int num_objectives);

    void addKernel(std::shared_ptr<Kernel> kernel);
    void setBounds(const Eigen::VectorXd& lower, const Eigen::VectorXd& upper);

    void setObjectives(std::vector<std::function<double(const Eigen::VectorXd&)>> objectives);

    std::vector<Eigen::VectorXd> optimize(int num_iterations,
                                         int num_initial_points = 10);

    const std::vector<Eigen::VectorXd>& getParetoFront() const {
        return pareto_front_;
    }

private:
    int dim_;
    int num_objectives_;
    std::vector<std::shared_ptr<Kernel>> kernels_;
    std::vector<std::function<double(const Eigen::VectorXd&)>> objectives_;

    Eigen::VectorXd lower_bounds_;
    Eigen::VectorXd upper_bounds_;

    std::vector<Eigen::VectorXd> X_observed_;
    std::vector<Eigen::VectorXd> Y_observed_;
    std::vector<Eigen::VectorXd> pareto_front_;

    std::vector<std::unique_ptr<GaussianProcess>> gps_;

    bool dominates(const Eigen::VectorXd& y1, const Eigen::VectorXd& y2) const;
    void updateParetoFront();
    Eigen::VectorXd computeHypervolume() const;
};

// 约束贝叶斯优化
class ConstrainedBayesianOptimizer {
public:
    ConstrainedBayesianOptimizer(int dim,
                                std::shared_ptr<Kernel> objective_kernel,
                                std::shared_ptr<Kernel> constraint_kernel);

    void setBounds(const Eigen::VectorXd& lower, const Eigen::VectorXd& upper);
    void setObjective(std::function<double(const Eigen::VectorXd&)> objective);
    void addConstraint(std::function<double(const Eigen::VectorXd&)> constraint);

    Eigen::VectorXd optimize(int num_iterations, int num_initial_points = 10);

private:
    int dim_;
    std::shared_ptr<Kernel> objective_kernel_;
    std::shared_ptr<Kernel> constraint_kernel_;

    std::function<double(const Eigen::VectorXd&)> objective_;
    std::vector<std::function<double(const Eigen::VectorXd&)>> constraints_;

    Eigen::VectorXd lower_bounds_;
    Eigen::VectorXd upper_bounds_;

    std::vector<Eigen::VectorXd> X_observed_;
    Eigen::VectorXd y_observed_;
    std::vector<Eigen::VectorXd> c_observed_;

    std::unique_ptr<GaussianProcess> objective_gp_;
    std::vector<std::unique_ptr<GaussianProcess>> constraint_gps_;

    double evaluateConstrainedAcquisition(const Eigen::VectorXd& x) const;
};

// 批量贝叶斯优化
class BatchBayesianOptimizer {
public:
    BatchBayesianOptimizer(int dim,
                          std::shared_ptr<Kernel> kernel,
                          int batch_size);

    void setBounds(const Eigen::VectorXd& lower, const Eigen::VectorXd& upper);
    void setObjective(std::function<double(const Eigen::VectorXd&)> objective);

    std::vector<Eigen::VectorXd> suggestBatch();
    void updateWithBatch(const std::vector<Eigen::VectorXd>& X_batch,
                        const Eigen::VectorXd& y_batch);

    Eigen::VectorXd optimize(int num_iterations, int num_initial_points = 10);

private:
    int dim_;
    int batch_size_;
    std::shared_ptr<Kernel> kernel_;
    std::function<double(const Eigen::VectorXd&)> objective_;

    Eigen::VectorXd lower_bounds_;
    Eigen::VectorXd upper_bounds_;

    std::vector<Eigen::VectorXd> X_observed_;
    Eigen::VectorXd y_observed_;

    std::unique_ptr<GaussianProcess> gp_;

    std::vector<Eigen::VectorXd> selectDiverseBatch();
};

} // namespace bayesian
} // namespace hala
