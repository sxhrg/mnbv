/**
 * humanoid.h - Humanoid Robot Environment
 */
#ifndef HALA_RL_HUMANOID_H
#define HALA_RL_HUMANOID_H

#include "../core/env_base.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HUMANOID_NUM_JOINTS 17

typedef struct {
    double joints[HUMANOID_NUM_JOINTS];
    double joint_vels[HUMANOID_NUM_JOINTS];
    double com_x, com_y, com_z;
    double com_vx, com_vy, com_vz;
    double orientation[4];  /* Quaternion */
    int32_t steps;
    uint64_t seed;
    double max_torque;
    double dt;
    int32_t max_steps;
} hala_humanoid_state_t;

hala_env_t* hala_humanoid_create(void);
void hala_humanoid_destroy(hala_env_t* env);

#ifdef __cplusplus
}
#endif

#endif
