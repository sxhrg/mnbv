/**
 * lunarlander.c - LunarLander Environment Implementation
 */
#include "lunarlander.h"
#include <stdlib.h>
#include <math.h>

#define LL_GRAVITY -10.0
#define LL_MAIN_ENGINE_POWER 13.0
#define LL_SIDE_ENGINE_POWER 0.6
#define LL_LANDER_MASS 1.0
#define LL_DT 0.02
#define LL_MAX_STEPS 1000
#define LL_PAD_X 0.0
#define LL_PAD_Y 0.0
#define LL_PAD_WIDTH 0.2

static hala_array_t* lunarlander_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* lunarlander_step(hala_env_t* env, hala_array_t* action);
static void lunarlander_render(hala_env_t* env);
static void lunarlander_close(hala_env_t* env);
static hala_array_t* lunarlander_sample_action(hala_env_t* env);
static void lunarlander_seed(hala_env_t* env, uint64_t seed);

hala_env_t* hala_lunarlander_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_lunarlander_state_t* state = (hala_lunarlander_state_t*)malloc(sizeof(hala_lunarlander_state_t));

    state->gravity = LL_GRAVITY;
    state->main_engine_power = LL_MAIN_ENGINE_POWER;
    state->side_engine_power = LL_SIDE_ENGINE_POWER;
    state->lander_mass = LL_LANDER_MASS;
    state->dt = LL_DT;
    state->max_steps = LL_MAX_STEPS;
    state->pad_x = LL_PAD_X;
    state->pad_y = LL_PAD_Y;
    state->pad_width = LL_PAD_WIDTH;
    state->seed = 0;

    /* Observation: [x, y, vx, vy, angle, angular_vel, left_leg, right_leg] */
    int32_t obs_shape[1] = {8};
    double obs_low[8] = {-1.5, -1.5, -5.0, -5.0, -M_PI, -5.0, 0.0, 0.0};
    double obs_high[8] = {1.5, 1.5, 5.0, 5.0, M_PI, 5.0, 1.0, 1.0};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 1);

    /* Action space: Discrete(4) - nothing, left, main, right */
    env->action_space = hala_space_discrete_create(4);

    env->state = state;
    env->reset = lunarlander_reset;
    env->step = lunarlander_step;
    env->render = lunarlander_render;
    env->close = lunarlander_close;
    env->sample_action = lunarlander_sample_action;
    env->seed = lunarlander_seed;

    return env;
}

static hala_array_t* lunarlander_reset(hala_env_t* env, uint64_t seed) {
    hala_lunarlander_state_t* state = (hala_lunarlander_state_t*)env->state;
    state->seed = seed;

    state->x = hala_random_uniform(&state->seed) * 0.4 - 0.2;
    state->y = 1.0;
    state->vx = hala_random_uniform(&state->seed) * 0.4 - 0.2;
    state->vy = 0.0;
    state->angle = 0.0;
    state->angular_vel = 0.0;
    state->left_leg_contact = false;
    state->right_leg_contact = false;
    state->steps = 0;

    int32_t shape[1] = {8};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->x;
    obs->data[1] = state->y;
    obs->data[2] = state->vx;
    obs->data[3] = state->vy;
    obs->data[4] = state->angle;
    obs->data[5] = state->angular_vel;
    obs->data[6] = state->left_leg_contact ? 1.0 : 0.0;
    obs->data[7] = state->right_leg_contact ? 1.0 : 0.0;

    return obs;
}

static hala_step_result_t* lunarlander_step(hala_env_t* env, hala_array_t* action) {
    hala_lunarlander_state_t* state = (hala_lunarlander_state_t*)env->state;
    int32_t act = (int32_t)action->data[0];

    /* Apply forces */
    double fx = 0.0, fy = state->gravity;
    double torque = 0.0;

    if (act == 1) {  /* Left engine */
        fx -= state->side_engine_power * cos(state->angle);
        fy -= state->side_engine_power * sin(state->angle);
        torque += 0.1;
    } else if (act == 2) {  /* Main engine */
        fx -= state->main_engine_power * sin(state->angle);
        fy += state->main_engine_power * cos(state->angle);
    } else if (act == 3) {  /* Right engine */
        fx += state->side_engine_power * cos(state->angle);
        fy += state->side_engine_power * sin(state->angle);
        torque -= 0.1;
    }

    /* Update velocities */
    state->vx += fx * state->dt / state->lander_mass;
    state->vy += fy * state->dt / state->lander_mass;
    state->angular_vel += torque * state->dt;

    /* Update positions */
    state->x += state->vx * state->dt;
    state->y += state->vy * state->dt;
    state->angle += state->angular_vel * state->dt;

    /* Check ground contact */
    state->left_leg_contact = (state->y <= 0.1 && fabs(state->x - state->pad_x) < state->pad_width);
    state->right_leg_contact = state->left_leg_contact;

    state->steps++;

    int32_t shape[1] = {8};
    hala_array_t* obs = hala_array_create(shape, 1);
    obs->data[0] = state->x;
    obs->data[1] = state->y;
    obs->data[2] = state->vx;
    obs->data[3] = state->vy;
    obs->data[4] = state->angle;
    obs->data[5] = state->angular_vel;
    obs->data[6] = state->left_leg_contact ? 1.0 : 0.0;
    obs->data[7] = state->right_leg_contact ? 1.0 : 0.0;

    /* Calculate reward */
    double reward = 0.0;
    reward -= sqrt(state->x * state->x + state->y * state->y);
    reward -= sqrt(state->vx * state->vx + state->vy * state->vy);
    reward -= fabs(state->angle);

    if (state->left_leg_contact && state->right_leg_contact) {
        reward += 10.0;
    }

    /* Check termination */
    bool done = (state->y <= 0.0) || (fabs(state->x) > 1.5) || (state->steps >= state->max_steps);

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = done;
    result->truncated = (state->steps >= state->max_steps);

    return result;
}

static void lunarlander_render(hala_env_t* env) {}
static void lunarlander_close(hala_env_t* env) {}

static hala_array_t* lunarlander_sample_action(hala_env_t* env) {
    hala_lunarlander_state_t* state = (hala_lunarlander_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->seed);
}

static void lunarlander_seed(hala_env_t* env, uint64_t seed) {
    hala_lunarlander_state_t* state = (hala_lunarlander_state_t*)env->state;
    state->seed = seed;
}

void hala_lunarlander_destroy(hala_env_t* env) {
    if (!env) return;
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
