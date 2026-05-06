/**
 * fft_nd.cpp - Multi-dimensional FFT
 *
 * hala_fft2:   2D FFT via row-column decomposition
 * hala_ifft2:  2D inverse FFT
 * hala_fftn:   N-D FFT along specified axes
 * hala_rfftfreq: frequency bins for real FFT output
 */
#define HALA_BUILDING
#include "hala_fft.h"

#include <cmath>
#include <cstring>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Internal FFT routines */
extern "C" void hala_fft_ct_inplace(hala_complex128_t* buf, int64_t n, bool inverse);
extern "C" void hala_fft_bluestein_inplace(hala_complex128_t* buf, int64_t n, bool inverse);

/* ── Helpers ───────────────────────────────────────────────────── */

static bool is_power_of_2(int64_t n) {
    return n > 0 && (n & (n - 1)) == 0;
}

/** Run forward or inverse FFT in-place, dispatching to CT or Bluestein */
static void fft_inplace(hala_complex128_t* buf, int64_t n, bool inverse) {
    if (n <= 1) return;
    if (is_power_of_2(n)) {
        hala_fft_ct_inplace(buf, n, inverse);
    } else {
        hala_fft_bluestein_inplace(buf, n, inverse);
    }
}

/**
 * Convert any input array to a contiguous C128 array.
 * Returns a new array (caller must decref) or nullptr on failure.
 */
static hala_array_t* ensure_complex128(const hala_array_t* x) {
    if (x->dtype == HALA_C128 && hala_array_is_contiguous(x)) {
        hala_array_t* copy = hala_array_copy(x);
        return copy;
    }

    /* Allocate output with same shape */
    hala_array_t* out = hala_array_empty(x->ndim, x->shape, HALA_C128);
    if (!out) return nullptr;

    hala_complex128_t* dst = (hala_complex128_t*)out->data;
    int64_t total = x->size;

    if (x->dtype == HALA_C128) {
        /* Non-contiguous C128: copy element by element via flat index */
        hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
        if (!cx) { hala_array_decref(out); return nullptr; }
        memcpy(dst, cx->data, (size_t)total * sizeof(hala_complex128_t));
        if (cx != x) hala_array_decref(cx);
    } else if (x->dtype == HALA_C64) {
        hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
        if (!cx) { hala_array_decref(out); return nullptr; }
        const hala_complex64_t* src = (const hala_complex64_t*)cx->data;
        for (int64_t i = 0; i < total; i++) {
            dst[i].real = (double)src[i].real;
            dst[i].imag = (double)src[i].imag;
        }
        if (cx != x) hala_array_decref(cx);
    } else if (x->dtype == HALA_F64) {
        hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
        if (!cx) { hala_array_decref(out); return nullptr; }
        const double* src = (const double*)cx->data;
        for (int64_t i = 0; i < total; i++) {
            dst[i].real = src[i];
            dst[i].imag = 0.0;
        }
        if (cx != x) hala_array_decref(cx);
    } else if (x->dtype == HALA_F32) {
        hala_array_t* cx = hala_array_contiguous(const_cast<hala_array_t*>(x));
        if (!cx) { hala_array_decref(out); return nullptr; }
        const float* src = (const float*)cx->data;
        for (int64_t i = 0; i < total; i++) {
            dst[i].real = (double)src[i];
            dst[i].imag = 0.0;
        }
        if (cx != x) hala_array_decref(cx);
    } else {
        /* Generic fallback */
        for (int64_t i = 0; i < total; i++) {
            dst[i].real = hala_array_get_f64(x, i);
            dst[i].imag = 0.0;
        }
    }

    return out;
}

/**
 * Apply 1D FFT along a given axis of a C128 array (in-place on data buffer).
 *
 * For a C-contiguous array with shape [d0, d1, ..., d_{ndim-1}]:
 *   - The axis length is shape[axis].
 *   - We iterate over all "fibers" along that axis.
 *
 * A fiber is a 1D slice obtained by fixing all indices except the axis index.
 * For C-contiguous layout, stride along axis = product of shape[axis+1..ndim-1].
 */
