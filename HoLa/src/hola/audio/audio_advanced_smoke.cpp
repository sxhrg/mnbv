#include "hola/audio/audio_advanced.h"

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

f32 average_abs(const std::vector<f32>& samples, size_t begin, size_t end) {
    if (begin >= samples.size() || begin >= end) {
        return 0.0f;
    }

    end = std::min(end, samples.size());
    f32 sum = 0.0f;
    for (size_t i = begin; i < end; ++i) {
        sum += std::fabs(samples[i]);
    }

    return sum / static_cast<f32>(end - begin);
}

f32 average_abs_difference(const std::vector<f32>& lhs,
                           const std::vector<f32>& rhs,
                           size_t begin,
                           size_t end) {
    const size_t sample_count = std::min(lhs.size(), rhs.size());
    if (begin >= sample_count || begin >= end) {
        return 0.0f;
    }

    end = std::min(end, sample_count);
    f32 sum = 0.0f;
    for (size_t i = begin; i < end; ++i) {
        sum += std::fabs(lhs[i] - rhs[i]);
    }

    return sum / static_cast<f32>(end - begin);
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

NoiseGate make_gate_with_lookahead(f32 lookahead_ms) {
    NoiseGate gate;
    gate.reset();
    gate.set_threshold_db(-40.0f);
    gate.set_range_db(-80.0f);
    gate.set_attack_ms(10.0f);
    gate.set_release_ms(1.0f);
    gate.set_hold_ms(0.0f);
    gate.set_lookahead_ms(lookahead_ms);
    gate.set_sidechain_hpf(10.0f);
    return gate;
}

void assert_noise_gate_lookahead_delays_and_preopens_gate() {
    constexpr i32 kSampleRate = 1000;
    constexpr i32 kNumChannels = 1;
    std::vector<f32> no_lookahead_input(40, 0.0f);
    std::fill(no_lookahead_input.begin(), no_lookahead_input.begin() + 20, 1.0f);
    std::vector<f32> lookahead_input = no_lookahead_input;

    NoiseGate no_lookahead = make_gate_with_lookahead(0.0f);
    NoiseGate lookahead = make_gate_with_lookahead(10.0f);

    no_lookahead.process(no_lookahead_input.data(),
                         static_cast<i32>(no_lookahead_input.size()),
                         kNumChannels,
                         kSampleRate);
    lookahead.process(lookahead_input.data(),
                      static_cast<i32>(lookahead_input.size()),
                      kNumChannels,
                      kSampleRate);

    for (i32 i = 0; i < 10; ++i) {
        require_near(lookahead_input[static_cast<size_t>(i)],
                     0.0f,
                     1e-6f,
                     "lookahead should delay the burst onset");
    }

    require(no_lookahead_input.front() > 0.05f && no_lookahead_input.front() < 0.2f,
            "non-lookahead gate should only partially open on the first burst sample");
    require(lookahead_input[10] > 0.6f,
            "lookahead gate should pre-open enough before the delayed burst arrives");
    require(lookahead_input[10] > no_lookahead_input.front() + 0.4f,
            "lookahead should produce a substantially stronger delayed onset than immediate gating");
}

void assert_noise_gate_detects_later_channel_sidechain() {
    constexpr i32 kSampleRate = 1000;
    constexpr i32 kNumChannels = 3;
    constexpr i32 kFrames = 40;

    std::vector<f32> mono_input(static_cast<size_t>(kFrames), 0.0f);
    std::fill(mono_input.begin(), mono_input.begin() + 20, 1.0f);

    std::vector<f32> multichannel_input(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < 20; ++frame) {
        multichannel_input[static_cast<size_t>(frame) * kNumChannels + 2] = 1.0f;
    }

    NoiseGate mono_gate = make_gate_with_lookahead(0.0f);
    NoiseGate multichannel_gate = make_gate_with_lookahead(0.0f);

    mono_gate.process(mono_input.data(),
                      static_cast<i32>(mono_input.size()),
                      1,
                      kSampleRate);
    multichannel_gate.process(multichannel_input.data(),
                              static_cast<i32>(multichannel_input.size()),
                              kNumChannels,
                              kSampleRate);

    const f32 mono_burst = average_abs(mono_input, 0, 20);
    const f32 later_channel_burst =
        average_abs_interleaved_channel(multichannel_input, kNumChannels, 2, 0, 20);
    const f32 quiet_left =
        average_abs_interleaved_channel(multichannel_input, kNumChannels, 0, 0, 20);
    const f32 quiet_mid =
        average_abs_interleaved_channel(multichannel_input, kNumChannels, 1, 0, 20);

    require(later_channel_burst > 0.2f,
            "noise gate should open when only a later channel crosses the sidechain threshold");
    require(std::fabs(later_channel_burst - mono_burst) < 0.02f,
            "later-channel sidechain detection should match equivalent mono gating");
    require(quiet_left < 1e-6f && quiet_mid < 1e-6f,
            "noise gate should not inject energy into silent side channels");
}

void assert_time_stretcher_applies_ratio_to_output_spacing() {
    TimeStretcher stretcher;
    stretcher.set_ratio(2.0);
    stretcher.set_grain_size(8);
    stretcher.set_overlap_ratio(0.5f);

    std::vector<f32> input(24, 1.0f);
    std::vector<f32> output;
    stretcher.process(input.data(),
                      static_cast<i32>(input.size()),
                      output,
                      1);

    require(output.size() == 48,
            "time stretcher should scale output length by the configured ratio");
    require(average_abs(output, 28, 40) > 0.2f,
            "stretched output should continue carrying audio well into the expanded tail");
    require_near(average_abs(output, 40, output.size()),
                 0.0f,
                 1e-4f,
                 "expanded tail beyond the final grain should still decay to silence");
}

void assert_time_stretcher_preserves_stereo_separation() {
    constexpr i32 kNumChannels = 2;

    TimeStretcher stretcher;
    stretcher.set_ratio(2.0);
    stretcher.set_grain_size(8);
    stretcher.set_overlap_ratio(0.5f);

    std::vector<f32> input(24 * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < 24; ++frame) {
        input[frame * kNumChannels] = 1.0f;
        input[frame * kNumChannels + 1] = 0.25f;
    }

    std::vector<f32> output;
    stretcher.process(input.data(), 24, output, kNumChannels);

    require(output.size() == 48 * kNumChannels,
            "stereo time stretcher output should keep the requested frame expansion");

    const f32 left_tail = average_abs_interleaved_channel(output, kNumChannels, 0, 28, 40);
    const f32 right_tail = average_abs_interleaved_channel(output, kNumChannels, 1, 28, 40);

    require(left_tail > 0.2f,
            "left channel should still carry stretched audio in the expanded tail");
    require(right_tail > 0.05f,
            "right channel should keep its own stretched audio in the expanded tail");
    require(right_tail < left_tail * 0.5f,
            "stereo time stretcher should not collapse the louder channel into the quieter one");
}

void assert_granular_processors_normalize_invalid_window_parameters() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kFrames = 16;
    constexpr i32 kNumChannels = 2;

    std::vector<f32> mono_input(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        mono_input[static_cast<size_t>(frame)] =
            (frame % 3 == 0) ? 1.0f : ((frame % 3 == 1) ? -0.5f : 0.25f);
    }

    TimeStretcher normalized_stretcher;
    normalized_stretcher.set_ratio(2.0);
    normalized_stretcher.set_grain_size(1);
    normalized_stretcher.set_overlap_ratio(1.0f);

    require(normalized_stretcher.grain_size() == 4,
            "time stretcher should clamp undersized grain requests to a safe minimum");
    require(normalized_stretcher.overlap_ratio() < 1.0f,
            "time stretcher should clamp overlap_ratio below the zero-hop boundary");

    TimeStretcher explicit_stretcher;
    explicit_stretcher.set_ratio(2.0);
    explicit_stretcher.set_grain_size(normalized_stretcher.grain_size());
    explicit_stretcher.set_overlap_ratio(normalized_stretcher.overlap_ratio());

    std::vector<f32> normalized_stretch_output;
    std::vector<f32> explicit_stretch_output;
    normalized_stretcher.process(mono_input.data(),
                                 static_cast<i32>(mono_input.size()),
                                 normalized_stretch_output,
                                 1);
    explicit_stretcher.process(mono_input.data(),
                               static_cast<i32>(mono_input.size()),
                               explicit_stretch_output,
                               1);

    require(normalized_stretch_output.size() == explicit_stretch_output.size(),
            "time stretcher normalized invalid controls should match the explicit safe configuration");
    for (size_t index = 0; index < normalized_stretch_output.size(); ++index) {
        require_near(normalized_stretch_output[index],
                     explicit_stretch_output[index],
                     1e-6f,
                     "time stretcher should normalize invalid overlap controls before processing");
    }
    require(average_abs(normalized_stretch_output, 0, normalized_stretch_output.size()) > 0.05f,
            "time stretcher normalized invalid controls should still emit audible output");

    std::vector<f32> stereo_input(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        stereo_input[static_cast<size_t>(frame) * kNumChannels] = 1.0f;
        stereo_input[static_cast<size_t>(frame) * kNumChannels + 1] = 0.25f;
    }

    PitchShifter normalized_shifter;
    normalized_shifter.reset();
    normalized_shifter.set_semitones(7.0f);
    normalized_shifter.set_grain_size(1);
    normalized_shifter.set_overlap_ratio(1.0f);

    require(normalized_shifter.grain_size() == 4,
            "pitch shifter should clamp undersized grain requests to a safe minimum");
    require(normalized_shifter.overlap_ratio() < 1.0f,
            "pitch shifter should clamp overlap_ratio below the zero-hop boundary");

    PitchShifter explicit_shifter;
    explicit_shifter.reset();
    explicit_shifter.set_semitones(7.0f);
    explicit_shifter.set_grain_size(normalized_shifter.grain_size());
    explicit_shifter.set_overlap_ratio(normalized_shifter.overlap_ratio());

    std::vector<f32> normalized_pitch_output = stereo_input;
    std::vector<f32> explicit_pitch_output = stereo_input;
    normalized_shifter.process(normalized_pitch_output.data(),
                               static_cast<i32>(normalized_pitch_output.size()),
                               kNumChannels,
                               kSampleRate);
    explicit_shifter.process(explicit_pitch_output.data(),
                             static_cast<i32>(explicit_pitch_output.size()),
                             kNumChannels,
                             kSampleRate);

    for (size_t index = 0; index < normalized_pitch_output.size(); ++index) {
        require_near(normalized_pitch_output[index],
                     explicit_pitch_output[index],
                     1e-6f,
                     "pitch shifter should normalize invalid overlap controls before processing");
    }
    require(average_abs_interleaved_channel(normalized_pitch_output, kNumChannels, 0, 0, kFrames) > 0.05f,
            "pitch shifter normalized invalid controls should still emit audio");
}

