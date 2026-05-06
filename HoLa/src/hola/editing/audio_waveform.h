// hola/editing/audio_waveform.h - 音频波形分析
// 对标 Audition / Pro Tools / Ableton：
// - 波形生成（多级缩放 mipmap）
// - 频谱分析（FFT/STFT）
// - 音频特征提取（RMS/峰值/响度/节拍检测）
// - 音频同步（音频驱动动画）

#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: dsp/
//   Target direction: Direction 06 - Audio
// Dependencies on this file should gradually shift to the new location.

#include "hola/core/types.h"

#include <string>
#include <vector>
#include <memory>
#include <cstdint>
#include <cmath>
#include <complex>
#include <functional>
#include <array>
#include <algorithm>
#include <numeric>

namespace hola {

// ============================================================
// 1. AudioFormat - audio sample format
// ============================================================
struct AudioFormat {
    i32          sample_rate = 48000;
    i32          channels    = 2;
    // This legacy editing helper now reuses the shared core sample format enum.
    // 24-bit PCM should be represented by the closest supported core format (S32).
    SampleFormat format      = SampleFormat::F32;

    i64 samples_for_duration(f64 seconds) const;
    f64 duration_for_samples(i64 samples) const;
    i32 bytes_per_sample() const;
};

// ============================================================
// 2. AudioBuffer - interleaved audio sample buffer
// ============================================================
class AudioBuffer {
public:
    AudioBuffer() = default;
    AudioBuffer(const AudioFormat& format, i64 frame_count);

    // Access
    f32  sample(i64 frame, i32 channel) const;
    void set_sample(i64 frame, i32 channel, f32 value);

    f32*       data()       { return data_.data(); }
    const f32* data() const { return data_.data(); }

    i64 frame_count() const { return frame_count_; }
    const AudioFormat& format() const { return format_; }

    // Utilities
    void clear();
    AudioBuffer mix_down_to_mono() const;
    AudioBuffer extract_channel(i32 channel) const;

private:
    AudioFormat       format_;
    i64              frame_count_ = 0;
    std::vector<f32> data_;  // interleaved
};

// ============================================================
// 3. WaveformMipmap - multi-level waveform for display
// ============================================================
struct WaveformSample {
    f32 min_val = 0.0f;
    f32 max_val = 0.0f;
    f32 rms     = 0.0f;
};

struct WaveformLevel {
    i32 samples_per_pixel;  // reduction factor
    std::vector<WaveformSample> data;
};

class WaveformMipmap {
public:
    WaveformMipmap() = default;

    // Build mipmap from audio buffer (mono)
    void build(const AudioBuffer& mono_buffer, i32 base_reduction = 256);

    // Query waveform at a given zoom level
    const WaveformLevel& level_for_zoom(f64 samples_per_pixel) const;

    // Get waveform data for a time range at given pixel width
    std::vector<WaveformSample> query(f64 start_time, f64 end_time,
                                       i32 pixel_width,
                                       i32 sample_rate) const;

    i32 level_count() const { return static_cast<i32>(levels_.size()); }

private:
    std::vector<WaveformLevel> levels_;
};

// ============================================================
// 4. FFT - Fast Fourier Transform
// ============================================================
enum class WindowFunction : i32 {
    Rectangular,
    Hann,
    Hamming,
    Blackman,
    BlackmanHarris,
    FlatTop,
    Kaiser
};

class FFT {
public:
    explicit FFT(i32 size);  // must be power of 2

    // Forward FFT: time domain -> frequency domain
    void forward(const f32* input, std::complex<f64>* output) const;

    // Inverse FFT: frequency domain -> time domain
    void inverse(const std::complex<f64>* input, f32* output) const;

    // Magnitude spectrum
    void magnitude_spectrum(const std::complex<f64>* freq, f64* magnitudes) const;

    // Power spectrum (dB)
    void power_spectrum_db(const std::complex<f64>* freq, f64* power_db) const;

    // Window functions
    static std::vector<f64> create_window(WindowFunction type, i32 size);
    void apply_window(f32* data, const std::vector<f64>& window) const;

    i32 size() const { return size_; }

private:
    void fft_recursive(std::complex<f64>* data, i32 n, bool inverse) const;

    i32 size_;
    std::vector<std::complex<f64>> twiddle_factors_;
};

// ============================================================
// 5. STFT - Short-Time Fourier Transform
// ============================================================
struct SpectrogramFrame {
    f64              time;       // center time of frame
    std::vector<f64> magnitudes; // magnitude per frequency bin
};

class STFT {
public:
    struct Config {
        i32            fft_size    = 2048;
        i32            hop_size    = 512;
        WindowFunction window      = WindowFunction::Hann;
        bool           use_db      = true;
        f64            db_floor    = -80.0;
    };

    STFT();
    explicit STFT(const Config& config);

    // Compute full spectrogram
    std::vector<SpectrogramFrame> compute(const AudioBuffer& mono_buffer) const;

