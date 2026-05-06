// hola/dsp/waveform_bridge.h - waveform analysis, beat detection, and
// audio-reactive bindings migrated into the DSP module.
#pragma once

#include "hola/dsp/audio_buffer.h"

#include <complex>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace hola::dsp {

struct WaveformSample {
    f32 min_value = 0.0f;
    f32 max_value = 0.0f;
    f32 rms = 0.0f;
};

struct WaveformLevel {
    i32 samples_per_pixel = 1;
    std::vector<WaveformSample> data;
};

class WaveformMipmap {
public:
    void build(const AudioBuffer& buffer, i32 channel = -1, i32 base_reduction = 256);

    const WaveformLevel& level_for_zoom(f64 samples_per_pixel) const;

    std::vector<WaveformSample> query(i64 start_sample, i64 end_sample, i32 pixel_width) const;
    std::vector<WaveformSample> query_seconds(f64 start_time,
                                              f64 end_time,
                                              i32 pixel_width) const;

    i32 level_count() const { return static_cast<i32>(levels_.size()); }
    i32 sample_rate() const { return sample_rate_; }
    i64 sample_count() const { return sample_count_; }

private:
    std::vector<WaveformLevel> levels_;
    i64 sample_count_ = 0;
    i32 sample_rate_ = 0;
};

enum class WindowFunction : i32 {
    Rectangular = 0,
    Hann,
    Hamming,
    Blackman,
    BlackmanHarris,
    FlatTop,
    Kaiser,
};

class FFT {
public:
    explicit FFT(i32 size);

    void forward(const f32* input, std::complex<f64>* output) const;
    void inverse(const std::complex<f64>* input, f32* output) const;

    void magnitude_spectrum(const std::complex<f64>* freq, f64* magnitudes) const;
    void power_spectrum_db(const std::complex<f64>* freq, f64* power_db) const;

    static std::vector<f64> create_window(WindowFunction type, i32 size);
    void apply_window(f32* data, const std::vector<f64>& window) const;

    i32 size() const { return size_; }

private:
    i32 size_ = 0;
};

struct SpectrogramFrame {
    f64 time = 0.0;
    std::vector<f64> magnitudes;
};

class STFT {
public:
    struct Config {
        i32 fft_size = 2048;
        i32 hop_size = 512;
        WindowFunction window = WindowFunction::Hann;
        bool use_db = true;
        f64 db_floor = -80.0;
    };

    STFT();
    explicit STFT(const Config& config);

    std::vector<SpectrogramFrame> compute(const AudioBuffer& buffer, i32 channel = -1) const;
    SpectrogramFrame compute_frame(const AudioBuffer& buffer,
                                   i64 center_sample,
                                   i32 channel = -1) const;

    f64 bin_frequency(i32 bin, i32 sample_rate) const;
    i32 bin_count() const { return config_.fft_size / 2 + 1; }
    const Config& config() const { return config_; }

private:
    Config config_;
    FFT fft_;
    std::vector<f64> window_;
};

struct AudioFeatureFrame {
    f64 time = 0.0;
    f64 rms = 0.0;
    f64 peak = 0.0;
    f64 loudness_lufs = -100.0;
    f64 spectral_centroid = 0.0;
    f64 spectral_rolloff = 0.0;
    f64 zero_crossing_rate = 0.0;
    f64 onset_strength = 0.0;
};

class AudioFeatureExtractor {
public:
    struct Config {
        i32 frame_size = 2048;
        i32 hop_size = 512;
    };

    AudioFeatureExtractor();
    explicit AudioFeatureExtractor(const Config& config);

    std::vector<AudioFeatureFrame> extract(const AudioBuffer& buffer, i32 channel = -1) const;

    f64 integrated_loudness(const AudioBuffer& buffer, i32 channel = -1) const;
    f64 true_peak(const AudioBuffer& buffer, i32 channel = -1) const;
    f64 dynamic_range(const AudioBuffer& buffer, i32 channel = -1) const;

private:
    Config config_;
    STFT stft_;
};

struct BeatInfo {
    f64 time = 0.0;
    f64 strength = 0.0;
    i32 beat_number = 0;
};

struct TempoInfo {
    f64 bpm = 0.0;
    f64 confidence = 0.0;
    f64 first_beat = 0.0;
    f64 beat_period = 0.0;
};

class BeatDetector {
public:
    struct Config {
        f64 min_bpm = 60.0;
        f64 max_bpm = 200.0;
        f64 onset_threshold = 0.3;
        i32 frame_size = 2048;
        i32 hop_size = 512;
    };

    BeatDetector();
    explicit BeatDetector(const Config& config);

    TempoInfo detect_tempo(const AudioBuffer& buffer, i32 channel = -1) const;
    std::vector<BeatInfo> detect_beats(const AudioBuffer& buffer, i32 channel = -1) const;
    std::vector<f64> detect_onsets(const AudioBuffer& buffer, i32 channel = -1) const;

private:
    std::vector<f64> compute_onset_envelope(const AudioBuffer& buffer, i32 channel) const;
    f64 autocorrelation_tempo(const std::vector<f64>& onset_env, i32 sample_rate) const;

    Config config_;
    AudioFeatureExtractor feature_extractor_;
};

enum class AudioReactiveMode : i32 {
    Amplitude = 0,
    Bass,
    Mid,
    Treble,
    Onset,
    Beat,
    Spectrum,
    Custom,
};

struct AudioReactiveBinding {
    std::string target_property;
    AudioReactiveMode mode = AudioReactiveMode::Amplitude;
    f64 sensitivity = 1.0;
    f64 smoothing = 0.1;
    f64 min_output = 0.0;
    f64 max_output = 1.0;
    f64 threshold = 0.0;
    f64 freq_low = 20.0;
    f64 freq_high = 20000.0;
};

class AudioReactiveBridge {
public:
    struct ReactiveOutput {
        std::string property;
        f64 value = 0.0;
    };

    void set_audio(std::shared_ptr<AudioBuffer> buffer, i32 analysis_channel = -1);

    void add_binding(AudioReactiveBinding binding);
    void remove_binding(std::string_view target_property);
    void clear_bindings();

    std::vector<ReactiveOutput> evaluate(f64 time_seconds) const;

    void pre_analyze();

private:
    f64 compute_reactive_value(const AudioReactiveBinding& binding, f64 time_seconds) const;
    f64 band_energy(f64 time_seconds,
                    f64 freq_low,
                    f64 freq_high,
                    f64 smoothing) const;

    std::shared_ptr<AudioBuffer> audio_;
    i32 analysis_channel_ = -1;
    std::vector<AudioReactiveBinding> bindings_;

    std::vector<AudioFeatureFrame> features_;
    std::vector<SpectrogramFrame> spectrogram_;
    std::vector<BeatInfo> beats_;
    TempoInfo tempo_;
};

} // namespace hola::dsp
