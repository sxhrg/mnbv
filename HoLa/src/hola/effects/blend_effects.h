// hola/effects/blend_effects.h - Blend/compositing effect nodes
// BlendNode (16 blend modes), OpacityNode
#pragma once

#include "../node/node.h"

namespace hola {

// ---- Blend/Compositing (16 modes) ----
class BlendNode : public Node {
public:
    BlendNode();
    std::string id()       const override { return "hola.effect.blend"; }
    std::string name()     const override { return "Blend"; }
    std::string category() const override { return "Effect/Blend"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- Opacity ----
class OpacityNode : public Node {
public:
    OpacityNode();
    std::string id()       const override { return "hola.effect.opacity"; }
    std::string name()     const override { return "Opacity"; }
    std::string category() const override { return "Effect/Blend"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
