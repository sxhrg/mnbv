#ifndef HALA_SEGMENTATION_MASK_RCNN_HPP
#define HALA_SEGMENTATION_MASK_RCNN_HPP

#include "../segmentation_base.hpp"
#include <opencv2/dnn.hpp>

namespace hala {
namespace segmentation {
namespace instance {

/**
 * @brief Mask R-CNN实现
 *
 * Mask R-CNN在Faster R-CNN基础上添加了掩码分支
 * 实现实例分割
 */
class MaskRCNN : public SegmentationBase {
public:
    struct MaskRCNNConfig {
        std::string backbone;         // resnet50, resnet101
        int rpn_anchor_scales;        // RPN锚框尺度
        int roi_size;                 // ROI池化大小
        int mask_size;                // 掩码输出大小
        float rpn_nms_threshold;      // RPN NMS阈值
        float detection_threshold;    // 检测阈值

        MaskRCNNConfig()
            : backbone("resnet101"), rpn_anchor_scales(5), roi_size(14),
              mask_size(28), rpn_nms_threshold(0.7f),
              detection_threshold(0.7f) {}
    };

    MaskRCNN(const MaskRCNNConfig& mask_config = MaskRCNNConfig())
        : mask_config_(mask_config) {}

    /**
     * @brief 执行实例分割
     */
    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);

        // 前向传播
        std::vector<cv::Mat> outputs = forward(preprocessed);

        // 后处理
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
     * @brief 构建Mask R-CNN网络
     */
    void build_network() {
        // 1. Backbone (ResNet + FPN)
        build_backbone_fpn();

        // 2. RPN (Region Proposal Network)
        build_rpn();

        // 3. ROI Align
        build_roi_align();

        // 4. Box Head (分类和回归)
        build_box_head();

        // 5. Mask Head (掩码预测)
        build_mask_head();
    }

private:
    MaskRCNNConfig mask_config_;
    cv::dnn::Net net_;

    /**
     * @brief 构建Backbone + FPN
     */
    void build_backbone_fpn() {
        // ResNet backbone
        // Feature Pyramid Network for multi-scale features
    }

    /**
     * @brief 构建RPN
     */
    void build_rpn() {
        // Region Proposal Network
        // 生成候选区域
    }

    /**
     * @brief 构建ROI Align
     */
    void build_roi_align() {
        // ROI Align层，用于提取固定大小的特征
    }

    /**
     * @brief 构建Box Head
     */
    void build_box_head() {
        // 分类和边界框回归
    }

    /**
     * @brief 构建Mask Head
     */
    void build_mask_head() {
        // 掩码预测分支
        // 使用FCN结构预测每个实例的掩码
    }

    /**
     * @brief 前向传播
     */
    std::vector<cv::Mat> forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);

        // 获取多个输出：boxes, scores, class_ids, masks
        std::vector<std::string> output_names = {
            "detection_boxes", "detection_scores",
            "detection_classes", "detection_masks"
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

        if (outputs.size() < 4) {
            return result;
        }

        const cv::Mat& boxes = outputs[0];
        const cv::Mat& scores = outputs[1];
        const cv::Mat& class_ids = outputs[2];
        const cv::Mat& masks = outputs[3];

        // 过滤低置信度检测
        std::vector<int> valid_indices;
        for (int i = 0; i < scores.rows; ++i) {
            float score = scores.at<float>(i);
            if (score > config_.confidence_threshold) {
                valid_indices.push_back(i);
            }
        }

        // NMS
        std::vector<cv::Rect> nms_boxes;
        std::vector<float> nms_scores;
        for (int idx : valid_indices) {
            float x1 = boxes.at<float>(idx, 0) * original_size.width;
            float y1 = boxes.at<float>(idx, 1) * original_size.height;
            float x2 = boxes.at<float>(idx, 2) * original_size.width;
            float y2 = boxes.at<float>(idx, 3) * original_size.height;

            nms_boxes.push_back(cv::Rect(x1, y1, x2 - x1, y2 - y1));
            nms_scores.push_back(scores.at<float>(idx));
        }

        std::vector<int> nms_indices;
        cv::dnn::NMSBoxes(nms_boxes, nms_scores, config_.confidence_threshold,
                         config_.nms_threshold, nms_indices);

        // 处理每个检测到的实例
        result.instance_map = cv::Mat::zeros(original_size, CV_8UC1);

        for (size_t i = 0; i < nms_indices.size(); ++i) {
            int idx = nms_indices[i];
            int orig_idx = valid_indices[idx];

            // 边界框
            result.bboxes.push_back(nms_boxes[idx]);
            result.scores.push_back(nms_scores[idx]);
            result.class_ids.push_back(static_cast<int>(
                class_ids.at<float>(orig_idx)));

            // 掩码
            cv::Mat mask = extract_mask(masks, orig_idx, nms_boxes[idx]);
            result.class_masks.push_back(mask);

            // 更新实例图
            mask.setTo(i + 1, mask > 0);
            result.instance_map.setTo(i + 1, mask > 0);
        }

        return result;
    }

    /**
     * @brief 提取单个实例的掩码
     */
    cv::Mat extract_mask(const cv::Mat& masks, int index,
                        const cv::Rect& bbox) {
        // 从masks张量中提取对应的掩码
        // 调整大小到边界框大小
        // 应用阈值

        cv::Mat mask(mask_config_.mask_size, mask_config_.mask_size, CV_32F);

        // 提取掩码数据
        // masks shape: [N, num_classes, mask_size, mask_size]
        // 这里简化处理

        // 调整到边界框大小
        cv::Mat resized_mask;
        cv::resize(mask, resized_mask, bbox.size());

        // 二值化
        cv::threshold(resized_mask, resized_mask, 0.5, 255, cv::THRESH_BINARY);
        resized_mask.convertTo(resized_mask, CV_8UC1);

        return resized_mask;
    }
};

/**
 * @brief YOLACT (You Only Look At CoefficienTs) 实现
 *
 * 实时实例分割算法
 */
class YOLACT : public SegmentationBase {
public:
    struct YOLACTConfig {
        int num_prototypes;       // 原型数量
        int mask_dim;             // 掩码维度
        bool use_fast_nms;        // 使用快速NMS

        YOLACTConfig()
            : num_prototypes(32), mask_dim(32), use_fast_nms(true) {}
    };

    YOLACT(const YOLACTConfig& yolact_config = YOLACTConfig())
        : yolact_config_(yolact_config) {}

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
     * @brief 构建YOLACT网络
     */
    void build_network() {
        // 1. Backbone + FPN
        // 2. Protonet (生成原型掩码)
        // 3. Prediction Head (预测类别、框、掩码系数)
    }

private:
    YOLACTConfig yolact_config_;
    cv::dnn::Net net_;

    std::vector<cv::Mat> forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);

        std::vector<std::string> output_names = {
            "prototypes", "boxes", "scores", "classes", "coefficients"
        };

        std::vector<cv::Mat> outputs;
        net_.forward(outputs, output_names);

        return outputs;
    }

    SegmentationResult postprocess(const std::vector<cv::Mat>& outputs,
                                  const cv::Size& original_size) override {
        SegmentationResult result;
        result.num_classes = config_.num_classes;

        // YOLACT特有的后处理
        // 使用掩码系数和原型生成最终掩码
        // mask = sigmoid(prototypes @ coefficients^T)

        return result;
    }
};

} // namespace instance
} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_MASK_RCNN_HPP
