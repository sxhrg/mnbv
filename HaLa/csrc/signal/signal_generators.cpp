/**
 * signal_generators.cpp - Standard test signal generators for HaLa
 *
 * Implements 18 signal generator functions covering periodic waveforms,
 * noise sources, modulated signals, and special waveforms.
 *
 * All generators return hala_signal_t* (mono, F64, time-domain).
 * Returns NULL on invalid parameters or allocation failure.
 */

#define HALA_BUILDING

#include "hala_signal_object.h"
#include "../include/hala_array.h"
#include "../include/hala_dtype.h"
#include "../include/hala_platform.h"

#include <cmath>
#include <cstring>
#include <cstdlib>

/* ═══════════════════════════════════════════════════════════════════
 * Constants
 * ═══════════════════════════════════════════════════════════════════ */

static constexpr double HALA_PI = 3.14159265358979323846;
static constexpr double HALA_TWO_PI = 2.0 * HALA_PI;

/* ═══════════════════════════════════════════════════════════════════
 * xoshiro256** PRNG
 * Reference: Blackman & Vigna, 2018
 * ═══════════════════════════════════════════════════════════════════ */

struct Xoshiro256ss {
    uint64_t s[4];

    explicit Xoshiro256ss(uint64_t seed) {
        /* SplitMix64 seeder to fill state from a single 64-bit seed */
        auto splitmix = [](uint64_t& x) -> uint64_t {
            x += 0x9e3779b97f4a7c15ULL;
            uint64_t z = x;
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
            return z ^ (z >> 31);
        };
        s[0] = splitmix(seed);
        s[1] = splitmix(seed);
        s[2] = splitmix(seed);
        s[3] = splitmix(seed);
    }

    inline uint64_t next() {
        auto rotl = [](uint64_t x, int k) -> uint64_t {
            return (x << k) | (x >> (64 - k));
        };
        const uint64_t result = rotl(s[1] * 5, 7) * 9;
        const uint64_t t = s[1] << 17;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl(s[3], 45);
        return result;
    }

    /* Returns uniform double in [0, 1) */
    inline double next_f64() {
        /* Use upper 53 bits for mantissa */
        return (double)(next() >> 11) * (1.0 / (double)(1ULL << 53));
    }

    /* Returns standard normal sample via Box-Muller (cached) */
    double next_normal() {
        double u1 = next_f64();
        double u2 = next_f64();
        /* Avoid log(0) */
        if (u1 < 1e-300) u1 = 1e-300;
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(HALA_TWO_PI * u2);
    }
};

/* ═══════════════════════════════════════════════════════════════════
 * Internal helper: build a mono F64 signal from a raw double buffer
 * ═══════════════════════════════════════════════════════════════════ */

static hala_signal_t* make_signal(const double* buf, int64_t num_samples, double sample_rate) {
    hala_sample_spec_t spec;
    spec.sample_rate    = sample_rate;
    spec.bit_depth      = 0;
    spec.dtype          = HALA_F64;
    spec.num_channels   = 1;
    spec.channel_layout = HALA_LAYOUT_MONO;
    spec.endian         = HALA_ENDIAN_NATIVE;
    hala_sample_spec_update(&spec);

    return hala_signal_from_raw(buf, num_samples, &spec, HALA_DOMAIN_TIME);
}

/* ═══════════════════════════════════════════════════════════════════
 * Parameter validation helpers
 * ═══════════════════════════════════════════════════════════════════ */

static inline bool valid_base(double sample_rate, int64_t num_samples) {
    return sample_rate > 0.0 && num_samples > 0;
}

static inline bool valid_freq(double freq) {
    return freq > 0.0;
}

/* ═══════════════════════════════════════════════════════════════════
 * Public API
 * ═══════════════════════════════════════════════════════════════════ */

