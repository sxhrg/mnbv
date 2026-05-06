/**
 * signal_ops.cpp - Signal operations for HaLa
 *
 * Implements slicing, concatenation, arithmetic, transforms, and statistics
 * for hala_signal_t objects.
 */

#define HALA_BUILDING

#include "hala_signal_object.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Internal helpers
 * ═══════════════════════════════════════════════════════════════════ */

/* Copy spec/units/domain from src into dst signal, update time_axis for
 * a new sample count. Does NOT touch dst->data. */
static void copy_meta(hala_signal_t* dst, const hala_signal_t* src,
                      int64_t num_samples)
{
    dst->spec   = src->spec;
    dst->units  = src->units;
    dst->domain = src->domain;
    dst->time_axis = src->time_axis;
    dst->time_axis.num_samples = num_samples;
    if (src->spec.sample_rate > 0.0)
        dst->time_axis.duration = (double)num_samples / src->spec.sample_rate;
    dst->time_axis.is_nonuniform       = false;
    dst->time_axis.nonuniform_timestamps = NULL;
}

/* Return samples-per-channel for a signal. */
static int64_t sig_nsamples(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return 0;
    int32_t nch = sig->spec.num_channels;
    if (nch <= 1) return sig->data->size;
    /* interleaved: total_elements / num_channels */
    return sig->data->size / (int64_t)nch;
}

/* Get flat element index for sample s, channel c (interleaved layout). */
static inline int64_t flat_idx(int64_t s, int32_t c, int32_t nch)
{
    return s * (int64_t)nch + (int64_t)c;
}

