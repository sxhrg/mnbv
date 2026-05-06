#include "hola/cv/ocr_region.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

namespace hola::cv {

namespace {

struct ComponentStats {
    i32 min_x = std::numeric_limits<i32>::max();
    i32 min_y = std::numeric_limits<i32>::max();
    i32 max_x = std::numeric_limits<i32>::lowest();
    i32 max_y = std::numeric_limits<i32>::lowest();
    i32 pixel_count = 0;

    [[nodiscard]] f32 width() const noexcept {
        return pixel_count > 0 ? static_cast<f32>(max_x - min_x + 1) : 0.0f;
    }

    [[nodiscard]] f32 height() const noexcept {
        return pixel_count > 0 ? static_cast<f32>(max_y - min_y + 1) : 0.0f;
    }

    [[nodiscard]] f32 area() const noexcept {
        return width() * height();
    }

    [[nodiscard]] f32 fill_ratio() const noexcept {
        const f32 box_area = area();
        if (box_area <= 0.0f) {
            return 0.0f;
        }
        return static_cast<f32>(pixel_count) / box_area;
    }

    [[nodiscard]] geo::Rect2f bounds() const noexcept {
        if (pixel_count <= 0) {
            return geo::Rect2f(0.0f, 0.0f, 0.0f, 0.0f);
        }
        return geo::Rect2f(static_cast<f32>(min_x),
                           static_cast<f32>(min_y),
                           width(),
                           height());
    }
};

struct MutableLine {
    std::vector<TextRegion> words;
    geo::Rect2f bounds;
    f32 baseline_sum = 0.0f;
    f32 baseline_weight = 0.0f;
    f32 mean_height = 0.0f;

    void add(const TextRegion& region) {
        if (words.empty()) {
            bounds = region.bounds;
        } else {
            bounds = bounds.united(region.bounds);
        }

        words.push_back(region);

        const f32 weight = std::max(region.bounds.height(), 1.0f);
        baseline_sum += region.bounds.bottom() * weight;
        baseline_weight += weight;

        const f32 count = static_cast<f32>(words.size());
        mean_height += (region.bounds.height() - mean_height) / count;
    }

    [[nodiscard]] TextLine finalize() {
        std::sort(words.begin(), words.end(), [](const TextRegion& a, const TextRegion& b) {
            if (a.bounds.left() != b.bounds.left()) {
                return a.bounds.left() < b.bounds.left();
            }
            return a.bounds.top() < b.bounds.top();
        });

        TextLine line;
        line.words = words;
        line.line_bounds = bounds;
        line.baseline_y =
            baseline_weight > 0.0f ? baseline_sum / baseline_weight : bounds.bottom();
        return line;
    }
};

struct MutableBlock {
    std::vector<TextLine> lines;
    geo::Rect2f bounds;
    f32 mean_line_height = 0.0f;

    void add(const TextLine& line) {
        if (lines.empty()) {
            bounds = line.line_bounds;
        } else {
            bounds = bounds.united(line.line_bounds);
        }

        lines.push_back(line);

        const f32 count = static_cast<f32>(lines.size());
        mean_line_height += (line.line_bounds.height() - mean_line_height) / count;
    }

