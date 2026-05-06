// hola/dsp/parametric_eq.h - 10-band parametric equalizer
#pragma once

#include "hola/dsp/filter.h"
#include "hola/dsp/audio_buffer.h"
#include "hola/core/status.h"
#include <vector>
#include <array>

namespace hola::dsp {

struct EqBand {
    enum class Type { LowShelf, HighShelf, Peak, LowPass, HighPass, Notch } type = Type::Peak;
    f64 frequency = 1000.0;
    f64 gain_db = 0.0;
    f64 q = 1.0;
    bool enabled = true;
};

class ParametricEQ {
public:
    static constexpr i32 MAX_BANDS = 10;

    explicit ParametricEQ(i32 sample_rate = 48000, i32 channels = 2);

    // Band management
    void set_band(i32 index, const EqBand& band);
    const EqBand& band(i32 index) const;
    void set_band_enabled(i32 index, bool enabled);
    i32 band_count() const { return static_cast<i32>(bands_.size()); }

    // Add/remove bands
    void add_band(EqBand band);
    void remove_band(i32 index);

    // Process audio in-place
    Result<void> process(AudioBuffer& buffer);

    // Get frequency response (magnitude in dB at given frequencies)
    std::vector<f32> frequency_response(const std::vector<f32>& frequencies) const;

    // Reset filter states
    void reset();

    // Presets
    static std::vector<EqBand> preset_flat();
    static std::vector<EqBand> preset_vocal_presence();
    static std::vector<EqBand> preset_bass_boost();
    static std::vector<EqBand> preset_high_cut();

private:
    i32 sample_rate_;
    i32 channels_;
    std::vector<EqBand> bands_;

    // Per-band, per-channel filter state
    struct FilterState {
        BiquadFilter filter;
        FilterState() : filter(BiquadCoeffs{}) {}
    };
    std::vector<std::vector<FilterState>> states_; // [band][channel]

    void rebuild_coefficients(i32 band_index);
};

} // namespace hola::dsp
