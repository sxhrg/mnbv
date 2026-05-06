/*
 * hala_ml.c - Classical Machine Learning Library
 *
 * A comprehensive from-scratch implementation of classical ML algorithms.
 * No external dependencies except math.h, stdlib.h, string.h, float.h, time.h.
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <time.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

/* ========================================================================
 * MACROS AND CONSTANTS
 * ======================================================================== */

#define HALA_ML_MAX_FEATURES    256
#define HALA_ML_MAX_CLASSES     64
#define HALA_ML_MAX_TREE_DEPTH  32
#define HALA_ML_MAX_NODES       4096
#define HALA_ML_MAX_CLUSTERS    64
#define HALA_ML_EPSILON         1e-12
#define HALA_ML_PI              3.14159265358979323846

#ifndef HALA_ML_RAND_SEED
#define HALA_ML_RAND_SEED       42
#endif

/* ========================================================================
 * UTILITY FUNCTIONS
 * ======================================================================== */

static unsigned int hala_ml_rng_state = HALA_ML_RAND_SEED;

static unsigned int hala_ml_rand(void) {
    hala_ml_rng_state = hala_ml_rng_state * 1103515245u + 12345u;
    return (hala_ml_rng_state >> 16) & 0x7FFF;
}

static double hala_ml_rand_double(void) {
    return (double)hala_ml_rand() / 32767.0;
}

static double hala_ml_rand_normal(void) {
    double u1 = hala_ml_rand_double();
    double u2 = hala_ml_rand_double();
    if (u1 < HALA_ML_EPSILON) u1 = HALA_ML_EPSILON;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * HALA_ML_PI * u2);
}

static void hala_ml_shuffle_indices(int *indices, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = hala_ml_rand() % (i + 1);
        int tmp = indices[i];
        indices[i] = indices[j];
        indices[j] = tmp;
    }
}

static double hala_ml_euclidean_dist(const double *a, const double *b, int dim) {
    double sum = 0.0;
    for (int i = 0; i < dim; i++) {
        double d = a[i] - b[i];
        sum += d * d;
    }
    return sqrt(sum);
}

static double hala_ml_manhattan_dist(const double *a, const double *b, int dim) {
    double sum = 0.0;
    for (int i = 0; i < dim; i++) sum += fabs(a[i] - b[i]);
    return sum;
}

static double hala_ml_dot(const double *a, const double *b, int n) {
    double s = 0.0;
    for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
}

static void hala_ml_mat_transpose(const double *A, int rows, int cols, double *At) {
    for (int i = 0; i < rows; i++)
        for (int j = 0; j < cols; j++)
            At[j * rows + i] = A[i * cols + j];
}

static void hala_ml_mat_mul(const double *A, int ar, int ac,
                            const double *B, int bc, double *C) {
    for (int i = 0; i < ar; i++)
        for (int j = 0; j < bc; j++) {
            double s = 0.0;
            for (int k = 0; k < ac; k++)
                s += A[i * ac + k] * B[k * bc + j];
            C[i * bc + j] = s;
        }
}

static int hala_ml_solve_linear(double *A, double *b, int n, double *x) {
    for (int col = 0; col < n; col++) {
        double mx = fabs(A[col * n + col]);
        int mi = col;
        for (int row = col + 1; row < n; row++) {
            double v = fabs(A[row * n + col]);
            if (v > mx) { mx = v; mi = row; }
        }
        if (mx < HALA_ML_EPSILON) return -1;
        if (mi != col) {
            for (int j = 0; j < n; j++) {
                double tmp = A[col * n + j];
                A[col * n + j] = A[mi * n + j];
                A[mi * n + j] = tmp;
            }
            double tmp = b[col]; b[col] = b[mi]; b[mi] = tmp;
        }
        for (int row = col + 1; row < n; row++) {
            double factor = A[row * n + col] / A[col * n + col];
            for (int j = col; j < n; j++)
                A[row * n + j] -= factor * A[col * n + j];
            b[row] -= factor * b[col];
        }
    }
    for (int i = n - 1; i >= 0; i--) {
        x[i] = b[i];
        for (int j = i + 1; j < n; j++)
            x[i] -= A[i * n + j] * x[j];
        x[i] /= A[i * n + i];
    }
    return 0;
}

static int hala_ml_mat_invert(const double *M, int n, double *inv) {
    double *aug = (double *)malloc(n * 2 * n * sizeof(double));
    if (!aug) return -1;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) aug[i * 2 * n + j] = M[i * n + j];
        for (int j = 0; j < n; j++) aug[i * 2 * n + n + j] = (i == j) ? 1.0 : 0.0;
    }
    for (int col = 0; col < n; col++) {
        double mx = fabs(aug[col * 2 * n + col]);
        int mi = col;
        for (int row = col + 1; row < n; row++) {
            double v = fabs(aug[row * 2 * n + col]);
            if (v > mx) { mx = v; mi = row; }
        }
        if (mx < HALA_ML_EPSILON) { free(aug); return -1; }
        if (mi != col) {
            for (int j = 0; j < 2 * n; j++) {
                double tmp = aug[col * 2 * n + j];
                aug[col * 2 * n + j] = aug[mi * 2 * n + j];
                aug[mi * 2 * n + j] = tmp;
            }
        }
        double pivot = aug[col * 2 * n + col];
        for (int j = 0; j < 2 * n; j++) aug[col * 2 * n + j] /= pivot;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double factor = aug[row * 2 * n + col];
            for (int j = 0; j < 2 * n; j++)
                aug[row * 2 * n + j] -= factor * aug[col * 2 * n + j];
        }
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            inv[i * n + j] = aug[i * 2 * n + n + j];
    free(aug);
    return 0;
}

static double hala_ml_sigmoid(double x) {
    if (x > 500.0) return 1.0;
    if (x < -500.0) return 0.0;
    return 1.0 / (1.0 + exp(-x));
}

static double hala_ml_sign(double x) {
    return (x > 0.0) ? 1.0 : ((x < 0.0) ? -1.0 : 0.0);
}

static int hala_ml_argmax_int(const int *arr, int n) {
    int mi = 0;
    for (int i = 1; i < n; i++) if (arr[i] > arr[mi]) mi = i;
    return mi;
}

static int hala_ml_argmax_double(const double *arr, int n) {
    int mi = 0;
    for (int i = 1; i < n; i++) if (arr[i] > arr[mi]) mi = i;
    return mi;
}

/* ========================================================================
 * PREPROCESSING
 * ======================================================================== */

typedef struct {
    double *mean;
    double *std;
    int n_features;
} HalaMLStandardScaler;

void hala_ml_standard_scaler_fit(HalaMLStandardScaler *sc, const double *X,
                                  int n_samples, int n_features) {
    sc->n_features = n_features;
    sc->mean = (double *)calloc(n_features, sizeof(double));
    sc->std  = (double *)calloc(n_features, sizeof(double));
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < n_features; j++)
            sc->mean[j] += X[i * n_features + j];
    for (int j = 0; j < n_features; j++)
        sc->mean[j] /= n_samples;
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < n_features; j++) {
            double d = X[i * n_features + j] - sc->mean[j];
            sc->std[j] += d * d;
        }
    for (int j = 0; j < n_features; j++)
        sc->std[j] = sqrt(sc->std[j] / n_samples);
}

void hala_ml_standard_scaler_transform(const HalaMLStandardScaler *sc,
                                        const double *X, int n_samples, double *Xout) {
    int nf = sc->n_features;
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < nf; j++) {
            double s = sc->std[j] < HALA_ML_EPSILON ? 1.0 : sc->std[j];
            Xout[i * nf + j] = (X[i * nf + j] - sc->mean[j]) / s;
        }
}

void hala_ml_standard_scaler_free(HalaMLStandardScaler *sc) {
    free(sc->mean); free(sc->std);
    sc->mean = NULL; sc->std = NULL;
}

typedef struct {
    double *min_val;
    double *max_val;
    int n_features;
} HalaMLMinMaxScaler;

void hala_ml_minmax_scaler_fit(HalaMLMinMaxScaler *sc, const double *X,
                                int n_samples, int n_features) {
    sc->n_features = n_features;
    sc->min_val = (double *)malloc(n_features * sizeof(double));
    sc->max_val = (double *)malloc(n_features * sizeof(double));
    for (int j = 0; j < n_features; j++) {
        sc->min_val[j] = DBL_MAX;
        sc->max_val[j] = -DBL_MAX;
    }
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < n_features; j++) {
            double v = X[i * n_features + j];
            if (v < sc->min_val[j]) sc->min_val[j] = v;
            if (v > sc->max_val[j]) sc->max_val[j] = v;
        }
}

void hala_ml_minmax_scaler_transform(const HalaMLMinMaxScaler *sc,
                                      const double *X, int n_samples, double *Xout) {
    int nf = sc->n_features;
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < nf; j++) {
            double range = sc->max_val[j] - sc->min_val[j];
            if (range < HALA_ML_EPSILON) range = 1.0;
            Xout[i * nf + j] = (X[i * nf + j] - sc->min_val[j]) / range;
        }
}

void hala_ml_minmax_scaler_free(HalaMLMinMaxScaler *sc) {
    free(sc->min_val); free(sc->max_val);
    sc->min_val = NULL; sc->max_val = NULL;
}

void hala_ml_one_hot_encode(const int *labels, int n_samples, int n_classes, double *out) {
    memset(out, 0, n_samples * n_classes * sizeof(double));
    for (int i = 0; i < n_samples; i++)
        if (labels[i] >= 0 && labels[i] < n_classes)
            out[i * n_classes + labels[i]] = 1.0;
}

int hala_ml_train_test_split(int n_samples, double test_ratio,
                              int *train_idx, int *test_idx, int *n_test_out) {
    int *indices = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) indices[i] = i;
    hala_ml_shuffle_indices(indices, n_samples);
    int n_test = (int)(n_samples * test_ratio);
    if (n_test < 1) n_test = 1;
    int n_train = n_samples - n_test;
    for (int i = 0; i < n_train; i++) train_idx[i] = indices[i];
    for (int i = 0; i < n_test; i++)  test_idx[i]  = indices[n_train + i];
    *n_test_out = n_test;
    free(indices);
    return n_train;
}

/* ========================================================================
 * CLASSIFICATION: K-NEAREST NEIGHBORS
 * ======================================================================== */

#define HALA_ML_DIST_EUCLIDEAN 0
#define HALA_ML_DIST_MANHATTAN 1

typedef struct {
    double *X_train;
    int    *y_train;
    int     n_samples;
    int     n_features;
    int     k;
    int     dist_type;
} HalaMLKNN;

void hala_ml_knn_init(HalaMLKNN *knn, int k, int dist_type) {
    memset(knn, 0, sizeof(HalaMLKNN));
    knn->k = k;
    knn->dist_type = dist_type;
}

void hala_ml_knn_fit(HalaMLKNN *knn, const double *X, const int *y,
                      int n_samples, int n_features) {
    knn->n_samples = n_samples;
    knn->n_features = n_features;
    knn->X_train = (double *)malloc(n_samples * n_features * sizeof(double));
    knn->y_train = (int *)malloc(n_samples * sizeof(int));
    memcpy(knn->X_train, X, n_samples * n_features * sizeof(double));
    memcpy(knn->y_train, y, n_samples * sizeof(int));
}

int hala_ml_knn_predict_one(const HalaMLKNN *knn, const double *x) {
    int n = knn->n_samples, nf = knn->n_features, k = knn->k;
    double *dists = (double *)malloc(n * sizeof(double));
    int *idx = (int *)malloc(n * sizeof(int));
    for (int i = 0; i < n; i++) {
        idx[i] = i;
        if (knn->dist_type == HALA_ML_DIST_MANHATTAN)
            dists[i] = hala_ml_manhattan_dist(x, &knn->X_train[i * nf], nf);
        else
            dists[i] = hala_ml_euclidean_dist(x, &knn->X_train[i * nf], nf);
    }
    /* partial sort: find k smallest */
    for (int i = 0; i < k; i++) {
        int mi = i;
        for (int j = i + 1; j < n; j++)
            if (dists[j] < dists[mi]) mi = j;
        double td = dists[i]; dists[i] = dists[mi]; dists[mi] = td;
        int ti = idx[i]; idx[i] = idx[mi]; idx[mi] = ti;
    }
    int votes[HALA_ML_MAX_CLASSES] = {0};
    for (int i = 0; i < k; i++) {
        int label = knn->y_train[idx[i]];
        if (label >= 0 && label < HALA_ML_MAX_CLASSES) votes[label]++;
    }
    int best = hala_ml_argmax_int(votes, HALA_ML_MAX_CLASSES);
    free(dists); free(idx);
    return best;
}

