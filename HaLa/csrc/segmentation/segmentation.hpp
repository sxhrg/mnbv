#ifndef HALA_SEGMENTATION_HPP
#define HALA_SEGMENTATION_HPP

/**
 * @file segmentation.hpp
 * @brief HaLa图像分割模块主头文件
 *
 * 包含语义分割、实例分割、全景分割和医学图像分割的完整实现
 */

// 基础类
#include "segmentation_base.hpp"

// 语义分割
#include "semantic/fcn.hpp"
#include "semantic/unet.hpp"
#include "semantic/deeplab.hpp"

// 实例分割
#include "instance/mask_rcnn.hpp"
#include "instance/solov2.hpp"

// 全景分割
#include "panoptic/panoptic_segmentation.hpp"

// 医学图像分割
#include "medical/medical_segmentation.hpp"

// 应用
#include "applications/segmentation_applications.hpp"

// 工具
#include "utils/segmentation_utils.hpp"

namespace hala {
namespace segmentation {

/**
 * @brief 分割模型工厂
 */
class SegmentationFactory {
public:
    enum ModelType {
        // 语义分割
        FCN_VGG16,
        FCN_RESNET50,
        UNET,
        SEGNET,
        PSPNET,
        DEEPLAB_V3,
        DEEPLAB_V3_PLUS,
        HRNET,

        // 实例分割
        MASK_RCNN,
        PANET,
        YOLACT,
        SOLOV2,
        MASK2FORMER,

        // 全景分割
        PANOPTIC_FPN,
        UPSNET,
        PANOPTIC_DEEPLAB,

        // 医学图像分割
        UNET_3D,
        VNET,
        ATTENTION_UNET,
        NNUNET
    };

    /**
     * @brief 创建分割模型
     */
    static std::unique_ptr<SegmentationBase> create_model(ModelType type) {
        switch (type) {
            // 语义分割
            case FCN_VGG16:
                return std::make_unique<semantic::FCN>(
                    semantic::FCN::VGG16, semantic::FCN::FCN_8S);

            case FCN_RESNET50:
                return std::make_unique<semantic::FCN>(
                    semantic::FCN::RESNET50, semantic::FCN::FCN_8S);

            case UNET:
                return std::make_unique<semantic::UNet>();

            case DEEPLAB_V3:
                return std::make_unique<semantic::DeepLab>(
                    semantic::DeepLab::DeepLabConfig{
                        semantic::DeepLab::V3,
                        semantic::DeepLab::RESNET101
                    });

            case DEEPLAB_V3_PLUS:
                return std::make_unique<semantic::DeepLab>(
                    semantic::DeepLab::DeepLabConfig{
                        semantic::DeepLab::V3_PLUS,
                        semantic::DeepLab::RESNET101
                    });

            case PSPNET:
                return std::make_unique<semantic::PSPNet>();

            // 实例分割
            case MASK_RCNN:
                return std::make_unique<instance::MaskRCNN>();

            case YOLACT:
                return std::make_unique<instance::YOLACT>();

            case SOLOV2:
                return std::make_unique<instance::SOLOv2>();

            case MASK2FORMER:
                return std::make_unique<instance::Mask2Former>();

            // 全景分割
            case PANOPTIC_FPN:
                return std::make_unique<panoptic::PanopticFPN>();

            case PANOPTIC_DEEPLAB:
                return std::make_unique<panoptic::PanopticDeepLab>();

            // 医学图像分割
            case UNET_3D:
                return std::make_unique<medical::UNet3D>();

            case VNET:
                return std::make_unique<medical::VNet>();

            case ATTENTION_UNET:
                return std::make_unique<medical::AttentionUNet>();

            case NNUNET:
                return std::make_unique<medical::nnUNet>();

            default:
                return nullptr;
        }
    }

