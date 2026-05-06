#include "hola/cv/morphology.h"
#include "hola/cv/features.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <limits>

namespace hola::cv {

// ---- helpers ----

static f32 read_r(const img::Image& img, i32 x, i32 y) {
    const f32* row = reinterpret_cast<const f32*>(img.row(y));
    return row[x * 4];
}

static void write_rgba(img::Image& img, i32 x, i32 y, f32 v) {
    f32* row = reinterpret_cast<f32*>(img.row(y));
    row[x * 4 + 0] = v;
    row[x * 4 + 1] = v;
    row[x * 4 + 2] = v;
    row[x * 4 + 3] = 1.0f;
}

static Result<std::shared_ptr<img::Image>> ensure_gray(const img::Image& image) {
    if (image.format() == PixelFormat::RGBA32F) {
        return std::shared_ptr<img::Image>(image.clone());
    }
    auto conv = img::convert(image, PixelFormat::RGBA32F);
    if (!conv.ok()) return conv.error();
    return to_grayscale(*conv.value());
}

// ---- create_structuring_element ----

std::vector<u8> create_structuring_element(MorphShape shape, i32 size) {
    if (size < 1) size = 1;
    if (size % 2 == 0) ++size; // ensure odd
    std::vector<u8> elem(size * size, 0);
    i32 half = size / 2;

    switch (shape) {
        case MorphShape::Rect:
            std::fill(elem.begin(), elem.end(), 1);
            break;

        case MorphShape::Cross:
            for (i32 i = 0; i < size; ++i) {
                elem[half * size + i] = 1; // center row
                elem[i * size + half] = 1; // center column
            }
            break;

        case MorphShape::Ellipse: {
            f32 rx = static_cast<f32>(half);
            f32 ry = static_cast<f32>(half);
            for (i32 y = 0; y < size; ++y) {
                for (i32 x = 0; x < size; ++x) {
                    f32 dx = static_cast<f32>(x - half) / rx;
                    f32 dy = static_cast<f32>(y - half) / ry;
                    if (dx * dx + dy * dy <= 1.0f) {
                        elem[y * size + x] = 1;
                    }
                }
            }
            break;
        }
    }
    return elem;
}

// ---- erode ----

Result<std::shared_ptr<img::Image>> erode(
    const img::Image& src, i32 kernel_size, MorphShape shape)
{
    auto gray_res = ensure_gray(src);
    if (!gray_res.ok()) return gray_res.error();
    auto input = gray_res.value();

    i32 w = input->width();
    i32 h = input->height();
    if (kernel_size < 1) kernel_size = 1;
    if (kernel_size % 2 == 0) ++kernel_size;
    i32 half = kernel_size / 2;

    auto elem = create_structuring_element(shape, kernel_size);

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 min_val = std::numeric_limits<f32>::max();
            for (i32 ky = -half; ky <= half; ++ky) {
                for (i32 kx = -half; kx <= half; ++kx) {
                    if (elem[(ky + half) * kernel_size + (kx + half)] == 0) continue;
                    i32 sx = std::clamp(x + kx, 0, w - 1);
                    i32 sy = std::clamp(y + ky, 0, h - 1);
                    f32 v = read_r(*input, sx, sy);
                    if (v < min_val) min_val = v;
                }
            }
            write_rgba(*dst, x, y, min_val);
        }
    }
    return dst;
}

// ---- dilate ----

Result<std::shared_ptr<img::Image>> dilate(
    const img::Image& src, i32 kernel_size, MorphShape shape)
{
    auto gray_res = ensure_gray(src);
    if (!gray_res.ok()) return gray_res.error();
    auto input = gray_res.value();

    i32 w = input->width();
    i32 h = input->height();
    if (kernel_size < 1) kernel_size = 1;
    if (kernel_size % 2 == 0) ++kernel_size;
    i32 half = kernel_size / 2;

    auto elem = create_structuring_element(shape, kernel_size);

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 max_val = std::numeric_limits<f32>::lowest();
            for (i32 ky = -half; ky <= half; ++ky) {
                for (i32 kx = -half; kx <= half; ++kx) {
                    if (elem[(ky + half) * kernel_size + (kx + half)] == 0) continue;
                    i32 sx = std::clamp(x + kx, 0, w - 1);
                    i32 sy = std::clamp(y + ky, 0, h - 1);
                    f32 v = read_r(*input, sx, sy);
                    if (v > max_val) max_val = v;
                }
            }
            write_rgba(*dst, x, y, max_val);
        }
    }
    return dst;
}

