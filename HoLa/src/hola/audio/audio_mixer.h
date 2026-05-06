#pragma once

#include "hola/audio/audio_format.h"
#include "hola/core/signal.h"
#include "hola/core/types.h"
#include "hola/dsp/dynamics.h"

#include <algorithm>
#include <array>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace hola {

enum class ChannelLayout : i32 {
    Mono = 1,
    Stereo = 2,
    Surround_5_1 = 6,
    Surround_7_1 = 8,
};

inline i32 channel_count(ChannelLayout layout) {
    return static_cast<i32>(layout);
}

enum class LoudnessStandard : i32 {
    EBU_R128 = 0,
    ATSC_A85,
    YouTube,
    Spotify,
    AppleMusic,
    Custom,
};

struct LevelMeter {
    f32 peak_l = -120.0f;
    f32 peak_r = -120.0f;
    f32 rms_l = -120.0f;
    f32 rms_r = -120.0f;
    f32 lufs_m = -100.0f;
    f32 lufs_s = -100.0f;
    f32 lufs_i = -100.0f;
    f32 true_peak = -120.0f;
    bool clipping = false;
};

class AudioEffect {
public:
    virtual ~AudioEffect() = default;

    bool is_enabled() const { return enabled_; }
    void set_enabled(bool enabled) { enabled_ = enabled; }

    virtual void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) = 0;
    virtual void reset() = 0;

protected:
    bool enabled_ = true;
};

using AudioEffectPtr = std::unique_ptr<AudioEffect>;

class ParametricEQ final : public AudioEffect {
public:
    static constexpr i32 kMaxBands = 8;

    ParametricEQ();

    void set_num_bands(i32 n);
    i32 num_bands() const { return num_bands_; }

    void set_band_frequency(i32 band_index, f32 hz) {
        if (band_index >= 0 && band_index < kMaxBands) {
            band_frequency_hz_[static_cast<size_t>(band_index)] = std::max(10.0f, hz);
            coeffs_dirty_[static_cast<size_t>(band_index)] = true;
        }
    }
    f32 band_frequency(i32 band_index) const {
        return (band_index >= 0 && band_index < kMaxBands)
            ? band_frequency_hz_[static_cast<size_t>(band_index)]
            : 0.0f;
    }

    void set_band_gain_db(i32 band_index, f32 gain_db) {
        if (band_index >= 0 && band_index < kMaxBands) {
            band_gain_db_[static_cast<size_t>(band_index)] = gain_db;
            coeffs_dirty_[static_cast<size_t>(band_index)] = true;
        }
    }
    f32 band_gain_db(i32 band_index) const {
        return (band_index >= 0 && band_index < kMaxBands)
            ? band_gain_db_[static_cast<size_t>(band_index)]
            : 0.0f;
    }

    void set_band_q(i32 band_index, f32 q) {
        if (band_index >= 0 && band_index < kMaxBands) {
            band_q_[static_cast<size_t>(band_index)] = std::max(0.01f, q);
            coeffs_dirty_[static_cast<size_t>(band_index)] = true;
        }
    }
    f32 band_q(i32 band_index) const {
        return (band_index >= 0 && band_index < kMaxBands)
            ? band_q_[static_cast<size_t>(band_index)]
            : 1.0f;
    }

    void set_band_enabled(i32 band_index, bool enabled) {
        if (band_index >= 0 && band_index < kMaxBands) {
            band_enabled_[static_cast<size_t>(band_index)] = enabled;
            coeffs_dirty_[static_cast<size_t>(band_index)] = true;
        }
    }
    bool band_enabled(i32 band_index) const {
        return band_index >= 0 && band_index < kMaxBands &&
               band_enabled_[static_cast<size_t>(band_index)];
    }

    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) override;
    void reset() override;

private:
    static constexpr i32 kMaxStateChannels = 8;

    struct BiquadCoeffs {
        f64 b0 = 1.0;
        f64 b1 = 0.0;
        f64 b2 = 0.0;
        f64 a1 = 0.0;
        f64 a2 = 0.0;
    };

    struct BiquadState {
        f64 x1 = 0.0;
        f64 x2 = 0.0;
        f64 y1 = 0.0;
        f64 y2 = 0.0;
    };

    void update_coefficients(i32 band_index, i32 sample_rate);
    static f64 process_biquad(f64 input, const BiquadCoeffs& c, BiquadState& s);

    i32 num_bands_ = 0;
    i32 last_sample_rate_ = 0;
    i32 last_num_channels_ = 0;
    std::array<f32, kMaxBands> band_frequency_hz_{
        80.0f, 160.0f, 320.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f, 16000.0f};
    std::array<f32, kMaxBands> band_gain_db_{};
    std::array<f32, kMaxBands> band_q_{
        1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    std::array<bool, kMaxBands> band_enabled_{
        true, true, true, true, false, false, false, false};
    std::array<bool, kMaxBands> coeffs_dirty_{
        true, true, true, true, true, true, true, true};
    std::array<BiquadCoeffs, kMaxBands> coeffs_{};
    std::array<std::array<BiquadState, kMaxStateChannels>, kMaxBands> states_{};
};

