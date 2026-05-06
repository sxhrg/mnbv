#include "hola/cv/mask_bridge.h"

#include "hola/algo/math_utils.h"
#include "hola/cv/features.h"
#include "hola/cv/morphology.h"
#include "hola/cv/segmentation.h"
#include "hola/img/convert.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace hola::cv {

namespace {

constexpr f32 kSqrt3 = 1.7320508f;
constexpr f32 kEpsilon = 1.0e-6f;

struct RgbSample {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
};

struct LabeledComponent {
    i32 label = 0;
    i32 pixel_count = 0;
    f64 sum_x = 0.0;
    f64 sum_y = 0.0;
    f64 score_sum = 0.0;
};

struct ComponentLabeling {
    i32 width = 0;
    i32 height = 0;
    std::vector<i32> labels;
    std::vector<LabeledComponent> components;
};

struct BoundaryMetrics {
    f32 mean_edge_strength = 0.0f;
    f32 boundary_density = 0.0f;
};

f32 read_gray(const img::Image& image, i32 x, i32 y) {
    const f32* row = reinterpret_cast<const f32*>(image.row(y));
    return row[x * 4];
}

void write_gray(img::Image& image, i32 x, i32 y, f32 value) {
    f32* row = reinterpret_cast<f32*>(image.row(y));
    const i32 offset = x * 4;
    row[offset + 0] = value;
    row[offset + 1] = value;
    row[offset + 2] = value;
    row[offset + 3] = 1.0f;
}

RgbSample read_rgb(const img::Image& image, i32 x, i32 y) {
    const f32* row = reinterpret_cast<const f32*>(image.row(y));
    const i32 offset = x * 4;
    return {row[offset + 0], row[offset + 1], row[offset + 2]};
}

Result<std::shared_ptr<img::Image>> create_gray_image(i32 width, i32 height) {
    auto result = img::Image::create(width, height, PixelFormat::RGBA32F);
    if (!result.ok()) {
        return result.error();
    }
    auto image = result.value();
    image->fill(0.0f, 0.0f, 0.0f, 1.0f);
    return image;
}

Result<std::shared_ptr<img::Image>> ensure_rgba32f(const img::Image& image) {
    if (image.format() == PixelFormat::RGBA32F) {
        return std::shared_ptr<img::Image>(image.clone());
    }
    return img::convert(image, PixelFormat::RGBA32F);
}

Result<std::shared_ptr<img::Image>> ensure_gray32f(const img::Image& image) {
    return to_grayscale(image);
}

void normalize_gray_in_place(img::Image& image) {
    f32 min_value = std::numeric_limits<f32>::max();
    f32 max_value = std::numeric_limits<f32>::lowest();
    for (i32 y = 0; y < image.height(); ++y) {
        for (i32 x = 0; x < image.width(); ++x) {
            const f32 value = read_gray(image, x, y);
            min_value = std::min(min_value, value);
            max_value = std::max(max_value, value);
        }
    }

    const f32 range = max_value - min_value;
    if (range <= kEpsilon) {
        for (i32 y = 0; y < image.height(); ++y) {
            for (i32 x = 0; x < image.width(); ++x) {
                write_gray(image, x, y, 0.0f);
            }
        }
        return;
    }

    const f32 inv_range = 1.0f / range;
    for (i32 y = 0; y < image.height(); ++y) {
        for (i32 x = 0; x < image.width(); ++x) {
            const f32 normalized = (read_gray(image, x, y) - min_value) * inv_range;
            write_gray(image, x, y, algo::saturate(normalized));
        }
    }
}

std::vector<u8> extract_binary_bitmap(const img::Image& image, f32 threshold_value = 0.5f) {
    std::vector<u8> bitmap(static_cast<size_t>(image.width()) * static_cast<size_t>(image.height()), 0);
    for (i32 y = 0; y < image.height(); ++y) {
        for (i32 x = 0; x < image.width(); ++x) {
            const size_t index =
                static_cast<size_t>(y) * static_cast<size_t>(image.width()) + static_cast<size_t>(x);
            bitmap[index] = read_gray(image, x, y) >= threshold_value ? 1 : 0;
        }
    }
    return bitmap;
}

ComponentLabeling label_components(const std::vector<u8>& bitmap,
                                   i32 width,
                                   i32 height,
                                   const img::Image* score_image = nullptr) {
    ComponentLabeling labeling;
    labeling.width = width;
    labeling.height = height;
    labeling.labels.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0);

