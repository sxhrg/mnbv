// Copyright (c) 2025 HoLa Video Editor. All rights reserved.
// SPDX-License-Identifier: Apache-2.0
//
// hola/color/hdr_pipeline.cpp - HDR/ACES 管线实现

#include "hola/color/hdr_pipeline.h"
#include "hola/algo/statistics.h"

#include <cstring>
#include <numeric>
#include <cassert>
#include <span>

namespace hola {

// ============================================================================
// Mat3 implementation
// ============================================================================

void Mat3::transform(f64 r, f64 g, f64 b,
                     f64& out_r, f64& out_g, f64& out_b) const {
    out_r = m[0][0] * r + m[0][1] * g + m[0][2] * b;
    out_g = m[1][0] * r + m[1][1] * g + m[1][2] * b;
    out_b = m[2][0] * r + m[2][1] * g + m[2][2] * b;
}

Mat3 Mat3::operator*(const Mat3& rhs) const {
    Mat3 result;
    for (i32 i = 0; i < 3; ++i) {
        for (i32 j = 0; j < 3; ++j) {
            result.m[i][j] = m[i][0] * rhs.m[0][j]
                           + m[i][1] * rhs.m[1][j]
                           + m[i][2] * rhs.m[2][j];
        }
    }
    return result;
}

Mat3 Mat3::inverse() const {
    // Cofactors
    f64 c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1];
    f64 c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2];
    f64 c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
    f64 c10 = m[0][2] * m[2][1] - m[0][1] * m[2][2];
    f64 c11 = m[0][0] * m[2][2] - m[0][2] * m[2][0];
    f64 c12 = m[0][1] * m[2][0] - m[0][0] * m[2][1];
    f64 c20 = m[0][1] * m[1][2] - m[0][2] * m[1][1];
    f64 c21 = m[0][2] * m[1][0] - m[0][0] * m[1][2];
    f64 c22 = m[0][0] * m[1][1] - m[0][1] * m[1][0];

    f64 det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;
    if (std::abs(det) < 1e-15) {
        return identity();  // Singular matrix fallback
    }

    f64 inv_det = 1.0 / det;
    return Mat3(
        c00 * inv_det, c10 * inv_det, c20 * inv_det,
        c01 * inv_det, c11 * inv_det, c21 * inv_det,
        c02 * inv_det, c12 * inv_det, c22 * inv_det
    );
}

Mat3 Mat3::transpose() const {
    return Mat3(
        m[0][0], m[1][0], m[2][0],
        m[0][1], m[1][1], m[2][1],
        m[0][2], m[1][2], m[2][2]
    );
}

Mat3 Mat3::identity() {
    return Mat3(1, 0, 0, 0, 1, 0, 0, 0, 1);
}

// ============================================================================
// HDRMetadata implementation
// ============================================================================

std::vector<u8> HDRMetadata::serialize() const {
    std::vector<u8> blob(sizeof(HDRMetadata));
    std::memcpy(blob.data(), this, sizeof(HDRMetadata));
    return blob;
}

bool HDRMetadata::deserialize(const u8* data, u32 size) {
    if (size < sizeof(HDRMetadata)) return false;
    std::memcpy(this, data, sizeof(HDRMetadata));
    return validate();
}

HDRMetadata HDRMetadata::preset_hdr10_1000() {
    HDRMetadata md;
    md.max_cll = 1000.0f;
    md.max_fall = 400.0f;
    md.max_luminance = 1000.0f;
    md.min_luminance = 0.0001f;
    md.format = Format::HDR10;
    // Rec.2020 / D65 primaries
    md.primaries = {0.708f, 0.292f, 0.170f, 0.797f, 0.131f, 0.046f, 0.3127f, 0.3290f};
    return md;
}

HDRMetadata HDRMetadata::preset_hdr10_4000() {
    HDRMetadata md = preset_hdr10_1000();
    md.max_cll = 4000.0f;
    md.max_fall = 1000.0f;
    md.max_luminance = 4000.0f;
    return md;
}

HDRMetadata HDRMetadata::preset_hlg() {
    HDRMetadata md;
    md.max_cll = 1000.0f;
    md.max_fall = 400.0f;
    md.max_luminance = 1000.0f;
    md.min_luminance = 0.005f;
    md.format = Format::HLG;
    md.primaries = {0.708f, 0.292f, 0.170f, 0.797f, 0.131f, 0.046f, 0.3127f, 0.3290f};
    return md;
}

HDRMetadata HDRMetadata::preset_dolby_cinema() {
    HDRMetadata md;
    md.max_cll = 4000.0f;
    md.max_fall = 1000.0f;
    md.max_luminance = 4000.0f;
    md.min_luminance = 0.0001f;
    md.format = Format::DolbyVision;
    // P3-D65 primaries for Dolby Cinema
    md.primaries = {0.680f, 0.320f, 0.265f, 0.690f, 0.150f, 0.060f, 0.3127f, 0.3290f};
    return md;
}

bool HDRMetadata::validate() const {
    if (max_cll < 0.0f || max_cll > 100000.0f) return false;
    if (max_fall < 0.0f || max_fall > max_cll) return false;
    if (min_luminance < 0.0f || min_luminance >= max_luminance) return false;
    if (max_luminance <= 0.0f || max_luminance > 100000.0f) return false;
    return true;
}

// ============================================================================
// TransferFunctions implementation
// ============================================================================

// --- PQ (ST 2084) ---

f64 TransferFunctions::pq_eotf(f64 N) {
    using namespace hdr;
    if (N <= 0.0) return 0.0;
    N = std::max(N, 0.0);

    f64 Np = std::pow(N, 1.0 / PQ_M2);
    f64 num = std::max(Np - PQ_C1, 0.0);
    f64 den = PQ_C2 - PQ_C3 * Np;
    if (den <= 0.0) return 0.0;

    f64 L = std::pow(num / den, 1.0 / PQ_M1);
    return L * PQ_MAX_NITS;  // Return in nits
}

f64 TransferFunctions::pq_oetf(f64 L) {
    using namespace hdr;
    if (L <= 0.0) return 0.0;

    f64 Ln = L / PQ_MAX_NITS;  // Normalize to 0..1
    Ln = std::max(Ln, 0.0);

    f64 Lm1 = std::pow(Ln, PQ_M1);
    f64 num = PQ_C1 + PQ_C2 * Lm1;
    f64 den = 1.0 + PQ_C3 * Lm1;

    return std::pow(num / den, PQ_M2);
}

void TransferFunctions::pq_eotf_rgb(f64& r, f64& g, f64& b) {
    r = pq_eotf(r);
    g = pq_eotf(g);
    b = pq_eotf(b);
}

void TransferFunctions::pq_oetf_rgb(f64& r, f64& g, f64& b) {
    r = pq_oetf(r);
    g = pq_oetf(g);
    b = pq_oetf(b);
}

// --- HLG (BT.2100) ---

f64 TransferFunctions::hlg_oetf(f64 E) {
    using namespace hdr;
    if (E <= 0.0) return 0.0;

    if (E <= 1.0 / 12.0) {
        return std::sqrt(3.0 * E);
    } else {
        return HLG_A * std::log(12.0 * E - HLG_B) + HLG_C;
    }
}

f64 TransferFunctions::hlg_eotf(f64 Ep) {
    using namespace hdr;
    if (Ep <= 0.0) return 0.0;

    // Single-channel helper behaves as the inverse of hlg_oetf().
    // The full RGB path applies the luminance-dependent OOTF separately.
    if (Ep <= 0.5) {
        return (Ep * Ep) / 3.0;
    }
    return (std::exp((Ep - HLG_C) / HLG_A) + HLG_B) / 12.0;
}

