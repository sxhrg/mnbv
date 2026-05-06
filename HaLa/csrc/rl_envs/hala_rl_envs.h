/**
 * hala_rl_envs.h - HaLa RL Environments Library
 *
 * Complete reinforcement learning environment library with:
 * - Classic control environments (CartPole, MountainCar, Pendulum, Acrobot, LunarLander)
 * - Robotics environments (Reacher, Pusher, Humanoid)
 * - Atari game environments (Pong, Breakout, Space Invaders, Seaquest)
 * - Multi-agent environments (Cooperative Navigation, Predator-Prey, Traffic)
 * - Environment wrappers (Frame Stack, Normalization, Vectorization)
 *
 * OpenAI Gym compatible interface
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_ENVS_H
#define HALA_RL_ENVS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Core */
#include "core/env_base.h"
#include "core/env_wrappers.h"

/* Classic Control Environments */
#include "classic/cartpole.h"
#include "classic/mountaincar.h"
#include "classic/pendulum.h"
#include "classic/acrobot.h"
#include "classic/lunarlander.h"

/* Robotics Environments */
#include "robotics/reacher.h"
#include "robotics/pusher.h"
#include "robotics/humanoid.h"

/* Atari Environments */
#include "atari/atari_base.h"

/* Multi-Agent Environments */
#include "multi_agent/multi_agent_particle.h"

/* Environment Registry */
typedef enum {
    HALA_ENV_CARTPOLE,
    HALA_ENV_MOUNTAINCAR,
    HALA_ENV_PENDULUM,
    HALA_ENV_ACROBOT,
    HALA_ENV_LUNARLANDER,
    HALA_ENV_REACHER,
    HALA_ENV_PUSHER,
    HALA_ENV_HUMANOID,
    HALA_ENV_PONG,
    HALA_ENV_BREAKOUT,
    HALA_ENV_SPACE_INVADERS,
    HALA_ENV_SEAQUEST,
    HALA_ENV_COOPERATIVE_NAVIGATION,
    HALA_ENV_PREDATOR_PREY,
    HALA_ENV_TRAFFIC
} hala_env_type_t;

/* Environment factory */
hala_env_t* hala_env_make(hala_env_type_t type);
hala_env_t* hala_env_make_by_name(const char* name);
void hala_env_destroy_by_type(hala_env_t* env, hala_env_type_t type);

/* Utility functions */
void hala_env_print_info(hala_env_t* env);
void hala_env_test_random_policy(hala_env_t* env, int32_t num_episodes);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_ENVS_H */
