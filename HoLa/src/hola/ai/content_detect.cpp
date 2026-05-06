#include "hola/ai/content_detect.h"

#include "hola/img/convert.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

namespace hola::ai {

namespace {

constexpr const char* kDomain = "ai";

struct FloatPixel {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 1.0f;
};

struct FloatImage {
    i32 width = 0;
    i32 height = 0;
    std::vector<FloatPixel> pixels;

    const FloatPixel& at(i32 x, i32 y) const {
        return pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                      static_cast<std::size_t>(x)];
    }
};

struct HSV {
    f32 h = 0.0f;
    f32 s = 0.0f;
    f32 v = 0.0f;
};

struct Component {
    i32 min_x = 0;
    i32 min_y = 0;
    i32 max_x = 0;
    i32 max_y = 0;
    i32 area = 0;
};

struct BasicMetrics {
    f32 brightness = 0.0f;
    f32 contrast = 0.0f;
    f32 saturation = 0.0f;
    f32 sharpness = 0.0f;
    bool is_blurry = false;
};

struct ClusterSummary {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    i32 count = 0;
};

struct RegionObjectSpec {
    std::string_view label;
    i32 dilate_x = 1;
    i32 dilate_y = 1;
    f32 min_area_ratio = 0.0f;
    f32 max_area_ratio = 1.0f;
    f32 min_density = 0.0f;
    f32 max_density = 1.0f;
    f32 min_width_ratio = 0.0f;
    f32 min_height_ratio = 0.0f;
    f32 min_center_y = 0.0f;
    f32 max_center_y = 1.0f;
    bool prefer_top = false;
    bool prefer_bottom = false;
    i32 max_results = 1;
};

inline f32 clamp01(f32 value) {
    return std::clamp(value, 0.0f, 1.0f);
}

inline f32 saturate_cast_ratio(f64 numerator, f64 denominator) {
    if (denominator <= 0.0) {
        return 0.0f;
    }
    return clamp01(static_cast<f32>(numerator / denominator));
}

inline f32 luminance(const FloatPixel& pixel) {
    return 0.2126f * pixel.r + 0.7152f * pixel.g + 0.0722f * pixel.b;
}

bool hue_in_range(f32 hue, f32 min_hue, f32 max_hue) {
    if (min_hue <= max_hue) {
        return hue >= min_hue && hue <= max_hue;
    }
    return hue >= min_hue || hue <= max_hue;
}

HSV rgb_to_hsv(const FloatPixel& pixel) {
    const f32 max_value = std::max({pixel.r, pixel.g, pixel.b});
    const f32 min_value = std::min({pixel.r, pixel.g, pixel.b});
    const f32 delta = max_value - min_value;

    HSV hsv;
    hsv.v = max_value;
    hsv.s = max_value > 1e-6f ? delta / max_value : 0.0f;

    if (delta < 1e-6f) {
        hsv.h = 0.0f;
        return hsv;
    }

    if (max_value == pixel.r) {
        hsv.h = 60.0f * std::fmod(((pixel.g - pixel.b) / delta) + 6.0f, 6.0f);
    } else if (max_value == pixel.g) {
        hsv.h = 60.0f * (((pixel.b - pixel.r) / delta) + 2.0f);
    } else {
        hsv.h = 60.0f * (((pixel.r - pixel.g) / delta) + 4.0f);
    }
    return hsv;
}

bool validate_image(const img::Image& input) {
    return input.width() > 0 && input.height() > 0;
}

FloatImage to_float_image(const img::Image& input) {
    FloatImage result;
    result.width = input.width();
    result.height = input.height();
    result.pixels.resize(static_cast<std::size_t>(result.width) *
                         static_cast<std::size_t>(result.height));

    const i32 bytes_per_pixel = input.format_info().bytes_per_pixel;
    for (i32 y = 0; y < result.height; ++y) {
        const u8* row = input.row(y);
        for (i32 x = 0; x < result.width; ++x) {
            auto& pixel = result.pixels[static_cast<std::size_t>(y) *
                                        static_cast<std::size_t>(result.width) +
                                        static_cast<std::size_t>(x)];
            img::unpack_pixel(row + static_cast<std::size_t>(x) * bytes_per_pixel,
                              input.format(),
                              pixel.r,
                              pixel.g,
                              pixel.b,
                              pixel.a);
        }
    }
    return result;
}

std::vector<f32> build_luminance_map(const FloatImage& image) {
    std::vector<f32> values(image.pixels.size(), 0.0f);
    for (std::size_t i = 0; i < image.pixels.size(); ++i) {
        values[i] = luminance(image.pixels[i]);
    }
    return values;
}

std::vector<f32> build_gradient_map(const std::vector<f32>& luminance_values,
                                    i32 width,
                                    i32 height) {
    std::vector<f32> gradient(static_cast<std::size_t>(width) *
                                  static_cast<std::size_t>(height),
                              0.0f);
    if (width < 3 || height < 3) {
        return gradient;
    }

    auto sample = [&](i32 x, i32 y) -> f32 {
        return luminance_values[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                                static_cast<std::size_t>(x)];
    };

    for (i32 y = 1; y < height - 1; ++y) {
        for (i32 x = 1; x < width - 1; ++x) {
            const f32 gx =
                sample(x + 1, y - 1) + 2.0f * sample(x + 1, y) + sample(x + 1, y + 1) -
                sample(x - 1, y - 1) - 2.0f * sample(x - 1, y) - sample(x - 1, y + 1);
            const f32 gy =
                sample(x - 1, y + 1) + 2.0f * sample(x, y + 1) + sample(x + 1, y + 1) -
                sample(x - 1, y - 1) - 2.0f * sample(x, y - 1) - sample(x + 1, y - 1);
            gradient[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                     static_cast<std::size_t>(x)] =
                std::sqrt(gx * gx + gy * gy) * 0.17677669f;
        }
    }

    return gradient;
}

std::vector<f64> build_integral_image(const std::vector<f32>& values, i32 width, i32 height) {
    std::vector<f64> integral(static_cast<std::size_t>(width + 1) *
                                  static_cast<std::size_t>(height + 1),
                              0.0);

    for (i32 y = 0; y < height; ++y) {
        f64 row_sum = 0.0;
        for (i32 x = 0; x < width; ++x) {
            row_sum += values[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                              static_cast<std::size_t>(x)];
            integral[static_cast<std::size_t>(y + 1) * static_cast<std::size_t>(width + 1) +
                     static_cast<std::size_t>(x + 1)] =
                integral[static_cast<std::size_t>(y) * static_cast<std::size_t>(width + 1) +
                         static_cast<std::size_t>(x + 1)] +
                row_sum;
        }
    }

    return integral;
}

std::vector<f64> build_integral_image(const std::vector<u8>& values, i32 width, i32 height) {
    std::vector<f32> cast(values.size(), 0.0f);
    for (std::size_t i = 0; i < values.size(); ++i) {
        cast[i] = static_cast<f32>(values[i]);
    }
    return build_integral_image(cast, width, height);
}

f64 rect_sum(const std::vector<f64>& integral,
             i32 width,
             i32 height,
             i32 x0,
             i32 y0,
             i32 x1,
             i32 y1) {
    x0 = std::clamp(x0, 0, width);
    y0 = std::clamp(y0, 0, height);
    x1 = std::clamp(x1, 0, width);
    y1 = std::clamp(y1, 0, height);
    if (x1 <= x0 || y1 <= y0) {
        return 0.0;
    }

    const auto pitch = static_cast<std::size_t>(width + 1);
    const auto idx = [&](i32 x, i32 y) {
        return static_cast<std::size_t>(y) * pitch + static_cast<std::size_t>(x);
    };

    return integral[idx(x1, y1)] - integral[idx(x0, y1)] - integral[idx(x1, y0)] +
           integral[idx(x0, y0)];
}

std::vector<u8> dilate_binary_mask(const std::vector<u8>& mask,
                                   i32 width,
                                   i32 height,
                                   i32 radius_x,
                                   i32 radius_y) {
    if (radius_x <= 0 && radius_y <= 0) {
        return mask;
    }

    std::vector<u8> result(mask.size(), 0);
    const auto integral = build_integral_image(mask, width, height);

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const f64 active = rect_sum(integral,
                                        width,
                                        height,
                                        x - radius_x,
                                        y - radius_y,
                                        x + radius_x + 1,
                                        y + radius_y + 1);
            if (active > 0.0) {
                result[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(x)] = 1;
            }
        }
    }

    return result;
}

