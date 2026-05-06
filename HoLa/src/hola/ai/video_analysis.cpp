#include "hola/ai/video_analysis.h"

#include "hola/img/convert.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola::ai {
namespace {

constexpr const char* kDomain = "ai.video_analysis";
constexpr f32 kEps = 1.0e-6f;

struct Signature {
    const VideoAnalysisFrame* frame = nullptr;
    std::vector<f32> descriptor;
    std::vector<f32> histogram;
    f32 brightness = 0.0f;
    f32 contrast = 0.0f;
    f32 saturation = 0.0f;
    f32 sharpness = 0.0f;
    f32 quality = 0.0f;
    bool blurry = false;
};

struct Aggregate {
    std::vector<f32> descriptor;
    std::vector<f32> histogram;
    f32 brightness = 0.0f;
    f32 contrast = 0.0f;
    f32 saturation = 0.0f;
    f32 sharpness = 0.0f;
    f32 quality = 0.0f;
    bool blurry = false;
};

struct Candidate {
    ShotBoundaryKind kind = ShotBoundaryKind::HardCut;
    i32 transition_start_frame_index = 0;
    i32 transition_end_frame_index = 0;
    i32 before_frame_index = 0;
    i32 after_frame_index = 0;
    f32 score = 0.0f;
    f32 confidence = 0.0f;
    bool forced = false;
};

struct ShotInfo {
    ShotSegment shot;
    Aggregate aggregate;
};

inline f32 clamp01(f32 value) {
    return std::clamp(value, 0.0f, 1.0f);
}

Status validate_options(const VideoAnalysisOptions& options) {
    if (options.descriptor_grid_size < 2 || options.descriptor_grid_size > 64) {
        return Status::invalid_argument("descriptor_grid_size must be in [2, 64]", kDomain);
    }
    if (options.histogram_bins < 4 || options.histogram_bins > 128) {
        return Status::invalid_argument("histogram_bins must be in [4, 128]", kDomain);
    }
    if (options.minimum_shot_length < 1) {
        return Status::invalid_argument("minimum_shot_length must be positive", kDomain);
    }
    if (options.maximum_transition_span < 2) {
        return Status::invalid_argument("maximum_transition_span must be at least 2", kDomain);
    }
    if (options.hard_cut_threshold <= 0.0f || options.hard_cut_threshold > 1.0f) {
        return Status::invalid_argument("hard_cut_threshold must be in (0, 1]", kDomain);
    }
    if (options.gradual_transition_threshold <= 0.0f ||
        options.gradual_transition_threshold > options.hard_cut_threshold) {
        return Status::invalid_argument(
            "gradual_transition_threshold must be in (0, hard_cut_threshold]",
            kDomain);
    }
    if (options.scene_similarity_threshold < 0.0f ||
        options.scene_similarity_threshold > 1.0f) {
        return Status::invalid_argument("scene_similarity_threshold must be in [0, 1]",
                                        kDomain);
    }
    return {};
}

Status validate_frames(std::span<const VideoAnalysisFrame> frames) {
    if (frames.empty()) {
        return Status::invalid_argument("frames must not be empty", kDomain);
    }

    for (std::size_t i = 0; i < frames.size(); ++i) {
        const auto& frame = frames[i];
        if (frame.image == nullptr || frame.image->width() <= 0 || frame.image->height() <= 0) {
            return Status::invalid_argument("frame image must be non-null and non-empty",
                                            kDomain);
        }

        if (i == 0) {
            continue;
        }

        const auto& prev = frames[i - 1];
        if (frame.source_id == prev.source_id) {
            if (frame.frame_number < prev.frame_number) {
                return Status::invalid_argument(
                    "frame_number must be non-decreasing per source",
                    kDomain);
            }
            if (frame.timestamp_seconds + 1.0e-9 < prev.timestamp_seconds) {
                return Status::invalid_argument(
                    "timestamp_seconds must be non-decreasing per source",
                    kDomain);
            }
        }
    }

    return {};
}

Signature make_signature(const VideoAnalysisFrame& frame, const VideoAnalysisOptions& options) {
    Signature signature;
    signature.frame = &frame;

    const img::Image& image = *frame.image;
    const i32 width = image.width();
    const i32 height = image.height();
    const i32 grid = options.descriptor_grid_size;
    const i32 bins = options.histogram_bins;
    const i32 bytes_per_pixel = image.format_info().bytes_per_pixel;
    const i64 total_pixels = static_cast<i64>(width) * static_cast<i64>(height);

    signature.descriptor.assign(static_cast<std::size_t>(grid * grid * 3), 0.0f);
    signature.histogram.assign(static_cast<std::size_t>(bins), 0.0f);

    std::vector<f64> descriptor_sum(signature.descriptor.size(), 0.0);
    std::vector<i32> descriptor_count(static_cast<std::size_t>(grid * grid), 0);
    std::vector<f32> previous_luma(static_cast<std::size_t>(width), 0.0f);
    std::vector<f32> current_luma(static_cast<std::size_t>(width), 0.0f);

    f64 sum_luma = 0.0;
    f64 sum_luma_sq = 0.0;
    f64 sum_saturation = 0.0;
    f64 edge_sum = 0.0;

    for (i32 y = 0; y < height; ++y) {
        const u8* row = image.row(y);
        for (i32 x = 0; x < width; ++x) {
            f32 r = 0.0f;
            f32 g = 0.0f;
            f32 b = 0.0f;
            f32 a = 1.0f;
            img::unpack_pixel(row + static_cast<std::size_t>(x) * bytes_per_pixel,
                              image.format(),
                              r,
                              g,
                              b,
                              a);

            const f32 luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            const f32 max_value = std::max({r, g, b});
            const f32 min_value = std::min({r, g, b});
            const f32 saturation =
                max_value > kEps ? (max_value - min_value) / max_value : 0.0f;

            sum_luma += luma;
            sum_luma_sq += static_cast<f64>(luma) * static_cast<f64>(luma);
            sum_saturation += saturation;
            current_luma[static_cast<std::size_t>(x)] = luma;

            if (x > 0) {
                edge_sum +=
                    std::abs(luma - current_luma[static_cast<std::size_t>(x - 1)]);
            }
            if (y > 0) {
                edge_sum +=
                    std::abs(luma - previous_luma[static_cast<std::size_t>(x)]);
            }

            const i32 grid_x = std::min(grid - 1, (x * grid) / std::max(1, width));
            const i32 grid_y = std::min(grid - 1, (y * grid) / std::max(1, height));
            const std::size_t cell =
                static_cast<std::size_t>(grid_y * grid + grid_x);

            descriptor_sum[cell * 3 + 0] += r;
            descriptor_sum[cell * 3 + 1] += g;
            descriptor_sum[cell * 3 + 2] += b;
            ++descriptor_count[cell];

            const i32 bin = std::clamp(static_cast<i32>(luma * bins), 0, bins - 1);
            signature.histogram[static_cast<std::size_t>(bin)] += 1.0f;
        }

        previous_luma.swap(current_luma);
    }

    for (std::size_t cell = 0; cell < descriptor_count.size(); ++cell) {
        if (descriptor_count[cell] <= 0) {
            continue;
        }

        const f64 inv = 1.0 / static_cast<f64>(descriptor_count[cell]);
        signature.descriptor[cell * 3 + 0] =
            static_cast<f32>(descriptor_sum[cell * 3 + 0] * inv);
        signature.descriptor[cell * 3 + 1] =
            static_cast<f32>(descriptor_sum[cell * 3 + 1] * inv);
        signature.descriptor[cell * 3 + 2] =
            static_cast<f32>(descriptor_sum[cell * 3 + 2] * inv);
    }

    if (total_pixels > 0) {
        for (auto& value : signature.histogram) {
            value /= static_cast<f32>(total_pixels);
        }
    }

    const f64 pixel_count = static_cast<f64>(std::max<i64>(1, total_pixels));
    const f64 mean_luma = sum_luma / pixel_count;
    const f64 variance =
        std::max(0.0, sum_luma_sq / pixel_count - mean_luma * mean_luma);

    signature.brightness = clamp01(static_cast<f32>(mean_luma));
    signature.contrast = clamp01(static_cast<f32>(std::sqrt(variance) * 2.2));
    signature.saturation = clamp01(static_cast<f32>(sum_saturation / pixel_count));
    signature.sharpness = clamp01(
        static_cast<f32>(edge_sum / std::max(1.0, pixel_count * 2.0) * 4.0));
    signature.blurry = signature.sharpness < 0.12f;

    const f32 exposure = clamp01(1.0f - std::abs(signature.brightness - 0.5f) / 0.5f);
    const f32 blur_score = signature.blurry ? 0.25f : 1.0f;
    signature.quality = std::clamp(
        100.0f * (0.25f * exposure + 0.20f * signature.contrast +
                  0.15f * signature.saturation + 0.30f * signature.sharpness +
                  0.10f * blur_score),
        0.0f,
        100.0f);

    return signature;
}

f32 mean_abs_delta(const std::vector<f32>& lhs, const std::vector<f32>& rhs) {
    const std::size_t count = std::min(lhs.size(), rhs.size());
    if (count == 0) {
        return 0.0f;
    }

    f64 sum = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        sum += std::abs(lhs[i] - rhs[i]);
    }

