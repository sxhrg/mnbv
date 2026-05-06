#ifndef HALA_SEGMENTATION_UTILS_HPP
#define HALA_SEGMENTATION_UTILS_HPP

#include "../segmentation_base.hpp"
#include <opencv2/opencv.hpp>
#include <random>

namespace hala {
namespace segmentation {
namespace utils {

/**
 * @brief 数据增强工具
 */
class DataAugmentation {
public:
    /**
     * @brief 随机水平翻转
     */
    static std::pair<cv::Mat, cv::Mat> random_horizontal_flip(
        const cv::Mat& image, const cv::Mat& mask, float prob = 0.5f) {

        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<> dis(0.0, 1.0);

        if (dis(gen) < prob) {
            cv::Mat flipped_img, flipped_mask;
            cv::flip(image, flipped_img, 1);
            cv::flip(mask, flipped_mask, 1);
            return {flipped_img, flipped_mask};
        }

        return {image.clone(), mask.clone()};
    }

    /**
     * @brief 随机旋转
     */
    static std::pair<cv::Mat, cv::Mat> random_rotation(
        const cv::Mat& image, const cv::Mat& mask, float max_angle = 30.0f) {

        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<> dis(-max_angle, max_angle);

        float angle = dis(gen);
        cv::Point2f center(image.cols / 2.0f, image.rows / 2.0f);
        cv::Mat rot_mat = cv::getRotationMatrix2D(center, angle, 1.0);

        cv::Mat rotated_img, rotated_mask;
        cv::warpAffine(image, rotated_img, rot_mat, image.size());
        cv::warpAffine(mask, rotated_mask, rot_mat, mask.size(),
                      cv::INTER_NEAREST);

        return {rotated_img, rotated_mask};
    }

    /**
     * @brief 随机缩放
     */
    static std::pair<cv::Mat, cv::Mat> random_scale(
        const cv::Mat& image, const cv::Mat& mask,
        float min_scale = 0.8f, float max_scale = 1.2f) {

        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<> dis(min_scale, max_scale);

        float scale = dis(gen);
        cv::Size new_size(image.cols * scale, image.rows * scale);

        cv::Mat scaled_img, scaled_mask;
        cv::resize(image, scaled_img, new_size);
        cv::resize(mask, scaled_mask, new_size, 0, 0, cv::INTER_NEAREST);

        return {scaled_img, scaled_mask};
    }

    /**
     * @brief 随机裁剪
     */
    static std::pair<cv::Mat, cv::Mat> random_crop(
        const cv::Mat& image, const cv::Mat& mask, const cv::Size& crop_size) {

        static std::random_device rd;
        static std::mt19937 gen(rd());

        int max_x = std::max(0, image.cols - crop_size.width);
        int max_y = std::max(0, image.rows - crop_size.height);

        std::uniform_int_distribution<> dis_x(0, max_x);
        std::uniform_int_distribution<> dis_y(0, max_y);

        int x = dis_x(gen);
        int y = dis_y(gen);

        cv::Rect crop_rect(x, y, crop_size.width, crop_size.height);

        return {image(crop_rect).clone(), mask(crop_rect).clone()};
    }

    /**
     * @brief 颜色抖动
     */
    static cv::Mat color_jitter(const cv::Mat& image,
                               float brightness = 0.2f,
                               float contrast = 0.2f,
                               float saturation = 0.2f) {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<> dis(-1.0, 1.0);

        cv::Mat result = image.clone();

        // 亮度
        float brightness_factor = 1.0f + dis(gen) * brightness;
        result.convertTo(result, -1, brightness_factor, 0);

        // 对比度
        float contrast_factor = 1.0f + dis(gen) * contrast;
        result.convertTo(result, -1, contrast_factor, 0);

        // 饱和度
        cv::Mat hsv;
        cv::cvtColor(result, hsv, cv::COLOR_BGR2HSV);
        std::vector<cv::Mat> channels;
        cv::split(hsv, channels);

        float saturation_factor = 1.0f + dis(gen) * saturation;
        channels[1].convertTo(channels[1], -1, saturation_factor, 0);

        cv::merge(channels, hsv);
        cv::cvtColor(hsv, result, cv::COLOR_HSV2BGR);

        return result;
    }

