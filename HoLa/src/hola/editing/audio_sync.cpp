// hola/editing/audio_sync.cpp - Audio-video sync tools implementation
#include "hola/editing/audio_sync.h"
#include <cmath>
#include <algorithm>
#include <complex>
#include <numeric>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace hola {

// ============================================================================
// Helper: next power of 2
// ============================================================================
static i32 next_pow2(i32 n) {
    i32 p = 1;
    while (p < n) p <<= 1;
    return p;
}

// ============================================================================
// Helper: in-place radix-2 FFT
// ============================================================================
static void fft_inplace(std::vector<std::complex<f64>>& data, bool inverse) {
    const i32 n = static_cast<i32>(data.size());
    if (n <= 1) return;

    // Bit-reversal permutation
    i32 log2n = 0;
    for (i32 tmp = n; tmp > 1; tmp >>= 1) ++log2n;

    for (i32 i = 0; i < n; ++i) {
        i32 j = 0;
        for (i32 b = 0; b < log2n; ++b) {
            if (i & (1 << b))
                j |= (1 << (log2n - 1 - b));
        }
        if (i < j) std::swap(data[i], data[j]);
    }

    // Cooley-Tukey iterative
    for (i32 len = 2; len <= n; len <<= 1) {
        f64 angle = (inverse ? 2.0 : -2.0) * M_PI / len;
        std::complex<f64> wn(std::cos(angle), std::sin(angle));
        for (i32 i = 0; i < n; i += len) {
            std::complex<f64> w(1.0, 0.0);
            for (i32 j = 0; j < len / 2; ++j) {
                auto u = data[i + j];
                auto t = w * data[i + j + len / 2];
                data[i + j]           = u + t;
                data[i + j + len / 2] = u - t;
                w *= wn;
            }
        }
    }

    if (inverse) {
        for (auto& v : data)
            v /= static_cast<f64>(n);
    }
}

// ============================================================================
// detect_sync_points - envelope peak detection
// ============================================================================
Result<std::vector<SyncPoint>> detect_sync_points(
    const dsp::AudioBuffer& audio,
    f32 threshold,
    f32 min_gap_seconds)
{
    if (audio.sample_count() == 0) {
        return Status::invalid_argument("Empty audio buffer", "audio_sync");
    }

    const i32 sr = audio.sample_rate();
    const i32 count = audio.sample_count();
    const i32 channels = audio.channels();
    const i32 min_gap_samples = static_cast<i32>(min_gap_seconds * sr);

    // Compute envelope: absolute value with simple lowpass (moving average)
    const i32 env_window = std::max(1, sr / 1000); // ~1ms window
    std::vector<f32> envelope(count, 0.0f);

    for (i32 i = 0; i < count; ++i) {
        f32 sum = 0.0f;
        for (i32 ch = 0; ch < channels; ++ch) {
            sum += std::abs(audio.sample(ch, i));
        }
        envelope[i] = sum / static_cast<f32>(channels);
    }

    // Smooth with moving average
    std::vector<f32> smoothed(count, 0.0f);
    f64 running = 0.0;
    for (i32 i = 0; i < count; ++i) {
        running += envelope[i];
        if (i >= env_window) running -= envelope[i - env_window];
        i32 w = std::min(i + 1, env_window);
        smoothed[i] = static_cast<f32>(running / w);
    }

    // Find peak of envelope to normalize threshold
    f32 peak_env = *std::max_element(smoothed.begin(), smoothed.end());
    if (peak_env < 1e-8f) {
        return std::vector<SyncPoint>{}; // silence
    }
    f32 abs_threshold = threshold * peak_env;

    // Find peaks above threshold with minimum gap
    std::vector<SyncPoint> points;
    i32 last_peak = -min_gap_samples;

    for (i32 i = 1; i < count - 1; ++i) {
        if (smoothed[i] > abs_threshold &&
            smoothed[i] >= smoothed[i - 1] &&
            smoothed[i] >= smoothed[i + 1] &&
            (i - last_peak) >= min_gap_samples)
        {
            SyncPoint sp;
            sp.sample_offset = i;
            sp.time_seconds = static_cast<f64>(i) / sr;
            sp.confidence = smoothed[i] / peak_env;
            points.push_back(sp);
            last_peak = i;
        }
    }

    return points;
}

