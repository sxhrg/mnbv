/**
 * hala_rl_envs.h - Standard RL Environments
 *
 * Implements classic RL environments for testing and benchmarking:
 *   - CartPole
 *   - MountainCar
 *   - Pendulum
 *   - Acrobot
 *   - LunarLander
 *   - GridWorld
 *   - FrozenLake
 *   - Taxi
 *   - Cliff Walking
 *
 * All environments follow the Gym-compatible interface.
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_ENVS_H
#define HALA_RL_ENVS_H

#include "hala_rl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  CartPole Environment                                               */
/* ================================================================== */

typedef struct {
    double x;               /* Cart position */
    double x_dot;           /* Cart velocity */
    double theta;           /* Pole angle */
    double theta_dot;       /* Pole angular velocity */
    int32_t steps;
    uint64_t seed;

    /* Physics parameters */
    double gravity;
    double mass_cart;
    double mass_pole;
    double length;
    double force_mag;
    double tau;             /* Time step */

    /* Termination conditions */
    double theta_threshold;
    double x_threshold;
    int32_t max_steps;
} hala_cartpole_env_t;

HALA_EXPORT hala_env_t* hala_cartpole_create(void);
HALA_EXPORT void hala_cartpole_destroy(hala_cartpole_env_t* env);

/* ================================================================== */
/*  MountainCar Environment                                            */
/* ================================================================== */

typedef struct {
    double position;        /* Car position */
    double velocity;        /* Car velocity */
    int32_t steps;
    uint64_t seed;

    /* Environment parameters */
    double min_position;
    double max_position;
    double max_speed;
    double goal_position;
    double goal_velocity;
    double force;
    double gravity;
    int32_t max_steps;
} hala_mountaincar_env_t;

HALA_EXPORT hala_env_t* hala_mountaincar_create(void);
HALA_EXPORT void hala_mountaincar_destroy(hala_mountaincar_env_t* env);

/* ================================================================== */
/*  Pendulum Environment                                               */
/* ================================================================== */

typedef struct {
    double theta;           /* Angle */
    double theta_dot;       /* Angular velocity */
    int32_t steps;
    uint64_t seed;

    /* Physics parameters */
    double max_speed;
    double max_torque;
    double dt;
    double g;               /* Gravity */
    double m;               /* Mass */
    double l;               /* Length */
    int32_t max_steps;
} hala_pendulum_env_t;

HALA_EXPORT hala_env_t* hala_pendulum_create(void);
HALA_EXPORT void hala_pendulum_destroy(hala_pendulum_env_t* env);

/* ================================================================== */
/*  Acrobot Environment                                                */
/* ================================================================== */

typedef struct {
    double theta1;          /* First joint angle */
    double theta2;          /* Second joint angle */
    double theta1_dot;      /* First joint velocity */
    double theta2_dot;      /* Second joint velocity */
    int32_t steps;
    uint64_t seed;

    /* Physics parameters */
    double link_length_1;
    double link_length_2;
    double link_mass_1;
    double link_mass_2;
    double link_com_1;
    double link_com_2;
    double link_moi;        /* Moment of inertia */
    double max_vel_1;
    double max_vel_2;
    double torque_noise_max;
    double dt;
    int32_t max_steps;
} hala_acrobot_env_t;

HALA_EXPORT hala_env_t* hala_acrobot_create(void);
HALA_EXPORT void hala_acrobot_destroy(hala_acrobot_env_t* env);

/* ================================================================== */
/*  GridWorld Environment                                              */
/* ================================================================== */

typedef struct {
    int32_t width;
    int32_t height;
    int32_t agent_x;
    int32_t agent_y;
    int32_t goal_x;
    int32_t goal_y;
    int32_t* obstacles;     /* Flattened 2D array */
    int32_t steps;
    uint64_t seed;
    int32_t max_steps;
    double step_reward;
    double goal_reward;
    double obstacle_reward;
} hala_gridworld_env_t;