void assert_time_stretcher_normalizes_non_positive_ratio() {
    constexpr i32 kNumChannels = 2;
    constexpr i32 kFrames = 12;

    std::vector<f32> input(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        input[static_cast<size_t>(frame) * kNumChannels] =
            (frame % 2 == 0) ? 1.0f : -0.5f;
        input[static_cast<size_t>(frame) * kNumChannels + 1] =
            (frame % 3 == 0) ? 0.25f : -0.125f;
    }

    TimeStretcher normalized_stretcher;
    normalized_stretcher.set_ratio(0.0);
    normalized_stretcher.set_grain_size(8);
    normalized_stretcher.set_overlap_ratio(0.5f);

    require(normalized_stretcher.ratio() > 0.0,
            "time stretcher should clamp non-positive ratios above zero");

    TimeStretcher explicit_stretcher;
    explicit_stretcher.set_ratio(normalized_stretcher.ratio());
    explicit_stretcher.set_grain_size(8);
    explicit_stretcher.set_overlap_ratio(0.5f);

    std::vector<f32> normalized_output;
    std::vector<f32> explicit_output;
    normalized_stretcher.process(input.data(), kFrames, normalized_output, kNumChannels);
    explicit_stretcher.process(input.data(), kFrames, explicit_output, kNumChannels);

    require(normalized_output.size() == explicit_output.size(),
            "time stretcher normalized non-positive ratios should match the explicit safe ratio");
    require(normalized_output.size() == static_cast<size_t>(kNumChannels),
            "time stretcher should keep a minimal non-empty output for clamped tiny ratios");

    for (size_t index = 0; index < normalized_output.size(); ++index) {
        require_near(normalized_output[index],
                     explicit_output[index],
                     1e-6f,
                     "time stretcher should normalize non-positive ratios before sizing output");
    }
}

