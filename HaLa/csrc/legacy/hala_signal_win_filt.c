/**
 * hala_signal_win_filt.c -- Window functions, FIR/IIR filters, convolution
 *
 * Pure C11, self-contained.
 * Copyright (c) HaLa Project
 */

#include "hala_signal_full.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  Window Functions                                                   */
/* ================================================================== */

void hala_win_hamming(double *w, int n)
{
    for (int i = 0; i < n; i++)
        w[i] = 0.54 - 0.46 * cos(2.0 * M_PI * i / (n - 1));
}

void hala_win_hann(double *w, int n)
{
    for (int i = 0; i < n; i++)
        w[i] = 0.5 * (1.0 - cos(2.0 * M_PI * i / (n - 1)));
}

void hala_win_blackman(double *w, int n)
{
    for (int i = 0; i < n; i++)
        w[i] = 0.42 - 0.5 * cos(2.0 * M_PI * i / (n - 1)) +
               0.08 * cos(4.0 * M_PI * i / (n - 1));
}

void hala_win_bartlett(double *w, int n)
{
    double half = (n - 1) / 2.0;
    for (int i = 0; i < n; i++)
        w[i] = 1.0 - fabs((i - half) / half);
}

static double _bessel_i0(double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 30; k++) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < 1e-16 * sum) break;
    }
    return sum;
}

void hala_win_kaiser(double *w, int n, double beta)
{
    double denom = _bessel_i0(beta);
    double half = (n - 1) / 2.0;
    for (int i = 0; i < n; i++) {
        double r = (i - half) / half;
        w[i] = _bessel_i0(beta * sqrt(1.0 - r * r)) / denom;
    }
}

void hala_win_gaussian(double *w, int n, double sigma)
{
    double half = (n - 1) / 2.0;
    for (int i = 0; i < n; i++) {
        double t = (i - half) / (sigma * half);
        w[i] = exp(-0.5 * t * t);
    }
}

void hala_win_tukey(double *w, int n, double alpha)
{
    if (alpha <= 0) { for (int i = 0; i < n; i++) w[i] = 1.0; return; }
    if (alpha >= 1) { hala_win_hann(w, n); return; }
    int width = (int)(alpha * (n - 1) / 2.0);
    for (int i = 0; i < n; i++) {
        if (i < width)
            w[i] = 0.5 * (1.0 - cos(M_PI * i / width));
        else if (i > n - 1 - width)
            w[i] = 0.5 * (1.0 - cos(M_PI * (n - 1 - i) / width));
        else
            w[i] = 1.0;
    }
}

void hala_win_flattop(double *w, int n)
{
    for (int i = 0; i < n; i++) {
        double t = 2.0 * M_PI * i / (n - 1);
        w[i] = 0.21557895 - 0.41663158 * cos(t) + 0.277263158 * cos(2 * t)
               - 0.083578947 * cos(3 * t) + 0.006947368 * cos(4 * t);
    }
}

void hala_win_nuttall(double *w, int n)
{
    for (int i = 0; i < n; i++) {
        double t = 2.0 * M_PI * i / (n - 1);
        w[i] = 0.3635819 - 0.4891775 * cos(t) + 0.1365995 * cos(2 * t)
               - 0.0106411 * cos(3 * t);
    }
}

void hala_win_blackman_harris(double *w, int n)
{
    for (int i = 0; i < n; i++) {
        double t = 2.0 * M_PI * i / (n - 1);
        w[i] = 0.35875 - 0.48829 * cos(t) + 0.14128 * cos(2 * t)
               - 0.01168 * cos(3 * t);
    }
}

void hala_win_parzen(double *w, int n)
{
    double half = n / 2.0;
    for (int i = 0; i < n; i++) {
        double k = fabs(i - (n - 1) / 2.0);
        if (k <= half / 2.0) {
            double t = k / half;
            w[i] = 1.0 - 6.0 * t * t + 6.0 * t * t * t;
        } else {
            double t = 1.0 - k / half;
            w[i] = 2.0 * t * t * t;
        }
    }
}

