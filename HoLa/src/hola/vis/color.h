// hola/vis/color.h - 可视化专用颜色系统
#pragma once

#include "hola/core/types.h"

#include <string_view>
#include <vector>
#include <span>

namespace hola::vis {

// ---- VisColor: 线性 RGBA f32 ----
struct VisColor {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 1.0f;

    // ---- 工厂方法 ----
    static VisColor from_rgb(f32 r, f32 g, f32 b)         { return {r, g, b, 1.0f}; }
    static VisColor from_rgba(f32 r, f32 g, f32 b, f32 a) { return {r, g, b, a};    }

    // hex: 0xRRGGBB 或 0xRRGGBBAA
    static VisColor from_hex(u32 hex, bool has_alpha = false);

    // hex string: "#RRGGBB" 或 "#RRGGBBAA"
    static VisColor from_hex_str(std::string_view hex);

    // h in [0,360], s/v in [0,1]
    static VisColor from_hsv(f32 h, f32 s, f32 v, f32 a = 1.0f);

    // h in [0,360], s/l in [0,1]
    static VisColor from_hsl(f32 h, f32 s, f32 l, f32 a = 1.0f);

    // ---- 操作 ----
    VisColor lerp(const VisColor& other, f32 t) const;
    VisColor lighten(f32 amount) const;   // amount in [0,1]
    VisColor darken(f32 amount)  const;   // amount in [0,1]
    VisColor with_alpha(f32 new_a) const { return {r, g, b, new_a}; }

    // 转换到 [0,255] u8
    u8 r8() const;
    u8 g8() const;
    u8 b8() const;
    u8 a8() const;

    u32 to_hex_rgba() const;  // 0xRRGGBBAA
    u32 to_hex_argb() const;  // 0xAARRGGBB

    bool operator==(const VisColor&) const = default;
};

// ---- 预定义颜色常量 ----
namespace colors {
    inline constexpr VisColor red         = {1.0f, 0.0f, 0.0f, 1.0f};
    inline constexpr VisColor green       = {0.0f, 0.8f, 0.0f, 1.0f};
    inline constexpr VisColor blue        = {0.0f, 0.0f, 1.0f, 1.0f};
    inline constexpr VisColor black       = {0.0f, 0.0f, 0.0f, 1.0f};
    inline constexpr VisColor white       = {1.0f, 1.0f, 1.0f, 1.0f};
    inline constexpr VisColor orange      = {1.0f, 0.647f, 0.0f, 1.0f};
    inline constexpr VisColor purple      = {0.502f, 0.0f, 0.502f, 1.0f};
    inline constexpr VisColor cyan        = {0.0f, 1.0f, 1.0f, 1.0f};
    inline constexpr VisColor magenta     = {1.0f, 0.0f, 1.0f, 1.0f};
    inline constexpr VisColor yellow      = {1.0f, 1.0f, 0.0f, 1.0f};
    inline constexpr VisColor gray        = {0.502f, 0.502f, 0.502f, 1.0f};
    inline constexpr VisColor transparent = {0.0f, 0.0f, 0.0f, 0.0f};
} // namespace colors

// ---- ColorMap: 连续颜色映射 ----
class ColorMap {
public:
    struct ControlPoint {
        f64      t;     // position in [0,1]
        VisColor color;
    };

    // 从控制点构造（t 值无需预先排序，构造时自动排序）
    explicit ColorMap(std::vector<ControlPoint> points);

    // 采样单个颜色，t in [0,1]，超出范围时夹紧
    VisColor sample(f64 t) const;

    // 均匀采样 n 个颜色
    std::vector<VisColor> sample_n(size_t n) const;

    const std::vector<ControlPoint>& control_points() const { return points_; }

    // ---- 内置色表工厂 ----
    static ColorMap viridis();
    static ColorMap plasma();
    static ColorMap inferno();
    static ColorMap magma();
    static ColorMap cividis();
    static ColorMap jet();
    static ColorMap hot();
    static ColorMap cool();
    static ColorMap spring();
    static ColorMap summer();
    static ColorMap autumn();
    static ColorMap winter();
    static ColorMap gray();
    static ColorMap bone();
    static ColorMap copper();
    static ColorMap pink();
    static ColorMap turbo();
    static ColorMap spectral();
    static ColorMap RdBu();
    static ColorMap RdYlGn();
    static ColorMap RdYlBu();
    static ColorMap PiYG();
    static ColorMap BrBG();
    static ColorMap PRGn();

    // 按名称查找内置色表，找不到返回 gray
    static ColorMap by_name(std::string_view name);

private:
    std::vector<ControlPoint> points_; // sorted by t
};

} // namespace hola::vis
