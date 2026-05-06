// hola/audio/audio_mixer.cpp - audio mixer implementation
#include "hola/audio/audio_mixer.h"

#include "hola/algo/statistics.h"
#include "hola/dsp/filter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace hola {

namespace {

constexpr f32 kPi = 3.14159265358979323846f;
constexpr f32 kLufsOffset = -0.691f;

f32 clamp01(f32 v) {
    return std::max(0.0f, std::min(1.0f, v));
}

f32 simple_lufs_from_mean_square(f64 mean_square) {
    return mean_square > 1e-20 ? static_cast<f32>(kLufsOffset + 10.0 * std::log10(mean_square)) : -100.0f;
}

void reset_meter(LevelMeter& meter) {
    meter = LevelMeter{};
}

void update_level_meter(LevelMeter& meter, const f32* buffer, i32 num_samples, i32 num_channels) {
    reset_meter(meter);
    if (!buffer || num_samples <= 0 || num_channels <= 0) {
        return;
    }

    const i32 frames = num_samples / num_channels;
    if (frames <= 0) {
        return;
    }

    algo::RunningMoments all_moments;
    algo::RunningMoments left_moments;
    algo::RunningMoments right_moments;

    f32 peak_l = 0.0f;
    f32 peak_r = 0.0f;
    for (i32 frame = 0; frame < frames; ++frame) {
        const f32 left = buffer[frame * num_channels];
        const f32 right = num_channels > 1 ? buffer[frame * num_channels + 1] : left;

        peak_l = std::max(peak_l, std::abs(left));
        peak_r = std::max(peak_r, std::abs(right));
        left_moments.push(left);
        right_moments.push(right);

        for (i32 ch = 0; ch < num_channels; ++ch) {
            all_moments.push(buffer[frame * num_channels + ch]);
        }
    }

    meter.peak_l = dsp::linear_to_db(peak_l);
    meter.peak_r = dsp::linear_to_db(peak_r);
    meter.rms_l = dsp::linear_to_db(static_cast<f32>(left_moments.rms()));
    meter.rms_r = dsp::linear_to_db(static_cast<f32>(right_moments.rms()));
    meter.lufs_m = simple_lufs_from_mean_square(all_moments.mean_square());
    meter.lufs_s = meter.lufs_m;
    meter.lufs_i = meter.lufs_m;
    meter.true_peak = dsp::linear_to_db(std::max(peak_l, peak_r));
    meter.clipping = peak_l > 1.0f || peak_r > 1.0f;
}

void clear_buffer(f32* buffer, i32 num_samples) {
    if (buffer && num_samples > 0) {
        std::memset(buffer, 0, static_cast<size_t>(num_samples) * sizeof(f32));
    }
}

} // namespace

// ============================================================================
// ParametricEQ
// ============================================================================

ParametricEQ::ParametricEQ() {
    set_num_bands(4);
}

void ParametricEQ::set_num_bands(i32 n) {
    const i32 clamped = std::max(0, std::min(kMaxBands, n));
    if (clamped != num_bands_) {
        num_bands_ = clamped;
        std::fill(coeffs_dirty_.begin(), coeffs_dirty_.end(), true);
    }
}

void ParametricEQ::update_coefficients(i32 band_index, i32 sample_rate) {
    if (band_index < 0 || band_index >= kMaxBands) {
        return;
    }

    auto& coeffs = coeffs_[static_cast<size_t>(band_index)];
    coeffs = {};

    if (sample_rate <= 20) {
        coeffs_dirty_[static_cast<size_t>(band_index)] = false;
        return;
    }

    const f64 nyquist = static_cast<f64>(sample_rate) * 0.5;
    const f64 max_frequency = std::max(10.0, nyquist * 0.95);
    const f64 frequency = std::min(
        max_frequency,
        std::max(10.0, static_cast<f64>(band_frequency_hz_[static_cast<size_t>(band_index)])));
    const f64 q = std::max(0.01, static_cast<f64>(band_q_[static_cast<size_t>(band_index)]));
    const f64 gain_db = static_cast<f64>(band_gain_db_[static_cast<size_t>(band_index)]);
    const dsp::BiquadCoeffs designed =
        dsp::design_peak_eq(static_cast<f64>(sample_rate), frequency, gain_db, q);

    coeffs.b0 = designed.b0;
    coeffs.b1 = designed.b1;
    coeffs.b2 = designed.b2;
    coeffs.a1 = designed.a1;
    coeffs.a2 = designed.a2;
    coeffs_dirty_[static_cast<size_t>(band_index)] = false;
}

