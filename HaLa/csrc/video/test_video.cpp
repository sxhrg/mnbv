#include <iostream>
#include <vector>
#include <opencv2/opencv.hpp>
#include "../optical_flow.hpp"
#include "../action_recognition.hpp"
#include "../video_detection.hpp"
#include "../temporal_action_localization.hpp"
#include "../video_understanding.hpp"

using namespace hala::video;

// 测试光流计算
void test_optical_flow() {
    std::cout << "\n=== Testing Optical Flow ===" << std::endl;

    // 创建测试帧
    cv::Mat frame1 = cv::Mat::zeros(480, 640, CV_8UC3);
    cv::Mat frame2 = cv::Mat::zeros(480, 640, CV_8UC3);

    // 添加移动的圆形
    cv::circle(frame1, cv::Point(200, 240), 50, cv::Scalar(255, 255, 255), -1);
    cv::circle(frame2, cv::Point(250, 240), 50, cv::Scalar(255, 255, 255), -1);

    // 计算光流
    OpticalFlowComputer flow_computer(OpticalFlowMethod::FARNEBACK);
    auto flow_result = flow_computer.compute(frame1, frame2);

    std::cout << "Average magnitude: " << flow_result.avg_magnitude << std::endl;
    std::cout << "Max magnitude: " << flow_result.max_magnitude << std::endl;

    // 提取特征
    OpticalFlowFeatureExtractor extractor;
    auto hof = extractor.extract_hof(flow_result, 9);
    auto mbh = extractor.extract_mbh(flow_result, 8);

    std::cout << "HOF feature size: " << hof.size() << std::endl;
    std::cout << "MBH feature size: " << mbh.size() << std::endl;

    // 稀疏光流跟踪
    SparseOpticalFlowTracker tracker;
    auto features = tracker.detect_features(frame1, 100);
    std::cout << "Detected features: " << features.size() << std::endl;

    std::cout << "✓ Optical flow test passed" << std::endl;
}

// 测试动作识别
void test_action_recognition() {
    std::cout << "\n=== Testing Action Recognition ===" << std::endl;

    // 创建测试视频片段
    std::vector<cv::Mat> frames;
    for (int i = 0; i < 16; ++i) {
        cv::Mat frame = cv::Mat::zeros(224, 224, CV_8UC3);
        cv::rectangle(frame, cv::Point(50 + i*5, 50), cv::Point(150 + i*5, 150),
                     cv::Scalar(0, 255, 0), -1);
        frames.push_back(frame);
    }

    // 测试不同模型
    std::vector<ActionRecognitionManager::ModelType> models = {
        ActionRecognitionManager::ModelType::TWO_STREAM,
        ActionRecognitionManager::ModelType::I3D,
        ActionRecognitionManager::ModelType::SLOWFAST,
        ActionRecognitionManager::ModelType::TIMESFORMER
    };

    for (auto model : models) {
        ActionRecognitionManager manager(model);
        manager.set_top_k(3);

        auto result = manager.recognize(frames);

        std::cout << "Model: " << static_cast<int>(model) << std::endl;
        std::cout << "  Predicted class: " << result.predicted_class << std::endl;
        std::cout << "  Confidence: " << result.confidence << std::endl;
        std::cout << "  Top-K classes: " << result.top_k_classes.size() << std::endl;
    }

    std::cout << "✓ Action recognition test passed" << std::endl;
}

// 测试视频目标检测
void test_video_detection() {
    std::cout << "\n=== Testing Video Detection ===" << std::endl;

    // 创建测试视频
    std::vector<cv::Mat> frames;
    for (int i = 0; i < 10; ++i) {
        cv::Mat frame = cv::Mat::zeros(480, 640, CV_8UC3);
        cv::rectangle(frame, cv::Point(100 + i*10, 100), cv::Point(200 + i*10, 200),
                     cv::Scalar(255, 0, 0), -1);
        frames.push_back(frame);
    }

    // Tube Proposal生成
    TubeProposalGenerator tube_gen;
    auto proposals = tube_gen.generate_proposals(frames, 100);
    std::cout << "Generated proposals: " << proposals.size() << std::endl;

    // 视频目标检测
    VideoObjectDetector detector(VideoObjectDetector::DetectorType::TUBE_PROPOSAL);
    detector.set_confidence_threshold(0.3f);

    auto result = detector.detect(frames);
    std::cout << "Detected tubes: " << result.tubes.size() << std::endl;
    std::cout << "Frame detections: " << result.frame_detections.size() << std::endl;

    // 多目标跟踪
    MultiObjectTracker tracker;
    auto tracks = tracker.track(result);
    std::cout << "Tracks: " << tracks.size() << std::endl;

    std::cout << "✓ Video detection test passed" << std::endl;
}