HALA_EXPORT hala_env_t* hala_gridworld_create(
    int32_t width,
    int32_t height,
    int32_t goal_x,
    int32_t goal_y,
    const int32_t* obstacles,
    int32_t num_obstacles
);

HALA_EXPORT void hala_gridworld_destroy(hala_gridworld_env_t* env);

/* ================================================================== */
/*  FrozenLake Environment                                             */
/* ================================================================== */

typedef enum {
    HALA_FROZEN_LAKE_START = 0,
    HALA_FROZEN_LAKE_FROZEN = 1,
    HALA_FROZEN_LAKE_HOLE = 2,
    HALA_FROZEN_LAKE_GOAL = 3
} hala_frozen_lake_cell_t;

typedef struct {
    int32_t width;
    int32_t height;
    int32_t agent_pos;
    hala_frozen_lake_cell_t* grid;
    bool is_slippery;       /* Stochastic transitions */
    int32_t steps;
    uint64_t seed;
    int32_t max_steps;
} hala_frozenlake_env_t;

HALA_EXPORT hala_env_t* hala_frozenlake_create(
    int32_t width,
    int32_t height,
    bool is_slippery
);

HALA_EXPORT void hala_frozenlake_destroy(hala_frozenlake_env_t* env);

/* ================================================================== */
/*  Taxi Environment                                                   */
/* ================================================================== */

typedef struct {
    int32_t taxi_row;
    int32_t taxi_col;
    int32_t passenger_location;  /* 0-4: R, G, Y, B, in taxi */
    int32_t destination;         /* 0-3: R, G, Y, B */
    int32_t steps;
    uint64_t seed;
    int32_t max_steps;

    /* Grid size */
    int32_t num_rows;
    int32_t num_cols;

    /* Locations */
    int32_t locations[4][2];    /* R, G, Y, B positions */
} hala_taxi_env_t;

HALA_EXPORT hala_env_t* hala_taxi_create(void);
HALA_EXPORT void hala_taxi_destroy(hala_taxi_env_t* env);

/* ================================================================== */
/*  Cliff Walking Environment                                          */
/* ================================================================== */

typedef struct {
    int32_t width;
    int32_t height;
    int32_t agent_x;
    int32_t agent_y;
    int32_t start_x;
    int32_t start_y;
    int32_t goal_x;
    int32_t goal_y;
    int32_t cliff_start_x;
    int32_t cliff_end_x;
    int32_t cliff_y;
    int32_t steps;
    uint64_t seed;
    int32_t max_steps;
} hala_cliffwalking_env_t;

HALA_EXPORT hala_env_t* hala_cliffwalking_create(void);
HALA_EXPORT void hala_cliffwalking_destroy(hala_cliffwalking_env_t* env);

/* ================================================================== */
/*  LunarLander Environment (simplified)                               */
/* ================================================================== */

typedef struct {
    double x;               /* Horizontal position */
    double y;               /* Vertical position */
    double vx;              /* Horizontal velocity */
    double vy;              /* Vertical velocity */
    double angle;           /* Lander angle */
    double angular_vel;     /* Angular velocity */
    bool left_leg_contact;
    bool right_leg_contact;
    int32_t steps;
    uint64_t seed;

    /* Physics parameters */
    double gravity;
    double main_engine_power;
    double side_engine_power;
    double lander_mass;
    double dt;
    int32_t max_steps;

    /* Landing pad */
    double pad_x;
    double pad_y;
    double pad_width;
} hala_lunarlander_env_t;

HALA_EXPORT hala_env_t* hala_lunarlander_create(void);
HALA_EXPORT void hala_lunarlander_destroy(hala_lunarlander_env_t* env);

/* ================================================================== */
/*  Bandit Environments                                                */
/* ================================================================== */

/* K-Armed Bandit */
typedef struct {
    int32_t num_arms;
    double* true_values;    /* True reward means */
    double* estimated_values;
    int32_t* action_counts;
    int32_t total_steps;
    uint64_t seed;
    bool stationary;        /* Whether rewards are stationary */
} hala_bandit_env_t;

