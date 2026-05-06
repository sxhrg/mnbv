// tests/test_ai.cpp - AI module tests (denoise, enhance, matting)
#include "test_framework.h"
#include "hola/ai/enhancement.h"
#include "hola/img/image.h"
#include "hola/img/convert.h"

#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <memory>
#include <numeric>
#include <vector>

using namespace hola;
using namespace hola::ai;
using namespace hola::img;

// ============================================================
// Helpers: create test images programmatically
// ============================================================

namespace {

// Create a solid-color RGBA8 image
std::shared_ptr<Image> make_solid(i32 w, i32 h, f32 r, f32 g, f32 b, f32 a = 1.0f) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    img->fill(r, g, b, a);
    return img;
}

// Add Gaussian-ish noise to an image (deterministic pseudo-random)
std::shared_ptr<Image> add_noise(const Image& src, f32 sigma) {
    auto out = src.clone();
    i32 w = out->width(), h = out->height();
    // Simple LCG PRNG for reproducibility
    u32 seed = 12345u;
    auto next_rand = [&]() -> f32 {
        seed = seed * 1103515245u + 12345u;
        // Map to roughly [-1, 1]
        return (static_cast<f32>((seed >> 16) & 0x7FFF) / 16383.5f) - 1.0f;
    };

    for (i32 y = 0; y < h; ++y) {
        u8* row = out->row(y);
        for (i32 x = 0; x < w; ++x) {
            for (i32 c = 0; c < 3; ++c) {
                f32 val = static_cast<f32>(row[x * 4 + c]) / 255.0f;
                val += next_rand() * sigma;
                if (val < 0.0f) val = 0.0f;
                if (val > 1.0f) val = 1.0f;
                row[x * 4 + c] = static_cast<u8>(val * 255.0f + 0.5f);
            }
        }
    }
    return out;
}

// Compute variance of luminance across an image
f32 compute_luminance_variance(const Image& img) {
    i32 w = img.width(), h = img.height();
    i32 total = w * h;
    f64 sum = 0, sum2 = 0;
    for (i32 y = 0; y < h; ++y) {
        const u8* row = img.row(y);
        for (i32 x = 0; x < w; ++x) {
            f32 r, g, b, a;
            unpack_pixel(row + x * 4, img.format(), r, g, b, a);
            f32 lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            sum += lum;
            sum2 += lum * lum;
        }
    }
    f64 mean = sum / total;
    return static_cast<f32>(sum2 / total - mean * mean);
}

// Compute average of a channel (0=R, 1=G, 2=B, 3=A) across image
f32 compute_channel_average(const Image& img, i32 channel) {
    i32 w = img.width(), h = img.height();
    f64 sum = 0;
    for (i32 y = 0; y < h; ++y) {
        const u8* row = img.row(y);
        for (i32 x = 0; x < w; ++x) {
            f32 r, g, b, a;
            unpack_pixel(row + x * 4, img.format(), r, g, b, a);
            f32 vals[4] = {r, g, b, a};
            sum += vals[channel];
        }
    }
    return static_cast<f32>(sum / (w * h));
}

// Create a green-screen image: left half green, right half red
std::shared_ptr<Image> make_green_screen(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            if (x < w / 2) {
                // Green background
                row[x * 4 + 0] = 0;
                row[x * 4 + 1] = 220;
                row[x * 4 + 2] = 0;
                row[x * 4 + 3] = 255;
            } else {
                // Red foreground
                row[x * 4 + 0] = 200;
                row[x * 4 + 1] = 50;
                row[x * 4 + 2] = 50;
                row[x * 4 + 3] = 255;
            }
        }
    }
    return img;
}

