#include "hola/img/convert.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <cstring>

namespace hola::img {

// Half-float conversion helpers
static u16 float_to_half(f32 v) {
    u32 f;
    std::memcpy(&f, &v, 4);
    u32 sign = (f >> 16) & 0x8000;
    i32 exp = ((f >> 23) & 0xFF) - 127 + 15;
    u32 mant = (f >> 13) & 0x03FF;
    if (exp <= 0) return static_cast<u16>(sign);
    if (exp >= 31) return static_cast<u16>(sign | 0x7C00);
    return static_cast<u16>(sign | (exp << 10) | mant);
}

static f32 half_to_float(u16 h) {
    u32 sign = (h & 0x8000) << 16;
    u32 exp = (h >> 10) & 0x1F;
    u32 mant = h & 0x03FF;
    if (exp == 0) {
        if (mant == 0) { f32 r; u32 z = sign; std::memcpy(&r, &z, 4); return r; }
        // Denormalized
        while (!(mant & 0x0400)) { mant <<= 1; exp--; }
        exp++; mant &= ~0x0400u;
    } else if (exp == 31) {
        u32 bits = sign | 0x7F800000 | (mant << 13);
        f32 r; std::memcpy(&r, &bits, 4); return r;
    }
    u32 bits = sign | ((exp + 127 - 15) << 23) | (mant << 13);
    f32 r; std::memcpy(&r, &bits, 4); return r;
}

void unpack_pixel(const u8* src, PixelFormat fmt, f32& r, f32& g, f32& b, f32& a) {
    r = g = b = 0.0f;
    a = 1.0f;

    switch (fmt) {
    case PixelFormat::RGBA8:
        r = src[0] / 255.0f;
        g = src[1] / 255.0f;
        b = src[2] / 255.0f;
        a = src[3] / 255.0f;
        break;
    case PixelFormat::BGRA8:
        b = src[0] / 255.0f;
        g = src[1] / 255.0f;
        r = src[2] / 255.0f;
        a = src[3] / 255.0f;
        break;
    case PixelFormat::RGB8:
        r = src[0] / 255.0f;
        g = src[1] / 255.0f;
        b = src[2] / 255.0f;
        break;
    case PixelFormat::RGBA16F: {
        const u16* p = reinterpret_cast<const u16*>(src);
        r = half_to_float(p[0]);
        g = half_to_float(p[1]);
        b = half_to_float(p[2]);
        a = half_to_float(p[3]);
        break;
    }
    case PixelFormat::RGB16F: {
        const u16* p = reinterpret_cast<const u16*>(src);
        r = half_to_float(p[0]);
        g = half_to_float(p[1]);
        b = half_to_float(p[2]);
        break;
    }
    case PixelFormat::RGBA32F: {
        const f32* p = reinterpret_cast<const f32*>(src);
        r = p[0]; g = p[1]; b = p[2]; a = p[3];
        break;
    }
    case PixelFormat::RGB32F: {
        const f32* p = reinterpret_cast<const f32*>(src);
        r = p[0]; g = p[1]; b = p[2];
        break;
    }
    case PixelFormat::R32F: {
        const f32* p = reinterpret_cast<const f32*>(src);
        r = g = b = p[0];
        break;
    }
    case PixelFormat::Alpha8:
        a = src[0] / 255.0f;
        break;
    case PixelFormat::Alpha16F: {
        const u16* p = reinterpret_cast<const u16*>(src);
        a = half_to_float(p[0]);
        break;
    }
    default:
        break;
    }
}

void pack_pixel(f32 r, f32 g, f32 b, f32 a, PixelFormat fmt, u8* out) {
    auto to_u8 = [](f32 v) -> u8 {
        return static_cast<u8>(algo::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f));
    };

