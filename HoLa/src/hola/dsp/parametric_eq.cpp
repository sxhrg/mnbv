// hola/dsp/parametric_eq.cpp - 10-band parametric equalizer implementation
#include "hola/dsp/parametric_eq.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <complex>
#include <algorithm>

namespace hola::dsp {

using namespace hola;

// Build biquad coefficients for a given EqBand
static BiquadCoeffs coeffs_for_band(const EqBand& band, i32 sample_rate) {
    f64 sr = static_cast<f64>(sample_rate);
    switch (band.type) {
        case EqBand::Type::LowShelf:
            return design_low_shelf(sr, band.frequency, band.gain_db, band.q);
        case EqBand::Type::HighShelf:
            return design_high_shelf(sr, band.frequency, band.gain_db, band.q);
        case EqBand::Type::Peak:
            return design_peak_eq(sr, band.frequency, band.gain_db, band.q);
        case EqBand::Type::LowPass:
            return design_lowpass(sr, band.frequency, band.q);
        case EqBand::Type::HighPass:
            return design_highpass(sr, band.frequency, band.q);
        case EqBand::Type::Notch:
            return design_notch(sr, band.frequency, band.q);
    }
    return BiquadCoeffs{};
}

ParametricEQ::ParametricEQ(i32 sample_rate, i32 channels)
    : sample_rate_(sample_rate), channels_(channels) {}

void ParametricEQ::set_band(i32 index, const EqBand& band) {
    if (index < 0 || index >= static_cast<i32>(bands_.size())) return;
    bands_[index] = band;
    rebuild_coefficients(index);
}

const EqBand& ParametricEQ::band(i32 index) const {
    return bands_[index];
}

void ParametricEQ::set_band_enabled(i32 index, bool enabled) {
    if (index < 0 || index >= static_cast<i32>(bands_.size())) return;
    bands_[index].enabled = enabled;
}

void ParametricEQ::add_band(EqBand band) {
    if (static_cast<i32>(bands_.size()) >= MAX_BANDS) return;
    bands_.push_back(band);
    // Create filter states for this band (one per channel)
    states_.emplace_back();
    auto& band_states = states_.back();
    band_states.resize(channels_);
    rebuild_coefficients(static_cast<i32>(bands_.size()) - 1);
}

void ParametricEQ::remove_band(i32 index) {
    if (index < 0 || index >= static_cast<i32>(bands_.size())) return;
    bands_.erase(bands_.begin() + index);
    states_.erase(states_.begin() + index);
}

Result<void> ParametricEQ::process(AudioBuffer& buffer) {
    i32 ch = buffer.channels();
    i32 n = buffer.sample_count();
    if (ch <= 0 || n <= 0) {
        return Status::invalid_argument("Empty buffer", "dsp");
    }

    f32* data = buffer.data();

    for (i32 b = 0; b < static_cast<i32>(bands_.size()); ++b) {
        if (!bands_[b].enabled) continue;

        for (i32 c = 0; c < ch && c < channels_; ++c) {
            auto& filt = states_[b][c].filter;
            for (i32 i = 0; i < n; ++i) {
                i32 idx = i * ch + c;
                data[idx] = filt.process(data[idx]);
            }
        }
    }
    return {};
}

std::vector<f32> ParametricEQ::frequency_response(const std::vector<f32>& frequencies) const {
    std::vector<f32> response(frequencies.size(), 0.0f);

    for (size_t fi = 0; fi < frequencies.size(); ++fi) {
        f64 total_mag_db = 0.0;
        f64 w = algo::two_pi * static_cast<f64>(frequencies[fi]) / static_cast<f64>(sample_rate_);

        for (i32 b = 0; b < static_cast<i32>(bands_.size()); ++b) {
            if (!bands_[b].enabled) continue;

            BiquadCoeffs c = coeffs_for_band(bands_[b], sample_rate_);

            // Evaluate H(z) at z = e^(jw)
            // H(z) = (b0 + b1*z^-1 + b2*z^-2) / (1 + a1*z^-1 + a2*z^-2)
            std::complex<f64> z1 = std::polar(1.0, -w);       // z^-1
            std::complex<f64> z2 = std::polar(1.0, -2.0 * w); // z^-2

            std::complex<f64> num = c.b0 + c.b1 * z1 + c.b2 * z2;
            std::complex<f64> den = 1.0 + c.a1 * z1 + c.a2 * z2;

            f64 mag = std::abs(num / den);
            f64 mag_db = 20.0 * std::log10(std::max(mag, 1e-12));
            total_mag_db += mag_db;
        }

        response[fi] = static_cast<f32>(total_mag_db);
    }
    return response;
}

void ParametricEQ::reset() {
    for (auto& band_states : states_) {
        for (auto& fs : band_states) {
            fs.filter.reset();
        }
    }
}

void ParametricEQ::rebuild_coefficients(i32 band_index) {
    if (band_index < 0 || band_index >= static_cast<i32>(bands_.size())) return;

    BiquadCoeffs c = coeffs_for_band(bands_[band_index], sample_rate_);

    // Ensure states vector is properly sized
    if (band_index >= static_cast<i32>(states_.size())) {
        states_.resize(band_index + 1);
    }
    if (static_cast<i32>(states_[band_index].size()) < channels_) {
        states_[band_index].resize(channels_);
    }

    for (auto& fs : states_[band_index]) {
        fs.filter.set_coeffs(c);
    }
}

// --- Presets ---

std::vector<EqBand> ParametricEQ::preset_flat() {
    // 10 bands, all at 0 dB gain
    std::vector<EqBand> bands;
    f64 freqs[] = {31.0, 62.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0};
    for (i32 i = 0; i < 10; ++i) {
        EqBand b;
        b.type = EqBand::Type::Peak;
        b.frequency = freqs[i];
        b.gain_db = 0.0;
        b.q = 1.0;
        b.enabled = true;
        bands.push_back(b);
    }
    return bands;
}

std::vector<EqBand> ParametricEQ::preset_vocal_presence() {
    std::vector<EqBand> bands;
    // High-pass to remove rumble
    EqBand hp;
    hp.type = EqBand::Type::HighPass;
    hp.frequency = 80.0;
    hp.q = 0.707;
    bands.push_back(hp);
    // Cut mud around 250 Hz
    EqBand cut;
    cut.type = EqBand::Type::Peak;
    cut.frequency = 250.0;
    cut.gain_db = -3.0;
    cut.q = 1.0;
    bands.push_back(cut);
    // Presence boost at 3 kHz
    EqBand pres;
    pres.type = EqBand::Type::Peak;
    pres.frequency = 3000.0;
    pres.gain_db = 4.0;
    pres.q = 1.2;
    bands.push_back(pres);
    // Air at 12 kHz
    EqBand air;
    air.type = EqBand::Type::HighShelf;
    air.frequency = 12000.0;
    air.gain_db = 2.0;
    air.q = 0.707;
    bands.push_back(air);
    return bands;
}

std::vector<EqBand> ParametricEQ::preset_bass_boost() {
    std::vector<EqBand> bands;
    // Low shelf boost
    EqBand ls;
    ls.type = EqBand::Type::LowShelf;
    ls.frequency = 100.0;
    ls.gain_db = 8.0;
    ls.q = 0.707;
    bands.push_back(ls);
    // Peak at 60 Hz
    EqBand pk;
    pk.type = EqBand::Type::Peak;
    pk.frequency = 60.0;
    pk.gain_db = 6.0;
    pk.q = 0.8;
    bands.push_back(pk);
    // Slight cut at 300 Hz to reduce muddiness
    EqBand cut;
    cut.type = EqBand::Type::Peak;
    cut.frequency = 300.0;
    cut.gain_db = -2.0;
    cut.q = 1.0;
    bands.push_back(cut);
    return bands;
}

std::vector<EqBand> ParametricEQ::preset_high_cut() {
    std::vector<EqBand> bands;
    // Gentle high shelf cut
    EqBand hs;
    hs.type = EqBand::Type::HighShelf;
    hs.frequency = 8000.0;
    hs.gain_db = -6.0;
    hs.q = 0.707;
    bands.push_back(hs);
    // Low-pass at 12 kHz
    EqBand lp;
    lp.type = EqBand::Type::LowPass;
    lp.frequency = 12000.0;
    lp.q = 0.707;
    bands.push_back(lp);
    return bands;
}

} // namespace hola::dsp
