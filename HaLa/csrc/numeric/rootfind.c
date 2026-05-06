/**
 * rootfind.c - Root finding and zero-point analysis
 * Topic 06. Pure C11, no external dependencies.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_rootfind.h"
#include <string.h>
#include <stdint.h>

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
static double s_ln(double x) {
    if (x <= 0.0) return -1e308;
    uint64_t bits; memcpy(&bits, &x, 8);
    int32_t e = (int32_t)((bits >> 52) & 0x7FF) - 1023;
    uint64_t mb = (bits & UINT64_C(0x000FFFFFFFFFFFFF)) | UINT64_C(0x3FF0000000000000);
    double m; memcpy(&m, &mb, 8);
    double t = m - 1.0, sum = 0.0, term = t;
    for (int i = 1; i <= 50; i++) { sum += term / i; term *= -t; if (s_fabs(term / i) < 1e-17) break; }
    return sum + e * 0.6931471805599453;
}
static void s_rec(hala_rf_convergence_card_t* c, uint32_t it, double x, double fx, double err, double step) {
    if (!c) return;
    if (c->count < HALA_RF_MAX_HISTORY) {
        hala_rf_history_entry_t* e = &c->entries[c->count++];
        e->iteration = it; e->x = x; e->fx = fx; e->error_est = err; e->step_size = step;
    }
}
static int s_conv(const hala_rf_options_t* o, double xo, double xn, double fx) {
    double dx = s_fabs(xn - xo);
    if (dx <= o->tol_abs) return 1;
    if (s_fabs(xn) > 1e-300 && dx <= o->tol_rel * s_fabs(xn)) return 1;
    if (s_fabs(fx) <= o->tol_f) return 1;
    return 0;
}

hala_status_t hala_rf_options_default(hala_rf_options_t* o) {
    if (!o) return HALA_ERR_NULL_PTR;
    o->tol_abs = 1e-12; o->tol_rel = 1e-12; o->tol_f = 1e-15;
    o->max_iter = 100; o->record_history = 1; return HALA_OK;
}

hala_status_t hala_rf_bisection(hala_rf_func_t f, void* ctx, double a, double b,
    const hala_rf_options_t* o, hala_rf_convergence_card_t* c) {
    if (!f || !o || !c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    double fa = f(a, ctx), fb = f(b, ctx); c->function_evals = 2;
    if (fa * fb > 0) { c->status = HALA_RF_BRACKET_LOST; return HALA_OK; }
    for (uint32_t i = 0; i < o->max_iter; i++) {
        double m = 0.5 * (a + b), fm = f(m, ctx); c->function_evals++;
        if (o->record_history) s_rec(c, i, m, fm, 0.5 * (b - a), b - a);
        if (s_conv(o, a, b, fm)) {
            c->status = HALA_RF_CONVERGED; c->final_x = m; c->final_fx = fm;
            c->final_error = 0.5 * (b - a); c->total_iterations = i + 1; return HALA_OK;
        }
        if (fa * fm < 0) { b = m; fb = fm; } else { a = m; fa = fm; }
    }
    c->status = HALA_RF_MAX_ITER; c->final_x = 0.5 * (a + b);
    c->final_fx = f(c->final_x, ctx); c->function_evals++;
    c->final_error = 0.5 * (b - a); c->total_iterations = o->max_iter; return HALA_OK;
}

hala_status_t hala_rf_brent(hala_rf_func_t f, void* ctx, double a, double b,
    const hala_rf_options_t* o, hala_rf_convergence_card_t* c) {
    if (!f || !o || !c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    double fa = f(a, ctx), fb = f(b, ctx); c->function_evals = 2;
    if (fa * fb > 0) { c->status = HALA_RF_BRACKET_LOST; return HALA_OK; }
    double cc = a, fc = fa, d = b - a, e = d;
    if (s_fabs(fc) < s_fabs(fb)) { a = b; b = cc; cc = a; fa = fb; fb = fc; fc = fa; }
    for (uint32_t i = 0; i < o->max_iter; i++) {
        if (fb * fc > 0) { cc = a; fc = fa; d = e = b - a; }
        if (s_fabs(fc) < s_fabs(fb)) { a = b; b = cc; cc = a; fa = fb; fb = fc; fc = fa; }
        double tol = 2.22e-16 * s_fabs(b) + 0.5 * o->tol_abs;
        double xm = 0.5 * (cc - b);
        if (o->record_history) s_rec(c, i, b, fb, s_fabs(xm), s_fabs(d));
        if (s_fabs(xm) <= tol || s_fabs(fb) <= o->tol_f) {
            c->status = HALA_RF_CONVERGED; c->final_x = b; c->final_fx = fb;
            c->final_error = s_fabs(xm); c->total_iterations = i + 1; return HALA_OK;
        }
        if (s_fabs(e) >= tol && s_fabs(fa) > s_fabs(fb)) {
            double s_v = fb / fa, p, q;
            if (a == cc) { p = 2 * xm * s_v; q = 1 - s_v; }
            else {
                double qq = fa / fc, r = fb / fc;
                p = s_v * (2 * xm * qq * (qq - r) - (b - a) * (r - 1));
                q = (qq - 1) * (r - 1) * (s_v - 1);
            }
            if (p > 0) q = -q; else p = -p;
            double min1 = 3 * xm * q - s_fabs(tol * q);
            double min2 = s_fabs(e * q);
            if (2 * p < (min1 < min2 ? min1 : min2)) { e = d; d = p / q; }
            else { d = xm; e = d; }
        } else { d = xm; e = d; }
        a = b; fa = fb;
        b += (s_fabs(d) > tol) ? d : (xm > 0 ? tol : -tol);
        fb = f(b, ctx); c->function_evals++;
    }
    c->status = HALA_RF_MAX_ITER; c->final_x = b; c->final_fx = fb;
    c->total_iterations = o->max_iter; return HALA_OK;
}

hala_status_t hala_rf_illinois(hala_rf_func_t f, void* ctx, double a, double b,
    const hala_rf_options_t* o, hala_rf_convergence_card_t* c) {
    if (!f || !o || !c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    double fa = f(a, ctx), fb = f(b, ctx); c->function_evals = 2;
    if (fa * fb > 0) { c->status = HALA_RF_BRACKET_LOST; return HALA_OK; }
    int side = 0;
    for (uint32_t i = 0; i < o->max_iter; i++) {
        double denom = fa - fb;
        if (s_fabs(denom) < 1e-300) break;
        double m = (fa * b - fb * a) / denom, fm = f(m, ctx); c->function_evals++;
        if (o->record_history) s_rec(c, i, m, fm, s_fabs(b - a), s_fabs(m - 0.5 * (a + b)));
        if (s_conv(o, a, b, fm)) {
            c->status = HALA_RF_CONVERGED; c->final_x = m; c->final_fx = fm;
            c->final_error = s_fabs(b - a); c->total_iterations = i + 1; return HALA_OK;
        }
        if (fa * fm < 0) { b = m; fb = fm; if (side == -1) fa *= 0.5; side = -1; }
        else { a = m; fa = fm; if (side == 1) fb *= 0.5; side = 1; }
    }
    c->status = HALA_RF_MAX_ITER; c->final_x = 0.5 * (a + b);
    c->final_fx = f(c->final_x, ctx); c->function_evals++;
    c->final_error = s_fabs(b - a); c->total_iterations = o->max_iter; return HALA_OK;
}

hala_status_t hala_rf_ridder(hala_rf_func_t f, void* ctx, double a, double b,
    const hala_rf_options_t* o, hala_rf_convergence_card_t* c) {
    if (!f || !o || !c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    double fa = f(a, ctx), fb = f(b, ctx); c->function_evals = 2;
    if (fa * fb > 0) { c->status = HALA_RF_BRACKET_LOST; return HALA_OK; }
    for (uint32_t i = 0; i < o->max_iter; i++) {
        double m = 0.5 * (a + b), fm = f(m, ctx); c->function_evals++;
        double disc = fm * fm - fa * fb;
        double sq = s_sqrt(disc > 0 ? disc : 0);
        if (sq == 0) { c->status = HALA_RF_SINGULAR; c->final_x = m; c->final_fx = fm; return HALA_OK; }
        double sign = (fa - fb > 0) ? 1.0 : -1.0;
        double xn = m + (m - a) * sign * fm / sq;
        double fn = f(xn, ctx); c->function_evals++;
        if (o->record_history) s_rec(c, i, xn, fn, s_fabs(b - a), s_fabs(xn - m));
        if (s_conv(o, a, b, fn)) {
            c->status = HALA_RF_CONVERGED; c->final_x = xn; c->final_fx = fn;
            c->final_error = s_fabs(b - a); c->total_iterations = i + 1; return HALA_OK;
        }
        if (fm * fn < 0) { a = m; fa = fm; b = xn; fb = fn; }
        else if (fa * fn < 0) { b = xn; fb = fn; }
        else { a = xn; fa = fn; }
    }
    c->status = HALA_RF_MAX_ITER; c->final_x = 0.5 * (a + b);
    c->final_fx = f(c->final_x, ctx); c->function_evals++;
    c->final_error = s_fabs(b - a); c->total_iterations = o->max_iter; return HALA_OK;
}

hala_status_t hala_rf_newton(hala_rf_func_df_t fdf, void* ctx, double x0,
    const hala_rf_options_t* o, hala_rf_convergence_card_t* c) {
    if (!fdf || !o || !c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    double x = x0;
    for (uint32_t i = 0; i < o->max_iter; i++) {
        double fx, dfx; fdf(x, ctx, &fx, &dfx); c->function_evals++;
        if (s_fabs(dfx) < 1e-300) { c->status = HALA_RF_SINGULAR; c->final_x = x; c->final_fx = fx; return HALA_OK; }
        double dx = -fx / dfx, xn = x + dx;
        if (o->record_history) s_rec(c, i, xn, fx, s_fabs(dx), s_fabs(dx));
        if (s_conv(o, x, xn, fx)) {
            double fxn, dfxn;
            fdf(xn, ctx, &fxn, &dfxn); c->function_evals++;
            c->status = HALA_RF_CONVERGED; c->final_x = xn; c->final_fx = fx;
            c->final_fx = fxn; c->final_error = s_fabs(dx); c->total_iterations = i + 1; return HALA_OK;
        }
        x = xn;
    }
    double fx2, dfx2; fdf(x, ctx, &fx2, &dfx2);
    c->function_evals++;
    c->status = HALA_RF_MAX_ITER; c->final_x = x; c->final_fx = fx2;
    c->total_iterations = o->max_iter; return HALA_OK;
}

hala_status_t hala_rf_secant(hala_rf_func_t f, void* ctx, double x0, double x1,
    const hala_rf_options_t* o, hala_rf_convergence_card_t* c) {
    if (!f || !o || !c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    double f0 = f(x0, ctx), f1 = f(x1, ctx); c->function_evals = 2;
    for (uint32_t i = 0; i < o->max_iter; i++) {
        double den = f1 - f0;
        if (s_fabs(den) < 1e-300) { c->status = HALA_RF_SINGULAR; c->final_x = x1; c->final_fx = f1; return HALA_OK; }
        double x2 = x1 - f1 * (x1 - x0) / den, f2 = f(x2, ctx); c->function_evals++;
        if (o->record_history) s_rec(c, i, x2, f2, s_fabs(x2 - x1), s_fabs(x2 - x1));
        if (s_conv(o, x1, x2, f2)) {
            c->status = HALA_RF_CONVERGED; c->final_x = x2; c->final_fx = f2;
            c->final_error = s_fabs(x2 - x1); c->total_iterations = i + 1; return HALA_OK;
        }
        x0 = x1; f0 = f1; x1 = x2; f1 = f2;
    }
    c->status = HALA_RF_MAX_ITER; c->final_x = x1; c->final_fx = f1;
    c->total_iterations = o->max_iter; return HALA_OK;
}

hala_status_t hala_rf_halley(hala_rf_func_t f, void* ctx, double x0,
    const hala_rf_options_t* o, hala_rf_convergence_card_t* c) {
    if (!f || !o || !c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    double x = x0;
    for (uint32_t i = 0; i < o->max_iter; i++) {
        double fx = f(x, ctx);
        double h = 1e-8 * (s_fabs(x) > 1 ? s_fabs(x) : 1);
        double fp = f(x + h, ctx), fm = f(x - h, ctx); c->function_evals += 3;
        double df = (fp - fm) / (2 * h), d2f = (fp - 2 * fx + fm) / (h * h);
        double den = 2 * df * df - fx * d2f;
        if (s_fabs(den) < 1e-300) { c->status = HALA_RF_SINGULAR; c->final_x = x; c->final_fx = fx; return HALA_OK; }
        double dx = -2 * fx * df / den, xn = x + dx;
        if (o->record_history) s_rec(c, i, xn, fx, s_fabs(dx), s_fabs(dx));
        if (s_conv(o, x, xn, fx)) {
            double fxn = f(xn, ctx); c->function_evals++;
            c->status = HALA_RF_CONVERGED; c->final_x = xn; c->final_fx = fx;
            c->final_fx = fxn; c->final_error = s_fabs(dx); c->total_iterations = i + 1; return HALA_OK;
        }
        x = xn;
    }
    c->status = HALA_RF_MAX_ITER; c->final_x = x; c->final_fx = f(x, ctx); c->function_evals++;
    c->total_iterations = o->max_iter; return HALA_OK;
}

hala_status_t hala_rf_bracket_find(hala_rf_func_t f, void* ctx, double x0, double step,
    uint32_t max_expand, hala_rf_bracket_t* out) {
    if (!f || !out) return HALA_ERR_NULL_PTR;
    double a = x0, b = x0 + step, fa = f(a, ctx), fb = f(b, ctx);
    for (uint32_t i = 0; i < max_expand; i++) {
        if (fa * fb < 0) { out->a = a; out->b = b; out->fa = fa; out->fb = fb; out->valid = 1; return HALA_OK; }
        if (s_fabs(fa) < s_fabs(fb)) { a -= 1.6 * (b - a); fa = f(a, ctx); }
        else { b += 1.6 * (b - a); fb = f(b, ctx); }
    }
    out->a = a; out->b = b; out->fa = fa; out->fb = fb; out->valid = 0; return HALA_OK;
}

hala_status_t hala_rf_bracket_subdivide(hala_rf_func_t f, void* ctx, double a, double b,
    uint32_t n, hala_rf_bracket_t* br, uint32_t* cnt) {
    if (!f || !br || !cnt) return HALA_ERR_NULL_PTR;
    *cnt = 0; double h = (b - a) / n, x0 = a, f0 = f(x0, ctx);
    for (uint32_t i = 0; i < n; i++) {
        double x1 = a + (i + 1) * h, f1 = f(x1, ctx);
        if (f0 * f1 < 0) { br[*cnt].a = x0; br[*cnt].b = x1; br[*cnt].fa = f0; br[*cnt].fb = f1; br[*cnt].valid = 1; (*cnt)++; }
        x0 = x1; f0 = f1;
    }
    return HALA_OK;
}

hala_status_t hala_rf_detect_multiplicity(hala_rf_func_t f, void* ctx, double xr,
    hala_rf_multiplicity_report_t* out) {
    if (!f || !out) return HALA_ERR_NULL_PTR;
    memset(out, 0, sizeof(*out)); out->x = xr;
    double h = 1e-6 * (s_fabs(xr) > 1 ? s_fabs(xr) : 1);
    double fx = f(xr, ctx), fp = f(xr + h, ctx), fm = f(xr - h, ctx);
    out->f_at_root = fx; out->df_at_root = (fp - fm) / (2 * h);
    out->d2f_at_root = (fp - 2 * fx + fm) / (h * h);
    if (s_fabs(fx) < 1e-10 && s_fabs(out->df_at_root) < 1e-6 && s_fabs(out->d2f_at_root) > 1e-6)
        { out->multiplicity = 2; out->confirmed = 1; }
    else if (s_fabs(fx) < 1e-10 && s_fabs(out->df_at_root) < 1e-6)
        { out->multiplicity = 3; out->confirmed = 0; }
    else { out->multiplicity = 1; out->confirmed = (s_fabs(fx) < 1e-10); }
    return HALA_OK;
}

hala_status_t hala_rf_poly_roots(const double* co, int32_t deg, double* rr, double* ri, int32_t* nr) {
    if (!co || !rr || !ri || !nr) return HALA_ERR_NULL_PTR;
    if (deg <= 0) { *nr = 0; return HALA_OK; }
    if (deg == 1) { rr[0] = -co[0] / co[1]; ri[0] = 0; *nr = 1; return HALA_OK; }
    if (deg == 2) {
        double a = co[2], b = co[1], c = co[0], d = b * b - 4 * a * c;
        if (d >= 0) { double sq = s_sqrt(d); rr[0] = (-b + sq) / (2 * a); ri[0] = 0; rr[1] = (-b - sq) / (2 * a); ri[1] = 0; }
        else { double sq = s_sqrt(-d); rr[0] = rr[1] = -b / (2 * a); ri[0] = sq / (2 * a); ri[1] = -ri[0]; }
        *nr = 2; return HALA_OK;
    }
    /* Durand-Kerner method for degree >= 3 */
    *nr = deg;
    /* Initial guesses on unit circle with slight offset */
    for (int32_t i = 0; i < deg; i++) {
        double angle = 3.14159265358979323846 * 2.0 * i / deg + 0.4;
        double rad = 1.0 + 0.1 * i;
        /* cos/sin via Taylor */
        double ca = angle, sa = angle;
        { double y = angle, t = 1.0, s = 1.0, y2 = y * y;
          for (int k = 1; k <= 15; k++) { t *= -y2/((2*k-1)*(2*k)); s += t; } ca = s; }
        { double y = angle, t = y, s = y, y2 = y * y;
          for (int k = 1; k <= 15; k++) { t *= -y2/((2*k)*(2*k+1)); s += t; } sa = s; }
        rr[i] = rad * ca;
        ri[i] = rad * sa;
    }
    /* Iterate */
    for (int32_t iter = 0; iter < 200; iter++) {
        double max_delta = 0.0;
        for (int32_t i = 0; i < deg; i++) {
            /* Evaluate p(z_i) where z_i = rr[i] + ri[i]*I */
            double pr = co[deg], pi_v = 0.0;
            for (int32_t k = deg - 1; k >= 0; k--) {
                double nr2 = pr * rr[i] - pi_v * ri[i] + co[k];
                double ni2 = pr * ri[i] + pi_v * rr[i];
                pr = nr2; pi_v = ni2;
            }
            /* Compute product (z_i - z_j) for j != i */
            double dr = 1.0, di = 0.0;
            for (int32_t j = 0; j < deg; j++) {
                if (j == i) continue;
                double ar = rr[i] - rr[j], ai = ri[i] - ri[j];
                double nr2 = dr * ar - di * ai;
                double ni2 = dr * ai + di * ar;
                dr = nr2; di = ni2;
            }
            /* delta = p(z_i) / prod(z_i - z_j) */
            double denom = dr * dr + di * di;
            if (denom < 1e-300) continue;
            double delta_r = (pr * dr + pi_v * di) / denom;
            double delta_i = (pi_v * dr - pr * di) / denom;
            rr[i] -= delta_r;
            ri[i] -= delta_i;
            double mag = s_sqrt(delta_r * delta_r + delta_i * delta_i);
            if (mag > max_delta) max_delta = mag;
        }
        if (max_delta < 1e-14) break;
    }
    /* Clean up near-real roots */
    for (int32_t i = 0; i < deg; i++) {
        if (s_fabs(ri[i]) < 1e-12 * (1.0 + s_fabs(rr[i]))) ri[i] = 0.0;
    }
    return HALA_OK;
}

