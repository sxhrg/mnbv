#pragma once

#include "hola/core/geometry2d.h"
#include "hola/core/types.h"

#include <array>
#include <cstddef>
#include <span>
#include <utility>

namespace hola::cv {

enum class BodyKeypoint : i32 {
    Nose = 0,
    LeftEye,
    RightEye,
    LeftEar,
    RightEar,
    LeftShoulder,
    RightShoulder,
    LeftElbow,
    RightElbow,
    LeftWrist,
    RightWrist,
    LeftHip,
    RightHip,
    LeftKnee,
    RightKnee,
    LeftAnkle,
    RightAnkle,
    Count
};

inline constexpr i32 kBodyKeypointCount = static_cast<i32>(BodyKeypoint::Count);

struct PosePoint {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 confidence = 0.0f;
    bool visible = false;
};

struct PoseResult {
    std::array<PosePoint, static_cast<std::size_t>(kBodyKeypointCount)> keypoints{};
    f32 score = 0.0f;

    [[nodiscard]] geo::Rect2f bounding_box() const;
    [[nodiscard]] bool is_valid() const;
};

struct PoseSkeleton {
    static std::span<const std::pair<BodyKeypoint, BodyKeypoint>> connections();
};

PoseResult interpolate_pose(const PoseResult& a, const PoseResult& b, f32 t);

} // namespace hola::cv
