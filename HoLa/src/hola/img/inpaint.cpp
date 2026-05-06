#include "hola/img/inpaint.h"

#include "hola/img/convert.h"
#include "hola/img/selection.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <string_view>
#include <vector>

namespace hola::img {

namespace {

constexpr std::string_view kDomain = "img.inpaint";
constexpr i32 kWorkingChannels = 4;
constexpr f32 kWeightEpsilon = 1e-6f;

enum class WeightedFillMode : u8 {
    Bilinear,
    Telea,
};

size_t pixel_offset(i32 index, i32 channels) {
    return static_cast<size_t>(index) * static_cast<size_t>(channels);
}

bool is_supported_packed_image(const Image& image) {
    const auto& info = image.format_info();
    return image.format() != PixelFormat::None &&
           !info.is_planar &&
           info.channels > 0 &&
           info.channels <= kWorkingChannels;
}

Result<void> validate_inpaint_params(const InpaintParams& params) {
    if (params.radius <= 0) {
        return Status::invalid_argument("Inpaint radius must be positive", std::string(kDomain));
    }
    return {};
}

u8 sample_known(const u8* known, i32 x, i32 y, i32 width, i32 height) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return 0;
    }
    return known[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
}

bool has_frontier_neighbor(const u8* known, i32 x, i32 y, i32 width, i32 height) {
    for (i32 dy = -1; dy <= 1; ++dy) {
        for (i32 dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            if (sample_known(known, x + dx, y + dy, width, height) != 0) {
                return true;
            }
        }
    }
    return false;
}

void copy_all_pixels(const f32* src, f32* dst, i32 pixel_count, i32 channels) {
    const size_t total_values =
        static_cast<size_t>(pixel_count) * static_cast<size_t>(channels);
    std::memcpy(dst, src, total_values * sizeof(f32));
}

void copy_pixel(const f32* src, f32* dst, i32 index, i32 channels) {
    std::memcpy(dst + pixel_offset(index, channels),
                src + pixel_offset(index, channels),
                static_cast<size_t>(channels) * sizeof(f32));
}

struct PatchOverlap {
    i32 start_x = 0;
    i32 start_y = 0;
    i32 end_x = 0;
    i32 end_y = 0;

