/******************************************************************************
 * hala_audio.c
 *
 * Comprehensive audio processing: synthesis, effects, filters, spectrum
 * analysis, feature extraction, and WAV I/O.
 *
 * Pure C11, no external dependencies beyond math.h / stdlib.h / string.h /
 * stdio.h / float.h.
 *
 * Copyright (c) HaLa Project
 ******************************************************************************/

#include "hala_algorithms.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HA_MAX_COMB     8
#define HA_MAX_ALLPASS  4
#define HA_MAX_HARMONICS 64

/* ========================================================================== */
/*  INTERNAL: radix-2 Cooley-Tukey FFT                                        */
/* ========================================================================== */

static int ha_next_pow2(int n)
{
    if (n <= 1) return 1;
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

static void ha_bit_reverse(double *re, double *im, int n)
{
    int j = 0;
    for (int i = 0; i < n - 1; ++i) {
        if (i < j) {
            double t;
            t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
        int m = n >> 1;
        while (m >= 1 && j >= m) { j -= m; m >>= 1; }
        j += m;
    }
}

static void ha_fft_core(double *re, double *im, int n, int inverse)
{
    ha_bit_reverse(re, im, n);
    for (int len = 2; len <= n; len <<= 1) {
        double ang = 2.0 * M_PI / len * (inverse ? -1.0 : 1.0);
        double w_re = cos(ang), w_im = sin(ang);
        for (int i = 0; i < n; i += len) {
            double cur_re = 1.0, cur_im = 0.0;
            for (int j = 0; j < len / 2; ++j) {
                double u_re = re[i + j];
                double u_im = im[i + j];
                double v_re = re[i + j + len / 2] * cur_re - im[i + j + len / 2] * cur_im;
                double v_im = re[i + j + len / 2] * cur_im + im[i + j + len / 2] * cur_re;
                re[i + j] = u_re + v_re;
                im[i + j] = u_im + v_im;
                re[i + j + len / 2] = u_re - v_re;
                im[i + j + len / 2] = u_im - v_im;
                double tmp = cur_re * w_re - cur_im * w_im;
                cur_im = cur_re * w_im + cur_im * w_re;
                cur_re = tmp;
            }
        }
    }
    if (inverse) {
        for (int i = 0; i < n; ++i) {
            re[i] /= n;
            im[i] /= n;
        }
    }
}

/* Real-valued FFT: input n real samples, output n/2+1 complex bins */
static void ha_rfft(const double *x, int n, double *out_re, double *out_im)
{
    int nfft = ha_next_pow2(n);
    double *re = (double *)calloc(nfft, sizeof(double));
    double *im = (double *)calloc(nfft, sizeof(double));
    if (!re || !im) { free(re); free(im); return; }
    memcpy(re, x, n * sizeof(double));
    ha_fft_core(re, im, nfft, 0);
    int bins = nfft / 2 + 1;
    memcpy(out_re, re, bins * sizeof(double));
    memcpy(out_im, im, bins * sizeof(double));
    free(re);
    free(im);
}

/* Inverse real FFT: n/2+1 complex bins -> n real samples */
static void ha_irfft(const double *in_re, const double *in_im, int nfft, double *out)
{
    double *re = (double *)calloc(nfft, sizeof(double));
    double *im = (double *)calloc(nfft, sizeof(double));
    if (!re || !im) { free(re); free(im); return; }
    int bins = nfft / 2 + 1;
    memcpy(re, in_re, bins * sizeof(double));
    memcpy(im, in_im, bins * sizeof(double));
    for (int i = 1; i < nfft / 2; ++i) {
        re[nfft - i] = re[i];
        im[nfft - i] = -im[i];
    }
    ha_fft_core(re, im, nfft, 1);
    memcpy(out, re, nfft * sizeof(double));
    free(re);
    free(im);
}

/* ========================================================================== */
/*  INTERNAL: Window functions                                                 */
/* ========================================================================== */

static void ha_window_hann(double *w, int n)
{
    for (int i = 0; i < n; ++i)
        w[i] = 0.5 * (1.0 - cos(2.0 * M_PI * i / (n - 1)));
}

static void ha_window_hamming(double *w, int n)
{
    for (int i = 0; i < n; ++i)
        w[i] = 0.54 - 0.46 * cos(2.0 * M_PI * i / (n - 1));
}

static void ha_window_blackman(double *w, int n)
{
    for (int i = 0; i < n; ++i)
        w[i] = 0.42 - 0.5 * cos(2.0 * M_PI * i / (n - 1))
                     + 0.08 * cos(4.0 * M_PI * i / (n - 1));
}

/* ========================================================================== */
/*  INTERNAL: Simple LCG PRNG                                                  */
/* ========================================================================== */

typedef struct { uint64_t state; } ha_rng_t;

static ha_rng_t ha_rng_seed(uint64_t s)
{
    ha_rng_t r;
    r.state = s ? s : 0x12345678ABCDEF01ULL;
    return r;
}

static double ha_rng_uniform(ha_rng_t *r)
{
    r->state = r->state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)(r->state >> 11) / (double)(1ULL << 53);
}

static double ha_rng_normal(ha_rng_t *r)
{
    double u1 = ha_rng_uniform(r);
    double u2 = ha_rng_uniform(r);
    if (u1 < 1e-15) u1 = 1e-15;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* ========================================================================== */
/*  Oscillators / Synthesis                                                    */
/* ========================================================================== */

void ha_audio_sine(double *out, int n, double freq, double sample_rate, double phase)
{
    double inc = 2.0 * M_PI * freq / sample_rate;
    for (int i = 0; i < n; ++i)
        out[i] = sin(phase + inc * i);
}

void ha_audio_square(double *out, int n, double freq, double sample_rate, double phase)
{
    double inc = 2.0 * M_PI * freq / sample_rate;
    for (int i = 0; i < n; ++i) {
        double t = fmod(phase + inc * i, 2.0 * M_PI);
        if (t < 0) t += 2.0 * M_PI;
        out[i] = (t < M_PI) ? 1.0 : -1.0;
    }
}

void ha_audio_sawtooth(double *out, int n, double freq, double sample_rate, double phase)
{
    double inc = 2.0 * M_PI * freq / sample_rate;
    for (int i = 0; i < n; ++i) {
        double t = fmod(phase + inc * i, 2.0 * M_PI);
        if (t < 0) t += 2.0 * M_PI;
        out[i] = t / M_PI - 1.0;
    }
}

void ha_audio_triangle(double *out, int n, double freq, double sample_rate, double phase)
{
    double inc = 2.0 * M_PI * freq / sample_rate;
    for (int i = 0; i < n; ++i) {
        double t = fmod(phase + inc * i, 2.0 * M_PI);
        if (t < 0) t += 2.0 * M_PI;
        out[i] = (t < M_PI) ? (2.0 * t / M_PI - 1.0) : (3.0 - 2.0 * t / M_PI);
    }
}

void ha_audio_white_noise(double *out, int n, uint64_t seed)
{
    ha_rng_t rng = ha_rng_seed(seed);
    for (int i = 0; i < n; ++i)
        out[i] = 2.0 * ha_rng_uniform(&rng) - 1.0;
}

void ha_audio_pink_noise(double *out, int n, uint64_t seed)
{
    ha_rng_t rng = ha_rng_seed(seed);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (int i = 0; i < n; ++i) {
        double white = ha_rng_normal(&rng);
        b0 = 0.99886 * b0 + white * 0.0555179;
        b1 = 0.99332 * b1 + white * 0.0750759;
        b2 = 0.96900 * b2 + white * 0.1538520;
        b3 = 0.86650 * b3 + white * 0.3104856;
        b4 = 0.55000 * b4 + white * 0.5329522;
        b5 = -0.7616 * b5 - white * 0.0168980;
        out[i] = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362) * 0.11;
        b6 = white * 0.115926;
    }
}

/* FM synthesis */
void ha_audio_fm_synth(double *out, int n, double carrier_freq, double mod_freq,
                       double mod_index, double sample_rate)
{
    double c_inc = 2.0 * M_PI * carrier_freq / sample_rate;
    double m_inc = 2.0 * M_PI * mod_freq / sample_rate;
    for (int i = 0; i < n; ++i)
        out[i] = sin(c_inc * i + mod_index * sin(m_inc * i));
}

/* Additive synthesis */
void ha_audio_additive(double *out, int n, double fundamental, double sample_rate,
                       const double *amplitudes, int num_harmonics)
{
    if (num_harmonics > HA_MAX_HARMONICS) num_harmonics = HA_MAX_HARMONICS;
    memset(out, 0, n * sizeof(double));
    for (int h = 0; h < num_harmonics; ++h) {
        double freq = fundamental * (h + 1);
        double inc = 2.0 * M_PI * freq / sample_rate;
        double amp = amplitudes[h];
        for (int i = 0; i < n; ++i)
            out[i] += amp * sin(inc * i);
    }
}

/* Karplus-Strong plucked string */
void ha_audio_karplus_strong(double *out, int n, double freq, double sample_rate,
                             double decay, uint64_t seed)
{
    int period = (int)(sample_rate / freq);
    if (period < 1) period = 1;
    double *buf = (double *)calloc(period, sizeof(double));
    if (!buf) return;
    ha_rng_t rng = ha_rng_seed(seed);
    for (int i = 0; i < period; ++i)
        buf[i] = 2.0 * ha_rng_uniform(&rng) - 1.0;
    int idx = 0;
    for (int i = 0; i < n; ++i) {
        out[i] = buf[idx];
        int next = (idx + 1) % period;
        buf[idx] = decay * 0.5 * (buf[idx] + buf[next]);
        idx = next;
    }
    free(buf);
}

/* Wavetable synthesis */
void ha_audio_wavetable(double *out, int n, const double *table, int table_size,
                        double freq, double sample_rate)
{
    double phase = 0.0;
    double inc = freq * table_size / sample_rate;
    for (int i = 0; i < n; ++i) {
        int idx = (int)phase;
        double frac = phase - idx;
        idx = idx % table_size;
        int next = (idx + 1) % table_size;
        out[i] = table[idx] * (1.0 - frac) + table[next] * frac;
        phase += inc;
        while (phase >= table_size) phase -= table_size;
    }
}

/* ========================================================================== */
/*  Filters                                                                    */
/* ========================================================================== */

/* Biquad filter (Direct Form II Transposed) */
typedef struct {
    double b0, b1, b2, a1, a2;
    double z1, z2;
} ha_biquad_t;

static double ha_biquad_process(ha_biquad_t *f, double x)
{
    double y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

static void ha_biquad_lowpass(ha_biquad_t *f, double freq, double q, double sr)
{
    double w0 = 2.0 * M_PI * freq / sr;
    double alpha = sin(w0) / (2.0 * q);
    double cos_w0 = cos(w0);
    double a0 = 1.0 + alpha;
    f->b0 = ((1.0 - cos_w0) / 2.0) / a0;
    f->b1 = (1.0 - cos_w0) / a0;
    f->b2 = f->b0;
    f->a1 = (-2.0 * cos_w0) / a0;
    f->a2 = (1.0 - alpha) / a0;
    f->z1 = f->z2 = 0.0;
}

static void ha_biquad_highpass(ha_biquad_t *f, double freq, double q, double sr)
{
    double w0 = 2.0 * M_PI * freq / sr;
    double alpha = sin(w0) / (2.0 * q);
    double cos_w0 = cos(w0);
    double a0 = 1.0 + alpha;
    f->b0 = ((1.0 + cos_w0) / 2.0) / a0;
    f->b1 = (-(1.0 + cos_w0)) / a0;
    f->b2 = f->b0;
    f->a1 = (-2.0 * cos_w0) / a0;
    f->a2 = (1.0 - alpha) / a0;
    f->z1 = f->z2 = 0.0;
}

static void ha_biquad_bandpass(ha_biquad_t *f, double freq, double q, double sr)
{
    double w0 = 2.0 * M_PI * freq / sr;
    double alpha = sin(w0) / (2.0 * q);
    double cos_w0 = cos(w0);
    double a0 = 1.0 + alpha;
    f->b0 = alpha / a0;
    f->b1 = 0.0;
    f->b2 = -alpha / a0;
    f->a1 = (-2.0 * cos_w0) / a0;
    f->a2 = (1.0 - alpha) / a0;
    f->z1 = f->z2 = 0.0;
}

static void ha_biquad_notch(ha_biquad_t *f, double freq, double q, double sr)
{
    double w0 = 2.0 * M_PI * freq / sr;
    double alpha = sin(w0) / (2.0 * q);
    double cos_w0 = cos(w0);
    double a0 = 1.0 + alpha;
    f->b0 = 1.0 / a0;
    f->b1 = (-2.0 * cos_w0) / a0;
    f->b2 = 1.0 / a0;
    f->a1 = (-2.0 * cos_w0) / a0;
    f->a2 = (1.0 - alpha) / a0;
    f->z1 = f->z2 = 0.0;
}

static void ha_biquad_peaking(ha_biquad_t *f, double freq, double q, double gain_db, double sr)
{
    double w0 = 2.0 * M_PI * freq / sr;
    double A = pow(10.0, gain_db / 40.0);
    double alpha = sin(w0) / (2.0 * q);
    double cos_w0 = cos(w0);
    double a0 = 1.0 + alpha / A;
    f->b0 = (1.0 + alpha * A) / a0;
    f->b1 = (-2.0 * cos_w0) / a0;
    f->b2 = (1.0 - alpha * A) / a0;
    f->a1 = (-2.0 * cos_w0) / a0;
    f->a2 = (1.0 - alpha / A) / a0;
    f->z1 = f->z2 = 0.0;
}

static void ha_biquad_lowshelf(ha_biquad_t *f, double freq, double gain_db, double sr)
{
    double w0 = 2.0 * M_PI * freq / sr;
    double A = pow(10.0, gain_db / 40.0);
    double alpha = sin(w0) / 2.0 * sqrt((A + 1.0 / A) * (1.0 / 1.0 - 1.0) + 2.0);
    double cos_w0 = cos(w0);
    double sq = 2.0 * sqrt(A) * alpha;
    double a0 = (A + 1.0) + (A - 1.0) * cos_w0 + sq;
    f->b0 = (A * ((A + 1.0) - (A - 1.0) * cos_w0 + sq)) / a0;
    f->b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cos_w0)) / a0;
    f->b2 = (A * ((A + 1.0) - (A - 1.0) * cos_w0 - sq)) / a0;
    f->a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cos_w0)) / a0;
    f->a2 = ((A + 1.0) + (A - 1.0) * cos_w0 - sq) / a0;
    f->z1 = f->z2 = 0.0;
}

