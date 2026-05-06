// hola/dsp/effects.cpp - audio effects implementation (delay, reverb, chorus, flanger)
#include "hola/dsp/effects.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace hola::dsp {

using namespace hola;

// ===========================================================================
// DelayLine
// ===========================================================================

DelayLine::DelayLine(i32 max_samples)
    : buffer_(static_cast<size_t>(std::max(1, max_samples)), 0.0f), write_pos_(0) {}

void DelayLine::write(f32 sample) {
    buffer_[write_pos_] = sample;
    write_pos_ = (write_pos_ + 1) % static_cast<i32>(buffer_.size());
}

f32 DelayLine::read(f32 delay_samples) const {
    i32 n = static_cast<i32>(buffer_.size());
    f32 clamped = std::clamp(delay_samples, 0.0f, static_cast<f32>(n - 1));

    i32 idx0 = static_cast<i32>(std::floor(clamped));
    f32 frac = clamped - static_cast<f32>(idx0);

    i32 read0 = ((write_pos_ - 1 - idx0) % n + n) % n;
    i32 read1 = ((write_pos_ - 1 - idx0 - 1) % n + n) % n;

    return buffer_[read0] * (1.0f - frac) + buffer_[read1] * frac;
}

void DelayLine::clear() {
    std::fill(buffer_.begin(), buffer_.end(), 0.0f);
    write_pos_ = 0;
}

// ===========================================================================
// Delay effect
// ===========================================================================

Result<void> apply_delay(AudioBuffer& buffer, const DelayParams& params) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    i32 sr = buffer.sample_rate();
    if (ch <= 0 || n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid buffer", "dsp");
    }
    if (params.feedback < 0.0f || params.feedback >= 1.0f) {
        return Status::invalid_argument("Feedback must be in [0, 1)", "dsp");
    }

    f32 delay_samples = params.delay_ms * 0.001f * static_cast<f32>(sr);
    i32 max_delay = static_cast<i32>(std::ceil(delay_samples)) + 1;

    f32 wet = params.mix;
    f32 dry = 1.0f - params.mix;

    if (params.ping_pong && ch >= 2) {
        // Ping-pong: L feeds R delay, R feeds L delay
        DelayLine dl_l(max_delay);
        DelayLine dl_r(max_delay);
        f32* data = buffer.data();

        for (i32 i = 0; i < n; ++i) {
            f32 in_l = data[i * ch + 0];
            f32 in_r = data[i * ch + 1];

            f32 del_l = dl_l.read(delay_samples);
            f32 del_r = dl_r.read(delay_samples);

            // L delay fed by R feedback, R delay fed by L feedback
            dl_l.write(in_l + del_r * params.feedback);
            dl_r.write(in_r + del_l * params.feedback);

            data[i * ch + 0] = in_l * dry + del_l * wet;
            data[i * ch + 1] = in_r * dry + del_r * wet;
        }
    } else {
        // Mono or standard stereo delay (independent per channel)
        std::vector<DelayLine> delays;
        delays.reserve(ch);
        for (i32 c = 0; c < ch; ++c) {
            delays.emplace_back(max_delay);
        }

        f32* data = buffer.data();
        for (i32 i = 0; i < n; ++i) {
            for (i32 c = 0; c < ch; ++c) {
                i32 idx = i * ch + c;
                f32 in_sample = data[idx];
                f32 delayed = delays[c].read(delay_samples);
                delays[c].write(in_sample + delayed * params.feedback);
                data[idx] = in_sample * dry + delayed * wet;
            }
        }
    }

    return {};
}

// ===========================================================================
// Reverb (Schroeder style: 4 parallel comb + 2 series allpass)
// ===========================================================================

// Comb filter with lowpass damping in feedback
class CombFilter {
public:
    CombFilter(i32 delay_len, f32 feedback, f32 damping)
        : buffer_(static_cast<size_t>(std::max(1, delay_len)), 0.0f)
        , feedback_(feedback), damping_(damping), pos_(0), filter_state_(0.0f) {}

    f32 process(f32 input) {
        i32 n = static_cast<i32>(buffer_.size());
        f32 output = buffer_[pos_];

        // One-pole lowpass in feedback path
        filter_state_ = output * (1.0f - damping_) + filter_state_ * damping_;
        buffer_[pos_] = input + filter_state_ * feedback_;

        pos_ = (pos_ + 1) % n;
        return output;
    }

private:
    std::vector<f32> buffer_;
    f32 feedback_;
    f32 damping_;
    i32 pos_;
    f32 filter_state_;
};

// Allpass filter
class AllpassFilter {
public:
    AllpassFilter(i32 delay_len, f32 feedback)
        : buffer_(static_cast<size_t>(std::max(1, delay_len)), 0.0f)
        , feedback_(feedback), pos_(0) {}

    f32 process(f32 input) {
        i32 n = static_cast<i32>(buffer_.size());
        f32 buffered = buffer_[pos_];
        f32 output = -input + buffered;
        buffer_[pos_] = input + buffered * feedback_;
        pos_ = (pos_ + 1) % n;
        return output;
    }

private:
    std::vector<f32> buffer_;
    f32 feedback_;
    i32 pos_;
};

