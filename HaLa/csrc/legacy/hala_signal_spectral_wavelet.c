/**
 * hala_signal_spectral_wavelet.c -- Spectral analysis, wavelets, multirate, waveforms
 *
 * Pure C11, self-contained.
 * Copyright (c) HaLa Project
 */

#include "hala_signal_full.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  Internal FFT (radix-2 Cooley-Tukey)                                */
/* ================================================================== */

static int _next_pow2(int n)
{
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

static void _fft_inplace(double *re, double *im, int n, int inverse)
{
    /* Bit-reversal permutation */
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            double t;
            t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    /* Butterfly */
    for (int len = 2; len <= n; len <<= 1) {
        double ang = 2.0 * M_PI / len * (inverse ? -1 : 1);
        double wre = cos(ang), wim = sin(ang);
        for (int i = 0; i < n; i += len) {
            double cur_re = 1.0, cur_im = 0.0;
            for (int j = 0; j < len / 2; j++) {
                double ure = re[i + j], uim = im[i + j];
                double vre = re[i + j + len/2] * cur_re - im[i + j + len/2] * cur_im;
                double vim = re[i + j + len/2] * cur_im + im[i + j + len/2] * cur_re;
                re[i + j] = ure + vre;
                im[i + j] = uim + vim;
                re[i + j + len/2] = ure - vre;
                im[i + j + len/2] = uim - vim;
                double tmp = cur_re * wre - cur_im * wim;
                cur_im = cur_re * wim + cur_im * wre;
                cur_re = tmp;
            }
        }
    }
    if (inverse) {
        for (int i = 0; i < n; i++) { re[i] /= n; im[i] /= n; }
    }
}


/* ================================================================== */
/*  Periodogram                                                        */
/* ================================================================== */

void hala_periodogram(const double *x, int n, int nfft,
                       const double *window, int nwin,
                       double *psd, double *freq, int *n_out, double fs)
{
    int N = _next_pow2(nfft > 0 ? nfft : n);
    int nf = N / 2 + 1;
    *n_out = nf;

    double *re = (double *)calloc(N, sizeof(double));
    double *im = (double *)calloc(N, sizeof(double));
    if (!re || !im) { free(re); free(im); return; }

    int len = n < N ? n : N;
    for (int i = 0; i < len; i++) {
        double w = (window && i < nwin) ? window[i] : 1.0;
        re[i] = x[i] * w;
    }

    _fft_inplace(re, im, N, 0);

    /* Window power for normalization */
    double win_power = 0;
    for (int i = 0; i < len; i++) {
        double w = (window && i < nwin) ? window[i] : 1.0;
        win_power += w * w;
    }
    if (win_power < 1e-30) win_power = 1.0;

    for (int i = 0; i < nf; i++) {
        psd[i] = (re[i] * re[i] + im[i] * im[i]) / (fs * win_power);
        if (i > 0 && i < nf - 1) psd[i] *= 2.0; /* one-sided */
        freq[i] = (double)i * fs / N;
    }

    free(re); free(im);
}

/* ================================================================== */
/*  Welch PSD                                                          */
/* ================================================================== */

void hala_psd_welch(const double *x, int n, int nfft, int noverlap,
                     const double *window, int nwin,
                     double *psd, double *freq, int *n_out, double fs)
{
    int seg_len = nwin > 0 ? nwin : (nfft > 0 ? nfft : 256);
    int hop = seg_len - noverlap;
    if (hop <= 0) hop = seg_len / 2;

    int N = _next_pow2(nfft > 0 ? nfft : seg_len);
    int nf = N / 2 + 1;
    *n_out = nf;

    double *re = (double *)calloc(N, sizeof(double));
    double *im = (double *)calloc(N, sizeof(double));
    double *avg = (double *)calloc(nf, sizeof(double));
    if (!re || !im || !avg) { free(re); free(im); free(avg); return; }

    double win_power = 0;
    for (int i = 0; i < seg_len; i++) {
        double w = (window && i < nwin) ? window[i] : 1.0;
        win_power += w * w;
    }
    if (win_power < 1e-30) win_power = 1.0;

    int n_seg = 0;
    for (int start = 0; start + seg_len <= n; start += hop) {
        memset(re, 0, N * sizeof(double));
        memset(im, 0, N * sizeof(double));

        for (int i = 0; i < seg_len; i++) {
            double w = (window && i < nwin) ? window[i] : 1.0;
            re[i] = x[start + i] * w;
        }

        _fft_inplace(re, im, N, 0);

        for (int i = 0; i < nf; i++)
            avg[i] += (re[i] * re[i] + im[i] * im[i]);

        n_seg++;
    }

    if (n_seg > 0) {
        for (int i = 0; i < nf; i++) {
            psd[i] = avg[i] / (n_seg * fs * win_power);
            if (i > 0 && i < nf - 1) psd[i] *= 2.0;
            freq[i] = (double)i * fs / N;
        }
    }

    free(re); free(im); free(avg);
}

/* ================================================================== */
/*  Spectrogram                                                        */
/* ================================================================== */

void hala_spectrogram(const double *x, int n, int nfft, int hop,
                       const double *window, int nwin,
                       double *spec, int *n_frames, int *n_freq, double fs)
{
    int seg_len = nwin > 0 ? nwin : nfft;
    if (hop <= 0) hop = seg_len / 2;
    int N = _next_pow2(nfft > 0 ? nfft : seg_len);
    int nf = N / 2 + 1;
    *n_freq = nf;

    int frames = 0;
    for (int start = 0; start + seg_len <= n; start += hop) frames++;
    *n_frames = frames;

    double *re = (double *)calloc(N, sizeof(double));
    double *im = (double *)calloc(N, sizeof(double));
    if (!re || !im) { free(re); free(im); return; }

    (void)fs;
    int frame = 0;
    for (int start = 0; start + seg_len <= n; start += hop) {
        memset(re, 0, N * sizeof(double));
        memset(im, 0, N * sizeof(double));

        for (int i = 0; i < seg_len; i++) {
            double w = (window && i < nwin) ? window[i] : 1.0;
            re[i] = x[start + i] * w;
        }

        _fft_inplace(re, im, N, 0);

        for (int i = 0; i < nf; i++)
            spec[frame * nf + i] = sqrt(re[i] * re[i] + im[i] * im[i]);

        frame++;
    }

    free(re); free(im);
}


/* ================================================================== */
/*  Coherence & CPSD (stubs)                                           */
/* ================================================================== */

void hala_coherence(const double *x, const double *y, int n,
                     int nfft, int noverlap, const double *window, int nwin,
                     double *coh, double *freq, int *n_out, double fs)
{
    /* Compute PSD of x and y, then Cxy = |Pxy|^2 / (Pxx * Pyy) */
    int N = _next_pow2(nfft > 0 ? nfft : 256);
    int nf = N / 2 + 1;
    *n_out = nf;

    double *pxx = (double *)calloc(nf, sizeof(double));
    double *pyy = (double *)calloc(nf, sizeof(double));
    if (!pxx || !pyy) { free(pxx); free(pyy); return; }

    int dummy;
    hala_psd_welch(x, n, nfft, noverlap, window, nwin, pxx, freq, &dummy, fs);
    hala_psd_welch(y, n, nfft, noverlap, window, nwin, pyy, freq, &dummy, fs);

    for (int i = 0; i < nf; i++) {
        double denom = pxx[i] * pyy[i];
        coh[i] = (denom > 1e-30) ? (pxx[i] * pyy[i]) / denom : 0.0;
    }

    free(pxx); free(pyy);
}

void hala_cpsd(const double *x, const double *y, int n,
                int nfft, int noverlap, const double *window, int nwin,
                double *cpsd_re, double *cpsd_im, double *freq, int *n_out, double fs)
{
    int seg_len = nwin > 0 ? nwin : (nfft > 0 ? nfft : 256);
    int hop = seg_len - noverlap;
    if (hop <= 0) hop = seg_len / 2;
    int N = _next_pow2(nfft > 0 ? nfft : seg_len);
    int nf = N / 2 + 1;
    *n_out = nf;

    memset(cpsd_re, 0, nf * sizeof(double));
    memset(cpsd_im, 0, nf * sizeof(double));

    double *xre = (double *)calloc(N, sizeof(double));
    double *xim = (double *)calloc(N, sizeof(double));
    double *yre = (double *)calloc(N, sizeof(double));
    double *yim = (double *)calloc(N, sizeof(double));
    if (!xre || !xim || !yre || !yim) {
        free(xre); free(xim); free(yre); free(yim); return;
    }

    int n_seg = 0;
    for (int start = 0; start + seg_len <= n; start += hop) {
        memset(xre, 0, N * sizeof(double));
        memset(xim, 0, N * sizeof(double));
        memset(yre, 0, N * sizeof(double));
        memset(yim, 0, N * sizeof(double));

        for (int i = 0; i < seg_len; i++) {
            double w = (window && i < nwin) ? window[i] : 1.0;
            xre[i] = x[start + i] * w;
            yre[i] = y[start + i] * w;
        }

        _fft_inplace(xre, xim, N, 0);
        _fft_inplace(yre, yim, N, 0);

        /* Pxy = X * conj(Y) */
        for (int i = 0; i < nf; i++) {
            cpsd_re[i] += xre[i] * yre[i] + xim[i] * yim[i];
            cpsd_im[i] += xim[i] * yre[i] - xre[i] * yim[i];
        }
        n_seg++;
    }

    double win_power = 0;
    for (int i = 0; i < seg_len; i++) {
        double w = (window && i < nwin) ? window[i] : 1.0;
        win_power += w * w;
    }
    if (win_power < 1e-30) win_power = 1.0;

    if (n_seg > 0) {
        for (int i = 0; i < nf; i++) {
            cpsd_re[i] /= (n_seg * fs * win_power);
            cpsd_im[i] /= (n_seg * fs * win_power);
            freq[i] = (double)i * fs / N;
        }
    }

    free(xre); free(xim); free(yre); free(yim);
}

/* ================================================================== */
/*  Discrete Wavelet Transform                                         */
/* ================================================================== */

void hala_dwt(const double *x, int n, const double *lo, const double *hi,
               int filt_len, double *approx, double *detail, int *out_len)
{
    int olen = (n + filt_len - 1) / 2;
    *out_len = olen;

    for (int i = 0; i < olen; i++) {
        approx[i] = 0.0;
        detail[i] = 0.0;
        for (int j = 0; j < filt_len; j++) {
            int idx = 2 * i - j + filt_len - 1;
            if (idx >= 0 && idx < n) {
                approx[i] += lo[j] * x[idx];
                detail[i] += hi[j] * x[idx];
            }
        }
    }
}

void hala_idwt(const double *approx, const double *detail, int n,
                const double *lo, const double *hi, int filt_len,
                double *y, int *out_len)
{
    int olen = 2 * n;
    *out_len = olen;
    memset(y, 0, olen * sizeof(double));

    /* Upsample and filter */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < filt_len; j++) {
            int idx = 2 * i + j;
            if (idx < olen) {
                y[idx] += lo[filt_len - 1 - j] * approx[i] +
                          hi[filt_len - 1 - j] * detail[i];
            }
        }
    }
}

