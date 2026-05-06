#include "hola/cv/features.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <numeric>

namespace hola::cv {

// ---- helpers ----

// Read pixel luminance from RGBA32F image at (x, y), clamped
static f32 read_gray(const img::Image& img, i32 x, i32 y) {
    x = std::clamp(x, 0, img.width() - 1);
    y = std::clamp(y, 0, img.height() - 1);
    const f32* row = reinterpret_cast<const f32*>(img.row(y));
    return row[x * 4]; // R channel holds grayscale value
}

// Write all 4 channels of RGBA32F pixel
static void write_pixel(img::Image& img, i32 x, i32 y, f32 v) {
    f32* row = reinterpret_cast<f32*>(img.row(y));
    i32 idx = x * 4;
    row[idx + 0] = v;
    row[idx + 1] = v;
    row[idx + 2] = v;
    row[idx + 3] = 1.0f;
}

// Ensure image is RGBA32F grayscale
static Result<std::shared_ptr<img::Image>> ensure_gray32f(const img::Image& image) {
    if (image.format() == PixelFormat::RGBA32F) {
        // Check if already grayscale (R==G==B for first pixel)
        const f32* p = reinterpret_cast<const f32*>(image.row(0));
        if (p[0] == p[1] && p[1] == p[2]) {
            // Already grayscale RGBA32F, clone it
            return std::shared_ptr<img::Image>(image.clone());
        }
    }
    return to_grayscale(image);
}

// ---- to_grayscale ----

Result<std::shared_ptr<img::Image>> to_grayscale(const img::Image& image) {
    // Convert to RGBA32F first if needed
    std::shared_ptr<img::Image> src;
    if (image.format() != PixelFormat::RGBA32F) {
        auto conv = img::convert(image, PixelFormat::RGBA32F);
        if (!conv.ok()) return conv.error();
        src = conv.value();
    } else {
        src = image.clone();
    }

    auto result = img::Image::create(image.width(), image.height(), PixelFormat::RGBA32F);
    if (!result.ok()) return result.error();
    auto dst = result.value();

    for (i32 y = 0; y < image.height(); ++y) {
        const f32* sp = reinterpret_cast<const f32*>(src->row(y));
        f32* dp = reinterpret_cast<f32*>(dst->row(y));
        for (i32 x = 0; x < image.width(); ++x) {
            f32 gray = 0.299f * sp[x * 4 + 0] + 0.587f * sp[x * 4 + 1] + 0.114f * sp[x * 4 + 2];
            dp[x * 4 + 0] = gray;
            dp[x * 4 + 1] = gray;
            dp[x * 4 + 2] = gray;
            dp[x * 4 + 3] = 1.0f;
        }
    }
    return dst;
}

// ---- gaussian_blur ----

Result<std::shared_ptr<img::Image>> gaussian_blur(const img::Image& image, f32 sigma) {
    if (sigma <= 0.0f) {
        return Status::invalid_argument("sigma must be positive", "cv");
    }

    auto gray_res = ensure_gray32f(image);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();
    i32 radius = static_cast<i32>(std::ceil(sigma * 3.0f));
    i32 ksize = radius * 2 + 1;

    // Build 1D Gaussian kernel
    std::vector<f32> kernel(ksize);
    f32 sum = 0.0f;
    for (i32 i = 0; i < ksize; ++i) {
        f32 d = static_cast<f32>(i - radius);
        kernel[i] = std::exp(-(d * d) / (2.0f * sigma * sigma));
        sum += kernel[i];
    }
    for (auto& k : kernel) k /= sum;

    // Horizontal pass
    auto tmp_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!tmp_res.ok()) return tmp_res.error();
    auto tmp = tmp_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 acc = 0.0f;
            for (i32 k = -radius; k <= radius; ++k) {
                acc += read_gray(*src, x + k, y) * kernel[k + radius];
            }
            write_pixel(*tmp, x, y, acc);
        }
    }

    // Vertical pass
    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 acc = 0.0f;
            for (i32 k = -radius; k <= radius; ++k) {
                acc += read_gray(*tmp, x, y + k) * kernel[k + radius];
            }
            write_pixel(*dst, x, y, acc);
        }
    }

    return dst;
}

