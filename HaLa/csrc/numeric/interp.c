/**
 * interp.c - Interpolation and approximation theory
 * Topic 07. Pure C11, no external dependencies.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_interp.h"
#include "../include/hala_memory.h"
#include <string.h>
#include <stdint.h>
#include <stdlib.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}
static double s_sqrt(double x) {
    if (x <= 0.0) return 0.0;
    uint64_t bits; memcpy(&bits, &x, 8);
    bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
    double g; memcpy(&g, &bits, 8);
    for (int i = 0; i < 6; i++) g = 0.5 * (g + x / g);
    return g;
}
static double s_cos(double x) {
    double pi2 = 6.28318530717958648;
    double y = x - ((int)(x / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double t = 1.0, s = 1.0, y2 = y * y;
    for (int i = 1; i <= 20; i++) { t *= -y2 / ((2*i-1)*(2*i)); s += t; }
    return s;
}

/* ═══════════════════════════════════════════════════════════════════
 * Node generation
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_nodes_uniform(double a, double b, int32_t n, double* out) {
    if (!out || n < 1) return HALA_ERR_NULL_PTR;
    if (n == 1) { out[0] = 0.5 * (a + b); return HALA_OK; }
    for (int32_t i = 0; i < n; i++)
        out[i] = a + (b - a) * i / (n - 1);
    return HALA_OK;
}

hala_status_t hala_ip_nodes_chebyshev(double a, double b, int32_t n, double* out) {
    if (!out || n < 1) return HALA_ERR_NULL_PTR;
    double pi = 3.14159265358979323846;
    for (int32_t i = 0; i < n; i++) {
        double theta = pi * (2 * i + 1) / (2.0 * n);
        out[i] = 0.5 * (a + b) + 0.5 * (b - a) * s_cos(theta);
    }
    return HALA_OK;
}

hala_status_t hala_ip_nodes_chebyshev2(double a, double b, int32_t n, double* out) {
    if (!out || n < 1) return HALA_ERR_NULL_PTR;
    double pi = 3.14159265358979323846;
    for (int32_t i = 0; i < n; i++) {
        double theta = pi * i / (n - 1 > 0 ? n - 1 : 1);
        out[i] = 0.5 * (a + b) + 0.5 * (b - a) * s_cos(theta);
    }
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Pointwise interpolation
 * ═══════════════════════════════════════════════════════════════════ */

double hala_ip_lagrange(const double* x, const double* y, int32_t n, double t) {
    double result = 0.0;
    for (int32_t i = 0; i < n; i++) {
        double li = 1.0;
        for (int32_t j = 0; j < n; j++)
            if (i != j) li *= (t - x[j]) / (x[i] - x[j]);
        result += y[i] * li;
    }
    return result;
}

double hala_ip_newton_dd(const double* x, const double* y, int32_t n, double t) {
    /* Build divided differences in-place (temporary copy) */
    double dd[128]; /* max 128 points */
    int32_t m = n < 128 ? n : 128;
    for (int32_t i = 0; i < m; i++) dd[i] = y[i];
    for (int32_t j = 1; j < m; j++)
        for (int32_t i = m - 1; i >= j; i--)
            dd[i] = (dd[i] - dd[i-1]) / (x[i] - x[i-j]);
    /* Horner evaluation */
    double result = dd[m-1];
    for (int32_t i = m - 2; i >= 0; i--)
        result = result * (t - x[i]) + dd[i];
    return result;
}

hala_status_t hala_ip_barycentric_weights(const double* x, int32_t n, double* w) {
    if (!x || !w || n < 1) return HALA_ERR_NULL_PTR;
    for (int32_t i = 0; i < n; i++) {
        w[i] = 1.0;
        for (int32_t j = 0; j < n; j++)
            if (i != j) w[i] *= (x[i] - x[j]);
        w[i] = 1.0 / w[i];
    }
    return HALA_OK;
}