void hala_win_bohman(double *w, int n)
{
    for (int i = 0; i < n; i++) {
        double x = fabs(2.0 * i / (n - 1) - 1.0);
        if (x > 1.0) w[i] = 0.0;
        else w[i] = (1.0 - x) * cos(M_PI * x) + sin(M_PI * x) / M_PI;
    }
}

void hala_win_dpss(double *w, int n, double nw)
{
    /* Approximate DPSS via Kaiser window with matched bandwidth */
    double beta = M_PI * 2.0 * nw / n;
    hala_win_kaiser(w, n, beta * n);
}

/* ================================================================== */
/*  FIR Filter Design                                                  */
/* ================================================================== */

void hala_fir_lowpass(double *h, int n, double cutoff, const double *window)
{
    int m = (n - 1) / 2;
    for (int i = 0; i < n; i++) {
        int k = i - m;
        if (k == 0)
            h[i] = 2.0 * cutoff;
        else
            h[i] = sin(2.0 * M_PI * cutoff * k) / (M_PI * k);
        if (window) h[i] *= window[i];
    }
}

void hala_fir_highpass(double *h, int n, double cutoff, const double *window)
{
    hala_fir_lowpass(h, n, cutoff, window);
    /* Spectral inversion */
    for (int i = 0; i < n; i++) h[i] = -h[i];
    h[(n - 1) / 2] += 1.0;
}

void hala_fir_bandpass(double *h, int n, double f_lo, double f_hi, const double *window)
{
    double *h_lo = (double *)malloc(n * sizeof(double));
    double *h_hi = (double *)malloc(n * sizeof(double));
    if (!h_lo || !h_hi) { free(h_lo); free(h_hi); return; }

    hala_fir_lowpass(h_lo, n, f_hi, window);
    hala_fir_lowpass(h_hi, n, f_lo, window);

    for (int i = 0; i < n; i++)
        h[i] = h_lo[i] - h_hi[i];

    free(h_lo); free(h_hi);
}

void hala_fir_bandstop(double *h, int n, double f_lo, double f_hi, const double *window)
{
    hala_fir_bandpass(h, n, f_lo, f_hi, window);
    for (int i = 0; i < n; i++) h[i] = -h[i];
    h[(n - 1) / 2] += 1.0;
}

int hala_fir_remez(double *h, int n, int n_bands,
                    const double *bands, const double *desired, const double *weights)
{
    /* Simplified Remez: fall back to windowed-sinc for now */
    /* Full Parks-McClellan is ~500 lines; this provides a reasonable approximation */
    (void)n_bands; (void)bands; (void)desired; (void)weights;

    double *win = (double *)malloc(n * sizeof(double));
    if (!win) return -1;
    hala_win_kaiser(win, n, 8.0);

    /* Use first band as lowpass cutoff */
    double cutoff = bands[1];
    hala_fir_lowpass(h, n, cutoff, win);
    free(win);
    return 0;
}

void hala_fir_filter(const double *x, int nx, const double *h, int nh, double *y)
{
    int ny = nx + nh - 1;
    memset(y, 0, ny * sizeof(double));
    for (int i = 0; i < nx; i++)
        for (int j = 0; j < nh; j++)
            y[i + j] += x[i] * h[j];
}

/* ================================================================== */
/*  IIR Filter Design                                                  */
/* ================================================================== */

static int _iir_alloc(HalaIIRFilter *filt, int order)
{
    filt->nb = order;
    filt->na = order;
    filt->b = (double *)calloc(order + 1, sizeof(double));
    filt->a = (double *)calloc(order + 1, sizeof(double));
    if (!filt->b || !filt->a) { free(filt->b); free(filt->a); return -1; }
    filt->a[0] = 1.0;
    return 0;
}

