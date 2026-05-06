// hola/audio/routing.h - Audio routing matrix and bus system
// Connects tracks to buses with configurable send levels and routing topology.
#pragma once

#include "hola/dsp/audio_buffer.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

namespace hola {

// An audio bus (submix destination)
class AudioRoutingBus {
public:
    explicit AudioRoutingBus(std::string name, i32 channels = 2);

    const std::string& name() const { return name_; }
    i32 channels() const { return channels_; }

    // Volume and pan
    f32 volume() const { return volume_; }
    void set_volume(f32 v) { volume_ = v; }
    f32 pan() const { return pan_; }
    void set_pan(f32 p) { pan_ = p; }
    bool is_muted() const { return muted_; }
    void set_muted(bool m) { muted_ = m; }
    bool is_solo() const { return solo_; }
    void set_solo(bool s) { solo_ = s; }

    // Mix a buffer into this bus
    Result<void> mix_in(const dsp::AudioBuffer& source, f32 gain = 1.0f);

    // Get the mixed result
    std::shared_ptr<dsp::AudioBuffer> get_buffer() const { return buffer_; }

    // Clear for next mix cycle
    void clear();

    // Peak/RMS metering
    f32 peak_level(i32 channel) const;
    f32 rms_level(i32 channel) const;

private:
    std::string name_;
    i32 channels_;
    f32 volume_ = 1.0f;
    f32 pan_ = 0.0f;
    bool muted_ = false;
    bool solo_ = false;
    std::shared_ptr<dsp::AudioBuffer> buffer_;
};

// Audio routing: connects tracks to buses
struct AudioRoute {
    std::string source;      // track name
    std::string destination; // bus name
    f32 send_level = 1.0f;
    bool pre_fader = false;
};

class AudioRouter {
public:
    AudioRouter();

    // Create buses
    AudioRoutingBus& add_bus(std::string name, i32 channels = 2);
    AudioRoutingBus* find_bus(std::string_view name);
    const std::vector<std::unique_ptr<AudioRoutingBus>>& buses() const { return buses_; }

    // Master bus (always exists, index 0)
    AudioRoutingBus& master() { return *buses_[0]; }

    // Add routing
    void add_route(AudioRoute route);
    void remove_route(std::string_view source, std::string_view destination);

    // Process: route all sources to their destinations
    Result<void> process(const std::unordered_map<std::string, std::shared_ptr<dsp::AudioBuffer>>& sources);

    // Clear all buses for next cycle
    void clear_all();

    // Get all routes
    const std::vector<AudioRoute>& routes() const { return routes_; }

private:
    std::vector<std::unique_ptr<AudioRoutingBus>> buses_;
    std::vector<AudioRoute> routes_;
};

} // namespace hola
