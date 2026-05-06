// tests/test_audio_deep.cpp - Deep tests for audio routing and loudness modules
#include "test_framework.h"
#include "hola/audio/routing.h"
#include "hola/audio/loudness.h"
#include "hola/dsp/audio_buffer.h"

#include <cmath>
#include <memory>

using namespace hola;
using namespace hola::dsp;

// ===========================================================================
// AudioRoutingBus tests
// ===========================================================================

TEST(AudioRoutingBus_Create) {
    AudioRoutingBus bus("Reverb", 2);
    ASSERT_EQ(bus.name(), "Reverb");
    ASSERT_EQ(bus.channels(), 2);
    ASSERT_NEAR(bus.volume(), 1.0f, 1e-6f);
    ASSERT_NEAR(bus.pan(), 0.0f, 1e-6f);
    ASSERT_TRUE(!bus.is_muted());
    ASSERT_TRUE(!bus.is_solo());
    return true;
}

TEST(AudioRoutingBus_VolumeAndPan) {
    AudioRoutingBus bus("FX", 2);
    bus.set_volume(0.5f);
    bus.set_pan(-0.3f);
    ASSERT_NEAR(bus.volume(), 0.5f, 1e-6f);
    ASSERT_NEAR(bus.pan(), -0.3f, 1e-6f);
    return true;
}

TEST(AudioRoutingBus_MuteAndSolo) {
    AudioRoutingBus bus("Dialog", 2);
    bus.set_muted(true);
    ASSERT_TRUE(bus.is_muted());
    bus.set_solo(true);
    ASSERT_TRUE(bus.is_solo());
    return true;
}

TEST(AudioRoutingBus_MixIn_Basic) {
    AudioRoutingBus bus("Test", 2);
    auto src = AudioBuffer::create(2, 256, 48000);
    ASSERT_TRUE(src != nullptr);

    // Fill with a known value
    for (i32 f = 0; f < 256; ++f) {
        src->set_sample(0, f, 0.5f);
        src->set_sample(1, f, -0.25f);
    }

    auto result = bus.mix_in(*src, 1.0f);
    ASSERT_TRUE(result.ok());

    auto buf = bus.get_buffer();
    ASSERT_TRUE(buf != nullptr);
    ASSERT_EQ(buf->channels(), 2);
    ASSERT_EQ(buf->sample_count(), 256);
    return true;
}

TEST(AudioRoutingBus_MixIn_Gain) {
    AudioRoutingBus bus("Test", 1);
    auto src = AudioBuffer::create(1, 100, 48000);
    for (i32 f = 0; f < 100; ++f) {
        src->set_sample(0, f, 1.0f);
    }

    auto result = bus.mix_in(*src, 0.5f);
    ASSERT_TRUE(result.ok());

    // With gain=0.5 and volume=1.0, each sample should be 0.5
    auto buf = bus.get_buffer();
    ASSERT_TRUE(buf != nullptr);
    ASSERT_NEAR(buf->sample(0, 50), 0.5f, 1e-4f);
    return true;
}

TEST(AudioRoutingBus_MixIn_Muted) {
    AudioRoutingBus bus("Test", 1);
    bus.set_muted(true);

    auto src = AudioBuffer::create(1, 100, 48000);
    for (i32 f = 0; f < 100; ++f) {
        src->set_sample(0, f, 1.0f);
    }

    auto result = bus.mix_in(*src, 1.0f);
    ASSERT_TRUE(result.ok());

    // Muted bus should produce silence
    auto buf = bus.get_buffer();
    ASSERT_TRUE(buf != nullptr);
    ASSERT_NEAR(buf->sample(0, 50), 0.0f, 1e-6f);
    return true;
}

TEST(AudioRoutingBus_PeakAndRms) {
    AudioRoutingBus bus("Test", 1);
    auto src = AudioBuffer::create(1, 1000, 48000);
    for (i32 f = 0; f < 1000; ++f) {
        src->set_sample(0, f, 0.8f);
    }

    bus.mix_in(*src, 1.0f);
    ASSERT_NEAR(bus.peak_level(0), 0.8f, 1e-4f);
    ASSERT_NEAR(bus.rms_level(0), 0.8f, 1e-4f);
    return true;
}

TEST(AudioRoutingBus_Clear) {
    AudioRoutingBus bus("Test", 1);
    auto src = AudioBuffer::create(1, 100, 48000);
    for (i32 f = 0; f < 100; ++f) {
        src->set_sample(0, f, 0.5f);
    }
    bus.mix_in(*src, 1.0f);
    ASSERT_TRUE(bus.peak_level(0) > 0.0f);

    bus.clear();
    ASSERT_NEAR(bus.peak_level(0), 0.0f, 1e-6f);
    return true;
}