/* ═══════════════════════════════════════════════════════════════════
 * Slice & Concat
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT
hala_signal_t* hala_signal_slice(const hala_signal_t* sig,
                                  int64_t start, int64_t end)
{
    if (!sig || !sig->data) return NULL;

    int64_t total = sig_nsamples(sig);
    if (start < 0) start = 0;
    if (end > total) end = total;
    if (start >= end) return NULL;

    int64_t  len = end - start;
    int32_t  nch = sig->spec.num_channels;
    int64_t  elem_start = start * (int64_t)nch;
    int64_t  elem_len   = len   * (int64_t)nch;

    /* Build output array by copying the relevant elements */
    int64_t shape[1] = { elem_len };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    for (int64_t i = 0; i < elem_len; ++i)
        hala_array_set_f64(arr, i, hala_array_get_f64(sig->data, elem_start + i));

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;

    copy_meta(out, sig, len);
    /* Preserve start_time offset */
    if (sig->spec.sample_rate > 0.0)
        out->time_axis.start_time = sig->time_axis.start_time +
                                    (double)start / sig->spec.sample_rate;
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_concat(const hala_signal_t** signals, int32_t count)
{
    if (!signals || count <= 0) return NULL;
    if (!signals[0]) return NULL;

    double   sr  = signals[0]->spec.sample_rate;
    int32_t  nch = signals[0]->spec.num_channels;

    /* Validate all segments */
    int64_t total_samples = 0;
    for (int32_t i = 0; i < count; ++i) {
        if (!signals[i] || !signals[i]->data) return NULL;
        if (signals[i]->spec.sample_rate  != sr)  return NULL;
        if (signals[i]->spec.num_channels != nch)  return NULL;
        total_samples += sig_nsamples(signals[i]);
    }

    int64_t total_elem = total_samples * (int64_t)nch;
    int64_t shape[1]   = { total_elem };
    hala_array_t* arr  = hala_array_empty(1, shape, signals[0]->spec.dtype);
    if (!arr) return NULL;

    int64_t offset = 0;
    for (int32_t i = 0; i < count; ++i) {
        int64_t seg_elem = sig_nsamples(signals[i]) * (int64_t)nch;
        for (int64_t j = 0; j < seg_elem; ++j)
            hala_array_set_f64(arr, offset + j,
                               hala_array_get_f64(signals[i]->data, j));
        offset += seg_elem;
    }

    hala_signal_t* out = hala_signal_from_array(arr, &signals[0]->spec,
                                                 signals[0]->domain);
    hala_array_decref(arr);
    if (!out) return NULL;

    copy_meta(out, signals[0], total_samples);
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_extract_channel(const hala_signal_t* sig,
                                            int32_t channel)
{
    if (!sig || !sig->data) return NULL;
    int32_t nch = sig->spec.num_channels;
    if (channel < 0 || channel >= nch) return NULL;

    int64_t ns = sig_nsamples(sig);
    int64_t shape[1] = { ns };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    for (int64_t s = 0; s < ns; ++s)
        hala_array_set_f64(arr, s,
            hala_array_get_f64(sig->data, flat_idx(s, channel, nch)));

    /* Build a mono spec */
    hala_sample_spec_t mono_spec = sig->spec;
    mono_spec.num_channels   = 1;
    mono_spec.channel_layout = HALA_LAYOUT_MONO;

    hala_signal_t* out = hala_signal_from_array(arr, &mono_spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;

    copy_meta(out, sig, ns);
    out->spec = mono_spec;
    return out;
}

/* ═══════════════════════════════════════════════════════════════════
 * Arithmetic
 * ═══════════════════════════════════════════════════════════════════ */

/* Check that two signals are compatible for binary ops */
static int binary_compat(const hala_signal_t* a, const hala_signal_t* b)
{
    if (!a || !b || !a->data || !b->data) return 0;
    if (a->spec.sample_rate  != b->spec.sample_rate)  return 0;
    if (a->spec.num_channels != b->spec.num_channels)  return 0;
    if (sig_nsamples(a)      != sig_nsamples(b))       return 0;
    return 1;
}

HALA_EXPORT
hala_signal_t* hala_signal_mix(const hala_signal_t* a, const hala_signal_t* b,
                                double gain_a, double gain_b)
{
    if (!binary_compat(a, b)) return NULL;

    int64_t total = a->data->size;
    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, a->spec.dtype);
    if (!arr) return NULL;

    for (int64_t i = 0; i < total; ++i)
        hala_array_set_f64(arr, i,
            gain_a * hala_array_get_f64(a->data, i) +
            gain_b * hala_array_get_f64(b->data, i));

    hala_signal_t* out = hala_signal_from_array(arr, &a->spec, a->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, a, sig_nsamples(a));
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_scale(const hala_signal_t* sig, double factor)
{
    if (!sig || !sig->data) return NULL;

    int64_t total = sig->data->size;
    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    for (int64_t i = 0; i < total; ++i)
        hala_array_set_f64(arr, i,
            factor * hala_array_get_f64(sig->data, i));

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, sig_nsamples(sig));
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_add(const hala_signal_t* a, const hala_signal_t* b)
{
    if (!binary_compat(a, b)) return NULL;

    int64_t total = a->data->size;
    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, a->spec.dtype);
    if (!arr) return NULL;

    for (int64_t i = 0; i < total; ++i)
        hala_array_set_f64(arr, i,
            hala_array_get_f64(a->data, i) +
            hala_array_get_f64(b->data, i));

    hala_signal_t* out = hala_signal_from_array(arr, &a->spec, a->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, a, sig_nsamples(a));
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_subtract(const hala_signal_t* a,
                                     const hala_signal_t* b)
{
    if (!binary_compat(a, b)) return NULL;

    int64_t total = a->data->size;
    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, a->spec.dtype);
    if (!arr) return NULL;

    for (int64_t i = 0; i < total; ++i)
        hala_array_set_f64(arr, i,
            hala_array_get_f64(a->data, i) -
            hala_array_get_f64(b->data, i));

    hala_signal_t* out = hala_signal_from_array(arr, &a->spec, a->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, a, sig_nsamples(a));
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_multiply(const hala_signal_t* a,
                                     const hala_signal_t* b)
{
    if (!binary_compat(a, b)) return NULL;

    int64_t total = a->data->size;
    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, a->spec.dtype);
    if (!arr) return NULL;

    for (int64_t i = 0; i < total; ++i)
        hala_array_set_f64(arr, i,
            hala_array_get_f64(a->data, i) *
            hala_array_get_f64(b->data, i));

    hala_signal_t* out = hala_signal_from_array(arr, &a->spec, a->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, a, sig_nsamples(a));
    return out;
}

/* ═══════════════════════════════════════════════════════════════════
 * Transforms
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT
hala_signal_t* hala_signal_normalize(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return NULL;

    int64_t total = sig->data->size;
    double  peak  = 0.0;
    for (int64_t i = 0; i < total; ++i) {
        double v = fabs(hala_array_get_f64(sig->data, i));
        if (v > peak) peak = v;
    }
    if (peak == 0.0) return hala_signal_copy(sig);

    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    double inv = 1.0 / peak;
    for (int64_t i = 0; i < total; ++i)
        hala_array_set_f64(arr, i,
            hala_array_get_f64(sig->data, i) * inv);

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, sig_nsamples(sig));
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_normalize_peak(const hala_signal_t* sig,
                                           double target_peak)
{
    if (!sig || !sig->data || target_peak <= 0.0) return NULL;

    int64_t total = sig->data->size;
    double  peak  = 0.0;
    for (int64_t i = 0; i < total; ++i) {
        double v = fabs(hala_array_get_f64(sig->data, i));
        if (v > peak) peak = v;
    }
    if (peak == 0.0) return hala_signal_copy(sig);

    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    double scale = target_peak / peak;
    for (int64_t i = 0; i < total; ++i)
        hala_array_set_f64(arr, i,
            hala_array_get_f64(sig->data, i) * scale);

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, sig_nsamples(sig));
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_zero_pad(const hala_signal_t* sig,
                                     int64_t pad_before, int64_t pad_after)
{
    if (!sig || !sig->data) return NULL;
    if (pad_before < 0) pad_before = 0;
    if (pad_after  < 0) pad_after  = 0;

    int32_t nch      = sig->spec.num_channels;
    int64_t ns       = sig_nsamples(sig);
    int64_t ns_out   = ns + pad_before + pad_after;
    int64_t total    = ns_out * (int64_t)nch;

    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_zeros(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    /* Copy original samples after the leading pad */
    int64_t src_total = sig->data->size;
    int64_t dst_off   = pad_before * (int64_t)nch;
    for (int64_t i = 0; i < src_total; ++i)
        hala_array_set_f64(arr, dst_off + i,
            hala_array_get_f64(sig->data, i));

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, ns_out);
    if (sig->spec.sample_rate > 0.0)
        out->time_axis.start_time = sig->time_axis.start_time -
                                    (double)pad_before / sig->spec.sample_rate;
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_reverse(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return NULL;

    int32_t nch   = sig->spec.num_channels;
    int64_t ns    = sig_nsamples(sig);
    int64_t total = sig->data->size;

    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    for (int64_t s = 0; s < ns; ++s) {
        int64_t src_s = ns - 1 - s;
        for (int32_t c = 0; c < nch; ++c)
            hala_array_set_f64(arr, flat_idx(s, c, nch),
                hala_array_get_f64(sig->data, flat_idx(src_s, c, nch)));
    }

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, ns);
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_remove_dc(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return NULL;

    int32_t nch   = sig->spec.num_channels;
    int64_t ns    = sig_nsamples(sig);
    int64_t total = sig->data->size;

    /* Compute per-channel mean */
    double* means = (double*)calloc((size_t)nch, sizeof(double));
    if (!means) return NULL;

    for (int64_t s = 0; s < ns; ++s)
        for (int32_t c = 0; c < nch; ++c)
            means[c] += hala_array_get_f64(sig->data, flat_idx(s, c, nch));

    if (ns > 0) {
        for (int32_t c = 0; c < nch; ++c)
            means[c] /= (double)ns;
    }

    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) { free(means); return NULL; }

    for (int64_t s = 0; s < ns; ++s)
        for (int32_t c = 0; c < nch; ++c)
            hala_array_set_f64(arr, flat_idx(s, c, nch),
                hala_array_get_f64(sig->data, flat_idx(s, c, nch)) - means[c]);

    free(means);

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, ns);
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_fade_in(const hala_signal_t* sig,
                                    int64_t num_samples)
{
    if (!sig || !sig->data) return NULL;

    int32_t nch   = sig->spec.num_channels;
    int64_t ns    = sig_nsamples(sig);
    int64_t total = sig->data->size;
    if (num_samples > ns) num_samples = ns;
    if (num_samples < 0)  num_samples = 0;

    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    for (int64_t s = 0; s < ns; ++s) {
        double gain = (s < num_samples && num_samples > 0)
                      ? (double)s / (double)(num_samples - 1 > 0 ? num_samples - 1 : 1)
                      : 1.0;
        for (int32_t c = 0; c < nch; ++c)
            hala_array_set_f64(arr, flat_idx(s, c, nch),
                gain * hala_array_get_f64(sig->data, flat_idx(s, c, nch)));
    }

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, ns);
    return out;
}

