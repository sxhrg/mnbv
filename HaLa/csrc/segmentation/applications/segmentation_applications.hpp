#ifndef HALA_SEGMENTATION_APPLICATIONS_HPP
#define HALA_SEGMENTATION_APPLICATIONS_HPP

#include "../segmentation_base.hpp"
#include "../semantic/deeplab.hpp"
#include "../instance/mask_rcnn.hpp"
#include "../panoptic/panoptic_segmentation.hpp"
#include <opencv2/dnn.hpp>

namespace hala {
namespace segmentation {
namespace applications {

/**
 * @brief 自动驾驶场景分割
 */
class AutonomousDrivingSegmentation {
public:
    struct DrivingConfig {
        std::vector<std::string> class_names;
        bool enable_lane_detection;
        bool enable_drivable_area;
        bool enable_traffic_sign;

        DrivingConfig()
            : class_names({"road", "sidewalk", "building", "wall", "fence",
                          "pole", "traffic_light", "traffic_sign", "vegetation",
                          "terrain", "sky", "person", "rider", "car", "truck",
                          "bus", "train", "motorcycle", "bicycle"}),
              enable_lane_detection(true),
              enable_drivable_area(true),
              enable_traffic_sign(true) {}
    };

    AutonomousDrivingSegmentation(const DrivingConfig& config = DrivingConfig())
        : config_(config) {
        // 初始化分割模型
        semantic_model_ = std::make_unique<semantic::DeepLab>();
        instance_model_ = std::make_unique<instance::MaskRCNN>();
    }

    /**
     * @brief 执行场景理解
     */
    struct SceneUnderstanding {
        SegmentationResult semantic_seg;
        SegmentationResult instance_seg;
        cv::Mat drivable_area;
        std::vector<cv::Vec4f> lane_lines;
        std::vector<cv::Rect> traffic_signs;
        std::vector<cv::Rect> vehicles;
        std::vector<cv::Rect> pedestrians;
    };

    SceneUnderstanding analyze_scene(const cv::Mat& image) {
        SceneUnderstanding result;

        // 1. 语义分割
        result.semantic_seg = semantic_model_->segment(image);

        // 2. 实例分割
        result.instance_seg = instance_model_->segment(image);

        // 3. 可行驶区域检测
        if (config_.enable_drivable_area) {
            result.drivable_area = extract_drivable_area(result.semantic_seg);
        }

        // 4. 车道线检测
        if (config_.enable_lane_detection) {
            result.lane_lines = detect_lane_lines(image, result.drivable_area);
        }

        // 5. 提取关键对象
        extract_key_objects(result);

        return result;
    }

    /**
     * @brief 计算自由空间
     */
    cv::Mat compute_free_space(const SceneUnderstanding& scene) {
        cv::Mat free_space = scene.drivable_area.clone();

        // 移除车辆和行人占据的区域
        for (const auto& bbox : scene.vehicles) {
            free_space(bbox).setTo(0);
        }
        for (const auto& bbox : scene.pedestrians) {
            free_space(bbox).setTo(0);
        }

        return free_space;
    }

    /**
     * @brief 路径规划辅助
     */
    std::vector<cv::Point> suggest_path(const SceneUnderstanding& scene,
                                       const cv::Point& target) {
        cv::Mat free_space = compute_free_space(scene);

        // 使用A*或其他路径规划算法
        std::vector<cv::Point> path;

        // 简化实现
        return path;
    }

private:
    DrivingConfig config_;
    std::unique_ptr<semantic::DeepLab> semantic_model_;
    std::unique_ptr<instance::MaskRCNN> instance_model_;

    /**
     * @brief 提取可行驶区域
     */
    cv::Mat extract_drivable_area(const SegmentationResult& seg) {
        cv::Mat drivable = cv::Mat::zeros(seg.semantic_map.size(), CV_8UC1);

        // 道路类别
        std::vector<int> road_classes = {0, 1};  // road, sidewalk

        for (int c : road_classes) {
            if (c < static_cast<int>(seg.class_masks.size())) {
                cv::bitwise_or(drivable, seg.class_masks[c], drivable);
            }
        }

        return drivable;
    }

    /**
     * @brief 检测车道线
     */
    std::vector<cv::Vec4f> detect_lane_lines(const cv::Mat& image,
                                            const cv::Mat& drivable_area) {
        std::vector<cv::Vec4f> lines;

        // 1. 边缘检测
        cv::Mat gray, edges;
        cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
        cv::Canny(gray, edges, 50, 150);

        // 2. 只在可行驶区域内检测
        cv::bitwise_and(edges, drivable_area, edges);

        // 3. 霍夫变换检测直线
        cv::HoughLinesP(edges, lines, 1, CV_PI / 180, 50, 50, 10);

        // 4. 过滤和分组车道线
        lines = filter_lane_lines(lines);

        return lines;
    }

