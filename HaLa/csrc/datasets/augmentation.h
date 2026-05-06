#ifndef HALA_DATASET_AUGMENTATION_H
#define HALA_DATASET_AUGMENTATION_H

#include <vector>
#include <random>
#include <cmath>
#include <algorithm>

namespace hala {
namespace datasets {

// 数据增强基类
class Augmentation {
public:
    virtual ~Augmentation() = default;
    virtual std::vector<double> apply(const std::vector<double>& data) = 0;
};

// 图像增强
class ImageAugmentation {
public:
    // 随机水平翻转
    static std::vector<double> random_horizontal_flip(
        const std::vector<double>& image,
        int height, int width, int channels,
        double probability = 0.5) {

        static std::mt19937 rng(std::random_device{}());
        static std::uniform_real_distribution<double> dist(0.0, 1.0);

        if (dist(rng) > probability) {
            return image;
        }

        std::vector<double> flipped(image.size());
        for (int h = 0; h < height; ++h) {
            for (int w = 0; w < width; ++w) {
                for (int c = 0; c < channels; ++c) {
                    int src_idx = (h * width + w) * channels + c;
                    int dst_idx = (h * width + (width - 1 - w)) * channels + c;
                    flipped[dst_idx] = image[src_idx];
                }
            }
        }
        return flipped;
    }

    // 随机垂直翻转
    static std::vector<double> random_vertical_flip(
        const std::vector<double>& image,
        int height, int width, int channels,
        double probability = 0.5) {

        static std::mt19937 rng(std::random_device{}());
        static std::uniform_real_distribution<double> dist(0.0, 1.0);

        if (dist(rng) > probability) {
            return image;
        }

        std::vector<double> flipped(image.size());
        for (int h = 0; h < height; ++h) {
            for (int w = 0; w < width; ++w) {
                for (int c = 0; c < channels; ++c) {
                    int src_idx = (h * width + w) * channels + c;
                    int dst_idx = ((height - 1 - h) * width + w) * channels + c;
                    flipped[dst_idx] = image[src_idx];
                }
            }
        }
        return flipped;
    }

    // 随机旋转
    static std::vector<double> random_rotation(
        const std::vector<double>& image,
        int height, int width, int channels,
        double max_angle = 30.0) {

        static std::mt19937 rng(std::random_device{}());
        static std::uniform_real_distribution<double> angle_dist(-max_angle, max_angle);

        double angle = angle_dist(rng) * M_PI / 180.0;
        double cos_a = std::cos(angle);
        double sin_a = std::sin(angle);

        std::vector<double> rotated(image.size(), 0.0);

        int center_h = height / 2;
        int center_w = width / 2;

        for (int h = 0; h < height; ++h) {
            for (int w = 0; w < width; ++w) {
                // 计算旋转后的坐标
                int dh = h - center_h;
                int dw = w - center_w;

                int src_h = static_cast<int>(dh * cos_a - dw * sin_a + center_h);
                int src_w = static_cast<int>(dh * sin_a + dw * cos_a + center_w);

                if (src_h >= 0 && src_h < height && src_w >= 0 && src_w < width) {
                    for (int c = 0; c < channels; ++c) {
                        int src_idx = (src_h * width + src_w) * channels + c;
                        int dst_idx = (h * width + w) * channels + c;
                        rotated[dst_idx] = image[src_idx];
                    }
                }
            }
        }

        return rotated;
    }

    // 随机裁剪
    static std::vector<double> random_crop(
        const std::vector<double>& image,
        int height, int width, int channels,
        int crop_height, int crop_width) {

        static std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<int> h_dist(0, height - crop_height);
        std::uniform_int_distribution<int> w_dist(0, width - crop_width);

        int start_h = h_dist(rng);
        int start_w = w_dist(rng);

        std::vector<double> cropped(crop_height * crop_width * channels);

        for (int h = 0; h < crop_height; ++h) {
            for (int w = 0; w < crop_width; ++w) {
                for (int c = 0; c < channels; ++c) {
                    int src_idx = ((start_h + h) * width + (start_w + w)) * channels + c;
                    int dst_idx = (h * crop_width + w) * channels + c;
                    cropped[dst_idx] = image[src_idx];
                }
            }
        }

        return cropped;
    }

    // 随机亮度调整
    static std::vector<double> random_brightness(
        const std::vector<double>& image,
        double max_delta = 0.2) {

        static std::mt19937 rng(std::random_device{}());
        static std::uniform_real_distribution<double> dist(-max_delta, max_delta);

        double delta = dist(rng);
        std::vector<double> adjusted(image.size());

        for (size_t i = 0; i < image.size(); ++i) {
            adjusted[i] = std::clamp(image[i] + delta, 0.0, 1.0);
        }

        return adjusted;
    }

    // 随机对比度调整
    static std::vector<double> random_contrast(
        const std::vector<double>& image,
        double lower = 0.8, double upper = 1.2) {

        static std::mt19937 rng(std::random_device{}());
        static std::uniform_real_distribution<double> dist(lower, upper);

        double factor = dist(rng);
        double mean = std::accumulate(image.begin(), image.end(), 0.0) / image.size();

        std::vector<double> adjusted(image.size());
        for (size_t i = 0; i < image.size(); ++i) {
            adjusted[i] = std::clamp((image[i] - mean) * factor + mean, 0.0, 1.0);
        }

        return adjusted;
    }

    // 添加高斯噪声
    static std::vector<double> add_gaussian_noise(
        const std::vector<double>& image,
        double mean = 0.0, double std_dev = 0.01) {

        static std::mt19937 rng(std::random_device{}());
        std::normal_distribution<double> dist(mean, std_dev);

        std::vector<double> noisy(image.size());
        for (size_t i = 0; i < image.size(); ++i) {
            noisy[i] = std::clamp(image[i] + dist(rng), 0.0, 1.0);
        }

        return noisy;
    }

