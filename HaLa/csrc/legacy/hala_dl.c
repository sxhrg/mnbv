/**
 * hala_dl.c -- HaLa C core: Deep Learning primitives
 *
 * Pure C11, self-contained.  Implements tensor creation, GEMM with loop
 * tiling, activation functions (ReLU, Sigmoid, Softmax), cross-entropy
 * loss, 2-D convolution, batch normalisation, and the Adam optimiser.
 *
 * Copyright (c) HaLa Project
 */

#include "hala_algorithms.h"
#include "hala_memory.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ========================================================================
 * Constants
 * ======================================================================== */

#define HALA_DL_TILE_SIZE  32   /* cache-friendly tile width for GEMM */
#define HALA_DL_EPS        1e-12

/* ========================================================================
 * HalaTensor
 * ======================================================================== */

struct HalaTensor {
    int     shape[8];   /* up to 8 dimensions                       */
    int     strides[8]; /* element strides for each dimension        */
    int     ndim;       /* number of dimensions                      */
    int     size;       /* total number of elements                  */
    double *data;       /* contiguous row-major storage              */
};

/**
 * Create a tensor with the given shape.
 * Data is zero-initialised.  Returns NULL on failure.
 */
HalaTensor *hala_dl_tensor_create(const int *shape, int ndim)
{
    if (!shape || ndim <= 0 || ndim > 8) return NULL;

    HalaTensor *t = (HalaTensor *)calloc(1, sizeof(HalaTensor));
    if (!t) return NULL;

    t->ndim = ndim;
    t->size = 1;
    for (int i = 0; i < ndim; i++) {
        t->shape[i] = shape[i];
        t->size *= shape[i];
    }

    /* Row-major strides */
    t->strides[ndim - 1] = 1;
    for (int i = ndim - 2; i >= 0; i--)
        t->strides[i] = t->strides[i + 1] * t->shape[i + 1];

    t->data = (double *)calloc((size_t)t->size, sizeof(double));
    if (!t->data) { free(t); return NULL; }

    return t;
}

/**
 * Free a tensor and its data.
 */
void hala_dl_tensor_free(HalaTensor *t)
{
    if (!t) return;
    free(t->data);
    free(t);
}

/* ========================================================================
 * GEMM  --  C(M x N) = A(M x K) * B(K x N)
 *
 * Uses loop tiling (blocking) for better cache utilisation.
 * ======================================================================== */

void hala_dl_gemm(const double *A, const double *B, double *C,
                  int M, int N, int K)
{
    if (!A || !B || !C) return;

    memset(C, 0, (size_t)M * N * sizeof(double));

    const int T = HALA_DL_TILE_SIZE;

    for (int i0 = 0; i0 < M; i0 += T) {
        int imax = (i0 + T < M) ? i0 + T : M;
        for (int k0 = 0; k0 < K; k0 += T) {
            int kmax = (k0 + T < K) ? k0 + T : K;
            for (int j0 = 0; j0 < N; j0 += T) {
                int jmax = (j0 + T < N) ? j0 + T : N;

                /* Micro-kernel: multiply the tile */
                for (int i = i0; i < imax; i++) {
                    for (int k = k0; k < kmax; k++) {
                        double a_ik = A[i * K + k];
                        for (int j = j0; j < jmax; j++)
                            C[i * N + j] += a_ik * B[k * N + j];
                    }
                }
            }
        }
    }
}

/* ========================================================================
 * Activation functions
 * ======================================================================== */

/**
 * ReLU: y[i] = max(0, x[i])
 */
void hala_dl_relu(const double *x, double *y, int n)
{
    if (!x || !y) return;
    for (int i = 0; i < n; i++)
        y[i] = (x[i] > 0.0) ? x[i] : 0.0;
}

/**
 * Sigmoid: y[i] = 1 / (1 + exp(-x[i]))
 * Clamped to avoid overflow.
 */
