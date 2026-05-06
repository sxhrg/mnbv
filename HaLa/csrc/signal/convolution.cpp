/**
 * convolution.cpp - 1D convolution and filtering
 */
#define HALA_BUILDING
#include "hala_signal.h"
#include "hala_cpp_allocator.h"
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>

extern "C" {

using hala_double_vector = std::vector<double, hala_cpp_allocator<double>>;

void hala_iir_filter_free(hala_iir_filter_t* f) {
    if (!f) return;
    if (f->b) { hala_array_decref(f->b); f->b = NULL; }
    if (f->a) { hala_array_decref(f->a); f->a = NULL; }
}

hala_array_t* hala_convolve(const hala_array_t* a, const hala_array_t* b, const char* mode) {
    if (!a || !b || a->ndim != 1 || b->ndim != 1) return NULL;

    int64_t na = a->size, nb = b->size;
    int64_t nfull = na + nb - 1;

    /* Full convolution */
    hala_double_vector result((size_t)nfull, 0.0);
    for (int64_t i = 0; i < na; i++) {
        double ai = hala_array_get_f64(a, i);
        for (int64_t j = 0; j < nb; j++) {
            result[i + j] += ai * hala_array_get_f64(b, j);
        }
    }

    int64_t out_len = nfull;
    int64_t offset = 0;

    if (mode && strcmp(mode, "same") == 0) {
        out_len = na;
        offset = (nb - 1) / 2;
    } else if (mode && strcmp(mode, "valid") == 0) {
        out_len = std::max(na, nb) - std::min(na, nb) + 1;
        offset = std::min(na, nb) - 1;
    }

    int64_t shape[] = { out_len };
    return hala_array_from_data(result.data() + offset, 1, shape, HALA_F64);
}

hala_array_t* hala_lfilter(const hala_array_t* b, const hala_array_t* a, const hala_array_t* x) {
    if (!b || !a || !x || x->ndim != 1) return NULL;

    int64_t nb = b->size, na = a->size, nx = x->size;
    int64_t shape[] = { nx };
    hala_array_t* y = hala_array_zeros(1, shape, HALA_F64);
    if (!y) return NULL;

    double* yd = (double*)y->data;

    /* Normalize by a[0] */
    double a0 = hala_array_get_f64(a, 0);
    if (fabs(a0) < 1e-30) { hala_array_decref(y); return NULL; }

    hala_double_vector bn((size_t)nb);
    hala_double_vector an((size_t)na);
    for (int64_t i = 0; i < nb; i++) bn[i] = hala_array_get_f64(b, i) / a0;
    for (int64_t i = 0; i < na; i++) an[i] = hala_array_get_f64(a, i) / a0;

    /* Direct Form II transposed */
    hala_double_vector zi((size_t)std::max(na, nb), 0.0);

    for (int64_t n = 0; n < nx; n++) {
        double xn = hala_array_get_f64(x, n);
        yd[n] = bn[0] * xn + zi[0];
        for (int64_t i = 1; i < (int64_t)zi.size(); i++) {
            zi[i-1] = zi[i];
            if (i < nb) zi[i-1] += bn[i] * xn;
            if (i < na) zi[i-1] -= an[i] * yd[n];
        }
        zi[zi.size()-1] = 0.0;
        if (nb > 1 && nb <= (int64_t)zi.size()) zi[nb-2] += (nb > 1 ? 0 : 0); /* handled above */
    }

    return y;
}

hala_array_t* hala_filtfilt(const hala_array_t* b, const hala_array_t* a, const hala_array_t* x) {
    if (!b || !a || !x) return NULL;

    /* Forward filter */
    hala_array_t* y1 = hala_lfilter(b, a, x);
    if (!y1) return NULL;

    /* Reverse */
    int64_t n = y1->size;
    double* d = (double*)y1->data;
    for (int64_t i = 0; i < n / 2; i++) {
        double tmp = d[i]; d[i] = d[n-1-i]; d[n-1-i] = tmp;
    }

    /* Backward filter */
    hala_array_t* y2 = hala_lfilter(b, a, y1);
    hala_array_decref(y1);
    if (!y2) return NULL;

    /* Reverse again */
    d = (double*)y2->data;
    for (int64_t i = 0; i < n / 2; i++) {
        double tmp = d[i]; d[i] = d[n-1-i]; d[n-1-i] = tmp;
    }

    return y2;
}

} /* extern "C" */
