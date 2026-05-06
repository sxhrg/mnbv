// hola/colorscience/convert.h - Color space conversions
#pragma once

#include "hola/core/types.h"

namespace hola::color {

// RGB <-> XYZ (CIE 1931, D65 illuminant)
void rgb_to_xyz(f32 r, f32 g, f32 b, f32& x, f32& y, f32& z, ColorSpace cs = ColorSpace::sRGB);
void xyz_to_rgb(f32 x, f32 y, f32 z, f32& r, f32& g, f32& b, ColorSpace cs = ColorSpace::sRGB);

// RGB <-> Lab (CIE L*a*b*, D65)
void rgb_to_lab(f32 r, f32 g, f32 b, f32& L, f32& a, f32& lab_b, ColorSpace cs = ColorSpace::sRGB);
void lab_to_rgb(f32 L, f32 a, f32 lab_b, f32& r, f32& g, f32& b, ColorSpace cs = ColorSpace::sRGB);

// RGB <-> HSV
void rgb_to_hsv(f32 r, f32 g, f32 b, f32& h, f32& s, f32& v);
void hsv_to_rgb(f32 h, f32 s, f32 v, f32& r, f32& g, f32& b);

// RGB <-> HSL
void rgb_to_hsl(f32 r, f32 g, f32 b, f32& h, f32& s, f32& l);
void hsl_to_rgb(f32 h, f32 s, f32 l, f32& r, f32& g, f32& b);

// RGB <-> YCbCr (BT.709)
void rgb_to_ycbcr_709(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr);
void ycbcr_709_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b);

// RGB <-> YCbCr (BT.601)
void rgb_to_ycbcr_601(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr);
void ycbcr_601_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b);

// RGB <-> YCbCr (BT.2020)
void rgb_to_ycbcr_2020(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr);
void ycbcr_2020_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b);

// Luminance (BT.709)
f32 luminance_709(f32 r, f32 g, f32 b);

// Color difference (CIE Delta E 2000)
f32 delta_e_2000(f32 L1, f32 a1, f32 b1, f32 L2, f32 a2, f32 b2);

// Batch conversions (pixel buffer, interleaved RGB f32)
void batch_rgb_to_hsv(f32* data, i32 pixel_count);
void batch_hsv_to_rgb(f32* data, i32 pixel_count);
void batch_rgb_to_lab(f32* data, i32 pixel_count, ColorSpace cs = ColorSpace::sRGB);
void batch_lab_to_rgb(f32* data, i32 pixel_count, ColorSpace cs = ColorSpace::sRGB);

} // namespace hola::color