hala_status_t hala_rf_root_set_init(hala_rf_root_set_t* s) {
    if (!s) return HALA_ERR_NULL_PTR;
    memset(s, 0, sizeof(*s));
    return HALA_OK;
}
hala_status_t hala_rf_root_set_add(hala_rf_root_set_t* s, double x, double fx, double eb, int32_t m) {
    if (!s) return HALA_ERR_NULL_PTR;
    if (s->count >= HALA_RF_MAX_ROOTS) return HALA_ERR_INVALID_ARG;
    hala_rf_root_t* r = &s->roots[s->count++];
    r->x = x; r->fx = fx; r->error_bound = eb; r->multiplicity = m; r->verified = 0; return HALA_OK;
}
hala_status_t hala_rf_root_set_sort(hala_rf_root_set_t* s) {
    if (!s) return HALA_ERR_NULL_PTR;
    for (uint32_t i = 0; i < s->count; i++)
        for (uint32_t j = i + 1; j < s->count; j++)
            if (s->roots[j].x < s->roots[i].x) { hala_rf_root_t t = s->roots[i]; s->roots[i] = s->roots[j]; s->roots[j] = t; }
    return HALA_OK;
}
hala_status_t hala_rf_root_set_dedup(hala_rf_root_set_t* s, double tol) {
    if (!s) return HALA_ERR_NULL_PTR;
    hala_rf_root_set_sort(s);
    uint32_t w = 0;
    for (uint32_t i = 0; i < s->count; i++) {
        if (w > 0 && s_fabs(s->roots[i].x - s->roots[w - 1].x) < tol) continue;
        s->roots[w++] = s->roots[i];
    }
    s->count = w; return HALA_OK;
}

double hala_rf_estimate_convergence_rate(const hala_rf_convergence_card_t* c) {
    if (!c || c->count < 3) return 0.0;
    uint32_t n = c->count;
    double e2 = s_fabs(c->entries[n - 1].error_est);
    double e1 = s_fabs(c->entries[n - 2].error_est);
    double e0 = s_fabs(c->entries[n - 3].error_est);
    if (e0 < 1e-300 || e1 < 1e-300) return 0.0;
    double r1 = s_ln(e2 / e1), r0 = s_ln(e1 / e0);
    return (s_fabs(r0) < 1e-300) ? 0.0 : r1 / r0;
}