    /**
     * @brief 弹性变形
     */
    static std::pair<cv::Mat, cv::Mat> elastic_transform(
        const cv::Mat& image, const cv::Mat& mask,
        float alpha = 100.0f, float sigma = 10.0f) {

        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::normal_distribution<> dis(0.0, 1.0);

        // 生成随机位移场
        cv::Mat dx(image.size(), CV_32F);
        cv::Mat dy(image.size(), CV_32F);

        for (int i = 0; i < dx.rows; ++i) {
            for (int j = 0; j < dx.cols; ++j) {
                dx.at<float>(i, j) = dis(gen);
                dy.at<float>(i, j) = dis(gen);
            }
        }

        // 高斯平滑
        cv::GaussianBlur(dx, dx, cv::Size(0, 0), sigma);
        cv::GaussianBlur(dy, dy, cv::Size(0, 0), sigma);

        // 缩放
        dx *= alpha;
        dy *= alpha;

        // 应用变形
        cv::Mat map_x(image.size(), CV_32F);
        cv::Mat map_y(image.size(), CV_32F);

        for (int i = 0; i < image.rows; ++i) {
            for (int j = 0; j < image.cols; ++j) {
                map_x.at<float>(i, j) = j + dx.at<float>(i, j);
                map_y.at<float>(i, j) = i + dy.at<float>(i, j);
            }
        }

        cv::Mat warped_img, warped_mask;
        cv::remap(image, warped_img, map_x, map_y, cv::INTER_LINEAR);
        cv::remap(mask, warped_mask, map_x, map_y, cv::INTER_NEAREST);

        return {warped_img, warped_mask};
    }
};

/**
 * @brief 损失函数
 */
class SegmentationLoss {
public:
    /**
     * @brief Dice损失
     */
    static float dice_loss(const cv::Mat& pred, const cv::Mat& target,
                          float smooth = 1.0f) {
        cv::Mat intersection;
        cv::bitwise_and(pred, target, intersection);

        float inter = cv::countNonZero(intersection);
        float pred_sum = cv::countNonZero(pred);
        float target_sum = cv::countNonZero(target);

        float dice = (2.0f * inter + smooth) / (pred_sum + target_sum + smooth);
        return 1.0f - dice;
    }

    /**
     * @brief Focal损失
     */
    static float focal_loss(const cv::Mat& pred, const cv::Mat& target,
                           float alpha = 0.25f, float gamma = 2.0f) {
        float loss = 0.0f;
        int count = 0;

        for (int i = 0; i < pred.rows; ++i) {
            for (int j = 0; j < pred.cols; ++j) {
                float p = pred.at<float>(i, j);
                float t = target.at<float>(i, j);

                float pt = t * p + (1 - t) * (1 - p);
                float focal_weight = std::pow(1 - pt, gamma);
                float ce_loss = -std::log(std::max(pt, 1e-7f));

                loss += alpha * focal_weight * ce_loss;
                count++;
            }
        }

        return count > 0 ? loss / count : 0.0f;
    }

    /**
     * @brief Tversky损失
     */
    static float tversky_loss(const cv::Mat& pred, const cv::Mat& target,
                             float alpha = 0.5f, float beta = 0.5f,
                             float smooth = 1.0f) {
        cv::Mat tp, fp, fn;
        cv::bitwise_and(pred, target, tp);
        cv::bitwise_and(pred, ~target, fp);
        cv::bitwise_and(~pred, target, fn);

        float tp_sum = cv::countNonZero(tp);
        float fp_sum = cv::countNonZero(fp);
        float fn_sum = cv::countNonZero(fn);

        float tversky = (tp_sum + smooth) /
                       (tp_sum + alpha * fp_sum + beta * fn_sum + smooth);

        return 1.0f - tversky;
    }

