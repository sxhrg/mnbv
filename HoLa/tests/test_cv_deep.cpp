// tests/test_cv_deep.cpp - Deep CV module tests: descriptors, morphology, contours
#include "test_framework.h"
#include "hola/cv/ocr_region.h"
#include "hola/cv/descriptors.h"
#include "hola/cv/morphology.h"
#include "hola/cv/contour.h"
#include "hola/cv/features.h"
#include "hola/img/image.h"

using namespace hola;
using namespace hola::cv;

// ---- helpers ----

static std::shared_ptr<img::Image> make_gray(i32 w, i32 h, f32 v) {
    auto res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!res.ok()) return nullptr;
    auto img = res.value();
    for (i32 y = 0; y < h; ++y) {
        f32* row = reinterpret_cast<f32*>(img->row(y));
        for (i32 x = 0; x < w; ++x) {
            row[x * 4 + 0] = v;
            row[x * 4 + 1] = v;
            row[x * 4 + 2] = v;
            row[x * 4 + 3] = 1.0f;
        }
    }
    return img;
}

// White rectangle on black background
static std::shared_ptr<img::Image> make_rect_image(i32 w, i32 h,
    i32 rx, i32 ry, i32 rw, i32 rh)
{
    auto img = make_gray(w, h, 0.0f);
    if (!img) return nullptr;
    for (i32 y = ry; y < ry + rh && y < h; ++y) {
        f32* row = reinterpret_cast<f32*>(img->row(y));
        for (i32 x = rx; x < rx + rw && x < w; ++x) {
            row[x * 4 + 0] = 1.0f;
            row[x * 4 + 1] = 1.0f;
            row[x * 4 + 2] = 1.0f;
        }
    }
    return img;
}

// Image with a checkerboard-like pattern for feature detection
static std::shared_ptr<img::Image> make_checker(i32 w, i32 h, i32 block) {
    auto img = make_gray(w, h, 0.0f);
    if (!img) return nullptr;
    for (i32 y = 0; y < h; ++y) {
        f32* row = reinterpret_cast<f32*>(img->row(y));
        for (i32 x = 0; x < w; ++x) {
            bool bx = ((x / block) % 2) == 0;
            bool by = ((y / block) % 2) == 0;
            f32 v = (bx ^ by) ? 1.0f : 0.0f;
            row[x * 4 + 0] = v;
            row[x * 4 + 1] = v;
            row[x * 4 + 2] = v;
        }
    }
    return img;
}

// Shift an image by (dx, dy) pixels (integer shift, fill with black)
static std::shared_ptr<img::Image> shift_image(const img::Image& src, i32 dx, i32 dy) {
    i32 w = src.width();
    i32 h = src.height();
    auto dst = make_gray(w, h, 0.0f);
    if (!dst) return nullptr;
    for (i32 y = 0; y < h; ++y) {
        i32 sy = y - dy;
        if (sy < 0 || sy >= h) continue;
        const f32* sr = reinterpret_cast<const f32*>(src.row(sy));
        f32* dr = reinterpret_cast<f32*>(dst->row(y));
        for (i32 x = 0; x < w; ++x) {
            i32 sx = x - dx;
            if (sx < 0 || sx >= w) continue;
            dr[x * 4 + 0] = sr[sx * 4 + 0];
            dr[x * 4 + 1] = sr[sx * 4 + 1];
            dr[x * 4 + 2] = sr[sx * 4 + 2];
        }
    }
    return dst;
}

static f32 read_r(const img::Image& img, i32 x, i32 y) {
    const f32* row = reinterpret_cast<const f32*>(img.row(y));
    return row[x * 4];
}

static std::vector<f32> make_gray_buffer(i32 w, i32 h, f32 value) {
    return std::vector<f32>(static_cast<size_t>(w) * static_cast<size_t>(h), value);
}