void assert_spectral_denoiser_preserves_stereo_separation() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 2;

    SpectralDenoiser denoiser;
    denoiser.reset();
    denoiser.set_fft_size(16);
    denoiser.set_noise_floor_db(-80.0f);

    std::vector<f32> learned_noise(32, 0.0f);
    denoiser.learn_noise_profile(learned_noise.data(),
                                 static_cast<i32>(learned_noise.size()),
                                 kSampleRate);

    std::vector<f32> buffer(32 * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < 32; ++frame) {
        buffer[frame * kNumChannels] = 1.0f;
        buffer[frame * kNumChannels + 1] = 0.25f;
    }

    denoiser.process(buffer.data(), static_cast<i32>(buffer.size()), kNumChannels, kSampleRate);

    const f32 left_processed =
        average_abs_interleaved_channel(buffer, kNumChannels, 0, 0, 20);
    const f32 right_processed =
        average_abs_interleaved_channel(buffer, kNumChannels, 1, 0, 20);

    require(left_processed > 0.1f,
            "spectral denoiser should keep audible energy on the left channel");
    require(right_processed > 0.01f,
            "spectral denoiser should still emit the quieter right channel");
    require(right_processed < left_processed * 0.5f,
            "spectral denoiser should preserve per-channel balance instead of collapsing to mono");
}

