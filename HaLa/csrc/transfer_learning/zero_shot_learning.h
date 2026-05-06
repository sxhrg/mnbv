#ifndef HALA_ZERO_SHOT_LEARNING_H
#define HALA_ZERO_SHOT_LEARNING_H

#include <vector>
#include <memory>
#include <string>
#include <unordered_map>

namespace hala {
namespace transfer_learning {

class Tensor;
class Module;

// 零样本学习基类
class ZeroShotLearner {
public:
    virtual ~ZeroShotLearner() = default;

    virtual void train(const std::vector<Tensor>& seen_data,
                      const std::vector<Tensor>& seen_labels,
                      const std::vector<Tensor>& seen_attributes) = 0;

    virtual Tensor predict(const Tensor& input,
                          const std::vector<Tensor>& unseen_attributes) = 0;

    virtual void save(const std::string& path) = 0;
    virtual void load(const std::string& path) = 0;
};

// 属性学习方法
class AttributeLearner : public ZeroShotLearner {
public:
    struct Config {
        int feature_dim = 2048;
        int attribute_dim = 85;
        double learning_rate = 0.001;
        int num_epochs = 100;
        int batch_size = 32;
    };

    AttributeLearner(const Config& config);

    void train(const std::vector<Tensor>& seen_data,
              const std::vector<Tensor>& seen_labels,
              const std::vector<Tensor>& seen_attributes) override;

    Tensor predict(const Tensor& input,
                  const std::vector<Tensor>& unseen_attributes) override;

    Tensor extract_features(const Tensor& input);
    Tensor predict_attributes(const Tensor& features);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    std::shared_ptr<Module> feature_extractor_;
    std::shared_ptr<Module> attribute_predictor_;
    Config config_;
};

// 语义嵌入方法
class SemanticEmbedding : public ZeroShotLearner {
public:
    enum class EmbeddingType {
        LINEAR,
        BILINEAR,
        DEEP
    };

    struct Config {
        int visual_dim = 2048;
        int semantic_dim = 300;
        int embedding_dim = 512;
        EmbeddingType type = EmbeddingType::BILINEAR;
        double learning_rate = 0.001;
        int num_epochs = 100;
        double margin = 0.2;  // Triplet loss margin
    };

    SemanticEmbedding(const Config& config);

    void train(const std::vector<Tensor>& seen_data,
              const std::vector<Tensor>& seen_labels,
              const std::vector<Tensor>& seen_attributes) override;

    Tensor predict(const Tensor& input,
                  const std::vector<Tensor>& unseen_attributes) override;

    Tensor embed_visual(const Tensor& visual_features);
    Tensor embed_semantic(const Tensor& semantic_features);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor compatibility_score(const Tensor& visual_emb, const Tensor& semantic_emb);
    Tensor triplet_loss(const Tensor& anchor, const Tensor& positive, const Tensor& negative);

    std::shared_ptr<Module> visual_encoder_;
    std::shared_ptr<Module> semantic_encoder_;
    std::shared_ptr<Module> compatibility_network_;
    Config config_;
};

// 生成模型方法 (f-CLSWGAN)
class GenerativeZSL : public ZeroShotLearner {
public:
    struct Config {
        int visual_dim = 2048;
        int attribute_dim = 85;
        int latent_dim = 100;
        int generator_hidden = 4096;
        int discriminator_hidden = 4096;
        double learning_rate = 0.0001;
        double beta1 = 0.5;
        int num_epochs = 100;
        int critic_iterations = 5;
        double cls_weight = 0.01;
    };

    GenerativeZSL(const Config& config);

    void train(const std::vector<Tensor>& seen_data,
              const std::vector<Tensor>& seen_labels,
              const std::vector<Tensor>& seen_attributes) override;

    Tensor predict(const Tensor& input,
                  const std::vector<Tensor>& unseen_attributes) override;

    Tensor generate_features(const Tensor& attributes, const Tensor& noise);

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    void train_generator_discriminator(const std::vector<Tensor>& real_features,
                                      const std::vector<Tensor>& attributes);

    Tensor wasserstein_loss(const Tensor& real_scores, const Tensor& fake_scores);

    std::shared_ptr<Module> generator_;
    std::shared_ptr<Module> discriminator_;
    std::shared_ptr<Module> classifier_;
    std::shared_ptr<Module> feature_extractor_;
    Config config_;
};

// CADA-VAE (Cross and Distribution Aligned VAE)
class CADAVAE : public ZeroShotLearner {
public:
    struct Config {
        int visual_dim = 2048;
        int attribute_dim = 85;
        int latent_dim = 64;
        int hidden_dim = 1560;
        double learning_rate = 0.0001;
        int num_epochs = 100;
        double kl_weight = 0.001;
        double cross_recon_weight = 0.1;
        double distribution_weight = 1.0;
    };

    CADAVAE(const Config& config);

    void train(const std::vector<Tensor>& seen_data,
              const std::vector<Tensor>& seen_labels,
              const std::vector<Tensor>& seen_attributes) override;

    Tensor predict(const Tensor& input,
                  const std::vector<Tensor>& unseen_attributes) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    struct VAEOutput {
        Tensor mean;
        Tensor logvar;
        Tensor sample;
    };

    VAEOutput encode_visual(const Tensor& visual);
    VAEOutput encode_attribute(const Tensor& attribute);
    Tensor decode_visual(const Tensor& latent);
    Tensor decode_attribute(const Tensor& latent);

    Tensor kl_divergence(const Tensor& mean, const Tensor& logvar);
    Tensor distribution_alignment_loss(const Tensor& mean1, const Tensor& logvar1,
                                      const Tensor& mean2, const Tensor& logvar2);

    std::shared_ptr<Module> visual_encoder_;
    std::shared_ptr<Module> attribute_encoder_;
    std::shared_ptr<Module> visual_decoder_;
    std::shared_ptr<Module> attribute_decoder_;
    std::shared_ptr<Module> classifier_;
    Config config_;
};

// Transductive Zero-Shot Learning
class TransductiveZSL : public ZeroShotLearner {
public:
    struct Config {
        int feature_dim = 2048;
        int attribute_dim = 85;
        double learning_rate = 0.001;
        int num_epochs = 100;
        double manifold_weight = 1.0;
        int num_neighbors = 5;
    };

    TransductiveZSL(const Config& config);

    void train(const std::vector<Tensor>& seen_data,
              const std::vector<Tensor>& seen_labels,
              const std::vector<Tensor>& seen_attributes) override;

    // 需要未标记的测试数据
    void set_unlabeled_data(const std::vector<Tensor>& unlabeled_data);

    Tensor predict(const Tensor& input,
                  const std::vector<Tensor>& unseen_attributes) override;

    void save(const std::string& path) override;
    void load(const std::string& path) override;

private:
    Tensor manifold_regularization(const std::vector<Tensor>& data);
    Tensor construct_graph(const std::vector<Tensor>& data);

    std::shared_ptr<Module> embedding_network_;
    std::vector<Tensor> unlabeled_data_;
    Config config_;
};

} // namespace transfer_learning
} // namespace hala

#endif // HALA_ZERO_SHOT_LEARNING_H
