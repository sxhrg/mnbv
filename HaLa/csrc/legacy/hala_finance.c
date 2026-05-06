/**
 * hala_finance.c -- HaLa C core: Financial computing library
 *
 * Pure C11, self-contained, no external dependencies.
 * Covers: time value of money, bond pricing, options pricing (Black-Scholes,
 * binomial, Monte Carlo, Greeks), portfolio optimization, risk metrics,
 * fixed income analytics, stochastic models, technical indicators,
 * credit risk, and numerical methods for finance.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_memory.h"
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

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
/*  Internal helpers                                                   */
/* ================================================================== */

static double norm_pdf(double x)
{
    return exp(-0.5 * x * x) / M_SQRT2PI;
}

static double norm_cdf(double x)
{
    int sign = 1;
    if (x < 0.0) { sign = -1; x = -x; }
    double t = 1.0 / (1.0 + 0.2316419 * x);
    double t2 = t * t, t3 = t2 * t, t4 = t3 * t, t5 = t4 * t;
    double y = 1.0 - norm_pdf(x) * (0.319381530 * t
                                    - 0.356563782 * t2
                                    + 1.781477937 * t3
                                    - 1.821255978 * t4
                                    + 1.330274429 * t5);
    return (sign == 1) ? y : 1.0 - y;
}

static double norm_inv(double p)
{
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

static uint64_t hala_rng_state = 0x853C49E6748FEA9BULL;

static double hala_rand_uniform(void)
{
    hala_rng_state = hala_rng_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)(hala_rng_state >> 11) / (double)(1ULL << 53);
}

