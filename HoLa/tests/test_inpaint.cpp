// tests/test_inpaint.cpp - 修复、补丁与纹理合成测试
#include "test_framework.h"
#include "hola/img/inpaint.h"

#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::img;

// ---- inpaint_nearest ----

TEST(inp_nearest_single_pixel) {
    // 3x3图像，中心像素需修复，周围全为1.0
    const i32 W = 3, H = 3, C = 1;
    f32 src[W * H] = {
        1.0f, 1.0f, 1.0f,
        1.0f, 0.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
    };
    u8 mask[W * H] = {
        255, 255, 255,
        255,   0, 255,
        255, 255, 255,
    };
    f32 dst[W * H] = {};
    inpaint_nearest(src, mask, dst, W, H, C, 2);
    // 中心应被最近邻填充为1.0
    ASSERT_NEAR(dst[4], 1.0f, 1e-5f);
    // 其他像素保持不变
    ASSERT_NEAR(dst[0], 1.0f, 1e-5f);
    ASSERT_NEAR(dst[8], 1.0f, 1e-5f);
    return true;
}

TEST(inp_nearest_multichannel) {
    // 3x3 RGB图像，中心需修复
    const i32 W = 3, H = 3, C = 3;
    std::vector<f32> src(W * H * C, 0.0f);
    std::vector<u8> mask(W * H, 255);
    // 所有有效像素设为 (0.5, 0.7, 0.9)
    for (i32 i = 0; i < W * H; ++i) {
        src[i * C + 0] = 0.5f;
        src[i * C + 1] = 0.7f;
        src[i * C + 2] = 0.9f;
    }
    // 中心需修复
    mask[4] = 0;
    src[4 * C + 0] = 0.0f;
    src[4 * C + 1] = 0.0f;
    src[4 * C + 2] = 0.0f;

    std::vector<f32> dst(W * H * C, 0.0f);
    inpaint_nearest(src.data(), mask.data(), dst.data(), W, H, C, 2);

    ASSERT_NEAR(dst[4 * C + 0], 0.5f, 1e-5f);
    ASSERT_NEAR(dst[4 * C + 1], 0.7f, 1e-5f);
    ASSERT_NEAR(dst[4 * C + 2], 0.9f, 1e-5f);
    return true;
}

TEST(inp_nearest_no_valid_neighbor) {
    // 全部需修复，radius内无有效像素
    const i32 W = 3, H = 3, C = 1;
    f32 src[W * H] = {0};
    u8 mask[W * H] = {0}; // 全部需修复
    f32 dst[W * H] = {99.0f, 99.0f, 99.0f, 99.0f, 99.0f, 99.0f, 99.0f, 99.0f, 99.0f};
    inpaint_nearest(src, mask, dst, W, H, C, 1);
    // 无有效邻居，应填零
    for (i32 i = 0; i < W * H; ++i) {
        ASSERT_NEAR(dst[i], 0.0f, 1e-5f);
    }
    return true;
}

TEST(inp_nearest_edge_pixel) {
    // 4x4图像，左上角需修复
    const i32 W = 4, H = 4, C = 1;
    std::vector<f32> src(W * H, 0.8f);
    std::vector<u8> mask(W * H, 255);
    mask[0] = 0;
    src[0] = 0.0f;

    std::vector<f32> dst(W * H, 0.0f);
    inpaint_nearest(src.data(), mask.data(), dst.data(), W, H, C, 3);
    ASSERT_NEAR(dst[0], 0.8f, 1e-5f);
    return true;
}

// ---- inpaint_bilinear ----

TEST(inp_bilinear_single_pixel) {
    const i32 W = 3, H = 3, C = 1;
    f32 src[W * H] = {
        1.0f, 1.0f, 1.0f,
        1.0f, 0.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
    };
    u8 mask[W * H] = {
        255, 255, 255,
        255,   0, 255,
        255, 255, 255,
    };
    f32 dst[W * H] = {};
    inpaint_bilinear(src, mask, dst, W, H, C, 2);
    // 距离加权平均，所有邻居都是1.0，结果应接近1.0
    ASSERT_NEAR(dst[4], 1.0f, 1e-3f);
    return true;
}

