// hola/effects/generate_effects.h - 生成器效果节点
// SolidColor, Gradient, Checkerboard, ColorBars, Noise
#pragma once

#include "../node/node.h"

namespace hola {

// ---- 纯色生成器 ----
class SolidColorNode : public Node {
public:
    SolidColorNode();
    std::string id()       const override { return "hola.generate.solid_color"; }
    std::string name()     const override { return "Solid Color"; }
    std::string category() const override { return "Generate"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 渐变生成器 ----
class GradientNode : public Node {
public:
    GradientNode();
    std::string id()       const override { return "hola.generate.gradient"; }
    std::string name()     const override { return "Gradient"; }
    std::string category() const override { return "Generate"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 棋盘格生成器 ----
class CheckerboardNode : public Node {
public:
    CheckerboardNode();
    std::string id()       const override { return "hola.generate.checkerboard"; }
    std::string name()     const override { return "Checkerboard"; }
    std::string category() const override { return "Generate"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- SMPTE 色条生成器 ----
class ColorBarsNode : public Node {
public:
    ColorBarsNode();
    std::string id()       const override { return "hola.generate.color_bars"; }
    std::string name()     const override { return "Color Bars"; }
    std::string category() const override { return "Generate"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- Perlin 噪声生成器 ----
class NoiseNode : public Node {
public:
    NoiseNode();
    std::string id()       const override { return "hola.generate.noise"; }
    std::string name()     const override { return "Noise"; }
    std::string category() const override { return "Generate"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
