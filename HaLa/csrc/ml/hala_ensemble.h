/**
 * hala_ensemble.h - Ensemble Learning Algorithms for HaLa
 *
 * Topic 04: Random Forest, Gradient Boosting (GBDT), XGBoost (simplified).
 *
 * Frozen Objects:
 *   1. TreeStructure        - reuses hala_decision_tree_t from hala_ml.h
 *   2. SplitRuleArchive     - XGBoost g/h-based split rules
 *   3. EnsembleStateSnapshot - training loss history
 *   4. FeatureContributionReport - importance + ranking
 *
 * All algorithms are pure C11, no external dependencies.
 * Built on top of csrc/ml/hala_ml.h decision tree infrastructure.
 */
#ifndef HALA_ENSEMBLE_H
#define HALA_ENSEMBLE_H

#include "hala_ml.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Frozen Object 1: TreeStructure (reuses hala_decision_tree_t)       */
/*  Frozen Object 2: SplitRuleArchive (XGBoost g/h split nodes)       */
/* ================================================================== */

/**
 * XGBoost tree node: splits based on gradient/hessian statistics.
 * This is separate from CART because the split criterion uses
 * second-order Taylor expansion rather than impurity measures.
 */
typedef struct {
    int32_t  feature_idx;    /* split feature (-1 for leaf) */
    double   threshold;      /* split threshold */
    int32_t  left_child;     /* left child node index */
    int32_t  right_child;    /* right child node index */
    double   value;          /* leaf weight: w = -G/(H+lambda) */
    double   gain;           /* split gain */
    double   sum_grad;       /* sum of gradients at this node */
    double   sum_hess;       /* sum of hessians at this node */
    int32_t  n_samples;      /* samples reaching this node */
} hala_xgb_node_t;

typedef struct {
    hala_xgb_node_t* nodes;
    int32_t          num_nodes;
    int32_t          capacity;
} hala_xgb_tree_t;

/* ================================================================== */
/*  1. Random Forest                                                    */
/* ================================================================== */

typedef struct {
    hala_decision_tree_t** trees;   /* array of CART trees */
    int32_t  n_trees;
    int32_t  max_features;          /* features per split (sqrt for clf, n/3 for reg) */
    int32_t  n_features;
    int32_t  n_classes;             /* 0 for regression */
    hala_tree_type_t type;
    uint64_t seed;
    /* hyperparams stored for reference */
    int32_t  max_depth;
    int32_t  min_samples_split;
    int32_t  min_samples_leaf;
} hala_random_forest_t;

HALA_EXPORT hala_random_forest_t* hala_rf_create(
    hala_tree_type_t type,
    int32_t n_trees,
    int32_t max_depth,
    int32_t min_samples_split,
    int32_t min_samples_leaf,
    int32_t max_features,           /* -1 = auto */
    uint64_t seed
);

HALA_EXPORT void hala_rf_fit(
    hala_random_forest_t* rf,
    const hala_array_t* X,          /* [n_samples, n_features] */
    const hala_array_t* y,          /* [n_samples] */
    int32_t n_classes               /* 0 for regression */
);

