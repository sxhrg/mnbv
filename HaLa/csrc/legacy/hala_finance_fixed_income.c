/**
 * hala_finance_fixed_income.c -- HaLa C core: Fixed income analytics
 *
 * Pure C11, self-contained, no external dependencies.
 * Covers: bond pricing & yield, duration & convexity, yield curve
 * construction, swap pricing, credit risk, and portfolio analytics.
 *
 * Copyright (c) HaLa Project
 */

#include "../include/hala_finance.h"

#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>

/* ================================================================== */
/*  SECTION 1: Bond Pricing                                            */
/* ================================================================== */

double hala_fin_bond_price(double face, double coupon_rate, double ytm,
                           int n_periods, int freq)
{
    if (freq <= 0) freq = 1;
    double c = face * coupon_rate / freq;
    double y = ytm / freq;
    int total = n_periods * freq;

    if (fabs(y) < 1e-15) {
        return c * total + face;
    }

    double pv_coupons = c * (1.0 - pow(1.0 + y, -total)) / y;
    double pv_face = face / pow(1.0 + y, total);
    return pv_coupons + pv_face;
}

double hala_fin_bond_yield(double price, double face, double coupon_rate,
                           int n_periods, int freq, double tol, int max_iter)
{
    if (freq <= 0) freq = 1;
    double c = face * coupon_rate / freq;
    int total = n_periods * freq;

    /* Initial guess from current yield */
    double ytm = (price > 1e-15) ? (coupon_rate * face / price) : 0.05;

    for (int i = 0; i < max_iter; ++i) {
        double y = ytm / freq;
        double disc = pow(1.0 + y, -total);

        /* Price as function of ytm */
        double p, dp;
        if (fabs(y) < 1e-15) {
            p = c * total + face;
            dp = 0.0;
            for (int t = 1; t <= total; ++t)
                dp -= c * t / freq;
            dp -= face * total / freq;
        } else {
            p = c * (1.0 - disc) / y + face * disc;
            /* dp/d(ytm) via chain rule: dp/dy * dy/d(ytm) = dp/dy * (1/freq) */
            double dp_dy = -c / (y * y) * (1.0 - disc)
                           + c / y * total * disc / (1.0 + y)
                           - face * total * disc / (1.0 + y);
            dp = dp_dy / freq;
        }

        double err = p - price;
        if (fabs(err) < tol) break;
        if (fabs(dp) < 1e-30) break;

        ytm -= err / dp;
        if (ytm < -0.99) ytm = -0.99;
    }
    return ytm;
}

double hala_fin_current_yield(double price, double face, double coupon_rate)
{
    if (fabs(price) < 1e-15) return 0.0;
    return (face * coupon_rate) / price;
}

/* ================================================================== */
/*  SECTION 2: Duration & Convexity                                    */
/* ================================================================== */

double hala_fin_duration(double face, double coupon_rate, double ytm,
                         int n_periods, int freq)
{
    if (freq <= 0) freq = 1;
    double c = face * coupon_rate / freq;
    double y = ytm / freq;
    int total = n_periods * freq;

    double price = 0.0;
    double weighted = 0.0;

    for (int t = 1; t <= total; ++t) {
        double cf = c;
        if (t == total) cf += face;
        double disc = pow(1.0 + y, -t);
        double pv = cf * disc;
        price += pv;
        weighted += ((double)t / freq) * pv;
    }

    if (fabs(price) < 1e-15) return 0.0;
    return weighted / price;
}

double hala_fin_modified_duration(double face, double coupon_rate, double ytm,
                                  int n_periods, int freq)
{
    if (freq <= 0) freq = 1;
    double mac = hala_fin_duration(face, coupon_rate, ytm, n_periods, freq);
    return mac / (1.0 + ytm / freq);
}

double hala_fin_convexity(double face, double coupon_rate, double ytm,
                          int n_periods, int freq)
{
    if (freq <= 0) freq = 1;
    double c = face * coupon_rate / freq;
    double y = ytm / freq;
    int total = n_periods * freq;

    double price = 0.0;
    double conv_sum = 0.0;

    for (int t = 1; t <= total; ++t) {
        double cf = c;
        if (t == total) cf += face;
        double disc = pow(1.0 + y, -(t + 2));
        price += cf * pow(1.0 + y, -t);
        conv_sum += cf * (double)t * ((double)t + 1.0) * disc;
    }

    if (fabs(price) < 1e-15) return 0.0;
    return conv_sum / (price * freq * freq);
}

double hala_fin_dv01(double face, double coupon_rate, double ytm,
                     int n_periods, int freq)
{
    double mod_dur = hala_fin_modified_duration(face, coupon_rate, ytm,
                                                n_periods, freq);
    double price = hala_fin_bond_price(face, coupon_rate, ytm, n_periods, freq);
    return mod_dur * price * 0.0001;
}

double hala_fin_price_change_approx(double mod_dur, double conv,
                                    double price, double dy)
{
    return -mod_dur * dy * price + 0.5 * conv * dy * dy * price;
}

/* ================================================================== */
/*  Internal helpers                                                   */
/* ================================================================== */