    /**
     * @brief 过滤车道线
     */
    std::vector<cv::Vec4f> filter_lane_lines(const std::vector<cv::Vec4f>& lines) {
        std::vector<cv::Vec4f> filtered;

        for (const auto& line : lines) {
            float dx = line[2] - line[0];
            float dy = line[3] - line[1];
            float angle = std::atan2(dy, dx) * 180.0f / CV_PI;

            // 过滤接近垂直的线
            if (std::abs(angle) > 30 && std::abs(angle) < 150) {
                filtered.push_back(line);
            }
        }

        return filtered;
    }

    /**
     * @brief 提取关键对象
     */
    void extract_key_objects(SceneUnderstanding& scene) {
        // 从实例分割结果中提取车辆、行人等
        for (size_t i = 0; i < scene.instance_seg.class_ids.size(); ++i) {
            int class_id = scene.instance_seg.class_ids[i];

            // 车辆类别: car, truck, bus, train, motorcycle, bicycle
            if (class_id >= 13 && class_id <= 18) {
                scene.vehicles.push_back(scene.instance_seg.bboxes[i]);
            }
            // 行人类别: person, rider
            else if (class_id == 11 || class_id == 12) {
                scene.pedestrians.push_back(scene.instance_seg.bboxes[i]);
            }
            // 交通标志
            else if (class_id == 7) {
                scene.traffic_signs.push_back(scene.instance_seg.bboxes[i]);
            }
        }
    }
};

/**
 * @brief 医学影像分割应用
 */
class MedicalImageSegmentation {
public:
    enum ModalityType {
        CT,
        MRI,
        XRAY,
        ULTRASOUND,
        PATHOLOGY
    };

    struct MedicalConfig {
        ModalityType modality;
        std::string organ;            // 器官类型
        bool multi_organ;             // 多器官分割
        bool tumor_detection;         // 肿瘤检测
        bool vessel_segmentation;     // 血管分割

        MedicalConfig()
            : modality(CT), organ("liver"), multi_organ(false),
              tumor_detection(true), vessel_segmentation(false) {}
    };

    MedicalImageSegmentation(const MedicalConfig& config = MedicalConfig())
        : config_(config) {}

    /**
     * @brief 医学影像分析结果
     */
    struct MedicalAnalysis {
        SegmentationResult organ_seg;
        SegmentationResult tumor_seg;
        SegmentationResult vessel_seg;
        std::vector<float> volumes;       // 体积测量
        std::vector<cv::Point3f> centroids;  // 质心
        std::map<std::string, float> measurements;  // 其他测量
    };

    MedicalAnalysis analyze_medical_image(const cv::Mat& image) {
        MedicalAnalysis result;

        // 1. 器官分割
        result.organ_seg = segment_organ(image);

        // 2. 肿瘤检测
        if (config_.tumor_detection) {
            result.tumor_seg = detect_tumor(image, result.organ_seg);
        }

        // 3. 血管分割
        if (config_.vessel_segmentation) {
            result.vessel_seg = segment_vessels(image);
        }

        // 4. 测量
        compute_measurements(result);

        return result;
    }

    /**
     * @brief 计算体积
     */
    float compute_volume(const cv::Mat& mask, const cv::Vec3f& spacing) {
        int voxel_count = cv::countNonZero(mask);
        float voxel_volume = spacing[0] * spacing[1] * spacing[2];
        return voxel_count * voxel_volume;
    }

private:
    MedicalConfig config_;

    SegmentationResult segment_organ(const cv::Mat& image) {
        // 使用专门的器官分割模型
        return SegmentationResult();
    }

    SegmentationResult detect_tumor(const cv::Mat& image,
                                   const SegmentationResult& organ_seg) {
        // 在器官区域内检测肿瘤
        return SegmentationResult();
    }

    SegmentationResult segment_vessels(const cv::Mat& image) {
        // 血管分割
        return SegmentationResult();
    }

    void compute_measurements(MedicalAnalysis& result) {
        // 计算各种医学测量指标
    }
};

/**
 * @brief 遥感图像分割
 */
class RemoteSensingSegmentation {
public:
    struct RemoteSensingConfig {
        std::vector<std::string> land_cover_classes;
        bool change_detection;
        bool building_extraction;
        bool road_extraction;

        RemoteSensingConfig()
            : land_cover_classes({"water", "forest", "grassland", "cropland",
                                 "urban", "barren"}),
              change_detection(false),
              building_extraction(true),
              road_extraction(true) {}
    };

    RemoteSensingSegmentation(const RemoteSensingConfig& config =
                             RemoteSensingConfig())
        : config_(config) {}

    /**
     * @brief 遥感分析结果
     */
    struct RemoteSensingAnalysis {
        SegmentationResult land_cover;
        cv::Mat building_mask;
        cv::Mat road_mask;
        std::map<std::string, float> area_statistics;
    };

    RemoteSensingAnalysis analyze_remote_sensing(const cv::Mat& image) {
        RemoteSensingAnalysis result;

        // 1. 土地覆盖分类
        result.land_cover = classify_land_cover(image);

        // 2. 建筑物提取
        if (config_.building_extraction) {
            result.building_mask = extract_buildings(image);
        }

        // 3. 道路提取
        if (config_.road_extraction) {
            result.road_mask = extract_roads(image);
        }

        // 4. 统计分析
        compute_area_statistics(result);

        return result;
    }

