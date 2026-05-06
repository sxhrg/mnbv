/**
 * HaLa Signal Module — Full C API
 *
 * Comprehensive signal processing: window functions, filter design (IIR/FIR),
 * convolution/correlation, spectral analysis, wavelets, multirate processing.
 *
 * Supplements hala_signal_advanced.c (LMS/RLS/STFT/MFCC/Hilbert/EMD).
 *
 * Pure C11, no external dependencies.
 * Copyright (c) HaLa Project
 */

#ifndef HALA_SIGNAL_FULL_H
#define HALA_SIGNAL_FULL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════
 *  1. Window Functions
 * ══════════════════════════════════════════════════════════════ */

void hala_win_hamming(double *w, int n);
void hala_win_hann(double *w, int n);
void hala_win_blackman(double *w, int n);
void hala_win_bartlett(double *w, int n);
void hala_win_kaiser(double *w, int n, double beta);
void hala_win_gaussian(double *w, int n, double sigma);
void hala_win_tukey(double *w, int n, double alpha);
void hala_win_flattop(double *w, int n);
void hala_win_nuttall(double *w, int n);
void hala_win_blackman_harris(double *w, int n);
void hala_win_parzen(double *w, int n);
void hala_win_bohman(double *w, int n);
void hala_win_dpss(double *w, int n, double nw); /* Slepian / DPSS */

/* ══════════════════════════════════════════════════════════════
 *  2. FIR Filter Design
 * ══════════════════════════════════════════════════════════════ */

/** FIR lowpass via windowed-sinc */
void hala_fir_lowpass(double *h, int n, double cutoff, const double *window);

/** FIR highpass via windowed-sinc */
void hala_fir_highpass(double *h, int n, double cutoff, const double *window);

/** FIR bandpass */
void hala_fir_bandpass(double *h, int n, double f_lo, double f_hi, const double *window);

/** FIR bandstop */
void hala_fir_bandstop(double *h, int n, double f_lo, double f_hi, const double *window);

/** Parks-McClellan (Remez exchange) optimal FIR design */
int hala_fir_remez(double *h, int n, int n_bands,
                    const double *bands, const double *desired, const double *weights);

/** FIR filter application (direct convolution) */
void hala_fir_filter(const double *x, int nx, const double *h, int nh,
                      double *y); /* y has nx + nh - 1 elements */

/* ══════════════════════════════════════════════════════════════
 *  3. IIR Filter Design (second-order sections)
 * ══════════════════════════════════════════════════════════════ */

/** Transfer function: H(z) = (b[0] + b[1]*z^-1 + ... + b[nb]*z^-nb) /
 *                             (1 + a[1]*z^-1 + ... + a[na]*z^-na)
 *  a[0] is always 1.0 and not stored. */

typedef struct {
    double *b;   /* numerator coefficients (nb+1) */
    double *a;   /* denominator coefficients (na+1), a[0]=1 */
    int nb, na;  /* orders */
} HalaIIRFilter;

/** Butterworth filter design */
int hala_iir_butter(HalaIIRFilter *filt, int order, double wn,
                     int btype); /* 0=low, 1=high, 2=band, 3=stop */

/** Chebyshev Type I */
int hala_iir_cheby1(HalaIIRFilter *filt, int order, double rp, double wn, int btype);

/** Chebyshev Type II */
int hala_iir_cheby2(HalaIIRFilter *filt, int order, double rs, double wn, int btype);

/** Apply IIR filter (Direct Form II transposed) */
void hala_iir_filter(const HalaIIRFilter *filt, const double *x, double *y, int n);

/** Zero-phase filtering (forward-backward) */
void hala_iir_filtfilt(const HalaIIRFilter *filt, const double *x, double *y, int n);

/** Free IIR filter */
void hala_iir_free(HalaIIRFilter *filt);

/** Frequency response of IIR filter */
void hala_iir_freqz(const HalaIIRFilter *filt, const double *freq, int nf,
                      double *mag, double *phase);

/* ══════════════════════════════════════════════════════════════
 *  4. Convolution & Correlation
 * ══════════════════════════════════════════════════════════════ */

/** 1D convolution (full output: n1 + n2 - 1) */
void hala_conv1d(const double *x, int nx, const double *h, int nh, double *y);

/** 1D cross-correlation */
void hala_xcorr(const double *x, int nx, const double *y, int ny, double *r);

/** 1D autocorrelation */
void hala_autocorr(const double *x, int n, double *r, int maxlags);

/** 2D convolution */
void hala_conv2d(const double *x, int xr, int xc,
                  const double *h, int hr, int hc,
                  double *y); /* (xr+hr-1) x (xc+hc-1) */

