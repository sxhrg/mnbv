#include "hola/ai/segmentation.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <set>

namespace hola::ai {

// ---- segment_class_name ----
const char* segment_class_name(SegmentClass cls) {
    switch (cls) {
    case SegmentClass::Background: return "Background";
    case SegmentClass::Person:     return "Person";
    case SegmentClass::Face:       return "Face";
    case SegmentClass::Hair:       return "Hair";
    case SegmentClass::Sky:        return "Sky";
    case SegmentClass::Ground:     return "Ground";
    case SegmentClass::Building:   return "Building";
    case SegmentClass::Vehicle:    return "Vehicle";
    case SegmentClass::Animal:     return "Animal";
    case SegmentClass::Plant:      return "Plant";
    case SegmentClass::Water:      return "Water";
    case SegmentClass::Food:       return "Food";
    case SegmentClass::Furniture:  return "Furniture";
    case SegmentClass::Text:       return "Text";
    default:                       return "Unknown";
    }
}

// RGBA packed as u32 (R in low byte)
u32 segment_class_color(SegmentClass cls) {
    switch (cls) {
    case SegmentClass::Background: return 0xFF404040;
    case SegmentClass::Person:     return 0xFF4040FF; // red
    case SegmentClass::Face:       return 0xFF60B0FF; // orange
    case SegmentClass::Hair:       return 0xFF0080A0; // brown
    case SegmentClass::Sky:        return 0xFFFF8040; // blue
    case SegmentClass::Ground:     return 0xFF40A060; // green-brown
    case SegmentClass::Building:   return 0xFF808080; // gray
    case SegmentClass::Vehicle:    return 0xFFFFFF00; // cyan
    case SegmentClass::Animal:     return 0xFF00FFFF; // yellow
    case SegmentClass::Plant:      return 0xFF00C000; // green
    case SegmentClass::Water:      return 0xFFC06000; // dark blue
    case SegmentClass::Food:       return 0xFF4080FF; // orange-red
    case SegmentClass::Furniture:  return 0xFFA0A0C0; // light gray
    case SegmentClass::Text:       return 0xFFFFFFFF; // white
    default:                       return 0xFF800080; // purple
    }
}

// ---- SegmentationMask ----

std::shared_ptr<SegmentationMask> SegmentationMask::create(i32 width, i32 height) {
    if (width <= 0 || height <= 0) return nullptr;
    auto mask = std::shared_ptr<SegmentationMask>(new SegmentationMask());
    mask->width_ = width;
    mask->height_ = height;
    mask->data_.resize(width * height, static_cast<u8>(SegmentClass::Background));
    return mask;
}

SegmentClass SegmentationMask::at(i32 x, i32 y) const {
    if (x < 0 || x >= width_ || y < 0 || y >= height_)
        return SegmentClass::Background;
    return static_cast<SegmentClass>(data_[y * width_ + x]);
}

void SegmentationMask::set(i32 x, i32 y, SegmentClass cls) {
    if (x >= 0 && x < width_ && y >= 0 && y < height_)
        data_[y * width_ + x] = static_cast<u8>(cls);
}

std::shared_ptr<img::Image> SegmentationMask::class_mask(SegmentClass cls) const {
    auto result = img::Image::create(width_, height_, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    u8 target = static_cast<u8>(cls);
    for (i32 y = 0; y < height_; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < width_; ++x) {
            u8 val = (data_[y * width_ + x] == target) ? 255 : 0;
            row[x * 4 + 0] = val;
            row[x * 4 + 1] = val;
            row[x * 4 + 2] = val;
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

std::shared_ptr<img::Image> SegmentationMask::to_color_image() const {
    auto result = img::Image::create(width_, height_, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    for (i32 y = 0; y < height_; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < width_; ++x) {
            u32 color = segment_class_color(static_cast<SegmentClass>(data_[y * width_ + x]));
            row[x * 4 + 0] = static_cast<u8>(color & 0xFF);
            row[x * 4 + 1] = static_cast<u8>((color >> 8) & 0xFF);
            row[x * 4 + 2] = static_cast<u8>((color >> 16) & 0xFF);
            row[x * 4 + 3] = static_cast<u8>((color >> 24) & 0xFF);
        }
    }
    return img;
}

std::vector<SegmentClass> SegmentationMask::present_classes() const {
    std::set<u8> seen;
    for (auto v : data_) seen.insert(v);
    std::vector<SegmentClass> result;
    result.reserve(seen.size());
    for (auto v : seen) result.push_back(static_cast<SegmentClass>(v));
    return result;
}

std::unordered_map<SegmentClass, i32> SegmentationMask::class_histogram() const {
    std::unordered_map<SegmentClass, i32> hist;
    for (auto v : data_) hist[static_cast<SegmentClass>(v)]++;
    return hist;
}

void SegmentationMask::refine(i32 iterations) {
    if (width_ <= 2 || height_ <= 2) return;
    std::vector<u8> tmp(data_.size());

    for (i32 iter = 0; iter < iterations; ++iter) {
        // Erode: pixel keeps its class only if majority of 3x3 neighbors agree
        for (i32 y = 0; y < height_; ++y) {
            for (i32 x = 0; x < width_; ++x) {
                u8 center = data_[y * width_ + x];
                i32 count = 0;
                i32 total = 0;
                for (i32 dy = -1; dy <= 1; ++dy) {
                    i32 ny = y + dy;
                    if (ny < 0 || ny >= height_) continue;
                    for (i32 dx = -1; dx <= 1; ++dx) {
                        i32 nx = x + dx;
                        if (nx < 0 || nx >= width_) continue;
                        ++total;
                        if (data_[ny * width_ + nx] == center) ++count;
                    }
                }
                // If less than half of neighbors agree, switch to most common neighbor
                if (count * 2 < total) {
                    // Find most common neighbor class
                    i32 freq[256] = {};
                    for (i32 dy = -1; dy <= 1; ++dy) {
                        i32 ny = y + dy;
                        if (ny < 0 || ny >= height_) continue;
                        for (i32 dx = -1; dx <= 1; ++dx) {
                            i32 nx = x + dx;
                            if (nx < 0 || nx >= width_) continue;
                            freq[data_[ny * width_ + nx]]++;
                        }
                    }
                    u8 best = center;
                    i32 best_count = 0;
                    for (i32 i = 0; i < 256; ++i) {
                        if (freq[i] > best_count) {
                            best_count = freq[i];
                            best = static_cast<u8>(i);
                        }
                    }
                    tmp[y * width_ + x] = best;
                } else {
                    tmp[y * width_ + x] = center;
                }
            }
        }
        data_ = tmp;
    }
}

// ---- Helpers ----
namespace {

inline f32 clampf(f32 v, f32 lo = 0.0f, f32 hi = 1.0f) {
    return v < lo ? lo : (v > hi ? hi : v);
}

struct FloatPixel { f32 r, g, b, a; };

std::vector<FloatPixel> to_float_pixels(const img::Image& image) {
    i32 w = image.width(), h = image.height();
    std::vector<FloatPixel> buf(w * h);
    for (i32 y = 0; y < h; ++y) {
        const u8* row = image.row(y);
        i32 bpp = image.format_info().bytes_per_pixel;
        for (i32 x = 0; x < w; ++x) {
            auto& p = buf[y * w + x];
            img::unpack_pixel(row + x * bpp, image.format(), p.r, p.g, p.b, p.a);
        }
    }
    return buf;
}

struct HSV { f32 h, s, v; };

HSV rgb_to_hsv(f32 r, f32 g, f32 b) {
    f32 mx = std::max({r, g, b});
    f32 mn = std::min({r, g, b});
    f32 delta = mx - mn;
    HSV hsv;
    hsv.v = mx;
    hsv.s = (mx > 1e-6f) ? (delta / mx) : 0.0f;
    if (delta < 1e-6f) {
        hsv.h = 0.0f;
    } else if (mx == r) {
        hsv.h = 60.0f * std::fmod((g - b) / delta + 6.0f, 6.0f);
    } else if (mx == g) {
        hsv.h = 60.0f * ((b - r) / delta + 2.0f);
    } else {
        hsv.h = 60.0f * ((r - g) / delta + 4.0f);
    }
    return hsv;
}

// RGB to CIE Lab (simplified, D65 illuminant)
struct Lab { f32 L, a, b; };

Lab rgb_to_lab(f32 r, f32 g, f32 b) {
    // Linearize sRGB
    auto linearize = [](f32 v) -> f32 {
        return (v > 0.04045f) ? std::pow((v + 0.055f) / 1.055f, 2.4f) : v / 12.92f;
    };
    f32 lr = linearize(r), lg = linearize(g), lb = linearize(b);

    // RGB to XYZ (D65)
    f32 x = 0.4124564f * lr + 0.3575761f * lg + 0.1804375f * lb;
    f32 y = 0.2126729f * lr + 0.7151522f * lg + 0.0721750f * lb;
    f32 z = 0.0193339f * lr + 0.1191920f * lg + 0.9503041f * lb;

    // Normalize by D65 white point
    x /= 0.95047f; y /= 1.0f; z /= 1.08883f;

    auto f = [](f32 t) -> f32 {
        return (t > 0.008856f) ? std::cbrt(t) : (7.787f * t + 16.0f / 116.0f);
    };

    Lab lab;
    lab.L = 116.0f * f(y) - 16.0f;
    lab.a = 500.0f * (f(x) - f(y));
    lab.b = 200.0f * (f(y) - f(z));
    return lab;
}

f32 lab_distance(const Lab& a, const Lab& b) {
    f32 dL = a.L - b.L, da = a.a - b.a, db = a.b - b.b;
    return std::sqrt(dL * dL + da * da + db * db);
}

// Union-Find for region merging
struct UnionFind {
    std::vector<i32> parent, rank_, size_;
    explicit UnionFind(i32 n) : parent(n), rank_(n, 0), size_(n, 1) {
        std::iota(parent.begin(), parent.end(), 0);
    }
    i32 find(i32 x) {
        while (parent[x] != x) { parent[x] = parent[parent[x]]; x = parent[x]; }
        return x;
    }
    void unite(i32 a, i32 b) {
        a = find(a); b = find(b);
        if (a == b) return;
        if (rank_[a] < rank_[b]) std::swap(a, b);
        parent[b] = a;
        size_[a] += size_[b];
        if (rank_[a] == rank_[b]) ++rank_[a];
    }
    i32 component_size(i32 x) { return size_[find(x)]; }
};

// Simple Gaussian Mixture Model (2 components) for GrabCut
struct SimpleMM {
    f32 mean_r = 0, mean_g = 0, mean_b = 0;
    f32 var = 0.01f; // isotropic variance
    i32 count = 0;

    void reset() { mean_r = mean_g = mean_b = 0; var = 0.01f; count = 0; }

    void accumulate(f32 r, f32 g, f32 b) {
        f32 n = static_cast<f32>(count);
        mean_r = (mean_r * n + r) / (n + 1.0f);
        mean_g = (mean_g * n + g) / (n + 1.0f);
        mean_b = (mean_b * n + b) / (n + 1.0f);
        ++count;
    }

    void compute_variance(const std::vector<FloatPixel>& pixels,
                          const std::vector<bool>& membership) {
        if (count < 2) { var = 0.01f; return; }
        f64 sum = 0;
        for (i32 i = 0; i < static_cast<i32>(pixels.size()); ++i) {
            if (!membership[i]) continue;
            f32 dr = pixels[i].r - mean_r;
            f32 dg = pixels[i].g - mean_g;
            f32 db = pixels[i].b - mean_b;
            sum += dr * dr + dg * dg + db * db;
        }
        var = static_cast<f32>(sum / count);
        if (var < 0.001f) var = 0.001f;
    }

    f32 log_likelihood(f32 r, f32 g, f32 b) const {
        f32 dr = r - mean_r, dg = g - mean_g, db = b - mean_b;
        f32 dist2 = dr * dr + dg * dg + db * db;
        return -dist2 / (2.0f * var) - 1.5f * std::log(var + 1e-10f);
    }
};

} // anonymous namespace

// ---- segment_person ----
Result<std::shared_ptr<SegmentationMask>> segment_person(
    const img::Image& input, CancelTokenPtr cancel) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("segment_person: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);
    auto mask = SegmentationMask::create(w, h);
    if (!mask) return Status::internal("segment_person: failed to create mask", "ai");

    if (cancel && cancel->is_cancelled())
        return Status::cancelled("segment_person cancelled", "ai");

    // Detect skin-tone regions in HSV space
    // Skin hue: roughly 0-50 degrees, saturation > 0.2, value > 0.15
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            auto& p = pixels[y * w + x];
            HSV hsv = rgb_to_hsv(p.r, p.g, p.b);

            bool is_skin = false;
            if (hsv.s > 0.2f && hsv.v > 0.15f) {
                // Skin hue range: 0-50 degrees (wrapping around 360)
                if (hsv.h <= 50.0f || hsv.h >= 340.0f) {
                    is_skin = true;
                }
            }

            if (is_skin) {
                mask->set(x, y, SegmentClass::Person);
            }
        }
    }

    if (cancel && cancel->is_cancelled())
        return Status::cancelled("segment_person cancelled", "ai");

    // Region growing: expand skin regions by 1 pixel if neighbor is close in color
    auto mask_copy = SegmentationMask::create(w, h);
    for (i32 y = 0; y < h; ++y)
        for (i32 x = 0; x < w; ++x)
            mask_copy->set(x, y, mask->at(x, y));

    for (i32 y = 1; y < h - 1; ++y) {
        for (i32 x = 1; x < w - 1; ++x) {
            if (mask->at(x, y) != SegmentClass::Background) continue;
            // Check if any neighbor is Person
            bool has_person_neighbor = false;
            for (i32 dy = -1; dy <= 1; ++dy) {
                for (i32 dx = -1; dx <= 1; ++dx) {
                    if (mask->at(x + dx, y + dy) == SegmentClass::Person) {
                        has_person_neighbor = true;
                        break;
                    }
                }
                if (has_person_neighbor) break;
            }
            if (!has_person_neighbor) continue;

            // Check color similarity to skin neighbor
            auto& p = pixels[y * w + x];
            HSV hsv = rgb_to_hsv(p.r, p.g, p.b);
            if (hsv.s > 0.1f && hsv.v > 0.1f && (hsv.h <= 60.0f || hsv.h >= 330.0f)) {
                mask_copy->set(x, y, SegmentClass::Person);
            }
        }
    }

    // Refine edges
    mask_copy->refine(1);

    if (cancel) cancel->report_progress(1.0f);
    return mask_copy;
}

// ---- segment_by_color ----
Result<std::shared_ptr<SegmentationMask>> segment_by_color(
    const img::Image& input, f32 tolerance, i32 min_region_size) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("segment_by_color: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    // Convert to Lab space
    std::vector<Lab> labs(w * h);
    for (i32 i = 0; i < w * h; ++i)
        labs[i] = rgb_to_lab(pixels[i].r, pixels[i].g, pixels[i].b);

    // Scale tolerance to Lab distance (tolerance 0-1 maps to ~0-50 Lab units)
    f32 threshold = tolerance * 50.0f;

    // Union-Find: merge adjacent pixels with similar color
    UnionFind uf(w * h);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32 idx = y * w + x;
            // Check right neighbor
            if (x + 1 < w) {
                f32 dist = lab_distance(labs[idx], labs[idx + 1]);
                if (dist < threshold) uf.unite(idx, idx + 1);
            }
            // Check bottom neighbor
            if (y + 1 < h) {
                f32 dist = lab_distance(labs[idx], labs[idx + w]);
                if (dist < threshold) uf.unite(idx, idx + w);
            }
        }
    }

