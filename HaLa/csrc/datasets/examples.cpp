#include "datasets/standard_datasets.h"
#include "datasets/dataset_loader.h"
#include "datasets/preprocessing.h"
#include "datasets/augmentation.h"
#include "datasets/splitter.h"
#include <iostream>
#include <chrono>

using namespace hala::datasets;

// 示例1: 基本数据集加载和使用
void example_basic_loading() {
    std::cout << "=== Example 1: Basic Dataset Loading ===" << std::endl;

    // 获取数据集注册表
    auto& registry = DatasetRegistry::instance();

    // 列出所有可用数据集
    auto available = registry.list_datasets();
    std::cout << "Available datasets: ";
    for (const auto& name : available) {
        std::cout << name << " ";
    }
    std::cout << "\n" << std::endl;

    // 加载Iris数据集
    std::unordered_map<std::string, std::string> config;
    auto dataset = registry.create("iris", config);

    // 显示元数据
    auto meta = dataset->metadata();
    std::cout << "Dataset: " << meta.name << std::endl;
    std::cout << "Samples: " << meta.num_samples << std::endl;
    std::cout << "Features: " << meta.num_features << std::endl;

    // 访问单个样本
    auto sample = dataset->get(0);
    std::cout << "\nFirst sample features: ";
    for (size_t i = 0; i < std::min(size_t(5), sample.data.size()); ++i) {
        std::cout << sample.data[i] << " ";
    }
    std::cout << std::endl;

    if (sample.label) {
        std::cout << "Label: " << (*sample.label)[0] << std::endl;
    }
}

// 示例2: 批处理数据加载
void example_batch_loading() {
    std::cout << "\n=== Example 2: Batch Loading ===" << std::endl;

    auto& registry = DatasetRegistry::instance();
    auto dataset = registry.create("boston");

    // 配置批处理
    BatchConfig config;
    config.batch_size = 32;
    config.shuffle = true;
    config.drop_last = false;

    DataLoader<std::vector<double>> loader(dataset, config);

    std::cout << "Total batches: " << loader.num_batches() << std::endl;

    // 模拟训练循环
    int num_epochs = 3;
    for (int epoch = 0; epoch < num_epochs; ++epoch) {
        std::cout << "\nEpoch " << epoch + 1 << ":" << std::endl;

        auto start = std::chrono::high_resolution_clock::now();

        int batch_count = 0;
        for (auto& batch : loader) {
            batch_count++;
            // 这里进行模型训练
            // model.train(batch.data, batch.labels);
        }

        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

        std::cout << "  Processed " << batch_count << " batches in "
                  << duration.count() << "ms" << std::endl;
    }
}

// 示例3: 数据预处理
void example_preprocessing() {
    std::cout << "\n=== Example 3: Data Preprocessing ===" << std::endl;

    // 创建测试数据
    std::vector<double> data = {1.0, 2.0, 3.0, 4.0, 5.0, 100.0}; // 包含异常值

    std::cout << "Original data: ";
    for (double val : data) {
        std::cout << val << " ";
    }
    std::cout << std::endl;

    // 归一化
    auto normalized = Preprocessor::normalize(data);
    std::cout << "Normalized: ";
    for (double val : normalized) {
        std::cout << val << " ";
    }
    std::cout << std::endl;

    // 标准化
    auto standardized = Preprocessor::standardize(data);
    std::cout << "Standardized: ";
    for (double val : standardized) {
        std::cout << val << " ";
    }
    std::cout << std::endl;

    // 检测和处理异常值
    auto outliers = Preprocessor::detect_outliers(data, 1.5);
    std::cout << "Outliers detected at indices: ";
    for (size_t i = 0; i < outliers.size(); ++i) {
        if (outliers[i]) {
            std::cout << i << " ";
        }
    }
    std::cout << std::endl;

    auto handled = Preprocessor::handle_outliers(data, 1.5, false);
    std::cout << "After handling outliers: ";
    for (double val : handled) {
        std::cout << val << " ";
    }
    std::cout << std::endl;

    // 缺失值处理
    std::vector<double> data_with_nan = {1.0, NAN, 3.0, NAN, 5.0};
    std::cout << "\nData with missing values: ";
    for (double val : data_with_nan) {
        if (std::isnan(val)) {
            std::cout << "NaN ";
        } else {
            std::cout << val << " ";
        }
    }
    std::cout << std::endl;

    auto imputed = Preprocessor::impute_missing(data_with_nan, Preprocessor::ImputeStrategy::MEAN);
    std::cout << "After imputation (mean): ";
    for (double val : imputed) {
        std::cout << val << " ";
    }
    std::cout << std::endl;
}

