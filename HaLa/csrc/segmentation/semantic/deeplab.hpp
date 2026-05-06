#ifndef HALA_SEGMENTATION_DEEPLAB_HPP
#define HALA_SEGMENTATION_DEEPLAB_HPP

#include "../segmentation_base.hpp"
#include <opencv2/dnn.hpp>

namespace hala {
namespace segmentation {
namespace semantic {

/**
 * @brief DeepLab v3/v3+ 实现
 *
 * DeepLab使用空洞卷积和ASPP（Atrous Spatial Pyramid Pooling）
 * 实现高质量的语义分割
 */
class DeepLab : public SegmentationBase {
public:
    enum Version {
        V3,      // DeepLab v3
        V3_PLUS  // DeepLab v3+
    };

    enum BackboneType {
        RESNET50,
        RESNET101,
        XCEPTION,
        MOBILENET_V2
    };

    struct DeepLabConfig {
        Version version;
        BackboneType backbone;
        int output_stride;        // 8 or 16
        std::vector<int> atrous_rates;  // ASPP的空洞率
        bool use_separable_conv;  // 是否使用可分离卷积

        DeepLabConfig()
            : version(V3_PLUS), backbone(RESNET101), output_stride(16),
              atrous_rates({6, 12, 18}), use_separable_conv(true) {}
    };

    DeepLab(const DeepLabConfig& deeplab_config = DeepLabConfig())
        : deeplab_config_(deeplab_config) {}

    /**
     * @brief 执行分割
     */
    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);
        cv::Mat output = forward(preprocessed);
        return postprocess(output, image.size());
    }

    /**
     * @brief 加载模型
     */
    bool load_model(const std::string& model_path) override {
        try {
            net_ = cv::dnn::readNet(model_path);

            if (config_.use_gpu) {
                net_.setPreferableBackend(cv::dnn::DNN_BACKEND_CUDA);
                net_.setPreferableTarget(cv::dnn::DNN_TARGET_CUDA);
            }

            return true;
        } catch (const cv::Exception& e) {
            return false;
        }
    }

    /**
     * @brief 构建DeepLab网络
     */
    void build_network() {
        // 构建backbone
        build_backbone();

        // 构建ASPP模块
        build_aspp();

        // 如果是v3+，构建解码器
        if (deeplab_config_.version == V3_PLUS) {
            build_decoder();
        }
    }

    /**
     * @brief 设置DeepLab配置
     */
    void set_deeplab_config(const DeepLabConfig& config) {
        deeplab_config_ = config;
    }

private:
    DeepLabConfig deeplab_config_;
    cv::dnn::Net net_;

    /**
     * @brief 构建backbone网络
     */
    void build_backbone() {
        // 根据backbone类型构建特征提取网络
        // 使用空洞卷积来控制output_stride
    }

    /**
     * @brief 构建ASPP模块
     */
    void build_aspp() {
        // Atrous Spatial Pyramid Pooling
        // 包含多个不同空洞率的并行分支
        // 1. 1x1卷积
        // 2. 多个3x3空洞卷积（不同空洞率）
        // 3. 全局平均池化 + 1x1卷积
        // 最后将所有分支concat并通过1x1卷积融合
    }

    /**
     * @brief 构建解码器（仅v3+）
     */
    void build_decoder() {
        // 低级特征融合
        // 上采样 + 与低级特征concat + 卷积细化
    }

    /**
     * @brief 前向传播
     */
    cv::Mat forward(const cv::Mat& input) {
        // 预处理：归一化到[-1, 1]
        cv::Mat normalized;
        input.convertTo(normalized, CV_32F, 2.0 / 255.0, -1.0);

        cv::Mat blob = cv::dnn::blobFromImage(
            normalized, 1.0,
            cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);
        return net_.forward();
    }

    /**
     * @brief 后处理
     */
    SegmentationResult postprocess(const cv::Mat& output,
                                  const cv::Size& original_size) override {
        SegmentationResult result;
        result.num_classes = config_.num_classes;

        // 应用softmax
        cv::Mat prob_map = softmax(output);

        // 计算argmax得到分割图
        result.semantic_map = argmax(prob_map);

        // 调整到原始大小
        cv::resize(result.semantic_map, result.semantic_map, original_size,
                   0, 0, cv::INTER_NEAREST);

        // 生成每个类别的掩码
        for (int c = 0; c < config_.num_classes; ++c) {
            cv::Mat class_mask = (result.semantic_map == c);
            result.class_masks.push_back(class_mask);
        }

        return result;
    }