    std::vector<i32> pending;
    pending.reserve(static_cast<size_t>(width) * static_cast<size_t>(height) / 8 + 1);
    constexpr i32 kOffsets[8][2] = {
        {-1, -1}, {0, -1}, {1, -1},
        {-1, 0},           {1, 0},
        {-1, 1},  {0, 1},  {1, 1},
    };

    i32 next_label = 1;
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const size_t start_index =
                static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
            if (bitmap[start_index] == 0 || labeling.labels[start_index] != 0) {
                continue;
            }

            LabeledComponent component;
            component.label = next_label;
            pending.clear();
            pending.push_back(static_cast<i32>(start_index));
            labeling.labels[start_index] = next_label;

            while (!pending.empty()) {
                const i32 index = pending.back();
                pending.pop_back();
                const i32 cx = index % width;
                const i32 cy = index / width;

                component.pixel_count += 1;
                component.sum_x += static_cast<f64>(cx);
                component.sum_y += static_cast<f64>(cy);
                if (score_image != nullptr) {
                    component.score_sum += static_cast<f64>(read_gray(*score_image, cx, cy));
                }

                for (const auto& offset : kOffsets) {
                    const i32 nx = cx + offset[0];
                    const i32 ny = cy + offset[1];
                    if (nx < 0 || nx >= width || ny < 0 || ny >= height) {
                        continue;
                    }

                    const size_t neighbor =
                        static_cast<size_t>(ny) * static_cast<size_t>(width) + static_cast<size_t>(nx);
                    if (bitmap[neighbor] == 0 || labeling.labels[neighbor] != 0) {
                        continue;
                    }
                    labeling.labels[neighbor] = next_label;
                    pending.push_back(static_cast<i32>(neighbor));
                }
            }

            labeling.components.push_back(component);
            next_label += 1;
        }
    }

    return labeling;
}

Result<std::shared_ptr<img::Image>> build_component_mask(const ComponentLabeling& labeling, i32 label) {
    auto result = create_gray_image(labeling.width, labeling.height);
    if (!result.ok()) {
        return result.error();
    }
    auto mask = result.value();

    for (i32 y = 0; y < labeling.height; ++y) {
        for (i32 x = 0; x < labeling.width; ++x) {
            const size_t index =
                static_cast<size_t>(y) * static_cast<size_t>(labeling.width) + static_cast<size_t>(x);
            write_gray(*mask, x, y, labeling.labels[index] == label ? 1.0f : 0.0f);
        }
    }

    return mask;
}

std::shared_ptr<img::Selection> clone_selection(const std::shared_ptr<img::Selection>& selection) {
    if (!selection) {
        return nullptr;
    }

    auto duplicate = img::Selection::create(selection->width(), selection->height());
    if (!duplicate) {
        return nullptr;
    }

    for (i32 y = 0; y < selection->height(); ++y) {
        for (i32 x = 0; x < selection->width(); ++x) {
            duplicate->set(x, y, selection->at(x, y));
        }
    }
    return duplicate;
}

Result<std::shared_ptr<img::Image>> selection_to_mask_image(const img::Selection& selection, bool hard_edges) {
    auto result = create_gray_image(selection.width(), selection.height());
    if (!result.ok()) {
        return result.error();
    }
    auto image = result.value();

    for (i32 y = 0; y < selection.height(); ++y) {
        for (i32 x = 0; x < selection.width(); ++x) {
            f32 value = selection.at(x, y);
            if (hard_edges) {
                value = value >= 0.5f ? 1.0f : 0.0f;
            }
            write_gray(*image, x, y, algo::saturate(value));
        }
    }

    return image;
}

