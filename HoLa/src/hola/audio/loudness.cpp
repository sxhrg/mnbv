// hola/audio/loudness.cpp - EBU R128 / ITU-R BS.1770-4 loudness meter
#include "hola/audio/loudness.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace hola {

static constexpr f64 kLufsOffset = -0.691;
static constexpr f64 kAbsoluteGateThreshold = -70.0; // LUFS
static constexpr f64 kRelativeGateOffset = -10.0;     // LU below ungated

static f64 power_to_lufs(f64 power) {
    return power > 1e-30 ? kLufsOffset + 10.0 * std::log10(power) : -70.0;
}

// ============================================================================
// LoudnessMeter
// ============================================================================

LoudnessMeter::LoudnessMeter(i32 sample_rate, i32 channels)
    : sample_rate_(sample_rate)
    , channels_(channels) {
    block_size_ = static_cast<i32>(sample_rate_ * 0.4); // 400ms
    channel_states_.resize(static_cast<size_t>(channels_));
    k_weighted_accum_.resize(static_cast<size_t>(channels_), 0.0);
    design_k_weighting_filters();
}

void LoudnessMeter::design_k_weighting_filters() {
    // ITU-R BS.1770-4 K-weighting filter coefficients for 48kHz.
    // Stage 1: pre-filter (high shelf, +4dB above ~1.5kHz)
    // Stage 2: RLB weighting (high-pass, ~38Hz)
    //
    // For other sample rates we use the bilinear-transform-derived coefficients
    // from the standard. Here we provide the 48kHz reference values and scale
    // for other rates using the standard's published formulae.

    if (sample_rate_ == 48000) {
        // Stage 1 - shelving filter
        stage1_.b0 =  1.53512485958697;
        stage1_.b1 = -2.69169618940638;
        stage1_.b2 =  1.19839281085285;
        stage1_.a1 = -1.69065929318241;
        stage1_.a2 =  0.73248077421585;

        // Stage 2 - high-pass (RLB)
        stage2_.b0 =  1.0;
        stage2_.b1 = -2.0;
        stage2_.b2 =  1.0;
        stage2_.a1 = -1.99004745483398;
        stage2_.a2 =  0.99007225036621;
    } else if (sample_rate_ == 44100) {
        stage1_.b0 =  1.5308412300498355;
        stage1_.b1 = -2.6509799951547297;
        stage1_.b2 =  1.1690790799215869;
        stage1_.a1 = -1.6636551132560204;
        stage1_.a2 =  0.7125954280732254;

        stage2_.b0 =  1.0;
        stage2_.b1 = -2.0;
        stage2_.b2 =  1.0;
        stage2_.a1 = -1.9891696736297957;
        stage2_.a2 =  0.9891990357870394;
    } else {
        // Generic approximation: use 48kHz coefficients as fallback.
        // A production implementation would derive these via bilinear transform.
        stage1_.b0 =  1.53512485958697;
        stage1_.b1 = -2.69169618940638;
        stage1_.b2 =  1.19839281085285;
        stage1_.a1 = -1.69065929318241;
        stage1_.a2 =  0.73248077421585;

        stage2_.b0 =  1.0;
        stage2_.b1 = -2.0;
        stage2_.b2 =  1.0;
        stage2_.a1 = -1.99004745483398;
        stage2_.a2 =  0.99007225036621;
    }
}

f64 LoudnessMeter::apply_k_weight(i32 channel, f64 sample) {
    auto& st = channel_states_[static_cast<size_t>(channel)];

    // Stage 1: high shelf
    f64 y1 = stage1_.b0 * sample + st.stage1_z1;
    st.stage1_z1 = stage1_.b1 * sample - stage1_.a1 * y1 + st.stage1_z2;
    st.stage1_z2 = stage1_.b2 * sample - stage1_.a2 * y1;

    // Stage 2: high pass (RLB)
    f64 y2 = stage2_.b0 * y1 + st.stage2_z1;
    st.stage2_z1 = stage2_.b1 * y1 - stage2_.a1 * y2 + st.stage2_z2;
    st.stage2_z2 = stage2_.b2 * y1 - stage2_.a2 * y2;

    return y2;
}

void LoudnessMeter::process(const dsp::AudioBuffer& buffer) {
    const i32 frames = buffer.sample_count();
    const i32 src_ch = buffer.channels();
    const i32 ch = std::min(src_ch, channels_);

    // Update true peak
    update_true_peak(buffer);

    // Process each sample through K-weighting and accumulate
    for (i32 f = 0; f < frames; ++f) {
        for (i32 c = 0; c < ch; ++c) {
            f64 s = static_cast<f64>(buffer.sample(c, f));
            f64 kw = apply_k_weight(c, s);

            // Channel weighting: surround channels get +1.5dB (factor ~1.41)
            // For stereo (channels <= 2), all channels are weighted equally (1.0)
            f64 weight = 1.0;
            if (channels_ > 2 && (c == 3 || c == 4)) {
                weight = 1.41; // +1.5 dB for Ls/Rs in 5.1
            }

            k_weighted_accum_[static_cast<size_t>(c)] += kw * kw * weight;
        }

        block_samples_++;

        if (block_samples_ >= block_size_) {
            finish_block();
        }
    }
}

