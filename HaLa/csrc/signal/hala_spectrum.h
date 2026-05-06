/*
 * hala_spectrum.h - FFT and Spectral Analysis Core Types
 *
 * Topic 02: FFT & Spectrum Analysis
 * Defines four formal objects: spectrum, window config, PSD record, leakage diagnostic.
 */

#pragma once

#ifndef HALA_SPECTRUM_H
#define HALA_SPECTRUM_H

#include "hala_signal_object.h"
#include "../include/hala_fft.h"
#include "../include/hala_array.h"
#include "../include/hala_platform.h"

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Window Function Types
 * ========================================================================= */

typedef enum {
    HALA_WIN_RECTANGULAR    = 0,
    HALA_WIN_HAMMING        = 1,
    HALA_WIN_HANNING        = 2,
    HALA_WIN_BLACKMAN       = 3,
    HALA_WIN_BLACKMAN_HARRIS= 4,
    HALA_WIN_KAISER         = 5,
    HALA_WIN_GAUSSIAN       = 6,
    HALA_WIN_TUKEY          = 7,
    HALA_WIN_FLATTOP        = 8,
    HALA_WIN_NUTTALL        = 9,
    HALA_WIN_BARTLETT       = 10,
    HALA_WIN_PARZEN         = 11,
    HALA_WIN_BOHMAN         = 12,
    HALA_WIN_DPSS           = 13,  /* Discrete Prolate Spheroidal Sequences */
    HALA_WIN_CUSTOM         = 14
} hala_window_type_t;

/* =========================================================================
 * Object 1: Window Configuration Table (hala_window_config_t)
 * ========================================================================= */

typedef struct {
    hala_window_type_t type;
    int64_t            length;
    double             param;              /* Kaiser beta, Gaussian sigma, Tukey alpha, DPSS NW */
    bool               symmetric;         /* true = symmetric, false = periodic */
    double             coherent_gain;     /* sum(w)/N — auto-computed */
    double             noise_bandwidth;   /* sum(w^2)/sum(w)^2 * N — auto-computed */
    double             scalloping_loss_db;/* worst-case amplitude error in dB — auto-computed */
    char               name[64];
} hala_window_config_t;

/* =========================================================================
 * Spectrum Types and Sides
 * ========================================================================= */

typedef enum {
    HALA_SPEC_MAGNITUDE     = 0,  /* |X[k]| */
    HALA_SPEC_POWER         = 1,  /* |X[k]|^2 */
    HALA_SPEC_PSD           = 2,  /* Power spectral density (W/Hz) */
    HALA_SPEC_PHASE         = 3,  /* angle(X[k]) in radians */
    HALA_SPEC_COMPLEX       = 4,  /* raw complex output */
    HALA_SPEC_LOG_MAGNITUDE = 5   /* 20*log10(|X[k]|) in dB */
} hala_spectrum_type_t;

typedef enum {
    HALA_SPEC_ONESIDED = 0,  /* [0, fs/2] — real input */
    HALA_SPEC_TWOSIDED = 1   /* [-fs/2, fs/2) — complex input */
} hala_spectrum_side_t;

/* =========================================================================
 * Object 2: Spectrum Object (hala_spectrum_t)
 * ========================================================================= */

typedef struct {
    hala_array_t*        data;            /* spectral data array */
    hala_array_t*        freq_axis;       /* frequency axis in Hz */
    hala_spectrum_type_t type;
    hala_spectrum_side_t side;
    double               freq_resolution; /* df = fs / nfft */
    double               sample_rate;     /* Hz */
    int64_t              nfft;
    hala_window_config_t window;
    int32_t              num_averages;    /* number of Welch segments averaged */
    char                 name[128];
    int64_t              created_at;      /* Unix timestamp (seconds) */
    uint32_t             version;
    int32_t              refcount;
} hala_spectrum_t;

/* =========================================================================
 * PSD Estimation Methods
 * ========================================================================= */

