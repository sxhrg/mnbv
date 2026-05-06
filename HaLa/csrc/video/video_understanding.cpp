#include "video_understanding.hpp"
#include <algorithm>
#include <random>
#include <sstream>
#include <cmath>

namespace hala {
namespace video {

// VideoPipeline实现
VideoPipeline::VideoPipeline()
    : frame_count_(0), fps_(0.0), width_(0), height_(0) {}

VideoPipeline::~VideoPipeline() {
    if (capture_.isOpened()) {
        capture_.release();
    }
}

bool VideoPipeline::load_video(const std::string& video_path) {
    capture_.open(video_path);

    if (!capture_.isOpened()) {
        return false;
    }

    frame_count_ = static_cast<int>(capture_.get(cv::CAP_PROP_FRAME_COUNT));
    fps_ = capture_.get(cv::CAP_PROP_FPS);
    width_ = static_cast<int>(capture_.get(cv::CAP_PROP_FRAME_WIDTH));
    height_ = static_cast<int>(capture_.get(cv::CAP_PROP_FRAME_HEIGHT));

    return true;
}

std::vector<cv::Mat> VideoPipeline::read_all_frames() {
    std::vector<cv::Mat> frames;

    if (!capture_.isOpened()) {
        return frames;
    }

    capture_.set(cv::CAP_PROP_POS_FRAMES, 0);

    cv::Mat frame;
    while (capture_.read(frame)) {
        frames.push_back(frame.clone());
    }

    return frames;
}

std::vector<cv::Mat> VideoPipeline::read_frames(int start_frame, int end_frame) {
    std::vector<cv::Mat> frames;

    if (!capture_.isOpened()) {
        return frames;
    }

    capture_.set(cv::CAP_PROP_POS_FRAMES, start_frame);

    cv::Mat frame;
    for (int i = start_frame; i < end_frame && capture_.read(frame); ++i) {
        frames.push_back(frame.clone());
    }

    return frames;
}

bool VideoPipeline::save_video(const std::string& output_path,
                               const std::vector<cv::Mat>& frames,
                               double fps) {
    if (frames.empty()) {
        return false;
    }

    int fourcc = cv::VideoWriter::fourcc('m', 'p', '4', 'v');
    cv::Size frame_size(frames[0].cols, frames[0].rows);

    cv::VideoWriter writer(output_path, fourcc, fps, frame_size);

    if (!writer.isOpened()) {
        return false;
    }

    for (const auto& frame : frames) {
        writer.write(frame);
    }

    writer.release();
    return true;
}

// VideoUnderstandingSystem实现
VideoUnderstandingSystem::VideoUnderstandingSystem()
    : enable_action_recognition_(true),
      enable_object_detection_(true),
      enable_temporal_localization_(true),
      enable_optical_flow_(true),
      enable_summarization_(true) {

    pipeline_ = std::make_unique<VideoPipeline>();
    flow_computer_ = std::make_unique<OpticalFlowComputer>();
    action_recognizer_ = std::make_unique<ActionRecognitionManager>();
    object_detector_ = std::make_unique<VideoObjectDetector>();
    temporal_localizer_ = std::make_unique<TemporalActionLocalizationManager>();
    summarizer_ = std::make_unique<VideoSummarization>();
}

VideoUnderstandingSystem::~VideoUnderstandingSystem() {}

void VideoUnderstandingSystem::set_action_recognition_model(
    ActionRecognitionManager::ModelType model) {
    action_recognizer_->set_model(model);
}

void VideoUnderstandingSystem::set_detection_model(
    VideoObjectDetector::DetectorType model) {
    object_detector_->set_detector_type(model);
}

void VideoUnderstandingSystem::set_localization_model(
    TemporalActionLocalizationManager::ModelType model) {
    temporal_localizer_->set_model(model);
}

void VideoUnderstandingSystem::load_action_classes(
    const std::vector<std::string>& class_names) {
    action_recognizer_->load_class_names(class_names);
    temporal_localizer_->load_class_names(class_names);
}

void VideoUnderstandingSystem::load_object_classes(
    const std::vector<std::string>& class_names) {
    object_detector_->load_class_names(class_names);
}

VideoUnderstandingSystem::VideoAnalysisResult
VideoUnderstandingSystem::analyze_video(const std::string& video_path) {

    // 加载视频
    if (!pipeline_->load_video(video_path)) {
        return VideoAnalysisResult();
    }

    // 读取所有帧
    auto frames = pipeline_->read_all_frames();

    return analyze_clip(frames, pipeline_->get_fps());
}

VideoUnderstandingSystem::VideoAnalysisResult
VideoUnderstandingSystem::analyze_clip(const std::vector<cv::Mat>& frames, double fps) {

    VideoAnalysisResult result;
    result.total_frames = frames.size();
    result.fps = fps;
    result.duration = frames.size() / fps;

    // 光流计算
    if (enable_optical_flow_) {
        result.optical_flows = flow_computer_->compute_video(frames);
    }

    // 动作识别
    if (enable_action_recognition_) {
        result.action_recognition = action_recognizer_->recognize(frames);
    }

    // 目标检测
    if (enable_object_detection_) {
        result.object_detection = object_detector_->detect(frames);
    }

    // 时序动作定位
    if (enable_temporal_localization_) {
        result.temporal_localization = temporal_localizer_->localize(frames, fps);
    }

    // 视频摘要
    if (enable_summarization_) {
        auto summary = summarizer_->generate_summary(frames, 0.15f);
        result.key_frames = summary.selected_frames;
    }

    return result;
}

std::vector<cv::Mat> VideoUnderstandingSystem::visualize_results(
    const std::vector<cv::Mat>& frames,
    const VideoAnalysisResult& result) {

    std::vector<cv::Mat> visualized = frames;

    // 可视化目标检测
    if (enable_object_detection_) {
        visualized = object_detector_->visualize_detections(visualized, result.object_detection);
    }

    // 可视化时序动作定位
    if (enable_temporal_localization_) {
        visualized = temporal_localizer_->visualize_results(visualized, result.temporal_localization);
    }

    // 标记关键帧
    if (enable_summarization_) {
        for (int frame_idx : result.key_frames) {
            if (frame_idx >= 0 && frame_idx < static_cast<int>(visualized.size())) {
                cv::putText(visualized[frame_idx], "KEY FRAME",
                           cv::Point(10, visualized[frame_idx].rows - 20),
                           cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 255), 2);
            }
        }
    }

