// tests/test_cv.cpp - Computer Vision & Tracking library tests
#include "test_framework.h"
#include "hola/cv/features.h"
#include "hola/cv/tracker.h"
#include "hola/cv/segmentation.h"
#include "hola/img/image.h"
#include "hola/img/convert.h"

using namespace hola;
using namespace hola::cv;

// ---- helper: create a solid RGBA32F image ----

static std::shared_ptr<img::Image> make_solid(i32 w, i32 h, f32 r, f32 g, f32 b) {
    auto res = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!res.ok()) return nullptr;
    auto img = res.value();
    for (i32 y = 0; y < h; ++y) {
        f32* row = reinterpret_cast<f32*>(img->row(y));
        for (i32 x = 0; x < w; ++x) {
            row[x * 4 + 0] = r;
            row[x * 4 + 1] = g;
            row[x * 4 + 2] = b;
            row[x * 4 + 3] = 1.0f;
        }
    }
    return img;
}

// Create a grayscale RGBA32F image with all channels set to the same value
static std::shared_ptr<img::Image> make_gray(i32 w, i32 h, f32 v) {
    return make_solid(w, h, v, v, v);
}

// Create a white square on black background (RGBA32F grayscale)
static std::shared_ptr<img::Image> make_square_image(i32 w, i32 h,
    i32 sx, i32 sy, i32 sw, i32 sh)
{
    auto img = make_gray(w, h, 0.0f);
    if (!img) return nullptr;
    for (i32 y = sy; y < sy + sh && y < h; ++y) {
        f32* row = reinterpret_cast<f32*>(img->row(y));
        for (i32 x = sx; x < sx + sw && x < w; ++x) {
            row[x * 4 + 0] = 1.0f;
            row[x * 4 + 1] = 1.0f;
            row[x * 4 + 2] = 1.0f;
        }
    }
    return img;
}

// Create a horizontal gradient image [0..1] left to right
static std::shared_ptr<img::Image> make_h_gradient(i32 w, i32 h) {
    auto img = make_gray(w, h, 0.0f);
    if (!img) return nullptr;
    for (i32 y = 0; y < h; ++y) {
        f32* row = reinterpret_cast<f32*>(img->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 v = static_cast<f32>(x) / static_cast<f32>(w - 1);
            row[x * 4 + 0] = v;
            row[x * 4 + 1] = v;
            row[x * 4 + 2] = v;
        }
    }
    return img;
}

// Create a bimodal image: left half dark, right half bright
static std::shared_ptr<img::Image> make_bimodal(i32 w, i32 h, f32 dark, f32 bright) {
    auto img = make_gray(w, h, 0.0f);
    if (!img) return nullptr;
    for (i32 y = 0; y < h; ++y) {
        f32* row = reinterpret_cast<f32*>(img->row(y));
        for (i32 x = 0; x < w; ++x) {
            f32 v = (x < w / 2) ? dark : bright;
            row[x * 4 + 0] = v;
            row[x * 4 + 1] = v;
            row[x * 4 + 2] = v;
        }
    }
    return img;
}

// ============================================================
// Features tests
// ============================================================

TEST(cv_to_grayscale) {
    // Create a colored image and convert to grayscale
    auto src = make_solid(8, 8, 1.0f, 0.0f, 0.0f); // pure red
    ASSERT_TRUE(src != nullptr);

    auto res = to_grayscale(*src);
    ASSERT_TRUE(res.ok());
    auto gray = res.value();
    ASSERT_EQ(gray->width(), 8);
    ASSERT_EQ(gray->height(), 8);
    ASSERT_TRUE(gray->format() == PixelFormat::RGBA32F);

    // Grayscale of pure red: 0.299*1 + 0.587*0 + 0.114*0 = 0.299
    const f32* p = reinterpret_cast<const f32*>(gray->row(0));
    ASSERT_NEAR(p[0], 0.299f, 0.01f);
    // R == G == B in grayscale output
    ASSERT_NEAR(p[0], p[1], 1e-6f);
    ASSERT_NEAR(p[1], p[2], 1e-6f);
    return true;
}