class Compressor final : public AudioEffect {
public:
    Compressor();

    f32 threshold_db() const { return threshold_; }
    void set_threshold_db(f32 threshold_db) { threshold_ = threshold_db; }

    f32 ratio() const { return ratio_; }
    void set_ratio(f32 ratio) { ratio_ = std::max(1.0f, ratio); }

    f32 attack_ms() const { return attack_ms_; }
    void set_attack_ms(f32 attack_ms) { attack_ms_ = std::max(0.01f, attack_ms); }

    f32 release_ms() const { return release_ms_; }
    void set_release_ms(f32 release_ms) { release_ms_ = std::max(1.0f, release_ms); }

    f32 makeup_db() const { return makeup_db_; }
    void set_makeup_db(f32 makeup_db) { makeup_db_ = makeup_db; }

    f32 mix() const { return mix_; }
    void set_mix(f32 mix) { mix_ = std::clamp(mix, 0.0f, 1.0f); }

    f32 gain_reduction_db() const { return gain_reduction_db_; }

    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) override;
    void reset() override;

private:
    f32 threshold_ = -20.0f;
    f32 ratio_ = 4.0f;
    f32 attack_ms_ = 10.0f;
    f32 release_ms_ = 100.0f;
    f32 makeup_db_ = 0.0f;
    f32 mix_ = 1.0f;
    f32 envelope_ = 1.0f;
    f32 gain_reduction_db_ = 0.0f;
};

class Limiter final : public AudioEffect {
public:
    Limiter();

    f32 ceiling_db() const { return ceiling_db_; }
    void set_ceiling_db(f32 ceiling_db) { ceiling_db_ = ceiling_db; }

    f32 release_ms() const { return release_ms_; }
    void set_release_ms(f32 release_ms) { release_ms_ = std::max(1.0f, release_ms); }

    f32 mix() const { return mix_; }
    void set_mix(f32 mix) { mix_ = std::clamp(mix, 0.0f, 1.0f); }

    f32 gain_reduction_db() const { return gain_reduction_db_; }

    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) override;
    void reset() override;

private:
    f32 ceiling_db_ = -0.3f;
    f32 release_ms_ = 50.0f;
    f32 mix_ = 1.0f;
    f32 envelope_ = 1.0f;
    f32 gain_reduction_db_ = 0.0f;
};

class Reverb final : public AudioEffect {
public:
    static constexpr i32 kNumCombs = 8;
    static constexpr i32 kNumAllpasses = 4;

    Reverb();
    ~Reverb() override;

    f32 room_size() const { return room_size_; }
    void set_room_size(f32 room_size) { room_size_ = std::clamp(room_size, 0.0f, 1.0f); }

    f32 damping() const { return damping_; }
    void set_damping(f32 damping) { damping_ = std::clamp(damping, 0.0f, 1.0f); }

    f32 mix() const { return mix_; }
    void set_mix(f32 mix) { mix_ = std::clamp(mix, 0.0f, 1.0f); }

    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) override;
    void reset() override;

private:
    struct CombFilter {
        std::vector<f32> buffer;
        i32 index = 0;
        f32 filterstore = 0.0f;
    };

    struct AllpassFilter {
        std::vector<f32> buffer;
        i32 index = 0;
    };

    void init_filters(i32 sample_rate);

    f32 room_size_ = 0.5f;
    f32 damping_ = 0.5f;
    f32 mix_ = 0.3f;
    bool initialized_ = false;
    std::array<CombFilter, kNumCombs> combs_l_{};
    std::array<CombFilter, kNumCombs> combs_r_{};
    std::array<AllpassFilter, kNumAllpasses> allpasses_l_{};
    std::array<AllpassFilter, kNumAllpasses> allpasses_r_{};
};

class Delay final : public AudioEffect {
public:
    Delay();

    f32 delay_ms() const { return delay_ms_; }
    void set_delay_ms(f32 delay_ms) { delay_ms_ = std::max(1.0f, delay_ms); }

    f32 feedback() const { return feedback_; }
    void set_feedback(f32 feedback) { feedback_ = std::clamp(feedback, 0.0f, 0.99f); }

    f32 mix() const { return mix_; }
    void set_mix(f32 mix) { mix_ = std::clamp(mix, 0.0f, 1.0f); }

    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate) override;
    void reset() override;

private:
    f32 delay_ms_ = 500.0f;
    f32 feedback_ = 0.3f;
    f32 mix_ = 0.5f;
    std::vector<f32> delay_buffer_;
    i32 buffer_size_ = 0;
    i32 write_pos_ = 0;
};

