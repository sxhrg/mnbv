/**
 * spline.c - Spline and curve construction
 * Topic 08. Pure C11, no external dependencies.
 */
#define HALA_BUILDING
#include "../include/hala_spline.h"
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

static void s_swap_double(double* a, double* b) {
    double tmp = *a;
    *a = *b;
    *b = tmp;
}

static int s_validate_knots(const double* x, int32_t n) {
    if (!x || n < 2) {
        return 0;
    }
    for (int32_t i = 1; i < n; ++i) {
        if (!(x[i] > x[i - 1])) {
            return 0;
        }
    }
    return 1;
}

static int s_periodic_compatible(const double* y, int32_t m) {
    double scale;
    if (!y || m < 1) {
        return 0;
    }
    scale = s_fabs(y[0]);
    if (s_fabs(y[m]) > scale) {
        scale = s_fabs(y[m]);
    }
    if (scale < 1.0) {
        scale = 1.0;
    }
    return s_fabs(y[0] - y[m]) <= 1e-10 * scale;
}

static void s_fill_interior_equation(double* a, double* rhs,
                                     const double* h, const double* y,
                                     int32_t n, int32_t row) {
    a[row * n + (row - 1)] = h[row - 1];
    a[row * n + row] = 2.0 * (h[row - 1] + h[row]);
    a[row * n + (row + 1)] = h[row];
    rhs[row] = 6.0 * ((y[row + 1] - y[row]) / h[row]
                    - (y[row] - y[row - 1]) / h[row - 1]);
}

static int s_solve_dense(double* a, double* rhs, double* x, int32_t n) {
    for (int32_t k = 0; k < n; ++k) {
        int32_t pivot = k;
        double max_abs = s_fabs(a[k * n + k]);

        for (int32_t i = k + 1; i < n; ++i) {
            double cand = s_fabs(a[i * n + k]);
            if (cand > max_abs) {
                max_abs = cand;
                pivot = i;
            }
        }

        if (max_abs <= 1e-18) {
            return 0;
        }

        if (pivot != k) {
            for (int32_t j = k; j < n; ++j) {
                s_swap_double(&a[k * n + j], &a[pivot * n + j]);
            }
            s_swap_double(&rhs[k], &rhs[pivot]);
        }

        for (int32_t i = k + 1; i < n; ++i) {
            double factor = a[i * n + k] / a[k * n + k];
            if (s_fabs(factor) <= 1e-18) {
                continue;
            }
            a[i * n + k] = 0.0;
            for (int32_t j = k + 1; j < n; ++j) {
                a[i * n + j] -= factor * a[k * n + j];
            }
            rhs[i] -= factor * rhs[k];
        }
    }

    for (int32_t i = n - 1; i >= 0; --i) {
        double acc = rhs[i];
        for (int32_t j = i + 1; j < n; ++j) {
            acc -= a[i * n + j] * x[j];
        }
        if (s_fabs(a[i * n + i]) <= 1e-18) {
            return 0;
        }
        x[i] = acc / a[i * n + i];
    }

    return 1;
}

static hala_sp_cubic_t* s_build_cubic_object(const double* x, const double* y,
                                             const double* second_derivs,
                                             int32_t n, hala_sp_bc_t bc) {
    int32_t m = n - 1;
    hala_sp_cubic_t* sp = (hala_sp_cubic_t*)hala_alloc(sizeof(hala_sp_cubic_t));
    if (!sp) {
        return NULL;
    }

    sp->segments = (hala_sp_segment_t*)hala_alloc((size_t)m * sizeof(hala_sp_segment_t));
    if (!sp->segments) {
        hala_free(sp);
        return NULL;
    }

    sp->n_segments = m;
    sp->bc = bc;
    sp->x_min = x[0];
    sp->x_max = x[m];

    for (int32_t i = 0; i < m; ++i) {
        double hi = x[i + 1] - x[i];
        sp->segments[i].x = x[i];
        sp->segments[i].a = y[i];
        sp->segments[i].b = (y[i + 1] - y[i]) / hi
                          - hi * (2.0 * second_derivs[i] + second_derivs[i + 1]) / 6.0;
        sp->segments[i].c = 0.5 * second_derivs[i];
        sp->segments[i].d = (second_derivs[i + 1] - second_derivs[i]) / (6.0 * hi);
    }

    return sp;
}