void hala_ml_knn_predict(const HalaMLKNN *knn, const double *X,
                          int n_samples, int *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_knn_predict_one(knn, &X[i * knn->n_features]);
}

void hala_ml_knn_free(HalaMLKNN *knn) {
    free(knn->X_train); free(knn->y_train);
    knn->X_train = NULL; knn->y_train = NULL;
}

/* ========================================================================
 * CLASSIFICATION: GAUSSIAN NAIVE BAYES
 * ======================================================================== */

typedef struct {
    double *class_mean;   /* n_classes x n_features */
    double *class_var;    /* n_classes x n_features */
    double *class_prior;  /* n_classes */
    int     n_classes;
    int     n_features;
} HalaMLNaiveBayes;

void hala_ml_naive_bayes_fit(HalaMLNaiveBayes *nb, const double *X,
                              const int *y, int n_samples, int n_features) {
    int n_classes = 0;
    for (int i = 0; i < n_samples; i++)
        if (y[i] + 1 > n_classes) n_classes = y[i] + 1;
    nb->n_classes = n_classes;
    nb->n_features = n_features;
    nb->class_mean  = (double *)calloc(n_classes * n_features, sizeof(double));
    nb->class_var   = (double *)calloc(n_classes * n_features, sizeof(double));
    nb->class_prior = (double *)calloc(n_classes, sizeof(double));

    int *counts = (int *)calloc(n_classes, sizeof(int));
    for (int i = 0; i < n_samples; i++) {
        int c = y[i];
        counts[c]++;
        for (int j = 0; j < n_features; j++)
            nb->class_mean[c * n_features + j] += X[i * n_features + j];
    }
    for (int c = 0; c < n_classes; c++) {
        nb->class_prior[c] = (double)counts[c] / n_samples;
        if (counts[c] > 0)
            for (int j = 0; j < n_features; j++)
                nb->class_mean[c * n_features + j] /= counts[c];
    }
    for (int i = 0; i < n_samples; i++) {
        int c = y[i];
        for (int j = 0; j < n_features; j++) {
            double d = X[i * n_features + j] - nb->class_mean[c * n_features + j];
            nb->class_var[c * n_features + j] += d * d;
        }
    }
    for (int c = 0; c < n_classes; c++)
        if (counts[c] > 0)
            for (int j = 0; j < n_features; j++) {
                nb->class_var[c * n_features + j] /= counts[c];
                if (nb->class_var[c * n_features + j] < HALA_ML_EPSILON)
                    nb->class_var[c * n_features + j] = HALA_ML_EPSILON;
            }
    free(counts);
}

int hala_ml_naive_bayes_predict_one(const HalaMLNaiveBayes *nb, const double *x) {
    int nc = nb->n_classes, nf = nb->n_features;
    double best_log = -DBL_MAX;
    int best_class = 0;
    for (int c = 0; c < nc; c++) {
        double log_prob = log(nb->class_prior[c] + HALA_ML_EPSILON);
        for (int j = 0; j < nf; j++) {
            double mu = nb->class_mean[c * nf + j];
            double var = nb->class_var[c * nf + j];
            double d = x[j] - mu;
            log_prob += -0.5 * log(2.0 * HALA_ML_PI * var) - (d * d) / (2.0 * var);
        }
        if (log_prob > best_log) { best_log = log_prob; best_class = c; }
    }
    return best_class;
}

void hala_ml_naive_bayes_predict(const HalaMLNaiveBayes *nb, const double *X,
                                  int n_samples, int *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_naive_bayes_predict_one(nb, &X[i * nb->n_features]);
}

void hala_ml_naive_bayes_free(HalaMLNaiveBayes *nb) {
    free(nb->class_mean); free(nb->class_var); free(nb->class_prior);
    nb->class_mean = NULL; nb->class_var = NULL; nb->class_prior = NULL;
}

/* ========================================================================
 * CLASSIFICATION: DECISION TREE (CART with Gini / Information Gain)
 * ======================================================================== */

#define HALA_ML_TREE_GINI    0
#define HALA_ML_TREE_ENTROPY 1

typedef struct {
    int    feature_idx;
    double threshold;
    int    left_child;
    int    right_child;
    int    is_leaf;
    int    label;
    int    n_samples;
} HalaMLTreeNode;

typedef struct {
    HalaMLTreeNode nodes[HALA_ML_MAX_NODES];
    int            n_nodes;
    int            max_depth;
    int            min_samples_split;
    int            criterion;  /* GINI or ENTROPY */
    int            n_classes;
    int            n_features;
    int            max_features; /* -1 = all features, else random subset */
} HalaMLDecisionTree;

static double hala_ml_gini(const int *labels, const int *indices, int count, int n_classes) {
    if (count == 0) return 0.0;
    int *freq = (int *)calloc(n_classes, sizeof(int));
    for (int i = 0; i < count; i++) freq[labels[indices[i]]]++;
    double gini = 1.0;
    for (int c = 0; c < n_classes; c++) {
        double p = (double)freq[c] / count;
        gini -= p * p;
    }
    free(freq);
    return gini;
}

static double hala_ml_entropy(const int *labels, const int *indices, int count, int n_classes) {
    if (count == 0) return 0.0;
    int *freq = (int *)calloc(n_classes, sizeof(int));
    for (int i = 0; i < count; i++) freq[labels[indices[i]]]++;
    double ent = 0.0;
    for (int c = 0; c < n_classes; c++) {
        double p = (double)freq[c] / count;
        if (p > HALA_ML_EPSILON) ent -= p * log(p);
    }
    free(freq);
    return ent;
}

static double hala_ml_impurity(const int *labels, const int *indices, int count,
                                int n_classes, int criterion) {
    if (criterion == HALA_ML_TREE_ENTROPY)
        return hala_ml_entropy(labels, indices, count, n_classes);
    return hala_ml_gini(labels, indices, count, n_classes);
}

static int hala_ml_majority_label(const int *labels, const int *indices,
                                   int count, int n_classes) {
    int *freq = (int *)calloc(n_classes, sizeof(int));
    for (int i = 0; i < count; i++) freq[labels[indices[i]]]++;
    int best = hala_ml_argmax_int(freq, n_classes);
    free(freq);
    return best;
}

static void hala_ml_tree_build(HalaMLDecisionTree *tree, const double *X,
                                const int *y, int *indices, int count, int depth) {
    int node_id = tree->n_nodes++;
    HalaMLTreeNode *node = &tree->nodes[node_id];
    node->n_samples = count;
    node->is_leaf = 0;
    node->left_child = -1;
    node->right_child = -1;

    int nf = tree->n_features;
    int nc = tree->n_classes;

    /* Check stopping conditions */
    if (depth >= tree->max_depth || count < tree->min_samples_split ||
        tree->n_nodes >= HALA_ML_MAX_NODES - 2) {
        node->is_leaf = 1;
        node->label = hala_ml_majority_label(y, indices, count, nc);
        return;
    }

    /* Check if all same class */
    int all_same = 1;
    for (int i = 1; i < count; i++)
        if (y[indices[i]] != y[indices[0]]) { all_same = 0; break; }
    if (all_same) {
        node->is_leaf = 1;
        node->label = y[indices[0]];
        return;
    }

    /* Select features to consider */
    int n_try = (tree->max_features > 0 && tree->max_features < nf)
                ? tree->max_features : nf;
    int *feat_idx = (int *)malloc(nf * sizeof(int));
    for (int i = 0; i < nf; i++) feat_idx[i] = i;
    if (n_try < nf) hala_ml_shuffle_indices(feat_idx, nf);

    double best_gain = -1.0;
    int best_feat = 0;
    double best_thresh = 0.0;
    double parent_imp = hala_ml_impurity(y, indices, count, nc, tree->criterion);

    int *left_buf = (int *)malloc(count * sizeof(int));
    int *right_buf = (int *)malloc(count * sizeof(int));

    for (int fi = 0; fi < n_try; fi++) {
        int f = feat_idx[fi];
        /* Collect unique thresholds (midpoints of sorted values) */
        double *vals = (double *)malloc(count * sizeof(double));
        for (int i = 0; i < count; i++) vals[i] = X[indices[i] * nf + f];
        /* Simple sort */
        for (int i = 0; i < count - 1; i++)
            for (int j = i + 1; j < count; j++)
                if (vals[j] < vals[i]) { double t = vals[i]; vals[i] = vals[j]; vals[j] = t; }

        for (int t = 0; t < count - 1; t++) {
            if (vals[t] == vals[t + 1]) continue;
            double thresh = (vals[t] + vals[t + 1]) * 0.5;
            int nl = 0, nr = 0;
            for (int i = 0; i < count; i++) {
                if (X[indices[i] * nf + f] <= thresh)
                    left_buf[nl++] = indices[i];
                else
                    right_buf[nr++] = indices[i];
            }
            if (nl == 0 || nr == 0) continue;
            double left_imp = hala_ml_impurity(y, left_buf, nl, nc, tree->criterion);
            double right_imp = hala_ml_impurity(y, right_buf, nr, nc, tree->criterion);
            double gain = parent_imp - ((double)nl / count) * left_imp
                                     - ((double)nr / count) * right_imp;
            if (gain > best_gain) {
                best_gain = gain;
                best_feat = f;
                best_thresh = thresh;
            }
        }
        free(vals);
    }
    free(feat_idx);

    if (best_gain <= 0.0) {
        node->is_leaf = 1;
        node->label = hala_ml_majority_label(y, indices, count, nc);
        free(left_buf); free(right_buf);
        return;
    }

    node->feature_idx = best_feat;
    node->threshold = best_thresh;

    int nl = 0, nr = 0;
    for (int i = 0; i < count; i++) {
        if (X[indices[i] * nf + best_feat] <= best_thresh)
            left_buf[nl++] = indices[i];
        else
            right_buf[nr++] = indices[i];
    }

    node->left_child = tree->n_nodes;
    hala_ml_tree_build(tree, X, y, left_buf, nl, depth + 1);
    node = &tree->nodes[node_id]; /* re-anchor after recursion */

    node->right_child = tree->n_nodes;
    hala_ml_tree_build(tree, X, y, right_buf, nr, depth + 1);

    free(left_buf); free(right_buf);
}

void hala_ml_decision_tree_init(HalaMLDecisionTree *tree, int max_depth,
                                 int min_samples_split, int criterion) {
    memset(tree, 0, sizeof(HalaMLDecisionTree));
    tree->max_depth = max_depth > 0 ? max_depth : HALA_ML_MAX_TREE_DEPTH;
    tree->min_samples_split = min_samples_split > 0 ? min_samples_split : 2;
    tree->criterion = criterion;
    tree->max_features = -1;
}

void hala_ml_decision_tree_fit(HalaMLDecisionTree *tree, const double *X,
                                const int *y, int n_samples, int n_features) {
    tree->n_features = n_features;
    tree->n_classes = 0;
    for (int i = 0; i < n_samples; i++)
        if (y[i] + 1 > tree->n_classes) tree->n_classes = y[i] + 1;
    tree->n_nodes = 0;
    int *indices = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) indices[i] = i;
    hala_ml_tree_build(tree, X, y, indices, n_samples, 0);
    free(indices);
}

int hala_ml_decision_tree_predict_one(const HalaMLDecisionTree *tree, const double *x) {
    int node_id = 0;
    while (!tree->nodes[node_id].is_leaf) {
        const HalaMLTreeNode *nd = &tree->nodes[node_id];
        if (x[nd->feature_idx] <= nd->threshold)
            node_id = nd->left_child;
        else
            node_id = nd->right_child;
    }
    return tree->nodes[node_id].label;
}

void hala_ml_decision_tree_predict(const HalaMLDecisionTree *tree, const double *X,
                                    int n_samples, int *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_decision_tree_predict_one(tree, &X[i * tree->n_features]);
}

/* ========================================================================
 * CLASSIFICATION: RANDOM FOREST
 * ======================================================================== */

#define HALA_ML_RF_MAX_TREES 100

typedef struct {
    HalaMLDecisionTree trees[HALA_ML_RF_MAX_TREES];
    int n_trees;
    int n_classes;
    int n_features;
} HalaMLRandomForest;

