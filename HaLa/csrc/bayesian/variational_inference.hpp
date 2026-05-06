#pragma once

#include <vector>
#include <functional>
#include <memory>
#include <Eigen/Dense>

namespace hala {
namespace bayesian {

// 变分推断基类
class VariationalInference {
public:
    virtual ~VariationalInference() = default;

    virtual void fit(int max_iterations = 1000, double tolerance = 1e-6) = 0;
    virtual Eigen::VectorXd getMean() const = 0;
    virtual Eigen::MatrixXd getCovariance() const = 0;
    virtual double getELBO() const = 0;

protected:
    double elbo_ = 0.0;
};

// 平均场变分推断
class MeanFieldVI : public VariationalInference {
public:
    MeanFieldVI(int dim);

    void setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint);
    void setLogJointGradient(std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient);

    void fit(int max_iterations = 1000, double tolerance = 1e-6) override;

    Eigen::VectorXd getMean() const override { return mean_; }
    Eigen::MatrixXd getCovariance() const override;
    double getELBO() const override { return elbo_; }

    Eigen::VectorXd sample() const;
    std::vector<Eigen::VectorXd> sample(int num_samples) const;

private:
    int dim_;
    Eigen::VectorXd mean_;
    Eigen::VectorXd log_std_;
    std::function<double(const Eigen::VectorXd&)> log_joint_;
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient_;

    double computeELBO(int num_samples = 100);
    void updateParameters(double learning_rate);
};

// 全协方差变分推断
class FullCovarianceVI : public VariationalInference {
public:
    FullCovarianceVI(int dim);

    void setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint);
    void setLogJointGradient(std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient);

    void fit(int max_iterations = 1000, double tolerance = 1e-6) override;

    Eigen::VectorXd getMean() const override { return mean_; }
    Eigen::MatrixXd getCovariance() const override;
    double getELBO() const override { return elbo_; }

    Eigen::VectorXd sample() const;

private:
    int dim_;
    Eigen::VectorXd mean_;
    Eigen::MatrixXd L_;  // Cholesky分解的下三角矩阵
    std::function<double(const Eigen::VectorXd&)> log_joint_;
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient_;

    double computeELBO(int num_samples = 100);
};

// 黑盒变分推断（BBVI）
class BlackBoxVI : public VariationalInference {
public:
    BlackBoxVI(int dim);

    void setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint);
    void setLearningRate(double lr) { learning_rate_ = lr; }
    void setNumSamples(int n) { num_samples_ = n; }

    void fit(int max_iterations = 1000, double tolerance = 1e-6) override;

    Eigen::VectorXd getMean() const override { return mean_; }
    Eigen::MatrixXd getCovariance() const override;
    double getELBO() const override { return elbo_; }

    Eigen::VectorXd sample() const;

private:
    int dim_;
    Eigen::VectorXd mean_;
    Eigen::VectorXd log_std_;
    double learning_rate_;
    int num_samples_;
    std::function<double(const Eigen::VectorXd&)> log_joint_;

    double computeELBO();
    Eigen::VectorXd computeGradient();
};

// 自动微分变分推断（ADVI）
class ADVI : public VariationalInference {
public:
    ADVI(int dim);

    void setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint);
    void setLogJointGradient(std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient);

    void setLearningRate(double lr) { learning_rate_ = lr; }
    void setNumSamples(int n) { num_samples_ = n; }

    void fit(int max_iterations = 1000, double tolerance = 1e-6) override;

    Eigen::VectorXd getMean() const override;
    Eigen::MatrixXd getCovariance() const override;
    double getELBO() const override { return elbo_; }

    Eigen::VectorXd sample() const;

private:
    int dim_;
    Eigen::VectorXd zeta_;  // 无约束空间的参数
    Eigen::VectorXd log_std_;
    double learning_rate_;
    int num_samples_;
    std::function<double(const Eigen::VectorXd&)> log_joint_;
    std::function<Eigen::VectorXd(const Eigen::VectorXd&)> gradient_;

    Eigen::VectorXd transform(const Eigen::VectorXd& z) const;
    double computeELBO();
};