/* Find segment index for evaluation point t */
static int32_t s_find_seg(const hala_sp_cubic_t* sp, double t) {
    int32_t lo = 0;
    int32_t hi = sp->n_segments - 1;

    if (sp->n_segments <= 1 || t <= sp->x_min) {
        return 0;
    }
    if (t >= sp->x_max) {
        return hi;
    }

    while (lo < hi) {
        int32_t mid = lo + (hi - lo + 1) / 2;
        if (t < sp->segments[mid].x) {
            hi = mid - 1;
        } else {
            lo = mid;
        }
    }

    return lo;
}

/* ═══════════════════════════════════════════════════════════════════
 * Cubic spline - tridiagonal solve for natural/clamped/not-a-knot
 * ═══════════════════════════════════════════════════════════════════ */

hala_sp_cubic_t* hala_sp_cubic_create(const double* x, const double* y,
                                        int32_t n, hala_sp_bc_t bc) {
    int32_t m;
    double* h = NULL;
    double* a = NULL;
    double* rhs = NULL;
    double* second_derivs = NULL;
    hala_sp_cubic_t* sp;

    if (!x || !y || n < 2 || !s_validate_knots(x, n)) {
        return NULL;
    }

    if (bc.type < HALA_SP_BC_NATURAL || bc.type > HALA_SP_BC_PERIODIC) {
        return NULL;
    }

    m = n - 1;
    if (bc.type == HALA_SP_BC_NOT_A_KNOT && n < 4) {
        return NULL;
    }
    if (bc.type == HALA_SP_BC_PERIODIC && (n < 3 || !s_periodic_compatible(y, m))) {
        return NULL;
    }

    h = (double*)hala_alloc((size_t)m * sizeof(double));
    a = (double*)hala_calloc((size_t)n * (size_t)n, sizeof(double));
    rhs = (double*)hala_calloc((size_t)n, sizeof(double));
    second_derivs = (double*)hala_calloc((size_t)n, sizeof(double));
    if (!h || !a || !rhs || !second_derivs) {
        hala_free(h);
        hala_free(a);
        hala_free(rhs);
        hala_free(second_derivs);
        return NULL;
    }

    for (int32_t i = 0; i < m; ++i) {
        h[i] = x[i + 1] - x[i];
    }

    switch (bc.type) {
        case HALA_SP_BC_NATURAL:
            a[0] = 1.0;
            for (int32_t i = 1; i < m; ++i) {
                s_fill_interior_equation(a, rhs, h, y, n, i);
            }
            a[m * n + m] = 1.0;
            break;

        case HALA_SP_BC_CLAMPED: {
            double left_slope = (y[1] - y[0]) / h[0];
            double right_slope = (y[m] - y[m - 1]) / h[m - 1];
            a[0] = 2.0 * h[0];
            a[1] = h[0];
            rhs[0] = 6.0 * (left_slope - bc.left_value);
            for (int32_t i = 1; i < m; ++i) {
                s_fill_interior_equation(a, rhs, h, y, n, i);
            }
            a[m * n + (m - 1)] = h[m - 1];
            a[m * n + m] = 2.0 * h[m - 1];
            rhs[m] = 6.0 * (bc.right_value - right_slope);
            break;
        }

        case HALA_SP_BC_NOT_A_KNOT:
            a[0] = h[1];
            a[1] = -(h[0] + h[1]);
            a[2] = h[0];
            for (int32_t i = 1; i < m; ++i) {
                s_fill_interior_equation(a, rhs, h, y, n, i);
            }
            a[m * n + (m - 2)] = h[m - 1];
            a[m * n + (m - 1)] = -(h[m - 2] + h[m - 1]);
            a[m * n + m] = h[m - 2];
            break;

        case HALA_SP_BC_PERIODIC: {
            double left_slope = (y[1] - y[0]) / h[0];
            double right_slope = (y[m] - y[m - 1]) / h[m - 1];
            a[0] = 1.0;
            a[m] = -1.0;
            for (int32_t i = 1; i < m; ++i) {
                s_fill_interior_equation(a, rhs, h, y, n, i);
            }
            a[m * n] += 2.0 * h[0];
            a[m * n + 1] += h[0];
            a[m * n + (m - 1)] += h[m - 1];
            a[m * n + m] += 2.0 * h[m - 1];
            rhs[m] = 6.0 * (left_slope - right_slope);
            break;
        }
    }

    if (!s_solve_dense(a, rhs, second_derivs, n)) {
        hala_free(h);
        hala_free(a);
        hala_free(rhs);
        hala_free(second_derivs);
        return NULL;
    }

    sp = s_build_cubic_object(x, y, second_derivs, n, bc);
    hala_free(h);
    hala_free(a);
    hala_free(rhs);
    hala_free(second_derivs);
    return sp;
}

