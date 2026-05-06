// tests/test_editing.cpp - tests for editing module (color_pipeline + audio_waveform)
#include "test_framework.h"
#include "hola/editing/color_pipeline.h"
#include "hola/editing/audio_waveform.h"

using namespace hola;

namespace {
constexpr f64 kPi = 3.14159265358979323846;
}

// ============================================================
// ColorPipeline tests
// ============================================================

TEST(color_rgb_clamp) {
    ColorRGB c{1.5, -0.3, 0.5};
    auto clamped = c.clamp01();
    ASSERT_NEAR(clamped.r, 1.0, 1e-10);
    ASSERT_NEAR(clamped.g, 0.0, 1e-10);
    ASSERT_NEAR(clamped.b, 0.5, 1e-10);
    return true;
}

TEST(mat3x3_identity) {
    auto I = Mat3x3::identity();
    ColorRGB c{0.3, 0.6, 0.9};
    auto result = I.transform(c);
    ASSERT_NEAR(result.r, c.r, 1e-10);
    ASSERT_NEAR(result.g, c.g, 1e-10);
    ASSERT_NEAR(result.b, c.b, 1e-10);
    return true;
}

TEST(mat3x3_multiply) {
    auto I = Mat3x3::identity();
    auto product = I * I;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            ASSERT_NEAR(product.at(i, j), (i == j) ? 1.0 : 0.0, 1e-10);
    return true;
}

TEST(srgb_linearize_roundtrip) {
    // linearize then delinearize should return the original value
    ColorRGB original{0.2, 0.5, 0.8};
    auto linear = ColorSpaceConverter::linearize(original, TransferFunction::sRGB);
    auto back   = ColorSpaceConverter::delinearize(linear, TransferFunction::sRGB);
    ASSERT_NEAR(back.r, original.r, 1e-6);
    ASSERT_NEAR(back.g, original.g, 1e-6);
    ASSERT_NEAR(back.b, original.b, 1e-6);
    return true;
}

TEST(color_space_srgb_to_rec709) {
    // sRGB and Rec709 share the same primaries, so conversion should be near-identity
    ColorSpaceConverter conv;
    ColorRGB c{0.5, 0.5, 0.5};
    auto result = conv.convert(c, ColorSpace::sRGB, ColorSpace::Rec709);
    ASSERT_NEAR(result.r, c.r, 0.02);
    ASSERT_NEAR(result.g, c.g, 0.02);
    ASSERT_NEAR(result.b, c.b, 0.02);
    return true;
}

TEST(lut1d_identity) {
    // Identity LUT: f(x) = x
    auto lut = LUT1D::from_function(256, [](f64 x) { return x; });
    ASSERT_EQ(lut.size(), 256);
    ASSERT_NEAR(lut.apply(0.0), 0.0, 1e-6);
    ASSERT_NEAR(lut.apply(0.5), 0.5, 1e-6);
    ASSERT_NEAR(lut.apply(1.0), 1.0, 1e-6);
    return true;
}

TEST(lut1d_gamma) {
    // Gamma 2.0 LUT: f(x) = x^2
    auto lut = LUT1D::from_function(1024, [](f64 x) { return x * x; });
    ASSERT_NEAR(lut.apply(0.0), 0.0, 1e-4);
    ASSERT_NEAR(lut.apply(0.5), 0.25, 1e-3);
    ASSERT_NEAR(lut.apply(1.0), 1.0, 1e-4);
    return true;
}

TEST(cdl_apply) {
    CDL cdl;
    cdl.slope  = {2.0, 1.0, 0.5};
    cdl.offset = {0.1, 0.0, -0.1};
    cdl.power  = {1.0, 1.0, 1.0};

    ColorRGB c{0.5, 0.5, 0.5};
    auto result = cdl.apply(c);
    // out = pow(in * slope + offset, power)
    ASSERT_NEAR(result.r, 1.1, 1e-6);   // 0.5*2.0 + 0.1
    ASSERT_NEAR(result.g, 0.5, 1e-6);   // 0.5*1.0 + 0.0
    ASSERT_NEAR(result.b, 0.15, 1e-6);  // 0.5*0.5 + (-0.1)
    return true;
}

