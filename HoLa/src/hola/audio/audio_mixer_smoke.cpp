#include "hola/audio/audio_mixer.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace hola;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_near(f32 actual, f32 expected, f32 epsilon, const std::string& message) {
    if (std::fabs(actual - expected) > epsilon) {
        fail(message + " actual=" + std::to_string(actual) +
             " expected=" + std::to_string(expected));
    }
}

f32 average_abs_interleaved_channel(const std::vector<f32>& samples,
                                    i32 num_channels,
                                    i32 channel,
                                    size_t begin_frame,
                                    size_t end_frame) {
    if (num_channels <= 0 || channel < 0 || channel >= num_channels || begin_frame >= end_frame) {
        return 0.0f;
    }

    const size_t total_frames = samples.size() / static_cast<size_t>(num_channels);
    if (begin_frame >= total_frames) {
        return 0.0f;
    }

    end_frame = std::min(end_frame, total_frames);
    f32 sum = 0.0f;
    for (size_t frame = begin_frame; frame < end_frame; ++frame) {
        sum += std::fabs(samples[frame * static_cast<size_t>(num_channels) +
                                 static_cast<size_t>(channel)]);
    }
    return sum / static_cast<f32>(end_frame - begin_frame);
}

void assert_parametric_eq_band_processes_audio() {
    constexpr i32 kSampleRate = 48000;
    constexpr i32 kNumChannels = 2;
    constexpr i32 kFrames = 960;
    constexpr f32 kPi = 3.14159265358979323846f;
    constexpr f32 kToneHz = 1000.0f;

    std::vector<f32> source(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        source[static_cast<size_t>(frame) * kNumChannels] =
            0.1f * std::sin(2.0f * kPi * kToneHz * static_cast<f32>(frame) /
                            static_cast<f32>(kSampleRate));
    }

    ParametricEQ eq;
    eq.reset();
    eq.set_num_bands(1);
    eq.set_band_frequency(0, kToneHz);
    eq.set_band_q(0, 4.0f);
    eq.set_band_gain_db(0, 0.0f);

    std::vector<f32> flat = source;
    eq.process(flat.data(), static_cast<i32>(flat.size()), kNumChannels, kSampleRate);
    for (size_t index = 0; index < flat.size(); ++index) {
        require_near(flat[index], source[index], 1e-5f,
                     "0 dB parametric EQ band should remain transparent");
    }

    eq.reset();
    eq.set_band_gain_db(0, 12.0f);
    std::vector<f32> boosted = source;
    eq.process(boosted.data(), static_cast<i32>(boosted.size()), kNumChannels, kSampleRate);

    const f32 dry_left = average_abs_interleaved_channel(source, kNumChannels, 0, 480, kFrames);
    const f32 boosted_left = average_abs_interleaved_channel(boosted, kNumChannels, 0, 480, kFrames);
    const f32 boosted_right = average_abs_interleaved_channel(boosted, kNumChannels, 1, 480, kFrames);

    require(boosted_left > dry_left * 2.0f,
            "positive parametric EQ gain should boost energy near the configured band frequency");
    require(boosted_right < 1e-6f,
            "parametric EQ should keep channel state independent and not leak into silent channels");

    eq.reset();
    eq.set_band_enabled(0, false);
    std::vector<f32> bypassed = source;
    eq.process(bypassed.data(), static_cast<i32>(bypassed.size()), kNumChannels, kSampleRate);
    for (size_t index = 0; index < bypassed.size(); ++index) {
        require_near(bypassed[index], source[index], 1e-6f,
                     "disabled parametric EQ band should bypass processing");
    }
}

void assert_basic_mix_with_bus_send() {
    AudioMixer mixer;
    mixer.set_sample_rate(48000);
    mixer.set_output_layout(ChannelLayout::Stereo);

    i32 change_count = 0;
    mixer.mixer_changed.connect([&change_count]() { ++change_count; });

    MixerChannel* channel = mixer.add_channel("Lead");
    AudioBus* bus = mixer.add_bus("FX");
    require(channel != nullptr, "channel should be created");
    require(bus != nullptr, "bus should be created");
    require(change_count == 2, "mixer_changed should fire for add_channel/add_bus");

    auto compressor = std::make_unique<Compressor>();
    compressor->set_threshold_db(-30.0f);
    compressor->set_ratio(6.0f);
    channel->add_effect(std::move(compressor));
    channel->add_send({0, 0.0f, true});

    std::vector<f32> input(8, 0.25f);
    std::vector<f32*> inputs{input.data()};
    std::vector<f32> output(static_cast<size_t>(input.size()) * 2, 0.0f);

    mixer.process(inputs, output.data(), static_cast<i32>(input.size()));

    for (size_t frame = 0; frame < input.size(); ++frame) {
        require_near(output[frame * 2], 0.5f, 0.01f, "left channel should include dry + send return");
        require_near(output[frame * 2 + 1], 0.5f, 0.01f, "right channel should include dry + send return");
    }

    require(channel->effects().size() == 1, "channel effect insertion failed");
    require(channel->meter().peak_l > -14.0f && channel->meter().peak_l < -10.0f,
            "channel meter peak should reflect source level");
    require(bus->meter().peak_l > -14.0f && bus->meter().peak_l < -10.0f,
            "bus meter peak should reflect send level");
    require(!mixer.master().meter().clipping, "master should not clip for 0.5 peak output");
}

void assert_solo_and_pan_routing() {
    AudioMixer mixer;
    mixer.set_sample_rate(48000);
    mixer.set_output_layout(ChannelLayout::Stereo);

    MixerChannel* left = mixer.add_channel("Left");
    MixerChannel* right = mixer.add_channel("Right");
    require(left != nullptr && right != nullptr, "stereo test channels should be created");

    left->set_pan(-1.0f);
    right->set_pan(1.0f);
    right->set_solo(true);

    std::vector<f32> left_input(4, 0.8f);
    std::vector<f32> right_input(4, 0.5f);
    std::vector<f32*> inputs{left_input.data(), right_input.data()};
    std::vector<f32> output(static_cast<size_t>(left_input.size()) * 2, 0.0f);

    mixer.process(inputs, output.data(), static_cast<i32>(left_input.size()));

    for (size_t frame = 0; frame < left_input.size(); ++frame) {
        require_near(output[frame * 2], 0.0f, 0.001f, "soloed right channel should mute left output");
        require_near(output[frame * 2 + 1], 0.5f, 0.01f, "soloed right channel should feed right output");
    }

    mixer.clear_all_solo();
    mixer.process(inputs, output.data(), static_cast<i32>(left_input.size()));

    for (size_t frame = 0; frame < left_input.size(); ++frame) {
        require_near(output[frame * 2], 0.8f, 0.01f, "left-panned channel should return to left output");
        require_near(output[frame * 2 + 1], 0.5f, 0.01f, "right-panned channel should remain on right output");
    }
}

} // namespace

int main() {
    try {
        assert_parametric_eq_band_processes_audio();
        assert_basic_mix_with_bus_send();
        assert_solo_and_pan_routing();
        std::cout << "audio_mixer_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
