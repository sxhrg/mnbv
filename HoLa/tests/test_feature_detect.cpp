// tests/test_feature_detect.cpp - 特征点检测测试
#include "test_framework.h"
#include "hola/cv/feature_detect.h"
#include <cstring>

using namespace hola;
using namespace hola::cv;

// 合成角点图像：黑色背景上的白色方块（4个角点）
static std::vector<f32> make_corner_image(i32 w, i32 h,
    i32 sx, i32 sy, i32 sw, i32 sh)
{
    std::vector<f32> img(w * h, 0.0f);
    for (i32 y = sy; y < sy + sh && y < h; ++y)
        for (i32 x = sx; x < sx + sw && x < w; ++x)
            img[y * w + x] = 1.0f;
    return img;
}

// 均匀灰度图
static std::vector<f32> make_uniform(i32 w, i32 h, f32 v) {
    return std::vector<f32>(w * h, v);
}

// ---- harris_corners 测试 ----

TEST(feature_detect_harris_finds_corners) {
    // 白色方块在黑色背景上，应检测到角点
    auto img = make_corner_image(64, 64, 16, 16, 32, 32);
    std::vector<Keypoint> kps;
    harris_corners(img.data(), 64, 64, 0.0001f, kps);

    // 应至少检测到4个角点附近的点
    ASSERT_TRUE(kps.size() >= 4);

    // 所有角点响应应为正
    for (auto& kp : kps) {
        ASSERT_TRUE(kp.response > 0.0f);
    }

    // 角点应在方块角附近（容差5像素）
    bool found_tl = false, found_tr = false, found_bl = false, found_br = false;
    for (auto& kp : kps) {
        if (std::abs(kp.x - 16) < 5 && std::abs(kp.y - 16) < 5) found_tl = true;
        if (std::abs(kp.x - 47) < 5 && std::abs(kp.y - 16) < 5) found_tr = true;
        if (std::abs(kp.x - 16) < 5 && std::abs(kp.y - 47) < 5) found_bl = true;
        if (std::abs(kp.x - 47) < 5 && std::abs(kp.y - 47) < 5) found_br = true;
    }
    ASSERT_TRUE(found_tl || found_tr || found_bl || found_br);
    return true;
}

TEST(feature_detect_harris_uniform_no_corners) {
    auto img = make_uniform(32, 32, 0.5f);
    std::vector<Keypoint> kps;
    harris_corners(img.data(), 32, 32, 0.0001f, kps);
    ASSERT_EQ(static_cast<i32>(kps.size()), 0);
    return true;
}

TEST(feature_detect_harris_null_input) {
    std::vector<Keypoint> kps;
    harris_corners(nullptr, 32, 32, 0.01f, kps);
    ASSERT_EQ(static_cast<i32>(kps.size()), 0);
    return true;
}

TEST(feature_detect_harris_small_image) {
    // 2x2太小，不应崩溃
    std::vector<f32> img = {0, 1, 1, 0};
    std::vector<Keypoint> kps;
    harris_corners(img.data(), 2, 2, 0.0001f, kps);
    // 2x2 < 3，应直接返回空
    ASSERT_EQ(static_cast<i32>(kps.size()), 0);
    return true;
}

// ---- non_max_suppression 测试 ----

TEST(feature_detect_nms_basic) {
    std::vector<Keypoint> kps;
    // 两个很近的点，响应不同
    kps.push_back({10.0f, 10.0f, 1, 0, 100.0f, 0});
    kps.push_back({11.0f, 10.0f, 1, 0, 50.0f, 0});
    // 一个远处的点
    kps.push_back({50.0f, 50.0f, 1, 0, 80.0f, 0});

    non_max_suppression(kps, 5.0f);

    // 近处两个点应只保留响应更高的那个
    ASSERT_EQ(static_cast<i32>(kps.size()), 2);
    // 第一个应是响应最高的
    ASSERT_NEAR(kps[0].response, 100.0f, 0.01f);
    ASSERT_NEAR(kps[1].response, 80.0f, 0.01f);
    return true;
}

TEST(feature_detect_nms_empty) {
    std::vector<Keypoint> kps;
    non_max_suppression(kps, 5.0f);
    ASSERT_EQ(static_cast<i32>(kps.size()), 0);
    return true;
}

TEST(feature_detect_nms_zero_radius) {
    std::vector<Keypoint> kps;
    kps.push_back({10.0f, 10.0f, 1, 0, 100.0f, 0});
    kps.push_back({11.0f, 10.0f, 1, 0, 50.0f, 0});
    non_max_suppression(kps, 0.0f);
    // radius <= 0 不做抑制
    ASSERT_EQ(static_cast<i32>(kps.size()), 2);
    return true;
}

TEST(feature_detect_nms_all_far_apart) {
    std::vector<Keypoint> kps;
    kps.push_back({0.0f, 0.0f, 1, 0, 10.0f, 0});
    kps.push_back({100.0f, 100.0f, 1, 0, 20.0f, 0});
    kps.push_back({200.0f, 200.0f, 1, 0, 30.0f, 0});
    non_max_suppression(kps, 5.0f);
    ASSERT_EQ(static_cast<i32>(kps.size()), 3);
    return true;
}

// ---- match_descriptors_bruteforce 测试 ----

TEST(feature_detect_match_identical) {
    // 两组完全相同的描述子应完美匹配
    std::vector<FeatureDescriptor> a(3);
    std::vector<FeatureDescriptor> b(3);
    for (i32 i = 0; i < 3; ++i) {
        a[i].data.resize(32, 0);
        b[i].data.resize(32, 0);
        // 每个描述子不同
        a[i].data[0] = static_cast<u8>(i * 37);
        b[i].data[0] = static_cast<u8>(i * 37);
        // 加入更多差异使比率测试通过
        a[i].data[1] = static_cast<u8>(i * 73 + 11);
        b[i].data[1] = static_cast<u8>(i * 73 + 11);
    }

    auto matches = match_descriptors_bruteforce(
        std::span<const FeatureDescriptor>(a),
        std::span<const FeatureDescriptor>(b));

    // 完全相同的描述子，距离为0，比率测试通过
    ASSERT_EQ(static_cast<i32>(matches.size()), 3);
    for (auto& [ai, bi] : matches) {
        ASSERT_EQ(ai, bi);
    }
    return true;
}

TEST(feature_detect_match_empty) {
    std::vector<FeatureDescriptor> a;
    std::vector<FeatureDescriptor> b(3);
    for (auto& d : b) d.data.resize(32, 0);

    auto matches = match_descriptors_bruteforce(
        std::span<const FeatureDescriptor>(a),
        std::span<const FeatureDescriptor>(b));
    ASSERT_EQ(static_cast<i32>(matches.size()), 0);
    return true;
}

TEST(feature_detect_match_no_good_match) {
    // 所有描述子都一样，比率测试应拒绝（best == second）
    std::vector<FeatureDescriptor> a(1);
    std::vector<FeatureDescriptor> b(3);
    a[0].data.resize(32, 0);
    for (auto& d : b) d.data.resize(32, 0);

    auto matches = match_descriptors_bruteforce(
        std::span<const FeatureDescriptor>(a),
        std::span<const FeatureDescriptor>(b));
    // 所有距离相同(0)，second_dist == 0，比率测试 second_dist > 0 失败
    ASSERT_EQ(static_cast<i32>(matches.size()), 0);
    return true;
}