void hala_ml_random_forest_init(HalaMLRandomForest *rf, int n_trees,
                                 int max_depth, int max_features) {
    memset(rf, 0, sizeof(HalaMLRandomForest));
    rf->n_trees = n_trees > HALA_ML_RF_MAX_TREES ? HALA_ML_RF_MAX_TREES : n_trees;
    for (int t = 0; t < rf->n_trees; t++) {
        hala_ml_decision_tree_init(&rf->trees[t], max_depth, 2, HALA_ML_TREE_GINI);
        rf->trees[t].max_features = max_features;
    }
}

void hala_ml_random_forest_fit(HalaMLRandomForest *rf, const double *X,
                                const int *y, int n_samples, int n_features) {
    rf->n_features = n_features;
    rf->n_classes = 0;
    for (int i = 0; i < n_samples; i++)
        if (y[i] + 1 > rf->n_classes) rf->n_classes = y[i] + 1;

    int *bag = (int *)malloc(n_samples * sizeof(int));
    double *X_bag = (double *)malloc(n_samples * n_features * sizeof(double));
    int *y_bag = (int *)malloc(n_samples * sizeof(int));

    for (int t = 0; t < rf->n_trees; t++) {
        /* Bootstrap sample */
        for (int i = 0; i < n_samples; i++) {
            int idx = hala_ml_rand() % n_samples;
            bag[i] = idx;
            memcpy(&X_bag[i * n_features], &X[idx * n_features], n_features * sizeof(double));
            y_bag[i] = y[idx];
        }
        hala_ml_decision_tree_fit(&rf->trees[t], X_bag, y_bag, n_samples, n_features);
    }
    free(bag); free(X_bag); free(y_bag);
}

int hala_ml_random_forest_predict_one(const HalaMLRandomForest *rf, const double *x) {
    int votes[HALA_ML_MAX_CLASSES] = {0};
    for (int t = 0; t < rf->n_trees; t++) {
        int pred = hala_ml_decision_tree_predict_one(&rf->trees[t], x);
        if (pred >= 0 && pred < HALA_ML_MAX_CLASSES) votes[pred]++;
    }
    return hala_ml_argmax_int(votes, rf->n_classes);
}

void hala_ml_random_forest_predict(const HalaMLRandomForest *rf, const double *X,
                                    int n_samples, int *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_random_forest_predict_one(rf, &X[i * rf->n_features]);
}

/* ========================================================================
 * CLASSIFICATION: SUPPORT VECTOR MACHINE (Simplified SMO, linear kernel)
 * ======================================================================== */

typedef struct {
    double *weights;
    double  bias;
    int     n_features;
    double  C;
    double  tol;
    int     max_iter;
} HalaMLSVM;

void hala_ml_svm_init(HalaMLSVM *svm, double C, double tol, int max_iter) {
    memset(svm, 0, sizeof(HalaMLSVM));
    svm->C = C > 0 ? C : 1.0;
    svm->tol = tol > 0 ? tol : 1e-3;
    svm->max_iter = max_iter > 0 ? max_iter : 1000;
}

void hala_ml_svm_fit(HalaMLSVM *svm, const double *X, const int *y,
                      int n_samples, int n_features) {
    svm->n_features = n_features;
    svm->weights = (double *)calloc(n_features, sizeof(double));
    svm->bias = 0.0;

    double *alpha = (double *)calloc(n_samples, sizeof(double));
    double *ys = (double *)malloc(n_samples * sizeof(double));
    /* Convert labels to +1/-1 */
    for (int i = 0; i < n_samples; i++)
        ys[i] = (y[i] > 0) ? 1.0 : -1.0;

    /* Precompute kernel (linear: dot products) */
    double *K = (double *)malloc(n_samples * n_samples * sizeof(double));
    for (int i = 0; i < n_samples; i++)
        for (int j = i; j < n_samples; j++) {
            double d = hala_ml_dot(&X[i * n_features], &X[j * n_features], n_features);
            K[i * n_samples + j] = d;
            K[j * n_samples + i] = d;
        }

    /* Simplified SMO */
    for (int iter = 0; iter < svm->max_iter; iter++) {
        int changed = 0;
        for (int i = 0; i < n_samples; i++) {
            double fi = svm->bias;
            for (int k = 0; k < n_samples; k++)
                fi += alpha[k] * ys[k] * K[k * n_samples + i];
            double Ei = fi - ys[i];

            if ((ys[i] * Ei < -svm->tol && alpha[i] < svm->C) ||
                (ys[i] * Ei > svm->tol && alpha[i] > 0)) {
                /* Pick random j != i */
                int j = hala_ml_rand() % n_samples;
                while (j == i) j = hala_ml_rand() % n_samples;

                double fj = svm->bias;
                for (int k = 0; k < n_samples; k++)
                    fj += alpha[k] * ys[k] * K[k * n_samples + j];
                double Ej = fj - ys[j];

                double ai_old = alpha[i], aj_old = alpha[j];
                double L, H;
                if ((int)ys[i] != (int)ys[j]) {
                    L = fmax(0, alpha[j] - alpha[i]);
                    H = fmin(svm->C, svm->C + alpha[j] - alpha[i]);
                } else {
                    L = fmax(0, alpha[i] + alpha[j] - svm->C);
                    H = fmin(svm->C, alpha[i] + alpha[j]);
                }
                if (fabs(L - H) < HALA_ML_EPSILON) continue;

                double eta = 2.0 * K[i * n_samples + j]
                           - K[i * n_samples + i] - K[j * n_samples + j];
                if (eta >= 0) continue;

                alpha[j] -= ys[j] * (Ei - Ej) / eta;
                if (alpha[j] > H) alpha[j] = H;
                if (alpha[j] < L) alpha[j] = L;
                if (fabs(alpha[j] - aj_old) < 1e-5) continue;

                alpha[i] += ys[i] * ys[j] * (aj_old - alpha[j]);

                double b1 = svm->bias - Ei
                    - ys[i] * (alpha[i] - ai_old) * K[i * n_samples + i]
                    - ys[j] * (alpha[j] - aj_old) * K[i * n_samples + j];
                double b2 = svm->bias - Ej
                    - ys[i] * (alpha[i] - ai_old) * K[i * n_samples + j]
                    - ys[j] * (alpha[j] - aj_old) * K[j * n_samples + j];

                if (alpha[i] > 0 && alpha[i] < svm->C) svm->bias = b1;
                else if (alpha[j] > 0 && alpha[j] < svm->C) svm->bias = b2;
                else svm->bias = (b1 + b2) * 0.5;
                changed++;
            }
        }
        if (changed == 0) break;
    }

    /* Extract weights: w = sum(alpha_i * y_i * x_i) */
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < n_features; j++)
            svm->weights[j] += alpha[i] * ys[i] * X[i * n_features + j];

    free(alpha); free(ys); free(K);
}

int hala_ml_svm_predict_one(const HalaMLSVM *svm, const double *x) {
    double val = hala_ml_dot(svm->weights, x, svm->n_features) + svm->bias;
    return val >= 0.0 ? 1 : 0;
}

void hala_ml_svm_predict(const HalaMLSVM *svm, const double *X,
                          int n_samples, int *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_svm_predict_one(svm, &X[i * svm->n_features]);
}

void hala_ml_svm_free(HalaMLSVM *svm) {
    free(svm->weights); svm->weights = NULL;
}

/* ========================================================================
 * CLASSIFICATION: LOGISTIC REGRESSION (Gradient Descent)
 * ======================================================================== */

typedef struct {
    double *weights;
    double  bias;
    int     n_features;
    double  lr;
    int     max_iter;
    double  reg_lambda; /* L2 regularization */
} HalaMLLogisticRegression;

void hala_ml_logistic_regression_init(HalaMLLogisticRegression *lr,
                                       double learning_rate, int max_iter,
                                       double reg_lambda) {
    memset(lr, 0, sizeof(HalaMLLogisticRegression));
    lr->lr = learning_rate > 0 ? learning_rate : 0.01;
    lr->max_iter = max_iter > 0 ? max_iter : 1000;
    lr->reg_lambda = reg_lambda;
}

void hala_ml_logistic_regression_fit(HalaMLLogisticRegression *lr,
                                      const double *X, const int *y,
                                      int n_samples, int n_features) {
    lr->n_features = n_features;
    lr->weights = (double *)calloc(n_features, sizeof(double));
    lr->bias = 0.0;

    for (int iter = 0; iter < lr->max_iter; iter++) {
        double *dw = (double *)calloc(n_features, sizeof(double));
        double db = 0.0;
        for (int i = 0; i < n_samples; i++) {
            double z = hala_ml_dot(lr->weights, &X[i * n_features], n_features) + lr->bias;
            double pred = hala_ml_sigmoid(z);
            double err = pred - (double)y[i];
            for (int j = 0; j < n_features; j++)
                dw[j] += err * X[i * n_features + j];
            db += err;
        }
        for (int j = 0; j < n_features; j++) {
            dw[j] = dw[j] / n_samples + lr->reg_lambda * lr->weights[j];
            lr->weights[j] -= lr->lr * dw[j];
        }
        lr->bias -= lr->lr * (db / n_samples);
        free(dw);
    }
}

int hala_ml_logistic_regression_predict_one(const HalaMLLogisticRegression *lr,
                                             const double *x) {
    double z = hala_ml_dot(lr->weights, x, lr->n_features) + lr->bias;
    return hala_ml_sigmoid(z) >= 0.5 ? 1 : 0;
}

double hala_ml_logistic_regression_predict_proba(const HalaMLLogisticRegression *lr,
                                                  const double *x) {
    double z = hala_ml_dot(lr->weights, x, lr->n_features) + lr->bias;
    return hala_ml_sigmoid(z);
}

void hala_ml_logistic_regression_predict(const HalaMLLogisticRegression *lr,
                                          const double *X, int n_samples, int *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_logistic_regression_predict_one(lr, &X[i * lr->n_features]);
}

void hala_ml_logistic_regression_free(HalaMLLogisticRegression *lr) {
    free(lr->weights); lr->weights = NULL;
}

/* ========================================================================
 * REGRESSION: LINEAR REGRESSION (Normal Equation)
 * ======================================================================== */

typedef struct {
    double *weights; /* n_features + 1 (includes bias as last element) */
    int     n_features;
} HalaMLLinearRegression;

void hala_ml_linear_regression_fit(HalaMLLinearRegression *reg, const double *X,
                                    const double *y, int n_samples, int n_features) {
    reg->n_features = n_features;
    int p = n_features + 1; /* augmented with bias column */
    reg->weights = (double *)calloc(p, sizeof(double));

    /* Build augmented matrix X_aug: [X | 1] */
    double *Xa = (double *)malloc(n_samples * p * sizeof(double));
    for (int i = 0; i < n_samples; i++) {
        for (int j = 0; j < n_features; j++)
            Xa[i * p + j] = X[i * n_features + j];
        Xa[i * p + n_features] = 1.0;
    }

    /* Normal equation: w = (X^T X)^{-1} X^T y */
    double *XtX = (double *)calloc(p * p, sizeof(double));
    double *Xty = (double *)calloc(p, sizeof(double));
    double *Xt = (double *)malloc(p * n_samples * sizeof(double));

    hala_ml_mat_transpose(Xa, n_samples, p, Xt);
    hala_ml_mat_mul(Xt, p, n_samples, Xa, p, XtX);

    for (int i = 0; i < p; i++) {
        Xty[i] = 0.0;
        for (int k = 0; k < n_samples; k++)
            Xty[i] += Xt[i * n_samples + k] * y[k];
    }

    /* Solve XtX * w = Xty */
    hala_ml_solve_linear(XtX, Xty, p, reg->weights);

    free(Xa); free(XtX); free(Xty); free(Xt);
}

double hala_ml_linear_regression_predict_one(const HalaMLLinearRegression *reg,
                                              const double *x) {
    double val = reg->weights[reg->n_features]; /* bias */
    for (int j = 0; j < reg->n_features; j++)
        val += reg->weights[j] * x[j];
    return val;
}

void hala_ml_linear_regression_predict(const HalaMLLinearRegression *reg,
                                        const double *X, int n_samples, double *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_linear_regression_predict_one(reg, &X[i * reg->n_features]);
}

void hala_ml_linear_regression_free(HalaMLLinearRegression *reg) {
    free(reg->weights); reg->weights = NULL;
}

/* ========================================================================
 * REGRESSION: RIDGE REGRESSION (L2 regularized)
 * ======================================================================== */

typedef struct {
    double *weights;
    int     n_features;
    double  alpha;
} HalaMLRidgeRegression;