    /**
     * @brief Softmax函数
     */
    cv::Mat softmax(const cv::Mat& input) {
        std::vector<cv::Mat> channels;
        cv::dnn::imagesFromBlob(input, channels);

        cv::Mat sum = cv::Mat::zeros(channels[0].size(), CV_32F);

        for (auto& ch : channels) {
            cv::exp(ch, ch);
            sum += ch;
        }

        for (auto& ch : channels) {
            ch /= sum;
        }

        return input;
    }

    /**
     * @brief 计算argmax
     */
    cv::Mat argmax(const cv::Mat& output) {
        std::vector<cv::Mat> channels;
        cv::dnn::imagesFromBlob(output, channels);

        cv::Mat result(channels[0].size(), CV_8UC1);

        for (int i = 0; i < result.rows; ++i) {
            for (int j = 0; j < result.cols; ++j) {
                float max_val = -FLT_MAX;
                int max_idx = 0;

                for (size_t c = 0; c < channels.size(); ++c) {
                    float val = channels[c].at<float>(i, j);
                    if (val > max_val) {
                        max_val = val;
                        max_idx = c;
                    }
                }

                result.at<uchar>(i, j) = max_idx;
            }
        }

        return result;
    }
};

/**
 * @brief PSPNet（金字塔场景解析网络）实现
 */
class PSPNet : public SegmentationBase {
public:
    struct PSPNetConfig {
        std::vector<int> pool_sizes;  // 金字塔池化的尺寸
        int pyramid_channels;         // 金字塔特征通道数

        PSPNetConfig()
            : pool_sizes({1, 2, 3, 6}), pyramid_channels(512) {}
    };

    PSPNet(const PSPNetConfig& psp_config = PSPNetConfig())
        : psp_config_(psp_config) {}

    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);
        cv::Mat output = forward(preprocessed);
        return postprocess(output, image.size());
    }

    bool load_model(const std::string& model_path) override {
        try {
            net_ = cv::dnn::readNet(model_path);

            if (config_.use_gpu) {
                net_.setPreferableBackend(cv::dnn::DNN_BACKEND_CUDA);
                net_.setPreferableTarget(cv::dnn::DNN_TARGET_CUDA);
            }

            return true;
        } catch (const cv::Exception& e) {
            return false;
        }
    }

    /**
     * @brief 构建金字塔池化模块
     */
    void build_pyramid_pooling() {
        // 多尺度池化
        // 对每个池化尺寸：
        // 1. 自适应平均池化
        // 2. 1x1卷积降维
        // 3. 上采样到原始大小
        // 4. Concat所有分支
    }

private:
    PSPNetConfig psp_config_;
    cv::dnn::Net net_;

    cv::Mat forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);
        return net_.forward();
    }

    SegmentationResult postprocess(const cv::Mat& output,
                                  const cv::Size& original_size) override {
        SegmentationResult result;
        result.num_classes = config_.num_classes;

        // 计算argmax
        result.semantic_map = argmax(output);

        // 调整大小
        cv::resize(result.semantic_map, result.semantic_map, original_size,
                   0, 0, cv::INTER_NEAREST);

        return result;
    }

    cv::Mat argmax(const cv::Mat& output) {
        std::vector<cv::Mat> channels;
        cv::dnn::imagesFromBlob(output, channels);

        cv::Mat result(channels[0].size(), CV_8UC1);

        for (int i = 0; i < result.rows; ++i) {
            for (int j = 0; j < result.cols; ++j) {
                float max_val = -FLT_MAX;
                int max_idx = 0;

                for (size_t c = 0; c < channels.size(); ++c) {
                    float val = channels[c].at<float>(i, j);
                    if (val > max_val) {
                        max_val = val;
                        max_idx = c;
                    }
                }

                result.at<uchar>(i, j) = max_idx;
            }
        }

        return result;
    }
};

} // namespace semantic
} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_DEEPLAB_HPP