TEST(color_pipeline_multi_node) {
    ColorPipeline pipeline;

    // Node 1: CDL that doubles red
    auto cdl_node = std::make_shared<CDLNode>();
    cdl_node->cdl.slope = {2.0, 1.0, 1.0};
    pipeline.append(cdl_node);

    // Node 2: exposure +1 stop (doubles all channels)
    auto exp_node = std::make_shared<ExposureNode>();
    exp_node->exposure_ev = 1.0;
    pipeline.append(exp_node);

    ASSERT_EQ(pipeline.node_count(), 2);

    ColorRGB c{0.1, 0.2, 0.3};
    auto result = pipeline.process(c);
    // After CDL: r=0.2, g=0.2, b=0.3
    // After exposure +1 EV (x2): r=0.4, g=0.4, b=0.6
    ASSERT_NEAR(result.r, 0.4, 1e-6);
    ASSERT_NEAR(result.g, 0.4, 1e-6);
    ASSERT_NEAR(result.b, 0.6, 1e-6);
    return true;
}

TEST(color_pipeline_disabled_node) {
    ColorPipeline pipeline;

    auto cdl_node = std::make_shared<CDLNode>();
    cdl_node->cdl.slope = {2.0, 2.0, 2.0};
    cdl_node->enabled = false;  // disabled - should be bypassed
    pipeline.append(cdl_node);

    ColorRGB c{0.3, 0.3, 0.3};
    auto result = pipeline.process(c);
    // Disabled node should pass through unchanged
    ASSERT_NEAR(result.r, 0.3, 1e-6);
    ASSERT_NEAR(result.g, 0.3, 1e-6);
    ASSERT_NEAR(result.b, 0.3, 1e-6);
    return true;
}

// ============================================================
// AudioWaveform tests
// ============================================================

TEST(audio_format_samples_for_duration) {
    AudioFormat fmt;
    fmt.sample_rate = 48000;
    fmt.channels = 2;
    fmt.format = SampleFormat::F32;

    i64 samples = fmt.samples_for_duration(1.0);
    ASSERT_EQ(samples, 48000);

    f64 dur = fmt.duration_for_samples(48000);
    ASSERT_NEAR(dur, 1.0, 1e-10);
    return true;
}

TEST(audio_format_bytes_per_sample) {
    AudioFormat fmt;
    fmt.format = SampleFormat::S16;
    ASSERT_EQ(fmt.bytes_per_sample(), 2);

    fmt.format = SampleFormat::S32;
    ASSERT_EQ(fmt.bytes_per_sample(), 4);

    fmt.format = SampleFormat::F32;
    ASSERT_EQ(fmt.bytes_per_sample(), 4);

    fmt.format = SampleFormat::F64;
    ASSERT_EQ(fmt.bytes_per_sample(), 8);
    return true;
}

TEST(audio_buffer_get_set) {
    AudioFormat fmt;
    fmt.sample_rate = 44100;
    fmt.channels = 2;
    fmt.format = SampleFormat::F32;

    AudioBuffer buf(fmt, 100);
    buf.set_sample(0, 0, 0.5f);
    buf.set_sample(0, 1, -0.5f);
    buf.set_sample(99, 0, 1.0f);

    ASSERT_NEAR(buf.sample(0, 0), 0.5f, 1e-6f);
    ASSERT_NEAR(buf.sample(0, 1), -0.5f, 1e-6f);
    ASSERT_NEAR(buf.sample(99, 0), 1.0f, 1e-6f);
    ASSERT_EQ(buf.frame_count(), 100);
    return true;
}