    [[nodiscard]] TextBlock finalize() {
        std::sort(lines.begin(), lines.end(), [](const TextLine& a, const TextLine& b) {
            if (a.line_bounds.top() != b.line_bounds.top()) {
                return a.line_bounds.top() < b.line_bounds.top();
            }
            return a.line_bounds.left() < b.line_bounds.left();
        });

        TextBlock block;
        block.lines = lines;
        block.block_bounds = bounds;
        return block;
    }
};

struct BinaryCandidate {
    std::vector<ComponentStats> glyphs;
    f32 score = 0.0f;
};

[[nodiscard]] geo::Rect2f union_rect(const geo::Rect2f& a, const geo::Rect2f& b) {
    if (a.is_empty()) {
        return b;
    }
    if (b.is_empty()) {
        return a;
    }
    return a.united(b);
}

[[nodiscard]] f32 vertical_overlap_ratio(const geo::Rect2f& a, const geo::Rect2f& b) {
    const f32 overlap = std::min(a.bottom(), b.bottom()) - std::max(a.top(), b.top());
    if (overlap <= 0.0f) {
        return 0.0f;
    }
    return overlap / std::max(1.0f, std::min(a.height(), b.height()));
}

[[nodiscard]] f32 horizontal_overlap_ratio(const geo::Rect2f& a, const geo::Rect2f& b) {
    const f32 overlap = std::min(a.right(), b.right()) - std::max(a.left(), b.left());
    if (overlap <= 0.0f) {
        return 0.0f;
    }
    return overlap / std::max(1.0f, std::min(a.width(), b.width()));
}

[[nodiscard]] f32 horizontal_gap(const geo::Rect2f& a, const geo::Rect2f& b) {
    if (a.right() < b.left()) {
        return b.left() - a.right();
    }
    if (b.right() < a.left()) {
        return a.left() - b.right();
    }
    return 0.0f;
}

[[nodiscard]] std::vector<ComponentStats> extract_components(const u8* binary,
                                                             i32 width,
                                                             i32 height) {
    std::vector<ComponentStats> components;
    if (!binary || width <= 0 || height <= 0) {
        return components;
    }

    const std::size_t total =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    std::vector<u8> visited(total, u8(0));
    std::vector<i32> stack;
    stack.reserve(256);

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const std::size_t seed_index =
                static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                static_cast<std::size_t>(x);
            if (binary[seed_index] == 0 || visited[seed_index] != 0) {
                continue;
            }

            visited[seed_index] = u8(1);
            stack.push_back(static_cast<i32>(seed_index));

            ComponentStats stats;
            while (!stack.empty()) {
                const i32 index = stack.back();
                stack.pop_back();

                const i32 current_y = index / width;
                const i32 current_x = index - current_y * width;
                stats.min_x = std::min(stats.min_x, current_x);
                stats.min_y = std::min(stats.min_y, current_y);
                stats.max_x = std::max(stats.max_x, current_x);
                stats.max_y = std::max(stats.max_y, current_y);
                ++stats.pixel_count;

                for (i32 dy = -1; dy <= 1; ++dy) {
                    for (i32 dx = -1; dx <= 1; ++dx) {
                        if (dx == 0 && dy == 0) {
                            continue;
                        }

                        const i32 nx = current_x + dx;
                        const i32 ny = current_y + dy;
                        if (nx < 0 || ny < 0 || nx >= width || ny >= height) {
                            continue;
                        }

                        const std::size_t neighbor_index =
                            static_cast<std::size_t>(ny) * static_cast<std::size_t>(width) +
                            static_cast<std::size_t>(nx);
                        if (binary[neighbor_index] == 0 || visited[neighbor_index] != 0) {
                            continue;
                        }

                        visited[neighbor_index] = u8(1);
                        stack.push_back(static_cast<i32>(neighbor_index));
                    }
                }
            }

            if (stats.pixel_count > 0) {
                components.push_back(stats);
            }
        }
    }

    return components;
}

[[nodiscard]] f32 median_of(std::vector<f32> values, f32 fallback) {
    if (values.empty()) {
        return fallback;
    }

    const std::size_t mid = values.size() / 2;
    std::nth_element(values.begin(),
                     values.begin() + static_cast<std::ptrdiff_t>(mid),
                     values.end());
    f32 median = values[mid];
    if ((values.size() % 2) == 0) {
        const auto max_it = std::max_element(values.begin(),
                                             values.begin() +
                                                 static_cast<std::ptrdiff_t>(mid));
        median = (median + *max_it) * 0.5f;
    }
    return median;
}