std::vector<Component> extract_components(const std::vector<u8>& mask,
                                          i32 width,
                                          i32 height,
                                          bool eight_connected = true) {
    std::vector<Component> components;
    if (mask.empty() || width <= 0 || height <= 0) {
        return components;
    }

    std::vector<u8> visited(mask.size(), 0);
    std::vector<std::pair<i32, i32>> queue;
    queue.reserve(1024);

    constexpr std::array<i32, 8> kDx = {-1, 1, 0, 0, -1, -1, 1, 1};
    constexpr std::array<i32, 8> kDy = {0, 0, -1, 1, -1, 1, -1, 1};

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const auto seed_index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                                    static_cast<std::size_t>(x);
            if (visited[seed_index] != 0 || mask[seed_index] == 0) {
                continue;
            }

            Component component;
            component.min_x = component.max_x = x;
            component.min_y = component.max_y = y;
            component.area = 0;

            queue.clear();
            queue.emplace_back(x, y);
            visited[seed_index] = 1;

            for (std::size_t q = 0; q < queue.size(); ++q) {
                const auto [cx, cy] = queue[q];
                component.min_x = std::min(component.min_x, cx);
                component.max_x = std::max(component.max_x, cx);
                component.min_y = std::min(component.min_y, cy);
                component.max_y = std::max(component.max_y, cy);
                ++component.area;

                const i32 neighbor_count = eight_connected ? 8 : 4;
                for (i32 i = 0; i < neighbor_count; ++i) {
                    const i32 nx = cx + kDx[i];
                    const i32 ny = cy + kDy[i];
                    if (nx < 0 || nx >= width || ny < 0 || ny >= height) {
                        continue;
                    }

                    const auto index = static_cast<std::size_t>(ny) * static_cast<std::size_t>(width) +
                                       static_cast<std::size_t>(nx);
                    if (visited[index] != 0 || mask[index] == 0) {
                        continue;
                    }
                    visited[index] = 1;
                    queue.emplace_back(nx, ny);
                }
            }

            components.push_back(component);
        }
    }

    return components;
}

std::string classify_color_name(f32 r, f32 g, f32 b) {
    const HSV hsv = rgb_to_hsv(FloatPixel{r, g, b, 1.0f});

    if (hsv.v < 0.12f) {
        return "black";
    }
    if (hsv.s < 0.12f) {
        if (hsv.v > 0.9f) {
            return "white";
        }
        return "gray";
    }
    if (hsv.h < 15.0f || hsv.h >= 345.0f) {
        return "red";
    }
    if (hsv.h < 45.0f) {
        return hsv.v < 0.5f ? "brown" : "orange";
    }
    if (hsv.h < 70.0f) {
        return "yellow";
    }
    if (hsv.h < 170.0f) {
        return "green";
    }
    if (hsv.h < 205.0f) {
        return "cyan";
    }
    if (hsv.h < 270.0f) {
        return "blue";
    }
    if (hsv.h < 320.0f) {
        return "purple";
    }
    return "pink";
}

f32 color_distance_sq(f32 r0, f32 g0, f32 b0, f32 r1, f32 g1, f32 b1) {
    const f32 dr = r0 - r1;
    const f32 dg = g0 - g1;
    const f32 db = b0 - b1;
    return dr * dr + dg * dg + db * db;
}

std::vector<FloatPixel> sample_pixels(const FloatImage& image, i32 max_samples) {
    const i32 total_pixels = image.width * image.height;
    if (total_pixels <= 0) {
        return {};
    }

    const f32 step_value =
        std::sqrt(static_cast<f32>(std::max(1, total_pixels) / std::max(1, max_samples)));
    const i32 step = std::max(1, static_cast<i32>(std::floor(step_value)));

    std::vector<FloatPixel> samples;
    samples.reserve(static_cast<std::size_t>(std::min(total_pixels, max_samples)));
    for (i32 y = 0; y < image.height; y += step) {
        for (i32 x = 0; x < image.width; x += step) {
            const auto& pixel = image.at(x, y);
            if (pixel.a <= 1e-5f) {
                continue;
            }
            samples.push_back(pixel);
        }
    }

    if (samples.empty() && !image.pixels.empty()) {
        samples.push_back(image.pixels.front());
    }
    return samples;
}