extern "C" {

/* ── Sine wave ──────────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_sine(
    double  freq,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude,
    double  phase)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(freq))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double dt    = 1.0 / sample_rate;
    const double omega = HALA_TWO_PI * freq;
    for (int64_t i = 0; i < num_samples; ++i)
        buf[i] = amplitude * std::sin(omega * (double)i * dt + phase);

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Cosine wave ────────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_cosine(
    double  freq,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude,
    double  phase)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(freq))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double dt    = 1.0 / sample_rate;
    const double omega = HALA_TWO_PI * freq;
    for (int64_t i = 0; i < num_samples; ++i)
        buf[i] = amplitude * std::cos(omega * (double)i * dt + phase);

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Square wave ────────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_square(
    double  freq,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude,
    double  duty_cycle)   /* 0 < duty_cycle < 1 */
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(freq))
        return nullptr;
    if (duty_cycle <= 0.0 || duty_cycle >= 1.0)
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double period = sample_rate / freq;   /* samples per period */
    for (int64_t i = 0; i < num_samples; ++i) {
        double phase_norm = std::fmod((double)i, period) / period; /* [0,1) */
        buf[i] = (phase_norm < duty_cycle) ? amplitude : -amplitude;
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Sawtooth wave ──────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_sawtooth(
    double  freq,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(freq))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double period = sample_rate / freq;
    for (int64_t i = 0; i < num_samples; ++i) {
        double phase_norm = std::fmod((double)i, period) / period; /* [0,1) */
        /* Ramp from -amplitude to +amplitude */
        buf[i] = amplitude * (2.0 * phase_norm - 1.0);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Triangle wave ──────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_triangle(
    double  freq,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(freq))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double period = sample_rate / freq;
    for (int64_t i = 0; i < num_samples; ++i) {
        double p = std::fmod((double)i, period) / period; /* [0,1) */
        /* Triangle: rises 0→1 in first half, falls 1→0 in second half */
        double v = (p < 0.5) ? (4.0 * p - 1.0) : (3.0 - 4.0 * p);
        buf[i] = amplitude * v;
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Linear chirp ───────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_chirp(
    double  f0,
    double  f1,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(f0) || !valid_freq(f1))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double T    = (double)(num_samples - 1) / sample_rate;  /* total duration */
    const double k    = (f1 - f0) / T;                            /* chirp rate Hz/s */
    const double dt   = 1.0 / sample_rate;
    for (int64_t i = 0; i < num_samples; ++i) {
        double t  = (double)i * dt;
        double ph = HALA_TWO_PI * (f0 * t + 0.5 * k * t * t);
        buf[i] = amplitude * std::cos(ph);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Logarithmic chirp ──────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_chirp_log(
    double  f0,
    double  f1,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(f0) || !valid_freq(f1))
        return nullptr;
    if (f0 <= 0.0 || f1 <= 0.0)
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double T   = (double)(num_samples - 1) / sample_rate;
    const double dt  = 1.0 / sample_rate;
    const double lnR = std::log(f1 / f0);   /* log frequency ratio */

    for (int64_t i = 0; i < num_samples; ++i) {
        double t  = (double)i * dt;
        /* Instantaneous phase: 2*pi*f0*T/ln(f1/f0) * (exp(t/T * ln(f1/f0)) - 1) */
        double ph = HALA_TWO_PI * f0 * T / lnR * (std::exp(t / T * lnR) - 1.0);
        buf[i] = amplitude * std::cos(ph);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── White noise (xoshiro256**) ─────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_white_noise(
    double   sample_rate,
    int64_t  num_samples,
    double   amplitude,
    uint64_t seed)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    Xoshiro256ss rng(seed);
    for (int64_t i = 0; i < num_samples; ++i) {
        /* Map [0,1) → [-1,1) then scale */
        buf[i] = amplitude * (2.0 * rng.next_f64() - 1.0);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Pink noise (Voss-McCartney, 16 octave rows) ────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_pink_noise(
    double   sample_rate,
    int64_t  num_samples,
    double   amplitude,
    uint64_t seed)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    static constexpr int ROWS = 16;
    Xoshiro256ss rng(seed);

    /* Initialise each row with a random value in [-1,1) */
    double rows[ROWS];
    double running_sum = 0.0;
    for (int r = 0; r < ROWS; ++r) {
        rows[r]      = 2.0 * rng.next_f64() - 1.0;
        running_sum += rows[r];
    }

    /* Normalisation factor: sum of ROWS values each in [-1,1] → max = ROWS */
    const double norm = amplitude / (double)ROWS;

    for (int64_t i = 0; i < num_samples; ++i) {
        /* Find lowest set bit of (i+1) to determine which row to update */
        uint64_t idx = (uint64_t)(i + 1);
        int row = 0;
        /* __builtin_ctzll / _BitScanForward64 equivalent via loop (portable) */
        uint64_t tmp = idx;
        while (row < ROWS - 1 && (tmp & 1ULL) == 0) {
            ++row;
            tmp >>= 1;
        }
        row = row % ROWS;

        double old_val    = rows[row];
        double new_val    = 2.0 * rng.next_f64() - 1.0;
        rows[row]         = new_val;
        running_sum      += (new_val - old_val);

        /* White contribution for this sample */
        double white = 2.0 * rng.next_f64() - 1.0;
        buf[i] = (running_sum + white) * norm;
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Impulse ─────────────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_impulse(
    double  sample_rate,
    int64_t num_samples,
    int64_t impulse_pos)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;
    if (impulse_pos < 0 || impulse_pos >= num_samples)
        return nullptr;

    double* buf = (double*)std::calloc((size_t)num_samples, sizeof(double));
    if (!buf) return nullptr;

    buf[impulse_pos] = 1.0;

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Step signal ─────────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_step(
    double  sample_rate,
    int64_t num_samples,
    int64_t step_pos,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;
    if (step_pos < 0 || step_pos >= num_samples)
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    for (int64_t i = 0; i < num_samples; ++i)
        buf[i] = (i >= step_pos) ? amplitude : 0.0;

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── DC signal ───────────────────────────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_dc(
    double  sample_rate,
    int64_t num_samples,
    double  value)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    for (int64_t i = 0; i < num_samples; ++i)
        buf[i] = value;

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Damped sine (exponentially decaying sinusoid) ──────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_damped_sine(
    double  freq,
    double  decay_rate,   /* neper/s; positive → decay */
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(freq))
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double dt    = 1.0 / sample_rate;
    const double omega = HALA_TWO_PI * freq;
    for (int64_t i = 0; i < num_samples; ++i) {
        double t  = (double)i * dt;
        buf[i] = amplitude * std::exp(-decay_rate * t) * std::sin(omega * t);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Gaussian pulse ──────────────────────────────────────────────── */
/*
 * Model: x(t) = A * exp(-a * t^2) * cos(2*pi*fc*t)
 * where  a = (pi * bw * fc)^2 / (-log(ref))
 * ref = -6 dB point → ref = 0.5 (power), so -log(0.5) = log(2)
 * Pulse is centred at t = 0 (middle of the buffer).
 */
HALA_EXPORT hala_signal_t* hala_signal_gen_gaussian_pulse(
    double  center_freq,   /* fc, Hz */
    double  bandwidth,     /* fractional bandwidth at -6 dB */
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples) || !valid_freq(center_freq))
        return nullptr;
    if (bandwidth <= 0.0)
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    static constexpr double ref = 0.5;   /* -6 dB power reference */
    const double a     = (HALA_PI * bandwidth * center_freq) *
                         (HALA_PI * bandwidth * center_freq) /
                         (-std::log(ref));
    const double omega = HALA_TWO_PI * center_freq;
    const double dt    = 1.0 / sample_rate;
    /* Centre the pulse at the midpoint of the buffer */
    const double t0    = (double)(num_samples - 1) * 0.5 * dt;

    for (int64_t i = 0; i < num_samples; ++i) {
        double t  = (double)i * dt - t0;
        buf[i] = amplitude * std::exp(-a * t * t) * std::cos(omega * t);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── Multitone (sum of sinusoids) ───────────────────────────────── */
HALA_EXPORT hala_signal_t* hala_signal_gen_multitone(
    const double* freqs,
    const double* amplitudes,
    const double* phases,
    int32_t       num_tones,
    double        sample_rate,
    int64_t       num_samples)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;
    if (!freqs || !amplitudes || !phases || num_tones <= 0)
        return nullptr;

    /* Validate each tone frequency */
    for (int32_t k = 0; k < num_tones; ++k) {
        if (!valid_freq(freqs[k]))
            return nullptr;
    }

    double* buf = (double*)std::calloc((size_t)num_samples, sizeof(double));
    if (!buf) return nullptr;

    const double dt = 1.0 / sample_rate;
    for (int32_t k = 0; k < num_tones; ++k) {
        const double omega = HALA_TWO_PI * freqs[k];
        const double amp   = amplitudes[k];
        const double ph    = phases[k];
        for (int64_t i = 0; i < num_samples; ++i)
            buf[i] += amp * std::sin(omega * (double)i * dt + ph);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── AM modulated signal ─────────────────────────────────────────── */
/*
 * x(t) = A * (1 + m * cos(2*pi*fm*t)) * cos(2*pi*fc*t)
 * where m = mod_depth (0..1 for standard AM, >1 for over-modulation)
 */
HALA_EXPORT hala_signal_t* hala_signal_gen_am(
    double  carrier_freq,
    double  mod_freq,
    double  mod_depth,
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;
    if (!valid_freq(carrier_freq) || !valid_freq(mod_freq))
        return nullptr;
    if (mod_depth < 0.0)
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double dt      = 1.0 / sample_rate;
    const double omega_c = HALA_TWO_PI * carrier_freq;
    const double omega_m = HALA_TWO_PI * mod_freq;

    for (int64_t i = 0; i < num_samples; ++i) {
        double t    = (double)i * dt;
        double env  = 1.0 + mod_depth * std::cos(omega_m * t);
        buf[i] = amplitude * env * std::cos(omega_c * t);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

/* ── FM modulated signal ─────────────────────────────────────────── */
/*
 * x(t) = A * cos(2*pi*fc*t + beta*sin(2*pi*fm*t))
 * where beta = freq_deviation / mod_freq  (modulation index)
 */
HALA_EXPORT hala_signal_t* hala_signal_gen_fm(
    double  carrier_freq,
    double  mod_freq,
    double  freq_deviation,  /* Hz */
    double  sample_rate,
    int64_t num_samples,
    double  amplitude)
{
    if (!valid_base(sample_rate, num_samples))
        return nullptr;
    if (!valid_freq(carrier_freq) || !valid_freq(mod_freq))
        return nullptr;
    if (freq_deviation < 0.0)
        return nullptr;

    double* buf = (double*)std::malloc((size_t)num_samples * sizeof(double));
    if (!buf) return nullptr;

    const double dt      = 1.0 / sample_rate;
    const double omega_c = HALA_TWO_PI * carrier_freq;
    const double omega_m = HALA_TWO_PI * mod_freq;
    const double beta    = freq_deviation / mod_freq;

    for (int64_t i = 0; i < num_samples; ++i) {
        double t  = (double)i * dt;
        double ph = omega_c * t + beta * std::sin(omega_m * t);
        buf[i] = amplitude * std::cos(ph);
    }

    hala_signal_t* sig = make_signal(buf, num_samples, sample_rate);
    std::free(buf);
    return sig;
}

} /* extern "C" */
