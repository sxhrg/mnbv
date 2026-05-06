/**
 * hala_rl_policy_gradient.h - Policy Gradient Methods
 *
 * Implements policy gradient algorithms:
 *   - REINFORCE (Monte Carlo Policy Gradient)
 *   - REINFORCE with baseline
 *   - Actor-Critic
 *   - A2C (Advantage Actor-Critic)
 *   - A3C (Asynchronous Advantage Actor-Critic)
 *   - PPO (Proximal Policy Optimization)
 *   - TRPO (Trust Region Policy Optimization)
 *   - Natural Policy Gradient
 *   - SAC (Soft Actor-Critic)
 *   - TD3 (Twin Delayed DDPG)
 *   - DDPG (Deep Deterministic Policy Gradient)
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_POLICY_GRADIENT_H
#define HALA_RL_POLICY_GRADIENT_H

#include "hala_rl_core.h"
#include "../ml/hala_nn_layers.h"
#include "../ml/hala_optimizers.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Policy Network (for discrete actions)                             */
/* ================================================================== */

typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;         /* Outputs action probabilities */
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
} hala_policy_network_t;

HALA_EXPORT hala_policy_network_t* hala_policy_network_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim
);

HALA_EXPORT hala_tensor_t* hala_policy_network_forward(
    hala_policy_network_t* network,
    hala_tensor_t* state
);

HALA_EXPORT void hala_policy_network_destroy(hala_policy_network_t* network);

/* ================================================================== */
/*  Value Network (Critic)                                             */
/* ================================================================== */

typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;         /* Outputs single value */
    int32_t state_dim;
    int32_t hidden_dim;
} hala_value_network_t;

HALA_EXPORT hala_value_network_t* hala_value_network_create(
    int32_t state_dim,
    int32_t hidden_dim
);

HALA_EXPORT hala_tensor_t* hala_value_network_forward(
    hala_value_network_t* network,
    hala_tensor_t* state
);

HALA_EXPORT void hala_value_network_destroy(hala_value_network_t* network);

/* ================================================================== */
/*  REINFORCE                                                          */
/* ================================================================== */

typedef struct {
    hala_array_t* state;
    int32_t action;
    double reward;
    double log_prob;
} hala_reinforce_step_t;

typedef struct {
    hala_policy_network_t* policy;
    hala_optimizer_t* optimizer;
    double gamma;               /* Discount factor */
    double learning_rate;
    int32_t state_dim;
    int32_t action_dim;

    /* Episode buffer */
    hala_reinforce_step_t* episode_buffer;
    int32_t episode_capacity;
    int32_t episode_length;
} hala_reinforce_t;

HALA_EXPORT hala_reinforce_t* hala_reinforce_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double learning_rate,
    double gamma
);

HALA_EXPORT int32_t hala_reinforce_select_action(
    hala_reinforce_t* agent,
    hala_array_t* state,
    double* log_prob
);

HALA_EXPORT void hala_reinforce_store_step(
    hala_reinforce_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    double log_prob
);

HALA_EXPORT double hala_reinforce_train_episode(hala_reinforce_t* agent);
HALA_EXPORT void hala_reinforce_destroy(hala_reinforce_t* agent);

/* ================================================================== */
/*  Actor-Critic                                                       */
/* ================================================================== */

typedef struct {
    hala_policy_network_t* actor;
    hala_value_network_t* critic;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;

    double gamma;
    double actor_lr;
    double critic_lr;
    int32_t state_dim;
    int32_t action_dim;
} hala_actor_critic_t;

HALA_EXPORT hala_actor_critic_t* hala_actor_critic_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma
);

HALA_EXPORT int32_t hala_actor_critic_select_action(
    hala_actor_critic_t* agent,
    hala_array_t* state
);