    return visualized;
}

std::string VideoUnderstandingSystem::export_results_json(
    const VideoAnalysisResult& result,
    const std::string& video_name) {

    std::ostringstream json;
    json << "{\n";
    json << "  \"video_name\": \"" << video_name << "\",\n";
    json << "  \"total_frames\": " << result.total_frames << ",\n";
    json << "  \"duration\": " << result.duration << ",\n";
    json << "  \"fps\": " << result.fps << ",\n";

    // 动作识别结果
    if (enable_action_recognition_) {
        json << "  \"action_recognition\": {\n";
        json << "    \"predicted_class\": " << result.action_recognition.predicted_class << ",\n";
        json << "    \"class_name\": \"" << result.action_recognition.class_name << "\",\n";
        json << "    \"confidence\": " << result.action_recognition.confidence << "\n";
        json << "  },\n";
    }

    // 时序动作定位结果
    if (enable_temporal_localization_) {
        json << "  \"temporal_localization\": ";
        json << temporal_localizer_->export_results_json(result.temporal_localization, video_name);
        json << ",\n";
    }

    // 关键帧
    if (enable_summarization_) {
        json << "  \"key_frames\": [";
        for (size_t i = 0; i < result.key_frames.size(); ++i) {
            json << result.key_frames[i];
            if (i < result.key_frames.size() - 1) json << ", ";
        }
        json << "]\n";
    }

    json << "}\n";

    return json.str();
}

// VideoAugmentation实现
VideoAugmentation::VideoAugmentation() {
    std::random_device rd;
    rng_ = std::mt19937(rd());
}

VideoAugmentation::~VideoAugmentation() {}

std::vector<cv::Mat> VideoAugmentation::temporal_crop(
    const std::vector<cv::Mat>& frames,
    int start_idx,
    int length) {

    std::vector<cv::Mat> cropped;
    int end_idx = std::min(start_idx + length, static_cast<int>(frames.size()));

    for (int i = start_idx; i < end_idx; ++i) {
        cropped.push_back(frames[i].clone());
    }

    return cropped;
}

std::vector<cv::Mat> VideoAugmentation::temporal_sampling(
    const std::vector<cv::Mat>& frames,
    int target_frames) {

    std::vector<cv::Mat> sampled;

    if (frames.empty() || target_frames <= 0) {
        return sampled;
    }

    float step = static_cast<float>(frames.size()) / target_frames;

    for (int i = 0; i < target_frames; ++i) {
        int idx = static_cast<int>(i * step);
        idx = std::min(idx, static_cast<int>(frames.size()) - 1);
        sampled.push_back(frames[idx].clone());
    }

    return sampled;
}

std::vector<cv::Mat> VideoAugmentation::temporal_jitter(
    const std::vector<cv::Mat>& frames,
    float jitter_ratio) {

    std::vector<cv::Mat> jittered;
    std::uniform_real_distribution<float> dist(-jitter_ratio, jitter_ratio);

    for (size_t i = 0; i < frames.size(); ++i) {
        float jitter = dist(rng_);
        int new_idx = static_cast<int>(i + jitter * frames.size());
        new_idx = std::max(0, std::min(new_idx, static_cast<int>(frames.size()) - 1));
        jittered.push_back(frames[new_idx].clone());
    }

    return jittered;
}

std::vector<cv::Mat> VideoAugmentation::spatial_crop(
    const std::vector<cv::Mat>& frames,
    int x, int y, int width, int height) {

    std::vector<cv::Mat> cropped;

    for (const auto& frame : frames) {
        cv::Rect roi(x, y, width, height);
        roi &= cv::Rect(0, 0, frame.cols, frame.rows);
        cropped.push_back(frame(roi).clone());
    }

    return cropped;
}

std::vector<cv::Mat> VideoAugmentation::random_crop(
    const std::vector<cv::Mat>& frames,
    int crop_width,
    int crop_height) {

    if (frames.empty()) {
        return frames;
    }

    std::uniform_int_distribution<int> dist_x(0, frames[0].cols - crop_width);
    std::uniform_int_distribution<int> dist_y(0, frames[0].rows - crop_height);

    int x = dist_x(rng_);
    int y = dist_y(rng_);

    return spatial_crop(frames, x, y, crop_width, crop_height);
}

std::vector<cv::Mat> VideoAugmentation::center_crop(
    const std::vector<cv::Mat>& frames,
    int crop_width,
    int crop_height) {

    if (frames.empty()) {
        return frames;
    }

    int x = (frames[0].cols - crop_width) / 2;
    int y = (frames[0].rows - crop_height) / 2;

    return spatial_crop(frames, x, y, crop_width, crop_height);
}

std::vector<cv::Mat> VideoAugmentation::resize(
    const std::vector<cv::Mat>& frames,
    int width,
    int height) {

    std::vector<cv::Mat> resized;

    for (const auto& frame : frames) {
        cv::Mat resized_frame;
        cv::resize(frame, resized_frame, cv::Size(width, height));
        resized.push_back(resized_frame);
    }

    return resized;
}

std::vector<cv::Mat> VideoAugmentation::color_jitter(
    const std::vector<cv::Mat>& frames,
    float brightness,
    float contrast,
    float saturation) {

    std::vector<cv::Mat> jittered;
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);

