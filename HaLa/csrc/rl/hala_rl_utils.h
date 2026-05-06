/**
 * hala_rl_utils.h - RL Utility Functions and Training Tools
 *
 * Provides utilities for RL training:
 *   - Training loops and callbacks
 *   - Evaluation and testing
 *   - Logging and visualization
 *   - Checkpointing and model saving
 *   - Hyperparameter scheduling
 *   - Performance metrics
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_UTILS_H
#define HALA_RL_UTILS_H

#include "hala_rl_core.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Training Configuration                                             */
/* ================================================================== */

typedef struct {
    int32_t max_episodes;
    int32_t max_steps_per_episode;
    int32_t eval_frequency;         /* Evaluate every N episodes */
    int32_t eval_episodes;          /* Number of episodes for evaluation */
    int32_t save_frequency;         /* Save model every N episodes */
    int32_t log_frequency;          /* Log metrics every N episodes */
    const char* save_dir;
    const char* log_file;
    bool verbose;
    uint64_t seed;
} hala_training_config_t;

HALA_EXPORT hala_training_config_t* hala_training_config_create(void);
HALA_EXPORT void hala_training_config_destroy(hala_training_config_t* config);

/* ================================================================== */
/*  Training Callbacks                                                 */
/* ================================================================== */

typedef struct hala_callback_t hala_callback_t;

typedef void (*hala_on_episode_begin_fn)(
    hala_callback_t* callback,
    int32_t episode,
    void* agent
);

typedef void (*hala_on_episode_end_fn)(
    hala_callback_t* callback,
    int32_t episode,
    double episode_reward,
    int32_t episode_length,
    void* agent
);

typedef void (*hala_on_step_fn)(
    hala_callback_t* callback,
    int32_t episode,
    int32_t step,
    hala_array_t* state,
    hala_array_t* action,
    double reward,
    hala_array_t* next_state,
    bool done,
    void* agent
);

typedef void (*hala_on_train_begin_fn)(
    hala_callback_t* callback,
    void* agent
);

typedef void (*hala_on_train_end_fn)(
    hala_callback_t* callback,
    void* agent
);

struct hala_callback_t {
    hala_on_episode_begin_fn on_episode_begin;
    hala_on_episode_end_fn on_episode_end;
    hala_on_step_fn on_step;
    hala_on_train_begin_fn on_train_begin;
    hala_on_train_end_fn on_train_end;
    void* user_data;
};

HALA_EXPORT hala_callback_t* hala_callback_create(void);
HALA_EXPORT void hala_callback_destroy(hala_callback_t* callback);

/* ================================================================== */
/*  Logger                                                             */
/* ================================================================== */

typedef struct {
    FILE* file;
    const char* filename;
    bool console_output;

    /* Metrics tracking */
    double* episode_rewards;
    int32_t* episode_lengths;
    double* episode_losses;
    int32_t capacity;
    int32_t size;

    /* Running statistics */
    double total_reward;
    int32_t total_steps;
    int32_t total_episodes;
    double best_reward;
    double avg_reward_window;
    int32_t window_size;
} hala_logger_t;

HALA_EXPORT hala_logger_t* hala_logger_create(
    const char* filename,
    bool console_output,
    int32_t capacity,
    int32_t window_size
);

HALA_EXPORT void hala_logger_log_episode(
    hala_logger_t* logger,
    int32_t episode,
    double reward,
    int32_t length,
    double loss
);

HALA_EXPORT void hala_logger_log_step(
    hala_logger_t* logger,
    int32_t episode,
    int32_t step,
    double reward,
    double loss
);

HALA_EXPORT void hala_logger_log_eval(
    hala_logger_t* logger,
    int32_t episode,
    double mean_reward,
    double std_reward
);

HALA_EXPORT void hala_logger_print_summary(hala_logger_t* logger);
HALA_EXPORT void hala_logger_save(hala_logger_t* logger);
HALA_EXPORT void hala_logger_destroy(hala_logger_t* logger);

/* ================================================================== */
/*  Performance Metrics                                                */
/* ================================================================== */

typedef struct {
    double mean_reward;
    double std_reward;
    double min_reward;
    double max_reward;
    double mean_length;
    double std_length;
    int32_t num_episodes;
    double success_rate;        /* For binary success/failure tasks */
} hala_eval_metrics_t;