// ---- sobel_x / sobel_y ----

Result<std::shared_ptr<img::Image>> sobel_x(const img::Image& image) {
    auto gray_res = ensure_gray32f(image);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    // Sobel X kernel: [-1 0 1; -2 0 2; -1 0 1]
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 gx = -1.0f * read_gray(*src, x - 1, y - 1) + 1.0f * read_gray(*src, x + 1, y - 1)
                   + -2.0f * read_gray(*src, x - 1, y)     + 2.0f * read_gray(*src, x + 1, y)
                   + -1.0f * read_gray(*src, x - 1, y + 1) + 1.0f * read_gray(*src, x + 1, y + 1);
            write_pixel(*dst, x, y, gx);
        }
    }
    return dst;
}

Result<std::shared_ptr<img::Image>> sobel_y(const img::Image& image) {
    auto gray_res = ensure_gray32f(image);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    // Sobel Y kernel: [-1 -2 -1; 0 0 0; 1 2 1]
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 gy = -1.0f * read_gray(*src, x - 1, y - 1) + -2.0f * read_gray(*src, x, y - 1) + -1.0f * read_gray(*src, x + 1, y - 1)
                   +  1.0f * read_gray(*src, x - 1, y + 1) +  2.0f * read_gray(*src, x, y + 1) +  1.0f * read_gray(*src, x + 1, y + 1);
            write_pixel(*dst, x, y, gy);
        }
    }
    return dst;
}

// ---- gradient_magnitude ----

Result<std::shared_ptr<img::Image>> gradient_magnitude(const img::Image& image) {
    auto gx_res = sobel_x(image);
    if (!gx_res.ok()) return gx_res.error();
    auto gy_res = sobel_y(image);
    if (!gy_res.ok()) return gy_res.error();

    auto gx = gx_res.value();
    auto gy = gy_res.value();
    i32 w = image.width();
    i32 h = image.height();

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        const f32* gxr = reinterpret_cast<const f32*>(gx->row(y));
        const f32* gyr = reinterpret_cast<const f32*>(gy->row(y));
        f32* dr = reinterpret_cast<f32*>(dst->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 vx = gxr[x * 4];
            f32 vy = gyr[x * 4];
            f32 mag = std::sqrt(vx * vx + vy * vy);
            dr[x * 4 + 0] = mag;
            dr[x * 4 + 1] = mag;
            dr[x * 4 + 2] = mag;
            dr[x * 4 + 3] = 1.0f;
        }
    }
    return dst;
}

// ---- detect_harris ----

