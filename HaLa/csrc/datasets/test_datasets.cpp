#include "dataset_base.h"
#include "dataset_loader.h"
#include "dataset_cache.h"
#include "preprocessing.h"
#include "augmentation.h"
#include "splitter.h"
#include "io.h"
#include "standard_datasets.h"
#include <iostream>
#include <iomanip>

using namespace hala::datasets;

// 测试数据集加载
void test_dataset_loading() {
    std::cout << "=== Testing Dataset Loading ===" << std::endl;

    // 列出可用数据集
    auto& registry = DatasetRegistry::instance();
    auto datasets = registry.list_datasets();

    std::cout << "Available datasets: ";
    for (const auto& name : datasets) {
        std::cout << name << " ";
    }
    std::cout << std::endl;

    // 加载MNIST数据集
    try {
        std::unordered_map<std::string, std::string> config;
        config["train"] = "true";
        auto mnist = registry.create("mnist", config);

        auto meta = mnist->metadata();
        std::cout << "\nDataset: " << meta.name << std::endl;
        std::cout << "Version: " << meta.version << std::endl;
        std::cout << "Samples: " << meta.num_samples << std::endl;
        std::cout << "Features: " << meta.num_features << std::endl;

        // 获取第一个样本
        auto sample = mnist->get(0);
        std::cout << "First sample shape: " << sample.data.size() << std::endl;
        if (sample.label) {
            std::cout << "Label: " << (*sample.label)[0] << std::endl;
        }
    } catch (const std::exception& e) {
        std::cout << "Error loading MNIST: " << e.what() << std::endl;
    }
}

// 测试数据加载器
void test_data_loader() {
    std::cout << "\n=== Testing Data Loader ===" << std::endl;

    // 创建简单数据集
    auto& registry = DatasetRegistry::instance();
    std::unordered_map<std::string, std::string> config;
    config["train"] = "true";

    try {
        auto dataset = registry.create("iris", config);

        // 配置批处理
        BatchConfig batch_config;
        batch_config.batch_size = 16;
        batch_config.shuffle = true;
        batch_config.drop_last = false;

        DataLoader<std::vector<double>> loader(dataset, batch_config);

        std::cout << "Total batches: " << loader.num_batches() << std::endl;

        // 迭代批次
        int batch_count = 0;
        for (auto& batch : loader) {
            std::cout << "Batch " << batch_count++
                     << ": size=" << batch.data.size()
                     << ", labels=" << batch.labels.size() << std::endl;

            if (batch_count >= 3) break; // 只显示前3个批次
        }
    } catch (const std::exception& e) {
        std::cout << "Error in data loader: " << e.what() << std::endl;
    }
}

// 测试数据预处理
void test_preprocessing() {
    std::cout << "\n=== Testing Preprocessing ===" << std::endl;

    // 测试数据
    std::vector<double> data = {1.0, 2.0, 3.0, 4.0, 5.0, 100.0}; // 包含异常值

    // 归一化
    auto normalized = Preprocessor::normalize(data);
    std::cout << "Normalized: ";
    for (double val : normalized) {
        std::cout << std::fixed << std::setprecision(3) << val << " ";
    }
    std::cout << std::endl;

    // 标准化
    auto standardized = Preprocessor::standardize(data);
    std::cout << "Standardized: ";
    for (double val : standardized) {
        std::cout << std::fixed << std::setprecision(3) << val << " ";
    }
    std::cout << std::endl;

    // 异常值检测
    auto outliers = Preprocessor::detect_outliers(data);
    std::cout << "Outliers: ";
    for (size_t i = 0; i < outliers.size(); ++i) {
        if (outliers[i]) {
            std::cout << i << "(" << data[i] << ") ";
        }
    }
    std::cout << std::endl;

    // 处理异常值
    auto handled = Preprocessor::handle_outliers(data);
    std::cout << "After handling outliers: ";
    for (double val : handled) {
        std::cout << std::fixed << std::setprecision(3) << val << " ";
    }
    std::cout << std::endl;

    // 缺失值处理
    std::vector<double> data_with_nan = {1.0, NAN, 3.0, NAN, 5.0};
    auto imputed = Preprocessor::impute_missing(data_with_nan, Preprocessor::ImputeStrategy::MEAN);
    std::cout << "Imputed (mean): ";
    for (double val : imputed) {
        std::cout << std::fixed << std::setprecision(3) << val << " ";
    }
    std::cout << std::endl;
}

// 测试数据增强
void test_augmentation() {
    std::cout << "\n=== Testing Data Augmentation ===" << std::endl;

    // 创建简单的图像数据 (4x4x1)
    std::vector<double> image(16);
    for (int i = 0; i < 16; ++i) {
        image[i] = i / 16.0;
    }

    std::cout << "Original image (4x4):" << std::endl;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            std::cout << std::fixed << std::setprecision(2) << image[i * 4 + j] << " ";
        }
        std::cout << std::endl;
    }

    // 水平翻转
    auto flipped = ImageAugmentation::random_horizontal_flip(image, 4, 4, 1, 1.0);
    std::cout << "\nHorizontally flipped:" << std::endl;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            std::cout << std::fixed << std::setprecision(2) << flipped[i * 4 + j] << " ";
        }
        std::cout << std::endl;
    }

    // 添加噪声
    auto noisy = ImageAugmentation::add_gaussian_noise(image, 0.0, 0.05);
    std::cout << "\nWith Gaussian noise:" << std::endl;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            std::cout << std::fixed << std::setprecision(2) << noisy[i * 4 + j] << " ";
        }
        std::cout << std::endl;
    }

    // 时间序列增强
    std::vector<double> series = {1.0, 2.0, 3.0, 4.0, 5.0};
    auto scaled = TimeSeriesAugmentation::magnitude_scaling(series, 0.2);
    std::cout << "\nTime series magnitude scaling: ";
    for (double val : scaled) {
        std::cout << std::fixed << std::setprecision(3) << val << " ";
    }
    std::cout << std::endl;
}

