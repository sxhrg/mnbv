#include "hola/cv/segmentation.h"
#include "hola/cv/features.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <vector>
#include <unordered_map>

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

// Ensure input is RGBA32F grayscale
static Result<std::shared_ptr<img::Image>> ensure_gray(const img::Image& image) {
    if (image.format() == PixelFormat::RGBA32F) {
        return std::shared_ptr<img::Image>(image.clone());
    }
    auto conv = img::convert(image, PixelFormat::RGBA32F);
    if (!conv.ok()) return conv.error();
    return to_grayscale(*conv.value());
}

// ---- threshold ----

Result<std::shared_ptr<img::Image>> threshold(
    const img::Image& grayscale, f32 thresh, bool invert)
{
    auto gray_res = ensure_gray(grayscale);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();

    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = read_r(*src, x, y);
            bool above = v >= thresh;
            if (invert) above = !above;
            write_rgba(*dst, x, y, above ? 1.0f : 0.0f);
        }
    }
    return dst;
}

// ---- otsu_threshold ----

Result<f32> otsu_threshold(const img::Image& grayscale) {
    auto gray_res = ensure_gray(grayscale);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();
    i32 total = w * h;
    if (total == 0) {
        return Status::invalid_argument("empty image", "cv");
    }

    // Build histogram (256 bins, values mapped from [0,1] to [0,255])
    constexpr i32 bins = 256;
    std::vector<i32> hist(bins, 0);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = std::clamp(read_r(*src, x, y), 0.0f, 1.0f);
            i32 bin = std::min(static_cast<i32>(v * 255.0f + 0.5f), 255);
            hist[bin]++;
        }
    }

    // Otsu: find threshold that maximizes between-class variance
    f32 sum_total = 0.0f;
    for (i32 i = 0; i < bins; ++i) {
        sum_total += static_cast<f32>(i) * static_cast<f32>(hist[i]);
    }

    f32 sum_bg = 0.0f;
    i32 weight_bg = 0;
    f32 max_variance = 0.0f;
    i32 best_t = 0;

    for (i32 t = 0; t < bins; ++t) {
        weight_bg += hist[t];
        if (weight_bg == 0) continue;

        i32 weight_fg = total - weight_bg;
        if (weight_fg == 0) break;

        sum_bg += static_cast<f32>(t) * static_cast<f32>(hist[t]);
        f32 mean_bg = sum_bg / static_cast<f32>(weight_bg);
        f32 mean_fg = (sum_total - sum_bg) / static_cast<f32>(weight_fg);

        f32 diff = mean_bg - mean_fg;
        f32 variance = static_cast<f32>(weight_bg) * static_cast<f32>(weight_fg) * diff * diff;

        if (variance > max_variance) {
            max_variance = variance;
            best_t = t;
        }
    }

    return static_cast<f32>(best_t) / 255.0f;
}

// ---- find_connected_components (two-pass with union-find) ----

namespace {

struct UnionFind {
    std::vector<i32> parent;
    std::vector<i32> rank;

    explicit UnionFind(i32 n) : parent(n), rank(n, 0) {
        std::iota(parent.begin(), parent.end(), 0);
    }

    i32 find(i32 x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]]; // path compression
            x = parent[x];
        }
        return x;
    }

    void unite(i32 a, i32 b) {
        a = find(a);
        b = find(b);
        if (a == b) return;
        if (rank[a] < rank[b]) std::swap(a, b);
        parent[b] = a;
        if (rank[a] == rank[b]) ++rank[a];
    }
};

} // anonymous namespace

Result<std::vector<ConnectedComponent>> find_connected_components(
    const img::Image& binary_mask, i32 min_size)
{
    auto gray_res = ensure_gray(binary_mask);
    if (!gray_res.ok()) return gray_res.error();
    auto src = gray_res.value();

    i32 w = src->width();
    i32 h = src->height();

    // Label image
    std::vector<i32> labels(w * h, 0);
    i32 next_label = 1;
    UnionFind uf(w * h + 1);

    // First pass
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = read_r(*src, x, y);
            if (v < 0.5f) continue; // background

            i32 left = (x > 0) ? labels[y * w + (x - 1)] : 0;
            i32 above = (y > 0) ? labels[(y - 1) * w + x] : 0;

            if (left == 0 && above == 0) {
                labels[y * w + x] = next_label++;
            } else if (left != 0 && above == 0) {
                labels[y * w + x] = left;
            } else if (left == 0 && above != 0) {
                labels[y * w + x] = above;
            } else {
                // Both have labels
                labels[y * w + x] = std::min(left, above);
                if (left != above) {
                    uf.unite(left, above);
                }
            }
        }
    }

    // Second pass: resolve labels
    std::unordered_map<i32, i32> label_map;
    i32 final_label = 0;

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32& lbl = labels[y * w + x];
            if (lbl == 0) continue;
            lbl = uf.find(lbl);
            if (label_map.find(lbl) == label_map.end()) {
                label_map[lbl] = ++final_label;
            }
            lbl = label_map[lbl];
        }
    }

    // Gather component statistics
    std::vector<ConnectedComponent> components(final_label);
    for (i32 i = 0; i < final_label; ++i) {
        components[i].label = i + 1;
        components[i].bbox_x = w;
        components[i].bbox_y = h;
    }

    // Track bounding box max separately
    std::vector<i32> bbox_max_x(final_label, 0);
    std::vector<i32> bbox_max_y(final_label, 0);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32 lbl = labels[y * w + x];
            if (lbl == 0) continue;
            i32 idx = lbl - 1;
            auto& c = components[idx];
            c.pixel_count++;
            c.center_x += static_cast<f32>(x);
            c.center_y += static_cast<f32>(y);
            if (x < c.bbox_x) c.bbox_x = x;
            if (y < c.bbox_y) c.bbox_y = y;
            if (x > bbox_max_x[idx]) bbox_max_x[idx] = x;
            if (y > bbox_max_y[idx]) bbox_max_y[idx] = y;
        }
    }

    // Finalize
    for (i32 i = 0; i < final_label; ++i) {
        auto& c = components[i];
        if (c.pixel_count > 0) {
            c.center_x /= static_cast<f32>(c.pixel_count);
            c.center_y /= static_cast<f32>(c.pixel_count);
        }
        c.bbox_w = bbox_max_x[i] - c.bbox_x + 1;
        c.bbox_h = bbox_max_y[i] - c.bbox_y + 1;
    }

    // Filter by min_size
    std::vector<ConnectedComponent> result;
    for (auto& c : components) {
        if (c.pixel_count >= min_size) {
            result.push_back(c);
        }
    }

    return result;
}