    return clamp01(static_cast<f32>(sum / static_cast<f64>(count)));
}

f32 histogram_delta(const std::vector<f32>& lhs, const std::vector<f32>& rhs) {
    const std::size_t count = std::min(lhs.size(), rhs.size());
    if (count == 0) {
        return 0.0f;
    }

    f64 sum = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        sum += std::abs(lhs[i] - rhs[i]);
    }

    return clamp01(static_cast<f32>(sum * 0.5));
}

f32 diff(const Signature& lhs, const Signature& rhs) {
    f32 score = 0.48f * mean_abs_delta(lhs.descriptor, rhs.descriptor) +
                0.24f * histogram_delta(lhs.histogram, rhs.histogram) +
                0.10f * std::abs(lhs.brightness - rhs.brightness) +
                0.10f * std::abs(lhs.saturation - rhs.saturation) +
                0.08f * std::abs(lhs.sharpness - rhs.sharpness);

    if (std::abs(lhs.brightness - rhs.brightness) > 0.18f &&
        mean_abs_delta(lhs.descriptor, rhs.descriptor) < 0.15f) {
        score *= 0.7f;
    }

    return clamp01(score);
}

f32 diff(const Aggregate& lhs, const Aggregate& rhs) {
    return clamp01(0.50f * mean_abs_delta(lhs.descriptor, rhs.descriptor) +
                   0.24f * histogram_delta(lhs.histogram, rhs.histogram) +
                   0.10f * std::abs(lhs.brightness - rhs.brightness) +
                   0.10f * std::abs(lhs.saturation - rhs.saturation) +
                   0.06f * std::abs(lhs.sharpness - rhs.sharpness));
}

