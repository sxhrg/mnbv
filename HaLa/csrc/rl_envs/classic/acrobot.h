/**
 * acrobot.h - Acrobot Environment
 */
#ifndef HALA_RL_ACROBOT_H
#define HALA_RL_ACROBOT_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double theta1, theta2;
    double theta1_dot, theta2_dot;
    int32_t steps;
    uint64_t seed;
    double link_length_1, link_length_2;
    double link_mass_1, link_mass_2;
    double link_com_1, link_com_2;
    double link_moi;
    double max_vel_1, max_vel_2;
    double dt;
    int32_t max_steps;
} hala_acrobot_state_t;

hala_env_t* hala_acrobot_create(void);
void hala_acrobot_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