static void ha_biquad_highshelf(ha_biquad_t *f, double freq, double gain_db, double sr)
{
    double w0 = 2.0 * M_PI * freq / sr;
    double A = pow(10.0, gain_db / 40.0);
    double alpha = sin(w0) / 2.0 * sqrt((A + 1.0 / A) * (1.0 / 1.0 - 1.0) + 2.0);
    double cos_w0 = cos(w0);
    double sq = 2.0 * sqrt(A) * alpha;
    double a0 = (A + 1.0) - (A - 1.0) * cos_w0 + sq;
    f->b0 = (A * ((A + 1.0) + (A - 1.0) * cos_w0 + sq)) / a0;
    f->b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cos_w0)) / a0;
    f->b2 = (A * ((A + 1.0) + (A - 1.0) * cos_w0 - sq)) / a0;
    f->a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cos_w0)) / a0;
    f->a2 = ((A + 1.0) - (A - 1.0) * cos_w0 - sq) / a0;
    f->z1 = f->z2 = 0.0;
}

/* Public filter functions */
void ha_audio_lowpass(double *data, int n, double cutoff, double q, double sample_rate)
{
    ha_biquad_t f;
    ha_biquad_lowpass(&f, cutoff, q, sample_rate);
    for (int i = 0; i < n; ++i)
        data[i] = ha_biquad_process(&f, data[i]);
}