f64 ParametricEQ::process_biquad(f64 input, const BiquadCoeffs& c, BiquadState& s) {
    const f64 output = c.b0 * input + c.b1 * s.x1 + c.b2 * s.x2 - c.a1 * s.y1 - c.a2 * s.y2;
    s.x2 = s.x1;
    s.x1 = input;
    s.y2 = s.y1;
    s.y1 = output;
    return output;
}

void ParametricEQ::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_ || !buffer || num_samples <= 0 || num_channels <= 0) {
        return;
    }
    const i32 frames = num_samples / num_channels;
    if (frames <= 0 || sample_rate <= 0) {
        return;
    }

    const i32 process_channels = std::min(num_channels, kMaxStateChannels);
    if (last_num_channels_ != process_channels) {
        reset();
        last_num_channels_ = process_channels;
    }

    const bool sample_rate_changed = last_sample_rate_ != sample_rate;
    if (sample_rate_changed) {
        last_sample_rate_ = sample_rate;
        std::fill(coeffs_dirty_.begin(), coeffs_dirty_.end(), true);
    }

    for (i32 band_index = 0; band_index < num_bands_; ++band_index) {
        if (coeffs_dirty_[static_cast<size_t>(band_index)]) {
            update_coefficients(band_index, sample_rate);
        }
        if (!band_enabled_[static_cast<size_t>(band_index)]) {
            continue;
        }

        const auto& coeffs = coeffs_[static_cast<size_t>(band_index)];
        auto& band_states = states_[static_cast<size_t>(band_index)];
        for (i32 frame = 0; frame < frames; ++frame) {
            for (i32 ch = 0; ch < process_channels; ++ch) {
                const i32 idx = frame * num_channels + ch;
                buffer[idx] = static_cast<f32>(
                    process_biquad(static_cast<f64>(buffer[idx]),
                                   coeffs,
                                   band_states[static_cast<size_t>(ch)]));
            }
        }
    }
}

void ParametricEQ::reset() {
    for (i32 band_index = 0; band_index < kMaxBands; ++band_index) {
        for (auto& state : states_[band_index]) {
            state = {};
        }
    }
}

// ============================================================================
// Compressor
// ============================================================================

Compressor::Compressor() {
    reset();
}

void Compressor::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_ || !buffer || num_samples <= 0 || num_channels <= 0) {
        return;
    }

    const i32 frames = num_samples / num_channels;
    if (frames <= 0) {
        return;
    }

    const f32 threshold_lin = dsp::db_to_linear(threshold_);
    const f32 attack_coeff = std::exp(-1.0f / (std::max(attack_ms_, 0.01f) * 0.001f * sample_rate));
    const f32 release_coeff = std::exp(-1.0f / (std::max(release_ms_, 1.0f) * 0.001f * sample_rate));
    const f32 makeup_lin = dsp::db_to_linear(makeup_db_);

    if (envelope_ <= 0.0f) {
        envelope_ = 1.0f;
    }

    for (i32 frame = 0; frame < frames; ++frame) {
        f32 detector = 0.0f;
        for (i32 ch = 0; ch < num_channels; ++ch) {
            detector = std::max(detector, std::abs(buffer[frame * num_channels + ch]));
        }

        f32 target_gain = 1.0f;
        if (detector > threshold_lin) {
            const f32 input_db = dsp::linear_to_db(detector);
            const f32 compressed_db = threshold_ + (input_db - threshold_) / ratio_;
            target_gain = dsp::db_to_linear(compressed_db - input_db);
        }

        const f32 coeff = target_gain < envelope_ ? attack_coeff : release_coeff;
        envelope_ = coeff * envelope_ + (1.0f - coeff) * target_gain;
        const f32 wet_gain = envelope_ * makeup_lin;

        for (i32 ch = 0; ch < num_channels; ++ch) {
            const i32 idx = frame * num_channels + ch;
            const f32 dry = buffer[idx];
            const f32 wet = dry * wet_gain;
            buffer[idx] = dry * (1.0f - mix_) + wet * mix_;
        }
    }

    gain_reduction_db_ = std::min(0.0f, dsp::linear_to_db(envelope_));
}