[[nodiscard]] bool is_candidate_glyph(const ComponentStats& component,
                                      i32 image_width,
                                      i32 image_height) {
    if (component.pixel_count <= 0) {
        return false;
    }

    const f32 width = component.width();
    const f32 height = component.height();
    const f32 area = component.area();
    const f32 fill = component.fill_ratio();
    if (width < 3.0f || height < 3.0f || area < 9.0f) {
        return false;
    }
    if (width > static_cast<f32>(image_width) * 0.8f ||
        height > static_cast<f32>(image_height) * 0.8f) {
        return false;
    }

    const f32 aspect = width / std::max(height, 1.0f);
    if (aspect < 0.08f || aspect > 24.0f) {
        return false;
    }
    if (fill < 0.05f || fill > 0.98f) {
        return false;
    }

    return true;
}

[[nodiscard]] BinaryCandidate evaluate_binary_candidate(const u8* binary,
                                                        i32 width,
                                                        i32 height) {
    BinaryCandidate candidate;
    if (!binary || width <= 0 || height <= 0) {
        return candidate;
    }

    const auto components = extract_components(binary, width, height);
    candidate.glyphs.reserve(components.size());

    i32 foreground_pixels = 0;
    for (const auto& component : components) {
        foreground_pixels += component.pixel_count;
        if (is_candidate_glyph(component, width, height)) {
            candidate.glyphs.push_back(component);
        }
    }

    const f32 image_area = static_cast<f32>(width) * static_cast<f32>(height);
    const f32 foreground_ratio =
        image_area > 0.0f ? static_cast<f32>(foreground_pixels) / image_area : 0.0f;

    f32 density_score = 0.0f;
    for (const auto& glyph : candidate.glyphs) {
        density_score += 1.0f - std::abs(glyph.fill_ratio() - 0.35f) / 0.35f;
    }
    if (!candidate.glyphs.empty()) {
        density_score /= static_cast<f32>(candidate.glyphs.size());
    }
    density_score = std::clamp(density_score, 0.0f, 1.0f);

    const f32 sparsity_score =
        std::clamp(1.0f - std::abs(foreground_ratio - 0.15f) / 0.15f, 0.0f, 1.0f);
    candidate.score = static_cast<f32>(candidate.glyphs.size()) * 2.0f +
                      density_score * 2.0f + sparsity_score * 4.0f;
    return candidate;
}

[[nodiscard]] f32 estimate_region_confidence(const geo::Rect2f& bounds,
                                             i32 pixel_count,
                                             i32 component_count,
                                             f32 median_height) {
    const f32 area = std::max(bounds.width() * bounds.height(), 1.0f);
    const f32 fill_ratio = static_cast<f32>(pixel_count) / area;
    const f32 density_score =
        std::clamp(1.0f - std::abs(fill_ratio - 0.3f) / 0.3f, 0.0f, 1.0f);
    const f32 size_score =
        std::clamp(bounds.height() / std::max(median_height, 1.0f), 0.0f, 1.0f);
    const f32 group_score = std::clamp(static_cast<f32>(component_count) / 4.0f, 0.0f, 1.0f);
    return std::clamp(0.25f + density_score * 0.35f + size_score * 0.2f + group_score * 0.2f,
                      0.0f,
                      1.0f);
}

[[nodiscard]] bool can_join_line(const MutableLine& line,
                                 const TextRegion& region,
                                 const TextLineGroupingParams& params) {
    if (line.words.empty()) {
        return true;
    }

    const f32 ref_height = std::max(1.0f, 0.5f * (line.mean_height + region.bounds.height()));
    const f32 center_delta = std::abs(line.bounds.center().y - region.bounds.center().y);
    if (center_delta > params.max_vertical_center_delta_ratio * ref_height) {
        return false;
    }

    if (vertical_overlap_ratio(line.bounds, region.bounds) < params.min_vertical_overlap_ratio) {
        return false;
    }

    if (horizontal_gap(line.bounds, region.bounds) >
        params.max_horizontal_gap_ratio * ref_height) {
        return false;
    }

    return true;
}

