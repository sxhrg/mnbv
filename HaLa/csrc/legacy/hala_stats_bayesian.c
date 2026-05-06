/******************************************************************************
 * hala_stats_bayesian.c
 *
 * Bayesian statistics: MCMC (Metropolis-Hastings, Gibbs, HMC, NUTS-like),
 * conjugate priors, variational inference (mean-field, ELBO), Bayesian
 * linear regression, Gaussian processes, model comparison (BIC, Bayes factor),
 * posterior predictive, credible intervals, hierarchical models.
 *
 * Pure C11, no external dependencies beyond math.h/stdlib.h/string.h.
 ******************************************************************************/

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_BAYES_MAX_DIM     128
#define HALA_BAYES_MAX_SAMPLES 100000
#define HALA_BAYES_EPS         1e-12

/* ========================================================================== */
/*  Random number utilities (xoshiro256** PRNG)                                */
/* ========================================================================== */

typedef struct {
    unsigned long long s[4];
} hala_bayes_rng_t;

static unsigned long long hala_bayes__rotl(unsigned long long x, int k) {
    return (x << k) | (x >> (64 - k));
}

static unsigned long long hala_bayes__rng_next(hala_bayes_rng_t *rng) {
    unsigned long long *s = rng->s;
    unsigned long long result = hala_bayes__rotl(s[1] * 5, 7) * 9;
    unsigned long long t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t;
    s[3] = hala_bayes__rotl(s[3], 45);
    return result;
}

static void hala_bayes_rng_seed(hala_bayes_rng_t *rng, unsigned long long seed) {
    /* SplitMix64 to initialize state */
    for (int i = 0; i < 4; i++) {
        seed += 0x9e3779b97f4a7c15ULL;
        unsigned long long z = seed;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        rng->s[i] = z ^ (z >> 31);
    }
}

/* Uniform [0, 1) */
static double hala_bayes__uniform(hala_bayes_rng_t *rng) {
    return (double)(hala_bayes__rng_next(rng) >> 11) * 0x1.0p-53;
}

/* Standard normal via Box-Muller */
static double hala_bayes__randn(hala_bayes_rng_t *rng) {
    double u1 = hala_bayes__uniform(rng);
    double u2 = hala_bayes__uniform(rng);
    if (u1 < 1e-15) u1 = 1e-15;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* Gamma distribution via Marsaglia-Tsang */
static double hala_bayes__rand_gamma(hala_bayes_rng_t *rng, double shape, double scale) {
    if (shape < 1.0) {
        double u = hala_bayes__uniform(rng);
        return hala_bayes__rand_gamma(rng, shape + 1.0, scale) * pow(u, 1.0 / shape);
    }
    double d = shape - 1.0 / 3.0;
    double c = 1.0 / sqrt(9.0 * d);
    for (;;) {
        double x, v;
        do {
            x = hala_bayes__randn(rng);
            v = 1.0 + c * x;
        } while (v <= 0.0);
        v = v * v * v;
        double u = hala_bayes__uniform(rng);
        if (u < 1.0 - 0.0331 * (x * x) * (x * x)) return d * v * scale;
        if (log(u) < 0.5 * x * x + d * (1.0 - v + log(v))) return d * v * scale;
    }
}

/* Beta distribution */
static double hala_bayes__rand_beta(hala_bayes_rng_t *rng, double a, double b) {
    double x = hala_bayes__rand_gamma(rng, a, 1.0);
    double y = hala_bayes__rand_gamma(rng, b, 1.0);
    return x / (x + y + HALA_BAYES_EPS);
}

/* Dirichlet distribution */
static void hala_bayes__rand_dirichlet(hala_bayes_rng_t *rng, const double *alpha,
                                        int k, double *out) {
    double sum = 0.0;
    for (int i = 0; i < k; i++) {
        out[i] = hala_bayes__rand_gamma(rng, alpha[i], 1.0);
        sum += out[i];
    }
    for (int i = 0; i < k; i++) out[i] /= sum;
}

/* Multivariate normal: x = mu + L*z where L is Cholesky of Sigma */
static void hala_bayes__rand_mvn(hala_bayes_rng_t *rng, const double *mu,
                                  const double *L, int n, double *out) {
    double *z = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) z[i] = hala_bayes__randn(rng);
    for (int i = 0; i < n; i++) {
        out[i] = mu[i];
        for (int j = 0; j <= i; j++)
            out[i] += L[i * n + j] * z[j];
    }
    free(z);
}

