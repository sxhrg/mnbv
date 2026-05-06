#ifndef HALA_SEGMENTATION_PANOPTIC_HPP
#define HALA_SEGMENTATION_PANOPTIC_HPP

#include "../segmentation_base.hpp"
#include <opencv2/dnn.hpp>
#include <map>

namespace hala {
namespace segmentation {
namespace panoptic {

/**
 * @brief 全景分割结果
 */
struct PanopticResult : public SegmentationResult {
    cv::Mat panoptic_map;                    // 全景分割图
    std::map<int, int> id_to_class;          // ID到类别的映射
    std::vector<bool> is_thing;              // 是否为物体类别
};

/**
 * @brief Panoptic FPN 实现
 *
 * 结合语义分割和实例分割的全景分割方法
 */
class PanopticFPN : public SegmentationBase {
public:
    struct PanopticFPNConfig {
        int num_thing_classes;        // 物体类别数
        int num_stuff_classes;        // 背景类别数
        float stuff_threshold;        // 背景类别阈值
        float instance_threshold;     // 实例阈值
        int overlap_threshold;        // 重叠阈值

        PanopticFPNConfig()
            : num_thing_classes(80), num_stuff_classes(53),
              stuff_threshold(0.5f), instance_threshold(0.5f),
              overlap_threshold(0.5f) {}
    };

    PanopticFPN(const PanopticFPNConfig& panoptic_config = PanopticFPNConfig())
        : panoptic_config_(panoptic_config) {
        config_.num_classes = panoptic_config.num_thing_classes +
                             panoptic_config.num_stuff_classes;
    }

    /**
     * @brief 执行全景分割
     */
    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);
        std::vector<cv::Mat> outputs = forward(preprocessed);
        return postprocess_panoptic(outputs, image.size());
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
     * @brief 构建Panoptic FPN网络
     */
    void build_network() {
        // 1. Backbone + FPN
        // 2. Instance Branch (Mask R-CNN)
        // 3. Semantic Branch (FCN)
        // 4. Panoptic Fusion
    }

private:
    PanopticFPNConfig panoptic_config_;
    cv::dnn::Net net_;

    /**
     * @brief 前向传播
     */
    std::vector<cv::Mat> forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);

        std::vector<std::string> output_names = {
            "instance_masks", "instance_scores", "instance_classes",
            "semantic_map"
        };

        std::vector<cv::Mat> outputs;
        net_.forward(outputs, output_names);

        return outputs;
    }

    /**
     * @brief 后处理（基类接口）
     */
    SegmentationResult postprocess(const cv::Mat& output,
                                  const cv::Size& original_size) override {
        // 这个方法不会被直接调用
        return SegmentationResult();
    }

    /**
     * @brief 全景分割后处理
     */
    PanopticResult postprocess_panoptic(const std::vector<cv::Mat>& outputs,
                                       const cv::Size& original_size) {
        PanopticResult result;
        result.num_classes = config_.num_classes;

        if (outputs.size() < 4) {
            return result;
        }

        const cv::Mat& instance_masks = outputs[0];
        const cv::Mat& instance_scores = outputs[1];
        const cv::Mat& instance_classes = outputs[2];
        const cv::Mat& semantic_map = outputs[3];

        // 调整语义分割图大小
        cv::Mat semantic_resized;
        cv::resize(semantic_map, semantic_resized, original_size,
                   0, 0, cv::INTER_NEAREST);

        // 初始化全景图
        result.panoptic_map = cv::Mat::zeros(original_size, CV_32S);
        int current_id = 1;

        // 1. 首先处理实例（things）
        for (int i = 0; i < instance_scores.rows; ++i) {
            float score = instance_scores.at<float>(i);
            if (score < panoptic_config_.instance_threshold) {
                continue;
            }

            int class_id = static_cast<int>(instance_classes.at<float>(i));

            // 提取并调整掩码大小
            cv::Mat mask = extract_instance_mask(instance_masks, i);
            cv::resize(mask, mask, original_size);

            // 二值化
            cv::threshold(mask, mask, 0.5, 1, cv::THRESH_BINARY);
            mask.convertTo(mask, CV_8UC1);

            // 检查与现有实例的重叠
            if (!check_overlap(result.panoptic_map, mask)) {
                // 添加到全景图
                result.panoptic_map.setTo(current_id, mask > 0);
                result.id_to_class[current_id] = class_id;
                result.is_thing.push_back(true);
                current_id++;
            }
        }

        // 2. 然后处理背景类别（stuff）
        for (int c = panoptic_config_.num_thing_classes;
             c < config_.num_classes; ++c) {
            cv::Mat stuff_mask = (semantic_resized == c);

            // 移除已被实例占据的区域
            cv::Mat available = (result.panoptic_map == 0);
            cv::bitwise_and(stuff_mask, available, stuff_mask);

            // 检查区域大小
            int area = cv::countNonZero(stuff_mask);
            if (area > 0) {
                result.panoptic_map.setTo(current_id, stuff_mask > 0);
                result.id_to_class[current_id] = c;
                result.is_thing.push_back(false);
                current_id++;
            }
        }

        return result;
    }

    /**
     * @brief 提取实例掩码
     */
    cv::Mat extract_instance_mask(const cv::Mat& masks, int index) {
        // 简化实现
        return cv::Mat::zeros(config_.input_height, config_.input_width, CV_32F);
    }

    /**
     * @brief 检查重叠
     */
    bool check_overlap(const cv::Mat& panoptic_map, const cv::Mat& mask) {
        cv::Mat overlap;
        cv::bitwise_and(panoptic_map > 0, mask > 0, overlap);

        int overlap_area = cv::countNonZero(overlap);
        int mask_area = cv::countNonZero(mask);

        return mask_area > 0 &&
               (static_cast<float>(overlap_area) / mask_area) >
               panoptic_config_.overlap_threshold;
    }
};

