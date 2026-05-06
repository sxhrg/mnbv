#pragma once

#include <vector>
#include <memory>
#include <string>
#include <opencv2/opencv.hpp>
#include "optical_flow.hpp"
#include "action_recognition.hpp"
#include "video_detection.hpp"
#include "temporal_action_localization.hpp"

namespace hala {
namespace video {

// 视频处理管道
class VideoPipeline {
public:
    VideoPipeline();
    ~VideoPipeline();

    // 加载视频
    bool load_video(const std::string& video_path);

    // 读取所有帧
    std::vector<cv::Mat> read_all_frames();

    // 读取指定范围的帧
    std::vector<cv::Mat> read_frames(int start_frame, int end_frame);

    // 获取视频信息
    int get_frame_count() const { return frame_count_; }
    double get_fps() const { return fps_; }
    int get_width() const { return width_; }
    int get_height() const { return height_; }

    // 保存视频
    bool save_video(const std::string& output_path,
                   const std::vector<cv::Mat>& frames,
                   double fps = 25.0);

private:
    cv::VideoCapture capture_;
    int frame_count_;
    double fps_;
    int width_;
    int height_;
};

// 视频理解系统
class VideoUnderstandingSystem {
public:
    VideoUnderstandingSystem();
    ~VideoUnderstandingSystem();

    // 完整的视频分析
    struct VideoAnalysisResult {
        // 动作识别
        ActionRecognitionResult action_recognition;

        // 目标检测
        VideoDetectionResult object_detection;

        // 时序动作定位
        TemporalActionLocalizationResult temporal_localization;

        // 光流分析
        std::vector<OpticalFlowResult> optical_flows;

        // 视频摘要
        std::vector<int> key_frames;

        // 元数据
        int total_frames;
        double duration;
        double fps;
    };

    // 分析视频
    VideoAnalysisResult analyze_video(const std::string& video_path);

    // 分析视频片段
    VideoAnalysisResult analyze_clip(const std::vector<cv::Mat>& frames, double fps = 25.0);

    // 配置系统
    void set_action_recognition_model(ActionRecognitionManager::ModelType model);
    void set_detection_model(VideoObjectDetector::DetectorType model);
    void set_localization_model(TemporalActionLocalizationManager::ModelType model);

    // 加载类别名称
    void load_action_classes(const std::vector<std::string>& class_names);
    void load_object_classes(const std::vector<std::string>& class_names);

    // 启用/禁用模块
    void enable_action_recognition(bool enable) { enable_action_recognition_ = enable; }
    void enable_object_detection(bool enable) { enable_object_detection_ = enable; }
    void enable_temporal_localization(bool enable) { enable_temporal_localization_ = enable; }
    void enable_optical_flow(bool enable) { enable_optical_flow_ = enable; }
    void enable_summarization(bool enable) { enable_summarization_ = enable; }

    // 可视化结果
    std::vector<cv::Mat> visualize_results(
        const std::vector<cv::Mat>& frames,
        const VideoAnalysisResult& result
    );

    // 导出结果
    std::string export_results_json(
        const VideoAnalysisResult& result,
        const std::string& video_name
    );

private:
    std::unique_ptr<VideoPipeline> pipeline_;
    std::unique_ptr<OpticalFlowComputer> flow_computer_;
    std::unique_ptr<ActionRecognitionManager> action_recognizer_;
    std::unique_ptr<VideoObjectDetector> object_detector_;
    std::unique_ptr<TemporalActionLocalizationManager> temporal_localizer_;
    std::unique_ptr<VideoSummarization> summarizer_;

    bool enable_action_recognition_;
    bool enable_object_detection_;
    bool enable_temporal_localization_;
    bool enable_optical_flow_;
    bool enable_summarization_;
};

// 视频数据增强
class VideoAugmentation {
public:
    VideoAugmentation();
    ~VideoAugmentation();

    // 时间增强
    std::vector<cv::Mat> temporal_crop(const std::vector<cv::Mat>& frames,
                                       int start_idx, int length);
    std::vector<cv::Mat> temporal_sampling(const std::vector<cv::Mat>& frames,
                                          int target_frames);
    std::vector<cv::Mat> temporal_jitter(const std::vector<cv::Mat>& frames,
                                        float jitter_ratio = 0.1f);

