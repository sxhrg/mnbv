#ifndef HALA_INTERPRETABILITY_MODEL_VISUALIZATION_H
#define HALA_INTERPRETABILITY_MODEL_VISUALIZATION_H

#include <vector>
#include <string>
#include <memory>
#include <map>
#include <functional>

namespace hala {
namespace interpretability {

// 网络结构可视化
class NetworkVisualizer {
public:
    struct Layer {
        std::string name;
        std::string type;
        std::vector<int> input_shape;
        std::vector<int> output_shape;
        int num_parameters;
        std::map<std::string, std::string> config;
    };

    struct Connection {
        std::string from_layer;
        std::string to_layer;
        std::vector<int> shape;
    };

    struct NetworkGraph {
        std::vector<Layer> layers;
        std::vector<Connection> connections;
        std::map<std::string, std::string> metadata;
    };

    NetworkVisualizer() = default;

    // 构建网络图
    NetworkGraph build_graph(
        const std::vector<Layer>& layers,
        const std::vector<Connection>& connections
    );

    // 导出为DOT格式（Graphviz）
    std::string export_to_dot(const NetworkGraph& graph);

    // 导出为JSON
    std::string export_to_json(const NetworkGraph& graph);

    // 计算网络统计
    struct NetworkStats {
        int total_layers;
        int total_parameters;
        int total_trainable_parameters;
        std::map<std::string, int> layer_type_counts;
        double memory_usage_mb;
    };

    NetworkStats compute_statistics(const NetworkGraph& graph);
};

// 激活可视化
class ActivationVisualizer {
public:
    ActivationVisualizer() = default;

    // 记录激活值
    void record_activation(
        const std::string& layer_name,
        const std::vector<std::vector<double>>& activations
    );

    // 获取激活统计
    struct ActivationStats {
        double mean;
        double std;
        double min;
        double max;
        std::vector<double> percentiles;  // [25, 50, 75]
        double sparsity;  // 零值比例
    };

    ActivationStats get_statistics(const std::string& layer_name);

    // 生成激活分布直方图数据
    std::vector<int> get_histogram(
        const std::string& layer_name,
        int num_bins = 50
    );

    // 可视化激活图（用于卷积层）
    std::vector<std::vector<std::vector<double>>> get_activation_maps(
        const std::string& layer_name,
        int sample_idx = 0
    );

    // 清除记录
    void clear();

    // 导出激活数据
    std::string export_to_json(const std::string& layer_name);

private:
    std::map<std::string, std::vector<std::vector<double>>> activations_;

    ActivationStats compute_stats(const std::vector<std::vector<double>>& data);
};

// 梯度可视化
class GradientVisualizer {
public:
    GradientVisualizer() = default;

    // 记录梯度
    void record_gradient(
        const std::string& layer_name,
        const std::vector<std::vector<double>>& gradients
    );

    // 获取梯度统计
    struct GradientStats {
        double mean;
        double std;
        double min;
        double max;
        double l2_norm;
        double gradient_flow;  // 梯度流强度
    };

    GradientStats get_statistics(const std::string& layer_name);

    // 检测梯度消失/爆炸
    struct GradientHealth {
        bool vanishing;
        bool exploding;
        std::vector<std::string> problematic_layers;
        std::map<std::string, double> layer_gradient_norms;
    };

    GradientHealth check_gradient_health(
        double vanishing_threshold = 1e-7,
        double exploding_threshold = 1e3
    );

    // 生成梯度流图
    std::string generate_gradient_flow_plot();

    // 清除记录
    void clear();

private:
    std::map<std::string, std::vector<std::vector<double>>> gradients_;

    GradientStats compute_stats(const std::vector<std::vector<double>>& data);
};

// 特征图可视化
class FeatureMapVisualizer {
public:
    FeatureMapVisualizer() = default;

    // 可视化卷积层特征图
    struct FeatureMap {
        std::vector<std::vector<std::vector<double>>> maps;  // [channels, height, width]
        std::string layer_name;
        int num_channels;
        int height;
        int width;
    };

    FeatureMap extract_feature_maps(
        const std::string& layer_name,
        const std::vector<std::vector<std::vector<double>>>& activations
    );

    // 选择最活跃的特征图
    std::vector<int> select_top_channels(
        const FeatureMap& feature_map,
        int top_k = 16
    );

