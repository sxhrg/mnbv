#pragma once

#include "augmentation_base.hpp"
#include <cmath>
#include <algorithm>

namespace hala {
namespace data_augmentation {

// ============================================================================
// Noise and Blur
// ============================================================================

// Gaussian noise
class GaussianNoise : public Augmentation<ImageData> {
public:
    GaussianNoise(float mean, float std)
        : mean_(mean), std_(std) {}

    ImageData apply(const ImageData& img) override {
        ImageData result = img;
        for (auto& val : result.data) {
            float noise = RandomUtils::normal(mean_, std_, rng_);
            val = std::clamp(val + noise, 0.0f, 1.0f);
        }
        return result;
    }

private:
    float mean_, std_;
};

// Salt and pepper noise
class SaltPepperNoise : public Augmentation<ImageData> {
public:
    SaltPepperNoise(float prob)
        : prob_(prob) {}

    ImageData apply(const ImageData& img) override {
        ImageData result = img;
        for (auto& val : result.data) {
            float r = random_(rng_);
            if (r < prob_ / 2) {
                val = 0.0f;  // Pepper
            } else if (r < prob_) {
                val = 1.0f;  // Salt
            }
        }
        return result;
    }

private:
    float prob_;
};

// Gaussian blur
class GaussianBlur : public Augmentation<ImageData> {
public:
    GaussianBlur(int kernel_size, float sigma)
        : kernel_size_(kernel_size), sigma_(sigma) {
        create_kernel();
    }

    ImageData apply(const ImageData& img) override {
        ImageData result(img.height, img.width, img.channels);
        int half = kernel_size_ / 2;

        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                for (int c = 0; c < img.channels; ++c) {
                    float sum = 0.0f;
                    float weight_sum = 0.0f;

                    for (int ky = -half; ky <= half; ++ky) {
                        for (int kx = -half; kx <= half; ++kx) {
                            int ny = y + ky;
                            int nx = x + kx;

                            if (ny >= 0 && ny < img.height && nx >= 0 && nx < img.width) {
                                float weight = kernel_[(ky + half) * kernel_size_ + (kx + half)];
                                sum += img.at(ny, nx, c) * weight;
                                weight_sum += weight;
                            }
                        }
                    }

                    result.at(y, x, c) = sum / weight_sum;
                }
            }
        }
        return result;
    }

private:
    int kernel_size_;
    float sigma_;
    std::vector<float> kernel_;

    void create_kernel() {
        kernel_.resize(kernel_size_ * kernel_size_);
        int half = kernel_size_ / 2;
        float sum = 0.0f;

        for (int y = -half; y <= half; ++y) {
            for (int x = -half; x <= half; ++x) {
                float val = std::exp(-(x * x + y * y) / (2 * sigma_ * sigma_));
                kernel_[(y + half) * kernel_size_ + (x + half)] = val;
                sum += val;
            }
        }

        // Normalize
        for (auto& val : kernel_) {
            val /= sum;
        }
    }
};

// Motion blur
class MotionBlur : public Augmentation<ImageData> {
public:
    MotionBlur(int kernel_size, float angle)
        : kernel_size_(kernel_size), angle_(angle) {
        create_kernel();
    }

    ImageData apply(const ImageData& img) override {
        ImageData result(img.height, img.width, img.channels);
        int half = kernel_size_ / 2;

        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                for (int c = 0; c < img.channels; ++c) {
                    float sum = 0.0f;
                    float weight_sum = 0.0f;

                    for (int ky = -half; ky <= half; ++ky) {
                        for (int kx = -half; kx <= half; ++kx) {
                            int ny = y + ky;
                            int nx = x + kx;

                            if (ny >= 0 && ny < img.height && nx >= 0 && nx < img.width) {
                                float weight = kernel_[(ky + half) * kernel_size_ + (kx + half)];
                                if (weight > 0) {
                                    sum += img.at(ny, nx, c) * weight;
                                    weight_sum += weight;
                                }
                            }
                        }
                    }

                    result.at(y, x, c) = (weight_sum > 0) ? (sum / weight_sum) : img.at(y, x, c);
                }
            }
        }
        return result;
    }

private:
    int kernel_size_;
    float angle_;
    std::vector<float> kernel_;

    void create_kernel() {
        kernel_.resize(kernel_size_ * kernel_size_, 0.0f);
        int half = kernel_size_ / 2;
        float rad = angle_ * M_PI / 180.0f;
        float cos_a = std::cos(rad);
        float sin_a = std::sin(rad);

        for (int i = -half; i <= half; ++i) {
            int x = static_cast<int>(i * cos_a + half);
            int y = static_cast<int>(i * sin_a + half);
            if (x >= 0 && x < kernel_size_ && y >= 0 && y < kernel_size_) {
                kernel_[y * kernel_size_ + x] = 1.0f;
            }
        }

        // Normalize
        float sum = 0.0f;
        for (auto val : kernel_) sum += val;
        if (sum > 0) {
            for (auto& val : kernel_) val /= sum;
        }
    }
};

// ============================================================================
// Advanced Augmentations
// ============================================================================

// Cutout
class Cutout : public Augmentation<ImageData> {
public:
    Cutout(int n_holes, int length)
        : n_holes_(n_holes), length_(length) {}