Result<std::shared_ptr<img::Image>> apply_binary_support(const img::Image& soft_mask,
                                                         const std::vector<u8>& support_bitmap) {
    auto result = create_gray_image(soft_mask.width(), soft_mask.height());
    if (!result.ok()) {
        return result.error();
    }
    auto output = result.value();

    for (i32 y = 0; y < soft_mask.height(); ++y) {
        for (i32 x = 0; x < soft_mask.width(); ++x) {
            const size_t index =
                static_cast<size_t>(y) * static_cast<size_t>(soft_mask.width()) + static_cast<size_t>(x);
            const f32 value = support_bitmap[index] != 0 ? read_gray(soft_mask, x, y) : 0.0f;
            write_gray(*output, x, y, value);
        }
    }

    return output;
}

Result<std::shared_ptr<img::Image>> invert_binary_image(const img::Image& binary_mask) {
    auto result = create_gray_image(binary_mask.width(), binary_mask.height());
    if (!result.ok()) {
        return result.error();
    }
    auto image = result.value();

    for (i32 y = 0; y < binary_mask.height(); ++y) {
        for (i32 x = 0; x < binary_mask.width(); ++x) {
            write_gray(*image, x, y, read_gray(binary_mask, x, y) >= 0.5f ? 0.0f : 1.0f);
        }
    }

    return image;
}

Result<std::shared_ptr<img::Image>> clean_binary_mask(const img::Image& binary_mask, i32 cleanup_radius) {
    if (cleanup_radius <= 0) {
        return std::shared_ptr<img::Image>(binary_mask.clone());
    }

    const i32 kernel_size = cleanup_radius * 2 + 1;
    auto closed = morph_close(binary_mask, kernel_size);
    if (!closed.ok()) {
        return closed.error();
    }
    auto opened = morph_open(*closed.value(), kernel_size);
    if (!opened.ok()) {
        return opened.error();
    }
    return opened.value();
}

BoundaryMetrics analyze_boundary_metrics(const img::Image& reference_image, const img::Selection& selection) {
    BoundaryMetrics metrics;

    auto gray_result = ensure_gray32f(reference_image);
    if (!gray_result.ok()) {
        return metrics;
    }
    auto gradient_result = gradient_magnitude(*gray_result.value());
    if (!gradient_result.ok()) {
        return metrics;
    }
    auto gradient = gradient_result.value();
    normalize_gray_in_place(*gradient);

    i32 selected_pixels = 0;
    i32 boundary_pixels = 0;
    f64 edge_sum = 0.0;

    for (i32 y = 0; y < selection.height(); ++y) {
        for (i32 x = 0; x < selection.width(); ++x) {
            if (selection.at(x, y) < 0.5f) {
                continue;
            }

            selected_pixels += 1;
            const bool left = x > 0 ? selection.at(x - 1, y) >= 0.5f : false;
            const bool right = x + 1 < selection.width() ? selection.at(x + 1, y) >= 0.5f : false;
            const bool top = y > 0 ? selection.at(x, y - 1) >= 0.5f : false;
            const bool bottom = y + 1 < selection.height() ? selection.at(x, y + 1) >= 0.5f : false;

            if (!left || !right || !top || !bottom) {
                boundary_pixels += 1;
                edge_sum += static_cast<f64>(read_gray(*gradient, x, y));
            }
        }
    }

    if (boundary_pixels > 0) {
        metrics.mean_edge_strength = static_cast<f32>(edge_sum / static_cast<f64>(boundary_pixels));
    }
    if (selected_pixels > 0) {
        metrics.boundary_density =
            static_cast<f32>(static_cast<f64>(boundary_pixels) / static_cast<f64>(selected_pixels));
    }
    return metrics;
}

void push_risk(std::vector<AutoMaskRisk>& risks, AutoMaskRisk risk) {
    if (std::find(risks.begin(), risks.end(), risk) == risks.end()) {
        risks.push_back(risk);
    }
}