    [[nodiscard]] bool empty() const {
        return start_x >= end_x || start_y >= end_y;
    }
};

struct PatchStatistics {
    std::array<f32, kWorkingChannels> mean{};
    std::array<f32, kWorkingChannels> stddev{};
    f32 weight_sum = 0.0f;
};

PatchOverlap compute_patch_overlap(i32 src_x,
                                   i32 src_y,
                                   i32 dst_x,
                                   i32 dst_y,
                                   i32 patch_w,
                                   i32 patch_h,
                                   i32 img_w,
                                   i32 img_h) {
    PatchOverlap overlap;
    overlap.start_x = std::max({0, -src_x, -dst_x});
    overlap.start_y = std::max({0, -src_y, -dst_y});
    overlap.end_x = std::min({patch_w, img_w - src_x, img_w - dst_x});
    overlap.end_y = std::min({patch_h, img_h - src_y, img_h - dst_y});
    return overlap;
}

i32 color_channel_count(i32 channels) {
    if (channels <= 1) {
        return channels;
    }
    if (channels == 2) {
        return 1;
    }
    return std::min(channels, 3);
}

i32 alpha_channel_index(i32 channels) {
    if (channels == 2) {
        return 1;
    }
    if (channels >= 4) {
        return 3;
    }
    return -1;
}

f32 patch_edge_weight(i32 local_x, i32 local_y, i32 patch_w, i32 patch_h) {
    if (patch_w <= 1 || patch_h <= 1) {
        return 1.0f;
    }

    const i32 edge_distance = std::min(
        {local_x, local_y, patch_w - 1 - local_x, patch_h - 1 - local_y});
    const f32 feather_radius =
        std::max(1.0f, static_cast<f32>(std::min(patch_w, patch_h)) * 0.25f);
    const f32 t = std::clamp((static_cast<f32>(edge_distance) + 1.0f) / feather_radius,
                             0.0f,
                             1.0f);
    return t * t * (3.0f - 2.0f * t);
}

PatchStatistics compute_patch_statistics(const f32* pixels,
                                         i32 origin_x,
                                         i32 origin_y,
                                         const PatchOverlap& overlap,
                                         i32 patch_w,
                                         i32 patch_h,
                                         i32 img_w,
                                         i32 channels) {
    PatchStatistics stats;
    if (!pixels || overlap.empty() || channels <= 0) {
        return stats;
    }

    const i32 color_channels = color_channel_count(channels);
    const i32 alpha_index = alpha_channel_index(channels);
    std::array<f64, kWorkingChannels> sum{};
    std::array<f64, kWorkingChannels> sum_sq{};

    for (i32 local_y = overlap.start_y; local_y < overlap.end_y; ++local_y) {
        for (i32 local_x = overlap.start_x; local_x < overlap.end_x; ++local_x) {
            const i32 world_x = origin_x + local_x;
            const i32 world_y = origin_y + local_y;
            const i32 index = world_y * img_w + world_x;
            const f32* pixel = pixels + pixel_offset(index, channels);

            f32 weight = patch_edge_weight(local_x, local_y, patch_w, patch_h);
            if (alpha_index >= 0) {
                weight *= std::clamp(pixel[alpha_index], 0.0f, 1.0f);
            }
            if (weight <= kWeightEpsilon) {
                continue;
            }

            for (i32 channel = 0; channel < color_channels; ++channel) {
                const f64 value = static_cast<f64>(pixel[channel]);
                sum[static_cast<size_t>(channel)] += value * static_cast<f64>(weight);
                sum_sq[static_cast<size_t>(channel)] +=
                    value * value * static_cast<f64>(weight);
            }
            stats.weight_sum += weight;
        }
    }

    if (stats.weight_sum <= kWeightEpsilon) {
        return stats;
    }

    const f64 inv_weight_sum = 1.0 / static_cast<f64>(stats.weight_sum);
    for (i32 channel = 0; channel < color_channels; ++channel) {
        const f64 mean = sum[static_cast<size_t>(channel)] * inv_weight_sum;
        const f64 variance =
            std::max(0.0, sum_sq[static_cast<size_t>(channel)] * inv_weight_sum - mean * mean);
        stats.mean[static_cast<size_t>(channel)] = static_cast<f32>(mean);
        stats.stddev[static_cast<size_t>(channel)] =
            static_cast<f32>(std::sqrt(variance));
    }
    return stats;
}

Result<void> validate_patch_transfer(const PatchTransfer& transfer, i32 img_w, i32 img_h) {
    if (transfer.width <= 0 || transfer.height <= 0) {
        return Status::invalid_argument(
            "Patch transfer dimensions must be positive",
            std::string(kDomain));
    }

    const PatchOverlap overlap = compute_patch_overlap(transfer.src_x,
                                                       transfer.src_y,
                                                       transfer.dst_x,
                                                       transfer.dst_y,
                                                       transfer.width,
                                                       transfer.height,
                                                       img_w,
                                                       img_h);
    if (overlap.empty()) {
        return Status::invalid_argument(
            "Patch transfer does not overlap a valid source and destination region",
            std::string(kDomain));
    }

    return {};
}

Result<void> validate_patch_blend_factor(f32 blend_factor, std::string_view operation_name) {
    if (!std::isfinite(blend_factor)) {
        return Status::invalid_argument(
            std::string(operation_name) + " factor must be finite",
            std::string(kDomain));
    }
    return {};
}

bool find_nearest_valid(const f32* src,
                        const u8* known,
                        f32* dst_pixel,
                        i32 x,
                        i32 y,
                        i32 width,
                        i32 height,
                        i32 channels,
                        i32 radius) {
    f32 best_dist2 = std::numeric_limits<f32>::max();
    i32 best_index = -1;

    const i32 min_y = std::max(0, y - radius);
    const i32 max_y = std::min(height - 1, y + radius);
    const i32 min_x = std::max(0, x - radius);
    const i32 max_x = std::min(width - 1, x + radius);

    for (i32 yy = min_y; yy <= max_y; ++yy) {
        for (i32 xx = min_x; xx <= max_x; ++xx) {
            const i32 candidate = yy * width + xx;
            if (known[candidate] == 0) {
                continue;
            }

            const f32 dx = static_cast<f32>(xx - x);
            const f32 dy = static_cast<f32>(yy - y);
            const f32 dist2 = dx * dx + dy * dy;
            if (dist2 < best_dist2) {
                best_dist2 = dist2;
                best_index = candidate;
            }
        }
    }

    if (best_index < 0) {
        return false;
    }

    std::memcpy(dst_pixel,
                src + pixel_offset(best_index, channels),
                static_cast<size_t>(channels) * sizeof(f32));
    return true;
}

bool compute_weighted_fill(const f32* pixels,
                           const u8* known,
                           f32* out_pixel,
                           i32 x,
                           i32 y,
                           i32 width,
                           i32 height,
                           i32 channels,
                           i32 radius,
                           WeightedFillMode mode) {
    std::vector<f32> accum(static_cast<size_t>(channels), 0.0f);
    f32 weight_sum = 0.0f;

    const f32 nx = static_cast<f32>(
        static_cast<i32>(sample_known(known, x + 1, y, width, height) != 0) -
        static_cast<i32>(sample_known(known, x - 1, y, width, height) != 0));
    const f32 ny = static_cast<f32>(
        static_cast<i32>(sample_known(known, x, y + 1, width, height) != 0) -
        static_cast<i32>(sample_known(known, x, y - 1, width, height) != 0));
    const f32 normal_len = std::sqrt(nx * nx + ny * ny);

    const i32 min_y = std::max(0, y - radius);
    const i32 max_y = std::min(height - 1, y + radius);
    const i32 min_x = std::max(0, x - radius);
    const i32 max_x = std::min(width - 1, x + radius);

    for (i32 yy = min_y; yy <= max_y; ++yy) {
        for (i32 xx = min_x; xx <= max_x; ++xx) {
            const i32 candidate = yy * width + xx;
            if (known[candidate] == 0) {
                continue;
            }

            const f32 dx = static_cast<f32>(xx - x);
            const f32 dy = static_cast<f32>(yy - y);
            const f32 dist2 = dx * dx + dy * dy;
            if (dist2 <= kWeightEpsilon) {
                std::memcpy(out_pixel,
                            pixels + pixel_offset(candidate, channels),
                            static_cast<size_t>(channels) * sizeof(f32));
                return true;
            }

            const f32 dist = std::sqrt(dist2);
            f32 weight = 1.0f / std::max(dist, kWeightEpsilon);
            if (mode == WeightedFillMode::Telea) {
                weight = 1.0f / std::max(dist2, kWeightEpsilon);
                if (normal_len > kWeightEpsilon) {
                    const f32 directional =
                        std::fabs(((-dx) * nx + (-dy) * ny) / (dist * normal_len));
                    weight *= 0.25f + directional;
                }

                i32 frontier_exposure = 0;
                for (i32 ndy = -1; ndy <= 1; ++ndy) {
                    for (i32 ndx = -1; ndx <= 1; ++ndx) {
                        if (ndx == 0 && ndy == 0) {
                            continue;
                        }
                        if (sample_known(known, xx + ndx, yy + ndy, width, height) == 0) {
                            ++frontier_exposure;
                        }
                    }
                }
                weight *= 1.0f + static_cast<f32>(frontier_exposure) * 0.125f;
            }

            const f32* src_pixel = pixels + pixel_offset(candidate, channels);
            for (i32 channel = 0; channel < channels; ++channel) {
                accum[static_cast<size_t>(channel)] += src_pixel[channel] * weight;
            }
            weight_sum += weight;
        }
    }

    if (weight_sum <= kWeightEpsilon) {
        return false;
    }

    const f32 inv_weight_sum = 1.0f / weight_sum;
    for (i32 channel = 0; channel < channels; ++channel) {
        out_pixel[channel] = accum[static_cast<size_t>(channel)] * inv_weight_sum;
    }
    return true;
}

void inpaint_weighted(const f32* src,
                      const u8* mask,
                      f32* dst,
                      i32 width,
                      i32 height,
                      i32 channels,
                      i32 radius,
                      WeightedFillMode mode,
                      bool frontier_only) {
    if (!src || !mask || !dst || width <= 0 || height <= 0 || channels <= 0) {
        return;
    }

    const i32 safe_radius = std::max(1, radius);
    const i32 pixel_count = width * height;
    copy_all_pixels(src, dst, pixel_count, channels);

    std::vector<u8> known(static_cast<size_t>(pixel_count), 0);
    for (i32 index = 0; index < pixel_count; ++index) {
        known[static_cast<size_t>(index)] = mask[index] != 0 ? u8(255) : u8(0);
    }

    std::vector<f32> pending(static_cast<size_t>(pixel_count) * static_cast<size_t>(channels), 0.0f);
    std::vector<i32> pending_indices;
    pending_indices.reserve(static_cast<size_t>(pixel_count));

    for (;;) {
        pending_indices.clear();

        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x) {
                const i32 index = y * width + x;
                if (known[static_cast<size_t>(index)] != 0) {
                    continue;
                }
                if (frontier_only && !has_frontier_neighbor(known.data(), x, y, width, height)) {
                    continue;
                }

                f32* staged = pending.data() + pixel_offset(index, channels);
                if (!compute_weighted_fill(dst,
                                           known.data(),
                                           staged,
                                           x,
                                           y,
                                           width,
                                           height,
                                           channels,
                                           safe_radius,
                                           mode)) {
                    continue;
                }

                pending_indices.push_back(index);
            }
        }