double hala_ip_barycentric(const double* x, const double* y, const double* w,
                            int32_t n, double t) {
    double num = 0.0, den = 0.0;
    for (int32_t i = 0; i < n; i++) {
        double d = t - x[i];
        if (s_fabs(d) < 1e-300) return y[i]; /* exact node */
        double q = w[i] / d;
        num += q * y[i];
        den += q;
    }
    return num / den;
}

double hala_ip_neville(const double* x, const double* y, int32_t n, double t) {
    double p[128];
    int32_t m = n < 128 ? n : 128;
    for (int32_t i = 0; i < m; i++) p[i] = y[i];
    for (int32_t j = 1; j < m; j++)
        for (int32_t i = m - 1; i >= j; i--)
            p[i] = ((t - x[i-j]) * p[i] - (t - x[i]) * p[i-1]) / (x[i] - x[i-j]);
    return p[m-1];
}

/* ═══════════════════════════════════════════════════════════════════
 * PCHIP (Piecewise Cubic Hermite Interpolating Polynomial)
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_pchip_build(const double* x, const double* y, int32_t n, double* slopes) {
    if (!x || !y || !slopes || n < 2) return HALA_ERR_NULL_PTR;
    /* Compute secants */
    double h[256], delta[256];
    int32_t m = n - 1;
    if (m > 256) return HALA_ERR_INVALID_ARG;
    for (int32_t i = 0; i < m; i++) {
        h[i] = x[i+1] - x[i];
        delta[i] = (y[i+1] - y[i]) / h[i];
    }
    /* Interior slopes: weighted harmonic mean */
    slopes[0] = delta[0];
    slopes[m] = delta[m-1];
    for (int32_t i = 1; i < m; i++) {
        if (delta[i-1] * delta[i] <= 0.0) {
            slopes[i] = 0.0;
        } else {
            double w1 = 2.0 * h[i] + h[i-1];
            double w2 = h[i] + 2.0 * h[i-1];
            slopes[i] = (w1 + w2) / (w1 / delta[i-1] + w2 / delta[i]);
        }
    }
    return HALA_OK;
}

double hala_ip_pchip_eval(const double* x, const double* y,
                           const double* slopes, int32_t n, double t) {
    /* Find interval */
    int32_t i = 0;
    for (int32_t j = 0; j < n - 1; j++)
        if (t >= x[j] && t <= x[j+1]) { i = j; break; }
    if (t < x[0]) i = 0;
    if (t > x[n-1]) i = n - 2;
    double h = x[i+1] - x[i];
    double s = (t - x[i]) / h;
    /* Hermite basis */
    double h00 = (1 + 2*s) * (1-s) * (1-s);
    double h10 = s * (1-s) * (1-s);
    double h01 = s * s * (3 - 2*s);
    double h11 = s * s * (s - 1);
    return h00 * y[i] + h10 * h * slopes[i] + h01 * y[i+1] + h11 * h * slopes[i+1];
}

/* ═══════════════════════════════════════════════════════════════════
 * Akima interpolation
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_akima_build(const double* x, const double* y, int32_t n, double* slopes) {
    if (!x || !y || !slopes || n < 3) return HALA_ERR_NULL_PTR;
    int32_t m = n - 1;
    double d[260]; /* secants with 2 extra on each side */
    for (int32_t i = 0; i < m; i++)
        d[i+2] = (y[i+1] - y[i]) / (x[i+1] - x[i]);
    /* Extrapolate */
    d[1] = 2.0 * d[2] - d[3];
    d[0] = 2.0 * d[1] - d[2];
    d[m+2] = 2.0 * d[m+1] - d[m];
    d[m+3] = 2.0 * d[m+2] - d[m+1];
    /* Akima weights */
    for (int32_t i = 0; i < n; i++) {
        double w1 = s_fabs(d[i+3] - d[i+2]);
        double w2 = s_fabs(d[i+1] - d[i]);
        if (w1 + w2 < 1e-300)
            slopes[i] = 0.5 * (d[i+1] + d[i+2]);
        else
            slopes[i] = (w1 * d[i+1] + w2 * d[i+2]) / (w1 + w2);
    }
    return HALA_OK;
}