void TransferFunctions::hlg_oetf_rgb(f64& r, f64& g, f64& b) {
    r = hlg_oetf(r);
    g = hlg_oetf(g);
    b = hlg_oetf(b);
}

void TransferFunctions::hlg_eotf_rgb(f64& r, f64& g, f64& b) {
    using namespace hdr;
    // Proper HLG EOTF with luminance-based OOTF
    // Inverse OETF
    auto inv_oetf = [](f64 Ep) -> f64 {
        if (Ep <= 0.0) return 0.0;
        if (Ep <= 0.5) return (Ep * Ep) / 3.0;
        return (std::exp((Ep - HLG_C) / HLG_A) + HLG_B) / 12.0;
    };

    f64 Rs = inv_oetf(r);
    f64 Gs = inv_oetf(g);
    f64 Bs = inv_oetf(b);

    // OOTF: Rec.2020 luminance coefficients
    f64 Ys = 0.2627 * Rs + 0.6780 * Gs + 0.0593 * Bs;
    if (Ys <= 0.0) { r = g = b = 0.0; return; }

    f64 gamma_factor = std::pow(Ys, HLG_SYSTEM_GAMMA - 1.0);
    r = Rs * gamma_factor;
    g = Gs * gamma_factor;
    b = Bs * gamma_factor;
}

// --- sRGB ---

f64 TransferFunctions::srgb_eotf(f64 V) {
    if (V <= 0.0) return 0.0;
    if (V <= 0.04045) {
        return V / 12.92;
    }
    return std::pow((V + 0.055) / 1.055, 2.4);
}

f64 TransferFunctions::srgb_oetf(f64 L) {
    if (L <= 0.0) return 0.0;
    if (L <= 0.0031308) {
        return L * 12.92;
    }
    return 1.055 * std::pow(L, 1.0 / 2.4) - 0.055;
}

void TransferFunctions::srgb_eotf_rgb(f64& r, f64& g, f64& b) {
    r = srgb_eotf(r);
    g = srgb_eotf(g);
    b = srgb_eotf(b);
}

void TransferFunctions::srgb_oetf_rgb(f64& r, f64& g, f64& b) {
    r = srgb_oetf(r);
    g = srgb_oetf(g);
    b = srgb_oetf(b);
}

// --- ARRI LogC (EI 800) ---

f64 TransferFunctions::logc_encode(f64 linear) {
    using namespace hdr;
    if (linear > LOGC_CUT) {
        return LOGC_C * std::log10(LOGC_A * linear + LOGC_B) + LOGC_D;
    } else {
        return LOGC_E * linear + LOGC_F;
    }
}

f64 TransferFunctions::logc_decode(f64 code_value) {
    using namespace hdr;
    if (code_value > LOGC_E * LOGC_CUT + LOGC_F) {
        return (std::pow(10.0, (code_value - LOGC_D) / LOGC_C) - LOGC_B) / LOGC_A;
    } else {
        return (code_value - LOGC_F) / LOGC_E;
    }
}

void TransferFunctions::logc_encode_rgb(f64& r, f64& g, f64& b) {
    r = logc_encode(r);
    g = logc_encode(g);
    b = logc_encode(b);
}

void TransferFunctions::logc_decode_rgb(f64& r, f64& g, f64& b) {
    r = logc_decode(r);
    g = logc_decode(g);
    b = logc_decode(b);
}

// --- Sony S-Log3 ---

f64 TransferFunctions::slog3_encode(f64 linear) {
    using namespace hdr;
    if (linear >= SLOG3_C) {
        return SLOG3_A * std::log10(linear + SLOG3_B) + SLOG3_D;
    } else {
        return (linear * (171.2102946929 - 95.0) / 0.01125000 + 95.0) * SLOG3_E + SLOG3_F;
    }
}

f64 TransferFunctions::slog3_decode(f64 code_value) {
    using namespace hdr;
    if (code_value >= 171.2102946929 / 1023.0) {
        return std::pow(10.0, (code_value - SLOG3_D) / SLOG3_A) - SLOG3_B;
    } else {
        return (code_value - SLOG3_F) * 0.01125000 / ((171.2102946929 - 95.0) * SLOG3_E);
    }
}

void TransferFunctions::slog3_encode_rgb(f64& r, f64& g, f64& b) {
    r = slog3_encode(r);
    g = slog3_encode(g);
    b = slog3_encode(b);
}

void TransferFunctions::slog3_decode_rgb(f64& r, f64& g, f64& b) {
    r = slog3_decode(r);
    g = slog3_decode(g);
    b = slog3_decode(b);
}

// --- Panasonic V-Log ---

f64 TransferFunctions::vlog_encode(f64 linear) {
    using namespace hdr;
    if (linear < VLOG_CUT_POINT) {
        return 5.6 * linear + 0.125;
    } else {
        return VLOG_C * std::log10(linear + VLOG_B) + VLOG_D;
    }
}

f64 TransferFunctions::vlog_decode(f64 code_value) {
    using namespace hdr;
    if (code_value < 5.6 * VLOG_CUT_POINT + 0.125) {
        return (code_value - 0.125) / 5.6;
    } else {
        return std::pow(10.0, (code_value - VLOG_D) / VLOG_C) - VLOG_B;
    }
}

void TransferFunctions::vlog_encode_rgb(f64& r, f64& g, f64& b) {
    r = vlog_encode(r);
    g = vlog_encode(g);
    b = vlog_encode(b);
}

void TransferFunctions::vlog_decode_rgb(f64& r, f64& g, f64& b) {
    r = vlog_decode(r);
    g = vlog_decode(g);
    b = vlog_decode(b);
}

// --- Generic dispatch ---

f64 TransferFunctions::encode(TransferFunction tf, f64 linear) {
    switch (tf) {
        case TransferFunction::Linear: return linear;
        case TransferFunction::sRGB:   return srgb_oetf(linear);
        case TransferFunction::Gamma22: return std::pow(std::max(linear, 0.0), 1.0 / 2.2);
        case TransferFunction::PQ:     return pq_oetf(linear);
        case TransferFunction::HLG:    return hlg_oetf(linear);
        case TransferFunction::Log:    return logc_encode(linear);
        default: return linear;
    }
}

f64 TransferFunctions::decode(TransferFunction tf, f64 encoded) {
    switch (tf) {
        case TransferFunction::Linear: return encoded;
        case TransferFunction::sRGB:   return srgb_eotf(encoded);
        case TransferFunction::Gamma22: return std::pow(std::max(encoded, 0.0), 2.2);
        case TransferFunction::PQ:     return pq_eotf(encoded);
        case TransferFunction::HLG:    return hlg_eotf(encoded);
        case TransferFunction::Log:    return logc_decode(encoded);
        default: return encoded;
    }
}

void TransferFunctions::encode_rgb(TransferFunction tf, f64& r, f64& g, f64& b) {
    r = encode(tf, r);
    g = encode(tf, g);
    b = encode(tf, b);
}

void TransferFunctions::decode_rgb(TransferFunction tf, f64& r, f64& g, f64& b) {
    r = decode(tf, r);
    g = decode(tf, g);
    b = decode(tf, b);
}

// ============================================================================
// ColorSpaceMatrix implementation
// ============================================================================

ColorSpaceMatrix::Primaries ColorSpaceMatrix::get_primaries(ColorSpace cs) {
    switch (cs) {
        case ColorSpace::sRGB:
        case ColorSpace::Rec709:
            return {0.6400, 0.3300, 0.3000, 0.6000, 0.1500, 0.0600, 0.3127, 0.3290};
        case ColorSpace::Rec2020:
            return {0.7080, 0.2920, 0.1700, 0.7970, 0.1310, 0.0460, 0.3127, 0.3290};
        case ColorSpace::ACEScg:  // ACES AP1
            return {0.7130, 0.2930, 0.1650, 0.8300, 0.1280, 0.0440, 0.32168, 0.33767};
        case ColorSpace::ACES2065_1:  // ACES AP0
            return {0.7347, 0.2653, 0.0000, 1.0000, 0.0001, -0.0770, 0.32168, 0.33767};
        case ColorSpace::DCI_P3:
            return {0.6800, 0.3200, 0.2650, 0.6900, 0.1500, 0.0600, 0.3127, 0.3290};
        default:
            // Default to Rec.709
            return {0.6400, 0.3300, 0.3000, 0.6000, 0.1500, 0.0600, 0.3127, 0.3290};
    }
}

