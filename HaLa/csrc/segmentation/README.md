# HaLa图像分割模块

完整的图像分割解决方案，支持语义分割、实例分割、全景分割和医学图像分割。

## 目录结构

```
segmentation/
├── segmentation_base.hpp           # 分割基类和通用结构
├── segmentation.hpp                # 主头文件和工厂类
├── semantic/                       # 语义分割
│   ├── fcn.hpp                    # FCN (全卷积网络)
│   ├── unet.hpp                   # U-Net
│   ├── deeplab.hpp                # DeepLab v3/v3+ 和 PSPNet
├── instance/                       # 实例分割
│   ├── mask_rcnn.hpp              # Mask R-CNN
│   ├── solov2.hpp                 # SOLOv2 和 Mask2Former
├── panoptic/                       # 全景分割
│   └── panoptic_segmentation.hpp  # Panoptic FPN 和 Panoptic-DeepLab
├── medical/                        # 医学图像分割
│   └── medical_segmentation.hpp   # 3D U-Net, V-Net, Attention U-Net, nnU-Net
├── applications/                   # 应用场景
│   └── segmentation_applications.hpp  # 自动驾驶、医学影像、遥感、视频分割
├── utils/                          # 工具函数
│   └── segmentation_utils.hpp     # 数据增强、损失函数、后处理、评估
├── examples/                       # 示例代码
│   ├── segmentation_examples.cpp
│   └── CMakeLists.txt
└── CMakeLists.txt
```

## 功能特性

### 1. 语义分割

#### FCN (全卷积网络)
- 支持VGG16、VGG19、ResNet50、ResNet101骨干网络
- FCN-32s、FCN-16s、FCN-8s变体
- 跳跃连接和上采样

#### U-Net
- 编码器-解码器架构
- 跳跃连接
- 可配置深度和滤波器数量
- 批归一化和Dropout支持

#### DeepLab v3/v3+
- 空洞卷积（Atrous Convolution）
- ASPP（Atrous Spatial Pyramid Pooling）
- 多种骨干网络：ResNet、Xception、MobileNet
- 可配置输出步长（8或16）

#### PSPNet
- 金字塔池化模块
- 多尺度特征融合
- 场景解析优化

### 2. 实例分割

#### Mask R-CNN
- Faster R-CNN + 掩码分支
- FPN多尺度特征
- ROI Align
- 精确的实例掩码预测

#### YOLACT
- 实时实例分割
- 原型掩码 + 掩码系数
- 快速NMS

#### SOLOv2
- 基于位置的实例分割
- 动态卷积核预测
- Matrix NMS
- 无需检测框

#### Mask2Former
- 统一的掩码分类架构
- Transformer解码器
- 适用于语义、实例和全景分割

### 3. 全景分割

#### Panoptic FPN
- 结合语义和实例分割
- 统一的全景表示
- 物体（things）和背景（stuff）融合

#### Panoptic-DeepLab
- 端到端全景分割
- 实例中心预测
- 像素分组机制

### 4. 医学图像分割

#### 3D U-Net
- 3D卷积网络
- 体积数据处理
- 医学影像优化

#### V-Net
- 残差连接
- Dice损失优化
- 3D医学图像分割

#### Attention U-Net
- 注意力门机制
- 自动特征选择
- 提高分割精度

#### nnU-Net
- 自适应网络配置
- 自动超参数优化
- 医学图像分割框架

### 5. 应用场景

#### 自动驾驶场景分割
- 道路和可行驶区域检测
- 车道线检测
- 车辆和行人检测
- 自由空间计算
- 路径规划辅助

#### 医学影像分割
- 器官分割
- 肿瘤检测
- 血管分割
- 体积测量
- 多模态支持（CT、MRI、X-Ray等）

#### 遥感图像分割
- 土地覆盖分类
- 建筑物提取
- 道路提取
- 变化检测
- 面积统计

#### 视频分割
- 时间一致性
- 对象跟踪
- 掩码传播
- 交互式分割

