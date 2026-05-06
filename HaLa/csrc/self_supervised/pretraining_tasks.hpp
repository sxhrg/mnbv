#ifndef HALA_SELF_SUPERVISED_PRETRAINING_TASKS_HPP
#define HALA_SELF_SUPERVISED_PRETRAINING_TASKS_HPP

#include <vector>
#include <memory>
#include <random>
#include <functional>

namespace hala {
namespace self_supervised {

// 掩码语言模型（MLM）
class MaskedLanguageModel {
public:
    struct Config {
        float mask_prob = 0.15f;
        float replace_prob = 0.8f;
        float random_prob = 0.1f;
        int vocab_size = 30000;
        int mask_token_id = 103;
    };

    explicit MaskedLanguageModel(const Config& config);

    // 应用掩码到输入序列
    std::vector<int> apply_mask(const std::vector<int>& input_ids,
                                 std::vector<int>& labels);

    // 计算MLM损失
    float compute_loss(const std::vector<float>& logits,
                      const std::vector<int>& labels);

    // 获取掩码位置
    std::vector<int> get_mask_positions(const std::vector<int>& input_ids);

private:
    Config config_;
    std::mt19937 rng_;
};

// 下一句预测（NSP）
class NextSentencePrediction {
public:
    struct Config {
        float negative_ratio = 0.5f;
        int max_seq_length = 512;
    };

    explicit NextSentencePrediction(const Config& config);

    // 创建NSP样本对
    struct SamplePair {
        std::vector<int> tokens_a;
        std::vector<int> tokens_b;
        bool is_next;
    };

    SamplePair create_sample(const std::vector<std::vector<int>>& sentences,
                            int current_idx);

    // 计算NSP损失
    float compute_loss(const std::vector<float>& logits, bool is_next);

private:
    Config config_;
    std::mt19937 rng_;
};

// 旋转预测
class RotationPrediction {
public:
    enum class Rotation {
        ROTATE_0 = 0,
        ROTATE_90 = 1,
        ROTATE_180 = 2,
        ROTATE_270 = 3
    };

    RotationPrediction();

    // 应用随机旋转
    std::pair<std::vector<float>, Rotation> apply_rotation(
        const std::vector<float>& image,
        int height, int width, int channels);

    // 计算旋转预测损失
    float compute_loss(const std::vector<float>& logits, Rotation rotation);

    // 旋转图像
    std::vector<float> rotate_image(const std::vector<float>& image,
                                    int height, int width, int channels,
                                    Rotation rotation);

private:
    std::mt19937 rng_;
};

// 拼图求解
class JigsawPuzzle {
public:
    struct Config {
        int grid_size = 3;  // 3x3 拼图
        int num_permutations = 100;
        int patch_size = 64;
    };

    explicit JigsawPuzzle(const Config& config);

    // 创建拼图
    struct PuzzleData {
        std::vector<std::vector<float>> patches;
        std::vector<int> permutation;
        int original_order;
    };

    PuzzleData create_puzzle(const std::vector<float>& image,
                            int height, int width, int channels);

    // 计算拼图损失
    float compute_loss(const std::vector<float>& logits,
                      const std::vector<int>& permutation);

    // 提取图像块
    std::vector<std::vector<float>> extract_patches(
        const std::vector<float>& image,
        int height, int width, int channels);

private:
    Config config_;
    std::mt19937 rng_;
    std::vector<std::vector<int>> permutations_;

    void generate_permutations();
};

// 上下文预测
class ContextPrediction {
public:
    struct Config {
        int context_size = 5;
        int num_negatives = 5;
        float temperature = 0.07f;
    };

    explicit ContextPrediction(const Config& config);

    // 创建上下文样本
    struct ContextSample {
        std::vector<float> anchor;
        std::vector<float> positive;
        std::vector<std::vector<float>> negatives;
    };

    ContextSample create_sample(const std::vector<std::vector<float>>& patches,
                               int anchor_idx);

    // 计算对比损失
    float compute_contrastive_loss(const std::vector<float>& anchor_emb,
                                   const std::vector<float>& positive_emb,
                                   const std::vector<std::vector<float>>& negative_embs);

    // 计算余弦相似度
    float cosine_similarity(const std::vector<float>& a,
                           const std::vector<float>& b);

private:
    Config config_;
    std::mt19937 rng_;
};

// 预训练任务管理器
class PretrainingTaskManager {
public:
    struct TaskWeights {
        float mlm_weight = 1.0f;
        float nsp_weight = 1.0f;
        float rotation_weight = 1.0f;
        float jigsaw_weight = 1.0f;
        float context_weight = 1.0f;
    };

    PretrainingTaskManager();

    // 设置任务
    void set_mlm_task(std::shared_ptr<MaskedLanguageModel> task);
    void set_nsp_task(std::shared_ptr<NextSentencePrediction> task);
    void set_rotation_task(std::shared_ptr<RotationPrediction> task);
    void set_jigsaw_task(std::shared_ptr<JigsawPuzzle> task);
    void set_context_task(std::shared_ptr<ContextPrediction> task);

    // 设置任务权重
    void set_task_weights(const TaskWeights& weights);

    // 计算总损失
    float compute_total_loss(const std::vector<float>& task_losses);

    // 获取任务统计
    struct TaskStats {
        float mlm_loss = 0.0f;
        float nsp_loss = 0.0f;
        float rotation_loss = 0.0f;
        float jigsaw_loss = 0.0f;
        float context_loss = 0.0f;
        float total_loss = 0.0f;
    };

    TaskStats get_stats() const;
    void update_stats(const TaskStats& stats);

private:
    std::shared_ptr<MaskedLanguageModel> mlm_task_;
    std::shared_ptr<NextSentencePrediction> nsp_task_;
    std::shared_ptr<RotationPrediction> rotation_task_;
    std::shared_ptr<JigsawPuzzle> jigsaw_task_;
    std::shared_ptr<ContextPrediction> context_task_;

    TaskWeights weights_;
    TaskStats stats_;
};

} // namespace self_supervised
} // namespace hala

#endif // HALA_SELF_SUPERVISED_PRETRAINING_TASKS_HPP
