#pragma once

#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/img/blend.h"
#include "hola/img/image.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace hola::geo {
class Path;
}

namespace hola::img {

class Selection;

enum class ImageLayerKind : i32 {
    Raster = 0,
    Group,
};

enum class LayerMaskKind : i32 {
    Raster = 0,
    Selection,
    VectorPath,
    AutoMask,
    Group,
};

enum class LayerMaskBlendMode : i32 {
    Intersect = 0,
    Add,
    Subtract,
    Replace,
};

enum class LayerMaskReviewState : i32 {
    Draft = 0,
    Reviewed,
    Approved,
    Rejected,
};

enum class LayerAutoMaskSource : u8 {
    Unknown = 0,
    ImportedMask,
    SuggestedSubject,
    SuggestedBackground,
    RefinedSelection,
};

enum class LayerAutoMaskRisk : u8 {
    MultipleIslands = 0,
    WeakBoundaryContrast,
    FineBoundaryDetail,
    SparseCoverage,
    DominantCoverage,
};

const char* layer_auto_mask_source_name(LayerAutoMaskSource source);
const char* layer_auto_mask_risk_name(LayerAutoMaskRisk risk);

struct LayerAutoMaskDiagnostics {
    LayerAutoMaskSource source = LayerAutoMaskSource::Unknown;
    f32 threshold = 0.0f;
    f32 selected_percentage = 0.0f;
    f32 boundary_edge_strength = 0.0f;
    i32 component_count = 0;
    i32 primary_component_label = 0;
    std::vector<LayerAutoMaskRisk> risks;
};

struct LayerMask {
    StableId id;
    LayerMaskKind kind = LayerMaskKind::Raster;
    LayerMaskBlendMode blend_mode = LayerMaskBlendMode::Intersect;
    std::string name;
    std::shared_ptr<Image> image;
    std::shared_ptr<Selection> selection;
    std::shared_ptr<geo::Path> vector_path;
    std::vector<LayerMask> children;
    LayerAutoMaskDiagnostics auto_mask;
    f32 density = 1.0f;
    f32 feather_radius = 0.0f;
    bool visible = true;
    bool inverted = false;
    bool expanded = true;
    LayerMaskReviewState review_state = LayerMaskReviewState::Draft;
    i32 offset_x = 0;
    i32 offset_y = 0;

    bool is_group() const { return kind == LayerMaskKind::Group; }
    bool is_auto_mask() const { return kind == LayerMaskKind::AutoMask; }

    static LayerMask make_group(std::string name = {}) {
        LayerMask mask;
        mask.id = StableId::generate();
        mask.kind = LayerMaskKind::Group;
        mask.name = name.empty() ? "Mask Group" : std::move(name);
        mask.expanded = true;
        return mask;
    }
};

LayerMask make_auto_mask(std::shared_ptr<Image> preview_mask = {},
                         std::shared_ptr<Selection> selection = {},
                         LayerAutoMaskDiagnostics diagnostics = {},
                         std::string name = {});

struct LayerEffectiveState {
    bool visible = true;
    bool locked = false;
    bool expanded = true;
    bool selected = false;
    bool solo = false;
};

struct ImageLayer {
    StableId id;
    ImageLayerKind kind = ImageLayerKind::Raster;
    std::string name;
    std::shared_ptr<Image> content;
    // Legacy single raster mask retained for compatibility; evaluated before `masks`.
    std::shared_ptr<Image> mask;
    std::vector<LayerMask> masks;
    BlendMode blend_mode = BlendMode::Normal;
    f32 opacity = 1.0f;
    // Constrains this layer to the alpha coverage of the nearest visible
    // sibling below that is not itself clipped.
    bool clipped_to_previous = false;
    bool visible = true;
    bool locked = false;
    bool selected = false;
    bool expanded = true;
    bool solo = false;
    bool isolated = false;
    i32 offset_x = 0;
    i32 offset_y = 0;
    std::vector<ImageLayer> children;

    bool is_group() const { return kind == ImageLayerKind::Group; }
    bool is_raster() const { return kind == ImageLayerKind::Raster; }

    static ImageLayer make_group(std::string name = {}) {
        ImageLayer layer;
        layer.id = StableId::generate();
        layer.kind = ImageLayerKind::Group;
        layer.name = name.empty() ? "Group" : std::move(name);
        layer.expanded = true;
        return layer;
    }
};

class LayerStack {
public:
    LayerStack(i32 width, i32 height);

    void add_layer(ImageLayer layer);
    void insert_layer(i32 index, ImageLayer layer);
    Result<void> add_child(const StableId& parent_id, ImageLayer layer);
    Result<void> insert_child(const StableId& parent_id, i32 index, ImageLayer layer);
    Result<void> add_mask(const StableId& layer_id, LayerMask mask);
    Result<void> insert_mask(const StableId& layer_id, i32 index, LayerMask mask);
    Result<void> move_mask(const StableId& layer_id, const StableId& mask_id, i32 to_index);
    void remove_layer(i32 index);
    Result<void> remove_layer(const StableId& id);
    Result<void> remove_mask(const StableId& layer_id, const StableId& mask_id);
    void move_layer(i32 from, i32 to);
    Result<void> move_layer(const StableId& id, const StableId& new_parent_id, i32 to_index);
    void duplicate_layer(i32 index);
    Result<void> duplicate_layer(const StableId& id);
    ImageLayer& layer(i32 index);
    const ImageLayer& layer(i32 index) const;
    i32 layer_count() const;
    i32 find_layer(const StableId& id) const;
    ImageLayer* find_layer_node(const StableId& id);
    const ImageLayer* find_layer_node(const StableId& id) const;
    LayerMask* find_mask_node(const StableId& layer_id, const StableId& mask_id);
    const LayerMask* find_mask_node(const StableId& layer_id, const StableId& mask_id) const;
    Result<LayerEffectiveState> effective_state(const StableId& id) const;
    std::vector<StableId> flattened_layer_order(bool visible_only = false) const;
    std::vector<StableId> flattened_mask_order(const StableId& layer_id,
                                               bool visible_only = false) const;

    Result<std::shared_ptr<Image>> flatten() const;
    Result<std::shared_ptr<Image>> flatten_visible() const;
    Result<std::shared_ptr<Image>> flatten_mask(const StableId& layer_id) const;
    Result<void> merge_down(i32 index);
    Result<void> merge_down(const StableId& id);

    i32 width() const { return width_; }
    i32 height() const { return height_; }

    Signal<> on_changed;

private:
    using LayerList = std::vector<ImageLayer>;

    i32 width_;
    i32 height_;
    LayerList layers_;
};

} // namespace hola::img
