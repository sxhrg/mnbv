/**
 * hyperparameter_optim.h - Advanced Hyperparameter Optimization
 *
 * Comprehensive hyperparameter optimization framework including:
 * - Advanced algorithms (BOHB, ASHA, PBT, TPE, Optuna)
 * - Multi-objective optimization (NSGA-II, MOEA/D, Pareto fronts)
 * - Distributed optimization (parallel evaluation, async optimization)
 * - Early stopping strategies (median stopping, curve prediction)
 * - Applications (NAS, learning rate scheduling, regularization)
 *
 * Pure C (C99) implementation with no external dependencies.
 */
#ifndef HALA_HYPERPARAMETER_OPTIM_H
#define HALA_HYPERPARAMETER_OPTIM_H

#include "hala_optim_base.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * 1. Core Types and Structures
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_HP_TYPE_CONTINUOUS,    /* Continuous parameter */
    HALA_HP_TYPE_INTEGER,       /* Integer parameter */
    HALA_HP_TYPE_CATEGORICAL,   /* Categorical parameter */
    HALA_HP_TYPE_LOG_UNIFORM,   /* Log-uniform distribution */
    HALA_HP_TYPE_UNIFORM        /* Uniform distribution */
} hala_hp_param_type_t;

typedef struct {
    char name[64];
    hala_hp_param_type_t type;
    double lower;               /* Lower bound (continuous/integer) */
    double upper;               /* Upper bound (continuous/integer) */
    int32_t n_categories;       /* Number of categories (categorical) */
    char** categories;          /* Category names (categorical) */
    bool log_scale;             /* Use log scale for sampling */
} hala_hp_param_t;

typedef struct {
    int32_t n_params;
    hala_hp_param_t* params;
} hala_hp_space_t;

typedef struct {
    double* values;             /* Parameter values */
    int32_t* categorical_indices; /* Indices for categorical params */
    double score;               /* Objective value */
    double* metrics;            /* Additional metrics */
    int32_t n_metrics;
    int32_t trial_id;
    double elapsed_time;
} hala_hp_trial_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * 2. BOHB (Bayesian Optimization HyperBand)
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t min_budget;         /* Minimum resource budget */
    int32_t max_budget;         /* Maximum resource budget */
    double eta;                 /* Reduction factor (default: 3) */
    int32_t max_iterations;     /* Maximum iterations */
    double bandwidth_factor;    /* KDE bandwidth factor */
    int32_t n_samples;          /* Samples per iteration */
    double top_n_percent;       /* Top N% for good KDE (default: 0.15) */
    int32_t random_fraction;    /* Random exploration fraction */
} hala_bohb_config_t;

typedef struct {
    hala_hp_space_t* space;
    hala_bohb_config_t config;
    hala_hp_trial_t* trials;
    int32_t n_trials;
    int32_t capacity;
    int32_t current_bracket;
    int32_t current_rung;
} hala_bohb_optimizer_t;

HALA_EXPORT hala_bohb_optimizer_t* hala_bohb_create(
    hala_hp_space_t* space,
    const hala_bohb_config_t* config);

HALA_EXPORT hala_hp_trial_t hala_bohb_suggest(hala_bohb_optimizer_t* opt);

HALA_EXPORT void hala_bohb_report(
    hala_bohb_optimizer_t* opt,
    int32_t trial_id,
    double score,
    int32_t budget);

HALA_EXPORT hala_hp_trial_t hala_bohb_get_best(hala_bohb_optimizer_t* opt);

HALA_EXPORT void hala_bohb_free(hala_bohb_optimizer_t* opt);

/* ═══════════════════════════════════════════════════════════════════════════
 * 3. ASHA (Asynchronous Successive Halving)
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t max_rungs;          /* Number of rungs */
    double reduction_factor;    /* Reduction factor (default: 4) */
    int32_t min_resource;       /* Minimum resource per trial */
    int32_t max_resource;       /* Maximum resource per trial */
    int32_t grace_period;       /* Grace period before pruning */
} hala_asha_config_t;

typedef enum {
    HALA_ASHA_RUNNING,
    HALA_ASHA_PAUSED,
    HALA_ASHA_STOPPED,
    HALA_ASHA_COMPLETED
} hala_asha_trial_state_t;

