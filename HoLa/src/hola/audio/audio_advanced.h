#pragma once

#include "hola/core/types.h"
#include "hola/dsp/filter.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace hola {

namespace fx {

enum class BiquadType : i32 {
    LowPass = 0,
    HighPass,
    BandPass,
    Notch,
    PeakEq,
    LowShelf,
    HighShelf,
};

struct BiquadCoeffs {
    f64 b0 = 1.0;
    f64 b1 = 0.0;
    f64 b2 = 0.0;
    f64 a0 = 1.0;
    f64 a1 = 0.0;
    f64 a2 = 0.0;
};

inline BiquadCoeffs from_dsp(const dsp::BiquadCoeffs& coeffs) {
    return BiquadCoeffs{
        coeffs.b0,
        coeffs.b1,
        coeffs.b2,
        1.0,
        coeffs.a1,
        coeffs.a2,
    };
}

inline BiquadCoeffs biquad_calc(BiquadType type,
                                f64 sample_rate,
                                f64 frequency_hz,
                                f64 q,
                                f64 gain_db) {
    switch (type) {
    case BiquadType::LowPass:
        return from_dsp(dsp::design_lowpass(sample_rate, frequency_hz, q));
    case BiquadType::HighPass:
        return from_dsp(dsp::design_highpass(sample_rate, frequency_hz, q));
    case BiquadType::BandPass:
        return from_dsp(dsp::design_bandpass(sample_rate, frequency_hz, q));
    case BiquadType::Notch:
        return from_dsp(dsp::design_notch(sample_rate, frequency_hz, q));
    case BiquadType::PeakEq:
        return from_dsp(dsp::design_peak_eq(sample_rate, frequency_hz, gain_db, q));
    case BiquadType::LowShelf:
        return from_dsp(dsp::design_low_shelf(sample_rate, frequency_hz, gain_db, q));
    case BiquadType::HighShelf:
        return from_dsp(dsp::design_high_shelf(sample_rate, frequency_hz, gain_db, q));
    }
    return {};
}

struct BiquadState {
    f64 z1 = 0.0;
    f64 z2 = 0.0;

    void reset() {
        z1 = 0.0;
        z2 = 0.0;
    }

    f64 process(const BiquadCoeffs& coeffs, f64 input) {
        const f64 output = coeffs.b0 * input + z1;
        z1 = coeffs.b1 * input - coeffs.a1 * output + z2;
        z2 = coeffs.b2 * input - coeffs.a2 * output;
        return output;
    }
};

} // namespace fx

enum class WindowType : i32 {
    Rectangular = 0,
    Hann,
    Hamming,
    Blackman,
    BlackmanHarris,
    FlatTop,
};

class FFT {
public:
    explicit FFT(i32 size = 2048);
    ~FFT();

    void set_size(i32 size);
    void build_window(WindowType type);
    void apply_window(const f32* input, f32* windowed, i32 count) const;

    void forward(const f32* time_domain, std::complex<f64>* freq_domain);
    void inverse(const std::complex<f64>* freq_domain, f32* time_domain);

    void magnitude_db(const std::complex<f64>* freq_domain, f32* mag_db, i32 num_bins) const;
    void phase(const std::complex<f64>* freq_domain, f32* phase_out, i32 num_bins) const;

    i32 size() const { return size_; }
    i32 bin_count() const { return size_ / 2 + 1; }
    i32 freq_to_bin(f32 frequency_hz, i32 sample_rate) const {
        if (size_ <= 0 || sample_rate <= 0) {
            return 0;
        }
        const f64 scaled = static_cast<f64>(frequency_hz) * static_cast<f64>(size_) /
                           static_cast<f64>(sample_rate);
        return static_cast<i32>(scaled + 0.5);
    }

private:
    static void bit_reverse_permutation(std::complex<f64>* data, i32 n);
    static void fft_radix2(std::complex<f64>* data, i32 n, bool inv);

    i32 size_ = 0;
    WindowType window_type_ = WindowType::Hann;
    std::vector<f32> window_;
    std::vector<std::complex<f64>> work_buf_;
};

class SpectralAnalyzer {
public:
    SpectralAnalyzer();
    ~SpectralAnalyzer();

    void set_fft_size(i32 size);
    void set_sample_rate(i32 rate) { sample_rate_ = rate; }
    void set_overlap(f32 overlap);
    void set_smoothing(f32 alpha);
    void set_peak_hold_time(f32 seconds);

    void push_samples(const f32* data, i32 num_samples);
    void update();

    f32 band_energy(f32 freq_lo, f32 freq_hi) const;

