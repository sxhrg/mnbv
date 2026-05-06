#ifndef HALA_SEGMENTATION_FCN_HPP
#define HALA_SEGMENTATION_FCN_HPP

#include "../segmentation_base.hpp"
#include <opencv2/dnn.hpp>

namespace hala {
namespace segmentation {
namespace semantic {

/**
 * @brief FCN（全卷积网络）实现
 *
 * FCN是第一个端到端的语义分割网络，使用全卷积层替代全连接层
 */
class FCN : public SegmentationBase {
public:
    enum BackboneType {
        VGG16,
        VGG19,
        RESNET50,
        RESNET101
    };

    enum FCNType {
        FCN_32S,  // 32倍上采样
        FCN_16S,  // 16倍上采样
        FCN_8S    // 8倍上采样
    };

    FCN(BackboneType backbone = RESNET50, FCNType fcn_type = FCN_8S)
        : backbone_(backbone), fcn_type_(fcn_type) {}

    /**
     * @brief 执行语义分割
     */
    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);

        // 前向传播
        cv::Mat output = forward(preprocessed);

        // 后处理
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
     * @brief 构建FCN网络
     */
    void build_network() {
        // 这里实现FCN网络结构
        // 包括backbone、跳跃连接和上采样层
    }

private:
    BackboneType backbone_;
    FCNType fcn_type_;
    cv::dnn::Net net_;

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

        // 将输出转换为分割图
        cv::Mat seg_map = argmax(output);

        // 调整到原始大小
        cv::resize(seg_map, result.semantic_map, original_size,
                   0, 0, cv::INTER_NEAREST);

        // 生成每个类别的掩码
        for (int c = 0; c < config_.num_classes; ++c) {
            cv::Mat class_mask = (result.semantic_map == c);
            result.class_masks.push_back(class_mask);
        }

        return result;
    }

    /**
     * @brief 计算argmax
     */
    cv::Mat argmax(const cv::Mat& output) {
        // 假设output是 [1, num_classes, H, W]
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

#endif // HALA_SEGMENTATION_FCN_HPP
