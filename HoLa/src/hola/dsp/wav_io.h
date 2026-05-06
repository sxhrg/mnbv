// hola/dsp/wav_io.h - WAV file read/write
#pragma once

#include "hola/dsp/audio_buffer.h"
#include "hola/core/status.h"
#include <string>
#include <memory>

namespace hola::dsp {

struct WavInfo {
    i32 channels = 0;
    i32 sample_rate = 0;
    i32 bits_per_sample = 0;
    i64 total_samples = 0;
    f64 duration_seconds = 0;
    bool is_float = false;
};

// Get WAV file info without loading audio data
Result<WavInfo> wav_probe(std::string_view path);

// Load entire WAV file into AudioBuffer (converts to f32)
Result<std::shared_ptr<AudioBuffer>> wav_load(std::string_view path);

// Load a portion of a WAV file
Result<std::shared_ptr<AudioBuffer>> wav_load_range(
    std::string_view path, i64 start_sample, i64 num_samples);

// Save AudioBuffer to WAV file
Result<void> wav_save(const AudioBuffer& buffer, std::string_view path, i32 bits_per_sample = 16);

// Save as 32-bit float WAV
Result<void> wav_save_float(const AudioBuffer& buffer, std::string_view path);

} // namespace hola::dsp