Result<std::vector<Feature>> detect_harris(const img::Image& image, const FeatureParams& params) {
    auto gray_res = ensure_gray32f(image);
    if (!gray_res.ok()) return gray_res.error();
    auto gray = gray_res.value();

    i32 w = gray->width();
    i32 h = gray->height();

    // Compute gradients
    auto ix_res = sobel_x(*gray);
    if (!ix_res.ok()) return ix_res.error();
    auto iy_res = sobel_y(*gray);
    if (!iy_res.ok()) return iy_res.error();
    auto ix = ix_res.value();
    auto iy = iy_res.value();

    // Compute Ix^2, Iy^2, Ix*Iy images
    auto ixx_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    auto iyy_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    auto ixy_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!ixx_res.ok()) return ixx_res.error();
    if (!iyy_res.ok()) return iyy_res.error();
    if (!ixy_res.ok()) return ixy_res.error();
    auto ixx = ixx_res.value();
    auto iyy = iyy_res.value();
    auto ixy = ixy_res.value();

    for (i32 y = 0; y < h; ++y) {
        const f32* ixr = reinterpret_cast<const f32*>(ix->row(y));
        const f32* iyr = reinterpret_cast<const f32*>(iy->row(y));
        f32* xxr = reinterpret_cast<f32*>(ixx->row(y));
        f32* yyr = reinterpret_cast<f32*>(iyy->row(y));
        f32* xyr = reinterpret_cast<f32*>(ixy->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 gx = ixr[x * 4];
            f32 gy = iyr[x * 4];
            f32 xx = gx * gx, yy = gy * gy, xy = gx * gy;
            xxr[x * 4 + 0] = xx; xxr[x * 4 + 1] = xx; xxr[x * 4 + 2] = xx; xxr[x * 4 + 3] = 1.0f;
            yyr[x * 4 + 0] = yy; yyr[x * 4 + 1] = yy; yyr[x * 4 + 2] = yy; yyr[x * 4 + 3] = 1.0f;
            xyr[x * 4 + 0] = xy; xyr[x * 4 + 1] = xy; xyr[x * 4 + 2] = xy; xyr[x * 4 + 3] = 1.0f;
        }
    }

    // Gaussian blur each component
    f32 sigma = 1.5f;
    auto bxx_res = gaussian_blur(*ixx, sigma);
    if (!bxx_res.ok()) return bxx_res.error();
    auto byy_res = gaussian_blur(*iyy, sigma);
    if (!byy_res.ok()) return byy_res.error();
    auto bxy_res = gaussian_blur(*ixy, sigma);
    if (!bxy_res.ok()) return bxy_res.error();
    auto bxx = bxx_res.value();
    auto byy = byy_res.value();
    auto bxy = bxy_res.value();

    // Compute Harris response: R = det(M) - k * trace(M)^2
    constexpr f32 k = 0.04f;
    std::vector<f32> response(w * h);
    f32 max_response = 0.0f;

    for (i32 y = 0; y < h; ++y) {
        const f32* xxr = reinterpret_cast<const f32*>(bxx->row(y));
        const f32* yyr = reinterpret_cast<const f32*>(byy->row(y));
        const f32* xyr = reinterpret_cast<const f32*>(bxy->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 sxx = xxr[x * 4];
            f32 syy = yyr[x * 4];
            f32 sxy = xyr[x * 4];
            f32 det = sxx * syy - sxy * sxy;
            f32 trace = sxx + syy;
            f32 r = det - k * trace * trace;
            response[y * w + x] = r;
            if (r > max_response) max_response = r;
        }
    }

    // Threshold and non-maximum suppression
    f32 threshold = max_response * params.quality_level;
    i32 nms_radius = static_cast<i32>(params.min_distance / 2.0f);
    if (nms_radius < 1) nms_radius = 1;

    std::vector<Feature> features;
    for (i32 y = nms_radius; y < h - nms_radius; ++y) {
        for (i32 x = nms_radius; x < w - nms_radius; ++x) {
            f32 r = response[y * w + x];
            if (r < threshold) continue;

            // Non-maximum suppression
            bool is_max = true;
            for (i32 dy = -nms_radius; dy <= nms_radius && is_max; ++dy) {
                for (i32 dx = -nms_radius; dx <= nms_radius && is_max; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    if (response[(y + dy) * w + (x + dx)] > r) {
                        is_max = false;
                    }
                }
            }
            if (is_max) {
                Feature f;
                f.position = algo::Vec2(static_cast<f32>(x), static_cast<f32>(y));
                f.response = r;
                features.push_back(f);
            }
        }
    }

    // Sort by response (descending) and keep top N
    std::sort(features.begin(), features.end(),
              [](const Feature& a, const Feature& b) { return a.response > b.response; });

    if (static_cast<i32>(features.size()) > params.max_features) {
        features.resize(params.max_features);
    }

    return features;
}

// ---- detect_shi_tomasi ----

