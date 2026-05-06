// hola/effects/keying_effects.h - 抠像/遮罩效果节点
// ChromaKey, LumaKey, DifferenceKey, SpillSuppression
#pragma once

#include "../node/node.h"

namespace hola {

// ---- 色度抠像 (绿幕/蓝幕) ----
class ChromaKeyNode : public Node {
public:
    ChromaKeyNode();
    std::string id()       const override { return "hola.effect.chroma_key"; }
    std::string name()     const override { return "Chroma Key"; }
    std::string category() const override { return "Effect/Keying"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 亮度抠像 ----
class LumaKeyNode : public Node {
public:
    LumaKeyNode();
    std::string id()       const override { return "hola.effect.luma_key"; }
    std::string name()     const override { return "Luma Key"; }
    std::string category() const override { return "Effect/Keying"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 差值抠像 ----
class DifferenceKeyNode : public Node {
public:
    DifferenceKeyNode();
    std::string id()       const override { return "hola.effect.difference_key"; }
    std::string name()     const override { return "Difference Key"; }
    std::string category() const override { return "Effect/Keying"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 溢色抑制 ----
class SpillSuppressionNode : public Node {
public:
    SpillSuppressionNode();
    std::string id()       const override { return "hola.effect.spill_suppression"; }
    std::string name()     const override { return "Spill Suppression"; }
    std::string category() const override { return "Effect/Keying"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