// ============================================================================
// compute_audio_offset - cross-correlation via FFT
// ============================================================================
Result<i64> compute_audio_offset(
    const dsp::AudioBuffer& audio_a,
    const dsp::AudioBuffer& audio_b,
    i32 max_offset_samples)
{
    if (audio_a.sample_count() == 0 || audio_b.sample_count() == 0) {
        return Status::invalid_argument("Empty audio buffer", "audio_sync");
    }
    if (audio_a.sample_rate() != audio_b.sample_rate()) {
        return Status::invalid_argument("Sample rates must match", "audio_sync");
    }

    const i32 len_a = audio_a.sample_count();
    const i32 len_b = audio_b.sample_count();
    const i32 fft_size = next_pow2(len_a + len_b - 1);

    // Extract mono (channel 0) into complex arrays
    std::vector<std::complex<f64>> fa(fft_size, {0.0, 0.0});
    std::vector<std::complex<f64>> fb(fft_size, {0.0, 0.0});

    for (i32 i = 0; i < len_a; ++i)
        fa[i] = {static_cast<f64>(audio_a.sample(0, i)), 0.0};
    for (i32 i = 0; i < len_b; ++i)
        fb[i] = {static_cast<f64>(audio_b.sample(0, i)), 0.0};

    // FFT both
    fft_inplace(fa, false);
    fft_inplace(fb, false);

    // Cross-correlation in frequency domain: conj(A) * B
    std::vector<std::complex<f64>> fc(fft_size);
    for (i32 i = 0; i < fft_size; ++i) {
        fc[i] = std::conj(fa[i]) * fb[i];
    }

    // IFFT
    fft_inplace(fc, true);

    // Find peak in valid offset range
    // Positive offsets: fc[0..max_offset] means B is delayed by that many samples
    // Negative offsets: fc[fft_size-max_offset..fft_size-1] means B is early
    f64 best_corr = -1e30;
    i64 best_offset = 0;

    i32 search_pos = std::min(max_offset_samples, fft_size / 2);
    for (i32 i = 0; i <= search_pos; ++i) {
        f64 val = fc[i].real();
        if (val > best_corr) {
            best_corr = val;
            best_offset = i;
        }
    }
    for (i32 i = fft_size - search_pos; i < fft_size; ++i) {
        f64 val = fc[i].real();
        if (val > best_corr) {
            best_corr = val;
            best_offset = i - fft_size; // negative offset
        }
    }

    return best_offset;
}

// ============================================================================
// auto_sync_audio
// ============================================================================
Result<AudioSyncResult> auto_sync_audio(
    const dsp::AudioBuffer& reference,
    const dsp::AudioBuffer& target,
    i32 max_offset_samples)
{
    auto offset_result = compute_audio_offset(reference, target, max_offset_samples);
    if (!offset_result.ok()) return offset_result.error();

    i64 offset = offset_result.value();
    const i32 sr = reference.sample_rate();

    // Compute correlation quality: normalized cross-correlation at the found offset
    const i32 len_a = reference.sample_count();
    const i32 len_b = target.sample_count();

    // Compute energy of both signals for normalization
    f64 energy_a = 0.0, energy_b = 0.0;
    for (i32 i = 0; i < len_a; ++i) {
        f64 v = static_cast<f64>(reference.sample(0, i));
        energy_a += v * v;
    }
    for (i32 i = 0; i < len_b; ++i) {
        f64 v = static_cast<f64>(target.sample(0, i));
        energy_b += v * v;
    }

    // Compute cross-correlation at the found offset
    f64 cross = 0.0;
    i32 overlap_count = 0;
    for (i32 i = 0; i < len_a; ++i) {
        i64 j = i - offset;
        if (j >= 0 && j < len_b) {
            cross += static_cast<f64>(reference.sample(0, i)) *
                     static_cast<f64>(target.sample(0, static_cast<i32>(j)));
            ++overlap_count;
        }
    }

    f32 correlation = 0.0f;
    f64 denom = std::sqrt(energy_a * energy_b);
    if (denom > 1e-12) {
        correlation = static_cast<f32>(std::clamp(cross / denom, 0.0, 1.0));
    }

    AudioSyncResult result;
    result.offset_samples = offset;
    result.offset_seconds = static_cast<f64>(offset) / sr;
    result.correlation = correlation;
    return result;
}