/* ========================================================================== */
/*  Math utilities                                                             */
/* ========================================================================== */

static double hala_bayes__logsumexp(const double *x, int n) {
    double mx = x[0];
    for (int i = 1; i < n; i++) if (x[i] > mx) mx = x[i];
    double s = 0.0;
    for (int i = 0; i < n; i++) s += exp(x[i] - mx);
    return mx + log(s);
}

static double hala_bayes__lgamma(double x) {
    /* Stirling approximation for lgamma */
    if (x <= 0.0) return 0.0;
    if (x < 7.0) {
        double prod = 1.0;
        while (x < 7.0) { prod *= x; x += 1.0; }
        return hala_bayes__lgamma(x) - log(prod);
    }
    return (x - 0.5) * log(x) - x + 0.5 * log(2.0 * M_PI)
           + 1.0 / (12.0 * x) - 1.0 / (360.0 * x * x * x);
}

static double hala_bayes__digamma(double x) {
    double result = 0.0;
    while (x < 6.0) { result -= 1.0 / x; x += 1.0; }
    result += log(x) - 0.5 / x - 1.0 / (12.0 * x * x)
              + 1.0 / (120.0 * x * x * x * x);
    return result;
}

static double hala_bayes__dot(const double *a, const double *b, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static void hala_bayes__matvec(const double *A, const double *x, double *y,
                                int m, int n) {
    for (int i = 0; i < m; i++) {
        double s = 0.0;
        for (int j = 0; j < n; j++) s += A[i * n + j] * x[j];
        y[i] = s;
    }
}

static int hala_bayes__cholesky(double *A, int n) {
    for (int i = 0; i < n; i++) {
        for (int j = 0; j <= i; j++) {
            double s = A[i * n + j];
            for (int k = 0; k < j; k++) s -= A[i * n + k] * A[j * n + k];
            if (i == j) {
                if (s <= 0.0) return -1;
                A[i * n + j] = sqrt(s);
            } else {
                A[i * n + j] = s / A[j * n + j];
            }
        }
        for (int j = i + 1; j < n; j++) A[i * n + j] = 0.0;
    }
    return 0;
}

static void hala_bayes__cholesky_solve(const double *L, const double *b,
                                        double *x, int n) {
    double *y = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) {
        double s = b[i];
        for (int j = 0; j < i; j++) s -= L[i * n + j] * y[j];
        y[i] = s / L[i * n + i];
    }
    for (int i = n - 1; i >= 0; i--) {
        double s = y[i];
        for (int j = i + 1; j < n; j++) s -= L[j * n + i] * x[j];
        x[i] = s / L[i * n + i];
    }
    free(y);
}

static int hala_bayes__solve_linear(const double *A, const double *b,
                                     double *x, int n) {
    double *M = (double *)malloc((size_t)(n * n) * sizeof(double));
    double *rhs = (double *)malloc((size_t)n * sizeof(double));
    memcpy(M, A, (size_t)(n * n) * sizeof(double));
    memcpy(rhs, b, (size_t)n * sizeof(double));
    for (int k = 0; k < n; k++) {
        int maxrow = k; double maxval = fabs(M[k * n + k]);
        for (int i = k + 1; i < n; i++)
            if (fabs(M[i * n + k]) > maxval) { maxval = fabs(M[i * n + k]); maxrow = i; }
        if (maxval < 1e-15) { free(M); free(rhs); return -1; }
        if (maxrow != k) {
            for (int j = 0; j < n; j++) {
                double t = M[k*n+j]; M[k*n+j] = M[maxrow*n+j]; M[maxrow*n+j] = t;
            }
            double t = rhs[k]; rhs[k] = rhs[maxrow]; rhs[maxrow] = t;
        }
        for (int i = k + 1; i < n; i++) {
            double f = M[i*n+k] / M[k*n+k];
            for (int j = k+1; j < n; j++) M[i*n+j] -= f * M[k*n+j];
            rhs[i] -= f * rhs[k];
        }
    }
    for (int i = n-1; i >= 0; i--) {
        double s = rhs[i];
        for (int j = i+1; j < n; j++) s -= M[i*n+j] * x[j];
        x[i] = s / M[i*n+i];
    }
    free(M); free(rhs);
    return 0;
}