f32 diff(const Signature& lhs, const Aggregate& rhs) {
    return clamp01(0.50f * mean_abs_delta(lhs.descriptor, rhs.descriptor) +
                   0.24f * histogram_delta(lhs.histogram, rhs.histogram) +
                   0.10f * std::abs(lhs.brightness - rhs.brightness) +
                   0.10f * std::abs(lhs.saturation - rhs.saturation) +
                   0.06f * std::abs(lhs.sharpness - rhs.sharpness));
}

Aggregate aggregate_signatures(const std::vector<Signature>& signatures,
                               i32 start,
                               i32 end) {
    Aggregate aggregate;
    if (signatures.empty() || start > end) {
        return aggregate;
    }

    const std::size_t descriptor_size =
        signatures[static_cast<std::size_t>(start)].descriptor.size();
    const std::size_t histogram_size =
        signatures[static_cast<std::size_t>(start)].histogram.size();

    aggregate.descriptor.assign(descriptor_size, 0.0f);
    aggregate.histogram.assign(histogram_size, 0.0f);

    std::vector<f64> descriptor_sum(descriptor_size, 0.0);
    std::vector<f64> histogram_sum(histogram_size, 0.0);
    f64 brightness = 0.0;
    f64 contrast = 0.0;
    f64 saturation = 0.0;
    f64 sharpness = 0.0;
    f64 quality = 0.0;
    i32 blurry_count = 0;
    i32 count = 0;

    for (i32 i = start; i <= end; ++i) {
        const auto& signature = signatures[static_cast<std::size_t>(i)];
        for (std::size_t j = 0; j < descriptor_size; ++j) {
            descriptor_sum[j] += signature.descriptor[j];
        }
        for (std::size_t j = 0; j < histogram_size; ++j) {
            histogram_sum[j] += signature.histogram[j];
        }
        brightness += signature.brightness;
        contrast += signature.contrast;
        saturation += signature.saturation;
        sharpness += signature.sharpness;
        quality += signature.quality;
        blurry_count += signature.blurry ? 1 : 0;
        ++count;
    }

    const f64 inv = 1.0 / static_cast<f64>(std::max(1, count));
    for (std::size_t j = 0; j < descriptor_size; ++j) {
        aggregate.descriptor[j] = static_cast<f32>(descriptor_sum[j] * inv);
    }
    for (std::size_t j = 0; j < histogram_size; ++j) {
        aggregate.histogram[j] = static_cast<f32>(histogram_sum[j] * inv);
    }
    aggregate.brightness = static_cast<f32>(brightness * inv);
    aggregate.contrast = static_cast<f32>(contrast * inv);
    aggregate.saturation = static_cast<f32>(saturation * inv);
    aggregate.sharpness = static_cast<f32>(sharpness * inv);
    aggregate.quality = static_cast<f32>(quality * inv);
    aggregate.blurry = blurry_count * 2 >= std::max(1, count);

    return aggregate;
}

