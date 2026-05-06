#include "hola/cv/descriptors.h"
#include "hola/cv/tracker.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <bit>

namespace hola::cv {

// ---- helpers ----

static f32 read_gray_clamped(const img::Image& img, i32 x, i32 y) {
    x = std::clamp(x, 0, img.width() - 1);
    y = std::clamp(y, 0, img.height() - 1);
    const f32* row = reinterpret_cast<const f32*>(img.row(y));
    return row[x * 4];
}

static Result<std::shared_ptr<img::Image>> ensure_gray(const img::Image& image) {
    if (image.format() == PixelFormat::RGBA32F) {
        return std::shared_ptr<img::Image>(image.clone());
    }
    auto conv = img::convert(image, PixelFormat::RGBA32F);
    if (!conv.ok()) return conv.error();
    return to_grayscale(*conv.value());
}

// Pre-computed 256 point pairs for BRIEF descriptor.
// Each pair is (dx1, dy1, dx2, dy2) relative to patch center.
// Generated deterministically using a simple LCG.
struct PointPair {
    i8 dx1, dy1, dx2, dy2;
};

static const std::array<PointPair, 256>& get_brief_pairs(i32 half_patch) {
    static std::array<PointPair, 256> pairs{};
    static bool initialized = false;
    static i32 cached_half = 0;

    if (!initialized || cached_half != half_patch) {
        // Deterministic LCG-based generation
        u32 state = 0x12345678u;
        auto next_i8 = [&]() -> i8 {
            state = state * 1103515245u + 12345u;
            i32 val = static_cast<i32>((state >> 16) & 0x7FFF);
            return static_cast<i8>((val % (2 * half_patch + 1)) - half_patch);
        };

        for (i32 i = 0; i < 256; ++i) {
            pairs[i].dx1 = next_i8();
            pairs[i].dy1 = next_i8();
            pairs[i].dx2 = next_i8();
            pairs[i].dy2 = next_i8();
        }
        initialized = true;
        cached_half = half_patch;
    }
    return pairs;
}

// ---- Descriptor::distance (Hamming) ----

i32 Descriptor::distance(const Descriptor& other) const {
    i32 dist = 0;
    for (i32 i = 0; i < 32; ++i) {
        u8 xor_val = data[i] ^ other.data[i];
        dist += std::popcount(static_cast<unsigned>(xor_val));
    }
    return dist;
}

// ---- compute_descriptors ----

Result<std::vector<Descriptor>> compute_descriptors(
    const img::Image& grayscale,
    const std::vector<Feature>& features,
    i32 patch_size)
{
    auto gray_res = ensure_gray(grayscale);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();
    i32 half_patch = patch_size / 2;

    const auto& pairs = get_brief_pairs(half_patch);

    std::vector<Descriptor> descriptors;
    descriptors.reserve(features.size());

    for (const auto& feat : features) {
        i32 cx = static_cast<i32>(std::round(feat.position.x));
        i32 cy = static_cast<i32>(std::round(feat.position.y));

        // Skip features too close to border
        if (cx < half_patch || cx >= w - half_patch ||
            cy < half_patch || cy >= h - half_patch) {
            Descriptor d{};
            descriptors.push_back(d);
            continue;
        }

        Descriptor d{};
        for (i32 i = 0; i < 256; ++i) {
            f32 v1 = read_gray_clamped(*src, cx + pairs[i].dx1, cy + pairs[i].dy1);
            f32 v2 = read_gray_clamped(*src, cx + pairs[i].dx2, cy + pairs[i].dy2);

            if (v1 < v2) {
                i32 byte_idx = i / 8;
                i32 bit_idx = i % 8;
                d.data[byte_idx] |= (1u << bit_idx);
            }
        }
        descriptors.push_back(d);
    }

    return descriptors;
}

// ---- match_brute_force ----

std::vector<Match> match_brute_force(
    const std::vector<Descriptor>& query,
    const std::vector<Descriptor>& train)
{
    std::vector<Match> matches;
    if (train.empty()) return matches;
    matches.reserve(query.size());

    for (i32 qi = 0; qi < static_cast<i32>(query.size()); ++qi) {
        i32 best_idx = 0;
        i32 best_dist = query[qi].distance(train[0]);

        for (i32 ti = 1; ti < static_cast<i32>(train.size()); ++ti) {
            i32 d = query[qi].distance(train[ti]);
            if (d < best_dist) {
                best_dist = d;
                best_idx = ti;
            }
        }

        Match m;
        m.query_idx = qi;
        m.train_idx = best_idx;
        m.distance = best_dist;
        matches.push_back(m);
    }

    return matches;
}

// ---- match_ratio_test ----

std::vector<Match> match_ratio_test(
    const std::vector<Descriptor>& query,
    const std::vector<Descriptor>& train,
    f32 ratio_threshold)
{
    std::vector<Match> matches;
    if (train.size() < 2) return matches;

    for (i32 qi = 0; qi < static_cast<i32>(query.size()); ++qi) {
        i32 best_idx = -1;
        i32 best_dist = std::numeric_limits<i32>::max();
        i32 second_dist = std::numeric_limits<i32>::max();

        for (i32 ti = 0; ti < static_cast<i32>(train.size()); ++ti) {
            i32 d = query[qi].distance(train[ti]);
            if (d < best_dist) {
                second_dist = best_dist;
                best_dist = d;
                best_idx = ti;
            } else if (d < second_dist) {
                second_dist = d;
            }
        }

        if (best_idx < 0 || second_dist == 0) continue;

        f32 ratio = static_cast<f32>(best_dist) / static_cast<f32>(second_dist);
        if (ratio < ratio_threshold) {
            Match m;
            m.query_idx = qi;
            m.train_idx = best_idx;
            m.distance = best_dist;
            matches.push_back(m);
        }
    }

    return matches;
}

// ---- filter_matches_ransac ----

std::vector<Match> filter_matches_ransac(
    const std::vector<Match>& matches,
    const std::vector<Feature>& query_features,
    const std::vector<Feature>& train_features,
    f32 threshold)
{
    if (matches.size() < 4) return matches;

    // Build point correspondences
    std::vector<algo::Vec2> src_pts, dst_pts;
    src_pts.reserve(matches.size());
    dst_pts.reserve(matches.size());

    for (const auto& m : matches) {
        src_pts.push_back(query_features[m.query_idx].position);
        dst_pts.push_back(train_features[m.train_idx].position);
    }

    auto h_res = find_homography(src_pts, dst_pts, threshold, 1000);
    if (!h_res.ok()) return matches;

    const auto& hr = h_res.value();
    std::vector<Match> filtered;
    for (size_t i = 0; i < matches.size(); ++i) {
        if (hr.inliers[i]) {
            filtered.push_back(matches[i]);
        }
    }

    return filtered;
}

} // namespace hola::cv
