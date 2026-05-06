#include "hola/img/filter.h"
#include "hola/img/convert.h"
#include "hola/img/sampling.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace hola::img {

// ---- Kernel factory methods ----

Kernel Kernel::gaussian(i32 radius, f32 sigma) {
    Kernel k;
    k.width = radius * 2 + 1;
    k.height = radius * 2 + 1;
    k.data.resize(static_cast<size_t>(k.width) * k.height);
    f32 sum = 0.0f;
    f32 s2 = 2.0f * sigma * sigma;
    for (i32 y = -radius; y <= radius; ++y) {
        for (i32 x = -radius; x <= radius; ++x) {
            f32 v = std::exp(-(x * x + y * y) / s2);
            k.data[static_cast<size_t>((y + radius) * k.width + (x + radius))] = v;
            sum += v;
        }
    }
    k.divisor = sum;
    k.bias = 0.0f;
    return k;
}

Kernel Kernel::box(i32 radius) {
    Kernel k;
    k.width = radius * 2 + 1;
    k.height = radius * 2 + 1;
    i32 n = k.width * k.height;
    k.data.assign(static_cast<size_t>(n), 1.0f);
    k.divisor = static_cast<f32>(n);
    k.bias = 0.0f;
    return k;
}

Kernel Kernel::sharpen() {
    Kernel k;
    k.width = 3; k.height = 3;
    k.data = {
         0, -1,  0,
        -1,  5, -1,
         0, -1,  0
    };
    k.divisor = 1.0f;
    k.bias = 0.0f;
    return k;
}

Kernel Kernel::edge_detect() {
    Kernel k;
    k.width = 3; k.height = 3;
    k.data = {
        -1, -1, -1,
        -1,  8, -1,
        -1, -1, -1
    };
    k.divisor = 1.0f;
    k.bias = 0.0f;
    return k;
}

Kernel Kernel::emboss() {
    Kernel k;
    k.width = 3; k.height = 3;
    k.data = {
        -2, -1, 0,
        -1,  1, 1,
         0,  1, 2
    };
    k.divisor = 1.0f;
    k.bias = 0.5f;
    return k;
}

Kernel Kernel::unsharp_mask(i32 radius, f32 sigma, f32 amount) {
    Kernel g = gaussian(radius, sigma);
    Kernel k;
    k.width = g.width;
    k.height = g.height;
    k.data.resize(g.data.size());
    i32 center = radius * k.width + radius;
    f32 div = g.divisor;
    for (size_t i = 0; i < g.data.size(); ++i) {
        f32 gv = g.data[i] / div;
        f32 identity = (static_cast<i32>(i) == center) ? 1.0f : 0.0f;
        k.data[i] = identity + amount * (identity - gv);
    }
    k.divisor = 1.0f;
    k.bias = 0.0f;
    return k;
}

// ---- Internal float image helpers ----

struct FloatImg {
    i32 w, h;
    std::vector<f32> px; // w*h*4 (RGBA)

    FloatImg(i32 w, i32 h) : w(w), h(h), px(static_cast<size_t>(w) * h * 4, 0.0f) {}
    f32* row(i32 y) { return px.data() + static_cast<size_t>(y) * w * 4; }
    const f32* row(i32 y) const { return px.data() + static_cast<size_t>(y) * w * 4; }

    f32 sample_clamped(i32 x, i32 y, i32 c) const {
        x = algo::clamp(x, 0, w - 1);
        y = algo::clamp(y, 0, h - 1);
        return row(y)[x * 4 + c];
    }
};