TEST(cv_to_grayscale_white) {
    auto src = make_solid(4, 4, 1.0f, 1.0f, 1.0f);
    ASSERT_TRUE(src != nullptr);
    auto res = to_grayscale(*src);
    ASSERT_TRUE(res.ok());
    const f32* p = reinterpret_cast<const f32*>(res.value()->row(0));
    // 0.299 + 0.587 + 0.114 = 1.0
    ASSERT_NEAR(p[0], 1.0f, 0.01f);
    return true;
}

TEST(cv_gaussian_blur_same_size) {
    auto src = make_gray(32, 32, 0.5f);
    ASSERT_TRUE(src != nullptr);

    auto res = gaussian_blur(*src, 2.0f);
    ASSERT_TRUE(res.ok());
    auto blurred = res.value();
    ASSERT_EQ(blurred->width(), 32);
    ASSERT_EQ(blurred->height(), 32);

    // Uniform image should remain approximately uniform after blur
    const f32* p = reinterpret_cast<const f32*>(blurred->row(16));
    ASSERT_NEAR(p[16 * 4], 0.5f, 0.01f);
    return true;
}

TEST(cv_gaussian_blur_invalid_sigma) {
    auto src = make_gray(8, 8, 0.5f);
    ASSERT_TRUE(src != nullptr);
    auto res = gaussian_blur(*src, -1.0f);
    ASSERT_TRUE(!res.ok());
    return true;
}

TEST(cv_sobel_x_gradient) {
    // Horizontal gradient: sobel_x should produce positive values in interior
    auto src = make_h_gradient(32, 32);
    ASSERT_TRUE(src != nullptr);

    auto res = sobel_x(*src);
    ASSERT_TRUE(res.ok());
    auto gx = res.value();
    ASSERT_EQ(gx->width(), 32);
    ASSERT_EQ(gx->height(), 32);

    // Interior pixel should have positive gradient (increasing left to right)
    const f32* p = reinterpret_cast<const f32*>(gx->row(16));
    ASSERT_TRUE(p[16 * 4] > 0.0f);
    return true;
}

TEST(cv_sobel_y_uniform_row) {
    // Horizontal gradient has no vertical change, sobel_y should be ~0 in interior
    auto src = make_h_gradient(32, 32);
    ASSERT_TRUE(src != nullptr);

    auto res = sobel_y(*src);
    ASSERT_TRUE(res.ok());
    auto gy = res.value();

    const f32* p = reinterpret_cast<const f32*>(gy->row(16));
    ASSERT_NEAR(p[16 * 4], 0.0f, 0.01f);
    return true;
}

TEST(cv_gradient_magnitude) {
    auto src = make_h_gradient(32, 32);
    ASSERT_TRUE(src != nullptr);

    auto res = gradient_magnitude(*src);
    ASSERT_TRUE(res.ok());
    auto mag = res.value();
    ASSERT_EQ(mag->width(), 32);
    ASSERT_EQ(mag->height(), 32);

    // Interior should have positive magnitude (horizontal gradient exists)
    const f32* p = reinterpret_cast<const f32*>(mag->row(16));
    ASSERT_TRUE(p[16 * 4] > 0.0f);
    return true;
}

TEST(cv_detect_harris_corners) {
    // White square on black background should produce corners
    auto src = make_square_image(64, 64, 16, 16, 32, 32);
    ASSERT_TRUE(src != nullptr);

    FeatureParams params;
    params.max_features = 100;
    params.quality_level = 0.01f;
    params.min_distance = 5.0f;

    auto res = detect_harris(*src, params);
    ASSERT_TRUE(res.ok());
    auto& features = res.value();

    // Should detect at least some corners near the square edges
    ASSERT_TRUE(features.size() > 0);

    // All features should have positive response
    for (auto& f : features) {
        ASSERT_TRUE(f.response > 0.0f);
    }
    return true;
}

