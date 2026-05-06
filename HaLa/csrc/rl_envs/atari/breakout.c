/**
 * breakout.c - Breakout Atari Environment Implementation
 */
#include "atari_base.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define BREAKOUT_PADDLE_WIDTH 20
#define BREAKOUT_PADDLE_SPEED 5.0
#define BREAKOUT_BALL_SPEED 3.0
#define BREAKOUT_BRICK_WIDTH 8
#define BREAKOUT_BRICK_HEIGHT 6

static hala_array_t* breakout_reset(hala_env_t* env, uint64_t seed);
static hala_step_result_t* breakout_step(hala_env_t* env, hala_array_t* action);
static void breakout_render(hala_env_t* env);
static void breakout_close(hala_env_t* env);
static hala_array_t* breakout_sample_action(hala_env_t* env);
static void breakout_seed(hala_env_t* env, uint64_t seed);

static void render_breakout_screen(hala_breakout_state_t* state) {
    memset(state->base.screen, 0, ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3);

    /* Draw paddle */
    int paddle_x_int = (int)state->paddle_x;
    for (int x = 0; x < BREAKOUT_PADDLE_WIDTH; x++) {
        for (int y = 0; y < 4; y++) {
            int px = paddle_x_int + x;
            int py = ATARI_SCREEN_HEIGHT - 20 + y;
            if (px >= 0 && px < ATARI_SCREEN_WIDTH && py >= 0 && py < ATARI_SCREEN_HEIGHT) {
                int idx = (py * ATARI_SCREEN_WIDTH + px) * 3;
                state->base.screen[idx] = 255;
                state->base.screen[idx + 1] = 255;
                state->base.screen[idx + 2] = 255;
            }
        }
    }

    /* Draw bricks */
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 18; col++) {
            if (state->bricks[row][col]) {
                int brick_x = col * BREAKOUT_BRICK_WIDTH + 10;
                int brick_y = row * BREAKOUT_BRICK_HEIGHT + 30;
                for (int y = 0; y < BREAKOUT_BRICK_HEIGHT - 1; y++) {
                    for (int x = 0; x < BREAKOUT_BRICK_WIDTH - 1; x++) {
                        int px = brick_x + x;
                        int py = brick_y + y;
                        if (px >= 0 && px < ATARI_SCREEN_WIDTH && py >= 0 && py < ATARI_SCREEN_HEIGHT) {
                            int idx = (py * ATARI_SCREEN_WIDTH + px) * 3;
                            state->base.screen[idx] = 200;
                            state->base.screen[idx + 1] = 100;
                            state->base.screen[idx + 2] = 50;
                        }
                    }
                }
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

hala_env_t* hala_breakout_create(void) {
    hala_env_t* env = (hala_env_t*)malloc(sizeof(hala_env_t));
    hala_breakout_state_t* state = (hala_breakout_state_t*)malloc(sizeof(hala_breakout_state_t));

    state->base.screen = (uint8_t*)malloc(ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3);
    state->base.max_steps = 10000;
    state->base.seed = 0;

    int32_t obs_shape[3] = {ATARI_SCREEN_HEIGHT, ATARI_SCREEN_WIDTH, 3};
    double obs_low[1] = {0.0};
    double obs_high[1] = {255.0};
    env->observation_space = hala_space_box_create(obs_low, obs_high, obs_shape, 3);

    env->action_space = hala_space_discrete_create(4);  /* stay, left, right, fire */

    env->state = state;
    env->reset = breakout_reset;
    env->step = breakout_step;
    env->render = breakout_render;
    env->close = breakout_close;
    env->sample_action = breakout_sample_action;
    env->seed = breakout_seed;

    return env;
}

static hala_array_t* breakout_reset(hala_env_t* env, uint64_t seed) {
    hala_breakout_state_t* state = (hala_breakout_state_t*)env->state;
    state->base.seed = seed;

    state->paddle_x = ATARI_SCREEN_WIDTH / 2.0 - BREAKOUT_PADDLE_WIDTH / 2.0;
    state->ball_x = ATARI_SCREEN_WIDTH / 2.0;
    state->ball_y = ATARI_SCREEN_HEIGHT - 40.0;
    state->ball_vx = BREAKOUT_BALL_SPEED * (hala_random_uniform(&state->base.seed) - 0.5);
    state->ball_vy = -BREAKOUT_BALL_SPEED;

    /* Initialize bricks */
    state->bricks_remaining = 0;
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 18; col++) {
            state->bricks[row][col] = 1;
            state->bricks_remaining++;
        }
    }

    state->base.score = 0;
    state->base.lives = 5;
    state->base.steps = 0;
    state->base.game_over = false;

    render_breakout_screen(state);

    int32_t shape[3] = {ATARI_SCREEN_HEIGHT, ATARI_SCREEN_WIDTH, 3};
    hala_array_t* obs = hala_array_create(shape, 3);
    for (int i = 0; i < ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3; i++) {
        obs->data[i] = (double)state->base.screen[i];
    }

    return obs;
}