HALA_EXPORT
hala_signal_t* hala_signal_fade_out(const hala_signal_t* sig,
                                     int64_t num_samples)
{
    if (!sig || !sig->data) return NULL;

    int32_t nch   = sig->spec.num_channels;
    int64_t ns    = sig_nsamples(sig);
    int64_t total = sig->data->size;
    if (num_samples > ns) num_samples = ns;
    if (num_samples < 0)  num_samples = 0;

    int64_t fade_start = ns - num_samples;

    int64_t shape[1] = { total };
    hala_array_t* arr = hala_array_empty(1, shape, sig->spec.dtype);
    if (!arr) return NULL;

    for (int64_t s = 0; s < ns; ++s) {
        double gain = 1.0;
        if (s >= fade_start && num_samples > 0) {
            int64_t pos = s - fade_start;
            int64_t len = num_samples - 1 > 0 ? num_samples - 1 : 1;
            gain = 1.0 - (double)pos / (double)len;
            if (gain < 0.0) gain = 0.0;
        }
        for (int32_t c = 0; c < nch; ++c)
            hala_array_set_f64(arr, flat_idx(s, c, nch),
                gain * hala_array_get_f64(sig->data, flat_idx(s, c, nch)));
    }

    hala_signal_t* out = hala_signal_from_array(arr, &sig->spec, sig->domain);
    hala_array_decref(arr);
    if (!out) return NULL;
    copy_meta(out, sig, ns);
    return out;
}

