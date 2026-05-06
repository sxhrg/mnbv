// hola/colorscience/lut.h - 1D and 3D LUT engine
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <string>
#include <string_view>

namespace hola::color {

// 1D LUT (per-channel lookup table)
class Lut1D {
public:
    static Result<Lut1D> create(i32 size);

    i32 size() const { return size_; }

    f32* channel(i32 ch);
    const f32* channel(i32 ch) const;

    // Apply LUT to a single value (with interpolation)
    f32 apply(f32 value, i32 channel) const;

    // Apply to RGB triplet
    void apply_rgb(f32& r, f32& g, f32& b) const;

    // Apply to pixel buffer (interleaved RGB or RGBA float)
    void apply_buffer(f32* data, i32 pixel_count, i32 channels) const;

    // Set to identity
    void set_identity();

private:
    i32 size_ = 0;
    std::vector<f32> data_; // size * 3 (R, G, B channels)
};

// 3D LUT (cube lookup table)
class Lut3D {
public:
    static Result<Lut3D> create(i32 size);

    i32 size() const { return size_; }

    f32* data() { return data_.data(); }
    const f32* data() const { return data_.data(); }

    void set(i32 r, i32 g, i32 b, f32 out_r, f32 out_g, f32 out_b);
    void get(i32 r, i32 g, i32 b, f32& out_r, f32& out_g, f32& out_b) const;

    // Apply with trilinear interpolation
    void apply_rgb(f32& r, f32& g, f32& b) const;

    // Apply to pixel buffer
    void apply_buffer(f32* data, i32 pixel_count, i32 channels) const;

    // Set to identity
    void set_identity();

    // Load/save .cube format
    static Result<Lut3D> load_cube(std::string_view path);
    Result<void> save_cube(std::string_view path) const;

private:
    i32 size_ = 0;
    std::vector<f32> data_; // size^3 * 3

    i32 index(i32 r, i32 g, i32 b) const { return (r * size_ * size_ + g * size_ + b) * 3; }
};

} // namespace hola::color
