/**
 * pong.c - Pong Atari Environment Implementation
 */
#include "atari_base.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define PONG_PADDLE_HEIGHT 20
#define PONG_PADDLE_SPEED 4.0
#define PONG_BALL_SPEED 3.0

static hala_array_t* pong_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* pong_step(hala_env_t* env, hala_array_t* action);
static void pong_render(hala_env_t* env);
static void pong_close(hala_env_t* env);
static hala_array_t* pong_sample_action(hala_env_t* env);
static void pong_seed(hala_env_t* env, uint64_t seed);

static void render_pong_screen(hala_pong_state_t* state) {
    memset(state->base.screen, 0, ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3);

    /* Draw paddles */
    int paddle_y_int = (int)state->paddle_y;
    int opponent_y_int = (int)state->opponent_y;

    for (int y = 0; y < PONG_PADDLE_HEIGHT; y++) {
        for (int x = 0; x < 4; x++) {
            int py = paddle_y_int + y;
            int oy = opponent_y_int + y;
            if (py >= 0 && py < ATARI_SCREEN_HEIGHT) {
                int idx = (py * ATARI_SCREEN_WIDTH + 10 + x) * 3;
                state->base.screen[idx] = 255;
                state->base.screen[idx + 1] = 255;
                state->base.screen[idx + 2] = 255;
            }
            if (oy >= 0 && oy < ATARI_SCREEN_HEIGHT) {
                int idx = (oy * ATARI_SCREEN_WIDTH + ATARI_SCREEN_WIDTH - 14 + x) * 3;
                state->base.screen[idx] = 255;
                state->base.screen[idx + 1] = 255;
                state->base.screen[idx + 2] = 255;
            }
        }
    }

    /* Draw ball */
    int ball_x_int = (int)state->ball_x;
    int ball_y_int = (int)state->ball_y;
    if (ball_x_int >= 0 && ball_x_int < ATARI_SCREEN_WIDTH &&
        ball_y_int >= 0 && ball_y_int < ATARI_SCREEN_HEIGHT) {
        int idx = (ball_y_int * ATARI_SCREEN_WIDTH + ball_x_int) * 3;
        state->base.screen[idx] = 255;
        state->base.screen[idx + 1] = 255;
        state->base.screen[idx + 2] = 255;
    }
}

hala_env_t* hala_pong_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_pong_state_t* state = (hala_pong_state_t*)malloc(sizeof(hala_pong_state_t));

    state->base.screen = (uint8_t*)malloc(ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3);
    state->base.max_steps = 10000;
    state->base.seed = 0;

    /* Observation space: RGB screen */
    int32_t obs_shape[3] = {ATARI_SCREEN_HEIGHT, ATARI_SCREEN_WIDTH, 3};
    double obs_low[1] = {0.0};
    double obs_high[1] = {255.0};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 3);

    /* Action space: Discrete(3) - stay, up, down */
    env->action_space = hala_space_discrete_create(3);

    env->state = state;
    env->reset = pong_reset;
    env->step = pong_step;
    env->render = pong_render;
    env->close = pong_close;
    env->sample_action = pong_sample_action;
    env->seed = pong_seed;

    return env;
}

static hala_array_t* pong_reset(hala_env_t* env, uint64_t seed) {
    hala_pong_state_t* state = (hala_pong_state_t*)env->state;
    state->base.seed = seed;

    state->paddle_y = ATARI_SCREEN_HEIGHT / 2.0 - PONG_PADDLE_HEIGHT / 2.0;
    state->opponent_y = ATARI_SCREEN_HEIGHT / 2.0 - PONG_PADDLE_HEIGHT / 2.0;
    state->ball_x = ATARI_SCREEN_WIDTH / 2.0;
    state->ball_y = ATARI_SCREEN_HEIGHT / 2.0;

    double angle = hala_random_uniform(&state->base.seed) * M_PI / 4.0 - M_PI / 8.0;
    state->ball_vx = PONG_BALL_SPEED * cos(angle);
    state->ball_vy = PONG_BALL_SPEED * sin(angle);

    state->base.score = 0;
    state->base.lives = 3;
    state->base.steps = 0;
    state->base.game_over = false;

    render_pong_screen(state);

    int32_t shape[3] = {ATARI_SCREEN_HEIGHT, ATARI_SCREEN_WIDTH, 3};
    hala_array_t* obs = hala_array_create(shape, 3);
    memcpy(obs->data, state->base.screen, ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3 * sizeof(double));

    return obs;
}