void Compressor::reset() {
    envelope_ = 1.0f;
    gain_reduction_db_ = 0.0f;
}

// ============================================================================
// Limiter
// ============================================================================

Limiter::Limiter() {
    reset();
}

void Limiter::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_ || !buffer || num_samples <= 0 || num_channels <= 0) {
        return;
    }

    const i32 frames = num_samples / num_channels;
    if (frames <= 0) {
        return;
    }

    const f32 ceiling_lin = dsp::db_to_linear(ceiling_db_);
    const f32 release_coeff = std::exp(-1.0f / (std::max(release_ms_, 1.0f) * 0.001f * sample_rate));
    if (envelope_ <= 0.0f) {
        envelope_ = 1.0f;
    }

    for (i32 frame = 0; frame < frames; ++frame) {
        f32 detector = 0.0f;
        for (i32 ch = 0; ch < num_channels; ++ch) {
            detector = std::max(detector, std::abs(buffer[frame * num_channels + ch]));
        }

        f32 target_gain = detector > ceiling_lin && detector > 1e-10f ? ceiling_lin / detector : 1.0f;
        if (target_gain < envelope_) {
            envelope_ = target_gain;
        } else {
            envelope_ = release_coeff * envelope_ + (1.0f - release_coeff);
            envelope_ = std::min(envelope_, 1.0f);
        }

        for (i32 ch = 0; ch < num_channels; ++ch) {
            const i32 idx = frame * num_channels + ch;
            const f32 dry = buffer[idx];
            const f32 wet = dry * envelope_;
            buffer[idx] = dry * (1.0f - mix_) + wet * mix_;
        }
    }

    gain_reduction_db_ = std::min(0.0f, dsp::linear_to_db(envelope_));
}

void Limiter::reset() {
    envelope_ = 1.0f;
    gain_reduction_db_ = 0.0f;
}

// ============================================================================
// Reverb
// ============================================================================

Reverb::Reverb() = default;
Reverb::~Reverb() = default;

void Reverb::init_filters(i32 sample_rate) {
    const f32 scale = static_cast<f32>(sample_rate) / 48000.0f;
    const std::array<i32, kNumCombs> comb_lengths = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    const std::array<i32, kNumAllpasses> allpass_lengths = {556, 441, 341, 225};

    for (i32 i = 0; i < kNumCombs; ++i) {
        const i32 len = std::max(1, static_cast<i32>(comb_lengths[static_cast<size_t>(i)] * scale));
        combs_l_[i].buffer.assign(static_cast<size_t>(len), 0.0f);
        combs_r_[i].buffer.assign(static_cast<size_t>(len), 0.0f);
        combs_l_[i].index = 0;
        combs_r_[i].index = 0;
    }
    for (i32 i = 0; i < kNumAllpasses; ++i) {
        const i32 len = std::max(1, static_cast<i32>(allpass_lengths[static_cast<size_t>(i)] * scale));
        allpasses_l_[i].buffer.assign(static_cast<size_t>(len), 0.0f);
        allpasses_r_[i].buffer.assign(static_cast<size_t>(len), 0.0f);
        allpasses_l_[i].index = 0;
        allpasses_r_[i].index = 0;
    }
    initialized_ = true;
}