[[nodiscard]] bool can_join_block(const MutableBlock& block,
                                  const TextLine& line,
                                  const TextBlockGroupingParams& params) {
    if (block.lines.empty()) {
        return true;
    }

    const TextLine& anchor = block.lines.back();
    const f32 ref_height =
        std::max(1.0f, 0.5f * (block.mean_line_height + line.line_bounds.height()));
    const f32 vertical_gap =
        std::max(0.0f, line.line_bounds.top() - anchor.line_bounds.bottom());
    if (vertical_gap > params.max_line_gap_ratio * ref_height) {
        return false;
    }

    const f32 overlap = horizontal_overlap_ratio(block.bounds, line.line_bounds);
    const f32 left_drift =
        std::abs(line.line_bounds.left() - block.bounds.left()) / ref_height;
    const f32 center_drift =
        std::abs(line.line_bounds.center().x - block.bounds.center().x) / ref_height;
    if (overlap < params.min_horizontal_overlap_ratio &&
        left_drift > params.max_left_drift_ratio &&
        center_drift > params.max_center_drift_ratio) {
        return false;
    }

    return true;
}

} // namespace

void connected_components(const u8* binary,
                          i32 width,
                          i32 height,
                          std::vector<geo::Rect2f>& rects) {
    rects.clear();
    const auto components = extract_components(binary, width, height);
    rects.reserve(components.size());
    for (const auto& component : components) {
        rects.push_back(component.bounds());
    }
}

