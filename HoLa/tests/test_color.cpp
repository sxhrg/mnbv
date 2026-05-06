// tests/test_color.cpp - HDR pipeline / color module tests
#include "test_framework.h"
#include "hola/color/hdr_pipeline.h"
#include "hola/core/buffer.h"

#include <any>
#include <vector>

using namespace hola;

// ---- Mat3 tests ----

TEST(mat3_identity) {
    auto I = Mat3::identity();
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            if (i == j) {
                ASSERT_NEAR(I.m[i][j], 1.0, 1e-15);
            } else {
                ASSERT_NEAR(I.m[i][j], 0.0, 1e-15);
            }
        }
    }
    return true;
}

TEST(mat3_multiply_identity) {
    auto I = Mat3::identity();
    auto result = I * I;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            f64 expected = (i == j) ? 1.0 : 0.0;
            ASSERT_NEAR(result.m[i][j], expected, 1e-15);
        }
    }
    return true;
}

TEST(mat3_transform_identity) {
    auto I = Mat3::identity();
    f64 r = 1.0, g = 2.0, b = 3.0;
    f64 or_, og, ob;
    I.transform(r, g, b, or_, og, ob);
    ASSERT_NEAR(or_, 1.0, 1e-15);
    ASSERT_NEAR(og, 2.0, 1e-15);
    ASSERT_NEAR(ob, 3.0, 1e-15);
    return true;
}

// ---- TransferFunctions tests ----

TEST(tf_srgb_roundtrip) {
    f64 x = 0.5;
    f64 linear = TransferFunctions::srgb_eotf(x);
    f64 back   = TransferFunctions::srgb_oetf(linear);
    ASSERT_NEAR(back, x, 1e-10);
    return true;
}

TEST(tf_pq_roundtrip) {
    f64 x = 0.5;
    f64 linear = TransferFunctions::pq_eotf(x);
    f64 back   = TransferFunctions::pq_oetf(linear);
    ASSERT_NEAR(back, x, 1e-6);
    return true;
}

TEST(tf_hlg_roundtrip) {
    f64 x = 0.5;
    f64 linear = TransferFunctions::hlg_eotf(x);
    f64 back   = TransferFunctions::hlg_oetf(linear);
    ASSERT_NEAR(back, x, 1e-6);
    return true;
}

TEST(tf_srgb_boundary) {
    f64 v0 = TransferFunctions::srgb_eotf(0.0);
    f64 v1 = TransferFunctions::srgb_eotf(1.0);
    ASSERT_NEAR(v0, 0.0, 1e-15);
    ASSERT_NEAR(v1, 1.0, 1e-6);
    return true;
}

// ---- ToneMapper tests ----

TEST(tonemapper_reinhard) {
    // Reinhard maps x -> x/(1+x), so a bright value should compress below 1
    f64 bright = 5.0;
    f64 mapped = ToneMapper::reinhard(bright);
    ASSERT_TRUE(mapped < 1.0);
    ASSERT_TRUE(mapped > 0.0);
    // Reinhard(5) = 5/6 ≈ 0.8333
    ASSERT_NEAR(mapped, bright / (1.0 + bright), 1e-10);
    return true;
}

TEST(hdr_analyzer_even_sample_median_uses_shared_stats) {
    std::vector<f32> rgba = {
        1.0f, 1.0f, 1.0f, 1.0f,
        2.0f, 2.0f, 2.0f, 1.0f,
        3.0f, 3.0f, 3.0f, 1.0f,
        4.0f, 4.0f, 4.0f, 1.0f,
    };

    HDRAnalyzer analyzer;
    auto result = analyzer.analyze(rgba.data(), 4, 1, ColorSpace::Rec2020);
    ASSERT_NEAR(result.median_nits, 2.5f, 1e-6f);
    ASSERT_NEAR(result.avg_nits, 2.5f, 1e-6f);
    return true;
}

TEST(aces_pipeline_emits_generate_job_with_source_buffer) {
    ACESPipeline pipeline;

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
    pipeline.value(input, globals, output);

    ASSERT_TRUE(output.has("_job"));
    ASSERT_TRUE(output.get("output").is_null());

    auto render_job = output.get("_job").get<RenderJob>();
    ASSERT_EQ(render_job.type, JobType::Generate);

    auto generate = std::any_cast<GenerateJobData>(render_job.data);
    ASSERT_TRUE(generate.input_buffer == source);
    return true;
}

// ---- ColorSpaceMatrix tests ----

TEST(colorspace_identity_conversion) {
    auto m = ColorSpaceMatrix::conversion_matrix(ColorSpace::Rec709, ColorSpace::Rec709);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            f64 expected = (i == j) ? 1.0 : 0.0;
            ASSERT_NEAR(m.m[i][j], expected, 1e-6);
        }
    }
    return true;
}

TEST(colorspace_rec2020_identity) {
    auto m = ColorSpaceMatrix::conversion_matrix(ColorSpace::Rec2020, ColorSpace::Rec2020);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            f64 expected = (i == j) ? 1.0 : 0.0;
            ASSERT_NEAR(m.m[i][j], expected, 1e-6);
        }
    }
    return true;
}
