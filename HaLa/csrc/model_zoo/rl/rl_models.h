#ifndef HALA_RL_MODELS_H
#define HALA_RL_MODELS_H

#include "../model_registry.h"
#include <vector>
#include <memory>

namespace hala {
namespace model_zoo {
namespace rl {

// DQN (Deep Q-Network)
class DQN : public Model {
public:
    struct Config {
        int state_dim = 4;
        int action_dim = 2;
        std::vector<int> hidden_dims = {128, 128};
        float learning_rate = 0.001f;
        float gamma = 0.99f;
        float epsilon = 1.0f;
        float epsilon_decay = 0.995f;
        float epsilon_min = 0.01f;
    };

    explicit DQN(const Config& config = Config());
    ~DQN() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // DQN特定方法
    int select_action(const Tensor& state);
    void update(const Tensor& state, int action, float reward, const Tensor& next_state, bool done);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// PPO (Proximal Policy Optimization)
class PPO : public Model {
public:
    struct Config {
        int state_dim = 4;
        int action_dim = 2;
        std::vector<int> hidden_dims = {64, 64};
        float learning_rate = 0.0003f;
        float gamma = 0.99f;
        float gae_lambda = 0.95f;
        float clip_epsilon = 0.2f;
        int epochs = 10;
        int batch_size = 64;
    };

    explicit PPO(const Config& config = Config());
    ~PPO() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // PPO特定方法
    std::pair<int, float> select_action(const Tensor& state);
    void update(const std::vector<Tensor>& states,
               const std::vector<int>& actions,
               const std::vector<float>& rewards,
               const std::vector<Tensor>& next_states,
               const std::vector<bool>& dones);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// A3C (Asynchronous Advantage Actor-Critic)
class A3C : public Model {
public:
    struct Config {
        int state_dim = 4;
        int action_dim = 2;
        std::vector<int> hidden_dims = {128, 128};
        float learning_rate = 0.001f;
        float gamma = 0.99f;
        float entropy_coef = 0.01f;
        float value_loss_coef = 0.5f;
        int num_workers = 4;
    };

    explicit A3C(const Config& config = Config());
    ~A3C() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

private:
    Config config_;
    std::string device_;
    bool training_;
};

// SAC (Soft Actor-Critic)
class SAC : public Model {
public:
    struct Config {
        int state_dim = 4;
        int action_dim = 2;
        std::vector<int> hidden_dims = {256, 256};
        float learning_rate = 0.0003f;
        float gamma = 0.99f;
        float tau = 0.005f;
        float alpha = 0.2f;
        bool automatic_entropy_tuning = true;
    };

    explicit SAC(const Config& config = Config());
    ~SAC() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // SAC特定方法
    Tensor select_action(const Tensor& state, bool deterministic = false);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// TD3 (Twin Delayed DDPG)
class TD3 : public Model {
public:
    struct Config {
        int state_dim = 4;
        int action_dim = 2;
        std::vector<int> hidden_dims = {256, 256};
        float learning_rate = 0.001f;
        float gamma = 0.99f;
        float tau = 0.005f;
        float policy_noise = 0.2f;
        float noise_clip = 0.5f;
        int policy_delay = 2;
    };

    explicit TD3(const Config& config = Config());
    ~TD3() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // TD3特定方法
    Tensor select_action(const Tensor& state);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// 经验回放缓冲区
class ReplayBuffer {
public:
    struct Transition {
        Tensor state;
        int action;
        float reward;
        Tensor next_state;
        bool done;
    };

    explicit ReplayBuffer(size_t capacity);

    void push(const Transition& transition);
    std::vector<Transition> sample(size_t batch_size);
    size_t size() const;
    bool is_full() const;
    void clear();

private:
    size_t capacity_;
    std::vector<Transition> buffer_;
    size_t position_;
};

// 注册所有强化学习模型
void register_rl_models();

} // namespace rl
} // namespace model_zoo
} // namespace hala

#endif // HALA_RL_MODELS_H
