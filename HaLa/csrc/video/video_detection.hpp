#pragma once

#include <vector>
#include <memory>
#include <string>
#include <opencv2/opencv.hpp>

namespace hala {
namespace video {

// 边界框
struct BBox {
    float x, y, width, height;
    float confidence;
    int class_id;
    std::string class_name;
};

// 时空管道（Tube）
struct Tube {
    std::vector<BBox> boxes;  // 每帧的边界框
    int start_frame;
    int end_frame;
    float confidence;
    int class_id;
    std::string class_name;
};

// 视频目标检测结果
struct VideoDetectionResult {
    std::vector<std::vector<BBox>> frame_detections;  // 每帧的检测结果
    std::vector<Tube> tubes;                          // 时空管道
};

// Tube Proposal生成器
class TubeProposalGenerator {
public:
    TubeProposalGenerator();
    ~TubeProposalGenerator();

    // 生成Tube Proposals
    std::vector<Tube> generate_proposals(
        const std::vector<cv::Mat>& frames,
        int max_proposals = 2000
    );

    // 从帧级检测生成Tubes
    std::vector<Tube> link_detections(
        const std::vector<std::vector<BBox>>& frame_detections,
        float iou_threshold = 0.5
    );

    // 基于光流的Tube生成
    std::vector<Tube> generate_flow_based_tubes(
        const std::vector<cv::Mat>& frames,
        const std::vector<cv::Mat>& optical_flows
    );

    // Tube NMS（非极大值抑制）
    std::vector<Tube> tube_nms(
        const std::vector<Tube>& tubes,
        float iou_threshold = 0.3
    );

private:
    float compute_tube_iou(const Tube& tube1, const Tube& tube2);
    float compute_bbox_iou(const BBox& box1, const BBox& box2);
};

// T-CNN（Temporal Convolutional Neural Network）
class TCNN {
public:
    TCNN();
    ~TCNN();

    // 视频目标检测
    VideoDetectionResult detect(const std::vector<cv::Mat>& frames);

    // 时间卷积
    std::vector<float> temporal_conv(
        const std::vector<std::vector<float>>& frame_features,
        int kernel_size = 3
    );

    // 时间池化
    std::vector<float> temporal_pooling(
        const std::vector<std::vector<float>>& frame_features,
        int pool_size = 2
    );

    // Tube评分
    float score_tube(const Tube& tube, const std::vector<cv::Mat>& frames);

private:
    std::unique_ptr<TubeProposalGenerator> proposal_generator_;
    int temporal_kernel_size_;
    int temporal_stride_;
};

// Flow-guided Feature Aggregation
class FlowGuidedFeatureAggregation {
public:
    FlowGuidedFeatureAggregation();
    ~FlowGuidedFeatureAggregation();

    // 光流引导的特征聚合
    cv::Mat aggregate_features(
        const std::vector<cv::Mat>& frames,
        const std::vector<cv::Mat>& optical_flows,
        int reference_frame_idx
    );

    // 特征传播
    cv::Mat propagate_features(
        const cv::Mat& source_features,
        const cv::Mat& optical_flow
    );

    // 双向特征聚合
    cv::Mat bidirectional_aggregation(
        const std::vector<cv::Mat>& frames,
        const std::vector<cv::Mat>& forward_flows,
        const std::vector<cv::Mat>& backward_flows,
        int reference_frame_idx
    );

    // 自适应权重计算
    cv::Mat compute_adaptive_weights(
        const cv::Mat& optical_flow,
        const cv::Mat& features
    );

private:
    int aggregation_range_;  // 聚合范围（前后帧数）
    float flow_threshold_;   // 光流阈值
};

// 视频目标检测器
class VideoObjectDetector {
public:
    enum class DetectorType {
        TUBE_PROPOSAL,
        TCNN,
        FLOW_GUIDED
    };

    VideoObjectDetector(DetectorType type = DetectorType::FLOW_GUIDED);
    ~VideoObjectDetector();

    // 检测视频中的目标
    VideoDetectionResult detect(const std::vector<cv::Mat>& frames);

    // 批量检测
    std::vector<VideoDetectionResult> detect_batch(
        const std::vector<std::vector<cv::Mat>>& video_clips
    );

    // 设置检测器类型
    void set_detector_type(DetectorType type);

    // 加载类别名称
    void load_class_names(const std::vector<std::string>& class_names);

    // 设置置信度阈值
    void set_confidence_threshold(float threshold) { confidence_threshold_ = threshold; }

    // 设置NMS阈值
    void set_nms_threshold(float threshold) { nms_threshold_ = threshold; }

    // 可视化检测结果
    std::vector<cv::Mat> visualize_detections(
        const std::vector<cv::Mat>& frames,
        const VideoDetectionResult& result
    );

private:
    DetectorType detector_type_;
    std::vector<std::string> class_names_;
    float confidence_threshold_;
    float nms_threshold_;

    std::unique_ptr<TubeProposalGenerator> tube_proposal_;
    std::unique_ptr<TCNN> tcnn_;
    std::unique_ptr<FlowGuidedFeatureAggregation> flow_guided_;

    void initialize_detector();

    // 帧级目标检测（使用标准检测器）
    std::vector<BBox> detect_frame(const cv::Mat& frame);
};

// 视频实例分割
class VideoInstanceSegmentation {
public:
    VideoInstanceSegmentation();
    ~VideoInstanceSegmentation();

    // 分割结果
    struct SegmentationResult {
        std::vector<cv::Mat> masks;  // 每帧的分割掩码
        std::vector<BBox> boxes;
        std::vector<int> instance_ids;  // 实例ID（跨帧跟踪）
    };

    // 视频实例分割
    std::vector<SegmentationResult> segment(const std::vector<cv::Mat>& frames);

    // 实例跟踪
    std::vector<int> track_instances(
        const std::vector<SegmentationResult>& frame_results
    );

    // 掩码传播
    cv::Mat propagate_mask(
        const cv::Mat& source_mask,
        const cv::Mat& optical_flow
    );

private:
    int max_instances_;
    float mask_threshold_;
};

// 多目标跟踪（MOT）
class MultiObjectTracker {
public:
    MultiObjectTracker();
    ~MultiObjectTracker();

    // 跟踪轨迹
    struct Track {
        int track_id;
        std::vector<BBox> boxes;
        std::vector<int> frame_ids;
        bool is_active;
        float confidence;
    };

    // 跟踪目标
    std::vector<Track> track(const VideoDetectionResult& detections);

    // 更新跟踪
    void update(const std::vector<BBox>& detections, int frame_id);

    // 获取活跃轨迹
    std::vector<Track> get_active_tracks() const;

    // 数据关联（匈牙利算法）
    std::vector<std::pair<int, int>> associate(
        const std::vector<Track>& tracks,
        const std::vector<BBox>& detections
    );

private:
    std::vector<Track> tracks_;
    int next_track_id_;
    int max_age_;  // 轨迹最大存活时间
    float iou_threshold_;

    float compute_iou(const BBox& box1, const BBox& box2);
};

} // namespace video
} // namespace hala
