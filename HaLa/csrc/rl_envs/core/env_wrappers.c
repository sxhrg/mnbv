/**
 * env_wrappers.c - Environment Wrappers Implementation
 */
#include "env_wrappers.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

/* ================================================================== */
/*  Frame Stack Wrapper                                               */
/* ================================================================== */

static hala_array_t* frame_stack_reset(hala_env_t* env, uint64_t seed) {
    hala_frame_stack_wrapper_t* wrapper = (hala_frame_stack_wrapper_t*)env->state;
    hala_array_t* obs = wrapper->base_env->reset(wrapper->base_env, seed);

    /* Fill buffer with initial observation */
    for (int i = 0; i < wrapper->num_frames; i++) {
        if (wrapper->frame_buffer[i]) {
            hala_array_destroy(wrapper->frame_buffer[i]);
        }
        wrapper->frame_buffer[i] = hala_array_copy(obs);
    }
    wrapper->buffer_pos = 0;

    /* Stack frames */
    int32_t stacked_shape[2] = {wrapper->num_frames * obs->shape[0], 1};
    hala_array_t* stacked = hala_array_create(stacked_shape, 1);
    for (int i = 0; i < wrapper->num_frames; i++) {
        memcpy(stacked->data + i * obs->size, wrapper->frame_buffer[i]->data, obs->size * sizeof(double));
    }

    hala_array_destroy(obs);
    return stacked;
}

static hala_step_result_t* frame_stack_step(hala_env_t* env, hala_array_t* action) {
    hala_frame_stack_wrapper_t* wrapper = (hala_frame_stack_wrapper_t*)env->state;
    hala_step_result_t* result = wrapper->base_env->step(wrapper->base_env, action);

    /* Update buffer */
    if (wrapper->frame_buffer[wrapper->buffer_pos]) {
        hala_array_destroy(wrapper->frame_buffer[wrapper->buffer_pos]);
    }
    wrapper->frame_buffer[wrapper->buffer_pos] = hala_array_copy(result->observation);
    wrapper->buffer_pos = (wrapper->buffer_pos + 1) % wrapper->num_frames;

    /* Stack frames */
    int32_t stacked_shape[2] = {wrapper->num_frames * result->observation->shape[0], 1};
    hala_array_t* stacked = hala_array_create(stacked_shape, 1);
    for (int i = 0; i < wrapper->num_frames; i++) {
        int idx = (wrapper->buffer_pos + i) % wrapper->num_frames;
        memcpy(stacked->data + i * result->observation->size,
               wrapper->frame_buffer[idx]->data,
               result->observation->size * sizeof(double));
    }

    hala_array_destroy(result->observation);
    result->observation = stacked;

    return result;
}

hala_env_t* hala_frame_stack_wrapper_create(hala_env_t* base_env, int32_t num_frames) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_frame_stack_wrapper_t* wrapper = (hala_frame_stack_wrapper_t*)malloc(sizeof(hala_frame_stack_wrapper_t));

    wrapper->base_env = base_env;
    wrapper->num_frames = num_frames;
    wrapper->frame_buffer = (hala_array_t**)calloc(num_frames, sizeof(hala_array_t*));
    wrapper->buffer_pos = 0;

    env->state = wrapper;
    env->observation_space = base_env->observation_space;
    env->action_space = base_env->action_space;
    env->reset = frame_stack_reset;
    env->step = frame_stack_step;
    env->render = base_env->render;
    env->close = base_env->close;
    env->sample_action = base_env->sample_action;
    env->seed = base_env->seed;

    return env;
}

void hala_frame_stack_wrapper_destroy(hala_env_t* env) {
    if (!env) return;
    hala_frame_stack_wrapper_t* wrapper = (hala_frame_stack_wrapper_t*)env->state;
    for (int i = 0; i < wrapper->num_frames; i++) {
        hala_array_destroy(wrapper->frame_buffer[i]);
    }
    free(wrapper->frame_buffer);
    free(wrapper);
    free(env);
}

/* ================================================================== */
/*  Reward Normalization Wrapper                                      */
/* ================================================================== */

static hala_step_result_t* reward_norm_step(hala_env_t* env, hala_array_t* action) {
    hala_reward_norm_wrapper_t* wrapper = (hala_reward_norm_wrapper_t*)env->state;
    hala_step_result_t* result = wrapper->base_env->step(wrapper->base_env, action);

    /* Update statistics */
    wrapper->count++;
    wrapper->reward_sum += result->reward;
    wrapper->reward_sum_sq += result->reward * result->reward;
    wrapper->reward_mean = wrapper->reward_sum / wrapper->count;
    double variance = (wrapper->reward_sum_sq / wrapper->count) - (wrapper->reward_mean * wrapper->reward_mean);
    wrapper->reward_std = sqrt(fmax(variance, 0.0)) + wrapper->epsilon;

    /* Normalize reward */
    result->reward = (result->reward - wrapper->reward_mean) / wrapper->reward_std;

    return result;
}