    switch (fmt) {
    case PixelFormat::RGBA8:
        out[0] = to_u8(r); out[1] = to_u8(g); out[2] = to_u8(b); out[3] = to_u8(a);
        break;
    case PixelFormat::BGRA8:
        out[0] = to_u8(b); out[1] = to_u8(g); out[2] = to_u8(r); out[3] = to_u8(a);
        break;
    case PixelFormat::RGB8:
        out[0] = to_u8(r); out[1] = to_u8(g); out[2] = to_u8(b);
        break;
    case PixelFormat::RGBA16F: {
        u16* p = reinterpret_cast<u16*>(out);
        p[0] = float_to_half(r); p[1] = float_to_half(g);
        p[2] = float_to_half(b); p[3] = float_to_half(a);
        break;
    }
    case PixelFormat::RGB16F: {
        u16* p = reinterpret_cast<u16*>(out);
        p[0] = float_to_half(r); p[1] = float_to_half(g); p[2] = float_to_half(b);
        break;
    }
    case PixelFormat::RGBA32F: {
        f32* p = reinterpret_cast<f32*>(out);
        p[0] = r; p[1] = g; p[2] = b; p[3] = a;
        break;
    }
    case PixelFormat::RGB32F: {
        f32* p = reinterpret_cast<f32*>(out);
        p[0] = r; p[1] = g; p[2] = b;
        break;
    }
    case PixelFormat::R32F: {
        f32* p = reinterpret_cast<f32*>(out);
        // Luminance: BT.709
        p[0] = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        break;
    }
    case PixelFormat::Alpha8:
        out[0] = to_u8(a);
        break;
    case PixelFormat::Alpha16F: {
        u16* p = reinterpret_cast<u16*>(out);
        p[0] = float_to_half(a);
        break;
    }
    default:
        break;
    }
}

Result<std::shared_ptr<Image>> convert(const Image& src, PixelFormat dst_format) {
    if (dst_format == PixelFormat::None)
        return Status::invalid_argument("Invalid destination format", "img");
    if (src.format() == dst_format)
        return std::shared_ptr<Image>(src.clone());

    auto result = Image::create(src.width(), src.height(), dst_format);
    if (!result.ok()) return result.error();
    auto dst = result.value();

    const auto& src_info = src.format_info();
    const auto& dst_info = dst->format_info();
    i32 src_bpp = src_info.bytes_per_pixel;
    i32 dst_bpp = dst_info.bytes_per_pixel;

    for (i32 y = 0; y < src.height(); ++y) {
        const u8* sp = src.row(y);
        u8* dp = dst->row(y);
        for (i32 x = 0; x < src.width(); ++x) {
            f32 r, g, b, a;
            unpack_pixel(sp + x * src_bpp, src.format(), r, g, b, a);
            pack_pixel(r, g, b, a, dst_format, dp + x * dst_bpp);
        }
    }
    return dst;
}

Result<std::shared_ptr<Image>> premultiply_alpha(const Image& src) {
    const auto& info = src.format_info();
    if (!info.has_alpha)
        return std::shared_ptr<Image>(src.clone());

    auto result = Image::create(src.width(), src.height(), src.format());
    if (!result.ok()) return result.error();
    auto dst = result.value();

    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < src.height(); ++y) {
        const u8* sp = src.row(y);
        u8* dp = dst->row(y);
        for (i32 x = 0; x < src.width(); ++x) {
            f32 r, g, b, a;
            unpack_pixel(sp + x * bpp, src.format(), r, g, b, a);
            pack_pixel(r * a, g * a, b * a, a, src.format(), dp + x * bpp);
        }
    }
    return dst;
}

Result<std::shared_ptr<Image>> unpremultiply_alpha(const Image& src) {
    const auto& info = src.format_info();
    if (!info.has_alpha)
        return std::shared_ptr<Image>(src.clone());

    auto result = Image::create(src.width(), src.height(), src.format());
    if (!result.ok()) return result.error();
    auto dst = result.value();

    i32 bpp = info.bytes_per_pixel;
    for (i32 y = 0; y < src.height(); ++y) {
        const u8* sp = src.row(y);
        u8* dp = dst->row(y);
        for (i32 x = 0; x < src.width(); ++x) {
            f32 r, g, b, a;
            unpack_pixel(sp + x * bpp, src.format(), r, g, b, a);
            if (a > 1e-6f) {
                f32 inv = 1.0f / a;
                r *= inv; g *= inv; b *= inv;
            }
            pack_pixel(r, g, b, a, src.format(), dp + x * bpp);
        }
    }
    return dst;
}

} // namespace hola::img