static void fill_gray_rect(std::vector<f32>& gray,
                           i32 w,
                           i32 h,
                           i32 x,
                           i32 y,
                           i32 rw,
                           i32 rh,
                           f32 value) {
    for (i32 yy = y; yy < y + rh && yy < h; ++yy) {
        if (yy < 0) {
            continue;
        }
        for (i32 xx = x; xx < x + rw && xx < w; ++xx) {
            if (xx < 0) {
                continue;
            }
            gray[static_cast<size_t>(yy) * static_cast<size_t>(w) +
                 static_cast<size_t>(xx)] = value;
        }
    }
}

// ============================================================
// Descriptor tests
// ============================================================

TEST(cv_deep_descriptor_identical_distance_zero) {
    Descriptor d;
    for (i32 i = 0; i < 32; ++i) d.data[i] = static_cast<u8>(i * 7 + 3);
    ASSERT_EQ(d.distance(d), 0);
    return true;
}

TEST(cv_deep_descriptor_opposite_distance_256) {
    Descriptor a, b;
    for (i32 i = 0; i < 32; ++i) {
        a.data[i] = 0x00;
        b.data[i] = 0xFF;
    }
    ASSERT_EQ(a.distance(b), 256);
    return true;
}

TEST(cv_deep_descriptor_hamming_symmetry) {
    Descriptor a, b;
    a.data[0] = 0xAA; // 10101010
    b.data[0] = 0x55; // 01010101
    ASSERT_EQ(a.distance(b), 8);
    ASSERT_EQ(b.distance(a), 8);
    return true;
}

TEST(cv_deep_compute_descriptors_on_checker) {
    auto img = make_checker(64, 64, 8);
    ASSERT_TRUE(img != nullptr);

    FeatureParams params;
    params.max_features = 50;
    params.quality_level = 0.01f;
    params.min_distance = 5.0f;

    auto feat_res = detect_harris(*img, params);
    ASSERT_TRUE(feat_res.ok());
    auto& features = feat_res.value();
    ASSERT_TRUE(features.size() > 0);

    auto desc_res = compute_descriptors(*img, features);
    ASSERT_TRUE(desc_res.ok());
    auto& descs = desc_res.value();
    ASSERT_EQ(static_cast<i32>(descs.size()), static_cast<i32>(features.size()));
    return true;
}

TEST(cv_deep_brute_force_self_match) {
    auto img = make_checker(64, 64, 8);
    ASSERT_TRUE(img != nullptr);

    FeatureParams params;
    params.max_features = 20;
    params.quality_level = 0.01f;
    params.min_distance = 5.0f;

    auto feat_res = detect_harris(*img, params);
    ASSERT_TRUE(feat_res.ok());
    auto& features = feat_res.value();
    if (features.empty()) return true; // skip if no features

    auto desc_res = compute_descriptors(*img, features);
    ASSERT_TRUE(desc_res.ok());
    auto& descs = desc_res.value();

    // Match descriptors against themselves: each should match to itself with distance 0
    auto matches = match_brute_force(descs, descs);
    ASSERT_EQ(static_cast<i32>(matches.size()), static_cast<i32>(descs.size()));
    for (const auto& m : matches) {
        ASSERT_EQ(m.query_idx, m.train_idx);
        ASSERT_EQ(m.distance, 0);
    }
    return true;
}

TEST(cv_deep_brute_force_shifted_image) {
    auto img = make_checker(64, 64, 8);
    ASSERT_TRUE(img != nullptr);
    auto shifted = shift_image(*img, 2, 2);
    ASSERT_TRUE(shifted != nullptr);

    FeatureParams params;
    params.max_features = 30;
    params.quality_level = 0.01f;
    params.min_distance = 5.0f;

    auto feat1_res = detect_harris(*img, params);
    auto feat2_res = detect_harris(*shifted, params);
    ASSERT_TRUE(feat1_res.ok());
    ASSERT_TRUE(feat2_res.ok());

    auto desc1_res = compute_descriptors(*img, feat1_res.value());
    auto desc2_res = compute_descriptors(*shifted, feat2_res.value());
    ASSERT_TRUE(desc1_res.ok());
    ASSERT_TRUE(desc2_res.ok());

    auto matches = match_brute_force(desc1_res.value(), desc2_res.value());
    // Should find some matches (shifted version has similar features)
    ASSERT_TRUE(matches.size() > 0);
    return true;
}

