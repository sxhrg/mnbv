// hola/audio/routing.cpp - Audio routing matrix and bus system implementation
#include "hola/audio/routing.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace hola {

// ============================================================================
// AudioRoutingBus
// ============================================================================

AudioRoutingBus::AudioRoutingBus(std::string name, i32 channels)
    : name_(std::move(name))
    , channels_(channels) {}

Result<void> AudioRoutingBus::mix_in(const dsp::AudioBuffer& source, f32 gain) {
    if (source.channels() <= 0 || source.sample_count() <= 0) {
        return Status::invalid_argument("empty source buffer", "routing");
    }

    // Lazy-create the internal buffer on first mix_in, matching source dimensions
    if (!buffer_ || buffer_->sample_count() != source.sample_count() ||
        buffer_->sample_rate() != source.sample_rate()) {
        buffer_ = dsp::AudioBuffer::create(channels_, source.sample_count(), source.sample_rate());
        if (!buffer_) {
            return Status::internal("failed to allocate bus buffer", "routing");
        }
    }

    const f32 effective_gain = muted_ ? 0.0f : gain * volume_;

    // Mix source into bus buffer (channel-matched or down/up-mix)
    const i32 src_ch = source.channels();
    const i32 dst_ch = channels_;
    const i32 frames = source.sample_count();

    const f32* src = source.data();
    f32* dst = buffer_->data();

    for (i32 f = 0; f < frames; ++f) {
        for (i32 dc = 0; dc < dst_ch; ++dc) {
            // Map destination channel to source channel (wrap if fewer source channels)
            const i32 sc = dc < src_ch ? dc : dc % src_ch;
            const f32 s = src[f * src_ch + sc];

            // Apply pan for stereo buses
            f32 pan_gain = 1.0f;
            if (dst_ch == 2) {
                // Equal-power pan: pan_ in [-1, 1]
                constexpr f32 kPi4 = 0.7853981633974483f; // pi/4
                const f32 angle = (pan_ + 1.0f) * kPi4;
                pan_gain = (dc == 0) ? std::cos(angle) : std::sin(angle);
            }

            dst[f * dst_ch + dc] += s * effective_gain * pan_gain;
        }
    }

    return {};
}

void AudioRoutingBus::clear() {
    if (buffer_) {
        buffer_->clear();
    }
}

f32 AudioRoutingBus::peak_level(i32 channel) const {
    if (!buffer_ || channel < 0 || channel >= channels_) {
        return 0.0f;
    }
    f32 peak = 0.0f;
    const i32 frames = buffer_->sample_count();
    for (i32 f = 0; f < frames; ++f) {
        peak = std::max(peak, std::abs(buffer_->sample(channel, f)));
    }
    return peak;
}

f32 AudioRoutingBus::rms_level(i32 channel) const {
    if (!buffer_ || channel < 0 || channel >= channels_) {
        return 0.0f;
    }
    f64 sum = 0.0;
    const i32 frames = buffer_->sample_count();
    for (i32 f = 0; f < frames; ++f) {
        const f64 s = buffer_->sample(channel, f);
        sum += s * s;
    }
    return frames > 0 ? static_cast<f32>(std::sqrt(sum / frames)) : 0.0f;
}

// ============================================================================
// AudioRouter
// ============================================================================

AudioRouter::AudioRouter() {
    // Always create a master bus at index 0
    buses_.push_back(std::make_unique<AudioRoutingBus>("Master", 2));
}

AudioRoutingBus& AudioRouter::add_bus(std::string name, i32 channels) {
    buses_.push_back(std::make_unique<AudioRoutingBus>(std::move(name), channels));
    return *buses_.back();
}

AudioRoutingBus* AudioRouter::find_bus(std::string_view name) {
    for (auto& bus : buses_) {
        if (bus->name() == name) {
            return bus.get();
        }
    }
    return nullptr;
}

void AudioRouter::add_route(AudioRoute route) {
    routes_.push_back(std::move(route));
}

void AudioRouter::remove_route(std::string_view source, std::string_view destination) {
    routes_.erase(
        std::remove_if(routes_.begin(), routes_.end(),
            [&](const AudioRoute& r) {
                return r.source == source && r.destination == destination;
            }),
        routes_.end());
}

Result<void> AudioRouter::process(
    const std::unordered_map<std::string, std::shared_ptr<dsp::AudioBuffer>>& sources) {

    // Clear all buses before mixing
    clear_all();

    // Check if any bus is soloed
    bool any_solo = false;
    for (auto& bus : buses_) {
        if (bus->is_solo()) {
            any_solo = true;
            break;
        }
    }

    // Route each source to its destination bus(es) per the routing table
    for (const auto& route : routes_) {
        auto src_it = sources.find(route.source);
        if (src_it == sources.end() || !src_it->second) {
            continue; // source not available this cycle
        }

        AudioRoutingBus* dest = find_bus(route.destination);
        if (!dest) {
            continue; // destination bus doesn't exist
        }

        // If solo mode is active, skip non-soloed buses
        if (any_solo && !dest->is_solo()) {
            continue;
        }

        auto result = dest->mix_in(*src_it->second, route.send_level);
        if (!result.ok()) {
            return result;
        }
    }

    // Also mix every routed source into the master bus (index 0) unless
    // the route already targets master explicitly.
    auto& master_bus = *buses_[0];
    for (const auto& [name, buf] : sources) {
        if (!buf) continue;

        // Check if this source has any explicit route to master
        bool has_master_route = false;
        for (const auto& route : routes_) {
            if (route.source == name && route.destination == master_bus.name()) {
                has_master_route = true;
                break;
            }
        }

        // If no explicit master route, mix into master at unity
        if (!has_master_route) {
            auto result = master_bus.mix_in(*buf, 1.0f);
            if (!result.ok()) {
                return result;
            }
        }
    }

    return {};
}

void AudioRouter::clear_all() {
    for (auto& bus : buses_) {
        bus->clear();
    }
}

} // namespace hola
