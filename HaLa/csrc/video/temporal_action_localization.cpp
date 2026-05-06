#include "temporal_action_localization.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <sstream>

namespace hala {
namespace video {

// StructuredSegmentNetworks实现
StructuredSegmentNetworks::StructuredSegmentNetworks()
    : num_classes_(20),
      temporal_scales_({16, 32, 64, 128}),
      score_threshold_(0.5f) {}

StructuredSegmentNetworks::~StructuredSegmentNetworks() {}

StructuredSegmentNetworks::TemporalPyramidPooling
StructuredSegmentNetworks::extract_structured_features(
    const std::vector<std::vector<float>>& segment_features,
    int start_idx,
    int end_idx) {

    TemporalPyramidPooling tpp;

    if (start_idx >= end_idx || segment_features.empty()) {
        return tpp;
    }

    int duration = end_idx - start_idx;
    int starting_len = duration / 5;
    int ending_len = duration / 5;

    // 起始特征
    for (int i = start_idx; i < start_idx + starting_len && i < end_idx; ++i) {
        if (i < static_cast<int>(segment_features.size())) {
            if (tpp.starting_features.empty()) {
                tpp.starting_features = segment_features[i];
            } else {
                for (size_t j = 0; j < segment_features[i].size() &&
                     j < tpp.starting_features.size(); ++j) {
                    tpp.starting_features[j] += segment_features[i][j];
                }
            }
        }
    }

    // 过程特征
    for (int i = start_idx + starting_len; i < end_idx - ending_len; ++i) {
        if (i >= 0 && i < static_cast<int>(segment_features.size())) {
            if (tpp.course_features.empty()) {
                tpp.course_features = segment_features[i];
            } else {
                for (size_t j = 0; j < segment_features[i].size() &&
                     j < tpp.course_features.size(); ++j) {
                    tpp.course_features[j] += segment_features[i][j];
                }
            }
        }
    }

    // 结束特征
    for (int i = end_idx - ending_len; i < end_idx; ++i) {
        if (i >= 0 && i < static_cast<int>(segment_features.size())) {
            if (tpp.ending_features.empty()) {
                tpp.ending_features = segment_features[i];
            } else {
                for (size_t j = 0; j < segment_features[i].size() &&
                     j < tpp.ending_features.size(); ++j) {
                    tpp.ending_features[j] += segment_features[i][j];
                }
            }
        }
    }

    return tpp;
}

std::vector<ActionSegment> StructuredSegmentNetworks::generate_proposals(
    int video_length,
    const std::vector<int>& temporal_scales) {

    std::vector<ActionSegment> proposals;

    for (int scale : temporal_scales) {
        for (int start = 0; start + scale <= video_length; start += scale / 2) {
            ActionSegment segment;
            segment.start_frame = start;
            segment.end_frame = start + scale;
            segment.confidence = 0.0f;
            proposals.push_back(segment);
        }
    }

    return proposals;
}

void StructuredSegmentNetworks::score_proposals(
    std::vector<ActionSegment>& proposals,
    const std::vector<std::vector<float>>& features) {

    for (auto& proposal : proposals) {
        auto tpp = extract_structured_features(
            features, proposal.start_frame, proposal.end_frame);

        // 简化的评分
        float score = 0.0f;
        for (float val : tpp.starting_features) score += std::abs(val);
        for (float val : tpp.course_features) score += std::abs(val);
        for (float val : tpp.ending_features) score += std::abs(val);

        proposal.confidence = score / (tpp.starting_features.size() +
                                      tpp.course_features.size() +
                                      tpp.ending_features.size() + 1e-6f);
    }
}

TemporalActionLocalizationResult StructuredSegmentNetworks::localize(
    const std::vector<cv::Mat>& frames,
    const std::vector<std::vector<float>>& features) {

    TemporalActionLocalizationResult result;
    result.video_length = frames.size();

    // 生成提案
    auto proposals = generate_proposals(frames.size(), temporal_scales_);

    // 评分
    score_proposals(proposals, features);

    // 筛选
    for (const auto& proposal : proposals) {
        if (proposal.confidence > score_threshold_) {
            result.segments.push_back(proposal);
        }
    }

    return result;
}

// BoundarySensitiveNetwork实现
BoundarySensitiveNetwork::BoundarySensitiveNetwork()
    : temporal_dim_(100),
      start_threshold_(0.5f),
      end_threshold_(0.5f),
      confidence_threshold_(0.5f) {}

BoundarySensitiveNetwork::~BoundarySensitiveNetwork() {}

BoundarySensitiveNetwork::BoundaryMatchingResult
BoundarySensitiveNetwork::boundary_matching(
    const std::vector<std::vector<float>>& features) {

    BoundaryMatchingResult result;
    int T = features.size();

    result.start_probs.resize(T, 0.0f);
    result.end_probs.resize(T, 0.0f);
    result.confidence_map = cv::Mat::zeros(T, T, CV_32F);

    // 简化的边界概率计算
    for (int i = 0; i < T; ++i) {
        float sum = 0.0f;
        for (float val : features[i]) {
            sum += std::abs(val);
        }
        result.start_probs[i] = sum / (features[i].size() + 1e-6f);
        result.end_probs[i] = sum / (features[i].size() + 1e-6f);
    }

    // 置信度图
    for (int i = 0; i < T; ++i) {
        for (int j = i; j < T; ++j) {
            float conf = (result.start_probs[i] + result.end_probs[j]) / 2.0f;
            result.confidence_map.at<float>(i, j) = conf;
        }
    }

    return result;
}

BoundarySensitiveNetwork::BoundaryEvaluationResult
BoundarySensitiveNetwork::boundary_evaluation(
    const std::vector<std::vector<float>>& features) {

    BoundaryEvaluationResult result;
    int T = features.size();

    result.start_scores.resize(T, 0.0f);
    result.end_scores.resize(T, 0.0f);

    // 简化的边界评估
    for (int i = 0; i < T; ++i) {
        float sum = 0.0f;
        for (float val : features[i]) {
            sum += val * val;
        }
        result.start_scores[i] = std::sqrt(sum);
        result.end_scores[i] = std::sqrt(sum);
    }

    return result;
}

std::vector<ActionSegment> BoundarySensitiveNetwork::generate_proposals(
    const BoundaryMatchingResult& bm_result,
    const BoundaryEvaluationResult& be_result) {

    std::vector<ActionSegment> proposals;
    int T = bm_result.start_probs.size();

    for (int i = 0; i < T; ++i) {
        if (bm_result.start_probs[i] > start_threshold_) {
            for (int j = i + 1; j < T; ++j) {
                if (bm_result.end_probs[j] > end_threshold_) {
                    float conf = bm_result.confidence_map.at<float>(i, j);
                    if (conf > confidence_threshold_) {
                        ActionSegment segment;
                        segment.start_frame = i;
                        segment.end_frame = j;
                        segment.confidence = conf;
                        proposals.push_back(segment);
                    }
                }
            }
        }
    }

    return proposals;
}

std::vector<ActionSegment> BoundarySensitiveNetwork::rank_proposals(
    const std::vector<ActionSegment>& proposals,
    int top_k) {

    std::vector<ActionSegment> ranked = proposals;

    std::partial_sort(ranked.begin(),
                     ranked.begin() + std::min(top_k, static_cast<int>(ranked.size())),
                     ranked.end(),
                     [](const ActionSegment& a, const ActionSegment& b) {
                         return a.confidence > b.confidence;
                     });

    if (ranked.size() > static_cast<size_t>(top_k)) {
        ranked.resize(top_k);
    }

    return ranked;
}

TemporalActionLocalizationResult BoundarySensitiveNetwork::localize(
    const std::vector<cv::Mat>& frames,
    const std::vector<std::vector<float>>& features) {

    TemporalActionLocalizationResult result;
    result.video_length = frames.size();

    // 边界匹配
    auto bm_result = boundary_matching(features);

    // 边界评估
    auto be_result = boundary_evaluation(features);

    // 生成提案
    auto proposals = generate_proposals(bm_result, be_result);

    // 排序
    result.segments = rank_proposals(proposals, 100);

    return result;
}

// BoundaryMatchingNetwork实现
BoundaryMatchingNetwork::BoundaryMatchingNetwork()
    : feature_dim_(256),
      temporal_scale_(100),
      max_duration_(100),
      nms_threshold_(0.7f) {}

BoundaryMatchingNetwork::~BoundaryMatchingNetwork() {}

float BoundaryMatchingNetwork::compute_temporal_iou(
    const ActionSegment& seg1,
    const ActionSegment& seg2) {

    int start = std::max(seg1.start_frame, seg2.start_frame);
    int end = std::min(seg1.end_frame, seg2.end_frame);

    int intersection = std::max(0, end - start);
    int union_len = (seg1.end_frame - seg1.start_frame) +
                    (seg2.end_frame - seg2.start_frame) - intersection;

    return union_len > 0 ? static_cast<float>(intersection) / union_len : 0.0f;
}

std::vector<std::vector<float>> BoundaryMatchingNetwork::base_module(
    const std::vector<std::vector<float>>& features) {

    // 简化的基础模块（实际应使用卷积层）
    return features;
}

BoundaryMatchingNetwork::TemporalEvaluationResult
BoundaryMatchingNetwork::temporal_evaluation_module(
    const std::vector<std::vector<float>>& base_features) {

    TemporalEvaluationResult result;
    int T = base_features.size();

    result.start_probs.resize(T, 0.0f);
    result.end_probs.resize(T, 0.0f);
    result.action_probs.resize(T, 0.0f);

    // 简化的TEM
    for (int i = 0; i < T; ++i) {
        float sum = 0.0f;
        for (float val : base_features[i]) {
            sum += std::abs(val);
        }
        float avg = sum / (base_features[i].size() + 1e-6f);

        result.start_probs[i] = avg;
        result.end_probs[i] = avg;
        result.action_probs[i] = avg;
    }

    return result;
}

BoundaryMatchingNetwork::ProposalEvaluationResult
BoundaryMatchingNetwork::proposal_evaluation_module(
    const std::vector<std::vector<float>>& base_features,
    const TemporalEvaluationResult& tem_result) {

    ProposalEvaluationResult result;
    int T = base_features.size();

    result.confidence_map = cv::Mat::zeros(T, T, CV_32F);

    // 生成置信度图
    for (int i = 0; i < T; ++i) {
        for (int j = i; j < T && j - i < max_duration_; ++j) {
            float conf = (tem_result.start_probs[i] + tem_result.end_probs[j]) / 2.0f;

            // 考虑动作概率
            float action_score = 0.0f;
            for (int k = i; k <= j; ++k) {
                action_score += tem_result.action_probs[k];
            }
            action_score /= (j - i + 1);

            result.confidence_map.at<float>(i, j) = conf * action_score;
        }
    }

    return result;
}

std::vector<ActionSegment> BoundaryMatchingNetwork::generate_proposals_from_tem(
    const TemporalEvaluationResult& tem_result,
    int max_duration) {

    std::vector<ActionSegment> proposals;
    int T = tem_result.start_probs.size();

    for (int i = 0; i < T; ++i) {
        for (int j = i + 1; j < T && j - i <= max_duration; ++j) {
            ActionSegment segment;
            segment.start_frame = i;
            segment.end_frame = j;
            segment.confidence = (tem_result.start_probs[i] + tem_result.end_probs[j]) / 2.0f;
            proposals.push_back(segment);
        }
    }

    return proposals;
}

std::vector<ActionSegment> BoundaryMatchingNetwork::soft_nms(
    const std::vector<ActionSegment>& proposals,
    float iou_threshold,
    float sigma) {

    std::vector<ActionSegment> sorted_proposals = proposals;

    // 按置信度排序
    std::sort(sorted_proposals.begin(), sorted_proposals.end(),
              [](const ActionSegment& a, const ActionSegment& b) {
                  return a.confidence > b.confidence;
              });

    std::vector<ActionSegment> result;

    for (size_t i = 0; i < sorted_proposals.size(); ++i) {
        ActionSegment seg = sorted_proposals[i];

        // Soft-NMS: 降低重叠提案的置信度
        for (size_t j = 0; j < result.size(); ++j) {
            float iou = compute_temporal_iou(seg, result[j]);
            if (iou > iou_threshold) {
                seg.confidence *= std::exp(-iou * iou / sigma);
            }
        }

        if (seg.confidence > 0.01f) {
            result.push_back(seg);
        }
    }

    return result;
}

TemporalActionLocalizationResult BoundaryMatchingNetwork::localize(
    const std::vector<cv::Mat>& frames,
    const std::vector<std::vector<float>>& features) {

    TemporalActionLocalizationResult result;
    result.video_length = frames.size();

    // 基础模块
    auto base_features = base_module(features);

    // TEM
    auto tem_result = temporal_evaluation_module(base_features);

    // PEM
    auto pem_result = proposal_evaluation_module(base_features, tem_result);

    // 生成提案
    auto proposals = generate_proposals_from_tem(tem_result, max_duration_);

    // Soft-NMS
    result.segments = soft_nms(proposals, nms_threshold_);

    return result;
}

// GaussianTemporalActionDetection实现
GaussianTemporalActionDetection::GaussianTemporalActionDetection()
    : temporal_scales_({1, 2, 4, 8, 16}),
      num_classes_(20) {}

GaussianTemporalActionDetection::~GaussianTemporalActionDetection() {}

std::vector<GaussianTemporalActionDetection::GaussianKernel>
GaussianTemporalActionDetection::model_action_boundaries(
    const std::vector<float>& boundary_probs) {

    std::vector<GaussianKernel> kernels;

    // 寻找局部最大值作为边界
    for (size_t i = 1; i < boundary_probs.size() - 1; ++i) {
        if (boundary_probs[i] > boundary_probs[i-1] &&
            boundary_probs[i] > boundary_probs[i+1] &&
            boundary_probs[i] > 0.5f) {

            GaussianKernel kernel;
            kernel.center = i;
            kernel.amplitude = boundary_probs[i];
            kernel.width = 2.0f;  // 固定宽度
            kernels.push_back(kernel);
        }
    }

    return kernels;
}

std::vector<std::vector<float>> GaussianTemporalActionDetection::extract_multiscale_features(
    const std::vector<std::vector<float>>& features,
    const std::vector<int>& scales) {

    std::vector<std::vector<float>> multiscale_features;

    for (int scale : scales) {
        for (size_t i = 0; i + scale <= features.size(); i += scale) {
            std::vector<float> pooled_feature;

            // 平均池化
            if (!features.empty()) {
                pooled_feature.resize(features[0].size(), 0.0f);
            }

            for (size_t j = i; j < i + scale && j < features.size(); ++j) {
                for (size_t k = 0; k < features[j].size() && k < pooled_feature.size(); ++k) {
                    pooled_feature[k] += features[j][k];
                }
            }

            for (float& val : pooled_feature) {
                val /= scale;
            }

            multiscale_features.push_back(pooled_feature);
        }
    }

    return multiscale_features;
}

TemporalActionLocalizationResult GaussianTemporalActionDetection::localize(
    const std::vector<cv::Mat>& frames,
    const std::vector<std::vector<float>>& features) {

    TemporalActionLocalizationResult result;
    result.video_length = frames.size();

    // 提取多尺度特征
    auto multiscale_features = extract_multiscale_features(features, temporal_scales_);

    // 简化的边界检测
    std::vector<float> boundary_probs(frames.size(), 0.0f);
    for (size_t i = 0; i < features.size(); ++i) {
        float sum = 0.0f;
        for (float val : features[i]) {
            sum += std::abs(val);
        }
        boundary_probs[i] = sum / (features[i].size() + 1e-6f);
    }

    // 高斯核建模
    auto kernels = model_action_boundaries(boundary_probs);

    // 生成动作片段
    for (size_t i = 0; i + 1 < kernels.size(); ++i) {
        ActionSegment segment;
        segment.start_frame = static_cast<int>(kernels[i].center);
        segment.end_frame = static_cast<int>(kernels[i+1].center);
        segment.confidence = (kernels[i].amplitude + kernels[i+1].amplitude) / 2.0f;
        result.segments.push_back(segment);
    }

    return result;
}

// AnchorFreeSingleShotDetector实现
AnchorFreeSingleShotDetector::AnchorFreeSingleShotDetector()
    : num_classes_(20), score_threshold_(0.5f) {}

AnchorFreeSingleShotDetector::~AnchorFreeSingleShotDetector() {}

std::vector<AnchorFreeSingleShotDetector::AnchorFreeDetection>
AnchorFreeSingleShotDetector::detect_actions(
    const std::vector<std::vector<float>>& features) {

    std::vector<AnchorFreeDetection> detections;

    // 简化的无锚点检测
    for (size_t i = 0; i < features.size(); ++i) {
        float sum = 0.0f;
        for (float val : features[i]) {
            sum += std::abs(val);
        }
        float score = sum / (features[i].size() + 1e-6f);

        if (score > score_threshold_) {
            AnchorFreeDetection det;
            det.center_frame = i;
            det.offset_start = -10.0f;  // 简化的偏移
            det.offset_end = 10.0f;
            det.confidence = score;
            det.class_id = 0;
            detections.push_back(det);
        }
    }

    return detections;
}

std::vector<ActionSegment> AnchorFreeSingleShotDetector::convert_to_segments(
    const std::vector<AnchorFreeDetection>& detections) {

    std::vector<ActionSegment> segments;

    for (const auto& det : detections) {
        ActionSegment segment;
        segment.start_frame = det.center_frame + static_cast<int>(det.offset_start);
        segment.end_frame = det.center_frame + static_cast<int>(det.offset_end);
        segment.class_id = det.class_id;
        segment.confidence = det.confidence;
        segments.push_back(segment);
    }

    return segments;
}

TemporalActionLocalizationResult AnchorFreeSingleShotDetector::localize(
    const std::vector<cv::Mat>& frames,
    const std::vector<std::vector<float>>& features) {

    TemporalActionLocalizationResult result;
    result.video_length = frames.size();

    auto detections = detect_actions(features);
    result.segments = convert_to_segments(detections);

    return result;
}

// TemporalActionLocalizationManager实现
TemporalActionLocalizationManager::TemporalActionLocalizationManager(ModelType model_type)
    : model_type_(model_type),
      confidence_threshold_(0.5f),
      nms_threshold_(0.7f) {
    initialize_model();
}

TemporalActionLocalizationManager::~TemporalActionLocalizationManager() {}

void TemporalActionLocalizationManager::initialize_model() {
    switch (model_type_) {
        case ModelType::SSN:
            ssn_ = std::make_unique<StructuredSegmentNetworks>();
            break;
        case ModelType::BSN:
            bsn_ = std::make_unique<BoundarySensitiveNetwork>();
            break;
        case ModelType::BMN:
            bmn_ = std::make_unique<BoundaryMatchingNetwork>();
            break;
        case ModelType::GTAD:
            gtad_ = std::make_unique<GaussianTemporalActionDetection>();
            break;
        case ModelType::AFSD:
            afsd_ = std::make_unique<AnchorFreeSingleShotDetector>();
            break;
    }
}

void TemporalActionLocalizationManager::set_model(ModelType model_type) {
    model_type_ = model_type;
    initialize_model();
}

void TemporalActionLocalizationManager::load_class_names(
    const std::vector<std::string>& class_names) {
    class_names_ = class_names;
}

std::vector<std::vector<float>> TemporalActionLocalizationManager::extract_video_features(
    const std::vector<cv::Mat>& frames) {

    std::vector<std::vector<float>> features;
    features.reserve(frames.size());

    // 简化的特征提取
    for (const auto& frame : frames) {
        std::vector<float> feature;
        cv::Mat resized;
        cv::resize(frame, resized, cv::Size(224, 224));

        cv::Scalar mean_val = cv::mean(resized);
        for (int i = 0; i < 3; ++i) {
            feature.push_back(mean_val[i]);
        }

        // 扩展到更大的特征维度
        feature.resize(256, 0.0f);
        features.push_back(feature);
    }

    return features;
}

std::vector<ActionSegment> TemporalActionLocalizationManager::post_process(
    const std::vector<ActionSegment>& segments) {

    std::vector<ActionSegment> filtered;

    // 过滤低置信度片段
    for (const auto& seg : segments) {
        if (seg.confidence >= confidence_threshold_) {
            filtered.push_back(seg);
        }
    }

    // 按置信度排序
    std::sort(filtered.begin(), filtered.end(),
              [](const ActionSegment& a, const ActionSegment& b) {
                  return a.confidence > b.confidence;
              });

    return filtered;
}

TemporalActionLocalizationResult TemporalActionLocalizationManager::localize(
    const std::vector<cv::Mat>& frames,
    float fps) {

    TemporalActionLocalizationResult result;

    // 提取特征
    auto features = extract_video_features(frames);

    // 使用选定的模型进行定位
    switch (model_type_) {
        case ModelType::SSN:
            if (ssn_) {
                result = ssn_->localize(frames, features);
            }
            break;
        case ModelType::BSN:
            if (bsn_) {
                result = bsn_->localize(frames, features);
            }
            break;
        case ModelType::BMN:
            if (bmn_) {
                result = bmn_->localize(frames, features);
            }
            break;
        case ModelType::GTAD:
            if (gtad_) {
                result = gtad_->localize(frames, features);
            }
            break;
        case ModelType::AFSD:
            if (afsd_) {
                result = afsd_->localize(frames, features);
            }
            break;
    }

    // 后处理
    result.segments = post_process(result.segments);

    // 添加时间信息
    for (auto& seg : result.segments) {
        seg.start_time = seg.start_frame / fps;
        seg.end_time = seg.end_frame / fps;

        if (seg.class_id < static_cast<int>(class_names_.size())) {
            seg.class_name = class_names_[seg.class_id];
        }
    }

    return result;
}

std::vector<TemporalActionLocalizationResult>
TemporalActionLocalizationManager::localize_batch(
    const std::vector<std::vector<cv::Mat>>& video_clips,
    float fps) {

    std::vector<TemporalActionLocalizationResult> results;
    results.reserve(video_clips.size());

    for (const auto& clip : video_clips) {
        results.push_back(localize(clip, fps));
    }

    return results;
}

std::vector<cv::Mat> TemporalActionLocalizationManager::visualize_results(
    const std::vector<cv::Mat>& frames,
    const TemporalActionLocalizationResult& result) {

    std::vector<cv::Mat> visualized;
    visualized.reserve(frames.size());

    for (size_t i = 0; i < frames.size(); ++i) {
        cv::Mat vis = frames[i].clone();

        // 检查该帧是否在某个动作片段中
        for (const auto& seg : result.segments) {
            if (static_cast<int>(i) >= seg.start_frame &&
                static_cast<int>(i) <= seg.end_frame) {

                // 绘制边框
                cv::rectangle(vis, cv::Point(10, 10),
                            cv::Point(vis.cols - 10, vis.rows - 10),
                            cv::Scalar(0, 255, 0), 3);

                // 添加文本
                std::string label = seg.class_name + " " +
                                   std::to_string(static_cast<int>(seg.confidence * 100)) + "%";
                cv::putText(vis, label, cv::Point(20, 40),
                           cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 0), 2);

                break;
            }
        }

        visualized.push_back(vis);
    }