TEST(audio_buffer_mix_down_to_mono) {
    AudioFormat fmt;
    fmt.sample_rate = 48000;
    fmt.channels = 2;

    AudioBuffer buf(fmt, 50);
    for (i64 i = 0; i < 50; ++i) {
        buf.set_sample(i, 0, 0.8f);
        buf.set_sample(i, 1, 0.2f);
    }

    auto mono = buf.mix_down_to_mono();
    ASSERT_EQ(mono.format().channels, 1);
    ASSERT_EQ(mono.frame_count(), 50);
    // Average of 0.8 and 0.2 = 0.5
    ASSERT_NEAR(mono.sample(0, 0), 0.5f, 1e-6f);
    ASSERT_NEAR(mono.sample(25, 0), 0.5f, 1e-6f);
    return true;
}

TEST(fft_forward_inverse_roundtrip) {
    const i32 N = 64;
    FFT fft(N);

    // Simple signal: DC + single sine
    std::vector<f32> input(N);
    for (i32 i = 0; i < N; ++i)
        input[i] = static_cast<f32>(0.5 + 0.3 * std::sin(2.0 * kPi * 4.0 * i / N));

    std::vector<std::complex<f64>> freq(N);
    fft.forward(input.data(), freq.data());

    std::vector<f32> output(N);
    fft.inverse(freq.data(), output.data());

    for (i32 i = 0; i < N; ++i)
        ASSERT_NEAR(output[i], input[i], 1e-4f);
    return true;
}

TEST(waveform_mipmap_build_and_query) {
    // Create a mono buffer with a known signal
    AudioFormat fmt;
    fmt.sample_rate = 48000;
    fmt.channels = 1;

    const i64 frames = 4800;  // 0.1 seconds
    AudioBuffer buf(fmt, frames);
    for (i64 i = 0; i < frames; ++i)
        buf.set_sample(i, 0, static_cast<f32>(std::sin(2.0 * kPi * 440.0 * i / 48000.0)));

    WaveformMipmap mipmap;
    mipmap.build(buf, 256);

    ASSERT_TRUE(mipmap.level_count() > 0);

    auto samples = mipmap.query(0.0, 0.1, 100, 48000);
    ASSERT_TRUE(static_cast<i32>(samples.size()) > 0);
    return true;
}

TEST(audio_feature_extractor_constant_signal_rms_and_loudness) {
    AudioFormat fmt;
    fmt.sample_rate = 48000;
    fmt.channels = 1;
    fmt.format = SampleFormat::F32;

    AudioBuffer buf(fmt, 4096);
    for (i64 i = 0; i < buf.frame_count(); ++i)
        buf.set_sample(i, 0, 0.5f);

    AudioFeatureExtractor extractor;
    auto features = extractor.extract(buf);

    ASSERT_TRUE(!features.empty());
    ASSERT_NEAR(features.front().rms, 0.5, 1e-6);
    ASSERT_NEAR(features.front().peak, 0.5, 1e-6);
    ASSERT_NEAR(
        extractor.integrated_loudness(buf),
        -0.691 + 10.0 * std::log10(0.25),
        1e-6);
    return true;
}

TEST(beat_detector_basic) {
    BeatDetector::Config cfg;
    cfg.min_bpm = 60.0;
    cfg.max_bpm = 200.0;
    BeatDetector detector(cfg);

    // Generate a click track at 120 BPM (beat every 0.5s) for 4 seconds
    AudioFormat fmt;
    fmt.sample_rate = 44100;
    fmt.channels = 1;

    const i64 total_frames = 44100 * 4;
    AudioBuffer buf(fmt, total_frames);
    buf.clear();

    const i64 beat_interval = 44100 / 2;  // 0.5s = 120 BPM
    for (i64 beat = 0; beat * beat_interval < total_frames; ++beat) {
        i64 start = beat * beat_interval;
        // Short impulse (click)
        for (i64 j = 0; j < 200 && (start + j) < total_frames; ++j)
            buf.set_sample(start + j, 0, static_cast<f32>(std::exp(-j / 20.0)));
    }

    auto tempo = detector.detect_tempo(buf);
    // Should detect something in the ballpark of 120 BPM
    ASSERT_TRUE(tempo.bpm > 80.0 && tempo.bpm < 160.0);
    ASSERT_TRUE(tempo.confidence > 0.0);
    return true;
}