    /**
     * @brief 边界损失
     */
    static float boundary_loss(const cv::Mat& pred, const cv::Mat& target) {
        // 提取边界
        cv::Mat pred_boundary = extract_boundary(pred);
        cv::Mat target_boundary = extract_boundary(target);

        // 计算边界的Dice损失
        return dice_loss(pred_boundary, target_boundary);
    }

private:
    static cv::Mat extract_boundary(const cv::Mat& mask) {
        cv::Mat eroded;
        cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3));
        cv::erode(mask, eroded, kernel);

        cv::Mat boundary;
        cv::subtract(mask, eroded, boundary);

        return boundary;
    }
};

/**
 * @brief 后处理工具
 */
class PostProcessing {
public:
    /**
     * @brief 条件随机场（CRF）后处理
     */
    static cv::Mat apply_crf(const cv::Mat& image,
                            const cv::Mat& unary,
                            int iterations = 5) {
        // 简化的CRF实现
        // 实际应用中可以使用DenseCRF库

        cv::Mat result = unary.clone();

        for (int iter = 0; iter < iterations; ++iter) {
            // 双边滤波近似CRF
            cv::Mat filtered;
            cv::bilateralFilter(result, filtered, 9, 75, 75);
            result = 0.8f * result + 0.2f * filtered;
        }

        return result;
    }

    /**
     * @brief 测试时增强（TTA）
     */
    static cv::Mat test_time_augmentation(
        SegmentationBase* model,
        const cv::Mat& image,
        const std::vector<std::string>& augmentations = {"original", "flip", "rotate"}) {

        std::vector<cv::Mat> predictions;

        for (const auto& aug : augmentations) {
            cv::Mat aug_image = apply_augmentation(image, aug);
            auto result = model->segment(aug_image);
            cv::Mat pred = reverse_augmentation(result.mask, aug);
            predictions.push_back(pred);
        }

        // 平均预测
        cv::Mat avg_pred = cv::Mat::zeros(predictions[0].size(), CV_32F);
        for (const auto& pred : predictions) {
            cv::Mat pred_float;
            pred.convertTo(pred_float, CV_32F);
            avg_pred += pred_float;
        }
        avg_pred /= static_cast<float>(predictions.size());

        cv::Mat result;
        avg_pred.convertTo(result, CV_8UC1);

        return result;
    }

    /**
     * @brief 多尺度测试
     */
    static cv::Mat multi_scale_test(
        SegmentationBase* model,
        const cv::Mat& image,
        const std::vector<float>& scales = {0.75f, 1.0f, 1.25f}) {

        std::vector<cv::Mat> predictions;

        for (float scale : scales) {
            cv::Size new_size(image.cols * scale, image.rows * scale);
            cv::Mat scaled;
            cv::resize(image, scaled, new_size);

            auto result = model->segment(scaled);
            cv::Mat pred;
            cv::resize(result.mask, pred, image.size());

            predictions.push_back(pred);
        }

        // 平均预测
        cv::Mat avg_pred = cv::Mat::zeros(predictions[0].size(), CV_32F);
        for (const auto& pred : predictions) {
            cv::Mat pred_float;
            pred.convertTo(pred_float, CV_32F);
            avg_pred += pred_float;
        }
        avg_pred /= static_cast<float>(predictions.size());

        cv::Mat result;
        avg_pred.convertTo(result, CV_8UC1);

        return result;
    }

private:
    static cv::Mat apply_augmentation(const cv::Mat& image,
                                     const std::string& aug_type) {
        if (aug_type == "flip") {
            cv::Mat flipped;
            cv::flip(image, flipped, 1);
            return flipped;
        } else if (aug_type == "rotate") {
            cv::Mat rotated;
            cv::Point2f center(image.cols / 2.0f, image.rows / 2.0f);
            cv::Mat rot_mat = cv::getRotationMatrix2D(center, 90, 1.0);
            cv::warpAffine(image, rotated, rot_mat, image.size());
            return rotated;
        }
        return image.clone();
    }

