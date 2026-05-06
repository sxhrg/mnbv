#pragma once

#include <memory>
#include <vector>
#include <random>
#include <functional>
#include <string>

namespace hala {
namespace data_augmentation {

// Base class for all augmentation operations
template<typename DataType>
class Augmentation {
public:
    virtual ~Augmentation() = default;

    // Apply augmentation to data
    virtual DataType apply(const DataType& data) = 0;

    // Apply with probability
    DataType apply_with_prob(const DataType& data, float prob) {
        if (random_() < prob) {
            return apply(data);
        }
        return data;
    }

    // Set random seed
    void set_seed(unsigned int seed) {
        rng_.seed(seed);
        random_ = std::uniform_real_distribution<float>(0.0f, 1.0f);
    }

protected:
    std::mt19937 rng_{std::random_device{}()};
    std::uniform_real_distribution<float> random_{0.0f, 1.0f};
};

// Augmentation pipeline - compose multiple augmentations
template<typename DataType>
class AugmentationPipeline {
public:
    using AugPtr = std::shared_ptr<Augmentation<DataType>>;

    void add(AugPtr aug, float prob = 1.0f) {
        augmentations_.push_back({aug, prob});
    }

    DataType apply(const DataType& data) {
        DataType result = data;
        for (auto& [aug, prob] : augmentations_) {
            result = aug->apply_with_prob(result, prob);
        }
        return result;
    }

    void clear() {
        augmentations_.clear();
    }

    size_t size() const {
        return augmentations_.size();
    }

private:
    std::vector<std::pair<AugPtr, float>> augmentations_;
};

// Image data structure
struct ImageData {
    std::vector<float> data;
    int height;
    int width;
    int channels;

    ImageData() : height(0), width(0), channels(0) {}
    ImageData(int h, int w, int c) : height(h), width(w), channels(c) {
        data.resize(h * w * c);
    }

    float& at(int y, int x, int c) {
        return data[y * width * channels + x * channels + c];
    }

    const float& at(int y, int x, int c) const {
        return data[y * width * channels + x * channels + c];
    }
};

// Text data structure
struct TextData {
    std::vector<std::string> tokens;
    std::string raw_text;

    TextData() = default;
    explicit TextData(const std::string& text) : raw_text(text) {}
};

// Audio data structure
struct AudioData {
    std::vector<float> samples;
    int sample_rate;
    int channels;

    AudioData() : sample_rate(0), channels(0) {}
    AudioData(int sr, int ch) : sample_rate(sr), channels(ch) {}
};

// Random number utilities
class RandomUtils {
public:
    static int randint(int min, int max, std::mt19937& rng) {
        std::uniform_int_distribution<int> dist(min, max);
        return dist(rng);
    }

    static float uniform(float min, float max, std::mt19937& rng) {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(rng);
    }

    static float normal(float mean, float std, std::mt19937& rng) {
        std::normal_distribution<float> dist(mean, std);
        return dist(rng);
    }
};

} // namespace data_augmentation
} // namespace hala