double hala_ip_akima_eval(const double* x, const double* y,
                           const double* slopes, int32_t n, double t) {
    return hala_ip_pchip_eval(x, y, slopes, n, t); /* same Hermite evaluation */
}

/* ═══════════════════════════════════════════════════════════════════
 * Polynomial fitting (least squares via normal equations)
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_polyfit(const double* x, const double* y, int32_t n,
                               int32_t degree, double* coeffs) {
    if (!x || !y || !coeffs) return HALA_ERR_NULL_PTR;
    int32_t m = degree + 1;
    if (m > 20) return HALA_ERR_INVALID_ARG;
    /* Build normal equations: A^T A c = A^T y */
    double ata[20*20], aty[20];
    memset(ata, 0, sizeof(double) * m * m);
    memset(aty, 0, sizeof(double) * m);
    for (int32_t k = 0; k < n; k++) {
        double xi = 1.0;
        for (int32_t i = 0; i < m; i++) {
            aty[i] += xi * y[k];
            double xj = 1.0;
            for (int32_t j = 0; j < m; j++) {
                ata[i * m + j] += xi * xj;
                xj *= x[k];
            }
            xi *= x[k];
        }
    }
    /* Solve via Gaussian elimination with partial pivoting */
    double aug[20*21];
    for (int32_t i = 0; i < m; i++) {
        for (int32_t j = 0; j < m; j++) aug[i*(m+1)+j] = ata[i*m+j];
        aug[i*(m+1)+m] = aty[i];
    }
    for (int32_t col = 0; col < m; col++) {
        int32_t pivot = col;
        for (int32_t row = col+1; row < m; row++)
            if (s_fabs(aug[row*(m+1)+col]) > s_fabs(aug[pivot*(m+1)+col])) pivot = row;
        if (pivot != col)
            for (int32_t j = 0; j <= m; j++) {
                double tmp = aug[col*(m+1)+j]; aug[col*(m+1)+j] = aug[pivot*(m+1)+j]; aug[pivot*(m+1)+j] = tmp;
            }
        double diag = aug[col*(m+1)+col];
        if (s_fabs(diag) < 1e-300) return HALA_ERR_SINGULAR;
        for (int32_t row = col+1; row < m; row++) {
            double factor = aug[row*(m+1)+col] / diag;
            for (int32_t j = col; j <= m; j++)
                aug[row*(m+1)+j] -= factor * aug[col*(m+1)+j];
        }
    }
    /* Back substitution */
    for (int32_t i = m-1; i >= 0; i--) {
        coeffs[i] = aug[i*(m+1)+m];
        for (int32_t j = i+1; j < m; j++)
            coeffs[i] -= aug[i*(m+1)+j] * coeffs[j];
        coeffs[i] /= aug[i*(m+1)+i];
    }
    return HALA_OK;
}

double hala_ip_polyeval(const double* coeffs, int32_t degree, double t) {
    /* Horner */
    double r = coeffs[degree];
    for (int32_t i = degree - 1; i >= 0; i--)
        r = r * t + coeffs[i];
    return r;
}

