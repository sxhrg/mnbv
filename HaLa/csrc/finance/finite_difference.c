/**
 * finite_difference.c -- Finite difference methods for option pricing
 *
 * Explicit, implicit, and Crank-Nicolson schemes for PDE pricing
 * Pure C11 implementation
 */

#include "../include/hala_finance.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Tridiagonal matrix solver (Thomas algorithm) */
static void solve_tridiagonal(const double *a, const double *b, const double *c,
                              const double *d, int n, double *x) {
    double *c_prime = (double*)malloc(n * sizeof(double));
    double *d_prime = (double*)malloc(n * sizeof(double));

    if (!c_prime || !d_prime) {
        free(c_prime);
        free(d_prime);
        return;
    }

    /* Forward sweep */
    c_prime[0] = c[0] / b[0];
    d_prime[0] = d[0] / b[0];

    for (int i = 1; i < n; i++) {
        double m = b[i] - a[i] * c_prime[i - 1];
        c_prime[i] = (i < n - 1) ? (c[i] / m) : 0.0;
        d_prime[i] = (d[i] - a[i] * d_prime[i - 1]) / m;
    }

    /* Back substitution */
    x[n - 1] = d_prime[n - 1];
    for (int i = n - 2; i >= 0; i--) {
        x[i] = d_prime[i] - c_prime[i] * x[i + 1];
    }

    free(c_prime);
    free(d_prime);
}

/* Explicit finite difference method for European options */
double hala_fin_fd_explicit_european(double S, double K, double T, double r,
                                     double sigma, double q, int is_call,
                                     int n_space, int n_time) {
    /* Grid parameters */
    double S_max = 3.0 * K;
    double dS = S_max / n_space;
    double dt = T / n_time;

    /* Stability check: dt <= dS^2 / (sigma^2 * S_max^2) */
    double stability = dt * sigma * sigma * S_max * S_max / (dS * dS);
    if (stability > 0.5) {
        n_time = (int)(2.0 * stability * n_time) + 1;
        dt = T / n_time;
    }

    /* Allocate grid */
    double *V = (double*)malloc((n_space + 1) * sizeof(double));
    double *V_new = (double*)malloc((n_space + 1) * sizeof(double));

    if (!V || !V_new) {
        free(V);
        free(V_new);
        return 0.0;
    }

    /* Terminal condition */
    for (int i = 0; i <= n_space; i++) {
        double S_i = i * dS;
        V[i] = is_call ? fmax(S_i - K, 0.0) : fmax(K - S_i, 0.0);
    }

    /* Time stepping backward */
    for (int t = n_time - 1; t >= 0; t--) {
        /* Boundary conditions */
        V_new[0] = is_call ? 0.0 : K * exp(-r * (n_time - t) * dt);
        V_new[n_space] = is_call ? S_max - K * exp(-r * (n_time - t) * dt) : 0.0;

        /* Interior points */
        for (int i = 1; i < n_space; i++) {
            double S_i = i * dS;
            double alpha = 0.5 * dt * (sigma * sigma * i * i - (r - q) * i);
            double beta = 1.0 - dt * (sigma * sigma * i * i + r);
            double gamma = 0.5 * dt * (sigma * sigma * i * i + (r - q) * i);

            V_new[i] = alpha * V[i - 1] + beta * V[i] + gamma * V[i + 1];
        }

        /* Swap arrays */
        double *temp = V;
        V = V_new;
        V_new = temp;
    }

    /* Interpolate to get value at S */
    int i_S = (int)(S / dS);
    double result;
    if (i_S >= n_space) {
        result = V[n_space];
    } else {
        double w = (S - i_S * dS) / dS;
        result = V[i_S] * (1.0 - w) + V[i_S + 1] * w;
    }

    free(V);
    free(V_new);
    return result;
}

