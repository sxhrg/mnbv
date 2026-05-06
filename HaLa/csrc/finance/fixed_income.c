/**
 * fixed_income.c -- Fixed income instruments and yield curve
 *
 * Bond pricing, duration, convexity, yield curves, swaps
 * Pure C11 implementation
 */

#include "../include/hala_finance.h"
#include <math.h>
#include <stdlib.h>

/* Bond price from yield */
double hala_fin_bond_price(double face, double coupon_rate, double ytm,
                           int n_periods, int freq) {
    if (n_periods <= 0 || freq <= 0) return face;

    double coupon = face * coupon_rate / freq;
    double discount = 1.0 / (1.0 + ytm / freq);

    double pv_coupons = 0.0;
    for (int t = 1; t <= n_periods; t++) {
        pv_coupons += coupon * pow(discount, t);
    }

    double pv_face = face * pow(discount, n_periods);

    return pv_coupons + pv_face;
}

/* Bond yield from price (Newton-Raphson) */
double hala_fin_bond_yield(double price, double face, double coupon_rate,
                           int n_periods, int freq, double tol, int max_iter) {
    double ytm = coupon_rate; /* Initial guess */

    for (int iter = 0; iter < max_iter; iter++) {
        double p = hala_fin_bond_price(face, coupon_rate, ytm, n_periods, freq);

        /* Numerical derivative */
        double eps = 1e-6;
        double p_plus = hala_fin_bond_price(face, coupon_rate, ytm + eps, n_periods, freq);
        double dp_dy = (p_plus - p) / eps;

        if (fabs(dp_dy) < 1e-10) break;

        double diff = p - price;
        if (fabs(diff) < tol) return ytm;

        ytm -= diff / dp_dy;

        if (ytm < 0.0) ytm = 0.001;
    }

    return ytm;
}

/* Current yield */
double hala_fin_current_yield(double price, double face, double coupon_rate) {
    return (face * coupon_rate) / price;
}

/* Macaulay duration */
double hala_fin_duration(double face, double coupon_rate, double ytm,
                         int n_periods, int freq) {
    if (n_periods <= 0 || freq <= 0) return 0.0;

    double coupon = face * coupon_rate / freq;
    double discount = 1.0 / (1.0 + ytm / freq);

    double weighted_cf = 0.0;
    double total_pv = 0.0;

    for (int t = 1; t <= n_periods; t++) {
        double pv = coupon * pow(discount, t);
        weighted_cf += t * pv;
        total_pv += pv;
    }

    double pv_face = face * pow(discount, n_periods);
    weighted_cf += n_periods * pv_face;
    total_pv += pv_face;

    return (total_pv > 0.0) ? (weighted_cf / total_pv / freq) : 0.0;
}

/* Modified duration */
double hala_fin_modified_duration(double face, double coupon_rate, double ytm,
                                  int n_periods, int freq) {
    double mac_dur = hala_fin_duration(face, coupon_rate, ytm, n_periods, freq);
    return mac_dur / (1.0 + ytm / freq);
}

/* Convexity */
double hala_fin_convexity(double face, double coupon_rate, double ytm,
                          int n_periods, int freq) {
    if (n_periods <= 0 || freq <= 0) return 0.0;

    double coupon = face * coupon_rate / freq;
    double discount = 1.0 / (1.0 + ytm / freq);

    double weighted_cf = 0.0;
    double total_pv = 0.0;

    for (int t = 1; t <= n_periods; t++) {
        double pv = coupon * pow(discount, t);
        weighted_cf += t * (t + 1) * pv;
        total_pv += pv;
    }

    double pv_face = face * pow(discount, n_periods);
    weighted_cf += n_periods * (n_periods + 1) * pv_face;
    total_pv += pv_face;

    double y_factor = 1.0 + ytm / freq;
    return (total_pv > 0.0) ? (weighted_cf / (total_pv * y_factor * y_factor * freq * freq)) : 0.0;
}