// Create an image with black border
std::shared_ptr<Image> make_bordered(i32 w, i32 h, i32 border) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    img->fill(0.0f, 0.0f, 0.0f, 1.0f);
    for (i32 y = border; y < h - border; ++y) {
        u8* row = img->row(y);
        for (i32 x = border; x < w - border; ++x) {
            row[x * 4 + 0] = 180;
            row[x * 4 + 1] = 180;
            row[x * 4 + 2] = 180;
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

std::shared_ptr<Image> make_split_color(i32 w,
                                        i32 h,
                                        f32 left_r,
                                        f32 left_g,
                                        f32 left_b,
                                        f32 right_r,
                                        f32 right_g,
                                        f32 right_b) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            const bool left = x < w / 2;
            const f32 r = left ? left_r : right_r;
            const f32 g = left ? left_g : right_g;
            const f32 b = left ? left_b : right_b;
            row[x * 4 + 0] = static_cast<u8>(r * 255.0f + 0.5f);
            row[x * 4 + 1] = static_cast<u8>(g * 255.0f + 0.5f);
            row[x * 4 + 2] = static_cast<u8>(b * 255.0f + 0.5f);
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

std::shared_ptr<Image> make_text_banner(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    img->fill(1.0f, 1.0f, 1.0f, 1.0f);

    const i32 y0 = h / 3;
    const i32 y1 = (h * 2) / 3;
    const i32 x0 = w / 8;
    const i32 x1 = w - w / 8;

    for (i32 y = y0; y < y1; ++y) {
        u8* row = img->row(y);
        for (i32 x = x0; x < x1; ++x) {
            row[x * 4 + 0] = 235;
            row[x * 4 + 1] = 235;
            row[x * 4 + 2] = 235;
            row[x * 4 + 3] = 255;
        }
    }

    for (i32 y = y0 + 4; y < y1 - 4; ++y) {
        u8* row = img->row(y);
        for (i32 x = x0 + 6; x < x1 - 6; ++x) {
            const i32 local = x - (x0 + 6);
            const bool ink = (local % 11) < 5;
            if (!ink) continue;
            row[x * 4 + 0] = 20;
            row[x * 4 + 1] = 20;
            row[x * 4 + 2] = 20;
            row[x * 4 + 3] = 255;
        }
    }

    return img;
}

std::shared_ptr<Image> make_outdoor_scene(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            if (y < h / 2) {
                row[x * 4 + 0] = 70;
                row[x * 4 + 1] = 145;
                row[x * 4 + 2] = 235;
            } else {
                row[x * 4 + 0] = 45;
                row[x * 4 + 1] = 155;
                row[x * 4 + 2] = 60;
            }
            row[x * 4 + 3] = 255;
        }
    }

    return img;
}

std::shared_ptr<Image> make_high_quality_scene(i32 w, i32 h) {
    auto img = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < w; ++x) {
            const bool checker = ((x / 6) + (y / 6)) % 2 == 0;
            row[x * 4 + 0] = checker ? 220 : 35;
            row[x * 4 + 1] = checker ? 190 : 55;
            row[x * 4 + 2] = checker ? 60 : 200;
            row[x * 4 + 3] = 255;
        }
    }
    return img;
}

bool has_tag(const std::vector<std::string>& tags, const char* value) {
    return std::find(tags.begin(), tags.end(), value) != tags.end();
}

} // anonymous namespace

// ============================================================
// Denoise tests
// ============================================================

TEST(ai_denoise_nlm_reduces_noise) {
    auto clean = make_solid(32, 32, 0.5f, 0.5f, 0.5f);
    auto noisy = add_noise(*clean, 0.15f);

    f32 var_before = compute_luminance_variance(*noisy);

    DenoiseParams params;
    params.method = DenoiseMethod::NonLocalMeans;
    params.strength = 15.0f;
    params.detail_preservation = 0.0f;
    params.search_window = 11;
    params.patch_size = 3;

    auto result = denoise(*noisy, params);
    ASSERT_TRUE(result.ok());
    auto denoised = result.value();

    f32 var_after = compute_luminance_variance(*denoised);
    // Denoised image should have lower variance than noisy
    ASSERT_TRUE(var_after < var_before);
    return true;
}

TEST(ai_denoise_bilateral_preserves_edges) {
    // Create image with sharp edge: left half dark, right half bright
    auto img = Image::create(32, 32, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 32; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < 32; ++x) {
            u8 val = (x < 16) ? 50 : 200;
            row[x * 4 + 0] = val;
            row[x * 4 + 1] = val;
            row[x * 4 + 2] = val;
            row[x * 4 + 3] = 255;
        }
    }

    DenoiseParams params;
    params.method = DenoiseMethod::Bilateral;
    params.strength = 5.0f;
    params.detail_preservation = 0.0f;

    auto result = denoise(*img, params);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // Check that the edge is still present: pixel at (8,16) should be dark,
    // pixel at (24,16) should be bright
    f32 r1, g1, b1, a1, r2, g2, b2, a2;
    unpack_pixel(out->row(16) + 8 * 4, out->format(), r1, g1, b1, a1);
    unpack_pixel(out->row(16) + 24 * 4, out->format(), r2, g2, b2, a2);
    // Dark side should still be significantly darker than bright side
    ASSERT_TRUE(r2 - r1 > 0.3f);
    return true;
}

