// hola/compositing/tracker_engine.h - Production tracking engine
// Point tracking over frame sequences, stabilization, and corner-pin transforms.
// Bridges cv::track_points_lk / cv::find_homography with compositing workflows.
#pragma once

#include "hola/img/image.h"
#include "hola/cv/tracker.h"
#include "hola/cv/features.h"
#include "hola/algo/vec.h"
#include "hola/algo/matrix.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <vector>
#include <memory>
#include <string>
#include <unordered_map>

namespace hola {

// A tracked point over time
struct TrackPoint {
    algo::Vec2 position;
    f32 confidence = 0;
    bool is_keyframe = false;   // manually placed
};

// A track (sequence of tracked positions)
class Track {
public:
    explicit Track(std::string name);

    const std::string& name() const { return name_; }

    void set_point(i64 frame, TrackPoint point);
    const TrackPoint* point_at(i64 frame) const;

    // Get interpolated position at any frame
    algo::Vec2 position_at(i64 frame) const;

    // Frame range
    i64 first_frame() const;
    i64 last_frame() const;
    i32 point_count() const;

    // Average confidence
    f32 average_confidence() const;

    // Get all frames with data
    std::vector<i64> frames() const;

private:
    std::string name_;
    std::unordered_map<i64, TrackPoint> points_;
};

// Tracking engine
class TrackerEngine {
public:
    TrackerEngine() = default;

    // Create a new track at a position on a specific frame
    Track& create_track(std::string name, i64 start_frame, algo::Vec2 position);

    // Track forward/backward from current position
    Result<void> track_forward(
        const std::string& track_name,
        const std::vector<std::shared_ptr<img::Image>>& frames,
        i64 start_frame,
        i32 num_frames,
        const cv::LKParams& params = {});

    Result<void> track_backward(
        const std::string& track_name,
        const std::vector<std::shared_ptr<img::Image>>& frames,
        i64 start_frame,
        i32 num_frames,
        const cv::LKParams& params = {});

    // Get all tracks
    const std::vector<Track>& tracks() const { return tracks_; }
    Track* find_track(const std::string& name);

    // Compute stabilization transform from tracks
    Result<algo::Mat3> compute_stabilize_transform(
        const std::vector<std::string>& track_names,
        i64 reference_frame,
        i64 current_frame) const;

    // Compute corner pin from 4 tracks
    Result<algo::Mat3> compute_corner_pin(
        const std::string& tl, const std::string& tr,
        const std::string& bl, const std::string& br,
        i64 reference_frame, i64 current_frame) const;

    void remove_track(const std::string& name);
    void clear();

    // Signals
    Signal<std::string, i64> on_track_updated; // track_name, frame

private:
    std::vector<Track> tracks_;
};

} // namespace hola
