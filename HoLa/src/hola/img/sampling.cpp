#include "hola/img/sampling.h"

#include "hola/algo/interpolation.h"
#include "hola/img/convert.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace hola::img {

namespace {

constexpr i32 kRgbaChannels = 4;

void clear_rgba(f32* out_rgba) {
    if (out_rgba == nullptr) {
        return;
    }
    out_rgba[0] = 0.0f;
    out_rgba[1] = 0.0f;
    out_rgba[2] = 0.0f;
    out_rgba[3] = 0.0f;
}

struct ResolvedCoord {
    i32 index = 0;
    bool valid = false;
};

ResolvedCoord resolve_coord(i32 coord, i32 limit, SampleBorderMode border) {
    if (limit <= 0) {
        return {};
    }

    switch (border) {
    case SampleBorderMode::Clamp:
        return {std::clamp(coord, 0, limit - 1), true};
    case SampleBorderMode::Transparent:
        return {coord, coord >= 0 && coord < limit};
    case SampleBorderMode::Wrap: {
        i32 wrapped = coord % limit;
        if (wrapped < 0) {
            wrapped += limit;
        }
        return {wrapped, true};
    }
    case SampleBorderMode::Mirror: {
        if (limit == 1) {
            return {0, true};
        }
        const i32 period = limit * 2 - 2;
        i32 mirrored = coord % period;
        if (mirrored < 0) {
            mirrored += period;
        }
        if (mirrored >= limit) {
            mirrored = period - mirrored;
        }
        return {mirrored, true};
    }
    }

    return {std::clamp(coord, 0, limit - 1), true};
}

template <typename FetchPixel>
void sample_nearest_impl(i32 width,
                         i32 height,
                         f32 x,
                         f32 y,
                         f32* out_rgba,
                         SampleBorderMode border,
                         FetchPixel&& fetch_pixel) {
    if (out_rgba == nullptr || width <= 0 || height <= 0) {
        clear_rgba(out_rgba);
        return;
    }

    const i32 sample_x = static_cast<i32>(std::floor(x + 0.5f));
    const i32 sample_y = static_cast<i32>(std::floor(y + 0.5f));
    fetch_pixel(sample_x, sample_y, border, out_rgba);
}

template <typename FetchPixel>
void sample_bilinear_impl(i32 width,
                          i32 height,
                          f32 x,
                          f32 y,
                          f32* out_rgba,
                          SampleBorderMode border,
                          FetchPixel&& fetch_pixel) {
    if (out_rgba == nullptr || width <= 0 || height <= 0) {
        clear_rgba(out_rgba);
        return;
    }

    const i32 x0 = static_cast<i32>(std::floor(x));
    const i32 y0 = static_cast<i32>(std::floor(y));
    const i32 x1 = x0 + 1;
    const i32 y1 = y0 + 1;

    const f32 fx = x - static_cast<f32>(x0);
    const f32 fy = y - static_cast<f32>(y0);

    std::array<f32, kRgbaChannels> p00{};
    std::array<f32, kRgbaChannels> p10{};
    std::array<f32, kRgbaChannels> p01{};
    std::array<f32, kRgbaChannels> p11{};

    fetch_pixel(x0, y0, border, p00.data());
    fetch_pixel(x1, y0, border, p10.data());
    fetch_pixel(x0, y1, border, p01.data());
    fetch_pixel(x1, y1, border, p11.data());

    for (i32 channel = 0; channel < kRgbaChannels; ++channel) {
        const f32 top = algo::lerpf(p00[channel], p10[channel], fx);
        const f32 bottom = algo::lerpf(p01[channel], p11[channel], fx);
        out_rgba[channel] = algo::lerpf(top, bottom, fy);
    }
}

template <typename FetchPixel>
void sample_bicubic_impl(i32 width,
                         i32 height,
                         f32 x,
                         f32 y,
                         f32* out_rgba,
                         SampleBorderMode border,
                         FetchPixel&& fetch_pixel) {
    if (out_rgba == nullptr || width <= 0 || height <= 0) {
        clear_rgba(out_rgba);
        return;
    }

    const i32 ix = static_cast<i32>(std::floor(x));
    const i32 iy = static_cast<i32>(std::floor(y));
    const f32 fx = x - static_cast<f32>(ix);
    const f32 fy = y - static_cast<f32>(iy);

    std::array<f32, kRgbaChannels> sample{};

    for (i32 channel = 0; channel < kRgbaChannels; ++channel) {
        f32 rows[4] = {};
        for (i32 j = -1; j <= 2; ++j) {
            f32 cols[4] = {};
            for (i32 i = -1; i <= 2; ++i) {
                fetch_pixel(ix + i, iy + j, border, sample.data());
                cols[i + 1] = sample[channel];
            }
            rows[j + 1] = algo::catmull_rom(cols[0], cols[1], cols[2], cols[3], fx);
        }
        out_rgba[channel] = algo::catmull_rom(rows[0], rows[1], rows[2], rows[3], fy);
    }
}

template <typename FetchChannel>
f32 sample_bilinear_channel_impl(i32 width,
                                 i32 height,
                                 f32 x,
                                 f32 y,
                                 i32 channel,
                                 SampleBorderMode border,
                                 FetchChannel&& fetch_channel) {
    if (width <= 0 || height <= 0 || channel < 0 || channel >= kRgbaChannels) {
        return 0.0f;
    }

    const i32 x0 = static_cast<i32>(std::floor(x));
    const i32 y0 = static_cast<i32>(std::floor(y));
    const i32 x1 = x0 + 1;
    const i32 y1 = y0 + 1;

    const f32 fx = x - static_cast<f32>(x0);
    const f32 fy = y - static_cast<f32>(y0);

    const f32 v00 = fetch_channel(x0, y0, channel, border);
    const f32 v10 = fetch_channel(x1, y0, channel, border);
    const f32 v01 = fetch_channel(x0, y1, channel, border);
    const f32 v11 = fetch_channel(x1, y1, channel, border);

    const f32 top = algo::lerpf(v00, v10, fx);
    const f32 bottom = algo::lerpf(v01, v11, fx);
    return algo::lerpf(top, bottom, fy);
}

void fetch_raw_rgba(const f32* src,
                    i32 width,
                    i32 height,
                    i32 x,
                    i32 y,
                    SampleBorderMode border,
                    f32* out_rgba) {
    if (src == nullptr || out_rgba == nullptr) {
        clear_rgba(out_rgba);
        return;
    }

    const ResolvedCoord rx = resolve_coord(x, width, border);
    const ResolvedCoord ry = resolve_coord(y, height, border);
    if (!rx.valid || !ry.valid) {
        clear_rgba(out_rgba);
        return;
    }

    const f32* pixel = src + (static_cast<i64>(ry.index) * width + rx.index) * kRgbaChannels;
    std::memcpy(out_rgba, pixel, sizeof(f32) * kRgbaChannels);
}

f32 fetch_raw_channel(const f32* src,
                      i32 width,
                      i32 height,
                      i32 x,
                      i32 y,
                      i32 channel,
                      SampleBorderMode border) {
    if (src == nullptr || channel < 0 || channel >= kRgbaChannels) {
        return 0.0f;
    }

    const ResolvedCoord rx = resolve_coord(x, width, border);
    const ResolvedCoord ry = resolve_coord(y, height, border);
    if (!rx.valid || !ry.valid) {
        return 0.0f;
    }

    return src[(static_cast<i64>(ry.index) * width + rx.index) * kRgbaChannels + channel];
}

void fetch_image_rgba(const Image& image,
                      i32 x,
                      i32 y,
                      SampleBorderMode border,
                      f32* out_rgba) {
    if (out_rgba == nullptr) {
        return;
    }

    const ResolvedCoord rx = resolve_coord(x, image.width(), border);
    const ResolvedCoord ry = resolve_coord(y, image.height(), border);
    if (!rx.valid || !ry.valid) {
        clear_rgba(out_rgba);
        return;
    }

    if (image.format() == PixelFormat::RGBA32F) {
        const f32* row = reinterpret_cast<const f32*>(image.row(ry.index));
        const f32* pixel = row + static_cast<i64>(rx.index) * kRgbaChannels;
        std::memcpy(out_rgba, pixel, sizeof(f32) * kRgbaChannels);
        return;
    }

    const auto& info = image.format_info();
    unpack_pixel(image.row(ry.index) + static_cast<i64>(rx.index) * info.bytes_per_pixel,
                 image.format(),
                 out_rgba[0],
                 out_rgba[1],
                 out_rgba[2],
                 out_rgba[3]);
}

f32 fetch_image_channel(const Image& image,
                        i32 x,
                        i32 y,
                        i32 channel,
                        SampleBorderMode border) {
    if (channel < 0 || channel >= kRgbaChannels) {
        return 0.0f;
    }

    const ResolvedCoord rx = resolve_coord(x, image.width(), border);
    const ResolvedCoord ry = resolve_coord(y, image.height(), border);
    if (!rx.valid || !ry.valid) {
        return 0.0f;
    }

    if (image.format() == PixelFormat::RGBA32F) {
        const f32* row = reinterpret_cast<const f32*>(image.row(ry.index));
        return row[static_cast<i64>(rx.index) * kRgbaChannels + channel];
    }

    std::array<f32, kRgbaChannels> pixel{};
    fetch_image_rgba(image, x, y, border, pixel.data());
    return pixel[static_cast<size_t>(channel)];
}

} // namespace