double hala_sp_cubic_eval(const hala_sp_cubic_t* sp, double t) {
    if (!sp) return 0.0;
    int32_t i = s_find_seg(sp, t);
    double dx = t - sp->segments[i].x;
    const hala_sp_segment_t* s = &sp->segments[i];
    return s->a + dx * (s->b + dx * (s->c + dx * s->d));
}

double hala_sp_cubic_deriv(const hala_sp_cubic_t* sp, double t) {
    if (!sp) return 0.0;
    int32_t i = s_find_seg(sp, t);
    double dx = t - sp->segments[i].x;
    const hala_sp_segment_t* s = &sp->segments[i];
    return s->b + dx * (2.0 * s->c + 3.0 * dx * s->d);
}

double hala_sp_cubic_deriv2(const hala_sp_cubic_t* sp, double t) {
    if (!sp) return 0.0;
    int32_t i = s_find_seg(sp, t);
    double dx = t - sp->segments[i].x;
    const hala_sp_segment_t* s = &sp->segments[i];
    return 2.0 * s->c + 6.0 * dx * s->d;
}

double hala_sp_cubic_integrate(const hala_sp_cubic_t* sp, double a, double b) {
    if (!sp) return 0.0;
    if (a == b) return 0.0;
    if (a > b) return -hala_sp_cubic_integrate(sp, b, a);
    /* Sum segment integrals */
    double total = 0.0;
    for (int32_t i = 0; i < sp->n_segments; i++) {
        double x0 = sp->segments[i].x;
        double x1 = (i + 1 < sp->n_segments) ? sp->segments[i + 1].x : sp->x_max;
        double lo = (a > x0) ? a : x0;
        double hi = (b < x1) ? b : x1;
        if (lo >= hi) continue;
        double d0 = lo - x0, d1 = hi - x0;
        const hala_sp_segment_t* s = &sp->segments[i];
        /* Integral of a + b*dx + c*dx^2 + d*dx^3 from d0 to d1 */
        total += s->a * (d1 - d0)
               + s->b * 0.5 * (d1 * d1 - d0 * d0)
               + s->c * (d1 * d1 * d1 - d0 * d0 * d0) / 3.0
               + s->d * 0.25 * (d1 * d1 * d1 * d1 - d0 * d0 * d0 * d0);
    }
    return total;
}

hala_status_t hala_sp_cubic_curvature(const hala_sp_cubic_t* sp,
                                        hala_sp_curvature_card_t* card) {
    if (!sp || !card) return HALA_ERR_NULL_PTR;
    memset(card, 0, sizeof(*card));
    card->max_curvature = -1e300;
    card->min_curvature = 1e300;
    card->c2_continuous = 1;

    double prev_sign = 0.0;
    int32_t n_test = sp->n_segments * 20;
    if (n_test < 1) n_test = 1;
    double dx = (sp->x_max - sp->x_min) / n_test;
    double arc = 0.0;

    for (int32_t k = 0; k <= n_test; k++) {
        double t = sp->x_min + k * dx;
        double d1 = hala_sp_cubic_deriv(sp, t);
        double d2 = hala_sp_cubic_deriv2(sp, t);
        double denom = (1.0 + d1 * d1);
        double kappa = s_fabs(d2) / (denom * s_sqrt(denom));

        if (kappa > card->max_curvature) { card->max_curvature = kappa; card->max_curvature_x = t; }
        if (kappa < card->min_curvature) card->min_curvature = kappa;

        /* Inflection: sign change of d2 */
        if (k > 0) {
            if (prev_sign * d2 < 0.0) card->inflection_count++;
            arc += s_sqrt(1.0 + d1 * d1) * dx;
        }
        prev_sign = d2;
    }
    card->total_arc_length = arc;
    return HALA_OK;
}

