#include "hola/img/resize.h"
#include "hola/img/convert.h"
#include "hola/img/sampling.h"
#include "hola/algo/math_utils.h"
#include "hola/algo/special_functions.h"
#include <cmath>
#include <vector>

namespace hola::img {

// Mitchell-Netravali filter (B=1/3, C=1/3)
static f32 mitchell(f32 x) {
    return static_cast<f32>(algo::mitchell_netravali(static_cast<f64>(x)));
}

static f32 lanczos3(f32 x) {
    return static_cast<f32>(algo::lanczos_kernel(static_cast<f64>(x), 3));
}

// Temporary float image for intermediate results (4 channels RGBA)
struct FloatImage {
    i32 w, h;
    std::vector<f32> pixels; // w * h * 4

    FloatImage(i32 w, i32 h) : w(w), h(h), pixels(static_cast<size_t>(w) * h * 4, 0.0f) {}

    f32* row(i32 y) { return pixels.data() + static_cast<size_t>(y) * w * 4; }
    const f32* row(i32 y) const { return pixels.data() + static_cast<size_t>(y) * w * 4; }

    void sample(f32 x, f32 y, f32& r, f32& g, f32& b, f32& a) const {
        i32 ix = algo::clamp(static_cast<i32>(x), 0, w - 1);
        i32 iy = algo::clamp(static_cast<i32>(y), 0, h - 1);
        const f32* p = row(iy) + ix * 4;
        r = p[0]; g = p[1]; b = p[2]; a = p[3];
    }
};

static FloatImage to_float_image(const Image& src) {
    FloatImage fi(src.width(), src.height());
    const auto& info = src.format_info();
    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < src.height(); ++y) {
        const u8* sp = src.row(y);
        f32* dp = fi.row(y);
        for (i32 x = 0; x < src.width(); ++x) {
            unpack_pixel(sp + x * bpp, src.format(), dp[0], dp[1], dp[2], dp[3]);
            dp += 4;
        }
    }
    return fi;
}

static std::shared_ptr<Image> from_float_image(const FloatImage& fi, PixelFormat fmt) {
    auto result = Image::create(fi.w, fi.h, fmt);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    const auto& info = get_format_info(fmt);
    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        u8* dp = img->row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            pack_pixel(sp[0], sp[1], sp[2], sp[3], fmt, dp + x * bpp);
            sp += 4;
        }
    }
    return img;
}

static Result<std::shared_ptr<Image>> resize_nearest(const Image& src, i32 dw, i32 dh) {
    FloatImage fi = to_float_image(src);
    FloatImage out(dw, dh);
    f32 sx = static_cast<f32>(src.width()) / dw;
    f32 sy = static_cast<f32>(src.height()) / dh;

    for (i32 y = 0; y < dh; ++y) {
        f32* dp = out.row(y);
        i32 src_y = algo::clamp(static_cast<i32>(std::floor((y + 0.5f) * sy)), 0, src.height() - 1);
        const f32* sp_row = fi.row(src_y);
        for (i32 x = 0; x < dw; ++x) {
            i32 src_x = algo::clamp(static_cast<i32>(std::floor((x + 0.5f) * sx)), 0, src.width() - 1);
            const f32* sp = sp_row + src_x * 4;
            dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2]; dp[3] = sp[3];
            dp += 4;
        }
    }
    auto img = from_float_image(out, src.format());
    if (!img) return Status::internal("Failed to create resized image", "img");
    return img;
}

static Result<std::shared_ptr<Image>> resize_bilinear(const Image& src, i32 dw, i32 dh) {
    FloatImage fi = to_float_image(src);
    FloatImage out(dw, dh);
    f32 sx = static_cast<f32>(src.width()) / dw;
    f32 sy = static_cast<f32>(src.height()) / dh;
    i32 sw = src.width();
    i32 sh = src.height();

    for (i32 y = 0; y < dh; ++y) {
        f32 fy = (y + 0.5f) * sy - 0.5f;
        f32* dp = out.row(y);

        for (i32 x = 0; x < dw; ++x) {
            f32 fx = (x + 0.5f) * sx - 0.5f;
            sample_bilinear(fi.pixels.data(), fi.w, fi.h, fx, fy, dp);
            dp += 4;
        }
    }
    auto img = from_float_image(out, src.format());
    if (!img) return Status::internal("Failed to create resized image", "img");
    return img;
}

