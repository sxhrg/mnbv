/**
 * hala_rl_dqn.h - Deep Q-Network (DQN) Family Algorithms
 *
 * Implements DQN and its variants:
 *   - DQN (Deep Q-Network)
 *   - Double DQN
 *   - Dueling DQN
 *   - Rainbow DQN (combines multiple improvements)
 *   - Noisy DQN
 *   - Categorical DQN (C51)
 *   - Quantile Regression DQN (QR-DQN)
 *
 * All algorithms use neural networks for Q-value approximation
 * and experience replay for stable training.
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_DQN_H
#define HALA_RL_DQN_H

#include "hala_rl_core.h"
#include "../ml/hala_nn_layers.h"
#include "../ml/hala_optimizers.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  DQN Network Architecture                                           */
/* ================================================================== */

typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;
    hala_dropout_t* dropout1;
    hala_dropout_t* dropout2;
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
} hala_dqn_network_t;

HALA_EXPORT hala_dqn_network_t* hala_dqn_network_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double dropout
);

HALA_EXPORT hala_tensor_t* hala_dqn_network_forward(
    hala_dqn_network_t* network,
    hala_tensor_t* state
);

HALA_EXPORT void hala_dqn_network_copy_weights(
    hala_dqn_network_t* target,
    hala_dqn_network_t* source
);

HALA_EXPORT void hala_dqn_network_soft_update(
    hala_dqn_network_t* target,
    hala_dqn_network_t* source,
    double tau
);

HALA_EXPORT void hala_dqn_network_destroy(hala_dqn_network_t* network);

/* ================================================================== */
/*  Standard DQN                                                       */
/* ================================================================== */

typedef struct {
    hala_dqn_network_t* q_network;
    hala_dqn_network_t* target_network;
    hala_optimizer_t* optimizer;
    hala_replay_buffer_t* replay_buffer;
    hala_exploration_t* exploration;

    int32_t state_dim;
    int32_t action_dim;
    double gamma;               /* Discount factor */
    int32_t batch_size;
    int32_t target_update_freq; /* Update target network every N steps */
    int32_t steps;
    double learning_rate;
} hala_dqn_t;

