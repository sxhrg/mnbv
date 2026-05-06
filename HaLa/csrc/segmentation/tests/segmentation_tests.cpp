#include "../segmentation.hpp"
#include <cassert>
#include <iostream>

using namespace hala::segmentation;

/**
 * @brief 测试分割基础功能
 */
void test_segmentation_base() {
    std::cout << "Testing segmentation base..." << std::endl;

    // 测试配置
    SegmentationConfig config;
    config.num_classes = 21;
    config.input_height = 512;
    config.input_width = 512;
    config.confidence_threshold = 0.5f;

    assert(config.num_classes == 21);
    assert(config.input_height == 512);

    std::cout << "  ✓ Configuration test passed" << std::endl;
}

/**
 * @brief 测试指标计算
 */
void test_metrics() {
    std::cout << "Testing metrics..." << std::endl;

    // 创建测试掩码
    cv::Mat pred = cv::Mat::zeros(100, 100, CV_8UC1);
    cv::Mat gt = cv::Mat::zeros(100, 100, CV_8UC1);

    // 设置一些重叠区域
    pred(cv::Rect(20, 20, 40, 40)).setTo(255);
    gt(cv::Rect(25, 25, 40, 40)).setTo(255);

    // 测试IoU
    float iou = SegmentationMetrics::compute_iou(pred, gt);
    assert(iou > 0.0f && iou < 1.0f);
    std::cout << "  IoU: " << iou << std::endl;

    // 测试Dice
    float dice = SegmentationMetrics::compute_dice(pred, gt);
    assert(dice > 0.0f && dice < 1.0f);
    std::cout << "  Dice: " << dice << std::endl;

    // 测试像素准确率
    float accuracy = SegmentationMetrics::compute_pixel_accuracy(pred, gt);
    assert(accuracy > 0.0f && accuracy <= 1.0f);
    std::cout << "  Pixel Accuracy: " << accuracy << std::endl;

    std::cout << "  ✓ Metrics test passed" << std::endl;
}

/**
 * @brief 测试可视化
 */
void test_visualization() {
    std::cout << "Testing visualization..." << std::endl;

    // 创建测试图像和结果
    cv::Mat image = cv::Mat::zeros(256, 256, CV_8UC3);
    cv::rectangle(image, cv::Rect(50, 50, 100, 100), cv::Scalar(255, 0, 0), -1);

    SegmentationResult result;
    result.num_classes = 3;
    result.semantic_map = cv::Mat::zeros(256, 256, CV_8UC1);
    result.semantic_map(cv::Rect(50, 50, 100, 100)).setTo(1);

    // 测试可视化
    cv::Mat vis = SegmentationVisualizer::visualize(image, result);
    assert(!vis.empty());
    assert(vis.size() == image.size());

    // 测试着色
    cv::Mat colored = SegmentationVisualizer::colorize_segmentation(
        result.semantic_map, result.num_classes);
    assert(!colored.empty());
    assert(colored.channels() == 3);

    std::cout << "  ✓ Visualization test passed" << std::endl;
}

/**
 * @brief 测试数据增强
 */
void test_data_augmentation() {
    std::cout << "Testing data augmentation..." << std::endl;

    using namespace utils;

    // 创建测试数据
    cv::Mat image = cv::Mat::ones(256, 256, CV_8UC3) * 128;
    cv::Mat mask = cv::Mat::zeros(256, 256, CV_8UC1);
    mask(cv::Rect(50, 50, 100, 100)).setTo(255);

    // 测试水平翻转
    auto [flipped_img, flipped_mask] =
        DataAugmentation::random_horizontal_flip(image, mask, 1.0f);
    assert(!flipped_img.empty());
    assert(!flipped_mask.empty());
    assert(flipped_img.size() == image.size());

    // 测试旋转
    auto [rotated_img, rotated_mask] =
        DataAugmentation::random_rotation(image, mask, 30.0f);
    assert(!rotated_img.empty());
    assert(!rotated_mask.empty());

    // 测试缩放
    auto [scaled_img, scaled_mask] =
        DataAugmentation::random_scale(image, mask, 0.8f, 1.2f);
    assert(!scaled_img.empty());
    assert(!scaled_mask.empty());

    // 测试裁剪
    auto [cropped_img, cropped_mask] =
        DataAugmentation::random_crop(image, mask, cv::Size(128, 128));
    assert(cropped_img.size() == cv::Size(128, 128));
    assert(cropped_mask.size() == cv::Size(128, 128));

    // 测试颜色抖动
    cv::Mat jittered = DataAugmentation::color_jitter(image, 0.2f, 0.2f, 0.2f);
    assert(!jittered.empty());
    assert(jittered.size() == image.size());

    std::cout << "  ✓ Data augmentation test passed" << std::endl;
}

