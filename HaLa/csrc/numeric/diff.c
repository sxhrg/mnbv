/**
 * diff.c - Numerical differentiation and sensitivity estimation
 * Topic 10. Pure C11, no external dependencies.
 */
#define HALA_BUILDING
#include "../include/hala_diff.h"
#include <string.h>
#include <stdint.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}
static double s_fmax(double a, double b) { return a > b ? a : b; }
static double s_cbrt(double x) {
    if (x == 0.0) return 0.0;
    int neg = x < 0.0;
    double ax = neg ? -x : x;
    uint64_t bits; memcpy(&bits, &ax, 8);
    bits = bits / 3 + UINT64_C(0x2A9F7893782DA1CE);
    double g; memcpy(&g, &bits, 8);
    for (int i = 0; i < 6; i++) g = (2.0 * g + ax / (g * g)) / 3.0;
    return neg ? -g : g;
}

#define EPS 2.220446049250313e-16

/* ═══════════════════════════════════════════════════════════════════
 * Scalar derivatives
 * ═══════════════════════════════════════════════════════════════════ */

double hala_df_forward(hala_df_func_t f, void* ctx, double x, double h) {
    return (f(x + h, ctx) - f(x, ctx)) / h;
}

double hala_df_backward(hala_df_func_t f, void* ctx, double x, double h) {
    return (f(x, ctx) - f(x - h, ctx)) / h;
}

double hala_df_central(hala_df_func_t f, void* ctx, double x, double h) {
    return (f(x + h, ctx) - f(x - h, ctx)) / (2.0 * h);
}

double hala_df_central_4th(hala_df_func_t f, void* ctx, double x, double h) {
    long double step = (long double)h;
    long double fp1 = (long double)f(x + h, ctx);
    long double fm1 = (long double)f(x - h, ctx);
    long double fp2 = (long double)f(x + 2*h, ctx);
    long double fm2 = (long double)f(x - 2*h, ctx);
    long double numer = -fp2 + 8.0L * fp1 - 8.0L * fm1 + fm2;
    return (double)(numer / (12.0L * step));
}

double hala_df_richardson(hala_df_func_t f, void* ctx, double x, double h) {
    double d1 = hala_df_central(f, ctx, x, h);
    double d2 = hala_df_central(f, ctx, x, h * 0.5);
    return (4.0 * d2 - d1) / 3.0;
}

double hala_df_second(hala_df_func_t f, void* ctx, double x, double h) {
    return (f(x + h, ctx) - 2.0 * f(x, ctx) + f(x - h, ctx)) / (h * h);
}

double hala_df_second_4th(hala_df_func_t f, void* ctx, double x, double h) {
    long double step = (long double)h;
    long double step_sq = step * step;
    long double fp1 = (long double)f(x + h, ctx);
    long double fm1 = (long double)f(x - h, ctx);
    long double fp2 = (long double)f(x + 2*h, ctx);
    long double fm2 = (long double)f(x - 2*h, ctx);
    long double f0 = (long double)f(x, ctx);
    long double numer = -fp2 + 16.0L * fp1 - 30.0L * f0 + 16.0L * fm1 - fm2;
    return (double)(numer / (12.0L * step_sq));
}