static hala_step_result_t* breakout_step(hala_env_t* env, hala_array_t* action) {
    hala_breakout_state_t* state = (hala_breakout_state_t*)env->state;
    int32_t act = (int32_t)action->data[0];

    if (act == 1) state->paddle_x -= BREAKOUT_PADDLE_SPEED;
    if (act == 2) state->paddle_x += BREAKOUT_PADDLE_SPEED;
    state->paddle_x = fmax(0, fmin(state->paddle_x, ATARI_SCREEN_WIDTH - BREAKOUT_PADDLE_WIDTH));

    state->ball_x += state->ball_vx;
    state->ball_y += state->ball_vy;

    double reward = 0.0;

    /* Wall collisions */
    if (state->ball_x <= 0 || state->ball_x >= ATARI_SCREEN_WIDTH) {
        state->ball_vx = -state->ball_vx;
    }
    if (state->ball_y <= 0) {
        state->ball_vy = -state->ball_vy;
    }

    /* Paddle collision */
    if (state->ball_y >= ATARI_SCREEN_HEIGHT - 20 && state->ball_y <= ATARI_SCREEN_HEIGHT - 16 &&
        state->ball_x >= state->paddle_x && state->ball_x <= state->paddle_x + BREAKOUT_PADDLE_WIDTH) {
        state->ball_vy = -fabs(state->ball_vy);
        state->ball_vx += (state->ball_x - (state->paddle_x + BREAKOUT_PADDLE_WIDTH / 2.0)) * 0.1;
    }

    /* Brick collision */
    int ball_row = ((int)state->ball_y - 30) / BREAKOUT_BRICK_HEIGHT;
    int ball_col = ((int)state->ball_x - 10) / BREAKOUT_BRICK_WIDTH;
    if (ball_row >= 0 && ball_row < 8 && ball_col >= 0 && ball_col < 18) {
        if (state->bricks[ball_row][ball_col]) {
            state->bricks[ball_row][ball_col] = 0;
            state->bricks_remaining--;
            state->ball_vy = -state->ball_vy;
            reward = 1.0;
            state->base.score++;
        }
    }

    /* Ball out of bounds */
    if (state->ball_y >= ATARI_SCREEN_HEIGHT) {
        state->base.lives--;
        state->ball_x = ATARI_SCREEN_WIDTH / 2.0;
        state->ball_y = ATARI_SCREEN_HEIGHT - 40.0;
        state->ball_vy = -BREAKOUT_BALL_SPEED;
        reward = -1.0;
    }

    state->base.steps++;

    render_breakout_screen(state);

    int32_t shape[3] = {ATARI_SCREEN_HEIGHT, ATARI_SCREEN_WIDTH, 3};
    hala_array_t* obs = hala_array_create(shape, 3);
    for (int i = 0; i < ATARI_SCREEN_WIDTH * ATARI_SCREEN_HEIGHT * 3; i++) {
        obs->data[i] = (double)state->base.screen[i];
    }

    bool done = (state->base.lives <= 0) || (state->bricks_remaining == 0) ||
                (state->base.steps >= state->base.max_steps);

    hala_step_result_t* result = hala_step_result_create();
    result->observation = obs;
    result->reward = reward;
    result->done = done;
    result->truncated = (state->base.steps >= state->base.max_steps);

    return result;
}

static void breakout_render(hala_env_t* env) {}
static void breakout_close(hala_env_t* env) {}

static hala_array_t* breakout_sample_action(hala_env_t* env) {
    hala_breakout_state_t* state = (hala_breakout_state_t*)env->state;
    return hala_space_sample(env->action_space, &state->base.seed);
}

static void breakout_seed(hala_env_t* env, uint64_t seed) {
    hala_breakout_state_t* state = (hala_breakout_state_t*)env->state;
    state->base.seed = seed;
}

void hala_breakout_destroy(hala_env_t* env) {
    if (!env) return;
    hala_breakout_state_t* state = (hala_breakout_state_t*)env->state;
    free(state->base.screen);
    hala_space_destroy(env->observation_space);
    hala_space_destroy(env->action_space);
    free(env->state);
    free(env);
}
