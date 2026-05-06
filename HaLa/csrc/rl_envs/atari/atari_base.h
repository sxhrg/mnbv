/**
 * atari_base.h - Atari Game Environment Base
 */
#ifndef HALA_RL_ATARI_BASE_H
#define HALA_RL_ATARI_BASE_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ATARI_SCREEN_WIDTH 160
#define ATARI_SCREEN_HEIGHT 210
#define ATARI_FRAME_SKIP 4

typedef struct {
    uint8_t* screen;  /* RGB screen buffer */
    int32_t score;
    int32_t lives;
    int32_t steps;
    uint64_t seed;
    bool game_over;
    int32_t max_steps;
} hala_atari_state_t;

/* Pong */
typedef struct {
    hala_atari_state_t base;
    double paddle_y;
    double ball_x, ball_y;
    double ball_vx, ball_vy;
    double opponent_y;
} hala_pong_state_t;

hala_env_t* hala_pong_create(void);
void hala_pong_destroy(hala_env_t* env);

/* Breakout */
typedef struct {
    hala_atari_state_t base;
    double paddle_x;
    double ball_x, ball_y;
    double ball_vx, ball_vy;
    uint8_t bricks[8][18];  /* Brick grid */
    int32_t bricks_remaining;
} hala_breakout_state_t;

hala_env_t* hala_breakout_create(void);
void hala_breakout_destroy(hala_env_t* env);

/* Space Invaders */
typedef struct {
    hala_atari_state_t base;
    double player_x;
    uint8_t aliens[5][11];  /* Alien grid */
    double alien_x_offset;
    double alien_direction;
    int32_t aliens_remaining;
} hala_space_invaders_state_t;

hala_env_t* hala_space_invaders_create(void);
void hala_space_invaders_destroy(hala_env_t* env);

/* Seaquest */
typedef struct {
    hala_atari_state_t base;
    double sub_x, sub_y;
    double oxygen;
    int32_t divers_rescued;
} hala_seaquest_state_t;

hala_env_t* hala_seaquest_create(void);
void hala_seaquest_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