/* DV01 (dollar value of 1 basis point) */
double hala_fin_dv01(double face, double coupon_rate, double ytm,
                     int n_periods, int freq) {
    double mod_dur = hala_fin_modified_duration(face, coupon_rate, ytm, n_periods, freq);
    double price = hala_fin_bond_price(face, coupon_rate, ytm, n_periods, freq);
    return mod_dur * price * 0.0001; /* 1 basis point = 0.01% */
}

/* Price change approximation using duration and convexity */
double hala_fin_price_change_approx(double mod_dur, double conv,
                                    double price, double dy) {
    return -mod_dur * price * dy + 0.5 * conv * price * dy * dy;
}

/* Discount factor from zero rate */
double hala_fin_discount_factor(double zero_rate, double maturity) {
    return exp(-zero_rate * maturity);
}

/* Discount factors for multiple maturities */
void hala_fin_discount_factors(const double *zero_rates,
                               const double *maturities, int n, double *out) {
    for (int i = 0; i < n; i++) {
        out[i] = hala_fin_discount_factor(zero_rates[i], maturities[i]);
    }
}

/* Forward rate between two maturities */
double hala_fin_forward_rate(const double *zero_rates,
                             const double *maturities, int n,
                             double t1, double t2) {
    if (t2 <= t1) return 0.0;

    /* Interpolate zero rates at t1 and t2 */
    double r1 = 0.0, r2 = 0.0;

    /* Linear interpolation */
    for (int i = 0; i < n - 1; i++) {
        if (t1 >= maturities[i] && t1 <= maturities[i + 1]) {
            double w = (t1 - maturities[i]) / (maturities[i + 1] - maturities[i]);
            r1 = zero_rates[i] * (1.0 - w) + zero_rates[i + 1] * w;
        }
        if (t2 >= maturities[i] && t2 <= maturities[i + 1]) {
            double w = (t2 - maturities[i]) / (maturities[i + 1] - maturities[i]);
            r2 = zero_rates[i] * (1.0 - w) + zero_rates[i + 1] * w;
        }
    }

    return (r2 * t2 - r1 * t1) / (t2 - t1);
}

/* Nelson-Siegel yield curve model */
void hala_fin_nelson_siegel(const double *maturities, int n,
                            double beta0, double beta1, double beta2,
                            double tau, double *out) {
    for (int i = 0; i < n; i++) {
        double t = maturities[i];
        if (t <= 0.0) {
            out[i] = beta0 + beta1;
            continue;
        }

        double factor = (1.0 - exp(-t / tau)) / (t / tau);
        out[i] = beta0 + beta1 * factor + beta2 * (factor - exp(-t / tau));
    }
}

/* Nelson-Siegel-Svensson yield curve model */
void hala_fin_nelson_siegel_svensson(const double *maturities, int n,
                                     double beta0, double beta1,
                                     double beta2, double beta3,
                                     double tau1, double tau2, double *out) {
    for (int i = 0; i < n; i++) {
        double t = maturities[i];
        if (t <= 0.0) {
            out[i] = beta0 + beta1;
            continue;
        }

        double factor1 = (1.0 - exp(-t / tau1)) / (t / tau1);
        double factor2 = (1.0 - exp(-t / tau2)) / (t / tau2);

        out[i] = beta0 + beta1 * factor1 +
                 beta2 * (factor1 - exp(-t / tau1)) +
                 beta3 * (factor2 - exp(-t / tau2));
    }
}

/* Bootstrap zero curve from par rates */
void hala_fin_zero_curve_bootstrap(const double *par_rates,
                                   const double *maturities, int n,
                                   int freq, double *out) {
    if (n <= 0) return;

    /* First point */
    out[0] = par_rates[0];

    /* Bootstrap subsequent points */
    for (int i = 1; i < n; i++) {
        double coupon = par_rates[i] / freq;
        double sum_pv = 0.0;

        /* Sum present values of previous coupons */
        for (int j = 0; j < i; j++) {
            double df = exp(-out[j] * maturities[j]);
            sum_pv += coupon * df;
        }

        /* Solve for zero rate at maturity i */
        double final_cf = 1.0 + coupon;
        double df_final = (1.0 - sum_pv) / final_cf;
        out[i] = -log(df_final) / maturities[i];
    }
}

