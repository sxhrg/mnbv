/**
 * cartpole.h - CartPole Environment
 *
 * Classic cart-pole balancing problem
 *
 * Copyright (c) HaLa Project
 */
#ifndef HALA_RL_CARTPOLE_H
#define HALA_RL_CARTPOLE_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double x;               /* Cart position */
    double x_dot;           /* Cart velocity */
    double theta;           /* Pole angle */
    double theta_dot;       /* Pole angular velocity */
    int32_t steps;
    uint64_t seed;

    /* Physics parameters */
    double gravity;
    double mass_cart;
    double mass_pole;
    double total_mass;
    double length;
    double pole_mass_length;
    double force_mag;
    double tau;             /* Time step */

    /* Termination conditions */
    double theta_threshold_radians;
    double x_threshold;
    int32_t max_steps;
} hala_cartpole_state_t;

hala_env_t* hala_cartpole_create(void);
void hala_cartpole_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif /* HALA_RL_CARTPOLE_H */