        if (pending_indices.empty()) {
            break;
        }

        for (i32 index : pending_indices) {
            std::memcpy(dst + pixel_offset(index, channels),
                        pending.data() + pixel_offset(index, channels),
                        static_cast<size_t>(channels) * sizeof(f32));
            known[static_cast<size_t>(index)] = 255;
        }
    }

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const i32 index = y * width + x;
            if (known[static_cast<size_t>(index)] != 0) {
                continue;
            }

            f32* out_pixel = dst + pixel_offset(index, channels);
            if (find_nearest_valid(dst,
                                   known.data(),
                                   out_pixel,
                                   x,
                                   y,
                                   width,
                                   height,
                                   channels,
                                   safe_radius)) {
                continue;
            }

            copy_pixel(src, dst, index, channels);
        }
    }
}

Result<std::shared_ptr<Image>> to_working_rgba32f(const Image& image) {
    if (!is_supported_packed_image(image)) {
        return Status::unsupported(
            "Inpaint supports packed 1-4 channel images only",
            std::string(kDomain));
    }

    if (image.format() == PixelFormat::RGBA32F) {
        auto copy = image.clone();
        if (!copy) {
            return Status::internal("Failed to clone working image", std::string(kDomain));
        }
        return copy;
    }

    auto converted = convert(image, PixelFormat::RGBA32F);
    if (!converted.ok()) {
        return converted.error();
    }
    return converted.value();
}

