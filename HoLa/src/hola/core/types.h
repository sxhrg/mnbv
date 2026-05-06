// hola/core/types.h - 基础类型定义
// 零外部依赖，所有模块共享的基础类型
#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <cassert>

namespace hola {

// ---- 基础整型别名 ----
using i8  = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;
using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using f32 = float;
using f64 = double;

// ---- 像素格式 (借鉴 FFmpeg AVPixelFormat 设计) ----
enum class PixelFormat : i32 {
    None = -1,
    // 8-bit
    RGBA8,
    BGRA8,
    RGB8,
    YUV420P,
    YUV422P,
    YUV444P,
    NV12,
    // 10-bit
    YUV420P10,
    YUV422P10,
    YUV444P10,
    // 16-bit float
    RGBA16F,
    RGB16F,
    // 32-bit float
    RGBA32F,
    RGB32F,
    R32F,
    // 特殊
    Alpha8,
    Alpha16F,
    Count
};

// ---- 采样格式 ----
enum class SampleFormat : i32 {
    None = -1,
    U8,          // unsigned 8-bit
    S16,         // signed 16-bit
    S32,         // signed 32-bit
    F32,         // float 32-bit
    F64,         // float 64-bit
    // 平面格式
    U8P,
    S16P,
    S32P,
    F32P,
    F64P,
    Count
};

// ---- 色彩空间 ----
enum class ColorSpace : i32 {
    None = -1,
    Linear,
    sRGB,
    Rec709,
    Rec2020,
    ACEScg,
    ACES2065_1,
    DCI_P3,
    Log_C,       // ARRI LogC
    S_Log3,      // Sony S-Log3
    V_Log,       // Panasonic V-Log
    Custom,
    Count
};

// ---- 色彩传递函数 ----
enum class TransferFunction : i32 {
    None = -1,
    Linear,
    sRGB,
    Gamma22,
    Gamma26,
    PQ,          // HDR PQ (ST 2084)
    HLG,         // HDR HLG
    Log,
    Count
};

// ---- 视频参数 ----
struct VideoParams {
    i32 width = 0;
    i32 height = 0;
    PixelFormat format = PixelFormat::None;
    ColorSpace color_space = ColorSpace::None;
    TransferFunction transfer = TransferFunction::None;
    i32 bit_depth = 8;

    bool is_valid() const { return width > 0 && height > 0 && format != PixelFormat::None; }
    i64 frame_size_bytes() const;
};

// ---- 音频参数 ----
struct AudioParams {
    i32 sample_rate = 48000;
    i32 channels = 2;
    SampleFormat format = SampleFormat::F32P;

    bool is_valid() const { return sample_rate > 0 && channels > 0 && format != SampleFormat::None; }
    i32 bytes_per_sample() const;
};

// ---- GPU 后端类型 ----
enum class GpuBackend : i32 {
    None = 0,
    Vulkan,
    D3D12,
    Metal,
};

// ---- 前向声明 ----
class Buffer;
class BufferPool;
class Node;
class NodeGraph;
class RenderTicket;

using BufferPtr     = std::shared_ptr<Buffer>;
using NodePtr       = std::shared_ptr<Node>;
using TicketPtr     = std::shared_ptr<RenderTicket>;

} // namespace hola
