/**
 * pusher.c - Pusher Robot Environment Implementation
 */
#include "pusher.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define PUSHER_MAX_TORQUE 2.0
#define PUSHER_DT 0.05
#define PUSHER_MAX_STEPS 100

static hala_array_t* pusher_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* pusher_step(hala_env_t* env, hala_array_t* action);
static void pusher_render(hala_env_t* env);
static void pusher_close(hala_env_t* env);
static hala_array_t* pusher_sample_action(hala_env_t* env);
static void pusher_seed(hala_env_t* env, uint64_t seed);

hala_env_t* hala_pusher_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_pusher_state_t* state = (hala_pusher_state_t*)malloc(sizeof(hala_pusher_state_t));

    state->max_torque = PUSHER_MAX_TORQUE;
    state->dt = PUSHER_DT;
    state->max_steps = PUSHER_MAX_STEPS;
    state->seed = 0;

    /* Observation: arm joints (7) + arm vels (7) + object pos (2) + object vel (2) + goal pos (2) = 20 */
    int32_t obs_shape[1] = {20};
    double* obs_low = (double*)malloc(20 * sizeof(double));
    double* obs_high = (double*)malloc(20 * sizeof(double));
    for (int i = 0; i < 20; i++) {
        obs_low[i] = -10.0;
        obs_high[i] = 10.0;
    }
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);
    free(obs_low);
    free(obs_high);

    /* Action space: 7 joint torques */
    int32_t act_shape[1] = {7};
    double act_low[7] = {-1, -1, -1, -1, -1, -1, -1};
    double act_high[7] = {1, 1, 1, 1, 1, 1, 1};
    env->action_space = hala_space_box_create(act_low, act_high, act_shape, 1);

    env->state = state;
    env->reset = pusher_reset;
    env->step = pusher_step;
    env->render = pusher_render;
    env->close = pusher_close;
    env->sample_action = pusher_sample_action;
    env->seed = pusher_seed;

    return env;
}

static hala_array_t* pusher_reset(hala_env_t* env, uint64_t seed) {
    hala_pusher_state_t* state = (hala_pusher_state_t*)env->state;
    state->seed = seed;

    for (int i = 0; i < 7; i++) {
        state->arm_joints[i] = hala_random_uniform(&state->seed) * 0.2 - 0.1;
        state->arm_vels[i] = 0.0;
    }

    state->object_x = hala_random_uniform(&state->seed) * 0.2 + 0.3;
    state->object_y = hala_random_uniform(&state->seed) * 0.2 - 0.1;
    state->object_vx = 0.0;
    state->object_vy = 0.0;

    state->goal_x = hala_random_uniform(&state->seed) * 0.2 + 0.5;
    state->goal_y = hala_random_uniform(&state->seed) * 0.2 - 0.1;
    state->steps = 0;

    int32_t shape[1] = {20};
    hala_array_t* obs = hala_array_create(shape, 1);
    memcpy(obs->data, state->arm_joints, 7 * sizeof(double));
    memcpy(obs->data + 7, state->arm_vels, 7 * sizeof(double));
    obs->data[14] = state->object_x;
    obs->data[15] = state->object_y;
    obs->data[16] = state->object_vx;
    obs->data[17] = state->object_vy;
    obs->data[18] = state->goal_x;
    obs->data[19] = state->goal_y;

    return obs;
}

static hala_step_result_t* pusher_step(hala_env_t* env, hala_array_t* action) {
    hala_pusher_state_t* state = (hala_pusher_state_t*)env->state;

    /* Apply torques */
    for (int i = 0; i < 7; i++) {
        double torque = fmax(fmin(action->data[i], 1.0), -1.0) * state->max_torque;
        state->arm_vels[i] += torque * state->dt;
        state->arm_joints[i] += state->arm_vels[i] * state->dt;
    }

    /* Simple object dynamics (simplified) */
    double ee_x = 0.3 * cos(state->arm_joints[0]);
    double ee_y = 0.3 * sin(state->arm_joints[0]);
    double dist_to_obj = sqrt(pow(ee_x - state->object_x, 2) + pow(ee_y - state->object_y, 2));

    if (dist_to_obj < 0.05) {
        state->object_vx += (ee_x - state->object_x) * 0.1;
        state->object_vy += (ee_y - state->object_y) * 0.1;
    }

    state->object_x += state->object_vx * state->dt;
    state->object_y += state->object_vy * state->dt;
    state->object_vx *= 0.95;
    state->object_vy *= 0.95;

    state->steps++;

    int32_t shape[1] = {20};
    hala_array_t* obs = hala_array_create(shape, 1);
    memcpy(obs->data, state->arm_joints, 7 * sizeof(double));
    memcpy(obs->data + 7, state->arm_vels, 7 * sizeof(double));
    obs->data[14] = state->object_x;
    obs->data[15] = state->object_y;
    obs->data[16] = state->object_vx;
    obs->data[17] = state->object_vy;
    obs->data[18] = state->goal_x;
    obs->data[19] = state->goal_y;

    double dist_to_goal = sqrt(pow(state->object_x - state->goal_x, 2) +
                               pow(state->object_y - state->goal_y, 2));
    double reward = -dist_to_goal;

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = false;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void pusher_render(hala_env_t* env) {}
static void pusher_close(hala_env_t* env) {}

static hala_array_t* pusher_sample_action(hala_env_t* env) {
    hala_pusher_state_t* state = (hala_pusher_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void pusher_seed(hala_env_t* env, uint64_t seed) {
    hala_pusher_state_t* state = (hala_pusher_state_t*)env->state;
    state->seed = seed;
}

void hala_pusher_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
