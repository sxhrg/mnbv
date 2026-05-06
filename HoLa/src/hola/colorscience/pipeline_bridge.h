// Native colorscience pipeline bridge that replaces the legacy
// editing/color_pipeline forwarding header.
//
// This surface intentionally uses the unified core ColorSpace and
// TransferFunction enums from hola/core/types.h so new code does not
// introduce a second incompatible color model into the application.
#pragma once

#include "hola/core/types.h"
#include "hola/colorscience/grading.h"
#include "hola/colorscience/lut.h"
#include "hola/colorscience/tonemap.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace hola {

struct ColorRGB {
    f64 r = 0.0;
    f64 g = 0.0;
    f64 b = 0.0;

    ColorRGB operator+(const ColorRGB& other) const;
    ColorRGB operator-(const ColorRGB& other) const;
    ColorRGB operator*(f64 scalar) const;
    ColorRGB clamp01() const;
};

struct ColorRGBA {
    f64 r = 0.0;
    f64 g = 0.0;
    f64 b = 0.0;
    f64 a = 1.0;

    ColorRGB rgb() const { return {r, g, b}; }
};

struct ColorHSL {
    f64 h = 0.0;
    f64 s = 0.0;
    f64 l = 0.0;
};

struct ColorHSV {
    f64 h = 0.0;
    f64 s = 0.0;
    f64 v = 0.0;
};

struct ColorXYZ {
    f64 x = 0.0;
    f64 y = 0.0;
    f64 z = 0.0;
};

struct ColorLab {
    f64 L = 0.0;
    f64 a = 0.0;
    f64 b = 0.0;
};

struct Mat3x3 {
    std::array<f64, 9> m = {1.0, 0.0, 0.0,
                            0.0, 1.0, 0.0,
                            0.0, 0.0, 1.0};

    ColorRGB transform(const ColorRGB& color) const;
    Mat3x3 operator*(const Mat3x3& other) const;
    static Mat3x3 identity();

    f64& at(i32 row, i32 col) { return m[static_cast<size_t>(row) * 3 + col]; }
    f64 at(i32 row, i32 col) const { return m[static_cast<size_t>(row) * 3 + col]; }
};

class ColorSpaceConverter {
public:
    ColorSpaceConverter() = default;

    ColorRGB convert(const ColorRGB& color, ColorSpace from, ColorSpace to) const;

    static f64 apply_eotf(f64 value, TransferFunction tf);
    static f64 apply_inverse_eotf(f64 value, TransferFunction tf);
    static ColorRGB linearize(const ColorRGB& color, TransferFunction tf);
    static ColorRGB delinearize(const ColorRGB& color, TransferFunction tf);

    static ColorHSL rgb_to_hsl(const ColorRGB& color);
    static ColorRGB hsl_to_rgb(const ColorHSL& color);
    static ColorHSV rgb_to_hsv(const ColorRGB& color);
    static ColorRGB hsv_to_rgb(const ColorHSV& color);
    static ColorXYZ rgb_to_xyz(const ColorRGB& color, ColorSpace cs);
    static ColorRGB xyz_to_rgb(const ColorXYZ& color, ColorSpace cs);
    static ColorLab xyz_to_lab(const ColorXYZ& color);
    static ColorXYZ lab_to_xyz(const ColorLab& color);

private:
    static ColorSpace gamut_space(ColorSpace cs);
    static TransferFunction transfer_for_space(ColorSpace cs);
};

class LUT1D {
public:
    LUT1D() = default;
    explicit LUT1D(i32 size);

    static LUT1D from_function(i32 size, std::function<f64(f64)> fn);

    f64 apply(f64 input) const;
    ColorRGB apply(const ColorRGB& color) const;

    bool load_cube(const std::string& path);
    bool save_cube(const std::string& path) const;

    i32 size() const;
    f64 min_input() const { return min_input_; }
    f64 max_input() const { return max_input_; }

private:
    std::shared_ptr<color::Lut1D> impl_;
    f64 min_input_ = 0.0;
    f64 max_input_ = 1.0;
};

class LUT3D {
public:
    LUT3D() = default;
    explicit LUT3D(i32 size);

    ColorRGB apply(const ColorRGB& color) const;
    ColorRGB apply_tetrahedral(const ColorRGB& color) const;

    bool load_cube(const std::string& path);
    bool save_cube(const std::string& path) const;

    i32 size() const;
    f64 min_input() const { return min_input_; }
    f64 max_input() const { return max_input_; }

private:
    std::shared_ptr<color::Lut3D> impl_;
    f64 min_input_ = 0.0;
    f64 max_input_ = 1.0;
};

struct CDL {
    ColorRGB slope = {1.0, 1.0, 1.0};
    ColorRGB offset = {0.0, 0.0, 0.0};
    ColorRGB power = {1.0, 1.0, 1.0};
    f64 saturation = 1.0;

    ColorRGB apply(const ColorRGB& color) const;
    ColorRGB apply_inverse(const ColorRGB& color) const;
    ColorRGB apply_saturation(const ColorRGB& color) const;
    ColorRGB process(const ColorRGB& color) const;
};