std::vector<TextRegion> detect_text_regions_simple(const f32* gray,
                                                   i32 width,
                                                   i32 height,
                                                   f32 threshold) {
    std::vector<TextRegion> regions;
    if (!gray || width <= 0 || height <= 0) {
        return regions;
    }

    const f32 clamped_threshold =
        std::isfinite(threshold) ? std::clamp(threshold, 0.0f, 1.0f) : 0.5f;
    const std::size_t total =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

    std::vector<u8> dark_binary(total, u8(0));
    std::vector<u8> light_binary(total, u8(0));
    for (std::size_t index = 0; index < total; ++index) {
        const f32 value = gray[index];
        dark_binary[index] = value <= clamped_threshold ? u8(255) : u8(0);
        light_binary[index] = value >= clamped_threshold ? u8(255) : u8(0);
    }

    BinaryCandidate chosen = evaluate_binary_candidate(dark_binary.data(), width, height);
    const BinaryCandidate light = evaluate_binary_candidate(light_binary.data(), width, height);
    if (light.score > chosen.score) {
        chosen = light;
    }
    if (chosen.glyphs.empty()) {
        return regions;
    }

    std::sort(chosen.glyphs.begin(),
              chosen.glyphs.end(),
              [](const ComponentStats& a, const ComponentStats& b) {
                  const f32 a_center = a.bounds().center().y;
                  const f32 b_center = b.bounds().center().y;
                  if (a_center != b_center) {
                      return a_center < b_center;
                  }
                  return a.min_x < b.min_x;
              });

    std::vector<f32> widths;
    std::vector<f32> heights;
    widths.reserve(chosen.glyphs.size());
    heights.reserve(chosen.glyphs.size());
    for (const auto& glyph : chosen.glyphs) {
        widths.push_back(glyph.width());
        heights.push_back(glyph.height());
    }

    const f32 median_width = median_of(widths, 4.0f);
    const f32 median_height = median_of(heights, 4.0f);
    const f32 gap_threshold =
        std::max(median_width * 1.6f, std::max(1.0f, median_height) * 0.8f);

    std::vector<std::vector<ComponentStats>> rows;
    for (const auto& glyph : chosen.glyphs) {
        const geo::Rect2f bounds = glyph.bounds();

        std::size_t best_row = rows.size();
        f32 best_score = std::numeric_limits<f32>::lowest();
        for (std::size_t row_index = 0; row_index < rows.size(); ++row_index) {
            const auto& row = rows[row_index];
            if (row.empty()) {
                continue;
            }

            geo::Rect2f row_bounds = row.front().bounds();
            f32 mean_row_height = row.front().height();
            for (std::size_t index = 1; index < row.size(); ++index) {
                row_bounds = union_rect(row_bounds, row[index].bounds());
                mean_row_height +=
                    (row[index].height() - mean_row_height) / static_cast<f32>(index + 1);
            }

            const f32 overlap = vertical_overlap_ratio(row_bounds, bounds);
            const f32 center_delta = std::abs(row_bounds.center().y - bounds.center().y);
            const f32 ref_height = std::max(1.0f, 0.5f * (mean_row_height + glyph.height()));
            if (overlap < 0.2f || center_delta > ref_height) {
                continue;
            }

            const f32 score = overlap * 4.0f - center_delta / ref_height;
            if (score > best_score) {
                best_score = score;
                best_row = row_index;
            }
        }

        if (best_row == rows.size()) {
            rows.push_back({glyph});
        } else {
            rows[best_row].push_back(glyph);
        }
    }

    for (auto& row : rows) {
        std::sort(row.begin(), row.end(), [](const ComponentStats& a, const ComponentStats& b) {
            return a.min_x < b.min_x;
        });

        geo::Rect2f word_bounds;
        i32 word_pixels = 0;
        i32 word_components = 0;
        i32 last_max_x = 0;
        bool has_word = false;

        const auto flush_word = [&]() {
            if (!has_word || word_bounds.is_empty()) {
                return;
            }

            TextRegion region;
            region.bounds = word_bounds;
            region.confidence =
                estimate_region_confidence(word_bounds, word_pixels, word_components, median_height);
            regions.push_back(std::move(region));
        };

        for (const auto& glyph : row) {
            const geo::Rect2f glyph_bounds = glyph.bounds();
            if (!has_word) {
                word_bounds = glyph_bounds;
                word_pixels = glyph.pixel_count;
                word_components = 1;
                last_max_x = glyph.max_x;
                has_word = true;
                continue;
            }

            const f32 gap = static_cast<f32>(glyph.min_x - last_max_x - 1);
            if (gap > gap_threshold) {
                flush_word();
                word_bounds = glyph_bounds;
                word_pixels = glyph.pixel_count;
                word_components = 1;
            } else {
                word_bounds = union_rect(word_bounds, glyph_bounds);
                word_pixels += glyph.pixel_count;
                ++word_components;
            }

            last_max_x = glyph.max_x;
        }

        flush_word();
    }

    std::sort(regions.begin(), regions.end(), [](const TextRegion& a, const TextRegion& b) {
        if (a.bounds.top() != b.bounds.top()) {
            return a.bounds.top() < b.bounds.top();
        }
        return a.bounds.left() < b.bounds.left();
    });

    return regions;
}

std::vector<TextLine> group_text_lines(std::span<const TextRegion> regions,
                                       const TextLineGroupingParams& params) {
    std::vector<TextLine> lines;
    if (regions.empty()) {
        return lines;
    }

    std::vector<TextRegion> sorted;
    sorted.reserve(regions.size());
    for (const auto& region : regions) {
        if (region.is_valid()) {
            sorted.push_back(region);
        }
    }
    if (sorted.empty()) {
        return lines;
    }

    std::sort(sorted.begin(), sorted.end(), [](const TextRegion& a, const TextRegion& b) {
        const f32 ay = a.bounds.center().y;
        const f32 by = b.bounds.center().y;
        if (ay != by) {
            return ay < by;
        }
        return a.bounds.left() < b.bounds.left();
    });

    std::vector<MutableLine> grouped;
    for (const auto& region : sorted) {
        std::size_t best_index = grouped.size();
        f32 best_score = std::numeric_limits<f32>::lowest();

        for (std::size_t line_index = 0; line_index < grouped.size(); ++line_index) {
            const auto& line = grouped[line_index];
            if (!can_join_line(line, region, params)) {
                continue;
            }

            const f32 overlap = vertical_overlap_ratio(line.bounds, region.bounds);
            const f32 center_delta =
                std::abs(line.bounds.center().y - region.bounds.center().y);
            const f32 ref_height =
                std::max(1.0f, 0.5f * (line.mean_height + region.bounds.height()));
            const f32 score = overlap * 4.0f - center_delta / ref_height;
            if (score > best_score) {
                best_score = score;
                best_index = line_index;
            }
        }

        if (best_index == grouped.size()) {
            MutableLine line;
            line.add(region);
            grouped.push_back(std::move(line));
        } else {
            grouped[best_index].add(region);
        }
    }

    lines.reserve(grouped.size());
    for (auto& line : grouped) {
        lines.push_back(line.finalize());
    }

    std::sort(lines.begin(), lines.end(), [](const TextLine& a, const TextLine& b) {
        if (a.line_bounds.top() != b.line_bounds.top()) {
            return a.line_bounds.top() < b.line_bounds.top();
        }
        return a.line_bounds.left() < b.line_bounds.left();
    });
    return lines;
}

