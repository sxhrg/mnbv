#include "hola/img/layer.h"

#include "hola/algo/matrix.h"
#include "hola/geo/path.h"
#include "hola/img/convert.h"
#include "hola/img/selection.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

namespace hola::img {

namespace {

using LayerList = std::vector<ImageLayer>;
using MaskList = std::vector<LayerMask>;
constexpr f32 kOpacityEpsilon = 1e-6f;

template <typename T>
void deduplicate_enum_values(std::vector<T>& values) {
    std::vector<T> unique;
    unique.reserve(values.size());
    for (const auto value : values) {
        if (std::find(unique.begin(), unique.end(), value) == unique.end()) {
            unique.push_back(value);
        }
    }
    values = std::move(unique);
}

const char* default_mask_name(LayerMaskKind kind) {
    switch (kind) {
        case LayerMaskKind::Raster: return "Raster Mask";
        case LayerMaskKind::Selection: return "Selection Mask";
        case LayerMaskKind::VectorPath: return "Vector Mask";
        case LayerMaskKind::AutoMask: return "Auto Mask";
        case LayerMaskKind::Group: return "Mask Group";
        default: return "Mask";
    }
}

void normalize_auto_mask_diagnostics(LayerAutoMaskDiagnostics& diagnostics) {
    diagnostics.threshold = std::clamp(diagnostics.threshold, 0.0f, 1.0f);
    diagnostics.selected_percentage =
        std::clamp(diagnostics.selected_percentage, 0.0f, 100.0f);
    diagnostics.boundary_edge_strength =
        std::clamp(diagnostics.boundary_edge_strength, 0.0f, 1.0f);
    diagnostics.component_count = std::max(0, diagnostics.component_count);
    diagnostics.primary_component_label = std::max(0, diagnostics.primary_component_label);
    deduplicate_enum_values(diagnostics.risks);
}

void normalize_mask(LayerMask& mask) {
    if (!mask.children.empty()) {
        mask.kind = LayerMaskKind::Group;
    }
    if (mask.id.is_nil()) {
        mask.id = StableId::generate();
    }
    if (mask.name.empty()) {
        mask.name = default_mask_name(mask.kind);
    }
    normalize_auto_mask_diagnostics(mask.auto_mask);
    mask.density = std::clamp(mask.density, 0.0f, 1.0f);
    mask.feather_radius = std::max(0.0f, mask.feather_radius);
    for (auto& child : mask.children) {
        normalize_mask(child);
    }
}

void normalize_layer(ImageLayer& layer) {
    if (!layer.children.empty()) {
        layer.kind = ImageLayerKind::Group;
    }
    if (layer.id.is_nil()) {
        layer.id = StableId::generate();
    }
    if (layer.name.empty()) {
        layer.name = layer.is_group() ? "Group" : "Layer";
    }
    layer.opacity = std::clamp(layer.opacity, 0.0f, 1.0f);
    for (auto& mask : layer.masks) {
        normalize_mask(mask);
    }
    for (auto& child : layer.children) {
        normalize_layer(child);
    }
}

void regenerate_mask_ids(LayerMask& mask) {
    mask.id = StableId::generate();
    for (auto& child : mask.children) {
        regenerate_mask_ids(child);
    }
}

void regenerate_layer_ids(ImageLayer& layer) {
    layer.id = StableId::generate();
    for (auto& mask : layer.masks) {
        regenerate_mask_ids(mask);
    }
    for (auto& child : layer.children) {
        regenerate_layer_ids(child);
    }
}

std::shared_ptr<Selection> clone_selection(const std::shared_ptr<Selection>& selection) {
    if (!selection) {
        return nullptr;
    }

    auto duplicate = Selection::create(selection->width(), selection->height());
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

LayerMask clone_mask_tree(const LayerMask& mask) {
    LayerMask duplicate = mask;
    duplicate.image = mask.image ? mask.image->clone() : nullptr;
    duplicate.selection = clone_selection(mask.selection);
    duplicate.vector_path =
        mask.vector_path ? std::make_shared<geo::Path>(*mask.vector_path) : nullptr;
    duplicate.children.clear();
    duplicate.children.reserve(mask.children.size());
    for (const auto& child : mask.children) {
        duplicate.children.push_back(clone_mask_tree(child));
    }
    regenerate_mask_ids(duplicate);
    if (!duplicate.name.empty()) {
        duplicate.name += " copy";
    }
    return duplicate;
}

ImageLayer clone_layer_tree(const ImageLayer& layer) {
    ImageLayer duplicate = layer;
    duplicate.content = layer.content ? layer.content->clone() : nullptr;
    duplicate.mask = layer.mask ? layer.mask->clone() : nullptr;
    duplicate.masks.clear();
    duplicate.masks.reserve(layer.masks.size());
    for (const auto& mask : layer.masks) {
        duplicate.masks.push_back(clone_mask_tree(mask));
    }
    duplicate.children.clear();
    duplicate.children.reserve(layer.children.size());
    for (const auto& child : layer.children) {
        duplicate.children.push_back(clone_layer_tree(child));
    }
    regenerate_layer_ids(duplicate);
    duplicate.name += " copy";
    return duplicate;
}

bool find_layer_path(const LayerList& layers,
                     const StableId& id,
                     std::vector<size_t>& path) {
    for (size_t index = 0; index < layers.size(); ++index) {
        path.push_back(index);
        if (layers[index].id == id) {
            return true;
        }
        if (find_layer_path(layers[index].children, id, path)) {
            return true;
        }
        path.pop_back();
    }
    return false;
}

LayerList* container_from_path(LayerList& roots, const std::vector<size_t>& path) {
    LayerList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return container;
}

const LayerList* container_from_path(const LayerList& roots,
                                     const std::vector<size_t>& path) {
    const LayerList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return container;
}

ImageLayer* layer_from_path(LayerList& roots, const std::vector<size_t>& path) {
    if (path.empty()) {
        return nullptr;
    }
    LayerList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return &(*container)[path.back()];
}

const ImageLayer* layer_from_path(const LayerList& roots,
                                  const std::vector<size_t>& path) {
    if (path.empty()) {
        return nullptr;
    }
    const LayerList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return &(*container)[path.back()];
}

bool find_mask_path(const MaskList& masks,
                    const StableId& id,
                    std::vector<size_t>& path) {
    for (size_t index = 0; index < masks.size(); ++index) {
        path.push_back(index);
        if (masks[index].id == id) {
            return true;
        }
        if (find_mask_path(masks[index].children, id, path)) {
            return true;
        }
        path.pop_back();
    }
    return false;
}

MaskList* mask_container_from_path(MaskList& roots, const std::vector<size_t>& path) {
    MaskList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return container;
}

const MaskList* mask_container_from_path(const MaskList& roots,
                                         const std::vector<size_t>& path) {
    const MaskList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return container;
}

LayerMask* mask_from_path(MaskList& roots, const std::vector<size_t>& path) {
    if (path.empty()) {
        return nullptr;
    }
    MaskList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return &(*container)[path.back()];
}

const LayerMask* mask_from_path(const MaskList& roots, const std::vector<size_t>& path) {
    if (path.empty()) {
        return nullptr;
    }
    const MaskList* container = &roots;
    for (size_t depth = 0; depth + 1 < path.size(); ++depth) {
        container = &(*container)[path[depth]].children;
    }
    return &(*container)[path.back()];
}

size_t clamp_insert_index(i32 index, size_t size) {
    if (index <= 0) {
        return 0;
    }
    const size_t cast_index = static_cast<size_t>(index);
    return cast_index > size ? size : cast_index;
}

bool subtree_contains_id(const ImageLayer& layer, const StableId& id) {
    if (layer.id == id) {
        return true;
    }
    return std::any_of(layer.children.begin(),
                       layer.children.end(),
                       [&](const ImageLayer& child) {
                           return subtree_contains_id(child, id);
                       });
}

bool subtree_has_solo(const ImageLayer& layer) {
    if (layer.solo) {
        return true;
    }
    return std::any_of(layer.children.begin(),
                       layer.children.end(),
                       [](const ImageLayer& child) {
                           return subtree_has_solo(child);
                       });
}

bool mask_tree_has_float_content(const MaskList& masks) {
    for (const auto& mask : masks) {
        if (mask.image && mask.image->format_info().is_float) {
            return true;
        }
        if (mask_tree_has_float_content(mask.children)) {
            return true;
        }
    }
    return false;
}

PixelFormat pick_working_format(const LayerList& layers) {
    bool has_float_content = false;
    std::vector<const LayerList*> pending;
    pending.push_back(&layers);

    while (!pending.empty()) {
        const LayerList* current = pending.back();
        pending.pop_back();
        for (const auto& layer : *current) {
            if (layer.content && layer.content->format_info().is_float) {
                has_float_content = true;
            }
            if (layer.mask && layer.mask->format_info().is_float) {
                has_float_content = true;
            }
            if (mask_tree_has_float_content(layer.masks)) {
                has_float_content = true;
            }
            if (!layer.children.empty()) {
                pending.push_back(&layer.children);
            }
        }
    }

    return has_float_content ? PixelFormat::RGBA32F : PixelFormat::RGBA8;
}

Result<std::shared_ptr<Image>> create_canvas(i32 width,
                                             i32 height,
                                             PixelFormat format) {
    auto canvas = Image::create(width, height, format);
    if (!canvas.ok()) {
        return canvas.error();
    }
    return canvas.value();
}

Result<std::shared_ptr<Image>> ensure_format(const std::shared_ptr<Image>& image,
                                             PixelFormat format) {
    if (!image) {
        return std::shared_ptr<Image>{};
    }
    if (image->format() == format) {
        return image;
    }
    return convert(*image, format);
}

f32 sample_mask_value(const Image& mask, i32 x, i32 y) {
    if (x < 0 || y < 0 || x >= mask.width() || y >= mask.height()) {
        return 0.0f;
    }

    const auto& info = mask.format_info();
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 0.0f;
    unpack_pixel(mask.row(y) + static_cast<i64>(x) * info.bytes_per_pixel,
                 mask.format(),
                 r,
                 g,
                 b,
                 a);

    if (info.channels <= 1) {
        return info.has_alpha ? std::clamp(a, 0.0f, 1.0f) : std::clamp(r, 0.0f, 1.0f);
    }

    const f32 luminance = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    if (info.has_alpha) {
        if (std::abs(luminance) <= 1e-6f) {
            return std::clamp(a, 0.0f, 1.0f);
        }
        return std::clamp(luminance * a, 0.0f, 1.0f);
    }

    return std::clamp(luminance, 0.0f, 1.0f);
}

void write_mask_value(Image& image, i32 x, i32 y, f32 value) {
    if (x < 0 || y < 0 || x >= image.width() || y >= image.height()) {
        return;
    }

    const auto& info = image.format_info();
    const f32 clamped = std::clamp(value, 0.0f, 1.0f);
    pack_pixel(clamped,
               clamped,
               clamped,
               1.0f,
               image.format(),
               image.row(y) + static_cast<i64>(x) * info.bytes_per_pixel);
}

Result<std::shared_ptr<Image>> create_mask_surface(i32 width,
                                                   i32 height,
                                                   PixelFormat format,
                                                   f32 initial_value) {
    auto surface_result = create_canvas(width, height, format);
    if (!surface_result.ok()) {
        return surface_result.error();
    }
    auto surface = surface_result.value();
    surface->fill(initial_value, initial_value, initial_value, 1.0f);
    return surface;
}

void copy_image_into(Image& dst, const Image& src, i32 offset_x, i32 offset_y) {
    const i32 bytes_per_pixel = src.format_info().bytes_per_pixel;
    for (i32 y = 0; y < src.height(); ++y) {
        const i32 dst_y = y + offset_y;
        if (dst_y < 0 || dst_y >= dst.height()) {
            continue;
        }

        const u8* src_row = src.row(y);
        u8* dst_row = dst.row(dst_y);
        for (i32 x = 0; x < src.width(); ++x) {
            const i32 dst_x = x + offset_x;
            if (dst_x < 0 || dst_x >= dst.width()) {
                continue;
            }
            std::memcpy(dst_row + static_cast<i64>(dst_x) * bytes_per_pixel,
                        src_row + static_cast<i64>(x) * bytes_per_pixel,
                        static_cast<size_t>(bytes_per_pixel));
        }
    }
}

Result<std::shared_ptr<Image>> rasterize_mask_image(const Image& source,
                                                    PixelFormat format,
                                                    i32 canvas_width,
                                                    i32 canvas_height,
                                                    i32 offset_x,
                                                    i32 offset_y) {
    auto surface_result = create_mask_surface(canvas_width, canvas_height, format, 0.0f);
    if (!surface_result.ok()) {
        return surface_result.error();
    }
    auto surface = surface_result.value();

    std::shared_ptr<Image> working;
    if (source.format() == format) {
        working = source.clone();
    } else {
        auto converted = convert(source, format);
        if (!converted.ok()) {
            return converted.error();
        }
        working = converted.value();
    }
    if (!working) {
        return Status::internal("Failed to prepare mask image surface", "img");
    }

    copy_image_into(*surface, *working, offset_x, offset_y);
    return surface;
}

Result<std::shared_ptr<Image>> rasterize_mask_selection(const Selection& selection,
                                                        PixelFormat format,
                                                        i32 canvas_width,
                                                        i32 canvas_height,
                                                        i32 offset_x,
                                                        i32 offset_y) {
    auto surface_result = create_mask_surface(canvas_width, canvas_height, format, 0.0f);
    if (!surface_result.ok()) {
        return surface_result.error();
    }
    auto surface = surface_result.value();

    for (i32 y = 0; y < selection.height(); ++y) {
        const i32 dst_y = y + offset_y;
        if (dst_y < 0 || dst_y >= canvas_height) {
            continue;
        }
        for (i32 x = 0; x < selection.width(); ++x) {
            const i32 dst_x = x + offset_x;
            if (dst_x < 0 || dst_x >= canvas_width) {
                continue;
            }
            write_mask_value(*surface, dst_x, dst_y, selection.at(x, y));
        }
    }
    return surface;
}

Result<std::shared_ptr<Image>> rasterize_mask_path(const geo::Path& path,
                                                   PixelFormat format,
                                                   i32 canvas_width,
                                                   i32 canvas_height,
                                                   i32 offset_x,
                                                   i32 offset_y) {
    geo::Path translated = path;
    translated.transform(
        algo::Mat3::translation(static_cast<f32>(offset_x), static_cast<f32>(offset_y)));
    auto selection = Selection::from_path(canvas_width, canvas_height, translated);
    if (!selection) {
        return Status::internal("Failed to rasterize vector mask path", "img");
    }
    return rasterize_mask_selection(*selection, format, canvas_width, canvas_height, 0, 0);
}

Result<std::shared_ptr<Image>> feather_mask_surface(const Image& source,
                                                    PixelFormat format,
                                                    f32 radius) {
    auto selection = Selection::from_image(source);
    if (!selection) {
        return Status::internal("Failed to create selection for mask feathering", "img");
    }
    selection->feather(radius);
    return rasterize_mask_selection(*selection, format, source.width(), source.height(), 0, 0);
}

void combine_mask_surface(Image& accumulator,
                          const Image& candidate,
                          LayerMaskBlendMode mode) {
    for (i32 y = 0; y < accumulator.height(); ++y) {
        for (i32 x = 0; x < accumulator.width(); ++x) {
            const f32 lhs = sample_mask_value(accumulator, x, y);
            const f32 rhs = sample_mask_value(candidate, x, y);
            f32 value = rhs;
            switch (mode) {
                case LayerMaskBlendMode::Intersect:
                    value = std::min(lhs, rhs);
                    break;
                case LayerMaskBlendMode::Add:
                    value = std::min(1.0f, lhs + rhs);
                    break;
                case LayerMaskBlendMode::Subtract:
                    value = std::max(0.0f, lhs - rhs);
                    break;
                case LayerMaskBlendMode::Replace:
                    value = rhs;
                    break;
            }
            write_mask_value(accumulator, x, y, value);
        }
    }
}

Result<std::shared_ptr<Image>> finalize_mask_surface(std::shared_ptr<Image> surface,
                                                     PixelFormat format,
                                                     const LayerMask& mask) {
    if (!surface) {
        return Status::internal("Mask surface is null", "img");
    }

    if (mask.feather_radius > 0.0f) {
        auto feathered = feather_mask_surface(*surface, format, mask.feather_radius);
        if (!feathered.ok()) {
            return feathered.error();
        }
        surface = feathered.value();
    }

    const bool apply_invert = mask.inverted;
    const f32 density = std::clamp(mask.density, 0.0f, 1.0f);
    if (!apply_invert && std::abs(density - 1.0f) <= kOpacityEpsilon) {
        return surface;
    }

    for (i32 y = 0; y < surface->height(); ++y) {
        for (i32 x = 0; x < surface->width(); ++x) {
            f32 value = sample_mask_value(*surface, x, y);
            if (apply_invert) {
                value = 1.0f - value;
            }
            value *= density;
            write_mask_value(*surface, x, y, value);
        }
    }
    return surface;
}

std::pair<i32, i32> accumulate_layer_offsets(const LayerList& roots,
                                             const std::vector<size_t>& path) {
    i32 total_x = 0;
    i32 total_y = 0;
    const LayerList* container = &roots;
    for (size_t depth = 0; depth < path.size(); ++depth) {
        const ImageLayer& layer = (*container)[path[depth]];
        total_x += layer.offset_x;
        total_y += layer.offset_y;
        container = &layer.children;
    }
    return {total_x, total_y};
}

Result<std::shared_ptr<Image>> render_mask_surface(const LayerMask& mask,
                                                   PixelFormat format,
                                                   i32 stack_width,
                                                   i32 stack_height,
                                                   i32 inherited_offset_x,
                                                   i32 inherited_offset_y);

Result<void> composite_masks_into(std::shared_ptr<Image>& accumulator,
                                  const MaskList& masks,
                                  PixelFormat format,
                                  i32 stack_width,
                                  i32 stack_height,
                                  i32 inherited_offset_x,
                                  i32 inherited_offset_y,
                                  bool& has_content) {
    for (const auto& mask : masks) {
        if (!mask.visible) {
            continue;
        }

        auto candidate_result = render_mask_surface(mask,
                                                    format,
                                                    stack_width,
                                                    stack_height,
                                                    inherited_offset_x,
                                                    inherited_offset_y);
        if (!candidate_result.ok()) {
            return candidate_result.error();
        }
        auto candidate = candidate_result.value();
        if (!candidate) {
            return Status::internal("Rendered mask candidate is null", "img");
        }

        if (!has_content) {
            if (mask.blend_mode == LayerMaskBlendMode::Subtract) {
                combine_mask_surface(*accumulator, *candidate, LayerMaskBlendMode::Subtract);
            } else {
                accumulator = candidate;
            }
            has_content = true;
            continue;
        }

        combine_mask_surface(*accumulator, *candidate, mask.blend_mode);
    }
    return {};
}

Result<std::shared_ptr<Image>> render_mask_surface(const LayerMask& mask,
                                                   PixelFormat format,
                                                   i32 stack_width,
                                                   i32 stack_height,
                                                   i32 inherited_offset_x,
                                                   i32 inherited_offset_y) {
    const i32 total_offset_x = inherited_offset_x + mask.offset_x;
    const i32 total_offset_y = inherited_offset_y + mask.offset_y;

    std::shared_ptr<Image> surface;
    if (mask.is_group()) {
        auto group_surface_result =
            create_mask_surface(stack_width, stack_height, format, 1.0f);
        if (!group_surface_result.ok()) {
            return group_surface_result.error();
        }
        auto group_surface = group_surface_result.value();
        bool has_content = false;
        HOLA_TRY(composite_masks_into(group_surface,
                                      mask.children,
                                      format,
                                      stack_width,
                                      stack_height,
                                      total_offset_x,
                                      total_offset_y,
                                      has_content));
        surface = group_surface;
    } else if (mask.kind == LayerMaskKind::Selection && mask.selection) {
        auto selection_surface = rasterize_mask_selection(*mask.selection,
                                                          format,
                                                          stack_width,
                                                          stack_height,
                                                          total_offset_x,
                                                          total_offset_y);
        if (!selection_surface.ok()) {
            return selection_surface.error();
        }
        surface = selection_surface.value();
    } else if (mask.kind == LayerMaskKind::VectorPath && mask.vector_path) {
        auto path_surface = rasterize_mask_path(*mask.vector_path,
                                                format,
                                                stack_width,
                                                stack_height,
                                                total_offset_x,
                                                total_offset_y);
        if (!path_surface.ok()) {
            return path_surface.error();
        }
        surface = path_surface.value();
    } else if (mask.kind == LayerMaskKind::AutoMask) {
        if (mask.image) {
            auto image_surface = rasterize_mask_image(*mask.image,
                                                      format,
                                                      stack_width,
                                                      stack_height,
                                                      total_offset_x,
                                                      total_offset_y);
            if (!image_surface.ok()) {
                return image_surface.error();
            }
            surface = image_surface.value();
        } else if (mask.selection) {
            auto selection_surface = rasterize_mask_selection(*mask.selection,
                                                              format,
                                                              stack_width,
                                                              stack_height,
                                                              total_offset_x,
                                                              total_offset_y);
            if (!selection_surface.ok()) {
                return selection_surface.error();
            }
            surface = selection_surface.value();
        } else {
            auto empty_surface = create_mask_surface(stack_width, stack_height, format, 1.0f);
            if (!empty_surface.ok()) {
                return empty_surface.error();
            }
            surface = empty_surface.value();
        }
    } else if (mask.image) {
        auto image_surface = rasterize_mask_image(*mask.image,
                                                  format,
                                                  stack_width,
                                                  stack_height,
                                                  total_offset_x,
                                                  total_offset_y);
        if (!image_surface.ok()) {
            return image_surface.error();
        }
        surface = image_surface.value();
    } else if (mask.selection) {
        auto selection_surface = rasterize_mask_selection(*mask.selection,
                                                          format,
                                                          stack_width,
                                                          stack_height,
                                                          total_offset_x,
                                                          total_offset_y);
        if (!selection_surface.ok()) {
            return selection_surface.error();
        }
        surface = selection_surface.value();
    } else if (mask.vector_path) {
        auto path_surface = rasterize_mask_path(*mask.vector_path,
                                                format,
                                                stack_width,
                                                stack_height,
                                                total_offset_x,
                                                total_offset_y);
        if (!path_surface.ok()) {
            return path_surface.error();
        }
        surface = path_surface.value();
    } else {
        auto empty_surface = create_mask_surface(stack_width, stack_height, format, 1.0f);
        if (!empty_surface.ok()) {
            return empty_surface.error();
        }
        surface = empty_surface.value();
    }

    return finalize_mask_surface(std::move(surface), format, mask);
}

Result<std::shared_ptr<Image>> build_layer_mask_surface(const ImageLayer& layer,
                                                        PixelFormat format,
                                                        i32 stack_width,
                                                        i32 stack_height,
                                                        i32 total_offset_x,
                                                        i32 total_offset_y) {
    auto accumulator_result = create_mask_surface(stack_width, stack_height, format, 1.0f);
    if (!accumulator_result.ok()) {
        return accumulator_result.error();
    }
    auto accumulator = accumulator_result.value();

    bool has_content = false;
    if (layer.mask) {
        auto legacy_surface = rasterize_mask_image(*layer.mask,
                                                   format,
                                                   stack_width,
                                                   stack_height,
                                                   total_offset_x,
                                                   total_offset_y);
        if (!legacy_surface.ok()) {
            return legacy_surface.error();
        }
        accumulator = legacy_surface.value();
        has_content = true;
    }

    HOLA_TRY(composite_masks_into(accumulator,
                                  layer.masks,
                                  format,
                                  stack_width,
                                  stack_height,
                                  total_offset_x,
                                  total_offset_y,
                                  has_content));
    return accumulator;
}

f32 sample_alpha_value(const Image& image, i32 x, i32 y) {
    if (x < 0 || y < 0 || x >= image.width() || y >= image.height()) {
        return 0.0f;
    }

    const auto& info = image.format_info();
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 0.0f;
    unpack_pixel(image.row(y) + static_cast<i64>(x) * info.bytes_per_pixel,
                 image.format(),
                 r,
                 g,
                 b,
                 a);
    return std::clamp(a, 0.0f, 1.0f);
}

void apply_mask(Image& target,
                const Image& mask,
                i32 offset_x,
                i32 offset_y) {
    const auto& info = target.format_info();
    for (i32 y = 0; y < target.height(); ++y) {
        u8* dst = target.row(y);
        for (i32 x = 0; x < target.width(); ++x) {
            f32 r = 0.0f;
            f32 g = 0.0f;
            f32 b = 0.0f;
            f32 a = 0.0f;
            unpack_pixel(dst + static_cast<i64>(x) * info.bytes_per_pixel,
                         target.format(),
                         r,
                         g,
                         b,
                         a);
            const f32 mask_value = sample_mask_value(mask, x - offset_x, y - offset_y);
            pack_pixel(r,
                       g,
                       b,
                       a * mask_value,
                       target.format(),
                       dst + static_cast<i64>(x) * info.bytes_per_pixel);
        }
    }
}

void modulate_alpha(Image& image, f32 factor) {
    const f32 clamped_factor = std::clamp(factor, 0.0f, 1.0f);
    if (std::abs(clamped_factor - 1.0f) <= kOpacityEpsilon) {
        return;
    }

    const auto& info = image.format_info();
    for (i32 y = 0; y < image.height(); ++y) {
        u8* row = image.row(y);
        for (i32 x = 0; x < image.width(); ++x) {
            f32 r = 0.0f;
            f32 g = 0.0f;
            f32 b = 0.0f;
            f32 a = 0.0f;
            unpack_pixel(row + static_cast<i64>(x) * info.bytes_per_pixel,
                         image.format(),
                         r,
                         g,
                         b,
                         a);
            pack_pixel(r,
                       g,
                       b,
                       a * clamped_factor,
                       image.format(),
                       row + static_cast<i64>(x) * info.bytes_per_pixel);
        }
    }
}

void apply_clip_mask(Image& target, const Image& clip_source) {
    const auto& info = target.format_info();
    for (i32 y = 0; y < target.height(); ++y) {
        u8* row = target.row(y);
        for (i32 x = 0; x < target.width(); ++x) {
            f32 r = 0.0f;
            f32 g = 0.0f;
            f32 b = 0.0f;
            f32 a = 0.0f;
            unpack_pixel(row + static_cast<i64>(x) * info.bytes_per_pixel,
                         target.format(),
                         r,
                         g,
                         b,
                         a);
            const f32 clip_alpha = sample_alpha_value(clip_source, x, y);
            pack_pixel(r,
                       g,
                       b,
                       a * clip_alpha,
                       target.format(),
                       row + static_cast<i64>(x) * info.bytes_per_pixel);
        }
    }
}

Result<std::shared_ptr<Image>> rasterize_leaf(const ImageLayer& layer,
                                              PixelFormat format,
                                              i32 stack_width,
                                              i32 stack_height,
                                              i32 total_offset_x,
                                              i32 total_offset_y) {
    auto canvas_result = create_canvas(stack_width, stack_height, format);
    if (!canvas_result.ok()) {
        return canvas_result.error();
    }
    auto canvas = canvas_result.value();

    if (!layer.content) {
        return canvas;
    }

    auto content_result = ensure_format(layer.content, format);
    if (!content_result.ok()) {
        return content_result.error();
    }
    auto content = content_result.value();
    const i32 bytes_per_pixel = content->format_info().bytes_per_pixel;

    for (i32 y = 0; y < content->height(); ++y) {
        const i32 dst_y = y + total_offset_y;
        if (dst_y < 0 || dst_y >= stack_height) {
            continue;
        }

        const u8* src_row = content->row(y);
        u8* dst_row = canvas->row(dst_y);
        for (i32 x = 0; x < content->width(); ++x) {
            const i32 dst_x = x + total_offset_x;
            if (dst_x < 0 || dst_x >= stack_width) {
                continue;
            }
            std::memcpy(dst_row + static_cast<i64>(dst_x) * bytes_per_pixel,
                        src_row + static_cast<i64>(x) * bytes_per_pixel,
                        static_cast<size_t>(bytes_per_pixel));
        }
    }

    if (layer.mask || !layer.masks.empty()) {
        auto mask_result = build_layer_mask_surface(layer,
                                                    format,
                                                    stack_width,
                                                    stack_height,
                                                    total_offset_x,
                                                    total_offset_y);
        if (!mask_result.ok()) {
            return mask_result.error();
        }
        apply_mask(*canvas, *mask_result.value(), 0, 0);
    }

    return canvas;
}

Result<void> blend_onto(std::shared_ptr<Image>& base,
                        const Image& overlay,
                        BlendMode mode,
                        f32 opacity) {
    auto blended = blend(*base, overlay, mode, opacity);
    if (!blended.ok()) {
        return blended.error();
    }
    base = blended.value();
    return {};
}

Result<void> composite_layers_into(std::shared_ptr<Image>& base,
                                   const LayerList& layers,
                                   PixelFormat format,
                                   i32 stack_width,
                                   i32 stack_height,
                                   bool respect_visibility,
                                   i32 inherited_offset_x,
                                   i32 inherited_offset_y);

Result<std::shared_ptr<Image>> render_layer_surface(const ImageLayer& layer,
                                                    PixelFormat format,
                                                    i32 stack_width,
                                                    i32 stack_height,
                                                    bool respect_visibility,
                                                    i32 inherited_offset_x,
                                                    i32 inherited_offset_y) {
    const i32 total_offset_x = inherited_offset_x + layer.offset_x;
    const i32 total_offset_y = inherited_offset_y + layer.offset_y;

    if (!layer.is_group()) {
        return rasterize_leaf(layer,
                              format,
                              stack_width,
                              stack_height,
                              total_offset_x,
                              total_offset_y);
    }

    auto group_canvas_result = create_canvas(stack_width, stack_height, format);
    if (!group_canvas_result.ok()) {
        return group_canvas_result.error();
    }
    auto group_canvas = group_canvas_result.value();

    if (layer.content) {
        ImageLayer raster_layer = layer;
        raster_layer.kind = ImageLayerKind::Raster;
        raster_layer.children.clear();
        raster_layer.mask.reset();
        raster_layer.masks.clear();
        raster_layer.blend_mode = BlendMode::Normal;
        raster_layer.opacity = 1.0f;
        auto raster = rasterize_leaf(raster_layer,
                                     format,
                                     stack_width,
                                     stack_height,
                                     total_offset_x,
                                     total_offset_y);
        if (!raster.ok()) {
            return raster.error();
        }
        HOLA_TRY(blend_onto(group_canvas, *raster.value(), BlendMode::Normal, 1.0f));
    }

    HOLA_TRY(composite_layers_into(group_canvas,
                                   layer.children,
                                   format,
                                   stack_width,
                                   stack_height,
                                   respect_visibility,
                                   total_offset_x,
                                   total_offset_y));

    if (layer.mask || !layer.masks.empty()) {
        auto mask_result = build_layer_mask_surface(layer,
                                                    format,
                                                    stack_width,
                                                    stack_height,
                                                    total_offset_x,
                                                    total_offset_y);
        if (!mask_result.ok()) {
            return mask_result.error();
        }
        apply_mask(*group_canvas, *mask_result.value(), 0, 0);
    }

    return group_canvas;
}

Result<std::shared_ptr<Image>> build_clip_mask_surface(const ImageLayer& layer,
                                                       PixelFormat format,
                                                       i32 stack_width,
                                                       i32 stack_height,
                                                       bool respect_visibility,
                                                       i32 inherited_offset_x,
                                                       i32 inherited_offset_y) {
    auto surface = render_layer_surface(layer,
                                        format,
                                        stack_width,
                                        stack_height,
                                        respect_visibility,
                                        inherited_offset_x,
                                        inherited_offset_y);
    if (!surface.ok()) {
        return surface.error();
    }

    auto clip_surface = surface.value()->clone();
    if (!clip_surface) {
        return Status::internal("Failed to clone clip mask surface", "img");
    }

    modulate_alpha(*clip_surface, layer.opacity);
    return clip_surface;
}

Result<void> composite_single_layer(std::shared_ptr<Image>& base,
                                    const ImageLayer& layer,
                                    PixelFormat format,
                                    i32 stack_width,
                                    i32 stack_height,
                                    bool respect_visibility,
                                    i32 inherited_offset_x,
                                    i32 inherited_offset_y) {
    const i32 total_offset_x = inherited_offset_x + layer.offset_x;
    const i32 total_offset_y = inherited_offset_y + layer.offset_y;

    const bool requires_group_surface =
        layer.is_group() &&
        (layer.isolated ||
         layer.mask != nullptr ||
         !layer.masks.empty() ||
         layer.content != nullptr ||
         layer.blend_mode != BlendMode::Normal ||
         std::abs(layer.opacity - 1.0f) > kOpacityEpsilon);
    if (layer.is_group() && !requires_group_surface) {
        return composite_layers_into(base,
                                     layer.children,
                                     format,
                                     stack_width,
                                     stack_height,
                                     respect_visibility,
                                     total_offset_x,
                                     total_offset_y);
    }

    auto surface = render_layer_surface(layer,
                                        format,
                                        stack_width,
                                        stack_height,
                                        respect_visibility,
                                        inherited_offset_x,
                                        inherited_offset_y);
    if (!surface.ok()) {
        return surface.error();
    }

    HOLA_TRY(blend_onto(base, *surface.value(), layer.blend_mode, layer.opacity));
    return {};
}

Result<void> composite_layers_into(std::shared_ptr<Image>& base,
                                   const LayerList& layers,
                                   PixelFormat format,
                                   i32 stack_width,
                                   i32 stack_height,
                                   bool respect_visibility,
                                   i32 inherited_offset_x,
                                   i32 inherited_offset_y) {
    const bool scope_has_solo =
        respect_visibility &&
        std::any_of(layers.begin(), layers.end(), [](const ImageLayer& layer) {
            return subtree_has_solo(layer);
        });
    std::shared_ptr<Image> clip_source;

    for (const auto& layer : layers) {
        if (respect_visibility) {
            const bool participates_in_solo_scope =
                !scope_has_solo || layer.solo || subtree_has_solo(layer);
            if (!layer.visible || !participates_in_solo_scope) {
                continue;
            }
        }

        if (layer.clipped_to_previous && clip_source) {
            auto clipped_surface = render_layer_surface(layer,
                                                        format,
                                                        stack_width,
                                                        stack_height,
                                                        respect_visibility,
                                                        inherited_offset_x,
                                                        inherited_offset_y);
            if (!clipped_surface.ok()) {
                return clipped_surface.error();
            }

            apply_clip_mask(*clipped_surface.value(), *clip_source);
            HOLA_TRY(blend_onto(base, *clipped_surface.value(), layer.blend_mode, layer.opacity));
            continue;
        }

        HOLA_TRY(composite_single_layer(base,
                                        layer,
                                        format,
                                        stack_width,
                                        stack_height,
                                        respect_visibility,
                                        inherited_offset_x,
                                        inherited_offset_y));

        auto next_clip_source = build_clip_mask_surface(layer,
                                                        format,
                                                        stack_width,
                                                        stack_height,
                                                        respect_visibility,
                                                        inherited_offset_x,
                                                        inherited_offset_y);
        if (!next_clip_source.ok()) {
            return next_clip_source.error();
        }
        clip_source = next_clip_source.value();
    }

    return {};
}

bool resolve_effective_state(const LayerList& layers,
                             const StableId& target_id,
                             bool ancestor_visible,
                             bool ancestor_locked,
                             bool ancestor_expanded,
                             LayerEffectiveState& out_state) {
    const bool scope_has_solo =
        std::any_of(layers.begin(), layers.end(), [](const ImageLayer& layer) {
            return subtree_has_solo(layer);
        });

    for (const auto& layer : layers) {
        const bool visible =
            ancestor_visible &&
            layer.visible &&
            (!scope_has_solo || layer.solo || subtree_has_solo(layer));
        const bool locked = ancestor_locked || layer.locked;
        const bool expanded = ancestor_expanded && layer.expanded;

        if (layer.id == target_id) {
            out_state.visible = visible;
            out_state.locked = locked;
            out_state.expanded = expanded;
            out_state.selected = layer.selected;
            out_state.solo = layer.solo;
            return true;
        }

        if (resolve_effective_state(layer.children,
                                    target_id,
                                    visible,
                                    locked,
                                    expanded,
                                    out_state)) {
            return true;
        }
    }

    return false;
}

void append_flattened_order(const LayerList& layers,
                            bool visible_only,
                            bool ancestor_visible,
                            std::vector<StableId>& out_order) {
    const bool scope_has_solo =
        visible_only &&
        std::any_of(layers.begin(), layers.end(), [](const ImageLayer& layer) {
            return subtree_has_solo(layer);
        });

    for (const auto& layer : layers) {
        const bool visible =
            ancestor_visible &&
            layer.visible &&
            (!scope_has_solo || layer.solo || subtree_has_solo(layer));
        if (!visible_only || visible) {
            out_order.push_back(layer.id);
        }
        append_flattened_order(layer.children, visible_only, visible, out_order);
    }
}

Result<void> merge_down_in_container(LayerList& siblings,
                                     size_t upper_index,
                                     PixelFormat format,
                                     i32 stack_width,
                                     i32 stack_height) {
    if (upper_index == 0 || upper_index >= siblings.size()) {
        return Status::invalid_argument("Cannot merge down: invalid index", "img");
    }

    auto merged_canvas = create_canvas(stack_width, stack_height, format);
    if (!merged_canvas.ok()) {
        return merged_canvas.error();
    }
    auto merged = merged_canvas.value();
    LayerList merged_pair;
    merged_pair.reserve(2);
    merged_pair.push_back(siblings[upper_index - 1]);
    merged_pair.push_back(siblings[upper_index]);
    HOLA_TRY(composite_layers_into(merged,
                                   merged_pair,
                                   format,
                                   stack_width,
                                   stack_height,
                                   false,
                                   0,
                                   0));

    ImageLayer replacement = siblings[upper_index - 1];
    replacement.kind = ImageLayerKind::Raster;
    replacement.content = merged;
    replacement.mask.reset();
    replacement.masks.clear();
    replacement.children.clear();
    replacement.blend_mode = BlendMode::Normal;
    replacement.opacity = 1.0f;
    replacement.clipped_to_previous = false;
    replacement.visible = siblings[upper_index - 1].visible || siblings[upper_index].visible;
    replacement.offset_x = 0;
    replacement.offset_y = 0;

    siblings[upper_index - 1] = std::move(replacement);
    siblings.erase(siblings.begin() + static_cast<std::ptrdiff_t>(upper_index));
    return {};
}

} // namespace

LayerStack::LayerStack(i32 width, i32 height)
    : width_(width)
    , height_(height) {}

void LayerStack::add_layer(ImageLayer layer) {
    normalize_layer(layer);
    layers_.push_back(std::move(layer));
    on_changed.emit();
}

void LayerStack::insert_layer(i32 index, ImageLayer layer) {
    normalize_layer(layer);
    const size_t insert_index = clamp_insert_index(index, layers_.size());
    layers_.insert(layers_.begin() + static_cast<std::ptrdiff_t>(insert_index),
                   std::move(layer));
    on_changed.emit();
}

Result<void> LayerStack::add_child(const StableId& parent_id, ImageLayer layer) {
    return insert_child(parent_id,
                        std::numeric_limits<i32>::max(),
                        std::move(layer));
}

Result<void> LayerStack::insert_child(const StableId& parent_id,
                                      i32 index,
                                      ImageLayer layer) {
    auto* parent = find_layer_node(parent_id);
    if (!parent) {
        return Status::not_found("Parent layer not found", "img");
    }
    if (!parent->is_group()) {
        return Status::invalid_argument("Parent layer is not a group", "img");
    }

    normalize_layer(layer);
    const size_t insert_index = clamp_insert_index(index, parent->children.size());
    parent->children.insert(parent->children.begin() +
                                static_cast<std::ptrdiff_t>(insert_index),
                            std::move(layer));
    on_changed.emit();
    return {};
}

Result<void> LayerStack::add_mask(const StableId& layer_id, LayerMask mask) {
    return insert_mask(layer_id, std::numeric_limits<i32>::max(), std::move(mask));
}

Result<void> LayerStack::insert_mask(const StableId& layer_id,
                                     i32 index,
                                     LayerMask mask) {
    auto* layer = find_layer_node(layer_id);
    if (!layer) {
        return Status::not_found("Layer not found", "img");
    }

    normalize_mask(mask);
    const size_t insert_index = clamp_insert_index(index, layer->masks.size());
    layer->masks.insert(layer->masks.begin() +
                            static_cast<std::ptrdiff_t>(insert_index),
                        std::move(mask));
    on_changed.emit();
    return {};
}

Result<void> LayerStack::move_mask(const StableId& layer_id,
                                   const StableId& mask_id,
                                   i32 to_index) {
    auto* layer = find_layer_node(layer_id);
    if (!layer) {
        return Status::not_found("Layer not found", "img");
    }

    std::vector<size_t> path;
    if (!find_mask_path(layer->masks, mask_id, path)) {
        return Status::not_found("Mask not found", "img");
    }

    auto* container = mask_container_from_path(layer->masks, path);
    const size_t from_index = path.back();
    LayerMask moving = std::move((*container)[from_index]);
    container->erase(container->begin() + static_cast<std::ptrdiff_t>(from_index));

    const size_t insert_index = clamp_insert_index(to_index, container->size());
    container->insert(container->begin() +
                          static_cast<std::ptrdiff_t>(insert_index),
                      std::move(moving));
    on_changed.emit();
    return {};
}

void LayerStack::remove_layer(i32 index) {
    if (index < 0 || index >= static_cast<i32>(layers_.size())) {
        return;
    }
    layers_.erase(layers_.begin() + index);
    on_changed.emit();
}

Result<void> LayerStack::remove_layer(const StableId& id) {
    std::vector<size_t> path;
    if (!find_layer_path(layers_, id, path)) {
        return Status::not_found("Layer not found", "img");
    }

    auto* container = container_from_path(layers_, path);
    container->erase(container->begin() + static_cast<std::ptrdiff_t>(path.back()));
    on_changed.emit();
    return {};
}

Result<void> LayerStack::remove_mask(const StableId& layer_id, const StableId& mask_id) {
    auto* layer = find_layer_node(layer_id);
    if (!layer) {
        return Status::not_found("Layer not found", "img");
    }

    std::vector<size_t> path;
    if (!find_mask_path(layer->masks, mask_id, path)) {
        return Status::not_found("Mask not found", "img");
    }

    auto* container = mask_container_from_path(layer->masks, path);
    container->erase(container->begin() + static_cast<std::ptrdiff_t>(path.back()));
    on_changed.emit();
    return {};
}

void LayerStack::move_layer(i32 from, i32 to) {
    const i32 count = static_cast<i32>(layers_.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) {
        return;
    }

    auto moving = std::move(layers_[from]);
    layers_.erase(layers_.begin() + from);
    layers_.insert(layers_.begin() + to, std::move(moving));
    on_changed.emit();
}

Result<void> LayerStack::move_layer(const StableId& id,
                                    const StableId& new_parent_id,
                                    i32 to_index) {
    if (id.is_nil()) {
        return Status::invalid_argument("Layer id cannot be nil", "img");
    }
    if (!new_parent_id.is_nil() && id == new_parent_id) {
        return Status::invalid_argument("Layer cannot become its own parent", "img");
    }

    std::vector<size_t> source_path;
    if (!find_layer_path(layers_, id, source_path)) {
        return Status::not_found("Layer not found", "img");
    }

    const ImageLayer* source_layer = layer_from_path(layers_, source_path);
    if (!source_layer) {
        return Status::not_found("Layer not found", "img");
    }

    if (!new_parent_id.is_nil()) {
        const ImageLayer* parent_layer = find_layer_node(new_parent_id);
        if (!parent_layer) {
            return Status::not_found("Parent layer not found", "img");
        }
        if (!parent_layer->is_group()) {
            return Status::invalid_argument("Parent layer is not a group", "img");
        }
        if (subtree_contains_id(*source_layer, new_parent_id)) {
            return Status::invalid_argument("Cannot move a layer into its own subtree", "img");
        }
    }

    auto* source_container = container_from_path(layers_, source_path);
    ImageLayer moving = std::move((*source_container)[source_path.back()]);
    source_container->erase(source_container->begin() +
                            static_cast<std::ptrdiff_t>(source_path.back()));

    LayerList* target_container = &layers_;
    if (!new_parent_id.is_nil()) {
        auto* parent_layer = find_layer_node(new_parent_id);
        if (!parent_layer) {
            return Status::not_found("Parent layer not found", "img");
        }
        target_container = &parent_layer->children;
    }

    const size_t insert_index = clamp_insert_index(to_index, target_container->size());
    target_container->insert(target_container->begin() +
                                 static_cast<std::ptrdiff_t>(insert_index),
                             std::move(moving));
    on_changed.emit();
    return {};
}

void LayerStack::duplicate_layer(i32 index) {
    if (index < 0 || index >= static_cast<i32>(layers_.size())) {
        return;
    }

    auto duplicate = clone_layer_tree(layers_[index]);
    layers_.insert(layers_.begin() + index + 1, std::move(duplicate));
    on_changed.emit();
}

Result<void> LayerStack::duplicate_layer(const StableId& id) {
    std::vector<size_t> path;
    if (!find_layer_path(layers_, id, path)) {
        return Status::not_found("Layer not found", "img");
    }

    auto* container = container_from_path(layers_, path);
    auto duplicate = clone_layer_tree((*container)[path.back()]);
    container->insert(container->begin() +
                          static_cast<std::ptrdiff_t>(path.back() + 1),
                      std::move(duplicate));
    on_changed.emit();
    return {};
}

ImageLayer& LayerStack::layer(i32 index) {
    return layers_[index];
}

const ImageLayer& LayerStack::layer(i32 index) const {
    return layers_[index];
}

i32 LayerStack::layer_count() const {
    return static_cast<i32>(layers_.size());
}

i32 LayerStack::find_layer(const StableId& id) const {
    for (i32 index = 0; index < static_cast<i32>(layers_.size()); ++index) {
        if (layers_[index].id == id) {
            return index;
        }
    }
    return -1;
}

ImageLayer* LayerStack::find_layer_node(const StableId& id) {
    std::vector<size_t> path;
    if (!find_layer_path(layers_, id, path)) {
        return nullptr;
    }
    return layer_from_path(layers_, path);
}

const ImageLayer* LayerStack::find_layer_node(const StableId& id) const {
    std::vector<size_t> path;
    if (!find_layer_path(layers_, id, path)) {
        return nullptr;
    }
    return layer_from_path(layers_, path);
}

LayerMask* LayerStack::find_mask_node(const StableId& layer_id, const StableId& mask_id) {
    auto* layer = find_layer_node(layer_id);
    if (!layer) {
        return nullptr;
    }

    std::vector<size_t> path;
    if (!find_mask_path(layer->masks, mask_id, path)) {
        return nullptr;
    }
    return mask_from_path(layer->masks, path);
}

const LayerMask* LayerStack::find_mask_node(const StableId& layer_id,
                                            const StableId& mask_id) const {
    const auto* layer = find_layer_node(layer_id);
    if (!layer) {
        return nullptr;
    }

    std::vector<size_t> path;
    if (!find_mask_path(layer->masks, mask_id, path)) {
        return nullptr;
    }
    return mask_from_path(layer->masks, path);
}

Result<LayerEffectiveState> LayerStack::effective_state(const StableId& id) const {
    LayerEffectiveState state;
    if (!resolve_effective_state(layers_, id, true, false, true, state)) {
        return Status::not_found("Layer not found", "img");
    }
    return state;
}

std::vector<StableId> LayerStack::flattened_layer_order(bool visible_only) const {
    std::vector<StableId> order;
    order.reserve(layers_.size());
    append_flattened_order(layers_, visible_only, true, order);
    return order;
}

std::vector<StableId> LayerStack::flattened_mask_order(const StableId& layer_id,
                                                       bool visible_only) const {
    std::vector<StableId> order;
    const auto* layer = find_layer_node(layer_id);
    if (!layer) {
        return order;
    }

    std::vector<const LayerMask*> pending;
    for (auto it = layer->masks.rbegin(); it != layer->masks.rend(); ++it) {
        pending.push_back(&*it);
    }

    while (!pending.empty()) {
        const LayerMask* mask = pending.back();
        pending.pop_back();
        if (!mask) {
            continue;
        }
        if (visible_only && !mask->visible) {
            continue;
        }

        order.push_back(mask->id);
        for (auto it = mask->children.rbegin(); it != mask->children.rend(); ++it) {
            pending.push_back(&*it);
        }
    }

    return order;
}

Result<std::shared_ptr<Image>> LayerStack::flatten() const {
    const PixelFormat working_format = pick_working_format(layers_);
    auto result = create_canvas(width_, height_, working_format);
    if (!result.ok()) {
        return result.error();
    }
    auto flattened = result.value();
    HOLA_TRY(composite_layers_into(flattened,
                                   layers_,
                                   working_format,
                                   width_,
                                   height_,
                                   false,
                                   0,
                                   0));
    return flattened;
}

Result<std::shared_ptr<Image>> LayerStack::flatten_visible() const {
    const PixelFormat working_format = pick_working_format(layers_);
    auto result = create_canvas(width_, height_, working_format);
    if (!result.ok()) {
        return result.error();
    }
    auto flattened = result.value();
    HOLA_TRY(composite_layers_into(flattened,
                                   layers_,
                                   working_format,
                                   width_,
                                   height_,
                                   true,
                                   0,
                                   0));
    return flattened;
}

Result<std::shared_ptr<Image>> LayerStack::flatten_mask(const StableId& layer_id) const {
    std::vector<size_t> path;
    if (!find_layer_path(layers_, layer_id, path)) {
        return Status::not_found("Layer not found", "img");
    }

    const auto* layer = layer_from_path(layers_, path);
    if (!layer) {
        return Status::not_found("Layer not found", "img");
    }

    const auto [offset_x, offset_y] = accumulate_layer_offsets(layers_, path);
    return build_layer_mask_surface(*layer,
                                    pick_working_format(layers_),
                                    width_,
                                    height_,
                                    offset_x,
                                    offset_y);
}

Result<void> LayerStack::merge_down(i32 index) {
    auto result = merge_down_in_container(layers_,
                                          static_cast<size_t>(index),
                                          pick_working_format(layers_),
                                          width_,
                                          height_);
    if (!result.ok()) {
        return result.error();
    }
    on_changed.emit();
    return {};
}

Result<void> LayerStack::merge_down(const StableId& id) {
    std::vector<size_t> path;
    if (!find_layer_path(layers_, id, path)) {
        return Status::not_found("Layer not found", "img");
    }

    auto* container = container_from_path(layers_, path);
    auto result = merge_down_in_container(*container,
                                          path.back(),
                                          pick_working_format(layers_),
                                          width_,
                                          height_);
    if (!result.ok()) {
        return result.error();
    }
    on_changed.emit();
    return {};
}

const char* layer_auto_mask_source_name(LayerAutoMaskSource source) {
    switch (source) {
        case LayerAutoMaskSource::Unknown: return "unknown";
        case LayerAutoMaskSource::ImportedMask: return "imported_mask";
        case LayerAutoMaskSource::SuggestedSubject: return "suggested_subject";
        case LayerAutoMaskSource::SuggestedBackground: return "suggested_background";
        case LayerAutoMaskSource::RefinedSelection: return "refined_selection";
        default: return "unknown";
    }
}

const char* layer_auto_mask_risk_name(LayerAutoMaskRisk risk) {
    switch (risk) {
        case LayerAutoMaskRisk::MultipleIslands: return "multiple_islands";
        case LayerAutoMaskRisk::WeakBoundaryContrast: return "weak_boundary_contrast";
        case LayerAutoMaskRisk::FineBoundaryDetail: return "fine_boundary_detail";
        case LayerAutoMaskRisk::SparseCoverage: return "sparse_coverage";
        case LayerAutoMaskRisk::DominantCoverage: return "dominant_coverage";
        default: return "unknown";
    }
}

LayerMask make_auto_mask(std::shared_ptr<Image> preview_mask,
                         std::shared_ptr<Selection> selection,
                         LayerAutoMaskDiagnostics diagnostics,
                         std::string name) {
    LayerMask mask;
    mask.id = StableId::generate();
    mask.kind = LayerMaskKind::AutoMask;
    mask.name = std::move(name);
    mask.image = std::move(preview_mask);
    mask.selection = std::move(selection);
    mask.auto_mask = std::move(diagnostics);
    normalize_mask(mask);
    return mask;
}

} // namespace hola::img