    float b_factor = 1.0f + dist(rng_) * brightness;
    float c_factor = 1.0f + dist(rng_) * contrast;

    for (const auto& frame : frames) {
        cv::Mat adjusted;
        frame.convertTo(adjusted, -1, c_factor, b_factor * 50);
        jittered.push_back(adjusted);
    }

    return jittered;
}

std::vector<cv::Mat> VideoAugmentation::normalize(
    const std::vector<cv::Mat>& frames,
    const cv::Scalar& mean,
    const cv::Scalar& std) {

    std::vector<cv::Mat> normalized;

    for (const auto& frame : frames) {
        cv::Mat norm_frame;
        frame.convertTo(norm_frame, CV_32F, 1.0 / 255.0);
        cv::subtract(norm_frame, mean, norm_frame);
        cv::divide(norm_frame, std, norm_frame);
        normalized.push_back(norm_frame);
    }

    return normalized;
}

std::vector<cv::Mat> VideoAugmentation::horizontal_flip(
    const std::vector<cv::Mat>& frames) {

    std::vector<cv::Mat> flipped;

    for (const auto& frame : frames) {
        cv::Mat flipped_frame;
        cv::flip(frame, flipped_frame, 1);
        flipped.push_back(flipped_frame);
    }

    return flipped;
}