Mat3 ColorSpaceMatrix::npm_from_primaries(f64 rx, f64 ry,
                                          f64 gx, f64 gy,
                                          f64 bx, f64 by,
                                          f64 wx, f64 wy) {
    // Convert chromaticity to XYZ
    f64 rX = rx / ry, rY = 1.0, rZ = (1.0 - rx - ry) / ry;
    f64 gX = gx / gy, gY = 1.0, gZ = (1.0 - gx - gy) / gy;
    f64 bX = bx / by, bY = 1.0, bZ = (1.0 - bx - by) / by;

    // White point XYZ
    f64 wX = wx / wy, wY = 1.0, wZ = (1.0 - wx - wy) / wy;

    // Solve for S (scaling factors) using inverse of primaries matrix
    Mat3 primaries(rX, gX, bX,
                   rY, gY, bY,
                   rZ, gZ, bZ);

    Mat3 inv = primaries.inverse();
    f64 Sr, Sg, Sb;
    inv.transform(wX, wY, wZ, Sr, Sg, Sb);

    // NPM = primaries * diag(S)
    return Mat3(
        Sr * rX, Sg * gX, Sb * bX,
        Sr * rY, Sg * gY, Sb * bY,
        Sr * rZ, Sg * gZ, Sb * bZ
    );
}

Mat3 ColorSpaceMatrix::rgb_to_xyz(ColorSpace cs) {
    auto p = get_primaries(cs);
    return npm_from_primaries(p.rx, p.ry, p.gx, p.gy, p.bx, p.by, p.wx, p.wy);
}

Mat3 ColorSpaceMatrix::xyz_to_rgb(ColorSpace cs) {
    return rgb_to_xyz(cs).inverse();
}

Mat3 ColorSpaceMatrix::conversion_matrix(ColorSpace src, ColorSpace dst) {
    if (src == dst) return Mat3::identity();

    auto src_p = get_primaries(src);
    auto dst_p = get_primaries(dst);

    Mat3 src_to_xyz = rgb_to_xyz(src);
    Mat3 xyz_to_dst = xyz_to_rgb(dst);

    // If white points differ, apply Bradford chromatic adaptation
    if (std::abs(src_p.wx - dst_p.wx) > 1e-6 ||
        std::abs(src_p.wy - dst_p.wy) > 1e-6) {
        Mat3 adapt = bradford_adaptation(src_p.wx, src_p.wy, dst_p.wx, dst_p.wy);
        return xyz_to_dst * adapt * src_to_xyz;
    }

    return xyz_to_dst * src_to_xyz;
}

// Bradford chromatic adaptation matrix
static const Mat3 BRADFORD_MA(
     0.8951000,  0.2664000, -0.1614000,
    -0.7502000,  1.7135000,  0.0367000,
     0.0389000, -0.0685000,  1.0296000
);

Mat3 ColorSpaceMatrix::bradford_adaptation(f64 src_wx, f64 src_wy,
                                           f64 dst_wx, f64 dst_wy) {
    // Source and destination white point in XYZ
    f64 src_X = src_wx / src_wy;
    f64 src_Y = 1.0;
    f64 src_Z = (1.0 - src_wx - src_wy) / src_wy;

    f64 dst_X = dst_wx / dst_wy;
    f64 dst_Y = 1.0;
    f64 dst_Z = (1.0 - dst_wx - dst_wy) / dst_wy;

    // Transform to cone response domain
    f64 src_L, src_M, src_S;
    BRADFORD_MA.transform(src_X, src_Y, src_Z, src_L, src_M, src_S);

    f64 dst_L, dst_M, dst_S;
    BRADFORD_MA.transform(dst_X, dst_Y, dst_Z, dst_L, dst_M, dst_S);

    // Diagonal scaling matrix in cone space
    Mat3 scale(
        dst_L / src_L, 0.0,           0.0,
        0.0,           dst_M / src_M, 0.0,
        0.0,           0.0,           dst_S / src_S
    );

    // M_adapt = MA^-1 * scale * MA
    Mat3 ma_inv = BRADFORD_MA.inverse();
    return ma_inv * scale * BRADFORD_MA;
}

// Pre-computed well-known matrices (computed via NPM at static init would be
// equivalent, but we provide them for clarity and to avoid init-order issues)

Mat3 ColorSpaceMatrix::rec709_to_rec2020() {
    return conversion_matrix(ColorSpace::Rec709, ColorSpace::Rec2020);
}

Mat3 ColorSpaceMatrix::rec2020_to_rec709() {
    return conversion_matrix(ColorSpace::Rec2020, ColorSpace::Rec709);
}

Mat3 ColorSpaceMatrix::rec709_to_acescg() {
    return conversion_matrix(ColorSpace::Rec709, ColorSpace::ACEScg);
}

Mat3 ColorSpaceMatrix::acescg_to_rec709() {
    return conversion_matrix(ColorSpace::ACEScg, ColorSpace::Rec709);
}

Mat3 ColorSpaceMatrix::rec709_to_dci_p3() {
    return conversion_matrix(ColorSpace::Rec709, ColorSpace::DCI_P3);
}

Mat3 ColorSpaceMatrix::dci_p3_to_rec709() {
    return conversion_matrix(ColorSpace::DCI_P3, ColorSpace::Rec709);
}

Mat3 ColorSpaceMatrix::aces_ap0_to_ap1() {
    return conversion_matrix(ColorSpace::ACES2065_1, ColorSpace::ACEScg);
}

Mat3 ColorSpaceMatrix::aces_ap1_to_ap0() {
    return conversion_matrix(ColorSpace::ACEScg, ColorSpace::ACES2065_1);
}

// ============================================================================
// ToneMapper implementation
// ============================================================================

ToneMapper::ToneMapper() = default;

ToneMapper::ToneMapper(const Settings& settings)
    : m_settings(settings) {}

void ToneMapper::set_settings(const Settings& s) {
    m_settings = s;
    on_settings_changed.emit(m_settings);
}

const ToneMapper::Settings& ToneMapper::get_settings() const {
    return m_settings;
}

f64 ToneMapper::reinhard(f64 x) {
    return x / (1.0 + x);
}

f64 ToneMapper::reinhard_extended(f64 x, f64 white_point) {
    f64 num = x * (1.0 + x / (white_point * white_point));
    return num / (1.0 + x);
}

// Stephen Hill ACES filmic approximation
f64 ToneMapper::aces_filmic(f64 x) {
    // Attempt to match the RRT + sRGB ODT
    f64 a = 2.51;
    f64 b = 0.03;
    f64 c = 2.43;
    f64 d = 0.59;
    f64 e = 0.14;
    f64 num = x * (a * x + b);
    f64 den = x * (c * x + d) + e;
    return std::max(num / den, 0.0);
}

// AgX base contrast curve
f64 ToneMapper::agx_base(f64 x) {
    // Attempt to approximate the AgX sigmoid
    // Based on Troy Sobotka AgX formulation
    f64 x_clamped = std::max(x, 1e-10);
    f64 log_x = std::log2(x_clamped);
    // Map log range [-12.47, 4.03] to [0, 1]
    f64 t = (log_x + 12.47) / 16.5;
    t = std::max(0.0, std::min(1.0, t));
    // Hermite sigmoid
    f64 t2 = t * t;
    f64 t3 = t2 * t;
    return -2.0 * t3 + 3.0 * t2;
}