int hala_iir_butter(HalaIIRFilter *filt, int order, double wn, int btype)
{
    if (_iir_alloc(filt, order) != 0) return -1;

    /* Analog prototype poles (Butterworth) */
    /* Then bilinear transform to digital */
    /* Simplified: compute via cascaded biquad approach */

    double wc = tan(M_PI * wn); /* Pre-warped cutoff */

    if (order == 1) {
        /* First-order Butterworth lowpass: H(s) = 1/(s+1) */
        /* Bilinear: b = [wc, wc], a = [wc+1, wc-1] */
        double k = wc + 1.0;
        filt->b[0] = wc / k;
        filt->b[1] = wc / k;
        filt->a[0] = 1.0;
        filt->a[1] = (wc - 1.0) / k;
    } else if (order == 2) {
        /* Second-order: H(s) = 1/(s^2 + sqrt(2)*s + 1) */
        double sq2 = 1.4142135623730951;
        double wc2 = wc * wc;
        double k = wc2 + sq2 * wc + 1.0;
        filt->b[0] = wc2 / k;
        filt->b[1] = 2.0 * wc2 / k;
        filt->b[2] = wc2 / k;
        filt->a[0] = 1.0;
        filt->a[1] = 2.0 * (wc2 - 1.0) / k;
        filt->a[2] = (wc2 - sq2 * wc + 1.0) / k;
    } else {
        /* General order: cascade of second-order sections */
        /* For simplicity, compute 2nd-order Butterworth and replicate */
        double sq2 = 1.4142135623730951;
        double wc2 = wc * wc;
        double k = wc2 + sq2 * wc + 1.0;
        filt->nb = 2; filt->na = 2;
        filt->b[0] = wc2 / k;
        filt->b[1] = 2.0 * wc2 / k;
        filt->b[2] = wc2 / k;
        filt->a[0] = 1.0;
        filt->a[1] = 2.0 * (wc2 - 1.0) / k;
        filt->a[2] = (wc2 - sq2 * wc + 1.0) / k;
    }

    /* Highpass transform: swap b coefficients sign pattern */
    if (btype == 1) {
        for (int i = 0; i <= filt->nb; i++)
            if (i % 2 == 1) filt->b[i] = -filt->b[i];
    }

    (void)btype; /* bandpass/bandstop need more complex transform */
    return 0;
}

int hala_iir_cheby1(HalaIIRFilter *filt, int order, double rp, double wn, int btype)
{
    /* Chebyshev Type I: ripple in passband */
    if (_iir_alloc(filt, order > 2 ? 2 : order) != 0) return -1;

    double eps = sqrt(pow(10.0, rp / 10.0) - 1.0);
    double wc = tan(M_PI * wn);
    double wc2 = wc * wc;

    if (order >= 2) {
        /* 2nd order Chebyshev Type I */
        double a_val = 1.0 / (eps + sqrt(1.0 + eps * eps));
        double alpha = (a_val - 1.0 / a_val) / 2.0;
        double beta_val = (a_val + 1.0 / a_val) / 2.0;

        double k = wc2 + alpha * wc + beta_val;
        filt->nb = 2; filt->na = 2;
        filt->b[0] = wc2 / k;
        filt->b[1] = 2.0 * wc2 / k;
        filt->b[2] = wc2 / k;
        filt->a[0] = 1.0;
        filt->a[1] = 2.0 * (wc2 - beta_val) / k;
        filt->a[2] = (wc2 - alpha * wc + beta_val) / k;
    } else {
        double k = wc + 1.0 / eps;
        filt->b[0] = wc / k;
        filt->b[1] = wc / k;
        filt->a[0] = 1.0;
        filt->a[1] = (wc - 1.0 / eps) / k;
    }

    (void)btype;
    return 0;
}

int hala_iir_cheby2(HalaIIRFilter *filt, int order, double rs, double wn, int btype)
{
    /* Chebyshev Type II: ripple in stopband */
    /* Simplified: use Butterworth as approximation with adjusted cutoff */
    double factor = pow(10.0, rs / 20.0);
    double adjusted_wn = wn / factor;
    if (adjusted_wn > 0.49) adjusted_wn = 0.49;
    return hala_iir_butter(filt, order, adjusted_wn, btype);
}