    /**
     * @brief 从字符串创建模型
     */
    static std::unique_ptr<SegmentationBase> create_model(
        const std::string& model_name) {

        static const std::map<std::string, ModelType> name_to_type = {
            {"fcn_vgg16", FCN_VGG16},
            {"fcn_resnet50", FCN_RESNET50},
            {"unet", UNET},
            {"pspnet", PSPNET},
            {"deeplab_v3", DEEPLAB_V3},
            {"deeplab_v3_plus", DEEPLAB_V3_PLUS},
            {"mask_rcnn", MASK_RCNN},
            {"yolact", YOLACT},
            {"solov2", SOLOV2},
            {"mask2former", MASK2FORMER},
            {"panoptic_fpn", PANOPTIC_FPN},
            {"panoptic_deeplab", PANOPTIC_DEEPLAB},
            {"unet_3d", UNET_3D},
            {"vnet", VNET},
            {"attention_unet", ATTENTION_UNET},
            {"nnunet", NNUNET}
        };

        auto it = name_to_type.find(model_name);
        if (it != name_to_type.end()) {
            return create_model(it->second);
        }

        return nullptr;
    }
};

/**
 * @brief 分割管道
 */
class SegmentationPipeline {
public:
    SegmentationPipeline(std::unique_ptr<SegmentationBase> model)
        : model_(std::move(model)) {}

    /**
     * @brief 设置预处理
     */
    void set_preprocessing(
        std::function<cv::Mat(const cv::Mat&)> preprocess) {
        preprocess_fn_ = preprocess;
    }

    /**
     * @brief 设置后处理
     */
    void set_postprocessing(
        std::function<SegmentationResult(const SegmentationResult&)> postprocess) {
        postprocess_fn_ = postprocess;
    }

    /**
     * @brief 执行完整管道
     */
    SegmentationResult process(const cv::Mat& image) {
        // 预处理
        cv::Mat preprocessed = preprocess_fn_ ?
                              preprocess_fn_(image) : image;

        // 分割
        auto result = model_->segment(preprocessed);

        // 后处理
        if (postprocess_fn_) {
            result = postprocess_fn_(result);
        }

        return result;
    }

    /**
     * @brief 批量处理
     */
    std::vector<SegmentationResult> process_batch(
        const std::vector<cv::Mat>& images) {

        std::vector<SegmentationResult> results;
        for (const auto& img : images) {
            results.push_back(process(img));
        }
        return results;
    }

private:
    std::unique_ptr<SegmentationBase> model_;
    std::function<cv::Mat(const cv::Mat&)> preprocess_fn_;
    std::function<SegmentationResult(const SegmentationResult&)> postprocess_fn_;
};

/**
 * @brief 便捷函数
 */
namespace convenience {

/**
 * @brief 快速语义分割
 */
inline SegmentationResult semantic_segment(
    const cv::Mat& image,
    const std::string& model_name = "deeplab_v3_plus",
    const std::string& model_path = "") {

    auto model = SegmentationFactory::create_model(model_name);
    if (!model) {
        return SegmentationResult();
    }

    if (!model_path.empty()) {
        model->load_model(model_path);
    }

    return model->segment(image);
}

/**
 * @brief 快速实例分割
 */
inline SegmentationResult instance_segment(
    const cv::Mat& image,
    const std::string& model_name = "mask_rcnn",
    const std::string& model_path = "") {

    auto model = SegmentationFactory::create_model(model_name);
    if (!model) {
        return SegmentationResult();
    }

    if (!model_path.empty()) {
        model->load_model(model_path);
    }

    return model->segment(image);
}

/**
 * @brief 快速全景分割
 */
inline SegmentationResult panoptic_segment(
    const cv::Mat& image,
    const std::string& model_name = "panoptic_fpn",
    const std::string& model_path = "") {

    auto model = SegmentationFactory::create_model(model_name);
    if (!model) {
        return SegmentationResult();
    }

    if (!model_path.empty()) {
        model->load_model(model_path);
    }

    return model->segment(image);
}

} // namespace convenience

} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_HPP