std::vector<DominantColor> detect_dominant_colors_impl(const FloatImage& image, i32 num_colors) {
    const auto samples = sample_pixels(image, 4096);
    if (samples.empty()) {
        return {};
    }

    const i32 cluster_count = std::min<i32>(num_colors, static_cast<i32>(samples.size()));
    std::vector<FloatPixel> centers;
    centers.reserve(static_cast<std::size_t>(cluster_count));
    centers.push_back(samples.front());

    while (static_cast<i32>(centers.size()) < cluster_count) {
        i32 best_index = 0;
        f32 best_distance = -1.0f;
        for (i32 i = 0; i < static_cast<i32>(samples.size()); ++i) {
            f32 distance = std::numeric_limits<f32>::max();
            for (const auto& center : centers) {
                distance = std::min(distance,
                                    color_distance_sq(samples[static_cast<std::size_t>(i)].r,
                                                      samples[static_cast<std::size_t>(i)].g,
                                                      samples[static_cast<std::size_t>(i)].b,
                                                      center.r,
                                                      center.g,
                                                      center.b));
            }
            if (distance > best_distance) {
                best_distance = distance;
                best_index = i;
            }
        }
        centers.push_back(samples[static_cast<std::size_t>(best_index)]);
    }

    std::vector<i32> assignments(samples.size(), 0);
    for (i32 iteration = 0; iteration < 10; ++iteration) {
        std::vector<f64> sum_r(static_cast<std::size_t>(cluster_count), 0.0);
        std::vector<f64> sum_g(static_cast<std::size_t>(cluster_count), 0.0);
        std::vector<f64> sum_b(static_cast<std::size_t>(cluster_count), 0.0);
        std::vector<i32> counts(static_cast<std::size_t>(cluster_count), 0);

        for (std::size_t i = 0; i < samples.size(); ++i) {
            i32 best_cluster = 0;
            f32 best_distance =
                color_distance_sq(samples[i].r, samples[i].g, samples[i].b, centers[0].r,
                                  centers[0].g, centers[0].b);

            for (i32 cluster = 1; cluster < cluster_count; ++cluster) {
                const f32 distance =
                    color_distance_sq(samples[i].r, samples[i].g, samples[i].b,
                                      centers[static_cast<std::size_t>(cluster)].r,
                                      centers[static_cast<std::size_t>(cluster)].g,
                                      centers[static_cast<std::size_t>(cluster)].b);
                if (distance < best_distance) {
                    best_distance = distance;
                    best_cluster = cluster;
                }
            }

            assignments[i] = best_cluster;
            sum_r[static_cast<std::size_t>(best_cluster)] += samples[i].r;
            sum_g[static_cast<std::size_t>(best_cluster)] += samples[i].g;
            sum_b[static_cast<std::size_t>(best_cluster)] += samples[i].b;
            ++counts[static_cast<std::size_t>(best_cluster)];
        }

        for (i32 cluster = 0; cluster < cluster_count; ++cluster) {
            const i32 count = counts[static_cast<std::size_t>(cluster)];
            if (count == 0) {
                continue;
            }

            centers[static_cast<std::size_t>(cluster)].r =
                static_cast<f32>(sum_r[static_cast<std::size_t>(cluster)] / count);
            centers[static_cast<std::size_t>(cluster)].g =
                static_cast<f32>(sum_g[static_cast<std::size_t>(cluster)] / count);
            centers[static_cast<std::size_t>(cluster)].b =
                static_cast<f32>(sum_b[static_cast<std::size_t>(cluster)] / count);
        }
    }

    std::vector<ClusterSummary> summaries(static_cast<std::size_t>(cluster_count));
    for (i32 cluster = 0; cluster < cluster_count; ++cluster) {
        summaries[static_cast<std::size_t>(cluster)].r = centers[static_cast<std::size_t>(cluster)].r;
        summaries[static_cast<std::size_t>(cluster)].g = centers[static_cast<std::size_t>(cluster)].g;
        summaries[static_cast<std::size_t>(cluster)].b = centers[static_cast<std::size_t>(cluster)].b;
    }
    for (const i32 assignment : assignments) {
        ++summaries[static_cast<std::size_t>(assignment)].count;
    }

    summaries.erase(std::remove_if(summaries.begin(),
                                   summaries.end(),
                                   [](const ClusterSummary& summary) {
                                       return summary.count <= 0;
                                   }),
                    summaries.end());

    std::sort(summaries.begin(),
              summaries.end(),
              [](const ClusterSummary& lhs, const ClusterSummary& rhs) {
                  return lhs.count > rhs.count;
              });

    std::vector<ClusterSummary> merged;
    merged.reserve(summaries.size());
    for (const auto& summary : summaries) {
        bool did_merge = false;
        for (auto& existing : merged) {
            if (color_distance_sq(summary.r,
                                  summary.g,
                                  summary.b,
                                  existing.r,
                                  existing.g,
                                  existing.b) <= 0.01f) {
                const i32 new_count = existing.count + summary.count;
                if (new_count > 0) {
                    existing.r = (existing.r * existing.count + summary.r * summary.count) /
                                 static_cast<f32>(new_count);
                    existing.g = (existing.g * existing.count + summary.g * summary.count) /
                                 static_cast<f32>(new_count);
                    existing.b = (existing.b * existing.count + summary.b * summary.count) /
                                 static_cast<f32>(new_count);
                }
                existing.count = new_count;
                did_merge = true;
                break;
            }
        }
        if (!did_merge) {
            merged.push_back(summary);
        }
    }

    std::sort(merged.begin(),
              merged.end(),
              [](const ClusterSummary& lhs, const ClusterSummary& rhs) {
                  return lhs.count > rhs.count;
              });

    std::vector<DominantColor> colors;
    colors.reserve(static_cast<std::size_t>(num_colors));
    for (const auto& cluster : merged) {
        if (static_cast<i32>(colors.size()) >= num_colors) {
            break;
        }

        DominantColor color;
        color.r = cluster.r;
        color.g = cluster.g;
        color.b = cluster.b;
        color.percentage =
            static_cast<f32>(cluster.count * 100.0 / static_cast<f64>(samples.size()));
        color.name = classify_color_name(color.r, color.g, color.b);
        colors.push_back(std::move(color));
    }

    return colors;
}

