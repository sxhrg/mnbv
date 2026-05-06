// hola/colorscience/icc.h - Basic ICC profile parsing
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/colorscience/lut.h"
#include "hola/colorscience/display.h"
#include <string>
#include <vector>
#include <memory>

namespace hola::color {

struct IccProfile {
    // Header info
    std::string description;
    std::string copyright;

    enum class Class { Input, Display, Output, ColorSpace, Abstract, Link, Named } profile_class = Class::Display;
    enum class Intent { Perceptual, RelativeColorimetric, Saturation, AbsoluteColorimetric } rendering_intent = Intent::Perceptual;

    // Color space info
    std::string color_space;        // "RGB ", "CMYK", "Lab ", etc.
    std::string pcs;                // Profile Connection Space: "XYZ " or "Lab "

    // Chromaticity (if available)
    f32 red_x = 0, red_y = 0;
    f32 green_x = 0, green_y = 0;
    f32 blue_x = 0, blue_y = 0;
    f32 white_x = 0, white_y = 0;

    // TRC (Tone Response Curve) - gamma or curve
    f32 red_gamma = 2.2f;
    f32 green_gamma = 2.2f;
    f32 blue_gamma = 2.2f;
    bool has_trc = false;

    // Optional LUT
    std::shared_ptr<Lut3D> a2b_lut;    // device to PCS
    std::shared_ptr<Lut3D> b2a_lut;    // PCS to device
};

// Parse an ICC profile from file
Result<IccProfile> parse_icc(std::string_view path);

// Parse ICC profile from memory
Result<IccProfile> parse_icc_bytes(const u8* data, size_t size);

// Get the ICC profile embedded in a JPEG/TIFF/PNG (if any)
Result<IccProfile> extract_embedded_icc(std::string_view image_path);

// Convert ICC profile to a DisplayProfile
DisplayProfile icc_to_display_profile(const IccProfile& icc);

} // namespace hola::color
