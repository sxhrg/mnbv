/**
 * hala_rl_multi_agent.h - Multi-Agent Reinforcement Learning
 *
 * Implements multi-agent RL algorithms:
 *   - Independent Learning (IL)
 *   - Centralized Training Decentralized Execution (CTDE)
 *   - MADDPG (Multi-Agent DDPG)
 *   - QMIX (Q-value mixing)
 *   - VDN (Value Decomposition Networks)
 *   - COMA (Counterfactual Multi-Agent Policy Gradients)
 *   - Communication protocols
 *   - Cooperative and competitive scenarios
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_MULTI_AGENT_H
#define HALA_RL_MULTI_AGENT_H

#include "hala_rl_core.h"
#include "hala_rl_policy_gradient.h"
#include "../ml/hala_nn_layers.h"
#include "../ml/hala_optimizers.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Multi-Agent Environment Interface                                  */
/* ================================================================== */

typedef struct {
    hala_array_t** observations;    /* [num_agents] */
    double* rewards;                /* [num_agents] */
    bool* dones;                    /* [num_agents] */
    bool global_done;
    void* info;
} hala_ma_step_result_t;

typedef struct hala_ma_env_t hala_ma_env_t;

typedef struct {
    /* Virtual function table */
    hala_array_t** (*reset)(hala_ma_env_t* env, uint64_t seed);
    hala_ma_step_result_t* (*step)(hala_ma_env_t* env, hala_array_t** actions);
    void (*render)(hala_ma_env_t* env);
    void (*close)(hala_ma_env_t* env);

    /* Environment properties */
    int32_t num_agents;
    hala_space_t** observation_spaces;  /* [num_agents] */
    hala_space_t** action_spaces;       /* [num_agents] */
    void* env_data;
} hala_ma_env_t;

HALA_EXPORT hala_ma_env_t* hala_ma_env_create(
    int32_t num_agents,
    hala_space_t** observation_spaces,
    hala_space_t** action_spaces
);

HALA_EXPORT hala_array_t** hala_ma_env_reset(hala_ma_env_t* env, uint64_t seed);
HALA_EXPORT hala_ma_step_result_t* hala_ma_env_step(
    hala_ma_env_t* env,
    hala_array_t** actions
);

HALA_EXPORT void hala_ma_env_destroy(hala_ma_env_t* env);
HALA_EXPORT void hala_ma_step_result_destroy(hala_ma_step_result_t* result);

/* ================================================================== */
/*  Multi-Agent Replay Buffer                                          */
/* ================================================================== */

typedef struct {
    hala_array_t** observations;    /* [num_agents] */
    hala_array_t** actions;         /* [num_agents] */
    double* rewards;                /* [num_agents] */
    hala_array_t** next_observations; /* [num_agents] */
    bool* dones;                    /* [num_agents] */
    int32_t num_agents;
} hala_ma_transition_t;

typedef struct {
    hala_ma_transition_t** transitions;
    int32_t capacity;
    int32_t size;
    int32_t position;
    int32_t num_agents;
    uint64_t seed;
} hala_ma_replay_buffer_t;

HALA_EXPORT hala_ma_replay_buffer_t* hala_ma_replay_buffer_create(
    int32_t capacity,
    int32_t num_agents
);

HALA_EXPORT void hala_ma_replay_buffer_add(
    hala_ma_replay_buffer_t* buffer,
    hala_array_t** observations,
    hala_array_t** actions,
    double* rewards,
    hala_array_t** next_observations,
    bool* dones
);

HALA_EXPORT hala_ma_transition_t** hala_ma_replay_buffer_sample(
    hala_ma_replay_buffer_t* buffer,
    int32_t batch_size,
    int32_t* actual_size
);

HALA_EXPORT void hala_ma_replay_buffer_destroy(hala_ma_replay_buffer_t* buffer);

/* ================================================================== */
/*  Independent Learning (IL)                                          */
/* ================================================================== */

typedef struct {
    int32_t num_agents;
    void** agents;              /* Array of individual RL agents (DQN, PPO, etc.) */
    int32_t* observation_dims;
    int32_t* action_dims;
    char* agent_type;           /* "dqn", "ppo", "sac", etc. */
} hala_independent_learning_t;

