#ifndef HALA_CONTRASTIVE_AUGMENTATION_HPP
#define HALA_CONTRASTIVE_AUGMENTATION_HPP

#include <vector>
#include <random>
#include <cmath>
#include <algorithm>

namespace hala {
namespace contrastive {

// Data Augmentation for Contrastive Learning
class DataAugmentation {
private:
    std::mt19937 gen_;

public:
    DataAugmentation(unsigned int seed = std::random_device{}()) : gen_(seed) {}

    // Random crop
    std::vector<std::vector<double>> random_crop(
        const std::vector<std::vector<double>>& image,
        int crop_height, int crop_width) {

        int height = image.size();
        int width = image[0].size();

        std::uniform_int_distribution<> dist_h(0, height - crop_height);
        std::uniform_int_distribution<> dist_w(0, width - crop_width);

        int start_h = dist_h(gen_);
        int start_w = dist_w(gen_);

        std::vector<std::vector<double>> cropped(crop_height, std::vector<double>(crop_width));
        for (int i = 0; i < crop_height; ++i) {
            for (int j = 0; j < crop_width; ++j) {
                cropped[i][j] = image[start_h + i][start_w + j];
            }
        }

        return cropped;
    }

    // Color jitter
    std::vector<std::vector<std::vector<double>>> color_jitter(
        const std::vector<std::vector<std::vector<double>>>& image,
        double brightness = 0.4, double contrast = 0.4,
        double saturation = 0.4, double hue = 0.1) {

        auto result = image;

        // Brightness
        std::uniform_real_distribution<> bright_dist(1.0 - brightness, 1.0 + brightness);
        double bright_factor = bright_dist(gen_);

        // Contrast
        std::uniform_real_distribution<> contrast_dist(1.0 - contrast, 1.0 + contrast);
        double contrast_factor = contrast_dist(gen_);

        for (size_t c = 0; c < result.size(); ++c) {
            for (size_t i = 0; i < result[c].size(); ++i) {
                for (size_t j = 0; j < result[c][i].size(); ++j) {
                    // Apply brightness
                    result[c][i][j] *= bright_factor;

                    // Apply contrast
                    result[c][i][j] = (result[c][i][j] - 0.5) * contrast_factor + 0.5;

                    // Clamp to [0, 1]
                    result[c][i][j] = std::max(0.0, std::min(1.0, result[c][i][j]));
                }
            }
        }

        return result;
    }

    // Gaussian blur
    std::vector<std::vector<double>> gaussian_blur(
        const std::vector<std::vector<double>>& image,
        int kernel_size = 5, double sigma = 1.0) {

        int height = image.size();
        int width = image[0].size();

        // Create Gaussian kernel
        std::vector<std::vector<double>> kernel(kernel_size, std::vector<double>(kernel_size));
        double sum = 0.0;
        int half = kernel_size / 2;

        for (int i = 0; i < kernel_size; ++i) {
            for (int j = 0; j < kernel_size; ++j) {
                int x = i - half;
                int y = j - half;
                kernel[i][j] = std::exp(-(x * x + y * y) / (2.0 * sigma * sigma));
                sum += kernel[i][j];
            }
        }

        // Normalize kernel
        for (int i = 0; i < kernel_size; ++i) {
            for (int j = 0; j < kernel_size; ++j) {
                kernel[i][j] /= sum;
            }
        }

        // Apply convolution
        std::vector<std::vector<double>> blurred(height, std::vector<double>(width, 0.0));
        for (int i = half; i < height - half; ++i) {
            for (int j = half; j < width - half; ++j) {
                double value = 0.0;
                for (int ki = 0; ki < kernel_size; ++ki) {
                    for (int kj = 0; kj < kernel_size; ++kj) {
                        value += image[i - half + ki][j - half + kj] * kernel[ki][kj];
                    }
                }
                blurred[i][j] = value;
            }
        }

        return blurred;
    }

    // Random horizontal flip
    std::vector<std::vector<double>> random_horizontal_flip(
        const std::vector<std::vector<double>>& image, double prob = 0.5) {

        std::uniform_real_distribution<> dist(0.0, 1.0);
        if (dist(gen_) > prob) {
            return image;
        }

        int height = image.size();
        int width = image[0].size();

        std::vector<std::vector<double>> flipped(height, std::vector<double>(width));
        for (int i = 0; i < height; ++i) {
            for (int j = 0; j < width; ++j) {
                flipped[i][j] = image[i][width - 1 - j];
            }
        }

        return flipped;
    }

    // Mixup augmentation
    struct MixupResult {
        std::vector<double> mixed_data;
        double lambda;
    };

    MixupResult mixup(const std::vector<double>& data1,
                     const std::vector<double>& data2,
                     double alpha = 1.0) {
        std::gamma_distribution<> dist(alpha, 1.0);
        double lambda = dist(gen_);
        lambda = std::max(lambda, 1.0 - lambda);

        MixupResult result;
        result.lambda = lambda;
        result.mixed_data.resize(data1.size());

        for (size_t i = 0; i < data1.size(); ++i) {
            result.mixed_data[i] = lambda * data1[i] + (1.0 - lambda) * data2[i];
        }

        return result;
    }

    // CutMix augmentation
    struct CutMixResult {
        std::vector<std::vector<double>> mixed_image;
        double lambda;
    };

    CutMixResult cutmix(const std::vector<std::vector<double>>& image1,
                       const std::vector<std::vector<double>>& image2,
                       double alpha = 1.0) {
        int height = image1.size();
        int width = image1[0].size();

        std::gamma_distribution<> dist(alpha, 1.0);
        double lambda = dist(gen_);

        // Compute box size
        int cut_h = static_cast<int>(height * std::sqrt(1.0 - lambda));
        int cut_w = static_cast<int>(width * std::sqrt(1.0 - lambda));

        // Random box position
        std::uniform_int_distribution<> dist_h(0, height - cut_h);
        std::uniform_int_distribution<> dist_w(0, width - cut_w);
        int cx = dist_h(gen_);
        int cy = dist_w(gen_);

        CutMixResult result;
        result.mixed_image = image1;
        result.lambda = 1.0 - (cut_h * cut_w) / static_cast<double>(height * width);

        // Apply cutmix
        for (int i = cx; i < cx + cut_h && i < height; ++i) {
            for (int j = cy; j < cy + cut_w && j < width; ++j) {
                result.mixed_image[i][j] = image2[i][j];
            }
        }

        return result;
    }

    // Random grayscale
    std::vector<std::vector<std::vector<double>>> random_grayscale(
        const std::vector<std::vector<std::vector<double>>>& image, double prob = 0.2) {

        std::uniform_real_distribution<> dist(0.0, 1.0);
        if (dist(gen_) > prob) {
            return image;
        }

        size_t height = image[0].size();
        size_t width = image[0][0].size();

        std::vector<std::vector<std::vector<double>>> gray = image;

        for (size_t i = 0; i < height; ++i) {
            for (size_t j = 0; j < width; ++j) {
                double gray_val = 0.299 * image[0][i][j] +
                                 0.587 * image[1][i][j] +
                                 0.114 * image[2][i][j];
                gray[0][i][j] = gray_val;
                gray[1][i][j] = gray_val;
                gray[2][i][j] = gray_val;
            }
        }

        return gray;
    }
};

} // namespace contrastive
} // namespace hala

#endif // HALA_CONTRASTIVE_AUGMENTATION_HPP
