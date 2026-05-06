#pragma once

#include "hola/core/geometry2d.h"
#include "hola/core/types.h"

#include <span>
#include <utility>
#include <vector>

namespace hola::cv {

struct Keypoint {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 scale = 1.0f;
    f32 angle = 0.0f;
    f32 response = 0.0f;
    i32 octave = 0;
};

struct FeatureDescriptor {
    std::vector<u8> data;

    [[nodiscard]] i32 size() const { return static_cast<i32>(data.size()); }
};

void harris_corners(const f32* gray,
                    i32 width,
                    i32 height,
                    f32 threshold,
                    std::vector<Keypoint>& out);

void non_max_suppression(std::vector<Keypoint>& points, f32 radius);

std::vector<std::pair<i32, i32>> match_descriptors_bruteforce(
    std::span<const FeatureDescriptor> a,
    std::span<const FeatureDescriptor> b);

} // namespace hola::cv