HALA_EXPORT hala_array_t* hala_rf_predict(
    const hala_random_forest_t* rf, const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_rf_predict_proba(
    const hala_random_forest_t* rf, const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_rf_feature_importance(
    const hala_random_forest_t* rf
);

HALA_EXPORT double hala_rf_oob_score(
    const hala_random_forest_t* rf,
    const hala_array_t* X, const hala_array_t* y
);

HALA_EXPORT void hala_rf_destroy(hala_random_forest_t* rf);

/* ================================================================== */
/*  2. Gradient Boosting Decision Tree (GBDT)                          */
/* ================================================================== */

typedef struct {
    hala_decision_tree_t** trees;   /* weak learner array */
    double*  tree_weights;          /* learning_rate for each tree */
    int32_t  n_trees;
    int32_t  n_classes;
    double   learning_rate;
    double   initial_prediction;    /* regression: mean, binary: log-odds */
    double*  initial_predictions;   /* multiclass: per-class initial values */
    hala_tree_type_t type;
    int32_t  trees_per_class;       /* multiclass: n_trees per class */
    int32_t  n_features;
    double   subsample;
    /* hyperparams */
    int32_t  max_depth;
    int32_t  min_samples_split;
    int32_t  min_samples_leaf;
    /* training loss history */
    double*  loss_history;
    int32_t  loss_history_len;
} hala_gbdt_t;

HALA_EXPORT hala_gbdt_t* hala_gbdt_create(
    hala_tree_type_t type,
    int32_t n_trees,
    int32_t max_depth,
    double learning_rate,
    int32_t min_samples_split,
    int32_t min_samples_leaf,
    double subsample               /* row sampling ratio (0,1], 1.0 = no sampling */
);

HALA_EXPORT void hala_gbdt_fit(
    hala_gbdt_t* gbdt,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes
);

HALA_EXPORT hala_array_t* hala_gbdt_predict(
    const hala_gbdt_t* gbdt, const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_gbdt_predict_proba(
    const hala_gbdt_t* gbdt, const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_gbdt_feature_importance(
    const hala_gbdt_t* gbdt
);

HALA_EXPORT void hala_gbdt_destroy(hala_gbdt_t* gbdt);

/* ================================================================== */
/*  3. XGBoost (simplified, self-implemented)                          */
/* ================================================================== */

typedef struct {
    hala_xgb_tree_t* trees;         /* g/h-based trees */
    int32_t  n_trees;
    int32_t  n_classes;
    double   learning_rate;
    double   reg_lambda;            /* L2 regularization */
    double   reg_alpha;             /* L1 regularization */
    double   gamma;                 /* minimum split gain */
    int32_t  max_depth;
    double   initial_prediction;
    double*  initial_predictions;   /* multiclass */
    hala_tree_type_t type;
    double   subsample;
    double   colsample_bytree;
    int32_t  min_child_weight;
    int32_t  n_features;
    /* training loss history */
    double*  loss_history;
    int32_t  loss_history_len;
} hala_xgboost_t;

HALA_EXPORT hala_xgboost_t* hala_xgb_create(
    hala_tree_type_t type,
    int32_t n_trees,
    int32_t max_depth,
    double learning_rate,
    double reg_lambda,
    double reg_alpha,
    double gamma,
    double subsample,
    double colsample_bytree,
    int32_t min_child_weight
);

HALA_EXPORT void hala_xgb_fit(
    hala_xgboost_t* xgb,
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes
);

HALA_EXPORT hala_array_t* hala_xgb_predict(
    const hala_xgboost_t* xgb, const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_xgb_predict_proba(
    const hala_xgboost_t* xgb, const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_xgb_feature_importance(
    const hala_xgboost_t* xgb
);

HALA_EXPORT void hala_xgb_destroy(hala_xgboost_t* xgb);

/* ================================================================== */
/*  Frozen Object 3: Ensemble State Snapshot                           */
/* ================================================================== */

typedef struct {
    int32_t  n_trees_fitted;
    double*  train_loss_history;    /* per-round training loss */
    int32_t  loss_history_len;
    double   best_loss;
    int32_t  best_iteration;
} hala_ensemble_snapshot_t;

/**
 * Create a snapshot from any ensemble model.
 * model_type: "rf", "gbdt", or "xgb"
 */
HALA_EXPORT hala_ensemble_snapshot_t* hala_ensemble_snapshot(
    const void* model, const char* model_type
);

HALA_EXPORT void hala_ensemble_snapshot_destroy(hala_ensemble_snapshot_t* snap);

/* ================================================================== */
/*  Frozen Object 4: Feature Contribution Report                       */
/* ================================================================== */

typedef struct {
    double*  importances;           /* [n_features] */
    int32_t  n_features;
    int32_t* feature_ranks;         /* [n_features] rank (0 = most important) */
    double*  cumulative_importance; /* [n_features] sorted cumulative sum */
} hala_feature_report_t;

HALA_EXPORT hala_feature_report_t* hala_feature_report_create(
    const double* importances, int32_t n_features
);

HALA_EXPORT void hala_feature_report_print(const hala_feature_report_t* report);
HALA_EXPORT void hala_feature_report_destroy(hala_feature_report_t* report);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ENSEMBLE_H */
