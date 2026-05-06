// tests/test_dsp_deep2.cpp - Tests for parametric EQ, WAV I/O, and mixer
#include "test_framework.h"
#include "hola/dsp/audio_buffer.h"
#include "hola/dsp/parametric_eq.h"
#include "hola/dsp/wav_io.h"
#include "hola/dsp/mixer.h"
#include "hola/dsp/dynamics.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <filesystem>

using namespace hola;
using namespace hola::dsp;

// Helper: get a temp file path for WAV tests
static std::string temp_wav_path(const char* suffix) {
    auto tmp = std::filesystem::temp_directory_path() / ("hola_test_" + std::string(suffix) + ".wav");
    return tmp.string();
}

// Helper: cleanup temp file
struct TempFileGuard {
    std::string path;
    ~TempFileGuard() { std::filesystem::remove(path); }
};

// ===========================================================================
// ParametricEQ tests
// ===========================================================================

TEST(DSP_ParametricEQ_FlatPresetPassthrough) {
    auto buf = AudioBuffer::create(2, 4096, 48000);
    buf->fill_sine(0, 1000.0f, 0.8f);
    buf->fill_sine(1, 1000.0f, 0.8f);
    auto original = buf->clone();

    ParametricEQ eq(48000, 2);
    auto flat = ParametricEQ::preset_flat();
    for (auto& b : flat) eq.add_band(b);

    auto result = eq.process(*buf);
    ASSERT_TRUE(result.ok());

    // Flat EQ (0 dB gain on all peak bands) should be near-passthrough
    // Compare RMS of original vs processed - should be very close
    auto rms_orig = original->rms_levels();
    auto rms_proc = buf->rms_levels();
    ASSERT_NEAR(rms_proc[0], rms_orig[0], 0.01f);
    ASSERT_NEAR(rms_proc[1], rms_orig[1], 0.01f);
    return true;
}

TEST(DSP_ParametricEQ_BassBoostIncreasesLowFreqEnergy) {
    // Create a buffer with a low-frequency sine (100 Hz)
    auto buf = AudioBuffer::create(1, 8192, 48000);
    buf->fill_sine(0, 100.0f, 0.5f);
    f32 rms_before = buf->rms_levels()[0];

    ParametricEQ eq(48000, 1);
    auto preset = ParametricEQ::preset_bass_boost();
    for (auto& b : preset) eq.add_band(b);

    auto result = eq.process(*buf);
    ASSERT_TRUE(result.ok());

    f32 rms_after = buf->rms_levels()[0];
    // Bass boost should increase low-frequency energy
    ASSERT_TRUE(rms_after > rms_before * 1.2f);
    return true;
}

TEST(DSP_ParametricEQ_FrequencyResponseAtBandCenter) {
    ParametricEQ eq(48000, 2);
    EqBand band;
    band.type = EqBand::Type::Peak;
    band.frequency = 1000.0;
    band.gain_db = 6.0;
    band.q = 2.0;
    eq.add_band(band);

    std::vector<f32> freqs = {1000.0f};
    auto resp = eq.frequency_response(freqs);
    ASSERT_EQ(static_cast<i32>(resp.size()), 1);
    // At the center frequency, response should match the gain
    ASSERT_NEAR(resp[0], 6.0f, 0.5f);
    return true;
}

TEST(DSP_ParametricEQ_FrequencyResponseOffCenter) {
    ParametricEQ eq(48000, 2);
    EqBand band;
    band.type = EqBand::Type::Peak;
    band.frequency = 1000.0;
    band.gain_db = 12.0;
    band.q = 4.0;
    eq.add_band(band);

    // Far from center, response should be near 0 dB
    std::vector<f32> freqs = {100.0f, 10000.0f};
    auto resp = eq.frequency_response(freqs);
    ASSERT_TRUE(std::abs(resp[0]) < 1.0f);
    ASSERT_TRUE(std::abs(resp[1]) < 1.0f);
    return true;
}