void hala_ml_ridge_regression_fit(HalaMLRidgeRegression *reg, const double *X,
                                   const double *y, int n_samples, int n_features,
                                   double alpha) {
    reg->n_features = n_features;
    reg->alpha = alpha;
    int p = n_features + 1;
    reg->weights = (double *)calloc(p, sizeof(double));

    double *Xa = (double *)malloc(n_samples * p * sizeof(double));
    for (int i = 0; i < n_samples; i++) {
        for (int j = 0; j < n_features; j++)
            Xa[i * p + j] = X[i * n_features + j];
        Xa[i * p + n_features] = 1.0;
    }

    double *XtX = (double *)calloc(p * p, sizeof(double));
    double *Xty = (double *)calloc(p, sizeof(double));
    double *Xt = (double *)malloc(p * n_samples * sizeof(double));

    hala_ml_mat_transpose(Xa, n_samples, p, Xt);
    hala_ml_mat_mul(Xt, p, n_samples, Xa, p, XtX);

    /* Add regularization: XtX += alpha * I (don't regularize bias) */
    for (int i = 0; i < n_features; i++)
        XtX[i * p + i] += alpha;

    for (int i = 0; i < p; i++)
        for (int k = 0; k < n_samples; k++)
            Xty[i] += Xt[i * n_samples + k] * y[k];

    hala_ml_solve_linear(XtX, Xty, p, reg->weights);

    free(Xa); free(XtX); free(Xty); free(Xt);
}

double hala_ml_ridge_regression_predict_one(const HalaMLRidgeRegression *reg,
                                             const double *x) {
    double val = reg->weights[reg->n_features];
    for (int j = 0; j < reg->n_features; j++)
        val += reg->weights[j] * x[j];
    return val;
}

void hala_ml_ridge_regression_predict(const HalaMLRidgeRegression *reg,
                                       const double *X, int n_samples, double *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_ridge_regression_predict_one(reg, &X[i * reg->n_features]);
}

void hala_ml_ridge_regression_free(HalaMLRidgeRegression *reg) {
    free(reg->weights); reg->weights = NULL;
}

/* ========================================================================
 * REGRESSION: LASSO REGRESSION (L1 regularized, Coordinate Descent)
 * ======================================================================== */

typedef struct {
    double *weights;
    double  bias;
    int     n_features;
    double  alpha;
    int     max_iter;
} HalaMLLassoRegression;

void hala_ml_lasso_regression_fit(HalaMLLassoRegression *reg, const double *X,
                                   const double *y, int n_samples, int n_features,
                                   double alpha, int max_iter) {
    reg->n_features = n_features;
    reg->alpha = alpha;
    reg->max_iter = max_iter > 0 ? max_iter : 1000;
    reg->weights = (double *)calloc(n_features, sizeof(double));
    reg->bias = 0.0;

    /* Coordinate descent */
    double *residual = (double *)malloc(n_samples * sizeof(double));

    for (int iter = 0; iter < reg->max_iter; iter++) {
        /* Compute residuals */
        for (int i = 0; i < n_samples; i++) {
            residual[i] = y[i] - reg->bias;
            for (int j = 0; j < n_features; j++)
                residual[i] -= reg->weights[j] * X[i * n_features + j];
        }

        /* Update bias */
        double sum_r = 0.0;
        for (int i = 0; i < n_samples; i++) sum_r += residual[i];
        reg->bias += sum_r / n_samples;
        for (int i = 0; i < n_samples; i++) residual[i] -= sum_r / n_samples;

        /* Update each weight */
        for (int j = 0; j < n_features; j++) {
            /* Add back contribution of w_j */
            for (int i = 0; i < n_samples; i++)
                residual[i] += reg->weights[j] * X[i * n_features + j];

            double rho = 0.0;
            double x2sum = 0.0;
            for (int i = 0; i < n_samples; i++) {
                double xij = X[i * n_features + j];
                rho += xij * residual[i];
                x2sum += xij * xij;
            }

            /* Soft thresholding */
            if (rho > alpha * n_samples * 0.5)
                reg->weights[j] = (rho - alpha * n_samples * 0.5) / x2sum;
            else if (rho < -alpha * n_samples * 0.5)
                reg->weights[j] = (rho + alpha * n_samples * 0.5) / x2sum;
            else
                reg->weights[j] = 0.0;

            /* Remove contribution of updated w_j */
            for (int i = 0; i < n_samples; i++)
                residual[i] -= reg->weights[j] * X[i * n_features + j];
        }
    }
    free(residual);
}

double hala_ml_lasso_regression_predict_one(const HalaMLLassoRegression *reg,
                                             const double *x) {
    double val = reg->bias;
    for (int j = 0; j < reg->n_features; j++)
        val += reg->weights[j] * x[j];
    return val;
}

void hala_ml_lasso_regression_predict(const HalaMLLassoRegression *reg,
                                       const double *X, int n_samples, double *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_lasso_regression_predict_one(reg, &X[i * reg->n_features]);
}

void hala_ml_lasso_regression_free(HalaMLLassoRegression *reg) {
    free(reg->weights); reg->weights = NULL;
}

/* ========================================================================
 * REGRESSION: POLYNOMIAL REGRESSION
 * ======================================================================== */

typedef struct {
    HalaMLLinearRegression linear;
    int degree;
    int n_original_features;
    int n_poly_features;
} HalaMLPolynomialRegression;

/* Expand features to polynomial: for 1D input with degree d, produces [x, x^2, ..., x^d] */
static int hala_ml_poly_feature_count(int n_features, int degree) {
    /* Simple: for each feature, add powers up to degree */
    return n_features * degree;
}

static void hala_ml_poly_expand(const double *X, int n_samples, int n_features,
                                 int degree, double *Xpoly) {
    int np = n_features * degree;
    for (int i = 0; i < n_samples; i++) {
        int col = 0;
        for (int j = 0; j < n_features; j++) {
            double val = 1.0;
            for (int d = 1; d <= degree; d++) {
                val *= X[i * n_features + j];
                Xpoly[i * np + col++] = val;
            }
        }
    }
}

void hala_ml_polynomial_regression_fit(HalaMLPolynomialRegression *reg,
                                        const double *X, const double *y,
                                        int n_samples, int n_features, int degree) {
    reg->degree = degree;
    reg->n_original_features = n_features;
    reg->n_poly_features = hala_ml_poly_feature_count(n_features, degree);

    double *Xpoly = (double *)malloc(n_samples * reg->n_poly_features * sizeof(double));
    hala_ml_poly_expand(X, n_samples, n_features, degree, Xpoly);
    hala_ml_linear_regression_fit(&reg->linear, Xpoly, y, n_samples, reg->n_poly_features);
    free(Xpoly);
}

double hala_ml_polynomial_regression_predict_one(const HalaMLPolynomialRegression *reg,
                                                  const double *x) {
    double *xpoly = (double *)malloc(reg->n_poly_features * sizeof(double));
    int col = 0;
    for (int j = 0; j < reg->n_original_features; j++) {
        double val = 1.0;
        for (int d = 1; d <= reg->degree; d++) {
            val *= x[j];
            xpoly[col++] = val;
        }
    }
    double result = hala_ml_linear_regression_predict_one(&reg->linear, xpoly);
    free(xpoly);
    return result;
}

void hala_ml_polynomial_regression_predict(const HalaMLPolynomialRegression *reg,
                                            const double *X, int n_samples, double *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_polynomial_regression_predict_one(reg, &X[i * reg->n_original_features]);
}

void hala_ml_polynomial_regression_free(HalaMLPolynomialRegression *reg) {
    hala_ml_linear_regression_free(&reg->linear);
}

/* ========================================================================
 * REGRESSION: KNN REGRESSION
 * ======================================================================== */

typedef struct {
    double *X_train;
    double *y_train;
    int     n_samples;
    int     n_features;
    int     k;
} HalaMLKNNRegression;

void hala_ml_knn_regression_init(HalaMLKNNRegression *knn, int k) {
    memset(knn, 0, sizeof(HalaMLKNNRegression));
    knn->k = k;
}

void hala_ml_knn_regression_fit(HalaMLKNNRegression *knn, const double *X,
                                 const double *y, int n_samples, int n_features) {
    knn->n_samples = n_samples;
    knn->n_features = n_features;
    knn->X_train = (double *)malloc(n_samples * n_features * sizeof(double));
    knn->y_train = (double *)malloc(n_samples * sizeof(double));
    memcpy(knn->X_train, X, n_samples * n_features * sizeof(double));
    memcpy(knn->y_train, y, n_samples * sizeof(double));
}

double hala_ml_knn_regression_predict_one(const HalaMLKNNRegression *knn, const double *x) {
    int n = knn->n_samples, nf = knn->n_features, k = knn->k;
    double *dists = (double *)malloc(n * sizeof(double));
    int *idx = (int *)malloc(n * sizeof(int));
    for (int i = 0; i < n; i++) {
        idx[i] = i;
        dists[i] = hala_ml_euclidean_dist(x, &knn->X_train[i * nf], nf);
    }
    for (int i = 0; i < k; i++) {
        int mi = i;
        for (int j = i + 1; j < n; j++)
            if (dists[j] < dists[mi]) mi = j;
        double td = dists[i]; dists[i] = dists[mi]; dists[mi] = td;
        int ti = idx[i]; idx[i] = idx[mi]; idx[mi] = ti;
    }
    double sum = 0.0;
    for (int i = 0; i < k; i++) sum += knn->y_train[idx[i]];
    free(dists); free(idx);
    return sum / k;
}

void hala_ml_knn_regression_predict(const HalaMLKNNRegression *knn,
                                     const double *X, int n_samples, double *y_out) {
    for (int i = 0; i < n_samples; i++)
        y_out[i] = hala_ml_knn_regression_predict_one(knn, &X[i * knn->n_features]);
}

void hala_ml_knn_regression_free(HalaMLKNNRegression *knn) {
    free(knn->X_train); free(knn->y_train);
    knn->X_train = NULL; knn->y_train = NULL;
}

/* ========================================================================
 * CLUSTERING: K-MEANS
 * ======================================================================== */

typedef struct {
    double *centroids; /* k x n_features */
    int    *labels;
    int     k;
    int     n_features;
    int     max_iter;
    int     n_samples;
} HalaMLKMeans;

void hala_ml_kmeans_init(HalaMLKMeans *km, int k, int max_iter) {
    memset(km, 0, sizeof(HalaMLKMeans));
    km->k = k;
    km->max_iter = max_iter > 0 ? max_iter : 100;
}

void hala_ml_kmeans_fit(HalaMLKMeans *km, const double *X, int n_samples, int n_features) {
    km->n_features = n_features;
    km->n_samples = n_samples;
    km->centroids = (double *)malloc(km->k * n_features * sizeof(double));
    km->labels = (int *)malloc(n_samples * sizeof(int));

    /* Initialize centroids: random samples */
    int *perm = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) perm[i] = i;
    hala_ml_shuffle_indices(perm, n_samples);
    for (int c = 0; c < km->k; c++)
        memcpy(&km->centroids[c * n_features], &X[perm[c] * n_features],
               n_features * sizeof(double));
    free(perm);

    int *counts = (int *)malloc(km->k * sizeof(int));
    double *new_centroids = (double *)malloc(km->k * n_features * sizeof(double));

    for (int iter = 0; iter < km->max_iter; iter++) {
        /* Assign labels */
        for (int i = 0; i < n_samples; i++) {
            double best_d = DBL_MAX;
            int best_c = 0;
            for (int c = 0; c < km->k; c++) {
                double d = hala_ml_euclidean_dist(&X[i * n_features],
                                                   &km->centroids[c * n_features], n_features);
                if (d < best_d) { best_d = d; best_c = c; }
            }
            km->labels[i] = best_c;
        }

        /* Update centroids */
        memset(new_centroids, 0, km->k * n_features * sizeof(double));
        memset(counts, 0, km->k * sizeof(int));
        for (int i = 0; i < n_samples; i++) {
            int c = km->labels[i];
            counts[c]++;
            for (int j = 0; j < n_features; j++)
                new_centroids[c * n_features + j] += X[i * n_features + j];
        }

        int converged = 1;
        for (int c = 0; c < km->k; c++) {
            if (counts[c] == 0) continue;
            for (int j = 0; j < n_features; j++) {
                new_centroids[c * n_features + j] /= counts[c];
                if (fabs(new_centroids[c * n_features + j] - km->centroids[c * n_features + j])
                    > HALA_ML_EPSILON)
                    converged = 0;
            }
        }
        memcpy(km->centroids, new_centroids, km->k * n_features * sizeof(double));
        if (converged) break;
    }
    free(counts); free(new_centroids);
}

