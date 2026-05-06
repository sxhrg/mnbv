#pragma once

#include "augmentation_base.hpp"
#include <cmath>
#include <algorithm>

namespace hala {
namespace data_augmentation {

// ============================================================================
// Geometric Transformations
// ============================================================================

// Random rotation
class RandomRotation : public Augmentation<ImageData> {
public:
    RandomRotation(float min_angle, float max_angle)
        : min_angle_(min_angle), max_angle_(max_angle) {}

    ImageData apply(const ImageData& img) override {
        float angle = RandomUtils::uniform(min_angle_, max_angle_, rng_);
        return rotate(img, angle);
    }

private:
    float min_angle_, max_angle_;

    ImageData rotate(const ImageData& img, float angle) {
        ImageData result(img.height, img.width, img.channels);
        float rad = angle * M_PI / 180.0f;
        float cos_a = std::cos(rad);
        float sin_a = std::sin(rad);

        int cx = img.width / 2;
        int cy = img.height / 2;

        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                int src_x = static_cast<int>((x - cx) * cos_a - (y - cy) * sin_a + cx);
                int src_y = static_cast<int>((x - cx) * sin_a + (y - cy) * cos_a + cy);

                if (src_x >= 0 && src_x < img.width && src_y >= 0 && src_y < img.height) {
                    for (int c = 0; c < img.channels; ++c) {
                        result.at(y, x, c) = img.at(src_y, src_x, c);
                    }
                }
            }
        }
        return result;
    }
};

// Random horizontal flip
class RandomHorizontalFlip : public Augmentation<ImageData> {
public:
    ImageData apply(const ImageData& img) override {
        ImageData result(img.height, img.width, img.channels);
        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                for (int c = 0; c < img.channels; ++c) {
                    result.at(y, x, c) = img.at(y, img.width - 1 - x, c);
                }
            }
        }
        return result;
    }
};

// Random vertical flip
class RandomVerticalFlip : public Augmentation<ImageData> {
public:
    ImageData apply(const ImageData& img) override {
        ImageData result(img.height, img.width, img.channels);
        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                for (int c = 0; c < img.channels; ++c) {
                    result.at(y, x, c) = img.at(img.height - 1 - y, x, c);
                }
            }
        }
        return result;
    }
};

// Random crop
class RandomCrop : public Augmentation<ImageData> {
public:
    RandomCrop(int crop_height, int crop_width)
        : crop_height_(crop_height), crop_width_(crop_width) {}

    ImageData apply(const ImageData& img) override {
        int max_y = img.height - crop_height_;
        int max_x = img.width - crop_width_;

        int start_y = RandomUtils::randint(0, std::max(0, max_y), rng_);
        int start_x = RandomUtils::randint(0, std::max(0, max_x), rng_);

        ImageData result(crop_height_, crop_width_, img.channels);
        for (int y = 0; y < crop_height_; ++y) {
            for (int x = 0; x < crop_width_; ++x) {
                for (int c = 0; c < img.channels; ++c) {
                    result.at(y, x, c) = img.at(start_y + y, start_x + x, c);
                }
            }
        }
        return result;
    }

private:
    int crop_height_, crop_width_;
};

// Random resize (scale)
class RandomResize : public Augmentation<ImageData> {
public:
    RandomResize(float min_scale, float max_scale)
        : min_scale_(min_scale), max_scale_(max_scale) {}

    ImageData apply(const ImageData& img) override {
        float scale = RandomUtils::uniform(min_scale_, max_scale_, rng_);
        int new_h = static_cast<int>(img.height * scale);
        int new_w = static_cast<int>(img.width * scale);
        return resize(img, new_h, new_w);
    }

private:
    float min_scale_, max_scale_;

    ImageData resize(const ImageData& img, int new_h, int new_w) {
        ImageData result(new_h, new_w, img.channels);
        float scale_y = static_cast<float>(img.height) / new_h;
        float scale_x = static_cast<float>(img.width) / new_w;

        for (int y = 0; y < new_h; ++y) {
            for (int x = 0; x < new_w; ++x) {
                int src_y = static_cast<int>(y * scale_y);
                int src_x = static_cast<int>(x * scale_x);
                for (int c = 0; c < img.channels; ++c) {
                    result.at(y, x, c) = img.at(src_y, src_x, c);
                }
            }
        }
        return result;
    }
};

// ============================================================================
// Color Transformations
// ============================================================================

// Random brightness
class RandomBrightness : public Augmentation<ImageData> {
public:
    RandomBrightness(float min_factor, float max_factor)
        : min_factor_(min_factor), max_factor_(max_factor) {}

    ImageData apply(const ImageData& img) override {
        float factor = RandomUtils::uniform(min_factor_, max_factor_, rng_);
        ImageData result = img;
        for (auto& val : result.data) {
            val = std::clamp(val + factor, 0.0f, 1.0f);
        }
        return result;
    }

private:
    float min_factor_, max_factor_;
};

// Random contrast
class RandomContrast : public Augmentation<ImageData> {
public:
    RandomContrast(float min_factor, float max_factor)
        : min_factor_(min_factor), max_factor_(max_factor) {}

