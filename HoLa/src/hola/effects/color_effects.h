// hola/effects/color_effects.h - 色彩校正效果节点
// BrightnessContrast, Levels, Curves, HueSaturation, ColorBalance,
// Exposure, WhiteBalance, ChannelMixer, LUT
#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: colorscience/
//   Target direction: Direction 08 - Color
// Dependencies on this file should gradually shift to the new location.

#include "../node/node.h"

// [INTEGRATION] New algorithm library headers for future delegation
#include "hola/img/adjust.h"             // adjust_brightness_contrast, adjust_levels, apply_curves, adjust_hsl, adjust_exposure, channel_mix
#include "hola/colorscience/grading.h"   // apply_cdl, apply_lift_gamma_gain, apply_color_balance, apply_white_balance
#include "hola/colorscience/convert.h"   // rgb_to_hsl, rgb_to_hsv, luminance_709
#include "hola/colorscience/lut.h"       // Lut1D, Lut3D

namespace hola {

// TODO [INTEGRATION]: BrightnessContrastNode::value() should delegate to
// hola::img::adjust_brightness_contrast() from hola/img/adjust.h.
// ---- 亮度/对比度 ----
class BrightnessContrastNode : public Node {
public:
    BrightnessContrastNode();
    std::string id()       const override { return "hola.effect.brightness_contrast"; }
    std::string name()     const override { return "Brightness/Contrast"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
    std::string shader_code() const override;
};

// TODO [INTEGRATION]: LevelsNode::value() should delegate to
// hola::img::adjust_levels() from hola/img/adjust.h.
// ---- 色阶 (Levels) ----
class LevelsNode : public Node {
public:
    LevelsNode();
    std::string id()       const override { return "hola.effect.levels"; }
    std::string name()     const override { return "Levels"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: CurvesNode::value() should delegate to
// hola::img::apply_curves() from hola/img/adjust.h.
// ---- RGB 曲线 ----
class CurvesNode : public Node {
public:
    CurvesNode();
    std::string id()       const override { return "hola.effect.curves"; }
    std::string name()     const override { return "Curves"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: HueSaturationNode::value() should delegate to
// hola::img::adjust_hsl() from hola/img/adjust.h.
// ---- 色相/饱和度/明度 ----
class HueSaturationNode : public Node {
public:
    HueSaturationNode();
    std::string id()       const override { return "hola.effect.hue_saturation"; }
    std::string name()     const override { return "Hue/Saturation"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: ColorBalanceNode::value() should delegate to
// hola::color::apply_lift_gamma_gain() from hola/colorscience/grading.h.
// ---- Lift/Gamma/Gain 三向色彩校正 ----
class ColorBalanceNode : public Node {
public:
    ColorBalanceNode();
    std::string id()       const override { return "hola.effect.color_balance"; }
    std::string name()     const override { return "Color Balance"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: ExposureNode::value() should delegate to
// hola::img::adjust_exposure() from hola/img/adjust.h.
// ---- 曝光 ----
class ExposureNode : public Node {
public:
    ExposureNode();
    std::string id()       const override { return "hola.effect.exposure"; }
    std::string name()     const override { return "Exposure"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: WhiteBalanceNode::value() should delegate to
// hola::color::apply_white_balance() from hola/colorscience/grading.h,
// or hola::img::adjust_temperature() from hola/img/adjust.h.
// ---- 白平衡 ----
class WhiteBalanceNode : public Node {
public:
    WhiteBalanceNode();
    std::string id()       const override { return "hola.effect.white_balance"; }
    std::string name()     const override { return "White Balance"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: ChannelMixerNode::value() should delegate to
// hola::img::channel_mix() from hola/img/adjust.h.
// ---- 通道混合器 ----
class ChannelMixerNode : public Node {
public:
    ChannelMixerNode();
    std::string id()       const override { return "hola.effect.channel_mixer"; }
    std::string name()     const override { return "Channel Mixer"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: LUTNode::value() should delegate to
// hola::color::Lut1D and hola::color::Lut3D from hola/colorscience/lut.h.
// ---- LUT 应用 ----
class LUTNode : public Node {
public:
    LUTNode();
    std::string id()       const override { return "hola.effect.lut"; }
    std::string name()     const override { return "LUT"; }
    std::string category() const override { return "Effect/Color"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