std::vector<Candidate> detect_boundaries(const std::vector<Signature>& signatures,
                                         const VideoAnalysisOptions& options) {
    if (signatures.size() < 2) {
        return {};
    }

    const i32 pair_count = static_cast<i32>(signatures.size()) - 1;
    std::vector<f32> scores(static_cast<std::size_t>(pair_count), 0.0f);
    std::vector<bool> forced(static_cast<std::size_t>(pair_count), false);
    std::vector<bool> hard(static_cast<std::size_t>(pair_count), false);

    for (i32 i = 0; i < pair_count; ++i) {
        const bool source_changed =
            signatures[static_cast<std::size_t>(i)].frame->source_id !=
            signatures[static_cast<std::size_t>(i + 1)].frame->source_id;
        forced[static_cast<std::size_t>(i)] = source_changed;
        scores[static_cast<std::size_t>(i)] =
            source_changed
                ? 1.0f
                : diff(signatures[static_cast<std::size_t>(i)],
                       signatures[static_cast<std::size_t>(i + 1)]);
    }

    std::vector<Candidate> candidates;

    for (i32 i = 0; i < pair_count; ++i) {
        if (forced[static_cast<std::size_t>(i)]) {
            candidates.push_back(Candidate{ShotBoundaryKind::HardCut,
                                           i,
                                           i + 1,
                                           i,
                                           i + 1,
                                           1.0f,
                                           1.0f,
                                           true});
            hard[static_cast<std::size_t>(i)] = true;
            continue;
        }

        const f32 score = scores[static_cast<std::size_t>(i)];
        if (score < options.hard_cut_threshold) {
            continue;
        }

        const f32 prev = i > 0 ? scores[static_cast<std::size_t>(i - 1)] : 0.0f;
        const f32 next = i + 1 < pair_count ? scores[static_cast<std::size_t>(i + 1)] : 0.0f;
        if (score < prev * 0.97f || score < next * 0.97f) {
            continue;
        }

        candidates.push_back(
            Candidate{ShotBoundaryKind::HardCut,
                      i,
                      i + 1,
                      i,
                      i + 1,
                      score,
                      clamp01(0.55f + 0.45f * ((score - options.hard_cut_threshold) /
                                               std::max(1.0e-4f,
                                                        1.0f - options.hard_cut_threshold))),
                      false});
        hard[static_cast<std::size_t>(i)] = true;
    }

    for (i32 i = 0; i < pair_count; ++i) {
        if (forced[static_cast<std::size_t>(i)] || hard[static_cast<std::size_t>(i)] ||
            scores[static_cast<std::size_t>(i)] < options.gradual_transition_threshold) {
            continue;
        }

        const i32 start = i;
        i32 end = i;
        while (end + 1 < pair_count && !forced[static_cast<std::size_t>(end + 1)] &&
               !hard[static_cast<std::size_t>(end + 1)] &&
               end - start + 1 < options.maximum_transition_span &&
               scores[static_cast<std::size_t>(end + 1)] >=
                   options.gradual_transition_threshold * 0.85f) {
            ++end;
        }

        if (end - start + 1 < 2) {
            continue;
        }

        f32 average = 0.0f;
        f32 peak = 0.0f;
        for (i32 j = start; j <= end; ++j) {
            average += scores[static_cast<std::size_t>(j)];
            peak = std::max(peak, scores[static_cast<std::size_t>(j)]);
        }
        average /= static_cast<f32>(end - start + 1);

        const f32 endpoints = diff(signatures[static_cast<std::size_t>(start)],
                                   signatures[static_cast<std::size_t>(end + 1)]);
        if (average < options.gradual_transition_threshold ||
            endpoints < std::max(options.gradual_transition_threshold + 0.06f, average) ||
            peak >= options.hard_cut_threshold * 1.10f) {
            i = end;
            continue;
        }

        const i32 split = std::clamp((start + end + 1) / 2, start, end);
        candidates.push_back(
            Candidate{ShotBoundaryKind::GradualTransition,
                      start,
                      end + 1,
                      split,
                      split + 1,
                      average,
                      clamp01(0.45f +
                              0.25f * (static_cast<f32>(end - start + 1) /
                                       static_cast<f32>(std::max(2,
                                                                 options.maximum_transition_span))) +
                              0.30f *
                                  ((endpoints - options.gradual_transition_threshold) /
                                   std::max(1.0e-4f,
                                            1.0f - options.gradual_transition_threshold))),
                      false});
        i = end;
    }

    std::sort(candidates.begin(),
              candidates.end(),
              [](const Candidate& lhs, const Candidate& rhs) {
                  if (lhs.before_frame_index != rhs.before_frame_index) {
                      return lhs.before_frame_index < rhs.before_frame_index;
                  }
                  if (lhs.forced != rhs.forced) {
                      return lhs.forced > rhs.forced;
                  }
                  if (lhs.kind != rhs.kind) {
                      return lhs.kind == ShotBoundaryKind::HardCut;
                  }
                  return lhs.confidence > rhs.confidence;
              });

    std::vector<Candidate> deduped;
    for (const auto& candidate : candidates) {
        if (!deduped.empty()) {
            auto& prev = deduped.back();
            const bool overlap =
                candidate.transition_start_frame_index <= prev.transition_end_frame_index &&
                prev.transition_start_frame_index <= candidate.transition_end_frame_index;
            const bool nearby =
                std::abs(candidate.before_frame_index - prev.before_frame_index) <= 1;
            if (overlap || nearby) {
                const f32 rank = (candidate.forced ? 3.0f : 0.0f) +
                                 (candidate.kind == ShotBoundaryKind::HardCut ? 1.0f : 0.0f) +
                                 candidate.confidence;
                const f32 prev_rank = (prev.forced ? 3.0f : 0.0f) +
                                      (prev.kind == ShotBoundaryKind::HardCut ? 1.0f : 0.0f) +
                                      prev.confidence;
                if (rank > prev_rank) {
                    prev = candidate;
                }
                continue;
            }
        }

        deduped.push_back(candidate);
    }

    std::vector<Candidate> accepted;
    i32 shot_start = 0;
    for (const auto& candidate : deduped) {
        const i32 shot_length = candidate.before_frame_index - shot_start + 1;
        if (!candidate.forced && shot_length < options.minimum_shot_length) {
            continue;
        }
        if (candidate.after_frame_index >= static_cast<i32>(signatures.size())) {
            continue;
        }

        accepted.push_back(candidate);
        shot_start = candidate.after_frame_index;
    }

    while (!accepted.empty()) {
        const i32 tail =
            static_cast<i32>(signatures.size()) - accepted.back().after_frame_index;
        if (accepted.back().forced || tail >= options.minimum_shot_length) {
            break;
        }
        accepted.pop_back();
    }

    return accepted;
}

