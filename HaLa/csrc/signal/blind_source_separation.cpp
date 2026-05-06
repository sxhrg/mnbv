/**
 * blind_source_separation.cpp - Blind Source Separation for HaLa
 *
 * Implements:
 *   - ICA (Independent Component Analysis) - FastICA algorithm
 *   - PCA (Principal Component Analysis)
 *   - Whitening/Sphering
 *   - Source separation utilities
 */

#define HALA_BUILDING
#include "../include/hala_signal.h"
#include "../include/hala_array.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ═══════════════════════════════════════════════════════════════════
 * Matrix Operations
 * ═══════════════════════════════════════════════════════════════════ */

static void matrix_multiply(
    const double* A, int64_t m, int64_t n,
    const double* B, int64_t p,
    double* C)
{
    // C = A * B, where A is m×n, B is n×p, C is m×p
    for (int64_t i = 0; i < m; i++) {
        for (int64_t j = 0; j < p; j++) {
            double sum = 0.0;
            for (int64_t k = 0; k < n; k++) {
                sum += A[i * n + k] * B[k * p + j];
            }
            C[i * p + j] = sum;
        }
    }
}

static void matrix_transpose(const double* A, int64_t m, int64_t n, double* AT) {
    for (int64_t i = 0; i < m; i++) {
        for (int64_t j = 0; j < n; j++) {
            AT[j * m + i] = A[i * n + j];
        }
    }
}

static void matrix_subtract_mean(double* X, int64_t n_samples, int64_t n_features) {
    // Center each feature (column)
    for (int64_t j = 0; j < n_features; j++) {
        double mean = 0.0;
        for (int64_t i = 0; i < n_samples; i++) {
            mean += X[i * n_features + j];
        }
        mean /= (double)n_samples;

        for (int64_t i = 0; i < n_samples; i++) {
            X[i * n_features + j] -= mean;
        }
    }
}

