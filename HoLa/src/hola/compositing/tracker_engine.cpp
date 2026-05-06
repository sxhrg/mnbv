// hola/compositing/tracker_engine.cpp - Production tracking engine implementation
#include "hola/compositing/tracker_engine.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace hola {

// ============================================================
// Track
// ============================================================

Track::Track(std::string name) : name_(std::move(name)) {}

void Track::set_point(i64 frame, TrackPoint point) {
    points_[frame] = point;
}

const TrackPoint* Track::point_at(i64 frame) const {
    auto it = points_.find(frame);
    return (it != points_.end()) ? &it->second : nullptr;
}

algo::Vec2 Track::position_at(i64 frame) const {
    if (points_.empty()) return {0, 0};

    // Exact match
    auto it = points_.find(frame);
    if (it != points_.end()) return it->second.position;

    // Need sorted frames for interpolation
    auto sorted = frames();
    if (sorted.empty()) return {0, 0};
    if (sorted.size() == 1) return points_.at(sorted[0]).position;

    // Clamp to range
    if (frame <= sorted.front()) return points_.at(sorted.front()).position;
    if (frame >= sorted.back()) return points_.at(sorted.back()).position;

    // Find surrounding frames
    auto upper = std::lower_bound(sorted.begin(), sorted.end(), frame);
    if (upper == sorted.end()) return points_.at(sorted.back()).position;
    if (upper == sorted.begin()) return points_.at(sorted.front()).position;

    auto lower = std::prev(upper);
    i64 f0 = *lower;
    i64 f1 = *upper;

    const auto& p0 = points_.at(f0);
    const auto& p1 = points_.at(f1);

    f32 t = (f1 != f0) ? static_cast<f32>(frame - f0) / static_cast<f32>(f1 - f0) : 0.0f;
    return p0.position.lerp(p1.position, t);
}

i64 Track::first_frame() const {
    if (points_.empty()) return 0;
    i64 mn = points_.begin()->first;
    for (const auto& [f, _] : points_) mn = std::min(mn, f);
    return mn;
}

i64 Track::last_frame() const {
    if (points_.empty()) return 0;
    i64 mx = points_.begin()->first;
    for (const auto& [f, _] : points_) mx = std::max(mx, f);
    return mx;
}

i32 Track::point_count() const {
    return static_cast<i32>(points_.size());
}

f32 Track::average_confidence() const {
    if (points_.empty()) return 0;
    f32 sum = 0;
    for (const auto& [_, pt] : points_) sum += pt.confidence;
    return sum / static_cast<f32>(points_.size());
}

std::vector<i64> Track::frames() const {
    std::vector<i64> result;
    result.reserve(points_.size());
    for (const auto& [f, _] : points_) result.push_back(f);
    std::sort(result.begin(), result.end());
    return result;
}

// ============================================================
// TrackerEngine
// ============================================================

Track& TrackerEngine::create_track(std::string name, i64 start_frame, algo::Vec2 position) {
    tracks_.emplace_back(std::move(name));
    auto& track = tracks_.back();
    TrackPoint pt;
    pt.position = position;
    pt.confidence = 1.0f;
    pt.is_keyframe = true;
    track.set_point(start_frame, pt);
    return track;
}

Track* TrackerEngine::find_track(const std::string& name) {
    for (auto& t : tracks_)
        if (t.name() == name) return &t;
    return nullptr;
}

Result<void> TrackerEngine::track_forward(
    const std::string& track_name,
    const std::vector<std::shared_ptr<img::Image>>& frames,
    i64 start_frame,
    i32 num_frames,
    const cv::LKParams& params)
{
    Track* track = find_track(track_name);
    if (!track)
        return Status::not_found("Track not found: " + track_name, "tracker_engine");

    const TrackPoint* start_pt = track->point_at(start_frame);
    if (!start_pt)
        return Status::failed_precondition(
            "No point at start frame " + std::to_string(start_frame), "tracker_engine");

    // start_frame is an index into the frames vector
    i64 frame_idx = start_frame;
    algo::Vec2 current_pos = start_pt->position;

    for (i32 step = 0; step < num_frames; ++step) {
        i64 prev_idx = frame_idx;
        i64 next_idx = frame_idx + 1;

        if (prev_idx < 0 || prev_idx >= static_cast<i64>(frames.size()) ||
            next_idx < 0 || next_idx >= static_cast<i64>(frames.size()))
            break;

        if (!frames[prev_idx] || !frames[next_idx]) break;

        std::vector<algo::Vec2> pts = {current_pos};
        auto result = cv::track_points_lk(*frames[prev_idx], *frames[next_idx], pts, params);
        if (!result.ok()) break;

        const auto& tracked = result.value();
        if (tracked.empty() || tracked[0].status != cv::TrackStatus::Tracked) break;

        current_pos = tracked[0].position;
        frame_idx = next_idx;

        TrackPoint tp;
        tp.position = current_pos;
        tp.confidence = 1.0f - std::min(1.0f, tracked[0].error / 100.0f);
        tp.is_keyframe = false;
        track->set_point(frame_idx, tp);

        on_track_updated.emit(track_name, frame_idx);
    }

    return Result<void>{};
}

