#include "test_framework.h"

#include "hola/color/scopes.h"

#include <vector>

using namespace hola;

TEST(histogram_scope_reports_mean_and_even_sample_median) {
    HistogramScope scope;
    scope.set_size(64, 64);

    std::vector<f32> rgba = {
        0.1f, 0.1f, 0.1f, 1.0f,
        0.2f, 0.2f, 0.2f, 1.0f,
        0.8f, 0.8f, 0.8f, 1.0f,
        0.9f, 0.9f, 0.9f, 1.0f,
    };

    scope.analyze(rgba.data(), 4, 1);
    const auto& stats = scope.stats();

    ASSERT_NEAR(stats.mean_luma, 0.5f, 1e-6f);
    ASSERT_NEAR(stats.median_luma, 0.5f, 1e-6f);
    ASSERT_TRUE(stats.max_count > 0);
    return true;
}

TEST(waveform_scope_generates_non_empty_signal_trace) {
    WaveformScope scope;
    scope.set_size(32, 32);

    std::vector<f32> rgba = {
        0.0f, 0.0f, 0.0f, 1.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.5f, 0.5f, 0.5f, 1.0f,
        0.25f, 0.25f, 0.25f, 1.0f,
    };

    scope.analyze(rgba.data(), 2, 2);

    i32 lit_pixels = 0;
    for (size_t i = 0; i + 3 < scope.image().pixels.size(); i += 4) {
        if (scope.image().pixels[i] > 0 ||
            scope.image().pixels[i + 1] > 0 ||
            scope.image().pixels[i + 2] > 0) {
            ++lit_pixels;
        }
    }

    ASSERT_TRUE(lit_pixels > 0);
    return true;
}