BasicMetrics compute_basic_metrics(const FloatImage& image) {
    BasicMetrics metrics;
    const auto luminance_values = build_luminance_map(image);
    const auto gradient_values = build_gradient_map(luminance_values, image.width, image.height);

    if (luminance_values.empty()) {
        return metrics;
    }

    f64 sum_luminance = 0.0;
    f64 sum_luminance_sq = 0.0;
    f64 sum_saturation = 0.0;
    f64 sum_gradient = 0.0;
    f64 sum_laplacian = 0.0;
    f64 sum_laplacian_sq = 0.0;

    for (std::size_t i = 0; i < image.pixels.size(); ++i) {
        const f32 lum = luminance_values[i];
        const HSV hsv = rgb_to_hsv(image.pixels[i]);
        sum_luminance += lum;
        sum_luminance_sq += lum * lum;
        sum_saturation += hsv.s;
        sum_gradient += gradient_values[i];
    }

    if (image.width >= 3 && image.height >= 3) {
        for (i32 y = 1; y < image.height - 1; ++y) {
            for (i32 x = 1; x < image.width - 1; ++x) {
                const f32 center =
                    luminance_values[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                                     static_cast<std::size_t>(x)];
                const f32 laplacian =
                    4.0f * center -
                    luminance_values[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                                     static_cast<std::size_t>(x - 1)] -
                    luminance_values[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                                     static_cast<std::size_t>(x + 1)] -
                    luminance_values[static_cast<std::size_t>(y - 1) * static_cast<std::size_t>(image.width) +
                                     static_cast<std::size_t>(x)] -
                    luminance_values[static_cast<std::size_t>(y + 1) * static_cast<std::size_t>(image.width) +
                                     static_cast<std::size_t>(x)];
                sum_laplacian += laplacian;
                sum_laplacian_sq += laplacian * laplacian;
            }
        }
    }

    const f64 count = static_cast<f64>(image.pixels.size());
    const f64 mean_luminance = sum_luminance / count;
    const f64 variance_luminance =
        std::max(0.0, sum_luminance_sq / count - mean_luminance * mean_luminance);
    const f64 mean_gradient = sum_gradient / count;

    const f64 laplacian_count =
        static_cast<f64>(std::max(1, (image.width - 2) * (image.height - 2)));
    const f64 mean_laplacian = sum_laplacian / laplacian_count;
    const f64 laplacian_variance =
        std::max(0.0, sum_laplacian_sq / laplacian_count - mean_laplacian * mean_laplacian);

    metrics.brightness = clamp01(static_cast<f32>(mean_luminance));
    metrics.contrast = clamp01(static_cast<f32>(std::sqrt(variance_luminance) * 2.2));
    metrics.saturation = clamp01(static_cast<f32>(sum_saturation / count));
    metrics.sharpness = clamp01(static_cast<f32>(mean_gradient * 2.6));
    metrics.is_blurry =
        metrics.sharpness < 0.12f || static_cast<f32>(laplacian_variance) < 0.0025f;
    return metrics;
}

bool is_skin_pixel(const FloatPixel& pixel) {
    const HSV hsv = rgb_to_hsv(pixel);
    const bool rgb_rule = pixel.r > 0.25f && pixel.g > 0.15f && pixel.b > 0.08f &&
                          pixel.r > pixel.g && pixel.r > pixel.b &&
                          (std::max({pixel.r, pixel.g, pixel.b}) -
                           std::min({pixel.r, pixel.g, pixel.b})) > 0.06f;

    const f32 cb = -0.168736f * pixel.r - 0.331264f * pixel.g + 0.5f * pixel.b + 0.5f;
    const f32 cr = 0.5f * pixel.r - 0.418688f * pixel.g - 0.081312f * pixel.b + 0.5f;
    const bool ycbcr_rule = cb >= 0.26f && cb <= 0.50f && cr >= 0.52f && cr <= 0.70f;
    const bool hsv_rule = hsv.s >= 0.15f && hsv.s <= 0.75f && hsv.v >= 0.20f &&
                          (hsv.h <= 50.0f || hsv.h >= 335.0f);

    return rgb_rule && (ycbcr_rule || hsv_rule);
}

std::vector<FaceDetection> detect_faces_impl(const FloatImage& image, f32 min_confidence) {
    std::vector<FaceDetection> detections;
    if (image.width <= 0 || image.height <= 0) {
        return detections;
    }

    std::vector<u8> skin_mask(image.pixels.size(), 0);
    for (std::size_t i = 0; i < image.pixels.size(); ++i) {
        skin_mask[i] = is_skin_pixel(image.pixels[i]) ? 1 : 0;
    }

    const i32 radius = std::max(1, std::min(image.width, image.height) / 128);
    skin_mask = dilate_binary_mask(skin_mask, image.width, image.height, radius, radius);

    const auto components = extract_components(skin_mask, image.width, image.height, true);
    const auto luminance_values = build_luminance_map(image);
    const auto gradient_values = build_gradient_map(luminance_values, image.width, image.height);
    const auto gradient_integral = build_integral_image(gradient_values, image.width, image.height);

    const f32 total_area = static_cast<f32>(image.width * image.height);
    for (const auto& component : components) {
        const i32 box_width = component.max_x - component.min_x + 1;
        const i32 box_height = component.max_y - component.min_y + 1;
        const f32 bbox_area = static_cast<f32>(box_width * box_height);
        const f32 area_ratio = component.area / total_area;
        const f32 fill_ratio = bbox_area > 0.0f ? component.area / bbox_area : 0.0f;
        const f32 aspect = box_height > 0 ? static_cast<f32>(box_width) / box_height : 0.0f;

        if (area_ratio < 0.0025f || area_ratio > 0.45f) {
            continue;
        }
        if (aspect < 0.55f || aspect > 1.65f) {
            continue;
        }
        if (fill_ratio < 0.28f) {
            continue;
        }

        const f32 avg_gradient = static_cast<f32>(
            rect_sum(gradient_integral,
                     image.width,
                     image.height,
                     component.min_x,
                     component.min_y,
                     component.max_x + 1,
                     component.max_y + 1) /
            std::max(1.0f, bbox_area));

        const f32 aspect_score = clamp01(1.0f - std::abs(aspect - 1.0f) / 0.65f);
        const f32 fill_score = clamp01((fill_ratio - 0.28f) / 0.42f);
        const f32 size_score = clamp01((area_ratio - 0.0025f) / 0.06f);
        const f32 edge_score = clamp01(avg_gradient * 8.0f);
        const f32 confidence =
            clamp01(0.15f + 0.30f * aspect_score + 0.25f * fill_score +
                    0.20f * size_score + 0.10f * edge_score);

        if (confidence < min_confidence) {
            continue;
        }

        FaceDetection detection;
        detection.x = component.min_x / static_cast<f32>(image.width);
        detection.y = component.min_y / static_cast<f32>(image.height);
        detection.w = box_width / static_cast<f32>(image.width);
        detection.h = box_height / static_cast<f32>(image.height);
        detection.confidence = confidence;

        const f32 left = detection.x;
        const f32 top = detection.y;
        const f32 width = detection.w;
        const f32 height = detection.h;

        detection.landmarks[0] = left + width * 0.32f;
        detection.landmarks[1] = top + height * 0.38f;
        detection.landmarks[2] = left + width * 0.68f;
        detection.landmarks[3] = top + height * 0.38f;
        detection.landmarks[4] = left + width * 0.50f;
        detection.landmarks[5] = top + height * 0.56f;
        detection.landmarks[6] = left + width * 0.37f;
        detection.landmarks[7] = top + height * 0.74f;
        detection.landmarks[8] = left + width * 0.63f;
        detection.landmarks[9] = top + height * 0.74f;
        detections.push_back(detection);
    }

    std::sort(detections.begin(),
              detections.end(),
              [](const FaceDetection& lhs, const FaceDetection& rhs) {
                  return lhs.confidence > rhs.confidence;
              });
    return detections;
}