std::vector<cv::Mat> VideoAugmentation::rotate(
    const std::vector<cv::Mat>& frames,
    float angle) {

    std::vector<cv::Mat> rotated;

    for (const auto& frame : frames) {
        cv::Point2f center(frame.cols / 2.0f, frame.rows / 2.0f);
        cv::Mat rot_mat = cv::getRotationMatrix2D(center, angle, 1.0);

        cv::Mat rotated_frame;
        cv::warpAffine(frame, rotated_frame, rot_mat, frame.size());
        rotated.push_back(rotated_frame);
    }

    return rotated;
}

std::vector<cv::Mat> VideoAugmentation::random_augment(
    const std::vector<cv::Mat>& frames) {

    std::vector<cv::Mat> augmented = frames;

    std::uniform_real_distribution<float> dist(0.0f, 1.0f);

    // 随机应用增强
    if (dist(rng_) > 0.5f) {
        augmented = horizontal_flip(augmented);
    }

    if (dist(rng_) > 0.5f) {
        augmented = color_jitter(augmented);
    }

    if (dist(rng_) > 0.7f) {
        augmented = temporal_jitter(augmented);
    }

    return augmented;
}

// VideoFeatureExtractor实现
VideoFeatureExtractor::VideoFeatureExtractor() : feature_dim_(2048) {}

VideoFeatureExtractor::~VideoFeatureExtractor() {}

std::vector<std::vector<float>> VideoFeatureExtractor::extract_frame_features(
    const std::vector<cv::Mat>& frames) {

    std::vector<std::vector<float>> features;
    features.reserve(frames.size());

    for (const auto& frame : frames) {
        features.push_back(extract_appearance_features(frame));
    }

    return features;
}

std::vector<float> VideoFeatureExtractor::extract_appearance_features(
    const cv::Mat& frame) {

    std::vector<float> features;
    features.reserve(feature_dim_);

    // 简化的外观特征提取
    cv::Mat resized;
    cv::resize(frame, resized, cv::Size(224, 224));

    // 颜色直方图
    std::vector<cv::Mat> channels;
    cv::split(resized, channels);

    for (const auto& channel : channels) {
        cv::Mat hist;
        int histSize = 256;
        float range[] = {0, 256};
        const float* histRange = {range};
        cv::calcHist(&channel, 1, 0, cv::Mat(), hist, 1, &histSize, &histRange);

        for (int i = 0; i < histSize; ++i) {
            features.push_back(hist.at<float>(i));
        }
    }

    // 填充到目标维度
    features.resize(feature_dim_, 0.0f);

    return features;
}

std::vector<float> VideoFeatureExtractor::extract_spatiotemporal_features(
    const std::vector<cv::Mat>& frames) {

    std::vector<float> features;

    // 提取帧级特征
    auto frame_features = extract_frame_features(frames);

    // 时间池化
    if (!frame_features.empty()) {
        features.resize(frame_features[0].size(), 0.0f);

        for (const auto& feat : frame_features) {
            for (size_t i = 0; i < feat.size() && i < features.size(); ++i) {
                features[i] += feat[i];
            }
        }

        // 平均
        for (float& val : features) {
            val /= frame_features.size();
        }
    }

    return features;
}

