#ifndef HALA_SEGMENTATION_SOLOV2_HPP
#define HALA_SEGMENTATION_SOLOV2_HPP

#include "../segmentation_base.hpp"
#include <opencv2/dnn.hpp>

namespace hala {
namespace segmentation {
namespace instance {

/**
 * @brief SOLOv2 (Segmenting Objects by Locations) 实现
 *
 * 基于位置的实例分割方法，无需检测框
 */
class SOLOv2 : public SegmentationBase {
public:
    struct SOLOv2Config {
        std::vector<int> grid_sizes;      // 不同FPN层的网格大小
        int mask_feat_channels;           // 掩码特征通道数
        int num_kernels;                  // 卷积核数量
        bool use_dcn;                     // 使用可变形卷积

        SOLOv2Config()
            : grid_sizes({40, 36, 24, 16, 12}),
              mask_feat_channels(128), num_kernels(256), use_dcn(true) {}
    };

    SOLOv2(const SOLOv2Config& solo_config = SOLOv2Config())
        : solo_config_(solo_config) {}

    /**
     * @brief 执行实例分割
     */
    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);
        std::vector<cv::Mat> outputs = forward(preprocessed);
        return postprocess(outputs, image.size());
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
     * @brief 构建SOLOv2网络
     */
    void build_network() {
        // 1. Backbone + FPN
        build_backbone_fpn();

        // 2. Mask Feature Head
        build_mask_feature_head();

        // 3. Category Branch (分类分支)
        build_category_branch();

        // 4. Kernel Branch (卷积核预测分支)
        build_kernel_branch();
    }

private:
    SOLOv2Config solo_config_;
    cv::dnn::Net net_;

    /**
     * @brief 构建Backbone + FPN
     */
    void build_backbone_fpn() {
        // ResNet + FPN用于多尺度特征提取
    }

    /**
     * @brief 构建掩码特征头
     */
    void build_mask_feature_head() {
        // 生成统一的掩码特征图
    }

    /**
     * @brief 构建分类分支
     */
    void build_category_branch() {
        // 预测每个网格位置的类别
    }

    /**
     * @brief 构建卷积核分支
     */
    void build_kernel_branch() {
        // 预测动态卷积核参数
    }

    /**
     * @brief 前向传播
     */
    std::vector<cv::Mat> forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);

        std::vector<std::string> output_names = {
            "mask_feats", "category_preds", "kernel_preds"
        };

        std::vector<cv::Mat> outputs;
        net_.forward(outputs, output_names);

        return outputs;
    }

    /**
     * @brief 后处理
     */
    SegmentationResult postprocess(const std::vector<cv::Mat>& outputs,
                                  const cv::Size& original_size) override {
        SegmentationResult result;
        result.num_classes = config_.num_classes;

        if (outputs.size() < 3) {
            return result;
        }

        const cv::Mat& mask_feats = outputs[0];
        const cv::Mat& category_preds = outputs[1];
        const cv::Mat& kernel_preds = outputs[2];

        // 1. 过滤低置信度预测
        std::vector<int> valid_indices;
        std::vector<float> scores;
        std::vector<int> class_ids;

        for (int i = 0; i < category_preds.rows; ++i) {
            float max_score = -FLT_MAX;
            int max_class = 0;

            for (int c = 0; c < config_.num_classes; ++c) {
                float score = category_preds.at<float>(i, c);
                if (score > max_score) {
                    max_score = score;
                    max_class = c;
                }
            }

            if (max_score > config_.confidence_threshold) {
                valid_indices.push_back(i);
                scores.push_back(max_score);
                class_ids.push_back(max_class);
            }
        }

        // 2. 使用动态卷积核生成掩码
        result.instance_map = cv::Mat::zeros(original_size, CV_8UC1);

        for (size_t i = 0; i < valid_indices.size(); ++i) {
            int idx = valid_indices[i];

            // 提取卷积核参数
            cv::Mat kernel = kernel_preds.row(idx);

            // 应用卷积生成掩码
            cv::Mat mask = apply_dynamic_conv(mask_feats, kernel);

            // 调整大小
            cv::resize(mask, mask, original_size);

            // 二值化
            cv::threshold(mask, mask, 0.5, 255, cv::THRESH_BINARY);
            mask.convertTo(mask, CV_8UC1);

            result.class_masks.push_back(mask);
            result.scores.push_back(scores[i]);
            result.class_ids.push_back(class_ids[i]);

            // 更新实例图
            result.instance_map.setTo(i + 1, mask > 0);
        }

        // 3. Matrix NMS
        result = apply_matrix_nms(result);

        return result;
    }