/* ========================================================================== */
/*  Type definitions                                                           */
/* ========================================================================== */

typedef double (*hala_bayes_logpdf_fn)(const double *theta, int d, void *data);
typedef void   (*hala_bayes_grad_logpdf_fn)(const double *theta, int d,
                                             double *grad, void *data);

typedef struct {
    double *samples;    /* n_samples x dim, row-major */
    double *log_probs;  /* n_samples */
    int     n_samples;
    int     dim;
    int     n_accepted;
    double  accept_rate;
} hala_bayes_mcmc_result_t;

typedef struct {
    int     n_samples;
    int     n_burnin;
    int     thin;
    double  step_size;
    double *proposal_scale; /* dim-length, per-dimension proposal std */
    int     verbose;
    void   *user_data;
} hala_bayes_mcmc_config_t;

/* ========================================================================== */
/*  1. Metropolis-Hastings                                                     */
/* ========================================================================== */

int hala_bayes_metropolis_hastings(hala_bayes_logpdf_fn log_target,
                                    int dim, double *theta0,
                                    hala_bayes_mcmc_config_t *cfg,
                                    hala_bayes_mcmc_result_t *res,
                                    hala_bayes_rng_t *rng) {
    int n_total = cfg->n_samples + cfg->n_burnin;
    int thin = cfg->thin > 0 ? cfg->thin : 1;
    void *ud = cfg->user_data;

    double *theta = (double *)malloc((size_t)dim * sizeof(double));
    double *theta_prop = (double *)malloc((size_t)dim * sizeof(double));
    memcpy(theta, theta0, (size_t)dim * sizeof(double));

    res->dim = dim;
    res->n_samples = cfg->n_samples;
    res->samples = (double *)malloc((size_t)(cfg->n_samples * dim) * sizeof(double));
    res->log_probs = (double *)malloc((size_t)cfg->n_samples * sizeof(double));
    res->n_accepted = 0;

    double log_p = log_target(theta, dim, ud);
    int sample_idx = 0;

    for (int t = 0; t < n_total; t++) {
        /* Propose */
        for (int i = 0; i < dim; i++) {
            double scale = (cfg->proposal_scale) ? cfg->proposal_scale[i] : 1.0;
            theta_prop[i] = theta[i] + scale * hala_bayes__randn(rng);
        }

        double log_p_prop = log_target(theta_prop, dim, ud);
        double log_alpha = log_p_prop - log_p;

        /* Accept/reject */
        if (log(hala_bayes__uniform(rng) + HALA_BAYES_EPS) < log_alpha) {
            memcpy(theta, theta_prop, (size_t)dim * sizeof(double));
            log_p = log_p_prop;
            if (t >= cfg->n_burnin) res->n_accepted++;
        }

        /* Store sample */
        if (t >= cfg->n_burnin && ((t - cfg->n_burnin) % thin == 0)) {
            if (sample_idx < cfg->n_samples) {
                memcpy(&res->samples[sample_idx * dim], theta,
                       (size_t)dim * sizeof(double));
                res->log_probs[sample_idx] = log_p;
                sample_idx++;
            }
        }
    }
    res->n_samples = sample_idx;
    res->accept_rate = (double)res->n_accepted / (double)(n_total - cfg->n_burnin);
    memcpy(theta0, theta, (size_t)dim * sizeof(double));
    free(theta); free(theta_prop);
    return 0;
}