TEST(DSP_ParametricEQ_AddRemoveBands) {
    ParametricEQ eq(48000, 2);
    ASSERT_EQ(eq.band_count(), 0);

    EqBand b1;
    b1.frequency = 500.0;
    eq.add_band(b1);
    ASSERT_EQ(eq.band_count(), 1);

    EqBand b2;
    b2.frequency = 2000.0;
    eq.add_band(b2);
    ASSERT_EQ(eq.band_count(), 2);

    eq.remove_band(0);
    ASSERT_EQ(eq.band_count(), 1);
    ASSERT_NEAR(eq.band(0).frequency, 2000.0, 1e-6);

    eq.remove_band(0);
    ASSERT_EQ(eq.band_count(), 0);
    return true;
}

TEST(DSP_ParametricEQ_MaxBandsEnforced) {
    ParametricEQ eq(48000, 2);
    for (i32 i = 0; i < ParametricEQ::MAX_BANDS + 3; ++i) {
        EqBand b;
        b.frequency = 100.0 * (i + 1);
        eq.add_band(b);
    }
    ASSERT_EQ(eq.band_count(), ParametricEQ::MAX_BANDS);
    return true;
}

TEST(DSP_ParametricEQ_Reset) {
    ParametricEQ eq(48000, 1);
    EqBand b;
    b.type = EqBand::Type::Peak;
    b.frequency = 1000.0;
    b.gain_db = 6.0;
    b.q = 1.0;
    eq.add_band(b);

    // Process some audio to build up filter state
    auto buf = AudioBuffer::create(1, 1024, 48000);
    buf->fill_sine(0, 1000.0f, 0.8f);
    eq.process(*buf);

    // Reset and process silence - should get silence out
    eq.reset();
    auto silence = AudioBuffer::create(1, 256, 48000);
    eq.process(*silence);
    auto peaks = silence->peak_levels();
    ASSERT_NEAR(peaks[0], 0.0f, 1e-6f);
    return true;
}

TEST(DSP_ParametricEQ_DisabledBandSkipped) {
    auto buf = AudioBuffer::create(1, 4096, 48000);
    buf->fill_sine(0, 1000.0f, 0.8f);
    auto original = buf->clone();

    ParametricEQ eq(48000, 1);
    EqBand b;
    b.type = EqBand::Type::Peak;
    b.frequency = 1000.0;
    b.gain_db = 12.0;
    b.q = 1.0;
    b.enabled = false;
    eq.add_band(b);

    eq.process(*buf);

    // Disabled band should not change the signal
    auto rms_orig = original->rms_levels()[0];
    auto rms_proc = buf->rms_levels()[0];
    ASSERT_NEAR(rms_proc, rms_orig, 1e-6f);
    return true;
}

TEST(DSP_ParametricEQ_SetBandUpdatesCoeffs) {
    ParametricEQ eq(48000, 2);
    EqBand b;
    b.type = EqBand::Type::Peak;
    b.frequency = 1000.0;
    b.gain_db = 0.0;
    b.q = 1.0;
    eq.add_band(b);

    // Update to +12 dB
    b.gain_db = 12.0;
    eq.set_band(0, b);

    std::vector<f32> freqs = {1000.0f};
    auto resp = eq.frequency_response(freqs);
    ASSERT_NEAR(resp[0], 12.0f, 0.5f);
    return true;
}

// ===========================================================================
// WAV I/O tests
// ===========================================================================