HALA_EXPORT hala_env_t* hala_bandit_create(
    int32_t num_arms,
    bool stationary
);

HALA_EXPORT void hala_bandit_destroy(hala_bandit_env_t* env);

/* Contextual Bandit */
typedef struct {
    int32_t num_arms;
    int32_t context_dim;
    double** arm_weights;   /* [num_arms][context_dim] */
    double* context;        /* Current context */
    int32_t total_steps;
    uint64_t seed;
} hala_contextual_bandit_env_t;

HALA_EXPORT hala_env_t* hala_contextual_bandit_create(
    int32_t num_arms,
    int32_t context_dim
);

HALA_EXPORT void hala_contextual_bandit_destroy(
    hala_contextual_bandit_env_t* env
);

/* ================================================================== */
/*  Environment Wrappers                                               */
/* ================================================================== */

/* Frame stacking wrapper */
typedef struct {
    hala_env_t* base_env;
    int32_t num_frames;
    hala_array_t** frame_buffer;
    int32_t buffer_pos;
} hala_frame_stack_wrapper_t;

HALA_EXPORT hala_env_t* hala_frame_stack_wrapper_create(
    hala_env_t* base_env,
    int32_t num_frames
);

/* Reward normalization wrapper */
typedef struct {
    hala_env_t* base_env;
    double reward_mean;
    double reward_std;
    double reward_sum;
    double reward_sum_sq;
    int32_t count;
    double epsilon;
} hala_reward_norm_wrapper_t;

HALA_EXPORT hala_env_t* hala_reward_norm_wrapper_create(
    hala_env_t* base_env,
    double epsilon
);

/* Observation normalization wrapper */
typedef struct {
    hala_env_t* base_env;
    hala_array_t* obs_mean;
    hala_array_t* obs_std;
    hala_array_t* obs_sum;
    hala_array_t* obs_sum_sq;
    int32_t count;
    double epsilon;
} hala_obs_norm_wrapper_t;

HALA_EXPORT hala_env_t* hala_obs_norm_wrapper_create(
    hala_env_t* base_env,
    double epsilon
);

/* Time limit wrapper */
typedef struct {
    hala_env_t* base_env;
    int32_t max_steps;
    int32_t current_step;
} hala_time_limit_wrapper_t;

HALA_EXPORT hala_env_t* hala_time_limit_wrapper_create(
    hala_env_t* base_env,
    int32_t max_steps
);

/* Monitor wrapper (for logging) */
typedef struct {
    hala_env_t* base_env;
    double episode_reward;
    int32_t episode_length;
    int32_t total_episodes;
    double* episode_rewards;
    int32_t* episode_lengths;
    int32_t log_capacity;
    const char* log_file;
} hala_monitor_wrapper_t;

HALA_EXPORT hala_env_t* hala_monitor_wrapper_create(
    hala_env_t* base_env,
    const char* log_file,
    int32_t log_capacity
);

HALA_EXPORT void hala_monitor_wrapper_save_logs(hala_monitor_wrapper_t* wrapper);

/* ================================================================== */
/*  Vectorized Environments                                            */
/* ================================================================== */

typedef struct {
    hala_env_t** envs;
    int32_t num_envs;
    hala_space_t* observation_space;
    hala_space_t* action_space;
} hala_vec_env_t;

HALA_EXPORT hala_vec_env_t* hala_vec_env_create(
    hala_env_t** envs,
    int32_t num_envs
);

HALA_EXPORT hala_array_t** hala_vec_env_reset(hala_vec_env_t* vec_env);

HALA_EXPORT void hala_vec_env_step(
    hala_vec_env_t* vec_env,
    hala_array_t** actions,
    hala_array_t** next_states,
    double* rewards,
    bool* dones
);

HALA_EXPORT void hala_vec_env_destroy(hala_vec_env_t* vec_env);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_ENVS_H */