// ===========================================================================
// AudioRouter tests
// ===========================================================================

TEST(AudioRouter_MasterBusExists) {
    AudioRouter router;
    ASSERT_EQ(router.master().name(), "Master");
    ASSERT_TRUE(router.buses().size() >= 1);
    return true;
}

TEST(AudioRouter_AddBus) {
    AudioRouter router;
    auto& fx = router.add_bus("FX Send", 2);
    ASSERT_EQ(fx.name(), "FX Send");
    ASSERT_EQ(fx.channels(), 2);
    // Master + FX Send
    ASSERT_EQ(router.buses().size(), 2u);
    return true;
}

TEST(AudioRouter_FindBus) {
    AudioRouter router;
    router.add_bus("Reverb");
    router.add_bus("Delay");

    auto* rev = router.find_bus("Reverb");
    ASSERT_TRUE(rev != nullptr);
    ASSERT_EQ(rev->name(), "Reverb");

    auto* missing = router.find_bus("Nonexistent");
    ASSERT_TRUE(missing == nullptr);
    return true;
}

TEST(AudioRouter_AddAndRemoveRoute) {
    AudioRouter router;
    router.add_bus("FX");

    router.add_route({"Track1", "FX", 0.8f, false});
    router.add_route({"Track2", "FX", 0.5f, true});
    ASSERT_EQ(router.routes().size(), 2u);

    router.remove_route("Track1", "FX");
    ASSERT_EQ(router.routes().size(), 1u);
    ASSERT_EQ(router.routes()[0].source, "Track2");
    return true;
}

TEST(AudioRouter_ProcessRoutesToCorrectBus) {
    AudioRouter router;
    auto& fx_bus = router.add_bus("FX", 1);

    // Route Track1 to FX bus
    router.add_route({"Track1", "FX", 1.0f, false});

    // Create source buffer
    auto src = AudioBuffer::create(1, 480, 48000);
    for (i32 f = 0; f < 480; ++f) {
        src->set_sample(0, f, 0.6f);
    }

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> sources;
    sources["Track1"] = src;

    auto result = router.process(sources);
    ASSERT_TRUE(result.ok());

    // FX bus should have received the signal
    ASSERT_TRUE(fx_bus.get_buffer() != nullptr);
    ASSERT_TRUE(fx_bus.peak_level(0) > 0.0f);
    return true;
}

TEST(AudioRouter_MasterReceivesUnrouted) {
    AudioRouter router;

    // No explicit routes - Track1 should go to master automatically
    auto src = AudioBuffer::create(2, 480, 48000);
    for (i32 f = 0; f < 480; ++f) {
        src->set_sample(0, f, 0.4f);
        src->set_sample(1, f, 0.4f);
    }

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> sources;
    sources["Track1"] = src;

    auto result = router.process(sources);
    ASSERT_TRUE(result.ok());

    // Master should have the signal
    auto master_buf = router.master().get_buffer();
    ASSERT_TRUE(master_buf != nullptr);
    ASSERT_TRUE(router.master().peak_level(0) > 0.0f);
    return true;
}

TEST(AudioRouter_ClearAll) {
    AudioRouter router;
    router.add_bus("FX", 1);

    auto src = AudioBuffer::create(1, 100, 48000);
    for (i32 f = 0; f < 100; ++f) {
        src->set_sample(0, f, 0.5f);
    }

    std::unordered_map<std::string, std::shared_ptr<AudioBuffer>> sources;
    sources["T"] = src;
    router.process(sources);

    router.clear_all();
    ASSERT_NEAR(router.master().peak_level(0), 0.0f, 1e-6f);
    return true;
}

// ===========================================================================
// LoudnessMeter tests
// ===========================================================================

TEST(LoudnessMeter_SilenceIsNeg70) {
    LoudnessMeter meter(48000, 2);

    // Feed silence
    auto buf = AudioBuffer::create(2, 48000, 48000); // 1 second of silence
    buf->clear();
    meter.process(*buf);

    auto r = meter.result();
    ASSERT_TRUE(r.momentary_lufs <= -69.0);
    ASSERT_TRUE(r.integrated_lufs <= -69.0);
    ASSERT_TRUE(r.true_peak_dbtp <= -69.0);
    return true;
}