void sample_nearest(const f32* src,
                    i32 width,
                    i32 height,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border) {
    sample_nearest_impl(width,
                        height,
                        x,
                        y,
                        out_rgba,
                        border,
                        [&](i32 px, i32 py, SampleBorderMode edge_mode, f32* out) {
                            fetch_raw_rgba(src, width, height, px, py, edge_mode, out);
                        });
}

void sample_bilinear(const f32* src,
                     i32 width,
                     i32 height,
                     f32 x,
                     f32 y,
                     f32* out_rgba,
                     SampleBorderMode border) {
    sample_bilinear_impl(width,
                         height,
                         x,
                         y,
                         out_rgba,
                         border,
                         [&](i32 px, i32 py, SampleBorderMode edge_mode, f32* out) {
                             fetch_raw_rgba(src, width, height, px, py, edge_mode, out);
                         });
}

void sample_bicubic(const f32* src,
                    i32 width,
                    i32 height,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border) {
    sample_bicubic_impl(width,
                        height,
                        x,
                        y,
                        out_rgba,
                        border,
                        [&](i32 px, i32 py, SampleBorderMode edge_mode, f32* out) {
                            fetch_raw_rgba(src, width, height, px, py, edge_mode, out);
                        });
}

f32 sample_bilinear_channel(const f32* src,
                            i32 width,
                            i32 height,
                            f32 x,
                            f32 y,
                            i32 channel,
                            SampleBorderMode border) {
    return sample_bilinear_channel_impl(width,
                                        height,
                                        x,
                                        y,
                                        channel,
                                        border,
                                        [&](i32 px, i32 py, i32 sample_channel, SampleBorderMode edge_mode) {
                                            return fetch_raw_channel(src,
                                                                     width,
                                                                     height,
                                                                     px,
                                                                     py,
                                                                     sample_channel,
                                                                     edge_mode);
                                        });
}

