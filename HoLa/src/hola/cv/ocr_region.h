#pragma once

#include "hola/core/geometry2d.h"
#include "hola/core/types.h"

#include <span>
#include <string>
#include <vector>

namespace hola::cv {

struct TextRegion {
    geo::Rect2f bounds;
    f32 confidence = 0.0f;
    std::vector<geo::Point2f> contour;
    std::vector<std::string> tags;

    [[nodiscard]] bool is_valid() const noexcept {
        return !bounds.is_empty() &&
               bounds.width() > 0.0f &&
               bounds.height() > 0.0f;
    }
};

struct TextLine {
    std::vector<TextRegion> words;
    geo::Rect2f line_bounds;
    f32 baseline_y = 0.0f;

    [[nodiscard]] bool is_valid() const noexcept {
        return !words.empty() && !line_bounds.is_empty();
    }
};

struct TextBlock {
    std::vector<TextLine> lines;
    geo::Rect2f block_bounds;

    [[nodiscard]] bool is_valid() const noexcept {
        return !lines.empty() && !block_bounds.is_empty();
    }
};

struct TextLineGroupingParams {
    f32 max_vertical_center_delta_ratio = 0.9f;
    f32 min_vertical_overlap_ratio = 0.2f;
    f32 max_horizontal_gap_ratio = 4.0f;
};

struct TextBlockGroupingParams {
    f32 max_line_gap_ratio = 2.5f;
    f32 min_horizontal_overlap_ratio = 0.2f;
    f32 max_left_drift_ratio = 2.0f;
    f32 max_center_drift_ratio = 3.5f;
};

void connected_components(const u8* binary,
                          i32 width,
                          i32 height,
                          std::vector<geo::Rect2f>& rects);

std::vector<TextRegion> detect_text_regions_simple(const f32* gray,
                                                   i32 width,
                                                   i32 height,
                                                   f32 threshold = 0.5f);

std::vector<TextLine> group_text_lines(
    std::span<const TextRegion> regions,
    const TextLineGroupingParams& params = {});

std::vector<TextBlock> group_text_blocks(
    std::span<const TextLine> lines,
    const TextBlockGroupingParams& params = {});

std::vector<TextBlock> detect_text_blocks_simple(
    const f32* gray,
    i32 width,
    i32 height,
    f32 threshold = 0.5f,
    const TextLineGroupingParams& line_params = {},
    const TextBlockGroupingParams& block_params = {});

} // namespace hola::cv