Result<void> TrackerEngine::track_backward(
    const std::string& track_name,
    const std::vector<std::shared_ptr<img::Image>>& frames,
    i64 start_frame,
    i32 num_frames,
    const cv::LKParams& params)
{
    Track* track = find_track(track_name);
    if (!track)
        return Status::not_found("Track not found: " + track_name, "tracker_engine");

    const TrackPoint* start_pt = track->point_at(start_frame);
    if (!start_pt)
        return Status::failed_precondition(
            "No point at start frame " + std::to_string(start_frame), "tracker_engine");

    i64 frame_idx = start_frame;
    algo::Vec2 current_pos = start_pt->position;

    for (i32 step = 0; step < num_frames; ++step) {
        i64 prev_idx = frame_idx;
        i64 next_idx = frame_idx - 1;

        if (prev_idx < 0 || prev_idx >= static_cast<i64>(frames.size()) ||
            next_idx < 0 || next_idx >= static_cast<i64>(frames.size()))
            break;

        if (!frames[prev_idx] || !frames[next_idx]) break;

        std::vector<algo::Vec2> pts = {current_pos};
        auto result = cv::track_points_lk(*frames[prev_idx], *frames[next_idx], pts, params);
        if (!result.ok()) break;

        const auto& tracked = result.value();
        if (tracked.empty() || tracked[0].status != cv::TrackStatus::Tracked) break;

        current_pos = tracked[0].position;
        frame_idx = next_idx;

        TrackPoint tp;
        tp.position = current_pos;
        tp.confidence = 1.0f - std::min(1.0f, tracked[0].error / 100.0f);
        tp.is_keyframe = false;
        track->set_point(frame_idx, tp);

        on_track_updated.emit(track_name, frame_idx);
    }

    return Result<void>{};
}

Result<algo::Mat3> TrackerEngine::compute_stabilize_transform(
    const std::vector<std::string>& track_names,
    i64 reference_frame,
    i64 current_frame) const
{
    if (track_names.empty())
        return Status::invalid_argument("No tracks specified", "tracker_engine");

    // Compute average motion of all tracks between reference and current frame
    f32 total_dx = 0, total_dy = 0;
    i32 count = 0;

    for (const auto& name : track_names) {
        const Track* track = nullptr;
        for (const auto& t : tracks_)
            if (t.name() == name) { track = &t; break; }
        if (!track) continue;

        algo::Vec2 ref_pos = track->position_at(reference_frame);
        algo::Vec2 cur_pos = track->position_at(current_frame);

        total_dx += (cur_pos.x - ref_pos.x);
        total_dy += (cur_pos.y - ref_pos.y);
        ++count;
    }

    if (count == 0)
        return Status::not_found("No valid tracks found", "tracker_engine");

    f32 avg_dx = total_dx / static_cast<f32>(count);
    f32 avg_dy = total_dy / static_cast<f32>(count);

    // Return inverse translation matrix (to stabilize, we undo the motion)
    return algo::Mat3::translation(-avg_dx, -avg_dy);
}

Result<algo::Mat3> TrackerEngine::compute_corner_pin(
    const std::string& tl, const std::string& tr,
    const std::string& bl, const std::string& br,
    i64 reference_frame, i64 current_frame) const
{
    // Find all 4 tracks
    const Track* tracks[4] = {nullptr, nullptr, nullptr, nullptr};
    const std::string* names[4] = {&tl, &tr, &bl, &br};

    for (const auto& t : tracks_) {
        for (i32 i = 0; i < 4; ++i) {
            if (t.name() == *names[i]) tracks[i] = &t;
        }
    }

    for (i32 i = 0; i < 4; ++i) {
        if (!tracks[i])
            return Status::not_found("Track not found: " + *names[i], "tracker_engine");
    }

    // Get positions at reference and current frames
    std::vector<algo::Vec2> src_points(4);
    std::vector<algo::Vec2> dst_points(4);

    for (i32 i = 0; i < 4; ++i) {
        src_points[i] = tracks[i]->position_at(reference_frame);
        dst_points[i] = tracks[i]->position_at(current_frame);
    }

    // Compute homography using cv::find_homography
    auto result = cv::find_homography(src_points, dst_points);
    if (!result.ok()) return result.error();

    return result.value().matrix;
}

void TrackerEngine::remove_track(const std::string& name) {
    tracks_.erase(
        std::remove_if(tracks_.begin(), tracks_.end(),
            [&name](const Track& t) { return t.name() == name; }),
        tracks_.end());
}

void TrackerEngine::clear() {
    tracks_.clear();
}

} // namespace hola