void sample_nearest(const Image& image,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border) {
    sample_nearest_impl(image.width(),
                        image.height(),
                        x,
                        y,
                        out_rgba,
                        border,
                        [&](i32 px, i32 py, SampleBorderMode edge_mode, f32* out) {
                            fetch_image_rgba(image, px, py, edge_mode, out);
                        });
}

void sample_bilinear(const Image& image,
                     f32 x,
                     f32 y,
                     f32* out_rgba,
                     SampleBorderMode border) {
    sample_bilinear_impl(image.width(),
                         image.height(),
                         x,
                         y,
                         out_rgba,
                         border,
                         [&](i32 px, i32 py, SampleBorderMode edge_mode, f32* out) {
                             fetch_image_rgba(image, px, py, edge_mode, out);
                         });
}

void sample_bicubic(const Image& image,
                    f32 x,
                    f32 y,
                    f32* out_rgba,
                    SampleBorderMode border) {
    sample_bicubic_impl(image.width(),
                        image.height(),
                        x,
                        y,
                        out_rgba,
                        border,
                        [&](i32 px, i32 py, SampleBorderMode edge_mode, f32* out) {
                            fetch_image_rgba(image, px, py, edge_mode, out);
                        });
}

f32 sample_bilinear_channel(const Image& image,
                            f32 x,
                            f32 y,
                            i32 channel,
                            SampleBorderMode border) {
    return sample_bilinear_channel_impl(image.width(),
                                        image.height(),
                                        x,
                                        y,
                                        channel,
                                        border,
                                        [&](i32 px, i32 py, i32 sample_channel, SampleBorderMode edge_mode) {
                                            return fetch_image_channel(image,
                                                                       px,
                                                                       py,
                                                                       sample_channel,
                                                                       edge_mode);
                                        });
}

} // namespace hola::img