void ha_audio_highpass(double *data, int n, double cutoff, double q, double sample_rate)
{
    ha_biquad_t f;
    ha_biquad_highpass(&f, cutoff, q, sample_rate);
    for (int i = 0; i < n; ++i)
        data[i] = ha_biquad_process(&f, data[i]);
}

void ha_audio_bandpass(double *data, int n, double center, double q, double sample_rate)
{
    ha_biquad_t f;
    ha_biquad_bandpass(&f, center, q, sample_rate);
    for (int i = 0; i < n; ++i)
        data[i] = ha_biquad_process(&f, data[i]);
}

void ha_audio_notch(double *data, int n, double center, double q, double sample_rate)
{
    ha_biquad_t f;
    ha_biquad_notch(&f, center, q, sample_rate);
    for (int i = 0; i < n; ++i)
        data[i] = ha_biquad_process(&f, data[i]);
}

void ha_audio_peaking_eq(double *data, int n, double center, double q,
                         double gain_db, double sample_rate)
{
    ha_biquad_t f;
    ha_biquad_peaking(&f, center, q, gain_db, sample_rate);
    for (int i = 0; i < n; ++i)
        data[i] = ha_biquad_process(&f, data[i]);
}

void ha_audio_low_shelf(double *data, int n, double freq, double gain_db, double sample_rate)
{
    ha_biquad_t f;
    ha_biquad_lowshelf(&f, freq, gain_db, sample_rate);
    for (int i = 0; i < n; ++i)
        data[i] = ha_biquad_process(&f, data[i]);
}

void ha_audio_high_shelf(double *data, int n, double freq, double gain_db, double sample_rate)
{
    ha_biquad_t f;
    ha_biquad_highshelf(&f, freq, gain_db, sample_rate);
    for (int i = 0; i < n; ++i)
        data[i] = ha_biquad_process(&f, data[i]);
}

/* DC blocker: y[n] = x[n] - x[n-1] + R * y[n-1] */
void ha_audio_dc_blocker(double *data, int n, double r)
{
    double xprev = 0.0, yprev = 0.0;
    for (int i = 0; i < n; ++i) {
        double y = data[i] - xprev + r * yprev;
        xprev = data[i];
        yprev = y;
        data[i] = y;
    }
}

/* Moog ladder filter (simplified 4-pole) */
void ha_audio_moog_ladder(double *data, int n, double cutoff, double resonance,
                          double sample_rate)
{
    double f = 2.0 * cutoff / sample_rate;
    if (f > 0.99) f = 0.99;
    double k = 4.0 * resonance;
    double y1 = 0, y2 = 0, y3 = 0, y4 = 0;
    for (int i = 0; i < n; ++i) {
        double x = data[i] - k * y4;
        y1 += f * (tanh(x) - tanh(y1));
        y2 += f * (tanh(y1) - tanh(y2));
        y3 += f * (tanh(y2) - tanh(y3));
        y4 += f * (tanh(y3) - tanh(y4));
        data[i] = y4;
    }
}