int hala_ml_kmeans_predict_one(const HalaMLKMeans *km, const double *x) {
    double best_d = DBL_MAX;
    int best_c = 0;
    for (int c = 0; c < km->k; c++) {
        double d = hala_ml_euclidean_dist(x, &km->centroids[c * km->n_features], km->n_features);
        if (d < best_d) { best_d = d; best_c = c; }
    }
    return best_c;
}

void hala_ml_kmeans_predict(const HalaMLKMeans *km, const double *X,
                             int n_samples, int *labels_out) {
    for (int i = 0; i < n_samples; i++)
        labels_out[i] = hala_ml_kmeans_predict_one(km, &X[i * km->n_features]);
}

double hala_ml_kmeans_inertia(const HalaMLKMeans *km, const double *X) {
    double inertia = 0.0;
    for (int i = 0; i < km->n_samples; i++) {
        double d = hala_ml_euclidean_dist(&X[i * km->n_features],
                                           &km->centroids[km->labels[i] * km->n_features],
                                           km->n_features);
        inertia += d * d;
    }
    return inertia;
}

void hala_ml_kmeans_free(HalaMLKMeans *km) {
    free(km->centroids); free(km->labels);
    km->centroids = NULL; km->labels = NULL;
}

/* ========================================================================
 * CLUSTERING: DBSCAN
 * ======================================================================== */

#define HALA_ML_DBSCAN_NOISE     -1
#define HALA_ML_DBSCAN_UNDEFINED -2

typedef struct {
    int    *labels;
    int     n_clusters;
    int     n_samples;
    int     n_features;
    double  eps;
    int     min_pts;
} HalaMLDBSCAN;

void hala_ml_dbscan_init(HalaMLDBSCAN *db, double eps, int min_pts) {
    memset(db, 0, sizeof(HalaMLDBSCAN));
    db->eps = eps;
    db->min_pts = min_pts;
}

void hala_ml_dbscan_fit(HalaMLDBSCAN *db, const double *X, int n_samples, int n_features) {
    db->n_samples = n_samples;
    db->n_features = n_features;
    db->labels = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) db->labels[i] = HALA_ML_DBSCAN_UNDEFINED;

    int *neighbors = (int *)malloc(n_samples * sizeof(int));
    int *queue = (int *)malloc(n_samples * sizeof(int));
    int cluster_id = 0;

    for (int i = 0; i < n_samples; i++) {
        if (db->labels[i] != HALA_ML_DBSCAN_UNDEFINED) continue;

        /* Find neighbors of i */
        int n_neighbors = 0;
        for (int j = 0; j < n_samples; j++) {
            if (hala_ml_euclidean_dist(&X[i * n_features], &X[j * n_features], n_features)
                <= db->eps)
                neighbors[n_neighbors++] = j;
        }

        if (n_neighbors < db->min_pts) {
            db->labels[i] = HALA_ML_DBSCAN_NOISE;
            continue;
        }

        db->labels[i] = cluster_id;

        /* BFS expansion */
        int q_start = 0, q_end = 0;
        for (int ni = 0; ni < n_neighbors; ni++) {
            if (neighbors[ni] != i)
                queue[q_end++] = neighbors[ni];
        }

        while (q_start < q_end) {
            int q = queue[q_start++];
            if (db->labels[q] == HALA_ML_DBSCAN_NOISE)
                db->labels[q] = cluster_id;
            if (db->labels[q] != HALA_ML_DBSCAN_UNDEFINED) continue;
            db->labels[q] = cluster_id;

            /* Find neighbors of q */
            int n_q_neighbors = 0;
            int *q_neighbors = (int *)malloc(n_samples * sizeof(int));
            for (int j = 0; j < n_samples; j++) {
                if (hala_ml_euclidean_dist(&X[q * n_features], &X[j * n_features], n_features)
                    <= db->eps)
                    q_neighbors[n_q_neighbors++] = j;
            }

            if (n_q_neighbors >= db->min_pts) {
                for (int ni = 0; ni < n_q_neighbors; ni++) {
                    int nb = q_neighbors[ni];
                    if (db->labels[nb] == HALA_ML_DBSCAN_UNDEFINED ||
                        db->labels[nb] == HALA_ML_DBSCAN_NOISE) {
                        if (db->labels[nb] == HALA_ML_DBSCAN_UNDEFINED)
                            queue[q_end++] = nb;
                        db->labels[nb] = cluster_id;
                    }
                }
            }
            free(q_neighbors);
        }
        cluster_id++;
    }
    db->n_clusters = cluster_id;
    free(neighbors); free(queue);
}

void hala_ml_dbscan_free(HalaMLDBSCAN *db) {
    free(db->labels); db->labels = NULL;
}

/* ========================================================================
 * CLUSTERING: HIERARCHICAL (Agglomerative, Single/Complete/Average Linkage)
 * ======================================================================== */

#define HALA_ML_LINKAGE_SINGLE   0
#define HALA_ML_LINKAGE_COMPLETE 1
#define HALA_ML_LINKAGE_AVERAGE  2

typedef struct {
    int *labels;
    int  n_clusters;
    int  n_samples;
} HalaMLHierarchical;

void hala_ml_hierarchical_fit(HalaMLHierarchical *hc, const double *X,
                               int n_samples, int n_features,
                               int n_clusters, int linkage) {
    hc->n_samples = n_samples;
    hc->n_clusters = n_clusters;
    hc->labels = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) hc->labels[i] = i;

    int *cluster_size = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) cluster_size[i] = 1;

    /* Distance matrix (upper triangle) */
    double *dist = (double *)malloc(n_samples * n_samples * sizeof(double));
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < n_samples; j++) {
            if (i == j) dist[i * n_samples + j] = DBL_MAX;
            else dist[i * n_samples + j] = hala_ml_euclidean_dist(
                &X[i * n_features], &X[j * n_features], n_features);
        }

    int current_clusters = n_samples;
    int *active = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) active[i] = 1;

    while (current_clusters > n_clusters) {
        /* Find closest pair */
        double min_d = DBL_MAX;
        int mi = -1, mj = -1;
        for (int i = 0; i < n_samples; i++) {
            if (!active[i]) continue;
            for (int j = i + 1; j < n_samples; j++) {
                if (!active[j]) continue;
                if (dist[i * n_samples + j] < min_d) {
                    min_d = dist[i * n_samples + j];
                    mi = i; mj = j;
                }
            }
        }
        if (mi < 0) break;

        /* Merge mj into mi */
        for (int i = 0; i < n_samples; i++)
            if (hc->labels[i] == hc->labels[mj])
                hc->labels[i] = hc->labels[mi];

        /* Update distances */
        int si = cluster_size[mi], sj = cluster_size[mj];
        for (int k = 0; k < n_samples; k++) {
            if (!active[k] || k == mi || k == mj) continue;
            double di = dist[mi * n_samples + k];
            if (dist[k * n_samples + mi] < di) di = dist[k * n_samples + mi];
            double dj = dist[mj * n_samples + k];
            if (dist[k * n_samples + mj] < dj) dj = dist[k * n_samples + mj];

            double new_d;
            if (linkage == HALA_ML_LINKAGE_SINGLE)
                new_d = fmin(di, dj);
            else if (linkage == HALA_ML_LINKAGE_COMPLETE)
                new_d = fmax(di, dj);
            else /* average */
                new_d = (di * si + dj * sj) / (si + sj);

            dist[mi * n_samples + k] = new_d;
            dist[k * n_samples + mi] = new_d;
        }
        cluster_size[mi] += cluster_size[mj];
        active[mj] = 0;
        current_clusters--;
    }

    /* Relabel to 0..n_clusters-1 */
    int *label_map = (int *)calloc(n_samples, sizeof(int));
    int next_label = 0;
    for (int i = 0; i < n_samples; i++) label_map[i] = -1;
    for (int i = 0; i < n_samples; i++) {
        if (label_map[hc->labels[i]] == -1)
            label_map[hc->labels[i]] = next_label++;
        hc->labels[i] = label_map[hc->labels[i]];
    }

    free(cluster_size); free(dist); free(active); free(label_map);
}

void hala_ml_hierarchical_free(HalaMLHierarchical *hc) {
    free(hc->labels); hc->labels = NULL;
}

/* ========================================================================
 * CLUSTERING: GAUSSIAN MIXTURE MODEL (EM Algorithm)
 * ======================================================================== */

typedef struct {
    double *means;       /* k x n_features */
    double *covariances; /* k x n_features x n_features */
    double *weights;     /* k */
    int     k;
    int     n_features;
    int     max_iter;
    int    *labels;
    int     n_samples;
} HalaMLGMM;

void hala_ml_gmm_init(HalaMLGMM *gmm, int k, int max_iter) {
    memset(gmm, 0, sizeof(HalaMLGMM));
    gmm->k = k;
    gmm->max_iter = max_iter > 0 ? max_iter : 100;
}

static double hala_ml_gmm_gaussian_pdf(const double *x, const double *mean,
                                        const double *cov_inv, double cov_det,
                                        int n_features) {
    double *diff = (double *)malloc(n_features * sizeof(double));
    for (int i = 0; i < n_features; i++) diff[i] = x[i] - mean[i];
    double *tmp = (double *)malloc(n_features * sizeof(double));
    for (int i = 0; i < n_features; i++) {
        tmp[i] = 0.0;
        for (int j = 0; j < n_features; j++)
            tmp[i] += cov_inv[i * n_features + j] * diff[j];
    }
    double exponent = 0.0;
    for (int i = 0; i < n_features; i++) exponent += diff[i] * tmp[i];
    free(diff); free(tmp);

    double norm = pow(2.0 * HALA_ML_PI, n_features * 0.5) * sqrt(fabs(cov_det) + HALA_ML_EPSILON);
    return exp(-0.5 * exponent) / (norm + HALA_ML_EPSILON);
}

void hala_ml_gmm_fit(HalaMLGMM *gmm, const double *X, int n_samples, int n_features) {
    int k = gmm->k, nf = n_features;
    gmm->n_features = nf;
    gmm->n_samples = n_samples;
    gmm->means = (double *)malloc(k * nf * sizeof(double));
    gmm->covariances = (double *)malloc(k * nf * nf * sizeof(double));
    gmm->weights = (double *)malloc(k * sizeof(double));
    gmm->labels = (int *)malloc(n_samples * sizeof(int));

    /* Initialize: random means from data, identity covariances, equal weights */
    int *perm = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) perm[i] = i;
    hala_ml_shuffle_indices(perm, n_samples);
    for (int c = 0; c < k; c++) {
        memcpy(&gmm->means[c * nf], &X[perm[c] * nf], nf * sizeof(double));
        gmm->weights[c] = 1.0 / k;
        memset(&gmm->covariances[c * nf * nf], 0, nf * nf * sizeof(double));
        for (int j = 0; j < nf; j++)
            gmm->covariances[c * nf * nf + j * nf + j] = 1.0;
    }
    free(perm);

    double *resp = (double *)malloc(n_samples * k * sizeof(double));
    double *cov_inv = (double *)malloc(nf * nf * sizeof(double));

    for (int iter = 0; iter < gmm->max_iter; iter++) {
        /* E-step: compute responsibilities */
        for (int i = 0; i < n_samples; i++) {
            double total = 0.0;
            for (int c = 0; c < k; c++) {
                double det = 1.0;
                /* Simple determinant for diagonal-dominant: product of diagonal */
                for (int j = 0; j < nf; j++)
                    det *= gmm->covariances[c * nf * nf + j * nf + j];

                if (hala_ml_mat_invert(&gmm->covariances[c * nf * nf], nf, cov_inv) != 0) {
                    /* Fallback: identity inverse */
                    memset(cov_inv, 0, nf * nf * sizeof(double));
                    for (int j = 0; j < nf; j++) cov_inv[j * nf + j] = 1.0;
                    det = 1.0;
                }

                double pdf = hala_ml_gmm_gaussian_pdf(&X[i * nf], &gmm->means[c * nf],
                                                       cov_inv, det, nf);
                resp[i * k + c] = gmm->weights[c] * pdf;
                total += resp[i * k + c];
            }
            if (total < HALA_ML_EPSILON) total = HALA_ML_EPSILON;
            for (int c = 0; c < k; c++)
                resp[i * k + c] /= total;
        }

        /* M-step */
        for (int c = 0; c < k; c++) {
            double Nk = 0.0;
            for (int i = 0; i < n_samples; i++) Nk += resp[i * k + c];
            if (Nk < HALA_ML_EPSILON) Nk = HALA_ML_EPSILON;

            gmm->weights[c] = Nk / n_samples;

            /* Update mean */
            memset(&gmm->means[c * nf], 0, nf * sizeof(double));
            for (int i = 0; i < n_samples; i++)
                for (int j = 0; j < nf; j++)
                    gmm->means[c * nf + j] += resp[i * k + c] * X[i * nf + j];
            for (int j = 0; j < nf; j++)
                gmm->means[c * nf + j] /= Nk;

            /* Update covariance */
            memset(&gmm->covariances[c * nf * nf], 0, nf * nf * sizeof(double));
            for (int i = 0; i < n_samples; i++) {
                for (int a = 0; a < nf; a++)
                    for (int b = 0; b < nf; b++)
                        gmm->covariances[c * nf * nf + a * nf + b] +=
                            resp[i * k + c] *
                            (X[i * nf + a] - gmm->means[c * nf + a]) *
                            (X[i * nf + b] - gmm->means[c * nf + b]);
            }
            for (int a = 0; a < nf; a++)
                for (int b = 0; b < nf; b++)
                    gmm->covariances[c * nf * nf + a * nf + b] /= Nk;

            /* Regularize diagonal */
            for (int j = 0; j < nf; j++)
                gmm->covariances[c * nf * nf + j * nf + j] += 1e-6;
        }
    }

    /* Assign labels */
    for (int i = 0; i < n_samples; i++) {
        int best = 0;
        for (int c = 1; c < k; c++)
            if (resp[i * k + c] > resp[i * k + best]) best = c;
        gmm->labels[i] = best;
    }

    free(resp); free(cov_inv);
}