    // Assign class labels to regions above min_size
    auto mask = SegmentationMask::create(w, h);
    if (!mask) return Status::internal("segment_by_color: failed to create mask", "ai");

    std::unordered_map<i32, SegmentClass> region_labels;
    // Use a rotating set of class labels for distinct regions
    constexpr SegmentClass label_pool[] = {
        SegmentClass::Person, SegmentClass::Sky, SegmentClass::Ground,
        SegmentClass::Building, SegmentClass::Vehicle, SegmentClass::Plant,
        SegmentClass::Water, SegmentClass::Animal, SegmentClass::Food,
        SegmentClass::Furniture, SegmentClass::Hair, SegmentClass::Face,
        SegmentClass::Text
    };
    constexpr i32 pool_size = sizeof(label_pool) / sizeof(label_pool[0]);
    i32 label_idx = 0;

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32 root = uf.find(y * w + x);
            i32 sz = uf.component_size(root);
            if (sz < min_region_size) {
                mask->set(x, y, SegmentClass::Background);
                continue;
            }
            auto it = region_labels.find(root);
            if (it == region_labels.end()) {
                region_labels[root] = label_pool[label_idx % pool_size];
                ++label_idx;
            }
            mask->set(x, y, region_labels[root]);
        }
    }

    return mask;
}

