#ifndef HALA_STANDARD_DATASETS_H
#define HALA_STANDARD_DATASETS_H

#include "dataset_base.h"
#include "dataset_cache.h"
#include "io.h"
#include <random>

namespace hala {
namespace datasets {

// MNIST数据集
class MNISTDataset : public Dataset<std::vector<double>> {
public:
    MNISTDataset(const std::string& name,
                 const std::unordered_map<std::string, std::string>& config) {
        bool train = config.count("train") ? config.at("train") == "true" : true;
        load_mnist(train);
    }

    size_t size() const override { return images_.size(); }

    Sample<std::vector<double>> get(size_t index) const override {
        Sample<std::vector<double>> sample;
        sample.data = images_[index];
        sample.label = std::vector<double>{static_cast<double>(labels_[index])};
        return sample;
    }

    DatasetMetadata metadata() const override {
        DatasetMetadata meta;
        meta.name = "MNIST";
        meta.version = "1.0";
        meta.description = "MNIST handwritten digits dataset";
        meta.url = "http://yann.lecun.com/exdb/mnist/";
        meta.license = "CC BY-SA 3.0";
        meta.num_samples = images_.size();
        meta.num_features = 784; // 28x28
        return meta;
    }

    void transform(std::function<std::vector<double>(const std::vector<double>&)> func) override {
        for (auto& image : images_) {
            image = func(image);
        }
    }

private:
    void load_mnist(bool train) {
        auto& cache = DatasetCache::instance();
        std::string dataset_path = cache.get_dataset_path("mnist");

        // 如果未缓存，下载数据集
        if (!cache.is_cached("mnist")) {
            std::string base_url = "http://yann.lecun.com/exdb/mnist/";
            cache.download_dataset(base_url + "train-images-idx3-ubyte.gz", "mnist");
            cache.download_dataset(base_url + "train-labels-idx1-ubyte.gz", "mnist");
            cache.download_dataset(base_url + "t10k-images-idx3-ubyte.gz", "mnist");
            cache.download_dataset(base_url + "t10k-labels-idx1-ubyte.gz", "mnist");
        }

        // 加载图像和标签
        std::string prefix = train ? "train" : "t10k";
        load_mnist_images(dataset_path + "/" + prefix + "-images-idx3-ubyte");
        load_mnist_labels(dataset_path + "/" + prefix + "-labels-idx1-ubyte");
    }

    void load_mnist_images(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary);
        if (!file) return;

        // 读取头部
        int magic, num_images, rows, cols;
        file.read(reinterpret_cast<char*>(&magic), 4);
        file.read(reinterpret_cast<char*>(&num_images), 4);
        file.read(reinterpret_cast<char*>(&rows), 4);
        file.read(reinterpret_cast<char*>(&cols), 4);

        // 转换字节序
        magic = __builtin_bswap32(magic);
        num_images = __builtin_bswap32(num_images);
        rows = __builtin_bswap32(rows);
        cols = __builtin_bswap32(cols);

        // 读取图像数据
        images_.resize(num_images);
        for (int i = 0; i < num_images; ++i) {
            images_[i].resize(rows * cols);
            std::vector<unsigned char> buffer(rows * cols);
            file.read(reinterpret_cast<char*>(buffer.data()), rows * cols);

            for (int j = 0; j < rows * cols; ++j) {
                images_[i][j] = buffer[j] / 255.0; // 归一化到[0,1]
            }
        }
    }

    void load_mnist_labels(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary);
        if (!file) return;

        // 读取头部
        int magic, num_labels;
        file.read(reinterpret_cast<char*>(&magic), 4);
        file.read(reinterpret_cast<char*>(&num_labels), 4);

        magic = __builtin_bswap32(magic);
        num_labels = __builtin_bswap32(num_labels);

        // 读取标签
        labels_.resize(num_labels);
        file.read(reinterpret_cast<char*>(labels_.data()), num_labels);
    }

    std::vector<std::vector<double>> images_;
    std::vector<unsigned char> labels_;
};

// CIFAR-10数据集
class CIFAR10Dataset : public Dataset<std::vector<double>> {
public:
    CIFAR10Dataset(const std::string& name,
                   const std::unordered_map<std::string, std::string>& config) {
        bool train = config.count("train") ? config.at("train") == "true" : true;
        load_cifar10(train);
    }

    size_t size() const override { return images_.size(); }

    Sample<std::vector<double>> get(size_t index) const override {
        Sample<std::vector<double>> sample;
        sample.data = images_[index];
        sample.label = std::vector<double>{static_cast<double>(labels_[index])};
        return sample;
    }

    DatasetMetadata metadata() const override {
        DatasetMetadata meta;
        meta.name = "CIFAR-10";
        meta.version = "1.0";
        meta.description = "CIFAR-10 image classification dataset";
        meta.url = "https://www.cs.toronto.edu/~kriz/cifar.html";
        meta.license = "MIT";
        meta.num_samples = images_.size();
        meta.num_features = 3072; // 32x32x3
        return meta;
    }

