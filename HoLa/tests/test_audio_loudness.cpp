#include "test_framework.h"

#include "hola/audio/audio_advanced.h"

#include <cmath>
#include <vector>

using namespace hola;

namespace {

constexpr f64 kPi = 3.14159265358979323846;

std::vector<f32> generate_sine(i32 sample_rate, f64 seconds, f64 frequency_hz, f32 amplitude) {
    const i32 frames = static_cast<i32>(sample_rate * seconds);
    std::vector<f32> samples(static_cast<size_t>(frames));
    for (i32 i = 0; i < frames; ++i) {
        f64 phase = 2.0 * kPi * frequency_hz * static_cast<f64>(i) / static_cast<f64>(sample_rate);
        samples[static_cast<size_t>(i)] = static_cast<f32>(std::sin(phase) * amplitude);
    }
    return samples;
}

} // namespace

TEST(loudness_analyzer_constant_tone_has_low_range) {
    constexpr i32 kSampleRate = 48000;
    auto mono = generate_sine(kSampleRate, 6.0, 1000.0, 0.2f);

    LoudnessAnalyzer analyzer;
    analyzer.set_sample_rate(kSampleRate);
    analyzer.reset();
    analyzer.push_samples(mono.data(), static_cast<i32>(mono.size()), 1);

    ASSERT_TRUE(analyzer.integrated_lufs() > -90.0);
    ASSERT_TRUE(analyzer.momentary_lufs() > -90.0);
    ASSERT_TRUE(analyzer.short_term_lufs() > -90.0);
    ASSERT_TRUE(analyzer.loudness_range() >= 0.0);
    ASSERT_TRUE(analyzer.loudness_range() < 1.0);
    ASSERT_TRUE(analyzer.true_peak_dbtp() < 0.0);
    return true;
}
