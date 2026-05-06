#include "test_framework.h"

#include "hola/effects/denoise.h"

#include <vector>

using namespace hola;

TEST(denoise_noise_analyzer_constant_frame_is_valid_and_low_sigma) {
    std::vector<f32> rgba(16 * 16 * 4, 0.5f);

    NoiseAnalyzer analyzer;
    NoiseProfile profile = analyzer.compute_profile(rgba.data(), 16, 16);

    ASSERT_TRUE(profile.valid);
    ASSERT_NEAR(profile.sigma_luminance, 0.0f, 1e-6f);
    ASSERT_NEAR(profile.sigma_per_channel[0], 0.0f, 1e-6f);
    ASSERT_EQ(profile.noise_curve.size(), 256u);
    return true;
}

TEST(denoise_node_emits_generate_job_and_processes_buffer) {
    DenoiseNode node;
    node.set_luma_strength(0.0f);
    node.set_chroma_strength(0.0f);
    node.set_mix(1.0f);
    node.set_auto_analyze(false);
    node.set_temporal_enabled(false);

    NodeValueTable output;
    NodeGlobals globals;
    node.value(NodeValueTable{}, globals, output);

    ASSERT_TRUE(output.has("_job"));
    RenderJob job = output.get("_job").get<RenderJob>();
    ASSERT_EQ(job.type, JobType::Generate);

    GenerateJobData job_data = std::any_cast<GenerateJobData>(job.data);
    std::vector<f32> rgba(4 * 4 * 4, 0.25f);
    job_data.process_fn(rgba.data(), 4, 4);

    ASSERT_NEAR(rgba[0], 0.25f, 1e-6f);
    ASSERT_NEAR(rgba[7], 0.25f, 1e-6f);
    return true;
}
