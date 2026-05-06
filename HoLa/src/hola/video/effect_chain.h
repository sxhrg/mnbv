#pragma once
#include "hola/video/frame.h"
#include "hola/effects/effect_impl.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include <vector>
#include <memory>
#include <string>

namespace hola::video {

// An effect in the chain with its own parameters
struct ChainedEffect {
    EffectProcessorPtr processor;
    bool enabled = true;
    f32 mix = 1.0f;             // dry/wet mix (0 = bypass, 1 = full effect)
    std::string name;
};

// A chain of effects applied to video frames
class EffectChain {
public:
    EffectChain() = default;

    // Add/remove effects
    void add_effect(EffectProcessorPtr effect, f32 mix = 1.0f);
    void insert_effect(i32 index, EffectProcessorPtr effect, f32 mix = 1.0f);
    void remove_effect(i32 index);
    void move_effect(i32 from, i32 to);
    void set_effect_enabled(i32 index, bool enabled);
    void set_effect_mix(i32 index, f32 mix);

    // Get effects
    const std::vector<ChainedEffect>& effects() const { return effects_; }
    i32 effect_count() const { return static_cast<i32>(effects_.size()); }
    ChainedEffect* effect_at(i32 index);

    // Process a frame through the entire chain
    Result<std::shared_ptr<Frame>> process(
        const Frame& input, f64 time = 0, CancelTokenPtr cancel = nullptr);

    // Process just the image (without frame metadata)
    Result<std::shared_ptr<img::Image>> process_image(
        const img::Image& input, f64 time = 0, CancelTokenPtr cancel = nullptr);

    // Clear all effects
    void clear();

    // Estimate processing time (based on previous runs)
    f64 estimated_process_ms() const { return avg_process_ms_; }

private:
    std::vector<ChainedEffect> effects_;
    f64 avg_process_ms_ = 0;
    i32 process_count_ = 0;
};

} // namespace hola::video