/* Swap rate */
double hala_fin_swap_rate(const double *zero_rates,
                          const double *maturities, int n, int freq) {
    if (n <= 0) return 0.0;

    double sum_df = 0.0;
    for (int i = 0; i < n; i++) {
        sum_df += exp(-zero_rates[i] * maturities[i]);
    }

    double df_last = exp(-zero_rates[n - 1] * maturities[n - 1]);

    return freq * (1.0 - df_last) / sum_df;
}

/* Swap value */
double hala_fin_swap_value(double notional, double fixed_rate,
                           const double *zero_rates,
                           const double *maturities, int n, int freq) {
    double fixed_leg = 0.0;
    double floating_leg = 0.0;

    double coupon = fixed_rate / freq;

    for (int i = 0; i < n; i++) {
        double df = exp(-zero_rates[i] * maturities[i]);
        fixed_leg += coupon * df;
    }

    double df_last = exp(-zero_rates[n - 1] * maturities[n - 1]);
    floating_leg = 1.0 - df_last;

    return notional * (floating_leg - fixed_leg);
}

/* Forward rate agreement rate */
double hala_fin_fra_rate(const double *zero_rates,
                         const double *maturities, int n,
                         double t1, double t2) {
    return hala_fin_forward_rate(zero_rates, maturities, n, t1, t2);
}

/* Credit default probability */
double hala_fin_credit_default_prob(double spread, double recovery, double maturity) {
    double hazard_rate = spread / (1.0 - recovery);
    return 1.0 - exp(-hazard_rate * maturity);
}

/* Credit spread from default probability */
double hala_fin_credit_spread_from_pd(double pd, double recovery, double maturity) {
    if (maturity <= 0.0 || pd >= 1.0) return 0.0;
    double hazard_rate = -log(1.0 - pd) / maturity;
    return hazard_rate * (1.0 - recovery);
}

/* Z-spread calculation */
double hala_fin_z_spread(double bond_price, double face, double coupon_rate,
                         const double *zero_rates, const double *maturities,
                         int n, int freq, double tol, int max_iter) {
    double z = 0.0; /* Initial guess */

    for (int iter = 0; iter < max_iter; iter++) {
        double pv = 0.0;
        double coupon = face * coupon_rate / freq;

        for (int i = 0; i < n; i++) {
            double df = exp(-(zero_rates[i] + z) * maturities[i]);
            pv += coupon * df;
        }

        double df_final = exp(-(zero_rates[n - 1] + z) * maturities[n - 1]);
        pv += face * df_final;

        double diff = pv - bond_price;
        if (fabs(diff) < tol) return z;

        /* Numerical derivative */
        double eps = 1e-6;
        double pv_plus = 0.0;
        for (int i = 0; i < n; i++) {
            double df = exp(-(zero_rates[i] + z + eps) * maturities[i]);
            pv_plus += coupon * df;
        }
        double df_final_plus = exp(-(zero_rates[n - 1] + z + eps) * maturities[n - 1]);
        pv_plus += face * df_final_plus;

        double dpv_dz = (pv_plus - pv) / eps;
        if (fabs(dpv_dz) < 1e-10) break;

        z -= diff / dpv_dz;
    }

    return z;
}

/* Portfolio duration */
double hala_fin_portfolio_duration(const double *weights,
                                   const double *durations, int n) {
    double port_dur = 0.0;
    for (int i = 0; i < n; i++) {
        port_dur += weights[i] * durations[i];
    }
    return port_dur;
}

/* Portfolio convexity */
double hala_fin_portfolio_convexity(const double *weights,
                                    const double *convexities, int n) {
    double port_conv = 0.0;
    for (int i = 0; i < n; i++) {
        port_conv += weights[i] * convexities[i];
    }
    return port_conv;
}