// ---- segment_foreground (simplified GrabCut) ----
Result<std::shared_ptr<SegmentationMask>> segment_foreground(
    const img::Image& input,
    i32 rect_x, i32 rect_y, i32 rect_w, i32 rect_h,
    i32 iterations) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("segment_foreground: empty image", "ai");

    i32 w = input.width(), h = input.height();
    rect_x = std::clamp(rect_x, 0, w - 1);
    rect_y = std::clamp(rect_y, 0, h - 1);
    rect_w = std::clamp(rect_w, 1, w - rect_x);
    rect_h = std::clamp(rect_h, 1, h - rect_y);

    auto pixels = to_float_pixels(input);

    // Initialize: pixels inside rect = foreground, outside = background
    std::vector<bool> is_fg(w * h, false);
    for (i32 y = rect_y; y < rect_y + rect_h; ++y)
        for (i32 x = rect_x; x < rect_x + rect_w; ++x)
            is_fg[y * w + x] = true;

    // Build initial GMMs
    SimpleMM fg_model, bg_model;
    std::vector<bool> fg_membership(w * h, false);
    std::vector<bool> bg_membership(w * h, false);

    for (i32 i = 0; i < w * h; ++i) {
        if (is_fg[i]) {
            fg_model.accumulate(pixels[i].r, pixels[i].g, pixels[i].b);
            fg_membership[i] = true;
        } else {
            bg_model.accumulate(pixels[i].r, pixels[i].g, pixels[i].b);
            bg_membership[i] = true;
        }
    }
    fg_model.compute_variance(pixels, fg_membership);
    bg_model.compute_variance(pixels, bg_membership);

    // Iterate: reassign pixels, update models
    for (i32 iter = 0; iter < iterations; ++iter) {
        // Reassign pixels based on likelihood
        SimpleMM new_fg, new_bg;
        std::fill(fg_membership.begin(), fg_membership.end(), false);
        std::fill(bg_membership.begin(), bg_membership.end(), false);

        for (i32 i = 0; i < w * h; ++i) {
            f32 fg_ll = fg_model.log_likelihood(pixels[i].r, pixels[i].g, pixels[i].b);
            f32 bg_ll = bg_model.log_likelihood(pixels[i].r, pixels[i].g, pixels[i].b);

            if (fg_ll > bg_ll) {
                is_fg[i] = true;
                new_fg.accumulate(pixels[i].r, pixels[i].g, pixels[i].b);
                fg_membership[i] = true;
            } else {
                is_fg[i] = false;
                new_bg.accumulate(pixels[i].r, pixels[i].g, pixels[i].b);
                bg_membership[i] = true;
            }
        }

        new_fg.compute_variance(pixels, fg_membership);
        new_bg.compute_variance(pixels, bg_membership);
        fg_model = new_fg;
        bg_model = new_bg;
    }

    // Build mask
    auto mask = SegmentationMask::create(w, h);
    if (!mask) return Status::internal("segment_foreground: failed to create mask", "ai");

    for (i32 y = 0; y < h; ++y)
        for (i32 x = 0; x < w; ++x)
            mask->set(x, y, is_fg[y * w + x] ? SegmentClass::Person : SegmentClass::Background);

    mask->refine(1);
    return mask;
}

} // namespace hola::ai