/* ═══════════════════════════════════════════════════════════════════
 * Statistics
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT
double hala_signal_rms(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size == 0) return 0.0;
    int64_t n   = sig->data->size;
    double  acc = 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double v = hala_array_get_f64(sig->data, i);
        acc += v * v;
    }
    return sqrt(acc / (double)n);
}

HALA_EXPORT
double hala_signal_peak(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size == 0) return 0.0;
    int64_t n    = sig->data->size;
    double  peak = 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double v = fabs(hala_array_get_f64(sig->data, i));
        if (v > peak) peak = v;
    }
    return peak;
}

HALA_EXPORT
double hala_signal_energy(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size == 0) return 0.0;
    int64_t n   = sig->data->size;
    double  acc = 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double v = hala_array_get_f64(sig->data, i);
        acc += v * v;
    }
    return acc;
}

HALA_EXPORT
double hala_signal_power(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size == 0) return 0.0;
    return hala_signal_energy(sig) / (double)sig->data->size;
}

HALA_EXPORT
double hala_signal_crest_factor(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size == 0) return 0.0;
    double rms  = hala_signal_rms(sig);
    if (rms == 0.0) return 0.0;
    return hala_signal_peak(sig) / rms;
}

HALA_EXPORT
double hala_signal_dc_offset(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size == 0) return 0.0;
    int64_t n   = sig->data->size;
    double  acc = 0.0;
    for (int64_t i = 0; i < n; ++i)
        acc += hala_array_get_f64(sig->data, i);
    return acc / (double)n;
}

HALA_EXPORT
double hala_signal_dynamic_range_db(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size == 0) return 0.0;
    int64_t n    = sig->data->size;
    double  vmax = 0.0;
    double  vmin = 1e300;

    for (int64_t i = 0; i < n; ++i) {
        double v = fabs(hala_array_get_f64(sig->data, i));
        if (v > vmax) vmax = v;
        if (v > 0.0 && v < vmin) vmin = v;
    }
    if (vmax == 0.0 || vmin >= 1e300 || vmin == 0.0) return 0.0;
    return 20.0 * log10(vmax / vmin);
}

HALA_EXPORT
double hala_signal_zero_crossing_rate(const hala_signal_t* sig)
{
    if (!sig || !sig->data || sig->data->size < 2) return 0.0;
    int64_t n       = sig->data->size;
    int64_t crosses = 0;
    double  prev    = hala_array_get_f64(sig->data, 0);

    for (int64_t i = 1; i < n; ++i) {
        double cur = hala_array_get_f64(sig->data, i);
        /* Count sign change (treat zero as positive) */
        if ((prev < 0.0 && cur >= 0.0) || (prev >= 0.0 && cur < 0.0))
            ++crosses;
        prev = cur;
    }
    return (double)crosses / (double)(n - 1);
}

HALA_EXPORT
double hala_signal_snr(const hala_signal_t* signal,
                        const hala_signal_t* noise)
{
    if (!signal || !noise || !signal->data || !noise->data) return 0.0;

    double sig_power   = hala_signal_power(signal);
    double noise_power = hala_signal_power(noise);

    if (noise_power == 0.0) return 0.0;
    if (sig_power   == 0.0) return 0.0;

    return 10.0 * log10(sig_power / noise_power);
}

#ifdef __cplusplus
} /* extern "C" */
#endif