// ---- detect_edges (simplified Canny) ----

Result<std::shared_ptr<img::Image>> detect_edges(
    const img::Image& grayscale, f32 low_threshold, f32 high_threshold)
{
    // Step 1: Gaussian blur
    auto blur_res = gaussian_blur(grayscale, 1.4f);
    if (!blur_res.ok()) return blur_res.error();
    auto blurred = blur_res.value();

    i32 w = blurred->width();
    i32 h = blurred->height();

    // Step 2: Sobel gradients
    auto gx_res = sobel_x(*blurred);
    if (!gx_res.ok()) return gx_res.error();
    auto gy_res = sobel_y(*blurred);
    if (!gy_res.ok()) return gy_res.error();
    auto gx = gx_res.value();
    auto gy = gy_res.value();

    // Compute magnitude and direction
    std::vector<f32> mag(w * h);
    std::vector<f32> dir(w * h);
    f32 max_mag = 0.0f;

    for (i32 y = 0; y < h; ++y) {
        const f32* gxr = reinterpret_cast<const f32*>(gx->row(y));
        const f32* gyr = reinterpret_cast<const f32*>(gy->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 vx = gxr[x * 4];
            f32 vy = gyr[x * 4];
            f32 m = std::sqrt(vx * vx + vy * vy);
            mag[y * w + x] = m;
            dir[y * w + x] = std::atan2(vy, vx);
            if (m > max_mag) max_mag = m;
        }
    }

    // Normalize magnitude to [0, 1]
    if (max_mag > 0.0f) {
        f32 inv = 1.0f / max_mag;
        for (auto& m : mag) m *= inv;
    }

    // Step 3: Non-maximum suppression
    std::vector<f32> nms(w * h, 0.0f);

    for (i32 y = 1; y < h - 1; ++y) {
        for (i32 x = 1; x < w - 1; ++x) {
            f32 m = mag[y * w + x];
            f32 angle = dir[y * w + x];

            // Quantize angle to 4 directions
            // 0: horizontal (compare left/right)
            // 1: diagonal 45 (compare top-right/bottom-left)
            // 2: vertical (compare top/bottom)
            // 3: diagonal 135 (compare top-left/bottom-right)
            f32 a = std::fmod(angle + 3.14159265f, 3.14159265f); // [0, pi)
            i32 q;
            if (a < 0.3927f || a >= 2.7489f) q = 0;
            else if (a < 1.1781f) q = 1;
            else if (a < 1.9635f) q = 2;
            else q = 3;

            f32 n1, n2;
            switch (q) {
                case 0: n1 = mag[y * w + (x - 1)]; n2 = mag[y * w + (x + 1)]; break;
                case 1: n1 = mag[(y - 1) * w + (x + 1)]; n2 = mag[(y + 1) * w + (x - 1)]; break;
                case 2: n1 = mag[(y - 1) * w + x]; n2 = mag[(y + 1) * w + x]; break;
                default: n1 = mag[(y - 1) * w + (x - 1)]; n2 = mag[(y + 1) * w + (x + 1)]; break;
            }

            if (m >= n1 && m >= n2) {
                nms[y * w + x] = m;
            }
        }
    }

    // Step 4: Hysteresis thresholding
    // Mark strong and weak edges
    constexpr u8 STRONG = 2;
    constexpr u8 WEAK = 1;
    std::vector<u8> edge_map(w * h, 0);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = nms[y * w + x];
            if (v >= high_threshold) edge_map[y * w + x] = STRONG;
            else if (v >= low_threshold) edge_map[y * w + x] = WEAK;
        }
    }

    // Connect weak edges to strong edges
    bool changed = true;
    while (changed) {
        changed = false;
        for (i32 y = 1; y < h - 1; ++y) {
            for (i32 x = 1; x < w - 1; ++x) {
                if (edge_map[y * w + x] != WEAK) continue;
                // Check 8-neighbors for strong edge
                bool has_strong = false;
                for (i32 dy = -1; dy <= 1 && !has_strong; ++dy) {
                    for (i32 dx = -1; dx <= 1 && !has_strong; ++dx) {
                        if (dx == 0 && dy == 0) continue;
                        if (edge_map[(y + dy) * w + (x + dx)] == STRONG) {
                            has_strong = true;
                        }
                    }
                }
                if (has_strong) {
                    edge_map[y * w + x] = STRONG;
                    changed = true;
                }
            }
        }
    }

    // Build output image
    auto dst_res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!dst_res.ok()) return dst_res.error();
    auto dst = dst_res.value();

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 v = (edge_map[y * w + x] == STRONG) ? 1.0f : 0.0f;
            write_rgba(*dst, x, y, v);
        }
    }

    return dst;
}

} // namespace hola::cv
