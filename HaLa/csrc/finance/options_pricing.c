/**
 * options_pricing.c -- Option pricing models
 *
 * Black-Scholes, binomial trees, Monte Carlo, finite difference methods
 * Pure C11 implementation
 */

#include "../include/hala_finance.h"
#include "../include/hala_stats.h"
#include "../include/hala_random.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Standard normal CDF using approximation */
static double norm_cdf(double x) {
    return 0.5 * (1.0 + erf(x / sqrt(2.0)));
}

/* Standard normal PDF */
static double norm_pdf(double x) {
    return exp(-0.5 * x * x) / sqrt(2.0 * M_PI);
}

/* Black-Scholes d1 and d2 */
void hala_fin_bs_d1_d2(double S, double K, double T, double r,
                       double sigma, double q, double *d1, double *d2) {
    double sqrt_T = sqrt(T);
    *d1 = (log(S / K) + (r - q + 0.5 * sigma * sigma) * T) / (sigma * sqrt_T);
    *d2 = *d1 - sigma * sqrt_T;
}

/* Black-Scholes option price */
double hala_fin_bs_price(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return is_call ? fmax(S - K, 0.0) : fmax(K - S, 0.0);

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    if (is_call) {
        return S * exp(-q * T) * norm_cdf(d1) - K * exp(-r * T) * norm_cdf(d2);
    } else {
        return K * exp(-r * T) * norm_cdf(-d2) - S * exp(-q * T) * norm_cdf(-d1);
    }
}

/* Delta */
double hala_fin_bs_delta(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    if (is_call) {
        return exp(-q * T) * norm_cdf(d1);
    } else {
        return -exp(-q * T) * norm_cdf(-d1);
    }
}

/* Gamma */
double hala_fin_bs_gamma(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    return exp(-q * T) * norm_pdf(d1) / (S * sigma * sqrt(T));
}

/* Theta */
double hala_fin_bs_theta(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    double term1 = -S * norm_pdf(d1) * sigma * exp(-q * T) / (2.0 * sqrt(T));

    if (is_call) {
        double term2 = q * S * norm_cdf(d1) * exp(-q * T);
        double term3 = -r * K * exp(-r * T) * norm_cdf(d2);
        return term1 + term2 + term3;
    } else {
        double term2 = -q * S * norm_cdf(-d1) * exp(-q * T);
        double term3 = r * K * exp(-r * T) * norm_cdf(-d2);
        return term1 + term2 + term3;
    }
}

/* Vega */
double hala_fin_bs_vega(double S, double K, double T, double r,
                        double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    return S * exp(-q * T) * norm_pdf(d1) * sqrt(T);
}

/* Rho */
double hala_fin_bs_rho(double S, double K, double T, double r,
                       double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    if (is_call) {
        return K * T * exp(-r * T) * norm_cdf(d2);
    } else {
        return -K * T * exp(-r * T) * norm_cdf(-d2);
    }
}

/* Vanna (dDelta/dVol) */
double hala_fin_bs_vanna(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    return -exp(-q * T) * norm_pdf(d1) * d2 / sigma;
}

/* Volga (dVega/dVol) */
double hala_fin_bs_volga(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    return S * exp(-q * T) * norm_pdf(d1) * sqrt(T) * d1 * d2 / sigma;
}

/* Charm (dDelta/dTime) */
double hala_fin_bs_charm(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    double term1 = q * exp(-q * T) * norm_cdf(is_call ? d1 : -d1);
    double term2 = exp(-q * T) * norm_pdf(d1) *
                   (2.0 * (r - q) * T - d2 * sigma * sqrt(T)) /
                   (2.0 * T * sigma * sqrt(T));

    return is_call ? (term1 - term2) : (-term1 - term2);
}

/* Speed (dGamma/dSpot) */
double hala_fin_bs_speed(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    double gamma = hala_fin_bs_gamma(S, K, T, r, sigma, q, is_call);
    return -gamma / S * (d1 / (sigma * sqrt(T)) + 1.0);
}