/* Implicit finite difference method for European options */
double hala_fin_fd_implicit_european(double S, double K, double T, double r,
                                     double sigma, double q, int is_call,
                                     int n_space, int n_time) {
    /* Grid parameters */
    double S_max = 3.0 * K;
    double dS = S_max / n_space;
    double dt = T / n_time;

    /* Allocate grid and tridiagonal matrix */
    double *V = (double*)malloc((n_space + 1) * sizeof(double));
    double *V_new = (double*)malloc((n_space + 1) * sizeof(double));
    double *a = (double*)malloc((n_space - 1) * sizeof(double));
    double *b = (double*)malloc((n_space - 1) * sizeof(double));
    double *c = (double*)malloc((n_space - 1) * sizeof(double));
    double *d = (double*)malloc((n_space - 1) * sizeof(double));

    if (!V || !V_new || !a || !b || !c || !d) {
        free(V); free(V_new); free(a); free(b); free(c); free(d);
        return 0.0;
    }

    /* Terminal condition */
    for (int i = 0; i <= n_space; i++) {
        double S_i = i * dS;
        V[i] = is_call ? fmax(S_i - K, 0.0) : fmax(K - S_i, 0.0);
    }

    /* Time stepping backward */
    for (int t = n_time - 1; t >= 0; t--) {
        /* Boundary conditions */
        V_new[0] = is_call ? 0.0 : K * exp(-r * (n_time - t) * dt);
        V_new[n_space] = is_call ? S_max - K * exp(-r * (n_time - t) * dt) : 0.0;

        /* Set up tridiagonal system for interior points */
        for (int i = 1; i < n_space; i++) {
            double alpha = -0.5 * dt * (sigma * sigma * i * i - (r - q) * i);
            double beta = 1.0 + dt * (sigma * sigma * i * i + r);
            double gamma = -0.5 * dt * (sigma * sigma * i * i + (r - q) * i);

            a[i - 1] = alpha;
            b[i - 1] = beta;
            c[i - 1] = gamma;
            d[i - 1] = V[i];
        }

        /* Adjust for boundary conditions */
        d[0] -= a[0] * V_new[0];
        d[n_space - 2] -= c[n_space - 2] * V_new[n_space];

        /* Solve tridiagonal system */
        solve_tridiagonal(a, b, c, d, n_space - 1, V_new + 1);

        /* Copy to V */
        memcpy(V, V_new, (n_space + 1) * sizeof(double));
    }

    /* Interpolate to get value at S */
    int i_S = (int)(S / dS);
    double result;
    if (i_S >= n_space) {
        result = V[n_space];
    } else {
        double w = (S - i_S * dS) / dS;
        result = V[i_S] * (1.0 - w) + V[i_S + 1] * w;
    }

    free(V); free(V_new); free(a); free(b); free(c); free(d);
    return result;
}

/* Crank-Nicolson finite difference method for European options */
double hala_fin_fd_crank_nicolson_european(double S, double K, double T, double r,
                                           double sigma, double q, int is_call,
                                           int n_space, int n_time) {
    /* Grid parameters */
    double S_max = 3.0 * K;
    double dS = S_max / n_space;
    double dt = T / n_time;

    /* Allocate grid and matrices */
    double *V = (double*)malloc((n_space + 1) * sizeof(double));
    double *V_new = (double*)malloc((n_space + 1) * sizeof(double));
    double *a = (double*)malloc((n_space - 1) * sizeof(double));
    double *b = (double*)malloc((n_space - 1) * sizeof(double));
    double *c = (double*)malloc((n_space - 1) * sizeof(double));
    double *d = (double*)malloc((n_space - 1) * sizeof(double));

    if (!V || !V_new || !a || !b || !c || !d) {
        free(V); free(V_new); free(a); free(b); free(c); free(d);
        return 0.0;
    }

    /* Terminal condition */
    for (int i = 0; i <= n_space; i++) {
        double S_i = i * dS;
        V[i] = is_call ? fmax(S_i - K, 0.0) : fmax(K - S_i, 0.0);
    }

    /* Time stepping backward */
    for (int t = n_time - 1; t >= 0; t--) {
        /* Boundary conditions */
        V_new[0] = is_call ? 0.0 : K * exp(-r * (n_time - t) * dt);
        V_new[n_space] = is_call ? S_max - K * exp(-r * (n_time - t) * dt) : 0.0;

        /* Set up tridiagonal system (Crank-Nicolson) */
        for (int i = 1; i < n_space; i++) {
            double alpha = -0.25 * dt * (sigma * sigma * i * i - (r - q) * i);
            double beta = 1.0 + 0.5 * dt * (sigma * sigma * i * i + r);
            double gamma = -0.25 * dt * (sigma * sigma * i * i + (r - q) * i);

            a[i - 1] = alpha;
            b[i - 1] = beta;
            c[i - 1] = gamma;

            /* Right-hand side from explicit part */
            double alpha_exp = 0.25 * dt * (sigma * sigma * i * i - (r - q) * i);
            double beta_exp = 1.0 - 0.5 * dt * (sigma * sigma * i * i + r);
            double gamma_exp = 0.25 * dt * (sigma * sigma * i * i + (r - q) * i);

            d[i - 1] = alpha_exp * V[i - 1] + beta_exp * V[i] + gamma_exp * V[i + 1];
        }

        /* Adjust for boundary conditions */
        d[0] -= a[0] * V_new[0];
        d[n_space - 2] -= c[n_space - 2] * V_new[n_space];

        /* Solve tridiagonal system */
        solve_tridiagonal(a, b, c, d, n_space - 1, V_new + 1);

        /* Copy to V */
        memcpy(V, V_new, (n_space + 1) * sizeof(double));
    }

    /* Interpolate to get value at S */
    int i_S = (int)(S / dS);
    double result;
    if (i_S >= n_space) {
        result = V[n_space];
    } else {
        double w = (S - i_S * dS) / dS;
        result = V[i_S] * (1.0 - w) + V[i_S + 1] * w;
    }

    free(V); free(V_new); free(a); free(b); free(c); free(d);
    return result;
}

