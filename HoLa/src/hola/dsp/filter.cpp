// hola/dsp/filter.cpp - biquad filter implementation (Audio EQ Cookbook)
#include "hola/dsp/filter.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <vector>

namespace hola::dsp {

using namespace hola;

// Helper: compute common intermediate values
static void biquad_intermediates(f64 sample_rate, f64 freq_hz, f64 q,
                                 f64& w0, f64& cos_w0, f64& sin_w0, f64& alpha) {
    w0 = algo::two_pi * freq_hz / sample_rate;
    cos_w0 = std::cos(w0);
    sin_w0 = std::sin(w0);
    alpha = sin_w0 / (2.0 * q);
}

static BiquadCoeffs normalize(f64 b0, f64 b1, f64 b2, f64 a0, f64 a1, f64 a2) {
    BiquadCoeffs c;
    f64 inv_a0 = 1.0 / a0;
    c.b0 = b0 * inv_a0;
    c.b1 = b1 * inv_a0;
    c.b2 = b2 * inv_a0;
    c.a1 = a1 * inv_a0;
    c.a2 = a2 * inv_a0;
    return c;
}

BiquadCoeffs design_lowpass(f64 sample_rate, f64 cutoff_hz, f64 q) {
    f64 w0, cos_w0, sin_w0, alpha;
    biquad_intermediates(sample_rate, cutoff_hz, q, w0, cos_w0, sin_w0, alpha);
    f64 b0 = (1.0 - cos_w0) / 2.0;
    f64 b1 = 1.0 - cos_w0;
    f64 b2 = (1.0 - cos_w0) / 2.0;
    f64 a0 = 1.0 + alpha;
    f64 a1 = -2.0 * cos_w0;
    f64 a2 = 1.0 - alpha;
    return normalize(b0, b1, b2, a0, a1, a2);
}

BiquadCoeffs design_highpass(f64 sample_rate, f64 cutoff_hz, f64 q) {
    f64 w0, cos_w0, sin_w0, alpha;
    biquad_intermediates(sample_rate, cutoff_hz, q, w0, cos_w0, sin_w0, alpha);
    f64 b0 = (1.0 + cos_w0) / 2.0;
    f64 b1 = -(1.0 + cos_w0);
    f64 b2 = (1.0 + cos_w0) / 2.0;
    f64 a0 = 1.0 + alpha;
    f64 a1 = -2.0 * cos_w0;
    f64 a2 = 1.0 - alpha;
    return normalize(b0, b1, b2, a0, a1, a2);
}

BiquadCoeffs design_bandpass(f64 sample_rate, f64 center_hz, f64 q) {
    f64 w0, cos_w0, sin_w0, alpha;
    biquad_intermediates(sample_rate, center_hz, q, w0, cos_w0, sin_w0, alpha);
    f64 b0 = alpha;
    f64 b1 = 0.0;
    f64 b2 = -alpha;
    f64 a0 = 1.0 + alpha;
    f64 a1 = -2.0 * cos_w0;
    f64 a2 = 1.0 - alpha;
    return normalize(b0, b1, b2, a0, a1, a2);
}

BiquadCoeffs design_notch(f64 sample_rate, f64 center_hz, f64 q) {
    f64 w0, cos_w0, sin_w0, alpha;
    biquad_intermediates(sample_rate, center_hz, q, w0, cos_w0, sin_w0, alpha);
    f64 b0 = 1.0;
    f64 b1 = -2.0 * cos_w0;
    f64 b2 = 1.0;
    f64 a0 = 1.0 + alpha;
    f64 a1 = -2.0 * cos_w0;
    f64 a2 = 1.0 - alpha;
    return normalize(b0, b1, b2, a0, a1, a2);
}

BiquadCoeffs design_peak_eq(f64 sample_rate, f64 center_hz, f64 gain_db, f64 q) {
    f64 w0, cos_w0, sin_w0, alpha;
    biquad_intermediates(sample_rate, center_hz, q, w0, cos_w0, sin_w0, alpha);
    f64 A = std::pow(10.0, gain_db / 40.0);
    f64 b0 = 1.0 + alpha * A;
    f64 b1 = -2.0 * cos_w0;
    f64 b2 = 1.0 - alpha * A;
    f64 a0 = 1.0 + alpha / A;
    f64 a1 = -2.0 * cos_w0;
    f64 a2 = 1.0 - alpha / A;
    return normalize(b0, b1, b2, a0, a1, a2);
}

BiquadCoeffs design_low_shelf(f64 sample_rate, f64 cutoff_hz, f64 gain_db, f64 q) {
    f64 w0, cos_w0, sin_w0, alpha;
    biquad_intermediates(sample_rate, cutoff_hz, q, w0, cos_w0, sin_w0, alpha);
    f64 A = std::pow(10.0, gain_db / 40.0);
    f64 two_sqrt_A_alpha = 2.0 * std::sqrt(A) * alpha;
    f64 b0 = A * ((A + 1.0) - (A - 1.0) * cos_w0 + two_sqrt_A_alpha);
    f64 b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cos_w0);
    f64 b2 = A * ((A + 1.0) - (A - 1.0) * cos_w0 - two_sqrt_A_alpha);
    f64 a0 = (A + 1.0) + (A - 1.0) * cos_w0 + two_sqrt_A_alpha;
    f64 a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cos_w0);
    f64 a2 = (A + 1.0) + (A - 1.0) * cos_w0 - two_sqrt_A_alpha;
    return normalize(b0, b1, b2, a0, a1, a2);
}

