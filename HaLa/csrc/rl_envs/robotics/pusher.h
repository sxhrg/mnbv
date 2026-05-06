/**
 * pusher.h - Pusher Robot Environment
 */
#ifndef HALA_RL_PUSHER_H
#define HALA_RL_PUSHER_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double arm_joints[7];
    double arm_vels[7];
    double object_x, object_y;
    double object_vx, object_vy;
    double goal_x, goal_y;
    int32_t steps;
    uint64_t seed;
    double max_torque;
    double dt;
    int32_t max_steps;
} hala_pusher_state_t;

hala_env_t* hala_pusher_create(void);
void hala_pusher_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
