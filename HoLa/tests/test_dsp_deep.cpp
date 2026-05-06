// tests/test_dsp_deep.cpp - Tests for time stretching, effects, and resampling
#include "test_framework.h"
#include "hola/dsp/audio_buffer.h"
#include "hola/dsp/timestretch.h"
#include "hola/dsp/effects.h"
#include "hola/dsp/resample.h"

#include <cmath>
#include <numeric>

using namespace hola;
using namespace hola::dsp;

// ===========================================================================
// TimeStretch tests
// ===========================================================================

TEST(DSP_TimeStretch_2x_DoublesLength) {
    auto buf = AudioBuffer::create(1, 8192, 44100);
    buf->fill_sine(0, 440.0f, 0.8f);

    TimeStretchParams params;
    params.time_ratio = 2.0;
    params.fft_size = 2048;
    params.hop_size = 512;

    auto result = time_stretch(*buf, params);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    // Output should be approximately 2x the input length
    f64 ratio = static_cast<f64>(out->sample_count()) / static_cast<f64>(buf->sample_count());
    ASSERT_NEAR(ratio, 2.0, 0.15);
    return true;
}

TEST(DSP_TimeStretch_HalfSpeed_HalvesLength) {
    auto buf = AudioBuffer::create(1, 8192, 44100);
    buf->fill_sine(0, 440.0f, 0.8f);

    TimeStretchParams params;
    params.time_ratio = 0.5;
    params.fft_size = 2048;
    params.hop_size = 512;

    auto result = time_stretch(*buf, params);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    f64 ratio = static_cast<f64>(out->sample_count()) / static_cast<f64>(buf->sample_count());
    ASSERT_NEAR(ratio, 0.5, 0.15);
    return true;
}

TEST(DSP_TimeStretch_Unity_PreservesLength) {
    auto buf = AudioBuffer::create(1, 8192, 44100);
    buf->fill_sine(0, 440.0f, 0.8f);

    TimeStretchParams params;
    params.time_ratio = 1.0;
    params.fft_size = 2048;
    params.hop_size = 512;

    auto result = time_stretch(*buf, params);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    f64 ratio = static_cast<f64>(out->sample_count()) / static_cast<f64>(buf->sample_count());
    ASSERT_NEAR(ratio, 1.0, 0.1);
    return true;
}

TEST(DSP_TimeStretch_Stereo) {
    auto buf = AudioBuffer::create(2, 8192, 44100);
    buf->fill_sine(0, 440.0f, 0.8f);
    buf->fill_sine(1, 880.0f, 0.5f);

    TimeStretchParams params;
    params.time_ratio = 1.5;
    params.fft_size = 2048;
    params.hop_size = 512;

    auto result = time_stretch(*buf, params);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->channels(), 2);

    f64 ratio = static_cast<f64>(result.value()->sample_count()) / static_cast<f64>(buf->sample_count());
    ASSERT_NEAR(ratio, 1.5, 0.15);
    return true;
}