/* ========================================================================== */
/*  2. Hamiltonian Monte Carlo (HMC)                                           */
/* ========================================================================== */

int hala_bayes_hmc(hala_bayes_logpdf_fn log_target,
                    hala_bayes_grad_logpdf_fn grad_log_target,
                    int dim, double *theta0, int n_leapfrog,
                    hala_bayes_mcmc_config_t *cfg,
                    hala_bayes_mcmc_result_t *res,
                    hala_bayes_rng_t *rng) {
    int n_total = cfg->n_samples + cfg->n_burnin;
    int thin = cfg->thin > 0 ? cfg->thin : 1;
    double eps = cfg->step_size > 0 ? cfg->step_size : 0.01;
    void *ud = cfg->user_data;

    double *theta = (double *)malloc((size_t)dim * sizeof(double));
    double *theta_prop = (double *)malloc((size_t)dim * sizeof(double));
    double *p = (double *)malloc((size_t)dim * sizeof(double));
    double *p_prop = (double *)malloc((size_t)dim * sizeof(double));
    double *grad = (double *)malloc((size_t)dim * sizeof(double));
    memcpy(theta, theta0, (size_t)dim * sizeof(double));

    res->dim = dim;
    res->n_samples = cfg->n_samples;
    res->samples = (double *)malloc((size_t)(cfg->n_samples * dim) * sizeof(double));
    res->log_probs = (double *)malloc((size_t)cfg->n_samples * sizeof(double));
    res->n_accepted = 0;

    int sample_idx = 0;

    for (int t = 0; t < n_total; t++) {
        /* Sample momentum */
        for (int i = 0; i < dim; i++) p[i] = hala_bayes__randn(rng);

        memcpy(theta_prop, theta, (size_t)dim * sizeof(double));
        memcpy(p_prop, p, (size_t)dim * sizeof(double));

        /* Leapfrog integration */
        grad_log_target(theta_prop, dim, grad, ud);
        for (int i = 0; i < dim; i++) p_prop[i] += 0.5 * eps * grad[i];

        for (int l = 0; l < n_leapfrog; l++) {
            for (int i = 0; i < dim; i++) theta_prop[i] += eps * p_prop[i];
            grad_log_target(theta_prop, dim, grad, ud);
            if (l < n_leapfrog - 1)
                for (int i = 0; i < dim; i++) p_prop[i] += eps * grad[i];
        }
        for (int i = 0; i < dim; i++) p_prop[i] += 0.5 * eps * grad[i];
        /* Negate momentum for reversibility */
        for (int i = 0; i < dim; i++) p_prop[i] = -p_prop[i];

        /* Compute Hamiltonian */
        double log_p_cur = log_target(theta, dim, ud);
        double log_p_prop = log_target(theta_prop, dim, ud);
        double ke_cur = 0.5 * hala_bayes__dot(p, p, dim);
        double ke_prop = 0.5 * hala_bayes__dot(p_prop, p_prop, dim);
        double log_alpha = (log_p_prop - ke_prop) - (log_p_cur - ke_cur);

        if (log(hala_bayes__uniform(rng) + HALA_BAYES_EPS) < log_alpha) {
            memcpy(theta, theta_prop, (size_t)dim * sizeof(double));
            if (t >= cfg->n_burnin) res->n_accepted++;
        }

        if (t >= cfg->n_burnin && ((t - cfg->n_burnin) % thin == 0)) {
            if (sample_idx < cfg->n_samples) {
                memcpy(&res->samples[sample_idx * dim], theta,
                       (size_t)dim * sizeof(double));
                res->log_probs[sample_idx] = log_target(theta, dim, ud);
                sample_idx++;
            }
        }
    }
    res->n_samples = sample_idx;
    res->accept_rate = (double)res->n_accepted / (double)(n_total - cfg->n_burnin);
    memcpy(theta0, theta, (size_t)dim * sizeof(double));
    free(theta); free(theta_prop); free(p); free(p_prop); free(grad);
    return 0;
}

