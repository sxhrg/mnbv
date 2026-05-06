#include "../segmentation.hpp"
#include <iostream>
#include <opencv2/opencv.hpp>

using namespace hala::segmentation;

/**
 * @brief 语义分割示例
 */
void semantic_segmentation_example() {
    std::cout << "=== Semantic Segmentation Example ===" << std::endl;

    // 加载图像
    cv::Mat image = cv::imread("test_image.jpg");
    if (image.empty()) {
        std::cerr << "Failed to load image" << std::endl;
        return;
    }

    // 创建DeepLab模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::DEEPLAB_V3_PLUS);

    // 配置
    SegmentationConfig config;
    config.num_classes = 21;
    config.input_height = 512;
    config.input_width = 512;
    config.use_gpu = true;
    model->set_config(config);

    // 加载模型权重
    model->load_model("models/deeplabv3plus.onnx");

    // 执行分割
    auto result = model->segment(image);

    // 可视化
    cv::Mat vis = SegmentationVisualizer::visualize(image, result);
    cv::imshow("Semantic Segmentation", vis);
    cv::waitKey(0);

    // 计算指标
    cv::Mat ground_truth = cv::imread("ground_truth.png", cv::IMREAD_GRAYSCALE);
    if (!ground_truth.empty()) {
        float iou = SegmentationMetrics::compute_mean_iou(
            result.semantic_map, ground_truth, config.num_classes);
        std::cout << "Mean IoU: " << iou << std::endl;
    }
}

/**
 * @brief 实例分割示例
 */
void instance_segmentation_example() {
    std::cout << "\n=== Instance Segmentation Example ===" << std::endl;

    cv::Mat image = cv::imread("test_image.jpg");
    if (image.empty()) {
        std::cerr << "Failed to load image" << std::endl;
        return;
    }

    // 创建Mask R-CNN模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::MASK_RCNN);

    // 配置
    SegmentationConfig config;
    config.num_classes = 80;
    config.confidence_threshold = 0.7f;
    config.nms_threshold = 0.5f;
    config.use_gpu = true;
    model->set_config(config);

    // 加载模型
    model->load_model("models/mask_rcnn.onnx");

    // 执行分割
    auto result = model->segment(image);

    // 显示结果
    std::cout << "Detected " << result.bboxes.size() << " instances" << std::endl;

    // 可视化
    cv::Mat vis = SegmentationVisualizer::visualize(image, result);
    cv::imshow("Instance Segmentation", vis);
    cv::waitKey(0);
}

/**
 * @brief 全景分割示例
 */
void panoptic_segmentation_example() {
    std::cout << "\n=== Panoptic Segmentation Example ===" << std::endl;

    cv::Mat image = cv::imread("test_image.jpg");
    if (image.empty()) {
        std::cerr << "Failed to load image" << std::endl;
        return;
    }

    // 创建Panoptic FPN模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::PANOPTIC_FPN);

    // 配置
    SegmentationConfig config;
    config.num_classes = 133;  // 80 things + 53 stuff
    config.use_gpu = true;
    model->set_config(config);

    // 加载模型
    model->load_model("models/panoptic_fpn.onnx");

    // 执行分割
    auto result = model->segment(image);

    // 可视化
    cv::Mat vis = SegmentationVisualizer::visualize(image, result);
    cv::imshow("Panoptic Segmentation", vis);
    cv::waitKey(0);
}

/**
 * @brief 医学图像分割示例
 */
void medical_segmentation_example() {
    std::cout << "\n=== Medical Image Segmentation Example ===" << std::endl;

    cv::Mat image = cv::imread("medical_image.png", cv::IMREAD_GRAYSCALE);
    if (image.empty()) {
        std::cerr << "Failed to load medical image" << std::endl;
        return;
    }

    // 创建U-Net模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::UNET);

    // 配置
    SegmentationConfig config;
    config.num_classes = 2;  // 二分类：背景和器官
    config.input_height = 256;
    config.input_width = 256;
    model->set_config(config);

    // 加载模型
    model->load_model("models/unet_medical.onnx");

    // 执行分割
    auto result = model->segment(image);

    // 后处理
    result.mask = medical::MedicalSegmentationUtils::remove_small_components(
        result.mask, 100);
    result.mask = medical::MedicalSegmentationUtils::morphological_postprocess(
        result.mask);

    // 显示结果
    cv::imshow("Original", image);
    cv::imshow("Segmentation", result.mask);
    cv::waitKey(0);

    // 计算Dice系数
    cv::Mat ground_truth = cv::imread("medical_gt.png", cv::IMREAD_GRAYSCALE);
    if (!ground_truth.empty()) {
        float dice = SegmentationMetrics::compute_dice(result.mask, ground_truth);
        std::cout << "Dice coefficient: " << dice << std::endl;
    }
}

