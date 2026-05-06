// hola/workflow/scene_detect.cpp - Scene/shot detection
#include "hola/workflow/scene_detect.h"
#include <cmath>
#include <algorithm>
#include <cstring>

namespace hola {

namespace {

constexpr i32 HIST_BINS = 64;
constexpr f32 BIN_SCALE = static_cast<f32>(HIST_BINS) - 0.001f;

// Build per-channel histogram from RGBA8 image data
void build_histogram_rgba8(const u8* data, i32 width, i32 height, i32 stride,
                           std::vector<f32>& hist) {
    hist.assign(HIST_BINS * 3, 0.0f);
    i32 npx = width * height;
    if (npx == 0) return;
    f32 inv_npx = 1.0f / static_cast<f32>(npx);

    for (i32 y = 0; y < height; ++y) {
        const u8* row = data + y * stride;
        for (i32 x = 0; x < width; ++x) {
            const u8* px = row + x * 4;
            for (i32 c = 0; c < 3; ++c) {
                f32 val = static_cast<f32>(px[c]) / 255.0f;
                i32 bin = static_cast<i32>(val * BIN_SCALE);
                bin = std::clamp(bin, 0, HIST_BINS - 1);
                hist[c * HIST_BINS + bin] += inv_npx;
            }
        }
    }
}

// Chi-squared distance between two histograms
f32 chi_squared_distance(const std::vector<f32>& a, const std::vector<f32>& b) {
    f32 diff = 0.0f;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
        f32 sum = a[i] + b[i];
        if (sum > 1e-8f) {
            f32 d = a[i] - b[i];
            diff += (d * d) / sum;
        }
    }
    return diff * 0.5f;
}

// Compute average luminance from RGBA8 data
f32 average_luminance_rgba8(const u8* data, i32 width, i32 height, i32 stride) {
    if (width <= 0 || height <= 0) return 0.0f;
    f64 sum = 0.0;
    for (i32 y = 0; y < height; ++y) {
        const u8* row = data + y * stride;
        for (i32 x = 0; x < width; ++x) {
            const u8* px = row + x * 4;
            // BT.709 luminance
            f64 lum = 0.2126 * px[0] + 0.7152 * px[1] + 0.0722 * px[2];
            sum += lum;
        }
    }
    return static_cast<f32>(sum / (static_cast<f64>(width) * height * 255.0));
}

} // anonymous namespace

f32 compute_frame_difference(const img::Image& a, const img::Image& b) {
    if (a.width() != b.width() || a.height() != b.height()) return 100.0f;
    if (a.format() != PixelFormat::RGBA8 || b.format() != PixelFormat::RGBA8) return 100.0f;

    std::vector<f32> hist_a, hist_b;
    build_histogram_rgba8(a.data(), a.width(), a.height(), a.stride(), hist_a);
    build_histogram_rgba8(b.data(), b.width(), b.height(), b.stride(), hist_b);

    // Sum absolute differences across all bins, scaled to 0-100 range
    f32 diff = 0.0f;
    for (size_t i = 0; i < hist_a.size(); ++i) {
        diff += std::abs(hist_a[i] - hist_b[i]);
    }
    return diff * 100.0f;
}

f32 histogram_difference(const img::Image& a, const img::Image& b) {
    if (a.width() != b.width() || a.height() != b.height()) return 100.0f;
    if (a.format() != PixelFormat::RGBA8 || b.format() != PixelFormat::RGBA8) return 100.0f;

    std::vector<f32> hist_a, hist_b;
    build_histogram_rgba8(a.data(), a.width(), a.height(), a.stride(), hist_a);
    build_histogram_rgba8(b.data(), b.width(), b.height(), b.stride(), hist_b);

    return chi_squared_distance(hist_a, hist_b) * 100.0f;
}

bool is_fade(const img::Image& frame, f32 threshold) {
    if (frame.format() != PixelFormat::RGBA8) return false;
    f32 lum = average_luminance_rgba8(frame.data(), frame.width(), frame.height(), frame.stride());
    // Fade to black: luminance near 0; fade to white: luminance near 1
    return (lum < threshold) || (lum > (1.0f - threshold));
}

Result<std::vector<SceneCut>> detect_scenes(
    const std::vector<std::shared_ptr<img::Image>>& frames,
    const Rational& frame_rate,
    const SceneDetectParams& params) {

    std::vector<SceneCut> cuts;
    if (frames.size() < 2) return cuts;

    f64 fps = frame_rate.to_double();
    if (fps <= 0.0) fps = 25.0;

    // Track recent differences for dissolve detection
    std::vector<f32> recent_diffs;
    constexpr i32 DISSOLVE_WINDOW = 10;

    for (size_t i = 1; i < frames.size(); ++i) {
        if (!frames[i] || !frames[i - 1]) continue;

        f32 diff = compute_frame_difference(*frames[i - 1], *frames[i]);
        recent_diffs.push_back(diff);
        if (static_cast<i32>(recent_diffs.size()) > DISSOLVE_WINDOW)
            recent_diffs.erase(recent_diffs.begin());

        // Check minimum scene length
        i64 frame_num = static_cast<i64>(i);
        if (!cuts.empty()) {
            i64 last_cut = cuts.back().frame_number;
            if (frame_num - last_cut < params.min_scene_length)
                continue;
        }

        // Hard cut detection
        if (diff >= params.threshold) {
            SceneCut cut;
            cut.frame_number = frame_num;
            cut.time_seconds = static_cast<f64>(frame_num) / fps;
            cut.confidence = std::min(1.0f, diff / (params.threshold * 2.0f));
            cut.type = SceneCut::Type::HardCut;
            cuts.push_back(cut);
            continue;
        }

        // Dissolve detection: sustained moderate difference over several frames
        if (params.detect_dissolves && static_cast<i32>(recent_diffs.size()) >= DISSOLVE_WINDOW) {
            f32 avg_diff = 0.0f;
            for (f32 d : recent_diffs) avg_diff += d;
            avg_diff /= static_cast<f32>(recent_diffs.size());

            if (avg_diff >= params.dissolve_threshold && avg_diff < params.threshold) {
                SceneCut cut;
                cut.frame_number = frame_num - DISSOLVE_WINDOW / 2;
                cut.time_seconds = static_cast<f64>(cut.frame_number) / fps;
                cut.confidence = std::min(1.0f, avg_diff / params.threshold);
                cut.type = SceneCut::Type::Dissolve;
                cuts.push_back(cut);
                recent_diffs.clear();
                continue;
            }
        }

        // Fade detection
        if (params.detect_fades && is_fade(*frames[i])) {
            // Check if previous frame was not a fade (transition boundary)
            if (!is_fade(*frames[i - 1])) {
                SceneCut cut;
                cut.frame_number = frame_num;
                cut.time_seconds = static_cast<f64>(frame_num) / fps;
                cut.confidence = 0.8f;
                cut.type = SceneCut::Type::Fade;
                cuts.push_back(cut);
            }
        }
    }

    return cuts;
}

} // namespace hola
