/**
 * hala_finance_options.c -- HaLa C core: Options pricing and Greeks
 *
 * Pure C11, self-contained, no external dependencies.
 * Covers: Black-Scholes pricing, full Greeks surface, binomial trees (CRR/JR),
 * implied volatility (Newton-Raphson), Monte Carlo (European/Asian),
 * barrier options, digital options.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_memory.h"
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "../include/hala_finance.h"

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

#ifndef M_SQRT2PI
#define M_SQRT2PI 2.50662827463100050242
#endif

/* ================================================================== */
/*  Internal helpers: normal distribution functions                     */
/* ================================================================== */

static double _norm_pdf(double x)
{
    return exp(-0.5 * x * x) / M_SQRT2PI;
}

static double _norm_cdf(double x)
{
    /* Abramowitz & Stegun rational approximation */
    int neg = (x < 0.0);
    if (neg) x = -x;
    double t = 1.0 / (1.0 + 0.2316419 * x);
    double t2 = t * t, t3 = t2 * t, t4 = t3 * t, t5 = t4 * t;
    double y = 1.0 - _norm_pdf(x) * (0.319381530 * t
                                     - 0.356563782 * t2
                                     + 1.781477937 * t3
                                     - 1.821255978 * t4
                                     + 1.330274429 * t5);
    return neg ? (1.0 - y) : y;
}

