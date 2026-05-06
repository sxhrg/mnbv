#ifndef HALA_SELF_SUPERVISED_CONTRASTIVE_METHODS_HPP
#define HALA_SELF_SUPERVISED_CONTRASTIVE_METHODS_HPP

#include <vector>
#include <memory>
#include <queue>
#include <functional>

namespace hala {
namespace self_supervised {

// SimCLR框架
class SimCLR {
public:
    struct Config {
        float temperature = 0.07f;
        int projection_dim = 128;
        int batch_size = 256;
        bool normalize_embeddings = true;
    };

    explicit SimCLR(const Config& config);

    // 计算NT-Xent损失
    float compute_nt_xent_loss(const std::vector<std::vector<float>>& embeddings_i,
                               const std::vector<std::vector<float>>& embeddings_j);

    // 投影头
    std::vector<float> projection_head(const std::vector<float>& features);

    // 归一化嵌入
    std::vector<float> normalize(const std::vector<float>& embedding);

    // 计算相似度矩阵
    std::vector<std::vector<float>> compute_similarity_matrix(
        const std::vector<std::vector<float>>& embeddings);

private:
    Config config_;

    float cosine_similarity(const std::vector<float>& a,
                           const std::vector<float>& b);
};

// MoCo框架
class MoCo {
public:
    struct Config {
        float temperature = 0.07f;
        int queue_size = 65536;
        float momentum = 0.999f;
        int embedding_dim = 128;
    };

    explicit MoCo(const Config& config);

    // 计算对比损失
    float compute_loss(const std::vector<float>& query,
                      const std::vector<float>& key_positive,
                      const std::vector<std::vector<float>>& key_negatives);

    // 更新动量编码器
    void update_momentum_encoder(const std::vector<float>& encoder_params,
                                 std::vector<float>& momentum_params);

    // 更新队列
    void enqueue_and_dequeue(const std::vector<std::vector<float>>& keys);

    // 获取队列
    const std::vector<std::vector<float>>& get_queue() const;

    // 清空队列
    void clear_queue();

private:
    Config config_;
    std::queue<std::vector<float>> queue_;
    std::vector<std::vector<float>> queue_storage_;

    float compute_similarity(const std::vector<float>& a,
                            const std::vector<float>& b);
};

// BYOL框架
class BYOL {
public:
    struct Config {
        float momentum = 0.996f;
        int projection_dim = 256;
        int prediction_dim = 256;
        bool use_batch_norm = true;
    };

    explicit BYOL(const Config& config);

    // 计算BYOL损失
    float compute_loss(const std::vector<float>& online_pred,
                      const std::vector<float>& target_proj);

    // 预测头
    std::vector<float> prediction_head(const std::vector<float>& projection);

    // 投影头
    std::vector<float> projection_head(const std::vector<float>& features);

    // 更新目标网络
    void update_target_network(const std::vector<float>& online_params,
                              std::vector<float>& target_params);

    // 归一化
    std::vector<float> normalize(const std::vector<float>& vec);

private:
    Config config_;

    float mean_squared_error(const std::vector<float>& pred,
                            const std::vector<float>& target);
};

// SwAV框架
class SwAV {
public:
    struct Config {
        int num_prototypes = 3000;
        float temperature = 0.1f;
        int num_crops = 2;
        int queue_length = 3840;
        float epsilon = 0.05f;
        int sinkhorn_iterations = 3;
    };

    explicit SwAV(const Config& config);

    // 计算SwAV损失
    float compute_loss(const std::vector<std::vector<float>>& embeddings,
                      const std::vector<std::vector<float>>& prototypes);

    // Sinkhorn-Knopp算法
    std::vector<std::vector<float>> sinkhorn_knopp(
        const std::vector<std::vector<float>>& scores);

    // 更新原型
    void update_prototypes(const std::vector<std::vector<float>>& embeddings,
                          std::vector<std::vector<float>>& prototypes);

    // 计算代码（聚类分配）
    std::vector<std::vector<float>> compute_codes(
        const std::vector<std::vector<float>>& embeddings,
        const std::vector<std::vector<float>>& prototypes);

    // 交叉熵损失
    float cross_entropy_loss(const std::vector<float>& pred,
                            const std::vector<float>& target);

private:
    Config config_;
    std::vector<std::vector<float>> prototype_queue_;

    std::vector<std::vector<float>> compute_similarity_scores(
        const std::vector<std::vector<float>>& embeddings,
        const std::vector<std::vector<float>>& prototypes);
};

// Barlow Twins
class BarlowTwins {
public:
    struct Config {
        float lambda = 0.005f;  // 非对角项权重
        int projection_dim = 8192;
        bool normalize_embeddings = true;
    };

    explicit BarlowTwins(const Config& config);

    // 计算Barlow Twins损失
    float compute_loss(const std::vector<std::vector<float>>& embeddings_a,
                      const std::vector<std::vector<float>>& embeddings_b);

    // 计算交叉相关矩阵
    std::vector<std::vector<float>> compute_cross_correlation(
        const std::vector<std::vector<float>>& embeddings_a,
        const std::vector<std::vector<float>>& embeddings_b);

    // 投影头
    std::vector<float> projection_head(const std::vector<float>& features);

    // 批归一化
    std::vector<std::vector<float>> batch_normalize(
        const std::vector<std::vector<float>>& embeddings);

private:
    Config config_;

    std::vector<float> compute_mean(
        const std::vector<std::vector<float>>& embeddings);

    std::vector<float> compute_std(
        const std::vector<std::vector<float>>& embeddings,
        const std::vector<float>& mean);
};

// 对比学习管理器
class ContrastiveLearningManager {
public:
    enum class Method {
        SIMCLR,
        MOCO,
        BYOL,
        SWAV,
        BARLOW_TWINS
    };

    ContrastiveLearningManager();

    // 设置方法
    void set_method(Method method);
    Method get_method() const;

    // 设置框架
    void set_simclr(std::shared_ptr<SimCLR> framework);
    void set_moco(std::shared_ptr<MoCo> framework);
    void set_byol(std::shared_ptr<BYOL> framework);
    void set_swav(std::shared_ptr<SwAV> framework);
    void set_barlow_twins(std::shared_ptr<BarlowTwins> framework);

    // 训练步骤
    struct TrainingStats {
        float loss = 0.0f;
        int num_samples = 0;
        float learning_rate = 0.0f;
        int epoch = 0;
    };

    TrainingStats get_stats() const;
    void update_stats(const TrainingStats& stats);

    // 数据增强
    struct Augmentation {
        bool random_crop = true;
        bool random_flip = true;
        bool color_jitter = true;
        bool gaussian_blur = true;
        float crop_scale_min = 0.08f;
        float crop_scale_max = 1.0f;
    };

    void set_augmentation(const Augmentation& aug);
    Augmentation get_augmentation() const;

private:
    Method current_method_;
    std::shared_ptr<SimCLR> simclr_;
    std::shared_ptr<MoCo> moco_;
    std::shared_ptr<BYOL> byol_;
    std::shared_ptr<SwAV> swav_;
    std::shared_ptr<BarlowTwins> barlow_twins_;

    TrainingStats stats_;
    Augmentation augmentation_;
};

} // namespace self_supervised
} // namespace hala

#endif // HALA_SELF_SUPERVISED_CONTRASTIVE_METHODS_HPP