    ImageData apply(const ImageData& img) override {
        ImageData result = img;

        for (int i = 0; i < n_holes_; ++i) {
            int y = RandomUtils::randint(0, img.height - 1, rng_);
            int x = RandomUtils::randint(0, img.width - 1, rng_);

            int y1 = std::max(0, y - length_ / 2);
            int y2 = std::min(img.height, y + length_ / 2);
            int x1 = std::max(0, x - length_ / 2);
            int x2 = std::min(img.width, x + length_ / 2);

            for (int py = y1; py < y2; ++py) {
                for (int px = x1; px < x2; ++px) {
                    for (int c = 0; c < img.channels; ++c) {
                        result.at(py, px, c) = 0.0f;
                    }
                }
            }
        }
        return result;
    }

private:
    int n_holes_, length_;
};

// Random erasing
class RandomErasing : public Augmentation<ImageData> {
public:
    RandomErasing(float prob, float area_ratio_range_min, float area_ratio_range_max,
                  float aspect_ratio_range_min, float aspect_ratio_range_max)
        : prob_(prob), area_min_(area_ratio_range_min), area_max_(area_ratio_range_max),
          aspect_min_(aspect_ratio_range_min), aspect_max_(aspect_ratio_range_max) {}

    ImageData apply(const ImageData& img) override {
        if (random_(rng_) > prob_) {
            return img;
        }

        ImageData result = img;
        int area = img.height * img.width;

        for (int attempt = 0; attempt < 100; ++attempt) {
            float target_area = RandomUtils::uniform(area_min_, area_max_, rng_) * area;
            float aspect_ratio = RandomUtils::uniform(aspect_min_, aspect_max_, rng_);

            int h = static_cast<int>(std::sqrt(target_area * aspect_ratio));
            int w = static_cast<int>(std::sqrt(target_area / aspect_ratio));

            if (w < img.width && h < img.height) {
                int x1 = RandomUtils::randint(0, img.width - w, rng_);
                int y1 = RandomUtils::randint(0, img.height - h, rng_);

                float erase_value = RandomUtils::uniform(0.0f, 1.0f, rng_);

                for (int y = y1; y < y1 + h; ++y) {
                    for (int x = x1; x < x1 + w; ++x) {
                        for (int c = 0; c < img.channels; ++c) {
                            result.at(y, x, c) = erase_value;
                        }
                    }
                }
                break;
            }
        }
        return result;
    }

private:
    float prob_, area_min_, area_max_, aspect_min_, aspect_max_;
};

// GridMask
class GridMask : public Augmentation<ImageData> {
public:
    GridMask(int d1, int d2, float rotate_angle, float ratio)
        : d1_(d1), d2_(d2), rotate_angle_(rotate_angle), ratio_(ratio) {}

    ImageData apply(const ImageData& img) override {
        ImageData result = img;
        int d = RandomUtils::randint(d1_, d2_, rng_);
        float angle = RandomUtils::uniform(-rotate_angle_, rotate_angle_, rng_);

        int h = img.height;
        int w = img.width;
        int hh = static_cast<int>(std::ceil(std::sqrt(h * h + w * w)));

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int grid_x = x / d;
                int grid_y = y / d;

                if ((grid_x + grid_y) % 2 == 0) {
                    for (int c = 0; c < img.channels; ++c) {
                        result.at(y, x, c) = 0.0f;
                    }
                }
            }
        }
        return result;
    }

private:
    int d1_, d2_;
    float rotate_angle_, ratio_;
};

// Mixup (requires two images)
class Mixup {
public:
    Mixup(float alpha) : alpha_(alpha) {}

    ImageData apply(const ImageData& img1, const ImageData& img2, float lambda) {
        if (img1.height != img2.height || img1.width != img2.width ||
            img1.channels != img2.channels) {
            return img1;
        }

        ImageData result(img1.height, img1.width, img1.channels);
        for (size_t i = 0; i < img1.data.size(); ++i) {
            result.data[i] = lambda * img1.data[i] + (1.0f - lambda) * img2.data[i];
        }
        return result;
    }

    float sample_lambda(std::mt19937& rng) {
        std::gamma_distribution<float> gamma(alpha_, 1.0f);
        float x1 = gamma(rng);
        float x2 = gamma(rng);
        return x1 / (x1 + x2);
    }

private:
    float alpha_;
};

// CutMix (requires two images)
class CutMix {
public:
    CutMix(float alpha) : alpha_(alpha) {}

    ImageData apply(const ImageData& img1, const ImageData& img2,
                    std::mt19937& rng) {
        if (img1.height != img2.height || img1.width != img2.width ||
            img1.channels != img2.channels) {
            return img1;
        }

        ImageData result = img1;

        // Sample lambda
        std::gamma_distribution<float> gamma(alpha_, 1.0f);
        float x1 = gamma(rng);
        float x2 = gamma(rng);
        float lambda = x1 / (x1 + x2);

        // Get bounding box
        int W = img1.width;
        int H = img1.height;
        float cut_rat = std::sqrt(1.0f - lambda);
        int cut_w = static_cast<int>(W * cut_rat);
        int cut_h = static_cast<int>(H * cut_rat);

        std::uniform_int_distribution<int> dist_x(0, W);
        std::uniform_int_distribution<int> dist_y(0, H);
        int cx = dist_x(rng);
        int cy = dist_y(rng);

        int bbx1 = std::max(0, cx - cut_w / 2);
        int bby1 = std::max(0, cy - cut_h / 2);
        int bbx2 = std::min(W, cx + cut_w / 2);
        int bby2 = std::min(H, cy + cut_h / 2);

        // Apply cutmix
        for (int y = bby1; y < bby2; ++y) {
            for (int x = bbx1; x < bbx2; ++x) {
                for (int c = 0; c < img1.channels; ++c) {
                    result.at(y, x, c) = img2.at(y, x, c);
                }
            }
        }

        return result;
    }

private:
    float alpha_;
};

} // namespace data_augmentation
} // namespace hala