    i32 fft_size() const { return fft_size_; }
    i32 sample_rate() const { return sample_rate_; }
    const std::vector<f32>& spectrum_db() const { return spectrum_db_; }
    const std::vector<f32>& peak_db() const { return peak_db_; }

private:
    FFT fft_;
    i32 fft_size_ = 2048;
    i32 sample_rate_ = 48000;
    f32 overlap_ = 0.5f;
    f32 smoothing_ = 0.7f;
    f32 peak_hold_time_ = 0.5f;
    std::vector<f32> ring_buffer_;
    i32 ring_write_pos_ = 0;
    i32 samples_since_last_ = 0;
    std::vector<f32> spectrum_db_;
    std::vector<f32> peak_db_;
    std::vector<f32> peak_timer_;
};

class NoiseGate {
public:
    NoiseGate();

    void set_enabled(bool enabled) { enabled_ = enabled; }
    bool enabled() const { return enabled_; }

    void set_threshold_db(f32 value) { threshold_db_ = value; }
    void set_range_db(f32 value) { range_db_ = value; }
    void set_attack_ms(f32 value) { attack_ms_ = value; }
    void set_release_ms(f32 value) { release_ms_ = value; }
    void set_hold_ms(f32 value) { hold_ms_ = value; }
    void set_lookahead_ms(f32 value) { lookahead_ms_ = value; }
    void set_sidechain_hpf(f32 value) { sidechain_hpf_ = value; }

    f32 threshold_db() const { return threshold_db_; }
    f32 range_db() const { return range_db_; }
    f32 attack_ms() const { return attack_ms_; }
    f32 release_ms() const { return release_ms_; }
    f32 hold_ms() const { return hold_ms_; }
    f32 lookahead_ms() const { return lookahead_ms_; }
    f32 sidechain_hpf() const { return sidechain_hpf_; }
    f32 gain_reduction_db() const { return gain_reduction_db_; }

    void reset();
    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);

private:
    bool enabled_ = true;
    f32 threshold_db_ = -45.0f;
    f32 range_db_ = -80.0f;
    f32 attack_ms_ = 5.0f;
    f32 release_ms_ = 120.0f;
    f32 hold_ms_ = 40.0f;
    f32 lookahead_ms_ = 0.0f;
    f32 sidechain_hpf_ = 80.0f;
    f32 envelope_ = 0.0f;
    f32 gain_ = 0.0f;
    f32 gain_reduction_db_ = 0.0f;
    i32 hold_counter_ = 0;
    i32 lookahead_samples_ = 0;
    std::vector<f32> lookahead_buf_;
    i32 lookahead_pos_ = 0;
    fx::BiquadCoeffs sc_hpf_coeffs_{};
    std::vector<fx::BiquadState> sc_hpf_states_;
};

class SpectralDenoiser {
public:
    SpectralDenoiser();

    void set_enabled(bool enabled) { enabled_ = enabled; }
    bool enabled() const { return enabled_; }

    void set_fft_size(i32 size);
    void set_reduction(f32 value) { reduction_ = value; }
    void set_oversubtraction(f32 value) { oversubtraction_ = value; }
    void set_noise_floor_db(f32 value) { noise_floor_db_ = value; }

    i32 fft_size() const { return fft_size_; }
    i32 hop_size() const { return hop_size_; }
    f32 reduction() const { return reduction_; }
    f32 oversubtraction() const { return oversubtraction_; }
    f32 noise_floor_db() const { return noise_floor_db_; }

    void reset();
    void clear_noise_profile();
    void learn_noise_profile(const f32* noise_samples, i32 num_samples, i32 sample_rate);
    void learn_noise_profile(const f32* noise_samples,
                             i32 num_samples,
                             i32 num_channels,
                             i32 sample_rate);
    void process_stream(const f32* input,
                        i32 num_samples,
                        std::vector<f32>& output,
                        i32 num_channels,
                        i32 sample_rate,
                        bool final_block = false);
    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);

private:
    bool enabled_ = true;
    FFT fft_;
    i32 fft_size_ = 2048;
    i32 hop_size_ = 512;
    f32 reduction_ = 1.0f;
    f32 oversubtraction_ = 1.0f;
    f32 noise_floor_db_ = -24.0f;
    std::vector<f32> overlap_buf_;
    std::vector<f32> input_buf_;
    i32 channel_count_ = 0;
    i32 input_pos_ = 0;
    i32 noise_profile_channels_ = 0;
    std::vector<f64> noise_profile_;
};

class DeEsser {
public:
    DeEsser();

    void set_enabled(bool enabled) { enabled_ = enabled; }
    bool enabled() const { return enabled_; }