void hala_ml_gmm_free(HalaMLGMM *gmm) {
    free(gmm->means); free(gmm->covariances);
    free(gmm->weights); free(gmm->labels);
    gmm->means = NULL; gmm->covariances = NULL;
    gmm->weights = NULL; gmm->labels = NULL;
}

/* ========================================================================
 * DIMENSIONALITY REDUCTION: PCA (Power Iteration Method)
 * ======================================================================== */

typedef struct {
    double *components;    /* n_components x n_features */
    double *mean;          /* n_features */
    double *eigenvalues;   /* n_components */
    int     n_components;
    int     n_features;
} HalaMLPCA;

void hala_ml_pca_fit(HalaMLPCA *pca, const double *X, int n_samples,
                      int n_features, int n_components) {
    pca->n_features = n_features;
    pca->n_components = n_components;
    pca->mean = (double *)calloc(n_features, sizeof(double));
    pca->components = (double *)malloc(n_components * n_features * sizeof(double));
    pca->eigenvalues = (double *)malloc(n_components * sizeof(double));

    /* Compute mean */
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < n_features; j++)
            pca->mean[j] += X[i * n_features + j];
    for (int j = 0; j < n_features; j++)
        pca->mean[j] /= n_samples;

    /* Center data */
    double *Xc = (double *)malloc(n_samples * n_features * sizeof(double));
    for (int i = 0; i < n_samples; i++)
        for (int j = 0; j < n_features; j++)
            Xc[i * n_features + j] = X[i * n_features + j] - pca->mean[j];

    /* Covariance matrix: (1/n) * Xc^T * Xc */
    double *cov = (double *)calloc(n_features * n_features, sizeof(double));
    for (int i = 0; i < n_samples; i++)
        for (int a = 0; a < n_features; a++)
            for (int b = 0; b < n_features; b++)
                cov[a * n_features + b] += Xc[i * n_features + a] * Xc[i * n_features + b];
    for (int a = 0; a < n_features; a++)
        for (int b = 0; b < n_features; b++)
            cov[a * n_features + b] /= n_samples;

    /* Power iteration for each component */
    double *v = (double *)malloc(n_features * sizeof(double));
    double *Av = (double *)malloc(n_features * sizeof(double));

    for (int comp = 0; comp < n_components; comp++) {
        /* Random initial vector */
        for (int j = 0; j < n_features; j++)
            v[j] = hala_ml_rand_normal();

        /* Normalize */
        double norm = 0.0;
        for (int j = 0; j < n_features; j++) norm += v[j] * v[j];
        norm = sqrt(norm);
        for (int j = 0; j < n_features; j++) v[j] /= norm;

        /* Power iteration */
        for (int iter = 0; iter < 200; iter++) {
            /* Av = cov * v */
            for (int a = 0; a < n_features; a++) {
                Av[a] = 0.0;
                for (int b = 0; b < n_features; b++)
                    Av[a] += cov[a * n_features + b] * v[b];
            }
            /* Normalize */
            norm = 0.0;
            for (int j = 0; j < n_features; j++) norm += Av[j] * Av[j];
            norm = sqrt(norm);
            if (norm < HALA_ML_EPSILON) break;
            for (int j = 0; j < n_features; j++) v[j] = Av[j] / norm;
        }

        /* Eigenvalue = v^T * cov * v */
        for (int a = 0; a < n_features; a++) {
            Av[a] = 0.0;
            for (int b = 0; b < n_features; b++)
                Av[a] += cov[a * n_features + b] * v[b];
        }
        pca->eigenvalues[comp] = hala_ml_dot(v, Av, n_features);

        /* Store component */
        memcpy(&pca->components[comp * n_features], v, n_features * sizeof(double));

        /* Deflate: cov -= eigenvalue * v * v^T */
        for (int a = 0; a < n_features; a++)
            for (int b = 0; b < n_features; b++)
                cov[a * n_features + b] -= pca->eigenvalues[comp] * v[a] * v[b];
    }

    free(Xc); free(cov); free(v); free(Av);
}

void hala_ml_pca_transform(const HalaMLPCA *pca, const double *X,
                            int n_samples, double *Xout) {
    int nf = pca->n_features, nc = pca->n_components;
    for (int i = 0; i < n_samples; i++) {
        for (int c = 0; c < nc; c++) {
            double val = 0.0;
            for (int j = 0; j < nf; j++)
                val += (X[i * nf + j] - pca->mean[j]) * pca->components[c * nf + j];
            Xout[i * nc + c] = val;
        }
    }
}

void hala_ml_pca_free(HalaMLPCA *pca) {
    free(pca->components); free(pca->mean); free(pca->eigenvalues);
    pca->components = NULL; pca->mean = NULL; pca->eigenvalues = NULL;
}

/* ========================================================================
 * DIMENSIONALITY REDUCTION: t-SNE (Barnes-Hut simplified)
 * ======================================================================== */

typedef struct {
    double *embedding;  /* n_samples x n_components */
    int     n_samples;
    int     n_components;
    double  perplexity;
    double  learning_rate;
    int     max_iter;
} HalaMLTSNE;

void hala_ml_tsne_init(HalaMLTSNE *tsne, int n_components, double perplexity,
                        double learning_rate, int max_iter) {
    memset(tsne, 0, sizeof(HalaMLTSNE));
    tsne->n_components = n_components > 0 ? n_components : 2;
    tsne->perplexity = perplexity > 0 ? perplexity : 30.0;
    tsne->learning_rate = learning_rate > 0 ? learning_rate : 200.0;
    tsne->max_iter = max_iter > 0 ? max_iter : 1000;
}

static void hala_ml_tsne_compute_pij(const double *X, int n, int nf,
                                      double perplexity, double *P) {
    double log_perp = log(perplexity);

    for (int i = 0; i < n; i++) {
        double beta = 1.0;
        double beta_min = -DBL_MAX, beta_max = DBL_MAX;

        /* Binary search for sigma that gives desired perplexity */
        for (int iter = 0; iter < 50; iter++) {
            double sum_p = 0.0;
            for (int j = 0; j < n; j++) {
                if (j == i) { P[i * n + j] = 0.0; continue; }
                double d2 = 0.0;
                for (int k = 0; k < nf; k++) {
                    double diff = X[i * nf + k] - X[j * nf + k];
                    d2 += diff * diff;
                }
                P[i * n + j] = exp(-beta * d2);
                sum_p += P[i * n + j];
            }
            if (sum_p < HALA_ML_EPSILON) sum_p = HALA_ML_EPSILON;
            for (int j = 0; j < n; j++) P[i * n + j] /= sum_p;

            /* Compute entropy */
            double H = 0.0;
            for (int j = 0; j < n; j++) {
                if (P[i * n + j] > HALA_ML_EPSILON)
                    H -= P[i * n + j] * log(P[i * n + j]);
            }

            double diff = H - log_perp;
            if (fabs(diff) < 1e-5) break;

            if (diff > 0) {
                beta_min = beta;
                beta = (beta_max == DBL_MAX) ? beta * 2.0 : (beta + beta_max) * 0.5;
            } else {
                beta_max = beta;
                beta = (beta_min == -DBL_MAX) ? beta * 0.5 : (beta + beta_min) * 0.5;
            }
        }
    }

    /* Symmetrize: P_ij = (P_i|j + P_j|i) / (2n) */
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            double sym = (P[i * n + j] + P[j * n + i]) / (2.0 * n);
            P[i * n + j] = sym;
            P[j * n + i] = sym;
        }
}

void hala_ml_tsne_fit(HalaMLTSNE *tsne, const double *X, int n_samples, int n_features) {
    int n = n_samples, nd = tsne->n_components;
    tsne->n_samples = n;
    tsne->embedding = (double *)malloc(n * nd * sizeof(double));

    /* Initialize embedding randomly */
    for (int i = 0; i < n * nd; i++)
        tsne->embedding[i] = hala_ml_rand_normal() * 0.01;

    /* Compute pairwise affinities P */
    double *P = (double *)calloc(n * n, sizeof(double));
    hala_ml_tsne_compute_pij(X, n, n_features, tsne->perplexity, P);

    /* Early exaggeration */
    for (int i = 0; i < n * n; i++) P[i] *= 4.0;

    double *grad = (double *)malloc(n * nd * sizeof(double));
    double *gains = (double *)malloc(n * nd * sizeof(double));
    double *y_prev = (double *)malloc(n * nd * sizeof(double));
    for (int i = 0; i < n * nd; i++) { gains[i] = 1.0; y_prev[i] = 0.0; }

    double momentum = 0.5;

    for (int iter = 0; iter < tsne->max_iter; iter++) {
        if (iter == 100) {
            /* Remove early exaggeration */
            for (int i = 0; i < n * n; i++) P[i] /= 4.0;
        }
        if (iter == 250) momentum = 0.8;

        /* Compute Q (Student-t distribution) */
        double *Q = (double *)calloc(n * n, sizeof(double));
        double Q_sum = 0.0;
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                double d2 = 0.0;
                for (int d = 0; d < nd; d++) {
                    double diff = tsne->embedding[i * nd + d] - tsne->embedding[j * nd + d];
                    d2 += diff * diff;
                }
                double q = 1.0 / (1.0 + d2);
                Q[i * n + j] = q;
                Q[j * n + i] = q;
                Q_sum += 2.0 * q;
            }
        if (Q_sum < HALA_ML_EPSILON) Q_sum = HALA_ML_EPSILON;
        for (int i = 0; i < n * n; i++) Q[i] /= Q_sum;

        /* Compute gradient */
        memset(grad, 0, n * nd * sizeof(double));
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                if (i == j) continue;
                double d2 = 0.0;
                for (int d = 0; d < nd; d++) {
                    double diff = tsne->embedding[i * nd + d] - tsne->embedding[j * nd + d];
                    d2 += diff * diff;
                }
                double mult = 4.0 * (P[i * n + j] - Q[i * n + j]) / (1.0 + d2);
                for (int d = 0; d < nd; d++)
                    grad[i * nd + d] += mult *
                        (tsne->embedding[i * nd + d] - tsne->embedding[j * nd + d]);
            }
        free(Q);

        /* Update with momentum and adaptive gains */
        for (int i = 0; i < n * nd; i++) {
            double g_sign = (grad[i] > 0) ? 1.0 : -1.0;
            double p_sign = (tsne->embedding[i] - y_prev[i] > 0) ? 1.0 : -1.0;
            gains[i] = (g_sign != p_sign) ? (gains[i] + 0.2) : (gains[i] * 0.8);
            if (gains[i] < 0.01) gains[i] = 0.01;

            double y_old = tsne->embedding[i];
            double update = momentum * (tsne->embedding[i] - y_prev[i])
                          - tsne->learning_rate * gains[i] * grad[i];
            y_prev[i] = y_old;
            tsne->embedding[i] += update;
        }

        /* Center embedding */
        for (int d = 0; d < nd; d++) {
            double mean = 0.0;
            for (int i = 0; i < n; i++) mean += tsne->embedding[i * nd + d];
            mean /= n;
            for (int i = 0; i < n; i++) tsne->embedding[i * nd + d] -= mean;
        }
    }

    free(P); free(grad); free(gains); free(y_prev);
}