    /**
     * @brief 变化检测
     */
    cv::Mat detect_changes(const cv::Mat& image1, const cv::Mat& image2) {
        auto seg1 = classify_land_cover(image1);
        auto seg2 = classify_land_cover(image2);

        cv::Mat changes;
        cv::compare(seg1.semantic_map, seg2.semantic_map, changes, cv::CMP_NE);

        return changes;
    }

private:
    RemoteSensingConfig config_;

    SegmentationResult classify_land_cover(const cv::Mat& image) {
        // 土地覆盖分类
        return SegmentationResult();
    }

    cv::Mat extract_buildings(const cv::Mat& image) {
        // 建筑物提取
        return cv::Mat();
    }

    cv::Mat extract_roads(const cv::Mat& image) {
        // 道路提取
        return cv::Mat();
    }

    void compute_area_statistics(RemoteSensingAnalysis& result) {
        // 计算各类别面积统计
    }
};

/**
 * @brief 视频分割
 */
class VideoSegmentation {
public:
    struct VideoSegConfig {
        bool temporal_consistency;    // 时间一致性
        bool object_tracking;         // 对象跟踪
        int propagation_frames;       // 传播帧数

        VideoSegConfig()
            : temporal_consistency(true), object_tracking(true),
              propagation_frames(5) {}
    };

    VideoSegmentation(const VideoSegConfig& config = VideoSegConfig())
        : config_(config) {}

    /**
     * @brief 处理视频帧序列
     */
    std::vector<SegmentationResult> segment_video(
        const std::vector<cv::Mat>& frames) {
        std::vector<SegmentationResult> results;

        if (frames.empty()) {
            return results;
        }

        // 第一帧：完整分割
        SegmentationResult first_result = segment_first_frame(frames[0]);
        results.push_back(first_result);

        // 后续帧：传播和细化
        for (size_t i = 1; i < frames.size(); ++i) {
            SegmentationResult result = propagate_and_refine(
                frames[i], results.back(), frames[i - 1]);
            results.push_back(result);
        }

        // 时间一致性后处理
        if (config_.temporal_consistency) {
            results = enforce_temporal_consistency(results);
        }

        return results;
    }

    /**
     * @brief 交互式视频对象分割
     */
    std::vector<SegmentationResult> interactive_segment(
        const std::vector<cv::Mat>& frames,
        const cv::Mat& first_frame_mask) {
        std::vector<SegmentationResult> results;

        // 使用第一帧的掩码作为初始化
        SegmentationResult first_result;
        first_result.mask = first_frame_mask;
        results.push_back(first_result);

        // 传播到后续帧
        for (size_t i = 1; i < frames.size(); ++i) {
            SegmentationResult result = propagate_mask(
                frames[i], results.back().mask, frames[i - 1]);
            results.push_back(result);
        }

        return results;
    }

private:
    VideoSegConfig config_;

    SegmentationResult segment_first_frame(const cv::Mat& frame) {
        // 使用完整的分割模型
        return SegmentationResult();
    }

    SegmentationResult propagate_and_refine(const cv::Mat& current_frame,
                                           const SegmentationResult& prev_result,
                                           const cv::Mat& prev_frame) {
        // 使用光流或特征匹配传播掩码
        // 然后使用轻量级模型细化
        return SegmentationResult();
    }

    SegmentationResult propagate_mask(const cv::Mat& current_frame,
                                     const cv::Mat& prev_mask,
                                     const cv::Mat& prev_frame) {
        SegmentationResult result;

        // 计算光流
        cv::Mat flow;
        cv::calcOpticalFlowFarneback(prev_frame, current_frame, flow,
                                     0.5, 3, 15, 3, 5, 1.2, 0);

        // 使用光流变形掩码
        result.mask = warp_mask(prev_mask, flow);

        return result;
    }

    cv::Mat warp_mask(const cv::Mat& mask, const cv::Mat& flow) {
        cv::Mat warped = cv::Mat::zeros(mask.size(), mask.type());

        for (int i = 0; i < mask.rows; ++i) {
            for (int j = 0; j < mask.cols; ++j) {
                cv::Point2f flow_vec = flow.at<cv::Point2f>(i, j);
                int new_i = i + static_cast<int>(flow_vec.y);
                int new_j = j + static_cast<int>(flow_vec.x);

                if (new_i >= 0 && new_i < mask.rows &&
                    new_j >= 0 && new_j < mask.cols) {
                    warped.at<uchar>(new_i, new_j) = mask.at<uchar>(i, j);
                }
            }
        }

        return warped;
    }

    std::vector<SegmentationResult> enforce_temporal_consistency(
        const std::vector<SegmentationResult>& results) {
        // 使用时间滤波或CRF确保时间一致性
        return results;
    }
};

} // namespace applications
} // namespace segmentation
} // namespace hala

#endif // HALA_SEGMENTATION_APPLICATIONS_HPP
