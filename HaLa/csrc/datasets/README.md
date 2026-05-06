# HaLa Dataset Management System

完整的数据集管理和加载器系统，支持多种数据格式和预处理操作。

## 目录结构

```
datasets/
├── dataset_base.h           # 数据集基类和注册系统
├── dataset_loader.h         # 批处理数据加载器
├── dataset_cache.h          # 数据集缓存和下载管理
├── preprocessing.h          # 数据预处理工具
├── augmentation.h          # 数据增强
├── splitter.h              # 数据集分割
├── io.h                    # 数据格式读写
├── standard_datasets.h     # 标准数据集实现
├── test_datasets.cpp       # 测试程序
└── CMakeLists.txt          # 构建配置
```

## 核心功能

### 1. 数据集管理 (dataset_base.h)

- **数据集注册系统**: 自动注册和发现数据集
- **元数据管理**: 版本、描述、许可证等信息
- **统一接口**: 所有数据集实现相同的接口
- **迭代器支持**: 支持范围for循环

```cpp
// 注册数据集
REGISTER_DATASET("mnist", MNISTDataset);

// 创建数据集
auto& registry = DatasetRegistry::instance();
auto dataset = registry.create("mnist", config);

// 使用数据集
for (auto sample : *dataset) {
    // 处理样本
}
```

### 2. 数据加载器 (dataset_loader.h)

- **批处理加载**: 自动分批加载数据
- **数据打乱**: 支持随机打乱
- **并行加载**: 多线程预加载
- **预取机制**: 提前加载下一批数据

```cpp
BatchConfig config;
config.batch_size = 32;
config.shuffle = true;
config.num_workers = 4;

DataLoader<std::vector<double>> loader(dataset, config);

for (auto& batch : loader) {
    // 训练模型
}
```

### 3. 缓存管理 (dataset_cache.h)

- **自动下载**: 首次使用时自动下载数据集
- **本地缓存**: 避免重复下载
- **哈希验证**: 确保数据完整性
- **版本管理**: 支持多版本共存

```cpp
auto& cache = DatasetCache::instance();

// 设置缓存目录
cache.set_cache_dir("/path/to/cache");

// 下载数据集
cache.download_dataset(url, "mnist", "1.0", expected_hash);

// 检查缓存
if (cache.is_cached("mnist")) {
    // 使用缓存的数据
}
```

### 4. 数据预处理 (preprocessing.h)

#### 归一化和标准化
- Min-Max归一化
- Z-score标准化
- 鲁棒缩放（基于中位数和IQR）

#### 缺失值处理
- 均值填充
- 中位数填充
- 前向/后向填充
- 常数填充

#### 异常值处理
- IQR方法检测
- 边界值替换
- 异常值移除

#### 特征工程
- 对数变换
- Box-Cox变换
- 多项式特征生成

```cpp
// 归一化
auto normalized = Preprocessor::normalize(data);

// 标准化
auto standardized = Preprocessor::standardize(data);

// 处理缺失值
auto imputed = Preprocessor::impute_missing(
    data, 
    Preprocessor::ImputeStrategy::MEAN
);

// 检测异常值
auto outliers = Preprocessor::detect_outliers(data, 1.5);

// 多项式特征
auto poly_features = Preprocessor::polynomial_features(data, 2);
```

### 5. 数据增强 (augmentation.h)

#### 图像增强
- 随机翻转（水平/垂直）
- 随机旋转
- 随机裁剪
- 亮度/对比度调整
- 高斯噪声
- 随机擦除

#### 时间序列增强
- 时间扭曲
- 幅度缩放
- 时间偏移
- 窗口切片

#### 文本增强
- 同义词替换
- 随机插入
- 随机删除
- 随机交换

```cpp
// 图像增强
auto flipped = ImageAugmentation::random_horizontal_flip(
    image, height, width, channels, 0.5
);

auto rotated = ImageAugmentation::random_rotation(
    image, height, width, channels, 30.0
);

auto noisy = ImageAugmentation::add_gaussian_noise(
    image, 0.0, 0.01
);

// 时间序列增强
auto scaled = TimeSeriesAugmentation::magnitude_scaling(series, 0.1);
auto shifted = TimeSeriesAugmentation::time_shift(series, 10);
```

### 6. 数据分割 (splitter.h)

#### 基本分割
- 训练/测试分割
- 训练/验证/测试分割
- 时间序列分割（保持顺序）

#### 交叉验证
- K折交叉验证
- 分层K折交叉验证
- 时间序列交叉验证
- 留一法（LOO）
- 留P法（LPO）
- 分组K折

#### 分层抽样
- 保持类别比例
- 适用于不平衡数据集

```cpp
// 简单分割
auto [train_idx, test_idx] = DatasetSplitter::train_test_split(
    dataset_size, 0.8, true, 42
);

// 三路分割
auto [train_idx, val_idx, test_idx] = 
    DatasetSplitter::train_val_test_split(dataset_size, 0.7, 0.15);

// K折交叉验证
auto folds = DatasetSplitter::k_fold_split(dataset_size, 5);

// 分层分割
auto [train_idx, test_idx] = DatasetSplitter::stratified_split(
    labels, 0.8, 42
);

// 时间序列分割
auto splits = DatasetSplitter::time_series_cv_split(
    dataset_size, 5, test_size, gap
);
```

### 7. 数据格式支持 (io.h)

#### CSV/TSV
- 读取和写入
- 自动类型推断
- 表头支持

#### HDF5
- 多维数组读写
- 数据集列表
- 高效存储

#### 内存映射
- 大文件高效访问
- 零拷贝读取
- 跨平台支持