HALA_EXPORT hala_eval_metrics_t* hala_evaluate_agent(
    void* agent,
    hala_env_t* env,
    int32_t num_episodes,
    int32_t max_steps,
    bool render,
    int32_t (*select_action_fn)(void*, hala_array_t*, bool)
);

HALA_EXPORT void hala_eval_metrics_print(hala_eval_metrics_t* metrics);
HALA_EXPORT void hala_eval_metrics_destroy(hala_eval_metrics_t* metrics);

/* ================================================================== */
/*  Hyperparameter Scheduling                                          */
/* ================================================================== */

typedef enum {
    HALA_SCHEDULE_CONSTANT,
    HALA_SCHEDULE_LINEAR,
    HALA_SCHEDULE_EXPONENTIAL,
    HALA_SCHEDULE_COSINE,
    HALA_SCHEDULE_STEP
} hala_schedule_type_t;

typedef struct {
    hala_schedule_type_t type;
    double initial_value;
    double final_value;
    int32_t total_steps;
    int32_t current_step;

    /* For exponential decay */
    double decay_rate;

    /* For step decay */
    int32_t step_size;
    double gamma;
} hala_scheduler_t;

HALA_EXPORT hala_scheduler_t* hala_scheduler_create(
    hala_schedule_type_t type,
    double initial_value,
    double final_value,
    int32_t total_steps
);

HALA_EXPORT double hala_scheduler_get_value(hala_scheduler_t* scheduler);
HALA_EXPORT void hala_scheduler_step(hala_scheduler_t* scheduler);
HALA_EXPORT void hala_scheduler_reset(hala_scheduler_t* scheduler);
HALA_EXPORT void hala_scheduler_destroy(hala_scheduler_t* scheduler);

/* ================================================================== */
/*  Checkpointing                                                      */
/* ================================================================== */

typedef struct {
    const char* save_dir;
    int32_t save_frequency;
    int32_t max_checkpoints;    /* Keep only N best checkpoints */
    bool save_best_only;
    double best_metric;

    /* Checkpoint metadata */
    int32_t* checkpoint_episodes;
    double* checkpoint_metrics;
    int32_t num_checkpoints;
} hala_checkpoint_manager_t;

HALA_EXPORT hala_checkpoint_manager_t* hala_checkpoint_manager_create(
    const char* save_dir,
    int32_t save_frequency,
    int32_t max_checkpoints,
    bool save_best_only
);

HALA_EXPORT void hala_checkpoint_manager_save(
    hala_checkpoint_manager_t* manager,
    void* agent,
    int32_t episode,
    double metric,
    void (*save_fn)(void*, const char*)
);

HALA_EXPORT void hala_checkpoint_manager_load_best(
    hala_checkpoint_manager_t* manager,
    void* agent,
    void* (*load_fn)(const char*)
);

HALA_EXPORT void hala_checkpoint_manager_destroy(
    hala_checkpoint_manager_t* manager
);

/* ================================================================== */
/*  Training Loop Utilities                                            */
/* ================================================================== */

/* Generic training loop for episodic tasks */
HALA_EXPORT void hala_train_episodic(
    void* agent,
    hala_env_t* env,
    hala_training_config_t* config,
    hala_callback_t* callback,
    hala_logger_t* logger,
    int32_t (*select_action_fn)(void*, hala_array_t*, bool),
    void (*update_fn)(void*, hala_array_t*, int32_t, double, hala_array_t*, bool)
);

/* Training loop for continuous tasks */
HALA_EXPORT void hala_train_continuous(
    void* agent,
    hala_env_t* env,
    hala_training_config_t* config,
    hala_callback_t* callback,
    hala_logger_t* logger,
    hala_array_t* (*select_action_fn)(void*, hala_array_t*, bool),
    void (*update_fn)(void*, hala_array_t*, hala_array_t*, double, hala_array_t*, bool)
);

/* Parallel training with multiple environments */
HALA_EXPORT void hala_train_parallel(
    void* agent,
    hala_env_t** envs,
    int32_t num_envs,
    hala_training_config_t* config,
    hala_callback_t* callback,
    hala_logger_t* logger,
    int32_t (*select_action_fn)(void*, hala_array_t*, bool),
    void (*update_fn)(void*, hala_array_t*, int32_t, double, hala_array_t*, bool)
);