TEST(cv_detect_shi_tomasi_corners) {
    auto src = make_square_image(64, 64, 16, 16, 32, 32);
    ASSERT_TRUE(src != nullptr);

    FeatureParams params;
    params.max_features = 100;
    params.quality_level = 0.01f;
    params.min_distance = 5.0f;

    auto res = detect_shi_tomasi(*src, params);
    ASSERT_TRUE(res.ok());
    auto& features = res.value();

    ASSERT_TRUE(features.size() > 0);
    for (auto& f : features) {
        ASSERT_TRUE(f.response > 0.0f);
    }
    return true;
}

TEST(cv_detect_harris_uniform_no_corners) {
    // Uniform image should produce no corners
    auto src = make_gray(32, 32, 0.5f);
    ASSERT_TRUE(src != nullptr);

    FeatureParams params;
    params.max_features = 100;
    params.quality_level = 0.01f;
    params.min_distance = 3.0f;

    auto res = detect_harris(*src, params);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(static_cast<i32>(res.value().size()), 0);
    return true;
}

// ============================================================
// Tracker tests
// ============================================================

TEST(cv_build_pyramid_levels) {
    auto src = make_gray(64, 64, 0.5f);
    ASSERT_TRUE(src != nullptr);

    auto pyr = build_pyramid(*src, 3);
    ASSERT_EQ(static_cast<i32>(pyr.size()), 3);

    // Level 0: original size
    ASSERT_EQ(pyr[0]->width(), 64);
    ASSERT_EQ(pyr[0]->height(), 64);

    // Level 1: half
    ASSERT_EQ(pyr[1]->width(), 32);
    ASSERT_EQ(pyr[1]->height(), 32);

    // Level 2: quarter
    ASSERT_EQ(pyr[2]->width(), 16);
    ASSERT_EQ(pyr[2]->height(), 16);
    return true;
}

TEST(cv_build_pyramid_single_level) {
    auto src = make_gray(16, 16, 0.3f);
    ASSERT_TRUE(src != nullptr);

    auto pyr = build_pyramid(*src, 1);
    ASSERT_EQ(static_cast<i32>(pyr.size()), 1);
    ASSERT_EQ(pyr[0]->width(), 16);
    ASSERT_EQ(pyr[0]->height(), 16);
    return true;
}

TEST(cv_track_points_lk_identical_images) {
    // Tracking on identical images should yield zero displacement
    auto src = make_square_image(64, 64, 16, 16, 32, 32);
    ASSERT_TRUE(src != nullptr);

    std::vector<algo::Vec2> points = {
        {32.0f, 32.0f},
        {20.0f, 20.0f},
        {40.0f, 40.0f}
    };

    LKParams params;
    params.window_size = 11;
    params.max_iterations = 20;
    params.pyramid_levels = 2;

    auto res = track_points_lk(*src, *src, points, params);
    ASSERT_TRUE(res.ok());
    auto& tracked = res.value();
    ASSERT_EQ(static_cast<i32>(tracked.size()), 3);

    for (size_t i = 0; i < points.size(); ++i) {
        ASSERT_TRUE(tracked[i].status == TrackStatus::Tracked);
        // Displacement should be near zero
        f32 dx = tracked[i].position.x - points[i].x;
        f32 dy = tracked[i].position.y - points[i].y;
        ASSERT_NEAR(dx, 0.0f, 1.0f);
        ASSERT_NEAR(dy, 0.0f, 1.0f);
    }
    return true;
}

TEST(cv_track_points_lk_empty) {
    auto src = make_gray(16, 16, 0.5f);
    ASSERT_TRUE(src != nullptr);

    std::vector<algo::Vec2> points;
    auto res = track_points_lk(*src, *src, points);
    ASSERT_TRUE(res.ok());
    ASSERT_EQ(static_cast<i32>(res.value().size()), 0);
    return true;
}

