# HaLa视频理解和动作识别模块

完整的视频理解系统，包含视频特征提取、动作识别、目标检测和时序动作定位。

## 目录结构

```
video/
├── optical_flow.hpp/cpp              # 光流计算
├── action_recognition.hpp/cpp        # 动作识别
├── video_detection.hpp/cpp           # 视频目标检测
├── temporal_action_localization.hpp/cpp  # 时序动作定位
└── video_understanding.hpp/cpp       # 视频理解系统
```

## 主要功能

### 1. 光流计算 (optical_flow.hpp/cpp)

**光流方法：**
- Lucas-Kanade稠密光流
- Farneback光流
- TV-L1光流
- 稀疏光流跟踪

**特征提取：**
- HOF（光流直方图）
- MBH（运动边界直方图）
- 轨迹特征
- 光流统计特征

### 2. 动作识别 (action_recognition.hpp/cpp)

**模型架构：**
- Two-Stream Networks（双流网络）
- C3D（3D卷积网络）
- I3D（Inflated 3D ConvNets）
- SlowFast Networks
- TimeSformer（时空Transformer）
- Video Swin Transformer

**功能：**
- 视频级动作分类
- Top-K预测
- 多模型支持

### 3. 视频目标检测 (video_detection.hpp/cpp)

**检测方法：**
- Tube Proposal生成
- T-CNN（时序卷积网络）
- Flow-guided Feature Aggregation

**功能：**
- 时空管道（Tube）检测
- 多目标跟踪（MOT）
- 视频实例分割
- Tube NMS

### 4. 时序动作定位 (temporal_action_localization.hpp/cpp)

**定位方法：**
- SSN（Structured Segment Networks）
- BSN（Boundary Sensitive Network）
- BMN（Boundary Matching Network）
- G-TAD（Gaussian TAD）
- AFSD（Anchor-Free Single-shot Detector）

**功能：**
- 动作边界检测
- 时序提案生成
- Soft-NMS
- 视频摘要生成

### 5. 视频理解系统 (video_understanding.hpp/cpp)

**核心组件：**
- VideoPipeline（视频I/O）
- VideoUnderstandingSystem（统一接口）
- VideoAugmentation（数据增强）
- VideoFeatureExtractor（特征提取）
- VideoQualityAssessment（质量评估）
- VideoStabilization（视频稳定）

## 使用示例

### 基础使用

```cpp
#include "video/video_understanding.hpp"

using namespace hala::video;

// 创建视频理解系统
VideoUnderstandingSystem system;

// 配置模型
system.set_action_recognition_model(ActionRecognitionManager::ModelType::I3D);
system.set_detection_model(VideoObjectDetector::DetectorType::FLOW_GUIDED);
system.set_localization_model(TemporalActionLocalizationManager::ModelType::BMN);

// 加载类别
std::vector<std::string> action_classes = {"walking", "running", "jumping"};
system.load_action_classes(action_classes);

// 分析视频
auto result = system.analyze_video("video.mp4");

// 可视化结果
auto frames = pipeline.read_all_frames();
auto visualized = system.visualize_results(frames, result);

// 导出结果
std::string json = system.export_results_json(result, "video.mp4");
```

### 光流计算

```cpp
#include "video/optical_flow.hpp"

OpticalFlowComputer flow_computer(OpticalFlowMethod::FARNEBACK);

// 计算两帧之间的光流
auto flow_result = flow_computer.compute(prev_frame, curr_frame);

// 批量计算
auto flows = flow_computer.compute_video(frames);

// 可视化
cv::Mat flow_vis = flow_computer.visualize_flow(flow_result);

// 提取特征
OpticalFlowFeatureExtractor extractor;
auto hof = extractor.extract_hof(flow_result, 9);
auto mbh = extractor.extract_mbh(flow_result, 8);
```

### 动作识别

```cpp
#include "video/action_recognition.hpp"

// 创建管理器
ActionRecognitionManager manager(ActionRecognitionManager::ModelType::SLOWFAST);

// 加载类别
manager.load_class_names(class_names);
manager.set_top_k(5);

// 识别动作
auto result = manager.recognize(frames);

std::cout << "Predicted: " << result.class_name 
          << " (" << result.confidence << ")" << std::endl;

// Top-K结果
for (const auto& cls : result.top_k_classes) {
    std::cout << cls.name << ": " << cls.confidence << std::endl;
}
```

### 视频目标检测

