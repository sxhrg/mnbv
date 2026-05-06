/**
 * hala_rl_core.h - Core Reinforcement Learning Infrastructure for HaLa
 *
 * Provides fundamental RL components:
 *   - Environment interface (OpenAI Gym compatible)
 *   - Experience replay buffers (uniform and prioritized)
 *   - Exploration strategies (epsilon-greedy, Boltzmann, etc.)
 *   - Reward shaping utilities
 *   - State/action space definitions
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_CORE_H
#define HALA_RL_CORE_H

#include "../autograd/hala_autograd.h"
#include "../include/hala_array.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Space Definitions                                                  */
/* ================================================================== */

typedef enum {
    HALA_SPACE_DISCRETE,
    HALA_SPACE_BOX,
    HALA_SPACE_MULTI_DISCRETE,
    HALA_SPACE_MULTI_BINARY
} hala_space_type_t;

typedef struct {
    hala_space_type_t type;
    int32_t n;                  /* For discrete spaces */
    int32_t* shape;             /* For box spaces */
    int32_t ndim;
    double* low;                /* Lower bounds */
    double* high;               /* Upper bounds */
} hala_space_t;

HALA_EXPORT hala_space_t* hala_space_discrete(int32_t n);
HALA_EXPORT hala_space_t* hala_space_box(const int32_t* shape, int32_t ndim,
                                          const double* low, const double* high);
HALA_EXPORT void hala_space_destroy(hala_space_t* space);

/* ================================================================== */
/*  Environment Interface                                              */
/* ================================================================== */

typedef struct hala_env_t hala_env_t;

typedef struct {
    hala_array_t* state;
    double reward;
    bool done;
    bool truncated;
    void* info;                 /* Additional info (optional) */
} hala_step_result_t;

typedef struct {
    /* Virtual function table */
    hala_array_t* (*reset)(hala_env_t* env, uint64_t seed);
    hala_step_result_t* (*step)(hala_env_t* env, hala_array_t* action);
    void (*render)(hala_env_t* env);
    void (*close)(hala_env_t* env);
    hala_array_t* (*sample_action)(hala_env_t* env);

    /* Environment properties */
    hala_space_t* observation_space;
    hala_space_t* action_space;
    void* env_data;             /* Environment-specific data */
} hala_env_t;

HALA_EXPORT hala_env_t* hala_env_create(
    hala_space_t* observation_space,
    hala_space_t* action_space
);

HALA_EXPORT hala_array_t* hala_env_reset(hala_env_t* env, uint64_t seed);
HALA_EXPORT hala_step_result_t* hala_env_step(hala_env_t* env, hala_array_t* action);
HALA_EXPORT void hala_env_render(hala_env_t* env);
HALA_EXPORT void hala_env_close(hala_env_t* env);
HALA_EXPORT hala_array_t* hala_env_sample_action(hala_env_t* env);
HALA_EXPORT void hala_env_destroy(hala_env_t* env);

HALA_EXPORT void hala_step_result_destroy(hala_step_result_t* result);

/* ================================================================== */
/*  Experience Replay Buffer                                           */
/* ================================================================== */

typedef struct {
    hala_array_t* state;
    hala_array_t* action;
    double reward;
    hala_array_t* next_state;
    bool done;
} hala_transition_t;

typedef struct {
    hala_transition_t** transitions;
    int32_t capacity;
    int32_t size;
    int32_t position;
    uint64_t seed;
} hala_replay_buffer_t;

HALA_EXPORT hala_replay_buffer_t* hala_replay_buffer_create(int32_t capacity);