/* Color (dGamma/dTime) */
double hala_fin_bs_color(double S, double K, double T, double r,
                         double sigma, double q, int is_call) {
    if (T <= 0.0) return 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    double term1 = 2.0 * q * T + 1.0;
    double term2 = (2.0 * (r - q) * T - d2 * sigma * sqrt(T)) * d1 / (sigma * sqrt(T));

    return -exp(-q * T) * norm_pdf(d1) / (2.0 * S * T * sigma * sqrt(T)) *
           (term1 + term2);
}

/* Binomial tree - Cox-Ross-Rubinstein */
double hala_fin_binomial_crr(double S, double K, double T, double r,
                             double sigma, double q, int n_steps,
                             int is_call, int is_american) {
    if (n_steps <= 0) return 0.0;

    double dt = T / n_steps;
    double u = exp(sigma * sqrt(dt));
    double d = 1.0 / u;
    double p = (exp((r - q) * dt) - d) / (u - d);
    double disc = exp(-r * dt);

    double *values = (double*)malloc((n_steps + 1) * sizeof(double));
    if (!values) return 0.0;

    /* Terminal payoffs */
    for (int i = 0; i <= n_steps; i++) {
        double S_T = S * pow(u, n_steps - i) * pow(d, i);
        values[i] = is_call ? fmax(S_T - K, 0.0) : fmax(K - S_T, 0.0);
    }

    /* Backward induction */
    for (int step = n_steps - 1; step >= 0; step--) {
        for (int i = 0; i <= step; i++) {
            values[i] = disc * (p * values[i] + (1.0 - p) * values[i + 1]);

            if (is_american) {
                double S_t = S * pow(u, step - i) * pow(d, i);
                double exercise = is_call ? fmax(S_t - K, 0.0) : fmax(K - S_t, 0.0);
                values[i] = fmax(values[i], exercise);
            }
        }
    }

    double result = values[0];
    free(values);
    return result;
}

/* Binomial tree - Jarrow-Rudd */
double hala_fin_binomial_jr(double S, double K, double T, double r,
                            double sigma, double q, int n_steps,
                            int is_call, int is_american) {
    if (n_steps <= 0) return 0.0;

    double dt = T / n_steps;
    double nu = r - q - 0.5 * sigma * sigma;
    double u = exp(nu * dt + sigma * sqrt(dt));
    double d = exp(nu * dt - sigma * sqrt(dt));
    double p = 0.5;
    double disc = exp(-r * dt);

    double *values = (double*)malloc((n_steps + 1) * sizeof(double));
    if (!values) return 0.0;

    for (int i = 0; i <= n_steps; i++) {
        double S_T = S * pow(u, n_steps - i) * pow(d, i);
        values[i] = is_call ? fmax(S_T - K, 0.0) : fmax(K - S_T, 0.0);
    }

    for (int step = n_steps - 1; step >= 0; step--) {
        for (int i = 0; i <= step; i++) {
            values[i] = disc * (p * values[i] + (1.0 - p) * values[i + 1]);

            if (is_american) {
                double S_t = S * pow(u, step - i) * pow(d, i);
                double exercise = is_call ? fmax(S_t - K, 0.0) : fmax(K - S_t, 0.0);
                values[i] = fmax(values[i], exercise);
            }
        }
    }

    double result = values[0];
    free(values);
    return result;
}

/* Implied volatility using Newton-Raphson */
double hala_fin_implied_vol(double market_price, double S, double K,
                            double T, double r, double q, int is_call,
                            double tol, int max_iter) {
    double sigma = 0.3; /* Initial guess */

    for (int iter = 0; iter < max_iter; iter++) {
        double price = hala_fin_bs_price(S, K, T, r, sigma, q, is_call);
        double vega = hala_fin_bs_vega(S, K, T, r, sigma, q, is_call);

        if (fabs(vega) < 1e-10) break;

        double diff = price - market_price;
        if (fabs(diff) < tol) return sigma;

        sigma -= diff / vega;

        if (sigma <= 0.0) sigma = 0.01;
        if (sigma > 5.0) sigma = 5.0;
    }

    return sigma;
}