void assert_spectral_denoiser_learns_noise_from_later_channels() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 3;
    constexpr i32 kFrames = 32;
    constexpr f32 kPi = 3.14159265358979323846f;

    SpectralDenoiser mono_denoiser;
    mono_denoiser.reset();
    mono_denoiser.set_fft_size(16);
    mono_denoiser.set_noise_floor_db(-80.0f);

    SpectralDenoiser multichannel_denoiser;
    multichannel_denoiser.reset();
    multichannel_denoiser.set_fft_size(16);
    multichannel_denoiser.set_noise_floor_db(-80.0f);

    std::vector<f32> mono_noise(kFrames, 0.0f);
    std::vector<f32> multichannel_noise(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        const f32 noise = (frame % 2 == 0) ? 0.35f : -0.35f;
        mono_noise[static_cast<size_t>(frame)] = noise;
        multichannel_noise[static_cast<size_t>(frame) * kNumChannels + 2] = noise;
    }

    mono_denoiser.learn_noise_profile(mono_noise.data(),
                                      static_cast<i32>(mono_noise.size()),
                                      kSampleRate);
    multichannel_denoiser.learn_noise_profile(multichannel_noise.data(),
                                              static_cast<i32>(multichannel_noise.size()),
                                              kNumChannels,
                                              kSampleRate);

    std::vector<f32> mono_buffer(kFrames, 0.0f);
    std::vector<f32> multichannel_buffer(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        const f32 tone =
            0.6f * std::sin(2.0f * kPi * static_cast<f32>(frame) / 16.0f);
        const f32 sample = tone + mono_noise[static_cast<size_t>(frame)];
        mono_buffer[static_cast<size_t>(frame)] = sample;
        multichannel_buffer[static_cast<size_t>(frame) * kNumChannels + 2] = sample;
    }

    mono_denoiser.process(mono_buffer.data(),
                          static_cast<i32>(mono_buffer.size()),
                          1,
                          kSampleRate);
    multichannel_denoiser.process(multichannel_buffer.data(),
                                  static_cast<i32>(multichannel_buffer.size()),
                                  kNumChannels,
                                  kSampleRate);

    const f32 mono_processed = average_abs(mono_buffer, 0, 20);
    const f32 hot_channel_processed =
        average_abs_interleaved_channel(multichannel_buffer, kNumChannels, 2, 0, 20);
    const f32 quiet_left =
        average_abs_interleaved_channel(multichannel_buffer, kNumChannels, 0, 0, 20);
    const f32 quiet_mid =
        average_abs_interleaved_channel(multichannel_buffer, kNumChannels, 1, 0, 20);

    f32 mean_difference = 0.0f;
    for (i32 frame = 0; frame < 20; ++frame) {
        mean_difference += std::fabs(multichannel_buffer[static_cast<size_t>(frame) * kNumChannels +
                                                         2] -
                                     mono_buffer[static_cast<size_t>(frame)]);
    }
    mean_difference /= 20.0f;

    require(hot_channel_processed > 0.05f,
            "spectral denoiser should keep audible energy on the learned later channel");
    require_near(hot_channel_processed,
                 mono_processed,
                 0.03f,
                 "later-channel learned noise profile should match an equivalent mono reference");
    require(mean_difference < 0.03f,
            "later-channel denoise output should closely track the equivalent mono reference");
    require(quiet_left < 1e-6f && quiet_mid < 1e-6f,
            "spectral denoiser should not inject learned noise into unrelated silent channels");
}

void assert_spectral_denoiser_clears_noise_profile_after_fft_resize() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 1;
    constexpr i32 kFrames = 32;

    SpectralDenoiser denoiser;
    denoiser.reset();
    denoiser.set_fft_size(16);
    denoiser.set_noise_floor_db(-80.0f);

    std::vector<f32> learned_noise(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        learned_noise[static_cast<size_t>(frame)] = (frame % 2 == 0) ? 0.25f : -0.25f;
    }
    denoiser.learn_noise_profile(learned_noise.data(),
                                 static_cast<i32>(learned_noise.size()),
                                 kSampleRate);

    denoiser.set_fft_size(32);

    std::vector<f32> buffer(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        buffer[static_cast<size_t>(frame)] = 0.6f;
    }
    const std::vector<f32> original = buffer;

    denoiser.process(buffer.data(), static_cast<i32>(buffer.size()), kNumChannels, kSampleRate);

    for (i32 frame = 0; frame < kFrames; ++frame) {
        require_near(buffer[static_cast<size_t>(frame)],
                     original[static_cast<size_t>(frame)],
                     1e-6f,
                     "changing FFT size should invalidate old learned noise geometry");
    }
}