    void set_threshold_db(f32 value);
    void set_max_reduction_db(f32 value);
    void set_freq_low(f32 value);
    void set_freq_high(f32 value);
    void set_listen_mode(bool enabled) { listen_mode_ = enabled; }

    f32 threshold_db() const { return threshold_db_; }
    f32 max_reduction_db() const { return max_reduction_db_; }
    f32 freq_low() const { return freq_low_; }
    f32 freq_high() const { return freq_high_; }
    bool listen_mode() const { return listen_mode_; }
    f32 current_reduction_db() const { return current_reduction_db_; }

    void reset();
    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);

private:
    void normalize_frequency_band();

    bool enabled_ = true;
    f32 threshold_db_ = -24.0f;
    f32 max_reduction_db_ = -12.0f;
    f32 freq_low_ = 4000.0f;
    f32 freq_high_ = 12000.0f;
    bool listen_mode_ = false;
    f32 envelope_ = 0.0f;
    f32 current_reduction_db_ = 0.0f;
    fx::BiquadCoeffs bp_coeffs_{};
    std::vector<fx::BiquadState> bp_states_;
    i32 channel_count_ = 0;
};

class PitchShifter {
public:
    PitchShifter();

    void set_enabled(bool enabled) { enabled_ = enabled; }
    bool enabled() const { return enabled_; }

    void set_semitones(f32 value) { semitones_ = value; }
    void set_cents(f32 value) { cents_ = value; }
    void set_grain_size(i32 value) { grain_size_ = std::max(4, value); }
    void set_overlap_ratio(f32 value) {
        overlap_ratio_ = std::clamp(value, 0.0f, std::nextafter(1.0f, 0.0f));
    }

    f32 semitones() const { return semitones_; }
    f32 cents() const { return cents_; }
    i32 grain_size() const { return grain_size_; }
    f32 overlap_ratio() const { return overlap_ratio_; }
    f64 pitch_ratio() const;

    void reset();
    void process(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);

private:
    bool enabled_ = true;
    f32 semitones_ = 0.0f;
    f32 cents_ = 0.0f;
    i32 grain_size_ = 2048;
    f32 overlap_ratio_ = 0.5f;
    std::vector<f32> input_buf_;
    std::vector<f32> output_buf_;
    i32 channel_count_ = 0;
    i32 input_pos_ = 0;
    f64 output_phase_ = 0.0;
};

class TimeStretcher {
public:
    TimeStretcher();
    ~TimeStretcher();

    void set_ratio(f64 value) { ratio_ = std::max(value, std::nextafter(0.0, 1.0)); }
    void set_grain_size(i32 value) { grain_size_ = std::max(4, value); }
    void set_overlap_ratio(f32 value) {
        overlap_ratio_ = std::clamp(value, 0.0f, std::nextafter(1.0f, 0.0f));
    }

    f64 ratio() const { return ratio_; }
    i32 grain_size() const { return grain_size_; }
    f32 overlap_ratio() const { return overlap_ratio_; }

    void reset();
    void process(const f32* input, i32 input_samples, std::vector<f32>& output, i32 num_channels);

private:
    static i32 find_best_overlap(const f32* input,
                                 i32 input_len,
                                 const f32* prev_tail,
                                 i32 overlap_len,
                                 i32 search_range);

    f64 ratio_ = 1.0;
    i32 grain_size_ = 2048;
    f32 overlap_ratio_ = 0.5f;
};

class LoudnessAnalyzer {
public:
    LoudnessAnalyzer();
    ~LoudnessAnalyzer();

    void set_sample_rate(i32 rate);
    i32 sample_rate() const { return sample_rate_; }

    void reset();
    void push_samples(const f32* data, i32 num_samples, i32 num_channels);

    f64 momentary_lufs() const { return momentary_lufs_; }
    f64 short_term_lufs() const { return short_term_lufs_; }
    f64 integrated_lufs() const { return integrated_lufs_; }
    f64 loudness_range() const { return loudness_range_; }
    f64 true_peak_dbtp() const { return true_peak_dbtp_; }

private:
    struct LoudnessBlock {
        f64 loudness = -100.0;
    };

    void update_k_weight_coeffs();
    void finish_block();
    void compute_integrated();
    void ensure_channel_state(i32 num_channels);