void hala_sp_cubic_destroy(hala_sp_cubic_t* sp) {
    if (!sp) return;
    hala_free(sp->segments);
    hala_free(sp);
}

/* ═══════════════════════════════════════════════════════════════════
 * B-spline basis and evaluation (Cox-de Boor recursion)
 * ═══════════════════════════════════════════════════════════════════ */

double hala_sp_bspline_basis(const double* knots, int32_t n_knots,
                               int32_t i, int32_t p, double t) {
    if (!knots || n_knots < 2 || i < 0 || p < 0 || i + p + 1 >= n_knots) {
        return 0.0;
    }
    if (p == 0) {
        if (t >= knots[i] && t < knots[i + 1]) {
            return 1.0;
        }
        if (t == knots[n_knots - 1] && i + 1 == n_knots - 1) {
            return 1.0;
        }
        return 0.0;
    }
    double left = 0.0, right = 0.0;
    double d1 = knots[i + p] - knots[i];
    double d2 = knots[i + p + 1] - knots[i + 1];
    if (s_fabs(d1) > 1e-300)
        left = (t - knots[i]) / d1 * hala_sp_bspline_basis(knots, n_knots, i, p - 1, t);
    if (s_fabs(d2) > 1e-300)
        right = (knots[i + p + 1] - t) / d2 * hala_sp_bspline_basis(knots, n_knots, i + 1, p - 1, t);
    return left + right;
}

hala_sp_bspline_t* hala_sp_bspline_create(const double* knots, int32_t n_knots,
                                             const double* ctrl, int32_t n_ctrl,
                                             int32_t degree) {
    if (!knots || !ctrl || n_knots < 2 || n_ctrl < 1 || degree < 0) return NULL;
    if (n_knots != n_ctrl + degree + 1 || n_ctrl <= degree) return NULL;
    hala_sp_bspline_t* bs = (hala_sp_bspline_t*)hala_alloc(sizeof(hala_sp_bspline_t));
    if (!bs) return NULL;
    bs->degree = degree;
    bs->n_knots = n_knots;
    bs->n_ctrl = n_ctrl;
    bs->knots = (double*)hala_alloc(n_knots * sizeof(double));
    bs->control_points = (double*)hala_alloc(n_ctrl * sizeof(double));
    if (!bs->knots || !bs->control_points) {
        hala_free(bs->knots); hala_free(bs->control_points); hala_free(bs); return NULL;
    }
    memcpy(bs->knots, knots, n_knots * sizeof(double));
    memcpy(bs->control_points, ctrl, n_ctrl * sizeof(double));
    return bs;
}

double hala_sp_bspline_eval(const hala_sp_bspline_t* bs, double t) {
    if (!bs) return 0.0;
    if (s_fabs(t - bs->knots[0]) <= 1e-12) {
        return bs->control_points[0];
    }
    if (s_fabs(t - bs->knots[bs->n_knots - 1]) <= 1e-12) {
        return bs->control_points[bs->n_ctrl - 1];
    }
    double result = 0.0;
    for (int32_t i = 0; i < bs->n_ctrl; i++) {
        result += bs->control_points[i] *
                  hala_sp_bspline_basis(bs->knots, bs->n_knots, i, bs->degree, t);
    }
    return result;
}

void hala_sp_bspline_destroy(hala_sp_bspline_t* bs) {
    if (!bs) return;
    hala_free(bs->knots); hala_free(bs->control_points); hala_free(bs);
}

/* ═══════════════════════════════════════════════════════════════════
 * Bezier curve (de Casteljau algorithm)
 * ═══════════════════════════════════════════════════════════════════ */

hala_sp_bezier_t* hala_sp_bezier_create(const double* cx, const double* cy, int32_t n) {
    if (!cx || !cy || n < 2) return NULL;
    hala_sp_bezier_t* bz = (hala_sp_bezier_t*)hala_alloc(sizeof(hala_sp_bezier_t));
    if (!bz) return NULL;
    bz->n = n;
    bz->cx = (double*)hala_alloc(n * sizeof(double));
    bz->cy = (double*)hala_alloc(n * sizeof(double));
    if (!bz->cx || !bz->cy) { hala_free(bz->cx); hala_free(bz->cy); hala_free(bz); return NULL; }
    memcpy(bz->cx, cx, n * sizeof(double));
    memcpy(bz->cy, cy, n * sizeof(double));
    return bz;
}

