/**
 * acrobot.c - Acrobot Environment Implementation
 */
#include "acrobot.h"
#include <stdlib.h>
#include <math.h>

#define ACROBOT_LINK_LENGTH_1 1.0
#define ACROBOT_LINK_LENGTH_2 1.0
#define ACROBOT_LINK_MASS_1 1.0
#define ACROBOT_LINK_MASS_2 1.0
#define ACROBOT_LINK_COM_1 0.5
#define ACROBOT_LINK_COM_2 0.5
#define ACROBOT_LINK_MOI 1.0
#define ACROBOT_MAX_VEL_1 4.0 * M_PI
#define ACROBOT_MAX_VEL_2 9.0 * M_PI
#define ACROBOT_DT 0.2
#define ACROBOT_MAX_STEPS 500

static hala_array_t* acrobot_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* acrobot_step(hala_env_t* env, hala_array_t* action);
static void acrobot_render(hala_env_t* env);
static void acrobot_close(hala_env_t* env);
static hala_array_t* acrobot_sample_action(hala_env_t* env);
static void acrobot_seed(hala_env_t* env, uint64_t seed);

static double wrap(double x, double m, double M) {
    double diff = M - m;
    while (x > M) x -= diff;
    while (x < m) x += diff;
    return x;
}

hala_env_t* hala_acrobot_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_acrobot_state_t* state = (hala_acrobot_state_t*)malloc(sizeof(hala_acrobot_state_t));

    state->link_length_1 = ACROBOT_LINK_LENGTH_1;
    state->link_length_2 = ACROBOT_LINK_LENGTH_2;
    state->link_mass_1 = ACROBOT_LINK_MASS_1;
    state->link_mass_2 = ACROBOT_LINK_MASS_2;
    state->link_com_1 = ACROBOT_LINK_COM_1;
    state->link_com_2 = ACROBOT_LINK_COM_2;
    state->link_moi = ACROBOT_LINK_MOI;
    state->max_vel_1 = ACROBOT_MAX_VEL_1;
    state->max_vel_2 = ACROBOT_MAX_VEL_2;
    state->dt = ACROBOT_DT;
    state->max_steps = ACROBOT_MAX_STEPS;
    state->seed = 0;

    /* Observation space: [cos(theta1), sin(theta1), cos(theta2), sin(theta2), theta1_dot, theta2_dot] */
    int32_t obs_shape[1] = {6};
    double obs_low[6] = {-1.0, -1.0, -1.0, -1.0, -state->max_vel_1, -state->max_vel_2};
    double obs_high[6] = {1.0, 1.0, 1.0, 1.0, state->max_vel_1, state->max_vel_2};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);

    /* Action space: Discrete(3) - negative torque, zero, positive torque */
    env->action_space = hala_space_discrete_create(3);

    env->state = state;
    env->reset = acrobot_reset;
    env->step = acrobot_step;
    env->render = acrobot_render;
    env->close = acrobot_close;
    env->sample_action = acrobot_sample_action;
    env->seed = acrobot_seed;

    return env;
}

static hala_array_t* acrobot_reset(hala_env_t* env, uint64_t seed) {
    hala_acrobot_state_t* state = (hala_acrobot_state_t*)env->state;
    state->seed = seed;

    state->theta1 = hala_random_uniform(&state->seed) * 0.2 - 0.1;
    state->theta2 = hala_random_uniform(&state->seed) * 0.2 - 0.1;
    state->theta1_dot = hala_random_uniform(&state->seed) * 0.2 - 0.1;
    state->theta2_dot = hala_random_uniform(&state->seed) * 0.2 - 0.1;
    state->steps = 0;

    int32_t shape[1] = {6};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = cos(state->theta1);
    obs->data[1] = sin(state->theta1);
    obs->data[2] = cos(state->theta2);
    obs->data[3] = sin(state->theta2);
    obs->data[4] = state->theta1_dot;
    obs->data[5] = state->theta2_dot;

    return obs;
}

static hala_step_result_t* acrobot_step(hala_env_t* env, hala_array_t* action) {
    hala_acrobot_state_t* state = (hala_acrobot_state_t*)env->state;
    int32_t act = (int32_t)action->data[0];
    double torque = (act - 1) * 1.0;

    /* Simplified dynamics */
    double d1 = state->link_mass_1 * state->link_com_1 * state->link_com_1 +
                state->link_mass_2 * (state->link_length_1 * state->link_length_1 +
                state->link_com_2 * state->link_com_2 +
                2 * state->link_length_1 * state->link_com_2 * cos(state->theta2)) +
                state->link_moi;
    double d2 = state->link_mass_2 * (state->link_com_2 * state->link_com_2 +
                state->link_length_1 * state->link_com_2 * cos(state->theta2)) +
                state->link_moi;

    double phi2 = state->link_mass_2 * state->link_com_2 * 9.8 * cos(state->theta1 + state->theta2 - M_PI / 2.0);
    double phi1 = -state->link_mass_2 * state->link_length_1 * state->link_com_2 * state->theta2_dot * state->theta2_dot * sin(state->theta2) -
                  2 * state->link_mass_2 * state->link_length_1 * state->link_com_2 * state->theta1_dot * state->theta2_dot * sin(state->theta2) +
                  (state->link_mass_1 * state->link_com_1 + state->link_mass_2 * state->link_length_1) * 9.8 * cos(state->theta1 - M_PI / 2.0) + phi2;

    double theta2_ddot = (torque + d2 / d1 * phi1 - state->link_mass_2 * state->link_length_1 * state->link_com_2 * state->theta1_dot * state->theta1_dot * sin(state->theta2) - phi2) /
                         (state->link_mass_2 * state->link_com_2 * state->link_com_2 + state->link_moi - d2 * d2 / d1);
    double theta1_ddot = -(d2 * theta2_ddot + phi1) / d1;

    state->theta1_dot += theta1_ddot * state->dt;
    state->theta2_dot += theta2_ddot * state->dt;
    state->theta1_dot = fmax(fmin(state->theta1_dot, state->max_vel_1), -state->max_vel_1);
    state->theta2_dot = fmax(fmin(state->theta2_dot, state->max_vel_2), -state->max_vel_2);

    state->theta1 += state->theta1_dot * state->dt;
    state->theta2 += state->theta2_dot * state->dt;
    state->theta1 = wrap(state->theta1, -M_PI, M_PI);
    state->theta2 = wrap(state->theta2, -M_PI, M_PI);
    state->steps++;

    int32_t shape[1] = {6};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = cos(state->theta1);
    obs->data[1] = sin(state->theta1);
    obs->data[2] = cos(state->theta2);
    obs->data[3] = sin(state->theta2);
    obs->data[4] = state->theta1_dot;
    obs->data[5] = state->theta2_dot;

    /* Check if tip is above threshold */
    double tip_y = -state->link_length_1 * cos(state->theta1) - state->link_length_2 * cos(state->theta1 + state->theta2);
    bool done = (tip_y > state->link_length_1);

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = done ? 0.0 : -1.0;
    result->done = done;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void acrobot_render(hala_env_t* env) {}
static void acrobot_close(hala_env_t* env) {}

static hala_array_t* acrobot_sample_action(hala_env_t* env) {
    hala_acrobot_state_t* state = (hala_acrobot_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void acrobot_seed(hala_env_t* env, uint64_t seed) {
    hala_acrobot_state_t* state = (hala_acrobot_state_t*)env->state;
    state->seed = seed;
}

void hala_acrobot_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
