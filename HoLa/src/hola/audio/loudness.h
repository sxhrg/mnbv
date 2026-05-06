// hola/audio/loudness.h - Loudness monitoring (EBU R128 / ITU-R BS.1770-4)
// K-weighted loudness measurement with momentary, short-term, integrated,
// loudness range (LRA), and true peak (4x oversampled) readings.
#pragma once

#include "hola/dsp/audio_buffer.h"
#include "hola/core/types.h"
#include <vector>

namespace hola {

struct LoudnessResult {
    f64 momentary_lufs = -70.0;     // 400ms window
    f64 short_term_lufs = -70.0;    // 3s window
    f64 integrated_lufs = -70.0;    // entire program
    f64 loudness_range_lu = 0.0;    // LRA
    f64 true_peak_dbtp = -70.0;     // true peak (oversampled)
};

class LoudnessMeter {
public:
    explicit LoudnessMeter(i32 sample_rate = 48000, i32 channels = 2);

    // Feed audio samples (call repeatedly for streaming)
    void process(const dsp::AudioBuffer& buffer);

    // Get current readings
    LoudnessResult result() const;

    // Reset for new measurement
    void reset();

    // Get momentary loudness history (for plotting)
    const std::vector<f64>& momentary_history() const { return momentary_history_; }

private:
    i32 sample_rate_;
    i32 channels_;

    // K-weighting filter state (two biquads per channel)
    struct ChannelState {
        f64 stage1_z1 = 0, stage1_z2 = 0;  // high shelf
        f64 stage2_z1 = 0, stage2_z2 = 0;  // high pass
    };
    std::vector<ChannelState> channel_states_;

    // K-weighting filter coefficients
    struct BiquadCoeffs { f64 b0, b1, b2, a1, a2; };
    BiquadCoeffs stage1_, stage2_;

    // Gating
    std::vector<f64> block_loudness_;   // per 400ms block
    f64 integrated_sum_ = 0;
    i64 integrated_count_ = 0;

    // Buffers for accumulating samples within a 400ms block
    std::vector<f64> k_weighted_accum_;  // per-channel mean-square accumulator
    i32 block_samples_ = 0;
    i32 block_size_ = 0;       // 400ms in samples

    // Short-term window (3s = 7.5 blocks of 400ms)
    static constexpr i32 kShortTermBlocks = 8; // ~3.2s at 400ms blocks

    // History
    std::vector<f64> momentary_history_;

    // True peak (4x oversampled)
    f64 true_peak_ = 0;

    void design_k_weighting_filters();
    f64 apply_k_weight(i32 channel, f64 sample);
    void finish_block();
    f64 compute_gated_loudness() const;
    f64 compute_loudness_range() const;
    void update_true_peak(const dsp::AudioBuffer& buffer);
};

} // namespace hola