/**
 * @brief Panoptic-DeepLab 实现
 *
 * 端到端的全景分割方法
 */
class PanopticDeepLab : public SegmentationBase {
public:
    struct PanopticDeepLabConfig {
        int instance_channels;        // 实例中心预测通道数
        float center_threshold;       // 中心点阈值
        int nms_kernel;              // NMS核大小
        int top_k_instances;         // 保留的最大实例数

        PanopticDeepLabConfig()
            : instance_channels(32), center_threshold(0.1f),
              nms_kernel(7), top_k_instances(200) {}
    };

    PanopticDeepLab(const PanopticDeepLabConfig& pdl_config =
                    PanopticDeepLabConfig())
        : pdl_config_(pdl_config) {}

    SegmentationResult segment(const cv::Mat& image) override {
        cv::Mat preprocessed = preprocess(image);
        std::vector<cv::Mat> outputs = forward(preprocessed);
        return postprocess_panoptic_deeplab(outputs, image.size());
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
     * @brief 构建Panoptic-DeepLab网络
     */
    void build_network() {
        // 1. Backbone (Xception or ResNet)
        // 2. ASPP
        // 3. Decoder
        // 4. 三个预测头：
        //    - Semantic Head
        //    - Instance Center Head
        //    - Instance Regression Head
    }

private:
    PanopticDeepLabConfig pdl_config_;
    cv::dnn::Net net_;

    std::vector<cv::Mat> forward(const cv::Mat& input) {
        cv::Mat blob = cv::dnn::blobFromImage(
            input, 1.0, cv::Size(config_.input_width, config_.input_height),
            cv::Scalar(0, 0, 0), true, false);

        net_.setInput(blob);

        std::vector<std::string> output_names = {
            "semantic", "center", "offset"
        };

        std::vector<cv::Mat> outputs;
        net_.forward(outputs, output_names);

        return outputs;
    }

    SegmentationResult postprocess(const cv::Mat& output,
                                  const cv::Size& original_size) override {
        return SegmentationResult();
    }

    PanopticResult postprocess_panoptic_deeplab(
        const std::vector<cv::Mat>& outputs,
        const cv::Size& original_size) {
        PanopticResult result;
        result.num_classes = config_.num_classes;

        if (outputs.size() < 3) {
            return result;
        }

        const cv::Mat& semantic = outputs[0];
        const cv::Mat& center = outputs[1];
        const cv::Mat& offset = outputs[2];

        // 1. 语义分割
        result.semantic_map = argmax(semantic);
        cv::resize(result.semantic_map, result.semantic_map, original_size,
                   0, 0, cv::INTER_NEAREST);

        // 2. 实例中心检测
        std::vector<cv::Point> centers = find_instance_centers(center);

        // 3. 使用偏移量分组像素
        result.panoptic_map = group_pixels(centers, offset,
                                          result.semantic_map);

        return result;
    }

    /**
     * @brief 查找实例中心
     */
    std::vector<cv::Point> find_instance_centers(const cv::Mat& center_map) {
        std::vector<cv::Point> centers;

        // 应用NMS找到局部最大值
        cv::Mat nms_result = apply_nms(center_map, pdl_config_.nms_kernel);

        // 提取中心点
        for (int i = 0; i < nms_result.rows; ++i) {
            for (int j = 0; j < nms_result.cols; ++j) {
                if (nms_result.at<float>(i, j) > pdl_config_.center_threshold) {
                    centers.push_back(cv::Point(j, i));
                }
            }
        }

        // 保留top-k
        if (centers.size() > static_cast<size_t>(pdl_config_.top_k_instances)) {
            centers.resize(pdl_config_.top_k_instances);
        }

        return centers;
    }

    /**
     * @brief 应用NMS
     */
    cv::Mat apply_nms(const cv::Mat& input, int kernel_size) {
        cv::Mat max_pooled;
        cv::Mat kernel = cv::getStructuringElement(
            cv::MORPH_RECT, cv::Size(kernel_size, kernel_size));

        cv::dilate(input, max_pooled, kernel);

        cv::Mat result;
        cv::compare(input, max_pooled, result, cv::CMP_EQ);

        cv::Mat output;
        input.copyTo(output, result);

        return output;
    }

    /**
     * @brief 使用偏移量分组像素
     */
    cv::Mat group_pixels(const std::vector<cv::Point>& centers,
                        const cv::Mat& offset_map,
                        const cv::Mat& semantic_map) {
        cv::Mat panoptic = cv::Mat::zeros(semantic_map.size(), CV_32S);

        // 对每个像素，使用偏移量找到最近的中心
        for (int i = 0; i < semantic_map.rows; ++i) {
            for (int j = 0; j < semantic_map.cols; ++j) {
                // 获取偏移量
                // offset_map shape: [2, H, W]
                // 简化实现

                cv::Point pixel(j, i);
                int nearest_center = find_nearest_center(pixel, centers);

                if (nearest_center >= 0) {
                    panoptic.at<int>(i, j) = nearest_center + 1;
                }
            }
        }

        return panoptic;
    }

    /**
     * @brief 查找最近的中心
     */
    int find_nearest_center(const cv::Point& pixel,
                           const std::vector<cv::Point>& centers) {
        if (centers.empty()) {
            return -1;
        }

        float min_dist = FLT_MAX;
        int nearest = 0;

        for (size_t i = 0; i < centers.size(); ++i) {
            float dist = cv::norm(pixel - centers[i]);
            if (dist < min_dist) {
                min_dist = dist;
                nearest = i;
            }
        }

        return nearest;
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

} // namespace panoptic
} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_PANOPTIC_HPP