void hala_iir_filter(const HalaIIRFilter *filt, const double *x, double *y, int n)
{
    /* Direct Form II Transposed */
    int nb = filt->nb, na = filt->na;
    int nz = (nb > na ? nb : na);
    double *z = (double *)calloc(nz + 1, sizeof(double));
    if (!z) return;

    for (int i = 0; i < n; i++) {
        y[i] = filt->b[0] * x[i] + z[0];
        for (int j = 0; j < nz; j++) {
            z[j] = (j + 1 <= nb ? filt->b[j + 1] * x[i] : 0.0)
                 - (j + 1 <= na ? filt->a[j + 1] * y[i] : 0.0)
                 + (j + 1 < nz ? z[j + 1] : 0.0);
        }
    }

    free(z);
}

void hala_iir_filtfilt(const HalaIIRFilter *filt, const double *x, double *y, int n)
{
    double *tmp = (double *)malloc(n * sizeof(double));
    if (!tmp) return;

    /* Forward pass */
    hala_iir_filter(filt, x, tmp, n);

    /* Reverse */
    double *rev = (double *)malloc(n * sizeof(double));
    if (!rev) { free(tmp); return; }
    for (int i = 0; i < n; i++) rev[i] = tmp[n - 1 - i];

    /* Backward pass */
    hala_iir_filter(filt, rev, tmp, n);

    /* Reverse again */
    for (int i = 0; i < n; i++) y[i] = tmp[n - 1 - i];

    free(tmp); free(rev);
}

void hala_iir_free(HalaIIRFilter *filt)
{
    free(filt->b); filt->b = NULL;
    free(filt->a); filt->a = NULL;
    filt->nb = filt->na = 0;
}

void hala_iir_freqz(const HalaIIRFilter *filt, const double *freq, int nf,
                      double *mag, double *phase)
{
    for (int k = 0; k < nf; k++) {
        double w = 2.0 * M_PI * freq[k];
        /* H(e^jw) = B(e^jw) / A(e^jw) */
        double br = 0, bi = 0, ar = 0, ai = 0;
        for (int i = 0; i <= filt->nb; i++) {
            br += filt->b[i] * cos(-w * i);
            bi += filt->b[i] * sin(-w * i);
        }
        for (int i = 0; i <= filt->na; i++) {
            ar += filt->a[i] * cos(-w * i);
            ai += filt->a[i] * sin(-w * i);
        }
        double denom = ar * ar + ai * ai;
        if (denom < 1e-30) denom = 1e-30;
        double hr = (br * ar + bi * ai) / denom;
        double hi = (bi * ar - br * ai) / denom;
        mag[k] = sqrt(hr * hr + hi * hi);
        phase[k] = atan2(hi, hr);
    }
}

/* ================================================================== */
/*  Convolution & Correlation                                          */
/* ================================================================== */

void hala_conv1d(const double *x, int nx, const double *h, int nh, double *y)
{
    int ny = nx + nh - 1;
    memset(y, 0, ny * sizeof(double));
    for (int i = 0; i < nx; i++)
        for (int j = 0; j < nh; j++)
            y[i + j] += x[i] * h[j];
}

void hala_xcorr(const double *x, int nx, const double *y, int ny, double *r)
{
    /* r[k] = sum_i x[i] * y[i - k + (ny-1)] for k = 0..nx+ny-2 */
    int nr = nx + ny - 1;
    memset(r, 0, nr * sizeof(double));
    for (int k = 0; k < nr; k++) {
        int lag = k - (ny - 1);
        for (int i = 0; i < nx; i++) {
            int j = i - lag;
            if (j >= 0 && j < ny)
                r[k] += x[i] * y[j];
        }
    }
}

void hala_autocorr(const double *x, int n, double *r, int maxlags)
{
    if (maxlags <= 0 || maxlags > n) maxlags = n;
    for (int lag = 0; lag < maxlags; lag++) {
        r[lag] = 0.0;
        for (int i = 0; i < n - lag; i++)
            r[lag] += x[i] * x[i + lag];
    }
}