/* ═══════════════════════════════════════════════════════════════════
 * Chebyshev approximation
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_cheb_approx(double (*f)(double), double a, double b,
                                    int32_t n, double* coeffs) {
    if (!f || !coeffs || n < 1) return HALA_ERR_NULL_PTR;
    double pi = 3.14159265358979323846;
    /* Evaluate at Chebyshev nodes */
    double fvals[256];
    if (n > 256) return HALA_ERR_INVALID_ARG;
    for (int32_t k = 0; k < n; k++) {
        double theta = pi * (k + 0.5) / n;
        double xk = 0.5 * (a + b) + 0.5 * (b - a) * s_cos(theta);
        fvals[k] = f(xk);
    }
    /* DCT-like computation of coefficients */
    for (int32_t j = 0; j < n; j++) {
        double sum = 0.0;
        for (int32_t k = 0; k < n; k++) {
            double theta = pi * (k + 0.5) / n;
            sum += fvals[k] * s_cos(j * theta);
        }
        coeffs[j] = 2.0 * sum / n;
    }
    coeffs[0] *= 0.5;
    return HALA_OK;
}

double hala_ip_cheb_eval(const double* coeffs, int32_t n, double a, double b, double t) {
    /* Map t from [a,b] to [-1,1] */
    double u = (2.0 * t - a - b) / (b - a);
    /* Clenshaw recurrence */
    double b1 = 0.0, b2 = 0.0;
    for (int32_t j = n - 1; j >= 1; j--) {
        double tmp = 2.0 * u * b1 - b2 + coeffs[j];
        b2 = b1;
        b1 = tmp;
    }
    return u * b1 - b2 + coeffs[0];
}

