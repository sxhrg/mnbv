/**
 * hala_spline.h - Spline and curve construction
 *
 * Topic 08: Spline & Curve Construction
 * Frozen objects: Spline Segment Object, Boundary Condition Archive,
 *                 Curvature Diagnostic Card, Control Point Version
 *
 * C11, extern "C" wrapped, prefix: hala_sp_
 */
#pragma once
#ifndef HALA_SPLINE_H
#define HALA_SPLINE_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Boundary condition types ───────────────────────────────────── */
typedef enum {
    HALA_SP_BC_NATURAL    = 0,  /* S''(a) = S''(b) = 0 */
    HALA_SP_BC_CLAMPED    = 1,  /* S'(a) = da, S'(b) = db */
    HALA_SP_BC_NOT_A_KNOT = 2,  /* third derivative continuous at x[1],x[n-2] */
    HALA_SP_BC_PERIODIC   = 3,  /* S(a)=S(b), S'(a)=S'(b), S''(a)=S''(b) */
} hala_sp_bc_type_t;

typedef struct {
    hala_sp_bc_type_t type;
    double left_value;   /* derivative value for clamped left */
    double right_value;  /* derivative value for clamped right */
} hala_sp_bc_t;

/* ── Cubic spline segment: S_i(x) = a + b*(x-x_i) + c*(x-x_i)^2 + d*(x-x_i)^3 */
typedef struct {
    double x;   /* knot position */
    double a;   /* constant coefficient (= y[i]) */
    double b;   /* linear coefficient */
    double c;   /* quadratic coefficient */
    double d;   /* cubic coefficient */
} hala_sp_segment_t;

/* ── Cubic spline object ────────────────────────────────────────── */
typedef struct {
    hala_sp_segment_t* segments;
    int32_t            n_segments;
    hala_sp_bc_t       bc;
    double             x_min;
    double             x_max;
} hala_sp_cubic_t;

/* ── Curvature diagnostic card ──────────────────────────────────── */
typedef struct {
    double   max_curvature;
    double   min_curvature;
    double   max_curvature_x;
    int32_t  inflection_count;
    double   total_arc_length;
    int32_t  c2_continuous;
} hala_sp_curvature_card_t;

/* ── B-spline ───────────────────────────────────────────────────── */
typedef struct {
    double*  knots;
    double*  control_points;  /* n_ctrl values */
    int32_t  n_knots;
    int32_t  n_ctrl;
    int32_t  degree;          /* typically 3 for cubic */
} hala_sp_bspline_t;

/* ── Bezier curve (2D) ──────────────────────────────────────────── */
typedef struct {
    double*  cx;   /* control point x-coords */
    double*  cy;   /* control point y-coords */
    int32_t  n;    /* number of control points (degree = n-1) */
} hala_sp_bezier_t;

/* ═══════════════════════════════════════════════════════════════════
 * API - Cubic spline
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_sp_cubic_t* hala_sp_cubic_create(const double* x, const double* y,
                                                     int32_t n, hala_sp_bc_t bc);
HALA_EXPORT double           hala_sp_cubic_eval(const hala_sp_cubic_t* sp, double t);
HALA_EXPORT double           hala_sp_cubic_deriv(const hala_sp_cubic_t* sp, double t);
HALA_EXPORT double           hala_sp_cubic_deriv2(const hala_sp_cubic_t* sp, double t);
HALA_EXPORT double           hala_sp_cubic_integrate(const hala_sp_cubic_t* sp, double a, double b);
HALA_EXPORT hala_status_t    hala_sp_cubic_curvature(const hala_sp_cubic_t* sp,
                                                       hala_sp_curvature_card_t* card);
HALA_EXPORT void             hala_sp_cubic_destroy(hala_sp_cubic_t* sp);

/* ═══════════════════════════════════════════════════════════════════
 * API - B-spline
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_sp_bspline_t* hala_sp_bspline_create(const double* knots, int32_t n_knots,
                                                         const double* ctrl, int32_t n_ctrl,
                                                         int32_t degree);
HALA_EXPORT double             hala_sp_bspline_eval(const hala_sp_bspline_t* bs, double t);
HALA_EXPORT double             hala_sp_bspline_basis(const double* knots, int32_t n_knots,
                                                       int32_t i, int32_t p, double t);
HALA_EXPORT void               hala_sp_bspline_destroy(hala_sp_bspline_t* bs);

/* ═══════════════════════════════════════════════════════════════════
 * API - Bezier curve
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_sp_bezier_t* hala_sp_bezier_create(const double* cx, const double* cy, int32_t n);
HALA_EXPORT void              hala_sp_bezier_eval(const hala_sp_bezier_t* bz, double t,
                                                    double* out_x, double* out_y);
HALA_EXPORT void              hala_sp_bezier_split(const hala_sp_bezier_t* bz, double t,
                                                     hala_sp_bezier_t* left, hala_sp_bezier_t* right);
HALA_EXPORT void              hala_sp_bezier_destroy(hala_sp_bezier_t* bz);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SPLINE_H */