// ============================================================================
// detect_beats - onset detection + autocorrelation tempo estimation
// ============================================================================
Result<BeatGrid> detect_beats(
    const dsp::AudioBuffer& audio,
    f64 min_bpm, f64 max_bpm)
{
    if (audio.sample_count() == 0) {
        return Status::invalid_argument("Empty audio buffer", "audio_sync");
    }

    const i32 sr = audio.sample_rate();
    const i32 count = audio.sample_count();
    const i32 hop = 512;
    const i32 frame_size = 1024;

    // Compute onset detection function (spectral flux approximation via energy diff)
    std::vector<f64> onset_env;
    f64 prev_energy = 0.0;

    for (i32 center = 0; center < count; center += hop) {
        f64 energy = 0.0;
        i32 start = std::max(0, center - frame_size / 2);
        i32 end = std::min(count, center + frame_size / 2);
        for (i32 s = start; s < end; ++s) {
            f64 v = static_cast<f64>(audio.sample(0, s));
            energy += v * v;
        }
        // Half-wave rectified difference (only positive changes = onsets)
        f64 flux = std::max(0.0, energy - prev_energy);
        onset_env.push_back(flux);
        prev_energy = energy;
    }

    // Normalize onset envelope
    f64 max_onset = *std::max_element(onset_env.begin(), onset_env.end());
    if (max_onset > 1e-10) {
        for (auto& v : onset_env) v /= max_onset;
    }

    // Autocorrelation to find tempo
    const f64 frame_rate = static_cast<f64>(sr) / hop;
    const i32 min_lag = static_cast<i32>(frame_rate * 60.0 / max_bpm);
    const i32 max_lag = static_cast<i32>(frame_rate * 60.0 / min_bpm);
    const i32 n = static_cast<i32>(onset_env.size());

    f64 best_corr = -1.0;
    i32 best_lag = min_lag;

    for (i32 lag = min_lag; lag <= std::min(max_lag, n - 1); ++lag) {
        f64 corr = 0.0;
        i32 cnt = n - lag;
        for (i32 i = 0; i < cnt; ++i)
            corr += onset_env[i] * onset_env[i + lag];
        corr /= cnt;
        if (corr > best_corr) {
            best_corr = corr;
            best_lag = lag;
        }
    }

    f64 tempo_bpm = 60.0 * frame_rate / static_cast<f64>(best_lag);
    f64 beat_period = 60.0 / tempo_bpm;

    // Compute confidence from autocorrelation peak vs zero-lag
    f64 zero_corr = 0.0;
    for (i32 i = 0; i < n; ++i)
        zero_corr += onset_env[i] * onset_env[i];
    zero_corr /= n;
    f32 confidence = (zero_corr > 1e-10)
        ? static_cast<f32>(std::clamp(best_corr / zero_corr, 0.0, 1.0))
        : 0.0f;

    // Find first onset above threshold as first beat
    f64 first_beat = 0.0;
    for (i32 i = 0; i < n; ++i) {
        if (onset_env[i] > 0.3) {
            first_beat = static_cast<f64>(i) * hop / sr;
            break;
        }
    }

    // Generate beat grid
    f64 duration = static_cast<f64>(count) / sr;
    std::vector<f64> beat_times;
    for (f64 t = first_beat; t < duration; t += beat_period) {
        beat_times.push_back(t);
    }

    BeatGrid grid;
    grid.beat_times = std::move(beat_times);
    grid.tempo_bpm = tempo_bpm;
    grid.confidence = confidence;
    return grid;
}

} // namespace hola