std::vector<TextRegion> detect_text_regions_impl(const FloatImage& image) {
    std::vector<TextRegion> regions;
    if (image.width <= 0 || image.height <= 0) {
        return regions;
    }

    const auto luminance_values = build_luminance_map(image);
    const auto luminance_integral = build_integral_image(luminance_values, image.width, image.height);

    const i32 local_radius = std::max(2, std::min(image.width, image.height) / 48);
    const BasicMetrics metrics = compute_basic_metrics(image);
    const f32 contrast_threshold = std::max(0.08f, metrics.contrast * 0.30f);

    std::vector<u8> ink_mask(static_cast<std::size_t>(image.width) *
                                 static_cast<std::size_t>(image.height),
                             0);
    std::vector<f32> activity_map(ink_mask.size(), 0.0f);

    for (i32 y = 0; y < image.height; ++y) {
        for (i32 x = 0; x < image.width; ++x) {
            const f64 local_sum =
                rect_sum(luminance_integral,
                         image.width,
                         image.height,
                         x - local_radius,
                         y - local_radius,
                         x + local_radius + 1,
                         y + local_radius + 1);
            const i32 x0 = std::max(0, x - local_radius);
            const i32 y0 = std::max(0, y - local_radius);
            const i32 x1 = std::min(image.width, x + local_radius + 1);
            const i32 y1 = std::min(image.height, y + local_radius + 1);
            const f32 area = static_cast<f32>((x1 - x0) * (y1 - y0));
            const f32 local_mean = area > 0.0f ? static_cast<f32>(local_sum / area) : 0.0f;

            const f32 lum = luminance_values[static_cast<std::size_t>(y) *
                                             static_cast<std::size_t>(image.width) +
                                             static_cast<std::size_t>(x)];
            const f32 local_contrast = std::abs(lum - local_mean);
            activity_map[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                         static_cast<std::size_t>(x)] = local_contrast;

            if (local_contrast >= contrast_threshold) {
                ink_mask[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                         static_cast<std::size_t>(x)] = 1;
            }
        }
    }

    const auto ink_integral = build_integral_image(ink_mask, image.width, image.height);
    const auto activity_integral = build_integral_image(activity_map, image.width, image.height);

    const i32 dilate_x = std::max(2, image.width / 64);
    const i32 dilate_y = std::max(1, image.height / 96);
    const auto grouped_mask =
        dilate_binary_mask(ink_mask, image.width, image.height, dilate_x, dilate_y);
    const auto components = extract_components(grouped_mask, image.width, image.height, true);

    for (const auto& component : components) {
        const i32 box_width = component.max_x - component.min_x + 1;
        const i32 box_height = component.max_y - component.min_y + 1;
        const f32 box_area = static_cast<f32>(box_width * box_height);
        if (box_width < 12 || box_height < 8 || box_area < 96.0f) {
            continue;
        }

        const f32 aspect = box_height > 0 ? static_cast<f32>(box_width) / box_height : 0.0f;
        if (aspect < 1.3f && aspect > (1.0f / 1.3f)) {
            continue;
        }

        const f32 ink_area = static_cast<f32>(
            rect_sum(ink_integral,
                     image.width,
                     image.height,
                     component.min_x,
                     component.min_y,
                     component.max_x + 1,
                     component.max_y + 1));
        const f32 density = box_area > 0.0f ? ink_area / box_area : 0.0f;
        if (density < 0.08f || density > 0.82f) {
            continue;
        }

        const f32 mean_activity = static_cast<f32>(
            rect_sum(activity_integral,
                     image.width,
                     image.height,
                     component.min_x,
                     component.min_y,
                     component.max_x + 1,
                     component.max_y + 1) /
            std::max(1.0f, box_area));

        const f32 area_fraction = box_area / static_cast<f32>(image.width * image.height);
        if (area_fraction > 0.55f) {
            continue;
        }

        const f32 density_score = clamp01((density - 0.08f) / 0.32f);
        const f32 aspect_score = clamp01((std::max(aspect, 1.0f / aspect) - 1.3f) / 3.0f);
        const f32 area_score = clamp01(area_fraction * 8.0f);
        const f32 activity_score = clamp01(mean_activity * 4.0f);

        TextRegion region;
        region.x = static_cast<f32>(component.min_x);
        region.y = static_cast<f32>(component.min_y);
        region.w = static_cast<f32>(box_width);
        region.h = static_cast<f32>(box_height);
        region.angle = 0.0f;
        region.confidence =
            clamp01(0.25f + 0.35f * density_score + 0.20f * aspect_score +
                    0.10f * area_score + 0.10f * activity_score);
        regions.push_back(region);
    }

    std::sort(regions.begin(),
              regions.end(),
              [](const TextRegion& lhs, const TextRegion& rhs) {
                  const f32 lhs_score = lhs.confidence * lhs.w * lhs.h;
                  const f32 rhs_score = rhs.confidence * rhs.w * rhs.h;
                  return lhs_score > rhs_score;
              });
    return regions;
}

ObjectDetection make_object_detection(std::string_view label,
                                      i32 min_x,
                                      i32 min_y,
                                      i32 max_x,
                                      i32 max_y,
                                      i32 image_width,
                                      i32 image_height,
                                      f32 confidence) {
    const i32 clamped_min_x = std::clamp(min_x, 0, std::max(0, image_width - 1));
    const i32 clamped_min_y = std::clamp(min_y, 0, std::max(0, image_height - 1));
    const i32 clamped_max_x = std::clamp(max_x, clamped_min_x, std::max(0, image_width - 1));
    const i32 clamped_max_y = std::clamp(max_y, clamped_min_y, std::max(0, image_height - 1));
    const f32 width = static_cast<f32>(clamped_max_x - clamped_min_x + 1);
    const f32 height = static_cast<f32>(clamped_max_y - clamped_min_y + 1);

    ObjectDetection detection;
    detection.label = std::string(label);
    detection.x = clamp01(clamped_min_x / static_cast<f32>(std::max(1, image_width)));
    detection.y = clamp01(clamped_min_y / static_cast<f32>(std::max(1, image_height)));
    detection.w = clamp01(width / static_cast<f32>(std::max(1, image_width)));
    detection.h = clamp01(height / static_cast<f32>(std::max(1, image_height)));
    detection.confidence = clamp01(confidence);
    return detection;
}

f32 intersection_over_union(const ObjectDetection& lhs, const ObjectDetection& rhs) {
    const f32 lhs_x1 = lhs.x + lhs.w;
    const f32 lhs_y1 = lhs.y + lhs.h;
    const f32 rhs_x1 = rhs.x + rhs.w;
    const f32 rhs_y1 = rhs.y + rhs.h;

    const f32 intersect_x0 = std::max(lhs.x, rhs.x);
    const f32 intersect_y0 = std::max(lhs.y, rhs.y);
    const f32 intersect_x1 = std::min(lhs_x1, rhs_x1);
    const f32 intersect_y1 = std::min(lhs_y1, rhs_y1);

    const f32 intersect_w = std::max(0.0f, intersect_x1 - intersect_x0);
    const f32 intersect_h = std::max(0.0f, intersect_y1 - intersect_y0);
    const f32 intersection = intersect_w * intersect_h;
    const f32 lhs_area = lhs.w * lhs.h;
    const f32 rhs_area = rhs.w * rhs.h;
    const f32 denominator = lhs_area + rhs_area - intersection;
    return denominator > 1.0e-6f ? intersection / denominator : 0.0f;
}