Result<void> apply_reverb(AudioBuffer& buffer, const ReverbParams& params) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    i32 sr = buffer.sample_rate();
    if (ch <= 0 || n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid buffer", "dsp");
    }

    f32 wet = params.mix;
    f32 dry = 1.0f - params.mix;

    // Base comb delay lengths in samples (tuned for ~44100 Hz, scaled for actual sr)
    f64 sr_scale = static_cast<f64>(sr) / 44100.0;
    static constexpr i32 kCombBase[4] = {1116, 1188, 1277, 1356};
    static constexpr i32 kAllpassBase[2] = {556, 441};

    // Room size scales feedback
    f32 comb_feedback = 0.7f + params.room_size * 0.28f; // range ~0.7 to 0.98

    i32 pre_delay_samples = static_cast<i32>(params.pre_delay_ms * 0.001f * static_cast<f32>(sr));

    // Process each channel
    for (i32 c = 0; c < ch; ++c) {
        // Create comb filters with slightly different lengths per channel for stereo spread
        i32 ch_offset = c * 23; // prime offset for stereo decorrelation
        CombFilter combs[4] = {
            {static_cast<i32>((kCombBase[0] + ch_offset) * sr_scale), comb_feedback, params.damping},
            {static_cast<i32>((kCombBase[1] + ch_offset) * sr_scale), comb_feedback, params.damping},
            {static_cast<i32>((kCombBase[2] + ch_offset) * sr_scale), comb_feedback, params.damping},
            {static_cast<i32>((kCombBase[3] + ch_offset) * sr_scale), comb_feedback, params.damping},
        };

        AllpassFilter allpasses[2] = {
            {static_cast<i32>((kAllpassBase[0] + ch_offset) * sr_scale), 0.5f},
            {static_cast<i32>((kAllpassBase[1] + ch_offset) * sr_scale), 0.5f},
        };

        // Pre-delay line
        DelayLine pre_delay(std::max(1, pre_delay_samples + 1));

        for (i32 i = 0; i < n; ++i) {
            f32 in_sample = buffer.sample(c, i);

            // Pre-delay
            pre_delay.write(in_sample);
            f32 delayed_in = (pre_delay_samples > 0)
                ? pre_delay.read(static_cast<f32>(pre_delay_samples))
                : in_sample;

            // Sum of 4 parallel comb filters
            f32 comb_sum = 0.0f;
            for (auto& comb : combs) {
                comb_sum += comb.process(delayed_in);
            }
            comb_sum *= 0.25f;

            // Series allpass filters
            f32 ap_out = comb_sum;
            for (auto& ap : allpasses) {
                ap_out = ap.process(ap_out);
            }

            buffer.set_sample(c, i, in_sample * dry + ap_out * wet);
        }
    }

    return {};
}

// ===========================================================================
// Chorus
// ===========================================================================

Result<void> apply_chorus(AudioBuffer& buffer, const ChorusParams& params) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    i32 sr = buffer.sample_rate();
    if (ch <= 0 || n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid buffer", "dsp");
    }
    if (params.voices < 1) {
        return Status::invalid_argument("Voices must be >= 1", "dsp");
    }

    f32 max_depth_samples = params.depth_ms * 0.001f * static_cast<f32>(sr);
    i32 max_delay = static_cast<i32>(std::ceil(max_depth_samples)) + 2;

    f32 wet = params.mix / static_cast<f32>(params.voices);
    f32 dry = 1.0f - params.mix;

    f64 lfo_inc = algo::two_pi * static_cast<f64>(params.rate_hz) / static_cast<f64>(sr);

    for (i32 c = 0; c < ch; ++c) {
        DelayLine dl(max_delay);

        for (i32 i = 0; i < n; ++i) {
            f32 in_sample = buffer.sample(c, i);
            dl.write(in_sample);

            f32 chorus_sum = 0.0f;
            for (i32 v = 0; v < params.voices; ++v) {
                // Phase offset per voice for spread
                f64 phase_offset = algo::two_pi * static_cast<f64>(v) / static_cast<f64>(params.voices);
                f64 lfo = std::sin(lfo_inc * static_cast<f64>(i) + phase_offset);
                f32 delay = static_cast<f32>((lfo * 0.5 + 0.5) * static_cast<f64>(max_depth_samples));
                delay = std::max(delay, 0.0f);
                chorus_sum += dl.read(delay);
            }

            buffer.set_sample(c, i, in_sample * dry + chorus_sum * wet);
        }
    }

    return {};
}

// ===========================================================================
// Flanger
// ===========================================================================

Result<void> apply_flanger(AudioBuffer& buffer, const FlangerParams& params) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    i32 sr = buffer.sample_rate();
    if (ch <= 0 || n <= 0 || sr <= 0) {
        return Status::invalid_argument("Invalid buffer", "dsp");
    }

    f32 max_depth_samples = params.depth_ms * 0.001f * static_cast<f32>(sr);
    i32 max_delay = static_cast<i32>(std::ceil(max_depth_samples)) + 2;

    f32 wet = params.mix;
    f32 dry = 1.0f - params.mix;
    f32 fb = std::clamp(params.feedback, -0.99f, 0.99f);

    f64 lfo_inc = algo::two_pi * static_cast<f64>(params.rate_hz) / static_cast<f64>(sr);

    for (i32 c = 0; c < ch; ++c) {
        DelayLine dl(max_delay);
        f32 fb_sample = 0.0f;

        for (i32 i = 0; i < n; ++i) {
            f32 in_sample = buffer.sample(c, i);

            dl.write(in_sample + fb_sample * fb);

            f64 lfo = std::sin(lfo_inc * static_cast<f64>(i));
            f32 delay = static_cast<f32>((lfo * 0.5 + 0.5) * static_cast<f64>(max_depth_samples));
            delay = std::max(delay, 0.0f);

            f32 delayed = dl.read(delay);
            fb_sample = delayed;

            buffer.set_sample(c, i, in_sample * dry + delayed * wet);
        }
    }

    return {};
}

} // namespace hola::dsp