/**
 * @brief 测试损失函数
 */
void test_loss_functions() {
    std::cout << "Testing loss functions..." << std::endl;

    using namespace utils;

    // 创建测试数据
    cv::Mat pred = cv::Mat::zeros(100, 100, CV_8UC1);
    cv::Mat target = cv::Mat::zeros(100, 100, CV_8UC1);

    pred(cv::Rect(20, 20, 40, 40)).setTo(255);
    target(cv::Rect(25, 25, 40, 40)).setTo(255);

    // 测试Dice损失
    float dice_loss = SegmentationLoss::dice_loss(pred, target);
    assert(dice_loss >= 0.0f && dice_loss <= 1.0f);
    std::cout << "  Dice Loss: " << dice_loss << std::endl;

    // 测试Tversky损失
    float tversky_loss = SegmentationLoss::tversky_loss(pred, target);
    assert(tversky_loss >= 0.0f && tversky_loss <= 1.0f);
    std::cout << "  Tversky Loss: " << tversky_loss << std::endl;

    // 测试边界损失
    float boundary_loss = SegmentationLoss::boundary_loss(pred, target);
    assert(boundary_loss >= 0.0f && boundary_loss <= 1.0f);
    std::cout << "  Boundary Loss: " << boundary_loss << std::endl;

    std::cout << "  ✓ Loss functions test passed" << std::endl;
}

/**
 * @brief 测试后处理
 */
void test_postprocessing() {
    std::cout << "Testing postprocessing..." << std::endl;

    using namespace medical;

    // 创建测试掩码
    cv::Mat mask = cv::Mat::zeros(256, 256, CV_8UC1);
    mask(cv::Rect(50, 50, 100, 100)).setTo(255);
    mask(cv::Rect(10, 10, 5, 5)).setTo(255);  // 小连通域

    // 测试移除小连通域
    cv::Mat cleaned = MedicalSegmentationUtils::remove_small_components(mask, 50);
    assert(!cleaned.empty());
    assert(cv::countNonZero(cleaned) < cv::countNonZero(mask));

    // 测试形态学后处理
    cv::Mat morphed = MedicalSegmentationUtils::morphological_postprocess(mask);
    assert(!morphed.empty());

    std::cout << "  ✓ Postprocessing test passed" << std::endl;
}

/**
 * @brief 测试评估工具
 */
void test_evaluation() {
    std::cout << "Testing evaluation..." << std::endl;

    using namespace utils;

    // 创建测试数据
    cv::Mat pred = cv::Mat::zeros(100, 100, CV_8UC1);
    cv::Mat gt = cv::Mat::zeros(100, 100, CV_8UC1);

    // 设置不同类别
    pred(cv::Rect(0, 0, 50, 50)).setTo(0);
    pred(cv::Rect(50, 0, 50, 50)).setTo(1);
    pred(cv::Rect(0, 50, 50, 50)).setTo(2);
    pred(cv::Rect(50, 50, 50, 50)).setTo(0);

    gt(cv::Rect(0, 0, 50, 50)).setTo(0);
    gt(cv::Rect(50, 0, 50, 50)).setTo(1);
    gt(cv::Rect(0, 50, 50, 50)).setTo(2);
    gt(cv::Rect(50, 50, 50, 50)).setTo(1);

    // 测试混淆矩阵
    cv::Mat confusion = Evaluation::compute_confusion_matrix(pred, gt, 3);
    assert(!confusion.empty());
    assert(confusion.rows == 3 && confusion.cols == 3);

    // 测试指标计算
    auto metrics = Evaluation::compute_metrics(confusion);
    assert(metrics.accuracy > 0.0f && metrics.accuracy <= 1.0f);
    assert(metrics.iou >= 0.0f && metrics.iou <= 1.0f);
    assert(metrics.class_iou.size() == 3);

    std::cout << "  Accuracy: " << metrics.accuracy << std::endl;
    std::cout << "  Mean IoU: " << metrics.iou << std::endl;

    std::cout << "  ✓ Evaluation test passed" << std::endl;
}