// John Hable Uncharted 2 tone mapping
f64 ToneMapper::hable(f64 x) {
    f64 A = 0.15;  // Shoulder strength
    f64 B = 0.50;  // Linear strength
    f64 C = 0.10;  // Linear angle
    f64 D = 0.20;  // Toe strength
    f64 E = 0.02;  // Toe numerator
    f64 F = 0.30;  // Toe denominator

    auto curve = [&](f64 v) -> f64 {
        return ((v * (A * v + C * B) + D * E) / (v * (A * v + B) + D * F)) - E / F;
    };

    f64 white = 11.2;
    return curve(x) / curve(white);
}

// ACES Reference Rendering Transform approximation
f64 ToneMapper::aces_rrt(f64 x) {
    // Attempt to match the full ACES RRT
    // Uses a modified filmic curve with proper shoulder and toe
    f64 a = 0.0245786;
    f64 b = 0.000090537;
    f64 c = 0.983729;
    f64 d = 0.4329510;
    f64 e = 0.238081;

    f64 num = (x * (x + a) - b);
    f64 den = (x * (c * x + d) + e);
    return std::max(num / den, 0.0);
}

f64 ToneMapper::apply_operator(f64 x) const {
    switch (m_settings.mode) {
        case Mode::None:
            return x;
        case Mode::Reinhard:
            return reinhard(x);
        case Mode::ReinhardExtended:
            return reinhard_extended(x, m_settings.peak_nits / m_settings.paper_white);
        case Mode::ACESFilmic:
            return aces_filmic(x);
        case Mode::AgX:
            return agx_base(x);
        case Mode::Hable:
            return hable(x);
        case Mode::ACES_RRT:
            return aces_rrt(x);
        default:
            return x;
    }
}

void ToneMapper::process(f64& r, f64& g, f64& b, f64 a) const {
    if (m_settings.mode == Mode::None) return;

    // Normalize from nits to scene-referred (paper white = 1.0)
    f64 scale = 1.0 / static_cast<f64>(m_settings.paper_white);
    f64 nr = r * scale;
    f64 ng = g * scale;
    f64 nb = b * scale;

    switch (m_settings.lum_mode) {
        case LuminanceMode::PerChannel: {
            nr = apply_operator(nr);
            ng = apply_operator(ng);
            nb = apply_operator(nb);
            break;
        }
        case LuminanceMode::Luminance: {
            // Rec.709 luminance
            f64 lum = 0.2126 * nr + 0.7152 * ng + 0.0722 * nb;
            if (lum <= 0.0) break;
            f64 mapped_lum = apply_operator(lum);
            f64 ratio = mapped_lum / lum;
            nr *= ratio;
            ng *= ratio;
            nb *= ratio;
            break;
        }
        case LuminanceMode::MaxChannel: {
            f64 max_c = std::max({nr, ng, nb});
            if (max_c <= 0.0) break;
            f64 mapped_max = apply_operator(max_c);
            f64 ratio = mapped_max / max_c;
            nr *= ratio;
            ng *= ratio;
            nb *= ratio;
            break;
        }
    }

    // Apply crosstalk (desaturation at high values to prevent color shifts)
    if (m_settings.crosstalk > 0.0f) {
        f64 ct = static_cast<f64>(m_settings.crosstalk);
        f64 avg = (nr + ng + nb) / 3.0;
        nr = nr + ct * (avg - nr);
        ng = ng + ct * (avg - ng);
        nb = nb + ct * (avg - nb);
    }

    // Apply saturation
    if (std::abs(m_settings.saturation - 1.0f) > 1e-6f) {
        f64 sat = static_cast<f64>(m_settings.saturation);
        f64 lum = 0.2126 * nr + 0.7152 * ng + 0.0722 * nb;
        nr = lum + sat * (nr - lum);
        ng = lum + sat * (ng - lum);
        nb = lum + sat * (nb - lum);
    }

    // Clamp output to 0..1
    if (m_settings.clamp_output) {
        nr = std::max(0.0, std::min(1.0, nr));
        ng = std::max(0.0, std::min(1.0, ng));
        nb = std::max(0.0, std::min(1.0, nb));
    }

    r = nr;
    g = ng;
    b = nb;
}

void ToneMapper::process_buffer(f32* rgba, u32 pixel_count) const {
    for (u32 i = 0; i < pixel_count; ++i) {
        f64 r = static_cast<f64>(rgba[i * 4 + 0]);
        f64 g = static_cast<f64>(rgba[i * 4 + 1]);
        f64 b = static_cast<f64>(rgba[i * 4 + 2]);
        f64 a = static_cast<f64>(rgba[i * 4 + 3]);

        process(r, g, b, a);

        rgba[i * 4 + 0] = static_cast<f32>(r);
        rgba[i * 4 + 1] = static_cast<f32>(g);
        rgba[i * 4 + 2] = static_cast<f32>(b);
        // Alpha pass-through
    }
}

// ============================================================================
// GamutMapper implementation
// ============================================================================

GamutMapper::GamutMapper() {
    rebuild_matrices();
}

GamutMapper::GamutMapper(const Settings& settings)
    : m_settings(settings) {
    rebuild_matrices();
}

void GamutMapper::set_settings(const Settings& s) {
    m_settings = s;
    rebuild_matrices();
    on_settings_changed.emit(m_settings);
}

const GamutMapper::Settings& GamutMapper::get_settings() const {
    return m_settings;
}

void GamutMapper::rebuild_matrices() {
    m_src_to_dst = ColorSpaceMatrix::conversion_matrix(m_settings.src_gamut, m_settings.dst_gamut);
    m_dst_to_src = ColorSpaceMatrix::conversion_matrix(m_settings.dst_gamut, m_settings.src_gamut);
}

f64 GamutMapper::compress_channel(f64 value) const {
    // Attempt to compress values beyond threshold toward 1.0
    // Uses a smooth power curve to avoid hard clipping
    if (value <= 0.0) return value;

    f64 threshold = static_cast<f64>(m_settings.threshold);
    f64 limit = static_cast<f64>(m_settings.limit);

    if (value <= threshold) {
        return value;  // Within safe zone, no compression
    }

    if (m_settings.mode == Mode::Clip) {
        return std::min(value, 1.0);
    }

    // Smooth compression: map [threshold, limit] -> [threshold, 1.0]
    f64 excess = value - threshold;
    f64 range = limit - threshold;
    if (range <= 0.0) return std::min(value, 1.0);

    f64 compressed_range = 1.0 - threshold;
    f64 t = excess / range;
    t = std::min(t, 1.0);

    if (m_settings.mode == Mode::SoftClip) {
        // Attempt soft clip with knee
        f64 knee = static_cast<f64>(m_settings.softclip_knee);
        // Attempt parabolic knee
        f64 compressed = threshold + compressed_range * (1.0 - std::pow(1.0 - t, 1.0 / knee));
        return std::min(compressed, 1.0);
    }

    // Default: smooth compression (attempt tanh-like)
    f64 compressed = threshold + compressed_range * (t / (1.0 + t * 0.5));
    return std::min(compressed, 1.0);
}

