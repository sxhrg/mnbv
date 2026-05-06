#include "optical_flow.hpp"
#include <cmath>
#include <algorithm>

namespace hala {
namespace video {

OpticalFlowComputer::OpticalFlowComputer(OpticalFlowMethod method)
    : method_(method),
      pyr_scale_(0.5),
      levels_(3),
      winsize_(15),
      iterations_(3),
      poly_n_(5),
      poly_sigma_(1.2),
      flags_(0) {

    if (method_ == OpticalFlowMethod::DUAL_TVL1) {
        tvl1_ = cv::DualTVL1OpticalFlow::create();
    }
}

OpticalFlowComputer::~OpticalFlowComputer()

OpticalFlowResult OpticalFlowComputer::compute(const cv::Mat& prev_frame, const cv::Mat& curr_frame) {
    OpticalFlowResult result;

    // 转换为灰度图
    cv::Mat prev_gray, curr_gray;
    if (prev_frame.channels() == 3) {
        cv::cvtColor(prev_frame, prev_gray, cv::COLOR_BGR2GRAY);
    } else {
        prev_gray = prev_frame.clone();
    }

    if (curr_frame.channels() == 3) {
        cv::cvtColor(curr_frame, curr_gray, cv::COLOR_BGR2GRAY);
    } else {
        curr_gray = curr_frame.clone();
    }

    // 计算光流
    switch (method_) {
        case OpticalFlowMethod::LUCAS_KANADE:
            compute_lucas_kanade(prev_gray, curr_gray, result.flow);
            break;
        case OpticalFlowMethod::FARNEBACK:
            compute_farneback(prev_gray, curr_gray, result.flow);
            break;
        case OpticalFlowMethod::DUAL_TVL1:
            compute_tvl1(prev_gray, curr_gray, result.flow);
            break;
        default:
            compute_farneback(prev_gray, curr_gray, result.flow);
    }

    // 计算幅度和角度
    std::vector<cv::Mat> flow_parts(2);
    cv::split(result.flow, flow_parts);
    cv::cartToPolar(flow_parts[0], flow_parts[1], result.magnitude, result.angle, true);

    // 计算统计信息
    double min_mag, max_mag;
    cv::minMaxLoc(result.magnitude, &min_mag, &max_mag);
    result.max_magnitude = max_mag;
    result.avg_magnitude = cv::mean(result.magnitude)[0];

    return result;
}

void OpticalFlowComputer::compute_farneback(const cv::Mat& prev, const cv::Mat& curr, cv::Mat& flow) {
    cv::calcOpticalFlowFarneback(
        prev, curr, flow,
        pyr_scale_, levels_, winsize_,
        iterations_, poly_n_, poly_sigma_,
        flags_
    );
}

void OpticalFlowComputer::compute_tvl1(const cv::Mat& prev, const cv::Mat& curr, cv::Mat& flow) {
    if (tvl1_) {
        tvl1_->calc(prev, curr, flow);
    }
}

void OpticalFlowComputer::compute_lucas_kanade(const cv::Mat& prev, const cv::Mat& curr, cv::Mat& flow) {
    // Lucas-Kanade稠密光流实现
    flow = cv::Mat::zeros(prev.size(), CV_32FC2);

    // 使用Farneback作为后备
    compute_farneback(prev, curr, flow);
}

std::vector<OpticalFlowResult> OpticalFlowComputer::compute_video(const std::vector<cv::Mat>& frames) {
    std::vector<OpticalFlowResult> results;
    results.reserve(frames.size() - 1);

    for (size_t i = 1; i < frames.size(); ++i) {
        results.push_back(compute(frames[i-1], frames[i]));
    }

    return results;
}

cv::Mat OpticalFlowComputer::visualize_flow(const OpticalFlowResult& flow_result) {
    return flow_to_rgb(flow_result.flow);
}

cv::Mat OpticalFlowComputer::flow_to_rgb(const cv::Mat& flow) {
    cv::Mat flow_parts[2];
    cv::split(flow, flow_parts);

    cv::Mat magnitude, angle;
    cv::cartToPolar(flow_parts[0], flow_parts[1], magnitude, angle, true);

    // 归一化幅度
    cv::normalize(magnitude, magnitude, 0, 255, cv::NORM_MINMAX);
    magnitude.convertTo(magnitude, CV_8U);

    // 转换角度到色调
    angle.convertTo(angle, CV_8U, 255.0 / 360.0);

    // 创建HSV图像
    cv::Mat hsv_channels[3];
    hsv_channels[0] = angle;
    hsv_channels[1] = cv::Mat::ones(angle.size(), CV_8U) * 255;
    hsv_channels[2] = magnitude;

    cv::Mat hsv, rgb;
    cv::merge(hsv_channels, 3, hsv);
    cv::cvtColor(hsv, rgb, cv::COLOR_HSV2BGR);

    return rgb;
}

// SparseOpticalFlowTracker实现
SparseOpticalFlowTracker::SparseOpticalFlowTracker()
    : termcrit_(cv::TermCriteria::COUNT | cv::TermCriteria::EPS, 20, 0.03),
      win_size_(21, 21),
      max_level_(3) {

    detector_ = cv::GFTTDetector::create(500, 0.01, 10);
}

SparseOpticalFlowTracker::~SparseOpticalFlowTracker() {}

std::vector<cv::Point2f> SparseOpticalFlowTracker::detect_features(const cv::Mat& frame, int max_corners) {
    std::vector<cv::KeyPoint> keypoints;
    detector_->detect(frame, keypoints);

    std::vector<cv::Point2f> points;
    points.reserve(std::min(max_corners, static_cast<int>(keypoints.size())));

    for (size_t i = 0; i < keypoints.size() && i < static_cast<size_t>(max_corners); ++i) {
        points.push_back(keypoints[i].pt);
    }

    return points;
}

std::vector<cv::Point2f> SparseOpticalFlowTracker::track_features(
    const cv::Mat& prev_frame,
    const cv::Mat& curr_frame,
    const std::vector<cv::Point2f>& prev_points,
    std::vector<uchar>& status) {

    std::vector<cv::Point2f> curr_points;
    std::vector<float> err;

    cv::Mat prev_gray, curr_gray;
    if (prev_frame.channels() == 3) {
        cv::cvtColor(prev_frame, prev_gray, cv::COLOR_BGR2GRAY);
    } else {
        prev_gray = prev_frame.clone();
    }

    if (curr_frame.channels() == 3) {
        cv::cvtColor(curr_frame, curr_gray, cv::COLOR_BGR2GRAY);
    } else {
        curr_gray = curr_frame.clone();
    }

    cv::calcOpticalFlowPyrLK(
        prev_gray, curr_gray,
        prev_points, curr_points,
        status, err,
        win_size_, max_level_,
        termcrit_
    );

    return curr_points;
}

std::vector<SparseOpticalFlowTracker::Trajectory> SparseOpticalFlowTracker::compute_trajectories(
    const std::vector<cv::Mat>& frames,
    int min_trajectory_length) {

    if (frames.empty()) {
        return {};
    }

    std::vector<Trajectory> trajectories;

    // 检测初始特征点
    auto points = detect_features(frames[0]);

    // 为每个点创建轨迹
    std::vector<Trajectory> active_trajectories(points.size());
    for (size_t i = 0; i < points.size(); ++i) {
        active_trajectories[i].points.push_back(points[i]);
        active_trajectories[i].start_frame = 0;
        active_trajectories[i].is_valid = true;
    }

    // 跟踪特征点
    for (size_t frame_idx = 1; frame_idx < frames.size(); ++frame_idx) {
        std::vector<uchar> status;
        auto new_points = track_features(frames[frame_idx - 1], frames[frame_idx], points, status);

        // 更新轨迹
        std::vector<cv::Point2f> valid_points;
        std::vector<Trajectory> valid_trajectories;

        for (size_t i = 0; i < status.size(); ++i) {
            if (status[i]) {
                active_trajectories[i].points.push_back(new_points[i]);
                valid_points.push_back(new_points[i]);
                valid_trajectories.push_back(active_trajectories[i]);
            } else {
                // 轨迹结束
                active_trajectories[i].end_frame = frame_idx - 1;
                if (static_cast<int>(active_trajectories[i].points.size()) >= min_trajectory_length) {
                    trajectories.push_back(active_trajectories[i]);
                }
            }
        }

        points = valid_points;
        active_trajectories = valid_trajectories;
    }

    // 添加剩余的有效轨迹
    for (auto& traj : active_trajectories) {
        traj.end_frame = frames.size() - 1;
        if (static_cast<int>(traj.points.size()) >= min_trajectory_length) {
            trajectories.push_back(traj);
        }
    }

    return trajectories;
}

// OpticalFlowFeatureExtractor实现
OpticalFlowFeatureExtractor::OpticalFlowFeatureExtractor() {}

std::vector<float> OpticalFlowFeatureExtractor::extract_hof(const OpticalFlowResult& flow, int bins) {
    std::vector<float> histogram(bins, 0.0f);

    const cv::Mat& angle = flow.angle;
    const cv::Mat& magnitude = flow.magnitude;

    float bin_width = 360.0f / bins;

    for (int y = 0; y < angle.rows; ++y) {
        for (int x = 0; x < angle.cols; ++x) {
            float ang = angle.at<float>(y, x);
            float mag = magnitude.at<float>(y, x);

            int bin = static_cast<int>(ang / bin_width) % bins;
            histogram[bin] += mag;
        }
    }

    // 归一化
    float sum = 0.0f;
    for (float val : histogram) {
        sum += val;
    }

    if (sum > 0) {
        for (float& val : histogram) {
            val /= sum;
        }
    }

    return histogram;
}

cv::Mat OpticalFlowFeatureExtractor::compute_gradient(const cv::Mat& flow_component) {
    cv::Mat grad_x, grad_y, grad;
    cv::Sobel(flow_component, grad_x, CV_32F, 1, 0);
    cv::Sobel(flow_component, grad_y, CV_32F, 0, 1);
    cv::magnitude(grad_x, grad_y, grad);
    return grad;
}

std::vector<float> OpticalFlowFeatureExtractor::extract_mbh(const OpticalFlowResult& flow, int bins) {
    std::vector<cv::Mat> flow_parts(2);
    cv::split(flow.flow, flow_parts);

    // 计算x和y方向的梯度
    cv::Mat grad_x = compute_gradient(flow_parts[0]);
    cv::Mat grad_y = compute_gradient(flow_parts[1]);

    std::vector<float> histogram(bins * 2, 0.0f);

    float bin_width = 360.0f / bins;

    for (int y = 0; y < grad_x.rows; ++y) {
        for (int x = 0; x < grad_x.cols; ++x) {
            float gx = grad_x.at<float>(y, x);
            float gy = grad_y.at<float>(y, x);

            float angle = std::atan2(gy, gx) * 180.0f / M_PI;
            if (angle < 0) angle += 360.0f;

            int bin = static_cast<int>(angle / bin_width) % bins;
            histogram[bin] += gx;
            histogram[bins + bin] += gy;
        }
    }

    // 归一化
    float sum = 0.0f;
    for (float val : histogram) {
        sum += std::abs(val);
    }

    if (sum > 0) {
        for (float& val : histogram) {
            val /= sum;
        }
    }

    return histogram;
}

std::vector<float> OpticalFlowFeatureExtractor::extract_orientation_features(const OpticalFlowResult& flow) {
    std::vector<float> features;

    // 提取主方向
    auto hof = extract_hof(flow, 8);
    features.insert(features.end(), hof.begin(), hof.end());

    // 添加统计特征
    auto stats = extract_statistics(flow);
    features.push_back(stats.mean_magnitude);
    features.push_back(stats.std_magnitude);
    features.push_back(stats.mean_angle);
    features.push_back(stats.std_angle);

    return features;
}

OpticalFlowFeatureExtractor::FlowStatistics
OpticalFlowFeatureExtractor::extract_statistics(const OpticalFlowResult& flow) {
    FlowStatistics stats;

    cv::Scalar mean_mag, std_mag;
    cv::meanStdDev(flow.magnitude, mean_mag, std_mag);
    stats.mean_magnitude = mean_mag[0];
    stats.std_magnitude = std_mag[0];

    cv::Scalar mean_ang, std_ang;
    cv::meanStdDev(flow.angle, mean_ang, std_ang);
    stats.mean_angle = mean_ang[0];
    stats.std_angle = std_ang[0];

    // 计算熵
    auto hof = extract_hof(flow, 16);
    stats.entropy = 0.0;
    for (float p : hof) {
        if (p > 0) {
            stats.entropy -= p * std::log2(p);
        }
    }

    return stats;
}

} // namespace video
} // namespace hala
