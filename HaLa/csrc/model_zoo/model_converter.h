#ifndef HALA_MODEL_CONVERTER_H
#define HALA_MODEL_CONVERTER_H

#include "model_registry.h"
#include <string>
#include <memory>
#include <unordered_map>

namespace hala {
namespace model_zoo {

// 模型格式
enum class ModelFormat {
    HALA,           // HaLa原生格式
    ONNX,           // ONNX格式
    PYTORCH,        // PyTorch格式
    TENSORFLOW,     // TensorFlow格式
    TFLITE,         // TensorFlow Lite
    COREML,         // Core ML
    TENSORRT        // TensorRT
};

// 转换配置
struct ConversionConfig {
    ModelFormat source_format;
    ModelFormat target_format;
    bool optimize = true;
    bool validate = true;
    std::unordered_map<std::string, std::string> options;
};

// 量化配置
struct QuantizationConfig {
    enum class Method {
        DYNAMIC,        // 动态量化
        STATIC,         // 静态量化
        QAT             // 量化感知训练
    };

    Method method = Method::DYNAMIC;
    int bits = 8;                           // 量化位数
    bool per_channel = false;               // 按通道量化
    std::vector<std::string> skip_layers;   // 跳过的层
    std::string calibration_data_path;      // 校准数据路径
};

// 剪枝配置
struct PruningConfig {
    enum class Method {
        MAGNITUDE,      // 幅度剪枝
        STRUCTURED,     // 结构化剪枝
        LOTTERY_TICKET  // 彩票假设剪枝
    };

    Method method = Method::MAGNITUDE;
    float sparsity = 0.5f;                  // 稀疏度
    bool global_pruning = false;            // 全局剪枝
    std::vector<std::string> skip_layers;   // 跳过的层
};

// 模型转换器
class ModelConverter {
public:
    ModelConverter();
    ~ModelConverter();

    // ONNX转换
    void export_to_onnx(const Model& model, const std::string& output_path,
                       const std::vector<int>& input_shape);
    std::unique_ptr<Model> import_from_onnx(const std::string& onnx_path);

    // PyTorch转换
    void export_to_pytorch(const Model& model, const std::string& output_path);
    std::unique_ptr<Model> import_from_pytorch(const std::string& pytorch_path);

    // TensorFlow转换
    void export_to_tensorflow(const Model& model, const std::string& output_path);
    std::unique_ptr<Model> import_from_tensorflow(const std::string& tf_path);

    // 通用转换
    void convert(const std::string& input_path,
                const std::string& output_path,
                const ConversionConfig& config);

    // 模型优化
    void optimize_model(Model& model);

    // 验证转换
    bool validate_conversion(const Model& original,
                           const Model& converted,
                           float tolerance = 1e-5f);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// 模型量化器
class ModelQuantizer {
public:
    ModelQuantizer();
    ~ModelQuantizer();

    // 量化模型
    std::unique_ptr<Model> quantize(const Model& model,
                                    const QuantizationConfig& config);

    // 动态量化
    std::unique_ptr<Model> dynamic_quantize(const Model& model, int bits = 8);

    // 静态量化
    std::unique_ptr<Model> static_quantize(const Model& model,
                                          const std::string& calibration_data,
                                          int bits = 8);

    // 量化感知训练
    void prepare_qat(Model& model, int bits = 8);

    // 评估量化效果
    struct QuantizationMetrics {
        float accuracy_drop;
        float compression_ratio;
        float speedup;
        size_t original_size;
        size_t quantized_size;
    };

    QuantizationMetrics evaluate_quantization(const Model& original,
                                             const Model& quantized);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// 模型剪枝器
class ModelPruner {
public:
    ModelPruner();
    ~ModelPruner();

    // 剪枝模型
    std::unique_ptr<Model> prune(const Model& model,
                                const PruningConfig& config);

    // 幅度剪枝
    std::unique_ptr<Model> magnitude_prune(const Model& model, float sparsity);

    // 结构化剪枝
    std::unique_ptr<Model> structured_prune(const Model& model, float sparsity);

    // 迭代剪枝
    std::unique_ptr<Model> iterative_prune(const Model& model,
                                          float target_sparsity,
                                          int num_iterations);

    // 评估剪枝效果
    struct PruningMetrics {
        float sparsity;
        float accuracy_drop;
        float speedup;
        size_t original_params;
        size_t pruned_params;
    };

    PruningMetrics evaluate_pruning(const Model& original,
                                   const Model& pruned);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// 模型融合器
class ModelFusion {
public:
    // 知识蒸馏
    struct DistillationConfig {
        float temperature = 3.0f;
        float alpha = 0.5f;  // 软标签权重
        int num_epochs = 10;
        float learning_rate = 0.001f;
    };

    static std::unique_ptr<Model> distill(const Model& teacher,
                                         Model& student,
                                         const DistillationConfig& config);

    // 模型集成
    static std::unique_ptr<Model> ensemble(const std::vector<std::shared_ptr<Model>>& models,
                                          const std::string& method = "average");

    // 模型合并
    static std::unique_ptr<Model> merge(const Model& model1,
                                       const Model& model2,
                                       float weight1 = 0.5f);
};

} // namespace model_zoo
} // namespace hala

#endif // HALA_MODEL_CONVERTER_H