HALA_EXPORT void hala_actor_critic_update(
    hala_actor_critic_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT void hala_actor_critic_destroy(hala_actor_critic_t* agent);

/* ================================================================== */
/*  A2C (Advantage Actor-Critic)                                       */
/* ================================================================== */

typedef struct {
    hala_array_t* state;
    int32_t action;
    double reward;
    double value;
    double log_prob;
    bool done;
} hala_a2c_step_t;

typedef struct {
    hala_policy_network_t* actor;
    hala_value_network_t* critic;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;

    double gamma;
    double actor_lr;
    double critic_lr;
    double entropy_coef;        /* Entropy regularization */
    double value_loss_coef;
    int32_t state_dim;
    int32_t action_dim;
    int32_t n_steps;            /* Number of steps before update */

    /* Step buffer */
    hala_a2c_step_t* step_buffer;
    int32_t buffer_capacity;
    int32_t buffer_size;
} hala_a2c_t;

HALA_EXPORT hala_a2c_t* hala_a2c_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    double entropy_coef,
    double value_loss_coef,
    int32_t n_steps
);

HALA_EXPORT int32_t hala_a2c_select_action(
    hala_a2c_t* agent,
    hala_array_t* state,
    double* log_prob,
    double* value
);

HALA_EXPORT void hala_a2c_store_step(
    hala_a2c_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    double value,
    double log_prob,
    bool done
);

HALA_EXPORT double hala_a2c_train_step(hala_a2c_t* agent);
HALA_EXPORT void hala_a2c_destroy(hala_a2c_t* agent);

/* ================================================================== */
/*  A3C (Asynchronous Advantage Actor-Critic)                          */
/* ================================================================== */

typedef struct {
    hala_policy_network_t* global_actor;
    hala_value_network_t* global_critic;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;

    double gamma;
    double actor_lr;
    double critic_lr;
    double entropy_coef;
    int32_t state_dim;
    int32_t action_dim;
    int32_t n_steps;
    int32_t num_workers;

    /* Worker threads */
    void** workers;             /* Array of worker contexts */
    bool training;
} hala_a3c_t;

HALA_EXPORT hala_a3c_t* hala_a3c_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    double entropy_coef,
    int32_t n_steps,
    int32_t num_workers
);

HALA_EXPORT void hala_a3c_train(
    hala_a3c_t* agent,
    hala_env_t* env_template,
    int32_t max_episodes
);

HALA_EXPORT int32_t hala_a3c_select_action(
    hala_a3c_t* agent,
    hala_array_t* state
);

HALA_EXPORT void hala_a3c_stop_training(hala_a3c_t* agent);
HALA_EXPORT void hala_a3c_destroy(hala_a3c_t* agent);

/* ================================================================== */
/*  PPO (Proximal Policy Optimization)                                 */
/* ================================================================== */

typedef struct {
    hala_array_t* state;
    int32_t action;
    double reward;
    double value;
    double log_prob;
    bool done;
} hala_ppo_step_t;

typedef struct {
    hala_policy_network_t* actor;
    hala_value_network_t* critic;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;

    double gamma;
    double lambda;              /* GAE parameter */
    double clip_epsilon;        /* PPO clipping parameter */
    double actor_lr;
    double critic_lr;
    double entropy_coef;
    double value_loss_coef;
    int32_t state_dim;
    int32_t action_dim;
    int32_t batch_size;
    int32_t n_epochs;           /* Number of optimization epochs */
    int32_t buffer_size;

    /* Rollout buffer */
    hala_ppo_step_t* rollout_buffer;
    int32_t buffer_capacity;
    int32_t buffer_pos;
} hala_ppo_t;

HALA_EXPORT hala_ppo_t* hala_ppo_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    double lambda,
    double clip_epsilon,
    double entropy_coef,
    double value_loss_coef,
    int32_t batch_size,
    int32_t n_epochs,
    int32_t buffer_size
);

HALA_EXPORT int32_t hala_ppo_select_action(
    hala_ppo_t* agent,
    hala_array_t* state,
    double* log_prob,
    double* value
);

HALA_EXPORT void hala_ppo_store_step(
    hala_ppo_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    double value,
    double log_prob,
    bool done
);