    // 随机擦除
    static std::vector<double> random_erasing(
        const std::vector<double>& image,
        int height, int width, int channels,
        double probability = 0.5,
        double area_ratio_range_min = 0.02,
        double area_ratio_range_max = 0.4) {

        static std::mt19937 rng(std::random_device{}());
        static std::uniform_real_distribution<double> prob_dist(0.0, 1.0);

        if (prob_dist(rng) > probability) {
            return image;
        }

        std::uniform_real_distribution<double> area_dist(area_ratio_range_min, area_ratio_range_max);
        double area_ratio = area_dist(rng);

        int erase_area = static_cast<int>(height * width * area_ratio);
        int erase_h = static_cast<int>(std::sqrt(erase_area));
        int erase_w = erase_area / erase_h;

        std::uniform_int_distribution<int> h_dist(0, height - erase_h);
        std::uniform_int_distribution<int> w_dist(0, width - erase_w);

        int start_h = h_dist(rng);
        int start_w = w_dist(rng);

        std::vector<double> erased = image;
        std::uniform_real_distribution<double> value_dist(0.0, 1.0);

        for (int h = start_h; h < start_h + erase_h && h < height; ++h) {
            for (int w = start_w; w < start_w + erase_w && w < width; ++w) {
                for (int c = 0; c < channels; ++c) {
                    int idx = (h * width + w) * channels + c;
                    erased[idx] = value_dist(rng);
                }
            }
        }

        return erased;
    }
};

// 时间序列增强
class TimeSeriesAugmentation {
public:
    // 时间扭曲
    static std::vector<double> time_warping(
        const std::vector<double>& series,
        double sigma = 0.2) {

        static std::mt19937 rng(std::random_device{}());
        std::normal_distribution<double> dist(1.0, sigma);

        std::vector<double> warped;
        warped.reserve(series.size());

        double cumulative_time = 0.0;
        for (size_t i = 0; i < series.size(); ++i) {
            cumulative_time += dist(rng);
            int idx = static_cast<int>(cumulative_time) % series.size();
            warped.push_back(series[idx]);
        }

        return warped;
    }

    // 幅度缩放
    static std::vector<double> magnitude_scaling(
        const std::vector<double>& series,
        double sigma = 0.1) {

        static std::mt19937 rng(std::random_device{}());
        std::normal_distribution<double> dist(1.0, sigma);

        double scale = dist(rng);
        std::vector<double> scaled(series.size());

        for (size_t i = 0; i < series.size(); ++i) {
            scaled[i] = series[i] * scale;
        }

        return scaled;
    }

    // 时间偏移
    static std::vector<double> time_shift(
        const std::vector<double>& series,
        int max_shift = 10) {

        static std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<int> dist(-max_shift, max_shift);

        int shift = dist(rng);
        std::vector<double> shifted(series.size());

        for (size_t i = 0; i < series.size(); ++i) {
            int src_idx = static_cast<int>(i) - shift;
            if (src_idx < 0) src_idx += series.size();
            if (src_idx >= static_cast<int>(series.size())) src_idx -= series.size();
            shifted[i] = series[src_idx];
        }

        return shifted;
    }

    // 窗口切片
    static std::vector<double> window_slice(
        const std::vector<double>& series,
        double reduce_ratio = 0.9) {

        static std::mt19937 rng(std::random_device{}());

        int target_len = static_cast<int>(series.size() * reduce_ratio);
        std::uniform_int_distribution<int> dist(0, series.size() - target_len);

        int start = dist(rng);
        return std::vector<double>(series.begin() + start, series.begin() + start + target_len);
    }
};

// 文本增强
class TextAugmentation {
public:
    // 同义词替换
    static std::vector<double> synonym_replacement(
        const std::vector<double>& embedding,
        double noise_level = 0.1) {

        static std::mt19937 rng(std::random_device{}());
        std::normal_distribution<double> dist(0.0, noise_level);

        std::vector<double> augmented(embedding.size());
        for (size_t i = 0; i < embedding.size(); ++i) {
            augmented[i] = embedding[i] + dist(rng);
        }

        return augmented;
    }

    // 随机插入
    static std::vector<double> random_insertion(
        const std::vector<double>& sequence,
        double probability = 0.1) {

        static std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<double> prob_dist(0.0, 1.0);
        std::uniform_real_distribution<double> value_dist(-1.0, 1.0);

        std::vector<double> augmented;
        for (double val : sequence) {
            augmented.push_back(val);
            if (prob_dist(rng) < probability) {
                augmented.push_back(value_dist(rng));
            }
        }

        return augmented;
    }

    // 随机删除
    static std::vector<double> random_deletion(
        const std::vector<double>& sequence,
        double probability = 0.1) {

        static std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<double> dist(0.0, 1.0);

        std::vector<double> augmented;
        for (double val : sequence) {
            if (dist(rng) > probability) {
                augmented.push_back(val);
            }
        }

        return augmented.empty() ? sequence : augmented;
    }

    // 随机交换
    static std::vector<double> random_swap(
        const std::vector<double>& sequence,
        int num_swaps = 1) {

        static std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<int> dist(0, sequence.size() - 1);

        std::vector<double> augmented = sequence;
        for (int i = 0; i < num_swaps; ++i) {
            int idx1 = dist(rng);
            int idx2 = dist(rng);
            std::swap(augmented[idx1], augmented[idx2]);
        }

        return augmented;
    }
};

} // namespace datasets
} // namespace hala

#endif // HALA_DATASET_AUGMENTATION_H