TEST(LoudnessMeter_SineHasReasonableLUFS) {
    LoudnessMeter meter(48000, 2);

    // Generate 1kHz sine at 0dBFS for 2 seconds (5 blocks of 400ms)
    const i32 duration_samples = 48000 * 2;
    auto buf = AudioBuffer::create(2, duration_samples, 48000);
    const f64 freq = 1000.0;
    const f64 sr = 48000.0;
    for (i32 f = 0; f < duration_samples; ++f) {
        f32 s = static_cast<f32>(std::sin(2.0 * 3.14159265358979323846 * freq * f / sr));
        buf->set_sample(0, f, s);
        buf->set_sample(1, f, s);
    }

    meter.process(*buf);
    auto r = meter.result();

    // A full-scale 1kHz sine in stereo should measure around -3.01 LUFS
    // (due to K-weighting which boosts high frequencies slightly).
    // We allow a generous range since our K-weight coefficients and block
    // boundaries may shift the value.
    ASSERT_TRUE(r.momentary_lufs > -10.0);
    ASSERT_TRUE(r.momentary_lufs < 5.0);
    ASSERT_TRUE(r.integrated_lufs > -10.0);
    return true;
}

TEST(LoudnessMeter_TruePeakDetection) {
    LoudnessMeter meter(48000, 1);

    auto buf = AudioBuffer::create(1, 4800, 48000);
    for (i32 f = 0; f < 4800; ++f) {
        f32 s = static_cast<f32>(std::sin(2.0 * 3.14159265358979323846 * 1000.0 * f / 48000.0));
        buf->set_sample(0, f, s);
    }

    meter.process(*buf);
    auto r = meter.result();

    // True peak of a 0dBFS sine should be near 0 dBTP
    ASSERT_TRUE(r.true_peak_dbtp > -1.0);
    ASSERT_TRUE(r.true_peak_dbtp < 1.0);
    return true;
}

TEST(LoudnessMeter_ProcessMultipleBlocks) {
    LoudnessMeter meter(48000, 2);

    // Feed multiple small buffers
    const i32 chunk = 4800; // 100ms chunks
    auto buf = AudioBuffer::create(2, chunk, 48000);
    for (i32 f = 0; f < chunk; ++f) {
        f32 s = 0.5f * static_cast<f32>(std::sin(2.0 * 3.14159265358979323846 * 440.0 * f / 48000.0));
        buf->set_sample(0, f, s);
        buf->set_sample(1, f, s);
    }

    // Feed 10 chunks = 1 second = 2.5 blocks of 400ms
    for (i32 i = 0; i < 10; ++i) {
        meter.process(*buf);
    }

    auto r = meter.result();
    // Should have measured something meaningful
    ASSERT_TRUE(r.momentary_lufs > -70.0);
    ASSERT_TRUE(r.integrated_lufs > -70.0);
    return true;
}

TEST(LoudnessMeter_Reset) {
    LoudnessMeter meter(48000, 2);

    auto buf = AudioBuffer::create(2, 48000, 48000);
    for (i32 f = 0; f < 48000; ++f) {
        buf->set_sample(0, f, 0.5f);
        buf->set_sample(1, f, 0.5f);
    }
    meter.process(*buf);

    meter.reset();
    auto r = meter.result();
    ASSERT_TRUE(r.momentary_lufs <= -69.0);
    ASSERT_TRUE(r.true_peak_dbtp <= -69.0);
    ASSERT_TRUE(meter.momentary_history().empty());
    return true;
}

TEST(LoudnessMeter_MomentaryHistoryGrows) {
    LoudnessMeter meter(48000, 2);

    // Each 400ms block = 19200 samples at 48kHz
    // Feed 2 seconds = 5 blocks
    auto buf = AudioBuffer::create(2, 19200, 48000);
    for (i32 f = 0; f < 19200; ++f) {
        f32 s = 0.3f * static_cast<f32>(std::sin(2.0 * 3.14159265358979323846 * 1000.0 * f / 48000.0));
        buf->set_sample(0, f, s);
        buf->set_sample(1, f, s);
    }

    ASSERT_TRUE(meter.momentary_history().empty());

    // Feed exactly one block worth
    meter.process(*buf);
    size_t after_one = meter.momentary_history().size();
    ASSERT_TRUE(after_one >= 1);

    // Feed more blocks
    meter.process(*buf);
    meter.process(*buf);
    size_t after_three = meter.momentary_history().size();
    ASSERT_TRUE(after_three > after_one);
    return true;
}