void hala_dl_sigmoid(const double *x, double *y, int n)
{
    if (!x || !y) return;
    for (int i = 0; i < n; i++) {
        double v = x[i];
        if (v > 500.0)       y[i] = 1.0;
        else if (v < -500.0) y[i] = 0.0;
        else                 y[i] = 1.0 / (1.0 + exp(-v));
    }
}

/**
 * Softmax with numerical stability: subtract max before exp.
 * y[i] = exp(x[i] - max) / sum(exp(x[j] - max))
 */
void hala_dl_softmax(const double *x, double *y, int n)
{
    if (!x || !y || n <= 0) return;

    /* Find max for numerical stability */
    double mx = x[0];
    for (int i = 1; i < n; i++)
        if (x[i] > mx) mx = x[i];

    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        y[i] = exp(x[i] - mx);
        sum += y[i];
    }

    if (sum < HALA_DL_EPS) sum = HALA_DL_EPS;
    for (int i = 0; i < n; i++)
        y[i] /= sum;
}

/* ========================================================================
 * Cross-entropy loss
 *
 * pred:   (n x classes) row-major probability matrix (after softmax)
 * target: (n)           integer class labels  0..classes-1
 * loss:   scalar output = -1/n * sum_i log(pred[i, target[i]])
 * ======================================================================== */

void hala_dl_cross_entropy(const double *pred, const int *target,
                           double *loss, int n, int classes)
{
    if (!pred || !target || !loss || n <= 0 || classes <= 0) return;

    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        int t = target[i];
        if (t < 0 || t >= classes) continue;
        double p = pred[i * classes + t];
        if (p < HALA_DL_EPS) p = HALA_DL_EPS;
        sum -= log(p);
    }
    *loss = sum / n;
}

/* ========================================================================
 * Conv2d  --  direct convolution with stride and zero-padding
 *
 * input:  (ih x iw x ic)   row-major
 * kernel: (oc x kh x kw x ic)  row-major
 * output: (oh x ow x oc)   row-major
 *
 * oh = (ih + 2*pad - kh) / stride + 1
 * ow = (iw + 2*pad - kw) / stride + 1
 * ======================================================================== */

void hala_dl_conv2d(const double *input, const double *kernel, double *output,
                    int iw, int ih, int ic,
                    int kw, int kh, int oc,
                    int stride, int pad)
{
    if (!input || !kernel || !output) return;
    if (stride < 1) stride = 1;

    int oh = (ih + 2 * pad - kh) / stride + 1;
    int ow = (iw + 2 * pad - kw) / stride + 1;

    /* Zero the output */
    memset(output, 0, (size_t)oh * ow * oc * sizeof(double));

    for (int oy = 0; oy < oh; oy++) {
        for (int ox = 0; ox < ow; ox++) {
            for (int f = 0; f < oc; f++) {
                double sum = 0.0;

                for (int ky = 0; ky < kh; ky++) {
                    int iy = oy * stride - pad + ky;
                    if (iy < 0 || iy >= ih) continue;

                    for (int kx = 0; kx < kw; kx++) {
                        int ix = ox * stride - pad + kx;
                        if (ix < 0 || ix >= iw) continue;

                        for (int c = 0; c < ic; c++) {
                            /* input index: (iy, ix, c) */
                            double in_val = input[(iy * iw + ix) * ic + c];
                            /* kernel index: (f, ky, kx, c) */
                            double k_val  = kernel[((f * kh + ky) * kw + kx) * ic + c];
                            sum += in_val * k_val;
                        }
                    }
                }

                /* output index: (oy, ox, f) */
                output[(oy * ow + ox) * oc + f] = sum;
            }
        }
    }
}