void assign_risks(AutoMaskDiagnostics& diagnostics, f32 boundary_density) {
    diagnostics.risks.clear();
    if (diagnostics.component_count > 1) {
        push_risk(diagnostics.risks, AutoMaskRisk::MultipleIslands);
    }
    if (diagnostics.boundary_edge_strength < 0.12f) {
        push_risk(diagnostics.risks, AutoMaskRisk::WeakBoundaryContrast);
    }
    if (boundary_density > 0.35f) {
        push_risk(diagnostics.risks, AutoMaskRisk::FineBoundaryDetail);
    }
    if (diagnostics.selected_percentage < 2.0f) {
        push_risk(diagnostics.risks, AutoMaskRisk::SparseCoverage);
    }
    if (diagnostics.selected_percentage > 85.0f) {
        push_risk(diagnostics.risks, AutoMaskRisk::DominantCoverage);
    }
}

AutoMaskDiagnostics analyze_selection(const img::Image& reference_image,
                                      const img::Selection& selection,
                                      f32 threshold_value,
                                      i32 component_count_override = -1,
                                      i32 primary_component_override = -1) {
    AutoMaskDiagnostics diagnostics;
    diagnostics.threshold = threshold_value;
    diagnostics.selected_percentage = selection.selected_percentage();

    const auto boundary_metrics = analyze_boundary_metrics(reference_image, selection);
    diagnostics.boundary_edge_strength = boundary_metrics.mean_edge_strength;

    auto mask_result = selection_to_mask_image(selection, true);
    if (mask_result.ok()) {
        const auto bitmap = extract_binary_bitmap(*mask_result.value());
        const auto labeling = label_components(bitmap, selection.width(), selection.height());
        diagnostics.component_count = component_count_override >= 0
            ? component_count_override
            : static_cast<i32>(labeling.components.size());
        if (primary_component_override >= 0) {
            diagnostics.primary_component_label = primary_component_override;
        } else if (!labeling.components.empty()) {
            const auto best = std::max_element(
                labeling.components.begin(),
                labeling.components.end(),
                [](const LabeledComponent& a, const LabeledComponent& b) {
                    return a.pixel_count < b.pixel_count;
                });
            diagnostics.primary_component_label = best->label;
        }
    } else {
        diagnostics.component_count = component_count_override >= 0 ? component_count_override : 0;
        diagnostics.primary_component_label =
            primary_component_override >= 0 ? primary_component_override : 0;
    }

    assign_risks(diagnostics, boundary_metrics.boundary_density);
    return diagnostics;
}

Result<AutoMaskResult> build_result_from_selection(const img::Image& reference_image,
                                                   std::shared_ptr<img::Selection> selection,
                                                   f32 threshold_value,
                                                   i32 component_count_override = -1,
                                                   i32 primary_component_override = -1) {
    if (!selection) {
        return Status::internal("selection result is null", "cv");
    }

    auto preview = selection->to_image();
    if (!preview) {
        return Status::internal("failed to create preview mask", "cv");
    }

    AutoMaskResult result;
    result.selection = std::move(selection);
    result.preview_mask = std::move(preview);
    result.diagnostics = analyze_selection(reference_image,
                                           *result.selection,
                                           threshold_value,
                                           component_count_override,
                                           primary_component_override);
    return result;
}

