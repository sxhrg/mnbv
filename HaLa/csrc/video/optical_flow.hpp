#pragma once

#include <vector>
#include <memory>
#include <string>
#include <opencv2/opencv.hpp>

namespace hala {
namespace video {

// 光流计算方法
enum class OpticalFlowMethod {
    LUCAS_KANADE,      // Lucas-Kanade稠密光流
    FARNEBACK,         // Farneback稠密光流
    DUAL_TVL1,         // TV-L1光流
    DEEPFLOW,          // DeepFlow
    RLOF               // Robust Local Optical Flow
};

// 光流结果
struct OpticalFlowResult {
    cv::Mat flow;              // 光流场 (H x W x 2)
    cv::Mat magnitude;         // 光流幅度
    cv::Mat angle;             // 光流角度
    double avg_magnitude;      // 平均幅度
    double max_magnitude;      // 最大幅度
};

// 光流计算器
class OpticalFlowComputer {
public:
    OpticalFlowComputer(OpticalFlowMethod method = OpticalFlowMethod::FARNEBACK);
    ~OpticalFlowComputer();

    // 计算两帧之间的光流
    OpticalFlowResult compute(const cv::Mat& prev_frame, const cv::Mat& curr_frame);

    // 批量计算视频光流
    std::vector<OpticalFlowResult> compute_video(const std::vector<cv::Mat>& frames);

    // 可视化光流
    cv::Mat visualize_flow(const OpticalFlowResult& flow_result);

    // 光流到RGB图像
    cv::Mat flow_to_rgb(const cv::Mat& flow);

    // 设置参数
    void set_pyr_scale(double scale) { pyr_scale_ = scale; }
    void set_levels(int levels) { levels_ = levels; }
    void set_winsize(int winsize) { winsize_ = winsize; }
    void set_iterations(int iterations) { iterations_ = iterations; }
    void set_poly_n(int poly_n) { poly_n_ = poly_n; }
    void set_poly_sigma(double poly_sigma) { poly_sigma_ = poly_sigma; }

private:
    OpticalFlowMethod method_;

    // Farneback参数
    double pyr_scale_;
    int levels_;
    int winsize_;
    int iterations_;
    int poly_n_;
    double poly_sigma_;
    int flags_;

    // TV-L1光流算法
    cv::Ptr<cv::DualTVL1OpticalFlow> tvl1_;

    void compute_lucas_kanade(const cv::Mat& prev, const cv::Mat& curr, cv::Mat& flow);
    void compute_farneback(const cv::Mat& prev, const cv::Mat& curr, cv::Mat& flow);
    void compute_tvl1(const cv::Mat& prev, const cv::Mat& curr, cv::Mat& flow);
};

// 稀疏光流跟踪器（用于特征点跟踪）
class SparseOpticalFlowTracker {
public:
    SparseOpticalFlowTracker();
    ~SparseOpticalFlowTracker();

    // 检测特征点
    std::vector<cv::Point2f> detect_features(const cv::Mat& frame, int max_corners = 500);

    // 跟踪特征点
    std::vector<cv::Point2f> track_features(
        const cv::Mat& prev_frame,
        const cv::Mat& curr_frame,
        const std::vector<cv::Point2f>& prev_points,
        std::vector<uchar>& status
    );

    // 计算轨迹
    struct Trajectory {
        std::vector<cv::Point2f> points;
        int start_frame;
        int end_frame;
        bool is_valid;
    };

    std::vector<Trajectory> compute_trajectories(
        const std::vector<cv::Mat>& frames,
        int min_trajectory_length = 10
    );

private:
    cv::Ptr<cv::GFTTDetector> detector_;
    cv::TermCriteria termcrit_;
    cv::Size win_size_;
    int max_level_;
};

// 光流特征提取器
class OpticalFlowFeatureExtractor {
public:
    OpticalFlowFeatureExtractor();

    // 提取光流直方图特征
    std::vector<float> extract_hof(const OpticalFlowResult& flow, int bins = 9);

    // 提取运动边界直方图（MBH）
    std::vector<float> extract_mbh(const OpticalFlowResult& flow, int bins = 8);

    // 提取光流方向特征
    std::vector<float> extract_orientation_features(const OpticalFlowResult& flow);

    // 提取光流统计特征
    struct FlowStatistics {
        double mean_magnitude;
        double std_magnitude;
        double mean_angle;
        double std_angle;
        double entropy;
    };

    FlowStatistics extract_statistics(const OpticalFlowResult& flow);

private:
    cv::Mat compute_gradient(const cv::Mat& flow_component);
};

} // namespace video
} // namespace hala