/* ========================================================================
 * Batch Normalisation
 *
 * x:     (n x c)  input activations
 * y:     (n x c)  output
 * gamma: (c)      scale
 * beta:  (c)      shift
 *
 * For each channel j:
 *   mu_j    = mean_i(x[i,j])
 *   var_j   = var_i(x[i,j])
 *   x_hat   = (x[i,j] - mu_j) / sqrt(var_j + eps)
 *   y[i,j]  = gamma[j] * x_hat + beta[j]
 * ======================================================================== */

void hala_dl_batchnorm(const double *x, double *y,
                       const double *gamma, const double *beta,
                       int n, int c)
{
    if (!x || !y || !gamma || !beta || n <= 0 || c <= 0) return;

    for (int j = 0; j < c; j++) {
        /* Compute mean */
        double mu = 0.0;
        for (int i = 0; i < n; i++)
            mu += x[i * c + j];
        mu /= n;

        /* Compute variance */
        double var = 0.0;
        for (int i = 0; i < n; i++) {
            double d = x[i * c + j] - mu;
            var += d * d;
        }
        var /= n;

        double inv_std = 1.0 / sqrt(var + HALA_DL_EPS);

        /* Normalise, scale, shift */
        for (int i = 0; i < n; i++) {
            double x_hat = (x[i * c + j] - mu) * inv_std;
            y[i * c + j] = gamma[j] * x_hat + beta[j];
        }
    }
}

/* ========================================================================
 * Adam optimiser step
 *
 * Standard Adam with bias correction:
 *   m = beta1 * m + (1 - beta1) * g
 *   v = beta2 * v + (1 - beta2) * g^2
 *   m_hat = m / (1 - beta1^t)
 *   v_hat = v / (1 - beta2^t)
 *   params -= lr * m_hat / (sqrt(v_hat) + eps)
 *
 * t is the 1-based time step.
 * ======================================================================== */

void hala_dl_adam_step(double *params, const double *grads,
                       double *m, double *v, int n,
                       double lr, double beta1, double beta2,
                       double eps, int t)
{
    if (!params || !grads || !m || !v || n <= 0 || t < 1) return;

    double bc1 = 1.0 - pow(beta1, (double)t);   /* bias correction 1 */
    double bc2 = 1.0 - pow(beta2, (double)t);   /* bias correction 2 */

    if (bc1 < HALA_DL_EPS) bc1 = HALA_DL_EPS;
    if (bc2 < HALA_DL_EPS) bc2 = HALA_DL_EPS;

    for (int i = 0; i < n; i++) {
        double g = grads[i];

        /* Update biased first and second moment estimates */
        m[i] = beta1 * m[i] + (1.0 - beta1) * g;
        v[i] = beta2 * v[i] + (1.0 - beta2) * g * g;

        /* Bias-corrected estimates */
        double m_hat = m[i] / bc1;
        double v_hat = v[i] / bc2;

        /* Parameter update */
        params[i] -= lr * m_hat / (sqrt(v_hat) + eps);
    }
}

/* ========================================================================
 * Smoke tests
 * ======================================================================== */

/* ---- helpers ---------------------------------------------------------- */

static int dl_check(const char *name, int ok)
{
    if (!ok) printf("  FAIL: %s\n", name);
    return ok ? 0 : 1;
}

static double dl_max_abs_diff(const double *a, const double *b, int n)
{
    double mx = 0.0;
    for (int i = 0; i < n; i++) {
        double d = fabs(a[i] - b[i]);
        if (d > mx) mx = d;
    }
    return mx;
}

/* ---- tensor ----------------------------------------------------------- */

static int test_tensor(void)
{
    int shape[] = {2, 3, 4};
    HalaTensor *t = hala_dl_tensor_create(shape, 3);
    if (!t) return 1;

    int ok = (t->ndim == 3 && t->size == 24);
    ok = ok && (t->shape[0] == 2 && t->shape[1] == 3 && t->shape[2] == 4);
    ok = ok && (t->strides[0] == 12 && t->strides[1] == 4 && t->strides[2] == 1);

    /* Verify zero-init */
    for (int i = 0; i < t->size && ok; i++)
        if (t->data[i] != 0.0) ok = 0;

    hala_dl_tensor_free(t);
    return dl_check("tensor_create", ok);
}

