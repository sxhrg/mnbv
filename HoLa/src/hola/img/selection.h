#pragma once
#include "hola/img/image.h"
#include "hola/algo/vec.h"
#include "hola/geo/path.h"
#include "hola/core/status.h"
#include <memory>
#include <vector>

namespace hola::img {

// Selection mask (grayscale image, 0=unselected, 1=selected, fractional=partial)
class Selection {
public:
    static std::shared_ptr<Selection> create(i32 width, i32 height);
    // Import selection strength from a mask image. RGB contributes luminance and alpha attenuates it.
    static std::shared_ptr<Selection> from_image(const Image& mask);

    i32 width() const { return width_; }
    i32 height() const { return height_; }

    f32 at(i32 x, i32 y) const;
    void set(i32 x, i32 y, f32 value);

    // Selection operations
    void select_all();
    void deselect_all();
    void invert();

    // Combine with another selection
    void add(const Selection& other);       // union
    void subtract(const Selection& other);  // difference
    void intersect(const Selection& other);

    // Modify
    void feather(f32 radius);               // blur edges
    void expand(i32 pixels);
    void contract(i32 pixels);

    // Create from shapes
    static std::shared_ptr<Selection> from_rect(i32 w, i32 h, i32 x, i32 y, i32 rw, i32 rh);
    static std::shared_ptr<Selection> from_ellipse(i32 w, i32 h, i32 cx, i32 cy, i32 rx, i32 ry);
    static std::shared_ptr<Selection> from_path(i32 w, i32 h, const geo::Path& path);

    // Color-based selection (magic wand)
    static std::shared_ptr<Selection> from_color(const Image& image, i32 x, i32 y, f32 tolerance);

    // Apply selection as a mask to an image.
    // Alpha-capable formats keep straight RGB and attenuate alpha; formats without alpha attenuate samples.
    Result<std::shared_ptr<Image>> apply_to(const Image& image) const;

    // Get as image (for display)
    std::shared_ptr<Image> to_image() const;

    // Bounding box of selected area
    struct BBox { i32 x, y, w, h; };
    BBox bounding_box() const;

    bool is_empty() const;
    f32 selected_percentage() const;

private:
    Selection() = default;
    i32 width_ = 0, height_ = 0;
    std::vector<f32> data_;
};

} // namespace hola::img