    // Compute single frame at a given position
    SpectrogramFrame compute_frame(const AudioBuffer& mono_buffer, i64 center_sample) const;

    // Frequency for a given bin index
    f64 bin_frequency(i32 bin, i32 sample_rate) const;
    i32 bin_count() const { return config_.fft_size / 2 + 1; }

    const Config& config() const { return config_; }

private:
    Config           config_;
    FFT              fft_;
    std::vector<f64> window_;
};

// ============================================================
// 6. AudioFeatures - audio feature extraction
// ============================================================
struct AudioFeatureFrame {
    f64 time;
    f64 rms;            // root mean square energy
    f64 peak;           // peak amplitude
    f64 loudness_lufs;  // integrated loudness (EBU R128)
    f64 spectral_centroid;
    f64 spectral_rolloff;
    f64 zero_crossing_rate;
    f64 onset_strength;  // onset detection function
};

class AudioFeatureExtractor {
public:
    struct Config {
        i32 frame_size = 2048;
        i32 hop_size   = 512;
    };

    AudioFeatureExtractor();
    explicit AudioFeatureExtractor(const Config& config);

    // Extract features for entire buffer
    std::vector<AudioFeatureFrame> extract(const AudioBuffer& mono_buffer) const;

    // Single-value features for entire buffer
    f64 integrated_loudness(const AudioBuffer& mono_buffer) const;
    f64 true_peak(const AudioBuffer& mono_buffer) const;
    f64 dynamic_range(const AudioBuffer& mono_buffer) const;

private:
    Config config_;
    STFT   stft_;
};

// ============================================================
// 7. BeatDetector - tempo and beat detection
// ============================================================
struct BeatInfo {
    f64 time;       // beat time in seconds
    f64 strength;   // beat strength [0,1]
    i32 beat_number;
};

struct TempoInfo {
    f64 bpm;           // beats per minute
    f64 confidence;    // detection confidence [0,1]
    f64 first_beat;    // time of first detected beat
    f64 beat_period;   // seconds per beat
};

class BeatDetector {
public:
    struct Config {
        f64 min_bpm = 60.0;
        f64 max_bpm = 200.0;
        f64 onset_threshold = 0.3;
    };

    BeatDetector();
    explicit BeatDetector(const Config& config);

    // Detect tempo
    TempoInfo detect_tempo(const AudioBuffer& mono_buffer) const;

    // Detect individual beats
    std::vector<BeatInfo> detect_beats(const AudioBuffer& mono_buffer) const;

    // Detect onsets (transients)
    std::vector<f64> detect_onsets(const AudioBuffer& mono_buffer) const;

private:
    std::vector<f64> compute_onset_envelope(const AudioBuffer& buf) const;
    f64 autocorrelation_tempo(const std::vector<f64>& onset_env, i32 sr) const;

    Config                config_;
    AudioFeatureExtractor feature_extractor_;
};

// ============================================================
// 8. AudioReactiveBridge - audio-driven animation
// ============================================================
enum class AudioReactiveMode : i32 {
    Amplitude,
    Bass,
    Mid,
    Treble,
    Onset,
    Beat,
    Spectrum,
    Custom
};

struct AudioReactiveBinding {
    std::string         target_property;
    AudioReactiveMode   mode = AudioReactiveMode::Amplitude;
    f64                 sensitivity  = 1.0;
    f64                 smoothing    = 0.1;
    f64                 min_output   = 0.0;
    f64                 max_output   = 1.0;
    f64                 threshold    = 0.0;

    // Custom frequency band
    f64 freq_low  = 20.0;
    f64 freq_high = 20000.0;
};

class AudioReactiveBridge {
public:
    AudioReactiveBridge() = default;

    // Set the audio source
    void set_audio(std::shared_ptr<AudioBuffer> buffer, i32 sample_rate);

    // Binding management
    void add_binding(AudioReactiveBinding binding);
    void remove_binding(const std::string& target_property);
    void clear_bindings();

    // Evaluate all bindings at a given time
    struct ReactiveOutput {
        std::string property;
        f64         value;
    };
    std::vector<ReactiveOutput> evaluate(f64 time) const;

    // Pre-analyze audio for faster runtime evaluation
    void pre_analyze();

private:
    f64 compute_reactive_value(const AudioReactiveBinding& b, f64 time) const;
    f64 band_energy(f64 time, f64 freq_low, f64 freq_high) const;

    std::shared_ptr<AudioBuffer>       audio_;
    i32                                sample_rate_ = 48000;
    std::vector<AudioReactiveBinding>  bindings_;

    // Pre-analyzed data
    std::vector<AudioFeatureFrame>     features_;
    std::vector<SpectrogramFrame>      spectrogram_;
    std::vector<BeatInfo>              beats_;
    TempoInfo                          tempo_ = {};
};

} // namespace hola
