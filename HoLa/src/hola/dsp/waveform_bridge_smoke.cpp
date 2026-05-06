#include "hola/dsp/waveform_bridge.h"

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

std::shared_ptr<AudioBuffer> make_click_track(i32 sample_rate, f64 duration_seconds, f64 bpm) {
    const i32 samples = static_cast<i32>(std::llround(duration_seconds * sample_rate));
    auto buffer = AudioBuffer::create(1, samples, sample_rate);
    require(static_cast<bool>(buffer), "failed to allocate click track");

    const i32 beat_spacing =
        static_cast<i32>(std::llround((60.0 / bpm) * static_cast<f64>(sample_rate)));
    const i32 click_length = sample_rate / 200;

    for (i32 beat = 0; beat * beat_spacing < samples; ++beat) {
        const i32 start = beat * beat_spacing;
        for (i32 offset = 0; offset < click_length && (start + offset) < samples; ++offset) {
            const f64 phase = static_cast<f64>(offset) / static_cast<f64>(click_length);
            const f32 pulse = static_cast<f32>(0.95 * std::exp(-phase * 8.0));
            buffer->set_sample(0, start + offset, pulse);
        }
    }

    return buffer;
}

void assert_waveform_query() {
    const auto buffer = make_click_track(48000, 2.0, 120.0);

    WaveformMipmap mipmap;
    mipmap.build(*buffer, 0, 64);

    require(mipmap.level_count() >= 1, "waveform mipmap should contain at least one level");
    const auto samples = mipmap.query_seconds(0.0, 1.0, 8);
    require(samples.size() == 8, "waveform query should return one sample per pixel");

    bool saw_peak = false;
    for (const auto& sample : samples) {
        require(sample.max_value >= sample.min_value, "waveform max should be >= min");
        if (sample.max_value > 0.5f) {
            saw_peak = true;
        }
    }
    require(saw_peak, "waveform query should capture click peaks");
}

void assert_tempo_detection() {
    const auto buffer = make_click_track(48000, 4.0, 120.0);

    BeatDetector detector;
    const TempoInfo tempo = detector.detect_tempo(*buffer, 0);
    require_near(tempo.bpm, 120.0, 3.0, "tempo detection mismatch");
    require(tempo.confidence > 0.5, "tempo detection confidence should be strong");

    const auto beats = detector.detect_beats(*buffer, 0);
    require(beats.size() >= 6, "beat detector should find multiple beats");
    require_near(beats.front().time, 0.0, 0.05, "first beat should align with first click");
}

void assert_audio_reactive_bridge() {
    const auto buffer = make_click_track(48000, 4.0, 120.0);

    AudioReactiveBridge bridge;
    bridge.set_audio(buffer, 0);
    AudioReactiveBinding binding;
    binding.target_property = "beatPulse";
    binding.mode = AudioReactiveMode::Beat;
    binding.sensitivity = 1.0;
    binding.smoothing = 0.1;
    binding.min_output = 0.0;
    binding.max_output = 1.0;
    binding.threshold = 0.0;
    binding.freq_low = 20.0;
    binding.freq_high = 20000.0;
    bridge.add_binding(binding);
    bridge.pre_analyze();

    const auto on_beat = bridge.evaluate(0.0);
    const auto off_beat = bridge.evaluate(0.25);

    require(on_beat.size() == 1, "reactive bridge should return one binding output");
    require(off_beat.size() == 1, "reactive bridge should return one binding output");
    require(on_beat.front().value > off_beat.front().value,
            "beat reactive output should decay away from the beat");
}

} // namespace

int main() {
    try {
        assert_waveform_query();
        assert_tempo_detection();
        assert_audio_reactive_bridge();
        std::cout << "waveform_bridge_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
