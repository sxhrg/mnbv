/**
 * mountaincar.h - MountainCar Environment
 *
 * Classic mountain car problem
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_MOUNTAINCAR_H
#define HALA_RL_MOUNTAINCAR_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double position;
    double velocity;
    int32_t steps;
    uint64_t seed;

    double min_position;
    double max_position;
    double max_speed;
    double goal_position;
    double goal_velocity;
    double force;
    double gravity;
    int32_t max_steps;
} hala_mountaincar_state_t;

hala_env_t* hala_mountaincar_create(void);
void hala_mountaincar_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_MOUNTAINCAR_H */