void assert_spectral_denoiser_clears_profile_for_undersized_training_input() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 1;
    constexpr i32 kFrames = 32;

    SpectralDenoiser denoiser;
    denoiser.reset();
    denoiser.set_fft_size(16);
    denoiser.set_noise_floor_db(-80.0f);

    std::vector<f32> learned_noise(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        learned_noise[static_cast<size_t>(frame)] = (frame % 2 == 0) ? 0.2f : -0.2f;
    }
    denoiser.learn_noise_profile(learned_noise.data(),
                                 static_cast<i32>(learned_noise.size()),
                                 kSampleRate);

    std::vector<f32> undersized_noise(8, 0.35f);
    denoiser.learn_noise_profile(undersized_noise.data(),
                                 static_cast<i32>(undersized_noise.size()),
                                 kSampleRate);

    std::vector<f32> buffer(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        buffer[static_cast<size_t>(frame)] = (frame % 2 == 0) ? 0.6f : -0.45f;
    }
    const std::vector<f32> original = buffer;

    denoiser.process(buffer.data(), static_cast<i32>(buffer.size()), kNumChannels, kSampleRate);

    for (i32 frame = 0; frame < kFrames; ++frame) {
        require_near(buffer[static_cast<size_t>(frame)],
                     original[static_cast<size_t>(frame)],
                     1e-6f,
                     "undersized noise-profile learning input should clear any stale profile");
    }
}

void assert_spectral_denoiser_clears_profile_for_partial_interleaved_training_input() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 2;
    constexpr i32 kFrames = 32;

    SpectralDenoiser denoiser;
    denoiser.reset();
    denoiser.set_fft_size(16);
    denoiser.set_noise_floor_db(-80.0f);

    std::vector<f32> learned_noise(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        learned_noise[static_cast<size_t>(frame) * kNumChannels] =
            (frame % 2 == 0) ? 0.2f : -0.2f;
        learned_noise[static_cast<size_t>(frame) * kNumChannels + 1] =
            (frame % 3 == 0) ? 0.15f : -0.15f;
    }
    denoiser.learn_noise_profile(learned_noise.data(),
                                 static_cast<i32>(learned_noise.size()),
                                 kNumChannels,
                                 kSampleRate);

    std::vector<f32> malformed_noise(static_cast<size_t>(16) * kNumChannels + 1, 0.0f);
    for (size_t index = 0; index < malformed_noise.size(); ++index) {
        malformed_noise[index] = (index % 2 == 0) ? 0.35f : -0.35f;
    }
    denoiser.learn_noise_profile(malformed_noise.data(),
                                 static_cast<i32>(malformed_noise.size()),
                                 kNumChannels,
                                 kSampleRate);

    std::vector<f32> buffer(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        buffer[static_cast<size_t>(frame) * kNumChannels] =
            (frame % 2 == 0) ? 0.6f : -0.45f;
        buffer[static_cast<size_t>(frame) * kNumChannels + 1] =
            (frame % 4 == 0) ? 0.25f : -0.2f;
    }
    const std::vector<f32> original = buffer;

    denoiser.process(buffer.data(), static_cast<i32>(buffer.size()), kNumChannels, kSampleRate);

    for (size_t index = 0; index < buffer.size(); ++index) {
        require_near(buffer[index],
                     original[index],
                     1e-6f,
                     "partial interleaved training input should clear any stale learned profile");
    }
}

void assert_spectral_denoiser_flushes_block_tail_without_future_audio() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 1;
    constexpr i32 kFrames = 32;
    constexpr i32 kFftSize = 16;
    constexpr i32 kHopSize = kFftSize / 4;
    constexpr i32 kTailPaddingFrames = kFftSize - kHopSize;

    SpectralDenoiser single_block_denoiser;
    single_block_denoiser.reset();
    single_block_denoiser.set_fft_size(kFftSize);
    single_block_denoiser.set_noise_floor_db(-80.0f);

    SpectralDenoiser padded_reference_denoiser;
    padded_reference_denoiser.reset();
    padded_reference_denoiser.set_fft_size(kFftSize);
    padded_reference_denoiser.set_noise_floor_db(-80.0f);

    std::vector<f32> learned_noise(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        learned_noise[static_cast<size_t>(frame)] = (frame % 2 == 0) ? 0.25f : -0.25f;
    }
    single_block_denoiser.learn_noise_profile(learned_noise.data(),
                                              static_cast<i32>(learned_noise.size()),
                                              kSampleRate);
    padded_reference_denoiser.learn_noise_profile(learned_noise.data(),
                                                  static_cast<i32>(learned_noise.size()),
                                                  kSampleRate);

    std::vector<f32> single_block(static_cast<size_t>(kFrames), 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        single_block[static_cast<size_t>(frame)] =
            (frame % 3 == 0) ? 0.8f : ((frame % 3 == 1) ? -0.55f : 0.35f);
    }
    const std::vector<f32> original = single_block;

    std::vector<f32> padded_reference = single_block;
    padded_reference.resize(static_cast<size_t>(kFrames + kTailPaddingFrames), 0.0f);

    single_block_denoiser.process(single_block.data(),
                                  static_cast<i32>(single_block.size()),
                                  kNumChannels,
                                  kSampleRate);
    padded_reference_denoiser.process(padded_reference.data(),
                                      static_cast<i32>(padded_reference.size()),
                                      kNumChannels,
                                      kSampleRate);

    const f32 tail_difference_vs_reference =
        average_abs_difference(single_block, padded_reference, 20, kFrames);
    const f32 tail_difference_vs_original =
        average_abs_difference(single_block, original, 20, kFrames);

    require(tail_difference_vs_reference < 1e-4f,
            "spectral denoiser should flush the current block tail as if zero-padded continuation arrived");
    require(tail_difference_vs_original > 0.02f,
            "spectral denoiser tail regression should observe non-trivial processing in the flushed tail");
}

