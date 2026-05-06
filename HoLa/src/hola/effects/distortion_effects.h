// hola/effects/distortion_effects.h - 畸变效果节点
// LensDistortion, Spherize, Twirl, Wave, DisplacementMap
#pragma once

#include "../node/node.h"

namespace hola {

// ---- 镜头畸变 (Brown-Conrady 径向畸变模型) ----
class LensDistortionNode : public Node {
public:
    LensDistortionNode();
    std::string id()       const override { return "hola.effect.lens_distortion"; }
    std::string name()     const override { return "Lens Distortion"; }
    std::string category() const override { return "Effect/Distortion"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 球面化 (球面投影畸变) ----
class SpherizeNode : public Node {
public:
    SpherizeNode();
    std::string id()       const override { return "hola.effect.spherize"; }
    std::string name()     const override { return "Spherize"; }
    std::string category() const override { return "Effect/Distortion"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 旋转扭曲 (中心旋转, 距离衰减) ----
class TwirlNode : public Node {
public:
    TwirlNode();
    std::string id()       const override { return "hola.effect.twirl"; }
    std::string name()     const override { return "Twirl"; }
    std::string category() const override { return "Effect/Distortion"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 波浪 (正弦位移) ----
class WaveNode : public Node {
public:
    WaveNode();
    std::string id()       const override { return "hola.effect.wave"; }
    std::string name()     const override { return "Wave"; }
    std::string category() const override { return "Effect/Distortion"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 置换贴图 (红/绿通道驱动 X/Y 位移) ----
class DisplacementMapNode : public Node {
public:
    DisplacementMapNode();
    std::string id()       const override { return "hola.effect.displacement"; }
    std::string name()     const override { return "Displacement Map"; }
    std::string category() const override { return "Effect/Distortion"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