/* ========================================================================== */
/*  Effects                                                                    */
/* ========================================================================== */

/* Simple delay line */
void ha_audio_delay(double *data, int n, double delay_sec, double feedback,
                    double mix, double sample_rate)
{
    int delay_samples = (int)(delay_sec * sample_rate);
    if (delay_samples < 1) delay_samples = 1;
    double *buf = (double *)calloc(delay_samples, sizeof(double));
    if (!buf) return;
    int pos = 0;
    for (int i = 0; i < n; ++i) {
        double delayed = buf[pos];
        buf[pos] = data[i] + feedback * delayed;
        data[i] = data[i] * (1.0 - mix) + delayed * mix;
        pos = (pos + 1) % delay_samples;
    }
    free(buf);
}

/* Freeverb-style reverb (Schroeder-Moorer) */
void ha_audio_reverb(double *data, int n, double room_size, double damping,
                     double mix, double sample_rate)
{
    static const int comb_lengths[HA_MAX_COMB] = {
        1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617
    };
    static const int allpass_lengths[HA_MAX_ALLPASS] = {
        556, 441, 341, 225
    };

    double scale = sample_rate / 44100.0;

    /* Allocate comb filters */
    double *comb_buf[HA_MAX_COMB];
    int comb_len[HA_MAX_COMB];
    int comb_pos[HA_MAX_COMB];
    double comb_filt[HA_MAX_COMB];

    for (int c = 0; c < HA_MAX_COMB; ++c) {
        comb_len[c] = (int)(comb_lengths[c] * scale);
        if (comb_len[c] < 1) comb_len[c] = 1;
        comb_buf[c] = (double *)calloc(comb_len[c], sizeof(double));
        comb_pos[c] = 0;
        comb_filt[c] = 0.0;
    }

    /* Allocate allpass filters */
    double *ap_buf[HA_MAX_ALLPASS];
    int ap_len[HA_MAX_ALLPASS];
    int ap_pos[HA_MAX_ALLPASS];

    for (int a = 0; a < HA_MAX_ALLPASS; ++a) {
        ap_len[a] = (int)(allpass_lengths[a] * scale);
        if (ap_len[a] < 1) ap_len[a] = 1;
        ap_buf[a] = (double *)calloc(ap_len[a], sizeof(double));
        ap_pos[a] = 0;
    }

    double fb = room_size * 0.98;

    for (int i = 0; i < n; ++i) {
        double input = data[i];
        double out = 0.0;

        /* Parallel comb filters */
        for (int c = 0; c < HA_MAX_COMB; ++c) {
            double val = comb_buf[c][comb_pos[c]];
            comb_filt[c] = val * (1.0 - damping) + comb_filt[c] * damping;
            comb_buf[c][comb_pos[c]] = input + comb_filt[c] * fb;
            comb_pos[c] = (comb_pos[c] + 1) % comb_len[c];
            out += val;
        }

        /* Series allpass filters */
        for (int a = 0; a < HA_MAX_ALLPASS; ++a) {
            double buf_val = ap_buf[a][ap_pos[a]];
            double temp = out + buf_val * (-0.5);
            ap_buf[a][ap_pos[a]] = out + buf_val * 0.5;
            out = temp + buf_val;
            ap_pos[a] = (ap_pos[a] + 1) % ap_len[a];
        }

        data[i] = input * (1.0 - mix) + out * mix * 0.15;
    }

    for (int c = 0; c < HA_MAX_COMB; ++c) free(comb_buf[c]);
    for (int a = 0; a < HA_MAX_ALLPASS; ++a) free(ap_buf[a]);
}

/* Chorus effect */
void ha_audio_chorus(double *data, int n, double rate, double depth,
                     double mix, double sample_rate)
{
    int max_delay = (int)(0.03 * sample_rate) + 1;
    double *buf = (double *)calloc(max_delay, sizeof(double));
    if (!buf) return;
    int pos = 0;
    double lfo_inc = 2.0 * M_PI * rate / sample_rate;
    for (int i = 0; i < n; ++i) {
        buf[pos] = data[i];
        double lfo = 0.5 + 0.5 * sin(lfo_inc * i);
        double delay = depth * 0.02 * sample_rate * lfo;
        int d_int = (int)delay;
        double d_frac = delay - d_int;
        int idx0 = (pos - d_int + max_delay) % max_delay;
        int idx1 = (idx0 - 1 + max_delay) % max_delay;
        double delayed = buf[idx0] * (1.0 - d_frac) + buf[idx1] * d_frac;
        data[i] = data[i] * (1.0 - mix) + delayed * mix;
        pos = (pos + 1) % max_delay;
    }
    free(buf);
}

/* Flanger effect */
void ha_audio_flanger(double *data, int n, double rate, double depth,
                      double feedback, double mix, double sample_rate)
{
    int max_delay = (int)(0.01 * sample_rate) + 1;
    double *buf = (double *)calloc(max_delay, sizeof(double));
    if (!buf) return;
    int pos = 0;
    double lfo_inc = 2.0 * M_PI * rate / sample_rate;
    for (int i = 0; i < n; ++i) {
        double lfo = 0.5 + 0.5 * sin(lfo_inc * i);
        double delay = depth * 0.005 * sample_rate * lfo;
        int d_int = (int)delay;
        double d_frac = delay - d_int;
        int idx0 = (pos - d_int + max_delay) % max_delay;
        int idx1 = (idx0 - 1 + max_delay) % max_delay;
        double delayed = buf[idx0] * (1.0 - d_frac) + buf[idx1] * d_frac;
        buf[pos] = data[i] + feedback * delayed;
        data[i] = data[i] * (1.0 - mix) + delayed * mix;
        pos = (pos + 1) % max_delay;
    }
    free(buf);
}

