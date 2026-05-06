#include "hola/cv/pose_keypoints.h"

#include "hola/core/scalar_math.h"

#include <algorithm>
#include <limits>

namespace hola::cv {

static_assert(kBodyKeypointCount == 17);

geo::Rect2f PoseResult::bounding_box() const {
    f32 min_x = std::numeric_limits<f32>::max();
    f32 min_y = std::numeric_limits<f32>::max();
    f32 max_x = std::numeric_limits<f32>::lowest();
    f32 max_y = std::numeric_limits<f32>::lowest();
    bool any_visible = false;

    for (const auto& point : keypoints) {
        if (!point.visible) {
            continue;
        }

        any_visible = true;
        min_x = std::min(min_x, point.x);
        min_y = std::min(min_y, point.y);
        max_x = std::max(max_x, point.x);
        max_y = std::max(max_y, point.y);
    }

    if (!any_visible) {
        return geo::Rect2f(0.0f, 0.0f, 0.0f, 0.0f);
    }

    return geo::Rect2f(min_x, min_y, max_x - min_x, max_y - min_y);
}

bool PoseResult::is_valid() const {
    i32 visible_count = 0;
    for (const auto& point : keypoints) {
        if (point.visible) {
            ++visible_count;
        }
    }
    return visible_count >= 5;
}

std::span<const std::pair<BodyKeypoint, BodyKeypoint>> PoseSkeleton::connections() {
    using BK = BodyKeypoint;
    static constexpr std::pair<BodyKeypoint, BodyKeypoint> kConnections[] = {
        {BK::Nose, BK::LeftEye},
        {BK::Nose, BK::RightEye},
        {BK::LeftEye, BK::LeftEar},
        {BK::RightEye, BK::RightEar},
        {BK::Nose, BK::LeftShoulder},
        {BK::Nose, BK::RightShoulder},
        {BK::LeftShoulder, BK::LeftElbow},
        {BK::LeftElbow, BK::LeftWrist},
        {BK::RightShoulder, BK::RightElbow},
        {BK::RightElbow, BK::RightWrist},
        {BK::LeftShoulder, BK::LeftHip},
        {BK::RightShoulder, BK::RightHip},
        {BK::LeftHip, BK::LeftKnee},
        {BK::LeftKnee, BK::LeftAnkle},
        {BK::RightHip, BK::RightKnee},
        {BK::RightKnee, BK::RightAnkle},
        {BK::LeftHip, BK::RightHip},
        {BK::LeftShoulder, BK::RightShoulder},
    };
    return std::span<const std::pair<BodyKeypoint, BodyKeypoint>>(kConnections);
}

PoseResult interpolate_pose(const PoseResult& a, const PoseResult& b, f32 t) {
    const f32 alpha = math::clamp(t, 0.0f, 1.0f);

    PoseResult result;
    result.score = math::lerp(a.score, b.score, alpha);

    for (i32 index = 0; index < kBodyKeypointCount; ++index) {
        const auto& point_a = a.keypoints[static_cast<std::size_t>(index)];
        const auto& point_b = b.keypoints[static_cast<std::size_t>(index)];
        auto& out = result.keypoints[static_cast<std::size_t>(index)];

        out.x = math::lerp(point_a.x, point_b.x, alpha);
        out.y = math::lerp(point_a.y, point_b.y, alpha);
        out.confidence = math::lerp(point_a.confidence, point_b.confidence, alpha);
        out.visible = point_a.visible && point_b.visible;
    }

    return result;
}

} // namespace hola::cv