Result<std::shared_ptr<img::Selection>> refine_selection_impl(const img::Image& image,
                                                              const img::Selection& selection,
                                                              const EdgeRefineParams& params) {
    if (image.width() != selection.width() || image.height() != selection.height()) {
        return Status::invalid_argument("selection dimensions must match the image", "cv");
    }
    if (params.band_radius <= 0) {
        return Status::invalid_argument("band_radius must be positive", "cv");
    }

    auto gray_result = ensure_gray32f(image);
    if (!gray_result.ok()) {
        return gray_result.error();
    }
    auto gray = gray_result.value();

    auto gradient_result = gradient_magnitude(*gray);
    if (!gradient_result.ok()) {
        return gradient_result.error();
    }
    auto gradient = gradient_result.value();
    normalize_gray_in_place(*gradient);

    auto edge_result = detect_edges(*gray, params.low_edge_threshold, params.high_edge_threshold);
    if (!edge_result.ok()) {
        return edge_result.error();
    }
    auto edges = edge_result.value();

    auto binary_mask_result = selection_to_mask_image(selection, true);
    if (!binary_mask_result.ok()) {
        return binary_mask_result.error();
    }
    auto binary_mask = binary_mask_result.value();

    auto inside_distance_result = distance_transform(*binary_mask);
    if (!inside_distance_result.ok()) {
        return inside_distance_result.error();
    }

    auto inverted_mask_result = invert_binary_image(*binary_mask);
    if (!inverted_mask_result.ok()) {
        return inverted_mask_result.error();
    }

    auto outside_distance_result = distance_transform(*inverted_mask_result.value());
    if (!outside_distance_result.ok()) {
        return outside_distance_result.error();
    }

    auto refined_mask_result = selection_to_mask_image(selection, false);
    if (!refined_mask_result.ok()) {
        return refined_mask_result.error();
    }
    auto refined_mask = refined_mask_result.value();

    const f32 band_limit =
        std::max(1.0f, static_cast<f32>(params.band_radius) + std::max(0.0f, params.feather_radius));
    const f32 base_feather = std::max(0.75f, params.feather_radius);

    for (i32 y = 0; y < image.height(); ++y) {
        for (i32 x = 0; x < image.width(); ++x) {
            const f32 base_value = algo::saturate(selection.at(x, y));
            const f32 signed_distance =
                read_gray(*outside_distance_result.value(), x, y) -
                read_gray(*inside_distance_result.value(), x, y);

            if (std::abs(signed_distance) > band_limit) {
                write_gray(*refined_mask, x, y, base_value);
                continue;
            }

            const f32 edge_strength =
                std::max(read_gray(*edges, x, y), read_gray(*gradient, x, y));
            const f32 adaptive_width = std::max(
                0.75f,
                base_feather +
                static_cast<f32>(params.band_radius) *
                    (1.0f - algo::clamp(params.edge_bias, 0.0f, 1.0f) * 0.75f * edge_strength));
            const f32 soft_transition = algo::saturate(
                0.5f - 0.5f * signed_distance / std::max(adaptive_width, 0.25f));
            const f32 blend_factor = algo::clamp(
                std::min(0.35f, std::max(0.0f, params.feather_radius) / (band_limit + 1.0f)) +
                    algo::clamp(params.edge_bias, 0.0f, 1.0f) * edge_strength,
                0.0f,
                1.0f);

            const f32 refined_value =
                algo::saturate(base_value + (soft_transition - base_value) * blend_factor);
            write_gray(*refined_mask, x, y, refined_value);
        }
    }

    return img::Selection::from_image(*refined_mask);
}

Result<std::shared_ptr<img::Image>> build_subject_score(const img::Image& image,
                                                        const AutoMaskParams& params) {
    auto rgba_result = ensure_rgba32f(image);
    if (!rgba_result.ok()) {
        return rgba_result.error();
    }
    auto rgba = rgba_result.value();

    auto gray_result = ensure_gray32f(image);
    if (!gray_result.ok()) {
        return gray_result.error();
    }
    auto gray = gray_result.value();

    auto gradient_result = gradient_magnitude(*gray);
    if (!gradient_result.ok()) {
        return gradient_result.error();
    }
    auto gradient = gradient_result.value();
    normalize_gray_in_place(*gradient);

    const i32 width = image.width();
    const i32 height = image.height();
    const i32 border_thickness = std::max(1, std::min(std::min(width, height) / 12, 16));

    RgbSample border_mean;
    i64 border_count = 0;
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const bool on_border =
                x < border_thickness || x >= width - border_thickness ||
                y < border_thickness || y >= height - border_thickness;
            if (!on_border) {
                continue;
            }
            const auto sample = read_rgb(*rgba, x, y);
            border_mean.r += sample.r;
            border_mean.g += sample.g;
            border_mean.b += sample.b;
            border_count += 1;
        }
    }

    if (border_count <= 0) {
        return Status::invalid_argument("unable to estimate border statistics from image", "cv");
    }

    const f32 inv_border_count = 1.0f / static_cast<f32>(border_count);
    border_mean.r *= inv_border_count;
    border_mean.g *= inv_border_count;
    border_mean.b *= inv_border_count;

    auto score_result = create_gray_image(width, height);
    if (!score_result.ok()) {
        return score_result.error();
    }
    auto score = score_result.value();

    const f32 center_weight = algo::clamp(params.center_weight, 0.0f, 1.0f);
    const f32 half_width = std::max(1.0f, static_cast<f32>(width) * 0.5f);
    const f32 half_height = std::max(1.0f, static_cast<f32>(height) * 0.5f);

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            const auto sample = read_rgb(*rgba, x, y);
            const f32 dr = sample.r - border_mean.r;
            const f32 dg = sample.g - border_mean.g;
            const f32 db = sample.b - border_mean.b;
            const f32 color_distance = std::sqrt(dr * dr + dg * dg + db * db) / kSqrt3;

            const f32 nx = (static_cast<f32>(x) + 0.5f - half_width) / half_width;
            const f32 ny = (static_cast<f32>(y) + 0.5f - half_height) / half_height;
            const f32 radial = std::sqrt(nx * nx + ny * ny);
            const f32 center_prior = algo::saturate(1.0f - radial);
            const f32 edge_strength = read_gray(*gradient, x, y);

            const f32 combined_score =
                color_distance * (1.0f - center_weight * 0.35f) +
                center_prior * center_weight * 0.85f +
                edge_strength * 0.15f;
            write_gray(*score, x, y, combined_score);
        }
    }

    normalize_gray_in_place(*score);
    return score;
}

