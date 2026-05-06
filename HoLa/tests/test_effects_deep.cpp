// tests/test_effects_deep.cpp - Deep tests for effect implementations
#include "test_framework.h"
#include "hola/effects/effect_impl.h"
#include "hola/img/image.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>

using namespace hola;
using namespace hola::img;

// Helper: create a solid-color test image
static std::shared_ptr<Image> make_solid(i32 w, i32 h, f32 r, f32 g, f32 b, f32 a = 1.0f) {
    auto res = Image::create(w, h, PixelFormat::RGBA8);
    if (!res.ok()) return nullptr;
    auto img = res.value();
    img->fill(r, g, b, a);
    return img;
}

// Helper: read center pixel as RGBA floats
static void read_center(const Image& img, f32& r, f32& g, f32& b, f32& a) {
    i32 cx = img.width() / 2;
    i32 cy = img.height() / 2;
    unpack_pixel(img.row(cy) + cx * 4, img.format(), r, g, b, a);
}

// Helper: average pixel value across entire image
static void read_average(const Image& img, f32& ar, f32& ag, f32& ab, f32& aa) {
    ar = ag = ab = aa = 0.0f;
    i32 count = img.width() * img.height();
    for (i32 y = 0; y < img.height(); ++y) {
        for (i32 x = 0; x < img.width(); ++x) {
            f32 r, g, b, a;
            unpack_pixel(img.row(y) + x * 4, img.format(), r, g, b, a);
            ar += r; ag += g; ab += b; aa += a;
        }
    }
    ar /= count; ag /= count; ab /= count; aa /= count;
}

// ============================================================
// EffectFactory tests
// ============================================================

TEST(effect_factory_register_builtins) {
    EffectFactory factory;
    factory.register_builtins();
    auto ids = factory.all_effect_ids();
    ASSERT_EQ(static_cast<i32>(ids.size()), 10);
    return true;
}

TEST(effect_factory_has_all_effects) {
    EffectFactory factory;
    factory.register_builtins();
    ASSERT_TRUE(factory.has("filter.blur.gaussian"));
    ASSERT_TRUE(factory.has("filter.blur.box"));
    ASSERT_TRUE(factory.has("filter.sharpen"));
    ASSERT_TRUE(factory.has("color.brightness_contrast"));
    ASSERT_TRUE(factory.has("color.hsl"));
    ASSERT_TRUE(factory.has("color.exposure"));
    ASSERT_TRUE(factory.has("color.levels"));
    ASSERT_TRUE(factory.has("color.tonemap"));
    ASSERT_TRUE(factory.has("transition.dissolve"));
    ASSERT_TRUE(factory.has("color.invert"));
    return true;
}

TEST(effect_factory_create_each) {
    EffectFactory factory;
    factory.register_builtins();
    auto ids = factory.all_effect_ids();
    for (auto& id : ids) {
        auto effect = factory.create(id);
        ASSERT_TRUE(effect != nullptr);
        ASSERT_EQ(effect->type_id(), id);
    }
    return true;
}

TEST(effect_factory_create_unknown_returns_null) {
    EffectFactory factory;
    factory.register_builtins();
    auto effect = factory.create("nonexistent.effect");
    ASSERT_TRUE(effect == nullptr);
    return true;
}

TEST(effect_factory_effects_in_category_filter) {
    EffectFactory factory;
    factory.register_builtins();
    auto filters = factory.effects_in_category("Filter");
    ASSERT_EQ(static_cast<i32>(filters.size()), 3);
    return true;
}

TEST(effect_factory_effects_in_category_color) {
    EffectFactory factory;
    factory.register_builtins();
    auto colors = factory.effects_in_category("Color");
    ASSERT_EQ(static_cast<i32>(colors.size()), 6);
    return true;
}

TEST(effect_factory_effects_in_category_transition) {
    EffectFactory factory;
    factory.register_builtins();
    auto transitions = factory.effects_in_category("Transition");
    ASSERT_EQ(static_cast<i32>(transitions.size()), 1);
    return true;
}

// ============================================================
// GaussianBlurEffect tests
// ============================================================

