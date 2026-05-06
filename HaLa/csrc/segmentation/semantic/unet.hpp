#ifndef HALA_SEGMENTATION_UNET_HPP
#define HALA_SEGMENTATION_UNET_HPP

#include "../segmentation_base.hpp"
#include <opencv2/dnn.hpp>

namespace hala {
namespace segmentation {
namespace semantic {

/**
 * @brief U-Net实现
 *
 * U-Net是一个编码器-解码器架构，具有跳跃连接
 * 广泛应用于医学图像分割
 */
class UNet : public SegmentationBase {
public:
    struct UNetConfig {
        int depth;                    // 网络深度
        int initial_filters;          // 初始滤波器数量
        bool use_batch_norm;          // 是否使用批归一化
        bool use_dropout;             // 是否使用dropout
        float dropout_rate;           // dropout率

        UNetConfig()
            : depth(4), initial_filters(64), use_batch_norm(true),
              use_dropout(true), dropout_rate(0.5f) {}
    };

    UNet(const UNetConfig& unet_config = UNetConfig())
        : unet_config_(unet_config) {}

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
     * @brief 构建U-Net网络
     */
    void build_network() {
        // 编码器路径
        encoder_blocks_.clear();
        for (int i = 0; i < unet_config_.depth; ++i) {
            int filters = unet_config_.initial_filters * (1 << i);
            encoder_blocks_.push_back(create_encoder_block(filters));
        }

        // 瓶颈层
        int bottleneck_filters = unet_config_.initial_filters *
                                (1 << unet_config_.depth);
        bottleneck_ = create_conv_block(bottleneck_filters);

        // 解码器路径
        decoder_blocks_.clear();
        for (int i = unet_config_.depth - 1; i >= 0; --i) {
            int filters = unet_config_.initial_filters * (1 << i);
            decoder_blocks_.push_back(create_decoder_block(filters));
        }
    }

    /**
     * @brief 设置U-Net配置
     */
    void set_unet_config(const UNetConfig& config) {
        unet_config_ = config;
    }

private:
    UNetConfig unet_config_;
    cv::dnn::Net net_;
    std::vector<std::string> encoder_blocks_;
    std::string bottleneck_;
    std::vector<std::string> decoder_blocks_;

    /**
     * @brief 创建编码器块
     */
    std::string create_encoder_block(int filters) {
        // 两个3x3卷积 + ReLU + 可选的批归一化
        return "encoder_" + std::to_string(filters);
    }

    /**
     * @brief 创建解码器块
     */
    std::string create_decoder_block(int filters) {
        // 上采样 + 跳跃连接 + 两个3x3卷积
        return "decoder_" + std::to_string(filters);
    }

    /**
     * @brief 创建卷积块
     */
    std::string create_conv_block(int filters) {
        return "conv_" + std::to_string(filters);
    }

    /**
     * @brief 前向传播
     */
    cv::Mat forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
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

        // 应用sigmoid或softmax
        cv::Mat prob_map = apply_activation(output);

        // 生成分割掩码
        if (config_.num_classes == 2) {
            // 二分类
            cv::threshold(prob_map, result.mask, 0.5, 255, cv::THRESH_BINARY);
            result.mask.convertTo(result.mask, CV_8UC1);
        } else {
            // 多分类
            result.semantic_map = argmax(prob_map);
        }

        // 调整到原始大小
        if (!result.mask.empty()) {
            cv::resize(result.mask, result.mask, original_size,
                      0, 0, cv::INTER_NEAREST);
        }
        if (!result.semantic_map.empty()) {
            cv::resize(result.semantic_map, result.semantic_map, original_size,
                      0, 0, cv::INTER_NEAREST);
        }

        return result;
    }

    /**
     * @brief 应用激活函数
     */
    cv::Mat apply_activation(const cv::Mat& input) {
        cv::Mat output;

        if (config_.num_classes == 2) {
            // Sigmoid
            cv::exp(-input, output);
            output = 1.0 / (1.0 + output);
        } else {
            // Softmax
            output = softmax(input);
        }

        return output;
    }

    /**
     * @brief Softmax函数
     */
    cv::Mat softmax(const cv::Mat& input) {
        std::vector<cv::Mat> channels;
        cv::dnn::imagesFromBlob(input, channels);

        cv::Mat result = channels[0].clone();
        cv::Mat sum = cv::Mat::zeros(channels[0].size(), CV_32F);

        // 计算exp和sum
        for (auto& ch : channels) {
            cv::exp(ch, ch);
            sum += ch;
        }

        // 归一化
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

} // namespace semantic
} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_UNET_HPP