std::vector<u8> build_sky_mask(const FloatImage& image) {
    std::vector<u8> mask(image.pixels.size(), 0);
    for (i32 y = 0; y < image.height; ++y) {
        const f32 y_norm =
            (static_cast<f32>(y) + 0.5f) / static_cast<f32>(std::max(1, image.height));
        for (i32 x = 0; x < image.width; ++x) {
            const auto& pixel = image.at(x, y);
            if (pixel.a <= 1.0e-5f) {
                continue;
            }

            const HSV hsv = rgb_to_hsv(pixel);
            const f32 lum = luminance(pixel);
            const bool vivid_blue =
                hue_in_range(hsv.h, 185.0f, 255.0f) && hsv.s >= 0.10f && hsv.v >= 0.20f;
            const bool pale_blue =
                hue_in_range(hsv.h, 170.0f, 250.0f) && hsv.s >= 0.04f && hsv.v >= 0.55f;
            if ((vivid_blue || pale_blue) && lum >= 0.15f && y_norm <= 0.82f) {
                mask[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                     static_cast<std::size_t>(x)] = 1;
            }
        }
    }
    return mask;
}

std::vector<u8> build_plant_mask(const FloatImage& image) {
    std::vector<u8> mask(image.pixels.size(), 0);
    for (i32 y = 0; y < image.height; ++y) {
        const f32 y_norm =
            (static_cast<f32>(y) + 0.5f) / static_cast<f32>(std::max(1, image.height));
        for (i32 x = 0; x < image.width; ++x) {
            const auto& pixel = image.at(x, y);
            if (pixel.a <= 1.0e-5f) {
                continue;
            }

            const HSV hsv = rgb_to_hsv(pixel);
            const bool vegetation = hue_in_range(hsv.h, 70.0f, 170.0f) &&
                                    hsv.s >= 0.16f && hsv.v >= 0.14f && hsv.v <= 0.92f;
            if (vegetation && y_norm >= 0.10f) {
                mask[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                     static_cast<std::size_t>(x)] = 1;
            }
        }
    }
    return mask;
}

void append_region_object_detections(std::vector<ObjectDetection>& detections,
                                     const FloatImage& image,
                                     const std::vector<u8>& mask,
                                     const RegionObjectSpec& spec,
                                     f32 min_confidence) {
    if (mask.empty() || image.width <= 0 || image.height <= 0) {
        return;
    }

    const auto grouped =
        dilate_binary_mask(mask, image.width, image.height, spec.dilate_x, spec.dilate_y);
    const auto components = extract_components(grouped, image.width, image.height, true);
    const auto mask_integral = build_integral_image(mask, image.width, image.height);
    const f32 total_area = static_cast<f32>(image.width * image.height);

    std::vector<ObjectDetection> candidates;
    candidates.reserve(components.size());
    for (const auto& component : components) {
        const i32 box_width = component.max_x - component.min_x + 1;
        const i32 box_height = component.max_y - component.min_y + 1;
        const f32 box_area = static_cast<f32>(box_width * box_height);
        if (box_width < 8 || box_height < 8 || box_area < 128.0f) {
            continue;
        }

        const f32 active_pixels = static_cast<f32>(
            rect_sum(mask_integral,
                     image.width,
                     image.height,
                     component.min_x,
                     component.min_y,
                     component.max_x + 1,
                     component.max_y + 1));
        const f32 area_ratio = total_area > 0.0f ? active_pixels / total_area : 0.0f;
        const f32 density = box_area > 0.0f ? active_pixels / box_area : 0.0f;
        const f32 width_ratio = box_width / static_cast<f32>(image.width);
        const f32 height_ratio = box_height / static_cast<f32>(image.height);
        const f32 center_y =
            (static_cast<f32>(component.min_y + component.max_y + 1) * 0.5f) /
            static_cast<f32>(image.height);

        if (area_ratio < spec.min_area_ratio || area_ratio > spec.max_area_ratio) {
            continue;
        }
        if (density < spec.min_density || density > spec.max_density) {
            continue;
        }
        if (width_ratio < spec.min_width_ratio || height_ratio < spec.min_height_ratio) {
            continue;
        }
        if (center_y < spec.min_center_y || center_y > spec.max_center_y) {
            continue;
        }

        f32 position_score = 0.6f;
        if (spec.prefer_top) {
            position_score =
                clamp01(1.0f - center_y / std::max(0.12f, spec.max_center_y));
        } else if (spec.prefer_bottom) {
            position_score =
                clamp01((center_y - spec.min_center_y) /
                        std::max(0.12f, 1.0f - spec.min_center_y));
        }

        const f32 area_score =
            clamp01((area_ratio - spec.min_area_ratio) /
                    std::max(0.01f, spec.max_area_ratio - spec.min_area_ratio));
        const f32 density_score =
            clamp01((density - spec.min_density) /
                    std::max(0.01f, spec.max_density - spec.min_density));
        const f32 width_score =
            clamp01(width_ratio / std::max(0.05f, spec.min_width_ratio * 1.6f));
        const f32 height_score =
            clamp01(height_ratio / std::max(0.05f, spec.min_height_ratio * 1.6f));
        const f32 confidence =
            clamp01(0.20f + 0.25f * area_score + 0.20f * density_score +
                    0.15f * width_score + 0.10f * height_score +
                    0.10f * position_score);
        if (confidence < min_confidence) {
            continue;
        }

        candidates.push_back(make_object_detection(spec.label,
                                                   component.min_x,
                                                   component.min_y,
                                                   component.max_x,
                                                   component.max_y,
                                                   image.width,
                                                   image.height,
                                                   confidence));
    }

    std::sort(candidates.begin(),
              candidates.end(),
              [](const ObjectDetection& lhs, const ObjectDetection& rhs) {
                  if (lhs.confidence != rhs.confidence) {
                      return lhs.confidence > rhs.confidence;
                  }
                  const f32 lhs_area = lhs.w * lhs.h;
                  const f32 rhs_area = rhs.w * rhs.h;
                  return lhs_area > rhs_area;
              });

    i32 appended = 0;
    for (const auto& candidate : candidates) {
        bool overlaps_existing = false;
        for (const auto& detection : detections) {
            if (detection.label == candidate.label &&
                intersection_over_union(detection, candidate) > 0.55f) {
                overlaps_existing = true;
                break;
            }
        }
        if (overlaps_existing) {
            continue;
        }

        detections.push_back(candidate);
        ++appended;
        if (appended >= spec.max_results) {
            break;
        }
    }
}