TEST(gaussian_blur_effect_output_same_size) {
    GaussianBlurEffect effect;
    auto src = make_solid(32, 24, 0.5f, 0.3f, 0.7f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 32);
    ASSERT_EQ(dst->height(), 24);
    return true;
}

TEST(gaussian_blur_effect_sigma_zero_passthrough) {
    GaussianBlurEffect effect;
    effect.params().find("sigma")->set_value(0.0f);

    auto src = make_solid(16, 16, 0.4f, 0.6f, 0.2f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*dst, dr, dg, db, da);
    ASSERT_NEAR(dr, sr, 0.02f);
    ASSERT_NEAR(dg, sg, 0.02f);
    ASSERT_NEAR(db, sb, 0.02f);
    return true;
}

TEST(gaussian_blur_effect_metadata) {
    GaussianBlurEffect effect;
    ASSERT_EQ(effect.type_id(), std::string("filter.blur.gaussian"));
    ASSERT_EQ(effect.display_name(), std::string("Gaussian Blur"));
    ASSERT_EQ(effect.category(), std::string("Filter"));
    return true;
}

// ============================================================
// BrightnessContrastEffect tests
// ============================================================

TEST(brightness_contrast_passthrough) {
    BrightnessContrastEffect effect;
    // defaults: brightness=0, contrast=0 -> passthrough
    auto src = make_solid(16, 16, 0.5f, 0.3f, 0.7f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*dst, dr, dg, db, da);
    ASSERT_NEAR(dr, sr, 0.02f);
    ASSERT_NEAR(dg, sg, 0.02f);
    ASSERT_NEAR(db, sb, 0.02f);
    return true;
}

TEST(brightness_contrast_brightens) {
    BrightnessContrastEffect effect;
    effect.params().find("brightness")->set_value(0.5f);
    effect.params().find("contrast")->set_value(0.0f);

    auto src = make_solid(16, 16, 0.3f, 0.3f, 0.3f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*dst, dr, dg, db, da);
    // Brightened pixel should be brighter than source
    ASSERT_TRUE(dr > sr);
    ASSERT_TRUE(dg > sg);
    ASSERT_TRUE(db > sb);
    return true;
}

// ============================================================
// HueSaturationEffect tests
// ============================================================

TEST(hue_saturation_passthrough) {
    HueSaturationEffect effect;
    // defaults: hue=0, saturation=1, lightness=0 -> passthrough
    auto src = make_solid(16, 16, 0.6f, 0.3f, 0.2f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*dst, dr, dg, db, da);
    ASSERT_NEAR(dr, sr, 0.02f);
    ASSERT_NEAR(dg, sg, 0.02f);
    ASSERT_NEAR(db, sb, 0.02f);
    return true;
}

// ============================================================
// ExposureEffect tests
// ============================================================

TEST(exposure_ev0_passthrough) {
    ExposureEffect effect;
    // default ev=0 -> passthrough
    auto src = make_solid(16, 16, 0.4f, 0.4f, 0.4f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*dst, dr, dg, db, da);
    ASSERT_NEAR(dr, sr, 0.02f);
    ASSERT_NEAR(dg, sg, 0.02f);
    ASSERT_NEAR(db, sb, 0.02f);
    return true;
}

TEST(exposure_ev1_doubles_brightness) {
    ExposureEffect effect;
    effect.params().find("ev")->set_value(1.0f);

    // Use a low value so doubling doesn't clip
    auto src = make_solid(16, 16, 0.2f, 0.2f, 0.2f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*dst, dr, dg, db, da);
    // EV+1 should approximately double the linear value
    // Allow tolerance for 8-bit quantization
    ASSERT_NEAR(dr, sr * 2.0f, 0.05f);
    ASSERT_NEAR(dg, sg * 2.0f, 0.05f);
    ASSERT_NEAR(db, sb * 2.0f, 0.05f);
    return true;
}

// ============================================================
// LevelsEffect tests
// ============================================================

TEST(levels_default_passthrough) {
    LevelsEffect effect;
    // defaults: in_black=0, in_white=1, gamma=1, out_black=0, out_white=1 -> passthrough
    auto src = make_solid(16, 16, 0.5f, 0.3f, 0.7f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*dst, dr, dg, db, da);
    ASSERT_NEAR(dr, sr, 0.02f);
    ASSERT_NEAR(dg, sg, 0.02f);
    ASSERT_NEAR(db, sb, 0.02f);
    return true;
}