    static cv::Mat reverse_augmentation(const cv::Mat& mask,
                                       const std::string& aug_type) {
        if (aug_type == "flip") {
            cv::Mat flipped;
            cv::flip(mask, flipped, 1);
            return flipped;
        } else if (aug_type == "rotate") {
            cv::Mat rotated;
            cv::Point2f center(mask.cols / 2.0f, mask.rows / 2.0f);
            cv::Mat rot_mat = cv::getRotationMatrix2D(center, -90, 1.0);
            cv::warpAffine(mask, rotated, rot_mat, mask.size());
            return rotated;
        }
        return mask.clone();
    }
};

/**
 * @brief 评估工具
 */
class Evaluation {
public:
    /**
     * @brief 计算混淆矩阵
     */
    static cv::Mat compute_confusion_matrix(const cv::Mat& pred,
                                           const cv::Mat& gt,
                                           int num_classes) {
        cv::Mat confusion = cv::Mat::zeros(num_classes, num_classes, CV_32S);

        for (int i = 0; i < pred.rows; ++i) {
            for (int j = 0; j < pred.cols; ++j) {
                int pred_class = pred.at<uchar>(i, j);
                int gt_class = gt.at<uchar>(i, j);

                if (pred_class < num_classes && gt_class < num_classes) {
                    confusion.at<int>(gt_class, pred_class)++;
                }
            }
        }

        return confusion;
    }

    /**
     * @brief 从混淆矩阵计算指标
     */
    struct Metrics {
        float accuracy;
        float precision;
        float recall;
        float f1_score;
        float iou;
        std::vector<float> class_iou;
    };

    static Metrics compute_metrics(const cv::Mat& confusion_matrix) {
        Metrics metrics;
        int num_classes = confusion_matrix.rows;

        // 总体准确率
        int total = 0;
        int correct = 0;
        for (int i = 0; i < num_classes; ++i) {
            for (int j = 0; j < num_classes; ++j) {
                int count = confusion_matrix.at<int>(i, j);
                total += count;
                if (i == j) {
                    correct += count;
                }
            }
        }
        metrics.accuracy = total > 0 ? static_cast<float>(correct) / total : 0.0f;

        // 每类IoU
        metrics.class_iou.resize(num_classes);
        float total_iou = 0.0f;
        int valid_classes = 0;

        for (int c = 0; c < num_classes; ++c) {
            int tp = confusion_matrix.at<int>(c, c);
            int fp = 0, fn = 0;

            for (int i = 0; i < num_classes; ++i) {
                if (i != c) {
                    fp += confusion_matrix.at<int>(i, c);
                    fn += confusion_matrix.at<int>(c, i);
                }
            }

            int union_count = tp + fp + fn;
            if (union_count > 0) {
                metrics.class_iou[c] = static_cast<float>(tp) / union_count;
                total_iou += metrics.class_iou[c];
                valid_classes++;
            } else {
                metrics.class_iou[c] = 0.0f;
            }
        }

        metrics.iou = valid_classes > 0 ? total_iou / valid_classes : 0.0f;

        return metrics;
    }

    /**
     * @brief 批量评估
     */
    static Metrics evaluate_batch(
        SegmentationBase* model,
        const std::vector<cv::Mat>& images,
        const std::vector<cv::Mat>& ground_truths,
        int num_classes) {

        cv::Mat total_confusion = cv::Mat::zeros(num_classes, num_classes, CV_32S);

        for (size_t i = 0; i < images.size(); ++i) {
            auto result = model->segment(images[i]);
            cv::Mat confusion = compute_confusion_matrix(
                result.semantic_map, ground_truths[i], num_classes);
            total_confusion += confusion;
        }

        return compute_metrics(total_confusion);
    }
};

} // namespace utils
} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_UTILS_HPP
