// hola/dsp/filter.h - biquad audio filters (Audio EQ Cookbook)
#pragma once

#include "hola/dsp/audio_buffer.h"

namespace hola::dsp {

struct BiquadCoeffs {
    f64 b0 = 1.0, b1 = 0.0, b2 = 0.0;
    f64 a1 = 0.0, a2 = 0.0;
    // a0 is normalized to 1.0
};

BiquadCoeffs design_lowpass(f64 sample_rate, f64 cutoff_hz, f64 q = 0.707);
BiquadCoeffs design_highpass(f64 sample_rate, f64 cutoff_hz, f64 q = 0.707);
BiquadCoeffs design_bandpass(f64 sample_rate, f64 center_hz, f64 q = 1.0);
BiquadCoeffs design_notch(f64 sample_rate, f64 center_hz, f64 q = 1.0);
BiquadCoeffs design_peak_eq(f64 sample_rate, f64 center_hz, f64 gain_db, f64 q = 1.0);
BiquadCoeffs design_low_shelf(f64 sample_rate, f64 cutoff_hz, f64 gain_db, f64 q = 0.707);
BiquadCoeffs design_high_shelf(f64 sample_rate, f64 cutoff_hz, f64 gain_db, f64 q = 0.707);

class BiquadFilter {
public:
    explicit BiquadFilter(const BiquadCoeffs& coeffs);

    f32 process(f32 input);
    void process_buffer(f32* data, i32 count);
    void reset();
    void set_coeffs(const BiquadCoeffs& coeffs);

private:
    BiquadCoeffs coeffs_;
    f64 z1_ = 0.0, z2_ = 0.0; // transposed direct form II state
};

Result<void> apply_filter(AudioBuffer& buffer, const BiquadCoeffs& coeffs);

} // namespace hola::dsp