BiquadCoeffs design_high_shelf(f64 sample_rate, f64 cutoff_hz, f64 gain_db, f64 q) {
    f64 w0, cos_w0, sin_w0, alpha;
    biquad_intermediates(sample_rate, cutoff_hz, q, w0, cos_w0, sin_w0, alpha);
    f64 A = std::pow(10.0, gain_db / 40.0);
    f64 two_sqrt_A_alpha = 2.0 * std::sqrt(A) * alpha;
    f64 b0 = A * ((A + 1.0) + (A - 1.0) * cos_w0 + two_sqrt_A_alpha);
    f64 b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cos_w0);
    f64 b2 = A * ((A + 1.0) + (A - 1.0) * cos_w0 - two_sqrt_A_alpha);
    f64 a0 = (A + 1.0) - (A - 1.0) * cos_w0 + two_sqrt_A_alpha;
    f64 a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cos_w0);
    f64 a2 = (A + 1.0) - (A - 1.0) * cos_w0 - two_sqrt_A_alpha;
    return normalize(b0, b1, b2, a0, a1, a2);
}

// --- BiquadFilter ---

BiquadFilter::BiquadFilter(const BiquadCoeffs& coeffs) : coeffs_(coeffs) {}

f32 BiquadFilter::process(f32 input) {
    // Transposed Direct Form II
    f64 x = static_cast<f64>(input);
    f64 y = coeffs_.b0 * x + z1_;
    z1_ = coeffs_.b1 * x - coeffs_.a1 * y + z2_;
    z2_ = coeffs_.b2 * x - coeffs_.a2 * y;
    return static_cast<f32>(y);
}

void BiquadFilter::process_buffer(f32* data, i32 count) {
    for (i32 i = 0; i < count; ++i) {
        data[i] = process(data[i]);
    }
}

void BiquadFilter::reset() {
    z1_ = 0.0;
    z2_ = 0.0;
}

void BiquadFilter::set_coeffs(const BiquadCoeffs& coeffs) {
    coeffs_ = coeffs;
}

Result<void> apply_filter(AudioBuffer& buffer, const BiquadCoeffs& coeffs) {
    i32 ch_count = buffer.channels();
    i32 n = buffer.sample_count();
    if (ch_count <= 0 || n <= 0) {
        return Status::invalid_argument("Empty buffer", "dsp");
    }

    // One filter per channel to maintain independent state
    std::vector<BiquadFilter> filters(ch_count, BiquadFilter(coeffs));

    f32* data = buffer.data();
    for (i32 i = 0; i < n; ++i) {
        for (i32 ch = 0; ch < ch_count; ++ch) {
            i32 idx = i * ch_count + ch;
            data[idx] = filters[ch].process(data[idx]);
        }
    }
    return {};
}

} // namespace hola::dsp