/* Phaser effect (4-stage allpass) */
void ha_audio_phaser(double *data, int n, double rate, double depth,
                     double feedback, double mix, double sample_rate)
{
    double lfo_inc = 2.0 * M_PI * rate / sample_rate;
    double ap_y[4] = {0, 0, 0, 0};
    double ap_x[4] = {0, 0, 0, 0};
    double fb_val = 0.0;
    for (int i = 0; i < n; ++i) {
        double lfo = sin(lfo_inc * i);
        double d = 0.5 + 0.4 * depth * lfo;
        double input = data[i] + feedback * fb_val;
        double y = input;
        for (int s = 0; s < 4; ++s) {
            double new_y = -d * y + ap_x[s] + d * ap_y[s];
            ap_x[s] = y;
            ap_y[s] = new_y;
            y = new_y;
        }
        fb_val = y;
        data[i] = data[i] * (1.0 - mix) + y * mix;
    }
}

/* Distortion (soft clipping via tanh) */
void ha_audio_distortion(double *data, int n, double drive, double mix)
{
    for (int i = 0; i < n; ++i) {
        double wet = tanh(data[i] * drive);
        data[i] = data[i] * (1.0 - mix) + wet * mix;
    }
}

/* Compressor */
void ha_audio_compressor(double *data, int n, double threshold_db, double ratio,
                         double attack_ms, double release_ms, double sample_rate)
{
    double threshold = pow(10.0, threshold_db / 20.0);
    double attack = exp(-1.0 / (attack_ms * 0.001 * sample_rate));
    double release = exp(-1.0 / (release_ms * 0.001 * sample_rate));
    double env = 0.0;
    for (int i = 0; i < n; ++i) {
        double abs_val = fabs(data[i]);
        if (abs_val > env)
            env = attack * env + (1.0 - attack) * abs_val;
        else
            env = release * env + (1.0 - release) * abs_val;
        if (env > threshold) {
            double gain_db = 20.0 * log10(env / threshold);
            double reduction = gain_db * (1.0 - 1.0 / ratio);
            double gain = pow(10.0, -reduction / 20.0);
            data[i] *= gain;
        }
    }
}

/* Limiter */
void ha_audio_limiter(double *data, int n, double threshold_db, double release_ms,
                      double sample_rate)
{
    double threshold = pow(10.0, threshold_db / 20.0);
    double release = exp(-1.0 / (release_ms * 0.001 * sample_rate));
    double gain = 1.0;
    for (int i = 0; i < n; ++i) {
        double abs_val = fabs(data[i]);
        double target = (abs_val > threshold) ? threshold / abs_val : 1.0;
        if (target < gain)
            gain = target;
        else
            gain = release * gain + (1.0 - release) * target;
        data[i] *= gain;
    }
}

/* Noise gate */
void ha_audio_noise_gate(double *data, int n, double threshold_db,
                         double attack_ms, double release_ms, double sample_rate)
{
    double threshold = pow(10.0, threshold_db / 20.0);
    double attack = exp(-1.0 / (attack_ms * 0.001 * sample_rate));
    double release = exp(-1.0 / (release_ms * 0.001 * sample_rate));
    double env = 0.0;
    double gate = 0.0;
    for (int i = 0; i < n; ++i) {
        double abs_val = fabs(data[i]);
        env = (abs_val > env) ? attack * env + (1.0 - attack) * abs_val
                              : release * env + (1.0 - release) * abs_val;
        double target = (env > threshold) ? 1.0 : 0.0;
        gate += 0.01 * (target - gate);
        data[i] *= gate;
    }
}

/* Tremolo */
void ha_audio_tremolo(double *data, int n, double rate, double depth, double sample_rate)
{
    double inc = 2.0 * M_PI * rate / sample_rate;
    for (int i = 0; i < n; ++i) {
        double mod = 1.0 - depth * 0.5 * (1.0 + sin(inc * i));
        data[i] *= mod;
    }
}

/* Vibrato */
void ha_audio_vibrato(double *data, int n, double rate, double depth, double sample_rate)
{
    int max_delay = (int)(depth * 0.01 * sample_rate) + 2;
    double *buf = (double *)calloc(max_delay, sizeof(double));
    if (!buf) return;
    double *out = (double *)malloc(n * sizeof(double));
    if (!out) { free(buf); return; }
    int pos = 0;
    double lfo_inc = 2.0 * M_PI * rate / sample_rate;
    for (int i = 0; i < n; ++i) {
        buf[pos] = data[i];
        double lfo = 0.5 + 0.5 * sin(lfo_inc * i);
        double delay = depth * 0.005 * sample_rate * lfo;
        int d_int = (int)delay;
        double d_frac = delay - d_int;
        int idx0 = (pos - d_int + max_delay) % max_delay;
        int idx1 = (idx0 - 1 + max_delay) % max_delay;
        out[i] = buf[idx0] * (1.0 - d_frac) + buf[idx1] * d_frac;
        pos = (pos + 1) % max_delay;
    }
    memcpy(data, out, n * sizeof(double));
    free(buf);
    free(out);
}

/* Pitch shift (simple time-domain via resampling + overlap-add) */
void ha_audio_pitch_shift(double *data, int n, double semitones, double sample_rate)
{
    double ratio = pow(2.0, semitones / 12.0);
    int frame_size = 2048;
    int hop = frame_size / 4;
    double *window = (double *)malloc(frame_size * sizeof(double));
    double *out = (double *)calloc(n, sizeof(double));
    double *norm = (double *)calloc(n, sizeof(double));
    if (!window || !out || !norm) {
        free(window); free(out); free(norm); return;
    }
    ha_window_hann(window, frame_size);

    for (int start = 0; start + frame_size <= n; start += hop) {
        for (int j = 0; j < frame_size; ++j) {
            double src_pos = j * ratio;
            int src_int = (int)src_pos;
            double src_frac = src_pos - src_int;
            double val = 0.0;
            if (start + src_int + 1 < n) {
                val = data[start + src_int] * (1.0 - src_frac)
                    + data[start + src_int + 1] * src_frac;
            } else if (start + src_int < n) {
                val = data[start + src_int];
            }
            if (start + j < n) {
                out[start + j] += val * window[j];
                norm[start + j] += window[j] * window[j];
            }
        }
    }
    for (int i = 0; i < n; ++i) {
        if (norm[i] > 1e-10)
            data[i] = out[i] / norm[i];
    }
    free(window);
    free(out);
    free(norm);
}

/* ========================================================================== */
/*  Spectrum Analysis                                                          */
/* ========================================================================== */