std::vector<float> VideoFeatureExtractor::extract_motion_features(
    const std::vector<OpticalFlowResult>& flows) {

    std::vector<float> features;
    OpticalFlowFeatureExtractor extractor;

    for (const auto& flow : flows) {
        auto hof = extractor.extract_hof(flow, 9);
        auto mbh = extractor.extract_mbh(flow, 8);

        features.insert(features.end(), hof.begin(), hof.end());
        features.insert(features.end(), mbh.begin(), mbh.end());
    }

    return features;
}

std::vector<float> VideoFeatureExtractor::fuse_features(
    const std::vector<std::vector<float>>& feature_list,
    const std::vector<float>& weights) {

    if (feature_list.empty()) {
        return {};
    }

    std::vector<float> fused;
    std::vector<float> w = weights;

    // 如果没有提供权重，使用均等权重
    if (w.empty()) {
        w.resize(feature_list.size(), 1.0f / feature_list.size());
    }

    // 计算融合特征的大小
    size_t total_size = 0;
    for (const auto& feat : feature_list) {
        total_size += feat.size();
    }

    fused.reserve(total_size);

    // 加权拼接
    for (size_t i = 0; i < feature_list.size(); ++i) {
        for (float val : feature_list[i]) {
            fused.push_back(val * w[i]);
        }
    }

    return fused;
}

// VideoQualityAssessment实现
VideoQualityAssessment::VideoQualityAssessment() {}

VideoQualityAssessment::~VideoQualityAssessment()

float VideoQualityAssessment::compute_sharpness(const cv::Mat& frame) {
    cv::Mat gray;
    if (frame.channels() == 3) {
        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    } else {
        gray = frame.clone();
    }

    cv::Mat laplacian;
    cv::Laplacian(gray, laplacian, CV_64F);

    cv::Scalar mean, stddev;
    cv::meanStdDev(laplacian, mean, stddev);

    return stddev[0] * stddev[0];
}

float VideoQualityAssessment::compute_brightness(const cv::Mat& frame) {
    cv::Mat gray;
    if (frame.channels() == 3) {
        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    } else {
        gray = frame.clone();
    }

    return cv::mean(gray)[0];
}

float VideoQualityAssessment::compute_contrast(const cv::Mat& frame) {
    cv::Mat gray;
    if (frame.channels() == 3) {
        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    } else {
        gray = frame.clone();
    }

    cv::Scalar mean, stddev;
    cv::meanStdDev(gray, mean, stddev);

    return stddev[0];
}

float VideoQualityAssessment::compute_colorfulness(const cv::Mat& frame) {
    if (frame.channels() != 3) {
        return 0.0f;
    }

    std::vector<cv::Mat> channels;
    cv::split(frame, channels);

    cv::Mat rg = channels[2] - channels[1];
    cv::Mat yb = 0.5 * (channels[2] + channels[1]) - channels[0];

    cv::Scalar rg_mean, rg_std;
    cv::Scalar yb_mean, yb_std;

    cv::meanStdDev(rg, rg_mean, rg_std);
    cv::meanStdDev(yb, yb_mean, yb_std);

    float std_root = std::sqrt(rg_std[0] * rg_std[0] + yb_std[0] * yb_std[0]);
    float mean_root = std::sqrt(rg_mean[0] * rg_mean[0] + yb_mean[0] * yb_mean[0]);

    return std_root + 0.3f * mean_root;
}

