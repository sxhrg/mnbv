/**
 * reacher.c - Reacher Robot Environment Implementation
 */
#include "reacher.h"
#include <stdlib.h>
#include <math.h>

#define REACHER_LINK1_LENGTH 0.1
#define REACHER_LINK2_LENGTH 0.11
#define REACHER_MAX_TORQUE 1.0
#define REACHER_DT 0.02
#define REACHER_MAX_STEPS 50

static hala_array_t* reacher_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* reacher_step(hala_env_t* env, hala_array_t* action);
static void reacher_render(hala_env_t* env);
static void reacher_close(hala_env_t* env);
static hala_array_t* reacher_sample_action(hala_env_t* env);
static void reacher_seed(hala_env_t* env, uint64_t seed);

hala_env_t* hala_reacher_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_reacher_state_t* state = (hala_reacher_state_t*)malloc(sizeof(hala_reacher_state_t));

    state->link1_length = REACHER_LINK1_LENGTH;
    state->link2_length = REACHER_LINK2_LENGTH;
    state->max_torque = REACHER_MAX_TORQUE;
    state->dt = REACHER_DT;
    state->max_steps = REACHER_MAX_STEPS;
    state->seed = 0;

    /* Observation: [cos(j1), sin(j1), cos(j2), sin(j2), target_x, target_y, j1_vel, j2_vel, dist_x, dist_y] */
    int32_t obs_shape[1] = {10};
    double obs_low[10] = {-1, -1, -1, -1, -0.2, -0.2, -4*M_PI, -9*M_PI, -0.3, -0.3};
    double obs_high[10] = {1, 1, 1, 1, 0.2, 0.2, 4*M_PI, 9*M_PI, 0.3, 0.3};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);

    /* Action space: Box([-1, -1], [1, 1]) for two joint torques */
    int32_t act_shape[1] = {2};
    double act_low[2] = {-1.0, -1.0};
    double act_high[2] = {1.0, 1.0};
    env->action_space = hala_space_box_create(act_low, act_high, act_shape, 1);

    env->state = state;
    env->reset = reacher_reset;
    env->step = reacher_step;
    env->render = reacher_render;
    env->close = reacher_close;
    env->sample_action = reacher_sample_action;
    env->seed = reacher_seed;

    return env;
}

static hala_array_t* reacher_reset(hala_env_t* env, uint64_t seed) {
    hala_reacher_state_t* state = (hala_reacher_state_t*)env->state;
    state->seed = seed;

    state->joint1_angle = hala_random_uniform(&state->seed) * 2 * M_PI - M_PI;
    state->joint2_angle = hala_random_uniform(&state->seed) * 2 * M_PI - M_PI;
    state->joint1_vel = 0.0;
    state->joint2_vel = 0.0;

    /* Random target position */
    double r = hala_random_uniform(&state->seed) * 0.15 + 0.05;
    double theta = hala_random_uniform(&state->seed) * 2 * M_PI;
    state->target_x = r * cos(theta);
    state->target_y = r * sin(theta);
    state->steps = 0;

    /* Calculate end effector position */
    double ee_x = state->link1_length * cos(state->joint1_angle) +
                  state->link2_length * cos(state->joint1_angle + state->joint2_angle);
    double ee_y = state->link1_length * sin(state->joint1_angle) +
                  state->link2_length * sin(state->joint1_angle + state->joint2_angle);

    int32_t shape[1] = {10};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = cos(state->joint1_angle);
    obs->data[1] = sin(state->joint1_angle);
    obs->data[2] = cos(state->joint2_angle);
    obs->data[3] = sin(state->joint2_angle);
    obs->data[4] = state->target_x;
    obs->data[5] = state->target_y;
    obs->data[6] = state->joint1_vel;
    obs->data[7] = state->joint2_vel;
    obs->data[8] = state->target_x - ee_x;
    obs->data[9] = state->target_y - ee_y;

    return obs;
}

static hala_step_result_t* reacher_step(hala_env_t* env, hala_array_t* action) {
    hala_reacher_state_t* state = (hala_reacher_state_t*)env->state;

    double torque1 = fmax(fmin(action->data[0], 1.0), -1.0) * state->max_torque;
    double torque2 = fmax(fmin(action->data[1], 1.0), -1.0) * state->max_torque;

    /* Simple dynamics */
    state->joint1_vel += torque1 * state->dt * 10.0;
    state->joint2_vel += torque2 * state->dt * 10.0;

    state->joint1_angle += state->joint1_vel * state->dt;
    state->joint2_angle += state->joint2_vel * state->dt;

    state->steps++;

    /* Calculate end effector position */
    double ee_x = state->link1_length * cos(state->joint1_angle) +
                  state->link2_length * cos(state->joint1_angle + state->joint2_angle);
    double ee_y = state->link1_length * sin(state->joint1_angle) +
                  state->link2_length * sin(state->joint1_angle + state->joint2_angle);

    double dist_x = state->target_x - ee_x;
    double dist_y = state->target_y - ee_y;
    double distance = sqrt(dist_x * dist_x + dist_y * dist_y);

    int32_t shape[1] = {10};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = cos(state->joint1_angle);
    obs->data[1] = sin(state->joint1_angle);
    obs->data[2] = cos(state->joint2_angle);
    obs->data[3] = sin(state->joint2_angle);
    obs->data[4] = state->target_x;
    obs->data[5] = state->target_y;
    obs->data[6] = state->joint1_vel;
    obs->data[7] = state->joint2_vel;
    obs->data[8] = dist_x;
    obs->data[9] = dist_y;

    /* Reward: negative distance + control cost */
    double reward = -distance - 0.01 * (torque1 * torque1 + torque2 * torque2);

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = false;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void reacher_render(hala_env_t* env) {}
static void reacher_close(hala_env_t* env) {}

static hala_array_t* reacher_sample_action(hala_env_t* env) {
    hala_reacher_state_t* state = (hala_reacher_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void reacher_seed(hala_env_t* env, uint64_t seed) {
    hala_reacher_state_t* state = (hala_reacher_state_t*)env->state;
    state->seed = seed;
}

void hala_reacher_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
