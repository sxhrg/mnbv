/**
 * pendulum.h - Pendulum Environment
 */
#ifndef HALA_RL_PENDULUM_H
#define HALA_RL_PENDULUM_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double theta;
    double theta_dot;
    int32_t steps;
    uint64_t seed;
    double max_speed;
    double max_torque;
    double dt;
    double g;
    double m;
    double l;
    int32_t max_steps;
} hala_pendulum_state_t;

hala_env_t* hala_pendulum_create(void);
void hala_pendulum_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