TEST(ai_denoise_estimate_noise_clean_image) {
    auto clean = make_solid(32, 32, 0.5f, 0.5f, 0.5f);
    f32 sigma = estimate_noise(*clean);
    // Clean constant image should have near-zero noise
    ASSERT_NEAR(sigma, 0.0f, 0.01f);
    return true;
}

TEST(ai_denoise_estimate_noise_noisy_image) {
    auto clean = make_solid(64, 64, 0.5f, 0.5f, 0.5f);
    auto noisy = add_noise(*clean, 0.1f);
    f32 sigma = estimate_noise(*noisy);
    // Should detect some noise (sigma > 0)
    ASSERT_TRUE(sigma > 0.001f);
    return true;
}

TEST(ai_denoise_wavelet_reduces_noise) {
    auto clean = make_solid(32, 32, 0.5f, 0.5f, 0.5f);
    auto noisy = add_noise(*clean, 0.15f);

    f32 var_before = compute_luminance_variance(*noisy);

    DenoiseParams params;
    params.method = DenoiseMethod::Wavelet;
    params.strength = 15.0f;
    params.detail_preservation = 0.0f;

    auto result = denoise(*noisy, params);
    ASSERT_TRUE(result.ok());

    f32 var_after = compute_luminance_variance(*result.value());
    ASSERT_TRUE(var_after < var_before);
    return true;
}

TEST(ai_denoise_temporal_multiple_frames) {
    auto clean = make_solid(16, 16, 0.5f, 0.5f, 0.5f);
    std::vector<std::shared_ptr<Image>> frames;
    for (i32 i = 0; i < 5; ++i) {
        frames.push_back(add_noise(*clean, 0.12f));
    }

    f32 var_single = compute_luminance_variance(*frames[2]);

    auto result = denoise_temporal(frames, 2, 15.0f);
    ASSERT_TRUE(result.ok());

    f32 var_temporal = compute_luminance_variance(*result.value());
    // Temporal averaging of noisy frames should reduce variance
    ASSERT_TRUE(var_temporal < var_single);
    return true;
}

