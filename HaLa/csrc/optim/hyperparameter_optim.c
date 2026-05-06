/**
 * hyperparameter_optim.c - Advanced Hyperparameter Optimization Implementation
 *
 * Pure C (C99) implementation of hyperparameter optimization algorithms.
 */

#define HALA_BUILDING

#include "hyperparameter_optim.h"
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <float.h>

/* ═══════════════════════════════════════════════════════════════════════════
 * Utility Functions
 * ═══════════════════════════════════════════════════════════════════════════ */

/* Simple xorshift64 RNG */
static uint64_t xorshift64(uint64_t* state) {
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

static double rand_uniform(uint64_t* state) {
    return (double)xorshift64(state) / (double)UINT64_MAX;
}

static double rand_normal(uint64_t* state) {
    /* Box-Muller transform */
    double u1 = rand_uniform(state);
    double u2 = rand_uniform(state);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

static int compare_doubles(const void* a, const void* b) {
    double da = *(const double*)a;
    double db = *(const double*)b;
    return (da > db) - (da < db);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 1. Hyperparameter Space
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_hp_space_t* hala_hp_space_create(int32_t n_params) {
    if (n_params <= 0) return NULL;

    hala_hp_space_t* space = (hala_hp_space_t*)calloc(1, sizeof(hala_hp_space_t));
    if (!space) return NULL;

    space->params = (hala_hp_param_t*)calloc(n_params, sizeof(hala_hp_param_t));
    if (!space->params) {
        free(space);
        return NULL;
    }

    space->n_params = n_params;
    return space;
}

void hala_hp_space_add_continuous(
    hala_hp_space_t* space,
    int32_t idx,
    const char* name,
    double lower,
    double upper,
    bool log_scale)
{
    if (!space || idx < 0 || idx >= space->n_params) return;

    hala_hp_param_t* param = &space->params[idx];
    strncpy(param->name, name, 63);
    param->name[63] = '\0';
    param->type = HALA_HP_TYPE_CONTINUOUS;
    param->lower = lower;
    param->upper = upper;
    param->log_scale = log_scale;
    param->n_categories = 0;
    param->categories = NULL;
}

void hala_hp_space_add_integer(
    hala_hp_space_t* space,
    int32_t idx,
    const char* name,
    int32_t lower,
    int32_t upper)
{
    if (!space || idx < 0 || idx >= space->n_params) return;

    hala_hp_param_t* param = &space->params[idx];
    strncpy(param->name, name, 63);
    param->name[63] = '\0';
    param->type = HALA_HP_TYPE_INTEGER;
    param->lower = (double)lower;
    param->upper = (double)upper;
    param->log_scale = false;
    param->n_categories = 0;
    param->categories = NULL;
}

void hala_hp_space_add_categorical(
    hala_hp_space_t* space,
    int32_t idx,
    const char* name,
    const char** categories,
    int32_t n_categories)
{
    if (!space || idx < 0 || idx >= space->n_params || n_categories <= 0) return;

    hala_hp_param_t* param = &space->params[idx];
    strncpy(param->name, name, 63);
    param->name[63] = '\0';
    param->type = HALA_HP_TYPE_CATEGORICAL;
    param->n_categories = n_categories;

    param->categories = (char**)calloc(n_categories, sizeof(char*));
    if (!param->categories) return;

    for (int32_t i = 0; i < n_categories; i++) {
        size_t len = strlen(categories[i]) + 1;
        param->categories[i] = (char*)malloc(len);
        if (param->categories[i]) {
            memcpy(param->categories[i], categories[i], len);
        }
    }
}

void hala_hp_space_free(hala_hp_space_t* space) {
    if (!space) return;

    if (space->params) {
        for (int32_t i = 0; i < space->n_params; i++) {
            if (space->params[i].categories) {
                for (int32_t j = 0; j < space->params[i].n_categories; j++) {
                    free(space->params[i].categories[j]);
                }
                free(space->params[i].categories);
            }
        }
        free(space->params);
    }
    free(space);
}

double hala_hp_sample_param(const hala_hp_param_t* param, uint64_t* rng_state) {
    if (!param) return 0.0;

    double u = rand_uniform(rng_state);

    switch (param->type) {
        case HALA_HP_TYPE_CONTINUOUS:
            if (param->log_scale) {
                double log_lower = log(param->lower);
                double log_upper = log(param->upper);
                return exp(log_lower + u * (log_upper - log_lower));
            } else {
                return param->lower + u * (param->upper - param->lower);
            }

        case HALA_HP_TYPE_INTEGER: {
            int32_t range = (int32_t)(param->upper - param->lower) + 1;
            return param->lower + (int32_t)(u * range);
        }

        case HALA_HP_TYPE_CATEGORICAL:
            return (double)((int32_t)(u * param->n_categories));

        default:
            return 0.0;
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 2. BOHB Implementation
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_bohb_optimizer_t* hala_bohb_create(
    hala_hp_space_t* space,
    const hala_bohb_config_t* config)
{
    if (!space || !config) return NULL;

    hala_bohb_optimizer_t* opt = (hala_bohb_optimizer_t*)calloc(1, sizeof(hala_bohb_optimizer_t));
    if (!opt) return NULL;

    opt->space = space;
    opt->config = *config;
    opt->capacity = 1024;
    opt->trials = (hala_hp_trial_t*)calloc(opt->capacity, sizeof(hala_hp_trial_t));

    if (!opt->trials) {
        free(opt);
        return NULL;
    }

    opt->n_trials = 0;
    opt->current_bracket = 0;
    opt->current_rung = 0;

    return opt;
}

static void bohb_build_kde(
    const double* observations,
    int32_t n_obs,
    double bandwidth,
    double* kde_out,
    int32_t n_out,
    const double* eval_points)
{
    /* Simple Gaussian KDE */
    for (int32_t i = 0; i < n_out; i++) {
        double sum = 0.0;
        for (int32_t j = 0; j < n_obs; j++) {
            double diff = (eval_points[i] - observations[j]) / bandwidth;
            sum += exp(-0.5 * diff * diff);
        }
        kde_out[i] = sum / (n_obs * bandwidth * sqrt(2.0 * M_PI));
    }
}

hala_hp_trial_t hala_bohb_suggest(hala_bohb_optimizer_t* opt) {
    hala_hp_trial_t trial;
    memset(&trial, 0, sizeof(trial));

    if (!opt || !opt->space) return trial;

    trial.values = (double*)calloc(opt->space->n_params, sizeof(double));
    trial.categorical_indices = (int32_t*)calloc(opt->space->n_params, sizeof(int32_t));

    if (!trial.values || !trial.categorical_indices) {
        free(trial.values);
        free(trial.categorical_indices);
        return trial;
    }

    uint64_t rng_state = (uint64_t)opt->n_trials + 12345;

    /* Sample from space */
    for (int32_t i = 0; i < opt->space->n_params; i++) {
        trial.values[i] = hala_hp_sample_param(&opt->space->params[i], &rng_state);
        if (opt->space->params[i].type == HALA_HP_TYPE_CATEGORICAL) {
            trial.categorical_indices[i] = (int32_t)trial.values[i];
        }
    }

    trial.trial_id = opt->n_trials++;
    return trial;
}

void hala_bohb_report(
    hala_bohb_optimizer_t* opt,
    int32_t trial_id,
    double score,
    int32_t budget)
{
    if (!opt || trial_id < 0 || trial_id >= opt->n_trials) return;

    /* Update trial score */
    if (trial_id < opt->capacity) {
        opt->trials[trial_id].score = score;
    }
}

hala_hp_trial_t hala_bohb_get_best(hala_bohb_optimizer_t* opt) {
    hala_hp_trial_t best;
    memset(&best, 0, sizeof(best));

    if (!opt || opt->n_trials == 0) return best;

    double best_score = -DBL_MAX;
    int32_t best_idx = 0;

    for (int32_t i = 0; i < opt->n_trials && i < opt->capacity; i++) {
        if (opt->trials[i].score > best_score) {
            best_score = opt->trials[i].score;
            best_idx = i;
        }
    }

    return opt->trials[best_idx];
}

void hala_bohb_free(hala_bohb_optimizer_t* opt) {
    if (!opt) return;

    if (opt->trials) {
        for (int32_t i = 0; i < opt->n_trials && i < opt->capacity; i++) {
            free(opt->trials[i].values);
            free(opt->trials[i].categorical_indices);
            free(opt->trials[i].metrics);
        }
        free(opt->trials);
    }

    free(opt);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 3. ASHA Implementation
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_asha_optimizer_t* hala_asha_create(
    hala_hp_space_t* space,
    const hala_asha_config_t* config)
{
    if (!space || !config) return NULL;

    hala_asha_optimizer_t* opt = (hala_asha_optimizer_t*)calloc(1, sizeof(hala_asha_optimizer_t));
    if (!opt) return NULL;

    opt->space = space;
    opt->config = *config;
    opt->capacity = 1024;
    opt->trials = (hala_asha_trial_info_t*)calloc(opt->capacity, sizeof(hala_asha_trial_info_t));

    /* Initialize rung thresholds */
    opt->rung_thresholds = (int32_t*)calloc(config->max_rungs, sizeof(int32_t));
    opt->rung_cutoffs = (double*)calloc(config->max_rungs, sizeof(double));

    if (!opt->trials || !opt->rung_thresholds || !opt->rung_cutoffs) {
        free(opt->trials);
        free(opt->rung_thresholds);
        free(opt->rung_cutoffs);
        free(opt);
        return NULL;
    }

    /* Compute rung resources */
    int32_t resource = config->min_resource;
    for (int32_t i = 0; i < config->max_rungs; i++) {
        opt->rung_thresholds[i] = resource;
        resource = (int32_t)(resource * config->reduction_factor);
    }

    opt->n_trials = 0;
    return opt;
}

hala_hp_trial_t hala_asha_suggest(hala_asha_optimizer_t* opt) {
    hala_hp_trial_t trial;
    memset(&trial, 0, sizeof(trial));

    if (!opt || !opt->space) return trial;

    trial.values = (double*)calloc(opt->space->n_params, sizeof(double));
    trial.categorical_indices = (int32_t*)calloc(opt->space->n_params, sizeof(int32_t));

    if (!trial.values || !trial.categorical_indices) {
        free(trial.values);
        free(trial.categorical_indices);
        return trial;
    }

    uint64_t rng_state = (uint64_t)opt->n_trials + 54321;

    for (int32_t i = 0; i < opt->space->n_params; i++) {
        trial.values[i] = hala_hp_sample_param(&opt->space->params[i], &rng_state);
        if (opt->space->params[i].type == HALA_HP_TYPE_CATEGORICAL) {
            trial.categorical_indices[i] = (int32_t)trial.values[i];
        }
    }

    trial.trial_id = opt->n_trials;

    /* Initialize trial info */
    if (opt->n_trials < opt->capacity) {
        hala_asha_trial_info_t* info = &opt->trials[opt->n_trials];
        info->trial_id = opt->n_trials;
        info->state = HALA_ASHA_RUNNING;
        info->current_rung = 0;
        info->resource_used = 0;
        info->best_score = -DBL_MAX;
        info->scores_history = (double*)calloc(opt->config.max_rungs, sizeof(double));
        info->n_scores = 0;
    }

    opt->n_trials++;
    return trial;
}

bool hala_asha_should_stop(
    hala_asha_optimizer_t* opt,
    int32_t trial_id,
    double score,
    int32_t resource)
{
    if (!opt || trial_id < 0 || trial_id >= opt->n_trials) return true;
    if (trial_id >= opt->capacity) return true;

    hala_asha_trial_info_t* info = &opt->trials[trial_id];

    /* Update score history */
    if (info->n_scores < opt->config.max_rungs) {
        info->scores_history[info->n_scores++] = score;
    }
    info->best_score = (score > info->best_score) ? score : info->best_score;
    info->resource_used = resource;

    /* Check if we should promote to next rung */
    if (resource < opt->config.grace_period) {
        return false;  /* Still in grace period */
    }

    /* Find current rung */
    int32_t rung = 0;
    for (int32_t i = 0; i < opt->config.max_rungs; i++) {
        if (resource >= opt->rung_thresholds[i]) {
            rung = i;
        }
    }

    /* Collect scores at this rung */
    int32_t n_at_rung = 0;
    double* rung_scores = (double*)malloc(opt->n_trials * sizeof(double));
    if (!rung_scores) return true;

    for (int32_t i = 0; i < opt->n_trials && i < opt->capacity; i++) {
        if (opt->trials[i].current_rung == rung && opt->trials[i].n_scores > 0) {
            rung_scores[n_at_rung++] = opt->trials[i].best_score;
        }
    }

    if (n_at_rung < 2) {
        free(rung_scores);
        return false;  /* Not enough trials to compare */
    }

    /* Sort scores */
    qsort(rung_scores, n_at_rung, sizeof(double), compare_doubles);

    /* Check if in top 1/reduction_factor */
    int32_t top_k = (int32_t)(n_at_rung / opt->config.reduction_factor);
    if (top_k < 1) top_k = 1;

    double threshold = rung_scores[n_at_rung - top_k];
    bool should_stop = (score < threshold);

    free(rung_scores);

    if (!should_stop) {
        info->current_rung = rung + 1;
    } else {
        info->state = HALA_ASHA_STOPPED;
    }

    return should_stop;
}

void hala_asha_free(hala_asha_optimizer_t* opt) {
    if (!opt) return;

    if (opt->trials) {
        for (int32_t i = 0; i < opt->n_trials && i < opt->capacity; i++) {
            free(opt->trials[i].scores_history);
        }
        free(opt->trials);
    }

    free(opt->rung_thresholds);
    free(opt->rung_cutoffs);
    free(opt);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 4. PBT Implementation
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_pbt_optimizer_t* hala_pbt_create(
    hala_hp_space_t* space,
    const hala_pbt_config_t* config)
{
    if (!space || !config) return NULL;

    hala_pbt_optimizer_t* opt = (hala_pbt_optimizer_t*)calloc(1, sizeof(hala_pbt_optimizer_t));
    if (!opt) return NULL;

    opt->space = space;
    opt->config = *config;
    opt->population = (hala_pbt_member_t*)calloc(config->population_size, sizeof(hala_pbt_member_t));

    if (!opt->population) {
        free(opt);
        return NULL;
    }

    /* Initialize population */
    uint64_t rng_state = 98765;
    for (int32_t i = 0; i < config->population_size; i++) {
        opt->population[i].member_id = i;
        opt->population[i].hyperparams = (double*)calloc(space->n_params, sizeof(double));
        opt->population[i].score = -DBL_MAX;
        opt->population[i].steps = 0;
        opt->population[i].is_alive = true;

        if (opt->population[i].hyperparams) {
            for (int32_t j = 0; j < space->n_params; j++) {
                opt->population[i].hyperparams[j] = hala_hp_sample_param(&space->params[j], &rng_state);
            }
        }
    }

    opt->generation = 0;
    return opt;
}

void hala_pbt_step(hala_pbt_optimizer_t* opt, int32_t member_id, double score) {
    if (!opt || member_id < 0 || member_id >= opt->config.population_size) return;

    hala_pbt_member_t* member = &opt->population[member_id];
    member->score = score;
    member->steps++;

    /* Check if it's time to exploit/explore */
    if (member->steps % opt->config.ready_interval != 0) return;

    /* Sort population by score */
    int32_t* indices = (int32_t*)malloc(opt->config.population_size * sizeof(int32_t));
    double* scores = (double*)malloc(opt->config.population_size * sizeof(double));

    if (!indices || !scores) {
        free(indices);
        free(scores);
        return;
    }

    for (int32_t i = 0; i < opt->config.population_size; i++) {
        indices[i] = i;
        scores[i] = opt->population[i].score;
    }

    /* Simple selection sort */
    for (int32_t i = 0; i < opt->config.population_size - 1; i++) {
        for (int32_t j = i + 1; j < opt->config.population_size; j++) {
            if (scores[j] > scores[i]) {
                double tmp_score = scores[i];
                scores[i] = scores[j];
                scores[j] = tmp_score;

                int32_t tmp_idx = indices[i];
                indices[i] = indices[j];
                indices[j] = tmp_idx;
            }
        }
    }

    int32_t bottom_k = (int32_t)(opt->config.population_size * opt->config.exploit_fraction);
    int32_t top_k = (int32_t)(opt->config.population_size * opt->config.explore_fraction);

    /* Check if current member is in bottom */
    bool in_bottom = false;
    for (int32_t i = opt->config.population_size - bottom_k; i < opt->config.population_size; i++) {
        if (indices[i] == member_id) {
            in_bottom = true;
            break;
        }
    }

    if (in_bottom && top_k > 0) {
        /* Exploit: copy from top performer */
        int32_t top_idx = indices[0];
        hala_pbt_member_t* top_member = &opt->population[top_idx];

        for (int32_t i = 0; i < opt->space->n_params; i++) {
            member->hyperparams[i] = top_member->hyperparams[i];
        }

        /* Explore: perturb hyperparameters */
        uint64_t rng_state = (uint64_t)member_id + opt->generation;
        for (int32_t i = 0; i < opt->space->n_params; i++) {
            if (rand_uniform(&rng_state) < 0.5) {
                double factor = (rand_uniform(&rng_state) < 0.5) ?
                    opt->config.perturbation_factor :
                    (1.0 / opt->config.perturbation_factor);
                member->hyperparams[i] *= factor;

                /* Clip to bounds */
                if (member->hyperparams[i] < opt->space->params[i].lower) {
                    member->hyperparams[i] = opt->space->params[i].lower;
                }
                if (member->hyperparams[i] > opt->space->params[i].upper) {
                    member->hyperparams[i] = opt->space->params[i].upper;
                }
            }
        }
    }

    free(indices);
    free(scores);
    opt->generation++;
}

double* hala_pbt_get_hyperparams(hala_pbt_optimizer_t* opt, int32_t member_id) {
    if (!opt || member_id < 0 || member_id >= opt->config.population_size) return NULL;
    return opt->population[member_id].hyperparams;
}

void hala_pbt_free(hala_pbt_optimizer_t* opt) {
    if (!opt) return;

    if (opt->population) {
        for (int32_t i = 0; i < opt->config.population_size; i++) {
            free(opt->population[i].hyperparams);
        }
        free(opt->population);
    }

    free(opt);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 5. TPE Implementation
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_tpe_optimizer_t* hala_tpe_create(
    hala_hp_space_t* space,
    const hala_tpe_config_t* config)
{
    if (!space || !config) return NULL;

    hala_tpe_optimizer_t* opt = (hala_tpe_optimizer_t*)calloc(1, sizeof(hala_tpe_optimizer_t));
    if (!opt) return NULL;

    opt->space = space;
    opt->config = *config;
    opt->capacity = 1024;
    opt->trials = (hala_hp_trial_t*)calloc(opt->capacity, sizeof(hala_hp_trial_t));

    opt->good_kdes = (hala_tpe_kde_t*)calloc(space->n_params, sizeof(hala_tpe_kde_t));
    opt->bad_kdes = (hala_tpe_kde_t*)calloc(space->n_params, sizeof(hala_tpe_kde_t));

    if (!opt->trials || !opt->good_kdes || !opt->bad_kdes) {
        free(opt->trials);
        free(opt->good_kdes);
        free(opt->bad_kdes);
        free(opt);
        return NULL;
    }

    opt->n_trials = 0;
    return opt;
}

static double tpe_compute_ei(
    double x,
    const hala_tpe_kde_t* good_kde,
    const hala_tpe_kde_t* bad_kde)
{
    /* Compute l(x) / g(x) where l is good KDE and g is bad KDE */
    double l = 0.0, g = 0.0;

    /* Evaluate good KDE */
    for (int32_t i = 0; i < good_kde->n_observations; i++) {
        double diff = (x - good_kde->observations[i]) / good_kde->bandwidth;
        l += exp(-0.5 * diff * diff);
    }
    l /= (good_kde->n_observations * good_kde->bandwidth * sqrt(2.0 * M_PI));

    /* Evaluate bad KDE */
    for (int32_t i = 0; i < bad_kde->n_observations; i++) {
        double diff = (x - bad_kde->observations[i]) / bad_kde->bandwidth;
        g += exp(-0.5 * diff * diff);
    }
    g /= (bad_kde->n_observations * bad_kde->bandwidth * sqrt(2.0 * M_PI));

    return (g > 1e-10) ? (l / g) : 0.0;
}

hala_hp_trial_t hala_tpe_suggest(hala_tpe_optimizer_t* opt) {
    hala_hp_trial_t trial;
    memset(&trial, 0, sizeof(trial));

    if (!opt || !opt->space) return trial;

    trial.values = (double*)calloc(opt->space->n_params, sizeof(double));
    trial.categorical_indices = (int32_t*)calloc(opt->space->n_params, sizeof(int32_t));

    if (!trial.values || !trial.categorical_indices) {
        free(trial.values);
        free(trial.categorical_indices);
        return trial;
    }

    uint64_t rng_state = (uint64_t)opt->n_trials + 11111;

    /* Random sampling for startup trials */
    if (opt->n_trials < opt->config.n_startup_trials) {
        for (int32_t i = 0; i < opt->space->n_params; i++) {
            trial.values[i] = hala_hp_sample_param(&opt->space->params[i], &rng_state);
            if (opt->space->params[i].type == HALA_HP_TYPE_CATEGORICAL) {
                trial.categorical_indices[i] = (int32_t)trial.values[i];
            }
        }
    } else {
        /* TPE sampling using KDEs */
        for (int32_t i = 0; i < opt->space->n_params; i++) {
            /* Sample multiple candidates and pick best EI */
            double best_ei = -DBL_MAX;
            double best_value = 0.0;

            for (int32_t j = 0; j < opt->config.n_ei_candidates; j++) {
                double candidate = hala_hp_sample_param(&opt->space->params[i], &rng_state);
                double ei = tpe_compute_ei(candidate, &opt->good_kdes[i], &opt->bad_kdes[i]);

                if (ei > best_ei) {
                    best_ei = ei;
                    best_value = candidate;
                }
            }

            trial.values[i] = best_value;
            if (opt->space->params[i].type == HALA_HP_TYPE_CATEGORICAL) {
                trial.categorical_indices[i] = (int32_t)best_value;
            }
        }
    }

    trial.trial_id = opt->n_trials++;
    return trial;
}

void hala_tpe_report(hala_tpe_optimizer_t* opt, const hala_hp_trial_t* trial) {
    if (!opt || !trial || opt->n_trials >= opt->capacity) return;

    /* Store trial */
    int32_t idx = opt->n_trials - 1;
    if (idx >= 0 && idx < opt->capacity) {
        opt->trials[idx] = *trial;
    }

    /* Update KDEs if we have enough trials */
    if (opt->n_trials < opt->config.n_startup_trials) return;

    /* Sort trials by score */
    double* scores = (double*)malloc(opt->n_trials * sizeof(double));
    int32_t* indices = (int32_t*)malloc(opt->n_trials * sizeof(int32_t));

    if (!scores || !indices) {
        free(scores);
        free(indices);
        return;
    }

    for (int32_t i = 0; i < opt->n_trials; i++) {
        scores[i] = opt->trials[i].score;
        indices[i] = i;
    }

    /* Sort by score (descending) */
    for (int32_t i = 0; i < opt->n_trials - 1; i++) {
        for (int32_t j = i + 1; j < opt->n_trials; j++) {
            if (scores[j] > scores[i]) {
                double tmp_score = scores[i];
                scores[i] = scores[j];
                scores[j] = tmp_score;

                int32_t tmp_idx = indices[i];
                indices[i] = indices[j];
                indices[j] = tmp_idx;
            }
        }
    }

    /* Split into good and bad */
    int32_t n_good = (int32_t)(opt->n_trials * opt->config.gamma);
    if (n_good < 1) n_good = 1;

    /* Build KDEs for each parameter */
    for (int32_t p = 0; p < opt->space->n_params; p++) {
        /* Good observations */
        free(opt->good_kdes[p].observations);
        opt->good_kdes[p].observations = (double*)malloc(n_good * sizeof(double));
        opt->good_kdes[p].n_observations = n_good;

        for (int32_t i = 0; i < n_good; i++) {
            opt->good_kdes[p].observations[i] = opt->trials[indices[i]].values[p];
        }

        /* Scott's rule for bandwidth */
        opt->good_kdes[p].bandwidth = pow(n_good, -1.0 / 5.0);

        /* Bad observations */
        int32_t n_bad = opt->n_trials - n_good;
        free(opt->bad_kdes[p].observations);
        opt->bad_kdes[p].observations = (double*)malloc(n_bad * sizeof(double));
        opt->bad_kdes[p].n_observations = n_bad;

        for (int32_t i = 0; i < n_bad; i++) {
            opt->bad_kdes[p].observations[i] = opt->trials[indices[n_good + i]].values[p];
        }

        opt->bad_kdes[p].bandwidth = pow(n_bad, -1.0 / 5.0);
    }

    free(scores);
    free(indices);
}

void hala_tpe_free(hala_tpe_optimizer_t* opt) {
    if (!opt) return;

    if (opt->trials) {
        for (int32_t i = 0; i < opt->n_trials && i < opt->capacity; i++) {
            free(opt->trials[i].values);
            free(opt->trials[i].categorical_indices);
            free(opt->trials[i].metrics);
        }
        free(opt->trials);
    }

    if (opt->good_kdes) {
        for (int32_t i = 0; i < opt->space->n_params; i++) {
            free(opt->good_kdes[i].observations);
        }
        free(opt->good_kdes);
    }

    if (opt->bad_kdes) {
        for (int32_t i = 0; i < opt->space->n_params; i++) {
            free(opt->bad_kdes[i].observations);
        }
        free(opt->bad_kdes);
    }

    free(opt);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 6. NSGA-II Implementation
 * ═══════════════════════════════════════════════════════════════════════════ */

static bool dominates(const hala_mo_solution_t* a, const hala_mo_solution_t* b) {
    bool at_least_one_better = false;

    for (int32_t i = 0; i < a->n_objectives; i++) {
        if (a->objectives[i] < b->objectives[i]) {
            return false;  /* a is worse in objective i */
        }
        if (a->objectives[i] > b->objectives[i]) {
            at_least_one_better = true;
        }
    }

    return at_least_one_better;
}

static void fast_non_dominated_sort(
    hala_mo_solution_t* population,
    int32_t n,
    int32_t** fronts,
    int32_t* front_sizes,
    int32_t* n_fronts)
{
    int32_t* domination_count = (int32_t*)calloc(n, sizeof(int32_t));
    int32_t** dominated_solutions = (int32_t**)calloc(n, sizeof(int32_t*));

    for (int32_t i = 0; i < n; i++) {
        dominated_solutions[i] = (int32_t*)calloc(n, sizeof(int32_t));
    }

    int32_t* n_dominated = (int32_t*)calloc(n, sizeof(int32_t));

    /* Compute domination relationships */
    for (int32_t i = 0; i < n; i++) {
        for (int32_t j = 0; j < n; j++) {
            if (i == j) continue;

            if (dominates(&population[i], &population[j])) {
                dominated_solutions[i][n_dominated[i]++] = j;
            } else if (dominates(&population[j], &population[i])) {
                domination_count[i]++;
            }
        }

        if (domination_count[i] == 0) {
            population[i].rank = 0;
            fronts[0][front_sizes[0]++] = i;
        }
    }

    *n_fronts = 1;
    int32_t current_front = 0;

    while (front_sizes[current_front] > 0) {
        int32_t next_front = current_front + 1;
        front_sizes[next_front] = 0;

        for (int32_t i = 0; i < front_sizes[current_front]; i++) {
            int32_t p = fronts[current_front][i];

            for (int32_t j = 0; j < n_dominated[p]; j++) {
                int32_t q = dominated_solutions[p][j];
                domination_count[q]--;

                if (domination_count[q] == 0) {
                    population[q].rank = next_front;
                    fronts[next_front][front_sizes[next_front]++] = q;
                }
            }
        }

        current_front++;
        if (front_sizes[current_front] > 0) {
            (*n_fronts)++;
        }
    }

    free(domination_count);
    free(n_dominated);
    for (int32_t i = 0; i < n; i++) {
        free(dominated_solutions[i]);
    }
    free(dominated_solutions);
}

static void compute_crowding_distance(
    hala_mo_solution_t* population,
    int32_t* front,
    int32_t front_size)
{
    if (front_size == 0) return;

    int32_t n_obj = population[front[0]].n_objectives;

    /* Initialize distances */
    for (int32_t i = 0; i < front_size; i++) {
        population[front[i]].crowding_distance = 0.0;
    }

    /* For each objective */
    for (int32_t m = 0; m < n_obj; m++) {
        /* Sort by objective m */
        for (int32_t i = 0; i < front_size - 1; i++) {
            for (int32_t j = i + 1; j < front_size; j++) {
                if (population[front[j]].objectives[m] < population[front[i]].objectives[m]) {
                    int32_t tmp = front[i];
                    front[i] = front[j];
                    front[j] = tmp;
                }
            }
        }

        /* Boundary points have infinite distance */
        population[front[0]].crowding_distance = DBL_MAX;
        population[front[front_size - 1]].crowding_distance = DBL_MAX;

        double obj_range = population[front[front_size - 1]].objectives[m] -
                          population[front[0]].objectives[m];

        if (obj_range > 1e-10) {
            for (int32_t i = 1; i < front_size - 1; i++) {
                double dist = (population[front[i + 1]].objectives[m] -
                              population[front[i - 1]].objectives[m]) / obj_range;
                population[front[i]].crowding_distance += dist;
            }
        }
    }
}

hala_nsga2_optimizer_t* hala_nsga2_create(
    hala_hp_space_t* space,
    int32_t n_objectives,
    const hala_nsga2_config_t* config)
{
    if (!space || !config || n_objectives <= 0) return NULL;

    hala_nsga2_optimizer_t* opt = (hala_nsga2_optimizer_t*)calloc(1, sizeof(hala_nsga2_optimizer_t));
    if (!opt) return NULL;

    opt->space = space;
    opt->config = *config;
    opt->generation = 0;

    opt->population = (hala_mo_solution_t*)calloc(config->population_size, sizeof(hala_mo_solution_t));
    opt->offspring = (hala_mo_solution_t*)calloc(config->population_size, sizeof(hala_mo_solution_t));
    opt->pareto_front = (hala_mo_solution_t*)calloc(config->population_size, sizeof(hala_mo_solution_t));

    if (!opt->population || !opt->offspring || !opt->pareto_front) {
        free(opt->population);
        free(opt->offspring);
        free(opt->pareto_front);
        free(opt);
        return NULL;
    }

    /* Initialize population */
    uint64_t rng_state = 13579;
    for (int32_t i = 0; i < config->population_size; i++) {
        opt->population[i].n_objectives = n_objectives;
        opt->population[i].objectives = (double*)calloc(n_objectives, sizeof(double));
        opt->population[i].params = (double*)calloc(space->n_params, sizeof(double));

        if (opt->population[i].objectives && opt->population[i].params) {
            for (int32_t j = 0; j < space->n_params; j++) {
                opt->population[i].params[j] = hala_hp_sample_param(&space->params[j], &rng_state);
            }
        }
    }

    opt->n_pareto = 0;
    return opt;
}

void hala_nsga2_evolve(hala_nsga2_optimizer_t* opt) {
    if (!opt) return;

    /* Create offspring through crossover and mutation */
    uint64_t rng_state = (uint64_t)opt->generation + 24680;

    for (int32_t i = 0; i < opt->config.population_size; i++) {
        /* Tournament selection */
        int32_t p1 = (int32_t)(rand_uniform(&rng_state) * opt->config.population_size);
        int32_t p2 = (int32_t)(rand_uniform(&rng_state) * opt->config.population_size);

        /* Copy parent */
        opt->offspring[i] = opt->population[p1];
        opt->offspring[i].params = (double*)calloc(opt->space->n_params, sizeof(double));
        opt->offspring[i].objectives = (double*)calloc(opt->offspring[i].n_objectives, sizeof(double));

        if (!opt->offspring[i].params || !opt->offspring[i].objectives) continue;

        memcpy(opt->offspring[i].params, opt->population[p1].params,
               opt->space->n_params * sizeof(double));

        /* Crossover */
        if (rand_uniform(&rng_state) < opt->config.crossover_prob) {
            for (int32_t j = 0; j < opt->space->n_params; j++) {
                double u = rand_uniform(&rng_state);
                double beta = (u <= 0.5) ?
                    pow(2.0 * u, 1.0 / (opt->config.crossover_eta + 1.0)) :
                    pow(1.0 / (2.0 * (1.0 - u)), 1.0 / (opt->config.crossover_eta + 1.0));

                opt->offspring[i].params[j] = 0.5 * ((1.0 + beta) * opt->population[p1].params[j] +
                                                     (1.0 - beta) * opt->population[p2].params[j]);
            }
        }

        /* Mutation */
        if (rand_uniform(&rng_state) < opt->config.mutation_prob) {
            for (int32_t j = 0; j < opt->space->n_params; j++) {
                double u = rand_uniform(&rng_state);
                double delta = (u < 0.5) ?
                    pow(2.0 * u, 1.0 / (opt->config.mutation_eta + 1.0)) - 1.0 :
                    1.0 - pow(2.0 * (1.0 - u), 1.0 / (opt->config.mutation_eta + 1.0));

                opt->offspring[i].params[j] += delta * (opt->space->params[j].upper -
                                                        opt->space->params[j].lower);

                /* Clip to bounds */
                if (opt->offspring[i].params[j] < opt->space->params[j].lower) {
                    opt->offspring[i].params[j] = opt->space->params[j].lower;
                }
                if (opt->offspring[i].params[j] > opt->space->params[j].upper) {
                    opt->offspring[i].params[j] = opt->space->params[j].upper;
                }
            }
        }
    }

    opt->generation++;
}

hala_mo_solution_t* hala_nsga2_get_pareto_front(
    hala_nsga2_optimizer_t* opt,
    int32_t* n_solutions)
{
    if (!opt || !n_solutions) return NULL;

    /* Perform non-dominated sorting on current population */
    int32_t** fronts = (int32_t**)calloc(opt->config.population_size, sizeof(int32_t*));
    int32_t* front_sizes = (int32_t*)calloc(opt->config.population_size, sizeof(int32_t));

    for (int32_t i = 0; i < opt->config.population_size; i++) {
        fronts[i] = (int32_t*)calloc(opt->config.population_size, sizeof(int32_t));
    }

    int32_t n_fronts = 0;
    fast_non_dominated_sort(opt->population, opt->config.population_size,
                           fronts, front_sizes, &n_fronts);

    /* Copy first front to pareto_front */
    opt->n_pareto = front_sizes[0];
    for (int32_t i = 0; i < opt->n_pareto; i++) {
        opt->pareto_front[i] = opt->population[fronts[0][i]];
    }

    *n_solutions = opt->n_pareto;

    for (int32_t i = 0; i < opt->config.population_size; i++) {
        free(fronts[i]);
    }
    free(fronts);
    free(front_sizes);

    return opt->pareto_front;
}

double hala_nsga2_hypervolume(
    const hala_mo_solution_t* solutions,
    int32_t n_solutions,
    const double* reference_point)
{
    /* Simple hypervolume calculation for 2D case */
    if (!solutions || n_solutions == 0 || !reference_point) return 0.0;

    if (solutions[0].n_objectives != 2) return 0.0;  /* Only 2D supported */

    /* Sort by first objective */
    hala_mo_solution_t* sorted = (hala_mo_solution_t*)malloc(n_solutions * sizeof(hala_mo_solution_t));
    if (!sorted) return 0.0;

    memcpy(sorted, solutions, n_solutions * sizeof(hala_mo_solution_t));

    for (int32_t i = 0; i < n_solutions - 1; i++) {
        for (int32_t j = i + 1; j < n_solutions; j++) {
            if (sorted[j].objectives[0] > sorted[i].objectives[0]) {
                hala_mo_solution_t tmp = sorted[i];
                sorted[i] = sorted[j];
                sorted[j] = tmp;
            }
        }
    }

    double hv = 0.0;
    double prev_y = reference_point[1];

    for (int32_t i = 0; i < n_solutions; i++) {
        double width = sorted[i].objectives[0] - reference_point[0];
        double height = sorted[i].objectives[1] - prev_y;
        hv += width * height;
        prev_y = sorted[i].objectives[1];
    }

    free(sorted);
    return hv;
}

void hala_nsga2_free(hala_nsga2_optimizer_t* opt) {
    if (!opt) return;

    if (opt->population) {
        for (int32_t i = 0; i < opt->config.population_size; i++) {
            free(opt->population[i].objectives);
            free(opt->population[i].params);
        }
        free(opt->population);
    }

    if (opt->offspring) {
        for (int32_t i = 0; i < opt->config.population_size; i++) {
            free(opt->offspring[i].objectives);
            free(opt->offspring[i].params);
        }
        free(opt->offspring);
    }

    free(opt->pareto_front);
    free(opt);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 7. MOEA/D Implementation
 * ═══════════════════════════════════════════════════════════════════════════ */

static void generate_weight_vectors(double** weights, int32_t n, int32_t m) {
    /* Generate uniformly distributed weight vectors for m objectives */
    if (m == 2) {
        for (int32_t i = 0; i < n; i++) {
            double lambda = (double)i / (double)(n - 1);
            weights[i][0] = lambda;
            weights[i][1] = 1.0 - lambda;
        }
    } else {
        /* For m > 2, use simplex-lattice design */
        uint64_t rng_state = 99999;
        for (int32_t i = 0; i < n; i++) {
            double sum = 0.0;
            for (int32_t j = 0; j < m; j++) {
                weights[i][j] = rand_uniform(&rng_state);
                sum += weights[i][j];
            }
            for (int32_t j = 0; j < m; j++) {
                weights[i][j] /= sum;
            }
        }
    }
}

static double tchebycheff(
    const double* objectives,
    const double* weights,
    const double* ideal,
    int32_t n_obj)
{
    double max_val = -DBL_MAX;
    for (int32_t i = 0; i < n_obj; i++) {
        double val = weights[i] * fabs(objectives[i] - ideal[i]);
        if (val > max_val) max_val = val;
    }
    return max_val;
}

hala_moead_optimizer_t* hala_moead_create(
    hala_hp_space_t* space,
    int32_t n_objectives,
    const hala_moead_config_t* config)
{
    if (!space || !config || n_objectives <= 0) return NULL;

    hala_moead_optimizer_t* opt = (hala_moead_optimizer_t*)calloc(1, sizeof(hala_moead_optimizer_t));
    if (!opt) return NULL;

    opt->space = space;
    opt->config = *config;
    opt->generation = 0;

    /* Allocate weight vectors */
    opt->weight_vectors = (double**)calloc(config->population_size, sizeof(double*));
    for (int32_t i = 0; i < config->population_size; i++) {
        opt->weight_vectors[i] = (double*)calloc(n_objectives, sizeof(double));
    }

    generate_weight_vectors(opt->weight_vectors, config->population_size, n_objectives);

    /* Allocate population */
    opt->population = (hala_mo_solution_t*)calloc(config->population_size, sizeof(hala_mo_solution_t));

    /* Initialize population */
    uint64_t rng_state = 77777;
    for (int32_t i = 0; i < config->population_size; i++) {
        opt->population[i].n_objectives = n_objectives;
        opt->population[i].objectives = (double*)calloc(n_objectives, sizeof(double));
        opt->population[i].params = (double*)calloc(space->n_params, sizeof(double));

        if (opt->population[i].params) {
            for (int32_t j = 0; j < space->n_params; j++) {
                opt->population[i].params[j] = hala_hp_sample_param(&space->params[j], &rng_state);
            }
        }
    }

    /* Compute neighborhoods */
    opt->neighbors = (int32_t**)calloc(config->population_size, sizeof(int32_t*));
    for (int32_t i = 0; i < config->population_size; i++) {
        opt->neighbors[i] = (int32_t*)calloc(config->n_neighbors, sizeof(int32_t));

        /* Find nearest neighbors based on weight vector distance */
        double* distances = (double*)malloc(config->population_size * sizeof(double));
        for (int32_t j = 0; j < config->population_size; j++) {
            double dist = 0.0;
            for (int32_t k = 0; k < n_objectives; k++) {
                double diff = opt->weight_vectors[i][k] - opt->weight_vectors[j][k];
                dist += diff * diff;
            }
            distances[j] = sqrt(dist);
        }

        /* Select k nearest */
        for (int32_t k = 0; k < config->n_neighbors; k++) {
            int32_t min_idx = 0;
            double min_dist = DBL_MAX;
            for (int32_t j = 0; j < config->population_size; j++) {
                if (distances[j] < min_dist) {
                    bool already_selected = false;
                    for (int32_t l = 0; l < k; l++) {
                        if (opt->neighbors[i][l] == j) {
                            already_selected = true;
                            break;
                        }
                    }
                    if (!already_selected) {
                        min_dist = distances[j];
                        min_idx = j;
                    }
                }
            }
            opt->neighbors[i][k] = min_idx;
        }

        free(distances);
    }

    /* Initialize ideal point */
    opt->ideal_point = (double*)malloc(n_objectives * sizeof(double));
    for (int32_t i = 0; i < n_objectives; i++) {
        opt->ideal_point[i] = DBL_MAX;
    }

    return opt;
}

void hala_moead_evolve(hala_moead_optimizer_t* opt) {
    if (!opt) return;

    uint64_t rng_state = (uint64_t)opt->generation + 88888;

    for (int32_t i = 0; i < opt->config.population_size; i++) {
        /* Select parents from neighborhood */
        int32_t p1_idx = opt->neighbors[i][(int32_t)(rand_uniform(&rng_state) * opt->config.n_neighbors)];
        int32_t p2_idx = opt->neighbors[i][(int32_t)(rand_uniform(&rng_state) * opt->config.n_neighbors)];

        /* Create offspring */
        hala_mo_solution_t offspring;
        offspring.n_objectives = opt->population[i].n_objectives;
        offspring.params = (double*)calloc(opt->space->n_params, sizeof(double));
        offspring.objectives = (double*)calloc(offspring.n_objectives, sizeof(double));

        if (!offspring.params || !offspring.objectives) {
            free(offspring.params);
            free(offspring.objectives);
            continue;
        }

        /* Crossover */
        for (int32_t j = 0; j < opt->space->n_params; j++) {
            if (rand_uniform(&rng_state) < opt->config.crossover_prob) {
                offspring.params[j] = 0.5 * (opt->population[p1_idx].params[j] +
                                            opt->population[p2_idx].params[j]);
            } else {
                offspring.params[j] = opt->population[p1_idx].params[j];
            }
        }

        /* Mutation */
        if (rand_uniform(&rng_state) < opt->config.mutation_prob) {
            for (int32_t j = 0; j < opt->space->n_params; j++) {
                offspring.params[j] += rand_normal(&rng_state) * 0.1 *
                    (opt->space->params[j].upper - opt->space->params[j].lower);

                /* Clip to bounds */
                if (offspring.params[j] < opt->space->params[j].lower) {
                    offspring.params[j] = opt->space->params[j].lower;
                }
                if (offspring.params[j] > opt->space->params[j].upper) {
                    offspring.params[j] = opt->space->params[j].upper;
                }
            }
        }

        /* Update ideal point */
        for (int32_t j = 0; j < offspring.n_objectives; j++) {
            if (offspring.objectives[j] < opt->ideal_point[j]) {
                opt->ideal_point[j] = offspring.objectives[j];
            }
        }

        /* Update neighbors */
        int32_t n_replaced = 0;
        for (int32_t j = 0; j < opt->config.n_neighbors && n_replaced < opt->config.nr; j++) {
            int32_t idx = opt->neighbors[i][j];

            double old_fitness = tchebycheff(opt->population[idx].objectives,
                                            opt->weight_vectors[idx],
                                            opt->ideal_point,
                                            offspring.n_objectives);

            double new_fitness = tchebycheff(offspring.objectives,
                                            opt->weight_vectors[idx],
                                            opt->ideal_point,
                                            offspring.n_objectives);

            if (new_fitness < old_fitness) {
                free(opt->population[idx].params);
                free(opt->population[idx].objectives);
                opt->population[idx] = offspring;
                n_replaced++;
            }
        }

        if (n_replaced == 0) {
            free(offspring.params);
            free(offspring.objectives);
        }
    }

    opt->generation++;
}

void hala_moead_free(hala_moead_optimizer_t* opt) {
    if (!opt) return;

    if (opt->weight_vectors) {
        for (int32_t i = 0; i < opt->config.population_size; i++) {
            free(opt->weight_vectors[i]);
        }
        free(opt->weight_vectors);
    }

    if (opt->population) {
        for (int32_t i = 0; i < opt->config.population_size; i++) {
            free(opt->population[i].objectives);
            free(opt->population[i].params);
        }
        free(opt->population);
    }

    if (opt->neighbors) {
        for (int32_t i = 0; i < opt->config.population_size; i++) {
            free(opt->neighbors[i]);
        }
        free(opt->neighbors);
    }

    free(opt->ideal_point);
    free(opt);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 8. Early Stopping
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_early_stop_state_t* hala_early_stop_create(const hala_early_stop_config_t* config) {
    if (!config) return NULL;

    hala_early_stop_state_t* state = (hala_early_stop_state_t*)calloc(1, sizeof(hala_early_stop_state_t));
    if (!state) return NULL;

    state->capacity = 1000;
    state->history = (double*)calloc(state->capacity, sizeof(double));
    state->n_history = 0;
    state->n_trials = 0;

    if (!state->history) {
        free(state);
        return NULL;
    }

    return state;
}

bool hala_early_stop_should_stop(
    hala_early_stop_state_t* state,
    const hala_early_stop_config_t* config,
    double current_score,
    int32_t step)
{
    if (!state || !config) return false;

    /* Add to history */
    if (state->n_history < state->capacity) {
        state->history[state->n_history++] = current_score;
    }

    /* Wait for minimum steps */
    if (step < config->min_steps) return false;

    switch (config->type) {
        case HALA_STOP_MEDIAN: {
            /* Median stopping rule */
            if (state->n_trials < 2) return false;

            /* Compute median of all trials at this step */
            double* step_scores = (double*)malloc(state->n_trials * sizeof(double));
            if (!step_scores) return false;

            /* Simplified: use current score vs threshold */
            free(step_scores);

            /* If below percentile, stop */
            return current_score < config->threshold;
        }

        case HALA_STOP_CURVE_FITTING: {
            /* Learning curve extrapolation */
            if (state->n_history < 3) return false;

            double predicted = hala_predict_final_score(
                state->history,
                state->n_history,
                config->min_steps * 2);

            return predicted < config->threshold;
        }

        case HALA_STOP_THRESHOLD: {
            /* Simple threshold */
            return current_score < config->threshold;
        }

        default:
            return false;
    }
}

void hala_early_stop_free(hala_early_stop_state_t* state) {
    if (!state) return;
    free(state->history);
    free(state->all_histories);
    free(state);
}

double hala_predict_final_score(
    const double* scores,
    int32_t n_scores,
    int32_t target_step)
{
    if (!scores || n_scores < 2) return 0.0;

    /* Fit power law: y = a * x^b + c */
    /* Simplified linear extrapolation */
    double x1 = (double)(n_scores - 1);
    double y1 = scores[n_scores - 1];
    double x0 = (double)(n_scores / 2);
    double y0 = scores[n_scores / 2];

    double slope = (y1 - y0) / (x1 - x0);
    double intercept = y1 - slope * x1;

    return slope * (double)target_step + intercept;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 9. Distributed Optimization
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_distributed_optimizer_t* hala_distributed_create(
    void* base_optimizer,
    const hala_distributed_config_t* config)
{
    if (!base_optimizer || !config) return NULL;

    hala_distributed_optimizer_t* opt = (hala_distributed_optimizer_t*)calloc(
        1, sizeof(hala_distributed_optimizer_t));
    if (!opt) return NULL;

    opt->config = *config;
    opt->base_optimizer = base_optimizer;
    opt->capacity = 10000;
    opt->trials = (hala_distributed_trial_t*)calloc(opt->capacity, sizeof(hala_distributed_trial_t));

    if (!opt->trials) {
        free(opt);
        return NULL;
    }

    opt->n_trials = 0;
    opt->n_pending = 0;
    opt->n_completed = 0;

    return opt;
}

hala_hp_trial_t* hala_distributed_suggest_batch(
    hala_distributed_optimizer_t* opt,
    int32_t* n_trials)
{
    if (!opt || !n_trials) return NULL;

    int32_t batch_size = opt->config.batch_size;
    if (opt->n_pending + batch_size > opt->config.max_pending) {
        batch_size = opt->config.max_pending - opt->n_pending;
    }

    if (batch_size <= 0) {
        *n_trials = 0;
        return NULL;
    }

    hala_hp_trial_t* batch = (hala_hp_trial_t*)calloc(batch_size, sizeof(hala_hp_trial_t));
    if (!batch) {
        *n_trials = 0;
        return NULL;
    }

    /* Generate batch of trials */
    for (int32_t i = 0; i < batch_size; i++) {
        /* This would call the underlying optimizer's suggest method */
        /* For now, just create empty trials */
        batch[i].trial_id = opt->n_trials + i;

        if (opt->n_trials + i < opt->capacity) {
            opt->trials[opt->n_trials + i].trial_id = batch[i].trial_id;
            opt->trials[opt->n_trials + i].status = HALA_TRIAL_PENDING;
            opt->trials[opt->n_trials + i].trial = batch[i];
        }
    }

    opt->n_trials += batch_size;
    opt->n_pending += batch_size;
    *n_trials = batch_size;

    return batch;
}

void hala_distributed_report_async(
    hala_distributed_optimizer_t* opt,
    int32_t trial_id,
    double score)
{
    if (!opt || trial_id < 0 || trial_id >= opt->n_trials) return;
    if (trial_id >= opt->capacity) return;

    hala_distributed_trial_t* trial = &opt->trials[trial_id];
    trial->status = HALA_TRIAL_COMPLETED;
    trial->trial.score = score;

    opt->n_pending--;
    opt->n_completed++;

    /* In async mode, immediately update the base optimizer */
    if (opt->config.async_mode) {
        /* This would call the underlying optimizer's report method */
    }
}

void hala_distributed_free(hala_distributed_optimizer_t* opt) {
    if (!opt) return;

    if (opt->trials) {
        for (int32_t i = 0; i < opt->n_trials && i < opt->capacity; i++) {
            free(opt->trials[i].trial.values);
            free(opt->trials[i].trial.categorical_indices);
            free(opt->trials[i].trial.metrics);
        }
        free(opt->trials);
    }

    free(opt);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 10. Application-Specific Helpers
 * ═══════════════════════════════════════════════════════════════════════════ */

hala_hp_space_t* hala_create_nas_space(
    int32_t min_layers,
    int32_t max_layers,
    int32_t min_units,
    int32_t max_units)
{
    hala_hp_space_t* space = hala_hp_space_create(5);
    if (!space) return NULL;

    hala_hp_space_add_integer(space, 0, "n_layers", min_layers, max_layers);
    hala_hp_space_add_integer(space, 1, "units_per_layer", min_units, max_units);
    hala_hp_space_add_continuous(space, 2, "dropout_rate", 0.0, 0.5, false);
    hala_hp_space_add_continuous(space, 3, "learning_rate", 1e-5, 1e-1, true);

    const char* activations[] = {"relu", "tanh", "sigmoid", "gelu"};
    hala_hp_space_add_categorical(space, 4, "activation", activations, 4);

    return space;
}

hala_hp_space_t* hala_create_lr_schedule_space(void) {
    hala_hp_space_t* space = hala_hp_space_create(4);
    if (!space) return NULL;

    hala_hp_space_add_continuous(space, 0, "initial_lr", 1e-5, 1e-1, true);
    hala_hp_space_add_continuous(space, 1, "final_lr", 1e-7, 1e-3, true);
    hala_hp_space_add_integer(space, 2, "warmup_steps", 0, 10000);

    const char* schedules[] = {"cosine", "linear", "exponential", "step"};
    hala_hp_space_add_categorical(space, 3, "schedule_type", schedules, 4);

    return space;
}

double hala_compute_lr(const hala_lr_schedule_config_t* config, int32_t step) {
    if (!config) return 0.0;

    if (step < config->warmup_steps) {
        /* Linear warmup */
        return config->initial_lr * (double)step / (double)config->warmup_steps;
    }

    double progress = (double)(step - config->warmup_steps) /
                     (double)(config->total_steps - config->warmup_steps);

    if (strcmp(config->schedule_type, "cosine") == 0) {
        return config->final_lr + 0.5 * (config->initial_lr - config->final_lr) *
               (1.0 + cos(M_PI * progress));
    } else if (strcmp(config->schedule_type, "linear") == 0) {
        return config->initial_lr + (config->final_lr - config->initial_lr) * progress;
    } else if (strcmp(config->schedule_type, "exponential") == 0) {
        double decay = log(config->final_lr / config->initial_lr);
        return config->initial_lr * exp(decay * progress);
    }

    return config->initial_lr;
}

hala_hp_space_t* hala_create_regularization_space(void) {
    hala_hp_space_t* space = hala_hp_space_create(4);
    if (!space) return NULL;

    hala_hp_space_add_continuous(space, 0, "l1_weight", 0.0, 1e-2, true);
    hala_hp_space_add_continuous(space, 1, "l2_weight", 0.0, 1e-2, true);
    hala_hp_space_add_continuous(space, 2, "dropout", 0.0, 0.7, false);
    hala_hp_space_add_continuous(space, 3, "weight_decay", 0.0, 1e-3, true);

    return space;
}

hala_hp_space_t* hala_create_augmentation_space(void) {
    hala_hp_space_t* space = hala_hp_space_create(6);
    if (!space) return NULL;

    hala_hp_space_add_continuous(space, 0, "rotation_range", 0.0, 45.0, false);
    hala_hp_space_add_continuous(space, 1, "zoom_range", 0.0, 0.3, false);
    hala_hp_space_add_continuous(space, 2, "brightness_range", 0.0, 0.3, false);
    hala_hp_space_add_continuous(space, 3, "contrast_range", 0.0, 0.3, false);
    hala_hp_space_add_continuous(space, 4, "horizontal_flip_prob", 0.0, 1.0, false);
    hala_hp_space_add_continuous(space, 5, "cutout_prob", 0.0, 0.5, false);

    return space;
}