/* ========================================================================== */
/*  3. NUTS-like sampler (simplified No-U-Turn)                                */
/* ========================================================================== */

static double hala_bayes__nuts_kinetic(const double *p, int dim) {
    return 0.5 * hala_bayes__dot(p, p, dim);
}

int hala_bayes_nuts(hala_bayes_logpdf_fn log_target,
                     hala_bayes_grad_logpdf_fn grad_log_target,
                     int dim, double *theta0,
                     hala_bayes_mcmc_config_t *cfg,
                     hala_bayes_mcmc_result_t *res,
                     hala_bayes_rng_t *rng) {
    int n_total = cfg->n_samples + cfg->n_burnin;
    int thin = cfg->thin > 0 ? cfg->thin : 1;
    double eps = cfg->step_size > 0 ? cfg->step_size : 0.01;
    void *ud = cfg->user_data;
    int max_depth = 8;

    double *theta = (double *)malloc((size_t)dim * sizeof(double));
    double *theta_new = (double *)malloc((size_t)dim * sizeof(double));
    double *p0 = (double *)malloc((size_t)dim * sizeof(double));
    double *theta_f = (double *)malloc((size_t)dim * sizeof(double));
    double *theta_b = (double *)malloc((size_t)dim * sizeof(double));
    double *p_f = (double *)malloc((size_t)dim * sizeof(double));
    double *p_b = (double *)malloc((size_t)dim * sizeof(double));
    double *grad = (double *)malloc((size_t)dim * sizeof(double));
    memcpy(theta, theta0, (size_t)dim * sizeof(double));

    res->dim = dim;
    res->n_samples = cfg->n_samples;
    res->samples = (double *)malloc((size_t)(cfg->n_samples * dim) * sizeof(double));
    res->log_probs = (double *)malloc((size_t)cfg->n_samples * sizeof(double));
    res->n_accepted = 0;

    int sample_idx = 0;

    for (int t = 0; t < n_total; t++) {
        /* Sample momentum */
        for (int i = 0; i < dim; i++) p0[i] = hala_bayes__randn(rng);

        double log_p0 = log_target(theta, dim, ud);
        double H0 = log_p0 - hala_bayes__nuts_kinetic(p0, dim);

        memcpy(theta_f, theta, (size_t)dim * sizeof(double));
        memcpy(theta_b, theta, (size_t)dim * sizeof(double));
        memcpy(p_f, p0, (size_t)dim * sizeof(double));
        memcpy(p_b, p0, (size_t)dim * sizeof(double));
        memcpy(theta_new, theta, (size_t)dim * sizeof(double));

        int n_valid = 1;
        int uturn = 0;

        for (int depth = 0; depth < max_depth && !uturn; depth++) {
            /* Randomly choose forward or backward */
            int direction = (hala_bayes__uniform(rng) < 0.5) ? 1 : -1;
            int steps = 1 << depth;

            double *th = (direction == 1) ? theta_f : theta_b;
            double *pp = (direction == 1) ? p_f : p_b;

            for (int s = 0; s < steps; s++) {
                /* Leapfrog step */
                grad_log_target(th, dim, grad, ud);
                for (int i = 0; i < dim; i++)
                    pp[i] += 0.5 * eps * (double)direction * grad[i];
                for (int i = 0; i < dim; i++)
                    th[i] += eps * (double)direction * pp[i];
                grad_log_target(th, dim, grad, ud);
                for (int i = 0; i < dim; i++)
                    pp[i] += 0.5 * eps * (double)direction * grad[i];

                double log_p_new = log_target(th, dim, ud);
                double H_new = log_p_new - hala_bayes__nuts_kinetic(pp, dim);

                /* Metropolis check within slice */
                if (H_new > H0 - 1000.0) {
                    n_valid++;
                    if (hala_bayes__uniform(rng) < 1.0 / (double)n_valid)
                        memcpy(theta_new, th, (size_t)dim * sizeof(double));
                }
            }

            /* U-turn check */
            double dot_f = 0.0, dot_b = 0.0;
            for (int i = 0; i < dim; i++) {
                dot_f += (theta_f[i] - theta_b[i]) * p_f[i];
                dot_b += (theta_f[i] - theta_b[i]) * p_b[i];
            }
            if (dot_f < 0.0 || dot_b < 0.0) uturn = 1;
        }

        memcpy(theta, theta_new, (size_t)dim * sizeof(double));
        if (t >= cfg->n_burnin) res->n_accepted++;

        if (t >= cfg->n_burnin && ((t - cfg->n_burnin) % thin == 0)) {
            if (sample_idx < cfg->n_samples) {
                memcpy(&res->samples[sample_idx * dim], theta,
                       (size_t)dim * sizeof(double));
                res->log_probs[sample_idx] = log_target(theta, dim, ud);
                sample_idx++;
            }
        }
    }
    res->n_samples = sample_idx;
    res->accept_rate = (double)res->n_accepted / (double)(n_total - cfg->n_burnin);
    memcpy(theta0, theta, (size_t)dim * sizeof(double));
    free(theta); free(theta_new); free(p0);
    free(theta_f); free(theta_b); free(p_f); free(p_b); free(grad);
    return 0;
}

