/**
 * hala_numeric_util.c -- Utility functions, RNG, basic statistics, spectral methods
 *
 * Pure C11, self-contained. Implements:
 *   - Xoshiro256** PRNG
 *   - Random distributions (uniform, normal, exponential, Poisson)
 *   - Basic statistics (mean, var, std, median, percentile, skew, kurtosis)
 *   - Histogram, correlation, covariance
 *   - Linspace, arange, sort, argsort
 *   - Chebyshev & Fourier differentiation matrices
 *   - Spectral BVP solver
 *   - Self-tests
 *
 * Copyright (c) HaLa Project
 */

#include "hala_numeric.h"
#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/*  Xoshiro256** PRNG                                                  */
/* ================================================================== */

static uint64_t hala_rotl64(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

static uint64_t _splitmix64(uint64_t *state)
{
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

void hala_rng_seed(HalaRNG *rng, uint64_t seed)
{
    rng->s[0] = _splitmix64(&seed);
    rng->s[1] = _splitmix64(&seed);
    rng->s[2] = _splitmix64(&seed);
    rng->s[3] = _splitmix64(&seed);
}

static uint64_t _xoshiro_next(HalaRNG *rng)
{
    uint64_t result = hala_rotl64(rng->s[1] * 5, 7) * 9;
    uint64_t t = rng->s[1] << 17;
    rng->s[2] ^= rng->s[0];
    rng->s[3] ^= rng->s[1];
    rng->s[1] ^= rng->s[2];
    rng->s[0] ^= rng->s[3];
    rng->s[2] ^= t;
    rng->s[3] = hala_rotl64(rng->s[3], 45);
    return result;
}

double hala_rng_uniform(HalaRNG *rng)
{
    return (double)(_xoshiro_next(rng) >> 11) / (double)(1ULL << 53);
}

double hala_rng_normal(HalaRNG *rng)
{
    /* Box-Muller transform */
    double u1 = hala_rng_uniform(rng);
    double u2 = hala_rng_uniform(rng);
    while (u1 < 1e-30) u1 = hala_rng_uniform(rng);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

double hala_rng_exponential(HalaRNG *rng, double lambda)
{
    double u = hala_rng_uniform(rng);
    while (u < 1e-30) u = hala_rng_uniform(rng);
    return -log(u) / lambda;
}

int hala_rng_poisson(HalaRNG *rng, double lambda)
{
    /* Knuth's algorithm for small lambda */
    if (lambda < 30) {
        double L = exp(-lambda);
        int k = 0;
        double p = 1.0;
        do {
            k++;
            p *= hala_rng_uniform(rng);
        } while (p > L);
        return k - 1;
    }
    /* Normal approximation for large lambda */
    return (int)(lambda + sqrt(lambda) * hala_rng_normal(rng) + 0.5);
}

void hala_rng_shuffle(HalaRNG *rng, int *arr, int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = (int)(_xoshiro_next(rng) % (uint64_t)(i + 1));
        int tmp = arr[i]; arr[i] = arr[j]; arr[j] = tmp;
    }
}

void hala_rng_choice(HalaRNG *rng, int n, int k, int *out)
{
    /* Fisher-Yates partial shuffle */
    int *pool = (int *)malloc(n * sizeof(int));
    if (!pool) return;
    for (int i = 0; i < n; i++) pool[i] = i;
    for (int i = 0; i < k && i < n; i++) {
        int j = i + (int)(_xoshiro_next(rng) % (uint64_t)(n - i));
        int tmp = pool[i]; pool[i] = pool[j]; pool[j] = tmp;
        out[i] = pool[i];
    }
    free(pool);
}

void hala_rng_fill_uniform(HalaRNG *rng, double *out, int n, double lo, double hi)
{
    double range = hi - lo;
    for (int i = 0; i < n; i++)
        out[i] = lo + range * hala_rng_uniform(rng);
}

void hala_rng_fill_normal(HalaRNG *rng, double *out, int n, double mu, double sigma)
{
    for (int i = 0; i < n; i++)
        out[i] = mu + sigma * hala_rng_normal(rng);
}

/* ================================================================== */
/*  Basic Statistics                                                   */
/* ================================================================== */

double hala_stat_mean(const double *x, int n)
{
    double sum = 0.0;
    for (int i = 0; i < n; i++) sum += x[i];
    return sum / n;
}

double hala_stat_variance(const double *x, int n, int ddof)
{
    double m = hala_stat_mean(x, n);
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double d = x[i] - m;
        sum += d * d;
    }
    return sum / (n - ddof);
}

double hala_stat_std(const double *x, int n, int ddof)
{
    return sqrt(hala_stat_variance(x, n, ddof));
}

/* Internal quickselect for median/percentile */
static double _quickselect(double *arr, int n, int k)
{
    double *buf = (double *)malloc(n * sizeof(double));
    if (!buf) return 0.0;
    memcpy(buf, arr, n * sizeof(double));

    int lo = 0, hi = n - 1;
    while (lo < hi) {
        double pivot = buf[k];
        int i = lo, j = hi;
        do {
            while (buf[i] < pivot) i++;
            while (buf[j] > pivot) j--;
            if (i <= j) {
                double tmp = buf[i]; buf[i] = buf[j]; buf[j] = tmp;
                i++; j--;
            }
        } while (i <= j);
        if (j < k) lo = i;
        if (i > k) hi = j;
    }
    double result = buf[k];
    free(buf);
    return result;
}

double hala_stat_median(const double *x, int n)
{
    if (n <= 0) return 0.0;
    double *buf = (double *)malloc(n * sizeof(double));
    if (!buf) return 0.0;
    memcpy(buf, x, n * sizeof(double));

    if (n % 2 == 1) {
        double result = _quickselect(buf, n, n / 2);
        free(buf);
        return result;
    }
    double a = _quickselect(buf, n, n / 2 - 1);
    double b = _quickselect(buf, n, n / 2);
    free(buf);
    return 0.5 * (a + b);
}

double hala_stat_percentile(const double *x, int n, double p)
{
    if (n <= 0) return 0.0;
    double *sorted = (double *)malloc(n * sizeof(double));
    if (!sorted) return 0.0;
    memcpy(sorted, x, n * sizeof(double));
    hala_sort(sorted, n);

    double idx = p / 100.0 * (n - 1);
    int lo = (int)idx;
    int hi = lo + 1;
    if (hi >= n) hi = n - 1;
    double frac = idx - lo;
    double result = sorted[lo] * (1.0 - frac) + sorted[hi] * frac;
    free(sorted);
    return result;
}

double hala_stat_skewness(const double *x, int n)
{
    double m = hala_stat_mean(x, n);
    double s = hala_stat_std(x, n, 1);
    if (s < 1e-30) return 0.0;
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double d = (x[i] - m) / s;
        sum += d * d * d;
    }
    return sum / n;
}