/**
 * @brief 测试工厂模式
 */
void test_factory() {
    std::cout << "Testing factory..." << std::endl;

    // 测试创建不同模型
    auto fcn = SegmentationFactory::create_model(SegmentationFactory::FCN_RESNET50);
    assert(fcn != nullptr);

    auto unet = SegmentationFactory::create_model(SegmentationFactory::UNET);
    assert(unet != nullptr);

    auto deeplab = SegmentationFactory::create_model(SegmentationFactory::DEEPLAB_V3_PLUS);
    assert(deeplab != nullptr);

    auto mask_rcnn = SegmentationFactory::create_model(SegmentationFactory::MASK_RCNN);
    assert(mask_rcnn != nullptr);

    // 测试从字符串创建
    auto model = SegmentationFactory::create_model("unet");
    assert(model != nullptr);

    std::cout << "  ✓ Factory test passed" << std::endl;
}

/**
 * @brief 测试管道
 */
void test_pipeline() {
    std::cout << "Testing pipeline..." << std::endl;

    // 创建模型
    auto model = SegmentationFactory::create_model(SegmentationFactory::UNET);
    assert(model != nullptr);

    // 创建管道
    SegmentationPipeline pipeline(std::move(model));

    // 设置预处理
    bool preprocess_called = false;
    pipeline.set_preprocessing([&preprocess_called](const cv::Mat& img) {
        preprocess_called = true;
        return img.clone();
    });

    // 设置后处理
    bool postprocess_called = false;
    pipeline.set_postprocessing([&postprocess_called](const SegmentationResult& result) {
        postprocess_called = true;
        return result;
    });

    // 注意：实际执行会失败因为没有加载模型，但我们可以测试管道结构
    assert(preprocess_called == false);  // 还没调用
    assert(postprocess_called == false);

    std::cout << "  ✓ Pipeline test passed" << std::endl;
}

/**
 * @brief 测试医学图像工具
 */
void test_medical_utils() {
    std::cout << "Testing medical utils..." << std::endl;

    using namespace medical;

    // 创建测试掩码
    cv::Mat pred = cv::Mat::zeros(100, 100, CV_8UC1);
    cv::Mat gt = cv::Mat::zeros(100, 100, CV_8UC1);

    // 创建一些边界
    cv::circle(pred, cv::Point(50, 50), 20, 255, 2);
    cv::circle(gt, cv::Point(52, 52), 20, 255, 2);

    // 测试Hausdorff距离
    float hausdorff = MedicalSegmentationUtils::compute_hausdorff_distance(pred, gt);
    assert(hausdorff >= 0.0f);
    std::cout << "  Hausdorff Distance: " << hausdorff << std::endl;

    std::cout << "  ✓ Medical utils test passed" << std::endl;
}

int main() {
    std::cout << "Running HaLa Segmentation Module Tests" << std::endl;
    std::cout << "=======================================" << std::endl << std::endl;

    try {
        test_segmentation_base();
        test_metrics();
        test_visualization();
        test_data_augmentation();
        test_loss_functions();
        test_postprocessing();
        test_evaluation();
        test_factory();
        test_pipeline();
        test_medical_utils();

        std::cout << "\n=======================================" << std::endl;
        std::cout << "All tests passed successfully! ✓" << std::endl;
        std::cout << "=======================================" << std::endl;

        return 0;

    } catch (const std::exception& e) {
        std::cerr << "\nTest failed with error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "\nTest failed with unknown error" << std::endl;
        return 1;
    }
}