/**
 * Linearly interpolate zero rate at time t from the curve.
 */
static double interp_zero_rate(const double *zero_rates,
                               const double *maturities, int n, double t)
{
    if (n <= 0) return 0.0;
    if (t <= maturities[0]) return zero_rates[0];
    if (t >= maturities[n - 1]) return zero_rates[n - 1];
    for (int i = 0; i < n - 1; ++i) {
        if (t >= maturities[i] && t <= maturities[i + 1]) {
            double w = (t - maturities[i]) /
                       (maturities[i + 1] - maturities[i]);
            return zero_rates[i] + w * (zero_rates[i + 1] - zero_rates[i]);
        }
    }
    return zero_rates[n - 1];
}

/* ================================================================== */
/*  SECTION 3: Yield Curve                                             */
/* ================================================================== */

double hala_fin_discount_factor(double zero_rate, double maturity)
{
    return exp(-zero_rate * maturity);
}

void hala_fin_discount_factors(const double *zero_rates,
                               const double *maturities, int n,
                               double *out)
{
    for (int i = 0; i < n; ++i)
        out[i] = exp(-zero_rates[i] * maturities[i]);
}

double hala_fin_forward_rate(const double *zero_rates,
                             const double *maturities, int n,
                             double t1, double t2)
{
    if (fabs(t2 - t1) < 1e-15) return 0.0;

    double r1 = interp_zero_rate(zero_rates, maturities, n, t1);
    double r2 = interp_zero_rate(zero_rates, maturities, n, t2);
    return (r2 * t2 - r1 * t1) / (t2 - t1);
}

void hala_fin_nelson_siegel(const double *maturities, int n,
                            double beta0, double beta1, double beta2,
                            double tau, double *out)
{
    for (int i = 0; i < n; ++i) {
        double t = maturities[i];
        if (t < 1e-15) {
            out[i] = beta0 + beta1;
            continue;
        }
        double ratio = t / tau;
        double exp_r = exp(-ratio);
        double factor = (1.0 - exp_r) / ratio;
        out[i] = beta0 + beta1 * factor + beta2 * (factor - exp_r);
    }
}

void hala_fin_nelson_siegel_svensson(const double *maturities, int n,
                                     double beta0, double beta1,
                                     double beta2, double beta3,
                                     double tau1, double tau2,
                                     double *out)
{
    for (int i = 0; i < n; ++i) {
        double t = maturities[i];
        if (t < 1e-15) {
            out[i] = beta0 + beta1;
            continue;
        }
        double r1 = t / tau1;
        double r2 = t / tau2;
        double exp_r1 = exp(-r1);
        double exp_r2 = exp(-r2);
        double f1 = (1.0 - exp_r1) / r1;
        double f2 = (1.0 - exp_r2) / r2;
        out[i] = beta0
               + beta1 * f1
               + beta2 * (f1 - exp_r1)
               + beta3 * (f2 - exp_r2);
    }
}

void hala_fin_zero_curve_bootstrap(const double *par_rates,
                                   const double *maturities, int n,
                                   int freq, double *out)
{
    if (freq <= 0) freq = 1;

    /*
     * Bootstrap zero rates from par rates.
     * For each maturity, solve for the zero rate that prices the par bond
     * at par (price = 1.0 per unit face).
     */
    for (int i = 0; i < n; ++i) {
        double T = maturities[i];
        double coupon = par_rates[i] / freq;
        int n_cf = (int)(T * freq + 0.5);
        if (n_cf < 1) n_cf = 1;

        /* Sum PV of intermediate coupons using already-bootstrapped zeros */
        double pv_sum = 0.0;
        for (int j = 1; j < n_cf; ++j) {
            double tj = (double)j / freq;
            /* Find the zero rate for time tj by linear interpolation */
            double zj = 0.0;
            if (i == 0) {
                zj = par_rates[0]; /* fallback */
            } else {
                /* Interpolate among bootstrapped zeros */
                int found = 0;
                for (int k = 0; k < i; ++k) {
                    if (tj <= maturities[k]) {
                        if (k == 0) {
                            zj = out[0];
                        } else {
                            double w = (tj - maturities[k - 1]) /
                                       (maturities[k] - maturities[k - 1]);
                            zj = out[k - 1] + w * (out[k] - out[k - 1]);
                        }
                        found = 1;
                        break;
                    }
                }
                if (!found) zj = out[i - 1];
            }
            pv_sum += coupon * exp(-zj * tj);
        }

        /* Solve: pv_sum + (coupon + 1) * exp(-z * T) = 1.0 */
        double remaining = 1.0 - pv_sum;
        double final_cf = coupon + 1.0;
        if (final_cf > 1e-15 && remaining > 1e-15) {
            out[i] = -log(remaining / final_cf) / T;
        } else {
            out[i] = (i > 0) ? out[i - 1] : par_rates[i];
        }
    }
}

/* ================================================================== */
/*  SECTION 4: Swap Pricing                                            */
/* ================================================================== */