HALA_EXPORT double hala_ppo_train_step(hala_ppo_t* agent);
HALA_EXPORT void hala_ppo_destroy(hala_ppo_t* agent);

/* ================================================================== */
/*  TRPO (Trust Region Policy Optimization)                            */
/* ================================================================== */

typedef struct {
    hala_policy_network_t* actor;
    hala_value_network_t* critic;
    hala_optimizer_t* critic_optimizer;

    double gamma;
    double lambda;              /* GAE parameter */
    double delta;               /* KL divergence constraint */
    double critic_lr;
    double damping;             /* Conjugate gradient damping */
    int32_t cg_iters;           /* Conjugate gradient iterations */
    int32_t state_dim;
    int32_t action_dim;
    int32_t buffer_size;

    /* Rollout buffer */
    hala_ppo_step_t* rollout_buffer;
    int32_t buffer_capacity;
    int32_t buffer_pos;
} hala_trpo_t;

HALA_EXPORT hala_trpo_t* hala_trpo_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double critic_lr,
    double gamma,
    double lambda,
    double delta,
    double damping,
    int32_t cg_iters,
    int32_t buffer_size
);

HALA_EXPORT int32_t hala_trpo_select_action(
    hala_trpo_t* agent,
    hala_array_t* state,
    double* log_prob,
    double* value
);

HALA_EXPORT void hala_trpo_store_step(
    hala_trpo_t* agent,
    hala_array_t* state,
    int32_t action,
    double reward,
    double value,
    double log_prob,
    bool done
);

HALA_EXPORT double hala_trpo_train_step(hala_trpo_t* agent);
HALA_EXPORT void hala_trpo_destroy(hala_trpo_t* agent);

/* ================================================================== */
/*  Continuous Action Networks (for DDPG, TD3, SAC)                    */
/* ================================================================== */

/* Actor network for continuous actions */
typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;         /* Outputs action values */
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
    double action_scale;
} hala_continuous_actor_t;

HALA_EXPORT hala_continuous_actor_t* hala_continuous_actor_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double action_scale
);

HALA_EXPORT hala_tensor_t* hala_continuous_actor_forward(
    hala_continuous_actor_t* network,
    hala_tensor_t* state
);

HALA_EXPORT void hala_continuous_actor_destroy(hala_continuous_actor_t* network);

/* Critic network for continuous actions (Q-function) */
typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;         /* Outputs Q-value */
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
} hala_continuous_critic_t;

HALA_EXPORT hala_continuous_critic_t* hala_continuous_critic_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim
);

HALA_EXPORT hala_tensor_t* hala_continuous_critic_forward(
    hala_continuous_critic_t* network,
    hala_tensor_t* state,
    hala_tensor_t* action
);

HALA_EXPORT void hala_continuous_critic_destroy(hala_continuous_critic_t* network);

/* ================================================================== */
/*  DDPG (Deep Deterministic Policy Gradient)                          */
/* ================================================================== */

typedef struct {
    hala_continuous_actor_t* actor;
    hala_continuous_actor_t* target_actor;
    hala_continuous_critic_t* critic;
    hala_continuous_critic_t* target_critic;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;
    hala_replay_buffer_t* replay_buffer;
    hala_exploration_t* exploration;    /* For action noise */

    int32_t state_dim;
    int32_t action_dim;
    double gamma;
    double tau;                 /* Soft update parameter */
    double actor_lr;
    double critic_lr;
    int32_t batch_size;
} hala_ddpg_t;

HALA_EXPORT hala_ddpg_t* hala_ddpg_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    double tau,
    int32_t batch_size,
    int32_t buffer_capacity,
    double action_scale,
    hala_exploration_t* exploration
);

