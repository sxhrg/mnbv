// hola/dsp/mixer.h - Audio mixer with sends and inserts
#pragma once

#include "hola/dsp/audio_buffer.h"
#include "hola/dsp/filter.h"
#include "hola/dsp/dynamics.h"
#include "hola/dsp/parametric_eq.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>

namespace hola::dsp {

// An insert effect slot on a channel strip
struct InsertSlot {
    std::string name;
    bool enabled = true;
    using ProcessFunc = std::function<Result<void>(AudioBuffer&)>;
    ProcessFunc process;
};

// A mixer channel strip
class ChannelStrip {
public:
    explicit ChannelStrip(std::string name, i32 sample_rate = 48000);

    const std::string& name() const { return name_; }

    // Volume/Pan/Mute/Solo
    f32 volume_db() const { return volume_db_; }
    void set_volume_db(f32 db) { volume_db_ = db; }
    f32 pan() const { return pan_; }
    void set_pan(f32 p) { pan_ = p; }
    bool muted() const { return muted_; }
    void set_muted(bool m) { muted_ = m; }
    bool solo() const { return solo_; }
    void set_solo(bool s) { solo_ = s; }

    // EQ
    ParametricEQ& eq() { return eq_; }
    bool eq_enabled() const { return eq_enabled_; }
    void set_eq_enabled(bool e) { eq_enabled_ = e; }

    // Insert effects
    void add_insert(InsertSlot slot);
    void remove_insert(i32 index);
    const std::vector<InsertSlot>& inserts() const { return inserts_; }

    // Process the channel strip (EQ -> inserts -> volume/pan)
    Result<void> process(AudioBuffer& buffer);

    // Metering
    f32 peak_l() const { return peak_l_; }
    f32 peak_r() const { return peak_r_; }
    void reset_peaks() { peak_l_ = peak_r_ = 0; }

private:
    std::string name_;
    f32 volume_db_ = 0;
    f32 pan_ = 0;
    bool muted_ = false;
    bool solo_ = false;
    ParametricEQ eq_;
    bool eq_enabled_ = true;
    std::vector<InsertSlot> inserts_;
    f32 peak_l_ = 0, peak_r_ = 0;
};

// Full audio mixer
class Mixer {
public:
    explicit Mixer(i32 sample_rate = 48000);

    // Channel management
    ChannelStrip& add_channel(std::string name);
    ChannelStrip* find_channel(std::string_view name);
    void remove_channel(std::string_view name);
    const std::vector<std::unique_ptr<ChannelStrip>>& channels() const { return channels_; }

    // Master channel
    ChannelStrip& master() { return *master_; }

    // Mix all channels to master output
    Result<std::shared_ptr<AudioBuffer>> mix(
        const std::unordered_map<std::string, std::shared_ptr<AudioBuffer>>& inputs);

    // Solo handling
    bool has_solo() const;

    i32 sample_rate() const { return sample_rate_; }
    i32 channel_count() const { return static_cast<i32>(channels_.size()); }

private:
    i32 sample_rate_;
    std::vector<std::unique_ptr<ChannelStrip>> channels_;
    std::unique_ptr<ChannelStrip> master_;
};

} // namespace hola::dsp