void LoudnessMeter::finish_block() {
    if (block_samples_ <= 0) return;

    // Compute mean square across all channels for this block
    f64 channel_sum = 0.0;
    for (i32 c = 0; c < channels_; ++c) {
        channel_sum += k_weighted_accum_[static_cast<size_t>(c)] / block_samples_;
    }

    f64 block_lufs = power_to_lufs(channel_sum);
    block_loudness_.push_back(block_lufs);
    momentary_history_.push_back(block_lufs);

    // Reset accumulators
    std::fill(k_weighted_accum_.begin(), k_weighted_accum_.end(), 0.0);
    block_samples_ = 0;
}

f64 LoudnessMeter::compute_gated_loudness() const {
    if (block_loudness_.empty()) return -70.0;

    // Pass 1: absolute gate at -70 LUFS
    std::vector<f64> above_abs;
    for (f64 bl : block_loudness_) {
        if (bl > kAbsoluteGateThreshold) {
            above_abs.push_back(bl);
        }
    }
    if (above_abs.empty()) return -70.0;

    // Compute ungated loudness (mean of linear powers)
    f64 sum = 0.0;
    for (f64 bl : above_abs) {
        sum += std::pow(10.0, bl / 10.0);
    }
    f64 ungated_lufs = 10.0 * std::log10(sum / static_cast<f64>(above_abs.size()));

    // Pass 2: relative gate at ungated - 10 LU
    f64 relative_threshold = ungated_lufs + kRelativeGateOffset;
    f64 gated_sum = 0.0;
    i64 gated_count = 0;
    for (f64 bl : above_abs) {
        if (bl > relative_threshold) {
            gated_sum += std::pow(10.0, bl / 10.0);
            gated_count++;
        }
    }

    if (gated_count == 0) return -70.0;
    return 10.0 * std::log10(gated_sum / static_cast<f64>(gated_count));
}

f64 LoudnessMeter::compute_loudness_range() const {
    if (block_loudness_.size() < 2) return 0.0;

    // Use the same gating as integrated loudness, then compute
    // the difference between 95th and 10th percentiles
    std::vector<f64> above_abs;
    for (f64 bl : block_loudness_) {
        if (bl > kAbsoluteGateThreshold) {
            above_abs.push_back(bl);
        }
    }
    if (above_abs.size() < 2) return 0.0;

    // Relative gate
    f64 sum = 0.0;
    for (f64 bl : above_abs) {
        sum += std::pow(10.0, bl / 10.0);
    }
    f64 ungated = 10.0 * std::log10(sum / static_cast<f64>(above_abs.size()));
    f64 rel_thresh = ungated - 20.0; // LRA uses -20 LU relative gate

    std::vector<f64> gated;
    for (f64 bl : above_abs) {
        if (bl > rel_thresh) {
            gated.push_back(bl);
        }
    }
    if (gated.size() < 2) return 0.0;

    std::sort(gated.begin(), gated.end());
    const size_t n = gated.size();
    const size_t idx_10 = static_cast<size_t>(static_cast<f64>(n) * 0.10);
    const size_t idx_95 = std::min(static_cast<size_t>(static_cast<f64>(n) * 0.95), n - 1);

    return gated[idx_95] - gated[idx_10];
}

void LoudnessMeter::update_true_peak(const dsp::AudioBuffer& buffer) {
    // Simple 4x oversampling true peak detection using linear interpolation.
    // A production implementation would use a proper sinc interpolation kernel.
    const i32 frames = buffer.sample_count();
    const i32 ch = std::min(buffer.channels(), channels_);

    for (i32 c = 0; c < ch; ++c) {
        f32 prev = (frames > 0) ? buffer.sample(c, 0) : 0.0f;
        for (i32 f = 0; f < frames; ++f) {
            f32 cur = buffer.sample(c, f);
            // Check the actual sample
            true_peak_ = std::max(true_peak_, static_cast<f64>(std::abs(cur)));
            // Check 4x interpolated points between prev and cur
            for (i32 k = 1; k < 4; ++k) {
                f64 t = static_cast<f64>(k) / 4.0;
                f64 interp = prev * (1.0 - t) + cur * t;
                true_peak_ = std::max(true_peak_, std::abs(interp));
            }
            prev = cur;
        }
    }
}

LoudnessResult LoudnessMeter::result() const {
    LoudnessResult r;

    // Momentary: last block
    if (!block_loudness_.empty()) {
        r.momentary_lufs = block_loudness_.back();
    }

    // Short-term: average of last ~8 blocks (3.2s)
    if (!block_loudness_.empty()) {
        const size_t n = block_loudness_.size();
        const size_t start = (n > static_cast<size_t>(kShortTermBlocks))
            ? n - static_cast<size_t>(kShortTermBlocks) : 0;
        f64 sum = 0.0;
        i32 count = 0;
        for (size_t i = start; i < n; ++i) {
            sum += std::pow(10.0, block_loudness_[i] / 10.0);
            count++;
        }
        if (count > 0) {
            r.short_term_lufs = 10.0 * std::log10(sum / count);
        }
    }

    // Integrated: gated measurement
    r.integrated_lufs = compute_gated_loudness();

    // Loudness range
    r.loudness_range_lu = compute_loudness_range();

    // True peak in dBTP
    r.true_peak_dbtp = true_peak_ > 1e-30
        ? 20.0 * std::log10(true_peak_)
        : -70.0;

    return r;
}

void LoudnessMeter::reset() {
    for (auto& cs : channel_states_) {
        cs = {};
    }
    block_loudness_.clear();
    momentary_history_.clear();
    std::fill(k_weighted_accum_.begin(), k_weighted_accum_.end(), 0.0);
    block_samples_ = 0;
    integrated_sum_ = 0;
    integrated_count_ = 0;
    true_peak_ = 0;
}

} // namespace hola