    // 生成特征图网格
    std::vector<std::vector<double>> create_feature_grid(
        const FeatureMap& feature_map,
        const std::vector<int>& channel_indices,
        int grid_cols = 4
    );

    // 归一化特征图用于显示
    std::vector<std::vector<double>> normalize_for_display(
        const std::vector<std::vector<double>>& feature_map
    );

    // 导出为图像数据
    std::string export_to_image_data(
        const FeatureMap& feature_map,
        int channel_idx
    );
};

// 决策边界可视化
class DecisionBoundaryVisualizer {
public:
    DecisionBoundaryVisualizer() = default;

    // 生成2D决策边界
    struct DecisionBoundary {
        std::vector<std::vector<double>> grid_x;
        std::vector<std::vector<double>> grid_y;
        std::vector<std::vector<int>> predictions;
        std::vector<std::vector<double>> probabilities;
    };

    DecisionBoundary compute_2d_boundary(
        std::function<int(const std::vector<double>&)> predict_func,
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        int feature_idx1 = 0,
        int feature_idx2 = 1,
        int resolution = 100
    );

    // 生成3D决策边界
    struct DecisionBoundary3D {
        std::vector<std::vector<std::vector<double>>> grid_x;
        std::vector<std::vector<std::vector<double>>> grid_y;
        std::vector<std::vector<std::vector<double>>> grid_z;
        std::vector<std::vector<std::vector<int>>> predictions;
    };

    DecisionBoundary3D compute_3d_boundary(
        std::function<int(const std::vector<double>&)> predict_func,
        const std::vector<std::vector<double>>& X,
        const std::vector<int>& y,
        int feature_idx1 = 0,
        int feature_idx2 = 1,
        int feature_idx3 = 2,
        int resolution = 50
    );

    // 导出为可视化数据
    std::string export_boundary_json(const DecisionBoundary& boundary);

    // 计算决策边界复杂度
    double compute_boundary_complexity(const DecisionBoundary& boundary);
};

// 权重可视化
class WeightVisualizer {
public:
    WeightVisualizer() = default;

    // 可视化权重分布
    struct WeightDistribution {
        std::string layer_name;
        std::vector<double> weights;
        double mean;
        double std;
        double min;
        double max;
        std::vector<int> histogram;
    };

    WeightDistribution analyze_weights(
        const std::string& layer_name,
        const std::vector<double>& weights,
        int num_bins = 50
    );

    // 可视化卷积核
    struct ConvKernel {
        std::vector<std::vector<std::vector<std::vector<double>>>> kernels;  // [out_ch, in_ch, h, w]
        int num_filters;
        int num_channels;
        int kernel_height;
        int kernel_width;
    };

    ConvKernel extract_conv_kernels(
        const std::vector<std::vector<std::vector<std::vector<double>>>>& weights
    );

    // 生成权重热图
    std::vector<std::vector<double>> create_weight_heatmap(
        const std::vector<std::vector<double>>& weights
    );

    // 检测死神经元
    std::vector<int> detect_dead_neurons(
        const std::vector<double>& weights,
        double threshold = 1e-8
    );

    // 导出权重统计
    std::string export_statistics_json(const WeightDistribution& dist);
};

// 层级激活可视化
class LayerActivationVisualizer {
public:
    LayerActivationVisualizer() = default;

    // 记录所有层的激活
    void record_all_activations(
        const std::map<std::string, std::vector<std::vector<double>>>& activations
    );

    // 生成激活热图
    std::vector<std::vector<double>> create_activation_heatmap(
        const std::vector<std::string>& layer_names
    );

    // 比较不同样本的激活模式
    struct ActivationComparison {
        std::vector<std::string> layer_names;
        std::vector<std::vector<double>> sample1_activations;
        std::vector<std::vector<double>> sample2_activations;
        std::vector<double> differences;
    };

    ActivationComparison compare_activations(
        int sample_idx1,
        int sample_idx2
    );

    // 追踪激活路径
    std::vector<std::string> trace_activation_path(
        int sample_idx,
        double threshold = 0.5
    );

    // 清除记录
    void clear();

private:
    std::map<std::string, std::vector<std::vector<double>>> all_activations_;
};

} // namespace interpretability
} // namespace hala

#endif // HALA_INTERPRETABILITY_MODEL_VISUALIZATION_H
