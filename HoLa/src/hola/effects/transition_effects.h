// hola/effects/transition_effects.h - Video transition effect nodes
// CrossDissolve, Wipe, Slide, Zoom, Iris
#pragma once

#include "../node/node.h"

namespace hola {

// ---- Cross Dissolve (linear crossfade A -> B) ----
class CrossDissolveNode : public Node {
public:
    CrossDissolveNode();
    std::string id()       const override { return "hola.effect.cross_dissolve"; }
    std::string name()     const override { return "Cross Dissolve"; }
    std::string category() const override { return "Effect/Transition"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- Wipe (hard/soft edge wipe in 4 directions) ----
class WipeNode : public Node {
public:
    WipeNode();
    std::string id()       const override { return "hola.effect.wipe"; }
    std::string name()     const override { return "Wipe"; }
    std::string category() const override { return "Effect/Transition"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- Slide (A slides out, B slides in from opposite side) ----
class SlideNode : public Node {
public:
    SlideNode();
    std::string id()       const override { return "hola.effect.slide"; }
    std::string name()     const override { return "Slide"; }
    std::string category() const override { return "Effect/Transition"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- Zoom (A zooms in + fades out, B zooms from enlarged to normal + fades in) ----
class ZoomNode : public Node {
public:
    ZoomNode();
    std::string id()       const override { return "hola.effect.zoom"; }
    std::string name()     const override { return "Zoom"; }
    std::string category() const override { return "Effect/Transition"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- Iris (expanding shape reveals B underneath A) ----
class IrisNode : public Node {
public:
    IrisNode();
    std::string id()       const override { return "hola.effect.iris"; }
    std::string name()     const override { return "Iris"; }
    std::string category() const override { return "Effect/Transition"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
