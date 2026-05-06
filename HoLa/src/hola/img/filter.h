#pragma once
#include "hola/img/image.h"
#include <vector>

namespace hola::img {

// Convolution kernel
struct Kernel {
    std::vector<f32> data;
    i32 width = 0;
    i32 height = 0;
    f32 divisor = 1.0f;
    f32 bias = 0.0f;

    static Kernel gaussian(i32 radius, f32 sigma);
    static Kernel box(i32 radius);
    static Kernel sharpen();
    static Kernel edge_detect();
    static Kernel emboss();
    static Kernel unsharp_mask(i32 radius, f32 sigma, f32 amount);
};

// Shared 1D Gaussian kernel builder used by image filters and migration wrappers.
std::vector<f32> gaussian_kernel_1d(f32 sigma);

// Apply convolution kernel to image
Result<std::shared_ptr<Image>> convolve(const Image& src, const Kernel& kernel);

// Specific filters
Result<std::shared_ptr<Image>> gaussian_blur(const Image& src, f32 sigma);
Result<std::shared_ptr<Image>> gaussian_blur(const Image& src, f32 sigma_x, f32 sigma_y);
Result<std::shared_ptr<Image>> box_blur(const Image& src, i32 radius);
Result<std::shared_ptr<Image>> box_blur(const Image& src, i32 radius_x, i32 radius_y, i32 iterations);
Result<std::shared_ptr<Image>> sharpen(const Image& src, f32 amount = 1.0f);
Result<std::shared_ptr<Image>> unsharp_mask(const Image& src, f32 sigma, f32 amount, f32 threshold = 0.0f);
Result<std::shared_ptr<Image>> motion_blur(const Image& src, f32 angle_deg, i32 distance);
// center_x/center_y are normalized coordinates in [0, 1].
Result<std::shared_ptr<Image>> radial_blur(const Image& src,
                                           f32 center_x,
                                           f32 center_y,
                                           f32 strength);
Result<std::shared_ptr<Image>> bilateral_filter(const Image& src,
                                                f32 spatial_sigma,
                                                f32 range_sigma);
Result<std::shared_ptr<Image>> median_filter(const Image& src, i32 radius);

} // namespace hola::img