i32 choose_keyframe(const std::vector<Signature>& signatures,
                    i32 start,
                    i32 end,
                    const Aggregate& aggregate) {
    const f32 midpoint = 0.5f * static_cast<f32>(start + end);
    const f32 half_extent =
        std::max(1.0f, 0.5f * static_cast<f32>(end - start + 1));

    i32 best_index = start;
    f32 best_score = std::numeric_limits<f32>::lowest();
    for (i32 i = start; i <= end; ++i) {
        const auto& signature = signatures[static_cast<std::size_t>(i)];
        const f32 representative = 1.0f - diff(signature, aggregate);
        const f32 centered =
            1.0f - std::abs(static_cast<f32>(i) - midpoint) / half_extent;
        const f32 score = 0.55f * (signature.quality / 100.0f) +
                          0.30f * representative +
                          0.15f * clamp01(centered);
        if (score > best_score) {
            best_score = score;
            best_index = i;
        }
    }

    return best_index;
}

ContentTags build_summary(const std::vector<Signature>& signatures,
                          i32 keyframe,
                          const Aggregate& aggregate) {
    ContentTags summary;
    const auto content =
        analyze_content(*signatures[static_cast<std::size_t>(keyframe)].frame->image);
    if (content.ok()) {
        summary = content.value();
    }

    summary.brightness = aggregate.brightness;
    summary.contrast = aggregate.contrast;
    summary.saturation = aggregate.saturation;
    summary.sharpness = aggregate.sharpness;
    summary.is_blurry = aggregate.blurry;

    return summary;
}

