#include "model_visualization.h"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <sstream>
#include <iomanip>

namespace hala {
namespace interpretability {

// NetworkVisualizer实现
NetworkVisualizer::NetworkGraph NetworkVisualizer::build_graph(
    const std::vector<Layer>& layers,
    const std::vector<Connection>& connections) {

    NetworkGraph graph;
    graph.layers = layers;
    graph.connections = connections;

    return graph;
}

std::string NetworkVisualizer::export_to_dot(const NetworkGraph& graph) {
    std::ostringstream oss;

    oss << "digraph Network {\n";
    oss << "  rankdir=TB;\n";
    oss << "  node [shape=box, style=rounded];\n\n";

    // 添加节点
    for (const auto& layer : graph.layers) {
        oss << "  \"" << layer.name << "\" [label=\"" << layer.name
            << "\\n" << layer.type << "\\n";

        if (!layer.output_shape.empty()) {
            oss << "Shape: [";
            for (size_t i = 0; i < layer.output_shape.size(); ++i) {
                oss << layer.output_shape[i];
                if (i < layer.output_shape.size() - 1) oss << ", ";
            }
            oss << "]\\n";
        }

        oss << "Params: " << layer.num_parameters << "\"];\n";
    }

    oss << "\n";

    // 添加边
    for (const auto& conn : graph.connections) {
        oss << "  \"" << conn.from_layer << "\" -> \"" << conn.to_layer << "\";\n";
    }

    oss << "}\n";

    return oss.str();
}

std::string NetworkVisualizer::export_to_json(const NetworkGraph& graph) {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"layers\": [\n";

    for (size_t i = 0; i < graph.layers.size(); ++i) {
        const auto& layer = graph.layers[i];
        oss << "    {\n";
        oss << "      \"name\": \"" << layer.name << "\",\n";
        oss << "      \"type\": \"" << layer.type << "\",\n";
        oss << "      \"num_parameters\": " << layer.num_parameters << "\n";
        oss << "    }";
        if (i < graph.layers.size() - 1) oss << ",";
        oss << "\n";
    }

    oss << "  ],\n";
    oss << "  \"connections\": [\n";

    for (size_t i = 0; i < graph.connections.size(); ++i) {
        const auto& conn = graph.connections[i];
        oss << "    {\"from\": \"" << conn.from_layer
            << "\", \"to\": \"" << conn.to_layer << "\"}";
        if (i < graph.connections.size() - 1) oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}\n";

    return oss.str();
}

NetworkVisualizer::NetworkStats NetworkVisualizer::compute_statistics(const NetworkGraph& graph) {
    NetworkStats stats;
    stats.total_layers = graph.layers.size();
    stats.total_parameters = 0;
    stats.total_trainable_parameters = 0;
    stats.memory_usage_mb = 0.0;

    for (const auto& layer : graph.layers) {
        stats.total_parameters += layer.num_parameters;
        stats.layer_type_counts[layer.type]++;
        stats.memory_usage_mb += layer.num_parameters * sizeof(float) / (1024.0 * 1024.0);
    }

    stats.total_trainable_parameters = stats.total_parameters;

    return stats;
}

// ActivationVisualizer实现
void ActivationVisualizer::record_activation(
    const std::string& layer_name,
    const std::vector<std::vector<double>>& activations) {
    activations_[layer_name] = activations;
}

ActivationVisualizer::ActivationStats ActivationVisualizer::get_statistics(
    const std::string& layer_name) {

    if (activations_.find(layer_name) == activations_.end()) {
        return ActivationStats{};
    }

    return compute_stats(activations_[layer_name]);
}

ActivationVisualizer::ActivationStats ActivationVisualizer::compute_stats(
    const std::vector<std::vector<double>>& data) {

    ActivationStats stats;

    // 展平数据
    std::vector<double> flat_data;
    for (const auto& row : data) {
        flat_data.insert(flat_data.end(), row.begin(), row.end());
    }

    if (flat_data.empty()) {
        return stats;
    }

    // 计算统计量
    stats.mean = std::accumulate(flat_data.begin(), flat_data.end(), 0.0) / flat_data.size();

    double sq_sum = std::inner_product(flat_data.begin(), flat_data.end(), flat_data.begin(), 0.0);
    stats.std = std::sqrt(sq_sum / flat_data.size() - stats.mean * stats.mean);

    stats.min = *std::min_element(flat_data.begin(), flat_data.end());
    stats.max = *std::max_element(flat_data.begin(), flat_data.end());

    // 计算百分位数
    std::vector<double> sorted_data = flat_data;
    std::sort(sorted_data.begin(), sorted_data.end());

    stats.percentiles.push_back(sorted_data[sorted_data.size() / 4]);
    stats.percentiles.push_back(sorted_data[sorted_data.size() / 2]);
    stats.percentiles.push_back(sorted_data[sorted_data.size() * 3 / 4]);

    // 计算稀疏度
    int zero_count = std::count_if(flat_data.begin(), flat_data.end(),
                                   [](double x) { return std::abs(x) < 1e-10; });
    stats.sparsity = static_cast<double>(zero_count) / flat_data.size();

    return stats;
}

std::vector<int> ActivationVisualizer::get_histogram(
    const std::string& layer_name,
    int num_bins) {

    if (activations_.find(layer_name) == activations_.end()) {
        return {};
    }

    const auto& data = activations_[layer_name];
    std::vector<double> flat_data;
    for (const auto& row : data) {
        flat_data.insert(flat_data.end(), row.begin(), row.end());
    }

    if (flat_data.empty()) {
        return {};
    }

    double min_val = *std::min_element(flat_data.begin(), flat_data.end());
    double max_val = *std::max_element(flat_data.begin(), flat_data.end());
    double bin_width = (max_val - min_val) / num_bins;

    std::vector<int> histogram(num_bins, 0);

    for (double val : flat_data) {
        int bin = static_cast<int>((val - min_val) / bin_width);
        bin = std::min(bin, num_bins - 1);
        histogram[bin]++;
    }

    return histogram;
}

std::vector<std::vector<std::vector<double>>> ActivationVisualizer::get_activation_maps(
    const std::string& layer_name,
    int sample_idx) {

    if (activations_.find(layer_name) == activations_.end()) {
        return {};
    }

    // 简化实现：返回单个样本的激活
    std::vector<std::vector<std::vector<double>>> maps;
    const auto& data = activations_[layer_name];

    if (sample_idx < data.size()) {
        std::vector<std::vector<double>> sample_map = {data[sample_idx]};
        maps.push_back(sample_map);
    }

    return maps;
}

void ActivationVisualizer::clear() {
    activations_.clear();
}

std::string ActivationVisualizer::export_to_json(const std::string& layer_name) {
    auto stats = get_statistics(layer_name);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "{\n";
    oss << "  \"layer\": \"" << layer_name << "\",\n";
    oss << "  \"mean\": " << stats.mean << ",\n";
    oss << "  \"std\": " << stats.std << ",\n";
    oss << "  \"min\": " << stats.min << ",\n";
    oss << "  \"max\": " << stats.max << ",\n";
    oss << "  \"sparsity\": " << stats.sparsity << "\n";
    oss << "}";

    return oss.str();
}

// GradientVisualizer实现
void GradientVisualizer::record_gradient(
    const std::string& layer_name,
    const std::vector<std::vector<double>>& gradients) {
    gradients_[layer_name] = gradients;
}

GradientVisualizer::GradientStats GradientVisualizer::get_statistics(
    const std::string& layer_name) {

    if (gradients_.find(layer_name) == gradients_.end()) {
        return GradientStats{};
    }

    return compute_stats(gradients_[layer_name]);
}

GradientVisualizer::GradientStats GradientVisualizer::compute_stats(
    const std::vector<std::vector<double>>& data) {

    GradientStats stats;

    std::vector<double> flat_data;
    for (const auto& row : data) {
        flat_data.insert(flat_data.end(), row.begin(), row.end());
    }

    if (flat_data.empty()) {
        return stats;
    }

    stats.mean = std::accumulate(flat_data.begin(), flat_data.end(), 0.0) / flat_data.size();

    double sq_sum = std::inner_product(flat_data.begin(), flat_data.end(), flat_data.begin(), 0.0);
    stats.std = std::sqrt(sq_sum / flat_data.size() - stats.mean * stats.mean);

    stats.min = *std::min_element(flat_data.begin(), flat_data.end());
    stats.max = *std::max_element(flat_data.begin(), flat_data.end());

    stats.l2_norm = std::sqrt(sq_sum);
    stats.gradient_flow = stats.l2_norm / flat_data.size();

    return stats;
}

GradientVisualizer::GradientHealth GradientVisualizer::check_gradient_health(
    double vanishing_threshold,
    double exploding_threshold) {

    GradientHealth health;
    health.vanishing = false;
    health.exploding = false;

    for (const auto& [layer_name, gradients] : gradients_) {
        auto stats = compute_stats(gradients);
        health.layer_gradient_norms[layer_name] = stats.l2_norm;

        if (stats.l2_norm < vanishing_threshold) {
            health.vanishing = true;
            health.problematic_layers.push_back(layer_name + " (vanishing)");
        }

        if (stats.l2_norm > exploding_threshold) {
            health.exploding = true;
            health.problematic_layers.push_back(layer_name + " (exploding)");
        }
    }

    return health;
}

std::string GradientVisualizer::generate_gradient_flow_plot() {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "{\n";
    oss << "  \"layers\": [\n";

    size_t idx = 0;
    for (const auto& [layer_name, gradients] : gradients_) {
        auto stats = compute_stats(gradients);
        oss << "    {\n";
        oss << "      \"name\": \"" << layer_name << "\",\n";
        oss << "      \"l2_norm\": " << stats.l2_norm << ",\n";
        oss << "      \"mean\": " << stats.mean << ",\n";
        oss << "      \"std\": " << stats.std << "\n";
        oss << "    }";
        if (++idx < gradients_.size()) oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}";

    return oss.str();
}

void GradientVisualizer::clear() {
    gradients_.clear();
}

// FeatureMapVisualizer实现
FeatureMapVisualizer::FeatureMap FeatureMapVisualizer::extract_feature_maps(
    const std::string& layer_name,
    const std::vector<std::vector<std::vector<double>>>& activations) {

    FeatureMap feature_map;
    feature_map.layer_name = layer_name;
    feature_map.maps = activations;

    if (!activations.empty() && !activations[0].empty()) {
        feature_map.num_channels = activations.size();
        feature_map.height = activations[0].size();
        feature_map.width = activations[0][0].size();
    }

    return feature_map;
}

std::vector<int> FeatureMapVisualizer::select_top_channels(
    const FeatureMap& feature_map,
    int top_k) {

    std::vector<std::pair<int, double>> channel_activations;

    for (int ch = 0; ch < feature_map.num_channels; ++ch) {
        double total_activation = 0.0;
        for (const auto& row : feature_map.maps[ch]) {
            total_activation += std::accumulate(row.begin(), row.end(), 0.0);
        }
        channel_activations.push_back({ch, total_activation});
    }

    std::sort(channel_activations.begin(), channel_activations.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    std::vector<int> top_channels;
    for (int i = 0; i < std::min(top_k, (int)channel_activations.size()); ++i) {
        top_channels.push_back(channel_activations[i].first);
    }

    return top_channels;
}

std::vector<std::vector<double>> FeatureMapVisualizer::create_feature_grid(
    const FeatureMap& feature_map,
    const std::vector<int>& channel_indices,
    int grid_cols) {

    int grid_rows = (channel_indices.size() + grid_cols - 1) / grid_cols;
    int total_height = grid_rows * feature_map.height;
    int total_width = grid_cols * feature_map.width;

    std::vector<std::vector<double>> grid(total_height, std::vector<double>(total_width, 0.0));

    for (size_t i = 0; i < channel_indices.size(); ++i) {
        int ch = channel_indices[i];
        int row = i / grid_cols;
        int col = i % grid_cols;

        for (int h = 0; h < feature_map.height; ++h) {
            for (int w = 0; w < feature_map.width; ++w) {
                int grid_h = row * feature_map.height + h;
                int grid_w = col * feature_map.width + w;
                grid[grid_h][grid_w] = feature_map.maps[ch][h][w];
            }
        }
    }

    return grid;
}

std::vector<std::vector<double>> FeatureMapVisualizer::normalize_for_display(
    const std::vector<std::vector<double>>& feature_map) {

    std::vector<double> flat_data;
    for (const auto& row : feature_map) {
        flat_data.insert(flat_data.end(), row.begin(), row.end());
    }

    double min_val = *std::min_element(flat_data.begin(), flat_data.end());
    double max_val = *std::max_element(flat_data.begin(), flat_data.end());
    double range = max_val - min_val;

    std::vector<std::vector<double>> normalized = feature_map;

    if (range > 1e-10) {
        for (auto& row : normalized) {
            for (auto& val : row) {
                val = (val - min_val) / range;
            }
        }
    }

    return normalized;
}

std::string FeatureMapVisualizer::export_to_image_data(
    const FeatureMap& feature_map,
    int channel_idx) {

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\n";
    oss << "  \"channel\": " << channel_idx << ",\n";
    oss << "  \"height\": " << feature_map.height << ",\n";
    oss << "  \"width\": " << feature_map.width << ",\n";
    oss << "  \"data\": [\n";

    if (channel_idx < feature_map.maps.size()) {
        const auto& channel_data = feature_map.maps[channel_idx];
        for (size_t h = 0; h < channel_data.size(); ++h) {
            oss << "    [";
            for (size_t w = 0; w < channel_data[h].size(); ++w) {
                oss << channel_data[h][w];
                if (w < channel_data[h].size() - 1) oss << ", ";
            }
            oss << "]";
            if (h < channel_data.size() - 1) oss << ",";
            oss << "\n";
        }
    }

    oss << "  ]\n";
    oss << "}";

    return oss.str();
}

// DecisionBoundaryVisualizer实现
DecisionBoundaryVisualizer::DecisionBoundary DecisionBoundaryVisualizer::compute_2d_boundary(
    std::function<int(const std::vector<double>&)> predict_func,
    const std::vector<std::vector<double>>& X,
    const std::vector<int>& y,
    int feature_idx1,
    int feature_idx2,
    int resolution) {

    DecisionBoundary boundary;

    // 计算特征范围
    double min1 = X[0][feature_idx1], max1 = X[0][feature_idx1];
    double min2 = X[0][feature_idx2], max2 = X[0][feature_idx2];

    for (const auto& x : X) {
        min1 = std::min(min1, x[feature_idx1]);
        max1 = std::max(max1, x[feature_idx1]);
        min2 = std::min(min2, x[feature_idx2]);
        max2 = std::max(max2, x[feature_idx2]);
    }

    // 添加边距
    double margin1 = (max1 - min1) * 0.1;
    double margin2 = (max2 - min2) * 0.1;
    min1 -= margin1; max1 += margin1;
    min2 -= margin2; max2 += margin2;

    // 生成网格
    double step1 = (max1 - min1) / resolution;
    double step2 = (max2 - min2) / resolution;

    boundary.grid_x.resize(resolution, std::vector<double>(resolution));
    boundary.grid_y.resize(resolution, std::vector<double>(resolution));
    boundary.predictions.resize(resolution, std::vector<int>(resolution));

    for (int i = 0; i < resolution; ++i) {
        for (int j = 0; j < resolution; ++j) {
            double x1 = min1 + i * step1;
            double x2 = min2 + j * step2;

            boundary.grid_x[i][j] = x1;
            boundary.grid_y[i][j] = x2;

            // 创建样本点
            std::vector<double> point(X[0].size(), 0.0);
            point[feature_idx1] = x1;
            point[feature_idx2] = x2;

            boundary.predictions[i][j] = predict_func(point);
        }
    }

    return boundary;
}

std::string DecisionBoundaryVisualizer::export_boundary_json(const DecisionBoundary& boundary) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\n";
    oss << "  \"resolution\": [" << boundary.grid_x.size() << ", "
        << boundary.grid_x[0].size() << "],\n";
    oss << "  \"predictions\": [\n";

    for (size_t i = 0; i < boundary.predictions.size(); ++i) {
        oss << "    [";
        for (size_t j = 0; j < boundary.predictions[i].size(); ++j) {
            oss << boundary.predictions[i][j];
            if (j < boundary.predictions[i].size() - 1) oss << ", ";
        }
        oss << "]";
        if (i < boundary.predictions.size() - 1) oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}";

    return oss.str();
}

double DecisionBoundaryVisualizer::compute_boundary_complexity(const DecisionBoundary& boundary) {
    int transitions = 0;

    for (size_t i = 0; i < boundary.predictions.size() - 1; ++i) {
        for (size_t j = 0; j < boundary.predictions[i].size() - 1; ++j) {
            if (boundary.predictions[i][j] != boundary.predictions[i+1][j]) transitions++;
            if (boundary.predictions[i][j] != boundary.predictions[i][j+1]) transitions++;
        }
    }

    return static_cast<double>(transitions) / (boundary.predictions.size() * boundary.predictions[0].size());
}

DecisionBoundaryVisualizer::DecisionBoundary3D DecisionBoundaryVisualizer::compute_3d_boundary(
    std::function<int(const std::vector<double>&)> predict_func,
    const std::vector<std::vector<double>>& X,
    const std::vector<int>& y,
    int feature_idx1,
    int feature_idx2,
    int feature_idx3,
    int resolution) {

    DecisionBoundary3D boundary;
    // 简化实现
    return boundary;
}

// WeightVisualizer实现
WeightVisualizer::WeightDistribution WeightVisualizer::analyze_weights(
    const std::string& layer_name,
    const std::vector<double>& weights,
    int num_bins) {

    WeightDistribution dist;
    dist.layer_name = layer_name;
    dist.weights = weights;

    if (weights.empty()) {
        return dist;
    }

    dist.mean = std::accumulate(weights.begin(), weights.end(), 0.0) / weights.size();

    double sq_sum = std::inner_product(weights.begin(), weights.end(), weights.begin(), 0.0);
    dist.std = std::sqrt(sq_sum / weights.size() - dist.mean * dist.mean);

    dist.min = *std::min_element(weights.begin(), weights.end());
    dist.max = *std::max_element(weights.begin(), weights.end());

    // 生成直方图
    double bin_width = (dist.max - dist.min) / num_bins;
    dist.histogram.resize(num_bins, 0);

    for (double w : weights) {
        int bin = static_cast<int>((w - dist.min) / bin_width);
        bin = std::min(bin, num_bins - 1);
        dist.histogram[bin]++;
    }

    return dist;
}

WeightVisualizer::ConvKernel WeightVisualizer::extract_conv_kernels(
    const std::vector<std::vector<std::vector<std::vector<double>>>>& weights) {

    ConvKernel kernel;
    kernel.kernels = weights;

    if (!weights.empty() && !weights[0].empty() && !weights[0][0].empty()) {
        kernel.num_filters = weights.size();
        kernel.num_channels = weights[0].size();
        kernel.kernel_height = weights[0][0].size();
        kernel.kernel_width = weights[0][0][0].size();
    }

    return kernel;
}

std::vector<std::vector<double>> WeightVisualizer::create_weight_heatmap(
    const std::vector<std::vector<double>>& weights) {
    return weights;
}

std::vector<int> WeightVisualizer::detect_dead_neurons(
    const std::vector<double>& weights,
    double threshold) {

    std::vector<int> dead_neurons;

    for (size_t i = 0; i < weights.size(); ++i) {
        if (std::abs(weights[i]) < threshold) {
            dead_neurons.push_back(i);
        }
    }

    return dead_neurons;
}

std::string WeightVisualizer::export_statistics_json(const WeightDistribution& dist) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(6);
    oss << "{\n";
    oss << "  \"layer\": \"" << dist.layer_name << "\",\n";
    oss << "  \"mean\": " << dist.mean << ",\n";
    oss << "  \"std\": " << dist.std << ",\n";
    oss << "  \"min\": " << dist.min << ",\n";
    oss << "  \"max\": " << dist.max << "\n";
    oss << "}";