void hala_ml_tsne_free(HalaMLTSNE *tsne) {
    free(tsne->embedding); tsne->embedding = NULL;
}

/* ========================================================================
 * EVALUATION METRICS
 * ======================================================================== */

/* Classification metrics */

double hala_ml_accuracy(const int *y_true, const int *y_pred, int n) {
    int correct = 0;
    for (int i = 0; i < n; i++)
        if (y_true[i] == y_pred[i]) correct++;
    return (double)correct / n;
}

void hala_ml_confusion_matrix(const int *y_true, const int *y_pred,
                               int n, int n_classes, int *cm) {
    memset(cm, 0, n_classes * n_classes * sizeof(int));
    for (int i = 0; i < n; i++) {
        int t = y_true[i], p = y_pred[i];
        if (t >= 0 && t < n_classes && p >= 0 && p < n_classes)
            cm[t * n_classes + p]++;
    }
}

double hala_ml_precision(const int *y_true, const int *y_pred, int n, int pos_class) {
    int tp = 0, fp = 0;
    for (int i = 0; i < n; i++) {
        if (y_pred[i] == pos_class) {
            if (y_true[i] == pos_class) tp++;
            else fp++;
        }
    }
    return (tp + fp > 0) ? (double)tp / (tp + fp) : 0.0;
}

double hala_ml_recall(const int *y_true, const int *y_pred, int n, int pos_class) {
    int tp = 0, fn = 0;
    for (int i = 0; i < n; i++) {
        if (y_true[i] == pos_class) {
            if (y_pred[i] == pos_class) tp++;
            else fn++;
        }
    }
    return (tp + fn > 0) ? (double)tp / (tp + fn) : 0.0;
}

double hala_ml_f1_score(const int *y_true, const int *y_pred, int n, int pos_class) {
    double p = hala_ml_precision(y_true, y_pred, n, pos_class);
    double r = hala_ml_recall(y_true, y_pred, n, pos_class);
    return (p + r > 0) ? 2.0 * p * r / (p + r) : 0.0;
}

/* Regression metrics */

double hala_ml_mse(const double *y_true, const double *y_pred, int n) {
    double sum = 0.0;
    for (int i = 0; i < n; i++) {
        double d = y_true[i] - y_pred[i];
        sum += d * d;
    }
    return sum / n;
}

double hala_ml_rmse(const double *y_true, const double *y_pred, int n) {
    return sqrt(hala_ml_mse(y_true, y_pred, n));
}

double hala_ml_mae(const double *y_true, const double *y_pred, int n) {
    double sum = 0.0;
    for (int i = 0; i < n; i++) sum += fabs(y_true[i] - y_pred[i]);
    return sum / n;
}

double hala_ml_r2_score(const double *y_true, const double *y_pred, int n) {
    double mean = 0.0;
    for (int i = 0; i < n; i++) mean += y_true[i];
    mean /= n;
    double ss_res = 0.0, ss_tot = 0.0;
    for (int i = 0; i < n; i++) {
        double d1 = y_true[i] - y_pred[i];
        double d2 = y_true[i] - mean;
        ss_res += d1 * d1;
        ss_tot += d2 * d2;
    }
    return (ss_tot > HALA_ML_EPSILON) ? 1.0 - ss_res / ss_tot : 0.0;
}

/* Clustering metrics */

double hala_ml_silhouette_score(const double *X, const int *labels,
                                 int n_samples, int n_features, int n_clusters) {
    if (n_clusters <= 1 || n_samples <= 1) return 0.0;
    double total = 0.0;
    for (int i = 0; i < n_samples; i++) {
        int ci = labels[i];
        /* a(i): mean intra-cluster distance */
        double a = 0.0;
        int a_count = 0;
        for (int j = 0; j < n_samples; j++) {
            if (j == i || labels[j] != ci) continue;
            a += hala_ml_euclidean_dist(&X[i * n_features], &X[j * n_features], n_features);
            a_count++;
        }
        a = (a_count > 0) ? a / a_count : 0.0;

        /* b(i): min mean distance to other clusters */
        double b = DBL_MAX;
        for (int c = 0; c < n_clusters; c++) {
            if (c == ci) continue;
            double d_sum = 0.0;
            int d_count = 0;
            for (int j = 0; j < n_samples; j++) {
                if (labels[j] != c) continue;
                d_sum += hala_ml_euclidean_dist(&X[i * n_features], &X[j * n_features], n_features);
                d_count++;
            }
            if (d_count > 0) {
                double mean_d = d_sum / d_count;
                if (mean_d < b) b = mean_d;
            }
        }
        if (b == DBL_MAX) b = 0.0;

        double s = (fmax(a, b) > HALA_ML_EPSILON) ? (b - a) / fmax(a, b) : 0.0;
        total += s;
    }
    return total / n_samples;
}

/* Cross-validation (k-fold) for classification accuracy using KNN */

double hala_ml_cross_validate_knn(const double *X, const int *y,
                                   int n_samples, int n_features,
                                   int k_neighbors, int n_folds) {
    int fold_size = n_samples / n_folds;
    double total_acc = 0.0;

    int *indices = (int *)malloc(n_samples * sizeof(int));
    for (int i = 0; i < n_samples; i++) indices[i] = i;
    hala_ml_shuffle_indices(indices, n_samples);

    double *X_train = (double *)malloc(n_samples * n_features * sizeof(double));
    int *y_train = (int *)malloc(n_samples * sizeof(int));
    double *X_test = (double *)malloc(fold_size * n_features * sizeof(double));
    int *y_test = (int *)malloc(fold_size * sizeof(int));
    int *y_pred = (int *)malloc(fold_size * sizeof(int));

    for (int fold = 0; fold < n_folds; fold++) {
        int test_start = fold * fold_size;
        int test_end = (fold == n_folds - 1) ? n_samples : test_start + fold_size;
        int n_test = test_end - test_start;
        int n_train = 0;

        for (int i = 0; i < n_samples; i++) {
            int idx = indices[i];
            if (i >= test_start && i < test_end) {
                int ti = i - test_start;
                memcpy(&X_test[ti * n_features], &X[idx * n_features],
                       n_features * sizeof(double));
                y_test[ti] = y[idx];
            } else {
                memcpy(&X_train[n_train * n_features], &X[idx * n_features],
                       n_features * sizeof(double));
                y_train[n_train] = y[idx];
                n_train++;
            }
        }

        HalaMLKNN knn;
        hala_ml_knn_init(&knn, k_neighbors, HALA_ML_DIST_EUCLIDEAN);
        hala_ml_knn_fit(&knn, X_train, y_train, n_train, n_features);
        hala_ml_knn_predict(&knn, X_test, n_test, y_pred);
        total_acc += hala_ml_accuracy(y_test, y_pred, n_test);
        hala_ml_knn_free(&knn);
    }

    free(indices); free(X_train); free(y_train);
    free(X_test); free(y_test); free(y_pred);
    return total_acc / n_folds;
}

/* ========================================================================
 * DEMO / TEST
 * ======================================================================== */

#ifdef HALA_ML_TEST

static void hala_ml_generate_classification_data(double *X, int *y, int n,
                                                   int n_features, int n_classes) {
    for (int i = 0; i < n; i++) {
        y[i] = i % n_classes;
        for (int j = 0; j < n_features; j++)
            X[i * n_features + j] = (double)y[i] * 2.0 + hala_ml_rand_normal() * 0.5;
    }
}

static void hala_ml_generate_regression_data(double *X, double *y, int n, int n_features) {
    for (int i = 0; i < n; i++) {
        double val = 0.0;
        for (int j = 0; j < n_features; j++) {
            X[i * n_features + j] = hala_ml_rand_normal();
            val += (j + 1.0) * X[i * n_features + j];
        }
        y[i] = val + hala_ml_rand_normal() * 0.1;
    }
}

