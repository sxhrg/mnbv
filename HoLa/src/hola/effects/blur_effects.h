// hola/effects/blur_effects.h - 模糊效果节点
// GaussianBlur, BoxBlur, DirectionalBlur, RadialBlur, BilateralBlur
#pragma once

#include "../node/node.h"

// [INTEGRATION] New algorithm library headers for future delegation
#include "hola/img/filter.h"   // gaussian_blur, box_blur, motion_blur, median_filter

namespace hola {

// TODO [INTEGRATION]: GaussianBlurNode::value() should delegate to hola::img::gaussian_blur()
// from hola/img/filter.h instead of using its own separable convolution implementation.
// ---- 高斯模糊 (独立 X/Y sigma) ----
class GaussianBlurNode : public Node {
public:
    GaussianBlurNode();
    std::string id()       const override { return "hola.effect.gaussian_blur"; }
    std::string name()     const override { return "Gaussian Blur"; }
    std::string category() const override { return "Effect/Blur"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: BoxBlurNode::value() should delegate to hola::img::box_blur()
// from hola/img/filter.h instead of using its own sliding-window implementation.
// ---- 方框模糊 (滑动窗口, 多次迭代) ----
class BoxBlurNode : public Node {
public:
    BoxBlurNode();
    std::string id()       const override { return "hola.effect.box_blur"; }
    std::string name()     const override { return "Box Blur"; }
    std::string category() const override { return "Effect/Blur"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: DirectionalBlurNode::value() should delegate to hola::img::motion_blur()
// from hola/img/filter.h instead of using its own directional sampling implementation.
// ---- 方向模糊 (运动模糊) ----
class DirectionalBlurNode : public Node {
public:
    DirectionalBlurNode();
    std::string id()       const override { return "hola.effect.directional_blur"; }
    std::string name()     const override { return "Directional Blur"; }
    std::string category() const override { return "Effect/Blur"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: RadialBlurNode::value() currently has no direct counterpart in
// hola/img/filter.h. Consider adding hola::img::radial_blur() to the new library,
// then delegate this implementation.
// ---- 径向模糊 (缩放模糊) ----
class RadialBlurNode : public Node {
public:
    RadialBlurNode();
    std::string id()       const override { return "hola.effect.radial_blur"; }
    std::string name()     const override { return "Radial Blur"; }
    std::string category() const override { return "Effect/Blur"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// TODO [INTEGRATION]: BilateralBlurNode::value() currently has no direct counterpart in
// hola/img/filter.h. Consider adding hola::img::bilateral_filter() to the new library,
// then delegate this implementation.
// ---- 双边模糊 (保边模糊) ----
class BilateralBlurNode : public Node {
public:
    BilateralBlurNode();
    std::string id()       const override { return "hola.effect.bilateral_blur"; }
    std::string name()     const override { return "Bilateral Blur"; }
    std::string category() const override { return "Effect/Blur"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
