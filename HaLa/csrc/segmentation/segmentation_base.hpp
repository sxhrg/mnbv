#ifndef HALA_SEGMENTATION_BASE_HPP
#define HALA_SEGMENTATION_BASE_HPP

#include <vector>
#include <memory>
#include <string>
#include <opencv2/opencv.hpp>

namespace hala {
namespace segmentation {

/**
 * @brief 分割结果结构
 */
struct SegmentationResult {
    cv::Mat mask;                          // 分割掩码
    std::vector<cv::Mat> class_masks;      // 每个类别的掩码
    std::vector<int> class_ids;            // 类别ID
    std::vector<float> scores;             // 置信度分数
    std::vector<cv::Rect> bboxes;          // 边界框（实例分割）
    cv::Mat semantic_map;                  // 语义分割图
    cv::Mat instance_map;                  // 实例分割图
    int num_classes;                       // 类别数量

    SegmentationResult() : num_classes(0) {}
};

/**
 * @brief 分割配置
 */
struct SegmentationConfig {
    int num_classes;
    int input_height;
    int input_width;
    float confidence_threshold;
    float nms_threshold;
    bool use_gpu;
    std::string model_path;
    std::vector<std::string> class_names;

    SegmentationConfig()
        : num_classes(21), input_height(512), input_width(512),
          confidence_threshold(0.5f), nms_threshold(0.5f), use_gpu(false) {}
};

/**
 * @brief 分割基类
 */
class SegmentationBase {
public:
    virtual ~SegmentationBase() = default;

    /**
     * @brief 执行分割
     */
    virtual SegmentationResult segment(const cv::Mat& image) = 0;

    /**
     * @brief 批量分割
     */
    virtual std::vector<SegmentationResult> segment_batch(
        const std::vector<cv::Mat>& images) {
        std::vector<SegmentationResult> results;
        for (const auto& img : images) {
            results.push_back(segment(img));
        }
        return results;
    }

    /**
     * @brief 加载模型
     */
    virtual bool load_model(const std::string& model_path) = 0;

    /**
     * @brief 设置配置
     */
    virtual void set_config(const SegmentationConfig& config) {
        config_ = config;
    }

    /**
     * @brief 获取配置
     */
    const SegmentationConfig& get_config() const { return config_; }

protected:
    SegmentationConfig config_;

    /**
     * @brief 预处理图像
     */
    virtual cv::Mat preprocess(const cv::Mat& image) {
        cv::Mat resized;
        cv::resize(image, resized,
                   cv::Size(config_.input_width, config_.input_height));

        cv::Mat normalized;
        resized.convertTo(normalized, CV_32F, 1.0 / 255.0);

        return normalized;
    }

    /**
     * @brief 后处理结果
     */
    virtual SegmentationResult postprocess(const cv::Mat& output,
                                          const cv::Size& original_size) = 0;
};

/**
 * @brief 分割指标计算
 */
class SegmentationMetrics {
public:
    /**
     * @brief 计算IoU（交并比）
     */
    static float compute_iou(const cv::Mat& pred, const cv::Mat& gt) {
        cv::Mat intersection, union_mat;
        cv::bitwise_and(pred, gt, intersection);
        cv::bitwise_or(pred, gt, union_mat);

        int inter = cv::countNonZero(intersection);
        int union_count = cv::countNonZero(union_mat);

        return union_count > 0 ? static_cast<float>(inter) / union_count : 0.0f;
    }

    /**
     * @brief 计算Dice系数
     */
    static float compute_dice(const cv::Mat& pred, const cv::Mat& gt) {
        cv::Mat intersection;
        cv::bitwise_and(pred, gt, intersection);

        int inter = cv::countNonZero(intersection);
        int pred_count = cv::countNonZero(pred);
        int gt_count = cv::countNonZero(gt);

        return (pred_count + gt_count) > 0 ?
               2.0f * inter / (pred_count + gt_count) : 0.0f;
    }

    /**
     * @brief 计算像素准确率
     */
    static float compute_pixel_accuracy(const cv::Mat& pred, const cv::Mat& gt) {
        cv::Mat correct;
        cv::compare(pred, gt, correct, cv::CMP_EQ);
        return static_cast<float>(cv::countNonZero(correct)) /
               (pred.rows * pred.cols);
    }

    /**
     * @brief 计算平均IoU
     */
    static float compute_mean_iou(const cv::Mat& pred, const cv::Mat& gt,
                                 int num_classes) {
        float total_iou = 0.0f;
        int valid_classes = 0;

        for (int c = 0; c < num_classes; ++c) {
            cv::Mat pred_c = (pred == c);
            cv::Mat gt_c = (gt == c);

            if (cv::countNonZero(gt_c) > 0) {
                total_iou += compute_iou(pred_c, gt_c);
                valid_classes++;
            }
        }

        return valid_classes > 0 ? total_iou / valid_classes : 0.0f;
    }
};

/**
 * @brief 分割可视化工具
 */
class SegmentationVisualizer {
public:
    /**
     * @brief 可视化分割结果
     */
    static cv::Mat visualize(const cv::Mat& image,
                            const SegmentationResult& result,
                            float alpha = 0.5f) {
        cv::Mat vis = image.clone();

        if (!result.semantic_map.empty()) {
            cv::Mat colored = colorize_segmentation(result.semantic_map,
                                                   result.num_classes);
            cv::addWeighted(vis, 1.0 - alpha, colored, alpha, 0, vis);
        }

        // 绘制实例边界
        for (size_t i = 0; i < result.bboxes.size(); ++i) {
            cv::rectangle(vis, result.bboxes[i], cv::Scalar(0, 255, 0), 2);

            if (i < result.scores.size()) {
                std::string label = "Score: " +
                                  std::to_string(result.scores[i]);
                cv::putText(vis, label, result.bboxes[i].tl(),
                           cv::FONT_HERSHEY_SIMPLEX, 0.5,
                           cv::Scalar(255, 255, 255), 2);
            }
        }

        return vis;
    }

    /**
     * @brief 为分割图着色
     */
    static cv::Mat colorize_segmentation(const cv::Mat& seg_map,
                                        int num_classes) {
        cv::Mat colored(seg_map.size(), CV_8UC3);

        for (int i = 0; i < seg_map.rows; ++i) {
            for (int j = 0; j < seg_map.cols; ++j) {
                int class_id = seg_map.at<uchar>(i, j);
                colored.at<cv::Vec3b>(i, j) = get_color(class_id, num_classes);
            }
        }

        return colored;
    }

private:
    static cv::Vec3b get_color(int class_id, int num_classes) {
        // 使用HSV色彩空间生成不同颜色
        float hue = (class_id * 180.0f) / num_classes;
        cv::Mat hsv(1, 1, CV_8UC3, cv::Scalar(hue, 255, 255));
        cv::Mat bgr;
        cv::cvtColor(hsv, bgr, cv::COLOR_HSV2BGR);
        return bgr.at<cv::Vec3b>(0, 0);
    }
};

} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_BASE_HPP