void GamutMapper::hue_preserving_clip(f64& r, f64& g, f64& b) const {
    // Project out-of-gamut colors toward the achromatic axis
    // while preserving hue (ratio of RGB components)
    f64 lum = 0.2126 * r + 0.7152 * g + 0.0722 * b;

    if (lum <= 0.0) {
        r = g = b = 0.0;
        return;
    }

    // Find the most negative channel
    f64 min_c = std::min({r, g, b});

    if (min_c < 0.0) {
        // Pull negative channels toward achromatic axis
        f64 factor = lum / (lum - min_c);
        r = lum + factor * (r - lum);
        g = lum + factor * (g - lum);
        b = lum + factor * (b - lum);
    }

    // Find the maximum channel
    f64 max_c = std::max({r, g, b});

    if (max_c > 1.0) {
        // Compress channels exceeding 1.0 toward achromatic axis
        f64 factor = (1.0 - lum) / (max_c - lum);
        if (factor > 0.0 && factor < 1.0) {
            r = lum + factor * (r - lum);
            g = lum + factor * (g - lum);
            b = lum + factor * (b - lum);
        }
    }
}

void GamutMapper::map(f64& r, f64& g, f64& b) const {
    // Transform from source to destination gamut
    f64 dr, dg, db;
    m_src_to_dst.transform(r, g, b, dr, dg, db);

    if (m_settings.preserve_hue) {
        hue_preserving_clip(dr, dg, db);
    }

    // Apply per-channel compression
    dr = compress_channel(dr);
    dg = compress_channel(dg);
    db = compress_channel(db);

    r = dr;
    g = dg;
    b = db;
}

void GamutMapper::map_buffer(f32* rgb, u32 pixel_count, u32 stride) const {
    for (u32 i = 0; i < pixel_count; ++i) {
        f64 r = static_cast<f64>(rgb[i * stride + 0]);
        f64 g = static_cast<f64>(rgb[i * stride + 1]);
        f64 b = static_cast<f64>(rgb[i * stride + 2]);

        map(r, g, b);

        rgb[i * stride + 0] = static_cast<f32>(r);
        rgb[i * stride + 1] = static_cast<f32>(g);
        rgb[i * stride + 2] = static_cast<f32>(b);
    }
}

bool GamutMapper::is_in_gamut(f64 r, f64 g, f64 b) const {
    f64 dr, dg, db;
    m_src_to_dst.transform(r, g, b, dr, dg, db);
    constexpr f64 eps = -0.001;
    return (dr >= eps && dr <= 1.001 &&
            dg >= eps && dg <= 1.001 &&
            db >= eps && db <= 1.001);
}

// ============================================================================
// ZoneToneMap implementation
// ============================================================================

ZoneToneMap::ZoneToneMap() {
    reset();
}

ZoneToneMap::ZoneToneMap(const Settings& settings)
    : m_settings(settings) {}

void ZoneToneMap::set_settings(const Settings& s) {
    m_settings = s;
}

const ZoneToneMap::Settings& ZoneToneMap::get_settings() const {
    return m_settings;
}

void ZoneToneMap::set_zone(Zone zone, const ZoneParams& params) {
    u32 idx = static_cast<u32>(zone);
    if (idx < static_cast<u32>(Zone::Count)) {
        m_settings.zones[idx] = params;
        on_zone_changed.emit(zone, params);
    }
}

const ZoneToneMap::ZoneParams& ZoneToneMap::get_zone(Zone zone) const {
    u32 idx = static_cast<u32>(zone);
    return m_settings.zones[idx];
}

void ZoneToneMap::reset() {
    for (auto& z : m_settings.zones) {
        z = ZoneParams{};
    }
    m_settings.falloff = 1.0f;
    m_settings.max_nits = 1000.0f;
    m_settings.enabled = true;
}

f64 ZoneToneMap::smoothstep(f64 edge0, f64 edge1, f64 x) {
    f64 t = (x - edge0) / (edge1 - edge0);
    t = std::max(0.0, std::min(1.0, t));
    return t * t * (3.0 - 2.0 * t);
}

void ZoneToneMap::compute_zone_weights(f64 luminance, f64 weights[6]) const {
    using namespace hdr;
    f64 falloff = static_cast<f64>(m_settings.falloff);

    // Zone boundaries with falloff-adjusted transitions
    f64 b0 = static_cast<f64>(ZONE_BLACK_UPPER);
    f64 b1 = static_cast<f64>(ZONE_DARK_UPPER);
    f64 b2 = static_cast<f64>(ZONE_SHADOW_UPPER);
    f64 b3 = static_cast<f64>(ZONE_LIGHT_UPPER);
    f64 b4 = static_cast<f64>(ZONE_HIGHLIGHT_UPPER);

    // Transition widths scaled by falloff
    f64 tw0 = b0 * 0.5 * falloff;
    f64 tw1 = (b1 - b0) * 0.3 * falloff;
    f64 tw2 = (b2 - b1) * 0.3 * falloff;
    f64 tw3 = (b3 - b2) * 0.3 * falloff;
    f64 tw4 = (b4 - b3) * 0.3 * falloff;

    // Black zone: 0 to b0
    weights[0] = 1.0 - smoothstep(b0 - tw0, b0 + tw0, luminance);

    // Dark zone: b0 to b1
    f64 dark_rise = smoothstep(b0 - tw0, b0 + tw0, luminance);
    f64 dark_fall = 1.0 - smoothstep(b1 - tw1, b1 + tw1, luminance);
    weights[1] = dark_rise * dark_fall;

    // Shadow zone: b1 to b2
    f64 shadow_rise = smoothstep(b1 - tw1, b1 + tw1, luminance);
    f64 shadow_fall = 1.0 - smoothstep(b2 - tw2, b2 + tw2, luminance);
    weights[2] = shadow_rise * shadow_fall;

    // Light zone: b2 to b3
    f64 light_rise = smoothstep(b2 - tw2, b2 + tw2, luminance);
    f64 light_fall = 1.0 - smoothstep(b3 - tw3, b3 + tw3, luminance);
    weights[3] = light_rise * light_fall;

    // Highlight zone: b3 to b4
    f64 hi_rise = smoothstep(b3 - tw3, b3 + tw3, luminance);
    f64 hi_fall = 1.0 - smoothstep(b4 - tw4, b4 + tw4, luminance);
    weights[4] = hi_rise * hi_fall;

    // Specular zone: b4 to 1.0+
    weights[5] = smoothstep(b4 - tw4, b4 + tw4, luminance);

    // Normalize weights so they sum to 1.0
    f64 total = 0.0;
    for (i32 i = 0; i < 6; ++i) total += weights[i];
    if (total > 0.0) {
        for (i32 i = 0; i < 6; ++i) weights[i] /= total;
    }
}

f32 ZoneToneMap::zone_weight(Zone zone, f32 luminance) const {
    f64 weights[6];
    compute_zone_weights(static_cast<f64>(luminance), weights);
    return static_cast<f32>(weights[static_cast<u32>(zone)]);
}

void ZoneToneMap::rgb_to_hsl(f64 r, f64 g, f64 b, f64& h, f64& s, f64& l) {
    f64 max_c = std::max({r, g, b});
    f64 min_c = std::min({r, g, b});
    l = (max_c + min_c) * 0.5;

    if (std::abs(max_c - min_c) < 1e-10) {
        h = s = 0.0;
        return;
    }

    f64 delta = max_c - min_c;
    s = (l > 0.5) ? delta / (2.0 - max_c - min_c) : delta / (max_c + min_c);

    if (max_c == r) {
        h = (g - b) / delta + (g < b ? 6.0 : 0.0);
    } else if (max_c == g) {
        h = (b - r) / delta + 2.0;
    } else {
        h = (r - g) / delta + 4.0;
    }
    h /= 6.0;
}

void ZoneToneMap::hsl_to_rgb(f64 h, f64 s, f64 l, f64& r, f64& g, f64& b) {
    if (s < 1e-10) {
        r = g = b = l;
        return;
    }

    auto hue2rgb = [](f64 p, f64 q, f64 t) -> f64 {
        if (t < 0.0) t += 1.0;
        if (t > 1.0) t -= 1.0;
        if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
        if (t < 1.0 / 2.0) return q;
        if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
        return p;
    };

    f64 q = (l < 0.5) ? l * (1.0 + s) : l + s - l * s;
    f64 p = 2.0 * l - q;

    r = hue2rgb(p, q, h + 1.0 / 3.0);
    g = hue2rgb(p, q, h);
    b = hue2rgb(p, q, h - 1.0 / 3.0);
}

