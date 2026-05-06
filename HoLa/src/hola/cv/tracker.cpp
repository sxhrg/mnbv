#include "hola/cv/tracker.h"
#include "hola/img/convert.h"
#include "hola/img/sampling.h"
#include <cmath>
#include <algorithm>
#include <random>

namespace hola::cv {

static std::shared_ptr<img::Image> downsample_2x(const img::Image& src) {
    i32 sw = src.width();
    i32 sh = src.height();
    i32 dw = std::max(1, sw / 2);
    i32 dh = std::max(1, sh / 2);

    auto res = img::Image::create(dw, dh, PixelFormat::RGBA32F);
    if (!res.ok()) return nullptr;
    auto dst = res.value();

    for (i32 y = 0; y < dh; ++y) {
        for (i32 x = 0; x < dw; ++x) {
            f32 fx = (static_cast<f32>(x) + 0.5f) * 2.0f - 0.5f;
            f32 fy = (static_cast<f32>(y) + 0.5f) * 2.0f - 0.5f;
            f32 v = img::sample_bilinear_channel(src, fx, fy, 0);
            f32* dp = reinterpret_cast<f32*>(dst->row(y));
            dp[x * 4 + 0] = v;
            dp[x * 4 + 1] = v;
            dp[x * 4 + 2] = v;
            dp[x * 4 + 3] = 1.0f;
        }
    }
    return dst;
}

// ---- build_pyramid ----

std::vector<std::shared_ptr<img::Image>> build_pyramid(
    const img::Image& image, i32 levels)
{
    std::vector<std::shared_ptr<img::Image>> pyramid;
    if (levels < 1) levels = 1;

    // Level 0: ensure RGBA32F grayscale
    std::shared_ptr<img::Image> level0;
    if (image.format() == PixelFormat::RGBA32F) {
        level0 = image.clone();
    } else {
        auto gray = to_grayscale(image);
        if (gray.ok()) {
            level0 = gray.value();
        } else {
            return pyramid;
        }
    }
    pyramid.push_back(level0);

    for (i32 i = 1; i < levels; ++i) {
        auto down = downsample_2x(*pyramid.back());
        if (!down) break;
        pyramid.push_back(down);
    }
    return pyramid;
}

// ---- track_points_lk ----

Result<std::vector<TrackedPoint>> track_points_lk(
    const img::Image& prev_image,
    const img::Image& next_image,
    const std::vector<algo::Vec2>& points,
    const LKParams& params)
{
    if (points.empty()) {
        return std::vector<TrackedPoint>{};
    }

    // Build pyramids
    auto prev_pyr = build_pyramid(prev_image, params.pyramid_levels);
    auto next_pyr = build_pyramid(next_image, params.pyramid_levels);

    if (prev_pyr.empty() || next_pyr.empty()) {
        return Status::internal("failed to build image pyramids", "cv");
    }

    i32 num_levels = static_cast<i32>(std::min(prev_pyr.size(), next_pyr.size()));
    i32 half_win = params.window_size / 2;

    std::vector<TrackedPoint> results(points.size());

    for (size_t i = 0; i < points.size(); ++i) {
        algo::Vec2 pt = points[i];
        algo::Vec2 flow(0.0f, 0.0f);

        TrackStatus status = TrackStatus::Tracked;
        f32 final_error = 0.0f;

        // Coarse to fine
        for (i32 level = num_levels - 1; level >= 0; --level) {
            f32 scale = 1.0f / static_cast<f32>(1 << level);
            algo::Vec2 scaled_pt = pt * scale;

            const auto& prev_img = *prev_pyr[level];
            const auto& next_img = *next_pyr[level];
            i32 pw = prev_img.width();
            i32 ph = prev_img.height();

            // Check bounds
            if (scaled_pt.x < 0 || scaled_pt.x >= pw || scaled_pt.y < 0 || scaled_pt.y >= ph) {
                status = TrackStatus::OutOfBounds;
                break;
            }

            // Iterative Lucas-Kanade at this level
            f32 gx_sum = 0, gy_sum = 0;
            algo::Vec2 delta(0.0f, 0.0f);

            for (i32 iter = 0; iter < params.max_iterations; ++iter) {
                // Compute structure tensor and mismatch vector over window
                f32 sum_ixx = 0, sum_iyy = 0, sum_ixy = 0;
                f32 sum_itx = 0, sum_ity = 0;

                for (i32 wy = -half_win; wy <= half_win; ++wy) {
                    for (i32 wx = -half_win; wx <= half_win; ++wx) {
                        f32 px = scaled_pt.x + static_cast<f32>(wx);
                        f32 py = scaled_pt.y + static_cast<f32>(wy);

                        // Gradient from prev image
                        f32 ix = (img::sample_bilinear_channel(prev_img, px + 1.0f, py, 0) -
                                  img::sample_bilinear_channel(prev_img, px - 1.0f, py, 0)) * 0.5f;
                        f32 iy = (img::sample_bilinear_channel(prev_img, px, py + 1.0f, 0) -
                                  img::sample_bilinear_channel(prev_img, px, py - 1.0f, 0)) * 0.5f;

                        // Temporal difference
                        f32 prev_val = img::sample_bilinear_channel(prev_img, px, py, 0);
                        f32 next_val = img::sample_bilinear_channel(next_img,
                                                                    px + flow.x * scale + delta.x,
                                                                    py + flow.y * scale + delta.y,
                                                                    0);
                        f32 it = next_val - prev_val;

                        sum_ixx += ix * ix;
                        sum_iyy += iy * iy;
                        sum_ixy += ix * iy;
                        sum_itx += ix * it;
                        sum_ity += iy * it;
                    }
                }

                // Solve 2x2 system: [Ixx Ixy; Ixy Iyy] * [dx; dy] = -[Itx; Ity]
                f32 det = sum_ixx * sum_iyy - sum_ixy * sum_ixy;
                if (std::abs(det) < 1e-10f) {
                    status = TrackStatus::Lost;
                    break;
                }

                f32 inv_det = 1.0f / det;
                f32 dx = -(sum_iyy * sum_itx - sum_ixy * sum_ity) * inv_det;
                f32 dy = -(sum_ixx * sum_ity - sum_ixy * sum_itx) * inv_det;

                delta.x += dx;
                delta.y += dy;

                if (dx * dx + dy * dy < params.epsilon * params.epsilon) {
                    break;
                }
            }

            if (status != TrackStatus::Tracked) break;

            // Propagate flow to next level
            flow.x = (flow.x * scale + delta.x) / scale;
            flow.y = (flow.y * scale + delta.y) / scale;
        }

        // Compute final error (SSD over window at level 0)
        if (status == TrackStatus::Tracked && !prev_pyr.empty() && !next_pyr.empty()) {
            algo::Vec2 dst_pt = pt + flow;
            i32 pw = prev_pyr[0]->width();
            i32 ph = prev_pyr[0]->height();
            if (dst_pt.x < 0 || dst_pt.x >= pw || dst_pt.y < 0 || dst_pt.y >= ph) {
                status = TrackStatus::OutOfBounds;
            } else {
                f32 ssd = 0.0f;
                i32 count = 0;
                for (i32 wy = -half_win; wy <= half_win; ++wy) {
                    for (i32 wx = -half_win; wx <= half_win; ++wx) {
                        f32 px = pt.x + static_cast<f32>(wx);
                        f32 py = pt.y + static_cast<f32>(wy);
                        f32 pv = img::sample_bilinear_channel(*prev_pyr[0], px, py, 0);
                        f32 nv = img::sample_bilinear_channel(
                            *next_pyr[0], px + flow.x, py + flow.y, 0);
                        f32 diff = pv - nv;
                        ssd += diff * diff;
                        ++count;
                    }
                }
                final_error = (count > 0) ? ssd / static_cast<f32>(count) : 0.0f;
            }
        }

        results[i].position = pt + flow;
        results[i].status = status;
        results[i].error = final_error;
    }

    return results;
}

// ---- find_homography (RANSAC + DLT) ----

// Compute homography from exactly 4 point correspondences using DLT
static bool compute_homography_dlt(
    const algo::Vec2 src[4], const algo::Vec2 dst[4], algo::Mat3& H)
{
    // Build 8x9 matrix A, solve Ah = 0 via simplified approach
    // For 4 points we get 8 equations in 9 unknowns
    // We use the last element as 1 and solve 8x8 system

    // Each correspondence gives 2 equations:
    // -x*h1 - y*h2 - h3 + x'*x*h7 + x'*y*h8 + x'*h9 = 0  (but rearranged)
    // Actually: set h9=1, solve for h1..h8

    // A * [h1..h8]^T = b
    f32 A[8][8];
    f32 b[8];

    for (i32 i = 0; i < 4; ++i) {
        f32 sx = src[i].x, sy = src[i].y;
        f32 dx = dst[i].x, dy = dst[i].y;

        // Row 2i: -sx -sy -1 0 0 0 dx*sx dx*sy = -dx
        A[2 * i][0] = sx;  A[2 * i][1] = sy;  A[2 * i][2] = 1.0f;
        A[2 * i][3] = 0;   A[2 * i][4] = 0;   A[2 * i][5] = 0;
        A[2 * i][6] = -dx * sx; A[2 * i][7] = -dx * sy;
        b[2 * i] = dx;

        // Row 2i+1: 0 0 0 -sx -sy -1 dy*sx dy*sy = -dy
        A[2 * i + 1][0] = 0;   A[2 * i + 1][1] = 0;   A[2 * i + 1][2] = 0;
        A[2 * i + 1][3] = sx;  A[2 * i + 1][4] = sy;  A[2 * i + 1][5] = 1.0f;
        A[2 * i + 1][6] = -dy * sx; A[2 * i + 1][7] = -dy * sy;
        b[2 * i + 1] = dy;
    }

    // Gaussian elimination with partial pivoting
    f32 aug[8][9];
    for (i32 i = 0; i < 8; ++i) {
        for (i32 j = 0; j < 8; ++j) aug[i][j] = A[i][j];
        aug[i][8] = b[i];
    }

    for (i32 col = 0; col < 8; ++col) {
        // Find pivot
        i32 max_row = col;
        f32 max_val = std::abs(aug[col][col]);
        for (i32 row = col + 1; row < 8; ++row) {
            if (std::abs(aug[row][col]) > max_val) {
                max_val = std::abs(aug[row][col]);
                max_row = row;
            }
        }
        if (max_val < 1e-12f) return false;

        // Swap rows
        if (max_row != col) {
            for (i32 j = 0; j < 9; ++j) std::swap(aug[col][j], aug[max_row][j]);
        }

        // Eliminate
        for (i32 row = col + 1; row < 8; ++row) {
            f32 factor = aug[row][col] / aug[col][col];
            for (i32 j = col; j < 9; ++j) {
                aug[row][j] -= factor * aug[col][j];
            }
        }
    }

    // Back substitution
    f32 h[8];
    for (i32 i = 7; i >= 0; --i) {
        h[i] = aug[i][8];
        for (i32 j = i + 1; j < 8; ++j) {
            h[i] -= aug[i][j] * h[j];
        }
        h[i] /= aug[i][i];
    }

    // Fill Mat3 (row-major)
    H.at(0, 0) = h[0]; H.at(0, 1) = h[1]; H.at(0, 2) = h[2];
    H.at(1, 0) = h[3]; H.at(1, 1) = h[4]; H.at(1, 2) = h[5];
    H.at(2, 0) = h[6]; H.at(2, 1) = h[7]; H.at(2, 2) = 1.0f;

    return true;
}

static algo::Vec2 apply_homography(const algo::Mat3& H, algo::Vec2 p) {
    f32 x = H.at(0, 0) * p.x + H.at(0, 1) * p.y + H.at(0, 2);
    f32 y = H.at(1, 0) * p.x + H.at(1, 1) * p.y + H.at(1, 2);
    f32 w = H.at(2, 0) * p.x + H.at(2, 1) * p.y + H.at(2, 2);
    if (std::abs(w) < 1e-12f) return {x, y};
    return {x / w, y / w};
}

Result<HomographyResult> find_homography(
    const std::vector<algo::Vec2>& src_points,
    const std::vector<algo::Vec2>& dst_points,
    f32 ransac_threshold,
    i32 max_iterations)
{
    if (src_points.size() != dst_points.size()) {
        return Status::invalid_argument("src and dst point counts must match", "cv");
    }
    if (src_points.size() < 4) {
        return Status::invalid_argument("need at least 4 point correspondences", "cv");
    }

    i32 n = static_cast<i32>(src_points.size());
    f32 thresh_sq = ransac_threshold * ransac_threshold;

    std::mt19937 rng(42); // deterministic seed
    std::uniform_int_distribution<i32> dist(0, n - 1);

    algo::Mat3 best_H = algo::Mat3::identity();
    i32 best_inlier_count = 0;
    std::vector<bool> best_inliers(n, false);

    for (i32 iter = 0; iter < max_iterations; ++iter) {
        // Pick 4 random distinct indices
        i32 idx[4];
        for (i32 k = 0; k < 4; ++k) {
            bool unique;
            do {
                idx[k] = dist(rng);
                unique = true;
                for (i32 j = 0; j < k; ++j) {
                    if (idx[j] == idx[k]) { unique = false; break; }
                }
            } while (!unique);
        }

        algo::Vec2 s[4], d[4];
        for (i32 k = 0; k < 4; ++k) {
            s[k] = src_points[idx[k]];
            d[k] = dst_points[idx[k]];
        }

        algo::Mat3 H;
        if (!compute_homography_dlt(s, d, H)) continue;

        // Count inliers
        i32 inlier_count = 0;
        std::vector<bool> inliers(n, false);
        for (i32 i = 0; i < n; ++i) {
            algo::Vec2 projected = apply_homography(H, src_points[i]);
            algo::Vec2 diff = projected - dst_points[i];
            if (diff.length_sq() < thresh_sq) {
                inliers[i] = true;
                ++inlier_count;
            }
        }

        if (inlier_count > best_inlier_count) {
            best_inlier_count = inlier_count;
            best_H = H;
            best_inliers = inliers;
        }
    }

    // Compute reprojection error over inliers
    f32 total_error = 0.0f;
    i32 inlier_count = 0;
    for (i32 i = 0; i < n; ++i) {
        if (best_inliers[i]) {
            algo::Vec2 projected = apply_homography(best_H, src_points[i]);
            total_error += (projected - dst_points[i]).length();
            ++inlier_count;
        }
    }

    HomographyResult result;
    result.matrix = best_H;
    result.inliers = best_inliers;
    result.reprojection_error = (inlier_count > 0) ? total_error / static_cast<f32>(inlier_count) : 0.0f;
    return result;
}

} // namespace hola::cv