/* ========================================================================== */
/*  4. Gibbs Sampler (component-wise MH)                                       */
/* ========================================================================== */

typedef double (*hala_bayes_conditional_fn)(const double *theta, int dim,
                                             int component, void *data,
                                             hala_bayes_rng_t *rng);

int hala_bayes_gibbs(hala_bayes_conditional_fn *conditionals,
                      int dim, double *theta0,
                      hala_bayes_mcmc_config_t *cfg,
                      hala_bayes_mcmc_result_t *res,
                      hala_bayes_rng_t *rng) {
    int n_total = cfg->n_samples + cfg->n_burnin;
    int thin = cfg->thin > 0 ? cfg->thin : 1;
    void *ud = cfg->user_data;

    double *theta = (double *)malloc((size_t)dim * sizeof(double));
    memcpy(theta, theta0, (size_t)dim * sizeof(double));

    res->dim = dim;
    res->n_samples = cfg->n_samples;
    res->samples = (double *)malloc((size_t)(cfg->n_samples * dim) * sizeof(double));
    res->log_probs = NULL;
    res->n_accepted = 0;

    int sample_idx = 0;

    for (int t = 0; t < n_total; t++) {
        for (int j = 0; j < dim; j++) {
            theta[j] = conditionals[j](theta, dim, j, ud, rng);
        }

        if (t >= cfg->n_burnin && ((t - cfg->n_burnin) % thin == 0)) {
            if (sample_idx < cfg->n_samples) {
                memcpy(&res->samples[sample_idx * dim], theta,
                       (size_t)dim * sizeof(double));
                sample_idx++;
            }
        }
    }
    res->n_samples = sample_idx;
    res->accept_rate = 1.0; /* Gibbs always accepts */
    memcpy(theta0, theta, (size_t)dim * sizeof(double));
    free(theta);
    return 0;
}

/* ========================================================================== */
/*  5. Conjugate Prior Updates                                                 */
/* ========================================================================== */

/* Normal-Normal: prior N(mu0, sigma0^2), likelihood N(mu, sigma^2/n) */
typedef struct {
    double mu;
    double sigma2;
} hala_bayes_normal_t;

hala_bayes_normal_t hala_bayes_conjugate_normal_normal(
        double mu0, double sigma0_sq, double x_bar, double sigma_sq, int n) {
    hala_bayes_normal_t post;
    double prec0 = 1.0 / sigma0_sq;
    double prec_data = (double)n / sigma_sq;
    double prec_post = prec0 + prec_data;
    post.sigma2 = 1.0 / prec_post;
    post.mu = (prec0 * mu0 + prec_data * x_bar) / prec_post;
    return post;
}

/* Normal-InverseGamma: prior IG(a0, b0), data sum of squares */
typedef struct {
    double alpha;
    double beta;
} hala_bayes_invgamma_t;