/* American option pricing using implicit finite difference */
double hala_fin_fd_american(double S, double K, double T, double r,
                            double sigma, double q, int is_call,
                            int n_space, int n_time) {
    /* Grid parameters */
    double S_max = 3.0 * K;
    double dS = S_max / n_space;
    double dt = T / n_time;

    /* Allocate grid */
    double *V = (double*)malloc((n_space + 1) * sizeof(double));
    double *V_new = (double*)malloc((n_space + 1) * sizeof(double));
    double *a = (double*)malloc((n_space - 1) * sizeof(double));
    double *b = (double*)malloc((n_space - 1) * sizeof(double));
    double *c = (double*)malloc((n_space - 1) * sizeof(double));
    double *d = (double*)malloc((n_space - 1) * sizeof(double));

    if (!V || !V_new || !a || !b || !c || !d) {
        free(V); free(V_new); free(a); free(b); free(c); free(d);
        return 0.0;
    }

    /* Terminal condition */
    for (int i = 0; i <= n_space; i++) {
        double S_i = i * dS;
        V[i] = is_call ? fmax(S_i - K, 0.0) : fmax(K - S_i, 0.0);
    }

    /* Time stepping backward */
    for (int t = n_time - 1; t >= 0; t--) {
        /* Boundary conditions */
        V_new[0] = is_call ? 0.0 : K;
        V_new[n_space] = is_call ? S_max - K : 0.0;

        /* Set up tridiagonal system */
        for (int i = 1; i < n_space; i++) {
            double alpha = -0.5 * dt * (sigma * sigma * i * i - (r - q) * i);
            double beta = 1.0 + dt * (sigma * sigma * i * i + r);
            double gamma = -0.5 * dt * (sigma * sigma * i * i + (r - q) * i);

            a[i - 1] = alpha;
            b[i - 1] = beta;
            c[i - 1] = gamma;
            d[i - 1] = V[i];
        }

        /* Adjust for boundary conditions */
        d[0] -= a[0] * V_new[0];
        d[n_space - 2] -= c[n_space - 2] * V_new[n_space];

        /* Solve tridiagonal system */
        solve_tridiagonal(a, b, c, d, n_space - 1, V_new + 1);

        /* Apply early exercise constraint */
        for (int i = 1; i < n_space; i++) {
            double S_i = i * dS;
            double exercise_value = is_call ? fmax(S_i - K, 0.0) : fmax(K - S_i, 0.0);
            V_new[i] = fmax(V_new[i], exercise_value);
        }

        /* Copy to V */
        memcpy(V, V_new, (n_space + 1) * sizeof(double));
    }

    /* Interpolate to get value at S */
    int i_S = (int)(S / dS);
    double result;
    if (i_S >= n_space) {
        result = V[n_space];
    } else {
        double w = (S - i_S * dS) / dS;
        result = V[i_S] * (1.0 - w) + V[i_S + 1] * w;
    }

    free(V); free(V_new); free(a); free(b); free(c); free(d);
    return result;
}