i32 choose_primary_component(const ComponentLabeling& labeling, f32 center_weight) {
    if (labeling.components.empty()) {
        return 0;
    }

    const f32 cx = std::max(0.0f, (static_cast<f32>(labeling.width) - 1.0f) * 0.5f);
    const f32 cy = std::max(0.0f, (static_cast<f32>(labeling.height) - 1.0f) * 0.5f);
    const f32 max_distance = std::max(1.0f, std::sqrt(cx * cx + cy * cy));
    const f32 center_bias = algo::clamp(center_weight, 0.0f, 1.0f);

    f32 best_score = std::numeric_limits<f32>::lowest();
    i32 best_label = labeling.components.front().label;

    for (const auto& component : labeling.components) {
        if (component.pixel_count <= 0) {
            continue;
        }

        const f32 mean_x = static_cast<f32>(component.sum_x / static_cast<f64>(component.pixel_count));
        const f32 mean_y = static_cast<f32>(component.sum_y / static_cast<f64>(component.pixel_count));
        const f32 center_distance =
            std::sqrt((mean_x - cx) * (mean_x - cx) + (mean_y - cy) * (mean_y - cy)) / max_distance;
        const f32 center_score = 1.0f - algo::saturate(center_distance);
        const f32 saliency_score =
            component.score_sum > 0.0
                ? static_cast<f32>(component.score_sum / static_cast<f64>(component.pixel_count))
                : 0.0f;
        const f32 coverage_score = static_cast<f32>(
            static_cast<f64>(component.pixel_count) /
            static_cast<f64>(labeling.width * labeling.height));

        const f32 score =
            saliency_score * 1.35f +
            center_score * (0.35f + center_bias * 0.65f) +
            std::min(coverage_score * 3.0f, 0.5f);
        if (score > best_score) {
            best_score = score;
            best_label = component.label;
        }
    }

    return best_label;
}

} // namespace

const char* auto_mask_risk_name(AutoMaskRisk risk) {
    switch (risk) {
        case AutoMaskRisk::MultipleIslands: return "multiple_islands";
        case AutoMaskRisk::WeakBoundaryContrast: return "weak_boundary_contrast";
        case AutoMaskRisk::FineBoundaryDetail: return "fine_boundary_detail";
        case AutoMaskRisk::SparseCoverage: return "sparse_coverage";
        case AutoMaskRisk::DominantCoverage: return "dominant_coverage";
        default: return "unknown";
    }
}