/* ═══════════════════════════════════════════════════════════════════
 * Pade approximation
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_pade(const double* tc, int32_t m, int32_t n,
                            double* num, double* den) {
    if (!tc || !num || !den) return HALA_ERR_NULL_PTR;
    if (m < 0 || n < 0) return HALA_ERR_INVALID_ARG;

    for (int32_t i = 0; i <= m; i++) num[i] = 0.0;
    for (int32_t i = 0; i <= n; i++) den[i] = 0.0;
    den[0] = 1.0;

    if (n == 0) {
        for (int32_t i = 0; i <= m; i++) num[i] = tc[i];
        return HALA_OK;
    }

    {
        size_t pitch = (size_t)n + 1u;
        double* aug = (double*)hala_alloc((size_t)n * pitch * sizeof(double));
        if (!aug) return HALA_ERR_ALLOC;

        for (int32_t row = 0; row < n; row++) {
            int32_t k = row + 1;
            for (int32_t col = 0; col < n; col++) {
                aug[(size_t)row * pitch + (size_t)col] = tc[m + k - (col + 1)];
            }
            aug[(size_t)row * pitch + (size_t)n] = -tc[m + k];
        }

        for (int32_t col = 0; col < n; col++) {
            int32_t pivot = col;
            for (int32_t row = col + 1; row < n; row++) {
                if (s_fabs(aug[(size_t)row * pitch + (size_t)col]) >
                    s_fabs(aug[(size_t)pivot * pitch + (size_t)col])) {
                    pivot = row;
                }
            }
            if (s_fabs(aug[(size_t)pivot * pitch + (size_t)col]) < 1e-300) {
                hala_free(aug);
                return HALA_ERR_SINGULAR;
            }
            if (pivot != col) {
                for (int32_t j = col; j <= n; j++) {
                    double tmp = aug[(size_t)col * pitch + (size_t)j];
                    aug[(size_t)col * pitch + (size_t)j] = aug[(size_t)pivot * pitch + (size_t)j];
                    aug[(size_t)pivot * pitch + (size_t)j] = tmp;
                }
            }
            for (int32_t row = col + 1; row < n; row++) {
                double factor = aug[(size_t)row * pitch + (size_t)col] /
                                aug[(size_t)col * pitch + (size_t)col];
                for (int32_t j = col; j <= n; j++) {
                    aug[(size_t)row * pitch + (size_t)j] -=
                        factor * aug[(size_t)col * pitch + (size_t)j];
                }
            }
        }

        for (int32_t row = n - 1; row >= 0; row--) {
            double rhs = aug[(size_t)row * pitch + (size_t)n];
            for (int32_t col = row + 1; col < n; col++) {
                rhs -= aug[(size_t)row * pitch + (size_t)col] * den[col + 1];
            }
            if (s_fabs(aug[(size_t)row * pitch + (size_t)row]) < 1e-300) {
                hala_free(aug);
                return HALA_ERR_SINGULAR;
            }
            den[row + 1] = rhs / aug[(size_t)row * pitch + (size_t)row];
        }

        hala_free(aug);
    }

    for (int32_t i = 0; i <= m; i++) {
        double sum = 0.0;
        int32_t max_j = i < n ? i : n;
        for (int32_t j = 0; j <= max_j; j++) {
            sum += den[j] * tc[i - j];
        }
        num[i] = sum;
    }

    return HALA_OK;
}

double hala_ip_rational_eval(const double* num, int32_t m,
                              const double* den, int32_t n, double t) {
    double p = num[m];
    for (int32_t i = m - 1; i >= 0; i--) p = p * t + num[i];
    double q = den[n];
    for (int32_t i = n - 1; i >= 0; i--) q = q * t + den[i];
    return p / q;
}

/* ═══════════════════════════════════════════════════════════════════
 * Error estimation
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_estimate_error(double (*f)(double),
                                       const double* x, const double* y,
                                       int32_t n, int32_t n_test,
                                       hala_ip_error_bound_t* out) {
    if (!f || !x || !y || !out) return HALA_ERR_NULL_PTR;
    if (n < 1 || n_test < 1) return HALA_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));
    out->n_nodes = n;
    out->degree = n - 1;
    out->n_test_points = n_test;

    double max_err = 0.0, sum_sq = 0.0;
    double a = x[0], b = x[n-1];
    for (int32_t i = 0; i < n_test; i++) {
        double t = a + (b - a) * i / (n_test - 1 > 0 ? n_test - 1 : 1);
        double ft = f(t);
        double pt = hala_ip_lagrange(x, y, n, t);
        double err = s_fabs(ft - pt);
        if (err > max_err) max_err = err;
        sum_sq += err * err;
    }
    out->max_error = max_err;
    out->rms_error = s_sqrt(sum_sq / n_test);
    out->lebesgue_const = hala_ip_lebesgue_constant(x, n, n_test);
    return HALA_OK;
}

double hala_ip_lebesgue_constant(const double* x, int32_t n, int32_t n_test) {
    if (!x || n < 1 || n_test < 1) return 0.0;
    double a = x[0], b = x[n-1];
    double max_lambda = 0.0;
    for (int32_t k = 0; k < n_test; k++) {
        double t = a + (b - a) * k / (n_test - 1 > 0 ? n_test - 1 : 1);
        double lambda = 0.0;
        for (int32_t i = 0; i < n; i++) {
            double li = 1.0;
            for (int32_t j = 0; j < n; j++)
                if (i != j) li *= (t - x[j]) / (x[i] - x[j]);
            lambda += s_fabs(li);
        }
        if (lambda > max_lambda) max_lambda = lambda;
    }
    return max_lambda;
}

/* ═══════════════════════════════════════════════════════════════════
 * Model lifecycle
 * ═══════════════════════════════════════════════════════════════════ */

hala_ip_model_t* hala_ip_model_create(hala_ip_basis_type_t basis,
                                        const double* x, const double* y, int32_t n) {
    if (!x || !y || n < 1) return NULL;
    hala_ip_model_t* m = (hala_ip_model_t*)hala_calloc(1, sizeof(hala_ip_model_t));
    if (!m) return NULL;
    m->basis = basis;
    m->node_strategy = HALA_IP_NODES_CUSTOM;
    m->n_nodes = n;
    m->domain_lo = x[0];
    m->domain_hi = x[n-1];
    m->nodes = (double*)hala_alloc((size_t)n * sizeof(double));
    m->values = (double*)hala_alloc((size_t)n * sizeof(double));
    m->weights = (double*)hala_alloc((size_t)n * sizeof(double));
    if (!m->nodes || !m->values || !m->weights) {
        hala_free(m->nodes); hala_free(m->values); hala_free(m->weights); hala_free(m); return NULL;
    }
    memcpy(m->nodes, x, n * sizeof(double));
    memcpy(m->values, y, n * sizeof(double));
    if (hala_ip_barycentric_weights(x, n, m->weights) != HALA_OK) {
        hala_free(m->nodes); hala_free(m->values); hala_free(m->weights); hala_free(m); return NULL;
    }
    return m;
}