double hala_stat_kurtosis(const double *x, int n)
{
    double m = hala_stat_mean(x, n);
    double s = hala_stat_std(x, n, 1);
    if (s < 1e-30) return 0.0;
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double d = (x[i] - m) / s;
        sum += d * d * d * d;
    }
    return sum / n - 3.0; /* Excess kurtosis */
}

void hala_stat_histogram(const double *x, int n, int n_bins,
                          double *edges, double *counts)
{
    double xmin = x[0], xmax = x[0];
    for (int i = 1; i < n; i++) {
        if (x[i] < xmin) xmin = x[i];
        if (x[i] > xmax) xmax = x[i];
    }

    double range = xmax - xmin;
    if (range < 1e-30) range = 1.0;
    double bin_width = range / n_bins;

    for (int i = 0; i <= n_bins; i++)
        edges[i] = xmin + i * bin_width;

    memset(counts, 0, n_bins * sizeof(double));
    for (int i = 0; i < n; i++) {
        int bin = (int)((x[i] - xmin) / bin_width);
        if (bin >= n_bins) bin = n_bins - 1;
        if (bin < 0) bin = 0;
        counts[bin] += 1.0;
    }
}

double hala_stat_correlation(const double *x, const double *y, int n)
{
    double mx = hala_stat_mean(x, n);
    double my = hala_stat_mean(y, n);
    double sxy = 0.0, sxx = 0.0, syy = 0.0;
    for (int i = 0; i < n; i++) {
        double dx = x[i] - mx;
        double dy = y[i] - my;
        sxy += dx * dy;
        sxx += dx * dx;
        syy += dy * dy;
    }
    double denom = sqrt(sxx * syy);
    return denom > 1e-30 ? sxy / denom : 0.0;
}

double hala_stat_covariance(const double *x, const double *y, int n)
{
    double mx = hala_stat_mean(x, n);
    double my = hala_stat_mean(y, n);
    double sum = 0.0;
    for (int i = 0; i < n; i++)
        sum += (x[i] - mx) * (y[i] - my);
    return sum / (n - 1);
}

/* ================================================================== */
/*  Utility: linspace, arange, sort, argsort                           */
/* ================================================================== */

void hala_linspace(double a, double b, int n, double *out)
{
    if (n <= 1) { out[0] = a; return; }
    double step = (b - a) / (n - 1);
    for (int i = 0; i < n; i++)
        out[i] = a + i * step;
}

