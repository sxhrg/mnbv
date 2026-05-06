# HaLa异常检测模块

完整的异常检测和离群点分析系统，支持统计方法、机器学习、深度学习和时间序列异常检测。

## 功能特性

### 统计方法
- **Z-Score检测**: 基于标准差的异常检测
- **IQR检测**: 四分位距方法
- **Grubbs检验**: 单个离群值检测
- **Dixon检验**: 小样本离群值检测
- **马氏距离**: 多变量异常检测

### 机器学习方法
- **孤立森林 (Isolation Forest)**: 基于树的异常检测
- **One-Class SVM**: 支持向量机异常检测
- **LOF (局部离群因子)**: 基于密度的异常检测
- **DBSCAN**: 基于聚类的异常检测
- **K-means**: 基于距离的异常检测

### 深度学习方法
- **Autoencoder**: 重构误差异常检测
- **VAE**: 变分自编码器异常检测
- **GAN**: 生成对抗网络异常检测
- **LSTM**: 时间序列异常检测
- **Transformer**: 注意力机制异常检测

### 时间序列异常
- **变点检测**: CUSUM方法
- **季节性分解**: 趋势、季节性、残差分解
- **ARIMA残差**: 基于ARIMA模型的异常检测
- **趋势异常**: 局部趋势变化检测
- **周期异常**: 周期性模式异常检测

### 应用场景
- **网络入侵检测**: 检测异常网络流量
- **欺诈检测**: 识别欺诈交易
- **设备故障检测**: 预测设备故障
- **质量控制**: 产品质量异常检测
- **日志异常检测**: 系统日志异常分析

## 使用示例

### 基本使用

```cpp
#include "anomaly_detection.hpp"

using namespace hala::anomaly;

// 1. 统计方法 - Z-Score检测
ZScoreDetector z_detector(3.0);  // 3倍标准差阈值
auto result = z_detector.detect(data);

// 2. 机器学习 - 孤立森林
IsolationForest iso_forest(100, 256, 10);
iso_forest.set_contamination(0.05);  // 5%异常率
iso_forest.fit(training_data);
auto result = iso_forest.detect(test_data);

// 3. 深度学习 - Autoencoder
AutoencoderDetector ae_detector(10, 100, 0.01);
ae_detector.fit(training_data);
auto result = ae_detector.detect(test_data);

// 4. 时间序列 - 综合检测
TimeSeriesAnomalyDetector ts_detector(24, 3.0);  // 24小时周期
auto result = ts_detector.detect(timeseries_data);
```

### 集成检测器

```cpp
// 创建集成检测器
EnsembleAnomalyDetector ensemble;
ensemble.add_detector(std::make_unique<ZScoreDetector>(3.0), 1.0);
ensemble.add_detector(std::make_unique<IsolationForest>(100), 2.0);
ensemble.add_detector(std::make_unique<LOFDetector>(20), 1.5);

ensemble.set_voting_strategy("weighted_average");
ensemble.set_contamination(0.05);

ensemble.fit(training_data);
auto result = ensemble.detect(test_data);
```

### 检测管道

```cpp
// 配置管道
AnomalyDetectionPipeline::PipelineConfig config;
config.normalize = true;
config.use_ensemble = true;
config.detector_types = {
    AnomalyDetectorFactory::DetectorType::ISOLATION_FOREST,
    AnomalyDetectorFactory::DetectorType::LOF,
    AnomalyDetectorFactory::DetectorType::KMEANS
};

// 创建管道
AnomalyDetectionPipeline pipeline(config);
pipeline.train(training_data);
auto result = pipeline.detect(test_data);

// 保存/加载模型
pipeline.save_model("model.bin");
pipeline.load_model("model.bin");
```

### 应用场景示例

#### 网络入侵检测

```cpp
#include "applications.hpp"

using namespace hala::anomaly::applications;

NetworkIntrusionDetector nid;

// 训练
std::vector<NetworkIntrusionDetector::NetworkPacket> normal_traffic;
// ... 填充正常流量数据
nid.train(normal_traffic);

// 检测
std::vector<NetworkIntrusionDetector::NetworkPacket> current_traffic;
// ... 填充当前流量数据
auto result = nid.detect_intrusion(current_traffic);

// 获取入侵
auto intrusions = nid.get_intrusions(current_traffic, result);
```

#### 欺诈检测

```cpp
FraudDetector fraud_detector;

// 训练
std::vector<FraudDetector::Transaction> normal_transactions;
fraud_detector.train(normal_transactions);

// 检测
std::vector<FraudDetector::Transaction> transactions;
auto result = fraud_detector.detect_fraud(transactions);

// 计算风险分数
double risk_score = fraud_detector.calculate_risk_score(transaction);
```

#### 设备故障检测

```cpp
EquipmentFailureDetector efd;

// 训练
std::vector<EquipmentFailureDetector::SensorReading> normal_readings;
efd.train(normal_readings);

// 检测
std::vector<EquipmentFailureDetector::SensorReading> current_readings;
auto result = efd.detect_failures(current_readings);

// 获取警告
auto warnings = efd.get_warnings(current_readings, result);
for (const auto& warning : warnings) {
    std::cout << "Severity: " << warning.severity << "\n";
    std::cout << "Abnormal sensors: ";
    for (const auto& sensor : warning.abnormal_sensors) {
        std::cout << sensor << " ";
    }
    std::cout << "\n";
}
```

#### 质量控制

