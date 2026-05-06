#include "hola/video/motion.h"
#include "hola/img/pixel.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <limits>
#include <algorithm>

namespace hola::video {

// Compute Sum of Absolute Differences for a block
static f64 compute_sad(
    const img::Image& ref, i32 rx, i32 ry,
    const img::Image& tgt, i32 tx, i32 ty,
    i32 block_size, i32 channels)
{
    f64 sad = 0.0;
    i32 w = ref.width();
    i32 h = ref.height();
    i32 bpp = ref.format_info().bytes_per_pixel;

    for (i32 by = 0; by < block_size; ++by) {
        i32 ref_y = ry + by;
        i32 tgt_y = ty + by;
        if (ref_y < 0 || ref_y >= h || tgt_y < 0 || tgt_y >= h) continue;

        const u8* ref_row = ref.row(ref_y);
        const u8* tgt_row = tgt.row(tgt_y);

        for (i32 bx = 0; bx < block_size; ++bx) {
            i32 ref_x = rx + bx;
            i32 tgt_x = tx + bx;
            if (ref_x < 0 || ref_x >= w || tgt_x < 0 || tgt_x >= w) continue;

            const u8* rp = ref_row + ref_x * bpp;
            const u8* tp = tgt_row + tgt_x * bpp;

            for (i32 c = 0; c < channels; ++c) {
                sad += std::abs(static_cast<f64>(rp[c]) - static_cast<f64>(tp[c]));
            }
        }
    }
    return sad;
}

Result<std::vector<MotionVector>> estimate_motion(
    const img::Image& reference,
    const img::Image& target,
    const MotionEstimationParams& params)
{
    if (reference.width() != target.width() || reference.height() != target.height())
        return Status::invalid_argument("Reference and target must have same dimensions", "video.motion");

    if (reference.format() != target.format())
        return Status::invalid_argument("Reference and target must have same pixel format", "video.motion");

    if (params.block_size <= 0 || params.search_range <= 0 || params.step_size <= 0)
        return Status::invalid_argument("Block size, search range, and step size must be positive", "video.motion");

    i32 w = reference.width();
    i32 h = reference.height();
    const auto& info = reference.format_info();
    i32 channels = info.channels;
    if (info.is_float) {
        // For float formats, fall back to treating as bytes for SAD
        // This is a simplification; a production implementation would handle float properly
    }

    i32 bs = params.block_size;
    i32 sr = params.search_range;
    i32 step = params.step_size;

    i32 blocks_x = (w + bs - 1) / bs;
    i32 blocks_y = (h + bs - 1) / bs;

    std::vector<MotionVector> results;
    results.reserve(static_cast<size_t>(blocks_x) * blocks_y);

    f64 max_possible_sad = static_cast<f64>(bs) * bs * channels * 255.0;

    for (i32 by = 0; by < blocks_y; ++by) {
        for (i32 bx = 0; bx < blocks_x; ++bx) {
            i32 ref_x = bx * bs;
            i32 ref_y = by * bs;

            f64 best_sad = std::numeric_limits<f64>::max();
            i32 best_dx = 0;
            i32 best_dy = 0;

            // Search within range
            for (i32 dy = -sr; dy <= sr; dy += step) {
                for (i32 dx = -sr; dx <= sr; dx += step) {
                    i32 tgt_x = ref_x + dx;
                    i32 tgt_y = ref_y + dy;

                    // Skip if block would be entirely out of bounds
                    if (tgt_x + bs <= 0 || tgt_x >= w || tgt_y + bs <= 0 || tgt_y >= h)
                        continue;

                    f64 sad = compute_sad(reference, ref_x, ref_y, target, tgt_x, tgt_y, bs, channels);
                    if (sad < best_sad) {
                        best_sad = sad;
                        best_dx = dx;
                        best_dy = dy;
                    }
                }
            }

            MotionVector mv;
            mv.displacement = algo::Vec2(static_cast<f32>(best_dx), static_cast<f32>(best_dy));
            mv.confidence = (max_possible_sad > 0.0)
                ? static_cast<f32>(1.0 - best_sad / max_possible_sad)
                : 1.0f;
            mv.block_x = bx;
            mv.block_y = by;
            results.push_back(mv);
        }
    }

    return results;
}

algo::Vec2 compute_global_motion(const std::vector<MotionVector>& vectors) {
    if (vectors.empty()) return algo::Vec2(0.0f, 0.0f);

    f64 sum_x = 0.0;
    f64 sum_y = 0.0;
    f64 sum_w = 0.0;

    for (const auto& mv : vectors) {
        f64 w = static_cast<f64>(mv.confidence);
        sum_x += static_cast<f64>(mv.displacement.x) * w;
        sum_y += static_cast<f64>(mv.displacement.y) * w;
        sum_w += w;
    }

    if (sum_w <= 0.0) return algo::Vec2(0.0f, 0.0f);

    return algo::Vec2(
        static_cast<f32>(sum_x / sum_w),
        static_cast<f32>(sum_y / sum_w));
}

void refine_subpixel(std::vector<MotionVector>& vectors,
                     const img::Image& reference,
                     const img::Image& target)
{
    if (reference.width() != target.width() || reference.height() != target.height())
        return;
    if (reference.format() != target.format())
        return;

    i32 w = reference.width();
    i32 h = reference.height();
    const auto& info = reference.format_info();
    i32 channels = info.channels;

    // We need a block_size to evaluate SAD around each vector.
    // Infer from the grid: assume uniform grid, use spacing between first two blocks.
    i32 block_size = 16; // default fallback
    if (vectors.size() >= 2) {
        // Try to infer from block coordinates
        if (vectors[0].block_x != vectors[1].block_x) {
            block_size = std::abs(vectors[1].block_x - vectors[0].block_x);
            // block_x is in block units, so block_size is the pixel size
            // Actually block_x is block index, so we need the pixel stride
        }
    }
    // Use a reasonable default; the caller's block_size is encoded in the grid spacing
    // We'll compute it from the image width and number of blocks per row
    {
        i32 max_bx = 0;
        for (const auto& mv : vectors) {
            if (mv.block_x > max_bx) max_bx = mv.block_x;
        }
        if (max_bx > 0) {
            block_size = w / (max_bx + 1);
            if (block_size < 4) block_size = 4;
        }
    }

    for (auto& mv : vectors) {
        i32 ref_x = mv.block_x * block_size;
        i32 ref_y = mv.block_y * block_size;
        i32 int_dx = static_cast<i32>(std::round(mv.displacement.x));
        i32 int_dy = static_cast<i32>(std::round(mv.displacement.y));

        // Evaluate SAD at 9 positions: center + 8 neighbors
        f64 sad[3][3]; // sad[dy+1][dx+1]
        for (i32 oy = -1; oy <= 1; ++oy) {
            for (i32 ox = -1; ox <= 1; ++ox) {
                i32 tgt_x = ref_x + int_dx + ox;
                i32 tgt_y = ref_y + int_dy + oy;

                f64 s = 0.0;
                for (i32 by = 0; by < block_size; ++by) {
                    i32 ry = ref_y + by;
                    i32 ty = tgt_y + by;
                    if (ry < 0 || ry >= h || ty < 0 || ty >= h) continue;
                    const u8* ref_row = reference.row(ry);
                    const u8* tgt_row = target.row(ty);

                    for (i32 bx = 0; bx < block_size; ++bx) {
                        i32 rx = ref_x + bx;
                        i32 tx = tgt_x + bx;
                        if (rx < 0 || rx >= w || tx < 0 || tx >= w) continue;

                        const u8* rp = ref_row + rx * info.bytes_per_pixel;
                        const u8* tp = tgt_row + tx * info.bytes_per_pixel;
                        for (i32 c = 0; c < channels; ++c) {
                            s += std::abs(static_cast<f64>(rp[c]) - static_cast<f64>(tp[c]));
                        }
                    }
                }
                sad[oy + 1][ox + 1] = s;
            }
        }

        // Fit 2D parabola to find sub-pixel minimum
        // For x-axis: fit parabola through sad[1][0], sad[1][1], sad[1][2]
        // Minimum at dx_sub = (left - right) / (2 * (left - 2*center + right))
        f64 cx = sad[1][1]; // center
        f64 lx = sad[1][0]; // left
        f64 rx_val = sad[1][2]; // right

        f32 sub_dx = 0.0f;
        f64 denom_x = 2.0 * (lx - 2.0 * cx + rx_val);
        if (std::abs(denom_x) > 1e-10) {
            sub_dx = static_cast<f32>((lx - rx_val) / denom_x);
            sub_dx = algo::clamp(sub_dx, -0.5f, 0.5f);
        }

        // For y-axis: fit parabola through sad[0][1], sad[1][1], sad[2][1]
        f64 ty_val = sad[0][1]; // top
        f64 by_val = sad[2][1]; // bottom

        f32 sub_dy = 0.0f;
        f64 denom_y = 2.0 * (ty_val - 2.0 * cx + by_val);
        if (std::abs(denom_y) > 1e-10) {
            sub_dy = static_cast<f32>((ty_val - by_val) / denom_y);
            sub_dy = algo::clamp(sub_dy, -0.5f, 0.5f);
        }

        mv.displacement.x = static_cast<f32>(int_dx) + sub_dx;
        mv.displacement.y = static_cast<f32>(int_dy) + sub_dy;
    }
}

// Downsample an image by 2x (simple 2x2 averaging, produces RGBA8)
static std::shared_ptr<img::Image> downsample_image_2x(const img::Image& src) {
    i32 sw = src.width();
    i32 sh = src.height();
    i32 dw = std::max(sw / 2, 1);
    i32 dh = std::max(sh / 2, 1);

    auto result = img::Image::create(dw, dh, src.format());
    if (!result.ok()) return nullptr;
    auto dst = result.value();

    const auto& info = src.format_info();
    i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < dh; ++y) {
        u8* dst_row = dst->row(y);
        for (i32 x = 0; x < dw; ++x) {
            i32 sx0 = x * 2;
            i32 sy0 = y * 2;

            for (i32 c = 0; c < bpp; ++c) {
                i32 sum = 0;
                i32 count = 0;
                for (i32 dy = 0; dy < 2; ++dy) {
                    for (i32 dx = 0; dx < 2; ++dx) {
                        i32 px = algo::clamp(sx0 + dx, 0, sw - 1);
                        i32 py = algo::clamp(sy0 + dy, 0, sh - 1);
                        sum += src.row(py)[px * bpp + c];
                        ++count;
                    }
                }
                dst_row[x * bpp + c] = static_cast<u8>(sum / count);
            }
        }
    }
    return dst;
}