HALA_EXPORT hala_independent_learning_t* hala_independent_learning_create(
    int32_t num_agents,
    const int32_t* observation_dims,
    const int32_t* action_dims,
    const char* agent_type,
    void* agent_config
);

HALA_EXPORT void hala_independent_learning_select_actions(
    hala_independent_learning_t* system,
    hala_array_t** observations,
    hala_array_t** actions,
    bool training
);

HALA_EXPORT void hala_independent_learning_update(
    hala_independent_learning_t* system,
    hala_array_t** observations,
    hala_array_t** actions,
    double* rewards,
    hala_array_t** next_observations,
    bool* dones
);

HALA_EXPORT void hala_independent_learning_destroy(
    hala_independent_learning_t* system
);

/* ================================================================== */
/*  MADDPG (Multi-Agent DDPG)                                          */
/* ================================================================== */

typedef struct {
    hala_continuous_actor_t* actor;
    hala_continuous_actor_t* target_actor;
    int32_t observation_dim;
    int32_t action_dim;
} hala_maddpg_agent_t;

typedef struct {
    hala_continuous_critic_t* critic;
    hala_continuous_critic_t* target_critic;
    int32_t total_observation_dim;
    int32_t total_action_dim;
} hala_maddpg_critic_t;

typedef struct {
    int32_t num_agents;
    hala_maddpg_agent_t** agents;
    hala_maddpg_critic_t** critics;     /* One critic per agent */
    hala_optimizer_t** actor_optimizers;
    hala_optimizer_t** critic_optimizers;
    hala_ma_replay_buffer_t* replay_buffer;
    hala_exploration_t** explorations;

    int32_t* observation_dims;
    int32_t* action_dims;
    int32_t total_observation_dim;
    int32_t total_action_dim;
    double gamma;
    double tau;
    double actor_lr;
    double critic_lr;
    int32_t batch_size;
} hala_maddpg_t;

HALA_EXPORT hala_maddpg_t* hala_maddpg_create(
    int32_t num_agents,
    const int32_t* observation_dims,
    const int32_t* action_dims,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    double tau,
    int32_t batch_size,
    int32_t buffer_capacity,
    double action_scale
);

HALA_EXPORT void hala_maddpg_select_actions(
    hala_maddpg_t* system,
    hala_array_t** observations,
    hala_array_t** actions,
    bool training
);

HALA_EXPORT void hala_maddpg_store_transition(
    hala_maddpg_t* system,
    hala_array_t** observations,
    hala_array_t** actions,
    double* rewards,
    hala_array_t** next_observations,
    bool* dones
);

HALA_EXPORT double hala_maddpg_train_step(hala_maddpg_t* system);
HALA_EXPORT void hala_maddpg_destroy(hala_maddpg_t* system);

/* ================================================================== */
/*  QMIX (Q-value Mixing Network)                                      */
/* ================================================================== */

typedef struct {
    hala_linear_t* fc1;
    hala_linear_t* fc2;
    hala_linear_t* fc3;
    int32_t observation_dim;
    int32_t action_dim;
} hala_qmix_agent_network_t;

HALA_EXPORT hala_qmix_agent_network_t* hala_qmix_agent_network_create(
    int32_t observation_dim,
    int32_t action_dim,
    int32_t hidden_dim
);

HALA_EXPORT hala_tensor_t* hala_qmix_agent_network_forward(
    hala_qmix_agent_network_t* network,
    hala_tensor_t* observation
);

HALA_EXPORT void hala_qmix_agent_network_destroy(
    hala_qmix_agent_network_t* network
);

/* Mixing network that combines individual Q-values */
typedef struct {
    hala_linear_t* hyper_w1;    /* Hypernetwork for weights */
    hala_linear_t* hyper_w2;
    hala_linear_t* hyper_b1;    /* Hypernetwork for biases */
    hala_linear_t* hyper_b2;
    int32_t num_agents;
    int32_t state_dim;
    int32_t embed_dim;
} hala_qmix_mixing_network_t;