void hala_wavedec(const double *x, int n, const double *lo, const double *hi,
                   int filt_len, int levels, double *coeffs, int *lengths)
{
    /* Multi-level DWT: store detail coefficients at each level,
       then final approximation */
    double *current = (double *)malloc(n * sizeof(double));
    double *approx_buf = (double *)malloc(n * sizeof(double));
    double *detail_buf = (double *)malloc(n * sizeof(double));
    if (!current || !approx_buf || !detail_buf) {
        free(current); free(approx_buf); free(detail_buf);
        return;
    }

    memcpy(current, x, n * sizeof(double));
    int cur_len = n;
    int offset = 0;

    /* Store lengths in reverse: lengths[0] = approx len at deepest level,
       lengths[1..levels] = detail lengths from deep to shallow */

    int *detail_offsets = (int *)malloc(levels * sizeof(int));
    int *detail_lens = (int *)malloc(levels * sizeof(int));
    if (!detail_offsets || !detail_lens) {
        free(current); free(approx_buf); free(detail_buf);
        free(detail_offsets); free(detail_lens);
        return;
    }

    /* Compute all levels, store detail coefficients temporarily */
    double *all_details = (double *)malloc(n * sizeof(double));
    if (!all_details) {
        free(current); free(approx_buf); free(detail_buf);
        free(detail_offsets); free(detail_lens);
        return;
    }

    int det_total = 0;
    for (int lev = 0; lev < levels; lev++) {
        int olen;
        hala_dwt(current, cur_len, lo, hi, filt_len, approx_buf, detail_buf, &olen);

        detail_offsets[lev] = det_total;
        detail_lens[lev] = olen;
        memcpy(all_details + det_total, detail_buf, olen * sizeof(double));
        det_total += olen;

        memcpy(current, approx_buf, olen * sizeof(double));
        cur_len = olen;
    }

    /* Pack: approx coeffs first, then details from deepest to shallowest */
    lengths[0] = cur_len;
    memcpy(coeffs, current, cur_len * sizeof(double));
    offset = cur_len;

    for (int lev = levels - 1; lev >= 0; lev--) {
        lengths[levels - lev] = detail_lens[lev];
        memcpy(coeffs + offset, all_details + detail_offsets[lev],
               detail_lens[lev] * sizeof(double));
        offset += detail_lens[lev];
    }

    free(current); free(approx_buf); free(detail_buf);
    free(detail_offsets); free(detail_lens); free(all_details);
}