typedef struct {
    int32_t trial_id;
    hala_asha_trial_state_t state;
    int32_t current_rung;
    int32_t resource_used;
    double best_score;
    double* scores_history;
    int32_t n_scores;
} hala_asha_trial_info_t;

typedef struct {
    hala_hp_space_t* space;
    hala_asha_config_t config;
    hala_asha_trial_info_t* trials;
    int32_t n_trials;
    int32_t capacity;
    int32_t* rung_thresholds;
    double* rung_cutoffs;
} hala_asha_optimizer_t;

HALA_EXPORT hala_asha_optimizer_t* hala_asha_create(
    hala_hp_space_t* space,
    const hala_asha_config_t* config);

HALA_EXPORT hala_hp_trial_t hala_asha_suggest(hala_asha_optimizer_t* opt);

HALA_EXPORT bool hala_asha_should_stop(
    hala_asha_optimizer_t* opt,
    int32_t trial_id,
    double score,
    int32_t resource);

HALA_EXPORT void hala_asha_free(hala_asha_optimizer_t* opt);

/* ═══════════════════════════════════════════════════════════════════════════
 * 4. PBT (Population Based Training)
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t population_size;    /* Population size */
    double exploit_fraction;    /* Fraction to exploit (default: 0.2) */
    double explore_fraction;    /* Fraction to explore (default: 0.2) */
    int32_t ready_interval;     /* Steps between exploit/explore */
    double perturbation_factor; /* Perturbation magnitude (default: 1.2) */
} hala_pbt_config_t;

typedef struct {
    int32_t member_id;
    double* hyperparams;
    double score;
    int32_t steps;
    bool is_alive;
} hala_pbt_member_t;

typedef struct {
    hala_hp_space_t* space;
    hala_pbt_config_t config;
    hala_pbt_member_t* population;
    int32_t generation;
} hala_pbt_optimizer_t;

HALA_EXPORT hala_pbt_optimizer_t* hala_pbt_create(
    hala_hp_space_t* space,
    const hala_pbt_config_t* config);

HALA_EXPORT void hala_pbt_step(
    hala_pbt_optimizer_t* opt,
    int32_t member_id,
    double score);

HALA_EXPORT double* hala_pbt_get_hyperparams(
    hala_pbt_optimizer_t* opt,
    int32_t member_id);

HALA_EXPORT void hala_pbt_free(hala_pbt_optimizer_t* opt);

/* ═══════════════════════════════════════════════════════════════════════════
 * 5. TPE (Tree-structured Parzen Estimator)
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t n_startup_trials;   /* Random trials before TPE */
    int32_t n_ei_candidates;    /* EI candidates per iteration */
    double gamma;               /* Quantile for good/bad split (default: 0.25) */
    int32_t n_kde_samples;      /* Samples for KDE */
    double prior_weight;        /* Prior weight for KDE */
} hala_tpe_config_t;

typedef struct {
    double* observations;       /* Observed values */
    int32_t n_observations;
    double bandwidth;           /* KDE bandwidth */
} hala_tpe_kde_t;

typedef struct {
    hala_hp_space_t* space;
    hala_tpe_config_t config;
    hala_hp_trial_t* trials;
    int32_t n_trials;
    int32_t capacity;
    hala_tpe_kde_t* good_kdes;  /* KDEs for good trials */
    hala_tpe_kde_t* bad_kdes;   /* KDEs for bad trials */
} hala_tpe_optimizer_t;

HALA_EXPORT hala_tpe_optimizer_t* hala_tpe_create(
    hala_hp_space_t* space,
    const hala_tpe_config_t* config);

HALA_EXPORT hala_hp_trial_t hala_tpe_suggest(hala_tpe_optimizer_t* opt);

HALA_EXPORT void hala_tpe_report(
    hala_tpe_optimizer_t* opt,
    const hala_hp_trial_t* trial);

HALA_EXPORT void hala_tpe_free(hala_tpe_optimizer_t* opt);