### 6. 工具函数

#### 数据增强
- 随机翻转、旋转、缩放
- 随机裁剪
- 颜色抖动
- 弹性变形

#### 损失函数
- Dice损失
- Focal损失
- Tversky损失
- 边界损失

#### 后处理
- CRF（条件随机场）
- 测试时增强（TTA）
- 多尺度测试
- 形态学操作

#### 评估指标
- IoU（交并比）
- Dice系数
- 像素准确率
- 混淆矩阵
- Hausdorff距离

## 使用示例

### 基本语义分割

```cpp
#include "segmentation/segmentation.hpp"

using namespace hala::segmentation;

// 加载图像
cv::Mat image = cv::imread("image.jpg");

// 创建模型
auto model = SegmentationFactory::create_model(
    SegmentationFactory::DEEPLAB_V3_PLUS);

// 配置
SegmentationConfig config;
config.num_classes = 21;
config.input_height = 512;
config.input_width = 512;
config.use_gpu = true;
model->set_config(config);

// 加载权重
model->load_model("deeplabv3plus.onnx");

// 执行分割
auto result = model->segment(image);

// 可视化
cv::Mat vis = SegmentationVisualizer::visualize(image, result);
cv::imshow("Result", vis);
```

### 实例分割

```cpp
// 创建Mask R-CNN模型
auto model = SegmentationFactory::create_model(
    SegmentationFactory::MASK_RCNN);

// 配置
SegmentationConfig config;
config.num_classes = 80;
config.confidence_threshold = 0.7f;
config.nms_threshold = 0.5f;
model->set_config(config);

// 执行分割
auto result = model->segment(image);

// 访问结果
for (size_t i = 0; i < result.bboxes.size(); ++i) {
    std::cout << "Instance " << i << ": "
              << "Class " << result.class_ids[i]
              << ", Score " << result.scores[i] << std::endl;
}
```

### 医学图像分割

```cpp
// 创建U-Net模型
auto model = SegmentationFactory::create_model(
    SegmentationFactory::UNET);

// 执行分割
auto result = model->segment(medical_image);

// 后处理
result.mask = medical::MedicalSegmentationUtils::remove_small_components(
    result.mask, 100);
result.mask = medical::MedicalSegmentationUtils::morphological_postprocess(
    result.mask);

// 计算Dice系数
float dice = SegmentationMetrics::compute_dice(result.mask, ground_truth);
```

### 自动驾驶场景分析

```cpp
// 创建自动驾驶分割系统
applications::AutonomousDrivingSegmentation driving_seg;

// 场景理解
auto scene = driving_seg.analyze_scene(image);

// 访问结果
std::cout << "Vehicles: " << scene.vehicles.size() << std::endl;
std::cout << "Pedestrians: " << scene.pedestrians.size() << std::endl;
std::cout << "Lane lines: " << scene.lane_lines.size() << std::endl;

// 计算自由空间
cv::Mat free_space = driving_seg.compute_free_space(scene);
```

### 数据增强

```cpp
using namespace utils;

// 随机水平翻转
auto [flipped_img, flipped_mask] = 
    DataAugmentation::random_horizontal_flip(image, mask, 0.5f);

// 随机旋转
auto [rotated_img, rotated_mask] = 
    DataAugmentation::random_rotation(image, mask, 30.0f);

// 弹性变形
auto [elastic_img, elastic_mask] = 
    DataAugmentation::elastic_transform(image, mask, 100.0f, 10.0f);
```

### 测试时增强

```cpp
// TTA预测
cv::Mat tta_result = utils::PostProcessing::test_time_augmentation(
    model.get(), image, {"original", "flip", "rotate"});

// 多尺度测试
cv::Mat multiscale_result = utils::PostProcessing::multi_scale_test(
    model.get(), image, {0.75f, 1.0f, 1.25f});
```

### 批量评估

