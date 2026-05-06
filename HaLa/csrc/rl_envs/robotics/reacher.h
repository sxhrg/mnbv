/**
 * reacher.h - Reacher Robot Environment
 */
#ifndef HALA_RL_REACHER_H
#define HALA_RL_REACHER_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double joint1_angle, joint2_angle;
    double joint1_vel, joint2_vel;
    double target_x, target_y;
    int32_t steps;
    uint64_t seed;
    double link1_length, link2_length;
    double max_torque;
    double dt;
    int32_t max_steps;
} hala_reacher_state_t;

hala_env_t* hala_reacher_create(void);
void hala_reacher_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