double hala_fin_swap_rate(const double *zero_rates,
                          const double *maturities, int n, int freq)
{
    if (freq <= 0) freq = 1;
    if (n <= 0) return 0.0;

    double max_T = maturities[n - 1];
    int n_payments = (int)(max_T * freq + 0.5);
    if (n_payments < 1) n_payments = 1;

    double annuity = 0.0;
    for (int j = 1; j <= n_payments; ++j) {
        double tj = (double)j / freq;
        double zj = interp_zero_rate(zero_rates, maturities, n, tj);
        annuity += exp(-zj * tj) / freq;
    }

    double df_end = exp(-interp_zero_rate(zero_rates, maturities, n, max_T) * max_T);

    if (fabs(annuity) < 1e-15) return 0.0;
    return (1.0 - df_end) / annuity;
}

double hala_fin_swap_value(double notional, double fixed_rate,
                           const double *zero_rates,
                           const double *maturities, int n, int freq)
{
    if (freq <= 0) freq = 1;
    if (n <= 0) return 0.0;

    double max_T = maturities[n - 1];
    int n_payments = (int)(max_T * freq + 0.5);
    if (n_payments < 1) n_payments = 1;

    /*
     * Swap value (receiver perspective: receive fixed, pay floating).
     * V = notional * (fixed_rate * annuity - (1 - df_end))
     * where annuity = sum of df(tj)/freq
     */
    double annuity = 0.0;
    for (int j = 1; j <= n_payments; ++j) {
        double tj = (double)j / freq;
        double zj = interp_zero_rate(zero_rates, maturities, n, tj);
        annuity += exp(-zj * tj) / freq;
    }

    double df_end = exp(-interp_zero_rate(zero_rates, maturities, n, max_T) * max_T);
    double float_leg = 1.0 - df_end;
    double fixed_leg = fixed_rate * annuity;

    return notional * (fixed_leg - float_leg);
}

double hala_fin_fra_rate(const double *zero_rates,
                         const double *maturities, int n,
                         double t1, double t2)
{
    if (fabs(t2 - t1) < 1e-15) return 0.0;

    double r1 = interp_zero_rate(zero_rates, maturities, n, t1);
    double r2 = interp_zero_rate(zero_rates, maturities, n, t2);

    double df1 = exp(-r1 * t1);
    double df2 = exp(-r2 * t2);

    /* FRA rate: (df1/df2 - 1) / (t2 - t1) */
    if (fabs(df2) < 1e-30) return 0.0;
    return (df1 / df2 - 1.0) / (t2 - t1);
}

/* ================================================================== */
/*  SECTION 5: Credit                                                  */
/* ================================================================== */

double hala_fin_credit_default_prob(double spread, double recovery,
                                    double maturity)
{
    /*
     * Approximate cumulative default probability from credit spread.
     * PD = 1 - exp(-spread * maturity / (1 - recovery))
     */
    if (fabs(1.0 - recovery) < 1e-15) return 0.0;
    double hazard = spread / (1.0 - recovery);
    return 1.0 - exp(-hazard * maturity);
}

double hala_fin_credit_spread_from_pd(double pd, double recovery,
                                      double maturity)
{
    /*
     * Invert the default probability formula to get spread.
     * spread = -ln(1 - PD) * (1 - recovery) / maturity
     */
    if (maturity < 1e-15) return 0.0;
    if (pd >= 1.0) return INFINITY;
    if (pd <= 0.0) return 0.0;
    return -log(1.0 - pd) * (1.0 - recovery) / maturity;
}

double hala_fin_z_spread(double bond_price, double face, double coupon_rate,
                         const double *zero_rates, const double *maturities,
                         int n, int freq, double tol, int max_iter)
{
    if (freq <= 0) freq = 1;

    double c = face * coupon_rate / freq;
    int total = (int)(maturities[n - 1] * freq + 0.5);
    if (total < 1) total = 1;

    double z = 0.01; /* initial guess: 100 bps */

    for (int iter = 0; iter < max_iter; ++iter) {
        double p = 0.0;
        double dp = 0.0;

        for (int t = 1; t <= total; ++t) {
            double tj = (double)t / freq;
            double cf = c;
            if (t == total) cf += face;

            double rj = interp_zero_rate(zero_rates, maturities, n, tj);
            double disc = exp(-(rj + z) * tj);
            p += cf * disc;
            dp -= cf * tj * disc;
        }

        double err = p - bond_price;
        if (fabs(err) < tol) break;
        if (fabs(dp) < 1e-30) break;

        z -= err / dp;
    }
    return z;
}

/* ================================================================== */
/*  SECTION 6: Portfolio                                               */
/* ================================================================== */

double hala_fin_portfolio_duration(const double *weights,
                                   const double *durations, int n)
{
    double dur = 0.0;
    for (int i = 0; i < n; ++i)
        dur += weights[i] * durations[i];
    return dur;
}

double hala_fin_portfolio_convexity(const double *weights,
                                    const double *convexities, int n)
{
    double conv = 0.0;
    for (int i = 0; i < n; ++i)
        conv += weights[i] * convexities[i];
    return conv;
}