std::vector<ObjectDetection> detect_objects_impl(const FloatImage& image,
                                                 const std::vector<FaceDetection>& faces,
                                                 const std::vector<TextRegion>& text_regions,
                                                 f32 min_confidence) {
    std::vector<ObjectDetection> detections;
    if (image.width <= 0 || image.height <= 0) {
        return detections;
    }

    const i32 image_width = image.width;
    const i32 image_height = image.height;
    detections.reserve(faces.size() + text_regions.size() + 4);

    for (const auto& face : faces) {
        const f32 expand_x = face.w * 0.18f;
        const f32 expand_top = face.h * 0.18f;
        const f32 expand_bottom = face.h * 0.42f;

        const i32 min_x = static_cast<i32>(
            std::floor((face.x - expand_x) * static_cast<f32>(image_width)));
        const i32 min_y = static_cast<i32>(
            std::floor((face.y - expand_top) * static_cast<f32>(image_height)));
        const i32 max_x = static_cast<i32>(
            std::ceil((face.x + face.w + expand_x) * static_cast<f32>(image_width))) - 1;
        const i32 max_y = static_cast<i32>(
            std::ceil((face.y + face.h + expand_bottom) * static_cast<f32>(image_height))) - 1;
        const f32 confidence = clamp01(0.12f + 0.88f * face.confidence);
        if (confidence >= min_confidence) {
            detections.push_back(make_object_detection("person",
                                                       min_x,
                                                       min_y,
                                                       max_x,
                                                       max_y,
                                                       image_width,
                                                       image_height,
                                                       confidence));
        }
    }

    for (const auto& region : text_regions) {
        const i32 min_x = static_cast<i32>(std::floor(region.x));
        const i32 min_y = static_cast<i32>(std::floor(region.y));
        const i32 max_x = static_cast<i32>(std::ceil(region.x + region.w)) - 1;
        const i32 max_y = static_cast<i32>(std::ceil(region.y + region.h)) - 1;
        const f32 confidence = clamp01(0.15f + 0.85f * region.confidence);
        if (confidence >= min_confidence) {
            detections.push_back(make_object_detection("text",
                                                       min_x,
                                                       min_y,
                                                       max_x,
                                                       max_y,
                                                       image_width,
                                                       image_height,
                                                       confidence));
        }
    }

    RegionObjectSpec sky_spec;
    sky_spec.label = "sky";
    sky_spec.dilate_x = std::max(2, image_width / 64);
    sky_spec.dilate_y = std::max(1, image_height / 96);
    sky_spec.min_area_ratio = 0.06f;
    sky_spec.max_area_ratio = 0.80f;
    sky_spec.min_density = 0.20f;
    sky_spec.max_density = 1.0f;
    sky_spec.min_width_ratio = 0.18f;
    sky_spec.min_height_ratio = 0.08f;
    sky_spec.max_center_y = 0.58f;
    sky_spec.prefer_top = true;
    sky_spec.max_results = 2;

    RegionObjectSpec plant_spec;
    plant_spec.label = "plant";
    plant_spec.dilate_x = std::max(2, image_width / 72);
    plant_spec.dilate_y = std::max(2, image_height / 72);
    plant_spec.min_area_ratio = 0.04f;
    plant_spec.max_area_ratio = 0.80f;
    plant_spec.min_density = 0.18f;
    plant_spec.max_density = 1.0f;
    plant_spec.min_width_ratio = 0.10f;
    plant_spec.min_height_ratio = 0.12f;
    plant_spec.min_center_y = 0.30f;
    plant_spec.prefer_bottom = true;
    plant_spec.max_results = 3;

    append_region_object_detections(
        detections, image, build_sky_mask(image), sky_spec, min_confidence);
    append_region_object_detections(
        detections, image, build_plant_mask(image), plant_spec, min_confidence);

    std::sort(detections.begin(),
              detections.end(),
              [](const ObjectDetection& lhs, const ObjectDetection& rhs) {
                  if (lhs.confidence != rhs.confidence) {
                      return lhs.confidence > rhs.confidence;
                  }
                  const f32 lhs_area = lhs.w * lhs.h;
                  const f32 rhs_area = rhs.w * rhs.h;
                  if (lhs_area != rhs_area) {
                      return lhs_area > rhs_area;
                  }
                  return lhs.label < rhs.label;
              });

    std::vector<ObjectDetection> deduped;
    deduped.reserve(detections.size());
    for (const auto& detection : detections) {
        bool overlaps_existing = false;
        for (const auto& existing : deduped) {
            if (existing.label == detection.label &&
                intersection_over_union(existing, detection) > 0.60f) {
                overlaps_existing = true;
                break;
            }
        }
        if (!overlaps_existing) {
            deduped.push_back(detection);
        }
    }

    return deduped;
}

void append_unique_tag(std::vector<std::string>& tags, std::string_view tag) {
    if (tag.empty()) {
        return;
    }
    const auto exists = std::find(tags.begin(), tags.end(), tag);
    if (exists == tags.end()) {
        tags.emplace_back(tag);
    }
}