    i32 sample_rate_ = 48000;
    i32 block_size_ = 4800;
    fx::BiquadCoeffs pre_filter_{};
    fx::BiquadCoeffs rlb_filter_{};
    i32 channel_count_ = 0;
    std::vector<fx::BiquadState> pre_states_;
    std::vector<fx::BiquadState> rlb_states_;
    std::vector<f64> block_sums_;
    i32 block_sample_count_ = 0;
    std::vector<LoudnessBlock> blocks_;
    std::vector<f64> momentary_buf_;
    std::vector<f64> short_term_buf_;
    f64 momentary_lufs_ = -100.0;
    f64 short_term_lufs_ = -100.0;
    f64 integrated_lufs_ = -100.0;
    f64 loudness_range_ = 0.0;
    f64 true_peak_dbtp_ = -100.0;
};

enum class LoudnessStandard : i32 {
    EBU_R128 = 0,
    ATSC_A85,
    YouTube,
    Spotify,
    AppleMusic,
    Custom,
};

class LoudnessNormalizer {
public:
    LoudnessNormalizer();
    ~LoudnessNormalizer();

    void set_standard(LoudnessStandard s);
    void set_target_lufs(f64 value) { target_lufs_ = value; }
    void set_true_peak_limit(f64 value) { true_peak_limit_ = value; }

    LoudnessStandard standard() const { return standard_; }
    f64 target_lufs() const { return target_lufs_; }
    f64 true_peak_limit() const { return true_peak_limit_; }
    f64 applied_gain_db() const { return applied_gain_db_; }

    void normalize(f32* buffer, i32 num_samples, i32 num_channels, i32 sample_rate);

private:
    LoudnessStandard standard_ = LoudnessStandard::EBU_R128;
    f64 target_lufs_ = -23.0;
    f64 true_peak_limit_ = -1.0;
    f64 applied_gain_db_ = 0.0;
};

enum class SpatialMode : i32 {
    Stereo = 0,
    Surround_5_1,
    Surround_7_1,
    Ambisonics_FOA,
    Binaural,
};

struct SpatialPosition {
    f32 azimuth = 0.0f;
    f32 elevation = 0.0f;
    f32 distance = 1.0f;
};

class SpatialAudio {
public:
    SpatialAudio();
    ~SpatialAudio();

    void set_mode(SpatialMode mode) { mode_ = mode; }
    SpatialMode mode() const { return mode_; }

    void set_position(const SpatialPosition& position) { position_ = position; }
    const SpatialPosition& position() const { return position_; }

    void reset();
    void process(const f32* mono_input, f32* output, i32 num_samples, i32 sample_rate);

    i32 output_channels() const {
        switch (mode_) {
        case SpatialMode::Stereo:
        case SpatialMode::Binaural:
            return 2;
        case SpatialMode::Surround_5_1:
            return 6;
        case SpatialMode::Surround_7_1:
            return 8;
        case SpatialMode::Ambisonics_FOA:
            return 4;
        }
        return 2;
    }

private:
    struct HrtfState {
        std::vector<f32> delay_buf_l;
        std::vector<f32> delay_buf_r;
        i32 delay_pos = 0;
        fx::BiquadState head_shadow_l{};
        fx::BiquadState head_shadow_r{};
    };

    f32 distance_attenuation(f32 distance) const;
    void encode_ambisonics(const f32* mono_input,
                           f32* wxyz_output,
                           i32 num_samples,
                           const SpatialPosition& pos);
    void decode_ambisonics(const f32* wxyz_input,
                           f32* speaker_output,
                           i32 num_samples,
                           SpatialMode target_layout);
    void render_binaural(const f32* mono_input,
                         f32* stereo_output,
                         i32 num_samples,
                         i32 sample_rate,
                         const SpatialPosition& pos);

    SpatialMode mode_ = SpatialMode::Stereo;
    SpatialPosition position_{};
    HrtfState hrtf_state_{};
};

class ADRAligner {
public:
    struct AlignResult {
        std::vector<f32> aligned_audio;
        i32 offset_samples = 0;
        f64 stretch_ratio = 1.0;
        f64 correlation = 0.0;
    };

    ADRAligner();
    ~ADRAligner();

    void set_reference(const f32* data, i32 num_samples, i32 sample_rate);
    void set_max_offset_ms(i32 value) { max_offset_ms_ = value; }
    void set_auto_stretch(bool enabled) { auto_stretch_ = enabled; }

    i32 max_offset_ms() const { return max_offset_ms_; }
    bool auto_stretch() const { return auto_stretch_; }

    AlignResult align(const f32* replacement, i32 num_samples, i32 sample_rate);

private:
    static i32 cross_correlate_offset(const f32* ref,
                                      i32 ref_len,
                                      const f32* input,
                                      i32 input_len,
                                      i32 max_offset,
                                      f64& out_correlation);

    std::vector<f32> reference_;
    i32 ref_sample_rate_ = 48000;
    i32 max_offset_ms_ = 250;
    bool auto_stretch_ = true;
};

} // namespace hola