/* ================================================================== */
/*  Visualization and Plotting                                         */
/* ================================================================== */

typedef struct {
    double* values;
    int32_t size;
    int32_t capacity;
    const char* label;
} hala_plot_series_t;

typedef struct {
    hala_plot_series_t** series;
    int32_t num_series;
    const char* title;
    const char* xlabel;
    const char* ylabel;
    const char* output_file;
} hala_plot_t;

HALA_EXPORT hala_plot_t* hala_plot_create(
    const char* title,
    const char* xlabel,
    const char* ylabel,
    const char* output_file
);

HALA_EXPORT void hala_plot_add_series(
    hala_plot_t* plot,
    const char* label,
    const double* values,
    int32_t size
);

HALA_EXPORT void hala_plot_save(hala_plot_t* plot);
HALA_EXPORT void hala_plot_destroy(hala_plot_t* plot);

/* Plot learning curves */
HALA_EXPORT void hala_plot_learning_curve(
    const double* rewards,
    int32_t num_episodes,
    int32_t window_size,
    const char* output_file
);

/* Plot Q-values heatmap (for tabular methods) */
HALA_EXPORT void hala_plot_q_values(
    double** q_table,
    int32_t num_states,
    int32_t num_actions,
    const char* output_file
);

/* Plot policy (for discrete state/action spaces) */
HALA_EXPORT void hala_plot_policy(
    int32_t* policy,
    int32_t num_states,
    int32_t grid_width,
    int32_t grid_height,
    const char* output_file
);

/* ================================================================== */
/*  Reproducibility                                                    */
/* ================================================================== */

HALA_EXPORT void hala_set_seed(uint64_t seed);
HALA_EXPORT uint64_t hala_get_random_seed(void);

/* ================================================================== */
/*  Debugging and Profiling                                            */
/* ================================================================== */

typedef struct {
    double total_time;
    double env_step_time;
    double agent_select_time;
    double agent_update_time;
    int32_t num_steps;
    int32_t num_updates;
} hala_profiler_t;

HALA_EXPORT hala_profiler_t* hala_profiler_create(void);
HALA_EXPORT void hala_profiler_start(hala_profiler_t* profiler, const char* section);
HALA_EXPORT void hala_profiler_stop(hala_profiler_t* profiler, const char* section);
HALA_EXPORT void hala_profiler_print(hala_profiler_t* profiler);
HALA_EXPORT void hala_profiler_reset(hala_profiler_t* profiler);
HALA_EXPORT void hala_profiler_destroy(hala_profiler_t* profiler);

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

/* Compute moving average */
HALA_EXPORT void hala_moving_average(
    const double* values,
    int32_t size,
    int32_t window_size,
    double* output
);

/* Compute exponential moving average */
HALA_EXPORT void hala_exponential_moving_average(
    const double* values,
    int32_t size,
    double alpha,
    double* output
);

/* Compute statistics */
HALA_EXPORT void hala_compute_statistics(
    const double* values,
    int32_t size,
    double* mean,
    double* std,
    double* min,
    double* max
);

/* Normalize array */
HALA_EXPORT void hala_normalize_array(
    double* values,
    int32_t size,
    double mean,
    double std
);

/* Clip values */
HALA_EXPORT void hala_clip_array(
    double* values,
    int32_t size,
    double min_val,
    double max_val
);

/* Sample from discrete distribution */
HALA_EXPORT int32_t hala_sample_discrete(
    const double* probabilities,
    int32_t size,
    uint64_t* seed
);

/* Sample from Gaussian distribution */
HALA_EXPORT double hala_sample_gaussian(
    double mean,
    double std,
    uint64_t* seed
);

/* Softmax function */
HALA_EXPORT void hala_softmax(
    const double* logits,
    int32_t size,
    double temperature,
    double* output
);

/* Compute entropy */
HALA_EXPORT double hala_compute_entropy(
    const double* probabilities,
    int32_t size
);

/* Compute KL divergence */
HALA_EXPORT double hala_compute_kl_divergence(
    const double* p,
    const double* q,
    int32_t size
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_UTILS_H */
