/**
 * spectral.cpp - Spectrum objects and PSD estimators for HaLa
 *
 * This unit keeps the legacy array-level periodogram / Welch entrypoints
 * while also implementing the Topic 02 spectrum object model declared in
 * hala_spectrum.h. The implementation is self-contained so it can build in
 * the current signal target without depending on additional shared build
 * configuration.
 */

#define HALA_BUILDING

#include "hala_spectrum.h"
#include "../include/hala_signal.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

#ifdef HALA_WINDOWS
#include <windows.h>
#include <wchar.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const double HALA_SPEC_DB_FLOOR = 1e-300;

typedef struct {
    double mainlobe_width_bins;
    double highest_sidelobe_db;
    double rolloff_db_per_octave;
} s_window_leakage_profile_t;

static int64_t s_now_posix(void)
{
#ifdef HALA_WINDOWS
    FILETIME ft;
    ULARGE_INTEGER uli;
    GetSystemTimeAsFileTime(&ft);
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    return (int64_t)((uli.QuadPart - 116444736000000000ULL) / 10000000ULL);
#else
    return (int64_t)time(NULL);
#endif
}

static void s_strncpy_safe(char* dst, size_t cap, const char* src)
{
    if (!dst || cap == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    std::strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

static bool s_dtype_is_complex(hala_dtype_t dtype)
{
    return dtype == HALA_C64 || dtype == HALA_C128;
}

static int64_t s_min_i64(int64_t a, int64_t b)
{
    return (a < b) ? a : b;
}

static int64_t s_next_pow2(int64_t value)
{
    int64_t n = 1;
    if (value <= 1) return 1;
    while (n < value && n > 0) n <<= 1;
    return (n > 0) ? n : value;
}

static const char* s_window_type_name_local(hala_window_type_t type)
{
    switch (type) {
        case HALA_WIN_RECTANGULAR: return "rectangular";
        case HALA_WIN_HAMMING: return "hamming";
        case HALA_WIN_HANNING: return "hanning";
        case HALA_WIN_BLACKMAN: return "blackman";
        case HALA_WIN_BLACKMAN_HARRIS: return "blackman-harris";
        case HALA_WIN_KAISER: return "kaiser";
        case HALA_WIN_GAUSSIAN: return "gaussian";
        case HALA_WIN_TUKEY: return "tukey";
        case HALA_WIN_FLATTOP: return "flattop";
        case HALA_WIN_NUTTALL: return "nuttall";
        case HALA_WIN_BARTLETT: return "bartlett";
        case HALA_WIN_PARZEN: return "parzen";
        case HALA_WIN_BOHMAN: return "bohman";
        case HALA_WIN_DPSS: return "dpss";
        case HALA_WIN_CUSTOM: return "custom";
        default: return "unknown";
    }
}

static const char* s_spectrum_type_name_local(hala_spectrum_type_t type)
{
    switch (type) {
        case HALA_SPEC_MAGNITUDE: return "magnitude";
        case HALA_SPEC_POWER: return "power";
        case HALA_SPEC_PSD: return "psd";
        case HALA_SPEC_PHASE: return "phase";
        case HALA_SPEC_COMPLEX: return "complex";
        case HALA_SPEC_LOG_MAGNITUDE: return "log_magnitude";
        default: return "spectrum";
    }
}

static const char* s_psd_method_name_local(hala_psd_method_t method)
{
    switch (method) {
        case HALA_PSD_PERIODOGRAM: return "periodogram";
        case HALA_PSD_WELCH: return "welch";
        case HALA_PSD_BARTLETT: return "bartlett";
        case HALA_PSD_MULTITAPER: return "multitaper";
        case HALA_PSD_BURG: return "burg";
        case HALA_PSD_YULE_WALKER: return "yule_walker";
        default: return "psd";
    }
}

static double s_bessel_i0(double x)
{
    double sum = 1.0;
    double term = 1.0;
    double half = x * 0.5;
    int k;
    for (k = 1; k <= 25; ++k) {
        double r = half / (double)k;
        term *= r * r;
        sum += term;
        if (term < 1e-16 * sum) break;
    }
    return sum;
}

static double s_window_denom(int64_t n, bool symmetric)
{
    if (n <= 1) return 1.0;
    return symmetric ? (double)(n - 1) : (double)n;
}

static void s_fill_rectangular(double* dst, int64_t n)
{
    int64_t i;
    for (i = 0; i < n; ++i) dst[i] = 1.0;
}

static bool s_fill_window_samples(double* dst, const hala_window_config_t* config)
{
    int64_t i;
    int64_t n;
    double d;

    if (!dst || !config || config->length <= 0) return false;

    n = config->length;
    if (n == 1) {
        dst[0] = 1.0;
        return true;
    }

    d = s_window_denom(n, config->symmetric);

    switch (config->type) {
        case HALA_WIN_RECTANGULAR:
        case HALA_WIN_CUSTOM:
            s_fill_rectangular(dst, n);
            return true;

        case HALA_WIN_HAMMING:
            for (i = 0; i < n; ++i)
                dst[i] = 0.54 - 0.46 * std::cos(2.0 * M_PI * (double)i / d);
            return true;

        case HALA_WIN_HANNING:
            for (i = 0; i < n; ++i)
                dst[i] = 0.5 * (1.0 - std::cos(2.0 * M_PI * (double)i / d));
            return true;

        case HALA_WIN_BLACKMAN:
            for (i = 0; i < n; ++i) {
                double x = 2.0 * M_PI * (double)i / d;
                dst[i] = 0.42 - 0.5 * std::cos(x) + 0.08 * std::cos(2.0 * x);
            }
            return true;

        case HALA_WIN_BLACKMAN_HARRIS:
            for (i = 0; i < n; ++i) {
                double x = 2.0 * M_PI * (double)i / d;
                dst[i] = 0.35875
                       - 0.48829 * std::cos(x)
                       + 0.14128 * std::cos(2.0 * x)
                       - 0.01168 * std::cos(3.0 * x);
            }
            return true;

        case HALA_WIN_KAISER: {
            double beta = (config->param > 0.0) ? config->param : 8.6;
            double denom = s_bessel_i0(beta);
            for (i = 0; i < n; ++i) {
                double r = 2.0 * (double)i / d - 1.0;
                double v = 1.0 - r * r;
                dst[i] = (v <= 0.0) ? 0.0 : s_bessel_i0(beta * std::sqrt(v)) / denom;
            }
            return true;
        }

        case HALA_WIN_GAUSSIAN: {
            double sigma = (config->param > 0.0) ? config->param : 0.4;
            double half = d * 0.5;
            for (i = 0; i < n; ++i) {
                double x = ((double)i - half) / (sigma * half);
                dst[i] = std::exp(-0.5 * x * x);
            }
            return true;
        }

        case HALA_WIN_TUKEY: {
            double alpha = config->param;
            double width;
            if (alpha <= 0.0) {
                s_fill_rectangular(dst, n);
                return true;
            }
            if (alpha >= 1.0) {
                hala_window_config_t tmp = *config;
                tmp.type = HALA_WIN_HANNING;
                tmp.param = 0.0;
                return s_fill_window_samples(dst, &tmp);
            }
            width = alpha * d * 0.5;
            if (width <= 0.0) {
                s_fill_rectangular(dst, n);
                return true;
            }
            for (i = 0; i < n; ++i) {
                double x = (double)i;
                if (x < width) {
                    dst[i] = 0.5 * (1.0 - std::cos(M_PI * x / width));
                } else if (x <= d - width) {
                    dst[i] = 1.0;
                } else {
                    dst[i] = 0.5 * (1.0 - std::cos(M_PI * (d - x) / width));
                }
            }
            return true;
        }

        case HALA_WIN_FLATTOP:
            for (i = 0; i < n; ++i) {
                double x = 2.0 * M_PI * (double)i / d;
                dst[i] = 0.21557895
                       - 0.41663158 * std::cos(x)
                       + 0.277263158 * std::cos(2.0 * x)
                       - 0.083578947 * std::cos(3.0 * x)
                       + 0.006947368 * std::cos(4.0 * x);
            }
            return true;

        case HALA_WIN_NUTTALL:
            for (i = 0; i < n; ++i) {
                double x = 2.0 * M_PI * (double)i / d;
                dst[i] = 0.3635819
                       - 0.4891775 * std::cos(x)
                       + 0.1365995 * std::cos(2.0 * x)
                       - 0.0106411 * std::cos(3.0 * x);
            }
            return true;

        case HALA_WIN_BARTLETT:
            for (i = 0; i < n; ++i) {
                double x = 2.0 * (double)i / d - 1.0;
                dst[i] = 1.0 - std::fabs(x);
            }
            return true;

        case HALA_WIN_PARZEN: {
            double half = (double)(n - 1) * 0.5;
            if (half <= 0.0) {
                dst[0] = 1.0;
                return true;
            }
            for (i = 0; i < n; ++i) {
                double u = std::fabs((double)i - half) / half;
                if (u >= 1.0) {
                    dst[i] = 0.0;
                } else if (u <= 0.5) {
                    dst[i] = 1.0 - 6.0 * u * u * (1.0 - u);
                } else {
                    double v = 1.0 - u;
                    dst[i] = 2.0 * v * v * v;
                }
            }
            return true;
        }

        case HALA_WIN_BOHMAN: {
            double half = (double)(n - 1) * 0.5;
            if (half <= 0.0) {
                dst[0] = 1.0;
                return true;
            }
            for (i = 0; i < n; ++i) {
                double x = std::fabs((double)i - half) / half;
                if (x >= 1.0) {
                    dst[i] = 0.0;
                } else {
                    dst[i] = (1.0 - x) * std::cos(M_PI * x) + std::sin(M_PI * x) / M_PI;
                }
            }
            return true;
        }

        case HALA_WIN_DPSS: {
            hala_window_config_t tmp = *config;
            tmp.type = HALA_WIN_KAISER;
            tmp.param = (config->param > 0.0) ? (M_PI * config->param) : (M_PI * 4.0);
            return s_fill_window_samples(dst, &tmp);
        }

        default:
            s_fill_rectangular(dst, n);
            return true;
    }
}

static void s_compute_window_metrics_local(hala_window_config_t* config)
{
    double* samples;
    int64_t i;
    double sum_w = 0.0;
    double sum_w2 = 0.0;
    double re = 0.0;
    double im = 0.0;

    if (!config || config->length <= 0) return;

    samples = (double*)hala_alloc((size_t)config->length * sizeof(double));
    if (!samples) return;

    if (!s_fill_window_samples(samples, config)) {
        hala_free(samples);
        return;
    }

    for (i = 0; i < config->length; ++i) {
        double w = samples[i];
        double phase = M_PI * (double)i / (double)config->length;
        sum_w += w;
        sum_w2 += w * w;
        re += w * std::cos(phase);
        im += w * std::sin(phase);
    }

    config->coherent_gain = sum_w / (double)config->length;
    config->noise_bandwidth = (sum_w != 0.0)
        ? (double)config->length * sum_w2 / (sum_w * sum_w)
        : 0.0;

    if (sum_w > 0.0) {
        double mag = std::sqrt(re * re + im * im);
        config->scalloping_loss_db = 20.0 * std::log10((mag > 0.0) ? (mag / sum_w) : 1.0);
    } else {
        config->scalloping_loss_db = 0.0;
    }

    hala_free(samples);
}

static hala_window_config_t s_resolve_window_config(
    const hala_window_config_t* source,
    int64_t                     length)
{
    hala_window_config_t config;

    std::memset(&config, 0, sizeof(config));
    if (source) config = *source;

    if (config.type == HALA_WIN_CUSTOM) config.type = HALA_WIN_RECTANGULAR;
    config.length = (length > 0) ? length : 1;

    if (config.name[0] == '\0' || config.name[sizeof(config.name) - 1] != '\0')
        s_strncpy_safe(config.name, sizeof(config.name), s_window_type_name_local(config.type));

    s_compute_window_metrics_local(&config);
    return config;
}

static double* s_build_window_buffer(
    const hala_window_config_t* source,
    int64_t                     length,
    hala_window_config_t*       out_config)
{
    hala_window_config_t config = s_resolve_window_config(source, length);
    double* samples;

    samples = (double*)hala_alloc((size_t)config.length * sizeof(double));
    if (!samples) return NULL;

    if (!s_fill_window_samples(samples, &config)) {
        hala_free(samples);
        return NULL;
    }

    if (out_config) *out_config = config;
    return samples;
}

static double s_read_real_flat(const hala_array_t* arr, int64_t index)
{
    switch (arr->dtype) {
        case HALA_F64: return ((const double*)arr->data)[index];
        case HALA_F32: return (double)((const float*)arr->data)[index];
        case HALA_I32: return (double)((const int32_t*)arr->data)[index];
        case HALA_I64: return (double)((const int64_t*)arr->data)[index];
        case HALA_U8: return (double)((const uint8_t*)arr->data)[index];
        case HALA_BOOL: return ((const bool*)arr->data)[index] ? 1.0 : 0.0;
        case HALA_C64: return (double)((const hala_complex64_t*)arr->data)[index].real;
        case HALA_C128: return ((const hala_complex128_t*)arr->data)[index].real;
        default: return hala_array_get_f64(arr, index);
    }
}

static hala_complex128_t s_read_complex_flat(const hala_array_t* arr, int64_t index)
{
    hala_complex128_t value;
    value.real = 0.0;
    value.imag = 0.0;

    switch (arr->dtype) {
        case HALA_C128:
            return ((const hala_complex128_t*)arr->data)[index];
        case HALA_C64: {
            const hala_complex64_t raw = ((const hala_complex64_t*)arr->data)[index];
            value.real = (double)raw.real;
            value.imag = (double)raw.imag;
            return value;
        }
        default:
            value.real = s_read_real_flat(arr, index);
            return value;
    }
}

static int64_t s_signal_num_mono_samples(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return 0;
    if (sig->spec.num_channels != 1) return 0;

    if (sig->data->ndim == 1) return sig->data->shape[0];

    if (sig->data->ndim == 2) {
        if (sig->data->shape[0] == 1) return sig->data->shape[1];
        if (sig->data->shape[1] == 1) return sig->data->shape[0];
    }

    return 0;
}

static hala_array_t* s_prepare_signal_source(
    const hala_signal_t* sig,
    bool*                out_complex,
    int64_t*             out_samples)
{
    hala_array_t* source;
    int64_t sample_count;

    if (!sig || !sig->data) return NULL;
    if (sig->spec.sample_rate <= 0.0) return NULL;
    if (sig->domain != HALA_DOMAIN_TIME && sig->domain != HALA_DOMAIN_UNKNOWN) return NULL;

    sample_count = s_signal_num_mono_samples(sig);
    if (sample_count <= 0) return NULL;

    source = hala_array_contiguous((hala_array_t*)sig->data);
    if (!source) return NULL;

    if (out_complex) *out_complex = s_dtype_is_complex(source->dtype);
    if (out_samples) *out_samples = sample_count;
    return source;
}

static hala_array_t* s_fftshift_complex_array(const hala_array_t* input)
{
    hala_array_t* output;
    const hala_complex128_t* src;
    hala_complex128_t* dst;
    int64_t shape[1];
    int64_t n;
    int64_t shift;
    int64_t i;

    if (!input || input->ndim != 1 || input->dtype != HALA_C128) return NULL;

    n = input->size;
    shape[0] = n;
    output = hala_array_empty(1, shape, HALA_C128);
    if (!output) return NULL;

    src = (const hala_complex128_t*)input->data;
    dst = (hala_complex128_t*)output->data;
    shift = n / 2;

    for (i = 0; i < n; ++i)
        dst[i] = src[(i + shift) % n];

    return output;
}

static hala_array_t* s_fftshift_real_array(const hala_array_t* input)
{
    hala_array_t* output;
    const double* src;
    double* dst;
    int64_t shape[1];
    int64_t n;
    int64_t shift;
    int64_t i;

    if (!input || input->ndim != 1 || input->dtype != HALA_F64) return NULL;

    n = input->size;
    shape[0] = n;
    output = hala_array_empty(1, shape, HALA_F64);
    if (!output) return NULL;

    src = (const double*)input->data;
    dst = (double*)output->data;
    shift = n / 2;

    for (i = 0; i < n; ++i)
        dst[i] = src[(i + shift) % n];

    return output;
}

static hala_array_t* s_build_frequency_axis(
    int64_t nfft,
    double  sample_rate,
    bool    onesided)
{
    hala_array_t* axis;

    if (nfft <= 0 || sample_rate <= 0.0) return NULL;

    axis = onesided
        ? hala_rfftfreq(nfft, 1.0 / sample_rate)
        : hala_fftfreq(nfft, 1.0 / sample_rate);
    if (!axis) return NULL;

    if (!onesided) {
        hala_array_t* shifted = s_fftshift_real_array(axis);
        hala_array_decref(axis);
        axis = shifted;
    }

    return axis;
}

static hala_array_t* s_compute_fft_windowed(
    const hala_array_t* source,
    bool                complex_input,
    int64_t             start,
    int64_t             segment_len,
    int64_t             nfft,
    const double*       window)
{
    int64_t shape[1];
    int64_t used_len;
    int64_t i;
    hala_array_t* input = NULL;
    hala_array_t* fft = NULL;

    if (!source || !window || segment_len <= 0 || nfft <= 0) return NULL;

    used_len = s_min_i64(segment_len, nfft);
    shape[0] = nfft;

    if (complex_input) {
        hala_complex128_t* data;
        input = hala_array_empty(1, shape, HALA_C128);
        if (!input) return NULL;

        std::memset(input->data, 0, (size_t)nfft * sizeof(hala_complex128_t));
        data = (hala_complex128_t*)input->data;

        for (i = 0; i < used_len; ++i) {
            hala_complex128_t sample = s_read_complex_flat(source, start + i);
            data[i].real = sample.real * window[i];
            data[i].imag = sample.imag * window[i];
        }

        fft = hala_fft(input);
    } else {
        double* data;
        input = hala_array_empty(1, shape, HALA_F64);
        if (!input) return NULL;

        std::memset(input->data, 0, (size_t)nfft * sizeof(double));
        data = (double*)input->data;

        for (i = 0; i < used_len; ++i)
            data[i] = s_read_real_flat(source, start + i) * window[i];

        fft = hala_rfft(input);
    }

    hala_array_decref(input);
    return fft;
}

static void s_compute_window_sums(
    const double* window,
    int64_t       segment_len,
    int64_t       nfft,
    double*       out_sum,
    double*       out_sum2)
{
    int64_t i;
    int64_t used_len = s_min_i64(segment_len, nfft);
    double sum = 0.0;
    double sum2 = 0.0;

    for (i = 0; i < used_len; ++i) {
        sum += window[i];
        sum2 += window[i] * window[i];
    }

    if (out_sum) *out_sum = sum;
    if (out_sum2) *out_sum2 = sum2;
}

static hala_array_t* s_transform_raw_fft(
    const hala_array_t*      raw_fft,
    hala_spectrum_type_t     type,
    hala_spectrum_side_t     side,
    int64_t                  nfft,
    double                   sample_rate,
    double                   sum_w,
    double                   sum_w2)
{
    hala_array_t* output;
    const hala_complex128_t* src;
    double* dst;
    int64_t bins;
    int64_t shape[1];
    int64_t i;
    bool onesided;
    bool even_nfft;
    double amp_norm;
    double power_norm;
    double psd_norm;

    if (!raw_fft || raw_fft->dtype != HALA_C128 || raw_fft->ndim != 1) return NULL;
    if (type == HALA_SPEC_COMPLEX) return hala_array_copy(raw_fft);

    bins = raw_fft->size;
    shape[0] = bins;
    output = hala_array_empty(1, shape, HALA_F64);
    if (!output) return NULL;

    src = (const hala_complex128_t*)raw_fft->data;
    dst = (double*)output->data;
    onesided = (side == HALA_SPEC_ONESIDED);
    even_nfft = ((nfft % 2) == 0);
    amp_norm = (sum_w > 0.0) ? sum_w : 1.0;
    power_norm = amp_norm * amp_norm;
    psd_norm = (sample_rate > 0.0 && sum_w2 > 0.0) ? (sample_rate * sum_w2) : 1.0;

    for (i = 0; i < bins; ++i) {
        const double re = src[i].real;
        const double im = src[i].imag;
        const double mag2 = re * re + im * im;
        const double mag = std::sqrt(mag2);
        double bin_factor = 1.0;

        if (onesided && i > 0 && !(even_nfft && i == bins - 1))
            bin_factor = 2.0;

        switch (type) {
            case HALA_SPEC_MAGNITUDE:
                dst[i] = (mag / amp_norm) * bin_factor;
                break;
            case HALA_SPEC_POWER:
                dst[i] = (mag2 / power_norm) * bin_factor;
                break;
            case HALA_SPEC_PSD:
                dst[i] = (mag2 / psd_norm) * bin_factor;
                break;
            case HALA_SPEC_PHASE:
                dst[i] = std::atan2(im, re);
                break;
            case HALA_SPEC_LOG_MAGNITUDE: {
                double value = (mag / amp_norm) * bin_factor;
                if (value < HALA_SPEC_DB_FLOOR) value = HALA_SPEC_DB_FLOOR;
                dst[i] = 20.0 * std::log10(value);
                break;
            }
            default:
                dst[i] = mag;
                break;
        }
    }

    return output;
}

static void s_make_spectrum_name(
    char*                 dst,
    size_t                cap,
    const char*           source_name,
    hala_spectrum_type_t  type)
{
    const char* type_name = s_spectrum_type_name_local(type);
    if (source_name && source_name[0] != '\0')
        std::snprintf(dst, cap, "%s.%s", source_name, type_name);
    else
        std::snprintf(dst, cap, "%s_spectrum", type_name);
    dst[cap - 1] = '\0';
}

static void s_make_psd_name(
    char*              dst,
    size_t             cap,
    const char*        source_name,
    hala_psd_method_t  method)
{
    const char* method_name = s_psd_method_name_local(method);
    if (source_name && source_name[0] != '\0')
        std::snprintf(dst, cap, "%s.%s", source_name, method_name);
    else
        std::snprintf(dst, cap, "%s", method_name);
    dst[cap - 1] = '\0';
}

static hala_spectrum_t* s_make_spectrum_from_raw_fft(
    const hala_array_t*         raw_fft,
    const char*                 source_name,
    int64_t                     window_len,
    const double*               window,
    const hala_window_config_t* window_config,
    hala_spectrum_type_t        type,
    hala_spectrum_side_t        side,
    int64_t                     nfft,
    double                      sample_rate,
    int32_t                     num_averages)
{
    hala_array_t* data = NULL;
    hala_array_t* freq_axis = NULL;
    hala_spectrum_t* spectrum = NULL;
    double sum_w = 0.0;
    double sum_w2 = 0.0;

    if (!raw_fft || !window || !window_config) return NULL;

    s_compute_window_sums(window, window_len, nfft, &sum_w, &sum_w2);
    data = s_transform_raw_fft(raw_fft, type, side, nfft, sample_rate, sum_w, sum_w2);
    if (!data) return NULL;

    freq_axis = s_build_frequency_axis(nfft, sample_rate, side == HALA_SPEC_ONESIDED);
    if (!freq_axis) {
        hala_array_decref(data);
        return NULL;
    }

    spectrum = (hala_spectrum_t*)hala_calloc(1, sizeof(hala_spectrum_t));
    if (!spectrum) {
        hala_array_decref(data);
        hala_array_decref(freq_axis);
        return NULL;
    }

    spectrum->data = data;
    spectrum->freq_axis = freq_axis;
    spectrum->type = type;
    spectrum->side = side;
    spectrum->freq_resolution = sample_rate / (double)nfft;
    spectrum->sample_rate = sample_rate;
    spectrum->nfft = nfft;
    spectrum->window = *window_config;
    spectrum->num_averages = (num_averages > 0) ? num_averages : 1;
    spectrum->created_at = s_now_posix();
    spectrum->version = 1;
    spectrum->refcount = 1;
    s_make_spectrum_name(spectrum->name, sizeof(spectrum->name), source_name, type);

    return spectrum;
}

static hala_spectrum_t* s_compute_spectrum_from_source(
    const hala_array_t*         source,
    bool                        complex_input,
    int64_t                     total_samples,
    int64_t                     start,
    int64_t                     segment_len,
    int64_t                     nfft,
    const double*               window,
    const hala_window_config_t* window_config,
    double                      sample_rate,
    hala_spectrum_type_t        type,
    int32_t                     num_averages,
    const char*                 source_name)
{
    hala_array_t* raw_fft;
    hala_array_t* shifted_fft = NULL;
    hala_spectrum_t* spectrum;
    hala_spectrum_side_t side;

    if (!source || !window || !window_config) return NULL;
    if (start < 0 || segment_len <= 0 || nfft <= 0) return NULL;
    if (start + segment_len > total_samples) return NULL;

    raw_fft = s_compute_fft_windowed(source, complex_input, start, segment_len, nfft, window);
    if (!raw_fft) return NULL;

    side = complex_input ? HALA_SPEC_TWOSIDED : HALA_SPEC_ONESIDED;
    if (complex_input) {
        shifted_fft = s_fftshift_complex_array(raw_fft);
        hala_array_decref(raw_fft);
        raw_fft = shifted_fft;
        if (!raw_fft) return NULL;
    }

    spectrum = s_make_spectrum_from_raw_fft(
        raw_fft,
        source_name,
        segment_len,
        window,
        window_config,
        type,
        side,
        nfft,
        sample_rate,
        num_averages);

    hala_array_decref(raw_fft);
    return spectrum;
}

static double s_spectrum_metric_at(const hala_spectrum_t* spectrum, int64_t index)
{
    if (!spectrum || !spectrum->data || index < 0 || index >= spectrum->data->size) return 0.0;

    if (spectrum->data->dtype == HALA_C128) {
        const hala_complex128_t value = ((const hala_complex128_t*)spectrum->data->data)[index];
        return std::sqrt(value.real * value.real + value.imag * value.imag);
    }

    if (spectrum->type == HALA_SPEC_PHASE)
        return std::fabs(hala_array_get_f64(spectrum->data, index));

    return hala_array_get_f64(spectrum->data, index);
}

static int64_t s_spectrum_peak_index(const hala_spectrum_t* spectrum)
{
    int64_t i;
    int64_t best_index = 0;
    double best_value = -1.0e300;

    if (!spectrum || !spectrum->data || spectrum->data->size <= 0) return -1;

    for (i = 0; i < spectrum->data->size; ++i) {
        double metric = s_spectrum_metric_at(spectrum, i);
        if (metric > best_value) {
            best_value = metric;
            best_index = i;
        }
    }

    return best_index;
}

static s_window_leakage_profile_t s_window_leakage_profile(const hala_window_config_t* config)
{
    s_window_leakage_profile_t profile;
    double param = config ? config->param : 0.0;

    profile.mainlobe_width_bins = 4.0;
    profile.highest_sidelobe_db = -30.0;
    profile.rolloff_db_per_octave = -12.0;

    if (!config) return profile;

    switch (config->type) {
        case HALA_WIN_RECTANGULAR:
            profile.mainlobe_width_bins = 2.0;
            profile.highest_sidelobe_db = -13.3;
            profile.rolloff_db_per_octave = -6.0;
            break;
        case HALA_WIN_HANNING:
            profile.mainlobe_width_bins = 4.0;
            profile.highest_sidelobe_db = -31.5;
            profile.rolloff_db_per_octave = -18.0;
            break;
        case HALA_WIN_HAMMING:
            profile.mainlobe_width_bins = 4.0;
            profile.highest_sidelobe_db = -42.7;
            profile.rolloff_db_per_octave = -6.0;
            break;
        case HALA_WIN_BLACKMAN:
            profile.mainlobe_width_bins = 6.0;
            profile.highest_sidelobe_db = -58.1;
            profile.rolloff_db_per_octave = -18.0;
            break;
        default:
            break;
    }

    return profile;
}

extern "C" {

HALA_EXPORT hala_spectrum_t* hala_spectrum_create(void)
{
    hala_spectrum_t* spectrum = (hala_spectrum_t*)hala_calloc(1, sizeof(hala_spectrum_t));
    if (!spectrum) return NULL;
    spectrum->created_at = s_now_posix();
    spectrum->version = 1;
    spectrum->refcount = 1;
    return spectrum;
}

HALA_EXPORT void hala_spectrum_destroy(hala_spectrum_t* spectrum)
{
    int32_t rc;
    if (!spectrum) return;

    rc = (int32_t)HALA_ATOMIC_DEC(&spectrum->refcount);
    if (rc > 0) return;

    if (spectrum->data) hala_array_decref(spectrum->data);
    if (spectrum->freq_axis) hala_array_decref(spectrum->freq_axis);
    hala_free(spectrum);
}

HALA_EXPORT hala_spectrum_t* hala_spectrum_incref(hala_spectrum_t* spectrum)
{
    if (!spectrum) return NULL;
    HALA_ATOMIC_INC(&spectrum->refcount);
    return spectrum;
}

HALA_EXPORT hala_spectrum_t* hala_spectrum_copy(const hala_spectrum_t* source)
{
    hala_spectrum_t* copy;
    if (!source) return NULL;

    copy = hala_spectrum_create();
    if (!copy) return NULL;

    *copy = *source;
    copy->refcount = 1;
    copy->data = source->data ? hala_array_copy(source->data) : NULL;
    copy->freq_axis = source->freq_axis ? hala_array_copy(source->freq_axis) : NULL;

    if ((source->data && !copy->data) || (source->freq_axis && !copy->freq_axis)) {
        if (copy->data) hala_array_decref(copy->data);
        if (copy->freq_axis) hala_array_decref(copy->freq_axis);
        hala_free(copy);
        return NULL;
    }

    return copy;
}

HALA_EXPORT hala_spectrum_t* hala_spectrum_from_signal(
    const hala_signal_t*        signal,
    int64_t                     nfft,
    const hala_window_config_t* window,
    hala_spectrum_type_t        type)
{
    hala_array_t* source;
    hala_window_config_t resolved_window;
    hala_spectrum_t* spectrum;
    double* window_samples;
    bool complex_input = false;
    int64_t sample_count = 0;

    if (!signal) return NULL;

    source = s_prepare_signal_source(signal, &complex_input, &sample_count);
    if (!source) return NULL;

    if (nfft <= 0) nfft = sample_count;

    window_samples = s_build_window_buffer(window, sample_count, &resolved_window);
    if (!window_samples) {
        if (source != signal->data) hala_array_decref(source);
        return NULL;
    }

    spectrum = s_compute_spectrum_from_source(
        source,
        complex_input,
        sample_count,
        0,
        sample_count,
        nfft,
        window_samples,
        &resolved_window,
        signal->spec.sample_rate,
        type,
        1,
        signal->name);

    hala_free(window_samples);
    if (source != signal->data) hala_array_decref(source);
    return spectrum;
}

HALA_EXPORT hala_spectrum_t* hala_spectrum_magnitude(
    const hala_signal_t*        signal,
    int64_t                     nfft,
    const hala_window_config_t* window)
{
    return hala_spectrum_from_signal(signal, nfft, window, HALA_SPEC_MAGNITUDE);
}

HALA_EXPORT hala_spectrum_t* hala_spectrum_phase(
    const hala_signal_t*        signal,
    int64_t                     nfft,
    const hala_window_config_t* window)
{
    return hala_spectrum_from_signal(signal, nfft, window, HALA_SPEC_PHASE);
}

HALA_EXPORT hala_spectrum_t* hala_spectrum_power(
    const hala_signal_t*        signal,
    int64_t                     nfft,
    const hala_window_config_t* window)
{
    return hala_spectrum_from_signal(signal, nfft, window, HALA_SPEC_POWER);
}

HALA_EXPORT double hala_spectrum_peak_freq(const hala_spectrum_t* spectrum)
{
    int64_t index = s_spectrum_peak_index(spectrum);
    if (index < 0 || !spectrum || !spectrum->freq_axis) return 0.0;
    return hala_array_get_f64(spectrum->freq_axis, index);
}

HALA_EXPORT double hala_spectrum_peak_value(const hala_spectrum_t* spectrum)
{
    int64_t index = s_spectrum_peak_index(spectrum);
    if (index < 0) return 0.0;
    return s_spectrum_metric_at(spectrum, index);
}

HALA_EXPORT double hala_spectrum_bandwidth_3db(const hala_spectrum_t* spectrum)
{
    int64_t peak_index;
    int64_t left;
    int64_t right;
    double peak_value;
    double threshold;
    double left_freq;
    double right_freq;

    if (!spectrum || !spectrum->data || !spectrum->freq_axis || spectrum->data->size <= 1)
        return 0.0;

    peak_index = s_spectrum_peak_index(spectrum);
    if (peak_index < 0) return 0.0;

    peak_value = s_spectrum_metric_at(spectrum, peak_index);
    if (peak_value <= 0.0) return 0.0;

    switch (spectrum->type) {
        case HALA_SPEC_POWER:
        case HALA_SPEC_PSD:
            threshold = peak_value * 0.5;
            break;
        case HALA_SPEC_LOG_MAGNITUDE:
            threshold = peak_value - 3.0;
            break;
        default:
            threshold = peak_value / std::sqrt(2.0);
            break;
    }

    left = peak_index;
    while (left > 0 && s_spectrum_metric_at(spectrum, left - 1) >= threshold) --left;

    right = peak_index;
    while (right + 1 < spectrum->data->size &&
           s_spectrum_metric_at(spectrum, right + 1) >= threshold) ++right;

    left_freq = hala_array_get_f64(spectrum->freq_axis, left);
    right_freq = hala_array_get_f64(spectrum->freq_axis, right);
    return std::fabs(right_freq - left_freq);
}

HALA_EXPORT hala_array_t* hala_spectrum_to_db(const hala_spectrum_t* spectrum)
{
    hala_array_t* output;
    double* dst;
    int64_t shape[1];
    int64_t i;

    if (!spectrum || !spectrum->data || spectrum->data->ndim != 1) return NULL;

    if (spectrum->type == HALA_SPEC_LOG_MAGNITUDE)
        return hala_array_copy(spectrum->data);

    shape[0] = spectrum->data->size;
    output = hala_array_empty(1, shape, HALA_F64);
    if (!output) return NULL;

    dst = (double*)output->data;

    if (spectrum->data->dtype == HALA_C128) {
        const hala_complex128_t* src = (const hala_complex128_t*)spectrum->data->data;
        for (i = 0; i < spectrum->data->size; ++i) {
            double mag = std::sqrt(src[i].real * src[i].real + src[i].imag * src[i].imag);
            if (mag < HALA_SPEC_DB_FLOOR) mag = HALA_SPEC_DB_FLOOR;
            dst[i] = 20.0 * std::log10(mag);
        }
    } else {
        for (i = 0; i < spectrum->data->size; ++i) {
            double value = std::fabs(hala_array_get_f64(spectrum->data, i));
            if (value < HALA_SPEC_DB_FLOOR) value = HALA_SPEC_DB_FLOOR;
            if (spectrum->type == HALA_SPEC_POWER || spectrum->type == HALA_SPEC_PSD)
                dst[i] = 10.0 * std::log10(value);
            else
                dst[i] = 20.0 * std::log10(value);
        }
    }

    return output;
}

HALA_EXPORT hala_psd_record_t* hala_psd_create(void)
{
    hala_psd_record_t* record = (hala_psd_record_t*)hala_calloc(1, sizeof(hala_psd_record_t));
    if (!record) return NULL;
    record->created_at = s_now_posix();
    record->version = 1;
    record->refcount = 1;
    return record;
}

HALA_EXPORT void hala_psd_destroy(hala_psd_record_t* record)
{
    int32_t rc;
    if (!record) return;

    rc = (int32_t)HALA_ATOMIC_DEC(&record->refcount);
    if (rc > 0) return;

    if (record->spectrum) hala_spectrum_destroy(record->spectrum);
    hala_free(record);
}

HALA_EXPORT void hala_psd_compute_stats(hala_psd_record_t* record)
{
    const hala_spectrum_t* spectrum;
    int64_t i;
    int64_t best_index;
    int64_t bins;
    double df;
    double sum_power = 0.0;
    double weighted_freq = 0.0;
    double cumulative = 0.0;
    double half_total = 0.0;

    if (!record || !record->spectrum || !record->spectrum->data || !record->spectrum->freq_axis)
        return;

    spectrum = record->spectrum;
    bins = spectrum->data->size;
    if (bins <= 0) return;

    df = std::fabs(spectrum->freq_resolution);
    if (df <= 0.0 && bins > 1)
        df = std::fabs(hala_array_get_f64(spectrum->freq_axis, 1) -
                       hala_array_get_f64(spectrum->freq_axis, 0));
    if (df <= 0.0) df = 1.0;

    best_index = s_spectrum_peak_index(spectrum);
    record->peak_freq = (best_index >= 0) ? hala_array_get_f64(spectrum->freq_axis, best_index) : 0.0;
    record->peak_power = (best_index >= 0) ? hala_array_get_f64(spectrum->data, best_index) : 0.0;

    for (i = 0; i < bins; ++i) {
        double power = hala_array_get_f64(spectrum->data, i);
        double freq = hala_array_get_f64(spectrum->freq_axis, i);
        if (power < 0.0) power = 0.0;
        sum_power += power;
        weighted_freq += freq * power;
    }

    record->total_power = sum_power * df;
    record->mean_freq = (sum_power > 0.0) ? (weighted_freq / sum_power) : 0.0;
    record->bandwidth = spectrum->window.noise_bandwidth * df;

    half_total = sum_power * 0.5;
    for (i = 0; i < bins; ++i) {
        double power = hala_array_get_f64(spectrum->data, i);
        if (power < 0.0) power = 0.0;
        cumulative += power;
        if (cumulative >= half_total) {
            record->median_freq = hala_array_get_f64(spectrum->freq_axis, i);
            break;
        }
    }
}

HALA_EXPORT hala_psd_record_t* hala_psd_periodogram(
    const hala_signal_t*        signal,
    int64_t                     nfft,
    const hala_window_config_t* window)
{
    hala_psd_record_t* record;
    int64_t sample_count;

    if (!signal) return NULL;

    sample_count = s_signal_num_mono_samples(signal);
    if (sample_count <= 0) return NULL;

    record = hala_psd_create();
    if (!record) return NULL;

    record->spectrum = hala_spectrum_from_signal(signal, nfft, window, HALA_SPEC_PSD);
    if (!record->spectrum) {
        hala_psd_destroy(record);
        return NULL;
    }

    record->method = HALA_PSD_PERIODOGRAM;
    record->segment_length = sample_count;
    record->overlap = 0;
    record->num_segments = 1;
    s_make_psd_name(record->name, sizeof(record->name), signal->name, record->method);
    hala_psd_compute_stats(record);
    return record;
}

HALA_EXPORT hala_psd_record_t* hala_psd_welch(
    const hala_signal_t*        signal,
    int64_t                     segment_len,
    int64_t                     overlap,
    const hala_window_config_t* window)
{
    hala_array_t* source;
    hala_window_config_t resolved_window;
    hala_psd_record_t* record = NULL;
    hala_spectrum_t* averaged = NULL;
    hala_array_t* avg_data = NULL;
    hala_array_t* freq_axis = NULL;
    double* accum = NULL;
    double* window_samples = NULL;
    bool complex_input = false;
    int64_t sample_count = 0;
    int64_t start;
    int64_t step;
    int64_t bins;
    int64_t shape[1];
    int32_t num_segments = 0;

    if (!signal) return NULL;

    source = s_prepare_signal_source(signal, &complex_input, &sample_count);
    if (!source) return NULL;

    if (segment_len <= 0) goto cleanup;
    if (segment_len > sample_count) segment_len = sample_count;
    if (overlap < 0) overlap = 0;
    if (overlap >= segment_len) overlap = segment_len - 1;

    step = segment_len - overlap;
    if (step <= 0) goto cleanup;

    window_samples = s_build_window_buffer(window, segment_len, &resolved_window);
    if (!window_samples) goto cleanup;

    bins = complex_input ? segment_len : (segment_len / 2 + 1);
    accum = (double*)hala_calloc((size_t)bins, sizeof(double));
    if (!accum) goto cleanup;

    for (start = 0; start + segment_len <= sample_count; start += step) {
        hala_spectrum_t* segment_spec = s_compute_spectrum_from_source(
            source,
            complex_input,
            sample_count,
            start,
            segment_len,
            segment_len,
            window_samples,
            &resolved_window,
            signal->spec.sample_rate,
            HALA_SPEC_PSD,
            1,
            signal->name);
        int64_t i;

        if (!segment_spec) goto cleanup;

        if (!freq_axis) {
            freq_axis = hala_array_copy(segment_spec->freq_axis);
            if (!freq_axis) {
                hala_spectrum_destroy(segment_spec);
                goto cleanup;
            }
        }

        for (i = 0; i < bins; ++i)
            accum[i] += hala_array_get_f64(segment_spec->data, i);

        ++num_segments;
        hala_spectrum_destroy(segment_spec);
    }

    if (num_segments <= 0) goto cleanup;

    shape[0] = bins;
    avg_data = hala_array_empty(1, shape, HALA_F64);
    if (!avg_data) goto cleanup;

    {
        double* dst = (double*)avg_data->data;
        int64_t i;
        for (i = 0; i < bins; ++i)
            dst[i] = accum[i] / (double)num_segments;
    }

    averaged = hala_spectrum_create();
    if (!averaged) goto cleanup;

    averaged->data = avg_data;
    averaged->freq_axis = freq_axis;
    averaged->type = HALA_SPEC_PSD;
    averaged->side = complex_input ? HALA_SPEC_TWOSIDED : HALA_SPEC_ONESIDED;
    averaged->freq_resolution = signal->spec.sample_rate / (double)segment_len;
    averaged->sample_rate = signal->spec.sample_rate;
    averaged->nfft = segment_len;
    averaged->window = resolved_window;
    averaged->num_averages = num_segments;
    s_make_spectrum_name(averaged->name, sizeof(averaged->name), signal->name, HALA_SPEC_PSD);
    avg_data = NULL;
    freq_axis = NULL;

    record = hala_psd_create();
    if (!record) goto cleanup;

    record->spectrum = averaged;
    record->method = HALA_PSD_WELCH;
    record->segment_length = segment_len;
    record->overlap = overlap;
    record->num_segments = num_segments;
    s_make_psd_name(record->name, sizeof(record->name), signal->name, record->method);
    averaged = NULL;

    hala_psd_compute_stats(record);

cleanup:
    if (averaged) hala_spectrum_destroy(averaged);
    if (avg_data) hala_array_decref(avg_data);
    if (freq_axis) hala_array_decref(freq_axis);
    if (window_samples) hala_free(window_samples);
    if (accum) hala_free(accum);
    if (source && source != signal->data) hala_array_decref(source);
    return record;
}

HALA_EXPORT hala_psd_record_t* hala_psd_bartlett(
    const hala_signal_t* signal,
    int64_t              segment_len)
{
    hala_window_config_t rect;
    hala_psd_record_t* record;

    std::memset(&rect, 0, sizeof(rect));
    rect.type = HALA_WIN_RECTANGULAR;
    rect.length = segment_len;
    rect.symmetric = false;
    s_strncpy_safe(rect.name, sizeof(rect.name), s_window_type_name_local(rect.type));
    s_compute_window_metrics_local(&rect);

    record = hala_psd_welch(signal, segment_len, 0, &rect);
    if (!record) return NULL;

    record->method = HALA_PSD_BARTLETT;
    record->overlap = 0;
    s_make_psd_name(record->name, sizeof(record->name), signal ? signal->name : NULL, record->method);
    return record;
}

HALA_EXPORT hala_psd_record_t* hala_psd_multitaper(
    const hala_signal_t* signal,
    int64_t              nfft,
    double               nw,
    int32_t              num_tapers)
{
    hala_array_t* source;
    hala_window_config_t base_config;
    hala_psd_record_t* record = NULL;
    hala_spectrum_t* averaged = NULL;
    hala_array_t* avg_data = NULL;
    hala_array_t* freq_axis = NULL;
    double* base_window = NULL;
    double* accum = NULL;
    bool complex_input = false;
    int64_t sample_count = 0;
    int64_t bins;
    int64_t shape[1];
    int32_t taper_index;

    if (!signal || num_tapers <= 0) return NULL;

    source = s_prepare_signal_source(signal, &complex_input, &sample_count);
    if (!source) return NULL;

    if (nfft <= 0) nfft = sample_count;
    if (nw <= 0.0) nw = 4.0;

    std::memset(&base_config, 0, sizeof(base_config));
    base_config.type = HALA_WIN_DPSS;
    base_config.length = sample_count;
    base_config.param = nw;
    base_config.symmetric = true;
    s_strncpy_safe(base_config.name, sizeof(base_config.name), s_window_type_name_local(base_config.type));
    s_compute_window_metrics_local(&base_config);

    base_window = s_build_window_buffer(&base_config, sample_count, &base_config);
    if (!base_window) goto cleanup;

    bins = complex_input ? nfft : (nfft / 2 + 1);
    accum = (double*)hala_calloc((size_t)bins, sizeof(double));
    if (!accum) goto cleanup;

    for (taper_index = 0; taper_index < num_tapers; ++taper_index) {
        double* taper = (double*)hala_alloc((size_t)sample_count * sizeof(double));
        hala_spectrum_t* taper_spec;
        hala_window_config_t taper_config = base_config;
        double sum_sq = 0.0;
        double inv_norm;
        int64_t i;

        if (!taper) goto cleanup;

        for (i = 0; i < sample_count; ++i) {
            double modulation = std::sin(M_PI * (double)(taper_index + 1) * (double)(i + 1) /
                                         (double)(sample_count + 1));
            taper[i] = base_window[i] * modulation;
            sum_sq += taper[i] * taper[i];
        }

        if (sum_sq <= 0.0) {
            hala_free(taper);
            goto cleanup;
        }

        inv_norm = 1.0 / std::sqrt(sum_sq);
        for (i = 0; i < sample_count; ++i) taper[i] *= inv_norm;

        std::snprintf(taper_config.name, sizeof(taper_config.name), "dpss_taper_%d", taper_index + 1);
        taper_config.name[sizeof(taper_config.name) - 1] = '\0';

        taper_spec = s_compute_spectrum_from_source(
            source,
            complex_input,
            sample_count,
            0,
            sample_count,
            nfft,
            taper,
            &taper_config,
            signal->spec.sample_rate,
            HALA_SPEC_PSD,
            num_tapers,
            signal->name);
        hala_free(taper);

        if (!taper_spec) goto cleanup;

        if (!freq_axis) {
            freq_axis = hala_array_copy(taper_spec->freq_axis);
            if (!freq_axis) {
                hala_spectrum_destroy(taper_spec);
                goto cleanup;
            }
        }

        for (i = 0; i < bins; ++i)
            accum[i] += hala_array_get_f64(taper_spec->data, i);

        hala_spectrum_destroy(taper_spec);
    }

    shape[0] = bins;
    avg_data = hala_array_empty(1, shape, HALA_F64);
    if (!avg_data) goto cleanup;

    {
        double* dst = (double*)avg_data->data;
        int64_t i;
        for (i = 0; i < bins; ++i)
            dst[i] = accum[i] / (double)num_tapers;
    }

    averaged = hala_spectrum_create();
    if (!averaged) goto cleanup;

    averaged->data = avg_data;
    averaged->freq_axis = freq_axis;
    averaged->type = HALA_SPEC_PSD;
    averaged->side = complex_input ? HALA_SPEC_TWOSIDED : HALA_SPEC_ONESIDED;
    averaged->freq_resolution = signal->spec.sample_rate / (double)nfft;
    averaged->sample_rate = signal->spec.sample_rate;
    averaged->nfft = nfft;
    averaged->window = base_config;
    averaged->num_averages = num_tapers;
    s_make_spectrum_name(averaged->name, sizeof(averaged->name), signal->name, HALA_SPEC_PSD);
    avg_data = NULL;
    freq_axis = NULL;

    record = hala_psd_create();
    if (!record) goto cleanup;

    record->spectrum = averaged;
    record->method = HALA_PSD_MULTITAPER;
    record->segment_length = sample_count;
    record->overlap = 0;
    record->num_segments = num_tapers;
    s_make_psd_name(record->name, sizeof(record->name), signal->name, record->method);
    averaged = NULL;

    hala_psd_compute_stats(record);

cleanup:
    if (averaged) hala_spectrum_destroy(averaged);
    if (avg_data) hala_array_decref(avg_data);
    if (freq_axis) hala_array_decref(freq_axis);
    if (accum) hala_free(accum);
    if (base_window) hala_free(base_window);
    if (source && source != signal->data) hala_array_decref(source);
    return record;
}

HALA_EXPORT hala_leakage_diag_t hala_leakage_diagnose(
    const hala_window_config_t* window,
    int64_t                     nfft,
    double                      sample_rate)
{
    hala_leakage_diag_t diag;
    hala_window_config_t resolved;
    s_window_leakage_profile_t profile;

    std::memset(&diag, 0, sizeof(diag));
    if (nfft <= 0 || sample_rate <= 0.0) return diag;

    resolved = s_resolve_window_config(window, (window && window->length > 0) ? window->length : nfft);
    profile = s_window_leakage_profile(&resolved);

    diag.mainlobe_width_bins = profile.mainlobe_width_bins;
    diag.mainlobe_width_hz = profile.mainlobe_width_bins * (sample_rate / (double)nfft);
    diag.highest_sidelobe_db = profile.highest_sidelobe_db;
    diag.sidelobe_rolloff_db = profile.rolloff_db_per_octave;
    diag.scalloping_loss_db = resolved.scalloping_loss_db;
    diag.coherent_gain = resolved.coherent_gain;
    diag.noise_bandwidth = resolved.noise_bandwidth;
    diag.processing_gain_db = (resolved.noise_bandwidth > 0.0)
        ? 10.0 * std::log10((double)nfft / resolved.noise_bandwidth)
        : 0.0;
    diag.window_type = resolved.type;
    diag.nfft = nfft;
    diag.sample_rate = sample_rate;
    diag.passed = (diag.highest_sidelobe_db <= -30.0) &&
                  (std::fabs(diag.scalloping_loss_db) <= 3.5);

    std::snprintf(
        diag.diagnosis,
        sizeof(diag.diagnosis),
        "%s window: sidelobe %.1f dB, mainlobe %.2f bins, scalloping %.2f dB",
        s_window_type_name_local(resolved.type),
        diag.highest_sidelobe_db,
        diag.mainlobe_width_bins,
        diag.scalloping_loss_db);
    diag.diagnosis[sizeof(diag.diagnosis) - 1] = '\0';

    return diag;
}

HALA_EXPORT hala_leakage_diag_t hala_leakage_diagnose_signal(
    const hala_signal_t*        signal,
    const hala_window_config_t* window,
    int64_t                     nfft)
{
    int64_t sample_count;
    hala_leakage_diag_t diag;
    std::memset(&diag, 0, sizeof(diag));

    if (!signal) return diag;

    sample_count = s_signal_num_mono_samples(signal);
    if (sample_count <= 0 || signal->spec.sample_rate <= 0.0) return diag;

    if (nfft <= 0) nfft = s_next_pow2(sample_count);
    return hala_leakage_diagnose(window, nfft, signal->spec.sample_rate);
}

HALA_EXPORT const char* hala_leakage_summary(const hala_leakage_diag_t* diag)
{
    if (!diag) return "";
    return diag->diagnosis;
}

/* -------------------------------------------------------------------------
 * Legacy array-level APIs
 * ------------------------------------------------------------------------- */

HALA_EXPORT hala_array_t* hala_periodogram(const hala_array_t* x, double fs)
{
    if (!x || x->ndim != 1 || fs <= 0.0 || s_dtype_is_complex(x->dtype)) return NULL;

    {
        int64_t n = x->size;
        hala_array_t* win = hala_window_hanning(n);
        hala_array_t* xw;
        hala_array_t* X;
        hala_array_t* psd;
        int64_t nf;
        int64_t shape[1];
        int64_t i;
        double scale;
        double* pd;

        if (!win) return NULL;

        xw = hala_mul(x, win);
        hala_array_decref(win);
        if (!xw) return NULL;

        X = hala_rfft(xw);
        hala_array_decref(xw);
        if (!X) return NULL;

        nf = X->size;
        shape[0] = nf;
        psd = hala_array_empty(1, shape, HALA_F64);
        if (!psd) {
            hala_array_decref(X);
            return NULL;
        }

        scale = 1.0 / (fs * (double)n);
        pd = (double*)psd->data;

        for (i = 0; i < nf; ++i) {
            const hala_complex128_t* c = (const hala_complex128_t*)X->data + i;
            double mag2 = c->real * c->real + c->imag * c->imag;
            pd[i] = mag2 * scale;
            if (i > 0 && i < nf - 1) pd[i] *= 2.0;
        }

        hala_array_decref(X);
        return psd;
    }
}

HALA_EXPORT hala_array_t* hala_welch(const hala_array_t* x, int64_t nperseg, double fs)
{
    if (!x || x->ndim != 1 || nperseg <= 0 || fs <= 0.0 || s_dtype_is_complex(x->dtype))
        return NULL;

    {
        int64_t n = x->size;
        int64_t noverlap;
        int64_t step;
        int64_t nseg;
        int64_t nf;
        int64_t seg;
        hala_array_t* win;
        hala_array_t* out;
        int64_t shape[1];
        double* dst;

        if (nperseg > n) nperseg = n;

        noverlap = nperseg / 2;
        step = nperseg - noverlap;
        if (step <= 0) return NULL;

        nseg = (n - nperseg) / step + 1;
        if (nseg <= 0) nseg = 1;

        nf = nperseg / 2 + 1;
        shape[0] = nf;
        out = hala_array_zeros(1, shape, HALA_F64);
        if (!out) return NULL;

        dst = (double*)out->data;
        win = hala_window_hanning(nperseg);
        if (!win) {
            hala_array_decref(out);
            return NULL;
        }

        for (seg = 0; seg < nseg; ++seg) {
            int64_t start = seg * step;
            hala_array_t* chunk = hala_array_slice((hala_array_t*)x, 0, start, start + nperseg, 1);
            hala_array_t* xw;
            hala_array_t* X;
            int64_t i;
            double scale = 1.0 / (fs * (double)nperseg);

            if (!chunk) continue;

            xw = hala_mul(chunk, win);
            hala_array_decref(chunk);
            if (!xw) continue;

            X = hala_rfft(xw);
            hala_array_decref(xw);
            if (!X) continue;

            for (i = 0; i < nf && i < X->size; ++i) {
                const hala_complex128_t* c = (const hala_complex128_t*)X->data + i;
                double mag2 = c->real * c->real + c->imag * c->imag;
                dst[i] += mag2 * scale;
            }

            hala_array_decref(X);
        }

        hala_array_decref(win);

        for (seg = 0; seg < nf; ++seg) {
            dst[seg] /= (double)nseg;
            if (seg > 0 && seg < nf - 1) dst[seg] *= 2.0;
        }

        return out;
    }
}

#include "spectral_signal_bridge.inc"

} /* extern "C" */