void Reverb::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_ || !buffer || num_samples <= 0 || num_channels <= 0) {
        return;
    }
    if (!initialized_) {
        init_filters(sample_rate);
    }

    const i32 frames = num_samples / num_channels;
    if (frames <= 0) {
        return;
    }

    const f32 wet = mix_;
    const f32 dry = 1.0f - wet;
    const f32 feedback = 0.6f + room_size_ * 0.35f;
    const f32 damp = clamp01(damping_);

    for (i32 frame = 0; frame < frames; ++frame) {
        const f32 in_l = buffer[frame * num_channels];
        const f32 in_r = num_channels > 1 ? buffer[frame * num_channels + 1] : in_l;

        f32 acc_l = 0.0f;
        f32 acc_r = 0.0f;
        for (i32 i = 0; i < kNumCombs; ++i) {
            auto& comb_l = combs_l_[i];
            auto& comb_r = combs_r_[i];
            const f32 tap_l = comb_l.buffer[static_cast<size_t>(comb_l.index)];
            const f32 tap_r = comb_r.buffer[static_cast<size_t>(comb_r.index)];
            comb_l.filterstore = tap_l * (1.0f - damp) + comb_l.filterstore * damp;
            comb_r.filterstore = tap_r * (1.0f - damp) + comb_r.filterstore * damp;
            comb_l.buffer[static_cast<size_t>(comb_l.index)] = in_l + comb_l.filterstore * feedback;
            comb_r.buffer[static_cast<size_t>(comb_r.index)] = in_r + comb_r.filterstore * feedback;
            comb_l.index = (comb_l.index + 1) % static_cast<i32>(comb_l.buffer.size());
            comb_r.index = (comb_r.index + 1) % static_cast<i32>(comb_r.buffer.size());
            acc_l += tap_l;
            acc_r += tap_r;
        }

        for (i32 i = 0; i < kNumAllpasses; ++i) {
            auto& ap_l = allpasses_l_[i];
            auto& ap_r = allpasses_r_[i];
            const f32 buf_l = ap_l.buffer[static_cast<size_t>(ap_l.index)];
            const f32 buf_r = ap_r.buffer[static_cast<size_t>(ap_r.index)];
            ap_l.buffer[static_cast<size_t>(ap_l.index)] = acc_l + buf_l * 0.5f;
            ap_r.buffer[static_cast<size_t>(ap_r.index)] = acc_r + buf_r * 0.5f;
            acc_l = buf_l - acc_l;
            acc_r = buf_r - acc_r;
            ap_l.index = (ap_l.index + 1) % static_cast<i32>(ap_l.buffer.size());
            ap_r.index = (ap_r.index + 1) % static_cast<i32>(ap_r.buffer.size());
        }

        buffer[frame * num_channels] = in_l * dry + acc_l * wet * 0.1f;
        if (num_channels > 1) {
            buffer[frame * num_channels + 1] = in_r * dry + acc_r * wet * 0.1f;
        }
    }
}

void Reverb::reset() {
    for (auto& comb : combs_l_) {
        std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
        comb.index = 0;
        comb.filterstore = 0.0f;
    }
    for (auto& comb : combs_r_) {
        std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
        comb.index = 0;
        comb.filterstore = 0.0f;
    }
    for (auto& ap : allpasses_l_) {
        std::fill(ap.buffer.begin(), ap.buffer.end(), 0.0f);
        ap.index = 0;
    }
    for (auto& ap : allpasses_r_) {
        std::fill(ap.buffer.begin(), ap.buffer.end(), 0.0f);
        ap.index = 0;
    }
}

// ============================================================================
// Delay
// ============================================================================

Delay::Delay() = default;