struct ColorGrade {
    ColorRGB lift = {0.0, 0.0, 0.0};
    ColorRGB gamma = {1.0, 1.0, 1.0};
    ColorRGB gain = {1.0, 1.0, 1.0};

    ColorRGB apply(const ColorRGB& color) const;
};

enum class ColorNodeType : i32 {
    ColorSpaceConvert = 0,
    LUT1DApply = 1,
    LUT3DApply = 2,
    CDLApply = 3,
    GradeApply = 4,
    GammaAdjust = 5,
    ExposureAdjust = 6,
    ContrastAdjust = 7,
    WhiteBalance = 8,
    ChannelMixer = 9,
    ToneMap = 10,
    Custom = 11,
};

class ColorNode {
public:
    virtual ~ColorNode() = default;

    virtual ColorNodeType type() const = 0;
    virtual std::string name() const = 0;
    virtual ColorRGB process(const ColorRGB& input) const = 0;

    bool enabled = true;
    f64 mix = 1.0;

    ColorRGB apply(const ColorRGB& input) const;
};

using ColorNodePtr = std::shared_ptr<ColorNode>;

class CSConvertNode : public ColorNode {
public:
    ColorSpace from_space = ColorSpace::sRGB;
    ColorSpace to_space = ColorSpace::Linear;

    ColorNodeType type() const override { return ColorNodeType::ColorSpaceConvert; }
    std::string name() const override { return "ColorSpace Convert"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class CDLNode : public ColorNode {
public:
    CDL cdl;

    ColorNodeType type() const override { return ColorNodeType::CDLApply; }
    std::string name() const override { return "CDL"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class GradeNode : public ColorNode {
public:
    ColorGrade grade;

    ColorNodeType type() const override { return ColorNodeType::GradeApply; }
    std::string name() const override { return "Grade"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class LUT1DNode : public ColorNode {
public:
    std::shared_ptr<LUT1D> lut;

    ColorNodeType type() const override { return ColorNodeType::LUT1DApply; }
    std::string name() const override { return "LUT 1D"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class LUT3DNode : public ColorNode {
public:
    std::shared_ptr<LUT3D> lut;
    bool use_tetrahedral = true;

    ColorNodeType type() const override { return ColorNodeType::LUT3DApply; }
    std::string name() const override { return "LUT 3D"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class GammaNode : public ColorNode {
public:
    ColorRGB gamma = {1.0, 1.0, 1.0};
    bool clamp_output = false;

    ColorNodeType type() const override { return ColorNodeType::GammaAdjust; }
    std::string name() const override { return "Gamma"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class ExposureNode : public ColorNode {
public:
    f64 exposure_ev = 0.0;

    ColorNodeType type() const override { return ColorNodeType::ExposureAdjust; }
    std::string name() const override { return "Exposure"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class ContrastNode : public ColorNode {
public:
    f64 contrast = 1.0;
    f64 pivot = 0.18;

    ColorNodeType type() const override { return ColorNodeType::ContrastAdjust; }
    std::string name() const override { return "Contrast"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class ChannelMixerNode : public ColorNode {
public:
    Mat3x3 matrix = Mat3x3::identity();
    ColorRGB offset = {0.0, 0.0, 0.0};
    bool clamp_output = false;

    ColorNodeType type() const override { return ColorNodeType::ChannelMixer; }
    std::string name() const override { return "Channel Mixer"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class WhiteBalanceNode : public ColorNode {
public:
    f64 temperature = 6500.0;
    f64 tint = 0.0;

    ColorNodeType type() const override { return ColorNodeType::WhiteBalance; }
    std::string name() const override { return "White Balance"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class ToneMapNode : public ColorNode {
public:
    color::ToneMapParams params;

    ColorNodeType type() const override { return ColorNodeType::ToneMap; }
    std::string name() const override { return "Tone Map"; }
    ColorRGB process(const ColorRGB& input) const override;
};

class CustomNode : public ColorNode {
public:
    using Processor = std::function<ColorRGB(const ColorRGB&)>;

    Processor processor;
    std::string display_name = "Custom";

    ColorNodeType type() const override { return ColorNodeType::Custom; }
    std::string name() const override {
        return display_name.empty() ? std::string("Custom") : display_name;
    }
    ColorRGB process(const ColorRGB& input) const override;
};

class ColorPipeline {
public:
    ColorPipeline() = default;

    void append(ColorNodePtr node);
    void insert(i32 index, ColorNodePtr node);
    void remove(i32 index);
    void clear();

    ColorRGB process(const ColorRGB& input) const;
    void process_buffer(const f64* input, f64* output, i32 pixel_count) const;
    ColorRGB process_in_space(const ColorRGB& input,
                              ColorSpace input_space,
                              ColorSpace working_space,
                              ColorSpace output_space) const;

    i32 node_count() const { return static_cast<i32>(nodes_.size()); }
    const ColorNodePtr& node(i32 index) const { return nodes_[static_cast<size_t>(index)]; }

    std::string describe() const;

private:
    std::vector<ColorNodePtr> nodes_;
};

struct ColorPipelinePresets {
    static ColorPipeline aces_srgb();
    static ColorPipeline broadcast_rec709();
    static ColorPipeline hdr_pq();
    static ColorPipeline film_emulation(std::shared_ptr<LUT3D> film_lut);
};

} // namespace hola