static hala_step_result_t* pong_step(hala_env_t* env, hala_array_t* action) {
    hala_pong_state_t* state = (hala_pong_state_t*)env->state;
    int32_t act = (int32_t)action->data[0];

    /* Move player paddle */
    if (act == 1) state->paddle_y -= PONG_PADDLE_SPEED;
    if (act == 2) state->paddle_y += PONG_PADDLE_SPEED;
    state->paddle_y = fmax(0, fmin(state->paddle_y, ATARI_SCREEN_HEIGHT - PONG_PADDLE_HEIGHT));

    /* Simple AI opponent */
    if (state->ball_y < state->opponent_y + PONG_PADDLE_HEIGHT / 2.0) {
        state->opponent_y -= PONG_PADDLE_SPEED * 0.8;
    } else {
        state->opponent_y += PONG_PADDLE_SPEED * 0.8;
    }
    state->opponent_y = fmax(0, fmin(state->opponent_y, ATARI_SCREEN_HEIGHT - PONG_PADDLE_HEIGHT));

    /* Move ball */
    state->ball_x += state->ball_vx;
    state->ball_y += state->ball_vy;

    /* Ball collision with top/bottom */
    if (state->ball_y <= 0 || state->ball_y >= ATARI_SCREEN_HEIGHT) {
        state->ball_vy = -state->ball_vy;
    }

    double reward = 0.0;

    /* Ball collision with paddles */
    if (state->ball_x <= 14 && state->ball_y >= state->paddle_y &&
        state->ball_y <= state->paddle_y + PONG_PADDLE_HEIGHT) {
        state->ball_vx = -state->ball_vx;
    }

    if (state->ball_x >= ATARI_SCREEN_WIDTH - 14 && state->ball_y >= state->opponent_y &&
        state->ball_y <= state->opponent_y + PONG_PADDLE_HEIGHT) {
        state->ball_vx = -state->ball_vx;
    }

    /* Score */
    if (state->ball_x <= 0) {
        reward = -1.0;
        state->ball_x = ATARI_SCREEN_WIDTH / 2.0;
        state->ball_y = ATARI_SCREEN_HEIGHT / 2.0;
    }

    if (state->ball_x >= ATARI_SCREEN_WIDTH) {
        reward = 1.0;
        state->base.score++;
        state->ball_x = ATARI_SCREEN_WIDTH / 2.0;
        state->ball_y = ATARI_SCREEN_HEIGHT / 2.0;
    }

    state->base.steps++;

    render_pong_screen(state);

    int32_t shape[3] = {ATARI_SCREEN_HEIGHT, ATARI_SCREEN_WIDTH, 3};
    hala_array_t* obs = hala_array_create(shape, 3);
    for (int i = 0; i < ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3; i++) {
        obs->data[i] = (double)state->base.screen[i];
    }

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = (state->base.score >= 21) || (state->base.steps >= state->base.max_steps);
    result->truncated = (state->base.steps >= state->base.max_steps);

    return result;
}

static void pong_render(hala_env_t* env) {}
static void pong_close(hala_env_t* env) {}

static hala_array_t* pong_sample_action(hala_env_t* env) {
    hala_pong_state_t* state = (hala_pong_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->base.seed);
}

static void pong_seed(hala_env_t* env, uint64_t seed) {
    hala_pong_state_t* state = (hala_pong_state_t*)env->state;
    state->base.seed = seed;
}

void hala_pong_destroy(hala_env_t* env) {
    if (!env) return;
    hala_pong_state_t* state = (hala_pong_state_t*)env->state;
    free(state->base.screen);
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
