#include "hola/video/timeline_renderer.h"
#include "hola/rhi/compositor.h"
#include <chrono>

namespace hola::video {

TimelineRenderer::TimelineRenderer(i32 width, i32 height, const Rational& frame_rate)
    : width_(width), height_(height), frame_rate_(frame_rate) {}

void TimelineRenderer::set_source_provider(SourceProvider provider) {
    source_provider_ = std::move(provider);
}

void TimelineRenderer::set_track_effects(i32 track_index, std::shared_ptr<EffectChain> chain) {
    track_effects_[track_index] = std::move(chain);
}

Result<std::shared_ptr<Frame>> TimelineRenderer::render_frame(
    const Sequence& sequence,
    const Rational& time,
    CancelTokenPtr cancel)
{
    auto start = std::chrono::steady_clock::now();

    auto tl = sequence.timeline();
    if (!tl) return Status::invalid_argument("Sequence has no timeline", "video.timeline_renderer");

    const auto& video_tracks = tl->video_tracks();

    // Create compositor
    rhi::Compositor compositor(width_, height_);
    compositor.set_background(0.0f, 0.0f, 0.0f, 1.0f);

    // Render each video track bottom to top
    for (i32 i = 0; i < static_cast<i32>(video_tracks.size()); ++i) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Render cancelled", "video.timeline_renderer");
        }

        auto track = video_tracks[static_cast<size_t>(i)].get();
        if (!track || track->is_muted()) continue;

        auto track_result = render_track(sequence, i, time, cancel);
        if (!track_result.ok()) {
            // Track may simply have no clip at this time; skip it
            continue;
        }

        rhi::CompositeLayer layer;
        layer.image = track_result.value();
        layer.opacity = 1.0f;
        layer.visible = true;
        compositor.add_layer(std::move(layer));
    }

    auto comp_result = compositor.composite(cancel);
    if (!comp_result.ok()) return comp_result.error();

    auto out_image = comp_result.value();

    // Compute frame number from time
    i64 frame_num = time.to_frame(frame_rate_);
    auto out_frame = Frame::create(out_image, frame_num, frame_rate_);
    if (!out_frame) return Status::internal("Failed to create output frame", "video.timeline_renderer");
    out_frame->set_pts(time);
    out_frame->set_duration(frame_rate_);

    auto end = std::chrono::steady_clock::now();
    last_render_ms_ = std::chrono::duration<f64, std::milli>(end - start).count();
    total_render_ms_ += last_render_ms_;
    ++render_count_;

    on_frame_rendered.emit(out_frame);
    return out_frame;
}

Result<std::shared_ptr<Frame>> TimelineRenderer::render_cached(
    const Sequence& sequence,
    const Rational& time,
    CancelTokenPtr cancel)
{
    // Check cache first
    auto cached = cache_.get(time);
    if (cached) return cached;

    // Render on miss
    auto result = render_frame(sequence, time, cancel);
    if (!result.ok()) return result.error();

    // Store in cache
    cache_.put(time, result.value());
    return result.value();
}

f64 TimelineRenderer::average_render_ms() const {
    if (render_count_ == 0) return 0.0;
    return total_render_ms_ / static_cast<f64>(render_count_);
}

Result<std::shared_ptr<img::Image>> TimelineRenderer::render_track(
    const Sequence& sequence, i32 track_index,
    const Rational& time, CancelTokenPtr cancel)
{
    auto tl = sequence.timeline();
    const auto& video_tracks = tl->video_tracks();

    if (track_index < 0 || track_index >= static_cast<i32>(video_tracks.size()))
        return Status::invalid_argument("Track index out of range", "video.timeline_renderer");

    auto track = video_tracks[static_cast<size_t>(track_index)].get();
    if (!track) return Status::not_found("Track is null", "video.timeline_renderer");

    // Find active clip at this time
    auto clip = track->clip_at(time);
    if (!clip) return Status::not_found("No clip at time", "video.timeline_renderer");

    // Compute source time: media_in + (time - clip.in_point)
    Rational source_time = clip->media_in() + (time - clip->in_point());

    // Get source frame via provider
    if (!source_provider_) {
        return Status::failed_precondition("No source provider set", "video.timeline_renderer");
    }

    auto frame_result = source_provider_(clip->media_path(), source_time);
    if (!frame_result.ok()) return frame_result.error();

    auto source_frame = frame_result.value();
    if (!source_frame || !source_frame->image()) {
        return Status::internal("Source provider returned null frame", "video.timeline_renderer");
    }

    auto image = source_frame->image();

    // Apply track effect chain if any
    auto it = track_effects_.find(track_index);
    if (it != track_effects_.end() && it->second) {
        auto fx_result = it->second->process_image(*image, time.to_double(), cancel);
        if (fx_result.ok()) {
            image = fx_result.value();
        }
        // If effect fails, use unprocessed image
    }

    return image;
}

} // namespace hola::video
