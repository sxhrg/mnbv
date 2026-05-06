/**
 * hala_ml.h - Basic Machine Learning Algorithms for HaLa
 *
 * Topic 03: Linear Regression, Ridge, Logistic Regression,
 *           KNN, Naive Bayes, Decision Tree (CART), Metrics.
 *
 * All algorithms are pure C11, no external dependencies.
 * Built on top of csrc/core/ hala_array_t infrastructure.
 */
#pragma once
#ifndef HALA_ML_H
#define HALA_ML_H

#include "../include/hala_array.h"
#include "../include/hala_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Frozen Object 1: Model Objects                                     */
/* ================================================================== */

/* ── 1. Linear Regression ─────────────────────────────────────────── */

typedef struct {
    hala_array_t* weights;   /* [n_features] */
    double        bias;
    double        r_squared;
    double        mse;
} hala_linear_reg_t;

/** Fit via normal equation: w = (X^T X)^{-1} X^T y */
HALA_EXPORT hala_linear_reg_t* hala_linear_reg_fit(
    const hala_array_t* X,   /* [n_samples, n_features] */
    const hala_array_t* y    /* [n_samples] */
);

/** Fit via gradient descent (for large datasets) */
HALA_EXPORT hala_linear_reg_t* hala_linear_reg_fit_gd(
    const hala_array_t* X, const hala_array_t* y,
    double lr, int32_t max_iter, double tol
);