std::vector<ShotInfo> build_shots(const std::vector<Signature>& signatures,
                                  const std::vector<Candidate>& boundaries) {
    std::vector<ShotInfo> shots;
    if (signatures.empty()) {
        return shots;
    }

    i32 start = 0;
    i32 shot_index = 0;
    for (std::size_t boundary_index = 0; boundary_index <= boundaries.size();
         ++boundary_index) {
        const i32 end = boundary_index < boundaries.size()
                            ? boundaries[boundary_index].before_frame_index
                            : static_cast<i32>(signatures.size()) - 1;
        if (end < start) {
            if (boundary_index < boundaries.size()) {
                start = boundaries[boundary_index].after_frame_index;
            }
            continue;
        }

        Aggregate aggregate = aggregate_signatures(signatures, start, end);
        const i32 keyframe = choose_keyframe(signatures, start, end, aggregate);

        f32 motion_sum = 0.0f;
        i32 motion_pairs = 0;
        for (i32 i = start; i < end; ++i) {
            motion_sum += diff(signatures[static_cast<std::size_t>(i)],
                               signatures[static_cast<std::size_t>(i + 1)]);
            ++motion_pairs;
        }

        ShotSegment shot;
        shot.source_id = signatures[static_cast<std::size_t>(start)].frame->source_id;
        shot.shot_index = shot_index++;
        shot.start_frame_index = start;
        shot.end_frame_index = end;
        shot.start_frame_number =
            signatures[static_cast<std::size_t>(start)].frame->frame_number;
        shot.end_frame_number =
            signatures[static_cast<std::size_t>(end)].frame->frame_number;
        shot.start_timestamp_seconds =
            signatures[static_cast<std::size_t>(start)].frame->timestamp_seconds;
        shot.end_timestamp_seconds =
            signatures[static_cast<std::size_t>(end)].frame->timestamp_seconds;
        shot.keyframe_index = keyframe;
        shot.keyframe_number =
            signatures[static_cast<std::size_t>(keyframe)].frame->frame_number;
        shot.keyframe_timestamp_seconds =
            signatures[static_cast<std::size_t>(keyframe)].frame->timestamp_seconds;
        shot.average_quality = aggregate.quality;
        shot.average_motion = motion_pairs > 0
                                  ? motion_sum / static_cast<f32>(motion_pairs)
                                  : 0.0f;
        shot.summary = build_summary(signatures, keyframe, aggregate);

        shots.push_back(ShotInfo{std::move(shot), std::move(aggregate)});

        if (boundary_index < boundaries.size()) {
            start = boundaries[boundary_index].after_frame_index;
        }
    }

    return shots;
}

Aggregate aggregate_shots(const std::vector<ShotInfo>& shots, i32 start, i32 end) {
    Aggregate aggregate;
    if (shots.empty() || start > end) {
        return aggregate;
    }

    const std::size_t descriptor_size =
        shots[static_cast<std::size_t>(start)].aggregate.descriptor.size();
    const std::size_t histogram_size =
        shots[static_cast<std::size_t>(start)].aggregate.histogram.size();

    aggregate.descriptor.assign(descriptor_size, 0.0f);
    aggregate.histogram.assign(histogram_size, 0.0f);

    std::vector<f64> descriptor_sum(descriptor_size, 0.0);
    std::vector<f64> histogram_sum(histogram_size, 0.0);
    f64 brightness = 0.0;
    f64 contrast = 0.0;
    f64 saturation = 0.0;
    f64 sharpness = 0.0;
    f64 quality = 0.0;
    i32 blurry_count = 0;
    i32 count = 0;

    for (i32 i = start; i <= end; ++i) {
        const auto& shot = shots[static_cast<std::size_t>(i)].aggregate;
        for (std::size_t j = 0; j < descriptor_size; ++j) {
            descriptor_sum[j] += shot.descriptor[j];
        }
        for (std::size_t j = 0; j < histogram_size; ++j) {
            histogram_sum[j] += shot.histogram[j];
        }
        brightness += shot.brightness;
        contrast += shot.contrast;
        saturation += shot.saturation;
        sharpness += shot.sharpness;
        quality += shot.quality;
        blurry_count += shot.blurry ? 1 : 0;
        ++count;
    }

    const f64 inv = 1.0 / static_cast<f64>(std::max(1, count));
    for (std::size_t j = 0; j < descriptor_size; ++j) {
        aggregate.descriptor[j] = static_cast<f32>(descriptor_sum[j] * inv);
    }
    for (std::size_t j = 0; j < histogram_size; ++j) {
        aggregate.histogram[j] = static_cast<f32>(histogram_sum[j] * inv);
    }
    aggregate.brightness = static_cast<f32>(brightness * inv);
    aggregate.contrast = static_cast<f32>(contrast * inv);
    aggregate.saturation = static_cast<f32>(saturation * inv);
    aggregate.sharpness = static_cast<f32>(sharpness * inv);
    aggregate.quality = static_cast<f32>(quality * inv);
    aggregate.blurry = blurry_count * 2 >= std::max(1, count);

    return aggregate;
}