/* Compute magnitude spectrum (n/2+1 bins) */
void ha_audio_magnitude_spectrum(const double *data, int n, double *mag)
{
    int nfft = ha_next_pow2(n);
    int bins = nfft / 2 + 1;
    double *re = (double *)calloc(bins, sizeof(double));
    double *im = (double *)calloc(bins, sizeof(double));
    if (!re || !im) { free(re); free(im); return; }
    ha_rfft(data, n, re, im);
    for (int i = 0; i < bins; ++i)
        mag[i] = sqrt(re[i] * re[i] + im[i] * im[i]);
    free(re);
    free(im);
}

/* Compute power spectrum (n/2+1 bins) */
void ha_audio_power_spectrum(const double *data, int n, double *power)
{
    int nfft = ha_next_pow2(n);
    int bins = nfft / 2 + 1;
    double *re = (double *)calloc(bins, sizeof(double));
    double *im = (double *)calloc(bins, sizeof(double));
    if (!re || !im) { free(re); free(im); return; }
    ha_rfft(data, n, re, im);
    for (int i = 0; i < bins; ++i)
        power[i] = (re[i] * re[i] + im[i] * im[i]) / nfft;
    free(re);
    free(im);
}

/* STFT: returns num_frames x num_bins matrix (row-major) */
int ha_audio_stft(const double *data, int n, int frame_size, int hop_size,
                  double **out_mag, int *out_frames, int *out_bins)
{
    int nfft = ha_next_pow2(frame_size);
    int bins = nfft / 2 + 1;
    int num_frames = (n - frame_size) / hop_size + 1;
    if (num_frames < 1) return -1;

    double *window = (double *)malloc(frame_size * sizeof(double));
    double *mag = (double *)malloc(num_frames * bins * sizeof(double));
    double *re = (double *)calloc(bins, sizeof(double));
    double *im = (double *)calloc(bins, sizeof(double));
    if (!window || !mag || !re || !im) {
        free(window); free(mag); free(re); free(im);
        return -1;
    }
    ha_window_hann(window, frame_size);

    double *frame = (double *)calloc(nfft, sizeof(double));
    if (!frame) {
        free(window); free(mag); free(re); free(im);
        return -1;
    }

    for (int f = 0; f < num_frames; ++f) {
        int offset = f * hop_size;
        memset(frame, 0, nfft * sizeof(double));
        for (int j = 0; j < frame_size; ++j)
            frame[j] = data[offset + j] * window[j];
        ha_rfft(frame, nfft, re, im);
        for (int b = 0; b < bins; ++b)
            mag[f * bins + b] = sqrt(re[b] * re[b] + im[b] * im[b]);
    }

    *out_mag = mag;
    *out_frames = num_frames;
    *out_bins = bins;
    free(window);
    free(frame);
    free(re);
    free(im);
    return 0;
}

/* Mel filterbank: convert linear frequency bins to mel scale */
static double ha_hz_to_mel(double hz)
{
    return 2595.0 * log10(1.0 + hz / 700.0);
}

static double ha_mel_to_hz(double mel)
{
    return 700.0 * (pow(10.0, mel / 2595.0) - 1.0);
}

/* Create mel filterbank matrix (num_mels x num_bins, row-major) */
static double *ha_mel_filterbank(int num_mels, int num_bins, double sample_rate)
{
    double fmin = 0.0;
    double fmax = sample_rate / 2.0;
    double mel_min = ha_hz_to_mel(fmin);
    double mel_max = ha_hz_to_mel(fmax);

    double *mel_points = (double *)malloc((num_mels + 2) * sizeof(double));
    double *hz_points = (double *)malloc((num_mels + 2) * sizeof(double));
    int *bin_points = (int *)malloc((num_mels + 2) * sizeof(int));
    double *fb = (double *)calloc(num_mels * num_bins, sizeof(double));

    if (!mel_points || !hz_points || !bin_points || !fb) {
        free(mel_points); free(hz_points); free(bin_points); free(fb);
        return NULL;
    }

    for (int i = 0; i < num_mels + 2; ++i) {
        mel_points[i] = mel_min + (mel_max - mel_min) * i / (num_mels + 1);
        hz_points[i] = ha_mel_to_hz(mel_points[i]);
        bin_points[i] = (int)((hz_points[i] / (sample_rate / 2.0)) * (num_bins - 1));
    }

    for (int m = 0; m < num_mels; ++m) {
        int start = bin_points[m];
        int center = bin_points[m + 1];
        int end = bin_points[m + 2];
        for (int b = start; b < center && b < num_bins; ++b) {
            if (center > start)
                fb[m * num_bins + b] = (double)(b - start) / (center - start);
        }
        for (int b = center; b < end && b < num_bins; ++b) {
            if (end > center)
                fb[m * num_bins + b] = (double)(end - b) / (end - center);
        }
    }

    free(mel_points);
    free(hz_points);
    free(bin_points);
    return fb;
}

/* Mel spectrogram */
int ha_audio_mel_spectrogram(const double *data, int n, int frame_size, int hop_size,
                             int num_mels, double sample_rate,
                             double **out_mel, int *out_frames)
{
    double *stft_mag = NULL;
    int num_frames, num_bins;
    if (ha_audio_stft(data, n, frame_size, hop_size, &stft_mag, &num_frames, &num_bins) != 0)
        return -1;

    double *fb = ha_mel_filterbank(num_mels, num_bins, sample_rate);
    if (!fb) { free(stft_mag); return -1; }

    double *mel = (double *)calloc(num_frames * num_mels, sizeof(double));
    if (!mel) { free(stft_mag); free(fb); return -1; }

    for (int f = 0; f < num_frames; ++f) {
        for (int m = 0; m < num_mels; ++m) {
            double sum = 0.0;
            for (int b = 0; b < num_bins; ++b)
                sum += stft_mag[f * num_bins + b] * fb[m * num_bins + b];
            mel[f * num_mels + m] = sum;
        }
    }

    *out_mel = mel;
    *out_frames = num_frames;
    free(stft_mag);
    free(fb);
    return 0;
}