/* ═══════════════════════════════════════════════════════════════════════════
 * 6. Multi-Objective Optimization - NSGA-II
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    double* objectives;         /* Multiple objective values */
    int32_t n_objectives;
    int32_t rank;               /* Pareto rank */
    double crowding_distance;   /* Crowding distance */
    double* params;             /* Parameter values */
} hala_mo_solution_t;

typedef struct {
    int32_t population_size;
    int32_t n_generations;
    double crossover_prob;      /* Crossover probability */
    double mutation_prob;       /* Mutation probability */
    double mutation_eta;        /* Mutation distribution index */
    double crossover_eta;       /* Crossover distribution index */
} hala_nsga2_config_t;

typedef struct {
    hala_hp_space_t* space;
    hala_nsga2_config_t config;
    hala_mo_solution_t* population;
    hala_mo_solution_t* offspring;
    hala_mo_solution_t* pareto_front;
    int32_t n_pareto;
    int32_t generation;
} hala_nsga2_optimizer_t;

HALA_EXPORT hala_nsga2_optimizer_t* hala_nsga2_create(
    hala_hp_space_t* space,
    int32_t n_objectives,
    const hala_nsga2_config_t* config);

HALA_EXPORT void hala_nsga2_evolve(hala_nsga2_optimizer_t* opt);

HALA_EXPORT hala_mo_solution_t* hala_nsga2_get_pareto_front(
    hala_nsga2_optimizer_t* opt,
    int32_t* n_solutions);

HALA_EXPORT double hala_nsga2_hypervolume(
    const hala_mo_solution_t* solutions,
    int32_t n_solutions,
    const double* reference_point);

HALA_EXPORT void hala_nsga2_free(hala_nsga2_optimizer_t* opt);

/* ═══════════════════════════════════════════════════════════════════════════
 * 7. Multi-Objective Optimization - MOEA/D
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t population_size;
    int32_t n_neighbors;        /* Neighborhood size */
    double crossover_prob;
    double mutation_prob;
    int32_t n_generations;
    double delta;               /* Probability of mating from neighbors */
    int32_t nr;                 /* Max replacements per generation */
} hala_moead_config_t;

typedef struct {
    hala_hp_space_t* space;
    hala_moead_config_t config;
    double** weight_vectors;    /* Decomposition weight vectors */
    hala_mo_solution_t* population;
    int32_t** neighbors;        /* Neighbor indices */
    double* ideal_point;        /* Ideal point */
    int32_t generation;
} hala_moead_optimizer_t;

HALA_EXPORT hala_moead_optimizer_t* hala_moead_create(
    hala_hp_space_t* space,
    int32_t n_objectives,
    const hala_moead_config_t* config);

HALA_EXPORT void hala_moead_evolve(hala_moead_optimizer_t* opt);

HALA_EXPORT void hala_moead_free(hala_moead_optimizer_t* opt);

/* ═══════════════════════════════════════════════════════════════════════════
 * 8. Early Stopping Strategies
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_STOP_MEDIAN,           /* Median stopping rule */
    HALA_STOP_CURVE_FITTING,    /* Learning curve extrapolation */
    HALA_STOP_PERFORMANCE_PRED, /* Performance prediction */
    HALA_STOP_THRESHOLD         /* Simple threshold */
} hala_early_stop_type_t;

typedef struct {
    hala_early_stop_type_t type;
    int32_t min_steps;          /* Minimum steps before stopping */
    double percentile;          /* Percentile for median stopping */
    int32_t warmup_steps;       /* Warmup steps */
    double threshold;           /* Threshold for stopping */
} hala_early_stop_config_t;

typedef struct {
    double* history;            /* Performance history */
    int32_t n_history;
    int32_t capacity;
    double* all_histories;      /* All trials' histories */
    int32_t n_trials;
} hala_early_stop_state_t;

HALA_EXPORT hala_early_stop_state_t* hala_early_stop_create(
    const hala_early_stop_config_t* config);

HALA_EXPORT bool hala_early_stop_should_stop(
    hala_early_stop_state_t* state,
    const hala_early_stop_config_t* config,
    double current_score,
    int32_t step);

HALA_EXPORT void hala_early_stop_free(hala_early_stop_state_t* state);