TEST(DSP_WavIO_SaveLoad16bit_Roundtrip) {
    auto path = temp_wav_path("16bit");
    TempFileGuard guard{path};

    // Create a test buffer with a sine wave
    auto buf = AudioBuffer::create(2, 4800, 48000);
    buf->fill_sine(0, 440.0f, 0.7f);
    buf->fill_sine(1, 880.0f, 0.5f);

    auto save_result = wav_save(*buf, path, 16);
    ASSERT_TRUE(save_result.ok());

    auto load_result = wav_load(path);
    ASSERT_TRUE(load_result.ok());

    auto& loaded = load_result.value();
    ASSERT_EQ(loaded->channels(), 2);
    ASSERT_EQ(loaded->sample_count(), 4800);
    ASSERT_EQ(loaded->sample_rate(), 48000);

    // 16-bit quantization error: 1/32768 ~ 3e-5
    for (i32 i = 100; i < 200; ++i) {
        ASSERT_NEAR(loaded->sample(0, i), buf->sample(0, i), 0.001f);
        ASSERT_NEAR(loaded->sample(1, i), buf->sample(1, i), 0.001f);
    }
    return true;
}

TEST(DSP_WavIO_SaveLoadFloat_Roundtrip) {
    auto path = temp_wav_path("float");
    TempFileGuard guard{path};

    auto buf = AudioBuffer::create(1, 2400, 44100);
    buf->fill_sine(0, 1000.0f, 0.9f);

    auto save_result = wav_save_float(*buf, path);
    ASSERT_TRUE(save_result.ok());

    auto load_result = wav_load(path);
    ASSERT_TRUE(load_result.ok());

    auto& loaded = load_result.value();
    ASSERT_EQ(loaded->channels(), 1);
    ASSERT_EQ(loaded->sample_count(), 2400);
    ASSERT_EQ(loaded->sample_rate(), 44100);

    // Float should be exact (or very close)
    for (i32 i = 0; i < 2400; ++i) {
        ASSERT_NEAR(loaded->sample(0, i), buf->sample(0, i), 1e-6f);
    }
    return true;
}

TEST(DSP_WavIO_Probe) {
    auto path = temp_wav_path("probe");
    TempFileGuard guard{path};

    auto buf = AudioBuffer::create(2, 48000, 48000);
    buf->fill_sine(0, 440.0f, 0.5f);
    wav_save(*buf, path, 16);

    auto probe_result = wav_probe(path);
    ASSERT_TRUE(probe_result.ok());

    auto& info = probe_result.value();
    ASSERT_EQ(info.channels, 2);
    ASSERT_EQ(info.sample_rate, 48000);
    ASSERT_EQ(info.bits_per_sample, 16);
    ASSERT_EQ(info.total_samples, 48000);
    ASSERT_NEAR(info.duration_seconds, 1.0, 1e-6);
    ASSERT_TRUE(!info.is_float);
    return true;
}

TEST(DSP_WavIO_ProbeFloat) {
    auto path = temp_wav_path("probe_float");
    TempFileGuard guard{path};

    auto buf = AudioBuffer::create(1, 22050, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);
    wav_save_float(*buf, path);

    auto probe_result = wav_probe(path);
    ASSERT_TRUE(probe_result.ok());

    auto& info = probe_result.value();
    ASSERT_EQ(info.channels, 1);
    ASSERT_EQ(info.sample_rate, 44100);
    ASSERT_EQ(info.bits_per_sample, 32);
    ASSERT_TRUE(info.is_float);
    ASSERT_NEAR(info.duration_seconds, 0.5, 1e-6);
    return true;
}

TEST(DSP_WavIO_LoadRange) {
    auto path = temp_wav_path("range");
    TempFileGuard guard{path};

    auto buf = AudioBuffer::create(1, 10000, 44100);
    // Fill with a ramp so we can verify exact positions
    for (i32 i = 0; i < 10000; ++i) {
        buf->set_sample(0, i, static_cast<f32>(i) / 10000.0f);
    }
    wav_save_float(*buf, path);

    // Load samples 1000..2999
    auto load_result = wav_load_range(path, 1000, 2000);
    ASSERT_TRUE(load_result.ok());

    auto& loaded = load_result.value();
    ASSERT_EQ(loaded->sample_count(), 2000);
    ASSERT_EQ(loaded->channels(), 1);

    // Verify first and last samples of the range
    ASSERT_NEAR(loaded->sample(0, 0), 1000.0f / 10000.0f, 1e-5f);
    ASSERT_NEAR(loaded->sample(0, 1999), 2999.0f / 10000.0f, 1e-5f);
    return true;
}