typedef enum {
    HALA_PSD_PERIODOGRAM  = 0,  /* classical periodogram */
    HALA_PSD_WELCH        = 1,  /* Welch overlapped-segment averaging */
    HALA_PSD_BARTLETT     = 2,  /* Bartlett (non-overlapping segments) */
    HALA_PSD_MULTITAPER   = 3,  /* Thomson multitaper */
    HALA_PSD_BURG         = 4,  /* Burg AR model */
    HALA_PSD_YULE_WALKER  = 5   /* Yule-Walker AR model */
} hala_psd_method_t;

/* =========================================================================
 * Object 3: Power Spectral Density Record (hala_psd_record_t)
 * ========================================================================= */

typedef struct {
    hala_spectrum_t*  spectrum;       /* underlying spectrum object */
    hala_psd_method_t method;
    int64_t           segment_length; /* Welch segment length in samples */
    int64_t           overlap;        /* overlap in samples */
    int32_t           num_segments;   /* actual number of segments used */
    double            total_power;    /* integrated power over full band */
    double            bandwidth;      /* equivalent noise bandwidth (Hz) */
    double            peak_freq;      /* frequency of spectral peak (Hz) */
    double            peak_power;     /* power at spectral peak */
    double            median_freq;    /* median frequency (Hz) */
    double            mean_freq;      /* power-weighted mean frequency (Hz) */
    char              name[128];
    int64_t           created_at;     /* Unix timestamp (seconds) */
    uint32_t          version;
    int32_t           refcount;
} hala_psd_record_t;

/* =========================================================================
 * Object 4: Leakage Diagnostic Card (hala_leakage_diag_t)
 * ========================================================================= */

typedef struct {
    double             mainlobe_width_bins;  /* main lobe width in bins */
    double             mainlobe_width_hz;    /* main lobe width in Hz */
    double             highest_sidelobe_db;  /* highest sidelobe level (dB) */
    double             sidelobe_rolloff_db;  /* sidelobe roll-off rate (dB/octave) */
    double             scalloping_loss_db;   /* scalloping loss (dB) */
    double             coherent_gain;        /* coherent gain */
    double             noise_bandwidth;      /* equivalent noise bandwidth (bins) */
    double             processing_gain_db;   /* processing gain (dB) */
    hala_window_type_t window_type;
    int64_t            nfft;
    double             sample_rate;
    bool               passed;               /* true if leakage within acceptable limits */
    char               diagnosis[256];       /* human-readable diagnostic text */
} hala_leakage_diag_t;

/* =========================================================================
 * API: Window Functions
 * ========================================================================= */

/* Create a window configuration; metrics are auto-computed. */
HALA_EXPORT hala_window_config_t hala_window_config_create(
    hala_window_type_t type,
    int64_t            length,
    double             param,
    bool               symmetric);

/* Generate window coefficients as a float64 array. Caller owns the result. */
HALA_EXPORT hala_array_t* hala_window_generate(const hala_window_config_t* config);

/* (Re)compute coherent_gain, noise_bandwidth, scalloping_loss_db in-place. */
HALA_EXPORT void hala_window_config_compute_metrics(hala_window_config_t* config);

/* Return a static string name for the window type (e.g. "Hamming"). */
HALA_EXPORT const char* hala_window_type_name(hala_window_type_t type);

/* =========================================================================
 * API: Spectrum Object
 * ========================================================================= */

/* Allocate an empty spectrum object (refcount = 1). */
HALA_EXPORT hala_spectrum_t* hala_spectrum_create(void);

/* Decrement refcount; free when it reaches zero. */
HALA_EXPORT void hala_spectrum_destroy(hala_spectrum_t* spec);

/* Increment refcount and return spec. */
HALA_EXPORT hala_spectrum_t* hala_spectrum_incref(hala_spectrum_t* spec);

/* Deep copy; new object has refcount = 1. */
HALA_EXPORT hala_spectrum_t* hala_spectrum_copy(const hala_spectrum_t* src);