hala_bayes_invgamma_t hala_bayes_conjugate_normal_invgamma(
        double a0, double b0, const double *data, int n, double mu) {
    hala_bayes_invgamma_t post;
    post.alpha = a0 + 0.5 * (double)n;
    double ss = 0.0;
    for (int i = 0; i < n; i++) ss += (data[i] - mu) * (data[i] - mu);
    post.beta = b0 + 0.5 * ss;
    return post;
}

/* Beta-Binomial: prior Beta(a0, b0), data k successes out of n */
typedef struct {
    double alpha;
    double beta;
} hala_bayes_beta_t;

hala_bayes_beta_t hala_bayes_conjugate_beta_binomial(
        double a0, double b0, int k, int n) {
    hala_bayes_beta_t post;
    post.alpha = a0 + (double)k;
    post.beta = b0 + (double)(n - k);
    return post;
}

/* Gamma-Poisson: prior Gamma(a0, b0), data sum and count */
typedef struct {
    double shape;
    double rate;
} hala_bayes_gamma_t;

hala_bayes_gamma_t hala_bayes_conjugate_gamma_poisson(
        double a0, double b0, double sum_x, int n) {
    hala_bayes_gamma_t post;
    post.shape = a0 + sum_x;
    post.rate = b0 + (double)n;
    return post;
}

/* Dirichlet-Multinomial: prior Dir(alpha0), data counts */
void hala_bayes_conjugate_dirichlet_multinomial(
        const double *alpha0, const int *counts, int k, double *alpha_post) {
    for (int i = 0; i < k; i++)
        alpha_post[i] = alpha0[i] + (double)counts[i];
}

/* Normal-InverseWishart for multivariate normal */
typedef struct {
    double *mu;       /* d-vector */
    double *Sigma;    /* d x d matrix */
    double  kappa;
    double  nu;
    double *Psi;      /* d x d scale matrix */
} hala_bayes_niw_t;

void hala_bayes_conjugate_niw_update(
        const double *mu0, double kappa0, double nu0, const double *Psi0,
        const double *data, int n, int d,
        double *mu_post, double *kappa_post, double *nu_post, double *Psi_post) {
    /* Compute sample mean */
    double *x_bar = (double *)calloc((size_t)d, sizeof(double));
    for (int i = 0; i < n; i++)
        for (int j = 0; j < d; j++)
            x_bar[j] += data[i * d + j];
    for (int j = 0; j < d; j++) x_bar[j] /= (double)n;

    *kappa_post = kappa0 + (double)n;
    *nu_post = nu0 + (double)n;

    for (int j = 0; j < d; j++)
        mu_post[j] = (kappa0 * mu0[j] + (double)n * x_bar[j]) / (*kappa_post);

    /* Scatter matrix */
    double *S = (double *)calloc((size_t)(d * d), sizeof(double));
    for (int i = 0; i < n; i++)
        for (int j = 0; j < d; j++)
            for (int k = 0; k < d; k++)
                S[j * d + k] += (data[i * d + j] - x_bar[j]) *
                                 (data[i * d + k] - x_bar[k]);

    double *diff = (double *)malloc((size_t)d * sizeof(double));
    for (int j = 0; j < d; j++) diff[j] = x_bar[j] - mu0[j];

    for (int j = 0; j < d; j++)
        for (int k = 0; k < d; k++)
            Psi_post[j * d + k] = Psi0[j * d + k] + S[j * d + k]
                + (kappa0 * (double)n / (*kappa_post)) * diff[j] * diff[k];

    free(x_bar); free(S); free(diff);
}

/* ========================================================================== */
/*  6. Bayesian Linear Regression                                              */
/*     y = X*beta + eps, eps ~ N(0, sigma^2 I)                                 */
/*     Prior: beta ~ N(mu0, Sigma0), sigma^2 ~ IG(a0, b0)                     */
/* ========================================================================== */