ContentTags analyze_content_impl(const FloatImage& image) {
    ContentTags tags;
    tags.face_count = 0;

    const BasicMetrics metrics = compute_basic_metrics(image);
    tags.brightness = metrics.brightness;
    tags.contrast = metrics.contrast;
    tags.saturation = metrics.saturation;
    tags.sharpness = metrics.sharpness;
    tags.is_blurry = metrics.is_blurry;

    const auto faces = detect_faces_impl(image, 0.45f);
    tags.has_faces = !faces.empty();
    tags.face_count = static_cast<i32>(faces.size());

    const auto text_regions = detect_text_regions_impl(image);
    const auto object_detections = detect_objects_impl(image, faces, text_regions, 0.35f);
    const auto dominant_colors = detect_dominant_colors_impl(image, 5);

    f64 warm_pixels = 0.0;
    f64 cool_pixels = 0.0;
    f64 sky_pixels = 0.0;
    f64 vegetation_pixels = 0.0;
    f64 top_pixels = 0.0;
    f64 bottom_pixels = 0.0;
    f64 top_sky_pixels = 0.0;
    f64 bottom_green_pixels = 0.0;
    f64 dark_pixels = 0.0;
    f64 bright_pixels = 0.0;

    for (i32 y = 0; y < image.height; ++y) {
        for (i32 x = 0; x < image.width; ++x) {
            const auto& pixel = image.at(x, y);
            const HSV hsv = rgb_to_hsv(pixel);
            const f32 lum = luminance(pixel);

            if (y < image.height / 2) {
                ++top_pixels;
            } else {
                ++bottom_pixels;
            }

            if (lum < 0.18f) {
                ++dark_pixels;
            }
            if (lum > 0.72f) {
                ++bright_pixels;
            }

            if (hsv.s >= 0.18f) {
                if (hsv.h <= 65.0f || hsv.h >= 320.0f) {
                    ++warm_pixels;
                }
                if (hsv.h >= 170.0f && hsv.h <= 285.0f) {
                    ++cool_pixels;
                }
                if (hsv.h >= 185.0f && hsv.h <= 250.0f && hsv.v >= 0.25f) {
                    ++sky_pixels;
                    if (y < image.height / 2) {
                        ++top_sky_pixels;
                    }
                }
                if (hsv.h >= 70.0f && hsv.h <= 170.0f && hsv.v >= 0.18f) {
                    ++vegetation_pixels;
                    if (y >= image.height / 2) {
                        ++bottom_green_pixels;
                    }
                }
            }
        }
    }

    const f64 total_pixels = static_cast<f64>(image.width) * static_cast<f64>(image.height);
    const f32 warm_fraction = saturate_cast_ratio(warm_pixels, total_pixels);
    const f32 cool_fraction = saturate_cast_ratio(cool_pixels, total_pixels);
    const f32 sky_fraction = saturate_cast_ratio(sky_pixels, total_pixels);
    const f32 vegetation_fraction = saturate_cast_ratio(vegetation_pixels, total_pixels);
    const f32 top_sky_fraction = saturate_cast_ratio(top_sky_pixels, top_pixels);
    const f32 bottom_green_fraction = saturate_cast_ratio(bottom_green_pixels, bottom_pixels);
    const f32 dark_fraction = saturate_cast_ratio(dark_pixels, total_pixels);
    const f32 bright_fraction = saturate_cast_ratio(bright_pixels, total_pixels);

    if (metrics.brightness >= 0.60f || bright_fraction >= 0.40f) {
        append_unique_tag(tags.mood_tags, "bright");
    } else if (metrics.brightness <= 0.28f || dark_fraction >= 0.55f) {
        append_unique_tag(tags.mood_tags, "dark");
    }

    if (warm_fraction >= 0.35f) {
        append_unique_tag(tags.mood_tags, "warm");
    }
    if (cool_fraction >= 0.35f) {
        append_unique_tag(tags.mood_tags, "cool");
    }
    if (metrics.saturation >= 0.55f) {
        append_unique_tag(tags.mood_tags, "vivid");
    } else if (metrics.saturation <= 0.18f) {
        append_unique_tag(tags.mood_tags, "muted");
    }
    if (metrics.is_blurry) {
        append_unique_tag(tags.mood_tags, "soft");
    } else if (metrics.sharpness >= 0.22f) {
        append_unique_tag(tags.mood_tags, "crisp");
    }

    for (const auto& detection : object_detections) {
        append_unique_tag(tags.object_tags, detection.label);
    }

    if (top_sky_fraction >= 0.22f) {
        append_unique_tag(tags.object_tags, "sky");
    }
    if (bottom_green_fraction >= 0.18f || vegetation_fraction >= 0.22f) {
        append_unique_tag(tags.object_tags, "plant");
    }
    if (!text_regions.empty()) {
        append_unique_tag(tags.object_tags, "text");
    }
    if (tags.has_faces) {
        append_unique_tag(tags.object_tags, "person");
    }

    if (top_sky_fraction >= 0.20f && bottom_green_fraction >= 0.12f) {
        append_unique_tag(tags.scene_tags, "outdoor");
    } else if (metrics.brightness <= 0.22f && cool_fraction >= 0.25f) {
        append_unique_tag(tags.scene_tags, "night");
    } else {
        append_unique_tag(tags.scene_tags, "indoor");
    }

    if (warm_fraction >= 0.30f && sky_fraction >= 0.12f && bright_fraction >= 0.18f) {
        append_unique_tag(tags.scene_tags, "sunset");
    }

    for (const auto& color : dominant_colors) {
        if (color.percentage < 18.0f) {
            continue;
        }
        if (color.name == "blue" && sky_fraction >= 0.10f) {
            append_unique_tag(tags.object_tags, "sky");
        } else if (color.name == "green" && vegetation_fraction >= 0.10f) {
            append_unique_tag(tags.object_tags, "plant");
        }
    }

    return tags;
}

f32 estimate_quality_impl(const FloatImage& image) {
    const BasicMetrics metrics = compute_basic_metrics(image);
    const f32 exposure_score = clamp01(1.0f - std::abs(metrics.brightness - 0.5f) / 0.5f);
    const f32 blur_score = metrics.is_blurry ? 0.25f : 1.0f;

    const f32 quality =
        100.0f *
        (0.25f * exposure_score + 0.20f * metrics.contrast + 0.15f * metrics.saturation +
         0.30f * metrics.sharpness + 0.10f * blur_score);
    return std::clamp(quality, 0.0f, 100.0f);
}

} // namespace

Result<std::vector<FaceDetection>> detect_faces(const img::Image& input, f32 min_confidence) {
    if (!validate_image(input)) {
        return Status::invalid_argument("detect_faces: empty image", kDomain);
    }
    return detect_faces_impl(to_float_image(input), min_confidence);
}

Result<std::vector<ObjectDetection>> detect_objects(const img::Image& input, f32 min_confidence) {
    if (!validate_image(input)) {
        return Status::invalid_argument("detect_objects: empty image", kDomain);
    }

    const FloatImage image = to_float_image(input);
    const f32 confidence = clamp01(min_confidence);
    const auto faces = detect_faces_impl(image, std::max(0.20f, confidence * 0.75f));
    const auto text_regions = detect_text_regions_impl(image);
    return detect_objects_impl(image, faces, text_regions, confidence);
}

Result<ContentTags> analyze_content(const img::Image& input) {
    if (!validate_image(input)) {
        return Status::invalid_argument("analyze_content: empty image", kDomain);
    }
    return analyze_content_impl(to_float_image(input));
}

Result<std::vector<DominantColor>> detect_dominant_colors(const img::Image& input, i32 num_colors) {
    if (!validate_image(input)) {
        return Status::invalid_argument("detect_dominant_colors: empty image", kDomain);
    }
    if (num_colors <= 0) {
        return Status::invalid_argument("detect_dominant_colors: num_colors must be positive",
                                        kDomain);
    }
    return detect_dominant_colors_impl(to_float_image(input), num_colors);
}

f32 estimate_quality(const img::Image& input) {
    if (!validate_image(input)) {
        return 0.0f;
    }
    return estimate_quality_impl(to_float_image(input));
}

Result<std::vector<TextRegion>> detect_text_regions(const img::Image& input) {
    if (!validate_image(input)) {
        return Status::invalid_argument("detect_text_regions: empty image", kDomain);
    }
    return detect_text_regions_impl(to_float_image(input));
}

} // namespace hola::ai
