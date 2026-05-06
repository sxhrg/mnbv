#ifndef HALA_NLP_MODELS_H
#define HALA_NLP_MODELS_H

#include "../model_registry.h"
#include <vector>
#include <string>

namespace hala {
namespace model_zoo {
namespace nlp {

// BERT模型
class BERT : public Model {
public:
    struct Config {
        int vocab_size = 30522;
        int hidden_size = 768;
        int num_hidden_layers = 12;
        int num_attention_heads = 12;
        int intermediate_size = 3072;
        int max_position_embeddings = 512;
        int type_vocab_size = 2;
        float hidden_dropout_prob = 0.1f;
        float attention_probs_dropout_prob = 0.1f;
    };

    explicit BERT(const Config& config = Config());
    ~BERT() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // BERT特定方法
    Tensor encode(const std::vector<std::string>& texts);
    std::vector<float> get_embeddings(const std::string& text);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// GPT模型
class GPT : public Model {
public:
    struct Config {
        int vocab_size = 50257;
        int n_positions = 1024;
        int n_embd = 768;
        int n_layer = 12;
        int n_head = 12;
        float dropout = 0.1f;
        float attn_dropout = 0.1f;
    };

    explicit GPT(const Config& config = Config());
    ~GPT() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // GPT特定方法
    std::string generate(const std::string& prompt, int max_length = 100);
    std::vector<std::string> generate_batch(const std::vector<std::string>& prompts, int max_length = 100);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// Transformer模型
class Transformer : public Model {
public:
    struct Config {
        int src_vocab_size = 32000;
        int tgt_vocab_size = 32000;
        int d_model = 512;
        int nhead = 8;
        int num_encoder_layers = 6;
        int num_decoder_layers = 6;
        int dim_feedforward = 2048;
        float dropout = 0.1f;
        int max_seq_length = 512;
    };

    explicit Transformer(const Config& config = Config());
    ~Transformer() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // Transformer特定方法
    std::string translate(const std::string& text);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// RNN/LSTM模型
class LSTM : public Model {
public:
    struct Config {
        int input_size = 128;
        int hidden_size = 256;
        int num_layers = 2;
        float dropout = 0.1f;
        bool bidirectional = false;
    };

    explicit LSTM(const Config& config = Config());
    ~LSTM() override = default;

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

// Word2Vec模型
class Word2Vec : public Model {
public:
    enum class Method {
        CBOW,
        SKIP_GRAM
    };

    struct Config {
        int vocab_size = 10000;
        int embedding_dim = 300;
        Method method = Method::SKIP_GRAM;
        int window_size = 5;
        int negative_samples = 5;
    };

    explicit Word2Vec(const Config& config = Config());
    ~Word2Vec() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // Word2Vec特定方法
    std::vector<float> get_word_vector(const std::string& word);
    std::vector<std::pair<std::string, float>> most_similar(const std::string& word, int topk = 10);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// T5模型
class T5 : public Model {
public:
    struct Config {
        int vocab_size = 32128;
        int d_model = 512;
        int d_kv = 64;
        int d_ff = 2048;
        int num_layers = 6;
        int num_heads = 8;
        float dropout_rate = 0.1f;
    };

    explicit T5(const Config& config = Config());
    ~T5() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // T5特定方法
    std::string generate_text(const std::string& input_text);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// 注册所有NLP模型
void register_nlp_models();

} // namespace nlp
} // namespace model_zoo
} // namespace hala

#endif // HALA_NLP_MODELS_H