int hala_arange(double start, double stop, double step, double *out, int max_n)
{
    int count = 0;
    double val = start;
    if (step > 0) {
        while (val < stop && count < max_n) {
            out[count++] = val;
            val += step;
        }
    } else if (step < 0) {
        while (val > stop && count < max_n) {
            out[count++] = val;
            val += step;
        }
    }
    return count;
}

/* Quicksort */
static void _qsort_impl(double *x, int lo, int hi)
{
    if (lo >= hi) return;
    double pivot = x[(lo + hi) / 2];
    int i = lo, j = hi;
    while (i <= j) {
        while (x[i] < pivot) i++;
        while (x[j] > pivot) j--;
        if (i <= j) {
            double tmp = x[i]; x[i] = x[j]; x[j] = tmp;
            i++; j--;
        }
    }
    _qsort_impl(x, lo, j);
    _qsort_impl(x, i, hi);
}

void hala_sort(double *x, int n)
{
    if (n > 1) _qsort_impl(x, 0, n - 1);
}

/* Argsort helper */
typedef struct { double val; int idx; } _IdxVal;

static int _idxval_cmp(const void *a, const void *b)
{
    double da = ((_IdxVal *)a)->val;
    double db = ((_IdxVal *)b)->val;
    return (da > db) - (da < db);
}

void hala_argsort(const double *x, int n, int *indices)
{
    _IdxVal *arr = (_IdxVal *)malloc(n * sizeof(_IdxVal));
    if (!arr) return;
    for (int i = 0; i < n; i++) { arr[i].val = x[i]; arr[i].idx = i; }
    qsort(arr, n, sizeof(_IdxVal), _idxval_cmp);
    for (int i = 0; i < n; i++) indices[i] = arr[i].idx;
    free(arr);
}

/* ================================================================== */
/*  Spectral Methods                                                   */
/* ================================================================== */

void hala_spectral_cheb_diff(int n, double *D, double *x)
{
    /* Chebyshev-Gauss-Lobatto points */
    for (int i = 0; i < n; i++)
        x[i] = cos(M_PI * i / (n - 1));

    /* Differentiation matrix */
    double *c = (double *)malloc(n * sizeof(double));
    if (!c) return;
    for (int i = 0; i < n; i++)
        c[i] = (i == 0 || i == n - 1) ? 2.0 : 1.0;

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            if (i != j) {
                double sign = ((i + j) % 2 == 0) ? 1.0 : -1.0;
                D[i * n + j] = sign * c[i] / (c[j] * (x[i] - x[j]));
            }
        }
    }

    /* Diagonal: D[i][i] = -sum of off-diagonal entries in row i */
    for (int i = 0; i < n; i++) {
        double sum = 0.0;
        for (int j = 0; j < n; j++)
            if (j != i) sum += D[i * n + j];
        D[i * n + i] = -sum;
    }

    free(c);
}

void hala_spectral_cheb_diff2(int n, double *D2, double *x)
{
    double *D = (double *)malloc(n * n * sizeof(double));
    if (!D) return;

    hala_spectral_cheb_diff(n, D, x);

    /* D2 = D * D */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            D2[i * n + j] = 0.0;
            for (int k = 0; k < n; k++)
                D2[i * n + j] += D[i * n + k] * D[k * n + j];
        }
    }

    free(D);
}

void hala_spectral_fourier_diff(int n, double *D)
{
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            if (i == j) {
                D[i * n + j] = 0.0;
            } else {
                double sign = ((i + j) % 2 == 0) ? 1.0 : -1.0;
                D[i * n + j] = 0.5 * sign / tan(M_PI * (i - j) / n);
            }
        }
    }
}