```cpp
// 批量评估
auto metrics = utils::Evaluation::evaluate_batch(
    model.get(), images, ground_truths, num_classes);

std::cout << "Mean IoU: " << metrics.iou << std::endl;
std::cout << "Accuracy: " << metrics.accuracy << std::endl;
```

### 分割管道

```cpp
// 创建管道
SegmentationPipeline pipeline(std::move(model));

// 设置预处理
pipeline.set_preprocessing([](const cv::Mat& img) {
    cv::Mat preprocessed;
    cv::GaussianBlur(img, preprocessed, cv::Size(5, 5), 0);
    return preprocessed;
});

// 设置后处理
pipeline.set_postprocessing([](const SegmentationResult& result) {
    SegmentationResult processed = result;
    processed.mask = remove_small_components(processed.mask, 50);
    return processed;
});

// 执行管道
auto result = pipeline.process(image);
```

### 便捷函数

```cpp
// 快速语义分割
auto result = convenience::semantic_segment(
    image, "deeplab_v3_plus", "model.onnx");

// 快速实例分割
auto result = convenience::instance_segment(
    image, "mask_rcnn", "model.onnx");

// 快速全景分割
auto result = convenience::panoptic_segment(
    image, "panoptic_fpn", "model.onnx");
```

## 编译

```bash
mkdir build
cd build
cmake ..
make
```

### 编译选项

- `SEGMENTATION_USE_CUDA`: 启用CUDA支持
- `BUILD_SEGMENTATION_EXAMPLES`: 编译示例程序
- `BUILD_SEGMENTATION_TESTS`: 编译测试

```bash
cmake -DSEGMENTATION_USE_CUDA=ON \
      -DBUILD_SEGMENTATION_EXAMPLES=ON \
      -DBUILD_SEGMENTATION_TESTS=ON ..
```

## 依赖

- OpenCV 4.x（必需）
- CUDA（可选，用于GPU加速）
- C++17编译器

## 支持的模型格式

- ONNX
- TensorFlow
- PyTorch（通过ONNX）
- Caffe

## 性能优化

1. **GPU加速**: 使用CUDA后端加速推理
2. **批处理**: 批量处理多张图像
3. **模型量化**: 支持INT8量化
4. **多线程**: 并行处理多个任务
5. **内存优化**: 高效的内存管理

## 评估指标

- **IoU (Intersection over Union)**: 交并比
- **Dice Coefficient**: Dice系数
- **Pixel Accuracy**: 像素准确率
- **Mean IoU**: 平均IoU
- **Hausdorff Distance**: Hausdorff距离（医学图像）

## 应用领域

1. **自动驾驶**: 场景理解、路径规划
2. **医学影像**: 器官分割、肿瘤检测
3. **遥感**: 土地分类、变化检测
4. **视频分析**: 对象跟踪、场景理解
5. **工业检测**: 缺陷检测、质量控制
6. **农业**: 作物分割、病害检测

## 许可证

本模块是HaLa项目的一部分，遵循项目许可证。

## 贡献

欢迎贡献代码、报告问题或提出改进建议。

## 参考文献

1. FCN: Long et al. "Fully Convolutional Networks for Semantic Segmentation" (CVPR 2015)
2. U-Net: Ronneberger et al. "U-Net: Convolutional Networks for Biomedical Image Segmentation" (MICCAI 2015)
3. DeepLab: Chen et al. "Encoder-Decoder with Atrous Separable Convolution for Semantic Image Segmentation" (ECCV 2018)
4. Mask R-CNN: He et al. "Mask R-CNN" (ICCV 2017)
5. SOLOv2: Wang et al. "SOLOv2: Dynamic and Fast Instance Segmentation" (NeurIPS 2020)
6. Panoptic FPN: Kirillov et al. "Panoptic Feature Pyramid Networks" (CVPR 2019)
7. nnU-Net: Isensee et al. "nnU-Net: a self-configuring method for deep learning-based biomedical image segmentation" (Nature Methods 2021)