void Delay::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!enabled_ || !buffer || num_samples <= 0 || num_channels <= 0) {
        return;
    }

    const i32 delay_samples = std::max(1, static_cast<i32>(delay_ms_ * 0.001f * sample_rate));
    const i32 required = delay_samples * num_channels;
    if (buffer_size_ != required) {
        buffer_size_ = required;
        delay_buffer_.assign(static_cast<size_t>(buffer_size_), 0.0f);
        write_pos_ = 0;
    }

    for (i32 i = 0; i < num_samples; ++i) {
        const f32 delayed = delay_buffer_[static_cast<size_t>(write_pos_)];
        const f32 dry = buffer[i];
        const f32 wet = dry + delayed;
        buffer[i] = dry * (1.0f - mix_) + wet * mix_;
        delay_buffer_[static_cast<size_t>(write_pos_)] = dry + delayed * feedback_;
        write_pos_ = (write_pos_ + 1) % buffer_size_;
    }
}

void Delay::reset() {
    std::fill(delay_buffer_.begin(), delay_buffer_.end(), 0.0f);
    write_pos_ = 0;
}

// ============================================================================
// MixerChannel
// ============================================================================

MixerChannel::MixerChannel(const std::string& name)
    : name_(name) {}

void MixerChannel::add_effect(AudioEffectPtr effect) {
    if (effect) {
        effects_.push_back(std::move(effect));
    }
}

void MixerChannel::remove_effect(i32 index) {
    if (index >= 0 && index < static_cast<i32>(effects_.size())) {
        effects_.erase(effects_.begin() + index);
    }
}

void MixerChannel::move_effect(i32 from, i32 to) {
    if (from < 0 || from >= static_cast<i32>(effects_.size()) ||
        to < 0 || to >= static_cast<i32>(effects_.size()) || from == to) {
        return;
    }
    auto effect = std::move(effects_[static_cast<size_t>(from)]);
    effects_.erase(effects_.begin() + from);
    effects_.insert(effects_.begin() + to, std::move(effect));
}

void MixerChannel::add_send(Send send) {
    sends_.push_back(send);
}

void MixerChannel::remove_send(i32 index) {
    if (index >= 0 && index < static_cast<i32>(sends_.size())) {
        sends_.erase(sends_.begin() + index);
    }
}

void MixerChannel::apply_pan(f32* buffer, i32 num_samples, i32 num_channels) {
    if (!buffer || num_channels < 2 || std::abs(pan_) < 1e-6f) {
        return;
    }

    const i32 frames = num_samples / num_channels;
    const f32 angle = (pan_ + 1.0f) * 0.25f * kPi;
    const f32 gain_l = std::cos(angle);
    const f32 gain_r = std::sin(angle);
    for (i32 frame = 0; frame < frames; ++frame) {
        buffer[frame * num_channels] *= gain_l;
        buffer[frame * num_channels + 1] *= gain_r;
    }
}

void MixerChannel::update_meter(const f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    (void)sample_rate;
    update_level_meter(meter_, buffer, num_samples, num_channels);
}

void MixerChannel::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!buffer || num_samples <= 0 || num_channels <= 0) {
        reset_meter(meter_);
        return;
    }

    if (muted_) {
        clear_buffer(buffer, num_samples);
        reset_meter(meter_);
        return;
    }

    for (auto& effect : effects_) {
        if (effect && effect->is_enabled()) {
            effect->process(buffer, num_samples, num_channels, sample_rate);
        }
    }

    const f32 gain = dsp::db_to_linear(volume_db_);
    for (i32 i = 0; i < num_samples; ++i) {
        buffer[i] *= gain;
    }

    apply_pan(buffer, num_samples, num_channels);
    update_meter(buffer, num_samples, num_channels, sample_rate);
}

void MixerChannel::reset() {
    reset_meter(meter_);
    for (auto& effect : effects_) {
        if (effect) {
            effect->reset();
        }
    }
}

// ============================================================================
// AudioBus
// ============================================================================

