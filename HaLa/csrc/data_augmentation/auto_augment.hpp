#pragma once

#include "augmentation_base.hpp"
#include <vector>
#include <string>
#include <cmath>
#include <numeric>

namespace hala {
namespace data_augmentation {

// ============================================================================
// AutoAugment Policy
// ============================================================================

struct AugmentOperation {
    std::string name;
    float probability;
    float magnitude;

    AugmentOperation(const std::string& n, float p, float m)
        : name(n), probability(p), magnitude(m) {}
};

struct SubPolicy {
    std::vector<AugmentOperation> operations;
};

class AutoAugment : public Augmentation<ImageData> {
public:
    AutoAugment() {
        initialize_policies();
    }

    ImageData apply(const ImageData& img) override {
        // Select random sub-policy
        int policy_idx = RandomUtils::randint(0, policies_.size() - 1, rng_);
        const auto& policy = policies_[policy_idx];

        ImageData result = img;
        for (const auto& op : policy.operations) {
            if (random_(rng_) < op.probability) {
                result = apply_operation(result, op);
            }
        }

        return result;
    }

private:
    std::vector<SubPolicy> policies_;

    void initialize_policies() {
        // ImageNet policies (simplified)
        policies_.push_back({{
            {"ShearX", 0.9f, 0.4f},
            {"Invert", 0.2f, 0.0f}
        }});

        policies_.push_back({{
            {"ShearY", 0.9f, 0.8f},
            {"Invert", 0.7f, 0.0f}
        }});

        policies_.push_back({{
            {"Equalize", 0.6f, 0.0f},
            {"Solarize", 0.6f, 0.6f}
        }});

        policies_.push_back({{
            {"Invert", 0.9f, 0.0f},
            {"Equalize", 0.6f, 0.0f}
        }});

        policies_.push_back({{
            {"Equalize", 0.6f, 0.0f},
            {"Rotate", 0.9f, 0.6f}
        }});

        policies_.push_back({{
            {"ShearX", 0.9f, 0.3f},
            {"AutoContrast", 0.8f, 0.0f}
        }});

        policies_.push_back({{
            {"ShearY", 0.9f, 0.8f},
            {"Invert", 0.4f, 0.0f}
        }});

        policies_.push_back({{
            {"Equalize", 0.9f, 0.0f},
            {"TranslateY", 0.7f, 0.9f}
        }});
    }

    ImageData apply_operation(const ImageData& img, const AugmentOperation& op) {
        // Simplified operation application
        if (op.name == "Rotate") {
            RandomRotation aug(-30.0f * op.magnitude, 30.0f * op.magnitude);
            return aug.apply(img);
        } else if (op.name == "ShearX" || op.name == "ShearY") {
            // Simplified shear
            return img;
        } else if (op.name == "TranslateX" || op.name == "TranslateY") {
            // Simplified translate
            return img;
        } else if (op.name == "Invert") {
            ImageData result = img;
            for (auto& val : result.data) {
                val = 1.0f - val;
            }
            return result;
        } else if (op.name == "Equalize") {
            return equalize(img);
        } else if (op.name == "Solarize") {
            return solarize(img, op.magnitude);
        } else if (op.name == "AutoContrast") {
            return auto_contrast(img);
        }

        return img;
    }

    ImageData equalize(const ImageData& img) {
        ImageData result = img;

        for (int c = 0; c < img.channels; ++c) {
            // Build histogram
            std::vector<int> hist(256, 0);
            for (int y = 0; y < img.height; ++y) {
                for (int x = 0; x < img.width; ++x) {
                    int bin = static_cast<int>(img.at(y, x, c) * 255);
                    hist[bin]++;
                }
            }

            // Compute CDF
            std::vector<float> cdf(256);
            cdf[0] = hist[0];
            for (int i = 1; i < 256; ++i) {
                cdf[i] = cdf[i - 1] + hist[i];
            }

            // Normalize CDF
            float total = img.height * img.width;
            for (auto& val : cdf) {
                val /= total;
            }

            // Apply equalization
            for (int y = 0; y < img.height; ++y) {
                for (int x = 0; x < img.width; ++x) {
                    int bin = static_cast<int>(img.at(y, x, c) * 255);
                    result.at(y, x, c) = cdf[bin];
                }
            }
        }

        return result;
    }

    ImageData solarize(const ImageData& img, float threshold) {
        ImageData result = img;
        for (auto& val : result.data) {
            if (val > threshold) {
                val = 1.0f - val;
            }
        }
        return result;
    }