/* ---- GEMM ------------------------------------------------------------- */

static int test_gemm(void)
{
    /* A(2x3) * B(3x2) = C(2x2) */
    double A[] = {1, 2, 3,
                  4, 5, 6};
    double B[] = {7, 8,
                  9, 10,
                  11, 12};
    double C[4];
    double expected[] = {58, 64, 139, 154};

    hala_dl_gemm(A, B, C, 2, 2, 3);
    return dl_check("gemm", dl_max_abs_diff(C, expected, 4) < 1e-9);
}

/* ---- ReLU ------------------------------------------------------------- */

static int test_relu(void)
{
    double x[] = {-3.0, -1.0, 0.0, 0.5, 2.0};
    double y[5];
    double expected[] = {0.0, 0.0, 0.0, 0.5, 2.0};

    hala_dl_relu(x, y, 5);
    return dl_check("relu", dl_max_abs_diff(y, expected, 5) < 1e-12);
}

/* ---- Sigmoid ---------------------------------------------------------- */

static int test_sigmoid(void)
{
    double x[] = {0.0, 1000.0, -1000.0, 1.0};
    double y[4];

    hala_dl_sigmoid(x, y, 4);

    int ok = (fabs(y[0] - 0.5) < 1e-9);
    ok = ok && (fabs(y[1] - 1.0) < 1e-9);
    ok = ok && (fabs(y[2] - 0.0) < 1e-9);
    ok = ok && (fabs(y[3] - 1.0 / (1.0 + exp(-1.0))) < 1e-9);

    return dl_check("sigmoid", ok);
}

/* ---- Softmax ---------------------------------------------------------- */

static int test_softmax(void)
{
    double x[] = {1.0, 2.0, 3.0};
    double y[3];

    hala_dl_softmax(x, y, 3);

    /* Check that they sum to 1 */
    double sum = y[0] + y[1] + y[2];
    int ok = (fabs(sum - 1.0) < 1e-9);

    /* Check ordering: y[2] > y[1] > y[0] */
    ok = ok && (y[2] > y[1]) && (y[1] > y[0]);

    /* Check known values */
    double denom = exp(1.0 - 3.0) + exp(2.0 - 3.0) + 1.0;
    ok = ok && (fabs(y[2] - 1.0 / denom) < 1e-9);

    return dl_check("softmax", ok);
}

/* ---- Cross entropy ---------------------------------------------------- */

static int test_cross_entropy(void)
{
    /* 3 samples, 3 classes */
    double pred[] = {
        0.7, 0.2, 0.1,
        0.1, 0.8, 0.1,
        0.2, 0.3, 0.5
    };
    int target[] = {0, 1, 2};
    double loss;

    hala_dl_cross_entropy(pred, target, &loss, 3, 3);

    double expected = -(log(0.7) + log(0.8) + log(0.5)) / 3.0;
    return dl_check("cross_entropy", fabs(loss - expected) < 1e-9);
}

/* ---- Conv2d ----------------------------------------------------------- */

static int test_conv2d(void)
{
    /*
     * 3x3 single-channel input, 2x2 kernel, 1 output channel,
     * stride=1, pad=0  =>  2x2 output
     */
    double input[] = {
        1, 2, 3,
        4, 5, 6,
        7, 8, 9
    };
    /* kernel (oc=1, kh=2, kw=2, ic=1) */
    double kernel[] = {1, 0, 0, 1};
    double output[4];

    hala_dl_conv2d(input, kernel, output,
                   3, 3, 1,   /* iw, ih, ic */
                   2, 2, 1,   /* kw, kh, oc */
                   1, 0);     /* stride, pad */

    /* Expected:
     * (1*1 + 2*0 + 4*0 + 5*1) = 6
     * (2*1 + 3*0 + 5*0 + 6*1) = 8
     * (4*1 + 5*0 + 7*0 + 8*1) = 12
     * (5*1 + 6*0 + 8*0 + 9*1) = 14
     */
    double expected[] = {6, 8, 12, 14};
    return dl_check("conv2d", dl_max_abs_diff(output, expected, 4) < 1e-9);
}

