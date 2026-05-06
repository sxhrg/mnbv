#ifndef HALA_VISION_MODELS_H
#define HALA_VISION_MODELS_H

#include "../model_registry.h"
#include <vector>

namespace hala {
namespace model_zoo {
namespace vision {

// ResNet模型
class ResNet : public Model {
public:
    enum class Variant {
        RESNET18,
        RESNET34,
        RESNET50,
        RESNET101,
        RESNET152
    };

    explicit ResNet(Variant variant = Variant::RESNET50, int num_classes = 1000);
    ~ResNet() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

private:
    Variant variant_;
    int num_classes_;
    std::string device_;
    bool training_;

    struct ResidualBlock;
    struct BottleneckBlock;

    std::vector<std::shared_ptr<void>> layers_;
};

// VGG模型
class VGG : public Model {
public:
    enum class Variant {
        VGG11,
        VGG13,
        VGG16,
        VGG19
    };

    explicit VGG(Variant variant = Variant::VGG16, int num_classes = 1000);
    ~VGG() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

private:
    Variant variant_;
    int num_classes_;
    std::string device_;
    bool training_;
};

// EfficientNet模型
class EfficientNet : public Model {
public:
    enum class Variant {
        B0, B1, B2, B3, B4, B5, B6, B7
    };

    explicit EfficientNet(Variant variant = Variant::B0, int num_classes = 1000);
    ~EfficientNet() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

private:
    Variant variant_;
    int num_classes_;
    std::string device_;
    bool training_;
};

// MobileNet模型
class MobileNet : public Model {
public:
    enum class Version {
        V1, V2, V3_SMALL, V3_LARGE
    };

    explicit MobileNet(Version version = Version::V2, int num_classes = 1000);
    ~MobileNet() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

private:
    Version version_;
    int num_classes_;
    std::string device_;
    bool training_;
};

// YOLO目标检测模型
class YOLO : public Model {
public:
    enum class Version {
        V3, V4, V5, V8
    };

    explicit YOLO(Version version = Version::V5, int num_classes = 80);
    ~YOLO() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const::input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

    // YOLO特定方法
    struct Detection {
        float x, y, w, h;
        int class_id;
        float confidence;
    };

    std::vector<Detection> detect(const Tensor& image, float conf_threshold = 0.5f);

private:
    Version version_;
    int num_classes_;
    std::string device_;
    bool training_;
};

// U-Net分割模型
class UNet : public Model {
public:
    explicit UNet(int in_channels = 3, int out_channels = 1);
    ~UNet() override = default;

    void load(const std::string& path) override;
    void save(const std::string& path) override;
    Tensor forward(const Tensor& input) override;
    std::vector<Tensor> forward_batch(const std::vector<Tensor>& inputs) override;
    ModelMetadata get_metadata() const override;
    void set_device(const std::string& device) override;
    void eval() override;
    void train() override;

private:
    int in_channels_;
    int out_channels_;
    std::string device_;
    bool training_;
};

// Vision Transformer (ViT)
class VisionTransformer : public Model {
public:
    struct Config {
        int image_size = 224;
        int patch_size = 16;
        int num_classes = 1000;
        int dim = 768;
        int depth = 12;
        int heads = 12;
        int mlp_dim = 3072;
        float dropout = 0.1f;
    };

    explicit VisionTransformer(const Config& config = Config());
    ~VisionTransformer() override = default;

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

// 注册所有视觉模型
void register_vision_models();

} // namespace vision
} // namespace model_zoo
} // namespace hala

#endif // HALA_VISION_MODELS_H
