// hola/color/grading_engine.h - Production color grading engine
// Bridges the old color module with the new colorscience library
#pragma once

#include "hola/img/image.h"
#include "hola/colorscience/grading.h"
#include "hola/colorscience/tonemap.h"
#include "hola/colorscience/convert.h"
#include "hola/colorscience/lut.h"
#include "hola/colorscience/transfer.h"
#include "hola/core/status.h"
#include <memory>
#include <vector>

namespace hola {

// A grading operation in the stack
struct GradeOp {
    enum class Type {
        CDL, LiftGammaGain, ColorBalance, WhiteBalance,
        Exposure, Contrast, Saturation, HueSat,
        Lut1D, Lut3D, ToneMap,
        TransferIn, TransferOut,    // linearize / de-linearize
        GamutConvert,               // color space conversion
    };

    Type type;
    color::CDL cdl;
    color::LiftGammaGain lgg;
    color::ColorBalance color_balance;
    f32 temperature_k = 6500;
    f32 tint = 0;
    f32 exposure_ev = 0;
    f32 contrast = 1;
    f32 saturation = 1;
    f32 hue_shift = 0;
    color::ToneMapParams tonemap_params;
    TransferFunction transfer_in = TransferFunction::sRGB;
    TransferFunction transfer_out = TransferFunction::sRGB;
    ColorSpace src_gamut = ColorSpace::sRGB;
    ColorSpace dst_gamut = ColorSpace::sRGB;

    // LUT references
    std::shared_ptr<color::Lut1D> lut_1d;
    std::shared_ptr<color::Lut3D> lut_3d;

    bool enabled = true;
};

// Color grading stack (ordered list of operations)
class GradingStack {
public:
    void add_op(GradeOp op);
    void insert_op(i32 index, GradeOp op);
    void remove_op(i32 index);
    void move_op(i32 from, i32 to);
    void set_op_enabled(i32 index, bool enabled);

    const std::vector<GradeOp>& ops() const { return ops_; }
    i32 op_count() const { return static_cast<i32>(ops_.size()); }
    void clear();

    // Apply the entire grading stack to an image
    Result<std::shared_ptr<img::Image>> apply(const img::Image& input) const;

    // Apply to a pixel buffer in-place (f32 RGBA interleaved)
    Result<void> apply_buffer(f32* data, i32 pixel_count) const;

private:
    std::vector<GradeOp> ops_;

    void apply_single_op(f32* data, i32 pixel_count, const GradeOp& op) const;
};

} // namespace hola