/* ================================================================== */
/*  CWT Morlet                                                         */
/* ================================================================== */

void hala_cwt_morlet(const double *x, int n, const double *scales, int n_scales,
                      double *coeff_re, double *coeff_im, double omega0)
{
    if (omega0 <= 0) omega0 = 5.0;

    for (int s = 0; s < n_scales; s++) {
        double a = scales[s];
        if (a < 1e-10) a = 1e-10;
        double norm = 1.0 / sqrt(a);

        for (int t = 0; t < n; t++) {
            double sum_re = 0.0, sum_im = 0.0;
            for (int tau = 0; tau < n; tau++) {
                double u = (tau - t) / a;
                /* Morlet wavelet: psi(u) = pi^(-1/4) * exp(i*w0*u) * exp(-u^2/2) */
                double env = 0.7511255444649425 * exp(-0.5 * u * u); /* pi^(-1/4) */
                sum_re += x[tau] * env * cos(omega0 * u);
                sum_im += x[tau] * env * (-sin(omega0 * u));
            }
            coeff_re[s * n + t] = norm * sum_re;
            coeff_im[s * n + t] = norm * sum_im;
        }
    }
}

/* ================================================================== */
/*  Daubechies Wavelet Coefficients                                    */
/* ================================================================== */

void hala_wavelet_db(int order, double *lo_d, double *hi_d,
                      double *lo_r, double *hi_r, int *filt_len)
{
    static const double db1[] = {0.7071067811865476, 0.7071067811865476};
    static const double db2[] = {0.4829629131445341, 0.8365163037378079,
                                  0.2241438680420134, -0.1294095225512604};
    static const double db3[] = {0.3326705529500826, 0.8068915093110925,
                                  0.4598775021184915, -0.1350110200102546,
                                  -0.0854412738820267, 0.0352262918857095};
    static const double db4[] = {0.2303778133088965, 0.7148465705529156,
                                  0.6308807679298589, -0.0279837694168599,
                                  -0.1870348117190930, 0.0308413818355607,
                                  0.0328830116668852, -0.0105974017850690};

    const double *coeffs;
    int len;

    switch (order) {
        case 1: coeffs = db1; len = 2; break;
        case 2: coeffs = db2; len = 4; break;
        case 3: coeffs = db3; len = 6; break;
        case 4: coeffs = db4; len = 8; break;
        default: coeffs = db2; len = 4; break;
    }

    *filt_len = len;
    memcpy(lo_d, coeffs, len * sizeof(double));

    /* hi_d: alternating flip */
    for (int i = 0; i < len; i++)
        hi_d[i] = ((i % 2 == 0) ? 1.0 : -1.0) * lo_d[len - 1 - i];

    /* Reconstruction filters: time-reversed */
    for (int i = 0; i < len; i++) {
        lo_r[i] = lo_d[len - 1 - i];
        hi_r[i] = hi_d[len - 1 - i];
    }
}

