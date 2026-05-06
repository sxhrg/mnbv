#pragma once
#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/img/image.h"
#include <memory>
#include <vector>

namespace hola::video {

// Represents a single video frame with metadata
class Frame {
public:
    static std::shared_ptr<Frame> create(std::shared_ptr<img::Image> image, i64 frame_number, const Rational& time_base);

    std::shared_ptr<img::Image> image() const { return image_; }
    i64 frame_number() const { return frame_number_; }
    Rational pts() const { return pts_; }
    Rational duration() const { return duration_; }
    const Rational& time_base() const { return time_base_; }

    void set_pts(const Rational& pts) { pts_ = pts; }
    void set_duration(const Rational& dur) { duration_ = dur; }

    // Field order for interlaced content
    enum class FieldOrder { Progressive, TopFirst, BottomFirst };
    FieldOrder field_order() const { return field_order_; }
    void set_field_order(FieldOrder fo) { field_order_ = fo; }

    // Key frame flag
    bool is_keyframe() const { return keyframe_; }
    void set_keyframe(bool kf) { keyframe_ = kf; }

private:
    Frame() = default;
    std::shared_ptr<img::Image> image_;
    i64 frame_number_ = 0;
    Rational pts_;
    Rational duration_;
    Rational time_base_;
    FieldOrder field_order_ = FieldOrder::Progressive;
    bool keyframe_ = false;
};

// Frame sequence - ordered collection of frames
class FrameSequence {
public:
    void add_frame(std::shared_ptr<Frame> frame);
    std::shared_ptr<Frame> frame_at(i32 index) const;
    std::shared_ptr<Frame> frame_at_time(const Rational& time) const;
    i32 frame_count() const;
    Rational duration() const;
    void clear();

private:
    std::vector<std::shared_ptr<Frame>> frames_;
};

} // namespace hola::video
