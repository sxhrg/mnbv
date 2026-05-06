/**
 * hala_ml_advanced.h - Advanced Machine Learning Algorithms for HaLa
 *
 * Topic 05: Linear Model Extensions (Lasso, Elastic Net, Polynomial Regression)
 * Topic 06: Kernel Methods (SVM, Kernel PCA)
 * Topic 07: Unsupervised Learning (KMeans, DBSCAN, GMM, PCA, Agglomerative)
 *
 * All algorithms are pure C11, no external dependencies.
 * Built on top of csrc/core/ hala_array_t infrastructure.
 */
#ifndef HALA_ML_ADVANCED_H
#define HALA_ML_ADVANCED_H

#include "../include/hala_array.h"
#include "../include/hala_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Topic 05: Linear Model Extensions                                  */
/* ================================================================== */

/* ── 1. Lasso Regression (L1 regularization) ─────────────────────── */

typedef struct {
    hala_array_t* weights;   /* [n_features] */
    double        bias;
    double        alpha;
    int32_t       n_iter;
} hala_lasso_t;

/** Fit via coordinate descent */
HALA_EXPORT hala_lasso_t* hala_lasso_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    const hala_array_t* y,   /* [n_samples] */
    double alpha, int32_t max_iter, double tol
);

HALA_EXPORT hala_array_t* hala_lasso_predict(
    const hala_lasso_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_lasso_destroy(hala_lasso_t* model);

/* ── 2. Elastic Net (L1 + L2 regularization) ─────────────────────── */

typedef struct {
    hala_array_t* weights;   /* [n_features] */
    double        bias;
    double        alpha;
    double        l1_ratio;  /* 0=pure L2, 1=pure L1 */
} hala_elastic_net_t;

HALA_EXPORT hala_elastic_net_t* hala_elastic_net_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    const hala_array_t* y,   /* [n_samples] */
    double alpha, double l1_ratio,
    int32_t max_iter, double tol
);

HALA_EXPORT hala_array_t* hala_elastic_net_predict(
    const hala_elastic_net_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_elastic_net_destroy(hala_elastic_net_t* model);

/* ── 3. Polynomial Regression ────────────────────────────────────── */

typedef struct {
    hala_array_t* weights;           /* [n_poly_features] */
    double        bias;
    int32_t       degree;
    int32_t       n_original_features;
    int32_t       n_poly_features;
} hala_poly_reg_t;

/** Generate polynomial feature matrix */
HALA_EXPORT hala_array_t* hala_poly_features(
    const hala_array_t* X,   /* [n_samples, n_features] */
    int32_t degree
);

/** Fit polynomial regression (auto-generates features) */
HALA_EXPORT hala_poly_reg_t* hala_poly_reg_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    const hala_array_t* y,   /* [n_samples] */
    int32_t degree
);

HALA_EXPORT hala_array_t* hala_poly_reg_predict(
    const hala_poly_reg_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_poly_reg_destroy(hala_poly_reg_t* model);

/* ================================================================== */
/*  Topic 06: Kernel Methods                                           */
/* ================================================================== */

/* ── Kernel types ────────────────────────────────────────────────── */

typedef enum {
    HALA_KERNEL_LINEAR = 0,
    HALA_KERNEL_RBF    = 1,
    HALA_KERNEL_POLY   = 2,
} hala_kernel_type_t;

typedef struct {
    hala_kernel_type_t kernel;
    double gamma;       /* RBF: exp(-gamma * ||x-y||^2) */
    double coef0;       /* Poly: (gamma*<x,y> + coef0)^degree */
    int32_t degree;     /* Poly kernel degree */
} hala_kernel_params_t;

/* ── 4. SVM (Support Vector Machine) ─────────────────────────────── */

typedef struct {
    hala_array_t*       support_vectors;  /* [n_sv, n_features] */
    double*             alpha;            /* [n_sv] Lagrange multipliers */
    int64_t*            sv_labels;        /* [n_sv] support vector labels */
    double              bias;
    int32_t             n_sv;
    int32_t             n_features;
    double              C;                /* regularization parameter */
    hala_kernel_params_t kernel;
} hala_svm_t;

/** Fit via Simplified SMO algorithm */
HALA_EXPORT hala_svm_t* hala_svm_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    const int64_t* y,        /* [n_samples] labels in {-1, +1} */
    double C, hala_kernel_params_t kernel,
    int32_t max_iter, double tol
);

/** Return predicted labels {-1, +1} as [n_samples] F64 array */
HALA_EXPORT hala_array_t* hala_svm_predict(
    const hala_svm_t* model, const hala_array_t* X
);

/** Return raw decision values f(x) as [n_samples] F64 array */
HALA_EXPORT hala_array_t* hala_svm_decision_function(
    const hala_svm_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_svm_destroy(hala_svm_t* model);

/* ── 5. Kernel PCA ───────────────────────────────────────────────── */

typedef struct {
    hala_array_t*       X_fit;           /* training data [n_samples, n_features] */
    hala_array_t*       alphas;          /* eigenvectors [n_components, n_samples] */
    double*             lambdas;         /* eigenvalues [n_components] */
    int32_t             n_components;
    hala_kernel_params_t kernel;
} hala_kernel_pca_t;

HALA_EXPORT hala_kernel_pca_t* hala_kernel_pca_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    int32_t n_components,
    hala_kernel_params_t kernel
);