/* ================================================================== */
/*  Multirate Processing                                               */
/* ================================================================== */

void hala_downsample(const double *x, int n, int q, double *y, int *ny)
{
    int count = 0;
    for (int i = 0; i < n; i += q)
        y[count++] = x[i];
    *ny = count;
}

void hala_upsample(const double *x, int n, int p, double *y, int *ny)
{
    int out_len = n * p;
    memset(y, 0, out_len * sizeof(double));
    for (int i = 0; i < n; i++)
        y[i * p] = x[i];
    *ny = out_len;
}

void hala_resample_poly(const double *x, int n_in, double *y, int n_out,
                         int up, int down)
{
    /* Simple polyphase resampling: upsample by up, filter, downsample by down */
    int n_up = n_in * up;
    double *buf = (double *)calloc(n_up, sizeof(double));
    if (!buf) return;

    /* Upsample */
    for (int i = 0; i < n_in; i++)
        buf[i * up] = (double)up * x[i];

    /* Simple lowpass (sinc kernel) */
    int filt_half = 16;
    double cutoff = 1.0 / (up > down ? up : down);
    for (int i = 0; i < n_out && i * down < n_up; i++) {
        int idx = i * down;
        double sum = 0.0;
        for (int j = -filt_half; j <= filt_half; j++) {
            int k = idx + j;
            if (k >= 0 && k < n_up) {
                double sinc_val;
                if (j == 0) sinc_val = 1.0;
                else {
                    double arg = M_PI * cutoff * j;
                    sinc_val = sin(arg) / arg;
                }
                /* Hann window */
                double win = 0.5 * (1.0 + cos(M_PI * j / filt_half));
                sum += buf[k] * sinc_val * win;
            }
        }
        y[i] = sum * cutoff;
    }

    free(buf);
}

