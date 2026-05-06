#include "hola/cv/feature_detect.h"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <limits>

namespace hola::cv {

namespace {

[[nodiscard]] f32 read_px(const f32* gray, i32 width, i32 height, i32 x, i32 y) {
    x = std::clamp(x, 0, width - 1);
    y = std::clamp(y, 0, height - 1);
    return gray[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + x];
}

[[nodiscard]] i32 hamming_distance(const u8* a, const u8* b, i32 length) {
    i32 distance = 0;
    for (i32 index = 0; index < length; ++index) {
        u8 value = a[index] ^ b[index];
        while (value != 0) {
            value &= static_cast<u8>(value - 1);
            ++distance;
        }
    }
    return distance;
}

} // namespace

void harris_corners(const f32* gray, i32 width, i32 height, f32 threshold, std::vector<Keypoint>& out) {
    out.clear();
    if (gray == nullptr || width < 3 || height < 3) {
        return;
    }

    std::vector<f32> grad_x(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0.0f);
    std::vector<f32> grad_y(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0.0f);

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const f32 gx = -read_px(gray, width, height, x - 1, y - 1) +
                           read_px(gray, width, height, x + 1, y - 1) -
                           2.0f * read_px(gray, width, height, x - 1, y) +
                           2.0f * read_px(gray, width, height, x + 1, y) -
                           read_px(gray, width, height, x - 1, y + 1) +
                           read_px(gray, width, height, x + 1, y + 1);

            const f32 gy = -read_px(gray, width, height, x - 1, y - 1) -
                           2.0f * read_px(gray, width, height, x, y - 1) -
                           read_px(gray, width, height, x + 1, y - 1) +
                           read_px(gray, width, height, x - 1, y + 1) +
                           2.0f * read_px(gray, width, height, x, y + 1) +
                           read_px(gray, width, height, x + 1, y + 1);

            const std::size_t index =
                static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + x;
            grad_x[index] = gx;
            grad_y[index] = gy;
        }
    }

    constexpr f32 kGaussian3x3[9] = {
        1.0f / 16.0f, 2.0f / 16.0f, 1.0f / 16.0f,
        2.0f / 16.0f, 4.0f / 16.0f, 2.0f / 16.0f,
        1.0f / 16.0f, 2.0f / 16.0f, 1.0f / 16.0f,
    };
    constexpr f32 kHarrisK = 0.04f;

    std::vector<f32> response(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0.0f);

    for (i32 y = 1; y < height - 1; ++y) {
        for (i32 x = 1; x < width - 1; ++x) {
            f32 sxx = 0.0f;
            f32 syy = 0.0f;
            f32 sxy = 0.0f;
            i32 kernel_index = 0;

            for (i32 dy = -1; dy <= 1; ++dy) {
                for (i32 dx = -1; dx <= 1; ++dx) {
                    const std::size_t index = static_cast<std::size_t>(y + dy) *
                                                  static_cast<std::size_t>(width) +
                                              (x + dx);
                    const f32 weight = kGaussian3x3[kernel_index++];
                    const f32 ix = grad_x[index];
                    const f32 iy = grad_y[index];
                    sxx += weight * ix * ix;
                    syy += weight * iy * iy;
                    sxy += weight * ix * iy;
                }
            }

            const f32 det = sxx * syy - sxy * sxy;
            const f32 trace = sxx + syy;
            response[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + x] =
                det - kHarrisK * trace * trace;
        }
    }

    for (i32 y = 1; y < height - 1; ++y) {
        for (i32 x = 1; x < width - 1; ++x) {
            const f32 value =
                response[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + x];
            if (value <= threshold) {
                continue;
            }

            bool is_local_maximum = true;
            for (i32 dy = -1; dy <= 1 && is_local_maximum; ++dy) {
                for (i32 dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dy == 0) {
                        continue;
                    }
                    const f32 neighbor =
                        response[static_cast<std::size_t>(y + dy) *
                                     static_cast<std::size_t>(width) +
                                 (x + dx)];
                    if (neighbor >= value) {
                        is_local_maximum = false;
                        break;
                    }
                }
            }

            if (!is_local_maximum) {
                continue;
            }

            Keypoint keypoint;
            keypoint.x = static_cast<f32>(x);
            keypoint.y = static_cast<f32>(y);
            keypoint.response = value;
            out.push_back(keypoint);
        }
    }

    std::sort(out.begin(), out.end(), [](const Keypoint& lhs, const Keypoint& rhs) {
        return lhs.response > rhs.response;
    });
}

void non_max_suppression(std::vector<Keypoint>& points, f32 radius) {
    if (points.empty() || radius <= 0.0f) {
        return;
    }

    std::sort(points.begin(), points.end(), [](const Keypoint& lhs, const Keypoint& rhs) {
        return lhs.response > rhs.response;
    });

    const f32 radius_sq = radius * radius;
    std::vector<u8> suppressed(points.size(), 0);
    std::vector<Keypoint> filtered;
    filtered.reserve(points.size());

    for (std::size_t i = 0; i < points.size(); ++i) {
        if (suppressed[i] != 0) {
            continue;
        }

        filtered.push_back(points[i]);
        for (std::size_t j = i + 1; j < points.size(); ++j) {
            if (suppressed[j] != 0) {
                continue;
            }

            const f32 dx = points[j].x - points[i].x;
            const f32 dy = points[j].y - points[i].y;
            if (dx * dx + dy * dy < radius_sq) {
                suppressed[j] = 1;
            }
        }
    }

    points = std::move(filtered);
}

std::vector<std::pair<i32, i32>> match_descriptors_bruteforce(
    std::span<const FeatureDescriptor> a,
    std::span<const FeatureDescriptor> b) {
    std::vector<std::pair<i32, i32>> matches;
    if (a.empty() || b.empty()) {
        return matches;
    }

    for (i32 i = 0; i < static_cast<i32>(a.size()); ++i) {
        i32 best_index = -1;
        i32 best_distance = std::numeric_limits<i32>::max();
        i32 second_distance = std::numeric_limits<i32>::max();

        for (i32 j = 0; j < static_cast<i32>(b.size()); ++j) {
            if (a[static_cast<std::size_t>(i)].size() !=
                    b[static_cast<std::size_t>(j)].size() ||
                a[static_cast<std::size_t>(i)].size() == 0) {
                continue;
            }

            const i32 distance =
                hamming_distance(a[static_cast<std::size_t>(i)].data.data(),
                                 b[static_cast<std::size_t>(j)].data.data(),
                                 a[static_cast<std::size_t>(i)].size());
            if (distance < best_distance) {
                second_distance = best_distance;
                best_distance = distance;
                best_index = j;
            } else if (distance < second_distance) {
                second_distance = distance;
            }
        }

        if (best_index >= 0 && second_distance > 0 &&
            static_cast<f32>(best_distance) < 0.8f * static_cast<f32>(second_distance)) {
            matches.emplace_back(i, best_index);
        }
    }

    return matches;
}

} // namespace hola::cv
