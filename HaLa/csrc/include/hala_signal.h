/**
 * hala_signal.h - Signal processing library
 */
#ifndef HALA_SIGNAL_H
#define HALA_SIGNAL_H

#include "hala_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Filter types ───────────────────────────────────────────────── */
typedef enum {
    HALA_FILT_LOWPASS, HALA_FILT_HIGHPASS,
    HALA_FILT_BANDPASS, HALA_FILT_BANDSTOP
} hala_filter_type_t;

/** IIR filter coefficients (b, a) */
typedef struct {
    hala_array_t* b;  /* Numerator */
    hala_array_t* a;  /* Denominator */
    int32_t order;
} hala_iir_filter_t;

HALA_EXPORT void hala_iir_filter_free(hala_iir_filter_t* f);

/* ── IIR filter design ──────────────────────────────────────────── */
HALA_EXPORT hala_iir_filter_t hala_butter(int32_t order, double cutoff, hala_filter_type_t type, double fs);
HALA_EXPORT hala_iir_filter_t hala_cheby1(int32_t order, double rp, double cutoff, hala_filter_type_t type, double fs);
HALA_EXPORT hala_iir_filter_t hala_cheby2(int32_t order, double rs, double cutoff, hala_filter_type_t type, double fs);

/* ── FIR filter design ──────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_firwin(int32_t numtaps, double cutoff, hala_filter_type_t type, double fs);

/* ── Filtering ──────────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_lfilter(const hala_array_t* b, const hala_array_t* a, const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_filtfilt(const hala_array_t* b, const hala_array_t* a, const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_convolve(const hala_array_t* a, const hala_array_t* b, const char* mode);

/* ── Window functions ───────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_window_hamming(int64_t n);
HALA_EXPORT hala_array_t* hala_window_hanning(int64_t n);
HALA_EXPORT hala_array_t* hala_window_blackman(int64_t n);
HALA_EXPORT hala_array_t* hala_window_kaiser(int64_t n, double beta);

/* ── Spectral analysis ──────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_periodogram(const hala_array_t* x, double fs);
HALA_EXPORT hala_array_t* hala_welch(const hala_array_t* x, int64_t nperseg, double fs);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SIGNAL_H */
