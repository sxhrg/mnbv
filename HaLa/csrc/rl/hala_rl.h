/**
 * hala_rl.h - Main Header for HaLa Reinforcement Learning Module
 *
 * This is the main entry point for the HaLa RL library.
 * Include this file to access all RL functionality.
 *
 * Features:
 *   - Tabular RL (Q-Learning, SARSA, Monte Carlo, TD, Policy/Value Iteration)
 *   - Deep RL (DQN family, Policy Gradients, Actor-Critic)
 *   - Model-Based RL (Dyna-Q, World Models, MPC, MBPO, PETS, Dreamer)
 *   - Multi-Agent RL (MADDPG, QMIX, VDN, COMA, CommNet)
 *   - Standard environments (CartPole, MountainCar, GridWorld, etc.)
 *   - Training utilities and tools
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_H
#define HALA_RL_H

/* Core RL infrastructure */
#include "hala_rl_core.h"

/* Tabular RL algorithms */
#include "hala_rl_tabular.h"

/* Deep Q-Network family */
#include "hala_rl_dqn.h"

/* Policy gradient methods */
#include "hala_rl_policy_gradient.h"

/* Model-based RL */
#include "hala_rl_model_based.h"

/* Multi-agent RL */
#include "hala_rl_multi_agent.h"

/* Standard environments */
#include "hala_rl_envs.h"

/* Utilities and training tools */
#include "hala_rl_utils.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Library Information                                                */
/* ================================================================== */

#define HALA_RL_VERSION_MAJOR 1
#define HALA_RL_VERSION_MINOR 0
#define HALA_RL_VERSION_PATCH 0

HALA_EXPORT const char* hala_rl_version(void);
HALA_EXPORT const char* hala_rl_build_info(void);

/* ================================================================== */
/*  Initialization and Cleanup                                         */
/* ================================================================== */

HALA_EXPORT void hala_rl_init(void);
HALA_EXPORT void hala_rl_cleanup(void);

/* ================================================================== */
/*  Quick Start Examples                                               */
/* ================================================================== */

/*
 * Example 1: Q-Learning on GridWorld
 *
 * hala_env_t* env = hala_gridworld_create(10, 10, 9, 9, NULL, 0);
 * hala_exploration_t* exploration = hala_exploration_epsilon_greedy(0.1, 0.01, 0.995);
 * hala_qlearning_t* agent = hala_qlearning_create(100, 4, 0.1, 0.99, exploration);
 *
 * for (int episode = 0; episode < 1000; episode++) {
 *     hala_array_t* state = hala_env_reset(env, 0);
 *     bool done = false;
 *
 *     while (!done) {
 *         int action = hala_qlearning_select_action(agent, state->data[0]);
 *         hala_step_result_t* result = hala_env_step(env, action);
 *         hala_qlearning_update(agent, state->data[0], action,
 *                               result->reward, result->state->data[0], result->done);
 *         done = result->done;
 *         state = result->state;
 *     }
 *     hala_exploration_decay(exploration);
 * }
 */

/*
 * Example 2: DQN on CartPole
 *
 * hala_env_t* env = hala_cartpole_create();
 * hala_exploration_t* exploration = hala_exploration_epsilon_greedy(1.0, 0.01, 0.995);
 * hala_dqn_t* agent = hala_dqn_create(4, 2, 128, 0.001, 0.99, 32, 10000, 100, exploration);
 *
 * for (int episode = 0; episode < 1000; episode++) {
 *     hala_array_t* state = hala_env_reset(env, 0);
 *     bool done = false;
 *     double total_reward = 0;
 *
 *     while (!done) {
 *         int action = hala_dqn_select_action(agent, state, true);
 *         hala_step_result_t* result = hala_env_step(env, action);
 *         hala_dqn_store_transition(agent, state, action, result->reward,
 *                                   result->state, result->done);
 *
 *         if (hala_replay_buffer_size(agent->replay_buffer) > 32) {
 *             hala_dqn_train_step(agent);
 *         }
 *
 *         total_reward += result->reward;
 *         done = result->done;
 *         state = result->state;
 *     }
 *     hala_exploration_decay(exploration);
 * }
 */

/*
 * Example 3: PPO on Continuous Control
 *
 * hala_env_t* env = hala_pendulum_create();
 * hala_ppo_t* agent = hala_ppo_create(3, 1, 64, 0.0003, 0.001, 0.99, 0.95,
 *                                     0.2, 0.01, 0.5, 64, 10, 2048);
 *
 * for (int episode = 0; episode < 1000; episode++) {
 *     hala_array_t* state = hala_env_reset(env, 0);
 *     bool done = false;
 *
 *     while (!done) {
 *         double log_prob, value;
 *         int action = hala_ppo_select_action(agent, state, &log_prob, &value);
 *         hala_step_result_t* result = hala_env_step(env, action);
 *         hala_ppo_store_step(agent, state, action, result->reward,
 *                            value, log_prob, result->done);
 *
 *         if (agent->buffer_pos >= agent->buffer_size) {
 *             hala_ppo_train_step(agent);
 *         }
 *
 *         done = result->done;
 *         state = result->state;
 *     }
 * }
 */

/*
 * Example 4: Multi-Agent MADDPG
 *
 * hala_ma_env_t* env = hala_ma_env_create(3, obs_spaces, action_spaces);
 * hala_maddpg_t* system = hala_maddpg_create(3, obs_dims, action_dims,
 *                                            128, 0.001, 0.001, 0.99, 0.01,
 *                                            64, 10000, 1.0);
 *
 * for (int episode = 0; episode < 1000; episode++) {
 *     hala_array_t** observations = hala_ma_env_reset(env, 0);
 *     bool done = false;
 *
 *     while (!done) {
 *         hala_array_t* actions[3];
 *         hala_maddpg_select_actions(system, observations, actions, true);
 *         hala_ma_step_result_t* result = hala_ma_env_step(env, actions);
 *         hala_maddpg_store_transition(system, observations, actions,
 *                                      result->rewards, result->observations,
 *                                      result->dones);
 *
 *         if (hala_ma_replay_buffer_size(system->replay_buffer) > 64) {
 *             hala_maddpg_train_step(system);
 *         }
 *
 *         done = result->global_done;
 *         observations = result->observations;
 *     }
 * }
 */

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_H */