/* Monte Carlo European option */
double hala_fin_mc_european(double S, double K, double T, double r,
                            double sigma, double q, int n_paths,
                            int n_steps, int is_call, uint64_t seed) {
    double dt = T / n_steps;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol = sigma * sqrt(dt);
    double disc = exp(-r * T);

    double sum_payoff = 0.0;

    /* Simple Box-Muller for normal random numbers */
    srand((unsigned int)seed);

    for (int path = 0; path < n_paths; path++) {
        double S_t = S;

        for (int step = 0; step < n_steps; step++) {
            double u1 = (rand() + 1.0) / (RAND_MAX + 2.0);
            double u2 = (rand() + 1.0) / (RAND_MAX + 2.0);
            double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);

            S_t *= exp(drift + vol * z);
        }

        double payoff = is_call ? fmax(S_t - K, 0.0) : fmax(K - S_t, 0.0);
        sum_payoff += payoff;
    }

    return disc * sum_payoff / n_paths;
}

/* Monte Carlo Asian option */
double hala_fin_mc_asian(double S, double K, double T, double r,
                         double sigma, double q, int n_paths,
                         int n_steps, int is_call, uint64_t seed) {
    double dt = T / n_steps;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol = sigma * sqrt(dt);
    double disc = exp(-r * T);

    double sum_payoff = 0.0;

    srand((unsigned int)seed);

    for (int path = 0; path < n_paths; path++) {
        double S_t = S;
        double sum_S = 0.0;

        for (int step = 0; step < n_steps; step++) {
            double u1 = (rand() + 1.0) / (RAND_MAX + 2.0);
            double u2 = (rand() + 1.0) / (RAND_MAX + 2.0);
            double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);

            S_t *= exp(drift + vol * z);
            sum_S += S_t;
        }

        double avg_S = sum_S / n_steps;
        double payoff = is_call ? fmax(avg_S - K, 0.0) : fmax(K - avg_S, 0.0);
        sum_payoff += payoff;
    }

    return disc * sum_payoff / n_paths;
}

/* Barrier option using Monte Carlo */
double hala_fin_barrier_option(double S, double K, double T, double r,
                               double sigma, double q, double barrier,
                               int is_call, int is_up, int is_knock_in,
                               int n_paths, uint64_t seed) {
    double dt = T / 100.0;
    int n_steps = 100;
    double drift = (r - q - 0.5 * sigma * sigma) * dt;
    double vol = sigma * sqrt(dt);
    double disc = exp(-r * T);

    double sum_payoff = 0.0;

    srand((unsigned int)seed);

    for (int path = 0; path < n_paths; path++) {
        double S_t = S;
        int barrier_hit = 0;

        for (int step = 0; step < n_steps; step++) {
            double u1 = (rand() + 1.0) / (RAND_MAX + 2.0);
            double u2 = (rand() + 1.0) / (RAND_MAX + 2.0);
            double z = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);

            S_t *= exp(drift + vol * z);

            if (is_up && S_t >= barrier) barrier_hit = 1;
            if (!is_up && S_t <= barrier) barrier_hit = 1;
        }

        int active = is_knock_in ? barrier_hit : !barrier_hit;

        if (active) {
            double payoff = is_call ? fmax(S_t - K, 0.0) : fmax(K - S_t, 0.0);
            sum_payoff += payoff;
        }
    }

    return disc * sum_payoff / n_paths;
}

/* Digital (binary) option */
double hala_fin_digital_option(double S, double K, double T, double r,
                               double sigma, double q, int is_call) {
    if (T <= 0.0) return (is_call ? (S > K) : (S < K)) ? 1.0 : 0.0;

    double d1, d2;
    hala_fin_bs_d1_d2(S, K, T, r, sigma, q, &d1, &d2);

    if (is_call) {
        return exp(-r * T) * norm_cdf(d2);
    } else {
        return exp(-r * T) * norm_cdf(-d2);
    }
}