HALA_EXPORT hala_dqn_t* hala_dqn_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double learning_rate,
    double gamma,
    int32_t batch_size,
    int32_t buffer_capacity,
    int32_t target_update_freq,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_dqn_select_action(
    hala_dqn_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_dqn_store_transition(
    hala_dqn_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT double hala_dqn_train_step(hala_dqn_t* agent);

HALA_EXPORT void hala_dqn_save(hala_dqn_t* agent, const char* filename);
HALA_EXPORT hala_dqn_t* hala_dqn_load(const char* filename);
HALA_EXPORT void hala_dqn_destroy(hala_dqn_t* agent);

/* ================================================================== */
/*  Double DQN                                                         */
/* ================================================================== */

typedef struct {
    hala_dqn_network_t* q_network;
    hala_dqn_network_t* target_network;
    hala_optimizer_t* optimizer;
    hala_replay_buffer_t* replay_buffer;
    hala_exploration_t* exploration;

    int32_t state_dim;
    int32_t action_dim;
    double gamma;
    int32_t batch_size;
    int32_t target_update_freq;
    int32_t steps;
    double learning_rate;
} hala_double_dqn_t;

HALA_EXPORT hala_double_dqn_t* hala_double_dqn_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double learning_rate,
    double gamma,
    int32_t batch_size,
    int32_t buffer_capacity,
    int32_t target_update_freq,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_double_dqn_select_action(
    hala_double_dqn_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_double_dqn_store_transition(
    hala_double_dqn_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT double hala_double_dqn_train_step(hala_double_dqn_t* agent);
HALA_EXPORT void hala_double_dqn_destroy(hala_double_dqn_t* agent);

/* ================================================================== */
/*  Dueling DQN Network                                                */
/* ================================================================== */

typedef struct {
    /* Shared feature layers */
    hala_linear_t* feature_fc1;
    hala_linear_t* feature_fc2;

    /* Value stream */
    hala_linear_t* value_fc;

    /* Advantage stream */
    hala_linear_t* advantage_fc;

    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
} hala_dueling_network_t;

HALA_EXPORT hala_dueling_network_t* hala_dueling_network_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim
);

HALA_EXPORT hala_tensor_t* hala_dueling_network_forward(
    hala_dueling_network_t* network,
    hala_tensor_t* state
);

HALA_EXPORT void hala_dueling_network_copy_weights(
    hala_dueling_network_t* target,
    hala_dueling_network_t* source
);

HALA_EXPORT void hala_dueling_network_destroy(hala_dueling_network_t* network);

/* ── Dueling DQN Agent ─────────────────────────────────────────── */

typedef struct {
    hala_dueling_network_t* q_network;
    hala_dueling_network_t* target_network;
    hala_optimizer_t* optimizer;
    hala_replay_buffer_t* replay_buffer;
    hala_exploration_t* exploration;

    int32_t state_dim;
    int32_t action_dim;
    double gamma;
    int32_t batch_size;
    int32_t target_update_freq;
    int32_t steps;
    double learning_rate;
} hala_dueling_dqn_t;

HALA_EXPORT hala_dueling_dqn_t* hala_dueling_dqn_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double learning_rate,
    double gamma,
    int32_t batch_size,
    int32_t buffer_capacity,
    int32_t target_update_freq,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_dueling_dqn_select_action(
    hala_dueling_dqn_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_dueling_dqn_store_transition(
    hala_dueling_dqn_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT double hala_dueling_dqn_train_step(hala_dueling_dqn_t* agent);
HALA_EXPORT void hala_dueling_dqn_destroy(hala_dueling_dqn_t* agent);

/* ================================================================== */
/*  Rainbow DQN                                                        */
/* ================================================================== */

typedef struct {
    /* Combines: Double DQN, Dueling, Prioritized Replay, Multi-step, Noisy Nets */
    hala_dueling_network_t* q_network;
    hala_dueling_network_t* target_network;
    hala_optimizer_t* optimizer;
    hala_prioritized_replay_buffer_t* replay_buffer;

    int32_t state_dim;
    int32_t action_dim;
    double gamma;
    int32_t batch_size;
    int32_t target_update_freq;
    int32_t n_steps;            /* Multi-step learning */
    int32_t steps;
    double learning_rate;

    /* Categorical DQN parameters */
    int32_t num_atoms;          /* Number of atoms for distributional RL */
    double v_min;               /* Minimum value */
    double v_max;               /* Maximum value */
    double* support;            /* Value support */
} hala_rainbow_dqn_t;

HALA_EXPORT hala_rainbow_dqn_t* hala_rainbow_dqn_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double learning_rate,
    double gamma,
    int32_t batch_size,
    int32_t buffer_capacity,
    int32_t target_update_freq,
    int32_t n_steps,
    int32_t num_atoms,
    double v_min,
    double v_max
);

HALA_EXPORT int32_t hala_rainbow_dqn_select_action(
    hala_rainbow_dqn_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_rainbow_dqn_store_transition(
    hala_rainbow_dqn_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT double hala_rainbow_dqn_train_step(hala_rainbow_dqn_t* agent);
HALA_EXPORT void hala_rainbow_dqn_destroy(hala_rainbow_dqn_t* agent);

/* ================================================================== */
/*  Noisy DQN (for exploration)                                        */
/* ================================================================== */

typedef struct {
    hala_linear_t* fc_mu;       /* Mean weights */
    hala_linear_t* fc_sigma;    /* Noise weights */
    int32_t in_features;
    int32_t out_features;
    double sigma_init;
} hala_noisy_linear_t;

HALA_EXPORT hala_noisy_linear_t* hala_noisy_linear_create(
    int32_t in_features,
    int32_t out_features,
    double sigma_init
);

HALA_EXPORT hala_tensor_t* hala_noisy_linear_forward(
    hala_noisy_linear_t* layer,
    hala_tensor_t* input
);

HALA_EXPORT void hala_noisy_linear_reset_noise(hala_noisy_linear_t* layer);
HALA_EXPORT void hala_noisy_linear_destroy(hala_noisy_linear_t* layer);

/* ================================================================== */
/*  Categorical DQN (C51)                                              */
/* ================================================================== */

typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;         /* Outputs [action_dim * num_atoms] */
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
    int32_t num_atoms;
} hala_categorical_network_t;

HALA_EXPORT hala_categorical_network_t* hala_categorical_network_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    int32_t num_atoms
);

HALA_EXPORT hala_tensor_t* hala_categorical_network_forward(
    hala_categorical_network_t* network,
    hala_tensor_t* state
);

HALA_EXPORT void hala_categorical_network_destroy(hala_categorical_network_t* network);

typedef struct {
    hala_categorical_network_t* q_network;
    hala_categorical_network_t* target_network;
    hala_optimizer_t* optimizer;
    hala_replay_buffer_t* replay_buffer;
    hala_exploration_t* exploration;

    int32_t state_dim;
    int32_t action_dim;
    double gamma;
    int32_t batch_size;
    int32_t target_update_freq;
    int32_t steps;

    /* Distributional RL parameters */
    int32_t num_atoms;
    double v_min;
    double v_max;
    double* support;            /* Value support [num_atoms] */
    double delta_z;             /* Atom spacing */
} hala_categorical_dqn_t;

HALA_EXPORT hala_categorical_dqn_t* hala_categorical_dqn_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double learning_rate,
    double gamma,
    int32_t batch_size,
    int32_t buffer_capacity,
    int32_t target_update_freq,
    int32_t num_atoms,
    double v_min,
    double v_max,
    hala_exploration_t* exploration
);

HALA_EXPORT int32_t hala_categorical_dqn_select_action(
    hala_categorical_dqn_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT double hala_categorical_dqn_train_step(hala_categorical_dqn_t* agent);
HALA_EXPORT void hala_categorical_dqn_destroy(hala_categorical_dqn_t* agent);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_DQN_H */