Result<AutoMaskResult> bridge_mask_to_selection(const img::Image& mask_image,
                                                i32 cleanup_radius,
                                                f32 feather_radius) {
    if (mask_image.width() <= 0 || mask_image.height() <= 0) {
        return Status::invalid_argument("mask image must be non-empty", "cv");
    }
    if (cleanup_radius < 0) {
        return Status::invalid_argument("cleanup_radius cannot be negative", "cv");
    }
    if (feather_radius < 0.0f) {
        return Status::invalid_argument("feather_radius cannot be negative", "cv");
    }

    auto gray_result = ensure_gray32f(mask_image);
    if (!gray_result.ok()) {
        return gray_result.error();
    }
    auto gray_mask = gray_result.value();

    auto otsu_result = otsu_threshold(*gray_mask);
    if (!otsu_result.ok()) {
        return otsu_result.error();
    }
    const f32 threshold_value = algo::clamp(otsu_result.value(), 0.05f, 0.95f);

    auto binary_result = threshold(*gray_mask, threshold_value, false);
    if (!binary_result.ok()) {
        return binary_result.error();
    }
    auto cleaned_binary_result = clean_binary_mask(*binary_result.value(), cleanup_radius);
    if (!cleaned_binary_result.ok()) {
        return cleaned_binary_result.error();
    }
    auto cleaned_binary = cleaned_binary_result.value();

    const auto support_bitmap = extract_binary_bitmap(*cleaned_binary);
    auto soft_result = apply_binary_support(*gray_mask, support_bitmap);
    if (!soft_result.ok()) {
        return soft_result.error();
    }

    auto selection = img::Selection::from_image(*soft_result.value());
    if (!selection) {
        return Status::internal("failed to build selection from mask", "cv");
    }
    if (feather_radius > 0.0f) {
        selection->feather(feather_radius);
    }

    const auto labeling = label_components(support_bitmap, mask_image.width(), mask_image.height());
    i32 primary_label = 0;
    if (!labeling.components.empty()) {
        const auto best = std::max_element(
            labeling.components.begin(),
            labeling.components.end(),
            [](const LabeledComponent& a, const LabeledComponent& b) {
                return a.pixel_count < b.pixel_count;
            });
        primary_label = best->label;
    }

    return build_result_from_selection(mask_image,
                                       std::move(selection),
                                       threshold_value,
                                       static_cast<i32>(labeling.components.size()),
                                       primary_label);
}

Result<AutoMaskResult> suggest_subject_selection(const img::Image& image,
                                                 const AutoMaskParams& params) {
    if (image.width() <= 0 || image.height() <= 0) {
        return Status::invalid_argument("image must be non-empty", "cv");
    }
    if (params.cleanup_radius < 0) {
        return Status::invalid_argument("cleanup_radius cannot be negative", "cv");
    }
    if (params.feather_radius < 0.0f) {
        return Status::invalid_argument("feather_radius cannot be negative", "cv");
    }

    auto score_result = build_subject_score(image, params);
    if (!score_result.ok()) {
        return score_result.error();
    }
    auto score = score_result.value();

    f32 threshold_value = params.binary_threshold;
    if (threshold_value < 0.0f) {
        auto otsu_result = otsu_threshold(*score);
        if (!otsu_result.ok()) {
            return otsu_result.error();
        }
        threshold_value = otsu_result.value();
    }
    threshold_value = algo::clamp(threshold_value, 0.05f, 0.95f);

    auto binary_result = threshold(*score, threshold_value, false);
    if (!binary_result.ok()) {
        return binary_result.error();
    }
    auto cleaned_binary_result = clean_binary_mask(*binary_result.value(), params.cleanup_radius);
    if (!cleaned_binary_result.ok()) {
        return cleaned_binary_result.error();
    }
    auto cleaned_binary = cleaned_binary_result.value();

    const auto bitmap = extract_binary_bitmap(*cleaned_binary);
    const auto labeling = label_components(bitmap, image.width(), image.height(), score.get());
    if (labeling.components.empty()) {
        return Status::failed_precondition("subject selection found no foreground component", "cv");
    }

    const i32 primary_label = choose_primary_component(labeling, params.center_weight);
    auto primary_mask_result = build_component_mask(labeling, primary_label);
    if (!primary_mask_result.ok()) {
        return primary_mask_result.error();
    }

    auto selection = img::Selection::from_image(*primary_mask_result.value());
    if (!selection) {
        return Status::internal("failed to construct subject selection", "cv");
    }
    if (params.feather_radius > 0.0f) {
        selection->feather(params.feather_radius);
    }

    if (params.edge_refine_strength > 0.0f) {
        EdgeRefineParams refine_params;
        refine_params.band_radius = std::max(1, params.cleanup_radius + 1);
        refine_params.feather_radius = params.feather_radius;
        refine_params.edge_bias = algo::clamp(params.edge_refine_strength, 0.0f, 1.0f);
        refine_params.low_edge_threshold = params.low_edge_threshold;
        refine_params.high_edge_threshold = params.high_edge_threshold;

        auto refined_result = refine_selection_impl(image, *selection, refine_params);
        if (!refined_result.ok()) {
            return refined_result.error();
        }
        selection = refined_result.value();
    }

    return build_result_from_selection(image,
                                       std::move(selection),
                                       threshold_value,
                                       static_cast<i32>(labeling.components.size()),
                                       primary_label);
}