static FloatImg to_float(const Image& src) {
    FloatImg fi(src.width(), src.height());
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

static std::shared_ptr<Image> from_float(const FloatImg& fi, PixelFormat fmt) {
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

// ---- convolve ----

Result<std::shared_ptr<Image>> convolve(const Image& src, const Kernel& kernel) {
    if (kernel.width <= 0 || kernel.height <= 0)
        return Status::invalid_argument("Kernel dimensions must be positive", "img");
    if (static_cast<i32>(kernel.data.size()) != kernel.width * kernel.height)
        return Status::invalid_argument("Kernel data size mismatch", "img");

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);
    i32 kw2 = kernel.width / 2;
    i32 kh2 = kernel.height / 2;
    f32 div = (kernel.divisor != 0.0f) ? kernel.divisor : 1.0f;

    for (i32 y = 0; y < fi.h; ++y) {
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            f32 sum[4] = {0, 0, 0, 0};
            for (i32 ky = 0; ky < kernel.height; ++ky) {
                for (i32 kx = 0; kx < kernel.width; ++kx) {
                    f32 kv = kernel.data[static_cast<size_t>(ky * kernel.width + kx)];
                    i32 sx = x + kx - kw2;
                    i32 sy = y + ky - kh2;
                    for (i32 c = 0; c < 4; ++c)
                        sum[c] += fi.sample_clamped(sx, sy, c) * kv;
                }
            }
            for (i32 c = 0; c < 4; ++c)
                dp[c] = sum[c] / div + kernel.bias;
            dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create convolved image", "img");
    return img;
}

// ---- gaussian_blur (separable) ----

static std::vector<f32> make_gaussian_1d(i32 radius, f32 sigma) {
    std::vector<f32> k(static_cast<size_t>(radius * 2 + 1));
    f32 s2 = 2.0f * sigma * sigma;
    f32 sum = 0.0f;
    for (i32 i = -radius; i <= radius; ++i) {
        f32 v = std::exp(-(i * i) / s2);
        k[static_cast<size_t>(i + radius)] = v;
        sum += v;
    }
    for (auto& v : k) v /= sum;
    return k;
}

std::vector<f32> gaussian_kernel_1d(f32 sigma) {
    if (sigma < 0.1f) {
        return {1.0f};
    }

    i32 radius = std::max(1, static_cast<i32>(std::ceil(sigma * 3.0f)));
    return make_gaussian_1d(radius, sigma);
}

static void gaussian_blur_horizontal(const FloatImg& src,
                                     FloatImg& dst,
                                     const std::vector<f32>& kernel,
                                     i32 radius) {
    for (i32 y = 0; y < src.h; ++y) {
        f32* dp = dst.row(y);
        for (i32 x = 0; x < src.w; ++x) {
            f32 sum[4] = {0, 0, 0, 0};
            for (i32 i = -radius; i <= radius; ++i) {
                f32 w = kernel[static_cast<size_t>(i + radius)];
                for (i32 c = 0; c < 4; ++c)
                    sum[c] += src.sample_clamped(x + i, y, c) * w;
            }
            for (i32 c = 0; c < 4; ++c) dp[c] = sum[c];
            dp += 4;
        }
    }
}

static void gaussian_blur_vertical(const FloatImg& src,
                                   FloatImg& dst,
                                   const std::vector<f32>& kernel,
                                   i32 radius) {
    for (i32 y = 0; y < src.h; ++y) {
        f32* dp = dst.row(y);
        for (i32 x = 0; x < src.w; ++x) {
            f32 sum[4] = {0, 0, 0, 0};
            for (i32 i = -radius; i <= radius; ++i) {
                f32 w = kernel[static_cast<size_t>(i + radius)];
                for (i32 c = 0; c < 4; ++c)
                    sum[c] += src.sample_clamped(x, y + i, c) * w;
            }
            for (i32 c = 0; c < 4; ++c) dp[c] = sum[c];
            dp += 4;
        }
    }
}

Result<std::shared_ptr<Image>> gaussian_blur(const Image& src, f32 sigma) {
    return gaussian_blur(src, sigma, sigma);
}

Result<std::shared_ptr<Image>> gaussian_blur(const Image& src, f32 sigma_x, f32 sigma_y) {
    if (sigma_x <= 0.0f && sigma_y <= 0.0f)
        return Status::invalid_argument("At least one sigma must be positive", "img");

    FloatImg fi = to_float(src);
    FloatImg tmp(fi.w, fi.h);
    FloatImg out(fi.w, fi.h);

    const FloatImg* current = &fi;
    FloatImg* next = &tmp;

    if (sigma_x > 0.0f) {
        auto kernel_x = gaussian_kernel_1d(sigma_x);
        i32 radius_x = static_cast<i32>(kernel_x.size()) / 2;
        gaussian_blur_horizontal(*current, *next, kernel_x, radius_x);
        current = next;
        next = &out;
    }

    if (sigma_y > 0.0f) {
        auto kernel_y = gaussian_kernel_1d(sigma_y);
        i32 radius_y = static_cast<i32>(kernel_y.size()) / 2;
        gaussian_blur_vertical(*current, *next, kernel_y, radius_y);
        current = next;
    }

    auto img = from_float(*current, src.format());
    if (!img) return Status::internal("Failed to create blurred image", "img");
    return img;
}

// ---- box_blur (separable, running sum) ----

static void copy_float_image(const FloatImg& src, FloatImg& dst) {
    dst.px = src.px;
}

static void box_blur_horizontal(const FloatImg& src, FloatImg& dst, i32 radius) {
    i32 w = src.w;
    i32 d = radius * 2 + 1;
    f32 inv_d = 1.0f / static_cast<f32>(d);

    for (i32 y = 0; y < src.h; ++y) {
        for (i32 c = 0; c < 4; ++c) {
            f32 sum = 0.0f;
            for (i32 i = -radius; i <= radius; ++i)
                sum += src.sample_clamped(i, y, c);
            dst.row(y)[c] = sum * inv_d;
            for (i32 x = 1; x < w; ++x) {
                sum += src.sample_clamped(x + radius, y, c);
                sum -= src.sample_clamped(x - radius - 1, y, c);
                dst.row(y)[x * 4 + c] = sum * inv_d;
            }
        }
    }
}

static void box_blur_vertical(const FloatImg& src, FloatImg& dst, i32 radius) {
    i32 h = src.h;
    i32 d = radius * 2 + 1;
    f32 inv_d = 1.0f / static_cast<f32>(d);

    for (i32 x = 0; x < src.w; ++x) {
        for (i32 c = 0; c < 4; ++c) {
            f32 sum = 0.0f;
            for (i32 i = -radius; i <= radius; ++i)
                sum += src.sample_clamped(x, i, c);
            dst.row(0)[x * 4 + c] = sum * inv_d;
            for (i32 y = 1; y < h; ++y) {
                sum += src.sample_clamped(x, y + radius, c);
                sum -= src.sample_clamped(x, y - radius - 1, c);
                dst.row(y)[x * 4 + c] = sum * inv_d;
            }
        }
    }
}

Result<std::shared_ptr<Image>> box_blur(const Image& src, i32 radius) {
    return box_blur(src, radius, radius, 1);
}

Result<std::shared_ptr<Image>> box_blur(const Image& src, i32 radius_x, i32 radius_y, i32 iterations) {
    if (radius_x <= 0 && radius_y <= 0)
        return Status::invalid_argument("At least one radius must be positive", "img");
    if (iterations <= 0)
        return Status::invalid_argument("Iterations must be positive", "img");

    FloatImg fi = to_float(src);
    FloatImg tmp(fi.w, fi.h);
    FloatImg out(fi.w, fi.h);

    const FloatImg* current = &fi;
    FloatImg* next = &tmp;

    for (i32 iter = 0; iter < iterations; ++iter) {
        if (radius_x > 0) {
            box_blur_horizontal(*current, *next, radius_x);
        } else {
            copy_float_image(*current, *next);
        }
        current = next;
        next = (next == &tmp) ? &out : &tmp;

        if (radius_y > 0) {
            box_blur_vertical(*current, *next, radius_y);
        } else {
            copy_float_image(*current, *next);
        }
        current = next;
        next = (next == &tmp) ? &out : &tmp;
    }

    auto img = from_float(*current, src.format());
    if (!img) return Status::internal("Failed to create box-blurred image", "img");
    return img;
}

// ---- sharpen: identity + amount*(identity - blur) ----

Result<std::shared_ptr<Image>> sharpen(const Image& src, f32 amount) {
    FloatImg fi = to_float(src);

    // Simple 3x3 blur for the base
    FloatImg blurred(fi.w, fi.h);
    for (i32 y = 0; y < fi.h; ++y) {
        f32* dp = blurred.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            for (i32 c = 0; c < 4; ++c) {
                f32 sum = 0.0f;
                for (i32 dy = -1; dy <= 1; ++dy)
                    for (i32 dx = -1; dx <= 1; ++dx)
                        sum += fi.sample_clamped(x + dx, y + dy, c);
                dp[c] = sum / 9.0f;
            }
            dp += 4;
        }
    }

    FloatImg out(fi.w, fi.h);
    for (i32 y = 0; y < fi.h; ++y) {
        const f32* sp = fi.row(y);
        const f32* bp = blurred.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            for (i32 c = 0; c < 4; ++c)
                dp[c] = sp[c] + amount * (sp[c] - bp[c]);
            sp += 4; bp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create sharpened image", "img");
    return img;
}

// ---- unsharp_mask ----

Result<std::shared_ptr<Image>> unsharp_mask(const Image& src, f32 sigma, f32 amount, f32 threshold) {
    if (sigma <= 0.0f)
        return Status::invalid_argument("Sigma must be positive", "img");

    // Get gaussian-blurred version
    auto blur_result = gaussian_blur(src, sigma);
    if (!blur_result.ok()) return blur_result.error();

    FloatImg orig = to_float(src);
    FloatImg blur = to_float(*blur_result.value());
    FloatImg out(orig.w, orig.h);

    for (i32 y = 0; y < orig.h; ++y) {
        const f32* op = orig.row(y);
        const f32* bp = blur.row(y);
        f32* dp = out.row(y);
        for (i32 x = 0; x < orig.w; ++x) {
            for (i32 c = 0; c < 3; ++c) {
                f32 diff = op[c] - bp[c];
                if (std::fabs(diff) >= threshold)
                    dp[c] = op[c] + amount * diff;
                else
                    dp[c] = op[c];
            }
            dp[3] = op[3]; // preserve alpha
            op += 4; bp += 4; dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create unsharp-masked image", "img");
    return img;
}

// ---- motion_blur ----

Result<std::shared_ptr<Image>> motion_blur(const Image& src, f32 angle_deg, i32 distance) {
    if (distance <= 0)
        return Status::invalid_argument("Distance must be positive", "img");

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    f32 rad = algo::deg_to_rad_f(angle_deg);
    f32 dx = std::cos(rad);
    f32 dy = std::sin(rad);
    f32 inv_dist = 1.0f / static_cast<f32>(distance);

    for (i32 y = 0; y < fi.h; ++y) {
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            f32 sum[4] = {0, 0, 0, 0};
            for (i32 i = 0; i < distance; ++i) {
                f32 t = static_cast<f32>(i) - static_cast<f32>(distance - 1) * 0.5f;
                i32 sx = static_cast<i32>(std::round(x + t * dx));
                i32 sy = static_cast<i32>(std::round(y + t * dy));
                for (i32 c = 0; c < 4; ++c)
                    sum[c] += fi.sample_clamped(sx, sy, c);
            }
            for (i32 c = 0; c < 4; ++c)
                dp[c] = sum[c] * inv_dist;
            dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create motion-blurred image", "img");
    return img;
}

// ---- radial_blur ----

Result<std::shared_ptr<Image>> radial_blur(const Image& src,
                                           f32 center_x,
                                           f32 center_y,
                                           f32 strength) {
    if (center_x < 0.0f || center_x > 1.0f || center_y < 0.0f || center_y > 1.0f) {
        return Status::invalid_argument("Radial blur center must be normalized to [0, 1]", "img");
    }
    if (strength <= 0.0f) {
        return Status::invalid_argument("Radial blur strength must be positive", "img");
    }

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    const f32 cx = center_x * static_cast<f32>(fi.w - 1);
    const f32 cy = center_y * static_cast<f32>(fi.h - 1);
    const i32 samples =
        std::clamp(static_cast<i32>(std::ceil(strength * 0.6f + 3.0f)), 3, 128);
    const f32 inv_samples = 1.0f / static_cast<f32>(samples);
    const f32 blur_factor = strength * 0.001f;

    for (i32 y = 0; y < fi.h; ++y) {
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            const f32 px = static_cast<f32>(x);
            const f32 py = static_cast<f32>(y);
            const f32 dir_x = px - cx;
            const f32 dir_y = py - cy;

            f32 sum[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            for (i32 s = 0; s < samples; ++s) {
                const f32 t =
                    (static_cast<f32>(s) / static_cast<f32>(samples - 1) - 0.5f) * 2.0f;
                const f32 offset = t * blur_factor;

                f32 sample[4];
                sample_bilinear(fi.px.data(),
                                fi.w,
                                fi.h,
                                px + dir_x * offset,
                                py + dir_y * offset,
                                sample);
                for (i32 c = 0; c < 4; ++c) {
                    sum[c] += sample[c];
                }
            }

            for (i32 c = 0; c < 4; ++c) {
                dp[c] = sum[c] * inv_samples;
            }
            dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create radial-blurred image", "img");
    return img;
}

// ---- bilateral_filter ----

Result<std::shared_ptr<Image>> bilateral_filter(const Image& src,
                                                f32 spatial_sigma,
                                                f32 range_sigma) {
    if (spatial_sigma <= 0.0f) {
        return Status::invalid_argument("Spatial sigma must be positive", "img");
    }
    if (range_sigma <= 0.0f) {
        return Status::invalid_argument("Range sigma must be positive", "img");
    }

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);

    const i32 radius = std::min(50, std::max(1, static_cast<i32>(std::ceil(spatial_sigma * 3.0f))));
    const i32 table_size = radius + 1;
    const f32 spatial_inv_2sigma2 = -1.0f / (2.0f * spatial_sigma * spatial_sigma);
    const f32 range_inv_2sigma2 = -1.0f / (2.0f * range_sigma * range_sigma);

    std::vector<f32> spatial_table(static_cast<size_t>(table_size) * table_size, 0.0f);
    for (i32 dy = 0; dy < table_size; ++dy) {
        for (i32 dx = 0; dx < table_size; ++dx) {
            const f32 dist2 = static_cast<f32>(dx * dx + dy * dy);
            spatial_table[static_cast<size_t>(dy * table_size + dx)] =
                std::exp(dist2 * spatial_inv_2sigma2);
        }
    }

    for (i32 y = 0; y < fi.h; ++y) {
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            const f32* center = fi.row(y) + static_cast<size_t>(x) * 4;

            f32 sum[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            f32 weight_sum = 0.0f;

            const i32 y_start = std::max(0, y - radius);
            const i32 y_end = std::min(fi.h - 1, y + radius);
            const i32 x_start = std::max(0, x - radius);
            const i32 x_end = std::min(fi.w - 1, x + radius);

            for (i32 ny = y_start; ny <= y_end; ++ny) {
                const i32 dy = std::abs(ny - y);
                const f32* np = fi.row(ny) + static_cast<size_t>(x_start) * 4;
                for (i32 nx = x_start; nx <= x_end; ++nx) {
                    const i32 dx = std::abs(nx - x);
                    const f32 spatial_weight =
                        spatial_table[static_cast<size_t>(dy * table_size + dx)];

                    const f32 dr = np[0] - center[0];
                    const f32 dg = np[1] - center[1];
                    const f32 db = np[2] - center[2];
                    const f32 color_dist2 = dr * dr + dg * dg + db * db;
                    const f32 range_weight = std::exp(color_dist2 * range_inv_2sigma2);
                    const f32 weight = spatial_weight * range_weight;

                    weight_sum += weight;
                    for (i32 c = 0; c < 4; ++c) {
                        sum[c] += np[c] * weight;
                    }
                    np += 4;
                }
            }

            if (weight_sum > 0.0f) {
                const f32 inv_weight = 1.0f / weight_sum;
                for (i32 c = 0; c < 4; ++c) {
                    dp[c] = sum[c] * inv_weight;
                }
            } else {
                for (i32 c = 0; c < 4; ++c) {
                    dp[c] = center[c];
                }
            }
            dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create bilateral-filtered image", "img");
    return img;
}

// ---- median_filter ----

Result<std::shared_ptr<Image>> median_filter(const Image& src, i32 radius) {
    if (radius <= 0)
        return Status::invalid_argument("Radius must be positive", "img");

    FloatImg fi = to_float(src);
    FloatImg out(fi.w, fi.h);
    i32 d = radius * 2 + 1;
    i32 n = d * d;
    std::vector<f32> buf(static_cast<size_t>(n));

    for (i32 y = 0; y < fi.h; ++y) {
        f32* dp = out.row(y);
        for (i32 x = 0; x < fi.w; ++x) {
            for (i32 c = 0; c < 4; ++c) {
                i32 idx = 0;
                for (i32 ky = -radius; ky <= radius; ++ky)
                    for (i32 kx = -radius; kx <= radius; ++kx)
                        buf[static_cast<size_t>(idx++)] = fi.sample_clamped(x + kx, y + ky, c);
                std::sort(buf.begin(), buf.begin() + n);
                dp[c] = buf[static_cast<size_t>(n / 2)];
            }
            dp += 4;
        }
    }

    auto img = from_float(out, src.format());
    if (!img) return Status::internal("Failed to create median-filtered image", "img");
    return img;
}

} // namespace hola::img
