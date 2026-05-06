// hola/colorscience/convert.cpp - Color space conversion implementations
#include "hola/colorscience/convert.h"
#include "hola/colorscience/gamut.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>

namespace hola::color {

// ============================================================
// Internal helpers
// ============================================================

// D65 reference white in XYZ
static constexpr f32 Xn = 0.95047f;
static constexpr f32 Yn = 1.00000f;
static constexpr f32 Zn = 1.08883f;

// Lab f(t) function
static f32 lab_f(f32 t) {
    constexpr f32 delta = 6.0f / 29.0f;
    constexpr f32 delta3 = delta * delta * delta; // ~0.008856
    constexpr f32 inv_3delta2 = 1.0f / (3.0f * delta * delta);
    if (t > delta3)
        return std::cbrt(t);
    return t * inv_3delta2 + 4.0f / 29.0f;
}

// Lab f_inv(t) function
static f32 lab_f_inv(f32 t) {
    constexpr f32 delta = 6.0f / 29.0f;
    constexpr f32 three_delta2 = 3.0f * delta * delta;
    if (t > delta)
        return t * t * t;
    return three_delta2 * (t - 4.0f / 29.0f);
}

// Helper: multiply Mat3 by (r,g,b) -> (x,y,z)
static void mat3_apply(const algo::Mat3& m, f32 r, f32 g, f32 b, f32& x, f32& y, f32& z) {
    x = m.at(0, 0) * r + m.at(0, 1) * g + m.at(0, 2) * b;
    y = m.at(1, 0) * r + m.at(1, 1) * g + m.at(1, 2) * b;
    z = m.at(2, 0) * r + m.at(2, 1) * g + m.at(2, 2) * b;
}

// Get NPM (RGB->XYZ) for a color space via gamut.h
// We compute it as conversion from cs to a known XYZ basis.
// Since compute_conversion_matrix gives cs->dst in RGB space,
// we need the raw NPM. We reuse the gamut infrastructure.
static algo::Mat3 get_npm(ColorSpace cs) {
    // NPM = conversion from cs RGB to XYZ
    // We build it from primaries the same way gamut.cpp does internally
    const Primaries& p = get_primaries(cs);

    auto xy_to_XYZ = [](algo::Vec2 xy) -> algo::Vec3 {
        f32 X = xy.x / xy.y;
        f32 Z = (1.0f - xy.x - xy.y) / xy.y;
        return {X, 1.0f, Z};
    };

    algo::Vec3 Xr = xy_to_XYZ(p.red);
    algo::Vec3 Xg = xy_to_XYZ(p.green);
    algo::Vec3 Xb = xy_to_XYZ(p.blue);
    algo::Vec3 Xw = xy_to_XYZ(p.white);

    algo::Mat3 P;
    P.at(0, 0) = Xr.x; P.at(0, 1) = Xg.x; P.at(0, 2) = Xb.x;
    P.at(1, 0) = Xr.y; P.at(1, 1) = Xg.y; P.at(1, 2) = Xb.y;
    P.at(2, 0) = Xr.z; P.at(2, 1) = Xg.z; P.at(2, 2) = Xb.z;

    algo::Mat3 P_inv = P.inverse();
    algo::Vec3 S{
        P_inv.at(0, 0) * Xw.x + P_inv.at(0, 1) * Xw.y + P_inv.at(0, 2) * Xw.z,
        P_inv.at(1, 0) * Xw.x + P_inv.at(1, 1) * Xw.y + P_inv.at(1, 2) * Xw.z,
        P_inv.at(2, 0) * Xw.x + P_inv.at(2, 1) * Xw.y + P_inv.at(2, 2) * Xw.z
    };

    algo::Mat3 npm;
    npm.at(0, 0) = Xr.x * S.x; npm.at(0, 1) = Xg.x * S.y; npm.at(0, 2) = Xb.x * S.z;
    npm.at(1, 0) = Xr.y * S.x; npm.at(1, 1) = Xg.y * S.y; npm.at(1, 2) = Xb.y * S.z;
    npm.at(2, 0) = Xr.z * S.x; npm.at(2, 1) = Xg.z * S.y; npm.at(2, 2) = Xb.z * S.z;

    return npm;
}

// ============================================================
// RGB <-> XYZ
// ============================================================

void rgb_to_xyz(f32 r, f32 g, f32 b, f32& x, f32& y, f32& z, ColorSpace cs) {
    algo::Mat3 npm = get_npm(cs);
    mat3_apply(npm, r, g, b, x, y, z);
}

void xyz_to_rgb(f32 x, f32 y, f32 z, f32& r, f32& g, f32& b, ColorSpace cs) {
    algo::Mat3 npm_inv = get_npm(cs).inverse();
    mat3_apply(npm_inv, x, y, z, r, g, b);
}

// ============================================================
// RGB <-> Lab
// ============================================================

void rgb_to_lab(f32 r, f32 g, f32 b, f32& L, f32& a, f32& lab_b, ColorSpace cs) {
    f32 x, y, z;
    rgb_to_xyz(r, g, b, x, y, z, cs);

    f32 fx = lab_f(x / Xn);
    f32 fy = lab_f(y / Yn);
    f32 fz = lab_f(z / Zn);

    L = 116.0f * fy - 16.0f;
    a = 500.0f * (fx - fy);
    lab_b = 200.0f * (fy - fz);
}

void lab_to_rgb(f32 L, f32 a, f32 lab_b, f32& r, f32& g, f32& b, ColorSpace cs) {
    f32 fy = (L + 16.0f) / 116.0f;
    f32 fx = a / 500.0f + fy;
    f32 fz = fy - lab_b / 200.0f;

    f32 x = Xn * lab_f_inv(fx);
    f32 y = Yn * lab_f_inv(fy);
    f32 z = Zn * lab_f_inv(fz);

    xyz_to_rgb(x, y, z, r, g, b, cs);
}

// ============================================================
// RGB <-> HSV
// ============================================================

void rgb_to_hsv(f32 r, f32 g, f32 b, f32& h, f32& s, f32& v) {
    f32 mx = std::max({r, g, b});
    f32 mn = std::min({r, g, b});
    f32 d = mx - mn;

    v = mx;
    s = (mx > 0.0f) ? (d / mx) : 0.0f;

    if (d < 1e-7f) {
        h = 0.0f;
    } else if (mx == r) {
        h = 60.0f * std::fmod((g - b) / d + 6.0f, 6.0f);
    } else if (mx == g) {
        h = 60.0f * ((b - r) / d + 2.0f);
    } else {
        h = 60.0f * ((r - g) / d + 4.0f);
    }
}

void hsv_to_rgb(f32 h, f32 s, f32 v, f32& r, f32& g, f32& b) {
    f32 c = v * s;
    f32 hp = std::fmod(h / 60.0f, 6.0f);
    if (hp < 0.0f) hp += 6.0f;
    f32 x = c * (1.0f - std::abs(std::fmod(hp, 2.0f) - 1.0f));
    f32 m = v - c;

    if (hp < 1.0f)      { r = c; g = x; b = 0; }
    else if (hp < 2.0f) { r = x; g = c; b = 0; }
    else if (hp < 3.0f) { r = 0; g = c; b = x; }
    else if (hp < 4.0f) { r = 0; g = x; b = c; }
    else if (hp < 5.0f) { r = x; g = 0; b = c; }
    else                 { r = c; g = 0; b = x; }

    r += m; g += m; b += m;
}

// ============================================================
// RGB <-> HSL
// ============================================================

void rgb_to_hsl(f32 r, f32 g, f32 b, f32& h, f32& s, f32& l) {
    f32 mx = std::max({r, g, b});
    f32 mn = std::min({r, g, b});
    f32 d = mx - mn;

    l = (mx + mn) * 0.5f;

    if (d < 1e-7f) {
        h = 0.0f;
        s = 0.0f;
    } else {
        s = (l > 0.5f) ? d / (2.0f - mx - mn) : d / (mx + mn);

        if (mx == r) {
            h = 60.0f * std::fmod((g - b) / d + 6.0f, 6.0f);
        } else if (mx == g) {
            h = 60.0f * ((b - r) / d + 2.0f);
        } else {
            h = 60.0f * ((r - g) / d + 4.0f);
        }
    }
}

void hsl_to_rgb(f32 h, f32 s, f32 l, f32& r, f32& g, f32& b) {
    if (s < 1e-7f) {
        r = g = b = l;
        return;
    }

    f32 c = (1.0f - std::abs(2.0f * l - 1.0f)) * s;
    f32 hp = std::fmod(h / 60.0f, 6.0f);
    if (hp < 0.0f) hp += 6.0f;
    f32 x = c * (1.0f - std::abs(std::fmod(hp, 2.0f) - 1.0f));
    f32 m = l - c * 0.5f;

    if (hp < 1.0f)      { r = c; g = x; b = 0; }
    else if (hp < 2.0f) { r = x; g = c; b = 0; }
    else if (hp < 3.0f) { r = 0; g = c; b = x; }
    else if (hp < 4.0f) { r = 0; g = x; b = c; }
    else if (hp < 5.0f) { r = x; g = 0; b = c; }
    else                 { r = c; g = 0; b = x; }

    r += m; g += m; b += m;
}

// ============================================================
// RGB <-> YCbCr helpers
// ============================================================

// Generic RGB->YCbCr using Kr, Kb coefficients
static void rgb_to_ycbcr(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr, f32 kr, f32 kb) {
    f32 kg = 1.0f - kr - kb;
    y  = kr * r + kg * g + kb * b;
    cb = 0.5f * (b - y) / (1.0f - kb);
    cr = 0.5f * (r - y) / (1.0f - kr);
}

static void ycbcr_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b, f32 kr, f32 kb) {
    f32 kg = 1.0f - kr - kb;
    r = y + 2.0f * (1.0f - kr) * cr;
    b = y + 2.0f * (1.0f - kb) * cb;
    g = (y - kr * r - kb * b) / kg;
}