Result<std::shared_ptr<Image>> from_working_rgba32f(const Image& image, PixelFormat format) {
    if (format == PixelFormat::RGBA32F) {
        auto copy = image.clone();
        if (!copy) {
            return Status::internal("Failed to clone output image", std::string(kDomain));
        }
        return copy;
    }

    auto converted = convert(image, format);
    if (!converted.ok()) {
        return converted.error();
    }
    return converted.value();
}

Result<std::vector<u8>> make_keep_mask_from_image(const Image& keep_mask) {
    if (!is_supported_packed_image(keep_mask)) {
        return Status::unsupported(
            "Inpaint masks must use packed 1-4 channel images",
            std::string(kDomain));
    }

    std::vector<u8> mask(
        static_cast<size_t>(keep_mask.width()) * static_cast<size_t>(keep_mask.height()), 0);
    const auto& info = keep_mask.format_info();
    const i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < keep_mask.height(); ++y) {
        const u8* row = keep_mask.row(y);
        for (i32 x = 0; x < keep_mask.width(); ++x) {
            f32 r = 0.0f;
            f32 g = 0.0f;
            f32 b = 0.0f;
            f32 a = 0.0f;
            unpack_pixel(row + static_cast<size_t>(x) * static_cast<size_t>(bpp),
                         keep_mask.format(),
                         r,
                         g,
                         b,
                         a);

            const f32 luminance = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            mask[static_cast<size_t>(y) * static_cast<size_t>(keep_mask.width()) +
                 static_cast<size_t>(x)] =
                std::max(luminance, a) > 0.0f ? u8(255) : u8(0);
        }
    }

    return mask;
}

