// tests/test_dsp.cpp - Audio DSP & Speech Processing Library tests
#include "test_framework.h"
#include "hola/dsp/audio_buffer.h"
#include "hola/dsp/filter.h"
#include "hola/dsp/dynamics.h"
#include "hola/dsp/spectrum.h"

#include <cmath>
#include <numeric>

using namespace hola;
using namespace hola::dsp;

// ===========================================================================
// AudioBuffer tests
// ===========================================================================

TEST(DSP_AudioBuffer_Create) {
    auto buf = AudioBuffer::create(2, 1024, 48000);
    ASSERT_TRUE(buf != nullptr);
    ASSERT_EQ(buf->channels(), 2);
    ASSERT_EQ(buf->sample_count(), 1024);
    ASSERT_EQ(buf->sample_rate(), 48000);
    ASSERT_EQ(buf->total_samples(), 2048);
    return true;
}

TEST(DSP_AudioBuffer_CreateInvalid) {
    ASSERT_TRUE(AudioBuffer::create(0, 1024, 48000) == nullptr);
    ASSERT_TRUE(AudioBuffer::create(2, 0, 48000) == nullptr);
    ASSERT_TRUE(AudioBuffer::create(2, 1024, 0) == nullptr);
    return true;
}

TEST(DSP_AudioBuffer_Duration) {
    auto buf = AudioBuffer::create(1, 48000, 48000);
    ASSERT_NEAR(buf->duration_seconds(), 1.0, 1e-9);

    auto buf2 = AudioBuffer::create(2, 24000, 48000);
    ASSERT_NEAR(buf2->duration_seconds(), 0.5, 1e-9);
    return true;
}

TEST(DSP_AudioBuffer_SampleAccess) {
    auto buf = AudioBuffer::create(2, 100, 44100);
    buf->set_sample(0, 10, 0.5f);
    buf->set_sample(1, 10, -0.3f);
    ASSERT_NEAR(buf->sample(0, 10), 0.5f, 1e-6f);
    ASSERT_NEAR(buf->sample(1, 10), -0.3f, 1e-6f);
    // Other samples should be zero (created cleared)
    ASSERT_NEAR(buf->sample(0, 0), 0.0f, 1e-6f);
    return true;
}

TEST(DSP_AudioBuffer_Clear) {
    auto buf = AudioBuffer::create(1, 100, 44100);
    buf->set_sample(0, 50, 1.0f);
    buf->clear();
    ASSERT_NEAR(buf->sample(0, 50), 0.0f, 1e-6f);
    return true;
}

TEST(DSP_AudioBuffer_FillSine) {
    auto buf = AudioBuffer::create(1, 48000, 48000);
    buf->fill_sine(0, 1000.0f, 0.8f);
    // At sample 0, sin(0) = 0
    ASSERT_NEAR(buf->sample(0, 0), 0.0f, 1e-4f);
    // Peak should be close to amplitude
    auto peaks = buf->peak_levels();
    ASSERT_NEAR(peaks[0], 0.8f, 0.01f);
    return true;
}

TEST(DSP_AudioBuffer_PeakLevels) {
    auto buf = AudioBuffer::create(2, 100, 44100);
    buf->set_sample(0, 20, 0.9f);
    buf->set_sample(0, 30, -0.5f);
    buf->set_sample(1, 40, -0.7f);
    auto peaks = buf->peak_levels();
    ASSERT_EQ(static_cast<i32>(peaks.size()), 2);
    ASSERT_NEAR(peaks[0], 0.9f, 1e-6f);
    ASSERT_NEAR(peaks[1], 0.7f, 1e-6f);
    return true;
}

TEST(DSP_AudioBuffer_RmsLevels) {
    // Fill channel 0 with constant 0.5 => RMS should be 0.5
    auto buf = AudioBuffer::create(1, 1000, 44100);
    for (i32 i = 0; i < 1000; ++i) {
        buf->set_sample(0, i, 0.5f);
    }
    auto rms = buf->rms_levels();
    ASSERT_NEAR(rms[0], 0.5f, 1e-4f);
    return true;
}