AudioBus::AudioBus(const std::string& name)
    : name_(name) {}

void AudioBus::add_effect(AudioEffectPtr effect) {
    if (effect) {
        effects_.push_back(std::move(effect));
    }
}

void AudioBus::mix_in(const f32* buffer, i32 num_samples, i32 num_channels, f32 level) {
    (void)num_channels;
    if (!buffer || num_samples <= 0) {
        return;
    }

    if (static_cast<i32>(mix_buffer_.size()) < num_samples) {
        mix_buffer_.resize(static_cast<size_t>(num_samples), 0.0f);
    }

    for (i32 i = 0; i < num_samples; ++i) {
        mix_buffer_[static_cast<size_t>(i)] += buffer[i] * level;
    }
}

void AudioBus::clear_mix_buffer(i32 num_samples, i32 num_channels) {
    (void)num_channels;
    if (num_samples <= 0) {
        mix_buffer_.clear();
        return;
    }
    mix_buffer_.assign(static_cast<size_t>(num_samples), 0.0f);
}

void AudioBus::process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) {
    if (!buffer || num_samples <= 0 || num_channels <= 0) {
        reset_meter(meter_);
        return;
    }

    if (muted_) {
        clear_buffer(buffer, num_samples);
        reset_meter(meter_);
        return;
    }

    for (auto& effect : effects_) {
        if (effect && effect->is_enabled()) {
            effect->process(buffer, num_samples, num_channels, sample_rate);
        }
    }

    const f32 gain = dsp::db_to_linear(volume_db_);
    for (i32 i = 0; i < num_samples; ++i) {
        buffer[i] *= gain;
    }

    if (num_channels >= 2 && std::abs(pan_) > 1e-6f) {
        const i32 frames = num_samples / num_channels;
        const f32 angle = (pan_ + 1.0f) * 0.25f * kPi;
        const f32 gain_l = std::cos(angle);
        const f32 gain_r = std::sin(angle);
        for (i32 frame = 0; frame < frames; ++frame) {
            buffer[frame * num_channels] *= gain_l;
            buffer[frame * num_channels + 1] *= gain_r;
        }
    }

    update_level_meter(meter_, buffer, num_samples, num_channels);
}

void AudioBus::reset() {
    reset_meter(meter_);
    clear_mix_buffer(0, 0);
    for (auto& effect : effects_) {
        if (effect) {
            effect->reset();
        }
    }
}

// ============================================================================
// AudioMixer
// ============================================================================

AudioMixer::AudioMixer() = default;
AudioMixer::~AudioMixer() = default;

MixerChannel* AudioMixer::add_channel(const std::string& name) {
    channels_.push_back(std::make_unique<MixerChannel>(name));
    mixer_changed.emit();
    return channels_.back().get();
}

void AudioMixer::remove_channel(i32 index) {
    if (index >= 0 && index < static_cast<i32>(channels_.size())) {
        channels_.erase(channels_.begin() + index);
        mixer_changed.emit();
    }
}

MixerChannel* AudioMixer::channel(i32 index) {
    return (index >= 0 && index < static_cast<i32>(channels_.size())) ? channels_[static_cast<size_t>(index)].get() : nullptr;
}

const MixerChannel* AudioMixer::channel(i32 index) const {
    return (index >= 0 && index < static_cast<i32>(channels_.size())) ? channels_[static_cast<size_t>(index)].get() : nullptr;
}

AudioBus* AudioMixer::add_bus(const std::string& name) {
    buses_.push_back(std::make_unique<AudioBus>(name));
    mixer_changed.emit();
    return buses_.back().get();
}

void AudioMixer::remove_bus(i32 index) {
    if (index >= 0 && index < static_cast<i32>(buses_.size())) {
        buses_.erase(buses_.begin() + index);
        mixer_changed.emit();
    }
}

