// tests/test_rhi_deep.cpp - Deep RHI pipeline and compositor tests
#include "test_framework.h"
#include "hola/rhi/pipeline.h"
#include "hola/rhi/compositor.h"
#include "hola/rhi/resource_pool.h"
#include "hola/img/image.h"
#include "hola/img/convert.h"
#include <chrono>
#include <cmath>

using namespace hola;
using namespace hola::rhi;

// ---- Helper: create a solid-color test image ----
static std::shared_ptr<img::Image> make_test_image(i32 w, i32 h, f32 r, f32 g, f32 b, f32 a = 1.0f) {
    auto result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    img->fill(r, g, b, a);
    return img;
}

// Helper: read pixel as floats
static void read_pixel(const img::Image& img, i32 x, i32 y, f32& r, f32& g, f32& b, f32& a) {
    const auto& info = img.format_info();
    i32 bpp = info.bytes_per_pixel;
    img::unpack_pixel(img.row(y) + x * bpp, img.format(), r, g, b, a);
}

// ============================================================
// RenderPipeline tests
// ============================================================

TEST(rhi_deep_pipeline_blur) {
    auto input = make_test_image(32, 32, 1.0f, 0.0f, 0.0f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_blur("src", "blurred", 1.0f);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("blurred");
    ASSERT_TRUE(output != nullptr);
    ASSERT_EQ(output->width(), 32);
    ASSERT_EQ(output->height(), 32);

    return true;
}

TEST(rhi_deep_pipeline_brightness_contrast) {
    auto input = make_test_image(16, 16, 0.5f, 0.5f, 0.5f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_brightness_contrast("src", "adjusted", 0.1f, 0.0f);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("adjusted");
    ASSERT_TRUE(output != nullptr);

    // Pixel should be brighter than 0.5
    f32 r, g, b, a;
    read_pixel(*output, 8, 8, r, g, b, a);
    ASSERT_TRUE(r > 0.5f);
    ASSERT_TRUE(g > 0.5f);
    ASSERT_TRUE(b > 0.5f);

    return true;
}

TEST(rhi_deep_pipeline_chain_operations) {
    auto input = make_test_image(32, 32, 0.8f, 0.2f, 0.1f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_blur("src", "step1", 1.0f);
    pipeline.add_brightness_contrast("step1", "step2", 0.05f, 0.0f);
    pipeline.add_sharpen("step2", "final", 0.5f);

    ASSERT_EQ(pipeline.operation_count(), 3);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("final");
    ASSERT_TRUE(output != nullptr);
    ASSERT_EQ(output->width(), 32);
    ASSERT_EQ(output->height(), 32);
    ASSERT_TRUE(pipeline.last_execution_ms() >= 0.0);

    return true;
}

TEST(rhi_deep_pipeline_resize) {
    auto input = make_test_image(64, 64, 0.5f, 0.5f, 0.5f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_resize("src", "resized", 32, 16);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("resized");
    ASSERT_TRUE(output != nullptr);
    ASSERT_EQ(output->width(), 32);
    ASSERT_EQ(output->height(), 16);

    return true;
}

TEST(rhi_deep_pipeline_custom_op) {
    auto input = make_test_image(16, 16, 0.3f, 0.6f, 0.9f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);

    // Custom op: invert colors manually
    pipeline.add_custom("src", "inverted", [](img::Image& output, const img::Image& input) -> Result<void> {
        const auto& info = input.format_info();
        i32 bpp = info.bytes_per_pixel;
        for (i32 y = 0; y < input.height(); ++y) {
            const u8* sp = input.row(y);
            u8* dp = output.row(y);
            for (i32 x = 0; x < input.width(); ++x) {
                f32 r, g, b, a;
                img::unpack_pixel(sp + x * bpp, input.format(), r, g, b, a);
                img::pack_pixel(1.0f - r, 1.0f - g, 1.0f - b, a, output.format(), dp + x * bpp);
            }
        }
        return {};
    });

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("inverted");
    ASSERT_TRUE(output != nullptr);

    f32 r, g, b, a;
    read_pixel(*output, 0, 0, r, g, b, a);
    // Original was ~0.3, inverted should be ~0.7
    ASSERT_NEAR(r, 0.7f, 0.05f);
    ASSERT_NEAR(g, 0.4f, 0.05f);
    ASSERT_NEAR(b, 0.1f, 0.05f);

    return true;
}

TEST(rhi_deep_pipeline_hsl_adjust) {
    auto input = make_test_image(16, 16, 0.5f, 0.5f, 0.5f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_hsl_adjust("src", "hsl_out", 0.0f, 1.0f, 0.1f);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("hsl_out");
    ASSERT_TRUE(output != nullptr);

    // Lightness increased, so pixel should be brighter
    f32 r, g, b, a;
    read_pixel(*output, 8, 8, r, g, b, a);
    ASSERT_TRUE(r > 0.5f);

    return true;
}

TEST(rhi_deep_pipeline_exposure) {
    auto input = make_test_image(16, 16, 0.25f, 0.25f, 0.25f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_exposure("src", "exposed", 1.0f); // +1 EV = 2x brightness

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("exposed");
    ASSERT_TRUE(output != nullptr);

    f32 r, g, b, a;
    read_pixel(*output, 8, 8, r, g, b, a);
    // 0.25 * 2^1 = 0.5
    ASSERT_NEAR(r, 0.5f, 0.05f);

    return true;
}

TEST(rhi_deep_pipeline_tonemap) {
    auto input = make_test_image(16, 16, 0.8f, 0.8f, 0.8f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    // ToneMapOperator::Reinhard = 0
    pipeline.add_tonemap("src", "tonemapped", 0, 0.0f);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("tonemapped");
    ASSERT_TRUE(output != nullptr);
    ASSERT_EQ(output->width(), 16);
    ASSERT_EQ(output->height(), 16);

    return true;
}

TEST(rhi_deep_pipeline_missing_resource) {
    RenderPipeline pipeline;
    pipeline.add_blur("nonexistent", "out", 1.0f);

    auto result = pipeline.execute();
    ASSERT_TRUE(!result.ok());
    ASSERT_TRUE(result.error().code() == StatusCode::NotFound);

    return true;
}

TEST(rhi_deep_pipeline_reset) {
    auto input = make_test_image(8, 8, 1.0f, 0.0f, 0.0f);
    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_blur("src", "out", 1.0f);
    ASSERT_EQ(pipeline.operation_count(), 1);

    pipeline.reset();
    ASSERT_EQ(pipeline.operation_count(), 0);
    ASSERT_TRUE(pipeline.get_output("src") == nullptr);
    ASSERT_TRUE(pipeline.get_output("out") == nullptr);

    return true;
}

TEST(rhi_deep_pipeline_with_pool) {
    ResourcePool pool;
    auto input = make_test_image(32, 32, 0.5f, 0.5f, 0.5f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline(&pool);
    pipeline.define_input("src", input);
    pipeline.add_blur("src", "blurred", 1.0f);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("blurred");
    ASSERT_TRUE(output != nullptr);

    return true;
}

TEST(rhi_deep_pipeline_blend) {
    auto img_a = make_test_image(16, 16, 1.0f, 0.0f, 0.0f);
    auto img_b = make_test_image(16, 16, 0.0f, 1.0f, 0.0f);
    ASSERT_TRUE(img_a != nullptr);
    ASSERT_TRUE(img_b != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("a", img_a);
    pipeline.define_input("b", img_b);
    // BlendMode::Normal = 0, opacity 0.5
    pipeline.add_blend("a", "b", "blended", 0, 0.5f);

    auto result = pipeline.execute();
    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("blended");
    ASSERT_TRUE(output != nullptr);

    f32 r, g, b, a;
    read_pixel(*output, 8, 8, r, g, b, a);
    // Red blended with 50% green: r~0.5, g~0.5
    ASSERT_NEAR(r, 0.5f, 0.05f);
    ASSERT_NEAR(g, 0.5f, 0.05f);

    return true;
}

// ============================================================
// Compositor tests
// ============================================================

TEST(rhi_deep_compositor_single_layer) {
    auto layer_img = make_test_image(32, 32, 1.0f, 0.0f, 0.0f);
    ASSERT_TRUE(layer_img != nullptr);

    Compositor comp(32, 32);
    comp.set_background(0.0f, 0.0f, 0.0f, 1.0f);

    CompositeLayer layer;
    layer.image = layer_img;
    layer.opacity = 1.0f;
    layer.blend_mode = 0; // Normal
    comp.add_layer(std::move(layer));

    auto result = comp.composite();
    ASSERT_TRUE(result.ok());

    auto output = result.value();
    ASSERT_TRUE(output != nullptr);
    ASSERT_EQ(output->width(), 32);
    ASSERT_EQ(output->height(), 32);

    // Center pixel should be red
    f32 r, g, b, a;
    read_pixel(*output, 16, 16, r, g, b, a);
    ASSERT_NEAR(r, 1.0f, 0.02f);
    ASSERT_NEAR(g, 0.0f, 0.02f);
    ASSERT_NEAR(b, 0.0f, 0.02f);

    return true;
}

TEST(rhi_deep_compositor_two_layers_opacity) {
    auto bottom = make_test_image(32, 32, 1.0f, 0.0f, 0.0f); // red
    auto top = make_test_image(32, 32, 0.0f, 0.0f, 1.0f);    // blue

    Compositor comp(32, 32);
    comp.set_background(0.0f, 0.0f, 0.0f, 1.0f);

    CompositeLayer layer1;
    layer1.image = bottom;
    layer1.opacity = 1.0f;
    comp.add_layer(std::move(layer1));

    CompositeLayer layer2;
    layer2.image = top;
    layer2.opacity = 0.5f;
    comp.add_layer(std::move(layer2));

    auto result = comp.composite();
    ASSERT_TRUE(result.ok());
    auto output = result.value();

    f32 r, g, b, a;
    read_pixel(*output, 16, 16, r, g, b, a);
    // Red bottom with 50% blue on top: r~0.5, b~0.5
    ASSERT_NEAR(r, 0.5f, 0.05f);
    ASSERT_NEAR(b, 0.5f, 0.05f);

    return true;
}

TEST(rhi_deep_compositor_layer_translate) {
    // 16x16 red image placed at offset (8,8) on a 32x32 black canvas
    auto layer_img = make_test_image(16, 16, 1.0f, 0.0f, 0.0f);

    Compositor comp(32, 32);
    comp.set_background(0.0f, 0.0f, 0.0f, 1.0f);

    CompositeLayer layer;
    layer.image = layer_img;
    layer.opacity = 1.0f;
    layer.translate_x = 8.0f;
    layer.translate_y = 8.0f;
    layer.anchor_x = 0.0f;
    layer.anchor_y = 0.0f;
    comp.add_layer(std::move(layer));

    auto result = comp.composite();
    ASSERT_TRUE(result.ok());
    auto output = result.value();

    // Pixel at (4,4) should be black (background)
    f32 r, g, b, a;
    read_pixel(*output, 4, 4, r, g, b, a);
    ASSERT_NEAR(r, 0.0f, 0.02f);

    // Pixel at (12,12) should be red (inside translated layer)
    read_pixel(*output, 12, 12, r, g, b, a);
    ASSERT_NEAR(r, 1.0f, 0.02f);
    ASSERT_NEAR(g, 0.0f, 0.02f);

    return true;
}

TEST(rhi_deep_compositor_background_color) {
    Compositor comp(16, 16);
    comp.set_background(0.0f, 1.0f, 0.0f, 1.0f); // green background

    // No layers, just background
    auto result = comp.composite();
    ASSERT_TRUE(result.ok());
    auto output = result.value();

    f32 r, g, b, a;
    read_pixel(*output, 8, 8, r, g, b, a);
    ASSERT_NEAR(r, 0.0f, 0.02f);
    ASSERT_NEAR(g, 1.0f, 0.02f);
    ASSERT_NEAR(b, 0.0f, 0.02f);

    return true;
}

TEST(rhi_deep_compositor_invisible_layer_skipped) {
    auto layer_img = make_test_image(16, 16, 1.0f, 0.0f, 0.0f);

    Compositor comp(16, 16);
    comp.set_background(0.0f, 0.0f, 1.0f, 1.0f); // blue background

    CompositeLayer layer;
    layer.image = layer_img;
    layer.opacity = 1.0f;
    layer.visible = false; // invisible
    comp.add_layer(std::move(layer));

    auto result = comp.composite();
    ASSERT_TRUE(result.ok());
    auto output = result.value();

    // Should still be blue (invisible red layer skipped)
    f32 r, g, b, a;
    read_pixel(*output, 8, 8, r, g, b, a);
    ASSERT_NEAR(r, 0.0f, 0.02f);
    ASSERT_NEAR(g, 0.0f, 0.02f);
    ASSERT_NEAR(b, 1.0f, 0.02f);

    return true;
}

TEST(rhi_deep_compositor_layer_count) {
    Compositor comp(16, 16);
    ASSERT_EQ(comp.layer_count(), 0);

    CompositeLayer l1;
    l1.image = make_test_image(16, 16, 1, 0, 0);
    comp.add_layer(std::move(l1));
    ASSERT_EQ(comp.layer_count(), 1);

    CompositeLayer l2;
    l2.image = make_test_image(16, 16, 0, 1, 0);
    comp.add_layer(std::move(l2));
    ASSERT_EQ(comp.layer_count(), 2);

    comp.clear_layers();
    ASSERT_EQ(comp.layer_count(), 0);

    return true;
}

TEST(rhi_deep_compositor_with_pool) {
    ResourcePool pool;
    auto layer_img = make_test_image(16, 16, 0.5f, 0.5f, 0.5f);

    Compositor comp(16, 16, &pool);
    CompositeLayer layer;
    layer.image = layer_img;
    comp.add_layer(std::move(layer));

    auto result = comp.composite();
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value() != nullptr);

    return true;
}

// ============================================================
// Performance test
// ============================================================

TEST(rhi_deep_pipeline_performance_5ops) {
    auto input = make_test_image(64, 64, 0.5f, 0.3f, 0.7f);
    ASSERT_TRUE(input != nullptr);

    RenderPipeline pipeline;
    pipeline.define_input("src", input);
    pipeline.add_blur("src", "s1", 1.0f);
    pipeline.add_sharpen("s1", "s2", 0.5f);
    pipeline.add_brightness_contrast("s2", "s3", 0.05f, 0.1f);
    pipeline.add_exposure("s3", "s4", 0.5f);
    pipeline.add_hsl_adjust("s4", "final", 10.0f, 1.1f, 0.0f);

    ASSERT_EQ(pipeline.operation_count(), 5);

    auto t0 = std::chrono::high_resolution_clock::now();
    auto result = pipeline.execute();
    auto t1 = std::chrono::high_resolution_clock::now();

    ASSERT_TRUE(result.ok());

    auto output = pipeline.get_output("final");
    ASSERT_TRUE(output != nullptr);
    ASSERT_EQ(output->width(), 64);
    ASSERT_EQ(output->height(), 64);

    f64 ms = std::chrono::duration<f64, std::milli>(t1 - t0).count();
    // Should complete in reasonable time (< 5 seconds for 64x64 with 5 ops)
    ASSERT_TRUE(ms < 5000.0);
    ASSERT_TRUE(pipeline.last_execution_ms() > 0.0);

    return true;
}