TEST(cv_deep_ratio_test_filters) {
    // Create two very different images
    auto img1 = make_checker(64, 64, 8);
    ASSERT_TRUE(img1 != nullptr);

    // Create a gradient image (very different features)
    auto img2 = make_gray(64, 64, 0.0f);
    ASSERT_TRUE(img2 != nullptr);
    for (i32 y = 0; y < 64; ++y) {
        f32* row = reinterpret_cast<f32*>(img2->row(y));
        for (i32 x = 0; x < 64; ++x) {
            f32 v = static_cast<f32>(x) / 63.0f;
            row[x * 4 + 0] = v;
            row[x * 4 + 1] = v;
            row[x * 4 + 2] = v;
        }
    }

    FeatureParams params;
    params.max_features = 30;
    params.quality_level = 0.01f;
    params.min_distance = 5.0f;

    auto feat1_res = detect_harris(*img1, params);
    auto feat2_res = detect_harris(*img2, params);
    ASSERT_TRUE(feat1_res.ok());
    ASSERT_TRUE(feat2_res.ok());

    if (feat1_res.value().empty() || feat2_res.value().size() < 2) return true;

    auto desc1_res = compute_descriptors(*img1, feat1_res.value());
    auto desc2_res = compute_descriptors(*img2, feat2_res.value());
    ASSERT_TRUE(desc1_res.ok());
    ASSERT_TRUE(desc2_res.ok());

    auto bf_matches = match_brute_force(desc1_res.value(), desc2_res.value());
    auto rt_matches = match_ratio_test(desc1_res.value(), desc2_res.value(), 0.75f);

    // Ratio test should filter out ambiguous matches, so fewer or equal
    ASSERT_TRUE(rt_matches.size() <= bf_matches.size());
    return true;
}

// ============================================================
// Morphology tests
// ============================================================

TEST(cv_deep_structuring_element_rect) {
    auto elem = create_structuring_element(MorphShape::Rect, 3);
    ASSERT_EQ(static_cast<i32>(elem.size()), 9);
    for (auto v : elem) ASSERT_EQ(v, 1);
    return true;
}

TEST(cv_deep_structuring_element_cross) {
    auto elem = create_structuring_element(MorphShape::Cross, 3);
    ASSERT_EQ(static_cast<i32>(elem.size()), 9);
    // Center row: all 1
    ASSERT_EQ(elem[3], 1); ASSERT_EQ(elem[4], 1); ASSERT_EQ(elem[5], 1);
    // Center column: top and bottom
    ASSERT_EQ(elem[1], 1); ASSERT_EQ(elem[7], 1);
    // Corners should be 0
    ASSERT_EQ(elem[0], 0); ASSERT_EQ(elem[2], 0);
    ASSERT_EQ(elem[6], 0); ASSERT_EQ(elem[8], 0);
    return true;
}

TEST(cv_deep_erode_shrinks_white) {
    // White rectangle on black, erode should shrink it
    auto src = make_rect_image(32, 32, 8, 8, 16, 16);
    ASSERT_TRUE(src != nullptr);

    auto res = erode(*src, 3);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    // Count white pixels in source and result
    i32 src_white = 0, dst_white = 0;
    for (i32 y = 0; y < 32; ++y) {
        for (i32 x = 0; x < 32; ++x) {
            if (read_r(*src, x, y) > 0.5f) ++src_white;
            if (read_r(*dst, x, y) > 0.5f) ++dst_white;
        }
    }
    ASSERT_TRUE(dst_white < src_white);
    ASSERT_TRUE(dst_white > 0); // shouldn't vanish entirely
    return true;
}