void hala_sp_bezier_eval(const hala_sp_bezier_t* bz, double t,
                           double* out_x, double* out_y) {
    if (!bz || !out_x || !out_y) return;
    /* de Casteljau */
    double tmpx[64], tmpy[64];
    int32_t n = bz->n < 64 ? bz->n : 64;
    memcpy(tmpx, bz->cx, n * sizeof(double));
    memcpy(tmpy, bz->cy, n * sizeof(double));
    for (int32_t r = 1; r < n; r++)
        for (int32_t i = 0; i < n - r; i++) {
            tmpx[i] = (1.0 - t) * tmpx[i] + t * tmpx[i + 1];
            tmpy[i] = (1.0 - t) * tmpy[i] + t * tmpy[i + 1];
        }
    *out_x = tmpx[0];
    *out_y = tmpy[0];
}

void hala_sp_bezier_split(const hala_sp_bezier_t* bz, double t,
                            hala_sp_bezier_t* left, hala_sp_bezier_t* right) {
    if (!bz || !left || !right) return;
    int32_t n = bz->n < 64 ? bz->n : 64;
    double tmpx[64], tmpy[64];
    double lx[64], ly[64], rx[64], ry[64];
    memset(left, 0, sizeof(*left));
    memset(right, 0, sizeof(*right));
    memcpy(tmpx, bz->cx, n * sizeof(double));
    memcpy(tmpy, bz->cy, n * sizeof(double));
    lx[0] = tmpx[0]; ly[0] = tmpy[0];
    rx[n - 1] = tmpx[n - 1]; ry[n - 1] = tmpy[n - 1];
    for (int32_t r = 1; r < n; r++) {
        for (int32_t i = 0; i < n - r; i++) {
            tmpx[i] = (1.0 - t) * tmpx[i] + t * tmpx[i + 1];
            tmpy[i] = (1.0 - t) * tmpy[i] + t * tmpy[i + 1];
        }
        lx[r] = tmpx[0]; ly[r] = tmpy[0];
        rx[n - 1 - r] = tmpx[n - 1 - r]; ry[n - 1 - r] = tmpy[n - 1 - r];
    }
    left->n = n; left->cx = (double*)hala_alloc(n * sizeof(double));
    left->cy = (double*)hala_alloc(n * sizeof(double));
    right->n = n; right->cx = (double*)hala_alloc(n * sizeof(double));
    right->cy = (double*)hala_alloc(n * sizeof(double));
    if (!left->cx || !left->cy || !right->cx || !right->cy) {
        hala_free(left->cx);
        hala_free(left->cy);
        hala_free(right->cx);
        hala_free(right->cy);
        memset(left, 0, sizeof(*left));
        memset(right, 0, sizeof(*right));
        return;
    }
    memcpy(left->cx, lx, n * sizeof(double));
    memcpy(left->cy, ly, n * sizeof(double));
    memcpy(right->cx, rx, n * sizeof(double));
    memcpy(right->cy, ry, n * sizeof(double));
}

void hala_sp_bezier_destroy(hala_sp_bezier_t* bz) {
    if (!bz) return;
    hala_free(bz->cx); hala_free(bz->cy); hala_free(bz);
}

/* ═══════════════════════════════════════════════════════════════════
 * Catmull-Rom spline (centripetal parameterization)
 * Passes through all control points, C1 continuous.
 * ═══════════════════════════════════════════════════════════════════ */

static double s_dist2d(double x0, double y0, double x1, double y1) {
    double dx = x1 - x0, dy = y1 - y0;
    return s_sqrt(dx * dx + dy * dy);
}