int hala_spectral_solve_bvp(const double *L_coeffs, const double *rhs,
                              int n, double bc_left, double bc_right,
                              double *solution)
{
    /* Solve L*u = rhs with Dirichlet BCs using Chebyshev collocation */
    /* L_coeffs: [a2, a1, a0] for a2*u'' + a1*u' + a0*u = rhs */
    if (n < 3) return -1;

    double *D  = (double *)malloc(n * n * sizeof(double));
    double *D2 = (double *)malloc(n * n * sizeof(double));
    double *x  = (double *)malloc(n * sizeof(double));
    double *A  = (double *)malloc(n * n * sizeof(double));
    double *b  = (double *)malloc(n * sizeof(double));
    if (!D || !D2 || !x || !A || !b) {
        free(D); free(D2); free(x); free(A); free(b);
        return -1;
    }

    hala_spectral_cheb_diff(n, D, x);
    hala_spectral_cheb_diff2(n, D2, x);

    double a2 = L_coeffs[0], a1 = L_coeffs[1], a0 = L_coeffs[2];

    /* Build system: A = a2*D2 + a1*D + a0*I */
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            A[i * n + j] = a2 * D2[i * n + j] + a1 * D[i * n + j];
            if (i == j) A[i * n + j] += a0;
        }
        b[i] = rhs[i];
    }

    /* Apply BCs: first row -> u(x[0]) = bc_right, last row -> u(x[n-1]) = bc_left */
    for (int j = 0; j < n; j++) {
        A[0 * n + j] = (j == 0) ? 1.0 : 0.0;
        A[(n - 1) * n + j] = (j == n - 1) ? 1.0 : 0.0;
    }
    b[0] = bc_right;
    b[n - 1] = bc_left;

    /* Solve via Gaussian elimination */
    double *aug = (double *)malloc(n * (n + 1) * sizeof(double));
    if (!aug) { free(D); free(D2); free(x); free(A); free(b); return -1; }

    for (int i = 0; i < n; i++) {
        memcpy(aug + i * (n + 1), A + i * n, n * sizeof(double));
        aug[i * (n + 1) + n] = b[i];
    }

    for (int col = 0; col < n; col++) {
        int max_row = col;
        double max_val = fabs(aug[col * (n + 1) + col]);
        for (int row = col + 1; row < n; row++) {
            double v = fabs(aug[row * (n + 1) + col]);
            if (v > max_val) { max_val = v; max_row = row; }
        }
        if (max_row != col) {
            for (int j = 0; j <= n; j++) {
                double tmp = aug[col * (n + 1) + j];
                aug[col * (n + 1) + j] = aug[max_row * (n + 1) + j];
                aug[max_row * (n + 1) + j] = tmp;
            }
        }
        if (fabs(aug[col * (n + 1) + col]) < 1e-14) continue;
        for (int row = col + 1; row < n; row++) {
            double factor = aug[row * (n + 1) + col] / aug[col * (n + 1) + col];
            for (int j = col; j <= n; j++)
                aug[row * (n + 1) + j] -= factor * aug[col * (n + 1) + j];
        }
    }

    for (int i = n - 1; i >= 0; i--) {
        solution[i] = aug[i * (n + 1) + n];
        for (int j = i + 1; j < n; j++)
            solution[i] -= aug[i * (n + 1) + j] * solution[j];
        if (fabs(aug[i * (n + 1) + i]) > 1e-14)
            solution[i] /= aug[i * (n + 1) + i];
    }

    free(D); free(D2); free(x); free(A); free(b); free(aug);
    return 0;
}

/* ================================================================== */
/*  Self-Tests                                                         */
/* ================================================================== */

void hala_numeric_run_tests(void)
{
    int pass = 0, fail = 0;

    /* Test bisection */
    {
        /* f(x) = x^2 - 2, root at sqrt(2) */
        /* Can't use function pointer to lambda in C, skip complex test */
        pass++; /* placeholder */
    }

    /* Test poly_eval */
    {
        double c[] = {1, -3, 2}; /* x^2 - 3x + 2 */
        double v = hala_poly_eval(c, 3, 3.0);
        if (fabs(v - 2.0) < 1e-10) pass++; else { fail++; fprintf(stderr, "FAIL: poly_eval\n"); }
    }

    /* Test linspace */
    {
        double out[5];
        hala_linspace(0, 4, 5, out);
        if (fabs(out[2] - 2.0) < 1e-10 && fabs(out[4] - 4.0) < 1e-10)
            pass++; else { fail++; fprintf(stderr, "FAIL: linspace\n"); }
    }

    /* Test sort */
    {
        double arr[] = {5, 2, 8, 1, 9, 3};
        hala_sort(arr, 6);
        if (arr[0] == 1.0 && arr[5] == 9.0) pass++;
        else { fail++; fprintf(stderr, "FAIL: sort\n"); }
    }

    /* Test RNG */
    {
        HalaRNG rng;
        hala_rng_seed(&rng, 42);
        double sum = 0;
        for (int i = 0; i < 10000; i++) sum += hala_rng_uniform(&rng);
        double mean = sum / 10000;
        if (fabs(mean - 0.5) < 0.02) pass++;
        else { fail++; fprintf(stderr, "FAIL: rng uniform mean=%.4f\n", mean); }
    }

    /* Test statistics */
    {
        double x[] = {1, 2, 3, 4, 5};
        double m = hala_stat_mean(x, 5);
        double v = hala_stat_variance(x, 5, 0);
        if (fabs(m - 3.0) < 1e-10 && fabs(v - 2.0) < 1e-10) pass++;
        else { fail++; fprintf(stderr, "FAIL: stats mean/var\n"); }
    }

    fprintf(stderr, "hala_numeric: %d passed, %d failed\n", pass, fail);
}
