// hola/editing/audio_sync.h - Audio-video sync tools
#pragma once
#include "hola/dsp/audio_buffer.h"
#include "hola/dsp/spectrum.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>

namespace hola {

// Detect audio sync point (clap/slate) by finding transient
struct SyncPoint {
    i64 sample_offset = 0;
    f64 time_seconds = 0;
    f32 confidence = 0;
};

// Find sync points (transients/claps) in audio
Result<std::vector<SyncPoint>> detect_sync_points(
    const dsp::AudioBuffer& audio,
    f32 threshold = 0.5f,
    f32 min_gap_seconds = 0.5f);

// Compute cross-correlation offset between two audio buffers
// Returns the sample offset to align audio_b to audio_a
Result<i64> compute_audio_offset(
    const dsp::AudioBuffer& audio_a,
    const dsp::AudioBuffer& audio_b,
    i32 max_offset_samples = 48000);  // search up to 1 second

// Auto-sync two audio tracks (find best alignment)
struct AudioSyncResult {
    i64 offset_samples = 0;
    f64 offset_seconds = 0;
    f32 correlation = 0;        // 0-1, quality of match
};

Result<AudioSyncResult> auto_sync_audio(
    const dsp::AudioBuffer& reference,
    const dsp::AudioBuffer& target,
    i32 max_offset_samples = 48000);

// Detect beats/tempo in audio
struct BeatGrid {
    std::vector<f64> beat_times;    // in seconds
    f64 tempo_bpm = 0;
    f32 confidence = 0;
};

Result<BeatGrid> detect_beats(
    const dsp::AudioBuffer& audio,
    f64 min_bpm = 60, f64 max_bpm = 200);

} // namespace hola