double hala_ip_model_eval(const hala_ip_model_t* m, double t) {
    if (!m) return 0.0;
    return hala_ip_barycentric(m->nodes, m->values, m->weights, m->n_nodes, t);
}

void hala_ip_model_destroy(hala_ip_model_t* m) {
    if (!m) return;
    hala_free(m->nodes); hala_free(m->values); hala_free(m->coeffs); hala_free(m->weights);
    hala_free(m);
}

/* ═══════════════════════════════════════════════════════════════════
 * Thiele rational interpolation (continued fraction form)
 * R(t) = rho_0 + (t-x_0) / (rho_1 + (t-x_1) / (rho_2 + ...))
 * where rho_k are inverse divided differences.
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_ip_thiele_build(const double* x, const double* y, int32_t n,
                                     double* rho)
{
    if (!x || !y || !rho) return HALA_ERR_NULL_PTR;
    if (n < 1) return HALA_ERR_INVALID_ARG;

    {
        int32_t m = n < 128 ? n : 128;
        rho[0] = y[0];

        for (int32_t k = 1; k < m; k++) {
            double term = y[k] - rho[0];

            if (s_fabs(x[k] - x[k - 1]) < 1e-300) {
                return HALA_ERR_INVALID_ARG;
            }

            for (int32_t j = 1; j < k; j++) {
                if (s_fabs(term) < 1e-300) {
                    return HALA_ERR_SINGULAR;
                }
                term = (x[k] - x[j - 1]) / term - rho[j];
            }

            if (s_fabs(term) < 1e-300) {
                return HALA_ERR_SINGULAR;
            }
            rho[k] = (x[k] - x[k - 1]) / term;
        }
    }

    return HALA_OK;
}

double hala_ip_thiele_eval(const double* x, const double* rho, int32_t n, double t)
{
    if (!x || !rho || n < 1) return 0.0;
    {
        int32_t m = n < 128 ? n : 128;
        double result;

        if (m == 1) return rho[0];

        result = rho[m - 1];
        for (int32_t k = m - 2; k >= 1; k--) {
            if (s_fabs(result) < 1e-300) {
                result = (result < 0.0) ? -1e-300 : 1e-300;
            }
            result = rho[k] + (t - x[k]) / result;
        }

        if (s_fabs(result) < 1e-300) {
            result = (result < 0.0) ? -1e-300 : 1e-300;
        }
        return rho[0] + (t - x[0]) / result;
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * Bulirsch-Stoer rational interpolation
 * Uses diagonal of the Neville-Aitken tableau with rational functions.
 * ═══════════════════════════════════════════════════════════════════ */

double hala_ip_rational_interp(const double* x, const double* y, int32_t n,
                                 double t, double* error_est)
{
    if (!x || !y || n < 1) return 0.0;
    if (error_est) *error_est = 0.0;

    {
        int32_t m = n < 128 ? n : 128;
        double rho[128];
        double coarse[128];
        double result = 0.0;

        if (hala_ip_thiele_build(x, y, m, rho) != HALA_OK) {
            return 0.0;
        }

        result = hala_ip_thiele_eval(x, rho, m, t);
        if (error_est && m > 1 &&
            hala_ip_thiele_build(x, y, m - 1, coarse) == HALA_OK) {
            *error_est = s_fabs(result - hala_ip_thiele_eval(x, coarse, m - 1, t));
        }
        return result;
    }
}