```cpp
// CSV读写
CSVReader reader("data.csv", ',', true);
std::vector<std::vector<double>> data;
std::vector<std::string> headers;
reader.read(data, headers);

CSVWriter writer("output.csv");
writer.write(data, headers);

// HDF5读写
HDF5Reader h5_reader("data.h5");
h5_reader.read_dataset("dataset_name", data);

HDF5Writer h5_writer("output.h5");
h5_writer.write_dataset("dataset_name", data);

// 内存映射
MemoryMappedReader mmap_reader("large_file.bin");
if (mmap_reader.open()) {
    const void* data = mmap_reader.data();
    size_t size = mmap_reader.size();
    // 使用数据
}
```

### 8. 标准数据集 (standard_datasets.h)

#### 已实现的数据集
- **MNIST**: 手写数字识别（28x28灰度图像）
- **CIFAR-10**: 图像分类（32x32彩色图像）
- **Iris**: 鸢尾花分类（4个特征）
- **Boston Housing**: 房价预测（13个特征）

#### 自动下载
- 首次使用时自动下载
- 本地缓存
- 哈希验证

```cpp
// 加载MNIST
std::unordered_map<std::string, std::string> config;
config["train"] = "true";
auto mnist = DatasetRegistry::instance().create("mnist", config);

// 加载CIFAR-10
config["train"] = "false";
auto cifar10 = DatasetRegistry::instance().create("cifar10", config);

// 加载Iris
auto iris = DatasetRegistry::instance().create("iris");
```

## 使用示例

### 完整的训练流程

```cpp
#include "datasets/standard_datasets.h"
#include "datasets/dataset_loader.h"
#include "datasets/preprocessing.h"
#include "datasets/augmentation.h"
#include "datasets/splitter.h"

// 1. 加载数据集
auto& registry = DatasetRegistry::instance();
std::unordered_map<std::string, std::string> config;
config["train"] = "true";
auto dataset = registry.create("mnist", config);

// 2. 数据预处理
dataset->transform([](const std::vector<double>& data) {
    return Preprocessor::standardize(data);
});

// 3. 数据分割
auto [train_idx, val_idx] = DatasetSplitter::train_test_split(
    dataset->size(), 0.8, true, 42
);

// 4. 创建数据加载器
BatchConfig batch_config;
batch_config.batch_size = 32;
batch_config.shuffle = true;
batch_config.num_workers = 4;

DataLoader<std::vector<double>> train_loader(dataset, batch_config);

// 5. 训练循环
for (int epoch = 0; epoch < num_epochs; ++epoch) {
    for (auto& batch : train_loader) {
        // 数据增强
        for (auto& image : batch.data) {
            image = ImageAugmentation::random_horizontal_flip(
                image, 28, 28, 1, 0.5
            );
            image = ImageAugmentation::add_gaussian_noise(
                image, 0.0, 0.01
            );
        }

        // 训练模型
        // model.train(batch.data, batch.labels);
    }
}
```

### 自定义数据集

```cpp
class CustomDataset : public Dataset<std::vector<double>> {
public:
    CustomDataset(const std::string& filepath) {
        // 加载数据
        load_data(filepath);
    }

    size_t size() const override {
        return data_.size();
    }

    Sample<std::vector<double>> get(size_t index) const override {
        Sample<std::vector<double>> sample;
        sample.data = data_[index];
        sample.label = labels_[index];
        return sample;
    }

    DatasetMetadata metadata() const override {
        DatasetMetadata meta;
        meta.name = "Custom Dataset";
        meta.version = "1.0";
        meta.num_samples = data_.size();
        return meta;
    }

    void transform(std::function<std::vector<double>(
        const std::vector<double>&)> func) override {
        for (auto& d : data_) {
            d = func(d);
        }
    }

private:
    void load_data(const std::string& filepath) {
        // 实现数据加载逻辑
    }

    std::vector<std::vector<double>> data_;
    std::vector<std::vector<double>> labels_;
};

// 注册自定义数据集
REGISTER_DATASET("custom", CustomDataset);
```

## 性能优化

### 内存优化
- 延迟加载：只在需要时加载数据
- 内存映射：大文件零拷贝访问
- 批处理：减少内存分配次数

### 并行加载
- 多线程预加载
- 预取队列
- 异步I/O

### 缓存策略
- 本地磁盘缓存
- 避免重复下载
- 增量更新

## 依赖项

- **C++20**: 现代C++特性
- **libcurl**: HTTP下载
- **OpenSSL**: 哈希计算
- **HDF5**: 科学数据格式
- **CMake**: 构建系统

## 编译

```bash
mkdir build && cd build
cmake .. -DBUILD_TESTS=ON
cmake --build .
```

## 测试

```bash
./test_datasets
```

## 扩展性

系统设计高度模块化，易于扩展：

1. **添加新数据集**: 继承`Dataset`类并注册
2. **添加新格式**: 实现新的Reader/Writer类
3. **添加新增强**: 扩展Augmentation类
4. **添加新预处理**: 扩展Preprocessor类

## 最佳实践

1. **使用缓存**: 避免重复下载大型数据集
2. **数据增强**: 提高模型泛化能力
3. **交叉验证**: 更准确的模型评估
4. **预处理**: 标准化输入数据
5. **批处理**: 提高训练效率
6. **并行加载**: 减少I/O等待时间

## 注意事项

- 大型数据集首次加载需要下载时间
- 内存映射适用于大文件但需要足够的虚拟内存
- 数据增强会增加计算开销
- 并行加载需要考虑线程安全

## 许可证

遵循HaLa项目的整体许可证。