/** Deconvolution (polynomial division) */
int hala_deconv(const double *signal, int ns, const double *divisor, int nd,
                 double *quotient, double *remainder);

/* ══════════════════════════════════════════════════════════════
 *  5. Spectral Analysis
 * ══════════════════════════════════════════════════════════════ */

/** Power spectral density (Welch's method) */
void hala_psd_welch(const double *x, int n, int nfft, int noverlap,
                     const double *window, int nwin,
                     double *psd, double *freq, int *n_out, double fs);

/** Periodogram */
void hala_periodogram(const double *x, int n, int nfft,
                       const double *window, int nwin,
                       double *psd, double *freq, int *n_out, double fs);

/** Spectrogram (STFT magnitude) */
void hala_spectrogram(const double *x, int n, int nfft, int hop,
                       const double *window, int nwin,
                       double *spec, int *n_frames, int *n_freq, double fs);

/** Coherence between two signals */
void hala_coherence(const double *x, const double *y, int n,
                     int nfft, int noverlap, const double *window, int nwin,
                     double *coh, double *freq, int *n_out, double fs);

/** Cross-spectral density */
void hala_cpsd(const double *x, const double *y, int n,
                int nfft, int noverlap, const double *window, int nwin,
                double *cpsd_re, double *cpsd_im, double *freq, int *n_out, double fs);

/* ══════════════════════════════════════════════════════════════
 *  6. Wavelet Transform
 * ══════════════════════════════════════════════════════════════ */

/** Discrete Wavelet Transform (1-level) */
void hala_dwt(const double *x, int n, const double *lo, const double *hi,
               int filt_len, double *approx, double *detail, int *out_len);

/** Inverse DWT (1-level) */
void hala_idwt(const double *approx, const double *detail, int n,
                const double *lo, const double *hi, int filt_len,
                double *y, int *out_len);

/** Multi-level DWT */
void hala_wavedec(const double *x, int n, const double *lo, const double *hi,
                   int filt_len, int levels, double *coeffs, int *lengths);

/** Continuous Wavelet Transform (Morlet) */
void hala_cwt_morlet(const double *x, int n, const double *scales, int n_scales,
                      double *coeff_re, double *coeff_im, double omega0);

/** Get Daubechies wavelet filter coefficients */
void hala_wavelet_db(int order, double *lo_d, double *hi_d,
                      double *lo_r, double *hi_r, int *filt_len);

/* ══════════════════════════════════════════════════════════════
 *  7. Multirate Processing
 * ══════════════════════════════════════════════════════════════ */

/** Downsample by factor q */
void hala_downsample(const double *x, int n, int q, double *y, int *ny);

/** Upsample by factor p (zero-insertion) */
void hala_upsample(const double *x, int n, int p, double *y, int *ny);

/** Resample from n_in to n_out samples (polyphase) */
void hala_resample_poly(const double *x, int n_in, double *y, int n_out,
                         int up, int down);

/** Decimate (lowpass + downsample) */
void hala_decimate(const double *x, int n, int q, double *y, int *ny);

/** Interpolate (upsample + lowpass) */
void hala_interpolate(const double *x, int n, int p, double *y, int *ny);

/* ══════════════════════════════════════════════════════════════
 *  8. Waveform Generation
 * ══════════════════════════════════════════════════════════════ */

void hala_waveform_sine(double *y, int n, double freq, double fs, double phase);
void hala_waveform_square(double *y, int n, double freq, double fs, double duty);
void hala_waveform_sawtooth(double *y, int n, double freq, double fs);
void hala_waveform_triangle(double *y, int n, double freq, double fs);
void hala_waveform_chirp(double *y, int n, double f0, double f1, double fs,
                          double t1, int method); /* 0=linear, 1=quadratic, 2=log */
void hala_waveform_white_noise(double *y, int n, double amplitude, uint64_t seed);
void hala_waveform_pink_noise(double *y, int n, double amplitude, uint64_t seed);

/* ══════════════════════════════════════════════════════════════
 *  9. Utility
 * ══════════════════════════════════════════════════════════════ */

/** Zero-crossing rate */
double hala_zcr(const double *x, int n);

/** RMS energy */
double hala_rms(const double *x, int n);

/** Signal-to-noise ratio */
double hala_snr(const double *signal, const double *noise, int n);

/** Median filter (1D) */
void hala_medfilt1d(const double *x, int n, int kernel_size, double *y);

/** Savitzky-Golay filter */
void hala_savgol(const double *x, int n, int window_length, int polyorder, double *y);

/** Run self-tests */
void hala_signal_full_run_tests(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SIGNAL_FULL_H */