void assert_spectral_denoiser_streaming_matches_single_call() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 2;
    constexpr i32 kFrames = 48;
    constexpr i32 kLearnFrames = 64;
    constexpr i32 kSplitFrame = 29;
    constexpr f32 kPi = 3.14159265358979323846f;

    SpectralDenoiser single_call_denoiser;
    single_call_denoiser.reset();
    single_call_denoiser.set_fft_size(16);
    single_call_denoiser.set_noise_floor_db(-80.0f);

    SpectralDenoiser streaming_denoiser;
    streaming_denoiser.reset();
    streaming_denoiser.set_fft_size(16);
    streaming_denoiser.set_noise_floor_db(-80.0f);

    std::vector<f32> learned_noise(static_cast<size_t>(kLearnFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kLearnFrames; ++frame) {
        learned_noise[static_cast<size_t>(frame) * kNumChannels] =
            (frame % 2 == 0) ? 0.18f : -0.18f;
        learned_noise[static_cast<size_t>(frame) * kNumChannels + 1] =
            (frame % 3 == 0) ? 0.11f : -0.11f;
    }

    single_call_denoiser.learn_noise_profile(learned_noise.data(),
                                             static_cast<i32>(learned_noise.size()),
                                             kNumChannels,
                                             kSampleRate);
    streaming_denoiser.learn_noise_profile(learned_noise.data(),
                                           static_cast<i32>(learned_noise.size()),
                                           kNumChannels,
                                           kSampleRate);

    std::vector<f32> interleaved_input(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        const f32 left_tone =
            0.55f * std::sin(2.0f * kPi * static_cast<f32>(frame) / 11.0f);
        const f32 right_tone =
            0.3f * std::cos(2.0f * kPi * static_cast<f32>(frame) / 7.0f);
        interleaved_input[static_cast<size_t>(frame) * kNumChannels] =
            left_tone + learned_noise[static_cast<size_t>(frame) * kNumChannels];
        interleaved_input[static_cast<size_t>(frame) * kNumChannels + 1] =
            right_tone + learned_noise[static_cast<size_t>(frame) * kNumChannels + 1];
    }

    std::vector<f32> single_call_output = interleaved_input;
    single_call_denoiser.process(single_call_output.data(),
                                 static_cast<i32>(single_call_output.size()),
                                 kNumChannels,
                                 kSampleRate);

    const size_t split_index = static_cast<size_t>(kSplitFrame) * kNumChannels;
    const std::vector<f32> first_chunk(interleaved_input.begin(),
                                       interleaved_input.begin() + split_index);
    const std::vector<f32> second_chunk(interleaved_input.begin() + split_index,
                                        interleaved_input.end());

    std::vector<f32> first_output;
    streaming_denoiser.process_stream(first_chunk.data(),
                                      static_cast<i32>(first_chunk.size()),
                                      first_output,
                                      kNumChannels,
                                      kSampleRate,
                                      false);

    std::vector<f32> second_output;
    streaming_denoiser.process_stream(second_chunk.data(),
                                      static_cast<i32>(second_chunk.size()),
                                      second_output,
                                      kNumChannels,
                                      kSampleRate,
                                      true);

    std::vector<f32> streamed_output = first_output;
    streamed_output.insert(streamed_output.end(), second_output.begin(), second_output.end());

    require(first_output.size() < first_chunk.size(),
            "non-final streaming denoise chunks should retain the unfinished tail instead of flushing it");
    require(streamed_output.size() == single_call_output.size(),
            "final streaming denoise output should cover the same total samples as single-call processing");

    for (size_t index = 0; index < single_call_output.size(); ++index) {
        require_near(streamed_output[index],
                     single_call_output[index],
                     1e-4f,
                     "streaming spectral denoiser chunks should match equivalent single-call output");
    }
}