/* Compute spectrum from a signal with the given FFT size, window, and output type. */
HALA_EXPORT hala_spectrum_t* hala_spectrum_from_signal(
    const hala_signal_t*        sig,
    int64_t                     nfft,
    const hala_window_config_t* win,
    hala_spectrum_type_t        type);

/* Convenience wrappers around hala_spectrum_from_signal. */
HALA_EXPORT hala_spectrum_t* hala_spectrum_magnitude(
    const hala_signal_t* sig, int64_t nfft, const hala_window_config_t* win);

HALA_EXPORT hala_spectrum_t* hala_spectrum_phase(
    const hala_signal_t* sig, int64_t nfft, const hala_window_config_t* win);

HALA_EXPORT hala_spectrum_t* hala_spectrum_power(
    const hala_signal_t* sig, int64_t nfft, const hala_window_config_t* win);

/* Return the frequency (Hz) of the spectral peak. */
HALA_EXPORT double hala_spectrum_peak_freq(const hala_spectrum_t* spec);

/* Return the value at the spectral peak. */
HALA_EXPORT double hala_spectrum_peak_value(const hala_spectrum_t* spec);

/* Return the -3 dB bandwidth around the dominant peak (Hz). */
HALA_EXPORT double hala_spectrum_bandwidth_3db(const hala_spectrum_t* spec);

/* Convert spectral data to dB scale; returns a new float64 array. Caller owns it. */
HALA_EXPORT hala_array_t* hala_spectrum_to_db(const hala_spectrum_t* spec);

/* =========================================================================
 * API: Power Spectral Density Record
 * ========================================================================= */

/* Allocate an empty PSD record (refcount = 1). */
HALA_EXPORT hala_psd_record_t* hala_psd_create(void);

/* Decrement refcount; free when it reaches zero. */
HALA_EXPORT void hala_psd_destroy(hala_psd_record_t* rec);

/* Classical periodogram PSD estimate. */
HALA_EXPORT hala_psd_record_t* hala_psd_periodogram(
    const hala_signal_t*        sig,
    int64_t                     nfft,
    const hala_window_config_t* win);

/* Welch overlapped-segment averaged PSD. */
HALA_EXPORT hala_psd_record_t* hala_psd_welch(
    const hala_signal_t*        sig,
    int64_t                     segment_len,
    int64_t                     overlap,
    const hala_window_config_t* win);

/* Bartlett non-overlapping segment PSD. */
HALA_EXPORT hala_psd_record_t* hala_psd_bartlett(
    const hala_signal_t* sig,
    int64_t              segment_len);

/* Thomson multitaper PSD; nw = time-bandwidth product, num_tapers = K. */
HALA_EXPORT hala_psd_record_t* hala_psd_multitaper(
    const hala_signal_t* sig,
    int64_t              nfft,
    double               nw,
    int32_t              num_tapers);

/* Compute derived statistics (total_power, peak_freq, mean_freq, etc.) in-place. */
HALA_EXPORT void hala_psd_compute_stats(hala_psd_record_t* rec);

/* =========================================================================
 * API: Leakage Diagnostics
 * ========================================================================= */

/* Analyse spectral leakage properties for a given window / FFT configuration. */
HALA_EXPORT hala_leakage_diag_t hala_leakage_diagnose(
    const hala_window_config_t* win,
    int64_t                     nfft,
    double                      sample_rate);

/* Diagnose leakage directly from a signal (auto-selects nfft if nfft == 0). */
HALA_EXPORT hala_leakage_diag_t hala_leakage_diagnose_signal(
    const hala_signal_t*        sig,
    const hala_window_config_t* win,
    int64_t                     nfft);

/* Return a static one-line summary string from a diagnostic result. */
HALA_EXPORT const char* hala_leakage_summary(const hala_leakage_diag_t* diag);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SPECTRUM_H */