```cpp
#include "video/video_detection.hpp"

VideoObjectDetector detector(VideoObjectDetector::DetectorType::TCNN);
detector.load_class_names(object_classes);
detector.set_confidence_threshold(0.5f);

// 检测
auto result = detector.detect(frames);

// 访问检测结果
for (const auto& tube : result.tubes) {
    std::cout << "Object: " << tube.class_name 
              << " from frame " << tube.start_frame 
              << " to " << tube.end_frame << std::endl;
}

// 多目标跟踪
MultiObjectTracker tracker;
auto tracks = tracker.track(result);
```

### 时序动作定位

```cpp
#include "video/temporal_action_localization.hpp"

TemporalActionLocalizationManager localizer(
    TemporalActionLocalizationManager::ModelType::BMN
);

localizer.load_class_names(action_classes);
localizer.set_confidence_threshold(0.5f);

// 定位动作
auto result = localizer.localize(frames, 25.0f);

// 访问动作片段
for (const auto& segment : result.segments) {
    std::cout << "Action: " << segment.class_name
              << " from " << segment.start_time << "s"
              << " to " << segment.end_time << "s"
              << " (confidence: " << segment.confidence << ")" << std::endl;
}

// 导出JSON
std::string json = localizer.export_results_json(result, "video.mp4");
```

### 视频数据增强

```cpp
#include "video/video_understanding.hpp"

VideoAugmentation augmentor;

// 时间增强
auto sampled = augmentor.temporal_sampling(frames, 16);
auto cropped = augmentor.temporal_crop(frames, 10, 32);

// 空间增强
auto resized = augmentor.resize(frames, 224, 224);
auto random_crop = augmentor.random_crop(frames, 224, 224);
auto flipped = augmentor.horizontal_flip(frames);

// 颜色增强
auto jittered = augmentor.color_jitter(frames, 0.2f, 0.2f, 0.2f);

// 随机组合增强
auto augmented = augmentor.random_augment(frames);
```

### 视频质量评估

```cpp
#include "video/video_understanding.hpp"

VideoQualityAssessment qa;

// 评估视频质量
auto metrics = qa.assess_quality(frames);

std::cout << "Sharpness: " << metrics.sharpness << std::endl;
std::cout << "Brightness: " << metrics.brightness << std::endl;
std::cout << "Contrast: " << metrics.contrast << std::endl;
std::cout << "Colorfulness: " << metrics.colorfulness << std::endl;
std::cout << "Overall Quality: " << metrics.overall_quality << std::endl;

// 检测模糊帧
auto blurry_frames = qa.detect_blurry_frames(frames, 100.0f);

// 检测曝光问题
auto exposure_issues = qa.detect_exposure_issues(frames);
```

### 视频稳定化

```cpp
#include "video/video_understanding.hpp"

VideoStabilization stabilizer;

// 稳定视频
auto stabilized_frames = stabilizer.stabilize(frames);

// 保存稳定后的视频
VideoPipeline pipeline;
pipeline.save_video("stabilized.mp4", stabilized_frames, 25.0);
```

### 视频摘要

```cpp
#include "video/temporal_action_localization.hpp"

VideoSummarization summarizer;

// 生成摘要（保留15%的内容）
auto summary = summarizer.generate_summary(frames, 0.15f);

// 获取关键帧
std::cout << "Selected " << summary.selected_frames.size() 
          << " key frames" << std::endl;

// 提取关键帧
std::vector<cv::Mat> key_frames;
for (int idx : summary.selected_frames) {
    key_frames.push_back(frames[idx]);
}
```

## 技术特点

### 1. 多模型支持
- 支持多种SOTA动作识别模型
- 灵活的模型切换机制
- 统一的接口设计

### 2. 高效处理
- 批量处理支持
- 光流加速
- 特征缓存

### 3. 完整功能
- 端到端视频理解
- 从特征提取到结果导出
- 丰富的可视化工具

### 4. 模块化设计
- 独立的功能模块
- 易于扩展和维护
- 清晰的依赖关系

## 性能优化建议

1. **使用GPU加速**：光流计算和深度学习推理
2. **批处理**：同时处理多个视频片段
3. **特征缓存**：避免重复计算
4. **多线程**：并行处理独立任务
5. **降采样**：根据需求调整帧率和分辨率

## 依赖项

- OpenCV 4.x（视频I/O、图像处理）
- C++17标准库
- 深度学习框架（可选，用于模型推理）

## 应用场景

- 视频监控分析
- 体育视频分析
- 视频内容理解
- 自动视频编辑
- 行为识别
- 异常检测
- 视频检索
- 智能视频摘要

## 未来扩展

- [ ] 集成深度学习推理引擎
- [ ] 添加更多SOTA模型
- [ ] 实时视频流处理
- [ ] 分布式视频处理
- [ ] 视频-文本多模态理解
- [ ] 3D动作识别
- [ ] 视频生成和编辑