/**
 * @brief 自动驾驶场景分割示例
 */
void autonomous_driving_example() {
    std::cout << "\n=== Autonomous Driving Segmentation Example ===" << std::endl;

    cv::Mat image = cv::imread("driving_scene.jpg");
    if (image.empty()) {
        std::cerr << "Failed to load image" << std::endl;
        return;
    }

    // 创建自动驾驶分割系统
    applications::AutonomousDrivingSegmentation driving_seg;

    // 场景理解
    auto scene = driving_seg.analyze_scene(image);

    // 显示结果
    std::cout << "Detected vehicles: " << scene.vehicles.size() << std::endl;
    std::cout << "Detected pedestrians: " << scene.pedestrians.size() << std::endl;
    std::cout << "Detected lane lines: " << scene.lane_lines.size() << std::endl;

    // 计算自由空间
    cv::Mat free_space = driving_seg.compute_free_space(scene);

    // 可视化
    cv::Mat vis = image.clone();

    // 绘制可行驶区域
    cv::Mat colored_drivable;
    cv::cvtColor(scene.drivable_area, colored_drivable, cv::COLOR_GRAY2BGR);
    colored_drivable.setTo(cv::Scalar(0, 255, 0), scene.drivable_area > 0);
    cv::addWeighted(vis, 0.7, colored_drivable, 0.3, 0, vis);

    // 绘制车道线
    for (const auto& line : scene.lane_lines) {
        cv::line(vis, cv::Point(line[0], line[1]),
                cv::Point(line[2], line[3]),
                cv::Scalar(255, 0, 0), 2);
    }

    // 绘制检测框
    for (const auto& bbox : scene.vehicles) {
        cv::rectangle(vis, bbox, cv::Scalar(0, 0, 255), 2);
    }
    for (const auto& bbox : scene.pedestrians) {
        cv::rectangle(vis, bbox, cv::Scalar(255, 255, 0), 2);
    }

    cv::imshow("Driving Scene Analysis", vis);
    cv::waitKey(0);
}

/**
 * @brief 数据增强示例
 */
void data_augmentation_example() {
    std::cout << "\n=== Data Augmentation Example ===" << std::endl;

    cv::Mat image = cv::imread("test_image.jpg");
    cv::Mat mask = cv::imread("test_mask.png", cv::IMREAD_GRAYSCALE);

    if (image.empty() || mask.empty()) {
        std::cerr << "Failed to load image or mask" << std::endl;
        return;
    }

    using namespace utils;

    // 水平翻转
    auto [flipped_img, flipped_mask] =
        DataAugmentation::random_horizontal_flip(image, mask, 1.0f);

    // 旋转
    auto [rotated_img, rotated_mask] =
        DataAugmentation::random_rotation(image, mask, 30.0f);

    // 缩放
    auto [scaled_img, scaled_mask] =
        DataAugmentation::random_scale(image, mask, 0.8f, 1.2f);

    // 颜色抖动
    cv::Mat jittered = DataAugmentation::color_jitter(image, 0.2f, 0.2f, 0.2f);

    // 弹性变形
    auto [elastic_img, elastic_mask] =
        DataAugmentation::elastic_transform(image, mask, 100.0f, 10.0f);

    // 显示结果
    cv::imshow("Original", image);
    cv::imshow("Flipped", flipped_img);
    cv::imshow("Rotated", rotated_img);
    cv::imshow("Scaled", scaled_img);
    cv::imshow("Color Jittered", jittered);
    cv::imshow("Elastic", elastic_img);
    cv::waitKey(0);
}

/**
 * @brief 测试时增强示例
 */