HALA_EXPORT hala_array_t* hala_ddpg_select_action(
    hala_ddpg_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_ddpg_store_transition(
    hala_ddpg_t* agent,
    hala_array_t* state,
    hala_array_t* action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT double hala_ddpg_train_step(hala_ddpg_t* agent);
HALA_EXPORT void hala_ddpg_destroy(hala_ddpg_t* agent);

/* ================================================================== */
/*  TD3 (Twin Delayed DDPG)                                            */
/* ================================================================== */

typedef struct {
    hala_continuous_actor_t* actor;
    hala_continuous_actor_t* target_actor;
    hala_continuous_critic_t* critic1;
    hala_continuous_critic_t* critic2;
    hala_continuous_critic_t* target_critic1;
    hala_continuous_critic_t* target_critic2;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;
    hala_replay_buffer_t* replay_buffer;
    hala_exploration_t* exploration;

    int32_t state_dim;
    int32_t action_dim;
    double gamma;
    double tau;
    double actor_lr;
    double critic_lr;
    int32_t batch_size;
    int32_t policy_delay;       /* Delay policy updates */
    int32_t update_counter;
    double policy_noise;        /* Target policy smoothing */
    double noise_clip;
} hala_td3_t;

HALA_EXPORT hala_td3_t* hala_td3_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    double tau,
    int32_t batch_size,
    int32_t buffer_capacity,
    double action_scale,
    int32_t policy_delay,
    double policy_noise,
    double noise_clip,
    hala_exploration_t* exploration
);

HALA_EXPORT hala_array_t* hala_td3_select_action(
    hala_td3_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_td3_store_transition(
    hala_td3_t* agent,
    hala_array_t* state,
    hala_array_t* action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT double hala_td3_train_step(hala_td3_t* agent);
HALA_EXPORT void hala_td3_destroy(hala_td3_t* agent);

/* ================================================================== */
/*  SAC (Soft Actor-Critic)                                            */
/* ================================================================== */

/* Gaussian policy network for SAC */
typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* mean_fc;     /* Mean of Gaussian */
    hala_linear_t* log_std_fc;  /* Log std of Gaussian */
    int32_t state_dim;
    int32_t action_dim;
    int32_t hidden_dim;
    double action_scale;
    double log_std_min;
    double log_std_max;
} hala_sac_actor_t;

HALA_EXPORT hala_sac_actor_t* hala_sac_actor_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double action_scale
);

HALA_EXPORT void hala_sac_actor_forward(
    hala_sac_actor_t* network,
    hala_tensor_t* state,
    hala_tensor_t** action,
    hala_tensor_t** log_prob
);

HALA_EXPORT void hala_sac_actor_destroy(hala_sac_actor_t* network);

typedef struct {
    hala_sac_actor_t* actor;
    hala_continuous_critic_t* critic1;
    hala_continuous_critic_t* critic2;
    hala_continuous_critic_t* target_critic1;
    hala_continuous_critic_t* target_critic2;
    hala_optimizer_t* actor_optimizer;
    hala_optimizer_t* critic_optimizer;
    hala_replay_buffer_t* replay_buffer;

    int32_t state_dim;
    int32_t action_dim;
    double gamma;
    double tau;
    double actor_lr;
    double critic_lr;
    double alpha;               /* Temperature parameter */
    double target_entropy;      /* Target entropy for automatic tuning */
    bool auto_tune_alpha;
    int32_t batch_size;
} hala_sac_t;

HALA_EXPORT hala_sac_t* hala_sac_create(
    int32_t state_dim,
    int32_t action_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    double tau,
    double alpha,
    bool auto_tune_alpha,
    int32_t batch_size,
    int32_t buffer_capacity,
    double action_scale
);

HALA_EXPORT hala_array_t* hala_sac_select_action(
    hala_sac_t* agent,
    hala_array_t* state,
    bool training
);

HALA_EXPORT void hala_sac_store_transition(
    hala_sac_t* agent,
    hala_array_t* state,
    hala_array_t* action,
    double reward,
    hala_array_t* next_state,
    bool done
);

HALA_EXPORT double hala_sac_train_step(hala_sac_t* agent);
HALA_EXPORT void hala_sac_destroy(hala_sac_t* agent);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_POLICY_GRADIENT_H */