// Separable 2-pass filter for Bicubic and Lanczos
using FilterFunc = f32(*)(f32);

static Result<std::shared_ptr<Image>> resize_separable(const Image& src, i32 dw, i32 dh, FilterFunc filter, i32 radius) {
    FloatImage fi = to_float_image(src);
    i32 sw = src.width();
    i32 sh = src.height();

    // Pass 1: horizontal resize (sw,sh) -> (dw,sh)
    FloatImage tmp(dw, sh);
    f32 sx = static_cast<f32>(sw) / dw;
    for (i32 y = 0; y < sh; ++y) {
        const f32* sp = fi.row(y);
        f32* dp = tmp.row(y);
        for (i32 x = 0; x < dw; ++x) {
            f32 center = (x + 0.5f) * sx - 0.5f;
            i32 start = static_cast<i32>(std::ceil(center - radius));
            i32 end = static_cast<i32>(std::floor(center + radius));
            f32 sum[4] = {0, 0, 0, 0};
            f32 wsum = 0.0f;
            for (i32 i = start; i <= end; ++i) {
                i32 ci = algo::clamp(i, 0, sw - 1);
                f32 w = filter(center - i);
                for (i32 c = 0; c < 4; ++c)
                    sum[c] += sp[ci * 4 + c] * w;
                wsum += w;
            }
            if (wsum > 0.0f) {
                f32 inv = 1.0f / wsum;
                for (i32 c = 0; c < 4; ++c) dp[c] = sum[c] * inv;
            }
            dp += 4;
        }
    }

    // Pass 2: vertical resize (dw,sh) -> (dw,dh)
    FloatImage out(dw, dh);
    f32 sy = static_cast<f32>(sh) / dh;
    for (i32 y = 0; y < dh; ++y) {
        f32 center = (y + 0.5f) * sy - 0.5f;
        i32 start = static_cast<i32>(std::ceil(center - radius));
        i32 end = static_cast<i32>(std::floor(center + radius));
        f32* dp = out.row(y);
        for (i32 x = 0; x < dw; ++x) {
            f32 sum[4] = {0, 0, 0, 0};
            f32 wsum = 0.0f;
            for (i32 i = start; i <= end; ++i) {
                i32 ci = algo::clamp(i, 0, sh - 1);
                const f32* sp = tmp.row(ci) + x * 4;
                f32 w = filter(center - i);
                for (i32 c = 0; c < 4; ++c)
                    sum[c] += sp[c] * w;
                wsum += w;
            }
            if (wsum > 0.0f) {
                f32 inv = 1.0f / wsum;
                for (i32 c = 0; c < 4; ++c) dp[c] = sum[c] * inv;
            }
            dp += 4;
        }
    }

    auto img = from_float_image(out, src.format());
    if (!img) return Status::internal("Failed to create resized image", "img");
    return img;
}

Result<std::shared_ptr<Image>> resize(const Image& src, const ResizeParams& params) {
    if (params.dst_width <= 0 || params.dst_height <= 0)
        return Status::invalid_argument("Destination dimensions must be positive", "img");

    switch (params.filter) {
    case FilterMode::Nearest:
        return resize_nearest(src, params.dst_width, params.dst_height);
    case FilterMode::Bilinear:
        return resize_bilinear(src, params.dst_width, params.dst_height);
    case FilterMode::Bicubic:
        return resize_separable(src, params.dst_width, params.dst_height, mitchell, 2);
    case FilterMode::Lanczos3:
        return resize_separable(src, params.dst_width, params.dst_height, lanczos3, 3);
    }
    return Status::invalid_argument("Unknown filter mode", "img");
}

} // namespace hola::img