typedef struct {
    double *beta_mean;   /* posterior mean of beta (p-vector) */
    double *beta_cov;    /* posterior covariance of beta (p x p) */
    double  sigma2_a;    /* posterior IG shape */
    double  sigma2_b;    /* posterior IG scale */
    double  log_marginal; /* log marginal likelihood */
} hala_bayes_linreg_result_t;

int hala_bayes_linear_regression(
        const double *X, const double *y, int n, int p,
        const double *mu0, const double *Sigma0_inv,
        double a0, double b0,
        hala_bayes_linreg_result_t *res) {
    /* Posterior: beta | sigma^2, y ~ N(mu_n, Sigma_n) */
    /* Sigma_n^{-1} = Sigma0^{-1} + (1/sigma^2) X^T X */
    /* For known sigma^2 = 1 initially, iterate */

    double *XtX = (double *)calloc((size_t)(p * p), sizeof(double));
    double *Xty = (double *)calloc((size_t)p, sizeof(double));

    /* X^T X */
    for (int i = 0; i < p; i++)
        for (int j = 0; j < p; j++)
            for (int k = 0; k < n; k++)
                XtX[i * p + j] += X[k * p + i] * X[k * p + j];

    /* X^T y */
    for (int i = 0; i < p; i++)
        for (int k = 0; k < n; k++)
            Xty[i] += X[k * p + i] * y[k];

    /* Posterior precision: Lambda_n = Sigma0_inv + XtX */
    double *Lambda_n = (double *)malloc((size_t)(p * p) * sizeof(double));
    for (int i = 0; i < p * p; i++)
        Lambda_n[i] = Sigma0_inv[i] + XtX[i];

    /* Posterior mean: mu_n = Lambda_n^{-1} (Sigma0_inv * mu0 + Xty) */
    double *rhs = (double *)malloc((size_t)p * sizeof(double));
    hala_bayes__matvec(Sigma0_inv, mu0, rhs, p, p);
    for (int i = 0; i < p; i++) rhs[i] += Xty[i];

    res->beta_mean = (double *)malloc((size_t)p * sizeof(double));
    hala_bayes__solve_linear(Lambda_n, rhs, res->beta_mean, p);

    /* Posterior covariance (invert Lambda_n) */
    res->beta_cov = (double *)malloc((size_t)(p * p) * sizeof(double));
    double *eye_col = (double *)calloc((size_t)p, sizeof(double));
    double *col = (double *)malloc((size_t)p * sizeof(double));
    for (int j = 0; j < p; j++) {
        memset(eye_col, 0, (size_t)p * sizeof(double));
        eye_col[j] = 1.0;
        hala_bayes__solve_linear(Lambda_n, eye_col, col, p);
        for (int i = 0; i < p; i++)
            res->beta_cov[i * p + j] = col[i];
    }

    /* Posterior for sigma^2: IG(a_n, b_n) */
    double *resid = (double *)malloc((size_t)n * sizeof(double));
    hala_bayes__matvec(X, res->beta_mean, resid, n, p);
    double ss = 0.0;
    for (int i = 0; i < n; i++) {
        resid[i] = y[i] - resid[i];
        ss += resid[i] * resid[i];
    }
    res->sigma2_a = a0 + 0.5 * (double)n;
    res->sigma2_b = b0 + 0.5 * ss;

    /* Log marginal likelihood (approximate) */
    double log_det_Lambda = 0.0;
    double *L_tmp = (double *)malloc((size_t)(p * p) * sizeof(double));
    memcpy(L_tmp, Lambda_n, (size_t)(p * p) * sizeof(double));
    if (hala_bayes__cholesky(L_tmp, p) == 0) {
        for (int i = 0; i < p; i++) log_det_Lambda += 2.0 * log(L_tmp[i * p + i]);
    }
    res->log_marginal = -0.5 * (double)n * log(2.0 * M_PI)
                        - 0.5 * log_det_Lambda
                        - 0.5 * ss;

    free(XtX); free(Xty); free(Lambda_n); free(rhs);
    free(eye_col); free(col); free(resid); free(L_tmp);
    return 0;
}