TEST(cv_deep_dilate_expands_white) {
    auto src = make_rect_image(32, 32, 12, 12, 8, 8);
    ASSERT_TRUE(src != nullptr);

    auto res = dilate(*src, 3);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    i32 src_white = 0, dst_white = 0;
    for (i32 y = 0; y < 32; ++y) {
        for (i32 x = 0; x < 32; ++x) {
            if (read_r(*src, x, y) > 0.5f) ++src_white;
            if (read_r(*dst, x, y) > 0.5f) ++dst_white;
        }
    }
    ASSERT_TRUE(dst_white > src_white);
    return true;
}

TEST(cv_deep_open_removes_noise) {
    // Large white region with a tiny isolated white pixel (noise)
    auto src = make_rect_image(32, 32, 8, 8, 16, 16);
    ASSERT_TRUE(src != nullptr);
    // Add isolated noise pixel
    f32* row = reinterpret_cast<f32*>(src->row(2));
    row[2 * 4 + 0] = 1.0f; row[2 * 4 + 1] = 1.0f; row[2 * 4 + 2] = 1.0f;

    auto res = morph_open(*src, 3);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    // The isolated pixel should be removed
    ASSERT_TRUE(read_r(*dst, 2, 2) < 0.5f);
    // The large region center should survive
    ASSERT_TRUE(read_r(*dst, 16, 16) > 0.5f);
    return true;
}

TEST(cv_deep_close_fills_holes) {
    // White region with a small hole in the center
    auto src = make_rect_image(32, 32, 4, 4, 24, 24);
    ASSERT_TRUE(src != nullptr);
    // Punch a 1-pixel hole
    f32* row = reinterpret_cast<f32*>(src->row(16));
    row[16 * 4 + 0] = 0.0f; row[16 * 4 + 1] = 0.0f; row[16 * 4 + 2] = 0.0f;

    auto res = morph_close(*src, 3);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    // The hole should be filled
    ASSERT_TRUE(read_r(*dst, 16, 16) > 0.5f);
    return true;
}

TEST(cv_deep_morph_gradient_edges) {
    auto src = make_rect_image(32, 32, 8, 8, 16, 16);
    ASSERT_TRUE(src != nullptr);

    auto res = morph_gradient(*src, 3);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    // Interior of rectangle should be ~0 (dilate and erode both 1.0)
    ASSERT_NEAR(read_r(*dst, 16, 16), 0.0f, 0.01f);
    // Edge should be > 0
    ASSERT_TRUE(read_r(*dst, 8, 16) > 0.0f);
    return true;
}