VideoQualityAssessment::QualityMetrics
VideoQualityAssessment::assess_frame_quality(const cv::Mat& frame) {

    QualityMetrics metrics;

    metrics.sharpness = compute_sharpness(frame);
    metrics.brightness = compute_brightness(frame);
    metrics.contrast = compute_contrast(frame);
    metrics.colorfulness = compute_colorfulness(frame);
    metrics.motion_smoothness = 0.0f;

    // 综合质量评分
    metrics.overall_quality = (metrics.sharpness / 1000.0f +
                              metrics.contrast / 100.0f +
                              metrics.colorfulness / 100.0f) / 3.0f;

    return metrics;
}

VideoQualityAssessment::QualityMetrics
VideoQualityAssessment::assess_quality(const std::vector<cv::Mat>& frames) {

    QualityMetrics avg_metrics;
    avg_metrics.sharpness = 0.0f;
    avg_metrics.brightness = 0.0f;
    avg_metrics.contrast = 0.0f;
    avg_metrics.colorfulness = 0.0f;
    avg_metrics.motion_smoothness = 0.0f;
    avg_metrics.overall_quality = 0.0f;

    if (frames.empty()) {
        return avg_metrics;
    }

    // 计算每帧的质量
    for (const auto& frame : frames) {
        auto metrics = assess_frame_quality(frame);
        avg_metrics.sharpness += metrics.sharpness;
        avg_metrics.brightness += metrics.brightness;
        avg_metrics.contrast += metrics.contrast;
        avg_metrics.colorfulness += metrics.colorfulness;
        avg_metrics.overall_quality += metrics.overall_quality;
    }

    // 平均
    float n = frames.size();
    avg_metrics.sharpness /= n;
    avg_metrics.brightness /= n;
    avg_metrics.contrast /= n;
    avg_metrics.colorfulness /= n;
    avg_metrics.overall_quality /= n;

    // 计算运动平滑度
    float total_diff = 0.0f;
    for (size_t i = 1; i < frames.size(); ++i) {
        cv::Mat diff;
        cv::absdiff(frames[i], frames[i-1], diff);
        total_diff += cv::mean(diff)[0];
    }
    avg_metrics.motion_smoothness = 1.0f / (1.0f + total_diff / (frames.size() - 1));

    return avg_metrics;
}

std::vector<int> VideoQualityAssessment::detect_blurry_frames(
    const std::vector<cv::Mat>& frames,
    float threshold) {

    std::vector<int> blurry_frames;

    for (size_t i = 0; i < frames.size(); ++i) {
        float sharpness = compute_sharpness(frames[i]);
        if (sharpness < threshold) {
            blurry_frames.push_back(i);
        }
    }

    return blurry_frames;
}

std::vector<int> VideoQualityAssessment::detect_exposure_issues(
    const std::vector<cv::Mat>& frames) {

    std::vector<int> problem_frames;

    for (size_t i = 0; i < frames.size(); ++i) {
        float brightness = compute_brightness(frames[i]);

        // 过曝或欠曝
        if (brightness < 30.0f || brightness > 225.0f) {
            problem_frames.push_back(i);
        }
    }

    return problem_frames;
}

// VideoStabilization实现
VideoStabilization::VideoStabilization() : smoothing_radius_(30) {}

VideoStabilization::~VideoStabilization() {}