int main(void) {
    printf("=== HaLa ML Library Test Suite ===\n\n");

    int n = 200, nf = 4, nc = 3;
    double *X = (double *)malloc(n * nf * sizeof(double));
    int *y = (int *)malloc(n * sizeof(int));
    int *y_pred = (int *)malloc(n * sizeof(int));

    hala_ml_generate_classification_data(X, y, n, nf, nc);

    /* Test KNN */
    printf("--- KNN Classifier ---\n");
    {
        HalaMLKNN knn;
        hala_ml_knn_init(&knn, 5, HALA_ML_DIST_EUCLIDEAN);
        hala_ml_knn_fit(&knn, X, y, n, nf);
        hala_ml_knn_predict(&knn, X, n, y_pred);
        printf("  Accuracy: %.4f\n", hala_ml_accuracy(y, y_pred, n));
        hala_ml_knn_free(&knn);
    }

    /* Test Naive Bayes */
    printf("--- Naive Bayes ---\n");
    {
        HalaMLNaiveBayes nb;
        hala_ml_naive_bayes_fit(&nb, X, y, n, nf);
        hala_ml_naive_bayes_predict(&nb, X, n, y_pred);
        printf("  Accuracy: %.4f\n", hala_ml_accuracy(y, y_pred, n));
        hala_ml_naive_bayes_free(&nb);
    }

    /* Test Decision Tree */
    printf("--- Decision Tree ---\n");
    {
        HalaMLDecisionTree tree;
        hala_ml_decision_tree_init(&tree, 10, 2, HALA_ML_TREE_GINI);
        hala_ml_decision_tree_fit(&tree, X, y, n, nf);
        hala_ml_decision_tree_predict(&tree, X, n, y_pred);
        printf("  Accuracy: %.4f\n", hala_ml_accuracy(y, y_pred, n));
    }

    /* Test Random Forest */
    printf("--- Random Forest ---\n");
    {
        HalaMLRandomForest rf;
        hala_ml_random_forest_init(&rf, 10, 8, 2);
        hala_ml_random_forest_fit(&rf, X, y, n, nf);
        hala_ml_random_forest_predict(&rf, X, n, y_pred);
        printf("  Accuracy: %.4f\n", hala_ml_accuracy(y, y_pred, n));
    }

    /* Test Logistic Regression (binary) */
    printf("--- Logistic Regression (binary) ---\n");
    {
        int *y_bin = (int *)malloc(n * sizeof(int));
        for (int i = 0; i < n; i++) y_bin[i] = (y[i] > 0) ? 1 : 0;
        HalaMLLogisticRegression lr;
        hala_ml_logistic_regression_init(&lr, 0.1, 500, 0.01);
        hala_ml_logistic_regression_fit(&lr, X, y_bin, n, nf);
        hala_ml_logistic_regression_predict(&lr, X, n, y_pred);
        printf("  Accuracy: %.4f\n", hala_ml_accuracy(y_bin, y_pred, n));
        printf("  Precision: %.4f\n", hala_ml_precision(y_bin, y_pred, n, 1));
        printf("  Recall: %.4f\n", hala_ml_recall(y_bin, y_pred, n, 1));
        printf("  F1: %.4f\n", hala_ml_f1_score(y_bin, y_pred, n, 1));
        hala_ml_logistic_regression_free(&lr);
        free(y_bin);
    }

    /* Test SVM (binary) */
    printf("--- SVM (binary) ---\n");
    {
        int *y_bin = (int *)malloc(n * sizeof(int));
        for (int i = 0; i < n; i++) y_bin[i] = (y[i] > 0) ? 1 : 0;
        HalaMLSVM svm;
        hala_ml_svm_init(&svm, 1.0, 1e-3, 200);
        hala_ml_svm_fit(&svm, X, y_bin, n, nf);
        hala_ml_svm_predict(&svm, X, n, y_pred);
        printf("  Accuracy: %.4f\n", hala_ml_accuracy(y_bin, y_pred, n));
        hala_ml_svm_free(&svm);
        free(y_bin);
    }

    /* Test Regression */
    printf("\n--- Linear Regression ---\n");
    {
        double *Xr = (double *)malloc(n * nf * sizeof(double));
        double *yr = (double *)malloc(n * sizeof(double));
        double *yr_pred = (double *)malloc(n * sizeof(double));
        hala_ml_generate_regression_data(Xr, yr, n, nf);

        HalaMLLinearRegression reg;
        hala_ml_linear_regression_fit(&reg, Xr, yr, n, nf);
        hala_ml_linear_regression_predict(&reg, Xr, n, yr_pred);
        printf("  R2: %.4f\n", hala_ml_r2_score(yr, yr_pred, n));
        printf("  RMSE: %.4f\n", hala_ml_rmse(yr, yr_pred, n));
        hala_ml_linear_regression_free(&reg);

        printf("--- Ridge Regression ---\n");
        HalaMLRidgeRegression ridge;
        hala_ml_ridge_regression_fit(&ridge, Xr, yr, n, nf, 1.0);
        hala_ml_ridge_regression_predict(&ridge, Xr, n, yr_pred);
        printf("  R2: %.4f\n", hala_ml_r2_score(yr, yr_pred, n));
        hala_ml_ridge_regression_free(&ridge);

        printf("--- LASSO Regression ---\n");
        HalaMLLassoRegression lasso;
        hala_ml_lasso_regression_fit(&lasso, Xr, yr, n, nf, 0.01, 500);
        hala_ml_lasso_regression_predict(&lasso, Xr, n, yr_pred);
        printf("  R2: %.4f\n", hala_ml_r2_score(yr, yr_pred, n));
        hala_ml_lasso_regression_free(&lasso);

        printf("--- Polynomial Regression (degree=2) ---\n");
        HalaMLPolynomialRegression poly;
        hala_ml_polynomial_regression_fit(&poly, Xr, yr, n, nf, 2);
        hala_ml_polynomial_regression_predict(&poly, Xr, n, yr_pred);
        printf("  R2: %.4f\n", hala_ml_r2_score(yr, yr_pred, n));
        hala_ml_polynomial_regression_free(&poly);

        printf("--- KNN Regression ---\n");
        HalaMLKNNRegression knnr;
        hala_ml_knn_regression_init(&knnr, 5);
        hala_ml_knn_regression_fit(&knnr, Xr, yr, n, nf);
        hala_ml_knn_regression_predict(&knnr, Xr, n, yr_pred);
        printf("  R2: %.4f\n", hala_ml_r2_score(yr, yr_pred, n));
        hala_ml_knn_regression_free(&knnr);

        free(Xr); free(yr); free(yr_pred);
    }

    /* Test Clustering */
    printf("\n--- K-Means ---\n");
    {
        HalaMLKMeans km;
        hala_ml_kmeans_init(&km, nc, 100);
        hala_ml_kmeans_fit(&km, X, n, nf);
        printf("  Inertia: %.4f\n", hala_ml_kmeans_inertia(&km, X));
        printf("  Silhouette: %.4f\n",
               hala_ml_silhouette_score(X, km.labels, n, nf, nc));
        hala_ml_kmeans_free(&km);
    }

    printf("--- DBSCAN ---\n");
    {
        HalaMLDBSCAN db;
        hala_ml_dbscan_init(&db, 1.5, 5);
        hala_ml_dbscan_fit(&db, X, n, nf);
        printf("  Clusters found: %d\n", db.n_clusters);
        hala_ml_dbscan_free(&db);
    }

    printf("--- Hierarchical Clustering ---\n");
    {
        HalaMLHierarchical hc;
        hala_ml_hierarchical_fit(&hc, X, n, nf, nc, HALA_ML_LINKAGE_AVERAGE);
        printf("  Silhouette: %.4f\n",
               hala_ml_silhouette_score(X, hc.labels, n, nf, nc));
        hala_ml_hierarchical_free(&hc);
    }

    printf("--- GMM ---\n");
    {
        HalaMLGMM gmm;
        hala_ml_gmm_init(&gmm, nc, 50);
        hala_ml_gmm_fit(&gmm, X, n, nf);
        printf("  Silhouette: %.4f\n",
               hala_ml_silhouette_score(X, gmm.labels, n, nf, nc));
        hala_ml_gmm_free(&gmm);
    }

    /* Test PCA */
    printf("\n--- PCA ---\n");
    {
        HalaMLPCA pca;
        hala_ml_pca_fit(&pca, X, n, nf, 2);
        double *Xpca = (double *)malloc(n * 2 * sizeof(double));
        hala_ml_pca_transform(&pca, X, n, Xpca);
        printf("  Eigenvalue 1: %.4f\n", pca.eigenvalues[0]);
        printf("  Eigenvalue 2: %.4f\n", pca.eigenvalues[1]);
        printf("  Variance ratio: %.4f\n",
               pca.eigenvalues[0] / (pca.eigenvalues[0] + pca.eigenvalues[1]));
        free(Xpca);
        hala_ml_pca_free(&pca);
    }

    /* Test Preprocessing */
    printf("\n--- Standard Scaler ---\n");
    {
        HalaMLStandardScaler sc;
        double *Xs = (double *)malloc(n * nf * sizeof(double));
        hala_ml_standard_scaler_fit(&sc, X, n, nf);
        hala_ml_standard_scaler_transform(&sc, X, n, Xs);
        /* Verify mean ~0, std ~1 */
        double m = 0.0, s = 0.0;
        for (int i = 0; i < n; i++) m += Xs[i * nf];
        m /= n;
        for (int i = 0; i < n; i++) s += (Xs[i * nf] - m) * (Xs[i * nf] - m);
        s = sqrt(s / n);
        printf("  Feature 0 mean: %.6f (expect ~0)\n", m);
        printf("  Feature 0 std:  %.6f (expect ~1)\n", s);
        free(Xs);
        hala_ml_standard_scaler_free(&sc);
    }

    /* Test Cross-Validation */
    printf("\n--- 5-Fold Cross-Validation (KNN) ---\n");
    {
        double cv_acc = hala_ml_cross_validate_knn(X, y, n, nf, 5, 5);
        printf("  Mean CV Accuracy: %.4f\n", cv_acc);
    }

    free(X); free(y); free(y_pred);

    printf("\n=== All tests completed ===\n");
    return 0;
}

#endif /* HALA_ML_TEST */

/* ========================================================================
 * PUBLIC WRAPPER FUNCTIONS
 *
 * Thin wrappers that adapt the simplified header signatures to the
 * internal struct-based implementations above.  Only appended code --
 * nothing above this line was modified.
 * ======================================================================== */

#include <stdint.h>  /* uint8_t for hala_ml_logistic_regression */

/* ---- Linear Regression ------------------------------------------------ */
void hala_ml_linear_regression(const double *X, const double *y,
                               double *beta, int n, int p) {
    HalaMLLinearRegression reg;
    memset(&reg, 0, sizeof(reg));
    hala_ml_linear_regression_fit(&reg, X, y, n, p);
    /* Internal layout: weights[0..p-1] = feature coefficients,
       weights[p] = intercept.  Copy all p+1 values into beta. */
    if (reg.weights) {
        memcpy(beta, reg.weights, (p + 1) * sizeof(double));
        hala_ml_linear_regression_free(&reg);
    }
}

/* ---- Logistic Regression ---------------------------------------------- */
void hala_ml_logistic_regression(const double *X, const uint8_t *y,
                                 double *w, int n, int p,
                                 double lr, int iters) {
    /* Convert uint8_t labels to int labels expected by the internal API */
    int *y_int = (int *)malloc(n * sizeof(int));
    if (!y_int) return;
    for (int i = 0; i < n; i++) y_int[i] = (int)y[i];

    HalaMLLogisticRegression model;
    hala_ml_logistic_regression_init(&model, lr, iters, 0.0);
    hala_ml_logistic_regression_fit(&model, X, y_int, n, p);

    /* Pack weights[0..p-1] then bias into w[p] */
    if (model.weights) {
        memcpy(w, model.weights, p * sizeof(double));
        w[p] = model.bias;
        hala_ml_logistic_regression_free(&model);
    }
    free(y_int);
}

/* ---- KNN Classify ----------------------------------------------------- */
void hala_ml_knn_classify(const double *X_train, const int *y_train,
                          int n_train, const double *x_query,
                          int *label, int k, int dim) {
    HalaMLKNN knn;
    hala_ml_knn_init(&knn, k, HALA_ML_DIST_EUCLIDEAN);
    hala_ml_knn_fit(&knn, X_train, y_train, n_train, dim);
    *label = hala_ml_knn_predict_one(&knn, x_query);
    hala_ml_knn_free(&knn);
}

/* ---- K-Means ---------------------------------------------------------- */
void hala_ml_kmeans(const double *X, int n, int dim, int k,
                    int *labels, double *centroids, int max_iter) {
    HalaMLKMeans km;
    hala_ml_kmeans_init(&km, k, max_iter);
    hala_ml_kmeans_fit(&km, X, n, dim);

    /* Copy results out */
    if (km.labels)
        memcpy(labels, km.labels, n * sizeof(int));
    if (km.centroids)
        memcpy(centroids, km.centroids, k * dim * sizeof(double));

    hala_ml_kmeans_free(&km);
}

/* ---- PCA -------------------------------------------------------------- */
void hala_ml_pca(const double *X, double *components, double *explained,
                 int n, int dim, int n_components) {
    HalaMLPCA pca;
    memset(&pca, 0, sizeof(pca));
    hala_ml_pca_fit(&pca, X, n, dim, n_components);

    /* components: n_components x dim row-major */
    if (pca.components)
        memcpy(components, pca.components,
               n_components * dim * sizeof(double));
    /* explained: eigenvalues for each component */
    if (pca.eigenvalues)
        memcpy(explained, pca.eigenvalues, n_components * sizeof(double));

    hala_ml_pca_free(&pca);
}

/* ---- DBSCAN ----------------------------------------------------------- */
void hala_ml_dbscan(const double *X, int n, int dim,
                    double eps, int min_pts, int *labels) {
    HalaMLDBSCAN db;
    hala_ml_dbscan_init(&db, eps, min_pts);
    hala_ml_dbscan_fit(&db, X, n, dim);

    if (db.labels)
        memcpy(labels, db.labels, n * sizeof(int));

    hala_ml_dbscan_free(&db);
}

/* ---- Smoke Tests ------------------------------------------------------ */
void hala_ml_run_tests(void) {
    printf("=== hala_ml_run_tests: smoke tests ===\n");

    /* Small synthetic dataset: 20 points, 2 features, 2 classes */
    const int N = 20, D = 2, K = 2;
    double X[40];   /* N * D */
    int    yi[20];  /* integer labels */
    uint8_t yu[20]; /* uint8 labels */
    double yr[20];  /* regression targets */

    hala_ml_rng_state = 42; /* deterministic */
    for (int i = 0; i < N; i++) {
        int cls = i % K;
        yi[i] = cls;
        yu[i] = (uint8_t)cls;
        for (int j = 0; j < D; j++)
            X[i * D + j] = (double)cls * 3.0 + hala_ml_rand_normal() * 0.3;
        yr[i] = X[i * D] * 2.0 + X[i * D + 1] * (-1.0) + 0.5;
    }

    /* 1. Linear regression */
    {
        double beta[3]; /* p+1 = D+1 */
        hala_ml_linear_regression(X, yr, beta, N, D);
        printf("  linear_regression  beta[0]=%.4f beta[1]=%.4f bias=%.4f\n",
               beta[0], beta[1], beta[2]);
    }

    /* 2. Logistic regression */
    {
        double w[3]; /* p+1 = D+1 */
        hala_ml_logistic_regression(X, yu, w, N, D, 0.1, 200);
        printf("  logistic_regression w[0]=%.4f w[1]=%.4f bias=%.4f\n",
               w[0], w[1], w[2]);
    }

    /* 3. KNN classify */
    {
        int label = -1;
        double query[2] = {0.0, 0.0};
        hala_ml_knn_classify(X, yi, N, query, &label, 3, D);
        printf("  knn_classify       label=%d (query near class 0)\n", label);
    }

    /* 4. K-Means */
    {
        int labels[20];
        double centroids[4]; /* K * D */
        hala_ml_kmeans(X, N, D, K, labels, centroids, 50);
        printf("  kmeans             c0=(%.2f,%.2f) c1=(%.2f,%.2f)\n",
               centroids[0], centroids[1], centroids[2], centroids[3]);
    }

    /* 5. PCA */
    {
        double comp[4]; /* n_components(2) x dim(2) */
        double expl[2];
        hala_ml_pca(X, comp, expl, N, D, 2);
        printf("  pca                ev0=%.4f ev1=%.4f\n", expl[0], expl[1]);
    }

    /* 6. DBSCAN */
    {
        int labels[20];
        hala_ml_dbscan(X, N, D, 1.5, 3, labels);
        int nc = 0;
        for (int i = 0; i < N; i++)
            if (labels[i] + 1 > nc) nc = labels[i] + 1;
        printf("  dbscan             clusters=%d\n", nc);
    }

    printf("=== hala_ml_run_tests: done ===\n");
}