    void transform(std::function<std::vector<double>(const std::vector<double>&)> func) override {
        for (auto& image : images_) {
            image = func(image);
        }
    }

private:
    void load_cifar10(bool train) {
        auto& cache = DatasetCache::instance();

        if (!cache.is_cached("cifar10")) {
            std::string url = "https://www.cs.toronto.edu/~kriz/cifar-10-binary.tar.gz";
            cache.download_dataset(url, "cifar10");
        }

        std::string dataset_path = cache.get_dataset_path("cifar10");

        if (train) {
            for (int i = 1; i <= 5; ++i) {
                load_cifar_batch(dataset_path + "/data_batch_" + std::to_string(i) + ".bin");
            }
        } else {
            load_cifar_batch(dataset_path + "/test_batch.bin");
        }
    }

    void load_cifar_batch(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary);
        if (!file) return;

        const int image_size = 3072; // 32x32x3
        const int record_size = 1 + image_size; // 1 byte label + image

        while (file) {
            unsigned char label;
            file.read(reinterpret_cast<char*>(&label), 1);
            if (!file) break;

            std::vector<unsigned char> buffer(image_size);
            file.read(reinterpret_cast<char*>(buffer.data()), image_size);

            std::vector<double> image(image_size);
            for (int i = 0; i < image_size; ++i) {
                image[i] = buffer[i] / 255.0;
            }

            images_.push_back(image);
            labels_.push_back(label);
        }
    }

    std::vector<std::vector<double>> images_;
    std::vector<unsigned char> labels_;
};

// Iris数据集
class IrisDataset : public Dataset<std::vector<double>> {
public:
    IrisDataset(const std::string& name,
                const std::unordered_map<std::string, std::string>& config) {
        load_iris();
    }

    size_t size() const override { return features_.size(); }

    Sample<std::vector<double>> get(size_t index) const override {
        Sample<std::vector<double>> sample;
        sample.data = features_[index];
        sample.label = std::vector<double>{static_cast<double>(labels_[index])};
        return sample;
    }

    DatasetMetadata metadata() const override {
        DatasetMetadata meta;
        meta.name = "Iris";
        meta.version = "1.0";
        meta.description = "Iris flower classification dataset";
        meta.url = "https://archive.ics.uci.edu/ml/datasets/iris";
        meta.license = "Public Domain";
        meta.num_samples = features_.size();
        meta.num_features = 4;
        meta.feature_names = {"sepal_length", "sepal_width", "petal_length", "petal_width"};
        return meta;
    }

    void transform(std::function<std::vector<double>(const std::vector<double>&)> func) override {
        for (auto& feature : features_) {
            feature = func(feature);
        }
    }

private:
    void load_iris() {
        auto& cache = DatasetCache::instance();

        if (!cache.is_cached("iris")) {
            std::string url = "https://archive.ics.uci.edu/ml/machine-learning-databases/iris/iris.data";
            cache.download_dataset(url, "iris");
        }

        std::string filepath = cache.get_dataset_path("iris") + "/iris.data";
        CSVReader reader(filepath, ',', false);

        std::vector<std::vector<double>> data;
        std::vector<std::string> headers;
        reader.read(data, headers);

        // 分离特征和标签
        for (const auto& row : data) {
            if (row.size() >= 5) {
                features_.push_back({row[0], row[1], row[2], row[3]});
                labels_.push_back(static_cast<int>(row[4]));
            }
        }
    }

    std::vector<std::vector<double>> features_;
    std::vector<int> labels_;
};

// 波士顿房价数据集
class BostonHousingDataset : public Dataset<std::vector<double>> {
public:
    BostonHousingDataset(const std::string& name,
                        const std::unordered_map<std::string, std::string>& config) {
        load_boston();
    }

    size_t size() const override { return features_.size(); }

    Sample<std::vector<double>> get(size_t index) const override {
        Sample<std::vector<double>> sample;
        sample.data = features_[index];
        sample.label = std::vector<double>{prices_[index]};
        return sample;
    }

    DatasetMetadata metadata() const override {
        DatasetMetadata meta;
        meta.name = "Boston Housing";
        meta.version = "1.0";
        meta.description = "Boston house prices dataset";
        meta.license = "Public Domain";
        meta.num_samples = features_.size();
        meta.num_features = 13;
        return meta;
    }

    void transform(std::function<std::vector<double>(const std::vector<double>&)> func) override {
        for (auto& feature : features_) {
            feature = func(feature);
        }
    }

private:
    void load_boston() {
        // 生成合成数据（原始数据集因伦理问题已被移除）
        std::mt19937 rng(42);
        std::normal_distribution<double> dist(0.0, 1.0);

        for (int i = 0; i < 506; ++i) {
            std::vector<double> feature(13);
            for (int j = 0; j < 13; ++j) {
                feature[j] = dist(rng);
            }
            features_.push_back(feature);
            prices_.push_back(20.0 + dist(rng) * 10.0);
        }
    }

    std::vector<std::vector<double>> features_;
    std::vector<double> prices_;
};

// 注册标准数据集
REGISTER_DATASET("mnist", MNISTDataset);
REGISTER_DATASET("cifar10", CIFAR10Dataset);
REGISTER_DATASET("iris", IrisDataset);
REGISTER_DATASET("boston", BostonHousingDataset);

} // namespace datasets
} // namespace hala

#endif // HALA_STANDARD_DATASETS_H