TEST(cv_find_homography_identity) {
    // Same points -> identity homography
    std::vector<algo::Vec2> pts = {
        {0.0f, 0.0f}, {100.0f, 0.0f}, {100.0f, 100.0f}, {0.0f, 100.0f},
        {50.0f, 50.0f}, {25.0f, 75.0f}
    };

    auto res = find_homography(pts, pts, 3.0f, 500);
    ASSERT_TRUE(res.ok());
    auto& hr = res.value();

    // All points should be inliers
    for (size_t i = 0; i < pts.size(); ++i) {
        ASSERT_TRUE(hr.inliers[i]);
    }

    // Reprojection error should be near zero
    ASSERT_NEAR(hr.reprojection_error, 0.0f, 0.1f);

    // Matrix should be close to identity
    auto id = algo::Mat3::identity();
    // Normalize: divide by h[2][2]
    f32 s = hr.matrix.at(2, 2);
    if (std::abs(s) > 1e-6f) {
        for (i32 r = 0; r < 3; ++r)
            for (i32 c = 0; c < 3; ++c)
                ASSERT_NEAR(hr.matrix.at(r, c) / s, id.at(r, c), 0.1f);
    }
    return true;
}

TEST(cv_find_homography_too_few_points) {
    std::vector<algo::Vec2> src = {{0, 0}, {1, 0}, {1, 1}};
    std::vector<algo::Vec2> dst = {{0, 0}, {1, 0}, {1, 1}};
    auto res = find_homography(src, dst);
    ASSERT_TRUE(!res.ok());
    return true;
}

TEST(cv_find_homography_mismatched_sizes) {
    std::vector<algo::Vec2> src = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    std::vector<algo::Vec2> dst = {{0, 0}, {1, 0}};
    auto res = find_homography(src, dst);
    ASSERT_TRUE(!res.ok());
    return true;
}

// ============================================================
// Segmentation tests
// ============================================================

TEST(cv_threshold_basic) {
    auto src = make_h_gradient(32, 32); // 0..1 left to right
    ASSERT_TRUE(src != nullptr);

    auto res = threshold(*src, 0.5f);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 32);
    ASSERT_EQ(dst->height(), 32);

    // Left side (x=0) should be 0 (below threshold)
    const f32* p0 = reinterpret_cast<const f32*>(dst->row(0));
    ASSERT_NEAR(p0[0], 0.0f, 0.01f);

    // Right side (x=31) should be 1 (above threshold)
    ASSERT_NEAR(p0[31 * 4], 1.0f, 0.01f);
    return true;
}

TEST(cv_threshold_invert) {
    auto src = make_gray(8, 8, 0.8f);
    ASSERT_TRUE(src != nullptr);

    auto res = threshold(*src, 0.5f, true);
    ASSERT_TRUE(res.ok());
    // 0.8 >= 0.5 is true, inverted -> false -> 0.0
    const f32* p = reinterpret_cast<const f32*>(res.value()->row(0));
    ASSERT_NEAR(p[0], 0.0f, 0.01f);
    return true;
}

TEST(cv_otsu_threshold_bimodal) {
    // Bimodal image: left half 0.2, right half 0.8
    auto src = make_bimodal(64, 64, 0.2f, 0.8f);
    ASSERT_TRUE(src != nullptr);

    auto res = otsu_threshold(*src);
    ASSERT_TRUE(res.ok());
    f32 t = res.value();

    // Otsu threshold should be between the two modes
    ASSERT_TRUE(t > 0.15f);
    ASSERT_TRUE(t < 0.85f);
    return true;
}