    ImageData apply(const ImageData& img) override {
        float factor = RandomUtils::uniform(min_factor_, max_factor_, rng_);
        ImageData result = img;

        // Calculate mean
        float mean = 0.0f;
        for (const auto& val : result.data) {
            mean += val;
        }
        mean /= result.data.size();

        // Apply contrast
        for (auto& val : result.data) {
            val = std::clamp(mean + factor * (val - mean), 0.0f, 1.0f);
        }
        return result;
    }

private:
    float min_factor_, max_factor_;
};

// Random saturation
class RandomSaturation : public Augmentation<ImageData> {
public:
    RandomSaturation(float min_factor, float max_factor)
        : min_factor_(min_factor), max_factor_(max_factor) {}

    ImageData apply(const ImageData& img) override {
        if (img.channels != 3) return img;

        float factor = RandomUtils::uniform(min_factor_, max_factor_, rng_);
        ImageData result = img;

        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                float r = img.at(y, x, 0);
                float g = img.at(y, x, 1);
                float b = img.at(y, x, 2);

                float gray = 0.299f * r + 0.587f * g + 0.114f * b;

                result.at(y, x, 0) = std::clamp(gray + factor * (r - gray), 0.0f, 1.0f);
                result.at(y, x, 1) = std::clamp(gray + factor * (g - gray), 0.0f, 1.0f);
                result.at(y, x, 2) = std::clamp(gray + factor * (b - gray), 0.0f, 1.0f);
            }
        }
        return result;
    }

private:
    float min_factor_, max_factor_;
};

// Random hue
class RandomHue : public Augmentation<ImageData> {
public:
    RandomHue(float min_delta, float max_delta)
        : min_delta_(min_delta), max_delta_(max_delta) {}

    ImageData apply(const ImageData& img) override {
        if (img.channels != 3) return img;

        float delta = RandomUtils::uniform(min_delta_, max_delta_, rng_);
        ImageData result = img;

        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                float r = img.at(y, x, 0);
                float g = img.at(y, x, 1);
                float b = img.at(y, x, 2);

                auto [h, s, v] = rgb_to_hsv(r, g, b);
                h = std::fmod(h + delta, 360.0f);
                if (h < 0) h += 360.0f;

                auto [nr, ng, nb] = hsv_to_rgb(h, s, v);
                result.at(y, x, 0) = nr;
                result.at(y, x, 1) = ng;
                result.at(y, x, 2) = nb;
            }
        }
        return result;
    }

private:
    float min_delta_, max_delta_;

    std::tuple<float, float, float> rgb_to_hsv(float r, float g, float b) {
        float max_val = std::max({r, g, b});
        float min_val = std::min({r, g, b});
        float delta = max_val - min_val;

        float h = 0.0f;
        if (delta > 0) {
            if (max_val == r) {
                h = 60.0f * std::fmod((g - b) / delta, 6.0f);
            } else if (max_val == g) {
                h = 60.0f * ((b - r) / delta + 2.0f);
            } else {
                h = 60.0f * ((r - g) / delta + 4.0f);
            }
        }
        if (h < 0) h += 360.0f;

        float s = (max_val > 0) ? (delta / max_val) : 0.0f;
        float v = max_val;

        return {h, s, v};
    }

    std::tuple<float, float, float> hsv_to_rgb(float h, float s, float v) {
        float c = v * s;
        float x = c * (1.0f - std::abs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
        float m = v - c;

        float r, g, b;
        if (h < 60) {
            r = c; g = x; b = 0;
        } else if (h < 120) {
            r = x; g = c; b = 0;
        } else if (h < 180) {
            r = 0; g = c; b = x;
        } else if (h < 240) {
            r = 0; g = x; b = c;
        } else if (h < 300) {
            r = x; g = 0; b = c;
        } else {
            r = c; g = 0; b = x;
        }

        return {r + m, g + m, b + m};
    }
};

// Color jitter - combines brightness, contrast, saturation, hue
class ColorJitter : public Augmentation<ImageData> {
public:
    ColorJitter(float brightness = 0.0f, float contrast = 0.0f,
                float saturation = 0.0f, float hue = 0.0f)
        : brightness_(brightness), contrast_(contrast),
          saturation_(saturation), hue_(hue) {}

    ImageData apply(const ImageData& img) override {
        ImageData result = img;

        // Random order of transformations
        std::vector<int> order = {0, 1, 2, 3};
        std::shuffle(order.begin(), order.end(), rng_);

        for (int op : order) {
            switch (op) {
                case 0:
                    if (brightness_ > 0) {
                        RandomBrightness aug(-brightness_, brightness_);
                        aug.set_seed(rng_());
                        result = aug.apply(result);
                    }
                    break;
                case 1:
                    if (contrast_ > 0) {
                        RandomContrast aug(1.0f - contrast_, 1.0f + contrast_);
                        aug.set_seed(rng_());
                        result = aug.apply(result);
                    }
                    break;
                case 2:
                    if (saturation_ > 0) {
                        RandomSaturation aug(1.0f - saturation_, 1.0f + saturation_);
                        aug.set_seed(rng_());
                        result = aug.apply(result);
                    }
                    break;
                case 3:
                    if (hue_ > 0) {
                        RandomHue aug(-hue_, hue_);
                        aug.set_seed(rng_());
                        result = aug.apply(result);
                    }
                    break;
            }
        }
        return result;
    }

private:
    float brightness_, contrast_, saturation_, hue_;
};

} // namespace data_augmentation
} // namespace hala
