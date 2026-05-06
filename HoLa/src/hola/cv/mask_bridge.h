#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/img/image.h"
#include "hola/img/layer.h"
#include "hola/img/selection.h"

#include <memory>
#include <string>
#include <vector>

namespace hola::cv {

enum class AutoMaskRisk : u8 {
    MultipleIslands = 0,
    WeakBoundaryContrast,
    FineBoundaryDetail,
    SparseCoverage,
    DominantCoverage,
};

const char* auto_mask_risk_name(AutoMaskRisk risk);

struct AutoMaskParams {
    i32 cleanup_radius = 2;
    i32 min_component_size = 128;
    f32 center_weight = 0.25f;
    f32 feather_radius = 1.5f;
    f32 edge_refine_strength = 0.65f;
    f32 binary_threshold = -1.0f;  // Negative values use Otsu thresholding.
    f32 low_edge_threshold = 0.08f;
    f32 high_edge_threshold = 0.24f;
};

struct EdgeRefineParams {
    i32 band_radius = 2;
    f32 feather_radius = 1.0f;
    f32 edge_bias = 0.6f;
    f32 low_edge_threshold = 0.08f;
    f32 high_edge_threshold = 0.24f;
};

struct AutoMaskDiagnostics {
    f32 threshold = 0.0f;
    f32 selected_percentage = 0.0f;
    f32 boundary_edge_strength = 0.0f;
    i32 component_count = 0;
    i32 primary_component_label = 0;
    std::vector<AutoMaskRisk> risks;
};

struct AutoMaskResult {
    std::shared_ptr<img::Selection> selection;
    std::shared_ptr<img::Image> preview_mask;
    AutoMaskDiagnostics diagnostics;
};

Result<AutoMaskResult> bridge_mask_to_selection(const img::Image& mask_image,
                                                i32 cleanup_radius = 0,
                                                f32 feather_radius = 0.0f);

Result<AutoMaskResult> suggest_subject_selection(const img::Image& image,
                                                 const AutoMaskParams& params = {});

Result<AutoMaskResult> suggest_background_selection(const img::Image& image,
                                                    const AutoMaskParams& params = {});

Result<AutoMaskResult> refine_selection_edges(const img::Image& image,
                                              const img::Selection& selection,
                                              const EdgeRefineParams& params = {});

img::LayerMask make_auto_mask_layer(const AutoMaskResult& result,
                                    img::LayerAutoMaskSource source =
                                        img::LayerAutoMaskSource::Unknown,
                                    std::string name = {});

} // namespace hola::cv