TEST(DSP_WavIO_LoadRange_OutOfBounds) {
    auto path = temp_wav_path("range_oob");
    TempFileGuard guard{path};

    auto buf = AudioBuffer::create(1, 1000, 44100);
    buf->fill_sine(0, 440.0f, 0.5f);
    wav_save(*buf, path, 16);

    // Start beyond end
    auto result = wav_load_range(path, 2000, 100);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(DSP_WavIO_LoadNonexistent) {
    auto result = wav_load("nonexistent_file_12345.wav");
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(DSP_WavIO_SaveInvalidBits) {
    auto buf = AudioBuffer::create(1, 100, 44100);
    auto result = wav_save(*buf, "test.wav", 12);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ===========================================================================
// ChannelStrip tests
// ===========================================================================

TEST(DSP_ChannelStrip_ProcessWithVolume) {
    auto buf = AudioBuffer::create(2, 4096, 48000);
    buf->fill_sine(0, 440.0f, 0.5f);
    buf->fill_sine(1, 440.0f, 0.5f);

    ChannelStrip strip("test", 48000);
    strip.set_volume_db(-6.0f);

    auto result = strip.process(*buf);
    ASSERT_TRUE(result.ok());

    // -6 dB ~ 0.5x, so peak should be around 0.25
    auto peaks = buf->peak_levels();
    f32 expected = 0.5f * db_to_linear(-6.0f);
    // Pan at center with constant-power law: cos(pi/4) ~ 0.707
    f32 pan_factor = std::cos(0.25f * 3.14159265f);
    expected *= pan_factor;
    ASSERT_NEAR(peaks[0], expected, 0.05f);
    return true;
}

TEST(DSP_ChannelStrip_MuteProducesSilence) {
    auto buf = AudioBuffer::create(2, 1024, 48000);
    buf->fill_sine(0, 440.0f, 0.8f);
    buf->fill_sine(1, 440.0f, 0.8f);

    ChannelStrip strip("muted", 48000);
    strip.set_muted(true);

    auto result = strip.process(*buf);
    ASSERT_TRUE(result.ok());

    auto peaks = buf->peak_levels();
    ASSERT_NEAR(peaks[0], 0.0f, 1e-6f);
    ASSERT_NEAR(peaks[1], 0.0f, 1e-6f);
    ASSERT_NEAR(strip.peak_l(), 0.0f, 1e-6f);
    ASSERT_NEAR(strip.peak_r(), 0.0f, 1e-6f);
    return true;
}

TEST(DSP_ChannelStrip_EQProcessing) {
    auto buf = AudioBuffer::create(2, 8192, 48000);
    buf->fill_sine(0, 100.0f, 0.5f);
    buf->fill_sine(1, 100.0f, 0.5f);
    f32 rms_before = buf->rms_levels()[0];

    ChannelStrip strip("eq_test", 48000);
    // Add a bass boost EQ band
    EqBand band;
    band.type = EqBand::Type::Peak;
    band.frequency = 100.0;
    band.gain_db = 10.0;
    band.q = 1.0;
    strip.eq().add_band(band);
    strip.set_eq_enabled(true);
    strip.set_volume_db(0.0f);

    auto result = strip.process(*buf);
    ASSERT_TRUE(result.ok());

    // The 100 Hz content should be boosted
    f32 rms_after = buf->rms_levels()[0];
    ASSERT_TRUE(rms_after > rms_before * 1.5f);
    return true;
}

TEST(DSP_ChannelStrip_InsertEffects) {
    auto buf = AudioBuffer::create(2, 4096, 48000);
    buf->fill_sine(0, 440.0f, 0.8f);
    buf->fill_sine(1, 440.0f, 0.8f);

    ChannelStrip strip("insert_test", 48000);
    strip.set_eq_enabled(false);

    // Add an insert that halves the signal
    InsertSlot slot;
    slot.name = "half_gain";
    slot.enabled = true;
    slot.process = [](AudioBuffer& b) -> Result<void> {
        f32* data = b.data();
        i32 total = b.sample_count() * b.channels();
        for (i32 i = 0; i < total; ++i) data[i] *= 0.5f;
        return {};
    };
    strip.add_insert(std::move(slot));

    f32 peak_before = buf->peak_levels()[0];
    auto result = strip.process(*buf);
    ASSERT_TRUE(result.ok());

    // Signal should be halved (plus pan law)
    auto peaks = buf->peak_levels();
    f32 pan_factor = std::cos(0.25f * 3.14159265f);
    f32 expected = peak_before * 0.5f * pan_factor;
    ASSERT_NEAR(peaks[0], expected, 0.05f);
    return true;
}

TEST(DSP_ChannelStrip_PanLeft) {
    auto buf = AudioBuffer::create(2, 4096, 48000);
    buf->fill_sine(0, 440.0f, 0.5f);
    buf->fill_sine(1, 440.0f, 0.5f);

    ChannelStrip strip("pan_test", 48000);
    strip.set_pan(-1.0f); // full left

    auto result = strip.process(*buf);
    ASSERT_TRUE(result.ok());

    // Full left: right channel should be near zero
    ASSERT_TRUE(strip.peak_l() > 0.3f);
    ASSERT_NEAR(strip.peak_r(), 0.0f, 0.01f);
    return true;
}

TEST(DSP_ChannelStrip_Metering) {
    auto buf = AudioBuffer::create(2, 1024, 48000);
    buf->fill_sine(0, 440.0f, 0.9f);
    buf->fill_sine(1, 440.0f, 0.3f);

    ChannelStrip strip("meter_test", 48000);
    strip.process(*buf);

    ASSERT_TRUE(strip.peak_l() > 0.0f);
    ASSERT_TRUE(strip.peak_r() > 0.0f);

    strip.reset_peaks();
    ASSERT_NEAR(strip.peak_l(), 0.0f, 1e-6f);
    ASSERT_NEAR(strip.peak_r(), 0.0f, 1e-6f);
    return true;
}

// ===========================================================================
// Mixer tests
// ===========================================================================

TEST(DSP_Mixer_AddChannels) {
    Mixer mixer(48000);
    mixer.add_channel("vocals");
    mixer.add_channel("drums");
    mixer.add_channel("bass");

    ASSERT_EQ(mixer.channel_count(), 3);
    ASSERT_TRUE(mixer.find_channel("vocals") != nullptr);
    ASSERT_TRUE(mixer.find_channel("drums") != nullptr);
    ASSERT_TRUE(mixer.find_channel("bass") != nullptr);
    ASSERT_TRUE(mixer.find_channel("guitar") == nullptr);
    return true;
}

TEST(DSP_Mixer_RemoveChannel) {
    Mixer mixer(48000);
    mixer.add_channel("ch1");
    mixer.add_channel("ch2");
    ASSERT_EQ(mixer.channel_count(), 2);

    mixer.remove_channel("ch1");
    ASSERT_EQ(mixer.channel_count(), 1);
    ASSERT_TRUE(mixer.find_channel("ch1") == nullptr);
    ASSERT_TRUE(mixer.find_channel("ch2") != nullptr);
    return true;
}

TEST(DSP_Mixer_MixTwoChannels) {
    Mixer mixer(48000);
    auto& ch1 = mixer.add_channel("sine_a");
    auto& ch2 = mixer.add_channel("sine_b");
    ch1.set_volume_db(0.0f);
    ch2.set_volume_db(0.0f);

    auto buf_a = AudioBuffer::create(2, 4096, 48000);
    buf_a->fill_sine(0, 440.0f, 0.3f);
    buf_a->fill_sine(1, 440.0f, 0.3f);

    auto buf_b = AudioBuffer::create(2, 4096, 48000);
    buf_b->fill_sine(0, 880.0f, 0.3f);
    buf_b->fill_sine(1, 880.0f, 0.3f);

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> inputs;
    inputs["sine_a"] = buf_a;
    inputs["sine_b"] = buf_b;

    auto result = mixer.mix(inputs);
    ASSERT_TRUE(result.ok());

    auto& output = result.value();
    ASSERT_EQ(output->channels(), 2);
    ASSERT_EQ(output->sample_count(), 4096);

    // Output should have energy from both channels
    auto peaks = output->peak_levels();
    ASSERT_TRUE(peaks[0] > 0.1f);
    ASSERT_TRUE(peaks[1] > 0.1f);
    return true;
}

TEST(DSP_Mixer_SoloHandling) {
    Mixer mixer(48000);
    auto& ch1 = mixer.add_channel("loud");
    auto& ch2 = mixer.add_channel("quiet");

    ch1.set_volume_db(0.0f);
    ch2.set_volume_db(0.0f);
    ch2.set_solo(true);

    ASSERT_TRUE(mixer.has_solo());

    auto buf_loud = AudioBuffer::create(2, 4096, 48000);
    buf_loud->fill_sine(0, 440.0f, 0.9f);
    buf_loud->fill_sine(1, 440.0f, 0.9f);

    auto buf_quiet = AudioBuffer::create(2, 4096, 48000);
    buf_quiet->fill_sine(0, 1000.0f, 0.2f);
    buf_quiet->fill_sine(1, 1000.0f, 0.2f);

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> inputs;
    inputs["loud"] = buf_loud;
    inputs["quiet"] = buf_quiet;

    auto result = mixer.mix(inputs);
    ASSERT_TRUE(result.ok());

    auto& output = result.value();
    // Only the soloed "quiet" channel should be heard
    // Peak should be modest (from 0.2 amplitude), not large (from 0.9)
    auto peaks = output->peak_levels();
    ASSERT_TRUE(peaks[0] < 0.5f);
    return true;
}

TEST(DSP_Mixer_MasterOutput) {
    Mixer mixer(48000);
    auto& ch = mixer.add_channel("input");
    ch.set_volume_db(0.0f);

    // Set master volume to -6 dB
    mixer.master().set_volume_db(-6.0f);

    auto buf = AudioBuffer::create(2, 4096, 48000);
    buf->fill_sine(0, 440.0f, 0.8f);
    buf->fill_sine(1, 440.0f, 0.8f);

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> inputs;
    inputs["input"] = buf;

    auto result = mixer.mix(inputs);
    ASSERT_TRUE(result.ok());

    auto& output = result.value();
    auto peaks = output->peak_levels();
    // Master at -6 dB should attenuate the output
    // Input peak ~0.8, channel pan law ~0.707, master -6dB ~0.5, master pan ~0.707
    // Rough upper bound: 0.8 * 0.707 * 0.5 * 0.707 ~ 0.2
    ASSERT_TRUE(peaks[0] < 0.5f);
    ASSERT_TRUE(peaks[0] > 0.05f);
    return true;
}

TEST(DSP_Mixer_EmptyInputs) {
    Mixer mixer(48000);
    mixer.add_channel("ch1");

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> inputs;
    auto result = mixer.mix(inputs);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(DSP_Mixer_MutedChannelSilent) {
    Mixer mixer(48000);
    auto& ch = mixer.add_channel("muted_ch");
    ch.set_muted(true);

    auto buf = AudioBuffer::create(2, 4096, 48000);
    buf->fill_sine(0, 440.0f, 0.9f);
    buf->fill_sine(1, 440.0f, 0.9f);

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> inputs;
    inputs["muted_ch"] = buf;

    auto result = mixer.mix(inputs);
    ASSERT_TRUE(result.ok());

    auto& output = result.value();
    // Muted channel contributes nothing; master processes silence
    auto peaks = output->peak_levels();
    ASSERT_NEAR(peaks[0], 0.0f, 1e-6f);
    ASSERT_NEAR(peaks[1], 0.0f, 1e-6f);
    return true;
}