HALA_EXPORT hala_qmix_mixing_network_t* hala_qmix_mixing_network_create(
    int32_t num_agents,
    int32_t state_dim,
    int32_t embed_dim
);

HALA_EXPORT hala_tensor_t* hala_qmix_mixing_network_forward(
    hala_qmix_mixing_network_t* network,
    hala_tensor_t* agent_q_values,  /* [batch, num_agents] */
    hala_tensor_t* state            /* [batch, state_dim] */
);

HALA_EXPORT void hala_qmix_mixing_network_destroy(
    hala_qmix_mixing_network_t* network
);

typedef struct {
    int32_t num_agents;
    hala_qmix_agent_network_t** agent_networks;
    hala_qmix_agent_network_t** target_agent_networks;
    hala_qmix_mixing_network_t* mixing_network;
    hala_qmix_mixing_network_t* target_mixing_network;
    hala_optimizer_t* optimizer;
    hala_ma_replay_buffer_t* replay_buffer;
    hala_exploration_t** explorations;

    int32_t* observation_dims;
    int32_t* action_dims;
    int32_t state_dim;
    double gamma;
    int32_t batch_size;
    int32_t target_update_freq;
    int32_t steps;
} hala_qmix_t;

HALA_EXPORT hala_qmix_t* hala_qmix_create(
    int32_t num_agents,
    const int32_t* observation_dims,
    const int32_t* action_dims,
    int32_t state_dim,
    int32_t hidden_dim,
    int32_t embed_dim,
    double learning_rate,
    double gamma,
    int32_t batch_size,
    int32_t buffer_capacity,
    int32_t target_update_freq
);

HALA_EXPORT void hala_qmix_select_actions(
    hala_qmix_t* system,
    hala_array_t** observations,
    int32_t* actions,
    bool training
);

HALA_EXPORT void hala_qmix_store_transition(
    hala_qmix_t* system,
    hala_array_t** observations,
    int32_t* actions,
    double* rewards,
    hala_array_t** next_observations,
    bool* dones,
    hala_array_t* state,
    hala_array_t* next_state
);

HALA_EXPORT double hala_qmix_train_step(hala_qmix_t* system);
HALA_EXPORT void hala_qmix_destroy(hala_qmix_t* system);

/* ================================================================== */
/*  VDN (Value Decomposition Networks)                                 */
/* ================================================================== */

typedef struct {
    int32_t num_agents;
    hala_qmix_agent_network_t** agent_networks;
    hala_qmix_agent_network_t** target_agent_networks;
    hala_optimizer_t* optimizer;
    hala_ma_replay_buffer_t* replay_buffer;
    hala_exploration_t** explorations;

    int32_t* observation_dims;
    int32_t* action_dims;
    double gamma;
    int32_t batch_size;
    int32_t target_update_freq;
    int32_t steps;
} hala_vdn_t;

HALA_EXPORT hala_vdn_t* hala_vdn_create(
    int32_t num_agents,
    const int32_t* observation_dims,
    const int32_t* action_dims,
    int32_t hidden_dim,
    double learning_rate,
    double gamma,
    int32_t batch_size,
    int32_t buffer_capacity,
    int32_t target_update_freq
);

HALA_EXPORT void hala_vdn_select_actions(
    hala_vdn_t* system,
    hala_array_t** observations,
    int32_t* actions,
    bool training
);

HALA_EXPORT void hala_vdn_store_transition(
    hala_vdn_t* system,
    hala_array_t** observations,
    int32_t* actions,
    double* rewards,
    hala_array_t** next_observations,
    bool* dones
);

HALA_EXPORT double hala_vdn_train_step(hala_vdn_t* system);
HALA_EXPORT void hala_vdn_destroy(hala_vdn_t* system);

/* ================================================================== */
/*  COMA (Counterfactual Multi-Agent Policy Gradients)                 */
/* ================================================================== */

typedef struct {
    int32_t num_agents;
    hala_policy_network_t** actors;
    hala_optimizer_t** actor_optimizers;

    /* Centralized critic */
    hala_linear_t* critic_fc1;
    hala_linear_t* critic_fc2;
    hala_linear_t* critic_fc3;
    hala_optimizer_t* critic_optimizer;

    int32_t* observation_dims;
    int32_t* action_dims;
    int32_t state_dim;
    double gamma;
    double actor_lr;
    double critic_lr;
    int32_t batch_size;
} hala_coma_t;

