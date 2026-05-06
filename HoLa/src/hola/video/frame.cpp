#include "hola/video/frame.h"

namespace hola::video {

std::shared_ptr<Frame> Frame::create(std::shared_ptr<img::Image> image, i64 frame_number, const Rational& time_base) {
    if (!image) return nullptr;

    auto frame = std::shared_ptr<Frame>(new Frame());
    frame->image_ = std::move(image);
    frame->frame_number_ = frame_number;
    frame->time_base_ = time_base;
    frame->pts_ = Rational::from_frame(frame_number, time_base);
    frame->duration_ = time_base;
    return frame;
}

void FrameSequence::add_frame(std::shared_ptr<Frame> frame) {
    if (frame) {
        frames_.push_back(std::move(frame));
    }
}

std::shared_ptr<Frame> FrameSequence::frame_at(i32 index) const {
    if (index < 0 || index >= static_cast<i32>(frames_.size()))
        return nullptr;
    return frames_[static_cast<size_t>(index)];
}

std::shared_ptr<Frame> FrameSequence::frame_at_time(const Rational& time) const {
    if (frames_.empty()) return nullptr;

    // Find the frame whose pts is closest to the requested time
    std::shared_ptr<Frame> best = frames_[0];
    auto best_diff = (time - best->pts()).to_double();
    if (best_diff < 0.0) best_diff = -best_diff;

    for (size_t i = 1; i < frames_.size(); ++i) {
        auto diff = (time - frames_[i]->pts()).to_double();
        if (diff < 0.0) diff = -diff;
        if (diff < best_diff) {
            best_diff = diff;
            best = frames_[i];
        }
    }
    return best;
}

i32 FrameSequence::frame_count() const {
    return static_cast<i32>(frames_.size());
}

Rational FrameSequence::duration() const {
    if (frames_.empty()) return Rational(0);

    // Duration = last frame pts + last frame duration - first frame pts
    const auto& first = frames_.front();
    const auto& last = frames_.back();
    return (last->pts() + last->duration()) - first->pts();
}

void FrameSequence::clear() {
    frames_.clear();
}

} // namespace hola::video