void ZoneToneMap::apply_zone(f64& r, f64& g, f64& b,
                             const ZoneParams& params, f64 weight) const {
    if (weight < 1e-8) return;

    // Exposure (in stops)
    if (std::abs(params.exposure) > 1e-6f) {
        f64 exp_mult = std::pow(2.0, static_cast<f64>(params.exposure) * weight);
        r *= exp_mult;
        g *= exp_mult;
        b *= exp_mult;
    }

    // Contrast around pivot
    if (std::abs(params.contrast - 1.0f) > 1e-6f) {
        f64 contrast = 1.0 + (static_cast<f64>(params.contrast) - 1.0) * weight;
        f64 pivot = static_cast<f64>(params.pivot);
        r = pivot + contrast * (r - pivot);
        g = pivot + contrast * (g - pivot);
        b = pivot + contrast * (b - pivot);
    }

    // Saturation and hue shift (work in HSL)
    bool need_hsl = (std::abs(params.saturation - 1.0f) > 1e-6f ||
                     std::abs(params.hue_shift) > 1e-6f);
    if (need_hsl) {
        f64 h, s, l;
        rgb_to_hsl(r, g, b, h, s, l);

        // Saturation
        if (std::abs(params.saturation - 1.0f) > 1e-6f) {
            f64 sat_mult = 1.0 + (static_cast<f64>(params.saturation) - 1.0) * weight;
            s *= sat_mult;
            s = std::max(0.0, std::min(1.0, s));
        }

        // Hue shift
        if (std::abs(params.hue_shift) > 1e-6f) {
            f64 shift = static_cast<f64>(params.hue_shift) / 360.0 * weight;
            h += shift;
            if (h < 0.0) h += 1.0;
            if (h > 1.0) h -= 1.0;
        }

        hsl_to_rgb(h, s, l, r, g, b);
    }

    // Temperature (warm/cool shift)
    if (std::abs(params.temperature) > 1e-6f) {
        f64 temp = static_cast<f64>(params.temperature) * weight * 0.1;
        r += temp;
        b -= temp;
    }

    // Tint (green/magenta shift)
    if (std::abs(params.tint) > 1e-6f) {
        f64 tint = static_cast<f64>(params.tint) * weight * 0.1;
        g += tint;
    }
}

void ZoneToneMap::process(f64& r, f64& g, f64& b) const {
    if (!m_settings.enabled) return;

    // Compute luminance (Rec.709 coefficients)
    f64 luminance = 0.2126 * r + 0.7152 * g + 0.0722 * b;

    // Normalize luminance to 0..1 range based on max nits
    f64 norm_lum = luminance / static_cast<f64>(m_settings.max_nits);
    norm_lum = std::max(0.0, std::min(1.0, norm_lum));

    // Compute zone weights
    f64 weights[6];
    compute_zone_weights(norm_lum, weights);

    // Apply each zone
    for (u32 i = 0; i < static_cast<u32>(Zone::Count); ++i) {
        apply_zone(r, g, b, m_settings.zones[i], weights[i]);
    }

    // Clamp negatives
    r = std::max(r, 0.0);
    g = std::max(g, 0.0);
    b = std::max(b, 0.0);
}

void ZoneToneMap::process_buffer(f32* rgba, u32 pixel_count) const {
    if (!m_settings.enabled) return;

    for (u32 i = 0; i < pixel_count; ++i) {
        f64 r = static_cast<f64>(rgba[i * 4 + 0]);
        f64 g = static_cast<f64>(rgba[i * 4 + 1]);
        f64 b = static_cast<f64>(rgba[i * 4 + 2]);

        process(r, g, b);

        rgba[i * 4 + 0] = static_cast<f32>(r);
        rgba[i * 4 + 1] = static_cast<f32>(g);
        rgba[i * 4 + 2] = static_cast<f32>(b);
    }
}

// ============================================================================
// HDRAnalyzer implementation
// ============================================================================

HDRAnalyzer::HDRAnalyzer() = default;

u32 HDRAnalyzer::nits_to_bin(f32 nits) {
    // Log-scale mapping: 0.001 nits -> bin 0, 10000 nits -> bin 255
    if (nits <= 0.001f) return 0;
    if (nits >= 10000.0f) return 255;

    // log10(0.001) = -3, log10(10000) = 4, range = 7
    f32 log_nits = std::log10(nits);
    f32 t = (log_nits + 3.0f) / 7.0f;  // Map [-3, 4] to [0, 1]
    u32 bin = static_cast<u32>(t * 255.0f);
    return std::min(bin, 255u);
}

f32 HDRAnalyzer::bin_to_nits(u32 bin) {
    f32 t = static_cast<f32>(bin) / 255.0f;
    f32 log_nits = t * 7.0f - 3.0f;  // Map [0, 1] to [-3, 4]
    return std::pow(10.0f, log_nits);
}

void HDRAnalyzer::compute_light_levels(const f32* rgba, u32 pixel_count,
                                       f32& out_max_cll, f32& out_max_fall) const {
    f64 sum_lum = 0.0;
    f32 max_lum = 0.0f;

    for (u32 i = 0; i < pixel_count; ++i) {
        f32 r = rgba[i * 4 + 0];
        f32 g = rgba[i * 4 + 1];
        f32 b = rgba[i * 4 + 2];

        // Rec.2020 luminance (assuming working in Rec.2020 linear)
        f32 lum = 0.2627f * r + 0.6780f * g + 0.0593f * b;
        lum = std::max(lum, 0.0f);

        max_lum = std::max(max_lum, lum);
        sum_lum += static_cast<f64>(lum);
    }

    out_max_cll = max_lum;
    out_max_fall = (pixel_count > 0) ? static_cast<f32>(sum_lum / pixel_count) : 0.0f;
}

void HDRAnalyzer::compute_nits_histogram(const f32* rgba, u32 pixel_count,
                                         std::array<u32, 256>& histogram) const {
    histogram.fill(0);

    for (u32 i = 0; i < pixel_count; ++i) {
        f32 r = rgba[i * 4 + 0];
        f32 g = rgba[i * 4 + 1];
        f32 b = rgba[i * 4 + 2];

        f32 lum = 0.2627f * r + 0.6780f * g + 0.0593f * b;
        lum = std::max(lum, 0.0f);

        u32 bin = nits_to_bin(lum);
        histogram[bin]++;
    }
}

void HDRAnalyzer::compute_gamut_coverage(const f32* rgba, u32 pixel_count,
                                         ColorSpace src, ColorSpace target,
                                         f32& coverage_pct, u32& oog_count) const {
    Mat3 src_to_target = ColorSpaceMatrix::conversion_matrix(src, target);
    u32 in_gamut = 0;
    oog_count = 0;

    for (u32 i = 0; i < pixel_count; ++i) {
        f64 r = static_cast<f64>(rgba[i * 4 + 0]);
        f64 g = static_cast<f64>(rgba[i * 4 + 1]);
        f64 b = static_cast<f64>(rgba[i * 4 + 2]);

        f64 tr, tg, tb;
        src_to_target.transform(r, g, b, tr, tg, tb);

        constexpr f64 eps = -0.005;
        constexpr f64 upper = 1.005;
        if (tr >= eps && tr <= upper &&
            tg >= eps && tg <= upper &&
            tb >= eps && tb <= upper) {
            in_gamut++;
        } else {
            oog_count++;
        }
    }

    coverage_pct = (pixel_count > 0)
        ? static_cast<f32>(in_gamut) / static_cast<f32>(pixel_count) * 100.0f
        : 0.0f;
}