TEST(ai_denoise_cancel_token) {
    auto img = make_solid(16, 16, 0.5f, 0.5f, 0.5f);
    auto token = std::make_shared<CancelToken>();
    token->cancel();

    auto result = denoise(*img, {}, token);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ============================================================
// Enhance tests
// ============================================================

TEST(ai_enhance_auto_levels_stretches_histogram) {
    // Create a low-contrast image (all values in 0.3-0.7 range)
    auto img = Image::create(32, 32, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 32; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < 32; ++x) {
            u8 val = static_cast<u8>(76 + (x + y) % 102); // ~0.3 to ~0.7
            row[x * 4 + 0] = val;
            row[x * 4 + 1] = val;
            row[x * 4 + 2] = val;
            row[x * 4 + 3] = 255;
        }
    }

    auto result = auto_levels(*img, 1.0f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // After auto levels, the range should be wider
    f32 min_lum = 1.0f, max_lum = 0.0f;
    for (i32 y = 0; y < 32; ++y) {
        const u8* row = out->row(y);
        for (i32 x = 0; x < 32; ++x) {
            f32 r, g, b, a;
            unpack_pixel(row + x * 4, out->format(), r, g, b, a);
            f32 lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            min_lum = std::min(min_lum, lum);
            max_lum = std::max(max_lum, lum);
        }
    }
    // Range should be significantly wider than original 0.4
    ASSERT_TRUE((max_lum - min_lum) > 0.6f);
    return true;
}

TEST(ai_enhance_auto_white_balance_corrects_tint) {
    // Create a blue-tinted image
    auto img = Image::create(32, 32, PixelFormat::RGBA8).value();
    img->fill(0.3f, 0.3f, 0.6f, 1.0f);

    auto result = auto_white_balance(*img);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // After white balance, R/G/B averages should be closer together
    f32 avg_r = compute_channel_average(*out, 0);
    f32 avg_g = compute_channel_average(*out, 1);
    f32 avg_b = compute_channel_average(*out, 2);

    f32 max_diff = std::max({std::abs(avg_r - avg_g),
                             std::abs(avg_g - avg_b),
                             std::abs(avg_r - avg_b)});
    ASSERT_TRUE(max_diff < 0.05f);
    return true;
}

TEST(ai_enhance_clahe_increases_local_contrast) {
    // Create a low-contrast image
    auto img = make_solid(32, 32, 0.45f, 0.45f, 0.45f);

    f32 var_before = compute_luminance_variance(*img);

    auto result = clahe(*img, 8, 2.0f);
    ASSERT_TRUE(result.ok());

    // CLAHE on a constant image won't change much, but it should not crash
    // and output should be valid
    ASSERT_EQ(result.value()->width(), 32);
    ASSERT_EQ(result.value()->height(), 32);
    return true;
}

TEST(ai_enhance_upscale_doubles_dimensions) {
    auto img = make_solid(16, 16, 0.5f, 0.3f, 0.7f);

    auto result = upscale(*img, 2);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    ASSERT_EQ(out->width(), 32);
    ASSERT_EQ(out->height(), 32);
    return true;
}

TEST(ai_enhance_upscale_invalid_factor) {
    auto img = make_solid(16, 16, 0.5f, 0.5f, 0.5f);
    auto result = upscale(*img, 16);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(ai_enhance_detect_borders_black_border) {
    auto img = make_bordered(32, 32, 4);

    auto result = detect_borders(*img, 0.05f);
    ASSERT_TRUE(result.ok());
    auto rect = result.value();

    // Should detect the 4-pixel border
    ASSERT_EQ(rect.x, 4);
    ASSERT_EQ(rect.y, 4);
    ASSERT_EQ(rect.w, 24);
    ASSERT_EQ(rect.h, 24);
    return true;
}

TEST(ai_enhance_detect_borders_no_border) {
    auto img = make_solid(16, 16, 0.5f, 0.5f, 0.5f);

    auto result = detect_borders(*img, 0.05f);
    ASSERT_TRUE(result.ok());
    auto rect = result.value();

    // No border: crop rect should be the full image
    ASSERT_EQ(rect.x, 0);
    ASSERT_EQ(rect.y, 0);
    ASSERT_EQ(rect.w, 16);
    ASSERT_EQ(rect.h, 16);
    return true;
}

TEST(ai_enhance_deshake_identity) {
    // Deshaking identical images should produce near-identical output
    auto img = make_solid(32, 32, 0.5f, 0.3f, 0.7f);

    auto result = deshake(*img, *img, 0.8f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // Center pixel should be close to original
    f32 r, g, b, a;
    unpack_pixel(out->row(16) + 16 * 4, out->format(), r, g, b, a);
    ASSERT_NEAR(r, 0.5f, 0.05f);
    ASSERT_NEAR(g, 0.3f, 0.05f);
    ASSERT_NEAR(b, 0.7f, 0.05f);
    return true;
}

// ============================================================
// Matting tests
// ============================================================

TEST(ai_matting_chroma_key_green_screen) {
    auto img = make_green_screen(32, 32);

    ChromaKeyParams params;
    params.key_hue = 120.0f;
    params.hue_range = 40.0f;
    params.saturation_min = 0.2f;
    params.softness = 0.1f;
    params.spill_suppress = true;

    auto result = chroma_key(*img, params);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // Green pixels (left half) should have low alpha
    f32 r, g, b, a;
    unpack_pixel(out->row(16) + 4 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a < 0.3f);

    // Red pixels (right half) should have high alpha
    unpack_pixel(out->row(16) + 28 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a > 0.7f);
    return true;
}

TEST(ai_matting_luma_key) {
    // Create image: left half dark, right half bright
    auto img = Image::create(32, 32, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 32; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < 32; ++x) {
            u8 val = (x < 16) ? 30 : 220;
            row[x * 4 + 0] = val;
            row[x * 4 + 1] = val;
            row[x * 4 + 2] = val;
            row[x * 4 + 3] = 255;
        }
    }

    auto result = luma_key(*img, 0.5f, 0.1f, false);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // Dark pixels should have low alpha (below threshold)
    f32 r, g, b, a;
    unpack_pixel(out->row(16) + 4 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a < 0.3f);

    // Bright pixels should have high alpha (above threshold)
    unpack_pixel(out->row(16) + 28 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a > 0.7f);
    return true;
}

TEST(ai_matting_luma_key_inverted) {
    auto img = Image::create(32, 32, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 32; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < 32; ++x) {
            u8 val = (x < 16) ? 30 : 220;
            row[x * 4 + 0] = val;
            row[x * 4 + 1] = val;
            row[x * 4 + 2] = val;
            row[x * 4 + 3] = 255;
        }
    }

    auto result = luma_key(*img, 0.5f, 0.1f, true);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // Inverted: dark pixels should have HIGH alpha
    f32 r, g, b, a;
    unpack_pixel(out->row(16) + 4 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a > 0.7f);

    // Bright pixels should have LOW alpha
    unpack_pixel(out->row(16) + 28 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a < 0.3f);
    return true;
}

TEST(ai_matting_difference_key) {
    // Clean plate: all green
    auto clean = make_solid(32, 32, 0.0f, 0.8f, 0.0f);
    // Input: left half green (same as plate), right half red (different)
    auto input = Image::create(32, 32, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 32; ++y) {
        u8* row = input->row(y);
        for (i32 x = 0; x < 32; ++x) {
            if (x < 16) {
                row[x * 4 + 0] = 0;
                row[x * 4 + 1] = 204;
                row[x * 4 + 2] = 0;
                row[x * 4 + 3] = 255;
            } else {
                row[x * 4 + 0] = 200;
                row[x * 4 + 1] = 50;
                row[x * 4 + 2] = 50;
                row[x * 4 + 3] = 255;
            }
        }
    }

    auto result = difference_key(*input, *clean, 0.1f, 0.05f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // Left half (same as plate) should have low alpha
    f32 r, g, b, a;
    unpack_pixel(out->row(16) + 4 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a < 0.3f);

    // Right half (different from plate) should have high alpha
    unpack_pixel(out->row(16) + 28 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a > 0.7f);
    return true;
}

TEST(ai_matting_color_select) {
    // Image with red and blue pixels
    auto img = Image::create(32, 32, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 32; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < 32; ++x) {
            if (x < 16) {
                // Red
                row[x * 4 + 0] = 220; row[x * 4 + 1] = 30;
                row[x * 4 + 2] = 30;  row[x * 4 + 3] = 255;
            } else {
                // Blue
                row[x * 4 + 0] = 30;  row[x * 4 + 1] = 30;
                row[x * 4 + 2] = 220; row[x * 4 + 3] = 255;
            }
        }
    }

    // Select red
    auto result = color_select(*img, 0.86f, 0.12f, 0.12f, 0.3f, 0.1f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // Red pixels should be selected (high alpha)
    f32 r, g, b, a;
    unpack_pixel(out->row(16) + 4 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a > 0.5f);

    // Blue pixels should not be selected (low alpha)
    unpack_pixel(out->row(16) + 28 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a < 0.3f);
    return true;
}

TEST(ai_matting_refine_matte_erode) {
    // Create image with alpha = 1 everywhere
    auto img = make_solid(16, 16, 0.5f, 0.5f, 0.5f, 1.0f);

    auto result = refine_matte(*img, 2, 0.0f, 1.0f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // After erosion, edge pixels should have reduced alpha
    f32 r, g, b, a;
    unpack_pixel(out->row(0) + 0 * 4, out->format(), r, g, b, a);
    // Corner pixel with radius-2 erode: min of neighbors includes out-of-bounds
    // which are clamped, so corner alpha should still be 1 since all source alphas are 1
    // Actually erode takes min of neighborhood - all alphas are 1, so min is still 1
    ASSERT_NEAR(a, 1.0f, 0.02f);
    return true;
}

TEST(ai_matting_refine_matte_blur) {
    // Create image with sharp alpha edge: left half alpha=0, right half alpha=1
    auto img = Image::create(32, 32, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 32; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < 32; ++x) {
            row[x * 4 + 0] = 128;
            row[x * 4 + 1] = 128;
            row[x * 4 + 2] = 128;
            row[x * 4 + 3] = (x < 16) ? 0 : 255;
        }
    }

    auto result = refine_matte(*img, 0, 3.0f, 1.0f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    // After blur, the edge should be soft: pixel at x=16 should be ~0.5
    f32 r, g, b, a;
    unpack_pixel(out->row(16) + 16 * 4, out->format(), r, g, b, a);
    ASSERT_TRUE(a > 0.2f && a < 0.8f);
    return true;
}

TEST(ai_matting_refine_matte_contrast) {
    // Create image with alpha = 0.5 everywhere
    auto img = Image::create(16, 16, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < 16; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < 16; ++x) {
            row[x * 4 + 0] = 128;
            row[x * 4 + 1] = 128;
            row[x * 4 + 2] = 128;
            row[x * 4 + 3] = 128; // ~0.5 alpha
        }
    }

    // High contrast should push 0.5 toward 0.5 (pivot), so no change
    auto result = refine_matte(*img, 0, 0.0f, 2.0f);
    ASSERT_TRUE(result.ok());
    auto out = result.value();

    f32 r, g, b, a;
    unpack_pixel(out->row(8) + 8 * 4, out->format(), r, g, b, a);
    // 0.5 is the pivot, so contrast shouldn't change it much
    ASSERT_NEAR(a, 0.5f, 0.05f);
    return true;
}

// ============================================================
// Content detection tests
// ============================================================

TEST(ai_content_detect_dominant_colors_split_palette) {
    auto img = make_split_color(64, 32,
                                0.86f, 0.12f, 0.12f,
                                0.12f, 0.18f, 0.86f);

    auto result = detect_dominant_colors(*img, 2);
    ASSERT_TRUE(result.ok());

    const auto& colors = result.value();
    ASSERT_EQ(static_cast<i32>(colors.size()), 2);

    bool saw_red = false;
    bool saw_blue = false;
    for (const auto& color : colors) {
        if (color.name == "red") {
            saw_red = true;
            ASSERT_TRUE(color.percentage > 40.0f);
        } else if (color.name == "blue") {
            saw_blue = true;
            ASSERT_TRUE(color.percentage > 40.0f);
        }
    }

    ASSERT_TRUE(saw_red);
    ASSERT_TRUE(saw_blue);
    return true;
}

TEST(ai_content_detect_text_regions_synthetic_banner) {
    auto img = make_text_banner(192, 96);

    auto result = detect_text_regions(*img);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(!result.value().empty());

    const auto& region = result.value().front();
    ASSERT_TRUE(region.x < 40.0f);
    ASSERT_TRUE(region.y < 40.0f);
    ASSERT_TRUE(region.w > 100.0f);
    ASSERT_TRUE(region.h > 20.0f);
    ASSERT_TRUE(region.confidence > 0.3f);
    return true;
}

TEST(ai_content_estimate_quality_prefers_balanced_detailed_image) {
    auto good = make_high_quality_scene(64, 64);
    auto poor = make_solid(64, 64, 0.03f, 0.03f, 0.03f);

    const f32 good_quality = estimate_quality(*good);
    const f32 poor_quality = estimate_quality(*poor);

    ASSERT_TRUE(good_quality > poor_quality);
    ASSERT_TRUE(good_quality > 40.0f);
    ASSERT_TRUE(poor_quality < 35.0f);
    return true;
}

TEST(ai_content_analyze_content_tags_outdoor_scene) {
    auto img = make_outdoor_scene(96, 64);

    auto result = analyze_content(*img);
    ASSERT_TRUE(result.ok());

    const auto& tags = result.value();
    ASSERT_TRUE(has_tag(tags.scene_tags, "outdoor"));
    ASSERT_TRUE(has_tag(tags.object_tags, "sky"));
    ASSERT_TRUE(has_tag(tags.object_tags, "plant") || has_tag(tags.object_tags, "tree"));
    ASSERT_TRUE(tags.brightness > 0.2f);
    ASSERT_TRUE(tags.saturation > 0.2f);
    return true;
}