// 归一化流（Normalizing Flow）
class NormalizingFlow {
public:
    virtual ~NormalizingFlow() = default;

    virtual Eigen::VectorXd forward(const Eigen::VectorXd& z) const = 0;
    virtual Eigen::VectorXd inverse(const Eigen::VectorXd& x) const = 0;
    virtual double logDetJacobian(const Eigen::VectorXd& z) const = 0;

    virtual void updateParameters(const Eigen::VectorXd& gradient, double learning_rate) = 0;
};

// 平面流（Planar Flow）
class PlanarFlow : public NormalizingFlow {
public:
    PlanarFlow(int dim);

    Eigen::VectorXd forward(const Eigen::VectorXd& z) const override;
    Eigen::VectorXd inverse(const Eigen::VectorXd& x) const override;
    double logDetJacobian(const Eigen::VectorXd& z) const override;

    void updateParameters(const Eigen::VectorXd& gradient, double learning_rate) override;

private:
    int dim_;
    Eigen::VectorXd w_;
    Eigen::VectorXd u_;
    double b_;

    double h(double x) const;
    double h_prime(double x) const;
};

// 径向流（Radial Flow）
class RadialFlow : public NormalizingFlow {
public:
    RadialFlow(int dim);

    Eigen::VectorXd forward(const Eigen::VectorXd& z) const override;
    Eigen::VectorXd inverse(const Eigen::VectorXd& x) const override;
    double logDetJacobian(const Eigen::VectorXd& z) const override;

    void updateParameters(const Eigen::VectorXd& gradient, double learning_rate) override;

private:
    int dim_;
    Eigen::VectorXd z0_;
    double alpha_;
    double beta_;
};

// 流变分推断
class FlowVI : public VariationalInference {
public:
    FlowVI(int dim);

    void addFlow(std::shared_ptr<NormalizingFlow> flow);
    void setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint);

    void fit(int max_iterations = 1000, double tolerance = 1e-6) override;

    Eigen::VectorXd getMean() const override;
    Eigen::MatrixXd getCovariance() const override;
    double getELBO() const override { return elbo_; }

    Eigen::VectorXd sample() const;

private:
    int dim_;
    std::vector<std::shared_ptr<NormalizingFlow>> flows_;
    Eigen::VectorXd base_mean_;
    Eigen::VectorXd base_log_std_;
    std::function<double(const Eigen::VectorXd&)> log_joint_;

    double computeELBO(int num_samples = 100);
    Eigen::VectorXd sampleBase() const;
};

// 结构化变分推断
class StructuredVI : public VariationalInference {
public:
    StructuredVI(int dim);

    void setLogJoint(std::function<double(const Eigen::VectorXd&)> log_joint);
    void setStructure(const std::vector<std::vector<int>>& groups);

    void fit(int max_iterations = 1000, double tolerance = 1e-6) override;

    Eigen::VectorXd getMean() const override { return mean_; }
    Eigen::MatrixXd getCovariance() const override;
    double getELBO() const override { return elbo_; }

private:
    int dim_;
    Eigen::VectorXd mean_;
    std::vector<Eigen::MatrixXd> group_covariances_;
    std::vector<std::vector<int>> groups_;
    std::function<double(const Eigen::VectorXd&)> log_joint_;

    double computeELBO(int num_samples = 100);
};

// 变分推断工具
class VIUtils {
public:
    // 计算KL散度
    static double klDivergence(const Eigen::VectorXd& mean1,
                              const Eigen::MatrixXd& cov1,
                              const Eigen::VectorXd& mean2,
                              const Eigen::MatrixXd& cov2);

    // 重参数化技巧
    static Eigen::VectorXd reparameterize(const Eigen::VectorXd& mean,
                                         const Eigen::VectorXd& std);

    // 计算熵
    static double entropy(const Eigen::MatrixXd& covariance);

    // 自然梯度
    static Eigen::VectorXd naturalGradient(const Eigen::VectorXd& gradient,
                                          const Eigen::MatrixXd& fisher_info);
};

} // namespace bayesian
} // namespace hala
