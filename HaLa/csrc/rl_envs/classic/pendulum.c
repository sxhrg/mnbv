/**
 * pendulum.c - Pendulum Environment Implementation
 */
#include "pendulum.h"
#include <stdlib.h>
#include <math.h>

#define PENDULUM_MAX_SPEED 8.0
#define PENDULUM_MAX_TORQUE 2.0
#define PENDULUM_DT 0.05
#define PENDULUM_G 10.0
#define PENDULUM_M 1.0
#define PENDULUM_L 1.0
#define PENDULUM_MAX_STEPS 200

static hala_array_t* pendulum_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* pendulum_step(hala_env_t* env, hala_array_t* action);
static void pendulum_render(hala_env_t* env);
static void pendulum_close(hala_env_t* env);
static hala_array_t* pendulum_sample_action(hala_env_t* env);
static void pendulum_seed(hala_env_t* env, uint64_t seed);

static double angle_normalize(double x) {
    return fmod(x + M_PI, 2 * M_PI) - M_PI;
}

hala_env_t* hala_pendulum_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_pendulum_state_t* state = (hala_pendulum_state_t*)malloc(sizeof(hala_pendulum_state_t));

    state->max_speed = PENDULUM_MAX_SPEED;
    state->max_torque = PENDULUM_MAX_TORQUE;
    state->dt = PENDULUM_DT;
    state->g = PENDULUM_G;
    state->m = PENDULUM_M;
    state->l = PENDULUM_L;
    state->max_steps = PENDULUM_MAX_STEPS;
    state->seed = 0;

    /* Observation space: [cos(theta), sin(theta), theta_dot] */
    int32_t obs_shape[1] = {3};
    double obs_low[3] = {-1.0, -1.0, -state->max_speed};
    double obs_high[3] = {1.0, 1.0, state->max_speed};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);

    /* Action space: Box([-max_torque], [max_torque]) */
    int32_t act_shape[1] = {1};
    double act_low[1] = {-state->max_torque};
    double act_high[1] = {state->max_torque};
    env->action_space = hala_space_box_create(act_low, act_high, act_shape, 1);

    env->state = state;
    env->reset = pendulum_reset;
    env->step = pendulum_step;
    env->render = pendulum_render;
    env->close = pendulum_close;
    env->sample_action = pendulum_sample_action;
    env->seed = pendulum_seed;

    return env;
}

static hala_array_t* pendulum_reset(hala_env_t* env, uint64_t seed) {
    hala_pendulum_state_t* state = (hala_pendulum_state_t*)env->state;
    state->seed = seed;

    state->theta = hala_random_uniform(&state->seed) * 2 * M_PI - M_PI;
    state->theta_dot = hala_random_uniform(&state->seed) * 2 - 1;
    state->steps = 0;

    int32_t shape[1] = {3};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = cos(state->theta);
    obs->data[1] = sin(state->theta);
    obs->data[2] = state->theta_dot;

    return obs;
}

static hala_step_result_t* pendulum_step(hala_env_t* env, hala_array_t* action) {
    hala_pendulum_state_t* state = (hala_pendulum_state_t*)env->state;
    double u = fmax(fmin(action->data[0], state->max_torque), -state->max_torque);

    double costs = angle_normalize(state->theta) * angle_normalize(state->theta) +
                   0.1 * state->theta_dot * state->theta_dot +
                   0.001 * u * u;

    /* Physics update */
    double newthdot = state->theta_dot +
                      (3 * state->g / (2 * state->l) * sin(state->theta) + 3.0 / (state->m * state->l * state->l) * u) * state->dt;
    newthdot = fmax(fmin(newthdot, state->max_speed), -state->max_speed);

    state->theta += newthdot * state->dt;
    state->theta_dot = newthdot;
    state->steps++;

    int32_t shape[1] = {3};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = cos(state->theta);
    obs->data[1] = sin(state->theta);
    obs->data[2] = state->theta_dot;

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = -costs;
    result->done = false;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void pendulum_render(hala_env_t* env) {}
static void pendulum_close(hala_env_t* env) {}

static hala_array_t* pendulum_sample_action(hala_env_t* env) {
    hala_pendulum_state_t* state = (hala_pendulum_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void pendulum_seed(hala_env_t* env, uint64_t seed) {
    hala_pendulum_state_t* state = (hala_pendulum_state_t*)env->state;
    state->seed = seed;
}

void hala_pendulum_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