std::vector<cv::Mat> VideoStabilization::estimate_camera_motion(
    const std::vector<cv::Mat>& frames) {

    std::vector<cv::Mat> transforms;

    if (frames.size() < 2) {
        return transforms;
    }

    for (size_t i = 1; i < frames.size(); ++i) {
        cv::Mat prev_gray, curr_gray;

        if (frames[i-1].channels() == 3) {
            cv::cvtColor(frames[i-1], prev_gray, cv::COLOR_BGR2GRAY);
        } else {
            prev_gray = frames[i-1].clone();
        }

        if (frames[i].channels() == 3) {
            cv::cvtColor(frames[i], curr_gray, cv::COLOR_BGR2GRAY);
        } else {
            curr_gray = frames[i].clone();
        }

        // 检测特征点
        std::vector<cv::Point2f> prev_pts, curr_pts;
        cv::goodFeaturesToTrack(prev_gray, prev_pts, 200, 0.01, 30);

        if (prev_pts.empty()) {
            transforms.push_back(cv::Mat::eye(2, 3, CV_64F));
            continue;
        }

        // 跟踪特征点
        std::vector<uchar> status;
        std::vector<float> err;
        cv::calcOpticalFlowPyrLK(prev_gray, curr_gray, prev_pts, curr_pts, status, err);

        // 筛选有效点
        std::vector<cv::Point2f> valid_prev, valid_curr;
        for (size_t j = 0; j < status.size(); ++j) {
            if (status[j]) {
                valid_prev.push_back(prev_pts[j]);
                valid_curr.push_back(curr_pts[j]);
            }
        }

        // 估计变换
        cv::Mat transform;
        if (valid_prev.size() >= 3) {
            transform = cv::estimateAffinePartial2D(valid_prev, valid_curr);
        }

        if (transform.empty()) {
            transform = cv::Mat::eye(2, 3, CV_64F);
        }

        transforms.push_back(transform);
    }

    return transforms;
}

std::vector<cv::Mat> VideoStabilization::smooth_trajectory(
    const std::vector<cv::Mat>& transforms) {

    std::vector<cv::Mat> smoothed;

    if (transforms.empty()) {
        return smoothed;
    }

    // 提取轨迹参数
    std::vector<double> dx, dy, da;
    for (const auto& T : transforms) {
        dx.push_back(T.at<double>(0, 2));
        dy.push_back(T.at<double>(1, 2));
        da.push_back(std::atan2(T.at<double>(1, 0), T.at<double>(0, 0)));
    }

    // 平滑轨迹
    std::vector<double> dx_smooth(dx.size()), dy_smooth(dy.size()), da_smooth(da.size());

    for (size_t i = 0; i < transforms.size(); ++i) {
        int start = std::max(0, static_cast<int>(i) - smoothing_radius_);
        int end = std::min(static_cast<int>(transforms.size()), static_cast<int>(i) + smoothing_radius_ + 1);

        double sum_dx = 0, sum_dy = 0, sum_da = 0;
        int count = 0;

        for (int j = start; j < end; ++j) {
            sum_dx += dx[j];
            sum_dy += dy[j];
            sum_da += da[j];
            count++;
        }

        dx_smooth[i] = sum_dx / count;
        dy_smooth[i] = sum_dy / count;
        da_smooth[i] = sum_da / count;
    }

    // 重建平滑变换
    for (size_t i = 0; i < transforms.size(); ++i) {
        cv::Mat T = cv::Mat::eye(2, 3, CV_64F);
        T.at<double>(0, 0) = std::cos(da_smooth[i]);
        T.at<double>(0, 1) = -std::sin(da_smooth[i]);
        T.at<double>(1, 0) = std::sin(da_smooth[i]);
        T.at<double>(1, 1) = std::cos(da_smooth[i]);
        T.at<double>(0, 2) = dx_smooth[i];
        T.at<double>(1, 2) = dy_smooth[i];
        smoothed.push_back(T);
    }

    return smoothed;
}

std::vector<cv::Mat> VideoStabilization::apply_stabilization(
    const std::vector<cv::Mat>& frames,
    const std::vector<cv::Mat>& transforms) {

    std::vector<cv::Mat> stabilized;
    stabilized.push_back(frames[0].clone());

    for (size_t i = 1; i < frames.size() && i - 1 < transforms.size(); ++i) {
        cv::Mat stabilized_frame;
        cv::warpAffine(frames[i], stabilized_frame, transforms[i-1], frames[i].size());
        stabilized.push_back(stabilized_frame);
    }

    return stabilized;
}

std::vector<cv::Mat> VideoStabilization::stabilize(const std::vector<cv::Mat>& frames) {
    // 估计相机运动
    auto transforms = estimate_camera_motion(frames);

    // 平滑轨迹
    auto smoothed_transforms = smooth_trajectory(transforms);

    // 应用稳定
    return apply_stabilization(frames, smoothed_transforms);
}

} // namespace video
} // namespace hala
