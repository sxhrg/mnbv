#pragma once
#include "hola/video/frame.h"
#include "hola/video/frame_cache.h"
#include "hola/video/effect_chain.h"
#include "hola/timeline/sequence.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include <memory>
#include <functional>
#include <unordered_map>

namespace hola::video {

// Source frame provider (given media_id + time, returns a frame)
using SourceProvider = std::function<Result<std::shared_ptr<Frame>>(
    std::string_view media_id, const Rational& source_time)>;

// Renders frames from a timeline sequence
class TimelineRenderer {
public:
    TimelineRenderer(i32 width, i32 height, const Rational& frame_rate);

    // Set the source provider
    void set_source_provider(SourceProvider provider);

    // Set effect chains per track
    void set_track_effects(i32 track_index, std::shared_ptr<EffectChain> chain);

    // Render a single frame at a timeline time
    Result<std::shared_ptr<Frame>> render_frame(
        const Sequence& sequence,
        const Rational& time,
        CancelTokenPtr cancel = nullptr);

    // Render with caching
    Result<std::shared_ptr<Frame>> render_cached(
        const Sequence& sequence,
        const Rational& time,
        CancelTokenPtr cancel = nullptr);

    // Cache management
    FrameCache& cache() { return cache_; }
    void invalidate_cache() { cache_.clear(); }

    // Resolution
    i32 width() const { return width_; }
    i32 height() const { return height_; }
    const Rational& frame_rate() const { return frame_rate_; }

    // Stats
    f64 last_render_ms() const { return last_render_ms_; }
    f64 average_render_ms() const;

    Signal<std::shared_ptr<Frame>> on_frame_rendered;

private:
    i32 width_, height_;
    Rational frame_rate_;
    SourceProvider source_provider_;
    FrameCache cache_;
    std::unordered_map<i32, std::shared_ptr<EffectChain>> track_effects_;

    f64 last_render_ms_ = 0;
    f64 total_render_ms_ = 0;
    i64 render_count_ = 0;

    // Render a single track at a time
    Result<std::shared_ptr<img::Image>> render_track(
        const Sequence& sequence, i32 track_index,
        const Rational& time, CancelTokenPtr cancel);
};

} // namespace hola::video
