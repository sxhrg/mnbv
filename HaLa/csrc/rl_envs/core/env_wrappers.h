/**
 * env_wrappers.h - Environment Wrappers
 */
#ifndef HALA_RL_ENV_WRAPPERS_H
#define HALA_RL_ENV_WRAPPERS_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Frame Stack Wrapper */
typedef struct {
    hala_env_t* base_env;
    int32_t num_frames;
    hala_array_t** frame_buffer;
    int32_t buffer_pos;
} hala_frame_stack_wrapper_t;

hala_env_t* hala_frame_stack_wrapper_create(hala_env_t* base_env, int32_t num_frames);
void hala_frame_stack_wrapper_destroy(hala_env_t* env);

/* Reward Normalization Wrapper */
typedef struct {
    hala_env_t* base_env;
    double reward_mean;
    double reward_std;
    double reward_sum;
    double reward_sum_sq;
    int32_t count;
    double epsilon;
} hala_reward_norm_wrapper_t;

hala_env_t* hala_reward_norm_wrapper_create(hala_env_t* base_env, double epsilon);
void hala_reward_norm_wrapper_destroy(hala_env_t* env);

/* Observation Normalization Wrapper */
typedef struct {
    hala_env_t* base_env;
    hala_array_t* obs_mean;
    hala_array_t* obs_std;
    hala_array_t* obs_sum;
    hala_array_t* obs_sum_sq;
    int32_t count;
    double epsilon;
} hala_obs_norm_wrapper_t;

hala_env_t* hala_obs_norm_wrapper_create(hala_env_t* base_env, double epsilon);
void hala_obs_norm_wrapper_destroy(hala_env_t* env);

/* Time Limit Wrapper */
typedef struct {
    hala_env_t* base_env;
    int32_t max_steps;
    int32_t current_step;
} hala_time_limit_wrapper_t;

hala_env_t* hala_time_limit_wrapper_create(hala_env_t* base_env, int32_t max_steps);
void hala_time_limit_wrapper_destroy(hala_env_t* env);

/* Monitor Wrapper */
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

hala_env_t* hala_monitor_wrapper_create(hala_env_t* base_env, const char* log_file, int32_t log_capacity);
void hala_monitor_wrapper_destroy(hala_env_t* env);
void hala_monitor_wrapper_save_logs(hala_monitor_wrapper_t* wrapper);

/* Vectorized Environment */
typedef struct {
    hala_env_t** envs;
    int32_t num_envs;
    hala_space_t* observation_space;
    hala_space_t* action_space;
} hala_vec_env_t;

hala_vec_env_t* hala_vec_env_create(hala_env_t** envs, int32_t num_envs);
hala_array_t** hala_vec_env_reset(hala_vec_env_t* vec_env);
void hala_vec_env_step(hala_vec_env_t* vec_env, hala_array_t** actions,
                       hala_array_t** next_states, double* rewards, bool* dones);
void hala_vec_env_destroy(hala_vec_env_t* vec_env);

#ifdef __cplusplus
}
#endif

#endif
