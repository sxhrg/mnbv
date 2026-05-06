// hola/vis/color.cpp - 可视化颜色系统实现
#include "hola/vis/color.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

namespace hola::vis {

// ============================================================
// VisColor 实现
// ============================================================

static f32 clamp01(f32 v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

VisColor VisColor::from_hex(u32 hex, bool has_alpha) {
    if (has_alpha) {
        f32 r = ((hex >> 24) & 0xFF) / 255.0f;
        f32 g = ((hex >> 16) & 0xFF) / 255.0f;
        f32 b = ((hex >>  8) & 0xFF) / 255.0f;
        f32 a = ((hex >>  0) & 0xFF) / 255.0f;
        return {r, g, b, a};
    } else {
        f32 r = ((hex >> 16) & 0xFF) / 255.0f;
        f32 g = ((hex >>  8) & 0xFF) / 255.0f;
        f32 b = ((hex >>  0) & 0xFF) / 255.0f;
        return {r, g, b, 1.0f};
    }
}

VisColor VisColor::from_hex_str(std::string_view hex) {
    // strip leading '#'
    if (!hex.empty() && hex[0] == '#') hex = hex.substr(1);
    auto parse_byte = [](std::string_view s, size_t pos) -> u8 {
        char buf[3] = {s[pos], s[pos + 1], '\0'};
        return static_cast<u8>(std::strtoul(buf, nullptr, 16));
    };
    if (hex.size() == 6) {
        f32 r = parse_byte(hex, 0) / 255.0f;
        f32 g = parse_byte(hex, 2) / 255.0f;
        f32 b = parse_byte(hex, 4) / 255.0f;
        return {r, g, b, 1.0f};
    } else if (hex.size() == 8) {
        f32 r = parse_byte(hex, 0) / 255.0f;
        f32 g = parse_byte(hex, 2) / 255.0f;
        f32 b = parse_byte(hex, 4) / 255.0f;
        f32 a = parse_byte(hex, 6) / 255.0f;
        return {r, g, b, a};
    }
    return {}; // fallback: black transparent
}

VisColor VisColor::from_hsv(f32 h, f32 s, f32 v, f32 a) {
    s = clamp01(s); v = clamp01(v);
    if (s == 0.0f) return {v, v, v, a};
    h = std::fmod(h, 360.0f);
    if (h < 0.0f) h += 360.0f;
    f32 hh = h / 60.0f;
    int  i  = static_cast<int>(hh);
    f32 ff = hh - static_cast<f32>(i);
    f32 p  = v * (1.0f - s);
    f32 q  = v * (1.0f - s * ff);
    f32 t  = v * (1.0f - s * (1.0f - ff));
    switch (i) {
        case 0: return {v, t, p, a};
        case 1: return {q, v, p, a};
        case 2: return {p, v, t, a};
        case 3: return {p, q, v, a};
        case 4: return {t, p, v, a};
        default: return {v, p, q, a};
    }
}

VisColor VisColor::from_hsl(f32 h, f32 s, f32 l, f32 a) {
    s = clamp01(s); l = clamp01(l);
    if (s == 0.0f) return {l, l, l, a};
    auto hue2rgb = [](f32 p, f32 q, f32 t) -> f32 {
        if (t < 0.0f) t += 1.0f;
        if (t > 1.0f) t -= 1.0f;
        if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
        if (t < 1.0f / 2.0f) return q;
        if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
        return p;
    };
    f32 q = l < 0.5f ? l * (1.0f + s) : l + s - l * s;
    f32 p = 2.0f * l - q;
    h /= 360.0f;
    return {hue2rgb(p, q, h + 1.0f / 3.0f),
            hue2rgb(p, q, h),
            hue2rgb(p, q, h - 1.0f / 3.0f),
            a};
}

VisColor VisColor::lerp(const VisColor& o, f32 t) const {
    t = clamp01(t);
    return {r + (o.r - r) * t,
            g + (o.g - g) * t,
            b + (o.b - b) * t,
            a + (o.a - a) * t};
}

VisColor VisColor::lighten(f32 amount) const {
    amount = clamp01(amount);
    return {r + (1.0f - r) * amount,
            g + (1.0f - g) * amount,
            b + (1.0f - b) * amount,
            a};
}

VisColor VisColor::darken(f32 amount) const {
    amount = clamp01(amount);
    return {r * (1.0f - amount),
            g * (1.0f - amount),
            b * (1.0f - amount),
            a};
}

u8  VisColor::r8() const { return static_cast<u8>(clamp01(r) * 255.0f + 0.5f); }
u8  VisColor::g8() const { return static_cast<u8>(clamp01(g) * 255.0f + 0.5f); }
u8  VisColor::b8() const { return static_cast<u8>(clamp01(b) * 255.0f + 0.5f); }
u8  VisColor::a8() const { return static_cast<u8>(clamp01(a) * 255.0f + 0.5f); }

u32 VisColor::to_hex_rgba() const {
    return (static_cast<u32>(r8()) << 24) |
           (static_cast<u32>(g8()) << 16) |
           (static_cast<u32>(b8()) <<  8) |
           (static_cast<u32>(a8()));
}

u32 VisColor::to_hex_argb() const {
    return (static_cast<u32>(a8()) << 24) |
           (static_cast<u32>(r8()) << 16) |
           (static_cast<u32>(g8()) <<  8) |
           (static_cast<u32>(b8()));
}

// ============================================================
// ColorMap 实现
// ============================================================

ColorMap::ColorMap(std::vector<ControlPoint> points) : points_(std::move(points)) {
    std::sort(points_.begin(), points_.end(),
              [](const ControlPoint& a, const ControlPoint& b) { return a.t < b.t; });
}

VisColor ColorMap::sample(f64 t) const {
    if (points_.empty()) return {};
    if (t <= points_.front().t) return points_.front().color;
    if (t >= points_.back().t)  return points_.back().color;

    // binary search for bracketing interval
    size_t lo = 0, hi = points_.size() - 1;
    while (hi - lo > 1) {
        size_t mid = (lo + hi) / 2;
        if (points_[mid].t <= t) lo = mid;
        else                     hi = mid;
    }
    f64 span = points_[hi].t - points_[lo].t;
    f32 frac = (span > 0.0) ? static_cast<f32>((t - points_[lo].t) / span) : 0.0f;
    return points_[lo].color.lerp(points_[hi].color, frac);
}

std::vector<VisColor> ColorMap::sample_n(size_t n) const {
    std::vector<VisColor> result;
    result.reserve(n);
    if (n == 0) return result;
    if (n == 1) { result.push_back(sample(0.5)); return result; }
    for (size_t i = 0; i < n; ++i) {
        result.push_back(sample(static_cast<f64>(i) / static_cast<f64>(n - 1)));
    }
    return result;
}

// ============================================================
// 内置色表 — 每张色表至少 8 个真实控制点
// ============================================================

// 辅助宏：从 0xRRGGBB 构造控制点
#define CP(t_, hex_) ColorMap::ControlPoint{(t_), VisColor::from_hex((hex_), false)}

ColorMap ColorMap::viridis() {
    return ColorMap({
        CP(0.000, 0x440154), CP(0.125, 0x482878), CP(0.250, 0x3E4989),
        CP(0.375, 0x31688E), CP(0.500, 0x26828E), CP(0.625, 0x1F9E89),
        CP(0.750, 0x35B779), CP(0.875, 0x6DCD59), CP(1.000, 0xFDE725),
    });
}

ColorMap ColorMap::plasma() {
    return ColorMap({
        CP(0.000, 0x0D0887), CP(0.125, 0x41049D), CP(0.250, 0x6A00A8),
        CP(0.375, 0x8F0DA4), CP(0.500, 0xB12A90), CP(0.625, 0xCC4778),
        CP(0.750, 0xE16462), CP(0.875, 0xF2844B), CP(1.000, 0xFCA636),
    });
}

ColorMap ColorMap::inferno() {
    return ColorMap({
        CP(0.000, 0x000004), CP(0.125, 0x1B0C41), CP(0.250, 0x4A0C6B),
        CP(0.375, 0x781C6D), CP(0.500, 0xA52C60), CP(0.625, 0xCF4446),
        CP(0.750, 0xED6925), CP(0.875, 0xFB9B06), CP(1.000, 0xFCFFA4),
    });
}

ColorMap ColorMap::magma() {
    return ColorMap({
        CP(0.000, 0x000004), CP(0.125, 0x180F3D), CP(0.250, 0x440F76),
        CP(0.375, 0x721F81), CP(0.500, 0x9E2F7F), CP(0.625, 0xCD4071),
        CP(0.750, 0xF1605D), CP(0.875, 0xFD9668), CP(1.000, 0xFCFDBF),
    });
}

ColorMap ColorMap::cividis() {
    return ColorMap({
        CP(0.000, 0x00204C), CP(0.125, 0x0C3064), CP(0.250, 0x26456E),
        CP(0.375, 0x405A73), CP(0.500, 0x5B6F76), CP(0.625, 0x788476),
        CP(0.750, 0x9A9A6E), CP(0.875, 0xC0B155), CP(1.000, 0xEAE32C),
    });
}

ColorMap ColorMap::jet() {
    return ColorMap({
        CP(0.000, 0x000080), CP(0.125, 0x0000FF), CP(0.250, 0x0080FF),
        CP(0.375, 0x00FFFF), CP(0.500, 0x80FF80), CP(0.625, 0xFFFF00),
        CP(0.750, 0xFF8000), CP(0.875, 0xFF0000), CP(1.000, 0x800000),
    });
}

ColorMap ColorMap::hot() {
    return ColorMap({
        CP(0.000, 0x0B0000), CP(0.125, 0x560000), CP(0.250, 0xAA0000),
        CP(0.375, 0xFF0000), CP(0.500, 0xFF5500), CP(0.625, 0xFFAA00),
        CP(0.750, 0xFFFF00), CP(0.875, 0xFFFF80), CP(1.000, 0xFFFFFF),
    });
}

ColorMap ColorMap::cool() {
    return ColorMap({
        CP(0.000, 0x00FFFF), CP(0.143, 0x24DBFF), CP(0.286, 0x49B6FF),
        CP(0.429, 0x6D92FF), CP(0.571, 0x926DFF), CP(0.714, 0xB649FF),
        CP(0.857, 0xDB24FF), CP(1.000, 0xFF00FF),
    });
}

ColorMap ColorMap::spring() {
    return ColorMap({
        CP(0.000, 0xFF00FF), CP(0.143, 0xFF24DB), CP(0.286, 0xFF49B6),
        CP(0.429, 0xFF6D92), CP(0.571, 0xFF926D), CP(0.714, 0xFFB649),
        CP(0.857, 0xFFDB24), CP(1.000, 0xFFFF00),
    });
}

ColorMap ColorMap::summer() {
    return ColorMap({
        CP(0.000, 0x008066), CP(0.143, 0x249180), CP(0.286, 0x49A399),
        CP(0.429, 0x6DB4B3), CP(0.571, 0x92C5CC), CP(0.714, 0xB6D7E6),
        CP(0.857, 0xDBE8FF), CP(1.000, 0xFFFFCC),
    });
}

ColorMap ColorMap::autumn() {
    return ColorMap({
        CP(0.000, 0xFF0000), CP(0.143, 0xFF2400), CP(0.286, 0xFF4900),
        CP(0.429, 0xFF6D00), CP(0.571, 0xFF9200), CP(0.714, 0xFFB600),
        CP(0.857, 0xFFDB00), CP(1.000, 0xFFFF00),
    });
}

ColorMap ColorMap::winter() {
    return ColorMap({
        CP(0.000, 0x0000FF), CP(0.143, 0x0024E4), CP(0.286, 0x0049C9),
        CP(0.429, 0x006DAE), CP(0.571, 0x009292), CP(0.714, 0x00B677),
        CP(0.857, 0x00DB5C), CP(1.000, 0x00FF40),
    });
}

ColorMap ColorMap::gray() {
    return ColorMap({
        CP(0.000, 0x000000), CP(0.143, 0x242424), CP(0.286, 0x494949),
        CP(0.429, 0x6D6D6D), CP(0.571, 0x929292), CP(0.714, 0xB6B6B6),
        CP(0.857, 0xDBDBDB), CP(1.000, 0xFFFFFF),
    });
}

ColorMap ColorMap::bone() {
    return ColorMap({
        CP(0.000, 0x000000), CP(0.143, 0x1C1C28), CP(0.286, 0x3A3A52),
        CP(0.429, 0x5A6B7B), CP(0.571, 0x7B9CA5), CP(0.714, 0x9DC0C8),
        CP(0.857, 0xC0DEDE), CP(1.000, 0xFFFFFF),
    });
}

ColorMap ColorMap::copper() {
    return ColorMap({
        CP(0.000, 0x000000), CP(0.143, 0x1F1209), CP(0.286, 0x3F2513),
        CP(0.429, 0x5E371C), CP(0.571, 0x7E4A26), CP(0.714, 0x9D5C2F),
        CP(0.857, 0xBD6F39), CP(1.000, 0xFCA172),
    });
}

ColorMap ColorMap::pink() {
    return ColorMap({
        CP(0.000, 0x1E0000), CP(0.143, 0x6B3535), CP(0.286, 0x9A6060),
        CP(0.429, 0xBB8C8C), CP(0.571, 0xD4AAAA), CP(0.714, 0xE8CCCC),
        CP(0.857, 0xF5E8E8), CP(1.000, 0xFFFFFF),
    });
}

ColorMap ColorMap::turbo() {
    return ColorMap({
        CP(0.000, 0x30123B), CP(0.125, 0x4145AB), CP(0.250, 0x2AB4F0),
        CP(0.375, 0x1CCDC2), CP(0.500, 0x52E640), CP(0.625, 0xC2E020),
        CP(0.750, 0xFB8022), CP(0.875, 0xD93806), CP(1.000, 0x7A0403),
    });
}

ColorMap ColorMap::spectral() {
    return ColorMap({
        CP(0.000, 0x9E0142), CP(0.125, 0xD53E4F), CP(0.250, 0xF46D43),
        CP(0.375, 0xFDAE61), CP(0.500, 0xFEE08B), CP(0.625, 0xE6F598),
        CP(0.750, 0xABDDA4), CP(0.875, 0x66C2A5), CP(1.000, 0x3288BD),
    });
}

ColorMap ColorMap::RdBu() {
    return ColorMap({
        CP(0.000, 0x67001F), CP(0.125, 0xB2182B), CP(0.250, 0xD6604D),
        CP(0.375, 0xF4A582), CP(0.500, 0xF7F7F7), CP(0.625, 0x92C5DE),
        CP(0.750, 0x4393C3), CP(0.875, 0x2166AC), CP(1.000, 0x053061),
    });
}

ColorMap ColorMap::RdYlGn() {
    return ColorMap({
        CP(0.000, 0xA50026), CP(0.125, 0xD73027), CP(0.250, 0xF46D43),
        CP(0.375, 0xFDAE61), CP(0.500, 0xFEE08B), CP(0.625, 0xD9EF8B),
        CP(0.750, 0xA6D96A), CP(0.875, 0x66BD63), CP(1.000, 0x1A9850),
    });
}

ColorMap ColorMap::RdYlBu() {
    return ColorMap({
        CP(0.000, 0xA50026), CP(0.125, 0xD73027), CP(0.250, 0xF46D43),
        CP(0.375, 0xFDAE61), CP(0.500, 0xFFFFBF), CP(0.625, 0xABD9E9),
        CP(0.750, 0x74ADD1), CP(0.875, 0x4575B4), CP(1.000, 0x313695),
    });
}

ColorMap ColorMap::PiYG() {
    return ColorMap({
        CP(0.000, 0x8E0152), CP(0.125, 0xC51B7D), CP(0.250, 0xDE77AE),
        CP(0.375, 0xF1B6DA), CP(0.500, 0xF7F7F7), CP(0.625, 0xB8E186),
        CP(0.750, 0x7FBC41), CP(0.875, 0x4D9221), CP(1.000, 0x276419),
    });
}

ColorMap ColorMap::BrBG() {
    return ColorMap({
        CP(0.000, 0x543005), CP(0.125, 0x8C510A), CP(0.250, 0xBF812D),
        CP(0.375, 0xDFC27D), CP(0.500, 0xF5F5F5), CP(0.625, 0x80CDC1),
        CP(0.750, 0x35978F), CP(0.875, 0x01665E), CP(1.000, 0x003C30),
    });
}

ColorMap ColorMap::PRGn() {
    return ColorMap({
        CP(0.000, 0x40004B), CP(0.125, 0x762A83), CP(0.250, 0x9970AB),
        CP(0.375, 0xC2A5CF), CP(0.500, 0xF7F7F7), CP(0.625, 0xA6DBA0),
        CP(0.750, 0x5AAE61), CP(0.875, 0x1B7837), CP(1.000, 0x00441B),
    });
}

#undef CP

ColorMap ColorMap::by_name(std::string_view name) {
    if (name == "viridis")   return viridis();
    if (name == "plasma")    return plasma();
    if (name == "inferno")   return inferno();
    if (name == "magma")     return magma();
    if (name == "cividis")   return cividis();
    if (name == "jet")       return jet();
    if (name == "hot")       return hot();
    if (name == "cool")      return cool();
    if (name == "spring")    return spring();
    if (name == "summer")    return summer();
    if (name == "autumn")    return autumn();
    if (name == "winter")    return winter();
    if (name == "gray")      return gray();
    if (name == "bone")      return bone();
    if (name == "copper")    return copper();
    if (name == "pink")      return pink();
    if (name == "turbo")     return turbo();
    if (name == "spectral")  return spectral();
    if (name == "RdBu")      return RdBu();
    if (name == "RdYlGn")    return RdYlGn();
    if (name == "RdYlBu")    return RdYlBu();
    if (name == "PiYG")      return PiYG();
    if (name == "BrBG")      return BrBG();
    if (name == "PRGn")      return PRGn();
    return gray();
}

} // namespace hola::vis