static double hala_rand_normal(void)
{
    double u1 = hala_rand_uniform();
    double u2 = hala_rand_uniform();
    if (u1 < 1e-30) u1 = 1e-30;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static void hala_rng_seed(uint64_t seed)
{
    hala_rng_state = seed;
}

/* ================================================================== */
/*  SECTION 1: Time Value of Money                                     */
/* ================================================================== */

double hala_pv(double fv, double rate, double periods)
{
    return fv / pow(1.0 + rate, periods);
}

double hala_fv(double pv, double rate, double periods)
{
    return pv * pow(1.0 + rate, periods);
}

double hala_pv_annuity(double pmt, double rate, double periods)
{
    if (fabs(rate) < 1e-15) return pmt * periods;
    return pmt * (1.0 - pow(1.0 + rate, -periods)) / rate;
}

double hala_fv_annuity(double pmt, double rate, double periods)
{
    if (fabs(rate) < 1e-15) return pmt * periods;
    return pmt * (pow(1.0 + rate, periods) - 1.0) / rate;
}

double hala_pv_annuity_due(double pmt, double rate, double periods)
{
    return hala_pv_annuity(pmt, rate, periods) * (1.0 + rate);
}

double hala_fv_annuity_due(double pmt, double rate, double periods)
{
    return hala_fv_annuity(pmt, rate, periods) * (1.0 + rate);
}

double hala_pv_growing_annuity(double pmt, double rate, double growth, double periods)
{
    if (fabs(rate - growth) < 1e-15) return pmt * periods / (1.0 + rate);
    return pmt / (rate - growth) * (1.0 - pow((1.0 + growth) / (1.0 + rate), periods));
}

double hala_pv_perpetuity(double pmt, double rate)
{
    if (fabs(rate) < 1e-15) return INFINITY;
    return pmt / rate;
}

double hala_pv_growing_perpetuity(double pmt, double rate, double growth)
{
    if (rate <= growth) return INFINITY;
    return pmt / (rate - growth);
}

double hala_npv(const double *cashflows, int n, double rate)
{
    double npv = 0.0;
    for (int i = 0; i < n; ++i)
        npv += cashflows[i] / pow(1.0 + rate, (double)i);
    return npv;
}

double hala_irr(const double *cashflows, int n, double guess)
{
    double r = guess;
    for (int iter = 0; iter < 200; ++iter) {
        double f = 0.0, df = 0.0;
        for (int i = 0; i < n; ++i) {
            double disc = pow(1.0 + r, (double)i);
            f += cashflows[i] / disc;
            if (i > 0) df -= (double)i * cashflows[i] / (disc * (1.0 + r));
        }
        if (fabs(df) < 1e-30) break;
        double dr = f / df;
        r -= dr;
        if (fabs(dr) < 1e-12) break;
    }
    return r;
}

double hala_mirr(const double *cashflows, int n, double finance_rate, double reinvest_rate)
{
    double pv_neg = 0.0, fv_pos = 0.0;
    for (int i = 0; i < n; ++i) {
        if (cashflows[i] < 0.0)
            pv_neg += cashflows[i] / pow(1.0 + finance_rate, (double)i);
        else
            fv_pos += cashflows[i] * pow(1.0 + reinvest_rate, (double)(n - 1 - i));
    }
    if (fabs(pv_neg) < 1e-30) return NAN;
    return pow(-fv_pos / pv_neg, 1.0 / (double)(n - 1)) - 1.0;
}

/* ================================================================== */
/*  SECTION 2: Bond Pricing                                            */
/* ================================================================== */

double hala_bond_price(double face, double coupon_rate, double ytm,
                       int periods, int freq)
{
    double c = face * coupon_rate / (double)freq;
    double y = ytm / (double)freq;
    int n = periods * freq;
    double price = 0.0;
    for (int i = 1; i <= n; ++i)
        price += c / pow(1.0 + y, (double)i);
    price += face / pow(1.0 + y, (double)n);
    return price;
}

double hala_bond_ytm(double price, double face, double coupon_rate,
                     int periods, int freq, double guess)
{
    double ytm = guess;
    for (int iter = 0; iter < 200; ++iter) {
        double p = hala_bond_price(face, coupon_rate, ytm, periods, freq);
        double h = 1e-7;
        double p2 = hala_bond_price(face, coupon_rate, ytm + h, periods, freq);
        double dp = (p2 - p) / h;
        if (fabs(dp) < 1e-30) break;
        double dy = (p - price) / dp;
        ytm -= dy;
        if (fabs(dy) < 1e-12) break;
    }
    return ytm;
}

double hala_bond_duration(double face, double coupon_rate, double ytm,
                          int periods, int freq)
{
    double c = face * coupon_rate / (double)freq;
    double y = ytm / (double)freq;
    int n = periods * freq;
    double price = 0.0, dur = 0.0;
    for (int i = 1; i <= n; ++i) {
        double pv = c / pow(1.0 + y, (double)i);
        price += pv;
        dur += (double)i * pv;
    }
    double pv_face = face / pow(1.0 + y, (double)n);
    price += pv_face;
    dur += (double)n * pv_face;
    return dur / (price * (double)freq);
}

double hala_bond_mod_duration(double face, double coupon_rate, double ytm,
                              int periods, int freq)
{
    return hala_bond_duration(face, coupon_rate, ytm, periods, freq) /
           (1.0 + ytm / (double)freq);
}

double hala_bond_convexity(double face, double coupon_rate, double ytm,
                           int periods, int freq)
{
    double c = face * coupon_rate / (double)freq;
    double y = ytm / (double)freq;
    int n = periods * freq;
    double price = 0.0, conv = 0.0;
    for (int i = 1; i <= n; ++i) {
        double pv = c / pow(1.0 + y, (double)i);
        price += pv;
        conv += (double)i * ((double)i + 1.0) * pv;
    }
    double pv_face = face / pow(1.0 + y, (double)n);
    price += pv_face;
    conv += (double)n * ((double)n + 1.0) * pv_face;
    return conv / (price * (1.0 + y) * (1.0 + y) * (double)(freq * freq));
}

double hala_bond_accrued_interest(double face, double coupon_rate, int freq,
                                  int days_since, int days_in_period)
{
    return face * coupon_rate / (double)freq * (double)days_since / (double)days_in_period;
}

double hala_zero_bond_price(double face, double rate, double maturity)
{
    return face * exp(-rate * maturity);
}

/* ================================================================== */
/*  SECTION 3: Black-Scholes Options Pricing & Greeks                  */
/* ================================================================== */

/* d1 and d2 helper */
static double bs_d1(double S, double K, double r, double q, double sigma, double T)
{
    return (log(S / K) + (r - q + 0.5 * sigma * sigma) * T) / (sigma * sqrt(T));
}

static double bs_d2(double S, double K, double r, double q, double sigma, double T)
{
    return bs_d1(S, K, r, q, sigma, T) - sigma * sqrt(T);
}

/* European call price */
double hala_bs_call(double S, double K, double r, double q, double sigma, double T)
{
    if (T <= 0.0) return fmax(S - K, 0.0);
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double d2 = d1 - sigma * sqrt(T);
    return S * exp(-q * T) * norm_cdf(d1) - K * exp(-r * T) * norm_cdf(d2);
}

/* European put price */
double hala_bs_put(double S, double K, double r, double q, double sigma, double T)
{
    if (T <= 0.0) return fmax(K - S, 0.0);
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double d2 = d1 - sigma * sqrt(T);
    return K * exp(-r * T) * norm_cdf(-d2) - S * exp(-q * T) * norm_cdf(-d1);
}

/* Delta */
double hala_bs_delta_call(double S, double K, double r, double q, double sigma, double T)
{
    return exp(-q * T) * norm_cdf(bs_d1(S, K, r, q, sigma, T));
}

double hala_bs_delta_put(double S, double K, double r, double q, double sigma, double T)
{
    return exp(-q * T) * (norm_cdf(bs_d1(S, K, r, q, sigma, T)) - 1.0);
}

/* Gamma (same for call and put) */
double hala_bs_gamma(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    return exp(-q * T) * norm_pdf(d1) / (S * sigma * sqrt(T));
}

/* Vega (same for call and put) */
double hala_bs_vega(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    return S * exp(-q * T) * norm_pdf(d1) * sqrt(T);
}

/* Theta */
double hala_bs_theta_call(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double d2 = d1 - sigma * sqrt(T);
    double t1 = -S * exp(-q * T) * norm_pdf(d1) * sigma / (2.0 * sqrt(T));
    double t2 = q * S * exp(-q * T) * norm_cdf(d1);
    double t3 = -r * K * exp(-r * T) * norm_cdf(d2);
    return t1 - t2 + t3;  /* Note: negative theta is typical */
}

double hala_bs_theta_put(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double d2 = d1 - sigma * sqrt(T);
    double t1 = -S * exp(-q * T) * norm_pdf(d1) * sigma / (2.0 * sqrt(T));
    double t2 = -q * S * exp(-q * T) * norm_cdf(-d1);
    double t3 = r * K * exp(-r * T) * norm_cdf(-d2);
    return t1 + t2 + t3;
}

/* Rho */
double hala_bs_rho_call(double S, double K, double r, double q, double sigma, double T)
{
    double d2 = bs_d2(S, K, r, q, sigma, T);
    return K * T * exp(-r * T) * norm_cdf(d2);
}

double hala_bs_rho_put(double S, double K, double r, double q, double sigma, double T)
{
    double d2 = bs_d2(S, K, r, q, sigma, T);
    return -K * T * exp(-r * T) * norm_cdf(-d2);
}

/* Vanna: d(delta)/d(sigma) */
double hala_bs_vanna(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double d2 = d1 - sigma * sqrt(T);
    return -exp(-q * T) * norm_pdf(d1) * d2 / sigma;
}

/* Volga (Vomma): d(vega)/d(sigma) */
double hala_bs_volga(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double d2 = d1 - sigma * sqrt(T);
    return hala_bs_vega(S, K, r, q, sigma, T) * d1 * d2 / sigma;
}

/* Charm: d(delta)/d(T) */
double hala_bs_charm_call(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double d2 = d1 - sigma * sqrt(T);
    double sqrtT = sqrt(T);
    return -exp(-q * T) * (norm_pdf(d1) * (2.0 * (r - q) * T - d2 * sigma * sqrtT)
           / (2.0 * T * sigma * sqrtT) + q * norm_cdf(d1));
}

/* Speed: d(gamma)/d(S) */
double hala_bs_speed(double S, double K, double r, double q, double sigma, double T)
{
    double d1 = bs_d1(S, K, r, q, sigma, T);
    double gamma = hala_bs_gamma(S, K, r, q, sigma, T);
    return -gamma / S * (d1 / (sigma * sqrt(T)) + 1.0);
}

/* ================================================================== */
/*  SECTION 4: Implied Volatility (Newton-Raphson)                     */
/* ================================================================== */

double hala_implied_vol_call(double price, double S, double K, double r,
                             double q, double T, double guess)
{
    double sigma = guess;
    for (int i = 0; i < 100; ++i) {
        double p = hala_bs_call(S, K, r, q, sigma, T);
        double v = hala_bs_vega(S, K, r, q, sigma, T);
        if (fabs(v) < 1e-30) break;
        double ds = (p - price) / v;
        sigma -= ds;
        if (sigma < 1e-6) sigma = 1e-6;
        if (fabs(ds) < 1e-10) break;
    }
    return sigma;
}

double hala_implied_vol_put(double price, double S, double K, double r,
                            double q, double T, double guess)
{
    double sigma = guess;
    for (int i = 0; i < 100; ++i) {
        double p = hala_bs_put(S, K, r, q, sigma, T);
        double v = hala_bs_vega(S, K, r, q, sigma, T);
        if (fabs(v) < 1e-30) break;
        double ds = (p - price) / v;
        sigma -= ds;
        if (sigma < 1e-6) sigma = 1e-6;
        if (fabs(ds) < 1e-10) break;
    }
    return sigma;
}

/* ================================================================== */
/*  SECTION 5: Binomial Options Pricing (CRR)                          */
/* ================================================================== */

double hala_binomial_european_call(double S, double K, double r, double sigma,
                                   double T, int steps)
{
    double dt = T / (double)steps;
    double u = exp(sigma * sqrt(dt));
    double d = 1.0 / u;
    double p = (exp(r * dt) - d) / (u - d);
    double disc = exp(-r * dt);

    /* Allocate terminal payoffs */
    double *prices = (double *)malloc((steps + 1) * sizeof(double));
    if (!prices) return NAN;

    for (int i = 0; i <= steps; ++i) {
        double ST = S * pow(u, steps - 2 * i);
        prices[i] = fmax(ST - K, 0.0);
    }

    /* Backward induction */
    for (int j = steps - 1; j >= 0; --j)
        for (int i = 0; i <= j; ++i)
            prices[i] = disc * (p * prices[i] + (1.0 - p) * prices[i + 1]);

    double result = prices[0];
    free(prices);
    return result;
}

double hala_binomial_european_put(double S, double K, double r, double sigma,
                                  double T, int steps)
{
    double dt = T / (double)steps;
    double u = exp(sigma * sqrt(dt));
    double d = 1.0 / u;
    double p = (exp(r * dt) - d) / (u - d);
    double disc = exp(-r * dt);

    double *prices = (double *)malloc((steps + 1) * sizeof(double));
    if (!prices) return NAN;

    for (int i = 0; i <= steps; ++i) {
        double ST = S * pow(u, steps - 2 * i);
        prices[i] = fmax(K - ST, 0.0);
    }

    for (int j = steps - 1; j >= 0; --j)
        for (int i = 0; i <= j; ++i)
            prices[i] = disc * (p * prices[i] + (1.0 - p) * prices[i + 1]);

    double result = prices[0];
    free(prices);
    return result;
}

double hala_binomial_american_call(double S, double K, double r, double sigma,
                                   double T, int steps)
{
    double dt = T / (double)steps;
    double u = exp(sigma * sqrt(dt));
    double d = 1.0 / u;
    double p = (exp(r * dt) - d) / (u - d);
    double disc = exp(-r * dt);

    double *prices = (double *)malloc((steps + 1) * sizeof(double));
    double *spot = (double *)malloc((steps + 1) * sizeof(double));
    if (!prices || !spot) { free(prices); free(spot); return NAN; }

    for (int i = 0; i <= steps; ++i) {
        spot[i] = S * pow(u, steps - 2 * i);
        prices[i] = fmax(spot[i] - K, 0.0);
    }

    for (int j = steps - 1; j >= 0; --j) {
        for (int i = 0; i <= j; ++i) {
            spot[i] = S * pow(u, j - 2 * i);
            double hold = disc * (p * prices[i] + (1.0 - p) * prices[i + 1]);
            double exercise = fmax(spot[i] - K, 0.0);
            prices[i] = fmax(hold, exercise);
        }
    }

    double result = prices[0];
    free(prices);
    free(spot);
    return result;
}

double hala_binomial_american_put(double S, double K, double r, double sigma,
                                  double T, int steps)
{
    double dt = T / (double)steps;
    double u = exp(sigma * sqrt(dt));
    double d = 1.0 / u;
    double p = (exp(r * dt) - d) / (u - d);
    double disc = exp(-r * dt);

    double *prices = (double *)malloc((steps + 1) * sizeof(double));
    double *spot = (double *)malloc((steps + 1) * sizeof(double));
    if (!prices || !spot) { free(prices); free(spot); return NAN; }

    for (int i = 0; i <= steps; ++i) {
        spot[i] = S * pow(u, steps - 2 * i);
        prices[i] = fmax(K - spot[i], 0.0);
    }

    for (int j = steps - 1; j >= 0; --j) {
        for (int i = 0; i <= j; ++i) {
            spot[i] = S * pow(u, j - 2 * i);
            double hold = disc * (p * prices[i] + (1.0 - p) * prices[i + 1]);
            double exercise = fmax(K - spot[i], 0.0);
            prices[i] = fmax(hold, exercise);
        }
    }

    double result = prices[0];
    free(prices);
    free(spot);
    return result;
}

/* ================================================================== */
/*  SECTION 6: Monte Carlo Options Pricing                             */
/* ================================================================== */

double hala_mc_european_call(double S, double K, double r, double q,
                             double sigma, double T, int npaths, uint64_t seed)
{
    hala_rng_seed(seed);
    double sum = 0.0;
    double drift = (r - q - 0.5 * sigma * sigma) * T;
    double vol = sigma * sqrt(T);

    for (int i = 0; i < npaths; ++i) {
        double z = hala_rand_normal();
        double ST = S * exp(drift + vol * z);
        double payoff = fmax(ST - K, 0.0);
        sum += payoff;
    }
    return exp(-r * T) * sum / (double)npaths;
}

double hala_mc_european_put(double S, double K, double r, double q,
                            double sigma, double T, int npaths, uint64_t seed)
{
    hala_rng_seed(seed);
    double sum = 0.0;
    double drift = (r - q - 0.5 * sigma * sigma) * T;
    double vol = sigma * sqrt(T);

    for (int i = 0; i < npaths; ++i) {
        double z = hala_rand_normal();
        double ST = S * exp(drift + vol * z);
        double payoff = fmax(K - ST, 0.0);
        sum += payoff;
    }
    return exp(-r * T) * sum / (double)npaths;
}

/* Monte Carlo with antithetic variates for variance reduction */
double hala_mc_call_antithetic(double S, double K, double r, double q,
                               double sigma, double T, int npaths, uint64_t seed)
{
    hala_rng_seed(seed);
    double sum = 0.0;
    double drift = (r - q - 0.5 * sigma * sigma) * T;
    double vol = sigma * sqrt(T);

    for (int i = 0; i < npaths / 2; ++i) {
        double z = hala_rand_normal();
        double ST1 = S * exp(drift + vol * z);
        double ST2 = S * exp(drift - vol * z);
        sum += 0.5 * (fmax(ST1 - K, 0.0) + fmax(ST2 - K, 0.0));
    }
    return exp(-r * T) * sum / (double)(npaths / 2);
}

/* Asian option (arithmetic average, MC) */
double hala_mc_asian_call(double S, double K, double r, double q,
                          double sigma, double T, int nsteps, int npaths, uint64_t seed)
{
    hala_rng_seed(seed);
    double dt = T / (double)nsteps;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol = sigma * sqrt(dt);
    double sum = 0.0;

    for (int p = 0; p < npaths; ++p) {
        double St = S;
        double avg = 0.0;
        for (int j = 0; j < nsteps; ++j) {
            St *= exp(drift + vol * hala_rand_normal());
            avg += St;
        }
        avg /= (double)nsteps;
        sum += fmax(avg - K, 0.0);
    }
    return exp(-r * T) * sum / (double)npaths;
}

/* Barrier option: down-and-out call (MC) */
double hala_mc_barrier_dao_call(double S, double K, double r, double q,
                                double sigma, double T, double barrier,
                                int nsteps, int npaths, uint64_t seed)
{
    hala_rng_seed(seed);
    double dt = T / (double)nsteps;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol = sigma * sqrt(dt);
    double sum = 0.0;

    for (int p = 0; p < npaths; ++p) {
        double St = S;
        int knocked = 0;
        for (int j = 0; j < nsteps; ++j) {
            St *= exp(drift + vol * hala_rand_normal());
            if (St <= barrier) { knocked = 1; break; }
        }
        if (!knocked) sum += fmax(St - K, 0.0);
    }
    return exp(-r * T) * sum / (double)npaths;
}

/* ================================================================== */
/*  SECTION 7: Risk Metrics                                            */
/* ================================================================== */

/* Value at Risk (historical, sorted returns) */
double hala_var_historical(const double *returns, int n, double confidence)
{
    /* Copy and sort */
    double *sorted = (double *)malloc(n * sizeof(double));
    if (!sorted) return NAN;
    memcpy(sorted, returns, n * sizeof(double));

    /* Simple insertion sort for moderate n */
    for (int i = 1; i < n; ++i) {
        double key = sorted[i];
        int j = i - 1;
        while (j >= 0 && sorted[j] > key) {
            sorted[j + 1] = sorted[j];
            --j;
        }
        sorted[j + 1] = key;
    }

    int idx = (int)((1.0 - confidence) * (double)n);
    if (idx < 0) idx = 0;
    if (idx >= n) idx = n - 1;
    double var = -sorted[idx];
    free(sorted);
    return var;
}

/* Parametric VaR (normal distribution) */
double hala_var_parametric(double mean, double stddev, double confidence)
{
    return -(mean + stddev * norm_inv(1.0 - confidence));
}

/* Conditional VaR (Expected Shortfall) - historical */
double hala_cvar_historical(const double *returns, int n, double confidence)
{
    double *sorted = (double *)malloc(n * sizeof(double));
    if (!sorted) return NAN;
    memcpy(sorted, returns, n * sizeof(double));

    for (int i = 1; i < n; ++i) {
        double key = sorted[i];
        int j = i - 1;
        while (j >= 0 && sorted[j] > key) {
            sorted[j + 1] = sorted[j];
            --j;
        }
        sorted[j + 1] = key;
    }

    int cutoff = (int)((1.0 - confidence) * (double)n);
    if (cutoff < 1) cutoff = 1;
    double sum = 0.0;
    for (int i = 0; i < cutoff; ++i)
        sum += sorted[i];
    free(sorted);
    return -sum / (double)cutoff;
}

/* Sharpe ratio */
double hala_sharpe_ratio(double ret_portfolio, double ret_riskfree, double stddev)
{
    if (fabs(stddev) < 1e-30) return NAN;
    return (ret_portfolio - ret_riskfree) / stddev;
}

/* Sortino ratio */
double hala_sortino_ratio(double ret_portfolio, double ret_riskfree,
                          const double *returns, int n)
{
    double sum_sq = 0.0;
    int count = 0;
    for (int i = 0; i < n; ++i) {
        double excess = returns[i] - ret_riskfree;
        if (excess < 0.0) {
            sum_sq += excess * excess;
            ++count;
        }
    }
    if (count == 0) return INFINITY;
    double downside_dev = sqrt(sum_sq / (double)n);
    if (fabs(downside_dev) < 1e-30) return NAN;
    return (ret_portfolio - ret_riskfree) / downside_dev;
}

/* Treynor ratio */
double hala_treynor_ratio(double ret_portfolio, double ret_riskfree, double beta)
{
    if (fabs(beta) < 1e-30) return NAN;
    return (ret_portfolio - ret_riskfree) / beta;
}

/* Maximum drawdown */
double hala_max_drawdown(const double *prices, int n)
{
    double peak = prices[0];
    double max_dd = 0.0;
    for (int i = 1; i < n; ++i) {
        if (prices[i] > peak) peak = prices[i];
        double dd = (peak - prices[i]) / peak;
        if (dd > max_dd) max_dd = dd;
    }
    return max_dd;
}

/* Calmar ratio */
double hala_calmar_ratio(double annual_return, const double *prices, int n)
{
    double mdd = hala_max_drawdown(prices, n);
    if (fabs(mdd) < 1e-30) return NAN;
    return annual_return / mdd;
}

/* Information ratio */
double hala_information_ratio(const double *returns, const double *benchmark,
                              int n)
{
    double sum_diff = 0.0, sum_diff2 = 0.0;
    for (int i = 0; i < n; ++i) {
        double d = returns[i] - benchmark[i];
        sum_diff += d;
        sum_diff2 += d * d;
    }
    double mean_diff = sum_diff / (double)n;
    double var_diff = sum_diff2 / (double)n - mean_diff * mean_diff;
    if (var_diff < 1e-30) return NAN;
    return mean_diff / sqrt(var_diff);
}

/* ================================================================== */
/*  SECTION 8: Portfolio Analytics                                     */
/* ================================================================== */

/* Portfolio return: w' * r */
double hala_portfolio_return(const double *weights, const double *returns, int n)
{
    double ret = 0.0;
    for (int i = 0; i < n; ++i)
        ret += weights[i] * returns[i];
    return ret;
}

/* Portfolio variance: w' * Cov * w */
double hala_portfolio_variance(const double *weights, const double *cov, int n)
{
    double var = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            var += weights[i] * weights[j] * cov[i * n + j];
    return var;
}

/* Portfolio volatility */
double hala_portfolio_volatility(const double *weights, const double *cov, int n)
{
    return sqrt(hala_portfolio_variance(weights, cov, n));
}

/* Internal portfolio beta helper kept private to avoid clashing with hala_beta(a, b). */
static double hala_portfolio_beta(const double *asset_returns, const double *market_returns, int n)
{
    double sum_a = 0.0, sum_m = 0.0;
    for (int i = 0; i < n; ++i) {
        sum_a += asset_returns[i];
        sum_m += market_returns[i];
    }
    double mean_a = sum_a / (double)n;
    double mean_m = sum_m / (double)n;

    double cov = 0.0, var_m = 0.0;
    for (int i = 0; i < n; ++i) {
        double da = asset_returns[i] - mean_a;
        double dm = market_returns[i] - mean_m;
        cov += da * dm;
        var_m += dm * dm;
    }
    if (fabs(var_m) < 1e-30) return NAN;
    return cov / var_m;
}

/* Correlation between two return series */
double hala_correlation(const double *x, const double *y, int n)
{
    double sx = 0.0, sy = 0.0, sxx = 0.0, syy = 0.0, sxy = 0.0;
    for (int i = 0; i < n; ++i) {
        sx += x[i]; sy += y[i];
        sxx += x[i] * x[i]; syy += y[i] * y[i];
        sxy += x[i] * y[i];
    }
    double num = (double)n * sxy - sx * sy;
    double den = sqrt(((double)n * sxx - sx * sx) * ((double)n * syy - sy * sy));
    if (fabs(den) < 1e-30) return NAN;
    return num / den;
}

/* Covariance matrix from returns (n_assets x n_obs) row-major */
void hala_covariance_matrix(const double *returns, int n_assets, int n_obs,
                            double *cov_out)
{
    double *means = (double *)malloc(n_assets * sizeof(double));
    if (!means) return;

    for (int i = 0; i < n_assets; ++i) {
        double s = 0.0;
        for (int t = 0; t < n_obs; ++t)
            s += returns[i * n_obs + t];
        means[i] = s / (double)n_obs;
    }

    for (int i = 0; i < n_assets; ++i) {
        for (int j = i; j < n_assets; ++j) {
            double s = 0.0;
            for (int t = 0; t < n_obs; ++t)
                s += (returns[i * n_obs + t] - means[i]) *
                     (returns[j * n_obs + t] - means[j]);
            cov_out[i * n_assets + j] = s / (double)(n_obs - 1);
            cov_out[j * n_assets + i] = cov_out[i * n_assets + j];
        }
    }
    free(means);
}

/* ================================================================== */
/*  SECTION 9: Yield Curve & Fixed Income                              */
/* ================================================================== */

/* Bootstrap zero rates from par yields (simple annual compounding) */
void hala_bootstrap_zeros(const double *par_yields, double *zero_rates,
                          int n_maturities)
{
    for (int i = 0; i < n_maturities; ++i) {
        double c = par_yields[i];
        double sum = 0.0;
        for (int j = 0; j < i; ++j)
            sum += c / pow(1.0 + zero_rates[j], (double)(j + 1));
        /* (1 + c) / (1 + z_i)^(i+1) = 1 - sum */
        double rhs = 1.0 - sum;
        if (rhs <= 0.0) { zero_rates[i] = NAN; continue; }
        zero_rates[i] = pow((1.0 + c) / rhs, 1.0 / (double)(i + 1)) - 1.0;
    }
}

/* Forward rate from zero rates: f(t1, t2) */
double hala_forward_rate(double z1, double t1, double z2, double t2)
{
    if (t2 <= t1) return NAN;
    return (z2 * t2 - z1 * t1) / (t2 - t1);
}

/* Instantaneous forward rate (continuous compounding) */
double hala_inst_forward_rate(double z1, double t1, double z2, double t2)
{
    if (fabs(t2 - t1) < 1e-15) return NAN;
    return (z2 * t2 - z1 * t1) / (t2 - t1);
}

/* Discount factor from continuously compounded rate */
double hala_discount_factor(double rate, double t)
{
    return exp(-rate * t);
}

/* Swap rate (fixed-for-floating, annual payments) */
double hala_swap_rate(const double *discount_factors, int n)
{
    if (n < 1) return NAN;
    double sum_df = 0.0;
    for (int i = 0; i < n; ++i)
        sum_df += discount_factors[i];
    if (fabs(sum_df) < 1e-30) return NAN;
    return (1.0 - discount_factors[n - 1]) / sum_df;
}

/* DV01 (dollar value of a basis point) */
double hala_dv01(double face, double coupon_rate, double ytm, int periods, int freq)
{
    double p1 = hala_bond_price(face, coupon_rate, ytm - 0.0001, periods, freq);
    double p2 = hala_bond_price(face, coupon_rate, ytm + 0.0001, periods, freq);
    return (p1 - p2) / 2.0;
}

/* Key rate duration (bump one maturity point) */
double hala_key_rate_duration(double face, double coupon_rate, double ytm,
                              int periods, int freq, double bump)
{
    double p0 = hala_bond_price(face, coupon_rate, ytm, periods, freq);
    double p_up = hala_bond_price(face, coupon_rate, ytm + bump, periods, freq);
    double p_dn = hala_bond_price(face, coupon_rate, ytm - bump, periods, freq);
    return (p_dn - p_up) / (2.0 * bump * p0);
}

/* ================================================================== */
/*  SECTION 10: Credit Risk                                            */
/* ================================================================== */

/* Merton model: probability of default */
double hala_merton_pd(double V, double D, double r, double sigma_v, double T)
{
    double d2 = (log(V / D) + (r - 0.5 * sigma_v * sigma_v) * T) /
                (sigma_v * sqrt(T));
    return norm_cdf(-d2);
}

/* Merton model: equity value */
double hala_merton_equity(double V, double D, double r, double sigma_v, double T)
{
    double d1 = (log(V / D) + (r + 0.5 * sigma_v * sigma_v) * T) /
                (sigma_v * sqrt(T));
    double d2 = d1 - sigma_v * sqrt(T);
    return V * norm_cdf(d1) - D * exp(-r * T) * norm_cdf(d2);
}

/* Credit spread from PD (risk-neutral) */
double hala_credit_spread(double pd, double lgd, double T)
{
    if (T <= 0.0 || pd <= 0.0) return 0.0;
    if (pd >= 1.0) return INFINITY;
    return -log(1.0 - pd * lgd) / T;
}

/* Expected loss */
double hala_expected_loss(double pd, double lgd, double ead)
{
    return pd * lgd * ead;
}

/* Altman Z-score */
double hala_altman_z(double wc_ta, double re_ta, double ebit_ta,
                     double mv_eq_bv_debt, double sales_ta)
{
    return 1.2 * wc_ta + 1.4 * re_ta + 3.3 * ebit_ta +
           0.6 * mv_eq_bv_debt + 1.0 * sales_ta;
}

/* Transition probability (simple Markov, one step) */
void hala_credit_transition(const double *trans_matrix, const double *state,
                            double *next_state, int n_states)
{
    for (int j = 0; j < n_states; ++j) {
        next_state[j] = 0.0;
        for (int i = 0; i < n_states; ++i)
            next_state[j] += state[i] * trans_matrix[i * n_states + j];
    }
}

/* ================================================================== */
/*  SECTION 11: Stochastic Models                                      */
/* ================================================================== */

/* Geometric Brownian Motion path simulation */
void hala_gbm_path(double S0, double mu, double sigma, double T,
                   int nsteps, double *path, uint64_t seed)
{
    hala_rng_seed(seed);
    double dt = T / (double)nsteps;
    double drift = (mu - 0.5 * sigma * sigma) * dt;
    double vol = sigma * sqrt(dt);

    path[0] = S0;
    for (int i = 1; i <= nsteps; ++i)
        path[i] = path[i - 1] * exp(drift + vol * hala_rand_normal());
}

/* Ornstein-Uhlenbeck (Vasicek) path */
void hala_ou_path(double x0, double theta, double mu, double sigma,
                  double T, int nsteps, double *path, uint64_t seed)
{
    hala_rng_seed(seed);
    double dt = T / (double)nsteps;
    double sqdt = sqrt(dt);

    path[0] = x0;
    for (int i = 1; i <= nsteps; ++i) {
        double dx = theta * (mu - path[i - 1]) * dt + sigma * sqdt * hala_rand_normal();
        path[i] = path[i - 1] + dx;
    }
}

/* CIR (Cox-Ingersoll-Ross) path */
void hala_cir_path(double r0, double kappa, double theta, double sigma,
                   double T, int nsteps, double *path, uint64_t seed)
{
    hala_rng_seed(seed);
    double dt = T / (double)nsteps;
    double sqdt = sqrt(dt);

    path[0] = r0;
    for (int i = 1; i <= nsteps; ++i) {
        double r = path[i - 1];
        if (r < 0.0) r = 0.0;
        double dr = kappa * (theta - r) * dt + sigma * sqrt(r) * sqdt * hala_rand_normal();
        path[i] = fmax(r + dr, 0.0);
    }
}

/* Heston stochastic volatility path */
void hala_heston_path(double S0, double v0, double r, double kappa,
                      double theta, double sigma_v, double rho,
                      double T, int nsteps, double *s_path, double *v_path,
                      uint64_t seed)
{
    hala_rng_seed(seed);
    double dt = T / (double)nsteps;
    double sqdt = sqrt(dt);

    s_path[0] = S0;
    v_path[0] = v0;

    for (int i = 1; i <= nsteps; ++i) {
        double z1 = hala_rand_normal();
        double z2 = rho * z1 + sqrt(1.0 - rho * rho) * hala_rand_normal();

        double v = fmax(v_path[i - 1], 0.0);
        double sv = sqrt(v);

        v_path[i] = v + kappa * (theta - v) * dt + sigma_v * sv * sqdt * z2;
        if (v_path[i] < 0.0) v_path[i] = fabs(v_path[i]); /* reflection */

        double lnS = log(s_path[i - 1]) + (r - 0.5 * v) * dt + sv * sqdt * z1;
        s_path[i] = exp(lnS);
    }
}

/* Jump-diffusion (Merton) path */
void hala_jump_diffusion_path(double S0, double mu, double sigma,
                              double lambda, double jump_mean, double jump_vol,
                              double T, int nsteps, double *path, uint64_t seed)
{
    hala_rng_seed(seed);
    double dt = T / (double)nsteps;
    double drift = (mu - 0.5 * sigma * sigma - lambda * (exp(jump_mean + 0.5 * jump_vol * jump_vol) - 1.0)) * dt;
    double vol = sigma * sqrt(dt);

    path[0] = S0;
    for (int i = 1; i <= nsteps; ++i) {
        double dW = vol * hala_rand_normal();
        /* Poisson jump: approximate with Bernoulli for small dt */
        double jump = 0.0;
        if (hala_rand_uniform() < lambda * dt)
            jump = jump_mean + jump_vol * hala_rand_normal();
        path[i] = path[i - 1] * exp(drift + dW + jump);
    }
}

/* Vasicek bond price (closed form) */
double hala_vasicek_bond(double r0, double kappa, double theta, double sigma, double T)
{
    double B = (1.0 - exp(-kappa * T)) / kappa;
    double A = exp((theta - sigma * sigma / (2.0 * kappa * kappa)) * (B - T)
               - sigma * sigma * B * B / (4.0 * kappa));
    return A * exp(-B * r0);
}

/* CIR bond price (closed form) */
double hala_cir_bond(double r0, double kappa, double theta, double sigma, double T)
{
    double h = sqrt(kappa * kappa + 2.0 * sigma * sigma);
    double num = 2.0 * h * exp((kappa + h) * T / 2.0);
    double den = 2.0 * h + (kappa + h) * (exp(h * T) - 1.0);
    double A = pow(num / den, 2.0 * kappa * theta / (sigma * sigma));
    double B = 2.0 * (exp(h * T) - 1.0) / den;
    return A * exp(-B * r0);
}

/* ================================================================== */
/*  SECTION 12: Technical Indicators                                   */
/* ================================================================== */

/* Simple Moving Average */
void hala_sma(const double *prices, int n, int period, double *out)
{
    for (int i = 0; i < n; ++i) {
        if (i < period - 1) {
            out[i] = NAN;
        } else {
            double sum = 0.0;
            for (int j = i - period + 1; j <= i; ++j)
                sum += prices[j];
            out[i] = sum / (double)period;
        }
    }
}

/* Exponential Moving Average */
void hala_ema(const double *prices, int n, int period, double *out)
{
    double alpha = 2.0 / ((double)period + 1.0);
    out[0] = prices[0];
    for (int i = 1; i < n; ++i)
        out[i] = alpha * prices[i] + (1.0 - alpha) * out[i - 1];
}

/* Weighted Moving Average */
void hala_wma(const double *prices, int n, int period, double *out)
{
    double denom = (double)(period * (period + 1)) / 2.0;
    for (int i = 0; i < n; ++i) {
        if (i < period - 1) {
            out[i] = NAN;
        } else {
            double sum = 0.0;
            for (int j = 0; j < period; ++j)
                sum += (double)(j + 1) * prices[i - period + 1 + j];
            out[i] = sum / denom;
        }
    }
}

/* Relative Strength Index */
void hala_rsi(const double *prices, int n, int period, double *out)
{
    if (n < period + 1) return;

    double avg_gain = 0.0, avg_loss = 0.0;
    for (int i = 1; i <= period; ++i) {
        double change = prices[i] - prices[i - 1];
        if (change > 0.0) avg_gain += change;
        else avg_loss -= change;
    }
    avg_gain /= (double)period;
    avg_loss /= (double)period;

    for (int i = 0; i < period; ++i) out[i] = NAN;

    if (fabs(avg_loss) < 1e-30)
        out[period] = 100.0;
    else
        out[period] = 100.0 - 100.0 / (1.0 + avg_gain / avg_loss);

    for (int i = period + 1; i < n; ++i) {
        double change = prices[i] - prices[i - 1];
        double gain = (change > 0.0) ? change : 0.0;
        double loss = (change < 0.0) ? -change : 0.0;
        avg_gain = (avg_gain * (double)(period - 1) + gain) / (double)period;
        avg_loss = (avg_loss * (double)(period - 1) + loss) / (double)period;
        if (fabs(avg_loss) < 1e-30)
            out[i] = 100.0;
        else
            out[i] = 100.0 - 100.0 / (1.0 + avg_gain / avg_loss);
    }
}

/* MACD (Moving Average Convergence Divergence) */
void hala_macd(const double *prices, int n, int fast, int slow, int signal_period,
               double *macd_line, double *signal_line, double *histogram)
{
    double *ema_fast = (double *)malloc(n * sizeof(double));
    double *ema_slow = (double *)malloc(n * sizeof(double));
    if (!ema_fast || !ema_slow) { free(ema_fast); free(ema_slow); return; }

    hala_ema(prices, n, fast, ema_fast);
    hala_ema(prices, n, slow, ema_slow);

    for (int i = 0; i < n; ++i)
        macd_line[i] = ema_fast[i] - ema_slow[i];

    hala_ema(macd_line, n, signal_period, signal_line);

    for (int i = 0; i < n; ++i)
        histogram[i] = macd_line[i] - signal_line[i];

    free(ema_fast);
    free(ema_slow);
}

/* Bollinger Bands */
void hala_bollinger_bands(const double *prices, int n, int period, double num_std,
                          double *upper, double *middle, double *lower)
{
    hala_sma(prices, n, period, middle);

    for (int i = 0; i < n; ++i) {
        if (i < period - 1) {
            upper[i] = NAN;
            lower[i] = NAN;
        } else {
            double sum_sq = 0.0;
            for (int j = i - period + 1; j <= i; ++j) {
                double d = prices[j] - middle[i];
                sum_sq += d * d;
            }
            double std = sqrt(sum_sq / (double)period);
            upper[i] = middle[i] + num_std * std;
            lower[i] = middle[i] - num_std * std;
        }
    }
}

/* Average True Range */
void hala_atr(const double *high, const double *low, const double *close,
              int n, int period, double *out)
{
    if (n < 2) return;
    double *tr = (double *)malloc(n * sizeof(double));
    if (!tr) return;

    tr[0] = high[0] - low[0];
    for (int i = 1; i < n; ++i) {
        double hl = high[i] - low[i];
        double hc = fabs(high[i] - close[i - 1]);
        double lc = fabs(low[i] - close[i - 1]);
        tr[i] = fmax(hl, fmax(hc, lc));
    }

    /* First ATR is simple average */
    double sum = 0.0;
    for (int i = 0; i < period && i < n; ++i) sum += tr[i];
    for (int i = 0; i < period - 1 && i < n; ++i) out[i] = NAN;
    if (period - 1 < n) out[period - 1] = sum / (double)period;

    /* Subsequent ATR uses smoothing */
    for (int i = period; i < n; ++i)
        out[i] = (out[i - 1] * (double)(period - 1) + tr[i]) / (double)period;

    free(tr);
}

/* Stochastic Oscillator (%K and %D) */
void hala_stochastic(const double *high, const double *low, const double *close,
                     int n, int k_period, int d_period,
                     double *pct_k, double *pct_d)
{
    for (int i = 0; i < n; ++i) {
        if (i < k_period - 1) {
            pct_k[i] = NAN;
        } else {
            double highest = high[i], lowest = low[i];
            for (int j = i - k_period + 1; j <= i; ++j) {
                if (high[j] > highest) highest = high[j];
                if (low[j] < lowest) lowest = low[j];
            }
            double range = highest - lowest;
            pct_k[i] = (fabs(range) < 1e-30) ? 50.0 :
                        100.0 * (close[i] - lowest) / range;
        }
    }

    /* %D is SMA of %K */
    hala_sma(pct_k, n, d_period, pct_d);
}

/* On-Balance Volume */
void hala_obv(const double *close, const double *volume, int n, double *out)
{
    out[0] = volume[0];
    for (int i = 1; i < n; ++i) {
        if (close[i] > close[i - 1])
            out[i] = out[i - 1] + volume[i];
        else if (close[i] < close[i - 1])
            out[i] = out[i - 1] - volume[i];
        else
            out[i] = out[i - 1];
    }
}

/* ================================================================== */
/*  SECTION 13: Loan & Mortgage Calculations                           */
/* ================================================================== */

/* Monthly payment for a fixed-rate loan */
double hala_loan_payment(double principal, double annual_rate, int months)
{
    double r = annual_rate / 12.0;
    if (fabs(r) < 1e-15) return principal / (double)months;
    return principal * r * pow(1.0 + r, (double)months) /
           (pow(1.0 + r, (double)months) - 1.0);
}

/* Remaining balance after k payments */
double hala_loan_balance(double principal, double annual_rate, int months, int k)
{
    double r = annual_rate / 12.0;
    if (fabs(r) < 1e-15) return principal * (1.0 - (double)k / (double)months);
    double pmt = hala_loan_payment(principal, annual_rate, months);
    return principal * pow(1.0 + r, (double)k) - pmt * (pow(1.0 + r, (double)k) - 1.0) / r;
}

/* Total interest paid over loan life */
double hala_loan_total_interest(double principal, double annual_rate, int months)
{
    double pmt = hala_loan_payment(principal, annual_rate, months);
    return pmt * (double)months - principal;
}

/* Amortization schedule: fills arrays of principal and interest portions */
void hala_amortization(double principal, double annual_rate, int months,
                       double *principal_parts, double *interest_parts)
{
    double r = annual_rate / 12.0;
    double pmt = hala_loan_payment(principal, annual_rate, months);
    double balance = principal;

    for (int i = 0; i < months; ++i) {
        double interest = balance * r;
        double princ = pmt - interest;
        interest_parts[i] = interest;
        principal_parts[i] = princ;
        balance -= princ;
    }
}

/* Effective annual rate from nominal rate */
double hala_ear(double nominal_rate, int compounding_periods)
{
    return pow(1.0 + nominal_rate / (double)compounding_periods,
               (double)compounding_periods) - 1.0;
}

/* Continuous compounding rate */
double hala_continuous_rate(double nominal_rate)
{
    return exp(nominal_rate) - 1.0;
}

/* ================================================================== */
/*  SECTION 14: Depreciation Methods                                   */
/* ================================================================== */

/* Straight-line depreciation per period */
double hala_depreciation_sl(double cost, double salvage, int life)
{
    return (cost - salvage) / (double)life;
}

/* Double declining balance depreciation for period k */
double hala_depreciation_ddb(double cost, double salvage, int life, int period)
{
    double rate = 2.0 / (double)life;
    double book = cost;
    double dep = 0.0;
    for (int i = 1; i <= period; ++i) {
        dep = book * rate;
        if (book - dep < salvage) dep = book - salvage;
        if (dep < 0.0) dep = 0.0;
        book -= dep;
    }
    return dep;
}

/* Sum-of-years-digits depreciation for period k */
double hala_depreciation_syd(double cost, double salvage, int life, int period)
{
    int syd = life * (life + 1) / 2;
    return (cost - salvage) * (double)(life - period + 1) / (double)syd;
}

/* ================================================================== */
/*  SECTION 15: Black-76 (Options on Futures)                          */
/* ================================================================== */

double hala_black76_call(double F, double K, double r, double sigma, double T)
{
    double d1 = (log(F / K) + 0.5 * sigma * sigma * T) / (sigma * sqrt(T));
    double d2 = d1 - sigma * sqrt(T);
    return exp(-r * T) * (F * norm_cdf(d1) - K * norm_cdf(d2));
}

double hala_black76_put(double F, double K, double r, double sigma, double T)
{
    double d1 = (log(F / K) + 0.5 * sigma * sigma * T) / (sigma * sqrt(T));
    double d2 = d1 - sigma * sqrt(T);
    return exp(-r * T) * (K * norm_cdf(-d2) - F * norm_cdf(-d1));
}

/* ================================================================== */
/*  SECTION 16: Bachelier (Normal) Model                               */
/* ================================================================== */

double hala_bachelier_call(double F, double K, double r, double sigma_n, double T)
{
    double d = (F - K) / (sigma_n * sqrt(T));
    return exp(-r * T) * ((F - K) * norm_cdf(d) + sigma_n * sqrt(T) * norm_pdf(d));
}

double hala_bachelier_put(double F, double K, double r, double sigma_n, double T)
{
    double d = (F - K) / (sigma_n * sqrt(T));
    return exp(-r * T) * ((K - F) * norm_cdf(-d) + sigma_n * sqrt(T) * norm_pdf(d));
}

/* ================================================================== */
/*  SECTION 17: Garman-Kohlhagen (FX Options)                          */
/* ================================================================== */

double hala_gk_call(double S, double K, double rd, double rf, double sigma, double T)
{
    return hala_bs_call(S, K, rd, rf, sigma, T);
}

double hala_gk_put(double S, double K, double rd, double rf, double sigma, double T)
{
    return hala_bs_put(S, K, rd, rf, sigma, T);
}

/* ================================================================== */
/*  SECTION 18: Utility Functions                                      */
/* ================================================================== */

/* Continuously compounded return */
double hala_log_return(double p0, double p1)
{
    if (p0 <= 0.0) return NAN;
    return log(p1 / p0);
}

/* Simple return */
double hala_simple_return(double p0, double p1)
{
    if (fabs(p0) < 1e-30) return NAN;
    return (p1 - p0) / p0;
}

/* Annualized return from total return */
double hala_annualized_return(double total_return, double years)
{
    if (years <= 0.0) return NAN;
    return pow(1.0 + total_return, 1.0 / years) - 1.0;
}

/* Annualized volatility from periodic returns */
double hala_annualized_vol(const double *returns, int n, double periods_per_year)
{
    double sum = 0.0, sum2 = 0.0;
    for (int i = 0; i < n; ++i) {
        sum += returns[i];
        sum2 += returns[i] * returns[i];
    }
    double mean = sum / (double)n;
    double var = sum2 / (double)n - mean * mean;
    return sqrt(var * periods_per_year);
}

/* EWMA volatility */
double hala_ewma_vol(const double *returns, int n, double lambda)
{
    double var = returns[0] * returns[0];
    for (int i = 1; i < n; ++i)
        var = lambda * var + (1.0 - lambda) * returns[i] * returns[i];
    return sqrt(var);
}

/* Kelly criterion: optimal fraction */
double hala_kelly(double win_prob, double win_loss_ratio)
{
    return win_prob - (1.0 - win_prob) / win_loss_ratio;
}

/* Compound Annual Growth Rate */
double hala_cagr(double begin_value, double end_value, double years)
{
    if (begin_value <= 0.0 || years <= 0.0) return NAN;
    return pow(end_value / begin_value, 1.0 / years) - 1.0;
}

/* Rule of 72: approximate doubling time */
double hala_rule_of_72(double rate)
{
    if (fabs(rate) < 1e-30) return INFINITY;
    return 72.0 / (rate * 100.0);
}

/* Payback period (simple) */
double hala_payback_period(const double *cashflows, int n)
{
    double cumulative = 0.0;
    for (int i = 0; i < n; ++i) {
        cumulative += cashflows[i];
        if (cumulative >= 0.0) {
            if (i == 0) return 0.0;
            double prev = cumulative - cashflows[i];
            return (double)(i - 1) + (-prev) / cashflows[i];
        }
    }
    return NAN; /* Never pays back */
}

/* Profitability index */
double hala_profitability_index(const double *cashflows, int n, double rate)
{
    double pv_benefits = 0.0;
    for (int i = 1; i < n; ++i)
        pv_benefits += cashflows[i] / pow(1.0 + rate, (double)i);
    if (fabs(cashflows[0]) < 1e-30) return NAN;
    return pv_benefits / (-cashflows[0]);
}
