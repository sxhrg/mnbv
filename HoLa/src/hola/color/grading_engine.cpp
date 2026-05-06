#include "hola/color/grading_engine.h"

#include "hola/colorscience/gamut.h"
#include "hola/img/convert.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace hola {

namespace {

constexpr char kGradingEngineDomain[] = "color.grading_engine";
constexpr f32 kContrastPivot = 0.18f;
constexpr f32 kEpsilon = 1.0e-6f;

f32 wrap_degrees(f32 value) {
    value = std::fmod(value, 360.0f);
    if (value < 0.0f) {
        value += 360.0f;
    }
    return value;
}

Result<void> validate_op(const GradeOp& op) {
    switch (op.type) {
    case GradeOp::Type::Lut1D:
        if (!op.lut_1d) {
            return Status::failed_precondition(
                "LUT 1D operation is missing LUT data",
                kGradingEngineDomain);
        }
        break;
    case GradeOp::Type::Lut3D:
        if (!op.lut_3d) {
            return Status::failed_precondition(
                "LUT 3D operation is missing LUT data",
                kGradingEngineDomain);
        }
        break;
    default:
        break;
    }
    return {};
}

void apply_transfer_in_place(f32* data, i32 pixel_count, TransferFunction tf, bool inverse) {
    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * 4;
        if (inverse) {
            data[off] = color::apply_eotf(data[off], tf);
            data[off + 1] = color::apply_eotf(data[off + 1], tf);
            data[off + 2] = color::apply_eotf(data[off + 2], tf);
        } else {
            data[off] = color::apply_oetf(data[off], tf);
            data[off + 1] = color::apply_oetf(data[off + 1], tf);
            data[off + 2] = color::apply_oetf(data[off + 2], tf);
        }
    }
}

void apply_exposure_in_place(f32* data, i32 pixel_count, f32 exposure_ev) {
    if (std::abs(exposure_ev) <= kEpsilon) {
        return;
    }

    const f32 scale = std::pow(2.0f, exposure_ev);
    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * 4;
        data[off] *= scale;
        data[off + 1] *= scale;
        data[off + 2] *= scale;
    }
}

void apply_contrast_in_place(f32* data, i32 pixel_count, f32 contrast) {
    if (std::abs(contrast - 1.0f) <= kEpsilon) {
        return;
    }

    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * 4;
        data[off] = (data[off] - kContrastPivot) * contrast + kContrastPivot;
        data[off + 1] = (data[off + 1] - kContrastPivot) * contrast + kContrastPivot;
        data[off + 2] = (data[off + 2] - kContrastPivot) * contrast + kContrastPivot;
    }
}

void apply_saturation_in_place(f32* data, i32 pixel_count, f32 saturation) {
    if (std::abs(saturation - 1.0f) <= kEpsilon) {
        return;
    }

    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * 4;
        const f32 luma = color::luminance_709(data[off], data[off + 1], data[off + 2]);
        data[off] = luma + (data[off] - luma) * saturation;
        data[off + 1] = luma + (data[off + 1] - luma) * saturation;
        data[off + 2] = luma + (data[off + 2] - luma) * saturation;
    }
}

void apply_hue_sat_in_place(f32* data, i32 pixel_count, f32 hue_shift, f32 saturation) {
    if (std::abs(hue_shift) <= kEpsilon && std::abs(saturation - 1.0f) <= kEpsilon) {
        return;
    }

    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 off = i * 4;
        f32 h = 0.0f;
        f32 s = 0.0f;
        f32 v = 0.0f;
        color::rgb_to_hsv(data[off], data[off + 1], data[off + 2], h, s, v);
        h = wrap_degrees(h + hue_shift);
        s *= saturation;
        color::hsv_to_rgb(h, s, v, data[off], data[off + 1], data[off + 2]);
    }
}

} // namespace

void GradingStack::add_op(GradeOp op) {
    ops_.push_back(std::move(op));
}

void GradingStack::insert_op(i32 index, GradeOp op) {
    const i32 clamped_index = std::clamp(index, 0, static_cast<i32>(ops_.size()));
    ops_.insert(ops_.begin() + clamped_index, std::move(op));
}

void GradingStack::remove_op(i32 index) {
    if (index < 0 || index >= static_cast<i32>(ops_.size())) {
        return;
    }
    ops_.erase(ops_.begin() + index);
}