// ---- morph_open: erode then dilate ----

Result<std::shared_ptr<img::Image>> morph_open(const img::Image& src, i32 kernel_size) {
    auto eroded = erode(src, kernel_size);
    if (!eroded.ok()) return eroded.error();
    return dilate(*eroded.value(), kernel_size);
}

// ---- morph_close: dilate then erode ----

Result<std::shared_ptr<img::Image>> morph_close(const img::Image& src, i32 kernel_size) {
    auto dilated = dilate(src, kernel_size);
    if (!dilated.ok()) return dilated.error();
    return erode(*dilated.value(), kernel_size);
}

// ---- morph_gradient: dilate - erode ----

Result<std::shared_ptr<img::Image>> morph_gradient(const img::Image& src, i32 kernel_size) {
    auto dilated_res = dilate(src, kernel_size);
    if (!dilated_res.ok()) return dilated_res.error();
    auto eroded_res = erode(src, kernel_size);
    if (!eroded_res.ok()) return eroded_res.error();

    auto d = dilated_res.value();
    auto e = eroded_res.value();
    i32 w = d->width();
    i32 h = d->height();

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = read_r(*d, x, y) - read_r(*e, x, y);
            write_rgba(*dst, x, y, std::max(0.0f, v));
        }
    }
    return dst;
}

// ---- top_hat: src - open ----

Result<std::shared_ptr<img::Image>> top_hat(const img::Image& src, i32 kernel_size) {
    auto opened_res = morph_open(src, kernel_size);
    if (!opened_res.ok()) return opened_res.error();

    auto gray_res = ensure_gray(src);
    if (!gray_res.ok()) return gray_res.error();
    auto input = gray_res.value();
    auto opened = opened_res.value();

    i32 w = input->width();
    i32 h = input->height();

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = read_r(*input, x, y) - read_r(*opened, x, y);
            write_rgba(*dst, x, y, std::max(0.0f, v));
        }
    }
    return dst;
}

// ---- black_hat: close - src ----

Result<std::shared_ptr<img::Image>> black_hat(const img::Image& src, i32 kernel_size) {
    auto closed_res = morph_close(src, kernel_size);
    if (!closed_res.ok()) return closed_res.error();

    auto gray_res = ensure_gray(src);
    if (!gray_res.ok()) return gray_res.error();
    auto input = gray_res.value();
    auto closed = closed_res.value();

    i32 w = input->width();
    i32 h = input->height();

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = read_r(*closed, x, y) - read_r(*input, x, y);
            write_rgba(*dst, x, y, std::max(0.0f, v));
        }
    }
    return dst;
}

// ---- distance_transform (two-pass) ----

Result<std::shared_ptr<img::Image>> distance_transform(const img::Image& binary) {
    auto gray_res = ensure_gray(binary);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();

    constexpr f32 INF = 1e30f;
    std::vector<f32> dist(w * h, 0.0f);

    // Initialize: 0 for zero pixels, INF for non-zero pixels
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = read_r(*src, x, y);
            dist[y * w + x] = (v < 0.5f) ? 0.0f : INF;
        }
    }

    // Forward pass (top-left to bottom-right)
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32& d = dist[y * w + x];
            if (x > 0) d = std::min(d, dist[y * w + (x - 1)] + 1.0f);
            if (y > 0) d = std::min(d, dist[(y - 1) * w + x] + 1.0f);
            if (x > 0 && y > 0) d = std::min(d, dist[(y - 1) * w + (x - 1)] + 1.414f);
            if (x < w - 1 && y > 0) d = std::min(d, dist[(y - 1) * w + (x + 1)] + 1.414f);
        }
    }

    // Backward pass (bottom-right to top-left)
    for (i32 y = h - 1; y >= 0; --y) {
        for (i32 x = w - 1; x >= 0; --x) {
            f32& d = dist[y * w + x];
            if (x < w - 1) d = std::min(d, dist[y * w + (x + 1)] + 1.0f);
            if (y < h - 1) d = std::min(d, dist[(y + 1) * w + x] + 1.0f);
            if (x < w - 1 && y < h - 1) d = std::min(d, dist[(y + 1) * w + (x + 1)] + 1.414f);
            if (x > 0 && y < h - 1) d = std::min(d, dist[(y + 1) * w + (x - 1)] + 1.414f);
        }
    }

    // Write output
    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            write_rgba(*dst, x, y, dist[y * w + x]);
        }
    }
    return dst;
}

} // namespace hola::cv