f32 overlap(const std::vector<std::string>& lhs, const std::vector<std::string>& rhs) {
    if (lhs.empty() || rhs.empty()) {
        return 0.0f;
    }

    i32 hit = 0;
    for (const auto& tag : lhs) {
        hit += std::find(rhs.begin(), rhs.end(), tag) != rhs.end() ? 1 : 0;
    }

    const i32 total = static_cast<i32>(lhs.size() + rhs.size() - hit);
    return total > 0 ? clamp01(static_cast<f32>(hit) / static_cast<f32>(total))
                     : 0.0f;
}

f32 scene_similarity(const ShotInfo& lhs, const ShotInfo& rhs) {
    return clamp01(0.70f * (1.0f - diff(lhs.aggregate, rhs.aggregate)) +
                   0.15f *
                       overlap(lhs.shot.summary.scene_tags, rhs.shot.summary.scene_tags) +
                   0.10f *
                       overlap(lhs.shot.summary.object_tags, rhs.shot.summary.object_tags) +
                   0.05f *
                       overlap(lhs.shot.summary.mood_tags, rhs.shot.summary.mood_tags));
}

std::vector<std::string> top_tags(const std::vector<ShotInfo>& shots,
                                  i32 start,
                                  i32 end,
                                  const std::vector<std::string> ContentTags::*member,
                                  std::size_t limit) {
    std::unordered_map<std::string, std::pair<i32, i32>> scores;
    i32 order = 0;

    for (i32 i = start; i <= end; ++i) {
        for (const auto& tag : shots[static_cast<std::size_t>(i)].shot.summary.*member) {
            auto [it, inserted] = scores.emplace(tag, std::make_pair(0, order++));
            ++it->second.first;
            if (inserted) {
                it->second.second = order - 1;
            }
        }
    }

    std::vector<std::pair<std::string, std::pair<i32, i32>>> ranked(scores.begin(),
                                                                     scores.end());
    std::sort(ranked.begin(),
              ranked.end(),
              [](const auto& lhs, const auto& rhs) {
                  if (lhs.second.first != rhs.second.first) {
                      return lhs.second.first > rhs.second.first;
                  }
                  if (lhs.second.second != rhs.second.second) {
                      return lhs.second.second < rhs.second.second;
                  }
                  return lhs.first < rhs.first;
              });

    std::vector<std::string> tags;
    for (std::size_t i = 0; i < std::min(limit, ranked.size()); ++i) {
        tags.push_back(ranked[i].first);
    }

    return tags;
}

ContentTags merge_scene_summary(const std::vector<ShotInfo>& shots,
                                i32 start,
                                i32 end,
                                const Aggregate& aggregate) {
    ContentTags summary;
    summary.scene_tags = top_tags(shots, start, end, &ContentTags::scene_tags, 4);
    summary.object_tags = top_tags(shots, start, end, &ContentTags::object_tags, 6);
    summary.mood_tags = top_tags(shots, start, end, &ContentTags::mood_tags, 4);
    summary.brightness = aggregate.brightness;
    summary.contrast = aggregate.contrast;
    summary.saturation = aggregate.saturation;
    summary.sharpness = aggregate.sharpness;
    summary.is_blurry = aggregate.blurry;

    for (i32 i = start; i <= end; ++i) {
        summary.has_faces =
            summary.has_faces || shots[static_cast<std::size_t>(i)].shot.summary.has_faces;
        summary.face_count = std::max(summary.face_count,
                                      shots[static_cast<std::size_t>(i)]
                                          .shot.summary.face_count);
    }

    return summary;
}