/* MFCC: Mel-frequency cepstral coefficients */
int ha_audio_mfcc(const double *data, int n, int frame_size, int hop_size,
                  int num_mels, int num_mfcc, double sample_rate,
                  double **out_mfcc, int *out_frames)
{
    double *mel = NULL;
    int num_frames;
    if (ha_audio_mel_spectrogram(data, n, frame_size, hop_size, num_mels,
                                  sample_rate, &mel, &num_frames) != 0)
        return -1;

    /* Log mel */
    for (int i = 0; i < num_frames * num_mels; ++i)
        mel[i] = log(mel[i] + 1e-10);

    /* DCT-II to get MFCCs */
    double *mfcc = (double *)malloc(num_frames * num_mfcc * sizeof(double));
    if (!mfcc) { free(mel); return -1; }

    for (int f = 0; f < num_frames; ++f) {
        for (int k = 0; k < num_mfcc; ++k) {
            double sum = 0.0;
            for (int m = 0; m < num_mels; ++m)
                sum += mel[f * num_mels + m] * cos(M_PI * k * (m + 0.5) / num_mels);
            mfcc[f * num_mfcc + k] = sum;
        }
    }

    *out_mfcc = mfcc;
    *out_frames = num_frames;
    free(mel);
    return 0;
}

/* ========================================================================== */
/*  Feature Extraction                                                         */
/* ========================================================================== */

/* RMS energy */
double ha_audio_rms(const double *data, int n)
{
    double sum = 0.0;
    for (int i = 0; i < n; ++i)
        sum += data[i] * data[i];
    return sqrt(sum / n);
}

/* Zero crossing rate */
double ha_audio_zcr(const double *data, int n)
{
    int count = 0;
    for (int i = 1; i < n; ++i) {
        if ((data[i] >= 0 && data[i - 1] < 0) || (data[i] < 0 && data[i - 1] >= 0))
            ++count;
    }
    return (double)count / (n - 1);
}

/* Spectral centroid */
double ha_audio_spectral_centroid(const double *data, int n, double sample_rate)
{
    int nfft = ha_next_pow2(n);
    int bins = nfft / 2 + 1;
    double *mag = (double *)calloc(bins, sizeof(double));
    if (!mag) return 0.0;
    ha_audio_magnitude_spectrum(data, n, mag);

    double num = 0.0, den = 0.0;
    for (int i = 0; i < bins; ++i) {
        double freq = (double)i * sample_rate / nfft;
        num += freq * mag[i];
        den += mag[i];
    }
    free(mag);
    return (den > 1e-10) ? num / den : 0.0;
}

/* Spectral bandwidth */
double ha_audio_spectral_bandwidth(const double *data, int n, double sample_rate)
{
    int nfft = ha_next_pow2(n);
    int bins = nfft / 2 + 1;
    double *mag = (double *)calloc(bins, sizeof(double));
    if (!mag) return 0.0;
    ha_audio_magnitude_spectrum(data, n, mag);

    double centroid = 0.0, den = 0.0;
    for (int i = 0; i < bins; ++i) {
        double freq = (double)i * sample_rate / nfft;
        centroid += freq * mag[i];
        den += mag[i];
    }
    if (den > 1e-10) centroid /= den; else centroid = 0.0;

    double bw = 0.0;
    for (int i = 0; i < bins; ++i) {
        double freq = (double)i * sample_rate / nfft;
        double diff = freq - centroid;
        bw += diff * diff * mag[i];
    }
    free(mag);
    return (den > 1e-10) ? sqrt(bw / den) : 0.0;
}

/* Spectral flatness */
double ha_audio_spectral_flatness(const double *data, int n)
{
    int nfft = ha_next_pow2(n);
    int bins = nfft / 2 + 1;
    double *mag = (double *)calloc(bins, sizeof(double));
    if (!mag) return 0.0;
    ha_audio_magnitude_spectrum(data, n, mag);

    double log_sum = 0.0, arith_sum = 0.0;
    int count = 0;
    for (int i = 0; i < bins; ++i) {
        if (mag[i] > 1e-10) {
            log_sum += log(mag[i]);
            arith_sum += mag[i];
            ++count;
        }
    }
    free(mag);
    if (count == 0 || arith_sum < 1e-10) return 0.0;
    double geo_mean = exp(log_sum / count);
    double arith_mean = arith_sum / count;
    return geo_mean / arith_mean;
}

/* Spectral rolloff */
double ha_audio_spectral_rolloff(const double *data, int n, double sample_rate, double rolloff)
{
    int nfft = ha_next_pow2(n);
    int bins = nfft / 2 + 1;
    double *mag = (double *)calloc(bins, sizeof(double));
    if (!mag) return 0.0;
    ha_audio_magnitude_spectrum(data, n, mag);

    double total = 0.0;
    for (int i = 0; i < bins; ++i) total += mag[i];
    double threshold = rolloff * total;
    double cumsum = 0.0;
    int rolloff_bin = bins - 1;
    for (int i = 0; i < bins; ++i) {
        cumsum += mag[i];
        if (cumsum >= threshold) { rolloff_bin = i; break; }
    }
    free(mag);
    return (double)rolloff_bin * sample_rate / nfft;
}

/* Autocorrelation-based pitch detection */
double ha_audio_detect_pitch(const double *data, int n, double sample_rate,
                             double min_freq, double max_freq)
{
    int min_lag = (int)(sample_rate / max_freq);
    int max_lag = (int)(sample_rate / min_freq);
    if (max_lag >= n) max_lag = n - 1;
    if (min_lag < 1) min_lag = 1;

    double best_corr = -1.0;
    int best_lag = min_lag;
    for (int lag = min_lag; lag <= max_lag; ++lag) {
        double corr = 0.0, norm1 = 0.0, norm2 = 0.0;
        for (int i = 0; i < n - lag; ++i) {
            corr += data[i] * data[i + lag];
            norm1 += data[i] * data[i];
            norm2 += data[i + lag] * data[i + lag];
        }
        double denom = sqrt(norm1 * norm2);
        if (denom > 1e-10) corr /= denom;
        if (corr > best_corr) {
            best_corr = corr;
            best_lag = lag;
        }
    }
    return (best_corr > 0.5) ? sample_rate / best_lag : 0.0;
}

/* ========================================================================== */
/*  WAV I/O                                                                    */
/* ========================================================================== */