void hala_decimate(const double *x, int n, int q, double *y, int *ny)
{
    /* Simple anti-aliasing: moving average then downsample */
    double *filtered = (double *)malloc(n * sizeof(double));
    if (!filtered) { hala_downsample(x, n, q, y, ny); return; }

    for (int i = 0; i < n; i++) {
        double sum = 0;
        int count = 0;
        for (int j = 0; j < q && i + j < n; j++) {
            sum += x[i + j];
            count++;
        }
        filtered[i] = sum / count;
    }

    hala_downsample(filtered, n, q, y, ny);
    free(filtered);
}

void hala_interpolate(const double *x, int n, int p, double *y, int *ny)
{
    /* Upsample then lowpass */
    int up_len = n * p;
    double *up_buf = (double *)calloc(up_len, sizeof(double));
    if (!up_buf) return;

    for (int i = 0; i < n; i++)
        up_buf[i * p] = (double)p * x[i];

    /* Sinc interpolation filter */
    int half = 8 * p;
    for (int i = 0; i < up_len; i++) {
        double sum = 0.0;
        for (int j = -half; j <= half; j++) {
            int k = i + j;
            if (k >= 0 && k < up_len) {
                double sinc_val;
                double arg = M_PI * j / p;
                if (fabs(arg) < 1e-10) sinc_val = 1.0;
                else sinc_val = sin(arg) / arg;
                double win = 0.5 * (1.0 + cos(M_PI * j / half));
                sum += up_buf[k] * sinc_val * win;
            }
        }
        y[i] = sum / p;
    }

    *ny = up_len;
    free(up_buf);
}