    ImageData auto_contrast(const ImageData& img) {
        ImageData result = img;

        for (int c = 0; c < img.channels; ++c) {
            float min_val = 1.0f;
            float max_val = 0.0f;

            for (int y = 0; y < img.height; ++y) {
                for (int x = 0; x < img.width; ++x) {
                    float val = img.at(y, x, c);
                    min_val = std::min(min_val, val);
                    max_val = std::max(max_val, val);
                }
            }

            float range = max_val - min_val;
            if (range > 0) {
                for (int y = 0; y < img.height; ++y) {
                    for (int x = 0; x < img.width; ++x) {
                        result.at(y, x, c) = (img.at(y, x, c) - min_val) / range;
                    }
                }
            }
        }

        return result;
    }
};

// ============================================================================
// RandAugment
// ============================================================================

class RandAugment : public Augmentation<ImageData> {
public:
    RandAugment(int n_ops, int magnitude)
        : n_ops_(n_ops), magnitude_(magnitude) {
        initialize_operations();
    }

    ImageData apply(const ImageData& img) override {
        ImageData result = img;

        for (int i = 0; i < n_ops_; ++i) {
            int op_idx = RandomUtils::randint(0, operations_.size() - 1, rng_);
            result = apply_operation(result, operations_[op_idx]);
        }

        return result;
    }

private:
    int n_ops_;
    int magnitude_;
    std::vector<std::string> operations_;

    void initialize_operations() {
        operations_ = {
            "AutoContrast", "Equalize", "Invert", "Rotate", "Posterize",
            "Solarize", "Color", "Contrast", "Brightness", "Sharpness",
            "ShearX", "ShearY", "TranslateX", "TranslateY"
        };
    }

    ImageData apply_operation(const ImageData& img, const std::string& op_name) {
        float mag = magnitude_ / 10.0f;  // Normalize to [0, 1]

        if (op_name == "Rotate") {
            RandomRotation aug(-30.0f * mag, 30.0f * mag);
            return aug.apply(img);
        } else if (op_name == "Brightness") {
            RandomBrightness aug(-0.3f * mag, 0.3f * mag);
            return aug.apply(img);
        } else if (op_name == "Contrast") {
            RandomContrast aug(1.0f - 0.3f * mag, 1.0f + 0.3f * mag);
            return aug.apply(img);
        } else if (op_name == "Color") {
            RandomSaturation aug(1.0f - 0.3f * mag, 1.0f + 0.3f * mag);
            return aug.apply(img);
        } else if (op_name == "Invert") {
            ImageData result = img;
            for (auto& val : result.data) {
                val = 1.0f - val;
            }
            return result;
        }

        return img;
    }
};

// ============================================================================
// TrivialAugment
// ============================================================================

class TrivialAugment : public Augmentation<ImageData> {
public:
    TrivialAugment() {
        initialize_operations();
    }

    ImageData apply(const ImageData& img) override {
        // Select one random operation
        int op_idx = RandomUtils::randint(0, operations_.size() - 1, rng_);
        float magnitude = random_(rng_);  // Random magnitude

        return apply_operation(img, operations_[op_idx], magnitude);
    }

private:
    std::vector<std::string> operations_;

    void initialize_operations() {
        operations_ = {
            "AutoContrast", "Equalize", "Invert", "Rotate",
            "Solarize", "Color", "Contrast", "Brightness",
            "ShearX", "ShearY", "TranslateX", "TranslateY"
        };
    }

    ImageData apply_operation(const ImageData& img, const std::string& op_name, float mag) {
        if (op_name == "Rotate") {
            RandomRotation aug(-30.0f * mag, 30.0f * mag);
            return aug.apply(img);
        } else if (op_name == "Brightness") {
            RandomBrightness aug(-0.3f * mag, 0.3f * mag);
            return aug.apply(img);
        } else if (op_name == "Contrast") {
            RandomContrast aug(1.0f - 0.3f * mag, 1.0f + 0.3f * mag);
            return aug.apply(img);
        } else if (op_name == "Color") {
            RandomSaturation aug(1.0f - 0.3f * mag, 1.0f + 0.3f * mag);
            return aug.apply(img);
        } else if (op_name == "Invert") {
            ImageData result = img;
            for (auto& val : result.data) {
                val = 1.0f - val;
            }
            return result;
        }

        return img;
    }
};

} // namespace data_augmentation
} // namespace hala