HALA_EXPORT void hala_replay_buffer_add(
    hala_replay_buffer_t* buffer,
    hala_array_t* state,
    hala_array_t* action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT hala_transition_t** hala_replay_buffer_sample(
    hala_replay_buffer_t* buffer,
    int32_t batch_size,
    int32_t* actual_size
);

HALA_EXPORT int32_t hala_replay_buffer_size(hala_replay_buffer_t* buffer);
HALA_EXPORT void hala_replay_buffer_clear(hala_replay_buffer_t* buffer);
HALA_EXPORT void hala_replay_buffer_destroy(hala_replay_buffer_t* buffer);

/* ================================================================== */
/*  Prioritized Experience Replay                                      */
/* ================================================================== */

typedef struct {
    hala_transition_t** transitions;
    double* priorities;
    int32_t capacity;
    int32_t size;
    int32_t position;
    double alpha;               /* Priority exponent */
    double beta;                /* Importance sampling exponent */
    double beta_increment;
    double max_priority;
    double epsilon;
    uint64_t seed;
} hala_prioritized_replay_buffer_t;

HALA_EXPORT hala_prioritized_replay_buffer_t* hala_prioritized_replay_buffer_create(
    int32_t capacity,
    double alpha,
    double beta,
    double beta_increment
);

HALA_EXPORT void hala_prioritized_replay_buffer_add(
    hala_prioritized_replay_buffer_t* buffer,
    hala_array_t* state,
    hala_array_t* action,
    double reward,
    hala_array_t* next_state,
    bool done,
    double priority
);

HALA_EXPORT hala_transition_t** hala_prioritized_replay_buffer_sample(
    hala_prioritized_replay_buffer_t* buffer,
    int32_t batch_size,
    int32_t* actual_size,
    int32_t** indices,
    double** weights
);

HALA_EXPORT void hala_prioritized_replay_buffer_update_priorities(
    hala_prioritized_replay_buffer_t* buffer,
    const int32_t* indices,
    const double* priorities,
    int32_t count
);

HALA_EXPORT void hala_prioritized_replay_buffer_destroy(
    hala_prioritized_replay_buffer_t* buffer
);

/* ================================================================== */
/*  Exploration Strategies                                             */
/* ================================================================== */

typedef enum {
    HALA_EXPLORE_EPSILON_GREEDY,
    HALA_EXPLORE_BOLTZMANN,
    HALA_EXPLORE_GAUSSIAN,
    HALA_EXPLORE_ORNSTEIN_UHLENBECK
} hala_exploration_type_t;

typedef struct {
    hala_exploration_type_t type;
    double epsilon;             /* For epsilon-greedy */
    double epsilon_min;
    double epsilon_decay;
    double temperature;         /* For Boltzmann */
    double sigma;               /* For Gaussian noise */
    double theta;               /* For OU noise */
    double dt;
    hala_array_t* ou_state;     /* OU process state */
    uint64_t seed;
} hala_exploration_t;

HALA_EXPORT hala_exploration_t* hala_exploration_epsilon_greedy(
    double epsilon,
    double epsilon_min,
    double epsilon_decay
);

HALA_EXPORT hala_exploration_t* hala_exploration_boltzmann(double temperature);

HALA_EXPORT hala_exploration_t* hala_exploration_gaussian(double sigma);

HALA_EXPORT hala_exploration_t* hala_exploration_ornstein_uhlenbeck(
    double sigma,
    double theta,
    double dt,
    int32_t action_dim
);

HALA_EXPORT hala_array_t* hala_exploration_select_action(
    hala_exploration_t* strategy,
    hala_array_t* q_values,
    hala_space_t* action_space
);

HALA_EXPORT hala_array_t* hala_exploration_add_noise(
    hala_exploration_t* strategy,
    hala_array_t* action,
    hala_space_t* action_space
);

HALA_EXPORT void hala_exploration_decay(hala_exploration_t* strategy);
HALA_EXPORT void hala_exploration_reset(hala_exploration_t* strategy);
HALA_EXPORT void hala_exploration_destroy(hala_exploration_t* strategy);

/* ================================================================== */
/*  Reward Shaping                                                     */
/* ================================================================== */

typedef double (*hala_reward_shaping_fn)(
    hala_array_t* state,
    hala_array_t* action,
    hala_array_t* next_state,
    double reward,
    void* user_data
);

typedef struct {
    hala_reward_shaping_fn shaping_fn;
    void* user_data;
    double gamma;               /* Discount factor for potential-based shaping */
} hala_reward_shaper_t;

HALA_EXPORT hala_reward_shaper_t* hala_reward_shaper_create(
    hala_reward_shaping_fn shaping_fn,
    void* user_data,
    double gamma
);

HALA_EXPORT double hala_reward_shaper_apply(
    hala_reward_shaper_t* shaper,
    hala_array_t* state,
    hala_array_t* action,
    hala_array_t* next_state,
    double reward
);

HALA_EXPORT void hala_reward_shaper_destroy(hala_reward_shaper_t* shaper);

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

/* Compute discounted returns */
HALA_EXPORT hala_array_t* hala_compute_returns(
    const double* rewards,
    const bool* dones,
    int32_t length,
    double gamma
);

/* Compute advantages using GAE (Generalized Advantage Estimation) */
HALA_EXPORT hala_array_t* hala_compute_gae(
    const double* rewards,
    const double* values,
    const bool* dones,
    int32_t length,
    double gamma,
    double lambda
);

/* Normalize advantages */
HALA_EXPORT void hala_normalize_advantages(hala_array_t* advantages);

/* Compute TD error */
HALA_EXPORT double hala_compute_td_error(
    double reward,
    double value,
    double next_value,
    double gamma,
    bool done
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_CORE_H */
