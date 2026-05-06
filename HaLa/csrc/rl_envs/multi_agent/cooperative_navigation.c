/**
 * cooperative_navigation.c - Cooperative Navigation Environment
 */
#include "multi_agent_particle.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define COOP_NAV_WORLD_SIZE 2.0
#define COOP_NAV_DT 0.1
#define COOP_NAV_MAX_STEPS 100

static hala_array_t* coop_nav_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* coop_nav_step(hala_env_t* env, hala_array_t* action);
static void coop_nav_render(hala_env_t* env);
static void coop_nav_close(hala_env_t* env);
static hala_array_t* coop_nav_sample_action(hala_env_t* env);
static void coop_nav_seed(hala_env_t* env, uint64_t seed);

hala_env_t* hala_cooperative_navigation_create(int32_t num_agents) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_particle_env_state_t* state = (hala_particle_env_state_t*)malloc(sizeof(hala_particle_env_state_t));

    state->num_agents = num_agents;
    state->num_landmarks = num_agents;
    state->world_size = COOP_NAV_WORLD_SIZE;
    state->dt = COOP_NAV_DT;
    state->max_steps = COOP_NAV_MAX_STEPS;
    state->seed = 0;

    /* Observation per agent: own pos (2) + own vel (2) + all agent pos (2*n) + all landmark pos (2*n) */
    int32_t obs_dim = 4 + 2 * num_agents + 2 * num_agents;
    int32_t obs_shape[1] = {obs_dim};
    double* obs_low = (double*)malloc(obs_dim * sizeof(double));
    double* obs_high = (double*)malloc(obs_dim * sizeof(double));
    for (int i = 0; i < obs_dim; i++) {
        obs_low[i] = -10.0;
        obs_high[i] = 10.0;
    }
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);
    free(obs_low);
    free(obs_high);

    /* Action space: 5 discrete actions (no-op, left, right, up, down) */
    env->action_space = hala_space_discrete_create(5);

    env->state = state;
    env->reset = coop_nav_reset;
    env->step = coop_nav_step;
    env->render = coop_nav_render;
    env->close = coop_nav_close;
    env->sample_action = coop_nav_sample_action;
    env->seed = coop_nav_seed;

    return env;
}

static hala_array_t* coop_nav_reset(hala_env_t* env, uint64_t seed) {
    hala_particle_env_state_t* state = (hala_particle_env_state_t*)env->state;
    state->seed = seed;

    /* Initialize agents */
    for (int i = 0; i < state->num_agents; i++) {
        state->agents[i].x = hala_random_uniform(&state->seed) * state->world_size - state->world_size / 2.0;
        state->agents[i].y = hala_random_uniform(&state->seed) * state->world_size - state->world_size / 2.0;
        state->agents[i].vx = 0.0;
        state->agents[i].vy = 0.0;
        state->agents[i].active = true;
    }

    /* Initialize landmarks */
    for (int i = 0; i < state->num_landmarks; i++) {
        state->landmarks[i].x = hala_random_uniform(&state->seed) * state->world_size - state->world_size / 2.0;
        state->landmarks[i].y = hala_random_uniform(&state->seed) * state->world_size - state->world_size / 2.0;
        state->landmarks[i].vx = 0.0;
        state->landmarks[i].vy = 0.0;
        state->landmarks[i].active = true;
    }

    state->steps = 0;

    /* Build observation for first agent */
    int32_t obs_dim = 4 + 2 * state->num_agents + 2 * state->num_landmarks;
    int32_t shape[1] = {obs_dim};
    hala_array_t* obs = hala_array_create(shape, 1);

    obs->data[0] = state->agents[0].x;
    obs->data[1] = state->agents[0].y;
    obs->data[2] = state->agents[0].vx;
    obs->data[3] = state->agents[0].vy;

    int idx = 4;
    for (int i = 0; i < state->num_agents; i++) {
        obs->data[idx++] = state->agents[i].x;
        obs->data[idx++] = state->agents[i].y;
    }
    for (int i = 0; i < state->num_landmarks; i++) {
        obs->data[idx++] = state->landmarks[i].x;
        obs->data[idx++] = state->landmarks[i].y;
    }

    return obs;
}

static hala_step_result_t* coop_nav_step(hala_env_t* env, hala_array_t* action) {
    hala_particle_env_state_t* state = (hala_particle_env_state_t*)env->state;
    int32_t act = (int32_t)action->data[0];

    /* Apply action to first agent (simplified for single agent control) */
    double force = 0.1;
    if (act == 1) state->agents[0].vx -= force;
    if (act == 2) state->agents[0].vx += force;
    if (act == 3) state->agents[0].vy -= force;
    if (act == 4) state->agents[0].vy += force;

    /* Update positions */
    for (int i = 0; i < state->num_agents; i++) {
        state->agents[i].x += state->agents[i].vx * state->dt;
        state->agents[i].y += state->agents[i].vy * state->dt;
        state->agents[i].vx *= 0.95;
        state->agents[i].vy *= 0.95;

        /* Boundary */
        if (fabs(state->agents[i].x) > state->world_size / 2.0) {
            state->agents[i].x = fmax(-state->world_size / 2.0, fmin(state->world_size / 2.0, state->agents[i].x));
            state->agents[i].vx = 0.0;
        }
        if (fabs(state->agents[i].y) > state->world_size / 2.0) {
            state->agents[i].y = fmax(-state->world_size / 2.0, fmin(state->world_size / 2.0, state->agents[i].y));
            state->agents[i].vy = 0.0;
        }
    }

    state->steps++;

    /* Calculate reward: negative sum of distances to nearest landmarks */
    double reward = 0.0;
    for (int i = 0; i < state->num_agents; i++) {
        double min_dist = 1e9;
        for (int j = 0; j < state->num_landmarks; j++) {
            double dx = state->agents[i].x - state->landmarks[j].x;
            double dy = state->agents[i].y - state->landmarks[j].y;
            double dist = sqrt(dx * dx + dy * dy);
            if (dist < min_dist) min_dist = dist;
        }
        reward -= min_dist;
    }

    /* Build observation */
    int32_t obs_dim = 4 + 2 * state->num_agents + 2 * state->num_landmarks;
    int32_t shape[1] = {obs_dim};
    hala_array_t* obs = hala_array_create(shape, 1);

    obs->data[0] = state->agents[0].x;
    obs->data[1] = state->agents[0].y;
    obs->data[2] = state->agents[0].vx;
    obs->data[3] = state->agents[0].vy;

    int idx = 4;
    for (int i = 0; i < state->num_agents; i++) {
        obs->data[idx++] = state->agents[i].x;
        obs->data[idx++] = state->agents[i].y;
    }
    for (int i = 0; i < state->num_landmarks; i++) {
        obs->data[idx++] = state->landmarks[i].x;
        obs->data[idx++] = state->landmarks[i].y;
    }

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = false;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void coop_nav_render(hala_env_t* env) {}
static void coop_nav_close(hala_env_t* env) {}

static hala_array_t* coop_nav_sample_action(hala_env_t* env) {
    hala_particle_env_state_t* state = (hala_particle_env_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void coop_nav_seed(hala_env_t* env, uint64_t seed) {
    hala_particle_env_state_t* state = (hala_particle_env_state_t*)env->state;
    state->seed = seed;
}

void hala_cooperative_navigation_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