std::vector<TextBlock> group_text_blocks(std::span<const TextLine> lines,
                                         const TextBlockGroupingParams& params) {
    std::vector<TextBlock> blocks;
    if (lines.empty()) {
        return blocks;
    }

    std::vector<TextLine> sorted(lines.begin(), lines.end());
    sorted.erase(std::remove_if(sorted.begin(),
                                sorted.end(),
                                [](const TextLine& line) { return line.line_bounds.is_empty(); }),
                 sorted.end());
    if (sorted.empty()) {
        return blocks;
    }

    std::sort(sorted.begin(), sorted.end(), [](const TextLine& a, const TextLine& b) {
        if (a.line_bounds.top() != b.line_bounds.top()) {
            return a.line_bounds.top() < b.line_bounds.top();
        }
        return a.line_bounds.left() < b.line_bounds.left();
    });

    std::vector<MutableBlock> grouped;
    for (const auto& line : sorted) {
        std::size_t best_index = grouped.size();
        f32 best_score = std::numeric_limits<f32>::lowest();

        for (std::size_t block_index = 0; block_index < grouped.size(); ++block_index) {
            const auto& block = grouped[block_index];
            if (!can_join_block(block, line, params)) {
                continue;
            }

            const f32 overlap = horizontal_overlap_ratio(block.bounds, line.line_bounds);
            const f32 center_drift =
                std::abs(line.line_bounds.center().x - block.bounds.center().x);
            const f32 ref_height =
                std::max(1.0f, 0.5f * (block.mean_line_height + line.line_bounds.height()));
            const f32 score = overlap * 4.0f - center_drift / ref_height;
            if (score > best_score) {
                best_score = score;
                best_index = block_index;
            }
        }

        if (best_index == grouped.size()) {
            MutableBlock block;
            block.add(line);
            grouped.push_back(std::move(block));
        } else {
            grouped[best_index].add(line);
        }
    }

    blocks.reserve(grouped.size());
    for (auto& block : grouped) {
        blocks.push_back(block.finalize());
    }

    std::sort(blocks.begin(), blocks.end(), [](const TextBlock& a, const TextBlock& b) {
        if (a.block_bounds.top() != b.block_bounds.top()) {
            return a.block_bounds.top() < b.block_bounds.top();
        }
        return a.block_bounds.left() < b.block_bounds.left();
    });
    return blocks;
}

std::vector<TextBlock> detect_text_blocks_simple(const f32* gray,
                                                 i32 width,
                                                 i32 height,
                                                 f32 threshold,
                                                 const TextLineGroupingParams& line_params,
                                                 const TextBlockGroupingParams& block_params) {
    const auto regions = detect_text_regions_simple(gray, width, height, threshold);
    const auto lines = group_text_lines(regions, line_params);
    return group_text_blocks(lines, block_params);
}

} // namespace hola::cv