    return oss.str();
}

// LayerActivationVisualizer实现
void LayerActivationVisualizer::record_all_activations(
    const std::map<std::string, std::vector<std::vector<double>>>& activations) {
    all_activations_ = activations;
}

std::vector<std::vector<double>> LayerActivationVisualizer::create_activation_heatmap(
    const std::vector<std::string>& layer_names) {

    std::vector<std::vector<double>> heatmap;

    for (const auto& layer_name : layer_names) {
        if (all_activations_.find(layer_name) != all_activations_.end()) {
            const auto& activations = all_activations_[layer_name];
            if (!activations.empty()) {
                heatmap.push_back(activations[0]);
            }
        }
    }

    return heatmap;
}

LayerActivationVisualizer::ActivationComparison LayerActivationVisualizer::compare_activations(
    int sample_idx1,
    int sample_idx2) {

    ActivationComparison comparison;

    for (const auto& [layer_name, activations] : all_activations_) {
        comparison.layer_names.push_back(layer_name);

        if (sample_idx1 < activations.size() && sample_idx2 < activations.size()) {
            comparison.sample1_activations.push_back(activations[sample_idx1]);
            comparison.sample2_activations.push_back(activations[sample_idx2]);

            double diff = 0.0;
            for (size_t i = 0; i < activations[sample_idx1].size(); ++i) {
                double d = activations[sample_idx1][i] - activations[sample_idx2][i];
                diff += d * d;
            }
            comparison.differences.push_back(std::sqrt(diff));
        }
    }

    return comparison;
}

std::vector<std::string> LayerActivationVisualizer::trace_activation_path(
    int sample_idx,
    double threshold) {

    std::vector<std::string> path;

    for (const auto& [layer_name, activations] : all_activations_) {
        if (sample_idx < activations.size()) {
            double max_activation = *std::max_element(
                activations[sample_idx].begin(),
                activations[sample_idx].end()
            );

            if (max_activation > threshold) {
                path.push_back(layer_name);
            }
        }
    }

    return path;
}

void LayerActivationVisualizer::clear() {
    all_activations_.clear();
}

} // namespace interpretability
} // namespace hala