HDRAnalyzer::AnalysisResult HDRAnalyzer::analyze(const f32* rgba, u32 width, u32 height,
                                                  ColorSpace working_space) const {
    AnalysisResult result;
    u32 pixel_count = width * height;
    result.total_pixels = pixel_count;

    if (pixel_count == 0 || rgba == nullptr) return result;

    // Compute light levels and histogram in a single pass
    result.nits_histogram.fill(0);
    f64 sum_lum = 0.0;
    f32 max_lum = 0.0f;
    f32 min_lum = 1e10f;

    // Collect luminance values for median calculation
    std::vector<f32> luminances;
    luminances.reserve(pixel_count);

    // Zone counters
    std::array<u32, 6> zone_counts = {};

    for (u32 i = 0; i < pixel_count; ++i) {
        f32 r = rgba[i * 4 + 0];
        f32 g = rgba[i * 4 + 1];
        f32 b = rgba[i * 4 + 2];

        // Luminance (Rec.2020 coefficients for HDR content)
        f32 lum = 0.2627f * r + 0.6780f * g + 0.0593f * b;
        lum = std::max(lum, 0.0f);

        max_lum = std::max(max_lum, lum);
        min_lum = std::min(min_lum, lum);
        sum_lum += static_cast<f64>(lum);
        luminances.push_back(lum);

        // Histogram
        u32 bin = nits_to_bin(lum);
        result.nits_histogram[bin]++;

        // Zone classification (normalized to max_nits)
        f32 norm = lum / 1000.0f;  // Approximate; will be refined
        if (norm <= hdr::ZONE_BLACK_UPPER)          zone_counts[0]++;
        else if (norm <= hdr::ZONE_DARK_UPPER)      zone_counts[1]++;
        else if (norm <= hdr::ZONE_SHADOW_UPPER)    zone_counts[2]++;
        else if (norm <= hdr::ZONE_LIGHT_UPPER)     zone_counts[3]++;
        else if (norm <= hdr::ZONE_HIGHLIGHT_UPPER) zone_counts[4]++;
        else                                         zone_counts[5]++;
    }

    result.max_cll = max_lum;
    result.max_fall = static_cast<f32>(sum_lum / pixel_count);
    result.min_nits = min_lum;
    result.avg_nits = result.max_fall;

    // Median
    result.median_nits = static_cast<f32>(
        algo::median(std::span<const f32>(luminances.data(), luminances.size())));

    // Zone percentages
    for (u32 i = 0; i < 6; ++i) {
        result.zone_percentages[i] = static_cast<f32>(zone_counts[i]) /
                                     static_cast<f32>(pixel_count) * 100.0f;
    }

    // Gamut coverage analysis
    compute_gamut_coverage(rgba, pixel_count, working_space, ColorSpace::Rec709,
                           result.rec709_coverage, result.out_of_gamut_pixels);

    u32 dummy_oog;
    compute_gamut_coverage(rgba, pixel_count, working_space, ColorSpace::DCI_P3,
                           result.p3_coverage, dummy_oog);
    compute_gamut_coverage(rgba, pixel_count, working_space, ColorSpace::Rec2020,
                           result.rec2020_coverage, dummy_oog);

    on_analysis_complete.emit(result);
    return result;
}

// ============================================================================
// ACESPipeline implementation
// ============================================================================

ACESPipeline::ACESPipeline()
    : ACESPipeline("ACES Pipeline") {}

ACESPipeline::ACESPipeline(const std::string& name)
    : node_name_(name) {
    add_input({"source", "Source", ValueType::Footage, {}, false, false, true});
    rebuild_pipeline();
}

ACESPipeline::~ACESPipeline() = default;

NodePtr ACESPipeline::copy() const {
    auto node = std::make_shared<ACESPipeline>(node_name_);
    node->set_settings(m_settings);
    return node;
}

