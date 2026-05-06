# HaLa图像分割模块 - 快速入门

## 5分钟快速开始

### 1. 基本设置

```cpp
#include "segmentation/segmentation.hpp"

using namespace hala::segmentation;
```

### 2. 语义分割（最简单）

```cpp
// 加载图像
cv::Mat image = cv::imread("image.jpg");

// 一行代码完成分割
auto result = convenience::semantic_segment(image, "deeplab_v3_plus");

// 显示结果
cv::imshow("Result", result.semantic_map);
```

### 3. 实例分割

```cpp
// 一行代码完成实例分割
auto result = convenience::instance_segment(image, "mask_rcnn");

// 查看检测到的对象
std::cout << "Found " << result.bboxes.size() << " objects" << std::endl;
```

## 常见使用场景

### 场景1: 自动驾驶

```cpp
#include "segmentation/applications/segmentation_applications.hpp"

// 创建自动驾驶分割系统
applications::AutonomousDrivingSegmentation driving;

// 分析场景
auto scene = driving.analyze_scene(image);

// 获取结果
std::cout << "车辆: " << scene.vehicles.size() << std::endl;
std::cout << "行人: " << scene.pedestrians.size() << std::endl;

// 计算可行驶区域
cv::Mat free_space = driving.compute_free_space(scene);
```

### 场景2: 医学图像

```cpp
// 创建U-Net模型
auto model = SegmentationFactory::create_model(
    SegmentationFactory::UNET);

// 配置为医学图像
SegmentationConfig config;
config.num_classes = 2;  // 背景和器官
config.input_height = 256;
config.input_width = 256;
model->set_config(config);

// 加载医学图像模型
model->load_model("unet_medical.onnx");

// 分割
auto result = model->segment(medical_image);

// 后处理
result.mask = medical::MedicalSegmentationUtils::remove_small_components(
    result.mask, 100);
```

### 场景3: 视频分割

```cpp
#include "segmentation/applications/segmentation_applications.hpp"

applications::VideoSegmentation video_seg;

// 处理视频帧
std::vector<cv::Mat> frames = load_video_frames("video.mp4");
auto results = video_seg.segment_video(frames);

// 每帧都有分割结果
for (size_t i = 0; i < results.size(); ++i) {
    cv::imshow("Frame " + std::to_string(i), results[i].mask);
}
```

## 模型选择指南

### 语义分割

| 模型 | 速度 | 精度 | 适用场景 |
|------|------|------|----------|
| FCN | 快 | 中 | 实时应用 |
| U-Net | 中 | 高 | 医学图像 |
| DeepLab v3+ | 慢 | 很高 | 高精度需求 |
| PSPNet | 中 | 高 | 场景解析 |

```cpp
// 实时应用
auto model = SegmentationFactory::create_model(
    SegmentationFactory::FCN_RESNET50);

// 高精度
auto model = SegmentationFactory::create_model(
    SegmentationFactory::DEEPLAB_V3_PLUS);
```

### 实例分割

| 模型 | 速度 | 精度 | 特点 |
|------|------|------|------|
| YOLACT | 很快 | 中 | 实时 |
| SOLOv2 | 快 | 高 | 无需检测框 |
| Mask R-CNN | 慢 | 很高 | 最准确 |

```cpp
// 实时应用
auto model = SegmentationFactory::create_model(
    SegmentationFactory::YOLACT);

// 高精度
auto model = SegmentationFactory::create_model(
    SegmentationFactory::MASK_RCNN);
```

## 提高精度的技巧

### 1. 测试时增强（TTA）

```cpp
// 使用TTA提高精度
cv::Mat result = utils::PostProcessing::test_time_augmentation(
    model.get(), image, {"original", "flip", "rotate"});
```

### 2. 多尺度测试

```cpp
// 多尺度测试
cv::Mat result = utils::PostProcessing::multi_scale_test(
    model.get(), image, {0.75f, 1.0f, 1.25f});
```

### 3. CRF后处理

```cpp
// 使用CRF细化边界
cv::Mat refined = utils::PostProcessing::apply_crf(
    image, result.semantic_map, 5);
```

## 数据增强