// 测试数据分割
void test_splitting() {
    std::cout << "\n=== Testing Data Splitting ===" << std::endl;

    size_t dataset_size = 100;

    // 简单分割
    auto [train_idx, test_idx] = DatasetSplitter::train_test_split(dataset_size, 0.8);
    std::cout << "Train/Test split: " << train_idx.size() << "/" << test_idx.size() << std::endl;

    // 三路分割
    auto [train_idx2, val_idx, test_idx2] = DatasetSplitter::train_val_test_split(dataset_size, 0.7, 0.15);
    std::cout << "Train/Val/Test split: " << train_idx2.size() << "/"
              << val_idx.size() << "/" << test_idx2.size() << std::endl;

    // K折交叉验证
    auto folds = DatasetSplitter::k_fold_split(dataset_size, 5);
    std::cout << "5-Fold CV:" << std::endl;
    for (size_t i = 0; i < folds.size(); ++i) {
        std::cout << "  Fold " << i << ": train=" << folds[i].first.size()
                  << ", val=" << folds[i].second.size() << std::endl;
    }

    // 分层分割
    std::vector<int> labels(dataset_size);
    for (size_t i = 0; i < dataset_size; ++i) {
        labels[i] = i % 3; // 3个类别
    }

    auto [strat_train, strat_test] = DatasetSplitter::stratified_split(labels, 0.8);
    std::cout << "Stratified split: " << strat_train.size() << "/" << strat_test.size() << std::endl;

    // 验证类别分布
    std::vector<int> train_class_counts(3, 0);
    std::vector<int> test_class_counts(3, 0);

    for (size_t idx : strat_train) {
        train_class_counts[labels[idx]]++;
    }
    for (size_t idx : strat_test) {
        test_class_counts[labels[idx]]++;
    }

    std::cout << "Train class distribution: ";
    for (int count : train_class_counts) {
        std::cout << count << " ";
    }
    std::cout << std::endl;

    std::cout << "Test class distribution: ";
    for (int count : test_class_counts) {
        std::cout << count << " ";
    }
    std::cout << std::endl;
}

// 测试CSV读写
void test_csv_io() {
    std::cout << "\n=== Testing CSV I/O ===" << std::endl;

    // 创建测试数据
    std::vector<std::vector<double>> data = {
        {1.0, 2.0, 3.0},
        {4.0, 5.0, 6.0},
        {7.0, 8.0, 9.0}
    };
    std::vector<std::string> headers = {"col1", "col2", "col3"};

    // 写入CSV
    std::string filepath = "test_data.csv";
    CSVWriter writer(filepath);
    if (writer.write(data, headers)) {
        std::cout << "CSV file written successfully" << std::endl;
    }

    // 读取CSV
    CSVReader reader(filepath);
    std::vector<std::vector<double>> read_data;
    std::vector<std::string> read_headers;

    if (reader.read(read_data, read_headers)) {
        std::cout << "CSV file read successfully" << std::endl;
        std::cout << "Headers: ";
        for (const auto& h : read_headers) {
            std::cout << h << " ";
        }
        std::cout << std::endl;

        std::cout << "Data:" << std::endl;
        for (const auto& row : read_data) {
            for (double val : row) {
                std::cout << val << " ";
            }
            std::cout << std::endl;
        }
    }
}

// 测试缓存管理
void test_cache_management() {
    std::cout << "\n=== Testing Cache Management ===" << std::endl;

    auto& cache = DatasetCache::instance();

    std::cout << "Cache directory: " << cache.get_cache_dir() << std::endl;

    // 检查缓存大小
    size_t cache_size = cache.get_cache_size();
    std::cout << "Cache size: " << cache_size << " bytes ("
              << cache_size / 1024.0 / 1024.0 << " MB)" << std::endl;

    // 检查特定数据集是否已缓存
    std::vector<std::string> datasets = {"mnist", "cifar10", "iris"};
    for (const auto& name : datasets) {
        bool cached = cache.is_cached(name);
        std::cout << name << ": " << (cached ? "cached" : "not cached") << std::endl;
    }
}

int main() {
    std::cout << "HaLa Dataset Management System Test Suite" << std::endl;
    std::cout << "==========================================" << std::endl;

    try {
        test_dataset_loading();
        test_data_loader();
        test_preprocessing();
        test_augmentation();
        test_splitting();
        test_csv_io();
        test_cache_management();

        std::cout << "\n==========================================" << std::endl;
        std::cout << "All tests completed!" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
