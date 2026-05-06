#pragma once

#include <vector>
#include <memory>
#include <string>
#include <opencv2/opencv.hpp>

namespace hala {
namespace video {

// 动作片段
struct ActionSegment {
    int start_frame;
    int end_frame;
    float start_time;      // 秒
    float end_time;        // 秒
    int class_id;
    std::string class_name;
    float confidence;
};

// 时序动作定位结果
struct TemporalActionLocalizationResult {
    std::vector<ActionSegment> segments;
    std::vector<float> frame_scores;  // 每帧的动作得分
    int video_length;
};

// SSN（Structured Segment Networks）
class StructuredSegmentNetworks {
public:
    StructuredSegmentNetworks();
    ~StructuredSegmentNetworks();

    // 时序动作定位
    TemporalActionLocalizationResult localize(
        const std::vector<cv::Mat>& frames,
        const std::vector<std::vector<float>>& features
    );

    // 结构化时序金字塔池化
    struct TemporalPyramidPooling {
        std::vector<float> starting_features;   // 起始特征
        std::vector<float> course_features;     // 过程特征
        std::vector<float> ending_features;     // 结束特征
    };

    TemporalPyramidPooling extract_structured_features(
        const std::vector<std::vector<float>>& segment_features,
        int start_idx,
        int end_idx
    );

    // 提案生成
    std::vector<ActionSegment> generate_proposals(
        int video_length,
        const std::vector<int>& temporal_scales
    );

    // 提案评分
    void score_proposals(
        std::vector<ActionSegment>& proposals,
        const std::vector<std::vector<float>>& features
    );

private:
    int num_classes_;
    std::vector<int> temporal_scales_;
    float score_threshold_;
};

// BSN（Boundary Sensitive Network）
class BoundarySensitiveNetwork {
public:
    BoundarySensitiveNetwork();
    ~BoundarySensitiveNetwork();

    // 时序动作定位
    TemporalActionLocalizationResult localize(
        const std::vector<cv::Mat>& frames,
        const std::vector<std::vector<float>>& features
    );

    // 边界匹配（BM）模块
    struct BoundaryMatchingResult {
        std::vector<float> start_probs;    // 起始概率
        std::vector<float> end_probs;      // 结束概率
        cv::Mat confidence_map;            // 置信度图 (start x end)
    };

    BoundaryMatchingResult boundary_matching(
        const std::vector<std::vector<float>>& features
    );

    // 边界评估（BE）模块
    struct BoundaryEvaluationResult {
        std::vector<float> start_scores;
        std::vector<float> end_scores;
    };

    BoundaryEvaluationResult boundary_evaluation(
        const std::vector<std::vector<float>>& features
    );

    // 提案生成
    std::vector<ActionSegment> generate_proposals(
        const BoundaryMatchingResult& bm_result,
        const BoundaryEvaluationResult& be_result
    );

    // 提案排序和筛选
    std::vector<ActionSegment> rank_proposals(
        const std::vector<ActionSegment>& proposals,
        int top_k = 100
    );

private:
    int temporal_dim_;
    float start_threshold_;
    float end_threshold_;
    float confidence_threshold_;
};

// BMN（Boundary Matching Network）
class BoundaryMatchingNetwork {
public:
    BoundaryMatchingNetwork();
    ~BoundaryMatchingNetwork();

    // 时序动作定位
    TemporalActionLocalizationResult localize(
        const std::vector<cv::Mat>& frames,
        const std::vector<std::vector<float>>& features
    );

    // 基础模块（Base Module）
    std::vector<std::vector<float>> base_module(
        const std::vector<std::vector<float>>& features
    );

    // 时序评估模块（TEM）
    struct TemporalEvaluationResult {
        std::vector<float> start_probs;
        std::vector<float> end_probs;
        std::vector<float> action_probs;  // 动作概率
    };

    TemporalEvaluationResult temporal_evaluation_module(
        const std::vector<std::vector<float>>& base_features
    );

    // 提案评估模块（PEM）
    struct ProposalEvaluationResult {
        cv::Mat confidence_map;  // 2D置信度图
        std::vector<ActionSegment> proposals;
    };

    ProposalEvaluationResult proposal_evaluation_module(
        const std::vector<std::vector<float>>& base_features,
        const TemporalEvaluationResult& tem_result
    );

    // 提案生成
    std::vector<ActionSegment> generate_proposals_from_tem(
        const TemporalEvaluationResult& tem_result,
        int max_duration = 100
    );

    // Soft-NMS
    std::vector<ActionSegment> soft_nms(
        const std::vector<ActionSegment>& proposals,
        float iou_threshold = 0.7f,
        float sigma = 0.5f
    );

private:
    int feature_dim_;
    int temporal_scale_;
    int max_duration_;
    float nms_threshold_;

    float compute_temporal_iou(const ActionSegment& seg1, const ActionSegment& seg2);
};

// G-TAD（Gaussian Temporal Action Detection）
class GaussianTemporalActionDetection {
public:
    GaussianTemporalActionDetection();
    ~GaussianTemporalActionDetection();