TEST(DSP_TimeStretch_InvalidRatio) {
    auto buf = AudioBuffer::create(1, 8192, 44100);
    buf->fill_sine(0, 440.0f, 0.8f);

    TimeStretchParams params;
    params.time_ratio = -1.0;
    auto result = time_stretch(*buf, params);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(DSP_PitchShift_ZeroSemitones_ApproxIdentity) {
    auto buf = AudioBuffer::create(1, 8192, 44100);
    buf->fill_sine(0, 440.0f, 0.8f);

    auto result = pitch_shift(*buf, 0.0);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    // Length should be approximately preserved
    f64 len_ratio = static_cast<f64>(out->sample_count()) / static_cast<f64>(buf->sample_count());
    ASSERT_NEAR(len_ratio, 1.0, 0.15);

    // Output should have energy
    auto peaks = out->peak_levels();
    ASSERT_TRUE(peaks[0] > 0.1f);
    return true;
}

// ===========================================================================
// DelayLine tests
// ===========================================================================

TEST(DSP_DelayLine_WriteRead) {
    DelayLine dl(100);
    dl.write(0.5f);
    // Reading at delay 0 should return the last written sample
    f32 val = dl.read(0.0f);
    ASSERT_NEAR(val, 0.5f, 1e-6f);
    return true;
}

TEST(DSP_DelayLine_IntegerDelay) {
    DelayLine dl(100);
    // Write a sequence
    dl.write(1.0f);
    dl.write(2.0f);
    dl.write(3.0f);
    // Delay of 0 => last written = 3.0
    ASSERT_NEAR(dl.read(0.0f), 3.0f, 1e-6f);
    // Delay of 1 => second to last = 2.0
    ASSERT_NEAR(dl.read(1.0f), 2.0f, 1e-6f);
    // Delay of 2 => first written = 1.0
    ASSERT_NEAR(dl.read(2.0f), 1.0f, 1e-6f);
    return true;
}

TEST(DSP_DelayLine_FractionalDelay) {
    DelayLine dl(100);
    dl.write(1.0f);
    dl.write(3.0f);
    // Delay 0.5 should interpolate between 3.0 (delay=0) and 1.0 (delay=1)
    f32 val = dl.read(0.5f);
    ASSERT_NEAR(val, 2.0f, 1e-5f);
    return true;
}

TEST(DSP_DelayLine_Clear) {
    DelayLine dl(100);
    dl.write(1.0f);
    dl.write(2.0f);
    dl.clear();
    ASSERT_NEAR(dl.read(0.0f), 0.0f, 1e-6f);
    ASSERT_NEAR(dl.read(1.0f), 0.0f, 1e-6f);
    return true;
}

// ===========================================================================
// Effects tests
// ===========================================================================

TEST(DSP_Delay_OutputHasEnergy) {
    // Create a short impulse followed by silence
    auto buf = AudioBuffer::create(1, 44100, 44100); // 1 second
    buf->set_sample(0, 0, 1.0f); // impulse at sample 0

    DelayParams params;
    params.delay_ms = 100.0f;
    params.feedback = 0.5f;
    params.mix = 0.5f;

    auto result = apply_delay(*buf, params);
    ASSERT_TRUE(result.ok());

    // There should be energy after the impulse due to delay
    f32 late_energy = 0.0f;
    i32 delay_samples = static_cast<i32>(0.1f * 44100.0f); // 100ms
    for (i32 i = delay_samples - 10; i < delay_samples + 10 && i < 44100; ++i) {
        late_energy += std::abs(buf->sample(0, i));
    }
    ASSERT_TRUE(late_energy > 0.01f);
    return true;
}

TEST(DSP_Delay_PingPong) {
    auto buf = AudioBuffer::create(2, 44100, 44100);
    buf->set_sample(0, 0, 1.0f); // impulse on left only

    DelayParams params;
    params.delay_ms = 100.0f;
    params.feedback = 0.3f;
    params.mix = 0.5f;
    params.ping_pong = true;

    auto result = apply_delay(*buf, params);
    ASSERT_TRUE(result.ok());

    // Right channel should have energy from ping-pong
    f32 right_energy = 0.0f;
    for (i32 i = 4000; i < 5000; ++i) {
        right_energy += std::abs(buf->sample(1, i));
    }
    ASSERT_TRUE(right_energy > 0.001f);
    return true;
}

TEST(DSP_Reverb_TailHasEnergy) {
    // Impulse followed by silence
    auto buf = AudioBuffer::create(1, 44100, 44100);
    buf->set_sample(0, 0, 1.0f);

    ReverbParams params;
    params.room_size = 0.8f;
    params.damping = 0.5f;
    params.mix = 0.5f;
    params.pre_delay_ms = 10.0f;

    auto result = apply_reverb(*buf, params);
    ASSERT_TRUE(result.ok());

    // Check that there is energy in the tail (after 100ms)
    f32 tail_energy = 0.0f;
    for (i32 i = 4410; i < 8820; ++i) {
        tail_energy += std::abs(buf->sample(0, i));
    }
    ASSERT_TRUE(tail_energy > 0.01f);
    return true;
}

TEST(DSP_Reverb_PreservesLength) {
    auto buf = AudioBuffer::create(1, 22050, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);

    ReverbParams params;
    params.room_size = 0.5f;
    params.mix = 0.3f;

    auto result = apply_reverb(*buf, params);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(buf->sample_count(), 22050);
    return true;
}

TEST(DSP_Chorus_PreservesLength) {
    auto buf = AudioBuffer::create(1, 22050, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);

    ChorusParams params;
    params.rate_hz = 1.5f;
    params.depth_ms = 3.0f;
    params.mix = 0.5f;
    params.voices = 2;

    auto result = apply_chorus(*buf, params);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(buf->sample_count(), 22050);

    // Output should still have energy
    auto peaks = buf->peak_levels();
    ASSERT_TRUE(peaks[0] > 0.1f);
    return true;
}

TEST(DSP_Chorus_MultipleVoices) {
    auto buf = AudioBuffer::create(1, 22050, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);

    ChorusParams params;
    params.voices = 4;
    params.mix = 0.5f;

    auto result = apply_chorus(*buf, params);
    ASSERT_TRUE(result.ok());
    auto peaks = buf->peak_levels();
    ASSERT_TRUE(peaks[0] > 0.05f);
    return true;
}

TEST(DSP_Flanger_PreservesLength) {
    auto buf = AudioBuffer::create(1, 22050, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);

    FlangerParams params;
    params.rate_hz = 0.5f;
    params.depth_ms = 2.0f;
    params.feedback = 0.5f;
    params.mix = 0.5f;

    auto result = apply_flanger(*buf, params);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(buf->sample_count(), 22050);

    auto peaks = buf->peak_levels();
    ASSERT_TRUE(peaks[0] > 0.1f);
    return true;
}

TEST(DSP_Delay_InvalidFeedback) {
    auto buf = AudioBuffer::create(1, 1000, 44100);
    DelayParams params;
    params.feedback = 1.0f; // invalid, must be < 1
    auto result = apply_delay(*buf, params);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ===========================================================================
// Resample tests
// ===========================================================================

TEST(DSP_Resample_44100_to_48000) {
    auto buf = AudioBuffer::create(1, 44100, 44100); // 1 second
    buf->fill_sine(0, 440.0f, 0.8f);

    auto result = resample(*buf, 48000, ResampleQuality::Sinc);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    ASSERT_EQ(out->sample_rate(), 48000);
    // Duration should be approximately preserved
    ASSERT_NEAR(out->duration_seconds(), 1.0, 0.02);
    return true;
}

TEST(DSP_Resample_48000_to_44100) {
    auto buf = AudioBuffer::create(1, 48000, 48000); // 1 second
    buf->fill_sine(0, 440.0f, 0.8f);

    auto result = resample(*buf, 44100, ResampleQuality::Sinc);
    ASSERT_TRUE(result.ok());

    auto& out = result.value();
    ASSERT_EQ(out->sample_rate(), 44100);
    ASSERT_NEAR(out->duration_seconds(), 1.0, 0.02);
    return true;
}

TEST(DSP_Resample_Nearest_CorrectLength) {
    auto buf = AudioBuffer::create(1, 1000, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);

    auto result = resample_ratio(*buf, 2.0, ResampleQuality::Nearest);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->sample_count(), 2000);
    return true;
}

TEST(DSP_Resample_Linear_CorrectLength) {
    auto buf = AudioBuffer::create(1, 1000, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);

    auto result = resample_ratio(*buf, 0.5, ResampleQuality::Linear);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->sample_count(), 500);
    return true;
}

