#include "hola/dsp/spectrum.h"

#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::dsp;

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

void require_near(f64 actual, f64 expected, f64 epsilon, const std::string& message) {
    if (std::abs(actual - expected) > epsilon) {
        fail(message + ": expected " + std::to_string(expected) + ", actual " +
             std::to_string(actual));
    }
}

std::shared_ptr<AudioBuffer> make_constant_stereo_buffer() {
    auto buffer = AudioBuffer::create(2, 16, 48000);
    require(static_cast<bool>(buffer), "failed to allocate stereo test buffer");

    for (i32 frame = 0; frame < buffer->sample_count(); ++frame) {
        buffer->set_sample(0, frame, 1.0f);
        buffer->set_sample(1, frame, 0.0f);
    }

    return buffer;
}

std::shared_ptr<AudioBuffer> make_constant_mono_buffer(i32 frames, f32 value = 1.0f) {
    auto buffer = AudioBuffer::create(1, frames, 48000);
    require(static_cast<bool>(buffer), "failed to allocate mono test buffer");

    for (i32 frame = 0; frame < buffer->sample_count(); ++frame) {
        buffer->set_sample(0, frame, value);
    }

    return buffer;
}

void assert_negative_channel_mixes_all_channels() {
    const auto buffer = make_constant_stereo_buffer();

    SpectrogramParams params;
    params.fft_size = 8;
    params.hop_size = 4;
    params.window = WindowType::Rectangular;

    auto left = compute_spectrogram(*buffer, 0, params);
    auto mixed = compute_spectrogram(*buffer, -1, params);

    require(left.ok(), "spectrogram should accept a valid concrete channel");
    require(mixed.ok(), "spectrogram should accept negative channel as mixdown request");
    require(!left.value().frames.empty(), "left-channel spectrogram should emit at least one frame");
    require(left.value().frames.size() == mixed.value().frames.size(),
            "mixed-channel spectrogram should keep the same frame count as direct channel analysis");
    require(!left.value().frames.front().empty() && !mixed.value().frames.front().empty(),
            "spectrogram frames should include at least one magnitude bin");

    const f64 left_dc = left.value().frames.front().front();
    const f64 mixed_dc = mixed.value().frames.front().front();

    require(left_dc > 0.0, "left-channel constant signal should produce a non-zero DC bin");
    require_near(mixed_dc,
                 left_dc * 0.5,
                 1e-6,
                 "negative channel should average all input channels before spectrogram analysis");
}

void assert_positive_out_of_range_channel_still_fails() {
    const auto buffer = make_constant_stereo_buffer();

    SpectrogramParams params;
    params.fft_size = 8;
    params.hop_size = 4;
    params.window = WindowType::Rectangular;

    auto result = compute_spectrogram(*buffer, 2, params);
    require(!result.ok(), "spectrogram should still reject positive out-of-range channels");
    require(result.error().code() == StatusCode::InvalidArgument,
            "out-of-range channel rejection should stay in invalid-argument space");
}

void assert_trailing_partial_hop_is_zero_padded_into_final_frame() {
    const auto buffer = make_constant_mono_buffer(10, 1.0f);

    SpectrogramParams params;
    params.fft_size = 8;
    params.hop_size = 4;
    params.window = WindowType::Rectangular;

    auto result = compute_spectrogram(*buffer, 0, params);
    require(result.ok(), "spectrogram should accept a valid mono buffer with trailing partial hop");
    require(result.value().frames.size() == 2,
            "spectrogram should keep a zero-padded tail frame instead of dropping the remainder");
    require(!result.value().frames[0].empty() && !result.value().frames[1].empty(),
            "spectrogram tail regression requires non-empty magnitude bins");

    require_near(result.value().frames[0][0],
                 8.0,
                 1e-6,
                 "full first frame should preserve the complete DC sum");
    require_near(result.value().frames[1][0],
                 6.0,
                 1e-6,
                 "tail frame should zero-pad the final partial hop instead of discarding it");
}

void assert_invalid_spectrogram_params_fail_fast() {
    const auto buffer = make_constant_mono_buffer(16, 1.0f);

    SpectrogramParams zero_fft;
    zero_fft.fft_size = 0;
    zero_fft.hop_size = 4;
    zero_fft.window = WindowType::Rectangular;

    auto zero_fft_result = compute_spectrogram(*buffer, 0, zero_fft);
    require(!zero_fft_result.ok(), "spectrogram should reject non-positive FFT sizes");
    require(zero_fft_result.error().code() == StatusCode::InvalidArgument,
            "invalid FFT size should stay in invalid-argument space");

    SpectrogramParams zero_hop;
    zero_hop.fft_size = 8;
    zero_hop.hop_size = 0;
    zero_hop.window = WindowType::Rectangular;

    auto zero_hop_result = compute_spectrogram(*buffer, 0, zero_hop);
    require(!zero_hop_result.ok(), "spectrogram should reject non-positive hop sizes");
    require(zero_hop_result.error().code() == StatusCode::InvalidArgument,
            "invalid hop size should stay in invalid-argument space");
}

} // namespace

int main() {
    try {
        assert_negative_channel_mixes_all_channels();
        assert_positive_out_of_range_channel_still_fails();
        assert_trailing_partial_hop_is_zero_padded_into_final_frame();
        assert_invalid_spectrogram_params_fail_fast();
        std::cout << "spectrum_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
