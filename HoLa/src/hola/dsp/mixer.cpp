// hola/dsp/mixer.cpp - Audio mixer implementation
#include "hola/dsp/mixer.h"
#include <cmath>
#include <algorithm>

namespace hola::dsp {

using namespace hola;

// ===========================================================================
// ChannelStrip
// ===========================================================================

ChannelStrip::ChannelStrip(std::string name, i32 sample_rate)
    : name_(std::move(name)), eq_(sample_rate, 2) {}

void ChannelStrip::add_insert(InsertSlot slot) {
    inserts_.push_back(std::move(slot));
}

void ChannelStrip::remove_insert(i32 index) {
    if (index < 0 || index >= static_cast<i32>(inserts_.size())) return;
    inserts_.erase(inserts_.begin() + index);
}

Result<void> ChannelStrip::process(AudioBuffer& buffer) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    if (ch <= 0 || n <= 0) {
        return Status::invalid_argument("Empty buffer", "dsp");
    }

    // Mute: zero out and return
    if (muted_) {
        buffer.clear();
        peak_l_ = 0;
        peak_r_ = 0;
        return {};
    }

    // EQ
    if (eq_enabled_ && eq_.band_count() > 0) {
        HOLA_TRY(eq_.process(buffer));
    }

    // Insert effects
    for (auto& slot : inserts_) {
        if (slot.enabled && slot.process) {
            HOLA_TRY(slot.process(buffer));
        }
    }

    // Volume
    f32 vol_linear = db_to_linear(volume_db_);
    f32* data = buffer.data();
    i32 total = n * ch;

    if (ch >= 2) {
        // Stereo pan law (constant power)
        // pan: -1 = full left, 0 = center, +1 = full right
        f32 pan_clamped = std::clamp(pan_, -1.0f, 1.0f);
        f32 angle = (pan_clamped + 1.0f) * 0.25f * 3.14159265f; // 0 to pi/2
        f32 gain_l = vol_linear * std::cos(angle);
        f32 gain_r = vol_linear * std::sin(angle);

        peak_l_ = 0;
        peak_r_ = 0;
        for (i32 i = 0; i < n; ++i) {
            data[i * ch + 0] *= gain_l;
            data[i * ch + 1] *= gain_r;
            f32 al = std::abs(data[i * ch + 0]);
            f32 ar = std::abs(data[i * ch + 1]);
            if (al > peak_l_) peak_l_ = al;
            if (ar > peak_r_) peak_r_ = ar;
        }
    } else {
        // Mono: just apply volume
        peak_l_ = 0;
        peak_r_ = 0;
        for (i32 i = 0; i < total; ++i) {
            data[i] *= vol_linear;
            f32 a = std::abs(data[i]);
            if (a > peak_l_) peak_l_ = a;
        }
        peak_r_ = peak_l_;
    }

    return {};
}

// ===========================================================================
// Mixer
// ===========================================================================

Mixer::Mixer(i32 sample_rate)
    : sample_rate_(sample_rate)
    , master_(std::make_unique<ChannelStrip>("Master", sample_rate)) {}

ChannelStrip& Mixer::add_channel(std::string name) {
    channels_.push_back(std::make_unique<ChannelStrip>(std::move(name), sample_rate_));
    return *channels_.back();
}

ChannelStrip* Mixer::find_channel(std::string_view name) {
    for (auto& ch : channels_) {
        if (ch->name() == name) return ch.get();
    }
    return nullptr;
}

void Mixer::remove_channel(std::string_view name) {
    channels_.erase(
        std::remove_if(channels_.begin(), channels_.end(),
            [&](const std::unique_ptr<ChannelStrip>& ch) { return ch->name() == name; }),
        channels_.end());
}

bool Mixer::has_solo() const {
    for (auto& ch : channels_) {
        if (ch->solo()) return true;
    }
    return false;
}

Result<std::shared_ptr<AudioBuffer>> Mixer::mix(
    const std::unordered_map<std::string, std::shared_ptr<AudioBuffer>>& inputs)
{
    // Determine output length from the longest input
    i32 max_samples = 0;
    for (auto& [name, buf] : inputs) {
        if (buf && buf->sample_count() > max_samples) {
            max_samples = buf->sample_count();
        }
    }
    if (max_samples <= 0) {
        return Status::invalid_argument("No input buffers", "dsp");
    }

    // Create stereo output buffer
    auto output = AudioBuffer::create(2, max_samples, sample_rate_);
    if (!output) return Status::internal("Failed to allocate output buffer", "dsp");

    bool solo_active = has_solo();

    for (auto& ch : channels_) {
        // Solo logic: if any channel is soloed, only soloed channels are heard
        if (solo_active && !ch->solo()) continue;

        auto it = inputs.find(ch->name());
        if (it == inputs.end() || !it->second) continue;

        // Clone the input so processing doesn't modify the original
        auto buf = it->second->clone();
        if (!buf) continue;

        // Process through channel strip
        auto proc_result = ch->process(*buf);
        if (!proc_result.ok()) continue;

        // Mix into output
        // If input is mono, duplicate to both channels
        if (buf->channels() == 1) {
            for (i32 i = 0; i < std::min(buf->sample_count(), max_samples); ++i) {
                f32 s = buf->sample(0, i);
                output->set_sample(0, i, output->sample(0, i) + s);
                output->set_sample(1, i, output->sample(1, i) + s);
            }
        } else {
            // Stereo or more: mix first two channels
            i32 mix_n = std::min(buf->sample_count(), max_samples);
            for (i32 i = 0; i < mix_n; ++i) {
                output->set_sample(0, i, output->sample(0, i) + buf->sample(0, i));
                output->set_sample(1, i, output->sample(1, i) + buf->sample(1, i));
            }
        }
    }

    // Process through master strip
    HOLA_TRY(master_->process(*output));

    return output;
}

} // namespace hola::dsp
