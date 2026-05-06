/**
 * cartpole.c - CartPole Environment Implementation
 */
#include "cartpole.h"
#include <stdlib.h>
#include <math.h>

#define CARTPOLE_GRAVITY 9.8
#define CARTPOLE_MASS_CART 1.0
#define CARTPOLE_MASS_POLE 0.1
#define CARTPOLE_LENGTH 0.5
#define CARTPOLE_FORCE_MAG 10.0
#define CARTPOLE_TAU 0.02
#define CARTPOLE_THETA_THRESHOLD (12.0 * M_PI / 180.0)
#define CARTPOLE_X_THRESHOLD 2.4
#define CARTPOLE_MAX_STEPS 500

static hala_array_t* cartpole_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* cartpole_step(hala_env_t* env, hala_array_t* action);
static void cartpole_render(hala_env_t* env);
static void cartpole_close(hala_env_t* env);
static hala_array_t* cartpole_sample_action(hala_env_t* env);
static void cartpole_seed(hala_env_t* env, uint64_t seed);

hala_env_t* hala_cartpole_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_cartpole_state_t* state = (hala_cartpole_state_t*)malloc(sizeof(hala_cartpole_state_t));

    /* Initialize physics parameters */
    state->gravity = CARTPOLE_GRAVITY;
    state->mass_cart = CARTPOLE_MASS_CART;
    state->mass_pole = CARTPOLE_MASS_POLE;
    state->total_mass = state->mass_cart + state->mass_pole;
    state->length = CARTPOLE_LENGTH;
    state->pole_mass_length = state->mass_pole * state->length;
    state->force_mag = CARTPOLE_FORCE_MAG;
    state->tau = CARTPOLE_TAU;
    state->theta_threshold_radians = CARTPOLE_THETA_THRESHOLD;
    state->x_threshold = CARTPOLE_X_THRESHOLD;
    state->max_steps = CARTPOLE_MAX_STEPS;
    state->seed = 0;

    /* Create observation space: [x, x_dot, theta, theta_dot] */
    int32_t obs_shape[1] = {4};
    double obs_low[4] = {-state->x_threshold * 2, -INFINITY, -state->theta_threshold_radians * 2, -INFINITY};
    double obs_high[4] = {state->x_threshold * 2, INFINITY, state->theta_threshold_radians * 2, INFINITY};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);

    /* Create action space: Discrete(2) - left or right */
    env->action_space = hala_space_discrete_create(2);

    env->state = state;
    env->reset = cartpole_reset;
    env->step = cartpole_step;
    env->render = cartpole_render;
    env->close = cartpole_close;
    env->sample_action = cartpole_sample_action;
    env->seed = cartpole_seed;

    return env;
}

static hala_array_t* cartpole_reset(hala_env_t* env, uint64_t seed) {
    hala_cartpole_state_t* state = (hala_cartpole_state_t*)env->state;
    state->seed = seed;

    /* Initialize state with small random values */
    state->x = hala_random_uniform(&state->seed) * 0.1 - 0.05;
    state->x_dot = hala_random_uniform(&state->seed) * 0.1 - 0.05;
    state->theta = hala_random_uniform(&state->seed) * 0.1 - 0.05;
    state->theta_dot = hala_random_uniform(&state->seed) * 0.1 - 0.05;
    state->steps = 0;

    int32_t shape[1] = {4};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->x;
    obs->data[1] = state->x_dot;
    obs->data[2] = state->theta;
    obs->data[3] = state->theta_dot;

    return obs;
}

static hala_step_result_t* cartpole_step(hala_env_t* env, hala_array_t* action) {
    hala_cartpole_state_t* state = (hala_cartpole_state_t*)env->state;
    int32_t act = (int32_t)action->data[0];

    /* Apply force */
    double force = (act == 1) ? state->force_mag : -state->force_mag;
    double costheta = cos(state->theta);
    double sintheta = sin(state->theta);

    /* Physics simulation */
    double temp = (force + state->pole_mass_length * state->theta_dot * state->theta_dot * sintheta) / state->total_mass;
    double thetaacc = (state->gravity * sintheta - costheta * temp) /
                      (state->length * (4.0/3.0 - state->mass_pole * costheta * costheta / state->total_mass));
    double xacc = temp - state->pole_mass_length * thetaacc * costheta / state->total_mass;

    /* Euler integration */
    state->x += state->tau * state->x_dot;
    state->x_dot += state->tau * xacc;
    state->theta += state->tau * state->theta_dot;
    state->theta_dot += state->tau * thetaacc;
    state->steps++;

    /* Create observation */
    int32_t shape[1] = {4};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->x;
    obs->data[1] = state->x_dot;
    obs->data[2] = state->theta;
    obs->data[3] = state->theta_dot;

    /* Check termination */
    bool done = (fabs(state->x) > state->x_threshold) ||
                (fabs(state->theta) > state->theta_threshold_radians) ||
                (state->steps >= state->max_steps);

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = done ? 0.0 : 1.0;
    result->done = done;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void cartpole_render(hala_env_t* env) {
    /* Rendering not implemented in C version */
}

static void cartpole_close(hala_env_t* env) {
    /* Nothing to close */
}

static hala_array_t* cartpole_sample_action(hala_env_t* env) {
    hala_cartpole_state_t* state = (hala_cartpole_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void cartpole_seed(hala_env_t* env, uint64_t seed) {
    hala_cartpole_state_t* state = (hala_cartpole_state_t*)env->state;
    state->seed = seed;
}

void hala_cartpole_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