// BT.709: Kr=0.2126, Kb=0.0722
void rgb_to_ycbcr_709(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr) {
    rgb_to_ycbcr(r, g, b, y, cb, cr, 0.2126f, 0.0722f);
}

void ycbcr_709_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b) {
    ycbcr_to_rgb(y, cb, cr, r, g, b, 0.2126f, 0.0722f);
}

// BT.601: Kr=0.299, Kb=0.114
void rgb_to_ycbcr_601(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr) {
    rgb_to_ycbcr(r, g, b, y, cb, cr, 0.299f, 0.114f);
}

void ycbcr_601_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b) {
    ycbcr_to_rgb(y, cb, cr, r, g, b, 0.299f, 0.114f);
}

// BT.2020: Kr=0.2627, Kb=0.0593
void rgb_to_ycbcr_2020(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr) {
    rgb_to_ycbcr(r, g, b, y, cb, cr, 0.2627f, 0.0593f);
}

void ycbcr_2020_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b) {
    ycbcr_to_rgb(y, cb, cr, r, g, b, 0.2627f, 0.0593f);
}

// ============================================================
// Luminance
// ============================================================

f32 luminance_709(f32 r, f32 g, f32 b) {
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

// ============================================================
// Delta E 2000 (CIEDE2000)
// ============================================================

f32 delta_e_2000(f32 L1, f32 a1, f32 b1, f32 L2, f32 a2, f32 b2) {
    // Use f64 internally for precision
    auto sq = [](f64 x) { return x * x; };

    f64 Lb1 = L1, ab1 = a1, bb1 = b1;
    f64 Lb2 = L2, ab2 = a2, bb2 = b2;

    f64 C1_ab = std::sqrt(ab1 * ab1 + bb1 * bb1);
    f64 C2_ab = std::sqrt(ab2 * ab2 + bb2 * bb2);
    f64 C_ab_mean = (C1_ab + C2_ab) * 0.5;

    f64 C_ab_mean_pow7 = std::pow(C_ab_mean, 7.0);
    f64 G = 0.5 * (1.0 - std::sqrt(C_ab_mean_pow7 / (C_ab_mean_pow7 + std::pow(25.0, 7.0))));

    f64 a1p = ab1 * (1.0 + G);
    f64 a2p = ab2 * (1.0 + G);

    f64 C1p = std::sqrt(a1p * a1p + bb1 * bb1);
    f64 C2p = std::sqrt(a2p * a2p + bb2 * bb2);

    f64 h1p = std::atan2(bb1, a1p);
    if (h1p < 0.0) h1p += 2.0 * algo::pi;
    h1p *= 180.0 / algo::pi;

    f64 h2p = std::atan2(bb2, a2p);
    if (h2p < 0.0) h2p += 2.0 * algo::pi;
    h2p *= 180.0 / algo::pi;

    f64 dLp = Lb2 - Lb1;
    f64 dCp = C2p - C1p;

    f64 dhp;
    if (C1p * C2p < 1e-10) {
        dhp = 0.0;
    } else if (std::abs(h2p - h1p) <= 180.0) {
        dhp = h2p - h1p;
    } else if (h2p - h1p > 180.0) {
        dhp = h2p - h1p - 360.0;
    } else {
        dhp = h2p - h1p + 360.0;
    }

    f64 dHp = 2.0 * std::sqrt(C1p * C2p) * std::sin(dhp * algo::pi / 360.0);

    f64 Lp_mean = (Lb1 + Lb2) * 0.5;
    f64 Cp_mean = (C1p + C2p) * 0.5;

    f64 hp_mean;
    if (C1p * C2p < 1e-10) {
        hp_mean = h1p + h2p;
    } else if (std::abs(h1p - h2p) <= 180.0) {
        hp_mean = (h1p + h2p) * 0.5;
    } else if (h1p + h2p < 360.0) {
        hp_mean = (h1p + h2p + 360.0) * 0.5;
    } else {
        hp_mean = (h1p + h2p - 360.0) * 0.5;
    }

    f64 T = 1.0
        - 0.17 * std::cos((hp_mean - 30.0) * algo::pi / 180.0)
        + 0.24 * std::cos((2.0 * hp_mean) * algo::pi / 180.0)
        + 0.32 * std::cos((3.0 * hp_mean + 6.0) * algo::pi / 180.0)
        - 0.20 * std::cos((4.0 * hp_mean - 63.0) * algo::pi / 180.0);

    f64 SL = 1.0 + 0.015 * sq(Lp_mean - 50.0) / std::sqrt(20.0 + sq(Lp_mean - 50.0));
    f64 SC = 1.0 + 0.045 * Cp_mean;
    f64 SH = 1.0 + 0.015 * Cp_mean * T;

    f64 Cp_mean_pow7 = std::pow(Cp_mean, 7.0);
    f64 RT = -2.0 * std::sqrt(Cp_mean_pow7 / (Cp_mean_pow7 + std::pow(25.0, 7.0)))
             * std::sin(60.0 * std::exp(-sq((hp_mean - 275.0) / 25.0)) * algo::pi / 180.0);

    f64 dE = std::sqrt(sq(dLp / SL) + sq(dCp / SC) + sq(dHp / SH) + RT * (dCp / SC) * (dHp / SH));

    return static_cast<f32>(dE);
}

// ============================================================
// Batch conversions
// ============================================================

void batch_rgb_to_hsv(f32* data, i32 pixel_count) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * 3;
        rgb_to_hsv(data[off], data[off + 1], data[off + 2],
                   data[off], data[off + 1], data[off + 2]);
    }
}

void batch_hsv_to_rgb(f32* data, i32 pixel_count) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * 3;
        hsv_to_rgb(data[off], data[off + 1], data[off + 2],
                   data[off], data[off + 1], data[off + 2]);
    }
}

void batch_rgb_to_lab(f32* data, i32 pixel_count, ColorSpace cs) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * 3;
        rgb_to_lab(data[off], data[off + 1], data[off + 2],
                   data[off], data[off + 1], data[off + 2], cs);
    }
}

void batch_lab_to_rgb(f32* data, i32 pixel_count, ColorSpace cs) {
    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * 3;
        lab_to_rgb(data[off], data[off + 1], data[off + 2],
                   data[off], data[off + 1], data[off + 2], cs);
    }
}

} // namespace hola::color
