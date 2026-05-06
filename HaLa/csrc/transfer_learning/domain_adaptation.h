#ifndef HALA_DOMAIN_ADAPTATION_H
#define HALA_DOMAIN_ADAPTATION_H

#include <vector>
#include <memory>
#include <string>

namespace hala {
namespace transfer_learning {

class Tensor;
class Module;

// 域适应基类
class DomainAdapter {
public:
    virtual ~DomainAdapter() = default;

    virtual void fit(const std::vector<Tensor>& source_data,
                    const std::vector<Tensor>& source_labels,
                    const std::vector<Tensor>& target_data) = 0;

    virtual Tensor transform(const Tensor& input, bool is_source = false) = 0;

    virtual void save(const std::string& path) = 0;
    virtual void load(const std::string& path) = 0;
};

// DANN (Domain-Adversarial Neural Network)
class DANN : public DomainAdapter {
public:
    struct Config {
        int feature_dim = 256;
        int num_classes = 10;
        double learning_rate = 0.001;
        double lambda = 1.0;  // 域对抗权重
        int num_epochs = 100;
        int batch_size = 32;
    };

    DANN(const Config& config);

    void fit(const std::vector<Tensor>& source_data,
            const std::vector<Tensor>& source_labels,
            const std::vector<Tensor>& target_data) override;

    Tensor transform(const Tensor& input, bool is_source = false) override;
    Tensor predict(const Tensor& input);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    class GradientReversalLayer {
    public:
        explicit GradientReversalLayer(double lambda) : lambda_(lambda) {}
        Tensor forward(const Tensor& input);
        Tensor backward(const Tensor& grad);
    private:
        double lambda_;
    };

    std::shared_ptr<Module> feature_extractor_;
    std::shared_ptr<Module> label_predictor_;
    std::shared_ptr<Module> domain_classifier_;
    GradientReversalLayer grl_;
    Config config_;
};

// CORAL (Correlation Alignment)
class CORAL : public DomainAdapter {
public:
    CORAL();

    void fit(const std::vector<Tensor>& source_data,
            const std::vector<Tensor>& source_labels,
            const std::vector<Tensor>& target_data) override;

    Tensor transform(const Tensor& input, bool is_source = false) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor compute_covariance(const std::vector<Tensor>& data);
    Tensor coral_loss(const Tensor& source_cov, const Tensor& target_cov);

    Tensor source_mean_;
    Tensor target_mean_;
    Tensor source_cov_;
    Tensor target_cov_;
    Tensor transform_matrix_;
};

// Deep CORAL
class DeepCORAL : public DomainAdapter {
public:
    struct Config {
        int feature_dim = 256;
        int num_classes = 10;
        double learning_rate = 0.001;
        double coral_weight = 1.0;
        int num_epochs = 100;
    };

    DeepCORAL(const Config& config);

    void fit(const std::vector<Tensor>& source_data,
            const std::vector<Tensor>& source_labels,
            const std::vector<Tensor>& target_data) override;

    Tensor transform(const Tensor& input, bool is_source = false) override;
    Tensor predict(const Tensor& input);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor coral_loss(const Tensor& source_features, const Tensor& target_features);

    std::shared_ptr<Module> feature_extractor_;
    std::shared_ptr<Module> classifier_;
    Config config_;
};

// MMD (Maximum Mean Discrepancy)
class MMD : public DomainAdapter {
public:
    enum class KernelType {
        LINEAR,
        RBF,
        POLYNOMIAL
    };

    struct Config {
        KernelType kernel = KernelType::RBF;
        double gamma = 1.0;  // RBF kernel参数
        int degree = 3;      // 多项式kernel参数
        double mmd_weight = 1.0;
    };

    MMD(const Config& config);

    void fit(const std::vector<Tensor>& source_data,
            const std::vector<Tensor>& source_labels,
            const std::vector<Tensor>& target_data) override;

    Tensor transform(const Tensor& input, bool is_source = false) override;

    double compute_mmd(const std::vector<Tensor>& source,
                      const std::vector<Tensor>& target);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor kernel(const Tensor& x, const Tensor& y);
    double mmd_loss(const std::vector<Tensor>& source,
                   const std::vector<Tensor>& target);

    Config config_;
    std::shared_ptr<Module> feature_extractor_;
};

// Deep MMD
class DeepMMD : public DomainAdapter {
public:
    struct Config {
        int feature_dim = 256;
        int num_classes = 10;
        double learning_rate = 0.001;
        double mmd_weight = 1.0;
        MMD::KernelType kernel = MMD::KernelType::RBF;
        int num_epochs = 100;
    };

    DeepMMD(const Config& config);

    void fit(const std::vector<Tensor>& source_data,
            const std::vector<Tensor>& source_labels,
            const std::vector<Tensor>& target_data) override;

    Tensor transform(const Tensor& input, bool is_source = false) override;
    Tensor predict(const Tensor& input);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    std::shared_ptr<Module> feature_extractor_;
    std::shared_ptr<Module> classifier_;
    std::shared_ptr<MMD> mmd_;
    Config config_;
};

// ADDA (Adversarial Discriminative Domain Adaptation)
class ADDA : public DomainAdapter {
public:
    struct Config {
        int feature_dim = 256;
        int num_classes = 10;
        double learning_rate = 0.001;
        double discriminator_lr = 0.0001;
        int pretrain_epochs = 50;
        int adapt_epochs = 50;
        int batch_size = 32;
    };

    ADDA(const Config& config);

    void fit(const std::vector<Tensor>& source_data,
            const std::vector<Tensor>& source_labels,
            const std::vector<Tensor>& target_data) override;

    Tensor transform(const Tensor& input, bool is_source = false) override;
    Tensor predict(const Tensor& input);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    void pretrain_source(const std::vector<Tensor>& source_data,
                        const std::vector<Tensor>& source_labels);

    void adversarial_adaptation(const std::vector<Tensor>& source_data,
                               const std::vector<Tensor>& target_data);

    std::shared_ptr<Module> source_encoder_;
    std::shared_ptr<Module> target_encoder_;
    std::shared_ptr<Module> classifier_;
    std::shared_ptr<Module> discriminator_;
    Config config_;
};

// CycleGAN域适应
class CycleGANAdapter : public DomainAdapter {
public:
    struct Config {
        int image_size = 256;
        int num_channels = 3;
        double learning_rate = 0.0002;
        double cycle_weight = 10.0;
        double identity_weight = 5.0;
        int num_epochs = 200;
        int batch_size = 1;
    };

    CycleGANAdapter(const Config& config);

    void fit(const std::vector<Tensor>& source_data,
            const std::vector<Tensor>& source_labels,
            const std::vector<Tensor>& target_data) override;

    Tensor transform(const Tensor& input, bool is_source = false) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor cycle_consistency_loss(const Tensor& real, const Tensor& reconstructed);
    Tensor identity_loss(const Tensor& real, const Tensor& same);

    std::shared_ptr<Module> generator_s2t_;  // Source to Target
    std::shared_ptr<Module> generator_t2s_;  // Target to Source
    std::shared_ptr<Module> discriminator_s_;
    std::shared_ptr<Module> discriminator_t_;
    Config config_;
};

} // namespace transfer_learning
} // namespace hala

#endif // HALA_DOMAIN_ADAPTATION_H