void ACESPipeline::value(const NodeValueTable& input_values,
                         const NodeGlobals& globals,
                         NodeValueTable& output) const {
    (void)globals;

    auto source = input_values.get("source._output");
    if (source.is_null()) {
        source = input_values.get("source");
    }

    const auto* source_buffer = std::any_cast<BufferPtr>(&source.data);
    if (!source_buffer || !*source_buffer) {
        return;
    }

    GenerateJobData job_data;
    job_data.input_buffer = *source_buffer;
    Settings settings = m_settings;
    job_data.process_fn = [settings](f32* data, i32 width, i32 height) {
        ACESPipeline pipeline;
        pipeline.set_settings(settings);
        pipeline.process(data, static_cast<u32>(width), static_cast<u32>(height));
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = job_data;
    output.push("_job", NodeValue(ValueType::None, job));
}

void ACESPipeline::set_settings(const Settings& s) {
    m_settings = s;
    m_tone_mapper.set_settings(s.tone_map);
    m_gamut_mapper.set_settings(s.gamut_map);
    m_zone_grade.set_settings(s.zone_grade);
    rebuild_pipeline();
    on_pipeline_changed.emit(m_settings);
}

const ACESPipeline::Settings& ACESPipeline::get_settings() const {
    return m_settings;
}

void ACESPipeline::rebuild_pipeline() {
    m_idt_matrix = get_idt_matrix(m_settings.idt);
    m_odt_matrix = get_odt_matrix(m_settings.odt);
}

ColorSpace ACESPipeline::idt_to_colorspace(IDT idt) const {
    switch (idt) {
        case IDT::sRGB:                      return ColorSpace::sRGB;
        case IDT::Rec709:                    return ColorSpace::Rec709;
        case IDT::Rec2020:                   return ColorSpace::Rec2020;
        case IDT::DCI_P3:                    return ColorSpace::DCI_P3;
        case IDT::ARRI_LogC_EI800:           return ColorSpace::Rec709;
        case IDT::Sony_SLog3_SGamut3:        return ColorSpace::Rec709;
        case IDT::Panasonic_VLog_VGamut:     return ColorSpace::Rec709;
        case IDT::REDWideGamutRGB_Log3G10:   return ColorSpace::Rec2020;
        default:                             return ColorSpace::sRGB;
    }
}

TransferFunction ACESPipeline::idt_to_transfer(IDT idt) const {
    switch (idt) {
        case IDT::sRGB:                      return TransferFunction::sRGB;
        case IDT::Rec709:                    return TransferFunction::sRGB;
        case IDT::Rec2020:                   return TransferFunction::Linear;
        case IDT::DCI_P3:                    return TransferFunction::Gamma22;
        case IDT::ARRI_LogC_EI800:           return TransferFunction::Log;
        case IDT::Sony_SLog3_SGamut3:        return TransferFunction::Log;
        case IDT::Panasonic_VLog_VGamut:     return TransferFunction::Log;
        case IDT::REDWideGamutRGB_Log3G10:   return TransferFunction::Log;
        default:                             return TransferFunction::Linear;
    }
}

TransferFunction ACESPipeline::odt_to_transfer(ODT odt) const {
    switch (odt) {
        case ODT::sRGB:                      return TransferFunction::sRGB;
        case ODT::Rec709_100nits:            return TransferFunction::sRGB;
        case ODT::Rec709_D60sim:             return TransferFunction::sRGB;
        case ODT::P3_D65_48nits:             return TransferFunction::Gamma22;
        case ODT::P3_D65_1000nits_ST2084:    return TransferFunction::PQ;
        case ODT::Rec2020_1000nits_ST2084:   return TransferFunction::PQ;
        case ODT::Rec2020_4000nits_ST2084:   return TransferFunction::PQ;
        case ODT::DCDM:                      return TransferFunction::Gamma22;
        default:                             return TransferFunction::Linear;
    }
}

Mat3 ACESPipeline::get_idt_matrix(IDT idt) const {
    // IDT: input color space -> ACEScg (AP1)
    switch (idt) {
        case IDT::None:
            return Mat3::identity();
        case IDT::sRGB:
        case IDT::Rec709:
            return ColorSpaceMatrix::rec709_to_acescg();
        case IDT::Rec2020:
            return ColorSpaceMatrix::conversion_matrix(ColorSpace::Rec2020, ColorSpace::ACEScg);
        case IDT::DCI_P3:
            return ColorSpaceMatrix::conversion_matrix(ColorSpace::DCI_P3, ColorSpace::ACEScg);
        case IDT::ARRI_LogC_EI800:
            return ColorSpaceMatrix::rec709_to_acescg();
        case IDT::Sony_SLog3_SGamut3:
            return ColorSpaceMatrix::rec709_to_acescg();
        case IDT::Panasonic_VLog_VGamut:
            return ColorSpaceMatrix::rec709_to_acescg();
        case IDT::REDWideGamutRGB_Log3G10:
            return ColorSpaceMatrix::conversion_matrix(ColorSpace::Rec2020, ColorSpace::ACEScg);
        default:
            return Mat3::identity();
    }
}

Mat3 ACESPipeline::get_odt_matrix(ODT odt) const {
    // ODT: ACEScg (AP1) -> output color space
    switch (odt) {
        case ODT::None:
            return Mat3::identity();
        case ODT::sRGB:
        case ODT::Rec709_100nits:
        case ODT::Rec709_D60sim:
            return ColorSpaceMatrix::acescg_to_rec709();
        case ODT::P3_D65_48nits:
        case ODT::P3_D65_1000nits_ST2084:
            return ColorSpaceMatrix::conversion_matrix(ColorSpace::ACEScg, ColorSpace::DCI_P3);
        case ODT::Rec2020_1000nits_ST2084:
        case ODT::Rec2020_4000nits_ST2084:
            return ColorSpaceMatrix::conversion_matrix(ColorSpace::ACEScg, ColorSpace::Rec2020);
        case ODT::DCDM:
            return ColorSpaceMatrix::rgb_to_xyz(ColorSpace::ACEScg);
        default:
            return Mat3::identity();
    }
}

void ACESPipeline::apply_idt(f32* rgba, u32 pixel_count) {
    TransferFunction tf = idt_to_transfer(m_settings.idt);

    for (u32 i = 0; i < pixel_count; ++i) {
        f64 r = static_cast<f64>(rgba[i * 4 + 0]);
        f64 g = static_cast<f64>(rgba[i * 4 + 1]);
        f64 b = static_cast<f64>(rgba[i * 4 + 2]);

        // Linearize (decode transfer function)
        TransferFunctions::decode_rgb(tf, r, g, b);

        // Convert to ACEScg
        f64 ar, ag, ab;
        m_idt_matrix.transform(r, g, b, ar, ag, ab);

        rgba[i * 4 + 0] = static_cast<f32>(ar);
        rgba[i * 4 + 1] = static_cast<f32>(ag);
        rgba[i * 4 + 2] = static_cast<f32>(ab);
    }
}

void ACESPipeline::apply_exposure(f32* rgba, u32 pixel_count) {
    if (std::abs(m_settings.exposure_bias) < 1e-6f) return;

    f32 mult = std::pow(2.0f, m_settings.exposure_bias);
    for (u32 i = 0; i < pixel_count; ++i) {
        rgba[i * 4 + 0] *= mult;
        rgba[i * 4 + 1] *= mult;
        rgba[i * 4 + 2] *= mult;
    }
}

void ACESPipeline::apply_look(f32* rgba, u32 pixel_count) {
    // Zone-based HDR grading (look transform)
    m_zone_grade.process_buffer(rgba, pixel_count);
}

void ACESPipeline::apply_rrt(f32* rgba, u32 pixel_count) {
    if (!m_settings.apply_rrt) return;

    // Apply ACES RRT (Reference Rendering Transform)
    // This maps scene-referred ACEScg to display-referred
    m_tone_mapper.process_buffer(rgba, pixel_count);

    // Apply gamut compression if enabled
    if (m_settings.gamut_compress) {
        m_gamut_mapper.map_buffer(rgba, pixel_count, 4);
    }
}

void ACESPipeline::apply_odt(f32* rgba, u32 pixel_count) {
    TransferFunction tf = odt_to_transfer(m_settings.odt);

    for (u32 i = 0; i < pixel_count; ++i) {
        f64 r = static_cast<f64>(rgba[i * 4 + 0]);
        f64 g = static_cast<f64>(rgba[i * 4 + 1]);
        f64 b = static_cast<f64>(rgba[i * 4 + 2]);

        // Convert from ACEScg to output color space
        f64 outr, outg, outb;
        m_odt_matrix.transform(r, g, b, outr, outg, outb);

        // Apply output transfer function (encode)
        TransferFunctions::encode_rgb(tf, outr, outg, outb);

        // Clamp to valid range
        outr = std::max(0.0, std::min(1.0, outr));
        outg = std::max(0.0, std::min(1.0, outg));
        outb = std::max(0.0, std::min(1.0, outb));

        rgba[i * 4 + 0] = static_cast<f32>(outr);
        rgba[i * 4 + 1] = static_cast<f32>(outg);
        rgba[i * 4 + 2] = static_cast<f32>(outb);
    }
}

void ACESPipeline::process(f32* rgba, u32 width, u32 height) {
    u32 pixel_count = width * height;
    if (pixel_count == 0 || rgba == nullptr) return;

    // Full ACES pipeline:
    // 1. IDT: Input -> ACEScg (linearize + color space transform)
    apply_idt(rgba, pixel_count);

    // 2. Exposure adjustment
    apply_exposure(rgba, pixel_count);

    // 3. Look transform (zone-based grading)
    apply_look(rgba, pixel_count);

    // 4. RRT: Reference Rendering Transform (tone mapping + gamut compression)
    apply_rrt(rgba, pixel_count);

    // 5. ODT: ACEScg -> Output (color space transform + encode transfer function)
    apply_odt(rgba, pixel_count);
}

HDRAnalyzer::AnalysisResult ACESPipeline::analyze_at_stage(
        const f32* rgba, u32 pixel_count,
        const std::string& stage) const {
    // Create a temporary copy to process up to the requested stage
    std::vector<f32> temp(pixel_count * 4);
    std::memcpy(temp.data(), rgba, pixel_count * 4 * sizeof(f32));

    // Process stages up to the requested point
    auto* self = const_cast<ACESPipeline*>(this);

    if (stage == "idt") {
        self->apply_idt(temp.data(), pixel_count);
    } else if (stage == "exposure") {
        self->apply_idt(temp.data(), pixel_count);
        self->apply_exposure(temp.data(), pixel_count);
    } else if (stage == "look") {
        self->apply_idt(temp.data(), pixel_count);
        self->apply_exposure(temp.data(), pixel_count);
        self->apply_look(temp.data(), pixel_count);
    } else if (stage == "rrt") {
        self->apply_idt(temp.data(), pixel_count);
        self->apply_exposure(temp.data(), pixel_count);
        self->apply_look(temp.data(), pixel_count);
        self->apply_rrt(temp.data(), pixel_count);
    } else if (stage == "output") {
        self->apply_idt(temp.data(), pixel_count);
        self->apply_exposure(temp.data(), pixel_count);
        self->apply_look(temp.data(), pixel_count);
        self->apply_rrt(temp.data(), pixel_count);
        self->apply_odt(temp.data(), pixel_count);
    }
    // stage == "input" -> analyze raw input (no processing)

    return m_analyzer.analyze(temp.data(), pixel_count, 1, ColorSpace::ACEScg);
}
} // namespace hola