Result<std::shared_ptr<Image>> apply_inpaint_mask(const Image& src,
                                                  const u8* keep_mask,
                                                  const InpaintParams& params) {
    HOLA_TRY(validate_inpaint_params(params));

    auto working_result = to_working_rgba32f(src);
    if (!working_result.ok()) {
        return working_result.error();
    }
    auto working = working_result.value();

    auto output_result = Image::create(src.width(), src.height(), PixelFormat::RGBA32F);
    if (!output_result.ok()) {
        return output_result.error();
    }
    auto output = output_result.value();

    const auto* source = reinterpret_cast<const f32*>(working->data());
    auto* dst = reinterpret_cast<f32*>(output->data());

    switch (params.method) {
        case InpaintMethod::NearestNeighbor:
            inpaint_nearest(source,
                            keep_mask,
                            dst,
                            src.width(),
                            src.height(),
                            kWorkingChannels,
                            params.radius);
            break;
        case InpaintMethod::Bilinear:
            inpaint_bilinear(source,
                             keep_mask,
                             dst,
                             src.width(),
                             src.height(),
                             kWorkingChannels,
                             params.radius);
            break;
        case InpaintMethod::Telea:
            inpaint_telea(source,
                          keep_mask,
                          dst,
                          src.width(),
                          src.height(),
                          kWorkingChannels,
                          params.radius);
            break;
    }

    return from_working_rgba32f(*output, src.format());
}

} // namespace

void inpaint_nearest(const f32* src, const u8* mask, f32* dst,
                     i32 width, i32 height, i32 channels, i32 radius) {
    if (!src || !mask || !dst || width <= 0 || height <= 0 || channels <= 0) {
        return;
    }

    const i32 safe_radius = std::max(1, radius);
    const i32 pixel_count = width * height;
    copy_all_pixels(src, dst, pixel_count, channels);

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const i32 index = y * width + x;
            if (mask[index] != 0) {
                continue;
            }

            f32* out_pixel = dst + pixel_offset(index, channels);
            if (!find_nearest_valid(src,
                                    mask,
                                    out_pixel,
                                    x,
                                    y,
                                    width,
                                    height,
                                    channels,
                                    safe_radius)) {
                copy_pixel(src, dst, index, channels);
            }
        }
    }
}

void inpaint_bilinear(const f32* src, const u8* mask, f32* dst,
                      i32 width, i32 height, i32 channels, i32 radius) {
    inpaint_weighted(src,
                     mask,
                     dst,
                     width,
                     height,
                     channels,
                     radius,
                     WeightedFillMode::Bilinear,
                     false);
}

void inpaint_telea(const f32* src, const u8* mask, f32* dst,
                   i32 width, i32 height, i32 channels, i32 radius) {
    inpaint_weighted(src,
                     mask,
                     dst,
                     width,
                     height,
                     channels,
                     radius,
                     WeightedFillMode::Telea,
                     true);
}

Result<std::shared_ptr<Image>> inpaint(const Image& src,
                                       const Image& keep_mask,
                                       const InpaintParams& params) {
    if (src.width() != keep_mask.width() || src.height() != keep_mask.height()) {
        return Status::invalid_argument("Inpaint mask dimensions must match the source image",
                                        std::string(kDomain));
    }

    auto mask_result = make_keep_mask_from_image(keep_mask);
    if (!mask_result.ok()) {
        return mask_result.error();
    }

    return apply_inpaint_mask(src, mask_result.value().data(), params);
}

Result<std::shared_ptr<Image>> inpaint(const Image& src,
                                       const Selection& selection,
                                       const InpaintParams& params) {
    if (src.width() != selection.width() || src.height() != selection.height()) {
        return Status::invalid_argument("Selection dimensions must match the source image",
                                        std::string(kDomain));
    }

    std::vector<u8> keep_mask(
        static_cast<size_t>(src.width()) * static_cast<size_t>(src.height()), u8(255));
    for (i32 y = 0; y < src.height(); ++y) {
        for (i32 x = 0; x < src.width(); ++x) {
            if (selection.at(x, y) > 0.0f) {
                keep_mask[static_cast<size_t>(y) * static_cast<size_t>(src.width()) +
                          static_cast<size_t>(x)] = 0;
            }
        }
    }

    return apply_inpaint_mask(src, keep_mask.data(), params);
}

void patch_copy(const f32* src, f32* dst,
                i32 src_x, i32 src_y, i32 dst_x, i32 dst_y,
                i32 patch_w, i32 patch_h,
                i32 img_w, i32 img_h, i32 channels) {
    if (!src || !dst || patch_w <= 0 || patch_h <= 0 ||
        img_w <= 0 || img_h <= 0 || channels <= 0) {
        return;
    }

    const PatchOverlap overlap =
        compute_patch_overlap(src_x, src_y, dst_x, dst_y, patch_w, patch_h, img_w, img_h);
    if (overlap.empty()) {
        return;
    }

    for (i32 y = overlap.start_y; y < overlap.end_y; ++y) {
        for (i32 x = overlap.start_x; x < overlap.end_x; ++x) {
            const i32 src_index = (src_y + y) * img_w + (src_x + x);
            const i32 dst_index = (dst_y + y) * img_w + (dst_x + x);
            std::memcpy(dst + pixel_offset(dst_index, channels),
                        src + pixel_offset(src_index, channels),
                        static_cast<size_t>(channels) * sizeof(f32));
        }
    }
}