static bool fft_along_axis(hala_complex128_t* data, int32_t ndim,
                           const int64_t* shape, int32_t axis, bool inverse) {
    int64_t n = shape[axis]; /* Length along the FFT axis */
    if (n <= 1) return true;

    /* Compute stride (in elements) along the target axis */
    int64_t axis_stride = 1;
    for (int32_t d = axis + 1; d < ndim; d++) {
        axis_stride *= shape[d];
    }

    /* Number of independent fibers */
    int64_t total = 1;
    for (int32_t d = 0; d < ndim; d++) total *= shape[d];
    int64_t n_fibers = total / n;

    /* Outer stride: product of shape[0..axis-1] is not needed directly.
     * We iterate over all fibers by computing a "base offset" for each. */

    /* Temporary buffer for one fiber */
    hala_complex128_t* tmp = (hala_complex128_t*)hala_alloc(
        (size_t)n * sizeof(hala_complex128_t));
    if (!tmp) return false;

    /*
     * Iterate over fibers. A fiber's starting offset can be computed from
     * a linear fiber index by decomposing it into multi-index coordinates
     * with the axis dimension removed.
     *
     * Simpler approach for C-contiguous: think of the array as
     *   [outer_dims...] x [n] x [inner_dims...]
     * where inner_size = axis_stride, outer_size = n_fibers / inner_size.
     */
    int64_t inner_size = axis_stride;
    int64_t outer_size = n_fibers / inner_size;

    for (int64_t outer = 0; outer < outer_size; outer++) {
        for (int64_t inner = 0; inner < inner_size; inner++) {
            /* Base offset of this fiber's first element */
            int64_t base = outer * (n * inner_size) + inner;

            /* Gather fiber into contiguous tmp */
            for (int64_t k = 0; k < n; k++) {
                tmp[k] = data[base + k * axis_stride];
            }

            /* In-place FFT on the fiber */
            fft_inplace(tmp, n, inverse);

            /* Scatter back */
            for (int64_t k = 0; k < n; k++) {
                data[base + k * axis_stride] = tmp[k];
            }
        }
    }

    hala_free(tmp);
    return true;
}

/* ── Public API ────────────────────────────────────────────────── */

extern "C" {

HALA_EXPORT hala_array_t* hala_fft2(const hala_array_t* x) {
    if (!x || x->ndim < 2) return nullptr;

    /* Convert to contiguous C128 */
    hala_array_t* work = ensure_complex128(x);
    if (!work) return nullptr;

    hala_complex128_t* data = (hala_complex128_t*)work->data;

    /* Row-column decomposition: FFT along last axis (columns), then second-to-last (rows) */
    int32_t axis_row = work->ndim - 2;
    int32_t axis_col = work->ndim - 1;

    /* FFT along columns (last axis) - each row is a 1D FFT */
    if (!fft_along_axis(data, work->ndim, work->shape, axis_col, false)) {
        hala_array_decref(work);
        return nullptr;
    }

    /* FFT along rows (second-to-last axis) */
    if (!fft_along_axis(data, work->ndim, work->shape, axis_row, false)) {
        hala_array_decref(work);
        return nullptr;
    }

    return work;
}

HALA_EXPORT hala_array_t* hala_ifft2(const hala_array_t* x) {
    if (!x || x->ndim < 2) return nullptr;

    hala_array_t* work = ensure_complex128(x);
    if (!work) return nullptr;

    hala_complex128_t* data = (hala_complex128_t*)work->data;

    int32_t axis_row = work->ndim - 2;
    int32_t axis_col = work->ndim - 1;

    /* Inverse FFT along both axes */
    if (!fft_along_axis(data, work->ndim, work->shape, axis_col, true)) {
        hala_array_decref(work);
        return nullptr;
    }
    if (!fft_along_axis(data, work->ndim, work->shape, axis_row, true)) {
        hala_array_decref(work);
        return nullptr;
    }

    /* Divide by N = rows * cols */
    int64_t rows = work->shape[axis_row];
    int64_t cols = work->shape[axis_col];
    double inv_n = 1.0 / (double)(rows * cols);
    int64_t total = work->size;

    for (int64_t i = 0; i < total; i++) {
        data[i].real *= inv_n;
        data[i].imag *= inv_n;
    }

    return work;
}

HALA_EXPORT hala_array_t* hala_fftn(const hala_array_t* x, const int32_t* axes, int32_t n_axes) {
    if (!x || x->ndim < 1) return nullptr;

    hala_array_t* work = ensure_complex128(x);
    if (!work) return nullptr;

    hala_complex128_t* data = (hala_complex128_t*)work->data;

    /* If axes is NULL, transform along all axes */
    int32_t local_axes[HALA_MAX_NDIM];
    if (!axes || n_axes <= 0) {
        n_axes = work->ndim;
        for (int32_t i = 0; i < n_axes; i++) {
            local_axes[i] = i;
        }
        axes = local_axes;
    }

    /* Apply 1D FFT along each specified axis in order */
    for (int32_t a = 0; a < n_axes; a++) {
        int32_t axis = axes[a];

        /* Normalize negative axis */
        if (axis < 0) axis += work->ndim;
        if (axis < 0 || axis >= work->ndim) {
            hala_array_decref(work);
            return nullptr;
        }

        if (!fft_along_axis(data, work->ndim, work->shape, axis, false)) {
            hala_array_decref(work);
            return nullptr;
        }
    }

    return work;
}

HALA_EXPORT hala_array_t* hala_rfftfreq(int64_t n, double d) {
    if (n <= 0 || d == 0.0) return nullptr;

    int64_t n_out = n / 2 + 1;
    int64_t shape[] = { n_out };
    hala_array_t* out = hala_array_empty(1, shape, HALA_F64);
    if (!out) return nullptr;

    double* data = (double*)out->data;
    double factor = 1.0 / ((double)n * d);

    /*
     * rfftfreq layout: [0, 1, 2, ..., n/2] / (n*d)
     * Only non-negative frequencies, matching the rfft output length.
     */
    for (int64_t i = 0; i < n_out; i++) {
        data[i] = (double)i * factor;
    }

    return out;
}

} /* extern "C" */
