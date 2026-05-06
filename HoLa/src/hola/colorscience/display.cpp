// hola/colorscience/display.cpp - Display calibration and management implementations
#include "hola/colorscience/display.h"
#include "hola/colorscience/gamut.h"
#include "hola/colorscience/transfer.h"
#include "hola/algo/math_utils.h"

#include <algorithm>
#include <cmath>

namespace hola::color {

namespace {

constexpr char kDisplayDomain[] = "display";

f32 clamp_unit(f32 value) {
    return algo::clamp(value, 0.0f, 1.0f);
}

Result<void> validate_buffer(f32* data, i32 pixel_count, i32 channels, std::string_view op_name) {
    if (!data || pixel_count <= 0 || channels < 3) {
        return Status::invalid_argument(
            std::string("Invalid buffer for ") + std::string(op_name),
            kDisplayDomain);
    }
    return {};
}

bool valid_white_point(f32 x, f32 y) {
    return std::isfinite(x) && std::isfinite(y) &&
           x > 0.0f && y > 0.0f &&
           x < 1.0f && y < 1.0f &&
           x + y < 1.0f;
}

} // namespace

// ============================================================
// Built-in display profiles
// ============================================================

namespace display_profiles {

DisplayProfile sdr_srgb() {
    DisplayProfile p;
    p.name = "SDR sRGB";
    p.color_space = ColorSpace::sRGB;
    p.transfer = TransferFunction::sRGB;
    p.peak_luminance = 100.0f;
    p.min_luminance = 0.05f;
    p.white_point_x = 0.3127f;
    p.white_point_y = 0.3290f;
    p.is_hdr = false;
    return p;
}

DisplayProfile sdr_rec709() {
    DisplayProfile p;
    p.name = "SDR Rec.709";
    p.color_space = ColorSpace::Rec709;
    p.transfer = TransferFunction::Gamma22;
    p.peak_luminance = 100.0f;
    p.min_luminance = 0.05f;
    p.white_point_x = 0.3127f;
    p.white_point_y = 0.3290f;
    p.is_hdr = false;
    return p;
}

DisplayProfile hdr_pq_1000() {
    DisplayProfile p;
    p.name = "HDR PQ 1000 nit";
    p.color_space = ColorSpace::Rec2020;
    p.transfer = TransferFunction::PQ;
    p.peak_luminance = 1000.0f;
    p.min_luminance = 0.005f;
    p.white_point_x = 0.3127f;
    p.white_point_y = 0.3290f;
    p.is_hdr = true;
    return p;
}

DisplayProfile hdr_pq_4000() {
    DisplayProfile p;
    p.name = "HDR PQ 4000 nit";
    p.color_space = ColorSpace::Rec2020;
    p.transfer = TransferFunction::PQ;
    p.peak_luminance = 4000.0f;
    p.min_luminance = 0.005f;
    p.white_point_x = 0.3127f;
    p.white_point_y = 0.3290f;
    p.is_hdr = true;
    return p;
}

DisplayProfile hdr_hlg() {
    DisplayProfile p;
    p.name = "HDR HLG";
    p.color_space = ColorSpace::Rec2020;
    p.transfer = TransferFunction::HLG;
    p.peak_luminance = 1000.0f;
    p.min_luminance = 0.005f;
    p.white_point_x = 0.3127f;
    p.white_point_y = 0.3290f;
    p.is_hdr = true;
    return p;
}

DisplayProfile dci_p3_d65() {
    DisplayProfile p;
    p.name = "DCI-P3 D65";
    p.color_space = ColorSpace::DCI_P3;
    p.transfer = TransferFunction::sRGB;
    p.peak_luminance = 100.0f;
    p.min_luminance = 0.05f;
    p.white_point_x = 0.3127f;
    p.white_point_y = 0.3290f;
    p.is_hdr = false;
    return p;
}

DisplayProfile aces_sdr() {
    DisplayProfile p;
    p.name = "ACES SDR";
    p.color_space = ColorSpace::ACEScg;
    p.transfer = TransferFunction::sRGB;
    p.peak_luminance = 100.0f;
    p.min_luminance = 0.05f;
    p.white_point_x = 0.32168f;
    p.white_point_y = 0.33767f;
    p.is_hdr = false;
    return p;
}

} // namespace display_profiles

// ============================================================
// DisplayManager
// ============================================================

DisplayManager::DisplayManager() {
    register_builtins();
}

DisplayManager& DisplayManager::instance() {
    static DisplayManager mgr;
    return mgr;
}

void DisplayManager::add_profile(DisplayProfile profile) {
    for (auto& p : profiles_) {
        if (p.name == profile.name) {
            p = std::move(profile);
            return;
        }
    }
    profiles_.push_back(std::move(profile));
}

void DisplayManager::set_active(std::string_view name) {
    for (i32 i = 0; i < static_cast<i32>(profiles_.size()); ++i) {
        if (profiles_[i].name == name) {
            active_index_ = i;
            return;
        }
    }
}

const DisplayProfile& DisplayManager::active() const {
    return profiles_[active_index_];
}

std::vector<std::string> DisplayManager::profile_names() const {
    std::vector<std::string> names;
    names.reserve(profiles_.size());
    for (const auto& p : profiles_) {
        names.push_back(p.name);
    }
    return names;
}

const DisplayProfile* DisplayManager::find(std::string_view name) const {
    for (const auto& p : profiles_) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

void DisplayManager::register_builtins() {
    add_profile(display_profiles::sdr_srgb());
    add_profile(display_profiles::sdr_rec709());
    add_profile(display_profiles::hdr_pq_1000());
    add_profile(display_profiles::hdr_pq_4000());
    add_profile(display_profiles::hdr_hlg());
    add_profile(display_profiles::dci_p3_d65());
    add_profile(display_profiles::aces_sdr());
}

void DisplayManager::clear() {
    profiles_.clear();
    register_builtins();
    active_index_ = 0;
}

Result<void> validate_display_profile(const DisplayProfile& profile) {
    if (profile.name.empty()) {
        return Status::invalid_argument(
            "Display profile name cannot be empty",
            kDisplayDomain);
    }
    if (!std::isfinite(profile.peak_luminance) || profile.peak_luminance <= 0.0f) {
        return Status::invalid_argument(
            "Display profile peak luminance must be positive and finite",
            kDisplayDomain);
    }
    if (!std::isfinite(profile.min_luminance) || profile.min_luminance < 0.0f ||
        profile.min_luminance >= profile.peak_luminance) {
        return Status::invalid_argument(
            "Display profile luminance range is invalid",
            kDisplayDomain);
    }
    if (!valid_white_point(profile.white_point_x, profile.white_point_y)) {
        return Status::invalid_argument(
            "Display profile white point must contain valid chromaticity coordinates",
            kDisplayDomain);
    }
    return {};
}

Result<void> apply_display_transform(
    const DisplayProfile& profile,
    f32* data,
    i32 pixel_count,
    i32 channels,
    const DisplayTransformOptions& options) {
    HOLA_TRY(validate_buffer(data, pixel_count, channels, "display transform"));
    HOLA_TRY(validate_display_profile(profile));

    const algo::Mat3 matrix =
        compute_conversion_matrix(options.source_color_space, profile.color_space);

    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * channels;
        f32 r = data[off];
        f32 g = data[off + 1];
        f32 b = data[off + 2];

        if (options.source_transfer != TransferFunction::Linear) {
            r = apply_eotf(r, options.source_transfer);
            g = apply_eotf(g, options.source_transfer);
            b = apply_eotf(b, options.source_transfer);
        }

        if (options.source_color_space != profile.color_space) {
            const f32 out_r = matrix.at(0, 0) * r + matrix.at(0, 1) * g + matrix.at(0, 2) * b;
            const f32 out_g = matrix.at(1, 0) * r + matrix.at(1, 1) * g + matrix.at(1, 2) * b;
            const f32 out_b = matrix.at(2, 0) * r + matrix.at(2, 1) * g + matrix.at(2, 2) * b;
            r = out_r;
            g = out_g;
            b = out_b;
        }

        if (options.apply_tone_map) {
            tonemap_rgb(r, g, b, options.tone_map);
        }

        if (profile.is_hdr && profile.transfer == TransferFunction::PQ) {
            const f32 scale = profile.peak_luminance / 10000.0f;
            r *= scale;
            g *= scale;
            b *= scale;
        }

        if (profile.transfer != TransferFunction::Linear) {
            const f32 enc_r = apply_oetf(options.clamp_output ? clamp_unit(r) : std::max(r, 0.0f),
                                         profile.transfer);
            const f32 enc_g = apply_oetf(options.clamp_output ? clamp_unit(g) : std::max(g, 0.0f),
                                         profile.transfer);
            const f32 enc_b = apply_oetf(options.clamp_output ? clamp_unit(b) : std::max(b, 0.0f),
                                         profile.transfer);
            r = enc_r;
            g = enc_g;
            b = enc_b;
        } else if (options.clamp_output) {
            r = clamp_unit(r);
            g = clamp_unit(g);
            b = clamp_unit(b);
        }

        data[off] = r;
        data[off + 1] = g;
        data[off + 2] = b;
    }

    if (options.apply_calibration_lut && profile.calibration_lut) {
        profile.calibration_lut->apply_buffer(data, pixel_count, channels);
    }

    return {};
}

Result<void> apply_inverse_display_transform(
    const DisplayProfile& profile,
    f32* data,
    i32 pixel_count,
    i32 channels,
    const InverseDisplayTransformOptions& options) {
    HOLA_TRY(validate_buffer(data, pixel_count, channels, "inverse display transform"));
    HOLA_TRY(validate_display_profile(profile));

    const algo::Mat3 matrix =
        compute_conversion_matrix(profile.color_space, options.target_color_space);

    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * channels;
        f32 r = data[off];
        f32 g = data[off + 1];
        f32 b = data[off + 2];

        if (profile.transfer != TransferFunction::Linear) {
            r = apply_eotf(clamp_unit(r), profile.transfer);
            g = apply_eotf(clamp_unit(g), profile.transfer);
            b = apply_eotf(clamp_unit(b), profile.transfer);
        }

        if (profile.is_hdr && profile.transfer == TransferFunction::PQ) {
            const f32 inv_scale = 10000.0f / profile.peak_luminance;
            r *= inv_scale;
            g *= inv_scale;
            b *= inv_scale;
        }

        if (profile.color_space != options.target_color_space) {
            const f32 out_r = matrix.at(0, 0) * r + matrix.at(0, 1) * g + matrix.at(0, 2) * b;
            const f32 out_g = matrix.at(1, 0) * r + matrix.at(1, 1) * g + matrix.at(1, 2) * b;
            const f32 out_b = matrix.at(2, 0) * r + matrix.at(2, 1) * g + matrix.at(2, 2) * b;
            r = out_r;
            g = out_g;
            b = out_b;
        }

        if (options.target_transfer != TransferFunction::Linear) {
            const f32 enc_r = apply_oetf(options.clamp_output ? clamp_unit(r) : std::max(r, 0.0f),
                                         options.target_transfer);
            const f32 enc_g = apply_oetf(options.clamp_output ? clamp_unit(g) : std::max(g, 0.0f),
                                         options.target_transfer);
            const f32 enc_b = apply_oetf(options.clamp_output ? clamp_unit(b) : std::max(b, 0.0f),
                                         options.target_transfer);
            r = enc_r;
            g = enc_g;
            b = enc_b;
        } else if (options.clamp_output) {
            r = clamp_unit(r);
            g = clamp_unit(g);
            b = clamp_unit(b);
        }

        data[off] = r;
        data[off + 1] = g;
        data[off + 2] = b;
    }

    return {};
}

Result<void> DisplayManager::apply_display_transform(f32* data, i32 pixel_count, i32 channels) const {
    return ::hola::color::apply_display_transform(
        active(),
        data,
        pixel_count,
        channels,
        {});
}

Result<void> DisplayManager::apply_inverse_display_transform(
    f32* data,
    i32 pixel_count,
    i32 channels) const {
    return ::hola::color::apply_inverse_display_transform(
        active(),
        data,
        pixel_count,
        channels,
        {});
}

} // namespace hola::color