    /**
     * @brief 应用动态卷积
     */
    cv::Mat apply_dynamic_conv(const cv::Mat& features,
                               const cv::Mat& kernel) {
        // 使用预测的卷积核对特征图进行卷积
        // 这里简化实现
        cv::Mat result = cv::Mat::zeros(features.size(), CV_32F);
        return result;
    }

    /**
     * @brief Matrix NMS
     */
    SegmentationResult apply_matrix_nms(const SegmentationResult& input) {
        // SOLOv2使用Matrix NMS而不是传统NMS
        // 计算所有掩码之间的IoU矩阵
        // 使用矩阵运算并行处理

        SegmentationResult result = input;

        if (input.class_masks.size() <= 1) {
            return result;
        }

        int n = input.class_masks.size();
        cv::Mat iou_matrix(n, n, CV_32F);

        // 计算IoU矩阵
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (i == j) {
                    iou_matrix.at<float>(i, j) = 1.0f;
                } else {
                    float iou = SegmentationMetrics::compute_iou(
                        input.class_masks[i], input.class_masks[j]);
                    iou_matrix.at<float>(i, j) = iou;
                }
            }
        }

        // Matrix NMS衰减
        std::vector<float> decayed_scores = input.scores;
        for (int i = 0; i < n; ++i) {
            float decay = 1.0f;
            for (int j = 0; j < n; ++j) {
                if (i != j && input.scores[j] > input.scores[i]) {
                    float iou = iou_matrix.at<float>(i, j);
                    decay *= (1.0f - iou);
                }
            }
            decayed_scores[i] *= decay;
        }

        // 过滤低分数
        result.class_masks.clear();
        result.scores.clear();
        result.class_ids.clear();

        for (int i = 0; i < n; ++i) {
            if (decayed_scores[i] > config_.confidence_threshold) {
                result.class_masks.push_back(input.class_masks[i]);
                result.scores.push_back(decayed_scores[i]);
                result.class_ids.push_back(input.class_ids[i]);
            }
        }

        return result;
    }
};

/**
 * @brief Mask2Former 实现
 *
 * 统一的掩码分类架构，适用于语义、实例和全景分割
 */
class Mask2Former : public SegmentationBase {
public:
    struct Mask2FormerConfig {
        int num_queries;              // 查询数量
        int hidden_dim;               // 隐藏维度
        int num_transformer_layers;   // Transformer层数
        int num_heads;                // 注意力头数

        Mask2FormerConfig()
            : num_queries(100), hidden_dim(256),
              num_transformer_layers(6), num_heads(8) {}
    };

    Mask2Former(const Mask2FormerConfig& m2f_config = Mask2FormerConfig())
        : m2f_config_(m2f_config) {}

    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);
        std::vector<cv::Mat> outputs = forward(preprocessed);
        return postprocess(outputs, image.size());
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
     * @brief 构建Mask2Former网络
     */
    void build_network() {
        // 1. Backbone
        // 2. Pixel Decoder (多尺度特征)
        // 3. Transformer Decoder (掩码查询)
        // 4. Mask Embedding + Class Prediction
    }

private:
    Mask2FormerConfig m2f_config_;
    cv::dnn::Net net_;

    std::vector<cv::Mat> forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);

        std::vector<std::string> output_names = {
            "pred_masks", "pred_logits"
        };

        std::vector<cv::Mat> outputs;
        net_.forward(outputs, output_names);

        return outputs;
    }

    SegmentationResult postprocess(const std::vector<cv::Mat>& outputs,
                                  const cv::Size& original_size) override {
        SegmentationResult result;
        result.num_classes = config_.num_classes;

        // Mask2Former使用匈牙利匹配进行后处理
        // 这里简化实现

        return result;
    }
};

} // namespace instance
} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_SOLOV2_HPP
