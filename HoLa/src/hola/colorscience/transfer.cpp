// hola/colorscience/transfer.cpp - Transfer function implementations
#include "hola/colorscience/transfer.h"
#include <cmath>
#include <algorithm>

namespace hola::color {

// --- sRGB ---
static f32 srgb_oetf(f32 v) {
    if (v <= 0.0031308f)
        return v * 12.92f;
    return 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
}

static f32 srgb_eotf(f32 v) {
    if (v <= 0.04045f)
        return v / 12.92f;
    return std::pow((v + 0.055f) / 1.055f, 2.4f);
}

// --- Gamma 2.2 ---
static f32 gamma22_oetf(f32 v) {
    return (v >= 0.0f) ? std::pow(v, 1.0f / 2.2f) : 0.0f;
}

static f32 gamma22_eotf(f32 v) {
    return (v >= 0.0f) ? std::pow(v, 2.2f) : 0.0f;
}

// --- Gamma 2.6 ---
static f32 gamma26_oetf(f32 v) {
    return (v >= 0.0f) ? std::pow(v, 1.0f / 2.6f) : 0.0f;
}

static f32 gamma26_eotf(f32 v) {
    return (v >= 0.0f) ? std::pow(v, 2.6f) : 0.0f;
}

// --- PQ (ST 2084) ---
static constexpr f32 pq_m1 = 0.1593017578125f;    // 2610/16384
static constexpr f32 pq_m2 = 78.84375f;            // 2523/32 * 128
static constexpr f32 pq_c1 = 0.8359375f;           // 3424/4096
static constexpr f32 pq_c2 = 18.8515625f;          // 2413/128
static constexpr f32 pq_c3 = 18.6875f;             // 2392/128

static f32 pq_oetf(f32 v) {
    // v is linear light normalized to [0, 10000] nits mapped to [0, 1]
    if (v <= 0.0f) return 0.0f;
    f32 ym1 = std::pow(v, pq_m1);
    return std::pow((pq_c1 + pq_c2 * ym1) / (1.0f + pq_c3 * ym1), pq_m2);
}

static f32 pq_eotf(f32 v) {
    if (v <= 0.0f) return 0.0f;
    f32 vp = std::pow(v, 1.0f / pq_m2);
    f32 num = std::max(vp - pq_c1, 0.0f);
    f32 den = pq_c2 - pq_c3 * vp;
    if (den <= 0.0f) return 0.0f;
    return std::pow(num / den, 1.0f / pq_m1);
}

// --- HLG (BT.2100) ---
static constexpr f32 hlg_a = 0.17883277f;
static constexpr f32 hlg_b = 0.28466892f;  // 1 - 4*a
static constexpr f32 hlg_c = 0.55991073f;  // 0.5 - a*ln(4*a)

static f32 hlg_oetf(f32 v) {
    if (v <= 0.0f) return 0.0f;
    if (v <= 1.0f / 12.0f)
        return std::sqrt(3.0f * v);
    return hlg_a * std::log(12.0f * v - hlg_b) + hlg_c;
}

static f32 hlg_eotf(f32 v) {
    if (v <= 0.0f) return 0.0f;
    if (v <= 0.5f)
        return (v * v) / 3.0f;
    return (std::exp((v - hlg_c) / hlg_a) + hlg_b) / 12.0f;
}

// --- Generic Log (ARRI LogC style fallback) ---
static constexpr f32 log_c_cut = 0.010591f;
static constexpr f32 log_c_a = 5.555556f;
static constexpr f32 log_c_b = 0.052272f;
static constexpr f32 log_c_c = 0.247190f;
static constexpr f32 log_c_d = 0.385537f;
static constexpr f32 log_c_e = 5.367655f;
static constexpr f32 log_c_f = 0.092809f;

static f32 log_oetf(f32 v) {
    if (v <= log_c_cut) {
        return log_c_e * v + log_c_f;
    }
    return log_c_c * std::log10(log_c_a * v + log_c_b) + log_c_d;
}

static f32 log_eotf(f32 v) {
    const f32 encoded_cut = log_c_e * log_c_cut + log_c_f;
    if (v <= encoded_cut) {
        return (v - log_c_f) / log_c_e;
    }
    return (std::pow(10.0f, (v - log_c_d) / log_c_c) - log_c_b) / log_c_a;
}

f32 apply_oetf(f32 linear, TransferFunction tf) {
    switch (tf) {
        case TransferFunction::Linear: return linear;
        case TransferFunction::sRGB:   return srgb_oetf(linear);
        case TransferFunction::Gamma22: return gamma22_oetf(linear);
        case TransferFunction::Gamma26: return gamma26_oetf(linear);
        case TransferFunction::PQ:     return pq_oetf(linear);
        case TransferFunction::HLG:    return hlg_oetf(linear);
        case TransferFunction::Log:    return log_oetf(linear);
        default: return linear;
    }
}

f32 apply_eotf(f32 encoded, TransferFunction tf) {
    switch (tf) {
        case TransferFunction::Linear: return encoded;
        case TransferFunction::sRGB:   return srgb_eotf(encoded);
        case TransferFunction::Gamma22: return gamma22_eotf(encoded);
        case TransferFunction::Gamma26: return gamma26_eotf(encoded);
        case TransferFunction::PQ:     return pq_eotf(encoded);
        case TransferFunction::HLG:    return hlg_eotf(encoded);
        case TransferFunction::Log:    return log_eotf(encoded);
        default: return encoded;
    }
}

void apply_oetf_batch(f32* data, i32 count, TransferFunction tf) {
    for (i32 i = 0; i < count; ++i)
        data[i] = apply_oetf(data[i], tf);
}

void apply_eotf_batch(f32* data, i32 count, TransferFunction tf) {
    for (i32 i = 0; i < count; ++i)
        data[i] = apply_eotf(data[i], tf);
}

} // namespace hola::color