TEST(DSP_Resample_Sinc_CorrectLength) {
    auto buf = AudioBuffer::create(1, 1000, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);

    auto result = resample_ratio(*buf, 1.5, ResampleQuality::Sinc);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->sample_count(), 1500);
    return true;
}

TEST(DSP_Resample_Sinc_PreservesFrequency) {
    // Create a 1000 Hz sine at 44100 Hz
    i32 sr = 44100;
    i32 n = 44100; // 1 second
    auto buf = AudioBuffer::create(1, n, sr);
    buf->fill_sine(0, 1000.0f, 0.9f);

    // Resample to 48000
    auto result = resample(*buf, 48000, ResampleQuality::Sinc);
    ASSERT_TRUE(result.ok());
    auto& out = result.value();

    // Verify the resampled signal still has a 1000 Hz component
    // Check zero crossings: a 1000 Hz sine at 48000 Hz has ~48 samples/cycle
    // Count positive-to-negative zero crossings in a stable region
    i32 crossings = 0;
    i32 out_n = out->sample_count();
    i32 start = out_n / 4;
    i32 end = out_n * 3 / 4;
    for (i32 i = start + 1; i < end; ++i) {
        f32 prev = out->sample(0, i - 1);
        f32 curr = out->sample(0, i);
        if (prev >= 0.0f && curr < 0.0f) {
            ++crossings;
        }
    }

    // Expected crossings in half the buffer at 1000 Hz = 500
    // (half the 1-second buffer, 1000 cycles/sec, one neg crossing per cycle)
    ASSERT_NEAR(static_cast<f64>(crossings), 500.0, 10.0);
    return true;
}

TEST(DSP_Resample_Stereo) {
    auto buf = AudioBuffer::create(2, 4000, 44100);
    buf->fill_sine(0, 440.0f, 0.8f);
    buf->fill_sine(1, 880.0f, 0.5f);

    auto result = resample_ratio(*buf, 2.0, ResampleQuality::Sinc);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->channels(), 2);
    ASSERT_EQ(result.value()->sample_count(), 8000);
    return true;
}

TEST(DSP_Resample_InvalidRatio) {
    auto buf = AudioBuffer::create(1, 1000, 44100);
    auto result = resample_ratio(*buf, -1.0, ResampleQuality::Sinc);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(DSP_Resample_InvalidTargetRate) {
    auto buf = AudioBuffer::create(1, 1000, 44100);
    auto result = resample(*buf, 0, ResampleQuality::Sinc);
    ASSERT_TRUE(!result.ok());
    return true;
}