    // 空间增强
    std::vector<cv::Mat> spatial_crop(const std::vector<cv::Mat>& frames,
                                     int x, int y, int width, int height);
    std::vector<cv::Mat> random_crop(const std::vector<cv::Mat>& frames,
                                    int crop_width, int crop_height);
    std::vector<cv::Mat> center_crop(const std::vector<cv::Mat>& frames,
                                    int crop_width, int crop_height);
    std::vector<cv::Mat> resize(const std::vector<cv::Mat>& frames,
                               int width, int height);

    // 颜色增强
    std::vector<cv::Mat> color_jitter(const std::vector<cv::Mat>& frames,
                                     float brightness = 0.2f,
                                     float contrast = 0.2f,
                                     float saturation = 0.2f);
    std::vector<cv::Mat> normalize(const std::vector<cv::Mat>& frames,
                                  const cv::Scalar& mean,
                                  const cv::Scalar& std);

    // 几何变换
    std::vector<cv::Mat> horizontal_flip(const std::vector<cv::Mat>& frames);
    std::vector<cv::Mat> rotate(const std::vector<cv::Mat>& frames, float angle);

    // 组合增强
    std::vector<cv::Mat> random_augment(const std::vector<cv::Mat>& frames);

private:
    std::mt19937 rng_;
};

// 视频特征提取器
class VideoFeatureExtractor {
public:
    VideoFeatureExtractor();
    ~VideoFeatureExtractor();

    // 提取帧级特征
    std::vector<std::vector<float>> extract_frame_features(
        const std::vector<cv::Mat>& frames
    );

    // 提取时空特征
    std::vector<float> extract_spatiotemporal_features(
        const std::vector<cv::Mat>& frames
    );

    // 提取运动特征
    std::vector<float> extract_motion_features(
        const std::vector<OpticalFlowResult>& flows
    );

    // 提取外观特征
    std::vector<float> extract_appearance_features(
        const cv::Mat& frame
    );

    // 特征融合
    std::vector<float> fuse_features(
        const std::vector<std::vector<float>>& feature_list,
        const std::vector<float>& weights = {}
    );

private:
    int feature_dim_;
};

// 视频质量评估
class VideoQualityAssessment {
public:
    VideoQualityAssessment();
    ~VideoQualityAssessment();

    // 质量指标
    struct QualityMetrics {
        float sharpness;        // 清晰度
        float brightness;       // 亮度
        float contrast;         // 对比度
        float colorfulness;     // 色彩丰富度
        float motion_smoothness; // 运动平滑度
        float overall_quality;  // 总体质量
    };

    // 评估视频质量
    QualityMetrics assess_quality(const std::vector<cv::Mat>& frames);

    // 评估单帧质量
    QualityMetrics assess_frame_quality(const cv::Mat& frame);

    // 检测模糊帧
    std::vector<int> detect_blurry_frames(const std::vector<cv::Mat>& frames,
                                         float threshold = 100.0f);

    // 检测过曝/欠曝帧
    std::vector<int> detect_exposure_issues(const std::vector<cv::Mat>& frames);

private:
    float compute_sharpness(const cv::Mat& frame);
    float compute_brightness(const cv::Mat& frame);
    float compute_contrast(const cv::Mat& frame);
    float compute_colorfulness(const cv::Mat& frame);
};

// 视频稳定化
class VideoStabilization {
public:
    VideoStabilization();
    ~VideoStabilization();

    // 稳定视频
    std::vector<cv::Mat> stabilize(const std::vector<cv::Mat>& frames);

    // 估计相机运动
    std::vector<cv::Mat> estimate_camera_motion(const std::vector<cv::Mat>& frames);

    // 平滑轨迹
    std::vector<cv::Mat> smooth_trajectory(const std::vector<cv::Mat>& transforms);

    // 应用稳定变换
    std::vector<cv::Mat> apply_stabilization(
        const std::vector<cv::Mat>& frames,
        const std::vector<cv::Mat>& transforms
    );

private:
    int smoothing_radius_;
};

} // namespace video
} // namespace hala
