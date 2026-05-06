// tests/test_audio.cpp - audio module unit tests
#include "test_framework.h"
#include "hola/audio/audio_mixer.h"
#include "hola/audio/audio_advanced.h"

#include <vector>

using namespace hola;

// ---------------------------------------------------------------------------
// audio_mixer.h tests
// ---------------------------------------------------------------------------

TEST(AudioMixer_AddChannel_ReturnsNonNull) {
    AudioMixer mixer;
    MixerChannel* ch = mixer.add_channel("Track 1");
    ASSERT_TRUE(ch != nullptr);
    ASSERT_EQ(mixer.channel_count(), 1);
    return true;
}

TEST(MixerChannel_VolumeAndPan) {
    MixerChannel ch("Voice");
    ch.set_volume(-6.0f);
    ch.set_pan(0.75f);
    ASSERT_NEAR(ch.volume(), -6.0f, 1e-6f);
    ASSERT_NEAR(ch.pan(), 0.75f, 1e-6f);

    // pan should clamp to [-1, 1]
    ch.set_pan(5.0f);
    ASSERT_NEAR(ch.pan(), 1.0f, 1e-6f);
    ch.set_pan(-5.0f);
    ASSERT_NEAR(ch.pan(), -1.0f, 1e-6f);
    return true;
}

TEST(AudioMixer_HasSolo_DefaultFalse) {
    AudioMixer mixer;
    mixer.add_channel("A");
    mixer.add_channel("B");
    ASSERT_TRUE(!mixer.has_solo());
    return true;
}

TEST(AudioMixer_ProcessStereoReplicatesMonoTrack) {
    AudioMixer mixer;
    mixer.set_output_layout(ChannelLayout::Stereo);
    MixerChannel* ch = mixer.add_channel("Track 1");
    ASSERT_TRUE(ch != nullptr);

    std::vector<f32> input = {0.25f, -0.5f, 0.75f};
    std::vector<f32> output(6, 0.0f);
    mixer.process({input.data()}, output.data(), 3);

    ASSERT_NEAR(output[0], 0.25f, 1e-6f);
    ASSERT_NEAR(output[1], 0.25f, 1e-6f);
    ASSERT_NEAR(output[2], -0.5f, 1e-6f);
    ASSERT_NEAR(output[3], -0.5f, 1e-6f);
    ASSERT_NEAR(output[4], 0.75f, 1e-6f);
    ASSERT_NEAR(output[5], 0.75f, 1e-6f);
    ASSERT_TRUE(ch->meter().peak_l > -20.0f);
    return true;
}

TEST(AudioMixer_ProcessAppliesSoloSelection) {
    AudioMixer mixer;
    mixer.set_output_layout(ChannelLayout::Stereo);
    MixerChannel* a = mixer.add_channel("A");
    MixerChannel* b = mixer.add_channel("B");
    ASSERT_TRUE(a != nullptr);
    ASSERT_TRUE(b != nullptr);

    b->set_solo(true);
    std::vector<f32> input_a = {0.2f, 0.2f};
    std::vector<f32> input_b = {-0.4f, 0.1f};
    std::vector<f32> output(4, 0.0f);
    mixer.process({input_a.data(), input_b.data()}, output.data(), 2);

    ASSERT_NEAR(output[0], -0.4f, 1e-6f);
    ASSERT_NEAR(output[1], -0.4f, 1e-6f);
    ASSERT_NEAR(output[2], 0.1f, 1e-6f);
    ASSERT_NEAR(output[3], 0.1f, 1e-6f);
    ASSERT_TRUE(a->meter().peak_l <= -99.0f);
    ASSERT_TRUE(b->meter().peak_l > -20.0f);
    return true;
}

TEST(AudioMixer_ProcessIncludesBusSends) {
    AudioMixer mixer;
    mixer.set_output_layout(ChannelLayout::Stereo);
    MixerChannel* ch = mixer.add_channel("Track 1");
    AudioBus* bus = mixer.add_bus("FX");
    ASSERT_TRUE(ch != nullptr);
    ASSERT_TRUE(bus != nullptr);

    MixerChannel::Send send;
    send.bus_index = 0;
    send.level_db = 0.0f;
    ch->add_send(send);

    std::vector<f32> input = {0.25f, -0.5f};
    std::vector<f32> output(4, 0.0f);
    mixer.process({input.data()}, output.data(), 2);

    ASSERT_NEAR(output[0], 0.5f, 1e-6f);
    ASSERT_NEAR(output[1], 0.5f, 1e-6f);
    ASSERT_NEAR(output[2], -1.0f, 1e-6f);
    ASSERT_NEAR(output[3], -1.0f, 1e-6f);
    ASSERT_TRUE(bus->meter().peak_l > -12.5f);
    return true;
}

// ---------------------------------------------------------------------------
// audio_advanced.h tests
// ---------------------------------------------------------------------------

TEST(FFT_ConstructSize1024) {
    FFT fft(1024);
    ASSERT_EQ(fft.size(), 1024);
    return true;
}

TEST(FFT_BinToFreq_Bin0) {
    FFT fft(1024);
    f64 freq = fft.bin_to_freq(0, 44100);
    ASSERT_NEAR(freq, 0.0, 1e-9);
    return true;
}

TEST(SpectralAnalyzer_SetFFTSize) {
    SpectralAnalyzer sa;
    sa.set_fft_size(4096);
    ASSERT_EQ(sa.fft_size(), 4096);
    return true;
}

TEST(LoudnessAnalyzer_ResetInitialState) {
    LoudnessAnalyzer la;
    la.reset();
    // After reset, integrated loudness should be at the floor value
    ASSERT_TRUE(la.integrated_lufs() <= -99.0);
    ASSERT_TRUE(la.momentary_lufs() <= -99.0);
    ASSERT_TRUE(la.short_term_lufs() <= -99.0);
    return true;
}