/* Learning curve extrapolation */
HALA_EXPORT double hala_predict_final_score(
    const double* scores,
    int32_t n_scores,
    int32_t target_step);

/* ═══════════════════════════════════════════════════════════════════════════
 * 9. Distributed Optimization
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int32_t n_workers;          /* Number of parallel workers */
    int32_t max_pending;        /* Max pending evaluations */
    bool async_mode;            /* Asynchronous updates */
    int32_t batch_size;         /* Batch size for parallel eval */
} hala_distributed_config_t;

typedef enum {
    HALA_TRIAL_PENDING,
    HALA_TRIAL_RUNNING,
    HALA_TRIAL_COMPLETED,
    HALA_TRIAL_FAILED
} hala_trial_status_t;

typedef struct {
    int32_t trial_id;
    hala_trial_status_t status;
    hala_hp_trial_t trial;
    int32_t worker_id;
    double start_time;
} hala_distributed_trial_t;

typedef struct {
    hala_distributed_config_t config;
    hala_distributed_trial_t* trials;
    int32_t n_trials;
    int32_t capacity;
    int32_t n_pending;
    int32_t n_completed;
    void* base_optimizer;       /* Underlying optimizer */
} hala_distributed_optimizer_t;

HALA_EXPORT hala_distributed_optimizer_t* hala_distributed_create(
    void* base_optimizer,
    const hala_distributed_config_t* config);

HALA_EXPORT hala_hp_trial_t* hala_distributed_suggest_batch(
    hala_distributed_optimizer_t* opt,
    int32_t* n_trials);

HALA_EXPORT void hala_distributed_report_async(
    hala_distributed_optimizer_t* opt,
    int32_t trial_id,
    double score);

HALA_EXPORT void hala_distributed_free(hala_distributed_optimizer_t* opt);

/* ═══════════════════════════════════════════════════════════════════════════
 * 10. Hyperparameter Space Utilities
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_hp_space_t* hala_hp_space_create(int32_t n_params);

HALA_EXPORT void hala_hp_space_add_continuous(
    hala_hp_space_t* space,
    int32_t idx,
    const char* name,
    double lower,
    double upper,
    bool log_scale);

HALA_EXPORT void hala_hp_space_add_integer(
    hala_hp_space_t* space,
    int32_t idx,
    const char* name,
    int32_t lower,
    int32_t upper);

HALA_EXPORT void hala_hp_space_add_categorical(
    hala_hp_space_t* space,
    int32_t idx,
    const char* name,
    const char** categories,
    int32_t n_categories);

HALA_EXPORT void hala_hp_space_free(hala_hp_space_t* space);

HALA_EXPORT double hala_hp_sample_param(
    const hala_hp_param_t* param,
    uint64_t* rng_state);

/* ═══════════════════════════════════════════════════════════════════════════
 * 11. Application-Specific Helpers
 * ═══════════════════════════════════════════════════════════════════════════ */

/* Neural Architecture Search */
typedef struct {
    int32_t n_layers;
    int32_t* layer_types;       /* Layer type indices */
    int32_t* layer_sizes;       /* Units per layer */
    double dropout_rate;
    double learning_rate;
} hala_nas_config_t;

HALA_EXPORT hala_hp_space_t* hala_create_nas_space(
    int32_t min_layers,
    int32_t max_layers,
    int32_t min_units,
    int32_t max_units);

/* Learning Rate Scheduling */
typedef struct {
    double initial_lr;
    double final_lr;
    int32_t warmup_steps;
    int32_t total_steps;
    const char* schedule_type;  /* "cosine", "linear", "exponential" */
} hala_lr_schedule_config_t;

HALA_EXPORT hala_hp_space_t* hala_create_lr_schedule_space(void);

HALA_EXPORT double hala_compute_lr(
    const hala_lr_schedule_config_t* config,
    int32_t step);

/* Regularization Parameters */
HALA_EXPORT hala_hp_space_t* hala_create_regularization_space(void);

/* Data Augmentation */
HALA_EXPORT hala_hp_space_t* hala_create_augmentation_space(void);

#ifdef __cplusplus
}
#endif

#endif /* HALA_HYPERPARAMETER_OPTIM_H */
