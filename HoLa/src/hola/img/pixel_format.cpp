// hola/img/pixel_format.cpp - 像素格式工具集实现
#include "hola/img/pixel_format.h"

#include <array>
#include <cassert>
#include <cstring>

namespace hola::img {

namespace {

struct FormatEntry {
    PixelFormat format;
    const char* name;
    i32 channels;
    i32 bits_per_channel;
    i32 bits_per_pixel;
    bool is_float;
    bool has_alpha;
    bool is_planar;
    bool is_yuv;
};

// 顺序必须与 PixelFormat 枚举一致 (None 单独处理)
static constexpr FormatEntry s_entries[] = {
    // RGBA8
    {PixelFormat::RGBA8,      "RGBA8",      4, 8,  32,  false, true,  false, false},
    // BGRA8
    {PixelFormat::BGRA8,      "BGRA8",      4, 8,  32,  false, true,  false, false},
    // RGB8
    {PixelFormat::RGB8,       "RGB8",       3, 8,  24,  false, false, false, false},
    // YUV420P
    {PixelFormat::YUV420P,    "YUV420P",    3, 8,  12,  false, false, true,  true},
    // YUV422P
    {PixelFormat::YUV422P,    "YUV422P",    3, 8,  16,  false, false, true,  true},
    // YUV444P
    {PixelFormat::YUV444P,    "YUV444P",    3, 8,  24,  false, false, true,  true},
    // NV12
    {PixelFormat::NV12,       "NV12",       3, 8,  12,  false, false, true,  true},
    // YUV420P10
    {PixelFormat::YUV420P10,  "YUV420P10",  3, 10, 24,  false, false, true,  true},
    // YUV422P10
    {PixelFormat::YUV422P10,  "YUV422P10",  3, 10, 32,  false, false, true,  true},
    // YUV444P10
    {PixelFormat::YUV444P10,  "YUV444P10",  3, 10, 48,  false, false, true,  true},
    // RGBA16F
    {PixelFormat::RGBA16F,    "RGBA16F",    4, 16, 64,  true,  true,  false, false},
    // RGB16F
    {PixelFormat::RGB16F,     "RGB16F",     3, 16, 48,  true,  false, false, false},
    // RGBA32F
    {PixelFormat::RGBA32F,    "RGBA32F",    4, 32, 128, true,  true,  false, false},
    // RGB32F
    {PixelFormat::RGB32F,     "RGB32F",     3, 32, 96,  true,  false, false, false},
    // R32F
    {PixelFormat::R32F,       "R32F",       1, 32, 32,  true,  false, false, false},
    // Alpha8
    {PixelFormat::Alpha8,     "Alpha8",     1, 8,  8,   false, true,  false, false},
    // Alpha16F
    {PixelFormat::Alpha16F,   "Alpha16F",   1, 16, 16,  true,  true,  false, false},
};

static constexpr i32 kEntryCount = static_cast<i32>(sizeof(s_entries) / sizeof(s_entries[0]));

static const PixelFormatInfo s_none_info = {
    PixelFormat::None, "None", 0, 0, 0, false, false, false, false
};

const PixelFormatInfo& lookup(i32 idx) {
    // 懒初始化静态表
    static PixelFormatInfo s_infos[kEntryCount] = {};
    static bool s_init = false;
    if (!s_init) {
        for (i32 i = 0; i < kEntryCount; ++i) {
            auto& e = s_entries[i];
            s_infos[i] = {e.format, e.name, e.channels, e.bits_per_channel,
                          e.bits_per_pixel, e.is_float, e.has_alpha, e.is_planar, e.is_yuv};
        }
        s_init = true;
    }
    assert(idx >= 0 && idx < kEntryCount);
    return s_infos[idx];
}

} // anonymous namespace

const PixelFormatInfo& pixel_format_info(PixelFormat fmt) {
    if (fmt == PixelFormat::None) return s_none_info;
    i32 idx = static_cast<i32>(fmt);
    if (idx < 0 || idx >= kEntryCount) return s_none_info;
    return lookup(idx);
}

PixelFormat pixel_format_from_name(std::string_view name) {
    for (i32 i = 0; i < kEntryCount; ++i) {
        if (name == s_entries[i].name) return s_entries[i].format;
    }
    return PixelFormat::None;
}

i32 bytes_per_pixel(PixelFormat fmt) {
    const auto& info = pixel_format_info(fmt);
    return info.bits_per_pixel / 8;
}

bool can_convert(PixelFormat from, PixelFormat to) {
    if (from == PixelFormat::None || to == PixelFormat::None) return false;
    if (from == to) return true;

    const auto& fi = pixel_format_info(from);
    const auto& ti = pixel_format_info(to);

    // 平面YUV之间可互转
    if (fi.is_yuv && ti.is_yuv) return true;

    // 非平面RGB/RGBA族之间可互转
    if (!fi.is_planar && !ti.is_planar && !fi.is_yuv && !ti.is_yuv) return true;

    // RGB/RGBA <-> YUV
    if ((!fi.is_yuv && ti.is_yuv) || (fi.is_yuv && !ti.is_yuv)) return true;

    return false;
}

// ---- ImageDesc ----

i32 ImageDesc::computed_stride() const {
    if (stride > 0) return stride;
    return bytes_per_pixel(format) * width;
}

i64 ImageDesc::total_bytes() const {
    return static_cast<i64>(computed_stride()) * height;
}

bool ImageDesc::is_valid() const {
    return width > 0 && height > 0 && format != PixelFormat::None && computed_stride() > 0;
}

} // namespace hola::img
