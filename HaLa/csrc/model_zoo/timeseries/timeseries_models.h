#ifndef HALA_TIMESERIES_MODELS_H
#define HALA_TIMESERIES_MODELS_H

#include "../model_registry.h"
#include <vector>

namespace hala {
namespace model_zoo {
namespace timeseries {

// ARIMA模型
class ARIMA : public Model {
public:
    struct Config {
        int p = 1;  // AR阶数
        int d = 1;  // 差分阶数
        int q = 1;  // MA阶数
    };

    explicit ARIMA(const Config& config = Config());
    ~ARIMA() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // 预测未来值
    std::vector<float> forecast(int steps);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// LSTM时间序列模型
class TimeSeriesLSTM : public Model {
public:
    struct Config {
        int input_size = 1;
        int hidden_size = 128;
        int num_layers = 2;
        int sequence_length = 10;
        int output_size = 1;
        float dropout = 0.2f;
    };

    explicit TimeSeriesLSTM(const Config& config = Config());
    ~TimeSeriesLSTM() override = default;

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

// Temporal Convolutional Network
class TCN : public Model {
public:
    struct Config {
        int input_channels = 1;
        std::vector<int> num_channels = {64, 128, 256};
        int kernel_size = 3;
        float dropout = 0.2f;
    };

    explicit TCN(const Config& config = Config());
    ~TCN() override = default;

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

// Transformer时间序列模型
class TimeSeriesTransformer : public Model {
public:
    struct Config {
        int d_model = 512;
        int nhead = 8;
        int num_encoder_layers = 6;
        int dim_feedforward = 2048;
        float dropout = 0.1f;
        int max_seq_length = 512;
    };

    explicit TimeSeriesTransformer(const Config& config = Config());
    ~TimeSeriesTransformer() override = default;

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

// 注册所有时间序列模型
void register_timeseries_models();

} // namespace timeseries
} // namespace model_zoo
} // namespace hala

#endif // HALA_TIMESERIES_MODELS_H