Result<std::vector<MotionVector>> estimate_motion_hierarchical(
    const img::Image& reference,
    const img::Image& target,
    i32 levels,
    const MotionEstimationParams& params)
{
    if (reference.width() != target.width() || reference.height() != target.height())
        return Status::invalid_argument("Reference and target must have same dimensions", "video.motion");

    if (reference.format() != target.format())
        return Status::invalid_argument("Reference and target must have same pixel format", "video.motion");

    levels = algo::clamp(levels, 1, 6);

    // Limit levels so smallest dimension >= 2 * block_size
    i32 min_dim = std::min(reference.width(), reference.height());
    while (levels > 1 && (min_dim >> (levels - 1)) < params.block_size * 2) {
        --levels;
    }

    // Build image pyramids
    struct PyramidLevel {
        std::shared_ptr<img::Image> ref;
        std::shared_ptr<img::Image> tgt;
    };

    std::vector<PyramidLevel> pyramid(static_cast<size_t>(levels));
    // Level 0 = original (we clone to hold shared_ptr)
    pyramid[0].ref = reference.clone();
    pyramid[0].tgt = target.clone();

    for (i32 l = 1; l < levels; ++l) {
        pyramid[l].ref = downsample_image_2x(*pyramid[l - 1].ref);
        pyramid[l].tgt = downsample_image_2x(*pyramid[l - 1].tgt);
        if (!pyramid[l].ref || !pyramid[l].tgt)
            return Status::internal("Failed to build image pyramid", "video.motion");
    }

    // Start from coarsest level
    std::vector<MotionVector> vectors;

    for (i32 l = levels - 1; l >= 0; --l) {
        auto& ref_img = *pyramid[l].ref;
        auto& tgt_img = *pyramid[l].tgt;
        i32 lw = ref_img.width();
        i32 lh = ref_img.height();

        i32 bs = params.block_size;
        i32 blocks_x = (lw + bs - 1) / bs;
        i32 blocks_y = (lh + bs - 1) / bs;

        // Adjust search range: at coarsest level use full range, at finer levels use smaller
        MotionEstimationParams level_params = params;
        if (l < levels - 1) {
            // At finer levels, we have a good initial estimate, so reduce search range
            level_params.search_range = std::max(params.search_range / (1 << (levels - 1 - l)), 2);
        }

        if (l == levels - 1) {
            // Coarsest level: full search
            auto result = estimate_motion(ref_img, tgt_img, level_params);
            if (!result.ok()) return result.error();
            vectors = std::move(result.value());
        } else {
            // Finer level: use upscaled vectors from previous level as initial estimates
            // Previous level had different block grid; map vectors to current level
            std::vector<MotionVector> new_vectors;
            new_vectors.reserve(static_cast<size_t>(blocks_x) * blocks_y);

            // Build a lookup from previous level vectors
            i32 prev_lw = pyramid[l + 1].ref->width();
            i32 prev_bs = bs; // same block_size
            i32 prev_blocks_x = (prev_lw + prev_bs - 1) / prev_bs;

            for (i32 by = 0; by < blocks_y; ++by) {
                for (i32 bx = 0; bx < blocks_x; ++bx) {
                    // Map this block to the coarser level
                    i32 prev_bx = bx / 2;
                    i32 prev_by = by / 2;
                    i32 prev_idx = prev_by * prev_blocks_x + prev_bx;

                    // Get initial estimate from coarser level, scaled by 2
                    algo::Vec2 init_disp(0.0f, 0.0f);
                    if (prev_idx >= 0 && prev_idx < static_cast<i32>(vectors.size())) {
                        init_disp = vectors[prev_idx].displacement * 2.0f;
                    }

                    i32 ref_x = bx * bs;
                    i32 ref_y = by * bs;
                    i32 init_dx = static_cast<i32>(std::round(init_disp.x));
                    i32 init_dy = static_cast<i32>(std::round(init_disp.y));

                    // Local search around the initial estimate
                    i32 sr = level_params.search_range;
                    i32 step = level_params.step_size;
                    const auto& info = ref_img.format_info();
                    i32 channels = info.channels;

                    f64 best_sad = std::numeric_limits<f64>::max();
                    i32 best_dx = init_dx;
                    i32 best_dy = init_dy;

                    for (i32 dy = init_dy - sr; dy <= init_dy + sr; dy += step) {
                        for (i32 dx = init_dx - sr; dx <= init_dx + sr; dx += step) {
                            i32 tgt_x = ref_x + dx;
                            i32 tgt_y = ref_y + dy;
                            if (tgt_x + bs <= 0 || tgt_x >= lw || tgt_y + bs <= 0 || tgt_y >= lh)
                                continue;

                            f64 sad = compute_sad(ref_img, ref_x, ref_y, tgt_img, tgt_x, tgt_y, bs, channels);
                            if (sad < best_sad) {
                                best_sad = sad;
                                best_dx = dx;
                                best_dy = dy;
                            }
                        }
                    }

                    f64 max_possible_sad = static_cast<f64>(bs) * bs * channels * 255.0;
                    MotionVector mv;
                    mv.displacement = algo::Vec2(static_cast<f32>(best_dx), static_cast<f32>(best_dy));
                    mv.confidence = (max_possible_sad > 0.0)
                        ? static_cast<f32>(1.0 - best_sad / max_possible_sad)
                        : 1.0f;
                    mv.block_x = bx;
                    mv.block_y = by;
                    new_vectors.push_back(mv);
                }
            }
            vectors = std::move(new_vectors);
        }
    }

    // Apply sub-pixel refinement at the finest level
    refine_subpixel(vectors, reference, target);

    return vectors;
}

} // namespace hola::video