void assert_spectral_processors_normalize_non_power_of_two_fft_sizes() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kRequestedFftSize = 18;
    constexpr i32 kNormalizedFftSize = 32;
    constexpr i32 kFrames = 96;
    constexpr f32 kPi = 3.14159265358979323846f;

    SpectralAnalyzer requested_analyzer;
    requested_analyzer.set_fft_size(kRequestedFftSize);
    SpectralAnalyzer normalized_analyzer;
    normalized_analyzer.set_fft_size(kNormalizedFftSize);

    require(requested_analyzer.fft_size() == kNormalizedFftSize,
            "spectral analyzer should normalize non-power-of-two FFT requests");
    require(requested_analyzer.spectrum_db().size() ==
                normalized_analyzer.spectrum_db().size(),
            "spectral analyzer normalized bin count should match the equivalent power-of-two size");

    std::vector<f32> analyzer_input(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        analyzer_input[static_cast<size_t>(frame)] =
            0.7f * std::sin(2.0f * kPi * static_cast<f32>(frame) / 11.0f);
    }
    requested_analyzer.push_samples(analyzer_input.data(),
                                    static_cast<i32>(analyzer_input.size()));
    normalized_analyzer.push_samples(analyzer_input.data(),
                                     static_cast<i32>(analyzer_input.size()));
    requested_analyzer.update();
    normalized_analyzer.update();

    for (size_t index = 0; index < requested_analyzer.spectrum_db().size(); ++index) {
        require_near(requested_analyzer.spectrum_db()[index],
                     normalized_analyzer.spectrum_db()[index],
                     1e-4f,
                     "spectral analyzer normalized FFT path should match explicit power-of-two sizing");
    }

    SpectralDenoiser requested_denoiser;
    requested_denoiser.reset();
    requested_denoiser.set_fft_size(kRequestedFftSize);
    requested_denoiser.set_noise_floor_db(-80.0f);

    SpectralDenoiser normalized_denoiser;
    normalized_denoiser.reset();
    normalized_denoiser.set_fft_size(kNormalizedFftSize);
    normalized_denoiser.set_noise_floor_db(-80.0f);

    require(requested_denoiser.fft_size() == kNormalizedFftSize,
            "spectral denoiser should normalize non-power-of-two FFT requests");
    require(requested_denoiser.hop_size() == normalized_denoiser.hop_size(),
            "spectral denoiser normalized hop size should match the equivalent power-of-two size");

    std::vector<f32> learned_noise(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        learned_noise[static_cast<size_t>(frame)] = (frame % 2 == 0) ? 0.2f : -0.2f;
    }
    requested_denoiser.learn_noise_profile(learned_noise.data(),
                                           static_cast<i32>(learned_noise.size()),
                                           kSampleRate);
    normalized_denoiser.learn_noise_profile(learned_noise.data(),
                                            static_cast<i32>(learned_noise.size()),
                                            kSampleRate);

    std::vector<f32> requested_buffer(kFrames, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        const f32 tone =
            0.6f * std::sin(2.0f * kPi * static_cast<f32>(frame) / 13.0f);
        requested_buffer[static_cast<size_t>(frame)] = tone + learned_noise[static_cast<size_t>(frame)];
    }
    std::vector<f32> normalized_buffer = requested_buffer;

    requested_denoiser.process(requested_buffer.data(),
                               static_cast<i32>(requested_buffer.size()),
                               1,
                               kSampleRate);
    normalized_denoiser.process(normalized_buffer.data(),
                                static_cast<i32>(normalized_buffer.size()),
                                1,
                                kSampleRate);

    for (size_t index = 0; index < requested_buffer.size(); ++index) {
        require_near(requested_buffer[index],
                     normalized_buffer[index],
                     1e-4f,
                     "spectral denoiser normalized FFT path should match explicit power-of-two sizing");
    }
}

void assert_pitch_shifter_preserves_stereo_separation() {
    constexpr i32 kSampleRate = 16000;
    constexpr i32 kNumChannels = 2;

    PitchShifter shifter;
    shifter.reset();
    shifter.set_semitones(7.0f);
    shifter.set_grain_size(8);
    shifter.set_overlap_ratio(0.5f);

    std::vector<f32> buffer(24 * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < 24; ++frame) {
        buffer[frame * kNumChannels] = 1.0f;
        buffer[frame * kNumChannels + 1] = 0.25f;
    }

    shifter.process(buffer.data(), static_cast<i32>(buffer.size()), kNumChannels, kSampleRate);

    const f32 left_processed =
        average_abs_interleaved_channel(buffer, kNumChannels, 0, 0, 24);
    const f32 right_processed =
        average_abs_interleaved_channel(buffer, kNumChannels, 1, 0, 24);

    require(left_processed > 0.1f,
            "pitch shifter should keep audible energy on the left channel");
    require(right_processed > 0.01f,
            "pitch shifter should still emit the quieter right channel");
    require(right_processed < left_processed * 0.5f,
            "pitch shifter should preserve stereo balance instead of collapsing to mono");
}