HALA_EXPORT hala_coma_t* hala_coma_create(
    int32_t num_agents,
    const int32_t* observation_dims,
    const int32_t* action_dims,
    int32_t state_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma,
    int32_t batch_size
);

HALA_EXPORT void hala_coma_select_actions(
    hala_coma_t* system,
    hala_array_t** observations,
    int32_t* actions
);

HALA_EXPORT void hala_coma_update(
    hala_coma_t* system,
    hala_array_t** observations,
    int32_t* actions,
    double* rewards,
    hala_array_t** next_observations,
    bool* dones,
    hala_array_t* state,
    hala_array_t* next_state
);

HALA_EXPORT void hala_coma_destroy(hala_coma_t* system);

/* ================================================================== */
/*  Communication Protocol                                             */
/* ================================================================== */

typedef enum {
    HALA_COMM_NONE,
    HALA_COMM_BROADCAST,
    HALA_COMM_TARGETED,
    HALA_COMM_LEARNED
} hala_comm_type_t;

typedef struct {
    hala_linear_t* message_encoder;
    hala_linear_t* message_decoder;
    hala_multihead_attention_t* attention;
    int32_t observation_dim;
    int32_t message_dim;
    int32_t num_agents;
} hala_comm_module_t;

HALA_EXPORT hala_comm_module_t* hala_comm_module_create(
    int32_t observation_dim,
    int32_t message_dim,
    int32_t num_agents
);

HALA_EXPORT hala_tensor_t* hala_comm_module_forward(
    hala_comm_module_t* module,
    hala_tensor_t* observations,    /* [num_agents, observation_dim] */
    hala_tensor_t* messages         /* [num_agents, message_dim] or NULL */
);

HALA_EXPORT void hala_comm_module_destroy(hala_comm_module_t* module);

/* ================================================================== */
/*  CommNet (Communication Network)                                    */
/* ================================================================== */

typedef struct {
    int32_t num_agents;
    hala_comm_module_t* comm_module;
    hala_policy_network_t** actors;
    hala_value_network_t* critic;
    hala_optimizer_t** actor_optimizers;
    hala_optimizer_t* critic_optimizer;

    int32_t* observation_dims;
    int32_t* action_dims;
    int32_t message_dim;
    double gamma;
    double actor_lr;
    double critic_lr;
} hala_commnet_t;

HALA_EXPORT hala_commnet_t* hala_commnet_create(
    int32_t num_agents,
    const int32_t* observation_dims,
    const int32_t* action_dims,
    int32_t message_dim,
    int32_t hidden_dim,
    double actor_lr,
    double critic_lr,
    double gamma
);

HALA_EXPORT void hala_commnet_select_actions(
    hala_commnet_t* system,
    hala_array_t** observations,
    int32_t* actions
);

HALA_EXPORT void hala_commnet_update(
    hala_commnet_t* system,
    hala_array_t** observations,
    int32_t* actions,
    double* rewards,
    hala_array_t** next_observations,
    bool* dones
);

HALA_EXPORT void hala_commnet_destroy(hala_commnet_t* system);

/* ================================================================== */
/*  Utility Functions                                                  */
/* ================================================================== */

/* Compute team reward (sum of individual rewards) */
HALA_EXPORT double hala_compute_team_reward(const double* rewards, int32_t num_agents);

/* Compute mean reward */
HALA_EXPORT double hala_compute_mean_reward(const double* rewards, int32_t num_agents);

/* Check if all agents are done */
HALA_EXPORT bool hala_all_agents_done(const bool* dones, int32_t num_agents);

/* Concatenate observations from all agents */
HALA_EXPORT hala_array_t* hala_concatenate_observations(
    hala_array_t** observations,
    int32_t num_agents
);

/* Concatenate actions from all agents */
HALA_EXPORT hala_array_t* hala_concatenate_actions(
    hala_array_t** actions,
    int32_t num_agents
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_MULTI_AGENT_H */