void patch_blend(const f32* src, f32* dst,
                 i32 src_x, i32 src_y, i32 dst_x, i32 dst_y,
                 i32 patch_w, i32 patch_h,
                 i32 img_w, i32 img_h, i32 channels,
                 f32 blend_factor) {
    if (!src || !dst || patch_w <= 0 || patch_h <= 0 ||
        img_w <= 0 || img_h <= 0 || channels <= 0) {
        return;
    }

    const f32 amount = std::clamp(blend_factor, 0.0f, 1.0f);
    const PatchOverlap overlap =
        compute_patch_overlap(src_x, src_y, dst_x, dst_y, patch_w, patch_h, img_w, img_h);
    if (overlap.empty() || amount <= kWeightEpsilon) {
        return;
    }

    for (i32 y = overlap.start_y; y < overlap.end_y; ++y) {
        for (i32 x = overlap.start_x; x < overlap.end_x; ++x) {
            const i32 src_index = (src_y + y) * img_w + (src_x + x);
            const i32 dst_index = (dst_y + y) * img_w + (dst_x + x);
            const f32* src_pixel = src + pixel_offset(src_index, channels);
            f32* dst_pixel = dst + pixel_offset(dst_index, channels);
            for (i32 channel = 0; channel < channels; ++channel) {
                dst_pixel[channel] =
                    dst_pixel[channel] * (1.0f - amount) + src_pixel[channel] * amount;
            }
        }
    }
}

void patch_heal(const f32* src, f32* dst,
                i32 src_x, i32 src_y, i32 dst_x, i32 dst_y,
                i32 patch_w, i32 patch_h,
                i32 img_w, i32 img_h, i32 channels,
                f32 blend_factor) {
    if (!src || !dst || patch_w <= 0 || patch_h <= 0 ||
        img_w <= 0 || img_h <= 0 || channels <= 0) {
        return;
    }

    const f32 amount = std::clamp(blend_factor, 0.0f, 1.0f);
    const PatchOverlap overlap =
        compute_patch_overlap(src_x, src_y, dst_x, dst_y, patch_w, patch_h, img_w, img_h);
    if (overlap.empty() || amount <= kWeightEpsilon) {
        return;
    }

    const i32 color_channels = color_channel_count(channels);
    if (color_channels <= 0) {
        return;
    }

    const i32 alpha_index = alpha_channel_index(channels);
    const PatchStatistics src_stats =
        compute_patch_statistics(src, src_x, src_y, overlap, patch_w, patch_h, img_w, channels);
    const PatchStatistics dst_stats =
        compute_patch_statistics(dst, dst_x, dst_y, overlap, patch_w, patch_h, img_w, channels);

    if (src_stats.weight_sum <= kWeightEpsilon || dst_stats.weight_sum <= kWeightEpsilon) {
        patch_blend(src,
                    dst,
                    src_x,
                    src_y,
                    dst_x,
                    dst_y,
                    patch_w,
                    patch_h,
                    img_w,
                    img_h,
                    channels,
                    amount);
        return;
    }

    std::array<f32, kWorkingChannels> remap_scale{};
    remap_scale.fill(1.0f);
    for (i32 channel = 0; channel < color_channels; ++channel) {
        const f32 src_sigma = src_stats.stddev[static_cast<size_t>(channel)];
        const f32 dst_sigma = dst_stats.stddev[static_cast<size_t>(channel)];
        if (src_sigma > 1e-4f && dst_sigma > 1e-4f) {
            remap_scale[static_cast<size_t>(channel)] =
                std::clamp(dst_sigma / src_sigma, 0.5f, 2.0f);
        }
    }

    for (i32 y = overlap.start_y; y < overlap.end_y; ++y) {
        for (i32 x = overlap.start_x; x < overlap.end_x; ++x) {
            const i32 src_index = (src_y + y) * img_w + (src_x + x);
            const i32 dst_index = (dst_y + y) * img_w + (dst_x + x);
            const f32* src_pixel = src + pixel_offset(src_index, channels);
            f32* dst_pixel = dst + pixel_offset(dst_index, channels);

            f32 effective_amount = amount * patch_edge_weight(x, y, patch_w, patch_h);
            if (alpha_index >= 0) {
                effective_amount *= std::clamp(src_pixel[alpha_index], 0.0f, 1.0f);
            }
            if (effective_amount <= kWeightEpsilon) {
                continue;
            }

            for (i32 channel = 0; channel < color_channels; ++channel) {
                const f32 adjusted =
                    (src_pixel[channel] - src_stats.mean[static_cast<size_t>(channel)]) *
                        remap_scale[static_cast<size_t>(channel)] +
                    dst_stats.mean[static_cast<size_t>(channel)];
                dst_pixel[channel] =
                    dst_pixel[channel] * (1.0f - effective_amount) +
                    adjusted * effective_amount;
            }

            for (i32 channel = color_channels; channel < channels; ++channel) {
                if (channel == alpha_index) {
                    continue;
                }
                dst_pixel[channel] =
                    dst_pixel[channel] * (1.0f - effective_amount) +
                    src_pixel[channel] * effective_amount;
            }

            if (alpha_index >= 0) {
                dst_pixel[alpha_index] =
                    dst_pixel[alpha_index] * (1.0f - effective_amount) +
                    src_pixel[alpha_index] * effective_amount;
            }
        }
    }
}