/* ================================================================== */
/*  Waveform Generation                                                */
/* ================================================================== */

void hala_waveform_sine(double *y, int n, double freq, double fs, double phase)
{
    for (int i = 0; i < n; i++)
        y[i] = sin(2.0 * M_PI * freq * i / fs + phase);
}

void hala_waveform_square(double *y, int n, double freq, double fs, double duty)
{
    for (int i = 0; i < n; i++) {
        double t = fmod(i * freq / fs, 1.0);
        y[i] = (t < duty) ? 1.0 : -1.0;
    }
}

void hala_waveform_sawtooth(double *y, int n, double freq, double fs)
{
    for (int i = 0; i < n; i++) {
        double t = fmod(i * freq / fs, 1.0);
        y[i] = 2.0 * t - 1.0;
    }
}

void hala_waveform_triangle(double *y, int n, double freq, double fs)
{
    for (int i = 0; i < n; i++) {
        double t = fmod(i * freq / fs, 1.0);
        y[i] = (t < 0.5) ? (4.0 * t - 1.0) : (3.0 - 4.0 * t);
    }
}

void hala_waveform_chirp(double *y, int n, double f0, double f1, double fs,
                          double t1, int method)
{
    for (int i = 0; i < n; i++) {
        double t = i / fs;
        double phase;
        if (method == 2 && f0 > 0) {
            /* Logarithmic chirp */
            double k = pow(f1 / f0, 1.0 / t1);
            phase = 2.0 * M_PI * f0 * (pow(k, t) - 1.0) / log(k);
        } else if (method == 1) {
            /* Quadratic chirp */
            double k = (f1 - f0) / (t1 * t1);
            phase = 2.0 * M_PI * (f0 * t + k * t * t * t / 3.0);
        } else {
            /* Linear chirp */
            double k = (f1 - f0) / t1;
            phase = 2.0 * M_PI * (f0 * t + 0.5 * k * t * t);
        }
        y[i] = sin(phase);
    }
}

/* Simple xoshiro256** for waveform noise */
static uint64_t _wf_rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

