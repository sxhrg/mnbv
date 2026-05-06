/**
 * humanoid.c - Humanoid Robot Environment Implementation
 */
#include "humanoid.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define HUMANOID_MAX_TORQUE 0.4
#define HUMANOID_DT 0.015
#define HUMANOID_MAX_STEPS 1000

static hala_array_t* humanoid_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* humanoid_step(hala_env_t* env, hala_array_t* action);
static void humanoid_render(hala_env_t* env);
static void humanoid_close(hala_env_t* env);
static hala_array_t* humanoid_sample_action(hala_env_t* env);
static void humanoid_seed(hala_env_t* env, uint64_t seed);

hala_env_t* hala_humanoid_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_humanoid_state_t* state = (hala_humanoid_state_t*)malloc(sizeof(hala_humanoid_state_t));

    state->max_torque = HUMANOID_MAX_TORQUE;
    state->dt = HUMANOID_DT;
    state->max_steps = HUMANOID_MAX_STEPS;
    state->seed = 0;

    /* Observation: joints (17) + vels (17) + com (3) + com_vel (3) + orientation (4) = 44 */
    int32_t obs_shape[1] = {44};
    double* obs_low = (double*)malloc(44 * sizeof(double));
    double* obs_high = (double*)malloc(44 * sizeof(double));
    for (int i = 0; i < 44; i++) {
        obs_low[i] = -10.0;
        obs_high[i] = 10.0;
    }
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);
    free(obs_low);
    free(obs_high);

    /* Action space: 17 joint torques */
    int32_t act_shape[1] = {HUMANOID_NUM_JOINTS};
    double* act_low = (double*)malloc(HUMANOID_NUM_JOINTS * sizeof(double));
    double* act_high = (double*)malloc(HUMANOID_NUM_JOINTS * sizeof(double));
    for (int i = 0; i < HUMANOID_NUM_JOINTS; i++) {
        act_low[i] = -1.0;
        act_high[i] = 1.0;
    }
    env->action_space = hala_space_box_create(act_low, act_high, act_shape, 1);
    free(act_low);
    free(act_high);

    env->state = state;
    env->reset = humanoid_reset;
    env->step = humanoid_step;
    env->render = humanoid_render;
    env->close = humanoid_close;
    env->sample_action = humanoid_sample_action;
    env->seed = humanoid_seed;

    return env;
}

static hala_array_t* humanoid_reset(hala_env_t* env, uint64_t seed) {
    hala_humanoid_state_t* state = (hala_humanoid_state_t*)env->state;
    state->seed = seed;

    for (int i = 0; i < HUMANOID_NUM_JOINTS; i++) {
        state->joints[i] = hala_random_uniform(&state->seed) * 0.1 - 0.05;
        state->joint_vels[i] = 0.0;
    }

    state->com_x = 0.0;
    state->com_y = 0.0;
    state->com_z = 1.4;
    state->com_vx = 0.0;
    state->com_vy = 0.0;
    state->com_vz = 0.0;

    state->orientation[0] = 1.0;
    state->orientation[1] = 0.0;
    state->orientation[2] = 0.0;
    state->orientation[3] = 0.0;

    state->steps = 0;

    int32_t shape[1] = {44};
    hala_array_t* obs = hala_array_create(shape, 1);
    memcpy(obs->data, state->joints, HUMANOID_NUM_JOINTS * sizeof(double));
    memcpy(obs->data + HUMANOID_NUM_JOINTS, state->joint_vels, HUMANOID_NUM_JOINTS * sizeof(double));
    obs->data[34] = state->com_x;
    obs->data[35] = state->com_y;
    obs->data[36] = state->com_z;
    obs->data[37] = state->com_vx;
    obs->data[38] = state->com_vy;
    obs->data[39] = state->com_vz;
    memcpy(obs->data + 40, state->orientation, 4 * sizeof(double));

    return obs;
}

static hala_step_result_t* humanoid_step(hala_env_t* env, hala_array_t* action) {
    hala_humanoid_state_t* state = (hala_humanoid_state_t*)env->state;

    /* Apply torques */
    for (int i = 0; i < HUMANOID_NUM_JOINTS; i++) {
        double torque = fmax(fmin(action->data[i], 1.0), -1.0) * state->max_torque;
        state->joint_vels[i] += torque * state->dt * 10.0;
        state->joints[i] += state->joint_vels[i] * state->dt;
    }

    /* Simplified COM dynamics */
    state->com_vz -= 9.8 * state->dt;
    state->com_x += state->com_vx * state->dt;
    state->com_y += state->com_vy * state->dt;
    state->com_z += state->com_vz * state->dt;

    if (state->com_z < 0.8) {
        state->com_z = 0.8;
        state->com_vz = 0.0;
    }

    state->steps++;

    int32_t shape[1] = {44};
    hala_array_t* obs = hala_array_create(shape, 1);
    memcpy(obs->data, state->joints, HUMANOID_NUM_JOINTS * sizeof(double));
    memcpy(obs->data + HUMANOID_NUM_JOINTS, state->joint_vels, HUMANOID_NUM_JOINTS * sizeof(double));
    obs->data[34] = state->com_x;
    obs->data[35] = state->com_y;
    obs->data[36] = state->com_z;
    obs->data[37] = state->com_vx;
    obs->data[38] = state->com_vy;
    obs->data[39] = state->com_vz;
    memcpy(obs->data + 40, state->orientation, 4 * sizeof(double));

    /* Reward: forward velocity - control cost - staying upright */
    double reward = state->com_vx - 0.01 * action->data[0] * action->data[0];
    if (state->com_z > 1.0) reward += 1.0;

    bool done = (state->com_z < 0.8);

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = done;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void humanoid_render(hala_env_t* env) {}
static void humanoid_close(hala_env_t* env) {}

static hala_array_t* humanoid_sample_action(hala_env_t* env) {
    hala_humanoid_state_t* state = (hala_humanoid_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void humanoid_seed(hala_env_t* env, uint64_t seed) {
    hala_humanoid_state_t* state = (hala_humanoid_state_t*)env->state;
    state->seed = seed;
}

void hala_humanoid_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
