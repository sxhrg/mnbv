#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include <memory>
#include <vector>
#include <string>
#include <unordered_map>

namespace hola::ai {

// Segmentation class labels
enum class SegmentClass : u8 {
    Background = 0, Person, Face, Hair, Sky, Ground, Building,
    Vehicle, Animal, Plant, Water, Food, Furniture, Text, Unknown = 255
};

const char* segment_class_name(SegmentClass cls);
u32 segment_class_color(SegmentClass cls); // RGBA color for visualization

// Segmentation mask (one class label per pixel)
class SegmentationMask {
public:
    static std::shared_ptr<SegmentationMask> create(i32 width, i32 height);

    i32 width() const { return width_; }
    i32 height() const { return height_; }

    SegmentClass at(i32 x, i32 y) const;
    void set(i32 x, i32 y, SegmentClass cls);

    // Get binary mask for a specific class (white = class, black = not)
    std::shared_ptr<img::Image> class_mask(SegmentClass cls) const;

    // Get colored visualization
    std::shared_ptr<img::Image> to_color_image() const;

    // Get all classes present in the mask
    std::vector<SegmentClass> present_classes() const;

    // Pixel count per class
    std::unordered_map<SegmentClass, i32> class_histogram() const;

    // Refine mask edges (morphological cleanup)
    void refine(i32 iterations = 1);

    const u8* data() const { return data_.data(); }
    u8* data() { return data_.data(); }

private:
    SegmentationMask() = default;
    i32 width_ = 0, height_ = 0;
    std::vector<u8> data_;
};

// Simple person/background segmentation using color and edge cues
Result<std::shared_ptr<SegmentationMask>> segment_person(
    const img::Image& input, CancelTokenPtr cancel = nullptr);

// Segment by color similarity (flood-fill style)
Result<std::shared_ptr<SegmentationMask>> segment_by_color(
    const img::Image& input, f32 tolerance = 0.15f, i32 min_region_size = 100);

// Segment foreground from background using GrabCut-like algorithm
Result<std::shared_ptr<SegmentationMask>> segment_foreground(
    const img::Image& input,
    i32 rect_x, i32 rect_y, i32 rect_w, i32 rect_h,
    i32 iterations = 5);

} // namespace hola::ai