/* ---- Conv2d with padding ---------------------------------------------- */

static int test_conv2d_pad(void)
{
    /*
     * 2x2 single-channel input, 3x3 kernel, 1 output channel,
     * stride=1, pad=1  =>  2x2 output
     */
    double input[] = {1, 2, 3, 4};
    /* kernel: all ones (oc=1, kh=3, kw=3, ic=1) */
    double kernel[9];
    for (int i = 0; i < 9; i++) kernel[i] = 1.0;
    double output[4];

    hala_dl_conv2d(input, kernel, output,
                   2, 2, 1,
                   3, 3, 1,
                   1, 1);

    /* With pad=1 around a 2x2 input, the padded image is 4x4 (zeros around).
     * Output (0,0): sum of top-left 3x3 of padded = 0+0+0 + 0+1+2 + 0+3+4 = 10
     * Output (0,1): 0+0+0 + 1+2+0 + 3+4+0 = 10
     * Output (1,0): 0+1+2 + 0+3+4 + 0+0+0 = 10
     * Output (1,1): 1+2+0 + 3+4+0 + 0+0+0 = 10
     */
    double expected[] = {10, 10, 10, 10};
    return dl_check("conv2d_pad", dl_max_abs_diff(output, expected, 4) < 1e-9);
}

/* ---- BatchNorm -------------------------------------------------------- */

static int test_batchnorm(void)
{
    /* 4 samples, 2 channels */
    double x[] = {
        1.0, 10.0,
        2.0, 20.0,
        3.0, 30.0,
        4.0, 40.0
    };
    double gamma[] = {1.0, 1.0};
    double beta[]  = {0.0, 0.0};
    double y[8];

    hala_dl_batchnorm(x, y, gamma, beta, 4, 2);

    /* With gamma=1, beta=0, output should be zero-mean, unit-variance
     * per channel.  Check mean ~ 0 and var ~ 1. */
    int ok = 1;
    for (int j = 0; j < 2; j++) {
        double mu = 0.0;
        for (int i = 0; i < 4; i++) mu += y[i * 2 + j];
        mu /= 4.0;
        if (fabs(mu) > 1e-9) ok = 0;

        double var = 0.0;
        for (int i = 0; i < 4; i++) {
            double d = y[i * 2 + j] - mu;
            var += d * d;
        }
        var /= 4.0;
        if (fabs(var - 1.0) > 1e-6) ok = 0;
    }

    return dl_check("batchnorm", ok);
}

/* ---- BatchNorm with scale/shift --------------------------------------- */

static int test_batchnorm_affine(void)
{
    double x[] = {1.0, 3.0, 5.0, 7.0};   /* 4 samples, 1 channel */
    double gamma[] = {2.0};
    double beta[]  = {5.0};
    double y[4];

    hala_dl_batchnorm(x, y, gamma, beta, 4, 1);

    /* mean=4, var=5, std=sqrt(5)
     * x_hat = (x-4)/sqrt(5+eps)
     * y = 2*x_hat + 5
     * Check that mean(y) ~ 5 */
    double mu = 0.0;
    for (int i = 0; i < 4; i++) mu += y[i];
    mu /= 4.0;

    return dl_check("batchnorm_affine", fabs(mu - 5.0) < 1e-6);
}

/* ---- Adam ------------------------------------------------------------- */