    return visualized;
}

std::string TemporalActionLocalizationManager::export_results_json(
    const TemporalActionLocalizationResult& result,
    const std::string& video_name) {

    std::ostringstream json;
    json << "{\n";
    json << "  \"video_name\": \"" << video_name << "\",\n";
    json << "  \"video_length\": " << result.video_length << ",\n";
    json << "  \"segments\": [\n";

    for (size_t i = 0; i < result.segments.size(); ++i) {
        const auto& seg = result.segments[i];
        json << "    {\n";
        json << "      \"start_frame\": " << seg.start_frame << ",\n";
        json << "      \"end_frame\": " << seg.end_frame << ",\n";
        json << "      \"start_time\": " << seg.start_time << ",\n";
        json << "      \"end_time\": " << seg.end_time << ",\n";
        json << "      \"class_id\": " << seg.class_id << ",\n";
        json << "      \"class_name\": \"" << seg.class_name << "\",\n";
        json << "      \"confidence\": " << seg.confidence << "\n";
        json << "    }";
        if (i < result.segments.size() - 1) {
            json << ",";
        }
        json << "\n";
    }

    json << "  ]\n";
    json << "}\n";

    return json.str();
}

// VideoSummarization实现
VideoSummarization::VideoSummarization()
    : min_segment_length_(5.0f), max_segment_length_(30.0f)

VideoSummarization::~VideoSummarization() {}

std::vector<float> VideoSummarization::compute_frame_importance(
    const std::vector<cv::Mat>& frames) {

    std::vector<float> importance(frames.size(), 0.0f);

    // 基于运动和显著性计算重要性
    for (size_t i = 1; i < frames.size(); ++i) {
        cv::Mat diff;
        cv::absdiff(frames[i], frames[i-1], diff);
        cv::Scalar mean_diff = cv::mean(diff);

        float motion = (mean_diff[0] + mean_diff[1] + mean_diff[2]) / 3.0f;
        importance[i] = motion;
    }

    // 归一化
    float max_importance = *std::max_element(importance.begin(), importance.end());
    if (max_importance > 0) {
        for (float& val : importance) {
            val /= max_importance;
        }
    }

    return importance;
}

cv::Mat VideoSummarization::compute_frame_similarity(
    const std::vector<std::vector<float>>& features) {

    int N = features.size();
    cv::Mat similarity = cv::Mat::zeros(N, N, CV_32F);

    for (int i = 0; i < N; ++i) {
        for (int j = i; j < N; ++j) {
            float dot_product = 0.0f;
            float norm_i = 0.0f;
            float norm_j = 0.0f;

            for (size_t k = 0; k < features[i].size() && k < features[j].size(); ++k) {
                dot_product += features[i][k] * features[j][k];
                norm_i += features[i][k] * features[i][k];
                norm_j += features[j][k] * features[j][k];
            }

            float sim = dot_product / (std::sqrt(norm_i * norm_j) + 1e-6f);
            similarity.at<float>(i, j) = sim;
            similarity.at<float>(j, i) = sim;
        }
    }

    return similarity;
}

VideoSummarization::SummaryResult VideoSummarization::importance_based_summary(
    const std::vector<cv::Mat>& frames,
    const std::vector<float>& importance_scores,
    float target_ratio) {

    SummaryResult result;

    int target_frames = static_cast<int>(frames.size() * target_ratio);

    // 选择重要性最高的帧
    std::vector<std::pair<int, float>> frame_scores;
    for (size_t i = 0; i < importance_scores.size(); ++i) {
        frame_scores.emplace_back(i, importance_scores[i]);
    }

    std::partial_sort(frame_scores.begin(),
                     frame_scores.begin() + std::min(target_frames,
                                                     static_cast<int>(frame_scores.size())),
                     frame_scores.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });

    for (int i = 0; i < target_frames && i < static_cast<int>(frame_scores.size()); ++i) {
        result.selected_frames.push_back(frame_scores[i].first);
    }

    // 排序选中的帧
    std::sort(result.selected_frames.begin(), result.selected_frames.end());

    // 计算总重要性
    result.importance_score = 0.0f;
    for (int idx : result.selected_frames) {
        result.importance_score += importance_scores[idx];
    }

    return result;
}

VideoSummarization::SummaryResult VideoSummarization::diversity_based_summary(
    const std::vector<cv::Mat>& frames,
    const std::vector<std::vector<float>>& features,
    float target_ratio) {

    SummaryResult result;

    int target_frames = static_cast<int>(frames.size() * target_ratio);

    // 计算相似度矩阵
    cv::Mat similarity = compute_frame_similarity(features);

    // 贪心选择多样性最大的帧
    std::vector<bool> selected(frames.size(), false);
    result.selected_frames.push_back(0);  // 选择第一帧
    selected[0] = true;

    for (int i = 1; i < target_frames; ++i) {
        float max_diversity = -1.0f;
        int best_frame = -1;

        for (size_t j = 0; j < frames.size(); ++j) {
            if (!selected[j]) {
                // 计算与已选帧的平均相似度
                float avg_similarity = 0.0f;
                for (int sel_idx : result.selected_frames) {
                    avg_similarity += similarity.at<float>(j, sel_idx);
                }
                avg_similarity /= result.selected_frames.size();

                float diversity = 1.0f - avg_similarity;
                if (diversity > max_diversity) {
                    max_diversity = diversity;
                    best_frame = j;
                }
            }
        }

        if (best_frame >= 0) {
            result.selected_frames.push_back(best_frame);
            selected[best_frame] = true;
        }
    }

    // 排序
    std::sort(result.selected_frames.begin(), result.selected_frames.end());

    result.importance_score = max_diversity;

    return result;
}

VideoSummarization::SummaryResult VideoSummarization::generate_summary(
    const std::vector<cv::Mat>& frames,
    float target_ratio) {

    // 计算帧重要性
    auto importance_scores = compute_frame_importance(frames);

    // 基于重要性生成摘要
    return importance_based_summary(frames, importance_scores, target_ratio);
}

} // namespace video
} // namespace hala