```cpp
using namespace utils;

// 训练时使用数据增强
auto [aug_img, aug_mask] = DataAugmentation::random_horizontal_flip(
    image, mask, 0.5f);

aug_img = DataAugmentation::color_jitter(aug_img, 0.2f, 0.2f, 0.2f);

auto [final_img, final_mask] = DataAugmentation::elastic_transform(
    aug_img, aug_mask, 100.0f, 10.0f);
```

## 评估模型

```cpp
using namespace utils;

// 单张图像评估
float iou = SegmentationMetrics::compute_iou(pred_mask, gt_mask);
float dice = SegmentationMetrics::compute_dice(pred_mask, gt_mask);

std::cout << "IoU: " << iou << std::endl;
std::cout << "Dice: " << dice << std::endl;

// 批量评估
auto metrics = Evaluation::evaluate_batch(
    model.get(), test_images, ground_truths, num_classes);

std::cout << "Mean IoU: " << metrics.iou << std::endl;
std::cout << "Accuracy: " << metrics.accuracy << std::endl;
```

## 自定义管道

```cpp
// 创建自定义处理管道
SegmentationPipeline pipeline(std::move(model));

// 自定义预处理
pipeline.set_preprocessing([](const cv::Mat& img) {
    cv::Mat processed;
    // 你的预处理代码
    cv::GaussianBlur(img, processed, cv::Size(5, 5), 0);
    return processed;
});

// 自定义后处理
pipeline.set_postprocessing([](const SegmentationResult& result) {
    SegmentationResult processed = result;
    // 你的后处理代码
    processed.mask = remove_noise(processed.mask);
    return processed;
});

// 使用管道
auto result = pipeline.process(image);
```

## GPU加速

```cpp
// 启用GPU
SegmentationConfig config;
config.use_gpu = true;
model->set_config(config);

// 编译时启用CUDA
// cmake -DSEGMENTATION_USE_CUDA=ON ..
```

## 常见问题

### Q: 如何选择合适的模型？

**A:** 
- 实时应用：FCN、YOLACT
- 高精度：DeepLab v3+、Mask R-CNN
- 医学图像：U-Net、nnU-Net
- 自动驾驶：DeepLab v3+、Panoptic FPN

### Q: 如何提高分割精度？

**A:**
1. 使用更大的输入分辨率
2. 应用测试时增强（TTA）
3. 使用多尺度测试
4. 应用CRF后处理
5. 使用更深的backbone网络

### Q: 如何加速推理？

**A:**
1. 启用GPU加速
2. 使用更小的输入分辨率
3. 选择轻量级模型（FCN、YOLACT）
4. 使用模型量化
5. 批处理多张图像

### Q: 内存不足怎么办？

**A:**
1. 减小输入分辨率
2. 使用更小的batch size
3. 使用轻量级模型
4. 启用梯度检查点（训练时）

## 完整示例

```cpp
#include "segmentation/segmentation.hpp"
#include <iostream>

int main() {
    using namespace hala::segmentation;

    // 1. 加载图像
    cv::Mat image = cv::imread("image.jpg");
    
    // 2. 创建模型
    auto model = SegmentationFactory::create_model(
        SegmentationFactory::DEEPLAB_V3_PLUS);
    
    // 3. 配置
    SegmentationConfig config;
    config.num_classes = 21;
    config.input_height = 512;
    config.input_width = 512;
    config.use_gpu = true;
    model->set_config(config);
    
    // 4. 加载权重
    if (!model->load_model("deeplabv3plus.onnx")) {
        std::cerr << "Failed to load model" << std::endl;
        return 1;
    }
    
    // 5. 执行分割
    auto result = model->segment(image);
    
    // 6. 可视化
    cv::Mat vis = SegmentationVisualizer::visualize(image, result);
    cv::imshow("Segmentation Result", vis);
    cv::waitKey(0);
    
    // 7. 评估（如果有ground truth）
    cv::Mat gt = cv::imread("ground_truth.png", cv::IMREAD_GRAYSCALE);
    if (!gt.empty()) {
        float iou = SegmentationMetrics::compute_mean_iou(
            result.semantic_map, gt, config.num_classes);
        std::cout << "Mean IoU: " << iou << std::endl;
    }
    
    return 0;
}
```

## 下一步

- 查看 `examples/segmentation_examples.cpp` 了解更多示例
- 阅读 `README.md` 了解完整API文档
- 运行 `tests/segmentation_tests.cpp` 验证安装

## 获取帮助

- 查看示例代码
- 阅读API文档
- 提交Issue报告问题