TEST(DSP_AudioBuffer_MixFrom) {
    auto a = AudioBuffer::create(2, 100, 44100);
    auto b = AudioBuffer::create(2, 100, 44100);
    a->set_sample(0, 10, 0.3f);
    b->set_sample(0, 10, 0.4f);
    auto result = a->mix_from(*b, 1.0f);
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(a->sample(0, 10), 0.7f, 1e-6f);
    return true;
}

TEST(DSP_AudioBuffer_MixFrom_ChannelMismatch) {
    auto a = AudioBuffer::create(2, 100, 44100);
    auto b = AudioBuffer::create(1, 100, 44100);
    auto result = a->mix_from(*b);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(DSP_AudioBuffer_Clone) {
    auto buf = AudioBuffer::create(2, 100, 44100);
    buf->set_sample(0, 50, 0.75f);
    buf->set_sample(1, 50, -0.25f);
    auto c = buf->clone();
    ASSERT_TRUE(c != nullptr);
    ASSERT_EQ(c->channels(), buf->channels());
    ASSERT_EQ(c->sample_count(), buf->sample_count());
    ASSERT_EQ(c->sample_rate(), buf->sample_rate());
    ASSERT_NEAR(c->sample(0, 50), 0.75f, 1e-6f);
    ASSERT_NEAR(c->sample(1, 50), -0.25f, 1e-6f);
    // Modifying clone should not affect original
    c->set_sample(0, 50, 0.0f);
    ASSERT_NEAR(buf->sample(0, 50), 0.75f, 1e-6f);
    return true;
}

// ===========================================================================
// Filter tests
// ===========================================================================

TEST(DSP_Filter_LowpassCoeffs) {
    auto c = design_lowpass(48000.0, 1000.0);
    // b0 + b1 + b2 should be positive (DC gain)
    f64 dc_gain = c.b0 + c.b1 + c.b2;
    ASSERT_TRUE(dc_gain > 0.0);
    // a1, a2 should be finite
    ASSERT_TRUE(std::isfinite(c.a1));
    ASSERT_TRUE(std::isfinite(c.a2));
    return true;
}

TEST(DSP_Filter_HighpassCoeffs) {
    auto c = design_highpass(48000.0, 1000.0);
    // DC gain should be near zero for highpass
    f64 dc_gain = c.b0 + c.b1 + c.b2;
    f64 dc_denom = 1.0 + c.a1 + c.a2;
    f64 dc = dc_gain / dc_denom;
    ASSERT_NEAR(dc, 0.0, 1e-6);
    return true;
}

TEST(DSP_Filter_LowpassAttenuatesHighFreq) {
    // Generate a 10kHz sine at 48kHz sample rate
    auto buf = AudioBuffer::create(1, 4096, 48000);
    buf->fill_sine(0, 10000.0f, 1.0f);
    f32 peak_before = buf->peak_levels()[0];

    // Apply 1kHz lowpass
    auto coeffs = design_lowpass(48000.0, 1000.0);
    auto result = apply_filter(*buf, coeffs);
    ASSERT_TRUE(result.ok());

    f32 peak_after = buf->peak_levels()[0];
    // High frequency should be significantly attenuated
    ASSERT_TRUE(peak_after < peak_before * 0.2f);
    return true;
}

TEST(DSP_Filter_BiquadReset) {
    auto coeffs = design_lowpass(48000.0, 1000.0);
    BiquadFilter filt(coeffs);
    // Process some samples
    for (int i = 0; i < 100; ++i) filt.process(1.0f);
    filt.reset();
    // After reset, processing 0 should give 0
    f32 out = filt.process(0.0f);
    ASSERT_NEAR(out, 0.0f, 1e-10f);
    return true;
}

TEST(DSP_Filter_NotchRejectsCenter) {
    // Generate a sine at the notch frequency
    auto buf = AudioBuffer::create(1, 8192, 48000);
    buf->fill_sine(0, 5000.0f, 1.0f);

    auto coeffs = design_notch(48000.0, 5000.0, 10.0);
    auto result = apply_filter(*buf, coeffs);
    ASSERT_TRUE(result.ok());

    // After steady state, the signal should be heavily attenuated
    // Check the last quarter of the buffer
    f32 peak = 0.0f;
    for (i32 i = 6144; i < 8192; ++i) {
        f32 v = std::abs(buf->sample(0, i));
        if (v > peak) peak = v;
    }
    ASSERT_TRUE(peak < 0.15f);
    return true;
}

// ===========================================================================
// Dynamics tests
// ===========================================================================

TEST(DSP_Dynamics_ApplyGain) {
    auto buf = AudioBuffer::create(1, 100, 44100);
    for (i32 i = 0; i < 100; ++i) buf->set_sample(0, i, 0.5f);
    apply_gain(*buf, 6.0f); // ~2x gain
    f32 expected = 0.5f * db_to_linear(6.0f);
    ASSERT_NEAR(buf->sample(0, 0), expected, 0.01f);
    return true;
}

TEST(DSP_Dynamics_Normalize) {
    auto buf = AudioBuffer::create(1, 1000, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);
    auto result = normalize(*buf, -1.0f);
    ASSERT_TRUE(result.ok());
    f32 target = db_to_linear(-1.0f);
    auto peaks = buf->peak_levels();
    ASSERT_NEAR(peaks[0], target, 0.02f);
    return true;
}

TEST(DSP_Dynamics_CompressorReducesPeaks) {
    auto buf = AudioBuffer::create(1, 4096, 48000);
    buf->fill_sine(0, 440.0f, 1.0f);
    f32 peak_before = buf->peak_levels()[0];

    CompressorParams params;
    params.threshold_db = -12.0f;
    params.ratio = 8.0f;
    params.attack_ms = 0.1f;
    params.release_ms = 10.0f;
    auto result = apply_compressor(*buf, params);
    ASSERT_TRUE(result.ok());

    f32 peak_after = buf->peak_levels()[0];
    ASSERT_TRUE(peak_after < peak_before);
    return true;
}

TEST(DSP_Dynamics_LimiterEnforcesCeiling) {
    auto buf = AudioBuffer::create(1, 4096, 48000);
    buf->fill_sine(0, 440.0f, 1.0f);

    LimiterParams params;
    params.ceiling_db = -6.0f;
    params.release_ms = 10.0f;
    auto result = apply_limiter(*buf, params);
    ASSERT_TRUE(result.ok());

    f32 ceiling_linear = db_to_linear(-6.0f);
    auto peaks = buf->peak_levels();
    // Peak should not exceed ceiling (with small tolerance for envelope)
    ASSERT_TRUE(peaks[0] <= ceiling_linear + 0.01f);
    return true;
}

TEST(DSP_Dynamics_LinearDbRoundtrip) {
    f32 db_val = -6.0f;
    f32 lin = db_to_linear(db_val);
    f32 back = linear_to_db(lin);
    ASSERT_NEAR(back, db_val, 1e-4f);
    return true;
}

// ===========================================================================
// Spectrum tests
// ===========================================================================

TEST(DSP_Spectrum_FFT_KnownSine) {
    // 1024-sample buffer at 1024 Hz sample rate, 100 Hz sine
    // => bin 100 should have the peak
    i32 N = 1024;
    std::vector<f32> samples(N);
    f64 freq = 100.0;
    f64 sr = 1024.0;
    for (i32 i = 0; i < N; ++i) {
        samples[i] = static_cast<f32>(std::sin(2.0 * 3.14159265358979323846 * freq * i / sr));
    }

    auto mag = compute_magnitude_spectrum(samples.data(), N);
    // Find peak bin
    i32 peak_bin = 0;
    f32 peak_val = 0.0f;
    i32 half = N / 2 + 1;
    for (i32 i = 1; i < half; ++i) {
        if (mag[i] > peak_val) {
            peak_val = mag[i];
            peak_bin = i;
        }
    }
    ASSERT_EQ(peak_bin, 100);
    return true;
}

TEST(DSP_Spectrum_WindowHann_ZeroAtEdges) {
    auto w = create_window(WindowType::Hann, 256);
    ASSERT_EQ(static_cast<i32>(w.size()), 256);
    ASSERT_NEAR(w[0], 0.0f, 1e-6f);
    ASSERT_NEAR(w[255], 0.0f, 1e-6f);
    // Middle should be near 1.0
    ASSERT_NEAR(w[128], 1.0f, 0.01f);
    return true;
}

TEST(DSP_Spectrum_WindowHamming) {
    auto w = create_window(WindowType::Hamming, 128);
    ASSERT_EQ(static_cast<i32>(w.size()), 128);
    // Hamming doesn't go to zero at edges, but is small
    ASSERT_TRUE(w[0] < 0.1f);
    ASSERT_TRUE(w[0] > 0.0f);
    return true;
}

TEST(DSP_Spectrum_WindowRectangular) {
    auto w = create_window(WindowType::Rectangular, 64);
    for (i32 i = 0; i < 64; ++i) {
        ASSERT_NEAR(w[i], 1.0f, 1e-6f);
    }
    return true;
}

TEST(DSP_Spectrum_IFFT_Roundtrip) {
    i32 N = 256;
    std::vector<std::complex<f64>> data(N);
    for (i32 i = 0; i < N; ++i) {
        data[i] = {std::sin(2.0 * 3.14159265358979323846 * 7.0 * i / N), 0.0};
    }
    auto original = data;
    fft(data);
    ifft(data);
    for (i32 i = 0; i < N; ++i) {
        ASSERT_NEAR(data[i].real(), original[i].real(), 1e-10);
        ASSERT_NEAR(data[i].imag(), original[i].imag(), 1e-10);
    }
    return true;
}

TEST(DSP_Spectrum_Spectrogram_FrameCount) {
    auto buf = AudioBuffer::create(1, 8192, 48000);
    buf->fill_sine(0, 1000.0f, 1.0f);

    SpectrogramParams params;
    params.fft_size = 1024;
    params.hop_size = 512;
    params.window = WindowType::Hann;

    auto result = compute_spectrogram(*buf, 0, params);
    ASSERT_TRUE(result.ok());

    auto& spec = result.value();
    // Expected frames: floor((8192 - 1024) / 512) + 1 = 14 + 1 = 15
    i32 expected_frames = (8192 - 1024) / 512 + 1;
    ASSERT_EQ(static_cast<i32>(spec.frames.size()), expected_frames);
    ASSERT_EQ(spec.fft_size, 1024);
    ASSERT_EQ(spec.hop_size, 512);

    // Each frame should have fft_size/2 + 1 bins
    ASSERT_EQ(static_cast<i32>(spec.frames[0].size()), 513);
    return true;
}

TEST(DSP_Spectrum_Spectrogram_TimeFreq) {
    Spectrogram spec;
    spec.fft_size = 2048;
    spec.hop_size = 512;
    spec.sample_rate = 48000;

    ASSERT_NEAR(spec.time_at_frame(0), 0.0, 1e-9);
    ASSERT_NEAR(spec.time_at_frame(1), 512.0 / 48000.0, 1e-9);
    ASSERT_NEAR(spec.freq_at_bin(0), 0.0, 1e-9);
    ASSERT_NEAR(spec.freq_at_bin(1), 48000.0 / 2048.0, 1e-6);
    return true;
}