void test_time_augmentation_example() {
    std::cout << "\n=== Test Time Augmentation Example ===" << std::endl;

    cv::Mat image = cv::imread("test_image.jpg");
    if (image.empty()) {
        std::cerr << "Failed to load image" << std::endl;
        return;
    }

    // 创建模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::DEEPLAB_V3_PLUS);

    SegmentationConfig config;
    config.num_classes = 21;
    model->set_config(config);
    model->load_model("models/deeplabv3plus.onnx");

    // 普通预测
    auto normal_result = model->segment(image);

    // TTA预测
    cv::Mat tta_result = utils::PostProcessing::test_time_augmentation(
        model.get(), image, {"original", "flip", "rotate"});

    // 多尺度测试
    cv::Mat multiscale_result = utils::PostProcessing::multi_scale_test(
        model.get(), image, {0.75f, 1.0f, 1.25f});

    // 显示结果
    cv::imshow("Normal", normal_result.semantic_map);
    cv::imshow("TTA", tta_result);
    cv::imshow("Multi-scale", multiscale_result);
    cv::waitKey(0);
}

/**
 * @brief 批量评估示例
 */
void batch_evaluation_example() {
    std::cout << "\n=== Batch Evaluation Example ===" << std::endl;

    // 加载测试数据
    std::vector<cv::Mat> images;
    std::vector<cv::Mat> ground_truths;

    for (int i = 0; i < 10; ++i) {
        std::string img_path = "test_images/image_" + std::to_string(i) + ".jpg";
        std::string gt_path = "test_images/gt_" + std::to_string(i) + ".png";

        cv::Mat img = cv::imread(img_path);
        cv::Mat gt = cv::imread(gt_path, cv::IMREAD_GRAYSCALE);

        if (!img.empty() && !gt.empty()) {
            images.push_back(img);
            ground_truths.push_back(gt);
        }
    }

    if (images.empty()) {
        std::cerr << "No test images found" << std::endl;
        return;
    }

    // 创建模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::DEEPLAB_V3_PLUS);

    SegmentationConfig config;
    config.num_classes = 21;
    model->set_config(config);
    model->load_model("models/deeplabv3plus.onnx");

    // 批量评估
    auto metrics = utils::Evaluation::evaluate_batch(
        model.get(), images, ground_truths, config.num_classes);

    // 显示结果
    std::cout << "Evaluation Results:" << std::endl;
    std::cout << "  Accuracy: " << metrics.accuracy << std::endl;
    std::cout << "  Mean IoU: " << metrics.iou << std::endl;
    std::cout << "  Precision: " << metrics.precision << std::endl;
    std::cout << "  Recall: " << metrics.recall << std::endl;
    std::cout << "  F1 Score: " << metrics.f1_score << std::endl;

    std::cout << "\nPer-class IoU:" << std::endl;
    for (size_t i = 0; i < metrics.class_iou.size(); ++i) {
        std::cout << "  Class " << i << ": " << metrics.class_iou[i] << std::endl;
    }
}

/**
 * @brief 分割管道示例
 */
void pipeline_example() {
    std::cout << "\n=== Segmentation Pipeline Example ===" << std::endl;

    cv::Mat image = cv::imread("test_image.jpg");
    if (image.empty()) {
        std::cerr << "Failed to load image" << std::endl;
        return;
    }

    // 创建模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::UNET);

    // 创建管道
    SegmentationPipeline pipeline(std::move(model));

    // 设置预处理
    pipeline.set_preprocessing([](const cv::Mat& img) {
        cv::Mat preprocessed;
        // 自定义预处理
        cv::GaussianBlur(img, preprocessed, cv::Size(5, 5), 0);
        return preprocessed;
    });

    // 设置后处理
    pipeline.set_postprocessing([](const SegmentationResult& result) {
        SegmentationResult processed = result;
        // 自定义后处理
        processed.mask = medical::MedicalSegmentationUtils::remove_small_components(
            processed.mask, 50);
        return processed;
    });

    // 执行管道
    auto result = pipeline.process(image);

    // 显示结果
    cv::imshow("Pipeline Result", result.mask);
    cv::waitKey(0);
}

int main(int argc, char** argv) {
    std::cout << "HaLa Segmentation Module Examples" << std::endl;
    std::cout << "==================================" << std::endl;

    try {
        // 运行示例
        semantic_segmentation_example();
        instance_segmentation_example();
        panoptic_segmentation_example();
        medical_segmentation_example();
        autonomous_driving_example();
        data_augmentation_example();
        test_time_augmentation_example();
        batch_evaluation_example();
        pipeline_example();

        std::cout << "\nAll examples completed successfully!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