// ============================================================
// ToneMapEffect tests
// ============================================================

TEST(tonemap_produces_valid_range) {
    ToneMapEffect effect;
    auto src = make_solid(16, 16, 0.8f, 0.5f, 0.3f);
    ASSERT_TRUE(src != nullptr);

    auto res = effect.process(*src);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();
    ASSERT_EQ(dst->width(), 16);
    ASSERT_EQ(dst->height(), 16);

    // All pixels should be in [0, 1] range
    for (i32 y = 0; y < dst->height(); ++y) {
        for (i32 x = 0; x < dst->width(); ++x) {
            f32 r, g, b, a;
            unpack_pixel(dst->row(y) + x * 4, dst->format(), r, g, b, a);
            ASSERT_TRUE(r >= 0.0f && r <= 1.0f);
            ASSERT_TRUE(g >= 0.0f && g <= 1.0f);
            ASSERT_TRUE(b >= 0.0f && b <= 1.0f);
        }
    }
    return true;
}

// ============================================================
// CrossDissolveEffect tests
// ============================================================

TEST(cross_dissolve_mix0_returns_from) {
    CrossDissolveEffect effect;
    auto from = make_solid(16, 16, 1.0f, 0.0f, 0.0f);  // red
    auto to   = make_solid(16, 16, 0.0f, 0.0f, 1.0f);  // blue
    ASSERT_TRUE(from != nullptr);
    ASSERT_TRUE(to != nullptr);

    auto res = effect.process_transition(*from, *to, 0.0);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 r, g, b, a;
    read_center(*dst, r, g, b, a);
    // mix=0 -> should be the "from" image (red)
    ASSERT_NEAR(r, 1.0f, 0.02f);
    ASSERT_NEAR(g, 0.0f, 0.02f);
    ASSERT_NEAR(b, 0.0f, 0.02f);
    return true;
}

TEST(cross_dissolve_mix1_returns_to) {
    CrossDissolveEffect effect;
    auto from = make_solid(16, 16, 1.0f, 0.0f, 0.0f);  // red
    auto to   = make_solid(16, 16, 0.0f, 0.0f, 1.0f);  // blue
    ASSERT_TRUE(from != nullptr);
    ASSERT_TRUE(to != nullptr);

    auto res = effect.process_transition(*from, *to, 1.0);
    ASSERT_TRUE(res.ok());
    auto dst = res.value();

    f32 r, g, b, a;
    read_center(*dst, r, g, b, a);
    // mix=1 -> should be the "to" image (blue)
    ASSERT_NEAR(r, 0.0f, 0.02f);
    ASSERT_NEAR(g, 0.0f, 0.02f);
    ASSERT_NEAR(b, 1.0f, 0.02f);
    return true;
}

// ============================================================
// InvertEffect tests
// ============================================================

TEST(invert_double_invert_is_original) {
    InvertEffect effect;
    auto src = make_solid(16, 16, 0.3f, 0.6f, 0.8f);
    ASSERT_TRUE(src != nullptr);

    // First invert
    auto res1 = effect.process(*src);
    ASSERT_TRUE(res1.ok());
    auto inv = res1.value();

    // Second invert
    auto res2 = effect.process(*inv);
    ASSERT_TRUE(res2.ok());
    auto restored = res2.value();

    f32 sr, sg, sb, sa, dr, dg, db, da;
    read_center(*src, sr, sg, sb, sa);
    read_center(*restored, dr, dg, db, da);
    // Double invert should restore original (within 8-bit quantization tolerance)
    ASSERT_NEAR(dr, sr, 0.02f);
    ASSERT_NEAR(dg, sg, 0.02f);
    ASSERT_NEAR(db, sb, 0.02f);
    return true;
}

TEST(invert_effect_metadata) {
    InvertEffect effect;
    ASSERT_EQ(effect.type_id(), std::string("color.invert"));
    ASSERT_EQ(effect.display_name(), std::string("Invert"));
    ASSERT_EQ(effect.category(), std::string("Color"));
    return true;
}