TEST(cv_deep_distance_transform_center_max) {
    // Large white rectangle: center should have the maximum distance
    auto src = make_rect_image(32, 32, 4, 4, 24, 24);
    ASSERT_TRUE(src != nullptr);

    auto res = distance_transform(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    // Center of the rectangle
    f32 center_val = read_r(*dst, 16, 16);
    // Edge of the rectangle
    f32 edge_val = read_r(*dst, 4, 16);

    ASSERT_TRUE(center_val > edge_val);
    ASSERT_TRUE(center_val > 1.0f); // should be well inside
    return true;
}

TEST(cv_deep_distance_transform_zero_for_background) {
    auto src = make_rect_image(32, 32, 8, 8, 16, 16);
    ASSERT_TRUE(src != nullptr);

    auto res = distance_transform(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    // Background pixel should have distance 0
    ASSERT_NEAR(read_r(*dst, 0, 0), 0.0f, 0.01f);
    return true;
}

// ============================================================
// Contour tests
// ============================================================

TEST(cv_deep_find_contours_rectangle) {
    auto src = make_rect_image(32, 32, 8, 8, 16, 16);
    ASSERT_TRUE(src != nullptr);

    auto res = find_contours(*src);
    ASSERT_TRUE(res.ok());
    auto& contours = res.value();

    // Should find at least 1 contour
    ASSERT_TRUE(contours.size() >= 1);

    // The contour should have reasonable area (close to 16*16 = 256)
    // Note: border-following area may differ slightly from pixel count
    bool found_large = false;
    for (const auto& c : contours) {
        if (c.area > 100.0f) {
            found_large = true;
            // Bounding box should roughly match the rectangle
            ASSERT_TRUE(c.bbox_w >= 14.0f);
            ASSERT_TRUE(c.bbox_h >= 14.0f);
        }
    }
    ASSERT_TRUE(found_large);
    return true;
}

TEST(cv_deep_find_contours_empty_image) {
    auto src = make_gray(16, 16, 0.0f);
    ASSERT_TRUE(src != nullptr);

    auto res = find_contours(*src);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(static_cast<i32>(res.value().size()), 0);
    return true;
}

TEST(cv_deep_approximate_contour_reduces_points) {
    // Create a contour with many points (a circle approximation)
    std::vector<algo::Vec2> circle_pts;
    constexpr f32 pi = 3.14159265358979f;
    for (i32 i = 0; i < 360; ++i) {
        f32 angle = static_cast<f32>(i) * pi / 180.0f;
        circle_pts.push_back({50.0f + 20.0f * std::cos(angle),
                              50.0f + 20.0f * std::sin(angle)});
    }

    auto approx = approximate_contour(circle_pts, 1.0f);
    ASSERT_TRUE(approx.size() < circle_pts.size());
    ASSERT_TRUE(approx.size() > 4); // shouldn't collapse too much
    return true;
}

TEST(cv_deep_approximate_contour_small) {
    std::vector<algo::Vec2> pts = {{0, 0}, {10, 0}};
    auto approx = approximate_contour(pts, 1.0f);
    ASSERT_EQ(static_cast<i32>(approx.size()), 2);
    return true;
}

TEST(cv_deep_min_enclosing_circle_contains_all) {
    std::vector<algo::Vec2> pts = {
        {0, 0}, {10, 0}, {10, 10}, {0, 10}, {5, 5}
    };

    auto c = min_enclosing_circle(pts);
    // All points should be inside or on the circle
    for (const auto& p : pts) {
        f32 d = p.distance(c.center);
        ASSERT_TRUE(d <= c.radius + 0.1f);
    }
    return true;
}

TEST(cv_deep_min_enclosing_circle_single_point) {
    std::vector<algo::Vec2> pts = {{5, 5}};
    auto c = min_enclosing_circle(pts);
    ASSERT_NEAR(c.center.x, 5.0f, 0.01f);
    ASSERT_NEAR(c.center.y, 5.0f, 0.01f);
    ASSERT_NEAR(c.radius, 0.0f, 0.01f);
    return true;
}

TEST(cv_deep_min_enclosing_circle_two_points) {
    std::vector<algo::Vec2> pts = {{0, 0}, {10, 0}};
    auto c = min_enclosing_circle(pts);
    ASSERT_NEAR(c.center.x, 5.0f, 0.01f);
    ASSERT_NEAR(c.center.y, 0.0f, 0.01f);
    ASSERT_NEAR(c.radius, 5.0f, 0.01f);
    return true;
}

TEST(cv_deep_min_area_rect_axis_aligned) {
    std::vector<algo::Vec2> pts = {
        {0, 0}, {10, 0}, {10, 5}, {0, 5}
    };
    auto r = min_area_rect(pts);
    // Area should be 10*5 = 50
    ASSERT_NEAR(r.width * r.height, 50.0f, 1.0f);
    return true;
}

TEST(cv_deep_contour_circularity) {
    // A circle-like contour should have circularity close to 1
    Contour c;
    constexpr f32 pi = 3.14159265358979f;
    f32 radius = 20.0f;
    for (i32 i = 0; i < 360; ++i) {
        f32 angle = static_cast<f32>(i) * pi / 180.0f;
        c.points.push_back({50.0f + radius * std::cos(angle),
                            50.0f + radius * std::sin(angle)});
    }
    // Compute area and perimeter
    i32 n = static_cast<i32>(c.points.size());
    f32 area_sum = 0.0f;
    f32 perim = 0.0f;
    for (i32 i = 0; i < n; ++i) {
        i32 j = (i + 1) % n;
        area_sum += c.points[i].x * c.points[j].y - c.points[j].x * c.points[i].y;
        perim += c.points[i].distance(c.points[j]);
    }
    c.area = std::abs(area_sum) * 0.5f;
    c.perimeter = perim;

    f32 circ = c.circularity();
    ASSERT_TRUE(circ > 0.9f);
    ASSERT_TRUE(circ <= 1.05f);
    return true;
}

TEST(cv_deep_hu_moments_similar_shapes) {
    // Two similar rectangles (one slightly larger) should have close Hu moments
    Contour a, b;
    a.points = {{0, 0}, {10, 0}, {10, 5}, {0, 5}};
    b.points = {{0, 0}, {12, 0}, {12, 6}, {0, 6}};

    // Compute areas
    auto compute_area = [](Contour& c) {
        i32 n = static_cast<i32>(c.points.size());
        f32 s = 0;
        for (i32 i = 0; i < n; ++i) {
            i32 j = (i + 1) % n;
            s += c.points[i].x * c.points[j].y - c.points[j].x * c.points[i].y;
        }
        c.area = std::abs(s) * 0.5f;
        f32 p = 0;
        for (i32 i = 0; i < n; ++i) {
            i32 j = (i + 1) % n;
            p += c.points[i].distance(c.points[j]);
        }
        c.perimeter = p;
    };
    compute_area(a);
    compute_area(b);

    f32 dist = match_shapes(a, b);
    // Similar shapes should have small distance
    ASSERT_TRUE(dist < 1.0f);
    return true;
}

TEST(cv_deep_hu_moments_different_shapes) {
    // A square vs a very elongated rectangle should differ more
    Contour sq, rect;
    sq.points = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    rect.points = {{0, 0}, {100, 0}, {100, 1}, {0, 1}};

    auto compute_area = [](Contour& c) {
        i32 n = static_cast<i32>(c.points.size());
        f32 s = 0;
        for (i32 i = 0; i < n; ++i) {
            i32 j = (i + 1) % n;
            s += c.points[i].x * c.points[j].y - c.points[j].x * c.points[i].y;
        }
        c.area = std::abs(s) * 0.5f;
        f32 p = 0;
        for (i32 i = 0; i < n; ++i) {
            i32 j = (i + 1) % n;
            p += c.points[i].distance(c.points[j]);
        }
        c.perimeter = p;
    };
    compute_area(sq);
    compute_area(rect);

    f32 similar_dist = match_shapes(sq, sq);
    f32 diff_dist = match_shapes(sq, rect);

    // Self-match should be 0
    ASSERT_NEAR(similar_dist, 0.0f, 0.01f);
    // Different shapes should have larger distance
    ASSERT_TRUE(diff_dist > similar_dist);
    return true;
}

TEST(cv_deep_contour_convexity_convex_shape) {
    // A convex shape (rectangle) should have convexity ~1.0
    Contour c;
    c.points = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    i32 n = static_cast<i32>(c.points.size());
    f32 s = 0;
    for (i32 i = 0; i < n; ++i) {
        i32 j = (i + 1) % n;
        s += c.points[i].x * c.points[j].y - c.points[j].x * c.points[i].y;
    }
    c.area = std::abs(s) * 0.5f;

    f32 conv = c.convexity();
    ASSERT_NEAR(conv, 1.0f, 0.05f);
    return true;
}

// ============================================================
// OCR layout tests
// ============================================================

TEST(cv_deep_ocr_detect_text_regions_words) {
    const i32 w = 48;
    const i32 h = 24;
    auto gray = make_gray_buffer(w, h, 1.0f);

    fill_gray_rect(gray, w, h, 2, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 6, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 16, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 20, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 4, 14, 3, 6, 0.0f);
    fill_gray_rect(gray, w, h, 8, 14, 3, 6, 0.0f);

    auto regions = detect_text_regions_simple(gray.data(), w, h, 0.5f);
    ASSERT_EQ(static_cast<i32>(regions.size()), 3);

    ASSERT_TRUE(regions[0].bounds.center().y < 12.0f);
    ASSERT_TRUE(regions[1].bounds.center().y < 12.0f);
    ASSERT_TRUE(regions[2].bounds.center().y > 12.0f);
    ASSERT_TRUE(regions[1].bounds.left() > regions[0].bounds.right());
    ASSERT_TRUE(regions[0].confidence > 0.05f);
    return true;
}

TEST(cv_deep_ocr_group_text_lines) {
    const i32 w = 48;
    const i32 h = 24;
    auto gray = make_gray_buffer(w, h, 1.0f);

    fill_gray_rect(gray, w, h, 2, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 6, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 16, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 20, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 4, 14, 3, 6, 0.0f);
    fill_gray_rect(gray, w, h, 8, 14, 3, 6, 0.0f);

    auto regions = detect_text_regions_simple(gray.data(), w, h, 0.5f);
    auto lines = group_text_lines(regions);

    ASSERT_EQ(static_cast<i32>(lines.size()), 2);
    ASSERT_EQ(static_cast<i32>(lines[0].words.size()), 2);
    ASSERT_EQ(static_cast<i32>(lines[1].words.size()), 1);
    ASSERT_TRUE(lines[0].line_bounds.top() < lines[1].line_bounds.top());
    ASSERT_TRUE(lines[0].baseline_y < lines[1].baseline_y);
    return true;
}

TEST(cv_deep_ocr_group_text_blocks) {
    TextLine left_top;
    left_top.words.push_back({geo::Rect2f(2.0f, 4.0f, 10.0f, 6.0f), 0.8f, {}, {}});
    left_top.line_bounds = left_top.words.front().bounds;
    left_top.baseline_y = left_top.line_bounds.bottom();

    TextLine left_bottom;
    left_bottom.words.push_back({geo::Rect2f(3.0f, 14.0f, 12.0f, 6.0f), 0.8f, {}, {}});
    left_bottom.line_bounds = left_bottom.words.front().bounds;
    left_bottom.baseline_y = left_bottom.line_bounds.bottom();

    TextLine right_column;
    right_column.words.push_back({geo::Rect2f(30.0f, 4.0f, 10.0f, 6.0f), 0.8f, {}, {}});
    right_column.line_bounds = right_column.words.front().bounds;
    right_column.baseline_y = right_column.line_bounds.bottom();

    std::vector<TextLine> lines = {left_top, left_bottom, right_column};
    auto blocks = group_text_blocks(lines);

    ASSERT_EQ(static_cast<i32>(blocks.size()), 2);
    ASSERT_EQ(static_cast<i32>(blocks[0].lines.size()), 2);
    ASSERT_EQ(static_cast<i32>(blocks[1].lines.size()), 1);
    return true;
}

TEST(cv_deep_ocr_detect_text_blocks_simple) {
    const i32 w = 48;
    const i32 h = 24;
    auto gray = make_gray_buffer(w, h, 1.0f);

    fill_gray_rect(gray, w, h, 2, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 6, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 16, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 20, 4, 3, 7, 0.0f);
    fill_gray_rect(gray, w, h, 4, 14, 3, 6, 0.0f);
    fill_gray_rect(gray, w, h, 8, 14, 3, 6, 0.0f);

    auto blocks = detect_text_blocks_simple(gray.data(), w, h, 0.5f);
    ASSERT_EQ(static_cast<i32>(blocks.size()), 1);
    ASSERT_EQ(static_cast<i32>(blocks[0].lines.size()), 2);
    ASSERT_EQ(static_cast<i32>(blocks[0].lines[0].words.size()), 2);
    ASSERT_EQ(static_cast<i32>(blocks[0].lines[1].words.size()), 1);
    return true;
}