void GradingStack::move_op(i32 from, i32 to) {
    if (from < 0 || from >= static_cast<i32>(ops_.size())) {
        return;
    }

    const i32 target = std::clamp(to, 0, static_cast<i32>(ops_.size()) - 1);
    if (from == target) {
        return;
    }

    GradeOp op = std::move(ops_[from]);
    ops_.erase(ops_.begin() + from);
    const i32 insertion_index = std::clamp(to, 0, static_cast<i32>(ops_.size()));
    ops_.insert(ops_.begin() + insertion_index, std::move(op));
}

void GradingStack::set_op_enabled(i32 index, bool enabled) {
    if (index < 0 || index >= static_cast<i32>(ops_.size())) {
        return;
    }
    ops_[index].enabled = enabled;
}

void GradingStack::clear() {
    ops_.clear();
}

Result<std::shared_ptr<img::Image>> GradingStack::apply(const img::Image& input) const {
    if (ops_.empty()) {
        auto copy = input.clone();
        if (!copy) {
            return Status::internal("Failed to clone source image", kGradingEngineDomain);
        }
        return copy;
    }

    const auto& info = input.format_info();
    if (info.is_planar || info.channels < 3) {
        return Status::unsupported(
            "Grading stack requires packed RGB or RGBA image data",
            kGradingEngineDomain);
    }

    auto working = img::convert(input, PixelFormat::RGBA32F);
    if (!working.ok()) {
        return working.error();
    }

    auto& image = *working.value();
    HOLA_TRY(apply_buffer(reinterpret_cast<f32*>(image.data()), image.width() * image.height()));

    if (input.format() == PixelFormat::RGBA32F) {
        return working.value();
    }

    auto restored = img::convert(image, input.format());
    if (!restored.ok()) {
        return restored.error();
    }
    return restored.value();
}

Result<void> GradingStack::apply_buffer(f32* data, i32 pixel_count) const {
    if (pixel_count < 0) {
        return Status::invalid_argument(
            "Pixel count must be non-negative",
            kGradingEngineDomain);
    }
    if (pixel_count == 0 || ops_.empty()) {
        return {};
    }
    if (data == nullptr) {
        return Status::invalid_argument(
            "Pixel buffer must not be null",
            kGradingEngineDomain);
    }

    for (const auto& op : ops_) {
        if (!op.enabled) {
            continue;
        }
        HOLA_TRY(validate_op(op));
        apply_single_op(data, pixel_count, op);
    }

    return {};
}

void GradingStack::apply_single_op(f32* data, i32 pixel_count, const GradeOp& op) const {
    switch (op.type) {
    case GradeOp::Type::CDL:
        color::apply_cdl_buffer(data, pixel_count, 4, op.cdl);
        break;
    case GradeOp::Type::LiftGammaGain:
        color::apply_lift_gamma_gain_buffer(data, pixel_count, 4, op.lgg);
        break;
    case GradeOp::Type::ColorBalance:
        color::apply_color_balance_buffer(data, pixel_count, 4, op.color_balance);
        break;
    case GradeOp::Type::WhiteBalance:
        color::apply_white_balance_buffer(data, pixel_count, 4, op.temperature_k, op.tint);
        break;
    case GradeOp::Type::Exposure:
        apply_exposure_in_place(data, pixel_count, op.exposure_ev);
        break;
    case GradeOp::Type::Contrast:
        apply_contrast_in_place(data, pixel_count, op.contrast);
        break;
    case GradeOp::Type::Saturation:
        apply_saturation_in_place(data, pixel_count, op.saturation);
        break;
    case GradeOp::Type::HueSat:
        apply_hue_sat_in_place(data, pixel_count, op.hue_shift, op.saturation);
        break;
    case GradeOp::Type::Lut1D:
        op.lut_1d->apply_buffer(data, pixel_count, 4);
        break;
    case GradeOp::Type::Lut3D:
        op.lut_3d->apply_buffer(data, pixel_count, 4);
        break;
    case GradeOp::Type::ToneMap:
        color::tonemap_buffer(data, pixel_count, 4, op.tonemap_params);
        break;
    case GradeOp::Type::TransferIn:
        apply_transfer_in_place(data, pixel_count, op.transfer_in, true);
        break;
    case GradeOp::Type::TransferOut:
        apply_transfer_in_place(data, pixel_count, op.transfer_out, false);
        break;
    case GradeOp::Type::GamutConvert:
        color::convert_rgb(data, data, pixel_count, 4, op.src_gamut, op.dst_gamut);
        break;
    }
}

} // namespace hola