/* ═══════════════════════════════════════════════════════════════════
 * PCA (Principal Component Analysis)
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t n_components;
    double* components;      // Principal components [n_components × n_features]
    double* explained_var;   // Explained variance [n_components]
    double* mean;            // Feature means [n_features]
    int64_t n_features;
} hala_pca_t;

HALA_EXPORT hala_pca_t* hala_pca_create(int32_t n_components) {
    if (n_components <= 0) return NULL;

    hala_pca_t* pca = (hala_pca_t*)hala_alloc(sizeof(hala_pca_t));
    if (!pca) return NULL;

    pca->n_components = n_components;
    pca->components = NULL;
    pca->explained_var = NULL;
    pca->mean = NULL;
    pca->n_features = 0;

    return pca;
}

HALA_EXPORT void hala_pca_destroy(hala_pca_t* pca) {
    if (!pca) return;
    hala_free(pca->components);
    hala_free(pca->explained_var);
    hala_free(pca->mean);
    hala_free(pca);
}

// Simplified PCA using power iteration for dominant eigenvectors
HALA_EXPORT int hala_pca_fit(hala_pca_t* pca, const hala_array_t* X) {
    if (!pca || !X || X->ndim != 2) return -1;

    int64_t n_samples = X->shape[0];
    int64_t n_features = X->shape[1];
    pca->n_features = n_features;

    // Allocate memory
    pca->mean = (double*)hala_alloc(n_features * sizeof(double));
    pca->components = (double*)hala_alloc(pca->n_components * n_features * sizeof(double));
    pca->explained_var = (double*)hala_alloc(pca->n_components * sizeof(double));

    if (!pca->mean || !pca->components || !pca->explained_var) {
        return -1;
    }

    // Copy and center data
    double* X_centered = (double*)hala_alloc(n_samples * n_features * sizeof(double));
    if (!X_centered) return -1;

    for (int64_t i = 0; i < n_samples * n_features; i++) {
        X_centered[i] = hala_array_get_f64(X, i);
    }

    // Compute and subtract mean
    for (int64_t j = 0; j < n_features; j++) {
        double mean = 0.0;
        for (int64_t i = 0; i < n_samples; i++) {
            mean += X_centered[i * n_features + j];
        }
        pca->mean[j] = mean / (double)n_samples;

        for (int64_t i = 0; i < n_samples; i++) {
            X_centered[i * n_features + j] -= pca->mean[j];
        }
    }

    // Compute covariance matrix: C = (1/n) * X^T * X
    double* cov = (double*)hala_alloc(n_features * n_features * sizeof(double));
    if (!cov) {
        hala_free(X_centered);
        return -1;
    }

    for (int64_t i = 0; i < n_features; i++) {
        for (int64_t j = 0; j < n_features; j++) {
            double sum = 0.0;
            for (int64_t k = 0; k < n_samples; k++) {
                sum += X_centered[k * n_features + i] * X_centered[k * n_features + j];
            }
            cov[i * n_features + j] = sum / (double)n_samples;
        }
    }

    // Power iteration to find principal components
    for (int32_t comp = 0; comp < pca->n_components; comp++) {
        double* v = pca->components + comp * n_features;

        // Initialize with random vector
        for (int64_t i = 0; i < n_features; i++) {
            v[i] = ((double)rand() / RAND_MAX) - 0.5;
        }

        // Power iteration
        for (int iter = 0; iter < 100; iter++) {
            // v_new = C * v
            double* v_new = (double*)hala_alloc(n_features * sizeof(double));
            if (!v_new) break;

            for (int64_t i = 0; i < n_features; i++) {
                v_new[i] = 0.0;
                for (int64_t j = 0; j < n_features; j++) {
                    v_new[i] += cov[i * n_features + j] * v[j];
                }
            }

            // Normalize
            double norm = 0.0;
            for (int64_t i = 0; i < n_features; i++) {
                norm += v_new[i] * v_new[i];
            }
            norm = sqrt(norm);

            if (norm < 1e-10) {
                hala_free(v_new);
                break;
            }

            for (int64_t i = 0; i < n_features; i++) {
                v[i] = v_new[i] / norm;
            }

            hala_free(v_new);
        }

        // Compute explained variance (eigenvalue)
        double eigenval = 0.0;
        for (int64_t i = 0; i < n_features; i++) {
            double sum = 0.0;
            for (int64_t j = 0; j < n_features; j++) {
                sum += cov[i * n_features + j] * v[j];
            }
            eigenval += v[i] * sum;
        }
        pca->explained_var[comp] = eigenval;

        // Deflate covariance matrix
        for (int64_t i = 0; i < n_features; i++) {
            for (int64_t j = 0; j < n_features; j++) {
                cov[i * n_features + j] -= eigenval * v[i] * v[j];
            }
        }
    }

    hala_free(cov);
    hala_free(X_centered);

    return 0;
}

HALA_EXPORT hala_array_t* hala_pca_transform(const hala_pca_t* pca, const hala_array_t* X) {
    if (!pca || !X || X->ndim != 2) return NULL;
    if (X->shape[1] != pca->n_features) return NULL;

    int64_t n_samples = X->shape[0];
    int64_t out_shape[2] = { n_samples, pca->n_components };

    hala_array_t* output = hala_array_empty(2, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;

    // Transform: Y = (X - mean) * components^T
    for (int64_t i = 0; i < n_samples; i++) {
        for (int32_t j = 0; j < pca->n_components; j++) {
            double sum = 0.0;
            for (int64_t k = 0; k < pca->n_features; k++) {
                double x_val = hala_array_get_f64(X, i * pca->n_features + k);
                sum += (x_val - pca->mean[k]) * pca->components[j * pca->n_features + k];
            }
            out_data[i * pca->n_components + j] = sum;
        }
    }

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Whitening (Sphering)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_whiten(const hala_array_t* X) {
    if (!X || X->ndim != 2) return NULL;

    int64_t n_samples = X->shape[0];
    int64_t n_features = X->shape[1];

    // Use PCA to whiten
    hala_pca_t* pca = hala_pca_create((int32_t)n_features);
    if (!pca) return NULL;

    if (hala_pca_fit(pca, X) != 0) {
        hala_pca_destroy(pca);
        return NULL;
    }

    // Transform to PCA space
    hala_array_t* X_pca = hala_pca_transform(pca, X);
    if (!X_pca) {
        hala_pca_destroy(pca);
        return NULL;
    }

    // Normalize by sqrt(eigenvalues)
    double* data = (double*)X_pca->data;
    for (int64_t i = 0; i < n_samples; i++) {
        for (int64_t j = 0; j < n_features; j++) {
            if (pca->explained_var[j] > 1e-10) {
                data[i * n_features + j] /= sqrt(pca->explained_var[j]);
            }
        }
    }

    hala_pca_destroy(pca);
    return X_pca;
}

/* ═══════════════════════════════════════════════════════════════════
 * ICA (Independent Component Analysis) - FastICA
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t n_components;
    double* mixing_matrix;    // Mixing matrix A [n_features × n_components]
    double* unmixing_matrix;  // Unmixing matrix W [n_components × n_features]
    double* mean;             // Feature means [n_features]
    int64_t n_features;
} hala_ica_t;

HALA_EXPORT hala_ica_t* hala_ica_create(int32_t n_components) {
    if (n_components <= 0) return NULL;

    hala_ica_t* ica = (hala_ica_t*)hala_alloc(sizeof(hala_ica_t));
    if (!ica) return NULL;

    ica->n_components = n_components;
    ica->mixing_matrix = NULL;
    ica->unmixing_matrix = NULL;
    ica->mean = NULL;
    ica->n_features = 0;

    return ica;
}

HALA_EXPORT void hala_ica_destroy(hala_ica_t* ica) {
    if (!ica) return;
    hala_free(ica->mixing_matrix);
    hala_free(ica->unmixing_matrix);
    hala_free(ica->mean);
    hala_free(ica);
}

// Nonlinearity functions for FastICA
static inline double g_logcosh(double u) {
    return tanh(u);
}

static inline double g_prime_logcosh(double u) {
    double t = tanh(u);
    return 1.0 - t * t;
}

HALA_EXPORT int hala_ica_fit(hala_ica_t* ica, const hala_array_t* X, int max_iter) {
    if (!ica || !X || X->ndim != 2) return -1;

    int64_t n_samples = X->shape[0];
    int64_t n_features = X->shape[1];
    ica->n_features = n_features;

    if (max_iter <= 0) max_iter = 200;

    // Allocate memory
    ica->mean = (double*)hala_alloc(n_features * sizeof(double));
    ica->unmixing_matrix = (double*)hala_alloc(ica->n_components * n_features * sizeof(double));

    if (!ica->mean || !ica->unmixing_matrix) return -1;

    // Center and whiten data
    double* X_white = (double*)hala_alloc(n_samples * n_features * sizeof(double));
    if (!X_white) return -1;

    for (int64_t i = 0; i < n_samples * n_features; i++) {
        X_white[i] = hala_array_get_f64(X, i);
    }

    // Compute and subtract mean
    for (int64_t j = 0; j < n_features; j++) {
        double mean = 0.0;
        for (int64_t i = 0; i < n_samples; i++) {
            mean += X_white[i * n_features + j];
        }
        ica->mean[j] = mean / (double)n_samples;

        for (int64_t i = 0; i < n_samples; i++) {
            X_white[i * n_features + j] -= ica->mean[j];
        }
    }

    // FastICA algorithm
    for (int32_t comp = 0; comp < ica->n_components; comp++) {
        double* w = ica->unmixing_matrix + comp * n_features;

        // Initialize with random vector
        for (int64_t i = 0; i < n_features; i++) {
            w[i] = ((double)rand() / RAND_MAX) - 0.5;
        }

        // Normalize
        double norm = 0.0;
        for (int64_t i = 0; i < n_features; i++) {
            norm += w[i] * w[i];
        }
        norm = sqrt(norm);
        for (int64_t i = 0; i < n_features; i++) {
            w[i] /= norm;
        }

        // Fixed-point iteration
        for (int iter = 0; iter < max_iter; iter++) {
            double* w_new = (double*)hala_alloc(n_features * sizeof(double));
            if (!w_new) break;

            memset(w_new, 0, n_features * sizeof(double));

            // E[X * g(w^T X)]
            for (int64_t i = 0; i < n_samples; i++) {
                double wtx = 0.0;
                for (int64_t j = 0; j < n_features; j++) {
                    wtx += w[j] * X_white[i * n_features + j];
                }

                double g_val = g_logcosh(wtx);

                for (int64_t j = 0; j < n_features; j++) {
                    w_new[j] += X_white[i * n_features + j] * g_val;
                }
            }

            for (int64_t j = 0; j < n_features; j++) {
                w_new[j] /= (double)n_samples;
            }

            // E[g'(w^T X)] * w
            double eg_prime = 0.0;
            for (int64_t i = 0; i < n_samples; i++) {
                double wtx = 0.0;
                for (int64_t j = 0; j < n_features; j++) {
                    wtx += w[j] * X_white[i * n_features + j];
                }
                eg_prime += g_prime_logcosh(wtx);
            }
            eg_prime /= (double)n_samples;

            for (int64_t j = 0; j < n_features; j++) {
                w_new[j] -= eg_prime * w[j];
            }

            // Orthogonalize against previous components
            for (int32_t k = 0; k < comp; k++) {
                double* w_k = ica->unmixing_matrix + k * n_features;
                double dot = 0.0;
                for (int64_t j = 0; j < n_features; j++) {
                    dot += w_new[j] * w_k[j];
                }
                for (int64_t j = 0; j < n_features; j++) {
                    w_new[j] -= dot * w_k[j];
                }
            }

            // Normalize
            norm = 0.0;
            for (int64_t j = 0; j < n_features; j++) {
                norm += w_new[j] * w_new[j];
            }
            norm = sqrt(norm);

            if (norm < 1e-10) {
                hala_free(w_new);
                break;
            }

            for (int64_t j = 0; j < n_features; j++) {
                w_new[j] /= norm;
            }

            // Check convergence
            double diff = 0.0;
            for (int64_t j = 0; j < n_features; j++) {
                diff += fabs(fabs(w_new[j]) - fabs(w[j]));
            }

            memcpy(w, w_new, n_features * sizeof(double));
            hala_free(w_new);

            if (diff < 1e-6) break;
        }
    }

    hala_free(X_white);
    return 0;
}

HALA_EXPORT hala_array_t* hala_ica_transform(const hala_ica_t* ica, const hala_array_t* X) {
    if (!ica || !X || X->ndim != 2) return NULL;
    if (X->shape[1] != ica->n_features) return NULL;

    int64_t n_samples = X->shape[0];
    int64_t out_shape[2] = { n_samples, ica->n_components };

    hala_array_t* output = hala_array_empty(2, out_shape, HALA_F64);
    if (!output) return NULL;

    double* out_data = (double*)output->data;

    // Transform: S = (X - mean) * W^T
    for (int64_t i = 0; i < n_samples; i++) {
        for (int32_t j = 0; j < ica->n_components; j++) {
            double sum = 0.0;
            for (int64_t k = 0; k < ica->n_features; k++) {
                double x_val = hala_array_get_f64(X, i * ica->n_features + k);
                sum += (x_val - ica->mean[k]) * ica->unmixing_matrix[j * ica->n_features + k];
            }
            out_data[i * ica->n_components + j] = sum;
        }
    }

    return output;
}

} /* extern "C" */