static int test_adam(void)
{
    /* Simple: minimise f(x) = x^2, gradient = 2x, starting at x=5 */
    double params[] = {5.0};
    double grads[1];
    double m[] = {0.0};
    double v[] = {0.0};

    double lr = 0.1;
    double beta1 = 0.9, beta2 = 0.999, eps = 1e-8;

    for (int t = 1; t <= 200; t++) {
        grads[0] = 2.0 * params[0];   /* gradient of x^2 */
        hala_dl_adam_step(params, grads, m, v, 1, lr, beta1, beta2, eps, t);
    }

    /* After 200 steps, params should be close to 0 */
    return dl_check("adam", fabs(params[0]) < 0.05);
}

/* ---- GEMM large (tiling correctness) ---------------------------------- */

static int test_gemm_large(void)
{
    /* 64x64 identity * random = random  (exercises tiling) */
    int N = 64;
    double *A = (double *)calloc((size_t)N * N, sizeof(double));
    double *B = (double *)malloc((size_t)N * N * sizeof(double));
    double *C = (double *)malloc((size_t)N * N * sizeof(double));

    /* A = identity */
    for (int i = 0; i < N; i++) A[i * N + i] = 1.0;

    /* B = sequential values */
    for (int i = 0; i < N * N; i++) B[i] = (double)(i + 1);

    hala_dl_gemm(A, B, C, N, N, N);

    int ok = (dl_max_abs_diff(B, C, N * N) < 1e-9);

    free(A); free(B); free(C);
    return dl_check("gemm_large", ok);
}

/* ---- Conv2d multi-channel --------------------------------------------- */

static int test_conv2d_multichannel(void)
{
    /*
     * 2x2 input with 2 channels, 1x1 kernel with 1 output channel
     * kernel sums the two channels: weights = {1.0, 1.0}
     * stride=1, pad=0  =>  2x2 output
     */
    double input[] = {
        /* (0,0): */ 1.0, 2.0,
        /* (0,1): */ 3.0, 4.0,
        /* (1,0): */ 5.0, 6.0,
        /* (1,1): */ 7.0, 8.0
    };
    /* kernel (oc=1, kh=1, kw=1, ic=2) */
    double kernel[] = {1.0, 1.0};
    double output[4];

    hala_dl_conv2d(input, kernel, output,
                   2, 2, 2,   /* iw, ih, ic */
                   1, 1, 1,   /* kw, kh, oc */
                   1, 0);     /* stride, pad */

    double expected[] = {3.0, 7.0, 11.0, 15.0};
    return dl_check("conv2d_multichannel", dl_max_abs_diff(output, expected, 4) < 1e-9);
}

/* ---- Softmax large values (stability) --------------------------------- */

static int test_softmax_stability(void)
{
    double x[] = {1000.0, 1001.0, 1002.0};
    double y[3];

    hala_dl_softmax(x, y, 3);

    double sum = y[0] + y[1] + y[2];
    int ok = (fabs(sum - 1.0) < 1e-9);
    ok = ok && (y[2] > y[1]) && (y[1] > y[0]);

    /* All values should be finite */
    for (int i = 0; i < 3; i++)
        if (y[i] != y[i]) ok = 0;   /* NaN check */

    return dl_check("softmax_stability", ok);
}

/* ---- Public entry point ----------------------------------------------- */

void hala_dl_run_tests(void)
{
    printf("=== hala_dl tests ===\n");
    int failures = 0;

    failures += test_tensor();
    failures += test_gemm();
    failures += test_gemm_large();
    failures += test_relu();
    failures += test_sigmoid();
    failures += test_softmax();
    failures += test_softmax_stability();
    failures += test_cross_entropy();
    failures += test_conv2d();
    failures += test_conv2d_pad();
    failures += test_conv2d_multichannel();
    failures += test_batchnorm();
    failures += test_batchnorm_affine();
    failures += test_adam();

    if (failures == 0)
        printf("All hala_dl tests passed.\n");
    else
        printf("%d hala_dl test(s) FAILED.\n", failures);
}
