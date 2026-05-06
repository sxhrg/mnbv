#include "hola/video/effect_chain.h"
#include "hola/img/blend.h"
#include <algorithm>
#include <chrono>

namespace hola::video {

void EffectChain::add_effect(EffectProcessorPtr effect, f32 mix) {
    if (!effect) return;
    ChainedEffect ce;
    ce.processor = std::move(effect);
    ce.mix = mix;
    ce.name = ce.processor->display_name();
    effects_.push_back(std::move(ce));
}

void EffectChain::insert_effect(i32 index, EffectProcessorPtr effect, f32 mix) {
    if (!effect) return;
    index = std::clamp(index, 0, static_cast<i32>(effects_.size()));
    ChainedEffect ce;
    ce.processor = std::move(effect);
    ce.mix = mix;
    ce.name = ce.processor->display_name();
    effects_.insert(effects_.begin() + index, std::move(ce));
}

void EffectChain::remove_effect(i32 index) {
    if (index < 0 || index >= static_cast<i32>(effects_.size())) return;
    effects_.erase(effects_.begin() + index);
}

void EffectChain::move_effect(i32 from, i32 to) {
    i32 count = static_cast<i32>(effects_.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) return;
    auto item = std::move(effects_[static_cast<size_t>(from)]);
    effects_.erase(effects_.begin() + from);
    effects_.insert(effects_.begin() + to, std::move(item));
}

void EffectChain::set_effect_enabled(i32 index, bool enabled) {
    if (index < 0 || index >= static_cast<i32>(effects_.size())) return;
    effects_[static_cast<size_t>(index)].enabled = enabled;
}

void EffectChain::set_effect_mix(i32 index, f32 mix) {
    if (index < 0 || index >= static_cast<i32>(effects_.size())) return;
    effects_[static_cast<size_t>(index)].mix = mix;
}

ChainedEffect* EffectChain::effect_at(i32 index) {
    if (index < 0 || index >= static_cast<i32>(effects_.size())) return nullptr;
    return &effects_[static_cast<size_t>(index)];
}

Result<std::shared_ptr<img::Image>> EffectChain::process_image(
    const img::Image& input, f64 time, CancelTokenPtr cancel)
{
    if (effects_.empty()) {
        return input.clone();
    }

    auto start = std::chrono::steady_clock::now();

    std::shared_ptr<img::Image> current = input.clone();
    if (!current) return Status::internal("Failed to clone input image", "video.effect_chain");

    for (auto& ce : effects_) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Effect chain processing cancelled", "video.effect_chain");
        }

        if (!ce.enabled || !ce.processor) continue;

        // mix == 0 means full bypass
        if (ce.mix <= 0.0f) continue;

        auto result = ce.processor->process(*current, time);
        if (!result.ok()) return result.error();
        auto processed = result.value();

        if (ce.mix >= 1.0f) {
            // Full wet
            current = std::move(processed);
        } else {
            // Blend dry/wet: blend(dry, wet, Normal, mix)
            auto blend_result = img::blend(*current, *processed, img::BlendMode::Normal, ce.mix);
            if (!blend_result.ok()) return blend_result.error();
            current = blend_result.value();
        }
    }

    auto end = std::chrono::steady_clock::now();
    f64 ms = std::chrono::duration<f64, std::milli>(end - start).count();
    ++process_count_;
    avg_process_ms_ += (ms - avg_process_ms_) / static_cast<f64>(process_count_);

    return current;
}

Result<std::shared_ptr<Frame>> EffectChain::process(
    const Frame& input, f64 time, CancelTokenPtr cancel)
{
    auto img = input.image();
    if (!img) return Status::invalid_argument("Frame has no image", "video.effect_chain");

    auto result = process_image(*img, time, cancel);
    if (!result.ok()) return result.error();

    auto out_frame = Frame::create(result.value(), input.frame_number(), input.time_base());
    if (!out_frame) return Status::internal("Failed to create output frame", "video.effect_chain");
    out_frame->set_pts(input.pts());
    out_frame->set_duration(input.duration());
    out_frame->set_keyframe(input.is_keyframe());
    out_frame->set_field_order(input.field_order());
    return out_frame;
}

void EffectChain::clear() {
    effects_.clear();
    avg_process_ms_ = 0;
    process_count_ = 0;
}

} // namespace hola::video