std::vector<SceneSegment> build_scenes(const std::vector<ShotInfo>& shots,
                                       const VideoAnalysisOptions& options) {
    std::vector<SceneSegment> scenes;
    if (shots.empty()) {
        return scenes;
    }

    i32 start = 0;
    std::vector<f32> similarities;

    auto flush_scene = [&](i32 end) {
        const Aggregate aggregate = aggregate_shots(shots, start, end);
        i32 representative = start;
        f32 best_score = std::numeric_limits<f32>::lowest();
        for (i32 i = start; i <= end; ++i) {
            const f32 score =
                0.55f *
                    (shots[static_cast<std::size_t>(i)].shot.average_quality / 100.0f) +
                0.45f *
                    (1.0f -
                     diff(shots[static_cast<std::size_t>(i)].aggregate, aggregate));
            if (score > best_score) {
                best_score = score;
                representative = i;
            }
        }

        SceneSegment scene;
        scene.source_id = shots[static_cast<std::size_t>(start)].shot.source_id;
        scene.scene_index = static_cast<i32>(scenes.size());
        scene.start_shot_index = start;
        scene.end_shot_index = end;
        scene.start_frame_index =
            shots[static_cast<std::size_t>(start)].shot.start_frame_index;
        scene.end_frame_index =
            shots[static_cast<std::size_t>(end)].shot.end_frame_index;
        scene.start_frame_number =
            shots[static_cast<std::size_t>(start)].shot.start_frame_number;
        scene.end_frame_number =
            shots[static_cast<std::size_t>(end)].shot.end_frame_number;
        scene.start_timestamp_seconds =
            shots[static_cast<std::size_t>(start)].shot.start_timestamp_seconds;
        scene.end_timestamp_seconds =
            shots[static_cast<std::size_t>(end)].shot.end_timestamp_seconds;
        scene.representative_shot_index = representative;
        scene.representative_frame_index =
            shots[static_cast<std::size_t>(representative)].shot.keyframe_index;
        scene.representative_frame_number =
            shots[static_cast<std::size_t>(representative)].shot.keyframe_number;
        scene.average_quality = aggregate.quality;
        scene.confidence = similarities.empty()
                               ? clamp01(0.55f + 0.35f *
                                                     (scene.average_quality / 100.0f))
                               : clamp01(std::accumulate(similarities.begin(),
                                                         similarities.end(),
                                                         0.0f) /
                                         static_cast<f32>(similarities.size()));
        scene.summary = merge_scene_summary(shots, start, end, aggregate);

        scenes.push_back(std::move(scene));
    };

    for (i32 i = 1; i < static_cast<i32>(shots.size()); ++i) {
        const bool source_changed =
            shots[static_cast<std::size_t>(i - 1)].shot.source_id !=
            shots[static_cast<std::size_t>(i)].shot.source_id;
        const Aggregate running = aggregate_shots(shots, start, i - 1);
        const f32 similarity = clamp01(
            0.55f * scene_similarity(shots[static_cast<std::size_t>(i - 1)],
                                     shots[static_cast<std::size_t>(i)]) +
            0.45f * (1.0f -
                     diff(shots[static_cast<std::size_t>(i)].aggregate, running)));
        if (!source_changed && similarity >= options.scene_similarity_threshold) {
            similarities.push_back(similarity);
            continue;
        }

        flush_scene(i - 1);
        start = i;
        similarities.clear();
    }

    flush_scene(static_cast<i32>(shots.size()) - 1);
    return scenes;
}

} // namespace

Result<VideoAnalysisResult> analyze_video_sequence(
    std::span<const VideoAnalysisFrame> frames,
    const VideoAnalysisOptions& options) {
    HOLA_TRY(validate_options(options));
    HOLA_TRY(validate_frames(frames));

    std::vector<Signature> signatures;
    signatures.reserve(frames.size());
    for (const auto& frame : frames) {
        signatures.push_back(make_signature(frame, options));
    }

    const auto boundaries = detect_boundaries(signatures, options);
    const auto shots = build_shots(signatures, boundaries);

    VideoAnalysisResult result;
    result.shot_boundaries.reserve(boundaries.size());
    for (const auto& candidate : boundaries) {
        ShotBoundary boundary;
        boundary.kind = candidate.kind;
        boundary.transition_start_frame_index = candidate.transition_start_frame_index;
        boundary.transition_end_frame_index = candidate.transition_end_frame_index;
        boundary.before_frame_index = candidate.before_frame_index;
        boundary.after_frame_index = candidate.after_frame_index;
        boundary.before_frame_number =
            frames[static_cast<std::size_t>(candidate.before_frame_index)].frame_number;
        boundary.after_frame_number =
            frames[static_cast<std::size_t>(candidate.after_frame_index)].frame_number;
        boundary.score = candidate.score;
        boundary.confidence = candidate.confidence;
        result.shot_boundaries.push_back(boundary);
    }

    result.shots.reserve(shots.size());
    for (const auto& shot : shots) {
        result.shots.push_back(shot.shot);
    }

    result.scenes = build_scenes(shots, options);
    return result;
}

} // namespace hola::ai