/** Transform new data into kernel PCA space [n_samples, n_components] */
HALA_EXPORT hala_array_t* hala_kernel_pca_transform(
    const hala_kernel_pca_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_kernel_pca_destroy(hala_kernel_pca_t* model);

/* ================================================================== */
/*  Topic 07: Unsupervised Learning                                    */
/* ================================================================== */

/* ── 6. KMeans ───────────────────────────────────────────────────── */

typedef struct {
    hala_array_t* centroids;   /* [k, n_features] */
    int32_t       k;
    int32_t       n_features;
    int32_t       n_iter;
    double        inertia;     /* total within-cluster sum of squares */
} hala_kmeans_t;

/** KMeans++ initialization + Lloyd iteration */
HALA_EXPORT hala_kmeans_t* hala_kmeans_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    int32_t k, int32_t max_iter, double tol, uint64_t seed
);

/** Return cluster labels [n_samples] as I64 array */
HALA_EXPORT hala_array_t* hala_kmeans_predict(
    const hala_kmeans_t* model, const hala_array_t* X
);

/** Return distances to each centroid [n_samples, k] */
HALA_EXPORT hala_array_t* hala_kmeans_transform(
    const hala_kmeans_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_kmeans_destroy(hala_kmeans_t* model);

/* ── 7. DBSCAN ───────────────────────────────────────────────────── */

typedef struct {
    int64_t* labels;       /* [n_samples] cluster labels, -1 = noise */
    int32_t  n_clusters;
    int32_t  n_noise;
    int32_t  n_samples;
} hala_dbscan_result_t;

HALA_EXPORT hala_dbscan_result_t* hala_dbscan_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    double eps, int32_t min_pts
);

HALA_EXPORT void hala_dbscan_destroy(hala_dbscan_result_t* result);

/* ── 8. Gaussian Mixture Model (GMM) ─────────────────────────────── */

typedef struct {
    hala_array_t* means;         /* [k, n_features] */
    hala_array_t* covariances;   /* [k, n_features, n_features] (full) or [k, n_features] (diag) */
    double*       weights;       /* [k] mixture weights */
    int32_t       k;
    int32_t       n_features;
    int32_t       n_iter;
    double        log_likelihood;
    bool          diagonal;      /* use diagonal covariance? */
} hala_gmm_t;

/** Fit via EM algorithm */
HALA_EXPORT hala_gmm_t* hala_gmm_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    int32_t k, int32_t max_iter, double tol,
    bool diagonal, uint64_t seed
);

/** Return most likely cluster labels [n_samples] as I64 array */
HALA_EXPORT hala_array_t* hala_gmm_predict(
    const hala_gmm_t* model, const hala_array_t* X
);

/** Return posterior probabilities [n_samples, k] */
HALA_EXPORT hala_array_t* hala_gmm_predict_proba(
    const hala_gmm_t* model, const hala_array_t* X
);

/** Return average log-likelihood */
HALA_EXPORT double hala_gmm_score(
    const hala_gmm_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_gmm_destroy(hala_gmm_t* model);

/* ── 9. PCA (Principal Component Analysis) ───────────────────────── */

typedef struct {
    hala_array_t* components;        /* [n_components, n_features] */
    double*       explained_variance; /* [n_components] */
    double*       explained_ratio;    /* [n_components] */
    hala_array_t* mean;              /* [n_features] */
    int32_t       n_components;
    int32_t       n_features;
    double        total_variance;
} hala_pca_t;

/** Fit PCA via covariance + power iteration */
HALA_EXPORT hala_pca_t* hala_pca_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    int32_t n_components
);

/** Project data into PCA space [n_samples, n_components] */
HALA_EXPORT hala_array_t* hala_pca_transform(
    const hala_pca_t* model, const hala_array_t* X
);

/** Reconstruct from PCA space [n_samples, n_features] */
HALA_EXPORT hala_array_t* hala_pca_inverse_transform(
    const hala_pca_t* model, const hala_array_t* Z
);

HALA_EXPORT void hala_pca_destroy(hala_pca_t* model);

/* ── 10. Agglomerative Clustering ────────────────────────────────── */

typedef enum {
    HALA_LINKAGE_SINGLE   = 0,  /* minimum distance */
    HALA_LINKAGE_COMPLETE = 1,  /* maximum distance */
    HALA_LINKAGE_AVERAGE  = 2,  /* average distance */
    HALA_LINKAGE_WARD     = 3,  /* Ward variance minimization */
} hala_linkage_t;

typedef struct {
    int64_t* labels;         /* [n_samples] cluster labels */
    int32_t  n_clusters;
    /* Merge history (dendrogram) */
    int32_t* merge_a;        /* [n_samples - 1] */
    int32_t* merge_b;        /* [n_samples - 1] */
    double*  merge_dist;     /* [n_samples - 1] */
    int32_t  n_samples;
} hala_agglo_result_t;

HALA_EXPORT hala_agglo_result_t* hala_agglo_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    int32_t n_clusters,
    hala_linkage_t linkage
);

HALA_EXPORT void hala_agglo_destroy(hala_agglo_result_t* result);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ML_ADVANCED_H */