Result<std::vector<Feature>> detect_shi_tomasi(const img::Image& image, const FeatureParams& params) {
    auto gray_res = ensure_gray32f(image);
    if (!gray_res.ok()) return gray_res.error();
    auto gray = gray_res.value();

    i32 w = gray->width();
    i32 h = gray->height();

    auto ix_res = sobel_x(*gray);
    if (!ix_res.ok()) return ix_res.error();
    auto iy_res = sobel_y(*gray);
    if (!iy_res.ok()) return iy_res.error();
    auto ix = ix_res.value();
    auto iy = iy_res.value();

    // Compute Ix^2, Iy^2, Ix*Iy
    auto ixx_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    auto iyy_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    auto ixy_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!ixx_res.ok()) return ixx_res.error();
    if (!iyy_res.ok()) return iyy_res.error();
    if (!ixy_res.ok()) return ixy_res.error();
    auto ixx = ixx_res.value();
    auto iyy = iyy_res.value();
    auto ixy = ixy_res.value();

    for (i32 y = 0; y < h; ++y) {
        const f32* ixr = reinterpret_cast<const f32*>(ix->row(y));
        const f32* iyr = reinterpret_cast<const f32*>(iy->row(y));
        f32* xxr = reinterpret_cast<f32*>(ixx->row(y));
        f32* yyr = reinterpret_cast<f32*>(iyy->row(y));
        f32* xyr = reinterpret_cast<f32*>(ixy->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 gx = ixr[x * 4];
            f32 gy = iyr[x * 4];
            f32 xx = gx * gx, yy = gy * gy, xy = gx * gy;
            xxr[x * 4 + 0] = xx; xxr[x * 4 + 1] = xx; xxr[x * 4 + 2] = xx; xxr[x * 4 + 3] = 1.0f;
            yyr[x * 4 + 0] = yy; yyr[x * 4 + 1] = yy; yyr[x * 4 + 2] = yy; yyr[x * 4 + 3] = 1.0f;
            xyr[x * 4 + 0] = xy; xyr[x * 4 + 1] = xy; xyr[x * 4 + 2] = xy; xyr[x * 4 + 3] = 1.0f;
        }
    }

    f32 sigma = 1.5f;
    auto bxx_res = gaussian_blur(*ixx, sigma);
    if (!bxx_res.ok()) return bxx_res.error();
    auto byy_res = gaussian_blur(*iyy, sigma);
    if (!byy_res.ok()) return byy_res.error();
    auto bxy_res = gaussian_blur(*ixy, sigma);
    if (!bxy_res.ok()) return bxy_res.error();
    auto bxx = bxx_res.value();
    auto byy = byy_res.value();
    auto bxy = bxy_res.value();

    // Shi-Tomasi: min eigenvalue = 0.5 * (trace - sqrt(trace^2 - 4*det))
    std::vector<f32> response(w * h);
    f32 max_response = 0.0f;

    for (i32 y = 0; y < h; ++y) {
        const f32* xxr = reinterpret_cast<const f32*>(bxx->row(y));
        const f32* yyr = reinterpret_cast<const f32*>(byy->row(y));
        const f32* xyr = reinterpret_cast<const f32*>(bxy->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 sxx = xxr[x * 4];
            f32 syy = yyr[x * 4];
            f32 sxy = xyr[x * 4];
            f32 trace = sxx + syy;
            f32 det = sxx * syy - sxy * sxy;
            f32 disc = trace * trace - 4.0f * det;
            if (disc < 0.0f) disc = 0.0f;
            f32 min_eigen = 0.5f * (trace - std::sqrt(disc));
            response[y * w + x] = min_eigen;
            if (min_eigen > max_response) max_response = min_eigen;
        }
    }

    f32 threshold = max_response * params.quality_level;
    i32 nms_radius = static_cast<i32>(params.min_distance / 2.0f);
    if (nms_radius < 1) nms_radius = 1;

    std::vector<Feature> features;
    for (i32 y = nms_radius; y < h - nms_radius; ++y) {
        for (i32 x = nms_radius; x < w - nms_radius; ++x) {
            f32 r = response[y * w + x];
            if (r < threshold) continue;

            bool is_max = true;
            for (i32 dy = -nms_radius; dy <= nms_radius && is_max; ++dy) {
                for (i32 dx = -nms_radius; dx <= nms_radius && is_max; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    if (response[(y + dy) * w + (x + dx)] > r) {
                        is_max = false;
                    }
                }
            }
            if (is_max) {
                Feature f;
                f.position = algo::Vec2(static_cast<f32>(x), static_cast<f32>(y));
                f.response = r;
                features.push_back(f);
            }
        }
    }

    std::sort(features.begin(), features.end(),
              [](const Feature& a, const Feature& b) { return a.response > b.response; });

    if (static_cast<i32>(features.size()) > params.max_features) {
        features.resize(params.max_features);
    }

    return features;
}

} // namespace hola::cv
