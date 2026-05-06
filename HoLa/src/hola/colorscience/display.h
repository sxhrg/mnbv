// hola/colorscience/display.h - Display calibration and management
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/colorscience/lut.h"
#include "hola/colorscience/tonemap.h"
#include <string>
#include <string_view>
#include <memory>
#include <vector>

namespace hola::color {

struct DisplayProfile {
    std::string name;
    ColorSpace color_space = ColorSpace::sRGB;
    TransferFunction transfer = TransferFunction::sRGB;
    f32 peak_luminance = 100.0f;    // nits (SDR = 100, HDR up to 10000)
    f32 min_luminance = 0.05f;
    f32 white_point_x = 0.3127f;    // D65
    f32 white_point_y = 0.3290f;
    bool is_hdr = false;

    // Optional calibration LUT
    std::shared_ptr<Lut3D> calibration_lut;
};

struct DisplayTransformOptions {
    ColorSpace source_color_space = ColorSpace::sRGB;
    TransferFunction source_transfer = TransferFunction::Linear;
    bool apply_tone_map = false;
    ToneMapParams tone_map;
    bool apply_calibration_lut = true;
    bool clamp_output = true;
};

struct InverseDisplayTransformOptions {
    ColorSpace target_color_space = ColorSpace::sRGB;
    TransferFunction target_transfer = TransferFunction::Linear;
    bool clamp_output = false;
};

Result<void> validate_display_profile(const DisplayProfile& profile);

Result<void> apply_display_transform(
    const DisplayProfile& profile,
    f32* data,
    i32 pixel_count,
    i32 channels,
    const DisplayTransformOptions& options = {});

Result<void> apply_inverse_display_transform(
    const DisplayProfile& profile,
    f32* data,
    i32 pixel_count,
    i32 channels,
    const InverseDisplayTransformOptions& options = {});

class DisplayManager {
public:
    static DisplayManager& instance();

    // Register a display profile
    void add_profile(DisplayProfile profile);

    // Get/set active display profile
    void set_active(std::string_view name);
    const DisplayProfile& active() const;

    // Get all profiles
    std::vector<std::string> profile_names() const;
    const DisplayProfile* find(std::string_view name) const;

    // Register built-in profiles
    void register_builtins();

    // Apply display transform to a pixel buffer (working space -> display)
    Result<void> apply_display_transform(f32* data, i32 pixel_count, i32 channels) const;

    // Apply inverse display transform (display -> working space)
    Result<void> apply_inverse_display_transform(f32* data, i32 pixel_count, i32 channels) const;

    void clear();

private:
    DisplayManager();
    std::vector<DisplayProfile> profiles_;
    i32 active_index_ = 0;
};

// Built-in display profiles
namespace display_profiles {
    DisplayProfile sdr_srgb();
    DisplayProfile sdr_rec709();
    DisplayProfile hdr_pq_1000();
    DisplayProfile hdr_pq_4000();
    DisplayProfile hdr_hlg();
    DisplayProfile dci_p3_d65();
    DisplayProfile aces_sdr();
}

} // namespace hola::color