hala_env_t* hala_reward_norm_wrapper_create(hala_env_t* base_env, double epsilon) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_reward_norm_wrapper_t* wrapper = (hala_reward_norm_wrapper_t*)malloc(sizeof(hala_reward_norm_wrapper_t));

    wrapper->base_env = base_env;
    wrapper->reward_mean = 0.0;
    wrapper->reward_std = 1.0;
    wrapper->reward_sum = 0.0;
    wrapper->reward_sum_sq = 0.0;
    wrapper->count = 0;
    wrapper->epsilon = epsilon;

    env->state = wrapper;
    env->observation_space = base_env->observation_space;
    env->action_space = base_env->action_space;
    env->reset = base_env->reset;
    env->step = reward_norm_step;
    env->render = base_env->render;
    env->close = base_env->close;
    env->sample_action = base_env->sample_action;
    env->seed = base_env->seed;

    return env;
}

void hala_reward_norm_wrapper_destroy(hala_env_t* env) {
    if (!env) return;
    free(env->state);
    free(env);
}

/* ================================================================== */
/*  Vectorized Environment                                            */
/* ================================================================== */

hala_vec_env_t* hala_vec_env_create(hala_env_t** envs, int32_t num_envs) {
    hala_vec_env_t* vec_env = (hala_vec_env_t*)malloc(sizeof(hala_vec_env_t));
    vec_env->envs = envs;
    vec_env->num_envs = num_envs;
    vec_env->observation_space = envs[0]->observation_space;
    vec_env->action_space = envs[0]->action_space;
    return vec_env;
}

hala_array_t** hala_vec_env_reset(hala_vec_env_t* vec_env) {
    hala_array_t** observations = (hala_array_t**)malloc(vec_env->num_envs * sizeof(hala_array_t*));
    for (int i = 0; i < vec_env->num_envs; i++) {
        observations[i] = vec_env->envs[i]->reset(vec_env->envs[i], i);
    }
    return observations;
}

void hala_vec_env_step(hala_vec_env_t* vec_env, hala_array_t** actions,
                       hala_array_t** next_states, double* rewards, bool* dones) {
    for (int i = 0; i < vec_env->num_envs; i++) {
        hala_step_result_t* result = vec_env->envs[i]->step(vec_env->envs[i], actions[i]);
        next_states[i] = result->observation;
        rewards[i] = result->reward;
        dones[i] = result->done;
        free(result);
    }
}

void hala_vec_env_destroy(hala_vec_env_t* vec_env) {
    if (!vec_env) return;
    free(vec_env);
}

/* ================================================================== */
/*  Monitor Wrapper                                                   */
/* ================================================================== */

hala_env_t* hala_monitor_wrapper_create(hala_env_t* base_env, const char* log_file, int32_t log_capacity) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_monitor_wrapper_t* wrapper = (hala_monitor_wrapper_t*)malloc(sizeof(hala_monitor_wrapper_t));

    wrapper->base_env = base_env;
    wrapper->episode_reward = 0.0;
    wrapper->episode_length = 0;
    wrapper->total_episodes = 0;
    wrapper->log_capacity = log_capacity;
    wrapper->log_file = log_file;
    wrapper->episode_rewards = (double*)malloc(log_capacity * sizeof(double));
    wrapper->episode_lengths = (int32_t*)malloc(log_capacity * sizeof(int32_t));

    env->state = wrapper;
    env->observation_space = base_env->observation_space;
    env->action_space = base_env->action_space;
    env->reset = base_env->reset;
    env->step = base_env->step;
    env->render = base_env->render;
    env->close = base_env->close;
    env->sample_action = base_env->sample_action;
    env->seed = base_env->seed;

    return env;
}

void hala_monitor_wrapper_save_logs(hala_monitor_wrapper_t* wrapper) {
    FILE* f = fopen(wrapper->log_file, "w");
    if (!f) return;

    fprintf(f, "episode,reward,length\n");
    for (int i = 0; i < wrapper->total_episodes; i++) {
        fprintf(f, "%d,%.6f,%d\n", i, wrapper->episode_rewards[i], wrapper->episode_lengths[i]);
    }

    fclose(f);
}

void hala_monitor_wrapper_destroy(hala_env_t* env) {
    if (!env) return;
    hala_monitor_wrapper_t* wrapper = (hala_monitor_wrapper_t*)env->state;
    free(wrapper->episode_rewards);
    free(wrapper->episode_lengths);
    free(wrapper);
    free(env);
}