TEST(cv_connected_components_two_blobs) {
    // Create binary image with two separate white blobs
    auto src = make_gray(32, 32, 0.0f);
    ASSERT_TRUE(src != nullptr);

    // Blob 1: top-left 4x4
    for (i32 y = 2; y < 6; ++y) {
        f32* row = reinterpret_cast<f32*>(src->row(y));
        for (i32 x = 2; x < 6; ++x) {
            row[x * 4 + 0] = 1.0f;
            row[x * 4 + 1] = 1.0f;
            row[x * 4 + 2] = 1.0f;
        }
    }

    // Blob 2: bottom-right 4x4
    for (i32 y = 20; y < 24; ++y) {
        f32* row = reinterpret_cast<f32*>(src->row(y));
        for (i32 x = 20; x < 24; ++x) {
            row[x * 4 + 0] = 1.0f;
            row[x * 4 + 1] = 1.0f;
            row[x * 4 + 2] = 1.0f;
        }
    }

    auto res = find_connected_components(*src);
    ASSERT_TRUE(res.ok());
    auto& comps = res.value();
    ASSERT_EQ(static_cast<i32>(comps.size()), 2);

    // Each blob is 4x4 = 16 pixels
    for (auto& c : comps) {
        ASSERT_EQ(c.pixel_count, 16);
        ASSERT_EQ(c.bbox_w, 4);
        ASSERT_EQ(c.bbox_h, 4);
    }
    return true;
}

TEST(cv_connected_components_min_size) {
    // One big blob and one tiny blob
    auto src = make_gray(32, 32, 0.0f);
    ASSERT_TRUE(src != nullptr);

    // Big blob: 8x8
    for (i32 y = 4; y < 12; ++y) {
        f32* row = reinterpret_cast<f32*>(src->row(y));
        for (i32 x = 4; x < 12; ++x) {
            row[x * 4 + 0] = 1.0f;
            row[x * 4 + 1] = 1.0f;
            row[x * 4 + 2] = 1.0f;
        }
    }

    // Tiny blob: 1 pixel
    f32* row = reinterpret_cast<f32*>(src->row(25));
    row[25 * 4 + 0] = 1.0f;
    row[25 * 4 + 1] = 1.0f;
    row[25 * 4 + 2] = 1.0f;

    auto res = find_connected_components(*src, 10);
    ASSERT_TRUE(res.ok());
    // Only the big blob should survive min_size filter
    ASSERT_EQ(static_cast<i32>(res.value().size()), 1);
    ASSERT_EQ(res.value()[0].pixel_count, 64);
    return true;
}

TEST(cv_detect_edges_has_output) {
    auto src = make_square_image(64, 64, 16, 16, 32, 32);
    ASSERT_TRUE(src != nullptr);

    auto res = detect_edges(*src, 0.1f, 0.3f);
    ASSERT_TRUE(res.ok());
    auto edges = res.value();
    ASSERT_EQ(edges->width(), 64);
    ASSERT_EQ(edges->height(), 64);

    // There should be some edge pixels (white square has clear edges)
    i32 edge_count = 0;
    for (i32 y = 0; y < 64; ++y) {
        const f32* row = reinterpret_cast<const f32*>(edges->row(y));
        for (i32 x = 0; x < 64; ++x) {
            if (row[x * 4] > 0.5f) ++edge_count;
        }
    }
    ASSERT_TRUE(edge_count > 0);
    return true;
}

TEST(cv_detect_edges_uniform_no_edges) {
    auto src = make_gray(32, 32, 0.5f);
    ASSERT_TRUE(src != nullptr);

    auto res = detect_edges(*src, 0.1f, 0.3f);
    ASSERT_TRUE(res.ok());
    auto edges = res.value();

    // Uniform image should have no edges
    i32 edge_count = 0;
    for (i32 y = 0; y < 32; ++y) {
        const f32* row = reinterpret_cast<const f32*>(edges->row(y));
        for (i32 x = 0; x < 32; ++x) {
            if (row[x * 4] > 0.5f) ++edge_count;
        }
    }
    ASSERT_EQ(edge_count, 0);
    return true;
}