    // 时序动作定位
    TemporalActionLocalizationResult localize(
        const std::vector<cv::Mat>& frames,
        const std::vector<std::vector<float>>& features
    );

    // 高斯核建模
    struct GaussianKernel {
        float center;
        float width;
        float amplitude;
    };

    std::vector<GaussianKernel> model_action_boundaries(
        const std::vector<float>& boundary_probs
    );

    // 多尺度时序特征
    std::vector<std::vector<float>> extract_multiscale_features(
        const std::vector<std::vector<float>>& features,
        const std::vector<int>& scales
    );

private:
    std::vector<int> temporal_scales_;
    int num_classes_;
};

// AFSD（Anchor-Free Single-shot Detector）
class AnchorFreeSingleShotDetector {
public:
    AnchorFreeSingleShotDetector();
    ~AnchorFreeSingleShotDetector();

    // 时序动作定位
    TemporalActionLocalizationResult localize(
        const std::vector<cv::Mat>& frames,
        const std::vector<std::vector<float>>& features
    );

    // 无锚点检测
    struct AnchorFreeDetection {
        int center_frame;
        float offset_start;  // 相对中心的偏移
        float offset_end;
        int class_id;
        float confidence;
    };

    std::vector<AnchorFreeDetection> detect_actions(
        const std::vector<std::vector<float>>& features
    );

    // 转换为动作片段
    std::vector<ActionSegment> convert_to_segments(
        const std::vector<AnchorFreeDetection>& detections
    );

private:
    int num_classes_;
    float score_threshold_;
};

// 时序动作定位管理器
class TemporalActionLocalizationManager {
public:
    enum class ModelType {
        SSN,
        BSN,
        BMN,
        GTAD,
        AFSD
    };

    TemporalActionLocalizationManager(ModelType model_type = ModelType::BMN);
    ~TemporalActionLocalizationManager();

    // 时序动作定位
    TemporalActionLocalizationResult localize(
        const std::vector<cv::Mat>& frames,
        float fps = 25.0f
    );

    // 批量定位
    std::vector<TemporalActionLocalizationResult> localize_batch(
        const std::vector<std::vector<cv::Mat>>& video_clips,
        float fps = 25.0f
    );

    // 设置模型
    void set_model(ModelType model_type);

    // 加载类别名称
    void load_class_names(const std::vector<std::string>& class_names);

    // 设置参数
    void set_confidence_threshold(float threshold) { confidence_threshold_ = threshold; }
    void set_nms_threshold(float threshold) { nms_threshold_ = threshold; }

    // 提取视频特征
    std::vector<std::vector<float>> extract_video_features(
        const std::vector<cv::Mat>& frames
    );

    // 可视化结果
    std::vector<cv::Mat> visualize_results(
        const std::vector<cv::Mat>& frames,
        const TemporalActionLocalizationResult& result
    );

    // 导出结果（JSON格式）
    std::string export_results_json(
        const TemporalActionLocalizationResult& result,
        const std::string& video_name
    );

private:
    ModelType model_type_;
    std::vector<std::string> class_names_;
    float confidence_threshold_;
    float nms_threshold_;

    std::unique_ptr<StructuredSegmentNetworks> ssn_;
    std::unique_ptr<BoundarySensitiveNetwork> bsn_;
    std::unique_ptr<BoundaryMatchingNetwork> bmn_;
    std::unique_ptr<GaussianTemporalActionDetection> gtad_;
    std::unique_ptr<AnchorFreeSingleShotDetector> afsd_;

    void initialize_model();

    // 后处理
    std::vector<ActionSegment> post_process(
        const std::vector<ActionSegment>& segments
    );
};

// 视频摘要生成器
class VideoSummarization {
public:
    VideoSummarization();
    ~VideoSummarization();

    // 生成视频摘要
    struct SummaryResult {
        std::vector<int> selected_frames;      // 选中的关键帧
        std::vector<ActionSegment> key_segments;  // 关键片段
        float importance_score;
    };

    SummaryResult generate_summary(
        const std::vector<cv::Mat>& frames,
        float target_ratio = 0.15f  // 摘要占原视频的比例
    );

    // 基于重要性的摘要
    SummaryResult importance_based_summary(
        const std::vector<cv::Mat>& frames,
        const std::vector<float>& importance_scores,
        float target_ratio
    );

    // 基于多样性的摘要
    SummaryResult diversity_based_summary(
        const std::vector<cv::Mat>& frames,
        const std::vector<std::vector<float>>& features,
        float target_ratio
    );

    // 计算帧重要性
    std::vector<float> compute_frame_importance(
        const std::vector<cv::Mat>& frames
    );

    // 计算帧间相似度
    cv::Mat compute_frame_similarity(
        const std::vector<std::vector<float>>& features
    );

private:
    float min_segment_length_;
    float max_segment_length_;
};

} // namespace video
} // namespace hala