HALA_EXPORT hala_array_t* hala_linear_reg_predict(
    const hala_linear_reg_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_linear_reg_destroy(hala_linear_reg_t* model);

/* ── 2. Ridge Regression ──────────────────────────────────────────── */

typedef struct {
    hala_array_t* weights;   /* [n_features] */
    double        bias;
    double        alpha;     /* regularization coefficient */
} hala_ridge_t;

/** w = (X^T X + alpha*I)^{-1} X^T y */
HALA_EXPORT hala_ridge_t* hala_ridge_fit(
    const hala_array_t* X, const hala_array_t* y, double alpha
);

HALA_EXPORT hala_array_t* hala_ridge_predict(
    const hala_ridge_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_ridge_destroy(hala_ridge_t* model);

/* ── 3. Logistic Regression ───────────────────────────────────────── */

typedef struct {
    hala_array_t* weights;   /* [n_features] binary, [n_classes, n_features] multi */
    hala_array_t* bias;      /* [1] or [n_classes] */
    int32_t       n_classes;
    double        lr;
    int32_t       max_iter;
} hala_logistic_reg_t;

HALA_EXPORT hala_logistic_reg_t* hala_logistic_reg_fit(
    const hala_array_t* X, const int64_t* y,
    int32_t n_classes, double lr, int32_t max_iter, double reg_lambda
);

/** Return predicted class labels [n_samples] */
HALA_EXPORT hala_array_t* hala_logistic_reg_predict(
    const hala_logistic_reg_t* model, const hala_array_t* X
);

/** Return probabilities [n_samples] (binary) or [n_samples, n_classes] */
HALA_EXPORT hala_array_t* hala_logistic_reg_predict_proba(
    const hala_logistic_reg_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_logistic_reg_destroy(hala_logistic_reg_t* model);

/* ── 4. K-Nearest Neighbors ───────────────────────────────────────── */

typedef struct {
    hala_array_t* X_train;   /* [n_samples, n_features] */
    int64_t*      y_train;   /* [n_samples] */
    int32_t       k;
    int32_t       n_samples;
    int32_t       n_features;
    int32_t       n_classes;
} hala_knn_t;

HALA_EXPORT hala_knn_t* hala_knn_create(int32_t k);

HALA_EXPORT void hala_knn_fit(
    hala_knn_t* model, const hala_array_t* X,
    const int64_t* y, int32_t n_classes
);

HALA_EXPORT hala_array_t* hala_knn_predict(
    const hala_knn_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_knn_destroy(hala_knn_t* model);

/* ── 5. Gaussian Naive Bayes ──────────────────────────────────────── */

typedef struct {
    double*  class_prior;    /* [n_classes] log prior probabilities */
    double*  means;          /* [n_classes * n_features] */
    double*  variances;      /* [n_classes * n_features] */
    int32_t  n_classes;
    int32_t  n_features;
} hala_naive_bayes_t;

HALA_EXPORT hala_naive_bayes_t* hala_naive_bayes_fit(
    const hala_array_t* X, const int64_t* y, int32_t n_classes
);

HALA_EXPORT hala_array_t* hala_naive_bayes_predict(
    const hala_naive_bayes_t* model, const hala_array_t* X
);

HALA_EXPORT hala_array_t* hala_naive_bayes_predict_log_proba(
    const hala_naive_bayes_t* model, const hala_array_t* X
);

HALA_EXPORT void hala_naive_bayes_destroy(hala_naive_bayes_t* model);

/* ── 6. Decision Tree (CART) ──────────────────────────────────────── */

typedef struct hala_tree_node {
    int32_t  feature_idx;    /* split feature (-1 for leaf) */
    double   threshold;      /* split threshold */
    int32_t  left_child;     /* left child node index */
    int32_t  right_child;    /* right child node index */
    int32_t  class_label;    /* leaf class (classification) */
    double   value;          /* leaf value (regression) */
    int32_t  n_samples;      /* samples reaching this node */
    double   impurity;       /* gini / entropy / mse */
} hala_tree_node_t;

typedef enum {
    HALA_TREE_CLASSIFIER = 0,
    HALA_TREE_REGRESSOR  = 1,
} hala_tree_type_t;

typedef enum {
    HALA_SPLIT_GINI    = 0,
    HALA_SPLIT_ENTROPY = 1,
    HALA_SPLIT_MSE     = 2,
} hala_split_criterion_t;

typedef struct {
    hala_tree_node_t*      nodes;
    int32_t                num_nodes;
    int32_t                capacity;
    int32_t                max_depth;
    int32_t                min_samples_split;
    int32_t                min_samples_leaf;
    int32_t                n_features;
    int32_t                n_classes;
    hala_tree_type_t       type;
    hala_split_criterion_t criterion;
} hala_decision_tree_t;

HALA_EXPORT hala_decision_tree_t* hala_dtree_create(
    hala_tree_type_t type,
    hala_split_criterion_t criterion,
    int32_t max_depth,
    int32_t min_samples_split,
    int32_t min_samples_leaf
);

HALA_EXPORT void hala_dtree_fit(
    hala_decision_tree_t* tree,
    const hala_array_t* X,      /* [n_samples, n_features] */
    const hala_array_t* y,      /* [n_samples] */
    int32_t n_classes           /* 0 for regression */
);

HALA_EXPORT hala_array_t* hala_dtree_predict(
    const hala_decision_tree_t* tree,
    const hala_array_t* X
);

/** Feature importance based on impurity decrease */
HALA_EXPORT hala_array_t* hala_dtree_feature_importance(
    const hala_decision_tree_t* tree
);

HALA_EXPORT void hala_dtree_print(const hala_decision_tree_t* tree);
HALA_EXPORT void hala_dtree_destroy(hala_decision_tree_t* tree);

/* ================================================================== */
/*  Frozen Object 2: Training Configuration                            */
/* ================================================================== */

typedef struct {
    double   learning_rate;
    int32_t  max_iterations;
    double   tolerance;
    double   reg_lambda;       /* L2 regularization */
    int32_t  batch_size;       /* 0 = full batch */
    uint64_t random_seed;
    int32_t  fit_intercept;    /* 1 = learn bias, 0 = keep bias fixed at zero */
} hala_train_config_t;

/** Create default training config */
HALA_EXPORT hala_train_config_t hala_train_config_default(void);

/* ================================================================== */
/*  Frozen Object 3: Evaluation Summary                                */
/* ================================================================== */

typedef struct {
    double   accuracy;
    double   precision_macro;
    double   recall_macro;
    double   f1_macro;
    double   mse;
    double   rmse;
    double   mae;
    double   r2;
    int64_t  n_samples;
    int32_t  n_classes;
} hala_eval_summary_t;

/** Compute classification summary */
HALA_EXPORT hala_eval_summary_t hala_eval_classify(
    const int64_t* y_true, const int64_t* y_pred,
    int64_t n, int32_t n_classes
);

/** Compute regression summary */
HALA_EXPORT hala_eval_summary_t hala_eval_regress(
    const double* y_true, const double* y_pred, int64_t n
);

/* ================================================================== */
/*  Frozen Object 4: Regression Baseline Archive                       */
/* ================================================================== */

typedef struct {
    char     model_name[64];
    char     dataset_name[64];
    double   baseline_mse;
    double   baseline_r2;
    double   baseline_accuracy;
    int64_t  n_train;
    int64_t  n_test;
    int32_t  n_features;
    uint64_t timestamp;        /* Unix epoch seconds */
} hala_regression_baseline_t;

HALA_EXPORT hala_regression_baseline_t hala_baseline_create(
    const char* model_name, const char* dataset_name,
    const hala_eval_summary_t* summary,
    int64_t n_train, int32_t n_features
);

/* ================================================================== */
/*  Frozen Object 5: Tensor Autodiff Foundation                        */
/* ================================================================== */

#define HALA_ML_AUTODIFF_OBJECT_SCHEMA_VERSION 1
#define HALA_ML_AUTODIFF_MAX_DEPS 2
#define HALA_ML_AUTODIFF_MAX_TRACE_NODES 2048
#define HALA_ML_AUTODIFF_VERSION_TAG_MAX 32
#define HALA_ML_AUTODIFF_LABEL_MAX 64
#define HALA_ML_AUTODIFF_PATH_MAX 128
#define HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS 3
#define HALA_ML_AUTODIFF_MAX_ACCEPTANCE_SAMPLES 4
#define HALA_ML_AUTODIFF_MAX_DIAGNOSTICS 16
#define HALA_ML_AUTODIFF_MAX_FAILING_GATES 8

typedef enum {
    HALA_ML_AUTODIFF_OP_LEAF = 0,
    HALA_ML_AUTODIFF_OP_ADD,
    HALA_ML_AUTODIFF_OP_SUB,
    HALA_ML_AUTODIFF_OP_MUL,
    HALA_ML_AUTODIFF_OP_DIV,
    HALA_ML_AUTODIFF_OP_NEG,
    HALA_ML_AUTODIFF_OP_POW_SCALAR,
    HALA_ML_AUTODIFF_OP_MATMUL,
    HALA_ML_AUTODIFF_OP_SUM,
    HALA_ML_AUTODIFF_OP_MEAN,
    HALA_ML_AUTODIFF_OP_RELU,
    HALA_ML_AUTODIFF_OP_SIGMOID,
    HALA_ML_AUTODIFF_OP_TANH,
    HALA_ML_AUTODIFF_OP_EXP,
    HALA_ML_AUTODIFF_OP_LOG,
    HALA_ML_AUTODIFF_OP_COUNT
} hala_ml_autodiff_op_t;

typedef struct hala_ml_autodiff_tensor {
    hala_array_t* value;     /* contiguous F64 tensor value */
    hala_array_t* grad;      /* contiguous F64 gradient, NULL if not tracked */
    struct hala_ml_autodiff_tensor* deps[HALA_ML_AUTODIFF_MAX_DEPS];
    int32_t       dep_count;
    hala_ml_autodiff_op_t op;
    int32_t       node_id;
    int32_t       ref_count;
    bool          requires_grad;
    double        scalar_cache;
    char          label[HALA_ML_AUTODIFF_LABEL_MAX];
} hala_ml_autodiff_tensor_t;

typedef struct {
    int32_t       schema_version;
    char          version_tag[HALA_ML_AUTODIFF_VERSION_TAG_MAX];
    char          asset_path[HALA_ML_AUTODIFF_PATH_MAX];
    int32_t       source_node_id;
    char          parameter_name[HALA_ML_AUTODIFF_LABEL_MAX];
    int32_t       tensor_ndim;
    int64_t       tensor_shape[HALA_MAX_NDIM];
    int32_t       integration_target_count;
    char          integration_targets[HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS][HALA_ML_AUTODIFF_LABEL_MAX];
    hala_array_t* gradient;
    double        l2_norm;
    double        max_abs;
    hala_status_t status;
} hala_ml_autodiff_gradient_object_t;

typedef struct {
    int32_t       schema_version;
    char          version_tag[HALA_ML_AUTODIFF_VERSION_TAG_MAX];
    char          asset_path[HALA_ML_AUTODIFF_PATH_MAX];
    char          graph_id[HALA_ML_AUTODIFF_LABEL_MAX];
    char          diagnostic_label[HALA_ML_AUTODIFF_LABEL_MAX];
    int32_t       visit_count;
    int32_t       max_depth;
    int32_t       operation_count;
    int32_t       truncated;
    int32_t       node_ids[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    int32_t       op_codes[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    int32_t       depths[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    const char*   operation_names[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    double        gradient_l2[HALA_ML_AUTODIFF_MAX_TRACE_NODES];
    int32_t       integration_target_count;
    char          integration_targets[HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS][HALA_ML_AUTODIFF_LABEL_MAX];
} hala_ml_autodiff_backpropagation_trace_t;

typedef struct {
    int32_t       schema_version;
    char          version_tag[HALA_ML_AUTODIFF_VERSION_TAG_MAX];
    char          asset_path[HALA_ML_AUTODIFF_PATH_MAX];
    char          graph_id[HALA_ML_AUTODIFF_LABEL_MAX];
    char          diagnostic_label[HALA_ML_AUTODIFF_LABEL_MAX];
    int32_t       checked_entries;
    int32_t       failed_entries;
    double        tolerance_abs;
    double        tolerance_rel;
    double        max_abs_error;
    double        max_rel_error;
    double        mean_abs_error;
    double        mean_rel_error;
    int32_t       integration_target_count;
    char          integration_targets[HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS][HALA_ML_AUTODIFF_LABEL_MAX];
    bool          passed;
    hala_status_t status;
} hala_ml_autodiff_derivative_consistency_report_t;

typedef struct {
    int32_t       schema_version;
    char          version_tag[HALA_ML_AUTODIFF_VERSION_TAG_MAX];
    char          asset_path[HALA_ML_AUTODIFF_PATH_MAX];
    char          graph_name[HALA_ML_AUTODIFF_LABEL_MAX];
    char          graph_id[HALA_ML_AUTODIFF_LABEL_MAX];
    int32_t       node_count;
    int32_t       edge_count;
    int32_t       leaf_count;
    int32_t       max_depth;
    int64_t       total_tensor_elements;
    int32_t       op_histogram[HALA_ML_AUTODIFF_OP_COUNT];
    int32_t       integration_target_count;
    char          integration_targets[HALA_ML_AUTODIFF_MAX_INTEGRATION_TARGETS][HALA_ML_AUTODIFF_LABEL_MAX];
    hala_status_t status;
} hala_ml_autodiff_computation_graph_snapshot_t;

typedef enum {
    HALA_ML_AUTODIFF_STAGE_FOUNDATION_FROZEN = 0,
    HALA_ML_AUTODIFF_STAGE_FIRST_USABLE_CAPABILITY,
    HALA_ML_AUTODIFF_STAGE_CROSS_MODULE_COORDINATION,
    HALA_ML_AUTODIFF_STAGE_PERFORMANCE_CLOSURE
} hala_ml_autodiff_stage_t;

typedef enum {
    HALA_ML_AUTODIFF_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_ML_AUTODIFF_COMMITMENT_INTERNAL_VALIDATION
} hala_ml_autodiff_commitment_t;

typedef enum {
    HALA_ML_AUTODIFF_GATE_FUNCTIONAL_COMPLETENESS = 0,
    HALA_ML_AUTODIFF_GATE_NUMERICAL_STABILITY,
    HALA_ML_AUTODIFF_GATE_PERFORMANCE_CEILING
} hala_ml_autodiff_gate_dimension_t;

typedef struct {
    const char*   capability_id;
    hala_ml_autodiff_commitment_t commitment;
    hala_ml_autodiff_stage_t      promotion_stage;
    const char*   promotion_rule;
    const char*   const* workflows;
    int32_t       workflow_count;
} hala_ml_autodiff_capability_contract_t;

typedef struct {
    const char*   object_id;
    const char*   display_name;
    const char*   asset_path;
    hala_ml_autodiff_commitment_t commitment;
    const char*   const* required_by_workflows;
    int32_t       required_by_workflow_count;
    const char*   const* integration_targets;
    int32_t       integration_target_count;
} hala_ml_autodiff_formal_object_contract_t;

typedef struct {
    const char*   workflow_id;
    const char*   display_name;
    const char*   const* required_objects;
    int32_t       required_object_count;
    const char*   const* outputs;
    int32_t       output_count;
    hala_ml_autodiff_commitment_t commitment;
    const char*   runtime_alignment;
    const char*   reference_profile;
} hala_ml_autodiff_workflow_contract_t;

typedef struct {
    const char*   gate_id;
    hala_ml_autodiff_gate_dimension_t dimension;
    const char*   metric_id;
    const char*   comparator;
    double        threshold;
    const char*   unit;
    const char*   const* evidence_assets;
    int32_t       evidence_asset_count;
} hala_ml_autodiff_acceptance_gate_t;

typedef struct {
    const char*   alignment_key;
    const char*   alignment_summary;
} hala_ml_autodiff_shared_foundation_alignment_t;

typedef struct {
    const char*   reuse_id;
    const char*   shared_foundation;
    const char*   scope;
    const char*   writeback_target;
    const char*   const* evidence_assets;
    int32_t       evidence_asset_count;
} hala_ml_autodiff_shared_foundation_reuse_point_t;

typedef struct {
    const char*   relation_id;
    const char*   counterpart;
    const char*   relation_kind;
    const char*   scope;
    hala_ml_autodiff_commitment_t commitment;
    const char*   const* evidence_assets;
    int32_t       evidence_asset_count;
} hala_ml_autodiff_relationship_contract_t;

typedef struct {
    const char*   role_id;
    const char*   display_name;
    const char*   productivity_goal;
    const char*   const* supported_workflows;
    int32_t       supported_workflow_count;
    const char*   const* required_objects;
    int32_t       required_object_count;
    const char*   abstraction_boundary;
} hala_ml_autodiff_role_contract_t;

typedef struct {
    const char*   rule_id;
    const char*   capability_id;
    hala_ml_autodiff_stage_t current_stage;
    hala_ml_autodiff_stage_t next_stage;
    const char*   promotion_rule;
    const char*   const* evidence_assets;
    int32_t       evidence_asset_count;
} hala_ml_autodiff_promotion_rule_t;

typedef struct {
    const char*   lane_id;
    hala_ml_autodiff_commitment_t commitment;
    hala_ml_autodiff_stage_t current_stage;
    hala_ml_autodiff_stage_t target_stage;
    const char*   default_status;
    const char*   user_visible_metric;
    const char*   promotion_rule;
    const char*   const* evidence_assets;
    int32_t       evidence_asset_count;
} hala_ml_autodiff_hardware_lane_promotion_t;

typedef struct {
    const char*   pack_id;
    const char*   asset_root;
    const char*   const* formal_objects;
    int32_t       formal_object_count;
    hala_ml_autodiff_commitment_t commitment;
    const char*   const* integration_targets;
    int32_t       integration_target_count;
} hala_ml_autodiff_asset_pack_t;

typedef struct {
    const char*   template_id;
    const char*   scenario;
    const char*   workflow_id;
    const char*   asset_path;
    hala_ml_autodiff_commitment_t commitment;
    const char*   reference_profile;
    const char*   documentation_asset;
} hala_ml_autodiff_template_asset_t;

typedef struct {
    const char*   bridge_id;
    bool          enabled_by_default;
    const char*   const* temporary_scope;
    int32_t       temporary_scope_count;
    hala_ml_autodiff_stage_t replacement_stage;
    const char*   const* exit_conditions;
    int32_t       exit_condition_count;
    const char*   const* reference_projects;
    int32_t       reference_project_count;
} hala_ml_autodiff_external_bridge_plan_t;

typedef struct {
    const char*   case_id;
    const char*   scenario;
    const char*   workflow_id;
    const char*   asset_path;
    const char*   const* required_objects;
    int32_t       required_object_count;
    double        max_relative_error;
    double        max_absolute_error;
    const char*   reference_profile;
    const char*   documentation_asset;
    bool          public_sample;
} hala_ml_autodiff_acceptance_case_t;

typedef struct {
    const char*   entry_id;
    const char*   target_system;
    const char*   primary_object_id;
    const char*   asset_path;
} hala_ml_autodiff_integration_entry_t;

typedef struct {
    int32_t       schema_version;
    char          version_tag[HALA_ML_AUTODIFF_VERSION_TAG_MAX];
    char          asset_path[HALA_ML_AUTODIFF_PATH_MAX];
    double        formal_object_coverage_ratio;
    double        required_workflow_coverage_ratio;
    double        max_relative_error;
    double        max_absolute_error;
    double        normalized_throughput_to_frozen_baseline;
    int32_t       evaluated_sample_count;
    int32_t       failing_gate_count;
    char          failing_gate_ids[HALA_ML_AUTODIFF_MAX_FAILING_GATES][HALA_ML_AUTODIFF_LABEL_MAX];
    int32_t       diagnostic_count;
    char          diagnostics[HALA_ML_AUTODIFF_MAX_DIAGNOSTICS][HALA_ML_AUTODIFF_LABEL_MAX];
    bool          functional_completeness_passed;
    bool          numerical_stability_passed;
    bool          performance_ceiling_passed;
    bool          passed;
    hala_status_t status;
} hala_ml_autodiff_acceptance_evaluation_t;

typedef struct {
    const char*   packet;
    hala_ml_autodiff_stage_t stage;
    char          version_tag[HALA_ML_AUTODIFF_VERSION_TAG_MAX];
    char          asset_path[HALA_ML_AUTODIFF_PATH_MAX];
    const char*   const* hardware_evaluation_lanes;
    int32_t       hardware_evaluation_lane_count;
    const hala_ml_autodiff_hardware_lane_promotion_t* lane_promotions;
    int32_t       lane_promotion_count;
    const char*   promotion_rule;
    const char*   const* runtime_alignment;
    int32_t       runtime_alignment_count;
    const char*   const* reference_profiles;
    int32_t       reference_profile_count;
    const char*   const* stage_exit_criteria;
    int32_t       stage_exit_criteria_count;
    const hala_ml_autodiff_external_bridge_plan_t* external_bridge_plan;
    hala_ml_autodiff_acceptance_evaluation_t acceptance_evaluation;
    hala_status_t status;
} hala_ml_autodiff_hardware_promotion_evaluation_t;

typedef struct {
    const char*   packet_id;
    hala_ml_autodiff_stage_t stage;
    const char*   version_tag;
    const char*   const* public_capabilities;
    int32_t       public_capability_count;
    const char*   const* internal_validation_capabilities;
    int32_t       internal_validation_capability_count;
    const hala_ml_autodiff_capability_contract_t* capability_contracts;
    int32_t       capability_contract_count;
    const hala_ml_autodiff_formal_object_contract_t* formal_objects;
    int32_t       formal_object_count;
    const hala_ml_autodiff_workflow_contract_t* workflows;
    int32_t       workflow_count;
    const hala_ml_autodiff_acceptance_gate_t* acceptance_gates;
    int32_t       acceptance_gate_count;
    const hala_ml_autodiff_asset_pack_t* asset_packs;
    int32_t       asset_pack_count;
    const hala_ml_autodiff_template_asset_t* template_assets;
    int32_t       template_asset_count;
    const hala_ml_autodiff_acceptance_case_t* acceptance_cases;
    int32_t       acceptance_case_count;
    const hala_ml_autodiff_integration_entry_t* integration_entries;
    int32_t       integration_entry_count;
    const hala_ml_autodiff_external_bridge_plan_t* external_bridge_plan;
    const char*   const* runtime_alignment;
    int32_t       runtime_alignment_count;
    const hala_ml_autodiff_shared_foundation_alignment_t* shared_foundation_alignment;
    int32_t       shared_foundation_alignment_count;
    const hala_ml_autodiff_shared_foundation_reuse_point_t* shared_foundation_reuse_points;
    int32_t       shared_foundation_reuse_point_count;
    const hala_ml_autodiff_relationship_contract_t* relationship_contracts;
    int32_t       relationship_contract_count;
    const hala_ml_autodiff_role_contract_t* role_contracts;
    int32_t       role_contract_count;
    const hala_ml_autodiff_promotion_rule_t* promotion_rules;
    int32_t       promotion_rule_count;
    const char*   const* documentation_assets;
    int32_t       documentation_asset_count;
    const char*   const* integration_targets;
    int32_t       integration_target_count;
    const char*   const* reference_profiles;
    int32_t       reference_profile_count;
    const char*   const* hardware_evaluation_lanes;
    int32_t       hardware_evaluation_lane_count;
    const hala_ml_autodiff_hardware_lane_promotion_t* hardware_lane_promotions;
    int32_t       hardware_lane_promotion_count;
    const char*   const* stage_exit_criteria;
    int32_t       stage_exit_criteria_count;
    const char*   const* diagnostics;
    int32_t       diagnostic_count;
} hala_ml_autodiff_foundation_packet_t;

typedef struct {
    int32_t       schema_version;
    char          version_tag[HALA_ML_AUTODIFF_VERSION_TAG_MAX];
    char          sample_id[HALA_ML_AUTODIFF_LABEL_MAX];
    char          scenario[HALA_ML_AUTODIFF_PATH_MAX];
    char          workflow_id[HALA_ML_AUTODIFF_LABEL_MAX];
    char          reference_profile[HALA_ML_AUTODIFF_LABEL_MAX];
    bool          public_sample;
    char          asset_path[HALA_ML_AUTODIFF_PATH_MAX];
    int32_t       diagnostic_count;
    char          diagnostics[HALA_ML_AUTODIFF_MAX_DIAGNOSTICS][HALA_ML_AUTODIFF_LABEL_MAX];
    const hala_ml_autodiff_acceptance_case_t* contract;
    const char*   documentation_asset;
    hala_ml_autodiff_gradient_object_t gradient_object;
    hala_ml_autodiff_backpropagation_trace_t backpropagation_trace;
    hala_ml_autodiff_derivative_consistency_report_t derivative_consistency_report;
    hala_ml_autodiff_computation_graph_snapshot_t computation_graph_snapshot;
    hala_status_t status;
} hala_ml_autodiff_acceptance_sample_t;

typedef struct {
    const char*   entry_id;
    const hala_ml_autodiff_foundation_packet_t* foundation_packet;
    const hala_ml_autodiff_acceptance_case_t* acceptance_case;
    const hala_ml_autodiff_integration_entry_t* integration_entries;
    int32_t       integration_entry_count;
    const char*   const* documentation_assets;
    int32_t       documentation_asset_count;
    int32_t       sample_count;
    hala_ml_autodiff_acceptance_sample_t acceptance_samples[HALA_ML_AUTODIFF_MAX_ACCEPTANCE_SAMPLES];
    hala_ml_autodiff_acceptance_evaluation_t acceptance_evaluation;
    int32_t       diagnostic_count;
    char          diagnostics[HALA_ML_AUTODIFF_MAX_DIAGNOSTICS][HALA_ML_AUTODIFF_LABEL_MAX];
    hala_status_t status;
} hala_ml_autodiff_workspace_entry_t;

typedef struct {
    int32_t       epochs_completed;
    double        initial_loss;
    double        final_loss;
    double        best_loss;
    hala_ml_autodiff_gradient_object_t final_gradient_object;
    hala_ml_autodiff_backpropagation_trace_t final_backpropagation_trace;
    hala_ml_autodiff_derivative_consistency_report_t final_derivative_consistency_report;
    hala_ml_autodiff_computation_graph_snapshot_t final_computation_graph_snapshot;
    hala_status_t status;
} hala_ml_autodiff_linear_regression_fit_report_t;

typedef struct {
    int32_t       epochs_completed;
    double        initial_loss;
    double        final_loss;
    double        best_loss;
    double        final_accuracy;
    hala_ml_autodiff_gradient_object_t final_gradient_object;
    hala_ml_autodiff_backpropagation_trace_t final_backpropagation_trace;
    hala_ml_autodiff_derivative_consistency_report_t final_derivative_consistency_report;
    hala_ml_autodiff_computation_graph_snapshot_t final_computation_graph_snapshot;
    hala_status_t status;
} hala_ml_autodiff_binary_logistic_regression_fit_report_t;

typedef struct {
    int32_t       epochs_completed;
    double        initial_loss;
    double        final_loss;
    double        best_loss;
    double        final_accuracy;
    hala_ml_autodiff_gradient_object_t final_gradient_object;
    hala_ml_autodiff_backpropagation_trace_t final_backpropagation_trace;
    hala_ml_autodiff_derivative_consistency_report_t final_derivative_consistency_report;
    hala_ml_autodiff_computation_graph_snapshot_t final_computation_graph_snapshot;
    hala_status_t status;
} hala_ml_autodiff_multiclass_logistic_regression_fit_report_t;

HALA_EXPORT const char* hala_ml_autodiff_op_name(hala_ml_autodiff_op_t op);
HALA_EXPORT const char* hala_ml_autodiff_stage_name(hala_ml_autodiff_stage_t stage);
HALA_EXPORT const char* hala_ml_autodiff_commitment_name(hala_ml_autodiff_commitment_t commitment);
HALA_EXPORT const char* hala_ml_autodiff_gate_dimension_name(hala_ml_autodiff_gate_dimension_t dimension);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_tensor_from_array(
    const hala_array_t* value,
    bool requires_grad,
    const char* label
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_tensor_scalar(
    double value,
    bool requires_grad,
    const char* label
);

HALA_EXPORT hala_status_t hala_ml_autodiff_tensor_set_data(
    hala_ml_autodiff_tensor_t* tensor,
    const hala_array_t* value
);

HALA_EXPORT void hala_ml_autodiff_tensor_zero_grad(hala_ml_autodiff_tensor_t* tensor);
HALA_EXPORT void hala_ml_autodiff_tensor_destroy(hala_ml_autodiff_tensor_t* tensor);

/** Elementwise binary ops follow the shared broadcast rules used by hala_array ops. */
HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_add(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_sub(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_mul(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_div(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_neg(
    hala_ml_autodiff_tensor_t* a
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_pow_scalar(
    hala_ml_autodiff_tensor_t* a,
    double power
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_matmul(
    hala_ml_autodiff_tensor_t* a,
    hala_ml_autodiff_tensor_t* b
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_sum(
    hala_ml_autodiff_tensor_t* a
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_mean(
    hala_ml_autodiff_tensor_t* a
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_relu(
    hala_ml_autodiff_tensor_t* a
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_sigmoid(
    hala_ml_autodiff_tensor_t* a
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_tanh(
    hala_ml_autodiff_tensor_t* a
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_exp(
    hala_ml_autodiff_tensor_t* a
);

HALA_EXPORT hala_ml_autodiff_tensor_t* hala_ml_autodiff_log(
    hala_ml_autodiff_tensor_t* a
);

/** Recompute all dependent nodes after mutating tracked leaf tensors. */
HALA_EXPORT hala_status_t hala_ml_autodiff_forward(
    hala_ml_autodiff_tensor_t* output
);

/**
 * Apply a vanilla SGD update to a leaf tensor.
 * Gradients are consumed read-only and are not cleared automatically.
 */
HALA_EXPORT hala_status_t hala_ml_autodiff_tensor_sgd_step(
    hala_ml_autodiff_tensor_t* tensor,
    double learning_rate,
    double weight_decay
);

/** Apply vanilla SGD to a parameter list without rebuilding the graph. */
HALA_EXPORT hala_status_t hala_ml_autodiff_sgd_step(
    hala_ml_autodiff_tensor_t* const* parameters,
    int32_t parameter_count,
    double learning_rate,
    double weight_decay
);

HALA_EXPORT hala_status_t hala_ml_autodiff_backward(
    hala_ml_autodiff_tensor_t* output,
    hala_ml_autodiff_backpropagation_trace_t* trace
);

HALA_EXPORT hala_status_t hala_ml_autodiff_capture_gradient_object(
    const hala_ml_autodiff_tensor_t* tensor,
    const char* parameter_name,
    hala_ml_autodiff_gradient_object_t* out
);

HALA_EXPORT void hala_ml_autodiff_gradient_object_release(
    hala_ml_autodiff_gradient_object_t* object
);

HALA_EXPORT hala_status_t hala_ml_autodiff_capture_graph_snapshot(
    hala_ml_autodiff_tensor_t* output,
    const char* graph_name,
    hala_ml_autodiff_computation_graph_snapshot_t* out
);

HALA_EXPORT hala_status_t hala_ml_autodiff_check_derivative_consistency(
    hala_ml_autodiff_tensor_t* parameter,
    hala_ml_autodiff_tensor_t* scalar_output,
    double eps,
    double tol_abs,
    double tol_rel,
    hala_ml_autodiff_derivative_consistency_report_t* out
);

HALA_EXPORT hala_status_t hala_ml_autodiff_check_derivative_consistency_for_graph(
    hala_ml_autodiff_tensor_t* parameter,
    hala_ml_autodiff_tensor_t* scalar_output,
    const char* graph_id,
    double eps,
    double tol_abs,
    double tol_rel,
    hala_ml_autodiff_derivative_consistency_report_t* out
);

HALA_EXPORT const hala_ml_autodiff_foundation_packet_t* hala_ml_autodiff_foundation_packet(void);
HALA_EXPORT const hala_ml_autodiff_hardware_promotion_evaluation_t* hala_ml_autodiff_hardware_promotion_evaluation_get(void);
HALA_EXPORT hala_status_t hala_ml_autodiff_hardware_promotion_evaluation_build(
    hala_ml_autodiff_hardware_promotion_evaluation_t* out
);

HALA_EXPORT int32_t hala_ml_autodiff_public_capability_count(void);
HALA_EXPORT const char* hala_ml_autodiff_public_capability_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_ml_autodiff_internal_validation_capability_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_runtime_alignment_count(void);
HALA_EXPORT const char* hala_ml_autodiff_runtime_alignment_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_shared_foundation_alignment_count(void);
HALA_EXPORT const hala_ml_autodiff_shared_foundation_alignment_t* hala_ml_autodiff_shared_foundation_alignment_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_shared_foundation_reuse_point_count(void);
HALA_EXPORT const hala_ml_autodiff_shared_foundation_reuse_point_t* hala_ml_autodiff_shared_foundation_reuse_point_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_shared_foundation_reuse_point_t* hala_ml_autodiff_shared_foundation_reuse_point_find(
    const char* reuse_id);

HALA_EXPORT int32_t hala_ml_autodiff_documentation_asset_count(void);
HALA_EXPORT const char* hala_ml_autodiff_documentation_asset_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_integration_target_count(void);
HALA_EXPORT const char* hala_ml_autodiff_integration_target_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_reference_profile_count(void);
HALA_EXPORT const char* hala_ml_autodiff_reference_profile_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_hardware_evaluation_lane_count(void);
HALA_EXPORT const char* hala_ml_autodiff_hardware_evaluation_lane_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_hardware_lane_promotion_count(void);
HALA_EXPORT const hala_ml_autodiff_hardware_lane_promotion_t* hala_ml_autodiff_hardware_lane_promotion_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_hardware_lane_promotion_t* hala_ml_autodiff_hardware_lane_promotion_find(
    const char* lane_id);

HALA_EXPORT int32_t hala_ml_autodiff_stage_exit_criteria_count(void);
HALA_EXPORT const char* hala_ml_autodiff_stage_exit_criteria_get(int32_t index);

HALA_EXPORT int32_t hala_ml_autodiff_capability_contract_count(void);
HALA_EXPORT const hala_ml_autodiff_capability_contract_t* hala_ml_autodiff_capability_contract_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_capability_contract_t* hala_ml_autodiff_capability_contract_find(
    const char* capability_id);

HALA_EXPORT int32_t hala_ml_autodiff_formal_object_contract_count(void);
HALA_EXPORT const hala_ml_autodiff_formal_object_contract_t* hala_ml_autodiff_formal_object_contract_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_formal_object_contract_t* hala_ml_autodiff_formal_object_contract_find(const char* object_id);

HALA_EXPORT int32_t hala_ml_autodiff_workflow_contract_count(void);
HALA_EXPORT const hala_ml_autodiff_workflow_contract_t* hala_ml_autodiff_workflow_contract_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_workflow_contract_t* hala_ml_autodiff_workflow_contract_find(const char* workflow_id);

HALA_EXPORT int32_t hala_ml_autodiff_relationship_contract_count(void);
HALA_EXPORT const hala_ml_autodiff_relationship_contract_t* hala_ml_autodiff_relationship_contract_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_relationship_contract_t* hala_ml_autodiff_relationship_contract_find(
    const char* relation_id);

HALA_EXPORT int32_t hala_ml_autodiff_role_contract_count(void);
HALA_EXPORT const hala_ml_autodiff_role_contract_t* hala_ml_autodiff_role_contract_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_role_contract_t* hala_ml_autodiff_role_contract_find(
    const char* role_id);

HALA_EXPORT int32_t hala_ml_autodiff_acceptance_gate_count(void);
HALA_EXPORT const hala_ml_autodiff_acceptance_gate_t* hala_ml_autodiff_acceptance_gate_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_acceptance_gate_t* hala_ml_autodiff_acceptance_gate_find(const char* gate_id);

HALA_EXPORT int32_t hala_ml_autodiff_asset_pack_count(void);
HALA_EXPORT const hala_ml_autodiff_asset_pack_t* hala_ml_autodiff_asset_pack_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_asset_pack_t* hala_ml_autodiff_asset_pack_find(const char* pack_id);

HALA_EXPORT int32_t hala_ml_autodiff_template_asset_count(void);
HALA_EXPORT const hala_ml_autodiff_template_asset_t* hala_ml_autodiff_template_asset_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_template_asset_t* hala_ml_autodiff_template_asset_find(
    const char* template_id);

HALA_EXPORT const hala_ml_autodiff_external_bridge_plan_t* hala_ml_autodiff_external_bridge_plan_get(void);

HALA_EXPORT int32_t hala_ml_autodiff_acceptance_case_count(void);
HALA_EXPORT const hala_ml_autodiff_acceptance_case_t* hala_ml_autodiff_acceptance_case_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_acceptance_case_t* hala_ml_autodiff_acceptance_case_find(const char* case_id);

HALA_EXPORT int32_t hala_ml_autodiff_integration_entry_count(void);
HALA_EXPORT const hala_ml_autodiff_integration_entry_t* hala_ml_autodiff_integration_entry_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_integration_entry_t* hala_ml_autodiff_integration_entry_find(
    const char* entry_id);

HALA_EXPORT int32_t hala_ml_autodiff_promotion_rule_count(void);
HALA_EXPORT const hala_ml_autodiff_promotion_rule_t* hala_ml_autodiff_promotion_rule_get(int32_t index);
HALA_EXPORT const hala_ml_autodiff_promotion_rule_t* hala_ml_autodiff_promotion_rule_find(
    const char* rule_id);

HALA_EXPORT int32_t hala_ml_autodiff_diagnostic_count(void);
HALA_EXPORT const char* hala_ml_autodiff_diagnostic_get(int32_t index);

HALA_EXPORT hala_status_t hala_ml_autodiff_acceptance_sample_build(
    const char* case_id,
    hala_ml_autodiff_acceptance_sample_t* out
);
HALA_EXPORT hala_status_t hala_ml_autodiff_acceptance_sample_validate(
    const hala_ml_autodiff_acceptance_sample_t* sample
);
HALA_EXPORT void hala_ml_autodiff_acceptance_sample_destroy(
    hala_ml_autodiff_acceptance_sample_t* sample
);

HALA_EXPORT const hala_ml_autodiff_acceptance_evaluation_t* hala_ml_autodiff_acceptance_evaluation_get(void);
HALA_EXPORT hala_status_t hala_ml_autodiff_current_acceptance_evaluation_build(
    hala_ml_autodiff_acceptance_evaluation_t* out
);
HALA_EXPORT hala_status_t hala_ml_autodiff_acceptance_evaluation_build(
    const hala_ml_autodiff_acceptance_sample_t* samples,
    int32_t sample_count,
    hala_ml_autodiff_acceptance_evaluation_t* out
);

HALA_EXPORT hala_status_t hala_ml_autodiff_workspace_entry_build(
    const char* case_id,
    hala_ml_autodiff_workspace_entry_t* out
);
HALA_EXPORT hala_status_t hala_ml_autodiff_workspace_entry_build_for_workflow(
    const char* workflow_id,
    hala_ml_autodiff_workspace_entry_t* out
);
HALA_EXPORT void hala_ml_autodiff_workspace_entry_destroy(
    hala_ml_autodiff_workspace_entry_t* entry
);

/**
 * Train a single-output linear regression model through the autodiff graph.
 * Supports both full-batch and deterministic mini-batch SGD updates.
 * Set config->fit_intercept to 0 to train a zero-intercept model.
 */
HALA_EXPORT hala_linear_reg_t* hala_ml_autodiff_linear_reg_fit(
    const hala_array_t* X,
    const hala_array_t* y,
    const hala_train_config_t* config,
    hala_ml_autodiff_linear_regression_fit_report_t* out_report
);

HALA_EXPORT void hala_ml_autodiff_linear_regression_fit_report_release(
    hala_ml_autodiff_linear_regression_fit_report_t* report
);

/**
 * Train a binary logistic regression model through the autodiff graph.
 * Targets must contain only 0 or 1 values and support deterministic mini-batch SGD.
 * Set config->fit_intercept to 0 to train a zero-intercept model.
 */
HALA_EXPORT hala_logistic_reg_t* hala_ml_autodiff_binary_logistic_reg_fit(
    const hala_array_t* X,
    const hala_array_t* y,
    const hala_train_config_t* config,
    hala_ml_autodiff_binary_logistic_regression_fit_report_t* out_report
);

HALA_EXPORT void hala_ml_autodiff_binary_logistic_regression_fit_report_release(
    hala_ml_autodiff_binary_logistic_regression_fit_report_t* report
);

/**
 * Train a multiclass logistic regression model through the autodiff graph.
 * Targets must contain integer class ids in [0, n_classes) and n_classes must be at least 3.
 * Supports deterministic mini-batch SGD updates.
 * Set config->fit_intercept to 0 to train a zero-intercept model.
 */
HALA_EXPORT hala_logistic_reg_t* hala_ml_autodiff_multiclass_logistic_reg_fit(
    const hala_array_t* X,
    const hala_array_t* y,
    int32_t n_classes,
    const hala_train_config_t* config,
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t* out_report
);

HALA_EXPORT void hala_ml_autodiff_multiclass_logistic_regression_fit_report_release(
    hala_ml_autodiff_multiclass_logistic_regression_fit_report_t* report
);

/* ================================================================== */
/*  7. Evaluation Metrics                                              */
/* ================================================================== */

/* Classification metrics */
HALA_EXPORT double hala_metric_accuracy(
    const int64_t* y_true, const int64_t* y_pred, int64_t n
);
HALA_EXPORT double hala_metric_precision(
    const int64_t* y_true, const int64_t* y_pred, int64_t n, int32_t pos_label
);
HALA_EXPORT double hala_metric_recall(
    const int64_t* y_true, const int64_t* y_pred, int64_t n, int32_t pos_label
);
HALA_EXPORT double hala_metric_f1(
    const int64_t* y_true, const int64_t* y_pred, int64_t n, int32_t pos_label
);

/* Regression metrics */
HALA_EXPORT double hala_metric_mse(
    const double* y_true, const double* y_pred, int64_t n
);
HALA_EXPORT double hala_metric_rmse(
    const double* y_true, const double* y_pred, int64_t n
);
HALA_EXPORT double hala_metric_mae(
    const double* y_true, const double* y_pred, int64_t n
);
HALA_EXPORT double hala_metric_r2(
    const double* y_true, const double* y_pred, int64_t n
);

/* Confusion matrix: returns [n_classes, n_classes] HALA_I64 array */
HALA_EXPORT hala_array_t* hala_confusion_matrix(
    const int64_t* y_true, const int64_t* y_pred,
    int64_t n, int32_t n_classes
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ML_H */
