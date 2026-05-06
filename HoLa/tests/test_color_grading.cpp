#include "test_framework.h"
#include "hola/color/color_grading.h"
#include "hola/core/buffer.h"
#include "hola/effects/effects_common.h"

#include <any>
#include <vector>

using namespace hola;

TEST(grading_curve_identity_default) {
    GradingCurve curve;
    ASSERT_NEAR(curve.evaluate(GradingCurve::Channel::Master, 0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(curve.evaluate(GradingCurve::Channel::Master, 0.25f), 0.25f, 1e-6f);
    ASSERT_NEAR(curve.evaluate(GradingCurve::Channel::Master, 0.5f), 0.5f, 1e-6f);
    ASSERT_NEAR(curve.evaluate(GradingCurve::Channel::Master, 0.75f), 0.75f, 1e-6f);
    ASSERT_NEAR(curve.evaluate(GradingCurve::Channel::Master, 1.0f), 1.0f, 1e-6f);
    return true;
}

TEST(grading_curve_lut_monotonic) {
    GradingCurve curve;
    curve.add_point(GradingCurve::Channel::Master, 0.5f, 0.65f);

    auto lut = curve.generate_lut(GradingCurve::Channel::Master, 64);
    ASSERT_EQ(lut.size(), 64u);

    f32 previous = lut.front();
    for (f32 value : lut) {
        ASSERT_TRUE(value >= previous - 1e-4f);
        ASSERT_TRUE(value >= 0.0f);
        ASSERT_TRUE(value <= 1.0f);
        previous = value;
    }
    return true;
}

TEST(hsl_qualifier_matches_center) {
    HSLQualifier qualifier;
    qualifier.hue_center = 180.0f;
    qualifier.hue_width = 40.0f;
    qualifier.hue_soft = 10.0f;
    qualifier.sat_low = 0.2f;
    qualifier.sat_high = 0.8f;
    qualifier.lum_low = 0.2f;
    qualifier.lum_high = 0.8f;

    ASSERT_TRUE(qualifier.qualify(0.5f, 0.5f, 0.5f) > 0.95f);
    ASSERT_TRUE(qualifier.qualify(0.05f, 0.5f, 0.5f) < 0.05f);
    ASSERT_TRUE(qualifier.qualify(0.5f, 0.05f, 0.5f) < 0.05f);
    return true;
}

TEST(power_window_circle_center_stronger_than_edge) {
    PowerWindow window;
    window.set_shape(PowerWindow::Shape::Circle);
    window.set_center(0.5f, 0.5f);
    window.set_size(0.4f, 0.4f);
    window.set_softness(0.05f);

    ASSERT_TRUE(window.evaluate(0.5f, 0.5f) > 0.95f);
    ASSERT_TRUE(window.evaluate(0.9f, 0.5f) < 0.1f);
    return true;
}

TEST(color_matcher_even_sample_median_and_histogram) {
    std::vector<f32> rgba = {
        0.0f, 0.0f, 0.0f, 1.0f,
        0.25f, 0.25f, 0.25f, 1.0f,
        0.75f, 0.75f, 0.75f, 1.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
    };

    auto stats = ColorMatcher::analyze(rgba.data(), 4, 1);
    ASSERT_NEAR(stats.mean_r, 0.5f, 1e-6f);
    ASSERT_NEAR(stats.median_r, 0.5f, 1e-6f);
    ASSERT_EQ(stats.hist_r[0], 1);
    ASSERT_EQ(stats.hist_r[255], 1);
    return true;
}

TEST(color_grading_node_layer_version_bookkeeping) {
    ColorGradingNode node;
    ASSERT_EQ(node.version_count(), 1);
    ASSERT_EQ(node.layer_count(), 1);

    const i32 alt_index = node.add_version("Alt");
    ASSERT_EQ(node.version_count(), 2);

    node.set_current_version(alt_index);
    auto& layer = node.add_layer("Second");
    ASSERT_EQ(node.layer_count(), 2);
    ASSERT_EQ(layer.name, std::string("Second"));

    node.move_layer(1, 0);
    ASSERT_EQ(node.layer(0).name, std::string("Second"));

    node.remove_layer(1);
    ASSERT_EQ(node.layer_count(), 1);

    node.remove_version(0);
    ASSERT_EQ(node.version_count(), 1);
    return true;
}

TEST(color_grading_node_emits_generate_job_with_source_buffer) {
    ColorGradingNode node;
    node.layer(0).primary.offset.r = 0.2f;
    node.layer(0).primary.luminance_mix = 0.0f;

    auto source = Buffer::Alloc(sizeof(f32) * 4);
    auto* pixels = reinterpret_cast<f32*>(source->data());
    pixels[0] = 0.2f;
    pixels[1] = 0.3f;
    pixels[2] = 0.4f;
    pixels[3] = 1.0f;

    NodeValueTable input;
    input.push("source._output", NodeValue(ValueType::Texture, source));

    NodeValueTable output;
    NodeGlobals globals;
    node.value(input, globals, output);

    ASSERT_TRUE(output.has("_job"));
    ASSERT_TRUE(output.get("output").is_null());

    auto job_value = output.get("_job");
    auto render_job = job_value.get<RenderJob>();
    ASSERT_EQ(render_job.type, JobType::Generate);

    auto generate = std::any_cast<GenerateJobData>(render_job.data);
    ASSERT_TRUE(generate.input_buffer == source);

    auto writable = generate.input_buffer->make_writable();
    auto* writable_pixels = reinterpret_cast<f32*>(writable->data());
    generate.process_fn(writable_pixels, 1, 1);

    ASSERT_TRUE(writable_pixels[0] > 0.2f);
    ASSERT_TRUE(writable_pixels[1] >= 0.3f - 1e-6f);
    ASSERT_TRUE(writable_pixels[2] >= 0.4f - 1e-6f);
    return true;
}