TEST(inp_bilinear_gradient) {
    // 5x1行图像，两端有值，中间需修复
    const i32 W = 5, H = 1, C = 1;
    f32 src[5] = {0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    u8 mask[5] = {255, 0, 0, 0, 255};
    f32 dst[5] = {};
    inpaint_bilinear(src, mask, dst, W, H, C, 5);
    // 端点保持
    ASSERT_NEAR(dst[0], 0.0f, 1e-5f);
    ASSERT_NEAR(dst[4], 1.0f, 1e-5f);
    // 中间值应在0~1之间，且递增
    ASSERT_TRUE(dst[1] >= 0.0f && dst[1] <= 1.0f);
    ASSERT_TRUE(dst[2] >= 0.0f && dst[2] <= 1.0f);
    ASSERT_TRUE(dst[3] >= 0.0f && dst[3] <= 1.0f);
    ASSERT_TRUE(dst[1] < dst[2] || dst[2] < dst[3]); // 至少部分递增
    return true;
}

TEST(inp_bilinear_multichannel) {
    const i32 W = 3, H = 3, C = 3;
    std::vector<f32> src(W * H * C, 0.0f);
    std::vector<u8> mask(W * H, 255);
    for (i32 i = 0; i < W * H; ++i) {
        src[i * C + 0] = 0.2f;
        src[i * C + 1] = 0.5f;
        src[i * C + 2] = 0.8f;
    }
    mask[4] = 0;
    src[4 * C + 0] = 0.0f;
    src[4 * C + 1] = 0.0f;
    src[4 * C + 2] = 0.0f;

    std::vector<f32> dst(W * H * C, 0.0f);
    inpaint_bilinear(src.data(), mask.data(), dst.data(), W, H, C, 2);

    ASSERT_NEAR(dst[4 * C + 0], 0.2f, 1e-3f);
    ASSERT_NEAR(dst[4 * C + 1], 0.5f, 1e-3f);
    ASSERT_NEAR(dst[4 * C + 2], 0.8f, 1e-3f);
    return true;
}

// ---- patch_copy ----

TEST(inp_patch_copy_basic) {
    const i32 W = 4, H = 4, C = 1;
    std::vector<f32> src(W * H * C, 0.0f);
    std::vector<f32> dst(W * H * C, 0.0f);
    // 源区域(0,0)~(1,1)设为1.0
    src[0] = 1.0f; src[1] = 1.0f;
    src[4] = 1.0f; src[5] = 1.0f;

    patch_copy(src.data(), dst.data(), 0, 0, 2, 2, 2, 2, W, H, C);
    // dst(2,2)~(3,3)应为1.0
    ASSERT_NEAR(dst[2 * W + 2], 1.0f, 1e-5f);
    ASSERT_NEAR(dst[2 * W + 3], 1.0f, 1e-5f);
    ASSERT_NEAR(dst[3 * W + 2], 1.0f, 1e-5f);
    ASSERT_NEAR(dst[3 * W + 3], 1.0f, 1e-5f);
    // 其他位置应为0
    ASSERT_NEAR(dst[0], 0.0f, 1e-5f);
    ASSERT_NEAR(dst[1], 0.0f, 1e-5f);
    return true;
}

TEST(inp_patch_copy_multichannel) {
    const i32 W = 4, H = 4, C = 3;
    std::vector<f32> src(W * H * C, 0.0f);
    std::vector<f32> dst(W * H * C, 0.0f);
    // 源(1,1)设为(0.1, 0.2, 0.3)
    i32 si = (1 * W + 1) * C;
    src[si + 0] = 0.1f; src[si + 1] = 0.2f; src[si + 2] = 0.3f;

    patch_copy(src.data(), dst.data(), 1, 1, 2, 2, 1, 1, W, H, C);
    i32 di = (2 * W + 2) * C;
    ASSERT_NEAR(dst[di + 0], 0.1f, 1e-5f);
    ASSERT_NEAR(dst[di + 1], 0.2f, 1e-5f);
    ASSERT_NEAR(dst[di + 2], 0.3f, 1e-5f);
    return true;
}

TEST(inp_patch_copy_clipped) {
    // 补丁超出边界，应安全裁剪
    const i32 W = 4, H = 4, C = 1;
    std::vector<f32> src(W * H * C, 1.0f);
    std::vector<f32> dst(W * H * C, 0.0f);
    // 从(3,3)复制2x2到(3,3)，只有(3,3)在范围内
    patch_copy(src.data(), dst.data(), 3, 3, 3, 3, 2, 2, W, H, C);
    ASSERT_NEAR(dst[3 * W + 3], 1.0f, 1e-5f);
    ASSERT_NEAR(dst[3 * W + 2], 0.0f, 1e-5f);
    return true;
}

// ---- patch_blend ----

TEST(inp_patch_blend_half) {
    const i32 W = 4, H = 4, C = 1;
    std::vector<f32> src(W * H * C, 1.0f);
    std::vector<f32> dst(W * H * C, 0.0f);

    patch_blend(src.data(), dst.data(), 0, 0, 0, 0, 2, 2, W, H, C, 0.5f);
    ASSERT_NEAR(dst[0], 0.5f, 1e-5f);
    ASSERT_NEAR(dst[1], 0.5f, 1e-5f);
    ASSERT_NEAR(dst[W], 0.5f, 1e-5f);
    ASSERT_NEAR(dst[W + 1], 0.5f, 1e-5f);
    // 未覆盖区域保持0
    ASSERT_NEAR(dst[2], 0.0f, 1e-5f);
    return true;
}

TEST(inp_patch_blend_full) {
    const i32 W = 3, H = 3, C = 1;
    std::vector<f32> src(W * H * C, 0.8f);
    std::vector<f32> dst(W * H * C, 0.2f);

    patch_blend(src.data(), dst.data(), 0, 0, 0, 0, 3, 3, W, H, C, 1.0f);
    for (i32 i = 0; i < W * H; ++i) {
        ASSERT_NEAR(dst[i], 0.8f, 1e-5f);
    }
    return true;
}

TEST(inp_patch_blend_zero) {
    const i32 W = 3, H = 3, C = 1;
    std::vector<f32> src(W * H * C, 0.8f);
    std::vector<f32> dst(W * H * C, 0.2f);

    patch_blend(src.data(), dst.data(), 0, 0, 0, 0, 3, 3, W, H, C, 0.0f);
    for (i32 i = 0; i < W * H; ++i) {
        ASSERT_NEAR(dst[i], 0.2f, 1e-5f);
    }
    return true;
}

TEST(inp_patch_blend_multichannel) {
    const i32 W = 4, H = 4, C = 3;
    std::vector<f32> src(W * H * C, 0.0f);
    std::vector<f32> dst(W * H * C, 0.0f);
    // src(0,0) = (1.0, 0.5, 0.0)
    src[0] = 1.0f; src[1] = 0.5f; src[2] = 0.0f;
    // dst(1,1) = (0.0, 0.0, 1.0)
    i32 di = (1 * W + 1) * C;
    dst[di + 0] = 0.0f; dst[di + 1] = 0.0f; dst[di + 2] = 1.0f;

    patch_blend(src.data(), dst.data(), 0, 0, 1, 1, 1, 1, W, H, C, 0.5f);
    // dst(1,1) = lerp((0,0,1), (1,0.5,0), 0.5) = (0.5, 0.25, 0.5)
    ASSERT_NEAR(dst[di + 0], 0.5f, 1e-5f);
    ASSERT_NEAR(dst[di + 1], 0.25f, 1e-5f);
    ASSERT_NEAR(dst[di + 2], 0.5f, 1e-5f);
    return true;
}