static double _norm_ppf(double p)
{
    /* Rational approximation for the inverse normal CDF (Peter Acklam) */
    if (p <= 0.0) return -INFINITY;
    if (p >= 1.0) return  INFINITY;
    if (p == 0.5) return  0.0;

    static const double a[] = {
        -3.969683028665376e+01,  2.209460984245205e+02,
        -2.759285104469687e+02,  1.383577518672690e+02,
        -3.066479806614716e+01,  2.506628277459239e+00
    };
    static const double b[] = {
        -5.447609879822406e+01,  1.615858368580409e+02,
        -1.556989798598866e+02,  6.680131188771972e+01,
        -1.328068155288572e+01
    };
    static const double c[] = {
        -7.784894002430293e-03, -3.223964580411365e-01,
        -2.400758277161838e+00, -2.549732539343734e+00,
         4.374664141464968e+00,  2.938163982698783e+00
    };
    static const double d[] = {
         7.784695709041462e-03,  3.224671290700398e-01,
         2.445134137142996e+00,  3.754408661907416e+00
    };

    double q, r;
    if (p < 0.02425) {
        q = sqrt(-2.0 * log(p));
        return (((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
                ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0);
    } else if (p <= 0.97575) {
        q = p - 0.5;
        r = q * q;
        return (((((a[0]*r+a[1])*r+a[2])*r+a[3])*r+a[4])*r+a[5]) * q /
               (((((b[0]*r+b[1])*r+b[2])*r+b[3])*r+b[4])*r+1.0);
    } else {
        q = sqrt(-2.0 * log(1.0 - p));
        return -(((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5]) /
                 ((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.0);
    }
}

/* ================================================================== */
/*  Internal helpers: xorshift64 PRNG + Box-Muller                     */
/* ================================================================== */

typedef struct {
    uint64_t state;
} xorshift64_t;

static void xorshift64_seed(xorshift64_t *rng, uint64_t seed)
{
    rng->state = seed ? seed : 0x853C49E6748FEA9BULL;
}

static uint64_t xorshift64_next(xorshift64_t *rng)
{
    uint64_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng->state = x;
    return x;
}

static double xorshift64_uniform(xorshift64_t *rng)
{
    return (double)(xorshift64_next(rng) >> 11) / (double)(1ULL << 53);
}

static double xorshift64_normal(xorshift64_t *rng)
{
    /* Box-Muller transform */
    double u1 = xorshift64_uniform(rng);
    double u2 = xorshift64_uniform(rng);
    if (u1 < 1e-30) u1 = 1e-30;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* ================================================================== */
/*  SECTION 1: Black-Scholes core                                      */
/* ================================================================== */

void hala_fin_bs_d1_d2(double S, double K, double T, double r,
                        double sigma, double q, double *d1, double *d2)
{
    double vol_sqrt_t = sigma * sqrt(T);
    if (vol_sqrt_t < 1e-15) vol_sqrt_t = 1e-15;
    *d1 = (log(S / K) + (r - q + 0.5 * sigma * sigma) * T) / vol_sqrt_t;
    *d2 = *d1 - vol_sqrt_t;
}

double hala_fin_bs_price(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    if (T <= 0.0) {
        /* At expiry: intrinsic value */
        double intrinsic = is_call ? (S - K) : (K - S);
        return intrinsic > 0.0 ? intrinsic : 0.0;
    }
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double disc  = exp(-r * T);
    double div_f = exp(-q * T);
    if (is_call) {
        return S * div_f * _norm_cdf(d1) - K * disc * _norm_cdf(d2);
    } else {
        return K * disc * _norm_cdf(-d2) - S * div_f * _norm_cdf(-d1);
    }
}

/* ================================================================== */
/*  SECTION 2: Greeks                                                   */
/* ================================================================== */

double hala_fin_bs_delta(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double div_f = exp(-q * T);
    if (is_call) {
        return div_f * _norm_cdf(d1);
    } else {
        return div_f * (_norm_cdf(d1) - 1.0);
    }
}

double hala_fin_bs_gamma(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    (void)is_call; /* gamma is the same for calls and puts */
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double div_f = exp(-q * T);
    return div_f * _norm_pdf(d1) / (S * sigma * sqrt(T));
}

double hala_fin_bs_theta(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double div_f = exp(-q * T);
    double disc  = exp(-r * T);
    double sqrt_t = sqrt(T);
    double term1 = -(S * div_f * _norm_pdf(d1) * sigma) / (2.0 * sqrt_t);
    if (is_call) {
        return term1 - r * K * disc * _norm_cdf(d2)
                     + q * S * div_f * _norm_cdf(d1);
    } else {
        return term1 + r * K * disc * _norm_cdf(-d2)
                     - q * S * div_f * _norm_cdf(-d1);
    }
}

double hala_fin_bs_vega(double S, double K, double T, double r,
                        double sigma, double q, int is_call)
{
    (void)is_call; /* vega is the same for calls and puts */
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double div_f = exp(-q * T);
    return S * div_f * _norm_pdf(d1) * sqrt(T);
}

double hala_fin_bs_rho(double S, double K, double T, double r,
                       double sigma, double q, int is_call)
{
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double disc = exp(-r * T);
    if (is_call) {
        return K * T * disc * _norm_cdf(d2);
    } else {
        return -K * T * disc * _norm_cdf(-d2);
    }
}

double hala_fin_bs_vanna(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    /* Vanna = d(delta)/d(sigma) = d(vega)/d(S) */
    (void)is_call;
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double div_f = exp(-q * T);
    return -div_f * _norm_pdf(d1) * d2 / sigma;
}

double hala_fin_bs_volga(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    /* Volga (vomma) = d(vega)/d(sigma) */
    (void)is_call;
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double v = hala_fin_bs_vega(S, K, T, r, sigma, q, is_call);
    return v * d1 * d2 / sigma;
}

double hala_fin_bs_charm(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    /* Charm = d(delta)/d(T), also called delta decay */
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double div_f = exp(-q * T);
    double sqrt_t = sqrt(T);
    double pdf_d1 = _norm_pdf(d1);
    double charm_common = div_f * pdf_d1 *
        (2.0 * (r - q) * T - d2 * sigma * sqrt_t) /
        (2.0 * T * sigma * sqrt_t);
    if (is_call) {
        return q * div_f * _norm_cdf(d1) - charm_common;
    } else {
        return q * div_f * (_norm_cdf(d1) - 1.0) - charm_common;
    }
}

double hala_fin_bs_speed(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    /* Speed = d(gamma)/d(S) */
    (void)is_call;
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double g = hala_fin_bs_gamma(S, K, T, r, sigma, q, is_call);
    double vol_sqrt_t = sigma * sqrt(T);
    return -(g / S) * (d1 / vol_sqrt_t + 1.0);
}

double hala_fin_bs_color(double S, double K, double T, double r,
                         double sigma, double q, int is_call)
{
    /* Color = d(gamma)/d(T), also called gamma decay */
    (void)is_call;
    if (T <= 0.0) return 0.0;
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double div_f = exp(-q * T);
    double sqrt_t = sqrt(T);
    double vol_sqrt_t = sigma * sqrt_t;
    double pdf_d1 = _norm_pdf(d1);
    return -div_f * pdf_d1 / (2.0 * S * T * vol_sqrt_t) *
           (2.0 * q * T + 1.0 +
            d1 * (2.0 * (r - q) * T - d2 * vol_sqrt_t) / (vol_sqrt_t));
}

/* ================================================================== */
/*  SECTION 3: Binomial trees                                          */
/* ================================================================== */

double hala_fin_binomial_crr(double S, double K, double T, double r,
                             double sigma, double q, int n_steps,
                             int is_call, int is_american)
{
    if (n_steps <= 0) n_steps = 100;
    double dt = T / n_steps;
    double u  = exp(sigma * sqrt(dt));
    double d  = 1.0 / u;
    double df = exp(-r * dt);
    double p  = (exp((r - q) * dt) - d) / (u - d);

    /* Allocate terminal payoffs */
    double *prices = (double *)malloc((size_t)(n_steps + 1) * sizeof(double));
    if (!prices) return -1.0;

    /* Terminal node payoffs */
    for (int i = 0; i <= n_steps; i++) {
        double ST = S * pow(u, n_steps - 2 * i);
        prices[i] = is_call ? fmax(ST - K, 0.0) : fmax(K - ST, 0.0);
    }

    /* Backward induction */
    for (int step = n_steps - 1; step >= 0; step--) {
        for (int i = 0; i <= step; i++) {
            prices[i] = df * (p * prices[i] + (1.0 - p) * prices[i + 1]);
            if (is_american) {
                double Si = S * pow(u, step - 2 * i);
                double exercise = is_call ? fmax(Si - K, 0.0) : fmax(K - Si, 0.0);
                if (exercise > prices[i]) prices[i] = exercise;
            }
        }
    }

    double result = prices[0];
    free(prices);
    return result;
}

double hala_fin_binomial_jr(double S, double K, double T, double r,
                            double sigma, double q, int n_steps,
                            int is_call, int is_american)
{
    /* Jarrow-Rudd (equal probability) binomial tree */
    if (n_steps <= 0) n_steps = 100;
    double dt = T / n_steps;
    double nu = r - q - 0.5 * sigma * sigma;
    double u  = exp(nu * dt + sigma * sqrt(dt));
    double d  = exp(nu * dt - sigma * sqrt(dt));
    double df = exp(-r * dt);
    double p  = 0.5;

    double *prices = (double *)malloc((size_t)(n_steps + 1) * sizeof(double));
    if (!prices) return -1.0;

    for (int i = 0; i <= n_steps; i++) {
        double ST = S * pow(u, n_steps - i) * pow(d, i);
        prices[i] = is_call ? fmax(ST - K, 0.0) : fmax(K - ST, 0.0);
    }

    for (int step = n_steps - 1; step >= 0; step--) {
        for (int i = 0; i <= step; i++) {
            prices[i] = df * (p * prices[i] + (1.0 - p) * prices[i + 1]);
            if (is_american) {
                double Si = S * pow(u, step - i) * pow(d, i);
                double exercise = is_call ? fmax(Si - K, 0.0) : fmax(K - Si, 0.0);
                if (exercise > prices[i]) prices[i] = exercise;
            }
        }
    }

    double result = prices[0];
    free(prices);
    return result;
}

/* ================================================================== */
/*  SECTION 4: Implied volatility (Newton-Raphson on BS price)         */
/* ================================================================== */

double hala_fin_implied_vol(double market_price, double S, double K,
                            double T, double r, double q, int is_call,
                            double tol, int max_iter)
{
    if (tol <= 0.0) tol = 1e-8;
    if (max_iter <= 0) max_iter = 100;

    /* Initial guess via Brenner-Subrahmanyam approximation */
    double sigma = sqrt(2.0 * M_PI / T) * market_price / S;
    if (sigma < 0.01) sigma = 0.20;
    if (sigma > 5.0)  sigma = 0.50;

    for (int i = 0; i < max_iter; i++) {
        double price = hala_fin_bs_price(S, K, T, r, sigma, q, is_call);
        double vega  = hala_fin_bs_vega(S, K, T, r, sigma, q, is_call);
        double diff  = price - market_price;

        if (fabs(diff) < tol) return sigma;

        /* Guard against near-zero vega */
        if (fabs(vega) < 1e-15) {
            /* Fall back to bisection step */
            sigma *= (diff > 0.0) ? 0.8 : 1.2;
            continue;
        }

        double step = diff / vega;
        sigma -= step;

        /* Clamp to reasonable range */
        if (sigma < 1e-6) sigma = 1e-6;
        if (sigma > 10.0)  sigma = 10.0;
    }

    return sigma; /* best estimate after max_iter */
}

/* ================================================================== */
/*  SECTION 5: Monte Carlo pricing                                     */
/* ================================================================== */

double hala_fin_mc_european(double S, double K, double T, double r,
                            double sigma, double q, int n_paths,
                            int n_steps, int is_call, uint64_t seed)
{
    if (n_paths <= 0) n_paths = 100000;
    if (n_steps <= 0) n_steps = 1;

    xorshift64_t rng;
    xorshift64_seed(&rng, seed);

    double dt   = T / n_steps;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol   = sigma * sqrt(dt);
    double disc  = exp(-r * T);
    double sum   = 0.0;

    for (int i = 0; i < n_paths; i++) {
        double log_S = log(S);
        for (int j = 0; j < n_steps; j++) {
            log_S += drift + vol * xorshift64_normal(&rng);
        }
        double ST = exp(log_S);
        double payoff = is_call ? fmax(ST - K, 0.0) : fmax(K - ST, 0.0);
        sum += payoff;
    }

    return disc * sum / n_paths;
}

double hala_fin_mc_asian(double S, double K, double T, double r,
                         double sigma, double q, int n_paths,
                         int n_steps, int is_call, uint64_t seed)
{
    /* Arithmetic average Asian option (fixed strike) */
    if (n_paths <= 0) n_paths = 100000;
    if (n_steps <= 0) n_steps = 252;

    xorshift64_t rng;
    xorshift64_seed(&rng, seed);

    double dt    = T / n_steps;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol   = sigma * sqrt(dt);
    double disc  = exp(-r * T);
    double sum   = 0.0;

    for (int i = 0; i < n_paths; i++) {
        double log_S   = log(S);
        double avg_sum = 0.0;
        for (int j = 0; j < n_steps; j++) {
            log_S += drift + vol * xorshift64_normal(&rng);
            avg_sum += exp(log_S);
        }
        double avg = avg_sum / n_steps;
        double payoff = is_call ? fmax(avg - K, 0.0) : fmax(K - avg, 0.0);
        sum += payoff;
    }

    return disc * sum / n_paths;
}

/* ================================================================== */
/*  SECTION 6: Barrier option (Monte Carlo)                            */
/* ================================================================== */

double hala_fin_barrier_option(double S, double K, double T, double r,
                               double sigma, double q, double barrier,
                               int is_call, int is_up, int is_knock_in,
                               int n_paths, uint64_t seed)
{
    if (n_paths <= 0) n_paths = 100000;
    int n_steps = 252;

    xorshift64_t rng;
    xorshift64_seed(&rng, seed);

    double dt    = T / n_steps;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol   = sigma * sqrt(dt);
    double disc  = exp(-r * T);
    double sum   = 0.0;

    for (int i = 0; i < n_paths; i++) {
        double log_S = log(S);
        int barrier_hit = 0;

        for (int j = 0; j < n_steps; j++) {
            log_S += drift + vol * xorshift64_normal(&rng);
            double St = exp(log_S);
            if (is_up && St >= barrier)  barrier_hit = 1;
            if (!is_up && St <= barrier) barrier_hit = 1;
        }

        double ST = exp(log_S);
        double payoff = is_call ? fmax(ST - K, 0.0) : fmax(K - ST, 0.0);

        if (is_knock_in) {
            /* Knock-in: payoff only if barrier was hit */
            sum += barrier_hit ? payoff : 0.0;
        } else {
            /* Knock-out: payoff only if barrier was NOT hit */
            sum += barrier_hit ? 0.0 : payoff;
        }
    }

    return disc * sum / n_paths;
}

/* ================================================================== */
/*  SECTION 7: Digital (binary) option                                 */
/* ================================================================== */

double hala_fin_digital_option(double S, double K, double T, double r,
                               double sigma, double q, int is_call)
{
    /* Cash-or-nothing digital option paying 1 unit if in-the-money */
    if (T <= 0.0) {
        if (is_call) return (S > K) ? exp(-r * T) : 0.0;
        else         return (S < K) ? exp(-r * T) : 0.0;
    }
    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);
    double disc = exp(-r * T);
    if (is_call) {
        return disc * _norm_cdf(d2);
    } else {
        return disc * _norm_cdf(-d2);
    }
}