// 测试时序动作定位
void test_temporal_action_localization() {
    std::cout << "\n=== Testing Temporal Action Localization ===" << std::endl;

    // 创建测试视频
    std::vector<cv::Mat> frames;
    for (int i = 0; i < 100; ++i) {
        cv::Mat frame = cv::Mat::zeros(224, 224, CV_8UC3);
        if (i >= 20 && i <= 40) {
            cv::circle(frame, cv::Point(112, 112), 50, cv::Scalar(0, 255, 0), -1);
        } else if (i >= 60 && i <= 80) {
            cv::rectangle(frame, cv::Point(62, 62), cv::Point(162, 162),
                         cv::Scalar(255, 0, 0), -1);
        }
        frames.push_back(frame);
    }

    // 测试不同模型
    std::vector<TemporalActionLocalizationManager::ModelType> models = {
        TemporalActionLocalizationManager::ModelType::SSN,
        TemporalActionLocalizationManager::ModelType::BSN,
        TemporalActionLocalizationManager::ModelType::BMN
    };

    for (auto model : models) {
        TemporalActionLocalizationManager localizer(model);
        localizer.set_confidence_threshold(0.3f);

        auto result = localizer.localize(frames, 25.0f);

        std::cout << "Model: " << static_cast<int>(model) << std::endl;
        std::cout << "  Detected segments: " << result.segments.size() << std::endl;
        std::cout << "  Video length: " << result.video_length << std::endl;

        for (const auto& seg : result.segments) {
            std::cout << "  Segment: [" << seg.start_frame << ", " << seg.end_frame
                     << "] confidence: " << seg.confidence << std::endl;
        }
    }

    // 视频摘要
    VideoSummarization summarizer;
    auto summary = summarizer.generate_summary(frames, 0.2f);
    std::cout << "Summary key frames: " << summary.selected_frames.size() << std::endl;

    std::cout << "✓ Temporal action localization test passed" << std::endl;
}

// 测试视频理解系统
void test_video_understanding_system() {
    std::cout << "\n=== Testing Video Understanding System ===" << std::endl;

    // 创建测试视频
    std::vector<cv::Mat> frames;
    for (int i = 0; i < 32; ++i) {
        cv::Mat frame = cv::Mat::zeros(224, 224, CV_8UC3);
        cv::circle(frame, cv::Point(112 + i*2, 112), 30, cv::Scalar(0, 255, 0), -1);
        frames.push_back(frame);
    }

    // 创建系统
    VideoUnderstandingSystem system;

    // 配置
    system.set_action_recognition_model(ActionRecognitionManager::ModelType::I3D);
    system.set_detection_model(VideoObjectDetector::DetectorType::FLOW_GUIDED);
    system.set_localization_model(TemporalActionLocalizationManager::ModelType::BMN);

    // 分析
    auto result = system.analyze_clip(frames, 25.0);

    std::cout << "Total frames: " << result.total_frames << std::endl;
    std::cout << "Duration: " << result.duration << "s" << std::endl;
    std::cout << "FPS: " << result.fps << std::endl;
    std::cout << "Optical flows: " << result.optical_flows.size() << std::endl;
    std::cout << "Key frames: " << result.key_frames.size() << std::endl;
    std::cout << "Action: " << result.action_recognition.class_name
             << " (" << result.action_recognition.confidence << ")" << std::endl;

    // 导出JSON
    std::string json = system.export_results_json(result, "test_video");
    std::cout << "JSON export length: " << json.length() << " bytes" << std::endl;

    std::cout << "✓ Video understanding system test passed" << std::endl;
}

// 测试视频数据增强
void test_video_augmentation() {
    std::cout << "\n=== Testing Video Augmentation ===" << std::endl;

    // 创建测试视频
    std::vector<cv::Mat> frames;
    for (int i = 0; i < 16; ++i) {
        cv::Mat frame(224, 224, CV_8UC3, cv::Scalar(100, 150, 200));
        frames.push_back(frame);
    }

    VideoAugmentation augmentor;

    // 时间增强
    auto sampled = augmentor.temporal_sampling(frames, 8);
    std::cout << "Temporal sampling: " << frames.size() << " -> " << sampled.size() << std::endl;

    auto cropped = augmentor.temporal_crop(frames, 4, 8);
    std::cout << "Temporal crop: " << cropped.size() << " frames" << std::endl;

    // 空间增强
    auto resized = augmentor.resize(frames, 112, 112);
    std::cout << "Resized: " << resized[0].cols << "x" << resized[0].rows << std::endl;

    auto center_crop = augmentor.center_crop(frames, 112, 112);
    std::cout << "Center crop: " << center_crop[0].cols << "x" << center_crop[0].rows << std::endl;

    // 几何变换
    auto flipped = augmentor.horizontal_flip(frames);
    std::cout << "Horizontal flip: " << flipped.size() << " frames" << std::endl;

    auto rotated = augmentor.rotate(frames, 15.0f);
    std::cout << "Rotated: " << rotated.size() << " frames" << std::endl;

    std::cout << "✓ Video augmentation test passed" << std::endl;
}

