/**
 * hala_finance.h -- Financial computing C API
 *
 * Options pricing (Black-Scholes, binomial, Monte Carlo, exotics),
 * fixed income (bonds, duration, yield curves, swaps, credit),
 * risk metrics (VaR, CVaR, Sharpe, drawdown),
 * portfolio optimization (mean-variance, risk parity),
 * time series (returns, EWMA, GARCH).
 *
 * Pure C11, no external dependencies.
 * Copyright (c) HaLa Project
 */
#ifndef HALA_FINANCE_H
#define HALA_FINANCE_H

#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#  define HALA_FIN_EXPORT __declspec(dllexport)
#else
#  define HALA_FIN_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Options: Black-Scholes Pricing & Greeks                            */
/* ================================================================== */

HALA_FIN_EXPORT void   hala_fin_bs_d1_d2(double S, double K, double T, double r,
                                          double sigma, double q, double *d1, double *d2);
HALA_FIN_EXPORT double hala_fin_bs_price(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);

/* First-order Greeks */
HALA_FIN_EXPORT double hala_fin_bs_delta(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_gamma(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_theta(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_vega(double S, double K, double T, double r,
                                         double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_rho(double S, double K, double T, double r,
                                        double sigma, double q, int is_call);

/* Higher-order Greeks */
HALA_FIN_EXPORT double hala_fin_bs_vanna(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_volga(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_charm(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_speed(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);
HALA_FIN_EXPORT double hala_fin_bs_color(double S, double K, double T, double r,
                                          double sigma, double q, int is_call);

/* ================================================================== */
/*  Options: Binomial Trees                                            */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_binomial_crr(double S, double K, double T, double r,
                                              double sigma, double q, int n_steps,
                                              int is_call, int is_american);
HALA_FIN_EXPORT double hala_fin_binomial_jr(double S, double K, double T, double r,
                                             double sigma, double q, int n_steps,
                                             int is_call, int is_american);

/* ================================================================== */
/*  Options: Implied Volatility                                        */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_implied_vol(double market_price, double S, double K,
                                             double T, double r, double q, int is_call,
                                             double tol, int max_iter);

/* ================================================================== */
/*  Options: Monte Carlo                                               */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_mc_european(double S, double K, double T, double r,
                                             double sigma, double q, int n_paths,
                                             int n_steps, int is_call, uint64_t seed);
HALA_FIN_EXPORT double hala_fin_mc_asian(double S, double K, double T, double r,
                                          double sigma, double q, int n_paths,
                                          int n_steps, int is_call, uint64_t seed);

/* ================================================================== */
/*  Options: Exotics                                                   */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_barrier_option(double S, double K, double T, double r,
                                                double sigma, double q, double barrier,
                                                int is_call, int is_up, int is_knock_in,
                                                int n_paths, uint64_t seed);
HALA_FIN_EXPORT double hala_fin_digital_option(double S, double K, double T, double r,
                                                double sigma, double q, int is_call);

/* ================================================================== */
/*  Fixed Income: Bond Pricing                                         */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_bond_price(double face, double coupon_rate, double ytm,
                                            int n_periods, int freq);
HALA_FIN_EXPORT double hala_fin_bond_yield(double price, double face, double coupon_rate,
                                            int n_periods, int freq, double tol, int max_iter);
HALA_FIN_EXPORT double hala_fin_current_yield(double price, double face, double coupon_rate);

/* ================================================================== */
/*  Fixed Income: Duration & Convexity                                 */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_duration(double face, double coupon_rate, double ytm,
                                          int n_periods, int freq);
HALA_FIN_EXPORT double hala_fin_modified_duration(double face, double coupon_rate, double ytm,
                                                   int n_periods, int freq);
HALA_FIN_EXPORT double hala_fin_convexity(double face, double coupon_rate, double ytm,
                                           int n_periods, int freq);
HALA_FIN_EXPORT double hala_fin_dv01(double face, double coupon_rate, double ytm,
                                      int n_periods, int freq);
HALA_FIN_EXPORT double hala_fin_price_change_approx(double mod_dur, double conv,
                                                     double price, double dy);

/* ================================================================== */
/*  Fixed Income: Yield Curve                                          */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_discount_factor(double zero_rate, double maturity);
HALA_FIN_EXPORT void   hala_fin_discount_factors(const double *zero_rates,
                                                  const double *maturities, int n, double *out);
HALA_FIN_EXPORT double hala_fin_forward_rate(const double *zero_rates,
                                              const double *maturities, int n,
                                              double t1, double t2);
HALA_FIN_EXPORT void   hala_fin_nelson_siegel(const double *maturities, int n,
                                               double beta0, double beta1, double beta2,
                                               double tau, double *out);
HALA_FIN_EXPORT void   hala_fin_nelson_siegel_svensson(const double *maturities, int n,
                                                        double beta0, double beta1,
                                                        double beta2, double beta3,
                                                        double tau1, double tau2, double *out);
HALA_FIN_EXPORT void   hala_fin_zero_curve_bootstrap(const double *par_rates,
                                                      const double *maturities, int n,
                                                      int freq, double *out);

/* ================================================================== */
/*  Fixed Income: Swaps & FRA                                          */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_swap_rate(const double *zero_rates,
                                           const double *maturities, int n, int freq);
HALA_FIN_EXPORT double hala_fin_swap_value(double notional, double fixed_rate,
                                            const double *zero_rates,
                                            const double *maturities, int n, int freq);
HALA_FIN_EXPORT double hala_fin_fra_rate(const double *zero_rates,
                                          const double *maturities, int n,
                                          double t1, double t2);

/* ================================================================== */
/*  Fixed Income: Credit                                               */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_credit_default_prob(double spread, double recovery, double maturity);
HALA_FIN_EXPORT double hala_fin_credit_spread_from_pd(double pd, double recovery, double maturity);
HALA_FIN_EXPORT double hala_fin_z_spread(double bond_price, double face, double coupon_rate,
                                          const double *zero_rates, const double *maturities,
                                          int n, int freq, double tol, int max_iter);

/* ================================================================== */
/*  Fixed Income: Portfolio Duration/Convexity                         */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_portfolio_duration(const double *weights,
                                                    const double *durations, int n);
HALA_FIN_EXPORT double hala_fin_portfolio_convexity(const double *weights,
                                                     const double *convexities, int n);

/* ================================================================== */
/*  Risk Metrics                                                       */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_var_historical(const double *returns, int n, double confidence);
HALA_FIN_EXPORT double hala_fin_var_parametric(const double *returns, int n, double confidence);
HALA_FIN_EXPORT double hala_fin_cvar(const double *returns, int n, double confidence);
HALA_FIN_EXPORT double hala_fin_max_drawdown(const double *prices, int n);
HALA_FIN_EXPORT double hala_fin_sharpe_ratio(const double *returns, int n, double rf);
HALA_FIN_EXPORT double hala_fin_sortino_ratio(const double *returns, int n, double rf);
HALA_FIN_EXPORT double hala_fin_calmar_ratio(const double *returns, int n, double rf);
HALA_FIN_EXPORT double hala_fin_beta(const double *returns, const double *benchmark, int n);
HALA_FIN_EXPORT double hala_fin_tracking_error(const double *returns, const double *benchmark, int n);
HALA_FIN_EXPORT double hala_fin_information_ratio(const double *returns, const double *benchmark, int n);

/* ================================================================== */
/*  Portfolio Optimization                                             */
/* ================================================================== */

HALA_FIN_EXPORT double hala_fin_portfolio_return(const double *weights, const double *returns, int n);
HALA_FIN_EXPORT double hala_fin_portfolio_variance(const double *weights, const double *cov_matrix, int n);
HALA_FIN_EXPORT void   hala_fin_min_variance_weights(const double *cov_matrix, int n, double *out_weights);
HALA_FIN_EXPORT void   hala_fin_max_sharpe_weights(const double *expected_returns,
                                                    const double *cov_matrix, int n,
                                                    double rf, double *out_weights);
HALA_FIN_EXPORT void   hala_fin_risk_parity_weights(const double *cov_matrix, int n,
                                                     double *out_weights, double tol, int max_iter);
HALA_FIN_EXPORT void   hala_fin_efficient_frontier(const double *expected_returns,
                                                    const double *cov_matrix, int n,
                                                    int n_points, double *out_returns,
                                                    double *out_risks);

/* ================================================================== */
/*  Time Series                                                        */
/* ================================================================== */

HALA_FIN_EXPORT void   hala_fin_log_returns(const double *prices, int n, double *out);
HALA_FIN_EXPORT void   hala_fin_simple_returns(const double *prices, int n, double *out);
HALA_FIN_EXPORT void   hala_fin_rolling_mean(const double *data, int n, int window, double *out);
HALA_FIN_EXPORT void   hala_fin_rolling_std(const double *data, int n, int window, double *out);
HALA_FIN_EXPORT void   hala_fin_ewma(const double *data, int n, double alpha, double *out);
HALA_FIN_EXPORT double hala_fin_autocorrelation(const double *data, int n, int lag);
HALA_FIN_EXPORT void   hala_fin_garch11_fit(const double *returns, int n,
                                             double *omega, double *alpha, double *beta,
                                             int max_iter, double tol);

/* ================================================================== */
/*  Self-test                                                          */
/* ================================================================== */

HALA_FIN_EXPORT void hala_finance_run_tests(void);

/*
 * Phase-1 market-data foundation packet surface.
 *
 * The historical finance API remains available above, while the frozen
 * market-data packet enters through the stable include root instead of the
 * legacy source-tree path.
 */
#include "hala_finance_market_data.h"

#ifdef __cplusplus
}
#endif

#endif /* HALA_FINANCE_H */