/* ═══════════════════════════════════════════════════════════════════
 * Adaptive differentiation with error estimate
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_df_adaptive(hala_df_func_t f, void* ctx, double x,
                                 hala_df_result_t* result) {
    if (!f || !result) return HALA_ERR_NULL_PTR;
    memset(result, 0, sizeof(*result));

    /* Try multiple step sizes, pick best via Richardson extrapolation */
    double h0 = s_cbrt(EPS) * s_fmax(s_fabs(x), 1.0);
    double best_err = 1e300, best_val = 0.0, best_h = h0;
    int32_t evals = 0;

    double prev_d = hala_df_central(f, ctx, x, h0);
    evals += 2;

    for (int k = 1; k <= 10; k++) {
        double h = h0 / (1 << k);
        double d = hala_df_central(f, ctx, x, h);
        evals += 2;
        double rich = (4.0 * d - prev_d) / 3.0;
        double err = s_fabs(rich - d);

        if (err < best_err) {
            best_err = err;
            best_val = rich;
            best_h = h;
        }
        if (err < EPS * s_fabs(rich) * 100.0) break;
        prev_d = d;
    }

    result->derivative = best_val;
    result->error_estimate = best_err;
    result->step_used = best_h;
    result->order = 4;
    result->function_evals = evals;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Optimal step size estimation
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_df_optimal_step(hala_df_func_t f, void* ctx, double x,
                                     int32_t order, hala_df_step_record_t* out) {
    if (!f || !out) return HALA_ERR_NULL_PTR;
    memset(out, 0, sizeof(*out));
    out->order = order;

    /* For central difference (order 2): h_opt = (3*eps*|f|/|f'''|)^(1/3)
     * Approximate |f'''| via finite differences */
    double fx = s_fabs(f(x, ctx));
    double h_test = s_cbrt(EPS) * s_fmax(s_fabs(x), 1.0);

    if (order <= 2) {
        /* h_opt ~ eps^(1/3) * |x| */
        out->optimal_h = s_cbrt(EPS) * s_fmax(s_fabs(x), 1.0);
        out->roundoff_error = EPS * fx / out->optimal_h;
        out->truncation_error = out->optimal_h * out->optimal_h * s_fabs(hala_df_second(f, ctx, x, h_test));
    } else {
        /* 4th order: h_opt ~ eps^(1/5) */
        double eps15 = EPS;
        for (int i = 0; i < 4; i++) eps15 = s_cbrt(eps15); /* rough eps^(1/5) */
        /* Actually: eps^(1/5) ≈ eps^0.2 */
        /* Use: h = eps^0.2 * max(|x|, 1) */
        out->optimal_h = 6.0e-4 * s_fmax(s_fabs(x), 1.0); /* ~eps^0.2 */
        out->roundoff_error = EPS * fx / out->optimal_h;
        out->truncation_error = out->optimal_h * out->optimal_h * out->optimal_h * out->optimal_h;
    }
    out->total_error = out->roundoff_error + out->truncation_error;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Gradient, Jacobian, Hessian
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_df_gradient(hala_df_mfunc_t f, void* ctx,
                                 const double* x, int32_t n,
                                 double h, double* grad) {
    if (!f || !x || !grad) return HALA_ERR_NULL_PTR;
    /* Central difference for each component */
    double xp[64]; /* max 64 dimensions */
    if (n > 64) return HALA_ERR_INVALID_ARG;
    memcpy(xp, x, n * sizeof(double));

    for (int32_t i = 0; i < n; i++) {
        double xi_save = xp[i];
        xp[i] = xi_save + h;
        double fp = f(xp, n, ctx);
        xp[i] = xi_save - h;
        double fm = f(xp, n, ctx);
        grad[i] = (fp - fm) / (2.0 * h);
        xp[i] = xi_save;
    }
    return HALA_OK;
}

hala_status_t hala_df_jacobian(hala_df_mfunc_t* funcs, int32_t m,
                                 void* ctx, const double* x, int32_t n,
                                 double h, double* jac) {
    if (!funcs || !x || !jac) return HALA_ERR_NULL_PTR;
    double xp[64];
    if (n > 64) return HALA_ERR_INVALID_ARG;
    memcpy(xp, x, n * sizeof(double));

    for (int32_t i = 0; i < m; i++) {
        for (int32_t j = 0; j < n; j++) {
            double xj_save = xp[j];
            xp[j] = xj_save + h;
            double fp = funcs[i](xp, n, ctx);
            xp[j] = xj_save - h;
            double fm = funcs[i](xp, n, ctx);
            jac[i * n + j] = (fp - fm) / (2.0 * h);
            xp[j] = xj_save;
        }
    }
    return HALA_OK;
}

hala_status_t hala_df_hessian(hala_df_mfunc_t f, void* ctx,
                                const double* x, int32_t n,
                                double h, double* hess) {
    if (!f || !x || !hess) return HALA_ERR_NULL_PTR;
    double xp[64];
    if (n > 64) return HALA_ERR_INVALID_ARG;
    memcpy(xp, x, n * sizeof(double));

    for (int32_t i = 0; i < n; i++) {
        for (int32_t j = 0; j <= i; j++) {
            double xi_save = xp[i], xj_save = xp[j];
            if (i == j) {
                xp[i] = xi_save + h;
                double fp = f(xp, n, ctx);
                xp[i] = xi_save;
                double f0 = f(xp, n, ctx);
                xp[i] = xi_save - h;
                double fm = f(xp, n, ctx);
                hess[i * n + j] = (fp - 2.0 * f0 + fm) / (h * h);
            } else {
                xp[i] = xi_save + h; xp[j] = xj_save + h;
                double fpp = f(xp, n, ctx);
                xp[j] = xj_save - h;
                double fpm = f(xp, n, ctx);
                xp[i] = xi_save - h;
                double fmm = f(xp, n, ctx);
                xp[j] = xj_save + h;
                double fmp = f(xp, n, ctx);
                hess[i * n + j] = (fpp - fpm - fmp + fmm) / (4.0 * h * h);
            }
            hess[j * n + i] = hess[i * n + j];
            xp[i] = xi_save; xp[j] = xj_save;
        }
    }
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Complex-step derivative: f'(x) ≈ Im(f(x + ih)) / h
 * Achieves machine-precision accuracy without cancellation.
 * Requires f to accept complex input (simulated via dual numbers).
 * ═══════════════════════════════════════════════════════════════════ */

/* Dual number: value + epsilon*derivative */
HALA_EXPORT hala_df_dual_t hala_df_dual_make(double v, double e) {
    hala_df_dual_t d = {v, e};
    return d;
}

HALA_EXPORT hala_df_dual_t hala_df_dual_variable(double v) {
    return hala_df_dual_make(v, 1.0);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_constant(double v) {
    return hala_df_dual_make(v, 0.0);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_add(hala_df_dual_t a, hala_df_dual_t b) {
    return hala_df_dual_make(a.val + b.val, a.eps + b.eps);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_sub(hala_df_dual_t a, hala_df_dual_t b) {
    return hala_df_dual_make(a.val - b.val, a.eps - b.eps);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_mul(hala_df_dual_t a, hala_df_dual_t b) {
    return hala_df_dual_make(a.val * b.val, a.val * b.eps + a.eps * b.val);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_div(hala_df_dual_t a, hala_df_dual_t b) {
    double d = b.val * b.val;
    return hala_df_dual_make(a.val / b.val, (a.eps * b.val - a.val * b.eps) / d);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_neg(hala_df_dual_t a) {
    return hala_df_dual_make(-a.val, -a.eps);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_sin(hala_df_dual_t a) {
    double s_v, c_v, y = a.val;
    /* sin/cos via Taylor */
    double pi2 = 6.28318530717958648;
    y = y - ((int)(y / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double t = y, s = y, y2 = y * y;
    for (int i = 1; i <= 15; i++) { t *= -y2/((2*i)*(2*i+1)); s += t; }
    s_v = s;
    t = 1.0; s = 1.0;
    for (int i = 1; i <= 15; i++) { t *= -y2/((2*i-1)*(2*i)); s += t; }
    c_v = s;
    return hala_df_dual_make(s_v, a.eps * c_v);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_cos(hala_df_dual_t a) {
    double s_v, c_v, y = a.val;
    double pi2 = 6.28318530717958648;
    y = y - ((int)(y / pi2)) * pi2;
    if (y > 3.14159265358979324) y -= pi2;
    if (y < -3.14159265358979324) y += pi2;
    double t = y, s = y, y2 = y * y;
    for (int i = 1; i <= 15; i++) { t *= -y2/((2*i)*(2*i+1)); s += t; }
    s_v = s;
    t = 1.0; s = 1.0;
    for (int i = 1; i <= 15; i++) { t *= -y2/((2*i-1)*(2*i)); s += t; }
    c_v = s;
    return hala_df_dual_make(c_v, -a.eps * s_v);
}

HALA_EXPORT hala_df_dual_t hala_df_dual_exp(hala_df_dual_t a) {
    double ev = 1.0, r = a.val;
    double ln2 = 0.6931471805599453;
    int k = (int)(r / ln2 + (r >= 0 ? 0.5 : -0.5));
    r = r - k * ln2;
    double t = 1.0, s = 1.0;
    for (int i = 1; i <= 20; i++) { t *= r / i; s += t; }
    if (k >= 0) { for (int i = 0; i < k; i++) s *= 2.0; }
    else { for (int i = 0; i < -k; i++) s *= 0.5; }
    ev = s;
    return hala_df_dual_make(ev, a.eps * ev);
}

/* Automatic differentiation via dual numbers:
 * User provides a function that operates on dual numbers.
 * f'(x) = f(dual(x, 1)).eps */
HALA_EXPORT double hala_df_autodiff(hala_df_dual_func_t f, void* ctx, double x)
{
    if (!f) return NAN;
    hala_df_dual_t input = hala_df_dual_variable(x);
    hala_df_dual_t result = f(input, ctx);
    return result.eps;
}

HALA_EXPORT hala_status_t hala_df_gradient_autodiff(hala_df_dual_mfunc_t f, void* ctx,
                                                      const double* x, int32_t n,
                                                      double* grad)
{
    hala_df_dual_t vars[64];

    if (!f || !x || !grad) return HALA_ERR_NULL_PTR;
    if (n < 1 || n > 64) return HALA_ERR_INVALID_ARG;

    for (int32_t i = 0; i < n; i++) {
        vars[i] = hala_df_dual_constant(x[i]);
    }

    for (int32_t i = 0; i < n; i++) {
        hala_df_dual_t result;
        vars[i].eps = 1.0;
        result = f(vars, n, ctx);
        grad[i] = result.eps;
        vars[i].eps = 0.0;
    }

    return HALA_OK;
}