// 测试视频质量评估
void test_video_quality_assessment() {
    std::cout << "\n=== Testing Video Quality Assessment ===" << std::endl;

    // 创建不同质量的测试帧
    std::vector<cv::Mat> frames;

    // 清晰帧
    cv::Mat sharp_frame(480, 640, CV_8UC3, cv::Scalar(128, 128, 128));
    cv::rectangle(sharp_frame, cv::Point(200, 150), cv::Point(400, 350),
                 cv::Scalar(255, 255, 255), 2);
    frames.push_back(sharp_frame);

    // 模糊帧
    cv::Mat blurry_frame;
    cv::GaussianBlur(sharp_frame, blurry_frame, cv::Size(15, 15), 5.0);
    frames.push_back(blurry_frame);

    // 过曝帧
    cv::Mat overexposed(480, 640, CV_8UC3, cv::Scalar(240, 240, 240));
    frames.push_back(overexposed);

    VideoQualityAssessment qa;

    // 评估每帧
    for (size_t i = 0; i < frames.size(); ++i) {
        auto metrics = qa.assess_frame_quality(frames[i]);
        std::cout << "Frame " << i << ":" << std::endl;
        std::cout << "  Sharpness: " << metrics.sharpness << std::endl;
        std::cout << "  Brightness: " << metrics.brightness << std::endl;
        std::cout << "  Contrast: " << metrics.contrast << std::endl;
        std::cout << "  Overall quality: " << metrics.overall_quality << std::endl;
    }

    // 评估整体质量
    auto overall = qa.assess_quality(frames);
    std::cout << "Overall video quality: " << overall.overall_quality << std::endl;

    // 检测问题帧
    auto blurry = qa.detect_blurry_frames(frames, 100.0f);
    std::cout << "Blurry frames: " << blurry.size() << std::endl;

    auto exposure = qa.detect_exposure_issues(frames);
    std::cout << "Exposure issues: " << exposure.size() << std::endl;

    std::cout << "✓ Video quality assessment test passed" << std::endl;
}

// 测试视频稳定化
void test_video_stabilization() {
    std::cout << "\n=== Testing Video Stabilization ===" << std::endl;

    // 创建带抖动的测试视频
    std::vector<cv::Mat> frames;
    for (int i = 0; i < 20; ++i) {
        cv::Mat frame = cv::Mat::zeros(480, 640, CV_8UC3);
        int offset_x = (i % 2 == 0) ? 10 : -10;
        int offset_y = (i % 3 == 0) ? 5 : -5;

        cv::rectangle(frame, cv::Point(200 + offset_x, 150 + offset_y),
                     cv::Point(400 + offset_x, 350 + offset_y),
                     cv::Scalar(255, 255, 255), -1);
        frames.push_back(frame);
    }

    VideoStabilization stabilizer;

    // 估计相机运动
    auto transforms = stabilizer.estimate_camera_motion(frames);
    std::cout << "Estimated transforms: " << transforms.size() << std::endl;

    // 稳定视频
    auto stabilized = stabilizer.stabilize(frames);
    std::cout << "Stabilized frames: " << stabilized.size() << std::endl;

    std::cout << "✓ Video stabilization test passed" << std::endl;
}

int main() {
    std::cout << "==================================" << std::endl;
    std::cout << "Video Understanding Module Tests" << std::endl;
    std::cout << "==================================" << std::endl;

    try {
        test_optical_flow();
        test_action_recognition();
        test_video_detection();
        test_temporal_action_localization();
        test_video_understanding_system();
        test_video_augmentation();
        test_video_quality_assessment();
        test_video_stabilization();

        std::cout << "\n==================================" << std::endl;
        std::cout << "All tests passed successfully! ✓" << std::endl;
        std::cout << "==================================" << std::endl;

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "\nTest failed with exception: " << e.what() << std::endl;
        return 1;
    }
}