AudioBus* AudioMixer::bus(i32 index) {
    return (index >= 0 && index < static_cast<i32>(buses_.size())) ? buses_[static_cast<size_t>(index)].get() : nullptr;
}

void AudioMixer::process(const std::vector<f32*>& input_buffers, f32* output_buffer, i32 num_samples) {
    std::lock_guard<std::mutex> lock(process_mutex_);
    const i32 out_channels = hola::channel_count(output_layout_);
    const i32 total_samples = num_samples * out_channels;

    if (!output_buffer || num_samples <= 0 || out_channels <= 0) {
        return;
    }

    clear_buffer(output_buffer, total_samples);
    const bool solo_active = has_solo();
    std::vector<f32> temp(static_cast<size_t>(total_samples), 0.0f);
    std::vector<std::vector<f32>> bus_buffers(
        buses_.size(), std::vector<f32>(static_cast<size_t>(total_samples), 0.0f));

    for (size_t channel_index = 0; channel_index < channels_.size(); ++channel_index) {
        MixerChannel& track = *channels_[channel_index];
        if (solo_active && !track.is_solo()) {
            continue;
        }

        clear_buffer(temp.data(), total_samples);
        const f32* input = channel_index < input_buffers.size() ? input_buffers[channel_index] : nullptr;
        if (!input) {
            continue;
        }

        for (i32 frame = 0; frame < num_samples; ++frame) {
            const f32 sample = input[frame];
            for (i32 ch = 0; ch < out_channels; ++ch) {
                temp[static_cast<size_t>(frame * out_channels + ch)] = sample;
            }
        }

        track.process(temp.data(), total_samples, out_channels, sample_rate_);
        for (i32 i = 0; i < total_samples; ++i) {
            output_buffer[i] += temp[static_cast<size_t>(i)];
        }

        for (const auto& send : track.sends()) {
            if (!send.enabled || send.bus_index < 0 || send.bus_index >= static_cast<i32>(buses_.size())) {
                continue;
            }
            auto& bus_buffer = bus_buffers[static_cast<size_t>(send.bus_index)];
            const f32 level = dsp::db_to_linear(send.level_db);
            for (i32 i = 0; i < total_samples; ++i) {
                bus_buffer[static_cast<size_t>(i)] += temp[static_cast<size_t>(i)] * level;
            }
        }
    }

    for (size_t bus_index = 0; bus_index < buses_.size(); ++bus_index) {
        auto& audio_bus = buses_[bus_index];
        auto& bus_buffer = bus_buffers[bus_index];
        audio_bus->process(bus_buffer.data(), total_samples, out_channels, sample_rate_);
        for (i32 i = 0; i < total_samples; ++i) {
            output_buffer[i] += bus_buffer[static_cast<size_t>(i)];
        }
    }

    master_.process(output_buffer, total_samples, out_channels, sample_rate_);
}

bool AudioMixer::has_solo() const {
    return std::any_of(channels_.begin(), channels_.end(), [](const auto& track) {
        return track && track->is_solo();
    });
}

void AudioMixer::clear_all_solo() {
    for (auto& track : channels_) {
        if (track) {
            track->set_solo(false);
        }
    }
    mixer_changed.emit();
}

void AudioMixer::reset() {
    master_.reset();
    for (auto& track : channels_) {
        if (track) {
            track->reset();
        }
    }
    for (auto& audio_bus : buses_) {
        if (audio_bus) {
            audio_bus->reset();
        }
    }
}

f32 AudioMixer::target_loudness() const {
    switch (loudness_std_) {
    case LoudnessStandard::EBU_R128: return -23.0f;
    case LoudnessStandard::ATSC_A85: return -24.0f;
    case LoudnessStandard::YouTube: return -14.0f;
    case LoudnessStandard::Spotify: return -14.0f;
    case LoudnessStandard::AppleMusic: return -16.0f;
    case LoudnessStandard::Custom: return master_.meter().lufs_i;
    }
    return -23.0f;
}

} // namespace hola