struct Send {
    i32 bus_index = -1;
    f32 level_db = 0.0f;
    bool enabled = true;
};

class MixerChannel {
public:
    explicit MixerChannel(const std::string& name);

    const std::string& name() const { return name_; }

    f32 volume_db() const { return volume_db_; }
    void set_volume_db(f32 volume_db) { volume_db_ = volume_db; }

    f32 pan() const { return pan_; }
    void set_pan(f32 pan) { pan_ = std::clamp(pan, -1.0f, 1.0f); }

    bool is_muted() const { return muted_; }
    void set_muted(bool muted) { muted_ = muted; }

    bool is_solo() const { return solo_; }
    void set_solo(bool solo) { solo_ = solo; }

    const std::vector<AudioEffectPtr>& effects() const { return effects_; }
    void add_effect(AudioEffectPtr effect);
    void remove_effect(i32 index);
    void move_effect(i32 from, i32 to);

    const std::vector<Send>& sends() const { return sends_; }
    void add_send(Send send);
    void remove_send(i32 index);

    const LevelMeter& meter() const { return meter_; }

    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);
    void reset();

private:
    void apply_pan(f32* buffer, i32 num_samples, i32 num_channels);
    void update_meter(const f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);

    std::string name_;
    f32 volume_db_ = 0.0f;
    f32 pan_ = 0.0f;
    bool muted_ = false;
    bool solo_ = false;
    std::vector<AudioEffectPtr> effects_;
    std::vector<Send> sends_;
    LevelMeter meter_{};
};

class AudioBus {
public:
    explicit AudioBus(const std::string& name);

    const std::string& name() const { return name_; }

    f32 volume_db() const { return volume_db_; }
    void set_volume_db(f32 volume_db) { volume_db_ = volume_db; }

    f32 pan() const { return pan_; }
    void set_pan(f32 pan) { pan_ = std::clamp(pan, -1.0f, 1.0f); }

    bool is_muted() const { return muted_; }
    void set_muted(bool muted) { muted_ = muted; }

    const LevelMeter& meter() const { return meter_; }
    const std::vector<AudioEffectPtr>& effects() const { return effects_; }
    const std::vector<f32>& mix_buffer() const { return mix_buffer_; }

    void add_effect(AudioEffectPtr effect);
    void mix_in(const f32* buffer, i32 num_samples, i32 num_channels, f32 level);
    void clear_mix_buffer(i32 num_samples, i32 num_channels);
    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);
    void reset();

private:
    std::string name_;
    f32 volume_db_ = 0.0f;
    f32 pan_ = 0.0f;
    bool muted_ = false;
    std::vector<AudioEffectPtr> effects_;
    std::vector<f32> mix_buffer_;
    LevelMeter meter_{};
};

class AudioMixer {
public:
    AudioMixer();
    ~AudioMixer();

    Signal<> mixer_changed;

    i32 sample_rate() const { return sample_rate_; }
    void set_sample_rate(i32 sample_rate) { sample_rate_ = std::max(1, sample_rate); }

    ChannelLayout output_layout() const { return output_layout_; }
    void set_output_layout(ChannelLayout layout) { output_layout_ = layout; }

    LoudnessStandard loudness_standard() const { return loudness_std_; }
    void set_loudness_standard(LoudnessStandard standard) { loudness_std_ = standard; }

    MixerChannel* add_channel(const std::string& name);
    void remove_channel(i32 index);
    MixerChannel* channel(i32 index);
    const MixerChannel* channel(i32 index) const;
    size_t channel_count() const { return channels_.size(); }

    AudioBus* add_bus(const std::string& name);
    void remove_bus(i32 index);
    AudioBus* bus(i32 index);
    const AudioBus* bus(i32 index) const {
        return (index >= 0 && index < static_cast<i32>(buses_.size()))
            ? buses_[static_cast<size_t>(index)].get()
            : nullptr;
    }
    size_t bus_count() const { return buses_.size(); }

    AudioBus& master() { return master_; }
    const AudioBus& master() const { return master_; }

    void process(const std::vector<f32*>& input_buffers, f32* output_buffer, i32 num_samples);
    bool has_solo() const;
    void clear_all_solo();
    void reset();
    f32 target_loudness() const;

private:
    i32 sample_rate_ = 48000;
    ChannelLayout output_layout_ = ChannelLayout::Stereo;
    LoudnessStandard loudness_std_ = LoudnessStandard::EBU_R128;
    std::vector<std::unique_ptr<MixerChannel>> channels_;
    std::vector<std::unique_ptr<AudioBus>> buses_;
    AudioBus master_{"Master"};
    mutable std::mutex process_mutex_;
};

} // namespace hola
