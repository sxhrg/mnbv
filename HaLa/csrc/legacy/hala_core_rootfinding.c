/**
 * hala_core_rootfinding.c -- HaLa C core: Root-finding algorithms
 *
 * Pure C11, self-contained. Implements classical and modern root-finding
 * methods for nonlinear equations f(x) = 0.
 *
 * Copyright (c) HaLa Project
 */

#include <math.h>
#include <float.h>
#include <stdlib.h>

typedef double (*hala_func)(double, void *);
typedef double (*hala_func2d_x)(double, double, void *);
typedef double (*hala_func2d_y)(double, double, void *);

/* ================================================================== */
/*  1. Bisection Method                                                */
/* ================================================================== */

double hala_root_bisection(hala_func f, double a, double b, double tol,
                           int maxiter, void *ctx, int *iters_out)
{
    double fa = f(a, ctx);
    double fb = f(b, ctx);
    if (fa * fb > 0.0) return NAN; /* No sign change */

    int iter = 0;
    double mid = a;
    for (iter = 0; iter < maxiter; ++iter) {
        mid = 0.5 * (a + b);
        double fm = f(mid, ctx);
        if (fabs(fm) < tol || (b - a) * 0.5 < tol) break;
        if (fa * fm < 0.0) { b = mid; fb = fm; }
        else { a = mid; fa = fm; }
    }
    if (iters_out) *iters_out = iter;
    return mid;
}

/* ================================================================== */
/*  2. Newton-Raphson Method                                           */
/* ================================================================== */