/* Simple 16-bit PCM WAV writer */
int ha_audio_write_wav(const char *filename, const double *data, int n,
                       int sample_rate, int num_channels)
{
    FILE *fp = fopen(filename, "wb");
    if (!fp) return -1;

    int bytes_per_sample = 2;
    int data_size = n * bytes_per_sample;
    int fmt_size = 16;
    int file_size = 36 + data_size;

    /* RIFF header */
    fwrite("RIFF", 1, 4, fp);
    uint32_t u32 = (uint32_t)file_size;
    fwrite(&u32, 4, 1, fp);
    fwrite("WAVE", 1, 4, fp);

    /* fmt chunk */
    fwrite("fmt ", 1, 4, fp);
    u32 = (uint32_t)fmt_size;
    fwrite(&u32, 4, 1, fp);
    uint16_t u16 = 1; /* PCM */
    fwrite(&u16, 2, 1, fp);
    u16 = (uint16_t)num_channels;
    fwrite(&u16, 2, 1, fp);
    u32 = (uint32_t)sample_rate;
    fwrite(&u32, 4, 1, fp);
    u32 = (uint32_t)(sample_rate * num_channels * bytes_per_sample);
    fwrite(&u32, 4, 1, fp);
    u16 = (uint16_t)(num_channels * bytes_per_sample);
    fwrite(&u16, 2, 1, fp);
    u16 = (uint16_t)(bytes_per_sample * 8);
    fwrite(&u16, 2, 1, fp);

    /* data chunk */
    fwrite("data", 1, 4, fp);
    u32 = (uint32_t)data_size;
    fwrite(&u32, 4, 1, fp);

    for (int i = 0; i < n; ++i) {
        double s = data[i];
        if (s > 1.0) s = 1.0;
        if (s < -1.0) s = -1.0;
        int16_t sample = (int16_t)(s * 32767.0);
        fwrite(&sample, 2, 1, fp);
    }

    fclose(fp);
    return 0;
}

/* Simple 16-bit PCM WAV reader */
int ha_audio_read_wav(const char *filename, double **out_data, int *out_n,
                      int *out_sample_rate, int *out_channels)
{
    FILE *fp = fopen(filename, "rb");
    if (!fp) return -1;

    char header[4];
    uint32_t u32;
    uint16_t u16;

    /* RIFF header */
    fread(header, 1, 4, fp);
    if (memcmp(header, "RIFF", 4) != 0) { fclose(fp); return -1; }
    fread(&u32, 4, 1, fp); /* file size */
    fread(header, 1, 4, fp);
    if (memcmp(header, "WAVE", 4) != 0) { fclose(fp); return -1; }

    int sample_rate = 0, channels = 0, bits_per_sample = 0;
    int data_size = 0;
    int found_fmt = 0, found_data = 0;

    while (!found_data && fread(header, 1, 4, fp) == 4) {
        fread(&u32, 4, 1, fp);
        if (memcmp(header, "fmt ", 4) == 0) {
            fread(&u16, 2, 1, fp); /* audio format */
            fread(&u16, 2, 1, fp); channels = u16;
            fread(&u32, 4, 1, fp); sample_rate = (int)u32;
            fread(&u32, 4, 1, fp); /* byte rate */
            fread(&u16, 2, 1, fp); /* block align */
            fread(&u16, 2, 1, fp); bits_per_sample = u16;
            /* skip extra fmt bytes */
            int remaining = (int)u32 - 16;
            if (remaining > 0) fseek(fp, remaining, SEEK_CUR);
            found_fmt = 1;
        } else if (memcmp(header, "data", 4) == 0) {
            data_size = (int)u32;
            found_data = 1;
        } else {
            fseek(fp, (long)u32, SEEK_CUR);
        }
    }

    if (!found_fmt || !found_data || bits_per_sample != 16) {
        fclose(fp);
        return -1;
    }

    int num_samples = data_size / (bits_per_sample / 8);
    double *data = (double *)malloc(num_samples * sizeof(double));
    if (!data) { fclose(fp); return -1; }

    for (int i = 0; i < num_samples; ++i) {
        int16_t sample;
        if (fread(&sample, 2, 1, fp) != 1) { sample = 0; }
        data[i] = (double)sample / 32768.0;
    }

    fclose(fp);
    *out_data = data;
    *out_n = num_samples;
    *out_sample_rate = sample_rate;
    *out_channels = channels;
    return 0;
}

/* ========================================================================== */
/*  Utility                                                                    */
/* ========================================================================== */

/* Normalize audio to [-1, 1] */
void ha_audio_normalize(double *data, int n)
{
    double peak = 0.0;
    for (int i = 0; i < n; ++i) {
        double a = fabs(data[i]);
        if (a > peak) peak = a;
    }
    if (peak > 1e-10) {
        double scale = 1.0 / peak;
        for (int i = 0; i < n; ++i)
            data[i] *= scale;
    }
}

/* Fade in/out */
void ha_audio_fade_in(double *data, int n, int fade_samples)
{
    if (fade_samples > n) fade_samples = n;
    for (int i = 0; i < fade_samples; ++i)
        data[i] *= (double)i / fade_samples;
}

void ha_audio_fade_out(double *data, int n, int fade_samples)
{
    if (fade_samples > n) fade_samples = n;
    for (int i = 0; i < fade_samples; ++i)
        data[n - 1 - i] *= (double)i / fade_samples;
}

/* Mix two signals */
void ha_audio_mix(const double *a, const double *b, double *out, int n,
                  double gain_a, double gain_b)
{
    for (int i = 0; i < n; ++i)
        out[i] = a[i] * gain_a + b[i] * gain_b;
}

/* Resample (linear interpolation) */
int ha_audio_resample(const double *in, int in_n, double in_rate,
                      double out_rate, double **out, int *out_n)
{
    double ratio = out_rate / in_rate;
    int new_n = (int)(in_n * ratio);
    double *buf = (double *)malloc(new_n * sizeof(double));
    if (!buf) return -1;
    for (int i = 0; i < new_n; ++i) {
        double src = i / ratio;
        int idx = (int)src;
        double frac = src - idx;
        if (idx + 1 < in_n)
            buf[i] = in[idx] * (1.0 - frac) + in[idx + 1] * frac;
        else if (idx < in_n)
            buf[i] = in[idx];
        else
            buf[i] = 0.0;
    }
    *out = buf;
    *out_n = new_n;
    return 0;
}
