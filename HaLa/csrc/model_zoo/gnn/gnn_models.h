#ifndef HALA_GNN_MODELS_H
#define HALA_GNN_MODELS_H

#include "../model_registry.h"
#include <vector>

namespace hala {
namespace model_zoo {
namespace gnn {

// 图数据结构
struct Graph {
    Tensor node_features;      // [num_nodes, feature_dim]
    Tensor edge_index;         // [2, num_edges]
    Tensor edge_features;      // [num_edges, edge_feature_dim]
    std::vector<int> node_labels;
    int num_nodes;
    int num_edges;
};

// Graph Convolutional Network (GCN)
class GCN : public Model {
public:
    struct Config {
        int input_dim = 128;
        std::vector<int> hidden_dims = {256, 128};
        int output_dim = 64;
        float dropout = 0.5f;
        bool use_batch_norm = true;
    };

    explicit GCN(const Config& config = Config());
    ~GCN() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // GCN特定方法
    Tensor forward_graph(const Graph& graph);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// Graph Attention Network (GAT)
class GAT : public Model {
public:
    struct Config {
        int input_dim = 128;
        std::vector<int> hidden_dims = {256, 128};
        int output_dim = 64;
        int num_heads = 8;
        float dropout = 0.6f;
        float alpha = 0.2f;  // LeakyReLU negative slope
    };

    explicit GAT(const Config& config = Config());
    ~GAT() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    Tensor forward_graph(const Graph& graph);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// GraphSAGE
class GraphSAGE : public Model {
public:
    enum class Aggregator {
        MEAN,
        POOL,
        LSTM,
        GCN
    };

    struct Config {
        int input_dim = 128;
        std::vector<int> hidden_dims = {256, 128};
        int output_dim = 64;
        Aggregator aggregator = Aggregator::MEAN;
        float dropout = 0.5f;
    };

    explicit GraphSAGE(const Config& config = Config());
    ~GraphSAGE() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    Tensor forward_graph(const Graph& graph);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// Graph Isomorphism Network (GIN)
class GIN : public Model {
public:
    struct Config {
        int input_dim = 128;
        std::vector<int> hidden_dims = {256, 128};
        int output_dim = 64;
        float epsilon = 0.0f;
        bool train_epsilon = false;
    };

    explicit GIN(const Config& config = Config());
    ~GIN() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    Tensor forward_graph(const Graph& graph);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// Message Passing Neural Network (MPNN)
class MPNN : public Model {
public:
    struct Config {
        int node_input_dim = 128;
        int edge_input_dim = 64;
        int hidden_dim = 256;
        int output_dim = 64;
        int num_layers = 3;
        int num_timesteps = 3;
    };

    explicit MPNN(const Config& config = Config());
    ~MPNN() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    Tensor forward_graph(const Graph& graph);

private:
    Config config_;
    std::string device_;
    bool training_;
};

// 注册所有图神经网络模型
void register_gnn_models();

} // namespace gnn
} // namespace model_zoo
} // namespace hala

#endif // HALA_GNN_MODELS_H
