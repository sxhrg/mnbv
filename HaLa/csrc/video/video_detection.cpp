#include "video_detection.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace hala {
namespace video {

// TubeProposalGenerator实现
TubeProposalGenerator::TubeProposalGenerator() {}

TubeProposalGenerator::~TubeProposalGenerator() {}

float TubeProposalGenerator::compute_bbox_iou(const BBox& box1, const BBox& box2) {
    float x1 = std::max(box1.x, box2.x);
    float y1 = std::max(box1.y, box2.y);
    float x2 = std::min(box1.x + box1.width, box2.x + box2.width);
    float y2 = std::min(box1.y + box1.height, box2.y + box2.height);

    float intersection = std::max(0.0f, x2 - x1) * std::max(0.0f, y2 - y1);
    float area1 = box1.width * box1.height;
    float area2 = box2.width * box2.height;
    float union_area = area1 + area2 - intersection;

    return union_area > 0 ? intersection / union_area : 0.0f;
}

float TubeProposalGenerator::compute_tube_iou(const Tube& tube1, const Tube& tube2) {
    int start = std::max(tube1.start_frame, tube2.start_frame);
    int end = std::min(tube1.end_frame, tube2.end_frame);

    if (start > end) {
        return 0.0f;
    }

    float total_iou = 0.0f;
    int overlap_frames = 0;

    for (int frame = start; frame <= end; ++frame) {
        int idx1 = frame - tube1.start_frame;
        int idx2 = frame - tube2.start_frame;

        if (idx1 >= 0 && idx1 < static_cast<int>(tube1.boxes.size()) &&
            idx2 >= 0 && idx2 < static_cast<int>(tube2.boxes.size())) {
            total_iou += compute_bbox_iou(tube1.boxes[idx1], tube2.boxes[idx2]);
            overlap_frames++;
        }
    }

    return overlap_frames > 0 ? total_iou / overlap_frames : 0.0f;
}

std::vector<Tube> TubeProposalGenerator::link_detections(
    const std::vector<std::vector<BBox>>& frame_detections,
    float iou_threshold) {

    std::vector<Tube> tubes;

    if (frame_detections.empty()) {
        return tubes;
    }

    // 初始化第一帧的tubes
    for (const auto& box : frame_detections[0]) {
        Tube tube;
        tube.boxes.push_back(box);
        tube.start_frame = 0;
        tube.end_frame = 0;
        tube.class_id = box.class_id;
        tube.confidence = box.confidence;
        tubes.push_back(tube);
    }

    // 逐帧链接检测
    for (size_t frame_idx = 1; frame_idx < frame_detections.size(); ++frame_idx) {
        const auto& current_detections = frame_detections[frame_idx];
        std::vector<bool> matched(current_detections.size(), false);

        // 尝试扩展现有tubes
        for (auto& tube : tubes) {
            if (tube.end_frame == static_cast<int>(frame_idx) - 1) {
                float max_iou = 0.0f;
                int best_match = -1;

                const BBox& last_box = tube.boxes.back();

                for (size_t det_idx = 0; det_idx < current_detections.size(); ++det_idx) {
                    if (!matched[det_idx] &&
                        current_detections[det_idx].class_id == tube.class_id) {
                        float iou = compute_bbox_iou(last_box, current_detections[det_idx]);
                        if (iou > max_iou && iou > iou_threshold) {
                            max_iou = iou;
                            best_match = det_idx;
                        }
                    }
                }

                if (best_match >= 0) {
                    tube.boxes.push_back(current_detections[best_match]);
                    tube.end_frame = frame_idx;
                    tube.confidence = (tube.confidence + current_detections[best_match].confidence) / 2.0f;
                    matched[best_match] = true;
                }
            }
        }

        // 为未匹配的检测创建新tubes
        for (size_t det_idx = 0; det_idx < current_detections.size(); ++det_idx) {
            if (!matched[det_idx]) {
                Tube tube;
                tube.boxes.push_back(current_detections[det_idx]);
                tube.start_frame = frame_idx;
                tube.end_frame = frame_idx;
                tube.class_id = current_detections[det_idx].class_id;
                tube.confidence = current_detections[det_idx].confidence;
                tubes.push_back(tube);
            }
        }
    }

    return tubes;
}

std::vector<Tube> TubeProposalGenerator::tube_nms(
    const std::vector<Tube>& tubes,
    float iou_threshold) {

    std::vector<Tube> sorted_tubes = tubes;

    // 按置信度排序
    std::sort(sorted_tubes.begin(), sorted_tubes.end(),
              [](const Tube& a, const Tube& b) { return a.confidence > b.confidence; });

    std::vector<bool> suppressed(sorted_tubes.size(), false);
    std::vector<Tube> result;

    for (size_t i = 0; i < sorted_tubes.size(); ++i) {
        if (suppressed[i]) continue;

        result.push_back(sorted_tubes[i]);

        for (size_t j = i + 1; j < sorted_tubes.size(); ++j) {
            if (!suppressed[j]) {
                float iou = compute_tube_iou(sorted_tubes[i], sorted_tubes[j]);
                if (iou > iou_threshold) {
                    suppressed[j] = true;
                }
            }
        }
    }

    return result;
}

std::vector<Tube> TubeProposalGenerator::generate_proposals(
    const std::vector<cv::Mat>& frames,
    int max_proposals) {

    std::vector<Tube> proposals;

    // 简化实现：使用滑动窗口生成proposals
    int window_sizes[] = {8, 16, 32};

    for (int window_size : window_sizes) {
        for (size_t start = 0; start + window_size <= frames.size(); start += window_size / 2) {
            Tube tube;
            tube.start_frame = start;
            tube.end_frame = start + window_size - 1;
            tube.confidence = 0.5f;

            // 为每帧生成边界框
            for (size_t i = start; i < start + window_size && i < frames.size(); ++i) {
                BBox box;
                box.x = frames[i].cols * 0.2f;
                box.y = frames[i].rows * 0.2f;
                box.width = frames[i].cols * 0.6f;
                box.height = frames[i].rows * 0.6f;
                box.confidence = 0.5f;
                tube.boxes.push_back(box);
            }

            proposals.push_back(tube);

            if (static_cast<int>(proposals.size()) >= max_proposals) {
                return proposals;
            }
        }
    }

    return proposals;
}

std::vector<Tube> TubeProposalGenerator::generate_flow_based_tubes(
    const std::vector<cv::Mat>& frames,
    const std::vector<cv::Mat>& optical_flows) {

    std::vector<Tube> tubes;

    // 简化实现：基于光流幅度生成tubes
    // 实际实现需要更复杂的光流分析

    return tubes;
}

// TCNN实现
TCNN::TCNN() : temporal_kernel_size_(3), temporal_stride_(1) {
    proposal_generator_ = std::make_unique<TubeProposalGenerator>();
}

TCNN::~TCNN() {}

std::vector<float> TCNN::temporal_conv(
    const std::vector<std::vector<float>>& frame_features,
    int kernel_size) {

    std::vector<float> result;

    if (frame_features.empty()) {
        return result;
    }

    int feature_dim = frame_features[0].size();
    result.resize(feature_dim, 0.0f);

    // 简化的时间卷积
    for (const auto& features : frame_features) {
        for (size_t i = 0; i < features.size() && i < result.size(); ++i) {
            result[i] += features[i];
        }
    }

    // 归一化
    float scale = 1.0f / frame_features.size();
    for (float& val : result) {
        val *= scale;
    }

    return result;
}

std::vector<float> TCNN::temporal_pooling(
    const std::vector<std::vector<float>>& frame_features,
    int pool_size) {

    std::vector<float> result;

    if (frame_features.empty()) {
        return result;
    }

    int feature_dim = frame_features[0].size();
    result.resize(feature_dim, std::numeric_limits<float>::lowest());

    // 最大池化
    for (const auto& features : frame_features) {
        for (size_t i = 0; i < features.size() && i < result.size(); ++i) {
            result[i] = std::max(result[i], features[i]);
        }
    }

    return result;
}

float TCNN::score_tube(const Tube& tube, const std::vector<cv::Mat>& frames) {
    // 简化的tube评分
    return tube.confidence;
}

VideoDetectionResult TCNN::detect(const std::vector<cv::Mat>& frames) {
    VideoDetectionResult result;

    // 生成tube proposals
    auto proposals = proposal_generator_->generate_proposals(frames);

    // 评分和筛选
    for (auto& tube : proposals) {
        tube.confidence = score_tube(tube, frames);
    }

    // NMS
    result.tubes = proposal_generator_->tube_nms(proposals, 0.3f);

    return result;
}

// FlowGuidedFeatureAggregation实现
FlowGuidedFeatureAggregation::FlowGuidedFeatureAggregation()
    : aggregation_range_(5), flow_threshold_(1.0f) {}

FlowGuidedFeatureAggregation::~FlowGuidedFeatureAggregation() {}

cv::Mat FlowGuidedFeatureAggregation::propagate_features(
    const cv::Mat& source_features,
    const cv::Mat& optical_flow) {

    cv::Mat propagated = cv::Mat::zeros(source_features.size(), source_features.type());

    // 使用光流传播特征
    for (int y = 0; y < source_features.rows; ++y) {
        for (int x = 0; x < source_features.cols; ++x) {
            cv::Vec2f flow = optical_flow.at<cv::Vec2f>(y, x);
            int new_x = static_cast<int>(x + flow[0]);
            int new_y = static_cast<int>(y + flow[1]);

            if (new_x >= 0 && new_x < source_features.cols &&
                new_y >= 0 && new_y < source_features.rows) {
                propagated.at<float>(new_y, new_x) = source_features.at<float>(y, x);
            }
        }
    }

    return propagated;
}

cv::Mat FlowGuidedFeatureAggregation::compute_adaptive_weights(
    const cv::Mat& optical_flow,
    const cv::Mat& features) {

    cv::Mat weights = cv::Mat::ones(optical_flow.size(), CV_32F);

    // 根据光流幅度计算权重
    for (int y = 0; y < optical_flow.rows; ++y) {
        for (int x = 0; x < optical_flow.cols; ++x) {
            cv::Vec2f flow = optical_flow.at<cv::Vec2f>(y, x);
            float magnitude = std::sqrt(flow[0] * flow[0] + flow[1] * flow[1]);

            // 光流越大，权重越小
            weights.at<float>(y, x) = std::exp(-magnitude / flow_threshold_);
        }
    }

    return weights;
}

cv::Mat FlowGuidedFeatureAggregation::aggregate_features(
    const std::vector<cv::Mat>& frames,
    const std::vector<cv::Mat>& optical_flows,
    int reference_frame_idx) {

    if (frames.empty() || reference_frame_idx >= static_cast<int>(frames.size())) {
        return cv::Mat();
    }

    cv::Mat aggregated = frames[reference_frame_idx].clone();
    aggregated.convertTo(aggregated, CV_32F);

    int start = std::max(0, reference_frame_idx - aggregation_range_);
    int end = std::min(static_cast<int>(frames.size()) - 1,
                      reference_frame_idx + aggregation_range_);

    // 向前聚合
    for (int i = reference_frame_idx - 1; i >= start; --i) {
        if (i >= 0 && i < static_cast<int>(optical_flows.size())) {
            cv::Mat propagated = propagate_features(aggregated, optical_flows[i]);
            cv::Mat weights = compute_adaptive_weights(optical_flows[i], aggregated);

            // 加权融合
            cv::multiply(aggregated, weights, aggregated);
            cv::multiply(propagated, 1.0 - weights, propagated);
            aggregated += propagated;
        }
    }

    // 向后聚合
    for (int i = reference_frame_idx + 1; i <= end; ++i) {
        if (i - 1 >= 0 && i - 1 < static_cast<int>(optical_flows.size())) {
            cv::Mat propagated = propagate_features(aggregated, optical_flows[i - 1]);
            cv::Mat weights = compute_adaptive_weights(optical_flows[i - 1], aggregated);

            cv::multiply(aggregated, weights, aggregated);
            cv::multiply(propagated, 1.0 - weights, propagated);
            aggregated += propagated;
        }
    }

    return aggregated;
}

cv::Mat FlowGuidedFeatureAggregation::bidirectional_aggregation(
    const std::vector<cv::Mat>& frames,
    const std::vector<cv::Mat>& forward_flows,
    const std::vector<cv::Mat>& backward_flows,
    int reference_frame_idx) {

    cv::Mat forward_agg = aggregate_features(frames, forward_flows, reference_frame_idx);
    cv::Mat backward_agg = aggregate_features(frames, backward_flows, reference_frame_idx);

    // 融合双向聚合结果
    cv::Mat result;
    cv::addWeighted(forward_agg, 0.5, backward_agg, 0.5, 0, result);

    return result;
}

// VideoObjectDetector实现
VideoObjectDetector::VideoObjectDetector(DetectorType type)
    : detector_type_(type),
      confidence_threshold_(0.5f),
      nms_threshold_(0.3f) {
    initialize_detector();
}

VideoObjectDetector::~VideoObjectDetector() {}

void VideoObjectDetector::initialize_detector() {
    switch (detector_type_) {
        case DetectorType::TUBE_PROPOSAL:
            tube_proposal_ = std::make_unique<TubeProposalGenerator>();
            break;
        case DetectorType::TCNN:
            tcnn_ = std::make_unique<TCNN>();
            break;
        case DetectorType::FLOW_GUIDED:
            flow_guided_ = std::make_unique<FlowGuidedFeatureAggregation>();
            break;
    }
}

void VideoObjectDetector::set_detector_type(DetectorType type) {
    detector_type_ = type;
    initialize_detector();
}

void VideoObjectDetector::load_class_names(const std::vector<std::string>& class_names) {
    class_names_ = class_names;
}

std::vector<BBox> VideoObjectDetector::detect_frame(const cv::Mat& frame) {
    std::vector<BBox> detections;

    // 简化的帧级检测（实际应使用YOLO、Faster R-CNN等）
    BBox box;
    box.x = frame.cols * 0.3f;
    box.y = frame.rows * 0.3f;
    box.width = frame.cols * 0.4f;
    box.height = frame.rows * 0.4f;
    box.confidence = 0.8f;
    box.class_id = 0;

    detections.push_back(box);

    return detections;
}

VideoDetectionResult VideoObjectDetector::detect(const std::vector<cv::Mat>& frames) {
    VideoDetectionResult result;

    // 帧级检测
    result.frame_detections.reserve(frames.size());
    for (const auto& frame : frames) {
        auto detections = detect_frame(frame);
        result.frame_detections.push_back(detections);
    }

    // 生成tubes
    switch (detector_type_) {
        case DetectorType::TUBE_PROPOSAL:
            if (tube_proposal_) {
                result.tubes = tube_proposal_->link_detections(
                    result.frame_detections, 0.5f);
                result.tubes = tube_proposal_->tube_nms(result.tubes, nms_threshold_);
            }
            break;
        case DetectorType::TCNN:
            if (tcnn_) {
                result = tcnn_->detect(frames);
            }
            break;
        case DetectorType::FLOW_GUIDED:
            if (flow_guided_ && tube_proposal_) {
                result.tubes = tube_proposal_->link_detections(
                    result.frame_detections, 0.5f);
            }
            break;
    }

    // 添加类别名称
    for (auto& tube : result.tubes) {
        if (tube.class_id < static_cast<int>(class_names_.size())) {
            tube.class_name = class_names_[tube.class_id];
        }
    }

    return result;
}

std::vector<VideoDetectionResult> VideoObjectDetector::detect_batch(
    const std::vector<std::vector<cv::Mat>>& video_clips) {

    std::vector<VideoDetectionResult> results;
    results.reserve(video_clips.size());

    for (const auto& clip : video_clips) {
        results.push_back(detect(clip));
    }

    return results;
}

std::vector<cv::Mat> VideoObjectDetector::visualize_detections(
    const std::vector<cv::Mat>& frames,
    const VideoDetectionResult& result) {

    std::vector<cv::Mat> visualized;
    visualized.reserve(frames.size());

    for (size_t i = 0; i < frames.size(); ++i) {
        cv::Mat vis = frames[i].clone();

        // 绘制该帧的检测结果
        if (i < result.frame_detections.size()) {
            for (const auto& box : result.frame_detections[i]) {
                cv::Rect rect(box.x, box.y, box.width, box.height);
                cv::rectangle(vis, rect, cv::Scalar(0, 255, 0), 2);

                std::string label = box.class_name + " " +
                                   std::to_string(static_cast<int>(box.confidence * 100)) + "%";
                cv::putText(vis, label, cv::Point(box.x, box.y - 5),
                           cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 2);
            }
        }

        visualized.push_back(vis);
    }

    return visualized;
}

// VideoInstanceSegmentation实现
VideoInstanceSegmentation::VideoInstanceSegmentation()
    : max_instances_(100), mask_threshold_(0.5f) {}

VideoInstanceSegmentation::~VideoInstanceSegmentation() {}

std::vector<VideoInstanceSegmentation::SegmentationResult>
VideoInstanceSegmentation::segment(const std::vector<cv::Mat>& frames) {

    std::vector<SegmentationResult> results;
    results.reserve(frames.size());

    for (const auto& frame : frames) {
        SegmentationResult result;

        // 简化的分割实现
        cv::Mat mask = cv::Mat::zeros(frame.size(), CV_8U);
        cv::circle(mask, cv::Point(frame.cols / 2, frame.rows / 2),
                  std::min(frame.cols, frame.rows) / 4, cv::Scalar(255), -1);

        result.masks.push_back(mask);

        BBox box;
        box.x = frame.cols / 2 - frame.cols / 4;
        box.y = frame.rows / 2 - frame.rows / 4;
        box.width = frame.cols / 2;
        box.height = frame.rows / 2;
        box.confidence = 0.9f;
        result.boxes.push_back(box);

        result.instance_ids.push_back(0);

        results.push_back(result);
    }

    return results;
}

std::vector<int> VideoInstanceSegmentation::track_instances(
    const std::vector<SegmentationResult>& frame_results) {

    std::vector<int> instance_ids;

    // 简化的实例跟踪
    int next_id = 0;
    for (const auto& result : frame_results) {
        for (size_t i = 0; i < result.instance_ids.size(); ++i) {
            instance_ids.push_back(next_id++);
        }
    }

    return instance_ids;
}

cv::Mat VideoInstanceSegmentation::propagate_mask(
    const cv::Mat& source_mask,
    const cv::Mat& optical_flow) {

    cv::Mat propagated = cv::Mat::zeros(source_mask.size(), source_mask.type());

    for (int y = 0; y < source_mask.rows; ++y) {
        for (int x = 0; x < source_mask.cols; ++x) {
            if (source_mask.at<uchar>(y, x) > 0) {
                cv::Vec2f flow = optical_flow.at<cv::Vec2f>(y, x);
                int new_x = static_cast<int>(x + flow[0]);
                int new_y = static_cast<int>(y + flow[1]);

                if (new_x >= 0 && new_x < source_mask.cols &&
                    new_y >= 0 && new_y < source_mask.rows) {
                    propagated.at<uchar>(new_y, new_x) = source_mask.at<uchar>(y, x);
                }
            }
        }
    }

    return propagated;
}

// MultiObjectTracker实现
MultiObjectTracker::MultiObjectTracker()
    : next_track_id_(0), max_age_(30), iou_threshold_(0.3f) {}

MultiObjectTracker::~MultiObjectTracker() {}

float MultiObjectTracker::compute_iou(const BBox& box1, const BBox& box2) {
    float x1 = std::max(box1.x, box2.x);
    float y1 = std::max(box1.y, box2.y);
    float x2 = std::min(box1.x + box1.width, box2.x + box2.width);
    float y2 = std::min(box1.y + box1.height, box2.y + box2.height);

    float intersection = std::max(0.0f, x2 - x1) * std::max(0.0f, y2 - y1);
    float area1 = box1.width * box1.height;
    float area2 = box2.width * box2.height;
    float union_area = area1 + area2 - intersection;

    return union_area > 0 ? intersection / union_area : 0.0f;
}

std::vector<std::pair<int, int>> MultiObjectTracker::associate(
    const std::vector<Track>& tracks,
    const std::vector<BBox>& detections) {

    std::vector<std::pair<int, int>> matches;

    // 简化的匈牙利算法实现
    std::vector<bool> track_matched(tracks.size(), false);
    std::vector<bool> det_matched(detections.size(), false);

    for (size_t t = 0; t < tracks.size(); ++t) {
        if (!tracks[t].is_active || tracks[t].boxes.empty()) continue;

        float max_iou = 0.0f;
        int best_det = -1;

        const BBox& last_box = tracks[t].boxes.back();

        for (size_t d = 0; d < detections.size(); ++d) {
            if (!det_matched[d]) {
                float iou = compute_iou(last_box, detections[d]);
                if (iou > max_iou && iou > iou_threshold_) {
                    max_iou = iou;
                    best_det = d;
                }
            }
        }

        if (best_det >= 0) {
            matches.emplace_back(t, best_det);
            track_matched[t] = true;
            det_matched[best_det] = true;
        }
    }

    return matches;
}

void MultiObjectTracker::update(const std::vector<BBox>& detections, int frame_id) {
    // 数据关联
    auto matches = associate(tracks_, detections);

    std::vector<bool> det_matched(detections.size(), false);

    // 更新匹配的轨迹
    for (const auto& match : matches) {
        int track_idx = match.first;
        int det_idx = match.second;

        tracks_[track_idx].boxes.push_back(detections[det_idx]);
        tracks_[track_idx].frame_ids.push_back(frame_id);
        tracks_[track_idx].confidence = detections[det_idx].confidence;
        det_matched[det_idx] = true;
    }

    // 为未匹配的检测创建新轨迹
    for (size_t i = 0; i < detections.size(); ++i) {
        if (!det_matched[i]) {
            Track track;
            track.track_id = next_track_id_++;
            track.boxes.push_back(detections[i]);
            track.frame_ids.push_back(frame_id);
            track.is_active = true;
            track.confidence = detections[i].confidence;
            tracks_.push_back(track);
        }
    }

    // 删除过期轨迹
    for (auto& track : tracks_) {
        if (track.is_active && !track.frame_ids.empty()) {
            int age = frame_id - track.frame_ids.back();
            if (age > max_age_) {
                track.is_active = false;
            }
        }
    }
}

std::vector<MultiObjectTracker::Track> MultiObjectTracker::track(
    const VideoDetectionResult& detections) {

    tracks_.clear();
    next_track_id_ = 0;

    for (size_t frame_id = 0; frame_id < detections.frame_detections.size(); ++frame_id) {
        update(detections.frame_detections[frame_id], frame_id);
    }

    return tracks_;
}

std::vector<MultiObjectTracker::Track> MultiObjectTracker::get_active_tracks() const {
    std::vector<Track> active;
    for (const auto& track : tracks_) {
        if (track.is_active) {
            active.push_back(track);
        }
    }
    return active;
}

} // namespace video
} // namespace hala
