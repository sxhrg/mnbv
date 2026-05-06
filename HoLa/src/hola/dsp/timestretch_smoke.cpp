#include "hola/dsp/timestretch.h"
#include "hola/algo/math_utils.h"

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

std::shared_ptr<AudioBuffer> make_sine(i32 sample_rate,
                                       i32 sample_count,
                                       f64 frequency,
                                       f32 amplitude) {
    auto buffer = AudioBuffer::create(1, sample_count, sample_rate);
    require(static_cast<bool>(buffer), "failed to allocate sine buffer");

    for (i32 i = 0; i < sample_count; ++i) {
        const f64 phase = hola::algo::two_pi * frequency * static_cast<f64>(i)
            / static_cast<f64>(sample_rate);
        buffer->set_sample(0, i, static_cast<f32>(std::sin(phase) * amplitude));
    }

    return buffer;
}

i32 count_rising_zero_crossings(const AudioBuffer& buffer, i32 begin, i32 end) {
    require(buffer.channels() == 1, "zero-crossing probe expects mono audio");

    begin = std::max(1, begin);
    end = std::min(end, buffer.sample_count());
    i32 crossings = 0;
    for (i32 i = begin; i < end; ++i) {
        const f32 previous = buffer.sample(0, i - 1);
        const f32 current = buffer.sample(0, i);
        if (previous <= 0.0f && current > 0.0f) {
            ++crossings;
        }
    }
    return crossings;
}

void assert_time_stretch_pitch_shift_changes_pitch_without_losing_duration_contract() {
    constexpr i32 kSampleRate = 4096;
    constexpr i32 kInputSamples = 4096;
    constexpr f64 kInputFrequency = 128.0;

    const auto input = make_sine(kSampleRate, kInputSamples, kInputFrequency, 0.8f);

    TimeStretchParams params;
    params.time_ratio = 1.5;
    params.pitch_shift = 12.0;
    params.fft_size = 256;
    params.hop_size = 64;

    auto shifted = time_stretch(*input, params);
    require(shifted.ok(), "time_stretch should accept pitch_shift-enhanced params");

    const i32 expected_samples =
        static_cast<i32>(std::llround(static_cast<f64>(kInputSamples) * params.time_ratio));
    require(shifted.value()->sample_count() == expected_samples,
            "time_stretch should still honor the requested duration ratio when pitch_shift is set");

    const i32 input_crossings = count_rising_zero_crossings(*input, 512, 2560);
    const i32 shifted_crossings = count_rising_zero_crossings(*shifted.value(), 768, 2816);

    require(input_crossings > 20, "input analysis window should contain enough cycles");
    require(shifted_crossings > input_crossings * 3 / 2,
            "pitch_shift should materially raise the observed pitch instead of behaving like a no-op");
}

} // namespace

int main() {
    try {
        assert_time_stretch_pitch_shift_changes_pitch_without_losing_duration_contract();
        std::cout << "timestretch_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
