// hola/effects/transform_effects.h - 变换效果节点
// Transform, Crop, Flip, CornerPin, Tile
#pragma once

#include "../node/node.h"

namespace hola {

// ---- 2D 仿射变换 (平移/缩放/旋转/锚点) ----
class TransformNode : public Node {
public:
    TransformNode();
    std::string id()       const override { return "hola.effect.transform"; }
    std::string name()     const override { return "Transform"; }
    std::string category() const override { return "Effect/Transform"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 裁剪 (归一化边距 + 可选羽化) ----
class CropNode : public Node {
public:
    CropNode();
    std::string id()       const override { return "hola.effect.crop"; }
    std::string name()     const override { return "Crop"; }
    std::string category() const override { return "Effect/Transform"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 翻转 (水平/垂直镜像) ----
class FlipNode : public Node {
public:
    FlipNode();
    std::string id()       const override { return "hola.effect.flip"; }
    std::string name()     const override { return "Flip"; }
    std::string category() const override { return "Effect/Transform"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 四角钉 (透视变换, 单应性矩阵) ----
class CornerPinNode : public Node {
public:
    CornerPinNode();
    std::string id()       const override { return "hola.effect.corner_pin"; }
    std::string name()     const override { return "Corner Pin"; }
    std::string category() const override { return "Effect/Transform"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 平铺 (重复/镜像) ----
class TileNode : public Node {
public:
    TileNode();
    std::string id()       const override { return "hola.effect.tile"; }
    std::string name()     const override { return "Tile"; }
    std::string category() const override { return "Effect/Transform"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