Result<AutoMaskResult> suggest_background_selection(const img::Image& image,
                                                    const AutoMaskParams& params) {
    auto subject_result = suggest_subject_selection(image, params);
    if (!subject_result.ok()) {
        return subject_result.error();
    }

    auto selection = subject_result.value().selection;
    if (!selection) {
        return Status::internal("subject selection result is null", "cv");
    }

    auto background = img::Selection::create(selection->width(), selection->height());
    if (!background) {
        return Status::internal("failed to allocate background selection", "cv");
    }

    for (i32 y = 0; y < selection->height(); ++y) {
        for (i32 x = 0; x < selection->width(); ++x) {
            background->set(x, y, 1.0f - selection->at(x, y));
        }
    }

    return build_result_from_selection(image,
                                       std::move(background),
                                       subject_result.value().diagnostics.threshold);
}

Result<AutoMaskResult> refine_selection_edges(const img::Image& image,
                                              const img::Selection& selection,
                                              const EdgeRefineParams& params) {
    auto refined_result = refine_selection_impl(image, selection, params);
    if (!refined_result.ok()) {
        return refined_result.error();
    }
    return build_result_from_selection(image, refined_result.value(), 0.5f);
}

img::LayerMask make_auto_mask_layer(const AutoMaskResult& result,
                                    img::LayerAutoMaskSource source,
                                    std::string name) {
    img::LayerAutoMaskDiagnostics diagnostics;
    diagnostics.source = source;
    diagnostics.threshold = result.diagnostics.threshold;
    diagnostics.selected_percentage = result.diagnostics.selected_percentage;
    diagnostics.boundary_edge_strength = result.diagnostics.boundary_edge_strength;
    diagnostics.component_count = result.diagnostics.component_count;
    diagnostics.primary_component_label = result.diagnostics.primary_component_label;
    diagnostics.risks.reserve(result.diagnostics.risks.size());
    for (const auto risk : result.diagnostics.risks) {
        switch (risk) {
            case AutoMaskRisk::MultipleIslands:
                diagnostics.risks.push_back(img::LayerAutoMaskRisk::MultipleIslands);
                break;
            case AutoMaskRisk::WeakBoundaryContrast:
                diagnostics.risks.push_back(img::LayerAutoMaskRisk::WeakBoundaryContrast);
                break;
            case AutoMaskRisk::FineBoundaryDetail:
                diagnostics.risks.push_back(img::LayerAutoMaskRisk::FineBoundaryDetail);
                break;
            case AutoMaskRisk::SparseCoverage:
                diagnostics.risks.push_back(img::LayerAutoMaskRisk::SparseCoverage);
                break;
            case AutoMaskRisk::DominantCoverage:
                diagnostics.risks.push_back(img::LayerAutoMaskRisk::DominantCoverage);
                break;
            default:
                break;
        }
    }

    auto preview_mask = result.preview_mask ? result.preview_mask->clone() : nullptr;
    auto selection = clone_selection(result.selection);
    return img::make_auto_mask(std::move(preview_mask),
                               std::move(selection),
                               std::move(diagnostics),
                               std::move(name));
}

} // namespace hola::cv