// 示例4: 数据增强
void example_augmentation() {
    std::cout << "\n=== Example 4: Data Augmentation ===" << std::endl;

    // 创建简单的4x4图像
    std::vector<double> image(16);
    for (int i = 0; i < 16; ++i) {
        image[i] = i / 16.0;
    }

    std::cout << "Original image (4x4):" << std::endl;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            printf("%.2f ", image[i * 4 + j]);
        }
        std::cout << std::endl;
    }

    // 水平翻转
    auto flipped = ImageAugmentation::random_horizontal_flip(image, 4, 4, 1, 1.0);
    std::cout << "\nHorizontally flipped:" << std::endl;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            printf("%.2f ", flipped[i * 4 + j]);
        }
        std::cout << std::endl;
    }

    // 添加噪声
    auto noisy = ImageAugmentation::add_gaussian_noise(image, 0.0, 0.05);
    std::cout << "\nWith Gaussian noise:" << std::endl;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            printf("%.2f ", noisy[i * 4 + j]);
        }
        std::cout << std::endl;
    }

    // 时间序列增强
    std::vector<double> series = {1.0, 2.0, 3.0, 4.0, 5.0};
    std::cout << "\nOriginal time series: ";
    for (double val : series) {
        std::cout << val << " ";
    }
    std::cout << std::endl;

    auto scaled = TimeSeriesAugmentation::magnitude_scaling(series, 0.2);
    std::cout << "After magnitude scaling: ";
    for (double val : scaled) {
        std::cout << val << " ";
    }
    std::cout << std::endl;

    auto shifted = TimeSeriesAugmentation::time_shift(series, 2);
    std::cout << "After time shift: ";
    for (double val : shifted) {
        std::cout << val << " ";
    }
    std::cout << std::endl;
}

// 示例5: 数据分割
void example_splitting() {
    std::cout << "\n=== Example 5: Data Splitting ===" << std::endl;

    size_t dataset_size = 100;

    // 简单分割
    auto [train_idx, test_idx] = DatasetSplitter::train_test_split(dataset_size, 0.8, true, 42);
    std::cout << "Train/Test split: " << train_idx.size() << "/" << test_idx.size() << std::endl;

    // 三路分割
    auto [train_idx2, val_idx, test_idx2] = DatasetSplitter::train_val_test_split(
        dataset_size, 0.7, 0.15, true, 42
    );
    std::cout << "Train/Val/Test split: " << train_idx2.size() << "/"
              << val_idx.size() << "/" << test_idx2.size() << std::endl;

    // K折交叉验证
    auto folds = DatasetSplitter::k_fold_split(dataset_size, 5, true, 42);
    std::cout << "\n5-Fold Cross Validation:" << std::endl;
    for (size_t i = 0; i < folds.size(); ++i) {
        std::cout << "  Fold " << i + 1 << ": train=" << folds[i].first.size()
                  << ", val=" << folds[i].second.size() << std::endl;
    }

    // 分层分割
    std::vector<int> labels(dataset_size);
    for (size_t i = 0; i < dataset_size; ++i) {
        labels[i] = i % 3; // 3个类别
    }

    auto [strat_train, strat_test] = DatasetSplitter::stratified_split(labels, 0.8, 42);
    std::cout << "\nStratified split: " << strat_train.size() << "/" << strat_test.size() << std::endl;

    // 验证类别分布
    std::vector<int> train_counts(3, 0);
    std::vector<int> test_counts(3, 0);

    for (size_t idx : strat_train) {
        train_counts[labels[idx]]++;
    }
    for (size_t idx : strat_test) {
        test_counts[labels[idx]]++;
    }

    std::cout << "Train class distribution: ";
    for (int count : train_counts) {
        std::cout << count << " ";
    }
    std::cout << std::endl;

    std::cout << "Test class distribution: ";
    for (int count : test_counts) {
        std::cout << count << " ";
    }
    std::cout << std::endl;
}

// 示例6: 完整的训练流程
void example_complete_pipeline() {
    std::cout << "\n=== Example 6: Complete Training Pipeline ===" << std::endl;

    // 1. 加载数据集
    auto& registry = DatasetRegistry::instance();
    auto dataset = registry.create("iris");

    std::cout << "Dataset loaded: " << dataset->size() << " samples" << std::endl;

    // 2. 数据预处理
    dataset->transform([](const std::vector<double>& data) {
        return Preprocessor::standardize(data);
    });
    std::cout << "Data standardized" << std::endl;

    // 3. 数据分割
    auto [train_idx, test_idx] = DatasetSplitter::train_test_split(
        dataset->size(), 0.8, true, 42
    );
    std::cout << "Data split: " << train_idx.size() << " train, "
              << test_idx.size() << " test" << std::endl;

    // 4. 创建数据加载器
    BatchConfig config;
    config.batch_size = 16;
    config.shuffle = true;

    DataLoader<std::vector<double>> train_loader(dataset, config);

    // 5. 训练循环
    int num_epochs = 5;
    std::cout << "\nTraining for " << num_epochs << " epochs..." << std::endl;

    for (int epoch = 0; epoch < num_epochs; ++epoch) {
        auto start = std::chrono::high_resolution_clock::now();

        double total_loss = 0.0;
        int batch_count = 0;

        for (auto& batch : train_loader) {
            // 模拟训练
            // loss = model.train(batch.data, batch.labels);
            double loss = 1.0 / (epoch + 1); // 模拟损失下降
            total_loss += loss;
            batch_count++;
        }

        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

        double avg_loss = total_loss / batch_count;
        std::cout << "Epoch " << epoch + 1 << "/" << num_epochs
                  << " - loss: " << avg_loss
                  << " - time: " << duration.count() << "ms" << std::endl;
    }

    std::cout << "\nTraining completed!" << std::endl;
}

int main() {
    std::cout << "HaLa Dataset Management System - Examples" << std::endl;
    std::cout << "==========================================" << std::endl;

    try {
        example_basic_loading();
        example_batch_loading();
        example_preprocessing();
        example_augmentation();
        example_splitting();
        example_complete_pipeline();

        std::cout << "\n==========================================" << std::endl;
        std::cout << "All examples completed successfully!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