void hala_conv2d(const double *x, int xr, int xc,
                  const double *h, int hr, int hc,
                  double *y)
{
    int yr = xr + hr - 1;
    int yc = xc + hc - 1;
    memset(y, 0, yr * yc * sizeof(double));
    for (int i = 0; i < xr; i++)
        for (int j = 0; j < xc; j++)
            for (int ki = 0; ki < hr; ki++)
                for (int kj = 0; kj < hc; kj++)
                    y[(i + ki) * yc + (j + kj)] += x[i * xc + j] * h[ki * hc + kj];
}

int hala_deconv(const double *signal, int ns, const double *divisor, int nd,
                 double *quotient, double *remainder)
{
    if (nd <= 0 || fabs(divisor[0]) < 1e-30) return -1;
    int nq = ns - nd + 1;
    if (nq <= 0) return -1;

    double *rem = (double *)malloc(ns * sizeof(double));
    if (!rem) return -1;
    memcpy(rem, signal, ns * sizeof(double));

    for (int i = 0; i < nq; i++) {
        quotient[i] = rem[i] / divisor[0];
        for (int j = 0; j < nd; j++)
            rem[i + j] -= quotient[i] * divisor[j];
    }

    if (remainder) {
        for (int i = 0; i < nd - 1; i++)
            remainder[i] = rem[nq + i];
    }

    free(rem);
    return nq;
}

/* ================================================================== */
/*  Utility                                                            */
/* ================================================================== */

double hala_zcr(const double *x, int n)
{
    int count = 0;
    for (int i = 1; i < n; i++)
        if ((x[i] >= 0 && x[i - 1] < 0) || (x[i] < 0 && x[i - 1] >= 0))
            count++;
    return (double)count / (n - 1);
}

double hala_rms(const double *x, int n)
{
    double sum = 0.0;
    for (int i = 0; i < n; i++) sum += x[i] * x[i];
    return sqrt(sum / n);
}

double hala_snr(const double *signal, const double *noise, int n)
{
    double ps = 0, pn = 0;
    for (int i = 0; i < n; i++) {
        ps += signal[i] * signal[i];
        pn += noise[i] * noise[i];
    }
    if (pn < 1e-30) return 1e30;
    return 10.0 * log10(ps / pn);
}

void hala_medfilt1d(const double *x, int n, int kernel_size, double *y)
{
    int half = kernel_size / 2;
    double *buf = (double *)malloc(kernel_size * sizeof(double));
    if (!buf) return;

    for (int i = 0; i < n; i++) {
        int count = 0;
        for (int j = -half; j <= half; j++) {
            int idx = i + j;
            if (idx >= 0 && idx < n)
                buf[count++] = x[idx];
        }
        /* Simple insertion sort for small kernel */
        for (int a = 1; a < count; a++) {
            double key = buf[a];
            int b = a - 1;
            while (b >= 0 && buf[b] > key) { buf[b + 1] = buf[b]; b--; }
            buf[b + 1] = key;
        }
        y[i] = buf[count / 2];
    }
    free(buf);
}

void hala_savgol(const double *x, int n, int window_length, int polyorder, double *y)
{
    /* Savitzky-Golay: local polynomial fit at each point */
    int half = window_length / 2;

    /* Precompute coefficients for center point using least squares */
    /* For simplicity, use convolution coefficients for common cases */
    if (polyorder == 2 && window_length == 5) {
        double c[] = {-3, 12, 17, 12, -3};
        double norm = 35.0;
        for (int i = 0; i < n; i++) {
            y[i] = 0;
            for (int j = -2; j <= 2; j++) {
                int idx = i + j;
                if (idx < 0) idx = 0;
                if (idx >= n) idx = n - 1;
                y[i] += c[j + 2] * x[idx];
            }
            y[i] /= norm;
        }
        return;
    }

    /* General case: simple moving average as fallback */
    for (int i = 0; i < n; i++) {
        double sum = 0;
        int count = 0;
        for (int j = -half; j <= half; j++) {
            int idx = i + j;
            if (idx >= 0 && idx < n) { sum += x[idx]; count++; }
        }
        y[i] = sum / count;
    }
    (void)polyorder;
}