void assert_deesser_detects_sibilance_on_later_channels() {
    constexpr i32 kSampleRate = 48000;
    constexpr i32 kNumChannels = 3;
    constexpr i32 kFrames = 1024;
    constexpr f32 kSibilanceFrequency = 6000.0f;

    DeEsser deesser;
    deesser.reset();
    deesser.set_threshold_db(-45.0f);
    deesser.set_max_reduction_db(-24.0f);
    deesser.set_freq_low(4000.0f);
    deesser.set_freq_high(10000.0f);

    std::vector<f32> buffer(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        const f32 phase = static_cast<f32>(2.0 * M_PI * kSibilanceFrequency *
                                           static_cast<f32>(frame) /
                                           static_cast<f32>(kSampleRate));
        buffer[static_cast<size_t>(frame) * kNumChannels + 2] = std::sin(phase);
    }

    const f32 original_hot_channel =
        average_abs_interleaved_channel(buffer, kNumChannels, 2, 0, kFrames);

    deesser.process(buffer.data(), static_cast<i32>(buffer.size()), kNumChannels, kSampleRate);

    const f32 processed_hot_channel =
        average_abs_interleaved_channel(buffer, kNumChannels, 2, 0, kFrames);
    const f32 quiet_left = average_abs_interleaved_channel(buffer, kNumChannels, 0, 0, kFrames);
    const f32 quiet_mid = average_abs_interleaved_channel(buffer, kNumChannels, 1, 0, kFrames);

    require(processed_hot_channel < original_hot_channel * 0.7f,
            "de-esser should attenuate sibilance even when it only appears on channel 3");
    require(quiet_left < 1e-5f && quiet_mid < 1e-5f,
            "de-esser should not inject energy into unrelated silent channels");
}

void assert_loudness_analyzer_counts_later_channels() {
    constexpr i32 kSampleRate = 48000;
    constexpr i32 kNumChannels = 3;
    constexpr i32 kFrames = kSampleRate;
    constexpr f32 kToneFrequency = 997.0f;
    constexpr f32 kAmplitude = 0.5f;

    std::vector<f32> mono(static_cast<size_t>(kFrames), 0.0f);
    std::vector<f32> multichannel(static_cast<size_t>(kFrames) * kNumChannels, 0.0f);
    for (i32 frame = 0; frame < kFrames; ++frame) {
        const f32 phase = static_cast<f32>(2.0 * M_PI * kToneFrequency *
                                           static_cast<f32>(frame) /
                                           static_cast<f32>(kSampleRate));
        const f32 sample = kAmplitude * std::sin(phase);
        mono[static_cast<size_t>(frame)] = sample;
        multichannel[static_cast<size_t>(frame) * kNumChannels + 2] = sample;
    }

    LoudnessAnalyzer mono_analyzer;
    mono_analyzer.set_sample_rate(kSampleRate);
    mono_analyzer.push_samples(mono.data(), static_cast<i32>(mono.size()), 1);

    LoudnessAnalyzer multichannel_analyzer;
    multichannel_analyzer.set_sample_rate(kSampleRate);
    multichannel_analyzer.push_samples(multichannel.data(),
                                       static_cast<i32>(multichannel.size()),
                                       kNumChannels);

    require(multichannel_analyzer.integrated_lufs() > -70.0,
            "loudness analyzer should measure energy from later channels");
    require(std::fabs(multichannel_analyzer.integrated_lufs() -
                      mono_analyzer.integrated_lufs()) < 0.5,
            "later-channel loudness should match an equivalent mono reference");
    require(std::fabs(multichannel_analyzer.true_peak_dbtp() -
                      mono_analyzer.true_peak_dbtp()) < 1e-4,
            "later-channel true peak should match an equivalent mono reference");
}

} // namespace

int main() {
    try {
        assert_noise_gate_lookahead_delays_and_preopens_gate();
        assert_noise_gate_detects_later_channel_sidechain();
        assert_time_stretcher_applies_ratio_to_output_spacing();
        assert_time_stretcher_preserves_stereo_separation();
        assert_granular_processors_normalize_invalid_window_parameters();
        assert_time_stretcher_normalizes_non_positive_ratio();
        assert_spectral_denoiser_preserves_stereo_separation();
        assert_spectral_denoiser_learns_noise_from_later_channels();
        assert_spectral_denoiser_clears_noise_profile_after_fft_resize();
        assert_spectral_denoiser_clears_profile_for_undersized_training_input();
        assert_spectral_denoiser_clears_profile_for_partial_interleaved_training_input();
        assert_spectral_denoiser_flushes_block_tail_without_future_audio();
        assert_spectral_denoiser_streaming_matches_single_call();
        assert_spectral_processors_normalize_non_power_of_two_fft_sizes();
        assert_pitch_shifter_preserves_stereo_separation();
        assert_deesser_detects_sibilance_on_later_channels();
        assert_loudness_analyzer_counts_later_channels();
        std::cout << "audio_advanced_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
