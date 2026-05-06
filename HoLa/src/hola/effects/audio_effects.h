// hola/effects/audio_effects.h - 音频处理效果节点
// Gain, Pan, ParametricEQ, Compressor, Reverb, Delay, Limiter
// 所有 DSP 算法纯 C++ 自研实现，无外部音频库依赖
#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: dsp/
//   Target direction: Direction 06 - Audio
// Dependencies on this file should gradually shift to the new location.

#include "../node/node.h"

namespace hola {

// ---- 增益 (dB) ----
class GainNode : public Node {
public:
    GainNode();
    std::string id()       const override { return "hola.effect.audio_gain"; }
    std::string name()     const override { return "Gain"; }
    std::string category() const override { return "Effect/Audio"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 声像 (等功率声像法) ----
class PanNode : public Node {
public:
    PanNode();
    std::string id()       const override { return "hola.effect.audio_pan"; }
    std::string name()     const override { return "Pan"; }
    std::string category() const override { return "Effect/Audio"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 参数均衡器 (Biquad 滤波器) ----
class ParametricEQNode : public Node {
public:
    ParametricEQNode();
    std::string id()       const override { return "hola.effect.parametric_eq"; }
    std::string name()     const override { return "Parametric EQ"; }
    std::string category() const override { return "Effect/Audio"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 压缩器 (包络跟踪 + 增益衰减) ----
class CompressorNode : public Node {
public:
    CompressorNode();
    std::string id()       const override { return "hola.effect.compressor"; }
    std::string name()     const override { return "Compressor"; }
    std::string category() const override { return "Effect/Audio"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 混响 (Schroeder 混响: 4 梳状滤波器 + 2 全通滤波器) ----
class ReverbNode : public Node {
public:
    ReverbNode();
    std::string id()       const override { return "hola.effect.reverb"; }
    std::string name()     const override { return "Reverb"; }
    std::string category() const override { return "Effect/Audio"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 延迟 (循环缓冲延迟线) ----
class DelayNode : public Node {
public:
    DelayNode();
    std::string id()       const override { return "hola.effect.audio_delay"; }
    std::string name()     const override { return "Delay"; }
    std::string category() const override { return "Effect/Audio"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

// ---- 限幅器 (砖墙限幅) ----
class LimiterNode : public Node {
public:
    LimiterNode();
    std::string id()       const override { return "hola.effect.limiter"; }
    std::string name()     const override { return "Limiter"; }
    std::string category() const override { return "Effect/Audio"; }
    NodePtr     copy()     const override;
    void value(const NodeValueTable& input_values, const NodeGlobals& globals,
               NodeValueTable& output) const override;
};

} // namespace hola