```cpp
QualityControlDetector qc_detector(3.0);

// 设置规格
std::vector<QualityControlDetector::ProductMeasurement> reference_products;
qc_detector.set_specifications(reference_products);

// 检测
std::vector<QualityControlDetector::ProductMeasurement> products;
auto result = qc_detector.inspect_products(products);

// 生成缺陷报告
auto reports = qc_detector.generate_defect_reports(products, result);
for (const auto& report : reports) {
    std::cout << "Product " << report.product_index << ": "
              << report.quality_grade << "\n";
    for (size_t i = 0; i < report.defect_types.size(); ++i) {
        std::cout << "  - " << report.defect_types[i]
                  << " (deviation: " << report.deviation_scores[i] << ")\n";
    }
}
```

#### 日志异常检测

```cpp
LogAnomalyDetector log_detector;

// 训练
std::vector<LogAnomalyDetector::LogEntry> normal_logs;
log_detector.train(normal_logs);

// 检测
std::vector<LogAnomalyDetector::LogEntry> logs;
auto result = log_detector.detect_anomalies(logs);

// 获取异常日志
auto anomalous_logs = log_detector.get_anomalous_logs(logs, result);
for (const auto& anom : anomalous_logs) {
    std::cout << "Type: " << anom.anomaly_type << "\n";
    std::cout << "Description: " << anom.description << "\n";
    std::cout << "Score: " << anom.anomaly_score << "\n";
}

// 统计
auto stats = log_detector.get_anomaly_statistics(anomalous_logs);
```

### 时间序列异常检测

```cpp
// 变点检测
ChangepointDetector cp_detector(2.0, 10);
auto changepoints = cp_detector.detect(timeseries_data);

// 季节性分解
SeasonalDecomposition decomp(24);  // 24小时周期
auto decomp_result = decomp.decompose(timeseries_data);
// 访问: decomp_result.trend, decomp_result.seasonal, decomp_result.residual

// ARIMA残差检测
ARIMAResidualDetector arima_detector(1, 1, 1, 3.0);
auto result = arima_detector.detect(timeseries_data);

// 趋势异常检测
TrendAnomalyDetector trend_detector(20, 2.0);
auto result = trend_detector.detect(timeseries_data);

// 周期异常检测
PeriodicAnomalyDetector periodic_detector(24, 3.0);
auto result = periodic_detector.detect(timeseries_data);
```

### 评估检测性能

```cpp
// 准备真实标签
std::vector<bool> ground_truth = {false, false, true, false, ...};

// 评估
auto metrics = AnomalyDetectionEvaluator::evaluate(result, ground_truth);

// 打印指标
AnomalyDetectionEvaluator::print_metrics(metrics);

// 输出:
// Precision: 0.85
// Recall: 0.78
// F1-Score: 0.81
// Accuracy: 0.92
```

## 结果结构

```cpp
struct AnomalyResult {
    std::vector<bool> is_anomaly;          // 是否为异常点
    std::vector<double> scores;             // 异常分数
    std::vector<size_t> anomaly_indices;   // 异常点索引
    double threshold;                       // 阈值
    std::string method;                     // 检测方法
};

struct TimeSeriesAnomalyResult : public AnomalyResult {
    std::vector<size_t> changepoints;      // 变点位置
    std::vector<double> trend;             // 趋势分量
    std::vector<double> seasonal;          // 季节性分量
    std::vector<double> residual;          // 残差分量
};
```

## 检测器工厂

```cpp
// 使用工厂创建检测器
auto detector = AnomalyDetectorFactory::create(
    AnomalyDetectorFactory::DetectorType::ISOLATION_FOREST
);

// 可用类型:
// - Z_SCORE
// - IQR
// - GRUBBS
// - MAHALANOBIS
// - ISOLATION_FOREST
// - LOF
// - DBSCAN
// - KMEANS
// - AUTOENCODER
// - VAE
// - LSTM
// - TRANSFORMER
// - TIMESERIES
```

## 编译和测试

```bash
# 编译
mkdir build && cd build
cmake ..
make

# 运行测试
./test_anomaly_detection
```

## 性能优化建议

1. **数据预处理**: 标准化数据可以提高检测性能
2. **参数调优**: 根据具体应用调整contamination参数
3. **集成方法**: 使用多个检测器的集成可以提高鲁棒性
4. **特征工程**: 提取有意义的特征可以显著提高检测准确率
5. **增量学习**: 对于流数据，考虑使用在线学习方法

## 算法选择指南

| 场景 | 推荐算法 | 原因 |
|------|---------|------|
| 小数据集 | Z-Score, IQR | 简单高效 |
| 大数据集 | Isolation Forest | 可扩展性好 |
| 高维数据 | Mahalanobis, Autoencoder | 处理维度诅咒 |
| 时间序列 | LSTM, Transformer | 捕获时间依赖 |
| 实时检测 | Z-Score, LOF | 计算快速 |
| 高精度要求 | Ensemble | 多模型融合 |

## 注意事项

1. 异常检测是无监督学习，需要合理设置contamination参数
2. 不同算法适用于不同类型的异常
3. 建议使用集成方法提高检测鲁棒性
4. 时间序列数据需要考虑趋势和季节性
5. 深度学习方法需要足够的训练数据

## 与ML模块集成

异常检测模块与HaLa的机器学习模块无缝集成，可以使用ML模块的优化器、损失函数等组件。

```cpp
// 使用ML模块的优化器训练深度学习检测器
#include "../ml/optimizers.hpp"

AutoencoderDetector detector(10, 100, 0.01);
// 可以集成ML模块的Adam、RMSprop等优化器
```

## 许可证

本模块是HaLa项目的一部分，遵循项目许可证。
