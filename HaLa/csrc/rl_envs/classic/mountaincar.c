/**
 * mountaincar.c - MountainCar Environment Implementation
 */
#include "mountaincar.h"
#include <stdlib.h>
#include <math.h>

#define MC_MIN_POSITION -1.2
#define MC_MAX_POSITION 0.6
#define MC_MAX_SPEED 0.07
#define MC_GOAL_POSITION 0.5
#define MC_GOAL_VELOCITY 0.0
#define MC_FORCE 0.001
#define MC_GRAVITY 0.0025
#define MC_MAX_STEPS 200

static hala_array_t* mountaincar_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* mountaincar_step(hala_env_t* env, hala_array_t* action);
static void mountaincar_render(hala_env_t* env);
static void mountaincar_close(hala_env_t* env);
static hala_array_t* mountaincar_sample_action(hala_env_t* env);
static void mountaincar_seed(hala_env_t* env, uint64_t seed);

hala_env_t* hala_mountaincar_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_mountaincar_state_t* state = (hala_mountaincar_state_t*)malloc(sizeof(hala_mountaincar_state_t));

    state->min_position = MC_MIN_POSITION;
    state->max_position = MC_MAX_POSITION;
    state->max_speed = MC_MAX_SPEED;
    state->goal_position = MC_GOAL_POSITION;
    state->goal_velocity = MC_GOAL_VELOCITY;
    state->force = MC_FORCE;
    state->gravity = MC_GRAVITY;
    state->max_steps = MC_MAX_STEPS;
    state->seed = 0;

    /* Observation space: [position, velocity] */
    int32_t obs_shape[1] = {2};
    double obs_low[2] = {state->min_position, -state->max_speed};
    double obs_high[2] = {state->max_position, state->max_speed};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);

    /* Action space: Discrete(3) - left, nothing, right */
    env->action_space = hala_space_discrete_create(3);

    env->state = state;
    env->reset = mountaincar_reset;
    env->step = mountaincar_step;
    env->render = mountaincar_render;
    env->close = mountaincar_close;
    env->sample_action = mountaincar_sample_action;
    env->seed = mountaincar_seed;

    return env;
}

static hala_array_t* mountaincar_reset(hala_env_t* env, uint64_t seed) {
    hala_mountaincar_state_t* state = (hala_mountaincar_state_t*)env->state;
    state->seed = seed;

    state->position = hala_random_uniform(&state->seed) * 0.2 - 0.6;
    state->velocity = 0.0;
    state->steps = 0;

    int32_t shape[1] = {2};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->position;
    obs->data[1] = state->velocity;

    return obs;
}

static hala_step_result_t* mountaincar_step(hala_env_t* env, hala_array_t* action) {
    hala_mountaincar_state_t* state = (hala_mountaincar_state_t*)env->state;
    int32_t act = (int32_t)action->data[0];

    /* Update velocity */
    state->velocity += (act - 1) * state->force - cos(3 * state->position) * state->gravity;
    state->velocity = fmax(fmin(state->velocity, state->max_speed), -state->max_speed);

    /* Update position */
    state->position += state->velocity;
    state->position = fmax(fmin(state->position, state->max_position), state->min_position);

    /* Reset velocity if at left boundary */
    if (state->position == state->min_position && state->velocity < 0) {
        state->velocity = 0.0;
    }

    state->steps++;

    /* Create observation */
    int32_t shape[1] = {2};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->position;
    obs->data[1] = state->velocity;

    /* Check termination */
    bool done = (state->position >= state->goal_position && state->velocity >= state->goal_velocity);
    bool truncated = (state->steps >= state->max_steps);

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = -1.0;
    result->done = done || truncated;
    result->truncated = truncated;

    return result;
}

static void mountaincar_render(hala_env_t* env) {
    /* Rendering not implemented */
}

static void mountaincar_close(hala_env_t* env) {
    /* Nothing to close */
}

static hala_array_t* mountaincar_sample_action(hala_env_t* env) {
    hala_mountaincar_state_t* state = (hala_mountaincar_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void mountaincar_seed(hala_env_t* env, uint64_t seed) {
    hala_mountaincar_state_t* state = (hala_mountaincar_state_t*)env->state;
    state->seed = seed;
}

void hala_mountaincar_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