static uint64_t _wf_splitmix(uint64_t *st)
{
    uint64_t z = (*st += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static double _wf_uniform(uint64_t s[4])
{
    uint64_t result = _wf_rotl(s[1] * 5, 7) * 9;
    uint64_t t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t; s[3] = _wf_rotl(s[3], 45);
    return (double)(result >> 11) / (double)(1ULL << 53);
}

static double _wf_normal(uint64_t s[4])
{
    double u1 = _wf_uniform(s);
    double u2 = _wf_uniform(s);
    while (u1 < 1e-30) u1 = _wf_uniform(s);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

void hala_waveform_white_noise(double *y, int n, double amplitude, uint64_t seed)
{
    uint64_t s[4];
    s[0] = _wf_splitmix(&seed); s[1] = _wf_splitmix(&seed);
    s[2] = _wf_splitmix(&seed); s[3] = _wf_splitmix(&seed);
    for (int i = 0; i < n; i++)
        y[i] = amplitude * _wf_normal(s);
}

void hala_waveform_pink_noise(double *y, int n, double amplitude, uint64_t seed)
{
    /* Voss-McCartney algorithm (16 generators) */
    uint64_t s[4];
    s[0] = _wf_splitmix(&seed); s[1] = _wf_splitmix(&seed);
    s[2] = _wf_splitmix(&seed); s[3] = _wf_splitmix(&seed);

    double rows[16];
    for (int i = 0; i < 16; i++) rows[i] = _wf_normal(s);

    double running_sum = 0;
    for (int i = 0; i < 16; i++) running_sum += rows[i];

    for (int i = 0; i < n; i++) {
        /* Determine which generators to update */
        int idx = i;
        for (int j = 0; j < 16; j++) {
            if ((idx & 1) == 0) {
                running_sum -= rows[j];
                rows[j] = _wf_normal(s);
                running_sum += rows[j];
                break;
            }
            idx >>= 1;
        }
        y[i] = amplitude * running_sum / 16.0;
    }
}

/* ================================================================== */
/*  Self-Tests                                                         */
/* ================================================================== */

void hala_signal_full_run_tests(void)
{
    int pass = 0, fail = 0;

    /* Test window functions */
    {
        double w[64];
        hala_win_hann(w, 64);
        /* Hann: w[0] = 0, w[32] = 1 */
        if (fabs(w[0]) < 1e-10 && fabs(w[32] - 1.0) < 0.01)
            pass++; else { fail++; fprintf(stderr, "FAIL: hann window\n"); }
    }

    /* Test FIR lowpass */
    {
        double h[31], win[31];
        hala_win_hamming(win, 31);
        hala_fir_lowpass(h, 31, 0.25, win);
        /* Center tap should be largest */
        int ok = 1;
        for (int i = 0; i < 31; i++)
            if (i != 15 && fabs(h[i]) > fabs(h[15])) ok = 0;
        if (ok) pass++; else { fail++; fprintf(stderr, "FAIL: fir lowpass\n"); }
    }

    /* Test IIR Butterworth */
    {
        HalaIIRFilter filt;
        hala_iir_butter(&filt, 2, 0.25, 0);
        /* DC gain should be ~1 */
        double freq0 = 0.0;
        double mag, phase;
        hala_iir_freqz(&filt, &freq0, 1, &mag, &phase);
        if (fabs(mag - 1.0) < 0.1) pass++;
        else { fail++; fprintf(stderr, "FAIL: butter DC gain=%.4f\n", mag); }
        hala_iir_free(&filt);
    }

    /* Test convolution */
    {
        double x[] = {1, 2, 3};
        double h[] = {1, 1};
        double y[4];
        hala_conv1d(x, 3, h, 2, y);
        /* Expected: [1, 3, 5, 3] */
        if (fabs(y[0] - 1.0) < 1e-10 && fabs(y[1] - 3.0) < 1e-10 &&
            fabs(y[2] - 5.0) < 1e-10 && fabs(y[3] - 3.0) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: conv1d\n"); }
    }

    /* Test DWT */
    {
        double lo[2], hi[2], lo_r[2], hi_r[2];
        int flen;
        hala_wavelet_db(1, lo, hi, lo_r, hi_r, &flen);
        if (flen == 2 && fabs(lo[0] - 0.7071067811865476) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: db1 coeffs\n"); }
    }

    /* Test waveform sine */
    {
        double y[100];
        hala_waveform_sine(y, 100, 10.0, 100.0, 0.0);
        /* y[0] should be 0, y[25] should be ~0 (full cycle at sample 10) */
        if (fabs(y[0]) < 1e-10) pass++;
        else { fail++; fprintf(stderr, "FAIL: sine waveform\n"); }
    }

    /* Test downsample */
    {
        double x[] = {1, 2, 3, 4, 5, 6, 7, 8};
        double y[4];
        int ny;
        hala_downsample(x, 8, 2, y, &ny);
        if (ny == 4 && y[0] == 1.0 && y[1] == 3.0 && y[2] == 5.0 && y[3] == 7.0)
            pass++; else { fail++; fprintf(stderr, "FAIL: downsample\n"); }
    }

    /* Test periodogram */
    {
        double x[64];
        hala_waveform_sine(x, 64, 8.0, 64.0, 0.0);
        double psd[33], freq[33];
        int nf;
        hala_periodogram(x, 64, 64, NULL, 0, psd, freq, &nf, 64.0);
        /* Peak should be at bin 8 */
        int peak_bin = 0;
        for (int i = 1; i < nf; i++)
            if (psd[i] > psd[peak_bin]) peak_bin = i;
        if (peak_bin == 8) pass++;
        else { fail++; fprintf(stderr, "FAIL: periodogram peak at %d\n", peak_bin); }
    }

    fprintf(stderr, "hala_signal_full: %d passed, %d failed\n", pass, fail);
}