void hala_sp_catmull_rom_eval(const double* px, const double* py, int32_t n,
                                double t_param, double* out_x, double* out_y)
{
    if (!px || !py || !out_x || !out_y || n < 4) return;

    /* Find segment: t_param in [0, n-3] */
    int32_t seg = (int32_t)t_param;
    if (seg < 0) seg = 0;
    if (seg > n - 4) seg = n - 4;
    double t = t_param - seg;

    /* Four control points for this segment */
    int32_t i0 = seg, i1 = seg + 1, i2 = seg + 2, i3 = seg + 3;

    /* Catmull-Rom matrix multiplication */
    double t2 = t * t, t3 = t2 * t;

    /* Standard Catmull-Rom with tau=0.5 */
    double h00 = -0.5*t3 + t2 - 0.5*t;
    double h01 =  1.5*t3 - 2.5*t2 + 1.0;
    double h02 = -1.5*t3 + 2.0*t2 + 0.5*t;
    double h03 =  0.5*t3 - 0.5*t2;

    *out_x = h00 * px[i0] + h01 * px[i1] + h02 * px[i2] + h03 * px[i3];
    *out_y = h00 * py[i0] + h01 * py[i1] + h02 * py[i2] + h03 * py[i3];
}

/* ═══════════════════════════════════════════════════════════════════
 * Parametric cubic spline (2D curve through points)
 * Uses chord-length parameterization.
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_sp_cubic_t* sx;  /* spline for x(t) */
    hala_sp_cubic_t* sy;  /* spline for y(t) */
    double*          t;   /* parameter values */
    int32_t          n;
} hala_sp_param_curve_t;

hala_sp_param_curve_t* hala_sp_param_curve_create(const double* px, const double* py,
                                                     int32_t n)
{
    if (!px || !py || n < 2) return NULL;

    hala_sp_param_curve_t* pc = (hala_sp_param_curve_t*)hala_alloc(sizeof(hala_sp_param_curve_t));
    if (!pc) return NULL;

    /* Chord-length parameterization */
    pc->t = (double*)hala_alloc(n * sizeof(double));
    if (!pc->t) { hala_free(pc); return NULL; }

    pc->t[0] = 0.0;
    for (int32_t i = 1; i < n; i++) {
        pc->t[i] = pc->t[i-1] + s_dist2d(px[i-1], py[i-1], px[i], py[i]);
    }
    /* Normalize to [0,1] */
    double total = pc->t[n-1];
    if (total > 0.0) {
        for (int32_t i = 1; i < n; i++) pc->t[i] /= total;
    }

    hala_sp_bc_t bc;
    memset(&bc, 0, sizeof(bc));
    bc.type = HALA_SP_BC_NATURAL;

    pc->sx = hala_sp_cubic_create(pc->t, px, n, bc);
    pc->sy = hala_sp_cubic_create(pc->t, py, n, bc);
    pc->n = n;

    if (!pc->sx || !pc->sy) {
        if (pc->sx) hala_sp_cubic_destroy(pc->sx);
        if (pc->sy) hala_sp_cubic_destroy(pc->sy);
        hala_free(pc->t); hala_free(pc);
        return NULL;
    }

    return pc;
}

void hala_sp_param_curve_eval(const hala_sp_param_curve_t* pc, double u,
                                double* out_x, double* out_y)
{
    if (!pc || !out_x || !out_y) return;
    *out_x = hala_sp_cubic_eval(pc->sx, u);
    *out_y = hala_sp_cubic_eval(pc->sy, u);
}

double hala_sp_param_curve_length(const hala_sp_param_curve_t* pc, int32_t n_samples)
{
    if (!pc || n_samples < 2) return 0.0;
    double len = 0.0;
    double prev_x, prev_y;
    hala_sp_param_curve_eval(pc, 0.0, &prev_x, &prev_y);
    for (int32_t i = 1; i <= n_samples; i++) {
        double u = (double)i / n_samples;
        double cx, cy;
        hala_sp_param_curve_eval(pc, u, &cx, &cy);
        len += s_dist2d(prev_x, prev_y, cx, cy);
        prev_x = cx; prev_y = cy;
    }
    return len;
}

void hala_sp_param_curve_destroy(hala_sp_param_curve_t* pc)
{
    if (!pc) return;
    if (pc->sx) hala_sp_cubic_destroy(pc->sx);
    if (pc->sy) hala_sp_cubic_destroy(pc->sy);
    hala_free(pc->t);
    hala_free(pc);
}
