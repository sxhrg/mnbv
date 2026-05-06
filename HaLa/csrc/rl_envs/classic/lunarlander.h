/**
 * lunarlander.h - LunarLander Environment
 */
#ifndef HALA_RL_LUNARLANDER_H
#define HALA_RL_LUNARLANDER_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double x, y;
    double vx, vy;
    double angle, angular_vel;
    bool left_leg_contact, right_leg_contact;
    int32_t steps;
    uint64_t seed;
    double gravity;
    double main_engine_power;
    double side_engine_power;
    double lander_mass;
    double dt;
    int32_t max_steps;
    double pad_x, pad_y, pad_width;
} hala_lunarlander_state_t;

hala_env_t* hala_lunarlander_create(void);
void hala_lunarlander_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