/* Internal helper variants; the public numeric ABI lives in hala_numeric*.c. */
static double hala_root_newton_internal(hala_func f, hala_func df, double x0, double tol,
                                        int maxiter, void *ctx, int *iters_out)
{
    double x = x0;
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        double fx = f(x, ctx);
        double dfx = df(x, ctx);
        if (fabs(dfx) < 1e-30) break;
        double dx = fx / dfx;
        x -= dx;
        if (fabs(dx) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* Newton with numerical derivative */
double hala_root_newton_num(hala_func f, double x0, double tol, double h,
                            int maxiter, void *ctx, int *iters_out)
{
    double x = x0;
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        double fx = f(x, ctx);
        double dfx = (f(x + h, ctx) - f(x - h, ctx)) / (2.0 * h);
        if (fabs(dfx) < 1e-30) break;
        double dx = fx / dfx;
        x -= dx;
        if (fabs(dx) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* ================================================================== */
/*  3. Secant Method                                                   */
/* ================================================================== */

static double hala_root_secant_internal(hala_func f, double x0, double x1, double tol,
                                        int maxiter, void *ctx, int *iters_out)
{
    double f0 = f(x0, ctx);
    double f1 = f(x1, ctx);
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        if (fabs(f1 - f0) < 1e-30) break;
        double x2 = x1 - f1 * (x1 - x0) / (f1 - f0);
        x0 = x1; f0 = f1;
        x1 = x2; f1 = f(x1, ctx);
        if (fabs(f1) < tol || fabs(x1 - x0) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x1;
}

/* ================================================================== */
/*  4. Brent's Method                                                  */
/* ================================================================== */

static double hala_root_brent_internal(hala_func f, double a, double b, double tol,
                                       int maxiter, void *ctx, int *iters_out)
{
    double fa = f(a, ctx);
    double fb = f(b, ctx);
    if (fa * fb > 0.0) return NAN;

    double c = a, fc = fa;
    double d = b - a, e = d;
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        if (fb * fc > 0.0) {
            c = a; fc = fa;
            d = b - a; e = d;
        }
        if (fabs(fc) < fabs(fb)) {
            a = b; b = c; c = a;
            fa = fb; fb = fc; fc = fa;
        }

        double tol1 = 2.0 * DBL_EPSILON * fabs(b) + 0.5 * tol;
        double m = 0.5 * (c - b);

        if (fabs(m) <= tol1 || fabs(fb) < tol) break;

        if (fabs(e) >= tol1 && fabs(fa) > fabs(fb)) {
            double s = fb / fa;
            double p, q;
            if (fabs(a - c) < 1e-30) {
                /* Linear interpolation */
                p = 2.0 * m * s;
                q = 1.0 - s;
            } else {
                /* Inverse quadratic interpolation */
                double r = fb / fc;
                q = fa / fc;
                p = s * (2.0 * m * q * (q - r) - (b - a) * (r - 1.0));
                q = (q - 1.0) * (r - 1.0) * (s - 1.0);
            }
            if (p > 0.0) q = -q; else p = -p;

            if (2.0 * p < fmin(3.0 * m * q - fabs(tol1 * q), fabs(e * q))) {
                e = d;
                d = p / q;
            } else {
                d = m; e = m;
            }
        } else {
            d = m; e = m;
        }

        a = b; fa = fb;
        if (fabs(d) > tol1)
            b += d;
        else
            b += (m > 0.0) ? tol1 : -tol1;
        fb = f(b, ctx);
    }
    if (iters_out) *iters_out = iter;
    return b;
}

/* ================================================================== */
/*  5. Ridders' Method                                                 */
/* ================================================================== */

double hala_root_ridders(hala_func f, double a, double b, double tol,
                         int maxiter, void *ctx, int *iters_out)
{
    double fa = f(a, ctx);
    double fb = f(b, ctx);
    if (fa * fb > 0.0) return NAN;

    int iter = 0;
    double ans = NAN;

    for (iter = 0; iter < maxiter; ++iter) {
        double mid = 0.5 * (a + b);
        double fm = f(mid, ctx);
        double s = sqrt(fm * fm - fa * fb);
        if (fabs(s) < 1e-30) break;

        double sign = (fa - fb > 0.0) ? 1.0 : -1.0;
        double xnew = mid + (mid - a) * sign * fm / s;
        double fnew = f(xnew, ctx);

        if (fabs(fnew) < tol) { ans = xnew; break; }
        ans = xnew;

        /* Update bracket */
        if (fm * fnew < 0.0) {
            a = mid; fa = fm;
            b = xnew; fb = fnew;
        } else if (fa * fnew < 0.0) {
            b = xnew; fb = fnew;
        } else {
            a = xnew; fa = fnew;
        }

        if (fabs(b - a) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return ans;
}

/* ================================================================== */
/*  6. Regula Falsi (Illinois variant)                                 */
/* ================================================================== */

double hala_root_regulafalsi(hala_func f, double a, double b, double tol,
                             int maxiter, void *ctx, int *iters_out)
{
    double fa = f(a, ctx);
    double fb = f(b, ctx);
    if (fa * fb > 0.0) return NAN;

    int iter = 0;
    int side = 0; /* 0 = none, -1 = left stalled, 1 = right stalled */

    for (iter = 0; iter < maxiter; ++iter) {
        double c = (fa * b - fb * a) / (fa - fb);
        double fc = f(c, ctx);

        if (fabs(fc) < tol || fabs(b - a) < tol) {
            if (iters_out) *iters_out = iter;
            return c;
        }

        if (fc * fb < 0.0) {
            a = b; fa = fb;
            side = -1;
        } else {
            if (side == -1) fa *= 0.5; /* Illinois modification */
            side = 1;
        }
        b = c; fb = fc;
    }
    if (iters_out) *iters_out = iter;
    return (fa * b - fb * a) / (fa - fb);
}

/* ================================================================== */
/*  7. Fixed-Point Iteration                                           */
/* ================================================================== */

double hala_root_fixedpoint(hala_func g, double x0, double tol,
                            int maxiter, void *ctx, int *iters_out)
{
    double x = x0;
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        double xnew = g(x, ctx);
        if (fabs(xnew - x) < tol) { x = xnew; break; }
        x = xnew;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* ================================================================== */
/*  8. Steffensen's Method                                             */
/* ================================================================== */

double hala_root_steffensen(hala_func f, double x0, double tol,
                            int maxiter, void *ctx, int *iters_out)
{
    double x = x0;
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        double fx = f(x, ctx);
        if (fabs(fx) < tol) break;
        double gx = f(x + fx, ctx);
        double denom = gx - fx;
        if (fabs(denom) < 1e-30) break;
        double dx = fx * fx / denom;
        x -= dx;
        if (fabs(dx) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* ================================================================== */
/*  9. Halley's Method (cubic convergence)                             */
/* ================================================================== */

double hala_root_halley(hala_func f, hala_func df, hala_func d2f,
                        double x0, double tol, int maxiter,
                        void *ctx, int *iters_out)
{
    double x = x0;
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        double fx = f(x, ctx);
        double dfx = df(x, ctx);
        double d2fx = d2f(x, ctx);
        if (fabs(dfx) < 1e-30) break;
        double denom = 2.0 * dfx * dfx - fx * d2fx;
        if (fabs(denom) < 1e-30) break;
        double dx = 2.0 * fx * dfx / denom;
        x -= dx;
        if (fabs(dx) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* Halley with numerical derivatives */
double hala_root_halley_num(hala_func f, double x0, double tol, double h,
                            int maxiter, void *ctx, int *iters_out)
{
    double x = x0;
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        double fx = f(x, ctx);
        double fp = f(x + h, ctx);
        double fm = f(x - h, ctx);
        double dfx = (fp - fm) / (2.0 * h);
        double d2fx = (fp - 2.0 * fx + fm) / (h * h);
        if (fabs(dfx) < 1e-30) break;
        double denom = 2.0 * dfx * dfx - fx * d2fx;
        if (fabs(denom) < 1e-30) break;
        double dx = 2.0 * fx * dfx / denom;
        x -= dx;
        if (fabs(dx) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* ================================================================== */
/*  10. Muller's Method (complex roots via real arithmetic)            */
/* ================================================================== */

double hala_root_muller(hala_func f, double x0, double x1, double x2,
                        double tol, int maxiter, void *ctx, int *iters_out)
{
    double f0 = f(x0, ctx);
    double f1 = f(x1, ctx);
    double f2 = f(x2, ctx);
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        double h1 = x1 - x0, h2 = x2 - x1;
        double d1 = (f1 - f0) / h1;
        double d2 = (f2 - f1) / h2;
        double a = (d2 - d1) / (h2 + h1);
        double b = a * h2 + d2;
        double c = f2;

        double disc = b * b - 4.0 * a * c;
        if (disc < 0.0) disc = 0.0;
        double sq = sqrt(disc);

        double denom = (fabs(b + sq) > fabs(b - sq)) ? (b + sq) : (b - sq);
        if (fabs(denom) < 1e-30) break;

        double dx = -2.0 * c / denom;
        double x3 = x2 + dx;
        double f3 = f(x3, ctx);

        if (fabs(f3) < tol || fabs(dx) < tol) {
            x2 = x3;
            break;
        }

        x0 = x1; f0 = f1;
        x1 = x2; f1 = f2;
        x2 = x3; f2 = f3;
    }
    if (iters_out) *iters_out = iter;
    return x2;
}

/* ================================================================== */
/*  11. Inverse Quadratic Interpolation                                */
/* ================================================================== */

double hala_root_iqi(hala_func f, double x0, double x1, double x2,
                     double tol, int maxiter, void *ctx, int *iters_out)
{
    double f0 = f(x0, ctx);
    double f1 = f(x1, ctx);
    double f2 = f(x2, ctx);
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        /* Inverse quadratic interpolation */
        double L0 = x0 * f1 * f2 / ((f0 - f1) * (f0 - f2));
        double L1 = x1 * f0 * f2 / ((f1 - f0) * (f1 - f2));
        double L2 = x2 * f0 * f1 / ((f2 - f0) * (f2 - f1));
        double x3 = L0 + L1 + L2;
        double f3 = f(x3, ctx);

        if (fabs(f3) < tol || fabs(x3 - x2) < tol) {
            x2 = x3;
            break;
        }

        x0 = x1; f0 = f1;
        x1 = x2; f1 = f2;
        x2 = x3; f2 = f3;
    }
    if (iters_out) *iters_out = iter;
    return x2;
}

/* ================================================================== */
/*  12. Dekker's Method                                                */
/* ================================================================== */

double hala_root_dekker(hala_func f, double a, double b, double tol,
                        int maxiter, void *ctx, int *iters_out)
{
    double fa = f(a, ctx);
    double fb = f(b, ctx);
    if (fa * fb > 0.0) return NAN;

    if (fabs(fa) < fabs(fb)) {
        double tmp = a; a = b; b = tmp;
        tmp = fa; fa = fb; fb = tmp;
    }

    double c = a, fc = fa;
    double d = b;
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        if (fabs(fb) < tol || fabs(b - a) < tol) break;

        double s;
        if (fabs(fa - fc) > 1e-30 && fabs(fb - fc) > 1e-30) {
            /* Secant step */
            s = b - fb * (b - a) / (fb - fa);
        } else {
            s = 0.5 * (a + b);
        }

        /* Check if s is between (3a+b)/4 and b */
        double lo = fmin(0.75 * a + 0.25 * b, b);
        double hi = fmax(0.75 * a + 0.25 * b, b);
        if (s < lo || s > hi) s = 0.5 * (a + b);

        double fs = f(s, ctx);
        d = c; c = b; fc = fb;

        if (fa * fs < 0.0) { b = s; fb = fs; }
        else { a = s; fa = fs; }

        if (fabs(fa) < fabs(fb)) {
            double tmp = a; a = b; b = tmp;
            tmp = fa; fa = fb; fb = tmp;
        }
    }
    if (iters_out) *iters_out = iter;
    return b;
}

/* ================================================================== */
/*  13. Chandrupatla's Method                                          */
/* ================================================================== */

double hala_root_chandrupatla(hala_func f, double a, double b, double tol,
                              int maxiter, void *ctx, int *iters_out)
{
    double fa = f(a, ctx);
    double fb = f(b, ctx);
    if (fa * fb > 0.0) return NAN;

    double c = a, fc = fa;
    double t = 0.5;
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        double xt = a + t * (b - a);
        double ft = f(xt, ctx);

        if (fabs(ft) < tol || fabs(b - a) < tol) {
            b = xt;
            break;
        }

        if (ft * fa < 0.0) {
            c = b; fc = fb;
            b = xt; fb = ft;
        } else {
            c = a; fc = fa;
            a = xt; fa = ft;
        }

        /* Decide between bisection and IQI */
        double xi = (a - b) / (c - b);
        double phi = (fa - fb) / (fc - fb);

        if (1.0 - sqrt(1.0 - xi) < phi && phi < sqrt(xi)) {
            /* Inverse quadratic interpolation */
            double A = fa / (fc - fa);
            double B = fb / (fc - fb);
            t = A * B + (1.0 - B) * A * (1.0 - A) / (1.0 - 2.0 * B);
            if (t < 0.01) t = 0.01;
            if (t > 0.99) t = 0.99;
        } else {
            t = 0.5;
        }
    }
    if (iters_out) *iters_out = iter;
    return b;
}

/* ================================================================== */
/*  14. Aberth-Ehrlich Method (all polynomial roots simultaneously)    */
/* ================================================================== */

/* Evaluate polynomial: coeffs[0] + coeffs[1]*x + ... + coeffs[n]*x^n */
static double poly_eval(const double *coeffs, int degree, double x)
{
    double result = coeffs[degree];
    for (int i = degree - 1; i >= 0; --i)
        result = result * x + coeffs[i];
    return result;
}

/* Evaluate polynomial derivative */
static double poly_eval_deriv(const double *coeffs, int degree, double x)
{
    double result = (double)degree * coeffs[degree];
    for (int i = degree - 1; i >= 1; --i)
        result = result * x + (double)i * coeffs[i];
    return result;
}

/* Durand-Kerner method for all real roots of a polynomial */
int hala_poly_roots_dk(const double *coeffs, int degree, double *roots_re,
                       double *roots_im, double tol, int maxiter)
{
    /* Initialize roots on a circle */
    double r = 1.0 + fabs(coeffs[degree - 1] / coeffs[degree]);
    for (int i = 0; i < degree; ++i) {
        double angle = 2.0 * M_PI * (double)i / (double)degree + 0.4;
        roots_re[i] = r * cos(angle);
        roots_im[i] = r * sin(angle);
    }

    /* Iterate */
    for (int iter = 0; iter < maxiter; ++iter) {
        double max_change = 0.0;

        for (int i = 0; i < degree; ++i) {
            /* Evaluate p(z_i) using Horner's in complex arithmetic */
            double pr = coeffs[degree], pi_val = 0.0;
            for (int k = degree - 1; k >= 0; --k) {
                double new_r = pr * roots_re[i] - pi_val * roots_im[i] + coeffs[k];
                double new_i = pr * roots_im[i] + pi_val * roots_re[i];
                pr = new_r;
                pi_val = new_i;
            }

            /* Compute product of (z_i - z_j) for j != i */
            double dr = 1.0, di = 0.0;
            for (int j = 0; j < degree; ++j) {
                if (j == i) continue;
                double diffr = roots_re[i] - roots_re[j];
                double diffi = roots_im[i] - roots_im[j];
                double new_dr = dr * diffr - di * diffi;
                double new_di = dr * diffi + di * diffr;
                dr = new_dr;
                di = new_di;
            }

            /* delta = p(z_i) / prod(z_i - z_j) */
            double denom = dr * dr + di * di;
            if (denom < 1e-60) continue;
            double delta_r = (pr * dr + pi_val * di) / denom;
            double delta_i = (pi_val * dr - pr * di) / denom;

            roots_re[i] -= delta_r;
            roots_im[i] -= delta_i;

            double change = sqrt(delta_r * delta_r + delta_i * delta_i);
            if (change > max_change) max_change = change;
        }

        if (max_change < tol) return iter + 1;
    }
    return maxiter;
}

/* ================================================================== */
/*  15. Quadratic formula (real roots)                                 */
/* ================================================================== */

int hala_quadratic_roots(double a, double b, double c,
                         double *x1, double *x2)
{
    if (fabs(a) < 1e-30) {
        if (fabs(b) < 1e-30) return 0;
        *x1 = *x2 = -c / b;
        return 1;
    }
    double disc = b * b - 4.0 * a * c;
    if (disc < 0.0) return 0;
    double sq = sqrt(disc);
    /* Numerically stable formula */
    double q = -0.5 * (b + ((b >= 0.0) ? sq : -sq));
    *x1 = q / a;
    *x2 = c / q;
    return (disc == 0.0) ? 1 : 2;
}

/* ================================================================== */
/*  16. Cubic roots (Cardano's formula, real roots)                    */
/* ================================================================== */

int hala_cubic_roots(double a, double b, double c, double d,
                     double *roots)
{
    if (fabs(a) < 1e-30) {
        double x1, x2;
        int n = hala_quadratic_roots(b, c, d, &x1, &x2);
        if (n >= 1) roots[0] = x1;
        if (n >= 2) roots[1] = x2;
        return n;
    }

    /* Normalize: x^3 + px + q = 0 via substitution */
    double b_a = b / a, c_a = c / a, d_a = d / a;
    double p = c_a - b_a * b_a / 3.0;
    double q = 2.0 * b_a * b_a * b_a / 27.0 - b_a * c_a / 3.0 + d_a;
    double disc = q * q / 4.0 + p * p * p / 27.0;

    if (disc > 1e-12) {
        /* One real root */
        double sq = sqrt(disc);
        double u = cbrt(-q / 2.0 + sq);
        double v = cbrt(-q / 2.0 - sq);
        roots[0] = u + v - b_a / 3.0;
        return 1;
    } else if (disc < -1e-12) {
        /* Three real roots (casus irreducibilis) */
        double r = sqrt(-p * p * p / 27.0);
        double theta = acos(-q / (2.0 * r));
        double m = 2.0 * cbrt(r);
        roots[0] = m * cos(theta / 3.0) - b_a / 3.0;
        roots[1] = m * cos((theta + 2.0 * M_PI) / 3.0) - b_a / 3.0;
        roots[2] = m * cos((theta + 4.0 * M_PI) / 3.0) - b_a / 3.0;
        return 3;
    } else {
        /* Double or triple root */
        double u = cbrt(-q / 2.0);
        roots[0] = 2.0 * u - b_a / 3.0;
        roots[1] = -u - b_a / 3.0;
        return 2;
    }
}

/* ================================================================== */
/*  17. Newton's Method for 2D systems                                 */
/* ================================================================== */

int hala_root_newton2d(hala_func2d_x fx, hala_func2d_y fy,
                       double x0, double y0, double tol, int maxiter,
                       double *xout, double *yout, void *ctx)
{
    double x = x0, y = y0;
    double h = 1e-7;
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        double fxv = fx(x, y, ctx);
        double fyv = fy(x, y, ctx);

        if (fabs(fxv) < tol && fabs(fyv) < tol) break;

        /* Numerical Jacobian */
        double dfdx_x = (fx(x + h, y, ctx) - fx(x - h, y, ctx)) / (2.0 * h);
        double dfdy_x = (fx(x, y + h, ctx) - fx(x, y - h, ctx)) / (2.0 * h);
        double dfdx_y = (fy(x + h, y, ctx) - fy(x - h, y, ctx)) / (2.0 * h);
        double dfdy_y = (fy(x, y + h, ctx) - fy(x, y - h, ctx)) / (2.0 * h);

        /* Solve 2x2 linear system: J * [dx, dy]' = -[fx, fy]' */
        double det = dfdx_x * dfdy_y - dfdy_x * dfdx_y;
        if (fabs(det) < 1e-30) break;

        double dx = -(dfdy_y * fxv - dfdy_x * fyv) / det;
        double dy = -(dfdx_x * fyv - dfdx_y * fxv) / det;

        x += dx;
        y += dy;

        if (fabs(dx) < tol && fabs(dy) < tol) break;
    }

    *xout = x;
    *yout = y;
    return iter;
}

/* ================================================================== */
/*  18. Bracket search: find interval [a,b] containing a root         */
/* ================================================================== */

int hala_bracket_root(hala_func f, double x0, double *a, double *b,
                      double factor, int maxiter, void *ctx)
{
    *a = x0 - 1.0;
    *b = x0 + 1.0;
    double fa = f(*a, ctx);
    double fb = f(*b, ctx);

    for (int i = 0; i < maxiter; ++i) {
        if (fa * fb < 0.0) return 1; /* Found bracket */
        if (fabs(fa) < fabs(fb)) {
            *a -= factor * (*b - *a);
            fa = f(*a, ctx);
        } else {
            *b += factor * (*b - *a);
            fb = f(*b, ctx);
        }
    }
    return 0; /* Failed to bracket */
}

/* ================================================================== */
/*  19. Multiple root finder (deflation)                               */
/* ================================================================== */

int hala_find_all_roots(hala_func f, double a, double b, double step,
                        double tol, int maxiter, double *roots,
                        int max_roots, void *ctx)
{
    int nroots = 0;
    double x = a;

    while (x < b && nroots < max_roots) {
        double x1 = x + step;
        if (x1 > b) x1 = b;

        double fa = f(x, ctx);
        double fb = f(x1, ctx);

        if (fa * fb <= 0.0) {
            /* Sign change detected, refine with Brent */
            int iters;
            double root = hala_root_brent_internal(f, x, x1, tol, maxiter, ctx, &iters);

            /* Check it's not a duplicate */
            int dup = 0;
            for (int i = 0; i < nroots; ++i) {
                if (fabs(root - roots[i]) < 10.0 * tol) { dup = 1; break; }
            }
            if (!dup) roots[nroots++] = root;
        }
        x = x1;
    }
    return nroots;
}

/* ================================================================== */
/*  20. Householder's Method (4th order convergence)                   */
/* ================================================================== */

double hala_root_householder(hala_func f, hala_func df, hala_func d2f,
                             double x0, double tol, int maxiter,
                             void *ctx, int *iters_out)
{
    double x = x0;
    int iter = 0;
    for (iter = 0; iter < maxiter; ++iter) {
        double fx = f(x, ctx);
        double dfx = df(x, ctx);
        double d2fx = d2f(x, ctx);
        if (fabs(dfx) < 1e-30) break;

        double ratio = fx / dfx;
        double correction = 1.0 + 0.5 * ratio * d2fx / dfx;
        if (fabs(correction) < 1e-30) break;

        double dx = ratio / correction;
        x -= dx;
        if (fabs(dx) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* ================================================================== */
/*  21. Laguerre's Method (for polynomials)                            */
/* ================================================================== */

double hala_root_laguerre(const double *coeffs, int degree, double x0,
                          double tol, int maxiter, int *iters_out)
{
    double x = x0;
    int n = degree;
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        double p = poly_eval(coeffs, degree, x);
        if (fabs(p) < tol) break;

        double dp = poly_eval_deriv(coeffs, degree, x);

        /* Second derivative */
        double d2p = 0.0;
        for (int i = 2; i <= degree; ++i)
            d2p = d2p * x + (double)(i) * (double)(i - 1) * coeffs[i];
        /* Recompute properly with Horner */
        d2p = 0.0;
        for (int i = degree; i >= 2; --i)
            d2p = d2p * x + (double)i * (double)(i - 1) * coeffs[i];

        double G = dp / p;
        double H = G * G - d2p / p;
        double sq = sqrt(fabs((double)(n - 1) * ((double)n * H - G * G)));

        double denom = (fabs(G + sq) > fabs(G - sq)) ? (G + sq) : (G - sq);
        if (fabs(denom) < 1e-30) break;

        double a_val = (double)n / denom;
        x -= a_val;
        if (fabs(a_val) < tol) break;
    }
    if (iters_out) *iters_out = iter;
    return x;
}

/* ================================================================== */
/*  22. Companion matrix eigenvalue method for polynomial roots        */
/*      (simplified: uses power iteration for dominant root)           */
/* ================================================================== */

double hala_poly_dominant_root(const double *coeffs, int degree,
                               double tol, int maxiter)
{
    /* Use Laguerre from a good starting point */
    double x0 = -coeffs[degree - 1] / ((double)degree * coeffs[degree]);
    int iters;
    return hala_root_laguerre(coeffs, degree, x0, tol, maxiter, &iters);
}

/* ================================================================== */
/*  23. Polynomial evaluation utilities                                */
/* ================================================================== */

static double hala_poly_eval_internal(const double *coeffs, int degree, double x)
{
    return poly_eval(coeffs, degree, x);
}

static double hala_poly_eval_deriv_internal(const double *coeffs, int degree, double x)
{
    return poly_eval_deriv(coeffs, degree, x);
}

/* Evaluate polynomial and its derivative simultaneously (Horner) */
static void hala_poly_eval_both_internal(const double *coeffs, int degree, double x,
                                         double *val, double *dval)
{
    double p = coeffs[degree];
    double dp = 0.0;
    for (int i = degree - 1; i >= 0; --i) {
        dp = dp * x + p;
        p = p * x + coeffs[i];
    }
    *val = p;
    *dval = dp;
}

/* Deflate polynomial by removing root r: p(x) / (x - r) */
void hala_poly_deflate(const double *coeffs, int degree, double root,
                       double *result)
{
    result[degree - 1] = coeffs[degree];
    for (int i = degree - 2; i >= 0; --i)
        result[i] = coeffs[i + 1] + root * result[i + 1];
}

/* ================================================================== */
/*  24. Convergence acceleration: Aitken's delta-squared               */
/* ================================================================== */

double hala_aitken_accelerate(double x0, double x1, double x2)
{
    double denom = x2 - 2.0 * x1 + x0;
    if (fabs(denom) < 1e-30) return x2;
    return x0 - (x1 - x0) * (x1 - x0) / denom;
}

/* ================================================================== */
/*  25. Wegstein's Method                                              */
/* ================================================================== */

double hala_root_wegstein(hala_func g, double x0, double tol,
                          int maxiter, void *ctx, int *iters_out)
{
    double x = x0;
    double gx = g(x, ctx);
    int iter = 0;

    for (iter = 0; iter < maxiter; ++iter) {
        double x_new = gx;
        double gx_new = g(x_new, ctx);

        /* Wegstein acceleration */
        double dg = gx_new - gx;
        double dx = x_new - x;
        double q = (fabs(dx) < 1e-30) ? 0.0 : dg / dx;

        /* Clamp q to avoid divergence */
        if (q > 0.9) q = 0.9;
        if (q < -5.0) q = -5.0;

        double x_acc = (q * x - gx) / (q - 1.0);

        if (fabs(x_acc - x_new) < tol) { x = x_acc; break; }

        x = x_new;
        gx = gx_new;
    }
    if (iters_out) *iters_out = iter;
    return x;
}