Result<std::shared_ptr<Image>> patch_copy(const Image& src,
                                          const PatchTransfer& transfer) {
    HOLA_TRY(validate_patch_transfer(transfer, src.width(), src.height()));

    auto working_result = to_working_rgba32f(src);
    if (!working_result.ok()) {
        return working_result.error();
    }
    auto working = working_result.value();

    auto output = working->clone();
    if (!output) {
        return Status::internal("Failed to clone source image", std::string(kDomain));
    }

    patch_copy(reinterpret_cast<const f32*>(working->data()),
               reinterpret_cast<f32*>(output->data()),
               transfer.src_x,
               transfer.src_y,
               transfer.dst_x,
               transfer.dst_y,
               transfer.width,
               transfer.height,
               src.width(),
               src.height(),
               kWorkingChannels);

    return from_working_rgba32f(*output, src.format());
}

Result<std::shared_ptr<Image>> patch_blend(const Image& src,
                                           const PatchTransfer& transfer,
                                           f32 blend_factor) {
    HOLA_TRY(validate_patch_transfer(transfer, src.width(), src.height()));
    HOLA_TRY(validate_patch_blend_factor(blend_factor, "Patch blend"));

    auto working_result = to_working_rgba32f(src);
    if (!working_result.ok()) {
        return working_result.error();
    }
    auto working = working_result.value();

    auto output = working->clone();
    if (!output) {
        return Status::internal("Failed to clone source image", std::string(kDomain));
    }

    patch_blend(reinterpret_cast<const f32*>(working->data()),
                reinterpret_cast<f32*>(output->data()),
                transfer.src_x,
                transfer.src_y,
                transfer.dst_x,
                transfer.dst_y,
                transfer.width,
                transfer.height,
                src.width(),
                src.height(),
                kWorkingChannels,
                blend_factor);

    return from_working_rgba32f(*output, src.format());
}

Result<std::shared_ptr<Image>> patch_heal(const Image& src,
                                          const PatchTransfer& transfer,
                                          f32 blend_factor) {
    HOLA_TRY(validate_patch_transfer(transfer, src.width(), src.height()));
    HOLA_TRY(validate_patch_blend_factor(blend_factor, "Patch heal"));

    auto working_result = to_working_rgba32f(src);
    if (!working_result.ok()) {
        return working_result.error();
    }
    auto working = working_result.value();

    auto output = working->clone();
    if (!output) {
        return Status::internal("Failed to clone source image", std::string(kDomain));
    }

    patch_heal(reinterpret_cast<const f32*>(working->data()),
               reinterpret_cast<f32*>(output->data()),
               transfer.src_x,
               transfer.src_y,
               transfer.dst_x,
               transfer.dst_y,
               transfer.width,
               transfer.height,
               src.width(),
               src.height(),
               kWorkingChannels,
               blend_factor);

    return from_working_rgba32f(*output, src.format());
}

} // namespace hola::img
